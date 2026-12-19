#!/usr/bin/env python3
"""Where the USA game's things are in another release of it (Budokai 4, a mod of the European one).
   retarget.py <usa elf> <align.py's map> <other elf> <out.map>
The runtime is written with the USA executable's addresses. Instructions that are the same in both executables name the
same thing: each pair's address (lui + addiu / load / store) and gp offset gives where that thing is. Written for the
addresses the sources use:  "usa other" a line (hexadecimal), and "gp usa other" for the offsets from gp (decimal)."""
import bisect, glob, os, re, struct, sys
from collections import Counter, defaultdict
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))

def load(p):
    b = open(p, 'rb').read()
    ph, = struct.unpack_from('<I', b, 28)
    _, off, va, _, fs = struct.unpack_from('<5I', b, ph)
    assert va == 0x100000
    return struct.unpack_from('<%dI' % (fs // 4), b, off)

def s16(w):
    return (w & 0xFFFF) - ((w & 0x8000) << 1)

def step(hi, w):
    """the address this instruction makes, or ('gp', offset); hi: what each register's lui put there"""
    op, rs, rt = w >> 26, w >> 21 & 31, w >> 16 & 31
    if op == 15:
        hi[rt] = (w & 0xFFFF) << 16
        return None
    out = None
    if op == 9 or 32 <= op <= 63 or op in (26, 27, 30, 31):
        if rs == 28:
            out = ('gp', s16(w))
        elif rs in hi:
            out = hi[rs] + s16(w)
    if op == 13 and rs in hi:
        out = hi[rs] | w & 0xFFFF
    if op in (9, 13):
        hi.pop(rt, None) if rt != rs else None
        if rs in hi and out is not None and out != ('gp', s16(w)):
            hi[rt] = out
    elif op == 0 or 32 <= op < 40:
        d = w >> 11 & 31 if op == 0 else rt
        if op == 0 and w & 63 in (33, 45) and d != 0:      # addu: the base of an array, plus its index
            a, b = hi.get(rs), hi.get(rt)
            v = a if a is not None else b
            hi.pop(d, None)
            if v is not None:
                hi[d] = v
        elif d not in (rs,) or op != 0:
            hi.pop(d, None)
    return out

def main():
    u, o = load(sys.argv[1]), load(sys.argv[3])
    runs = [(int(a, 16), int(b, 16), int(d)) for a, b, d in (l.split() for l in open(sys.argv[2]))]
    votes, gp = defaultdict(Counter), defaultdict(Counter)
    text_end = 0x382000
    for a, b, d in runs:
        if a >= text_end:
            continue
        hu, ho = {}, {}
        for pc in range(a, min(b, text_end), 4):
            wu, wo = u[(pc - 0x100000) >> 2], o[(pc + d - 0x100000) >> 2]
            x, y = step(hu, wu), step(ho, wo)
            if x is None or y is None or isinstance(x, tuple) != isinstance(y, tuple):
                continue
            if isinstance(x, tuple):
                gp[x[1]][y[1]] += 1
            elif 0x100000 <= x < 0x2000000:
                votes[x][y] += 1
            if wu == 0x03e00008:
                hu, ho = {}, {}
    starts = [r[0] for r in runs]
    def code(x):
        k = bisect.bisect_right(starts, x) - 1
        if k >= 0 and runs[k][0] <= x < runs[k][1]:
            return x + runs[k][2]
        # between two runs of the same shift
        if 0 <= k < len(runs) - 1 and runs[k][2] == runs[k + 1][2]:
            return x + runs[k][2]
        return None
    known = sorted(votes)
    def best(x):
        c = votes[x].most_common(1)[0]
        return c[0]
    def data(x):
        if x in votes:
            c = votes[x].most_common(2)
            if len(c) == 1 or c[0][1] > c[1][1]:
                return c[0][0], 'named %d' % c[0][1]
        k = bisect.bisect_left(known, x)
        lo = [known[i] for i in range(max(0, k - 4), k)]
        hi = [known[i] for i in range(k, min(len(known), k + 4))]
        sl, sh = Counter(best(i) - i for i in lo), Counter(best(i) - i for i in hi)
        a, b = sl.most_common(1), sh.most_common(1)
        if a and b and a[0][0] == b[0][0]:
            return x + a[0][0], 'between (%x-%x)' % (lo[-1], hi[0])
        if x < 0x49be00 and code(x):
            return code(x), 'data run'
        return None, 'lost: %s %s' % (a and '%x' % a[0][0], b and '%x' % b[0][0])
    src = {}
    for pat in ('runtime/*.c', 'runtime/*.h', 'runtime/gpu/*', 'runtime/gsref/*', 'thor/*.c', 'thor/*.h'):
        for f in glob.glob(os.path.join(ROOT, pat)):
            t = re.sub(r'/\*.*?\*/|//[^\n]*', '', open(f, errors='replace').read(), flags=re.S)
            for m in re.finditer(r'\b0x([0-9a-fA-F]{6})(?=[uUlL]*\b)|F_00([0-9a-f]{6})', t):
                src.setdefault(int(m.group(1) or m.group(2), 16), set()).add(os.path.basename(f))
    for l in open(os.path.join(ROOT, 'config/hle.txt')):
        m = re.match(r'(?:site )?00([0-9a-f]{6}) ', l)
        if m:
            src.setdefault(int(m.group(1), 16), set()).add('hle.txt')
    out, report = [], []
    for x in sorted(src):
        if not 0x100000 <= x < 0x5dd000:
            continue
        y, why = (code(x), 'code') if x < text_end else data(x)
        report.append((x, y, why, src[x]))
        if y:
            out.append('%06x %06x' % (x, y))
    for x in sorted(gp):
        y = gp[x].most_common(1)[0][0]
        if y != x:
            report.append((x, y, 'gp %r' % dict(gp[x].most_common(3)), {'gp'}))
        out.append('gp %d %d' % (x, y))
    open(sys.argv[4], 'w').write('\n'.join(out) + '\n')
    for x, y, why, f in report:
        if '-v' in sys.argv or y is None or 'lost' in why:
            print('%x -> %s  %s  %s' % (x, y if y is None or x < 0 else '%x' % y, why, ' '.join(sorted(f))[:60]))

main()
