# 1.1.0 / Nexus V4 - 2026-12-08

- Add an independent MaxCargoItems setting for the Pickup main cargo slot;
  0 follows CapacityUnits, with a supported range of 160..480 packages.
- Expand the native 160-package baseline during creation, copying and updates.
- Scale rear lights using area and package utilization, including red/full status.
- Correct the menu percentage, circle and vehicle-list bar using CapacityUnits.
- Preserve loading/unloading previews and original behavior for other owners.
- Coordinate validation and rollback of all requested patches.
- Add process identification to startup status and native hook tests.
- In-game confirmation: 303 S packages at 480 capacity display 63% and seven
  white rear segments. Full-boundary, mixed-size and save/reload testing of
  the expanded package count remain open; see VALIDATION.md.
- Default capacity remains 320. Add MaxCargoItems=0 and MenuCapacityScaling=1
  when retaining an older INI. ASI product version is 1.1.0; Nexus version is 4.
