#!/usr/bin/bash
# Ensaio no PC do que o DBLauncher faz no console: clang (o do zig) + lld + empacotar o .nro.
cd "$(dirname "$0")"
Z="../../projeto/Conversor/kit/zig/zig.exe"; G=gen-pc/gen-infinite-world; T=tmp/ligar; rm -rf $T; mkdir -p $T/obj
W=(); IFS=';' read -ra N < $G/wrapped.txt || true
for n in "${N[@]}"; do W+=("-D__wrap_F_${n}=F_${n}"); done
ls $G/*.c | xargs -P 6 -I{} bash -c '
  f="$1"; o="'$T'/obj/$(basename "$f").o"; shift
  [ -f "$o" ] || "'"$Z"'" clang -cc1 -triple aarch64-none-elf "$@" -target-cpu cortex-a57 -target-feature +neon -emit-obj -O2 \
    -mrelocation-model pic -pic-level 2 -pic-is-pie -ftls-model=local-exec -ffunction-sections -fdata-sections \
    -relaxed-aliasing -fwrapv -ffp-contract=off -w -std=gnu11 -DIW_GSREF -DIW_SP_RAW -DIW_NO_PC_DEBUG -DIW_THOR \
    -D__SWITCH__ -DNDEBUG -nostdsysteminc -nobuiltininc -isystem inc/clang -isystem inc/c -I inc/kit -I inc/kit/gsref \
    -I '$G' -o "$o" -x c "$f" || { rm -f "$o"; echo "FALHOU $f"; }' _ {} "${W[@]}"
echo "objetos gerados: $(ls $T/obj | wc -l) de $(ls $G/*.c | wc -l)"
H="$PWD/../zig/zig-x86_64-windows-0.17.1/zig.exe"
"$H" c++ -O1 -o $T/juntar.exe ../nxcc/juntar.cpp ../nxcc/juntar_teste.cpp || exit 1
./$T/juntar.exe args lib2 $T/jogo.elf $T/obj/*.o lib2/fixo/*.o | tr -d '\r' > $T/lld.rsp
"$Z" ld.lld @$T/lld.rsp 2>&1 | head -30
ls -l $T/jogo.elf || exit 1
./$T/juntar.exe nro $T/jogo.elf lib2/game.nacp lib2/icone.jpg $T/meu.nro || exit 1
/c/devkitPro/tools/bin/elf2nro.exe $T/jogo.elf $T/oficial.nro --nacp=lib2/game.nacp --icon=lib2/icone.jpg
ls -l $T/meu.nro $T/oficial.nro; cmp $T/meu.nro $T/oficial.nro && echo "IGUAL ao elf2nro oficial" || cmp -l $T/meu.nro $T/oficial.nro | head
