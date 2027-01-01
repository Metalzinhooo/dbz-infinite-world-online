"""A conexao dos menus: perfil, listas, lobby e chat. Um comando por linha; respostas de varias linhas acabam em END.
Nada aqui muda RP, patente ou resultado: isso so acontece em banco.py, pelo que as partidas contam."""
import asyncio
import inspect
import logging
import re
import time

import emoji
import regras
from banco import check_pass, hash_pass
from lobby import Lobby
from loja import No, FIGHTERS
from rede import line


async def read_n(r, n, seconds=20):
    out = b''
    while len(out) < n:
        chunk = await asyncio.wait_for(r.read(n - len(out)), seconds)
        if not chunk:
            raise asyncio.IncompleteReadError(out, n)
        out += chunk
    return out

QUIET_S = 45
NAME = re.compile(r'[A-Z0-9 ._!\-]{1,11}\Z')
PASSWORD = re.compile(r'[!-{}~]{4,24}\Z')                         # (letras, numeros e sinais; sem espaco nem |)
TITLE = re.compile(r'[A-Z0-9 ._!\-]{1,15}\Z')
CALL_S, CALL_SIZE = 15, 8                                    # um convite: segundos para responder, e os lugares da sala que ele cria
REGIONS = ('--', 'SA', 'NA', 'EU', 'AF', 'AS', 'OC')
log = logging.getLogger('salas')


def good_name(name):
    """Sem espacos que nao se veem: dois nomes iguais na tela nao podem ser duas contas."""
    return bool(NAME.match(name)) and name == ' '.join(name.split())


class Session:
    """Uma por jogador; a nova derruba a antiga."""
    def __init__(self, server, conn, p, token):
        self.s, self.conn, self.p, self.b, self.token = server, conn, p, server.bank, token
        self.tokens, self.at = 40.0, time.monotonic()
        self.chat, self.chat_at = float(server.cfg['lobby']['chat_rajada']), self.at

    def send(self, text):
        if self.conn.backlog() > 1 << 18:
            self.conn.close()
            return
        self.conn.write(emoji.wire(text, self.p.version).encode('latin-1', 'replace'))             # (a letra do jogo é Latin-1: os acentos aparecem)

    async def run(self, text):
        p, old = self.p, self.p.session
        p.session = self
        if old:
            old.send('ERR ELSEWHERE\n')
            old.conn.close()
        if p.lobby:                                               # (voltou a tempo: continua onde estava)
            p.lobby.join(p)
        try:
            while True:
                now = time.monotonic()
                self.tokens = min(40, self.tokens + (now - self.at) * 10) - 1
                self.at = now
                if self.tokens < 0:
                    self.send('ERR SPAM\n')
                    return
                word, _, rest = text.partition(' ')
                if word == 'LOG':
                    out = await self.do_log(rest)
                    if out:
                        self.send(out)
                    await self.conn.drain()
                    text = await line(self.conn.r, QUIET_S)
                    continue
                fn = getattr(self, 'do_' + word.lower(), None) if re.fullmatch('[A-Z]{1,9}', word) else None
                try:
                    out = fn(rest) if fn else 'NO COMMAND\n'
                    if inspect.isawaitable(out):
                        out = await out
                except No as e:
                    out = 'NO %s\n' % e
                except (ValueError, IndexError, KeyError):
                    out = 'NO BAD\n'
                if out:
                    self.send(out)
                await self.conn.drain()
                text = await line(self.conn.r, QUIET_S)
        finally:
            if p.session is self:
                p.session = None
                if p.lobby:
                    p.lobby.members[p.pid].away, p.lobby.dirty = time.monotonic(), True

    def do_p(self, _):
        return 'P\n'

    async def do_log(self, rest):
        """O log desta partida, mandado pelo jogo depois dela. O servidor guarda 7 dias."""
        mid, _, size = rest.partition(' ')
        if not re.fullmatch('[0-9A-F]{8}', mid) or not size.isdigit():
            return 'NO LOG\n'
        n = int(size)
        if not 1 <= n <= 2 << 20:
            return 'NO LOG\n'
        data = await read_n(self.conn.r, n)
        if not self.played(mid):
            return 'NO LOG\n'
        self.b.save_log(self.p.pid, mid, data)
        return 'OK LOG\n'

    def played(self, mid):
        if self.p.match and self.p.match.mid == mid:
            return True
        return self.b.played_match(self.p.pid, mid)

    def do_knows(self, _):
        """Este jogo sabe lutar com as regras de uma sala (regras.py)."""
        self.p.knows = True
        return ''

    def do_balls(self, _):
        return self.s.spheres.card(self.p.pid)

    def do_ms(self, rest):
        """O ping do jogo ate aqui, que ele mesmo mediu (P e a resposta), para a lista do lobby."""
        ms = max(0, min(9999, int(rest)))
        if ms != getattr(self.p, 'ms', 0):
            self.p.ms = ms
            if self.p.lobby:
                self.p.lobby.dirty = True
        return ''

    # ---- perfil
    def do_prof(self, pid):
        b, pid = self.b, pid or self.p.pid
        p = b.player(pid)
        if not p:
            return 'NO GONE\n'
        r = b.one('SELECT * FROM ranks WHERE season=? AND player=?', b.season, pid)
        rp = r['rp'] if r and r['placed'] else -1
        k, l, floor, nxt = b.rank(rp) if rp >= 0 else (-1, 0, 0, 0)
        return 'PROF ' + '|'.join(map(str, self.card(pid, p, r, rp, k, l, floor, nxt) + (b.face(pid), b.shop.look_on(pid, b.face(pid))))) + '\n' + ''.join(self.hist(pid, m) for m in b.history(pid)) + 'END\n'

    def card(self, pid, p, r, rp, k, l, floor, nxt):
        b = self.b
        pk = b.rank(p['peak'])[:2] if p['peak'] >= 0 else (-1, 0)
        z = r or dict.fromkeys(('w', 'l', 'd', 'streak', 'best', 'games'), 0)
        return (pid, p['name'], p['title'], p['region'], k, l, rp, floor, nxt, *pk, b.position(r), b.position(r, p['region']) if r else 0, z['w'], z['l'],
             z['d'], z['streak'], z['best'], z['games'], b.cfg['rating']['colocacao'], p['w'], p['l'], p['d'], int(pid in self.s.players),
             int(pid in b.links(self.p.pid, 'F')), int(pid in self.p.blocked), b.season, b.locked(pid) if pid == self.p.pid else 0,
             b.shop.wallet(pid)['coins'] if pid == self.p.pid else 0)

    def do_card(self, pid):
        """O cartao de um jogador. O saldo so vai para o dono: para os outros, -1."""
        b, pid = self.b, pid or self.p.pid
        p = b.player(pid)
        if not p or p['banned']:
            return 'NO GONE\n'
        r = b.one('SELECT * FROM ranks WHERE season=? AND player=?', b.season, pid)
        rp = r['rp'] if r and r['placed'] else -1
        me = pid == self.p.pid
        hid = self.s.players.get(pid)
        f = self.card(pid, p, r, rp, *(b.rank(rp) if rp >= 0 else (-1, 0, 0, 0)))[:-1]
        f += (b.shop.wallet(pid)['coins'] if me else -1, p['created'] or 0, 0 if hid and hid.session else b.now() - (p['seen'] or 0),
              b.played(pid), *b.favourite(pid), b.face(pid), b.shop.look_on(pid, b.face(pid)))
        return 'CARD ' + '|'.join(map(str, f)) + '\n' + ''.join(self.hist(pid, m) for m in b.history(pid, 8)) + 'END\n'

    def do_find(self, name):
        """Quem tem esse nome, ou um que comeca assim."""
        if not NAME.match(name) or not name.strip():
            return 'NO NAME\n'
        rows = self.b.find(name.strip())
        return 'FOUND\n' + ''.join('R %s|%s|%d\n' % (r['id'], r['name'], int(r['id'] in self.s.players)) for r in rows) + 'END\n'

    def hist(self, pid, m):
        i = 0 if m['p0'] == pid else 1
        other = m['p%d' % (1 - i)]
        o = self.b.player(other)
        return 'H %s|%s|%d|%d|%d|%s|%s|%d|%s\n' % (
            m['kind'], 'D' if m['winner'] < 0 else 'W' if m['winner'] == i else 'L', m['d%d' % i], m['c%d' % i], m['c%d' % (1 - i)], other,
            o['name'] if o else '?', self.b.now() - m['at'], m['reason'])

    def do_last(self, _):
        """A ultima ranqueada: o que mudou. O jogo pergunta depois da luta."""
        m, b = self.b.one('SELECT * FROM matches WHERE kind=\'R\' AND (p0=? OR p1=?) ORDER BY at DESC, rowid DESC LIMIT 1', self.p.pid, self.p.pid), self.b
        if not m:
            return 'NO GONE\n'
        i, need = 0 if m['p0'] == self.p.pid else 1, b.cfg['rating']['colocacao']
        r, after, d = b.rating(self.p.pid), m['a%d' % i], m['d%d' % i]
        new = b.rank(after) if after >= 0 else (-1, 0, 0, 0)
        old = b.rank(after - d)[:2] if after >= 0 and r['games'] > need else (-1, 0)
        return 'LAST %s|%s|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%s|%s|%d\n' % (
            m['id'], 'V' if m['winner'] == -2 else 'D' if m['winner'] < 0 else 'W' if m['winner'] == i else 'L', d, after, *old, *new,
            r['games'], need, m['reason'], b.player(m['p%d' % (1 - i)])['name'], r['streak'])

    def do_top(self, rest):
        region, page, *past = rest.split(' ')
        page, b = max(0, min(10000, int(page))), self.b
        if region not in REGIONS:
            raise ValueError
        region = None if region == '--' else region
        o = []
        past = int(past[0]) if past else 0
        if past and past != b.season:                             # (uma temporada encerrada)
            sql = 'FROM finals f JOIN players p ON p.id=f.player WHERE f.season=?' + (' AND p.region=?' if region else '')
            args = [past] + ([region] if region else [])
            for r in b.all('SELECT f.*, p.name %s ORDER BY f.pos LIMIT 6 OFFSET ?' % sql, *args, page * 6):
                o.append('R %d|%s|%s|%d|%d|%d|%d|%d\n' % (r['pos'], r['player'], r['name'], r['rank'], r['level'], r['rp'], r['w'], r['l']))
            return 'TOP %s|%d|%d\n' % (region or '--', page, b.one('SELECT COUNT(*) ' + sql, *args)[0]) + ''.join(o) + 'END\n'
        for n, r in enumerate(b.top(region, page), 1):
            k = b.rank(r['rp'])
            o.append('R %d|%s|%s|%d|%d|%d|%d|%d\n' % (page * 6 + n, r['player'], r['name'], k[0], k[1], r['rp'], r['w'], r['l']))
        total = b.one('SELECT COUNT(*) FROM ranks WHERE season=? AND placed=1' + (' AND region=?' if region else ''), b.season, *([region] if region else []))[0]
        return 'TOP %s|%d|%d\n' % (region or '--', page, total) + ''.join(o) + 'END\n'

    def do_season(self, _):
        b, p = self.b, self.p.pid
        s = b.one('SELECT * FROM seasons WHERE n=?', b.season)
        out = 'SEASON %d|%d|%d\n' % (s['n'], s['end'] - b.now(), b.cfg['temporada']['dias'])
        for f in b.all('SELECT * FROM finals WHERE player=? ORDER BY season DESC LIMIT 5', p):
            out += 'F %d|%d|%d|%d|%d\n' % (f['season'], f['pos'], f['rp'], f['rank'], f['level'])
        return out + ''.join('W %s\n' % r[0] for r in b.all('SELECT title FROM rewards WHERE player=? ORDER BY season DESC LIMIT 12', p)) + 'END\n'

    def do_name(self, name):
        if not good_name(name):
            return 'NO NAME\n'
        if no := self.b.rename(self.p.pid, name):
            return 'NO %s\n' % no
        self.p.name = name
        if self.p.lobby:
            self.p.lobby.dirty = True
        return 'OK NAME\n'

    async def do_passwd(self, rest):
        """Outra senha. Os outros aparelhos saem da conta."""
        old, new = rest.split('|')
        s, c = self.s, self.s.cfg['contas']
        kept, key = self.b.player(self.p.pid)['pass'], ('conta', self.p.name)
        if not PASSWORD.match(new):
            return 'NO WEAK\n'
        if s.tries(key, c['erros_conta']):
            return 'NO SPAM\n'
        s.wrong[key].append(time.monotonic())
        if kept and not await s.slow(check_pass, old, kept):
            return 'NO WRONG\n'
        s.wrong.pop(key, None)
        self.b.set_pass(self.p.pid, await s.slow(hash_pass, new, c['scrypt_n']))
        self.b.drop_keys(self.p.pid, self.token)
        return 'OK PASSWD\n'

    def do_logout(self, _):
        self.b.drop_key(self.token)
        return 'OK LOGOUT\n'

    def do_region(self, region):
        if region not in REGIONS:
            raise ValueError
        self.b.set_region(self.p.pid, region)
        self.p.region = region
        return 'OK REGION\n'

    def do_face(self, c):
        """O lutador do perfil: 0 a 41, a ordem da tela de escolha."""
        c = int(c)
        if not 0 <= c < 42:
            raise ValueError
        self.b.set_face(self.p.pid, c)
        return 'OK FACE\n'

    def do_title(self, title):
        if title and not self.b.one('SELECT 1 FROM rewards WHERE player=? AND title=?', self.p.pid, title):
            return 'NO TITLE\n'
        self.b.run('UPDATE players SET title=? WHERE id=?', title, self.p.pid)
        return 'OK TITLE\n'

    def link(self, rest, kind):
        on, _, pid = rest.partition(' ')
        if pid == self.p.pid or not self.b.player(pid):
            raise ValueError
        self.b.link(self.p.pid, pid, kind, on == '1')

    def do_friend(self, rest):
        self.link(rest, 'F')
        return 'OK FRIEND\n'

    def do_block(self, rest):
        self.link(rest, 'B')
        self.p.blocked = self.b.links(self.p.pid, 'B')
        return 'OK BLOCK\n'

    def do_report(self, rest):
        reason, _, pid = rest.partition(' ')
        no = self.s.reports.make(self.p, pid, int(reason))
        return 'NO %s\n' % no if no else 'OK REPORT\n'

    def do_friends(self, _):
        o = []
        for pid in self.b.links(self.p.pid, 'F'):
            on, name = self.s.players.get(pid), self.b.player(pid)['name']
            o.append((not on, name, 'R %s|%s|%d|%s\n' % (pid, name, bool(on), on.lobby.code if on and on.lobby and not on.lobby.private else '-')))
        return 'FRIENDS\n' + ''.join(x[2] for x in sorted(o)[:60]) + 'END\n'

    # ---- moedas, objetivos e loja (loja.py)
    def do_shop(self, _):
        s, p = self.b.shop, self.p.pid
        worn, o = s.worn(p), ['SHOP %d\n' % s.wallet(p)['coins']]
        o += ['K %s\n' % c for c in self.b.cfg['loja']['categorias']]
        o += ['I %s|%s|%d|%d|%d|%s|%s\n' % (i['id'], i['cat'], i['preco'], s.has(p, i['id']), worn.get(i['cat']) == i['id'], i.get('icone', '-'), i['nome']) for i in s.items()[:90]
              if not i.get('so_codigo') or s.has(p, i['id'])]
        o += ['Y %s|%d|%s\n' % (k['id'], n, k['nome']) for k in self.b.cfg['loja'].get('chaves', []) for n in [s.keys(p).get(k['id'], 0)] if n]
        won = s.last_win(p)
        if won:                                                   # (o bau da luta que ele acabou de vencer: a luta, as moedas, a raridade)
            o.append('Q %s|%d|%d\n' % won)
        o.append('W %s\n' % (s.suits_line(p) or '0'))            # (o traje de cada lutador)
        o += ['H %d|%x\n' % x for x in s.some(p)]                # (trajes de alguns lutadores de um pacote; jogos antigos nao olham)
        return ''.join(o) + 'END\n'

    def do_chests(self, _):
        """Os baus: o preco, o que cada um tem com a raridade, o que a conta ja tirou, as chances e a garantia."""
        s, p, r = self.b.shop, self.p.pid, self.b.cfg['loja'].get('sorteio')
        if not r:
            return 'NO GONE\n'
        done, most = s.today_opened(p)                            # (no fim: quantos por dia, quantos hoje, quanto falta para o dia virar)
        o = ['CHESTS %d\n' % s.wallet(p)['coins'], 'O %s\n' % '|'.join(map(str, r['chances'] + r['repetida'] + r['garantia'] + [most, done, s.day_start(s.today() + 1) - self.b.now()]))]
        icon, keys, e = {i['id']: i.get('icone', '-') for i in s.b.cfg['loja']['itens']}, s.keys(p), s.season_event()
        icon.update({k['id']: 'Y%d' % n for n, k in enumerate(s.b.cfg['loja'].get('chaves', []))})      # (Y: uma chave, pela ordem; Z: Zeni)
        for c in s.chests():
            if c.get('so_codigo') or c.get('vitoria'):
                continue
            k = s.key(c.get('chave', '')) or {'id': '-', 'preco': 0}         # (preco -1: essa chave nao se vende; no fim, quanto falta do evento dela)
            way = 1 if k.get('evento') else 2 if k.get('esferas') else 0      # (de onde a chave vem; as chances, se o bau tem as dele; e do gratis, quanto falta e de quanto em quanto)
            o.append('C %s|%s|%d|%s|%d|%d|%d|%s|%d|%d|%d|%d%s\n' % (c['id'], c['cat'], c['preco'], c['nome'], *s.dry(p, c['id']), k['id'], keys.get(k['id'], 0),
                                                              k.get('preco', -1), e['ate'] - self.b.now() if e and e['chave'] == k['id'] else 0,
                                                              way, ''.join('|%d' % n for n in [*(s.own_odds(c) or []), *([s.free_in(p, c), r.get('gratis', 120) * 60] if c.get('gratis') else [])])))
            if s.fresh(c):
                o.append('N %s\n' % c['id'])                      # (em destaque)
            all_, got = ''.join(str(x) for _, x in s.prizes(c)), s.got(p, c)
            parts = [(icon[k] + ('*' if len(s.who(k)) == FIGHTERS else ':' + ','.join(map(str, s.who(k)))), len(s.who(k))) for k in c.get('pacotes', [])]
            if c.get('itens'):
                parts.append((','.join(icon.get(k, k) for k in c['itens']), len(c['itens'])))
            for what, n in parts:                                  # (os premios em ordem: uma linha de cada pacote, uma dos soltos)
                o.append('P %s|%s|%s|%x\n' % (c['id'], what, all_[:n], got & (1 << n) - 1))
                all_, got = all_[n:], got >> n
        return ''.join(o) + 'END\n'

    def do_open(self, rest):
        cid, price = rest.split('|')
        if self.s.control.shut('shop'):
            raise No('GONE')
        k, rarity, new, back = self.b.shop.open(self.p.pid, cid, int(price))
        log.info('%s abriu %s por %s: premio %d, raridade %d%s', self.p.name, cid, price, k, rarity, '' if new else ', repetido, +%d' % back)
        return 'OK OPEN %s|%d|%d|%d|%d\n' % (cid, k, rarity, new, back)

    def do_goals(self, _):
        s, p, now = self.b.shop, self.p.pid, self.b.now()
        n, gift, taken = s.daily(p)
        o = ['GOALS %d|%d|%d|%d|%d|%d|%d\n' % (s.wallet(p)['coins'], n, gift, taken, len(self.b.cfg['moedas']['diario']), s.day_start(s.today() + 1) - now,
                                              s.week_start() + 7 * 86400 - now)]
        o.append('P %s\n' % '|'.join(map(str, self.b.cfg['moedas']['diario'])))
        o += ['G %s|%s|%s|%d|%d|%d|%d\n' % g for g in s.goals(p)]
        won, e, w = self.b.cfg['loja'].get('chaves_ganhas', {}), s.season_event(), self.b.cfg['loja']
        if w.get('chaves'):                                       # (o que da chave: os dias do presente, os tres do dia, cada um da semana)
            o.append('J %s|%d|%d\n' % (','.join(map(str, won.get('diario', []))), won.get('objetivos_do_dia', 0), won.get('objetivos_da_semana', 0)))
        if e:
            o.append('V %s|%s|%d\n' % (e['chave'], e['nome'], e['ate'] - now))
        o += ['E %d|%s|%d\n' % (r['amount'], r['reason'], now - r['at']) for r in self.b.all('SELECT * FROM ledger WHERE player=? AND amount<>0 ORDER BY id DESC LIMIT 8', p)]
        return ''.join(o) + 'END\n'

    def do_daily(self, _):
        coins, keys = self.b.shop.take_daily(self.p.pid)
        return 'OK DAILY %d%s\n' % (coins, '|' + ','.join(keys) if keys else '')

    def do_claim(self, gid):
        coins, keys = self.b.shop.claim(self.p.pid, gid)
        return 'OK CLAIM %d%s\n' % (coins, '|' + ','.join(keys) if keys else '')

    def do_buykey(self, rest):
        kid, price = rest.split('|')
        if self.s.control.shut('shop'):
            raise No('GONE')
        n = self.b.shop.buy_key(self.p.pid, kid, int(price))
        log.info('%s comprou a chave %s por %s', self.p.name, kid, price)
        return 'OK KEY %s|%d\n' % (kid, n)

    def do_buy(self, rest):
        item, price = rest.split('|')
        if self.s.control.shut('shop'):
            raise No('GONE')
        self.b.shop.buy(self.p.pid, item, int(price))
        log.info('%s comprou %s por %s', self.p.name, item, price)
        return 'OK BUY %s\n' % item

    def do_code(self, code):
        """Um codigo de presente. Poucos erros por conta, para ninguem adivinhar."""
        key = ('codigo', self.p.pid)
        if self.s.tries(key, 5):
            return 'NO CODEWAIT\n'
        try:
            coins, name = self.b.shop.redeem(self.p.pid, code)
        except No as e:
            if str(e) == 'CODE':
                self.s.wrong[key].append(time.monotonic())
            raise
        log.info('%s resgatou um codigo: %s', self.p.name, name or '%d moedas' % coins)
        return 'OK CODE %d|%s\n' % (coins, name)

    def do_wear(self, rest):
        slot, item, *chr = rest.split('|')
        self.b.shop.wear(self.p.pid, slot, item, int(chr[0]) if chr else None)
        return 'OK WEAR %s\n' % item

    # ---- salas e partidas abertas
    def do_rooms(self, _):
        o = []
        for x in self.s.rooms.values():
            h, busy = x.seat.p, bool(x.match)
            if x.public and h is not self.p:
                o.append((busy, 'R %s|%d|%d|%d|%d|%s|%s|%s|%s\n' % (x.rid, bool(x.password), 1 + busy, 2, h.rtt, h.region, h.name, x.name,
                                                                  x.match.mid if busy and x.match.watchable() else '-')))
        return 'ROOMS\n' + ''.join(t for _, t in sorted(o, key=lambda x: x[0])[:50]) + 'END\n'

    def do_matches(self, _):
        """As lutas que se pode assistir."""
        o = [m for m in self.s.matches.values() if m.watchable(self.p.lobby)]
        return 'MATCHES\n' + ''.join('R %s|%s|%s|%s|%d|%d|%d|%d|%s\n' % (
            m.mid, m.kind, *m.names(), m.chars[0], m.chars[1], m.seconds(), len(m.watchers), m.title or '-') for m in o[:50]) + 'END\n'

    # ---- lobby
    def do_lobbies(self, _):
        o = sorted((l for l in self.s.lobbies.values() if not l.private), key=lambda l: -len(l.members))
        mine, all_ = self.b.links(self.p.pid, 'F'), self.s.players
        return 'LOBBIES\n' + ''.join('R %s|%s|%d|%d|%d|%s|%s|%d|%x\n' % (l.code, l.name, len(l.members), l.size, sum(bool(s.match) for s in l.stations), l.region,
                                                                           all_[l.owner].name if l.owner in all_ else '', len(mine & l.members.keys()), l.rules)
                                     for l in o[:50]) + 'END\n'

    def do_lsee(self, code):
        l = self.s.lobbies.get(code)
        return l.preview() if l and (not l.private or l is self.p.lobby) else 'LSEE\nEND\n'

    def do_train(self, on):
        """Treina enquanto espera: so muda o que os outros leem."""
        l = self.in_lobby()
        l.members[self.p.pid].training, l.dirty = on == '1', True
        return 'OK TRAIN\n'

    def do_lmake(self, rest):
        private, size, name, *rules = rest.split('|')
        rules = regras.read(rules[0]) if rules else 0
        if not TITLE.match(name) or not name.strip():
            return 'NO NAME\n'
        if self.p.occupied() or self.s.control.shut('lobbies') or len(self.s.lobbies) >= self.s.cfg['lobby']['total']:
            return 'NO FULL\n'
        l = Lobby(self.s, name, self.p.pid, private == '1', int(size), self.p.region, rules=rules)
        self.p.knows = self.p.knows or bool(rules)
        log.info('lobby %s (%s) criado por %s', l.code, name, self.p.name)
        l.join(self.p)

    def do_lset(self, rest):
        """O dono muda quem entra e as regras da sala dele."""
        l, (private, rules) = self.in_lobby(), rest.split('|')
        if l.fixed or l.owner != self.p.pid or private not in ('0', '1'):
            raise ValueError
        self.p.knows = True
        l.set(private == '1', regras.read(rules))
        return 'OK LSET\n'

    def do_ljoin(self, code):
        l = self.s.lobbies.get(code)
        no = l.join(self.p) if l else 'GONE'
        return 'NO %s\n' % no if no else ''

    def do_lleave(self, _):
        if self.p.lobby:
            self.p.lobby.leave(self.p)
        return 'LX\n'

    def in_lobby(self):
        if not self.p.lobby:
            raise ValueError
        return self.p.lobby

    def do_box(self, text=''):
        return self.s.mail.box(self.p.pid)

    def do_take(self, text):
        if text.strip() == 'ALL':
            return 'OK TAKE\n' if self.s.mail.claim_all(self.p.pid) else 'NO GONE\n'
        return 'OK TAKE\n' if text.strip().isdigit() and self.s.mail.claim(self.p.pid, int(text)) else 'NO GONE\n'

    def do_chat(self, text):
        c, now = self.s.cfg['lobby'], time.monotonic()
        self.chat = min(c['chat_rajada'], self.chat + (now - self.chat_at) / c['chat_s'])
        self.chat_at = now
        text = text.strip()
        if not text or len(text) > c['chat_letras'] or not text.isprintable() or '|' in text:
            return 'NO BAD\n'
        if self.chat < 1:
            return 'NO SPAM\n'
        self.chat -= 1
        if (to := self.s.mail.wants(text)) is not None:           # (para o dono do servidor: nao aparece no lobby)
            self.in_lobby()
            return self.s.mail.receive(self.p, to)
        if (said := self.s.reports.written(self.p, text)) is not None:
            self.in_lobby()
            return self.s.mail.tell(self.p, said)
        no = 'SILENCED' if self.s.control.muted(self.p.pid) else self.in_lobby().say(self.p, text)
        return 'NO %s\n' % no if no else ''

    def do_sit(self, rest):
        n, mode, private, wins = rest.split(' ')
        if mode not in ('D', 'K'):
            raise ValueError
        no = self.in_lobby().sit(self.p, int(n), mode, private == '1', int(wins))
        return 'NO %s\n' % no if no else 'OK SIT\n'

    def do_stand(self, _):
        self.in_lobby().stand(self.p)
        return 'OK STAND\n'

    def do_chal(self, rest):
        pid, _, private = rest.partition(' ')
        no = self.in_lobby().challenge(self.p, pid, private == '1')
        return 'NO %s\n' % no if no else 'OK CHAL\n'

    def do_acc(self, pid):
        no = self.in_lobby().accept(self.p, pid)
        return 'NO %s\n' % no if no else 'OK ACC\n'

    def do_dec(self, pid):
        l = self.in_lobby()
        if l.challenges.pop((pid, self.p.pid), None) and pid in l.members:
            l.members[pid].p.send('NO DECLINED\n')
        l.dirty = True
        return 'OK DEC\n'

    def do_canc(self, pid):
        l = self.in_lobby()
        l.challenges.pop((self.p.pid, pid), None)
        l.dirty = True
        return 'OK CANC\n'

    # ---- convites: um amigo chama, e o outro tem CALL_S para aceitar ou recusar (quem chamou pode cancelar)
    def do_inv(self, pid):
        l, o, now, calls = self.p.lobby, self.s.players.get(pid), time.monotonic(), self.s.calls
        if not o or o is self.p or not o.session or self.p.pid in o.blocked or pid in self.p.blocked:
            return 'NO GONE\n'
        if o.occupied() or o.lobby and (o.lobby is l or o.lobby.station_of(o)) or not l and self.p.occupied():
            return 'NO BUSY\n'
        if not l and (self.s.control.shut('lobbies') or len(self.s.lobbies) >= self.s.cfg['lobby']['total']):
            return 'NO FULL\n'
        for k in [k for k, c in calls.items() if now - c[0] > CALL_S + 3]:
            del calls[k]
        c = calls.get((self.p.pid, pid))
        if c and now - c[0] < (CALL_S if c[1] else 3):            # (cancelar e chamar de novo sem parar)
            return 'NO SPAM\n'
        calls[self.p.pid, pid] = (now, True)
        r = self.b.one('SELECT rp, placed FROM ranks WHERE season=? AND player=?', self.b.season, self.p.pid)
        rank = self.b.rank(r['rp'])[:2] if r and r['placed'] else (-1, 0)
        o.send('INV %s|%s|%s|%s|%d|%d|%x|%d|%d|%d|%d|%d\n' % (l.code if l else '-', self.p.name, l.name if l else '-', self.p.pid, len(l.members) if l else 1, l.size if l else CALL_SIZE,
                                                          l.rules if l else 0, l.private if l else 1, self.b.face(self.p.pid) if self.b.face(self.p.pid) >= 0 else self.b.last_fighter(self.p.pid), *rank, CALL_S))
        return 'OK INV\n'

    def call(self, a, b):
        """O convite de a para b, que acaba aqui: 1 se ainda valia."""
        c = self.s.calls.get((a, b))
        if not c or not c[1]:
            return False
        self.s.calls[a, b] = (c[0], False)
        return time.monotonic() - c[0] < CALL_S + 2                # (o tempo da linha chegar)

    def do_uninv(self, pid):
        o = self.s.players.get(pid)
        if self.call(self.p.pid, pid) and o:
            o.send('INVOFF %s\n' % self.p.pid)
        return 'OK UNINV\n'

    def do_invno(self, pid):
        o = self.s.players.get(pid)
        if self.call(pid, self.p.pid) and o:
            o.send('INVNO %s|%s\n' % (self.p.pid, self.p.name))
        return ''

    def do_invyes(self, pid):
        """Os dois ficam na mesma sala: a de quem chamou, ou uma nova, privada."""
        o = self.s.players.get(pid)
        if not self.call(pid, self.p.pid) or not o or not o.session or self.p.occupied() or not o.lobby and o.occupied():
            return 'INVOFF %s\n' % pid
        l = o.lobby
        if not l:
            if self.s.control.shut('lobbies') or len(self.s.lobbies) >= self.s.cfg['lobby']['total']:
                return 'INVOFF %s\n' % pid
            name = ''.join(x for x in 'SALA ' + o.name.upper() if TITLE.match(x))[:15].strip()
            l = Lobby(self.s, name, o.pid, True, CALL_SIZE, o.region)
            l.join(o)
            log.info('lobby %s (%s) criado por um convite de %s', l.code, name, o.name)
        no = l.join(self.p)
        if no:
            return 'INVOFF %s\n' % pid
        o.send('INVGO %s|%s\n' % (self.p.pid, self.p.name))
        return 'INVGO %s|%s\n' % (o.pid, o.name)

    def do_thrones(self, n):
        """Quem dominou uma estacao."""
        l = self.in_lobby()
        rows = self.b.all('SELECT t.*, p.name FROM thrones t JOIN players p ON p.id=t.player WHERE lobby=? AND station=? ORDER BY points DESC LIMIT 5', l.name, int(n))
        return 'THRONES %d\n' % int(n) + ''.join('R %s|%d|%d|%d\n' % (r['name'], r['wins'], r['best'], r['points']) for r in rows) + 'END\n'

    def owned(self, pid):
        l = self.in_lobby()
        if l.owner != self.p.pid or pid == self.p.pid:
            raise ValueError
        return l, l.members[pid]

    def do_silence(self, pid):
        l, m = self.owned(pid)
        m.silenced, l.dirty = not m.silenced, True
        return 'OK SILENCE\n'

    def do_kick(self, pid):
        l, m = self.owned(pid)
        l.kicked.add(pid)
        l.leave(m.p)
        m.p.send('LX KICKED\n')
        return 'OK KICK\n'
