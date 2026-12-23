"""O transporte: linhas de texto e bytes por TCP, direto ou dentro de um WebSocket."""
import asyncio
import base64
import hashlib

LINE_MAX = 256
HEADERS_MAX = 60
CHUNK = 65536
WS_GUID = '258EAFA5-E914-47DA-95CA-C5AB0DC85B11'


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
        self.r, self.w, self.buf, self.raw, self.end = r, w, b'', b'', False
        self.most = LINE_MAX                                      # (a maior linha que se espera)

    async def fill(self):
        """Le o que houver, ate ter ao menos um quadro inteiro."""
        while not self.frames():
            data = await self.r.read(CHUNK)
            if not data:
                raise asyncio.IncompleteReadError(self.raw, None)
            self.raw += data

    def frames(self):
        """Todos os quadros inteiros que ja chegaram, de uma vez -> quantos."""
        raw, at, count, size, out = self.raw, 0, 0, len(self.raw), []
        while size - at >= 2 and not self.end:
            a, b = raw[at], raw[at + 1]
            op, n, h = a & 15, b & 127, at + 2
            if n > 125:
                h += 2 if n == 126 else 8
                if size < h:
                    break
                n = int.from_bytes(raw[at + 2:h], 'big')
            if not b & 128 or n > 16 * CHUNK or (op > 7 and n > 125):
                raise ValueError('quadro invalido')
            at_data = h + 4
            if size < at_data + n:
                break
            mask, data = raw[h:at_data], raw[at_data:at_data + n]
            if n:
                data = (int.from_bytes(data, 'big') ^ int.from_bytes((mask * (n // 4 + 1))[:n], 'big')).to_bytes(n, 'big')
            at, count = at_data + n, count + 1
            if op == 8:
                self.end = True
            elif op == 9:
                self.frame(10, data)
            elif op < 3:
                out.append(data)
        if count:
            self.raw, self.buf = raw[at:], self.buf + b''.join(out)
        return count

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
            if len(self.buf) > self.most:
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


async def line(r, seconds, most=LINE_MAX):
    if most > LINE_MAX and isinstance(r, WebSocket):
        r.most = most
    data = await asyncio.wait_for(r.readuntil(b'\n'), seconds)
    if len(data) > most:
        raise ValueError('linha longa')
    return data[:-1].decode('ascii')
