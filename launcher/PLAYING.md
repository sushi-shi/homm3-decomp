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
   and **IFC20.dll**. Apply any changed paths.
3. Pick **ERA** for a first modded game or **Vanilla** for the base rules.
   **Scripts** lets you review settings and conflicts. The available
   presets depend on the included scripts and your installed files.
4. Click **Play** and start a single-player game. Multiplayer and hot seat
   disable scripts.

For **WoG**, supply **hmm35wog.pac** in `Data` or `Mods/WoG/Data` under
your Complete folder. Some scripts can also use **ERA Scripts.pac** in
`Data` or `Mods/ERA Scripts/Data`. These files come from the matching ERA
Project English 2.306 distribution. The ZIP excludes media archives,
maps and the original media DLLs.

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

## Profiles and saves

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
