#!/usr/bin/env python3
"""Makes font.bin, the bottom screen's letters, from Nunito (SIL Open Font License: tools/replace/fonts). Needs Pillow.
A byte a pixel: the letter in the high 4 bits, the letter with its outline in the low 4. 95 cells of 48 x 60 after 95 widths."""
import os
from PIL import Image, ImageDraw, ImageFont
here = os.path.dirname(os.path.abspath(__file__))
f = ImageFont.truetype(os.path.join(here, '../tools/replace/fonts/nunito-latin-900-normal.woff'), 42)
W, H, w, out = 48, 60, bytearray(), bytearray()
for c in map(chr, range(32, 127)):
    a, b = Image.new('L', (W, H)), Image.new('L', (W, H))
    ImageDraw.Draw(a).text((5, 46), c, 255, f, anchor='ls')
    ImageDraw.Draw(b).text((5, 46), c, 255, f, anchor='ls', stroke_width=4)
    w.append(min(W, round(f.getlength(c))))
    out += bytes((p >> 4) << 4 | (q >> 4) for p, q in zip(a.tobytes(), b.tobytes()))
open(os.path.join(here, 'font.bin'), 'wb').write(w + out)
