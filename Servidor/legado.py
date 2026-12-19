"""As salas da versao 1.0 do jogo (protocolo 4: LIST, HOST e JOIN sem conta). Os bytes so passam, sem conferir nada.
Quem usa a versao atual nao ve estas salas, nem o contrario."""
import asyncio
import logging
import re

from rede import CHUNK, line, local

HOST_SILENT_S, READY_S, RELAY_SILENT_S, FIRST_LINE_S = 45, 8, 20, 8
MAX_ROOMS, MAX_ROOMS_PER_IP, LIST_MAX = 100, 4, 50
ID = re.compile(r'[0-9A-F]{8}\Z')
VERSION = re.compile(r'4\Z')
NAME = re.compile(r'[A-Z0-9 ._!\-]{1,11}\Z')
log = logging.getLogger('salas')


class Room:
    def __init__(self, version, rid, quick, name, ip):
        self.version, self.rid, self.quick, self.name, self.ip = version, rid, quick, name, ip
        self.guest = asyncio.get_running_loop().create_future()   # (reader, writer) de quem entrou
        self.done = asyncio.Event()                               # a partida acabou ou nao comecou


class Legacy:
    def __init__(self):
        self.rooms, self.matches = {}, 0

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
