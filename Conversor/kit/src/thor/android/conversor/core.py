"""O core do conversor (converter/core.py de aynthor-recomps, AGPL-3.0), so com a parte de Android e para rodar no proprio
celular: e o que builder.py usa. As pastas e os programas vem do app, pelas variaveis IW_*."""
import os
import subprocess
import sys

import apk

KIT = os.environ['IW_KIT']
SRC = os.path.join(KIT, 'src')
PY = [os.environ.get('IW_PY') or sys.executable]
QUIET = {}
FLAGS = '-O2 -fno-strict-aliasing -fwrapv -ffp-contract=off -w -std=gnu11 -DIW_GSREF -DIW_SP_RAW -DIW_NO_PC_DEBUG -DIW_THOR'.split()
LIBS = 'EGL GLESv2 aaudio android log m dl c'.split()


class Problem(Exception):
    """something to tell the player"""


def kit(*p):
    return os.path.join(KIT, *p)


def home(*p):
    d = os.environ['IW_WORK']
    os.makedirs(d, exist_ok=True)
    return os.path.join(d, *p)


def zig():
    return os.environ['IW_ZIG']


def _env():
    return dict(os.environ, IW_GEN=home(), PYTHONUTF8='1', PYTHONDONTWRITEBYTECODE='1', ZIG_GLOBAL_CACHE_DIR=home('zig'), ZIG_LOCAL_CACHE_DIR=home('zig'))


def _objects(target, game):
    gen, obj, lib = home('gen-' + game), home('obj', target + '-' + game), kit('zig', 'lib')
    os.makedirs(obj, exist_ok=True)
    with open(os.path.join(gen, 'wrapped.txt')) as f:
        wrap = ['-D__wrap_F_%s=F_%s' % (w, w) for w in f.read().split(';')]
    cc = [zig(), 'clang', '--target=aarch64-linux-android28', '-fPIC', '-mno-outline-atomics', '-nostdinc', '-isystem', os.path.join(lib, 'include'),
          '-isystem', os.path.join(lib, 'libc', 'include', 'aarch64-linux-musl'), '-isystem', os.path.join(lib, 'libc', 'include', 'generic-musl')]
    cc += FLAGS + wrap + ['-I' + i for i in (kit('src', 'runtime'), kit('src', 'runtime', 'gsref'), gen, kit('src', 'thor'))]
    jobs = []
    for f in sorted(os.listdir(gen)):
        if f.endswith('.c'):
            o = os.path.join(obj, f + '.o')
            jobs.append((cc + ['-c', os.path.join(gen, f), '-o', o], o))
    return jobs


def _link(target, game, objs, out):
    k = kit('android')
    args = ['-shared', '-soname=libinfinite-world.so', '-z', 'max-page-size=16384', '-z', 'now', '--build-id=none', '--no-undefined', '--eh-frame-hdr',
            '--gc-sections', '--strip-all', '-m', 'aarch64linux', '-o', out, os.path.join(k, 'lib', 'crtbegin_so.o'),
            '--whole-archive', os.path.join(k, 'lib%s.a' % game), '--no-whole-archive', *objs,
            *[os.path.join(k, 'lib', 'lib%s.so' % n) for n in LIBS], os.path.join(k, 'lib', 'builtins.a'), os.path.join(k, 'lib', 'crtend_so.o')]
    with open(out + '.rsp', 'w', encoding='utf-8') as f:
        f.write('\n'.join('"%s"' % a for a in args))
    r = subprocess.run([zig(), 'ld.lld', '@' + out + '.rsp'], cwd=SRC, env=_env(), stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if r.returncode:
        raise Problem(r.stdout.decode('utf-8', 'replace')[-3000:] or 'ld.lld: %d' % r.returncode)
