"""O que o dono muda com o servidor ligado, pelo app (painel.py): valores do jogo, portas fechadas, manutencao, evento de moedas,
precos e promocao da loja, recados automaticos, silencio e banimento com prazo. Tudo fica no banco e volta quando o servidor liga.
As outras partes so perguntam (shut, muted, bonus, price...); com o banco vazio, tudo vale como no config.json."""
import asyncio
import collections
import copy
import json
import logging
import time
from correio import chat_lines

DAY = 86400
SCHEMA = """
CREATE TABLE IF NOT EXISTS panel_set(key TEXT PRIMARY KEY, value TEXT NOT NULL);
CREATE TABLE IF NOT EXISTS panel_marks(player TEXT PRIMARY KEY, ban_until INT NOT NULL DEFAULT 0, mute_until INT NOT NULL DEFAULT 0,
  vip INT NOT NULL DEFAULT 0, note TEXT NOT NULL DEFAULT '', clean INT NOT NULL DEFAULT 0);
"""
DOORS = ('register', 'ranked', 'casual', 'rooms', 'lobbies', 'chat', 'shop')
WARN = (30, 15, 10, 5, 3, 1)                                      # (minutos antes da manutencao em que o recado sai)
# (onde fica no config.json, nome, menor, maior, unidade, o que muda). Menor e maior inteiros: so aceita inteiros; True/False: chave
KNOBS = [
    ('Moedas por luta', [
        ('moedas.vitoria', 'Vencer', 0, 5000, 'moedas', ''),
        ('moedas.derrota', 'Perder', 0, 5000, 'moedas', ''),
        ('moedas.empate', 'Empatar', 0, 5000, 'moedas', ''),
        ('moedas.primeira_vitoria', 'Primeira vitória do dia', 0, 20000, 'moedas', ''),
        ('moedas.ranqueada', 'Ranqueada paga', 1.0, 5.0, 'vezes', 'Quanto a ranqueada multiplica o prêmio da luta.'),
        ('moedas.dia_max', 'Máximo por dia', 0, 100000, 'moedas', 'O que uma conta pode ganhar lutando em um dia.'),
        ('moedas.par_cheio', 'Lutas com o mesmo rival', 1, 100, 'por dia', 'Até aqui pagam inteiro. Depois pagam metade.'),
        ('moedas.par_max', 'Limite com o mesmo rival', 1, 200, 'por dia', 'Depois daqui não pagam mais nada.')]),
    ('Presente do dia', [('moedas.diario.%d' % i, '%dº dia seguido' % (i + 1), 1, 20000, 'moedas', '') for i in range(7)]),
    ('Prêmio dos objetivos', [
        ('moedas.diarios.0.3', 'Do dia: lutar', 1, 20000, 'moedas', ''), ('moedas.diarios.1.3', 'Do dia: vencer', 1, 20000, 'moedas', ''),
        ('moedas.diarios.2.3', 'Do dia: jogar ranqueada', 1, 20000, 'moedas', ''), ('moedas.semanais.0.3', 'Da semana: lutar', 1, 50000, 'moedas', ''),
        ('moedas.semanais.1.3', 'Da semana: vencer', 1, 50000, 'moedas', ''), ('moedas.semanais.2.3', 'Da semana: variar lutadores', 1, 50000, 'moedas', '')]),
    ('Busca de rivais', [
        ('busca.ping_max', 'Ping máximo da dupla', 60, 1000, 'ms', 'Soma do ping dos dois. Menor: lutas mais lisas e espera maior.'),
        ('busca.ping_livre_s', 'Aceitar ping alto depois de', 0, 600, 'segundos', ''),
        ('busca.outra_regiao_s', 'Aceitar outra região depois de', 0, 600, 'segundos', ''),
        ('busca.janela_mmr', 'Diferença de nível na ranqueada', 20, 3000, 'pontos', 'Menor: rivais mais parecidos e espera maior.'),
        ('busca.mmr_por_s', 'Alarga a cada segundo', 0, 200, 'pontos', ''),
        ('busca.repetir_rival_s', 'Repetir o mesmo rival depois de', 0, 3600, 'segundos', 'Só na ranqueada.')]),
    ('Dentro da luta', [
        ('partida.reconectar_s', 'Tempo para voltar se cair', 5, 45, 'segundos', ''),
        ('partida.parado_s', 'Sem mandar controles', 10, 120, 'segundos', 'Depois disso a pessoa perde por ficar parada.'),
        ('partida.escolha_s', 'Tempo para escolher o lutador', 60, 600, 'segundos', ''),
        ('partida.max_min', 'Duração máxima da partida', 10, 240, 'minutos', 'Conta as revanches.')]),
    ('Plateia', [
        ('espectadores.ranqueada', 'Assistir a ranqueadas', False, True, '', ''),
        ('espectadores.por_partida', 'Plateia por luta', 0, 64, 'pessoas', ''),
        ('espectadores.total', 'Plateia no servidor todo', 0, 1000, 'pessoas', ''),
        ('espectadores.atraso_ranqueada_s', 'Atraso na ranqueada', 0, 120, 'segundos', 'Para ninguém contar o que o rival faz.')]),
    ('Salas, lobbies e chat', [
        ('salas.total', 'Salas ao mesmo tempo', 5, 1000, 'salas', ''),
        ('lobby.total', 'Lobbies ao mesmo tempo', 2, 200, 'lobbies', ''),
        ('lobby.chat_s', 'Uma mensagem a cada', 0.5, 60.0, 'segundos', 'Freio de quem escreve demais.'),
        ('lobby.desafio_s', 'Desafio vale por', 10, 120, 'segundos', '')]),
    ('Ranqueadas e temporada', [
        ('temporada.dias', 'Duração das próximas', 7, 365, 'dias', 'A atual só muda na tela Temporada.'),
        ('rating.revanche_mais', 'Ganho a mais na revanche', 0, 200, '%', 'Para quem vence a revanche. Quem perde não perde mais por isso.'),
        ('rating.sequencia_max', 'Bônus máximo por sequência', 0, 100, 'RP', 'Cresce de 2 em 2 a partir da terceira vitória seguida.'),
        ('rating.iniciante_alivio', 'Alívio para iniciantes', 0, 100, '%', 'Quanto a derrota pesa menos até Guerreiro Z.'),
        ('integridade.abandono_rp', 'Perde ao abandonar', 0, 200, 'RP', ''),
        ('integridade.disputa_rp', 'Perde por resultado falso', 0, 200, 'RP', ''),
        ('integridade.par_dia_max', 'Ranqueadas com o mesmo rival', 1, 100, 'por dia', ''),
        ('moedas.temporada_por_patente', 'Prêmio por patente no fim', 0, 20000, 'moedas', '')]),
    ('Limites e garantia', [
        ('loja.sorteio.gratis', 'Baú grátis a cada', 5, 1440, 'minutos', '120 são 2 horas.'),
        ('loja.sorteio.por_dia', 'Baús por dia, por conta', 0, 200, 'baús', '0: sem limite.'),
        ('loja.sorteio.garantia.0', 'Épica garantida em até', 2, 10000, 'baús', 'Quem abre tantos seguidos sem uma, ganha uma.'),
        ('loja.sorteio.garantia.1', 'Lendária garantida em até', 10, 100000, 'baús', 'Quanto menor, mais lendárias saem no total.')]),
    ('Zeni de volta por repetida', [
        ('loja.sorteio.repetida.0', 'Comum', 0, 90, '% do preço', ''), ('loja.sorteio.repetida.1', 'Rara', 0, 100, '% do preço', ''),
        ('loja.sorteio.repetida.2', 'Épica', 0, 300, '% do preço', ''), ('loja.sorteio.repetida.3', 'Lendária', 0, 1000, '% do preço', '')]),
    ('Chaves de graça', [
        ('loja.chaves_ganhas.vitoria', 'Baú de moedas para quem vence', False, True, '', ''),
        ('loja.chaves_ganhas.objetivos_do_dia', 'Uma por fazer os três do dia', False, True, '', ''),
        ('loja.chaves_ganhas.objetivos_da_semana', 'Uma por fazer os três da semana', False, True, '', '')]),
    ('Versão do jogo', [('versao.exigir', 'Só a versão mais nova joga online', False, True, '', '')]),
    ('Proteção', [
        ('conexoes.total', 'Conexões ao mesmo tempo', 100, 10000, 'conexões', ''),
        ('conexoes.por_ip', 'Conexões da mesma internet', 4, 500, 'conexões', ''),
        ('conexoes.contas_por_ip_hora', 'Contas novas da mesma internet', 1, 200, 'por hora', ''),
        ('contas.erros_conta', 'Erros de senha na mesma conta', 3, 100, 'erros', ''),
        ('contas.erros_min', 'Espera depois dos erros', 1, 240, 'minutos', ''),
        ('contas.aparelhos', 'Aparelhos por conta', 1, 20, 'aparelhos', '')]),
]
RULE = {k[0]: k for _, ks in KNOBS for k in ks}
log = logging.getLogger('salas')


def place(cfg, path):
    """O lugar de um valor no config -> (lista ou dicionario, chave)"""
    *way, last = path.split('.')
    for k in way:
        cfg = cfg[int(k)] if isinstance(cfg, list) else cfg[k]
    return cfg, int(last) if isinstance(cfg, list) else last


def fits(path, v):
    """O valor como deve ser guardado; None: fora do permitido."""
    _, _, low, high, _, _ = RULE[path]
    if isinstance(low, bool):
        return v if isinstance(v, bool) else None
    if isinstance(v, bool) or not isinstance(v, (int, float)) or not low <= v <= high:
        return None
    if isinstance(low, float):
        return round(float(v), 2)
    return int(v) if v == int(v) else None


class Control:
    def __init__(self, server):
        self.s, self.b = server, server.bank
        self.b.db.executescript(SCHEMA)
        self.factory = copy.deepcopy(server.cfg)                  # (como era antes do que o dono mudou)
        self.set = {}
        for r in self.b.all('SELECT * FROM panel_set'):
            try:
                self.set[r['key']] = json.loads(r['value'])
            except ValueError:
                log.warning('ajuste estragado: %s', r['key'])
        for path, v in list(self.get('knobs', {}).items()):       # (um ajuste de outra versao, que ja nao existe ou nao cabe, nao entra)
            if path in RULE and fits(path, v) is not None:
                at, k = place(server.cfg, path)
                at[k] = v
        self.chest_rules()
        if self.get('fixed'):
            server.cfg['lobby']['fixos'] = list(self.get('fixed'))
        self.b.shop.control = self
        self.warned, self.noticed, self.turning = 0, time.monotonic(), False
        self.load = collections.deque(maxlen=60)                  # (um por minuto: processador %, maior atraso em ms)
        self.cpu, self.cpu_at, self.late = time.process_time(), time.monotonic(), 0

    def get(self, key, other=None):
        return self.set.get(key, other)

    def put(self, key, value):
        if value in (None, {}, [], ''):
            self.set.pop(key, None)
            self.b.run('DELETE FROM panel_set WHERE key=?', key)
        else:
            self.set[key] = value
            self.b.run('INSERT INTO panel_set VALUES(?,?) ON CONFLICT(key) DO UPDATE SET value=excluded.value', key, json.dumps(value))

    # ---- os valores do jogo
    def knobs(self):
        out = []
        for group, ks in KNOBS:
            rows = []
            for path, name, low, high, unit, what in ks:
                (a, k), (f, j) = place(self.s.cfg, path), place(self.factory, path)
                rows.append({'id': path, 'name': name, 'low': low, 'high': high, 'unit': unit, 'what': what, 'value': a[k], 'first': f[j]})
            out.append({'name': group, 'rows': rows})
        return out

    def chest_rules(self):
        """Poe no config o que o dono mudou dos baus e nao e um numero so: as chances, as chaves, os dias que dao chave, os eventos."""
        l, f = self.s.cfg['loja'], self.factory['loja']
        if 'sorteio' not in f:
            return
        prices = self.get('chest_keys', {})
        l['chaves'] = [{**{a: b for a, b in k.items() if a != 'preco'}, **({'preco': p} if p >= 0 else {})} for k in f['chaves'] for p in [prices.get(k['id'], k.get('preco', -1))]]
        l['sorteio']['chances'] = list(self.get('chest_odds') or f['sorteio']['chances'])
        l['chaves_ganhas']['diario'] = list(self.get('chest_days', {'days': f['chaves_ganhas']['diario']})['days'])
        l['eventos'] = copy.deepcopy(self.get('chest_events', {'list': f['eventos']})['list'])

    def turn(self, path, v):
        """v None: volta ao que era. -> o valor que ficou, ou None se nao cabe"""
        at, k = place(self.s.cfg, path)
        mine = dict(self.get('knobs', {}))
        if v is None:
            f, j = place(self.factory, path)
            v = f[j]
        elif (v := fits(path, v)) is None:
            return None
        at[k] = v
        f, j = place(self.factory, path)
        mine.pop(path, None) if v == f[j] else mine.update({path: v})
        self.put('knobs', mine)
        return v

    # ---- as portas e a manutencao
    def closed(self):
        """A manutencao esta valendo?"""
        m, now = self.get('maint'), self.b.now()
        return bool(m) and m['at'] <= now and not (m['until'] and m['until'] <= now)

    def refuses(self, pid):
        """Quem ja estava aqui continua (e volta para a luta que caiu); quem o dono marcou entra sempre."""
        return self.closed() and pid not in self.s.players and not self.mark(pid)['vip']

    def shut(self, door):
        return door in self.get('doors', ()) or (door != 'chat' and self.closed())

    # ---- as contas
    def mark(self, pid):
        return self.b.one('SELECT * FROM panel_marks WHERE player=?', pid) or {'player': pid, 'ban_until': 0, 'mute_until': 0, 'vip': 0, 'note': '', 'clean': 0}

    def write(self, pid, field, value):
        assert field in ('ban_until', 'mute_until', 'vip', 'note', 'clean')
        self.b.run('INSERT INTO panel_marks(player,%s) VALUES(?,?) ON CONFLICT(player) DO UPDATE SET %s=excluded.%s' % (field, field, field), pid, value)

    def muted(self, pid):
        return self.shut('chat') or self.mark(pid)['mute_until'] > self.b.now()

    # ---- o evento de moedas e a loja
    def event(self):
        e = self.get('event')
        return e if e and e['until'] > self.b.now() else None

    def bonus(self):
        e = self.event()
        return e['times'] if e else 1

    def promo(self):
        p = self.get('promo')
        return p if p and p['until'] > self.b.now() else None

    def price(self, i):
        """O preco de agora de um item."""
        v, p = self.get('items', {}).get(i['id'], {}).get('price', i['preco']), self.promo()
        if p and (not p['cat'] or p['cat'] == i['cat']):
            v = max(0, round(v * (100 - p['off']) / 1000) * 10) if v >= 100 else v * (100 - p['off']) // 100
        d = self.get('dayitem')                                   # (a oferta do dia, por cima da promocao)
        if d and d['item'] == i['id'] and d['day'] == self.b.shop.today():
            v = round(v * (100 - d['off']) / 1000) * 10
        return v

    def hidden(self, i):
        return bool(self.get('items', {}).get(i['id'], {}).get('hide', i.get('so_codigo')))

    # ---- os recados
    def shout(self, text):
        """No chat de todos os lobbies com gente. -> quantas pessoas"""
        at, n = time.strftime('%H:%M', time.gmtime()), 0
        for l in self.s.lobbies.values():
            if l.members:
                for t in chat_lines(text):
                    l.chat.append((at, 'SERVER', 'SERVIDOR', t))
                    for m in l.members.values():
                        m.p.send('CH %s|SERVER|SERVIDOR|%s\n' % (at, t))
                n += sum(bool(m.p.session) for m in l.members.values())
        return n

    def greet(self, p):
        """O que quem entra num lobby le: as boas-vindas, o evento, a promocao."""
        at = time.strftime('%H:%M', time.gmtime())
        says = [self.get('welcome', '')]
        if e := self.event():
            says.append('EVENTO: MOEDAS X%s NAS LUTAS' % ('%g' % e['times']).replace('.', ','))
        if o := self.promo():
            says.append('LOJA COM %d%% DE DESCONTO' % o['off'])
        says.append(self.s.watch.rule())
        if self.s.mail.open():
            says.append('PARA FALAR COM O DONO, ESCREVA ADM E A MENSAGEM.')
        says.append('PARA DENUNCIAR, ESCREVA DENUNCIAR, O NOME E O MOTIVO.')
        for t in (line for say in filter(None, says) for line in chat_lines(say)):
            p.send('CH %s|SERVER|SERVIDOR|%s\n' % (at, t))
        self.s.mail.deliver(p)

    # ---- o relogio: uma vez por segundo
    def beat(self):
        now, wall = self.b.now(), time.monotonic()
        if wall - self.cpu_at >= 60:
            spent = time.process_time()
            self.load.append((round(100 * (spent - self.cpu) / (wall - self.cpu_at), 1), round(1000 * self.late)))
            self.cpu, self.cpu_at, self.late = spent, wall, 0
            self.s.mail.trim()
            self.s.watch.trim()
            self.s.alerts.trim()
            self.s.alerts.health(self.s.panel.machine())
            for r in self.b.all('SELECT player FROM panel_marks WHERE ban_until>0 AND ban_until<=?', now):
                self.b.run('UPDATE players SET banned=0 WHERE id=?', r['player'])
                self.write(r['player'], 'ban_until', 0)
                log.info('acabou o prazo do banimento de %s', r['player'])
        if m := self.get('maint'):
            if m['until'] and m['until'] <= now:
                self.put('maint', None)
                log.info('a manutencao acabou')
            elif m['at'] > now:
                left = -(-(m['at'] - now) // 60)
                if left in WARN and left != self.warned:
                    self.warned = left
                    self.shout('MANUTENCAO EM %d MINUTO%s. TERMINE A SUA LUTA.' % (left, '' if left == 1 else 'S'))
            elif not m.get('done'):
                self.put('maint', {**m, 'done': True})
                log.info('a manutencao comecou')
                if m['out']:
                    for pid in [pid for pid in self.s.players if not self.mark(pid)['vip']]:
                        self.s.panel.out(pid)
        n = self.get('notices')
        if n and wall - self.noticed >= 60 * n['every']:
            self.noticed = wall
            i = n.get('next', 0) % len(n['texts'])
            if self.shout(n['texts'][i]):
                self.set['notices'] = {**n, 'next': i + 1}
        if self.turning and not any(m.kind == 'R' and not m.over for m in self.s.matches.values()):
            self.turning = False
            self.s.turn_season()
