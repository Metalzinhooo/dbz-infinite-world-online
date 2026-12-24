"""A leitura dos comandos: o que cada lado apertou durante uma luta online, tirado dos controles que passam por aqui.
Nao muda a luta. Conta os botoes e procura o que uma pessoa com o jogo certo nao faz:
  botao     um botao proibido pelo dono (o de fabrica: L2, o Aura Burst, que so tem efeito num jogo alterado)
  turbo     o mesmo botao 40 vezes seguidas, mais de 20 vezes por segundo
  macro     uma sequencia de 12 toques repetida com os mesmos intervalos, no quadro exato, cinco vezes
  alterado  SELECT, que o jogo certo nunca manda a outro jogador, ou botoes que nao existem
  suspeito  os dois jogos viraram lutas diferentes logo depois de so um lado usar um botao proibido
  regras    um jogo com outras regras (vida, capsulas, palco, Aura Burst) vira uma luta diferente da do rival: conta quando
            acontece com RIVALS rivais diferentes e mais vezes do que as lutas que chegaram ao fim
Com um botao proibido, o dono escolhe: so avisar, anular a luta ou dar a derrota. E o castigo: cada luta com alguma dessas
coisas conta uma vez; as primeiras viram uma carta de aviso, as outras um banimento com prazo, o dobro do anterior."""
import asyncio
import collections
import json
import logging

DAY = 86400
BUTTONS = ['L2', 'R2', 'L1', 'R1', 'TRIANGULO', 'CIRCULO', 'X', 'QUADRADO', 'SELECT', 'L3', 'R3', 'START', 'CIMA', 'DIREITA', 'BAIXO', 'ESQUERDA']
CAN = BUTTONS[:8] + BUTTONS[9:11]                                 # (os que o dono pode proibir)
SAY = {'botao': 'BOTAO PROIBIDO', 'turbo': 'CONTROLE TURBO', 'macro': 'COMANDOS GRAVADOS', 'alterado': 'JOGO ALTERADO', 'suspeito': 'JOGO ALTERADO', 'regras': 'JOGO FORA DAS REGRAS'}
ACTIONS = ('avisa', 'anula', 'perde')
RULES = {'botoes': ['L2'], 'acao': 'avisa', 'vezes': 3, 'castigo': True, 'avisos': 1, 'dias': 1}
FAST, FAST_N = 3, 40                                              # (passos entre dois toques; 60 passos por segundo)
SEQ, SEQ_N = 12, 5
KEEP_S, MOST_DAYS = 30 * DAY, 30
RIVALS, RULES_S = 3, 7 * DAY
SCHEMA = """
CREATE TABLE IF NOT EXISTS inputs(match TEXT, fight INT, player TEXT, other TEXT, at INT, steps INT, presses INT, counts TEXT, bad TEXT, PRIMARY KEY(match, fight, player));
CREATE INDEX IF NOT EXISTS inputs_at ON inputs(at);
"""
log = logging.getLogger('salas')


class Reader:
    """Um lado, numa luta."""
    __slots__ = ('step', 'was', 'counts', 'since', 'run', 'turbo', 'seq', 'last', 'seen', 'macro', 'free', 'odd', 'banned_at', 'suspect')

    def __init__(self):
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
        if hit := down & banned:
            self.banned_at = step
        return hit

    def uses(self, banned):
        return sum(n for b, n in enumerate(self.counts) if banned >> b & 1)

    def bad(self, banned, times):
        """{o que ha de errado: quantas vezes}"""
        n = self.uses(banned)
        return {k: v for k, v in (('botao', n if n >= times else 0), ('turbo', self.turbo), ('macro', self.macro), ('alterado', self.odd), ('suspeito', self.suspect)) if v}


class Watch:
    """As regras do dono, o registro das lutas e o castigo."""
    def __init__(self, server):
        self.s, self.b = server, server.bank
        self.b.db.executescript(SCHEMA)
        self.renew()

    def renew(self):
        r = {**RULES, **self.s.control.get('commands', {})}
        self.buttons, self.action, self.times = [b for b in r['botoes'] if b in CAN], r['acao'], r['vezes']
        self.punishes, self.warnings, self.days = r['castigo'], r['avisos'], r['dias']
        self.banned = sum(1 << BUTTONS.index(b) for b in self.buttons)

    def rule(self):
        """O que quem entra num lobby le."""
        if not self.banned or (self.action == 'avisa' and not self.punishes):
            return ''
        end = 'QUEM USAR PERDE' if self.action == 'perde' else 'ANULA A LUTA' if self.action == 'anula' else 'DA BANIMENTO'
        return 'PROIBIDO NAS LUTAS: %s. %s.' % (', '.join(self.buttons), end)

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
            if bad and self.punishes:                             # (daqui a pouco: a luta ainda esta sendo encerrada)
                asyncio.get_running_loop().call_later(1, self.punish, pids[i], next(iter(bad)))

    def parted(self, m, k):
        """Os jogos de uma luta viraram lutas diferentes. Uma vez pode ser defeito ou o rival; sempre, e o jogo da pessoa."""
        pids = [p.pid for p in m.players]
        for i, pid in enumerate(pids):
            self.b.flag(pid, 'regras', m.mid, pids[1 - i])
            since = max(self.b.now() - RULES_S, self.s.control.mark(pid)['clean'])
            n = self.b.one("SELECT COUNT(DISTINCT other) n, COUNT(*) FROM flags WHERE player=? AND kind='regras' AND at>=?", pid, since)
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
            if self.punishes:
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
        p, n = self.b.player(pid), self.strikes(pid) - self.warnings
        if not p or p['banned'] or n <= 0 and not self.strikes(pid):
            return
        if n <= 0:
            self.s.mail.send(pid, 'TRAPACA NA SUA LUTA: %s. NA PROXIMA VEZ A SUA CONTA SERA BANIDA POR UM TEMPO.' % SAY[kind])
            if on := self.s.players.get(pid):
                self.s.mail.deliver(on)
            self.s.alerts.add('cheat', 'Trapaça de ' + p['name'], '%s. Recebeu um aviso.' % SAY[kind].capitalize(), 'commands')
            log.info('aviso de trapaca para %s: %s', p['name'], kind)
            return
        days = min(MOST_DAYS, self.days << min(n - 1, 10))
        with self.b:
            self.b.run('UPDATE players SET banned=1 WHERE id=?', pid)
            self.s.control.write(pid, 'ban_until', self.b.now() + days * DAY)
        self.s.mail.send(pid, 'VOCE FICOU BANIDO POR %d DIA%s: %s.' % (days, '' if days == 1 else 'S', SAY[kind]))
        self.s.panel.out(pid)
        self.s.alerts.add('cheat', p['name'] + ' foi banido', '%s: %d dia%s.' % (SAY[kind].capitalize(), days, '' if days == 1 else 's'), 'account/' + pid)
        self.s.panel.note('baniu %s por %d dia(s): %s' % (p['name'], days, SAY[kind].lower()), 'servidor')

    def trim(self):
        self.b.run('DELETE FROM inputs WHERE at<?', self.b.now() - KEEP_S)
