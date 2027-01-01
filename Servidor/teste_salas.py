"""Testes do servidor, com conexoes de verdade: python teste_salas.py"""
import io
import hashlib
import contextlib
import base64
import admin
import asyncio
import copy
import json
import logging
import struct
import tempfile
import sqlite3
import os
import re
import time
import unittest

import banco
import comandos
from types import SimpleNamespace
import controle
import decisao
import loja
import painel
import partida
import ranque
import salas
import versao
from cliente import Client, get

logging.disable(logging.CRITICAL)
CFG = ranque.load()
FIXOS = CFG['lobby']['fixos']                                    # (as salas sao dos jogadores: nenhuma e nossa)
CFG['lobby']['fixos'] = ['TORNEIO Z', 'KAME HOUSE']                # (os testes de sala usam uma que fica aberta)


class Clock:
    def __init__(self):
        self.t = 1_800_000_000

    def __call__(self):
        return self.t


class Base(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        c = self.cfg = copy.deepcopy(CFG)
        self.chests, c['loja']['baus'] = c['loja']['baus'], []        # (Baus as poe de volta: sem elas a loja vende solto)
        c['busca'].update(mesmo_ip_ranqueada=True, repetir_rival_s=0, janela_mmr=9999)
        c['partida'].update(reconectar_s=1.5, preparar_s=2)
        c['espectadores']['atraso_ranqueada_s'] = 1
        c['koth']['espera_s'] = .1
        c['contas']['scrypt_n'] = 1024
        c['integridade'].update(par_dia_cheio=99, par_dia_max=99)
        self.clock = Clock()
        self.s = salas.Server(c, clock=self.clock)
        self.server = await asyncio.start_server(self.s.client, '127.0.0.1', 0, limit=salas.CHUNK)
        self.port = self.server.sockets[0].getsockname()[1]
        self.beat = asyncio.ensure_future(self.s.clock())
        self.all = []

    async def asyncTearDown(self):
        for c in self.all:
            c.close()
        self.beat.cancel()
        self.server.close()
        await asyncio.sleep(.05)

    def who(self, name, **k):
        self.all.append(Client(self.port, name, **k))
        return self.all[-1]

    async def room(self, a, b, host='0000ABCD|1|3|SALA|'):
        wait = asyncio.ensure_future(a.wait('HOST ' + host))
        while host[:8] not in self.s.rooms:
            await asyncio.sleep(.01)
        y = await b.wait('JOIN %s|%s' % (host[:8], host.rpartition('|')[2]))
        return await wait, y

    async def queue(self, a, b, kind='R'):
        both = asyncio.gather(a.wait('QUEUE ' + kind), b.wait('QUEUE ' + kind))
        while not both.done():                                    # (sem esperar o relogio de 1 s)
            self.s.matchmake()
            await asyncio.sleep(.01)
        return await both

    async def fight(self, x, y, winner, steps=1000):
        """Uma luta inteira, winner: 0 ou 1, o lado; -1 empate."""
        for s in (x, y):
            s.begin()
            s.play(10)
            s.fight()
            s.result(winner, 5 if steps < 10 else 8)
        await self.gone(x.mid)

    async def choose(self, x, y, a, b):
        """O menu depois da luta: os dois confirmam -> o destino (o mesmo nos dois lados)."""
        for s in (x, y):
            s.board = s.decision = None
            await s.see(lambda s: s.board)
        for s, row in ((x, a), (y, b)):
            s.vote(row)
        for s in (x, y):
            await s.see(lambda s: s.decision)
        self.assertEqual(x.decision, y.decision)
        return x.decision[2]

    async def gone(self, mid, seconds=5):
        end = time.monotonic() + seconds
        m = self.s.matches.get(mid)
        while m and not m.settled and not m.over and time.monotonic() < end:
            await asyncio.sleep(.01)

    async def ranked(self, a, b, win=True):
        """Uma ranqueada em que a vence (ou perde)."""
        x, y = await self.queue(a, b)
        await self.fight(x, y, x.side if win else y.side)
        x.send(partida.BYE), y.send(partida.BYE)
        x.w.close(), y.w.close()
        while x.mid in self.s.matches:
            await asyncio.sleep(.01)

    def rank(self, c):
        return self.s.bank.rating(c.pid)


class Salas(Base):
    async def test_conta_persistente(self):
        a = self.who('GOKU')
        m = await a.session()
        self.assertEqual((await m.block('PROF', 'PROF'))[0].split('|')[1], 'GOKU')
        pid, token = a.pid, a.token
        m = await a.session()                                     # (a mesma conta, outra conexao)
        self.assertEqual(a.pid, pid)
        a.token = 'x' * 32
        with self.assertRaisesRegex(ValueError, 'ERR LOGIN'):
            await a.login()
        self.assertNotIn(token, str([tuple(r) for t in ('players', 'keys') for r in self.s.bank.all('SELECT * FROM ' + t)]))
        self.assertEqual(await m.ask('NAME goku'), 'NO NAME')
        self.assertEqual(await m.ask('NAME VEGETA'), 'OK NAME')
        self.assertEqual(await m.ask('NAME GOHAN'), 'NO DAY')

    async def test_partida_completa(self):
        a, b = self.who('GOKU'), self.who('VEGETA')
        x, y = await self.room(a, b)
        self.assertEqual((x.side, y.side), (0, 1))
        x.begin(), y.begin()
        self.assertEqual([(await y.recv())[0] for _ in range(3)], [partida.HELLO, partida.REGION, partida.GO])
        x.play(50, 1), y.play(50)
        pads = [await y.recv() for _ in range(50)]
        self.assertEqual([struct.unpack('<I', p[:4])[0] for _, p in pads], list(range(50)))
        x.hash(9), y.hash(9)
        for winner in (0, 1, -1):                                 # (varias lutas na mesma sala)
            x.fight(), y.fight(), x.result(winner, 40), y.result(winner, 40)
            await self.choose(x, y, decisao.REMATCH, decisao.REMATCH)
            x.play(20), y.play(20)
        p = [self.s.bank.player(c.pid) for c in (a, b)]
        self.assertEqual([(q['w'], q['l'], q['d']) for q in p], [(1, 1, 1), (1, 1, 1)])
        self.assertEqual(self.s.bank.all('SELECT * FROM ranks'), [])          # (sala nao da RP)
        x.send(partida.BYE)
        self.assertEqual(await y.until('END'), 'END saiu')
        await asyncio.sleep(.1)
        self.assertEqual((self.s.rooms, self.s.matches), ({}, {}))

    async def test_lista_senha_codigo_lotada(self):
        a, b, c = self.who('A'), self.who('B'), self.who('C')
        wait = asyncio.ensure_future(a.wait('HOST 00000001|1|3|COM SENHA|XYZ'))
        wait2 = asyncio.ensure_future(b.wait('HOST 00000002|0|3|PRIVADA|'))
        await asyncio.sleep(.2)
        m = await c.session()
        rooms = await m.block('ROOMS', 'ROOMS')
        self.assertEqual(len(rooms), 2)                           # (a privada nao aparece)
        f = rooms[1][2:].split('|')
        self.assertEqual((f[0], f[1], f[2], f[6], f[7]), ('00000001', '1', '1', 'A', 'COM SENHA'))
        self.assertEqual(await c.wait('JOIN 00000001|ABC'), 'NO PASS')
        self.assertEqual(await c.wait('JOIN 99999|'), 'NO GONE')
        self.assertEqual(await a.wait('JOIN 00000001|XYZ'), 'NO SELF')
        y = await c.wait('JOIN %s|' % b.code)                     # (pelo codigo de convite)
        x = await wait2
        self.assertEqual(x.mid, y.mid)
        d, e = self.who('D'), self.who('E')
        y = await d.wait('JOIN 00000001|XYZ')
        await wait
        self.assertEqual(await e.wait('JOIN 00000001|XYZ'), 'NO FULL')
        self.assertEqual((await (await e.session()).block('ROOMS', 'ROOMS'))[1].split('|')[2], '2')
        self.assertEqual(await d.wait('QUEUE C'), 'NO BUSY')      # (ja esta numa partida)

    async def test_salas_simultaneas_isoladas(self):
        sides = []
        for n in range(10):
            sides.append(await self.room(self.who('H%d' % n), self.who('G%d' % n), '%08X|1|3|S%d|' % (n + 1, n)))
        for n, (x, y) in enumerate(sides):
            x.begin(), y.begin(), x.play(n + 1), y.play(n + 1)
        await asyncio.sleep(.3)
        self.assertEqual([self.s.matches[x.mid].got for x, _ in sides], [[n + 1] * 2 for n in range(10)])
        sides[3][0].send(partida.BYE)
        await asyncio.sleep(.1)
        self.assertEqual(len(self.s.matches), 9)
        sides[4][0].play(5), sides[4][1].play(5)
        await asyncio.sleep(.1)
        self.assertEqual(self.s.matches[sides[4][0].mid].got, [10, 10])

    async def test_dono_some(self):
        a, b = self.who('A'), self.who('B')
        wait = asyncio.ensure_future(a.wait('HOST 00000001|1|3|S|'))
        await asyncio.sleep(.1)
        a.close()
        await asyncio.sleep(.1)
        self.assertEqual(self.s.rooms, {})
        self.assertEqual(await b.wait('JOIN 00000001|'), 'NO GONE')
        with self.assertRaises((EOFError, OSError)):
            await wait

    async def test_quick_match(self):
        a, b, c = self.who('A'), self.who('B'), self.who('C')
        x, y = await self.queue(a, b, 'C')
        self.assertEqual((x.mid, x.flags), (y.mid, 188))
        wait = asyncio.ensure_future(c.wait('HOST 00000001|1|3|S|'))
        await asyncio.sleep(.2)
        d = await self.who('D').wait('QUEUE C')                   # (uma sala aberta serve)
        self.assertEqual((await wait).mid, d.mid)

    async def test_ligacao_direta(self):
        """O endereco de um jogo vai para o outro como veio; de outro tamanho, a conexao de quem mandou cai."""
        x, y = await self.queue(self.who('A'), self.who('B'), 'C')
        self.assertEqual(x.flags & 8, 8)
        x.send(partida.PEER, bytes(range(20)))
        kind = None
        while kind != partida.PEER:
            kind, data = await y.recv(5)
        self.assertEqual(data, bytes(range(20)))
        y.send(partida.PEER, b'x' * 21)
        with self.assertRaises((EOFError, OSError, asyncio.IncompleteReadError)):
            while True:
                await y.recv(5)

    async def test_atraso_pelo_ping_tipico(self):
        class P:
            rtt = 35
        self.assertEqual(self.s.delay_for(P, P), 5)

    async def test_atraso_da_ligacao_direta(self):
        """O dono diz HELLO de novo com o atraso medido: vai para o rival e para quem assiste; no meio da luta, nao."""
        x, y = await self.queue(self.who('A'), self.who('B'), 'C')
        m = self.s.matches[x.mid]
        m.delay = 6

        def hello(d):
            return struct.pack('<III12s', 0x4f4e4944, 6, d, b'A')
        self.assertEqual(x.flags & 16, 16)
        host, other = (x, y) if x.side == 0 else (y, x)
        other.send(partida.HELLO, hello(1))                       # (so o dono escolhe)
        host.send(partida.HELLO, hello(6))
        host.send(partida.HELLO, hello(3))
        host.send(partida.REGION, b'\1\2\3\4' + b'x' * 100), host.send(partida.GO)
        self.assertEqual([(await other.recv())[1] for _ in range(2)], [hello(6), hello(3)])
        self.assertEqual((m.delay, m.hello), (3, hello(3)))
        host.play(8, 1, True), other.play(8, 1, True)
        await host.see(lambda s: m.begun)
        host.send(partida.HELLO, hello(2))
        host.play(8, 1, True)
        kinds = []
        while kinds.count(partida.PAD) < 16:
            kinds.append((await other.recv())[0])
        self.assertNotIn(partida.HELLO, kinds)
        self.assertEqual((m.delay, m.got[host.side]), (3, 16))

    async def test_transformacoes_na_1_8(self):
        """As regras 3 (1.8) tiravam as transformacoes: o convidado que as diz chega ao dono sem elas; o resto passa igual."""
        x, y = await self.queue(self.who('A'), self.who('B'), 'C')
        host, other = (x, y) if x.side == 0 else (y, x)

        def hello(d):
            return struct.pack('<III12s', 0x4f4e4944, 6, d, b'A')
        for said, heard in ((0x80010F73, 0x80010F43), (0x33, 3), (0xC3, 0xC3), (0x43, 0x43), (3, 3)):
            other.send(partida.HELLO, hello(said))
            self.assertEqual(await host.recv(), (partida.HELLO, hello(heard)))
        host.send(partida.HELLO, hello(0x73))                     # (so o convidado as diz)
        self.assertEqual(await other.recv(), (partida.HELLO, hello(0x73)))

    async def test_controles_juntos_ou_partidos(self):
        """O mesmo chega ao rival e a plateia, venham os controles um a um, varios juntos ou cortados ao meio."""
        x, y = await self.queue(self.who('A', forwarded='9.9.9.1'), self.who('B', forwarded='9.9.9.2'), 'C')
        m = self.s.matches[x.mid]
        x.begin()
        x.play(64, 1, True), y.play(3, 1), y.play(61, 1, True)
        raw = b''.join(partida.frame(partida.PAD, struct.pack('<II4B', 64 + i, i, 1, 2, 3, 4)) for i in range(8))
        for i in range(0, len(raw), 7):                           # (cada pedaco noutro quadro)
            x.w.write(raw[i:i + 7])
        y.play(8, 1, True)
        got = []
        while len(got) < 72:
            kind, d = await y.recv()
            if kind == partida.PAD:
                got.append(d)
        self.assertEqual([struct.unpack('<I', d[:4])[0] for d in got], list(range(72)))
        self.assertEqual(b''.join(partida.frame(partida.PAD, d) for d in got[64:]), raw)
        await x.see(lambda s: m.spec_n == 72)
        self.assertEqual((m.got, m.pads), ([72, 72], [[], []]))
        x.send(partida.PAD, struct.pack('<IQ', 90, 0))            # (faltam passos: a conexao cai)
        with self.assertRaises((EOFError, OSError, asyncio.IncompleteReadError)):
            while True:
                await x.recv(5)

    async def test_controles_compactados(self):
        """PADS chega igual a quem entende e um a um a quem nao; repetidos nao contam; torto ou com falha, cai."""
        x, y = await self.queue(self.who('A'), self.who('B'), 'C')
        m = self.s.matches[x.mid]
        self.assertEqual(x.flags & 32, 32)
        x.pack(12, 1), y.play(12, 1, True)                        # (y e um jogo de antes)
        got = []
        while len(got) < 12:
            kind, d = await y.recv()
            self.assertEqual(kind, partida.PAD)
            got.append(d[4:])
        self.assertEqual(got, [struct.pack('<I4B', i // 7 % 5 << 4, 128, 128, 128, 128) for i in range(12)])
        y.pack(0)                                                 # (agora ele diz que entende)
        y.pack(6, 1)
        await y.see(lambda s: m.got[y.side] == 18) if m.got[y.side] == 18 else await asyncio.sleep(.2)
        x.step = 6
        x.pack(12, 1)                                             # (6 repetidos e 6 novos, como depois de uma queda)
        kind = None
        while kind != partida.PADS:
            kind, d = await y.recv()
        self.assertEqual((partida.unpack(d)[0], len(partida.unpack(d)[1])), (6, 12))
        self.assertEqual((m.got, m.pads, m.spec_n), ([18, 18], [[], []], 18))
        for bad in (b'', b'\0\0\0\0\1', b'\0\0\0\0\1\0', b'\0\0\0\0\1\2' + b'x' * 8, b'\0\0\0\0\1\1' + b'x' * 7, b'\0\0\0\0\1\1' + b'x' * 9):
            with self.assertRaises(ValueError):
                partida.unpack(bad)
        x.step = 40
        x.pack(1)
        with self.assertRaises((EOFError, OSError, asyncio.IncompleteReadError)):
            while True:
                await x.recv(5)

    async def test_quem_se_cala_cai(self):
        """Uma conexao aberta que nao diz mais nada e fechada pelo relogio."""
        x, y = await self.queue(self.who('A'), self.who('B'), 'C')
        m = self.s.matches[x.mid]
        x.begin(), y.begin(), x.play(5), y.play(5)
        await x.see(lambda s: m.begun)
        m.heard[x.side] -= 60
        self.assertIn('AWAY', await y.until('AWAY', 5))
        self.assertTrue(m.away[x.side])

    async def test_copia_do_banco(self):
        with tempfile.TemporaryDirectory() as f:
            b = banco.Bank(os.path.join(f, 'online.db'), self.cfg, self.clock)
            b.create('GOKU', 'x')
            salas.copy(os.path.join(f, 'online.db'), os.path.join(f, 'copia.db'))
            c = sqlite3.connect(os.path.join(f, 'copia.db'))
            self.assertEqual(c.execute('SELECT name FROM players').fetchall(), [('GOKU',)])
            c.close(), b.db.close()

    async def test_fila_cheia_nao_repete_pedidos(self):
        """Com muita gente na fila, o banco responde uma vez por jogador."""
        class P:
            rtt, region, ip, blocked, last_rival = 20, 'BR', '', (), ''
        seats, asked = [], []
        for i in range(40):
            p = P()
            p.pid = str(i)
            s = type('S', (), {})()
            s.p, s.kind, s.since, s.near = p, 'C', time.monotonic(), False
            seats.append(s)
        self.s.bank.rating = lambda pid: asked.append(pid) or {'mmr': 1500, 'rd': 350}
        known = {}
        for i, a in enumerate(seats):
            for b in seats[:i]:
                self.assertIsNotNone(self.s.cost(a, b, time.monotonic(), known))
        self.assertEqual(len(asked), 40)

    async def test_quem_fica_volta_a_fila(self):
        a, b, c = self.who('A'), self.who('B'), self.who('C')
        go = asyncio.ensure_future(a.wait('QUEUE C', ready=False))
        wait = asyncio.ensure_future(b.wait('QUEUE C'))
        await go
        a.last.close()                                            # (sumiu na hora de comecar)
        y = await c.wait('QUEUE C')
        self.assertEqual((await wait).mid, y.mid)

    async def test_reconexao(self):
        a, b = self.who('A'), self.who('B')
        x, y = await self.queue(a, b)
        x.begin(), y.begin(), x.play(20), y.play(20)
        await asyncio.sleep(.1)
        x.w.close()
        self.assertTrue((await y.until('AWAY')).startswith('AWAY'))
        self.assertEqual(await b.wait('RESUME %s %s' % (x.mid, x.token)), 'NO GONE')      # (a chave e de A)
        x2 = await a.wait('RESUME %s %s' % (x.mid, x.token))
        self.assertEqual(await y.until('BACK'), 'BACK')
        x2.step = 18                                              # (repete o que pode ter-se perdido, e segue)
        x2.play(22), y.play(20)
        await asyncio.sleep(.1)
        self.assertEqual(self.s.matches[x.mid].got, [40, 40])
        x2.result(x.side, 30), y.result(x.side, 30)
        await asyncio.sleep(.1)
        self.assertEqual([self.rank(a)['w'], self.rank(b)['l']], [1, 1])

    async def test_abandono(self):
        a, b = self.who('A'), self.who('B')
        x, y = await self.queue(a, b)
        x.begin(), y.begin(), x.play(20), y.play(20)
        await asyncio.sleep(.1)
        x.w.close()
        self.assertEqual(await y.until('END'), 'END saiu')
        self.assertEqual([self.rank(a)['l'], self.rank(b)['w']], [1, 1])
        self.assertGreater(self.s.bank.locked(a.pid), 60)
        self.assertEqual(self.s.bank.locked(b.pid), 0)
        self.assertTrue((await a.wait('QUEUE R')).startswith('NO LOCKED'))

    async def test_queda_dos_dois_nao_pune(self):
        a, b = self.who('A'), self.who('B')
        x, y = await self.queue(a, b)
        x.begin(), y.begin(), x.play(20), y.play(20)
        await asyncio.sleep(.1)
        x.w.close(), y.w.close()
        await asyncio.sleep(2)
        self.assertEqual([self.rank(c)['games'] for c in (a, b)], [0, 0])
        self.assertEqual(self.s.bank.locked(a.pid) + self.s.bank.locked(b.pid), 0)
        self.assertEqual(self.s.bank.one('SELECT winner, reason FROM matches')[:], (-2, 'queda'))

    async def test_servidor_parando_nao_pune(self):
        a, b = self.who('A'), self.who('B')
        x, y = await self.queue(a, b)
        x.begin(), y.begin(), x.play(20), y.play(20)
        await asyncio.sleep(.1)
        self.s.shutdown()
        self.assertEqual(await x.until('END'), 'END servidor')
        self.assertEqual(self.rank(a)['games'] + self.rank(b)['games'], 0)

    async def test_pelo_tunel(self):
        a, b = self.who('A', forwarded='9.9.9.1'), self.who('B', forwarded='9.9.9.2')
        x, y = await self.room(a, b)
        x.begin(), y.begin(), x.play(300, 1), y.play(300)
        n = 0
        while n < 300:
            n += (await y.recv())[0] == partida.PAD
        self.assertEqual({p.ip for p in self.s.players.values()}, {'9.9.9.1', '9.9.9.2'})

    async def test_versao_1_0_ainda_joga(self):
        r, w = await asyncio.open_connection('127.0.0.1', self.port)
        w.write(b'HOST 4 0000ABCD 0 GOKU SAN\n')
        self.assertEqual(await r.readline(), b'OK\n')
        r2, w2 = await asyncio.open_connection('127.0.0.1', self.port)
        w2.write(b'LIST 4\n')
        self.assertEqual(await r2.read(), b'R 0000ABCD 0 GOKU SAN\nEND\n')
        r3, w3 = await asyncio.open_connection('127.0.0.1', self.port)
        w3.write(b'JOIN 4 0000ABCD\n')
        self.assertEqual(await r.readline(), b'GO\n')
        w.write(b'READY\n')
        self.assertEqual(await r3.readline(), b'GO\n')
        w3.write(b'ola')
        self.assertEqual(await r.readexactly(3), b'ola')
        for q in (w, w2, w3):
            q.close()


class Decisao(Base):
    """O menu de duas setas: o que o servidor aceita e decide."""
    async def after(self, kind='C', winner=0):
        n = self.pairs = getattr(self, 'pairs', 0) + 1
        a, b = self.who('A%d' % n), self.who('B%d' % n)
        x, y = await self.queue(a, b, kind)
        if x.side:
            a, b, x, y = b, a, y, x
        await self.fight(x, y, winner)
        for s in (x, y):
            await s.see(lambda s: s.board)
        return a, b, x, y

    async def again(self, x, y, winner=0):
        for s in (x, y):
            s.board = None
            s.play(40), s.fight(), s.result(winner, 30, h=s.step)
        for s in (x, y):
            await s.see(lambda s: s.board)

    def test_regras(self):
        R, C, L, M = range(4)
        want = {(R, R): R, (C, C): C, (R, C): C, (L, L): L, (R, L): L, (C, L): L, (M, M): M, (R, M): M, (C, M): M, (L, M): M,
                (R, 255): L, (255, 255): L, (M, 255): M, (L, 255): L}
        for (a, b), flow in want.items():
            self.assertEqual((decisao.outcome(a, b), decisao.outcome(b, a)), (flow, flow), (a, b))

    async def test_as_setas_e_as_confirmacoes_chegam_aos_dois(self):
        a, b, x, y = await self.after()
        self.assertEqual(x.board[0], y.board[0])                  # (o mesmo menu)
        for s in (x, y):
            s.vote(0, False)
        x.vote(2, False), y.vote(3, False), x.vote(1, False)      # (ao mesmo tempo)
        for s in (x, y):
            await s.see(lambda s: s.board[2:4] == (1, 3))
            self.assertEqual(s.board[4], 0)
        y.vote(3)
        for s in (x, y):
            await s.see(lambda s: s.board[4] == 2)
        y.vote(0)                                                 # (confirmado: a seta nao anda mais)
        y.vote(0, False)                                          # (desfaz, sem andar)
        await x.see(lambda s: s.board[4] == 0)
        self.assertEqual(x.board[2:4], (1, 3))
        self.assertIsNone(x.decision)

    async def test_todas_as_combinacoes(self):
        a, b, x, y = await self.after()
        R, C, L, M = range(4)
        for one, two, flow in ((R, R, R), (C, C, C), (R, C, C), (C, R, C), (R, R, R)):
            x.vote(one), y.vote(two)
            for s in (x, y):
                n = len(s.decisions)
                await s.see(lambda s: len(s.decisions) > n or s.decision and s.decision[0] == s.board[0])
            self.assertEqual((x.decision, x.decision[2]), (y.decision, flow))
            self.assertGreater(x.decision[5], x.step)             # (um passo que nenhum dos dois ja deu)
            await self.again(x, y)
        x.vote(R), y.vote(L)
        for s in (x, y):
            await s.see(lambda s: s.decision[2] == L)
        self.assertEqual(x.decision, y.decision)
        self.assertEqual(len({d[0] for d in x.decisions}), 6)     # (um numero por decisao)
        self.assertEqual(self.s.bank.player(a.pid)['w'], 6)       # (cada luta contada uma vez)
        x.send(partida.BYE)
        await asyncio.sleep(.1)
        self.assertEqual(self.s.matches, {})

    async def test_menu_principal_prevalece(self):
        for one, two in ((3, 0), (2, 3), (3, 3)):
            a, b, x, y = await self.after()
            x.vote(one), y.vote(two)
            for s in (x, y):
                await s.see(lambda s: s.decision)
            self.assertEqual((x.decision, x.decision[2], x.decision[3:5]), (y.decision, 3, (one, two)))
            x.send(partida.BYE), y.send(partida.BYE)
            await asyncio.sleep(.1)

    async def test_ranqueada_uma_revanche(self):
        a, b, x, y = await self.after('R')
        self.assertEqual((x.board[6:8], y.board[6:8]), ((1, 13 | 15 << 4), (1, 15 | 13 << 4)))       # (quem venceu nao troca de lutador)
        x.vote(1)
        await y.see(lambda s: s.board[2] == 1)
        self.assertEqual(y.board[4], 0)                           # (nem que o jogo dele peca)
        x.vote(0)
        await y.see(lambda s: s.board[4] == 1)
        self.assertEqual(self.s.matches[x.mid].rematches, 0)      # (um so nao gasta o direito)
        x.vote(0, False), x.vote(0), y.vote(0)
        for s in (x, y):
            await s.see(lambda s: s.decision)
        self.assertEqual(x.decision[2], 0)
        await self.again(x, y, 1)
        self.assertEqual(y.board[6:8], (0, 12))                   # (so sobram sair e menu)
        x.vote(0), y.vote(0), x.vote(1), y.vote(1)                # (nao passa do limite)
        await asyncio.sleep(1.2)
        while x.board[4]:
            await x.recv()
        self.assertEqual((x.board[4], len(x.decisions)), (0, 1))
        x.vote(2), y.vote(2)
        await x.see(lambda s: len(s.decisions) == 2)
        rows = self.s.bank.all('SELECT id, fight, winner FROM matches ORDER BY fight')
        self.assertEqual([tuple(r) for r in rows], [(x.mid, 0, 0), (x.mid, 1, 1)])
        self.assertEqual([self.rank(c)['games'] for c in (a, b)], [2, 2])
        self.assertEqual([(self.rank(c)['w'], self.rank(c)['l']) for c in (a, b)], [(1, 1), (1, 1)])

    async def test_ranqueada_so_quem_perdeu_troca(self):
        a, b, x, y = await self.after('R')
        for c in (a, b):
            self.s.bank.run('UPDATE ranks SET placed=1, games=9, rp=2000, streak=0 WHERE player=?', c.pid)
        x.vote(0), y.vote(1)
        for s in (x, y):
            await s.see(lambda s: s.decision)
        self.assertEqual((x.decision, x.decision[2]), (y.decision, 1))       # (o que perdeu quis outro: os dois vao a escolha)
        await self.again(x, y, 1)
        pts = [t for t in x.said if t.startswith('PTS ')]
        self.assertEqual([len(t.split()) for t in pts], [8, 8])
        d0, d1, b0, b1, *_ = map(int, pts[-1].split()[1:])
        self.assertTrue(d0 < 0 < b1 < d1 and b0 == 0 and d1 > -d0, pts)      # (a revanche rende mais do que custa)
        self.assertEqual([self.rank(c)['rp'] for c in (a, b)], [2000 + d0, 2000 + d1])
        self.assertEqual(pts, [t for t in y.said if t.startswith('PTS ')])

    async def test_empate_ranqueado_os_dois_trocam(self):
        for winner, keeps in ((-1, -1), (0, 0), (1, 1)):
            v = decisao.Vote(0, 1, self.cfg['revanche'], keeps=winner)
            self.assertEqual([v.allowed(1, s) for s in (0, 1)], [s != keeps for s in (0, 1)])

    async def test_resultado_sem_decisao_nao_vale(self):
        a, b, x, y = await self.after('R')
        x.result(0, 4), y.result(0, 4)                            # (outra vitoria, sem revanche)
        await asyncio.sleep(.2)
        self.assertEqual(self.rank(a)['games'], 1)

    async def test_pedidos_repetidos_velhos_e_da_seta_do_outro(self):
        a, b, x, y = await self.after()
        old = x.board[0]
        x.vote(0, seq=5), x.vote(0, seq=5), x.vote(0, seq=5), x.vote(3, seq=4)       # (repetidos, e um atrasado)
        await y.see(lambda s: s.board[4] == 1)
        self.assertEqual(y.board[2], 0)
        self.assertEqual(y.board[3], 0)                           # (nada do que A manda mexe na seta de B)
        y.vote(0)
        for s in (x, y):
            await s.see(lambda s: s.decision)
        x.vote(3, vid=old, seq=90), y.vote(3, vid=old, seq=90)    # (decidido: tarde demais)
        await self.again(x, y)
        x.vote(3, vid=old, seq=91), y.vote(3, vid=old, seq=91), x.vote(9, seq=92)     # (da votacao de antes; uma linha que nao existe)
        await asyncio.sleep(.1)
        v = self.s.matches[x.mid].vote
        self.assertEqual((v.ok, v.row, len(x.decisions)), ([False, False], [0, 0], 1))

    async def test_queda_durante_o_menu(self):
        for kind in 'CR':
            a, b, x, y = await self.after(kind)
            y.vote(0)
            await asyncio.sleep(.05)
            x.w.close()
            self.assertEqual(await y.until('END'), 'END saiu')
            self.assertIsNone(y.decision)                         # (nenhuma revanche comeca)
            self.assertEqual(self.s.bank.locked(a.pid), 0)        # (a luta ja tinha acabado: sem punicao)
        self.assertEqual([self.rank(c)['games'] for c in (a, b)], [1, 1])

    async def test_prazo(self):
        self.cfg['revanche'].update(espera_s=2, abrir_s=1)
        a, b, x, y = await self.after()
        x.vote(0), y.vote(1, False)
        for s in (x, y):
            await s.see(lambda s: s.decision)
        self.assertEqual((x.decision, x.decision[2:5]), (y.decision, (2, 0, 255)))

    async def test_abandono_na_revanche(self):
        a, b, x, y = await self.after('R')
        x.vote(0), y.vote(0)
        for s in (x, y):
            await s.see(lambda s: s.decision)
            s.play(30)
        await asyncio.sleep(.1)
        x.send(partida.BYE)
        await y.until('END')
        rows = self.s.bank.all('SELECT fight, winner, reason FROM matches ORDER BY fight')
        self.assertEqual([tuple(r) for r in rows], [(0, 0, 'luta'), (1, 1, 'abandono')])


class Ranqueadas(Base):
    async def test_colocacao_promocao_rebaixamento_ranking(self):
        a, b = self.who('A'), self.who('B')
        m = await a.session()
        for n in range(5):
            self.assertEqual(self.rank(a)['placed'] if n else 0, 0)
            await self.ranked(a, b)
            p = (await m.block('PROF', 'PROF'))[0][5:].split('|')
            self.assertEqual(int(p[18]), n + 1)
            self.assertEqual(p[4] == '-1', n < 4)                 # (patente so depois da quinta)
        self.assertTrue(self.rank(a)['placed'] and self.rank(b)['placed'])
        self.assertGreater(self.rank(a)['rp'], self.rank(b)['rp'])
        self.assertLessEqual(self.rank(a)['rp'], 3000)
        top = await m.block('TOP -- 0', 'TOP')
        self.assertEqual([t.split('|')[2] for t in top[1:]], ['A', 'B'])
        # ganho, perda e promocao, do lado de quem perdia
        self.s.bank.run('UPDATE ranks SET rp=2350, mmr=1500, rd=80')          # (perto um do outro, e de uma patente)
        low, seen = self.rank(b)['rp'], set()
        n = await b.session()
        for _ in range(12):
            before = self.rank(b)['rp']
            await self.ranked(b, a)
            last = (await n.ask('LAST', 'LAST'))[5:].split('|')
            self.assertEqual((last[1], int(last[2])), ('W', self.rank(b)['rp'] - before))
            self.assertGreater(int(last[2]), 0)
            seen.add('up' if (int(last[4]), int(last[5])) < (int(last[6]), int(last[7])) else '')
            if 'up' in seen and self.rank(b)['rp'] > self.rank(a)['rp']:
                break
        self.assertIn('up', seen)
        self.assertEqual([t.split('|')[2] for t in (await m.block('TOP -- 0', 'TOP'))[1:]], ['B', 'A'])
        down = False
        for _ in range(30):
            await self.ranked(b, a, win=False)
            last = (await n.ask('LAST', 'LAST'))[5:].split('|')
            self.assertLess(int(last[2]), 0)
            if (int(last[4]), int(last[5])) > (int(last[6]), int(last[7])):
                down = True
                break
        self.assertTrue(down)
        self.assertGreater(self.s.bank.player(b.pid)['peak'], self.rank(b)['rp'])       # (a maior patente fica)
        h = await n.block('PROF', 'PROF')
        self.assertTrue(h[1].startswith('H R|L|-'))
        self.assertEqual(low >= 0, True)

    async def test_temporada(self):
        a, b = self.who('A'), self.who('B')
        for _ in range(5):
            await self.ranked(a, b)
        self.s.bank.run('UPDATE ranks SET rp=10100, peak=10100, mmr=2400 WHERE player=?', a.pid)
        self.assertFalse(self.s.bank.season_check())
        self.clock.t += 61 * 86400
        self.assertTrue(self.s.bank.season_check())
        self.assertEqual(self.s.bank.season, 2)
        self.assertEqual([tuple(r) for r in self.s.bank.all('SELECT season, player, pos, rp, rank FROM finals WHERE pos=1')], [(1, a.pid, 1, 10100, 12)])
        r = self.rank(a)
        self.assertEqual((r['games'], r['placed'], r['rp'], round(r['mmr'])), (0, 0, 6060, 2040))         # (reset parcial)
        self.assertEqual(self.s.bank.one('SELECT COUNT(*) FROM matches')[0], 5)                          # (historico fica)
        m = await a.session()
        s = await m.block('SEASON', 'SEASON')
        self.assertTrue(s[0].startswith('SEASON 2|'))
        self.assertIn('W CAMPEAO Z S1', s)
        self.assertIn('W LENDA VIVA S1', s)
        self.assertEqual(await m.ask('TITLE LENDA VIVA S1'), 'OK TITLE')
        self.assertEqual(await m.ask('TITLE CAMPEAO Z S9'), 'NO TITLE')
        old = await m.block('TOP -- 0 1', 'TOP')                  # (o ranking da temporada que acabou)
        self.assertTrue(old[0].startswith('TOP --|0|2'))
        self.assertTrue(old[1].startswith('R 1|%s|A|12|' % a.pid))
        self.assertTrue((await m.block('TOP -- 0', 'TOP'))[0].startswith('TOP --|0|0'))
        self.assertFalse(self.s.bank.season_check())

    async def test_matchmaking(self):
        c, t = self.cfg['busca'], time.monotonic()

        def seat(p, since, kind='R'):
            s = salas.Seat.__new__(salas.Seat)
            s.p, s.kind, s.since, s.near = p, kind, since, False
            return s
        self.cfg['busca'].update(mesmo_ip_ranqueada=False, repetir_rival_s=45, janela_mmr=120)
        ps = []
        for n, (mmr, region) in enumerate([(1500, 'SA'), (1540, 'SA'), (2300, 'SA'), (1500, 'AS')]):
            pid = self.s.bank.create('P%d' % n, '')
            p = salas.Player(self.s.bank.player(pid), '9.9.9.%d' % n)
            p.region, p.rtt = region, 40
            self.s.bank.rating(pid)
            self.s.bank.run('UPDATE ranks SET mmr=?, rd=60 WHERE player=?', mmr, pid)
            ps.append(p)
        near, far, region = (self.s.cost(seat(ps[0], t), seat(ps[i], t), t) for i in (1, 2, 3))
        self.assertIsNotNone(near)
        self.assertEqual((far, region), (None, None))
        self.assertIsNotNone(self.s.cost(seat(ps[0], t - 70), seat(ps[2], t - 70), t))                   # (esperar abre a busca)
        self.assertIsNotNone(self.s.cost(seat(ps[0], t - 25), seat(ps[3], t - 25), t))
        ps[1].rtt = 400
        self.assertIsNone(self.s.cost(seat(ps[0], t), seat(ps[1], t), t))
        ps[1].rtt, ps[1].ip = 40, ps[0].ip
        self.assertIsNone(self.s.cost(seat(ps[0], t), seat(ps[1], t), t))                                # (a mesma casa)
        self.assertIsNotNone(self.s.cost(seat(ps[0], t, 'C'), seat(ps[1], t, 'C'), t))
        ps[1].ip, ps[0].last_rival, ps[0].last_at = 'x', ps[1].pid, t
        self.assertIsNone(self.s.cost(seat(ps[0], t), seat(ps[1], t), t))
        ps[0].last_rival = None
        only = seat(ps[0], t - 25)
        only.near = True                                          # (so a propria regiao, por mais que espere)
        self.assertIsNone(self.s.cost(only, seat(ps[3], t - 25), t))
        self.assertEqual(c['repetir_rival_s'], 45)

    async def test_curva_do_rating(self):
        c = self.cfg['rating']
        even = ranque.rp_change(c, 2400, 1500, 60, 1500, 60, 1)
        self.assertGreater(ranque.rp_change(c, 2400, 1500, 60, 1800, 60, 1), even)                       # (vencer o mais forte vale mais)
        self.assertLess(ranque.rp_change(c, 2400, 1500, 60, 1200, 60, 1), even)
        self.assertLess(ranque.rp_change(c, 2400, 1500, 60, 1200, 60, 0), ranque.rp_change(c, 2400, 1500, 60, 1800, 60, 0))
        # a revanche vale mais para quem a vence, e nao custa mais para quem a perde
        self.assertEqual(ranque.bonus(c, 24, 2400, 1, 0, 1), 0)
        self.assertEqual(ranque.bonus(c, 24, 2400, 1, 1, 1), 12)
        self.assertEqual(ranque.bonus(c, -24, 2400, 0, 1, 0), 0)
        self.assertEqual([ranque.bonus(c, 24, 2400, 1, 0, n) for n in (2, 3, 4, 7, 50)], [0, 2, 4, 10, 10])
        self.assertEqual(ranque.bonus(c, -20, 500, 0, 0, 0), 8)   # (quem comeca perde menos)
        # o exemplo do artigo do Glicko-2, um rival de cada vez, anda para o mesmo lado
        mmr, rd, vol = ranque.glicko2(c, 1500, 200, .06, 1400, 30, 1)
        self.assertTrue(1550 < mmr < 1580 and rd < 200 and abs(vol - .06) < .001)
        ranks = self.cfg['patentes']
        self.assertEqual(len(ranks), 13)
        flat = [x for _, l in ranks for x in l]
        self.assertEqual(flat, sorted(set(flat)))
        self.assertEqual([ranque.rank(ranks, v)[:2] for v in (0, 599, 600, 4200, 9999, 10000, 99999)],
                         [(0, 0), (0, 2), (1, 0), (7, 0), (11, 2), (12, 0), (12, 2)])


class Contas(Base):
    async def refused(self, name, password, how='LOGIN', **k):
        c = self.who(name, **k)
        c.how, c.password = how, password
        try:
            await c.login()
        except ValueError as e:
            return str(e)
        return c

    async def test_senha(self):
        a = self.who('GOKU')
        await a.login()
        keep = str([tuple(r) for r in self.s.bank.all('SELECT * FROM players')])
        self.assertNotIn(a.password, keep)
        b = await self.refused('GOKU', a.password)                # (outro computador: a mesma conta, outra chave)
        self.assertEqual((b.pid, b.token == a.token), (a.pid, False))
        await a.login()
        for name, password in (('GOKU', 'senha-errada'), ('VEGETA', a.password), ('GOKU', ''), ("GOKU' OR 1=1", a.password), ('GOKU', a.password.upper())):
            self.assertEqual(await self.refused(name, password), 'ERR WRONG')

    async def test_criar(self):
        await self.who('GOKU').login()
        for name, password, no in (('GOKU', 'outra-senha', 'TAKEN'), ('goku', 'outra-senha', 'NAME'), (' GOKU', 'outra-senha', 'NAME'), ('GO  KU', 'outra-senha', 'NAME'),
                                   ('GOHAN', 'abc', 'WEAK'), ('GOHAN SSJ', 'gohan ssj', 'WEAK'), ('GOHAN', 'x' * 200, 'WEAK')):
            self.assertEqual(await self.refused(name, password, 'REG'), 'ERR ' + no, (name, password))
        both = await asyncio.gather(*(self.refused('TRUNKS', 'senha-%d-dele' % i, 'REG') for i in range(6)))     # (todos ao mesmo tempo)
        self.assertEqual(sum(not isinstance(x, str) for x in both), 1)
        self.assertEqual(self.s.bank.one("SELECT COUNT(*) FROM players WHERE name='TRUNKS'")[0], 1)

    async def test_adivinhar_senha(self):
        await self.who('GOKU').login()
        all_ = await asyncio.gather(*(self.refused('GOKU', 'tentativa-%d' % i, forwarded='203.0.113.9') for i in range(14)))
        self.assertEqual((all_.count('ERR WRONG'), sum(x.startswith('ERR WAIT') for x in all_)), (10, 4))
        ok = await self.refused('GOKU', 'senha-de-teste', forwarded='203.0.113.10')          # (o dono, de outro lugar, entra)
        self.assertNotIsInstance(ok, str)

    async def test_trocar_senha_e_sair(self):
        a = self.who('GOKU')
        m = await a.session()
        b = await self.refused('GOKU', a.password)
        m = await a.session()
        self.assertEqual(await m.ask('PASSWD errada-mesmo|nova-senha-1'), 'NO WRONG')
        self.assertEqual(await m.ask('PASSWD senha-de-teste|123'), 'NO WEAK')
        self.assertEqual(await m.ask('PASSWD senha-de-teste|nova-senha-1'), 'OK PASSWD')
        with self.assertRaisesRegex(ValueError, 'ERR LOGIN'):     # (o outro aparelho saiu da conta)
            await b.login()
        self.assertEqual(await self.refused('GOKU', 'senha-de-teste'), 'ERR WRONG')
        m = await a.session()
        self.assertEqual(await m.ask('LOGOUT'), 'OK LOGOUT')
        with self.assertRaisesRegex(ValueError, 'ERR LOGIN'):
            await a.login()

    async def test_nome_de_outro(self):
        await self.who('GOKU').login()
        m = await self.who('VEGETA').session()
        self.assertEqual(await m.ask('NAME GOKU'), 'NO TAKEN')

    async def test_chaves_velhas(self):
        a = self.who('GOKU')
        await a.login()
        first = a.token
        for _ in range(5):
            b = await self.refused('GOKU', a.password)
        with self.assertRaisesRegex(ValueError, 'ERR LOGIN'):     # (cinco aparelhos; o mais antigo sai)
            await a.login()
        self.assertNotEqual(first, b.token)
        self.clock.t += 121 * 86400
        with self.assertRaisesRegex(ValueError, 'ERR LOGIN'):
            await b.login()

    async def test_senha_nao_atrasa_as_lutas(self):
        asyncio.get_running_loop().set_debug(False)               # (a depuracao do asyncio e que atrasaria)
        self.cfg['contas']['scrypt_n'] = 1 << 15
        x, y = await self.room(self.who('A'), self.who('B'))
        x.begin(), y.begin(), x.play(5)
        jobs = asyncio.gather(*(self.refused('N%d' % i, 'senha-numero-%d' % i, 'REG') for i in range(8)))
        worst = 0
        while not jobs.done():
            t = time.perf_counter()
            await asyncio.sleep(.005)
            worst = max(worst, time.perf_counter() - t)
        self.assertLess(worst, .06)
        self.assertEqual([x for x in await jobs if isinstance(x, str)], [])

    async def test_banco_de_antes_das_senhas(self):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, 'x.db')
            db = sqlite3.connect(path)
            db.execute("CREATE TABLE players(id TEXT PRIMARY KEY, token TEXT NOT NULL, name TEXT NOT NULL, region TEXT NOT NULL DEFAULT '--', created INT, seen INT, "
                       "w INT DEFAULT 0, l INT DEFAULT 0, d INT DEFAULT 0, peak INT DEFAULT -1, title TEXT DEFAULT '', locked INT DEFAULT 0, banned INT DEFAULT 0, named INT DEFAULT 0)")
            db.execute('INSERT INTO players(id,token,name,created,seen) VALUES(?,?,?,?,?)', ('ABCDEF', banco.digest('chave'), 'GOKU', self.clock.t, self.clock.t))
            db.commit()
            db.close()
            for _ in range(2):
                b = banco.Bank(path, self.cfg, self.clock)
                self.assertEqual(b.login('ABCDEF', 'chave')['name'], 'GOKU')
                self.assertIsNone(b.account('GOKU'))
                b.db.close()


class Seguranca(Base):
    async def test_parar_de_mandar_controles(self):
        """Continuar conectado sem jogar nao prende o outro, nem salva da derrota."""
        self.cfg['partida']['parado_s'] = 1
        a, b = self.who('A'), self.who('B')
        x, y = await self.queue(a, b)
        x.begin(), y.begin(), x.play(50), y.play(40), x.fight(), y.fight()
        async def alive():
            while True:
                y.send(partida.PING, bytes(8))
                await asyncio.sleep(.2)
        t = asyncio.ensure_future(alive())
        await x.until('END')
        t.cancel()
        self.assertEqual((self.rank(a)['w'], self.rank(b)['l']), (1, 1))
        self.assertGreater(self.s.bank.locked(b.pid), 0)

    async def test_fugir_antes_da_luta(self):
        bad = self.who('FUJAO')
        for n in range(3):
            x, y = await self.queue(bad, self.who('C%d' % n))
            (x if self.s.matches[x.mid].players[x.side].pid == bad.pid else y).w.close()
            while x.mid in self.s.matches:
                await asyncio.sleep(.01)
        self.assertGreater(self.s.bank.locked(bad.pid), 60)

    async def test_quem_repete_disputas_paga(self):
        bad, c, d = self.who('MAU'), self.who('C'), self.who('D')
        for n, rival in enumerate((c, d)):
            x, y = await self.queue(bad, rival)
            for q in (bad, rival):
                self.rank(q)
                self.s.bank.run('UPDATE ranks SET placed=1, rp=500 WHERE player=?', q.pid)
            x.begin(), y.begin(), x.play(60), y.play(60), x.hash(1), y.hash(2)
            await y.until('END')
            self.assertEqual(self.rank(rival)['rp'], 500)
            self.assertEqual(self.rank(bad)['rp'], 500 - 20 * n)

    async def test_resultado_falso(self):
        a, b = self.who('A'), self.who('B')
        x, y = await self.queue(a, b)
        x.begin(), y.begin(), x.play(20), y.play(20)
        x.result(x.side, 15), y.result(y.side, 15)                # (cada um diz que venceu)
        self.assertEqual(await x.until('END'), 'END divergiu')
        self.assertEqual([self.rank(c)['games'] for c in (a, b)], [0, 0])
        self.assertEqual(self.s.bank.one("SELECT COUNT(*) FROM flags WHERE kind='disputa'")[0], 2)

    async def test_resultado_impossivel(self):
        for n, k in enumerate((dict(step=9999), dict(steps=500), dict(winner=7))):
            a, b = self.who('A%d' % n), self.who('B%d' % n)
            x, y = await self.queue(a, b)
            x.begin(), y.begin(), x.play(20), y.play(20)
            await asyncio.sleep(.05)
            x.result(**{'winner': 0, 'steps': 10, **k})
            await y.until('END')                                  # (quem mente cai, e o outro vence por abandono)
            self.assertEqual([self.rank(a)['w'], self.rank(b)['w']], [0, 1])

    async def test_disputas_bloqueiam_so_quem_repete(self):
        bad = self.who('MAU')
        for n in range(3):
            c = self.who('C%d' % n)
            x, y = await self.queue(bad, c)
            x.begin(), y.begin(), x.play(60), y.play(60), x.hash(1), y.hash(2)         # (estados diferentes)
            await y.until('END')
            self.assertEqual(self.s.bank.locked(c.pid), 0)
        self.assertGreater(self.s.bank.locked(bad.pid), 3600)

    async def test_resultado_repetido(self):
        a, b = self.who('A'), self.who('B')
        x, y = await self.queue(a, b)
        await self.fight(x, y, 0)
        games = [self.rank(c)['games'] for c in (a, b)]
        x.result(0, 8), y.result(0, 8)
        await asyncio.sleep(.1)
        self.assertEqual([self.rank(c)['games'] for c in (a, b)], games)
        self.assertIsNone(self.s.bank.ranked(x.mid, 0, [a.pid, b.pid], (0, 0), 0, 'luta', 9, 999))

    async def test_cliente_nao_muda_rp(self):
        a = self.who('A')
        m = await a.session()
        for t in ('RP 9999', 'RANK 12', 'SET rp=9999', 'RUN UPDATE', 'SEND X', 'PROF \' OR 1=1', 'TOP XX 0', 'TOP -- -5\x00', '__CLASS__'):
            self.assertTrue((await m.ask(t, 'NO', 'TOP')).startswith('NO'), t)
        self.assertEqual(self.s.bank.all('SELECT * FROM ranks WHERE rp>0'), [])

    async def test_mensagens_manipuladas(self):
        for n, bad in enumerate((b'\x63\x00\x00\x00', b'\x07\xff\xff\xff', b'\x07\x0c\x00\x00' + struct.pack('<II4x', 500, 0), b'\x40\x03\x00\x00END',
                                 b'\x05\x05\x00\x00abcde')):
            a, b = self.who('A%d' % n), self.who('B%d' % n)
            x, y = await self.queue(a, b, 'C')
            for s in (x, y):
                s.begin(), s.play(20)
            (y if bad[0] == 5 else x).w.write(bad)
            self.assertEqual(await (x if bad[0] == 5 else y).until('END', 5), 'END saiu')

    async def test_spam(self):
        m = await self.who('A').session()
        for _ in range(80):
            m.say('P')
        with self.assertRaises((EOFError, ConnectionError)):
            for _ in range(200):
                await m.ask('P', 'P')

    async def test_par_combinado(self):
        self.cfg['integridade'].update(par_dia_cheio=1, par_dia_max=2)
        bank = self.s.bank
        a, b = bank.create('A', ''), bank.create('B', '')
        for p in (a, b):
            bank.rating(p)
            bank.run('UPDATE ranks SET placed=1, games=9, rp=1000 WHERE player=?', p)
        gains = []
        for n in range(4):
            r = bank.ranked('M%d' % n, 0, [a, b], (0, 0), 0, 'luta', 60, 3600)
            gains.append(r[0][1] - r[0][0])
        self.assertTrue(gains[0] > gains[1] > 0 == gains[2] == gains[3], gains)
        self.assertGreater(bank.one("SELECT COUNT(*) FROM flags WHERE kind='par'")[0], 0)


class Lobbies(Base):
    async def people(self, n, code='Z0001'):
        out = []
        for i in range(n):
            c = self.who('P%d' % i)
            m = await c.session()
            if code:
                m.say('LJOIN ' + code)
                await m.until('LE')
            out.append((c, m))
        return out

    def st(self, m, n):
        return next(l for l in m.lobby if l.startswith('S %d|' % n))[2:].split('|')

    async def enter(self, c, m):
        """Entra na luta que o lobby mandou."""
        early = [l for l in m.pushed if l.startswith('MATCH')]   # (pode ter chegado com a resposta de outro pedido)
        m.pushed = [l for l in m.pushed if not l.startswith('MATCH')]
        _, mid, tok = (early[-1] if early else await m.until('MATCH')).split(' ')
        return await c.wait('RESUME %s %s' % (mid, tok))

    async def test_criar_entrar_isolar(self):
        (a, ma), (b, mb), (c, mc) = await self.people(3, None)
        ma.say('LMAKE 0|4|DOJO')
        mb.say('LMAKE 1|2|SECRETO')
        await ma.until('LE'), await mb.until('LE')
        code = mb.lobby[0][3:].split('|')[0]
        names = [l.split('|')[1] for l in (await mc.block('LOBBIES', 'LOBBIES'))[1:]]
        self.assertIn('DOJO', names)
        self.assertNotIn('SECRETO', names)                        # (privado: so por codigo)
        self.assertEqual(await mc.ask('LJOIN ZZZZZ'), 'NO GONE')
        mc.say('LJOIN ' + code)
        await mc.until('LE')
        self.assertEqual(len([l for l in mc.lobby if l.startswith('U ')]), 2)
        ma.say('CHAT SO NO DOJO')
        self.assertIn('SO NO DOJO', await ma.until('CH'))
        mc.say('CHAT OI')
        self.assertIn('|P2|OI', await mb.until('CH'))
        self.assertNotIn('|OI', str(ma.pushed))
        d = await self.who('D').session()
        self.assertEqual(await d.ask('LJOIN ' + code), 'NO FULL')
        self.assertEqual(await d.ask('SIT 1 D 0 0'), 'NO BAD')    # (fora de um lobby)
        self.assertEqual(await mb.ask('INV ' + a.pid), 'OK INV')
        self.assertIn('INV %s|P1|SECRETO' % code, await ma.until('INV'))
        self.assertEqual(await mb.ask('KICK ' + c.pid), 'OK KICK')
        self.assertEqual(await mc.until('LX'), 'LX KICKED')
        self.assertEqual(await mc.ask('LJOIN ' + code), 'NO KICKED')
        mb.say('LLEAVE')
        await mb.until('LX')
        await asyncio.sleep(.6)
        self.assertNotIn(code, self.s.lobbies)                    # (vazio: some)
        self.assertIn('Z0001', self.s.lobbies)

    async def test_convites(self):
        (a, ma), (b, mb), (c, mc) = await self.people(3, None)
        for m in (ma, mb, mc):                                    # (a primeira linha faz a sessao)
            self.assertEqual(await m.ask('P', 'P'), 'P')
        self.assertEqual(await ma.ask('INV ' + b.pid), 'OK INV')   # (sem sala: ela nasce quando o outro aceita)
        l = (await mb.until('INV ')).split('|')
        self.assertEqual((l[0], l[1], l[3], l[-1]), ('INV -', 'P0', a.pid, '15'))
        self.assertEqual(await ma.ask('INV ' + b.pid), 'NO SPAM')
        mb.say('INVNO ' + a.pid)                                  # recusa
        self.assertEqual(await ma.until('INVNO'), 'INVNO %s|P1' % b.pid)
        self.assertEqual(await mb.ask('INVYES ' + a.pid, 'INV'), 'INVOFF ' + a.pid)
        self.assertEqual(await ma.ask('INV ' + b.pid), 'NO SPAM')  # (nao insiste logo)
        self.s.calls.clear()
        self.assertEqual(await ma.ask('INV ' + b.pid), 'OK INV')   # cancela
        self.assertEqual(await ma.ask('UNINV ' + b.pid), 'OK UNINV')
        self.assertEqual(await mb.until('INVOFF'), 'INVOFF ' + a.pid)
        self.assertEqual(await mb.ask('INVYES ' + a.pid, 'INVOFF'), 'INVOFF ' + a.pid)
        self.s.calls.clear()
        self.assertEqual(await ma.ask('INV ' + b.pid), 'OK INV')   # passa do tempo
        k = next(iter(self.s.calls))
        self.s.calls[k] = (self.s.calls[k][0] - 18, True)
        self.assertEqual(await mb.ask('INVYES ' + a.pid, 'INVOFF'), 'INVOFF ' + a.pid)
        self.assertFalse([x for x in self.s.lobbies.values() if x.private])
        self.s.calls.clear()
        self.assertEqual(await ma.ask('INV ' + b.pid), 'OK INV')   # aceita: os dois na sala nova
        mb.say('INVYES ' + a.pid)
        self.assertEqual(await mb.until('INVGO'), 'INVGO %s|P0' % a.pid)
        self.assertEqual(await ma.until('INVGO'), 'INVGO %s|P1' % b.pid)
        x = self.s.players[a.pid].lobby
        self.assertTrue(x and x is self.s.players[b.pid].lobby and x.private and x.owner == a.pid)
        self.assertEqual(await ma.ask('INV ' + b.pid), 'NO BUSY')  # (ja esta aqui)
        self.assertEqual(await ma.ask('INV ' + c.pid), 'OK INV')   # de dentro da sala
        self.assertIn('INV %s|P0' % x.code, await mc.until('INV '))
        mc.say('INVYES ' + a.pid)
        await mc.until('INVGO')
        self.assertEqual(len(x.members), 3)
        d = await self.who('D').session()
        self.assertEqual(await mc.ask('BLOCK 1 ' + a.pid), 'OK BLOCK')
        await mc.until('LE')
        mc.say('LLEAVE')
        await mc.until('LX')
        self.assertEqual(await ma.ask('INV ' + c.pid), 'NO GONE')  # (bloqueou quem chama)
        self.assertEqual(await d.ask('INV ZZZZ'), 'NO GONE')

    async def test_desafios(self):
        (a, ma), (b, mb), (c, mc) = await self.people(3)
        self.assertEqual(await ma.ask('CHAL ' + b.pid), 'OK CHAL')
        self.assertEqual(await ma.ask('CHAL ' + b.pid), 'NO TWICE')
        self.assertEqual(await ma.ask('CHAL ' + a.pid), 'NO GONE')
        await mb.see(lambda l: any(x.startswith('C ' + a.pid) for x in l))
        await ma.see(lambda l: any(x.startswith('O ' + b.pid) for x in l))
        self.assertEqual(await mb.ask('DEC ' + a.pid), 'OK DEC')
        self.assertEqual(await ma.until('NO'), 'NO DECLINED')
        self.assertEqual(await ma.ask('CHAL ' + b.pid), 'OK CHAL')
        self.assertEqual(await ma.ask('CANC ' + b.pid), 'OK CANC')
        self.assertEqual(await mb.ask('ACC ' + a.pid), 'NO GONE')
        self.cfg['lobby']['desafio_s'] = .3                       # (expira)
        self.assertEqual(await ma.ask('CHAL ' + b.pid), 'OK CHAL')
        await asyncio.sleep(.8)
        self.assertEqual(await mb.ask('ACC ' + a.pid), 'NO GONE')
        self.cfg['lobby']['desafio_s'] = 30
        self.assertEqual(await ma.ask('CHAL ' + b.pid), 'OK CHAL')
        self.assertEqual(await mc.ask('CHAL ' + b.pid), 'OK CHAL')
        self.assertEqual(await mb.ask('ACC ' + a.pid), 'OK ACC')
        self.assertEqual(await mb.ask('ACC ' + c.pid), 'NO GONE')           # (nao comeca duas)
        x, y = await asyncio.gather(self.enter(a, ma), self.enter(b, mb))
        self.assertEqual((x.mid, x.flags, sorted((x.side, y.side))), (y.mid, 61, [0, 1]))
        self.assertEqual(await mc.ask('CHAL ' + a.pid), 'NO BUSY')
        self.assertEqual(await c.wait('RESUME %s %s' % (x.mid, x.token)), 'NO GONE')
        await self.fight(x, y, 0)
        x.send(partida.BYE), y.send(partida.BYE)
        await mc.see(lambda l: self.st(mc, 1)[3] == '0')
        self.assertEqual(self.s.bank.all('SELECT * FROM ranks WHERE games>0'), [])       # (sem RP)
        self.assertEqual(self.s.bank.one('SELECT kind FROM matches')[0], 'L')

    async def test_duas_lutas_e_espectadores(self):
        ps = await self.people(7)
        for i, n in ((0, 1), (1, 1), (2, 2), (3, 2)):
            self.assertEqual(await ps[i][1].ask('SIT %d D 0 0' % n), 'OK SIT')
        sides = await asyncio.gather(*(self.enter(*p) for p in ps[:4]))
        self.assertEqual((sides[0].mid, sides[2].mid), (sides[1].mid, sides[3].mid))
        self.assertNotEqual(sides[0].mid, sides[2].mid)
        for s in sides:
            s.begin(), s.play(100, s.side == 0), s.fight()
        m = ps[4][1]
        await m.see(lambda l: self.st(m, 1)[11] == '1' and self.st(m, 2)[11] == '1')
        v = [await ps[i][0].wait('WATCH ' + sides[0].mid) for i in (4, 5)]
        self.assertEqual(v[0].side, 2)
        self.assertEqual(await ps[0][0].wait('WATCH ' + sides[2].mid), 'NO BUSY')
        await ps[6][1].see(lambda l: self.st(m, 1) is not None and self.st(ps[6][1], 1)[6] == '2')

        async def pads(s, want):
            s.send(partida.READY)
            steps, last = [], [partida.NONE_PAD] * 2
            while len(steps) < want:
                kind, d = await s.recv()
                if kind == partida.SPADS:
                    first, n = struct.unpack('<IB', d[:5])
                    self.assertEqual(first, len(steps))
                    at = 5
                    for _ in range(n):
                        f, at = d[at], at + 1
                        for k in (0, 1):
                            if f >> k & 1:
                                last[k], at = d[at:at + 8], at + 8
                        steps.append(tuple(last))
            return steps
        for s in sides[:2]:
            s.play(60, s.side == 0)
        got = await asyncio.gather(*(pads(s, 160) for s in v))
        self.assertEqual(got[0], got[1])
        sent = [struct.pack('<I4B', n // 7 % 5 << 4, 128, 128, 128, 128) for n in range(160)]
        self.assertEqual([g[0] for g in got[0]], sent)            # (os controles do 1P, passo a passo)
        v[0].play(500, 1), v[0].result(1, 5), v[0].send(partida.HASH, b'12345678')        # (um espectador nao muda nada)
        await asyncio.sleep(.2)
        g = self.s.matches[sides[0].mid]
        self.assertEqual((g.got, g.results, g.over), ([160, 160], [[], []], False))
        v[0].w.close()                                            # (sai, e assiste a outra)
        await asyncio.sleep(.2)
        self.assertEqual(len(g.watchers), 1)
        w = await ps[4][0].wait('WATCH ' + sides[2].mid)
        self.assertEqual(len(await pads(w, 96)), 96)
        sides[0].result(0, 50), sides[1].result(0, 50)
        await asyncio.sleep(.1)
        sides[0].send(partida.BYE)
        self.assertEqual(await v[1].until('END'), 'END fim')
        self.assertFalse(self.s.matches[sides[2].mid].over)       # (a outra luta segue)

    async def test_quem_escolhe_o_menu_principal_deixa_o_lobby(self):
        (a, ma), (b, mb), _ = ps = await self.people(3)
        for m in (ma, mb):
            self.assertEqual(await m.ask('SIT 1 D 0 0'), 'OK SIT')
        x, y = await asyncio.gather(*(self.enter(*p) for p in ps[:2]))
        await self.fight(x, y, 0)
        self.assertEqual(await self.choose(x, y, decisao.REMATCH, decisao.MAIN), decisao.MAIN)
        for s in (x, y):
            s.send(partida.BYE), s.w.close()
        await ps[2][1].see(lambda l: sum(q.startswith('U ') for q in l) == 2 and self.st(ps[2][1], 1)[11] == '0')
        self.assertIsNotNone(self.s.players[a.pid].lobby)
        self.assertIsNone(self.s.players[b.pid].lobby)

    async def test_administrar(self):
        import contextlib, io, os, sqlite3, tempfile
        import admin
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as d:
            b = salas.Bank(os.path.join(d, 'online.db'), self.cfg)
            pid = b.create('ZE', '')
            b.rating(pid)

            def run(*a):
                out = io.StringIO()
                with contextlib.redirect_stdout(out):
                    admin.main(['--dados', d, *a])
                return out.getvalue()
            self.assertIn(pid, run('ver', 'ze'))
            self.assertIn('BANIDO', run('banir', pid))
            self.assertEqual(b.player(pid)['banned'], 1)
            self.assertNotIn('BANIDO', run('desbanir', pid))
            b.new_key(pid)
            new = re.search(r'ZE: (\w{10}) ', run('senha', pid))[1]
            self.assertTrue(banco.check_pass(new, b.player(pid)['pass']))
            self.assertEqual(b.all('SELECT * FROM keys'), [])
            run('temporada', 'fim')
            self.assertTrue(b.season_check())                     # (o servidor, ligado, ve o fim)
            b.db.close()

    async def test_estacao_privada_e_ranqueada(self):
        (a, ma), (b, mb), (c, mc) = await self.people(3)
        self.assertEqual(await ma.ask('CHAL %s 1' % b.pid), 'OK CHAL')
        self.assertEqual(await mb.ask('ACC ' + a.pid), 'OK ACC')
        x, y = await asyncio.gather(self.enter(a, ma), self.enter(b, mb))
        x.begin(), y.begin(), x.play(50), y.play(50)
        await asyncio.sleep(.1)
        self.assertEqual(await c.wait('WATCH ' + x.mid), 'NO GONE')
        x, y = await self.queue(self.who('R1'), self.who('R2'))
        t = time.monotonic()
        x.begin(), y.begin(), x.play(48), y.play(48)
        await asyncio.sleep(.1)
        v = await c.wait('WATCH ' + x.mid)
        v.send(partida.READY)
        while (await v.recv())[0] != partida.SPADS:
            pass
        self.assertGreater(time.monotonic() - t, .8)              # (a transmissao da ranqueada vem com atraso)

    async def test_regras_e_privacidade(self):
        (a, ma), (b, mb), (c, mc) = await self.people(3, None)
        self.assertEqual(await ma.ask('LMAKE 0|4|DOJO|FFFFFF'), 'NO BAD')
        ma.say('LMAKE 0|4|DOJO|103')                              # (3 barras, sem as naves)
        await ma.until('LE')
        code = ma.lobby[0][3:].split('|')[0]
        self.assertEqual(ma.lobby[0].split('|')[5:], ['0', '--', '1', '103'])
        self.assertEqual((await mc.block('LSEE ' + code, 'LSEE'))[0], 'LSEE %s|DOJO|1|4|103' % code)
        mb.say('LJOIN ' + code)
        await mb.until('LE')
        self.assertEqual(await mb.ask('LSET 1|0'), 'NO BAD')      # (so o dono)
        self.assertEqual(await ma.ask('SIT 1 D 0 0'), 'OK SIT')
        self.assertEqual(await mb.ask('SIT 1 D 0 0'), 'NO OLD')   # (um jogo que nao sabe das regras)
        self.assertEqual(await ma.ask('CHAL ' + b.pid), 'NO OLD')
        mb.say('KNOWS 1')
        self.assertEqual(await mb.ask('SIT 1 D 0 0'), 'OK SIT')
        x, y = await asyncio.gather(self.enter(a, ma), self.enter(b, mb))
        self.assertEqual((x.rules, y.rules), ('RULES 103', 'RULES 103'))
        self.assertEqual(await ma.ask('LSET 1|2'), 'OK LSET')     # (fecha, e troca as regras: a luta em curso segue com as dela)
        self.assertIn('PRIVADA', await mb.until('CH'))
        self.assertNotIn('DOJO', str(await mc.block('LOBBIES', 'LOBBIES')))
        self.assertEqual(self.s.matches[x.mid].rules, 0x103)
        mc.say('LJOIN ' + code)                                   # (com o codigo ainda se entra)
        await mc.until('LE')
        self.assertEqual(mc.lobby[0].split('|')[5:], ['1', '--', '1', '2'])
        self.assertEqual(await ma.ask('LSET 0|0'), 'OK LSET')
        self.assertEqual(await mc.ask('SIT 2 D 0 0'), 'OK SIT')
        self.assertEqual(await ma.ask('LSET 0|1'), 'OK LSET')     # (o jogo antigo sai da mesa)
        self.assertEqual(await mc.until('NO'), 'NO OLD')
        self.assertEqual(next(iter(self.s.lobbies[code].stations[1].seats), None), None)
        mb.say('LJOIN Z0001')
        self.assertEqual(await mb.ask('LSET 1|0'), 'NO BAD')
        for bad in ('LSET', 'LSET 2|0', 'LSET 0|-1', 'LSET 0|zz', 'LSET 0|1e00'):
            self.assertEqual(await ma.ask(bad), 'NO BAD', bad)

    async def test_confronto(self):
        """Primeiro a duas vitorias: quem nao escolhe segue no confronto, e no fim dele o placar volta a zero."""
        self.cfg['revanche']['espera_s'] = .5
        self.cfg['revanche']['abrir_s'] = .1
        (a, ma), (b, mb) = await self.people(2, None)
        ma.say('LMAKE 0|4|DOJO|2000'), mb.say('KNOWS 1')
        await ma.until('LE')
        mb.say('LJOIN ' + ma.lobby[0][3:].split('|')[0])
        for m in (ma, mb):
            self.assertEqual(await m.ask('SIT 1 D 0 0'), 'OK SIT')
        x, y = await asyncio.gather(self.enter(a, ma), self.enter(b, mb))
        g = self.s.matches[x.mid]
        for n, (winner, score) in enumerate(((0, [1, 0]), (1, [1, 1]), (-1, [1, 1]))):
            if not n:
                x.begin(), y.begin()
            for s in (x, y):
                s.play(10), s.fight(), s.result(winner, 8)
                s.decision = None
            await asyncio.gather(*(s.see(lambda s: s.decision) for s in (x, y)))
            self.assertEqual((x.decision[2], g.score), (decisao.REMATCH, score))
            self.assertIn('SET %d %d 2' % tuple(score), y.said)
        for s in (x, y):
            s.play(10), s.fight(), s.result(1, 8)
        self.assertEqual(await self.choose(x, y, decisao.REMATCH, decisao.REMATCH), decisao.REMATCH)
        self.assertIn('SET 1 2 2', x.said)
        self.assertEqual(g.score, [0, 0])
        for s in (x, y):
            s.play(10), s.fight(), s.result(1, 8), s.send(partida.BYE)
        while x.mid in self.s.matches:
            await asyncio.sleep(.01)
        self.assertEqual([self.s.bank.player(p.pid)['w'] for p in (a, b)], [1, 3])

    async def test_caca_as_esferas(self):
        (a, ma), (b, mb), (c, mc) = await self.people(3, None)
        with tempfile.TemporaryDirectory() as folder:
            e = self.s.spheres
            e.folder = folder
            def bot(**balls):
                with open(os.path.join(folder, 'contas.json'), 'w', encoding='utf-8') as f:
                    json.dump({'em': time.time(), 'contas': {p.pid: n for p, n in ((a, balls.get('a')), (b, balls.get('b'))) if n is not None}, 'feitas': []}, f)
                e.step()
            self.assertEqual(await ma.block('BALLS', 'BALLS'), ['BALLS 0|-1|0|0|0||0|0'])
            self.assertEqual(await a.wait('QUEUE E1'), 'NO HUNTOFF')
            bot(a=3, b=7)
            self.assertEqual(await ma.block('BALLS', 'BALLS'), ['BALLS 1|3|0|0|0||0|0'])
            self.assertEqual([await p.wait('QUEUE E2') for p in (b, c)], ['NO SEVEN', 'NO NOLINK'])
            bot(a=1, b=5)
            self.assertEqual([await p.wait('QUEUE ' + k) for p, k in ((a, 'E2'), (b, 'E3'))], ['NO FEWBALLS', 'NO MANYBALLS'])
            bot(a=3, b=3)
            x, y = await self.queue(a, b, 'E2')
            self.assertEqual((x.flags & 7, sorted(e.held)), (5, sorted((a.pid, b.pid))))       # (uma luta so, menu so com as saidas, sem RP)
            await self.fight(x, y, x.side)
            for s in (x, y):
                s.send(partida.BYE), s.w.close()
            while x.mid in self.s.matches:
                await asyncio.sleep(.01)
            self.assertEqual((e.have(a.pid), e.have(b.pid), e.held), (5, 1, {}))
            with open(os.path.join(folder, 'cacas', x.mid + '.json'), encoding='utf-8') as f:
                self.assertEqual(json.load(f), {'id': x.mid, 'de': b.pid, 'para': a.pid, 'n': 2})
            self.assertEqual((await mb.block('BALLS', 'BALLS'))[0].split('|')[1:7], ['1', '0', '0', '0', 'P0', '-2'])
            x, y = await self.queue(a, b, 'E1')                   # (quem sai no meio perde)
            for s in (x, y):
                s.begin(), s.play(10), s.fight()
            await asyncio.sleep(.1)
            x.send(partida.BYE)
            await y.until('END')
            self.assertEqual((e.have(a.pid), e.have(b.pid)), (4, 2))
            for s in (x, y):
                s.w.close()
            x, y = await self.queue(a, b, 'E1')                   # (empate: ninguem perde)
            await self.fight(x, y, -1)
            for s in (x, y):
                s.send(partida.BYE), s.w.close()
            await asyncio.sleep(.1)
            self.assertEqual((e.have(a.pid), e.have(b.pid)), (4, 2))
            self.s.bank.run('INSERT INTO hunts VALUES(?,?,?,1,?,1)', 'OUTRA', a.pid, b.pid, self.s.bank.now())
            both = [asyncio.ensure_future(p.wait('QUEUE E1')) for p in (a, b)]
            await asyncio.sleep(.3)
            self.s.matchmake()
            self.assertEqual(sum(s.kind == 'E1' for s in self.s.queue), 2)                      # (os mesmos dois, tres vezes no dia: chega)
            for f in both:
                f.cancel()

    async def test_previa_rosto_e_treino(self):
        (a, ma), (b, mb), (c, mc) = await self.people(3, None)
        ma.say('LMAKE 0|4|DOJO')
        await ma.until('LE')
        code = ma.lobby[0][3:].split('|')[0]
        self.assertEqual(sum(l.startswith('S ') for l in ma.lobby), 2)      # (4 lugares: 2 mesas)
        self.assertEqual(await mc.ask('FRIEND 1 ' + a.pid), 'OK FRIEND')
        row = next(l for l in await mc.block('LOBBIES', 'LOBBIES') if '|DOJO|' in l).split('|')
        self.assertEqual(row[6:], ['P0', '1', '0'])                             # (o dono, e um amigo la dentro)
        see = await mc.block('LSEE ' + code, 'LSEE')
        self.assertEqual(see[0], 'LSEE %s|DOJO|1|4|0' % code)
        self.assertTrue(see[1].startswith('U P0|'))
        self.assertEqual(await ma.ask('SIT 1 D 0 0'), 'OK SIT')
        self.assertEqual(await ma.ask('TRAIN 1'), 'OK TRAIN')
        await ma.until('LE')
        while next(l for l in ma.lobby if l.startswith('U ')).split('|')[4] != '5':
            await ma.until('LE')
        mb.say('LMAKE 1|2|SECRETO')
        await mb.until('LE')
        self.assertEqual((await mc.block('LSEE ' + mb.lobby[0][3:].split('|')[0], 'LSEE'))[0], 'LSEE')      # (privada: nada)
        mb.say('LLEAVE')
        mb.say('LJOIN ' + code)
        self.assertEqual(await mb.ask('SIT 1 D 0 0'), 'OK SIT')
        x, y = await asyncio.gather(self.enter(a, ma), self.enter(b, mb))
        self.assertIn('F P0|', '\n'.join(await mc.block('LSEE ' + code, 'LSEE')))
        while next(l for l in ma.lobby if l.startswith('U ')).split('|')[4] == '5':      # (a luta acaba com o treino)
            await ma.until('LE')

    async def test_king_of_the_hill(self):
        ps = await self.people(4)
        for c, m in ps[:3]:
            self.assertEqual(await m.ask('SIT 3 K 0 2'), 'OK SIT')
        x, y = await asyncio.gather(self.enter(*ps[0]), self.enter(*ps[1]))
        self.assertEqual(await ps[3][1].ask('SIT 3 K 0 0'), 'OK SIT')
        await self.fight(x, y, 0)
        x.send(partida.BYE), y.send(partida.BYE)
        x, z = await asyncio.gather(self.enter(*ps[0]), self.enter(*ps[2]))          # (o vencedor fica, o proximo entra)
        self.assertEqual((x.side, z.side), (0, 1))
        self.assertIsNone(self.s.players[ps[1][0].pid].lobby.station_of(self.s.players[ps[1][0].pid]))
        await self.fight(x, z, 0)
        x.send(partida.BYE), z.send(partida.BYE)
        m = ps[3][1]
        await m.see(lambda l: self.st(m, 3)[14] == 'P0: 2 WINS IN A ROW')            # (o limite: ele tambem sai)
        await m.see(lambda l: self.st(m, 3)[4] == 'P3')
        rows = await m.block('THRONES 3', 'THRONES')
        self.assertEqual(rows[1], 'R P0|2|2|3')

    async def test_chat(self):
        (a, ma), (b, mb), (c, mc) = await self.people(3)
        self.assertEqual(await ma.ask('CHAT ' + 'x' * 81), 'NO BAD')
        self.assertEqual(await ma.ask('CHAT a|b'), 'NO BAD')
        for i in range(4):
            ma.say('CHAT M%d' % i)
        self.assertEqual(await ma.ask('CHAT M9'), 'NO SPAM')
        self.assertIn('|P0|M3', [await mb.until('CH') for _ in range(4)][-1])
        self.assertEqual(await mc.ask('BLOCK 1 ' + b.pid), 'OK BLOCK')
        mb.say('CHAT BLOQUEADO')
        self.assertIn('BLOQUEADO', await mb.until('CH'))
        await asyncio.sleep(.1)
        self.assertEqual(await mc.ask('P', 'P'), 'P')
        self.assertNotIn('BLOQUEADO', str(mc.pushed))
        self.assertEqual(await mb.ask('CHAL ' + c.pid), 'NO GONE')

    async def test_ping_na_lista(self):
        (a, ma), (b, mb) = await self.people(2)
        row = lambda l: next((x.split('|') for x in l if x.startswith('U ' + a.pid)), None)
        ma.say('MS 47')
        await mb.see(lambda l: row(l) and row(l)[6] == '47')
        self.assertEqual(next(x for x in mb.lobby if x.startswith('LB ')).split('|')[7], '1')
        ma.say('MS 999999')
        await mb.see(lambda l: row(l) and row(l)[6] == '9999')
        self.assertEqual(await ma.ask('MS abc'), 'NO BAD')

    async def test_volta_ao_lobby(self):
        self.cfg['lobby']['volta_s'] = 1
        (a, ma), (b, mb) = await self.people(2)
        self.assertEqual(await ma.ask('SIT 2 D 0 0'), 'OK SIT')
        ma.w.close()
        await mb.see(lambda l: any(x.startswith('U ' + a.pid) and x.split('|')[4] == '4' for x in l))
        m = await a.session()
        m.say('P')
        await m.until('LE')                                       # (a sessao nova recebe o lobby sem pedir)
        self.assertEqual(self.st(m, 2)[4], 'P0')
        m.w.close()
        await mb.see(lambda l: len([x for x in l if x.startswith('U ')]) == 1, 5)
        self.assertEqual(self.st(mb, 2)[3], '0')
        mb.w.close()
        await asyncio.sleep(2)
        self.s.sweep(time.monotonic())
        self.assertEqual((self.s.players, self.s.lobbies['Z0001'].members), ({}, {}))     # (nada sobra)

    async def test_ausente_perde_a_vez(self):
        (a, ma), (b, mb) = await self.people(2)
        for m in (ma, mb):
            self.assertEqual(await m.ask('SIT 1 D 0 0'), 'OK SIT')
        _, mid, tok = (await ma.until('MATCH')).split(' ')
        self.assertEqual(await a.wait('RESUME %s %s' % (mid, tok)), 'NO GONE')            # (B nunca entrou)
        await ma.see(lambda l: self.st(ma, 1)[3] == '1' and self.st(ma, 1)[4] == 'P0')



class Economia(Base):
    """Moedas, recompensas, loja e o cartao do perfil."""
    def pay(self, a, b, n, win=0, steps=5000, kind='Q', left=-1):
        bank = self.s.bank
        bank.casual('M%07d' % n, 0, kind, [a.pid, b.pid], (3, 7), win, 'ok', 90, steps)
        return bank.shop.fight('M%07d' % n, 0, kind, [a.pid, b.pid], win, steps, left)

    async def two(self):
        a, b = self.who('ANA'), self.who('BIA')
        self.ma, self.mb = await a.session(), await b.session()
        return a, b

    async def test_lutas_pagam_uma_vez(self):
        a, b = await self.two()
        c, shop = self.s.cfg['moedas'], self.s.bank.shop
        self.assertEqual(self.pay(a, b, 1), [c['vitoria'] + c['primeira_vitoria'], c['derrota']])
        self.assertEqual(shop.fight('M0000001', 0, 'Q', [a.pid, b.pid], 0, 5000, -1), [0, 0])          # (a mesma luta)
        self.assertEqual(self.pay(a, b, 2), [c['vitoria'], c['derrota']])                              # (a primeira do dia, so uma)
        self.assertEqual(self.pay(a, b, 3, steps=100), [0, 0])                                       # curta
        self.assertEqual(self.pay(a, b, 4, left=1), [c['vitoria'], 0])                                # quem saiu
        self.assertEqual(self.pay(a, b, 5, win=-2), [0, 0])                                          # nao valeu
        self.assertEqual(shop.wallet(a.pid)['coins'], sum(r['amount'] for r in self.s.bank.all('SELECT amount FROM ledger WHERE player=?', a.pid)))

    async def test_combinar_lutas_para_de_pagar(self):
        a, b = await self.two()
        c = self.s.cfg['moedas']
        got = [sum(self.pay(a, b, n)) for n in range(40)]
        self.assertEqual(sum(got[c['par_max']:]), 0)
        self.assertLess(got[c['par_cheio']], got[1])
        self.clock.t += 86400
        self.assertGreater(sum(self.pay(a, b, 99)), 0)

    async def test_limite_do_dia(self):
        a, b = await self.two()
        c = self.s.cfg['moedas']
        c.update(par_cheio=999, par_max=999, dia_max=200, primeira_vitoria=0)
        for n in range(20):
            self.pay(a, b, n)
        self.assertEqual(self.s.bank.shop.wallet(a.pid)['coins'], 200)

    async def test_presente_do_dia(self):
        a, _ = await self.two()
        gifts = self.s.cfg['moedas']['diario']
        self.assertEqual(await self.ma.ask('DAILY'), 'OK DAILY %d' % gifts[0])
        self.assertEqual(await self.ma.ask('DAILY'), 'NO TAKENTODAY')
        self.clock.t += 86400
        self.assertEqual(await self.ma.ask('DAILY'), 'OK DAILY %d' % gifts[1])
        self.clock.t += 3 * 86400
        self.assertEqual(await self.ma.ask('DAILY'), 'OK DAILY %d' % gifts[0])                             # (faltou: do comeco)

    async def test_objetivos(self):
        a, b = await self.two()
        self.assertEqual(await self.ma.ask('CLAIM D2'), 'NO NOTYET')
        for n in range(3):
            self.pay(a, b, n)
        self.assertEqual(await self.ma.ask('CLAIM D2'), 'OK CLAIM 120')
        self.assertEqual(await self.ma.ask('CLAIM D2'), 'NO CLAIMED')
        self.assertEqual(await self.ma.ask('CLAIM W1'), 'NO NOTYET')
        self.assertEqual(await self.ma.ask('CLAIM X9'), 'NO GONE')
        self.clock.t += 86400
        self.assertEqual(await self.ma.ask('CLAIM D2'), 'NO NOTYET')

    async def test_comprar(self):
        a, b = await self.two()
        shop = self.s.bank.shop
        self.s.cfg['loja']['itens'] = [{'id': 'ASTRO', 'cat': 'SKINS', 'nome': 'ASTRONAUTA', 'preco': 500}]
        self.assertEqual(await self.ma.ask('BUY ASTRO|500'), 'NO COINS')
        shop.adjust(a.pid, 900, 'teste')
        self.assertEqual(await self.ma.ask('BUY ASTRO|1'), 'NO PRICE')
        self.assertEqual(await self.ma.ask('BUY ASTRO|-500'), 'NO PRICE')
        self.assertEqual(await self.ma.ask('WEAR SKINS|ASTRO'), 'NO NOTYOURS')
        self.assertEqual(await self.ma.ask('BUY ASTRO|500'), 'OK BUY ASTRO')
        self.assertEqual(await self.ma.ask('BUY ASTRO|500'), 'NO OWNED')
        self.assertEqual(await self.ma.ask('WEAR SKINS|ASTRO'), 'OK WEAR ASTRO')
        self.assertEqual(shop.wallet(a.pid)['coins'], 400)
        self.assertIn('I ASTRO|SKINS|500|1|1|-|ASTRONAUTA', await self.ma.block('SHOP', 'SHOP'))
        self.assertIn('I ASTRO|SKINS|500|0|0|-|ASTRONAUTA', await self.mb.block('SHOP', 'SHOP'))
        self.assertEqual(await self.ma.ask('WEAR SKINS|'), 'OK WEAR ')
        self.assertEqual(shop.adjust(a.pid, -9999, 'teste'), 0)

    async def test_resgatar_codigo(self):
        a, b = await self.two()
        shop, items = self.s.bank.shop, self.s.cfg['loja']['itens']
        self.s.cfg['loja']['itens'] = [dict(i, so_codigo=True) if i['id'] == 'ASTRONAUT' else i for i in items]
        code = shop.make_code('ASTRONAUT', 1, 30)
        self.assertNotIn('ASTRONAUT', await self.ma.block('SHOP', 'SHOP'))        # (so por codigo: nem aparece nem se compra)
        shop.adjust(a.pid, 50000, 'teste')
        self.assertEqual(await self.ma.ask('BUY ASTRONAUT|15000'), 'NO GONE')
        self.assertEqual(await self.ma.ask('CODE ' + code.lower().replace('-', ' ')), 'OK CODE 0|Stellar Odyssey')
        self.assertEqual(await self.ma.ask('CODE ' + code), 'NO CODEUSED')
        self.assertEqual(await self.mb.ask('CODE ' + code), 'NO CODEOVER')
        self.assertIn('I ASTRONAUT|SKINS|15000|1|0|S2|Stellar Odyssey', await self.ma.block('SHOP', 'SHOP'))
        self.assertEqual(await self.ma.ask('WEAR SKINS|ASTRONAUT'), 'OK WEAR ASTRONAUT')
        again = shop.make_code('ASTRONAUT', 2, 30)
        self.assertEqual(await self.ma.ask('CODE ' + again), 'NO OWNED')
        self.assertEqual(await self.mb.ask('CODE ' + again), 'OK CODE 0|Stellar Odyssey')
        had = shop.wallet(b.pid)['coins']
        shop.make_code('500', 9, 1, 'GOKU2026')
        self.assertEqual(await self.mb.ask('CODE GOKU2026'), 'OK CODE 500|')
        self.assertEqual(shop.wallet(b.pid)['coins'], had + 500)
        self.assertRaises(ValueError, shop.make_code, 'NADA', 1, 1)
        self.assertRaises(ValueError, shop.make_code, '10', 1, 1, 'GOKU2026')
        self.assertFalse(self.s.bank.one("SELECT 1 FROM codes WHERE hash LIKE '%GOKU%'"))
        self.clock.t += 2 * 86400
        self.assertEqual(await self.ma.ask('CODE GOKU2026'), 'NO CODE')           # (venceu)
        for _ in range(4):
            self.assertEqual(await self.ma.ask('CODE ERRADO99'), 'NO CODE')
        self.assertEqual(await self.ma.ask('CODE ERRADO99'), 'NO CODEWAIT')

    async def test_save_da_conta(self):
        """O save do cartao de memoria vai e volta pela conta; so arquivos conhecidos, tudo ou nada, cada um ve so o seu."""
        import base64

        async def put(c, files, extra=''):
            r, w = await c.login()
            w.write(b'SAVEPUT\n')
            for n, data in files:
                b = base64.b64encode(data).decode()
                w.write(('F %s %d\n' % (n, len(data)) + ''.join('D %s\n' % b[i:i + 240] for i in range(0, len(b), 240))).encode())
            w.write((extra + 'END\n').encode())
            try:
                return (await asyncio.wait_for(r.readline(), 5)).decode().strip()
            except (asyncio.IncompleteReadError, ConnectionError):
                return ''
            finally:
                w.close()

        async def get(c):
            r, w = await c.login()
            w.write(b'SAVEGET\n')
            out, name = {}, None
            while True:
                l = (await asyncio.wait_for(r.readline(), 5)).decode().strip()
                if l == 'END':
                    break
                if l.startswith('F '):
                    name = l.split()[1]
                    out[name] = ''
                else:
                    out[name] += l[2:]
            w.close()
            return {k: base64.b64decode(v) for k, v in out.items()}
        a, b = await self.two()
        save = bytes(range(256)) * 67
        self.assertEqual(await get(a), {})
        self.assertEqual(await put(a, [('BASLUS-21842DBZIW', save), ('icon.sys', b'x' * 964)]), 'OK SAVE')
        self.assertEqual(await get(a), {'BASLUS-21842DBZIW': save, 'icon.sys': b'x' * 964})
        self.assertEqual(await get(b), {})
        self.assertEqual(await put(a, [('BASLUS-21842DBZIW', b'outro')]), 'NO SAVE')          # (cedo demais)
        self.s.saved.clear()
        self.assertEqual(await put(a, [('../senhas', b'x')]), '')                               # (nome estranho: nada muda)
        self.assertEqual(await put(a, [('BASLUS-21842DBZIW', b'x' * 70000)]), '')
        self.assertEqual(await get(a), {'BASLUS-21842DBZIW': save, 'icon.sys': b'x' * 964})
        self.assertEqual(await put(a, [('BASLUS-21842DBZIW', b'novo')]), 'OK SAVE')
        self.assertEqual(await get(a), {'BASLUS-21842DBZIW': b'novo'})

    async def test_itens_da_loja(self):
        ids, icons = [i['id'] for i in self.s.cfg['loja']['itens']], [i['icone'] for i in self.s.cfg['loja']['itens']]
        self.assertEqual((len(set(ids)), len(set(icons))), (len(ids), len(ids)))
        for i in self.s.cfg['loja']['itens']:
            self.assertIn(i['cat'], self.s.cfg['loja']['categorias'])
            self.assertTrue(len(i['id']) <= 11 and len(i['nome']) <= 31 and i['preco'] > 0 and 0 < int(i['icone'][1:]) < 64)

    async def test_traje_e_aura_vao_para_a_luta(self):
        """Cada lado sabe, pelo servidor, o que os dois usam: so o que a conta comprou."""
        a, b = await self.two()
        shop = self.s.bank.shop
        shop.adjust(a.pid, 50000, 'teste')
        for x in ('SKINS|ASTRONAUT', 'AURAS|DIVINE'):
            self.assertEqual(await self.ma.ask('WEAR ' + x), 'NO NOTYOURS')
        self.assertEqual(await self.ma.ask('BUY ASTRONAUT|15000'), 'OK BUY ASTRONAUT')
        self.assertEqual(await self.ma.ask('BUY DIVINE|30000'), 'OK BUY DIVINE')
        self.assertEqual(shop.look(a.pid), (0, 0))
        await self.ma.ask('WEAR SKINS|ASTRONAUT')
        await self.ma.ask('WEAR AURAS|DIVINE')
        self.assertEqual((shop.look(a.pid), shop.look(b.pid)), ((2, 8), (0, 0)))
        x, y = await self.queue(a, b, 'C')
        side = x.side
        self.assertEqual(x.flags >> 8, 0x82 << 8 * side)
        self.assertEqual(x.flags, y.flags)
        self.assertEqual(x.flags & 15, 12)
        # (e os trajes que cada conta tem, para os dois jogos trocarem por eles na escolha)
        self.assertEqual((a.skins, b.skins), ('SKINS 4 0' if side == 0 else 'SKINS 0 4',) * 2)

    async def test_cartao_esconde_o_saldo(self):
        a, b = await self.two()
        self.s.bank.shop.adjust(a.pid, 777, 'teste')
        self.pay(a, b, 1)
        mine, seen = (await self.ma.block('CARD', 'CARD'))[0].split('|'), (await self.mb.block('CARD ' + a.pid, 'CARD'))[0].split('|')
        coins = str(self.s.bank.shop.wallet(a.pid)['coins'])
        self.assertEqual((mine[28], seen[28]), (coins, '-1'))
        self.assertNotIn(coins, seen)
        self.assertNotIn(coins, (await self.mb.block('PROF ' + a.pid, 'PROF'))[0].split('|'))
        self.assertEqual(seen[31:], ['90', '3', '1', '-1', '0'])
        self.assertEqual(await self.mb.block('FIND AN', 'FOUND'), ['FOUND', 'R %s|ANA|1' % a.pid])
        self.assertEqual(await self.mb.block('FIND %', 'FOUND'), ['NO NAME'])

    async def test_lutador_do_perfil(self):
        """Cada um escolhe o seu; os outros veem, com o traje que a conta usa."""
        a, b = await self.two()
        shop = self.s.bank.shop
        self.assertEqual(await self.ma.ask('FACE 12'), 'OK FACE')
        self.assertEqual(await self.ma.ask('FACE 7'), 'OK FACE')
        shop.adjust(a.pid, 50000, 'teste')
        await self.ma.ask('BUY ASTRONAUT|15000')
        await self.ma.ask('WEAR SKINS|ASTRONAUT')
        for m in (self.ma, self.mb):
            self.assertEqual((await m.block('CARD ' + a.pid, 'CARD'))[0].split('|')[34:], ['7', '2'])
        self.assertEqual((await self.ma.block('CARD ' + b.pid, 'CARD'))[0].split('|')[34:], ['-1', '0'])
        for x in ('42', '-1', 'x', ''):
            self.assertRaises(ValueError, self.s.players[a.pid].session.do_face, x)
        self.assertEqual(self.s.bank.face(a.pid), 7)

    async def test_cor_das_magias_vai_para_a_luta(self):
        a, b = await self.two()
        shop = self.s.bank.shop
        shop.adjust(a.pid, 50000, 'teste')
        self.assertEqual(await self.ma.ask('WEAR MAGICS|MCRIMSON'), 'NO NOTYOURS')
        self.assertEqual(await self.ma.ask('BUY MCRIMSON|3000'), 'OK BUY MCRIMSON')
        self.assertEqual(await self.ma.ask('WEAR MAGICS|MCRIMSON'), 'OK WEAR MCRIMSON')
        self.assertEqual((shop.magic(a.pid), shop.magic(b.pid), shop.look(a.pid)), (1, 0, (0, 0)))
        x, y = await self.queue(a, b, 'C')
        self.assertEqual((a.magics, b.magics), ('MAGIC 1 0' if x.side == 0 else 'MAGIC 0 1',) * 2)


class Baus(Base):
    """Os baus: tudo o que sai e o que custa e do servidor."""
    async def asyncSetUp(self):
        await super().asyncSetUp()
        self.chests = [{**c, 'preco': c.get('valor', c['preco'])} for c in self.chests]      # (com preco e chave, para testar os dois)
        self.cfg['loja']['baus'] = self.chests
        self.cfg['loja']['sorteio']['por_dia'] = 200
        self.shop = self.s.bank.shop
        self.a, self.b = self.who('ANA'), self.who('BIA')
        self.ma, self.mb = await self.a.session(), await self.b.session()
        self.keys(self.a, 999)

    def keys(self, who, n):
        for c in self.chests:
            if 'chave' in c:
                self.shop.give_key(who.pid, c['chave'], 'TEST', c['id'], n)

    def test_config(self):
        l, ids = self.cfg['loja'], {i['id']: i for i in self.cfg['loja']['itens']}
        free, coin, dragon, win = *l['baus'][:3], l['baus'][-1]                                                  # (o gratis e o de moedas: Zeni, chaves e o mais simples dos outros)
        self.assertEqual((free['id'], free['preco'], coin['id'], coin['preco'], 'chave' in coin), ('XFREE', 0, 'XCOIN', 2000, False))
        self.assertEqual((win['id'], win['preco'], 'chave' in win, dragon['id'], dragon['preco'], dragon['chave']), ('XWIN', 0, False, 'XDRAGON', 0, 'KDRAGON'))
        self.assertTrue(all(k[0] == 'Z' and 0 < int(k[1:]) <= 65535 for k, _ in self.shop.prizes(win)) and sum(win['chances']) == 1000)      # (so moedas)
        self.assertEqual({r for _, r in self.shop.prizes(win)}, {0, 1, 2, 3})
        self.assertTrue(all(self.shop.key(k) and not self.shop.key(k).get('evento') and k != 'KDRAGON' for k, _ in self.shop.prizes(dragon)))      # (so chaves)
        self.assertEqual(({r for _, r in self.shop.prizes(dragon)}, sum(dragon['chances'])), ({1, 2}, 1000))
        self.assertLess(free['chances'][2], coin['chances'][2])                     # (a chave sai um pouco mais no de moedas)
        for c in (free, coin):
            self.assertEqual((sum(c['chances']), {r for _, r in self.shop.prizes(c)}), (1000, {0, 1, 2, 3}))
            for k, r in self.shop.prizes(c):
                self.assertTrue(k in ids and r in ((1, 2) if k == 'DRIVER' else (1,)) or k[0] == 'Z' and k[1:].isdigit() or self.shop.key(k) and r == (3 if c is free else 2), k)
                self.assertFalse((self.shop.key(k) or {}).get('evento') or k == 'KDRAGON')
        ids = {k: i for k, i in ids.items() if k not in {p for c in l['baus'] if c.get('so_codigo') for p in c.get('pacotes', [])}}
        l = {**l, 'baus': [c for c in l['baus'][3:-1] if not c.get('so_codigo')]}      # (um bau de colecao que ainda nao saiu fica de fora)
        self.assertTrue(all(c['preco'] == 0 and c['valor'] > 0 and c['chave'] for c in CFG['loja']['baus'][3:-1]))      # (os outros: so com a chave)
        odds, by = coin['chances'], [[int(k[1:]) if k[0] == 'Z' else coin['repetida'] if k in ids else 0 for k, r in self.shop.prizes(coin) if r == q] for q in range(4)]
        self.assertLess(sum(o * sum(x) / len(x) for o, x in zip(odds, by)) / 1000, coin['preco'] * .6)      # (nem o de moedas da lucro)
        inside = [k for c in l['baus'] for k in c.get('pacotes', []) + list(c.get('itens', []))]
        self.assertEqual(sorted(inside), sorted(ids))                              # (cada item da loja esta num bau, e so num)
        self.assertEqual(sum(l['sorteio']['chances']), 1000)
        for c in l['baus']:
            prizes = self.shop.prizes(c)
            self.assertTrue(len(c['id']) <= 11 and len(c['nome']) <= 31 and c['id'] not in ids)
            self.assertEqual({r for _, r in prizes}, {0, 1, 2, 3})
            self.assertEqual(sum(r == 3 for _, r in prizes), 3)
            self.assertTrue(all(ids[k.partition(':')[0]]['cat'] == c['cat'] for k, _ in prizes))
        s = l['sorteio']                                                            # (abrir nunca da lucro, nem com tudo repetido)
        self.assertLess(sum(a * b for a, b in zip(s['chances'], s['repetida'])) / 1000 + s['repetida'][2] / s['garantia'][0] + s['repetida'][3] / s['garantia'][1], 100)

    async def test_bau_escondido(self):
        a, shop = self.a, self.shop
        c = next(c for c in self.chests if c['id'] == 'XOLIMPO')
        def out(): return {k for x in shop.chests() for k in x.get('itens', {})} | {k for x in shop.chests() for k, _ in shop.prizes(x)}
        self.assertNotIn('KOLIMPO', out())                         # (a chave de um bau escondido nao sai de lugar nenhum)
        self.assertFalse(any(shop.any_key() == 'KOLIMPO' for _ in range(300)))
        self.assertEqual(await self.ma.ask('OPEN XOLIMPO|2500'), 'NO GONE')
        self.assertFalse(any('XOLIMPO' in x or 'Y10' in x for x in await self.ma.block('CHESTS', 'CHESTS')))
        self.assertFalse(any(x[:2] == 'I ' and 'OLIMPO' in x for x in await self.ma.block('SHOP', 'SHOP')))
        c['so_codigo'] = False                                     # (o dono o mostra: ele e a chave aparecem juntos)
        self.assertTrue(any(x.startswith('I LOLIMPO|') for x in await self.ma.block('SHOP', 'SHOP')))
        self.assertEqual(len(shop.prizes(c)), 27 * 2 + 15)
        self.assertIn('KOLIMPO', out())
        self.assertTrue(any(shop.any_key() == 'KOLIMPO' for _ in range(300)))
        shop.adjust(a.pid, 6000, 'x')
        self.assertTrue((await self.ma.ask('OPEN XOLIMPO|2500')).startswith('OK OPEN XOLIMPO|'))
        self.assertEqual(shop.keys(a.pid)['KOLIMPO'], 998)

    async def test_fila_dos_baus(self):
        shop, items, DAY = self.shop, {}, 86400
        self.s.control.get, was = lambda k, d=None: items if k == 'items' else was(k, d), self.s.control.get
        def line(): return [c['id'] for c in shop.chests()]
        now, l = shop.b.now(), self.cfg['loja']
        l['eventos'] = [{'id': 'E', 'nome': 'E', 'chave': 'KNATAL', 'de': now - 9, 'ate': now + 999}]
        self.assertEqual(line()[:3], ['XFREE', 'XNATAL', 'XCOIN'])     # (o do evento: em destaque enquanto dura)
        self.assertIn('N XNATAL', await self.ma.block('CHESTS', 'CHESTS'))
        l['eventos'] = []
        first = line()
        self.assertEqual(first, [c['id'] for c in self.chests if c['id'] != 'XNATAL'] + ['XNATAL'])      # (depois dele: o fim da fila)
        items.update(XOLIMPO={'hide': False, 'born': shop.b.now() - DAY}, XCYBER={'born': shop.b.now() - 3 * DAY})
        self.assertEqual(line()[:4], ['XFREE', 'XOLIMPO', 'XCYBER', 'XCOIN'])
        self.assertEqual([x for x in await self.ma.block('CHESTS', 'CHESTS') if x[0] == 'N'], ['N XOLIMPO', 'N XCYBER'])
        items['XCYBER']['born'] -= 20 * DAY                         # (acabou o destaque dele: fim da fila)
        self.assertEqual((line()[:3], line()[-2]), (['XFREE', 'XOLIMPO', 'XCOIN'], 'XCYBER'))
        items['XOLIMPO']['born'] -= 14 * DAY                        # (e quem sai depois fica atras)
        self.assertEqual((line()[:2], line()[-3:-1]), (['XFREE', 'XCOIN'], ['XCYBER', 'XOLIMPO']))
        self.assertEqual(sorted(line()), sorted(first))

    async def test_abrir(self):
        a, shop = self.a, self.shop
        self.assertEqual(await self.ma.ask('OPEN XSPACE|2500'), 'NO COINS')
        shop.adjust(a.pid, 6000, 'x')
        for bad, no in (('XSPACE|1', 'PRICE'), ('XSPACE|-2500', 'PRICE'), ('NADA|1500', 'GONE'), ('ASTRONAUT|15000', 'GONE')):
            self.assertEqual(await self.ma.ask('OPEN ' + bad), 'NO ' + no)
        self.assertEqual(await self.ma.ask('BUY ASTRONAUT|15000'), 'NO GONE')
        self.assertEqual(await self.ma.ask('WEAR SKINS|ASTRONAUT'), 'NO NOTYOURS')
        shop.draw = lambda *x: 2 * 42 + 3 + 7
        self.assertEqual(await self.ma.ask('OPEN XSPACE|2500'), 'OK OPEN XSPACE|94|2|1|0')
        self.assertEqual(shop.wallet(a.pid)['coins'], 3500)
        self.assertIn('H 2|80', await self.ma.block('SHOP', 'SHOP'))
        self.assertIn('I ASTRONAUT|SKINS|15000|0|0|S2|Stellar Odyssey', await self.ma.block('SHOP', 'SHOP'))
        self.assertEqual(await self.ma.ask('WEAR SKINS|ASTRONAUT'), 'OK WEAR ASTRONAUT')
        self.assertEqual((shop.look_on(a.pid, 7), shop.look_on(a.pid, 0), shop.look_on(a.pid, -1)), (2, 0, 0))
        self.assertEqual(await self.ma.ask('OPEN XSPACE|2500'), 'OK OPEN XSPACE|94|2|0|0')         # (repetido: vira copia)
        self.assertEqual(self.s.bank.one('SELECT SUM(n) FROM copies WHERE player=?', a.pid)[0], 1)
        self.assertEqual(shop.wallet(a.pid)['coins'], 1000)
        got = await self.ma.block('CHESTS', 'CHESTS')
        self.assertEqual(got[:2], ['CHESTS 1000', 'O 719|210|70|1|20|40|100|250|15|500|200|2|%d' % (shop.day_start(shop.today() + 1) - self.s.bank.now())])
        self.assertIn('C XSPACE|SKINS|2500|Stellar Odyssey|2|0|2|KSPACE|997|-1|0|0', got)
        self.assertIn('P XSPACE|S16*|%s|0' % ('0' * 42), got)
        self.assertIn('P XSPACE|S30:7,23,34|333|0', got)
        self.assertIn('P XSPACE|S2*|%s|80' % ('2' * 42), got)
        self.assertTrue(any(x.startswith('P XCLASSIC|S4,S5,S7,') for x in got))
        self.assertTrue(all(len(x) < 126 for x in got))
        shop.adjust(a.pid, 2500, 'x')   # (o repetido nao devolve mais Zeni)
        shop.draw = lambda *x: 14
        self.assertEqual(await self.ma.ask('OPEN XAURA|3500'), 'OK OPEN XAURA|14|3|1|0')
        self.assertEqual(await self.ma.ask('WEAR AURAS|RAINBOW'), 'OK WEAR RAINBOW')

    async def test_juntar_todos(self):
        a, shop = self.a, self.shop
        shop.adjust(a.pid, 200000, 'x')
        shop.adjust(a.pid, 200000, 'x')
        shop.adjust(a.pid, 200000, 'x')
        for k in range(129):
            shop.draw = lambda *x: k
            shop.open(a.pid, 'XDEMON', 2500)
        self.assertTrue(shop.has(a.pid, 'DEMON') and shop.has(a.pid, 'SDEMON'))
        self.assertEqual((shop.skins(a.pid), shop.some(a.pid)), (8, [(17, (1 << 42) - 1), (24, (1 << 42) - 1), (31, 1 | 1 << 35 | 1 << 40)]))
        had = shop.wallet(a.pid)['coins']
        self.assertEqual(await self.ma.ask('OPEN XDEMON|2500'), 'NO OWNED')
        self.assertEqual(shop.wallet(a.pid)['coins'], had)

    async def test_chances_e_garantia(self):
        shop, chest = self.shop, next(c for c in self.chests if c['id'] == 'XSPACE')
        prizes, n = shop.prizes(chest), [0] * 4
        for _ in range(20000):
            n[prizes[shop.draw(prizes, 0, 0)][1]] += 1
        for got, want in zip(n, (14380, 4200, 1400, 20)):
            self.assertLess(abs(got - want), 5 * want ** .5)
        self.assertTrue(all(prizes[shop.draw(prizes, 14, 0)][1] >= 2 for _ in range(300)))
        self.assertTrue(all(prizes[shop.draw(prizes, 0, 499)][1] == 3 for _ in range(300)))
        epic = legend = worst_e = worst_l = 0
        self.shop.adjust(self.a.pid, 900000, 'x')
        self.cfg['loja']['sorteio']['por_dia'] = 0
        for _ in range(250):
            try:
                _, r, _, _ = shop.open(self.a.pid, 'XSPACE', 2500)
            except loja.No:
                break
            epic, legend = 0 if r >= 2 else epic + 1, 0 if r == 3 else legend + 1
            worst_e, worst_l = max(worst_e, epic), max(worst_l, legend)
        self.assertTrue(worst_e < 15 and worst_l < 500)
        rows = self.s.bank.all('SELECT reason, amount FROM ledger WHERE player=?', self.a.pid)
        self.assertEqual(sum(r['amount'] for r in rows), shop.wallet(self.a.pid)['coins'])

    async def test_limite_do_dia(self):
        a, shop = self.a, self.shop
        self.cfg['loja']['sorteio']['por_dia'] = 3
        shop.adjust(a.pid, 50000, 'x')
        for cid, price in (('XSPACE', 2500), ('XDEMON', 2500), ('XAURA', 3500)):
            self.assertTrue((await self.ma.ask('OPEN %s|%d' % (cid, price))).startswith('OK OPEN'))
        had, keys = shop.wallet(a.pid)['coins'], shop.keys(a.pid)
        for cid, price in (('XSPACE', 2500), ('XCYBER', 2500)):
            self.assertEqual(await self.ma.ask('OPEN %s|%d' % (cid, price)), 'NO LIMIT')
        self.assertEqual((shop.wallet(a.pid)['coins'], shop.keys(a.pid)), (had, keys))     # (nada e cobrado)
        self.assertEqual(shop.today_opened(a.pid), (3, 3))
        self.assertEqual(shop.today_opened(self.b.pid), (0, 3))
        self.s.bank.run("UPDATE ledger SET at=? WHERE reason='CHEST'", shop.day_start(shop.today()) - 1)     # (no dia seguinte, de novo)
        self.assertTrue((await self.ma.ask('OPEN XSPACE|2500')).startswith('OK OPEN'))

    async def test_parte_de_um_pacote_vai_para_a_luta(self):
        a, b, shop = self.a, self.b, self.shop
        shop.adjust(a.pid, 9000, 'x')
        for k in (87, 127, 3):
            shop.draw = lambda *x: k
            shop.open(a.pid, 'XCYBER', 2500)
        await self.ma.ask('WEAR SKINS|SCYBER')
        x, y = await self.queue(a, b, 'C')
        self.assertEqual((a.skins, b.skins), ('SKINS 0 0',) * 2)
        self.assertEqual(x.flags >> 8, 0)
        m = next(iter(self.s.matches.values()))
        self.assertEqual(m.some, 'OWN %d 12 %x\nOWN %d 19 8\nLOOK %s\n' % (x.side, 1 | 1 << 40, x.side, '0 19' if x.side else '19 0'))

    async def test_cada_lutador_com_o_seu(self):
        a, b, shop = self.a, self.b, self.shop
        shop.adjust(a.pid, 9000, 'x')
        for k in (87, 127, 3):                                     # (Goku e Janemba com o do bau; Gohan jovem com o comum)
            shop.draw = lambda *x: k
            shop.open(a.pid, 'XCYBER', 2500)
        self.assertEqual(await self.ma.ask('WEAR SKINS|CYBERPUNK|0'), 'OK WEAR CYBERPUNK')
        self.assertEqual(await self.ma.ask('WEAR SKINS|SCYBER|3'), 'OK WEAR SCYBER')
        for bad, no in (('CYBERPUNK|3', 'NOTYOURS'), ('SCYBER|0', 'NOTYOURS'), ('CYBERPUNK|42', 'GONE'), ('CYBERPUNK|-1', 'GONE')):
            self.assertEqual(await self.ma.ask('WEAR SKINS|' + bad), 'NO ' + no)
        want = [12, 0, 0, 19] + [0] * 38
        self.assertEqual(shop.suits(a.pid), want)
        self.assertEqual((shop.look_on(a.pid, 0), shop.look_on(a.pid, 3), shop.look_on(a.pid, 40)), (12, 19, 0))
        line = ''.join('%02x' % n for n in want)
        self.assertIn('W ' + line, await self.ma.block('SHOP', 'SHOP'))
        self.assertIn('W 0', await self.mb.block('SHOP', 'SHOP'))
        x, _ = await self.queue(a, b, 'C')
        m = next(iter(self.s.matches.values()))
        self.assertEqual(m.suits, 'SUIT %d %s\n' % (x.side, line))
        await self.ma.ask('WEAR SKINS|CYBERPUNK')                      # (sem dizer quem: todos os que o tem)
        self.assertEqual(shop.suits(a.pid), [12] + [0] * 39 + [12, 0])
        self.assertEqual(await self.ma.ask('WEAR SKINS||0'), 'OK WEAR ')
        self.assertEqual(shop.suits(a.pid), [0] * 40 + [12, 0])
        await self.ma.ask('WEAR SKINS|')
        self.assertEqual(shop.suits_line(a.pid), '')

    async def test_chaves(self):
        a, b, shop, l = self.a, self.b, self.shop, self.cfg['loja']
        ids = [k['id'] for k in l['chaves']]
        self.assertEqual(sorted(c['chave'] for c in l['baus'] if 'chave' in c), sorted(ids))        # (cada bau tem a sua, e so a sua)
        self.assertEqual({k['id']: k['preco'] for k in l['chaves'] if 'preco' in k}, {'KAURA': 15000, 'KMAGIC': 15000})   # (so estas a venda)
        self.assertEqual(await self.mb.ask('BUYKEY KSPACE|0'), 'NO GONE')
        for k in l['chaves']:
            if k['id'] in ('KSPACE', 'KDEMON'):
                k['preco'] = 1000
        shop.adjust(b.pid, 10000, 'x')
        self.assertEqual(await self.mb.ask('OPEN XSPACE|2500'), 'NO KEY')
        self.assertEqual(shop.wallet(b.pid)['coins'], 10000)                       # (sem chave, nada e cobrado)
        for bad, no in (('KSPACE|1', 'PRICE'), ('KSPACE|-1000', 'PRICE'), ('KNATAL|0', 'GONE'), ('KNATAL|1000', 'GONE'), ('NADA|1', 'GONE')):
            self.assertEqual(await self.mb.ask('BUYKEY ' + bad), 'NO ' + no)
        self.assertEqual(await self.mb.ask('BUYKEY KSPACE|1000'), 'OK KEY KSPACE|1')
        self.assertIn('Y KSPACE|1|Star Compass Key', await self.mb.block('SHOP', 'SHOP'))
        self.assertTrue((await self.mb.ask('OPEN XSPACE|2500')).startswith('OK OPEN XSPACE|'))
        self.assertEqual(shop.keys(b.pid), {})
        self.assertEqual(await self.mb.ask('OPEN XSPACE|2500'), 'NO KEY')
        await self.mb.ask('BUYKEY KDEMON|1000')
        self.assertEqual(await self.mb.ask('OPEN XSPACE|2500'), 'NO KEY')          # (a de outro bau nao serve)
        shop.adjust(b.pid, -99999, 'x')
        self.assertEqual(await self.mb.ask('OPEN XDEMON|2500'), 'NO COINS')
        self.assertEqual(shop.keys(b.pid), {'KDEMON': 1})                          # (sem Zeni, a chave fica)
        for r in self.s.bank.all('SELECT player, item, SUM(amount) n FROM chest_keylog GROUP BY player, item'):
            self.assertEqual(r['n'], shop.keys(r['player']).get(r['item'], 0))
        code = shop.make_code('KNATAL', 1, 5)
        self.assertEqual(await self.mb.ask('CODE ' + code), 'OK CODE 0|Polar Star Key')
        self.assertEqual(shop.keys(b.pid)['KNATAL'], 1)

    async def test_bau_gratis_e_de_moedas(self):
        a, b, shop, ma, now = self.a, self.b, self.shop, self.ma, self.s.bank.now
        self.s.bank.run('DELETE FROM chest_keys'), self.s.bank.run('DELETE FROM chest_keylog')
        async def line(m, cid):
            return next(x for x in await m.block('CHESTS', 'CHESTS') if x.startswith('C ' + cid))
        self.assertEqual(await line(ma, 'XFREE'), 'C XFREE|EXTRAS|0|Free Chest|0|0|0|-|0|0|0|0|834|160|5|1|0|7200')
        self.assertEqual(await line(ma, 'XCOIN'), 'C XCOIN|EXTRAS|2000|Key Chest|0|0|0|-|0|0|0|0|809|180|10|1')
        names = [k for k, _ in shop.prizes(self.chests[0])]
        shop.draw = lambda *x: names.index('KSPACE')
        self.assertEqual(await ma.ask('OPEN XFREE|0'), 'OK OPEN XFREE|%d|3|1|0' % names.index('KSPACE'))
        self.assertEqual((await ma.ask('OPEN XFREE|0'), shop.keys(a.pid)), ('NO WAIT', {'KSPACE': 1}))
        self.assertTrue((await self.mb.ask('OPEN XFREE|0')).startswith('OK OPEN'))        # (cada conta tem a sua hora)
        self.clock.t += 7190
        self.assertEqual(await ma.ask('OPEN XFREE|0'), 'NO WAIT')
        self.assertTrue(0 < shop.free_in(a.pid, self.chests[0]) <= 10)
        self.clock.t += 11
        self.assertTrue((await ma.ask('OPEN XFREE|0')).startswith('OK OPEN'))
        self.assertEqual(await ma.ask('OPEN XFREE|0'), 'NO WAIT')
        self.cfg['loja']['sorteio']['gratis'] = 5                                         # (o dono mudou: vale na hora)
        self.clock.t += 301
        self.assertTrue((await ma.ask('OPEN XFREE|0')).startswith('OK OPEN'))
        next(c for c in self.chests if c['id'] == 'XSPACE')['preco'] = 0                  # (os outros: so a chave)
        shop.draw = lambda *x: 0
        self.assertEqual((await ma.ask('OPEN XSPACE|0'), await ma.ask('OPEN XSPACE|0'), await ma.ask('OPEN XDEMON|2500')), ('OK OPEN XSPACE|0|0|1|0', 'OK OPEN XSPACE|0|0|0|0', 'NO KEY'))
        self.assertEqual((shop.keys(a.pid), shop.wallet(a.pid)['coins']), ({'KSPACE': 1}, 0))
        self.assertEqual(await ma.ask('OPEN XCOIN|2000'), 'NO COINS')
        shop.adjust(a.pid, 2000, 'x')
        self.assertEqual(await ma.ask('OPEN XCOIN|2000'), 'OK OPEN XCOIN|0|0|1|0')
        self.assertEqual(shop.wallet(a.pid)['coins'], 300)

    async def test_chave_da_vitoria(self):
        a, b, shop = self.a, self.b, self.shop
        self.s.bank.run('DELETE FROM chest_keys'), self.s.bank.run('DELETE FROM chest_keylog')
        steps, bank = self.cfg['moedas']['passos_min'], self.s.bank
        def fight(k, winner, steps=steps, left=None):
            bank.casual('M%d' % k, 0, 'C', [a.pid, b.pid], [0, 1], winner, '', 60, steps)
            shop.fight('M%d' % k, 0, 'C', [a.pid, b.pid], winner, steps, left)
        fight(1, 0), fight(2, 1), fight(3, -1), fight(4, 0, steps - 1)
        def won(p):
            return [(r['ref'], r['amount']) for r in bank.all("SELECT * FROM ledger WHERE player=? AND reason='WINCHEST' ORDER BY id", p.pid)]
        self.assertEqual(([x for x, _ in won(a)], [x for x, _ in won(b)], shop.keys(a.pid)), (['M1:0'], ['M2:0'], {}))       # (quem vence, uma vez; nada de chaves)
        prizes = dict(shop.prizes(next(c for c in self.chests if c['id'] == 'XWIN')))
        coins = won(b)[0][1]
        line = 'Q M2:0|%d|%d' % (coins, prizes['Z%d' % coins])
        self.assertIn(line, await self.mb.block('SHOP', 'SHOP'))
        self.assertEqual(shop.wallet(b.pid)['coins'], bank.one('SELECT SUM(amount) FROM ledger WHERE player=?', b.pid)[0])
        shop.fight('M2', 0, 'C', [a.pid, b.pid], 1, steps, None)                              # (a mesma luta nunca paga de novo)
        self.assertEqual(len(won(b)), 1)
        self.clock.t += 100
        self.assertFalse(any(x.startswith('Q ') for x in await self.mb.block('SHOP', 'SHOP')))
        for k in range(5, 20):
            fight(k, 0)
        self.assertLessEqual(len(won(a)), self.cfg['moedas']['par_cheio'])                    # (contra o mesmo rival nao se junta sem fim)
        got = await self.mb.block('CHESTS', 'CHESTS')
        self.assertTrue(all(len(x) < 126 for x in got) and not any('XWIN' in x for x in got))  # (nao esta na loja)
        self.assertEqual(await self.mb.ask('OPEN XWIN|0'), 'NO GONE')
        n = len(won(b))
        self.cfg['loja']['chaves_ganhas']['vitoria'] = False
        self.clock.t += 86400
        fight(30, 1)
        self.assertEqual(len(won(b)), n)
        prizes, n = shop.prizes(next(c for c in self.chests if c['id'] == 'XFREE')), [0] * 4
        for _ in range(20000):
            n[prizes[shop.draw(prizes, 999, 9999, [834, 160, 5, 1])][1]] += 1            # (sem garantia: as chances dele, e so)
        for x, want in zip(n, (16680, 3200, 100, 20)):
            self.assertLess(abs(x - want), 5 * want ** .5)

    async def test_esferas_do_dragao(self):
        b, shop, bank = self.b, self.shop, self.s.bank
        bank.run('DELETE FROM chest_keys'), bank.run('DELETE FROM chest_keylog')
        with tempfile.TemporaryDirectory() as folder:
            s = self.s.spheres
            s.folder = os.path.join(folder, 'esferas')
            self.assertEqual(s.step(), 0)                                                     # (sem a pasta, nada)
            os.mkdir(s.folder)
            def ask(name, q):
                with open(os.path.join(s.folder, name + '.json'), 'w', encoding='utf-8') as f:
                    f.write(q if isinstance(q, str) else json.dumps(q))
            ask('111-1', {'id': '111-1', 'conta': b.pid})
            ask('bad', '{'), ask('bad2', {'id': 'outro', 'conta': b.pid}), ask('bad3', {'id': 'bad3', 'conta': 'NADA'}), ask('bad4', '[]'), ask('bad5', {'id': 'bad5', 'conta': ['x']})
            self.assertEqual((s.step(), shop.keys(b.pid)), (1, {'KDRAGON': 1}))
            self.assertEqual(sorted(os.listdir(s.folder)), ['bad%s.json.ruim' % k for k in ('', '2', '3', '4', '5')])
            ask('111-1', {'id': '111-1', 'conta': b.pid})
            self.assertEqual((s.step(), shop.keys(b.pid)), (0, {'KDRAGON': 1}))               # (o mesmo pedido nunca paga de novo)
        self.assertIn('Y KDRAGON|1|Shenlong Key', await self.mb.block('SHOP', 'SHOP'))
        got = await self.mb.block('CHESTS', 'CHESTS')
        self.assertTrue(any(x == 'C XDRAGON|EXTRAS|0|Dragon Ball Chest|0|0|0|KDRAGON|1|-1|0|2|0|550|450|0' for x in got))
        self.assertTrue(any(x == 'P XDRAGON|Y6,Y7,Y8,Y0,Y1,Y2,Y3,Y4|11122222|0' for x in got))
        coins = shop.wallet(b.pid)['coins']
        self.assertTrue((await self.mb.ask('OPEN XDRAGON|0')).startswith('OK OPEN XDRAGON|'))
        self.assertEqual((sum(shop.keys(b.pid).values()), 'KDRAGON' in shop.keys(b.pid), shop.wallet(b.pid)['coins']), (1, False, coins))
        self.assertEqual(await self.mb.ask('OPEN XDRAGON|0'), 'NO KEY')

    async def test_evento_de_natal(self):
        b, shop, l = self.b, self.shop, self.cfg['loja']
        l['eventos'] = [dict(l['eventos'][0], de=self.s.bank.now() - 5, ate=self.s.bank.now() + 2 * 86400)]
        self.assertTrue(any(x.startswith('V KNATAL|Night of the Polar Star|') for x in await self.mb.block('GOALS', 'GOALS')))
        self.assertTrue(any(x.startswith('C XNATAL|SKINS|4000|') and '|KNATAL|0|-1|172' in x for x in await self.mb.block('CHESTS', 'CHESTS')))
        self.assertEqual(await self.mb.ask('DAILY'), 'OK DAILY 50|KNATAL')
        self.assertEqual(await self.mb.ask('DAILY'), 'NO TAKENTODAY')
        self.assertEqual(shop.keys(b.pid), {'KNATAL': 1})
        l['chaves_ganhas'] = {'diario': [], 'objetivos_do_dia': True, 'objetivos_da_semana': True}
        real, shop.goals = shop.goals, lambda p: [(*g[:4], g[3], *g[5:]) for g in type(shop).goals(shop, p)]
        self.assertEqual(await self.mb.ask('CLAIM D1'), 'OK CLAIM 80')
        self.assertEqual(await self.mb.ask('CLAIM D2'), 'OK CLAIM 120')
        coins, keys = shop.claim(b.pid, 'D3')                                      # (os tres: uma ao acaso, que nunca e a do evento, e a do evento)
        self.assertTrue(coins == 60 and len(keys) == 2 and keys[0] != 'KNATAL' and keys[1] == 'KNATAL')
        self.assertEqual(await self.mb.ask('CLAIM D3'), 'NO CLAIMED')
        self.assertEqual([len(shop.claim(b.pid, g)[1]) for g in ('W1', 'W3', 'W2')], [0, 0, 1])      # (os tres da semana: uma)
        self.assertEqual(shop.keys(b.pid)['KNATAL'], 2)
        self.clock.t += 3 * 86400                                                  # (acabou: nem o presente do dia da mais)
        self.assertEqual(await self.mb.ask('DAILY'), 'OK DAILY 50')
        self.assertEqual(shop.keys(b.pid)['KNATAL'], 2)


class Painel(Base):
    """O app do dono do servidor (painel.py)."""
    async def asyncSetUp(self):
        await super().asyncSetUp()
        self.n = 0

    async def dial(self, first):
        r, w = await self.who('X', forwarded='9.9.9.9').dial()
        w.write((first + '\n').encode())
        return r, w, json.loads(await get(r))

    async def pair(self, name='MOTO'):
        r, w, got = await self.dial('ADMIN 1 PAIR %s|%s' % (painel.pair_code(self.s.bank).lower(), name))
        self.assertEqual(got['device'], name)
        self.key, self.io = got['key'], (r, w)

    async def ask(self, q, **k):
        r, w = self.io
        self.n += 1
        w.write((json.dumps({'n': self.n, 'q': q, **k}) + '\n').encode())
        got = json.loads(await get(r))
        self.assertEqual(got['n'], self.n)
        return got

    async def ok(self, q, **k):
        got = await self.ask(q, **k)
        self.assertIn('ok', got, got)
        return got['ok']

    async def test_baus(self):
        """O limite, as chances, as chaves e os eventos dos baus: na hora, e de novo quando o servidor liga."""
        a, shop, l = self.who('ANA'), self.s.bank.shop, self.cfg['loja']
        l['baus'] = self.chests
        await a.session()
        await self.pair()
        d = await self.ok('chests')
        self.assertEqual((d['odds'], len(d['chests']), len(d['keys']), d['days'], d['today']), ([719, 210, 70, 1], 14, 11, [], [0, 0, 0]))
        self.assertIn('no', await self.ask('setodds', chest='XSPACE', odds=[700, 200, 95, 5]))
        await self.ok('setodds', chest='XFREE', odds=[800, 150, 49, 1])
        self.assertEqual(next(c for c in (await self.ok('chests'))['chests'] if c['id'] == 'XFREE')['odds'], [800, 150, 49, 1])
        self.assertEqual(l['sorteio']['chances'], [719, 210, 70, 1])
        for hide in (False, True, False):                          # (uma colecao estreia uma vez so: o destaque conta da primeira)
            await self.ok('setitem', item='XOLIMPO', hide=hide)
        chest = next(c for c in self.s.bank.shop.chests() if c['id'] == 'XOLIMPO')
        self.assertTrue(self.s.bank.shop.fresh(chest) and not chest['so_codigo'])
        await self.ok('setitem', item='XOLIMPO', hide=True)
        await self.ok('setodds', chest='XFREE', odds=None)
        await self.ok('setodds', chest='XDRAGON', odds=[0, 700, 300, 0])
        for bad in ([1, 700, 299, 0], [0, 1000, 0, 0], [0, 700, 299, 1]):
            self.assertIn('no', await self.ask('setodds', chest='XDRAGON', odds=bad), bad)
        await self.ok('setodds', chest='XDRAGON', odds=None)
        self.assertEqual([g['name'] for g in d['groups']], ['Limites e garantia', 'Zeni de volta por repetida', 'Chaves de graça'])
        await self.ok('knob', id='loja.sorteio.por_dia', value=2)
        await self.ok('factory')                                   # (nao mexe nos baus)
        self.assertEqual(shop.today_opened(a.pid), (0, 2))
        self.assertEqual((await self.ok('control'))['changed'], 0)
        for bad in ([700, 210, 70, 1], [1000, 0, 0, 0], [997, 1, 1, True], [500, 500], 'x', [719.0, 210, 70, 1]):
            self.assertIn('no', await self.ask('setodds', odds=bad), bad)
        await self.ok('setodds', odds=[700, 200, 95, 5])
        await self.ok('setkey', key='KSPACE', price=300)
        await self.ok('setkey', key='KDEMON', price=-1)
        await self.ok('setkey', key='KNATAL', price=5000)
        self.assertIn('no', await self.ask('setkey', key='NADA', price=1))
        await self.ok('setgiftdays', days=[7, 1])
        self.assertIn('no', await self.ask('setgiftdays', days=[8]))
        now = self.s.bank.now()
        e = {'name': 'CARNIVAL', 'key': 'KCYBER', 'from': now - 10, 'until': now + 1000}
        for x in list((await self.ok('chests'))['events']):
            await self.ok('dropchestevent', id=x['id'])
        self.assertIsNone(shop.season_event())
        await self.ok('setchestevent', **e)
        self.assertEqual(shop.season_event()['chave'], 'KCYBER')
        for bad in ({'until': now - 20}, {'key': 'NADA'}, {'name': 'A|B'}, {'name': ''}, {}, {'id': 'NADA'}):      # ({}: duas ao mesmo tempo)
            self.assertIn('no', await self.ask('setchestevent', **{**e, **bad}), bad)
        mine = shop.season_event()['id']
        await self.ok('setchestevent', **{**e, 'id': mine, 'until': now + 5000})
        self.assertEqual((shop.season_event()['id'], shop.season_event()['ate']), (mine, now + 5000))
        want = [json.dumps(l[k]) for k in ('sorteio', 'chaves', 'chaves_ganhas', 'eventos')]
        self.assertEqual((l['sorteio']['chances'], shop.key('KSPACE')['preco'], shop.key('KNATAL')['preco'], 'preco' in shop.key('KDEMON'), l['chaves_ganhas']['diario']),
                         ([700, 200, 95, 5], 300, 5000, False, [1, 7]))
        fresh = json.loads(json.dumps(CFG))
        self.s.cfg['loja'].update({k: fresh['loja'][k] for k in ('sorteio', 'chaves', 'chaves_ganhas', 'eventos')})
        controle.Control(self.s)                                   # (ligou de novo)
        self.assertEqual([json.dumps(l[k]) for k in ('sorteio', 'chaves', 'chaves_ganhas', 'eventos')], want)
        self.s.control = self.s.bank.shop.control
        await self.ok('setodds', odds=None)
        await self.ok('setkey', key='KNATAL', price=None)
        self.assertEqual((l['sorteio']['chances'], 'preco' in shop.key('KNATAL')), ([719, 210, 70, 1], False))
        await self.ok('give', id=a.pid, item='KNATAL', count=3)        # (chaves de presente, por codigo e para todos)
        await self.ok('take', id=a.pid, item='KNATAL')
        self.assertEqual(shop.keys(a.pid), {'KNATAL': 2})
        await self.ok('giftall', who='all', item='KAURA', ref='abcdefgh1')
        self.assertEqual((await self.ok('giftall', who='all', item='KAURA', ref='abcdefgh1'))['people'], 0)
        await self.ok('letter', id=a.pid, text='OI', item='KMAGIC', ref='abcdefgh2')
        self.assertTrue(self.s.mail.claim(a.pid, self.s.bank.one('SELECT MAX(id) FROM mails WHERE player=?', a.pid)[0]))   # (resgatado na caixa)
        await self.ok('newcode', item='KSPACE', uses=1, days=1)
        for q, k in (('give', {'id': a.pid}), ('giftall', {'who': 'all', 'ref': 'abcdefgh3'}), ('newcode', {'uses': 1, 'days': 1})):
            self.assertIn('no', await self.ask(q, item='XSPACE', **k))
        d = await self.ok('account', id=a.pid)
        self.assertEqual({k['id']: k['n'] for k in d['keys']}, {'KNATAL': 2, 'KAURA': 1, 'KMAGIC': 1})
        self.assertEqual(d['opened'], [0, 2])
        self.s.bank.run('INSERT INTO owned VALUES(?,?,?)', a.pid, 'ASTRONAUT:7', now)
        self.assertEqual([(i['name'], i['chr']) for i in (await self.ok('account', id=a.pid))['items']], [('Stellar Odyssey', 7)])

    async def test_bot(self):
        """O bot do Discord: as ordens saem, cada premio chega uma vez so na conta e aparece no perfil dela."""
        a, b, bank, r = self.who('ANA'), self.who('BIA'), self.s.bank, self.s.robot
        await a.session(), await b.session()
        await self.pair()
        with tempfile.TemporaryDirectory() as d:
            r.folder = os.path.join(d, 'bot')
            self.assertEqual((r.step(), (await self.ok('bot'))['age'], (await self.ok('account', id=a.pid))['discord']), (0, None, {'who': None, 'known': False, 'won': []}))
            self.assertIn('no', await self.ask('botsay', channel='11', text='oi', ref='abcdefg0'))      # (sem bot, nada fica na fila)
            os.makedirs(os.path.join(r.folder, 'premios'))
            def tell(**k):
                with open(os.path.join(r.folder, 'estado.json'), 'w', encoding='utf-8') as f:
                    json.dump({'canais': [{'id': '11', 'nome': 'bate-papo', 'grupo': 'CHAT'}], 'vinculos': {'5' * 18: a.pid}, 'nomes': {'5' * 18: 'Aninha'}, 'esferas': {'5' * 18: 3},
                               'ajustes': {'esferas': True, 'esfera_min': 1, 'esfera_canal': '11'}, 'falas': [{'msg': 'm1', 'titulo': 'x'}], 'respostas': [], **k}, f)
            def orders():
                p = os.path.join(r.folder, 'ordens')
                out = []
                for n in sorted(os.listdir(p)) if os.path.isdir(p) else []:
                    with open(os.path.join(p, n), encoding='utf-8') as f:
                        out.append(json.load(f))
                    os.remove(os.path.join(p, n))
                return out
            def claim(drop, who, user, name=None):
                name = name or '%s-%s' % (drop, user)
                with open(os.path.join(r.folder, 'premios', name + '.json'), 'w', encoding='utf-8') as f:
                    json.dump({'id': name, 'solto': drop, 'conta': who, 'discord': user, 'quem': 'x'}, f)
            tell()
            got = await self.ok('bot')
            self.assertEqual((got['alive'], got['people'][0]['name'], got['people'][0]['spheres'], got['drops']), (True, 'ANA', 3, []))
            q = {'channel': '11', 'item': 'KSPACE', 'count': 2, 'name': 'Chave da Bússola', 'people': 1, 'minutes': 60, 'text': 'Corre! é já', 'ref': 'abcdefg1'}
            for bad in ({'channel': '99'}, {'item': 'NADA'}, {'item': 'XSPACE'}, {'people': 0}, {'minutes': 0}, {'count': 99}, {'item': 'LSPACE:0'}, {'item': 'GOD:1'}, {'ref': 'x'}, {'text': 'x' * 501}):
                self.assertIn('no', await self.ask('botdrop', **{**q, **bad}), bad)
            self.assertEqual(orders(), [])
            one = (await self.ok('botdrop', **q))['id']
            self.assertEqual(await self.ok('botdrop', **q), {})                               # (o mesmo toque de novo)
            o, = orders()
            self.assertEqual((o['faz'], o['solto'], o['premio'], o['foto'], o['pessoas']), ('solta', one, '2x Chave da Bússola', 'k0', 1))
            claim('nada', a.pid, '5'), claim(one, 'NADA', '6'), claim(one, a.pid, '7', 'errado|')if os.name != 'nt' else None
            self.assertEqual(r.step(), 0)
            claim(one, a.pid, '5')
            self.assertEqual((r.step(), bank.shop.keys(a.pid)), (1, {'KSPACE': 2}))
            claim(one, a.pid, '5'), claim(one, b.pid, '6')                                    # (de novo, e depois do ultimo)
            self.assertEqual((r.step(), bank.shop.keys(a.pid), bank.shop.keys(b.pid)), (0, {'KSPACE': 2}, {}))
            coins = bank.shop.wallet(b.pid)['coins']
            two = (await self.ok('botdrop', channel='11', coins=1500, people=5, minutes=10, ref='abcdefg2'))['id']
            three = (await self.ok('botdrop', channel='11', item='LSPACE:7', people=5, minutes=10, ref='abcdefg3'))['id']
            self.assertEqual([(o['premio'], o['foto']) for o in orders()], [('1.500 Zeni', ''), ('Galaxy Sovereign', '30-7')])
            claim(two, b.pid, '6'), claim(three, b.pid, '6')
            self.assertEqual((r.step(), bank.shop.wallet(b.pid)['coins'], bank.shop.parts(b.pid, 'LSPACE')), (2, coins + 1500, 1 << 7))
            claim(two, a.pid, '6')                                                            # (a mesma pessoa do Discord, com outra conta)
            self.clock.t += 3600
            claim(three, a.pid, '5')                                                          # (muito depois do fim)
            self.assertEqual(r.step(), 0)
            await self.ok('botstop', id=two)
            self.assertIn('no', await self.ask('botstop', id=two))
            self.assertEqual(orders()[0]['faz'], 'encerra')
            p = (await self.ok('account', id=a.pid))['discord']
            self.assertEqual((p['who'], [(w['item'], w['n']) for w in p['won']]), ({'user': '5' * 18, 'name': 'Aninha', 'spheres': 3}, [('KSPACE', 2)]))
            self.assertEqual(sum(len(x['claims']) for x in (await self.ok('bot'))['drops']), 3)
            # o que se repete sozinho
            await self.ok('botauto', channel='11', item='KAURA', people=3, minutes=30, every=5)
            rule = (await self.ok('bot'))['auto'][0]
            r.auto()
            self.assertEqual(orders(), [])
            t = time.localtime(self.clock.t)
            self.clock.t += 86400 + (12 - t.tm_hour) * 3600
            r.auto(), r.auto()
            self.assertEqual([o['faz'] for o in orders()], ['solta'])
            await self.ok('botauto', id=rule['id'], on=False)
            self.clock.t += 86400
            r.auto()
            self.assertEqual(orders(), [])
            await self.ok('botauto', id=rule['id'], drop=True)
            self.assertEqual((await self.ok('bot'))['auto'], [])
            # o resto
            await self.ok('botsay', channel='11', title='Olá', text='Torneio às 20h 🔥', ping=True, ref='abcdefg4')
            await self.ok('botsay', channel='11', title='Quem vence?', options=['Goku', 'Vegeta'], hours=24, ref='abcdefg5')
            self.assertIn('no', await self.ask('botsay', channel='11', title='Quem vence?', options=['Goku'], hours=24, ref='abcdefg6'))
            await self.ok('botunsay', msg='m1'), await self.ok('botsphere'), await self.ok('botsphere', user='5' * 18, have=6)
            await self.ok('botset', name='esferas', value=False), await self.ok('botset', name='esfera_min', value=2)
            for bad in (('nada', True), ('esfera_min', 0), ('esfera_min', True), ('esferas', 3), ('esfera_canal', '99')):
                self.assertIn('no', await self.ask('botset', name=bad[0], value=bad[1]), bad)
            await self.ok('botlink', user='6' * 18, id=b.pid), await self.ok('botlink', user='5' * 18)
            for bad in ({'user': '6' * 18, 'id': a.pid}, {'user': 'x', 'id': b.pid}, {'user': '7' * 18}):
                self.assertIn('no', await self.ask('botlink', **bad), bad)
            await self.ok('botanswer', topic='Torneio', keys=['torneio'], text='Sábado!')
            self.assertIn('no', await self.ask('botanswer', topic='Outro'))
            self.assertEqual([o['faz'] for o in orders()], ['fala', 'enquete', 'apaga', 'esfera', 'esferas_de', 'ajuste', 'ajuste', 'vincula', 'vincula', 'resposta'])
            # o sorteio
            had = {p.pid: bank.shop.wallet(p.pid)['coins'] for p in (a, b)}
            got = await self.ok('raffle', who='all', winners=1, coins=700, ref='abcdefg7')
            self.assertEqual((got['among'], sum(bank.shop.wallet(k)['coins'] - v for k, v in had.items())), (2, 700))
            for bad in ({'ref': 'abcdefg7'}, {'fights': 5}, {'winners': 0}, {'coins': 0}):
                self.assertIn('no', await self.ask('raffle', **{'who': 'all', 'winners': 1, 'coins': 700, 'ref': 'abcdefg8', **bad}), bad)
            # o perfil inteiro, e uma skin de um lutador so
            await self.ok('give', id=a.pid, item='RSPACE:3')
            self.assertIn('no', await self.ask('give', id=a.pid, item='RSPACE:3'))
            self.assertIn('no', await self.ask('give', id=a.pid, item='RSPACE:42'))
            self.assertIn('no', await self.ask('newcode', item='RSPACE:3', uses=1, days=1))
            bank.shop.wear(a.pid, 'SKINS', 'RSPACE', 3)
            p = await self.ok('account', id=a.pid)
            self.assertEqual((p['suits'][3], sum(p['suits']), p['chars'], p['chests']), (23, 23, [], []))

    async def test_entrada(self):
        code = painel.pair_code(self.s.bank)
        for bad in ('PAIR ABCDEFGH2345|X', 'PAIR |X', 'KEY ' + '0' * 64, 'KEY ', 'NADA', ''):
            self.assertEqual((await self.dial('ADMIN 1 ' + bad))[2], {'no': 'key'}, bad)
        self.assertEqual((await self.dial('ADMIN 2 KEY x'))[2], {'no': 'version'})
        got = (await self.dial('ADMIN 1 PAIR %s|A' % code))[2]
        self.assertEqual((await self.dial('ADMIN 1 KEY ' + got['key']))[2], {'ok': 1, 'device': 'A'})
        self.assertEqual((await self.dial('ADMIN 1 PAIR %s|B' % code))[2], {'no': 'key'})       # (um uso so)
        late = painel.pair_code(self.s.bank)
        self.clock.t += painel.PAIR_S
        self.assertEqual((await self.dial('ADMIN 1 PAIR %s|B' % late))[2], {'no': 'key'})
        self.assertEqual((await self.dial('ADMIN 1 KEY ' + got['key']))[2]['no'], 'wait')        # (8 erros: espera)
        saved = '\n'.join(self.s.bank.db.iterdump())
        self.assertNotIn(got['key'], saved)
        self.assertNotIn(code.replace('-', ''), saved)

    async def test_aparelho_tirado_sai_na_hora(self):
        await self.pair('UM')
        first = self.io
        await self.pair('DOIS')
        ds = (await self.ok('server'))['devices']
        self.assertEqual([d['name'] for d in ds if d['me']], ['DOIS'])
        await self.ok('dropdevice', id=next(d['id'] for d in ds if not d['me']))
        self.io = first
        self.assertEqual((await self.ask('home'))['no'], 'key')

    async def test_inicio_e_ao_vivo(self):
        await self.pair()
        a, b = self.who('ANA'), self.who('BIA')
        x, y = await self.queue(a, b, 'C')
        x.begin(), y.begin(), x.play(10), y.play(10)
        await asyncio.sleep(.1)
        h = await self.ok('home')
        self.assertEqual((h['online'], h['fighting'], h['matches'], h['accounts'], len(h['days'])), (2, 2, 1, 2, 14))
        self.assertEqual(h['days'][-1][1], 2)
        self.assertEqual({p['name'] for p in h['latest']}, {'ANA', 'BIA'})
        live = await self.ok('live')
        self.assertEqual([p['doing'] for p in live['people']], ['fight', 'fight'])
        await self.ok('endmatch', id=live['matches'][0]['id'])
        await asyncio.sleep(.1)
        self.assertEqual((await self.ok('live'))['matches'], [])
        self.assertIsNone(self.s.bank.one('SELECT * FROM matches'))                              # (nao conta para ninguem)

    async def test_fechar_sala(self):
        await self.pair()
        a = self.who('ANA')
        wait = asyncio.ensure_future(a.wait('HOST 0000ABCD|1|3|SALA|'))
        while '0000ABCD' not in self.s.rooms:
            await asyncio.sleep(.01)
        self.assertEqual((await self.ok('live'))['rooms'][0]['host'], 'ANA')
        await self.ok('closeroom', id='0000ABCD')
        self.assertEqual(self.s.rooms, {})
        with self.assertRaises((EOFError, OSError)):
            await wait
        self.assertIn('no', await self.ask('closeroom', id='0000ABCD'))

    async def test_contas(self):
        await self.pair()
        a = self.who('ANA')
        m = await a.session()
        for n in ('BIA', 'CAIO', 'A_B'):
            self.s.bank.create(n, '')
        got = await self.ok('accounts', s='an')
        self.assertEqual([(r['id'], r['on'], got['total']) for r in got['rows']], [(a.pid, True, 1)])
        self.assertEqual((await self.ok('accounts', s='_'))['total'], 1)                         # (o _ nao vale por qualquer letra)
        self.assertEqual((await self.ok('accounts', s=a.pid.lower()))['total'], 1)
        for o in painel.ORDERS:
            self.assertEqual(len((await self.ok('accounts', o=o))['rows']), 4)
        self.assertEqual(await self.ok('coins', id=a.pid, amount=500), {'coins': 500})
        self.assertEqual(await self.ok('coins', id=a.pid, amount=-900), {'coins': 0})
        await self.ok('give', id=a.pid, item='ASTRONAUT')
        self.assertIn('no', await self.ask('give', id=a.pid, item='ASTRONAUT'))
        self.s.bank.shop.wear(a.pid, 'SKINS', 'ASTRONAUT')
        d = await self.ok('account', id=a.pid)
        self.assertEqual([(i['id'], i['worn']) for i in d['items']], [('ASTRONAUT', True)])
        text, p = json.dumps(d), self.s.bank.player(a.pid)
        for secret in (p['pass'], a.token, banco.digest(a.token), '9.9.9.9', '127.0.0.1'):
            self.assertNotIn(secret, text)
        await self.ok('take', id=a.pid, item='ASTRONAUT')
        self.assertEqual(self.s.bank.shop.worn(a.pid), {})
        self.s.bank.lock(a.pid, 900)
        await self.ok('unlock', id=a.pid)
        self.assertEqual(self.s.bank.locked(a.pid), 0)
        await self.ok('ban', id=a.pid, on=True)
        with self.assertRaises((EOFError, OSError)):
            await get(m.r)
        with self.assertRaisesRegex(ValueError, 'BANNED'):
            await a.session()
        self.assertEqual((await self.ok('accounts', banned=True))['total'], 1)
        await self.ok('ban', id=a.pid, on=False)
        await a.session()
        new = (await self.ok('password', id=a.pid))['password']
        self.assertTrue(banco.check_pass(new, self.s.bank.player(a.pid)['pass']))
        with self.assertRaisesRegex(ValueError, 'LOGIN'):
            await a.session()
        said = json.dumps((await self.ok('server'))['actions']) + json.dumps(await self.ok('log'))
        self.assertIn('baniu ANA', said)
        self.assertNotIn(new, said)

    async def test_desconectar_em_luta(self):
        await self.pair()
        a, b = self.who('ANA'), self.who('BIA')
        x, y = await self.queue(a, b)
        x.begin(), y.begin(), x.play(50), y.play(50)
        await asyncio.sleep(.1)
        rp = self.rank(b)['games']
        await self.ok('kick', id=a.pid)
        await asyncio.sleep(.8)
        self.assertEqual((self.s.players, self.rank(b)['games']), ({}, rp))
        self.assertIn('no', await self.ask('kick', id=a.pid))

    async def test_codigos(self):
        await self.pair()
        a, b = self.who('ANA'), self.who('BIA')
        ma, mb = await a.session(), await b.session()
        c = await self.ok('newcode', item='ASTRONAUT', uses=1, days=7)
        self.assertEqual(await ma.ask('CODE ' + c['code']), 'OK CODE 0|Stellar Odyssey')
        self.assertEqual(await mb.ask('CODE ' + c['code']), 'NO CODEOVER')
        self.assertEqual([r['name'] for r in await self.ok('codeuses', id=c['id'])], ['ANA'])
        z = await self.ok('newcode', coins=300, uses=5, days=1, text='natal-2026')
        self.assertEqual(z['code'], 'NATAL2026')
        self.assertIn('existe', (await self.ask('newcode', coins=300, uses=5, days=1, text='NATAL2026'))['no'])
        self.assertEqual([(k['id'], k['used'], k['open']) for k in await self.ok('codes')], [(z['id'], 0, True), (c['id'], 1, False)])
        await self.ok('endcode', id=z['id'])
        self.assertEqual(await mb.ask('CODE NATAL2026'), 'NO CODE')
        self.assertFalse((await self.ok('codes'))[0]['open'])
        for bad in ({'item': 'NADA'}, {'coins': 0}, {'coins': -5}, {'coins': 5, 'uses': 0}, {'coins': 5, 'days': True}, {'coins': '5'}, {'coins': 5, 'text': 'AB'}):
            self.assertIn('no', await self.ask('newcode', **{'uses': 1, 'days': 1, **bad}), bad)
        self.assertNotIn(c['code'], json.dumps(await self.ok('server')) + json.dumps(await self.ok('log')))

    async def test_telas_pelo_servidor(self):
        await self.pair()
        d = tempfile.mkdtemp()
        os.makedirs(os.path.join(d, 'fotos'))
        self.s.panel.screens = os.path.join(d, 'nada')
        self.assertEqual(await self.ok('screen', have='x'), {})
        page = '<p>ação</p>' * 30000                                                              # (maior que um quadro comum)
        for name, data in (('app.html', page.encode()), ('fotos/a.jpg', b'velha'), ('fotos/b.jpg', b'nova'),
                           ('base.json', json.dumps({'a.jpg': hashlib.sha1(b'velha').hexdigest()}).encode())):
            with open(os.path.join(d, name), 'wb') as f:
                f.write(data)
        self.s.panel.screens = d
        got = await self.ok('screen', have='x')
        self.assertEqual((got['html'], list(got['photos'])), (page, ['b.jpg']))
        self.assertNotIn('html', await self.ok('screen', have=got['v']))
        self.assertEqual(base64.b64decode((await self.ok('photo', name='b.jpg'))['data']), b'nova')
        for bad in ('x/painel.py', 'x.jpg', 'a.db', 5):
            self.assertIn('no', await self.ask('photo', name=bad))

    async def test_recado_e_o_resto(self):
        await self.pair()
        self.assertIn('no', await self.ask('say', text='OI'))                                    # (ninguem para ler)
        m = await self.who('ANA').session()
        m.say('LJOIN Z0001')
        await m.until('LE')
        self.assertEqual(await self.ok('say', text='Volto em 5 minutos'), {'people': 1})
        self.assertRegex(await m.until('CH '), r'CH \d\d:\d\d\|SERVER\|SERVIDOR\|Volto em 5 minutos')
        for bad in ('', 'x' * 251, 'a|b', 'a\nb', 'oi \U0001F355'):
            self.assertIn('no', await self.ask('say', text=bad))
        longo = ('Atenção, lutadores! Amanhã às 20h começa o torneio de Natal: quem vencer ganha uma chave de presente. ' * 3)[:250].strip()
        self.assertEqual(await self.ok('say', text=longo), {'people': 1})
        got = []
        while len(' '.join(got).split()) < len(longo.split()):
            line = (await m.until('CH ')).split('|', 3)[3].rstrip('\r\n')
            self.assertLessEqual(len(line), 99)
            got.append(line)
        self.assertEqual(' '.join(got).split(), longo.split())                                   # (inteiro, com os acentos)
        self.assertIn('no', await self.ask('restart'))                                           # (sem quem ligue de volta)
        for q in ('nada', '__init__', 'home__', None, 5):
            self.assertIn('no', await self.ask(q))
        for q in ('account', 'coins', 'ban', 'give', 'endcode'):
            self.assertIn('no', await self.ask(q))
            self.assertIn('no', await self.ask(q, id=['x'], amount=1, on=1, item=1))
        await self.ok('flags'), await self.ok('items')

    async def test_historico_e_numeros(self):
        await self.pair()
        a, b = self.who('ANA'), self.who('BIA')
        ma = await a.session()
        mb = await b.session()
        self.assertTrue(ma and mb)
        k = self.s.bank
        for i, (kind, won) in enumerate((('Q', 0), ('Q', 1), ('C', 0), ('Q', -1))):
            k.casual('M%d' % i, 0, kind, (a.pid, b.pid), (3, 7), won, 'luta', 60, 1000)
        k.void('X', 0, (a.pid, b.pid), 'desync')                                                 # (nao conta: nao aparece)
        got = await self.ok('matches')
        self.assertEqual((got['total'], got['rows'][0]['names'], got['rows'][0]['chars']), (4, ['ANA', 'BIA'], [3, 7]))
        self.assertEqual((await self.ok('matches', kind='C'))['total'], 1)
        self.assertEqual((await self.ok('matches', id=a.pid))['total'], 4)
        self.assertEqual((await self.ok('matches', id='NINGUEM'))['total'], 0)
        self.assertEqual((await self.ok('matches', p=1))['rows'], [])
        s = await self.ok('stats', days=7)
        self.assertEqual((s['fights'], s['secs'], s['players'], s['chars'], s['kinds']), (4, 240, 2, [[3, 4, 2], [7, 4, 1]], [['Q', 3], ['C', 1]]))
        k.shop.adjust(a.pid, 700, 'x')
        self.assertEqual((await self.ok('stats', days=0))['coins'], 700)
        self.assertEqual([(e['name'], e['amount']) for e in (await self.ok('ledger', id=a.pid))['rows']][0], ('ANA', 700))
        self.assertGreaterEqual((await self.ok('ledger'))['total'], 1)
        self.assertEqual((await self.ok('ranking'))['rows'], [])
        k.run('INSERT INTO ranks(season,player,mmr,rd,vol,rp,placed,w) VALUES(?,?,1500,100,.06,900,1,5)', k.season, a.pid)
        self.assertEqual([(r['name'], r['pos'], r['w']) for r in (await self.ok('ranking'))['rows']], [('ANA', 1, 5)])
        for i, people in enumerate((2, 1)):
            self.s.panel.sample()
            if not i:
                self.s.players.pop(b.pid)
        h = await self.ok('home')
        self.assertEqual((h['peak'][0], h['hours'][-1][1], len(h['hours'])), (2, 2, 24))
        self.assertIn('no', await self.ask('backup'))                                            # (banco so na memoria)
        for bad in ({'p': -1}, {'p': 'x'}, {'kind': 'QQ'}, {'id': ['x']}):
            self.assertIn('no', await self.ask('matches', **bad), bad)

    async def test_chat_privado_nao_aparece(self):
        await self.pair()
        a, b = await self.who('ANA').session(), await self.who('BIA').session()
        a.say('LJOIN Z0001')
        await a.until('LE')
        a.say('CHAT OI GENTE')
        await a.until('CH ')
        b.say('LMAKE 1|8|SECRETO')
        await b.until('LE')
        b.say('CHAT SEGREDO NOSSO')
        await b.until('CH ')
        c = await self.ok('chat')
        self.assertEqual(c['private'], 1)
        self.assertIn('OI GENTE', json.dumps(c))
        self.assertNotIn('SEGREDO', json.dumps(c))

    async def test_copia(self):
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as d:
            path = os.path.join(d, 'online.db')
            b = salas.Bank(path, self.cfg)
            pid = b.create('ANA', '')
            p = painel.Panel.__new__(painel.Panel)
            p.b, p.path, p.copied, p.who = b, path, -99, 'MOTO'
            b.db.executescript(painel.SCHEMA)
            self.assertGreater((await p.q_backup({}))['size'], 0)
            self.assertEqual(len(p.copies()), 1)
            c = sqlite3.connect(os.path.join(d, 'copia-painel.db'))
            self.assertEqual(c.execute('SELECT name FROM players WHERE id=?', (pid,)).fetchone()[0], 'ANA')
            c.close()
            with self.assertRaises(painel.No):
                await p.q_backup({})
            b.db.close()

    async def test_codigo_pelo_admin(self):
        import contextlib, io
        import admin
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as d:
            b = salas.Bank(os.path.join(d, 'online.db'), self.cfg)
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                admin.main(['--dados', d, 'painel'])
            self.assertRegex(out.getvalue(), r'(\w{4}-){2}\w{4}')
            self.assertEqual(b.one('SELECT COUNT(*) FROM panel_codes')[0], 1)
            with contextlib.redirect_stdout(out):
                admin.main(['--dados', d, 'painel', 'sair'])
            self.assertEqual(b.one('SELECT COUNT(*) FROM panel_codes')[0], 0)
            b.db.close()

    async def test_controle(self):
        await self.pair()
        c, a = self.s.control, self.who('ANA')
        await a.session()
        for q in ({'id': 'moedas.vitoria', 'value': -1}, {'id': 'moedas.vitoria', 'value': 1.5}, {'id': 'moedas.vitoria', 'value': True}, {'id': 'moedas.vitoria', 'value': '9'}, {'id': 'porta', 'value': 1},
                  {'id': 'espectadores.ranqueada', 'value': 1}):
            self.assertIn('no', await self.ask('knob', **q), q)
        await self.ok('knob', id='moedas.vitoria', value=99)
        await self.ok('knob', id='moedas.diarios.0.3', value=77)
        await self.ok('knob', id='espectadores.ranqueada', value=False)
        self.assertEqual((self.cfg['moedas']['vitoria'], self.cfg['moedas']['diarios'][0][3], self.cfg['espectadores']['ranqueada']), (99, 77, False))
        rows = {r['id']: r for g in await self.ok('knobs') for r in g['rows']}
        self.assertEqual((rows['moedas.vitoria']['value'], rows['moedas.vitoria']['first']), (99, CFG['moedas']['vitoria']))
        for r in rows.values():                                   # (o que vem no config.json cabe nos limites do app)
            self.assertIsNotNone(controle.fits(r['id'], controle.place(CFG, r['id'])[0][controle.place(CFG, r['id'])[1]]), r['id'])
        await self.ok('factory')
        self.assertEqual((self.cfg['moedas']['vitoria'], self.cfg['moedas']['diarios'][0][3], c.get('knobs')), (CFG['moedas']['vitoria'], CFG['moedas']['diarios'][0][3], None))
        await self.ok('door', name='register', open=False)
        with self.assertRaisesRegex(ValueError, 'MANY'):
            await self.who('NOVO').session()
        await self.ok('door', name='register', open=True)
        await self.who('NOVO').session()
        self.assertIn('no', await self.ask('door', name='nada', open=False))
        for d in controle.DOORS:
            await self.ok('door', name=d, open=False)
        self.assertEqual((await self.ok('control'))['doors'], list(controle.DOORS))

    async def test_versao_nova(self):
        await self.pair()
        r, now = self.s.release, versao.parts
        self.assertTrue(now('') == now('1.6.1') < now('1.7') == now('1.7.0') < now('1.7.1') < now('1.10'))

        async def first(c, text):
            r_, w = await c.login()
            w.write((text + '\n').encode())
            got = await get(r_)
            w.close()
            return got

        async def latest():
            r_, w = await self.who('X').dial()
            w.write(b'LATEST\n')
            return await get(r_)
        a, b, new, late = self.who('ANA'), self.who('BIA'), self.who('NOVA'), self.who('TARDE')
        b.proto, new.proto = '6:1.7', '6:1.8'
        self.assertEqual(await latest(), 'LATEST 0 0')
        self.assertEqual(await first(a, 'SAVEGET'), 'END')            # (a 1.6.1, jogando com o save daqui)
        await self.who('MORA').session()
        await first(late, 'P')
        x, y = await self.queue(a, b, 'C')
        x.begin(), y.begin(), x.play(10), y.play(10)
        m = await b.session()
        menu, wm = await late.login()
        wm.write(b'P\n')
        self.assertEqual(await get(menu), 'P')
        r.learn('1.6.1')                                              # (a publicada hoje: ninguem e recusado)
        self.assertFalse(r.old(''))
        self.assertEqual(await first(self.who('OUTRA'), 'P'), 'P')
        r.learn('1.8')
        self.assertEqual(await latest(), 'LATEST 1.8 1')
        self.assertEqual(await get(menu), 'ERR VERSION 6')           # (estava nos menus: sai)
        self.assertIn(x.mid, self.s.matches)                          # (a luta em curso segue)
        await m.block('PROF', 'PROF')
        for c, no in ((late, 'ERR VERSION 6$'), (self.who('CRIA'), 'ERR VERSION 6$')):
            with self.assertRaisesRegex(ValueError, no):
                await c.login()
        x.fight(), y.fight(), x.result(0, 8), y.result(0, 8)
        await self.gone(x.mid)
        x.send(partida.BYE), y.send(partida.BYE), x.w.close(), y.w.close()
        while x.mid in self.s.matches or self.s.players.get(b.pid):
            await asyncio.sleep(.02)
        for word in ('P', 'QUEUE C', 'HOST 0000ABCD|1|3|SALA|', 'JOIN 0000ABCD|', 'WATCH 123'):
            self.assertEqual(await first(b, word), 'ERR VERSION 6 1.8', word)
        self.assertEqual(await first(b, 'SAVEGET'), 'END')            # (o save nunca fica preso)
        self.assertEqual(await first(a, 'SAVEGET'), 'END')
        self.assertEqual(await first(a, 'QUEUE C'), 'ERR VERSION 6')
        self.assertEqual(await first(new, 'P'), 'P')
        for word, no in (('LIST 4', 'END'), ('HOST 4 0000ABCD 0 ANA', 'NO'), ('JOIN 4 0000ABCD', 'NO')):
            r_, w = await self.who('X').dial()
            w.write((word + '\n').encode())
            self.assertEqual(await get(r_), no)
        await self.ok('knob', id='versao.exigir', value=False)        # (o dono libera pelo app)
        self.assertEqual(await latest(), 'LATEST 1.8 0')
        self.assertEqual((await first(late, 'P'), await first(b, 'P')), ('P', 'P'))
        self.assertIn('Versão 1.8 publicada', [e['title'] for e in self.s.alerts.since(0)['rows']])

    async def test_portas_das_filas(self):
        await self.pair()
        a = self.who('ANA')
        for d in ('ranked', 'casual', 'rooms'):
            await self.ok('door', name=d, open=False)
        for first, no in (('QUEUE R', 'NO LOCKED 600'), ('QUEUE C', 'NO FULL'), ('HOST 0000ABCD|1|3|SALA|', 'NO FULL')):
            r, w = await a.login()
            w.write((first + '\n').encode())
            self.assertEqual(await get(r), no)
            w.close()

    async def test_manutencao(self):
        await self.pair()
        a, b, v = self.who('ANA'), self.who('BIA'), self.who('VIP')
        x, y = await self.queue(a, b, 'C')
        x.begin(), y.begin(), x.play(10), y.play(10)
        (await v.session()).w.close()
        await self.ok('vip', id=v.pid, on=True)
        await self.ok('maint', on=True, wait=10, last=30)
        self.assertFalse(self.s.control.closed())
        self.clock.t += 600
        self.assertTrue(self.s.control.closed())
        self.assertFalse(self.s.control.refuses(a.pid))           # (quem esta lutando continua, e pode voltar se cair)
        with self.assertRaisesRegex(ValueError, 'BUSY'):
            await self.who('CAIO').session()
        await v.session()
        self.assertEqual(len((await self.ok('live'))['matches']), 1)
        self.clock.t += 1800
        await asyncio.sleep(1.2)
        self.assertIsNone(self.s.control.get('maint'))
        await self.who('CAIO').session()
        await self.ok('maint', on=True, wait=0, last=0, out=True)
        await asyncio.sleep(1.5)
        self.assertEqual({p.name for p in self.s.players.values()}, {'VIP'})
        await self.ok('maint', on=False)
        await a.session()

    async def test_evento_e_loja(self):
        await self.pair()
        a, b, k = self.who('ANA'), self.who('BIA'), self.s.bank
        ma = await a.session()
        await b.session()
        await self.ok('setevent', times=2, hours=1)
        self.assertEqual(k.shop.fight('M', 0, 'Q', [a.pid, b.pid], 0, 5000, -1), [270, 50])      # (60 em dobro e a primeira vitoria)
        self.clock.t += 3600
        self.assertEqual(k.shop.fight('N', 0, 'Q', [a.pid, b.pid], 0, 5000, -1), [60, 25])
        self.assertIn('no', await self.ask('setevent', times=9, hours=1))
        shop = lambda: ma.many('SHOP')
        full = next(i['preco'] for i in CFG['loja']['itens'] if i['id'] == 'KAIOKEN')
        await self.ok('setpromo', off=50, cat='AURAS', hours=2)
        row = {i['id']: i for i in await self.ok('items')}
        self.assertEqual((row['KAIOKEN']['price'], row['KAIOKEN']['full'], row['ASTRONAUT']['price']), (full // 2, full, row['ASTRONAUT']['full']))
        k.shop.adjust(a.pid, 5000, 'x')
        self.assertEqual(await ma.ask('BUY KAIOKEN|%d' % full), 'NO PRICE')
        self.assertEqual(await ma.ask('BUY KAIOKEN|%d' % (full // 2)), 'OK BUY KAIOKEN')
        self.clock.t += 7200
        self.assertEqual({i['id']: i for i in await self.ok('items')}['KAIOKEN']['price'], full)
        await self.ok('setitem', item='LEGENDARY', price=10)
        await self.ok('setitem', item='SAIYAN', hide=True)
        await self.ok('setitem', item='KAIOKEN', hide=True)
        ids = {i['id']: i for i in k.shop.items() if not i['so_codigo']}
        self.assertEqual((ids['LEGENDARY']['preco'], 'SAIYAN' in ids), (10, False))
        self.assertEqual(await ma.ask('BUY SAIYAN|4000'), 'NO GONE')
        k.shop.wear(a.pid, 'AURAS', 'KAIOKEN')                    # (escondido da loja: quem ja tem continua usando)
        await self.ok('setitem', item='LEGENDARY', price=None)
        await self.ok('setitem', item='SAIYAN', hide=False)
        await self.ok('setitem', item='KAIOKEN', hide=False)
        self.assertIsNone(self.s.control.get('items'))
        await self.ok('door', name='shop', open=False)
        self.assertEqual(await ma.ask('BUY LEGENDARY|2500'), 'NO GONE')
        for bad in ({'off': 95, 'hours': 1}, {'off': 50, 'hours': 0}, {'off': 50, 'hours': 1, 'cat': 'X'}):
            self.assertIn('no', await self.ask('setpromo', **bad))
        self.assertIn('no', await self.ask('setitem', item='KAIOKEN', price=-1))

    async def test_cuidar_da_conta(self):
        await self.pair()
        a, b = self.who('ANA'), self.who('BIA')
        m = await a.session()
        m.say('LJOIN Z0001')
        await m.until('LE')
        await self.ok('mute', id=a.pid, hours=2)
        m.say('CHAT OI')
        self.assertEqual(await m.until('NO '), 'NO SILENCED')
        self.clock.t += 7200
        m.say('CHAT OI')
        self.assertIn('|ANA|OI', await m.until('CH '))
        await b.session()
        self.assertIn('no', await self.ask('rename', id=a.pid, name='BIA'))
        self.assertIn('no', await self.ask('rename', id=a.pid, name='A|B'))
        await self.ok('rename', id=a.pid, name='ana maria')
        self.assertEqual((self.s.players[a.pid].name, self.s.bank.player(a.pid)['name']), ('ANA MARIA', 'ANA MARIA'))
        await self.ok('remark', id=a.pid, text='amiga do João')
        self.assertIn('no', await self.ask('setrp', id=a.pid, rp=100))
        self.s.bank.rating(a.pid)
        self.s.bank.run('UPDATE ranks SET placed=1')
        await self.ok('setrp', id=a.pid, rp=2500)
        await self.ok('ban', id=a.pid, on=True, days=1)
        d = await self.ok('account', id=a.pid)
        self.assertEqual((d['mark']['note'], d['rank']['rp'], d['mark']['ban'] > 0), ('amiga do João', 2500, True))
        self.clock.t += 86400
        self.s.control.cpu_at -= 60
        self.s.control.beat()
        self.assertEqual(self.s.bank.player(a.pid)['banned'], 0)
        await a.session()
        await self.ok('logout', id=a.pid)
        with self.assertRaisesRegex(ValueError, 'LOGIN'):
            await a.session()
        await asyncio.sleep(.3)
        for who, n in (('all', 2), ('online', 1)):
            self.assertEqual(await self.ok('giftall', who=who, coins=50, ref='presente-' + who), {'people': n})
            self.assertEqual(await self.ok('giftall', who=who, coins=50, ref='presente-' + who), {'people': 0})
        self.assertEqual(self.s.bank.shop.wallet(b.pid)['coins'], 100)

    async def test_automaticos(self):
        await self.pair()
        x, y = self.who("ANA"), self.who("BIA")
        await x.session()
        await y.session()
        pa, pb = x.pid, y.pid
        p = self.s.panel
        await self.ok('schedule', kind='letter', at=self.s.bank.now(), id=pa, text='Oi \U0001F525', gifts=[{'coins': 5}])
        await self.ok('setdaily', on=True, gifts=[{'coins': 7}])
        await self.ok('addmission', name='Vença uma', wins=1, days=7, gifts=[{'coins': 9}], tell=True)
        await self.ok('savemodel', name='Natal', text='Feliz Natal', gifts=[])
        self.assertEqual([m['name'] for m in await self.ok('models')], ['Natal'])
        await self.ok('newtourney', name='Copa', people=[pa, pb], gifts=[{'coins': 100}])
        self.s.bank.run("INSERT INTO matches(id,fight,kind,season,p0,p1,c0,c1,winner,reason,at,secs,steps) VALUES('z',1,'C',1,?,?,0,1,0,'',?,60,1)", pa, pb, self.s.bank.now())
        p.tick()
        p.tick()
        got = [r[0] for r in self.s.bank.all('SELECT coins FROM mails WHERE player=? AND coins>0 ORDER BY coins', pa)]
        self.assertEqual(got, [5, 7, 9, 100])
        self.assertEqual((await self.ok('tourney'))['champion'], pa)
        self.assertEqual(await self.ok('scheduled'), [])
        self.assertEqual((await self.ok('missions'))[0]['got'], 1)
        self.assertEqual(len((await self.ok('chart', days=7))['hours']), 24)
        self.assertIn('no', await self.ask('newtourney', name='X', people=[pa]))
        await self.ok('setmonth', on=True, gifts=[{'coins': 11}])
        self.s.bank.run('UPDATE players SET created=? WHERE id=?', self.s.bank.now() - 30 * 86400, pa)
        for n in range(8):
            self.s.bank.run("INSERT INTO matches(id,fight,kind,season,p0,p1,c0,c1,winner,reason,at,secs,steps) VALUES('w',?,'C',1,?,?,0,1,0,'',?,60,1)", n, pa, pb, self.s.bank.now())
        p.tick()
        p.tick()
        self.assertEqual(self.s.bank.one('SELECT COUNT(*) FROM mails WHERE player=? AND coins=11', pa)[0], 1)
        self.assertEqual(sum('lutas em um dia' in e['title'] for e in self.s.alerts.since(0)['rows']), 1)

    async def test_automaticos_2(self):
        await self.pair()
        x, y = self.who('ANA'), self.who('BIA')
        await x.session()
        m = await y.session()
        pa, pb, p, b = x.pid, y.pid, self.s.panel, self.s.bank
        g = [{'coins': 3}]
        await self.ok('setback', on=True, gifts=[{'coins': 21}])
        await self.ok('setnewgift', on=True, gifts=[{'coins': 22}])
        await self.ok('setstreak', zeni=100)
        await self.ok('setpodium', on=True, prizes=[31, 32, 33])
        await self.ok('newgoal', fights=1, days=7, gifts=[{'coins': 41}])
        await self.ok('newbounty', id=pb, days=7, gifts=[{'coins': 42}])
        await self.ok('newpoll', question='Qual mapa?', options=['NEVE', 'ILHA'], days=3)
        await self.ok('setswitch', name='dayshop', value=30)
        await self.ok('setswitch', name='weekend', value=True)
        await self.ok('setswitch', name='summary', value=False)
        b.run('INSERT OR REPLACE INTO panel_visit VALUES(?,?,1)', pa, b.shop.today() - 9)
        b.run('DELETE FROM panel_visit WHERE player=?', pb)
        b.run('UPDATE players SET created=? WHERE id=?', b.now() + 1, pa)
        week = b.shop.week()
        c = self.s.control.get('podium')
        self.s.control.put('podium', {**c, 'week': week - 1})
        start = b.shop.day_start(week * 7 - 10)
        b.run("INSERT INTO matches(id,fight,kind,season,p0,p1,c0,c1,winner,reason,at,secs,steps) VALUES('old',1,'C',1,?,?,0,1,0,'',?,60,1)", pa, pb, start + 10)
        b.run("INSERT INTO matches(id,fight,kind,season,p0,p1,c0,c1,winner,reason,at,secs,steps) VALUES('now',1,'C',1,?,?,0,1,0,'',?,60,1)", pa, pb, b.now())
        p.tick()
        p.tick()
        coins = [r[0] for r in b.all('SELECT coins FROM mails WHERE player=? AND coins>0 ORDER BY coins', pa)]
        self.assertEqual(coins, [21, 22, 31, 41, 42, 100])
        item = self.s.control.get('dayitem')['item']
        i = next(i for i in b.shop.items() if i['id'] == item)
        self.assertLess(self.s.control.price(i), i['preco'])
        m.say('LJOIN Z0001')
        await m.until('LE')
        m.say('CHAT ADM 2')
        await asyncio.sleep(.2)
        self.assertEqual((await self.ok('poll'))['votes'], [0, 1])
        await self.ok('setreplies', texts=['OI'])
        self.assertEqual(await self.ok('replies'), ['OI'])
        for q in ('back', 'newgift', 'streak', 'podium', 'goal', 'bounty', 'switches', 'announce'):
            await self.ok(q)

    async def test_correio(self):
        await self.pair()
        a, b = self.who('ANA'), self.who('BIA')
        m = await a.session()
        o = await b.session()
        o.say('LJOIN Z0001')
        await o.until('LE')
        await self.ok('letter', id=a.pid, text='Seja bem-vinda ao servidor!', coins=500, ref='ref-000001')
        self.assertEqual(await self.ok('letter', id=a.pid, text='Seja bem-vinda ao servidor!', coins=500, ref='ref-000001'), {'people': 0})
        self.assertEqual((self.s.bank.shop.wallet(a.pid)['coins'], (await self.ok('letters', id=a.pid))['rows'][0]['read']), (0, 0))   # (espera na caixa)
        m.say('LJOIN Z0001')
        while 'CARTA' not in (l := await m.until('CH ')):
            pass
        self.assertIn('CARTA PARA VOCE: Seja bem-vinda ao servidor!', l)
        self.assertIn('500 ZENI', await m.until('CH '))
        self.assertIn('RESGATE', await m.until('CH '))
        got = self.s.mail.box(a.pid).split('\n')
        mid = int(got[1].split('|')[1])
        self.assertEqual((got[1].split('|')[2:8], got[2]), (['1', '500 ZENI', 'Z', '500', '', '0'], 'T|Seja bem-vinda ao servidor!'))
        self.assertFalse(self.s.mail.claim(b.pid, mid))                                  # (so quem recebeu)
        self.assertEqual((self.s.mail.claim(a.pid, mid), self.s.mail.claim(a.pid, mid), self.s.bank.shop.wallet(a.pid)['coins']), (True, False, 500))
        shop, was = self.s.bank.shop, self.s.bank.shop.key
        self.s.bank.cfg['loja']['itens'].append({'id': 'ROUPA', 'cat': 'SKINS', 'nome': 'Roupa', 'preco': 1, 'icone': 'S7', 'raridade': 2})
        shop.key = lambda k: {'id': k, 'nome': k} if k == 'KX' else was(k)
        for item in ('KX*20', 'ROUPA:12'):
            self.s.mail.send(b.pid, 'oi', item, '', 0, item)
        self.s.mail.send(b.pid, 'so texto')
        self.assertEqual([l.split('|')[4:8] for l in self.s.mail.box(b.pid).split('\n') if l[:1] == 'M'], [['S7', '1', '12', '2'], ['KX', '20', '', '0'], ['', '1', '', '0']])
        self.assertEqual((self.s.mail.claim_all(b.pid), self.s.mail.claim_all(b.pid)), (2, 0))
        shop.key = was
        self.s.bank.run('DELETE FROM mails WHERE player=?', b.pid)
        self.assertGreater((await self.ok('letters', id=a.pid))['rows'][0]['read'], 0)
        m.say('CHAT adm queria uma skin azul')
        self.assertIn('CHEGOU', await m.until('CH '))
        self.assertNotIn('skin azul', json.dumps(await self.ok('chat')))                         # (ninguem no lobby le)
        self.assertEqual((await self.ok('home'))['state']['mail'], 1)
        box = await self.ok('inbox')
        self.assertEqual([(r['name'], r['text'], r['new']) for r in box['rows']], [('ANA', 'queria uma skin azul', 1)])
        last = (await self.ok('letters', id=a.pid))['rows'][-1]['id']
        self.assertEqual((await self.ok('inbox'))['unread'], 1)
        await self.ok('readmail', id=a.pid, last=last)
        self.assertEqual((await self.ok('inbox'))['unread'], 0)
        self.assertEqual(await self.ok('letter', who='all', text='x' * 200, ref='ref-000002'), {'people': 2})
        self.assertEqual([(r['people'], r['read']) for r in await self.ok('sentall')], [(2, 2)])
        self.assertEqual((await self.ok('inbox'))['total'], 1)
        for bad in ({'text': 'a|b'}, {'text': 'x' * 251}, {'text': 'oi \U0001F355'}, {'text': 'oi', 'ref': 'x'}, {'text': 'oi', 'coins': -5}, {'text': 'oi', 'item': 'NADA'}):
            self.assertIn('no', await self.ask('letter', **{'id': a.pid, 'ref': 'ref-000003', **bad}), bad)
        for i in range(12):
            self.s.mail.receive(self.s.players[a.pid], 'oi')
        self.assertEqual((await self.ok('inbox'))['unread'], 9)
        await self.ok('mailopen', on=False)
        m.say('CHAT ADM oi')
        while 'ANA|ADM oi' not in await m.until('CH '):
            pass
        await self.ok('dropmail', id=a.pid)
        self.assertEqual((await self.ok('inbox'))['total'], 0)

    async def test_lobbies_temporada_e_recados(self):
        await self.pair()
        m = await self.who('ANA').session()
        await self.ok('welcome', text='Bem-vindos ao Torneio')
        await self.ok('addlobby', name='torneio do sul')
        self.assertIn('no', await self.ask('addlobby', name='TORNEIO DO SUL'))
        code = next(l['code'] for l in (await self.ok('control'))['lobbies'] if l['name'] == 'TORNEIO DO SUL')
        m.say('LJOIN ' + code)
        self.assertIn('Bem-vindos ao Torneio', await m.until('CH '))
        await self.ok('notices', texts=['Entre no nosso grupo'], every=5)
        self.s.control.noticed -= 300
        while 'grupo' not in await m.until('CH '):
            pass
        await self.ok('clearchat', code=code)
        await self.ok('droplobby', code=code)
        self.assertEqual(await m.until('LX'), 'LX KICKED')
        await asyncio.sleep(.6)
        self.assertNotIn(code, self.s.lobbies)
        n = self.s.bank.season
        await self.ok('season', days=10)
        self.assertEqual((await self.ok('home'))['season'], [n, 864000])
        await self.ok('season', days=0)
        await asyncio.sleep(1.5)
        self.assertEqual(self.s.bank.season, n + 1)

    async def test_so_salas_dos_jogadores(self):
        self.assertEqual(FIXOS, [])
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as d:
            cfg = copy.deepcopy(CFG)
            cfg['lobby']['fixos'] = []
            s = salas.Server(cfg, os.path.join(d, 'online.db'))
            self.assertEqual(s.lobbies, {})
            s.bank.db.close()

    async def test_ajustes_voltam_ao_ligar(self):
        with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as d:
            path = os.path.join(d, 'online.db')
            s = salas.Server(copy.deepcopy(CFG), path)
            s.control.turn('moedas.vitoria', 123)
            s.control.put('welcome', 'OI')
            s.control.put('fixed', ['UM', 'DOIS', 'TRES'])
            s.bank.run("INSERT OR REPLACE INTO panel_set VALUES('estragado','{')")
            s.bank.db.close()
            s = salas.Server(copy.deepcopy(CFG), path)
            self.assertEqual((s.cfg['moedas']['vitoria'], s.control.get('welcome'), [l.name for l in s.lobbies.values()]), (123, 'OI', ['UM', 'DOIS', 'TRES']))
            self.assertEqual(s.control.turn('moedas.vitoria', None), CFG['moedas']['vitoria'])
            s.bank.db.close()

    async def fighting(self, kind='C'):
        a, b = self.who('ANA'), self.who('BIA')
        x, y = await self.queue(a, b, kind)
        for s in (x, y):
            s.begin(), s.play(10), s.fight(), s.play(3)
        await asyncio.sleep(.1)
        return a, b, x, y

    @staticmethod
    def press(s, *buttons, hold=2, rest=9):
        for b in buttons:
            for n, v in ((hold, b), (rest, 0)):
                for _ in range(n):
                    s.w.write(partida.frame(partida.PAD, struct.pack('<II4B', s.step, v, 128, 128, 128, 128)))
                    s.step += 1

    async def test_comandos_lidos(self):
        await self.pair()
        a, b, x, y = await self.fighting()
        self.press(x, 1, 0x10, 1, 0x80, 1)
        y.play(200)
        await asyncio.sleep(.2)
        x.result(0, 40, step=x.step - 1), y.result(0, 40, step=x.step - 1)
        await self.gone(x.mid)
        await asyncio.sleep(.1)
        got = await self.ok('inputs', match=x.mid, fight=0)
        one = {r['name']: r for r in got['rows']}[a.name if x.side == 0 else a.name]
        self.assertEqual((one['counts'][0], one['counts'][4], one['counts'][7], one['bad']), (3, 1, 1, {'l2': 3}))
        self.assertEqual([r['name'] for r in (await self.ok('commands'))['rows']], [one['name']])
        await asyncio.sleep(1.2)
        self.assertEqual((self.s.bank.player(a.pid)['banned'], self.s.bank.player(b.pid)['banned']), (1, 0))      # (o L2 bane na primeira vez)
        self.assertIn('BANIDO POR 30 MINUTOS: USOU O L2', (await self.ok('letters', id=a.pid))['rows'][-1]['text'])
        self.s.bank.run('UPDATE players SET banned=0')
        for i, minutes in ((1, 30), (2, 60), (3, 120)):
            self.s.bank.run('INSERT INTO inputs SELECT ?,0,player,other,at,steps,presses,counts,bad FROM inputs WHERE player=? AND match=?', 'X%d' % i, a.pid, x.mid)
            self.s.watch.punish(a.pid, 'botao')
            self.assertEqual((self.s.bank.player(a.pid)['banned'], self.s.control.mark(a.pid)['ban_until'] - self.clock.t), (1, minutes * 60))
            self.s.bank.run('UPDATE players SET banned=0')
        self.assertEqual((await self.ok('account', id=a.pid))['mark']['strikes'], 4)
        await self.ok('ban', id=a.pid, on=False)
        self.assertEqual((await self.ok('account', id=a.pid))['mark']['strikes'], 0)
        self.assertEqual((await self.ok('account', id=b.pid))['mark']['strikes'], 0)

    async def test_l2_fora_da_luta_nao_bane(self):
        await self.pair()
        a, b = self.who('ANA'), self.who('BIA')
        x, y = await self.queue(a, b, 'C')
        for s in (x, y):
            s.begin()
        self.press(x, 1, 1), self.press(x, 1, hold=6), y.play(39)                                # (antes da luta, e segurado na hora em que ela comeca)
        x.fight(), y.fight()
        x.play(60), y.play(60)
        end = x.step - 1
        x.result(0, 50, step=end), y.result(0, 50, step=end)
        self.press(x, 1, 1, 1), self.press(y, 1), y.play(22)
        await asyncio.sleep(1.4)
        self.assertEqual([self.s.bank.player(p.pid)['banned'] for p in (a, b)], [0, 0])
        self.assertEqual((await self.ok('commands'))['total'], 0)

    async def test_lista_de_banimento(self):
        await self.pair()
        self.assertEqual({r['k']: r['mode'] for r in (await self.ok('commands'))['list']}, {k: v[2] for k, v in comandos.LIST.items()})
        for bad in ({'k': 'x', 'mode': 'ban'}, {'k': 'l2', 'mode': 'x'}):
            self.assertIn('no', await self.ask('setban', **bad), bad)
        w, pid = self.s.watch, self.s.bank.create('ZED', '')
        self.assertEqual([comandos.lasts(n) for n in (30, 60, 1920, 43200)], ['30 minutos', '1 hora', '1 dia e 8 horas', '30 dias'])
        self.assertIn('USAR O L2', w.rule())
        def once(kind):
            self.s.bank.run('UPDATE players SET banned=0')
            self.s.bank.run('DELETE FROM inputs')
            self.s.bank.run("INSERT INTO inputs VALUES('M',0,?,'x',?,9,9,'[]',?)", pid, self.s.bank.now(), json.dumps({kind: 1}))
            w.punish(pid, kind)
            return self.s.bank.player(pid)['banned'], self.s.control.mark(pid)['ban_until']
        self.assertEqual((once('turbo')[0], once('macro')[0]), (0, 0))
        self.assertEqual((once('l2')[0], once('alterado')[0], once('regras')[0]), (1, 1, 1))
        await self.ok('setban', k='l2', mode='sempre')
        self.assertEqual(once('l2'), (1, 0))                                                      # (sem prazo)
        await self.ok('setban', k='l2', mode='aviso')
        self.assertEqual(once('l2')[0], 0)
        await self.ok('setban', k='l2', mode='nao')
        self.assertEqual((once('l2')[0], w.worst({'l2': 1}), w.worst({'turbo': 1, 'alterado': 1})), (0, None, 'alterado'))
        self.assertNotIn('USAR O L2', w.rule())

    async def test_botao_proibido_acaba_com_a_luta(self):
        await self.pair()
        rule = {'banned': ['L2'], 'times': 2, 'punish': False, 'warnings': 1, 'minutes': 30}
        for bad in ({'banned': ['SELECT']}, {'banned': 'L2'}, {'action': 'x'}, {'times': 0}, {'minutes': 0}):
            self.assertIn('no', await self.ask('setcommands', **{**rule, 'action': 'perde', **bad}), bad)
        await self.ok('setcommands', action='perde', **rule)
        a, b, x, y = await self.fighting('R')
        self.press(x, 1, 1)
        y.play(40)
        self.assertIn('comando', await y.until('END'))
        m = self.s.bank.one('SELECT * FROM matches')
        self.assertEqual((m['winner'], m['reason'], self.rank(a)['l'], self.rank(b)['w']), (1 - x.side, 'comando', 1, 1))
        self.assertEqual(self.s.bank.locked(a.pid), 0)
        self.assertEqual(self.s.bank.one('SELECT COUNT(*) FROM matches')[0], 1)
        await asyncio.sleep(.8)
        await self.ok('setcommands', action='anula', **rule)
        x, y = await self.queue(a, b, 'Q'[:0] + 'C')
        for s in (x, y):
            s.begin(), s.play(10), s.fight(), s.play(3)
        await asyncio.sleep(.1)
        self.press(y, 1, 1)
        x.play(40)
        self.assertIn('comando', await x.until('END'))
        self.assertEqual(self.s.bank.one('SELECT COUNT(*) FROM matches')[0], 1)
        self.assertEqual((await self.ok('commands'))['total'], 2)

    async def test_jogo_alterado(self):
        await self.pair()
        a, b, x, y = await self.fighting('R')
        self.press(x, 1)
        y.play(11)
        await asyncio.sleep(.1)
        x.hash(1), y.hash(2)
        await self.gone(x.mid)
        await asyncio.sleep(.1)
        self.assertEqual([(r['name'], r['bad']) for r in (await self.ok('commands'))['rows']], [('ANA', {'l2': 1, 'suspeito': 1})])

    async def test_jogo_fora_das_regras(self):
        cheat, *rivals = [SimpleNamespace(pid=self.s.bank.create(n, ''), version='1.9.5') for n in ('ZED', 'ANA', 'BIA', 'CID', 'DAN')]
        for i, r in enumerate(rivals):                                                           # (nos jogos de antes nao conta)
            self.s.watch.parted(SimpleNamespace(mid='V%d' % i, players=[SimpleNamespace(pid=cheat.pid, version='1.9.3'), r]), 0)
        self.assertEqual(self.s.bank.one('SELECT COUNT(*) FROM flags')[0], 0)
        for i, r in enumerate(rivals):
            self.s.watch.parted(SimpleNamespace(mid='R%d' % i, players=[cheat, r]), 0)
            await asyncio.sleep(1.2)
            flagged = self.s.bank.one("SELECT COUNT(*) FROM inputs WHERE player=? AND bad LIKE '%regras%'", cheat.pid)[0]
            self.assertEqual((flagged, self.s.bank.player(cheat.pid)['banned']), (max(0, i - 1), int(i >= 2)))
        self.assertEqual(self.s.bank.one("SELECT COUNT(*) FROM inputs WHERE player=?", rivals[0].pid)[0], 0)

    def test_leitura(self):
        def read(steps):
            r, at = comandos.Reader(), 0
            for b, gap in steps:
                r.pad(at, struct.pack('<I4B', b, 128, 128, 128, 128), 1), r.pad(at + 1, partida.NONE_PAD, 1)
                at += gap
            return r.bad(1, 3)
        import random
        g = random.Random(5)
        self.assertEqual(read([(0x80, 3)] * 60), {'turbo': 1})
        self.assertEqual(read([(0x80, 5)] * 900), {})                                            # (12 vezes por segundo, a mao)
        self.assertEqual(read([(0x80, 2)] * 25 + [(0x10, 9)] + [(0x80, 2)] * 25), {})
        combo = [(0x80, 7), (0x10, 12), (0x40, 5), (0x20, 9), (0x80, 31), (0x10, 8), (0x80, 6), (0x1000, 4), (0x40, 11), (0x10, 7), (0x20, 13), (0x80, 22)]
        self.assertIn('macro', read(combo * 12))
        hand = [(b, max(2, t + g.randint(-2, 2))) for b, t in combo * 60]
        self.assertEqual(read(hand), {})
        for _ in range(30):
            self.assertEqual(read([(1 << g.choice((4, 5, 6, 7, 12, 13, 14, 15)), g.randint(3, 20)) for _ in range(3000)]), {})
        self.assertEqual(read([(0x100, 9)]), {'alterado': 1})
        self.assertEqual(read([(1, 9)] * 3 + [(0x10000, 9)]), {'l2': 3, 'alterado': 1})

    async def test_denuncias(self):
        await self.pair()
        a, b = self.who('ANA'), self.who('BIA')
        x, y = await self.queue(a, b, 'C')
        for s in (x, y):
            s.begin(), s.play(10), s.fight()
        x.result(0, 9, step=9), y.result(0, 9, step=9)
        await self.gone(x.mid)
        m, o = await a.session(), await b.session()
        for s in (m, o):
            s.say('LJOIN Z0001')
            await s.until('LE')
        o.say('CHAT SEU RUIM')
        while 'SEU RUIM' not in await m.until('CH '):
            pass
        for bad in ('9 ' + b.pid, '-1 ' + b.pid, '0 ' + a.pid, '0 NADA', 'x', ''):
            m.say('REPORT ' + bad)
            self.assertEqual((await m.until('NO')).strip(), 'NO BAD', bad)
        m.say('REPORT 2 ' + b.pid)
        await m.until('OK REPORT')
        m.say('REPORT 0 ' + b.pid)
        self.assertEqual((await m.until('NO')).strip(), 'NO REPORTED')
        o.say('CHAT DENUNCIAR ANA FICA FUGINDO')
        while 'DENUNCIA CHEGOU' not in await o.until('CH '):
            pass
        self.assertNotIn('FUGINDO', str(self.s.lobbies['Z0001'].chat))
        got = await self.ok('reports')
        self.assertEqual((got['waiting'], [(r['name'], r['against'], r['reason'], r['text'], r['match'], [c[1] for c in r['chat']]) for r in got['rows']]),
                         (2, [('BIA', 'ANA', 'Outro motivo', 'FICA FUGINDO', x.mid, []), ('ANA', 'BIA', 'Ofensas no chat', '', x.mid, ['SEU RUIM'])]))
        self.assertEqual((await self.ok('home'))['state']['reports'], 2)
        await self.ok('closereport', id=got['rows'][1]['id'], thank=True)
        while 'OBRIGADO PELA DENUNCIA' not in await m.until('CH '):
            pass
        self.assertIn('no', await self.ask('closereport', id=got['rows'][1]['id']))
        self.assertEqual((await self.ok('account', id=b.pid))['mark']['reports'], 1)
        for i in range(6):
            pid = self.s.bank.create('Z%d' % i, '')
            self.assertEqual(self.s.reports.make(self.s.players[a.pid], pid, 0), 'REPORTS' if i > 3 else '')

    async def test_avisos(self):
        await self.pair()
        start = (await self.ok('events', since=-1))
        self.assertEqual(start['rows'], [])
        a = self.who('ANA')
        m = await a.session()
        m.say('LJOIN Z0001')
        await m.until('LE')
        m.say('CHAT ADM TUDO BEM?')
        while 'CHEGOU' not in await m.until('CH '):
            pass
        got = await self.ok('events', since=start['last'])
        self.assertEqual([(e['kind'], e['title'], e['go']) for e in got['rows']], [('account', 'Conta nova', 'account/' + a.pid), ('mail', 'Mensagem de ANA', 'letters/' + a.pid)])
        self.assertEqual((await self.ok('events', since=got['last']))['rows'], [])
        self.assertEqual((await self.ok('events', since=got['last'] + 50)), {'last': got['last'], 'rows': []})
        al = self.s.alerts
        for v, n in ((50, 0), (19, 1), (10, 1), (25, 1), (31, 1), (12, 2)):
            al.health({'battery': v, 'temp': 30, 'disk': [0, 9999]})
            self.assertEqual(len(al.since(got['last'])['rows']), n, v)

    async def test_copia_para_o_app(self):
        await self.pair()
        self.assertIn('no', await self.ask('pack'))                                              # (um banco so na memoria)
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, 'online.db')
            c = sqlite3.connect(path)
            self.s.bank.create('ANA', ''), self.s.bank.create('BIA', '')
            self.s.bank.db.backup(c), c.close()
            self.s.panel.path = path
            got = await self.ok('pack')
            data = b''
            while len(data) < got['size']:
                data += base64.b64decode(await self.ok('packpart', sha=got['sha'], at=len(data)))
            self.assertEqual((hashlib.sha256(data).hexdigest(), got['people']), (got['sha'], 2))
            self.assertIn('no', await self.ask('packpart', sha='x', at=0))
            self.assertIn('no', await self.ask('packpart', sha=got['sha'], at=-1))
            self.assertEqual((await self.ok('pack'))['sha'], got['sha'])
            save, new = os.path.join(d, 'levada.db.gz'), os.path.join(d, 'outro', 'online.db')
            with open(save, 'wb') as f:
                f.write(data)
            with contextlib.redirect_stdout(io.StringIO()) as said:
                admin.restore(save, new, 1), admin.restore(save, new, 1)
            self.assertIn('2 contas', said.getvalue())
            c = sqlite3.connect(new)
            self.assertEqual([r[0] for r in c.execute('SELECT name FROM players ORDER BY name')], ['ANA', 'BIA'])
            c.close()
            self.assertEqual(sum(f.startswith('antes-de-restaurar') for f in os.listdir(os.path.dirname(new))), 1)
            with open(save, 'wb') as f:
                f.write(data[:len(data) // 2])
            with self.assertRaises(SystemExit):
                admin.restore(save, new, 1)
            with self.assertRaises(SystemExit):
                admin.restore(os.path.join(d, 'nada.gz'), new, 1)
            c = sqlite3.connect(new)
            self.assertEqual(c.execute('SELECT COUNT(*) FROM players').fetchone()[0], 2)
            c.close()
            self.s.panel.path = ':memory:'


    async def test_log_da_partida(self):
        a, b = self.who('GOKU'), self.who('VEGETA')
        x, y = await self.queue(a, b)
        mid = x.mid
        x.begin(), y.begin()
        x.send(partida.BYE)
        await asyncio.sleep(.1)
        menu = await a.session()
        body = b'online: the match begins\n'
        menu.w.write(('LOG %s %d\n' % (mid, len(body))).encode() + body)
        self.assertEqual(await get(menu.r), 'OK LOG')
        row = self.s.bank.match_log(mid, a.pid)
        self.assertEqual(bytes(row['data']), body)
        other = await b.session()
        other.w.write(b'LOG DEADBEEF 4\nnope')
        self.assertEqual(await get(other.r), 'NO LOG')
        self.clock.t += 7 * 86400 + 1
        self.s.bank.drop_old_logs()
        self.assertIsNone(self.s.bank.match_log(mid, a.pid))


if __name__ == '__main__':
    unittest.main()
