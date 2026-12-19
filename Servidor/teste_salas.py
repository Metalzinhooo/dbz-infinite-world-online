"""Testes do servidor de salas, com conexoes de verdade: python teste_salas.py"""
import asyncio
import os
import unittest

import salas


class Salas(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        self.s = salas.Server()
        self.server = await asyncio.start_server(self.s.client, '127.0.0.1', 0, limit=salas.CHUNK)
        self.port = self.server.sockets[0].getsockname()[1]
        self.open = []

    async def asyncTearDown(self):
        for w in self.open:
            w.close()
        self.server.close()
        await asyncio.sleep(.05)

    async def go(self, text):
        r, w = await asyncio.open_connection('127.0.0.1', self.port)
        self.open.append(w)
        w.write(text.encode())
        return r, w

    async def ask(self, text):
        r, _ = await self.go(text)
        return (await asyncio.wait_for(r.read(), 5)).decode()

    async def line(self, r):
        return (await asyncio.wait_for(r.readline(), 5)).decode()

    async def test_lista_e_fechamento(self):
        self.assertEqual(await self.ask('LIST 4\n'), 'END\n')
        r, w = await self.go('HOST 4 0000ABCD 0 GOKU SAN\n')
        self.assertEqual(await self.line(r), 'OK\n')
        self.assertEqual(await self.ask('LIST 4\n'), 'R 0000ABCD 0 GOKU SAN\nEND\n')
        self.assertEqual(await self.ask('LIST 5\n'), 'END\n')
        w.close()
        await asyncio.sleep(.1)
        self.assertEqual(await self.ask('LIST 4\n'), 'END\n')

    async def ws(self, text, forwarded='9.9.9.9'):
        """Um cliente WebSocket minimo: devolve (enviar, receber)."""
        r, w = await self.go('GET / HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n'
                             'X-Forwarded-For: %s\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n' % forwarded)
        self.assertIn(b's3pPLMBiTxaQ9kYGzzhZRbK+xOo=', await asyncio.wait_for(r.readuntil(b'\r\n\r\n'), 5))

        def send(data, op=2):
            n, m = len(data), os.urandom(4)
            size = bytes([128 | n]) if n < 126 else b'\xfe' + n.to_bytes(2, 'big') if n < 65536 else b'\xff' + n.to_bytes(8, 'big')
            w.write(bytes([128 | op]) + size + m + bytes(c ^ m[i & 3] for i, c in enumerate(data)))

        async def recv():
            a, n = await asyncio.wait_for(r.readexactly(2), 5)
            if n > 125:
                n = int.from_bytes(await r.readexactly(2 if n == 126 else 8), 'big')
            return a & 15, await r.readexactly(n)
        send(text.encode())
        return send, recv

    async def test_websocket(self):
        hs, hr = await self.ws('HOST 4 000000AA 0 WEB\n')
        self.assertEqual(await hr(), (2, b'OK\n'))
        self.assertEqual(self.s.per_ip, {'9.9.9.9': 1})
        hs(b'oi', 9)
        self.assertEqual(await hr(), (10, b'oi'))
        gr, gw = await self.go('JOIN 4 000000AA\n')               # (um direto com um pelo tunel)
        self.assertEqual(await hr(), (2, b'GO\n'))
        hs(b'READY\n')
        self.assertEqual(await self.line(gr), 'GO\n')
        big = os.urandom(200_000)
        hs(big)
        self.assertEqual(await asyncio.wait_for(gr.readexactly(len(big)), 5), big)
        gw.write(big)
        got = b''
        while len(got) < len(big):
            got += (await hr())[1]
        self.assertEqual(got, big)
        gw.close()
        self.assertEqual((await hr())[0], 8)
        await asyncio.sleep(.05)
        self.assertFalse(self.s.per_ip)

    async def test_pagina_comum(self):
        self.assertIn('servidor de salas', await self.ask('GET / HTTP/1.1\r\nHost: x\r\n\r\n'))

    async def test_partida(self):
        hr, hw = await self.go('HOST 4 00000001 1 A\n')
        await self.line(hr)
        gr, gw = await self.go('JOIN 4 00000001\n')
        self.assertEqual(await self.line(hr), 'GO\n')
        self.assertEqual(await self.ask('LIST 4\n'), 'END\n')
        self.assertEqual(await self.ask('JOIN 4 00000001\n'), 'NO\n')
        hw.write(b'P\nREADY\nola')
        self.assertEqual(await self.line(gr), 'GO\n')
        self.assertEqual(await gr.readexactly(3), b'ola')
        big = os.urandom(3_000_000)
        gw.write(big)
        self.assertEqual(await hr.readexactly(len(big)), big)
        gw.write(b'tchau')
        gw.close()
        self.assertEqual(await asyncio.wait_for(hr.read(), 5), b'tchau')
        await asyncio.sleep(.1)
        self.assertEqual((self.s.conns, self.s.per_ip, self.s.rooms), (0, {}, {}))

    async def test_convidado_some_antes(self):
        hr, hw = await self.go('HOST 4 00000002 0 A\n')
        await self.line(hr)
        _, gw = await self.go('JOIN 4 00000002\n')
        await self.line(hr)
        gw.close()
        hw.write(b'READY\n')
        self.assertEqual(await asyncio.wait_for(hr.read(), 5), b'')

    async def test_lixo(self):
        for bad in ('GET / HTTP/1.1\r\n\r\n', 'HOST 4 XYZ 0 A\n', 'HOST 4 00000001 0 nome\x01\n', 'HOST\n', 'HOST 4 00000001  A\n',
                    'JOIN\n', 'x' * 200000, '\n', '\xff\xfe\n'):
            self.assertNotIn('OK\n', await self.ask_reset(bad))
        self.assertEqual(self.s.rooms, {})
        self.assertEqual(await self.ask('LIST 4\n'), 'END\n')

    async def ask_reset(self, text):
        try:
            return await self.ask(text)
        except ConnectionError:
            return ''

    async def test_limite_por_ip(self):
        self.addCleanup(setattr, salas, 'local', salas.local)
        salas.local = lambda ip: False
        for i in range(salas.MAX_ROOMS_PER_IP):
            r, _ = await self.go('HOST 4 0000000%d 0 A\n' % i)
            self.assertEqual(await self.line(r), 'OK\n')
        self.assertEqual(await self.ask('HOST 4 000000FF 0 A\n'), 'NO\n')

    async def test_silencio(self):
        old, salas.FIRST_LINE_S = salas.FIRST_LINE_S, .2
        try:
            self.assertEqual(await self.ask(''), '')
        finally:
            salas.FIRST_LINE_S = old


if __name__ == '__main__':
    unittest.main()
