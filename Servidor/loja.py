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
CREATE TABLE IF NOT EXISTS copies(player TEXT, item TEXT, n INT NOT NULL, PRIMARY KEY(player, item));   -- copias a mais (repetidos dos baus)
CREATE TABLE IF NOT EXISTS worn(player TEXT, slot TEXT, item TEXT, PRIMARY KEY(player, slot));
CREATE TABLE IF NOT EXISTS chests(player TEXT, chest TEXT, n INT NOT NULL, epic INT NOT NULL, legend INT NOT NULL, PRIMARY KEY(player, chest));
CREATE TABLE IF NOT EXISTS chest_keys(player TEXT, item TEXT, n INT NOT NULL CHECK(n>=0), PRIMARY KEY(player, item));
CREATE TABLE IF NOT EXISTS chest_keylog(id INTEGER PRIMARY KEY, player TEXT NOT NULL, item TEXT NOT NULL, amount INT NOT NULL, reason TEXT NOT NULL, ref TEXT NOT NULL,
  at INT NOT NULL, UNIQUE(player, reason, ref));
CREATE TABLE IF NOT EXISTS codes(hash TEXT PRIMARY KEY, item TEXT NOT NULL, coins INT NOT NULL, uses INT NOT NULL, until INT NOT NULL, made INT);
CREATE TABLE IF NOT EXISTS redeemed(hash TEXT, player TEXT, at INT, PRIMARY KEY(hash, player));
'''
FIGHTERS = 42                                                    # (um pacote: um traje para cada lutador)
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
                    if worth == 1:                                 # (contra o mesmo rival, so nas que pagam inteiro)
                        self.win_chest(pid, '%s:%d' % (mid, k))
        return paid

    # ---- o Bau da Vitoria: so moedas, sorteadas aqui; o jogo o abre na tela do vencedor, antes do menu depois da luta
    def won_chest(self):
        l = self.b.cfg['loja']
        return next((c for c in l.get('baus', []) if c.get('vitoria')), None) if l.get('chaves_ganhas', {}).get('vitoria') else None

    def win_chest(self, pid, ref):
        """(dentro de uma transacao) -> as moedas"""
        c = self.won_chest()
        if not c:
            return 0
        prizes = self.prizes(c)
        return self.give(pid, int(prizes[self.draw(prizes, 0, 0, self.own_odds(c))][0][1:]), 'WINCHEST', ref)

    def last_win(self, pid):
        """(a luta, as moedas, a raridade) do bau que a conta acabou de ganhar, ou None"""
        r = self.b.one("SELECT ref, amount, at FROM ledger WHERE player=? AND reason='WINCHEST' ORDER BY id DESC LIMIT 1", pid)
        if not r or self.b.now() - r['at'] > 90:
            return None
        rare = {item: k for c in self.b.cfg['loja'].get('baus', []) if c.get('vitoria') for item, k in self.prizes(c)}
        return r['ref'], r['amount'], rare.get('Z%d' % r['amount'], 0)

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
        """-> (moedas, chaves)"""
        with self.b:
            n, amount, taken = self.daily(pid)
            if taken or not self.give(pid, amount, 'DAILY', str(self.today())):
                raise No('TAKENTODAY')
            self.b.run('UPDATE wallets SET day=?, streak=? WHERE player=?', self.today(), n, pid)
            keys, days = [], self.b.cfg['moedas']['diario']
            if (n - 1) % len(days) + 1 in self.b.cfg['loja'].get('chaves_ganhas', {}).get('diario', []):
                keys.append(self.give_key(pid, self.any_key(), 'DAILY', str(self.today())))
            e = self.season_event()
            if e:                                                  # (entrar no dia do evento: a chave dele)
                keys.append(self.give_key(pid, e['chave'], 'EVENT', '%s:%d' % (e['id'], self.today())))
        return amount, [k for k in keys if k]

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
            day, keys, won = g[1] == 'D', [], self.b.cfg['loja'].get('chaves_ganhas', {})
            ref = 'D%d' % self.today() if day else '%s:W%d' % (gid, self.week())
            coins = self.give(pid, g[5], 'GOAL', '%s:%s%d' % (gid, g[1], self.today() if day else self.week()))
            if day and all(x[6] for x in self.goals(pid) if x[1] == 'D'):      # (os tres do dia: uma chave, e a do evento)
                if won.get('objetivos_do_dia'):
                    keys.append(self.give_key(pid, self.any_key(), 'GOAL', ref))
                e = self.season_event()
                if e:
                    keys.append(self.give_key(pid, e['chave'], 'EVENT', '%s:%s' % (e['id'], ref)))
            elif not day and won.get('objetivos_da_semana') and all(x[6] for x in self.goals(pid) if x[1] == 'W'):
                ref = 'W%d' % self.week()
                keys.append(self.give_key(pid, self.any_key(), 'GOAL', ref))
            return coins, [k for k in keys if k]

    # ---- as chaves dos baus: cada bau pede a sua. Contadas por conta, e cada entrada e saida e uma linha de chest_keylog.
    # Uma chave sem "preco" nao se compra. "evento": so vem de um evento; "esferas": de juntar as 7 do evento
    # do Discord (esferas.py), abre o Bau das Esferas do Dragao; as outras: raras, dele, do Bau Gratis e do das Chaves (e dos objetivos e do presente do dia, se o dono ligar). (E de um codigo do dono, qualquer uma.)
    def key(self, kid):
        return next((k for k in self.b.cfg['loja'].get('chaves', []) if k['id'] == kid), None)

    def keys(self, pid):
        return {r['item']: r['n'] for r in self.b.all('SELECT item, n FROM chest_keys WHERE player=? AND n>0', pid)}

    def any_key(self):
        """Uma das raras, ao acaso."""
        off = self.unborn()
        ids = [k['id'] for k in self.b.cfg['loja'].get('chaves', []) if not k.get('evento') and not k.get('esferas') and k['id'] not in off]
        return secrets.choice(ids) if ids else None

    def season_event(self):
        """O evento de agora: a chave dele vem com o presente do dia e com os tres objetivos do dia."""
        now = self.b.now()
        return next((e for e in self.b.cfg['loja'].get('eventos', []) if e['de'] <= now < e['ate']), None)

    def give_key(self, pid, kid, reason, ref, n=1):
        """(dentro de uma transacao) Uma vez so por motivo e referencia. -> a chave, ou None"""
        if not kid or not self.b.run('INSERT OR IGNORE INTO chest_keylog(player,item,amount,reason,ref,at) VALUES(?,?,?,?,?,?)',
                                     pid, kid, n, reason, ref, self.b.now()).rowcount:
            return None
        self.b.run('INSERT INTO chest_keys VALUES(?,?,?) ON CONFLICT(player,item) DO UPDATE SET n=chest_keys.n+excluded.n', pid, kid, n)
        return kid

    def next_ref(self):
        return str(self.b.one('SELECT COALESCE(MAX(id),0)+1 FROM chest_keylog')[0])

    def buy_key(self, pid, kid, price):
        """price: o que o jogador viu na tela. -> quantas tem agora"""
        with self.b:
            k = self.key(kid)
            if not k or 'preco' not in k:
                raise No('GONE')
            if k['preco'] != price or price < 0:
                raise No('PRICE')
            self.b.run('INSERT OR IGNORE INTO wallets(player) VALUES(?)', pid)
            if not self.b.run('UPDATE wallets SET coins=coins-? WHERE player=? AND coins>=?', price, pid, price).rowcount:
                raise No('COINS')
            ref = self.next_ref()
            self.b.run('INSERT INTO ledger(player,amount,reason,ref,at) VALUES(?,?,?,?,?)', pid, -price, 'KEY', kid + ':' + ref, self.b.now())
            self.give_key(pid, kid, 'BUY', ref)
            return self.keys(pid)[kid]

    # ---- a loja
    def items(self):
        now = self.b.now()
        out = [i for i in self.b.cfg['loja']['itens'] if i.get('de', 0) <= now < i.get('ate', 1 << 40)]
        c = self.control
        shut = {p for b in self.b.cfg['loja'].get('baus', []) if (c.hidden(b) if c else b.get('so_codigo')) for p in b.get('pacotes', [])}
        return [{**i, 'preco': c.price(i) if c else i['preco'], 'so_codigo': (c.hidden(i) if c else i.get('so_codigo')) or i['id'] in shut} for i in out]      # (os trajes de um bau escondido tambem estao)

    def has(self, pid, item):
        return bool(self.b.one('SELECT 1 FROM owned WHERE player=? AND item=?', pid, item))

    def buy(self, pid, item, price):
        """price: o que o jogador viu na tela. Se mudou, nao compra."""
        with self.b:
            i = next((i for i in self.items() if i['id'] == item), None)
            if not i or i.get('so_codigo') or self.chests():       # (com baus, nada se compra solto)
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

    # ---- os baus: cada colecao e um, e cada abertura da um premio dela. O sorteio e daqui; o jogo so mostra
    # Um premio de um pacote e o traje de UM lutador: em owned, "PACOTE:n". Quem tem o pacote inteiro (comprado antes dos
    # baus, ou os 42 juntados) tem a linha "PACOTE" e nada muda para ele.
    def chests(self):
        c = self.control
        out = [{**i, 'preco': c.price(i), 'so_codigo': c.hidden(i)} if c else i for i in self.b.cfg['loja'].get('baus', [])]
        out.sort(key=self.place)
        off = self.unborn()                                        # (a chave de um bau escondido nao sai de nenhum outro)
        return [{**i, 'itens': {k: r for k, r in i['itens'].items() if k not in off}} if off & set(i.get('itens', ())) else i for i in out]

    def born(self, chest):
        """Quando o dono mostrou esta colecao pela primeira vez (0: sempre esteve aqui)."""
        return self.control.get('items', {}).get(chest['id'], {}).get('born', 0) if self.control else 0

    def fresh(self, chest):
        """Em destaque: o recem-chegado, e o do evento enquanto ele dura."""
        e, at = self.season_event(), self.born(chest)
        if e and e['chave'] == chest.get('chave'):
            return True
        return bool(at) and self.b.now() - at < self.b.cfg['loja']['sorteio'].get('destaque_dias', 14) * DAY

    def place(self, chest):
        """A fila: o gratis, os em destaque (o do evento, depois o ultimo que chegou), os de sempre, e no fim os que sairam do destaque."""
        at, event = self.born(chest), (self.key(chest.get('chave', '')) or {}).get('evento')
        if chest.get('gratis'):
            return 0, 0
        if self.fresh(chest):
            return 1, -1e12 if event else -at
        return (4, 0) if event else (3, at) if at else (2, 0)

    def unborn(self):
        """As chaves dos baus de colecao que o dono ainda nao mostrou: ninguem as ganha antes da colecao."""
        c = self.control
        return {i['chave'] for i in self.b.cfg['loja'].get('baus', []) if 'chave' in i and (c.hidden(i) if c else i.get('so_codigo'))}

    def who(self, pack):
        """Os lutadores de um pacote: os 42, ou so os que o item diz (os lendarios: tres de cada colecao)."""
        return next((i['lutadores'] for i in self.b.cfg['loja']['itens'] if i['id'] == pack and 'lutadores' in i), range(FIGHTERS))

    def prizes(self, chest):
        """[(o que fica em owned, raridade 0 a 3)]"""
        l = self.b.cfg['loja']
        rarity = {i['id']: i.get('raridade', 2) for i in l['itens']}    # (de um pacote sao todos da mesma)
        out = [('%s:%d' % (p, k), rarity[p]) for p in chest.get('pacotes', []) for k in self.who(p)]
        return out + list(chest.get('itens', {}).items())

    def parts(self, pid, item):
        """Os lutadores com o traje deste pacote: o bit n e o do lutador n."""
        if self.has(pid, item):
            return sum(1 << k for k in self.who(item))
        rows = self.b.all('SELECT item FROM owned WHERE player=? AND item>? AND item<?', pid, item + ':', item + ';')
        return sum(1 << int(r['item'].partition(':')[2]) for r in rows)

    def got(self, pid, chest):
        """Quais premios do bau a conta ja tem: o bit n e o do premio n."""
        has = [self.parts(pid, p) >> k & 1 for p in chest.get('pacotes', []) for k in self.who(p)]
        return sum(x << n for n, x in enumerate(has + [self.has(pid, item) for item in chest.get('itens', {})]))

    def dry(self, pid, chest):
        """(quantos abriu, quantos seguidos sem epico ou melhor, quantos seguidos sem lendario)"""
        r = self.b.one('SELECT * FROM chests WHERE player=? AND chest=?', pid, chest)
        return (r['n'], r['epic'], r['legend']) if r else (0, 0, 0)

    def today_opened(self, pid):
        """(quantos baus a conta abriu hoje, quantos pode por dia; 0: sem limite)"""
        n = self.b.one("SELECT COUNT(*) FROM ledger WHERE player=? AND reason IN ('CHEST','FREE') AND at>=?", pid, self.day_start(self.today()))[0]
        return n, self.b.cfg['loja']['sorteio'].get('por_dia', 0)

    def free_in(self, pid, chest):
        """Quantos segundos faltam para ele abrir este bau de graca (0: ja pode); None: nao e um bau gratis."""
        if not chest.get('gratis'):
            return None
        last = self.b.one("SELECT MAX(at) FROM ledger WHERE player=? AND reason='FREE' AND ref LIKE ?", pid, chest['id'] + ':%')[0]
        return max(0, last + self.b.cfg['loja']['sorteio'].get('gratis', 120) * 60 - self.b.now()) if last is not None else 0

    def own_odds(self, chest):
        """As chances de um bau que tem as suas (o gratis, o da Vitoria, o das Chaves, o das Esferas); None: as de todos."""
        if 'chances' not in chest:
            return None
        return (self.control.get('own_odds', {}).get(chest['id']) if self.control else None) or chest['chances']

    def draw(self, prizes, epic, legend, own=None):
        """O numero do premio. epic, legend: quantos baus seguidos sem um. own: as chances so deste bau (sem garantia). (Todas em mil.)"""
        s = self.b.cfg['loja']['sorteio']
        least = 0 if own else 3 if legend + 1 >= s['garantia'][1] else 2 if epic + 1 >= s['garantia'][0] else 0
        odds = [n if k >= least and any(r == k for _, r in prizes) else 0 for k, n in enumerate(own or s['chances'])]
        at, rarity = secrets.randbelow(sum(odds)), 0
        while at >= odds[rarity]:
            at, rarity = at - odds[rarity], rarity + 1
        return secrets.choice([k for k, (_, r) in enumerate(prizes) if r == rarity])

    def open(self, pid, cid, price):
        """price: o que o jogador viu na tela. -> (numero do premio, raridade, e novo, Zeni de volta por um repetido)"""
        with self.b:
            c = next((c for c in self.chests() if c['id'] == cid), None)
            if not c or c.get('so_codigo') or c.get('vitoria'):   # (o da vitoria abre sozinho, no fim da luta)
                raise No('GONE')
            if c['preco'] != price or price < 0:
                raise No('PRICE')
            prizes, had = self.prizes(c), self.got(pid, c)
            if had == (1 << len(prizes)) - 1:
                raise No('OWNED')                                 # (ja tem tudo: o Zeni dele fica com ele)
            done, most = self.today_opened(pid)
            if most and done >= most:
                raise No('LIMIT')
            free = self.free_in(pid, c) == 0                      # (na hora dele)
            if c.get('gratis') and not free:
                raise No('WAIT')
            if c.get('chave') and not self.b.run('UPDATE chest_keys SET n=n-1 WHERE player=? AND item=? AND n>0', pid, c['chave']).rowcount:
                raise No('KEY')
            self.b.run('INSERT OR IGNORE INTO wallets(player) VALUES(?)', pid)
            if not self.b.run('UPDATE wallets SET coins=coins-? WHERE player=? AND coins>=?', price, pid, price).rowcount:
                raise No('COINS')
            n, epic, legend = self.dry(pid, cid)
            k = self.draw(prizes, epic, legend, self.own_odds(c))
            item, rarity = prizes[k]
            new, back, now = not had >> k & 1, 0, self.b.now()
            ref = '%s:%d' % (cid, n + 1)
            self.b.run('INSERT INTO ledger(player,amount,reason,ref,at) VALUES(?,?,?,?,?)', pid, -price, 'FREE' if free else 'CHEST', ref, now)
            if c.get('chave'):
                self.b.run('INSERT INTO chest_keylog(player,item,amount,reason,ref,at) VALUES(?,?,-1,?,?,?)', pid, c['chave'], 'CHEST', ref, now)
            if item[0] == 'Z' and item[1:].isdigit():              # (Zeni, ou uma chave: nunca repetidos)
                self.give(pid, int(item[1:]), 'PRIZE', ref)
            elif self.key(item):
                self.give_key(pid, item, 'PRIZE', ref)
            elif new:
                self.b.run('INSERT INTO owned VALUES(?,?,?)', pid, item, now)
                pack = item.partition(':')[0]
                if pack != item and self.parts(pid, pack) == sum(1 << k for k in self.who(pack)):
                    self.b.run('INSERT INTO owned VALUES(?,?,?)', pid, pack, now)
            else:
                self.b.run('INSERT OR IGNORE INTO copies VALUES(?,?,0)', pid, item)      # (o repetido vira mais uma copia, nao Zeni)
                self.b.run('UPDATE copies SET n=n+1 WHERE player=? AND item=?', pid, item)
            self.b.run('INSERT OR REPLACE INTO chests VALUES(?,?,?,?,?)', pid, cid, n + 1, 0 if rarity >= 2 else epic + 1, 0 if rarity == 3 else legend + 1)
        return k, rarity, new, back

    # ---- os codigos (no banco fica so o resumo: quem le o banco nao descobre nenhum)
    def make_code(self, what, uses, days, text=''):
        """what: o id de um item, ou quantas moedas. uses: quantas contas podem usar. -> o codigo (so aparece aqui)"""
        coins = int(what) if what.isdigit() else 0
        if not coins and not self.key(what) and not any(i['id'] == what for i in self.b.cfg['loja']['itens']):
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
            if c['item'] and self.key(c['item']):
                self.give_key(pid, c['item'], 'CODE', h[:16])
                name = self.key(c['item'])['nome']
            elif c['item']:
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

    def wear(self, pid, slot, item, chr=None):
        """chr: so este lutador (cada um tem o seu traje; item vazio: a roupa do jogo). Sem ele, o traje vale para todos."""
        if chr is not None and (slot != 'SKINS' or not 0 <= chr < FIGHTERS):
            raise No('GONE')
        if item:
            i = next((i for i in self.b.cfg['loja']['itens'] if i['id'] == item), None)
            if not i or i['cat'] != slot or not self.parts(pid, item) or (chr is not None and not self.parts(pid, item) >> chr & 1):
                raise No('NOTYOURS')
        if chr is not None:
            slot = '%s:%d' % (slot, chr)
        elif slot == 'SKINS':
            self.b.run("DELETE FROM worn WHERE player=? AND slot LIKE 'SKINS:%'", pid)
        if item or chr is not None:
            self.b.run('INSERT INTO worn VALUES(?,?,?) ON CONFLICT(player,slot) DO UPDATE SET item=excluded.item', pid, slot, item)
        else:
            self.b.run('DELETE FROM worn WHERE player=? AND slot=?', pid, slot)

    def number(self, pid, slot, letter):
        """O numero que o jogo conhece do que a conta usa (o "icone" do item: S2, A6, M3); 0: nada."""
        worn = self.worn(pid).get(slot)
        i = next((i for i in self.b.cfg['loja']['itens'] if i['id'] == worn), None)
        return int(i['icone'][1:]) if i and i.get('icone', '-')[0] == letter else 0

    def look(self, pid):
        """(traje, aura) que a conta usa; 0: nenhum."""
        return self.number(pid, 'SKINS', 'S'), self.number(pid, 'AURAS', 'A')

    def look_on(self, pid, chr):
        """O traje que a conta usa, se ela o tem para este lutador; 0: nenhum."""
        return self.suits(pid)[chr] if 0 <= chr < FIGHTERS else 0

    def suits(self, pid):
        """O numero do traje de cada lutador; 0: a roupa do jogo."""
        worn, parts = self.worn(pid), {}
        icon = {i['id']: int(i['icone'][1:]) for i in self.b.cfg['loja']['itens'] if i.get('icone', '-')[0] == 'S'}
        on = [worn.get('SKINS:%d' % k, worn.get('SKINS')) for k in range(FIGHTERS)]
        for i in set(on):
            parts[i] = self.parts(pid, i) if i in icon else 0
        return [icon[i] if parts[i] >> k & 1 else 0 for k, i in enumerate(on)]

    def suits_line(self, pid):
        """O mesmo, dois digitos (hex) para cada um; vazio: ninguem usa nada."""
        s = self.suits(pid)
        return ''.join('%02x' % n for n in s) if any(s) else ''

    def magic(self, pid):
        """A cor das magias que a conta usa; 0: a do jogo."""
        return self.number(pid, 'MAGICS', 'M')

    def skins(self, pid):
        """Os trajes que a conta tem: o bit n e o do "icone" Sn. (Ate o 15: dos que vem depois, diz some)"""
        out = 0
        for i in self.b.cfg['loja']['itens']:
            if i['cat'] == 'SKINS' and i.get('icone', '-')[0] == 'S' and int(i['icone'][1:]) < 16 and self.has(pid, i['id']):
                out |= 1 << int(i['icone'][1:])
        return out

    def some(self, pid):
        """[(numero do traje, lutadores)] dos pacotes de que a conta tem so uma parte, e dos de numero depois do 15, inteiros ou nao."""
        have = {r['item'].partition(':')[0] for r in self.b.all("SELECT item FROM owned WHERE player=? AND item LIKE '%:%'", pid)}
        return [(int(i['icone'][1:]), self.parts(pid, i['id'])) for i in self.b.cfg['loja']['itens'] if i.get('icone', '-')[0] == 'S'
                and ((i['id'] in have and not self.has(pid, i['id'])) or (int(i['icone'][1:]) > 15 and self.has(pid, i['id'])))]

    def worn(self, pid):
        return {r['slot']: r['item'] for r in self.b.all('SELECT * FROM worn WHERE player=?', pid)}
