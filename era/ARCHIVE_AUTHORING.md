# Add a Luau rule to an ERA profile

> **Historical comparison only.** This guide describes the original
> 255-module port and the V1 interpreter. For the current runtime use
> [ERA Rules](README.md) and [Write a rule](AUTHORING.md). Use the archived
> revision with these instructions. At this revision comparison tools use
> `era/archive_pack.py`, `EraExports`, `EraSpec` and the separate `EraArchive`
> library. Never mix the two sets of files in a play installation.

This walkthrough adds [Field study](examples/stones/field_study.luau) to a
separate test build. A level 9 hero receives 1,400 experience at a Learning
Stone before the Learning skill is applied. Change one number in the launcher
to try a different reward.

Use the sources, launcher, game executable, script runtime and SDK from the
same revision. Follow the [build instructions](REFERENCE_PORT.md#build-from-the-repository-root)
to prepare the native `EraExports` checker and Luau 0.751 analyzer. Keep a
private copy of the complete working game build at `build/author/game`,
including `H3ERA.EXE` and `EraLuau.dll`. Close this copy and its launcher
before replacing its pack. Keep the standard build and its saves separate.

## 1. Start with one event

From the repository root, copy the example to your own folder.

```sh
mkdir -p build/author/rules
cp era/examples/stones/field_study.luau build/author/rules/
```

Read the `Handlers` type in the [generated SDK](scripts/api.luau). Each
entry names a supported subscription and its event and result types.
The game asks `onAdventureQuery` about different kinds of visits. This
rule checks the purpose, object ID and whether the hero has already used
the stone. The read-only `event.offer.visit` includes the hero's level.
For experience queries, `result.value` starts with the game award and
includes earlier subscribers' changes. Keep it between 0 and 10,000,000.

```luau
--!strict
-- Field study adds Learning Stone XP per level above one, before Learning.
--@setting 50
--@range 0 1000
--@option -
local api = require("./api")
local stone = require("./ids").object.learningStone

local function award(event: api.AdventureQuery, result: api.AdventureQueryResult, setting: number)
    local visit = event.offer.visit
    if event.purpose ~= "experience" or visit.object ~= stone or event.offer.used then return end
    local bonus = setting * math.max(0, visit.level - 1)
    result.value = math.min(10000000, result.value + bonus)
end

return { onAdventureQuery = api.at(20, award) }
```

The filename becomes the persistent ID `field_study`. The launcher derives
the title from the ID and the description from the first short `-- ` comment.
`--@setting 50` gives the rule a default of 50. `--@range 0 1000` gives
the launcher a slider with inclusive limits. `--@option -` records that
the rule has no WoG option number. Enable it in the launcher.

For a new rule, omit both numeric declarations to get a toggle. Use just
`--@setting` for a signed 32-bit integer. To restrict that number, add one
`--@range MIN MAX` line with two increasing signed 32-bit decimal bounds
separated by one space. The default must fit the range. If you give only
a range, the default is 1. The game checks active rules in both profiles
and saves. A superseded rule keeps its value until enabled again, so keep
old settings within bounds when updating a rule.

For another example, [add a town stipend](economy.md) and choose whether
Estates applies to it. The same guide covers loan offers, transfers and
the order of daily payments.

## 2. Check and build the pack

```sh
python3 era/archive_pack.py --add build/author/rules \
  --analyzer build/checker/luau-analyze --exports build/runtime/EraExports \
  --output build/author/game/era.pack
```

Use `--add` once per directory. Omit `--output` for a check without installing.
If the analyzer is on PATH, omit `--analyzer`. The checker can also be found
through `ERA_EXPORTS` or the locations listed in the build instructions.

The command stages the shipped sources and each directory's direct
`.luau` files in a private folder. It parses imports and exports and checks
the handler types without running the scripts. A successful build replaces
the destination pack atomically. The runtime compiles the selected source
when a profile starts. Rebuild after each edit.

- Use a unique ID of up to 64 characters. Begin with a lowercase ASCII
  letter or underscore, then use lowercase ASCII letters, digits and
  underscores. A second file with the same ID is an error. `api`,
  `contracts` and engine-owned builtins are reserved.
- Put `--!strict` first. Declare a helper with `--@library` on line two.
  Import it with a literal path such as `require("./study_math")`. The path
  uses its ID even if the helper came from another added directory. Helpers,
  the SDK and implicit engine services stay out of selectable lists and
  saved profiles. Only libraries can be imported.
- Export one literal table of named handlers. Put conditions inside a handler.
  A plain function has priority zero. `api.at` takes a signed integer priority.
  Higher priorities run first. Ties follow descending `--@number` and then
  profile order. For an event that requests an action proposal, follow the
  event's contract for a single subscriber. The host checks and commits it.
- A pack holds up to 1,024 sources including at most 512 selectable rules.
  Each source has a 1 MiB limit. The complete pack has a 24 MiB limit.
  Use regular files and directories. The packer skips subdirectories and
  rejects symbolic links to sources.

## 3. Try a duplicate profile

1. In **Installation**, point **ERA build** at your private game folder and
   click **Apply changes**. Start from an ERA profile and click **Duplicate**.
   Give the copy a distinct name.
2. In **Scripts**, search for `field_study` under **Other**. Enable **Field
   study**. For an isolated comparison, disable **Advanced Learning Stones**.
3. Start a fresh local scenario. With a base award of 1,000 at level 9,
   expect 1,400 at the default setting and 1,200 at 25. At zero, the listener
   still runs and leaves the award at 1,000. Network games skip scripts.
4. To test an edit, double the bonus in your own file, rebuild and start
   again with the same profile at 25. The nominal award becomes 1,400.
   Changing the script's default leaves saved profile settings intact.

## Add a paid weekly action

[Weekly muster](examples/muster/weekly_muster.luau) is a second example.
Add `--add era/examples/muster` to the build command, enable `weekly_muster`
in the duplicate profile and set the price in gold. The default is 75.
`--@range 0 2147483647` makes the price nonnegative.
The rule serves each player, including the computer. On the second Monday,
an owner with 150 gold and two eligible heroes gains one creature for each
hero. A price of zero makes both purchases free. Disable the rule in the
profile to stop it.

Each `onTurn` call starts with one fresh snapshot. A listener can handle
more than one phase. To make a decision at the right moment, check
`e.phase` before requesting any work.

| Phase | Subject of the first call | When it runs |
| --- | --- | --- |
| `day` | Map, player −1, no treasury | Once before the new day's seats |
| `begin` | Active player | Before the previous player's settlement |
| `settle` | Previous player | Once on handoff, including the previous day's last player |
| `ready` | Active player | After settlement, before the map's timed events |
| `end` | Active player | Once the decision to end the turn is confirmed |
| `restore` | Map, player −1, no treasury | When a save rebuilds the creature table |

Use the same calendar calculation on `day` and `restore` to grant a lasting
creature bonus. Set `r.creature.unit`, `hp` and `gold` to the creature ID,
total extra hit points and total increase in full recruitment price for the
date. The engine remembers each rule's contribution for that creature
until the table resets. It applies only the increase since the last call.
This request must stand alone on a summary. It is the only change allowed
during `restore`, so loading a game cannot pay out a second daily reward.

The first call has `e.subject == "summary"`. Ask for a walk by itself.
The game then calls only that listener again for each eligible subject.
`changes.heroes(e, r)` requests all owned heroes in ID order, including
garrisons. Use `r.walk = "roster"` instead for the player's mobile heroes
in roster order. Both walks give `e.subject == "hero"`. Each visit sees
the balances left by the preceding purchase. Empty stacks cannot receive
a count. A change to an existing stack retains its identity and equipment.

To transform one worn item, set `r.equip.slot` to an occupied body
position and `r.equip.item` to the new artifact ID (7–128). Make this
a separate hero response. The game checks the slot, the original item's
spell and the map's artifact restrictions before unequipping anything.
A reserved result ends this sequence. A legal roll of the same artifact
resumes with reply zero and leaves the equipment untouched. A changed
item resumes with reply one. See the [Magic Wand](scripts/engine_relics.luau)
for rolling the second result only after the first succeeds.

A map-day listener can use `r.walk = "actors"` with `r.actors.scope = "all"`
to visit every living owner's heroes or towns in ID order. In a hero
callback use `r.action = "bless"` and set `r.slot` to an occupied troop
position to give that species Prayer through the current week. The
[weekly blessing](scripts/engine_turns.luau) includes duplicate stacks
in its selection. The `e.relics` flags at indices 0 through 2 identify
which expansion artifacts in positions 141 through 143 are installed.

For a new stack set `r.join.count` and fill `r.join.units` and
`r.join.amounts` from slot zero. Submit that offer on its own. The game
first tries to merge a single stack. A full army can bring up a join
dialog when `e.interactive` is true. `e.solo` indicates Go Solo, where
the computer controls a human seat and no dialog is shown. See
[Scouting](scripts/wog_scouting_i.luau) for an example. Its saved pause
flag lives in that module's hero cell 0. [Estates](scripts/wog_estates_ii.luau)
uses its own hero cell 0 for the daily resource. The two values are
independent. See [module memory](module-memory.md) for save compatibility.

Use `changes.room(e.wallet, r.payment, resource)` to check how much of
one resource the player can receive. The check accounts for the balance,
the pending change and the size of the saved number. A rule can pay a
partial amount, as [Mithril](scripts/wog_mithril.luau) does with gold,
or require space for the whole gift, as Estates does.

Use `changes.objects(r, kind, subtype)` in a `day` or `begin` summary
to visit map objects in order. Omit the subtype to include all variants.
Each call adds a new pass. Set the fourth argument to true to visit only
exposed triggers. Set the fifth to true to include a different kind in
the previous pass. Each `object` call identifies the site in `e.site`.

On a map day, inspect `e.guard.kind` before editing the current site's
defenders. The [neutral rules](scripts/neutral.luau) use `replace` for
a complete seven-slot army, including the prize at a bank. An empty
bank accepts a `timer` or a `refill` request. After a successful refill
the listener receives the rolled army and rewards with `e.guard.fresh`
set, so it can calculate catch-up growth. A visit to an unclaimed
abandoned mine also exposes its guards through `onAdventureEnter`.
A guard change must stand alone.

Use `r.walk = "inventories"` for the same ID order as `"heroes"`
with `e.hero.inspected` true. Every occupied backpack slot also has
its current artifact class, combination status and scroll level in
`e.hero.details`. The view includes stored primary skills in `raw`,
remaining points in `room`, the spellbook in `spells`, whether the
skill list is `full` and each army slot's creature `attributes`.
The hero's strongest temporary movement bonus is `e.hero.haste`.

To spend one item, set `r.use.slot`, `r.use.packed`,
`r.use.gain` and `r.use.amount` as a separate request. A gain of
`"movement"` also takes a duration in `r.use.days`. A successful
exchange with `r.step` set resumes on a fresh hero. The
[computer's equipment choices](scripts/es_sacrifice.luau) use this
to spend at most one scroll, one banner and one other artifact.

An inspected hero can receive one `r.hero.prize` in a separate response.
Use only the fields listed here. The game checks the slot, skill limit,
army or map position before applying the reward.

| `kind` | `id` | `amount` | Result |
| --- | --- | --- | --- |
| `stow` | Artifact | | Put one ordinary item in the first backpack gap |
| `spell` | Spell | | Add a missing spell to an equipped book |
| `lesson` | Skill | | Teach one rank up to Expert |
| `primary` | Primary skill | 1 through `e.hero.room[id]` | Increase a permanent primary skill |
| `reveal` | | 1–64 | Reveal this radius around a placed hero |
| `twice`, `freeAttack` | Creature in the army | | Give its species two attacks or no retaliation for the rest of the game |
| `encounter` | Opponent | Stack size | Fight on this hero's tile and end this visit |

Set `r.speciesTraining` in `onScenario` to enable the two species bonuses,
including restoration when loading a save. An encounter ends the current
hero's sequence, so leave `r.step` at zero. An ordinary experience grant can
set `r.hero.capNotice` for the local player's level limit message.

To charge one item, return `r.use.gain = "exchange"` with its exact
`slot` and `packed` flag. Supply one prize other than `stow` or `encounter`,
a positive `r.hero.movement`, or positive count changes for existing stacks.
The item is removed only after validation. The game discards an inspected
hero's pending offer if equipment, traits or the army changed during the
dialog. See [weekly artifact trades](scripts/wog_artifact_boost.luau)
for matching the rolled choice to both the confirmation and the reward.

Two other walks work one offer at a time. They never accept an extra
payment, hero edit, memory write or walk on the same response.

* Use `r.walk = "markets"` during the map day or the first player's ready
  phase. Each vacant slot arrives as `e.subject == "offer"`, starting with
  the guild at market −1. Request `r.offer = "treasure"`, `"minor"`,
  `"major"` or `"relic"`. The game draws from its live artifact pool. The
  next call has the proposed item, price and requested quality. Return
  `"accept"` to stock it, request another draw or leave the slot empty.
  The walk stops drawing at an empty pool or 10,000 attempts for a slot.
  [Artifact Market](scripts/es_artifact_market.luau) rolls once per vacancy.
* Use `r.walk = "dwellings"` on the owner's turn. Set `r.compare` to a
  creature ID for its current fight value in `e.stock.comparison`. Each
  `"stock"` call pairs one source slot with one owned town, in roster
  order. Leave `r.send` alone to try the next town. Return `"hold"` to
  leave the stock at the dwelling or choose `"basic"` or `"upgraded"`
  for a full transfer into an eligible building. [Military Duty](scripts/es_military_duty.luau)
  shows how to stop at the first qualifying town even if its bin is full.

The example uses [changes](scripts/changes.luau) for the payment, growth
and receipt. All three are still proposals when the handler returns.
The host checks ownership, funds, occupied slots and capacity together.
The receipt lives in cell zero of the [hero's private memory](module-memory.md).
It follows the hero on transfer and reload. A failed payment writes
nothing. Each other module has its own cell zero.

To move recruitment to Tuesday, change the weekday comparison from 1
to 2. To give two creatures for one payment, request 2 in `changes.grow`
and require `stack.count <= 2147483645` before charging. Keep the priority
below 2600 to run after Leadership. A rule can check the current phase,
weekday, absolute day, week and month without consulting a global timer.

Test the example in a temporary game folder with
`python3 era/tests/extensions.py --wine --exports build/runtime/EraExports --only weekly_muster`.
The [native checks](tests/muster.h) exercise exact payment, garrisons,
nonliving units, insufficient funds, a full stack, reload and transfer.

### Ask the player during a turn

Use `e.interactive` to check whether the current subject can receive a
prompt. A local player can answer on the active seat during `begin`,
`ready` and `end`. The computer, Go Solo, remote players and object
walks receive no prompts. The first call for each subject has
`e.step == 0` and `e.reply == 0`.

For example, the following listener offers one wood for one gold.
It checks both balances again on the reply and shows the receipt only
after the game commits the exchange.

```luau
local function barter(e: api.Turn, r: api.TurnResult)
    if e.phase ~= "ready" or e.subject ~= "summary" or not e.interactive then return end
    if e.step == 2 then
        r.prompt.kind, r.prompt.text = "notice", "One wood delivered."
        return
    end
    if e.wallet.resources[6] < 1 or e.wallet.resources[0] >= 2147483647 then return end
    if e.step == 0 then
        r.prompt.kind, r.prompt.text = "question", "Buy one wood for one gold?"
        r.step = 1
    elseif e.step == 1 and e.reply == 1 then
        r.payment.change[6], r.payment.change[0] = -1, 1
        r.step = 2
    end
end
```

A prompt goes in its own response. A positive `r.step` (1–65535)
requests a fresh snapshot for the same listener and subject. A question
returns 1 for Yes or 0 for No. A notice may end the sequence, or return 1
to a requested step. Both allow up to eight pictures. Set
`r.prompt.count` and fill each `r.prompt.pictures[i].kind` and
`.number` from index zero. A single picture may carry its own
`r.prompt.caption` of up to 23 bytes. Leave all unused fields at zero.
Set `r.prompt.wide` for the eight-picture layout even with three or
fewer pictures. A caption uses the standard one-picture layout.

For a whole number use `"amount"`, an optional `r.prompt.title` and
inclusive nonnegative `.minimum` and `.maximum`. Omit pictures. Empty
or invalid input and Cancel return −1, so a valid zero is distinct.
A successful gameplay change can also request a follow-up with reply 1.
A memory write alone, a walk or a player transfer cannot request one.
Each listener gets at most 16 prompts in 24 calls per subject. Pending
questions and replies have no save data. A change of seat, owner, map or
active profile discards them. See the [turn probe](tests/extensions/turn_order/turn_probe.luau)
for the full purchase.

A hero can receive free troops through a separate `r.join` request. Fill
`count` consecutive entries of `units` and `amounts` starting at zero. Offer one
to seven stacks of 1–32767 creatures each. A local player can distribute the
group in the native window. Set `leaveGuards` to use the mine garrison title.
With one stack and `leaveGuards` off, the window opens only if the army has
no room. Computer players and Go Solo use automatic recruitment. Request a
positive `r.step` for a fresh view if the hero gains any offered creatures.
For a sequence of separate offers use `r.join.individual` instead of
`leaveGuards`. This form resumes even if all offers were declined, with
`e.reply` equal to zero when the army gained nothing.

### Place and find hidden encounters

The [night scouting rules](scripts/night.luau) use the scatter stage of
`onMapScan` to request one attempt for every 36 map squares. Each clear
square gets one `onMapSite` call. A merchant can request a treasure or
minor artifact with `action = "artifact"` and `quality = "common"`.
The same listener receives its item and rarity on the next call. The
stored encounter keeps that item, price and other terms across saves.

From day two the `ready` phase makes one placement attempt per seat.
The following `roster` walk supplies up to 25 distinct offsets in
`r.search.dx` and `r.search.dy`, each between −2 and 2. A hero stops
at the first eligible offer. The game reserves this placement and search
service for the module that owns the saved encounters. To adjust patrol
range, change `reach` while keeping the route within those 25 squares.

An eligible square calls [the offer script](scripts/night_offers.luau)
with `e.offer.visit.origin == "search"`. An ordinary visit passes through
untouched. Set `r.mode = "cards"` to claim the encounter. The script
quotes signed amounts in `r.cards.payment.change` and chooses for the
computer with `r.pick` (1 accepts). A portrait marked `look` opens the
hero screen. Set `revise` for a deterministic lesson that depends on the
current army. The dialog then displays the new terms after each edit.
Only explicit acceptance applies them. A different hero, stack, seat or
saved game invalidates the previous answer.

### Follow one hero command

A secondary skill icon sends `onHeroCommand` the local hero, viewer,
skill rank, description and button state. A confirmation returns to the
same listener with `e.phase == "accept"` only after Yes. The game checks
that the selected hero, owner, skill page and preference still match.
[Scouting](scripts/wog_scouting_i.luau) uses this to pause recruitment.

The [espionage module](scripts/wog_espionage.luau) claims the other click.
Its [orders](scripts/spy_orders.luau) use the shared box fields, with a
positive step and a stable key per selectable row. A zero key, an
unmarked row or canceled input ends the command. No answer is saved.
The host checks the same assignment again before starting a mission.
Only its owner receives `onHeroAssignment`. Another module cannot claim
a town or inspect an enemy treasury by subscribing to that event.

To change the waiting time, edit `delay`. To change the available
missions, update `allowed` and `briefingMenu` together. The game
resolves the typed town and spell names against live locations and
guilds, commits validated transfers and opens the returned
[report pages](scripts/spy_reports.luau). The `spies` and
`fix_espionage` native checks cover these boundaries.

### Offer buildings for an artifact

A left click sends `onTownCommand` the building number with
`e.origin == "activate"` and `e.step == "start"`. Use
`e.works.available` to choose up to four distinct, unbuilt structures
whose prerequisites are legal. The garrison and visiting heroes have
separate arrays of worn items. A slot of `-1` cannot pay.

The [Statesman's Medal](scripts/wog_artifact_boost.luau) checks the
garrison first. It returns `r.action = "construct"` with the payer,
slot, ordered building IDs and a question showing the item in
`r.construction`. A refusal continues the ordinary click. The game
checks the town, both heroes, the equipment and the building list
again before building. The `reach_relics` check replaces the offered
item while the question is open.

## Add a screen control and a route warning

[March reserve](examples/screens/march_reserve.luau) adds a row to
**System Options → Other Settings**. It also handles Alt + right-click
on an explored destination. The game finds the route. The script compares
that cost with the selected hero's remaining movement and the player's
reserve. The warning changes only the text of the report.

Build the example in the private game folder used above. Add the other
`--add` directories too if the duplicate profile still needs them.

```sh
python3 era/archive_pack.py --add era/examples/screens \
  --analyzer build/checker/luau-analyze --exports build/runtime/EraExports \
  --output build/author/game/era.pack
```

Enable **March reserve** in the duplicate profile and start a local game.
The default reserve is 200 movement points. A trip costing 601 of the
hero's 800 points shows “Below reserve by 1.” Set the reserve to 100 in
System Options and try the same trip. The warning disappears. A canceled
edit preserves the current value. Each hot-seat player has a separate
value until a map is loaded, when the launcher setting applies again.

Three listeners handle the screen.

* `onScreenControls` checks the surface and available room. An Options
  row needs a unique local name, caption and help. For a positioned button,
  supply an installed DEF, its rectangle and any shortcut. The host checks
  the whole contribution before hiding a label or attaching a widget.
  Give the same module a command handler for that control. A town button
  with `needsTownMenu = true` follows the availability of menu rows,
  including changes to the visitor and ownership.
* `onScreenCommand` receives the declared button's name on activation.
  A command sets `action = "prompt"` and supplies the range in `prompt`.
  Only that listener receives the answer. The host advances `step` and
  supplies `reply`. A canceled or invalid amount yields −1. Other clicks
  use logical roles such as `"map"` and are offered in priority order.
* `onScreenHint` supplies text. The first valid `message` wins and the
  host appends the valid `suffix` values in priority order. The example's
  priority of −20 lets GEM supply the shortcut and description when present.
  Both hint and control queries are read-only.

To exercise the actual listeners and game controls after building the
native integration host, run the focused extension group.

```sh
python3 era/tests/extensions.py --only march_reserve --wine \
  --analyzer build/checker/luau-analyze --exports build/runtime/EraExports
```

## Diagnose and roll back

A syntax error includes the source file and line. A signature error names
the source and export. Correct the cited rule and run the same pack command.
For a stale SDK, use matching sources and binaries. Only regenerate the SDK
when developing the engine itself.

If a selected rule fails to initialize, the game stops loading the profile.
Open **Installation → Copy profile path** and read `era.log`. A failing
event discards that subscriber's result changes. Later listeners can still
run. Changes to private variables and draws already consumed remain in
effect. Use the host's `api.draw` for deterministic choices and
`api.drawApart` only when the event calls for the separate stream. Each
enabled module has its own VM. Locals are recreated on load, so store lasting
state through a supported game action. Run only trusted local code.

To disable the rule, clear its checkbox. To remove it completely, disable it
in each affected profile, archive the matching pack with old saves, then
rebuild without its `--add` directory. If you already removed the file, the
launcher reports the missing ID. Clear it under **Scripts → Enabled**.
Version 43 saves restore their own module list and settings. They refer to
IDs and use the code in the installed pack. Decline a missing-script prompt
to keep the playthrough intact, then restore its archived pack. If you
choose to continue without a missing script, save to a new slot.

## Check the example as a developer

[The pack tests](tests/author_pack.py) cover duplicate names, invalid
imports, type errors and a failed edit preserving the previous pack.
The [launcher test](../launcher/src/catalog/tests.rs) creates a temporary
duplicate profile, serializes it, executes it through the native `EraSpec`
host, edits the rule and removes it. The [runtime suite](tests/check.py)
also checks the example through the Windows ABI.

```sh
python3 era/tests/author_pack.py --exports build/runtime/EraExports \
  --analyzer build/checker/luau-analyze
cargo test --manifest-path launcher/Cargo.toml --locked \
  independent_rule_runs_from_a_duplicate_launcher_profile -- --ignored
```
