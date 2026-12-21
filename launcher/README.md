# ERA Launcher

The launcher is a native Rust application using egui, eframe and wgpu.
For an extracted release, see [Playing the game](PLAYING.md). The launcher
needs the [game build](../README.md#build) and the [Luau runtime and script
pack](../era/README.md#build-from-the-repository-root) from this branch.

## Screenshots

![ERA home screen with the Play button, profile information and 27 active scripts](screenshots/launcher.png)

| Choose a preset | Adjust scripts and load order |
| --- | --- |
| ![Vanilla, ERA, WoG and Advanced Classes presets with separate saved profiles](screenshots/presets.png) | ![Advanced Classes load order and individual options for the seven enabled scripts](screenshots/scripts.png) |

| Class points on the hero screen (W) | Commander training (E) |
| --- | --- |
| ![Dessa’s Warrior, Mage and Adventurer points and the four mastery thresholds](screenshots/class-points.png) | ![Ogre Leader commander statistics and choices for mastery, equipment and the obelisk riddle](screenshots/commander.png) |

| Market of Time in town | Creature information on right-click |
| --- | --- |
| ![The Market of Time offers a one-in-three chance to remove Basic Leadership for 1,000 gold](screenshots/time-market.png) | ![Right-clicking a neutral stack on the adventure map shows a horde of Dracoliches](screenshots/creature.png) |

| TrainerX roster (Alt+F2) | Rename a town in WoG |
| --- | --- |
| ![Eight TrainerX choices for Vey including equipment, commander and town selection](screenshots/trainer.png) | ![The WoG rename field shows Bergen as the new name for Oslo](screenshots/rename-town.png) |

The WoG test places Dracoliches near the starting town to make the right-click check repeatable.

The launcher uses the optional [Heroes Launcher theme](https://github.com/HeroesLauncher/heroeslauncher/releases/tag/1.0.5)
([© 2024 HeroesLauncher](https://github.com/HeroesLauncher/heroeslauncher/blob/63f4134d90a0b751a2fd16bf1ede383f501ac0fc/LICENSE))
and [ERA resources](../era/README.md#install-the-era-resources-with-nix).
The preset cards and script editor are specific to this launcher.

## Build and run

Use Rust 1.89 or newer and run these commands from the repository root.
On Windows, use the Rust MSVC target with its linker and the Windows SDK.
Linux needs Wine with 32-bit support and a Vulkan or OpenGL desktop.

```sh
cargo build --manifest-path launcher/Cargo.toml --release --locked
cargo run --manifest-path launcher/Cargo.toml --release --locked
```

On NixOS the [development shell](shell.nix) supplies the display libraries,
Wine and Rust. A build made inside that shell also looks up its display
libraries when started outside the shell.

```sh
nix-shell launcher/shell.nix --run 'cargo run --manifest-path launcher/Cargo.toml --release --locked'
```

The launcher can live beside `H3ERA.EXE` or stay in `launcher/target/release`.
It finds the repository's `build/src/Game` folder, common GOG and Wine
installations, and the registered Windows game. `H3ERA_GAME_DIR` and
`H3ERA_ASSETS_DIR` add absolute paths to the detected folders. On Linux
`WINEPREFIX` selects the prefix. **Installation** lets you review detected
paths, enter a location manually, or choose another Wine executable.

- **ERA build** holds `H3ERA.EXE`, `EraLuau.dll` and `era.pack`. Use a
  matching set. After rebuilding, click **Scan again**. If the saved build
  folder is gone, the launcher looks for a matching package on startup or
  rescan. It preserves existing folders, including pack-only previews.
- **Heroes III Complete** is the installed game directory containing `Data`,
  `Maps` and the media DLLs. The launcher checks the
  [required archives](../era/README.md#launcher-profiles) before Play.
- **Wine** on Linux lets you select an [800 × 600 desktop or direct
  launch](PLAYING.md#linux-display). The desktop uses
  `wine explorer /desktop=H3ERA,800x600` and the mapped Windows executable
  path. Direct launch passes one absolute Unix path to Wine or your wrapper.
- **Apply changes** saves the settings. With just the pack you can already
  inspect and edit profiles. The game requires the complete installation.

## Optional resources and themes

The launcher searches the Complete installation’s `Data` and `Mods` first,
then `resources/Mods` under [profile storage](PLAYING.md#profiles-and-saves).
Set `H3ERA_RESOURCES` to an existing absolute directory to override that
resources location, including a read-only Nix store path. An invalid
override blocks scripted games. Vanilla does not require these resources.

The launcher looks for each optional theme file independently at startup.
Use these locations in order of precedence.

1. An absolute directory in `H3ERA_THEME_DIR`.
2. The `theme` folder under profile storage.
3. The `theme` folder inside the resources directory described above.

Use the prefix `era`, `vanilla`, `wog` or `advanced` for the corresponding
preset. WoG and Advanced Classes use the ERA background when their own
background is missing, while retaining their own labels and emblems.
The built-in art and fonts fill any other gaps. For example, an ERA theme
can provide the following files.

| File | Display |
| --- | --- |
| `era-background.png` | Right-hand scene including the title, ideally 4∶3 |
| `era-title.png` | Name above the crest |
| `era-emblem.png` | Large crest above Play |
| `era-tab.png` | Small preset icon |
| `mm_texture.png` | Tiled background for presets, scripts and installation |
| `icon_mm.png`, `settings.png` | Shared Mod Manager and gear icons |
| `NotoSans-Regular.ttf`, `NotoSans-ExtraBold.ttf` | Shared topic and button fonts |

Restart the launcher after changing files. Images may be up to 4096 pixels
on each side and 24 MiB on disk. Font files may be up to 4 MiB each.

## Choose rules

**Home** shows the current profile. Use **Menu** to switch profiles or
open the preset gallery with the grid button or **Profiles**. **Saves**
opens the current save folder details. Use the arrow or Alt+I to show or
hide the information panel. It lists the script load order and game file checks and lets you
copy the save path. The gear next to **Play** opens **Installation**.

Select a preset to start a new profile or return to an existing one
with those rules. Vanilla runs without scripts. WoG and ERA select groups
of compatible scripts. Advanced Classes appears as available when the
installed pack includes `advanced_classes`. **Duplicate** copies script
settings into a separate profile with fresh saves. Edits save immediately.

Open **Mod Manager** or **Scripts** and use Ctrl+F to search names, IDs,
descriptions and settings. Search for a Luau filename or an original ERM
filename associated with that module in the [port inventory](../era/ports.tsv).
Hover over the script ID to see the filenames.
Select a row to see its settings. Scroll the right pane for longer lists
such as [Map rules](PLAYING.md#map-rules). Enabling a script adds its
dependencies first. Removing a dependency asks you to review all affected
scripts. Choose a group and clear the search to enable or disable the
whole group. The preview lists skipped conflicts and missing archives.
Current selections take priority, followed by scripts in pack order.
**Enabled** shows the actual load order. Move a script with **Earlier**
or **Later**. Dependencies stay ahead of the scripts that need them.

**Play** writes the ordered configuration in the profile directory,
sets `H3ERA_PROFILE` for the child process and starts the game in the
installation directory. The active profile's saves, log and generated maps
stay together. Renaming a profile preserves this directory. Keep the same
script settings and archives when continuing an existing game.
[Profile storage](PLAYING.md#profiles-and-saves) lists the platform paths.

### Game Enhancement Mod

Select **Game Enhancement Mod** in **Scripts**. Open **Enhancement settings**
to choose defaults and enable the scripts that use them. Press the tilde
key (~) on the adventure map to change these settings for the current
save. If you disable **Enhancement settings**, the individual scripts
run with all nine switches on.

**Town commands** opens with the tilde key in town or a right-click on the
town name. Its commands depend on enabled scripts. **Spell research** adds
a list of eligible spells. **Map, town and battle shortcuts** adds a command
to upgrade all troops. With **Advanced Classes**, visiting heroes can also
reach the Blacksmith, Enchantment and Time Market commands.

**Mana Vortex and hero sprites** lets you decide when to use a Dungeon's
Mana Vortex. For the alternate battle sprites, add `gem_hota.pac` in
`Data` or `Mods/Game Enhancement Mod/Data` or use the shared resources
folder described above. The Mana Vortex works without the archive.

### Difficulty Mod

Search for **Difficulty Mod** in **Scripts** to set these rules independently.

- **AI** defaults to Normal. Computer heroes recover some losses and
  equip artifacts. Pick a day from 1 to 511 for their first payday and
  another to raise the AI one level. A payday of 0 starts payments on day
  one. Set the day for the level increase to 0 to skip it.
- **Guards** controls neutral growth, starting stacks, combat effects and
  battle rewards. The growth cap starts at stage 2. Battle experience
  starts at 100% and can range from 10% to 200% in steps of 10%. Select
  **Apply the battle experience percentage to AI heroes** to give
  computer heroes the same rate. Random abilities need **Stack experience**.
  Neutral Commanders use the WoG archive, `hmm35wog.pac`.
- **Neutrals** sets the strength used for extra starting armies, town
  recruits and extra guards in creature banks. Its starting stat bonus
  can also apply to AI forces. This module replaces WoG neutral rules.

To override the profile for a single map, right-click **System Options**
on the adventure map. You can apply changes once per game day. Starting
armies only change at map creation. See the [Difficulty Mod notes](../era/README.md#difficulty-mod)
for the rules supported by the game.

## Verify and package

```sh
cd launcher
cargo test --locked
cargo clippy --locked --all-targets -- -D warnings
```

The tests drive egui with mouse and keyboard events in temporary installations.
They check settings, dependencies and menu layout, including checkbox spacing
at 830×560, 1024×640 and 1280×800.
After the [integration build](../era/README.md#verification-without-the-game-ui),
run `cargo test --locked -- --include-ignored` on Linux. It checks generated
profiles with the native `EraSpec` host and exercises the game profile loader
through `EraIntegration.exe --check-profile --check-media` under Wine
with synthetic Complete archives and expanded WoG creature portraits.

To assemble a local ZIP, build the release launcher for the selected
platform and run the matching command from the repository root. Packaging
reads Cargo's local dependency cache for license notices. Run the package
checks from the same directory with `python3 -m unittest discover -s launcher/tests`.

```sh
python3 launcher/bundle.py --platform linux --output build/H3ERA-Linux.zip
python3 launcher/bundle.py --platform windows --output build/H3ERA-Windows.zip
```

The built-in theme uses an [original landscape and emblems](art/) generated
for this launcher. The preset cards use the same scenes and emblems as the
Play screen. The cards use [built-in landscapes](src/art.rs) when a theme
has no scene for a preset.
The [Heroes Launcher interface](https://heroes3wog.net/how-to-install-and-setup-heroes-launcher-with-era-3-wake-of-gods/)
inspired the layout. The bundled Liberation Serif, Liberation Serif Bold
and Liberation Sans Bold fonts (2.1.5) use the
[SIL Open Font License](fonts/OFL.txt).
