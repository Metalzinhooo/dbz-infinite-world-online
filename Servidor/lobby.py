"""Os lobbies sociais: participantes, estacoes de combate, desafios, king of the hill e chat.
Nada aqui espera por ninguem: as lutas correm nas conexoes delas (partida.py) e avisam quando acabam."""
import collections
import secrets
import time

from banco import ALPHABET
from partida import Match


class Station:
    def __init__(self, n):
        self.n, self.last = n, ''
        self.clear()

    def clear(self):
        self.mode, self.private, self.seats, self.queue = 'D', False, [], []
        self.match, self.streak, self.rest, self.max_wins = None, 0, 0, 0

    def status(self):
        """0 livre, 1 esperando adversario, 2 luta, 3 preparando a proxima"""
        return 2 if self.match else 0 if not self.seats else 1 if len(self.seats) < 2 and not self.queue else 3


class Member:
    def __init__(self, player):
        self.p, self.away, self.silenced, self.training, self.face = player, 0, False, False, -1


class Lobby:
    def __init__(self, server, name, owner='', private=False, size=0, region='--', fixed=False, code=None, rules=0):
        c = server.cfg['lobby']
        self.s, self.name, self.owner, self.private, self.region, self.fixed = server, name, owner, private, region, fixed
        self.size = max(2, min(c['jogadores'], size or c['jogadores']))
        self.code = code or ''.join(secrets.choice(ALPHABET) for _ in range(5))
        self.members, self.kicked = {}, set()
        self.stations = [Station(i + 1) for i in range(min(c['estacoes'], max(1, self.size // 2)))]
        self.rules = rules                                        # (regras.py: 0 as de campeonato)
        self.challenges = {}                                      # (de, para) -> (quando acaba, privado)
        self.chat = collections.deque(maxlen=30)
        self.dirty, self.sent = True, 0
        server.lobbies[self.code] = self

    # ---- gente
    def join(self, p):
        m = self.members.get(p.pid)
        new = not m
        if new:
            if p.pid in self.kicked:
                return 'KICKED'
            if len(self.members) >= self.size:
                return 'FULL'
            if p.lobby:
                p.lobby.leave(p)
            m = self.members[p.pid] = Member(p)
            m.face = self.s.bank.last_fighter(p.pid)
        m.p, m.away, p.lobby, self.dirty = p, 0, self, True
        for at, pid, name, text in self.chat:
            if pid not in p.blocked:
                p.send('CH %s|%s|%s|%s\n' % (at, pid, name, text))
        if new:
            self.s.control.greet(p)
        return ''

    def leave(self, p):
        self.stand(p)
        self.members.pop(p.pid, None)
        for k in [k for k in self.challenges if p.pid in k]:
            del self.challenges[k]
        if p.lobby is self:
            p.lobby = None
        if self.owner == p.pid:
            self.owner = next(iter(self.members), '')
        self.dirty = True

    def station_of(self, p):
        return next((s for s in self.stations if p in s.seats or p in s.queue), None)

    def stand(self, p):
        """Sai da estacao ou da fila (uma luta em curso se resolve sozinha)."""
        s = self.station_of(p)
        if not s:
            return
        if p in s.queue:
            s.queue.remove(p)
        elif not s.match:
            s.seats.remove(p)
            s.streak = 0
            if not s.seats and not s.queue:
                s.clear()
        self.dirty = True

    # ---- as regras e quem entra
    def set(self, private, rules):
        """O dono muda; as lutas em curso acabam como comecaram."""
        said = []
        if private != self.private:
            said.append('A SALA AGORA E %s.' % ('PRIVADA' if private else 'ABERTA A TODOS'))
        if rules != self.rules:
            said.append('AS REGRAS DA SALA MUDARAM.')
        self.private, self.rules, self.dirty = private, rules, True
        for s in self.stations:                                   # (quem ja estava com um jogo de antes nao luta com regras que ele nao tem)
            if rules and not s.match:
                for p in [p for p in s.seats + s.queue if not p.knows]:
                    self.stand(p)
                    p.send('NO OLD\n')
        for text in said:
            self.tell(text)

    def tell(self, text):
        for m in self.members.values():
            m.p.send('CH %s|%s|%s|%s\n' % (time.strftime('%H:%M', time.gmtime()), '-', 'SERVIDOR', text))

    # ---- estacoes
    def sit(self, p, n, mode='D', private=False, max_wins=0):
        k = self.s.cfg['koth']
        if not 1 <= n <= len(self.stations):
            return 'BAD'
        if self.station_of(p) or p.occupied():
            return 'BUSY'
        if self.rules and not p.knows:
            return 'OLD'
        s = self.stations[n - 1]
        if not s.seats and not s.match:
            s.clear()
            s.mode, s.private, s.seats = mode, private, [p]
            s.max_wins = max(1, min(k['vitorias_max'], max_wins or k['vitorias_max']))
        elif s.private:
            return 'PRIVATE'
        elif s.mode == 'D':
            if s.match or len(s.seats) > 1:
                return 'FULL'
            s.seats.append(p)
        else:
            if len(s.queue) >= k['fila_max']:
                return 'FULL'
            s.queue.append(p)
        self.dirty = True
        return ''

    def busy(self, p):
        return p.occupied() or self.station_of(p)

    def challenge(self, p, pid, private=False):
        m = self.members.get(pid)
        if not m or pid == p.pid or m.away or p.pid in m.p.blocked:
            return 'GONE'
        if (p.pid, pid) in self.challenges:
            return 'TWICE'
        if self.rules and not (p.knows and m.p.knows):
            return 'OLD'
        if self.busy(p) or self.busy(m.p):
            return 'BUSY'
        if (pid, p.pid) in self.challenges:                       # (os dois se desafiaram)
            return self.accept(p, pid)
        if sum(k[0] == p.pid for k in self.challenges) >= 3:
            return 'MANY'
        self.challenges[p.pid, pid] = (time.monotonic() + self.s.cfg['lobby']['desafio_s'], private)
        self.dirty = True
        return ''

    def accept(self, p, pid):
        c, m = self.challenges.pop((pid, p.pid), None), self.members.get(pid)
        if not c or not m or m.away:
            return 'GONE'
        self.dirty = True
        if self.busy(p) or self.busy(m.p):
            return 'BUSY'
        s = next((s for s in self.stations if not s.seats and not s.match), None)
        if not s:
            return 'NOSTATION'
        s.clear()
        s.private, s.seats = c[1], [m.p, p]
        for k in [k for k in self.challenges if pid in k or p.pid in k]:
            del self.challenges[k]
        return ''

    def ended(self, m, left, reason):
        """A luta de uma estacao acabou."""
        s = m.where[1]
        for p, c in zip(m.players, m.chars):
            if p.pid in self.members and c >= 0:
                self.members[p.pid].face = c
        s.match, self.dirty = None, True
        winner = m.champion() if m.final else None
        if winner is None:                                        # (nao valeu: quem nao apareceu ou saiu, sai)
            s.seats = [p for i, p in enumerate(m.players) if i != left and reason != 'divergiu']
            s.streak = 0
        else:
            s.last = 'DRAW: %s X %s' % tuple(m.names()) if winner < 0 else '%s BEAT %s' % (m.players[winner].name, m.players[1 - winner].name)
            if s.mode == 'K' and winner >= 0:
                king = m.players[winner]
                s.streak = s.streak + 1 if winner == 0 else 1     # (o lado 0 e sempre quem ja ocupava a estacao)
                self.s.bank.throne(self.name, s.n, king.pid, s.streak)
                s.seats = [king]
                if s.streak >= s.max_wins:
                    s.last = '%s: %d WINS IN A ROW' % (king.name, s.streak)
                    s.seats, s.streak = [], 0
                s.rest = time.monotonic() + self.s.cfg['koth']['espera_s']
            elif s.mode == 'K':
                s.seats = m.players[:1]
            else:
                s.seats = []
        s.seats = [p for p in s.seats if p.lobby is self]
        if not s.seats:
            s.streak = 0
        if not s.seats and not s.queue:
            s.clear()

    # ---- o tempo
    def tick(self, now):
        for k, (end, _) in list(self.challenges.items()):
            if now > end:
                del self.challenges[k]
                self.dirty = True
        for m in list(self.members.values()):
            if m.away and now - m.away > self.s.cfg['lobby']['volta_s'] and not m.p.match:
                self.leave(m.p)
        for s in self.stations:
            if s.match:
                continue
            while len(s.seats) < 2 and now >= s.rest:             # (o proximo da fila que nao esta assistindo nem fora)
                nxt = next((p for p in s.queue if p.ready()), None)
                if not nxt:
                    break
                s.queue.remove(nxt)
                s.seats.append(nxt)
                self.dirty = True
            if len(s.seats) == 2 and all(p.ready() for p in s.seats):
                s.match = Match(self.s, 'K' if s.mode == 'K' else 'L', list(s.seats), self.s.delay_for(*s.seats), s.private or self.private,
                                (self, s), self.name, self.rules)
                for i, p in enumerate(s.seats):
                    self.members[p.pid].training = False
                    p.send('MATCH %s %s\n' % (s.match.mid, s.match.tokens[i]))
                self.dirty = True
        if self.dirty and now - self.sent > .25 or now - self.sent > 15:
            self.dirty, self.sent = False, now
            text = self.snapshot()
            for m in self.members.values():
                m.p.send(text + self.pending(m.p.pid, now) + 'LE\n')

    def preview(self):
        """Quem esta aqui e quem luta, para quem olha a lista de salas."""
        o = ['LSEE %s|%s|%d|%d|%x\n' % (self.code, self.name, len(self.members), self.size, self.rules)]
        for s in self.stations:
            if s.match and not s.private:
                a, b = s.match.names()
                c = [x if x >= 0 else self.members[p.pid].face if p.pid in self.members else -1 for x, p in zip(s.match.chars, s.match.players)]
                o.append('F %s|%d|%s|%d\n' % (a, c[0], b, c[1]))
        o += ['U %s|%d|%d\n' % (m.p.name, m.p.rank, m.p.level) for m in list(self.members.values())[:16]]
        return ''.join(o) + 'END\n'

    def pending(self, pid, now):
        o = ''
        for (a, b), (end, _) in self.challenges.items():
            if b == pid:
                o += 'C %s|%s|%d\n' % (a, self.members[a].p.name, end - now)
            elif a == pid:
                o += 'O %s|%s|%d\n' % (b, self.members[b].p.name, end - now)
        return o

    def snapshot(self):
        o = ['LB %s|%s|%s|%d|%d|%d|%s|1|%x\n' % (self.code, self.name, self.owner or '-', len(self.members), self.size, self.private, self.region, self.rules)]
        for m in self.members.values():
            p = m.p
            state = 1 if p.match else 4 if m.away else 2 if p.watching else 5 if m.training else 3 if self.station_of(p) else 0
            o.append('U %s|%s|%d|%d|%d|%d|%d|%d\n' % (p.pid, p.name, p.rank, p.level, state, m.silenced, getattr(p, 'ms', 0), m.face))
        for s in self.stations:
            g, n = s.match, [p.name for p in s.seats] + ['', '']
            watch = g and g.watchable(self)
            o.append('S %d|%s|%d|%d|%s|%s|%d|%d|%s|%d|%d|%d|%d|%d|%s\n' % (
                s.n, s.mode, s.private, s.status(), n[0], n[1], len(g.watchers) if g else 0, g.seconds() if g else 0, g.mid if g else '-', s.streak,
                len(s.queue), bool(watch), g.chars[0] if g else -1, g.chars[1] if g else -1, s.last))
        return ''.join(o)

    def say(self, p, text):
        """O chat. Passa so pela conexao do lobby, nunca pela da luta."""
        if self.members[p.pid].silenced:
            return 'SILENCED'
        at = time.strftime('%H:%M', time.gmtime())
        self.chat.append((at, p.pid, p.name, text))
        for o in self.members.values():
            if p.pid not in o.p.blocked:
                o.p.send('CH %s|%s|%s|%s\n' % (at, p.pid, p.name, text))
        return ''

    def empty(self):
        return not self.fixed and not self.members and not any(s.match for s in self.stations)
