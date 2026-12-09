DS2 Backpack Visibility Add-on 1.0.0

Optional companion to High Density Backpack (Clean or Classic Overlap).
Download: https://www.nexusmods.com/deathstranding2onthebeach/mods/68?tab=files
One INI setting hides installed backpack modules, both physical charms and
the chiral crystal container, including its child models. The main mod's six
extra charms already have no physical models. This add-on does not change
equipment records, module effects, charm bonuses or crystal inventory.

INSTALL
1. Close the game.
2. Copy DS2_BackpackVisibility.asi AND DS2_BackpackVisibility.ini into the
   active ASI-loader folder, normally beside DS2.exe.
3. KEEP your existing High Density Backpack ASI. This is an additional ASI,
   not a replacement. Continue using exactly one main-mod variant.
4. Remove earlier copies of this add-on. Load only one BackpackVisibility ASI.
5. Start the game. Check DS2_BackpackVisibility.log beside the add-on ASI.
   status=PATCH_APPLIED confirms that the hook was installed.

SETTING
Keep DS2_BackpackVisibility.ini in the same folder as this add-on's ASI:

[BackpackVisibility]
HideAttachmentsAndCrystalContainer=1

1 = hide installed modules, charms and crystal container together.
0 = disable this add-on; no hook is installed.
Restart the game after editing. Only 0 and 1 are accepted.
Missing file/key defaults to 1. Invalid values leave the add-on inactive.

SCOPE
Targets local backpack visuals in gameplay, backpack customization and the
cargo/equipment preview. Uninstalled placement previews remain visible.
It does not remove inventory/save entries or expand equipment slot limits.
The backpack itself, cargo, protective cover and other equipment are outside
this version's hiding scope.

REMOVE
Close the game and remove DS2_BackpackVisibility.asi. Its INI and log may also
be removed. No equipment removal is required for this visual add-on. On the
next launch the game/main mod controls appearance again. Removing the main
Backpack mod still requires following that mod's own removal instructions.

COMPATIBILITY AND VALIDATION
Target EXE: DS2.exe 1.10.89.0 (Steam).
SHA-256: BF3D1C665545930BC850D8F5DF486F7395885BB729D4FD408FDB03390DE0765B
The hook does not intersect any of the 63 checked High Density Backpack
1.1.0 / Classic Overlap patch windows. Conflicting modifications at this
add-on's hook are rejected. Compatibility with unrelated mods is unverified.

Compilation, native hook/ABI tests, visibility logic, Windows INI parsing,
executable identity and patch coexistence passed offline checks for 1.0.0.
On 2026-12-09 the tester confirmed hidden visuals in backpack customization
and gameplay with Clean 1.1.0. The tested build was 0.1.0-test.1; this release
changes only its version label and documentation, with the same hiding logic.
Every module/charm variant, Classic Overlap, disable/restart restoration,
cutscenes and detached crystal actions have not been visually verified.
RENDER_HIDE_REACHED log entries confirm code execution, not final appearance.

ADDITIONAL CHECKS FOR YOUR SETUP
- Load an existing equipped save and inspect the backpack before opening menus.
- Open/close backpack customization and cargo/equipment management.
- Add/remove a module; check equipment entries and its function.
- Collect/use crystals and check the inventory amount.
- Set the INI option to 0 and restart; appearance must return.
- Test each main-mod variant separately if needed; never load both together.
