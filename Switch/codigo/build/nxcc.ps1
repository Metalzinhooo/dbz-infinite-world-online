$d = '$PSScriptRoot\..'
$cmake = "$d\tools\cmake-3.31.6-windows-x86_64\bin\cmake.exe"
$b = "$d\build\nxcc"
$env:DEVKITPRO = 'C:/devkitPro'
$env:PATH = "$d\tools;C:\devkitPro\devkitA64\bin;C:\devkitPro\tools\bin;$env:PATH"
& $cmake -G Ninja -S "$d\nxcc" -B $b "-DCMAKE_TOOLCHAIN_FILE=$($d -replace '\\','/')/build/switch.cmake" -DCMAKE_BUILD_TYPE=Release `
  "-DLLVM_DIR=$d\build\switch\lib\cmake\llvm" "-DClang_DIR=$d\build\switch\lib\cmake\clang" "-DLLD_DIR=$d\build\switch\lib\cmake\lld"
if ($LASTEXITCODE) { exit 1 }
& $cmake --build $b -j 6
if ($LASTEXITCODE) { exit 1 }
& C:\devkitPro\tools\bin\elf2nro.exe "$b\nxcc-teste.elf" "$d\build\nxcc-teste.nro"
& C:\devkitPro\tools\bin\elf2nro.exe "$b\py-teste.elf" "$d\build\py-teste.nro"
exit $LASTEXITCODE
