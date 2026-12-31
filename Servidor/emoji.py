"""Gerado por Painel/emojis.py. O texto guardado leva o emoji de verdade; so no envio ao jogo ele vira o byte 0x80+i."""
TABLE = [('😀', ':D'), ('😂', 'kkk'), ('😉', ';)'), ('😍', '<3'), ('😎', 'B)'), ('😢', ":'("), ('😡', '>:('), ('😮', ':O'), ('🤔', 'hmm'), ('😴', 'zzz'), ('👍', '(y)'), ('👎', '(n)'), ('👏', '(palmas)'), ('🔥', '(fogo)'), ('❤', '<3'), ('⭐', '*'), ('🎉', '(festa)'), ('🎁', '(presente)'), ('💪', '(força)'), ('👊', '(soco)'), ('🏆', '(troféu)'), ('💰', '($)'), ('⚡', '(raio)'), ('🐉', '(esfera)'), ('🔑', '(chave)'), ('👑', '(coroa)'), ('💀', '(caveira)'), ('🙏', '(por favor)')]
SINCE = (1, 9, 4)      # jogos DEPOIS desta versao desenham; os de antes recebem o texto
CHARS = {c for c, _ in TABLE}


def wire(text, version):
    """O texto como vai para o jogo desta versao."""
    if text.isascii():
        return text
    draws = bool(version) and tuple(int(x) for x in version.split('.') if x) > SINCE
    text = text.replace('\ufe0f', '')
    for i, (c, alt) in enumerate(TABLE):
        text = text.replace(c, chr(0x80 + i) if draws else alt)
    return text
