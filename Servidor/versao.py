"""A versao mais nova do jogo, que o servidor le do GitHub, e quem ainda pode jogar online com a que tem.
Sem resposta do GitHub fica valendo a ultima que se soube; sem nenhuma, ninguem e recusado."""
import asyncio
import json
import logging
import re
import time
import urllib.request

EVERY_S = 600
SILENT = '1.6.1'                                                  # (a ultima que nao dizia a versao)
SHAPE = re.compile(r'\d{1,3}(\.\d{1,3}){1,2}\Z')
log = logging.getLogger('salas')


def parts(v):
    """'1.7' e '1.7.0' sao a mesma."""
    n = [int(x) for x in re.findall(r'\d+', v or SILENT)]
    while n and not n[-1]:
        n.pop()
    return n


def published(repo):
    """A versao publicada, ou None se o que veio nao e uma que alguem possa baixar."""
    q = urllib.request.Request('https://api.github.com/repos/%s/releases/latest' % repo, headers={'User-Agent': 'InfiniteWorld'})
    with urllib.request.urlopen(q, timeout=15) as f:
        r = json.loads(f.read(1 << 20))
    v = str(r['tag_name']).lstrip('v')
    return v if SHAPE.match(v) and r.get('assets') else None


class Release:
    def __init__(self, server):
        self.s, self.cfg = server, server.cfg['versao']
        self.saving = {}                                          # (quem joga com o save daqui, sem dizer a versao: ainda pode guarda-lo)

    def newest(self):
        return self.s.control.get('release', '')

    def old(self, v):
        return bool(self.cfg['exigir'] and self.newest()) and parts(v) < parts(self.newest())

    def refusal(self, v):
        """O jogo que diz a versao ouve tambem qual e a nova."""
        return ('ERR VERSION 6%s\n' % (' ' + self.newest() if v else '')).encode()

    def say(self):
        return 'LATEST %s %d\n' % (self.newest() or '0', bool(self.cfg['exigir'] and self.newest()))

    def learn(self, v):
        if v and v != self.newest():
            self.s.control.put('release', v)
            log.info('a versao publicada do jogo e a %s', v)
            self.s.alerts.add('server', 'Versão %s publicada' % v, 'Quem tem uma versão anterior precisa atualizar para jogar online.' if self.cfg['exigir'] else 'As versões anteriores continuam entrando.', 'server')

    def saves(self, pid):
        self.saving[pid] = time.monotonic()

    def beat(self):
        """Quem ja estava nos menus com a versao antiga sai; quem esta numa luta termina primeiro."""
        if not (self.cfg['exigir'] and self.newest()):
            return
        for p in list(self.s.players.values()):
            if not self.old(p.version) or p.match or p.watching:
                continue
            for conn in filter(None, (p.session and p.session.conn, p.seat and p.seat.conn)):
                conn.write(self.refusal(p.version))
                conn.close()

    def sweep(self):
        now = time.monotonic()
        self.saving = {k: t for k, t in self.saving.items() if now - t < 86400}

    async def watch(self):
        while True:
            try:
                self.learn(await asyncio.get_running_loop().run_in_executor(None, published, self.cfg['repo']))
            except (OSError, ValueError, KeyError, TypeError, AttributeError) as e:
                log.info('nao deu para ver a versao publicada: %s', e)
            await asyncio.sleep(EVERY_S)
