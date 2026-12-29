# Luau mods for Complete

> **Historical comparison only.** This guide describes the original
> 255-module port and the V1 interpreter. For the current runtime use
> [ERA Rules](README.md) and [Write a rule](AUTHORING.md). Use the archived
> revision with these instructions. At this revision comparison tools use
> `era/archive_pack.py`, `EraExports`, `EraSpec` and the separate `EraArchive`
> library. Never mix the two sets of files in a play installation.

The [porting plan](PORTING.md) separates the ERA 2.306 reference from the
Luau redesign and lists the required evidence for each.

Use a separate installation and a separate save directory. New scenarios
use the local profile, including the next map in a campaign. Version 43
saves restore the scripts, settings and WoG options of the saved map.
An oversized object pool also requires version 43. If the game was saved
with scripts off, loading it keeps them off even in a scripted profile.
Earlier saves use the current profile. Hot seat games run the selected
modules. Network games run without them.
Manual starts look for `era.cfg` beside the executable. Launcher starts
use the selected profile directory. Without a config in the active location
the game skips the DLL entirely. With a config whose scripts cannot start, the
game says so and ends; it never plays on with the rules of Complete.

The [source inventory](ports.tsv) covers all 286 upstream ERM files in
[ERA Project English 2.306](https://github.com/ERA-Projects/era-project-eng/tree/a7e29ec3258c34e0750dd2654514a0845c085f91).
The package has 255 independently selectable Luau modules. The counts
differ because the [shared libraries](libraries.md) cover common operations,
some sources supply several rules, and one campaign handler covers 58
portrait scripts. The inventory includes the upstream Git blob for each
source, the primary implementation and notes on its scope. The `ported`
status records that mapping. A module can still have behavior differences,
missing engine support or untested interactions with other modules.

This is a behavioral port to an API of the game. The game owns live
state and dialogs. Luau owns the rules. Original ERM receivers, executable
patches and third-party binary plugins are outside this interface. Some
dialogs use Complete's controls. AI choices and random draws can differ.
Replays check selected pictures and the battle log. They run with sound
disabled and can miss effects between captured frames. The native tests
also check selected animation frames and requests to play sound, including
the effect, target, order and channel. They cannot verify audible playback.

With ERA enabled, the game and the map generator use the release's
[`xoshiro128**` stream](../include/Game/era_random.h). The game takes the
low 15 bits for calls to `rand`. Inclusive ranges use the full 32-bit word
and retry an incomplete bucket. Some saved fields still combine two byte
draws. `SRand` records the seed while `srand` only resets the sequence.
The original `VR:T` receiver draws from an independent stream. Combat
effects, combat choices and battle track selection also have independent
generators. Obstacle placement temporarily uses the seeded C sequence.

The [map comparison](tests/oracle/README.md) checks independently generated
rolls, object choices and unpacked files. The gameplay comparison feeds
recorded rolls to the port so it can check what both games do with the
same input. It checks the timing of reseeds separately. Playing a recorded
battle successfully does not by itself prove the random generator.

The checks below cover selected mechanics, save/load behavior and
integration. Full campaign and graphical gameplay parity remain unverified.

## Install the ERA resources with Nix

From the repository root, run the following once for your launcher account.

```sh
nix run .#install-era-resources
```

By default this writes `resources` under `H3ERA_HOME`, or under
`$XDG_DATA_HOME/h3era` (normally `~/.local/share/h3era`). An absolute
`H3ERA_RESOURCES` overrides the entire resource path. You can also give
the destination explicitly with `nix run .#install-era-resources -- /absolute/directory`.
Repeated installs compare the managed files against their manifest.
Choose a separate directory if you have edited or added files there.

To use the immutable Nix result directly, start the Rust launcher with

```sh
export H3ERA_RESOURCES="$(nix build .#era-resource-payload --no-link --print-out-paths)"
```

The [derivations](resources.nix) pin the mod resources, the eight Heroes Chronicles campaigns
and the [1.0.5 launcher release](https://github.com/HeroesLauncher/heroeslauncher/releases/tag/1.0.5)
used for the reference interface. Nix reads the launcher's archives without
executing the installer. To build just the UI, use
`nix build .#era-launcher-theme` and set `H3ERA_THEME_DIR` to the absolute
path of the result. The resources include the upstream notices and the
font license. The result contains neither the legacy runtime nor its ERM
scripts or plugins.

Keep your Complete installation selected in the launcher. The game searches
its own `Data`, then its own `Mods`, then the new resource directory for the
WoG and ERA Scripts PACs. The other mods' data, audio, images and language
files remain organized by mod for the rules that use them. Having those
files installed does not activate the mods or their old interfaces.
Vanilla launches omit the resource environment variable. The launcher
converts selected paths to Windows drive paths for Wine.
On Windows you can copy the entire payload to `%LOCALAPPDATA%\H3ERA\resources`.

## Creature rules in WoG

The engine reads the expansion's creature and animation tables for IDs
150 through 196. It uses the expansion portraits and map attacks even
when Complete has a shorter sheet of the same name. Ammunition in the
creature table enables the initial ranged attack. Modules can change
those capabilities, including individual commanders' equipment.

Base abilities work independently of the optional balance modules.
For example, Dracoliches use the Lich death cloud, Supreme Archangels
use Archangel resurrection with two casts, and Hell Barons teleport.
Diamond Dragons have a 50% chance to blind, Hell Barons a 50% chance to
petrify and Blood Dragons a 50% chance to age a living target. Blood
Dragons also have a separate 40% chance to drain life. Lords of Thunder
always try to strike a surviving target with lightning. Spell immunity
and resistance still apply.

## Build from the repository root

Use [the game build](../README.md#build) for `H3ERA.EXE`. The game still
uses Visual C++ 6. Build the runtime separately with a C++17 compiler and
[Luau 0.751](https://github.com/luau-lang/luau/releases/tag/0.751)
at `658989e5a686c2983fc47bbf28c20a4733aef232`. Set `LUAU` to its checkout.
On Linux these commands use MinGW for 32-bit Windows.

```sh
cmake -S "$LUAU" -B build/checker -G Ninja -DLUAU_BUILD_TESTS=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build/checker --target Luau.Analyze.CLI
cmake -S era -B build/runtime -G Ninja -DLUAU_SOURCE="$LUAU" -DCMAKE_BUILD_TYPE=Release
cmake --build build/runtime --target EraExports
cmake -S era -B build/win32 -G Ninja -DLUAU_SOURCE="$LUAU" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_SYSTEM_PROCESSOR=x86 \
  -DCMAKE_C_COMPILER=i686-w64-mingw32-gcc -DCMAKE_CXX_COMPILER=i686-w64-mingw32-g++ \
  -DCMAKE_RC_COMPILER=i686-w64-mingw32-windres
cmake --build build/win32 --target EraLuau
python3 era/archive_pack.py --analyzer build/checker/luau-analyze --exports build/runtime/EraExports \
  --output build/src/Game/era.pack --profile build/src/Game/era.example
cp build/win32/EraLuau.dll build/src/Game/
```

On Nix, select matching MinGW thread headers and libraries if the compiler
wrapper does not include them. On Windows choose a 32-bit generator and use
the host's `luau-analyze.exe` and `EraExports.exe`. The latter reads the
same Luau syntax tree as the runtime. The packer looks beside the analyzer,
in `build/runtime` and on PATH. Use `--exports PATH` or `ERA_EXPORTS` for
a different location. Scripts are packaged as the exact checked source
bytes. Repackage every time a script changes.

Copy `H3ERA.EXE`, `EraLuau.dll` and `era.pack` beside the game data.
Copy `era.example` to `era.cfg` in that folder, then uncomment desired modules.
Each line names an enabled module and optionally overrides its integer
setting. Example profile with ten skills per hero and five heroes per player:

```text
wog_first_money
es_hero_limit 5
ten_skills
es_advanced_stones
quick_savings
```

For WoG units, supply the pinned mod's `hmm35wog.pac` in `Data` or
`Mods/WoG/Data`. It is opened read-only when a profile exists. The game
keeps the original base tables and campaign bitsets, and reads the added
creature rows and animation timings from the expansion. The 47 slots
from Supreme Archangel to Dracolich use WoG's tiers, traits, sounds and
sprites, including both Commander lineups. Each shipped shooter has
its own missile selection. Some abilities differ from their tooltips in
the release. For example, Sorceresses and Hell Steeds lose their target
before their extra spell can fire. See the [plugin inventory](parity/plugins.tsv)
and the [battle comparisons](tests/oracle/cases/expansion-creatures.txt).
Use the same archive with saved games that contain expansion units.
No artwork is redistributed.

The game initializes scripts by descending `--@number` (default zero),
then in profile order. An individual event can [override that order](#writing-a-module)
with a priority. The scripts named by `--@disables` are excluded before
initialization.
A duplicate or missing module stops profile loading.
See `era.log` in the working directory for diagnostics. Quick Savings
uses unmodified S and F5 on the adventure map. The English slots are the
weekday, `Quick` and the weekday followed by `_End`. These repeat weekly.
Open **New Game → Campaign → Custom Campaign** to play Heroes Chronicles.
The installer places all eight campaigns under `Mods/WoG/Maps` in its
resource directory. If your installation predates this addition, rerun
the resource installer. A campaign in the game's own `Maps` directory
takes precedence over one with the same filename in the game's
`Mods/WoG/Maps`, followed by the installed resource directory. Save
files retain only the filename, so keep the selected campaign available
when moving a save. If a campaign is missing or its number of
regions has changed, restore the original file before restarting or
advancing. The victory screen offers to save the current map without
scoring it when the campaign file cannot be used. The chooser skips
damaged headers and incomplete files. A broken copy in `Maps` still
takes precedence, so move that copy aside to see the installed chapter.

Campaigns, WoG maps and XXL maps share an eight-hero limit per player.
Heroes on the map, returning heroes and a hero generated in the starting
town all need a slot. Empty placeholders and garrisons use none. If a
player would start with a ninth hero or has no eligible hero for a
required random choice, the game returns to the menu. Check `era.log` for
the player number.

A victory saves returning heroes by hero ID. The next map can assign the
same hero to another player and uses the current profile. If you turn off
primary skill credits, experience exchange, Commanders or Advanced Classes,
the corresponding balances, Commander or extra skill ranks stay in the
campaign save. Re-enabling a rule on a later map makes that record available
to the returning hero. Advanced Classes carries only Master and Grandmaster
ranks. Machine upgrades follow the hero. Extra copies require the worn
machine to survive the scenario's inventory filter and the stockpile
rule to be active in both chapters. Per-map script memory starts empty.

WoG uses the names `Zc1.h3c` through `Zc7.h3c` for Shadow of Death
campaign saves. The release uses Complete's campaigns unless you supply
a replacement under one of those names. Keep the same replacement with
its saves.

The launcher includes `chronicles` in its modded presets. In a manual
profile, enable `chronicles` to use Tarnum's portraits. The supplied
`Mods/WoG/Data/campaigns_data.pac` contains all six pairs used across
the 58 scenarios. A manual installation can also provide the matching
`Tarnum*.pcx` files in Data. Missing portraits leave the hero unchanged.

New Game → Tutorial uses WoG's `Zutorial.tut` when you have it in
one of those three map folders. This optional file is absent from the
Nix payload. Without it, the tutorial uses Complete's `Tutorial.tut`.

## Launcher profiles

The [launcher](../launcher) starts the game in the installed asset directory.
It sets `H3ERA_PROFILE` for that process to an existing absolute Windows
directory such as `C:\Games\Profiles\Campaign`. Wine expects a Windows
drive path too. The game accepts up to 187 bytes in the system code page,
leaving room for a full save name and extension.

- A digital Complete installation supplies eight archives in `Data`.
  The game loads `H3bitmap.lod`, `H3sprite.lod`, `H3ab_bmp.lod` and
  `H3ab_spr.lod` for resources, then reads the video and sound indexes
  in `Video.vid`, `H3ab_ahd.vid`, `Heroes3.snd` and `H3ab_ahd.snd`.
  Launcher profiles use this local media directly. Manual starts still
  look for the original disc.
- A profile holds `era.cfg`, `era.log`, `HiScore.dat`, `Games\` and
  `random_maps\`. The latter two directories are created on demand. A
  vanilla profile omits `era.cfg`, so an adjacent manual config stays
  inactive. The game checks enabled scripts at startup and stops with
  a diagnostic if the runtime, pack or profile cannot load.
- Open WoG Options from the main menu or scenario selection to edit the
  profile. Press OK to update `era.cfg` and store all 1,000 option values
  in `options.dat`. The launcher compares `era.cfg` with its last copy in
  `launcher.cfg` and adopts changes made in the game. A profile containing
  only the launcher comment still enables ERA, with no scripts selected.
- The game maps all 314 table rows to 299 options. The eight pages show
  310 editable rows and one explanation of the map policy. ERA applies
  the selected scripts to every map. Setup files retain the legacy value
  of option 5, even after Restore. Use option 237 on page six to prevent
  WoGification from placing the Barbarian Lord's Axe of Ferocity and to
  block assembly. Search active controls by name, description or number.
  Check All and Clear All change checkboxes on
  the current page. Restore resets all pages to the release defaults.
  Save and Load use the original 4,000-byte WoG setup file format.
  Some checkboxes depend on others. For example, option 144 is available
  only when towns start without forts (131). Opening this window stores
  the original disabled value 2 for an unavailable checkbox. It leaves
  the corresponding script inactive.
  During play the window shows the current map's options and allows export.
  For instance, if the map has no obelisks, Obelisk Runes appears off.
  These changes to individual maps leave your next game's settings alone.
  Load a saved map to recover its selection without changing the profile.
  When scripts are missing, the game asks whether to continue without them.
- Different modded profiles may run at the same time. Vanilla and manual
  starts retain the single game limit. The game holds `playing.lock` in
  the active profile to prevent another session from replacing its
  settings. Windows and Wine remove this file on exit. If a stale lock
  remains after a power failure, verify the game has stopped before
  removing it.
- Keep `EraLuau.dll` and `era.pack` alongside `H3ERA.EXE`. Scenarios,
  data archives and mod assets are read from the game installation.
  Launcher sessions share sound, display and other game settings under
  `HKEY_CURRENT_USER\Software\H3ERA`. Missing preferences take the defaults
  shipped with ERA. Existing choices survive, including a muted volume.
  The launcher leaves the original game's settings and `heroes3.ini`
  intact. Network transfers still use the game's `Data` folder.

## Changing languages and exporting JSON

With an ERA profile active, open **Language** in the main menu or System
Options. Confirming a language reloads the JSON files, including translated
names in the game tables. The main menu also offers to restart the game.
Restart after changing costs, starting armies, creature populations or
resource names. These values are loaded at startup.

The last row of the main menu's language list is **Export translations**.
Choose original and mod ID ranges separately for each category. **Text**
includes descriptions. Turn on **Data** to include resource names and
settings. Counts follow the checkboxes. Several pictures of one map object
subtype count once. Right-click for details.

The game writes UTF-8 files under `Runtime\Exports` in the active profile,
or in the working directory for a manual start without a launcher profile.
Separate exports go to `<language>\*Text.json` and `Data\*Data.json`.
**Merge text and data** puts one file per category in
`Combined\<language>\`. Saving replaces files of the same name.

To try a translation, copy its JSON file into `Lang\<language>\` beside
the game. Use `Lang\` for settings shared across languages. Language files
take precedence over common files. Within each set, a loose file beside the
game takes precedence over files under `Mods\<mod>\Lang\`. Other mods
can replace entries from the base WoG folder, including WoG Options page
names. The Advanced Classes scripts apply their starting hero settings
when that mod is active.

### Adding a dwelling

A common language file can define a dwelling for authored and random maps.
Type `17` offers one creature and type `20` offers up to four. The released
tables use subtypes 0 through 100 for type 17 and 0 through 1 for type 20.
Choose an unused subtype up to 32767 to add one. This example uses a
picture already present in the WoG archives.

```json
{
  "RMG.objectGeneration.17.301": {
    "name": "Tower of the Order",
    "creatures": [9],
    "frame": 4,
    "density": 22,
    "properties": [
      "avblktwr.def 101111111111111111111111111111111111111111111111 010000000000000000000000000000000000000000000000 111111111 000000011 17 301 0 0"
    ]
  }
}
```

The `properties` entries use the game's `objects.txt` format. Their type and
subtype must match the key. A positive `value` or `density` adds a dwelling
with a suitable picture to the generator's choices. The game checks the
picture and its matching `.msk` file at startup. The kingdom overview
uses `frame` in the dwelling sheet, or `image` and `imageFrame` for a
separate picture. Restart after changing these fields. A translated
`RMG.objectGeneration.17.301.name` can go in the selected language folder.

### Adding a creature bank

[The Lookout](tests/oracle/banks/extra.json) adds bank 303 using the
same picture as the dwelling above. Place the file in the common
language folder. The supplied mods leave bank subtypes 22, 23 and 32
through 32767 free. For type 16, specify the picture and random map
settings as you would for a dwelling. A bank also needs guards.

- Each bank has up to four encounters, numbered 0 through 3. Give each
  encounter a percentage in `chance`. Any percentage left after the first
  three goes to the fourth.
- Each possible encounter needs matching lists of creature IDs in
  `guardians.type` and positive stack sizes in `guardians.count`. Start
  at slot zero and leave no gaps. The game splits up to three stacks
  into five for battle.
- [The sentries](tests/oracle/banks/bank-rewards.json) change the first
  bank's picture and prizes. With any Mithril option enabled (36, 149,
  170 or 171), `resources.7` sets the number of bars. The encounter can
  give up to four fixed artifacts and four distinct spells. Supply a
  spell ID or use
  `bits.schools`, `bits.levels` and `bits.flags` to draw from the map's
  available spells. The game records the draw when the bank fills.
- Put questions in `text.visit` and the empty-bank message in
  `text.plundered`. The two `%s` fields in `text.victory` stand for the
  guards and the find, in that order. Write `%%` for a percent sign.

### Sounds on the adventure map

For any object, `sound.enter` plays on a visit and `sound.loop` plays
nearby. Supply a WAV filename of up to 15 characters, including the
extension. For example, `RMG.objectGeneration.16.sound.loop` sets a
default for banks. `RMG.objectGeneration.16.303.sound.loop` overrides it
for The Lookout. An empty string silences that loop. Restart after
changing loops. Visit sounds follow the selected language immediately.

## Playing with the new rules

The optional developer menus are a switch of the game executable.
For a modded profile start `H3ERA.EXE` with `/ZVSSVETA`. Complete's
`/NWCGRAIL` applies to the vanilla profile. These switches are separate
from the WoG cheat menu and TrainerX hotkeys.

- Open **System Options** and choose **Adventure Map** to change two
  features that start enabled. With **Smooth Map Scrolling**, hold the
  right mouse button and move 26 pixels horizontally or vertically to
  drag the map. Selecting a hero or town aligns the view with the grid.
- **Save Before Battle** writes the `BATTLE!` slot when your hero starts a
  battle on your turn. Reload it to choose another move from the last
  place your hero could stand. This can put the hero back on board after
  landing. The previous slot stays intact on an enemy attack, a failed
  save or a move at sea that the game cannot undo.
- In **General**, **Background Sounds** controls the adventure map ambience
  independently of music. It starts enabled. Turn on **Different Click
  Sounds** to hear separate sounds on pressing and releasing a button.
- With **Num Lock** on, the numeric keypad enters digits and a period in
  text fields. Save Game keeps the keypad for navigating the filename.
- Windows input methods can send one or two bytes per character to the
  focused text field. The game still uses the installed fonts and counts
  each byte separately when editing.
- `wog_commanders` requires the WoG creature archive. Set 0 to hire a
  commander for 1,000 gold, 1 to start with one or 6 to also allow six
  skills. Visit an owned town or Shift-click its tavern to hire or revive.
  The button beside the hero's name opens the Commander's window.
  Drop an artifact on it to hand it over. Commanders take a separate
  battlefield hex. Use F on a Commander's turn to cast. Learning Magic
  raises both spellcasting and Magic Resistance. Scripts can set the
  two ranks independently.
  In battle the creature panel shows the Commander's level, power,
  resistance and spell. Its experience button opens the Commander
  sheet. At a creature bank, the Commander in the seventh guard slot
  supplies those skills to all defending Commander creatures.
  A campaign carries levels and equipment forward. A new recruit starts fresh. Add
  `wog_commander_class` for a class picker, `wog_commander_sanctuary`
  for resurrection and `wog_commander_witch_huts` for lessons.
  `wog_enhanced_commanders` adds faction abilities, improved spells
  and power stones. Generated stones use the standard chest graphic.
- `wog_map_rules` uses bits 0 through 20 for the 21 rules in
  [menu order](scripts/wog_map_rules.luau). Add 2097152 for a picker at
  the start of the map or 4194304 to draw up to two eligible rules from
  the selection. With none checked, that draw gives no rules. Add
  16777216 to ignore checkmarks, opening an empty picker or drawing from
  all eligible rules. Add 8388608 to announce the result. A random draw
  takes precedence over the picker. The chosen rules are saved with the map.
  Open the hero's quest log to see them. `wog_skill_text` shows skill
  and artifact descriptions for the active options. Select 1 for compact
  descriptions and 0 for regular text.
- `wog_henchmen` adds a companion taken from the hero's army. Click
  the player crest to select, replace or dismiss. Visit your own town
  to revive a fallen companion. Ctrl-right-click the stack in battle
  to inspect its training. `enhanced_henchmen` selects the enhanced
  experience curve and returns living companions on replacement. Use
  `es_battle_experience` for stack rank effects and right-click the crest
  to manage banners. With `difficulty_henchmen`, Shift-click the crest
  to edit the nine difficulty options. Save applies them to this scenario.
  Escape discards the edits.
- `wog_enhanced_artifacts` grants diplomacy bonuses, health and spell
  effects, weekly upgrades and the Forest Lord set reward. Right-click
  the worn Dead Man's Boots to switch their weekly upgrade off or on.
  `wog_artifact_boost` enables weekly gifts and trades. Right-click a
  qualifying equipped item to toggle its weekly effect, or click the
  town hall to trade a Statesman's Medal. The normal troop capacity
  still applies. `wog_commander_gear` lets heroes equip commander items
  with random primary and secondary bonuses. Reaching Expert this way
  is permanent. Items keep their assigned bonuses across reloads.
- `wog_custom_alliances` offers custom teams before the first turn.
  `wog_transfer_owner` uses Shift and left-click to transfer a town, mine,
  lighthouse, garrison, dwelling or captured mill, wheel or garden. A
  neutral recipient dismisses heroes only after you confirm their names.
  A player recipient needs a free field slot for a visitor. Garrison heroes
  and their troops stay with the town. Set the module value to 0 to skip dwellings.
  `wog_random_hero` lets a hero nobody has hired lead a wandering stack
  against a human player if a player is out of the game. This happens in
  one battle of four. Set 100 for every eligible encounter.
- `wogify` replaces ordinary map objects with WoG ones on the first day.
  Its setting scales replacement chances in percent. Rates marked
  `literal` in [the tables](scripts/wogify_passes.luau) stay fixed, such
  as 20% for Sea Chests. On generated maps the generator handles many
  replacements. Each pass skips the first object of each kind and works
  backward from the last. A successful roll picks one enabled replacement.
  If it does not fit the terrain, the old object stays. Objects without
  a template or picture stay out, and the log names them. `wog_mirror` uses
  the town-selection window, `wog_magic_mushrooms` lends Expert school
  mastery until Monday, `wog_arcane_tower` trades primary points and `wog_alms_house` helps a
  needy hero once. The stock Pyramid remains available.
- `wog_adventure_cave` offers one to four passages. The same hero may
  return to study on another day. Hermit lessons persist, while pools and
  altar powers last through the current week. The hero can sell cave
  goods at their original destinations, including books at shrines and
  mandrake roots at Witch Huts. The game places the ten battlefield
  layouts from [cave_layouts](scripts/cave_layouts.luau), skipping blocked
  or occupied hexes. Without the WoG creature archive a Wraith guards
  the ghost chamber.

- `wog_emerald_tower` improves up to twelve species per game. Its monthly
  reset and sacrifice of growth plus half growth follow the release's
  code. The wizard keeps one gem if the hero declines after admission.
  `wog_artificer` can upgrade, exchange or combine equipped items twice a
  day. The second job costs double. With Mithril Enhancements (36), the
  Artificer can also buy an item from the backpack.

- `wog_living_skull` takes artifact and spell names or numbers, including
  "scroll" for spell selection and "box" for Pandora's Box. A weekly free
  search, directions, a map reveal and delivery are separate decisions.
  The skull offers delivery even when Mithril is off. It checks the
  balance on acceptance and leaves the payment in a pile of Mithril
  where it found the item.
  `wog_fishing_well` adds fishing after a magic well's own effect.
  It remembers visited outcomes and resets them each month. Tunnels are
  available on generated maps.

- `wog_summoning_stones` moves one garrison stack or buys a full
  dwelling stock once per day. `wog_palace_of_dreams` deducts 300
  movement on entry and 100 gold per play. `wog_death_chamber`
  places the Undead King's obstacles and troops on the combat grid.
  Defeating him pays gold and, with the respective options, mithril
  and Ghosts.

- `wog_metamorphs` turns Earth Messengers into Metamorphs when the WoG
  creature archive is present. They keep their slot and experience when
  copying defeated enemies. At the end of battle, losses in every form
  count toward the surviving Metamorphs. `wog_living_scrolls` casts from the five
  miscellaneous slots only against wandering monsters. Guards at mines
  and creature banks do not qualify. Eligible scroll descriptions list
  their effect. The automatic cast costs no mana.
- `wog_creature_relationships` checks rivalries and training partners in
  each human army in the morning. `wog_cards_of_prophecy` draws a temporary
  stat adjustment per battle. With `wog_hourglass`, a human attacker
  wearing the Hourglass can ask Asmodeus to command the army. The script
  uses Orrin for this role if he is unowned and barred from recruitment,
  then tries Xeron under the same conditions. If neither qualifies, the
  Hourglass keeps its usual effect. The fallback portrait is Xeron's.
- `wog_rebalanced_factions` defaults to 7. Add 1 for creature changes,
  2 for hero specialties, blessings and starting skills and 4 for tavern
  recruits. On random maps, 4 also changes starting armies unless
  `es_balanced_army` takes over both rules. With hero changes enabled,
  right-click a hero portrait to see them. Use Ctrl-right-click when
  achievements are enabled.
- `wog_neutral_town` uses the WoG creature archive to turn Conflux into
  a neutral faction. Existing Conflux heroes change specialties and their
  recruits change. External dwellings keep the entrance, former ownership
  and walkable squares. An unavailable dwelling image keeps its original
  appearance. Without expansion creatures, Conflux stays unchanged.
- `wog_mithril` in the launcher includes Mithril Display (149). Right-click
  Kingdom Overview to see the balance. Add 1 for Mithril Enhancements (36),
  2 for piles and campfires (170) and 4 for mills and gardens (171).
  In WoG Options, enabling any of these sources checks the balance display.
  You can hide it again without losing piles, campfires or weekly rewards.
  Hiding the balance disables enhancements. Saved games keep their display
  preference. The pictures come from the WoG mod.
  With enhancements you can spend bars on buildings, borrow them from a
  bank and receive them through Estates II.
  Right-click a building entrance, or Ctrl-click any part of it, also under a
  hero. Owned towns can buy magical ground before their gate. Allied mines and
  dwellings can be upgraded. Stand beside a university, mill, wheel or monolith to enhance it.
  A shrine or Witch Hut must have been visited to reroll its offer.
  Upgraded mine income lasts seven days. Improved mills and wheels always
  pay double. The weekly delivery option lets gardens and mills give bars.
  Random piles leave the map author's messages, guards and placed bars intact.
- `wog_chest` and `wog_chest_ii` add two sets of treasure rewards.
  With `wogify` they can replace ordinary chests. Chests of these types
  remember their contents in the save.
  The first type can curse an army until its next battle. The second
  offers mine deeds, skill advances, scrolls and spell points.
- `wog_dragonmaster` changes the Dragon Utopia's forces and gold and
  suppresses guardian morale. Tiers two and three require WoG creatures
  and retain their original guards and rewards without them.

- `wog_warfare` puts Ballistics, Artillery and First Aid in one slot.
  Click the skill name to choose which icon appears. A right-click shows
  all three. `secondary_skills_scrolling` counts them once across pages.
- `wog_field_hospital` adds temporary tents, casts Cure during tent heals
  and lends spells to First Aid specialists during combat. `wog_witch_huts`
  allows learning, upgrading and forgetting a skill. `wog_estates_i` and
  `wog_estates_ii` stack. Click the Expert Estates label to select a daily
  resource when eligible. `wog_rampart_dragons` requires the expanded
  creature table. Without Enhanced Monsters, an upgraded Dragon Cliffs
  or a Hill Fort can exchange Diamond Dragons for Faerie Dragons. With
  Enhanced Monsters the reverse exchange is disabled and the two types
  have separate prices. A Hill Fort can still turn Green Dragons into
  Gold Dragons in either mode. `wog_conflux_growth` lowers weekly tier
  seven growth with a Castle.
- With `wog_dwelling_hint`, right-click allied dwellings to see stocks.
  `wog_no_free_joining` keeps free offers for compliant creatures and the
  player who placed a stack. `wog_no_cartographers` replaces map sellers
  with Covers of Darkness on new maps.

- On the adventure map `quick_savings` binds unmodified S to the weekday
  slot and F5 to Quick. Keyboard focus in chat keeps both keys for typing.
- In a single-player scenario with `easy_cheats`, open chat and enter
  `help` for the aliases. `hero`, `army` and `tile` inspect the current
  selection. `rem` recalls a command, `rep` runs it again and `mouse`
  toggles repeating inspections on map clicks. The game applies cheats
  through its usual handler and keeps its normal cheat tracking. There
  is no command to evaluate arbitrary code or read process memory.

- In combat, move a Grand Elf one hex for a follow-up action. The move
  costs no ammunition, but a follow-up attack fires just once. Press Esc
  on any creature's turn to toggle ranged Death Stare for Mighty Gorgons.
  The setting applies to all players and persists across battles. Hover
  over a target to see predicted damage and kills. An Arch Devil or Hell
  Baron stack that has lost at least one unit can sacrifice a living ally
  unless that ally was summoned.
- Monsters can offer resources after a victory or a peaceful release. Use
  the numbered choices to collect once, skip, or remember a choice. A
  right-click on the minimap restores the question. The default release
  experience follows difficulty. `es_letting_go 70` awards 70% on every
  difficulty before Learning.
- An owned external dwelling offers upgrades to creatures it sells. Its
  dialog uses the normal upgrade controls. A negotiated discount affects
  gold only. An original script bug can permanently disable upgrades for
  other creatures in the visiting army, affecting every player even if
  the visitor buys nothing.
- On meeting, two heroes with the same owner can exchange
  Scholar experience while both have movement remaining.
- Shift-click a primary skill to spend stored points. The Peons button of
  the town screen lists the troops there. Mark stacks to convert them into
  permanent daily income. Heroes must keep at least one stack.
- The Bank button of the town screen opens the office of the Leprechaun
  bank, which needs a Marketplace. It pays standard loans in seven sizes,
  loans for the next building of a kind, and emergency gold. Interest and
  payments are separate per resource. The final installment and early
  payoff both clear the daily payment. A new loan starts with its own terms
  even if an old save still contains the previous payment.
- With `wog_bank`, a click on the income figure of a town with a Marketplace
  sends resources to other players and lends some; `wog_bank 0` only sends.
  The Leprechaun bank takes the lending over when both are on.

- `es_battle_experience` enables stack ranks (WoG option 900). Setting 1,
  the module default, also enables ERA Scripts option 736. Troops earn
  experience during battle from the enemies they defeat. Use 0 for the
  released 2.306 setting. Each stack in a human player's army then learns
  from its hero's battle experience, subject to the creature's limit.
  `wog_basic_ranks` keeps only Attack, Defense, health, damage and Speed
  in the WoG rank table. `wog_seventh_experience` halves the experience
  share for tier seven and higher. Both require stack experience.

  Neutral Stack Experience (231) can enable ranks for a single battle
  even with `es_battle_experience` off. Both armies use the rank table
  from day one. After the battle the map's original setting returns.
  Adventure Cave battles begin before this option takes effect, so
  their troops use the map's usual stack experience setting.

  Right-click a creature's picture or number in its window to see the
  ranks. The enlarged window also has an experience button (E). Drop a
  Warlord's Banner onto an army slot on the hero screen. In that stack's
  rank window, right-click the banner to choose its bonus or left-click
  to return one to the hero. With `wog_banner_orders`, Ctrl-click the hero
  portrait to set, save or recall orders for all equipped banners.

- Set option 229 to Custom (`wog_ai_experience 7`) with stack experience
  enabled to choose AI army and town garrison rates, extra AI experience,
  and the human multiplier at the start of a map. Each accepts 0 through
  10,000. The launcher can supply individual starting values. The game
  remembers edited values in the profile's `wog.ini` and saves the four
  rates with the map. A changed launcher value takes precedence on the
  next map. Switching back to difficulty-based rates leaves the custom
  settings in the profile for the next time you choose Custom.

- `es_remagic` changes the spell table, including the levels of spells
  on scrolls. Its numeric data is in [remagic_data](scripts/remagic_data.luau).
  Put `ERA Scripts.pac` in Data or Mods/ERA Scripts/Data for updated names
  and descriptions. Without WoG units, the summoning spells apply the same
  hit-point budget to the original elementals. Use a new scenario to see
  the changed starting hero stats.

- `advanced_classes` uses Advanced Classes 1.11 starting armies, skills
  and class points. On the hero screen, press W for points and thresholds,
  A for skill groups or E for the bonus table. Right-click an arrow
  beside the backpack to see all artifact sets.
  Reaching a threshold unlocks higher level-up choices. Right-click a
  choice for its effects. A returning campaign hero keeps Master and
  Grandmaster ranks in secondary skills. Class choices and lessons start
  over on the new map. This profile automatically excludes conflicting
  rules listed in [the module](scripts/advanced_classes.luau), regardless
  of their position in the file. With alternative Necromancy enabled,
  click Necromancy to choose what to raise.

  Enable `wog_commanders` with that profile and install the WoG data to
  recruit Commanders. Choose a role after the Commander's first stack
  kill and a specialization at 30. A Fire Mage needs the Ancient unlocked
  to specialize. Both Commanders share a limit of four credited kills per
  battle. Secret classes stay unlocked in the save and in `WoG.ini`.
  Extra strikes resolve separately while attacker and target live. Ranged
  attacks need ammunition for each shot.

  Visit a town with your hero and right-click the Blacksmith for war
  machine upgrades or the Mage Guild for enchantments. With town demolition
  enabled, these shortcuts only work while the town still has a Village
  Hall. Right-click a machine on the hero screen to inspect it. Each shop
  allows one ultimate improvement. Skills, equipped machines and resources
  determine which purchases are available.

  Right-click a Marketplace with a visiting hero to open the Market of
  Time. **Without `gem_town`, close the window and open it again after
  changing visitors.** The first right-click selects the previous visitor
  or, on the first visit, Orrin. Inspecting the skill is free. Each 1,000
  gold attempt has a one in three chance to remove one rank.

  Right-click Kingdom Overview on the adventure map to see
  how each resource has changed since your last turn. The W screen also
  records victories as attacker and enemy heroes defeated.

  Ctrl-click an artifact on the hero screen to see its set, equipped
  pieces and primary bonuses. Each distinct equipped piece counts once.
  A combined artifact replaces the bonuses of the loose pieces. From
  level 20, a human attacker who survives a battle can find a class
  artifact at Master or Grandmaster rank in a single class. Wearing all
  four pieces of the Adventurer's Fidelity makes any class eligible for
  all three sets. Each battle the attacker survives with a full class
  set improves its effects up to the hero's level.
  Scouting can uncover treasure, spells and optional fights on an open
  land tile. A Speculum and Spyglass also prepare your army for battle.
  Grandmaster Adventurers gain troops weekly, with a cap for each tier.
  Plunder can refund a step or increase a pickup. The Statesman's Medal
  pays its wearer's owner after the attacker clears a creature bank.

  With Spell Trainer enabled, press R on the hero screen to open the spell
  list. Right-click a spell there to inspect its strength and training
  progress. Per-hero training reduces magic strength by 25%. A damage
  rank adds 1% in the pinned 2.306 script (the older readme says 3%).
  The four summoning spells share their training, as do the four elemental
  protections. Recasting a supported buff or curse removes its previous
  effect even if the new cast is weaker, shorter or resisted. A new
  campaign map resets spell training progress and spell ranks.
  Druids can carry buffs from up to three stacks into the next battle if
  the same creatures are still in those slots. Each Druid keeps a separate
  selection. The buffs last two playable rounds even after tactics.

  A specialty can grant extra casts at specific hero levels. The spellbook
  shows eligible spells for that cast and returns to normal next round.
  Master Mages get an extra cast per battle and Grandmasters get one per
  round. From the second Monday, a human taking the first turn of the
  week rolls a Week of Magic for both armies. If a computer player goes
  first, the previous week continues. Right-click **End Turn** on the
  adventure map to check the current effect. Loading a save keeps the
  result. The week promising double Spell Power from artifacts has no
  effect. In a week of Haste or Slow, the first cast of that spell by
  each side changes speed by one extra point for the rest of the battle,
  even after a dispel.

- `es_third_class` offers up to three secondary skills and awards one
  primary point directly. It takes precedence over custom primary banking.
  Right-click a choice for its description. Escape accepts the first offer.
  Its optional number sets the chance of a faction and class skill, 20
  percent by default.

- `es_mortal_heroes` replaces a defeated hero unless the last battle
  action was a retreat or surrender. Battles between computer players
  record no actions, so the previous battle can decide who returns.
  The game rebuilds the army, skills, spellbook and specialty. The portrait
  and short specialty name stay the same, but the description changes.
  A campaign reuses the first specialty roll on the next map, even if a
  ban forced a reroll.

- `es_bounty_hunting` can add a renegade starting on day eight. The
  notice reveals the area around the hero. Defeating the outlaw offers
  a choice between recruitment and a gold reward if a hero slot and the
  original map square are free. If the outlaws hold a town when a player
  starts a turn, all their bounties expire.

- `es_achievements` adds fifteen hero achievements. The Stars button of the
  hero screen opens their window. Right-click a portrait on the hero or
  exchange screen to see progress, effects and the hero's biography.
  Treasure-hunter and Collector reach their first rank after visits to
  three ordinary chests and five resource piles, respectively. Their
  bonuses apply from the next chest or pile.

- `es_nightly_scouting` plants hidden events at the start and makes one
  placement attempt per player turn from day two. The hero's square and
  four neighbors are searched first. Each Scouting level, Speculum and
  Spyglass adds four squares. A declined offer disappears. An unaffordable
  one stays. The hero screen has a button for the orders of hired Assassins
  when ERA Scripts' picture `assasins.def` is there. Without it, Shift-click
  the portrait.

### Game Enhancement Mod

- `gem_settings` uses the launcher's nine switches. During play, choose
  **GEM-Settings** under **System Options**. Right-click a switch for help.
  The individual rules also work with the default switches when the
  settings menu is disabled.
- `gem_orders` assigns Wait to all controlled stacks with Alt-W and Defend
  with Alt-D or Alt-Space. Alt-click the existing Wait and Defend buttons
  for the same orders. The settings control whether orders survive an
  opposing action and whether to skip siege machines.
- `gem_monoliths` shows known links for 1.5 seconds each on Ctrl-right-click
  and restores the original map view. The script only receives visible
  locations.
- `gem_darkness` conceals an area around each of the current player's
  Darkness Dragons at turn end. The radius defaults to two tiles. Current
  sight from heroes and towns still reveals tiles inside the circle.

- `gem_hota` loads combat sprites for each class and sex from
  `Mods/Game Enhancement Mod/Data/gem_hota.pac` when available. It also
  lets a human choose when to use a Dungeon Mana Vortex. Click the
  building to double the visiting hero's spell points, or the garrison
  hero's when no hero is visiting. A computer hero uses only its own
  town's vortex automatically.
- `gem_hints` shows known guards, a visited University's skills, Refugee
  Camp stock and Black Market inventory. Hover over the market for the
  number of offers, then right-click for prices. Camp sightings are
  tracked separately for each team and expire at the end of the week.
  The skill and combination switches add primary skill bonuses and
  ingredient lists to artifact descriptions. GEM stores the map hint
  switch but never checks it before showing object previews.
- `gem_spell_research` adds research to the standard Mage Guild scrolls.
  When the map starts, each town draws one list of spells for each guild
  level. The lists are never filled again. Click a scroll to research and
  right-click it for details. One attempt a day in each town costs 1,000
  gold and twice the spell level in each of mercury, sulfur, crystal and
  gems. The payment is final. A Tower without a Library offers the hidden
  spell first; a new Library takes its scrolls out of the lists. Spells the
  map maker put into the guild can be replaced too, although the option
  text says otherwise.
- `gem_town` opens the list of commands supplied by other scripts. With
  Advanced Classes and a visiting hero, press the tilde key in town or
  click the button beside the town name for the two war machine workshops
  and the Market of Time.
- `gem_scripts` lets you hold A and hover over a stack in town to see
  the price, then click to upgrade it. A-click a portrait to upgrade
  its row. The separate **Upgrade all troops** button asks for the combined
  price of the garrison and visiting army. Stacks that the rest of the
  money does not buy keep their form. On the adventure map, Ctrl-L opens Load Game, Alt-right-click
  shows a route estimate or the selected hero, Shift-click selects a
  different hero of yours and Alt-Shift-click asks to dismiss that hero.
  Right-click the date for local time and the battery level when available.
  Hold Alt to see the names of the objects on the map. Which kinds have
  one, and the key, stand in `gem_AdventureMapHints.ini` of the profile.
  In combat, right-click a general or the surrender button for a preview.
  Hold left Ctrl and right-click a hero's army slot to reclaim a Warlord's
  Banner. Extra copies keep the selected bonus.
  On April 1 you can opt into a shuffle of the nine town rosters. Each
  tier shuffles base creatures and upgrades separately. The new lineups
  stay with the map. Shots and spells may go astray that day.
- `gem_fixes` lets heroes meeting on the map combine or split artifacts
  from their equipment and backpacks. It verifies space for all pieces
  before changing the hero. The rule also enforces experience caps,
  checks for occupied heroes in the tavern, restores a demolished town's
  upper guild levels on random maps, and changes the Griffin Cliff campaign
  objective to require the player to own every Griffin Tower. An ally's
  towers do not count and the map must contain at least one tower.
  In combat it restores
  the correct defense after revival, applies the expansion morale and luck
  effects, and lets the AI cast Berserk against valid targets. Cheat codes
  also work with several people at one computer.
  Alt-click a hero or town in a list to swap with the first entry.
  Shift-click moves the entry to the front. The middle mouse button, or
  a click with left Shift, on an equipment slot of the hero or the exchange window shows
  the artifacts of the backpack that fit.

### Difficulty Mod

Use the launcher to choose a default for each profile. Right-click the
System Options button on the adventure map to change the settings for the
rest of that map. After "yes" the menu stays closed until the next day.
More creatures, higher tiers and double stacks change the map when
selected. Loading a save preserves the changes already made.

OK in either settings window keeps the choices while you edit the other
one. Cancel in a day prompt keeps its default of day 15 for payday or day
100 for the next level. The level cannot rise before payday. AI Compensation
in the computer settings and AI starting army in the neutral settings
control the same first-day bonus. Both start off.

- `difficulty_ai` holds the AI level, the payday, a one-step increase on
  a chosen day, losses, starting troops, spells and gear. From payday on
  each computer player collects resources and extra movement at the start
  of their turn. Heroes receive experience, mana and any selected spells
  each day, plus troops every other day or daily on Insane. The first
  local human sees notices about payday and level increases. Hell mode
  requires Legacy of the Silence, which the supplied ERA pack omits.
- `difficulty_neutrals` has four presets: more creatures, growing stats,
  stack experience and creature banks. Each may have a level of its own.
  It works together with `wog_neutral_units`. The starting troops of
  computer players use the preset for more creatures. Doubling stacks
  increases that bonus. Towns receive recruits in the highest built
  dwelling of each eligible tier.
- `difficulty_guards` includes the final hero battle experience percentage
  in ten-point steps from 10% to 200%. The AI can keep its normal rate.
  It also controls growth past 4,000 creatures, weekly upgrades, stronger
  banks, random leaders, neutral Commanders, spells and victory rewards.
  A full stack gains a tenth for each week since it reached 4,000. The
  surplus joins for a battle. If the attacker retreats, the enlarged
  stack returns to 4,000. After defeat or surrender, survivors remain up
  to that cap. Each defending stack can gain up to four of 30 abilities.
- `mix_view` controls estimates for Mixed Neutrals. For Henchmen, enable
  `difficulty_henchmen` and Shift-click the hero crest.

### Mixed Neutrals

Enable `mixed_neutrals` before starting a map. On the first day each stack
gets two to four kinds of troops from its own or an allied town, up to one
level weaker or stronger. The setting selects the number of stacks in a
battle: the old rules without a preset (0), few (1), balanced (2), many (3)
or custom weights (4, default). The shipped custom weights are
10/15/20/20/15/10/10 for one through seven stacks. The creature on the map
keeps its type, and the game saves the shares of the troops. Only a person
who attacks meets the mixed army; computer players fight the usual stack.
In a mixed battle troops of several towns and undead lose no morale and get
one point more. Each stack starts with the first stack's exact experience
points and immediately gains the rank and abilities of its own creature type.
After a lost battle the stack shrinks by the fight value it lost. A right-click
shows the mixed army with estimates. Optional `mix_view` shows the exact
mixed army at setting 2. Settings 0 and 1 show an estimate or the exact
size of the original stack at the human player's scale. The Difficulty
Mod's own popup uses its configured scale.

For the custom preset edit `Mods/Mixed Neutrals/Lang/mixed neutrals stack count.json`
before starting the map. Under `mix.stackCount`, set `chance1` through
`chance7` to weights from 0 to 1000000. A creature may override any one
field. For example, `"mon0": {"enabled": "0"}` inside `stackCount` keeps
the old rules for Pikemen. A zero total also keeps the old rules.

To change the scales, aggression, allies or spread, edit
[mix_constants.luau](scripts/mix_constants.luau) and rebuild the pack. A
custom `rules[unit]` entry can specify weighted alternatives, slot types,
power shares, copies and level limits. Use `rules[-1]` as a fallback. The
game uses its installed creature roster through ID 196. Other modules can
adjust the resulting `MixSeed`, `MixMood`, `MixArmy`, `MixView` and
`MixResult` events.

### Human AI

Enable `human_ai` to rank heroes and plan the AI turn. Its default setting
3 preserves hand-made scenarios (bit 0): troop transfers and equipment
changes and hero replacement stay off there. Bit 1 lets each computer
replace weak starting heroes on day one. A replacement must be available
to that player, come from the same faction and have a specialty rated at
least 100%. Boats, garrisons and heroes offered in taverns stay in place.
The supporting rules are independently selectable.

* `ai_hiring` sets how many heroes the free daily draft fills up to (0
  through 8). A better hero is taken at any number, then the weakest leaves.
* `ai_handicaps` picks mana recovery (0 off, 1 after neutral fights and
  at turn end, 2 after neutral fights). Other defaults live in `ai_settings`.
* `ai_behavior` sets the percent of eligible losses recovered after quick
  combat and enables skill selection, trading and troop conversion.
* `ai_troops` joins identical troops in mode 0. Mode 1 also upgrades basic
  troops for free. Mode 2 charges the difference for the creatures promoted.
  Add 4 to allow visible transfers. Donors retain one creature from each
  low-tier stack. A town in danger keeps its guards for a week. A qualifying
  hero's visit during that week restarts the seven days.
* `ai_artifacts` scores equipment and assembles combinations using the
  active recipes and actual free slots. It replaces the equipment option of
  Difficulty Mod.

For the original configuration, put `AMER_HumanAI.ini` beside the profile's
`era.cfg`. The game reads the 22 keys in `[Settings]` when a scenario opens,
including on load. A key overrides the setting of an enabled module.
Missing keys keep the profile choice or the shipped default. An invalid
value also leaves that choice in place and adds a message to `era.log`.
The INI cannot activate a module the profile leaves off.

`AIRadius` sets the AI search distance in movement points. Human AI defaults
to 32,000 and accepts zero. The game saves that distance, so editing or
removing the INI affects the next new game. Older saves without a distance
use the current configuration. With `gem_fixes`, values through 4,096 rise
to 32,000. Option 792 (`es_hostile_ai`) takes precedence and sets 64,000.

Each game starts at 32,000 unless its own scripts set a distance. This
also applies to older saves in which `gem_fixes` alone inherited a
previous game's distance.

For example, with `ai_handicaps` on, `Handicap_Gold=2000` grants 2,000 gold
per computer turn. `Handicap_Resources=1` adds two wood, two ore and one
of each rare resource. With `ai_behavior` on, `RecoverLosses=150` increases
the normal recovery by half, up to the number of creatures actually lost.

`Handicap_NeutralGrowth=25` with `ai_handicaps` adds a quarter of normal
weekly growth to wandering stacks on the first living human's Monday.
Growth starts in week two for lower tiers and later for higher tiers.
Fractions round down. From week five the minimum is one creature per
stack for any positive setting. Each stack stops at 4,000.

The `Handicap_TownPortal` and `Handicap_Fly` settings give AI heroes the
respective spells at each level from that threshold onward. Both default
to -1, which disables the grants. During the `lessons` phase of `HeroLevel`,
the AI receives the spells before comparing skill choices. During `learned`,
it can replace a skill at the same mastery on either of its top two heroes.

The Difficulty Mod schedules daily aid through `Turn`. Its `TurnActor`
handler sees each eligible hero or town in order. Experience comes before
the mana and spell grants so a level gained that morning can affect them.
The first player starts these passes once per day. Each computer player
receives movement and income on its own turn.

### Windows

The windows of the mods come from their own templates, the `.txt` files in the
`.pac` archives, and use the pictures there. [era_window.cpp](../src/Game/era_window.cpp)
draws a template; a script answers its clicks with `onWindow` and the helpers of
[window.luau](scripts/window.luau), or a `WindowDriver` in C++ does where only the
game knows the values. The boxes that ERM opens with `IF` (pictures to choose
from, round buttons, check boxes, a line of text) are in the same file, for
scripts through [box.luau](scripts/box.luau). `{~>file.def:0:3}` in a text draws a
picture in the line. A picture, a template or a sound that is not installed is
named in `era.log`.

### Maps

Maps of 180, 216 and 252 squares and maps of WoG's editor (version 51, also
the random maps that ERA 2.306 saves) open like the game's own. The scenario
window has buttons for these sizes, in the list and for random maps. Protected
maps open too. Maps of Horn of the Abyss are not listed. Some maps bring
scripts in ERM of their own. The port has no interpreter for ERM: such a map
says so in its description, and the game asks before it starts.
A map can have more than 64 boats, 400 events and Pandora's Boxes and 48 seer
huts and obelisks. Games with scripts, or with more than 255 boats, mines, signs
or garrisons, are saved as version 43, which older builds of the port and
Complete do not open.
The Emissaries of War, Peace, Mana and Lore give their hero a point of a primary
skill and 1 to 3 more on each Monday, until they leave the army.
Random maps are made with WoG's templates and obstacles. The generator places
the objects of the WoG scripts that are on, WoG's creature banks, and three
places of Horn of the Abyss: warehouses, which fill up each week, the Colosseum
of the Magi and the Gazebo. The map-start script skips the first eleven
replacement passes on generated maps and still handles later objects.
"Generation Settings" says for each kind of object whether it may stand on a
random map, how many, and its value and density. The choices are in
`RMG_CustomizeObjectsProperties.ini` of the profile.
See [map generation in Luau](generation.md) for a working Arena rule,
profile selection and persistence. The [map reference](parity/maps.md)
records the original behavior.

### Reference differences

Right-click a recruit in the tavern to see the hero while the button
is held. The original script for a persistent preview ships with the
header `ZV SE2`. Its start and click handlers never run in 2.306. Choose
`es_tavern_preview` separately for a window that stays open after
release and prevents changes to a recruit's equipment and army.

The original 2.306 script often makes more specific choices than its
tooltip. Balanced Starting Army starts with 4,000 fight value before
machines. Its shared startup rule selects maps in `random_maps` and
leaves authored and campaign armies unchanged. The Halfling
script comments out the test for incapacitation. This port follows those
two rules. The map stores each wandering stack in twelve bits.
Reapplying Easy difficulty to a single Blood Dragon can leave zero
creatures when the random adjustment is −4.

Size-limited Cities caps population
at three weeks of growth, including fort and horde bonuses. With Peons
active, a computer player's excess recruits become permanent workers in
that town. The Economy skill shows those wages in its daily bonus. A released stack grants the stated experience even if
the releasing hero already commands that creature.

Achievement rewards follow the script thresholds and the active hero's
own rank. The Witcher affects enemies, the Slayer cancels the attack
including its approach, and the siege bonus grants one extra catapult
action per round. Quick AI simulation can award ranks, but uses the
game's aggregate combat model for the battle itself.

Nightly Scouting uses the original dialogs. Instructors require stack
experience. A typo at line 493 of the released script leaves the training
question blank. The reference port shows the same ERM error first.
Choosing Yes records the faulty command, player, hero, stack, price and
movement in the profile's `WOGERMLOG.TXT`. The port has no ERM variable
table to dump.

The reference port preserves the ghost's reward quirks. Computer heroes
gain half their current mana. Human heroes pay the stated cost and always
receive one ore among the rewards. The rescue dialog displays gold for
each survivor, but the rescuing player receives only one creature's share.
When the entire group survives, the player may recruit it instead.
Testing battle animations still requires an installation with the game's
assets.

Starting a Tyrant game adds an AI only if there is both a free computer
seat and a neutral town. Captured garrisons keep their troops. Hidden
Enemies takes the last defeated color, even one previously played by a
human, and looks for open ground below a town. Its 128 days without a town
become −128 in the signed countdown. Only positive values decrease, so
the invader can survive indefinitely. The first unused alliance normally
groups subsequent invaders together.
The darkness object protects a hero for two calendar days, once per site
per week. Darkness Dragons use the same Visions query as Rogues.
Skeleton guards use the ordinary battle screen and reinforcement calls.
The transformed sites retain their object index and trigger square.

With Sacrifice enabled, Ctrl-click a worn artifact or backpack slot from
the hero or exchange screen. A banner adds movement on the following
mornings. The randomizer uses the 2.306 INI defaults. Set its profile
number to 0, 1, 2 or 3 to choose the starting skill rule. Other rates are
at the top of [the module](scripts/es_randomizer.luau). Restrictions use
the WoG visit table for both people and computers. No Followers prevents
wandering troops from joining the hero, including paid offers. They may
still fight or flee. An equipment curse reserves a free slot if possible.
When the curse has to seal a worn artifact, the hero loses its bonuses
until the seal expires. Renewing a seal leaves the item and slot alone.
The item returns to a compatible slot or, if needed, the backpack.
Random growth is drawn once, paired by dwelling and saved per creature.

Dragon Towns offers a Castle and third-level Mage Guild to a human hero
after clearing or revisiting a Dragon Utopia. It checks the castle's
blocking mask and at least one open approach from the south. The native
town initializer handles ownership, buildings, spells and garrison.
The new town uses its faction's normal castle appearance. On free squares,
a stump and a log fill the corners of the old Utopia when their object
templates are available.

Stacks can keep earning experience after rank ten. The reserve counts
toward their experience limit and gives no further bonuses. In a battle
with a human player, option 736 checks both the acting stack and its
target after a melee attack, shot or creature spell. Instant AI battles
have no attack events. A town garrison keeps the experience of each
surviving stack in its own slot. A neutral stack can earn ranks under
a guest leader without training that hero's own army. Replaying a battle
restores the experience from before the first attempt.

WoG's `crexpbon.txt` supplies stat bonuses, shots, spell charges,
retaliations and special abilities. The combat rules use those rows for
effects such as damage blocking, armor penetration, regeneration, spell
resistance, automatic spells and summons. Death Blow uses the displayed
chance at the current rank. Post-attack spells marked `c` can affect the
surviving target of a strike, as can Sorceress shots and Hell Steed
attacks. A Behemoth uses the stronger of its claws and any earned armor
penetration. Without the table, the game uses interpolated tier bonuses
and 5% health per rank.

A split leaves banners with the donor until the whole stack moves.
The split window keeps the receiving stack's order. A direct drop onto a
matching stack uses the incoming order. A stack can carry four banners.
A voluntary transfer that would discard a banner leaves both armies
unchanged. With `wog_banner_orders`, Ctrl-right-click returns one banner.
One click returns a single copy even with `gem_scripts` enabled. Only
a hero can take a banner from their own troops. A full backpack leaves
all copies equipped.

Headless checks compare selected gameplay outcomes, thresholds and displayed
text. The [reference replay](tests/reference/README.md) includes scalar
observations recorded by the original ERM runtime. UI layout, animations,
sounds and the global order of random draws can still differ.

## Writing a module

[Add a standalone rule](ARCHIVE_AUTHORING.md) to a duplicate profile using a
separate source folder and `python3 era/archive_pack.py --add DIR`. The example
changes Learning Stone rewards and includes checks for errors, edits and
removal. [Weekly muster](ARCHIVE_AUTHORING.md#add-a-paid-weekly-action) teaches
ordered turn actions, payment, troop growth and [private storage](module-memory.md).
[March reserve](ARCHIVE_AUTHORING.md#add-a-screen-control-and-a-route-warning) adds
an Options row and warns about low movement on the route report.
[Hero skills and levels](hero-progression.md) shows how to label a skill,
handle a paid command and offer rewards during a level-up.

`onScenario` sets rules before starting or restoring each map. In a campaign
`campaign` is the leaf filename, `campaignId` is the game's ordinal (0 to 19,
or 20 for custom campaigns) and `scenario` starts at 1. Outside campaigns
the filename is empty, the ID is -1 and the scenario number is 0. `loading`
distinguishes a restore from a new chapter. `generated` is always false in
a campaign, even if the last single scenario came from the generator.

`expanded` tells a rule whether the WoG creatures are available. The combat
module sets the default auras at priority 1000. Rules such as `gem_fixes`
can then edit `result.classic.auras[0]` through `[7]`. Each row names a
creature (`unit`), a `kind` such as `morale` or `enemyLuck` and an `amount`
from 1 to 5. Zero leaves a row unused. Set `result.classic.replaceOmens`
when these auras also cover the original start-of-combat bonuses.

`onWorldReady` runs after starting or loading a map. `onBattleSetup`
runs with the armies in place. Declare buttons in `onScreenControls` and
provide contextual help in `onScreenHint`. Both are read-only queries.
Each `onScreenCommand` listener receives the logical key, target role,
zero-based slot and held modifiers for one gesture. A button belongs to
its declaring module and window. A nested window cannot invoke the parent's
control. Ordinary keys and clicks follow priority order. Leave `action`
as `"none"` to pass, set it to `"consume"` to stop native handling, or
request one operation. For example, the town menu uses `action = "panel"`
and `panel = "townMenu"` for both a keyboard shortcut and a button release.
See [gem_town.luau](scripts/gem_town.luau) for the declaration, activation
and right-click help. If a command needs a reply, set `action = "prompt"`
and fill `prompt.kind` and `prompt.text`. The game calls the same listener
with `step` increased and the answer in `reply`. A changed map, player or
window cancels the command. See the dismissal question in
[gem_scripts.luau](scripts/gem_scripts.luau). Constants for game IDs live
in `ids.luau` and `game_ids.luau`.

See [the framework and WoG library migration guide](libraries.md) for
operation mappings and examples. `framework.luau` includes the release's number and creature-count
formatters, bit fields, deterministic seed and draw functions and collection
helpers. The caller owns the seed. For example, `seed, result = f.draw(seed,
1, 6)` returns a new seed and one roll from 1 to 6. Use Luau tables,
`table.move`, `table.clone`, closures and typed records for the old variable,
array and pointer APIs. Packages, profiles, assignments and save records
belong to the game host. Scripts have no file-management, code-patching,
native-call or unrestricted process-memory access.

Start a module with `--!strict` and finish with one literal table of
handlers. See [First Money](scripts/wog_first_money.luau) and
[Advanced Stones](scripts/es_advanced_stones.luau). Each event name may
appear once. Computed keys, duplicate keys and earlier returns from the
module are rejected. A conditional handler can evaluate to `nil` to skip
that subscription. Use a second-line `--@library` marker for a library
and import it with `require("./name")`.

```luau
--!strict
--@setting 50
--@range 0 1000
--@option -
local api = require("./api")
local stone = require("./ids").object.learningStone

local function award(event: api.AdventureQuery, result: api.AdventureQueryResult, setting: number)
    local visit = event.offer.visit
    if event.purpose ~= "experience" or visit.object ~= stone or event.offer.used then return end
    local bonus = setting * math.max(0, visit.level - 1)
    result.value = math.min(10000000, result.value + bonus)
end

return { onAdventureQuery = api.at(20, award) }
```

The game asks `onAdventureQuery` for several kinds of information. Here
the handler adds to `result.value` only for Learning Stone experience.
The optional `--@range` line gives the launcher, packer and game the
same inclusive limits. Here, 50 is the default and 0 through 1,000 are
valid settings for the profile and for a saved game.

The game passes a read-only snapshot, a result and the current integer
setting. A two-argument handler can ignore the setting. Game IDs start at
zero. Arrays expose their full fixed range. `api.profile` lists the initial
settings after exclusions and stays frozen when a player changes a setting.
Check `api.profile.name ~= nil` for membership. Zero is an enabled setting.

Higher signed 32-bit priorities run first for that event. A plain handler
has priority zero. Ties use descending `--@number` (default zero) and then
profile line order. Engine rules marked `--@builtin` follow profile listeners
at equal priority, in [schema order](schema.py). These rules run even in
an empty ERA profile. The launcher, saves and `api.profile` contain only
selectable modules. No rules run in a vanilla or network game.

See `Handlers` in the [generated SDK](scripts/api.luau) for every event.
Most events pass the accumulated result to the next handler. For events
marked `Action`, the game takes a fresh snapshot for each listener, checks
the entire request against live state and applies it before the next
listener. The VM returns before any dialog or fight. A `Query` can describe
a hint or AI value. Neither random stream is available during a query,
even through an imported library. Keep query code free of side effects on
private variables too.

The first 2,048 bytes of each selectable module describe its WoG options
with `--@option` and, where needed, `--@without`. For example, option 900
enables stack experience and option 736 supplies its setting, so the module
declares `--@option 736=setting 900` and `--@without 900=0`. A script with
no number still travels with the save. `--@script N` places a newly enabled
script in the order of the original files without reordering other lines
of a manual profile. `--@number N` also orders module initialization.
An event priority changes neither initialization order nor saved selections.
See [options.py](options.py) for the other forms. After a change, run
`python3 era/options.py --tsv` to update the reference comparisons.

[schema.py](schema.py) generates the [SDK](scripts/api.luau), game records,
VM field descriptions and schema ID. Refresh the checked-in SDK with
`python3 era/schema.py build/era --sdk` after changing the schema, then
rebuild both targets and the package. Keep new input and output types
specific to the event. The VM has no game pointers, filesystem or
arbitrary code loader. The game validates authority and commits changes.
Each listener starts with a private copy of its initial result. The host
keeps the result only when the handler returns and every field is valid.
For example, the reference kept a one-gold edit made before an error,
so the next 12,000 gold award produced 12,001. In the Luau edition the
same input gives 12,000. See the `unfinished` case in [EraSpec](tests/spec.cpp).
Later subscribers still run, and the failed one remains registered for
the next event. A discarded result does not undo draws or changes to
private script variables. `era.log` gets every failure, and the first one of each module
and event in a scenario also opens a window as soon as a person is on the
adventure map. Each enabled module
has its own VM and imports. Keep simulation state in game objects since
VM locals are recreated on load. The native save adapter also provides
stable indexed fields for per-tile and per-entity data. It writes a sorted,
versioned trailer after the recorded events when at least one field is set.
A stock save begins with an empty set of fields. The standard library is restricted and
VM allocations are capped at 8 MiB per module and 128 MiB per profile.
CMake compiles a private copy of Luau 0.751's allocator with 2 and 4 KiB
pages to keep small modules isolated within that budget. Each handler
also has an interrupt budget. Compiler and native function
costs are outside the interrupt budget. Only run trusted local sources.

The active ERA profile uses the release's four-word generator for game
choices, script ranges and random maps. The 15-bit calls used by the map
generator take the low bits of each word. Script ranges can use all
32 bits. Equal endpoints cost no roll. A separate stream serves
`api.drawApart`. Reseeding the game leaves that stream alone. Placing
obstacles temporarily uses the original C sequence so the battlefield
layout is independent of intervening spell or creature choices. The
unmodified profile and network games retain Complete's generator.

### Map setup

Pair `onMapSite` with an `onMapScan` selection. The
[selection helper](scripts/site_scan.luau) accepts a stage and one to
four object kinds. Selection is a query and takes no random draws.
The game visits each selected entrance in level, row and column order.
Listeners run by `onMapSite` priority at each entrance. The first valid
action claims it. A rejected action leaves the original values available to
the next listener.

| Stage | When it runs | Available work |
| --- | --- | --- |
| `seed` | Before obelisks get visit numbers | Assign an allowed rune |
| `replace` | Before WoGification | Replace a landmark, improve a chest, or set dwelling and Dragon Utopia troops |
| `convert` | Between monster loot rolls on the next pass | Replace an obelisk with a Scholar |
| `stock` | After the kingdom is set up | Choose an artifact class for each corpse |
| `settle` | After town conversions, in generator order | Add residents to unchanged dwellings |

The response starts with the site's current `recruits`, `guards` and
`loot` where applicable. Use unit -1 and count zero for an empty slot.
The game checks the whole group before applying it. Dwelling stock fits
a signed 16-bit count. See [Upgraded Dwellings](scripts/wog_upgraded_dwellings.luau)
and [Neutral Neighborhood](scripts/es_neutral_neighborhood.luau) for
different stages of the same dwelling.

### Adventure visits

Use `api.at(priority, handler)` to subscribe. A higher number runs first.
The game supplies the visiting hero, owner wallet, army, day, object,
coordinates and origin. An adjacent encounter and a visit inside another
visit have distinct origins. Each listener gets a fresh snapshot. Entry,
use and end handlers also receive their module's sixteen saved integers for
this hero.

* `onAdventureEnter` can adjust a wallet, refuse entry or request an
  encounter. For a fight supply a unit and a positive count. The declared
  reward goes to the surviving visitor. To offer an optional sale, set
  `ask`, `text`, the cargo `item` and `cargo` count, and the wallet
  change in `payment`. Declining leaves the cargo in the hero's pack
  and lets the remaining entry handlers and the ordinary visit continue.
  For computer players, decide in the handler whether to request the
  trade and leave `ask` clear.
* `onAdventureQuote` prices the visit before any offer. For a guarded
  resource pile this happens once the guards have been cleared. Read
  `goods.quantity` and return an `increase` in the same units. A chest
  unit is 500 gold, a pile unit is 100 gold or one other resource. The
  next listener sees the capped result. Use `atPickup` for a bonus that
  should be added after all other increases. A `refund` can return up to
  the movement spent on the last step. A chest or pile awards these
  changes only when its offer succeeds. The game applies changes to fires,
  banks and movement on approach.
* `onAdventureUse` may pass to another listener, let the game run its
  normal visit, refuse, give an immediate reward, ask for confirmation or
  offer pictures. Use `choose` for an optional choice and `select` for two
  alternatives with no cancel button. Put each alternative and all of its changes in one
  option. Give it a unique ID between 1 and 255. Set `pick` to an ID for
  the computer or zero to decline. The first claimed offer ends selection
  even if the player cancels. Set `proceed` on a two-way monolith
  option to use the original exit selection once the toll clears. The
  visit's `week` counts from week one of the first month.
  For a Scholar, read the offered subject from `offer.lesson`. Set `see`
  to remember the subject even when the visitor declines. Select the
  matching primary increase, `promote` for the offered secondary skill,
  or `teach = "first"` for a spell. Use `mark = "lesson"` to remove the
  Scholar only if the chosen lesson and payment both succeed.
  At a Witch Hut, `promote` advances the offered secondary skill. An
  accepted Basic lesson can request one more offer with `again`. For a
  confirmation, a second option makes an explicit No a separate choice.
  The witch uses `forgetSkill` there. When `companion.active` is set,
  the offer belongs to the living Commander. Set `training` to `rank` or
  `ability` and choose the zero-based `trait`. Each pupil can decline
  independently.
* `onAdventureEnd` receives the original site, whether it is still there,
  the outcome, selected ID and fresh hero state. Read `arrived` to skip
  actions blocked during entry. `collected` distinguishes a pickup from
  a declined offer, and `progress` compares the original and current
  school flags, spell, skill, bank stock and mine ownership. A rematch
  allows a fresh snapshot after combat if the hero survives on the same
  map with the same owner. Replacing the map or loading a save invalidates
  all such visits. A refusal reaches this phase once.
  Each visit owns its own `encounter`. Its `outcome` records `defeated`,
  `recruited` or `fled` when the game resolves a monster stack. A refusal
  leaves it `pending`. A dismissed recruit still counts as recruited.
  Request `gift` to give the stack's saved artifact. For a paid search,
  fill `change.payment.change` and set `search.cost` in movement points.
  Use `search.mode` of `take` or `skip` for an automatic decision. A human
  can also see `ask` with a prompt and four options. Each option gives a
  label, an `accept` flag and a saved preference. Declining can save the
  preference without paying the cost or receiving the reward.
* `onAdventureQuery` can supply the computer's value or a replacement hint
  for a shrine, Spell Market, Colosseum or Gazebo. A Scholar popup may
  include a `picture` and has no selected hero. Set `handled` to accept
  the result. Queries cannot draw random numbers or award anything. Keep
  their helper functions free of side effects.
  A Learning Stone asks for `experience` before the Learning bonus.
  For this purpose, each listener reads the previous `value`, starting at
  1,000. Set `value` to an amount from zero through 10,000,000. The game
  ignores invalid amounts and continues to the next listener. The same
  calculation supplies the AI and a Sorcery preview.
  For `access`, set `handled` and return `blocked` to decide whether
  a hero can enter. A refusal may supply a custom `hint`. This query runs
  only for a hero with a visit curse or a haunted town. Curse checks use
  `access.fates[22..62]` and the object's type, subtype and coordinates.
  Each AI search reads the hero's curses once. The visit checks them
  again before the guards. Haunted towns use `access.owner`, `garrison`, `destroyed`,
  `destroyer` and `duration` for both passability and entry. Read the
  approaching player from `offer.visit.wallet.player`. Map checks have
  no hero, so `offer.visit.hero` is -1. Entry checks follow the visit's
  startup actions.

For example, this subscriber can replace a Gazebo's usual offer. Both
people and computers have to be able to afford the full price.

```luau
--!strict
local api = require("./api")

local function use(e: api.AdventureUse, r: api.AdventureUseResult)
    local site = e.offer.visit
    if site.object ~= 144 or site.subtype ~= 6 then return end
    if e.offer.used or site.wallet.resources[6] < 500 then
        r.mode, r.text = "refuse", "No lesson today."
        return
    end
    r.mode, r.text, r.pick = "confirm", "Pay 500 gold for 1000 experience?", 17
    local option = r.options[0]
    option.id = 17
    option.change.payment.change[6] = -500
    option.change.experience, option.change.mark = 1000, "used"
end

return {onAdventureUse = api.at(10, use)}
```

The host rechecks ownership, the site, funds, troop slots and any spell
shelves after the answer. It applies the chosen option together with its
memory changes before a level-up can start another dialog. An offer can
refer to the first or second spell in the snapshot. Buying the second
spell removes it even when filtering left just one button. See
[`adventure_spells.luau`](scripts/adventure_spells.luau) for sharing the
same eligibility rules with the AI, including the level 15 requirement of
a named Shrine of Magic Gesture.

The two WoG chest types use the same options. A cache holds the rolls
saved when the map was made. A choice marked `cache` can upgrade one
stack, award the stored artifacts, advance a skill, claim the offered
mine or give a scroll. Set `denied` on an option to explain why it
cannot be taken, leaving other choices open. Failed grants leave the
saved contents in place. The game removes the chest before opening any
level-up dialog.

For a chain of questions, purchases or battles, see
[Writing a landmark visit](landmarks.md). It covers ownership of a claimed
offer, stable choices, computer decisions and exact inventory slots.

## Verification without the game UI

```sh
cmake -S era -B build/runtime -G Ninja -DLUAU_SOURCE="$LUAU" -DCMAKE_BUILD_TYPE=Release
cmake --build build/runtime --target EraSpec
python3 era/tests/pack_contracts.py --analyzer build/checker/luau-analyze --exports build/runtime/EraExports
# One script that does not load switches off all of them. This opens each alone,
# the presets and all together.
python3 era/tests/load.py build/runtime/libEraLuau.so build/src/Game/era.pack
python3 era/tests/check.py build/runtime/EraSpec build/src/Game/era.pack
python3 era/tests/replay.py
python3 era/tests/replay.py --wog
python3 era/tests/interactions.py --seed 2306
python3 era/tests/properties.py build/runtime/libEraLuau.so build/src/Game/era.pack \
  "$ERA_2306" --cases 1024 --seed 2306
cmake --build build --target EraIntegration
cp build/src/Game/EraLuau.dll build/src/Game/era.pack build/integration/
cp era/tests/core.cfg build/integration/era.cfg
# Stage the installed game's statistics, English text and both sprite archives
python3 era/tests/traits.py "$H3_DATA/H3bitmap.lod" build/integration/Tables
# Optionally put the WoG archive in build/integration/Tables as well.
(cd build/integration && wine EraIntegration.exe)
python3 era/tests/deadtest.py  # after each build to be frozen: reads that Visual C++ 6 compiled wrongly
```

Start with `replay.py` for a fast comparison against recorded ERM results.
It uses only the native library and the script pack. Add `--group artillery`
to focus on a single rule. The [recording guide](tests/reference/README.md)
covers 9,223 cases in 25 groups from 14 upstream files, including shared
helpers. Use `--wog` to replay the 4,861 applicable cases with the entire
launcher preset loaded. For example, Living Scrolls uses ERM's left-to-right
arithmetic for spell selection, retries Earthquake against neutrals and
draws an index in the actual set of legal battlefield hexes.

[The WoG cases](tests/wog.h) run with the [launcher preset](tests/wog.cfg). The launcher catalog test
checks the order and settings against this file. The native tests inspect
the actual dialog data before display, step through a Market of Time
purchase, enter and leave nested cave battles, and check effects on real
combat stacks. The same recordings check companion progression, weekly
bonuses and their removal, Scholar eligibility, Eagle Eye counterspells,
First Aid casualties and which spell actually lands in quick combat.
A map with eight objects per row checks placement, preserved
entrances and the next random draw across 32 seeds. The engine coverage
column combines these checks with the other temporary profiles.

[Interaction checks](tests/interactions.py) vary the active scripts, settings,
combat slots and map objects. The default 64 profiles cover every allowed
on/off pairing among the 45 WoG scripts. The suite also tries enhanced
commanders and the second chest script. Reproduce a failure with the same
`--seed`, `--cases` (profiles) and `--rounds` (scenarios per profile).
Add `--release "$ERA_2306"` to sample inputs from the generated tests below.
It checks that disabled listeners leave the initial results intact and
that reversing independent modules and event order preserves results.
`--engine-log FILE` additionally requires a matching native trace in which
every preset handler changed an output. Pair coverage does not exercise
all possible multi-script combinations or every numerical setting.

The separate `properties.py` suite needs `ERA_2306`, a checkout of the pinned
project with its scripts, language and configuration files intact. It verifies
source blob IDs and compares generated inputs with source constants and
independently written Python expectations. These checks complement the
recorded reference cases and cover a wider range of inputs. The
[event cases](tests/event_cases.py) include disabled options, individual
and combined modules, threshold values on either side of a rule change,
and full seven-stack previews with maximum-length names. The game and
runtime must be rebuilt together when a text field changes size.

`EraIntegration.exe` runs its groups of checks side by side (`ERA_JOBS`, four by
default), each in a process and a folder of its own below `groups`, so a crash
ends one group only. It prints the number of checks of every group, the failures,
and for a crash the functions it came from. `EraIntegration.exe GROUP` runs one,
`--group GROUP` runs it in the same process for a debugger. A dialog is recorded
and answered instead of shown, and a script that reports a problem fails its group.
It takes the archives of the mods from `H3ERA_RESOURCES` or the launcher's folder.
`properties.py` runs its groups side by side too (`--jobs`, `--only GROUP`,
`--verbose` for the time of each).

To require Heroes Chronicles, set `H3ERA_TEST_CHRONICLES=1` and point
`H3ERA_RESOURCES` at the resource directory in Windows path syntax. It
must contain the eight campaigns in `Mods/WoG/Maps` and the WoG data
archives. Otherwise these checks are optional for a local build. The
`chronicles` group exercises the menus, portrait changes and saved hero
pools. Each of `chronicle_hc1` through `chronicle_hc8` also loads every
map body of that chapter. The groups check both bonus choices, including
the recipient, and the final scenario with no bonus. Check their individual
`groups/<name>/run.log` files for all 115 starts across 58 maps.

[The objective checks](tests/chronicle_maps.h) use the loaded heroes,
towns, dwellings, quests and armies. They test the engine's win and loss
conditions with temporary changes to game state, then restore it. They
also check the number of opponents that remain for ordinary conquest.
In The Roots of Life (HC5.4) the reference reproduces an error in the
original game. It compares a player number to a team number, dropping
the objective to defeat King Targor.

To exercise carryover, each route scores a day-one victory. The first
route in each chapter saves and reloads that victory. The alternate route
in Clash of the Dragons models an extra recruitment. These checks do
not establish that every objective is reachable through ordinary play.

[The integration test](tests/integration.cpp) links the game objects with a
console entry point and delays media DLL loading. It
also checks combinations of creature, hero and artifact rules, UI text, allied
AI transfers and table restoration across scenarios. The [profile
tests](tests/profiles.h) check the complete WoG option table, file round trips,
custom training rates and malformed choices. They read synthetic media indexes
and restore a compressed game world from scenario, campaign, tutorial and
Luau autosave slots after the profile has changed. The
temporary profile runs the WoG preset plus a three-hero limit through
51 writes and reloads across three slots. The test checks overwrites,
empty and populated ERA state, equipment, map visibility and reversible
week effects. Set `H3ERA_TEST_SEED` to an unsigned decimal seed to choose
a sequence. The default is 2306. These tests run without the game UI.

To check one profile independently, set `H3ERA_PROFILE` as above and run
`EraIntegration.exe --check-profile`. It prints the resolved profile, save
and asset paths and checks the selected modules with the game's Windows
DLL. Add `--check-media` to open the eight installed archive indexes from
the current working directory and check each portrait and map attack
frame through the game loader. For a modded profile with the WoG pack
installed, this tests the expanded sheets against the stock archives.
Exit code 2 indicates invalid arguments or paths, 3 a script or runtime
error, 4 a media error, and 5 missing creature frames.

`EraIntegration.exe --check-save SLOT` also loads an existing save from
that profile's `Games` directory and prints the date, player, resources,
human heroes and towns, and map monster counts. Pass the file name only.
Use a copy in a test profile with the original configuration. The loader
writes to the profile log. Exit code 6 indicates a save or game state error.

### Test additional listeners in a private pack

After building `EraIntegration` and staging its DLL and tables as above,
run the [extension checks](tests/extensions.py) from the repository root.
Keep the usual `H3ERA_RESOURCES` and Wine prefix. Omit `--wine` on Windows.

```sh
python3 era/tests/extensions.py --wine --analyzer build/checker/luau-analyze --exports build/runtime/EraExports
```

Add `--only reward_order` to check a rejected payment, a grant and a
repair in the same battle. Use `--only visit_order` for nested visits,
a changed sale and a transfer of ownership. Use `--only turn_order` for
priorities, transaction failures and reload. `--only weekly_muster` loads
the actual example from [its source folder](examples/muster). These groups are absent
from the default run. Each gets a temporary folder in `build/integration`
with its own copy of the executable, link map and DLL and access to
`Tables`. The runner builds a fresh pack with only that group's
[additional modules](tests/extensions) and checks the child log against
the driver's totals. It leaves the installed pack and player profiles intact.

## Start with files of another build

[The startup test](tests/startup.py) starts the game in the sandbox of the
[comparison with the original](tests/oracle/README.md), beside an engine and a pack of its
own build, of another one, or without them: `python3 era/tests/startup.py`.

## Play through the Linux launcher

[The graphical test](tests/play.py) starts a separate Xvfb display and a
temporary Wine prefix. It creates private profiles and save directories
and links only the media and the English Complete map
`A Viking We Shall Go Allied.h3m` into that directory. It requires Wine,
Xvfb with `xvfb-run`, xdotool, ImageMagick 7, the extracted Linux bundle
and the Windows integration build above. Set `H3_HOME` to the Complete directory
containing `Data` and `Maps`. Use the same build of the game, DLL and script
pack for both. Supply a new output directory for each run.

```sh
python3 era/tests/play.py --assets "$H3_HOME" \
  --resources "$HOME/.local/share/h3era/resources" --app /path/to/H3ERA \
  --probe build/integration/EraIntegration.exe --output build/play-1
```

By default the test plays Vanilla, ERA, WoG and Advanced Classes. Repeat
`--preset WoG` with different preset names to select a subset. Use
`--preset "As released"` for the fifth preset on the Profiles page. It
acknowledges both WoG map conversion messages and accepts both pages
of map rules with no boxes checked.

A failed preset records its traceback in `failure.txt` and keeps the selected
scripts and available game logs in its output folder. The test continues
through the remaining presets and exits with an error if any failed.

Each run opens the map and army popups, collects ore, clicks End Turn,
restarts the launcher, reloads the save, buys Goblins and lets the AI play.
ERA also saves before collecting the ore. On restart the test checks that
the later file is highlighted on the second row, presses Enter without
changing the selection and verifies the hero still has the ore.
It checks that each turn produces a fresh save. Quick Savings names the
slot after the weekday when End Turn is clicked. The E key uses the base
autosave name. The game loader checks the resulting saves for movement, inventory,
recruitment cost, garrison, map stacks, class mode and date. The output includes
800×600 game screenshots, diagnostic logs, copied saves and a text report
per save. At 800×600 the test recognizes and dismisses the BattleQueue
notice when present. It keeps the initial garrison frequency for WoG and
accepts the greetings and game options for Advanced Classes. Add
`--week` to continue through day eight, checking daily income, garrison,
hero movement, the first weekly supply of new troops and the Advanced
Classes magic forecast.
For presets with `wog_world`, the test compares the reported stack changes
with the 82 guards in the first save. Random conversion can leave all 82
unchanged. In each forced-creature run, all 82 must use the requested unit.
The popup check measures appearance and dismissal, then reads the creature
at (82, 30, 0) from the first save. It independently decodes that creature's
portrait and checks each opaque pixel in the popup. Modded runs look for
a replacement frame in `WogGraphicFix.zip` or `wog scripts.zip` first,
then use the portrait sheet in `WF_creatures.pac` or `hmm35wog.pac`.
Vanilla reads the Complete sprite archive. The comparison allows for
the game's 16-bit display conversion.

Use a fresh output directory and add `--reload /path/to/previous/output`
to load copies of another build's saves with the current game. For each
selected preset the checker reads each slot, from the first move through
the last saved turn. A modded game starts with the single six-hero limit
in the test profile. The saved script settings, seed, Mithril balance,
calendar, armies, supply, movement and every neutral stack must match the
original reader's report. The chosen profile on disk must remain intact.
Use `--preset` to match a run that exercised a single profile.

Use `--credits` to open the credits by keyboard and mouse and check
the rate of the moving text. The check saves the measured frame times
and positions, then opens and closes High Scores.

Use `--menus` for a separate one-turn check with TrainerX, map tile hints,
GEM Town, Advanced Classes, WoG commanders, town renaming and Quick Savings.
It checks the class and bonus tables and the commander's abilities. In the
Alt+F2 roster it changes faction, returns to the previous page and opens
the Trainer and WoG commander windows. In Oslo it types Bergen and checks
that both the entry field and the town caption update. It right-clicks the
Market of Time label for help, selects the first known skill, reads its
rank and pays for one attempt. Comparing saves verifies the 1,000 gold
charge. Use a separate output directory for this profile.

To replay the two expanded portrait cases, pass `--test-creature 173` for
Santa Gremlins or `--test-creature 196` for Dracoliches. These runs use
WoG and require `luau-analyze` and `EraExports`. The test builds a temporary copy of the
current scripts that fixes the type of wandering monsters during map
conversion. Keep these runs separate from normal preset results. The
shipped pack and personal profiles are untouched. This short scenario
does not establish campaign or full script parity.

The test sets `H3ERA_TRACE_EVENTS=1` for the game and the save reader.
In this mode `--check-save` includes each map stack as
`monster.x.y.z=creature,count` in its output.
You can also set it before launching manually. For each module and event,
the optional trace adds a line to `era.log` on first delivery (`called`) or
first result edit (`changed`). An immediate edit needs only the latter.
Each module is compared with the preceding result in script order. A
handler that fails adds no trace entry.
Normal starts retain the usual module and error log.

`game-handlers.tsv` and `reader-handlers.tsv` summarize these observations
separately. A changed result means that the script edited its output. The
game can still reject the edit or a later handler can overwrite it. Use
the saved state and screenshots to check the outcome.

### Is every original trigger accounted for?

[`parity`](parity) holds a row for each of the 4,361 triggers and 286 scripts,
stating whether the port does the same, was corrected, still differs or has
nothing to port. The check fails on a missing row or an unexplained status.

```sh
python3 era/parity.py "$ERA_2306"
python3 era/parity.py "$ERA_2306" --open wog
python3 era/parity.py "$ERA_2306" --routes build/era/routes.tsv
python3 era/tests/oracle/stage.py "$ERA_2306" --check-plugins
```

The [event table](parity/calls.tsv) links the original triggers to the
host functions that call the VM. Where shown, game callers before
`through` are examples. The table includes calls inlined into a native
caller. The `--routes` report adds subscribing modules from this checkout.
Each entry needs a declaration in `schema.py` and every declared event
needs an entry. An extension without a shipped listener has `none` in the
original column.
A declared subscription can be inactive in the chosen profile. For observed
calls see the [coverage report](#which-rules-actually-ran).

The last command checks the 73 plugin files against [the plugin inventory](parity/plugins.tsv).
It reads paths from the pinned Git tree even in a sparse checkout and reports missing or
obsolete entries. Several rows can describe one plugin, and one row can name several binaries.
Gameplay comparisons and the native checks establish what each implementation does.

The original English texts are in the generated `scripts/text_*.luau`.
`python3 era/texts.py "$ERA_2306"` rewrites them and lists the names that
the scripts use without an English text.
In the game `say` first asks for the text of the chosen language, `Lang/<language>/*.json` of
the mods, which `src/Game/era_language.cpp` reads. That works for the texts with a name. Those
with a number exist only in English.

### Bugs of the original

The port repeats them, so that a game plays like the original. Each is marked
`Original bug:` where the port repeats it. Rules that never run in the
original are here too, stopped by the same cause, and marked
`Dead in the original (never called):`, or `never true`, `never read` or
`no effect`. `python3 era/bugs.py` lists both and separates uncertain intent.
Use `python3 era/bugs.py --json` to capture a revision's evidence. Each line in
a source file or parity table can contain several markers. One rule can be
described by several markers. [The second phase](PORTING.md#20-fix-defects-in-the-release)
tracks their resolution against the preserved reference.

### Which rules actually ran?

Generate fresh traces with the same game, DLL and script pack for each
run. The native integration test uses several temporary profiles, so use
Wine's debug output to capture events across those profiles.

```sh
(cd build/integration && H3ERA_TRACE_EVENTS=1 WINEDEBUG=-all,+debugstr \
  wine EraIntegration.exe >run.log 2>debug.log)
python3 era/tests/properties.py build/runtime/libEraLuau.so build/src/Game/era.pack \
  "$ERA_2306" --cases 1024 --seed 2306 --coverage build/coverage/handlers.tsv \
  --engine-log build/integration/debug.log --play-dir build/play-1
```

The report queries the runtime with all modules loaded together and again
with each module on its own. Each event lists its actual listeners in
dispatch order. Some handlers only exist when another module is active.
For example, Conflux Balance adjusts varied growth when Randomizer is on
and the creature table directly otherwise.
Each row shows the strongest observation per source. A dash means no
observed call, `called` means the output stayed the same, and `changed`
means at least one call edited the result. The shipped Human AI settings,
for instance, give no extra income or free travel spells. Those handlers
are expected to leave the result alone.

Both trace inputs are optional. Use a completed `play.py` run with at
least one modded preset for `--play-dir`. Only the `game` column records
the graphical sessions. The `reader` column records subsequent save
inspection. Generated events may supply state that the game never creates.
A call in any column alone cannot establish equivalence to the ERM rule.

For a quick coverage check, run just the property command with
`--coverage build/coverage/handlers.tsv` and omit the two log options.
Look at the `generated` column for input gaps. A handler can implement
multiple rules. Even with every handler reached, check positive and
negative cases separately and add recorded outcomes where possible.

The [ERA-Projects license](licenses/ERA-Projects.txt) covers the upstream mod
sources. The DLL links Luau under its [license](licenses/Luau.txt).
