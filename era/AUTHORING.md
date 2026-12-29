# Write a rule

A feature is something a player can turn on. A binding attaches a
behavior or a constant to one or more points in the game. Your code
receives one small view and its own state. It returns a value or a proposed
change. The game makes the offer, checks it again and applies it.

[Build the tools](README.md#build-from-the-repository-root) once.
Use the [public types](rules/api/game.luau), [generated IDs](rules/api/ids.luau)
and [worked examples](#check-the-example-as-a-developer). The interface is experimental.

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
  unique feature ID. The feature needs a description and at least one of
  `definitions` and `bindings`. `group` defaults to the filename, `media` can be
  `"wog"`, and `exclusive` names a role only one enabled feature may fill.
  `encounters` names formations such as `{"watch":{"pikeman":12}}`.
* Use `definitions` for starting resources, game limits, skill rates,
  ordinary or Hill Fort upgrades and creature traits. Starting grants
  add up. The highest skill capacity wins. Other competing assignments
  must agree. See [the definitions](native/definitions.cpp) and
  [creature examples](rules/battle/beasts.json). Only the game ships
  `builtin` services.
* A binding has `at` and either a named `term` or a `rule`. The latter is a
  file stem or `stem.member` for a table of rules. Add a distinct `name`
  to reuse the same behavior in another binding of this feature. All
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
  characters total. Give features and behaviors distinct names. Local
  names for choices, encounter IDs and state fields can use camel case
  up to 32 characters. Treat a rename as a new pack.
* `--add DIR` extends the base pack. Repeat it for more directories.
  `--source DIR` chooses a different base. An optional `profiles.json`
  in the base selects lists for `Era`, `WoG` or `AdvancedClasses`.
  Add-ons cannot silently change those presets. `--enable` names one
  extra feature per flag. The packer checks the requested combination.
  With no output paths it just checks the pack.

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

Built-in features that receive a result from the engine keep their
sentences in the same definition. These two examples come from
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
* Repack after changing wording. The [message compiler](messages.py)
  derives the built-in call signatures from the shipped definitions.
  A new signature requires rebuilding the native consumer. The linker
  checks the pack against those signatures, including disabled features.
  Wording can change mid-campaign. A different choice ID, rule, price,
  saved field or catalog changes which saves the game can read.
* A mod can define its own choices, labels and receipts. Only built-in
  systems have native message consumers. Common game controls and
  original resource names remain with the engine.

For engine contributors, a single value fits on the call itself. When a
sentence takes several values, pass each by name, in any order. The
compiler requires all of them exactly once. The declaration, translation
and call can each put the fields in a different order.

```cpp
game.text.treasury_spoils.captured(e.name)
game.text.deed_chests.chooseScroll(num::gold{gold}, str::spell{spell}, num::mana{mana})
```

The installed game can supply a translation through a resource table.
[WoG](../include/Game/era_wog_text.h) and
[Commander](../include/Game/era_commander_window.h) readers own those
file formats. A Commander rule reports training progress, such as the
wins still needed to shoot over walls. Only the reader knows where the
corresponding translation is stored.

## The ten functions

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
[the independent arithmetic check](tests/rule_terms.py).

Use `"side":"defender"` for incoming damage. Damage may draw a term at
delivery. Other quantities must be deterministic and no quantity may
write state. `roster` takes a `stat` of `attack`, `defense`, `health`,
`speed`, `shots`, `growth` or e.g. `{"cost":"gold"}`. The rank is creature
tier. A species change affects all owners. `experience` currently takes
`"object":"learningStone"`. `price` modifies eligible hero bills. It
does not change all purchases in Complete.

### Adjust an ability

An `attribute` supplies one number to a native ability. A second feature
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
[linker](vm/rules/link.cpp) checks these combinations.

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

The engine owns identity, storage, turn timing, routing, targeting, slot
selection, immunity, legal movement, AI scoring, presentation and random
streams. Scripts choose mechanics within those bounds. A script cannot
patch functions, read another mod's state, open dialogs, invent a creature
ID, force a movement destination, roll randomness or mutate a view.
The linker rejects conflicting providers, unknown bindings and progression
cycles. Do not use global mutable data or assume load order. Each evaluation
runs in a bounded fresh environment. Use `ipairs` on ordered lists.

## Check the example as a developer

Run [the integration setup](README.md#verification-without-the-game-ui)
first. Use a named check for the example you changed. It assembles a
private pack with the relevant abilities and helpers.

```sh
nix run .#era-check -- --plan rule_field_notes
nix run .#era-check -- rule_field_notes
```

The other example is `rule_short_map`. If you specifically want to
exercise both add-ons installed together, build the combined pack in a
separate folder. The direct commands below bypass the result cache.

```sh
python3 era/pack.py --add era/examples/field_notes --add era/examples/short_map \
  --output build/addon/era.pack --profile build/addon/era.cfg --enable field_notes
cp build/integration/EraIntegration.exe build/integration/EraLuau.dll build/addon/
ln -s ../integration/Tables build/addon/Tables
(cd build/addon && wine EraIntegration.exe rule_field_notes && wine EraIntegration.exe rule_short_map)
```

Try [Field Notes as a standalone pack](examples/field_notes/README.md)
as well. Test refusal, replay, loss of eligibility, changed funds,
a second owner and save/load alongside a successful action. Add native
[admission cases](tests/rule_admission.h) for restrictions that must
hold even when a pack bypasses the developer tools.
