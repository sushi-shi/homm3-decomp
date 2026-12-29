# Combat rules

## Temporary battle memory

A module gets 32 signed integer cells per side for the current attempt.
`BattleDeploy`, `BattleAction`, `BattleStrike`, `BattleDamage`, `BattleResult` and `BattleReward` share
`e.left[0..31]` for the attacking side and `e.right[0..31]` for the
defending side. To count a successful activation on the left, use

```luau
r.left[0].write = true
r.left[0].value = e.left[0] + 1
```

In a fight, `BattleEstimate` can read those same cells. Outside combat
the spell quantity query sees zeroes. Neither query can edit them.

A live `BattleDamage` listener can also read `e.targetMark` and write
`r.targetMark` using the same two fields. This signed integer follows the
target through death and revival. A new occupant of the slot starts at
zero even if it is the same creature type. For example, Shield can spend
its magic charge at the `ward` step before creature resistance without
spending the physical charge. Damage estimates never spend a charge.

Edits commit with the listener's accepted changes. Other modules have
their own cells, including when their handlers have the same priority.
A nested encounter starts at zero and the enclosing battle resumes with
its previous values. A retry clears both sides. The cells survive field
teardown through rewards, then disappear without adding any saved data.

## StackDescription

Inspecting a combat stack supplies its current `stack`, the leader's
`gear` and the inspecting listener's `reserve` for that side. A commander
preview outside combat has no field slot and an empty reserve. Return
`text` to replace the native ability label. Leave it empty to keep that
label. A Tent uses the current healing capacity and commander bonuses.

For a right click in the hero or meeting window use `HeroCommand` with
`control == "artifact"`. The same equipment data is in `artifact.gear`
on equipped items. Advanced Classes checks the item and exact slot
before displaying a notice with the artifact picture and all six ranks.

For equipped Ballistas, Ammo Carts and Tents, `artifact.machines` counts
every copy in that slot. On a left press in the hero window a listener
can confirm a discard with `use.gain = "discard"`, the selected `use.slot`
and the full count in `use.amount`. Repeat the proposal with
`action = "consumeItem"` on acceptance. A changed item or count cancels
the operation. The upgrade remains available for a replacement. Option
737 uses Ctrl alone and leaves any item on the cursor untouched.

## BattleStrike

The response stage precedes a melee exchange and follows the last shot
of a volley. Set `r.response` to `"grant"` or `"deny"` to change the decision.
The next listener sees it in `e.respond`. A surviving responder still needs
an available retaliation and, for a shot, ammunition and a legal shot.

The contact stage runs once per melee blow, including replies, just before
shape changes. To cast a hostile enchantment on the surviving target set
`r.cast.spell`, `rank` and `power` (1 to 1000). The game checks the target,
immunities and resistance. A replaced victim cancels the contact. Dragon
Flies roll for Berserk here. A contact listener can instead edit the target's
attack, defense or speed, take away flying or shooting with `ground` or
`disarm`, or grant one answer with `restoreAnswer`. The latter requires
fewer than 5000 remaining answers. `e.acting` identifies the stack whose
turn this is, even during a reply.

The after stage runs after the ordinary blow or shot report and before
Fire Shield. `e.impact` describes who actually hit whom. `role` distinguishes
ordinary, preemptive and counter blows, including extra counters. `ordinal`
starts at one for a sequence and is zero for response and complete.
`source.stack` and `target.stack` identify the creatures by side, slot and
generation. A nested attack gets its own origin, contact hex and ordinal.
The parent resumes when that attack finishes.

A subscriber can request another step with `r.resume`. Steps start at zero
for every listener. A request must advance to a higher step through eight.
Only the caller continues. The new snapshot includes the results of its
previous step. The game verifies both generations before continuing.

Advanced Classes at priority 600 stuns, casts and learns, heals and
counterattacks, then weakens in order of Shaman, weapon and Slayer before
raising reinforcements. The caster can request a spell calculation with
`r.quote` alongside a continuation. The next step combines the spell,
training, mana and power factor in `e.quote` with the hero in `teams`
to return an `area` cast of the same spell. A hostile cast skips allies. `e.fired` and `e.kills` limit
commander lessons and credit. `r.follow` can request a fresh extra counter
or a shot against a randomly selected eligible opponent. A nested attack
cannot request another attack once it reaches depth 24.

A rule can change attack, defense or speed, repair wounds and restore
lost creatures up to starting strength,
end a turn or clear remaining retaliations on either participant.
Requests are checked together. Setting `r.target.mark` makes `e.targetMarked`
true for this listener on subsequent strikes against that stack until
its next round. A Metamorph changing form keeps its marks. A newly
summoned stack in the same slot starts unmarked. Source marks work the same way. These marks stay out of
saved games. The Boar stun runs at priority 400, Battle Dwarf reinforcement
at 390 and Flesheater recovery at 380. A listener at 395 sees the stun and
the old defense.

The after stage can also call reinforcements. Check `e.formation.room`
and a neighboring space's `open` flag (`wide` for two hexes). Return
`r.arrival.unit`, `count` and `hex` separately from changes to the combatants.
The game checks the slot, both hexes and the unit again. Field machines
are eligible alongside ordinary creatures. To scale health, attack,
defense or maximum damage, set the respective `health`, `attack`, `defense`
or `damage` in thousandths. Zero leaves the stat unchanged. The optional
`bonus` adds to the resulting maximum damage.

At `contact`, `acting` distinguishes the stack whose turn it is from
a counterattacker. A rule can remove flight with `target.ground`, disable
shooting with `target.disarm` and add one available retaliation with
`target.restoreAnswer`. The cave script checks both sides' private cells at
priority 930, before a strike that changes the defender's creature type.

The complete stage runs once at the end of a melee order, before a flying
stack returns. Set `r.extraTurn` and optionally `r.source.cue` to grant the
active stack a morale action. The stack must still be alive, have finished
its turn and have no existing morale turn. Later listeners see the grant in
`e.impact.source.morale`. Cutthroats exclude ambushes via `e.ambush`.

## SpellBook

This read-only query runs when a stack receives its turn or a hero
opens the book. In the `hero` view, `cost` adds to the mana price.
For each spell ID, set `effect[id]` and `rank[id]` to change one
of its four mastery bonuses. `places[id]` is a bit mask of ranks
that display `text[id]`. The input `effect[4 * id + rank]` is the
original bonus. Master and Grandmaster spells use the Expert entry.

The `guild` and `commander` views accept descriptions only. The
`price` view accepts only the mana surcharge for a hero after the
adventure book closes. It runs before the weekly summon multiplier.
The game restores the original prices, bonuses and descriptions when
the adventure book closes or combat ends.

The `summary` and `target` views put their message in `pages[0]`.
A negative `ward` means that no hostile spell has resolved on this
side yet. `study` uses all six pages for the four schools, the
training title and the remaining Fire spells.

## BattleCast

At `setup` the attacker and defender each receive a call, in that
order. Use `order.side`, `leader` and `known` for the spell specialist.
A missing hero has `cast.hero` equal to -1. Return the side's extra
casts in `force` and a duration spell in `opening`. Both sides decide
before the first enchantment. After the game selects the first stack,
`visible` runs once even during quick combat. Return `gift.mana` and
the temporary spell IDs in `gift.spells` for both heroes.

At `prepare` a hero has passed the casting checks and the native Eagle Eye
roll, but still has all mana. Use `cast.mastery` for the terrain-adjusted
rank. The learned schools are indexed in Fire, Air, Water and Earth order.
The spell's power factor and four base effects reflect the current table.

A listener can offer to spend all remaining mana on a stronger first hit.
Set a positive `charge` with its confirmation `prompt` and optionally an
`effect` with 1 to 8 `flashes`. Higher priorities go first. The first valid
offer decides the choice, even if the player declines. A computer accepts
automatically. A human must be local and able to see the battle. Network
games skip this offer. The ordinary mana cost still applies on a miss.

The accepted amount replaces a smaller hit after caster bonuses and
before creature resistance. The charge expires on the first hit or at
the end of this spell. Estimates and nested casts cannot spend it.
`es_mana_arrow.luau` demonstrates this with a Magic Arrow specialist.

At `quantity` the spell has passed its resistance check. A listener can
change the number of pits, the duration of a Force Field or a summon's
count and creature type. The current amount is in `r.quantity`. For
Quicksand, `cast.effect` holds the four native pit counts. Keep
`r.creature` at -1 except on summons. These changes cannot offer a
charge. Use the same arithmetic on `BattleEstimate` when `hit.step` is
`quantity` for books and adventure summons. The latter is a read-only
query without a combat order or rolls. ReMagic runs at priority 726,
before Advanced Classes. A positive `cast.elementalHp` identifies a
hero summon. The hero's trained summoning strength applies to the
basic elemental or, on an Expert cast with Grandmaster skill, to the
upgraded creature. On the map the quantity uses the available unit
chosen by the earlier rule. Divide health by that unit's hit points
and round up once.

For an Advanced Classes hero order, `watch`, `offer` and `begin` precede
`prepare`. The `watch` stage projects the opposing hero in `leader` for
Eagle Eye. At `offer`, `begin` and `resolve`, this field identifies the
caster. Use `order.side` for that hero even if `battle.controller`
changes before the spell resolves.

Offer a caster an upgrade with `prompt` and `charge`, or explain why
it would have no effect with `notice`. The first offer decides. At
`begin`, `change.mana` already excludes any accepted surcharge. Set
it to the amount to keep before the game takes the ordinary spell cost.
`change.effect` for this mastery and `change.factor` last through the
cast. Use `change.renew` to remove a previous effect before recasting.

`practice` starts with this battle's training state and the hero's
per-spell progress and upgrades at both `begin` and `resolve`. At
`resolve`, the last hit is available in `subject` only if the stack
still has the same identity. Set `finish.turns` for duration, use
`finish.recast` with `finish.closed` to allow a restricted extra
cast, and return training messages in `finish.messages`. Each
delivery keeps its own inputs and validated replies during nested casts.

## BattleDamage and BattleEstimate

When `e.hit.step == "chance"`, `BattleEstimate` receives the proposed
caster in `e.hit.caster`, even when the AI considers the opposite side's
next move. Set `r.chance` to the target's resistance percentage from 0
to 100. The Unicorn aura applies afterward. `e.resistance` identifies
a friendly spell, a shooter, Anti-Magic on a living ally and the
presence of machines in their usual positions. Only an actual hostile
roll updates the resistance shown in that side's spellbook.

The live `shield` step reflects a melee attack. The source is the Fire
Shield bearer. The target is the attacker whose controller supplies
resistance. `e.hit.base` holds the physical damage limited by the victim's
life. At `burn`, add the stack's accumulated fire damage to the round's
Incinerate amount. The game prints messages after each hit and plays
one effect for the group, so only `r.cue.message` is available there.

For `fortune`, `e.luck` is the attacking stack's signed luck at the
start of the exchange. Use `r.chance` for the percentage, `r.damage`
for the damage multiplier as a percentage and `r.help` for a successful
roll's message. An unled army has a leader ID of -1. The game draws both
sides' rolls before movement and keeps them through repeated attacks.

At `artillery`, `e.artillery` identifies the firing side, its deployment
bonus and multiplier, and whether a protection prevents a ray. Otherwise
`e.hit.base` holds the roll made just before target selection. Return a
report in `r.help`. Any damage must leave at least one hit point.

With `e.hit.step == "magic"`, damage rules run on a positive hit after creature resistance
and before school protection. Both start with the current amount in
`r.damage`. The amount before creature resistance stays in `e.hit.base`.
For example, to halve incoming Ice Bolt damage against a specific
creature after the other rules, use the same calculation for hits and
estimates.

```luau
--!strict
local api = require("./api")
local ids = require("./ids")

local function ice(e: api.BattleDamage | api.BattleEstimate, r: {damage: number})
    if e.hit.step == "magic" and e.hit.spell == ids.spell.iceBolt
        and e.hit.impact.target.stack.unit == ids.creature.pikeman then
        r.damage //= 2
    end
end

return {
    onBattleDamage = api.at(-150, ice),
    onBattleEstimate = api.at(-150, ice),
}
```

`e.hit.impact.source` and `e.hit.impact.target` identify the participants. A casting stack has
`selection == -1` for its own spell. `caster` is the hero making a spell
order and `guard` is the hero leading the victim. Missing heroes use
`hero == -1`. Equipment lists the 19 physical slots, including a combined
relic once. Use `battle_damage.equipment` to count one bonus per item.

Advanced Classes receives a `correction` before festival effects and
evasion. The impact source is the acting stack. `e.hit.school.aim`
identifies the aimed stack even when a spell affects several victims.
For example, the Brute values a Magic Arrow against the aim, while the
spell uses each victim's own protection and commander resistance.
On a live correction, `r.school` can change mana, stats, the spell on
the target, lesson credit and rewards. A burn of -1 keeps the previous
value. Zero clears it. The cue precedes up to two messages in
`r.school.notes`. An estimate returns the amount alone and cannot
grant rewards, deplete mana, change stacks or draw a critical.

Use `e.hit.teams[side]` for the leader and commander of either army.
The army of a hypnotized creature keeps its side. Its controller may
belong to the other team. A missing leader has `leader.hero == -1`.
`leader.skills` holds the learned ranks through Expert. For skills at
Master or Grandmaster, use `career.skills`. Each team also reports
projected Spell Power, current and maximum mana and machine bonuses.

The Resistance, reborn hero and critical Sorcery rules share priority zero.
The profile orders ties. At -100 Santa Gremlins replace surviving Ice Bolt
damage. A live listener may use `api.draw` and request a target animation
in `r.cue.effect` with a frame delay in `r.cue.delay`. The host checks the actors before applying an amount or
animation. A failed listener leaves the previous amount available to the
next one. Silent area hits still run live listeners. Quick combat omits
animation. Aiming and AI estimates use read-only listeners without rolls,
costs or pictures.

Physical damage rules see the same participant records. During
`"adjust"`, the amount before script adjustments stays in `e.hit.base`.
Share deterministic arithmetic across live and estimated damage. For
example, Sharpshooter defense subtracts a fraction of that base from the
current amount. Only the live rule rolls for a Wight block.

A live attack can run `"contact"`, `"reaction"` and `"secondary"` before
the final impact. Each takes a fresh snapshot after the previous changes.
`e.hit.physical.source` and `target` carry the turns and ranks of 70 spells
and 11 creature effects. To change the defender's stats, add signed attack,
defense or speed in `r.physical`. Its `sounds`, `shown` and `notes` play in
that order. Use `casts` for up to four spell influences. An invalid resource,
spell or stat rejects the entire proposal. Only the reaction can defer
Blind until damage lands.

During `"reaction"`, distinguish the original order in `e.hit.physical.order`
from the current strike in `e.hit.impact`. Counterstrike and Frenzy use the
direct target of a `"counter"` or `"extraCounter"` strike. A preemptive
strike and the other victims of a Hydra attack receive neither bonus.
`r.physical.reaction` can transfer a stat, heal the attacker, summon Fire
Elementals or splash adjacent stacks once each. The game checks those
requests before committing the listener's changes. Advanced Classes uses
separate `targetMark` bits for physical Shield, magic Shield and Stone Skin.

At `"secondary"` the two `physical.plans` describe each army's current
upgrades. A `secondary` reply can set a burst `radius` of one or two
hexes and `nearby` damage. Every other stack on the victim's side is
measured from its front hex. The burst `effect` precedes damage. An
optional `flash` and a single-target `spell` with fixed `power` follow.
Direct bolts use IDs 15 through 18. The signed `health` change applies
per creature. A `recoil` damages the source and plays its `cue`.
Replacement stacks are excluded after damage and spell callbacks.
The ordinary `physical` changes then apply before the final impact.

The `"impact"` stage runs once per victim on a live hit. `r.stop` prevents
contact but keeps the amount for the report. Returning zero damage alone
still lets the hit land. `r.consume` requests removal of the body if the
target actually dies from this blow. A block or a partial defense can save
the victim. The after stage receives the sum of life taken from consumed
stacks in `e.consumed`.

A cue shows its message, starts a wave sample and plays a stack effect, in
that order. Use a sound resource name of at most 27 letters, digits,
internal spaces, underscores or hyphens followed by `.wav`. Omit a step by leaving that
field empty or setting the effect to zero. Quick combat omits these cues.

## BattleReward

Subscribe in a module's exported table with `onBattleReward = api.at(385, grant)`.
Each stage runs in descending priority once the encounter is accepted. An
estimate can also earn rewards. Check `stage` before proposing an effect.

The first three stages address one `recipient` at a time. They start on
the attacking side. `human` means a human took part and `interactive`
identifies a local current player. The recipient has a separate owner,
wallet and seat. A missing hero has ID −1. A defeated hero without a wallet
may still recover equipment.

* `recovery` follows the army's initial recovery. Advanced Classes handles
  Diplomacy, Estates, First Aid and Treatment gold here.
* `trophies` follows equipment prizes and precedes bank rewards. The Ammo
  Cart can restore spell points here.
* `supplies` follows bank rewards. Lost equipment returns before a possible
  Goblin find. Paid repairs later see only the remaining losses.

Return one `field.kind` and optionally request another snapshot with
`next = "attacker"` or `next = "defender"`. Each listener has steps 0–5
in each stage. A step may instead request `creatures`, `spells` or
`artifact` once. The result arrives at the same step in `request`. The
creature catalog includes original growth and tier. Unknown enabled spells
have a positive level. An artifact request reserves a draw of quality 2 or
4 after checking backpack space. A subsequent artifact grant keeps that
item or draws quality 8 or 16. See [the reward order](scripts/ac_adventure.luau)
and [the workshop rules](scripts/ac_workshop.luau).

At `defeat`, the attacking hero has lost the battle. This runs after
rebirth checks and before henchman training. Only the original hero ID and
`encounter.counter` are available to update with `setCounter` and `counter`.
There is no wallet. Retreat and surrender skip this stage.

At `adventure`, a win over wandering monsters has returned to the map.
The attacking hero can receive field awards. `encounter` retains the
original troop type, count and the accepted roll. The final deployment's
private cells remain available. [Karmic Battles](scripts/karmic.luau)
grants a computer hero `field.kind = "experience"` here. Hero and Commander
share one award and the level check runs immediately.

At `final` an AI estimate sets `simulated`. The shipped modules settle bounties at
400, transfer ranks at 390, offer repairs at 380 and award achievements at 370.
A grant at 385 can fund a repair. At 375 it sees what remains after repairs.

```luau
--!strict
local api = require("./api")

local function grant(e: api.BattleReward, r: api.BattleRewardResult)
    if e.stage == "final" and e.winner >= 0 and e.side == 1 and e.fortified then
        r.payment.change[6] = 100
        r.memory[0].write, r.memory[0].value = true, e.memory[0] + 1
    end
end

return { onBattleReward = api.at(385, grant) }
```

`side` is 0 for an attacking victor, 1 for a defending victor and −1 for
neither. Hero ID 0 is valid. A missing hero is −1. A guest commander or proxy
does not own the original hero's wallet. The participant IDs, town, walls and
battle outcome stay fixed even when a listener recruits the loser. Live skills,
equipment, roster space, bounties, resources, troop counts and the listener's
private hero memory refresh before the next proposal.

Signed changes to the eight resources and seven occupied stacks belong to the
winning hero. Army edits keep at least one unit in each edited slot. An invalid
payment, equipment change, hire or memory edit rejects the whole proposal.
A question uses `offer = "question"` and `prompt` when `interactive` is true.
For a real bounty set `claim`, then choose a payment or a legal hire. A human
can receive the `"captive"` choice or the `"gold"` window. A hire consumes
the bounty in place of its gold. Equipment slots 0 through 3 are the Ballista,
Ammo Cart, First Aid Tent and Catapult. Repairs spend movement only on success.

A listener can set `more` to receive the updated state again, through step 3.
The next listener always starts at step 0. Request rank transfer only while
`training` is available. Merit gains need the achievement rules enabled.
Rank transfer, a pair of merits and wallet or army changes are separate
proposals. See `scripts/es_field_repairs.luau` and `scripts/es_achievements.luau`
for examples.

## BattleDeploy

Each prepared encounter owns one battle, including its retries. A nested
fight sees its own field and restores the outer one on return. A rescue
counts permanent survivors of the stack it actually deployed. Reusing the
same slot for another stack of the same creature gives no rescue credit.

The first two stages prepare the encounter. Each attempt uses that plan.

* At `arena`, a visit supplies the enemy count and the attacking army.
  Set `setTerrain` to replace `terrain` as a whole. `guards[0..6]` describes
  the defending army. An empty plan keeps the normal split. Walls form a
  dense list, ending at the first zero hex. A champion has a slot number
  `side * 21 + slot` and creature type. Its retaliation bonus expires if a
  different stack replaces it, even with the same type.
* At `rescue`, an encounter supplies the enemy count and the current arrival
  hex. Choose between one and seven equal groups and a visible arrival hex.
* At `opening`, both leaders expose skills and worn equipment. Apply a signed
  delta in `skillChanges[side * 28 + skill]` to change the effective rank for
  one attempt. A later listener sees the accepted ranks.
* At `formation`, change `positions[side * 7 + slot]` for any occupied map
  slots. Index 0 is the first attacking slot, index 7 the first defending slot.
  The occupied ordinal is separate. A zero proposal keeps the stack where it
  is. Hexes use eleven rows of seventeen cells with hidden outer columns.
  A wide attacker also occupies the next cell, a wide defender the previous
  one. The host checks both armies together, so swaps are allowed.
* At `commander`, a live Commander has a side, hero, level and faction.
  Choose a free `commanderHex` and optionally request a `tent` or `ballista`
  with a positive `number`. A nonzero `limit` caps support and excludes it
  from banks. The engine merges into an existing stack where possible and
  enforces disabled equipment, castle and slot restrictions.
* At `guards` the champion is on the field. At `placed` the tactics phase
  is over, including when neither side has Tactics. Both stages allow up
  to fifteen `arrivals.stacks` followed by twenty mines and ten quicksand
  hexes. A nonzero `arrivals.radius` searches for a nearby free position
  when a requested deployment would overlap another stack or wall.

* At `reinforce`, after tactics against wandering monsters, `encounter`
  carries the prepared roll. `roster` lists the eight original towns'
  fourteen dwellings each. For any creature, `footprint` is zero if
  unavailable, one for a narrow stack and two for a wide stack. Choose
  exact `arrivals.stacks` from the current `blocked` cells and `vacant`
  slots. Each wave is checked together before the next listener sees the
  updated board. See [the seeded placement rule](scripts/karmic.luau).

* At `field`, after initial bonuses, each current stack has an index of
  `side * 21 + slot`. Slots 0–19 may accept up to nine new machines in all,
  in the order marked by `vacant`. Set `unit` to 146, 147 or 148, and `hex`
  to the rear cell. A nonzero `extra` also needs to be empty. Check
  `wide[unit - 146]` for the front cell. The `blocked` array now records
  actual occupants, allowing siege columns. A stack can gain morale,
  health, attack and defense, including on the turn it enters the field.
  See [the two deployment rules](scripts/ac_workshop.luau).
* At `opened` the first army has been selected. This includes quick combat.
  A simulation skips this stage. Record each leader's worn equipment in
  the module's private battle cells here to compare it with the surviving
  equipment at `supplies`. A retry discards both sides' cells.

At formation and commander placement, `blocked` includes obstacles and reserved cells. The formation
stage leaves the proposed positions separate from this array. Each subsequent
listener sees the latest complete plan. See `scripts/battle_cells.luau` for
a search that accounts for two-cell stacks and staggered rows.

## BattlePrepare

An encounter is prepared once. Replaying a battle preserves the prepared
armies, restores the battle snapshot and switches to manual controls.

* At `opening`, the built-in system options listener at priority 500 chooses
  `manual`, `spells`, `conserve` or `menu`. A later request can adjust the
  controls before either army spends supplies.
* At `recruit`, the attacking hero can offer to take troops from unled
  neutral armies. `army` and `enemy` contain the actual seven slots on
  each side. Set `take[i]` to the offered count from enemy slot `i`. A
  human may accept only part of the offer. An optional `prompt` replaces
  the dialog title. All offers to a computer must fit together.
* At `supplies`, a hero's `scrolls[0..63]` contain spell levels, zero for
  unusable slots. A request to `consume` chooses a slot and adds mana. Set
  `more` to repeat with the updated bag and mana, up to three passes.
* At `route`, the field has been seeded. `mode = "confirm"` asks a human
  for a yes or no answer. `route = "play"` plays a battle between computers
  off screen and `"estimate"` selects the AI estimate. A `shortcut` requires
  two known armies, at least one of them empty.
* At `blessings`, `leaders[0..1]` include the hero, prayer spell and
  remaining doses. Use `notice` for an announcement of one or both spells.
  To spend a dose, set `recipient` and `fountain` (2 for Venus, 30 for
  Hydromel, 48 for Berserker). A `prompt` with up to three `pictures` lets
  a human decline. Use `change[0..3]` for temporary primary skills, `morale`
  or `luck` for adventure bonuses and `sealMana` to withhold the current
  mana until battle ends. Each fountain pays at most once per hero. Set
  `more` for another offer, with `step` increasing from zero through five.
  The shrine runs at priority 448. At 446 the fountain script checks both
  sides for Hydromel, then both for Berserker, then both for Venus.
* At `effects`, `change[0..3]` lends Attack, Defense, Power and Knowledge.
  `mana` changes the current amount and `borrowed` records the part to remove
  at the end. A negative loan restores mana lost at the start. Only a local
  player with messages enabled sees an artifact notice. `intelligenceBits`
  carries the engine's single-precision multiplier as a signed 32-bit word.
* At `encounter`, a wandering monster's guest hero has been chosen.
  `encounter.unit` and `count` describe the original map troop. Return
  `setEncounter`, `counter`, `roll` (0–9) and `seed` to replace its plan.
  A zero roll requires a zero seed. The next listener sees the current
  plan. Only the hero counter persists beyond this fight.
* At `reserve`, each leader can send opposing troops home via `take`
  during a local human attack. A transfer must leave a survivor. The winner
  recovers those troops once after accepting the final outcome. Each
  encounter keeps separate reserves, including inside another battle.
  The Commander listener applies `bribe` or `lure` to species totals,
  assigning whole units to the stacks with the largest fractions first.

Individual stages visit the attacker first. The acting hero ID is `id` and
`side` is zero or one. Missing heroes use ID −1. A human opponent in another
seat on the same computer is local. `remote` identifies a battle between
humans on separate computers.

## BattleResult

A result belongs to one attempt. The attacker is side 0, the defender side 1.
A draw uses side −1. A hero ID of −1 means there is no hero in that role.

* At `casualties`, the winning hero can raise undead. Choose `raiseFrom`
  once for the whole army. `"own"` counts the winning side and `"enemy"`
  counts the loser. The next listener sees the current choice in `own`.
* At `experience`, Learning has already been applied. Set `setExperience`
  and choose an award from zero through `ceiling`, the remaining room on the
  hero. Listeners see the latest amount in `experience`. Simulated battles
  also run this stage. The shipped difficulty bonus applies to full
  battles and includes computer winners only when enabled.
* At `screen`, eligible players may be offered a replay. The built-in
  listener at priority 500 requests `replay = "offer"`. A later listener
  can set `replay = "hide"`, for example when `attempt > 1`. The current
  decision is `offered`. A battle without an independent snapshot cannot
  offer another attempt. The player's answer takes effect before a local
  winner receives experience or sees any loot.
* At `aftermath`, each side (`subject` zero then one) has returned its
  temporary stats and mana. `id`, `power` and the three fountain flags refer
  to that participant, regardless of which side won. `powerLost` must
  leave at least one base Spell Power. An optional `notice` goes to a human.
  The potion script draws once for each side, including missing heroes,
  on both simulated and played outcomes.

Only the accepted attempt proceeds to final rewards. Replaying restores both
armies, leaders, gold and rule state. A nested encounter has its own answers
and leaves the enclosing attempt intact.

## BattleAction

At `regroup` each side's commander can reload or rise on a free hex.
At `activate` the newly active stack can heal or call a reinforcement
on one of the spaces in `e.options.formation`. Use `r.support` for these
requests and their cue. Advanced Classes at priority 550 uses private
battle cells to keep shot allowances, summons and once-per-round abilities
separate. A blocked hex leaves the allowance available. The commander
description and bonus table read the same subscriber's side in `e.reserve`.

Every listener gets the latest actor and target. The pair `side`, `slot`
locates a stack in the combat manager. Its `generation` changes on reuse,
even for the same unit. A fallen stack keeps its origin. An empty slot has
life `"absent"`. The controller can differ from the owning side. The original
adventure slot is `original`, or −1 when none. Each module has sixteen private
map memory cells, restored with the rest of the snapshot on replay.

The round starts at −1 before placement. The first regular round is zero.
The first order has action number 1. A nested encounter starts a separate
sequence and restores the outer battle's active order, charged scrolls and
prepared healing on return. A replay clears all of them.

* `environment` applies field effects before the normal round listeners.
* `round` opens a round. `turn` starts the active stack's turn.
* `before` runs after counterspells and before creature abilities. Use
  signed increments in `attack` and `defense` to change the actor's current
  stats. A `notice` may include `@mon@` for the actor's name. Frenzy
  plays before the trade. A spell may be redirected `through` a valid
  guard slot and optionally reflected to a slot in `receivers`. A value
  of zero in that array means the stack cannot receive the spell.
* `order` is the last opportunity to replace a regular move, melee, shot
  or wait with `command` set to `"defend"`, `"skip"` or `"cancel"`.
  These replacements are disabled during placement.
* `concluding` sees the resolved order. `after` follows the selection of
  the next stack, possibly in the next round. Both stages retain the
  original `requested` order and the actual actor. An abandoned or
  dismissed battlefield cannot grant effects to replacement stacks.

At `activate` a listener can set `change.wound` for living unwounded
`allies`. A single point of damage makes a depleted stack eligible for
First Aid. The `modifiers` stage runs after the acting stack and target
have been resolved. Use `change` to grant morale, dispel spells by ID or
raise the recipient's stats. At `acted` request an extra order with
`again`. Both entries grant a single order together and are spent
independently for this listener and stack until the next round.

Set `change.follow` during `modifiers` to record the actor and target for
`selected`. That stage runs once when the next stack obtains its turn.
The original pair arrives as `previous` and `target` with `army.present`
if still available. Replacement stacks never inherit a treatment.
Supply `recovery` with the resulting count, original count, wound and
remaining budget. The host checks that the change in missing health
matches the restored hit points. Overheal adds whole creatures to both
counts. Set `improve` to −1 when no permanent stat increases.

A First Aid Tent receives its controller's `aid` details and the current
`treatment` at `turn` and when a hero spell is `concluding`. Set `prepare`
to propose a complete treatment. Include the rolled total in `power` and
the corresponding preview range in `low` and `high`. The shipped rules
add a fixed contribution, add healing for each tent when the army is
wounded, then add a single stack roll. The third listener keeps that last
roll in `reroll` so it can replace just that contribution after a spell.

At `environment`, `round`, `aimed` and at `before` or `order` for a stack, `scene.members` holds
the living stacks at `side * 21 + slot`. Generation zero means unavailable.
`scene.site` is −1 outside an encounter with a prepared arena. The cave
at priority 900 and Death Chamber at 899 use the same operations available
to ordinary battles.

Set `r.scene.effects[0..23]` in execution order. Each `target` and `source`
is an index in `scene.members`. The host checks the entire request first.
Before each effect it checks that the original stack is still alive. A
stack summoned into the same slot cannot inherit a pending spell.

* `activate` gives one target a new turn at `environment`.
* `influence` applies Anti-Magic, Stone Gaze, Poison or Age with a duration
  in `power`. `cast` makes a stack cast a single-target damage spell, a
  global damage spell or an ordinary buff or curse. `attempt` also checks
  whether the spell works against this target first.
* `ground` aims Remove Obstacle or Fire Wall at `hex`. Occupied wall cells
  and gates already cleared by an earlier cast are skipped.

A `cue` on `focus` and an optional `redraw` follow the effects. Then up to
fifteen `stacks` may arrive at fixed hexes. Set `clear` to remove obstacles
at those positions and redraw once before placing the first stack. A
`message` reaches a human before placement with `timing = "before"`, after a
successful arrival with `"arrival"` or unconditionally afterward with `"after"`.

During `round`, each `scene.groups[side]` proposal selects its own
`units[0..20]`. A selected stack can receive up to four timed buffs, an
increased `health` per creature and increments to Attack, Defense and Speed.
Speed changes apply to the current and original values. The cave listener
uses `scene.study` to select its pool spells and its weekly altar bonuses.

A hero's cast reaches `aimed` after spell and target selection. For a single
target damage spell from Magic Arrow through Implosion, `scene.echo[i]`
selects another living stack in opposing slot `i`. Extra casts spend the
hero's actual mana cost in slot order before the aimed cast. A `scene.loan`
of up to 100 adds temporary mana for those casts. The engine restores the
original balance at the end of the sequence. At `spent`, `scene.spent` says
whether the hero paid the cast. Request `scene.refresh` to make another
cast available. The cave script consumes its permission in cell zero of the
acting side only after a paid spell.

Living Scrolls use `equipment` to decide whether to activate a hand of
eligible scrolls. A listener can set `scroll` to `"enable"` or `"disable"`.
At `round` the hand starts uncharged. Use `"charge"` with a positive
`chance` for the first check. At `after`, the original order and the
surviving stacks determine whether to roll. A listener can update the
chance or choose `"cast"` and the zero-based scroll `index`. The attempt
spends the charge. When a wall or obstacle requires a position, the same
listener receives `aim` with the count of legal positions in `hand.targets`.
Choose `scroll = "aim"` and a zero-based `target` in that list.
