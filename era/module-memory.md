# Saving a module's game state

Use `e.memory` to remember a fact across turns, battles and saved games.
A module gets **16 signed 32-bit integers per actor**, indexed from 0 to 15.
Each cell starts at zero. The game selects the actor and uses the listening
module's full pack ID. Other modules can use the same cell numbers safely.

## Example

This turn handler counts the days on which each player began a turn.
Saving and loading on the same day cannot count that day twice.

```luau
--!strict
local api = require("./api")

local LAST_DAY, DAYS_PLAYED = 0, 1

local function countDay(e: api.Turn, r: api.TurnResult)
    if e.phase ~= "begin" or e.subject ~= "summary" then return end
    if e.memory[LAST_DAY] == e.day then return end

    r.memory[LAST_DAY].write = true
    r.memory[LAST_DAY].value = e.day
    r.memory[DAYS_PLAYED].write = true
    r.memory[DAYS_PLAYED].value = e.memory[DAYS_PLAYED] + 1
end

return { onTurn = countDay }
```

The event is a read-only snapshot. Edit the existing result entries.
Set `write` to `true` for every value to save, including zero to clear a
cell. Leave other entries untouched. Values must be whole numbers from
−2,147,483,648 to 2,147,483,647. Keep counters within that range.

## Which actor owns a cell?

Check the event and result types in [the generated API](scripts/api.luau).
Only events exposing `memory` supply this state.

| Event | Actor | Where to write |
| --- | --- | --- |
| `onTurn`, day summary | Map | `r.memory` |
| `onTurn`, other summaries | Current player | `r.memory` |
| `onTurn`, hero subject | Current hero | `r.memory` |
| `onAdventureEnter` | Visiting hero | `r.memory` |
| `onAdventureUse` | Visiting hero | `r.options[i].change.memory` for each offered choice |
| `onTownCommand` with `origin == "commander"` | Applicant in `e.leader` | Read `e.npc.memory` and write `r.offer.memory` on hire or revival |
| `onAdventureEnd` | Visiting hero | `r.change.memory` |
| `onBattleReward` | Winning hero, when present | `r.memory` in a reward edit |

Handlers in one module share cells when their actors match. For example,
a hero's visit and that hero's turn see the same cell 0. A player summary
sees a separate cell 0. Record the purpose of each index in the module
and keep those meanings stable across updates.

The game checks the listener, actor, owner, snapshot and available space
before accepting an edit. A rejected request leaves its cells unchanged.
Only the chosen adventure option applies its edits. A cancelled choice
can still trigger a separate `onAdventureEnd` action. A turn summary
requesting a hero walk must leave its own edits empty. Write for each
hero in the subsequent callbacks.

## Existing save fields

These shipped modules use their original save fields when called for
a hero. Edits share the same validation and commit as the other cells.
Saving one of these values takes no additional name or value entry.

| Module | Hero cell | Value | Saved for |
| --- | --- | --- | --- |
| `wog_estates_ii` | 0 | Daily choice, 0 to 15 | Hero |
| `wog_estates_ii` | 1 | Latest resource kind plus one, 0 to 8 | Hero |
| `wog_estates_ii` | 2 | Has seen the introduction, 0 or 1 | Current owner |
| `wog_scouting_i` | 0 | Paused recruitment, 0 or 1 | Hero |

When a hero changes hands, Estates reads the new owner's introduction
flag. Other modules can use these same indices for their own data.

## Lifetime and compatibility

- Memory follows a hero's ID through changes of ownership. A change of
  owner invalidates an outstanding request. Keep player-specific records
  in player summaries.
- Retrying a battle restores the state from before the first attempt.
  A new map starts with empty cells, including the next campaign map.
  Luau variables captured by a function have no save or retry guarantees.
- Version 43 saves restore the map's module selection. Existing saves
  without memory read as zeros. Keep a backup before saving with a new
  module. Older builds can reject unfamiliar fields in a version 43 save.
  Hot seat players have distinct player cells. Network games run without
  modules.
- Use a stable filename. The packer accepts a lowercase letter or
  underscore followed by lowercase letters, digits or underscores, up to
  64 characters total. Reordering the profile leaves ownership intact.
  Renaming a module gives it a new identity. An inactive module's saved
  slot stays reserved even if all of its cells are zero.
- The first nonzero write reserves one of 4,096 module slots per map.
  Each four bytes of the name, rounded up, cost one saved entry. Each
  nonzero cell costs one more. The limit of 524,288 entries is shared
  with other script state. See `era.log` for rejected requests.
