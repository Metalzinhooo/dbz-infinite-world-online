#!/usr/bin/bash
# Junta o app unico: arquivos de apoio (romfs), programa e .nro.
set -e
cd "$(dirname "$0")"
K="$PWD/kit-foto"
bash fixo.sh
rm -rf romfs; D=romfs/dados; mkdir -p $D/kit $D/lib $D/inc
cp -r "$K/tools" "$K/thor" "$K/config" "$K"/iw_funcs_*.csv $D/kit/
find $D/kit -name __pycache__ -prune -exec rm -rf {} +
# so o que o gerador usa do kit (o resto de thor e o programa do jogo)
find $D/kit/thor -mindepth 1 ! -name prepare_game.py -exec rm -rf {} +
cp -r cartao/switch/dbz-montador/lib/. $D/lib/
cp ../nxcc/gerar.py $D/
cp -r inc/. $D/inc/
# o clang rodando no Switch trava em "#pragma push_macro"; aqui as palavras nao estao definidas antes, entao
# empilhar nao faz nada e desempilhar e o mesmo que #undef
sed -i -e '/^#pragma push_macro(/d' -e 's/^#pragma pop_macro("\(.*\)")/#undef \1/' $D/inc/c/sys/_intsup.h
cp kit-foto/thor/font.bin romfs/font.bin
bash libs.sh
cp -r lib2 $D/lib2
# marca do conteudo: o DBLauncher recopia para o cartao quando ela muda
(cd $D && find . -type f -print0 | LC_ALL=C sort -z | xargs -0 sha1sum | sha1sum | cut -c1-40) > romfs/versao.txt
powershell.exe -NoProfile -ExecutionPolicy Bypass -File nxcc.ps1 > nxcc.log 2>&1
/c/devkitPro/tools/bin/nacptool.exe --create "DBLauncher" "DBZ Online" "2.0.2" app.nacp
/c/devkitPro/tools/bin/elf2nro.exe nxcc/montador.elf DBLauncher.nro --nacp=app.nacp --icon=../nxcc/icone.jpg --romfsdir=romfs
ls -l DBLauncher.nro
