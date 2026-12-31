"""O menu depois da luta: os dois escolhem ao mesmo tempo, o servidor decide uma vez so para os dois.

Cada menu aberto e uma votacao com numero proprio; cada pedido de um lado traz esse numero e uma ordem crescente. Um
pedido velho, repetido, de outra votacao ou fora das regras nao muda nada. O lado vem da conexao, nunca do pedido."""
import secrets
import struct
import time

REMATCH, CHANGE, LOBBY, MAIN = 0, 1, 2, 3
SHOW = 50                                                         # (passos em que a decisao fica na tela antes de valer)
NAMES = ('revanche', 'personagens', 'lobby', 'menu')
NONE = 255                                                        # (nao confirmou; sem limite de revanches)
VOTE = struct.Struct('<IHBB')                                     # votacao, ordem, linha, confirmado
BOARD = struct.Struct('<IBBBBBBBB')                               # votacao, luta, linhas, confirmados, segundos, revanches, permitidas, abertos
DECIDE = struct.Struct('<IBBBBI')                                 # votacao, luta, destino, escolhas, passo em que vale nos dois jogos


def outcome(a, b):
    """O destino de duas escolhas. O menu principal vale mais que o lobby, e os dois mais que lutar de novo."""
    if MAIN in (a, b):
        return MAIN
    if LOBBY in (a, b) or NONE in (a, b):
        return LOBBY
    return REMATCH if a == b == REMATCH else CHANGE


class Vote:
    def __init__(self, fight, left, cfg, now=time.monotonic, more=False, keeps=-1, once=False):
        """left: revanches que restam (-1: sem limite); more: o confronto nao acabou, e quem nao escolhe segue nele;
        keeps: o lado que fica com o lutador (na ranqueada, quem venceu), -1 nenhum; once: so ha as saidas, e ninguem espera muito"""
        self.more, self.keeps = more, keeps
        self.id, self.fight, self.left, self.cfg, self.now = secrets.randbits(32) | 1, fight & 255, left, cfg, now
        self.row, self.ok, self.open, self.seq = [0 if left else LOBBY] * 2, [False, False], [False, False], [0, 0]
        self.flow = None
        self.wait = min(cfg['espera_s'], 12) if more or once else cfg['espera_s']
        self.end = now() + cfg['abrir_s'] + self.wait       # (o prazo corre de vez quando os dois abriram o menu)

    def allowed(self, row, side):
        return row in (LOBBY, MAIN) or (row in (REMATCH, CHANGE) and self.left != 0 and (row != CHANGE or side != self.keeps))

    def hear(self, side, data):
        """Um pedido de um lado. True: mudou alguma coisa."""
        vid, seq, row, ok = VOTE.unpack(data)
        if vid != self.id or self.flow is not None or seq <= self.seq[side] or row > MAIN or ok > 1:
            return False
        self.seq[side] = seq
        before = self.row[side], self.ok[side], self.open[side]
        if not self.open[side]:
            self.open[side] = True
            if all(self.open):
                self.end = min(self.end, self.now() + self.wait)
        if self.ok[side]:
            self.ok[side] = bool(ok)                              # (confirmado: so desfazer; a linha nao anda junto)
        else:
            self.row[side], self.ok[side] = row, bool(ok) and self.allowed(row, side)
        if self.ok[side] and self.row[side] in (LOBBY, MAIN):     # (quem sai nao espera o prazo inteiro)
            self.end = min(self.end, self.now() + self.cfg['espera_saida_s'])
        return before != (self.row[side], self.ok[side], self.open[side])

    def choices(self):
        return [r if k else NONE for r, k in zip(self.row, self.ok)]

    def due(self):
        """Os dois confirmaram, ou o prazo acabou: o destino. None: ainda nao."""
        if self.flow is None and (all(self.ok) or self.now() >= self.end):
            self.flow = outcome(*[REMATCH if self.more and c == NONE else c for c in self.choices()])
        return self.flow

    def board(self, side=0):
        """O placar como um lado o recebe: nos 4 bits de baixo o que ele pode escolher; nos de cima, se for diferente, o outro."""
        left = NONE if self.left < 0 else min(self.left, 254)
        mine, other = (sum(self.allowed(r, s) << r for r in range(4)) for s in (side, 1 - side))
        return BOARD.pack(self.id, self.fight, *self.row, self.ok[0] | self.ok[1] << 1, max(0, min(250, int(self.end - self.now() + .99))),
                          left, mine | (other << 4 if other != mine else 0), self.open[0] | self.open[1] << 1)

    def decision(self, step):
        return DECIDE.pack(self.id, self.fight, self.flow, *self.choices(), step)
