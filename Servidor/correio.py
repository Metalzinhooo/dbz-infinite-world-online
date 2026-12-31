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


def chat_lines(text):
    """Um texto do dono cortado para o chat do jogo, que mostra "SERVIDOR: texto" em pedaços de 32 letras e só guarda
    99 por linha: quebra entre as palavras e junta três pedaços em cada linha enviada."""
    out = []
    while text:
        rows = textwrap.wrap(text, 32, initial_indent=' ' * 10)
        head, text = rows[:3], ' '.join(rows[3:])
        if not head:
            break
        head[0] = head[0][10:].ljust(22)
        out.append(''.join(r.ljust(32) if i else r for i, r in enumerate(head)).rstrip())
    return out


class Mail:
    """mine 1: do dono para a pessoa; 0: da pessoa para o dono. read: quando quem recebeu leu. batch: a mesma carta para muitos."""
    def __init__(self, server):
        self.s, self.b = server, server.bank
        self.b.db.executescript(SCHEMA)
        have = {r[1] for r in self.b.db.execute('PRAGMA table_info(mails)')}
        for name, kind in (('coins', 'INT NOT NULL DEFAULT 0'), ('item', "TEXT NOT NULL DEFAULT ''"), ('claimed', 'INT NOT NULL DEFAULT 0')):
            if name not in have:                                   # (o presente fica na caixa ate a pessoa resgatar)
                self.b.db.execute('ALTER TABLE mails ADD COLUMN %s %s' % (name, kind))

    def open(self):
        return not self.s.control.get('mail_off')

    def unread(self):
        return self.b.one('SELECT COUNT(*) FROM mails WHERE mine=0 AND read=0')[0]

    def tell(self, p, text):
        at = time.strftime('%H:%M', time.gmtime())
        for t in chat_lines(text):
            p.send('CH %s|SERVER|SERVIDOR|%s\n' % (at, t))

    def send(self, pid, text, gift='', batch='', coins=0, item=''):
        """Guarda uma carta, e a mostra ja se a pessoa esta num lobby. False: essa ja tinha ido."""
        if not self.b.run('INSERT OR IGNORE INTO mails(player,mine,text,gift,at,batch,coins,item) VALUES(?,1,?,?,?,?,?,?)', pid, text, gift, self.b.now(), batch, coins, item).rowcount:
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
                if (m['coins'] or m['item']) and not m['claimed']:
                    self.tell(p, 'RESGATE NA CAIXA DE PRESENTES.')
            self.b.run('UPDATE mails SET read=? WHERE id=?', self.b.now(), m['id'])

    def figure(self, m):
        """O presente como o jogo o desenha: Z (moedas), o id da chave ou o icone do item | quantos | de que lutador | raridade"""
        if m['coins']:
            return 'Z|%d||0' % m['coins']
        item, _, n = m['item'].partition('*')
        if self.b.shop.key(item):
            return '%s|%d||0' % (item, int(n or 1))
        pack, _, chr = item.partition(':')
        i = next((i for i in self.b.cfg['loja']['itens'] if i['id'] == pack), None)
        return '%s|1|%s|%d' % (i.get('icone', ''), chr, i.get('raridade', 0)) if i else '|1||0'

    def box(self, pid):
        """A caixa de presentes e mensagens do jogo: "M|id|estado|presente|figura|quantos|lutador|raridade|ha quantos segundos" e o texto em pedacos "T|...". """
        out, now = [], self.b.now()
        for m in self.b.all('SELECT * FROM mails WHERE player=? AND mine=1 ORDER BY (claimed=0 AND (coins>0 OR item<>\'\')) DESC, id DESC LIMIT 30', pid):
            gift = m['coins'] or m['item']
            out.append('M|%d|%d|%s|%s|%d' % (m['id'], (2 if m['claimed'] else 1) if gift else 2 if m['gift'] else 0, m['gift'][:60], self.figure(m), max(0, now - m['at'])))
            out += ['T|' + m['text'][i:i + 90] for i in range(0, len(m['text']), 90)]
        return 'BOX\n' + ''.join(l + '\n' for l in out[:195]) + 'END\n'

    def claim(self, pid, mid):
        """Entrega o presente, uma vez so. False: nao ha o que resgatar."""
        with self.b:
            m = self.b.one('SELECT * FROM mails WHERE id=? AND player=? AND mine=1 AND claimed=0', mid, pid)
            if not m or not (m['coins'] or m['item']):
                return False
            self.b.run('UPDATE mails SET claimed=1, read=? WHERE id=?', self.b.now(), mid)
            if m['coins']:
                self.b.shop.give(pid, m['coins'], 'ADMIN', 'caixa:%d' % mid)
            else:
                item, _, n = m['item'].partition('*')              # (CHAVE*3: varias da mesma)
                if self.b.shop.key(item):
                    self.b.shop.give_key(pid, item, 'ADMIN', 'caixa:%d' % mid, int(n or 1))
                elif not self.b.shop.has(pid, item):
                    self.b.run('INSERT INTO owned VALUES(?,?,?)', pid, item, self.b.now())
        return True

    def claim_all(self, pid):
        return sum([self.claim(pid, m['id']) for m in self.b.all("SELECT id FROM mails WHERE player=? AND mine=1 AND claimed=0 AND (coins>0 OR item<>'')", pid)])

    def wants(self, text):
        """A mensagem do chat e para o dono? -> o que ela diz, ou None"""
        word, _, rest = text.partition(' ')
        return rest.strip() if word.upper().rstrip(':') == WORD and self.open() else None

    def receive(self, p, text):
        if self.s.panel.vote(p, text):
            return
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
        self.b.run('DELETE FROM mails WHERE read>0 AND at<? AND (claimed=1 OR (coins=0 AND item=\'\'))', self.b.now() - 180 * DAY)
