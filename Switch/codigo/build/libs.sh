#!/usr/bin/bash
# Separa para lib2/ tudo o que o Switch precisa para juntar o jogo: bibliotecas, pecas fixas, nome e icone.
set -e
cd "$(dirname "$0")"
D=/c/devkitPro; G=$D/devkitA64/lib/gcc/aarch64-none-elf/16.2.0; A=$D/devkitA64/aarch64-none-elf/lib
rm -rf lib2; mkdir -p lib2/fixo
cp $G/crti.o $G/crtbegin.o $G/crtend.o $G/crtn.o $G/libgcc.a $A/libc.a $A/libm.a $A/libsysbase.a $A/libstdc++.a \
   $D/libnx/lib/libnx.a $D/libnx/switch.ld $D/portlibs/switch/lib/{libGLESv2,libEGL,libglapi,libdrm_nouveau}.a lib2/
cp fixo/*.o lib2/fixo/
for f in lib2/*.[ao] lib2/fixo/*.o; do $D/devkitA64/bin/aarch64-none-elf-strip.exe --strip-debug "$f"; done
$D/tools/bin/nacptool.exe --create "DBZ Infinite World Online" "Metalzinhooo" "2.0.2" lib2/game.nacp
cp "../../projeto/switch/icon.jpg" lib2/icone.jpg
# o lld guardaria o .relr.auth.dyn vazio dele junto do .relr.dyn
sed -i "s/\*(\.relr\.\*)/*(.relr.dyn)/" lib2/switch.ld
# o lld exige o segmento PT_TLS declarado (o ld do devkitPro cria sozinho)
sed -i -e 's/^\(\s*\)dyn\s\+PT_DYNAMIC;/\1dyn    PT_DYNAMIC;\n\1tls    PT_TLS;/' -e '/^\s*\.t\(data\|bss\) :\s*$/,/} :data/ s/} :data.*/} :data :tls/' lib2/switch.ld
# sem isto o lld grava no arquivo todo o bss (100 MB de zeros)
sed -i 's/^\(\s*\.main\.tls ALIGN(MAX(ALIGNOF(\.tdata),ALIGNOF(\.tbss)))\) :/\1 (NOLOAD) :/' lib2/switch.ld
