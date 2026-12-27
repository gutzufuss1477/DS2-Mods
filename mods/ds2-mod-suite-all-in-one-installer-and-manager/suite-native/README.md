# Native components updated in Suite 1.19.2

These sources correspond to two of the 34 components bundled in
[Suite file 668](https://www.nexusmods.com/deathstranding2onthebeach/mods/72?tab=files&file_id=668).
The [release record](../desktop-rust/publication/release-1.19.2.json) includes SHA-256 values for
the distributed binaries, loader and manager. The other 32 ASIs are unchanged from 1.19.1.

## Remote Orders Overlay V4 (4K) 4.0.1

The Suite adds automatic scaling, presets and custom sizes to the multilingual 0.2.0 implementation.
[Standalone file 243](../../remote-orders-overlay/) served as a feature reference.
Both Suite variants use the same installed filenames. Choose one in the manager.

## Pickup Cargo Capacity 1.1.1

The [standalone V4 record](../../cargo-capacity-expansion-for-pickup/) covers 1.1.0.
The Suite update rejects invalid or truncated module paths before configuration or diagnostic access.

## Build and test

Use Python 3.11 or newer, Visual Studio 2022 with C++ and the Windows SDK,
and LLVM for Windows. Set `LLVM_BIN` if LLVM is installed outside its default directory.
Run these commands from this directory in an x64 Native Tools Command Prompt for VS 2022.

```bat
python tools\native\build_suite.py --mod remote-orders-scaled
cl /nologo /std:c++17 /EHsc /utf-8 /Fo:build\scale.obj /Fe:build\scale.exe mods\remote-orders-scaled\tests\scale.cpp
build\scale.exe
cl /nologo /std:c++17 /EHsc /utf-8 /Fo:build\fonts.obj /Fe:build\fonts.exe mods\remote-orders-scaled\tests\fonts.cpp gdi32.lib user32.lib
build\fonts.exe
cd mods\cargo-capacity-expansion-for-pickup\source
call scripts\test-native.cmd
call scripts\build-msvc.cmd
```

Remote Orders is built under `build/native-suite/remote-orders-scaled/`.
Pickup is built under its own `source/build/` directory.
In the release check the rebuilt overlay matched the shipped bytes. The Pickup
build differed only in the COFF and debug timestamps. Neither test starts the game.
The desktop manager checks for the specific binary hashes in its catalog.
