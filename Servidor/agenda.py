"""O que o painel faz sozinho: carta e recado com hora marcada, modelos de carta, presente do dia, missoes, torneio,
o grafico de jogadores e o aviso de quem espera adversario. Junta-se ao Panel (painel.py); o relogio do servidor chama tick()."""
import json
import logging
import secrets
import time

DAY = 86400
WAIT_S = 30                 # (quanto alguem espera sozinho ate o dono ser avisado)
WAIT_AGAIN = 1800           # (e de novo, pela mesma pessoa)
PAIR_MANY = 8               # (lutas da mesma dupla em um dia que chamam a atencao)
MONTH = 30 * DAY
SAY_KEEP = 6 * 3600         # (um recado marcado espera ate alguem estar num lobby)
SCHEMA = '''
CREATE TABLE IF NOT EXISTS panel_sched(id INTEGER PRIMARY KEY AUTOINCREMENT, at INT NOT NULL, kind TEXT NOT NULL, data TEXT NOT NULL, done INT NOT NULL DEFAULT 0);
CREATE TABLE IF NOT EXISTS panel_models(id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL, text TEXT NOT NULL, gifts TEXT NOT NULL);
CREATE TABLE IF NOT EXISTS panel_visit(player TEXT PRIMARY KEY, day INT NOT NULL, streak INT NOT NULL);
CREATE TABLE IF NOT EXISTS panel_votes(poll TEXT NOT NULL, player TEXT NOT NULL, choice INT NOT NULL, PRIMARY KEY(poll, player));
CREATE TABLE IF NOT EXISTS panel_got(what TEXT NOT NULL, player TEXT NOT NULL, at INT NOT NULL, PRIMARY KEY(what, player));
'''
BACK_DAYS = 7               # (sumido ha tantos dias ganha o presente de volta)
SUMMARY_H = 21              # (a hora do resumo do dia)
REPLIES = ('OBRIGADO PELA MENSAGEM!', 'JÁ VOU RESOLVER.', 'RESOLVIDO! PODE TESTAR.', 'ME CONTE MAIS, POR FAVOR.')
log = logging.getLogger('salas')


def jobs(panel_no, spoken, text, number):
    """As funcoes de painel.py que este arquivo usa (sem importar de volta)."""

    class Jobs:
        waited = {}

        def letter(self, q):
            """Uma carta mandada pelo proprio servidor: os mesmos presentes e as mesmas regras da carta do app."""
            self.who = 'automático'
            try:
                return self.q_letter(q)
            except panel_no as e:
                log.info('painel (automático): carta não foi: %s', e)
                return {'people': 0}

        def checked(self, q):
            """O texto e os presentes de algo que vai ser mandado depois -> conferidos agora."""
            gifts = q.get('gifts') or []
            self.gifts({'gifts': gifts})
            written = q.get('text') or ''
            t = spoken(written) if not isinstance(written, str) or written.strip() or not gifts else ''
            return t, gifts

        # ---- hora marcada
        def q_schedule(self, q):
            kind, at, now = q['kind'], number(q['at'], 0, 1 << 40), self.b.now()
            if kind not in ('say', 'letter') or not now - 60 <= at <= now + 90 * DAY:
                raise panel_no('Escolha uma hora nos próximos 90 dias.')
            if self.b.one('SELECT COUNT(*) FROM panel_sched WHERE done=0')[0] >= 50:
                raise panel_no('São até 50 marcados.')
            if kind == 'say':
                data = {'text': spoken(q['text'])}
            else:
                t, gifts = self.checked(q)
                if q.get('id'):
                    data = {'id': self.person(q)['id'], 'text': t, 'gifts': gifts}
                elif q.get('who') in ('all', 'week', 'online'):
                    data = {'who': q['who'], 'text': t, 'gifts': gifts}
                else:
                    raise panel_no('Pedido inválido.')
            self.b.run('INSERT INTO panel_sched(at,kind,data) VALUES(?,?,?)', at, kind, json.dumps(data))
            self.note('marcou %s' % ('um recado' if kind == 'say' else 'uma carta'))

        def q_scheduled(self, q):
            return [{'id': r['id'], 'at': r['at'], 'kind': r['kind'], **json.loads(r['data'])}
                    for r in self.b.all('SELECT * FROM panel_sched WHERE done=0 ORDER BY at, id')]

        def q_unschedule(self, q):
            if not self.b.run('DELETE FROM panel_sched WHERE id=? AND done=0', number(q['id'], 1, 1 << 62)).rowcount:
                raise panel_no('Esse já foi mandado.')
            self.note('desmarcou um envio')

        def run_due(self, now):
            for r in self.b.all('SELECT * FROM panel_sched WHERE done=0 AND at<=? ORDER BY at, id LIMIT 5', now):
                d = json.loads(r['data'])
                if r['kind'] == 'say':
                    if not self.s.control.shout(d['text']) and now - r['at'] < SAY_KEEP:
                        continue
                else:
                    self.letter({'ref': 'marcado-%d' % r['id'], **d})
                self.b.run('UPDATE panel_sched SET done=? WHERE id=?', now, r['id'])

        # ---- modelos de carta
        def q_models(self, q):
            return [{'id': r['id'], 'name': r['name'], 'text': r['text'], 'gifts': json.loads(r['gifts'])}
                    for r in self.b.all('SELECT * FROM panel_models ORDER BY name, id')]

        def q_savemodel(self, q):
            name = text(q['name'], 30)
            t, gifts = self.checked(q)
            if not name:
                raise panel_no('Dê um nome ao modelo.')
            self.b.run('DELETE FROM panel_models WHERE name=?', name)
            if self.b.one('SELECT COUNT(*) FROM panel_models')[0] >= 30:
                raise panel_no('São até 30 modelos.')
            self.b.run('INSERT INTO panel_models(name,text,gifts) VALUES(?,?,?)', name, t, json.dumps(gifts))
            self.note('guardou o modelo ' + name)

        def q_dropmodel(self, q):
            self.b.run('DELETE FROM panel_models WHERE id=?', number(q['id'], 1, 1 << 62))

        # ---- presente do dia: quem entra ganha, uma vez por dia
        def q_daily(self, q):
            return self.s.control.get('daily') or {}

        def q_setdaily(self, q):
            if not q.get('on'):
                self.s.control.put('daily', None)
                return self.note('desligou o presente do dia')
            t, gifts = self.checked(q)
            if not gifts:
                raise panel_no('Escolha o presente.')
            self.s.control.put('daily', {'text': t or 'PRESENTE DO DIA! VOLTE AMANHÃ.', 'gifts': gifts})
            self.note('ligou o presente do dia')

        def give_daily(self, now):
            d = self.s.control.get('daily')
            if not d:
                return
            what = 'dia:%d' % self.b.shop.today()
            for pid in list(self.s.players):
                if self.b.run('INSERT OR IGNORE INTO panel_got VALUES(?,?,?)', what, pid, now).rowcount:
                    self.letter({'id': pid, 'ref': '%s:%s' % (what, pid), **d})

        # ---- missoes: vença N lutas e ganhe
        def wins(self, pid, since, until):
            """Vitorias em lutas de 30 s ou mais; contra a mesma pessoa contam ate 3 (lutar combinado nao enche a missao)."""
            rows = self.b.all('SELECT p1 o FROM matches WHERE p0=? AND winner=0 AND at>=? AND at<? AND secs>=30 UNION ALL '
                              'SELECT p0 FROM matches WHERE p1=? AND winner=1 AND at>=? AND at<? AND secs>=30', pid, since, until, pid, since, until)
            seen = {}
            for r in rows:
                seen[r['o']] = seen.get(r['o'], 0) + 1
            return sum(min(n, 3) for n in seen.values())

        def q_missions(self, q):
            return [{**m, 'got': self.b.one('SELECT COUNT(*) FROM panel_got WHERE what=?', 'missao:' + m['id'])[0]}
                    for m in self.s.control.get('missions', []) if m['until'] > self.b.now()]

        def q_addmission(self, q):
            now = self.b.now()
            wins, days = number(q['wins'], 1, 100), number(q['days'], 1, 30)
            name = spoken(q['name'], 40)
            _, gifts = self.checked({'gifts': q.get('gifts'), 'text': ''}) if q.get('gifts') else ('', [])
            if not gifts:
                raise panel_no('Escolha o prêmio.')
            live = [m for m in self.s.control.get('missions', []) if m['until'] > now]
            if len(live) >= 5:
                raise panel_no('São até 5 missões ao mesmo tempo.')
            m = {'id': secrets.token_hex(4), 'name': name, 'wins': wins, 'since': now, 'until': now + days * DAY, 'gifts': gifts}
            self.s.control.put('missions', live + [m])
            if q.get('tell'):
                self.letter({'who': 'all', 'ref': 'nova-' + m['id'], 'gifts': [],
                             'text': ('MISSÃO: %s. VENÇA %d LUTA%s EM %d DIA%s E GANHE UM PRÊMIO!' % (name, wins, '' if wins == 1 else 'S', days, '' if days == 1 else 'S'))[:250]})
            self.announce('Missão nova', '%s: vença %d em %d dia(s).' % (name, wins, days))
            self.note('criou a missão ' + name)

        def q_dropmission(self, q):
            self.s.control.put('missions', [m for m in self.s.control.get('missions', []) if m['id'] != q['id']] or None)
            self.note('tirou uma missão')

        def check_missions(self, now):
            for m in self.s.control.get('missions', []):
                if m['until'] <= now:
                    continue
                what = 'missao:' + m['id']
                for pid in list(self.s.players):
                    if not self.b.one('SELECT 1 FROM panel_got WHERE what=? AND player=?', what, pid) and self.wins(pid, m['since'], m['until']) >= m['wins']:
                        self.b.run('INSERT INTO panel_got VALUES(?,?,?)', what, pid, now)
                        self.letter({'id': pid, 'ref': '%s:%s' % (what, pid), 'gifts': m['gifts'], 'text': ('MISSÃO CUMPRIDA: %s!' % m['name'])[:250]})

        # ---- torneio de mata-mata
        def pname(self, pid):
            p = self.b.player(pid) if pid else None
            return p['name'] if p else ''

        def q_tourney(self, q):
            t = self.s.control.get('tourney')
            if not t:
                return {}
            return {**t, 'names': {pid: self.pname(pid) for pid in t['people']}}

        def q_newtourney(self, q):
            people = q['people']
            if not isinstance(people, list) or len(set(map(str, people))) != len(people) or not 2 <= len(people) <= 32:
                raise panel_no('Escolha de 2 a 32 jogadores.')
            people = [self.person({'id': p})['id'] for p in people]
            name = spoken(q['name'], 40)
            gifts = q.get('gifts') or []
            self.gifts({'gifts': gifts})
            order = secrets.SystemRandom().sample(people, len(people))
            size = 2
            while size < len(order):
                size *= 2
            byes = size - len(order)      # (quem sobra na chave passa direto na primeira rodada)
            first = [[p, '', p] for p in order[:byes]] + [[order[i], order[i + 1], ''] for i in range(byes, len(order), 2)]
            t = {'id': secrets.token_hex(6), 'name': name, 'people': people, 'gifts': gifts, 'rounds': [first], 'since': self.b.now(), 'champion': ''}
            self.s.control.put('tourney', t)
            self.call_round(t)
            self.announce('Torneio aberto', '%s, com %d jogadores.' % (name, len(people)))
            self.note('abriu o torneio ' + name)

        def q_winner(self, q):
            """O dono decide uma luta (quem nao apareceu, por exemplo)."""
            t = self.s.control.get('tourney')
            if not t or t['champion']:
                raise panel_no('Não há torneio em andamento.')
            i = number(q['fight'], 0, 31)
            f = t['rounds'][-1][i] if i < len(t['rounds'][-1]) else None
            if not f or f[2] or q['id'] not in f[:2]:
                raise panel_no('Essa luta já foi decidida.')
            f[2] = q['id']
            self.advance(t)
            self.note('torneio: %s passou' % self.pname(q['id']))

        def q_endtourney(self, q):
            self.s.control.put('tourney', None)
            self.note('encerrou o torneio')

        def call_round(self, t):
            r = len(t['rounds'])
            for i, (a, b, won) in enumerate(t['rounds'][-1]):
                if won:
                    continue
                for me, other in ((a, b), (b, a)):
                    self.letter({'id': me, 'ref': 't%s:%d:%d:%s' % (t['id'][:6], r, i, me), 'gifts': [],
                                 'text': ('%s: SUA LUTA É CONTRA %s. CHAME A PESSOA PARA UMA SALA!' % (t['name'], self.pname(other)))[:250]})

        def advance(self, t):
            """Guarda o torneio; rodada completa: a proxima, ou o campeao."""
            last = t['rounds'][-1]
            if all(f[2] for f in last):
                if len(last) == 1:
                    t['champion'], t['since'] = last[0][2], self.b.now()
                    self.letter({'id': t['champion'], 'ref': 't%s:campeao' % t['id'], 'gifts': t['gifts'], 'text': ('CAMPEÃO DO %s! PARABÉNS!' % t['name'])[:250]})
                else:
                    won = [f[2] for f in last]
                    t['rounds'].append([[won[i], won[i + 1], ''] for i in range(0, len(won), 2)])
                    t['since'] = self.b.now()
                    self.s.control.put('tourney', t)
                    return self.call_round(t)
            self.s.control.put('tourney', t)

        def check_tourney(self, now):
            t = self.s.control.get('tourney')
            if not t or t['champion']:
                return
            changed = False
            for f in t['rounds'][-1]:
                a, b, won = f
                if won:
                    continue
                m = self.b.one('SELECT p0, p1, winner FROM matches WHERE ((p0=? AND p1=?) OR (p0=? AND p1=?)) AND winner IN (0,1) AND at>=? ORDER BY at, rowid LIMIT 1',
                               a, b, b, a, t['since'])
                if m:
                    f[2], changed = m['p0'] if m['winner'] == 0 else m['p1'], True
            if changed:
                self.advance(t)

        # ---- o grafico
        def q_chart(self, q):
            """O maximo de gente por dia, e a media do maximo em cada hora do dia, nos ultimos dias pedidos."""
            days, off = number(q.get('days', 14), 1, 90), self.b.shop.day_start(0)
            since = self.b.shop.day_start(self.b.shop.today() - days + 1)
            peak = dict(tuple(r) for r in self.b.all('SELECT (at-?)/86400, MAX(people) FROM panel_online WHERE at>=? GROUP BY 1', off, since))
            hours = dict(tuple(r) for r in self.b.all('SELECT h, AVG(m) FROM (SELECT at/3600 k, at/3600%24 h, MAX(people) m FROM panel_online WHERE at>=? GROUP BY 1) GROUP BY h', since))
            today = self.b.shop.today()
            return {'days': [[self.b.shop.day_start(d) + DAY // 2, peak.get(d, 0)] for d in range(today - days + 1, today + 1)],
                    'hours': [round(hours.get(h, 0), 2) for h in range(24)]}       # (hora UTC: o app mostra na hora do celular)

        # ---- alguem esperando adversario
        def q_waitalert(self, q):
            return {'on': not self.s.control.get('wait_off')}

        def q_setwaitalert(self, q):
            self.s.control.put('wait_off', not q['on'])
            self.note('%s o aviso de quem espera adversário' % ('ligou' if q['on'] else 'desligou'))

        def check_waiting(self, now):
            if self.s.control.get('wait_off'):
                return
            clock = time.monotonic()
            seats = [(s, 'na fila ' + {'R': 'ranqueada', 'C': 'casual'}.get(s.kind, 'da Caça às Esferas')) for s in self.s.queue]
            seats += [(r.seat, 'numa sala aberta') for r in self.s.rooms.values() if r.public and not r.password and r.open()]
            for seat, where in seats:
                pid = seat.p.pid
                if clock - seat.since >= WAIT_S and clock - self.waited.get(pid, -WAIT_AGAIN) >= WAIT_AGAIN:
                    self.waited[pid] = clock
                    self.s.alerts.add('wait', '%s está esperando adversário' % seat.p.name, 'Está %s. Entre no jogo para lutar.' % where, 'live')

        # ---- a mesma dupla lutando vezes demais (vitoria combinada)
        def check_pairs(self, now):
            for r in self.b.all('SELECT MIN(p0,p1) a, MAX(p0,p1) b, COUNT(*) n FROM matches WHERE at>=? AND winner IN (0,1) GROUP BY 1, 2 HAVING n>=?', now - DAY, PAIR_MANY):
                if self.b.run('INSERT OR IGNORE INTO panel_got VALUES(?,?,?)', 'dupla:%d' % self.b.shop.today(), '%s %s' % (r['a'], r['b']), now).rowcount:
                    self.s.alerts.add('cheat', '%s e %s: %d lutas em um dia' % (self.pname(r['a']), self.pname(r['b']), r['n']), 'Pode ser vitória combinada. Veja o histórico das lutas.', 'live')

        # ---- um mes de conta
        def q_month(self, q):
            return self.s.control.get('month') or {}

        def q_setmonth(self, q):
            if not q.get('on'):
                self.s.control.put('month', None)
                return self.note('desligou o presente de 1 mês de conta')
            t, gifts = self.checked(q)
            if not gifts:
                raise panel_no('Escolha o presente.')
            old = self.s.control.get('month') or {}
            self.s.control.put('month', {'text': t or 'UM MÊS DE CONTA! OBRIGADO POR JOGAR.', 'gifts': gifts, 'since': old.get('since', self.b.now())})
            self.note('ligou o presente de 1 mês de conta')

        def give_month(self, now):
            d = self.s.control.get('month')
            if not d:
                return
            for pid in list(self.s.players):
                p = self.b.player(pid)
                # (so quem completa o mes com o presente ligado: ligar hoje nao paga as contas antigas)
                if p and d['since'] <= p['created'] + MONTH <= now and self.b.run('INSERT OR IGNORE INTO panel_got VALUES(?,?,?)', 'mes', pid, now).rowcount:
                    self.letter({'id': pid, 'ref': 'mes:' + pid, 'text': d['text'], 'gifts': d['gifts']})

        # ---- os presentes de um toque: presente de volta, de conta nova e de dias seguidos
        def gift_setting(self, key, q, name, default):
            if not q.get('on'):
                self.s.control.put(key, None)
                return self.note('desligou ' + name)
            t, gifts = self.checked(q)
            if not gifts:
                raise panel_no('Escolha o presente.')
            old = self.s.control.get(key) or {}
            self.s.control.put(key, {'text': t or default, 'gifts': gifts, 'since': old.get('since', self.b.now())})
            self.note('ligou ' + name)

        def q_back(self, q):
            return self.s.control.get('back') or {}

        def q_setback(self, q):
            self.gift_setting('back', q, 'o presente de volta', 'QUE BOM TE VER DE NOVO!')

        def q_newgift(self, q):
            return self.s.control.get('newgift') or {}

        def q_setnewgift(self, q):
            self.gift_setting('newgift', q, 'o presente de conta nova', 'BEM-VINDO! UM PRESENTE PARA COMEÇAR.')

        def q_streak(self, q):
            return self.s.control.get('streak') or {}

        def q_setstreak(self, q):
            zeni = number(q.get('zeni', 0), 0, 10000)
            self.s.control.put('streak', {'zeni': zeni} if zeni else None)
            self.note('%s a sequência de dias' % ('ligou' if zeni else 'desligou'))

        def seed_visits(self):
            """Quem ja tinha conta: o ultimo dia em que entrou, para o presente de volta valer desde ja."""
            self.b.run('INSERT OR IGNORE INTO panel_visit SELECT id, (seen-?)/86400, 1 FROM players WHERE seen IS NOT NULL', self.b.shop.day_start(0))

        def check_visits(self, now):
            today = self.b.shop.today()
            for pid in list(self.s.players):
                v = self.b.one('SELECT day, streak FROM panel_visit WHERE player=?', pid)
                if v and v['day'] == today:
                    continue
                gap = today - v['day'] if v else 0
                streak = v['streak'] + 1 if gap == 1 else 1
                self.b.run('INSERT OR REPLACE INTO panel_visit VALUES(?,?,?)', pid, today, streak)
                if gap >= BACK_DAYS and (d := self.s.control.get('back')):
                    self.letter({'id': pid, 'ref': 'volta%d:%s' % (today, pid), 'text': d['text'], 'gifts': d['gifts']})
                if d := self.s.control.get('streak'):
                    self.letter({'id': pid, 'ref': 'seq%d:%s' % (today, pid), 'gifts': [{'coins': d['zeni'] * min(streak, 7)}],
                                 'text': '%d DIA%s SEGUIDO%s! VOLTE AMANHÃ PARA GANHAR MAIS.' % (streak, '' if streak == 1 else 'S', '' if streak == 1 else 'S')})

        def check_new(self, now):
            d = self.s.control.get('newgift')
            if not d:
                return
            for pid in list(self.s.players):
                p = self.b.player(pid)
                if p and p['created'] >= d['since'] and self.b.run('INSERT OR IGNORE INTO panel_got VALUES(?,?,?)', 'novo', pid, now).rowcount:
                    self.letter({'id': pid, 'ref': 'novo:' + pid, 'text': d['text'], 'gifts': d['gifts']})

        # ---- o podio da semana
        def q_podium(self, q):
            return self.s.control.get('podium') or {}

        def q_setpodium(self, q):
            if not q.get('on'):
                self.s.control.put('podium', None)
                return self.note('desligou o pódio da semana')
            prizes = q['prizes']
            if not isinstance(prizes, list) or len(prizes) != 3:
                raise panel_no('São três prêmios.')
            self.s.control.put('podium', {'prizes': [number(v, 1, 100000) for v in prizes], 'week': self.b.shop.week()})
            self.note('ligou o pódio da semana')

        def check_podium(self, now):
            d, week = self.s.control.get('podium'), self.b.shop.week()
            if not d or d['week'] >= week:
                return
            since = self.b.shop.day_start(d['week'] * 7 - 3)
            until = since + 7 * DAY
            self.s.control.put('podium', {**d, 'week': week})
            who = self.b.all('SELECT p0 p FROM matches WHERE at>=? AND at<? UNION SELECT p1 FROM matches WHERE at>=? AND at<?', since, until, since, until)
            top = sorted(((self.wins(r['p'], since, until), r['p']) for r in who), reverse=True)
            for pos, ((wins, pid), zeni) in enumerate(zip([t for t in top if t[0]], d['prizes']), 1):
                self.letter({'id': pid, 'ref': 'podio%d:%s' % (d['week'], pid), 'gifts': [{'coins': zeni}],
                             'text': 'VOCÊ FICOU EM %dº NA SEMANA COM %d VITÓRIA%s!' % (pos, wins, '' if wins == 1 else 'S')})

        # ---- aviso no Discord
        def q_announce(self, q):
            return {'channel': self.s.control.get('announce', ''), 'channels': self.s.robot.state()[0].get('canais', [])}

        def q_setannounce(self, q):
            if q.get('channel'):
                self.channel(q)
            self.s.control.put('announce', q.get('channel') or None)
            self.note('%s os anúncios no Discord' % ('ligou' if q.get('channel') else 'desligou'))

        def announce(self, title, body):
            c = self.s.control.get('announce')
            if c and self.s.robot.alive():
                self.s.robot.order('fala', canal=c, titulo=title[:200], texto=body[:1800], cor=0xFF8A1E, chama=False)

        # ---- a meta de todos
        def done_fights(self, since, until):
            return self.b.one('SELECT COUNT(*) FROM matches WHERE winner IN (0,1) AND secs>=30 AND at>=? AND at<?', since, until)[0]

        def q_goal(self, q):
            g = self.s.control.get('goal')
            return {**g, 'done': self.done_fights(g['since'], g['until'])} if g and g['until'] > self.b.now() else {}

        def q_newgoal(self, q):
            now, fights, days = self.b.now(), number(q['fights'], 1, 100000), number(q['days'], 1, 30)
            _, gifts = self.checked({'gifts': q.get('gifts')})
            if not gifts:
                raise panel_no('Escolha o prêmio.')
            self.s.control.put('goal', {'id': secrets.token_hex(4), 'fights': fights, 'since': now, 'until': now + days * DAY, 'gifts': gifts})
            said = 'META DE TODOS: %d LUTAS EM %d DIA%s. QUEM LUTAR GANHA UM PRÊMIO!' % (fights, days, '' if days == 1 else 'S')
            self.letter({'who': 'all', 'ref': 'meta%d' % now, 'gifts': [], 'text': said})
            self.announce('Meta de todos', said)
            self.note('abriu uma meta de %d lutas' % fights)

        def q_dropgoal(self, q):
            self.s.control.put('goal', None)
            self.note('tirou a meta de todos')

        def check_goal(self, now):
            g = self.s.control.get('goal')
            if not g or g['until'] <= now or self.done_fights(g['since'], g['until']) < g['fights']:
                return
            self.s.control.put('goal', None)
            args = (g['since'], g['until'])
            for r in self.b.all('SELECT p0 p FROM matches WHERE winner IN (0,1) AND secs>=30 AND at>=? AND at<? UNION SELECT p1 FROM matches WHERE winner IN (0,1) AND secs>=30 AND at>=? AND at<?', *args, *args):
                if self.b.player(r['p']):
                    self.letter({'id': r['p'], 'ref': 'meta%s:%s' % (g['id'], r['p']), 'gifts': g['gifts'], 'text': 'A META DE TODOS FOI BATIDA! AQUI ESTÁ O SEU PRÊMIO.'})

        # ---- recompensa por vencer alguem
        def q_bounty(self, q):
            x = self.s.control.get('bounty')
            return {**x, 'name': self.pname(x['player'])} if x and x['until'] > self.b.now() else {}

        def q_newbounty(self, q):
            now, days = self.b.now(), number(q['days'], 1, 30)
            p = self.person(q)
            _, gifts = self.checked({'gifts': q.get('gifts')})
            if not gifts:
                raise panel_no('Escolha o prêmio.')
            self.s.control.put('bounty', {'player': p['id'], 'gifts': gifts, 'since': now, 'until': now + days * DAY})
            said = 'RECOMPENSA: QUEM VENCER %s GANHA UM PRÊMIO!' % p['name']
            self.letter({'who': 'all', 'ref': 'caca%d' % now, 'gifts': [], 'text': said})
            self.announce('Recompensa', said)
            self.note('pôs recompensa em ' + p['name'])

        def q_dropbounty(self, q):
            self.s.control.put('bounty', None)
            self.note('tirou a recompensa')

        def check_bounty(self, now):
            x = self.s.control.get('bounty')
            if not x or x['until'] <= now:
                return
            pid = x['player']
            m = self.b.one('SELECT p0, p1, winner FROM matches WHERE ((p0=? AND winner=1) OR (p1=? AND winner=0)) AND secs>=30 AND at>=? ORDER BY at, rowid LIMIT 1', pid, pid, x['since'])
            if m:
                self.s.control.put('bounty', None)
                won = m['p0'] if m['winner'] == 0 else m['p1']
                self.letter({'id': won, 'ref': 'caca%d:%s' % (x['since'], won), 'gifts': x['gifts'], 'text': 'VOCÊ VENCEU %s E LEVOU A RECOMPENSA!' % self.pname(pid)})

        # ---- enquete no jogo: a resposta chega como "ADM 2"
        def q_poll(self, q):
            x = self.s.control.get('poll')
            if not x:
                return {}
            n = dict(tuple(r) for r in self.b.all('SELECT choice, COUNT(*) FROM panel_votes WHERE poll=? GROUP BY choice', x['id']))
            return {**x, 'votes': [n.get(i, 0) for i in range(len(x['options']))]}

        def q_newpoll(self, q):
            question, options, days = spoken(q['question'], 120), q['options'], number(q['days'], 1, 30)
            if not isinstance(options, list) or not 2 <= len(options) <= 5:
                raise panel_no('De 2 a 5 respostas.')
            options = [spoken(o, 30) for o in options]
            said = 'ENQUETE: %s %s. RESPONDA NO CHAT: ADM E O NÚMERO.' % (question, ' '.join('%d) %s' % (i, o) for i, o in enumerate(options, 1)))
            if len(said) > 250:
                raise panel_no('A pergunta com as respostas ficou grande demais: encurte.')
            if not self.s.mail.open():
                raise panel_no('As mensagens dos jogadores estão fechadas: ninguém conseguiria responder.')
            now = self.b.now()
            self.s.control.put('poll', {'id': secrets.token_hex(4), 'question': question, 'options': options, 'until': now + days * DAY})
            self.letter({'who': 'all', 'ref': 'enq%d' % now, 'gifts': [], 'text': said})
            self.note('abriu uma enquete no jogo: ' + question)

        def q_droppoll(self, q):
            self.s.control.put('poll', None)
            self.note('encerrou a enquete do jogo')

        def vote(self, p, said):
            """Uma mensagem ao dono que e so o numero de uma resposta -> conta o voto."""
            x = self.s.control.get('poll')
            if not x or x['until'] <= self.b.now() or said not in [str(i) for i in range(1, len(x['options']) + 1)]:
                return False
            self.b.run('INSERT OR REPLACE INTO panel_votes VALUES(?,?,?)', x['id'], p.pid, int(said) - 1)
            self.s.mail.tell(p, 'SEU VOTO FOI CONTADO: ' + x['options'][int(said) - 1])
            return True

        # ---- o que liga e desliga sozinho: loja do dia, fim de semana, resumo
        def q_switches(self, q):
            c = self.s.control
            x = c.get('dayitem') or {}
            item = next((i['nome'] for i in self.b.shop.items() if i['id'] == x.get('item')), '')
            return {'dayshop': c.get('dayshop', 0), 'today': item, 'weekend': bool(c.get('weekend')), 'summary': not c.get('summary_off')}

        def q_setswitch(self, q):
            c, name = self.s.control, q['name']
            if name == 'dayshop':
                off = number(q['value'], 0, 90)
                c.put('dayshop', off or None)
                c.put('dayitem', None)
            elif name == 'weekend':
                c.put('weekend', bool(q['value']))
            elif name == 'summary':
                c.put('summary_off', not q['value'])
            else:
                raise panel_no('Pedido inválido.')
            self.note('mudou o automático: ' + {'dayshop': 'loja do dia', 'weekend': 'fim de semana', 'summary': 'resumo do dia'}[name])

        def check_dayshop(self, now):
            off, today = self.s.control.get('dayshop'), self.b.shop.today()
            if not off or (self.s.control.get('dayitem') or {}).get('day') == today:
                return
            pool = [i for i in self.b.shop.items() if i['preco'] >= 100 and not self.s.control.hidden(i) and not self.b.shop.key(i['id'])]
            if pool:
                i = secrets.choice(pool)
                self.s.control.put('dayitem', {'item': i['id'], 'day': today, 'off': off})
                self.s.control.shout('OFERTA DO DIA: %s COM %d%% DE DESCONTO!' % (i['nome'].upper(), off))

        def check_weekend(self, now):
            today = self.b.shop.today()
            if not self.s.control.get('weekend') or (today + 3) % 7 < 5 or self.s.control.event():
                return
            # (um evento por dia: encerrado pelo dono, nao volta sozinho no mesmo dia)
            if self.b.run('INSERT OR IGNORE INTO panel_got VALUES(?,?,?)', 'fds:%d' % today, '-', now).rowcount:
                self.s.control.put('event', {'times': 2, 'until': self.b.shop.day_start(today + 1)})
                self.s.control.shout('FIM DE SEMANA: ZENI EM DOBRO NAS LUTAS!')

        def check_summary(self, now):
            today = self.b.shop.today()
            start = self.b.shop.day_start(today)
            if self.s.control.get('summary_off') or now < start + SUMMARY_H * 3600:
                return
            people = self.b.one('SELECT COUNT(*) FROM players WHERE seen>=?', start)[0]
            if people and self.b.run('INSERT OR IGNORE INTO panel_got VALUES(?,?,?)', 'resumo:%d' % today, '-', now).rowcount:
                fights = self.b.one('SELECT COUNT(*) FROM matches WHERE at>=? AND winner>-2', start)[0]
                new = self.b.one('SELECT COUNT(*) FROM players WHERE created>=?', start)[0]
                self.s.alerts.add('server', 'Resumo de hoje', 'Entraram %d, lutas: %d, contas novas: %d.' % (people, fights, new), 'home')

        # ---- respostas prontas para as mensagens
        def q_replies(self, q):
            return self.s.control.get('replies', list(REPLIES))

        def q_setreplies(self, q):
            if not isinstance(q['texts'], list) or len(q['texts']) > 10:
                raise panel_no('São até 10 respostas.')
            self.s.control.put('replies', [spoken(t) for t in q['texts']])
            self.note('mudou as respostas prontas')

        def tick(self):
            """(a cada 10 segundos) Um defeito em um nao para os outros."""
            now = self.b.now()
            for job in (self.run_due, self.give_daily, self.check_missions, self.check_tourney, self.check_waiting, self.check_pairs, self.give_month, self.check_visits,
                        self.check_new, self.check_podium, self.check_goal, self.check_bounty, self.check_dayshop, self.check_weekend, self.check_summary):
                try:
                    job(now)
                except Exception:
                    log.exception('painel: erro no automático')

    return Jobs
