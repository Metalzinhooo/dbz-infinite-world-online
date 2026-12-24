"""Monta o instalador para Android: um .apk que faz o jogo no proprio celular, do .iso de cada um. Nada do jogo vai nele.
  python montar.py R8.jar JAVA_HOME PYTHON_PREFIX ZIG_DIR CHAVE.json SAIDA.apk
PYTHON_PREFIX: prefix/ do Python para Android de python.org. ZIG_DIR: o zig para Linux aarch64 de ziglang.org. Antes: ../android_kit.py.
CHAVE.json: a assinatura, criada na primeira vez. Guarde-a (sem ela uma versao nova nao instala por cima) e nao publique."""
import glob
import os
import shutil
import sys
import tempfile
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
sys.dont_write_bytecode = True
import android_kit as ak  # noqa: E402
import apk  # noqa: E402

PACKAGE, LABEL = 'io.github.metalzinhooo.instalador', 'Instalador Infinite World'
ROOT = os.path.dirname(os.path.dirname(ak.KIT))
NO_PY = {'test', 'idlelib', 'tkinter', 'ensurepip', 'turtledemo', 'pydoc_data', 'unittest', 'asyncio', 'sqlite3', 'curses', 'dbm', 'xmlrpc', '__pycache__', 'lib2to3', 'site-packages'}
NO_LIB = ('_ssl', '_hashlib', '_sqlite3', '_test', '_ctypes', '_xx', 'xx', '_curses', '_codecs_', '_remote_debugging', '_zstd', '_lzma', '_bz2')


def manifest(version):
    def perm(n):
        return ('uses-permission', {'name': 'android.permission.' + n}, [])
    return ak.encode(('manifest', {'versionCode': ak.number(version), 'versionName': version, '_package': PACKAGE}, [
        ('uses-sdk', {'minSdkVersion': 28, 'targetSdkVersion': 33}, []),
        perm('REQUEST_INSTALL_PACKAGES'), perm('INTERNET'),
        ('queries', {}, [('package', {'name': ak.PACKAGE}, [])]),
        ('uses-feature', {'name': 'android.hardware.touchscreen', 'required': False}, []),
        # extractNativeLibs: o compilador e o Python sao programas, e so rodam da pasta do proprio app
        ('application', {'theme': (1, 0x1030006), 'label': LABEL, 'icon': (1, 0x7f010000), 'hasCode': True, 'allowBackup': False, 'extractNativeLibs': True}, [
            ('activity', {'name': ak.PACKAGE + '.Converter', 'exported': True, 'launchMode': 2, 'configChanges': (0x11, 0x40003ffc)}, [
                ('intent-filter', {}, [('action', {'name': 'android.intent.action.MAIN'}, []), ('category', {'name': 'android.intent.category.LAUNCHER'}, [])])]),
            # o .apk da versao nova, so para o instalador do Android
            ('provider', {'name': ak.PACKAGE + '.Files', 'authorities': PACKAGE + '.arquivos', 'exported': False, 'grantUriPermissions': True}, [])])]))


def python_program(prefix, work):
    """py.c, sem o NDK: a entrada do programa esta nele"""
    o, out = os.path.join(work, 'py.o'), os.path.join(work, 'libpy.so')
    ak.run(ak.ZIG, 'clang', '--target=aarch64-linux-android28', '-O2', '-fPIE', '-ffreestanding', '-mno-outline-atomics', '-c', os.path.join(HERE, 'py.c'), '-o', o)
    lib = [os.path.basename(p) for p in glob.glob(os.path.join(prefix, 'lib', 'libpython3.*.so'))][0]
    ak.run(ak.ZIG, 'ld.lld', '-pie', '-m', 'aarch64linux', '--dynamic-linker', '/system/bin/linker64', '-z', 'max-page-size=16384', '-z', 'now', '--build-id=none', '--eh-frame-hdr',
           '--allow-shlib-undefined', '--strip-all', '-o', out, o, os.path.join(prefix, 'lib', lib), os.path.join(ak.OUT, 'lib', 'libc.so'))
    return out, lib


def pack(prefix, zig, out):
    """o que o app desempacota no celular"""
    files = {n: os.path.join(HERE, n) for n in ('core.py', 'apk.py', 'celular.py')}
    files['builder.py'] = os.path.join(ROOT, 'builder.py')

    def tree(top, base, skip=lambda rel: False):
        for d, ds, fs in os.walk(base):
            ds[:] = [x for x in ds if x not in NO_PY or 'python' not in top]
            for f in fs:
                rel = os.path.relpath(os.path.join(d, f), base).replace(os.sep, '/')
                if not skip(rel) and '__pycache__' not in rel:
                    files[top + rel] = os.path.join(d, f)
    ver = os.path.basename(glob.glob(os.path.join(prefix, 'lib', 'python3.*'))[0])
    tree('python/lib/' + ver + '/', os.path.join(prefix, 'lib', ver), lambda r: r.startswith('config-') or r.startswith('lib-dynload/') and r[12:].startswith(NO_LIB))
    tree('Conversor/kit/src/', ak.SRC, lambda r: r.startswith('thor/android/') or r.endswith('.png'))
    tree('Conversor/kit/android/', ak.OUT)
    for d in ('include', 'libc/include/aarch64-linux-musl', 'libc/include/generic-musl'):
        tree('Conversor/kit/zig/lib/' + d + '/', os.path.join(zig, 'lib', d))
    files['Conversor/kit/zig/LICENSE'] = os.path.join(zig, 'LICENSE')
    for f in files:                      # o lancamento e publico: nada do jogo, nem de ninguem, pode entrar aqui
        assert f.endswith('/thor/font.bin') or not f.lower().endswith(('.iso', '.bin', '.sqlite', '.db', '.exe', '.dll')) and 'SLUS' not in f and 'chave' not in f.lower() and 'key.json' not in f, f
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for n in sorted(files):
            with open(files[n], 'rb') as f:
                z.writestr(zipfile.ZipInfo(n, (2026, 1, 1, 0, 0, 0)), f.read(), zipfile.ZIP_DEFLATED, 9)
    return len(files)


def main():
    r8, java_home, prefix, zig, key, out = (os.path.abspath(p) for p in sys.argv[1:7])
    version = ak.our_version()
    work = tempfile.mkdtemp(prefix='iwinstalador')
    try:
        code = ak.dex(r8, java_home, work, HERE)
        py, lib = python_program(prefix, work)
        kit = os.path.join(work, 'kit.zip')
        n = pack(prefix, zig, kit)
        base = os.path.join(work, 'base.apk')
        with zipfile.ZipFile(os.path.join(ak.OUT, 'infinite-world.apk')) as g, zipfile.ZipFile(base, 'w', zipfile.ZIP_DEFLATED) as z:
            z.writestr('AndroidManifest.xml', manifest(version))
            z.writestr('classes.dex', code)
            for i in g.infolist():       # (o icone)
                if i.filename.startswith('res'):
                    z.writestr(i, g.read(i), compress_type=i.compress_type)
        apk.make(base, {'assets/kit.zip': kit, 'lib/arm64-v8a/' + lib: os.path.join(prefix, 'lib', lib), 'lib/arm64-v8a/libpy.so': py,
                        'lib/arm64-v8a/libzig.so': os.path.join(zig, 'zig')}, out, apk.load_key(key))
    finally:
        shutil.rmtree(work, ignore_errors=True)
    print('pronto: %s (%s), %d arquivos no kit, %.1f MB' % (out, version, n, os.path.getsize(out) / (1 << 20)))


if __name__ == '__main__':
    main()
