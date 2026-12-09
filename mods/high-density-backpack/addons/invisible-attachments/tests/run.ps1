param([string]$Llvm='C:\Program Files\LLVM\bin')
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$out=Join-Path $root 'build'
New-Item -ItemType Directory -Force -Path $out | Out-Null
& "$Llvm\lld-link.exe" /dll /noentry /machine:x64 "/def:$root\src\kernel32.def" "/out:$out\test_kernel32_stub.dll" "/implib:$out\test_kernel32.lib"
if($LASTEXITCODE){throw 'Test import library failed'}
& "$Llvm\clang-cl.exe" --target=x86_64-pc-windows-msvc /nologo /c /O2 /GS- /Gs9999999 /GR- /EHs-c- /Zl /Oi /W4 /WX /clang:-ffreestanding /clang:-fno-builtin /clang:-funwind-tables "/Fo$out\runtime_tests.obj" "$PSScriptRoot\runtime_tests.cpp"
if($LASTEXITCODE){throw 'Test compilation failed'}
foreach($unit in @(@('test_epilogue',"$root\src\epilogue.s"),@('fixture',"$PSScriptRoot\fixture.s"))) {
    & "$Llvm\clang-cl.exe" --target=x86_64-pc-windows-msvc /nologo /c "/Fo$out\$($unit[0]).obj" $unit[1]
    if($LASTEXITCODE){throw 'Test assembly failed'}
}
& "$Llvm\lld-link.exe" /dll /noentry /nodefaultlib /machine:x64 /timestamp:0 "/out:$out\runtime_tests.dll" "$out\runtime_tests.obj" "$out\test_epilogue.obj" "$out\fixture.obj" "$out\test_kernel32.lib"
if($LASTEXITCODE){throw 'Test linking failed'}
python "$PSScriptRoot\run_runtime.py" "$out\runtime_tests.dll"
if($LASTEXITCODE){throw 'Runtime test failed'}
