"""O painel do dono do servidor: o que o app de administracao (projeto/Painel) pergunta e manda.

Uma conexao, na mesma porta e pelo mesmo tunel do jogo, que comeca com uma destas linhas:
  ADMIN 1 PAIR CODIGO|APARELHO   -> {"ok":..., "key": chave}   o codigo vem de "python3 admin.py painel": 15 minutos, um uso
  ADMIN 1 KEY CHAVE              -> {"ok":...}
Depois, um pedido por linha, {"n": numero, "q": nome, ...}, e uma resposta por linha, {"n": numero, "ok": ...} ou {"n":, "no": motivo}.
No banco ficam so os resumos do codigo e das chaves. Nenhuma resposta leva senha, chave de conta ou endereco de jogador.
Tudo o que muda alguma coisa fica escrito em panel_log, com o aparelho que pediu."""
import asyncio
import base64
import collections
import gzip
import hashlib
import json
import logging
import os
import secrets
import shutil
import sqlite3
import time
import unicodedata
import re

import agenda
import tune
import avisos
import comandos
import controle
import emoji
from banco import ALPHABET, digest, hash_pass
from lobby import Lobby
from rede import line
from sessao import TITLE, good_name

DAY = 86400
QUIET_S = 60
PAGE = 30
PAIR_S = 900
PART = 48 << 10                                                   # (cada pedaco da copia das contas)
LINE = 16384                                                      # (o maior pedido do app, em bytes)
SLOT = 600                                                        # (o movimento e guardado de 10 em 10 minutos: o maximo de cada um)
SCHEMA = '''
CREATE TABLE IF NOT EXISTS panel_codes(hash TEXT PRIMARY KEY, until INT NOT NULL);
CREATE TABLE IF NOT EXISTS panel_keys(hash TEXT PRIMARY KEY, name TEXT NOT NULL, made INT, seen INT);
CREATE TABLE IF NOT EXISTS panel_log(id INTEGER PRIMARY KEY, at INT, who TEXT, what TEXT);
CREATE TABLE IF NOT EXISTS panel_online(at INTEGER PRIMARY KEY, people INT NOT NULL, fights INT NOT NULL);
CREATE TABLE IF NOT EXISTS panel_refs(ref TEXT PRIMARY KEY, at INT);
CREATE INDEX IF NOT EXISTS matches_at ON matches(at);
CREATE INDEX IF NOT EXISTS players_created ON players(created);
CREATE INDEX IF NOT EXISTS players_seen ON players(seen);
'''
ONLY = {'POSTBOY': 12, 'RANGER': 9, 'MONK': 11, 'SNOWVEGETA': 7, 'BASALT': 30}         # (skins de um lutador so: o da foto; as outras, o Goku)
ORDERS = {'new': 'p.created DESC', 'seen': 'p.seen DESC', 'coins': 'coins DESC', 'fights': 'p.w+p.l+p.d DESC', 'name': 'p.name'}
log = logging.getLogger('salas')


def pair_code(bank):
    """Um codigo novo para ligar um aparelho; os anteriores deixam de valer."""
    bank.db.executescript(SCHEMA)
    code = ''.join(secrets.choice(ALPHABET) for _ in range(12))
    with bank:
        bank.run('DELETE FROM panel_codes')
        bank.run('INSERT INTO panel_codes VALUES(?,?)', digest(code), bank.now() + PAIR_S)
    return '-'.join(code[i:i + 4] for i in (0, 4, 8))


class No(Exception):
    """Um pedido recusado, com o motivo para mostrar."""


class Memory(logging.Handler):
    """As ultimas linhas do registro, para o app."""
    def __init__(self):
        super().__init__()
        self.lines = collections.deque(maxlen=200)

    def emit(self, r):
        self.lines.append((int(r.created), r.getMessage()[:200]))


def first(*paths):
    """O numero do primeiro arquivo que da para ler (o Android esconde alguns)."""
    for p in paths:
        try:
            with open(p) as f:
                return int(f.read())
        except (OSError, ValueError):
            pass


def machine(path):
    """O aparelho: so o que ele deixa ver."""
    out = {}
    try:
        with open('/proc/meminfo') as f:
            m = {k: int(v.split()[0]) for k, _, v in (l.partition(':') for l in f)}
        out['ram'] = [round((m['MemTotal'] - m['MemAvailable']) / 1024), round(m['MemTotal'] / 1024)]
    except (OSError, KeyError, ValueError, IndexError):
        pass
    if path != ':memory:':
        try:
            d = shutil.disk_usage(os.path.dirname(os.path.abspath(path)))
            out['disk'], out['db'] = [d.used >> 20, d.total >> 20], round(os.path.getsize(path) / 1048576, 1)
        except OSError:
            pass
    power = '/sys/class/power_supply/battery/'
    if (b := first(power + 'capacity')) is not None:
        out['battery'] = b
    if (t := first(power + 'temp')) is not None:
        out['temp'] = t / 10
    return out


def copy(source, path):
    """(noutra thread, por outra conexao: as lutas nao esperam pelo disco)"""
    a, b = sqlite3.connect(source, timeout=30), sqlite3.connect(path)
    try:
        a.backup(b)
    finally:
        a.close(), b.close()


def packed(source, path):
    """Uma copia conferida e comprimida, para o app levar -> (resumo, tamanho)"""
    raw = path + '.db'
    copy(source, raw)
    try:
        d = sqlite3.connect(raw)
        try:
            if d.execute('PRAGMA integrity_check').fetchone()[0] != 'ok':
                raise sqlite3.DatabaseError('a copia saiu com defeito')
        finally:
            d.close()
        with open(raw, 'rb') as f, gzip.open(path + '.nova', 'wb', 6) as g:
            shutil.copyfileobj(f, g)
    finally:
        os.remove(raw)
    os.replace(path + '.nova', path)
    with open(path, 'rb') as f:
        return hashlib.sha256(f.read()).hexdigest(), os.path.getsize(path)


def supervised():
    """Se o processo parar, o runit o liga de novo? (sem isso, reiniciar pelo app seria desligar)"""
    try:
        with open('/proc/%d/comm' % os.getppid()) as f:
            return f.read().strip() == 'runsv'
    except OSError:
        return False


PLAIN = str.maketrans({'‘': "'", '’': "'", '“': '"', '”': '"', '–': '-', '—': '-', '…': '...'})


def spoken(v, most=250):
    """Um texto que o jogo sabe mostrar: os acentos (Latin-1) e os emojis de emoji.py."""
    t = unicodedata.normalize('NFC', v).translate(PLAIN) if isinstance(v, str) else v
    t = text(t, most)
    if not t or not t.replace('\ufe0f', '').isprintable() or any(ord(c) > 255 and c not in emoji.CHARS for c in t.replace('\ufe0f', '')) or '|' in t:
        raise No('Escreva até %d letras; emoji, só os do jogo.' % most)
    return t


def text(v, most):
    if not isinstance(v, str) or len(v) > most:
        raise No('Texto inválido.')
    return v.strip()


def number(v, low, high):
    if isinstance(v, bool) or not isinstance(v, int) or not low <= v <= high:
        raise No('Número fora do limite (%d a %d).' % (low, high))
    return v


class Panel(agenda.jobs(No, spoken, text, number)):
    def __init__(self, server, path):
        self.s, self.b, self.path, self.since = server, server.bank, path, time.time()
        self.b.db.executescript(SCHEMA + agenda.SCHEMA)
        self.memory, self.stats, self.stats_at, self.copied = Memory(), None, -99, -99
        self.pack, self.packing = None, asyncio.Lock()            # (a copia que o app esta levando)
        self.restart = None                                       # (salas.main poe aqui como parar)
        self.seed_visits()
        log.addHandler(self.memory)

    # ---- a conexao
    async def serve(self, conn, rest, ip):
        def say(o):
            conn.write((json.dumps(o, separators=(',', ':')) + '\n').encode())
        version, _, rest = rest.partition(' ')
        how, _, rest = rest.partition(' ')
        if version != '1':
            say({'no': 'version'})
            return await conn.drain()
        key = ('painel', ip)
        if wait := self.s.tries(key, 8):
            say({'no': 'wait', 'wait': wait})
            return await conn.drain()
        me = self.pair(rest) if how == 'PAIR' else self.enter(rest) if how == 'KEY' else None
        if not me:
            self.s.wrong[key].append(time.monotonic())
            log.info('painel: entrada recusada')
            say({'no': 'key'})
            return await conn.drain()
        hashed, who, token = me
        say({'ok': 1, 'device': who, **({'key': token} if token else {})})
        while True:
            await conn.drain()
            try:
                q = json.loads(await line(conn.r, QUIET_S, LINE))
            except ValueError:
                return
            if not isinstance(q, dict):
                return
            # (tirar o aparelho vale na hora, tambem para a conexao que ja estava aberta)
            if not self.b.one('SELECT 1 FROM panel_keys WHERE hash=?', hashed):
                say({'n': q.get('n'), 'no': 'key'})
                return await conn.drain()
            say({'n': q.get('n'), **await self.answer(q, who, hashed)})

    async def answer(self, q, who, hashed):
        fn = getattr(self, 'q_' + q['q'], None) if isinstance(q.get('q'), str) else None
        if not fn:
            return {'no': 'Este servidor ainda não conhece esse pedido.'}
        self.who, self.hashed = who, hashed
        try:
            out = fn(q)
            return {'ok': await out if asyncio.iscoroutine(out) else out}
        except No as e:
            return {'no': str(e)}
        except (KeyError, TypeError, ValueError):
            return {'no': 'Pedido inválido.'}
        except Exception:                                         # (um defeito aqui nunca chega as lutas)
            log.exception('erro no painel')
            return {'no': 'Deu erro no servidor. Veja o registro.'}

    # ---- as telas do app, sem APK novo: os arquivos de painel_app/ (Painel/enviar_telas.ps1 os manda para ca)
    screens = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'painel_app')

    def q_screen(self, q):
        """A pagina do app, se a de la for outra, e as fotos que mudaram desde o APK (nome -> marca)."""
        try:
            with open(os.path.join(self.screens, 'app.html'), 'rb') as f:
                page = f.read()
        except OSError:
            return {}
        try:
            with open(os.path.join(self.screens, 'base.json'), encoding='utf-8') as f:
                base = json.load(f)
        except (OSError, ValueError):
            base = {}
        photos, folder = {}, os.path.join(self.screens, 'fotos')
        for name in sorted(os.listdir(folder)) if os.path.isdir(folder) else ():
            with open(os.path.join(folder, name), 'rb') as f:
                mark = hashlib.sha1(f.read()).hexdigest()
            if base.get(name) != mark:
                photos[name] = mark[:8]
        v = hashlib.sha1(page).hexdigest()
        return {'v': v, 'photos': photos, **({} if q.get('have') == v else {'html': page.decode('utf-8')})}

    def q_photo(self, q):
        name = q['name']
        if not isinstance(name, str) or not re.fullmatch(r'[\w-]{1,40}[.](jpg|png)', name):
            raise No('Foto inválida.')
        try:
            with open(os.path.join(self.screens, 'fotos', name), 'rb') as f:
                return {'data': base64.b64encode(f.read()).decode()}
        except OSError:
            raise No('Não tenho essa foto.')

    def pair(self, rest):
        code, _, name = rest.partition('|')
        h = digest(''.join(c for c in code.upper() if c.isalnum()))
        name = ''.join(c for c in name if c.isprintable())[:24].strip() or 'Celular'
        with self.b:
            if not self.b.run('DELETE FROM panel_codes WHERE hash=? AND until>?', h, self.b.now()).rowcount:
                return None
            token = secrets.token_hex(32)
            self.b.run('INSERT INTO panel_keys VALUES(?,?,?,?)', digest(token), name, self.b.now(), self.b.now())
        self.note('ligou este aparelho', name)
        return digest(token), name, token

    def enter(self, token):
        h = digest(token)
        k = self.b.one('SELECT * FROM panel_keys WHERE hash=?', h)
        if not k:
            return None
        self.b.run('UPDATE panel_keys SET seen=? WHERE hash=?', self.b.now(), h)
        return h, k['name'], ''

    def note(self, what, who=''):
        who = who or self.who
        self.b.run('INSERT INTO panel_log(at,who,what) VALUES(?,?,?)', self.b.now(), who, what)
        self.b.run('DELETE FROM panel_log WHERE id<=(SELECT MAX(id) FROM panel_log)-1000')
        log.info('painel (%s): %s', who, what)

    def person(self, q):
        p = self.b.player(q['id'])
        if not p:
            raise No('Essa conta não existe.')
        return p

    # ---- quantas pessoas ao longo do tempo
    def sample(self):
        """(a cada minuto, pelo relogio do servidor)"""
        at = self.b.now() // SLOT * SLOT
        self.b.run('INSERT INTO panel_online VALUES(?,?,?) ON CONFLICT(at) DO UPDATE SET people=MAX(people,excluded.people), fights=MAX(fights,excluded.fights)',
                   at, len(self.s.players), len(self.fights()))
        self.b.run('DELETE FROM panel_online WHERE at<?', at - 90 * DAY)

    def busy(self):
        now = self.b.now()
        hour = now // 3600 * 3600
        seen = dict(tuple(r) for r in self.b.all('SELECT at/3600*3600, MAX(people) FROM panel_online WHERE at>=? GROUP BY 1', hour - 23 * 3600))
        peak = self.b.one('SELECT people, at FROM panel_online ORDER BY people DESC, at DESC LIMIT 1')
        return {'hours': [[h, seen.get(h, 0)] for h in range(hour - 23 * 3600, hour + 1, 3600)], 'peak': [peak['people'], peak['at']] if peak else [0, 0]}

    # ---- a tela inicial
    def q_home(self, q):
        s, b = self.s, self.b
        if time.monotonic() - self.stats_at > 20:
            self.stats, self.stats_at = self.count(), time.monotonic()
        season = b.one('SELECT * FROM seasons WHERE n=?', b.season)
        return {**self.stats, **self.busy(), 'online': len(s.players), 'fighting': sum(bool(p.match) for p in s.players.values()), 'matches': len(self.fights()),
                'queue': len(s.queue), 'rooms': len(s.rooms), 'lobbies': sum(bool(l.members) for l in s.lobbies.values()),
                'latest': [self.brief(p) for p in b.all('SELECT * FROM players ORDER BY created DESC, rowid DESC LIMIT 5')],
                'season': [season['n'], max(0, season['end'] - b.now())], 'state': self.state()}

    def machine(self):
        return machine(self.path)

    def state(self):
        """O que esta diferente do normal agora: a tela inicial avisa."""
        c, m, copies = self.s.control, self.machine(), self.copies()
        maint = c.get('maint') or {}
        return {'closed': c.closed(), 'maint': [maint['at'], maint['until']] if maint else None, 'doors': c.get('doors', []), 'mail': self.s.mail.unread(), 'reports': self.s.reports.waiting(), 'event': c.event(), 'promo': c.promo(),
                'battery': m.get('battery'), 'temp': m.get('temp'), 'free': m['disk'][1] - m['disk'][0] if 'disk' in m else None,
                'copy': copies[0][0] if copies else 0, 'folder': bool(self.folder()), 'load': list(c.load)[-1:] or None}

    def count(self):
        b, shop = self.b, self.b.shop
        today = shop.today()
        since = shop.day_start(today - 13)
        off = shop.day_start(0)
        new = dict(tuple(r) for r in b.all('SELECT (created-?)/86400, COUNT(*) FROM players WHERE created>=? GROUP BY 1', off, since))
        fights = dict(tuple(r) for r in b.all('SELECT (at-?)/86400, COUNT(*) FROM matches WHERE at>=? AND winner>-2 GROUP BY 1', off, since))
        return {'accounts': b.one('SELECT COUNT(*) FROM players')[0], 'active': b.one('SELECT COUNT(*) FROM players WHERE seen>=?', shop.day_start(today))[0],
                'days': [[shop.day_start(d) + DAY // 2, new.get(d, 0), fights.get(d, 0)] for d in range(today - 13, today + 1)]}

    def fights(self):
        return [m for m in self.s.matches.values() if not m.over]

    def brief(self, p):
        return {'face': self.look(p['id']), 'id': p['id'], 'name': p['name'], 'created': p['created'], 'seen': p['seen'], 'on': p['id'] in self.s.players, 'banned': p['banned']}

    def look(self, pid):
        """[lutador, traje] que representa a conta nas listas: o do perfil ou o que ela mais usa, com a roupa dele."""
        c = self.b.face(pid)
        if c < 0:
            c = self.b.favourite(pid)[0]
        return [c, self.b.shop.suits(pid)[c]] if 0 <= c < 42 else [-1, 0]

    def doing(self, p):
        if p.match:
            return 'fight', ' x '.join(p.match.names())
        if p.seat:
            return {'C': 'casual', 'R': 'ranked', 'H': 'room', 'J': 'room'}.get(p.seat.kind, 'casual'), ''
        if p.watching:
            return 'watch', ' x '.join(p.watching.names())
        return ('lobby', p.lobby.name) if p.lobby else ('menu', '')

    def q_live(self, q):
        s, now = self.s, time.monotonic()
        people = []
        for p in sorted(s.players.values(), key=lambda p: p.name):
            what, more = self.doing(p)
            people.append({'id': p.pid, 'name': p.name, 'face': self.look(p.pid), 'region': p.region, 'ping': round(p.rtt), 'doing': what, 'more': more})
        return {'people': people[:300],
                'matches': [{'id': m.mid, 'kind': m.kind, 'names': m.names(), 'chars': m.chars, 'secs': m.seconds(), 'watch': len(m.watchers), 'title': m.title}
                            for m in self.fights()[:100]],
                'rooms': [{'id': r.rid, 'code': r.code, 'name': r.name, 'host': r.seat.p.name, 'public': r.public, 'locked': bool(r.password), 'busy': bool(r.match),
                           'secs': int(now - r.seat.since)} for r in list(s.rooms.values())[:100]],
                'lobbies': [{'code': l.code, 'fixed': l.fixed, 'name': l.name, 'size': l.size, 'private': l.private, 'people': [m.p.name for m in l.members.values()]} for l in s.lobbies.values() if l.members]}

    def q_endmatch(self, q):
        m = self.s.matches.get(q['id'])
        if not m or m.over:
            raise No('Essa luta já acabou.')
        m.finish(-1, 'servidor')
        self.note('encerrou a luta %s (%s x %s)' % (m.mid, *m.names()))

    def q_closeroom(self, q):
        r = self.s.rooms.get(q['id'])
        if not r or not r.open():
            raise No('Essa sala já fechou ou já começou.')
        r.seat.conn.close()
        self.s.leave_seat(r.seat)
        self.note('fechou a sala %s de %s' % (r.name, r.seat.p.name))

    def q_chat(self, q):
        """O chat dos lobbies abertos a todos. O dos privados nao sai daqui: so se diz que existem."""
        ls = [l for l in self.s.lobbies.values() if l.members or l.chat]
        return {'lobbies': [{'code': l.code, 'name': l.name, 'people': len(l.members), 'lines': [list(c) for c in l.chat]} for l in ls if not l.private],
                'private': sum(l.private for l in ls)}

    # ---- o que ja aconteceu
    def q_matches(self, q):
        """Todas as lutas guardadas, das mais novas para as mais antigas."""
        page, kind = number(q.get('p', 0), 0, 100000), text(q.get('kind', ''), 1)
        where, a = ['m.winner>-2'], []
        if kind:
            where.append('m.kind=?')
            a.append(kind)
        if q.get('id'):
            where.append('(m.p0=? OR m.p1=?)')
            a += [text(q['id'], 20)] * 2
        where = ' AND '.join(where)
        return {'total': self.b.one('SELECT COUNT(*) FROM matches m WHERE ' + where, *a)[0],
                'rows': [{'match': m['id'], 'fight': m['fight'], 'at': m['at'], 'kind': m['kind'], 'secs': m['secs'], 'ids': [m['p0'], m['p1']], 'names': [m['n0'] or '?', m['n1'] or '?'], 'chars': [m['c0'], m['c1']],
                          'winner': m['winner'], 'reason': m['reason'], 'rp': [m['d0'], m['d1']]}
                         for m in self.b.all('SELECT m.*, a.name n0, o.name n1 FROM matches m LEFT JOIN players a ON a.id=m.p0 LEFT JOIN players o ON o.id=m.p1 '
                                             'WHERE %s ORDER BY m.at DESC, m.rowid DESC LIMIT ? OFFSET ?' % where, *a, PAGE, page * PAGE)]}

    def q_ranking(self, q):
        b, page = self.b, number(q.get('p', 0), 0, 100000)
        out = []
        for i, r in enumerate(b.top('', page, PAGE)):
            k, level = b.rank(r['rp'])[:2]
            out.append({'id': r['player'], 'name': r['name'], 'face': self.look(r['player']), 'pos': page * PAGE + i + 1, 'rp': r['rp'], 'rank': b.cfg['patentes'][k][0], 'level': ('III', 'II', 'I')[level],
                        'w': r['w'], 'l': r['l'], 'd': r['d'], 'region': r['region']})
        return {'season': b.season, 'total': b.one('SELECT COUNT(*) FROM ranks r JOIN players p ON p.id=r.player WHERE r.season=? AND r.placed=1 AND p.banned=0', b.season)[0], 'rows': out}

    def q_stats(self, q):
        """Os numeros do jogo nos ultimos dias pedidos (0: desde sempre)."""
        b, days = self.b, number(q.get('days', 30), 0, 3650)
        since = b.now() - days * DAY if days else 0
        both = ('SELECT c0 c, p0 p, winner=0 won FROM matches WHERE winner>-2 AND at>=? UNION ALL SELECT c1, p1, winner=1 FROM matches WHERE winner>-2 AND at>=?')
        n, secs = b.one('SELECT COUNT(*), COALESCE(SUM(secs),0) FROM matches WHERE winner>-2 AND at>=?', since)
        return {'fights': n, 'secs': secs, 'players': b.one('SELECT COUNT(DISTINCT p) FROM (%s)' % both, since, since)[0],
                'chars': [list(r) for r in b.all('SELECT c, COUNT(*), SUM(won) FROM (%s) WHERE c>=0 GROUP BY c ORDER BY 2 DESC, c' % both, since, since)],
                'kinds': [list(r) for r in b.all('SELECT kind, COUNT(*) FROM matches WHERE winner>-2 AND at>=? GROUP BY kind ORDER BY 2 DESC', since)],
                'regions': [list(r) for r in b.all('SELECT region, COUNT(*) FROM players GROUP BY region ORDER BY 2 DESC')],
                'coins': b.one('SELECT COALESCE(SUM(coins),0) FROM wallets')[0],
                'hours': [list(r) for r in b.all('SELECT at/3600%24, COUNT(*) FROM matches WHERE winner>-2 AND at>=? GROUP BY 1', since)],
                'back': b.one('SELECT COUNT(*), COALESCE(SUM(seen-created>=86400),0) FROM players WHERE created>=? AND created<?', since, b.now() - DAY)[:],
                'money': [list(r) for r in b.all('SELECT reason, SUM(amount), COUNT(*) FROM ledger WHERE at>=? GROUP BY reason ORDER BY ABS(SUM(amount)) DESC', since)],
                'items': [[r['item'], next((i['nome'] for i in b.cfg['loja']['itens'] if i['id'] == r['item']), r['item']), r['n'], r['used']] for r in b.all(
                    'SELECT o.item, COUNT(*) n, (SELECT COUNT(DISTINCT w.player) FROM worn w WHERE w.item=o.item) used FROM owned o WHERE o.at>=? GROUP BY o.item ORDER BY 2 DESC, 1 LIMIT 60', since)]}

    def q_ledger(self, q):
        """As moedas que entraram e sairam: de uma conta, ou de todas."""
        page, a = number(q.get('p', 0), 0, 100000), [text(q['id'], 20)] if q.get('id') else []
        where = 'l.player=?' if a else '1'
        return {'total': self.b.one('SELECT COUNT(*) FROM ledger l WHERE ' + where, *a)[0],
                'rows': [{'id': e['player'], 'name': e['name'] or '?', 'at': e['at'], 'amount': e['amount'], 'reason': e['reason'], 'ref': e['ref'] if e['reason'] == 'BUY' else ''}
                         for e in self.b.all('SELECT l.*, p.name FROM ledger l LEFT JOIN players p ON p.id=l.player WHERE %s ORDER BY l.id DESC LIMIT ? OFFSET ?' % where, *a, PAGE, page * PAGE)]}

    # ---- as contas
    def q_accounts(self, q):
        order, page, find = ORDERS[q.get('o', 'new')], number(q.get('p', 0), 0, 100000), text(q.get('s', ''), 20).upper()
        where, a = ['1'], []
        if find:
            like = find.replace('\\', '\\\\').replace('%', '\\%').replace('_', '\\_')
            where.append("(p.id=? OR p.name LIKE ? ESCAPE '\\')")
            a += [find, '%' + like + '%']
        if q.get('banned'):
            where.append('p.banned=1')
        where = ' AND '.join(where)
        rows = self.b.all('SELECT p.*, COALESCE(w.coins,0) coins FROM players p LEFT JOIN wallets w ON w.player=p.id WHERE %s ORDER BY %s, p.id LIMIT ? OFFSET ?'
                          % (where, order), *a, PAGE, page * PAGE)
        return {'total': self.b.one('SELECT COUNT(*) FROM players p WHERE ' + where, *a)[0], 'size': PAGE,
                'rows': [{**self.brief(p), 'coins': p['coins'], 'fights': p['w'] + p['l'] + p['d']} for p in rows]}

    def q_account(self, q):
        b, p = self.b, self.person(q)
        pid = p['id']
        r = b.one('SELECT * FROM ranks WHERE season=? AND player=?', b.season, pid)
        on, rank = self.s.players.get(pid), None
        if r and r['placed']:
            k, level = b.rank(r['rp'])[:2]
            rank = {'name': b.cfg['patentes'][k][0], 'level': ('III', 'II', 'I')[level], 'rp': r['rp'], 'pos': b.position(r)}
        names, worn = {i['id']: i for i in b.cfg['loja']['itens']}, set(b.shop.worn(pid).values())
        whole = lambda item: names.get(item.partition(':')[0], {'nome': item, 'cat': ''})      # (PACOTE:n: o traje de um lutador so)
        last = []
        for m in b.history(pid, 8):
            i = 0 if m['p0'] == pid else 1
            o = b.player(m['p%d' % (1 - i)])
            last.append({'at': m['at'], 'kind': m['kind'], 'res': 'E' if m['winner'] < 0 else 'V' if m['winner'] == i else 'D', 'rival': o['name'] if o else '?',
                         'chars': [m['c%d' % i], m['c%d' % (1 - i)]], 'rp': m['d%d' % i]})
        k = self.s.control.mark(pid)
        return {**self.brief(p), 'mark': {'ban': k['ban_until'] if p['banned'] else 0, 'mute': k['mute_until'] if k['mute_until'] > b.now() else 0, 'vip': k['vip'], 'note': k['note'], 'strikes': self.s.watch.strikes(pid),
                                         'reports': b.one('SELECT COUNT(*) FROM reports WHERE target=?', pid)[0]},
                'region': p['region'], 'w': p['w'], 'l': p['l'], 'd': p['d'], 'coins': b.shop.wallet(pid)['coins'], 'rank': rank,
                'ranked': [r['w'], r['l'], r['d']] if r else [0, 0, 0], 'locked': b.locked(pid), 'played': b.played(pid), 'favourite': b.favourite(pid),
                'devices': b.one('SELECT COUNT(*) FROM keys WHERE player=?', pid)[0], 'doing': self.doing(on) if on else None,
                'keys': [{'id': k['id'], 'name': k['nome'], 'n': n} for k in b.cfg['loja'].get('chaves', []) for n in [b.shop.keys(pid).get(k['id'], 0)] if n],
                'opened': b.shop.today_opened(pid) if b.cfg['loja'].get('sorteio') else None,
                'items': [{'id': o['item'], 'name': whole(o['item'])['nome'], 'cat': whole(o['item'])['cat'], 'chr': int(o['item'].partition(':')[2] or -1),
                           'at': o['at'], 'worn': o['item'] in worn} for o in b.all('SELECT * FROM owned WHERE player=? ORDER BY at DESC', pid)],
                'suits': b.shop.suits(pid), 'wears': {s: names[i]['icone'] for s, i in b.shop.worn(pid).items() if s in ('AURAS', 'MAGICS') and i in names},
                'chars': self.chars(pid), 'chests': self.opened(pid), 'discord': self.s.robot.account(pid),
                'titles': [[r['season'], r['title']] for r in b.all('SELECT * FROM rewards WHERE player=? ORDER BY season DESC', pid)],
                'seasons': [[r['n'], r['rp'], r['pos'], r['w'], r['l']] for r in b.all('SELECT season n, rp, pos, w, l FROM finals WHERE player=? ORDER BY season DESC LIMIT 12', pid)],
                'last': last, 'face': b.face(pid), 'earned': b.shop.wallet(pid)['earned'], 'title': p['title'],
                'friends': [{'id': f['id'], 'name': f['name'], 'on': f['id'] in self.s.players} for f in b.all(
                    "SELECT p.id, p.name FROM links k JOIN players p ON p.id=k.other WHERE k.player=? AND k.kind='F' ORDER BY p.name", pid)],
                'saves': [[r['name'], r['size'], r['at']] for r in b.all('SELECT name, LENGTH(data) size, at FROM saves WHERE player=? ORDER BY name', pid)],
                'ledger': [{'at': e['at'], 'amount': e['amount'], 'reason': e['reason'], 'ref': e['ref'] if e['reason'] == 'BUY' else ''}
                           for e in b.all('SELECT * FROM ledger WHERE player=? ORDER BY id DESC LIMIT 10', pid)],
                'flags': dict(tuple(f) for f in b.all('SELECT kind, COUNT(*) FROM flags WHERE player=? GROUP BY kind', pid))}

    def chars(self, pid):
        """[lutador, lutas, vitorias], do mais usado ao menos usado."""
        return [list(r) for r in self.b.all('SELECT c, COUNT(*), SUM(won) FROM (SELECT c0 c, winner=0 won FROM matches WHERE p0=? AND winner>-2 UNION ALL '
                                            'SELECT c1, winner=1 FROM matches WHERE p1=? AND winner>-2) WHERE c>=0 GROUP BY c ORDER BY 2 DESC, c', pid, pid)]

    def opened(self, pid):
        """[bau, quantos ja abriu]"""
        return [[r['chest'], r['n']] for r in self.b.all('SELECT chest, n FROM chests WHERE player=? AND n>0 ORDER BY n DESC', pid)]

    def q_coins(self, q):
        p, n = self.person(q), number(q['amount'], -1000000, 1000000)
        if not n:
            raise No('Diga quantas moedas.')
        had = self.b.shop.wallet(p['id'])['coins']
        now = self.b.shop.adjust(p['id'], n, 'painel')
        self.note('%s %d moedas %s %s' % ('deu' if n > 0 else 'tirou', abs(now - had), 'para' if n > 0 else 'de', p['name']))
        return {'coins': now}

    def item(self, q):
        i = next((i for i in self.b.cfg['loja']['itens'] + self.b.cfg['loja'].get('baus', []) if i['id'] == q['item']), None)
        if not i:
            raise No('Esse item não existe.')
        return i

    def thing(self, q, one=False):
        """O que se pode dar: um item ou uma chave de bau."""
        pack, _, chr = q['item'].partition(':')
        if chr:                                                   # (PACOTE:n: o traje de um lutador so)
            i = self.item({'item': pack})
            if not one or i['cat'] != 'SKINS' or not chr.isdecimal() or int(chr) not in self.b.shop.who(pack):
                raise No('Essa skin não se dá separada.')
            return {**i, 'id': '%s:%d' % (pack, int(chr))}
        i = self.b.shop.key(q['item']) or self.item(q)
        if any(c['id'] == i['id'] for c in self.b.cfg['loja'].get('baus', [])):
            raise No('Um baú não se dá: dê a chave dele, um item ou Zeni.')
        return i

    def q_give(self, q):
        p, i = self.person(q), self.thing(q, True)
        if self.b.shop.key(i['id']):
            n = number(q.get('count', 1), 1, 100)
            with self.b:
                self.b.shop.give_key(p['id'], i['id'], 'ADMIN', self.b.shop.next_ref(), n)
            return self.note('deu %d %s para %s' % (n, i['nome'], p['name']))
        pack, _, chr = i['id'].partition(':')
        if self.b.shop.has(p['id'], i['id']) or (chr and self.b.shop.parts(p['id'], pack) >> int(chr) & 1):
            raise No('%s já tem esse item.' % p['name'])
        self.b.run('INSERT INTO owned VALUES(?,?,?)', p['id'], i['id'], self.b.now())
        self.note('deu %s para %s' % (i['nome'], p['name']))

    def q_take(self, q):
        p, item = self.person(q), text(q['item'], 40)
        with self.b:
            if k := self.b.shop.key(item):
                if not self.b.run('UPDATE chest_keys SET n=n-1 WHERE player=? AND item=? AND n>0', p['id'], item).rowcount:
                    raise No('Essa conta não tem essa chave.')
                self.b.run('INSERT INTO chest_keylog(player,item,amount,reason,ref,at) VALUES(?,?,-1,?,?,?)', p['id'], item, 'ADMIN', self.b.shop.next_ref(), self.b.now())
                return self.note('tirou uma %s de %s' % (k['nome'], p['name']))
            if not self.b.run('DELETE FROM owned WHERE player=? AND item=?', p['id'], item).rowcount:
                raise No('Essa conta não tem esse item.')
            self.b.run('DELETE FROM worn WHERE player=? AND item=?', p['id'], item)
        self.note('tirou %s de %s' % (item, p['name']))

    def out(self, pid):
        """Tira alguem do servidor agora. A luta em curso nao conta para ninguem."""
        p = self.s.players.get(pid)
        if not p:
            return False
        if p.match:
            p.match.finish(-1, 'servidor')
        if p.lobby:
            p.lobby.leave(p)
        if p.seat:
            p.seat.conn.close()
            self.s.leave_seat(p.seat)
        for conn in list(p.links):                                # (tambem a que ainda nao disse para que veio)
            conn.close()
        return True

    def q_ban(self, q):
        p, on, days = self.person(q), bool(q['on']), number(q.get('days', 0), 0, 3650)
        with self.b:
            self.b.run('UPDATE players SET banned=? WHERE id=?', int(on), p['id'])
            self.s.control.write(p['id'], 'ban_until', self.b.now() + days * DAY if on and days else 0)
            if not on:                                            # (perdoado: as trapacas de antes nao contam mais)
                self.s.control.write(p['id'], 'clean', self.b.now() + 1)
        if on:
            self.out(p['id'])
        self.note('%s %s%s' % ('baniu' if on else 'desbaniu', p['name'], ' por %d dia(s)' % days if on and days else ''))

    def q_mute(self, q):
        """Sem escrever no chat por um tempo; 0 horas: volta a escrever."""
        p, hours = self.person(q), number(q['hours'], 0, 8760)
        self.s.control.write(p['id'], 'mute_until', self.b.now() + hours * 3600 if hours else 0)
        self.note('silenciou %s por %d hora(s)' % (p['name'], hours) if hours else 'deixou %s escrever no chat' % p['name'])

    def q_vip(self, q):
        p, on = self.person(q), bool(q['on'])
        self.s.control.write(p['id'], 'vip', int(on))
        self.note('%s %s na manutenção' % ('deixou entrar' if on else 'não deixa mais entrar', p['name']))

    def q_remark(self, q):
        """Uma anotacao do dono sobre a conta. So aparece no app."""
        p = self.person(q)
        self.s.control.write(p['id'], 'note', text(q['text'], 300))
        self.note('mudou a anotação de %s' % p['name'])

    def q_rename(self, q):
        p, name = self.person(q), text(q['name'], 11).upper()
        if not good_name(name):
            raise No('O nome tem de 1 a 11 letras sem acento, números, espaço ou . _ ! -')
        if self.b.taken(name, p['id']):
            raise No('Já existe uma conta com esse nome.')
        self.b.run('UPDATE players SET name=? WHERE id=?', name, p['id'])
        if on := self.s.players.get(p['id']):
            on.name = name
            if on.lobby:
                on.lobby.dirty = True
        self.note('mudou o nome de %s para %s' % (p['name'], name))

    def q_logout(self, q):
        p = self.person(q)
        self.b.drop_keys(p['id'])
        self.out(p['id'])
        self.note('tirou %s de todos os aparelhos' % p['name'])

    def q_setrp(self, q):
        p, rp = self.person(q), number(q['rp'], 0, 20000)
        on = self.s.players.get(p['id'])
        if on and on.match and on.match.kind == 'R':
            raise No('%s está em uma ranqueada. Espere a luta acabar.' % p['name'])
        if not self.b.run('UPDATE ranks SET rp=?, peak=MAX(peak,?) WHERE season=? AND player=? AND placed=1', rp, rp, self.b.season, p['id']).rowcount:
            raise No('%s ainda não terminou as lutas de colocação.' % p['name'])
        if on:
            self.s.refresh(on)
        self.note('mudou o RP de %s para %d' % (p['name'], rp))

    def many(self, who):
        if who not in ('all', 'week', 'online'):
            raise No('Pedido inválido.')
        ids = [r['id'] for r in self.b.all('SELECT id FROM players WHERE banned=0 AND seen>=?', self.b.now() - 7 * DAY if who == 'week' else 0)]
        if who == 'online':
            ids = [i for i in ids if i in self.s.players]
        if not ids:
            raise No('Ninguém receberia agora.')
        return ids

    def q_giftall(self, q):
        """Moedas ou um item para muita gente. ref: um nome sorteado pelo app; o mesmo pedido repetido nao paga de novo."""
        ref, ids = text(q['ref'], 24), self.many(q['who'])
        if len(ref) < 8:
            raise No('Pedido inválido.')
        n, coins = 0, number(q['coins'], 1, 100000) if q.get('coins') else 0
        i = None if coins else self.thing(q)
        with self.b:
            for pid in ids:
                if coins:
                    n += bool(self.b.shop.give(pid, coins, 'ADMIN', 'todos:' + ref))
                elif self.b.shop.key(i['id']):
                    n += bool(self.b.shop.give_key(pid, i['id'], 'ADMIN', 'todos:' + ref))
                else:
                    n += self.b.run('INSERT OR IGNORE INTO owned VALUES(?,?,?)', pid, i['id'], self.b.now()).rowcount
        if n:
            self.note('deu %s para %d conta(s)' % ('%d moedas' % coins if coins else i['nome'], n))
        return {'people': n}

    def q_raffle(self, q):
        """Um sorteio entre quem jogou: escolhe, da o premio e avisa por carta. ref: o mesmo pedido repetido nao sorteia de novo."""
        ref, winners, fights = text(q['ref'], 24), number(q['winners'], 1, 50), number(q.get('fights', 0), 0, 1000)
        coins, item, name = self.gift(q)
        if len(ref) < 8 or not (coins or item):
            raise No('Escolha o prêmio do sorteio.')
        ids = [i for i in self.many(q['who']) if (p := self.b.player(i)) and p['w'] + p['l'] + p['d'] + sum(self.b.one(
            'SELECT COALESCE(SUM(w),0), COALESCE(SUM(l),0), COALESCE(SUM(d),0) FROM ranks WHERE player=?', i)) >= fights]
        if item and not self.b.shop.key(item['id']):              # (quem ja tem o item nao tira a vez de outro)
            ids = [i for i in ids if not self.b.shop.has(i, item['id'])]
        if not ids:
            raise No('Ninguém entra nesse sorteio.')
        lucky = secrets.SystemRandom().sample(ids, min(winners, len(ids)))
        with self.b:
            if not self.once(q):
                raise No('Esse sorteio já foi feito. Veja no histórico do painel.')
            for pid in lucky:
                self.s.mail.send(pid, 'VOCE GANHOU O SORTEIO! PARABENS!', name, 'sorteio:' + ref)
                if coins:
                    self.b.shop.give(pid, coins, 'ADMIN', 'sorteio:' + ref)
                elif self.b.shop.key(item['id']):
                    self.b.shop.give_key(pid, item['id'], 'ADMIN', 'sorteio:' + ref)
                else:
                    self.b.run('INSERT OR IGNORE INTO owned VALUES(?,?,?)', pid, item['id'], self.b.now())
        for pid in lucky:
            if p := self.s.players.get(pid):
                self.s.mail.deliver(p)
        out = [self.brief(self.b.player(i)) for i in lucky]
        self.note('sorteou %s entre %d conta(s): %s' % (name, len(ids), ', '.join(p['name'] for p in out)[:200]))
        return {'winners': out, 'among': len(ids)}

    def q_kick(self, q):
        p = self.person(q)
        if not self.out(p['id']):
            raise No('%s não está online.' % p['name'])
        self.note('desconectou %s' % p['name'])

    def q_unlock(self, q):
        p = self.person(q)
        self.b.run('UPDATE players SET locked=0 WHERE id=?', p['id'])
        self.note('liberou %s para as ranqueadas' % p['name'])

    async def q_password(self, q):
        """Para quem esqueceu a senha: uma provisoria, que so aparece nesta resposta. Os aparelhos da conta saem."""
        p, who = self.person(q), self.who
        new = ''.join(secrets.choice('abcdefghjkmnpqrstuvwxyz23456789') for _ in range(10))
        self.b.set_pass(p['id'], await self.s.slow(hash_pass, new, self.b.cfg['contas']['scrypt_n']))
        self.b.drop_keys(p['id'])
        self.note('criou uma senha provisória para %s' % p['name'], who)
        return {'password': new}

    # ---- a loja e os codigos
    def q_items(self, q):
        have = dict(tuple(r) for r in self.b.all('SELECT item, COUNT(*) FROM owned GROUP BY item'))
        c, l = self.s.control, self.b.cfg['loja']
        chests, held = {i['id'] for i in l.get('baus', [])}, dict(tuple(r) for r in self.b.all('SELECT item, COUNT(*) FROM chest_keys WHERE n>0 GROUP BY item'))
        return [{'id': k['id'], 'name': k['nome'], 'cat': 'KEYS', 'kind': 'key', 'price': k.get('preco', 0), 'full': k.get('preco', 0), 'first': k.get('preco', 0), 'secret': 'preco' not in k, 'icon': 'K%d' % n,
                 'owned': held.get(k['id'], 0)} for n, k in enumerate(l.get('chaves', []))] + [
                {'id': i['id'], 'name': i['nome'], 'cat': i['cat'], 'kind': 'chest' if i['id'] in chests else 'item', 'price': c.price(i), 'full': c.get('items', {}).get(i['id'], {}).get('price', i['preco']), 'first': i['preco'],
                 'secret': c.hidden(i), 'owned': have.get(i['id'], 0), 'icon': i.get('icone', ''), 'fits': i.get('lutadores')} for i in self.b.cfg['loja'].get('baus', []) + self.b.cfg['loja']['itens']]

    def q_setitem(self, q):
        """O preco de um item (null: o original) e se ele aparece na loja. Quem ja tem continua com ele."""
        i, c = self.item(q), self.s.control
        items = {k: dict(v) for k, v in c.get('items', {}).items()}
        mine = items.setdefault(i['id'], {})
        if 'price' in q:
            mine.pop('price', None)
            if q['price'] is not None and number(q['price'], 0, 1000000) != i['preco']:
                mine['price'] = q['price']
            self.note('mudou o preço de %s para %d' % (i['nome'], mine.get('price', i['preco'])))
        if 'hide' in q:
            mine.pop('hide', None)
            if bool(q['hide']) != bool(i.get('so_codigo')):
                mine['hide'] = bool(q['hide'])
            if not q['hide'] and i.get('so_codigo'):               # (uma colecao que estreia: Shop.fresh)
                mine.setdefault('born', self.b.now())
            self.note('%s %s' % ('escondeu da loja' if q['hide'] else 'mostrou na loja', i['nome']))
        if not mine:
            del items[i['id']]
        c.put('items', items)

    # ---- o bot do Discord (robo.py): o painel manda, o bot faz
    def q_bot(self, q):
        r, (told, age) = self.s.robot, self.s.robot.state()
        links = told.get('vinculos', {})
        names = {p['id']: p['name'] for p in self.b.all('SELECT id, name FROM players WHERE id IN (%s)' % ','.join('?' * len(links)), *links.values())} if links else {}
        people = [{'user': u, 'who': told.get('nomes', {}).get(u, ''), 'id': a, 'name': names.get(a, '?'), 'spheres': told.get('esferas', {}).get(u, 0)} for u, a in links.items()]
        people += [{'user': u, 'who': told.get('nomes', {}).get(u, ''), 'id': '', 'name': '', 'spheres': n} for u, n in told.get('esferas', {}).items() if u not in links and n]
        return {'age': age, 'alive': r.alive(), 'channels': told.get('canais', []), 'people': sorted(people, key=lambda p: (-p['spheres'], p['name'])), 'set': told.get('ajustes', {}),
                'sphere': {'at': told.get('esfera_em', 0), 'next': told.get('prox_esfera', 0)}, 'answers': told.get('respostas', []), 'posts': told.get('falas', []), 'failed': told.get('falhas', []),
                'drops': r.drops(), 'auto': [{**a} for a in self.s.control.get('bot_auto', [])],
                'today': self.b.one('SELECT COUNT(*) FROM bot_claims WHERE at>=?', self.b.shop.day_start(self.b.shop.today()))[0], 'all': self.b.one('SELECT COUNT(*) FROM bot_claims')[0]}

    def awake(self):
        """O que ele contou; so quando ele esta ligado: uma ordem nao fica esperando para sair fora de hora."""
        if not self.s.robot.alive():
            raise No('O bot está desligado, ou ainda é de uma versão que não conversa com o painel.')
        return self.s.robot.state()[0]

    def channel(self, q):
        c = next((c for c in self.awake().get('canais', []) if c['id'] == q['channel']), None)
        if not c:
            raise No('O bot não vê esse canal.')
        return c

    def words(self, v, most):
        """O que vai para o Discord: com acento e emoji; as mencoes o bot nao deixa passar."""
        t = text(v, most)
        if any(ord(c) < 32 and c != '\n' for c in t):
            raise No('Texto inválido.')
        return t

    def loot(self, q):
        """O premio que se solta num canal -> o que Robot.drop pede"""
        c = self.channel(q)
        if q.get('coins'):
            item, n, name, picture = 'Z', number(q['coins'], 1, 100000), '%s Zeni' % format(q['coins'], ',').replace(',', '.'), ''
        else:
            i = self.thing(q, True)
            item, key = i['id'], self.b.shop.key(i['id'])
            n = number(q.get('count', 1), 1, 20) if key else 1
            shown = text(q.get('name', ''), 80) or i['nome']      # (o nome em portugues, que o app conhece)
            name = '%dx %s' % (n, shown) if n > 1 else shown
            pack, _, chr = item.partition(':')
            picture = 'k%d' % [k['id'] for k in self.b.cfg['loja']['chaves']].index(item) if key else \
                '%s-%s' % (i['icone'][1:], chr or ONLY.get(pack, next(iter(self.b.shop.who(pack))))) if i['cat'] == 'SKINS' else i['icone'].lower()
        return {'channel': c['id'], 'item': item, 'n': n, 'name': name, 'picture': picture, 'people': number(q['people'], 1, 500), 'minutes': number(q['minutes'], 1, 10080),
                'words': self.words(q.get('text', ''), 500), 'fights': number(q.get('fights', 0), 0, 1000)}, c

    def once(self, q):
        """O mesmo toque repetido (a conexao caiu no meio) nao vale duas vezes."""
        ref = text(q['ref'], 24)
        if len(ref) < 8:
            raise No('Pedido inválido.')
        return bool(self.b.run('INSERT OR IGNORE INTO panel_refs VALUES(?,?)', ref, self.b.now()).rowcount)

    def q_botdrop(self, q):
        """Solta um premio num canal: os primeiros que tocarem, com a conta ligada, levam para o jogo."""
        d, c = self.loot(q)
        if not self.once(q):
            return {}
        ref = self.s.robot.drop(**d, who=self.who)
        self.note('soltou %s em #%s, para %d pessoa(s)' % (d['name'], c['nome'], d['people']))
        return {'id': ref}

    def q_botstop(self, q):
        d = self.b.one('SELECT * FROM bot_drops WHERE id=?', q['id'])
        if not d or d['ended']:
            raise No('Esse prêmio já acabou.')
        self.s.robot.stop(d['id'])
        self.note('encerrou o prêmio %s do Discord' % d['name'])

    def q_botauto(self, q):
        """Um premio que o servidor solta sozinho de tantas em tantas horas, so entre 10 h e 23 h. id: muda ou, com drop, apaga."""
        rows = [dict(r) for r in self.s.control.get('bot_auto', [])]
        mine = next((r for r in rows if r['id'] == q.get('id')), None)
        if q.get('id') and not mine:
            raise No('Esse prêmio automático não existe mais.')
        if q.get('drop'):
            rows.remove(mine)
            self.note('apagou o prêmio automático: ' + mine['name'])
        elif mine and 'on' in q:
            mine['on'] = bool(q['on'])
            mine['next'] = self.b.now() + mine['every'] * 3600
            self.note('%s o prêmio automático: %s' % ('ligou' if mine['on'] else 'desligou', mine['name']))
        else:
            if len(rows) >= 10:
                raise No('São até 10 prêmios automáticos.')
            d, c = self.loot(q)
            every = number(q['every'], 1, 720)
            rows.append({**d, 'id': secrets.token_hex(4), 'on': True, 'every': every, 'next': self.b.now() + every * 3600, 'place': c['nome']})
            self.note('criou um prêmio automático: %s em #%s, a cada %d h' % (d['name'], c['nome'], every))
        self.s.control.put('bot_auto', rows)

    def q_botsay(self, q):
        """O bot escreve num canal: um aviso, ou uma enquete (options)."""
        c, title = self.channel(q), self.words(q.get('title', ''), 200)
        if q.get('options'):
            options = [self.words(o, 55) for o in q['options']]
            if not title or not 2 <= len(options) <= 10 or not all(options):
                raise No('Uma enquete tem a pergunta e de 2 a 10 respostas.')
            if self.once(q):
                self.s.robot.order('enquete', canal=c['id'], titulo=title, opcoes=options, horas=number(q['hours'], 1, 168))
                self.note('abriu uma enquete em #%s: %s' % (c['nome'], title))
            return
        body = self.words(q['text'], 1800)
        if not body:
            raise No('Escreva o texto.')
        if self.once(q):
            self.s.robot.order('fala', canal=c['id'], titulo=title, texto=body, cor=number(q.get('color', 0xFF8A1E), 0, 0xFFFFFF), chama=bool(q.get('ping')))
            self.note('escreveu em #%s: %s' % (c['nome'], title or body[:60]))

    def q_botunsay(self, q):
        if not any(f['msg'] == q['msg'] for f in self.awake().get('falas', [])):
            raise No('O bot não acha mais essa mensagem.')
        self.s.robot.order('apaga', msg=q['msg'])
        self.note('apagou uma mensagem do bot')

    def q_botset(self, q):
        """Liga, desliga e ajusta o bot."""
        name, v = q['name'], q['value']
        if name not in self.awake().get('ajustes', {}):
            raise No('O bot não tem esse ajuste.')
        if name in ('esfera_min', 'esfera_max', 'esfera_espera'):
            number(v, 1, 72)
        elif name == 'esfera_canal':
            self.channel({'channel': v})
        elif not isinstance(v, bool):
            raise No('Pedido inválido.')
        self.s.robot.order('ajuste', nome=name, valor=v)
        self.note('mudou o bot: %s = %s' % (name, {True: 'ligado', False: 'desligado'}.get(v, v) if isinstance(v, bool) else v))

    def q_botsphere(self, q):
        """Uma esfera agora (sem user), ou quantas uma pessoa tem."""
        told = self.awake()
        if not q.get('user'):
            if told.get('esfera_em'):
                raise No('Já há uma esfera no canal esperando alguém.')
            self.s.robot.order('esfera')
            return self.note('soltou uma Esfera do Dragão no Discord')
        n = number(q['have'], 0, 7)
        if q['user'] not in told.get('vinculos', {}) and q['user'] not in told.get('esferas', {}):
            raise No('O bot não conhece essa pessoa.')
        self.s.robot.order('esferas_de', usuario=q['user'], n=n)
        self.note('deixou %s com %d esfera(s)' % (told.get('nomes', {}).get(q['user']) or q['user'], n))

    def q_botlink(self, q):
        """Liga uma pessoa do Discord (o numero dela) a uma conta do jogo; sem id, desliga."""
        user, told = text(q['user'], 20), self.awake()
        if not user.isdecimal() or not 15 <= len(user) <= 20:
            raise No('O número do Discord tem de 17 a 20 algarismos.')
        p = self.person(q) if q.get('id') else None
        if not p and user not in told.get('vinculos', {}):
            raise No('Essa pessoa não tem conta ligada.')
        if p and any(a == p['id'] and u != user for u, a in told.get('vinculos', {}).items()):
            raise No('%s já está ligada a outra pessoa do Discord.' % p['name'])
        self.s.robot.order('vincula', usuario=user, conta=p['id'] if p else '')
        self.note('ligou %s ao Discord %s' % (p['name'], user) if p else 'desligou a conta do Discord %s' % (told.get('nomes', {}).get(user) or user))

    def q_botanswer(self, q):
        """Uma resposta pronta do bot: ele a usa quando a pergunta tem uma das palavras. Sem texto, apaga."""
        topic, told = self.words(q['topic'], 60), self.awake()
        if not topic:
            raise No('Escreva o assunto.')
        if not q.get('text'):
            if not any(a['tema'] == topic for a in told.get('respostas', [])):
                raise No('Essa resposta não existe mais.')
            self.s.robot.order('resposta', tema=topic)
            return self.note('apagou uma resposta do bot: ' + topic)
        keys = [k for k in (self.words(k, 60) for k in q['keys']) if k]
        if not 1 <= len(keys) <= 20:
            raise No('Escreva de 1 a 20 palavras ou frases.')
        self.s.robot.order('resposta', tema=topic, chaves=keys, texto=self.words(q['text'], 1500))
        self.note('ensinou o bot a responder: ' + topic)

    # ---- os baus: as chances, as chaves e os eventos (o preco e esconder: q_setitem; o limite, a garantia e o resto: q_knob)
    def q_chests(self, q):
        l, c, b = self.b.cfg['loja'], self.s.control, self.b
        if not l.get('sorteio'):
            raise No('Este servidor ainda não tem baús.')
        first, day = c.factory['loja'], b.shop.day_start(b.shop.today())
        n = b.one("SELECT COUNT(*) n, COUNT(DISTINCT player) people, COALESCE(-SUM(amount),0) coins FROM ledger WHERE reason IN ('CHEST','FREE') AND at>=?", day)
        own = {x['id']: {'odds': b.shop.own_odds(x), 'odds_first': x['chances'], 'way': 'win' if x.get('vitoria') else 'spheres' if (b.shop.key(x.get('chave')) or {}).get('esferas') else ''} for x in l['baus'] if 'chances' in x}
        return {'chests': [{**i, **own.get(i['id'], {})} for i in self.q_items(q) if i['kind'] == 'chest'], 'odds': l['sorteio']['chances'], 'odds_first': first['sorteio']['chances'],
                'groups': [g for g in c.knobs() if g['rows'][0]['id'].startswith('loja.')],
                'keys': [{'id': k['id'], 'name': k['nome'], 'price': k.get('preco', -1), 'first': f.get('preco', -1), 'way': 'event' if k.get('evento') else 'spheres' if k.get('esferas') else '', 'chests': [x['nome'] for x in l['baus'] if x.get('chave') == k['id']]}
                         for k, f in zip(l['chaves'], first['chaves'])],
                'days': l['chaves_ganhas']['diario'], 'week': len(b.cfg['moedas']['diario']), 'live': (b.shop.season_event() or {}).get('id', ''),
                'events': [{'id': e['id'], 'name': e['nome'], 'key': e['chave'], 'from': e['de'], 'until': e['ate']} for e in l['eventos']],
                'today': [n['n'], n['people'], n['coins']],
                'opened': [list(r) for r in b.all('SELECT chest, SUM(n), COUNT(*) FROM chests GROUP BY chest ORDER BY 2 DESC')],
                'held': {r['item']: r['n'] for r in b.all('SELECT item, SUM(n) n FROM chest_keys GROUP BY item')}}

    def q_setodds(self, q):
        """De cada mil baus, quantos dao comum, rara, epica e lendaria; null: as originais. chest: so as de um bau que tem as suas."""
        c, odds = self.s.control, q['odds']
        own = next((x for x in self.b.cfg['loja']['baus'] if x['id'] == q.get('chest') and 'chances' in x), None)
        if q.get('chest') and not own:
            raise No('Esse baú usa as chances de todos.')
        if odds is not None:
            if not isinstance(odds, list) or len(odds) != 4:
                raise No('Pedido inválido.')
            has = {r for _, r in self.b.shop.prizes(own)} if own else range(4)      # (0 so onde o bau nao tem nada daquela)
            for k, n in enumerate(odds):
                number(n, k in has, 999 if k in has else 0)
            if sum(odds) != 1000:
                raise No('As quatro chances juntas precisam dar 100%.')
        if own:
            mine = {k: v for k, v in c.get('own_odds', {}).items() if k != own['id']}
            c.put('own_odds', mine if odds in (None, own['chances']) else {**mine, own['id']: odds})
            return self.note('chances do %s: ' % own['nome'] + ' / '.join(('%g%%' % (n / 10)).replace('.', ',') for n in self.b.shop.own_odds(own)))
        c.put('chest_odds', None if odds == c.factory['loja']['sorteio']['chances'] else odds)
        c.chest_rules()
        self.note('chances dos baús: ' + ' / '.join(('%g%%' % (n / 10)).replace('.', ',') for n in self.b.cfg['loja']['sorteio']['chances']))

    def q_setkey(self, q):
        """O preco de uma chave; -1: nao se compra (so de evento, codigo ou presente); null: o original."""
        c, k = self.s.control, self.b.shop.key(q['key'])
        if not k:
            raise No('Essa chave não existe.')
        first = next(f.get('preco', -1) for f in c.factory['loja']['chaves'] if f['id'] == k['id'])
        price = first if q['price'] is None else number(q['price'], -1, 1000000)
        mine = {a: b for a, b in c.get('chest_keys', {}).items() if a != k['id']}
        c.put('chest_keys', mine if price == first else {**mine, k['id']: price})
        c.chest_rules()
        self.note('%s: %s' % (k['nome'], 'fora da loja' if price < 0 else '%d Zeni' % price))

    def q_setgiftdays(self, q):
        """Em quais dias seguidos o presente do dia traz uma chave."""
        c, days = self.s.control, q['days']
        if not isinstance(days, list):
            raise No('Pedido inválido.')
        days = sorted({number(d, 1, len(self.b.cfg['moedas']['diario'])) for d in days})
        c.put('chest_days', None if days == c.factory['loja']['chaves_ganhas']['diario'] else {'days': days})
        c.chest_rules()
        self.note('presente do dia com chave: ' + (', '.join('%dº' % d for d in days) or 'nenhum dia'))

    def q_setchestevent(self, q):
        """Cria (sem id) ou muda um evento: entre as datas, quem joga ganha a chave dele todos os dias."""
        c, all_ = self.s.control, self.b.cfg['loja']['eventos']
        old = next((e for e in all_ if e['id'] == q.get('id')), None)
        if q.get('id') and not old:
            raise No('Esse evento não existe mais.')
        name, start, end = spoken(q['name'], 28), number(q['from'], 0, 1 << 40), number(q['until'], 0, 1 << 40)
        if not self.b.shop.key(q['key']):
            raise No('Essa chave não existe.')
        if end <= start or end <= self.b.now():
            raise No('O fim precisa vir depois do começo e de hoje.')
        others = [e for e in all_ if e is not old]
        if hit := next((e for e in others if e['de'] < end and start < e['ate']), None):
            raise No('Nessas datas já tem o evento %s.' % hit['nome'])
        if not old and len(others) >= 20:
            raise No('São até 20 eventos. Apague um antigo.')
        e = {'id': old['id'] if old else 'E' + secrets.token_hex(4).upper(), 'nome': name, 'chave': q['key'], 'de': start, 'ate': end}
        c.put('chest_events', {'list': sorted(others + [e], key=lambda e: e['de'])})
        c.chest_rules()
        self.note('%s o evento %s' % ('mudou' if old else 'criou', name))

    def q_dropchestevent(self, q):
        c, all_ = self.s.control, self.b.cfg['loja']['eventos']
        e = next((e for e in all_ if e['id'] == q['id']), None)
        if not e:
            raise No('Esse evento não existe mais.')
        c.put('chest_events', {'list': [x for x in all_ if x is not e]})
        c.chest_rules()
        self.note('apagou o evento ' + e['nome'])

    def q_setpromo(self, q):
        c = self.s.control
        if not q.get('off'):
            c.put('promo', None)
            return self.note('acabou com a promoção da loja')
        cat = text(q.get('cat', ''), 10)
        if cat and cat not in self.b.cfg['loja']['categorias']:
            raise No('Essa categoria não existe.')
        off, hours = number(q['off'], 5, 90), number(q['hours'], 1, 2160)
        c.put('promo', {'off': off, 'cat': cat, 'until': self.b.now() + hours * 3600})
        self.note('abriu uma promoção de %d%% por %d hora(s)' % (off, hours))

    def q_codes(self, q):
        now = self.b.now()
        return [{'id': c['hash'][:16], 'item': c['item'], 'coins': c['coins'], 'uses': c['uses'], 'used': c['used'], 'until': c['until'], 'made': c['made'],
                 'open': c['until'] > now and c['used'] < c['uses']}
                for c in self.b.all('SELECT *, (SELECT COUNT(*) FROM redeemed r WHERE r.hash=codes.hash) used FROM codes ORDER BY made DESC, rowid DESC LIMIT 200')]

    def q_newcode(self, q):
        """O codigo so aparece aqui: quem o guarda para mostrar de novo e o app que o criou."""
        what = str(number(q['coins'], 1, 1000000)) if q.get('coins') else self.thing(q)['id']
        uses, days = number(q['uses'], 1, 100000), number(q['days'], 1, 3650)
        try:
            code = self.b.shop.make_code(what, uses, days, text(q.get('text', ''), 24))
        except ValueError as e:
            raise No('Esse código já existe.' if 'existe' in str(e) else 'O código precisa ter de 6 a 20 letras e números.')
        self.note('criou um código de %s (%d uso(s), %d dia(s))' % (what + ' moedas' if q.get('coins') else self.thing(q)['nome'], uses, days))
        c = self.b.one('SELECT * FROM codes ORDER BY rowid DESC LIMIT 1')
        return {'code': code, 'id': c['hash'][:16], 'until': c['until']}

    def code(self, q):
        rows = self.b.all('SELECT * FROM codes WHERE substr(hash,1,16)=?', q['id'])
        if len(rows) != 1:
            raise No('Esse código não existe.')
        return rows[0]

    def q_endcode(self, q):
        c = self.code(q)
        self.b.run('UPDATE codes SET until=MIN(until,?) WHERE hash=?', self.b.now(), c['hash'])
        self.note('cancelou um código de %s' % (c['item'] or '%d moedas' % c['coins']))

    def q_codeuses(self, q):
        return [{'id': r['player'], 'name': r['name'] or '?', 'at': r['at']} for r in self.b.all(
            'SELECT r.*, p.name FROM redeemed r LEFT JOIN players p ON p.id=r.player WHERE r.hash=? ORDER BY r.at DESC LIMIT 200', self.code(q)['hash'])]

    # ---- o servidor
    def q_say(self, q):
        """Um recado no chat dos lobbies com gente (o jogo so mostra recados la)."""
        t = spoken(q['text'])
        if not (n := self.s.control.shout(t)):
            raise No('Ninguém está em um lobby agora: ninguém veria o recado.')
        self.note('mandou um recado: ' + t)
        return {'people': n}

    def q_control(self, q):
        """Tudo o que o dono pode mudar, menos os valores (q_knobs) e os itens (q_items)."""
        c, b = self.s.control, self.b
        s, n = b.one('SELECT * FROM seasons WHERE n=?', b.season), c.get('notices') or {}
        return {**self.state(), 'names': list(controle.DOORS), 'welcome': c.get('welcome', ''), 'notices': {'texts': n.get('texts', []), 'every': n.get('every', 15)},
                'out': (c.get('maint') or {}).get('out', False), 'mail_open': self.s.mail.open(), 'changed': sum(not k.startswith('loja.') for k in c.get('knobs', {})), 'online': len(self.s.players), 'fights': len(self.fights()),
                'lobbies': [{'code': l.code, 'name': l.name, 'people': len(l.members)} for l in self.s.lobbies.values() if l.fixed],
                'season': {'n': s['n'], 'start': s['start'], 'end': s['end'], 'turning': c.turning,
                           'placed': b.one('SELECT COUNT(*) FROM ranks WHERE season=? AND placed=1', b.season)[0], 'next': b.cfg['temporada']['dias']}}

    def q_door(self, q):
        c, name = self.s.control, q['name']
        if name not in controle.DOORS:
            raise No('Pedido inválido.')
        c.put('doors', [d for d in controle.DOORS if (d == name and not q['open']) or (d != name and d in c.get('doors', []))])
        self.note('%s: %s' % ({'register': 'contas novas', 'ranked': 'ranqueadas', 'casual': 'fila casual', 'rooms': 'salas novas', 'lobbies': 'lobbies novos',
                                 'chat': 'chat', 'shop': 'compras na loja'}[name], 'abriu' if q['open'] else 'fechou'))

    def q_maint(self, q):
        """on: comeca daqui a "wait" minutos e dura "last" (0: ate o dono abrir). out: quem estiver online sai na hora de comecar."""
        c, now = self.s.control, self.b.now()
        if not q['on']:
            c.put('maint', None)
            return self.note('acabou com a manutenção')
        wait, last = number(q['wait'], 0, 1440), number(q['last'], 0, 10080)
        c.warned = 0
        c.put('maint', {'at': now + 60 * wait, 'until': now + 60 * (wait + last) if last else 0, 'out': bool(q.get('out'))})
        self.note('marcou manutenção para daqui a %d min' % wait if wait else 'começou uma manutenção')

    def q_setevent(self, q):
        c = self.s.control
        if not q.get('times'):
            c.put('event', None)
            return self.note('acabou com o evento de moedas')
        if q['times'] not in (1.5, 2, 3, 4, 5):
            raise No('Pedido inválido.')
        hours = number(q['hours'], 1, 720)
        c.put('event', {'times': q['times'], 'until': self.b.now() + hours * 3600})
        c.shout('EVENTO: MOEDAS X%s NAS LUTAS POR %d HORA%s' % (str(q['times']).replace('.', ','), hours, '' if hours == 1 else 'S'))
        self.note('abriu um evento: moedas x%s por %d hora(s)' % (q['times'], hours))

    def q_welcome(self, q):
        t = spoken(q['text']) if text(q['text'], 250) else ''
        self.s.control.put('welcome', t)
        self.note('mudou as boas-vindas para: ' + t if t else 'tirou as boas-vindas')

    def q_notices(self, q):
        if not isinstance(q['texts'], list) or len(q['texts']) > 5:
            raise No('São até 5 recados.')
        texts, every = [spoken(t) for t in q['texts']], number(q['every'], 5, 1440)
        self.s.control.put('notices', {'texts': texts, 'every': every} if texts else None)
        self.s.control.noticed = time.monotonic()
        self.note('deixou %d recado(s) a cada %d min' % (len(texts), every) if texts else 'tirou os recados automáticos')

    # ---- as regras do server (tune.py): o dano e as capsulas do online
    def q_serverrules(self, q):
        c = self.s.control
        return {'numbers': [{'id': k, 'name': n, 'low': low, 'high': high, 'first': first, 'unit': unit, 'what': what, 'value': tune.number(c, k)}
                            for k, n, low, high, first, unit, what in tune.NUMBERS],
                'who': tune.WHO, 'hits': c.get('hits', {}),
                'caps': [{'id': i, 'name': n, 'color': color, 'kind': kind, 'what': what, 'who': who, 'state': c.get('caps', {}).get(str(i), 'padrao')}
                         for i, n, color, _, kind, what, who in tune.ALL]}

    def q_setrule(self, q):
        c, k = self.s.control, q['id']
        if k not in tune.KNOWN:
            raise No('Essa regra não existe.')
        _, name, low, high, first, unit, _ = tune.KNOWN[k]
        v = first if q['value'] is None else number(q['value'], low, high)
        mine = dict(c.get('tune', {}))
        mine.pop(k, None) if v == first else mine.update({k: v})
        c.put('tune', mine)
        self.note('regra %s: %d %s' % (name, v, unit))
        return {'value': v}

    def q_sethit(self, q):
        c, code, v = self.s.control, str(q['code']).strip().lower(), q['value']
        if not tune.HIT.match(code):
            raise No('Escreva o código como o treino mostra: 0-26d-2')
        mine = dict(c.get('hits', {}))
        mine.pop(code, None)
        if v is not None:
            if len(mine) >= tune.HITS:
                raise No('São até %d golpes: tire um antes.' % tune.HITS)
            mine[code] = number(v, 0, 5000)
        c.put('hits', mine or None)
        self.note('dano do golpe %s: %s' % (code, 'original' if v is None else v))
        return {'value': v}

    def q_setcap(self, q):
        c, state = self.s.control, q['state']
        ids = [number(i, 1, 2000) for i in (q['ids'] if isinstance(q['ids'], list) else [q['ids']])]
        if state not in tune.STATES or not ids or any(i not in tune.CAPS for i in ids):
            raise No('Essa cápsula não existe.')
        mine = dict(c.get('caps', {}))
        for i in ids:
            mine.pop(str(i), None) if state == 'padrao' else mine.update({str(i): state})
        c.put('caps', mine)
        self.note('cápsulas: %d como %s' % (len(ids), state))
        return {'state': state}

    def q_rulesreset(self, q):
        self.s.control.put('tune', None)
        self.s.control.put('caps', None)
        self.s.control.put('hits', None)
        self.note('voltou as regras do server ao original')

    def q_knobs(self, q):
        return self.s.control.knobs()

    def q_knob(self, q):
        path = q['id']
        if path not in controle.RULE:
            raise No('Esse ajuste não existe.')
        _, name, low, high, unit, _ = controle.RULE[path]
        v = self.s.control.turn(path, q['value'])
        if v is None:
            raise No('Fora do limite: de %g a %g.' % (low, high))
        self.note('%s: %s' % (name, ('sim' if v else 'não') if isinstance(v, bool) else '%g %s' % (v, unit)))
        return {'value': v}

    def q_factory(self, q):
        c = self.s.control
        for path in list(c.get('knobs', {})):
            if path in controle.RULE and not path.startswith('loja.'):      # (os dos baus tem a tela deles)
                c.turn(path, None)
        self.note('voltou todos os ajustes ao original')

    def q_season(self, q):
        """A data em que a temporada acaba; 0 dias: agora (com as ranqueadas em curso terminadas)."""
        days, b, c = number(q['days'], 0, 365), self.b, self.s.control
        b.run('UPDATE seasons SET end=? WHERE n=?', b.now() + days * DAY, b.season)
        c.turning = not days
        self.note('a temporada %d acaba em %d dia(s)' % (b.season, days) if days else 'encerrou a temporada %d' % b.season)

    # ---- os comandos das lutas (comandos.py)
    def reads(self, r):
        return {'id': r['player'], 'name': r['name'] or '?', 'steps': r['steps'], 'presses': r['presses'], 'counts': json.loads(r['counts']), 'bad': json.loads(r['bad'])}

    def q_commands(self, q):
        """As regras, e as lutas em que a leitura achou alguma coisa."""
        w, page = self.s.watch, number(q.get('p', 0), 0, 100000)
        rows = self.b.all("SELECT i.*, p.name, o.name rival FROM inputs i LEFT JOIN players p ON p.id=i.player LEFT JOIN players o ON o.id=i.other WHERE i.bad<>'{}' "
                          'ORDER BY i.at DESC, i.rowid DESC LIMIT ? OFFSET ?', PAGE, page * PAGE)
        return {'buttons': comandos.CAN, 'banned': w.buttons, 'action': w.action, 'times': w.times, 'punish': w.punishes, 'warnings': w.warnings, 'minutes': w.minutes,
                'list': [{'k': k, 'name': n, 'text': t, 'mode': w.list[k]} for k, (n, t, _) in comandos.LIST.items()],
                'read': self.b.one('SELECT COUNT(*) FROM inputs')[0], 'total': self.b.one("SELECT COUNT(*) FROM inputs WHERE bad<>'{}'")[0],
                'rows': [{**self.reads(r), 'match': r['match'], 'fight': r['fight'], 'rival': r['rival'] or '?', 'at': r['at']} for r in rows]}

    def q_setban(self, q):
        """A lista de banimento: o que uma das coisas vale."""
        k, mode = q['k'], q['mode']
        if k not in comandos.LIST or mode not in comandos.MODES:
            raise No('Pedido inválido.')
        self.s.control.put('banlist', {**self.s.watch.list, k: mode})
        self.s.watch.renew()
        self.note('lista de banimento: %s, %s' % (comandos.LIST[k][0], {'sempre': 'bane sem prazo', 'ban': 'bane na hora', 'aviso': 'avisa antes', 'nao': 'só anota'}[mode]))

    def q_setcommands(self, q):
        names, action, times = q['banned'], q['action'], number(q['times'], 1, 100)
        if not isinstance(names, list) or any(n not in comandos.CAN for n in names) or action not in comandos.ACTIONS:
            raise No('Pedido inválido.')
        names = [b for b in comandos.CAN if b in names]
        self.s.control.put('commands', {'botoes': names, 'acao': action, 'vezes': times, 'castigo': bool(q['punish']), 'avisos': number(q['warnings'], 0, 5), 'minutos': number(q.get('minutes', self.s.watch.minutes), 1, comandos.MOST_MIN)})
        self.s.watch.renew()
        self.note('regras dos comandos: %s, %s a partir de %d, banimento %s' % (', '.join(names) or 'nenhum botão', {'avisa': 'só avisa', 'anula': 'anula a luta', 'perde': 'dá a derrota'}[action],
                                                                                 times, 'ligado' if q['punish'] else 'desligado'))

    def q_matchlog(self, q):
        """O log que um jogador mandou desta partida, se ainda nao passaram 7 dias."""
        mid, pid = text(q.get('match'), 12), text(q.get('id'), 20)
        row = self.b.match_log(mid, pid)
        if not row:
            return {'text': ''}
        data = row['data']
        return {'text': data.decode('latin-1', 'replace') if isinstance(data, (bytes, bytearray)) else str(data)}

    def q_inputs(self, q):
        """O que os dois apertaram numa luta."""
        return {'names': comandos.BUTTONS, 'rows': [self.reads(r) for r in self.b.all(
            'SELECT i.*, p.name FROM inputs i LEFT JOIN players p ON p.id=i.player WHERE i.match=? AND i.fight=?', text(q['match'], 12), number(q['fight'], 0, 100000))]}

    # ---- os avisos e as denuncias (avisos.py)
    def q_events(self, q):
        return self.s.alerts.since(number(q['since'], -1, 1 << 62))

    def q_reports(self, q):
        """As denuncias, as que esperam primeiro."""
        page, b = number(q.get('p', 0), 0, 100000), self.b
        rows = b.all('SELECT r.*, w.name wn, t.name tn, t.banned, (SELECT COUNT(DISTINCT who) FROM reports x WHERE x.target=r.target) people FROM reports r LEFT JOIN players w ON w.id=r.who '
                     'LEFT JOIN players t ON t.id=r.target ORDER BY r.done>0, r.id DESC LIMIT ? OFFSET ?', PAGE, page * PAGE)
        return {'total': b.one('SELECT COUNT(*) FROM reports')[0], 'waiting': self.s.reports.waiting(),
                'rows': [{'id': r['id'], 'at': r['at'], 'who': r['who'], 'name': r['wn'] or '?', 'target': r['target'], 'against': r['tn'] or '?', 'banned': r['banned'], 'people': r['people'],
                          'reason': avisos.REASONS[r['reason']], 'text': r['text'], 'match': r['match'], 'fight': r['fight'], 'chat': json.loads(r['chat']), 'done': r['done']} for r in rows]}

    def q_closereport(self, q):
        """thank: quem denunciou recebe uma carta."""
        r = self.b.one('SELECT * FROM reports WHERE id=?', number(q['id'], 1, 1 << 62))
        if not r or not self.b.run('UPDATE reports SET done=? WHERE id=? AND done=0', self.b.now(), r['id']).rowcount:
            raise No('Essa denúncia já foi resolvida.')
        if q.get('thank') and self.b.player(r['who']):
            self.s.mail.send(r['who'], 'OBRIGADO PELA DENUNCIA. ELA JA FOI RESOLVIDA.')
            if on := self.s.players.get(r['who']):
                self.s.mail.deliver(on)
        t = self.b.player(r['target'])
        self.note('resolveu a denúncia contra %s' % (t['name'] if t else r['target']))

    # ---- a copia das contas que o app leva para o celular do dono
    async def q_pack(self, q):
        if not self.folder():
            raise No('Este servidor não guarda cópias.')
        who = self.who
        async with self.packing:                                  # (dois aparelhos ao mesmo tempo: a mesma copia)
            if not self.pack or time.monotonic() - self.pack['made'] > 600:
                path = os.path.join(self.folder(), 'para-o-app.db.gz')
                sha, size = await asyncio.get_running_loop().run_in_executor(None, packed, self.path, path)
                self.pack = {'sha': sha, 'size': size, 'path': path, 'made': time.monotonic(), 'people': self.b.one('SELECT COUNT(*) FROM players')[0]}
        self.note('levou uma cópia das contas', who)
        return {k: self.pack[k] for k in ('sha', 'size', 'people')}

    def q_packpart(self, q):
        if not self.pack or q['sha'] != self.pack['sha']:
            raise No('Essa cópia já foi trocada por uma mais nova. Comece de novo.')
        with open(self.pack['path'], 'rb') as f:
            f.seek(number(q['at'], 0, self.pack['size']))
            return base64.b64encode(f.read(PART)).decode()

    # ---- a caixa de mensagens (correio.py)
    def q_inbox(self, q):
        """As conversas: a ultima mensagem de cada uma. As cartas para todos nao abrem conversa."""
        page, b = number(q.get('p', 0), 0, 100000), self.b
        return {'open': self.s.mail.open(), 'unread': self.s.mail.unread(), 'total': b.one("SELECT COUNT(DISTINCT player) FROM mails WHERE batch=''")[0],
                'rows': [{'id': m['player'], 'name': m['name'] or '?', 'on': m['player'] in self.s.players, 'text': m['text'][:90], 'mine': m['mine'], 'at': m['at'], 'read': m['read'], 'new': m['new']}
                         for m in b.all('SELECT m.*, p.name, k.new FROM (SELECT MAX(id) last, SUM(mine=0 AND read=0) new FROM mails WHERE batch=\'\' GROUP BY player) k '
                                        'JOIN mails m ON m.id=k.last LEFT JOIN players p ON p.id=m.player ORDER BY k.new>0 DESC, m.id DESC LIMIT ? OFFSET ?', PAGE, page * PAGE)]}

    def q_sentall(self, q):
        """As cartas para muita gente: quantos receberam e quantos ja leram."""
        return [{'text': r['text'], 'gift': r['gift'], 'at': r['at'], 'people': r['n'], 'read': r['seen']} for r in self.b.all(
            "SELECT text, gift, MIN(at) at, COUNT(*) n, SUM(read>0) seen FROM mails WHERE batch<>'' GROUP BY batch ORDER BY MIN(id) DESC LIMIT 30")]

    def q_letters(self, q):
        p = self.person(q)
        rows = self.b.all('SELECT * FROM mails WHERE player=? ORDER BY id DESC LIMIT 100', p['id'])
        return {'id': p['id'], 'name': p['name'], 'on': p['id'] in self.s.players,
                'rows': [{'id': m['id'], 'mine': m['mine'], 'text': m['text'], 'gift': m['gift'], 'at': m['at'], 'read': m['read'], 'all': bool(m['batch'])} for m in rows[::-1]]}

    def q_readmail(self, q):
        """(so ate a ultima que o app mostrou: uma que chegou agora continua nova)"""
        self.b.run('UPDATE mails SET read=? WHERE player=? AND mine=0 AND read=0 AND id<=?', self.b.now(), self.person(q)['id'], number(q['last'], 0, 1 << 62))

    def gift(self, q):
        """O presente que vai com a carta -> (moedas, item, como o jogo o chama)"""
        if q.get('coins'):
            n = number(q['coins'], 1, 100000)
            return n, None, '%d ZENI' % n
        i = self.thing(q, True) if q.get('item') else None
        return 0, i, i['nome'].upper() if i else ''

    def gifts(self, q):
        """Os presentes de uma carta, ate 10: moedas, item (chaves: varias) ou surpresa. Sem a lista: o presente unico de antes."""
        many = q.get('gifts')
        if many is None:
            many = [{'coins': q['coins']}] if q.get('coins') else [{'item': q['item']}] if q.get('item') else []
        if not isinstance(many, list) or len(many) > 10:
            raise No('São até 10 presentes por carta.')
        out = []
        for g in many:
            if not isinstance(g, dict):
                raise No('Pedido inválido.')
            if g.get('coins'):
                out.append(('coins', number(g['coins'], 1, 100000)))
            elif g.get('luck'):
                low, high = number(g['luck'][0], 1, 100000), number(g['luck'][1], 1, 100000)
                out.append(('luck', (min(low, high), max(low, high))))
            elif g.get('random') in ('KEYS', 'SKINS', 'AURAS', 'MAGICS', 'ANY'):
                out.append(('random', g['random']))
            else:
                i = self.thing(g, True)
                key = bool(self.b.shop.key(i['id']))
                out.append(('item', (i, number(g.get('count', 1), 1, 100) if key else 1)))
        return out

    def one_gift(self, pid, kind, what, taken):
        """O presente desta pessoa -> (moedas, item, como o jogo o chama). taken: o que ela ja leva nesta carta."""
        if kind == 'luck':
            kind, what = 'coins', what[0] + secrets.randbelow(what[1] - what[0] + 1)
        if kind == 'coins':
            return what, '', '%d ZENI' % what
        if kind == 'random':
            pool = [i for i in self.b.shop.items() if i['cat'] in (('SKINS', 'AURAS', 'MAGICS') if what == 'ANY' else (what,))
                    and i['id'] not in taken and not self.b.shop.has(pid, i['id'])]
            if what == 'KEYS':
                pool = [k for k in self.b.cfg['loja'].get('chaves', []) if not k.get('evento') and not k.get('esferas')]
            if not pool:                                          # (ja tem tudo: leva Zeni)
                return 1000, '', '1000 ZENI'
            i, n = secrets.choice(pool), 1
        else:
            i, n = what
        if not self.b.shop.key(i['id']):
            if i['id'] in taken or self.b.shop.has(pid, i['id']):
                return 0, '', ''
            taken.add(i['id'])
        name = i['nome'].upper()
        return 0, i['id'] + ('*%d' % n if n > 1 else ''), '%dX %s' % (n, name) if n > 1 else name

    def q_letter(self, q):
        """Uma carta, para uma pessoa (id) ou muitas (who), com ate 10 presentes (cada um resgatado na caixa).
        ref: um nome sorteado pelo app; o mesmo pedido repetido nao manda de novo."""
        ref, gifts = text(q['ref'], 24), self.gifts(q)
        if len(ref) < 8:
            raise No('Pedido inválido.')
        written = q.get('text') or ''
        t = spoken(written) if (not isinstance(written, str) or written.strip() or not gifts) else 'UM PRESENTE PARA VOCÊ!'
        one = self.person(q) if q.get('id') else None
        ids, n = [one['id']] if one else self.many(q['who']), 0
        with self.b:
            if one and self.b.one('SELECT 1 FROM panel_refs WHERE ref=?', ref):
                return {'people': 0}
            self.b.run('INSERT OR IGNORE INTO panel_refs VALUES(?,?)', ref, self.b.now())
            self.b.run('DELETE FROM panel_refs WHERE at<?', self.b.now() - 7 * DAY)
            for pid in ids:
                taken = set()
                got = [g for g in (self.one_gift(pid, k, w, taken) for k, w in gifts) if g[2]] or [(0, '', '')]
                sent = False
                for x, (coins, item, name) in enumerate(got):
                    batch = '' if one else ref if not x else '%s.%d' % (ref, x)
                    sent |= self.s.mail.send(pid, t if not x else 'MAIS UM PRESENTE!', name, batch, coins, item)
                n += sent                                          # (o presente so entra quando a pessoa resgata na caixa)
        for pid in ids:
            if p := self.s.players.get(pid):
                self.s.mail.deliver(p)
        self.note('mandou uma carta para %s%s' % (one['name'] if one else '%d conta(s)' % n,
                                                  ' com %d presente(s)' % len(gifts) if gifts else ''))
        return {'people': n}
    def q_dropmail(self, q):
        p = self.person(q)
        self.b.run('DELETE FROM mails WHERE player=?', p['id'])
        self.note('apagou a conversa com %s' % p['name'])

    def q_mailopen(self, q):
        self.s.control.put('mail_off', not q['on'])
        self.note('%s mensagens dos jogadores' % ('aceita' if q['on'] else 'não aceita mais'))

    # ---- os lobbies
    def lobby(self, q):
        l = self.s.lobbies.get(q['code'])
        if not l:
            raise No('Esse lobby já fechou.')
        return l

    def fixed(self):
        self.s.control.put('fixed', [l.name for l in self.s.lobbies.values() if l.fixed])

    def q_addlobby(self, q):
        """Um lobby aberto a todos, que fica mesmo vazio."""
        name, fixed = text(q['name'], 15).upper(), [l for l in self.s.lobbies.values() if l.fixed]
        if not TITLE.match(name) or name != ' '.join(name.split()):
            raise No('O nome tem até 15 letras sem acento, números, espaço ou . _ ! -')
        if any(l.name == name for l in fixed):
            raise No('Já existe um lobby com esse nome.')
        if len(fixed) >= 10:
            raise No('São até 10 lobbies fixos.')
        n = next(n for n in range(1, 99) if 'Z%04d' % n not in self.s.lobbies)
        Lobby(self.s, name, fixed=True, code='Z%04d' % n)
        self.fixed()
        self.note('abriu o lobby %s' % name)

    def q_droplobby(self, q):
        """Fecha um lobby. Quem esta nele volta ao menu; as lutas dele continuam ate o fim."""
        l = self.lobby(q)
        fixed, l.fixed = l.fixed, False
        l.size = 0                                                # (ninguem mais entra)
        for m in list(l.members.values()):
            l.leave(m.p)
            m.p.send('LX KICKED\n')
        if fixed:
            self.fixed()
        self.note('fechou o lobby %s' % l.name)

    def q_clearchat(self, q):
        l = self.lobby(q)
        l.chat.clear()
        self.note('limpou o chat de %s' % l.name)

    def q_flags(self, q):
        rows = self.b.all('SELECT f.*, a.name an, o.name ob FROM flags f LEFT JOIN players a ON a.id=f.player LEFT JOIN players o ON o.id=f.other ORDER BY f.at DESC, f.rowid DESC LIMIT 60')
        return [{'id': f['player'], 'name': f['an'] or '?', 'other': f['ob'] or '?', 'kind': f['kind'], 'at': f['at']} for f in rows]

    def q_server(self, q):
        s = self.s
        return {**machine(self.path), 'up': int(time.time() - self.since), 'conns': s.conns, 'limit': s.cfg['conexoes']['total'], 'played': s.played,
                'load': list(s.control.load), 'restart': bool(self.restart) and supervised(), 'copies': self.copies(),
                'devices': [{'id': d['hash'][:16], 'name': d['name'], 'seen': d['seen'], 'me': d['hash'] == self.hashed}
                            for d in self.b.all('SELECT * FROM panel_keys ORDER BY seen DESC')],
                'actions': [[r['at'], r['who'], r['what']] for r in self.b.all('SELECT * FROM panel_log ORDER BY id DESC LIMIT 50')]}

    def folder(self):
        return '' if self.path == ':memory:' else os.path.dirname(os.path.abspath(self.path))

    def copies(self):
        """As copias do banco guardadas no servidor: [quando, tamanho]."""
        if not self.folder():
            return []
        found = [e.stat() for e in os.scandir(self.folder()) if e.name.startswith('copia-') and e.name.endswith('.db')]
        return sorted(([int(f.st_mtime), f.st_size] for f in found), reverse=True)

    async def q_backup(self, q):
        if not self.folder():
            raise No('Este servidor não guarda cópias.')
        if time.monotonic() - self.copied < 60:
            raise No('A última cópia acabou de ser feita. Espere um minuto.')
        self.copied, who = time.monotonic(), self.who
        path = os.path.join(self.folder(), 'copia-painel.db')
        await asyncio.get_running_loop().run_in_executor(None, copy, self.path, path + '.nova')
        os.replace(path + '.nova', path)                          # (a copia anterior so sai quando a nova esta inteira)
        self.note('fez uma cópia das contas', who)
        return {'size': os.path.getsize(path)}

    def q_log(self, q):
        return list(self.memory.lines)[::-1][:120]

    def q_dropdevice(self, q):
        d = self.b.all('SELECT * FROM panel_keys WHERE substr(hash,1,16)=?', q['id'])
        if len(d) != 1:
            raise No('Esse aparelho já saiu.')
        self.b.run('DELETE FROM panel_keys WHERE hash=?', d[0]['hash'])
        self.note('tirou o aparelho %s' % d[0]['name'])

    def q_restart(self, q):
        if not self.restart or not supervised():
            raise No('Aqui ninguém ligaria o servidor de volta, então não reiniciei.')
        self.note('reiniciou o servidor')
        asyncio.get_running_loop().call_later(.5, self.restart)
