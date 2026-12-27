param(
    [Parameter(Mandatory = $true)][string]$PayloadRoot,
    [Parameter(Mandatory = $true)][string]$OutputRoot,
    [string]$Python = 'python',
    [string]$Catalog
)
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
$payloadPath = (Resolve-Path -LiteralPath $PayloadRoot).Path
$buildRoot = [System.IO.Path]::GetFullPath($OutputRoot)
if ($buildRoot -eq [System.IO.Path]::GetPathRoot($buildRoot)) { throw 'Choose a build subfolder, not a drive root.' }
if (Test-Path -LiteralPath (Join-Path $buildRoot 'packages')) { throw 'Choose a fresh output folder; existing releases are never overwritten.' }
New-Item -ItemType Directory -Path $buildRoot -Force | Out-Null
$env:CARGO_TARGET_DIR = Join-Path $buildRoot 'target'
# The archive stores the native notices under licenses/native. The packager
# expects them next to payload, so use a fresh staging directory for both layouts.
$notices = Join-Path $payloadPath 'licenses\native'
if (-not (Test-Path -LiteralPath $notices -PathType Container)) { $notices = $payloadPath }
$inputs = Join-Path $buildRoot 'inputs'
if (Test-Path -LiteralPath $inputs) { throw 'The input staging directory must be new.' }
New-Item -ItemType Directory -Path $inputs | Out-Null
foreach ($name in 'LICENSE_MinHook.txt', 'LICENSE_Ultimate_ASI_Loader.txt', 'THIRD_PARTY_NOTICES.txt') {
    Copy-Item -LiteralPath (Join-Path $notices $name) -Destination $inputs
}
Copy-Item -LiteralPath (Join-Path $payloadPath 'payload') -Destination $inputs -Recurse
$payloadPath = $inputs
$catalogArgs = @()
if ($Catalog) { $catalogArgs = @('--catalog', (Resolve-Path -LiteralPath $Catalog).Path) }
$savedModulePath = $env:PSModulePath
try {
    # The ACL regression test invokes Windows PowerShell even from pwsh.
    $env:PSModulePath = "$env:windir\System32\WindowsPowerShell\v1.0\Modules;$env:ProgramFiles\WindowsPowerShell\Modules"
    & $Python -B -m unittest test_package test_packager_fixes
} finally {
    $env:PSModulePath = $savedModulePath
}
if ($LASTEXITCODE -ne 0) { throw 'Package integrity tests failed.' }
& $Python prepare.py --payload-root $payloadPath @catalogArgs
if ($LASTEXITCODE -ne 0) { throw 'Data generation failed.' }
& npm.cmd ci --ignore-scripts
if ($LASTEXITCODE -ne 0) { throw 'npm dependency installation failed.' }
& cargo test --manifest-path src-tauri\Cargo.toml --locked -- --test-threads=1
if ($LASTEXITCODE -ne 0) { throw 'Rust regression tests failed.' }
& npm.cmd run build -- -- --locked
if ($LASTEXITCODE -ne 0) { throw 'Release build failed.' }
& cargo metadata --manifest-path src-tauri\Cargo.toml --format-version 1 --locked --filter-platform x86_64-pc-windows-msvc | Set-Content -LiteralPath build-dependencies.json -Encoding UTF8
if ($LASTEXITCODE -ne 0) { throw 'Dependency inventory failed.' }
& $Python package.py --payload-root $payloadPath --exe (Join-Path $env:CARGO_TARGET_DIR 'release\ds2-mod-suite-standalone.exe') --out (Join-Path $buildRoot 'packages')
if ($LASTEXITCODE -ne 0) { throw 'Packaging failed.' }
