"""A leitura dos comandos: o que cada lado apertou durante uma luta online, tirado dos controles que passam por aqui.
Nao muda a luta. Conta os botoes e procura o que uma pessoa com o jogo certo nao faz:
  l2        o L2, o Aura Burst, durante a luta: o jogo certo nunca o manda do comeco ao fim de uma, entao um so ja e de jogo alterado
            (antes e depois da luta ele passa: a pessoa pode apertar a toa, e isso nao conta)
  botao     outro botao proibido pelo dono
  turbo     o mesmo botao 40 vezes seguidas, mais de 20 vezes por segundo
  macro     uma sequencia de 12 toques repetida com os mesmos intervalos, no quadro exato, cinco vezes
  alterado  SELECT, que o jogo certo nunca manda a outro jogador, ou botoes que nao existem
  suspeito  os dois jogos viraram lutas diferentes logo depois de so um lado usar um botao proibido
  regras    um jogo com outras regras (vida, capsulas, palco, Aura Burst) vira uma luta diferente da do rival: conta quando
            acontece com RIVALS rivais diferentes e mais vezes do que as lutas que chegaram ao fim
Com um botao proibido, o dono escolhe: so avisar, anular a luta ou dar a derrota. E o castigo: cada luta com alguma dessas
coisas conta uma vez, e a lista de banimento (LIST, que o dono muda no Painel) diz o que cada uma vale: 'sempre' bane sem prazo, 'ban'
bane na primeira vez, com prazo, o dobro do anterior, 'aviso' manda antes as cartas de aviso, 'nao' so anota."""
import asyncio
import collections
import json
import logging

DAY = 86400
BUTTONS = ['L2', 'R2', 'L1', 'R1', 'TRIANGULO', 'CIRCULO', 'X', 'QUADRADO', 'SELECT', 'L3', 'R3', 'START', 'CIMA', 'DIREITA', 'BAIXO', 'ESQUERDA']
CAN = BUTTONS[:8] + BUTTONS[9:11]                                 # (os que o dono pode proibir)
SAY = {'l2': 'USOU O L2, QUE E PROIBIDO', 'botao': 'BOTAO PROIBIDO', 'turbo': 'CONTROLE TURBO', 'macro': 'COMANDOS GRAVADOS', 'alterado': 'JOGO ALTERADO', 'suspeito': 'JOGO ALTERADO', 'regras': 'JOGO FORA DAS REGRAS'}
# a lista de banimento: o que e, como o dono le, e o que vale de fabrica. (as capsulas e o resto das regras quem confere e o jogo do rival: num jogo alterado
# a luta fica diferente nos dois, e e isso que chega aqui)
LIST = {'l2': ('L2 (Aura Burst)', 'Um uso durante a luta já conta.', 'ban'),
        'alterado': ('Jogo alterado', 'Mandou um botão que o jogo certo nunca manda.', 'ban'),
        'regras': ('Fora das regras', 'Mecha Freeza ou Meta Cooler na ranqueada, cápsula de vida, vida a mais, palco proibido. Na versão nova, depois de 3 rivais diferentes.', 'ban'),
        'suspeito': ('Luta que divergiu', 'Os jogos se separaram logo depois de um botão proibido.', 'aviso'),
        'macro': ('Comandos gravados', 'A mesma sequência, no quadro exato, 5 vezes.', 'aviso'),
        'turbo': ('Controle turbo', 'Mais de 20 toques por segundo, 40 vezes seguidas.', 'aviso'),
        'botao': ('Outros botões proibidos', 'Os que você marcou em Botões proibidos.', 'aviso')}
MODES = ('sempre', 'ban', 'aviso', 'nao')
ACTIONS = ('avisa', 'anula', 'perde')
RULES = {'botoes': ['L2'], 'acao': 'avisa', 'vezes': 3, 'castigo': True, 'avisos': 1, 'minutos': 30}            # (minutos: o primeiro banimento)
FAST, FAST_N = 3, 40                                              # (passos entre dois toques; 60 passos por segundo)
SEQ, SEQ_N = 12, 5
KEEP_S, MOST_MIN = 30 * DAY, 30 * 1440
RIVALS, RULES_S = 3, 7 * DAY
RULES_AFTER = (1, 9, 4)                                           # ('regras' so conta em jogos DEPOIS desta versao: nos de antes a luta se separava por defeito)
SCHEMA = """
CREATE TABLE IF NOT EXISTS inputs(match TEXT, fight INT, player TEXT, other TEXT, at INT, steps INT, presses INT, counts TEXT, bad TEXT, PRIMARY KEY(match, fight, player));
CREATE INDEX IF NOT EXISTS inputs_at ON inputs(at);
"""
log = logging.getLogger('salas')


def lasts(minutes):
    """30 minutos, 1 hora, 2 dias e 16 horas..."""
    d, h, m = minutes // 1440, minutes // 60 % 24, minutes % 60
    return ' e '.join('%d %s%s' % (n, w, '' if n == 1 else 's') for n, w in ((d, 'dia'), (h, 'hora'), (m, 'minuto')) if n)


class Reader:
    """Um lado, numa luta."""
    __slots__ = ('step', 'was', 'counts', 'since', 'run', 'turbo', 'seq', 'last', 'seen', 'macro', 'free', 'odd', 'banned_at', 'suspect', 'start', 'end', 'l2')

    def __init__(self, start=0):
        self.start, self.end, self.l2 = start, 1 << 40, 0         # (os passos em que a luta comeca e, dito por este lado, acaba)
        self.step = self.was = self.last = self.odd = self.free = self.turbo = self.macro = self.suspect = 0
        self.counts, self.since, self.run = [0] * 16, [-99] * 16, [0] * 16
        self.seq, self.seen, self.banned_at = collections.deque(maxlen=SEQ), {}, -1 << 30

    def pad(self, step, p, banned):
        """Um controle diferente do anterior, no passo dado. -> os botoes proibidos que desceram agora"""
        now = int.from_bytes(p[:4], 'little')
        down, self.was, self.step = now & ~self.was, now, step
        if not down:
            return 0
        if down & 0xFFFF0100:
            self.odd += 1
        for b in range(16):
            if not down >> b & 1:
                continue
            self.counts[b] += 1
            self.run[b] = self.run[b] + 1 if step - self.since[b] <= FAST else 0
            self.since[b] = step
            if self.run[b] == FAST_N:
                self.turbo += 1
                self.run[b] = 0
        self.seq.append((down & 0xFFFF, step - self.last))
        self.last = step
        if len(self.seq) == SEQ and step >= self.free and len({d for d, _ in self.seq}) > 2:
            (first, _), *rest = self.seq                          # (o intervalo antes do primeiro toque nao faz parte)
            k = hash((first, *rest))
            n = self.seen[k] = self.seen.get(k, 0) + 1
            if n > 1:
                self.free = step + 1 + sum(t for _, t in rest)    # (a mesma sequencia so conta de novo inteira)
            if n == SEQ_N:
                self.macro += 1
            if len(self.seen) > 6000:
                self.seen.clear()
        if down & 1 and self.start <= step < self.end:
            self.l2 += 1
        else:
            down &= ~1                                            # (fora da luta o L2 nao faz nada, e o jogo certo o deixa passar)
        if hit := down & banned:
            self.banned_at = step
        return hit

    def uses(self, banned):
        return sum(self.l2 if not b else n for b, n in enumerate(self.counts) if banned >> b & 1)

    def bad(self, banned, times):
        """{o que ha de errado: quantas vezes}"""
        n = self.uses(banned & ~1)
        return {k: v for k, v in (('l2', self.l2 if banned & 1 else 0), ('botao', n if n >= times else 0), ('turbo', self.turbo), ('macro', self.macro), ('alterado', self.odd), ('suspeito', self.suspect)) if v}


class Watch:
    """As regras do dono, o registro das lutas e o castigo."""
    def __init__(self, server):
        self.s, self.b = server, server.bank
        self.b.db.executescript(SCHEMA)
        self.renew()

    def renew(self):
        r = {**RULES, **self.s.control.get('commands', {})}
        self.buttons, self.action, self.times = [b for b in r['botoes'] if b in CAN], r['acao'], r['vezes']
        self.punishes, self.warnings, self.minutes = r['castigo'], r['avisos'], r['minutos']
        self.banned = sum(1 << BUTTONS.index(b) for b in self.buttons)
        mine = self.s.control.get('banlist', {})
        self.list = {k: mine[k] if mine.get(k) in MODES else v[2] for k, v in LIST.items()}

    def rule(self):
        """O que quem entra num lobby le."""
        says = []
        if self.buttons and self.action != 'avisa':
            says.append('PROIBIDO NAS LUTAS: %s. %s.' % (', '.join(self.buttons), 'QUEM USAR PERDE' if self.action == 'perde' else 'ANULA A LUTA'))
        if self.punishes:
            once = [n for k, n in (('l2', 'USAR O L2'), ('alterado', 'JOGO ALTERADO'), ('regras', 'CAPSULA PROIBIDA')) if self.list[k] in ('sempre', 'ban') and (k != 'l2' or self.banned & 1)]
            if once:
                says.append('DA BANIMENTO NA HORA: %s.' % ', '.join(once))
        return ' '.join(says)

    def worst(self, bad):
        """Do que ha de errado numa luta, o que a lista castiga mais. None: nada."""
        kinds = [k for k in bad if self.list.get(k, 'aviso') != 'nao']
        return min(kinds, key=lambda k: MODES.index(self.list.get(k, 'aviso')), default=None)

    def keep(self, m, k, readers):
        """O fim de uma luta: guarda o que cada lado apertou, avisa o dono e castiga."""
        pids = [p.pid for p in m.players]
        for i, r in enumerate(readers):
            bad = r.bad(self.banned, self.times)
            if not bad and not any(r.counts):
                continue
            if not self.b.run('INSERT OR IGNORE INTO inputs VALUES(?,?,?,?,?,?,?,?,?)', m.mid, k, pids[i], pids[1 - i], self.b.now(), r.step, sum(r.counts), json.dumps(r.counts),
                              json.dumps(bad)).rowcount:
                continue
            for kind in bad:
                self.b.flag(pids[i], kind, m.mid, pids[1 - i])
            if self.punishes and (kind := self.worst(bad)):       # (daqui a pouco: a luta ainda esta sendo encerrada)
                asyncio.get_running_loop().call_later(1, self.punish, pids[i], kind)

    def parted(self, m, k):
        """Os jogos de uma luta viraram lutas diferentes. Uma vez pode ser defeito ou o rival; sempre, e o jogo da pessoa."""
        if any(tuple(int(x) for x in p.version.split('.') if x.isdigit()) <= RULES_AFTER for p in m.players):
            return
        pids = [p.pid for p in m.players]
        for i, pid in enumerate(pids):
            self.b.flag(pid, 'fora', m.mid, pids[1 - i])
            since = max(self.b.now() - RULES_S, self.s.control.mark(pid)['clean'])
            n = self.b.one("SELECT COUNT(DISTINCT other) n, COUNT(*) FROM flags WHERE player=? AND kind='fora' AND at>=?", pid, since)
            ended = self.b.one("SELECT COUNT(*) FROM matches WHERE (p0=? OR p1=?) AND reason='luta' AND at>=?", pid, pid, since)[0]
            if n[0] < RIVALS or n[1] <= ended:
                continue
            row = self.b.one('SELECT bad FROM inputs WHERE match=? AND fight=? AND player=?', m.mid, k, pid)
            bad = json.loads(row['bad']) if row else {}
            if 'regras' in bad:
                continue
            bad['regras'] = 1
            if row:
                self.b.run('UPDATE inputs SET bad=? WHERE match=? AND fight=? AND player=?', json.dumps(bad), m.mid, k, pid)
            else:
                self.b.run('INSERT INTO inputs VALUES(?,?,?,?,?,?,?,?,?)', m.mid, k, pid, pids[1 - i], self.b.now(), 0, 0, json.dumps([0] * 16), json.dumps(bad))
            if self.punishes and self.list['regras'] != 'nao':
                asyncio.get_running_loop().call_later(1, self.punish, pid, 'regras')

    def split(self, m, k, readers):
        """Os dois jogos viraram lutas diferentes."""
        late = [r.step - r.banned_at < 600 for r in readers]
        if late[0] != late[1]:
            readers[int(late[1])].suspect = 1
        self.keep(m, k, readers)

    def strikes(self, pid):
        """Em quantas lutas dos ultimos dias houve trapaca, desde a ultima vez que o dono perdoou."""
        since = max(self.b.now() - KEEP_S, self.s.control.mark(pid)['clean'])
        return self.b.one("SELECT COUNT(*) FROM inputs WHERE player=? AND bad<>'{}' AND at>=?", pid, since)[0]

    def punish(self, pid, kind):
        p, n, mode = self.b.player(pid), self.strikes(pid) - self.warnings, self.list.get(kind, 'aviso')
        if not p or p['banned'] or mode == 'nao' or n <= 0 and not self.strikes(pid):
            return
        if mode in ('sempre', 'ban'):
            n = max(n, 1)
        if n <= 0:
            self.s.mail.send(pid, 'TRAPACA NA SUA LUTA: %s. NA PROXIMA VEZ A SUA CONTA SERA BANIDA POR UM TEMPO.' % SAY[kind])
            if on := self.s.players.get(pid):
                self.s.mail.deliver(on)
            self.s.alerts.add('cheat', 'Trapaça de ' + p['name'], '%s. Recebeu um aviso.' % SAY[kind].capitalize(), 'commands')
            log.info('aviso de trapaca para %s: %s', p['name'], kind)
            return
        minutes = min(MOST_MIN, self.minutes << min(n - 1, 20))
        ever, time = mode == 'sempre', lasts(minutes)
        if ever:
            time = 'sem prazo'
        with self.b:
            self.b.run('UPDATE players SET banned=1 WHERE id=?', pid)
            self.s.control.write(pid, 'ban_until', 0 if ever else self.b.now() + minutes * 60)
        self.s.mail.send(pid, 'VOCE FICOU BANIDO %s: %s.' % ('SEM PRAZO' if ever else 'POR ' + time.upper(), SAY[kind]))
        self.s.panel.out(pid)
        self.s.alerts.add('cheat', p['name'] + ' foi banido', '%s: %s.' % (SAY[kind].capitalize(), time), 'account/' + pid)
        self.s.panel.note('baniu %s, %s: %s' % (p['name'], time, SAY[kind].lower()), 'servidor')

    def trim(self):
        self.b.run('DELETE FROM inputs WHERE at<?', self.b.now() - KEEP_S)
