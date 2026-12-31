"""As regras que o dono de uma sala escolhe, num numero so: e assim que vao aos jogos (runtime/netplay.c, RULE_...).
Zero e a regra de campeonato, a mesma do casual e da ranqueada."""
# nome: (primeiro bit, quantos bits, o maior valor)
PARTS = {'vida': (0, 3, 7),       # barras de vida; 0: cinco
         'tempo': (3, 3, 4),      # 0: 180 s, 1: 60, 2: 90, 3: 120, 4: 300
         'capsulas': (6, 1, 1),   # 1: valem todas
         'formas': (7, 1, 1),     # 1: sem transformacoes
         'naves': (8, 1, 1),      # 1: sem as capsulas que revivem
         'palco': (9, 4, 13),     # 0: votacao, 1: sorteado, 2 em diante: sempre aquele
         'vitorias': (13, 2, 2),  # a mais que uma, para ganhar o confronto
         'estilo': (15, 1, 1),    # 1: acelerado
         'ki': (16, 1, 1)}        # 1: sem fim


def read(text):
    """O numero que um jogo mandou, ou ValueError."""
    n = int(text, 16)
    if not 0 <= n < 1 << 17 or any(part(n, k) > v[2] for k, v in PARTS.items()):
        raise ValueError('regras invalidas')
    return n if part(n, 'vida') != 5 else n & ~7


def part(n, name):
    at, bits, _ = PARTS[name]
    return n >> at & (1 << bits) - 1
