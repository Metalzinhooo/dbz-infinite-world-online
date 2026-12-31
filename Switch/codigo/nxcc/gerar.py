# Roda o prepare_game.py do conversor dentro do mesmo processo (o Switch nao abre outros programas).
# argv: gerar.py <pasta do kit> <pasta de saida> <jogo.iso>
import os, runpy, sys, types

falso = types.ModuleType('subprocess')   # o prepare_game so o importa; aqui nada e chamado por ele
falso.PIPE = falso.DEVNULL = -1
sys.modules['subprocess'] = falso

kit, saida, iso = sys.argv[1:4]

# No Switch o Python nasce sem saida de texto (sys.stdout = None): tudo vai para um arquivo proprio e para a tela.
try:
    import tela                             # o DBLauncher: cada linha escrita aparece na tela
except ImportError:
    tela = None                             # no PC, para testar

class Eco:
    def __init__(self, arquivo):
        self.arquivo, self.resto = arquivo, ""

    def write(self, texto):
        self.arquivo.write(texto)
        self.arquivo.flush()
        *linhas, self.resto = (self.resto + texto).split(chr(10))
        for linha in linhas:
            tela.linha(linha.replace(chr(0), " "))
        return len(texto)

    def __getattr__(self, nome):
        return getattr(self.arquivo, nome)

if tela:
    registro = open(os.path.join(os.path.dirname(saida), 'gerador.log'), 'w', encoding='utf-8', errors='replace')
    sys.stdout = sys.stderr = sys.__stdout__ = sys.__stderr__ = Eco(registro)

    def contar_erro(tipo, valor, rastro):   # o motivo de uma falha aparece na tela e no registro
        import traceback
        print(''.join(traceback.format_exception(tipo, valor, rastro)), file=sys.stderr, flush=True)
    sys.excepthook = contar_erro

os.environ['IW_GEN'] = saida
os.environ['VUJOBS'] = '1'                # um processo so

def passo(cmd, env):
    """cmd = (script, argumentos...), como um 'python script args' na pasta do kit"""
    script = os.path.join(kit, cmd[0])
    antes_argv, antes_path, antes_env = sys.argv, list(sys.path), dict(os.environ)
    sys.argv = [script] + list(cmd[1:])
    sys.path.insert(0, os.path.dirname(script))
    os.environ.update(env)
    os.chdir(kit)
    print('>', cmd[0], flush=True)
    try:
        runpy.run_path(script, run_name='__main__')
    except SystemExit as e:
        if e.code not in (None, 0):
            raise RuntimeError('falhou: %s (%s)' % (cmd[0], e.code))
    finally:
        sys.argv, sys.path[:] = antes_argv, antes_path
        os.environ.clear()
        os.environ.update(antes_env)

pg = runpy.run_path(os.path.join(kit, 'thor', 'prepare_game.py'), run_name='prepare_game')
g = pg['main'].__globals__
g['PY'] = []
g['run'] = lambda *cmd, **env: passo(cmd, env)
g['run_all'] = lambda *jobs: [passo(c, e) for c, e in jobs] and None
sys.argv = ['prepare_game.py', iso]
pg['main']()
