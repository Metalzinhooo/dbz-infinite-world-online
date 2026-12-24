"""As chaves do evento das 7 esferas do Discord. O bot nao mexe no banco: deixa um pedido em dados/esferas/<id>.json,
{"id": "<id>", "conta": "<a conta do jogo ligada>"}, e o servidor da a chave, uma vez so por id, e apaga o pedido."""
import json
import logging
import os
import re

NAME = re.compile(r'[A-Za-z0-9_-]{1,60}\Z')
log = logging.getLogger('salas')


class Spheres:
    def __init__(self, server, folder):
        self.s, self.folder = server, folder

    def key(self):
        return next((k['id'] for k in self.s.cfg['loja'].get('chaves', []) if k.get('esferas')), None)

    def step(self):
        """(de poucos em poucos segundos) -> quantas chaves deu"""
        if not self.key() or not os.path.isdir(self.folder):
            return 0
        given = 0
        for name in sorted(os.listdir(self.folder))[:50]:
            if name.endswith('.json'):
                given += self.one(name[:-5], os.path.join(self.folder, name))
        return given

    def one(self, ref, path):
        bank, ok = self.s.bank, 0
        try:
            with open(path, encoding='utf-8') as f:
                q = json.loads(f.read(2000))
            pid = q['conta']
            if not NAME.match(ref) or q['id'] != ref or not isinstance(pid, str) or not bank.one('SELECT 1 FROM players WHERE id=?', pid):
                raise ValueError('pedido invalido')
        except (OSError, ValueError, KeyError, TypeError) as e:
            log.warning('esferas: o pedido %s foi posto de lado: %s', ref[:60], e)
            try:
                os.replace(path, path + '.ruim')
            except OSError:
                pass
            return 0
        with bank:
            if bank.shop.give_key(pid, self.key(), 'SPHERES', ref):
                self.s.mail.send(pid, 'VOCE JUNTOU AS 7 ESFERAS E GANHOU A CHAVE DE SHENLONG! ABRA O BAU DELA NA LOJA.', '', 'esferas:' + ref)
                log.info('esferas: %s ganhou a chave (%s)', pid, ref)
                ok = 1
        os.remove(path)                                            # (ja guardada: se isto falhar, o mesmo id nao paga de novo)
        return ok
