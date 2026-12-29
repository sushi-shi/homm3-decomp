# The rule interface: where it is going

This page describes the interface that replaces the 313 snapshot events.
It is the plan the port follows. [AUTHORING.md](AUTHORING.md) still
describes the old events until a mechanic has moved.

## Why it changes

A rule could only read a snapshot record and fill in a result record. So
every mechanic needed its own pair of records and a C++ file that built
one and interpreted the other.

| Measured on 29 December 2026 | Count |
| --- | ---: |
| Events | 313 |
| Events with exactly one subscribing feature | 227 |
| Generated records and fields | 926 and 6,747 |
| Events whose C++ adapter contains the mechanic itself | 139 |
| Events whose flow is cut into phases around a dialog or battle | 57 |
| Lines of C++ in per-mechanic adapters | about 65,000 |
| Lines of Luau | 32,600 |

An inventory of all 313 events against a draft of this interface found
that 136 fit it unchanged, 122 need one more general primitive, 35 are
content tables, 15 are engine features and 5 are dead.

## The contract

1. **A hook says what happened and hands over handles.** A handle is a
   hero, a town, a player, a map object, a battle stack. The handler
   reads what it needs from the handle.
2. **A rule changes the game with commands.** The engine checks each
   command when it is issued and applies it at once. A command that the
   game cannot carry out returns `false`. A malformed one ends the handler
   and is logged.
3. **A handler may wait.** It can ask a question, open a dialog or start
   a battle and continue with the answer. No phases, steps or memos.
4. **A hint or an estimate may read and cannot change anything.** The
   engine refuses commands and random draws there.
5. **State is saved by name.** A rule names a field, such as
   `vault.visits`, for the game, a player, a hero, a town, a map square,
   an army slot or the current battle. Handles are not saved.
6. **Mechanics share through Luau.** A rule that needs another mechanic's
   state requires that mechanic's library. The engine copies nothing from
   one rule into another rule's event.
7. **The engine knows no mechanic by name.** Commander, Henchman, stack
   experience, Mithril, careers and officers are libraries over handles,
   saved fields, dialogs and battle commands. WoG gets no private entry.
8. **Order is stated.** Listeners of one hook run by priority, then by
   feature name. A random draw happens where the script asks for it.

## What a rule can reach

[world.py](world.py) is the whole list. The game's dispatch, the runtime's
handles and the Luau types are generated from it.

| Handle | Reads | Commands | State |
| --- | --- | --- | --- |
| Game | day, week, month, difficulty, map size, current player, rules and limits of the scenario, bans | set a rule or limit, ban a spell, artifact or skill, draw an artifact from the pool, save the game | built in part |
| Player | color, human, team, resources, towns, heroes | give and take resources, set team, activate a vacant seat | built |
| Hero | stats, skills, spells, worn and packed artifacts, army, position, movement, mana, level, class, owner | experience, stat, skill rank, spell, artifact, troops, movement, mana, teleport, dismiss, hire, rename | built in part |
| Town | faction, buildings, garrison, visitor, dwellings, owner | build, demolish, add stock, change owner or faction, allow or forbid a building | built in part |
| Map object | kind, subtype, position, owner, contents by kind | place, remove, replace, set contents, move | built in part |
| Map square | terrain, road, object, who sees it | change terrain, reveal, show to the player | built in part |
| Army slot | creature, count | add, remove, replace, upgrade | built in part |
| Battle | sides, heroes, field, round, hexes | obstacles, scenery, end, replay | built in part |
| Battle stack | creature, count, health, position, stats, flags, spells | damage, heal, kill, raise, summon, effect, stat change, move, act, change type | built in part |
| Catalog row | creature, spell, artifact, skill, hero type | override a value or a text for this game | built in part |
| Dialogs | | message, question, choice of pictures, list, check marks, amount, text input, popup, custom window, battle log line, sound | built |

## Hooks

About forty hooks replace the events. The count is how many of today's
events each family carries.

| Family | Hooks | Old events |
| --- | --- | ---: |
| Scenario | game start, load, map prepared, player lost, campaign hand-over | 63 |
| Time | turn start, turn end, week, month | 39 |
| Adventure | step, passable, visit, visited, look, map click, heroes meet, object restocked, adventure spell | 60 |
| Hero | hired, level, experience, item equipped, army changed | 13 |
| Town | captured, built, building used, recruit, upgrade offered, screen | 8 |
| Battle | setup, start, stack enters, round, stack turn, order, attack before, damage, attack after, stack killed, spell, end | 155 |
| Numbers | one hook for a number being computed: stat, movement, mana, cost, price, income, growth, luck, morale, chance | 37 |
| Interface | `ScreenOpened`, `Clicked`, `KeyPressed`, `Describing` | 46 |
| Computer player | what something is worth | 9 |

An event that served several hooks is counted in each.

## What does not become a hook

- **Content tables, 35 events.** Creature rows, bank levels, hero start
  data and similar tables are read from the feature definitions.
- **Engine features, 15 events.** The developer tools, the map
  generator's windows and the interface options stay C++ behind a switch.
- **Dead, 5 events.** Piercing, HeroNotes, Construction, SpellShare and
  Legion have no caller or no subscriber. Legion is the growth of bands
  beyond 4,000 that Neutral Growth describes, so it is ported, not
  dropped.

## Order of work

Each step is built with both compilers and run in the game before the
next one starts.

1. **Core.** Handles, the gate, waiting handlers, saved fields. Done:
   Town Treasuries runs on it.
2. **Reference ports.** One mechanic of each kind, written as the pattern
   the others copy: a visit with a choice, a payment and a fight; a
   battle number; a mechanic with state shared between rules; a custom
   window.
3. **The six areas.** Adventure, battle, economy, heroes, scenario and
   world, one worker each, deleting the adapter and the events of each
   mechanic as it moves.
4. **The engine side.** Replace the feature calls in the 82 engine files
   by the forty hook points.

Progress is measured by what is left: events in [schema.py](schema.py),
lines in `src/Game/era_*.cpp` that are not engine features, and `Era::`
references in engine files. Feature counts say nothing about it.
