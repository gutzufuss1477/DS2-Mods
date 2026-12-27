# Cargo Capacity Expansion for Pickup - V4

See the [Suite-specific 1.1.1 path fix](../ds2-mod-suite-all-in-one-installer-and-manager/suite-native/#pickup-cargo-capacity-111) for the version bundled with Mod Suite 1.19.2.

Expand the Off-road Pickup's size capacity and individual package-count limit,
with correctly scaled rear lights and cargo-menu percentage/gauges. Default:
320 units; configurable up to 480 units and 480 packages. Larger containers use
more space. V4 corresponds to ASI/source version 1.1.0.

[Downloads and installation on Nexus Mods](https://www.nexusmods.com/deathstranding2onthebeach/mods/61)

[Settings and installation](source/README.md) | [German instructions](source/README_DE.txt)

## Verified scope

303 S packages at capacity 480 displayed 63% and seven white rear segments in
the user's game. Native hook tests cover all supported capacities. The 480/481
boundary, mixed-size packing and save/reload above 160 packages remain open
for this update. See [validation](source/VALIDATION.md) for exact coverage.

## Source and release records

Source for V4 / 1.1.0 is in source/. See [changelog](source/CHANGELOG.md) and
[build instructions](source/BUILDING.md). The published file ID, archive hash
and version are recorded in nexus.json; payload hashes are in RELEASE_MANIFEST.json.
Build outputs, game data, private diagnostics and credentials stay out of Git.
