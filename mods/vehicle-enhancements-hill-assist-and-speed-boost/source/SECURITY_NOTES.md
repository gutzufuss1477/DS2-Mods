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
modules. The external ASI loader is separate. The optional Windows installer
can download Ultimate ASI Loader if it does not detect an existing loader.
