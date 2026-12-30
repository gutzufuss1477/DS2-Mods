DS2 CHARACTER CUSTOMIZER   ·   1.1.0
DEATH STRANDING 2 ON THE BEACH   |   Steam PC 1.10.89.0   |   Windows x64
by gutzufuss1477

GET STARTED
At a delivery terminal open the crafting and management submenu. Select
Character Editor at the bottom, wherever Customize Look is available.
Choose a character, rotate the preview and save with Enter or A on Save.
The original Customize Look entry still works. There is no global hotkey.

First launch and version upgrades start with Sam. Your saved NPC looks
are retained. Later launches of this version remember the last character
you saved. German game text selects German. All other settings use English.

UPDATING FROM 1.0
Back up MaskedPorter.characters.ini and any custom settings. Replace all
three mod files, including package.00.00.core in the masked_porter folder.
Keep your character profile. If you return to 1.0, restore its backup.

NEW IN 1.1   ·   IMMERSION & EQUIPMENT
Porter and Bandit can use automatic rain hoods and show an equipped
exoskeleton. Porter has separate thigh straps. Fragile has two hairstyles.
Your selected NPC can now stay in the private room in a base outfit.
See PREVIEW AND LIMITS for the private room and shower options.

INSTALLATION
1. Close DS2. Keep your working x64 ASI loader. If you need one, follow
   the instructions at https://github.com/ThirteenAG/Ultimate-ASI-Loader
   and use the x64 release. The loader is separate.
2. Disable Sam Equipment Visibility. Avoid other player model replacers.
3. Extract the ZIP beside DS2.exe, keeping the folder structure. Check
   that these three files are in place relative to the game directory.

   MaskedPorter.asi
   MaskedPorter.ini
   LocalCacheWinGame\package\masked_porter\package.00.00.core

   Never replace the original package in the parent folder. The mod builds
   local data in its own subfolder using your game installation. Make sure
   it can write there and beside the ASI. Borderless mode is recommended.

HOW LOOKS WORK
Selecting a character loads its original outfit. My Look recalls the
personal outfit you saved for that NPC. Changing parts and saving replaces
that personal outfit. Select Sam and save for the normal game appearance.

Porter    Select headwear, bags, vest, rear frame and gear visibility.
          The frame replaces Sam's backpack in normal mode. Putting the
          backpack down removes the frame and leaves the bag on the ground.
Bandit    Choose the collar, hood, pouches and individual armor groups.
          Details offers a respirator or a cloth mask. The face underneath
          is incomplete. Experimental mode allows additional equipment.
Fragile   Choose a top, bare hands or gloves, bracelet, cord and hand
          collar. Hiding the collar selects the closed top.
          Choose dry or wet short hair under Hairstyle. The editor and
          field use the same dry hair as the private room, with an extra
          layer at the nape. The shower has its own hairstyle.
Faces     Porter and bandit each have six face and eye pairs. The mask
          stays on. Differences show most clearly around the eyes.

Hoods     The porter can wear the hood up or down. Hood · Auto follows the
          game’s rain signal. On the bandit, Automatic switches between the
          hood and collar. Choosing a helmet cancels Automatic. Preview shows
          the raised hood in both automatic modes. In the field DS2 moves
          the selected character’s hood with the original animation and
          game sounds. This is experimental. Fabric may clip through the
          collar or shift briefly as the hood comes to rest.
Straps    Use the porter’s Equipment tab to toggle thigh straps independently
          of cargo and mounts. In experimental mode, use the last tab.
Skeleton  Follow game allows Sam’s equipped exoskeleton in the field for
          both the porter and the bandit. Armor may clip through it. Its
          effects stay active while equipped, even when hidden.

Visible and Hidden control outfit parts. Follow game lets DS2 decide when
a piece of equipment appears. It must actually be equipped. Hiding cargo
changes only its display. Weight, capacity, protection and inventory stay
the same. Cargo management can show hidden gear to help you check loads.

MOUSE AND KEYBOARD
Click a character, row or arrow. Hover for help. Switch tabs with Tab or
Page Up / Page Down. Drag over the model to turn or tilt. The mouse wheel
moves between four zoom levels. Middle-click resets the camera.
G    Base suit                 R    Original outfit
M    My Look                   P    Toggle bandit armor on Outfit / Armor
Enter    Save                  Esc  Cancel

XBOX CONTROLLER / STEAM INPUT
Use a layout that supplies XInput. Release the controls briefly on entry.
D-pad / left stick   Select and change options       LB / RB   Change tab
A   Select or cycle     B   Cancel     X   Base suit     Y   My Look
Click left stick   Original outfit     View   Toggle bandit armor
Right stick   Turn and tilt     LT / RT   Zoom     Click right stick   Reset
From the first row press Up once, or press Down past the last row.
Release the D-pad and press A on Save. Left and Right switch between
Cancel and Save. The Menu button is a second way to save.

PREVIEW AND LIMITS
The terminal entry and 3D preview use DS2. A separate Windows panel provides
the controls. Selecting an option may reframe the camera. Manual zoom or
rotation takes priority until you reset it. Alt+Tab pauses the editor.
Returning to a different game menu discards the draft.

In the private room, the saved character wears the base outfit. Porter
and Bandit keep their selected face and wear their masks while eating and
drinking. Fragile's shower fades to black after the close-up of the hands.
Takes without that shot fade after the faucets. Once the screen is black,
the mod asks DS2 to skip this shot. If unavailable, the scene plays
behind the overlay. Set FragileQuickShower=0 in MaskedPorter.ini to
keep the full timing and sound. Use borderless or windowed mode. Porter
and Bandit keep Sam's shower. Set FragileSwim=0 in MaskedPorter.ini and
restart the game to restore the original shower.
Your field look returns when you leave the room. Sam keeps his normal
appearance. Private room support is experimental. To restore
the original room model, set PrivateRoomSkin=0 in MaskedPorter.ini and
restart DS2.

Character changes, bandit and Fragile are experimental. Some poses and
equipment may overlap. Sam's animations and voice remain. Separate scenes
and special outfits may show Sam. If switching is delayed, a
regular suit reload can apply it, for example when leaving the private room.
If the original customization screen stays open on exit, press Esc.
Game updates or conflicting mods may cause crashes or disable the editor.

SETTINGS AND SUPPORT
Edit MaskedPorter.ini while the game is closed. Keep the defaults for
terminal access. Set AutoCamera=0 for manual framing, Gamepad=0 to turn
off XInput or ConfirmDiscard=0 to skip the unsaved changes prompt.
Enabled=0 disables the mod. Keep MaskedPorter.characters.ini for your looks.
Before reporting a problem, copy MaskedPorter.log before the next launch.
Include the game version, character, equipment and steps to reproduce it.

REMOVAL
Close DS2. Remove MaskedPorter.asi, MaskedPorter.ini and only the mod's
LocalCacheWinGame\package\masked_porter subfolder. Optionally remove the log
and %LOCALAPPDATA%\DS2MaskedPorter. Keep the loader for other mods.
