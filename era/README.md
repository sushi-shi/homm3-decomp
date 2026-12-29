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
cmake --build build/runtime --target EraLink EraRuleTests EraRuleTerms
cmake -S era -B build/win32 -G Ninja -DLUAU_SOURCE="$LUAU" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_SYSTEM_PROCESSOR=x86 \
  -DCMAKE_C_COMPILER=i686-w64-mingw32-gcc -DCMAKE_CXX_COMPILER=i686-w64-mingw32-g++ \
  -DCMAKE_RC_COMPILER=i686-w64-mingw32-windres
cmake --build build/win32 --target EraLuau EraRuleTests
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

## Verification without the game UI

Call a named check from the repository root. Start with a plan. The
runner never selects a full sweep implicitly.

```sh
nix run .#era-check -- --list
nix run .#era-check -- --plan rule_shrines
nix run .#era-check -- rule_shrines
```

`python3 era/check.py` accepts the same arguments with your own Python
and Wine. Use one environment for consistent keys. A different Wine
closure counts as a different input, even if its version string matches.
`--wine /path/to/wine` selects an explicit executable. `--plan` reads the
inputs and reports a short key and `cached` or `pending`. On a miss it
shows the closest previous success and which inputs differ, if available.
It does not invoke Luau, a linker, Wine or a test executable.

### How reuse works

The Nix app supplies the runner's tools. A [local store](check_store.py)
keeps the checks independent of checkout paths and keeps private game data
outside the Nix store. A result is identified by its recipe and the
content of each input. A successful result contains hashes and the recipe.
It contains no source, game archives or player data. Reverting an edit can
reuse the old success. Moving the checkout or touching files has no effect.

- `era/pack.py` uses the store automatically. Strict analysis depends on
  the staged SDK, contracts, behaviors and analyzer. The disabled pack
  and each preset have their own link result keyed by the exact pack,
  enabled names, linker and runtime library. Writing a different
  `--profile` or `--output` reuses matching work. Use `--show-checks`
  to see hits, or `--plan` to preview without publishing anything.
- Each [game group](rule_groups.py) receives a private pack containing
  its declared features, encounter definitions and transitive local
  imports. An indeterminate import keeps all behaviors. The private
  pack is the actual input to the game. A change to an unrelated feature
  cannot change that pack. The key also covers the group, test executable,
  DLL, Wine build and staged tables. Sprite archives are exposed only
  to groups that open them. The full runtime target checks the shipped pack.
- An interrupted, failed or incomplete check earns no success. The runner
  detects inputs changing during execution. Concurrent requests for one
  key share a lock. A process rechecks the result after acquiring it.
- Set `ERA_CHECK_STORE` to share a location across worktrees. By default
  it is `h3era/checks` under the user cache directory. Use a private,
  trusted cache. Results are local and are never uploaded.

The runner consumes **built artifacts**. After editing C++ build only the
affected target first. An edited source file cannot change a test of a
previous executable until you compile it. The game, pack and DLL still
need the same schema. The commands below stage the game harness once.
Use your own English `Data` folder for `H3_DATA` and the Unix resource
root for `H3ERA_RESOURCES`. The expansion copy is needed for WoG features.

```sh
cmake --build build --target EraIntegration
python3 era/tests/traits.py "$H3_DATA/H3bitmap.lod" build/integration/Tables
cp "$H3ERA_RESOURCES/Mods/WoG/Data/hmm35wog.pac" build/integration/Tables/
```

The runner uses `build/runtime`, `build/win32/EraLuau.dll`,
`build/integration/EraIntegration.exe`, `build/integration/Tables` and
a dedicated prefix at `build/check-wine`. To exercise a changed C++17
game use `--game build/cxx17/integration`. Use `--prefix` only for an
isolated test prefix. Game groups get fresh scratch space on a miss.

| Target | When to request it |
| --- | --- |
| `pack` | Strict Luau and preset linking without writing a pack |
| `runtime` | The pack plus [compiled VM checks](tests/rule_runtime.cpp) |
| `windows` | The pack with the 32-bit Windows VM tests under Wine |
| `terms` | [Exact arithmetic comparison](tests/rule_terms.py) |
| `contracts` | Packer and authoring failure cases |
| `store` | Cache isolation, invalidation and concurrent callers with synthetic inputs |
| `bundle` | Launcher packaging with generated headers |
| `rule_projects`, `rule_shrines`, etc. | One game case with its selected rules |
| `games`, `examples` | Explicit sets of game or external author groups |

Use the [external examples](AUTHORING.md#check-the-example-as-a-developer)
to exercise a new author workflow. Direct commands such as
`wine EraIntegration.exe` bypass the cache and run the entire installed
pack. Reserve direct execution for debugging that specific invocation.

### Optional graphical run

For a graphical check on Linux, first build and
extract [the launcher ZIP](../launcher/README.md#verify-and-package).
Use Wine, Xvfb, xdotool and ImageMagick. Give each run its own output.

```sh
python3 era/tests/play.py --assets "$H3_DATA/.." --resources "$H3ERA_RESOURCES" \
  --probe build/integration/EraIntegration.exe --app build/unpacked/H3ERA \
  --output build/play-week --week --preset ERA --preset 'Advanced Classes' --preset Vanilla --preset WoG
python3 era/tests/play.py --assets "$H3_DATA/.." --resources "$H3ERA_RESOURCES" \
  --probe build/integration/EraIntegration.exe --app build/unpacked/H3ERA \
  --output build/play-training --training --preset WoG
```

The graphical run checks a real map through the launcher, including
saving, loading, recruitment and weekly growth. The training run opens the
rule list and exercises decline and acceptance on the hero screen. These
are selected play paths. They cannot establish campaign coverage, gameplay
balance or equivalence to the original mod.
