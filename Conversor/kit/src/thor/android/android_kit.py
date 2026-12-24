"""Faz a nossa parte do app Android, sem NDK nem SDK: kit/android/infinite-world.apk (Java e manifesto) e
libinfinite-world.a (o runtime em C, sem nada do jogo). Quem compila o jogo pelo launcher so usa o resultado.
  python android_kit.py R8.jar JAVA_HOME     (R8: dl.google.com/dl/android/maven2/com/android/tools/r8)
"""
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import zipfile
from concurrent.futures import ThreadPoolExecutor

SRC = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
KIT = os.path.dirname(SRC)
OUT = os.path.join(KIT, 'android')
APP = os.path.join(SRC, 'thor', 'android')
PACKAGE, LABEL = 'io.github.metalzinhooo.infiniteworld', 'Infinite World Online'
ZIG = os.path.join(KIT, 'zig', 'zig.exe' if os.name == 'nt' else 'zig')
FLAGS = '-O2 -fno-strict-aliasing -fwrapv -ffp-contract=off -w -std=gnu11 -DIW_GSREF -DIW_SP_RAW -DIW_NO_PC_DEBUG -DIW_THOR -DNDEBUG'.split()
NOT_OURS = ('gpu_none.c', 'calltrace.c')


def run(*cmd, cwd=None):
    r = subprocess.run(cmd, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if r.returncode:
        sys.exit('%s\n%s' % (' '.join(cmd)[:600], r.stdout.decode('utf-8', 'replace')[-6000:]))
    return r.stdout.decode('utf-8', 'replace')


def runtime(java_home, gen, work):
    lib = os.path.join(KIT, 'zig', 'lib')
    jni = os.path.join(work, 'jni')
    os.makedirs(jni)
    shutil.copy(os.path.join(java_home, 'include', 'jni.h'), jni)
    cc = [ZIG, 'clang', '--target=aarch64-linux-android28', '-fPIC', '-mno-outline-atomics', '-nostdinc', '-isystem', os.path.join(lib, 'include'),
          '-isystem', os.path.join(lib, 'libc', 'include', 'aarch64-linux-musl'), '-isystem', os.path.join(lib, 'libc', 'include', 'generic-musl'),
          '-include', os.path.join(APP, 'include', 'compat.h')] + FLAGS
    with open(os.path.join(gen, 'wrapped.txt')) as f:
        cc += ['-D__wrap_F_%s=F_%s' % (w, w) for w in f.read().split(';')]
    for d in (os.path.join(APP, 'include'), jni, os.path.join(SRC, 'runtime'), os.path.join(SRC, 'runtime', 'gsref'), gen, os.path.join(SRC, 'thor'), os.path.join(KIT, 'include')):
        cc.append('-I' + d)
    files = [os.path.join(SRC, d, f) for d in ('runtime', 'runtime/gsref', 'runtime/gpu') for f in sorted(os.listdir(os.path.join(SRC, d)))
             if f.endswith('.c') and f not in NOT_OURS]
    files += [os.path.join(SRC, 'thor', f) for f in ('plat_common.c', 'panel.c', 'buttons.c', 'art.c', 'app_android.c', 'font.S')]

    def one(f):
        o = os.path.join(work, os.path.basename(f) + '.o')
        if f.endswith('.S'):
            run(ZIG, 'clang', '--target=aarch64-linux-android28', '-c', f, '-o', o, cwd=os.path.dirname(f))
        else:
            run(*cc, '-c', f, '-o', o)
        return o
    with ThreadPoolExecutor(os.cpu_count()) as pool:
        objs = list(pool.map(one, files))
    a = os.path.join(work, 'lib.a')
    run(ZIG, 'ar', 'rcs', a, *objs)
    shutil.copyfile(a, os.path.join(OUT, 'libinfinite-world.a'))


def dex(r8, java_home, work, more=None):
    """more: another app's folder, with java/ and stubs.txt besides ours"""
    exe = '.exe' if os.name == 'nt' else ''
    javac, java = (os.path.join(java_home, 'bin', n + exe) for n in ('javac', 'java'))
    stubs, sc, cls = (os.path.join(work, n) for n in ('stubs', 'stubc', 'classes'))
    for d in (sc, cls):
        os.makedirs(d)
    files, homes = {}, [APP] + ([more] if more else [])
    for home in homes:
        with open(os.path.join(home, 'stubs.txt'), encoding='utf-8') as f:
            lines = f.readlines()
        for l in lines:
            if l[0] == '#' or '|' not in l:
                continue
            package, body = (x.strip() for x in l.split(' | ', 1))
            name = re.search(r'\b(?:class|interface)\s+(\w+)', body).group(1)
            p = os.path.join(stubs, *package.split('.'), name + '.java')
            os.makedirs(os.path.dirname(p), exist_ok=True)
            with open(p, 'w', encoding='utf-8') as h:
                h.write('package %s;\n%s\n' % (package, body))
            files[p] = 1
    run(javac, '--release', '8', '-nowarn', '-d', sc, *files)
    own = [os.path.join(d, f) for home in homes for d, _, fs in os.walk(os.path.join(home, 'java')) for f in fs]
    run(javac, '--release', '8', '-Xlint:-options', '-encoding', 'UTF-8', '-cp', sc, '-d', cls, *own)
    jar = os.path.join(work, 'stubs.jar')
    with zipfile.ZipFile(jar, 'w') as z:
        for d, _, fs in os.walk(sc):
            for f in fs:
                z.write(os.path.join(d, f), os.path.relpath(os.path.join(d, f), sc).replace(os.sep, '/'))
    run(java, '-cp', r8, 'com.android.tools.r8.D8', '--release', '--min-api', '28', '--lib', jar, '--output', work,
        *[os.path.join(d, f) for d, _, fs in os.walk(cls) for f in fs])
    with open(os.path.join(work, 'classes.dex'), 'rb') as f:
        return f.read()


# ---- AndroidManifest.xml, no formato binario que o Android le
ATTR = {'theme': 0x1010000, 'label': 0x1010001, 'icon': 0x1010002, 'name': 0x1010003, 'hasCode': 0x101000c, 'debuggable': 0x101000f, 'exported': 0x1010010, 'authorities': 0x1010018, 'grantUriPermissions': 0x101001b, 'launchMode': 0x101001d,
        'screenOrientation': 0x101001e, 'configChanges': 0x101001f, 'minSdkVersion': 0x101020c, 'versionCode': 0x101021b, 'versionName': 0x101021c, 'targetSdkVersion': 0x1010270,
        'allowBackup': 0x1010280, 'glEsVersion': 0x1010281, 'required': 0x101028e, 'isGame': 0x10103f4, 'extractNativeLibs': 0x10104ea, 'appCategory': 0x1010545}
NS = 'http://schemas.android.com/apk/res/android'


def number(version):
    return sum(int(n) * w for n, w in zip(version.split('.'), (10000, 100, 1)))


def manifest(version):
    ref, hexa = (lambda v: (1, v)), (lambda v: (0x11, v))
    def perm(n):
        return ('uses-permission', {'name': 'android.permission.' + n}, [])
    tree = ('manifest', {'versionCode': number(version), 'versionName': version, '_package': PACKAGE}, [
        ('uses-sdk', {'minSdkVersion': 28, 'targetSdkVersion': 33}, []),
        perm('INTERNET'), perm('ACCESS_NETWORK_STATE'),
        ('uses-feature', {'glEsVersion': hexa(0x20000), 'required': True}, []),
        ('uses-feature', {'name': 'android.hardware.touchscreen', 'required': False}, []),
        ('application', {'theme': ref(0x1030007), 'label': LABEL, 'icon': ref(0x7f010000), 'hasCode': True, 'allowBackup': False, 'isGame': True, 'appCategory': 0}, [
            ('activity', {'name': PACKAGE + '.MainActivity', 'exported': True, 'launchMode': 2, 'screenOrientation': 6, 'configChanges': hexa(0x40003ffc)}, [
                ('intent-filter', {}, [('action', {'name': 'android.intent.action.MAIN'}, []), ('category', {'name': 'android.intent.category.LAUNCHER'}, [])])])])])
    return encode(tree)


def encode(tree):
    pool = sorted(ATTR, key=ATTR.get)         # (os nomes com numero primeiro, na ordem dos numeros)
    ids = [ATTR[n] for n in pool]

    def s(t):
        if t not in pool:
            pool.append(t)
        return pool.index(t)
    body = []

    def chunk(kind, data, head=16):
        return struct.pack('<HHI', kind, head, 8 + len(data)) + data

    def node(n):
        name, attrs, kids = n
        out = []
        for k, v in sorted(attrs.items(), key=lambda kv: ATTR.get(kv[0], 1 << 40)):
            raw = -1
            if isinstance(v, bool):
                ty, val = 0x12, 0xffffffff if v else 0
            elif isinstance(v, int):
                ty, val = 0x10, v
            elif isinstance(v, tuple):
                ty, val = v
            else:
                raw = s(v)
                ty, val = 3, raw
            out.append(struct.pack('<iiiHBBI', s(NS) if k[0] != '_' else -1, s(k.lstrip('_')), raw, 8, 0, ty, val))
        body.append(chunk(0x102, struct.pack('<iiiiHHHHHH', 1, -1, -1, s(name), 20, 20, len(out), 0, 0, 0) + b''.join(out)))
        for k in kids:
            node(k)
        body.append(chunk(0x103, struct.pack('<iiii', 1, -1, -1, s(name))))
    node(tree)
    ns = struct.pack('<iiii', 1, -1, s('android'), s(NS))
    body = [chunk(0x100, ns)] + body + [chunk(0x101, ns)]
    texts = [struct.pack('<H', len(t)) + t.encode('utf-16le') + b'\0\0' for t in pool]
    at, offs = 0, []
    for t in texts:
        offs.append(at)
        at += len(t)
    blob = b''.join(texts)
    blob += b'\0' * (-len(blob) % 4)
    start = 28 + 4 * len(pool)
    sp = struct.pack('<HHIIIIII', 1, 28, start + len(blob), len(pool), 0, 0, start, 0) + struct.pack('<%dI' % len(offs), *offs) + blob
    res = struct.pack('<HHI', 0x180, 8, 8 + 4 * len(ids)) + struct.pack('<%dI' % len(ids), *ids)
    all_ = sp + res + b''.join(body)
    return struct.pack('<HHI', 3, 8, 8 + len(all_)) + all_


def our_version():
    with open(os.path.join(os.path.dirname(os.path.dirname(KIT)), 'launcher.py'), encoding='utf-8') as f:
        return re.search(r"^VERSION = '([\d.]+)'", f.read(), re.M).group(1)


def main():
    r8, java_home = (os.path.abspath(p) for p in sys.argv[1:3])
    sys.path.insert(0, os.path.dirname(os.path.dirname(KIT)))
    gen = os.environ.get('IW_GEN') or os.path.join(os.environ.get('LOCALAPPDATA', ''), 'aynthor-recomps', 'converter', 'gen-infinite-world')
    version = our_version()
    work = tempfile.mkdtemp(prefix='iwandroid')
    try:
        runtime(java_home, gen, work)
        code = dex(r8, java_home, work)
        base = os.path.join(OUT, 'infinite-world.apk')
        with zipfile.ZipFile(base) as z:
            keep = [(i, z.read(i)) for i in z.infolist() if i.filename.startswith('res')]
        with zipfile.ZipFile(base + '.new', 'w', zipfile.ZIP_DEFLATED) as z:
            z.writestr('AndroidManifest.xml', manifest(version))
            z.writestr('classes.dex', code)
            for i, d in keep:
                z.writestr(i, d, compress_type=i.compress_type)
        os.replace(base + '.new', base)
    finally:
        shutil.rmtree(work, ignore_errors=True)
    print('pronto: %s (%s)' % (OUT, version))


if __name__ == '__main__':
    main()
