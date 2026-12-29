# Vehicle Enhancements 2.1.0

The manual main ZIP is [Vehicle_Enhancements_2.1.0.zip](https://www.nexusmods.com/deathstranding2onthebeach/mods/53?tab=files&file_id=677).
See [SHA256SUMS.txt](../SHA256SUMS.txt) for the ZIP, ASI and three INIs.

The [Nexus manifest](https://mod-file-manifests.nexusmods.com/d5/75/45/d5754519-cefe-4361-833d-8d8d39895c0d) matches the ZIP and each of its four files by SHA-256.

## Release checks

- Steam PC 1.10.89.0 matched the reference executable. See [TEST_PLAN.md](TEST_PLAN.md)
  for the game hash, cargo checks and scope of the offline tests.
- MSVC 19.44.35228.0, linker 14.44.35228.0, Windows SDK 10.0.26100.0, Release x64.
- File version 1.2.0, product version 2.1.0, prerelease flag cleared.
  The sole DLL dependency is KERNEL32.dll. ASLR, NX and CFG are enabled.
- Compared with the published 2.1.0-test1 installer (Nexus file 670),
  all three configuration files and the ASI's entire 71,680-byte `.text`
  section match byte for byte. The version resource and startup message
  identify the stable build. The SHA-256 of both code sections is
  `f73ff26fe5463239102bb7df92dc118ce7c8a8fc21f65dcb9bc5f1cbe86cfe2a`.
- The ZIP contains only the shared core and three module INIs at its root.
  Both CTest cases and the manual package test passed. No game was launched.

## Archived test build

| File | SHA-256 |
| --- | --- |
| 2.1.0-test1 Installer ZIP | `32bf88f81ff78e14d6c381898b9aaea00ffa0a3f2edcfe64fff5095409185f3c` |
| 2.1.0-test1 Truck Cargo Update ZIP | `fc4bd76a81c1e218308310477b2fa8c4f4e2356031419999d1c40dee510dd06f` |
| 1.2.0-test1 ASI | `0f926ef6c508573a07e404661520739bfe12c3d5e87c694b813c612ca3d76fcb` |

## Historical v2 verification

### Original source archive

- File: `DS2_Vehicle_Core_v1.1.0_Source.zip`
- SHA-256: `B92E981B9D4760E6A26F1DAD14B71FB0847C4B071FBD50490BA88582590C6928`

### Published Nexus installer archive

- File: `Hill Assist and Speed Boost V2 Installer 53 2 2026-07-24T22-02Z KZZlWW3Yp.zip`
- SHA-256: `35648D929B4B3136A4E5A7E451410DFA8BB5E4565645480683C9C50C7433ACE8`

### Validated core binary

- File: `reference/DS2VehicleCore_v1.1.0.asi`
- SHA-256:
  `78F4D90B6473F9163E65A227AE6444D516133ABAC34C9E6575BD2B13C3CB60B6`

The ASI and both final INI files in the source archive match the files used by
the published combined release.

A newly compiled binary may differ because PE timestamps and compiler/linker
metadata can change. Runtime compatibility must therefore be validated in
addition to comparing hashes.
