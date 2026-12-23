"""A caixa de mensagens entre o dono do servidor (pelo app, painel.py) e os jogadores.
O jogo nao tem uma tela para isso: a carta aparece no chat do lobby, so para quem a recebeu, assim que a pessoa entra em um.
Para escrever ao dono, a pessoa comeca a mensagem do chat com ADM: ela nao vai para o lobby, vem para ca."""
import textwrap
import time

DAY = 86400
WORD = 'ADM'
PER_DAY = 10
SCHEMA = """
CREATE TABLE IF NOT EXISTS mails(id INTEGER PRIMARY KEY, player TEXT NOT NULL, mine INT NOT NULL, text TEXT NOT NULL, gift TEXT NOT NULL DEFAULT '',
  at INT NOT NULL, read INT NOT NULL DEFAULT 0, batch TEXT NOT NULL DEFAULT '');
CREATE INDEX IF NOT EXISTS mails_p ON mails(player, id);
CREATE UNIQUE INDEX IF NOT EXISTS mails_b ON mails(player, batch) WHERE batch<>'';
"""


class Mail:
    """mine 1: do dono para a pessoa; 0: da pessoa para o dono. read: quando quem recebeu leu. batch: a mesma carta para muitos."""
    def __init__(self, server):
        self.s, self.b = server, server.bank
        self.b.db.executescript(SCHEMA)

    def open(self):
        return not self.s.control.get('mail_off')

    def unread(self):
        return self.b.one('SELECT COUNT(*) FROM mails WHERE mine=0 AND read=0')[0]

    def tell(self, p, text):
        at = time.strftime('%H:%M', time.gmtime())
        for t in textwrap.wrap(text, 80):
            p.send('CH %s|SERVER|SERVIDOR|%s\n' % (at, t))

    def send(self, pid, text, gift='', batch=''):
        """Guarda uma carta, e a mostra ja se a pessoa esta num lobby. False: essa ja tinha ido."""
        if not self.b.run('INSERT OR IGNORE INTO mails(player,mine,text,gift,at,batch) VALUES(?,1,?,?,?,?)', pid, text, gift, self.b.now(), batch).rowcount:
            return False
        return True

    def deliver(self, p):
        """As cartas que a pessoa ainda nao viu. So conta como lida com o jogo dela ligado no lobby."""
        if not p.session or not p.lobby:
            return
        for m in self.b.all('SELECT * FROM mails WHERE player=? AND mine=1 AND read=0 ORDER BY id LIMIT 5', p.pid):
            self.tell(p, 'CARTA PARA VOCE: ' + m['text'])
            if m['gift']:
                self.tell(p, 'JUNTO VEIO: ' + m['gift'])
            self.b.run('UPDATE mails SET read=? WHERE id=?', self.b.now(), m['id'])

    def wants(self, text):
        """A mensagem do chat e para o dono? -> o que ela diz, ou None"""
        word, _, rest = text.partition(' ')
        return rest.strip() if word.upper().rstrip(':') == WORD and self.open() else None

    def receive(self, p, text):
        if not text:
            self.tell(p, 'ESCREVA %s E A SUA MENSAGEM.' % WORD)
        elif self.b.one('SELECT COUNT(*) FROM mails WHERE player=? AND mine=0 AND at>?', p.pid, self.b.now() - DAY)[0] >= PER_DAY:
            self.tell(p, 'VOCE JA MANDOU %d MENSAGENS HOJE. TENTE AMANHA.' % PER_DAY)
        else:
            self.b.run('INSERT INTO mails(player,mine,text,at) VALUES(?,0,?,?)', p.pid, text, self.b.now())
            self.s.alerts.add('mail', 'Mensagem de ' + p.name, text, 'letters/' + p.pid)
            self.tell(p, 'A SUA MENSAGEM CHEGOU AO DONO DO SERVIDOR.')

    def trim(self):
        """(de vez em quando) Cartas lidas de mais de 180 dias saem."""
        self.b.run('DELETE FROM mails WHERE read>0 AND at<?', self.b.now() - 180 * DAY)
