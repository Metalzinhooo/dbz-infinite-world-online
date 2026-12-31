# Ferramentas que rodam no PC durante a compilacao (tblgen).
$d = '$PSScriptRoot\..'
$z = "$d\zig\zig-x86_64-windows-0.17.1\zig.exe"
$cmake = "$d\tools\cmake-3.31.6-windows-x86_64\bin\cmake.exe"
$b = "$d\build\host"
New-Item -ItemType Directory -Force "$b\bin" | Out-Null
foreach ($t in 'ar', 'ranlib', 'rc') { Set-Content "$b\bin\z$t.cmd" "@`"$z`" $t %*" -Encoding ascii }
$env:PATH = "$d\tools;$env:PATH"
& $cmake -G Ninja -S "$d\src\llvm-project-20.1.8.src\llvm" -B "$b\llvm" `
  -DCMAKE_BUILD_TYPE=Release "-DPython3_EXECUTABLE=python" "-DCMAKE_C_COMPILER=$z" -DCMAKE_C_COMPILER_ARG1=cc `
  "-DCMAKE_CXX_COMPILER=$z" -DCMAKE_CXX_COMPILER_ARG1=c++ `
  "-DCMAKE_ASM_COMPILER=$z" -DCMAKE_ASM_COMPILER_ARG1=cc `
  "-DCMAKE_AR=$b\bin\zar.cmd" "-DCMAKE_RANLIB=$b\bin\zranlib.cmd" `
  -DLLVM_ENABLE_PROJECTS=clang -DLLVM_TARGETS_TO_BUILD=AArch64 `
  -DLLVM_INCLUDE_TESTS=OFF -DLLVM_INCLUDE_BENCHMARKS=OFF -DLLVM_INCLUDE_EXAMPLES=OFF `
  -DLLVM_INCLUDE_DOCS=OFF -DLLVM_ENABLE_ZLIB=OFF -DLLVM_ENABLE_ZSTD=OFF -DLLVM_ENABLE_LIBXML2=OFF
if ($LASTEXITCODE) { exit 1 }
& $cmake --build "$b\llvm" --target llvm-min-tblgen llvm-tblgen clang-tblgen -j 16
exit $LASTEXITCODE
