# Replacing ERA and WoG's shared script libraries

The port tracks the 2.306 source files in [ports.tsv](ports.tsv).
A library entry refers to the operations used by this pack. Third-party
ERM files cannot call the old receivers. Each port uses named Luau
functions and typed events. The C++ game owns interaction with live game
objects and the operating system.

## Weekly calendar

[Calendar](scripts/calendar.luau) chooses the next creature or resource on
`onCalendarPlan`. A refresh keeps a saved choice unless the week type changes.
Player armies retain their seven slots per hero. Mysticism uses a sample
from the same available creatures without replacing the forecast.
`onCalendar` is a read-only query for bonuses, descriptions and End Turn help.

The magic week has its own schedule. Advanced Classes draws it in
`onTurn` at priority 1700 on the first player's Monday after the opening
week. A separate `r.forecast.write` request sets the effect, including zero
for an ordinary week. A local player sees the saved result in the next step.

## Inventory and equipment

Each `onEquipment` listener sees the current hero and the physical layout after
the change. `inventory.body[0..18]` and `inventory.pack[0..63]` hold artifact
IDs and preserve gaps as `-1`. The matching `bodySpells` and `packSpells` entries
hold scroll spells or `-1` for other items. On removal, `changed` describes
the piece just removed.
Use [inventory.worn](scripts/inventory.luau) with `e.slot` to count the other
pieces of a set. Pass no exclusion to see the entire outfit.

An equip or removal may adjust primary skills, morale and luck. One listener
may lend or teach a rank on equip. Only a loan can be released on removal.
The game remembers that skill per slot. `loan == -1` means no reversible grant,
and `-2` denotes a legacy save without that record. Temporary combat swaps
cannot teach skills. The `restore` phase accepts only morale and luck. During
`combat` the only result is extra Power for that encounter.

## Town panels

To add a row, answer `onScreenControls` when `screen == "townMenu"`. Read
`city.visiting` and `room` before declaring the row. Supply a unique name,
an icon up to 64 × 288 pixels, a caption, a hint and right-click help. The
menu positions each row. Choosing it sends the name as `key` to the same
module's `onTownCommand` with a fresh city snapshot. A right click on a
building instead offers its building ID to listeners in priority order.
Check the visitor and the source on `start`. Returning `action="panel"`
and a template in `view.next` opens that listener's panel. Subsequent
`input` steps carry a `Window` and accept the same redraw commands and
message boxes as any other window. Use `view.values` for selections that
must survive the next click. The host checks the same town, owner and
visitor on every step.

A purchase can request one rank increase with `upgrade.index`, `expected`
and `rank`, and debit the wallet through `payment.change`. A successful
commit returns to `purchased` for a redraw with fresh balances. The
`closed` step runs even on Escape. An accepted close can open another
panel. On the final close of a building panel, read the current `built`
array and `demolition` flag. Return `resumeDemolition = true` only if WoG
may continue with its demolition question. A visitor change cancels the
request. See [the smith and enchanter](scripts/ac_workshop_menu.luau).

## From 9999 era - stdlib

| Legacy task | Interface in this branch |
| --- | --- |
| Key modifiers, saved mouse state and nested triggers | Each call gets its own immutable [event input](scripts/api.luau). See [screen input](../src/Game/era_input.cpp) and [key constants](scripts/keys.luau). |
| Start, load, daily and battle hooks | Register the relevant handler in the returned table. The game sends events directly from its scenario, calendar and battle code. |
| Dynamic array lifetime and callback arguments | Local sequences, typed records, closures and table.clone. Use table.insert, table.remove, table.concat and table.sort for push, pop, join and custom sort. |
| Array offsets, deletion and copying | [framework](scripts/framework.luau) provides move, section, splice, resize, fill, reverse, matches, unique and shuffle. To grow only, pass math.max(#items, minimum) to resize. |
| Bits, hashes and seeded random numbers | Use mask, indices, pack, unpack, encode, decode, hash, seedFor and draw in the same library. Save the returned seed when a sequence spans events. |
| Messages and formatting | Use Luau string functions, trim, decorate, formatQuantity, fuzzy and [messages.format](scripts/messages.luau). Load the matching `text_*` catalog and call [say](scripts/text.luau) with a key and its fields. It looks up the selected language and uses the packaged English string if no translation exists. |
| Install discovery, mod list, settings files and persistence | The [launcher](../launcher) and native profile loader own installation paths and settings. Read api.profile for the current selection. Save game state via named fields in [state.h](state.h) and the [save adapter](../src/Game/era_world.cpp). |
| Radio buttons, message boxes, hints, numeric input and custom windows | Return prompts, labels and actions to the host. See [landmark visits](../src/Game/era_landmarks.cpp), [editor dialogs](../src/Game/era_editor.cpp) and [native controls](../src/Game/era_dialog.cpp). |
| Stack actions, gear, primary skills and creature metadata | Use the specific combat, item, hero and creature events. The game resolves actual targets and validates changes to the result. |

An ordinary Luau sequence starts at one. Arrays in game events start at
zero and have a fixed size. For scenario offsets, `section(a, start, count)`
and `splice(a, start, count, additions)` accept zero-based offsets. A
negative start counts back from the end. A negative count leaves that many
trailing elements untouched. `slice(a, first, last)` uses one-based inclusive
indices. `matches` returns a zero-based index or -1 and a count.

## What the original functions do exactly

For readers of the scripts. The names are those of `9999 era - stdlib.erm`
(ESL below). Facts about the engine come from `Erm.pas`, `Extern.pas`,
`EraUtils.pas` and the code of the released `era.dll`.

### Numbers

- `VR:S a Rb` adds 0..b with both ends included, `R0/a/b` replaces the value
  with a..b. An empty range (`b < a`) gives `a` and draws nothing. So
  `S0 R0` is always 0. Both use the game's own generator (0x50C7C0).
  `T` instead of `R` uses a separate generator that never touches the game's.
- `F a/b` limits to `b` first and then to `a`, so an inverted range gives `a`.
- `:` truncates toward zero, `%` keeps the sign of the left side, `Sd>>n`
  shifts in zeros.
- `IntLog2` rounds **up** (`bsr` plus one for anything that is not a power of
  two) and gives 0 for values below 1. On a mask with one bit it is the index
  of the bit. On a mask with several bits it is one more than the highest.
- `SplitMix32` returns the minimum without touching the seed when the range is
  empty or holds one value. Otherwise it rejects biased words, at most 101 times.
- `MakeRngSeed` is the CRC-32 of its arguments as little-endian 32-bit words.
- `PackUnion` cuts a negative field to its bits; only a value above the field's
  maximum is an error.

### Arrays

- `Array_Shuffle` walks **forward**: item i is swapped with item `R0/i/last`,
  for every i including the last (which has nothing left to draw). A list of
  n items takes n - 1 draws. Use the same direction and ranges.
- `Array_Pop` takes from the end; an empty list gives 0 or an empty string.
  Shuffle and pop therefore reads the shuffled list backwards.
- `Array_SortedUnique` and `Array_Sort` sort ascending. `Array_CustomSort` is stable.
- `Array_Fill` takes value, step, first index, last index. The step is 0 when omitted.
- `Array_IndexOf` gives the first index, counted from 0, or -1.
- `Array_Resize` and `Array_EnsureMinSize` fill new items with 0 unless told otherwise.

### Heroes, artifacts and creatures

- `GetHeroPrimarySkillsWithoutArts` takes every equipped artifact off, reads
  `HE:F` and puts the artifacts back into their slots. The result is the stored
  skill, not clamped to 99 or to 1. Each step raises `OnUnequipArt` and `OnEquipArt`.
- `AddArtToHero` tries the doll first (0x4E32E0), then the backpack.
  It joins finished sets and checks the scenario's goals. With no room it
  returns 0 and the artifact is gone unless the script looks at the result.
- `EquipArtToSlot` puts the artifact into the given slot, or a free fitting one
  for -1. It returns 0 for a slot above 18. `UnequipArtFromSlot` **deletes** the
  artifact; the script has to keep it if it wants it.
- Slots 0..18 are the doll (13..16 machines, 17 the book, 18 the fifth
  miscellaneous slot), 19..82 the backpack. A slot blocked by a set holds 145.
- `GetMaxArtifactId` is 170, `GetMaxMonsterId` 196, `GetMaxHeroId` 155 and
  `GetMaxSpellId` **69**. A loop `re i/0/(max)` includes the last value.
- `GetUpgradedMonster` is WoG's own table (0x74ECD3): it knows the WoG upgrades
  and gives -1 without one. `GetDegradedMonCandidates` lists every creature
  whose upgrade is the given one, in ascending order.
- `MonCountToFuzzyText`: the friendly form uses column 1 of `ARRAYTXT.TXT`.
  WoG replaces that file, so the words carry the numbers: "Lots (20-49) of".
  Below 2,000 it is "A Legion (1000+) of"; from 2,000 it is a power of two with
  K+ or M+, in every form.

### Calendar and battle variables

- `OnEveryDay` runs once for each player's turn. `once` is 1 only for the first
  player of a day. It comes from `i^era_everyDayTimerLastDay^`, which only
  a new map resets (to -1), so loading a game does not repeat it. Weekday is `(day-1)%7+1`.
- `i^battle_ai_N^` is 1 for a side without an owner. `battle_isQuick` is forced to 0
  when both sides are human. `battle_isVisible` is 0 only for AI against AI or quick combat.
  `battle_hero_1` is -1 without a defending hero.
- `UpdateBattleVars` runs in load order at 9999, again after all handlers of
  `OnBeforeBattle` and `OnBeforeBattleUniversal`, and around `OnAfterBattleSetup`.
  A script that changes `BA:Q` or `BA:H` in between is seen only after that.
- `i^battle_round^` is a huge negative number until the first `OnBattleRound`,
  then `v997`: -1 while the field is set up (with tactics or without), 0 in the first round.
- `OnBattleStackObtainsTurn` swaps `battle_current_side` for a hypnotized stack;
  `OnBeforeBattleStackTurn` does not.
- `OnStartOrLoad(1)` comes after `OnAfterErmInited` on a new map,
  `OnStartOrLoad(0)` after every handler of `OnAfterLoadGame`.

### Dialogs

- `RadioDlg_Show` selects the last item added with `selectItem`, else the item set by
  `SelectItem`, else **Cancel** if there is a cancel button, else the first.
  Cancel gives index -1, value -1 and an empty tag. A list without items returns
  the same at once and shows nothing. At most 12 lines, Cancel included. An empty
  caption is shown as `-/-`.
- `PrepareMultiPicDialog` drops pairs whose type is -1 and creatures below 0
  and moves the others up.
- `ShowAnimatedDefDlg` without a file name is a plain `IF:M1` message.

### Settings and texts

- `ReadIniInts` and `ReadIniStrings` use the default for a missing **or empty** entry.
  Text that is not a number reads as 0. The ini file is shared by all games of
  the installation; it is not part of a save.
- `LoadIntGlobalsFromJson` leaves the variable alone when the key is missing. A value may be
  the name of a constant.
- `DecorateInt` groups with a **space** and leaves -1000 alone. `FormatQuantity` defaults to 5 characters
  and 4 digits, cuts instead of rounding and keeps trailing zeros ("1.20K").
- `Original bug:` `EnableErrors` mutes error messages just as `DisableErrors` does.

## What the original functions map to

`Array_*`, `NewIntArray`, `NewStrArray`, `PackUnion`, the string and file functions
and the saved event data have no port of their own: Luau tables, strings and
typed fields replace them, and a caller is judged by its own result.
[framework](scripts/framework.luau) holds those with a rule worth sharing: `draw`,
`seedFor`, `encode`, `decorate`, `formatQuantity`, `fuzzy`, `ceilLog2`.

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
