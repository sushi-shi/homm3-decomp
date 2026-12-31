# ERA Rules

Use the [player guide](launcher/PLAYING.md) to start a new game or
[write your own rule](AUTHORING.md). The shipped [content](rules)
contains 339 selectable features. The [four profiles](launcher/PLAYING.md#choose-a-profile)
include Vanilla, which leaves the runtime off. The [author examples](examples)
exercise the same public interface outside the shipped pack.

The [migration table](migration.tsv) covers all 255 earlier modules.
`review` records the original design recommendation. `decision` describes
the implemented mechanic. Find each space-separated feature ID in the
[content files](rules) or [development tools](development/content).
The five additional rules `brood`, `careers`, `club_of_havoc`, `momentum`
and `surplus_trade` are independent examples in the regular pack.

The rules keep the mistakes that players of the original ERA and WoG know.
The feature `original_fixes` repairs them, and [FIXES.md](FIXES.md) lists
each one.

Three records say what was checked and how:

- [played.tsv](played.tsv): every feature as it was seen in the game.
- [reports.tsv](reports.tsv): the 724 posts of the ERA project's two bug
  forums up to 30 December 2026, each read against these rules. `verdict`
  is what the rules were found to do then, `now` what became of a mistake
  that they shared. `post` is the number of the post in the forum.
- [engine-fixes.tsv](engine-fixes.tsv): the 151 repairs of Heroes III that
  ERA and its plugins make, and where this engine makes each of them when
  the rules run.

Use a fresh profile and a matching game and pack. Save data belongs
to the gameplay definitions and feature selection that created it.
Network games use Complete rules. A map cannot execute arbitrary code.

## Where to edit a rule

Each feature keeps its description, event handlers, numbers and text in one
definition. Follow `file.export` to the Luau function beside
it. For example, [Town Treasuries](rules/economy/towns.json) subscribes to
`TownCaptured`. [The capture rule](rules/economy/conquest.luau) reads the
town and both players, decides which conquests qualify, takes each resource
from the one and gives it to the other, and shows its message. The game
checks every one of these commands.

| Area | Decisions in Luau |
| --- | --- |
| [Adventure](rules/adventure) | Visits, caves, treasure, travel and missions |
| [Battle](rules/battle) | Creature abilities, combat orders, machines and ranks |
| [Economy](rules/economy) | Towns, income, credit, work and the calendar |
| [Heroes](rules/heroes) | Classes, companions, skills, spells and artifacts |
| [Scenario](rules/scenario) | Scenario settings, controls, training and balance |
| [World](rules/world) | Map generation, factions, guards and AI |

Start an independent mod from one of these complete content roots.

| Example | What the author controls |
| --- | --- |
| [Long Reach](examples/long_reach/battle) | A new combat order, its damage, targeting, hover text and computer ranking |
| [Sunken Vault](examples/sunken_vault/adventure) | Negotiation, payment, combat and a seven-day refill at each buoy |
| [Lantern Guild](examples/lantern_guild/heroes) | Hero paths, rank eligibility, titles, choices and level bonuses |
| [Field Mentor](examples/field_mentor/heroes) | A companion of every hero with levels, drills to choose from, a sheet and battle talents, on the [new interface](DESIGN.md) |

The [authoring guide](AUTHORING.md) shows how to use the
same helpers in a new pack. A mod can also use the
[public Luau library](rules/api) directly.

## How a rule reaches the game

1. [The packer](pack.py) reads strict Luau and JSON from the selected roots.
   It derives the SDK from [game types](rules/api/game.luau),
   [hooks and events](schema.py), [handles](world.py), [names](domains.py) and each
   feature's messages. Add-ons use the same paths and permissions as WoG.
2. [The runtime](runtime) links the selected features: their handlers, their
   definitions and the [terms](TERMS.md) that adjust numbers of others.
3. [Handlers](AUTHORING.md#write-a-handler) run on hooks. They read the game
   through handles and change it with commands, which the game checks one by
   one. [DESIGN.md](DESIGN.md) describes this interface. The mechanics that
   have not moved to it still receive a snapshot and fill in a draft.
4. The host owns the world, rendering, persistence and execution. The
   [native adapters](native) read definitions, bind text, dispatch events
   and support the separate editor tools. The game and runtime share a
   generated record layout.

## Names

[domains.py](domains.py) names every number of the interface that stands for
something: spells, sides, ranks, kinds of week, and none or nobody. Luau reads
the names as `C.spell.implosion`, and C++ has the engine's own enumerators or, for
the rest, `CatalogQualityRelic` in the generated `era_choices.h`.
[The authoring guide](AUTHORING.md#name-the-numbers) tells how a rule uses
them. [renames.tsv](renames.tsv) lists every name that is not the one of the
first version of the rules.

Three passes over the rules find what is left:

| `python3 era/rule_names.py` | Shows |
| --- | --- |
| `constants` | Every value with its names and its bare uses, by domain. `--cpp` adds the names in C++ |
| `tables` | Every table of names, those that repeat another one, in Luau or in C++, and names that nobody uses |
| `literals` | Every number in a place where the interface or a type wants a name |

`--table FILE` writes all rows. [flow.py](flow.py) follows the numbers through
the modules, and [luau.py](luau.py) reads the language. The packer runs the
third pass as a check.

## Build from the repository root

The rules are two parts. The [runtime](runtime) is a library inside
[the game](../README.md#build), on every system. The pack `era.pack` holds
the Luau modules and is the same file for every system. Use a single checkout
for the game, content and launcher. Rebuild the game and the pack together
when changing the schema. For a content-only change repackage and restart.

With [Nix](https://nixos.org/download) one command checks and links the
shipped pack. It makes `result/era.pack` and `result/era.example`, a
commented list of every feature.

```sh
nix build .#era-pack
```

`nix run .` and `nix run .#linux` put the pack beside the games that they
build. A pack in another place [has to be named](#launcher-profiles).

By hand it takes Python 3, CMake 3.20 or newer, Ninja, a C++17 compiler and
the source of [Luau 0.751](https://github.com/luau-lang/luau/releases/tag/0.751)
at `658989e5a686c2983fc47bbf28c20a4733aef232`. `HOMM3_LUAU` names its folder,
for the game's build too. `nix develop .#era` opens a shell that has all of
this and `luau-analyze`, so there only the last three commands are needed.

```sh
cmake -S "$HOMM3_LUAU" -B build/checker -G Ninja -DLUAU_BUILD_TESTS=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build/checker --target Luau.Analyze.CLI
export PATH="$PWD/build/checker:$PATH"
cmake -S era -B build/runtime -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/runtime --target EraLink
python3 era/pack.py --output build/linux/Game/era.pack --profile build/linux/Game/era.example
```

`luau-analyze` checks the types of every module. `EraLink` opens the pack
with the game's own runtime and links the features of each preset. A build
of the game for the computer it runs on makes `EraLink` as well,
`build/linux/Era/EraLink`. `--analyzer` and `--linker` name other programs.

`--profile` alone creates a commented template. For an active standalone
profile use `--preset Era`, `--preset WoG` or `--preset AdvancedClasses`.
Use `--enable` repeatedly for individual features.

Five earlier developer modules share three optional tools. To build their
separate pack, run

```sh
python3 era/pack.py --development --output build/dev/era.pack --profile build/dev/era.example
```

Use it with a profile of its own and enable `development_editor`,
`development_arena` or `development_tiles` there. The standard pack excludes them.

### Incremental builds

The [pack compiler](compiler.py) caches Luau analysis by the analyzer,
staged modules and their types. It caches linking by the linker, pack bytes
and selected features. Editing dialogue only changes the pack.
A new message signature changes the staged Luau types. Changing only
the output path or timestamps reuses the existing results.

Use `python3 era/pack.py --plan` to see which steps are pending, or
`--verbose` to see reuse while building. Set `H3ERA_BUILD_CACHE` to choose
the local cache directory. Each build publishes its entry atomically
after success. Concurrent builds of the same inputs share a lock.

## Launcher profiles

Follow [the launcher guide](launcher/README.md) to build the UI or
make a ZIP. Keep the game and `era.pack` together.
The installed game supplies its maps, music and eight archives under
`Data`. The names are `H3bitmap.lod`, `H3sprite.lod`, `H3ab_bmp.lod`,
`H3ab_spr.lod`, `Video.vid`, `H3ab_ahd.vid`, `Heroes3.snd` and `H3ab_ahd.snd`.

A profile is a player's folder with an `era.cfg` in it, which has one line
such as `mana_shrines 1` for each enabled feature. The launcher keeps a
folder for each profile and [starts the game with
it](launcher/README.md#how-the-game-is-started). Without the launcher put
an `era.cfg` from `pack.py --preset` into the player's folder
([where it is](../docs/porting.md#game-paths)) or name another folder:

```sh
python3 era/pack.py --output build/mine/era.pack --profile build/mine/era.cfg --preset Era
HOMM3_DATA=/path/to/Heroes3 HOMM3_USER_DATA="$PWD/build/mine" build/linux/Game/heroes3
```

The game takes the first pack it finds:

1. the file that `H3ERA_PACK` names;
2. `era.pack` in the player's folder or in the installed game;
3. `era.pack` beside the program.

| Variable | Meaning |
| --- | --- |
| `HOMM3_DATA` | The installed game |
| `HOMM3_USER_DATA` | The player's folder, here the profile's |
| `H3ERA_PROFILE` | The same folder, set by the launcher: the game then refuses to start while another one has the profile open |
| `H3ERA_PACK` | The pack |
| `H3ERA_RESOURCES` | The folder that contains the mods' `Mods` |
| `H3ERA_WIDE_BATTLES` | `1` opens the game at 1280 × 720 if the desktop has room and no HD setting chooses the size |

If the [HD mod](../docs/hd-screen.md) lies in the installed game or in the
profile's folder, its features work with the rules
([what a player gets](../docs/era-and-hd.md)).

A missing `era.cfg` leaves rules off. An invalid enabled pack prevents
starting with that profile. A modded save needs the same gameplay and
feature selection. Editing descriptions, message wording, receipts or choice
captions leaves the rules intact. Local hot seat shares the world and
keeps player balances separate. Network play uses Complete rules.

## Install the ERA resources with Nix

WoG and Advanced Classes use `hmm35wog.pac`. Vanilla and the default
ERA preset work with the Complete data. The [resource derivations](resources.nix)
also carry the theme and upstream notices. Use a separate directory for
a managed install. Either install the resources once or point the
launcher at a read-only Nix result.

```sh
nix run .#install-era-resources
# Alternatively, for this shell
export H3ERA_RESOURCES="$(nix build .#era-resource-payload --no-link --print-out-paths)"
```

The default is `resources` under `H3ERA_HOME` or `$XDG_DATA_HOME/h3era`,
where the launcher looks for them.
You can set an absolute `H3ERA_RESOURCES` to the directory containing
`Mods`. For a new installation, use a fresh `H3ERA_HOME`
and point `H3ERA_RESOURCES` to the existing resources.
