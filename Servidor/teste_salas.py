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
import painel
import partida
import ranque
import salas
import versao
from cliente import Client, get

logging.disable(logging.CRITICAL)
CFG = ranque.load()


class Clock:
    def __init__(self):
        self.t = 1_800_000_000

    def __call__(self):
        return self.t


class Base(unittest.IsolatedAsyncioTestCase):
    async def asyncSetUp(self):
        c = self.cfg = copy.deepcopy(CFG)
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
        self.assertEqual((x.mid, x.flags), (y.mid, 60))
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
        self.assertEqual(x.board[6:8], (1, 15))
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
                                   ('GOHAN', 'curta', 'WEAK'), ('GOHAN', 'aaaaaaaaaa', 'WEAK'), ('GOHAN SSJ', 'gohan ssj', 'WEAK'), ('GOHAN', 'x' * 200, 'WEAK')):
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
            self.assertTrue(len(i['id']) <= 11 and len(i['nome']) <= 31 and i['preco'] > 0 and 0 < int(i['icone'][1:]) < 16)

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

    async def test_recado_e_o_resto(self):
        await self.pair()
        self.assertIn('no', await self.ask('say', text='OI'))                                    # (ninguem para ler)
        m = await self.who('ANA').session()
        m.say('LJOIN Z0001')
        await m.until('LE')
        self.assertEqual(await self.ok('say', text='Volto em 5 minutos'), {'people': 1})
        self.assertRegex(await m.until('CH '), r'CH \d\d:\d\d\|SERVER\|SERVIDOR\|Volto em 5 minutos')
        for bad in ('', 'x' * 81, 'a|b', 'a\nb', 'coração'):
            self.assertIn('no', await self.ask('say', text=bad))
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

    async def test_correio(self):
        await self.pair()
        a, b = self.who('ANA'), self.who('BIA')
        m = await a.session()
        o = await b.session()
        o.say('LJOIN Z0001')
        await o.until('LE')
        await self.ok('letter', id=a.pid, text='Seja bem-vinda ao servidor!', coins=500, ref='ref-000001')
        self.assertEqual(await self.ok('letter', id=a.pid, text='Seja bem-vinda ao servidor!', coins=500, ref='ref-000001'), {'people': 0})
        self.assertEqual((self.s.bank.shop.wallet(a.pid)['coins'], (await self.ok('letters', id=a.pid))['rows'][0]['read']), (500, 0))
        m.say('LJOIN Z0001')
        while 'CARTA' not in (l := await m.until('CH ')):
            pass
        self.assertIn('CARTA PARA VOCE: Seja bem-vinda ao servidor!', l)
        self.assertIn('500 ZENI', await m.until('CH '))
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
        for bad in ({'text': 'a|b'}, {'text': 'x' * 241}, {'text': 'coração'}, {'text': 'oi', 'ref': 'x'}, {'text': 'oi', 'coins': -5}, {'text': 'oi', 'item': 'NADA'}):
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
            s.begin(), s.play(10), s.fight()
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
        self.assertEqual((one['counts'][0], one['counts'][4], one['counts'][7], one['bad']), (3, 1, 1, {'botao': 3}))
        self.assertEqual([r['name'] for r in (await self.ok('commands'))['rows']], [one['name']])
        await asyncio.sleep(1.2)
        self.assertEqual(self.s.bank.player(a.pid)['banned'], 0)                                 # (a primeira vez e um aviso)
        self.assertIn('BANIDA POR UM TEMPO', (await self.ok('letters', id=a.pid))['rows'][-1]['text'])
        for i, days in ((1, 1), (2, 2), (3, 4)):
            self.s.bank.run('INSERT INTO inputs SELECT ?,0,player,other,at,steps,presses,counts,bad FROM inputs WHERE player=? AND match=?', 'X%d' % i, a.pid, x.mid)
            self.s.watch.punish(a.pid, 'botao')
            self.assertEqual((self.s.bank.player(a.pid)['banned'], self.s.control.mark(a.pid)['ban_until'] - self.clock.t), (1, days * 86400))
            self.s.bank.run('UPDATE players SET banned=0')
        self.assertEqual((await self.ok('account', id=a.pid))['mark']['strikes'], 4)
        await self.ok('ban', id=a.pid, on=False)
        self.assertEqual((await self.ok('account', id=a.pid))['mark']['strikes'], 0)
        self.assertEqual((await self.ok('account', id=b.pid))['mark']['strikes'], 0)

    async def test_botao_proibido_acaba_com_a_luta(self):
        await self.pair()
        rule = {'banned': ['L2'], 'times': 2, 'punish': False, 'warnings': 1, 'days': 1}
        for bad in ({'banned': ['SELECT']}, {'banned': 'L2'}, {'action': 'x'}, {'times': 0}, {'days': 99}):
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
            s.begin(), s.play(10), s.fight()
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
        self.assertEqual([(r['name'], r['bad']) for r in (await self.ok('commands'))['rows']], [('ANA', {'suspeito': 1})])

    async def test_jogo_fora_das_regras(self):
        cheat, *rivals = [SimpleNamespace(pid=self.s.bank.create(n, '')) for n in ('ZED', 'ANA', 'BIA', 'CID', 'DAN')]
        for i, r in enumerate(rivals):
            self.s.watch.parted(SimpleNamespace(mid='R%d' % i, players=[cheat, r]), 0)
            await asyncio.sleep(1.2)
            flagged = self.s.bank.one("SELECT COUNT(*) FROM inputs WHERE player=? AND bad LIKE '%regras%'", cheat.pid)[0]
            self.assertEqual((flagged, self.s.bank.player(cheat.pid)['banned']), (max(0, i - 1), int(i == 3)))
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
        self.assertEqual(read([(1, 9)] * 3 + [(0x10000, 9)]), {'botao': 3, 'alterado': 1})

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


if __name__ == '__main__':
    unittest.main()
