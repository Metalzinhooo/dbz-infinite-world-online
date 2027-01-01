#!/usr/bin/env python3
"""Servidor do modo ONLINE (Dragon Ball Z: Infinite World, versao PC).

Contas, salas, matchmaking, ranqueadas, lobbies, chat e espectadores. Os dois jogadores se conectam AQUI, entao nenhum
precisa abrir porta no roteador. So usa a biblioteca padrao do Python (3.9 ou mais novo).
  python3 salas.py [--port 7780] [--dados PASTA] [--config ajustes.json]

Uma conexao (TCP, ou WebSocket na mesma porta) comeca com uma linha:
  STATUS                      -> uma linha com a situacao do servidor
  REG 6 NOME|SENHA            -> cria a conta: "ID id chave", depois WELCOME
  LOGIN 6 NOME|SENHA          -> o mesmo, com uma chave nova para este aparelho
  HELLO 6 ID CHAVE            -> WELCOME, ou ERR MOTIVO (a senha so passa nas duas de cima)
  LIST / HOST / JOIN 4 ...    -> a versao 1.0 do jogo (legado.py)
  ADMIN 1 ...                 -> o app do dono do servidor (painel.py)
Depois do WELCOME, a primeira linha diz para que ela serve:
  HOST id|publica|atraso|nome|senha, JOIN id-ou-codigo|senha, QUEUE C ou R [1], RESUME partida chave, WATCH partida
      -> esperas com "T n" (medida do ping; o cliente repete) e "WAIT s n"; no fim "GO ...", o cliente responde READY,
         e depois de "START" so passam mensagens binarias (partida.py)
  SAVEGET, SAVEPUT -> o save da conta
  qualquer outra -> a sessao (sessao.py)
O 6 de HELLO, REG e LOGIN pode vir como 6:1.7, com a versao do jogo. Se ha uma mais nova (versao.py), depois do WELCOME so passam o
save e a volta a uma luta; o resto ouve ERR VERSION 6 1.8. LATEST, sem conta -> LATEST 1.8 1 (1: quem tem outra nao joga online).
"""
import argparse
import base64
import asyncio
import gc
import logging
import os
import re
import secrets
import signal
import socket
import sqlite3
import time

import ranque
from banco import ALPHABET, Bank, check_pass, hash_pass
from avisos import Alerts, Reports
from comandos import Watch
from controle import Control
from correio import Mail
from decisao import MAIN
from esferas import PAIR_DAY, Spheres
from legado import Legacy
from lobby import Lobby
from painel import Panel, copy
from partida import Match
from rede import CHUNK, line, local, websocket
from robo import Robot
from sessao import PASSWORD, QUIET_S, TITLE, Session, good_name
from versao import Release

PROTO = 6
HELLO = re.compile(r'(\d+)(?::([\d.]{1,11}))?\Z')                 # (o protocolo e, da 1.7 em diante, a versao do jogo)
FIRST_LINE_S = 8
PASS = re.compile(r'[A-Z0-9]{0,8}\Z')
here = os.path.dirname(os.path.abspath(__file__))
log = logging.getLogger('salas')


class Conn:
    def __init__(self, r, w):
        self.r, self.w, self.raw = r, w, getattr(w, 'w', w)       # (raw: o que ha debaixo de um WebSocket)

    def write(self, data):
        if not self.raw.is_closing():
            self.w.write(data)

    async def drain(self):
        await self.w.drain()

    def backlog(self):
        return self.raw.transport.get_write_buffer_size()

    def close(self):
        self.w.close()

    def abort(self):
        """Sem esperar que o que falta mandar saia: do outro lado nao ha ninguem."""
        self.raw.transport.abort()


class Player:
    """Alguem conectado: uma sessao no maximo, e uma ocupacao no maximo (sala, fila, luta ou plateia)."""
    def __init__(self, row, ip):
        self.pid, self.name, self.region, self.ip = row['id'], row['name'], row['region'], ip
        self.session = self.lobby = self.match = self.seat = self.watching = None
        self.blocked, self.rank, self.level, self.rtt, self.conns = set(), -1, 0, 0, 0
        self.last_rival, self.last_at, self.seen, self.links, self.version = '', 0, [], set(), ''
        self.knows = False                                        # (o jogo dele sabe das regras de sala)

    def occupied(self):
        return bool(self.match or self.seat or self.watching)

    def ready(self):
        return bool(self.session) and not self.occupied()

    def send(self, text):
        if self.session:
            self.session.send(text)


class Seat:
    """Um lugar a espera de partida. kind: H abriu uma sala, J entrou em uma, C e R nas filas."""
    def __init__(self, player, kind, conn):
        self.p, self.kind, self.conn, self.since = player, kind, conn, time.monotonic()
        self.go, self.near = None, False
        self.renew()

    def renew(self):
        self.go = asyncio.get_running_loop().create_future()      # (partida, lado)
        self.p.seat = self


class Room:
    def __init__(self, rid, code, seat, public, delay, name, password):
        self.rid, self.code, self.seat, self.public, self.delay, self.name, self.password = rid, code, seat, public, delay, name, password
        self.match = None

    def open(self):
        return not self.match and not self.seat.go.done()


class Server:
    def __init__(self, cfg, path=':memory:', clock=time.time):
        self.cfg, self.bank = cfg, Bank(path, cfg, clock)
        self.conns, self.per_ip, self.new_ip, self.wrong = 0, {}, {}, {}
        self.saved = {}                                            # (quando cada conta mandou o save pela ultima vez)
        self.hashing = asyncio.Semaphore(2)
        self.players, self.rooms, self.queue, self.matches, self.lobbies = {}, {}, [], {}, {}
        self.calls = {}                                           # (quem chamou, quem foi chamado) -> (quando, ainda vale)
        self.legacy, self.played = Legacy(), 0
        self.control = Control(self)                               # (o que o dono mudou pelo app: antes de tudo o que le os ajustes)
        self.mail, self.watch, self.alerts, self.reports = Mail(self), Watch(self), Alerts(self), Reports(self)
        self.release = Release(self)
        for i, name in enumerate(cfg['lobby']['fixos']):
            Lobby(self, name, fixed=True, code='Z%04d' % (i + 1))
        self.panel = Panel(self, path)
        self.spheres = Spheres(self, os.path.join(os.path.dirname(path) or '.', 'esferas'))
        self.robot = Robot(self, os.path.join(os.path.dirname(path) or '.', 'bot'))

    async def client(self, r, w):
        ip = (w.get_extra_info('peername') or ('?',))[0]
        c = self.cfg['conexoes']
        if self.conns >= c['total'] or (not local(ip) and self.per_ip.get(ip, 0) >= c['por_ip']):
            w.close()
            return
        self.conns += 1
        self.count(ip, 1)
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
                    if self.per_ip.get(who, 0) >= c['por_ip']:
                        return
                    self.count(ip, -1)
                    ip = who
                    self.count(ip, 1)
                word, _, rest = (await line(r, FIRST_LINE_S)).partition(' ')
            if word in ('HELLO', 'REG', 'LOGIN'):
                await self.login(Conn(r, w), word, rest, ip)
            elif word == 'ADMIN':
                await self.panel.serve(Conn(r, w), rest, ip)
            elif word == 'STATUS':
                w.write(self.status().encode())
                await w.drain()
            elif word == 'LATEST':
                w.write(self.release.say().encode())
                await w.drain()
            elif word in ('LIST', 'HOST', 'JOIN') and self.release.old(''):
                w.write(b'END\n' if word == 'LIST' else b'NO\n')
                await w.drain()
            elif word == 'LIST':
                await self.legacy.list(w, rest)
            elif word == 'HOST':
                await self.legacy.host(r, w, rest, ip)
            elif word == 'JOIN':
                await self.legacy.join(r, w, rest)
        except (OSError, ValueError, asyncio.TimeoutError, asyncio.IncompleteReadError, asyncio.LimitOverrunError):
            pass
        finally:
            self.conns -= 1
            self.count(ip, -1)
            w.close()

    def count(self, ip, by):
        self.per_ip[ip] = self.per_ip.get(ip, 0) + by
        if not self.per_ip[ip]:
            del self.per_ip[ip]

    def status(self):
        s = self.bank.one('SELECT * FROM seasons WHERE n=?', self.bank.season)
        return 'STATUS %d %d %d %d %d %d %d %d\n' % (PROTO, 4, len(self.players), len(self.rooms), len(self.lobbies), len(self.matches), s['n'], s['end'])

    # ---- entrada
    async def login(self, conn, word, rest, ip):
        version, _, rest = rest.partition(' ')
        said = HELLO.match(version)
        if not said or int(said[1]) != PROTO:
            conn.write(b'ERR VERSION %d\n' % PROTO)
            return
        version = said[2] or ''
        # (quem diz a versao entra e so depois ouve o nao: o save da conta continua ao alcance. Quem nao diz, ate a 1.6.1, so entra
        # para guardar o save que ja tinha aberto antes de a versao nova sair)
        if not version and self.release.old('') and not (word == 'HELLO' and self.may_finish(rest.partition(' ')[0])):
            conn.write(self.release.refusal(''))
            return
        if word == 'REG' and self.control.shut('register'):
            conn.write(b'ERR BUSY\n' if self.control.closed() else b'ERR MANY\n')
            return
        if word == 'HELLO':
            pid, _, token = rest.partition(' ')
        else:
            pid, no = await self.enter(word, *rest.split('|'), ip)
            if no:
                conn.write(('ERR %s\n' % no).encode())
                return
            token = self.bank.new_key(pid)
        row = self.bank.login(pid, token)
        if not row or row['banned']:
            conn.write(b'ERR BANNED\n' if row else b'ERR LOGIN\n')
            return
        if self.control.refuses(pid):
            conn.write(b'ERR BUSY\n')                             # (manutencao: "o servidor esta cheio, tente daqui a pouco")
            return
        if word != 'HELLO':
            conn.write(('ID %s %s\n' % (pid, token)).encode())
        p = self.players.get(pid)
        if not p:
            p = self.players[pid] = Player(row, ip)
            p.blocked = self.bank.links(pid, 'B')
            self.refresh(p)
        p.ip, p.conns = ip, p.conns + 1
        p.links.add(conn)
        p.version = version
        try:
            conn.write(('WELCOME %s|%d|%d|%d|%d|%d|%d\n' % (p.name, p.rank, p.level, self.bank.season, *self.bank.shop.look(p.pid), self.bank.shop.magic(p.pid))).encode())
            await conn.drain()
            word = await line(conn.r, QUIET_S)
            kind, _, rest = word.partition(' ')
            if kind not in ('SAVEGET', 'SAVEPUT', 'RESUME') and self.release.old(version) and not p.match:
                conn.write(self.release.refusal(version))
                await conn.drain()
                return
            if kind in ('HOST', 'JOIN', 'QUEUE', 'RESUME', 'WATCH'):
                await getattr(self, 'do_' + kind.lower())(conn, p, rest)
            elif kind in ('SAVEGET', 'SAVEPUT'):
                self.release.saves(pid)
                await getattr(self, 'do_' + kind.lower())(conn, p)
            else:
                await Session(self, conn, p, token).run(word)
        finally:
            p.conns -= 1
            p.links.discard(conn)
            if not p.conns and not p.lobby and not p.match:
                self.players.pop(pid, None)

    def may_finish(self, pid):
        p = self.players.get(pid)
        return pid in self.release.saving or bool(p and p.match)

    # ---- o save da conta: o do cartao de memoria do jogo, guardado aqui. So o dono le e troca o seu; nada mais muda por aqui
    SAVE_FILES = {'BASLUS-21842DBZIW': 65536, 'icon.sys': 2048, 'icon0.ico': 65536}

    async def do_saveget(self, conn, p):
        for r in self.bank.all('SELECT name, data FROM saves WHERE player=? ORDER BY name', p.pid):
            b = base64.b64encode(r['data']).decode()
            conn.write(('F %s %d\n' % (r['name'], len(r['data']))).encode() + b''.join(b'D %s\n' % b[i:i + 240].encode() for i in range(0, len(b), 240)))
        conn.write(b'END\n')
        await conn.drain()

    async def do_saveput(self, conn, p):
        """F nome tamanho, linhas D com o conteudo em base64, ...; END. Tudo ou nada; no maximo um a cada 3 s por conta."""
        files, name, want, got = {}, None, 0, []

        def close():
            if name is not None:
                data = base64.b64decode(''.join(got), validate=True)
                if len(data) != want:
                    raise ValueError('tamanho')
                files[name] = data
        while True:
            l = await line(conn.r, QUIET_S)
            if l.startswith('D ') and name is not None:
                got.append(l[2:])
                if sum(map(len, got)) > 4 * self.SAVE_FILES[name] // 3 + 8:
                    raise ValueError('grande')
                continue
            close()
            if l == 'END':
                break
            k, n, size = l.split(' ')
            if k != 'F' or n not in self.SAVE_FILES or n in files or not 0 < int(size) <= self.SAVE_FILES[n]:
                raise ValueError('arquivo')
            name, want, got = n, int(size), []
        now = time.monotonic()
        if not files or now - self.saved.get(p.pid, -99) < 3:
            conn.write(b'NO SAVE\n')
        else:
            self.saved[p.pid] = now
            with self.bank:
                self.bank.run('DELETE FROM saves WHERE player=?', p.pid)
                for n, data in files.items():
                    self.bank.run('INSERT INTO saves VALUES(?,?,?,?)', p.pid, n, data, self.bank.now())
            conn.write(b'OK SAVE\n')
        await conn.drain()

    async def slow(self, fn, *a):
        """O calculo de uma senha, noutra thread: as lutas nao esperam por ele."""
        async with self.hashing:
            return await asyncio.get_running_loop().run_in_executor(None, fn, *a)

    def tries(self, key, limit):
        """Segundos ate poder errar outra senha."""
        span, now = 60 * self.cfg['contas']['erros_min'], time.monotonic()
        t = self.wrong[key] = [t for t in self.wrong.get(key, ()) if now - t < span]
        return int(t[-limit] + span - now) + 1 if len(t) >= limit else 0

    async def enter(self, word, name, password, ip):
        """Cria uma conta ou entra nela pela senha -> (id, '') ou (None, por que nao)."""
        c, now = self.cfg['contas'], time.monotonic()
        if word == 'REG':
            made = self.new_ip[ip] = [t for t in self.new_ip.get(ip, ()) if now - t < 3600]
            if not good_name(name):
                return None, 'NAME'
            if not PASSWORD.match(password):
                return None, 'WEAK'
            if self.bank.taken(name):
                return None, 'TAKEN'
            if not local(ip) and len(made) >= self.cfg['conexoes']['contas_por_ip_hora']:
                return None, 'MANY'
            made.append(now)
            pid = self.bank.create(name, await self.slow(hash_pass, password, c['scrypt_n']))
            if pid:
                log.info('conta nova: %s (%s)', name, pid)
                self.alerts.add('account', 'Conta nova', name, 'account/' + pid)
            return pid, '' if pid else 'TAKEN'
        keys = [('conta', name, c['erros_conta'])] + ([] if local(ip) else [('ip', ip, c['erros_ip'])])
        if wait := max(self.tries(k[:2], k[2]) for k in keys):
            return None, 'WAIT %d' % wait
        for k in keys:                                            # (conta antes de calcular: muitos pedidos juntos nao passam)
            self.wrong[k[:2]].append(now)
        p = self.bank.account(name)
        if not p or not PASSWORD.match(password) or not await self.slow(check_pass, password, p['pass']):
            return None, 'WRONG'
        for k in keys:
            if now in self.wrong.get(k[:2], ()):
                self.wrong[k[:2]].remove(now)
        return p['id'], ''

    def refresh(self, p):
        r = self.bank.one('SELECT * FROM ranks WHERE season=? AND player=?', self.bank.season, p.pid)
        p.rank, p.level = self.bank.rank(r['rp'])[:2] if r and r['placed'] else (-1, r['games'] if r else 0)

    def delay_for(self, a, b, least=0):
        """O atraso dos controles: metade do ida e volta tipico dos dois ate aqui, e tres quadros de folga."""
        c = self.cfg['partida']
        return max(c['atraso_min'], least, min(c['atraso_max'], int((a.rtt + b.rtt) / 2 / 16.68) + 3))

    # ---- a espera por uma partida
    async def attend(self, conn, seat, every=lambda: ''):
        """Fala com quem espera ate a partida dele comecar, e fica com ela ate o fim."""
        while True:
            go = await self.wait_match(conn, seat, every)
            if go and await go[0].run(go[1], conn):
                return
            # (o outro sumiu antes do comeco: quem estava na fila volta para ela)
            if seat.kind[0] not in 'CRE' or conn.raw.is_closing():
                conn.write(b'NO GONE\n')
                await conn.drain()
                return
            seat.renew()
            self.queue.append(seat)

    async def wait_match(self, conn, seat, every):
        p, sent, asked, tick, go = seat.p, {}, 0, 0, None
        reading = asyncio.ensure_future(line(conn.r, QUIET_S))
        try:
            while True:
                await asyncio.wait({reading} if go else {reading, seat.go}, timeout=min(tick, 1), return_when=asyncio.FIRST_COMPLETED)
                now = time.perf_counter()                         # (o monotonic do Windows anda de 16 em 16 ms)
                if reading.done():
                    text = reading.result()                       # (quem saiu ou calou: excecao)
                    if text.startswith('T ') and text[2:] in sent:
                        rtt = max(1, (now - sent.pop(text[2:])) * 1000)   # (0: ainda sem medida)
                        p.seen = (p.seen + [rtt])[-9:]            # (a do meio: nem a melhor, que nao se repete, nem um pico)
                        p.rtt = sorted(p.seen)[len(p.seen) // 2]
                    if text == 'READY' and go:
                        return go
                    reading = asyncio.ensure_future(line(conn.r, QUIET_S))
                if go and go[0].over:
                    return None
                if not go and seat.go.done():
                    go = seat.go.result()
                    conn.write(go[0].line_go(go[1]).encode())
                    await conn.drain()
                elif not go and now - asked >= (5 if tick > 2 else 1):
                    asked, tick = now, tick + 1
                    sent[str(tick)] = now
                    conn.write(('T %d\n' % tick + every()).encode())
                    await conn.drain()
        finally:
            reading.cancel()

    def pair(self, a, b, kind, delay=0, private=False, where=None, title='', stake=0):
        m = Match(self, kind, [a.p, b.p], self.delay_for(a.p, b.p, delay), private, where, title, stake=stake)
        if stake:
            self.spheres.hold([a.p.pid, b.p.pid], True)
        for i, x in enumerate((a, b)):
            x.go.set_result((m, i))
            x.p.seat = None
        return m

    def free(self, p):
        """Larga uma espera antiga (o jogo fechou sem avisar); False se esta numa luta ou estacao."""
        if p.match or p.watching:
            return False
        if p.seat:
            p.seat.conn.close()
            self.leave_seat(p.seat)
        return not (p.lobby and p.lobby.station_of(p))

    def leave_seat(self, seat):
        if seat in self.queue:
            self.queue.remove(seat)
        for k in [k for k, x in self.rooms.items() if x.seat is seat]:
            del self.rooms[k]
        if seat.p.seat is seat:
            seat.p.seat = None

    async def do_host(self, conn, p, rest):
        rid, public, delay, name, password = rest.split('|')
        c = self.cfg['salas']
        if not (re.fullmatch('[0-9A-F]{8}', rid) and public in ('0', '1') and re.fullmatch('[0-9]{1,2}', delay) and TITLE.match(name) and PASS.match(password)):
            return
        if self.control.shut('rooms'):
            conn.write(b'NO FULL\n')
            return
        if not self.free(p) or rid in self.rooms:
            conn.write(b'NO BUSY\n')
            return
        if len(self.rooms) >= c['total'] or (not local(p.ip) and sum(x.seat.p.ip == p.ip for x in self.rooms.values()) >= c['por_ip']):
            conn.write(b'NO FULL\n')
            return
        codes = {x.code for x in self.rooms.values()}
        while (code := ''.join(secrets.choice(ALPHABET) for _ in range(5))) in codes:
            pass
        seat = Seat(p, 'H', conn)
        self.rooms[rid] = Room(rid, code, seat, public == '1', min(15, int(delay)), name, password)
        log.info('sala %s (%s) aberta por %s', rid, 'publica' if public == '1' else 'privada', p.name)
        conn.write(('OK %s\n' % code).encode())
        try:
            await self.attend(conn, seat)
        finally:
            self.leave_seat(seat)

    async def do_join(self, conn, p, rest):
        key, _, password = rest.partition('|')
        room = self.rooms.get(key) or next((x for x in self.rooms.values() if x.code == key), None)
        no = ('GONE' if not room else 'SELF' if room.seat.p is p else 'FULL' if not room.open() else
              'PASS' if not secrets.compare_digest(room.password, password) else 'BUSY' if not self.free(p) else '')
        if no == 'PASS':
            await asyncio.sleep(1)                                # (adivinhar senhas fica caro)
        if no:
            conn.write(('NO %s\n' % no).encode())
            return
        seat = Seat(p, 'J', conn)
        try:
            if not p.rtt:                                         # (sem ping ainda: uma medida, para o atraso)
                t = time.perf_counter()
                conn.write(b'T 0\n')
                await line(conn.r, 5)
                p.rtt = max(1, (time.perf_counter() - t) * 1000)
                if not room.open() or self.rooms.get(room.rid) is not room:
                    conn.write(b'NO FULL\n')
                    return
            room.match = self.pair(room.seat, seat, 'C', room.delay, not room.public, room, room.name)
            await self.attend(conn, seat)
        finally:
            self.leave_seat(seat)

    async def do_queue(self, conn, p, rest):
        rest, _, near = rest.partition(' ')                        # (1: so rivais da mesma regiao)
        if rest not in ('C', 'R', 'E1', 'E2', 'E3'):
            return
        if rest[0] == 'E' and (no := self.spheres.why_not(p.pid, int(rest[1]))):
            conn.write(('NO %s\n' % no).encode())
            return
        if rest == 'R' and (wait := self.bank.locked(p.pid)):
            conn.write(b'NO LOCKED %d\n' % wait)
            return
        if self.control.shut('ranked' if rest == 'R' else 'casual'):
            conn.write(b'NO LOCKED 600\n' if rest == 'R' else b'NO FULL\n')
            return
        if not self.free(p):
            conn.write(b'NO BUSY\n')
            return
        seat = Seat(p, rest, conn)
        seat.near = near == '1'
        self.queue.append(seat)
        try:
            await self.attend(conn, seat, lambda: 'WAIT %d %d\n' % (time.monotonic() - seat.since, sum(s.kind == rest for s in self.queue)))
        finally:
            self.leave_seat(seat)

    async def do_resume(self, conn, p, rest):
        """A volta a uma partida que caiu, ou a entrada na de uma estacao do lobby."""
        mid, _, token = rest.partition(' ')
        m = self.matches.get(mid)
        side = next((i for i in (0, 1) if m and m.players[i].pid == p.pid and secrets.compare_digest(m.tokens[i], token)), -1)
        if side < 0 or m.over:
            conn.write(b'NO GONE\n')
            return
        conn.write(m.line_go(side).encode())
        while await line(conn.r, 10) != 'READY':
            pass
        if not await m.run(side, conn):
            conn.write(b'NO GONE\n')

    async def do_watch(self, conn, p, mid):
        m, e = self.matches.get(mid), self.cfg['espectadores']
        no = ('GONE' if not m or not m.watchable(p.lobby) else 'SELF' if p in m.players else 'BUSY' if p.occupied() else
              'FULL' if len(m.watchers) >= e['por_partida'] or sum(len(x.watchers) for x in self.matches.values()) >= e['total'] else '')
        if no:
            conn.write(('NO %s\n' % no).encode())
            return
        p.watching = m
        try:
            conn.write(('GO 2 %s - %d %d %s|%s\n' % (m.mid, m.delay, m.flags() & ~58, *m.names())).encode())
            while await line(conn.r, 10) != 'READY':
                pass
            conn.write(b'MAGIC %d %d\nSTART\n' % tuple(m.magics))
            await m.show(conn, p)
        finally:
            p.watching = None
            if p.lobby:
                p.lobby.dirty = True

    # ---- o que as partidas contam
    def touched(self, m):
        if m.kind in 'LK':
            m.where[0].dirty = True

    def record(self, m, k, winner, reason, chars, steps, left):
        self.played += 1
        pids = [p.pid for p in m.players]
        if m.kind == 'R':
            if out := self.bank.ranked(m.mid, k, pids, chars, winner, reason, m.seconds(), steps, left):
                m.points(out)
        else:
            self.bank.casual(m.mid, k, m.kind, pids, chars, winner, reason, m.seconds(), steps)
        self.bank.shop.fight(m.mid, k, m.kind, pids, winner, steps, left)
        if m.stake and winner >= 0:
            self.spheres.won(m.mid, pids[winner], pids[1 - winner], m.stake)
        for p in m.players:
            self.refresh(p)

    def ended(self, m, left, reason):
        for i, p in enumerate(m.players):
            if p.match is m:
                p.match = None
            if m.kind in 'RE':
                p.last_rival, p.last_at = m.players[1 - i].pid, time.monotonic()
        if m.stake:
            self.spheres.hold([p.pid for p in m.players], False)
        if m.kind in 'LK':
            m.where[0].ended(m, left, reason)
        for i, p in enumerate(m.players):                         # (quem escolheu o menu principal deixa o lobby)
            if m.choices and m.choices[i] == MAIN and p.lobby:
                p.lobby.leave(p)
        if not m.watchers:
            self.matches.pop(m.mid, None)

    # ---- o matchmaking
    def cost(self, a, b, now, known=None):
        """Quanto dois que esperam combinam: menor e melhor; None: ainda nao."""
        c, wait = self.cfg['busca'], now - max(a.since, b.since)
        if a.p is b.p or b.p.pid in a.p.blocked or a.p.pid in b.p.blocked:
            return None
        if a.kind[0] in 'RE' and a.p.ip == b.p.ip and not c['mesmo_ip_ranqueada']:
            return None
        if a.p.rtt + b.p.rtt > c['ping_max'] and wait < c['ping_livre_s']:
            return None
        cost = (a.p.rtt + b.p.rtt) / 4
        if a.p.region != b.p.region and '--' not in (a.p.region, b.p.region):
            if wait < c['outra_regiao_s'] or a.near or b.near:
                return None
            cost += c['outra_regiao_custo']
        known = {} if known is None else known                    # (com a fila cheia, um pedido ao banco por jogador e nao por par)
        for s in (a, b):
            if s.p.pid not in known:
                known[s.p.pid] = self.bank.rating(s.p.pid)
        ra, rb = known[a.p.pid], known[b.p.pid]
        diff = abs(ra['mmr'] - rb['mmr'])
        if a.kind[0] == 'E':
            n = int(a.kind[1])
            if any(self.spheres.why_not(x.p.pid, n) for x in (a, b)) or self.spheres.met(a.p.pid, b.p.pid) >= PAIR_DAY:
                return None
            if a.p.last_rival == b.p.pid and now - max(a.p.last_at, b.p.last_at) < c['repetir_rival_s']:
                return None
        if a.kind == 'R':
            if diff > c['janela_mmr'] + c['mmr_por_s'] * wait + (ra['rd'] + rb['rd']) / 4:
                return None
            if a.p.last_rival == b.p.pid and now - max(a.p.last_at, b.p.last_at) < c['repetir_rival_s']:
                return None
            if self.bank.pair_today(a.p.pid, b.p.pid) >= self.cfg['integridade']['par_dia_max']:
                return None
        return cost + diff

    def matchmake(self):
        now, known = time.monotonic(), {}
        for kind in ('R', 'C', 'E1', 'E2', 'E3'):
            waiting = [s for s in self.queue if s.kind == kind and s.p.rtt and not s.go.done()]
            pairs = sorted((c, i, k) for i, a in enumerate(waiting) for k, b in enumerate(waiting[:i]) if (c := self.cost(a, b, now, known)) is not None)
            for _, i, k in pairs:
                a, b = waiting[i], waiting[k]
                if a in self.queue and b in self.queue:
                    self.queue.remove(a)
                    self.queue.remove(b)
                    self.pair(b, a, {'R': 'R', 'C': 'Q'}.get(kind, 'E'), stake=int(kind[1]) if kind[0] == 'E' else 0)
        for a in [s for s in self.queue if s.kind == 'C' and s.p.rtt]:     # (e as salas abertas, publicas e sem senha)
            for room in self.rooms.values():
                h = room.seat
                if room.public and not room.password and room.open() and h.p.rtt and self.cost(h, a, now, known) is not None:
                    self.queue.remove(a)
                    room.match = self.pair(h, a, 'C', room.delay, False, room, room.name)
                    break

    def turn_season(self):
        if self.bank.season_check():
            log.info('temporada %d comecou', self.bank.season)
            for p in self.players.values():
                self.refresh(p)

    def note_queue(self):
        """Quantos esperam em cada fila (sem nomes), para o aviso do Discord."""
        now = tuple(sum(s.kind == k for s in self.queue) for k in 'CR')
        if now != getattr(self, 'queue_noted', None):
            here = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'dados')
            if os.path.isdir(here):
                path = os.path.join(here, 'fila.json')
                with open(path + '.tmp', 'w') as f:
                    f.write('{"casual": %d, "ranqueada": %d}' % now)
                os.replace(path + '.tmp', path)
            self.queue_noted = now

    async def clock(self):
        n = 0
        while True:
            t = time.perf_counter()
            await asyncio.sleep(.25)
            late = max(0, time.perf_counter() - t - .25)
            n += 1
            try:
                now = time.monotonic()
                if n % 4 == 0:
                    self.matchmake()
                for l in list(self.lobbies.values()):
                    l.tick(now)
                    if l.empty():
                        del self.lobbies[l.code]
                        log.info('lobby %s fechado: vazio', l.code)
                if n % 4 == 0:
                    for m in list(self.matches.values()):
                        m.watch_over(now)
                self.control.late = max(self.control.late, late)
                if n % 4 == 0:
                    self.control.beat()
                    self.release.beat()
                    self.note_queue()
                if n % 40 == 0:
                    self.sweep(now)
                if n % 20 == 0:
                    self.spheres.step()
                    self.robot.step()
                if n % 40 == 0:
                    self.panel.tick()
                if n % 240 == 0:
                    self.panel.sample()
                    self.bank.drop_old_logs()
                if n % 2400 == 0 and not any(m.kind == 'R' and not m.over for m in self.matches.values()):
                    self.turn_season()
            except Exception:                                     # (um defeito num lobby nao para os outros)
                log.exception('erro no relogio')

    def sweep(self, now):
        for m in list(self.matches.values()):
            if m.over and not m.watchers and now - m.ended > 5:
                self.matches.pop(m.mid, None)
        for p in list(self.players.values()):
            if not p.conns and not p.lobby and not p.match:
                self.players.pop(p.pid, None)
        self.release.sweep()
        self.wrong = {k: v for k, v in self.wrong.items() if v and now - v[-1] < 60 * self.cfg['contas']['erros_min']}
        self.new_ip = {k: v for k, v in self.new_ip.items() if v and now - v[-1] < 3600}

    def shutdown(self):
        """O servidor vai parar: as partidas em curso nao contam para ninguem."""
        for m in list(self.matches.values()):
            m.finish(-1, 'servidor')


async def backup(s, folder):
    """Uma copia do banco por dia, sete guardadas."""
    while True:
        path = os.path.join(folder, 'copia-%d.db' % (time.time() // 86400 % 7))
        if not os.path.exists(path) or time.time() - os.path.getmtime(path) > 86400:
            try:
                await asyncio.get_running_loop().run_in_executor(None, copy, os.path.join(folder, 'online.db'), path)
            except sqlite3.Error:
                log.exception('a copia do banco falhou')
                s.alerts.add('server', 'A cópia das contas falhou', 'O servidor não conseguiu guardar a cópia de hoje.', 'health')
        await asyncio.sleep(3600)


async def main():
    a = argparse.ArgumentParser()
    a.add_argument('--port', type=int)
    a.add_argument('--bind', default=None, help='padrao: todos os enderecos, IPv4 e IPv6')
    a.add_argument('--config', default='')
    a.add_argument('--dados', default=os.path.join(here, 'dados'), help='a pasta do banco de dados')
    a = a.parse_args()
    logging.basicConfig(level=logging.INFO, format='%(asctime)s %(message)s')
    cfg = ranque.load(a.config)
    os.makedirs(a.dados, exist_ok=True)
    s, port = Server(cfg, os.path.join(a.dados, 'online.db')), a.port or cfg['porta']
    server = await asyncio.start_server(s.client, a.bind, port, limit=CHUNK)
    gc.freeze()                                                   # (o que fica para sempre nao e olhado de novo a cada limpeza)
    stop = asyncio.Event()
    s.panel.restart = stop.set
    try:
        for n in (signal.SIGTERM, signal.SIGINT):
            asyncio.get_running_loop().add_signal_handler(n, stop.set)
    except NotImplementedError:                                   # (Windows)
        pass
    log.info('servidor na porta %d, protocolo %d, temporada %d', port, PROTO, s.bank.season)
    s.alerts.add('server', 'O servidor ligou', 'Está no ar e aceitando jogadores.', 'server')
    jobs = [asyncio.ensure_future(s.clock()), asyncio.ensure_future(backup(s, a.dados)), asyncio.ensure_future(s.release.watch())]
    try:
        await stop.wait()
    finally:
        s.shutdown()
        await asyncio.sleep(.2)
        for j in jobs:
            j.cancel()
        server.close()


if __name__ == '__main__':
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        pass
