#!/usr/bin/bash
# Ferramentas auxiliares (tblgen) que rodam no PC, compiladas com o zig que ja vem no projeto.
set -e
export PATH=/c/devkitPro/msys2/usr/bin:$PATH
R='..'
B="$R/build/host"
mkdir -p "$B/bin"
# caminho sem espacos para o cmake: atalhos de compilador
Z='../../projeto/Conversor/kit/zig/zig.exe'
for t in cc c++ ar ranlib; do
  printf '#!/usr/bin/sh\nexec "%s" %s "$@"\n' "../../projeto/Conversor/kit/zig/zig.exe" "$t" > "$B/bin/z$t"
  chmod +x "$B/bin/z$t"
done
printf 'int main(){return 0;}\n' > "$B/t.cpp"
cd "$B"
"./bin/zc++" t.cpp -o t.exe && ./t.exe && echo ZIG_OK
cmake --version | head -1
cmake --help | grep -i 'Makefiles'
