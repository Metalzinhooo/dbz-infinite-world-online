#!/usr/bin/env python3
"""Servidor de salas do modo ONLINE (Dragon Ball Z: Infinite World, versao PC).

Guarda a lista de salas abertas e liga os dois jogadores: os dois se conectam AQUI, entao nenhum
deles precisa abrir porta no roteador. Depois de ligar os dois, so repassa os bytes, sem ler nada.

Protocolo (TCP, linhas ASCII terminadas em \\n; V = versao do protocolo do jogo, ID = 8 digitos hex):
  cliente: LIST V              -> "R ID QUICK NOME" por sala, depois "END"; fecha
  cliente: HOST V ID QUICK NOME -> "OK"; a conexao fica aberta, "P" a cada poucos segundos.
                                  Quando alguem entra: "GO"; o cliente responde "READY" e comeca a partida
  cliente: JOIN V ID           -> "GO" quando quem criou a sala respondeu, ou "NO"
A mesma conversa tambem vale dentro de um WebSocket (mensagens binarias), na mesma porta: e como ela passa
por um tunel HTTPS gratuito.
So usa a biblioteca padrao. Uso: python3 salas.py [--port 7780]
"""
import argparse
import asyncio
import base64
import hashlib
import logging
import re
import signal
import socket

LINE_MAX = 64
MAX_CONNS, MAX_PER_IP, MAX_ROOMS, MAX_ROOMS_PER_IP = 400, 24, 100, 4
FIRST_LINE_S, HOST_SILENT_S, READY_S, RELAY_SILENT_S = 8, 45, 8, 20
LIST_MAX = 50
CHUNK = 65536
ID = re.compile(r'[0-9A-F]{8}\Z')
VERSION = re.compile(r'[0-9]{1,5}\Z')
NAME = re.compile(r'[A-Z0-9 ._!\-]{1,11}\Z')
HEADERS_MAX = 60
WS_GUID = '258EAFA5-E914-47DA-95CA-C5AB0DC85B11'
log = logging.getLogger('salas')


class Room:
    def __init__(self, version, rid, quick, name, ip):
        self.version, self.rid, self.quick, self.name, self.ip = version, rid, quick, name, ip
        self.guest = asyncio.get_running_loop().create_future()   # (reader, writer) de quem entrou
        self.done = asyncio.Event()                               # a partida acabou ou nao comecou


class Server:
    def __init__(self):
        self.rooms = {}
        self.conns, self.per_ip, self.matches = 0, {}, 0

    async def client(self, r, w):
        ip = (w.get_extra_info('peername') or ('?',))[0]
        if self.conns >= MAX_CONNS or (not local(ip) and self.per_ip.get(ip, 0) >= MAX_PER_IP):
            w.close()
            return
        self.conns += 1
        self.per_ip[ip] = self.per_ip.get(ip, 0) + 1
        try:
            s = w.get_extra_info('socket')
            s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            s.setsockopt(socket.SOL_SOCKET, socket.SO_KEEPALIVE, 1)
            word, _, rest = (await line(r, FIRST_LINE_S)).partition(' ')
            if word == 'GET':
                r, w, who = await asyncio.wait_for(websocket(r, w), FIRST_LINE_S)
                if not r:
                    return
                if local(ip) and who:                             # (o tunel diz de quem e a conexao)
                    if self.per_ip.get(who, 0) >= MAX_PER_IP:
                        return
                    self.per_ip[ip] -= 1
                    if not self.per_ip[ip]:
                        del self.per_ip[ip]
                    ip = who
                    self.per_ip[ip] = self.per_ip.get(ip, 0) + 1
                word, _, rest = (await line(r, FIRST_LINE_S)).partition(' ')
            if word == 'LIST':
                await self.list(w, rest)
            elif word == 'HOST':
                await self.host(r, w, rest, ip)
            elif word == 'JOIN':
                await self.join(r, w, rest)
        except (OSError, ValueError, asyncio.TimeoutError, asyncio.IncompleteReadError, asyncio.LimitOverrunError):
            pass
        finally:
            self.conns -= 1
            self.per_ip[ip] -= 1
            if not self.per_ip[ip]:
                del self.per_ip[ip]
            w.close()

    async def list(self, w, version):
        rooms = [x for x in self.rooms.values() if x.version == version and not x.guest.done()][-LIST_MAX:]
        w.write(''.join('R %s %d %s\n' % (x.rid, x.quick, x.name) for x in rooms).encode() + b'END\n')
        await asyncio.wait_for(w.drain(), FIRST_LINE_S)

    async def host(self, r, w, rest, ip):
        version, rid, quick, name = rest.split(' ', 3)
        if not (VERSION.match(version) and ID.match(rid) and quick in '01' and len(quick) == 1 and NAME.match(name)):
            return
        if rid in self.rooms or len(self.rooms) >= MAX_ROOMS or (
                not local(ip) and sum(x.ip == ip for x in self.rooms.values()) >= MAX_ROOMS_PER_IP):
            w.write(b'NO\n')
            return
        room = self.rooms[rid] = Room(version, rid, int(quick), name, ip)
        log.info('sala %s aberta por %s (%d abertas)', rid, name, len(self.rooms))
        try:
            w.write(b'OK\n')
            await w.drain()
            reading = asyncio.ensure_future(line(r, HOST_SILENT_S))
            try:
                while True:
                    await asyncio.wait({reading, room.guest}, return_when=asyncio.FIRST_COMPLETED)
                    if room.guest.done():
                        break
                    reading.result()                              # (quem abriu saiu ou calou: excecao)
                    reading = asyncio.ensure_future(line(r, HOST_SILENT_S))
                w.write(b'GO\n')
                await w.drain()

                async def ready():
                    nonlocal reading
                    while await reading != 'READY':               # (um "P" ja a caminho e ignorado)
                        reading = asyncio.ensure_future(line(r, READY_S))
                await asyncio.wait_for(ready(), READY_S)
            finally:
                reading.cancel()
            self.rooms.pop(rid, None)
            gr, gw = room.guest.result()
            gw.write(b'GO\n')
            await gw.drain()
            self.matches += 1
            log.info('partida na sala %s (%d desde o inicio)', rid, self.matches)
            sent = await relay(r, w, gr, gw)
            log.info('partida da sala %s terminou (%.2f MB)', rid, sent / 1e6)
        finally:
            if self.rooms.get(rid) is room:
                del self.rooms[rid]
            if not room.guest.done():
                room.guest.cancel()
            room.done.set()

    async def join(self, r, w, rest):
        version, _, rid = rest.partition(' ')
        room = self.rooms.get(rid)
        if not room or room.version != version or room.guest.done():
            w.write(b'NO\n')
            await w.drain()
            return
        room.guest.set_result((r, w))
        await room.done.wait()                                    # (a conexao e de quem cuida da sala)


def local(ip):
    """Vem deste aparelho: um tunel, por onde chegam todos os jogadores com o mesmo endereco."""
    return ip in ('127.0.0.1', '::1')


async def websocket(r, w):
    """Responde ao pedido HTTP -> (leitor, escritor, endereco que o tunel informou), ou None se nao for WebSocket."""
    head = {}
    for _ in range(HEADERS_MAX):
        h = (await r.readuntil(b'\r\n')).decode('latin-1').strip()
        if not h:
            break
        k, _, v = h.partition(':')
        head[k.strip().lower()] = v.strip()
    else:
        raise ValueError('cabecalhos demais')
    key = head.get('sec-websocket-key')
    if not key or head.get('upgrade', '').lower() != 'websocket':
        w.write(b'HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Length: 17\r\nConnection: close\r\n\r\nservidor de salas')
        await w.drain()
        return None, w, ''
    accept = base64.b64encode(hashlib.sha1((key + WS_GUID).encode()).digest()).decode()
    w.write(('HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n'
             'Sec-WebSocket-Accept: %s\r\n\r\n' % accept).encode())
    await w.drain()
    ws = WebSocket(r, w)
    return ws, ws, head.get('x-forwarded-for', '').split(',')[-1].strip()[:45]


class WebSocket:
    """O que o resto do servidor usa de StreamReader e StreamWriter, por cima de quadros WebSocket."""
    def __init__(self, r, w):
        self.r, self.w, self.buf, self.end = r, w, b'', False

    async def fill(self):
        a, b = await self.r.readexactly(2)
        op, n = a & 15, b & 127
        if n > 125:
            n = int.from_bytes(await self.r.readexactly(2 if n == 126 else 8), 'big')
        if not b & 128 or n > 16 * CHUNK or (op > 7 and n > 125):
            raise ValueError('quadro invalido')
        mask = await self.r.readexactly(4)
        data = await self.r.readexactly(n)
        if n:
            data = (int.from_bytes(data, 'big') ^ int.from_bytes((mask * (n // 4 + 1))[:n], 'big')).to_bytes(n, 'big')
        if op == 8:
            self.end = True
        elif op == 9:
            self.frame(10, data)
        elif op < 3:
            self.buf += data

    async def read(self, n):
        while not self.buf and not self.end:
            try:
                await self.fill()
            except asyncio.IncompleteReadError:
                self.end = True
        data, self.buf = self.buf[:n], self.buf[n:]
        return data

    async def readuntil(self, sep):
        while sep not in self.buf:
            if self.end:
                raise asyncio.IncompleteReadError(self.buf, None)
            if len(self.buf) > LINE_MAX:
                raise ValueError('linha longa')
            await self.fill()
        data, _, self.buf = self.buf.partition(sep)
        return data + sep

    def frame(self, op, data):
        n = len(data)
        size = bytes([n]) if n < 126 else b'\x7e' + n.to_bytes(2, 'big') if n < 65536 else b'\x7f' + n.to_bytes(8, 'big')
        self.w.write(bytes([128 | op]) + size + data)

    def write(self, data):
        self.frame(2, data)

    async def drain(self):
        await self.w.drain()

    def close(self):
        if not self.w.is_closing():
            self.frame(8, b'\x03\xe8')
        self.w.close()


async def line(r, seconds):
    data = await asyncio.wait_for(r.readuntil(b'\n'), seconds)
    if len(data) > LINE_MAX:
        raise ValueError('linha longa')
    return data[:-1].decode('ascii')


async def relay(ar, aw, br, bw):
    sent = 0

    async def pump(r, w):
        nonlocal sent
        while True:
            data = await asyncio.wait_for(r.read(CHUNK), RELAY_SILENT_S)
            if not data:
                return
            w.write(data)
            sent += len(data)
            await asyncio.wait_for(w.drain(), RELAY_SILENT_S)
    pumps = [asyncio.ensure_future(pump(ar, bw)), asyncio.ensure_future(pump(br, aw))]
    try:
        await asyncio.wait(pumps, return_when=asyncio.FIRST_COMPLETED)
        for w in (aw, bw):                                        # (o que ja chegou, um "saiu" por exemplo, ainda vai)
            try:
                await asyncio.wait_for(w.drain(), 2)
            except (OSError, asyncio.TimeoutError):
                pass
    finally:
        for p in pumps:
            p.cancel()
        await asyncio.gather(*pumps, return_exceptions=True)
        aw.close()
        bw.close()
    return sent


async def main():
    a = argparse.ArgumentParser()
    a.add_argument('--port', type=int, default=7780)
    a.add_argument('--bind', default=None, help='padrao: todos os enderecos, IPv4 e IPv6')
    a = a.parse_args()
    logging.basicConfig(level=logging.INFO, format='%(asctime)s %(message)s')
    s = Server()
    server = await asyncio.start_server(s.client, a.bind, a.port, limit=CHUNK)
    stop = asyncio.Event()
    try:
        for n in (signal.SIGTERM, signal.SIGINT):
            asyncio.get_running_loop().add_signal_handler(n, stop.set)
    except NotImplementedError:                                   # (Windows)
        pass
    log.info('servidor de salas na porta %d', a.port)
    async with server:
        await stop.wait()


if __name__ == '__main__':
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        pass
