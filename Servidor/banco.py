"""O que o servidor guarda: jogadores, partidas, temporadas. SQLite, um arquivo so.
Toda mudanca de RP, patente e estatistica acontece aqui, nunca por pedido de um cliente."""
import hashlib
import hmac
import secrets
import sqlite3
import time

import ranque
from loja import Shop

ALPHABET = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789'
DAY = 86400
SCHEMA = '''
CREATE TABLE IF NOT EXISTS players(id TEXT PRIMARY KEY, token TEXT NOT NULL, name TEXT NOT NULL, region TEXT NOT NULL DEFAULT '--',
  created INT, seen INT, w INT DEFAULT 0, l INT DEFAULT 0, d INT DEFAULT 0, peak INT DEFAULT -1, title TEXT DEFAULT '',
  locked INT DEFAULT 0, banned INT DEFAULT 0, named INT DEFAULT 0);
CREATE INDEX IF NOT EXISTS players_name ON players(name);
CREATE TABLE IF NOT EXISTS keys(token TEXT PRIMARY KEY, player TEXT, made INT, seen INT);
CREATE INDEX IF NOT EXISTS keys_p ON keys(player, seen);
CREATE TABLE IF NOT EXISTS seasons(n INTEGER PRIMARY KEY, start INT, end INT, closed INT DEFAULT 0);
CREATE TABLE IF NOT EXISTS ranks(season INT, player TEXT, mmr REAL, rd REAL, vol REAL, rp INT DEFAULT 0, games INT DEFAULT 0,
  w INT DEFAULT 0, l INT DEFAULT 0, d INT DEFAULT 0, streak INT DEFAULT 0, best INT DEFAULT 0, peak INT DEFAULT 0, placed INT DEFAULT 0,
  region TEXT DEFAULT '--', PRIMARY KEY(season, player)) WITHOUT ROWID;
CREATE INDEX IF NOT EXISTS ranks_rp ON ranks(season, placed, rp DESC);
CREATE INDEX IF NOT EXISTS ranks_reg ON ranks(season, placed, region, rp DESC);
CREATE TABLE IF NOT EXISTS matches(id TEXT, fight INT, kind TEXT, season INT, p0 TEXT, p1 TEXT, c0 INT, c1 INT, winner INT, reason TEXT,
  at INT, secs INT, steps INT, d0 INT DEFAULT 0, d1 INT DEFAULT 0, a0 INT DEFAULT -1, a1 INT DEFAULT -1, PRIMARY KEY(id, fight));
CREATE INDEX IF NOT EXISTS matches_p0 ON matches(p0, at);
CREATE INDEX IF NOT EXISTS matches_p1 ON matches(p1, at);
CREATE TABLE IF NOT EXISTS finals(season INT, player TEXT, pos INT, rp INT, rank INT, level INT, w INT, l INT, PRIMARY KEY(season, player));
CREATE TABLE IF NOT EXISTS rewards(player TEXT, season INT, title TEXT, PRIMARY KEY(player, season, title));
CREATE TABLE IF NOT EXISTS flags(player TEXT, kind TEXT, match TEXT, other TEXT, at INT);
CREATE INDEX IF NOT EXISTS flags_p ON flags(player, kind, at);
CREATE TABLE IF NOT EXISTS links(player TEXT, other TEXT, kind TEXT, PRIMARY KEY(player, other, kind));
CREATE TABLE IF NOT EXISTS faces(player TEXT PRIMARY KEY, c INT NOT NULL);
CREATE TABLE IF NOT EXISTS saves(player TEXT, name TEXT, data BLOB NOT NULL, at INT, PRIMARY KEY(player, name));
CREATE TABLE IF NOT EXISTS thrones(lobby TEXT, station INT, player TEXT, wins INT DEFAULT 0, best INT DEFAULT 0, points INT DEFAULT 0,
  PRIMARY KEY(lobby, station, player));
CREATE TABLE IF NOT EXISTS match_sides(match TEXT PRIMARY KEY, p0 TEXT, p1 TEXT, at INT NOT NULL);
CREATE TABLE IF NOT EXISTS match_logs(match TEXT, player TEXT, at INT NOT NULL, data BLOB NOT NULL, PRIMARY KEY(match, player));
CREATE INDEX IF NOT EXISTS match_logs_at ON match_logs(at);
'''


class Bank:
    def __init__(self, path, cfg, clock=time.time):
        self.cfg, self.clock = cfg, clock
        self.db = sqlite3.connect(path, isolation_level=None)
        self.db.row_factory = sqlite3.Row
        self.db.execute('PRAGMA journal_mode=WAL')
        self.db.execute('PRAGMA synchronous=NORMAL')               # (sem esperar o disco: as lutas passam pela mesma thread)
        self.db.executescript(SCHEMA)
        if 'pass' not in [r['name'] for r in self.all('PRAGMA table_info(players)')]:
            with self:                                            # (de antes das senhas: a chave que o jogo ja tem continua valendo)
                self.run("ALTER TABLE players ADD COLUMN pass TEXT NOT NULL DEFAULT ''")
                self.run('INSERT OR IGNORE INTO keys SELECT token,id,created,seen FROM players')
        self.shop = Shop(self)
        self.season = 0
        self.season_check()

    def now(self):
        return int(self.clock())

    def one(self, q, *a):
        return self.db.execute(q, a).fetchone()

    def all(self, q, *a):
        return self.db.execute(q, a).fetchall()

    def run(self, q, *a):
        return self.db.execute(q, a)

    def __enter__(self):
        self.db.execute('BEGIN IMMEDIATE')

    def __exit__(self, kind, *_):
        self.db.execute('ROLLBACK' if kind else 'COMMIT')

    # ---- contas
    def create(self, name, hashed):
        """Uma conta nova. None: o nome ja e de alguem."""
        with self:
            if self.taken(name):
                return None
            while True:
                pid = ''.join(secrets.choice(ALPHABET) for _ in range(6))
                if not self.player(pid):
                    break
            self.run("INSERT INTO players(id,token,name,pass,created,seen,named) VALUES(?,'',?,?,?,?,?)", pid, name, hashed, self.now(), self.now(), 0)
        return pid

    def taken(self, name, but=''):
        return bool(self.one('SELECT 1 FROM players WHERE name=? AND id<>?', name, but))

    def account(self, name):
        """A conta com senha desse nome."""
        return self.one("SELECT * FROM players WHERE name=? AND pass<>''", name)

    def new_key(self, pid):
        """Uma chave para um aparelho: o jogo guarda a chave, nunca a senha. Aqui fica so o resumo dela."""
        token, keep = secrets.token_hex(16), self.cfg['contas']['aparelhos']
        with self:
            self.run('INSERT INTO keys VALUES(?,?,?,?)', digest(token), pid, self.now(), self.now())
            self.run('DELETE FROM keys WHERE player=? AND token NOT IN (SELECT token FROM keys WHERE player=? ORDER BY seen DESC, rowid DESC LIMIT ?)', pid, pid, keep)
        return token

    def drop_keys(self, pid, but=''):
        self.run('DELETE FROM keys WHERE player=? AND token<>?', pid, digest(but) if but else '')

    def drop_key(self, token):
        self.run('DELETE FROM keys WHERE token=?', digest(token))

    def set_pass(self, pid, hashed):
        self.run('UPDATE players SET pass=? WHERE id=?', hashed, pid)

    def login(self, pid, token):
        """A conta, se a chave e dela e foi usada ha pouco tempo."""
        k = self.one('SELECT * FROM keys WHERE token=?', digest(token))
        if not k or k['player'] != pid or self.now() - k['seen'] > DAY * self.cfg['contas']['chave_dias']:
            return None
        self.run('UPDATE keys SET seen=? WHERE token=?', self.now(), k['token'])
        self.run('UPDATE players SET seen=? WHERE id=?', self.now(), pid)
        return self.player(pid)

    def player(self, pid):
        return self.one('SELECT * FROM players WHERE id=?', pid)

    def rename(self, pid, name):
        """Um nome novo por dia, que ninguem tenha; e com ele que se entra na conta. '' ou por que nao."""
        p = self.player(pid)
        if p['name'] == name:
            return ''
        if self.taken(name, pid):
            return 'TAKEN'
        if self.now() - p['named'] < DAY:
            return 'DAY'
        self.run('UPDATE players SET name=?, named=? WHERE id=?', name, self.now(), pid)
        return ''

    def set_region(self, pid, region):
        self.run('UPDATE players SET region=? WHERE id=?', region, pid)
        self.run('UPDATE ranks SET region=? WHERE season=? AND player=?', region, self.season, pid)

    def link(self, pid, other, kind, on):
        if on:
            if self.one('SELECT COUNT(*) FROM links WHERE player=? AND kind=?', pid, kind)[0] < 100:
                self.run('INSERT OR IGNORE INTO links VALUES(?,?,?)', pid, other, kind)
        else:
            self.run('DELETE FROM links WHERE player=? AND other=? AND kind=?', pid, other, kind)

    def links(self, pid, kind):
        return {r[0] for r in self.all('SELECT other FROM links WHERE player=? AND kind=?', pid, kind)}

    # ---- temporadas
    def season_check(self):
        """Abre a primeira, ou encerra a que passou da data. Devolve True se virou."""
        now, s = self.now(), self.one('SELECT * FROM seasons ORDER BY n DESC LIMIT 1')
        if s and now < s['end']:
            self.season = s['n']
            return False
        with self:
            if s and not s['closed']:
                self.close_season(s['n'])
            n = s['n'] + 1 if s else 1
            self.run('INSERT INTO seasons(n,start,end) VALUES(?,?,?)', n, now, now + self.cfg['temporada']['dias'] * DAY)
            self.season = n
        return True

    def close_season(self, n):
        t = self.cfg['temporada']
        rows = self.all('SELECT * FROM ranks WHERE season=? AND placed=1 ORDER BY rp DESC, mmr DESC, player', n)
        for pos, r in enumerate(rows, 1):
            k, level = self.rank(r['rp'])[:2]
            self.run('INSERT INTO finals VALUES(?,?,?,?,?,?,?,?)', n, r['player'], pos, r['rp'], k, level, r['w'], r['l'])
            # (a recompensa segue a maior patente da temporada; so um titulo para mostrar, nada que mude uma luta)
            best = [v for at, v in sorted(t['recompensas'].items(), key=lambda x: int(x[0])) if int(at) <= self.rank(r['peak'])[0]]
            titles = best[-1:] + ([t['campeao']] if pos == 1 else [])
            for title in titles:
                title = '%s S%d' % (title, n)
                self.run('INSERT OR IGNORE INTO rewards VALUES(?,?,?)', r['player'], n, title)
                self.run('UPDATE players SET title=? WHERE id=?', title, r['player'])
            self.shop.season(r['player'], n, self.rank(r['peak'])[0])
        self.run('UPDATE seasons SET closed=1, end=MIN(end,?) WHERE n=?', self.now(), n)

    def rating(self, pid):
        """A linha do jogador nesta temporada, herdada da anterior com o reset parcial."""
        r = self.one('SELECT * FROM ranks WHERE season=? AND player=?', self.season, pid)
        if r:
            return r
        c, t = self.cfg['rating'], self.cfg['temporada']
        old = self.one('SELECT * FROM ranks WHERE player=? ORDER BY season DESC LIMIT 1', pid)
        region = self.player(pid)['region']
        if old:
            mmr, rd = c['mmr'] + (old['mmr'] - c['mmr']) * t['mmr_mantido'], min(c['rd'], old['rd'] + t['rd_soma'])
            rp = round(old['rp'] * t['rp_mantido'])
            self.run('INSERT INTO ranks(season,player,mmr,rd,vol,rp,peak,region) VALUES(?,?,?,?,?,?,?,?)', self.season, pid, mmr, rd, old['vol'], rp, 0, region)
        else:
            self.run('INSERT INTO ranks(season,player,mmr,rd,vol,region) VALUES(?,?,?,?,?,?)', self.season, pid, c['mmr'], c['rd'], c['vol'], region)
        return self.one('SELECT * FROM ranks WHERE season=? AND player=?', self.season, pid)

    def rank(self, rp):
        return ranque.rank(self.cfg['patentes'], rp)

    # ---- partidas
    def casual(self, mid, fight, kind, pids, chars, winner, reason, secs, steps):
        """Um resultado sem RP. False: essa luta ja estava registrada."""
        with self:
            if not self.run('INSERT OR IGNORE INTO matches(id,fight,kind,season,p0,p1,c0,c1,winner,reason,at,secs,steps) VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?)',
                            mid, fight, kind, self.season, *pids, *chars, winner, reason, self.now(), secs, steps).rowcount:
                return False
            for i, p in enumerate(pids):
                col = 'd' if winner < 0 else 'w' if winner == i else 'l'
                self.run('UPDATE players SET %s=%s+1 WHERE id=?' % (col, col), p)
        return True

    def void(self, mid, fight, pids, reason, steps=0):
        """Uma ranqueada que nao vale: fica no registro, sem mudar nada."""
        self.run('INSERT OR IGNORE INTO matches(id,fight,kind,season,p0,p1,c0,c1,winner,reason,at,secs,steps) VALUES(?,?,\'R\',?,?,?,-1,-1,-2,?,?,0,?)',
                 mid, fight, self.season, *pids, reason, self.now(), steps)

    def pair_today(self, a, b):
        return self.one('SELECT COUNT(*) FROM matches WHERE kind=\'R\' AND winner>-2 AND at>? AND (p0=? AND p1=? OR p0=? AND p1=?)',
                        self.now() - DAY, a, b, b, a)[0]

    def ranked(self, mid, fight, pids, chars, winner, reason, secs, steps, left=-1):
        """Uma ranqueada valida: rating, RP e patente dos dois, uma vez so. left: quem abandonou.
        mid e o confronto; fight, a luta dele (0 a primeira, 1 a revanche), cada uma com o seu registro.
        Devolve None se ja estava registrada, senao [(rp antes, rp depois, colocacoes feitas, bonus), ...]"""
        c, g = self.cfg['rating'], self.cfg['integridade']
        with self:
            if self.one('SELECT 1 FROM matches WHERE id=? AND fight=?', mid, fight):
                return None
            repeat, r, out, deltas = self.pair_today(*pids), [self.rating(p) for p in pids], [], []
            more = [0, 0]
            # (os mesmos dois o dia todo: cada vez vale menos, depois nada)
            worth = 1 if repeat < g['par_dia_cheio'] else .5 if repeat < g['par_dia_max'] else 0
            for i, p in enumerate(pids):
                me, it = r[i], r[1 - i]
                score = .5 if winner < 0 else float(winner == i)
                mmr, rd, vol = ranque.glicko2(c, me['mmr'], me['rd'], me['vol'], it['mmr'], it['rd'], score) if worth else (me['mmr'], me['rd'], me['vol'])
                if worth == .5:
                    mmr = (mmr + me['mmr']) / 2
                games, rp, placed = me['games'] + 1, me['rp'], me['placed']
                if not placed and games >= c['colocacao']:
                    placed = 1
                    first = not self.one('SELECT 1 FROM finals WHERE player=?', p)
                    # (a primeira vez comeca pelo rating; nas outras temporadas, pelo que sobrou do RP, ajustado por ele)
                    rp = min(c['colocacao_rp_max'], round(ranque.target(c, mmr))) if first else round((rp + min(ranque.target(c, mmr), rp + 600)) / 2)
                elif placed:
                    d = ranque.rp_change(c, rp, me['mmr'], me['rd'], it['mmr'], it['rd'], score)
                    more[i] = ranque.bonus(c, d, rp, score, fight, me['streak'] + 1)
                    if score == 1:
                        more[i] = round(more[i] * worth)
                    rp += (round(d * worth) if d > 0 else d) + more[i]
                if i == left and placed:
                    rp -= g['abandono_rp']
                rp = max(0, rp)
                streak = me['streak'] + 1 if score == 1 else 0
                col = 'd' if winner < 0 else 'w' if winner == i else 'l'
                self.run('UPDATE ranks SET mmr=?,rd=?,vol=?,rp=?,games=?,placed=?,streak=?,best=MAX(best,?),peak=MAX(peak,?),%s=%s+1 WHERE season=? AND player=?'
                         % (col, col), mmr, rd, vol, rp, games, placed, streak, streak, rp if placed else 0, self.season, p)
                if placed:
                    self.run('UPDATE players SET peak=MAX(peak,?) WHERE id=?', rp, p)
                deltas.append(rp - me['rp'] if placed and me['placed'] else 0)
                out.append((me['rp'] if me['placed'] else -1, rp if placed else -1, games, more[i] if score == 1 else 0))
            self.run('INSERT INTO matches VALUES(?,?,\'R\',?,?,?,?,?,?,?,?,?,?,?,?,?,?)', mid, fight, self.season, *pids, *chars, winner, reason, self.now(),
                     secs, steps, *deltas, out[0][1], out[1][1])
            if repeat >= g['par_dia_max']:
                for i in (0, 1):
                    self.flag(pids[i], 'par', mid, pids[1 - i])
            if 0 < steps < g['luta_curta_passos'] and left < 0:
                self.flag(pids[1 - max(0, winner)], 'curta', mid, pids[max(0, winner)])
            if left >= 0:
                self.abandon(pids[left], mid, pids[1 - left])
        return out

    # ---- integridade
    def flag(self, pid, kind, mid, other):
        self.run('INSERT INTO flags VALUES(?,?,?,?,?)', pid, kind, mid, other, self.now())

    def abandon(self, pid, mid, other):
        g = self.cfg['integridade']
        self.flag(pid, 'abandono', mid, other)
        n = self.one('SELECT COUNT(*) FROM flags WHERE player=? AND kind=\'abandono\' AND at>?', pid, self.now() - g['abandono_dias'] * DAY)[0]
        self.lock(pid, 60 * g['abandono_min'][min(n, len(g['abandono_min'])) - 1])

    def dispute(self, pid, mid, other):
        """Os dois lados contaram lutas diferentes. Uma vez pode ser defeito; contra varios rivais, e a mesma pessoa."""
        g = self.cfg['integridade']
        self.flag(pid, 'disputa', mid, other)
        if self.disputes(pid) >= g['disputas_max']:
            self.lock(pid, 3600 * g['disputa_bloqueio_h'])

    def disputes(self, pid):
        """Contra quantos rivais diferentes, nestes dias."""
        return self.one('SELECT COUNT(DISTINCT other) FROM flags WHERE player=? AND kind=\'disputa\' AND at>?', pid,
                        self.now() - self.cfg['integridade']['disputa_dias'] * DAY)[0]

    def charge(self, pid):
        """RP a menos, sem nada para o outro."""
        self.run('UPDATE ranks SET rp=MAX(0,rp-?) WHERE season=? AND player=? AND placed=1', self.cfg['integridade']['disputa_rp'], self.season, pid)

    def dodge(self, pid, mid, other):
        """Saiu de uma ranqueada ja encontrada, antes de a luta comecar: algumas passam, depois espera."""
        g = self.cfg['integridade']
        self.flag(pid, 'esquiva', mid, other)
        n = self.one('SELECT COUNT(*) FROM flags WHERE player=? AND kind=\'esquiva\' AND at>?', pid, self.now() - DAY)[0]
        if n > g['esquivas_livres']:
            self.lock(pid, 60 * g['esquiva_min'] * (n - g['esquivas_livres']))

    def lock(self, pid, seconds):
        self.run('UPDATE players SET locked=MAX(locked,?) WHERE id=?', self.now() + seconds, pid)

    def locked(self, pid):
        """Segundos ate poder jogar ranqueada."""
        return max(0, self.player(pid)['locked'] - self.now())

    # ---- consultas
    def position(self, r, region=None):
        if not r or not r['placed']:
            return 0
        q, a = 'SELECT COUNT(*) FROM ranks WHERE season=? AND placed=1 AND rp>?', [r['season'], r['rp']]
        if region:
            q, a = q + ' AND region=?', a + [region]
        return self.one(q, *a)[0] + 1

    def top(self, region, page, size=6):
        q = ('SELECT r.*, p.name, p.title FROM ranks r JOIN players p ON p.id=r.player WHERE r.season=? AND r.placed=1 AND p.banned=0 %s '
             'ORDER BY r.rp DESC, r.player LIMIT ? OFFSET ?') % ('AND r.region=?' if region else '')
        return self.all(q, *([self.season] + ([region] if region else []) + [size, page * size]))

    def history(self, pid, n=6):
        half = 'SELECT * FROM (SELECT rowid AS n, * FROM matches WHERE %s=? AND winner>-2 ORDER BY at DESC, rowid DESC LIMIT ?)'
        return self.all(half % 'p0' + ' UNION ALL ' + half % 'p1' + ' ORDER BY at DESC, n DESC LIMIT ?', pid, n, pid, n, n)

    def note_match(self, mid, p0, p1):
        self.run('INSERT OR IGNORE INTO match_sides VALUES(?,?,?,?)', mid, p0, p1, self.now())

    def played_match(self, pid, mid):
        return bool(self.one('SELECT 1 FROM match_sides WHERE match=? AND (p0=? OR p1=?)', mid, pid, pid)
                    or self.one('SELECT 1 FROM matches WHERE id=? AND (p0=? OR p1=?)', mid, pid, pid))

    def save_log(self, pid, mid, data):
        """O log de um jogador numa partida. O mesmo par troca o anterior."""
        self.run('INSERT OR REPLACE INTO match_logs VALUES(?,?,?,?)', mid, pid, self.now(), data)

    def match_log(self, mid, pid):
        return self.one('SELECT data FROM match_logs WHERE match=? AND player=?', mid, pid)

    def logs_of(self, mid):
        return self.all('SELECT player, at, length(data) n FROM match_logs WHERE match=? ORDER BY player', mid)

    def drop_old_logs(self, days=7):
        cut = self.now() - days * DAY
        self.run('DELETE FROM match_logs WHERE at<?', cut)
        self.run('DELETE FROM match_sides WHERE at<?', cut)

    def played(self, pid):
        """Segundos de luta online."""
        return self.one('SELECT COALESCE(SUM(secs),0) FROM matches WHERE (p0=? OR p1=?) AND winner>-2', pid, pid)[0]

    def favourite(self, pid):
        """(o lutador mais usado, quantas lutas com ele)"""
        r = self.one('SELECT c, COUNT(*) AS n FROM (SELECT c0 AS c FROM matches WHERE p0=? AND winner>-2 UNION ALL SELECT c1 FROM matches WHERE p1=? AND winner>-2) '
                     'WHERE c>=0 GROUP BY c ORDER BY n DESC, c LIMIT 1', pid, pid)
        return (r['c'], r['n']) if r else (-1, 0)

    def face(self, pid):
        """O lutador que a pessoa pos no perfil; -1: nenhum ainda (o jogo mostra o mais usado)."""
        r = self.one('SELECT c FROM faces WHERE player=?', pid)
        return r['c'] if r else -1

    def set_face(self, pid, c):
        self.run('INSERT INTO faces VALUES(?,?) ON CONFLICT(player) DO UPDATE SET c=excluded.c', pid, c)

    def find(self, name, n=8):
        like = name.replace('\\', '\\\\').replace('%', '\\%').replace('_', '\\_') + '%'
        return self.all("SELECT id, name FROM players WHERE banned=0 AND pass<>'' AND name LIKE ? ESCAPE '\\' ORDER BY name=? DESC, LENGTH(name), name LIMIT ?", like, name, n)

    def last_fighter(self, pid):
        """O lutador da ultima luta, -1 nenhum: o rosto de quem espera numa mesa."""
        r = self.one('SELECT CASE WHEN p0=? THEN c0 ELSE c1 END FROM matches WHERE p0=? OR p1=? ORDER BY at DESC LIMIT 1', pid, pid, pid)
        return r[0] if r else -1

    def throne(self, lobby, station, pid, streak):
        k = self.cfg['koth']
        pts = k['ponto_vitoria'] + k['ponto_sequencia'] * (streak - 1)
        self.run('INSERT INTO thrones VALUES(?,?,?,1,?,?) ON CONFLICT DO UPDATE SET wins=wins+1, best=MAX(best,excluded.best), points=points+excluded.points',
                 lobby, station, pid, streak, pts)


def hash_pass(password, n):
    """scrypt: lento de proposito, para que um banco copiado nao entregue as senhas."""
    salt = secrets.token_bytes(16)
    return '%d$%s$%s' % (n, salt.hex(), hashlib.scrypt(password.encode(), salt=salt, n=n, r=8, p=1, maxmem=1 << 26).hex())


def check_pass(password, kept):
    n, salt, h = kept.split('$')
    return hmac.compare_digest(h, hashlib.scrypt(password.encode(), salt=bytes.fromhex(salt), n=int(n), r=8, p=1, maxmem=1 << 26).hex())


def digest(token):
    return hashlib.sha256(token.encode()).hexdigest()
