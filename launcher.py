#!/usr/bin/env python3
"""Launcher nativo do DBZ: Infinite World, versão ONLINE.

Roda com o Python do conversor (Conversor\\DBZ Converter.exe --run launcher.py [jogo.iso]), que só tem parte da
biblioteca padrão: nada de PIL, tkinter.font ou ctypes.wintypes aqui. O build em si fica em builder.py.

Desenho: um Canvas de 1080 x 720 unidades; self.k converte unidades em pixels (a escala do Windows). Toda posição e
todo tamanho de letra passam por ela, e todo texto que pode crescer é medido antes (fit, para), para nada se sobrepor.
"""
import argparse
import base64
import ctypes
import json
import math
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
SETTINGS = os.path.join(JOGO, 'settings.txt')        # (runtime/ux.c: o jogo lê ao abrir e grava no menu HACKS)
ONLINE = os.path.join(JOGO, 'online.txt')            # (runtime/online_menu.c: idem, no menu ONLINE)
KEEP_LOGS = 5

W, H, SB, BAR = 1080, 720, 84, 40
X0, X1 = SB + 28, W - 28         # a coluna do conteúdo
CW = X1 - X0
BG, SIDE, TITLE = '#0B1026', '#070B1B', '#060914'
CARD, CARD2, INNER = '#131A3A', '#1B2552', '#0A1028'
EDGE, EDGE2 = '#232D5C', '#3A4788'
TEXT, SOFT, DIM = '#FFFFFF', '#C6CFF2', '#95A1D0'
MUTED = '#7482B8'
ORANGE, HOT, INK = '#F39A1D', '#FFB347', '#1A1200'
GREEN, RED, CYAN = '#3DDC97', '#FF8A80', '#43D7FF'
SANS, SEMI = 'Segoe UI', 'Segoe UI Semibold'
FONTS = {'h1': (SEMI, 30), 'b': (SANS, 14), 'bb': (SEMI, 14), 's': (SANS, 13), 'sb': (SEMI, 13), 'tag': (SEMI, 12),
         'go': (SEMI, 17), 'mono': ('Consolas', 12)}
# botões: por situação (normal, sob o mouse, apertado, desligado), as duas cores do fundo, a borda e a letra
KINDS = {'pri': (('#FFAF38', '#F08C14', '#FFC265', INK), ('#FFC561', '#F9A032', '#FFDA98', INK),
                 ('#E08A16', '#CF7409', '#E08A16', INK), (CARD2, CARD2, EDGE, MUTED)),
         'sec': ((CARD2, CARD2, EDGE2, TEXT), ('#263270', '#263270', '#5464B4', TEXT),
                 ('#121A3E', '#121A3E', EDGE2, SOFT), (CARD, CARD, EDGE, '#56629A'))}
UA = 'Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 Chrome/131.0 Safari/537.36'

# as opções do jogo. Onde fica cada uma: 'file' é uma chave de settings.txt (o jogo também a grava); 'env' é uma
# variável de ambiente que o executável lê ao abrir, guardada em config.json; 'res' é as duas coisas (70 a 100% no
# arquivo, PS2 e Máxima em IW_RES); 'win' é feita na janela já aberta. O primeiro valor é o padrão do jogo.
OPTIONS = (
    ('win', 'window', 'Janela do jogo', 'Como ela abre. Dentro do jogo, a tecla F alterna a tela cheia.',
     (('padrao', 'Padrão'), ('1280x720', '1280 x 720'), ('cheia', 'Tela cheia'))),
    ('env', 'IW_WIDE', 'Formato da tela', '16:9 mostra mais cenário. 4:3 é o do PS2, com barras pretas.',
     (('1', '16:9'), ('0', '4:3'))),
    ('res', 'resolution', 'Resolução interna', 'Menos de 100% alivia a placa de vídeo. PS2 é a original.',
     (('100', '100%'), ('90', '90%'), ('80', '80%'), ('70', '70%'), ('1', 'PS2'), ('4', 'Máxima'))),
    ('file', 'menus', 'Menus em 16:9', 'Esticados até as bordas ou no formato original, no centro.',
     (('stretched', 'Esticados'), ('border', 'Moldura dourada'), ('black', 'Barras pretas'))),
    ('file', 'hud', 'Barras de vida em 16:9', 'Onde ficam vida, ki e tempo durante a luta.',
     (('edges', 'Nas bordas'), ('middle', 'No centro'), ('stretched', 'Esticadas'))),
    ('env', 'IW_GRADE', 'Cores', 'Realçadas: mais contraste e saturação que no PS2.',
     (('1', 'Realçadas'), ('0', 'Originais'))),
    ('env', 'IW_SKIN', 'Skin de teste', 'A primeira roupa do Goku, só na forma normal. Só você vê.',
     (('0', 'Nenhuma'), ('1', 'Preto e dourado'), ('2', 'Astronauta'))),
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
    for _f, _a in (('GetWindowLongW', [INT]), ('SetWindowLongW', [INT, ctypes.c_long]), ('ShowWindow', [INT]), ('IsIconic', []), ('IsWindowVisible', []),
                   ('SetWindowPos', [PTR, INT, INT, INT, INT, DWORD]), ('GetWindowRect', [PTR]), ('GetClientRect', [PTR]), ('GetWindowThreadProcessId', [PTR]),
                   ('PostMessageW', [DWORD, ctypes.c_size_t, ctypes.c_ssize_t]), ('GetClassNameW', [ctypes.c_wchar_p, INT])):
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


class Rect(ctypes.Structure):
    _fields_ = [(n, ctypes.c_long) for n in 'ltrb']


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


def game_window(pid):
    """A janela do jogo (não uma caixa de mensagem dele), ou None"""
    found = []

    @ctypes.WINFUNCTYPE(INT, PTR, ctypes.c_ssize_t)
    def each(h, _):
        p, name = DWORD(), ctypes.create_unicode_buffer(64)
        U32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and U32.IsWindowVisible(h):
            U32.GetClassNameW(h, name, 64)
            if name.value.startswith('SDL'):
                found.append(h)
        return 1
    U32.EnumWindows(each, 0)
    return found[0] if found else None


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
         'mods': tuple(('l', x, y, x + dx, y + dy, 2) for x, y, dx, dy in (
             (4, 4, 6, 0), (4, 10, 6, 0), (4, 4, 0, 6), (10, 4, 0, 6), (14, 4, 6, 0), (14, 10, 6, 0), (14, 4, 0, 6), (20, 4, 0, 6),
             (4, 14, 6, 0), (4, 20, 6, 0), (4, 14, 0, 6), (10, 14, 0, 6), (14, 17, 6, 0), (17, 14, 0, 6))),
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


def ball_png(size):
    """O emblema do launcher: uma esfera laranja com quatro estrelas, calculada (nenhuma arte do jogo)"""
    light, mid, dark, red = rgb('#FFE0A0'), rgb('#F7A128'), rgb('#A84A08'), rgb('#C3261C')
    stars = []
    for sx, sy in ((-.21, -.23), (.23, -.17), (-.17, .23), (.26, .24)):
        pts = []
        for k in range(10):
            a, r = math.radians(-90 + 36 * k), .07 if k % 2 else .165
            pts += [sx + r * math.cos(a), sy + r * math.sin(a)]
        stars.append((sx, sy, pts))
    one, rows = 2 / size, []
    for j in range(size):
        row, y = bytearray(), (j + .5) * one - 1
        for i in range(size):
            x = (i + .5) * one - 1
            a = unit((1 - math.hypot(x, y)) / one + .5)
            if not a:
                row += b'\0\0\0\0'
                continue
            t = math.hypot(x + .36, y + .42) / 1.5
            c = mix(light, mid, t / .42) if t < .42 else mix(mid, dark, unit((t - .42) / .6))
            for sx, sy, pts in stars:
                if abs(x - sx) < .2 and abs(y - sy) < .2:
                    c = mix(c, red, unit(.5 - poly_dist(x, y, pts) / one) * .95)
            c = mix(c, (255, 255, 255), unit(1 - math.hypot((x + .42) / .34, (y + .56) / .2)) * .75)
            row += bytes((int(c[0]), int(c[1]), int(c[2]), int(255 * a)))
        rows.append(bytes(row))
    return png(size, size, rows)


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
VERSION = '1.2'              # a desta cópia; as publicadas são as tags do GitHub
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


def newer_release():
    """A versão publicada mais nova que esta, ou None; ValueError com o motivo"""
    try:
        q = urllib.request.Request('https://api.github.com/repos/%s/releases/latest' % REPO, headers={'User-Agent': 'InfiniteWorld'})
        with urllib.request.urlopen(q, timeout=8) as f:
            tag = str(json.loads(f.read(1 << 20))['tag_name']).lstrip('v')
    except (OSError, ValueError, KeyError, TypeError):
        raise ValueError('Não consegui ver as versões no GitHub agora.') from None

    def parts(v):
        return [int(n) for n in re.findall(r'\d+', v)]
    return tag if parts(tag) > parts(VERSION) else None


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
        self.k = max(.6, min(float(root.tk.call('tk', 'scaling')) * .75, sw / W, (sh - 48) / H))
        w, h = self.px(W), self.px(H)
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
        self.feed_items = []
        self.feed_status = ''
        self.feed_busy = False
        self._drag = None
        self._last_iso_seen = None
        self.pics, self.sizes = {}, {}
        self.spots = {'bar': [], 'side': [], 'page': []}
        self.entries, self.focus, self.default = [], None, None
        self.uid, self.tab = 0, 'jogo'
        self.proc, self.played, self.came_back = None, 0, True
        self.toast_job = None

        self.canvas = tk.Canvas(root, width=w, height=h, bg=BG, highlightthickness=0, bd=0)
        self.canvas.pack(fill='both', expand=True)
        for key, fn in (('<Tab>', lambda e: self.move_focus(1)), ('<Shift-Tab>', lambda e: self.move_focus(-1)), ('<Return>', self.key_enter),
                        ('<space>', self.key_space), ('<Escape>', self.key_esc), ('<Left>', lambda e: self.key_side('left')),
                        ('<Right>', lambda e: self.key_side('right'))):
            root.bind(key, fn)
        root.protocol('WM_DELETE_WINDOW', self.close)
        root.iconphoto(False, self.pic(('ball', 64), lambda: ball_png(64)))
        self.draw_titlebar()
        self.show('jogo')
        self.root.after(10, self.to_taskbar)
        self.listen()
        self.watch()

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
            self.sizes[key] = int(self.root.tk.call('font', 'measure', self.font(style), t)) / self.k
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

    def ball(self, size):
        n = self.px(size)
        return self.pic(('ball', n), lambda: ball_png(n))

    def put(self, x, y, pic, anchor='nw', tag='page'):
        return self.canvas.create_image(self.px(x), self.px(y), image=pic, anchor=anchor, tags=tag)

    def card(self, x, y, w, h, fill=CARD, low=None, line=EDGE, r=16, under=None):
        """under: um item já desenhado: o cartão vai para trás dele (quando a altura só se sabe depois do conteúdo)"""
        i = self.put(x, y, self.box_pic(w, h, r, fill, low, line))
        if under:
            self.canvas.tag_lower(i, under)

    def rule(self, x, y, w):
        self.canvas.create_line(self.px(x), self.px(y), self.px(x + w), self.px(y), fill=EDGE, tags='page')

    def head(self, title, sub, color=TEXT):
        """O título da página; devolve onde começa o conteúdo"""
        self.txt(X0, BAR + 18, title, 'h1', color, w=CW)
        return self.low(self.txt(X0, BAR + 60, sub, 'b', DIM, w=CW)) + 18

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
        self.put(x, y, self.box_pic(full, h, 9, INNER, None, EDGE), tag=('page', tag))
        pill = c.create_image(0, 0, anchor='nw', tags=('page', tag))
        ids = [self.txt(xs[i] + ws[i] / 2, cy, t, 'sb', DIM, 'center', tag=('page', tag)) for i, (_, t) in enumerate(opts)]

        def paint(_=0, over=-1):
            at = st['at']
            c.coords(pill, self.px(xs[at]), self.px(y + 3))
            c.itemconfig(pill, image=self.box_pic(ws[at], h - 6, 7, '#FFAF38', '#F08C14'))
            for j, t in enumerate(ids):
                c.itemconfig(t, fill=INK if j == at else TEXT if j == over else DIM)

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
            a, b, line = ('#FFAF38', '#F08C14', None) if st['on'] else (INNER, None, '#5464B4' if s == 1 else EDGE2)
            c.itemconfig(bg, image=self.box_pic(46, 26, 13, a, b, line))
            c.itemconfig(knob, image=self.icon('dot', 18, INK if st['on'] else TEXT if s == 1 else DIM))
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
                     relief='flat', bd=0, highlightthickness=0, font=self.font('b'))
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
        room = control(x + w, y + h / 2) - x - 20
        self.txt(x, y + h / 2 - 1, title, 'bb', TEXT, 'sw', w=room)
        return self.txt(x, y + h / 2 + 1, desc, 's', DIM, w=room, mid=mid)

    # ---- teclado
    def ring(self):
        self.canvas.delete('ring')
        s = self.focus
        if s and not s.entry:
            x, y, w, h = s.box
            self.put(x - 4, y - 4, self.box_pic(w + 8, h + 8, 13, None, None, CYAN, 2), tag='ring')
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
        c.create_rectangle(0, 0, self.px(W), self.px(BAR), fill=TITLE, outline='', tags='grip')
        self.title_end = c.bbox(self.txt(18, BAR / 2, 'DBZ: INFINITE WORLD', 'tag', SOFT, 'w', tag='grip'))[2] / self.k
        for j, (name, cmd, hot, down) in enumerate((('min', self.minimize, CARD2, EDGE), ('x', self.close, '#C2323F', '#962431'))):
            x, tag = W - 92 + j * 46, self.new_tag()
            r = c.create_rectangle(self.px(x), 0, self.px(x + 46), self.px(BAR), fill=TITLE, outline='', tags=tag)
            g = c.create_image(self.px(x + 23), self.px(BAR / 2), tags=tag)

            def paint(st, r=r, g=g, name=name, hot=hot, down=down):
                c.itemconfig(r, fill=(TITLE, hot, down, TITLE)[st])
                c.itemconfig(g, image=self.icon(name, 24, TEXT if st in (1, 2) else SOFT))
            self.spot('bar', (x, 0, 46, BAR), cmd, paint, tag, busy_ok=True)
        c.tag_bind('grip', '<ButtonPress-1>', self._start_drag)
        c.tag_bind('grip', '<B1-Motion>', self._do_drag)
        c.tag_bind('grip', '<ButtonRelease-1>', self._end_drag)
        c.create_rectangle(0, 0, self.px(W) - 1, self.px(H) - 1, outline=EDGE, tags='frame')

    def toast(self, text, color=GREEN):
        """Um aviso curto na barra do título, onde não cobre nada"""
        self.canvas.delete('toast')
        x = W - 108
        self.txt(x, BAR / 2, text, 'sb', color, 'e', w=x - self.title_end - 30, tag=('toast', 'grip'))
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
        c.create_rectangle(0, self.px(BAR), self.px(SB), self.px(H), fill=SIDE, outline='', tags='sidebar')
        self.put(SB / 2, 82, self.ball(44), 'center', 'sidebar')
        for i, (key, label, icon) in enumerate((('jogo', 'Jogo', 'play'), ('mods', 'Mods', 'mods'), ('online', 'Online', 'online'), ('config', 'Config', 'config'))[:1 if SO_APK else None]):
            y, tag, here = 126 + i * 78, 'nav_' + key, self.page_name == key
            bg = c.create_image(self.px(8), self.px(y), anchor='nw', tags=('sidebar', tag))
            ic = c.create_image(self.px(SB / 2), self.px(y + 26), tags=('sidebar', tag))
            tx = self.txt(SB / 2, y + 53, label, 'tag', DIM, 'center', tag=('sidebar', tag))

            def paint(st, bg=bg, ic=ic, tx=tx, icon=icon, here=here):
                over, off = st in (1, 2), st == 3
                c.itemconfig(bg, image=self.box_pic(SB - 16, 70, 12, CARD2 if here else '#10173A' if over else SIDE, None, EDGE2 if here else None))
                c.itemconfig(ic, image=self.icon(icon, 24, ORANGE if here else '#3F4A7C' if off else TEXT if over else DIM))
                c.itemconfig(tx, fill=TEXT if here or over else '#4A568C' if off else DIM)
            self.spot('side', (8, y, SB - 16, 70), lambda k=key: self.show(k), paint, tag)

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
        {'jogo': self.draw_jogo, 'mods': self.draw_mods, 'online': self.draw_online, 'config': self.draw_config, 'build': self.draw_build,
         'done': self.draw_done, 'failed': self.draw_failed}[name]()
        self.canvas.tag_raise('frame')

    # ---- página Jogo
    def isos(self):
        return find_isos(self.iso_arg or self.cfg.get('iso'), self.cfg.get('iso_dir'))

    def draw_jogo(self):
        iso = next(iter(self.isos()), None)
        self._last_iso_seen = iso
        if SO_APK:
            self.draw_so_apk(iso)
            return
        ok = game_ready()
        y, h, ball = BAR + 24, 264, 190
        self.card(X0, y, CW, h, '#1F2A68', '#10173A', EDGE2, 20)
        self.put(X1 - 38, y + h / 2, self.ball(ball), 'e')
        x, room = X0 + 34, CW - 34 - ball - 38 - 30
        if ok:
            tag, color = 'PRONTO PARA JOGAR', GREEN
            sub = 'Versão ONLINE compilada em ' + fmt_date(self.state['built']) + '.' if self.state.get('built') else 'Versão ONLINE instalada.'
        elif iso:
            tag, color, sub = 'FALTA COMPILAR', HOT, 'O executável é gerado aqui, a partir do seu .iso. O primeiro build leva alguns minutos.'
        else:
            tag, color, sub = 'FALTA O .ISO', HOT, 'Coloque sua cópia do jogo (USA, SLUS-21842) na pasta ISO ou escolha o arquivo.'
        self.txt(x, y + 32, tag, 'tag', color)
        self.txt(x, y + 52, 'Dragon Ball Z: Infinite World', 'h1', TEXT, w=room)
        self.para(x, y + 100, sub, room, 'b', SOFT, maxh=44)
        by = y + h - 84
        if ok:
            self.default = self.play
            b = self.button(x, by, 'Iniciar jogo', self.play, 'pri', h=50, style='go', icon='play').box
            if iso:
                self.button(b[0] + b[2] + 12, by, 'Compilar de novo', lambda: self.start_build(iso), h=50)
        else:
            self.default = (lambda: self.start_build(iso)) if iso else self.pick
            self.button(x, by, 'Compilar versão ONLINE' if iso else 'Escolher .iso', self.default, 'pri', h=50, style='go')

        y += h + 16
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
        self.txt(x, y + 14, tag, 'tag', MUTED, w=room)
        self.txt(x, y + 34, name, 'bb', TEXT, w=room, mid=True)
        self.txt(x, y + 57, where, 's', DIM, w=room, mid=True)

        y += 112
        h = H - 24 - y
        self.card(X0, y, CW, h)
        self.txt(x, y + 16, 'CONTROLES DO TECLADO', 'tag', MUTED)
        self.txt(X1 - 24, y + 15, 'Um controle de Xbox ou compatível também funciona.', 's', DIM, 'ne')
        keys = (('Setas', 'Direcional'), ('W A S D', 'Analógico esquerdo'), ('F', 'Tela cheia'),
                ('J', 'Quadrado'), ('K', 'X'), ('I', 'Triângulo'), ('L', 'Círculo'), ('Q  E', 'L1, R1'), ('U  O', 'L2, R2'),
                ('Enter', 'START'), ('Backspace', 'SELECT'), ('Segurar SELECT', 'Menu HACKS'))
        cols = 4
        cw, rh = (CW - 48) / cols, (h - 54) / 3
        for i, (key, what) in enumerate(keys):
            kx, cy, kw = x + i // 3 * cw, y + 44 + (i % 3 + .5) * rh, self.width(key, 'sb') + 20
            self.put(kx, cy - 13, self.box_pic(kw, 26, 7, CARD2, None, EDGE2))
            self.txt(kx + kw / 2, cy, key, 'sb', TEXT, 'center')
            self.txt(kx + kw + 10, cy, what, 's', SOFT, 'w', w=cw - kw - 22)

    def draw_so_apk(self, iso):
        """O pacote do Android: daqui so sai o .apk"""
        apk = os.path.join(JOGO, builder.APK_NAME) if builder else ''
        ok = os.path.isfile(apk)
        y, h, ball = BAR + 24, 264, 190
        self.card(X0, y, CW, h, '#1F2A68', '#10173A', EDGE2, 20)
        self.put(X1 - 38, y + h / 2, self.ball(ball), 'e')
        x, room = X0 + 34, CW - 34 - ball - 38 - 30
        self.txt(x, y + 32, 'VERSÃO PARA CELULAR' if iso else 'FALTA O .ISO', 'tag', GREEN if ok else HOT)
        self.txt(x, y + 52, 'Infinite World Online', 'h1', TEXT, w=room)
        self.para(x, y + 100, 'O .apk está pronto. Gere de novo se trocar de versão.' if ok else 'O .apk é gerado aqui, a partir do seu .iso. Leva uns 10 minutos na primeira vez.' if iso
                  else 'Coloque sua cópia do jogo (USA, SLUS-21842) na pasta ISO ou escolha o arquivo.', room, 'b', SOFT, maxh=44)
        make = (lambda: self.start_build(iso, True)) if iso else self.pick
        self.default = (lambda: self.open_path(JOGO)) if ok else make
        b = self.button(x, y + h - 84, 'Abrir pasta do .apk' if ok else 'Gerar .apk' if iso else 'Escolher .iso', self.default, 'pri', h=50, style='go').box
        if ok and iso:
            self.button(b[0] + b[2] + 12, y + h - 84, 'Gerar de novo', make, h=50)
        y += h + 16
        self.card(X0, y, CW, 96)
        right = self.buttons(X1 - 24, y + 29, ((('Escolher .iso', self.pick),) if iso else ()) + (('Abrir pasta ISO', self.open_iso_dir),), right=True)
        room = right - X0 - 24 - 24
        self.txt(X0 + 24, y + 14, 'SUA CÓPIA DO JOGO', 'tag', MUTED, w=room)
        self.txt(X0 + 24, y + 34, os.path.basename(iso) if iso else 'Nenhum .iso encontrado', 'bb', TEXT, w=room, mid=True)
        self.txt(X0 + 24, y + 57, os.path.dirname(iso) if iso else 'Procuro em ' + (self.cfg.get('iso_dir') or ISO_DIR), 's', DIM, w=room, mid=True)
        y += 112
        self.card(X0, y, CW, H - 24 - y)
        self.txt(X0 + 24, y + 16, 'DEPOIS, NO CELULAR (ANDROID 9 OU MAIS NOVO, 64 BITS)', 'tag', MUTED)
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
            self.proc = subprocess.Popen([EXE], cwd=JOGO, env=dict(os.environ, **self.game_env()))
        except Exception as e:
            messagebox.showerror('Jogo', f'Não consegui abrir o jogo: {e}')
            return
        self.came_back = False
        self.toast('Abrindo o jogo…')
        self.set_window(self.cfg.get('window'), time.time() + 10)

    def game_env(self):
        """Só o que difere do padrão do jogo, e só o que está em OPTIONS"""
        saved = self.cfg.get('env') or {}
        out = {key: saved[key] for kind, key, _, _, vals in OPTIONS if kind == 'env' and saved.get(key) in [v for v, _ in vals[1:]]}
        if saved.get('IW_RES') in ('1', '4'):
            out['IW_RES'] = saved['IW_RES']
        return out

    def set_window(self, mode, until):
        """O jogo não tem opção de janela: espera a dele aparecer e a ajusta (tela cheia: a tecla F, que é a do jogo)"""
        if mode in ('1280x720', 'cheia') and U32:
            h = game_window(self.proc.pid)
            if not h and self.proc.poll() is None and time.time() < until:
                self.root.after(80, lambda: self.set_window(mode, until))
                return
            if h and mode == 'cheia':
                U32.PostMessageW(h, 0x100, 0x46, 1 | 0x21 << 16)
                U32.PostMessageW(h, 0x101, 0x46, 1 | 0x21 << 16 | 3 << 30)
            elif h:
                o, i = Rect(), Rect()
                U32.GetWindowRect(h, ctypes.byref(o))
                U32.GetClientRect(h, ctypes.byref(i))
                w, t = 1280 + o.r - o.l - i.r, 720 + o.b - o.t - i.b
                U32.SetWindowPos(h, None, (o.l + o.r - w) // 2, max(0, (o.t + o.b - t) // 2), w, t, 0x14)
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
        self.state = {'mode': 'online', 'exe': os.path.relpath(res['exe'], LAUNCH), 'iso': self.job.iso, 'seconds': res['seconds'],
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
        self.txt(X0, BAR + 18, 'Compilando', 'h1', TEXT)
        self.build_sub = self.txt(X0, BAR + 60, '', 'b', DIM)
        y = 140
        self.card(X0, y, CW, 278)
        self.draw_stages(X0 + 24, y + 13, CW - 48)
        y, by = y + 294, H - 24 - 38
        h = by - 16 - y
        self.card(X0, y, CW, h, INNER)
        i = self.txt(X0 + 18, y + 12, 'X\nX', 'mono', '#B9C6EE')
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
                                               'b', CW, True))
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
                                  'text': self.txt(x + 32, cy, s['title'], 'b', MUTED, 'w', w=bx - x - 60),
                                  'bar': self.put(bx, cy, self.box_pic(bw, 10, 5, INNER, None, EDGE2), 'w'),
                                  'fill': self.canvas.create_image(0, 0, anchor='w', tags='page'), 'n': self.txt(x + w, cy, '', 'sb', CYAN, 'e'),
                                  'at': (bx, cy, bw)})
        self.refresh_stages()

    def refresh_stages(self):
        c = self.canvas
        look = {'wait': ('#4C588E', MUTED, 'b'), 'run': (ORANGE, TEXT, 'bb'), 'done': (GREEN, SOFT, 'b'), 'error': (RED, TEXT, 'bb'), 'cancel': (DIM, SOFT, 'b')}
        for s, u in zip(self.stages, self.stage_ui):
            run = s['state'] == 'run'
            (bx, cy, bw), n = u['at'], s['n'] if run and s['n'] and s['n'][1] else None
            if u['seen'] != (s['state'], n):
                if u['seen'][0] != s['state']:
                    mark, color, style = look[s['state']]
                    c.itemconfig(u['mark'], image=self.icon(s['state'], 20, mark))
                    c.itemconfig(u['text'], fill=color, font=self.font(style))
                for i in ('bar', 'fill'):
                    c.itemconfig(u[i], state='normal' if run else 'hidden')
                if n:      # (a contagem de verdade: feitos / total)
                    u['pic'] = self.box_pic(max(10, bw * min(1, n[0] / n[1])), 10, 5, '#FFB64A', '#F08C14', keep=False)
                    c.itemconfig(u['fill'], image=u['pic'] if n[0] else '')
                    c.coords(u['fill'], self.px(bx), self.px(cy))
                self.set_text(u['n'], '%d/%d' % n if n else '')
                u['seen'] = s['state'], n
            if run and not n:      # (nada a contar: uma marca que anda, sem número)
                c.itemconfig(u['fill'], image=self.box_pic(56, 10, 5, '#6B7AC0'))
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
        self.txt(X0 + 24, y + 16, 'EXECUTÁVEL', 'tag', MUTED)
        self.txt(X0 + 24, y + 36, EXE, 'b', TEXT, w=CW - 48, mid=True)
        self.default = self.play
        b = self.button(X0 + 24, y + 76, 'Iniciar jogo', self.play, 'pri', icon='play').box
        self.buttons(b[0] + b[2] + 10, y + 76, (('Abrir pasta do jogo', self.open_jogo_dir), ('Ver log', self.open_log), ('Voltar', lambda: self.show('jogo'))))
        y += 150
        self.card(X0, y, CW, 278)
        self.draw_stages(X0 + 24, y + 13, CW - 48)

    def draw_apk(self):
        y = self.head('Versão para celular pronta', 'Só para você: o .apk leva o código do jogo. Não publique nem mande para ninguém.', GREEN)
        t = self.txt(X0 + 24, y + 16, 'NO CELULAR', 'tag', MUTED)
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

    # ---- página Online
    def draw_online(self):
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
                ('delay', 'Atraso dos controles', 'Mais alto aguenta conexão pior.',
                 lambda xr, cy: self.choice(xr, cy, [(i, str(i)) for i in range(1, 9)], on['delay'], lambda v: on.update(delay=v))),
                ('region', 'Sua região', 'Rivais perto vêm primeiro.',
                 lambda xr, cy: self.choice(xr, cy, REGIONS, on['region'], lambda v: on.update(region=v))),
                ('port', 'Porta', 'TCP, de 1024 a 65535. O padrão é 7777.', field('port', str(num('port', 7777, 1024, 65535)), 100, 5)),
                ('visible', 'Mostrar minha sala', 'Nas listas de quem procura partida.',
                 lambda xr, cy: self.switch(xr, cy, on['visible'], lambda v: on.update(visible=v)))):
            self.online_help[key] = self.row(x, at, w, title, desc, control, rh), desc
            at += rh
            self.rule(x, at, w)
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

    def check_update(self):
        i, button = self.update_id, self.update_btn
        button.set(False)

        def done(v):
            button.set(True)
            self.canvas.itemconfig(i, text='Você tem a mais nova.' if not v else 'Saiu a %s. Abri a página dela.' % v, fill=GREEN if not v else HOT)
            if v:
                os.startfile('https://github.com/%s/releases' % REPO)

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
        self.choice(X1, BAR + 38, (('jogo', 'Vídeo do jogo'), ('launcher', 'Launcher'), ('arquivos', 'Arquivos')), self.tab, go, 38)
        rows = {'jogo': self.rows_game, 'launcher': self.rows_launcher, 'arquivos': self.rows_files}[self.tab]()
        rh = min(68, (H - 24 - y - 16) / len(rows))
        self.card(X0, y, CW, rh * len(rows) + 16)
        for i, (title, desc, control) in enumerate(rows):
            if i:
                self.rule(X0 + 24, y + 8 + i * rh, CW - 48)
            self.row(X0 + 24, y + 8 + i * rh, CW - 48, title, desc, control, rh, mid=os.sep in desc)

    def option(self, kind, key, vals):
        """O valor atual de uma opção do jogo"""
        env, first = self.cfg.get('env') or {}, vals[0][0]
        if kind == 'win':
            return self.cfg.get(key, first)
        if kind == 'env':
            return env.get(key, first)
        return kind == 'res' and env.get('IW_RES') or read_kv(SETTINGS).get(key, '').strip() or first

    def set_option(self, kind, key, vals, v):
        """False: não mudou"""
        env = dict(self.cfg.get('env') or {})
        if kind == 'win':
            self.set_cfg(key, v)
        elif kind == 'env':
            env[key] = v
            if v == vals[0][0]:
                del env[key]
        elif kind == 'res' and v in ('1', '4'):
            env['IW_RES'] = v
        else:
            if game_running():
                self.toast('Feche o jogo primeiro: ele grava essa opção também.', RED)
                return False
            try:
                os.makedirs(JOGO, exist_ok=True)
                write_kv(SETTINGS, {key: v})
            except OSError as e:
                self.toast('Não consegui gravar settings.txt: %s' % (e.strerror or e), RED)
                return False
            if kind == 'res':
                env.pop('IW_RES', None)
        self.set_cfg('env', env or None)
        self.toast('Salvo. Vale na próxima vez que o jogo abrir.')

    def rows_game(self):
        def control(kind, key, vals):
            return lambda xr, cy: self.choice(xr, cy, vals, self.option(kind, key, vals), lambda v: self.set_option(kind, key, vals, v))
        return [(title, desc, control(kind, key, vals)) for kind, key, title, desc, vals in OPTIONS]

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

    # ---- página Mods
    def draw_mods(self):
        y = self.head('Mods da comunidade', 'Publicados no GameBanana para Infinite World. O launcher só lista e abre a página de cada um.')
        self.buttons(X1, BAR + 19, (('Atualizar', self.refresh_mods),), right=True)
        h = H - 24 - y
        self.card(X0, y, CW, h)
        if not self.feed_items:
            if not self.feed_busy and not self.feed_status:
                self.load_feed()
            self.txt(X0 + CW / 2, y + h / 2, 'Carregando a lista…' if self.feed_busy else self.feed_status, 'b', DIM, 'center', wrap=CW - 80, justify='center')
            return
        rh = min(68, (h - 16) / 8)
        for i, item in enumerate(self.feed_items[:8]):
            name = item.get('_sName') or item.get('name') or 'Mod'
            author = ((item.get('_aSubmitter') or {}).get('_sName')) or ((item.get('author') or {}).get('name', ''))
            url = str(item.get('_sProfileUrl') or item.get('url') or item.get('profile_url') or '')
            if i:
                self.rule(X0 + 24, y + 8 + i * rh, CW - 48)
            self.row(X0 + 24, y + 8 + i * rh, CW - 48, str(name), 'por ' + str(author) if author else 'GameBanana',
                     self.btns(('Abrir página', lambda u=url: self.open_mod(u))), rh)

    def open_mod(self, url):
        if not url.startswith('https://gamebanana.com/'):      # (o endereço vem da internet: só páginas do site)
            url = 'https://gamebanana.com/games/8172'
        try:
            os.startfile(url)
        except OSError:
            pass

    def refresh_mods(self):
        if not self.feed_busy:
            self.feed_items, self.feed_status = [], ''
            self.show('mods')

    def load_feed(self):
        def run():
            req = urllib.request.Request('https://gamebanana.com/apiv11/Game/8172/Subfeed?_nPage=1&_nPerpage=15', headers={'User-Agent': UA, 'Accept': 'application/json'})
            with urllib.request.urlopen(req, timeout=15) as r:
                data = json.loads(r.read().decode('utf-8', 'ignore'))
            return [rec for rec in data.get('_aRecords') or [] if isinstance(rec, dict)] if isinstance(data, dict) else []

        def end(items, status):
            self.feed_busy, self.feed_items, self.feed_status = False, items, status
            if self.page_name == 'mods':
                self.show('mods')
        self.feed_busy = True
        self.work(run, lambda items: end(items, 'Nenhum mod encontrado.'),
                  lambda e: end([], 'Não consegui carregar a lista. Confira sua conexão e clique em Atualizar.'))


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
