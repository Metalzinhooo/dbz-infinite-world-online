"""Uma partida que passa pelo servidor: entrada dos dois, repasse dos controles, reconexao, resultado e espectadores.

Os dois jogos calculam a mesma luta a partir dos mesmos controles; o servidor le a conversa (nao a luta) e por isso
pode conferir: os passos sem falhas, os resumos do estado iguais nos dois lados e o resultado que cada lado calculou."""
import tune
import asyncio
import logging
import secrets
import struct
import time

import decisao
import regras
from comandos import Reader
from decisao import CHANGE, REMATCH, Vote
from rede import CHUNK

log = logging.getLogger('salas')
HELLO, PING, PONG, READY, REGION, GO, PAD, HASH, BYE, RESULT, FIGHT, RESUME, SPADS, VOTE, BOARD, DECIDE, PEER, PADS, SAY = 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 64
CLIENT = {HELLO: 64, PING: 8, PONG: 8, READY: 0, REGION: 0x4100, GO: 0, PAD: 12, HASH: 8, BYE: 0, RESULT: 28, FIGHT: 8, RESUME: 8, VOTE: decisao.VOTE.size, PEER: 20, PADS: 5 + 9 * 32}
RESULT_F = struct.Struct('<IIIffhhbBh')       # passo, passos da luta, resumo, vida 1P e 2P, personagens, vencedor, tipo, cenario
PAD_HEAD = bytes((PAD, 12, 0, 0))             # (um controle inteiro: 12 bytes)
SILENT_S = 20
NONE_PAD = b'\0\0\0\0\x80\x80\x80\x80'
BATCH = 8


def frame(kind, data=b''):
    return bytes((kind,)) + len(data).to_bytes(3, 'little') + data


def pack(first, pads):
    """PADS: o primeiro passo, quantos, e de cada um so o que mudou desde o anterior da mesma mensagem."""
    out, last = bytearray(struct.pack('<IB', first, len(pads))), None
    for p in pads:
        out += b'\0' if p == last else b'\1' + p
        last = p
    return bytes(out)


def unpack(p):
    """-> (primeiro passo, os controles), ou ValueError."""
    if len(p) < 5:
        raise ValueError('controles invalidos')
    at, last, pads, size = 5, None, [], len(p)
    for _ in range(p[4]):
        if at >= size or p[at] > 1:
            raise ValueError('controles invalidos')
        if p[at]:
            last = p[at + 1:at + 9]
            at += 8
        at += 1
        if last is None or at > size:
            raise ValueError('controles invalidos')
        pads.append(last)
    if at != size:
        raise ValueError('controles invalidos')
    return int.from_bytes(p[:4], 'little'), pads


class Match:
    """kind: C sala, Q quick match, R ranqueada, L desafio no lobby, K king of the hill, E caca as esferas"""
    def __init__(self, server, kind, players, delay=0, private=False, where=None, title='', rules=0, stake=0):
        self.s, self.kind, self.players, self.private, self.where, self.title = server, kind, players, private, where, title
        self.mid, self.tokens = secrets.token_hex(4).upper(), [secrets.token_hex(8), secrets.token_hex(8)]
        server.bank.note_match(self.mid, players[0].pid, players[1].pid)
        self.rules, self.stake, self.score = rules, stake, [0, 0]
        self.need = 1 + regras.part(rules, 'vitorias') if kind == 'L' else 1   # (as vitorias que decidem o confronto)
        self.one_fight = kind in 'RLKE'                           # (conta uma luta por vez: quem sai no meio perde)
        self.votes = True                                         # (depois de cada luta, o menu dos dois)
        self.once = kind in 'KE'                                  # (uma luta so: o menu tem as saidas, sem revanche)
        self.vote, self.rematches, self.fighting, self.choices, self.decided = None, 0, True, None, b''
        self.delay, self.conn = delay, [None, None]
        self.start = asyncio.Event()                              # (os dois entraram, ou acabou antes)
        self.over, self.closed, self.begun, self.opened = False, False, False, 0
        self.moved = [time.monotonic()] * 2                       # (quando cada lado mandou o ultimo controle)
        self.got, self.pads = [0, 0], [[], []]                    # (os controles que o outro lado ainda nao mandou)
        self.straight = [0, 0]                                    # (controles que vieram juntos: so os manda assim quem esta na ligacao direta)
        self.packs, self.heard = [False, False], [time.monotonic()] * 2   # (quem entende PADS; quando cada conexao falou)
        self.hashes, self.results, self.settled = [{}, {}], [[], []], 0
        self.final = None                                         # (vencedor, motivo) da ultima luta
        self.chars, self.fight_at, self.born = [-1, -1], 0, time.monotonic()
        self.away, self.away_total, self.tasks = [0, 0], [0, 0], [None, None]
        self.chunks, self.spec_n, self.spec_prev, self.spec_buf = [], 0, [NONE_PAD, NONE_PAD], bytearray()
        self.hello, self.watchers, self.ended = b'', set(), 0
        self.readers, self.read_n, self.caught = [Reader(), Reader()], 0, -1   # (comandos.py: o que cada lado aperta nesta luta)
        self.looks = [server.bank.shop.look(p.pid) for p in players]   # (o traje e a aura de cada conta: daqui, nunca do que um jogo diz)
        self.magics = [server.bank.shop.magic(p.pid) for p in players]  # (a cor das magias de cada um)
        self.skins = [server.bank.shop.skins(p.pid) for p in players]  # (os trajes que cada conta tem: os dois jogos trocam por eles na escolha)
        # (dos pacotes que so tem em parte, para quais lutadores)
        self.some = ''.join('OWN %d %d %x\n' % (i, *x) for i, p in enumerate(players) for x in server.bank.shop.some(p.pid)) + ('LOOK %d %d\n' % (self.looks[0][0], self.looks[1][0]) if max(s for s, _ in self.looks) > 15 else '')
        self.suits = ''.join('SUIT %d %s\n' % (i, s) for i, p in enumerate(players) for s in [server.bank.shop.suits_line(p.pid)] if s)     # (o de cada lutador)
        self.tune = tune.line(server.control) if all(tune.knows(p.version) for p in players) else ''     # (as regras do server)
        server.matches[self.mid] = self
        for p in players:
            p.match = self
        asyncio.get_running_loop().call_later(server.cfg['partida']['preparar_s'], self.no_show)

    def champion(self):
        """Quem ganhou o confronto (-1 empate); so com self.final."""
        a, b = self.score
        return self.final[0] if self.need < 2 or a == b else int(b > a)

    def more(self):
        return self.need > 1 and max(self.score) < self.need

    def names(self):
        return [p.name for p in self.players]

    def seconds(self):
        return int(time.monotonic() - self.fight_at) if self.fight_at else 0

    def no_show(self):
        if not self.start.is_set():
            absent = [i for i in (0, 1) if not self.conn[i]]
            self.finish(absent[0] if len(absent) == 1 else -1, 'ausente')

    def flags(self):
        # (8: este servidor passa PEER, o endereco de um jogo para o outro: os controles vao tambem direto, por UDP)
        # (dos bits 8 em diante, 4 para cada um: traje e aura do primeiro, traje e aura do segundo; jogos antigos nao olham)
        (s0, a0), (s1, a1) = [(s if s < 16 else 0, a) for s, a in self.looks]      # (um traje depois do 15 nao cabe: LOOK o diz)
        # (16: o dono pode dizer HELLO de novo antes do comeco, com um atraso menor: o que mediu na ligacao direta)
        # (32: aceita PADS, varios controles numa mensagem; so os recebe quem ja mandou um, mesmo vazio)
        # (64: a apresentacao dos lutadores pode ser pulada quando os dois pedem; so se os dois jogos sao novos o bastante)
        nova = lambda p: tuple(int(x) for x in p.version.split('.') if x.isdigit()) > tuple(self.s.cfg.get('pular_depois_de', (1, 9, 4)))
        return self.one_fight | (self.kind == 'R') << 1 | self.votes << 2 | 8 | 16 | 32 | all(map(nova, self.players)) << 6 | (self.kind == 'Q') << 7 | (s0 | a0 << 4 | s1 << 8 | a1 << 12) << 8

    def line_go(self, side):
        o = self.players[1 - side]
        return 'GO %d %s %s %d %d %s|%s\n' % (side, self.mid, self.tokens[side], self.delay, self.flags(), o.pid, o.name)

    # ---- os dois lados
    async def run(self, side, conn):
        """A conexao de um lado, do inicio (ou da volta) ate cair ou acabar. O cliente ja respondeu READY.
        False: a partida nem comecou."""
        if self.over:
            return False
        old, self.conn[side] = self.conn[side], conn
        self.heard[side] = time.monotonic()
        if old:
            old.close()
        if not self.start.is_set():
            if self.conn[1 - side]:
                self.start.set()
            await self.start.wait()
            if self.over:
                return False
        elif self.away[side]:
            self.back(side)
        self.heard[side] = time.monotonic()
        conn.write(b'SKINS %d %d\nMAGIC %d %d\n%bSTART\n' % (*self.skins, *self.magics, (self.some + self.suits + ('RULES %x\n' % self.rules if self.rules else '') + self.tune).encode()))
        if self.need > 1:
            conn.write(self.score_line())
        if self.decided:                                          # (pode nao ter chegado)
            conn.write(self.decided)
        await conn.drain()
        bye = False
        try:
            buf = b''
            while not bye:
                data = await conn.r.read(CHUNK)                   # (quem se cala: watch_over a fecha. Um prazo por leitura custava um quarto do servidor)
                if not data:
                    break
                self.heard[side] = time.monotonic()
                buf = buf + data if buf else data
                at, out = 0, bytearray()
                while len(buf) - at >= 4:
                    if buf.startswith(PAD_HEAD, at) and len(buf) - at >= 16:
                        end = self.take(side, buf, at)
                        out += buf[at:end]
                        at = end
                        continue
                    kind, n = buf[at], int.from_bytes(buf[at + 1:at + 4], 'little')
                    if kind not in CLIENT or n > CLIENT[kind]:
                        raise ValueError('mensagem invalida')
                    if len(buf) - at - 4 < n:
                        break
                    if kind == BYE:
                        bye = True
                        break
                    if kind == PADS:
                        out += self.take_packed(side, buf[at:at + 4 + n])
                    elif self.see(side, kind, buf[at + 4:at + 4 + n]):
                        out += buf[at:at + 4 + n]
                        if kind == HELLO and side == 1 and n >= 12 and out[-n + 8] & 0xB0 == 0x30:
                            out[-n + 8] &= 0x4F                   # (as regras 3, da 1.8, tiravam as transformacoes: sem elas, os dois jogos usam as do disco)
                    at += 4 + n
                    if self.over:
                        break
                buf = buf[at:]
                other = self.conn[1 - side]
                if other and out:
                    other.write(bytes(out))
                    if other.backlog() > 1 << 20:
                        other.close()
                if self.over:
                    break
                if time.monotonic() - self.born > 60 * self.s.cfg['partida']['max_min']:
                    self.finish(-1, 'tempo')
        except (OSError, ValueError, asyncio.TimeoutError, asyncio.IncompleteReadError):
            pass
        if self.conn[side] is conn:
            self.conn[side] = None
            self.dropped(side, bye)
        return True

    def take(self, side, buf, at):
        """Os controles seguidos que ha em buf desde at, todos de uma vez (quase tudo o que passa aqui) -> onde acabam."""
        was = got = self.got[side]
        mine, size = self.pads[side], len(buf)
        while size - at >= 16 and buf.startswith(PAD_HEAD, at):
            n = int.from_bytes(buf[at + 4:at + 8], 'little')
            if n == got:
                mine.append(buf[at + 8:at + 16])
                got += 1
            elif n > got:
                raise ValueError('faltou um passo')
            at += 16
        self.came(side, was, got)
        return at

    def take_packed(self, side, raw):
        """Uma mensagem PADS -> o que vai para o outro: ela mesma, ou um a um se o jogo dele e de antes."""
        self.packs[side] = True
        first, pads = unpack(raw[4:])
        was = self.got[side]
        if first > was and pads:
            raise ValueError('faltou um passo')
        self.pads[side] += pads[was - first:]
        if len(pads) > 1:
            self.straight[side] += len(pads)
        self.came(side, was, max(was, first + len(pads)))
        if self.packs[1 - side]:
            return raw
        return b''.join(PAD_HEAD + (first + i).to_bytes(4, 'little') + p for i, p in enumerate(pads))

    def came(self, side, was, got):
        if got != was:
            self.got[side] = got
            self.moved[side] = time.monotonic()
            if self.pads[1 - side]:
                self.record()
            if not was and self.got[1 - side]:
                self.begun, self.opened = True, time.monotonic()
                self.moved = [self.opened] * 2
                log.info('partida %s comecou: %s x %s (%s, atraso %d)', self.mid, *self.names(), self.kind, self.delay)

    def see(self, side, kind, p):
        """Confere uma mensagem; False: nao vai para o outro lado."""
        if kind == PAD:                                           # (os inteiros: take)
            raise ValueError('controle invalido')
        elif kind == HASH and len(p) == 8:
            step, h = struct.unpack('<II', p)
            mine, its = self.hashes[side], self.hashes[1 - side]
            mine[step] = h
            if len(mine) > 32:
                del mine[min(mine)]
            if side == 0:
                self.spec_chunk(frame(HASH, p))
            if its.get(step, h) != h:
                self.diverged()
        elif kind == FIGHT and len(p) == 8:
            step, *chars = struct.unpack('<Ihh', p)
            if side == 0 or not self.fight_at:
                if not self.fight_at:
                    # (o passo e o do jogo: dali em diante o L2 nao sai mais dele. Um jogo alterado nao o empurra para longe)
                    first = min(step, max(self.got) + 1) + 2
                    self.readers = [Reader(first), Reader(first)]
                self.chars, self.fight_at = chars, time.monotonic()
                self.s.touched(self)
        elif kind == RESULT:
            self.result(side, p)
            return False
        elif kind == VOTE:
            self.hear(side, p)
            return False
        elif kind == HELLO:
            if self.begun:                                        # (o atraso nao muda no meio)
                return False
            if side == 0:
                self.hello = p
                if len(p) >= 12 and 1 <= (d := int.from_bytes(p[8:12], 'little')) < self.delay:
                    self.delay = d
        elif kind in (REGION, GO) and side == 0:
            if self.begun or len(self.chunks) > 32:
                raise ValueError('estado fora de hora')
            self.spec_chunk(frame(kind, p))
        elif kind in (REGION, GO):
            raise ValueError('so quem criou a sala manda o estado')
        return True

    def result(self, side, p):
        if len(p) != RESULT_F.size:
            raise ValueError('resultado invalido')
        step, steps, _, _, _, _, _, winner, _, _ = RESULT_F.unpack(p)
        if self.results[side] and self.results[side][-1] == p:    # (dito de novo, depois de uma queda)
            return
        # (um resultado por luta: outro so depois de os dois decidirem lutar de novo)
        early = (self.one_fight or self.votes) and (not self.fighting or len(self.results[side]) > self.settled)
        if step > self.got[side] + 1 or not 0 < steps <= step or winner not in (-1, 0, 1) or early:
            raise ValueError('resultado impossivel')
        self.results[side].append(p)
        self.readers[side].end = step                             # (acabou para ele: agora o L2 pode passar)
        k = self.settled
        if len(self.results[1 - side]) <= k or len(self.results[side]) <= k:
            return
        if self.results[0][k] != self.results[1][k]:
            log.warning('partida %s: os dois lados contam resultados diferentes', self.mid)
            return self.diverged()
        self.settle(RESULT_F.unpack(p), 'luta')

    def settle(self, r, reason, left=-1):
        _, steps, _, _, _, c0, c1, winner, _, _ = r
        k, self.settled = self.settled, self.settled + 1
        self.final = (winner, reason)
        if self.need > 1:
            if winner >= 0:
                self.score[winner] += 1
            self.tell(SAY, self.score_line()[4:])
        self.s.record(self, k, winner, reason, (c0, c1), steps, left)
        self.s.watch.keep(self, k, self.readers)
        self.readers = [Reader(), Reader()]
        self.fight_at, self.fighting = 0, not (self.one_fight or self.votes)
        self.s.touched(self)
        if self.votes and left < 0 and not self.over:
            self.open_vote(k)

    def score_line(self):
        return frame(SAY, b'SET %d %d %d' % (*self.score, self.need))

    # ---- o menu depois da luta (decisao.py)
    def open_vote(self, k):
        c = self.s.cfg['revanche']
        limit = 0 if self.once else c['ranqueada' if self.kind == 'R' else 'casual']
        self.vote = Vote(k, limit if limit < 0 else max(0, limit - self.rematches), c, more=self.more(), once=self.once, keeps=self.final[0] if self.kind == 'R' else -1)
        log.info('partida %s: menu %08X depois da luta %d', self.mid, self.vote.id, k + 1)
        self.tell_board()
        asyncio.ensure_future(self.ballot(self.vote))

    def tell_board(self):
        for side, conn in enumerate(self.conn):
            if conn:
                conn.write(frame(BOARD, self.vote.board(side)))
        self.spec_chunk(frame(BOARD, self.vote.board()))

    def points(self, out):
        """O que a luta ranqueada mudou, para o menu de depois dela: pontos, o que veio de bonus, e a colocacao em que cada um esta."""
        need = self.s.cfg['rating']['colocacao']
        self.tell(SAY, b'PTS %d %d %d %d %d %d %d' % (*(after - before if before >= 0 else 0 for before, after, *_ in out), *(o[3] for o in out),
                                                      *(0 if o[0] >= 0 else min(o[2], need) for o in out), need))

    def tell(self, kind, data):
        """Aos dois e a quem assiste."""
        for conn in self.conn:
            if conn:
                conn.write(frame(kind, data))
        self.spec_chunk(frame(kind, data))

    def hear(self, side, p):
        if len(p) != decisao.VOTE.size:
            raise ValueError('escolha invalida')
        if self.vote and not self.over and self.vote.hear(side, p):
            if self.vote.due() is not None:
                self.decide()
            else:
                self.tell_board()

    async def ballot(self, vote):
        """O prazo de uma votacao, dito aos dois a cada segundo."""
        while True:
            await asyncio.sleep(1)
            if self.over or self.vote is not vote:
                return
            if vote.due() is not None:
                self.decide()
                return
            self.tell_board()

    def decide(self):
        """Uma vez por votacao. Vale no mesmo passo dos dois jogos: um que nenhum deles pode ja ter passado (cada um so
        anda ate o atraso alem do ultimo controle do outro que ja saiu daqui)."""
        v, self.vote = self.vote, None
        self.choices = v.choices()
        log.info('partida %s: menu %08X: %s e %s: %s', self.mid, v.id, *(decisao.NAMES[c] if c < 4 else 'nada' for c in self.choices), decisao.NAMES[v.flow])
        if v.flow in (REMATCH, CHANGE):
            self.rematches += 1
            if self.need > 1 and not self.more():                 # (outro confronto)
                self.score = [0, 0]
                self.tell(SAY, self.score_line()[4:])
            self.fighting, self.opened = True, time.monotonic()
            self.hashes = [{}, {}]
        data = v.decision(max(self.got) + self.delay + 2 + decisao.SHOW)
        self.decided = frame(DECIDE, data)
        self.tell(DECIDE, data)

    def watch_over(self, now):
        """Um jogo que continua conectado mas parou de mandar controles prende o outro: e como se tivesse caido. E uma
        ranqueada nao fica para sempre na escolha dos lutadores."""
        c = self.s.cfg['partida']
        for conn, t in zip(self.conn, self.heard):
            if conn and self.start.is_set() and now - t > SILENT_S:
                conn.abort()
        if self.over or not self.begun or any(self.away):
            return
        still = [now - t > c['parado_s'] for t in self.moved]
        if any(still):
            # (os dois esperam um pelo outro: o que deve controles e o que mandou menos)
            a, b = self.got
            self.finish(-1 if a == b else int(b < a), 'parado' if a == b else 'saiu')
        # (a escolha que demora nao derruba a partida: o jogo confirma o que esta embaixo do cursor)

    def diverged(self):
        if self.fight_at:
            self.s.watch.split(self, self.settled, self.readers)
        if self.fighting:
            self.s.watch.parted(self, self.settled)
        if self.kind == 'R' and self.fighting:
            bank, pids = self.s.bank, [p.pid for p in self.players]
            had = [bank.disputes(p) for p in pids]
            for i in (0, 1):
                bank.dispute(pids[i], self.mid, pids[1 - i])
            # (nao da para saber qual dos dois mentiu; quem ja vem de outra disputa com outro rival paga por esta)
            if had[0] != had[1]:
                bank.charge(pids[int(had[1] > had[0])])
        self.finish(-1, 'divergiu')

    # ---- quedas
    def dropped(self, side, bye):
        if self.over:
            return
        # (a luta ja esta decidida: nada a esperar, e nenhuma revanche comeca sozinha)
        if bye or not self.fighting or not self.begun or not self.start.is_set():
            self.finish(side, 'saiu')
            return
        left = self.s.cfg['partida']['ausencia_total_s'] - self.away_total[side]
        self.away[side] = time.monotonic()
        self.tasks[side] = asyncio.ensure_future(self.absent(side, min(left, self.s.cfg['partida']['reconectar_s'])))

    async def absent(self, side, seconds):
        log.info('partida %s: %s caiu, %d s para voltar', self.mid, self.players[side].name, seconds)
        end = time.monotonic() + seconds
        while (left := end - time.monotonic()) > 0:
            self.say(1 - side, 'AWAY %d' % (left + .99))
            await asyncio.sleep(min(1, left))
        self.tasks[side] = None
        o = self.away[1 - side]
        # (os dois cairam juntos: foi a rede ou o servidor, ninguem perde por isso)
        self.finish(-1 if o and abs(o - self.away[side]) < 8 else side, 'queda' if o else 'saiu')

    def back(self, side):
        self.away_total[side] += time.monotonic() - self.away[side]
        self.moved = [time.monotonic()] * 2
        self.away[side] = 0
        if self.tasks[side]:
            self.tasks[side].cancel()
            self.tasks[side] = None
        log.info('partida %s: %s voltou', self.mid, self.players[side].name)
        self.say(1 - side, 'BACK')

    def say(self, side, text):
        if self.conn[side]:
            self.conn[side].write(frame(SAY, text.encode()))

    def finish(self, left, reason):
        """O fim. left: quem saiu (-1: ninguem, ou os dois)."""
        if self.over:
            return
        self.over = True
        begun = self.begun
        self.vote = None
        if self.fighting:
            k = self.settled
            if reason == 'saiu' and begun and self.one_fight:
                # (o lado que ficou pode ja ter contado a luta: se diz que perdeu, vale)
                r = self.results[1 - left][k:]
                r = RESULT_F.unpack(r[0]) if r else None
                if r and r[7] != 1 - left:
                    self.settle(r, 'luta')
                else:
                    self.settle((0, r[1] if r else self.got[1 - left], 0, 0, 0, *self.chars, 1 - left, 0, 0), 'abandono', left)
            elif self.kind == 'R' and left >= 0 and not begun:
                self.s.bank.dodge(self.players[left].pid, self.mid, self.players[1 - left].pid)
            elif self.kind == 'R' and begun:
                self.s.bank.void(self.mid, k, [p.pid for p in self.players], reason, min(self.got))
        for i in (0, 1):
            if self.tasks[i]:
                self.tasks[i].cancel()
            if i != left and self.start.is_set():
                self.say(i, 'END %s' % reason)
            if self.conn[i] and self.start.is_set():
                asyncio.get_running_loop().call_later(.5, self.conn[i].close)
        self.ended = time.monotonic()
        self.flush()
        self.start.set()
        self.s.ended(self, left, reason)
        log.info('partida %s acabou: %s%s', self.mid, reason, ', vencedor ' + self.players[self.final[0]].name if self.final and self.final[0] >= 0 else '')
        if begun:                                                 # (quantas lutas dependem do ping do servidor)
            log.info('partida %s: ligacao direta em %d%% dos passos, atraso %d', self.mid, min(100, 100 * sum(self.straight) // max(1, sum(self.got))), self.delay)

    # ---- espectadores: os controles dos dois, passo a passo, so o que mudou
    def spec_chunk(self, data):
        self.chunks.append((time.monotonic(), data))

    def record(self):
        """Os passos de que ja ha os dois controles."""
        (one, two), (pa, pb), most = self.pads, self.spec_prev, self.s.cfg['espectadores']['max_passos']
        n, reading, banned = min(len(one), len(two)), self.fight_at, self.s.watch.banned
        for a, b in zip(one[:n], two[:n]):
            flags = (a != pa) | (b != pb) << 1
            if flags and reading:
                for i, p in ((0, a), (1, b)):
                    if flags >> i & 1 and self.readers[i].pad(self.read_n, p, banned):
                        self.used(i, banned)
            self.read_n += 1
            if self.spec_n >= most:
                pa, pb = a, b
                continue
            self.spec_buf.append(flags)
            if flags & 1:
                self.spec_buf += a
            if flags & 2:
                self.spec_buf += b
            pa, pb = a, b
            self.spec_n += 1
            if self.spec_n % BATCH == 0:
                self.flush()
        self.spec_prev = [pa, pb]
        del one[:n], two[:n]

    def used(self, side, banned):
        """Um botao proibido, durante a luta. Se a regra acaba com a luta, e fora daqui: a leitura termina antes."""
        w = self.s.watch
        if w.action != 'avisa' and self.caught < 0 and (self.readers[side].uses(banned) >= w.times or banned & 1 and self.readers[side].l2):
            self.caught = side
            asyncio.get_running_loop().call_soon(self.stop, side)

    def stop(self, side):
        if self.over or not self.fighting:
            return
        log.info('partida %s: %s usou um botao proibido', self.mid, self.players[side].name)
        if self.s.watch.action == 'perde':
            self.votes, self.one_fight = False, True              # (sem o menu de revanche: a partida acaba aqui)
            self.settle((0, max(1, self.readers[side].step), 0, 0, 0, *self.chars, 1 - side, 0, 0), 'comando')
        else:
            self.s.watch.keep(self, self.settled, self.readers)
        self.finish(-1, 'comando')

    def flush(self):
        n = self.spec_n % BATCH or BATCH
        if self.spec_buf:
            self.spec_chunk(frame(SPADS, struct.pack('<IB', self.spec_n - n, n) + self.spec_buf))
            self.spec_buf.clear()

    def watchable(self, lobby=None):
        """lobby: o de quem quer assistir; as lutas de um lobby privado sao so dele, as de uma estacao privada de ninguem."""
        e = self.s.cfg['espectadores']
        hidden = self.private and not (self.kind in 'LK' and self.where[0] is lobby and not self.where[1].private)
        return not self.over and self.begun and not hidden and self.spec_n < e['max_passos'] and (self.kind != 'R' or e['ranqueada'])

    async def show(self, conn, who):
        """Manda a partida a um espectador, desde o inicio: o jogo dele alcanca os outros dois. Dele nada e aceito."""
        late = self.s.cfg['espectadores']['atraso_ranqueada_s'] if self.kind == 'R' else 0
        self.watchers.add(who)
        self.s.touched(self)
        try:
            conn.write(frame(HELLO, self.hello))
            buf = b''
            while READY not in buf[:1]:                           # (o jogo dele chegou ao ponto de receber o estado)
                data = await asyncio.wait_for(conn.r.read(CHUNK), 30)
                if not data:
                    return
                buf += data
                while len(buf) >= 4 and buf[0] != READY:
                    n = int.from_bytes(buf[1:4], 'little')
                    if n > 64 or buf[0] == BYE:
                        return
                    if len(buf) < 4 + n:
                        break
                    buf = buf[4 + n:]
            gone = asyncio.ensure_future(self.drain_input(conn))
            at, told = 0, 0
            try:
                while not gone.done():
                    now, out = time.monotonic(), []
                    size = 0
                    while at < len(self.chunks) and self.chunks[at][0] + late <= now and size < CHUNK:
                        out.append(self.chunks[at][1])
                        size += len(out[-1])
                        at += 1
                    if now - told > 1:
                        told = now
                        out.append(frame(SAY, b'SPEC %d %d' % (len(self.watchers), self.spec_n)))
                    if out:
                        conn.write(b''.join(out))
                        await asyncio.wait_for(conn.drain(), SILENT_S)
                    elif at == len(self.chunks) and (self.over or self.spec_n >= self.s.cfg['espectadores']['max_passos']):
                        conn.write(frame(SAY, b'END fim'))
                        await conn.drain()
                        await asyncio.sleep(.5)
                        return
                    if size < CHUNK:
                        await asyncio.sleep(.1)
            finally:
                gone.cancel()
        finally:
            self.watchers.discard(who)
            self.s.touched(self)

    async def drain_input(self, conn):
        """O que um espectador manda e jogado fora; so a saida dele conta."""
        while data := await asyncio.wait_for(conn.r.read(CHUNK), SILENT_S):
            if len(data) >= 4 and data[-4] == BYE:
                return
