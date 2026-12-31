"""Rating (Glicko-2), RP e patentes. So contas: nada aqui fala com a rede nem com o banco."""
import json
import math
import os

CONFIG = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'config.json')


def load(path=''):
    """config.json, que vem com o servidor, e por cima dele o que o dono mudou (ajustes.json): uma versao nova traz
    regras novas sem perder os ajustes nem faltar campo."""
    with open(CONFIG, encoding='utf-8') as f:
        cfg = json.load(f)
    path = path or os.path.join(os.path.dirname(CONFIG), 'ajustes.json')
    if os.path.exists(path):
        with open(path, encoding='utf-8') as f:
            for k, v in json.load(f).items():
                cfg[k] = {**cfg[k], **v} if isinstance(v, dict) and isinstance(cfg.get(k), dict) else v
    return cfg


def expected(mmr, rd, omr, ord_):
    """A chance de vencer, contada a incerteza dos dois."""
    g = 1 / math.sqrt(1 + 3 * (rd * rd + ord_ * ord_) * (math.log(10) / 400) ** 2 / math.pi ** 2)
    return 1 / (1 + 10 ** (-g * (mmr - omr) / 400))


def glicko2(c, mmr, rd, vol, omr, ord_, score):
    """Uma partida como um periodo: (mmr, rd, vol) novos. score: 1 vitoria, 0.5 empate, 0 derrota."""
    k = 173.7178
    mu, phi, muj, phij = (mmr - 1500) / k, rd / k, (omr - 1500) / k, ord_ / k
    g = 1 / math.sqrt(1 + 3 * phij ** 2 / math.pi ** 2)
    e = 1 / (1 + math.exp(-g * (mu - muj)))
    v = 1 / (g * g * e * (1 - e))
    d = v * g * (score - e)
    a, tau = math.log(vol * vol), c['tau']

    def f(x):
        ex = math.exp(x)
        return ex * (d * d - phi * phi - v - ex) / (2 * (phi * phi + v + ex) ** 2) - (x - a) / tau ** 2
    lo = a
    if d * d > phi * phi + v:
        hi = math.log(d * d - phi * phi - v)
    else:
        n = 1
        while f(a - n * tau) < 0:
            n += 1
        hi = a - n * tau
    flo, fhi = f(lo), f(hi)
    while abs(hi - lo) > 1e-6:
        mid = lo + (lo - hi) * flo / (fhi - flo)
        fm = f(mid)
        if fm * fhi <= 0:
            lo, flo = hi, fhi
        else:
            flo /= 2
        hi, fhi = mid, fm
    vol = math.exp(lo / 2)
    star = math.sqrt(phi * phi + vol * vol)
    phi = 1 / math.sqrt(1 / star ** 2 + 1 / v)
    mu += phi * phi * g * (score - e)
    return 1500 + mu * k, min(c['rd'], max(c['rd_min'], phi * k)), vol


def target(c, mmr):
    """O RP que combina com um rating: e para la que ganhos e perdas puxam."""
    return max(0, (mmr - c['rp_mmr_zero']) * c['rp_por_mmr'])


def rp_change(c, rp, mmr, rd, omr, ord_, score):
    """Quanto o RP muda. Vencer alguem melhor vale mais; quem esta abaixo do proprio rating sobe mais rapido."""
    base = c['rp_base'] * (score - expected(mmr, rd, omr, ord_))
    pull = max(-.5, min(.75, (target(c, mmr) - rp) / c['puxao']))
    base *= 1 + pull if base > 0 else 1 - pull
    if score == 1:
        return round(max(c['ganho_min'], min(c['ganho_max'], base)))
    if score == 0:
        return -round(max(c['perda_min'], min(c['perda_max'], -base)))
    return round(max(-c['perda_max'], min(c['ganho_max'], base)))


def bonus(c, d, rp, score, fight, streak):
    """O que se soma ao RP de uma luta. d: o que rp_change deu; fight: 0 a primeira do confronto, 1 a revanche;
    streak: vitorias seguidas, com esta. Quem vence a revanche ganha mais; a perda dela e a de sempre, para valer a pena
    aceitar. Quem embala ganha um pouco mais, e quem esta comecando perde menos."""
    if score == 1:
        more = d * c['revanche_mais'] / 100 if fight else 0
        return round(more) + max(0, min(c['sequencia_max'], (streak - c['sequencia_de'] + 1) * c['sequencia_mais']))
    if score == 0 and rp < c['iniciante_rp']:
        return round(-d * c['iniciante_alivio'] / 100)
    return 0


def rank(ranks, rp):
    """(patente 0-12, nivel 0-2, RP em que o nivel comeca, RP do proximo nivel ou -1)"""
    flat = [(r, l, at) for r, (_, levels) in enumerate(ranks) for l, at in enumerate(levels)]
    i = max(i for i, x in enumerate(flat) if x[2] <= max(0, rp))
    return flat[i] + ((flat[i + 1][2] if i + 1 < len(flat) else -1),)
