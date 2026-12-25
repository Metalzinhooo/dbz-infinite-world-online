#!/usr/bin/env python3
"""Launcher nativo do DBZ: Infinite World, versão ONLINE.

Roda com o Python do conversor (Conversor\\DBZ Converter.exe --run launcher.py [jogo.iso]), que só tem parte da
biblioteca padrão: nada de PIL, tkinter.font ou ctypes.wintypes aqui. O build em si fica em builder.py.

Desenho: um Canvas de 1100 x 758 unidades (as páginas usam até H; embaixo fica a barra de dicas); self.k converte unidades em pixels (a escala do Windows). Toda posição e
todo tamanho de letra passam por ela, e todo texto que pode crescer é medido antes (fit, para), para nada se sobrepor.
"""
import argparse
import base64
import ctypes
import hashlib
import http.client
import json
import math
import operator
import os
import queue
import re
import socket
import ssl
import struct
import subprocess
import sys
import threading
import time
import urllib.request
import zipfile
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
try:
    import builder
except ImportError:
    builder = None      # (sem o módulo core do conversor: a janela abre, mas explica que não pode compilar)


import tkinter as tk
from tkinter import filedialog, messagebox

LAUNCH = os.path.dirname(os.path.abspath(__file__))
ISO_DIR = os.path.join(LAUNCH, 'ISO')
JOGO = os.path.join(LAUNCH, 'Jogo Online')
EXE_NAME = 'Dragon Ball Z Infinite World.exe'
EXE = os.path.join(JOGO, EXE_NAME)
STATE = os.path.join(LAUNCH, 'estado.json')
CONFIG = os.path.join(LAUNCH, 'config.json')
LOGS = os.path.join(LAUNCH, 'logs')
BACKUPS = os.path.join(LAUNCH, 'backups')
SAVES = os.path.join(JOGO, 'mc0')                    # (o cartão de memória: runtime/mc.c)
UPDATE = os.path.join(LAUNCH, 'atualizacao')           # (o .exe da versão nova, enquanto baixa e instala)
ASKED = os.path.join(JOGO, 'atualizar.txt')            # (o jogo deixa quando a pessoa pede a atualização no aviso dele: runtime/ui.c)
MARK = os.path.join(LAUNCH, 'Conversor', 'instalado.txt')      # (o .exe único deixa: só uma pasta feita por ele se atualiza sozinha)
MENU_PIC = os.path.join(JOGO, 'menu.bmp')             # (a foto do menu principal, que o jogo guarda: thor/app_sdl.c)
FONT_BIN = os.path.join(LAUNCH, 'Conversor', 'kit', 'src', 'thor', 'font.bin')
SETTINGS = os.path.join(JOGO, 'settings.txt')        # (runtime/ux.c: o jogo lê ao abrir e grava no menu HACKS)
GAME_CONFIG = os.path.join(JOGO, 'config.txt')            # (runtime/config.c: a tela de configurações do próprio jogo)
ONLINE = os.path.join(JOGO, 'online.txt')            # (runtime/online_menu.c: idem, no menu ONLINE)
KEEP_LOGS = 5

W, H, BAR = 1100, 726, 46
FOOT = 32                        # a barra de dicas, embaixo de tudo
FULL = H + FOOT
X0, X1 = 30, W - 30              # a coluna do conteúdo
CW = X1 - X0
TOP = BAR + 72                   # onde as páginas começam, embaixo das abas
# as cores da tela de opções do próprio jogo (thor/ui_draw.h)
BG, SIDE, TITLE = '#1E2C3E', '#111A26', '#EC5C14'
CARD, CARDLOW, CARD2, INNER = '#24354C', '#172231', '#2D3E58', '#0D141E'
CELL = '#111A26'
EDGE, EDGE2 = '#2D3E58', '#4A5C7A'
TEXT, SOFT, DIM = '#FFFFFF', '#CFDAEC', '#A3B4CE'
MUTED = '#7E92B2'
ORANGE, HOT, INK = '#FF9A3C', '#FFCE3C', '#2A1400'
GREEN, RED, CYAN = '#6BE57A', '#FF8478', '#FFCE3C'
LINE = '#0D141E'                 # o contorno das letras grandes
FRAME = ('#FF8430', '#EC5C14', '#962C04')
BLUE = ('#1A76EC', '#084AB0', '#40A0FF')
GOLD = ('#FFE07A', '#F2900A', '#FFF0B0')
# IW: as letras do próprio jogo (class Letters); o tamanho é a altura da linha sem as folgas
FONTS = {'h1': ('IW', 31), 'h2': ('IW', 24), 'b': ('IW', 16), 'bb': ('IW', 17), 's': ('IW', 15), 'sb': ('IW', 16), 'tag': ('IW', 17),
         'go': ('IW', 23), 'bar': ('IW', 20), 'mono': ('Consolas', 12), 'entry': ('Segoe UI Semibold', 15)}
# botões: por situação (normal, sob o mouse, apertado, desligado), as duas cores do fundo, a borda e a letra
KINDS = {'pri': ((GOLD[0], GOLD[1], GOLD[2], INK), ('#FFF0B4', '#FFAA28', '#FFFFFF', INK),
                 ('#E08408', '#C06402', '#FFE28A', INK), ('#2B394E', '#202B3C', EDGE, MUTED)),
         'sec': (('#3A4A64', '#28364C', '#4A5C7A', TEXT), (BLUE[0], BLUE[1], '#FFCE3C', TEXT),
                 ('#0C54B8', '#063A8C', BLUE[2], TEXT), ('#222E40', '#1A2433', EDGE, '#61738F')),
         'on': ((BLUE[0], BLUE[1], BLUE[2], TEXT),) * 4}

# as opções do jogo, também mudadas na tela de configurações dele: o arquivo onde cada uma fica, a chave e os valores.
# O primeiro valor é o padrão do jogo.
OPTIONS = (
    (GAME_CONFIG, 'language', 'Idioma do jogo', 'Menus novos, configurações e online. A história fica em inglês.',
     (('', 'Automático'), ('pt', 'PT'), ('en', 'EN'), ('es', 'ES'), ('fr', 'FR'), ('de', 'DE'), ('it', 'IT'))),
    (GAME_CONFIG, 'fullscreen', 'Tela cheia', 'Dentro do jogo, F11 ou Alt + Enter alternam.',
     (('0', 'Janela'), ('1', 'Tela cheia'))),
    (GAME_CONFIG, 'wide', 'Formato da tela', '16:9 mostra mais cenário. 4:3 é o do PS2, com barras pretas.',
     (('1', '16:9'), ('0', '4:3'))),
    (GAME_CONFIG, 'resolution', 'Resolução interna', 'Menos de 100% alivia a placa de vídeo. PS2 é a original.',
     (('4', '100%'), ('3', '90%'), ('2', '80%'), ('1', '70%'), ('0', 'PS2'), ('5', 'Máxima'))),
    (SETTINGS, 'menus', 'Menus em 16:9', 'Esticados até as bordas ou no formato original, no centro.',
     (('stretched', 'Esticados'), ('border', 'Moldura dourada'), ('black', 'Barras pretas'))),
    (SETTINGS, 'hud', 'Barras de vida em 16:9', 'Onde ficam vida, ki e tempo durante a luta.',
     (('edges', 'Nas bordas'), ('middle', 'No centro'), ('stretched', 'Esticadas'))),
    (GAME_CONFIG, 'colours', 'Cores', 'Realçadas: mais contraste e saturação que no PS2.',
     (('1', 'Realçadas'), ('0', 'Originais'))),
    (GAME_CONFIG, 'skin', 'Skin de teste', 'Só você vê.',
     (('0', 'Nenhuma'), ('1', 'Eclipse Dourado'), ('2', 'Odisseia Estelar (todos)'), ('3', 'Legião Infernal (todos)'), ('11', 'Dinastia das Areias (todos)'), ('12', 'Protocolo Neon (todos)'), ('13', 'Bosque Ancestral (todos)'), ('14', 'Coração do Vulcão (Super Boo)'), ('4', 'Saiyajin ao Volante (Goku)'), ('5', 'Namekiano ao Volante (Piccolo)'),
      ('6', 'Raposa das Dunas (Trunks)'), ('7', 'Mestre das Marés (Kuririn)'), ('8', 'Andarilho do Cosmos (Goku)'), ('9', 'Sol de Inverno (Goku)'), ('10', 'Príncipe do Inverno (Vegeta)'))),
)


def load_json(p, default=None):
    try:
        with open(p, 'r', encoding='utf-8') as f:
            return json.load(f)
    except Exception:
        return default if default is not None else {}


def save_json(p, d):
    try:
        with open(p, 'w', encoding='utf-8') as f:
            json.dump(d, f, ensure_ascii=False, indent=2)
    except Exception:
        pass


# ---- os arquivos chave=valor do jogo
def read_kv(p):
    out = {}
    try:
        with open(p, encoding='utf-8', errors='surrogateescape') as f:
            for line in f:
                k, eq, v = line.partition('=')
                if eq and not line.startswith('#'):
                    out[k] = v.rstrip('\r\n')
    except OSError:
        pass
    return out


def write_kv(p, new):
    """Troca só as chaves dadas; comentários e chaves desconhecidas ficam. De uma vez: nunca sobra meio arquivo."""
    try:
        with open(p, encoding='utf-8', errors='surrogateescape') as f:
            lines = f.read().splitlines()
    except FileNotFoundError:
        lines = []
    left = dict(new)
    for i, line in enumerate(lines):
        k = line.partition('=')[0]
        if k in left and not line.startswith('#'):
            lines[i] = '%s=%s' % (k, left.pop(k))
    lines += ['%s=%s' % kv for kv in left.items()]
    tmp = p + '.launcher.tmp'
    with open(tmp, 'w', encoding='utf-8', errors='surrogateescape', newline='\n') as f:
        f.write('\n'.join(lines) + '\n')
    os.replace(tmp, p)


# ---- Windows (ctypes.wintypes não existe no Python do conversor)
PTR, INT, DWORD = ctypes.c_void_p, ctypes.c_int, ctypes.c_ulong
try:
    U32, K32 = ctypes.WinDLL('user32'), ctypes.WinDLL('kernel32')
    for _f, _a in (('GetWindowLongW', [INT]), ('SetWindowLongW', [INT, ctypes.c_long]), ('ShowWindow', [INT]), ('IsIconic', [])):
        getattr(U32, _f).argtypes = [PTR] + _a
    K32.CreateToolhelp32Snapshot.restype = K32.OpenProcess.restype = PTR
    K32.CloseHandle.argtypes = [PTR]
    K32.Process32FirstW.argtypes = K32.Process32NextW.argtypes = [PTR, PTR]
    K32.QueryFullProcessImageNameW.argtypes = [PTR, DWORD, ctypes.c_wchar_p, PTR]
except (AttributeError, OSError):
    U32 = K32 = None


class ProcEntry(ctypes.Structure):
    _fields_ = [('size', DWORD), ('usage', DWORD), ('pid', DWORD), ('heap', ctypes.c_size_t), ('module', DWORD), ('threads', DWORD), ('parent', DWORD),
                ('pri', ctypes.c_long), ('flags', DWORD), ('name', ctypes.c_wchar * 260)]


def game_running():
    """O executável DESTA pasta está aberto? (aberto por aqui ou não)"""
    if not K32:
        return False
    snap = K32.CreateToolhelp32Snapshot(2, 0)
    e = ProcEntry(size=ctypes.sizeof(ProcEntry))
    found, more = False, K32.Process32FirstW(snap, ctypes.byref(e))
    while more and not found:
        if e.name.lower() == EXE_NAME.lower():
            h = K32.OpenProcess(0x1000, False, e.pid)      # (PROCESS_QUERY_LIMITED_INFORMATION)
            if h:
                buf, n = ctypes.create_unicode_buffer(1024), DWORD(1024)
                if K32.QueryFullProcessImageNameW(h, 0, buf, ctypes.byref(n)):
                    found = os.path.normcase(buf.value) == os.path.normcase(EXE)
                K32.CloseHandle(h)
        more = K32.Process32NextW(snap, ctypes.byref(e))
    K32.CloseHandle(snap)
    return found


# ---- imagens: o Canvas não suaviza bordas, então cantos, ícones e o emblema são PNG feitos aqui
def rgb(c):
    return tuple(int(c[i:i + 2], 16) for i in (1, 3, 5))


def mix(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


def unit(v):
    return 0.0 if v < 0 else 1.0 if v > 1 else v


def png(w, h, rows):
    def chunk(t, d):
        return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    return b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) + \
        chunk(b'IDAT', zlib.compress(b''.join(b'\0' + r for r in rows), 1)) + chunk(b'IEND', b'')


def box_png(w, h, r, top, low=None, line=None, lw=1):
    """Retângulo de cantos redondos; top/low: as cores de cima e de baixo (top None: vazado); line: a borda"""
    r = min(r, w / 2, h / 2)
    n = min(int(max(r, lw)) + 2, w // 2)
    a, b, o = rgb(top or line), rgb(low or top or line), rgb(line or top)
    flat, same, rows = a == b, None, []
    for y in range(h):
        middle = r + lw < y < h - r - lw - 1
        if middle and flat and same:
            rows.append(same)
            continue
        c, px = mix(a, b, y / max(1, h - 1)), []
        for x in range(n + 1):
            qx = abs((x + .5 if x < n else w / 2) - w / 2) - w / 2 + r
            qy = abs(y + .5 - h / 2) - h / 2 + r
            d = math.hypot(max(qx, 0), max(qy, 0)) + min(max(qx, qy), 0) - r
            edge = unit(d + lw + .5) if line else 0
            q = mix(c, o, edge) if top else o
            px.append(bytes((int(q[0] + .5), int(q[1] + .5), int(q[2] + .5), int(255 * unit(.5 - d) * (1 if top else edge)))))
        row = b''.join(px[:n]) + px[n] * (w - 2 * n) + b''.join(reversed(px[:n]))
        if middle and flat:
            same = row
        rows.append(row)
    return png(w, h, rows)


# ícones numa grade de 24: 'l' linha, 'o' anel, 'd' disco, 'e' elipse (o meridiano do globo), 'p' polígono cheio
ICONS = {'play': (('p', (7, 4.5, 19.5, 12, 7, 19.5)),),
         'online': (('o', 12, 12, 9, 2), ('l', 3, 12, 21, 12, 1.8), ('e', 12, 12, 4.2, 9, 1.8)),
         'config': (('l', 3, 6, 21, 6, 2), ('l', 3, 12, 21, 12, 2), ('l', 3, 18, 21, 18, 2), ('d', 15, 6, 3), ('d', 8, 12, 3), ('d', 16, 18, 3)),
         'min': (('l', 7, 13, 17, 13, 1.6),), 'x': (('l', 7.5, 7.5, 16.5, 16.5, 1.7), ('l', 16.5, 7.5, 7.5, 16.5, 1.7)),
         'wait': (('o', 12, 12, 6.5, 1.8),), 'run': (('p', (7, 5, 18.5, 12, 7, 19)),), 'done': (('l', 5, 12.5, 10, 17.5, 2.8), ('l', 10, 17.5, 19, 7, 2.8)),
         'error': (('l', 6.5, 6.5, 17.5, 17.5, 2.8), ('l', 17.5, 6.5, 6.5, 17.5, 2.8)), 'cancel': (('p', (6, 6, 18, 6, 18, 18, 6, 18)),),
         'dot': (('d', 12, 12, 11.4),)}


def seg_dist(x, y, ax, ay, bx, by):
    dx, dy = bx - ax, by - ay
    t = unit(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)) if dx or dy else 0
    return math.hypot(x - ax - t * dx, y - ay - t * dy)


def poly_dist(x, y, p):
    best, inside, n = 1e9, False, len(p) // 2
    for i in range(n):
        ax, ay, bx, by = p[2 * i], p[2 * i + 1], p[(2 * i + 2) % (2 * n)], p[(2 * i + 3) % (2 * n)]
        best = min(best, seg_dist(x, y, ax, ay, bx, by))
        if (ay > y) != (by > y) and x < (bx - ax) * (y - ay) / (by - ay) + ax:
            inside = not inside
    return -best if inside else best


def shape_dist(x, y, q):
    if q[0] == 'l':
        return seg_dist(x, y, *q[1:5]) - q[5] / 2
    if q[0] == 'o':
        return abs(math.hypot(x - q[1], y - q[2]) - q[3]) - q[4] / 2
    if q[0] == 'd':
        return math.hypot(x - q[1], y - q[2]) - q[3]
    if q[0] == 'p':
        return poly_dist(x, y, q[1])
    ex, ey = (x - q[1]) / q[3], (y - q[2]) / q[4]
    e = math.hypot(ex, ey)
    return abs((e - 1) * e / (math.hypot(ex / q[3], ey / q[4]) or 1e-6)) - q[5] / 2 if e else q[3]


def icon_png(name, size, color):
    s, c, rows = 24 / size, bytes(rgb(color)), []
    for j in range(size):
        ds = [min(shape_dist((i + .5) * s, (j + .5) * s, q) for q in ICONS[name]) for i in range(size)]
        rows.append(b''.join(c + bytes((int(255 * unit(.5 - d / s)),)) for d in ds))
    return png(size, size, rows)


def ball_png(size, stars=1, lit=True):
    """A esfera da tela de opções do jogo (ball, em thor/ui_draw.h), de uma a sete estrelas; apagada: ainda não alcançada"""
    top, low, edge, red, shine = ((255, 196, 70), (236, 112, 14), (120, 50, 0), (206, 24, 20), (255, 246, 214)) if lit else \
        ((74, 90, 116), (44, 57, 79), (24, 34, 50), (32, 43, 61), (104, 122, 150))
    at, r = {1: ((0, .03),), 2: ((-.27, .03), (.27, .03)), 3: ((0, -.26), (-.29, .24), (.29, .24)), 4: ((-.25, -.23), (.25, -.23), (-.25, .27), (.25, .27)),
             5: ((0, -.40), (-.40, -.07), (.40, -.07), (-.25, .38), (.25, .38)), 6: ((0, -.44), (-.38, -.20), (.38, -.20), (-.38, .25), (.38, .25), (0, .46)),
             7: ((0, 0), (0, -.48), (-.42, -.24), (.42, -.24), (-.42, .25), (.42, .25), (0, .49))}[stars], {1: .52, 2: .30, 3: .29, 4: .27}.get(stars, .22)
    shapes = [[v for i in range(10) for v in (x + r * (.42 if i % 2 else 1) * math.cos(math.radians(36 * i - 90)),
                                             y + r * (.42 if i % 2 else 1) * math.sin(math.radians(36 * i - 90)))] for x, y in at]
    one, line, rows = 2 / size, max(1.2, size * .035), []
    for j in range(size):
        row, y = bytearray(), (j + .5) * one - 1
        for i in range(size):
            x = (i + .5) * one - 1
            d = (math.hypot(x, y) - 1) / one
            if d > .5:
                row += b'\0\0\0\0'
                continue
            c = mix(mix(top, low, (y + 1) / 2), edge, unit(d + line + .5))
            for (sx, sy), p in zip(at, shapes):
                if abs(x - sx) <= r + one and abs(y - sy) <= r + one:
                    c = mix(c, red, unit(.5 - poly_dist(x, y, p) / one))
            c = mix(c, shine, unit(.5 - (math.hypot(x + .38, y + .46) - .17) / one) * (1 if stars == 1 else .8))
            row += bytes((int(c[0]), int(c[1]), int(c[2]), int(255 * unit(.5 - d))))
        rows.append(bytes(row))
    return png(size, size, rows)


class Letters:
    """As letras dos menus do jogo, do mesmo arquivo que ele usa (font.bin, feito por thor/make_font.py): 95 quadros de 48 x 60,
    4 bits da letra e 4 dela com o contorno. O texto vira uma imagem de 256 cores, os dois valores juntos: mudar a cor é só mudar a paleta."""
    FW, FH, EM, BASE = 48, 60, 42, 46
    KEY = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo-ouuuuypy", "`'^~:o ,`'^:`'^: ~`'^~: /`'^:'  `'^~:o ,`'^:`'^: ~`'^~: /`'^:' :"
    SAME = {'…': '...', '—': '-', '–': '-', '“': '"', '”': '"', '’': "'", '‘': "'", 'ª': 'a', '\xa0': ' '}

    def __init__(self, path):
        with open(path, 'rb') as f:
            self.data = f.read()
        if len(self.data) < 95 + 95 * self.FW * self.FH:
            raise OSError('font.bin')
        self.cells, self.glyphs, self.made = {}, {}, {}

    def clean(self, t):
        t = ''.join(self.SAME.get(c, c) for c in t)
        return ''.join(c if ' ' <= c < '\x7f' or c >= 'À' and c <= 'ÿ' or c in '·º°¡¿\n' else '_' for c in t)

    def cell(self, ch):
        """as duas camadas de uma letra (0 a 1), e quanto ela anda"""
        if ch in self.cells:
            return self.cells[ch]
        FW, FH, code, mark, flip, up = self.FW, self.FH, ord(ch), '', False, 0
        if code >= 0xc0:
            ch, mark = self.KEY[0][code - 0xc0], self.KEY[1][code - 0xc0].strip()
        elif ch in '¡¿':
            ch, flip = '!?'[ch == '¿'], True
        elif ch in 'º°':
            ch, mark = ' ', 'o'
        elif ch == '·':
            ch, up = '.', 11
        at = 95 + (ord(ch) - 32) * FW * FH
        adv, g = self.data[ord(ch) - 32] + (4 if ch == ' ' and mark else 0), self.data[at:at + FW * FH]
        if flip:
            g = bytes(g[(68 - y) * FW + adv + 9 - x] if 0 <= 68 - y < FH and 0 <= adv + 9 - x < FW else 0 for y in range(FH) for x in range(FW))
        if up:
            g = g[up * FW:] + bytes(up * FW)
        if ch == 'i' and mark:
            g = bytes(23 * FW) + g[23 * FW:]
        a, b = [(v >> 4) / 15 for v in g], [(v & 15) / 15 for v in g]
        if mark and mark != '/':
            xs = [i % FW for i, v in enumerate(g) if v >> 4 > 7]
            c, base = (min(xs) + max(xs) + 1) / 2 if xs else 13, 20 if 'a' <= ch <= 'z' else 12
            t = base - 8

            def line(x0, y0, x1, y1):
                for y in range(max(0, int(min(y0, y1)) - 7), min(FH, int(max(y0, y1)) + 8)):
                    for x in range(max(0, int(min(x0, x1)) - 7), min(FW, int(max(x0, x1)) + 8)):
                        e, i = seg_dist(x + .5, y + .5, x0, y0, x1, y1), y * FW + x
                        a[i], b[i] = max(a[i], unit(2.6 - e)), max(b[i], unit(6.2 - e))
            if mark == 'o':
                y = 22 if ch == ' ' else base - 4
                ring = [(c + 3.6 * math.cos(i * math.pi / 4), y + 3.6 * math.sin(i * math.pi / 4)) for i in range(9)]
                for p, q in zip(ring, ring[1:]):
                    line(*p, *q)
            for q in {"'": ((-2, 0, 4, -8),), '`': ((2, 0, -4, -8),), '^': ((-6, 0, 0, -7), (0, -7, 6, 0)), ':': ((-5.5, -2, -5.5, -2), (5.5, -2, 5.5, -2)),
                      '~': ((-8, -1, -4, -5), (-4, -5, 3, -2), (3, -2, 8, -6))}.get(mark, ()):
                line(c + q[0], base + q[1], c + q[2], base + q[3])
            if mark == ',':
                for q in ((1, 45, -.5, 50), (-.5, 50, 3, 53), (3, 53, -3, 56)):
                    line(c + q[0], q[1], c + q[2], q[3])
        self.cells[ch if not (mark or flip or up) else chr(code)] = r = a, b, adv
        return r

    def glyph(self, ch, px):
        """a letra no tamanho pedido, por médias: as linhas de letra * 16 + contorno"""
        if (ch, px) not in self.glyphs:
            FW, FH, k = self.FW, self.FH, px / self.EM
            a, b, adv = self.cell(ch)

            def parts(n):
                out = []
                for i in range(math.ceil(n * k)):
                    p, q = i / k, min(n, (i + 1) / k)
                    out.append([(j, (min(q, j + 1) - max(p, j)) * k) for j in range(int(p), min(n, math.ceil(q)))])
                return out
            cols, rows, layers = parts(FW), parts(FH), []
            for o in (a, b):
                full = [o[y * FW:(y + 1) * FW] for y in range(FH)]
                lay = []
                for ys in rows:
                    line = [sum(v) for v in zip(*([x * w for x in full[y]] if any(full[y]) else [0] * FW for y, w in ys))]
                    lay.append([sum(line[x] * w for x, w in xs) for xs in cols] if any(line) else None)
                layers.append(lay)
            self.glyphs[ch, px] = [bytes(int(unit(f) * 15 + .5) << 4 | int(unit(o) * 15 + .5) for f, o in zip(p or [0] * len(q), q)) if q else b''
                                   for p, q in zip(*layers)]
        return self.glyphs[ch, px]

    def measure(self, t, px):
        return sum(self.cell(c)[2] for c in self.clean(t)) * px / self.EM

    def lines(self, t, px, wide):
        out = []
        for part in t.split('\n'):
            line = ''
            for word in part.split(' '):
                more = line + ' ' + word if line else word
                if wide and line and self.measure(more, px) > wide:
                    out.append(line)
                    more = word
                line = more
            out.append(line)
        return out

    def draw(self, t, px, wide=0, justify='left'):
        """(largura, altura, folga em volta, as linhas de pontos)"""
        key = t, px, wide, justify
        if key not in self.made:
            if len(self.made) > 500:
                self.made.clear()
            k, high, pad = px / self.EM, round(px * 1.3), math.ceil(px * .15) + 1
            lines = self.lines(self.clean(t), px, wide)
            ws = [self.measure(l, px) for l in lines]
            w, h = math.ceil(max(ws + [1])), high * len(lines)
            full, rows = w + 2 * pad, [bytearray(w + 2 * pad) for _ in range(h + 2 * pad)]
            for n, line in enumerate(lines):
                x = pad - 5 * k + (0 if justify == 'left' else (w - ws[n]) / 2)
                top = pad + round(n * high + px * 1.047 - self.BASE * k)
                for ch in line:
                    if ch != ' ':
                        at = max(0, round(x))
                        for j, r in enumerate(self.glyph(ch, px)):
                            if r and 0 <= top + j < len(rows):
                                row = rows[top + j]
                                old = row[at:at + len(r)]
                                if any(old):
                                    r = bytes(max(p >> 4, q >> 4) << 4 | max(p & 15, q & 15) for p, q in zip(old, r))
                                row[at:at + len(old)] = r[:len(old)]
                    x += self.cell(ch)[2] * k
            self.made[key] = w, h, pad, png_table(full, len(rows), rows)
        return self.made[key]


def png_table(w, h, rows):
    """O PNG sem a paleta: o que vem antes e o que vem depois dela"""
    def chunk(t, d):
        return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 3, 0, 0, 0)),
            chunk(b'IDAT', zlib.compress(b''.join(b'\0' + bytes(r) for r in rows), 1)) + chunk(b'IEND', b''), chunk)


TABLES = {}


def color_table(color, chunk):
    """letra * 16 + contorno, na cor pedida: contorno escuro nas letras claras, nenhum nas escuras"""
    if color not in TABLES:
        c, line = rgb(color), rgb(LINE)
        edge, cols, clear = .9 if sum(c) > 300 else 0, bytearray(), bytearray()
        for i in range(256):
            f, o = (i >> 4) / 15, (i & 15) / 15
            u = (1 - f) * o * edge
            a = f + u
            cols += bytes(int(v + .5) for v in (mix(c, line, u / a) if a else c))
            clear.append(int(255 * a + .5))
        TABLES[color] = chunk(b'PLTE', bytes(cols)) + chunk(b'tRNS', bytes(clear))
    return TABLES[color]


class Board(tk.Canvas):
    """O Canvas, com os textos nas letras do jogo: create_text, itemconfig, itemcget e bbox valem para eles como para os outros"""
    def __init__(self, *a, **kw):
        super().__init__(*a, **kw)
        self.words = {}
        try:
            self.letters = Letters(FONT_BIN)
        except OSError:
            self.letters = None          # (sem o arquivo: as letras do Windows)

    def native(self, font):
        return ('Segoe UI Black' if font[1] < -18 else 'Segoe UI Semibold', int(font[1] * .92)) if font[0] == 'IW' else font

    def measure(self, t, font):
        if font[0] == 'IW' and self.letters:
            return self.letters.measure(t, -font[1])
        return int(self.tk.call('font', 'measure', self.native(font), t))

    def create_text(self, x, y, **kw):
        if kw['font'][0] != 'IW' or not self.letters:
            return super().create_text(x, y, **dict(kw, font=self.native(kw['font'])))
        i = self.create_image(x, y, anchor='nw', tags=kw.pop('tags', ()))
        self.words[i] = dict({'text': '', 'fill': TEXT, 'anchor': 'nw', 'width': 0, 'justify': 'left'}, x=x, y=y, **{k: str(v) if k == 'text' else v for k, v in kw.items()})
        self.write(i)
        return i

    def write(self, i):
        d = self.words[i]
        w, h, pad, (head, tail, chunk) = self.letters.draw(d['text'], -d['font'][1], d['width'], d['justify'])
        a = d['anchor']
        x = d['x'] - (w if 'e' in a and a != 'center' else 0 if 'w' in a else w / 2)
        y = d['y'] - (h if 's' in a else 0 if 'n' in a and a != 'center' else h / 2)
        d['pic'], d['box'] = tk.PhotoImage(master=self, data=head + color_table(d['fill'], chunk) + tail, format='png'), (int(x), int(y), int(x) + w, int(y) + h)
        super().itemconfig(i, image=d['pic'])
        self.coords(i, int(x) - pad, int(y) - pad)

    def itemconfig(self, i, **kw):
        d = self.words.get(i)
        if d:
            new = {k: str(kw.pop(k)) if k == 'text' else kw.pop(k) for k in ('text', 'fill', 'font') if k in kw}
            if any(d[k] != v for k, v in new.items()):
                d.update(new)
                self.write(i)
        elif 'font' in kw:
            kw['font'] = self.native(kw['font'])
        if kw:
            super().itemconfig(i, **kw)

    def itemcget(self, i, k):
        return self.words[i][k] if i in self.words and k in ('text', 'fill') else super().itemcget(i, k)

    def bbox(self, *a):
        return self.words[a[0]]['box'] if len(a) == 1 and a[0] in self.words else super().bbox(*a)

    def delete(self, *a):
        super().delete(*a)
        if len(self.words) > 60:
            there = set(self.find_all())
            self.words = {i: d for i, d in self.words.items() if i in there}


def menu_photo(w, h):
    """Os lutadores do menu principal, da foto que o jogo guardou neste computador; w x h pontos RGB por linha, ou None"""
    try:
        with open(MENU_PIC, 'rb') as f:
            b = f.read()
        at, bw, bh, bits = struct.unpack_from('<I', b, 10)[0], *struct.unpack_from('<ii', b, 18), struct.unpack_from('<H', b, 28)[0]
        n, size = bits // 8, abs(bh)
        line = (bw * n + 3) // 4 * 4
        if b[:2] != b'BM' or n not in (3, 4) or bw < 640 or len(b) < at + line * size:
            return None
    except (OSError, struct.error):
        return None
    cw = .492 * bw                       # (a parte da direita, sem a lista nem o balão)
    ch = cw * h / w
    x0, y0 = .508 * bw, .143 * size
    pick = [operator.itemgetter(*(min(bw - 1, int(x0 + (i + d) * cw / w)) for i in range(w))) for d in (.25, .75)]
    out = []
    for j in range(h):
        rs = []
        for d in (.25, .75):
            y = min(size - 1, int(y0 + (j + d) * ch / h))
            q = at + line * (size - 1 - y if bh > 0 else y)
            rs.append(b[q:q + line])
        out.append([[(p + q + r + t) >> 2 for p, q, r, t in zip(*(g(rr[c::n]) for rr in rs for g in pick))] for c in (2, 1, 0)])
    return out


def hero_png(w, h, r, pw):
    """O quadro da página Jogo: a foto à direita, sumindo no azul do painel"""
    a, b, photo, rows = rgb('#2C4364'), rgb('#141F2F'), menu_photo(pw, h), []
    veil = [(lambda q: q * q * (3 - 2 * q))(unit(i / (pw * .34))) for i in range(pw)]
    for y in range(h):
        c = [int(v + .5) for v in mix(a, b, y / (h - 1))]
        row = bytearray(bytes(c + [255]) * w)
        if photo:
            for ch in range(3):
                k = c[ch]
                row[4 * (w - pw) + ch::4] = bytes(int(k + (v - k) * t) for v, t in zip(photo[y][ch], veil))
        e = min(y, h - 1 - y)
        if e <= r:
            for i in range(int(r) + 1):
                al = unit(.5 - (math.hypot(max(0, r - i - .5), max(0, r - e - .5)) - r))
                row[4 * i + 3] = row[4 * (w - 1 - i) + 3] = int(255 * al)
        rows.append(bytes(row))
    return png(w, h, rows), bool(photo)


def game_ready():
    return os.path.isfile(EXE) and os.path.isfile(os.path.join(JOGO, 'disc.iso'))


def fmt_size(n):
    if n is None:
        return ''
    if n >= 1 << 30:
        return ('%.2f GB' % (n / (1 << 30))).replace('.', ',')
    if n >= 1 << 20:
        return ('%.1f MB' % (n / (1 << 20))).replace('.', ',')
    return '%d KB' % max(1, n // 1024)


def fmt_date(s):
    try:
        d, hm = s.split(' ')
        y, m, dd = d.split('-')
        return '%s/%s/%s %s' % (dd, m, y, hm)
    except Exception:
        return s or ''


def files_in(d):
    return [os.path.join(b, f) for b, _, fs in os.walk(d) for f in fs]


def find_isos(extra_iso=None, folder=None):
    """As cópias .iso, a preferida primeiro: a escolhida, as da pasta ISO e as de lugares comuns"""
    out = []
    seen = set()
    def add(path):
        if not path:
            return
        pp = os.path.abspath(path)
        k = pp.lower()
        if k in seen or not os.path.isfile(pp):
            return
        seen.add(k)
        out.append(pp)
    add(extra_iso)
    for d in [folder, ISO_DIR, LAUNCH]:
        try:
            for name in sorted(os.listdir(d)) if d else ():
                if name.lower().endswith('.iso'):
                    add(os.path.join(d, name))
        except OSError:
            pass
    common = [
        r'D:\PS2', r'D:\ISOS', r'D:\ISO', r'D:\Games', r'D:\Jogos', r'D:\ROMS', 'D:\\',
        os.path.join(os.path.expanduser('~'), 'Downloads'),
        os.path.join(os.path.expanduser('~'), 'Desktop'),
        os.path.join(os.path.expanduser('~'), 'Documents'),
    ]
    for d in common:
        try:
            for name in sorted(os.listdir(d)):
                ln = name.lower()
                if not ln.endswith('.iso'):
                    continue
                pp = os.path.join(d, name)
                if any(x in ln for x in ['dragon', 'dbz', 'infinite', 'budokai', 'tenkaichi', 'sparking']):
                    add(pp)
        except OSError:
            pass
    return out


# ---- o servidor de salas
SERVER = 'wss://domestic-reassure-improvise.ngrok-free.dev'   # o padrão do jogo: NP_SERVER em thor/netplay.h


def split_server(s):
    """'host[:porta]' ou 'wss://host' -> (host, porta); ValueError com o motivo (sem porta o jogo usa 7780: runtime/netplay.c)"""
    web = s.startswith('wss://')
    host, _, port = s[6 if web else 0:].partition(':')
    if len(s) > 63:
        raise ValueError('Use no máximo 63 caracteres.')
    if not re.fullmatch(r'[A-Za-z0-9]([A-Za-z0-9.\-]*[A-Za-z0-9])?', host):
        raise ValueError('Use o formato endereço:porta, por exemplo 200.1.2.3:7780, ou wss://endereço.')
    if web:
        if port:
            raise ValueError('Com wss:// não se põe porta.')
        return host, 443
    if ':' in s and not (re.fullmatch('[0-9]{1,5}', port) and 1 <= int(port) <= 65535):
        raise ValueError('A porta do servidor vai de 1 a 65535.')
    return host, int(port or 7780)


PROTO = 6                    # NP_VERSION em runtime/netplay.c: o jogo e o servidor precisam do mesmo
KIT = os.path.join(LAUNCH, 'Conversor', 'kit')     # o pacote do PC vem sem kit/android; o do Android, sem kit/win
FAZ_APK = os.path.isfile(os.path.join(KIT, 'android', 'infinite-world.apk'))
SO_APK = FAZ_APK and not os.path.isdir(os.path.join(KIT, 'win'))
VERSION = '1.9.1'          # a desta cópia (GAME_VERSION em thor/netplay.h é a mesma); as publicadas são as tags do GitHub
REPO = 'Metalzinhooo/dbz-infinite-world-online'
REGIONS = (('', '—'), ('SA', 'SA'), ('NA', 'NA'), ('EU', 'EU'), ('AF', 'AF'), ('AS', 'AS'), ('OC', 'OC'))


def ask_server(s):
    """Pergunta a situação, como o jogo se conecta -> {ms, proto, oldest, players, rooms, lobbies, matches, season, end}; ValueError com o motivo"""
    host, port = split_server(s)
    data, ask = b'', b'STATUS\n'
    try:
        with socket.create_connection((host, port), 5) as c:
            if s.startswith('wss://'):
                c = ssl.create_default_context().wrap_socket(c, server_hostname=host)
                c.sendall(('GET / HTTP/1.1\r\nHost: %s\r\nUser-Agent: InfiniteWorld\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n'
                           'Sec-WebSocket-Version: 13\r\nSec-WebSocket-Key: %s\r\n\r\n' % (host, base64.b64encode(os.urandom(16)).decode())).encode())
                head = b''
                while not head.endswith(b'\r\n\r\n') and len(head) < 8192 and (b := c.recv(1)):
                    head += b
                if b' 101 ' not in head.split(b'\r\n')[0]:
                    raise ValueError('O endereço existe, mas o servidor de salas está desligado.')
                ask = b'\x82' + bytes([0x80 | len(ask)]) + b'\0\0\0\0' + ask      # (um quadro, com a máscara zero)
            t0 = time.perf_counter()
            c.sendall(ask)
            while b'\n' not in data and len(data) < 512:
                left = 5 - (time.perf_counter() - t0)
                if left <= 0:
                    raise TimeoutError
                c.settimeout(left)
                part = c.recv(512)
                if not part:
                    break
                data += part
            ms = round((time.perf_counter() - t0) * 1000)
    except (socket.gaierror, UnicodeError):
        raise ValueError('Endereço não encontrado: ' + host) from None
    except TimeoutError:
        raise ValueError('Sem resposta em 5 segundos. Confira o endereço e se o servidor está ligado.') from None
    except ConnectionRefusedError:
        raise ValueError('O computador responde, mas não há servidor na porta %d.' % port) from None
    except OSError as e:
        raise ValueError('Não consegui conectar: %s' % (e.strerror or e)) from None
    m = re.search(rb'STATUS (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+) (\d+)', data)
    if not m:
        raise ValueError('Responde, mas não diz a situação: é um servidor de salas antigo, ou não é um.')
    return dict(zip(('proto', 'oldest', 'players', 'rooms', 'lobbies', 'matches', 'season', 'end'), map(int, m.groups())), ms=ms)


def parts(v):
    return [int(n) for n in re.findall(r'\d+', v)]


def whats_new(body):
    """O texto da publicação -> (o resumo do título, até 4 novidades), sem a formatação da página"""
    def plain(t):
        t = re.sub(r'!\[[^\]]*\]\([^)]*\)', '', t)
        return re.sub(r'\s+', ' ', re.sub(r'[*`]|<[^>]+>', '', re.sub(r'\[([^\]]*)\]\([^)]*\)', r'\1', t))).strip(' .')
    body = re.sub(r'```.*?```', '', body or '', flags=re.S)
    lines = [l.strip() for l in body.splitlines()]
    first = plain(next((l for l in lines if l and not l.startswith(('#', '!'))), ''))
    items, on = [], False
    for l in lines:
        if l.startswith('#'):
            on = bool(re.search(r'nov|mud|corrig|melhor', l, re.I))
        elif on and re.match(r'[-*] ', l):
            items.append(plain(l[2:]))
        elif on and l.startswith('|') and not re.match(r'^[|:\- ]+$', l):
            items.append(plain([c for c in l.strip('|').split('|') if c.strip()][-1]) if l.strip('| ') else '')
            if len(items) == 1 and re.match(r'Na \d', items[0]):      # (o cabeçalho de uma tabela antes/depois)
                items.pop()
    return (first.split(': ', 1)[1] if re.match(r'.{0,60}v?\d+\.\d+[\d.]*: ', first) else ''), [i for i in items if i][:4]


def newer_release():
    """A versão publicada mais nova que esta -> {v, url, size, sha, title, items}, ou None; ValueError com o motivo"""
    try:
        q = urllib.request.Request('https://api.github.com/repos/%s/releases/latest' % REPO, headers={'User-Agent': 'InfiniteWorld'})
        with urllib.request.urlopen(q, timeout=8) as f:
            d = json.loads(f.read(1 << 20))
        tag = str(d['tag_name']).lstrip('v')
        if parts(tag) <= parts(VERSION) or not re.fullmatch(r'[\d.]{1,15}', tag):
            return None
        up = {'v': tag, 'url': '', 'size': 0, 'sha': ''}
        up['title'], up['items'] = whats_new(d.get('body'))
        for a in d.get('assets') or ():
            url, sha = str(a.get('browser_download_url')), str(a.get('digest') or '')
            if url.endswith('-windows-x64.exe') and url.startswith('https://github.com/%s/releases/download/' % REPO) and re.fullmatch('sha256:[0-9a-f]{64}', sha):
                up.update(url=url, size=int(a['size']), sha=sha[7:])
        return up
    except (OSError, ValueError, KeyError, TypeError, AttributeError, http.client.HTTPException):
        raise ValueError('Não consegui ver as versões no GitHub agora.') from None


class Stopped(Exception):
    pass


def fetch(up, tell, stop):
    """Baixa a versão nova, continuando de onde parou, e confere o SHA-256 -> o arquivo; ValueError com o motivo"""
    to = os.path.join(UPDATE, 'DBZ-Infinite-World-Online-v%s-windows-x64.exe' % up['v'])
    part, tries = to + '.parte', 0

    def size():
        return os.path.getsize(part) if os.path.isfile(part) else 0

    def good(p):
        h = hashlib.sha256()
        with open(p, 'rb') as f:
            while b := f.read(1 << 20):
                h.update(b)
        return h.hexdigest() == up['sha']
    try:
        os.makedirs(UPDATE, exist_ok=True)
        if os.path.isfile(to) and good(to):
            return to
        if size() > up['size']:
            os.remove(part)
    except OSError as e:
        raise ValueError('Não consegui gravar na pasta do launcher: %s.' % (e.strerror or e)) from None
    while (have := size()) < up['size']:
        try:
            q = urllib.request.Request(up['url'], headers=dict({'User-Agent': 'InfiniteWorld'}, **({'Range': 'bytes=%d-' % have} if have else {})))
            with urllib.request.urlopen(q, timeout=20) as f:
                have = have if f.status == 206 else 0
                try:
                    out = open(part, 'ab' if have else 'wb')
                except OSError as e:
                    raise ValueError('Não consegui gravar na pasta do launcher: %s.' % (e.strerror or e)) from None
                with out:
                    while have < up['size'] and (b := f.read(1 << 17)):
                        if stop.is_set():
                            raise Stopped
                        try:
                            out.write(b)
                            out.flush()
                        except OSError as e:
                            raise ValueError('Não consegui gravar a atualização: %s. Veja se há espaço no disco.' % (e.strerror or e)) from None
                        have, tries = have + len(b), 0
                        tell(have)
        except (OSError, http.client.HTTPException):
            pass
        if have < up['size']:                 # (a internet caiu: tenta de novo, do ponto em que estava)
            tries += 1
            if tries > 5:
                raise ValueError('A internet caiu durante o download. O que já baixou ficou guardado: tente de novo.')
            if stop.wait(min(tries, 3)):
                raise Stopped
    try:
        if not good(part):
            os.remove(part)
            raise ValueError('O arquivo chegou com defeito e foi apagado. Nada mudou aqui: tente de novo.')
        os.replace(part, to)
    except OSError as e:
        raise ValueError('Não consegui guardar a atualização: %s.' % (e.strerror or e)) from None
    return to


def tidy_update():
    """O que uma atualização já feita deixou"""
    try:
        for f in os.listdir(UPDATE):
            m = re.fullmatch(r'DBZ-Infinite-World-Online-v([\d.]+)-windows-x64\.exe(\.parte)?', f)
            if m and parts(m[1]) <= parts(VERSION):
                os.remove(os.path.join(UPDATE, f))
        os.rmdir(UPDATE)
    except OSError:
        pass


class Spot:
    """Uma coisa clicável: mouse, foco do teclado e aparência por situação (0 normal, 1 sob o mouse, 2 apertada, 3 desligada)"""
    def __init__(self, app, box, cmd, paint, tag, busy_ok=False, enabled=True, keys=None, entry=None):
        self.app, self.box, self.cmd, self.paint, self.tag = app, box, cmd, paint, tag
        self.busy_ok, self.enabled, self.keys, self.entry = busy_ok, enabled, keys or {}, entry
        self.over = False
        c = app.canvas
        c.tag_bind(tag, '<Enter>', lambda e: self.hover(True))
        c.tag_bind(tag, '<Leave>', lambda e: self.hover(False))
        c.tag_bind(tag, '<Button-1>', lambda e: self.live() and self.paint(2))
        c.tag_bind(tag, '<ButtonRelease-1>', self.release)
        self.look()

    def live(self):
        return self.enabled and (self.busy_ok or not self.app.busy)

    def look(self):
        self.paint(3 if not self.live() else 1 if self.over else 0)

    def hover(self, on):
        self.over = on
        self.app.canvas.config(cursor='hand2' if on and self.live() else '')
        self.look()

    def release(self, e):
        x, y, w, h = (v * self.app.k for v in self.box)
        self.look()
        if self.live() and self.cmd and x <= e.x <= x + w and y <= e.y <= y + h:
            self.cmd()

    def set(self, enabled):
        self.enabled = enabled
        self.look()


class App:
    def __init__(self, root, iso_arg=None):
        self.root = root
        self.root.title('DBZ: Infinite World - Launcher')
        # a escala do Windows, sem passar do tamanho da tela (48: a barra de tarefas)
        sw, sh = root.winfo_screenwidth(), root.winfo_screenheight()
        self.k = max(.6, min(float(root.tk.call('tk', 'scaling')) * .75, sw / W, (sh - 48) / FULL))
        w, h = self.px(W), self.px(FULL)
        self.root.geometry(f'{w}x{h}+{max(0, (sw - w) // 2)}+{max(0, (sh - 48 - h) // 2)}')
        self.root.configure(bg=BG)
        self.root.resizable(False, False)
        self.root.overrideredirect(True)
        self.busy = False
        self.page_name = 'jogo'
        self.state = load_json(STATE, {})
        self.cfg = load_json(CONFIG, {})
        self.mail = queue.Queue()
        self.log_lines = []
        self.job = None
        self.stages = []
        self.error = None
        self.anim_phase = 0.0
        self.cancelling = False
        self.iso_arg = iso_arg
        self._drag = None
        self._last_iso_seen = None
        self.pics, self.sizes = {}, {}
        self.spots = {'bar': [], 'side': [], 'page': []}
        self.entries, self.focus, self.default = [], None, None
        self.uid, self.tab = 0, 'jogo'
        self.proc, self.played, self.came_back = None, 0, True
        self.toast_job, self.toast_pic = None, None
        self.new, self.up = None, None   # a versão mais nova que esta, quando há, e o que se sabe dela
        self.load, self.pop, self.strip_id = {'state': 'idle'}, None, None      # o download dela; a janela dela; o texto da faixa

        self.canvas = Board(root, width=w, height=h, bg=BG, highlightthickness=0, bd=0)
        self.canvas.pack(fill='both', expand=True)
        self.put(0, 0, self.box_pic(W, FULL, 0, *FRAME, 2), tag='back')
        self.put(8, BAR, self.box_pic(W - 16, FULL - BAR - 8, 13, '#1E2C3E', '#141E2C', '#60220A', 2), tag='back')
        for key, fn in (('<Tab>', lambda e: self.move_focus(1)), ('<Shift-Tab>', lambda e: self.move_focus(-1)), ('<Return>', self.key_enter),
                        ('<space>', self.key_space), ('<Escape>', self.key_esc), ('<Left>', lambda e: self.key_side('left')),
                        ('<Right>', lambda e: self.key_side('right'))):
            root.bind(key, fn)
        root.protocol('WM_DELETE_WINDOW', self.close)
        root.iconphoto(False, self.pic(('ball', 64), lambda: ball_png(64)))
        self.old_options()
        self.draw_titlebar()
        self.show('jogo')
        self.root.after(10, self.to_taskbar)
        self.listen()
        self.watch()
        self.root.after(1500, self.look_update)
        self.root.after(400, self.after_update)
        self.root.after(8000, tidy_update)

    # ---- medidas e desenho
    def px(self, v):
        return int(v * self.k + .5)

    def font(self, style):
        return FONTS[style][0], -max(8, self.px(FONTS[style][1]))

    def width(self, t, style):
        key = (style, t)
        if key not in self.sizes:
            if len(self.sizes) > 4000:
                self.sizes.clear()
            self.sizes[key] = self.canvas.measure(t, self.font(style)) / self.k
        return self.sizes[key]

    def fit(self, t, style, w, mid=False):
        """O texto inteiro se couber em w; senão com reticências no fim, ou no meio (caminhos: o começo e o nome aparecem)"""
        t = (t or '').replace('\n', ' ').replace('\t', ' ')
        if self.width(t, style) <= w:
            return t
        cut = (lambda n: t[:n // 2] + '…' + t[len(t) - (n - n // 2):]) if mid else (lambda n: t[:n].rstrip() + '…')
        lo, hi = 0, len(t) - 1
        while lo < hi:
            n = (lo + hi + 1) // 2
            lo, hi = (n, hi) if self.width(cut(n), style) <= w else (lo, n - 1)
        return cut(lo)

    def txt(self, x, y, t, style='b', fill=DIM, anchor='nw', w=None, mid=False, wrap=None, tag='page', justify='left'):
        """w: a largura que o texto pode ocupar numa linha só; wrap: a largura em que ele quebra"""
        if w is not None:
            t = self.fit(t, style, w, mid)
        return self.canvas.create_text(self.px(x), self.px(y), text=t, fill=fill, font=self.font(style), anchor=anchor, tags=tag, justify=justify,
                                       width=self.px(wrap) if wrap else 0)

    def low(self, i):
        return self.canvas.bbox(i)[3] / self.k

    def para(self, x, y, t, w, style='b', fill=DIM, maxh=None):
        """Um parágrafo; devolve onde ele acaba. maxh: o que não couber na altura é cortado"""
        i = self.txt(x, y, t, style, fill, wrap=w)
        if maxh and self.low(i) > y + maxh:
            lo, hi = 0, len(t)
            while lo < hi:
                n = (lo + hi + 1) // 2
                self.canvas.itemconfig(i, text=t[:n].rstrip() + '…')
                lo, hi = (n, hi) if self.low(i) <= y + maxh else (lo, n - 1)
            self.canvas.itemconfig(i, text=t[:lo].rstrip() + '…')
        return self.low(i)

    def pic(self, key, make, keep=True):
        p = self.pics.get(key)
        if p is None:
            p = tk.PhotoImage(master=self.root, data=make(), format='png')
            if keep:
                self.pics[key] = p
        return p

    def box_pic(self, w, h, r, fill, low=None, line=None, lw=1, keep=True):
        a = (max(1, self.px(w)), max(1, self.px(h)), self.px(r), fill, low, line, max(1, self.px(lw)))
        return self.pic(a, lambda: box_png(*a), keep)

    def icon(self, name, size, color):
        a = (name, self.px(size), color)
        return self.pic(a, lambda: icon_png(*a))

    def ball(self, size, stars=1, lit=True):
        a = self.px(size), stars, lit
        return self.pic(('ball',) + a, lambda: ball_png(*a))

    def put(self, x, y, pic, anchor='nw', tag='page'):
        return self.canvas.create_image(self.px(x), self.px(y), image=pic, anchor=anchor, tags=tag)

    def card(self, x, y, w, h, fill=CARD, low=CARDLOW, line=EDGE2, r=14, under=None):
        """under: um item já desenhado: o cartão vai para trás dele (quando a altura só se sabe depois do conteúdo)"""
        i = self.put(x, y, self.box_pic(w, h, r, fill, low, line, 2))
        if under:
            self.canvas.tag_lower(i, under)

    def rule(self, x, y, w):
        self.canvas.create_line(self.px(x), self.px(y), self.px(x + w), self.px(y), fill=EDGE, tags='page')

    def head(self, title, sub, color=TEXT):
        """O título da página; devolve onde começa o conteúdo"""
        self.ribbon()
        self.txt(X0 + 22, TOP + 7, title, 'h2', HOT if color == TEXT else color, w=CW - 44)
        self.txt(X0 + 22, TOP + 36, sub, 's', SOFT, w=CW - 44)
        return TOP + 74

    def ribbon(self):
        self.card(X0, TOP, CW, 64, '#2F4666', '#1B2A3F', EDGE2)

    # ---- controles
    def spot(self, group, *a, **kw):
        s = Spot(self, *a, **kw)
        self.spots[group].append(s)
        return s

    def new_tag(self):
        self.uid += 1
        return 'u%d' % self.uid

    def button(self, x, y, text, cmd, kind='sec', w=None, h=38, style='bb', icon=None, busy_ok=False, enabled=True):
        """w None: o texto mais as margens. O lugar que ele ocupa fica em .box"""
        isz = 16 if h < 46 else 20
        tw = self.width(text, style) + (isz + 8 if icon else 0)
        w = w or math.ceil(tw + 2 * (18 if h < 46 else 26))
        tag, c = self.new_tag(), self.canvas
        tx = x + (w - tw) / 2
        bg = c.create_image(self.px(x), self.px(y), anchor='nw', tags=('page', tag))
        ic = c.create_image(self.px(tx), self.px(y + h / 2), anchor='w', tags=('page', tag)) if icon else None
        ti = self.txt(tx + (isz + 8 if icon else 0), y + h / 2, text, style, TEXT, 'w', tag=('page', tag))

        def paint(st):
            a, b, line, fg = KINDS[kind][st]
            c.itemconfig(bg, image=self.box_pic(w, h, 10, a, b, line))
            c.itemconfig(ti, fill=fg)
            if ic:
                c.itemconfig(ic, image=self.icon(icon, isz, fg))
        return self.spot('page', (x, y, w, h), cmd, paint, tag, busy_ok=busy_ok, enabled=enabled)

    def buttons(self, x, y, items, right=False, h=38):
        """Uma fila de (texto, comando[, tipo]), cada um com a sua largura. right: x é o fim. Devolve o outro lado"""
        ws = [math.ceil(self.width(t[0], 'bb') + 36) for t in items]
        at = left = x - sum(ws) - 10 * (len(ws) - 1) if right else x
        for t, w in zip(items, ws):
            self.button(at, y, *t, w=w, h=h)
            at += w + 10
        return left if right else at

    def choice(self, xr, cy, opts, cur, cmd, h=34):
        """Uma escolha entre poucas, todas à vista; acaba em xr. cmd(valor) False: não mudou. Devolve onde começa"""
        c, tag = self.canvas, self.new_tag()
        ws = [math.ceil(self.width(t, 'sb') + 24) for _, t in opts]
        full = sum(ws) + 6
        x, y = xr - full, cy - h / 2
        xs = [x + 3 + sum(ws[:i]) for i in range(len(ws))]
        st = {'at': next((i for i, o in enumerate(opts) if o[0] == cur), 0)}
        self.put(x, y, self.box_pic(full, h, 9, INNER, None, EDGE2), tag=('page', tag))
        pill = c.create_image(0, 0, anchor='nw', tags=('page', tag))
        ids = [self.txt(xs[i] + ws[i] / 2, cy, t, 'sb', DIM, 'center', tag=('page', tag)) for i, (_, t) in enumerate(opts)]

        def paint(_=0, over=-1):
            at = st['at']
            c.coords(pill, self.px(xs[at]), self.px(y + 3))
            c.itemconfig(pill, image=self.box_pic(ws[at], h - 6, 7, *BLUE))
            for j, t in enumerate(ids):
                c.itemconfig(t, fill=TEXT if j in (at, over) else DIM)

        def pick(i):
            if 0 <= i < len(opts) and i != st['at'] and cmd(opts[i][0]) is not False and c.find_withtag(pill):
                st['at'] = i
                paint()

        def under(e):
            return max(i for i in range(len(xs)) if i == 0 or xs[i] * self.k <= e.x)
        self.spot('page', (x, y, full, h), None, paint, tag, keys={'left': lambda: pick(st['at'] - 1), 'right': lambda: pick(st['at'] + 1)})
        c.tag_bind(tag, '<Motion>', lambda e: paint(over=under(e)))
        c.tag_bind(tag, '<ButtonRelease-1>', lambda e: pick(under(e)), add='+')
        return x

    def switch(self, xr, cy, on, cmd):
        c, tag, st = self.canvas, self.new_tag(), {'on': bool(on)}
        x, y = xr - 46, cy - 13
        bg = c.create_image(self.px(x), self.px(y), anchor='nw', tags=('page', tag))
        knob = c.create_image(0, 0, tags=('page', tag))

        def paint(s=0):
            a, b, line = BLUE if st['on'] else (INNER, None, GOLD[0] if s == 1 else EDGE2)
            c.itemconfig(bg, image=self.box_pic(46, 26, 13, a, b, line))
            c.itemconfig(knob, image=self.icon('dot', 18, TEXT if st['on'] else TEXT if s == 1 else DIM))
            c.coords(knob, self.px(x + (33 if st['on'] else 13)), self.px(cy))

        def flip():
            if cmd(not st['on']) is not False:
                st['on'] = not st['on']
                paint(1)
        self.spot('page', (x, y, 46, 26), flip, paint, tag, keys={'left': lambda: st['on'] and flip(), 'right': lambda: st['on'] or flip()})
        return x

    def entry(self, x, cy, w, value, limit, upper=False, h=36):
        """Um campo de texto; devolve a StringVar"""
        tag, var = self.new_tag(), tk.StringVar(self.root, value)
        off, on = self.box_pic(w, h, 9, INNER, None, EDGE2), self.box_pic(w, h, 9, INNER, None, ORANGE)
        bg = self.put(x, cy - h / 2, off, tag=('page', tag))
        e = tk.Entry(self.canvas, textvariable=var, bg=INNER, fg=TEXT, insertbackground=ORANGE, selectbackground=EDGE2, selectforeground=TEXT,
                     relief='flat', bd=0, highlightthickness=0, font=self.font('entry'))
        self.canvas.create_window(self.px(x + 12), self.px(cy), window=e, anchor='w', width=self.px(w - 24), tags='page')

        def tidy(*_):
            v = (var.get().upper() if upper else var.get())[:limit]
            if v != var.get():
                var.set(v)
        var.trace_add('write', tidy)
        s = self.spot('page', (x, cy - h / 2, w, h), e.focus_set, lambda st: None, tag, entry=e)

        def focus(ev):
            self.focus = s
            self.ring()
            self.canvas.itemconfig(bg, image=on)
        e.bind('<FocusIn>', focus)
        e.bind('<FocusOut>', lambda ev: self.canvas.itemconfig(bg, image=off))
        self.entries.append(e)
        return var

    def row(self, x, y, w, title, desc, control, h, mid=False):
        """Uma opção: o controle à direita, e o texto no que sobrar. control(xr, cy) devolve onde o controle começa"""
        self.put(x - 12, y + 3, self.box_pic(w + 24, h - 6, 6, CELL))
        self.put(x + 10, y + h / 2, self.ball(22), 'center')
        room, x = control(x + w, y + h / 2) - x - 52, x + 32
        self.txt(x, y + h / 2 + 1, title, 'bb', TEXT, 'sw', w=room)
        return self.txt(x, y + h / 2, desc, 's', DIM, w=room, mid=mid)

    # ---- teclado
    def ring(self):
        self.canvas.delete('ring')
        s = self.focus
        if s and not s.entry:
            x, y, w, h = s.box
            self.put(x - 4, y - 4, self.box_pic(w + 8, h + 8, 13, None, None, '#FFE98A', 2), tag='ring')
            self.canvas.tag_lower('ring', s.tag)

    def move_focus(self, d):
        spots = [s for g in ('page', 'side') for s in self.spots[g] if s.live()]
        if spots:
            s = spots[(spots.index(self.focus) + d if self.focus in spots else 0 if d > 0 else -1) % len(spots)]
            (s.entry or self.canvas).focus_set()
            if s.entry:
                s.entry.select_range(0, 'end')
            self.focus = s
            self.ring()
        return 'break'

    def key_enter(self, e=None):
        s = self.focus
        if s and not s.entry:
            if s.live() and s.cmd:
                s.cmd()
        elif self.default and not self.busy:
            self.default()

    def key_space(self, e=None):
        if self.focus and not self.focus.entry:
            self.key_enter()

    def key_side(self, k):
        if self.focus and k in self.focus.keys:
            self.focus.keys[k]()

    def key_esc(self, e=None):
        if self.focus:
            self.focus = None
            self.canvas.focus_set()
            self.ring()
        elif self.page_name != 'jogo':
            self.show('jogo')

    # ---- a moldura da janela
    def draw_titlebar(self):
        c = self.canvas
        self.put(0, 0, self.box_pic(W, BAR - 6, 0, '#FF9A48', '#F0681C'), tag='grip')
        self.put(0, 0, self.box_pic(W, 2, 0, '#FFC890'), tag='grip')
        for i in range(8):                # (as faixas inclinadas, cada vez mais finas)
            x, t = 330 + 42 * i, 26 - 3.1 * i
            c.create_polygon([self.px(v) for v in (x + 16, 2, x + 16 + t, 2, x + t, BAR - 7, x, BAR - 7)], fill='#FB8636' if i % 2 else '#FF944A', outline='', tags='grip')
        self.put(28, BAR / 2 - 2, self.ball(28, 4), 'center', 'grip')
        a = self.txt(50, BAR / 2 - 2, 'INFINITE WORLD', 'bar', TEXT, 'w', tag='grip')
        a = self.txt(c.bbox(a)[2] / self.k + 7, BAR / 2 - 2, 'ONLINE', 'bar', '#FFE45C', 'w', tag='grip')
        self.title_end = c.bbox(a)[2] / self.k
        for j, (name, cmd, kind) in enumerate((('min', self.minimize, 'sec'), ('x', self.close, 'x'))):
            x, tag = W - 92 + j * 42, self.new_tag()
            r = c.create_image(self.px(x), self.px(7), anchor='nw', tags=tag)
            g = c.create_image(self.px(x + 18), self.px(BAR / 2 - 1), tags=tag)

            def paint(st, r=r, g=g, name=name, kind=kind):
                k = (('#33435C', '#1E2B3E', '#0D141E'), KINDS['sec'][1], KINDS['sec'][2], ('#33435C', '#1E2B3E', '#0D141E'))[st] if kind == 'sec' else (('#D8323A', '#9A1420', '#4A0A08'), ('#FF857C', '#D22F3A', GOLD[0]), ('#A81C28', '#8A121E', '#4A0A08'), ('#D8323A', '#9A1420', '#4A0A08'))[st]
                c.itemconfig(r, image=self.box_pic(36, 29, 8, k[0], k[1], k[2]))
                c.itemconfig(g, image=self.icon(name, 22, TEXT))
            self.spot('bar', (x, 7, 36, 29), cmd, paint, tag, busy_ok=True)
        self.put(28, H - 12, self.box_pic(W - 56, 1, 0, EDGE2), tag='foot')
        self.txt(W - 30, H + 7, 'Versão %s' % VERSION, 's', DIM, 'e', tag='foot')
        c.tag_bind('grip', '<ButtonPress-1>', self._start_drag)
        c.tag_bind('grip', '<B1-Motion>', self._do_drag)
        c.tag_bind('grip', '<ButtonRelease-1>', self._end_drag)
        c.create_rectangle(0, 0, self.px(W) - 1, self.px(FULL) - 1, outline='#4A1602', tags='frame')

    def toast(self, text, color=GREEN):
        """Um aviso curto na barra do título, onde não cobre nada"""
        self.canvas.delete('toast')
        x = W - 108
        i = self.txt(x - 14, BAR / 2 - 1, text, 'sb', color, 'e', w=x - self.title_end - 50, tag=('toast', 'grip'))
        left = self.canvas.bbox(i)[0] / self.k - 14
        self.toast_pic = self.box_pic(x - left, 28, 14, '#1B2738', '#0D141E', '#0D141E', keep=False)
        self.canvas.tag_lower(self.put(left, BAR / 2 - 15, self.toast_pic, tag=('toast', 'grip')), i)
        if self.toast_job:
            self.root.after_cancel(self.toast_job)
        self.toast_job = self.root.after(6000, lambda: self.canvas.delete('toast'))

    def _start_drag(self, e):
        self._drag = (e.x_root, e.y_root, self.root.winfo_x(), self.root.winfo_y())

    def _do_drag(self, e):
        if not self._drag:
            return
        x0, y0, wx, wy = self._drag
        self.root.geometry(f'+{wx + (e.x_root - x0)}+{wy + (e.y_root - y0)}')

    def _end_drag(self, e):
        self._drag = None

    def hwnd(self):
        return int(self.root.wm_frame(), 16)

    def to_taskbar(self):
        """Janela sem moldura não tem botão na barra de tarefas: WS_EX_APPWINDOW dá um, e WS_MINIMIZEBOX o faz minimizar"""
        if U32:
            h = self.hwnd()
            U32.ShowWindow(h, 0)
            U32.SetWindowLongW(h, -20, U32.GetWindowLongW(h, -20) & ~0x80 | 0x40000)
            U32.SetWindowLongW(h, -16, U32.GetWindowLongW(h, -16) | 0x20000)
            U32.ShowWindow(h, 5)
            self.root.focus_force()

    def minimize(self):
        if U32:
            U32.ShowWindow(self.hwnd(), 6)

    def restore(self):
        if U32 and U32.IsIconic(self.hwnd()):
            U32.ShowWindow(self.hwnd(), 9)

    def close(self):
        if self.busy:
            if not messagebox.askyesno('Sair', 'O build está em andamento. Cancelar e sair?'):
                return
            if self.job:
                self.job.cancel()
        self.root.destroy()

    def sidebar(self):
        c = self.canvas
        c.delete('sidebar')
        self.spots['side'] = []
        tabs = (('jogo', 'Jogo', 'play'), ('online', 'Online', 'online'), ('config', 'Configurações', 'config'))[:1 if SO_APK else None]
        w, h, y = 200, 42, BAR + 16
        self.put(X0, y - 6, self.box_pic(len(tabs) * (w + 6) + 6, h + 12, 9, CELL), tag='sidebar')
        for i, (key, label, icon) in enumerate(tabs):
            x, tag, here = X0 + 6 + i * (w + 6), 'nav_' + key, self.page_name == key
            tx = x + (w - self.width(label, 'bb') - 28) / 2
            bg = c.create_image(self.px(x), self.px(y), anchor='nw', tags=('sidebar', tag))
            ic = c.create_image(self.px(tx + 10), self.px(y + h / 2), tags=('sidebar', tag))
            ti = self.txt(tx + 28, y + h / 2, label, 'bb', TEXT, 'w', tag=('sidebar', tag))

            def paint(st, bg=bg, ic=ic, ti=ti, icon=icon, here=here):
                a, b, line, fg = KINDS['on' if here else 'sec'][st]
                c.itemconfig(bg, image=self.box_pic(w, h, 8, a, b, '#FFCE3C' if here else line, 2 if here else 1))
                c.itemconfig(ic, image=self.icon(icon, 20, fg))
                c.itemconfig(ti, fill=fg)
            self.spot('side', (x, y, w, h), lambda k=key: self.show(k), paint, tag)
        for i in range(7):                # (as sete, na outra ponta)
            self.put(X1 - 14 - (6 - i) * 34, y + h / 2, self.ball(28, i + 1), 'center', 'sidebar')

    def clear_page(self):
        self.canvas.config(cursor='')
        self.canvas.delete('page', 'ring', 'toast')
        for e in self.entries:
            e.destroy()
        self.entries, self.focus, self.default, self.spots['page'] = [], None, None, []

    def show(self, name):
        if self.busy and name not in ('build',):
            return
        self.page_name = name
        self.clear_page()
        self.canvas.focus_set()
        self.sidebar()
        {'jogo': self.draw_jogo, 'online': self.draw_online, 'config': self.draw_config, 'build': self.draw_build,
         'done': self.draw_done, 'failed': self.draw_failed}[name]()
        self.hints()
        self.canvas.tag_raise('frame')

    def hints(self):
        """O que as teclas fazem, na barra de baixo"""
        self.canvas.delete('hint')
        keys = [('Tab', 'próximo'), ('Enter', 'confirmar')]
        if self.page_name not in ('jogo', 'build'):
            keys.append(('Esc', 'voltar'))
        if self.page_name in ('config', 'online'):
            keys.append(('Setas', 'mudar opção'))
        at = X0
        for key, what in keys:
            at = self.canvas.bbox(self.txt(at, H + 7, '%s: %s' % (key, what), 's', DIM, 'w', tag='hint'))[2] / self.k + 26

    def hero(self, y, h):
        """O quadro grande da página Jogo; devolve a largura livre para o texto"""
        a = self.px(CW), self.px(h), self.px(16), self.px(h * 1.86)
        key = ('hero', os.path.getmtime(MENU_PIC) if os.path.isfile(MENU_PIC) else 0) + a
        if key not in self.pics:
            data, self.photo = hero_png(*a)
            self.pic(key, lambda: data)
        self.put(X0, y, self.pics[key])
        if not self.photo:               # (o jogo ainda não guardou a foto: as sete esferas)
            for i, (dx, dy) in enumerate(((0, 0), (0, -1), (-.87, -.5), (.87, -.5), (-.87, .5), (.87, .5), (0, 1))):
                self.put(X1 - 190 + 86 * dx, y + h / 2 + 82 * dy, self.ball(74, (7, 1, 2, 3, 4, 5, 6)[i]), 'center')
        self.put(X0, y, self.box_pic(CW, h, 16, None, None, FRAME[0], 3))
        return CW - h * 1.86 * .86 - 34

    # ---- página Jogo
    def isos(self):
        return find_isos(self.iso_arg or self.cfg.get('iso'), self.cfg.get('iso_dir'))

    def draw_jogo(self):
        iso = next(iter(self.isos()), None)
        self._last_iso_seen = iso
        if SO_APK:
            self.draw_so_apk(iso)
            return
        ok, y, h = game_ready(), TOP, 274
        old = ok and self.state.get('built') and self.state.get('version', '1.6.1') != VERSION
        if self.new:
            y, h = self.update_strip(y) + 10, 262
        x, room = X0 + 34, self.hero(y, h)
        if old:
            tag, color, sub = 'COMPILE DE NOVO', HOT, 'O jogo que está aqui é de outra versão. Compile para ter a %s e jogar online.' % VERSION
        elif ok:
            tag, color = 'PRONTO PARA JOGAR', GREEN
            sub = 'Versão ONLINE compilada em ' + fmt_date(self.state['built']) + '.' if self.state.get('built') else 'Versão ONLINE instalada.'
        elif iso:
            tag, color, sub = 'FALTA COMPILAR', HOT, 'O executável é gerado aqui, a partir do seu .iso. O primeiro build leva alguns minutos.'
        else:
            tag, color, sub = 'FALTA O .ISO', HOT, 'Coloque sua cópia do jogo (USA, SLUS-21842) na pasta ISO ou escolha o arquivo.'
        self.txt(x, y + 32, tag, 'tag', color)
        self.txt(x, y + 54, 'Dragon Ball Z', 'h1', TEXT, w=room)
        self.txt(x, y + 91, 'Infinite World Online', 'h2', HOT, w=room)
        self.para(x, y + 131, sub, room, 'b', SOFT, maxh=44)
        by = y + h - 84
        if ok:
            again = old and iso
            self.default = (lambda: self.start_build(iso)) if again else self.play
            b = self.button(x, by, 'Compilar a ' + VERSION if again else 'Iniciar jogo', self.default, 'pri', h=50, style='go', icon=None if again else 'play').box
            if iso:
                self.button(b[0] + b[2] + 12, by, 'Iniciar assim' if again else 'Compilar de novo', self.play if again else lambda: self.start_build(iso), h=50)
        else:
            self.default = (lambda: self.start_build(iso)) if iso else self.pick
            self.button(x, by, 'Compilar versão ONLINE' if iso else 'Escolher .iso', self.default, 'pri', h=50, style='go')

        y += h + 12
        self.card(X0, y, CW, 96)
        items = ((('Escolher .iso', self.pick),) if iso or ok else ()) + (('Abrir pasta ISO', self.open_iso_dir),)
        x, room = X0 + 24, self.buttons(X1 - 24, y + 29, items, right=True) - X0 - 24 - 24
        tag, name, where = 'SUA CÓPIA DO JOGO', 'Nenhum .iso encontrado', 'Procuro em ' + (self.cfg.get('iso_dir') or ISO_DIR)
        if iso:
            name, where = os.path.basename(iso), os.path.dirname(iso)
            try:
                tag += '  ·  ' + fmt_size(os.path.getsize(iso))
            except OSError:
                pass
        self.txt(x, y + 12, tag, 'tag', CYAN, w=room)
        self.txt(x, y + 36, name, 'bb', TEXT, w=room, mid=True)
        self.txt(x, y + 60, where, 's', DIM, w=room, mid=True)

        y += 108
        h = H - 24 - y
        self.card(X0, y, CW, h)
        self.txt(x, y + 16, 'CONTROLES DO TECLADO', 'tag', CYAN)
        self.txt(X1 - 24, y + 15, 'Para mudar: F1 no jogo, aba Controles.', 's', DIM, 'ne')
        keys = (('Setas', 'Direcional'), ('W A S D', 'Analógico'), ('F11', 'Tela cheia'),
                ('J', 'Quadrado'), ('K', 'X'), ('I', 'Triângulo'), ('L', 'Círculo'), ('Q  E', 'L1, R1'), ('U  O', 'L2, R2'),
                ('Enter', 'START'), ('Backspace', 'SELECT'), ('F1', 'Configurações'))
        cols = 4
        cw, rh = (CW - 48) / cols, (h - 54) / 3
        for i, (key, what) in enumerate(keys):
            kx, cy, kw = x + i // 3 * cw, y + 44 + (i % 3 + .5) * rh, self.width(key, 'sb') + 20
            self.put(kx, cy - 13, self.box_pic(kw, 26, 7, *KINDS['sec'][0][:3]))
            self.txt(kx + kw / 2, cy, key, 'sb', TEXT, 'center')
            self.txt(kx + kw + 10, cy, what, 's', SOFT, 'w', w=cw - kw - 22)

    def update_strip(self, y):
        """Há uma versão nova: a faixa fica até a pessoa trocar. Devolve onde acaba"""
        self.put(X0, y, self.box_pic(CW, 46, 10, '#FF8A34', '#D8480C', '#FFD27A', 2))
        self.strip_id = self.txt(X0 + 20, y + 23, self.strip_text(), 'bb', '#FFFFFF', 'w', w=CW - 260)
        self.button(X1 - 176, y + 6, {'down': 'Ver download', 'ready': 'Instalar'}.get(self.load['state'], 'Atualizar'), self.open_update, w=168, h=34)
        return y + 46

    def strip_text(self):
        return {'down': 'Baixando a versão %s: %d%%' % (self.new, self.load.get('got', 0) * 100 // max(1, (self.up or {}).get('size', 0))),
                'ready': 'A versão %s está baixada e pronta para instalar.' % self.new}.get(self.load['state'], 'Saiu a versão %s. Atualize para jogar online.' % self.new)

    # ---- a atualização
    def open_update(self):
        """A janela da versão nova. Uma pasta que não veio do .exe único (ou o pacote do Android) só tem a página para baixar"""
        if SO_APK or not (self.up and self.up['url']) or not os.path.isfile(MARK):
            self.open_releases()
        elif not self.pop:
            self.pop = UpdateWindow(self)

    def load_changed(self):
        if self.pop:
            self.pop.draw()
        if self.page_name == 'jogo' and not self.busy:
            self.show('jogo')

    def start_load(self):
        if self.load['state'] == 'down':
            return
        up, stop = self.up, threading.Event()
        self.load = load = {'state': 'down', 'got': 0, 'stop': stop, 'seen': []}

        def tell(n):
            load['got'] = n
        self.work(lambda: fetch(up, tell, stop), lambda p: self.load_done(load, p), lambda e: self.load_failed(load, e))
        self.load_changed()
        self.load_tick(load)

    def load_tick(self, load):
        """O andamento, quatro vezes por segundo"""
        if self.load is not load or load['state'] != 'down':
            return
        now = time.time()
        load['seen'] = [s for s in load['seen'] if now - s[0] < 6] + [(now, load['got'])]
        if self.pop:
            self.pop.progress()
        if self.page_name == 'jogo' and not self.busy and self.strip_id:
            self.set_text(self.strip_id, self.strip_text())
        self.root.after(250, lambda: self.load_tick(load))

    def load_done(self, load, path):
        load.update(state='ready', path=path)
        if self.pop and not self.busy and not game_running():      # (a pessoa está olhando: segue direto)
            self.pop.draw()
            self.root.after(900, lambda: self.pop and self.install())
        else:
            self.load_changed()
            if not self.busy:
                self.open_update()

    def load_failed(self, load, e):
        load.update(state='idle' if isinstance(e, Stopped) else 'error', error=str(e))
        self.load_changed()
        if load['state'] == 'error' and not self.pop:
            self.toast('A atualização parou. Clique em Atualizar para continuar.', RED)

    def install(self):
        """Passa a vez ao .exe da versão nova: ele espera este launcher fechar, troca os arquivos e o abre de novo"""
        if self.load['state'] != 'ready':
            return
        if self.busy or game_running():
            self.load['note'] = 'Espere o jogo terminar de compilar.' if self.busy else 'Feche o jogo primeiro e clique em Instalar.'
            self.load_changed()
            return
        self.state['atualizando'] = self.new
        save_json(STATE, self.state)
        env = {k: v for k, v in os.environ.items() if not k.upper().startswith(('_PYI', '_MEI', 'TCL_', 'TK_'))}
        try:
            subprocess.Popen([self.load['path'], '--atualizar', LAUNCH, str(os.getpid())], cwd=os.environ.get('SystemRoot') or None, env=env)
        except OSError as e:
            self.state.pop('atualizando', None)
            save_json(STATE, self.state)
            self.load.update(state='error', error='O Windows não deixou abrir o instalador: %s.' % (e.strerror or e))
            self.load_changed()
            return
        self.root.destroy()

    def after_update(self):
        """A primeira vez depois da troca: diz como foi e já compila o jogo na versão nova"""
        v = self.state.pop('atualizando', None)
        if not v:
            return
        save_json(STATE, self.state)
        if parts(v) != parts(VERSION):
            self.toast('A %s não foi instalada. Você continua na %s.' % (v, VERSION), RED)
            return
        iso = next(iter(self.isos()), None)
        if iso and builder and game_ready() and not game_running():
            self.start_build(iso)
            self.toast('Launcher na %s. Compilando o jogo…' % VERSION)
        else:
            self.toast('Pronto: você está na versão %s.' % VERSION)

    def open_releases(self):
        os.startfile('https://github.com/%s/releases/latest' % REPO)

    def draw_so_apk(self, iso):
        """O pacote do Android: daqui so sai o .apk"""
        apk = os.path.join(JOGO, builder.APK_NAME) if builder else ''
        ok = os.path.isfile(apk)
        y, h = TOP, 274
        if self.new:
            y, h = self.update_strip(y) + 10, 262
        x, room = X0 + 34, self.hero(y, h)
        self.txt(x, y + 32, 'VERSÃO PARA CELULAR' if iso else 'FALTA O .ISO', 'tag', GREEN if ok else HOT)
        self.txt(x, y + 54, 'Dragon Ball Z', 'h1', TEXT, w=room)
        self.txt(x, y + 91, 'Infinite World Online', 'h2', HOT, w=room)
        self.para(x, y + 131, 'O .apk está pronto. Gere de novo se trocar de versão.' if ok else 'O .apk é gerado aqui, a partir do seu .iso. Leva uns 10 minutos na primeira vez.' if iso
                  else 'Coloque sua cópia do jogo (USA, SLUS-21842) na pasta ISO ou escolha o arquivo.', room, 'b', SOFT, maxh=44)
        make = (lambda: self.start_build(iso, True)) if iso else self.pick
        self.default = (lambda: self.open_path(JOGO)) if ok else make
        b = self.button(x, y + h - 84, 'Abrir pasta do .apk' if ok else 'Gerar .apk' if iso else 'Escolher .iso', self.default, 'pri', h=50, style='go').box
        if ok and iso:
            self.button(b[0] + b[2] + 12, y + h - 84, 'Gerar de novo', make, h=50)
        y += h + 12
        self.card(X0, y, CW, 96)
        right = self.buttons(X1 - 24, y + 29, ((('Escolher .iso', self.pick),) if iso else ()) + (('Abrir pasta ISO', self.open_iso_dir),), right=True)
        room = right - X0 - 24 - 24
        self.txt(X0 + 24, y + 14, 'SUA CÓPIA DO JOGO', 'tag', CYAN, w=room)
        self.txt(X0 + 24, y + 34, os.path.basename(iso) if iso else 'Nenhum .iso encontrado', 'bb', TEXT, w=room, mid=True)
        self.txt(X0 + 24, y + 57, os.path.dirname(iso) if iso else 'Procuro em ' + (self.cfg.get('iso_dir') or ISO_DIR), 's', DIM, w=room, mid=True)
        y += 108
        self.card(X0, y, CW, H - 24 - y)
        self.txt(X0 + 24, y + 16, 'DEPOIS, NO CELULAR (ANDROID 9 OU MAIS NOVO, 64 BITS)', 'tag', CYAN)
        self.para(X0 + 24, y + 44, '1. Copie para ele o .apk e o seu .iso, na pasta Downloads.\n2. Abra o .apk, aceite instalar e escolha o .iso. É só na primeira vez.\n'
                  '3. O .apk leva o código do jogo: é só seu, não publique nem mande para ninguém.', CW - 48, 'b', SOFT, maxh=100)

    def pick(self):
        p = filedialog.askopenfilename(title='Escolha sua cópia do jogo (.iso)', filetypes=[('ISO de PS2', '*.iso'), ('Todos', '*.*')])
        if p:
            self.iso_arg = None
            self.set_cfg('iso', os.path.normpath(p))
            self.show(self.page_name)

    def open_path(self, p, make=False):
        try:
            if make:
                os.makedirs(p, exist_ok=True)
            os.startfile(p)
        except OSError:
            messagebox.showerror('Abrir', 'Não consegui abrir:\n' + p)

    def open_iso_dir(self):
        self.open_path(self.cfg.get('iso_dir') or ISO_DIR, True)

    def open_jogo_dir(self):
        self.open_path(JOGO, True)

    # ---- abrir o jogo
    def play(self):
        if not game_ready():
            messagebox.showerror('Jogo', 'O jogo ainda não foi compilado (ou os arquivos foram apagados).')
            return
        if time.time() - self.played < 3:      # (dois cliques: um jogo só)
            return
        self.played = time.time()
        try:
            self.proc = subprocess.Popen([EXE], cwd=JOGO, env=dict(os.environ, **({} if os.path.isfile(MENU_PIC) else {'IW_MENU_PHOTO': MENU_PIC}),
                                                                         **({} if self.cfg.get('close_on_play', False) else {'IW_LAUNCHER': '1'})))      # (IW_LAUNCHER: este launcher continua aberto)
        except Exception as e:
            messagebox.showerror('Jogo', f'Não consegui abrir o jogo: {e}')
            return
        self.came_back = False
        self.toast('Abrindo o jogo…')
        self.out_of_the_way()

    def old_options(self):
        """Até a versão 1.3 o launcher guardava estas opções: passam uma vez para o arquivo do jogo"""
        env, window, have, new = self.cfg.get('env') or {}, self.cfg.get('window'), read_kv(GAME_CONFIG), {}
        if not env and not window:
            return
        for k, key in (('IW_WIDE', 'wide'), ('IW_GRADE', 'colours')):
            if env.get(k):
                new[key] = env[k]
        new.update({'1': {'resolution': '0'}, '4': {'resolution': '5'}}.get(env.get('IW_RES'), {}))
        new.update({'cheia': {'fullscreen': '1'}, '1280x720': {'window': '1'}}.get(window, {}))
        try:
            new = {k: v for k, v in new.items() if k not in have}
            if new:
                os.makedirs(JOGO, exist_ok=True)
                write_kv(GAME_CONFIG, new)
            self.set_cfg('env', None)
            self.set_cfg('window', None)
        except OSError:
            pass

    def out_of_the_way(self):
        if self.proc.poll() is None:
            if self.cfg.get('close_on_play', False):
                self.root.destroy()
            elif self.cfg.get('minimize_on_play', False):
                self.minimize()

    def game_over(self):
        """O jogo que abrimos fechou?"""
        if self.came_back or self.proc.poll() is None:
            return
        self.came_back = True
        self.restore()
        if self.page_name == 'jogo' and os.path.isfile(MENU_PIC):
            self.show('jogo')
        if self.proc.returncode:
            self.toast('O jogo fechou com erro (código %d). Veja log.txt na pasta do jogo.' % self.proc.returncode, RED)

    # ---- o build
    def start_build(self, iso, apk=False):
        if self.busy:
            return
        if builder is None:
            messagebox.showerror('Build', 'O motor de build não carregou. Abra o launcher pelo Iniciar.exe.')
            return
        if not iso or not os.path.isfile(iso):
            messagebox.showerror('ISO', 'Coloque seu .iso na pasta ISO primeiro.')
            self.show('jogo')
            return
        self.busy = True
        self.error = None
        self.last_iso = iso
        self.log_lines = []
        self.stages = [{'title': t, 'state': 'wait', 'n': None} for _, t in (builder.BuildApk if apk else builder.Build).STAGES]
        self.apk = None
        self.last_apk = apk
        self.job = job = (builder.BuildApk if apk else builder.Build)(iso, lambda kind, data: self.mail.put(('build', kind, data)))
        self.build_t0, self.cancelling = time.time(), False
        self.show('build')
        self._anim_build()
        self.work(job.go, self.build_ok, self.build_err)

    def cancel_build(self):
        if self.job and self.busy and not self.cancelling:
            self.cancelling = True
            self.job.cancel()
            self.log_lines.append('Cancelando…')
            self.draw_build()

    def build_ok(self, res):
        self.busy = False
        if self.last_apk:
            self.apk = res
            self.show('done')
            return
        self.state = {'mode': 'online', 'version': VERSION, 'exe': os.path.relpath(res['exe'], LAUNCH), 'iso': self.job.iso, 'seconds': res['seconds'],
                      'compiled': res.get('compiled', 0), 'log': os.path.relpath(res['log'], LAUNCH), 'built': time.strftime('%Y-%m-%d %H:%M')}
        save_json(STATE, self.state)
        self.show('done')
        if self.cfg.get('auto_play_after_build', False):
            self.play()

    def build_err(self, e):
        self.busy = False
        if isinstance(e, builder.Cancelled):
            self.show('jogo')
            self.toast('Build cancelado. O jogo instalado não mudou.', HOT)
            return
        self.error = str(e)
        self.show('failed')

    def draw_build(self):
        """Desenha a página uma vez; _anim_build só troca o que muda"""
        self.clear_page()
        self.ribbon()
        self.txt(X0 + 22, TOP + 7, 'Compilando', 'h2', HOT)
        self.build_sub = self.txt(X0 + 22, TOP + 36, '', 's', SOFT)
        y = TOP + 74
        self.card(X0, y, CW, 278)
        self.draw_stages(X0 + 24, y + 13, CW - 48)
        y, by = y + 294, H - 24 - 38
        h = by - 16 - y
        self.card(X0, y, CW, h, INNER, None)
        i = self.txt(X0 + 18, y + 12, 'X\nX', 'mono', '#CFE1FF')
        two = self.canvas.bbox(i)
        self.log_id, self.log_fit = i, (int((CW - 36) / self.width('0', 'mono')), int((h - 24) * self.k / ((two[3] - two[1]) / 2)))
        b = self.button(X0, by, 'Cancelando…' if self.cancelling else 'Cancelar', self.cancel_build, busy_ok=True, enabled=not self.cancelling).box
        b = self.button(b[0] + b[2] + 10, by, 'Ver log', self.open_log, busy_ok=True).box
        x = b[0] + b[2] + 16
        self.txt(x, by + 19, 'Log completo: ' + os.path.relpath(self.job.log_path, LAUNCH), 's', DIM, 'w', w=X1 - x, mid=True)
        self.refresh_build()

    def refresh_build(self):
        total = len(self.stages)
        at = next((i for i, s in enumerate(self.stages) if s['state'] == 'run'), sum(s['state'] == 'done' for s in self.stages))
        s = int(time.time() - self.build_t0)
        self.set_text(self.build_sub, self.fit('Etapa %d de %d  ·  %d:%02d  ·  %s' % (min(at + 1, total), total, s // 60, s % 60, os.path.basename(self.job.iso)),
                                               'b', CW - 48, True))
        cols, rows = self.log_fit
        self.set_text(self.log_id, '\n'.join(l if len(l) <= cols else l[:cols - 1] + '…' for l in self.log_lines[-rows:]))
        self.refresh_stages()

    def set_text(self, i, t):
        if self.canvas.itemcget(i, 'text') != t:
            self.canvas.itemconfig(i, text=t)

    def draw_stages(self, x, y, w, rh=36):
        """As etapas; a barra e a contagem ficam à direita, só na que está em andamento"""
        self.stage_ui = []
        bw, nw = 250, 80
        bx = x + w - nw - bw
        for i, s in enumerate(self.stages):
            cy = y + (i + .5) * rh
            self.stage_ui.append({'seen': (None, None), 'mark': self.canvas.create_image(self.px(x + 9), self.px(cy), tags='page'),
                                  'text': self.txt(x + 36, cy, s['title'], 'b', MUTED, 'w', w=bx - x - 60),
                                  'bar': self.put(bx, cy, self.box_pic(bw, 10, 5, INNER, None, EDGE2), 'w'),
                                  'fill': self.canvas.create_image(0, 0, anchor='w', tags='page'), 'n': self.txt(x + w, cy, '', 'sb', CYAN, 'e'),
                                  'at': (bx, cy, bw)})
        self.refresh_stages()

    def refresh_stages(self):
        c = self.canvas
        look = {'wait': ('#5C7090', MUTED, 'b'), 'run': (ORANGE, HOT, 'bb'), 'done': (GREEN, SOFT, 'b'), 'error': (RED, TEXT, 'bb'), 'cancel': (DIM, SOFT, 'b')}
        for i, (s, u) in enumerate(zip(self.stages, self.stage_ui), 1):
            run = s['state'] == 'run'
            (bx, cy, bw), n = u['at'], s['n'] if run and s['n'] and s['n'][1] else None
            if u['seen'] != (s['state'], n):
                if u['seen'][0] != s['state']:
                    mark, color, style = look[s['state']]
                    c.itemconfig(u['mark'], image=self.icon('error', 20, mark) if s['state'] == 'error' else self.ball(28, min(i, 7), s['state'] in ('run', 'done')))
                    c.itemconfig(u['n'], fill=GREEN if s['state'] == 'done' else CYAN)
                    c.itemconfig(u['text'], fill=color, font=self.font(style))
                for k in ('bar', 'fill'):
                    c.itemconfig(u[k], state='normal' if run else 'hidden')
                if n:      # (a contagem de verdade: feitos / total)
                    u['pic'] = self.box_pic(max(10, bw * min(1, n[0] / n[1])), 10, 5, GOLD[0], GOLD[1], keep=False)
                    c.itemconfig(u['fill'], image=u['pic'] if n[0] else '')
                    c.coords(u['fill'], self.px(bx), self.px(cy))
                self.set_text(u['n'], '%d/%d' % n if n else 'OK' if s['state'] == 'done' else '')
                u['seen'] = s['state'], n
            if run and not n:      # (nada a contar: uma marca que anda, sem número)
                c.itemconfig(u['fill'], image=self.box_pic(56, 10, 5, CYAN))
                c.coords(u['fill'], self.px(bx + (math.sin(self.anim_phase) + 1) / 2 * (bw - 56)), self.px(cy))

    def _anim_build(self):
        if self.page_name != 'build' or not self.busy:
            return
        self.anim_phase += 0.08
        self.refresh_build()
        self.root.after(40, self._anim_build)

    def on_build(self, kind, data):
        if kind == 'log':
            self.log_lines = (self.log_lines + [data])[-50:]
        elif kind == 'stage':
            i, st = data
            self.stages[i]['state'] = st
            self.stages[i]['n'] = None
        elif kind == 'progress' and self.stages:
            for s in self.stages:
                if s['state'] == 'run':
                    s['n'] = tuple(data)

    def open_log(self):
        p = self.job.log_path if self.job else os.path.join(LAUNCH, self.state.get('log', ''))
        try:
            os.startfile(p)
        except OSError:
            messagebox.showerror('Log', 'O log não está mais em ' + p)

    def draw_done(self):
        if self.apk:
            self.draw_apk()
            return
        n, s = self.state['compiled'], self.state['seconds']
        what = 'Nada mudou desde o último build' if not n else '1 arquivo compilado' if n == 1 else '%d arquivos compilados' % n
        y = self.head('Versão ONLINE pronta', '%s, %s. Executável validado e instalado.' % (what, '%d s' % s if s < 60 else '%d min %02d s' % (s // 60, s % 60)), GREEN)
        self.card(X0, y, CW, 134)
        self.txt(X0 + 24, y + 16, 'EXECUTÁVEL', 'tag', CYAN)
        self.txt(X0 + 24, y + 36, EXE, 'b', TEXT, w=CW - 48, mid=True)
        self.default = self.play
        b = self.button(X0 + 24, y + 76, 'Iniciar jogo', self.play, 'pri', icon='play').box
        self.buttons(b[0] + b[2] + 10, y + 76, (('Abrir pasta do jogo', self.open_jogo_dir), ('Ver log', self.open_log), ('Voltar', lambda: self.show('jogo'))))
        y += 150
        self.card(X0, y, CW, 278)
        self.draw_stages(X0 + 24, y + 13, CW - 48)

    def draw_apk(self):
        y = self.head('Versão para celular pronta', 'Só para você: o .apk leva o código do jogo. Não publique nem mande para ninguém.', GREEN)
        t = self.txt(X0 + 24, y + 16, 'NO CELULAR', 'tag', CYAN)
        by = self.para(X0 + 24, y + 36, '1. Copie para o celular o "%s" e o seu .iso.\n2. Abra o .apk no celular e aceite instalar.\n3. Abra o jogo e escolha o .iso. É só na primeira vez.'
                       % os.path.basename(self.apk['exe']), CW - 48, 'b', TEXT, maxh=120) + 16
        folder = os.path.dirname(self.apk['exe'])
        self.buttons(X0 + 24, by, (('Abrir pasta do .apk', lambda: self.open_path(folder), 'pri'), ('Ver log', self.open_log), ('Voltar', lambda: self.show('jogo'))))
        self.card(X0, y, CW, by + 58 - y, under=t)
        y = by + 74
        self.card(X0, y, CW, 278)
        self.draw_stages(X0 + 24, y + 13, CW - 48)

    def draw_failed(self):
        y = self.head('O build parou', 'O jogo instalado antes não foi alterado. O log guarda a saída completa das ferramentas.', RED)
        first = self.txt(X0 + 24, y + 16, 'O QUE ACONTECEU', 'tag', RED)
        by = self.para(X0 + 24, y + 36, self.error or 'Erro sem descrição. Veja o log.', CW - 48, 'b', TEXT, maxh=120) + 16
        self.buttons(X0 + 24, by, (('Tentar de novo', lambda: self.start_build(self.last_iso, self.last_apk), 'pri'), ('Ver log', self.open_log), ('Voltar', lambda: self.show('jogo'))))
        self.card(X0, y, CW, by + 58 - y, line='#8A4750', under=first)
        y = by + 74
        self.card(X0, y, CW, 278)
        self.draw_stages(X0 + 24, y + 13, CW - 48)

    def work(self, fn, ok, err):
        def run():
            try:
                r = fn()
                self.mail.put(('ok', ok, r))
            except Exception as e:
                self.mail.put(('err', err, e))
        threading.Thread(target=run, daemon=True).start()

    def listen(self):
        self.root.after(50, self.listen)      # (antes: um erro numa página não para a fila)
        try:
            while True:
                kind, a, b = self.mail.get_nowait()
                if kind == 'build':
                    self.on_build(a, b)
                else:
                    a(b)
        except queue.Empty:
            pass

    def watch(self):
        self.root.after(1500, self.watch)
        if not self.busy and self.page_name == 'jogo' and next(iter(self.isos()), None) != self._last_iso_seen:
            self.show('jogo')
        self.game_over()
        if self.up and not self.busy and os.path.isfile(ASKED):
            self.restore()
            self.forget_asked()
            self.open_update()

    # ---- página Online
    def draw_online(self):
        if self.new:
            y = self.head('Atualize para jogar online', 'Saiu a versão %s. A sua é a %s: o servidor só aceita a mais nova.' % (self.new, VERSION))
            self.button(X1 - 184, TOP + 14, 'Atualizar', self.open_update, 'pri', w=168, h=36)
        else:
            y = self.head('Online', 'O modo ONLINE é a última opção do menu principal do jogo. Aqui ficam os seus dados.')
        o = read_kv(ONLINE)

        def num(key, default, lo, hi):
            v = o.get(key, '').strip()
            return int(v) if re.fullmatch('[0-9]{1,5}', v) and lo <= int(v) <= hi else default

        def field(key, value, width, limit, upper=False):
            def make(xr, cy):
                on[key] = self.entry(xr - width, cy, width, value, limit, upper)
                return xr - width
            return make
        h, fw = H - 24 - y, 590
        self.card(X0, y, fw, h)
        self.online = on = {'delay': num('delay', 3, 1, 8), 'visible': o.get('visible', '1').strip() != '0', 'region': o.get('region', '').strip()}
        x, w, at, rh = X0 + 24, fw - 48, y + 6, 54
        self.online_help = {}
        for key, title, desc, control in (
                ('name', 'Seu nome', 'Usado na rede local e ao criar a conta.', field('name', o.get('name', 'PLAYER')[:11], 170, 11, True)),
                ('delay', 'Atraso dos controles', 'Alto: conexão pior.',
                 lambda xr, cy: self.choice(xr, cy, [(i, str(i)) for i in range(1, 9)], on['delay'], lambda v: on.update(delay=v))),
                ('region', 'Sua região', 'Rivais perto antes.',
                 lambda xr, cy: self.choice(xr, cy, REGIONS, on['region'], lambda v: on.update(region=v))),
                ('port', 'Porta', 'TCP, de 1024 a 65535. O padrão é 7777.', field('port', str(num('port', 7777, 1024, 65535)), 100, 5)),
                ('visible', 'Mostrar minha sala', 'Nas listas de quem procura partida.',
                 lambda xr, cy: self.switch(xr, cy, on['visible'], lambda v: on.update(visible=v)))):
            self.online_help[key] = self.row(x, at, w, title, desc, control, rh), desc
            at += rh
        self.txt(x, at + 13, 'Servidor de salas', 'bb', TEXT)
        desc = 'Para jogar pela internet sem abrir portas. Vazio: só rede local e IP direto.'
        self.online_help['server'] = self.txt(x, at + 34, desc, 's', DIM, w=w), desc
        tw = math.ceil(self.width('Testar servidor', 'bb') + 36)
        on['server'] = self.entry(x, at + 80, w - tw - 10, o.get('server', SERVER), 63)
        self.test_btn = self.button(x + w - tw, at + 62, 'Testar servidor', self.test_server, w=tw, h=36)
        self.test_id = self.txt(x, at + 106, '', 's', DIM, wrap=w)
        by = H - 24 - 20 - 38
        self.default = self.save_online
        b = self.button(x, by, 'Salvar', self.save_online, 'pri').box
        bx, running = b[0] + b[2] + 14, game_running()
        self.txt(bx, by + 19, 'O jogo está aberto: feche-o antes de salvar.' if running else 'O jogo lê esses dados ao abrir.', 's', HOT if running else DIM,
                 'w', w=x + w - bx)

        x, w = X0 + fw + 16, CW - fw - 16
        self.card(x, y, w, h)
        x, w, at, ok = x + 22, w - 44, y + 18, game_ready()
        self.txt(x, at, 'VERSÃO ONLINE PRONTA' if ok else 'VERSÃO ONLINE NÃO COMPILADA', 'tag', GREEN if ok else HOT, w=w)
        at += 28
        self.txt(x, at, 'Servidor', 'bb', TEXT, w=w)
        self.state_dot = self.txt(x + w, at, '', 'bb', DIM, 'ne')
        at += 24
        self.state_ids = {}
        for key, title in (('ms', 'Resposta'), ('proto', 'Versão da rede'), ('players', 'Jogadores conectados'), ('matches', 'Lutas agora'),
                           ('rooms', 'Salas e lobbies'), ('season', 'Temporada')):
            self.txt(x, at, title, 's', DIM)
            self.state_ids[key] = self.txt(x + w, at, '—', 's', TEXT, 'ne')
            at += 21
        self.rule(x, at + 4, w)
        at += 14
        for title, text in (('Partida pela internet', 'RANKED MATCH vale patente. QUICK MATCH é casual. Não precisa abrir portas.'),
                            ('Com um amigo', 'CREATE ROOM e passe o código, ou encontrem-se em LOBBIES.')):
            self.txt(x, at, title, 'bb', TEXT, w=w)
            at = self.para(x, at + 20, text, w, 's', DIM) + 8
        self.txt(x, at + 2, 'Versão %s' % VERSION, 's', DIM)
        self.update_id = self.txt(x, at + 22, '', 's', DIM, wrap=w)
        uw = math.ceil(self.width('Procurar atualização', 's') + 28)
        self.update_btn = self.button(x + w - uw, at - 4, 'Procurar atualização', self.check_update, w=uw, h=26, style='s')
        if o.get('server', SERVER).strip():
            self.test_server(False)
        if ok:
            self.button(x, by, 'Iniciar jogo', self.play, icon='play')
        else:
            self.button(x, by, 'Ir para Jogo', lambda: self.show('jogo'))

    def save_online(self):
        on, bad = self.online, {}
        name, port, server = on['name'].get().strip(), on['port'].get().strip(), on['server'].get().strip()
        if not re.fullmatch(r'[A-Z0-9 ._!\-]{1,11}', name):
            bad['name'] = 'Só A-Z, 0-9, espaço e . _ ! -' if name else 'Escreva um nome.'
        if not (re.fullmatch('[0-9]{4,5}', port) and 1024 <= int(port) <= 65535):
            bad['port'] = 'A porta vai de 1024 a 65535.'
        try:
            if server:
                split_server(server)
        except ValueError as e:
            bad['server'] = str(e)
        for k, (i, desc) in self.online_help.items():
            self.canvas.itemconfig(i, text=bad.get(k, desc), fill=RED if k in bad else DIM)
        if bad:
            self.toast('Nada foi salvo: corrija o que está em vermelho.', RED)
        elif game_running():
            self.toast('Feche o jogo primeiro: ele grava esse arquivo também.', RED)
        else:
            try:
                os.makedirs(JOGO, exist_ok=True)
                write_kv(ONLINE, {'name': name, 'port': int(port), 'delay': on['delay'], 'visible': int(on['visible']), 'region': on['region'], 'server': server})
                self.toast('Dados do ONLINE salvos.')
            except OSError as e:
                self.toast('Não consegui gravar online.txt: %s' % (e.strerror or e), RED)

    def test_server(self, loud=True):
        server, button, i, ids, dot = self.online['server'].get().strip(), self.test_btn, self.test_id, self.state_ids, self.state_dot

        def say(text, color, done=True):      # (a página pode já ter sido trocada: aí nada existe mais e nada muda)
            self.canvas.itemconfig(i, text=text, fill=color)
            button.set(done)

        def good(r):
            fits = r['proto'] == PROTO
            days = max(0, (r['end'] - time.time()) / 86400)
            for k, t in (('ms', '%d ms' % r['ms']), ('proto', '%d, compatível' % PROTO if fits else 'servidor %d, jogo %d' % (r['proto'], PROTO)), ('players', r['players']),
                         ('matches', r['matches']), ('rooms', '%d e %d' % (r['rooms'], r['lobbies'])), ('season', '%d, faltam %d dias' % (r['season'], days))):
                self.canvas.itemconfig(ids[k], text=str(t), fill=TEXT)
            self.canvas.itemconfig(ids['proto'], fill=GREEN if fits else RED)
            self.canvas.itemconfig(dot, text='no ar' if fits else 'incompatível', fill=GREEN if fits else RED)
            say('' if fits else 'O jogo está mais novo que o servidor.' if r['proto'] < PROTO else 'O servidor é mais novo: atualize o jogo e recompile.', RED)

        def bad(e):
            for k in ids.values():
                self.canvas.itemconfig(k, text='—', fill=TEXT)
            self.canvas.itemconfig(dot, text='fora do ar', fill=RED)
            say(str(e), RED)
        if not server:
            say('Escreva o endereço do servidor primeiro.', HOT)
            return
        self.canvas.itemconfig(dot, text='conectando…', fill=DIM)
        say('', DIM, False)
        self.work(lambda: ask_server(server), good, bad)

    def look_update(self):
        """Ao abrir e a cada meia hora (sem internet: fica quieto)"""
        self.work(newer_release, self.found_update, lambda e: None)
        self.root.after(1800000, self.look_update)

    def forget_asked(self):
        try:
            os.remove(ASKED)
        except OSError:
            pass

    def set_update(self, up):
        """Guarda o que se sabe da versão nova; um download em andamento ou pronto da mesma versão continua valendo"""
        v = up and up['v']
        if not up:
            self.forget_asked()
        changed = v != self.new
        if changed and self.load['state'] == 'down':
            return False
        self.new, self.up = v, up
        if changed:
            self.load = {'state': 'idle'}
            if self.pop:                     # (a janela falava da outra)
                self.pop.hide()
        return changed

    def found_update(self, up):
        """A versão nova fica numa faixa na página Jogo e na Online, e a janela dela abre uma vez. Quem está atrás não entra online: quem recusa é o servidor."""
        if not self.set_update(up):
            return
        if self.page_name == 'jogo' and not self.busy:
            self.show('jogo')
        if not up or self.busy or self.state.get('avisada') == self.new:
            return
        self.state['avisada'] = self.new
        save_json(STATE, self.state)
        if up['url'] and os.path.isfile(MARK) and not SO_APK:      # (sem ela: a faixa basta, nada de abrir o navegador sozinho)
            self.open_update()

    def check_update(self):
        i, button = self.update_id, self.update_btn
        button.set(False)

        def done(up):
            button.set(True)
            self.canvas.itemconfig(i, text='Você tem a mais nova.' if not up else 'Saiu a %s.' % up['v'], fill=GREEN if not up else HOT)
            self.set_update(up)
            if up:
                self.open_update()

        def bad(e):
            button.set(True)
            self.canvas.itemconfig(i, text=str(e), fill=RED)
        self.work(newer_release, done, bad)

    # ---- página Configurações
    def set_cfg(self, key, v):
        if v is None:
            self.cfg.pop(key, None)
        else:
            self.cfg[key] = v
        save_json(CONFIG, self.cfg)

    def draw_config(self):
        y = self.head('Configurações', {'jogo': 'Valem na próxima vez que o jogo abrir.', 'launcher': 'Como o launcher se comporta e onde procura o seu .iso.',
                                        'arquivos': 'Saves, backups, logs e o cache do compilador.'}[self.tab])

        def go(tab):
            self.tab = tab
            self.show('config')
        self.choice(X1 - 16, TOP + 32, (('jogo', 'Vídeo do jogo'), ('launcher', 'Launcher'), ('arquivos', 'Arquivos')), self.tab, go, 38)
        rows = {'jogo': self.rows_game, 'launcher': self.rows_launcher, 'arquivos': self.rows_files}[self.tab]()
        rh = min(68, (H - 24 - y - 16) / len(rows))
        self.card(X0, y, CW, rh * len(rows) + 16)
        for i, (title, desc, control) in enumerate(rows):
            self.row(X0 + 24, y + 8 + i * rh, CW - 48, title, desc, control, rh, mid=os.sep in desc)

    def option(self, file, key, vals):
        """O valor atual de uma opção do jogo"""
        v = read_kv(file).get(key, '').strip()
        return v if v in [x for x, _ in vals] else vals[0][0]

    def set_option(self, file, key, v):
        """False: não mudou"""
        if game_running():
            self.toast('Feche o jogo primeiro: ele grava essa opção também.', RED)
            return False
        try:
            os.makedirs(JOGO, exist_ok=True)
            write_kv(file, {key: v})
        except OSError as e:
            self.toast('Não consegui gravar %s: %s' % (os.path.basename(file), e.strerror or e), RED)
            return False
        self.toast('Salvo. Vale na próxima vez que o jogo abrir.')

    def rows_game(self):
        def control(file, key, vals):
            return lambda xr, cy: self.choice(xr, cy, vals, self.option(file, key, vals), lambda v: self.set_option(file, key, v))
        return [(title, desc, control(file, key, vals)) for file, key, title, desc, vals in OPTIONS]

    def btns(self, *items):
        return lambda xr, cy: self.buttons(xr, cy - 18, items, right=True, h=36)

    def rows_launcher(self):
        def on_play(v):
            self.set_cfg('minimize_on_play', v == 'min')
            self.set_cfg('close_on_play', v == 'fechar')

        def drop(key):
            return lambda: (self.set_cfg(key, None), self.show('config'))
        iso, folder = self.cfg.get('iso'), self.cfg.get('iso_dir')
        auto = next(iter(self.isos()), None)
        return [
            ('Jogar assim que o build terminar', 'Abre o jogo sozinho quando a compilação dá certo.',
             lambda xr, cy: self.switch(xr, cy, self.cfg.get('auto_play_after_build', False), lambda v: self.set_cfg('auto_play_after_build', v))),
            ('Quando o jogo abrir', 'Minimizado, o launcher volta quando o jogo fecha.',
             lambda xr, cy: self.choice(xr, cy, (('nada', 'Manter aberto'), ('min', 'Minimizar'), ('fechar', 'Fechar')),
                                        'fechar' if self.cfg.get('close_on_play') else 'min' if self.cfg.get('minimize_on_play') else 'nada', on_play)),
            ('Cópia .iso usada no build', (iso if os.path.isfile(iso) else 'Não existe mais: ' + iso) if iso else 'Automática: ' + (auto or 'nenhuma encontrada'),
             self.btns(*([('Usar automática', drop('iso'))] if iso else []), ('Escolher', self.pick))),
            ('Pasta onde procuro .iso', folder or ISO_DIR,
             self.btns(*([('Usar a padrão', drop('iso_dir'))] if folder else []), ('Escolher', lambda: self.pick_dir('iso_dir')), ('Abrir', self.open_iso_dir))),
        ] + ([('Versão para celular', 'Um .apk para Android 9 ou mais novo, com botões na tela. A primeira vez leva uns minutos.',
               self.btns(('Gerar .apk', lambda: self.start_build(iso or auto, True))))] if FAZ_APK else [])

    def pick_dir(self, key):
        p = filedialog.askdirectory(title='Escolha a pasta', mustexist=True)
        if p:
            self.set_cfg(key, os.path.normpath(p))
            self.show('config')

    def rows_files(self):
        saves, logs, dest = files_in(SAVES), self.logs(), self.cfg.get('backup_dir') or BACKUPS
        last = time.strftime('%d/%m/%Y %H:%M', time.localtime(max(map(os.path.getmtime, saves)))) if saves else ''
        return [
            ('Saves', 'Último em %s, %s.' % (last, fmt_size(sum(map(os.path.getsize, saves)))) if saves else 'Nenhum save ainda. O jogo cria o primeiro.',
             self.btns(('Abrir pasta', lambda: self.open_path(SAVES, True)), ('Fazer backup', self.backup, 'pri'))),
            ('Pasta dos backups', dest, self.btns(('Escolher', lambda: self.pick_dir('backup_dir')), ('Abrir', lambda: self.open_path(dest, True)))),
            ('Pasta do jogo', JOGO, self.btns(('Abrir', self.open_jogo_dir))),
            ('Logs do build', '%d %s, %s.' % (len(logs), 'arquivo' if len(logs) == 1 else 'arquivos', fmt_size(sum(map(os.path.getsize, logs)))) if logs else 'Nenhum log.',
             self.btns(('Abrir pasta', lambda: self.open_path(LOGS, True)), ('Limpar antigos', self.clear_logs))),
            ('Cache do compilador', 'Sem ele, o próximo build refaz tudo (alguns minutos). O jogo pronto fica.', self.btns(('Limpar cache', self.clear_cache))),
        ]

    def backup(self):
        """Os saves e as opções do jogo num .zip com a data"""
        saves = files_in(SAVES)
        if not saves:
            self.toast('Ainda não há saves para guardar.', HOT)
            return
        files = saves + [f for f in (SETTINGS, ONLINE) if os.path.isfile(f)]
        dest = os.path.join(self.cfg.get('backup_dir') or BACKUPS, time.strftime('saves-%Y%m%d-%H%M%S.zip'))

        def run():
            os.makedirs(os.path.dirname(dest), exist_ok=True)
            with zipfile.ZipFile(dest + '.tmp', 'w', zipfile.ZIP_DEFLATED) as z:
                for p in files:
                    z.write(p, os.path.relpath(p, JOGO))
            os.replace(dest + '.tmp', dest)
        self.work(run, lambda _: self.toast('Backup pronto: ' + os.path.basename(dest)), lambda e: self.toast('O backup falhou: %s' % e, RED))

    def logs(self):
        """Os logs do build, do mais novo ao mais antigo"""
        try:
            return sorted((os.path.join(LOGS, f) for f in os.listdir(LOGS) if re.fullmatch(r'build-.*\.log', f)), reverse=True)
        except OSError:
            return []

    def clear_logs(self):
        old = self.logs()[KEEP_LOGS:]
        if not old:
            self.toast('Nada a limpar: só há os %d mais novos.' % KEEP_LOGS, HOT)
        elif messagebox.askyesno('Logs', 'Apagar %d log(s) de builds antigos? Os %d mais novos ficam. Não dá para desfazer.' % (len(old), KEEP_LOGS)):
            for p in old:
                try:
                    os.remove(p)
                except OSError:
                    pass
            self.show('config')
            self.toast('Logs antigos apagados.')

    def clear_cache(self):
        if builder is None:
            messagebox.showerror('Cache', 'O motor de build não carregou. Abra o launcher pelo Iniciar.exe.')
            return
        if messagebox.askyesno('Cache', 'Apagar o código traduzido e os objetos? O próximo build será completo (alguns minutos). O jogo pronto fica.'):
            self.work(builder.clear_cache, lambda _: self.toast('Cache limpo.'), lambda e: messagebox.showerror('Cache', str(e)))


class UpdateWindow(App):
    """A janela da versão nova, por cima do launcher escurecido, com os mesmos desenhos e botões dele. As sete esferas acendem com o download."""
    WIDE, HIGH = 660, 508

    def __init__(self, app):
        self.app, main = app, app.root
        self.k, self.pics, self.sizes = app.k, app.pics, app.sizes
        self.busy, self.page_name, self.uid = False, 'update', 0
        self.spots, self.entries, self.focus, self.default = {'bar': [], 'side': [], 'page': []}, [], None, None
        w, h = self.px(self.WIDE), self.px(self.HIGH)
        x, y, mw, mh = main.winfo_x(), main.winfo_y(), main.winfo_width(), main.winfo_height()
        self.shade = tk.Toplevel(main, bg='#05080D')
        self.root = tk.Toplevel(main, bg=BG)
        for t, place in ((self.shade, (mw, mh, x, y)), (self.root, (w, h, x + (mw - w) // 2, y + (mh - h) // 2))):
            t.withdraw()
            t.overrideredirect(True)
            t.transient(main)
            t.geometry('%dx%d+%d+%d' % place)
        self.shade.attributes('-alpha', .62)
        self.canvas = Board(self.root, width=w, height=h, bg=BG, highlightthickness=0, bd=0)
        self.canvas.pack()
        for key, fn in (('<Tab>', lambda e: self.move_focus(1)), ('<Shift-Tab>', lambda e: self.move_focus(-1)), ('<Return>', self.key_enter),
                        ('<space>', self.key_space), ('<Escape>', lambda e: self.hide())):
            self.root.bind(key, fn)
        self.frame()
        self.draw()
        self.shade.deiconify()
        self.root.deiconify()
        self.root.lift()
        self.root.focus_force()
        self.canvas.focus_set()
        try:
            self.root.grab_set()
        except tk.TclError:                  # (minimizado: sem a trava, a janela funciona igual)
            pass

    def hide(self):
        if self.app.pop is self:
            self.app.pop = None
            self.root.grab_release()
            self.root.destroy()
            self.shade.destroy()
            self.app.canvas.focus_set()

    def frame(self):
        c, w, h = self.canvas, self.WIDE, self.HIGH
        self.put(0, 0, self.box_pic(w, h, 0, *FRAME, 2), tag='back')
        self.put(0, 0, self.box_pic(w, 40, 0, '#FF9A48', '#F0681C'), tag='back')
        self.put(0, 0, self.box_pic(w, 2, 0, '#FFC890'), tag='back')
        for i in range(8):
            x, t = 236 + 42 * i, 26 - 3.1 * i
            c.create_polygon([self.px(v) for v in (x + 16, 2, x + 16 + t, 2, x + t, 39, x, 39)], fill='#FB8636' if i % 2 else '#FF944A', outline='', tags='back')
        self.put(8, 44, self.box_pic(w - 16, h - 52, 13, '#1E2C3E', '#141E2C', '#60220A', 2), tag='back')
        self.put(26, 21, self.ball(28, 4), 'center', 'back')
        self.txt(48, 21, 'ATUALIZAÇÃO', 'bar', TEXT, 'w', tag='back')
        c.create_rectangle(0, 0, self.px(w) - 1, self.px(h) - 1, outline='#4A1602', tags='back')
        x, tag = w - 48, self.new_tag()
        r = c.create_image(self.px(x), self.px(6), anchor='nw', tags=tag)
        g = c.create_image(self.px(x + 18), self.px(21), tags=tag)

        def paint(st):
            k = (('#D8323A', '#9A1420', '#4A0A08'), ('#FF857C', '#D22F3A', GOLD[0]), ('#A81C28', '#8A121E', '#4A0A08'), ('#D8323A', '#9A1420', '#4A0A08'))[st]
            c.itemconfig(r, image=self.box_pic(36, 29, 8, *k))
            c.itemconfig(g, image=self.icon('x', 22, TEXT))
        self.spot('bar', (x, 6, 36, 29), self.hide, paint, tag)

    def draw(self):
        up, load, w = self.app.up, self.app.load, self.WIDE
        st = load['state']
        self.clear_page()
        self.lit = None
        x, room = 32, w - 64
        title, color = {'idle': ('Nova versão disponível', HOT), 'down': ('Baixando a atualização', HOT), 'ready': ('Tudo pronto', GREEN), 'error': ('A atualização parou', RED)}[st]
        self.txt(w / 2, 60, title, 'h1', color, 'n', w=room)
        # de qual para qual
        a, b = VERSION, up['v']
        wa, wb = self.width(a, 'go') + 30, self.width(b, 'go') + 30
        at = (w - wa - wb - 44) / 2
        self.put(at, 104, self.box_pic(wa, 36, 10, INNER, None, EDGE2))
        self.txt(at + wa / 2, 122, a, 'go', DIM, 'center')
        self.put(at + wa + 22, 122, self.icon('play', 20, ORANGE), 'center')
        self.put(at + wa + 44, 104, self.box_pic(wb, 36, 10, *GOLD))
        self.txt(at + wa + 44 + wb / 2, 122, b, 'go', INK, 'center')
        # as esferas
        self.card(x, 154, room, 82, INNER, None)
        self.balls = [self.put(w / 2 + (i - 3) * 78, 195, self.ball(56, i + 1, st == 'ready'), 'center') for i in range(7)]
        y, h = 248, 168
        self.card(x, y, room, h)
        if st == 'down':
            self.bar_at = (x + 22, y + 34, room - 44)
            self.put(x + 22, y + 34, self.box_pic(room - 44, 16, 8, INNER, None, EDGE2), 'w')
            self.fill = self.canvas.create_image(self.px(x + 22), self.px(y + 34), anchor='w', tags='page')
            self.pct = self.txt(x + 22, y + 56, '', 'go', TEXT)
            self.left = self.txt(x + room - 22, y + 60, '', 'b', SOFT, 'ne')
            self.para(x + 22, y + 94, 'Pode continuar usando o launcher enquanto baixa. Quando terminar, ele fecha, troca os arquivos e abre de novo sozinho.', room - 44, 'b', DIM, maxh=60)
        elif st == 'ready':
            self.txt(x + 22, y + 16, 'BAIXADA E CONFERIDA', 'tag', GREEN)
            note = load.get('note') or ('Feche o jogo primeiro e clique em Instalar.' if game_running() else '')
            low = self.para(x + 22, y + 42, note or 'O launcher vai fechar, trocar os arquivos e abrir de novo. Leva menos de um minuto.', room - 44, 'b', HOT if note else TEXT, maxh=50)
            self.para(x + 22, low + 8, 'Depois o jogo é compilado de novo sozinho, a partir da sua .iso.', room - 44, 'b', DIM, maxh=50)
        elif st == 'error':
            self.txt(x + 22, y + 16, 'O QUE ACONTECEU', 'tag', RED)
            low = self.para(x + 22, y + 42, load['error'], room - 44, 'b', TEXT, maxh=74)
            self.para(x + 22, low + 8, 'A versão que você tem continua funcionando.', room - 44, 'b', DIM, maxh=24)
        else:
            self.txt(x + 22, y + 14, 'O QUE MUDA', 'tag', CYAN)
            self.txt(x + room - 22, y + 14, fmt_size(up['size']), 's', DIM, 'ne')
            at, items = y + 40, up['items'] or ([up['title']] if up['title'] else ['Quem está numa versão mais antiga não joga online.'])
            if up['items'] and up['title'] and len(items) < 4:
                self.txt(x + 22, at, up['title'][:1].upper() + up['title'][1:], 'bb', TEXT, w=room - 44)
                at += 28
            for t in items:
                if at + 20 > y + h - 8:
                    break
                self.put(x + 31, at + 9, self.icon('dot', 8, ORANGE), 'center')
                two = len(items) < 3
                at = (self.para(x + 46, at, t[:1].upper() + t[1:], room - 68, 'b', SOFT, maxh=44) if two else self.low(self.txt(x + 46, at, t[:1].upper() + t[1:], 'b', SOFT, w=room - 68))) + 10
        self.txt(w / 2, 426, 'Saves, conta, .iso e configurações continuam como estão.', 's', GREEN if st != 'error' else DIM, 'n', w=room)
        main, other = {'idle': (('Atualizar agora', self.app.start_load), ('Agora não', self.hide)), 'down': (('Esconder', self.hide), ('Cancelar', self.stop)),
                       'ready': (('Instalar agora', self.app.install), ('Depois', self.hide)), 'error': (('Tentar de novo', self.app.start_load), ('Abrir a página', self.app.open_releases))}[st]
        self.button(x, 452, main[0], main[1], 'sec' if st == 'down' else 'pri', w=room - 196, h=42, style='bb')
        self.button(x + room - 184, 452, other[0], other[1], w=184, h=42)
        self.default = main[1]
        if st == 'down':
            self.progress()

    def stop(self):
        self.app.load['stop'].set()
        self.app.load['state'] = 'idle'       # (o que já baixou fica guardado para continuar depois)
        self.app.load_changed()

    def progress(self):
        load, size = self.app.load, max(1, self.app.up['size'])
        if load['state'] != 'down':
            return
        got, seen = load['got'], load['seen']
        p = min(1, got / size)
        x, y, w = self.bar_at
        self.fill_pic = self.box_pic(max(16, w * p), 16, 8, *GOLD, keep=False) if got else ''
        self.canvas.itemconfig(self.fill, image=self.fill_pic)
        self.set_text(self.pct, '%d%%' % (p * 100))
        speed = (seen[-1][1] - seen[0][1]) / (seen[-1][0] - seen[0][0]) if len(seen) > 3 and seen[-1][0] > seen[0][0] else 0
        t = '%s de %s' % (fmt_size(got), fmt_size(size))
        if p >= 1:
            t = 'Conferindo o arquivo…'
        elif speed > 0 and seen[0][1] > 0:
            left = int((size - got) / speed) + 1
            t += '  ·  %s/s  ·  %s' % (fmt_size(speed), 'falta %d s' % left if left < 60 else 'faltam %d min' % round(left / 60 + .4))
        elif not got:
            t = 'Conectando…'
        self.set_text(self.left, t)
        n = int(p * 7 + .001)
        if n != self.lit:
            self.lit = n
            for i, b in enumerate(self.balls):
                self.canvas.itemconfig(b, image=self.ball(56, i + 1, i < n))


def build_headless(iso, apk=False):
    """O mesmo build da janela, no terminal. 0: pronto."""
    if builder is None:
        print('ERRO: rode por Conversor\\DBZ Converter.exe --run launcher.py', file=sys.stderr)
        return 2

    def tell(kind, data):
        if kind == 'log':
            print(data, flush=True)
    try:
        res = (builder.BuildApk if apk else builder.Build)(iso, tell).go()
    except builder.BuildError as e:
        print('FALHOU: %s' % e, file=sys.stderr)
        return 1
    print('OK em %d s: %s' % (res['seconds'], res['exe']))
    return 0


def main(argv=None):
    p = argparse.ArgumentParser(description='DBZ: Infinite World ONLINE, launcher')
    p.add_argument('iso_pos', nargs='?', metavar='jogo.iso')
    p.add_argument('--iso')
    p.add_argument('--build', action='store_true', help='compila sem janela e sai')
    p.add_argument('--apk', action='store_true', help='com --build: o .apk para Android, no lugar do jogo do PC')
    args = p.parse_args(sys.argv[1:] if argv is None else argv)
    args.apk = args.apk or SO_APK
    iso = args.iso or args.iso_pos
    if args.build:
        cfg = load_json(CONFIG, {})
        iso = iso or next(iter(find_isos(cfg.get('iso'), cfg.get('iso_dir'))), None)
        if not iso:
            print('ERRO: informe o .iso', file=sys.stderr)
            return 2
        return build_headless(iso, args.apk)
    try:
        ctypes.WinDLL('shcore').SetProcessDpiAwareness(1)      # (antes da janela: sem isso o Windows a amplia, borrada)
    except (AttributeError, OSError):
        pass
    root = tk.Tk()
    App(root, iso_arg=iso)
    root.mainloop()
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
