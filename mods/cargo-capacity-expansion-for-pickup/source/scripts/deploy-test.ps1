[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$ArtifactDir,
    [Parameter(Mandatory)][string]$RecordDir,
    [string]$GameDir='C:\Program Files (x86)\Steam\steamapps\common\DEATH STRANDING 2 - ON THE BEACH'
)
$ErrorActionPreference='Stop'
$gameRoot=(Resolve-Path -LiteralPath $GameDir).Path
$artifactRoot=(Resolve-Path -LiteralPath $ArtifactDir).Path
$recordRoot=[IO.Path]::GetFullPath($RecordDir)
$expectedGameHash='BF3D1C665545930BC850D8F5DF486F7395885BB729D4FD408FDB03390DE0765B'
if (Get-Process DS2 -ErrorAction SilentlyContinue) { throw 'Close DS2 before deployment.' }
if ((Get-FileHash -LiteralPath (Join-Path $gameRoot 'DS2.exe')).Hash -ne $expectedGameHash) {
    throw 'Unsupported DS2.exe SHA-256; deployment refused.'
}
if (Test-Path -LiteralPath $recordRoot) { throw 'The installation record directory already exists.' }
$names=@('PickupCargoCapacity.asi','PickupCargoCapacity.ini')
$duplicates=@(Get-ChildItem -LiteralPath $gameRoot -Recurse -File -Filter 'PickupCargoCapacity.asi' |
    Where-Object { $_.DirectoryName -ne $gameRoot })
if ($duplicates.Count) { throw 'Another PickupCargoCapacity.asi exists in a subfolder; resolve duplicate first.' }
$release=Get-Content -LiteralPath (Join-Path $artifactRoot 'RELEASE_MANIFEST.json') -Raw | ConvertFrom-Json
$sourceAsi=Join-Path $artifactRoot 'PickupCargoCapacity.asi'
if ((Get-FileHash -LiteralPath $sourceAsi).Hash -ne $release.asi_sha256) { throw 'ASI hash mismatch.' }
New-Item -ItemType Directory -Path $recordRoot | Out-Null
$backupRoot=Join-Path $recordRoot 'before'
New-Item -ItemType Directory -Path $backupRoot | Out-Null
$testIni=@'
[PickupCargoCapacity]
Enabled=1
; Test profile: size units and individual packages are separate limits.
CapacityUnits=480
MaxCargoItems=480
RearIndicatorScaling=1
MenuCapacityScaling=1
'@
$iniSource=Join-Path $recordRoot 'PickupCargoCapacity.ini'
[IO.File]::WriteAllText($iniSource,$testIni + [Environment]::NewLine,[Text.Encoding]::ASCII)
$sourceMap=@{'PickupCargoCapacity.asi'=$sourceAsi;'PickupCargoCapacity.ini'=$iniSource}
$entries=@()
foreach ($name in $names) {
    $target=Join-Path $gameRoot $name
    $existed=Test-Path -LiteralPath $target
    $oldHash=$null
    if ($existed) {
        $oldHash=(Get-FileHash -LiteralPath $target).Hash
        Copy-Item -LiteralPath $target -Destination (Join-Path $backupRoot $name)
        if ((Get-FileHash -LiteralPath (Join-Path $backupRoot $name)).Hash -ne $oldHash) {
            throw 'Backup verification failed.'
        }
    }
    $entries+= [ordered]@{
        name=$name; existed=$existed; before_sha256=$oldHash
        deployed_sha256=(Get-FileHash -LiteralPath $sourceMap[$name]).Hash
    }
}
$otherBefore=@(Get-ChildItem -LiteralPath $gameRoot -File |
    Where-Object { $_.Name -notin $names -and ($_.Extension -in @('.asi','.ini') -or $_.Name -eq 'winmm.dll') } |
    ForEach-Object { [ordered]@{name=$_.Name;sha256=(Get-FileHash -LiteralPath $_.FullName).Hash} })
$record=[ordered]@{
    version='1.1.0';status='prepared';game_dir=$gameRoot
    ds2_sha256=$expectedGameHash;created_utc=[DateTime]::UtcNow.ToString('o')
    configuration=[ordered]@{CapacityUnits=480;MaxCargoItems=480;RearIndicatorScaling=1;MenuCapacityScaling=1}
    files=$entries;other_mods_before=$otherBefore;in_game_validation='pending'
}
$manifest=Join-Path $recordRoot 'deployment.json'
$record | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $manifest -Encoding utf8
$changed=@()
$temps=@()
try {
    foreach ($entry in $entries) {
        $tmp=Join-Path $gameRoot ($entry.name+'.pickup-deploy-tmp')
        if (Test-Path -LiteralPath $tmp) { throw 'Deployment temporary file already exists.' }
        $temps+=$tmp
        Copy-Item -LiteralPath $sourceMap[$entry.name] -Destination $tmp
        if ((Get-FileHash -LiteralPath $tmp).Hash -ne $entry.deployed_sha256) { throw 'Staged file hash mismatch.' }
    }
    if (Get-Process DS2 -ErrorAction SilentlyContinue) { throw 'DS2 started during preparation; no deployment performed.' }
    foreach ($entry in $entries) {
        $target=Join-Path $gameRoot $entry.name
        if ($entry.existed) {
            if ((Get-FileHash -LiteralPath $target).Hash -ne $entry.before_sha256) { throw 'Target changed after backup.' }
        } elseif (Test-Path -LiteralPath $target) { throw 'Target appeared after preflight.' }
        Move-Item -LiteralPath ($target+'.pickup-deploy-tmp') -Destination $target -Force
        $changed+=$entry
        if ((Get-FileHash -LiteralPath $target).Hash -ne $entry.deployed_sha256) { throw 'Deployed file hash mismatch.' }
    }
    foreach ($other in $otherBefore) {
        if ((Get-FileHash -LiteralPath (Join-Path $gameRoot $other.name)).Hash -ne $other.sha256) {
            throw 'An unrelated mod changed during deployment.'
        }
    }
    $record.status='deployed'
    $record['other_mods_verified_unchanged']=$true
    $record['completed_utc']=[DateTime]::UtcNow.ToString('o')
    $record | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $manifest -Encoding utf8
} catch {
    foreach ($entry in $changed) {
        $target=Join-Path $gameRoot $entry.name
        if ((Get-FileHash -LiteralPath $target).Hash -eq $entry.deployed_sha256) {
            if ($entry.existed) { Copy-Item -LiteralPath (Join-Path $backupRoot $entry.name) -Destination $target -Force }
            else { Remove-Item -LiteralPath $target }
        }
    }
    $record.status='failed_rollback_attempted'
    $record | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $manifest -Encoding utf8
    throw
} finally {
    foreach ($tmp in $temps) { if (Test-Path -LiteralPath $tmp) { Remove-Item -LiteralPath $tmp } }
}
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'rollback-local.ps1') -Destination (Join-Path $recordRoot 'Rollback-Pickup.ps1')
Write-Output "DEPLOYED: $gameRoot"
Write-Output "RECORD: $manifest"
Write-Output 'TEST CONFIG: CapacityUnits=480, MaxCargoItems=480, RearIndicatorScaling=1'
