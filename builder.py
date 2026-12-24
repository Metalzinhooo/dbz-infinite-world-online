"""Motor de build do launcher: do .iso ao executavel ONLINE, por etapas.

Cada etapa faz um trabalho de verdade e informa o que mediu (arquivos gerados, arquivos compilados...). Nenhum numero
de progresso e estimado: onde nao ha o que contar, o andamento e None e a tela mostra so "em andamento".
O executavel atual so e trocado no fim, depois de o novo passar na validacao; o anterior fica em "anterior".
"""
import os
import re
import shutil
import struct
import subprocess
import threading
import time
from concurrent.futures import ThreadPoolExecutor, as_completed

import core  # do conversor (DBZ Converter.exe --run)

ROOT = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(ROOT, 'Jogo Online')
LOGS = os.path.join(ROOT, 'logs')
EXE_NAME = 'Dragon Ball Z Infinite World.exe'
APK_NAME = 'Infinite World Online.apk'
GAME = 'infinite-world'
BOOT = 'SLUS_218.42'
NEED_FREE = 4 << 30

STAGES = (('verificar', 'Verificar arquivos e ambiente'),
          ('mudancas', 'Identificar mudanças pendentes'),
          ('preparar', 'Traduzir o jogo e aplicar os ganchos do menu ONLINE'),
          ('compilar', 'Compilar o que mudou'),
          ('ligar', 'Ligar e gerar o executável'),
          ('validar', 'Validar o executável'),
          ('instalar', 'Instalar em "Jogo Online"'))
SOURCES = ('runtime/online_menu.c', 'runtime/online_text.c', 'runtime/online_text.h', 'runtime/emblems.h', 'runtime/online_gfx.c', 'runtime/online_gfx.h', 'runtime/rematch.c', 'runtime/secret.c', 'runtime/stagevote.c', 'runtime/stagevote.h', 'runtime/balance.c', 'runtime/burst.h', 'runtime/skins.c', 'runtime/skins3d.c', 'runtime/skins.h', 'runtime/suit.h', 'runtime/casual.h', 'runtime/garment.h', 'runtime/wild.h', 'runtime/wild_paint.h', 'runtime/fox.h', 'runtime/fox_paint.h', 'runtime/demons.h', 'runtime/demons_paint.h', 'runtime/packs.h', 'runtime/basalt.h', 'runtime/packs_paint.h', 'runtime/natal.h', 'runtime/natal_paint.h', 'runtime/looks_natal.h', 'runtime/natal_mesh.h', 'runtime/space.h', 'runtime/desert.h', 'runtime/cyber.h', 'runtime/druid.h', 'runtime/fiends.h', 'runtime/roster.h', 'runtime/roster_cloth.h', 'runtime/looks_first.h', 'runtime/robes.h', 'runtime/robes_paint.h', 'runtime/casual_paint.h', 'runtime/preview.c', 'runtime/preview.h', 'runtime/gpu/aura.h', 'runtime/pointer.c', 'runtime/replay.c', 'runtime/replay.h', 'runtime/netplay.c', 'runtime/netses.c', 'runtime/cloud.c', 'runtime/who.c', 'runtime/netsync.c', 'runtime/pad.c', 'runtime/ui.c', 'runtime/config.c', 'runtime/lang.c',
           'thor/ui.h', 'thor/ui_draw.h', 'thor/ui_items.h', 'thor/ui_items3d.h', 'thor/art.c', 'thor/art.h', 'thor/cursor.h', 'thor/ui_gl.h', 'thor/config.h', 'thor/lang.h', 'thor/lang_table.h',
           'thor/netplay.h', 'thor/netses.h', 'thor/app_sdl.c', 'thor/win/win.c', 'thor/prepare_game.py', 'tools/iwrecomp/emit.py', 'config/hle.txt')
HOOKS = ('F_002c58a0', 'F_002c5800', 'F_002c64f0', 'F_0014cff0', 'F_001425f0', 'F_00142710', 'F_002ace00', 'F_002acf40', 'F_002ad260', 'F_002acc10', 'F_002debd0', 'F_0020ae70', 'F_0024f890', 'F_0024cf10', 'F_002c3fa0',
         'F_0013f0f0', 'F_0013f2b0', 'F_002b81f0', 'F_001b8210', 'F_002c2ac0')
# runtime/online_menu.c, runtime/netsync.c e runtime/rematch.c as envolvem
MARK = b'online: the match begins'                      # um texto do modo ONLINE: tem de estar no executavel


class BuildError(Exception):
    """message: para a pessoa; detail: a saida da ferramenta, para o log"""
    def __init__(self, message, detail=''):
        super().__init__(message)
        self.detail = detail


class Cancelled(Exception):
    pass


class Build:
    """on_event(kind, data): 'stage' (indice, situacao), 'progress' (feito, total) e 'log' (linha)"""
    TARGET, STAGES = 'win', STAGES

    def __init__(self, iso, on_event=lambda *_: None, out=OUT):
        self.iso, self.emit, self.out = os.path.abspath(iso), on_event, out
        self.cancelled = threading.Event()
        self.procs, self.lock = set(), threading.Lock()
        self.stage = 0
        self.safe_to_cancel = True
        os.makedirs(LOGS, exist_ok=True)
        self.log_path = os.path.join(LOGS, time.strftime('build-%Y%m%d-%H%M%S.log'))
        self.result = {}
        self.t0 = time.time()

    # ---- a conversa com a tela e o log
    def log(self, line, show=True):
        with self.lock, open(self.log_path, 'a', encoding='utf-8') as f:
            f.write('[%7.1fs] %s\n' % (time.time() - self.t0, line))
        if show:
            self.emit('log', line.splitlines()[0] if line else '')

    def cancel(self):
        """Pede a parada. So durante a instalacao (segundos) ela espera o fim."""
        self.cancelled.set()
        if self.safe_to_cancel:
            with self.lock:
                for p in self.procs:
                    try:
                        if os.name == 'nt':              # (com os programas que ele abriu: os tradutores)
                            subprocess.run(['taskkill', '/T', '/F', '/PID', str(p.pid)], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, **core.QUIET)
                        p.kill()
                    except OSError:
                        pass

    def check(self):
        if self.cancelled.is_set() and self.safe_to_cancel:
            raise Cancelled()

    def run(self, cmd, on_line=None):
        """Um programa do kit. A saida inteira volta; se falhar, BuildError com ela."""
        self.check()
        p = subprocess.Popen(cmd, cwd=core.SRC, env=core._env(), stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, **core.QUIET)
        with self.lock:
            self.procs.add(p)
        out = []
        try:
            for raw in p.stdout:
                line = raw.decode('utf-8', 'replace').rstrip()
                out.append(line)
                if on_line:
                    on_line(line)
            p.wait()
        finally:
            with self.lock:
                self.procs.discard(p)
        self.check()
        return p.returncode, '\n'.join(out)

    # ---- as etapas
    def go(self):
        work = [getattr(self, 'do_' + key) for key, _ in self.STAGES]
        for i, (_, title) in enumerate(self.STAGES):
            self.stage = i
            self.check()
            self.emit('stage', (i, 'run'))
            self.log('== %d/%d %s' % (i + 1, len(self.STAGES), title))
            t = time.time()
            try:
                work[i]()
            except Cancelled:
                self.log('Cancelado.')
                self.emit('stage', (i, 'cancel'))
                raise
            except BuildError as e:
                self.log('ERRO: %s' % e)
                if e.detail:
                    self.log(e.detail, show=False)
                self.emit('stage', (i, 'error'))
                raise
            except Exception as e:
                self.log('ERRO inesperado: %r' % e)
                self.emit('stage', (i, 'error'))
                raise BuildError('Erro inesperado na etapa "%s": %s' % (title, e)) from e
            self.log('   concluída em %.1fs' % (time.time() - t))
            self.emit('stage', (i, 'done'))
        self.result.setdefault('exe', os.path.join(self.out, EXE_NAME))
        self.result.update(seconds=round(time.time() - self.t0), log=self.log_path)
        return self.result

    def do_verificar(self):
        if not os.path.isfile(self.iso):
            raise BuildError('Não encontrei o .iso: ' + self.iso)
        missing = [p for p in [core.zig()] + [core.kit('win', 'lib', n) for n in ('libSDL3.dll.a', 'libEGL.lib', 'libGLESv2.lib') if self.TARGET == 'win']
                   if not os.path.isfile(p)]
        missing += [f for f in SOURCES if not os.path.isfile(os.path.join(core.SRC, f))]
        if missing:
            raise BuildError('Faltam arquivos do kit:\n' + '\n'.join(missing[:6]))
        code, out = self.run([core.zig(), 'version'])
        if code:
            raise BuildError('O compilador não abre. Um antivírus pode tê-lo bloqueado.', out)
        self.log('Compilador zig ' + out.strip())
        code, out = self.run(core.PY + [os.path.join(core.SRC, 'thor', 'prepare_game.py'), '--which', self.iso])
        if code or out.split()[-1:] != [GAME]:
            raise BuildError('Este .iso não é Dragon Ball Z: Infinite World (USA, SLUS-21842).', out)
        self.log('Disco: Dragon Ball Z: Infinite World (USA), %.2f GB' % (os.path.getsize(self.iso) / (1 << 30)))
        for where in (self.out, core.home()):
            os.makedirs(where, exist_ok=True)
            free = shutil.disk_usage(where).free
            if free < NEED_FREE:
                raise BuildError('Pouco espaço em %s: %.1f GB livres, são precisos 4 GB.' % (os.path.splitdrive(where)[0], free / (1 << 30)))

    def do_mudancas(self):
        gen = core.home('gen-' + GAME)
        self.fresh = not os.path.isfile(os.path.join(gen, '.done'))
        if self.fresh:
            self.log('Código do jogo: ainda não traduzido (build completo)')
            return
        n = len(self.pending(core._objects(self.TARGET, GAME)))
        self.log('Código do jogo: já traduzido; %d arquivo(s) a compilar' % n)

    def do_preparar(self):
        tools = ('emit.py', 'vurecomp.py', 'vunative.py', 'vuwords.py')      # (o que prepare_game.py chama, juntos: cada um avisa quando termina)
        done = []

        def line(l):
            if l[:1] == '>':
                done.append(l)
                self.emit('progress', (min(len(done), len(tools)), len(tools)))
                self.log('tradutor: ' + next((t for t in tools if t in l), l[2:80]))
        code, out = self.run(core.PY + [os.path.join(core.SRC, 'thor', 'prepare_game.py'), self.iso], line)
        if code:
            m = re.findall(r'Error: (.*)', out)
            raise BuildError('A tradução do jogo falhou' + (': ' + m[-1] if m else '.'), out)
        gen = core.home('gen-' + GAME)
        found = set()      # (cada gancho: a funcao do jogo renomeada, para a nossa a envolver)
        for f in os.listdir(gen):
            if re.match(r'code_\d+\.c$', f):
                with open(os.path.join(gen, f), encoding='utf-8') as h:
                    t = h.read()
                found.update(k for k in HOOKS if '\nvoid __real_' + k + '(' in t)
                if 'IW ONLINE' in t:
                    raise BuildError('O código gerado ainda tem o patch antigo do menu (%s). Use Configurações > Limpar cache.' % f)
        if found != set(HOOKS):
            raise BuildError('Ganchos do menu ONLINE ausentes no código gerado: ' + ', '.join(sorted(set(HOOKS) - found)))
        self.log('Ganchos conferidos: ' + ', '.join(HOOKS))

    # o que cada .c inclui, para recompilar quando um .h muda (o conversor so olha o proprio .c)
    def newest(self, path, dirs, memo):
        if path in memo:
            return memo[path]
        memo[path] = 0
        try:
            t = os.path.getmtime(path)
            with open(path, encoding='utf-8', errors='replace') as f:
                names = re.findall(r'^\s*#\s*include\s+"([^"]+)"', f.read(), re.M)
        except OSError:
            return 0
        for n in names:
            for d in [os.path.dirname(path)] + dirs:
                p = os.path.normpath(os.path.join(d, n))
                if os.path.isfile(p):
                    t = max(t, self.newest(p, dirs, memo))
                    break
        memo[path] = t
        return t

    def pending(self, jobs):
        todo, memo = [], {}
        for cmd, obj in jobs:
            src = cmd[-3]
            dirs = [a[2:] for a in cmd if a.startswith('-I')]
            try:
                with open(obj + '.cmd', encoding='utf-8') as f:
                    same = f.read() == '\n'.join(cmd)
                if same and os.path.getmtime(obj) >= self.newest(src, dirs, memo):
                    continue
            except OSError:
                pass
            todo.append((cmd, obj))
        return todo

    def do_compilar(self):
        self.jobs = core._objects(self.TARGET, GAME)
        todo = self.pending(self.jobs)
        total = len(todo)
        self.log('%d de %d arquivos a compilar' % (total, len(self.jobs)))
        self.result['compiled'] = total
        if not total:
            return
        self.emit('progress', (0, total))

        def one(job):
            cmd, obj = job
            if os.path.exists(obj + '.cmd'):
                os.remove(obj + '.cmd')
            code, out = self.run(cmd)
            if code:
                raise BuildError('Não compilou: ' + os.path.basename(cmd[-3]), ' '.join(cmd) + '\n\n' + out)
            with open(obj + '.cmd', 'w', encoding='utf-8') as f:
                f.write('\n'.join(cmd))
            return os.path.basename(cmd[-3])
        workers = max(1, int(os.environ.get('IW_JOBS', 0)) or (os.cpu_count() or 2) - 1)
        with ThreadPoolExecutor(workers) as pool:
            futures = [pool.submit(one, j) for j in todo]
            try:
                for n, f in enumerate(as_completed(futures), 1):
                    self.log('[%d/%d] %s' % (n, total, f.result()))
                    self.emit('progress', (n, total))
            except BaseException:
                for f in futures:
                    f.cancel()
                raise

    def do_ligar(self):
        self.new = core.home('obj', 'win-' + GAME, 'novo.exe')
        if os.path.exists(self.new):
            os.remove(self.new)
        libs = [core.kit('win', 'lib', n) for n in ('libSDL3.dll.a', 'libEGL.lib', 'libGLESv2.lib')]
        rsp = self.new + '.rsp'
        with open(rsp, 'w', encoding='utf-8', newline='\n') as f:
            for item in ['-o', self.new] + [o for _, o in self.jobs] + libs + ['-lwinmm', '-luser32', '-lgdi32', '-lws2_32', '-lwinhttp', '-lcrypt32',
                                                                             '-Wl,--subsystem,windows', '-s']:
                f.write('"%s"\n' % item.replace('\\', '/'))
        code, out = self.run([core.zig(), 'cc', '-target', 'x86_64-windows-gnu', '-mcpu=x86_64_v2',
                              '-L' + core.kit('win', 'lib').replace('\\', '/'), '@' + rsp.replace('\\', '/')])
        if code or not os.path.isfile(self.new):
            m = re.findall(r'undefined symbol: (\S+)', out)
            raise BuildError('A ligação falhou' + (': falta ' + ', '.join(sorted(set(m))[:4]) if m else '.'), out)
        self.log('Executável ligado: %.1f MB' % (os.path.getsize(self.new) / (1 << 20)))

    def do_validar(self):
        with open(self.new, 'rb') as f:
            d = f.read()
        pe = struct.unpack_from('<I', d, 0x3c)[0] if d[:2] == b'MZ' else 0
        if not pe or d[pe:pe + 4] != b'PE\0\0' or struct.unpack_from('<H', d, pe + 4)[0] != 0x8664:
            raise BuildError('O arquivo gerado não é um executável de Windows 64 bits.')
        sections, opt = struct.unpack_from('<H', d, pe + 6)[0], struct.unpack_from('<H', d, pe + 20)[0]
        for i in range(sections):
            at = pe + 24 + opt + 40 * i
            size, off = struct.unpack_from('<II', d, at + 16)
            if off + size > len(d):
                raise BuildError('O executável gerado está incompleto.')
        for mark, what in ((MARK, 'o modo ONLINE'), (b'QUICK MATCH', 'o submenu ONLINE'), (b'libGLESv2.dll', 'o vídeo'), (b'SDL3.dll', 'a SDL3')):
            if mark not in d:
                raise BuildError('O executável gerado não tem ' + what + '.')
        self.log('PE x64 íntegro, com o modo ONLINE, o submenu, SDL3 e GLES')

    def do_instalar(self):
        self.check()
        self.safe_to_cancel = False          # (segundos; parar no meio deixaria a pasta pela metade)
        exe, old = os.path.join(self.out, EXE_NAME), os.path.join(self.out, 'anterior')
        kit = core.kit('win')
        for name in os.listdir(kit):
            if name.lower().endswith('.dll'):
                to = os.path.join(self.out, name)
                if not os.path.exists(to) or os.path.getsize(to) != os.path.getsize(os.path.join(kit, name)):
                    shutil.copy2(os.path.join(kit, name), to)
        core._disc(self.iso, os.path.join(self.out, 'disc.iso'))
        tmp = exe + '.novo'
        shutil.copy2(self.new, tmp)
        try:
            if os.path.isfile(exe):
                os.makedirs(old, exist_ok=True)
                shutil.copy2(exe, os.path.join(old, EXE_NAME))
                self.log('Executável anterior guardado em "anterior"')
            os.replace(tmp, exe)
        except PermissionError as e:
            os.remove(tmp)
            raise BuildError('O jogo está aberto. Feche-o e compile de novo.', repr(e)) from e
        for leftover in ('build_mode.txt', 'netplay.ok', 'link.rsp'):      # (dos launchers anteriores)
            if os.path.exists(os.path.join(self.out, leftover)):
                os.remove(os.path.join(self.out, leftover))
        self.log('Instalado: ' + exe)


class BuildApk(Build):
    """O mesmo jogo para celular (Android): um .apk, so para quem tem o disco. A nossa parte (o runtime e os botoes) ja vem
    compilada em kit/android, por Conversor/kit/src/thor/android/android_kit.py: aqui so se compila o codigo do jogo."""
    TARGET = 'android'
    STAGES = STAGES[:3] + (('compilar', 'Compilar o jogo para Android'), ('ligar', 'Ligar a biblioteca do jogo'),
                           ('validar', 'Validar a biblioteca'), ('instalar', 'Montar e assinar o .apk'))

    def do_verificar(self):
        super().do_verificar()
        missing = [n for n in (GAME + '.apk', 'lib%s.a' % GAME, os.path.join('lib', 'libc.so')) if not os.path.isfile(core.kit('android', n))]
        if missing:
            raise BuildError('Faltam arquivos do kit Android:\n' + '\n'.join(missing))

    def do_ligar(self):
        self.new = core.home('obj', 'android-' + GAME, 'libinfinite-world.so')
        try:
            core._link('android', GAME, [o for _, o in self.jobs], self.new)
        except Exception as e:
            m = re.findall(r'undefined symbol: (\S+)', str(e))
            raise BuildError('A ligação falhou' + (': falta ' + ', '.join(sorted(set(m))[:4]) if m else '.'), str(e)) from e
        self.log('Biblioteca ligada: %.1f MB' % (os.path.getsize(self.new) / (1 << 20)))

    def do_validar(self):
        with open(self.new, 'rb') as f:
            d = f.read()
        if d[:5] != b'\x7fELF\2' or struct.unpack_from('<H', d, 18)[0] != 183:
            raise BuildError('O arquivo gerado não é uma biblioteca de Android 64 bits.')
        if MARK not in d:
            raise BuildError('A biblioteca gerada não tem o modo ONLINE.')
        self.log('ELF arm64 íntegro, com o modo ONLINE')

    def do_instalar(self):
        self.check()
        self.safe_to_cancel = False
        out = os.path.join(self.out, APK_NAME)
        core.apk.make(core.kit('android', GAME + '.apk'), {'lib/arm64-v8a/libinfinite-world.so': self.new}, out, core.apk.load_key(core.home('key.json')))
        self.result['exe'] = out
        self.log('Pronto: %s (%.1f MB)' % (out, os.path.getsize(out) / (1 << 20)))


def ready(out=OUT):
    return os.path.isfile(os.path.join(out, EXE_NAME)) and os.path.isfile(os.path.join(out, 'disc.iso'))


def clear_cache():
    """O codigo traduzido e os objetos; o proximo build e completo. O jogo pronto fica."""
    for d in (core.home('gen-' + GAME), core.home('obj', 'win-' + GAME), core.home('obj', 'android-' + GAME)):
        shutil.rmtree(d, ignore_errors=True)
