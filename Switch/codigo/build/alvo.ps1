# Compila as bibliotecas do clang/lld para o Switch (aarch64, devkitA64).
$d = '$PSScriptRoot\..'
$cmake = "$d\tools\cmake-3.31.6-windows-x86_64\bin\cmake.exe"
$b = "$d\build\switch"
$h = "$d\build\host\llvm\bin"
$env:DEVKITPRO = 'C:/devkitPro'
$env:PATH = "$d\tools;C:\devkitPro\devkitA64\bin;C:\devkitPro\tools\bin;$env:PATH"
if ($args -contains 'config' -or -not (Test-Path "$b\build.ninja")) {
  & $cmake -G Ninja -S "$d\src\llvm-project-20.1.8.src\llvm" -B $b `
    "-DCMAKE_TOOLCHAIN_FILE=../build/switch.cmake" -DCMAKE_BUILD_TYPE=Release `
    "-DPython3_EXECUTABLE=python" `
    "-DLLVM_TABLEGEN=$h/llvm-tblgen.exe" "-DCLANG_TABLEGEN=$h/clang-tblgen.exe" "-DLLVM_NATIVE_TOOL_DIR=$h" `
    "-DLLVM_ENABLE_PROJECTS=clang;lld" -DLLVM_TARGETS_TO_BUILD=AArch64 `
    -DLLVM_HOST_TRIPLE=aarch64-none-elf -DLLVM_DEFAULT_TARGET_TRIPLE=aarch64-none-elf `
    -DLLVM_INCLUDE_TESTS=OFF -DLLVM_INCLUDE_BENCHMARKS=OFF -DLLVM_INCLUDE_EXAMPLES=OFF `
    -DLLVM_INCLUDE_DOCS=OFF -DLLVM_ENABLE_ZLIB=OFF -DLLVM_ENABLE_ZSTD=OFF -DLLVM_ENABLE_LIBXML2=OFF `
    -DLLVM_ENABLE_TERMINFO=OFF -DLLVM_ENABLE_LIBEDIT=OFF -DLLVM_ENABLE_PLUGINS=OFF -DLLVM_ENABLE_PIC=OFF `
    -DLLVM_ENABLE_BACKTRACES=OFF -DLLVM_ENABLE_CRASH_OVERRIDES=OFF `
    -DCLANG_ENABLE_STATIC_ANALYZER=OFF -DCLANG_ENABLE_ARCMT=OFF
  if ($LASTEXITCODE) { exit 1 }
}
& $cmake --build $b --target clangCodeGen clangFrontend clangDriver lldELF LLVMAArch64CodeGen LLVMAArch64AsmParser LLVMAArch64Desc LLVMAArch64Info -j 20 -- -k 0
exit $LASTEXITCODE
