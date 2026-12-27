param([ValidateSet('LLVM','MSVC')][string]$Toolchain = 'LLVM')
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
& (Join-Path $root "scripts\build-$($Toolchain.ToLowerInvariant()).ps1")

$llvm = if ($env:LLVM_BIN) {
    $env:LLVM_BIN
} elseif ($env:LLVM_HOME -and (Test-Path -LiteralPath (Join-Path $env:LLVM_HOME 'bin\clang-cl.exe'))) {
    Join-Path $env:LLVM_HOME 'bin'
} elseif ($env:LLVM_HOME) {
    $env:LLVM_HOME
} else {
    'C:\Program Files\LLVM\bin'
}
$clang = Join-Path $llvm 'clang-cl.exe'
$link = Join-Path $llvm 'lld-link.exe'
if ($Toolchain -eq 'MSVC') {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $clang = if ($env:MSVC_BIN) { Join-Path $env:MSVC_BIN 'cl.exe' } else {
        & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find 'VC\Tools\MSVC\**\bin\Hostx64\x64\cl.exe' | Select-Object -First 1
    }
    $link = Join-Path (Split-Path -Parent $clang) 'link.exe'
}
$out = Join-Path $root 'build\tests'
New-Item -ItemType Directory -Force -Path $out | Out-Null

$testSource = Join-Path $root 'tests\synthetic_runtime_test.cpp'
if (!(Test-Path -LiteralPath $testSource)) { throw "Synthetic test source missing: $testSource" }

$object = Join-Path $out 'synthetic_runtime_test.obj'
if ($Toolchain -eq 'MSVC') {
    & $clang /nologo /c /O2 /Ob0 /GS- /GR- /EHs-c- /Zl /Oi- /W4 /WX /wd4505 "/I$root\src" /TP "/Fo$object" $testSource
} else {
    & $clang --target=x86_64-pc-windows-msvc /nologo /c /O2 /Ob0 /GS- /GR- /EHs-c- /Zl /Oi /W4 /WX /clang:-Wno-unused-function /clang:-fno-builtin /clang:-mcx16 "/I$root\src" /TP "/Fo$object" $testSource
}
if ($LASTEXITCODE) { throw 'synthetic test compile failed' }

$dll = Join-Path $out 'synthetic_runtime_test.dll'
& $link /dll /entry:DllMain /nodefaultlib /machine:x64 /subsystem:windows /Brepro "/out:$dll" $object (Join-Path $root 'build\public\kernel32.lib')
if ($LASTEXITCODE) { throw 'synthetic test link failed' }
Copy-Item -LiteralPath (Join-Path $root 'config\ds2_climbing_gloves_range.ini') -Destination (Join-Path $out 'ds2_climbing_gloves_range.ini') -Force

Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;

public static class ClimbingGlovesNativeTest {
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    public static extern IntPtr LoadLibraryW(string path);
    [DllImport("kernel32.dll", SetLastError = true)]
    public static extern IntPtr GetProcAddress(IntPtr module, string name);
    [DllImport("kernel32.dll", SetLastError = true)]
    public static extern bool FreeLibrary(IntPtr module);
    [DllImport("kernel32.dll", SetLastError = true)]
    public static extern IntPtr VirtualAlloc(IntPtr address, UIntPtr size, uint allocationType, uint protection);
    [DllImport("kernel32.dll", SetLastError = true)]
    public static extern bool VirtualFree(IntPtr address, UIntPtr size, uint freeType);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    public delegate uint NoArgs();
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    public delegate uint WithImage(IntPtr image, uint capacity, float level1, float level2);
}
'@

$module = [ClimbingGlovesNativeTest]::LoadLibraryW($dll)
if ($module -eq [IntPtr]::Zero) {
    throw "LoadLibrary failed: $([Runtime.InteropServices.Marshal]::GetLastWin32Error())"
}
$image = [IntPtr]::Zero
try {
    $settingsProc = [ClimbingGlovesNativeTest]::GetProcAddress($module, 'RunPackagedSettingsTest')
    $syntheticProc = [ClimbingGlovesNativeTest]::GetProcAddress($module, 'RunSyntheticClimbingGlovesTest')
    if ($settingsProc -eq [IntPtr]::Zero -or $syntheticProc -eq [IntPtr]::Zero) {
        throw 'synthetic test export missing'
    }
    $settingsTest = [Runtime.InteropServices.Marshal]::GetDelegateForFunctionPointer(
        $settingsProc, [type][ClimbingGlovesNativeTest+NoArgs]
    )
    $syntheticTest = [Runtime.InteropServices.Marshal]::GetDelegateForFunctionPointer(
        $syntheticProc, [type][ClimbingGlovesNativeTest+WithImage]
    )

    $settingsResult = $settingsTest.Invoke()
    if ($settingsResult -ne 0) { throw "packaged settings test failed: $settingsResult" }

    [uint32]$capacity = 0x0B292000
    $image = [ClimbingGlovesNativeTest]::VirtualAlloc(
        [IntPtr]::Zero, [UIntPtr]$capacity, 0x3000, 0x40
    )
    if ($image -eq [IntPtr]::Zero) {
        throw "VirtualAlloc failed: $([Runtime.InteropServices.Marshal]::GetLastWin32Error())"
    }
    $testIni = Join-Path $out 'ds2_climbing_gloves_range.ini'
    $packagedIni = [IO.File]::ReadAllText($testIni)
    try {
        foreach ($pair in @(@(8, 10), @(30, 50), @(16.5, 27.25), @(100, 100))) {
            $level1, $level2 = $pair
            $invariant = [Globalization.CultureInfo]::InvariantCulture
            $ini = $packagedIni.Replace('Level1RangeMeters=30', 'Level1RangeMeters=' + $level1.ToString($invariant))
            $ini = $ini.Replace('Level2RangeMeters=50', 'Level2RangeMeters=' + $level2.ToString($invariant))
            [IO.File]::WriteAllText($testIni, $ini, [Text.Encoding]::ASCII)
            $syntheticResult = $syntheticTest.Invoke($image, $capacity, $level1, $level2)
            if ($syntheticResult -ne 0) { throw "synthetic test failed for $pair at check $syntheticResult" }
            $log = Get-Content -LiteralPath (Join-Path $out 'ds2_climbing_gloves_range.log')
            $expectedWait = 'WAIT: DSItemParameter RTTI registry entry mismatch. Retrying validation for up to 5 seconds.'
            if (@($log | Where-Object { $_ -eq $expectedWait }).Count -ne 2 -or
                $log -notcontains 'RTTI: DSItemParameter flags 0x5E.' -or
                $log -notcontains 'STATE: startup validation recovered.' -or
                $log[-1] -ne 'ERROR: DSItemParameter RTTI registry entry mismatch. No patch applied.') {
                throw 'Startup recovery or failure log regression'
            }
            Write-Host "Startup, diagnostics, pickup range and combat cost tests passed ($level1 / $level2 m)"
        }
    } finally {
        Copy-Item -LiteralPath (Join-Path $root 'config\ds2_climbing_gloves_range.ini') -Destination $testIni -Force
    }
} finally {
    if ($image -ne [IntPtr]::Zero) {
        [void][ClimbingGlovesNativeTest]::VirtualFree($image, [UIntPtr]::Zero, 0x8000)
    }
    [void][ClimbingGlovesNativeTest]::FreeLibrary($module)
}
