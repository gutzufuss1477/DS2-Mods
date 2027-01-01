param(
    [string]$BuildDir = (Join-Path $PSScriptRoot 'build\msvc'),
    [string]$Game = 'C:\Program Files (x86)\Steam\steamapps\common\DEATH STRANDING 2 - ON THE BEACH',
    [string]$Trike = (Join-Path $env:LOCALAPPDATA 'ReverseTrike\Cache-1.10.89.0-10')
)
$ErrorActionPreference='Stop'
if ((Get-FileHash -LiteralPath (Join-Path $Game 'DS2.exe')).Hash -ne 'BF3D1C665545930BC850D8F5DF486F7395885BB729D4FD408FDB03390DE0765B') {throw 'Requires Steam PC 1.10.89.0'}
$selector = Join-Path $PSScriptRoot 'config\package.00.00.core'
if (!(Test-Path -LiteralPath $selector -PathType Leaf) -or
    (Get-FileHash -LiteralPath $selector).Hash -ne '1E7EC02D0947C8F917A6332DFFB4E70076B458FE40EDB1218462E2B9F0545F0B') {
    throw 'Missing or incorrect selector. See the source build instructions in ../README.md.'
}
$skinHash='c82c1f03f5504322f3426844ba7f0c188730810d7d4b4e2278c3dfb285ca1a42'
$panels=Join-Path $PSScriptRoot 'config\fragile-h3.bin'
$skin=Join-Path $PSScriptRoot "config\$skinHash.stream"
if ((Get-FileHash -LiteralPath $panels).Hash -ne '2a9eeea6d725cecc069770e407e17fcb63078c320ae6effeb5f9f90aa6aabfe7' -or
    (Get-FileHash -LiteralPath $skin).Hash -ne $skinHash) {throw 'H3 input mismatch'}
$build = $BuildDir
cmake -S $PSScriptRoot -B $build -G 'Visual Studio 17 2022' -A x64 "-DDS2_ROOT:PATH=$Game" "-DTRIKE_ROOT:PATH=$Trike" -DBUILD_TESTING=ON
if ($LASTEXITCODE) {throw 'CMake configure failed'}
cmake --build $build --config Release --parallel
if ($LASTEXITCODE) {throw 'Build failed'}
ctest --test-dir $build -C Release --no-tests=error --output-on-failure
if ($LASTEXITCODE) {throw 'Offline tests failed'}
$files=[ordered]@{
    'MaskedPorter.asi' = (Join-Path $build 'Release\MaskedPorter.asi')
    'MaskedPorter.ini' = (Join-Path $PSScriptRoot 'config\MaskedPorter.ini')
    'LocalCacheWinGame/package/masked_porter/package.00.00.core' = (Join-Path $PSScriptRoot 'config\package.00.00.core')
    'LocalCacheWinGame/package/masked_porter/fragile-h3.bin' = $panels
    "LocalCacheWinGame/package/masked_porter/$skinHash.stream" = $skin
    'README_MaskedPorter_DE.txt' = (Join-Path $PSScriptRoot 'README_DE.txt')
    'README_MaskedPorter_EN.txt' = (Join-Path $PSScriptRoot 'README_EN.txt')
}
# The same display version is compiled into the ASI and used for the archive.
$version=[IO.File]::ReadAllText((Join-Path $build 'display-version.txt')).Trim()
if ($version -cnotmatch '^[0-9]+\.[0-9]+\.[0-9]+(-rc[1-9][0-9]*)?$') {throw 'Invalid CMake release version'}
$banner="DS2 Character Customizer $version"
$binary=[Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($files['MaskedPorter.asi']))
if (!$binary.Contains("$banner | Steam 1.10.89.0")) {throw 'ASI log version mismatch'}
$header=[IO.File]::ReadAllLines($files['MaskedPorter.ini'])[0]
if ($header -cne "; $banner") {throw 'INI version mismatch'}
foreach ($locale in 'DE','EN') {
    $title=[IO.File]::ReadAllLines($files["README_MaskedPorter_$locale.txt"])[0]
    if (!$title.EndsWith("   $version",[StringComparison]::Ordinal)) {throw "README version mismatch $locale"}
}
Write-Output "Verified ASI, INI and both guides for $version"
$dist=Join-Path $PSScriptRoot 'dist'
New-Item -ItemType Directory -Path $dist -Force | Out-Null
$file=Join-Path $dist "DS2_Character_Customizer_$version.zip"
Add-Type -AssemblyName System.IO.Compression.FileSystem
$output=[IO.File]::Open($file,[IO.FileMode]::Create,[IO.FileAccess]::Write)
try {
    $zip=[IO.Compression.ZipArchive]::new($output,[IO.Compression.ZipArchiveMode]::Create)
    try {
        foreach ($pair in $files.GetEnumerator()) {
            $entry=$zip.CreateEntry($pair.Key,[IO.Compression.CompressionLevel]::Optimal)
            $entry.LastWriteTime=[DateTimeOffset]::new(2000,1,1,0,0,0,[TimeSpan]::Zero)
            $stream=$entry.Open()
            try {
                $bytes=[IO.File]::ReadAllBytes($pair.Value)
                $stream.Write($bytes,0,$bytes.Length)
            } finally {$stream.Dispose()}
        }
    } finally {$zip.Dispose()}
} finally {$output.Dispose()}
$zip=[IO.Compression.ZipFile]::OpenRead($file)
try {
    if ($zip.Entries.Count -ne $files.Count) {throw 'Unexpected file count'}
    foreach ($pair in $files.GetEnumerator()) {
        $s=$zip.GetEntry($pair.Key).Open()
        try {$actual=(Get-FileHash -InputStream $s).Hash}
        finally {$s.Dispose()}
        if ($actual -ne (Get-FileHash -LiteralPath $pair.Value).Hash) {throw "ZIP member mismatch $($pair.Key)"}
    }
} finally {$zip.Dispose()}
$sha=(Get-FileHash -LiteralPath $file).Hash.ToLowerInvariant()
[IO.File]::WriteAllText("$file.sha256.txt","$sha  $([IO.Path]::GetFileName($file))",[Text.Encoding]::ASCII)
Write-Output "ZIP verified $file $sha"
