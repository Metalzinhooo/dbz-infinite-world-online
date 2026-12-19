"""Teste de carga: muitos jogadores falsos num servidor de verdade. Mede o servidor, nao a luta: nenhum jogo roda aqui.
  python carga.py [--host 127.0.0.1] [--port 7780] [--partidas 40] [--plateia 2] [--segundos 20]
Cada partida manda 60 controles por segundo de cada lado, como o jogo. Mostra quanto um controle demora para chegar ao rival."""
import argparse
import asyncio
import secrets
import struct
import time

import partida
from cliente import Client

RUN = '%04X' % secrets.randbelow(1 << 16)                        # (cada conta de teste tem um nome so dela)


async def match(n, a, late, seen):
    x, y = Client(a.port, 'A%s %d' % (RUN, n), a.host), Client(a.port, 'B%s %d' % (RUN, n), a.host)
    rid = '%08X' % (n + 0x10000)
    host = asyncio.ensure_future(x.wait('HOST %s|1|3|CARGA %d|' % (rid, n), seconds=60))
    for _ in range(100):
        y_side = await y.wait('JOIN %s|' % rid, seconds=60)
        if not isinstance(y_side, str):
            break
        await asyncio.sleep(.1)
    sides = [await host, y_side]
    sent = [{}, {}]
    end = time.perf_counter() + a.segundos
    stop = end + 1                                                # (os controles param por ultimo)

    async def play(s):
        s.begin()
        t = time.perf_counter()
        while time.perf_counter() < stop:
            sent[s.side][s.step] = time.perf_counter()
            s.play(1, 1)
            t += 1 / 60
            await asyncio.sleep(max(0, t - time.perf_counter()))

    async def hear(s):
        while (left := end - time.perf_counter()) > .1:
            kind, d = await s.recv(left)
            if kind == partida.PAD:
                late.append(time.perf_counter() - sent[1 - s.side].pop(struct.unpack('<I', d[:4])[0]))

    async def watch(k):
        await asyncio.sleep(2)
        v = await Client(a.port, 'P%s %d' % (RUN, n * a.plateia + k), a.host).wait('WATCH ' + sides[0].mid)
        if isinstance(v, str):
            raise ValueError(v)
        v.send(partida.READY)
        at = 0
        while time.perf_counter() < end - .5:
            kind, d = await v.recv()
            if kind == partida.SPADS:
                first, c = struct.unpack('<IB', d[:5])
                assert first == at
                at += c
        seen.append(at)
    await asyncio.gather(*(f(s) for f in (play, hear) for s in sides), *(watch(k) for k in range(a.plateia)))
    for c in (x, y):
        c.close()


async def main():
    p = argparse.ArgumentParser()
    p.add_argument('--host', default='127.0.0.1')
    for k, v in (('port', 7780), ('partidas', 40), ('plateia', 2), ('segundos', 20)):
        p.add_argument('--' + k, type=int, default=v)
    a = p.parse_args()
    late, seen = [], []
    r = await asyncio.gather(*(match(n, a, late, seen) for n in range(a.partidas)), return_exceptions=True)
    bad = [x for x in r if x]
    late.sort()
    print('%d partidas, %d falhas, %d controles entregues, %d espectadores (menor: %d passos)' % (a.partidas, len(bad), len(late), len(seen), min(seen or [0])))
    if late:
        print('atraso do repasse: mediana %.1f ms, 99%% em %.1f ms, maior %.1f ms' % tuple(1000 * late[int(len(late) * q)] for q in (.5, .99, .99999)))
    for b in bad[:5]:
        print(repr(b))


asyncio.run(main())
