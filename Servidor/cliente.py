"""Um cliente do protocolo, para os testes e o teste de carga. Ele nao joga: manda controles e conta o resultado que
lhe mandam contar, com as mesmas mensagens do jogo. Uma luta de verdade so se testa com dois jogos."""
import asyncio
import struct

import decisao
import partida
from partida import frame


class Client:
    def __init__(self, port, name, host='127.0.0.1', forwarded=None):
        self.port, self.name, self.host, self.forwarded = port, name, host, forwarded
        self.pid = self.token = None
        self.proto = '6'
        self.how, self.password = 'REG', 'senha-de-teste'
        self.conns = []

    async def dial(self):
        r, w = await asyncio.open_connection(self.host, self.port)
        self.conns.append(w)
        if self.forwarded:                                        # (como quem chega pelo tunel)
            w.write(('GET / HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\nX-Forwarded-For: %s\r\nSec-WebSocket-Key: x\r\n\r\n' % self.forwarded).encode())
            await r.readuntil(b'\r\n\r\n')
            return WsReader(r), WsWriter(w)
        return r, w

    async def login(self):
        r, w = await self.dial()
        if self.pid:
            w.write(('HELLO %s %s %s\n' % (self.proto, self.pid, self.token)).encode())
        else:
            w.write(('%s %s %s|%s\n' % (self.how, self.proto, self.name, self.password)).encode())
            got = (await get(r)).split(' ')
            if got[0] != 'ID':
                raise ValueError(' '.join(got))
            self.pid, self.token = got[1:]
        got = await get(r)
        if not got.startswith('WELCOME'):
            raise ValueError(got)
        return r, w

    async def session(self):
        r, w = await self.login()
        return Menu(r, w)

    async def wait(self, text, ready=True, seconds=20):
        """HOST, JOIN, QUEUE, RESUME ou WATCH ate a partida comecar -> Side, ou a recusa."""
        r, w = await self.login()
        w.write((text + '\n').encode())
        self.last = w
        return await self.go(r, w, ready, seconds)

    async def go(self, r, w, ready=True, seconds=20):
        go, rules = None, ''
        while True:
            l = await get(r, seconds)
            if l.startswith('T '):
                w.write((l + '\n').encode())
            elif l.startswith('OK '):
                self.code = l[3:]
            elif l.startswith('GO '):
                go = l.split(' ', 6)
                if not ready:
                    return go
                w.write(b'READY\n')
            elif l.startswith('SKINS '):
                self.skins = l
            elif l.startswith('RULES '):
                rules = l
            elif l.startswith('MAGIC '):
                self.magics = l
            elif l == 'START':
                side = Side(r, w, go)
                side.rules = rules
                return side
            elif l.startswith(('NO', 'ERR')):
                return l

    def close(self):
        for w in self.conns:
            w.close()


async def get(r, seconds=20):
    data = await asyncio.wait_for(r.readline(), seconds)
    if not data:
        raise EOFError
    return data.decode('latin-1').rstrip('\n')


class Menu:
    """A sessao: ask espera a resposta de um pedido; o que o servidor manda sozinho fica em pushed."""
    def __init__(self, r, w):
        self.r, self.w, self.pushed, self.lobby = r, w, [], []

    def say(self, text):
        self.w.write((text + '\n').encode())

    async def until(self, *starts, seconds=10):
        async def look():
            while True:
                l = await get(self.r, seconds)
                if l.startswith(('LB ', 'U ', 'S ', 'C ', 'O ')) or l == 'LE':
                    if l.startswith('LB '):
                        self.fresh = []
                    self.fresh.append(l)
                    if l == 'LE':
                        self.lobby = self.fresh
                        if 'LE' in starts:
                            return l
                    continue
                if l.startswith(starts):
                    return l
                self.pushed.append(l)
        return await asyncio.wait_for(look(), seconds)

    async def ask(self, text, *starts):
        self.say(text)
        return await self.until(*(starts or ('OK', 'NO', 'ERR')))

    async def block(self, text, start):
        head = await self.ask(text, start, 'NO')
        out = [head]
        while not out[-1].startswith(('END', 'NO')):
            out.append(await get(self.r))
        return out[:-1] if out[-1] == 'END' else out

    async def see(self, check, seconds=10):
        """Espera o lobby ficar como check(linhas) pede."""
        async def look():
            while not check(self.lobby):
                await self.until('LE')
        await asyncio.wait_for(look(), seconds)


class Side:
    """Um lado de uma partida, ou um espectador."""
    def __init__(self, r, w, go):
        self.r, self.w, self.side, self.mid, self.token, self.delay, self.flags = r, w, int(go[1]), go[2], go[3], int(go[4]), int(go[5])
        self.step, self.said, self.pads = 0, [], []
        self.board, self.decision, self.decisions, self.seq = None, None, [], 0

    def send(self, kind, data=b''):
        self.w.write(frame(kind, data))

    async def recv(self, seconds=20):
        head = await asyncio.wait_for(self.r.readexactly(4), seconds)
        data = await self.r.readexactly(int.from_bytes(head[1:], 'little'))
        if head[0] == partida.SAY:
            self.said.append(data.decode())
        elif head[0] == partida.BOARD:
            self.board = decisao.BOARD.unpack(data)
        elif head[0] == partida.DECIDE:
            self.decision = decisao.DECIDE.unpack(data)
            self.decisions.append(self.decision)
        return head[0], data

    def begin(self):
        self.send(partida.HELLO, b'\0' * 24)
        if self.side == 0:
            self.send(partida.REGION, b'\1\2\3\4' + b'x' * 100)
            self.send(partida.GO)

    def play(self, n, press=0, together=False):
        """n controles; together: numa mensagem so, como o jogo com a ligacao direta aberta."""
        out = b''
        for _ in range(n):
            out += frame(partida.PAD, struct.pack('<II4B', self.step, press and (self.step // 7 % 5 << 4), 128, 128, 128, 128))
            self.step += 1
            if not together or _ == n - 1:
                self.w.write(out)
                out = b''

    def pack(self, n, press=0):
        """n controles numa mensagem PADS, como o jogo novo."""
        pads = [struct.pack('<I4B', press and ((self.step + i) // 7 % 5 << 4), 128, 128, 128, 128) for i in range(n)]
        self.send(partida.PADS, partida.pack(self.step, pads))
        self.step += n

    def hash(self, value):
        self.send(partida.HASH, struct.pack('<II', self.step, value))

    def fight(self, a=3, b=4):
        self.send(partida.FIGHT, struct.pack('<Ihh', self.step, a, b))

    def result(self, winner, steps=1000, step=None, h=7):
        self.send(partida.RESULT, partida.RESULT_F.pack(self.step if step is None else step, steps, h, 100, 0, 3, 4, winner, 0, 1))

    async def see(self, check, seconds=10):
        """Le ate check(self)."""
        async def look():
            while not check(self):
                await self.recv(seconds)
        await asyncio.wait_for(look(), seconds)

    def vote(self, row, ok=True, vid=None, seq=None):
        self.seq = self.seq + 1 if seq is None else seq
        self.send(partida.VOTE, decisao.VOTE.pack(self.board[0] if vid is None else vid, self.seq, row, ok))

    async def until(self, word, seconds=20):
        async def look():
            while True:
                kind, data = await self.recv(seconds)
                if kind == partida.SAY and data.decode().startswith(word):
                    return data.decode()
        return await asyncio.wait_for(look(), seconds)


class WsReader:
    def __init__(self, r):
        self.r, self.buf = r, b''

    async def more(self):
        a, n = await self.r.readexactly(2)
        if n > 125:
            n = int.from_bytes(await self.r.readexactly(2 if n == 126 else 8), 'big')
        data = await self.r.readexactly(n)
        if a & 15 == 8:
            raise asyncio.IncompleteReadError(b'', None)
        self.buf += data

    async def readexactly(self, n):
        while len(self.buf) < n:
            await self.more()
        out, self.buf = self.buf[:n], self.buf[n:]
        return out

    async def readline(self):
        while b'\n' not in self.buf:
            await self.more()
        out, _, self.buf = self.buf.partition(b'\n')
        return out + b'\n'


class WsWriter:
    def __init__(self, w):
        self.w = w

    def write(self, data):
        n = len(data)
        size = bytes([128 | n]) if n < 126 else b'\xfe' + n.to_bytes(2, 'big') if n < 65536 else b'\xff' + n.to_bytes(8, 'big')
        self.w.write(b'\x82' + size + b'\0\0\0\0' + data)

    def close(self):
        self.w.close()
