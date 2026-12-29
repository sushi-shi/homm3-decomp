# Replacing ERA and WoG's shared script libraries

The port tracks the 2.306 source files in [ports.tsv](ports.tsv).
A library entry refers to the operations used by this pack. Third-party
ERM files cannot call the old receivers. Each port uses named Luau
functions and typed events. The C++ game owns interaction with live game
objects and the operating system.

## From 9999 era - stdlib

| Legacy task | Interface in this branch |
| --- | --- |
| Key modifiers, saved mouse state and nested triggers | Each call gets its own immutable [event input](scripts/api.luau). See [screen input](../src/Game/era_input.cpp) and [key constants](scripts/keys.luau). |
| Start, load, daily and battle hooks | Register the relevant handler in the returned table. The game sends events directly from its scenario, calendar and battle code. |
| Dynamic array lifetime and callback arguments | Local sequences, typed records, closures and table.clone. Use table.insert, table.remove, table.concat and table.sort for push, pop, join and custom sort. |
| Array offsets, deletion and copying | [framework](scripts/framework.luau) provides move, section, splice, resize, fill, reverse, matches, unique and shuffle. To grow only, pass math.max(#items, minimum) to resize. |
| Bits, hashes and seeded random numbers | Use mask, indices, pack, unpack, encode, decode, hash, seedFor and draw in the same library. Save the returned seed when a sequence spans events. |
| Messages and formatting | Use Luau string functions, trim, decorate, formatQuantity, fuzzy and [messages.format](scripts/messages.luau). The packaged [English strings](scripts/english.luau) and rule data modules replace table-string and JSON lookups. |
| Install discovery, mod list, settings files and persistence | The [launcher](../launcher) and native profile loader own installation paths and settings. Read api.profile for the current selection. Save game state via named fields in [state.h](state.h) and the [save adapter](../src/Game/era_world.cpp). |
| Radio buttons, message boxes, hints, numeric input and custom windows | Return prompts, labels and actions to the host. See [landmark visits](../src/Game/era_landmarks.cpp), [editor dialogs](../src/Game/era_editor.cpp) and [native controls](../src/Game/era_dialog.cpp). |
| Stack actions, gear, primary skills and creature metadata | Use the specific combat, item, hero and creature events. The game resolves actual targets and validates changes to the result. |

An ordinary Luau sequence starts at one. Arrays in game events start at
zero and have a fixed size. For scenario offsets, `section(a, start, count)`
and `splice(a, start, count, additions)` accept zero-based offsets. A
negative start counts back from the end. A negative count leaves that many
trailing elements untouched. `slice(a, first, last)` uses one-based inclusive
indices. `matches` returns a zero-based index or -1 and a count.

## From 9000 wog - stdlib

| Legacy task | Interface in this branch |
| --- | --- |
| Game, map and battle hooks | Call sites in the game emit events described by [schema.py](schema.py). Input records contain the relevant values from the map, town, player, armies or hero. |
| Traversal, ownership, visit state and object replacement | [Map sites](../src/Game/era_sites.cpp), [landmarks](../src/Game/era_landmarks.cpp), [conversion](../src/Game/era_conversion.cpp) and [factions](../src/Game/era_factions.cpp). The game resolves coordinates directly. |
| Coordinate seed, range, valid creatures, random units and neutral replacement | [wog.luau](scripts/wog.luau). Callers supply a roll and a predicate for level, strength, availability and exclusions. An empty pool returns -1. |
| Skills, name lists, pages and army capacity | [visits.luau](scripts/visits.luau) groups Warfare skills once and exposes the shared visit helpers. The native host checks recruitment resources and slots on commit. |
| Valid summon locations, obstacles and occupied cells | [summonPosition](../src/Game/era_site_battle.cpp) uses the 2.306 direction order, validates both halves of a wide unit, and stops after the first successful search pass. |
| Text, secondary effects, spell validation, costs and experience | The native callers use game tables and existing methods. The module handles only its rule or presentation decision. |

Raw addresses, memory patches, arbitrary DLL calls, process and file
operations, shared mutable ERM registers, legacy dialog IDs and debug
error suppression are intentionally absent from the SDK. There is no
generic command interpreter. Standard game dialogs stand in for custom
legacy windows. Visual effects, key timing, random draw order and language
coverage can differ.

## Verification

The framework probes in [properties.py](tests/properties.py) run through
the same library loader and event ABI as the game. They compare generated
sequences with Python list operations, the packed bit fields with word
operations and the seeded draws with an independent implementation of
the source algorithm. The [game tests](tests/integration.cpp) cover real
grid occupancy, resource transactions, save restoration and the native
adapters. These checks do not execute the old ERM runtime.
