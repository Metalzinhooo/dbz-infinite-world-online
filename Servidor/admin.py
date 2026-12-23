#!/usr/bin/env python3
"""Cuidar do servidor, direto no banco de dados (na mesma maquina dele; pode estar ligado).

  python3 admin.py ver ID|NOME          um jogador: conta, temporada, avisos
  python3 admin.py avisos [N]           os ultimos avisos de integridade (abandono, parado, esquiva, disputa, curta, par)
  python3 admin.py partida ID           as lutas de um confronto
  python3 admin.py banir ID  /  desbanir ID
  python3 admin.py liberar ID           tira a espera por abandono
  python3 admin.py moedas ID QUANTAS    da moedas (ou tira: -100)
  python3 admin.py codigo ITEM|MOEDAS [USOS] [--dias 30] [--texto GOKU2026]
                                        cria um codigo de presente: um item da loja (config.json) ou moedas; USOS: quantas contas
  python3 admin.py codigos              os codigos criados (o texto nao fica guardado: anote na hora)
  python3 admin.py senha ID             quem esqueceu a senha: cria uma provisoria e sai de todos os aparelhos
  python3 admin.py painel               um codigo de 15 minutos para ligar o app de administracao
  python3 admin.py painel sair          tira todos os aparelhos do app
  python3 admin.py temporada fim        encerra a temporada agora: o servidor abre a proxima em ate 10 minutos
Antes do comando: --dados PASTA (padrao: dados, ao lado deste arquivo)."""
import argparse
import gzip
import os
import secrets
import shutil
import socket
import sqlite3
import sys
import time

import ranque
from banco import Bank, hash_pass
from painel import copy, pair_code


def when(t):
    return time.strftime('%d/%m/%Y %H:%M', time.localtime(t))


def find(b, who):
    rows = b.all('SELECT * FROM players WHERE id=? OR name=? ORDER BY seen DESC', who.upper(), who.upper())
    if not rows:
        sys.exit('Nenhum jogador com esse ID ou nome.')
    if len(rows) > 1:
        print('%d contas com esse nome:' % len(rows), ', '.join('%s (vista em %s)' % (r['id'], when(r['seen'])) for r in rows))
    return rows[0]


def show(b, p):
    print('%s  %s  regiao %s  criada em %s, vista em %s' % (p['id'], p['name'], p['region'], when(p['created']), when(p['seen'])))
    print('  casuais: %d V, %d D, %d E%s' % (p['w'], p['l'], p['d'], '  BANIDO' if p['banned'] else ''))
    if b.locked(p['id']):
        print('  ranqueada bloqueada por mais %d min' % (b.locked(p['id']) // 60 + 1))
    r = b.one('SELECT * FROM ranks WHERE season=? AND player=?', b.season, p['id'])
    if r:
        k, level = b.rank(r['rp'])[:2]
        rank = '%s %s, %d RP' % (b.cfg['patentes'][k][0], ('III', 'II', 'I')[level], r['rp']) if r['placed'] else 'em colocacao'
        print('  temporada %d: %s, rating %d (+-%d), %d V %d D %d E' % (b.season, rank, r['mmr'], 2 * r['rd'], r['w'], r['l'], r['d']))
    print('  moedas: %d' % b.shop.wallet(p['id'])['coins'])
    flags(b, 10, p['id'])


def flags(b, n, pid=None):
    for f in b.all('SELECT * FROM flags %s ORDER BY at DESC LIMIT ?' % ('WHERE player=?' if pid else ''), *([pid] if pid else []), n):
        print('  %s  %-8s  %s contra %s, partida %s' % (when(f['at']), f['kind'], f['player'], f['other'], f['match']))


def restore(source, path, port):
    """A copia que o app guardou (.db.gz) vira o banco do servidor. O de antes fica ao lado."""
    try:
        socket.create_connection(('127.0.0.1', port), 2).close()
        sys.exit('Desligue o servidor antes de restaurar.')
    except OSError:
        pass
    os.makedirs(os.path.dirname(path), exist_ok=True)
    new = path + '.restaurar'
    try:
        with (gzip.open if source.endswith('.gz') else open)(source, 'rb') as f, open(new, 'wb') as g:
            shutil.copyfileobj(f, g)
        d = sqlite3.connect(new)
        try:
            good, n = d.execute('PRAGMA integrity_check').fetchone()[0] == 'ok', d.execute('SELECT COUNT(*) FROM players').fetchone()[0]
        finally:
            d.close()
        if not good:
            sys.exit('Essa copia esta com defeito. Nada mudou.')
        if os.path.exists(path):
            old = os.path.join(os.path.dirname(path), 'antes-de-restaurar-%d.db' % time.time())
            copy(path, old)
            print('O banco de antes ficou em', old)
        copy(new, path)
        print('Pronto: %d contas. Pode ligar o servidor.' % n)
    except (OSError, EOFError, sqlite3.Error) as e:
        sys.exit('Nao consegui restaurar: %s' % e)
    finally:
        if os.path.exists(new):
            os.remove(new)


def main(argv=None):
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('--dados', default=os.path.join(os.path.dirname(os.path.abspath(__file__)), 'dados'))
    a.add_argument('--config', default='')
    a.add_argument('comando', choices=('ver', 'avisos', 'partida', 'banir', 'desbanir', 'liberar', 'senha', 'moedas', 'codigo', 'codigos', 'painel', 'temporada', 'restaurar'))
    a.add_argument('arg', nargs='?', default='')
    a.add_argument('quantas', nargs='?', type=int, default=0)
    a.add_argument('--dias', type=int, default=30)
    a.add_argument('--texto', default='')
    a = a.parse_args(argv)
    path = os.path.join(a.dados, 'online.db')
    if a.comando == 'restaurar':
        return restore(a.arg, path, ranque.load(a.config)['porta'])
    if not os.path.exists(path):
        sys.exit('Nao ha banco de dados em ' + path)
    b = Bank(path, ranque.load(a.config))
    if a.comando == 'avisos':
        flags(b, int(a.arg or 30))
    elif a.comando == 'partida':
        for m in b.all('SELECT * FROM matches WHERE id=? ORDER BY fight', a.arg.upper()):
            print('luta %d  %s  %s x %s  vencedor: %s  motivo: %s  RP: %+d %+d  %d s' % (
                m['fight'] + 1, when(m['at']), m['p0'], m['p1'], {0: m['p0'], 1: m['p1'], -1: 'empate'}.get(m['winner'], 'nao valeu'), m['reason'], m['d0'], m['d1'], m['secs']))
    elif a.comando == 'codigo':
        try:
            print('Codigo: %s   (%s, %d conta(s), %d dias)' % (b.shop.make_code(a.arg.upper(), a.quantas or 1, a.dias, a.texto), a.arg, a.quantas or 1, a.dias))
        except ValueError as e:
            sys.exit('Nao criei: %s' % e)
    elif a.comando == 'codigos':
        for c in b.all('SELECT *, (SELECT COUNT(*) FROM redeemed r WHERE r.hash=codes.hash) used FROM codes ORDER BY made DESC'):
            print('%s  %-12s %d de %d usos, ate %s' % (c['hash'][:8], c['item'] or '%d moedas' % c['coins'], c['used'], c['uses'], when(c['until'])))
    elif a.comando == 'painel':
        code = pair_code(b)
        if a.arg == 'sair':
            b.run('DELETE FROM panel_keys'), b.run('DELETE FROM panel_codes')
            print('Nenhum aparelho entra mais no painel.')
        else:
            print('Codigo para o app: %s   (vale 15 minutos, uma vez so)' % code)
    elif a.comando == 'temporada':
        if a.arg != 'fim':
            sys.exit('Para encerrar a temporada: temporada fim')
        b.run('UPDATE seasons SET end=MIN(end,?) WHERE n=?', b.now(), b.season)
        print('A temporada %d acaba agora.' % b.season)
    else:
        p = find(b, a.arg)
        if a.comando in ('banir', 'desbanir'):
            b.run('UPDATE players SET banned=? WHERE id=?', int(a.comando == 'banir'), p['id'])
        elif a.comando == 'liberar':
            b.run('UPDATE players SET locked=0 WHERE id=?', p['id'])
        elif a.comando == 'moedas':
            print('Saldo: %d' % b.shop.adjust(p['id'], a.quantas, 'admin'))
        elif a.comando == 'senha':
            new = ''.join(secrets.choice('abcdefghjkmnpqrstuvwxyz23456789') for _ in range(10))
            b.set_pass(p['id'], hash_pass(new, b.cfg['contas']['scrypt_n']))
            b.drop_keys(p['id'])
            print('Senha provisoria de %s: %s   (a pessoa troca no jogo: ONLINE, PLAYER PROFILE, CHANGE PASSWORD)' % (p['name'], new))
        show(b, b.player(p['id']))


if __name__ == '__main__':
    main()
