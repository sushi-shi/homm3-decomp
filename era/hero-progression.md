# Hero skills and levels

The [authoring guide](AUTHORING.md) explains how to build a private rule.
Use the [generated SDK](scripts/api.luau) from the same revision as the
game. The game calls higher priorities first. A lower priority listener
can observe what the previous listener actually achieved.

## Spell point recovery

`onManaRecovery` reads the active policy at `rules`. An adjustment runs
at `before` prior to income. A replacement returns the complete `rate`
for the current outdoor, town or well visit. A supplement provides the
`ordinary` increment first, then a final mana value at `after` once guilds
have refilled their occupants. The latter also runs at map start. A hero
above the cap keeps the excess.

The supplement receives learned ranks up to Grandmaster, the skill's
flat and percentage bonuses and the Ammo Supply contribution. Its
`display` phase supplies the combined rate shown in the hero window.

## Commanders

The [Commander rules](scripts/wog_commanders.luau) use the same town
and map commands as other purchases. A hero arriving at an owned town
or using Shift at the Tavern can trigger `onTownCommand` with
`e.origin == "commander"`. Use `e.leader` for the applicant, who can
be in the garrison. Return `"offer"` with a notice to explain a refusal
or a question, a gold debit and `r.offer.operation` set to `"hire"`
or `"revive"`. A new recruit keeps the hero's Witch Hut lessons.
Revival keeps the fallen Commander's class, equipment and experience.

With class selection enabled, the same handler receives the answer in
`e.npc.choice` at step `"input"`. Values 0 through 8 select a class.
9 asks for the default. Keep the question and price unchanged. The game
checks the applicant, owner, town, funds and current Commander again,
then commits payment and [hero memory](module-memory.md) once. A
cancelled choice spends nothing. The [example extension](tests/extensions/commander_order/commander_drill.luau)
exercises cancellation, a changed price and a completed hire.

On the map, use `onAdventureUse` and inspect `e.companion.status`.
A [Witch Hut](scripts/wog_commander_witch_huts.luau) can teach a rank
or ability. A [Sanctuary](scripts/wog_commander_sanctuary.luau) can
revive the dead. A Power Stone can grant a permanent boost or an
[enhanced lesson](scripts/wog_enhanced_commanders.luau). Claiming the
stone consumes the chest and suppresses its ordinary gold reward.

`onCommanderProgress` separates an experience award from training.
A human choice returns only to the listener that proposed the lesson.
`onCommanderStats` supplies numbers for the requested context. A
deployed Commander settles once in the `settle` stage of `onBattleResult`,
after the player accepts the battle result.

## Equipment clicks

On the hero screen and at meetings, use `onHeroCommand` with
`e.control == "artifact"`. The index `e.slot` is the physical position.
`e.artifact.packed` distinguishes the backpack from worn slots.
`e.artifact.item` and `e.artifact.spell` identify this copy. A scroll can
hold spell zero. Other items have spell −1.

Return `"confirm"` and a prompt with exactly one proposed change.
For a switch, set `r.mask` to one bit and `r.disable` to its new state.
The [weekly gifts](scripts/wog_artifact_boost.luau) use the saved bits
above the [boots](scripts/wog_enhanced_artifacts.luau). To spend the
item, copy the slot and packed flag to `r.use`, then name the gain and
amount. Only the same listener receives `"accept"`. Return the same
change with action `"preference"` or `"consumeItem"` and no prompt.
The host checks the owner, selected copy, spell and switches again.
[Using equipment](scripts/es_sacrifice.luau) also shows how to order
a right-click preference ahead of a Ctrl-click exchange.

## Showing a skill

The ordinary skill layouts of `onHeroSheet` are `hero`, `preview`,
`meeting`, `overview` and `level`. A meeting has two sides. Each has
its own hero, skill order and eight places, even if the full hero screen
shows ten. Leave the layout empty in the `career`, `details` and `officer`
views. Those queries describe their own panels.

The default [layout](scripts/engine_heroes.luau) runs at priority −100.
[Scrolling](scripts/secondary_skills_scrolling.luau) runs at 300 and can
supply the layout first. A late listener can change a label on a visible
card. This example uses the first skill ID, Pathfinding.

```luau
--!strict
local api = require("./api")

local function label(e: api.HeroSheet, r: api.HeroSheetResult)
    for i = 0, e.places - 1 do
        if r.slots[i].skill == 0 then r.slots[i].label = "Pathfinder" end
    end
end

return { onHeroSheet = api.at(-200, label) }
```

A query cannot roll dice or spend credit. Skill IDs start at zero. An
empty slot has skill −1. A card has to show a learned rank, except in
the level view where the choices and their proposed ranks are fixed.
The game rejects a duplicate skill or a made-up rank and supplies the
last accepted layout to the next listener. A preview never changes
which skills have a place in a save.

## Responding to an action

`onHeroCommand` receives the control, viewer, owner and modifiers.
Each listener starts with a fresh reply. A valid claim ends the search.
A confirmation and any follow-up input return to that listener.
Cancelling ends the command.

[Primary points](scripts/es_custom_primary.luau) uses three phases.
`start` requests confirmation. `accept` asks how many points to buy.
`input` requests the gain using the confirmed price and the submitted
quantity. A whole point costs 100 units of credit. Always check
`e.room` as well as the balance. A different price, a transfer or a
reload during input invalidates the purchase. The
[test school](tests/extensions/hero_order/hero_school.luau) exercises
a valid price of 150 and a deliberately invalid price change.

## Awarding a level

`onHeroLevel` receives a separate proposal for each listener in each
phase. An unclaimed phase keeps the game's ordinary behavior. Check the
phase before drawing a random number. A single experience award can
advance a hero through several levels.

| Phase | When it runs | Examples |
| --- | --- | --- |
| `enter` | After the ordinary primary roll | AI map-rule gifts, Eagle Eye, Learning, spy recruitment and Warfare |
| `prepare` | After career eligibility is known | Adventurer offers and an early three-way choice under Advanced Classes |
| `lessons` | Before settling the primary | Officer, equipment and armor gains |
| `award` | Before native secondary draws | AI training, Scholar credit, banked primary credit and ordinary three-way choices |
| `learned` | After the skill decision | Review the hero's career. The learned skill is −1 if none was granted |
| `batch` | Once after the last level | Human map-rule gifts, shown eight at a time |

`previous` and `level` describe one step except during `batch`, when
they span the entire award. `setup` marks levels given while loading a
map. Check `interactive` for local prompts. An unowned hero has owner −1.

`ranks` contains current ranks through Grandmaster. `levels` contains
the ranks used to draw an offer. An Expert eligible for Master can count
as Advanced during that draw. In a native pair, −2 requests the ordinary
draw and −1 omits a slot. A replacement list must be dense and contain
at most three distinct skills. A ban on learning a new skill still lets
the hero improve an existing one.

For a bonus, request `grant` with `gains[stat] = 1` when `room[stat]` is
positive. This room measures the stored stat. A manual purchase has its
own lower cap. See [Learning](scripts/wog_learning_i.luau) for a bonus
with a localized note and [Third Class](scripts/es_third_class.luau)
for the full list of offers. The [untrusted test module](tests/extensions/hero_order/hero_bad.luau)
shows requests the host rejects without applying partial gains.
