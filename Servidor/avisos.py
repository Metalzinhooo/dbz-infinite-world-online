"""O que o dono precisa saber: os avisos, que o app busca de tempos em tempos e mostra como notificacao, e as denuncias dos jogadores."""
import json

DAY = 86400
KINDS = ('mail', 'report', 'cheat', 'server', 'account', 'wait')
REASONS = ('Trapaça', 'Foge das lutas', 'Ofensas no chat', 'Nome ofensivo', 'Outro motivo')
WORD = 'DENUNCIAR'
PER_DAY = 5
SCHEMA = """
CREATE TABLE IF NOT EXISTS events(id INTEGER PRIMARY KEY AUTOINCREMENT, at INT NOT NULL, kind TEXT NOT NULL, title TEXT NOT NULL, text TEXT NOT NULL, go TEXT NOT NULL);
CREATE TABLE IF NOT EXISTS reports(id INTEGER PRIMARY KEY AUTOINCREMENT, at INT NOT NULL, who TEXT NOT NULL, target TEXT NOT NULL, reason INT NOT NULL, text TEXT NOT NULL DEFAULT '',
  match TEXT NOT NULL DEFAULT '', fight INT NOT NULL DEFAULT 0, chat TEXT NOT NULL DEFAULT '[]', done INT NOT NULL DEFAULT 0);
CREATE INDEX IF NOT EXISTS reports_t ON reports(target, id);
"""


class Alerts:
    def __init__(self, server):
        self.s, self.b, self.bad = server, server.bank, set()
        self.b.db.executescript(SCHEMA)

    def add(self, kind, title, text, go='home'):
        self.b.run('INSERT INTO events(at,kind,title,text,go) VALUES(?,?,?,?,?)', self.b.now(), kind, title, text, go)

    def since(self, last):
        """Os avisos depois desse. -1: nenhum, so onde a fila esta agora."""
        top = self.b.one('SELECT COALESCE(MAX(id),0) FROM events')[0]
        # (um banco restaurado volta atras: recomeca dali)
        rows = self.b.all('SELECT * FROM events WHERE id>? ORDER BY id DESC LIMIT 20', last) if 0 <= last < top else []
        return {'last': top, 'rows': [dict(r) for r in rows[::-1]]}

    def health(self, m):
        """m: painel.machine. Avisa uma vez quando fica ruim, e de novo so depois de melhorar."""
        free = m['disk'][1] - m['disk'][0] if 'disk' in m else None
        for key, value, bad, good, title, text in (
                ('battery', m.get('battery'), lambda v: v < 20, lambda v: v >= 30, 'Bateria do servidor em %s%%', 'Ligue o celular do servidor na tomada.'),
                ('temp', m.get('temp'), lambda v: v >= 45, lambda v: v < 41, 'Servidor quente: %s °C', 'Deixe o celular em um lugar mais fresco.'),
                ('free', free, lambda v: v < 1024, lambda v: v >= 1500, 'Servidor quase sem espaço: %s MB', 'Apague arquivos do celular do servidor.')):
            if value is None:
                continue
            if key in self.bad:
                if good(value):
                    self.bad.discard(key)
            elif bad(value):
                self.bad.add(key)
                self.add('server', title % value, text, 'health')

    def trim(self):
        self.b.run('DELETE FROM events WHERE at<?', self.b.now() - 30 * DAY)
        self.b.run('DELETE FROM reports WHERE done>0 AND at<?', self.b.now() - 180 * DAY)


class Reports:
    def __init__(self, server):
        self.s, self.b = server, server.bank

    def waiting(self):
        return self.b.one('SELECT COUNT(*) FROM reports WHERE done=0')[0]

    def make(self, p, target, reason, text=''):
        """-> o que deu errado, ou ''. Vai junto a ultima luta dos dois e o que o outro acabou de escrever no lobby."""
        b, now = self.b, self.b.now()
        o = b.player(target)
        if not o or target == p.pid or not 0 <= reason < len(REASONS):
            return 'BAD'
        if b.one('SELECT 1 FROM reports WHERE who=? AND target=? AND at>?', p.pid, target, now - DAY):
            return 'REPORTED'
        if b.one('SELECT COUNT(*) FROM reports WHERE who=? AND at>?', p.pid, now - DAY)[0] >= PER_DAY:
            return 'REPORTS'
        m = b.one('SELECT id, fight FROM matches WHERE ((p0=? AND p1=?) OR (p0=? AND p1=?)) AND at>? ORDER BY at DESC, rowid DESC LIMIT 1', p.pid, target, target, p.pid, now - DAY)
        said = [[at, t] for at, pid, _, t in p.lobby.chat if pid == target][-6:] if p.lobby else []
        b.run('INSERT INTO reports(at,who,target,reason,text,match,fight,chat) VALUES(?,?,?,?,?,?,?,?)', now, p.pid, target, reason, text, m['id'] if m else '', m['fight'] if m else 0, json.dumps(said))
        self.s.alerts.add('report', 'Denúncia contra ' + o['name'], '%s: %s' % (p.name, text or REASONS[reason]), 'reports')
        return ''

    def written(self, p, text):
        """No chat, para quem joga numa versao sem o botao: DENUNCIAR NOME MOTIVO. -> o que dizer, ou None se nao e isso"""
        word, _, rest = text.partition(' ')
        if word.upper().rstrip(':') != WORD:
            return None
        name, _, why = rest.strip().partition(' ')
        o = self.b.one('SELECT id FROM players WHERE name=? ORDER BY seen DESC', name.upper())
        if not o:
            return 'ESCREVA %s, O NOME DA PESSOA E O MOTIVO.' % WORD
        no = self.make(p, o['id'], len(REASONS) - 1, why.strip())
        return {'': 'A SUA DENUNCIA CHEGOU AO DONO DO SERVIDOR.', 'REPORTED': 'VOCE JA DENUNCIOU ESSA PESSOA HOJE.', 'REPORTS': 'VOCE JA FEZ %d DENUNCIAS HOJE.' % PER_DAY}.get(no, 'ESSA DENUNCIA NAO DEU CERTO.')
