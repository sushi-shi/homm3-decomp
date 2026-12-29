# ERA Rules

Use the [player guide](../launcher/PLAYING.md) to start a new game or
[write your own rule](AUTHORING.md). The shipped [content](rules)
contains 335 selectable features. The [four profiles](../launcher/PLAYING.md#choose-a-profile)
include Vanilla, which leaves the runtime off. Two [author examples](examples)
exercise the same public interface outside the shipped pack.

The [migration table](migration.tsv) covers all 255 earlier modules.
`review` records the original design recommendation. `decision` describes
the implemented mechanic. Find each space-separated feature ID in the
[content files](rules) or [development tools](development/content).
The five additional rules `brood`, `careers`, `club_of_havoc`, `momentum`
and `surplus_trade` are independent examples in the regular pack.

Some features need only definitions or a constant. Others use strict Luau,
native mechanics or both. The game manages persistent army identities,
equipment, targeting and transactions. A map cannot execute arbitrary code.
Do not start a long campaign expecting custom progress to transfer.
Keep older builds with their saves. Start a new game with a separate
profile when moving from the earlier scripting system.

## Where to edit a rule

Open the gameplay area in [rules](rules). Each feature keeps its
description, choices, text, state and permissions together. Strict Luau
behaviors sit beside the definitions that call them. Follow the `rule` of a binding to the file and optional member.
For example, [treasury spoils](rules/economy/towns.json) names
[`towns_rates.capture`](rules/economy/towns_rates.luau).
Its `captured` message receives the actual town name after a transfer.
See [writing text](AUTHORING.md#write-text-beside-the-action) for the
substitution rules and an example of a private loan statement.

| Definitions and Luau | Built-in mechanics | Includes |
| --- | --- | --- |
| [Adventure](rules/adventure) | [Adventure](native/adventure) | Visits, caves, treasure, travel and missions |
| [Battle](rules/battle) | [Battle](native/battle) | Creature abilities, combat orders, machines and ranks |
| [Economy](rules/economy) | [Economy](native/economy) | Towns, income, credit, work and the calendar |
| [Heroes](rules/heroes) | [Heroes](native/heroes) | Classes, companions, skills, spells and artifacts |
| [Scenario](rules/scenario) | [Scenario](native/scenario) | Scenario settings, controls, training and balance |
| [World](rules/world) | [World](native/world) | Map generation, factions, guards and AI |

The public [Luau types](rules/api/game.luau) describe the extension
points. The [runtime](runtime) links a pack, evaluates its proposals
and records state. [Native systems](native) implement the mechanics
that still need game support. The [private game interface](schema.py)
carries facts and decisions between the DLL and the game. It is internal
to the two C++ builds.

## How a rule reaches the game

1. A mod supplies content and, optionally, a pure [Luau behavior](rules/adventure/cave.luau).
   Its binding declares what the rule may see, own and propose. The
   [SDK](rules/api/game.luau) describes ten optional functions. A rule
   commonly implements just one.
2. [The packer](pack.py) generates finite identifiers and binding checks,
   type-checks strict Luau, and links the entire pack and its presets
   with the native runtime. The launcher reads feature metadata. It
   never evaluates a script.
3. [The game](../src/Game/era_rule_host.cpp) sends immutable facts to
   [the runtime](runtime). The runtime combines terms and enumerates
   possible outcomes. The game checks every outcome against live
   resources, slots, targets and action limits before making an offer.
   Humans and AI draw from the same legal options. AI scores depend on
   the particular action. Some decisions are deliberately human-only.
4. Approval requires fresh matching facts and the same session. Only
   acceptance can spend, draw or write state. Battles hold proposals
   in an attempt. A retry rewinds the attempt. A completed encounter can
   then deliver its result. The game writes bounded state into the save.
   See [the concrete host responsibilities](AUTHORING.md#who-owns-what).

## Build from the repository root

Build [the game](../README.md#build) first. Use a single checkout for
the game, runtime, content and launcher. Rebuild the game, runtime
and pack together when changing the schema. For a content-only change repackage
and restart. For changes to the shipped encounter names refresh the
checked-in identifiers with `python3 era/pack.py --sdk`.

The runtime uses C++17 and [Luau 0.751](https://github.com/luau-lang/luau/releases/tag/0.751)
at `658989e5a686c2983fc47bbf28c20a4733aef232`. Set `LUAU` to its source
directory. These Linux commands build a host analyzer, native tools and a
32-bit Windows DLL. They require Python 3, CMake, Ninja, a host compiler
and i686 MinGW with matching thread headers and libraries.

```sh
cmake -S "$LUAU" -B build/checker -G Ninja -DLUAU_BUILD_TESTS=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build/checker --target Luau.Analyze.CLI
export PATH="$PWD/build/checker:$PATH"
cmake -S era -B build/runtime -G Ninja -DLUAU_SOURCE="$LUAU" -DCMAKE_BUILD_TYPE=Release
cmake --build build/runtime --target EraLink
cmake -S era -B build/win32 -G Ninja -DLUAU_SOURCE="$LUAU" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_SYSTEM_PROCESSOR=x86 \
  -DCMAKE_C_COMPILER=i686-w64-mingw32-gcc -DCMAKE_CXX_COMPILER=i686-w64-mingw32-g++ \
  -DCMAKE_RC_COMPILER=i686-w64-mingw32-windres
cmake --build build/win32 --target EraLuau
cp build/win32/EraLuau.dll build/src/Game/
python3 era/pack.py --output build/src/Game/era.pack --profile build/src/Game/era.example
```

`--profile` alone creates a commented template. For an active standalone
profile use `--preset Era`, `--preset WoG` or `--preset AdvancedClasses`.
Use `--enable` repeatedly for individual features. `--analyzer` and
`--linker` override the paths. On Windows choose x86 and use the host's
`luau-analyze.exe` and `EraLink.exe`.

Five earlier developer modules share three optional tools. To build their
separate pack, run

```sh
python3 era/pack.py --development --output build/dev/era.pack --profile build/dev/era.example
```

Use a separate game directory and enable `development_editor`,
`development_arena` or `development_tiles` there. The standard pack excludes them.

### Incremental builds

The [pack compiler](compiler.py) caches Luau analysis by the analyzer,
staged modules and their types. It caches linking by the linker, runtime,
pack bytes and selected features. Editing dialogue only changes the pack.
A new native message signature requires rebuilding the runtime. Neither a
new output path nor a change of timestamps causes a tool to run again.

Use `python3 era/pack.py --plan` to see which steps are pending, or
`--verbose` to see reuse while building. Set `H3ERA_BUILD_CACHE` to choose
the local cache directory. Each build publishes its entry atomically
after success. Concurrent builds of the same inputs share a lock.

## Launcher profiles

Follow [the launcher guide](../launcher/README.md) to build the UI or
make a ZIP. Keep `H3ERA.EXE`, `EraLuau.dll` and `era.pack` together.
The installed game supplies its media DLLs and eight archives under
`Data`. The names are `H3bitmap.lod`, `H3sprite.lod`, `H3ab_bmp.lod`,
`H3ab_spr.lod`, `Video.vid`, `H3ab_ahd.vid`, `Heroes3.snd` and `H3ab_ahd.snd`.

The launcher sets `H3ERA_PROFILE` to an existing absolute Windows
directory. Use a short path in the game's Windows code page. A manual
start without this variable looks for `era.cfg` beside the executable.
A missing config leaves rules off. An invalid enabled pack prevents
starting with that profile. A modded save needs the same gameplay and
feature selection. Editing descriptions, messages, receipts or choice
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

The default is `resources` under `H3ERA_HOME` or `$XDG_DATA_HOME/h3era`.
You can set an absolute `H3ERA_RESOURCES` to the directory containing
`Mods`. For a new installation, use a fresh `H3ERA_HOME`
and point `H3ERA_RESOURCES` to the existing resources.
