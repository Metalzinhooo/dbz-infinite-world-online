#!/usr/bin/bash
export PATH=/c/devkitPro/msys2/usr/bin:/c/devkitPro/devkitA64/bin:$PATH
export TMP="../build/tmp" TEMP="../build/tmp"
cd "$(dirname "$0")/py" && make -k -j16 libpython3.12.a
