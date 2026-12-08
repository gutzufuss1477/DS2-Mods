# Run only after unloading to <=160 size units AND <=160 individual packages.
[CmdletBinding()]
param()
$ErrorActionPreference='Stop'
if (Get-Process DS2 -ErrorAction SilentlyContinue) { throw 'Close DS2 before rollback.' }
$record=Get-Content -LiteralPath (Join-Path $PSScriptRoot 'deployment.json') -Raw | ConvertFrom-Json
if ($record.status -ne 'deployed') { throw 'This record is not an active deployment.' }
$gameRoot=(Resolve-Path -LiteralPath $record.game_dir).Path
$allowed=@('PickupCargoCapacity.asi','PickupCargoCapacity.ini')
foreach($entry in $record.files) {
    if ($entry.name -notin $allowed) { throw 'Unexpected filename in record.' }
    $target=Join-Path $gameRoot $entry.name
    if (!(Test-Path -LiteralPath $target) -or (Get-FileHash -LiteralPath $target).Hash -ne $entry.deployed_sha256) {
        throw "File changed since deployment: $($entry.name). No automatic overwrite."
    }
    if ($entry.existed) {
        $backup=Join-Path (Join-Path $PSScriptRoot 'before') $entry.name
        if ((Get-FileHash -LiteralPath $backup).Hash -ne $entry.before_sha256) { throw 'Backup hash mismatch.' }
    }
}
foreach($entry in $record.files) {
    $target=Join-Path $gameRoot $entry.name
    if ($entry.existed) {
        Copy-Item -LiteralPath (Join-Path (Join-Path $PSScriptRoot 'before') $entry.name) -Destination $target -Force
    } else {
        Remove-Item -LiteralPath $target
    }
}
$record.status='rolled_back'
$record | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $PSScriptRoot 'deployment.json') -Encoding utf8
Write-Output 'Pickup deployment rolled back. Other mods and save files were not changed.'
