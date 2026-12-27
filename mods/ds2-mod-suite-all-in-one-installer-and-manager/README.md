# DS2 Mod Suite 1.19.2

[Download on Nexus Mods](https://www.nexusmods.com/deathstranding2onthebeach/mods/72?tab=files&file_id=668) · [What changed](desktop-rust/publication/changelog-1.19.2.txt) · [Package checks and hashes](desktop-rust/publication/release-1.19.2.json)

The offline manager includes 34 selectable components, 417 editable settings
across 27 INI files and ten interface languages. It requires Windows 10 or
11 x64, WebView2 and the Steam release of DS2.exe 1.10.89.0.

## Install or update

1. Close DS2 and back up your saves. Download file 668 manually.
2. Extract the whole ZIP into a new folder. Keep `payload` beside `DS2ModManager.exe`.
3. Open the manager, check the game folder and review the detected mods and settings.
4. Choose compatible variants and select **Apply changes**. Review the file operations before confirming.

For removal, deselect the mod and apply the changes. Personal INIs stay in place.
**Restore backup** undoes the latest file operation. Back up game saves separately.
See [installation and compatibility](desktop-rust/README.md) before removing backpack,
cargo or crafting mods or changing progression.

## Changes

- Remote Orders Overlay V4 (4K) 4.0.1 supports 18 languages, automatic sizing and manual scaling. Choose the classic or scaled variant.
- Pickup Cargo Capacity 1.1.1 validates paths before opening its configuration or optional diagnostics. Unload excess cargo before reducing limits.
- The update recognizes the preceding builds and retains supported settings. File logging is off by default.
- Since the previous public download, the Suite also gained Catapult Pod Range, Backpack Visibility and a separate check for extra DLLs such as `dxgi.dll`.

## Release verification

Nexus marked file 668 as cleared on 27 December 2026.
The [VirusTotal report](https://www.virustotal.com/gui/file/73ec7ee52b8804eba0e9ff12adb723e85642858ea075ef922bd8b90c65cf745c/detection)
recorded five detections for this ZIP on 26 December 2026 UTC. Their cause remains unresolved.
Keep security protections enabled. Installation, migration, variant switching and restoration
passed offline checks. Full gameplay validation of the combined release remains open.

**ZIP SHA-256** `73ec7ee52b8804eba0e9ff12adb723e85642858ea075ef922bd8b90c65cf745c`

## Source

- [Desktop manager and build instructions](desktop-rust/README.md#build-the-desktop-manager)
- [Suite-specific Remote Orders and Pickup sources](suite-native/)
- [Component catalog](desktop-rust/catalog.json) and [Nexus file history](nexus.json)

The manager uses the shared settings schema and language files under `source/`.
The older C# implementation is retained for historical reference.
