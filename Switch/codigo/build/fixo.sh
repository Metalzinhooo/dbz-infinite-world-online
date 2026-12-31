#!/usr/bin/bash
# Compila no PC as pecas FIXAS do jogo (o motor do port), que vao prontas dentro do DBLauncher.
set -e
cd "$(dirname "$0")"
K="$PWD/kit-foto"; G=gen-pc/gen-infinite-world
CC=/c/devkitPro/devkitA64/bin/aarch64-none-elf-gcc.exe
W=""; IFS=';' read -ra N < $G/wrapped.txt || true
for n in "${N[@]}"; do W="$W -D__wrap_F_${n}=F_${n}"; done
rm -rf fixo; mkdir fixo
for f in "$K"/runtime/*.c "$K"/runtime/gpu/*.c "$K"/runtime/gsref/*.c "$K"/thor/{plat_common,panel,buttons,art,app_switch}.c "$K"/thor/font.S; do
  b=$(basename "$f"); case $b in gpu_none.c|calltrace.c) continue;; esac
  case $b in ipu.c|ui.c|preview.c) O=-O3;; *) O=-O2;; esac   # (como o BuildSwitch do PC)
  $CC $O -fno-strict-aliasing -fwrapv -ffp-contract=off -ffunction-sections -fdata-sections -march=armv8-a -mtune=cortex-a57 -mtp=soft -fPIE \
    -D__SWITCH__ -DIW_GSREF -DIW_SP_RAW -DIW_NO_PC_DEBUG -DIW_THOR -DNDEBUG $W \
    -IC:/devkitPro/libnx/include -IC:/devkitPro/portlibs/switch/include \
    -I"$(cygpath -m "$K")/runtime" -I"$(cygpath -m "$K")/runtime/gsref" -I"$(cygpath -m "$K")/thor" -I$G \
    -Wa,-I"$(cygpath -m "$K")/thor" -MMD -MF fixo/$b.d -w -c "$(cygpath -m "$f")" -o fixo/$b.o &
  while [ "$(jobs -rp | wc -l)" -ge 6 ]; do wait -n || touch fixo/falhou; done
done
fail=0; [ -f fixo/falhou ] && fail=1; for j in $(jobs -p); do wait $j || fail=1; done
exit $fail
