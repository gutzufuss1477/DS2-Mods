param(
    [string]$Package='D:/DS2-Rust-Manager-build/bugfix-2026-12-07/packages-final/complete/DS2-Mod-Suite',
    [string]$Output='D:/DS2-Rust-Manager-build/bugfix-2026-12-07',
    [string]$GameExe='C:/Program Files (x86)/Steam/steamapps/common/DEATH STRANDING 2 - ON THE BEACH/DS2.exe'
)
$ErrorActionPreference='Stop'
$repo=Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$manager=Join-Path $repo 'mods/ds2-mod-suite-all-in-one-installer-and-manager/desktop-rust'
$env:PATH='C:/Users/Simon/.cargo/bin;'+$env:PATH
$env:CARGO_TARGET_DIR='D:/DS2-Rust-Manager-build/target'
$env:DS2_NEW_PACKAGE=$Package
$env:DS2_TEST_GAME_EXE=$GameExe
$env:DS2_MIGRATION_SAMPLES='D:/DS2-Rust-Manager-build/release1.15'
$env:DS2_LEGACY_BOOT_ASI='D:/DS2-Rust-Manager-build/rebuild-2026-11-21/validation/legacy-boot-selector.asi'
$env:DS2_PREVIOUS_PACKAGE='D:/DS2-Rust-Manager-build/release1.14/packages/complete/DS2-Mod-Suite'
$env:LOCALAPPDATA=Join-Path $Output 'validation/AppData'
New-Item -ItemType Directory -Force -Path $env:LOCALAPPDATA | Out-Null
Set-Location -LiteralPath $manager
# The engine tests write only to disposable fixtures. DS2.exe is copied, never run.
& cargo test --manifest-path src-tauri/Cargo.toml --locked -- --ignored --test-threads=1 *> "$Output/release-tests-1.14.log"
if($LASTEXITCODE){throw 'Release integration tests from 1.14 failed'}
$env:DS2_PREVIOUS_PACKAGE='D:/DS2-Rust-Manager-build/release-1.16.1/packages/complete/DS2-Mod-Suite'
& cargo test --manifest-path src-tauri/Cargo.toml --locked published_binaries_upgrade_without_losing_settings_or_originals -- --ignored --test-threads=1 *> "$Output/release-tests-1.16.1.log"
if($LASTEXITCODE){throw 'Release upgrade/restore from 1.16.1 failed'}
$report=Join-Path $Output 'verify-package.json'
$process=Start-Process -FilePath (Join-Path $Package 'DS2ModManager.exe') -ArgumentList @('--verify-package', ('"'+$report+'"')) -WindowStyle Hidden -Wait -PassThru
if($process.ExitCode){throw 'Packaged manager self-verification failed'}
Get-Content -LiteralPath $report
