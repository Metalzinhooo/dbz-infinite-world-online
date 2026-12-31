#!/usr/bin/bash
# foto do motor -> gera o codigo do disco -> pecas fixas -> bibliotecas -> junta, tudo no PC
set -e
cd "$(dirname "$0")"
bash foto.sh
rm -rf gen-pc; mkdir gen-pc
"python" -B "$(cygpath -m "$PWD/../nxcc/gerar.py")" "$(cygpath -m "$PWD/kit-foto")" "$(cygpath -m "$PWD/gen-pc")" "../../projeto/Jogo Online/disc.iso" > gerar.log 2>&1
echo gerado
bash fixo.sh
echo fixas
bash libs.sh
bash teste_ligar.sh 2>&1 | cut -c1-300 | tail -30
