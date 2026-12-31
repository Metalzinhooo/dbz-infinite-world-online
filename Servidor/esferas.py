"""As esferas do Discord no jogo. Quem as guarda e o Radar Z; o servidor e ele se falam por arquivos em dados/esferas:
  <id>.json          (do bot)  {"id", "conta"}: sete esferas juntas, uma chave de Shenlong, uma vez so por id
  contas.json        (do bot)  {"em", "contas": {conta: esferas}, "feitas": [ids]}: quem ligou a conta, e as cacas ja levadas em conta
  presas.json        (daqui)   {conta: ate quando}: quem esta numa caca nao gasta as esferas no meio dela
  cacas/<id>.json    (daqui)   {"id", "de", "para", "n"}: uma Caca as Esferas acabou; apagado pelo bot depois de feita
O que vale e a tabela hunts: um arquivo perdido e escrito de novo ate o bot dizer que fez."""
import json
import logging
import os
import re
import time

NAME = re.compile(r'[A-Za-z0-9_-]{1,60}\Z')
ALL, MOST = 7, 3                                                  # (as esferas; as que se pode por em jogo de uma vez)
PAIR_DAY, DAY, STALE_S, HOLD_S = 3, 86400, 600, 1800
SCHEMA = 'CREATE TABLE IF NOT EXISTS hunts(id TEXT PRIMARY KEY, winner TEXT, loser TEXT, n INT, at INT, done INT DEFAULT 0);'
log = logging.getLogger('salas')


def write(path, what):
    with open(path + '.tmp', 'w', encoding='utf-8') as f:
        json.dump(what, f)
    os.replace(path + '.tmp', path)


class Spheres:
    def __init__(self, server, folder):
        self.s, self.folder = server, folder
        self.accounts, self.stamp, self.held = {}, 0, {}
        server.bank.db.executescript(SCHEMA)

    def key(self):
        return next((k['id'] for k in self.s.cfg['loja'].get('chaves', []) if k.get('esferas')), None)

    def step(self):
        """(de poucos em poucos segundos) -> quantas chaves deu"""
        if not os.path.isdir(self.folder):
            return 0
        self.learn()
        self.orders()
        if not self.key():
            return 0
        given = 0
        for name in sorted(os.listdir(self.folder))[:50]:
            if name.endswith('.json') and name not in ('contas.json', 'presas.json'):
                given += self.one(name[:-5], os.path.join(self.folder, name))
        return given

    def one(self, ref, path):
        bank, ok = self.s.bank, 0
        try:
            with open(path, encoding='utf-8') as f:
                q = json.loads(f.read(2000))
            pid = q['conta']
            if not NAME.match(ref) or q['id'] != ref or not isinstance(pid, str) or not bank.one('SELECT 1 FROM players WHERE id=?', pid):
                raise ValueError('pedido invalido')
        except (OSError, ValueError, KeyError, TypeError) as e:
            log.warning('esferas: o pedido %s foi posto de lado: %s', ref[:60], e)
            try:
                os.replace(path, path + '.ruim')
            except OSError:
                pass
            return 0
        with bank:
            if bank.shop.give_key(pid, self.key(), 'SPHERES', ref):
                self.s.mail.send(pid, 'VOCE JUNTOU AS 7 ESFERAS E GANHOU A CHAVE DE SHENLONG! ABRA O BAU DELA NA LOJA.', '', 'esferas:' + ref)
                log.info('esferas: %s ganhou a chave (%s)', pid, ref)
                ok = 1
        os.remove(path)                                            # (ja guardada: se isto falhar, o mesmo id nao paga de novo)
        return ok

    # ---- a Caca as Esferas
    def learn(self):
        """O que o bot diz de cada conta."""
        try:
            with open(os.path.join(self.folder, 'contas.json'), encoding='utf-8') as f:
                q = json.load(f)
            self.accounts = {str(k): max(0, min(ALL, int(v))) for k, v in q['contas'].items()}
            self.stamp, done = float(q['em']), [str(x) for x in q['feitas']]
        except (OSError, ValueError, KeyError, TypeError, AttributeError):
            return
        for r in self.s.bank.all('SELECT id FROM hunts WHERE done=0'):
            if r['id'] in done:
                self.s.bank.run('UPDATE hunts SET done=1 WHERE id=?', r['id'])

    def orders(self):
        """As cacas que o bot ainda nao levou em conta, escritas para ele."""
        rows, folder = self.s.bank.all('SELECT * FROM hunts WHERE done=0 ORDER BY at LIMIT 50'), os.path.join(self.folder, 'cacas')
        for r in rows:
            path = os.path.join(folder, r['id'] + '.json')
            if not os.path.exists(path):
                os.makedirs(folder, exist_ok=True)
                write(path, {'id': r['id'], 'de': r['loser'], 'para': r['winner'], 'n': r['n']})

    def open(self):
        return time.time() - self.stamp < STALE_S

    def have(self, pid):
        """As esferas de uma conta, com as cacas que o bot ainda nao contou. None: nao ligou a conta."""
        if pid not in self.accounts:
            return None
        n = self.accounts[pid]
        for r in self.s.bank.all('SELECT winner, n FROM hunts WHERE done=0 AND (winner=? OR loser=?)', pid, pid):
            n += r['n'] if r['winner'] == pid else -r['n']
        return max(0, min(ALL, n))

    def why_not(self, pid, n):
        """'' se pode por n em jogo."""
        if not self.open():
            return 'HUNTOFF'
        have = self.have(pid)
        return 'NOLINK' if have is None else 'SEVEN' if have >= ALL else 'FEWBALLS' if have < n else 'MANYBALLS' if have + n > ALL else ''

    def met(self, a, b):
        return self.s.bank.one('SELECT COUNT(*) FROM hunts WHERE at>? AND (winner=? AND loser=? OR winner=? AND loser=?)', self.s.bank.now() - DAY, a, b, b, a)[0]

    def hold(self, pids, on):
        now = time.time()
        for p in pids:
            self.held.pop(p, None)
            if on:
                self.held[p] = now + HOLD_S
        self.held = {k: v for k, v in self.held.items() if v > now}
        if os.path.isdir(self.folder):
            write(os.path.join(self.folder, 'presas.json'), self.held)

    def won(self, mid, winner, loser, n):
        """Uma caca acabou: vale daqui em diante, mesmo que o bot demore."""
        self.s.bank.run('INSERT OR IGNORE INTO hunts VALUES(?,?,?,?,?,0)', mid, winner, loser, n, self.s.bank.now())
        log.info('caca %s: %d de %s para %s', mid, n, loser, winner)
        self.orders()

    def card(self, pid):
        """Para a tela: aberta, esferas (-1: sem conta ligada), quem espera com 1, 2 e 3, e a ultima caca (rival, quantas, ha quanto)."""
        have, b = self.have(pid), self.s.bank
        r = b.one('SELECT * FROM hunts WHERE winner=? OR loser=? ORDER BY at DESC, rowid DESC LIMIT 1', pid, pid)
        other = b.player(r['loser' if r['winner'] == pid else 'winner']) if r else None
        wait = [sum(s.kind == 'E%d' % n and s.p.pid != pid for s in self.s.queue) for n in range(1, MOST + 1)]
        return 'BALLS %d|%d|%d|%d|%d|%s|%d|%d\nEND\n' % (self.open(), -1 if have is None else have, *wait, other['name'] if other else '',
                                                        0 if not r else r['n'] if r['winner'] == pid else -r['n'], b.now() - r['at'] if r else 0)
