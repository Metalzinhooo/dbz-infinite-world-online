"""Regras do server: o dano e as capsulas do online, que o dono muda no Painel e valem na luta seguinte.
Vao aos jogos numa linha antes do START (so quando algo saiu do original), e o jogo de quem hospeda passa a mesma ao outro,
a quem assiste e ao replay (runtime/netplay.c, runtime/tune.h, onde estao os mesmos numeros de fabrica, na mesma ordem)."""

import json
import os
import re

WHO = ("Goku", "Goku GT", "Kid Gohan", "Teen Gohan", "Gohan", "Saiyaman", "Goten", "Vegeta", "Vegeta GT", "Trunks", "Kid Trunks", "Krillin",
       "Piccolo", "Tien", "Yamcha", "Hercule", "Videl", "Saiyaman 2", "Pan", "Raditz", "Nappa", "Ginyu", "Recoome", "Frieza", "Android 16",
       "Android 17", "Android 18", "Dr. Gero", "Cell", "Majin Buu", "Super Buu", "Kid Buu", "Dabura", "Cooler", "Bardock", "Broly", "Syn Shenron",
       "Saibaman", "Baby", "Super 17", "Janemba", "Pikkon")
# capsulas.json: [numero do nivel 1, nome, cor, niveis, tipo, o que faz, lutadores]
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'capsulas.json'), encoding='utf-8') as _f:
    ALL = json.load(_f)
CAPS = {c[0]: (c[2], c[3]) for c in ALL}

HITS = 64                               # golpes com dano proprio: o mesmo numero de tune.h
HIT = re.compile(r'^(\d{1,3})-([0-9a-f]{1,4})-([1-9]\d?)$')     # lutador-golpe-hit, como o treino mostra
AFTER = (1, 9, 4)                       # so jogos DEPOIS desta versao sabem ler a linha

# (chave, nome, menor, maior, fabrica, unidade, explicacao)
NUMBERS = [
    ('barras', 'Barras de vida', 1, 9, 5, 'barras', 'Vida de cada lutador.'),
    ('supremo', 'Dano do supremo', 0, 4000, 1000, 'de dano', 'Os de até 4 barras de ki. Uma barra de vida são 1000.'),
    ('supremo5', 'Dano do supremo de 5 barras', 0, 5000, 1200, 'de dano', ''),
    ('poder2', 'Poder de 2 barras', 0, 2000, 500, 'de dano', ''),
    ('poder1', 'Poder de 1 barra', 0, 2000, 250, 'de dano', ''),
    ('dez', 'Kamehameha 10x e Galick Gun SSJ4', 0, 3000, 600, 'de dano', ''),
    ('especial_cansa', 'Cansaço dos especiais', 0, 200, 50, '%', '100% é o do jogo original.'),
    ('descanso', 'Velocidade do descanso', 1, 100, 20, 'vezes', 'Quão rápido a fadiga some.'),
    ('combo', 'Sequência com dano cheio até', 0, 3000, 320, 'de dano', 'Golpes normais: depois disso tiram só uma parte.'),
    ('combo_resto', 'Dano depois do limite', 0, 100, 100, '%', '100% = só a escala de combo.'),
    ('resets', 'Resets por combo', 0, 20, 3, 'resets', 'O próximo arremessa o rival.'),
    ('forma', 'Força das transformações', 0, 200, 50, '%', '100% é a do jogo original.'),
    ('pikkon', 'Chute triplo do Pikkon', 0, 100, 40, '%', 'Quanto vale cada um dos três.'),
    ('pikkon_especial', 'Especial do Pikkon após combo', 0, 100, 60, '%', ''),
    ('queda', 'Combo: perda a cada golpe', 0, 20, 7, '%', 'A partir do 3º golpe. Menor = combo mais forte.'),
    ('minimo', 'Combo: dano mínimo por golpe', 0, 100, 35, '%', 'Nenhum golpe do combo fica abaixo disto.'),
    ('parede', 'Arremesso para fora do cenário', 0, 1000, 100, 'de dano', 'Fixo, sem escala de combo. Uma barra de vida são 1000.'),
    ('cheios', 'Combo: golpes com dano cheio', 1, 20, 2, 'golpes', 'Os primeiros golpes do combo.'),
    ('sup_min1', 'Especial de 1 barra após combo: mínimo', 0, 100, 30, '%', ''),
    ('sup_min2', 'Especial de 2 barras após combo: mínimo', 0, 100, 40, '%', ''),
    ('sup_min3', 'Especial de 3+ barras após combo: mínimo', 0, 100, 50, '%', ''),
    ('sup_max', 'Teto de dano de um supremo', 0, 5000, 1500, 'de dano', 'Nenhum supremo passa disto.'),
    ('ki_golpe', 'Ki ao apanhar um golpe', 0, 1000, 75, 'de ki', ''),
    ('ki_dano', 'Ki por dano recebido', 0, 100, 25, '%', '25% = 100 de dano dão 25 de ki.'),
    ('fadiga_dano', 'Fadiga que o dano causa', 0, 200, 60, '%', '100% é a do jogo original.'),
    ('atordoado', 'Golpes para sair do cansaço', 1, 100, 10, 'golpes', ''),
]
KNOWN = {n[0]: n for n in NUMBERS}
STATES = ('padrao', 'liberada', 'proibida')

# as capsulas verdes (de equipamento) e as vermelhas (ataques: supremo e poderes). As amarelas nunca entram.
GREEN = (1, 6, 11, 14, 17, 20, 23, 26, 31, 36, 39, 42, 47, 52, 57, 60, 63, 68, 88, 93, 98, 103, 108, 116, 119, 122, 125)


def levels(first, n):
    return range(first, first + n)


def number(control, key):
    v = control.get('tune', {}).get(key)
    _, _, low, high, factory, _, _ = KNOWN[key]
    return v if isinstance(v, int) and low <= v <= high else factory


def _lines(word, ids):
    """Faixas "a-b" em linhas curtas: o jogo le cada linha em 256 letras."""
    runs = []
    for i in sorted(ids):
        if runs and i == runs[-1][1] + 1:
            runs[-1][1] = i
        else:
            runs.append([i, i])
    out, now = [], []
    for a, b in runs:
        now.append(str(a) if a == b else '%d-%d' % (a, b))
        if len(','.join(now)) > 180:
            out.append('%s %s\n' % (word, ','.join(now)))
            now = []
    if now:
        out.append('%s %s\n' % (word, ','.join(now)))
    return ''.join(out)


def line(control, caps=CAPS):
    """As linhas que vao ao jogo, ou '' quando tudo esta no original. caps: {numero: (cor, niveis)}"""
    mine = control.get('tune', {})
    states = control.get('caps', {})
    hits = control.get('hits', {})
    if not mine and not states and not hits:
        return ''
    on, off = set(), set()
    for first, state in states.items():
        color, n = caps.get(int(first), (None, 0))
        if color is None:
            continue
        ids = levels(int(first), n)
        if state == 'proibida':
            off.update(ids)
        elif state == 'liberada' and color == 'verde':
            on.update(ids)
    head = 'TUNE %s\n' % ','.join(str(number(control, n[0])) for n in NUMBERS)
    out, now = [], []
    for code, v in list(hits.items())[:HITS]:
        now.append('%s:%d' % (code.replace('-', ':'), v))
        if len(','.join(now)) > 180:
            out.append('TUNE* %s\n' % ','.join(now))
            now = []
    if now:
        out.append('TUNE* %s\n' % ','.join(now))
    return head + _lines('TUNE+', on) + _lines('TUNE-', off) + ''.join(out)


def knows(version):
    return tuple(int(x) for x in version.split('.') if x.isdigit()) > AFTER
