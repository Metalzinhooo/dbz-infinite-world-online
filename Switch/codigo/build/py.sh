#!/usr/bin/bash
# CPython 3.12 para o Switch (so a biblioteca estatica).
export PATH=/c/devkitPro/msys2/usr/bin:/c/devkitPro/devkitA64/bin:$PATH
export TMPDIR=/tmp TMP="../build/tmp" TEMP="../build/tmp"
mkdir -p "../build/tmp"
export DEVKITPRO=C:/devkitPro
cd "$(dirname "$0")"
mkdir -p py && cd py
F="-march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE -ftls-model=local-exec -ffunction-sections -D__SWITCH__ -D_GNU_SOURCE -DSSIZE_MAX=0x7fffffffffffffffL -isystem C:/devkitPro/libnx/include -I../shim"
if [ ! -f Makefile ]; then
  printf 'ac_cv_file__dev_ptmx=no\nac_cv_file__dev_ptc=no\n' > config.site
  CONFIG_SITE=config.site ../../src/Python-3.12.11/configure --host=aarch64-linux-gnu --build=x86_64-pc-msys \
    --with-build-python=../../tools/py312/tools/python.exe --disable-shared --disable-ipv6 --without-pymalloc \
    --without-ensurepip --disable-test-modules \
    CC=aarch64-none-elf-gcc CXX=aarch64-none-elf-g++ AR=aarch64-none-elf-gcc-ar RANLIB=aarch64-none-elf-gcc-ranlib \
    CFLAGS="$F" LDFLAGS="-specs=C:/devkitPro/libnx/switch.specs -LC:/devkitPro/libnx/lib" LIBS="-lnx" || exit 1
fi
make -k -j16 libpython3.12.a
