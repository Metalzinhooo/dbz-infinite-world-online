"""Os emblemas das 13 patentes, desenhados aqui (nenhuma imagem de fora): python tools/emblemas.py
Escreve runtime/emblems.h (96 x 96, 255 cores, para o menu do jogo) e ../../patentes/NN.png (256 x 256, para o launcher).
Cada patente tem forma propria, para se reconhecer tambem pequena: o contorno muda, nao so a cor."""
import math
import os

from PIL import Image, ImageChops, ImageDraw, ImageFilter

S = 1024                                        # (o desenho; depois reduzido)
C = S // 2
here = os.path.dirname(os.path.abspath(__file__))


def rgb(h, a=255):
    return int(h[:2], 16), int(h[2:4], 16), int(h[4:], 16), a


def mask(fn):
    m = Image.new('L', (S, S))
    fn(ImageDraw.Draw(m))
    return m


def poly(pts):
    return mask(lambda d: d.polygon([(x * S, y * S) for x, y in pts], fill=255))


def circle(x, y, r):
    return mask(lambda d: d.ellipse([(x - r) * S, (y - r) * S, (x + r) * S, (y + r) * S], fill=255))


def ring(x, y, r, w):
    return ImageChops.subtract(circle(x, y, r), circle(x, y, r - w))


def both(m):
    return ImageChops.lighter(m, m.transpose(Image.FLIP_LEFT_RIGHT))


def add(*ms):
    o = ms[0]
    for m in ms[1:]:
        o = ImageChops.lighter(o, m)
    return o


def star(x, y, r, points=5, inner=.42, turn=-90):
    return [(x + math.cos(math.radians(turn + i * 180 / points)) * r * (1 if i % 2 == 0 else inner),
             y + math.sin(math.radians(turn + i * 180 / points)) * r * (1 if i % 2 == 0 else inner)) for i in range(points * 2)]


def grad(top, bottom, mid=None):
    g = Image.new('RGBA', (1, S))
    stops = [rgb(top), rgb(mid), rgb(bottom)] if mid else [rgb(top), rgb(bottom)]
    for y in range(S):
        t = y / (S - 1) * (len(stops) - 1)
        i = min(int(t), len(stops) - 2)
        g.putpixel((0, y), tuple(round(stops[i][k] + (stops[i + 1][k] - stops[i][k]) * (t - i)) for k in range(4)))
    return g.resize((S, S))


class Art:
    def __init__(self):
        self.im = Image.new('RGBA', (S, S))

    def put(self, m, top, bottom=None, mid=None, line=13, ink='180c10'):
        """Uma forma: contorno escuro e um degrade por dentro."""
        if line:
            self.im.paste(Image.new('RGBA', (S, S), rgb(ink)), (0, 0), m.filter(ImageFilter.MaxFilter(line * 2 + 1)))
        self.im.paste(grad(top, bottom or top, mid), (0, 0), m)
        return self

    def glow(self, m, colour, size=28, k=1.0):
        a = m.filter(ImageFilter.GaussianBlur(size)).point(lambda v: min(255, int(v * k)))
        o = Image.new('RGBA', (S, S), rgb(colour)[:3] + (0,))
        o.putalpha(a)
        self.im = Image.alpha_composite(self.im, o)
        return self

    def shine(self, m, k=70):
        """A metade de cima mais clara: o volume."""
        top = ImageChops.multiply(m, mask(lambda d: d.ellipse([-S * .2, -S * .55, S * 1.2, S * .5], fill=k)))
        self.im = Image.alpha_composite(self.im, Image.merge('RGBA', [Image.new('L', (S, S), 255)] * 3 + [top]))
        return self


SHIELD = [(.5, .05), (.9, .16), (.88, .55), (.74, .8), (.5, .95), (.26, .8), (.12, .55), (.1, .16)]
HEX = [(.5, .04), (.9, .27), (.9, .73), (.5, .96), (.1, .73), (.1, .27)]
BOLT = [(.16, .1), (.3, .1), (.22, .34), (.32, .34), (.1, .74), (.16, .46), (.07, .46)]


def small(pts, k, x=.5, y=.5):
    return [(x + (a - .5) * k, y + (b - .5) * k) for a, b in pts]


def terra():
    a = Art().put(poly(SHIELD), '9c8b78', '54463a').put(poly(small(SHIELD, .84)), '6d5c4c', '3d3128', line=0)
    g = circle(.5, .48, .29)
    a.put(g, '5cc4ff', '1458b8')
    land = [[(.28, .3), (.42, .22), (.53, .28), (.5, .38), (.43, .42), (.44, .5), (.36, .5), (.26, .42)],
            [(.42, .55), (.53, .57), (.55, .66), (.47, .76), (.42, .68)], [(.6, .28), (.74, .34), (.79, .48), (.7, .58), (.62, .48), (.66, .4)]]
    a.put(ImageChops.multiply(add(*map(poly, land)), g), '7ee05a', '2d9440', line=0)
    return a.shine(g)


def kame():
    edge = circle(.5, .5, .44)
    a = Art().put(add(circle(.5, .1, .1), both(circle(.14, .25, .09)), both(circle(.16, .78, .09))), 'a5d86e', '5c9c3c')
    a.put(edge, 'ffb43c', 'd8640c').put(circle(.5, .5, .36), '3c9c54', '12502c')
    cells = [small(HEX, .3)] + [small(HEX, .24, .5 + .265 * math.cos(math.radians(t)), .5 + .265 * math.sin(math.radians(t))) for t in range(30, 390, 60)]
    inner = circle(.5, .5, .34)
    a.put(ImageChops.multiply(add(*map(poly, cells)), inner), '8ce07c', '2f8c48', line=0)
    return a.shine(circle(.5, .5, .36))


def guerreiro():
    a = Art().put(poly(SHIELD), '3c78f0', '142c90').put(poly(small(SHIELD, .84)), 'ff9c28', 'e04c0c', line=0)
    z = poly([(.27, .24), (.75, .24), (.73, .4), (.48, .63), (.74, .63), (.7, .79), (.25, .79), (.28, .62), (.53, .39), (.26, .39)])
    return a.put(z, 'ffffff', 'b8d0ff', ink='101c58', line=18).shine(poly(small(SHIELD, .84)), 50)


def elite():
    pad = [(.43, .2), (.3, .12), (.12, .14), (.02, .3), (.04, .46), (.2, .44), (.36, .36)]
    chest = [(.33, .2), (.42, .26), (.58, .26), (.67, .2), (.8, .42), (.74, .66), (.64, .88), (.5, .95), (.36, .88), (.26, .66), (.2, .42)]
    a = Art().put(poly(chest), 'f4f4fa', '8c90a8')
    a.put(poly([(.5, .5), (.69, .46), (.66, .64), (.6, .84), (.5, .9), (.4, .84), (.34, .64), (.31, .46)]), 'ffcc3c', 'c0700c', line=8)
    for y in (.6, .71):
        a.put(poly([(.35, y), (.65, y), (.64, y + .022), (.36, y + .022)]), '6c3c08', line=0)
    a.put(both(poly(pad)), 'ffd860', 'c8780c', mid='f0a020')
    return a.put(both(poly([(.36, .26), (.24, .21), (.12, .25), (.09, .35), (.2, .34)])), 'fff0a8', 'f0b030', line=0).shine(poly(chest))


def hair(spikes, base=.8):
    """Uma chama de cabelo: (x, y, meia largura na base, x da base)."""
    return add(*(poly([(bx - w, base), (x, y), (bx + w, base)]) for x, y, w, bx in spikes), poly([(.2, base - .12), (.8, base - .12), (.7, .9), (.5, .95), (.3, .9)]))


SSJ = [(.5, .03, .15, .5), (.24, .12, .13, .38), (.76, .12, .13, .62), (.06, .34, .12, .31), (.94, .34, .12, .69)]


def ssj():
    h = hair(SSJ)
    a = Art().glow(h, 'ffd830', 40, .8).put(h, 'fff27c', 'f09c08', mid='ffd428')
    a.put(poly([(.36, .74), (.43, .52), (.5, .72), (.57, .52), (.64, .74), (.5, .92)]), 'ffffd0', 'ffd848', line=0)
    return a


def ssj2():
    h = hair([(.5, .0, .1, .5), (.34, .05, .09, .42), (.66, .05, .09, .58), (.16, .16, .1, .34), (.84, .16, .1, .66), (.04, .4, .09, .28), (.96, .4, .09, .72)])
    a = Art().put(poly(HEX), '28408c', '0c1440').put(h, 'fffaa0', 'f08800', mid='ffcc10')
    a.put(poly([(.4, .76), (.45, .42), (.5, .7), (.55, .42), (.6, .76), (.5, .92)]), 'ffffe0', 'ffe060', line=0)
    b = both(poly(small(BOLT, 1.0, .5, .62)))
    return a.glow(b, '50d0ff', 18).put(b, 'ffffff', '60d8ff', ink='0c3c90')


def ssj3():
    mane = [(.02, .98, .13, .3), (.2, 1.0, .12, .4), (.98, .98, .13, .7), (.8, 1.0, .12, .6), (.5, 1.0, .12, .5)]
    down = add(*(poly([(bx - w, .3), (x, y), (bx + w, .3)]) for x, y, w, bx in mane))
    h = hair([(.5, .02, .12, .5), (.3, .06, .11, .4), (.7, .06, .11, .6), (.12, .2, .12, .32), (.88, .2, .12, .68)], .62)
    a = Art().put(ring(.5, .5, .47, .07), 'fff0b0', 'c07810').put(down, 'ffc418', 'd86c00').put(h, 'fff890', 'f09000', mid='ffd020')
    a.put(poly([(.34, .56), (.5, .5), (.66, .56), (.6, .76), (.5, .86), (.4, .76)]), '3c1404', '180400', line=8)
    a.put(both(poly([(.38, .62), (.48, .66), (.46, .7), (.4, .68)])), '9cf4ff', '30b8ff', line=0)
    b = both(poly(small(BOLT, .6, .4, .45)))
    return a.glow(b, '50d0ff', 14).put(b, 'ffffff', '70e0ff', ink='0c3c90', line=9)


def flame(n, r0, r1, turn=0, bend=14):
    pts = []
    for i in range(n):
        t = turn + i * 360 / n
        for dt, r in ((0, r0), (180 / n * .9 + bend, r1), (180 / n * 1.35, r0 * 1.06)):
            pts.append((.5 + r * math.sin(math.radians(t + dt)), .5 - r * math.cos(math.radians(t + dt))))
    return poly(pts)


def deus():
    f = flame(9, .34, .49)
    a = Art().glow(f, 'ff3050', 30, .7).put(f, 'ff8c50', 'c00c3c').put(circle(.5, .5, .33), 'ff4468', '700828')
    h = poly([(.5, .22), (.57, .4), (.7, .3), (.66, .5), (.74, .58), (.6, .66), (.5, .8), (.4, .66), (.26, .58), (.34, .5), (.3, .3), (.43, .4)])
    return a.put(h, 'fff0d0', 'ff7c8c', ink='58041c', line=11).put(circle(.5, .53, .07), 'ff3458', 'a00c34', line=6)


def blue():
    d = poly([(.5, .02), (.82, .3), (.97, .52), (.72, .72), (.5, .98), (.28, .72), (.03, .52), (.18, .3)])
    h = hair([(.5, .1, .13, .5), (.31, .2, .11, .41), (.69, .2, .11, .59), (.18, .4, .1, .36), (.82, .4, .1, .64)], .72)
    a = Art().glow(d, '30b0ff', 30, .7).put(d, '1c50c8', '081850').put(poly([(.5, .1), (.88, .52), (.5, .9), (.12, .52)]), '3c8cff', '0c2c90', line=0)
    a.put(h, 'd0ffff', '10a0f0', mid='58e0ff', ink='04184c')
    return a.put(poly([(.4, .68), (.45, .42), (.5, .64), (.55, .42), (.6, .68), (.5, .84)]), 'ffffff', 'a8f4ff', line=0)


def instinto():
    moon = ImageChops.subtract(circle(.5, .5, .47), circle(.56, .42, .37))
    a = Art().glow(circle(.5, .5, .4), 'b8a8ff', 40, .7).put(moon, 'ffffff', '8c84b8', mid='d8d8f0', ink='241c44')
    eye = ImageChops.multiply(circle(.56, .68, .33), circle(.56, .22, .33))
    a.put(eye, 'ffffff', 'd0c8f0', ink='241c44', line=16).put(circle(.56, .45, .105), 'e8f0ff', '7c74c0', ink='241c44', line=8)
    a.put(circle(.56, .45, .045), '241c44', line=0).put(circle(.525, .41, .022), 'ffffff', line=0)
    up = add(*(poly([(x - .045, .76), (x + .02, y), (x + .05, .78)]) for x, y in ((.38, .6), (.52, .56), (.66, .6))))
    return a.put(up, 'ffffff', 'b0a4e8', ink='241c44', line=9)


def destruicao():
    f = poly(star(.5, .5, .49, 12, .74))
    a = Art().glow(f, '9020e0', 26, .7).put(f, 'b040f0', '30085c').put(circle(.5, .5, .34), '3c1060', '12021c')
    gold = add(poly([(.5, .2), (.78, .68), (.22, .68)]))
    a.put(gold, 'ffe878', 'b86c08', ink='1c0428').put(poly([(.5, .34), (.665, .62), (.335, .62)]), '5c1c88', '240840', line=0)
    e = ImageChops.multiply(circle(.5, .66, .2), circle(.5, .4, .2))
    a.put(e, 'ffffff', 'f0d0ff', line=7).put(circle(.5, .53, .05), 'f02cc0', '700060', line=0)
    return a.put(both(poly([(.1, .74), (.32, .78), (.5, .9), (.5, .99), (.28, .92)])), 'ffe878', 'b86c08', ink='1c0428')


def anjo():
    w = [(.43, .5), (.3, .3), (.08, .17), (.02, .26), (.1, .33), (.02, .38), (.1, .46), (.05, .52), (.15, .58), (.12, .65), (.24, .67), (.24, .74), (.36, .7), (.44, .62)]
    wings = both(poly(w))
    halo = ImageChops.subtract(mask(lambda d: d.ellipse([S * .28, S * .03, S * .72, S * .25], fill=255)), mask(lambda d: d.ellipse([S * .35, S * .075, S * .65, S * .19], fill=255)))
    a = Art().glow(wings, '80e0ff', 30, .7).put(wings, 'ffffff', '8cd0f4', ink='0c3060')
    a.put(poly([(.475, .3), (.525, .3), (.515, .97), (.485, .97)]), 'e8f4ff', '5c84b0', ink='0c3060')
    a.put(circle(.5, .5, .15), 'c0fcff', '1c78e0', ink='0c3060').put(ring(.5, .5, .2, .035), 'fff0a0', 'd09820', ink='0c3060', line=8)
    return a.put(halo, 'fffce0', '50c8ff', ink='0c3060', line=10).shine(circle(.5, .5, .15), 110)


def lendario():
    leaf = [poly([(x, y), (x - .1, y - .02), (x - .13, y - .12), (x - .03, y - .09)]) for x, y in ((.36, .95), (.25, .87), (.18, .76), (.145, .63), (.14, .5), (.17, .38))]
    a = Art().glow(circle(.5, .5, .42), 'ffd040', 44, .9).put(both(add(*leaf)), 'fff29c', 'c87c08')
    crown = poly([(.26, .34), (.2, .05), (.36, .18), (.5, .0), (.64, .18), (.8, .05), (.74, .34)])
    a.put(crown, 'fff8b0', 'e08c08', ink='401404').put(add(circle(.5, .23, .035), both(circle(.35, .25, .025))), 'ff5068', 'a00828', line=5)
    ball = circle(.5, .61, .3)
    a.put(ball, 'ffd060', 'e85c04', mid='ff9c14', ink='401404').shine(ball, 120)
    pos = [(.5, .61)] + [(.5 + .165 * math.sin(math.radians(t)), .61 - .165 * math.cos(math.radians(t))) for t in range(0, 360, 60)]
    return a.put(add(*(poly(star(x, y, .07)) for x, y in pos)), 'f02c24', 'a00c10', line=0)


ALL = (terra, kame, guerreiro, elite, ssj, ssj2, ssj3, deus, blue, instinto, destruicao, anjo, lendario)


def main():
    out = os.path.join(here, '..', '..', '..', 'patentes')
    os.makedirs(out, exist_ok=True)
    o = ['/* written by tools/emblemas.py: do not edit. The ranks\' emblems: 96 x 96, a palette (r g b a, 128 opaque) and a byte a pixel. */\n']
    pals, pxs = [], []
    for i, fn in enumerate(ALL):
        im = fn().im
        im.resize((256, 256), Image.LANCZOS).save(os.path.join(out, '%02d.png' % i), optimize=True)
        q = im.resize((96, 96), Image.LANCZOS).quantize(255, method=Image.Quantize.FASTOCTREE)
        pal = q.palette.getdata()[1] if q.palette.mode == 'RGBA' else b''
        assert pal, 'paleta sem transparencia'
        pal = bytearray(pal[:1024].ljust(1024, b'\0'))
        for k in range(3, 1024, 4):
            pal[k] = (pal[k] * 128 + 127) // 255
        pals.append(bytes(pal))
        pxs.append(q.tobytes())
    for name, rows, n in (('k_emblem_pal', pals, 1024), ('k_emblem_px', pxs, 9216)):
        o.append('static const unsigned char %s[%d][%d] = {\n' % (name, len(ALL), n))
        for d in rows:
            o.append('{\n' + ''.join(','.join(map(str, d[k:k + 48])) + ',\n' for k in range(0, n, 48)) + '},\n')
        o.append('};\n')
    with open(os.path.join(here, '..', 'runtime', 'emblems.h'), 'w', newline='\n') as f:
        f.write(''.join(o))


if __name__ == '__main__':
    main()
