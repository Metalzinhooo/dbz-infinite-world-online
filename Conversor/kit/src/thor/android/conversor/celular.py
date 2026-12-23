"""A conversao dentro do celular: o mesmo builder.py do PC (BuildApk), contando o andamento ao app (Converter.java).
  celular.py DISCO SAIDA.apk     cada linha: "0.123 texto" o andamento; "erro texto" e saida 1 se falhou"""
import os
import re
import signal
import sys
import time

import builder
import core

builder.NEED_FREE = 1200 << 20
# onde cada etapa comeca, no caminho todo: traduzir e compilar sao quase tudo
START = {'verificar': 0, 'mudancas': .01, 'preparar': .02, 'compilar': .15, 'ligar': .96, 'validar': .975, 'instalar': .98}
NAMES = {'verificar': 'Conferindo o seu .iso', 'mudancas': 'Conferindo o seu .iso', 'preparar': 'Traduzindo o jogo: leva alguns minutos', 'compilar': 'Montando o jogo',
         'ligar': 'Juntando as partes', 'validar': 'Conferindo', 'instalar': 'Fazendo o .apk'}


class Phone(builder.BuildApk):
    def __init__(self, iso, out):
        self.apk, self.key, self.since, self.size = out, 'verificar', 0, {}
        super().__init__(iso, self.heard, os.path.dirname(out))

    def pending(self, jobs):
        """os grandes primeiro: nenhum fica sozinho no fim"""
        return sorted(super().pending(jobs), key=lambda j: -os.path.getsize(j[0][-3]))

    def run(self, cmd, on_line=None):
        """o Android pode matar o compilador por falta de memoria: outra vez, depois de uma pausa"""
        for wait in (3, 10, 25, None):
            code, out = super().run(cmd, on_line)
            if not code or wait is None or not (code < 0 or re.search(r'terminated|signal|Killed|OutOfMemory', out)):
                return code, out
            self.log('o Android parou o compilador; de novo em %d s' % wait)
            time.sleep(wait)

    def heard(self, kind, data):
        if kind == 'stage':
            self.key = self.STAGES[data[0]][0]
            if data[1] == 'run':
                self.since = time.time()
                self.say(0)
        elif kind == 'progress' and data[1]:
            left = ''
            if self.key == 'compilar' and data[0] >= 12:            # (medido nos ja feitos: antes disso nao ha o que medir)
                s = (time.time() - self.since) / data[0] * (data[1] - data[0])
                left = ': falta menos de 1 minuto' if s < 60 else ': faltam cerca de %d minutos' % (s // 60 + 1)
            self.say(data[0] / data[1], left)

    def say(self, part, more=''):
        keys = list(START)
        a = START[self.key]
        b = START[keys[keys.index(self.key) + 1]] if self.key != 'instalar' else 1
        print('%.3f %s%s' % (min(.999, a + (b - a) * part), NAMES[self.key], more), flush=True)

    def do_instalar(self):
        core.apk.make(core.kit('android', builder.GAME + '.apk'), {'lib/arm64-v8a/libinfinite-world.so': self.new}, self.apk, core.apk.load_key(core.home('key.json')))
        self.result['exe'] = self.apk


def main():
    # "Parar", no app, avisa so este processo: os tradutores e o compilador, do mesmo grupo, param com ele
    os.setpgid(0, 0)
    signal.signal(signal.SIGTERM, lambda *_: os.killpg(0, signal.SIGKILL))
    try:
        r = Phone(*sys.argv[1:3]).go()
        print('feito em %d s' % r['seconds'], flush=True)
    except builder.BuildError as e:
        print((e.detail or '')[-4000:], flush=True)
        print('erro ' + re.sub(r'\s+', ' ', str(e)), flush=True)
        sys.exit(1)


if __name__ == '__main__':
    main()
