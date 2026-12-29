# Write a rule

A feature is one option a player can enable. Define it in JSON and place
its Luau functions beside it. Choose the simplest way to express the rule.

| What changes | Start with |
| --- | --- |
| A number, creature trait or starting resource | [A definition or constant](#start-with-one-number) |
| State, a cost, a reward or a random outcome | [A plan](#add-behavior-only-where-it-matters) |
| Targeting, reactions, UI or a sequence of choices | [An event handler](#handle-a-game-event) |
| The hero or town roster at the start of a turn | [A schedule](#schedule-a-turn) |
| Interactions at a map object | [A site](#attach-a-site) |
| Hero paths, skill ranks or commander training | [A progression system](#replace-a-progression-system) |

For editor completion run `python3 era/pack.py --sdk --add my_mod` from
the repository root. This writes the current declarations into
`my_mod/api/` using Python alone. Without `--add` the destination is
`era/rules/api/`. Edit the feature definitions and [game types](rules/api/game.luau)
at their source. The packer regenerates an SDK for the selected content
each time it stages a pack. [Build the tools](README.md#build-from-the-repository-root)
to package the mod.

## Start with one number

This is the entire [Short Map](examples/short_map) mod. Put the file in
`my_mod/adventure/lessons.json`. It limits a Learning Stone to 2,000 base
experience. The hero's ordinary Learning bonus still applies.

```json
{
  "short_lessons": {
    "description": "Limit the base reward from one Learning Stone to 2,000 experience.",
    "bindings": [{
      "name": "limit",
      "term": {"op": "cap", "n": 2000},
      "at": [{"on": "experience", "object": "learningStone"}]
    }]
  }
}
```

```sh
python3 era/pack.py --add my_mod --output build/extra/era.pack \
  --profile build/extra/era.cfg --enable veteran_students --enable short_lessons
```

Put the matching executable and DLL beside the new pack in a fresh build
folder. Point the launcher at that folder and enable both features in a
new profile. The generated `era.cfg` is for a manual start. The launcher
uses its own profile folder. Check a level 5 hero and a level 15 hero.
Veteran Students changes 1,000 to 1,400 and 2,400. Only the second award
hits the cap. No script, script ordering or manual visit flag is needed.

## Add behavior only where it matters

[Field Notes](examples/field_notes) teaches a hero with Wisdom. Studying
on the hero screen costs 10 mana and 100 movement. Casting in battle
also earns practice. Five practice points earn one permanent Knowledge.
The game already knows when a cast is complete and when a battle sticks.
The script only needs to remember whether this hero graduated.

```luau
local function graduate(progress: G.Gain, graduated: boolean): G.Step<boolean, G.Advance>?
    if graduated or progress.before >= 5 or progress.after < 5 then return nil end
    return {save = true, effects = {{op = "advance", id = "knowledge", amount = 1}}}
end
```

See [the full strict file](examples/field_notes/study/notebook.luau)
and [its three attachments](examples/field_notes/study/research.json).
`acted` can grant practice, `use` can also debit two pools, and `gain`
can store the flag and grant Knowledge. A jump from four to six counts.
A rematch discards the first attempt. Two different mods can earn the
same practice. Each keeps its own private graduation state.

## Package layout

```text
my_mod/
  adventure/lessons.json
  study/research.json
  study/notebook.luau
  profiles.json
```

* Put related definitions and strict Luau files side by side, one
  directory below the pack root. You can choose the folder names.
  The SDK reserves `api`. Each top-level key in a JSON file is a
  unique feature ID. Supply a description and its `definitions`, `bindings`,
  `events`, `attributes` or `setting`. `group` defaults to the filename, `media` can be
  `"wog"`, and `exclusive` names a role only one enabled feature may fill.
  `encounters` names formations such as `{"watch":{"pikeman":12}}`.
* Use `definitions` for starting resources, engine rules, skill rates,
  ordinary or Hill Fort upgrades and creature traits. `rules` turns
  switches of the engine and sets its limits, such as
  `{"rules": {"tavernPreview": true, "heroes": 5}}`. [world.py](world.py)
  lists them all under `Rules`. Starting grants add up. Of a limit that
  several features set, the largest number wins. Other competing
  assignments must agree. See [the definitions](native/definitions.cpp) and
  [creature examples](rules/battle/beasts.json).
* `artifacts` and `spells` in `definitions` ban things from the maps of the
  game, see [restrictions.json](rules/world/restrictions.json). A banned
  spell names the one a hero starts with instead. `spells.only` limits the
  bans to one source: `guilds`, `shrines`, `scholars`, `scrolls` or `heroes`.
* `banks` in `definitions` describes creature banks: the guards, where
  they stand, and four levels with their prizes, see
  [foundation.json](rules/scenario/foundation.json).
* `content` in `definitions` lists rows of tables that the game reads, such
  as [the objects of the map generator](rules/world/generation.json). `place`
  is the path of a row, the other fields are its cells. Features add rows to
  one table. The same cell must agree.
* A binding has `at` and either a named `term` or a `rule`. The latter is a
  file stem or `stem.member` for a table of rules. A short name resolves
  in the definition's directory first, then to a unique file elsewhere in
  the same add-on. Use `battle/orders.attack` to name the folder explicitly.
  Add a distinct `name` to reuse behavior in a second binding. All
  entries of one binding share its state definition. Each `on` has its
  own filters and `allow` list. A static term grants only itself.
* Behavior files start with `--!strict`. Require `"../api/game"` for types,
  `"../api/ids"` for the finite catalog and `"./helper"` for another
  behavior file. Return the rule or collection. `initial` is `nil` for a
  stateless rule. The packer supplies the SDK, generates an exact contract
  for each binding and checks every module. The linker checks the
  exported methods and initial values, including disabled features.
* Directory names, behavior file stems and feature IDs start with a lowercase ASCII
  letter, followed by lowercase letters, digits or underscores, up to 64
  characters total. Two add-ons can each have `battle/helpers.luau`.
  Use `require("./helpers")` in that folder or `require("../battle/helpers")`
  in another folder of the same add-on. The runtime keeps these imports
  private. Feature and encounter IDs are shared across the pack.
  A file may share a name with its feature. Local
  names for choices, encounter IDs and state fields can use camel case
  up to 32 characters. Treat a rename as a new pack.
* `--add DIR` extends the base pack. Repeat it for more directories.
  `--source DIR` chooses a different base. An optional `profiles.json`
  in the base selects lists for `Era`, `WoG` or `AdvancedClasses`.
  Add-ons cannot silently change those presets. `--enable` names one
  extra feature per flag. The packer checks the requested combination.
  With no output paths it just checks the pack.

Where an engine rule depends on the scenario, assign it in a handler of
`Configuring`, which runs at the start of a scenario and after every
load: `W.game.rules.levelCap = 74`. Any rule can read `W.game.rules`.

`Ready` comes later, when the map and the saved fields are there, also
after every load. Use it to change the tables of the game for this
scenario: `rules:breed` puts another creature into a dwelling of a faction,
`rules:speed` and `rules:trait` change a kind of creature. The game takes
these changes back when the scenario ends.

## Handle a game event

[Long Reach](examples/long_reach/battle) gives Pikemen a thrust at exactly
two hexes. A Halberdier deals twice as much damage. One proposal serves
hover, computer targeting, the click and the final order. Try the entire
mod in its own pack with `--source era/examples/long_reach` or include it
alongside other features with `--add era/examples/long_reach`.

```json
"events": {
  "Preferences": "long_reach.options",
  "Engaging": "long_reach.simulate",
  "Proposing": "long_reach.offer",
  "Performing": "long_reach.thrust",
  "Description": "long_reach.describe"
}
```

The [source](examples/long_reach/battle/long_reach.luau) imports the following modules.

| Import | Use |
| --- | --- |
| `../api/combat` | [Orders and damage modifiers](rules/api/combat.luau) shared with the shipped creatures |
| `../api/events` | Typed event inputs and drafts generated from the [engine records](schema.py) |
| `../api/game` | The current feature, settings, named stats, game names and random draws. Also the types for plans and effects |
| `../api/catalog` | Named indices such as `C.creature.pikeman`, `C.item.collarOfConjuring` and `C.spell.resurrection` |
| `../api/text` | A typed function per message in each feature |

Here is the decision at the center of the thrust. It returns nothing when
the order is not possible, and otherwise the line that describes it and
the deed.

```luau
local function thrust(stack: W.Stack, target: W.Stack, _computer: boolean): Combat.Offer?
    if H.gap(stack, target) ~= 2 or not target:is(C.trait.living) or target:is(C.trait.undead) then return nil end
    local life, count = target.life, stack.count
    local strength = if stack.creature == unit.halberdier then 2 else 1
    local damage = G.measure("power", math.min(life, count * strength), {
        creature = stack.creature, quantity = count, high = life,
    })
    if damage == 0 then return nil end
    return {
        hover = text.strike({attacker = stack.name, defender = target.name, damage = damage}),
        -- The computer finishes off the weakest.
        value = math.max(0, 1000000 - (life - damage)),
        act = function(_battle: W.Battle)
            target:lose(damage, -1)
        end,
    }
end

local reach = Combat.order({
    units = {unit.pikeman, unit.halberdier},
    target = "enemy",
    alternate = true,
    computer = function() return G.setting(G.feature()) ~= 0 end,
    hint = function(_unit: number): string return text.hint() end,
    weigh = thrust,
})
```

The game works out a battle between computers on paper. The handler of
`Engaging` asks for a real one when a side brings one of the units. `Proposing` asks what the stack could do to the stack under the
mouse, and for the computer what it could do to every stack. The highest
value wins. `Performing` asks once more, carries the order out and spends
the turn. A target that is gone by then cancels the order.

For a passive modifier, use `Combat.damage(adjust)`. Give `adjust`
the hit and the current damage and return the new amount. Wire its
`apply` and `estimate` to `BattleDamage` and `BattleEstimate` at the same
priority. The optional second argument supplies a cue when a hit changes
in battle. See [area evasion](rules/battle/responses.luau) and
[reborn heroes](rules/adventure/reborn_specialties.luau).

### Editing a draft

* Read facts from `e`. Write a scalar or one slot on `r`. A nested record
  can be aliased locally, as in `local cue = r.cue` followed by
  `cue.effect = C.effect.deathStare`. Assign booleans and named choices
  directly. Integer ranges and string capacities are in the generated types.
* Engine arrays use `0` through `#slots - 1`. Iterate them with a numeric
  loop. Ordinary local lists and the effects returned by plan functions
  start at one and support `ipairs`. Views expire when the function returns.
* One event can have several listeners. Use an array for several handlers
  or `{"rule": "file.export", "priority": 50}` to run a handler before
  priority zero. Ties use feature ID and then declaration order. Combined
  queries share one draft. A failed callback discards that entire draft.
  For actions, the game can request separate offers and commit each
  independently. A stack can execute only one order, so the first legal
  proposal wins for a given target.
* Keep previews deterministic. Use `G.roll(low, high)` only during an
  actual resolution. Its inclusive draw uses the game's random sequence.
  A cancelled prompt must never have taken a draw. Plans express a
  distribution and leave drawing to acceptance.
* Set `"setting"` for a feature's initial integer. A `Preferences`
  handler can offer up to twelve distinct single-bit flags with labels.
  The game remembers the selection in the profile and in the map.
  `G.feature()` is the current feature, including inside imported helpers.
  `G.provider("careers")` returns the selected owner of a shared role or
  `nil`. Use `exclusive` only when two implementations would contend for
  the same saved resource, such as a hero's standing orders.
* Some action snapshots include private `memory` cells. The owner is the
  current actor of that feature, for example the player in a turn summary.
  [Weekly artifact effects](rules/heroes/relic_inventory.luau) record the
  day before the first hero visit. A nested battle cannot grant them twice.
  Use a binding with a typed state record for accounts, progression and
  other structured data.
* A listener group with `"shared": true` accompanies any enabled feature
  from its own content root. It has no separate launcher entry. This is how
  [common rules](rules/scenario/foundation.json) travel with the shipped
  set. A standalone mod can supply its own.
* Use a list such as `"shared": ["choose_laws", "random_laws"]` for one
  [implementation](rules/world/laws.json) selected by several switches.
  Any one activates the group. Enabling both still registers one set of
  handlers, modifiers and private state. A shared group can also own
  an exclusive role, as in [WoG commanders](rules/heroes/companions.json).

For more involved decisions see [treasury shares](rules/economy/conquest.luau),
[officer training](rules/heroes/career_officers.luau) and
[Adventure Cave](rules/adventure/quests.json). An event can reuse the
same modifiers as a plan through [attributes](#adjust-an-ability).

## Schedule a turn

[Turn](rules/api/turn.luau) handles the calendar and actor order. In
`adventure/patrol.luau` this gives each hero a Pikeman every Monday
after the first day.

```luau
--!strict
local E = require("../api/events")
local Turn = require("../api/turn")
local C = require("../api/catalog")

local function patrol(e: E.TurnActor, r: E.TurnActorResult)
    Turn.join(e, r, C.creature.pikeman, 1)
end

local schedule = Turn.schedule()
local start = schedule.plan({fromDay = 2, passes = {{weekday = 1, run = patrol}}})
return {start = start, apply = schedule.apply}
```

Register `"events": {"Turn": "patrol.start", "TurnActor": "patrol.apply"}`.
The default schedule runs when a player starts a turn. Use
`time = "day"` for the whole map at dawn or `time = "firstPlayer"` for
the whole map as the first player starts. A pass can set `each = "town"`
or supply a `when` predicate. Up to five passes run in order. Later
passes see earlier grants. Share one schedule and one `apply` across
all the [plans of a feature](rules/heroes/class_mornings.luau).

## React to a step

`Stepping` runs as a hero leaves a square for the next one, for people
and for the computer. `here` is the square behind and `ahead` the next.
[Trail Finds](rules/adventure/trail_discoveries.luau) uses it for the
things that scouts find. It can award experience, offer troops with
`hero:offerTroops` or start a fight. The step is not taken if the hero
is lost in it.

## Attach a site

[Sunken Vault](examples/sunken_vault/adventure/vault.luau) adds a
service to every buoy. A visitor can pay for gems or fight for a larger
reward. It is written on the [new interface](DESIGN.md): the handler
receives the hero and the object as handles, asks, waits for the answer
or the battle, and pays out.

```luau
local function visit(e: E.Visited, _: E.VisitedResult)
    local hero, buoy = e.hero, e.object
    if not hero or not buoy or buoy.kind ~= C.object.buoy then return end
    ...
    local choice = ui:pick(words.offer(), {trade, fight})
    if choice == 2 then
        if not hero:fight(C.creature.waterElemental, guards) then return end
        reward = large
    ...
    owner:give(gems, reward)
    refill:set(buoy, game.day + 7)
end
```

`Visited` runs after the game's own visit. `Visiting` runs before it and
can take it over with `r.handled = true`. `Looking` extends the text the
player sees when pointing at an object. `Weighing` tells the computer
what a visit is worth when it plans its route.

### Clicks, keys and hints

Three hooks cover the game's screens. `Clicked` comes before the game
acts on a click, `KeyPressed` before it acts on a key, and the first
rule that sets `r.handled` takes the input. `Describing` lets a rule
write the line below a screen or the box of a right click. All three name
the `screen` and hand over the hero or town that the item stands for.

A subscription can name the cases it wants, so the script does not run
for the others:

```json
"events": {
  "Clicked": {"rule": "names.rename", "when": {"screen": "hero", "item": "name", "right": false}}
}
```

`when` works for every event and takes its choices, flags and numbers.
[The renames and the list order](rules/scenario/player_controls.luau) are
written this way.

`ScreenOpened` comes while a screen is put together. `ui:button` adds a
button there, `ui:row` a line to the System Options. Both give a handle
for the `hint`, the `help` and a `key`, and `Clicked` names the button:

```json
"events": {
  "ScreenOpened": {"rule": "peons.button", "when": {"screen": "town"}},
  "Clicked": {"rule": "peons.manage", "when": {"screen": "town", "button": "peons"}}
}
```

What a player chooses there usually belongs to the player and not to the
saved game. `State.profile("PeonsHidden", 0)` is a number that every game
of the profile shares. [Game Enhancements](rules/scenario/enhancement_menu.luau)
puts a row, a window and such numbers together.

### Change a number

`HeroNumber` comes when the game works out a number that depends on a
hero, such as the hit points of a creature or the reach of Necromancy.
`what` names it, so subscribe with `"when": {"what": "necromancy"}`.
`r.value` starts as the game's own result, and the rules change it one
after the other. The hook only asks: a handler can neither change the
game nor draw a random number. [schema.py](schema.py) explains each number.

### Ask the player

A handler asks through `W.ui` and waits for the answer. Every question
returns nothing, or `false`, after Cancel and when nobody at this
computer can answer, so the same handler serves the computer players.

| Call | Shows | Returns |
| --- | --- | --- |
| `ui:message(text, pictures)` | A text with up to eight pictures | |
| `ui:ask(text, pictures)` | The same with Yes and No | `true` or `false` |
| `ui:choose(text, pictures, cancel)` | Pictures to mark one of | Its number |
| `ui:pick(title, {rows})` | A list | The row |
| `ui:check(title, {rows}, {marked})` | Rows with check marks | The marked rows |
| `ui:amount(text, prompt, low, high)` | A line for a number | The number |
| `ui:input(text, prompt, limit)` | A line for a text | The text |
| `ui:shop(hero, {creature, count, ...})` | The recruitment window with up to four pages | How many of each |

`pictures` is a list of pairs, a kind from `C.picture` and a number:
`{C.picture.artifact, C.item.centaurAxe, C.picture.gold, 500}`. After them
`message`, `ask` and `popup` take a list of captions, a text for each
picture. An empty one keeps the text that the game shows there.
`ui:popup` shows a text while the right button is down, `ui:sound` plays
a sound and `ui:log` writes into the battle log.

When these do not fit, `ui:window(width, height)` opens a window of the
rule's own. Put items into it, wait for a click, change items, and wait
again:

```luau
local w = ui:window(320, 200)
if not w then return end
local visits = 0
local note = w:text(20, 20, 280, 60, "Nobody was here yet.")
local count = w:label(20, 100, 280, "Count")
w:okay(128, 140)
while w:wait() == count do
    visits += 1
    note.text = tostring(visits)
end
```

An item has `text`, `frame`, `visible`, `enabled` and more to read and
assign. `help` is what a right click on it explains. A list tells its
marked row in `row`. The window closes with `w:close()`, or when the
handler ends. [world.py](world.py) lists every member.

A mod can also lay a window out in a table, as WoG and its mods do.
`ui:layout("gem_blmr.txt", 510, false)` opens the window with the number
510 of that file, or gives nothing if the file is not installed. Its
items keep their numbers: `w:part(36)` finds one. An item that is
`inspectable` ends `wait` with a right click too, and `w.right` tells
which button it was. `w:peek()` shows the window beside the mouse for as
long as the right button is down. See
[the known sites](rules/scenario/remembered_sites.luau).

## Change the map or keep time

`MapPrepared` runs once on the first day, when the whole map is in place.
`DayStarted` runs before the first player's turn of a day, `TurnStarted`
and `TurnEnded` around every player's turn. A handler goes through the map
itself:

```luau
local function patrols(_: E.MapPrepared, _: E.MapPreparedResult)
    for _, mine in ipairs(game:objects(C.object.mine)) do
        local army = mine.guards
        if army and not mine.owner and #army.troops == 0 then
            army:add(C.creature.pikeman, G.roll(10, 20))
        end
    end
end
```

`game:objects(kind)` lists every object of a kind. An object can be
replaced, removed and filled, and `game:square(x, y, z):place(kind,
subtype)` puts a new one on open ground. These commands return `false`
when something does not fit. `game:creature(id)` and its likes for
artifacts, skills and spells are rows of the game's tables. Assigning a
field of a row, such as `unit.growth = 12`, lasts for the running game and
is saved with it.

The game prepares things itself between the listeners of these hooks.
A listener's `priority` is its place among them. See `beginMap` and
`newDay` in [era_world.cpp](../src/Game/era_world.cpp) and `startTurn` in
[era_rules.cpp](../src/Game/era_rules.cpp). Listeners of `TurnStarted`
above 10000 run early in the morning, the others once the income is
settled. `WeekStarted` comes before the first `DayStarted` of a week, when
towns and sites have grown, and `PlayerLost` when a player is out.

`TownNumber` lets a rule change a number of a town as the game works it
out. Here every town of five upgraded dwellings earns 250 gold more:

```luau
local function trade(e: E.TownNumber, r: E.TownNumberResult)
    local town = e.town
    if not town or e.what ~= "income" then return end
    local halls = 0
    for dwelling = 7, 13 do
        if town:growth(dwelling) > 0 then halls += 1 end
    end
    if halls >= 5 then r.value += 250 end
end
```

The game asks for such numbers often, also for a hint or for a computer
player's plans, so a handler reads and changes nothing.

`SetupReady` runs when everybody has heroes and towns and the first day
has not begun. It is the place to ask how the game shall be played.

## The older site interface

A building that WoG adds to the map is a pyramid with a subtype.
[Site](rules/api/site.luau) makes the three handlers for it: `look` for
`Looking`, `weigh` for `Weighing` and `visit` for `Visiting`. The rule
supplies the name, the hint, what a visit is worth to the computer and
the visit itself. See [Alms House](rules/adventure/alms_house.luau).
`Weighing` works for every other object too. Its result starts as the
game's own estimate.

The other WoG sites still use [V.site](rules/api/visit.luau) over the
older `Landmark`, `AdventureQuery` and `Visit` events until they move.

[State](rules/api/state.luau) saves numbers by name. The vault declares
`local refill = State.object("sunken_vault.refill")`, reads
`refill:get(buoy)` and writes `refill:set(buoy, game.day + 7)`. Fields
exist for the game, a player, a hero, a town, a kind of creature and a map
square. A field
nobody wrote is zero. `State.career` is a hero's field too, and the hero
takes it along to the next map of a campaign. The numbers of `State.band`
go along when a band wanders and end with it. A battle that is fought
again starts from the numbers it found.

`State.troop` names a number that goes with the troops of an army place,
into another place, another army, a town, a battle and home again. It is
gone with the troops. The declaration says how stacks share the number:

| Sharing | 20 with 300 join 30 with 100 | 10 leave a stack of 40 with 80 |
| --- | --- | --- |
| `"average"` | 50 with 180 | 30 with 80, 10 with 80 |
| `"divide"` | 50 with 400 | 30 with 60, 10 with 20 |
| `"total"` | 50 with 400 | 30 with 80, 10 with 0 |
| `"first"` | 50 with 100 | 30 with 80, 10 with 0 |

Recruits bring zero. Of two `"first"` numbers the receiving stack's is
kept, but the arriving one's when a player drops a stack on another or
whole armies join. `State.troop("camp.trophies", "total", {limit = 4})`
keeps stacks apart that have more than four trophies together, and
`{upgrade = 75}` leaves three quarters of a number when the troops are
upgraded. The guards of mines, dwellings and banks can carry numbers too,
a band that stands on the map cannot.

What rules set in `game.rules` and the speeds and traits of creatures are
not saved. `GameLoaded` runs when a saved game is there again, so that a
rule can set them once more. [law_effects](rules/world/law_effects.luau)
does this for the laws of the map.

`BuildingUsed` comes when a person clicks a building in the town screen.
Set `r.handled` to take the place of what the game does there. The
[war machine shop](rules/battle/machine_shop.luau) sells at the smithy
this way, at a map object through `Visiting`, and to the computer when a
turn begins or ends.

Four hooks tell what happens to heroes. `ExperienceEarned` runs when a
hero is given experience, with `battle` set if it comes from a battle the
hero takes part in. `Learned` runs later, when the game looks whether the
hero has reached another level, with all that came since the last look in
`gained`. `LevelGained` runs when a hero
reaches a level, before the primary skill and the skills to choose from.
Its `note` is one more line in the level window. `HeroesMeet` runs when
two heroes of a team meet, before they trade spells and troops, and
`HeroesMet` when they are done. A hero can
level up in a defense during another player's turn, so ask the hero's
owner: `owner:message`, `owner:ask`, `owner:choose` and `owner:window` answer whenever a
person plays that color at this computer. `ui` only speaks during the own
turn.

`HeroNumber` passes a number of a hero through every rule, for example the
movement points for a day. `what` names the number and `value` is what the
rules before this one made of it. The game asks often and for estimates,
so the handler may only read, and a feature should name the number it
wants: `"HeroNumber": {"rule": "travel", "when": {"what": "movement"}}`.

```luau
local function travel(e: E.HeroNumber, r: E.HeroNumberResult)
    if assert(e.hero):packed(C.item.bootsOfSpeed) > 0 then r.value += 600 end
end
```

The older layouts below serve the events that still carry their own
state. Keep each layout in one module, in declaration order.

| Layout | Lifetime |
| --- | --- |
| `State.slots()` on `state` | Eight fields at this entrance, shared by visitors |
| `State.slots()` on `personal` | Eight fields for the hero across copies of this site. Pass a counter as `perEntrance` to keep that field local |
| `State.memo()` on `memo` | Four fields for a visit that resumes after a choice or battle |
| `State.record()` | Sixteen fields per feature and actor. `AdventureEnter` has `memory` for the hero and `player` for the owner |

[Adventure Cave](rules/adventure/cave_journal.luau) shares a single layout
between its passages and rogue encounters. [Fishing Well](rules/adventure/well_catches.luau)
uses different memos for mutually exclusive offers.

## Follow a battle

A battle hook hands over the battle and its stacks as handles. A field
with a `?` in its type can be nothing, the others need no check. This rule
doubles fire damage against Mummies, as [Enhanced
Monsters](rules/battle/monster_instincts.luau) does:

```luau
local function exposure(e: E.Damaging, r: E.DamagingResult)
    local target = e.target
    if e.spell < 0 or target.creature ~= C.creature.mummy then return end
    if table.find(fire, e.spell) then r.amount *= 2 end
end
```

| Hook | When |
| --- | --- |
| `HeroFights` | Both armies are complete and the map still shows. It is called for the attacking hero, then for the defending one, also when the computer only works the fight out. `foe` are the troops of the other side. `hero:lend(spell)` lasts until the fight is over |
| `HeroFought` | The survivors are back on the map. The victor hears of it first, a beaten hero once everything is paid. `army` and `mana` tell what the hero had before |
| `Raising` | Necromancy looks for the fallen. `r.fallen` is the side it takes them from |
| `Engaging` | Whether and how two armies fight: by hand, quickly, on paper or not at all |
| `BattleSetup` | Both armies stand on the field |
| `BattleStarted` | The tactics phase is over, nobody has acted |
| `RoundStarted` | Every round, the first included |
| `StackEntered` | A summons, a clone or a reinforcement arrives |
| `StackReady` | A stack's turn comes up. Fear or bad morale can still take it |
| `StackTurn` | The stack acts, `again` for a second turn in the round |
| `Ordering`, `Ordered` | Before and after an order. `r.cancel` takes it back, with `r.lose` the turn is gone as well |
| `Aiming` | Nothing can take the order back any more. `r.aim` turns a shot to another stack, `r.spell` changes the hero's spell |
| `Attacking`, `Attacked` | Before and after one blow or volley. `r.silence` prevents the answer |
| `Damaging` | What a blow, shot or spell does to one stack. Change `r.amount` |
| `StackNumber` | The game works out how often a stack answers, the defense that meets a blow or how many rounds a hero's spell lasts. Change `r.value` |
| `Proposing`, `Performing` | A special order for the acting stack, see [Combat.order](rules/api/combat.luau) |
| `TroopsLost` | Creatures of a stack have died |
| `SpellCast` | A spell has been cast |
| `BattleEnded` | The battle is decided, the survivors still stand. `e.battle:offerRematch()` lets the player fight it again |
| `Looting` | The victor has the artifacts of a defeated hero. `r.trophies` shows what a rule adds to the spoils |

* The computer weighs thousands of blows in a turn. Let `when` pick out the
  calls a rule wants, such as `{"magic": true}` for spells or
  `{"number": "defense", "ranged": true}` for `StackNumber`.
* The game also asks `Damaging` for the forecast a player sees and for
  the computer's plans. Then `e.estimate` is set: the rule may change
  `r.amount`, but a command or a random draw ends it with an error.
* A stack has numbers to read and to assign, such as `stack.attack += 2`
  for the rest of the battle. `stack:change(C.stat.speed, 3, 2)` ends by
  itself after two rounds, this one included.
* `State.battle`, `State.side` and `State.stack` name numbers that are
  forgotten when the battle ends. If the player fights the battle again,
  those of the battle and of a side stay, the stacks are new, and heroes,
  players and other saved fields go back to what they were before it.
* `stack:wait()` and `stack:defend()` give an order in place of the player
  while `stack.awaits` is set, from a click as well as from `StackTurn`.
* `stack.troop` is the place in the army that a stack came from. A number
  of `State.troop` is read and written there, also during the battle.
* `require("../api/hex")` knows neighbors, distances and directions.
* `game:note(text)` writes a line to `era.log` while you test a rule.

## Replace a progression system

* [Lantern Guild](examples/lantern_guild/heroes/lanterns.luau) implements
  the `careers` role. [Career.paths](rules/api/career.luau) calls the same
  function to show a title and review eligibility. Use `Career.choose`
  during a review and `Career.promote` to record the path and active
  rank. The lesson callback grants a primary skill on qualifying levels.
  Secondary skills still end at Expert. A scenario that offers more
  skill ranks can set the engine rule `skillRanks` to four or five.
* [Field Mentor](examples/field_mentor/heroes/mentor.luau) gives every
  hero a companion and takes the role `commanders`, so WoG's own stay at
  home. `Learned` brings the experience of the hero, and the companion
  keeps it in fields of `State.career`, which go along to the next map of
  a campaign. `BattleSetup` summons it with the numbers of its level.
* WoG's Commanders are such a companion as well. A rule that needs one
  requires [commanders.luau](rules/heroes/commanders.luau): `Commanders.of(hero)`
  is the record, `Commanders.save` keeps a changed one.

Each example directory is a complete content root. Use
`--source era/examples/lantern_guild --enable lantern_guild` with the
pack and profile output paths, or use `--add` to combine roots. Enable
one implementation per exclusive role. For an introductory message,
use `TurnStarted` on the first day and remember it in
`State.profile("my_mod.notice.start", 0)`, which outlives saved games.

## Write text beside the action

Keep menu names in `label`, `choices` and `title`. Use `description` for the
launcher and the in-game rule book. The engine presents the decisions a
rule offers. A script never needs a dialog handle or a message ID.

When someone needs to see the terms before accepting, put a `receipt`
beside the binding's `state`. [Market loans](rules/economy/marketplace.json)
show a private statement to the borrower.

```json
"receipt": "{asset} outstanding {owed:int}, next collection day {nextDay:int}"
```

The account stores a resource, an integer balance and an integer date.
The linker checks each substitution against that record. A cleared
account has no statement. A map of accounts gets one line per entry,
headed by its key. A receipt can show up to six integer or enum fields
from the owner's record. Only a player, hero or companion can own one.
The statement comes from the proposed state during confirmation and
from the saved state when the owner reads it later.

Event handlers use sentences from their feature definition. These two examples come from
[town treasuries](rules/economy/towns.json) and
[treasure chests](rules/adventure/exploration.json).

```json
"messages": {
  "captured": "After securing {town}, you loot the treasury!"
}
```

```json
"messages": {
  "chooseScroll": "You find {gold:int} gold. Take a scroll of {spell} or gain {mana:int} spell points?",
  "gainMana": "You find {gold:int} gold and gain {mana:int} spell points."
}
```

* Use `{name}` for text and `{amount:int}` for a whole number. Names are
  local to the sentence. Reorder or repeat them freely. Use `\n` for a
  line break and `{{` or `}}` for the game's literal highlight braces.
  A value supplied by the game is inserted once. It cannot introduce
  another substitution.
* Use a short name local to the feature. A larger feature can group
  related sentences one level deep. In [Advanced Classes](rules/heroes/classes.json),
  the offer to forget a skill is in `messages.adventure.marketOffer`.
  Its text stays with the decision even when a translator moves the price.
* Put a whole sentence in each branch. The scroll offer and the full
  backpack reward need different information. Avoid empty entries,
  sentence fragments and strings that double as an action ID.
* The [message compiler](messages.py) derives call signatures from
  each feature. Repack after translating a sentence or changing its
  arguments. New messages and signatures require no engine edits.
  Rewording a sentence preserves the save identity. Changing a signature,
  rule, price, saved field or catalog changes that identity.

```luau
local T = require("../api/text")
r.message = T.treasury_spoils.captured({town = e.name})
local offer = T.deed_chests.chooseScroll({spell = name, mana = mana, gold = gold})
```

The installed game can supply a translation through a resource table.
`W.game:cell("znpc00.txt", 175, 1)` reads a cell of a text table that the
game or a mod brings, and `W.game:wording("wnd.level_up_dlg.skip_hint")` a
text of the chosen language. Both give nothing without the file.

## The ten plan functions

All functions take `(view, state)`. Omit unused functions. A `nil` return
declines the command or contributes nothing. Content chooses among the
following 28 sources. Each source supplies one view shape. It may impose
stricter limits than the function type.

| Function | Sources in `on` | View and permitted response |
| --- | --- | --- |
| `value` | `physical`, `spell`, `roster`, `mastery`, `experience`, `recovery`, `price`, `attribute` | Base, rank, level, quantity and optional hero, creature and resource. Return one arithmetic term. |
| `use` | `project`, `market`, `visit`, `journey`, `training` | Day, balances, optional party, choice, quantity and price. Offer a legal world change or a separate encounter. |
| `dawn` | `income`, `service` | Player or hero at turn start. Request resources, pools, recruits, items or progress. |
| `dusk` | `closePlayer`, `closeHero` | At turn close, request resources, pools or progress. |
| `deploy` | `deploy` | Formation or stack after tactics, round zero. Condition, temporary deployment or order. |
| `round` | `round` | One-based round and rank. Same operations as deployment. |
| `hit` | `melee`, `defending`, `strike` | Source and target health, actual health lost. Apply a condition or heal the bearer. |
| `acted` | `moveOrder`, `meleeOrder`, `shootOrder`, `castOrder` | Completed order, permanent kills and distance. Follow up, apply a condition or earn practice or credit. |
| `result` | `result` | Day, outcome, opposing army before losses, worth, experience value, difficulty and optional hero. Resources, item or progress. |
| `gain` | `gain` | Earned interval `before` to `after` on a named track. Advance a different track. |

The hero view has level, power, mana, maximum mana, skills and worn
items. A party adds movement, counts by creature kind, experience, an
optional specialty and the town where the hero is stationed. Treat absent
wallet, rank, gear and troop entries as zero. Use ordered iteration over
`Id.creatures` or `Id.skills` if needed. No mutable game handle escapes.

## Compose quantities

Sum flat changes and rates on the original base, then multiply by
each scale. The last two terms set bounds. One whole is 10,000 basis points.

```text
raw = (base + sum(add) + base * sum(baseRate) / 10000)
      * product(scale / 10000)
lower = max(engine minimum, all floor terms)
upper = min(engine maximum, all cap terms)
value = clamp(round down once(raw), lower, upper)
```

Thus +5, +20% of base and half of a base of 100 produce 62. Multiplying
a negative fraction rounds toward negative infinity. The resolver uses
exact integer arithmetic and rejects conflicting bounds. A `scale` of
5,000 halves the subtotal. A `baseRate` of -5,000 subtracts half the
original base. Those are different promises when combined. See
[combat examples](rules/battle/abilities.json) and
[the arithmetic resolver](runtime/resolve.cpp).

Use `"side":"defender"` for incoming damage. Damage may draw a term at
delivery. Other quantities must be deterministic and no quantity may
write state. `roster` takes a `stat` of `attack`, `defense`, `health`,
`speed`, `shots`, `growth` or e.g. `{"cost":"gold"}`. The rank is creature
tier. A species change affects all owners. `experience` currently takes
`"object":"learningStone"`. `price` modifies eligible hero bills. It
does not change all purchases in Complete.

### Adjust an ability

An `attribute` supplies one number to a script through `G.measure`. A second feature
can adjust that same number using `of`. For example, this binding
reduces the gold cost of Field Repairs by 20% without changing its
movement cost.

```json
{
  "name": "discount",
  "term": {"op": "scale", "n": 8000},
  "at": [{"on": "attribute", "of": "field_repairs", "stat": "cost"}]
}
```

The target must declare the stat. The available names are `cost`,
`reward`, `power`, `chance`, `limit`, `duration`, `growth` and `health`.
The adjustment applies when both features are enabled. Chances are in
basis points. Attributes can read the supplied facts and return a
deterministic term. They have no state, random draws or effects.

For example, [wages](rules/economy/calendar_rates.luau) use
`q.creature` and `q.quantity`. [Guild prices](rules/scenario/gem_rates.luau)
use `q.resource` and the spell's `q.level`. An absent identity is `nil`.
An unused rank, level or quantity is zero.

## Request effects

A step may contain `save`, `effects` or both. Each effect is a record
with one of the ten `op` names below. Authority is positive and local.
For example `"allow":{"resource":["gold"],"save":true}` grants a gold
change and a write to this binding's state. It grants no other resource.

| Operation | Fields | Meaning |
| --- | --- | --- |
| `resource` | `id`, signed `delta` | Treasury change in a named resource |
| `pool` | `id`, signed `delta` | Hero `mana` or `movement` |
| `recruit` | creature `id`, positive `count` | Join the real army subject to available slots |
| `item` | item `id` | Add to a valid inventory slot |
| `advance` | track `id`, positive `amount` | Earn progress. Level follows experience. |
| `apply` | condition `id`, `to` | Affect `self` or `target` when eligible |
| `fight` | encounter `id` | Enter a named neutral encounter |
| `summon` | creature `id`, positive `count` | Place a temporary stack if space permits |
| `recover` | positive `hp` | Heal wounds on the bearer |
| `act` | ability `id` | Ask for a legal follow-up order |

Most grants list IDs. Use `"recover":true` for healing and, for example,
`"apply":{"target":["stunned"]}` for conditions. `"recruit":"party"`
can reinforce only a kind already present. `"living":true` narrows eligible
opponents or a party. `permanent` excludes temporary formations. `skill`,
`worn`, `creature`, `companion` and `encounter` restrict bearers where the
view has one. A learned skill supplies its own rank. The
[linker](runtime/link.cpp) checks these combinations.

To request chance, grant `"draw":true` and return a distribution in place
of one step or term. The following has a 1 in 5 chance of applying stun.
Omitting `value` gives the other branch no effect.

```luau
return {draw = {
    {weight = 1, value = {effects = {{op = "apply", to = "target", id = "stunned"}}}},
    {weight = 4},
}}
```

Positive integer weights describe alternatives. A preview never rolls.
The combined distribution may have up to 256 branches, 64 attached
contributions and 32 effects per contributing step. No hidden branch may request
an ungranted operation. The engine can decline the whole proposal when
one branch cannot be delivered. Signed loans have definite terms.
`fight` must be the sole effect of a definite, uncharged visit without
a save. Commit any distinct earlier payment as its own decision.
[The fishing well](rules/adventure/fishing.luau) demonstrates this.

## Offers and costs

* Give a command a `label` or a `choices` map from IDs to labels.
  The selected ID becomes `view.choice`. For a route or a label alone,
  `view.choice` is `nil`. Include `nil` in the choice type if the same
  rule also serves commands with named choices or troop selections.
  Market `quantity` names the first and last lot sizes.
  Offer consecutive whole lots starting at the first size. The engine
  quotes that size to decide availability and finds the current maximum
  using the same snapshot. Use separate choices for disjoint offers.
  A `bill` is a resource map charged on acceptance. Read `price`
  for the actual amount after applicable discounts. Do not charge twice.
* A `project` sees the real building cost. If the agreed proceeds leave
  a shortfall or the town has already built today, the purchase fails.
  Player-only attachments may affect only resources and their own state.
* A `visit` names an `object`, optional `subtype` and a public `title`.
  Use `interval` for one acceptance per calendar period of that many days.
  A seven-day period resets on Monday. Each attachment at each site
  has an independent calendar. A troop selection uses either
  `"troops":"all"` or a growth factor and minimum, with `choice` set
  to a creature ID. The ordinary army must remain legal after payment.
  The [Tower](rules/adventure/quests.json) and [workforce](rules/economy/workforce.json) use both forms.
* A `journey` applies at a subterranean gate or two-way monolith. It
  can change only resources and pools. Native movement owns destination,
  route checks and transfer. An encounter `result` can point to a named
  formation or the outcome of an ordinary monster encounter. See
  [gate tolls](rules/adventure/visits.json) and [defeated camps](rules/adventure/camps.json).

## Who owns what

`owner` and `state` occur together. Default ownership is `none`. For state,
use `boolean`, a finite catalog type, a list of string alternatives,
`{"int":[0,30]}`, a `record`, an `array` with `limit`, a finite `map` with
`of`, or `oneOf` for alternatives. The initial value and every replacement
must fit. A saved `false` is a real write. Omission leaves state untouched.
The engine stores state by binding and actual owner.

| Owner | Lifetime and use |
| --- | --- |
| `player` | Private treasury account across the current map |
| `hero` | One hero's choices and progress on this map |
| `companion` | Companion progression attached to the hero |
| `site` | The visited object until it is removed or replaced |
| `species` | One creature kind for the whole map |
| `battleStack` | This formation in this attempt, invalidated on replacement |
| `sideTargetRound` | One acting side against one target this round, shared by split stacks |

`receipt` can expose selected numeric or enum fields to the holder of a
player, hero or companion record for consent. See [the two competing
loan rules](rules/economy/marketplace.json). Each state is limited to 4 KiB.
The saved runtime payload is bounded at 4 MiB. Battle records, provisional
writes and their draws are scoped to the current attempt.

The engine owns identities, storage, timing, legal targets, application,
rendering and random streams. Scripts can propose effects, rank targets
and supply prompts. They cannot patch functions, mutate input snapshots,
read another mod's private state or keep a reference to a live game object.
The linker rejects conflicting providers, unknown bindings and progression
cycles. The runtime shares immutable bytecode and SDK tables. Each call
gets fresh module locals. Use a saved record for facts needed later.

## Combine the examples

[Field Notes](examples/field_notes) teaches a hero through practice.
[Short Map](examples/short_map) limits a Learning Stone's reward. Each
uses its own directory. Build a single profile that enables both alongside
Veteran Students.

```sh
python3 era/pack.py --add era/examples/field_notes --add era/examples/short_map \
  --output build/addon/era.pack --profile build/addon/era.cfg \
  --enable field_notes --enable short_lessons --enable veteran_students
```

Use the new pack and profile with the matching executable and DLL in a
separate game folder. To see the files a standalone mod needs, open
[Field Notes](examples/field_notes/README.md).
