"""A economia: moedas (ZENI), recompensas e a loja. Tudo e decidido aqui; o jogo so mostra e pede.
Cada entrada e saida de moedas e uma linha do extrato (ledger), que nao se repete: a mesma luta, o mesmo dia ou o mesmo
objetivo nunca pagam duas vezes. Valores, objetivos, categorias e itens: config.json, "moedas" e "loja"."""
import hashlib
import secrets

DAY = 86400
SCHEMA = '''
CREATE TABLE IF NOT EXISTS wallets(player TEXT PRIMARY KEY, coins INT NOT NULL DEFAULT 0 CHECK(coins>=0), earned INT NOT NULL DEFAULT 0,
  day INT NOT NULL DEFAULT 0, streak INT NOT NULL DEFAULT 0);
CREATE TABLE IF NOT EXISTS ledger(id INTEGER PRIMARY KEY, player TEXT NOT NULL, amount INT NOT NULL, reason TEXT NOT NULL, ref TEXT NOT NULL,
  at INT NOT NULL, UNIQUE(player, reason, ref));
CREATE INDEX IF NOT EXISTS ledger_p ON ledger(player, at);
CREATE TABLE IF NOT EXISTS owned(player TEXT, item TEXT, at INT, PRIMARY KEY(player, item));
CREATE TABLE IF NOT EXISTS worn(player TEXT, slot TEXT, item TEXT, PRIMARY KEY(player, slot));
CREATE TABLE IF NOT EXISTS codes(hash TEXT PRIMARY KEY, item TEXT NOT NULL, coins INT NOT NULL, uses INT NOT NULL, until INT NOT NULL, made INT);
CREATE TABLE IF NOT EXISTS redeemed(hash TEXT, player TEXT, at INT, PRIMARY KEY(hash, player));
'''
LETTERS = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789'


def plain(code):
    return ''.join(c for c in code.upper() if c.isalnum())


def code_hash(code):
    return hashlib.sha256(plain(code).encode()).hexdigest()


class No(Exception):
    """Um pedido recusado: o motivo, numa palavra."""


class Shop:
    def __init__(self, bank):
        self.b, self.control = bank, None                         # (control: os precos, os itens escondidos e o evento do dono)
        bank.db.executescript(SCHEMA)

    # ---- dias e semanas (do fuso do servidor; a semana comeca na segunda)
    def today(self):
        return (self.b.now() + 3600 * self.b.cfg['moedas']['fuso_h']) // DAY

    def day_start(self, n):
        return n * DAY - 3600 * self.b.cfg['moedas']['fuso_h']

    def week(self):
        return (self.today() + 3) // 7                             # (o dia 0 foi uma quinta-feira)

    def week_start(self):
        return self.day_start(self.week() * 7 - 3)

    # ---- a carteira
    def wallet(self, pid):
        r = self.b.one('SELECT * FROM wallets WHERE player=?', pid)
        return r or {'player': pid, 'coins': 0, 'earned': 0, 'day': 0, 'streak': 0}

    def give(self, pid, amount, reason, ref):
        """(dentro de uma transacao) Moedas a mais, uma vez so por motivo e referencia. Quantas entraram."""
        if amount <= 0 or not self.b.run('INSERT OR IGNORE INTO ledger(player,amount,reason,ref,at) VALUES(?,?,?,?,?)',
                                         pid, amount, reason, ref, self.b.now()).rowcount:
            return 0
        self.b.run('INSERT INTO wallets(player,coins,earned) VALUES(?,?,?) ON CONFLICT(player) DO UPDATE SET coins=coins+excluded.coins, earned=earned+excluded.earned',
                   pid, amount, amount)
        return amount

    def adjust(self, pid, amount, why):
        """O dono do servidor da ou tira. Nunca fica negativo."""
        with self.b:
            amount = max(amount, -self.wallet(pid)['coins'])
            self.b.run('INSERT INTO ledger(player,amount,reason,ref,at) VALUES(?,?,?,?,?)', pid, amount, 'ADMIN',
                       '%s:%d' % (why, self.b.one('SELECT COALESCE(MAX(id),0)+1 FROM ledger')[0]), self.b.now())
            self.b.run('INSERT OR IGNORE INTO wallets(player) VALUES(?)', pid)
            self.b.run('UPDATE wallets SET coins=coins+? WHERE player=?', amount, pid)
        return self.wallet(pid)['coins']

    # ---- as lutas
    def fight(self, mid, k, kind, pids, winner, steps, left):
        """O que uma luta paga aos dois. Nada para quem saiu nem por lutas curtas; contra o mesmo rival, cada vez menos no dia."""
        c, bonus = self.b.cfg['moedas'], self.control.bonus() if self.control else 1
        paid = [0, 0]
        if winner < -1 or steps < c['passos_min']:
            return paid
        since = self.day_start(self.today())
        with self.b:
            met = self.b.one('SELECT COUNT(*) FROM matches WHERE at>=? AND winner>-2 AND steps>=? AND (p0=? AND p1=? OR p0=? AND p1=?)',
                             since, c['passos_min'], *pids, pids[1], pids[0])[0]      # (esta ja conta)
            worth = 1 if met <= c['par_cheio'] else .5 if met <= c['par_max'] else 0
            for i, pid in enumerate(pids):
                if i == left or not worth:
                    continue
                base = c['empate'] if winner < 0 else c['vitoria'] if winner == i else c['derrota']
                if kind == 'R':
                    base = base * c['ranqueada']
                got = self.b.one("SELECT COALESCE(SUM(amount),0) FROM ledger WHERE player=? AND reason='FIGHT' AND at>=?", pid, since)[0]
                paid[i] = self.give(pid, min(round(base * worth * bonus), round(c['dia_max'] * bonus) - got), 'FIGHT', '%s:%d' % (mid, k))
                if winner == i:
                    paid[i] += self.give(pid, c['primeira_vitoria'], 'FIRSTWIN', str(self.today()))
        return paid

    def season(self, pid, n, rank):
        """(dentro de uma transacao) O fim de uma temporada, pela maior patente dela."""
        self.give(pid, self.b.cfg['moedas']['temporada_por_patente'] * (rank + 1), 'SEASON', str(n))

    # ---- o presente do dia
    def daily(self, pid):
        """(dias seguidos contando hoje, quanto vale hoje, ja foi pego)"""
        w, gifts, today = self.wallet(pid), self.b.cfg['moedas']['diario'], self.today()
        if w['day'] == today:
            return w['streak'], gifts[(w['streak'] - 1) % len(gifts)], True
        n = w['streak'] + 1 if w['day'] == today - 1 else 1
        return n, gifts[(n - 1) % len(gifts)], False

    def take_daily(self, pid):
        with self.b:
            n, amount, taken = self.daily(pid)
            if taken or not self.give(pid, amount, 'DAILY', str(self.today())):
                raise No('TAKENTODAY')
            self.b.run('UPDATE wallets SET day=?, streak=? WHERE player=?', self.today(), n, pid)
        return amount

    # ---- os objetivos: o andamento sai das lutas registradas
    def goals(self, pid):
        """[(id, D ou W, tipo, meta, feito, moedas, pego)]"""
        out = []
        for when, since, ref in (('D', self.day_start(self.today()), self.today()), ('W', self.week_start(), self.week())):
            rows = self.b.all('SELECT kind, p0, winner, c0, c1 FROM matches WHERE (p0=? OR p1=?) AND at>=? AND winner>-2 AND steps>=?',
                              pid, pid, since, self.b.cfg['moedas']['passos_min'])
            side = [0 if r['p0'] == pid else 1 for r in rows]
            done = {'FIGHTS': len(rows), 'WINS': sum(r['winner'] == s for r, s in zip(rows, side)), 'RANKED': sum(r['kind'] == 'R' for r in rows),
                    'FIGHTERS': len({r['c%d' % s] for r, s in zip(rows, side)})}
            for gid, kind, goal, coins in self.b.cfg['moedas']['diarios' if when == 'D' else 'semanais']:
                got = self.b.one('SELECT 1 FROM ledger WHERE player=? AND reason=? AND ref=?', pid, 'GOAL', '%s:%s%d' % (gid, when, ref))
                out.append((gid, when, kind, goal, min(goal, done.get(kind, 0)), coins, bool(got)))
        return out

    def claim(self, pid, gid):
        with self.b:
            g = next((g for g in self.goals(pid) if g[0] == gid), None)
            if not g:
                raise No('GONE')
            if g[6]:
                raise No('CLAIMED')
            if g[4] < g[3]:
                raise No('NOTYET')
            return self.give(pid, g[5], 'GOAL', '%s:%s%d' % (gid, g[1], self.today() if g[1] == 'D' else self.week()))

    # ---- a loja
    def items(self):
        now = self.b.now()
        out = [i for i in self.b.cfg['loja']['itens'] if i.get('de', 0) <= now < i.get('ate', 1 << 40)]
        c = self.control
        return [{**i, 'preco': c.price(i), 'so_codigo': c.hidden(i)} for i in out] if c else out

    def has(self, pid, item):
        return bool(self.b.one('SELECT 1 FROM owned WHERE player=? AND item=?', pid, item))

    def buy(self, pid, item, price):
        """price: o que o jogador viu na tela. Se mudou, nao compra."""
        with self.b:
            i = next((i for i in self.items() if i['id'] == item), None)
            if not i or i.get('so_codigo'):
                raise No('GONE')
            if i['preco'] != price or price < 0:
                raise No('PRICE')
            if self.has(pid, item):
                raise No('OWNED')
            self.b.run('INSERT OR IGNORE INTO wallets(player) VALUES(?)', pid)
            if not self.b.run('UPDATE wallets SET coins=coins-? WHERE player=? AND coins>=?', price, pid, price).rowcount:
                raise No('COINS')
            self.b.run('INSERT INTO ledger(player,amount,reason,ref,at) VALUES(?,?,?,?,?)', pid, -price, 'BUY', item, self.b.now())
            self.b.run('INSERT INTO owned VALUES(?,?,?)', pid, item, self.b.now())

    # ---- os codigos (no banco fica so o resumo: quem le o banco nao descobre nenhum)
    def make_code(self, what, uses, days, text=''):
        """what: o id de um item, ou quantas moedas. uses: quantas contas podem usar. -> o codigo (so aparece aqui)"""
        coins = int(what) if what.isdigit() else 0
        if not coins and not any(i['id'] == what for i in self.b.cfg['loja']['itens']):
            raise ValueError('nao ha item ' + what)
        code = plain(text) if text else ''.join(secrets.choice(LETTERS) for _ in range(12))
        if not 6 <= len(code) <= 20 or not code.isascii() or uses < 1 or days < 1:
            raise ValueError('codigo de 6 a 20 letras e numeros; usos e dias a partir de 1')
        if not self.b.run('INSERT OR IGNORE INTO codes VALUES(?,?,?,?,?,?)', code_hash(code), '' if coins else what, coins, uses,
                          self.b.now() + days * DAY, self.b.now()).rowcount:
            raise ValueError('esse codigo ja existe')
        return code if text else '-'.join(code[i:i + 4] for i in (0, 4, 8))

    def redeem(self, pid, code):
        """-> (moedas, nome do item)"""
        h = code_hash(code)
        with self.b:
            c = self.b.one('SELECT * FROM codes WHERE hash=?', h)
            if not c or c['until'] <= self.b.now():
                raise No('CODE')
            if self.b.one('SELECT 1 FROM redeemed WHERE hash=? AND player=?', h, pid):
                raise No('CODEUSED')
            if self.b.one('SELECT COUNT(*) FROM redeemed WHERE hash=?', h)[0] >= c['uses']:
                raise No('CODEOVER')
            name = ''
            if c['item']:
                i = next((i for i in self.b.cfg['loja']['itens'] if i['id'] == c['item']), None)
                if not i:
                    raise No('CODE')
                if self.has(pid, c['item']):
                    raise No('OWNED')                              # (nao gasta o codigo)
                self.b.run('INSERT INTO owned VALUES(?,?,?)', pid, c['item'], self.b.now())
                name = i['nome']
            else:
                self.give(pid, c['coins'], 'CODE', h[:16])
            self.b.run('INSERT INTO redeemed VALUES(?,?,?)', h, pid, self.b.now())
        return c['coins'], name

    def wear(self, pid, slot, item):
        if item:
            i = next((i for i in self.b.cfg['loja']['itens'] if i['id'] == item), None)
            if not i or i['cat'] != slot or not self.has(pid, item):
                raise No('NOTYOURS')
            self.b.run('INSERT INTO worn VALUES(?,?,?) ON CONFLICT(player,slot) DO UPDATE SET item=excluded.item', pid, slot, item)
        else:
            self.b.run('DELETE FROM worn WHERE player=? AND slot=?', pid, slot)

    def number(self, pid, slot, letter):
        """O numero que o jogo conhece do que a conta usa (o "icone" do item: S2, A6, M3); 0: nada."""
        worn = self.worn(pid).get(slot)
        i = next((i for i in self.b.cfg['loja']['itens'] if i['id'] == worn), None)
        return int(i['icone'][1:]) & 15 if i and i.get('icone', '-')[0] == letter else 0

    def look(self, pid):
        """(traje, aura) que a conta usa; 0: nenhum."""
        return self.number(pid, 'SKINS', 'S'), self.number(pid, 'AURAS', 'A')

    def magic(self, pid):
        """A cor das magias que a conta usa; 0: a do jogo."""
        return self.number(pid, 'MAGICS', 'M')

    def skins(self, pid):
        """Os trajes que a conta tem: o bit n e o do "icone" Sn."""
        out = 0
        for i in self.b.cfg['loja']['itens']:
            if i['cat'] == 'SKINS' and i.get('icone', '-')[0] == 'S' and self.has(pid, i['id']):
                out |= 1 << (int(i['icone'][1:]) & 15)
        return out

    def worn(self, pid):
        return {r['slot']: r['item'] for r in self.b.all('SELECT * FROM worn WHERE player=?', pid)}
