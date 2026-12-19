#!/usr/bin/env python3
"""A mod's own code: what its executable jumps to outside the game's code (the mod's routines, put in its data).
   mod.py <elf> <funcs.csv> <text end hex> <out.csv>   the function list with the mod's routines added"""
import csv, os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'iwrecomp'))
from r5900 import decode

def main():
    elf = open(sys.argv[1], 'rb').read()
    ph, = struct.unpack_from('<I', elf, 28)
    off, fs = struct.unpack_from('<I', elf, ph + 4)[0], struct.unpack_from('<I', elf, ph + 16)[0]
    end, text_end = 0x100000 + fs, int(sys.argv[3], 16)
    W = struct.unpack_from('<%dI' % (fs // 4), elf, off)
    word = lambda a: W[(a - 0x100000) >> 2]
    rows = [r for r in csv.DictReader(open(sys.argv[2])) if int(r['Start'], 16) < text_end]
    out_of = lambda t: text_end <= t < end and not t & 3
    found = {}                           # start -> end
    work = []
    def code_word(t):
        return decode(word(t), t).kind != 'unknown' and word(t) != 0
    hi = {}
    for a in range(0x100000, text_end, 4):
        i = decode(word(a), a)
        if i.kind in ('call', 'jump') and out_of(i.target):
            work.append(i.target)
    calls = set(work)
    # pointers to routines: a word anywhere in the data that points at a prologue right after the end of another routine,
    # or lui / addiu pairs, are only believed inside the area the calls above show
    def flow(s):
        """(end, what it jumps and calls to outside)"""
        seen, todo, away, top = set(), [s], set(), s
        while todo:
            a = todo.pop()
            while a not in seen and out_of(a):
                seen.add(a)
                i = decode(word(a), a)
                top = max(top, a + 8 if i.kind in ('jr', 'jump', 'branch', 'call', 'jalr') else a + 4)
                if i.kind == 'unknown':
                    break
                if i.kind == 'branch':
                    todo.append(i.branch_target)
                elif i.kind == 'call':
                    away.add(i.target)
                elif i.kind == 'jump':
                    seen.add(a + 4)
                    if s <= i.target < s + 0x400 and (i.target in seen or i.target < top):
                        todo.append(i.target)
                    else:
                        away.add(i.target)
                    break
                elif i.kind == 'jr':
                    seen.add(a + 4)
                    break
                a += 4
        return top, away
    while work:
        s = work.pop()
        if s in found or not out_of(s):
            continue
        found[s], away = flow(s)
        work += [t for t in away if out_of(t)]
        if not work:
            lo, hi_ = min(found) & ~0xFF, max(found.values()) + 0x400
            have = lambda t: any(a <= t < b for a, b in found.items())
            for a in range(0x100000, end, 4):
                v = word(a)
                if lo <= v < hi_ and not v & 3 and not have(v) and v >> 16 and decode(word(v), v).op == 'addiu' and word(v) >> 16 == 0x27bd:
                    work.append(v)
            regs = {}
            for a in list(range(0x100000, text_end, 4)) + [x for s_, e_ in list(found.items()) for x in range(s_, e_, 4)]:
                w = word(a)
                op = w >> 26
                if op == 15:
                    regs[w >> 16 & 31] = (w & 0xFFFF) << 16
                elif op == 9 and (w >> 21 & 31) in regs:
                    v = regs[w >> 21 & 31] + (w & 0xFFFF) - ((w & 0x8000) << 1)
                    if lo <= v < hi_ and not v & 3 and v not in found and word(v) >> 16 == 0x27bd and word(v) & 0x8000:
                        work.append(v)
                elif w == 0x03e00008:
                    regs = {}
    # the mod's code may run through what was padding between the game's functions
    pos, pads = 0x100000, []
    for s, e in sorted((int(r['Start'], 16), int(r['End'], 16)) for r in rows):
        if s > pos:
            pads.append((pos, s))
        pos = max(pos, e)
    for s, e in pads:
        rows.append({'Name': 'pad_%08x' % s, 'Start': '0x%08X' % s, 'End': '0x%08X' % e, 'Size': e - s})
    for s in sorted(found):
        rows.append({'Name': 'mod_%08x' % s, 'Start': '0x%08X' % s, 'End': '0x%08X' % found[s], 'Size': found[s] - s})
    with open(sys.argv[4], 'w', newline='') as f:
        w = csv.DictWriter(f, ['Name', 'Start', 'End', 'Size'])
        w.writeheader()
        w.writerows({k: r[k] for k in ('Name', 'Start', 'End', 'Size')} for r in rows)
    print('%d routines of the mod, %d bytes: %s' % (len(found), sum(b - a for a, b in found.items()), '%x-%x' % (min(found), max(found.values())) if found else ''))

main()
