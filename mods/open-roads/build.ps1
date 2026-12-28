param(
    [Parameter(Mandatory = $true)]
    [string]$GameExe
)
$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path -LiteralPath $GameExe).ProviderPath
$expected = 'BF3D1C665545930BC850D8F5DF486F7395885BB729D4FD408FDB03390DE0765B'
if ((Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash -ne $expected) {
    throw 'This build targets Steam PC 1.10.89.0 only.'
}
$build = Join-Path $PSScriptRoot 'build'
cmake -S $PSScriptRoot -B $build -G 'Visual Studio 17 2022' -A x64 -DBUILD_TESTING=ON "-DDS2_EXE:FILEPATH=$exe"
if ($LASTEXITCODE) { throw 'Configuration failed.' }
cmake --build $build --config Release --parallel
if ($LASTEXITCODE) { throw 'Build failed.' }
ctest --test-dir $build -C Release --no-tests=error --output-on-failure
if ($LASTEXITCODE) { throw 'Offline tests failed.' }

$dist = Join-Path $PSScriptRoot 'dist'
New-Item -ItemType Directory -Path $dist -Force | Out-Null
$files = @(
    (Join-Path $build 'Release\ds2_open_roads.asi')
    (Join-Path $PSScriptRoot 'config\ds2_open_roads.ini')
    (Join-Path $PSScriptRoot 'README_EN.txt')
    (Join-Path $PSScriptRoot 'README_DE.txt')
)
$zip = Join-Path $dist 'DS2_Open_Roads_v1.0.0.zip'
Add-Type -AssemblyName System.IO.Compression.FileSystem
# Fixed member order and timestamps keep identical payloads reproducible.
$output = [IO.File]::Open($zip, [IO.FileMode]::Create, [IO.FileAccess]::Write)
try {
    $archive = [IO.Compression.ZipArchive]::new($output, [IO.Compression.ZipArchiveMode]::Create)
    try {
        foreach ($file in $files) {
            $entry = $archive.CreateEntry([IO.Path]::GetFileName($file), [IO.Compression.CompressionLevel]::Optimal)
            $entry.LastWriteTime = [DateTimeOffset]::new(2000,1,1,0,0,0,[TimeSpan]::Zero)
            $stream = $entry.Open()
            try {
                $data = [IO.File]::ReadAllBytes($file)
                $stream.Write($data,0,$data.Length)
            } finally { $stream.Dispose() }
        }
    } finally { $archive.Dispose() }
} finally { $output.Dispose() }
$package = [IO.Compression.ZipFile]::OpenRead($zip)
try {
    if ($package.Entries.Count -ne $files.Count) { throw 'Unexpected ZIP contents.' }
    foreach ($file in $files) {
        $entry = $package.GetEntry([IO.Path]::GetFileName($file))
        if (!$entry) { throw "Missing file in ZIP $file" }
        $stream = $entry.Open()
        try { $hash = (Get-FileHash -InputStream $stream -Algorithm SHA256).Hash }
        finally { $stream.Dispose() }
        if ($hash -ne (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash) {
            throw "Archive verification failed for $file"
        }
    }
} finally { $package.Dispose() }
$digest = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()
[IO.File]::WriteAllText("$zip.sha256.txt", "$digest  $([IO.Path]::GetFileName($zip))`n", [Text.Encoding]::ASCII)
Get-FileHash -LiteralPath $zip,$files[0] | Format-List
