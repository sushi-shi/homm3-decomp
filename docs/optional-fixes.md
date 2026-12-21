# Optional game fixes

Each CMake switch defaults to `OFF`. Enabling it defines the matching
C++ macro for the game. In `nix develop` or with
[`HOMM3_MSVC_DIR` set](../README.md#build-without-nix),
compare two clean build directories and repeat the same trigger in each.

```sh
cmake -S . -B build/original -G Ninja
cmake -S . -B build/fixed -G Ninja -DHOMM3_FIX_TAVERN_SELECTION=ON
cmake --build build/original --target Heroes3
cmake --build build/fixed --target Heroes3
```

Substitute the switch under test. To disable it in an existing build,
configure again with `-D<switch>=OFF`. For a direct compiler build,
leave disabled macros undefined. Run from separate copies of the same
save. Use the same switches on all peers because game state and AI
decisions can change.

## Heroes and towns

| Switch | Trigger | Off | On |
| --- | --- | --- | --- |
| `HOMM3_FIX_TAVERN_SELECTION` | [Tavern](../src/Game/townmgr.cpp) with only the second offer left. Hover over Hire, click the empty portrait, then hover again. | The portrait can be blank and the hint uses the empty slot. | Both show the remaining recruit when hiring is available. Clicking the empty slot keeps the selection. |
| `HOMM3_FIX_TAVERN_RUMOUR` | In [SetCannedRumour](../src/Game/game.cpp), mark rows 0 and 1 used and roll 1. Also try a fresh table and roll 256. | Marks row 2 but shows row 1. A roll of 256 reads past the table. | Shows the marked row, 2 or 255 respectively, with one draw. |
| `HOMM3_FIX_OVERVIEW_DWELLINGS` | Open [Kingdom Overview](../src/Game/overview.cpp) while owning a Golem Factory or Elemental Conflux. | Opening the window overwrites the dwelling class and uses a single-creature icon. | Keeps the four-creature class and shows its own icon. |
| `HOMM3_FIX_PRISON_OWNER` | [Load a map](../src/Game/mapcell.cpp) containing a prison with a fixed hero and owner −1. | Reads the four bytes before `startingHero` and overwrites them if they encode −1. | Leaves the player array and preceding bytes untouched. The prisoner stays reserved. |
| `HOMM3_FIX_HERO_SCREEN_WIDGET` | Open the [hero screen](../src/Game/hero.cpp) and inspect the first widget access. | Calls `back()` on an empty vector. | Initializes the unused pointer to null. |

## Armies and AI

| Switch | Trigger | Off | On |
| --- | --- | --- | --- |
| `HOMM3_FIX_DISGUISE_EMPTY_SLOTS` | [Quick view](../src/Game/quickherowindow.cpp) a hero under Basic Disguise with a gap between stacks. | Compares the empty slot's creature at index −1. | Chooses the strongest occupied stack by AI value. |
| `HOMM3_FIX_HILL_FORT_EMPTY_SLOTS` | Visit a [Hill Fort](../src/Game/hillfortwindow.cpp) with empty slots and an upgradeable stack. Use Upgrade All. | Reads traits for creature −1 and can consult uninitialized upgrade states. | Skips both trait lookups for empty slots and marks them unavailable. |
| `HOMM3_FIX_NECROMANCY_EMPTY_SLOTS` | [AI Necromancy](../src/Game/ai_combat.cpp) after defeating a single stack. | Reads six empty slots at creature index −1. | Uses the defeated stack alone, retaining the usual minimum and cap. |
| `HOMM3_FIX_AI_RECRUIT_SELECTION` | [AI hiring](../src/Game/ai_player.cpp) when only the first offer remains and the AI meets the hiring limits. | A stale second score can skip the first hero. | Evaluates the first hero for hire. |
| `HOMM3_FIX_AI_RESERVE_VALUE` | Inspect [calculate_reserve](../src/Game/ai_player.cpp) with one Castle offering 1 Pikeman, 1 Archer and 4 Archangels. | The Archangels score −30,432 and the AI reserves 160 gold. | Their score is 35,104 and the AI reserves 20,100 gold. |
| `HOMM3_FIX_AI_SINGLE_RESERVE` | Repeat with just 1 Pikeman. | Unsigned subtraction skips the town, reserving zero. | Reserves 60 gold. An empty town still contributes zero. |

## Multiplayer

| Switch | Trigger | Off | On |
| --- | --- | --- | --- |
| `HOMM3_FIX_SAVE_DIFF_BOUNDS` | Compare equal eight-byte buffers in [CountSameBytes](../src/Game/diff.cpp). Also try one shorter buffer. | Reads one byte beyond the shorter buffer or both equal buffers. | Stops at the first end, keeping the run length and diff format. |

For invalid reads, inspect the index in a debugger or use a bounds
checker. An out-of-range access can appear to work. A crash is unnecessary
to confirm the difference.
