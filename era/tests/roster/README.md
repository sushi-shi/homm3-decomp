# Add a creature

[Marsh Scout](example/scouts/units.json) is a complete example with no
dependency on WoG. Its `marsh_scouts` feature declares a new creature. A
second feature, `forest_patrol`, makes it eligible for wandering encounters.
It borrows the Pikeman's combat and adventure sprites and sounds. The test
creates two small portrait fixtures.

## Build the example

Use the [normal analyzer and linker](../../README.md). From the repository
root, run

```sh
python3 era/pack.py --source era/tests/roster/example \
  --linker build/runtime/EraLink --output build/scout/era.pack \
  --profile build/scout/era.cfg --roster build/scout/roster.tsv \
  --enable marsh_scouts --enable forest_patrol
```

The optional tab-separated table contains `creature`, `id` and `adventure`
for every new row. Use this build's table to compile map templates, armies,
rewards, quests and goals. Rebuild the maps whenever the set of names changes.
For an army containing a new unit, use a map format with two-byte creature
references, such as Armageddon's Blade or Shadow of Death.

The linker first collects the keys in every feature's `definitions.roster`,
including disabled features. Each key must be unique, start with a lowercase
ASCII letter and contain at most 32 ASCII letters, digits or underscores.
The existing catalogue and Luau keywords are reserved. The first 197 rows
belong to the game and WoG. The remaining 827 rows of the 1,024-row table go
to the new keys in ASCII order. Feature order and the player's choice of
features cannot change these numbers within a pack.

Use `C.creature.marshScout` in Luau and `"marshScout"` in definitions.
A rule may refer to a definition that comes later. The linker checks
dependencies of enabled upgrades, traits, banks and wandering pools.
`C.creature.count` includes reserved names. For an optional unit, check
`W.game:creature(C.creature.marshScout)` before using it. A disabled owner
gives no handle. Scenario setup rejects references to unavailable additions.

## Supply the art and sounds

Set `H3ERA_RESOURCES` to a directory with the media for the selected pack.
These three files are optional and use the game's existing readers. Choose
distinct archive names for additions. A matching name can also replace a
game resource while that profile is in use.

| File | Contents |
| --- | --- |
| `content.lod` | Battle and adventure DEF files, the adventure MSK and a missile DEF for each shooter |
| `content.snd` | Sample names beginning with the unit's sound prefix, followed by `move`, `attk`, `dfnd`, `kill`, `wnce` and, for shooters, `shot` |
| `content.zip` | `Data/Pcx/marsh.png` at 58×64 and `Data/Pcx/marshs.png` at 32×32 for the example's `marsh.pcx` and `marshs.pcx` |

The file fields are archive names of up to 15 bytes including the extension.
Use letters, digits and underscores in the stem, and at most four characters
for the sound prefix. The adventure sprite and mask share a stem. The game
builds the wandering template and places its trigger on the anchor square.

Follow the example for the required stats. `tier` runs from 1 to 7.
`faction` accepts a catalogue faction or `neutral`. `cost` lists resources by
name. The singular and plural have room for 39 bytes each. Optional fields
are `ability`, `horde`, `casts`, `shots` and `traits`. Supply `shots` and a
missile together. The game infers the shooter flag. `animation` accepts six
optional `offsets` in three x,y pairs, twelve `angles` in tenths of a degree,
`countOffset` in pixels and a `climax` frame. See the [reader](../../native/definitions.cpp)
for all ranges.

## Use the creature

* List upgrades in `definitions.upgrades` and special abilities in
  `definitions.creatures` by name. An ordinary upgrade can have a further
  upgrade. A feature can also handle combat events in Luau.
* `definitions.wanderers.units` adds named units to the normal map draws.
  Add `"replace": true` to supply all seven tiers. Only one replacement pool
  can be active, with no additions alongside it. Each roll uses one draw.
* In `Configuring`, use `rules:breed` for towns. Use `rules:stockDwelling`
  or `rules:stockSharedDwelling` for outdoor sites before the game assigns
  guards and growth. See the [test rule](probe/notes/observe.luau).
  `rules:randomTowns` narrows neutral town and dwelling choices where the map
  permits it. The [world API](../../world.py) also describes hero defaults,
  portraits, starting troops and town labels. Explicit map overrides win.
* A named `kind` in `definitions.banks` can replace an existing bank.
  Provide all four levels for a replacement. Guards and rewards can use
  names from the roster.

Only the scenario owns the installed rows and portrait overrides. Save
games retain the chosen pack's identity. The rules' saved state carries
wide dwelling and victory IDs where the game stores a byte. Use the same
pack and profile to resume a game.

## Change a town screen

A feature can supply a panorama and the layers to draw in front of it. Here
is a minimal example using names from the installed game. It deliberately
shows just the Village Hall.

```json
{
  "townScreens": {
    "conflux": {
      "background": "tbelback.pcx",
      "buildings": [
        {
          "building": "villageHall",
          "x": 40,
          "y": 100,
          "sprite": "tbelhall.def",
          "outline": "toelhall.pcx",
          "hotspot": "tzelhall.pcx"
        }
      ]
    }
  }
}
```

Put this in `definitions`. Each faction can have one enabled screen. Use an
800×374 true-colour game PCX for its background. List buildings from back
to front, once per building name. The game draws each layer when the town
has that building. Its position is the upper left corner on the panorama.
Use a type 71 DEF within the canvas. Provide two indexed game PCX files
with the same dimensions as the sprite for interactive buildings. The
outline shows the selection and nonzero hotspot pixels accept the click.
For a decoration omit both files. You can reuse the same files for a
dwelling and its upgrade. Artwork belongs in `content.lod` or the installed
archives. A layout changes presentation. The construction rules and the
Hall's separate thumbnail sheet still apply.

## Build a project

[River Post](../../examples/river_post) is a complete project using art from
the game. Use Python 3.11 or newer and the same analyzer and linker as the
game. Choose a new output directory.

```sh
python3 era/project.py era/examples/river_post build/posts
python3 era/project.py build/posts build/posts-again
```

The second command uses the editable files in the result. It needs no copy
of the original source folder. Here is what belongs in a project.

| Path | Meaning |
| --- | --- |
| `mod/` | Subdirectories of JSON definitions and strict Luau modules just as for `pack.py --source` |
| `features.json` | An array of enabled feature IDs. Include this with `mod/`. An empty array keeps all definitions disabled. |
| `media/sprites/` | Game DEF, MSK and PCX resources |
| `media/pictures/` | PNG files. Refer to `watch.png` as `watch.pcx` in definitions. |
| `media/sounds/` | WAV effects. Refer to `ferrmove.wav` as `ferrmove`. |
| `media/terrain/` | One DEF per role such as `grass.def`, `icy_river.def` and `gravel_road.def`. See the [complete list and frame counts](../../media.py). |
| `scenes/Maps/` and `scenes/demo/` | Optional paired scenario layouts and name dictionaries |

Use `--include OTHER_PROJECT` for each companion. Companions are copied into
`parts/` in the result. Each project can have its own module names. Give
features and new entries in each catalog distinct names across projects.
A repeated media key, even with different capitalization, stops the build.
A media-only project works by itself. `--add RULE_DIR` and `--enable FEATURE`
are extra inputs for a single build. Repeat them when rebuilding.

The output includes `pack/era.cfg`, `pack/era.pack` and the name tables
`roster.tsv`, `banks.tsv` and `landmarks.tsv` in `pack/`. Its `manifest.json`
records IDs and digests for the compiled maps, pack and resources. Use the
matching game, pack, profile, maps and resources together.

### Run a project on Windows

Use a separate test installation with the [required game files](../../README.md#launcher-profiles).
Copy the matching `H3ERA.EXE` and `EraLuau.dll` there with the project's
`pack/era.pack` beside them. Copy any linked scenarios into `Maps/`.
For example, if the compiled project is in `C:\Mods\Posts` and the test
installation is in `C:\Games\Test`, run these commands in Command Prompt.

```bat
cd /d C:\Games\Test
set "H3ERA_PROFILE=C:\Mods\Posts\pack"
set "H3ERA_RESOURCES=C:\Mods\Posts\resources"
H3ERA.EXE
```

Both variables take absolute Windows paths to existing directories.
The profile holds `era.cfg` and receives the saves. Keep this profile
separate from the profiles for the regular rules. Omit `H3ERA_RESOURCES`
for projects with no media and no other resource dependencies.

### Change one creature's appearance

Use [`definitions.creatures`](looks/tailors/outfit.json) with `appearance`
to supply a combat `battle` DEF, both `portrait` and `smallPortrait`,
or all three. Other creatures using the old art keep it. The creature
keeps its attributes and animation timings. Supply a compatible sprite.
The engine checks header types, portrait dimensions and resource presence.
These checks cannot establish that every animation is suitable.

### Connect a scenario

Use [`map_units.write_source`](../../map_units.py) from a map exporter.
Pass a stem, uncompressed AB or SoD layout and a list of unique names
per category. Within the layout, each creature reference and each monster
template uses a zero-based index into `creatures`. Use `banks` for bank
templates and `landmarks` for scripted sites. The latter can be omitted
for a map using only stock locations. The compiler pairs the resulting
`.map` and `.json` by stem. It checks for missing, disabled and unused names.
See [projects.py](projects.py) for a complete example.

The compiler rewrites the map references and monster graphics. A named
landmark takes its sprite and footprint from its definition. A bank retains
the variant the author painted. The compiler reads the result again to check
the references and scenario texts. The output is a compressed `.h3m`.
When a project's dependencies change, rebuild from the paired sources.

## Create a site

[Reed Vault](banks/archives/vault.json) declares a new bank. Use a unique
key, a display `name`, `site`, `guards` and one to four `levels`. Chances
total 100. Every possible level needs defenders. Creature prizes also need
a `prize` key. `C.bank.reedVault` works in
`corner:place(C.object.creatureBank, C.bank.reedVault)`. To replace an
existing bank instead, name it in `kind` and omit `site`. Replacements
with levels have four.

[River Post](../../examples/river_post/mod/rivers/post.json) uses
`definitions.landmarks` for a script-controlled location. Its `name`
is available as `object.name`. Pass the key to `Site.place`, `Site.matches`
or `Site.replace`. Use [`Site.define`](../../rules/api/site.luau) with
`Looking`, `Weighing` and `Visiting`. Give each location its own persistent
state with `State.object`. See the [visit rule](../../examples/river_post/mod/rivers/post.luau).

Both sites have a `sprite` and a rectangular `footprint` up to eight
columns by six rows, written top to bottom and left to right. `.` is
passable, `#` blocks movement and exactly one `@` marks the entrance.
The lower right cell is the placement anchor. Several sites can use the
same artwork. Supply its DEF and matching MSK.

### Add a site to random maps

A site's optional [`generation`](wilderness/scouts/land.json) object adds
it to the generator's treasure choices. Without it only scenario templates
and rules can place the site. Limits cap successful placements, including
those awaiting completion in the current group.

| Field | Range |
| --- | --- |
| `value` | Treasure value from 1 to 1,000,000 |
| `weight` | Relative weight from 1 to 10,000 |
| `mapLimit` | From 1 to 32,000 |
| `zoneLimit` | From 1 to `mapLimit` |
| `terrains` | Optional list of distinct land terrain names. Defaults to all eight. |

### Draw guards and rewards from the roster

Add `"generation": true` to a `wanderers` declaration to include its
creatures as guards and as rewards in Pandora's Boxes and Seer Huts in
generated Shadow of Death maps. The same `replace` flag chooses the entire
roster for these draws. With multiple additive pools only the ones
that request generation enter those draws. Omit `generation` to affect
only wandering encounters on scenario setup.

The generator runs before `Configuring`. It uses each declaration's
`faction`, `tier`, `value`, `band` and adventure art. It considers zone
restrictions and the value of the proposed reward. A roster without an
eligible guard in a zone leaves that position unguarded. Town selection,
tavern heroes, dwelling art and the template's restrictions use their own
policies. A generated map refers to the current pack IDs. Use
that same pack when opening it again.

### Limit the factions in random towns

Use `"randomTowns": ["castle", "rampart", "tower"]` in `definitions` for
one set of choices in the generator and at scenario setup. On a generated
Shadow of Death map this narrows the faction draw in each zone. An explicit
player choice or a template with no eligible faction still takes precedence.
It also limits unowned random towns and unlinked random dwellings on authored
maps. Fixed towns keep their identity.

The optional `rules:randomTowns` call in `Configuring` can override the
scenario preference. This happens after the generator has made its choices.
Neither path changes the faction selection UI, the hero pool or the
template's requirements.

## Give a band a destination

Call `band:roam()` on a wandering army before `band:marchTo(destination, player)`.
The order names a square on the same level. The player supplies the turn
for movement. The band plans one step each day and tries again if blocked.
It stops on open ground or beside a blocked entrance. Orders and `State.band`
travel with the band across a save. On arrival the order stops and
`BandArrived` fires once with `object`, `destination` and `player`.
A handler can immediately send the band onward. A new accepted order
replaces the old one, including `pursue`. See the [two-leg patrol](marches/patrol/march.luau).
Rules decide the consequences of arrival. Capture and plunder are separate
decisions for the mod.

## Verify the examples

Follow [Verification without the game UI](../../README.md#verification-without-the-game-ui)
for the full suite and the Windows host check. To check one group at a time,
run `python3 -B era/tests/roster/check.py --only roster`. Other groups are
`banks`, `projects`, `landmarks`, `marches`, `generate`, `guards` and `towns`.
Pass `--keep NEW_DIR` to inspect the generated fixtures.

The tests use synthetic maps and pictures. They exercise strict Luau,
the compiled linker, project assembly, invalid declarations and scenario
readback. One map moves through creature IDs 197, 255, 511 and 1023
without changing the source. The host test checks the data the DLL supplies
and sends an arrival through Luau. It leaves the renderer and matches to
separate play tests.

Start with [River Post](../../examples/river_post) for a playable example.
[Weekly Lessons](lessons/options/weekly.json) shows how a second feature
changes the Emerald Tower's refill interval and repeat surcharge. Use
`pack.py --add era/tests/roster/lessons --enable emerald_tower --enable weekly_lessons`
with the ordinary pack and profile output arguments.
