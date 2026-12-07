$ErrorActionPreference='Stop'
$repo=Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$manager=Join-Path $repo 'mods/ds2-mod-suite-all-in-one-installer-and-manager/desktop-rust'
$out='D:/DS2-Rust-Manager-build/bugfix-2026-12-07'
$env:PATH='C:/Users/Simon/.cargo/bin;C:/Program Files/nodejs;'+$env:PATH
$env:CARGO_TARGET_DIR='D:/DS2-Rust-Manager-build/target'
$python='C:/Users/Simon/AppData/Local/Python/pythoncore-3.14-64/python.exe'
Set-Location -LiteralPath $manager
& $python -B -m unittest test_package
if($LASTEXITCODE){throw 'Package tests failed'}
& $python prepare.py --payload-root "$out/input"
if($LASTEXITCODE){throw 'Preparation failed'}
& node --check ui/app.js
if($LASTEXITCODE){throw 'UI syntax check failed'}
& npm.cmd ci --ignore-scripts
if($LASTEXITCODE){throw 'npm ci failed'}
& cargo test --manifest-path src-tauri/Cargo.toml --locked -- --test-threads=1
if($LASTEXITCODE){throw 'Manager regression tests failed'}
& npm.cmd run build
if($LASTEXITCODE){throw 'Manager build failed'}
& cargo metadata --manifest-path src-tauri/Cargo.toml --format-version 1 --locked --filter-platform x86_64-pc-windows-msvc | Set-Content -LiteralPath build-dependencies.json -Encoding utf8
if($LASTEXITCODE){throw 'Dependency inventory failed'}
& $python package.py --payload-root "$out/input" --exe "$env:CARGO_TARGET_DIR/release/ds2-mod-suite.exe" --out "$out/packages"
if($LASTEXITCODE){throw 'Packaging failed'}
