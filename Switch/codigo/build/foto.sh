#!/usr/bin/bash
# Copia o motor do jogo para kit-foto/. Tudo (gerador e pecas fixas) sai da mesma copia,
# mesmo que alguem esteja editando o original.
set -e
cd "$(dirname "$0")"
K="../../projeto/Conversor/kit/src"
rm -rf kit-foto; mkdir kit-foto
cp -r "$K/tools" "$K/thor" "$K/config" "$K/runtime" "$K"/iw_funcs*.csv kit-foto/
find kit-foto -name __pycache__ -prune -exec rm -rf {} +
# cabecalhos que o codigo gerado inclui
cp kit-foto/runtime/iwcpu.h kit-foto/runtime/mmi_impl.h kit-foto/runtime/mmi_ops.h inc/kit/
rm -rf inc/kit/gsref; mkdir inc/kit/gsref; cp kit-foto/runtime/gsref/*.h inc/kit/gsref/
