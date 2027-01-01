param([string]$Game = 'C:\Program Files (x86)\Steam\steamapps\common\DEATH STRANDING 2 - ON THE BEACH')
$ErrorActionPreference='Stop'
$exe = Join-Path $Game 'DS2.exe'
if ((Get-FileHash -LiteralPath $exe).Hash -ne 'BF3D1C665545930BC850D8F5DF486F7395885BB729D4FD408FDB03390DE0765B') {
    throw 'Only the verified Steam 1.10.89.0 executable is supported.'
}
$build = Join-Path $PSScriptRoot 'build'
$dist = Join-Path $PSScriptRoot 'dist'
cmake -S $PSScriptRoot -B $build -G 'Visual Studio 17 2022' -A x64 "-DDS2_EXE:FILEPATH=$exe" -DBUILD_TESTING=ON
if($LASTEXITCODE){throw 'CMake failed'}
cmake --build $build --config Release --parallel
if($LASTEXITCODE){throw 'Build failed'}
ctest --test-dir $build -C Release --no-tests=error --output-on-failure -V
if($LASTEXITCODE){throw 'Offline test failed'}
New-Item -Path $dist -ItemType Directory -Force | Out-Null
$zip = Join-Path $dist 'DS2_WeatherTime_0.5.0_Beta.zip'
$files=[ordered]@{
    'WeatherTime.asi'=(Join-Path $build 'Release\WeatherTime.asi')
    'WeatherTime.ini'=(Join-Path $PSScriptRoot 'WeatherTime.ini')
    'README_WeatherTime_EN.txt'=(Join-Path $PSScriptRoot 'README_EN.txt')
    'README_WeatherTime_DE.txt'=(Join-Path $PSScriptRoot 'README_DE.txt')
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$out=[IO.File]::Open($zip,[IO.FileMode]::Create,[IO.FileAccess]::Write)
try{
    $writer=[IO.Compression.ZipArchive]::new($out,[IO.Compression.ZipArchiveMode]::Create)
    try{
        foreach($item in $files.GetEnumerator()){
            $entry=$writer.CreateEntry($item.Key)
            $entry.LastWriteTime=[DateTimeOffset]::new(2000,1,1,0,0,0,[TimeSpan]::Zero)
            $s=$entry.Open()
            try{
                $data=[IO.File]::ReadAllBytes($item.Value)
                $s.Write($data,0,$data.Length)
            }finally{$s.Dispose()}
        }
    }finally{$writer.Dispose()}
}finally{$out.Dispose()}
$archive=[IO.Compression.ZipFile]::OpenRead($zip)
try{
    if($archive.Entries.Count -ne $files.Count){throw 'Unexpected file count'}
    foreach($item in $files.GetEnumerator()){
        $s=$archive.GetEntry($item.Key).Open()
        try{
            if((Get-FileHash -InputStream $s).Hash -ne (Get-FileHash -LiteralPath $item.Value).Hash){
                throw "Archive verification failed for $($item.Key)"
            }
            Write-Output "Verified $($item.Key)"
        }finally{$s.Dispose()}
    }
}finally{$archive.Dispose()}
$previews=[ordered]@{Vorschau='Menu';Verlauf='Schedule';Aktiv='Active';Pausiert='Inactive'}
foreach($entry in $previews.GetEnumerator()){
    Copy-Item -LiteralPath (Join-Path $build "$($entry.Key).png") -Destination (Join-Path $dist "$($entry.Value)_DE_0.5.0.png")
    Copy-Item -LiteralPath (Join-Path $build "$($entry.Key)_EN.png") -Destination (Join-Path $dist "$($entry.Value)_EN_0.5.0.png")
}
Get-FileHash -LiteralPath $zip | Format-List
