# Security Notes

`DS2VehicleCore.asi` is an in-process native plugin loaded by an external x64
ASI loader.

The source:

- registers one event-driven listener for streamed game resources;
- validates resource types, signatures, counts and the expected streaming
  window before changing values;
- reads three optional local INI files beside the ASI;
- changes vehicle physics data when speed or hill assist is enabled;
- when explicitly enabled, changes one conditional block in the loaded
  cargo damage routine at startup. It checks the PE build, carrier lookup,
  branch targets, page ownership and original instructions. The ASI uses
  one aligned compare/exchange, restores the page protection and flushes
  the instruction cache. No new executable memory is allocated by the ASI;
- writes a local diagnostic log named `DS2VehicleCore.log`.

It contains no networking, downloading, telemetry, registry persistence,
service installation or modification of unrelated processes.

The game executable on disk stays unchanged. Restart the game after switching
modules. The manual 2.1.0 ZIP contains the ASI and three INIs. It requires a
separate x64 ASI loader. Scripts in the legacy installer directory belong to
the archived test release.
