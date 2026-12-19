#!/usr/bin/env python3
"""Without the disc: empty stand-ins for the game's code, so that everything else builds (gen-stub/)."""
import os, re, glob
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
fn = set()
for f in glob.glob('runtime/**/*.c', recursive=True):
    s = open(f, errors='replace').read()
    fn |= set(re.findall(r'\b(?:__real_)?F_[0-9a-f]{8}\b', s))
wrapped = {x[7:] for x in fn if x.startswith('__real_')}
os.makedirs('gen-stub', exist_ok=True)
open('gen-stub/target.h', 'w').write('''/* stand-in: no game code (thor/stub_game.py) */
#define IW_STUB_GAME 1
#define IW_BOOT_ELF "SLUS_218.42"
#define IW_TEXT_HI 0x00382000u
#define IW_GP 0x004b0000u
#define IW_CHECK_ADDR 0x001001acu
#define IW_CHECK_WORD 0u
#define IW_NTSC 1
''')
open('gen-stub/game.h', 'w').write('#define GAME_ID "infinite-world"\n#define GAME_NAME "Dragon Ball Z: Infinite World"\n#define GAME_SHORT "INFINITE WORLD"\n')
o = ['#include "iwcpu.h"', '#include "vu1_state.h"']
o += ['void %s(CPU *restrict c, uint8_t *restrict m) { (void)c; (void)m; }' % x for x in sorted(fn) if x not in wrapped]
o += ['const uint32_t iw_fn_count = 0;', 'const uint32_t iw_fn_addr[1];', 'const GuestFn iw_fn_ptr[1];', 'const char *const iw_fn_name[1];']
o += ['const VuRecProg gVu1Rec[1];', 'const int gVu1RecCount = 0;', 'const VuNativeProg gVu1Native[1];', 'const int gVu1NativeCount = 0;',
      'typedef struct VuRecWords { uint32_t start, count; uint64_t hash; const uint32_t *words; } VuRecWords;',
      'const VuRecWords gVu1RecWords[1];', 'const int gVu1RecWordsCount = 0;']
open('gen-stub/stub.c', 'w').write('\n'.join(o) + '\n')
