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
6. Both compilers build, the pack builds, and the game was run with the
   mechanic switched on. The commit message says what was seen in play
   and what was not tried.

A mechanic whose decisions are in Luau while its flow is still in a C++
adapter has not moved.

A mechanic that the engine carries behind a switch of `game.rules` has not
moved either, although its event is gone. It moves when its C++ is gone and
a rule does the work on general hooks. Then its switch is deleted as well.
[switches.tsv](switches.tsv) has a row for every switch and limit:

- `interface` is a preference of the screens, `limit` a plain limit of the
  engine. Both can stay.
- `repair` corrects mistakes of the game itself, one line at a time, that no
  rule would ever vary. There are two such switches, `battleRepairs` for the
  shared rules of every pack and `engineRepairs` for one feature.
- `mechanic` is gameplay that the engine still implements. It is open work
  of the area in its row, like an open row of port.tsv.

Do not add a `mechanic` switch. A new `interface` or `limit` member needs
its row, or the build stops.

## Bindings

An older mechanism than the events is still in use: the `bindings` of a
feature, whose rules return a plan that C++ carries out, see
[PLANS.md](PLANS.md). [bindings.tsv](bindings.tsv) has a row for each place
where one of them is attached, apart from the `attribute` terms. A binding
has moved when a handler on an ordinary hook does the work with commands and
keeps its state in named fields. Its row then says `moved` and names the
hook. When the last user of a kind is gone, its part of `era_rule_*.cpp`, of
[rule_api.h](rule_api.h), of [game.luau](rules/api/game.luau) and of the
linker goes too.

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
- **Ids come from the catalog.** `C.resource.gold`, not `6`.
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
  texts. If the old code has a bug, keep it and note it in the commit.

## Order within an area

Start with mechanics whose events have one subscriber and no pause.
Leave the large shared events (Visit, BattleDeploy)
for last: move their subscribers off one by one,
and delete the event when the last one has left.
