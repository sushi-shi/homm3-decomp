# Write a rule

A feature is one option a player can enable. JSON describes it, and Luau
functions beside it do the work. Choose the simplest way.

| What changes | Start with |
| --- | --- |
| A new creature, its graphics, wandering encounters and dwellings | [Add a creature](tests/roster/README.md) |
| A playable project, its art and maps | [Build a project](tests/roster/README.md#build-a-project) |
| A new map location with hints, visits and AI valuation | [River Post](examples/river_post) |
| A wandering army with a destination | [Order a march](tests/roster/README.md#give-a-band-a-destination) |
| A number, a starting resource, a table of the game | [A definition or constant](#start-with-one-number) |
| Anything that happens in the game | [A handler](#write-a-handler) |
| A number of one feature that others can adjust | [A term](TERMS.md#adjust-an-ability) |
| Hero paths or commander training | [A progression system](#replace-a-progression-system) |

For editor completion run `python3 era/pack.py --sdk --add my_mod` from
the repository root. This writes the current declarations into
`my_mod/api/` using Python alone. Without `--add` the destination is
`era/rules/api/`. The packer regenerates an SDK for the selected content
each time it stages a pack. [Build the tools](README.md#build-from-the-repository-root)
to package the mod.

## Start with one number

This is the entire [Short Map](examples/short_map) mod. Put both files into
`my_mod/adventure/`. It limits a Learning Stone to 2,000 base experience. The
hero's ordinary Learning bonus still applies.

```json
{
  "short_lessons": {
    "description": "Limit the base reward from one Learning Stone to 2,000 experience.",
    "events": {"ObjectNumber": {"rule": "lessons.limit", "priority": -100, "when": {"what": "experience"}}}
  }
}
```

```luau
--!strict
local E = require("../api/events")

local function limit(_: E.ObjectNumber, r: E.ObjectNumberResult)
    r.value = math.min(r.value, 2000)
end

return table.freeze({limit = limit})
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
hits the limit. The low priority puts the limit behind every other rule.

## Write a handler

A handler is a function that runs on a hook. A hook tells what happens and
hands over handles to the things involved: a hero, a town, a map object, a
stack. This is most of [Town Treasuries](rules/economy/conquest.luau).
Whoever takes a town also takes its share of the former owner's stock:

```luau
local function capture(e: E.TownCaptured, _: E.TownCapturedResult)
    local town, former, incoming = e.town, e.former, e.incoming
    if not town or not former or not incoming or former == incoming then return end
    ...
    for id = 0, 7 do
        local stock = math.max(0, former:resource(id))
        ...
        if amount > 0 and former:take(id, amount) and incoming:give(id, amount) then
            table.insert(pictures, id)
            table.insert(pictures, amount)
        end
    end
    if #pictures > 0 and incoming.human and e.visible then
        W.ui:message(T.treasury_spoils.captured({town = town.name}), pictures)
    end
end
```

Its feature subscribes with `"events": {"TownCaptured": "conquest.capture"}`,
the file and the exported function. The files a handler needs:

| Import | Use |
| --- | --- |
| `../api/events` | The types of each hook, `E.TownCaptured` and `E.TownCapturedResult` |
| `../api/world` | `W.game` and `W.ui`, and the types of all handles |
| `../api/catalog` | [Names for numbers](#name-the-numbers): `C.creature.pikeman`, `C.item.collarOfConjuring`, `C.object.mine` |
| `../api/state` | Numbers that are saved with the game |
| `../api/origins`, `../api/artifacts`, `../api/towns` | The faction and class of a hero, artifacts that help with the same thing, the stages of a mage guild |
| `../api/text` | A typed function for every message of a feature |
| `../api/game` | `G.roll`, `G.measure`, `G.enabled`, `G.keep` and the types for [terms](TERMS.md) |

* **Read** from the event `e` and from handles: `town.owner`,
  `hero:skill(C.skill.wisdom)`. A type with a `?` can be nothing, so check
  it. The others need no check.
* **Answer** by writing fields of the result `r`. They start as the game's
  own answer.
* **Change** the game with commands and assignments: `hero:teach(spell)`,
  `town:build(id)`, `hero.mana = 10`. The engine checks each one and applies
  it at once. A command returns `false` when the game cannot do it now, for
  instance without room or gold. Rely on that answer and not on what you
  read before. A call that is wrong in itself, such as an unknown creature,
  ends the handler and is written to `era.log`.
* **Wait** where you need an answer. `ui:ask`, `hero:fight` and the like
  return when the player or the battle is done, and the handler goes on.
* **Do not keep handles.** They are valid during the call. Save the `id`.
* **Do not change a list that the game gives you**, such as `game:objects(kind)`
  or `hero.pack`. Take `table.clone` of it before you sort or shorten it.
* **Do not keep values in a module.** A module is made once for the whole game
  and cannot change after that. The packer refuses a function that assigns to
  a variable of its module or changes one of its tables, and a write that it
  cannot see ends the handler. Use `State` for what changes, and `G.keep` for
  a table that a rule builds from the game's files.

[world.py](world.py) lists every handle with its properties and commands,
and [schema.py](schema.py) explains the fields of every hook.
[The tables of DESIGN.md](DESIGN.md#hooks) show all hooks by family.

### Pick the calls you want

`when` compares fields of the event before the script runs. It takes
choices, flags, numbers and texts:

```json
"events": {
  "Clicked": {"rule": "names.rename", "when": {"screen": "hero", "item": "name", "right": false}},
  "HeroNumber": [
    {"rule": "aid.tents", "when": {"what": "tents"}},
    {"rule": "aid.healing", "when": {"what": "tentHigh"}}
  ]
}
```

The game asks some hooks thousands of times in a turn, such as `Damaging`,
`HeroNumber` and `StackNumber`. Use `when` there.

### The order of listeners

Listeners of a hook run from the highest `priority` to the lowest. Without
one it is 0. Listeners of equal priority run by the name of their feature,
and those of one feature in the order of its list. Each sees the result as
the ones before it have left it, and every change they made to the game.

* `Visiting`, `Taking`, `SpellCasting`, `Clicked`, `KeyPressed`,
  `Inspecting` and `Performing` can take the place of what the game does. The first handler that sets
  `r.handled` takes it, and the rest are not asked.
* `MapRead`, `MapPrepared`, `DayStarted`, `TurnStarted` and `TurnEnded` have
  steps of the game between their listeners. The priority is the place among
  them. See `beginMap` and `newDay` in [era_world.cpp](../src/Game/era_world.cpp)
  and `startTurn` in [era_rules.cpp](../src/Game/era_rules.cpp).
* A handler that fails is logged and its result dropped. What it had already
  changed in the game stays, and the other listeners still run.

### Numbers

Where the game works out a number, a hook passes it through the rules.
`r.value` starts as the game's own. Here [Siege Mastery](rules/scenario/battle_options.luau)
strengthens the towers and the moat of a hero who knows Ballistics:

```luau
local function fortification(e: E.HeroNumber, r: E.HeroNumberResult)
    if e.hero then r.value = G.measure("power", r.value, {rank = e.hero:skill(C.skill.ballistics)}) end
end
```

`HeroNumber`, `TownNumber`, `ObjectNumber`, `StackNumber` and `SpellNumber`
work like this. `what` names the number, and [schema.py](schema.py) lists
them. The game also asks for a hint or for a computer's plans, so these
handlers can read, but a command or a random draw ends them with an error.
The same holds for the hooks that only describe: `Looking`, `Describing`,
`Weighing`, `HeroText`, `Proposing` and `Damaging` with `e.estimate`.

### Random draws

`G.roll(low, high)` draws from the game's own random stream, both ends
included, at the moment the script asks. The draws are saved with the game.

## Ask the player

`W.ui` speaks to the person at this computer during the own turn. Every
question returns nothing, or `false`, after Cancel and when nobody can
answer, so one handler serves people and computer players.

| Call | Shows | Returns |
| --- | --- | --- |
| `ui:message(text, pictures)` | A text with up to eight pictures | |
| `ui:ask(text, pictures)` | The same with Yes and No | `true` or `false` |
| `ui:choose(text, pictures, cancel)` | Pictures to mark one of | Its number |
| `ui:pick(title, {rows})` | A list | The row |
| `ui:radio(title, {rows}, start)` | Up to twelve rows, one marked | The row |
| `ui:check(title, {rows}, {marked})` | Rows with check marks | The marked rows |
| `ui:amount(text, prompt, low, high)` | A line for a number | The number |
| `ui:input(text, prompt, limit)` | A line for a text | The text |
| `ui:shop(hero, {creature, count, ...})` | The recruitment window with up to four pages | How many of each |

`pictures` is a list of pairs, a kind from `C.picture` and a number:
`{C.picture.artifact, C.item.centaursAxe, C.picture.gold, 500}`. After them
`message`, `ask` and `popup` take a list of captions, a text for each
picture. An empty one keeps the text that the game shows there.
`ui:popup` shows a text while the right button is down, `ui:sound` plays
a sound and `ui:log` writes into the battle log.

A hero can gain a level in a defense during another player's turn. Then ask
the owner: `owner:message`, `owner:ask`, `owner:choose` and `owner:window`
answer whenever a person plays that color at this computer.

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
handler ends. [Bounties](rules/adventure/outlaw_bands.luau) draws its
posters this way.

A mod can also lay a window out in a table, as WoG and its mods do.
`ui:layout("gem_blmr.txt", 510, false)` opens the window with the number
510 of that file, or gives nothing if the file is not installed. Its
items keep their numbers: `w:part(36)` finds one. An item that is
`inspectable` ends `wait` with a right click too, and `w.right` tells
which button it was. `w:peek()` shows the window beside the mouse for as
long as the right button is down. See
[the known sites](rules/scenario/remembered_sites.luau).

## Name the numbers

A number that measures something is written as it is: an amount, a level, a
percentage. A number that names something is written as its name: a spell, a
side of the battle, a rank, a kind of object. The point is that the line is
easier to read, so plain numbers stay plain: `0` for none or not yet, `x < 0`,
a loop over both sides. `../api/catalog` has the names, `C.spell.bless` or
`C.side.attacker`, and the types that say which names a number takes:

```luau
local function bless(stack: W.Stack, rank: C.Mastery)
    if stack.side == C.side.attacker then stack:affect(C.spell.bless, 3, rank) end
end

for id = C.skill.first, C.skill.last do ... end
```

A thing of the game has the name that the player reads: `C.spell.implosion`,
`C.creature.walkingDead`, `C.hero.orrin`. In all but some of them it is the
engine's own word as well, so the way from one language to the other is always the
same: `eSpellBless` is `C.spell.bless` and `FOUNTAIN_OF_YOUTH` is
`C.object.fountainOfYouth`. Where the engine works with another word, such as
`eSpellDecay` for Implosion, the generated `api/catalog.luau` shows both. What
only the rules know is named in [domains.py](domains.py), where C++ gets it from
as well: `C.quality.relic` is `CatalogQualityRelic`.

Things that belong together have one name as well. The catalog asks beside the
names of a kind, in the plural, whether a number is one of them, and tells what
follows from another number:

```luau
if C.spells.strike(id) then ... end              -- not id >= C.spell.magicArrow and id <= ...
if C.creatures.commander(stack.creature) then ... end
local best = C.creatures.eighthOf(town.faction)
```

Each is one line of [domains.py](domains.py), and the engine has the same one:
`Era::Catalog::spellStrike(id)`. The generated `api/catalog.luau` lists them with
their members. What only your mod puts together is a function of your mod.

A kind of thing that only your mod knows gets a type and a table of the same
name in the module that owns it. Use the type wherever such a number goes:

```luau
-- What a lantern keeper can be.
export type Path = number
local path = table.freeze({none = 0, warden = 1, scholar = 2})

local function title(standing: {read path: Path}): string?
    return if standing.path == path.warden then "Warden" else nil
end

return table.freeze({path = path, title = title})
```

The packer follows every number to where it goes and refuses one that stands bare
in the place of a name, such as `hero:skill(10)` or `stack.side == 1`. It passes
the numbers that read as well without one:

* zero where it says none, unset or not learned: `rank == 0`, `kept:set(hero, 0)`,
* a test of the sign, `x < 0`, and `x < 1` for a rank,
* the 0 or -1 that a function or a choice answers for nothing, `return -1`, `or -1`,
  and the one that a variable or a record starts with,
* a short loop and a roll over all of a kind, `for side = 0, 1`, `G.roll(0, 6)`,
* a yes or no that is kept as 1 and 0, the first row, column or answer,
* a list that counts from zero, `{[0] = "None", "Basic", "Advanced"}`.

Zero is the name of a thing as well, and then it wants that name:
`stack.side == C.side.attacker`. The type `C.Amount` tells the packer that a number
measures something after all, for instance in a table whose rows mean different
things. If a single number has to stay bare, say why, in the line or above it:

```luau
local shape = 3 -- bare number: the picture file counts from there
```

[rule_names.py](rule_names.py) finds these numbers without packing, writes
the names that are beyond doubt, and compares two states of the rules:

```sh
python3 era/rule_names.py literals adventure        # the numbers that need a name
python3 era/rule_names.py fix era/rules/adventure   # write those that are certain
python3 era/rule_names.py constants 54 -1           # who is 54, and who is -1
python3 era/rule_names.py tables Path               # one table and how often each name is used
python3 era/rule_names.py same HEAD                 # nothing but names has changed since a commit
```

## Save numbers

[State](rules/api/state.luau) saves a number under a name. The vault of
[Sunken Vault](examples/sunken_vault/adventure/vault.luau) refills after a
week:

```luau
local refill = State.object("sunken_vault.refill")
...
if refill:get(buoy) > game.day then return end
refill:set(buoy, game.day + 7)
```

| Field | Belongs to | Lasts |
| --- | --- | --- |
| `State.game` | The scenario | With the saved game |
| `State.player`, `hero`, `town`, `creature` | A player, a hero, a town, a kind of creature | With the saved game |
| `State.career` | A hero | The hero takes it along to the next map of a campaign |
| `State.object` | A square of the map | Stays there when the object goes |
| `State.band` | A band | Goes along when the band wanders and ends with it |
| `State.troop` | The troops in a place of an army | Goes where they go, see below |
| `State.battle`, `side`, `stack` | The battle, a side, a stack | Until the battle ends |
| `State.profile` | The player's profile | Every game of the profile shares it |

A field nobody wrote is zero. `on` and `mark` read and write it as a flag. A
rule that needs the number of another mechanic requires that mechanic's
file and uses the field it exports. If a player fights a battle again, the
fields of the battle and of a side stay, the stacks are new, and all others
go back to what they were before it.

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

What rules set in `game.rules`, the speeds and the traits of creatures are
not saved. Set the first in `Configuring` and the others in `Ready`. Both
run for a new map and after every load. [The laws of a map](rules/world/law_effects.luau)
do it this way.

`Configuring` is also the place for the rows of the game's tables: the
numbers, prices and texts of creatures, artifacts, spells and skills, and
how heroes begin. They hold for the scenario and are not saved either:

```luau
local function crossbows(_: E.Configuring, _: E.ConfiguringResult)
    local archer = game:creature(C.creature.archer)
    if not archer then return end
    archer.attack = 7
    archer.ability ..= " They ignore a tenth of the target's defense."
end
```

Other features write into the same rows. By convention the numbers of
creatures have a priority of about -1000, what adds to them -1100 and what
multiplies the sum -1200, artifacts -2000, new sets of
artifacts -3000, spells -4000 and all texts -10000, so that a text can
quote any number.
A few properties, such as `creature.growth`, can also be assigned during
the game. That lasts and is saved.

## The map and the calendar

A new map calls these hooks in turn: `Configuring` before there is a map,
`MapRead` when it is read, `SetupReady` when everybody has heroes and towns,
which is the last moment to ask how the game shall be played, `MapPrepared`
when the whole map is in place, and `Ready` when the player is about to see
it. Then the days go by with `WeekDrawn`, `WeekStarted`, `DayStarted`,
`TurnStarted` and `TurnEnded`.

A handler goes through the map itself:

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

An object can be replaced, removed and filled, and
`game:square(x, y, z):place(kind, subtype)` puts a new one on open ground.
`object.kind` is what the map shows there. A hero hides what it stands on,
which is the `site`.

When a hero comes to an object, `Visiting` runs before the game's own visit
and can take its place with `r.handled = true`. `Visited` runs after it, also
when a rule took its place.
`Looking` extends the text that the player sees when pointing at an object,
and `Weighing` tells the computer what a visit is worth.
A building that WoG adds to the map is a pyramid with a subtype.
[Site](rules/api/site.luau) makes the three handlers for it. See the
[Alms House](rules/adventure/alms_house.luau).

## Screens

`Clicked` comes before the game acts on a click and `KeyPressed` before it
acts on a key. `Describing` lets a rule write the line below a screen or
the box of a right click. All three name the `screen` and the `item` and
hand over the hero or town that the item stands for. A click on a building
of a town names it in `slot`. The [war machine shop](rules/battle/machine_shop.luau)
sells at the smithy this way.

`ScreenOpened` comes while a screen is put together. `ui:button` adds a
button there, `ui:row` a line to the System Options. Both give a handle
for the `hint`, the `help` and a `key`, and `Clicked` names the button. In
[Workforce](rules/economy/workforce.json):

```json
"ScreenOpened": {"rule": "town_labor.button", "when": {"screen": "town"}},
"Clicked": {"rule": "town_labor.press", "when": {"screen": "town", "button": "Labor", "right": false}}
```

What a player chooses there usually belongs to the player and not to the
saved game, so keep it in `State.profile`. [Game Enhancements](rules/scenario/enhancement_menu.luau)
puts a row, a window and such numbers together.

## Fights

Two hooks stand around every fight, the battles that are played and those
between computers that the game only works out. `HeroFights` runs for the
attacker and then for the defender, when both armies are complete.
`HeroFought` runs when it is over, for the victor first and for a beaten
hero last. A rule that changes a hero for one fight does it in the first and
takes it back in the second. In [First Aid](rules/scenario/battle_options.luau)
a specialist casts healing spells and never loses the tent:

```luau
local keepsTent = State.hero("hospital.tent")
local function lessons(e: E.HeroFights, _r: E.HeroFightsResult)
    local hero = e.hero
    if hero.guest or not healer(hero) then return end
    for i = 1, math.clamp(hero:skill(C.skill.firstAid), 1, #healingSpells) do hero:lend(healingSpells[i]) end
    keepsTent:set(hero, if hero:wears(C.item.firstAidTent) then 1 else 0)
end

local function packing(e: E.HeroFought, _r: E.HeroFoughtResult)
    local hero = e.hero
    if keepsTent:get(hero) == 0 then return end
    keepsTent:set(hero, 0)
    if hero.owner and not hero:wears(C.item.firstAidTent) then hero:equip(C.item.firstAidTent) end
end
```

A `guest` leads one side for this fight only, such as the leader of a band.

`BattleSetup` to `BattleEnded` run only in a battle that is really fought.
Battles between computers usually are not. If a rule matters there, it asks
for a real one, unseen, with `r.play` in `Engaging`. [Combat](rules/api/combat.luau)
has `tactical` and `played` for this.

In a battle a rule reads and changes stacks. This one doubles fire damage
against Mummies, as [Enhanced Monsters](rules/battle/monster_instincts.luau)
does:

```luau
local function exposure(e: E.Damaging, r: E.DamagingResult)
    local target = e.target
    if e.spell < 0 or target.creature ~= C.creature.mummy then return end
    if table.find(fire, e.spell) then r.amount *= 2 end
end
```

* The game also asks `Damaging` for the forecast a player sees and for
  the computer's plans. Then `e.estimate` is set: the rule may change
  `r.amount`, but a command or a random draw ends it with an error.
* A stack has numbers to read and to assign, such as `stack.attack += 2`
  for the rest of the battle. `stack:change(C.stat.speed, 3, 2)` ends by
  itself after two rounds, this one included.
* `Ordering` can take an order back with `r.cancel`. `Aiming` comes when
  nothing can take it back any more, and can give it another target.
* `stack.troop` is the place in the army that a stack came from. A number
  of `State.troop` is read and written there, also during the battle.
* `stack:wait()` and `stack:defend()` give an order in place of the player
  while `stack.awaits` is set, from a click as well as from `StackTurn`.
* `require("../api/hex")` knows neighbors, distances and directions.
* `game:note(text)` writes a line to `era.log` while you test a rule.

### An order of its own

[Long Reach](examples/long_reach/battle/long_reach.luau) gives Pikemen a
thrust at exactly two hexes. One function decides whether the order is
possible, what line describes it, how much the computer wants it and what
it does:

```luau
local function thrust(stack: W.Stack, target: W.Stack, _computer: boolean): Combat.Offer?
    if H.gap(stack, target) ~= 2 or not target:is(C.trait.alive) or target:is(C.trait.undead) then return nil end
    ...
    return {
        hover = text.strike({attacker = stack.name, defender = target.name, damage = damage}),
        -- The computer finishes off the weakest.
        value = math.max(0, 1000000 - (life - damage)),
        act = function(_battle: W.Battle)
            target:lose(damage, -1)
        end,
    }
end
```

`Combat.order` makes the handlers for `Proposing`, `Performing` and
`Engaging` from it. `Proposing` asks what the stack could do to the stack
under the mouse, and for the computer what it could do to every stack. The
highest value wins. `Performing` carries the order out and spends the turn.
Try the mod in its own pack with `--source era/examples/long_reach` or
beside other features with `--add era/examples/long_reach`.

## Settings and shared features

* `"setting"` gives a feature an initial integer, which `G.setting(feature)`
  reads. If its bits are options, [Options](rules/api/options.luau) lets a
  person choose them on `SetupReady`, in a plain list or in a window of the
  rule. The choice is saved with the game and remembered in the profile.
  [Long Reach](examples/long_reach/battle/long_reach.luau) does it this way.
* `G.enabled("other_feature")` tells whether another feature is on.
  `G.feature()` is the current one, including inside imported helpers.
* `G.enabled("original_fixes")` asks whether the mistakes that the original
  ERA and WoG still have shall be repaired. [FIXES.md](FIXES.md) lists them,
  and [PORTING.md](PORTING.md#mistakes-of-the-original) says how a rule keeps
  one and its fix side by side.
* `G.measure(stat, base, facts)` is a number of the feature that others can
  [adjust](TERMS.md#adjust-an-ability).
* A listener group with `"shared": true` accompanies any enabled feature
  from its own content root. It has no entry in the launcher. This is how
  [common rules](rules/scenario/foundation.json) travel with the shipped
  set.
* A list such as `"shared": ["choose_laws", "random_laws"]` stands for one
  [implementation](rules/world/laws.json) that several switches select.
  Enabling both still registers one set of handlers and private state.
* `"exclusive"` names a role that only one enabled feature may fill, such as
  `careers`. `G.provider("careers")` returns the feature that has it, or nothing.

## Limits

The runtime stops a rule that runs away. The limits count work, not time,
so a rule passes or fails alike on a fast and on a slow machine. The
original ERA has none of them: there a script that loops forever hangs the
game.

| Limit | Value | The error |
| --- | --- | --- |
| Steps in one call of a handler | 20,000,000 | `execution budget exhausted` |
| Steps in one [term](TERMS.md) | 50,000 | `execution budget exhausted` |
| Memory of all handlers together | 32 MB | the rule ends with an out of memory error |
| Memory of all terms together | 4 MB | the same |
| Handlers that wait inside one another | 16 | `script dispatch nested too deeply` |
| A table given to `G.keep` | 8 levels, 65,536 values | `a kept table is too deep or too large` |
| A name or a choice passed to the game | 128 bytes | `invalid name or choice` |

A step is one turn of a loop or one call of a function. Every call of a
handler starts with all its steps. A handler that waits for a dialog or a
battle spends none while it waits, and the handlers that run meanwhile have
steps of their own.

The step limit only catches a loop that never ends. A handler may look at
every square of the largest map, 127,008 of them, a dozen times. A rule that
needs more than that is doing its work in the wrong place: ask the game for
the objects, bands or towns it wants, which `world` returns as lists.

A handler that a limit stops ends where it stood. What it had changed stays
changed, and the rest does not happen. The log names the feature and the
handler. On a slow machine a loop that never ends can hold the game for
several seconds before the error comes.

These limits guard against mistakes. They do not make a rule from a stranger
safe to run: a rule may do whatever the interface allows.

## Old events

The first version of these rules had 313 events of an older kind. Each
copied facts into `e` and took a plan in `r`, and an adapter in C++ carried
it out. All have moved to the hooks of this guide except the window of the
developer tools. [port.tsv](port.tsv) records for each old event which
hook or member took its place, for anyone who reads an old rule.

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
* Use `definitions` for starting resources, engine rules, skill rates,
  ordinary or Hill Fort upgrades and creature traits. `rules` turns
  switches of the engine and sets its limits, such as
  `{"rules": {"tavernPreview": true, "heroes": 5}}`. [world.py](world.py)
  lists them all under `Rules`. Starting grants add up. Of a limit that
  several features set, the largest number wins. Other competing
  assignments must agree. See [the definitions](native/definitions.cpp) and
  [creature examples](rules/battle/beasts.json).
* Put new creatures in [`roster`](tests/roster/README.md). The packer gives
  each one a name in `C.creature` and can export the numbers and map sprites
  to a tab-separated file with `--roster`.
* [`townScreens`](tests/roster/README.md#change-a-town-screen) describes a faction's
  panorama, building art, positions and click masks in drawing order.
* A creature in `creatures` can have the gifts that the game gives to one kind
  alone: `drain`, `stare`, `lightning` and `acid` are the chances in percent of
  the Vampire Lord's, the Mighty Gorgon's, the Thunderbird's and the Rust
  Dragon's blow, `resurrection` is the health that each of them raises as an
  Archangel does, and `teleports` lets it move like a Devil. `resistance` and
  `spellImmune` hold against magic, `elementalGuard` against Magic Elementals.
  See [creature_talents.json](rules/battle/creature_talents.json).
* `artifacts` and `spells` in `definitions` ban things from the maps of the
  game, see [restrictions.json](rules/world/restrictions.json). A banned
  spell names the one a hero starts with instead. `spells.only` limits the
  bans to one source: `guilds`, `shrines`, `scholars`, `scrolls` or `heroes`.
* `joinedSkills` in `definitions` lets heroes learn two to eight `skills` as
  one. They take one place and share their rank, and `shown` stands for them
  until a rule calls `hero:showSkill`. See Warfare in
  [machines.json](rules/battle/machines.json).
* [`banks` and `landmarks`](tests/roster/README.md#create-a-site) add
  named sites, with optional [random placement](tests/roster/README.md#add-a-site-to-random-maps).
  A bank describes defenders and one to four levels with their prizes.
  For replacements see [foundation.json](rules/scenario/foundation.json).
  A landmark is a location with behavior in [Luau](examples/river_post/mod/rivers/post.luau).
* [`randomTowns`](tests/roster/README.md#limit-the-factions-in-random-towns)
  lists preferred factions for random towns on generated and authored maps.
  The [wandering pool](tests/roster/README.md#draw-guards-and-rewards-from-the-roster)
  can supply the generator's guards and creature rewards.
* A named creature's [`appearance`](tests/roster/README.md#change-one-creatures-appearance)
  can change independently of its stats and other users of the same sprite.
* `content` in `definitions` lists rows of tables that the game reads, such
  as [the objects of the map generator](rules/world/generation.json). `place`
  is the path of a row, the other fields are its cells. Features add rows to
  one table. The same cell must agree.
* A rule is named by its file and its export, `stem.member`. A short name
  resolves in the definition's directory first, then to a unique file elsewhere
  in the same add-on. Use `battle/orders.rage` to name the folder explicitly.
* A binding has `at` and either a named `term` or a `rule` that returns one, see
  [Terms](TERMS.md). `allow` lists the operations that the rule may return. Add
  a distinct `name` to use one rule in a second binding.
* Behavior files start with `--!strict`. The packer supplies the SDK, checks
  every exported function against the hook that names it and analyzes every
  module. The linker checks the exports, including those of disabled features.
* Directory names, behavior file stems and feature IDs start with a lowercase ASCII
  letter, followed by lowercase letters, digits or underscores, up to 64
  characters total. Two add-ons can each have `battle/helpers.luau`.
  Use `require("./helpers")` in that folder or `require("../battle/helpers")`
  in another folder of the same add-on. The runtime keeps these imports
  private. Feature IDs are shared across the pack.
  A file may share a name with its feature. Exports can use camel case
  up to 32 characters. Treat a rename as a new pack.
* `--add DIR` extends the base pack. Repeat it for more directories.
  `--source DIR` chooses a different base. An optional `profiles.json`
  in the base selects lists for `Era`, `WoG` or `AdvancedClasses`.
  Add-ons cannot silently change those presets. `--enable` names one
  extra feature per flag. The packer checks the requested combination.
  With no output paths it just checks the pack.

## Replace a progression system

* [Lantern Guild](examples/lantern_guild/heroes/lanterns.luau) implements
  the `careers` role. [Career.bind](rules/api/career.luau) takes two
  functions: how a hero stands with a path, and which path to take now. It
  returns the handlers that show the title and ask the player.
  `Career.choose` puts the question. A lesson on `LevelGained` grants a
  primary skill on qualifying levels. Secondary skills still end at
  Expert. A scenario that offers more skill ranks can set the engine rule
  `skillRanks` to four or five, and `HeroNumber` with `skillCap` then
  tells which skills may rise.
* [Field Mentor](examples/field_mentor/heroes/mentor.luau) gives every
  hero a companion and takes the role `commanders`, so WoG's own stay at
  home. `Learned` brings the experience of the hero, and the companion
  keeps it in fields of `State.career`, which go along to the next map of
  a campaign. `BattleSetup` summons it with the numbers of its level.
* WoG's Commanders are such a companion as well. A rule that needs one
  requires [commanders.luau](rules/heroes/commanders.luau): `Commanders.of(hero)`
  is the record, `Commanders.save` keeps a changed one. The Henchman is built
  the same way, in [henchmen.luau](rules/heroes/henchmen.luau).

Each example directory is a complete content root. Use
`--source era/examples/lantern_guild --enable lantern_guild` with the
pack and profile output paths, or use `--add` to combine roots. Enable
one implementation per exclusive role. For an introductory message,
use `TurnStarted` on the first day and remember it in
`State.profile("my_mod.notice.start", 0)`, which outlives saved games.

## Write text beside the action

Keep menu names in `label`, `choices` and `title`. Use `description` for the
launcher and the in-game rule book. Handlers use sentences from their feature
definition. These two examples come from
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
W.ui:message(T.treasury_spoils.captured({town = town.name}), pictures)
local offer = T.deed_chests.chooseScroll({spell = name, mana = mana, gold = gold})
```

The installed game can supply a translation through a resource table.
`W.game:cell("znpc00.txt", 175, 1)` reads a cell of a text table that the
game or a mod brings, and `W.game:wording("wnd.level_up_dlg.skip_hint")` a
text of the chosen language. Both give nothing without the file.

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
