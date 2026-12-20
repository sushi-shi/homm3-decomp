# Play ERA on Heroes III Complete

Use your own English Heroes III Complete 4.0 installation. Extract the
entire ZIP to a new folder and leave the launcher, game, runtime and
scripts together. Keep the original installation in place. The launcher
uses the installed archives for digital copies. Starting
**H3ERA.EXE** directly still requests the original disc.

1. On Windows, open **era-launcher.exe**. On Linux, run **./Play.sh**
   from the extracted folder. Linux needs a graphical desktop with Vulkan
   or OpenGL, a compatible glibc and Wine with 32-bit support. If your ZIP
   tool drops permissions, run `chmod +x Play.sh era-launcher` once.
   If glibc is too old for the launcher, build the launcher on your Linux
   distribution.
2. Open **Installation**. The ERA build folder contains **H3ERA.EXE**,
   **EraLuau.dll** and **era.pack**. Select your Complete folder if the
   launcher did not find it. Choose the folder containing **Data** and
   **Maps**, together with **binkw32.dll**, **smackw32.dll**, **mss32.dll**
   and **IFC20.dll**. Click **Apply changes** if you edited a setting.
3. Pick **ERA** for a first modded game or **Vanilla** for the base rules.
   **Scripts** lets you review settings and conflicts. The available
   presets depend on the included scripts and your installed files.
4. Click **Play** and start a single-player game. Multiplayer and hot seat
   disable scripts.

## Linux display

Heroes III uses 16-bit DirectDraw at 800 × 600. If the screen goes black,
a DirectDraw error appears, or your display lacks that mode, open
**Installation**, choose **800 × 600 window** and click **Apply changes**.
This runs the game on a temporary Wine desktop. It leaves Wine's display
settings alone.

New Linux installations use the window with system Wine. Older launcher
settings keep **System / fullscreen**. This option starts the game directly,
which also lets the launcher report the game's exit code. Wine Explorer
can hide that code if the game fails in the window. Check the profile log
if the desktop closes early.

Choosing a custom Wine executable selects direct launch, so a wrapper
receives only the game path. If your runner also supports Wine Explorer,
you can choose the window again before applying.

## Resources and presets

The ZIP leaves media archives, maps and original media DLLs in your
Complete installation. For the ERA artwork, fonts and expansion archives,
run `nix run .#install-era-resources` from the source checkout. The installer
places them together in the launcher's shared `resources` folder. You can
also copy that folder to another machine and set `H3ERA_RESOURCES` to its
absolute path. Restart the launcher after installing a theme.

With manually installed mods, put **hmm35wog.pac** in `Data` or
`Mods/WoG/Data` under Complete. **ERA Scripts.pac** can go in `Data`
or `Mods/ERA Scripts/Data`. The alternate battle portraits use
`Mods/Game Enhancement Mod/Data/gem_hota.pac`.

Choose **Advanced Classes** for the extended skill ranks, classes,
commander specialties and war machines. The **ERA** preset includes
Game Enhancement controls. Press the tilde key on the adventure map
for the settings used by this save, or in town for the available town
commands. Search for a module, feature or original ERM filename in
**Scripts** to customize a preset. Several rules conflict with each
other, so each preset enables a compatible subset. Existing profiles
keep their saved selections.

## Map rules

On **Scripts**, press Ctrl+F and search for **Map rules** or a setting
such as **town gates**. Enable **Map rules** and scroll the right pane
to see all 21 rules.

- **Random pair** draws two eligible rules when a new map starts. Leave
  all 21 rules unchecked to draw from the full list, or check rules to
  limit the draw. Selecting a single rule limits the draw to that one.
- **Fixed** uses the checked rules on each new map.
- **Prompt** lets you review and change the selections in the game.

Check **Announce rules at map start** to see the result. The save keeps
the chosen rules. Open the hero’s quest log to review them later.

For **Spell bans**, choose spells in the first list and the sources to
restrict in the second. **Clear list** clears only the spells. For
**Neutral town factions**, select another faction before clearing the
last one. The launcher flags combinations such as **Quick Combat prompt**
with Quick Combat notices muted under **Message settings**.

## WoG options

The **WoG** preset enables **World changes**, **WoG neutral units** and
**Army training**. Existing profiles keep their selections. Use **Duplicate**
to try other settings.

- Open **World changes** to choose which objects to replace on new maps.
  The shared **WoGify** slider scales the chance of replacing dwellings
  and banks, along with selected landmarks and chests. A rate of 100%
  uses the usual chances. Turning off WoGify leaves World changes at
  the usual rate and stops WoGify from placing landmarks and chests.
- To adjust neutral difficulty, disable **WoG neutral units** and enable
  **Difficulty Mod neutrals**. Choose a level and an optional starting
  bonus. Each point gives neutral guards +1 Attack, +1 Defense and 5%
  more health. The separate AI option extends level scaling to AI armies.
- Under **Army training**, select **Custom** and check only the values
  you want to change. The defaults match Easy. Each AI army receives
  its hero’s experience gain plus 50 at turn end. The army rate applies
  to that sum. Each AI town without a garrison hero receives 10% of the
  combined awards. Human armies receive 100% of their hero’s experience
  gain. Switching levels keeps your custom values for later.

## Single-player editors

Enable **TrainerX editor** under **Scripts**. It adds **Map tile hints**.
Choose **Start off** if you prefer to switch the hints on during play.
The base editor works with Complete alone. For companion editing, enable
**Henchmen** or **Enhanced henchmen**. To edit commanders, add
**Commanders** with the WoG archive.

| Key | On the adventure map | In battle on your turn |
| --- | --- | --- |
| F2 | Select a hero by name or number | Choose terrain with **Battlefield selector** |
| Alt+F2 | Edit the current hero | |
| F3 | Toggle the object scanner | Open battle controls |
| F6 | Open map cheats, including **Coordinates**, events and passability | |

With the scanner active, right-click a tile to choose a tool. Alt-click
a tile to use the current tool. Both **Map tile hints** and
**Battlefield selector** can run independently of the editor.

Enable **WoG cheat menu** separately. Choose **Active** to start with it on,
or **Dormant** to activate it later. Alt-click the minimap three times
and confirm to switch it on or off. With the menu active, Shift-click
the minimap to reveal the map or Ctrl+Alt-click it to hide the map.
Alt-click a hero or town on the map or in the sidebar to edit it. If the
TrainerX scanner is on, use the sidebar or switch off the scanner first.

## Profiles and saves

Start a fresh game with this build. Older saves can have an incomplete
gzip checksum or a different script format. Keep your earlier installation
and saves together if you want to continue those games.

Use **Duplicate** to try new rules with fresh saves. Each profile has
separate saves, generated maps and an **era.log**. Open
**Installation** and select **Copy profile path** to locate them.
Leave the profile settings and expansion archives in place to continue
a saved game. A vanilla profile skips the script runtime.

The launcher keeps profiles in `%LOCALAPPDATA%\H3ERA` on Windows and
`$XDG_DATA_HOME/h3era` or `~/.local/share/h3era` on Linux. For a shorter
path, set `H3ERA_HOME` to an absolute, writable folder before opening the
launcher. Choose paths the game's Windows language settings can represent.

## Release notes

This is a work in progress. Some scripts and expansion effects differ
from ERA. The launcher checks compatibility before starting a profile.
If the script API versions differ, extract the whole release together.

The project includes Luau 0.751, Lua, a modified zlib 1.1.3, the Rust
launcher and its embedded fonts. The script reference is
[ERA Project English 2.306](https://github.com/ERA-Projects/era-project-eng/tree/a7e29ec3258c34e0750dd2654514a0845c085f91).
See the **licenses** folder for the component notices.
