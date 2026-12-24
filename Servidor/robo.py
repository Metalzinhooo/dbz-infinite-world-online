"""A ponte com o bot do Discord (Radar Z), que roda no mesmo aparelho. Os dois so trocam arquivos, em dados/bot:
  estado.json        o bot escreve: se esta vivo, os canais, quem ligou a conta, as esferas, o que ele postou
  ordens/<id>.json   o painel manda, o bot faz e apaga
  premios/<id>.json  o bot escreve quando alguem pega um premio: {"id", "solto", "conta", "discord", "quem"}
O bot nunca diz o que a pessoa ganha: diz de qual premio solto ela pegou. O que ele vale, quantos podem pegar e ate quando
esta aqui (bot_drops), e cada conta recebe uma vez so (bot_claims)."""
import json
import logging
import os
import re
import secrets
import time
import unicodedata

ID = re.compile(r'[A-Za-z0-9_-]{1,60}\Z')
ALIVE_S, LATE_S = 90, 900                                         # (sem noticia do bot; um premio pego no ultimo segundo ainda vale)
SCHEMA = '''
CREATE TABLE IF NOT EXISTS bot_drops(id TEXT PRIMARY KEY, at INT NOT NULL, until INT NOT NULL, channel TEXT NOT NULL, item TEXT NOT NULL, n INT NOT NULL,
  name TEXT NOT NULL, people INT NOT NULL, who TEXT NOT NULL, ended INT NOT NULL DEFAULT 0);
CREATE TABLE IF NOT EXISTS bot_claims(id TEXT NOT NULL, player TEXT NOT NULL, at INT NOT NULL, discord TEXT NOT NULL, who TEXT NOT NULL, PRIMARY KEY(id, player));
CREATE UNIQUE INDEX IF NOT EXISTS bot_claims_d ON bot_claims(id, discord);
CREATE INDEX IF NOT EXISTS bot_claims_p ON bot_claims(player, at);
'''
log = logging.getLogger('salas')


def plain(t):
    """Como o jogo sabe mostrar."""
    t = unicodedata.normalize('NFD', t)
    return ''.join(c for c in t if ' ' <= c <= '~' and c != '|').strip()


class Robot:
    def __init__(self, server, folder):
        self.s, self.b, self.folder = server, server.bank, folder
        self.b.db.executescript(SCHEMA)
        self.told, self.seen = {}, None

    # ---- o que o bot conta
    def state(self):
        """-> (o que o bot escreveu, ha quantos segundos); ({}, None): nunca escreveu."""
        path = os.path.join(self.folder, 'estado.json')
        try:
            st = os.stat(path)
            if self.seen != (st.st_mtime_ns, st.st_size):
                with open(path, encoding='utf-8') as f:
                    told = json.loads(f.read(4 << 20))
                if not isinstance(told, dict):
                    raise ValueError
                self.told, self.seen = told, (st.st_mtime_ns, st.st_size)
            return self.told, max(0, int(time.time() - st.st_mtime))
        except (OSError, ValueError):
            return {}, None

    def alive(self):
        age = self.state()[1]
        return age is not None and age < ALIVE_S

    def told_of(self, pid):
        """Quem e essa conta no Discord -> {'user', 'name', 'spheres'} ou None"""
        told = self.state()[0]
        user = next((u for u, a in told.get('vinculos', {}).items() if a == pid), None)
        return user and {'user': user, 'name': told.get('nomes', {}).get(user, ''), 'spheres': told.get('esferas', {}).get(user, 0)}

    # ---- o que o painel manda
    def order(self, what, **data):
        folder = os.path.join(self.folder, 'ordens')
        os.makedirs(folder, exist_ok=True)
        ref = '%d-%s' % (time.time_ns() // 1000000, secrets.token_hex(4))
        path = os.path.join(folder, ref + '.json')
        with open(path + '.tmp', 'w', encoding='utf-8') as f:
            json.dump({'id': ref, 'faz': what, **data}, f)
        os.replace(path + '.tmp', path)
        return ref

    def drop(self, channel, item, n, name, picture, people, minutes, words, fights, who):
        """Solta um premio num canal. item: 'Z' (Zeni), uma chave ou um item. -> o id dele"""
        ref, now = secrets.token_hex(6), self.b.now()
        until = now + minutes * 60
        self.b.run('INSERT INTO bot_drops(id,at,until,channel,item,n,name,people,who) VALUES(?,?,?,?,?,?,?,?,?)', ref, now, until, channel, item, n, name, people, who)
        try:
            self.order('solta', solto=ref, canal=channel, item=item, premio=name, foto=picture, pessoas=people, ate=until, texto=words, lutas=fights)
        except OSError:                                           # (sem a ordem ninguem o ve: nao fica a venda de ninguem)
            self.b.run('DELETE FROM bot_drops WHERE id=?', ref)
            raise
        return ref

    def stop(self, ref):
        self.b.run('UPDATE bot_drops SET ended=1 WHERE id=?', ref)
        self.order('encerra', solto=ref)

    def drops(self, most=30):
        told = self.state()[0].get('soltos', {})
        out = []
        for d in self.b.all('SELECT * FROM bot_drops ORDER BY at DESC, rowid DESC LIMIT ?', most):
            got = self.b.all('SELECT c.*, p.name FROM bot_claims c LEFT JOIN players p ON p.id=c.player WHERE c.id=? ORDER BY c.at', d['id'])
            over = d['ended'] or d['until'] <= self.b.now() or len(got) >= d['people']
            out.append({**dict(d), 'open': not over, 'posted': told.get(d['id'], ''), 'claims': [{'id': c['player'], 'name': c['name'] or '?', 'at': c['at'], 'who': c['who']} for c in got]})
        return out

    # ---- de poucos em poucos segundos
    def step(self):
        """-> quantos premios entregou"""
        self.auto()
        folder = os.path.join(self.folder, 'premios')
        if not os.path.isdir(folder):
            return 0
        given = 0
        for name in sorted(os.listdir(folder))[:50]:
            if name.endswith('.json'):
                given += self.one(name[:-5], os.path.join(folder, name))
        return given

    def one(self, ref, path):
        b = self.b
        try:
            with open(path, encoding='utf-8') as f:
                q = json.loads(f.read(2000))
            pid, user, who = q['conta'], q['discord'], q['quem']
            if not ID.match(ref) or q['id'] != ref or not all(isinstance(x, str) for x in (pid, user, who, q['solto'])):
                raise ValueError('pedido invalido')
            d = b.one('SELECT * FROM bot_drops WHERE id=?', q['solto'])
            if not d:
                raise ValueError('esse premio nao existe')
            if not b.one('SELECT 1 FROM players WHERE id=? AND banned=0', pid):
                raise ValueError('essa conta nao pode receber')
        except (OSError, ValueError, KeyError, TypeError) as e:
            log.warning('bot: o pedido %s foi posto de lado: %s', ref[:60], e)
            try:
                os.replace(path, path + '.ruim')
            except OSError:
                pass
            return 0
        ok = 0
        with b:
            free = b.one('SELECT COUNT(*) FROM bot_claims WHERE id=?', d['id'])[0] < d['people'] and b.now() < d['until'] + LATE_S
            if free and b.run('INSERT OR IGNORE INTO bot_claims VALUES(?,?,?,?,?)', d['id'], pid, b.now(), user[:30], who[:60]).rowcount:
                self.pay(pid, d)
                ok = 1
        os.remove(path)                                            # (ja guardado: se isto falhar, a mesma conta nao recebe de novo)
        if ok:
            log.info('bot: %s ganhou %s (%s)', pid, d['name'], d['id'])
            if p := self.s.players.get(pid):
                self.s.mail.deliver(p)
        return ok

    def pay(self, pid, d):
        """(dentro de uma transacao)"""
        shop, ref = self.b.shop, 'bot:' + d['id']
        if d['item'] == 'Z':
            shop.give(pid, d['n'], 'DISCORD', ref)
        elif shop.key(d['item']):
            shop.give_key(pid, d['item'], 'DISCORD', ref, d['n'])
        else:
            self.b.run('INSERT OR IGNORE INTO owned VALUES(?,?,?)', pid, d['item'], self.b.now())
        self.s.mail.send(pid, 'VOCE GANHOU UM PREMIO NO DISCORD!', plain(d['name']).upper(), ref)

    # ---- os que se repetem sozinhos: control 'bot_auto'
    def auto(self):
        rows = self.s.control.get('bot_auto', [])
        due = [r for r in rows if r['on'] and self.b.now() >= r['next']]
        if not due or not 10 <= time.localtime(self.b.now()).tm_hour < 23 or not self.alive():
            return
        for r in due:
            self.drop(r['channel'], r['item'], r['n'], r['name'], r['picture'], r['people'], r['minutes'], r['words'], r['fights'], 'sozinho')
        self.s.control.put('bot_auto', [{**r, 'next': self.b.now() + r['every'] * 3600} if r in due else r for r in rows])

    def account(self, pid):
        """O que o perfil de uma conta mostra: quem ela e no Discord e o que ja ganhou la."""
        won = [{'at': r['at'], 'item': r['item'], 'n': r['n'], 'name': r['name']} for r in self.b.all(
            'SELECT c.at, d.item, d.n, d.name FROM bot_claims c JOIN bot_drops d ON d.id=c.id WHERE c.player=? ORDER BY c.at DESC LIMIT 30', pid)]
        won += [{'at': r['at'], 'item': r['item'], 'n': r['amount'], 'name': '7 esferas'} for r in self.b.all(
            "SELECT * FROM chest_keylog WHERE player=? AND reason='SPHERES' ORDER BY id DESC LIMIT 10", pid)]
        return {'who': self.told_of(pid), 'known': self.state()[1] is not None, 'won': sorted(won, key=lambda r: -r['at'])[:30]}
