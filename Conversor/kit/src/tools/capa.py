"""Desenha o que esconde o lado do oponente na selecao de personagens online: runtime/cover.h.
Arte propria: uma silhueta de guerreiro numa aura de energia e um ponto de interrogacao dourado.
Uso: python capa.py [previa.png]"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

W, H, S = 256, 480, 4                    # (480: seis faixas de 80; a tela mostra 448)
# a beirada, de cima para baixo: cobre a placa do jogo, sem tocar no titulo da tela
EDGE = [(0, 146), (40, 156), (75, 180), (105, 203), (140, 226), (175, 243), (222, 252), (270, 243), (310, 231), (360, 220), (400, 215), (480, 213)]
RAMPS = {0: [(0, (3, 8, 30)), (.3, (10, 34, 104)), (.6, (24, 96, 214)), (.85, (110, 206, 255)), (1, (240, 252, 255))],
         1: [(0, (28, 3, 8)), (.3, (104, 10, 22)), (.6, (214, 38, 30)), (.85, (255, 158, 84)), (1, (255, 248, 230))]}


def ramp(stops, t):
    for (a, ca), (b, cb) in zip(stops, stops[1:]):
        if t <= b:
            k = (t - a) / (b - a)
            return tuple(round(x + (y - x) * k) for x, y in zip(ca, cb))
    return stops[-1][1]


def edge_at(y):
    ys, xs = zip(*EDGE)
    # (suave: a media de uma janela sobre os pontos ligados)
    return np.mean([np.interp(y + d, ys, xs) for d in np.linspace(-14, 14, 15)], axis=0)


def mask(polys, blur=0):
    im = Image.new('L', (W * S, H * S))
    d = ImageDraw.Draw(im)
    for p in polys:
        if p[0] == 'e':
            d.ellipse([v * S for v in p[1:]], fill=255)
        else:
            d.polygon([(x * S, y * S) for x, y in p], fill=255)
    if blur:
        im = im.filter(ImageFilter.GaussianBlur(blur * S))
    return np.asarray(im, dtype=np.float32) / 255


def cover():
    yy, xx = np.mgrid[0:H * S, 0:W * S].astype(np.float32)
    xx, yy = (xx + .5) / S, (yy + .5) / S
    cx, cy = 108, 190
    ang, r = np.arctan2(yy - cy, xx - cx), np.hypot(xx - cx, (yy - cy) * .8)
    rays = .5 + .5 * np.sin(ang * 15 + .5 * np.sin(ang * 4))
    L = .17 + .40 * np.exp(-(r / 120) ** 2) + .13 * np.clip(rays * 3 - 1, 0, 1) * np.exp(-(r / 175) ** 2)
    # o guerreiro: cabelo espetado, cabeca, pescoco, ombros
    hair = [(62, 176), (40, 150), (64, 152), (44, 112), (76, 132), (70, 78), (98, 116), (112, 62), (126, 114), (152, 76), (146, 130), (178, 112),
            (156, 150), (178, 150), (154, 178), (148, 196), (68, 196)]
    body = [(90, 226), (92, 262), (64, 278), (30, 288), (8, 318), (-6, 372), (-10, 480), (226, 480), (222, 372), (208, 318), (186, 288), (152, 278), (124, 262), (126, 226)]
    man = [hair, ('e', 70, 138, 146, 246), body]
    sil, aura = mask(man), mask(man, 11)
    near = mask(man, 2.2)
    L = L + .62 * aura * (1 - sil)                         # a aura em volta
    L = L * (1 - sil) + sil * (.015 + .34 * np.clip(1 - near, 0, 1) * 2 + .05 * np.clip(1 - yy / 480, 0, 1))
    L *= 1 - .45 * np.clip((yy - 300) / 180, 0, 1)
    d = edge_at(yy.ravel()[::W * S])[:, None] - xx         # quanto falta ate a beirada
    L = np.where(d < 11, L * .55, L)
    L = np.where((d > 3.2) & (d < 7.2), .97 - .16 * np.abs(yy / 240 - .95), L)
    L = np.where(d <= 3.2, 0, L)
    a = np.clip(d / 1.2 + .5, 0, 1)
    small = lambda v: v.reshape(H, S, W, S).mean((1, 3))
    L, a = np.clip(small(L), 0, 1), small(a)
    idx = np.where(a > .98, 32 + np.round(L * 223), np.round(a / .98 * 31)).astype(np.uint8)
    pals = []
    for k in (0, 1):
        p = [(*RAMPS[k][0][1], round(128 * i / 31)) for i in range(32)] + [(*ramp(RAMPS[k], i / 223), 128) for i in range(224)]
        pals.append(p)
    return idx, pals


QW, QH = 80, 136


def question():
    s = 8
    im = Image.new('L', (QW * s, QH * s))
    d = ImageDraw.Draw(im)
    path = [(40 + 23 * math.cos(math.radians(t)), 40 + 23 * math.sin(math.radians(t))) for t in range(-195, 61, 5)] + [(44, 70), (40, 78), (40, 86)]
    for i in range(len(path) - 1):
        for k in range(12):
            x, y = (path[i][n] + (path[i + 1][n] - path[i][n]) * k / 12 for n in (0, 1))
            d.ellipse([(x - 9) * s, (y - 9) * s, (x + 9) * s, (y + 9) * s], fill=255)
    d.ellipse([29 * s, 103 * s, 51 * s, 125 * s], fill=255)
    fat = im.filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.MaxFilter(33)).filter(ImageFilter.GaussianBlur(3))
    soft = im.filter(ImageFilter.GaussianBlur(3 * s))
    half = lambda v: np.asarray(v, dtype=np.float32).reshape(QH, s, QW, s).mean((1, 3)) / 255
    body, out, lit = half(im), half(fat), half(soft)
    y = np.mgrid[0:QH, 0:QW][0] / QH
    tone = np.clip(1 - y * .62 + .35 * (lit - .62) , 0, 1)
    # 16 tons x 5 de mistura com o contorno, e 16 de transparencia
    idx = np.where(out < .98, np.round(out / .98 * 15), 16 + np.round(tone * 39) * 6 + np.round(body * 5)).astype(np.uint8)
    pal = [(60, 18, 0, round(128 * i / 15)) for i in range(16)]
    gold = [(0, (214, 84, 0)), (.45, (255, 168, 10)), (.75, (255, 222, 70)), (1, (255, 252, 214))]
    for t in range(40):
        c = ramp(gold, t / 39)
        pal += [tuple(round(60 * (1 - b / 5) * (n == 0) + 18 * (1 - b / 5) * (n == 1) + c[n] * b / 5) for n in range(3)) + (128,) for b in range(6)]
    return idx, pal[:256]


def c_array(name, values, dims):
    v = [str(int(x)) for x in values]
    return 'static const uint8_t %s%s = {\n%s\n};\n' % (name, dims, ',\n'.join(','.join(v[i:i + 64]) for i in range(0, len(v), 64)))


def main():
    idx, pals = cover()
    q, qpal = question()
    if len(sys.argv) > 1:
        out = Image.new('RGB', (2 * 320, 448), (40, 110, 220))
        for k in (0, 1):
            rgba = np.array(pals[k], dtype=np.float32)[idx]
            rgba[..., 3] = np.clip(rgba[..., 3] * 2, 0, 255)
            im = Image.fromarray(rgba.astype(np.uint8), 'RGBA').crop((0, 0, W, 448))
            qq = np.array(qpal, dtype=np.float32)[q]
            qq[..., 3] = np.clip(qq[..., 3] * 2, 0, 255)
            if k:
                im = im.transpose(Image.FLIP_LEFT_RIGHT)
            out.paste(im, (k * (640 - W), 0), im)
            qi = Image.fromarray(qq.astype(np.uint8), 'RGBA')
            out.paste(qi, ((108 if not k else 640 - 108) - QW // 2, 130), qi)
        out.resize((1280, 896)).save(sys.argv[1])
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'runtime', 'cover.h')
    with open(path, 'w', newline='\n') as f:
        f.write('/* Feito por tools/capa.py: o que esconde o lado do oponente na selecao de personagens. */\n')
        f.write('enum { COVER_W = %d, COVER_H = %d, COVER_PARTS = %d, QUESTION_W = %d, QUESTION_H = %d };\n' % (W, H // 6, 6, QW, QH))
        f.write(c_array('k_cover_px', idx.ravel(), '[6][%d]' % (W * H // 6)).replace('{\n', '{\n', 1))
        f.write(c_array('k_cover_pal', [v for p in pals for c in p for v in c], '[2][1024]'))
        f.write(c_array('k_question_px', q.ravel(), '[%d]' % (QW * QH)))
        f.write(c_array('k_question_pal', [v for c in (qpal + [(0, 0, 0, 0)] * (256 - len(qpal))) for v in c], '[1024]'))


main()
