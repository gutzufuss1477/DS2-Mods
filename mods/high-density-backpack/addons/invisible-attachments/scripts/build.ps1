param([string]$Llvm='C:\Program Files\LLVM\bin')
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$out=Join-Path $root 'build'
$dist=Join-Path $root 'dist'
New-Item -ItemType Directory -Force -Path $out,$dist | Out-Null
& "$Llvm\lld-link.exe" /dll /noentry /machine:x64 "/def:$root\src\kernel32.def" "/out:$out\kernel32_stub.dll" "/implib:$out\kernel32.lib"
if($LASTEXITCODE){throw 'Import library failed'}
& "$Llvm\clang-cl.exe" --target=x86_64-pc-windows-msvc /nologo /c /O2 /GS- /Gs9999999 /GR- /EHs-c- /Zl /Oi /W4 /WX /clang:-ffreestanding /clang:-fno-builtin /clang:-funwind-tables "/Fo$out\addon.obj" "$root\src\addon.cpp"
if($LASTEXITCODE){throw 'Compilation failed'}
& "$Llvm\clang-cl.exe" --target=x86_64-pc-windows-msvc /nologo /c "/Fo$out\epilogue.obj" "$root\src\epilogue.s"
if($LASTEXITCODE){throw 'Adapter assembly failed'}
& "$Llvm\lld-link.exe" /dll /machine:x64 /entry:DllMain /nodefaultlib /timestamp:0 /dynamicbase /nxcompat "/out:$dist\DS2_BackpackVisibility.asi" "/implib:$out\addon.lib" "$out\addon.obj" "$out\epilogue.obj" "$out\kernel32.lib"
if($LASTEXITCODE){throw 'Link failed'}
Get-FileHash -LiteralPath "$dist\DS2_BackpackVisibility.asi" -Algorithm SHA256
