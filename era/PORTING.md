# Moving a mechanic to the rule interface

[DESIGN.md](DESIGN.md) says where the interface is going. This page says
how one mechanic gets there. [port.tsv](port.tsv) lists every old event
with its owning area and whether it is still `open`, has `moved`, or stays
with the `engine` because it belongs to the developer tools.

## What "moved" means

A mechanic has moved when all of this is true:

1. Its rule is Luau that reads handles and issues commands. See
   [Town Treasuries](rules/economy/conquest.luau) and
   [Sunken Vault](examples/sunken_vault/adventure/vault.luau).
2. Its events are gone from [schema.py](schema.py), unless another
   mechanic still subscribes to them.
3. Its C++ adapter is gone: the code that built the snapshot, validated
   the result and applied it. What remains in C++ is general: a hook
   point in [era_hooks.cpp](../src/Game/era_hooks.cpp) and members in
   `src/Game/era_world_*.cpp`.
4. Its saved state is in named fields of [State](rules/api/state.luau),
   and its entries in the `Field` enum of [state.h](state.h) are retired.
5. Its row in port.tsv says `moved`, with the hook it uses now.
6. The [game](../README.md#build) builds for Linux and Windows, the pack
   builds, and the game was run with the mechanic switched on. The commit
   message says what was seen in play and what was not tried.

A mechanic whose decisions are in Luau while its flow is still in a C++
adapter has not moved.

A mechanic that the engine carries behind a switch of `game.rules` has not
moved either, although its event is gone. It moves when its C++ is gone and
a rule does the work on general hooks. Then its switch is deleted as well.
[switches.tsv](switches.tsv) has a row for every switch and limit:

- `interface` is a preference of the screens, `limit` a plain limit of the
  engine. Both can stay.
- `repair` corrects mistakes one line at a time that no rule would ever vary.
  There are three such switches. `battleRepairs` for the shared rules of every
  pack and `engineRepairs` for one feature correct the game itself,
  `originalRepairs` corrects [the original ERA and WoG](#mistakes-of-the-original).
- `mechanic` is gameplay that the engine still implements. It is open work
  of the area in its row, like an open row of port.tsv.

Do not add a `mechanic` switch. A new `interface` or `limit` member needs
its row, or the build stops.

## Bindings

A mechanism older than the events let the `bindings` of a feature return a plan
that C++ carried out. All of them have moved, and the engine that ran them is
gone. [bindings.tsv](bindings.tsv) names the hook of each. What is left of the
bindings are the [terms](TERMS.md) that adjust a number of another feature.

## Adding to the interface

Add a hook or a member only when no existing one can express the need.

- **A hook** tells what happened and to whom, with handles. It carries
  no field that only one mechanic reads. Name it for the occasion:
  `Visited`, `TownCaptured`. Declare it in schema.py and fire it from
  era_hooks.cpp. One call site in the engine per occasion. Give it a row in
  the tables of [DESIGN.md](DESIGN.md#hooks), or the build stops. A number
  that the game works out is not a hook of its own but a choice of
  `HeroNumber`, `TownNumber`, `ObjectNumber`, `StackNumber` or `SpellNumber`.
  A click is a `Clicked`, and a fight has `HeroFights` and `HeroFought`.
- **A member** is a property or a command of a handle in
  [world.py](world.py), implemented once in `src/Game/era_world_*.cpp`.
  Name a property with a noun and a command with a verb. A member is
  about the game, never about a mechanic: `hero:teach(spell)` is one,
  `hero:commanderLevel()` is not. Look on the other handles first, whether
  one tells the same under another name.
- **A command checks everything itself.** It returns `Refused` for what
  the game cannot do now (no room, not enough gold) and `Fault` for a
  call that is wrong (an id out of range). It never trusts an earlier
  read. A command that would look a hero up in the game's list belongs into
  `resident` of world.py, because a guest of a battle is not in it.
- **Numbers that name something have names.** `C.resource.gold`, not `6`,
  and `C.color.none`, not `-1`. A new member of world.py or field of
  schema.py says which [domain](domains.py) its number belongs to.
- **A WoG concept is a library.** Commanders, henchmen, stack
  experience, Mithril, careers and officers keep their state in saved
  fields and export functions from a Luau module. Other rules require
  that module. The engine gets no entry for them.

## What not to do

- Do not add an event with a snapshot and a result record.
- Do not keep a phase, step or memo to continue after a dialog or a
  battle. Ask or fight inside the handler.
- Do not copy one mechanic's state into another mechanic's hook in C++.
- Do not test a feature's name in C++.
- Do not leave a mechanic half moved. If it cannot move yet, leave it
  as it was and write in port.tsv what primitive it waits for.
- Do not change what a player notices: numbers, odds, prices, limits,
  texts. If the original has a bug, keep it, [mark it and put its fix
  behind the switch](#mistakes-of-the-original).

## Mistakes of the original

A mistake that the original ERA, WoG or a mod still has stays as it is, and
its fix goes behind the feature `original_fixes`, which every preset leaves
off:

1. Read the original script or source first. If it does not have the
   mistake, ours does, and is repaired without a switch.
2. Keep the old way and mark the place with a comment that starts
   `Original bug:` and says in one or two lines what goes wrong. With this one
   spelling `grep -rn "Original bug" era/rules src include` lists them all.
3. Ask for the switch there and nowhere else:

   ```luau
   -- Original bug: the people ask the hero to pull down the haunted house, and
   -- then want to be paid for it like for a building they would rather keep.
   if restore and G.enabled("original_fixes") then price = 0 end
   ```

   If the fix needs a hook on which the rule does not listen yet, its own
   feature subscribes, and the handler does nothing without the switch.
   Where the mistake sits in C++, ask `originalRepairs()`, a switch of the
   engine that [`original_fixes`](rules/scenario/options.json) sets.
4. Add a row to [FIXES.md](FIXES.md): how a player gets there, what the
   original does and what the fix does.

The engine never asks for the feature by name. Mistakes of Heroes III
itself belong to the engine branch, behind [`HOMM3_FIX_BUGS`](../docs/optional-fixes.md).

## Order within an area

Start with mechanics whose events have one subscriber and no pause.
Leave the large shared events (Visit, BattleDeploy)
for last: move their subscribers off one by one,
and delete the event when the last one has left.
