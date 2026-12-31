#!/usr/bin/env python3
"""Make a game's code from your own disc:  thor/prepare_game.py DISC.iso      (--which DISC.iso: only says which game it is)

1. finds which game the disc is, by its executable: Infinite World (USA) or Budokai 4, a mod of the European one;
2. recompiles the executable to C (gen-GAME/rec) with the port's own tools;
3. copies it to gen-GAME, renaming the game functions the port replaces (CMakeLists.txt), and the port's own sources to
   gen-GAME/src when the game keeps its things at other addresses (config/GAME.map).

--kit: only what needs no disc, for every game (to build the port's own part of them: converter/kit.sh).
IW_GEN: the folder for gen-GAME (this project's, by default)."""
import os, re, struct, subprocess, sys, time
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
OUT = os.environ.get('IW_GEN', ROOT)
PY = [sys.executable] + (['--run'] if getattr(sys, 'frozen', False) else [])   # (--run: the converter, as Python)
GAMES = {   # by the executable's name; text: where its code ends
    'SLUS_218.42': {'id': 'infinite-world', 'name': 'Dragon Ball Z: Infinite World', 'text': '382000',
                    'target': (0x382000, 0x4a35f0, 0x248435f0), 'online': True},   # what emit.py writes in target.h: the code's end, gp, a word to check
    'SLES_444.44': {'id': 'budokai4', 'name': 'Dragon Ball Z: Budokai 4', 'text': '3826f0', 'mod': True,
                    'target': (0x3ba900, 0x4a3df0, 0x24843df0)},
}
WRAPPED = '2383a0 203470 11def8 11dd40 27b450 13b760 1281a0'.split()
ONLINE_WRAPPED = '2c58a0 2c5800 2c64f0 14cff0 1425f0 142710 2ace00 2acf40 2ad260 2acc10 2debd0 20ae70 24f890 24cf10 2c3fa0 13f0f0 13f2b0 2b81f0 1b8210 2c2ac0 208b20 20aee0'.split()   # the main menu's tasks (runtime/online_menu.c) and the menu after a fight (runtime/rematch.c), known in Infinite World only

def stop(msg):
    sys.exit('\nError: ' + msg)

def executable(iso):
    with open(iso, 'rb') as f:
        f.seek(16 * 2048)
        pvd = f.read(2048)
        if pvd[:6] != b'\x01CD001':
            stop('this is not a disc image (.iso) we can read: ' + iso)
        lba, size = struct.unpack_from('<I', pvd, 158)[0], struct.unpack_from('<I', pvd, 166)[0]
        f.seek(lba * 2048)
        d, i, names = f.read(size), 0, []
        while i < len(d):
            n = d[i]
            if n == 0:                      # the rest of the sector is empty
                i = (i // 2048 + 1) * 2048
                continue
            name = d[i + 33:i + 33 + d[i + 32]].decode('latin1').split(';')[0].rstrip('.')
            names.append(name)
            if name.upper() in GAMES:
                f.seek(struct.unpack_from('<I', d, i + 2)[0] * 2048)
                return name.upper(), f.read(struct.unpack_from('<I', d, i + 10)[0])
            i += n
    other = [n for n in names if re.match(r'S[CL][A-Z]{2}_\d{3}\.\d\d$', n.upper())]
    stop('this disc is neither Infinite World (USA, SLUS-21842) nor Budokai 4' + (': ' + other[0] if other else '.'))

QUIET = {'creationflags': 0x08000000} if os.name == 'nt' else {}   # (Windows: no black windows)

def run(*cmd, **env):
    print('>', ' '.join(os.path.relpath(c, ROOT) if os.path.isabs(c) and c.startswith(ROOT) else c for c in cmd), flush=True)
    if subprocess.run(cmd, cwd=ROOT, env=dict(os.environ, **env), **QUIET).returncode:
        stop('the step above failed')

def run_all(*jobs):
    """steps that only read the executable, each with files of its own: all at once (a phone takes minutes in each). A step is told of when it ends"""
    procs = []
    try:
        for cmd, env in jobs:
            procs.append(subprocess.Popen(cmd, cwd=ROOT, env=dict(os.environ, **env), **QUIET))
        left = set(range(len(jobs)))
        while left:
            for i in sorted(left):
                if procs[i].poll() is None:
                    continue
                if procs[i].returncode:
                    stop('a step failed: ' + jobs[i][0][len(PY)])
                left.discard(i)
                print('>', ' '.join(os.path.relpath(c, ROOT) if os.path.isabs(c) and c.startswith(ROOT) else c for c in jobs[i][0]), flush=True)
            time.sleep(.1)
    finally:
        for p in procs:
            if p.poll() is None:
                p.kill()

def write_if_changed(path, text):
    if os.path.exists(path) and open(path, encoding='utf-8').read() == text:
        return
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)

def read(path):
    with open(path, encoding='utf-8') as f:
        return f.read()

class Map:
    """where a game keeps what the sources name by the USA game's addresses"""
    def __init__(self, path):
        self.at, self.gp = {}, {}
        for line in read(path).splitlines() if os.path.exists(path) else ():
            f = line.split('#')[0].split()
            if len(f) == 3:
                self.gp[int(f[1], 16)] = int(f[2], 16)
            elif f:
                self.at[int(f[0], 16)] = int(f[1], 16)
    def num(self, h):
        v = int(h, 16)
        return '%06x' % self.at.get(v, v)
    def source(self, t):
        t = re.sub(r'\b0x([0-9a-fA-F]{6})(?=[uU]?\b)', lambda m: '0x' + self.num(m.group(1)) if int(m.group(1), 16) in self.at else m.group(0), t)
        t = re.sub(r'F_00([0-9a-f]{6})\b', lambda m: 'F_00' + self.num(m.group(1)), t)
        return re.sub(r'GPA\(0x([0-9a-f]{4})u\)', lambda m: 'GPA(0x%xu)' % self.gp.get(int(m.group(1), 16), int(m.group(1), 16)), t)
    def hle(self, t):
        return re.sub(r'^((?:site )?)00([0-9a-f]{6}) ', lambda m: m.group(1) + '00' + self.num(m.group(2)) + ' ', t, flags=re.M)

def sources(game):
    """the port's part of a game: its sources at the game's addresses, its name, the functions it replaces"""
    gen = os.path.join(OUT, 'gen-' + game['id'])
    src = os.path.join(gen, 'src')
    os.makedirs(gen, exist_ok=True)
    amap = Map(os.path.join(ROOT, 'config', game['id'] + '.map'))
    if amap.at:
        for d in ('runtime', 'runtime/gpu', 'runtime/gsref', 'thor'):
            os.makedirs(os.path.join(src, d), exist_ok=True)
            for f in os.listdir(os.path.join(ROOT, d)):
                if f.endswith(('.c', '.h', '.m')) and not f.startswith('.'):
                    write_if_changed(os.path.join(src, d, f), amap.source(read(os.path.join(ROOT, d, f))))
    wrapped = [amap.num(w) for w in WRAPPED] + (ONLINE_WRAPPED if game.get('online') else [])
    write_if_changed(os.path.join(gen, 'wrapped.txt'), ';'.join('00' + w for w in wrapped))
    write_if_changed(os.path.join(gen, 'game.h'), '/* generated by thor/prepare_game.py */\n#define GAME_ID "%s"\n#define GAME_NAME "%s"\n#define GAME_SHORT "%s"\n%s'
                     % (game['id'], game['name'], game['name'].split(': ')[1].upper(), '#define IW_ONLINE_MENU 1\n' if game.get('online') else ''))
    return gen, amap, wrapped

def target_h(boot, game):
    return ('/* generated by tools/iwrecomp/emit.py: the executable this code was made from */\n'
            '#define IW_BOOT_ELF "%s"\n#define IW_TEXT_HI 0x%08xu\n#define IW_GP 0x%08xu\n'
            '#define IW_CHECK_ADDR 0x001001acu\n#define IW_CHECK_WORD 0x%08xu\n#define IW_NTSC %d\n'
            % ((boot,) + game['target'] + (0 if boot.startswith('SLES') else 1,)))

def main():
    args = sys.argv[1:]
    if args == ['--kit']:
        for boot, game in GAMES.items():
            write_if_changed(os.path.join(sources(game)[0], 'target.h'), target_h(boot, game))
        return
    which = args[:1] == ['--which']
    if len(args) != 1 + which or not os.path.isfile(args[-1]):
        stop('usage: thor/prepare_game.py [--which] DISC.iso')
    boot, elf = executable(args[-1])
    game = GAMES[boot]
    if which:
        print(game['id'])
        return
    if elf[:4] != b'\x7fELF':
        stop(boot + ' on this disc is damaged')
    print('This disc is ' + game['name'] + '.', flush=True)
    gen, amap, wrapped = sources(game)
    rec = os.path.join(gen, 'rec')
    os.makedirs(rec, exist_ok=True)
    out, done = os.path.join(gen, boot), os.path.join(gen, '.done')
    made = ''                               # by which version of the tools
    for d, _, names in sorted(os.walk(os.path.join(ROOT, 'tools'))):
        made += ''.join('%s %d\n' % (f, os.path.getsize(os.path.join(d, f))) for f in sorted(names) if f.endswith('.py'))
    made += read(os.path.join(ROOT, 'config', 'hle.txt')) + ' '.join(wrapped) + '\n'
    if os.path.exists(done) and read(done) == made and os.path.exists(out):
        with open(out, 'rb') as f:
            if f.read() == elf:
                print('The game\'s code is ready.')
                return
    if os.path.exists(done):
        os.remove(done)
    with open(out, 'wb') as f:
        f.write(elf)
    funcs, entries, hle = 'iw_funcs_usa.csv', 'config/entries_usa.txt', os.path.join(gen, 'hle.txt')
    write_if_changed(hle, amap.hle(read(os.path.join(ROOT, 'config', 'hle.txt'))))
    text_hi = game['text']
    if game.get('mod'):
        funcs, entries = os.path.join(gen, 'funcs.csv'), os.path.join(gen, 'entries.txt')
        run(*PY, 'tools/port/mod.py', out, 'iw_funcs_full.csv', game['text'], funcs)
        found = subprocess.run([*PY, 'tools/port/fnptrs.py', out, funcs, game['text']], cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, **QUIET)
        if found.returncode:
            stop('the game\'s functions could not be found')
        write_if_changed(entries, read(os.path.join(ROOT, 'config', 'entries.txt')) + found.stdout)
        text_hi = '%x' % max(int(l.split(',')[2], 16) for l in read(funcs).splitlines()[1:])
    run_all(([*PY, 'tools/iwrecomp/emit.py', out, funcs, rec, '--hle', hle, '--files', '96', '--entries', entries, '--boot', boot,
              '--text-end', text_hi, '--merge-tails', '--cs-elide', '--sp-names'], {}),
            ([*PY, 'tools/vu/vurecomp.py', out, os.path.join(rec, 'vu1_rec.c')], {}),
            ([*PY, 'tools/vu/vunative.py', out, os.path.join(rec, 'vu1_native.c')], {'VUSPLIT': '4'}),
            ([*PY, 'tools/vu/vuwords.py', out, os.path.join(rec, 'vu1_words.c')], {}))
    if read(os.path.join(rec, 'target.h')) != target_h(boot, game):
        stop('this version of ' + game['name'] + ' is not one we know')
    found, files = set(), [f for f in os.listdir(rec) if f.endswith(('.c', '.h'))]
    pat = re.compile(r'^(void )F_00(%s)(\(CPU \*restrict c, uint8_t \*restrict m\)\s*\{)' % '|'.join(wrapped), re.M)
    def real(m):
        found.add(m.group(2))
        return m.group(1) + '__real_F_00' + m.group(2) + m.group(3)
    for f in files:
        text = read(os.path.join(rec, f))
        write_if_changed(os.path.join(gen, f), pat.sub(real, text) if f.startswith('code_') else text)
    for f in os.listdir(gen):
        if f.endswith(('.c', '.h')) and f not in files + ['game.h']:
            os.remove(os.path.join(gen, f))
    missing = set(wrapped) - found
    if missing:
        stop('game functions not found in the recompiled code: ' + ', '.join(sorted(missing)))
    write_if_changed(done, made)
    print('The game\'s code is ready.')

if __name__ == '__main__':
    main()
