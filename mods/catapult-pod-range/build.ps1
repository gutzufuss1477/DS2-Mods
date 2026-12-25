param(
    [Parameter(Mandatory = $true)]
    [string]$GameExe
)
$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path -LiteralPath $GameExe).ProviderPath
$expected = 'BF3D1C665545930BC850D8F5DF486F7395885BB729D4FD408FDB03390DE0765B'
if ((Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash -ne $expected) {
    throw 'This build targets the verified 1.10.89.0 executable only.'
}

$out = Join-Path $PSScriptRoot 'build'
cmake -S $PSScriptRoot -B $out -G 'Visual Studio 17 2022' -A x64 -DBUILD_TESTING=ON "-DDS2_EXE:FILEPATH=$exe"
if ($LASTEXITCODE) { throw 'CMake configuration failed.' }
cmake --build $out --config Release --parallel
if ($LASTEXITCODE) { throw 'Compilation failed.' }
ctest --test-dir $out -C Release --no-tests=error --output-on-failure
if ($LASTEXITCODE) { throw 'Offline checks failed.' }

$dist = Join-Path $PSScriptRoot 'dist'
New-Item -ItemType Directory -Path $dist -Force | Out-Null
$zip = Join-Path $dist 'DS2_Catapult_Pod_Range_v1.2.0.zip'
$files = @(
    (Join-Path $out 'Release\ds2_catapult_pod_range.asi')
    (Join-Path $PSScriptRoot 'config\ds2_catapult_pod_range.ini')
    (Join-Path $PSScriptRoot 'README_DE.txt')
    (Join-Path $PSScriptRoot 'README_EN.txt')
)
Compress-Archive -LiteralPath $files -DestinationPath $zip -Force
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [System.IO.Compression.ZipFile]::OpenRead($zip)
try {
    if ($archive.Entries.Count -ne $files.Count) { throw 'Wrong number of ZIP entries.' }
    foreach ($file in $files) {
        $entry = $archive.GetEntry([IO.Path]::GetFileName($file))
        if (!$entry) { throw "Missing ZIP entry for $file" }
        $stream = $entry.Open()
        try { $hash = (Get-FileHash -InputStream $stream -Algorithm SHA256).Hash }
        finally { $stream.Dispose() }
        if ($hash -ne (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash) {
            throw "ZIP mismatch for $file"
        }
    }
} finally { $archive.Dispose() }
Get-FileHash -LiteralPath $zip, $files[0] -Algorithm SHA256 | Format-List
