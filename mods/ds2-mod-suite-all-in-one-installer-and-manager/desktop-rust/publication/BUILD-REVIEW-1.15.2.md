# Suite 1.15.2-dev.1 build review

Reviewed on 21 November 2026. This development build corrects a regression in the security properties of two bundled Windows plugins.

| Previous release | Recorded outcome |
| --- | --- |
| 1.12.1, file 378 | Nexus quarantined the complete package after the manager and all 27 native variants had been rebuilt. |
| 1.13.0-preview.2, file 403 | Nexus cleared the package following the APAS initialization and rollback corrections. The archive had other scan findings at the time. |
| 1.14.0, file 405 | Nexus cleared the public main file. The Suite used the corrected APAS build and the guarded Lost Cargo and Chiral Bandwidth builds. |
| 1.15.0 and 1.15.1, files 424 and 478 | Both contain the same corrected APAS binary as 1.14.0. Both are in quarantine. |

The 1.15.0 integration sourced Lost Cargo and Chiral Bandwidth directly from their standalone archives. Those binaries lacked Windows Control Flow Guard instrumentation present in the Suite 1.14.0 builds. The Rust dependency versions, manager build script in Cargo, and application manifest do not account for this difference.

Both plugins were recompiled using the recorded native Suite source and toolchain. They reproduce the 1.14.0 plugin hashes byte for byte. Staging keeps the standalone INI templates. Package creation now verifies the actual Guard CF header, instrumentation flag and populated target table of both staged files. The packaging check accepts both freshly compiled binaries and rejects both previously bundled standalone binaries.

The local 508-entry archive comparison against 1.15.1 found exactly two changed mod payloads. All INI files are identical. The temporary-folder upgrade test covered both replacements, custom INIs, repeat application and restoration of the original installation. No live gameplay or Nexus screening of this development build was performed. The cause of the file 478 quarantine is unknown.
