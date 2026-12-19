# Third-party code and data

| Component | Use | License |
|---|---|---|
| [DBZ-Infinite-World-Vita](https://github.com/arielxflores/DBZ-Infinite-World-Vita) by arielxflores | The port this one is a fork of | AGPL-3.0 |
| [stb_image](https://github.com/nothings/stb) by Sean Barrett (`runtime/third_party/stb_image.h`) | Reading PNG pictures | Public domain / MIT |
| z3xox's gold border (`assets/bars`), from [Tenkaichi3Decomp](https://github.com/z3xox/Tenkaichi3Decomp) | The border of the 4:3 menus | AGPL-3.0 |
| [Nunito](https://fonts.google.com/specimen/Nunito) (`tools/replace/fonts`), [Liberation Sans](https://github.com/liberationfonts/liberation-fonts) | Lettering of a few words in the menus (`runtime/upload_replace_*.h`) | SIL Open Font License 1.1 |

## Data

- The extras and cheats (`runtime/cheats.c`) apply the effects of Grognougnou's PCSX2 codes for the game
  ([grognougnou.com](https://www.grognougnou.com/dragonballz-infinite-world-cheats.html)).
- The game's function names (`iw_funcs_*.csv`) come from Rage-lab's Ghidra project,
  [Dragonball-Z-Infinite-World-Decomp](https://github.com/Rage-lab/Dragonball-Z-Infinite-World-Decomp).

This repository contains none of the game's files: its pictures, sounds, films and data are read at run time
from the player's own disc image, and the recompiled code (`gen-*`) is made from the player's own copy of the
game's executable and not kept here.

## In the macOS version

| Component | Use | License |
|---|---|---|
| [SDL3](https://www.libsdl.org/) | Windows, sound and controls | zlib |
| [ANGLE](https://github.com/google/angle) | OpenGL ES on Metal (not in this repository) | BSD-3-Clause |

## In the converter's downloads

| What | License |
|:--|:--|
| [zig](https://ziglang.org) (the compiler, with LLVM and clang) | MIT; LLVM: Apache-2.0 with exceptions |
| [Python](https://www.python.org) and [PyInstaller](https://pyinstaller.org) | PSF; GPL with an exception for the apps it makes |
| [SDL](https://libsdl.org) | zlib |
| [ANGLE](https://github.com/google/angle) | BSD-3-Clause |
| Android NDK's link-time files | Apache-2.0 |
| d3dcompiler_47.dll (Windows) | Microsoft, redistributable |
