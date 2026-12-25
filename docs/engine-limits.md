# Engine limits and type propagation

Start with the [limits guide](../scripts/homm3/clean/project/docs/engine-limits.md)
for the storage widths, file formats and first failure cases. It becomes
`docs/engine-limits.md` in a [clean export](tooling/clean-source.md).
The matching tree also has a searchable source index and a check for
changes to the reviewed declarations and conversions.

Run the check on `decomp-complete-4.0` before publishing. The
[export](tooling/ripple.md) carries the C++ declarations and the limits
guide into `source-complete-4.0`. The index, review tables and checker
stay in the matching tree. The exact link checks the compiled result.
It cannot tell whether two integer arguments play the same role.
Merge the generated source into `engine-complete-4.0`, then merge the
engine into `new-world`.

## Find a change

Start with the reviewed list. These commands read the inventory directly
and work without Clang or a staged compiler.

```sh
homm3 type-flow --list
homm3 type-flow --list --domain hero-id
homm3 type-flow --list --indexed-by hero-id
homm3 type-flow --list --show playerData
```

In the development shell with VC6 headers staged, build the index and
check the review. Then follow a declaration, enum family or domain.

```sh
homm3 type-flow --check --out build/type-flow
homm3 type-flow --from-index build/type-flow --show type_point::x --follow
homm3 type-flow --from-index build/type-flow --show 'playerData::FindHero#0' --upstream
homm3 type-flow --from-index build/type-flow --indexed-by hero-id --domain hero-roster --locations
homm3 type-flow --from-index build/type-flow --show 'type_point::type_point/3#0'
homm3 type-flow --from-index build/type-flow --show 'enum THeroID'
homm3 type-flow --from-index build/type-flow --show 'TQuickHeroWindow::TQuickHeroWindow::slot@1'
homm3 type-flow --from-index build/type-flow --domain object-slot --locations
homm3 type-flow --unit event_record --show type_record_shroud::save::count
homm3 type-flow --domain hero-id --json > build/hero-id.json
```

Use `--from-index DIR` for repeated searches of the same snapshot. It
reads the exported files without running Clang or consulting the current
reviews. The display labels the snapshot and JSON includes its path.
Omit that option to see edits. `--check` always uses the working tree.

For example, the first parameter of `playerData::FindHero` is an `int`.
The upstream query shows three sources for its inferred `hero-id` domain.
They are `hero::id`, `playerData::currHero` and the first parameter of
`advManager::SetHeroContext`. Use `--locations` to see the individual
references or `--follow` to trace copies in the other direction.

Use `--indexed-by hero-id` to find tables that take a hero ID as a
subscript. For example, `game::heroPool` stores a hero roster. Looking
up only the `hero-id` value domain misses the table itself. The reverse
lookup includes every matching axis, even if a loop uses a plain counter
or the table has no recorded accesses. It also finds alternatives such
as `akHeroTraits`, which accepts both hero IDs and portrait numbers.
Combine `--indexed-by` with `--domain` to constrain the stored value too.

| Change | Useful queries with `--domain` | Read together |
| --- | --- | --- |
| Larger maps | `map-size`, `map-width`, `map-height`, `map-level-count`, `map-x`, `map-y`, `map-level`, `shroud-count` | [Packed point](../include/Game/struct.h), [setup](../src/Game/singleselectionwindow.cpp), [visibility records](../src/Game/event_record.cpp), [radar](../src/Game/advmgr.cpp) |
| More placements | `object-slot`, `object-prototype`, `object-subtype`, `object-type`, `object-monster`, `object-cell`, `object-cell-count` | [Cell layout](../include/Game/mapcell.h), [map loading and placement](../src/Game/mapcell.cpp), [event handling](../src/Game/events.cpp) |
| Larger markets | `market-count`, `market-record`, `market-artifact-count`, `artifact-id` | [Shop layout](../include/Game/game.h), [block reads and writes](../src/Game/game.cpp) |
| More heroes | `hero-id`, `hero-count`, `hero-portrait`, `hero-allocation`, `hero-player-mask` | [Hero IDs](../include/Game/heroid.h), [selection](../src/Game/game.cpp), [prisons](../src/Game/events.cpp), [tavern](../src/Game/townmgr.cpp) |
| Hero skills | `primary-skill`, `primary-skill-level`, `primary-skill-delta`, `secondary-skill`, `hero-skill-count`, `hero-skill-order`, `skill-mastery`, `skill-mastery-index` | [Attributes](../include/Game/hero.h), [learning](../src/Game/hero.cpp), [AI purchases](../src/Game/philai.cpp), [level updates](../include/Game/netmsg.h) |
| New spells | `spell-id`, `spell-count`, `creature-effect-id`, `spell-trait-count`, `spell-effect-id`, `spell-school-mask`, `spell-duration` | [Spell IDs](../include/Game/spell_type.h), [traits](../src/Game/spelldefs.cpp), [effects](../include/Game/spelleffect_type.h), [combat](../src/Game/spells.cpp) |
| Guild offers and bans | `mage-guild-row`, `mage-guild-slot`, `spell-level`, `spell-mask`, `spell-availability`, `spellbook-slot` | [Generated masks](../src/Editor/rmg.cpp), [map records](../src/Game/mapcell.cpp), [offers and saves](../src/Game/town.cpp), [spellbook](../src/Game/spellbookwindow.cpp) |
| New resources | `resource-id`, `resource-count` | [Packed rewards](../include/Game/mapcell.h), [random resources and income](../src/Game/game.cpp), [market icons](../src/Game/tradpost.cpp) |
| New buildings | `building-id`, `building-count`, `building-mask`, `building-event-slot`, `building-event-mask`, `hall-slot` | [Town tables](../include/Game/town.h), [translation and reward loops](../src/Game/town.cpp), [campaign bonuses](../src/Game/customcampaign.cpp) |
| Recruitment and AI budgets | `dwelling-slot`, `dwelling-population`, `resource-cost`, `creature-ai-value`, `creature-sort-key` | [Dwelling costs and growth](../src/Game/town.cpp), [demand and reserve calculations](../src/Game/ai_player.cpp) |
| Combat estimates | `stack-hit-points`, `combat-damage`, `spell-damage`, `skill-mastery` | [Actual attacks](../src/Game/army.cpp), [damage preview](../src/Game/drawing.cpp), [spell targeting](../src/Game/spells.cpp) |
| Longer routes | `hero-mobility`, `step-cost`, `route-cost`, `adjusted-cost`, `ai-move-cost` | [Search cells](../include/Game/findpath.h), [queue and costs](../src/Game/findpath.cpp), [AI](../src/Game/ai_player.cpp) |
| New templates | `rmg-zone`, `rmg-template-player`, `rmg-template-size`, `rmg-path-cost`, `rmg-release`, `map-format` | [Generator](../src/Editor/rmg.cpp), [geometry](../src/Editor/rmg_voronoi.cpp), [file versions](../include/Game/mapformat.h) |
| Larger stacks or more slots | `creature-id`, `stack-size`, `army-slot`, `combat-slot`, `monster-quantity` | [Army storage](../include/Game/armygrp.h), [transfer](../src/Game/armygrp.cpp), [combat](../include/Game/cmbtmgr.h), [corpses](../include/Game/hexcell.h) |
| Wider battlefields or new siege targets | `combat-hex`, `combat-row`, `combat-column`, `combat-target`, `combat-route-limit`, `wall-target`, `wall-section`, `wall-strength` | [Targets](../include/Game/army.h), [damage and blocked rows](../src/Game/cmbtmgr.cpp), [siege AI](../src/Game/ai.cpp) |
| More factions or seats | `town-type`, `town-id`, `player-slot`, `player-mask`, `network-slot` | [Town types](../include/Game/town_type.h), [player data](../include/Game/game.h), [lobby](../include/Game/singleselectionwindow.h) |
| Team games | `player-count`, `player-eligibility`, `team-count`, `team-offset`, `team-id`, `hero-owner` | [Starting zones and team draw](../src/Editor/rmg.cpp), [team lookup](../include/Game/game.h), [victory conditions](../src/Game/game.cpp) |

### What gets indexed

Clang parses the non-vendor sources in the **game** manifest, including
the C++ generator under `Editor`. The scanner uses the same compiler
profiles, staged includes and in-memory VC6 scope repairs as the
[enum census](cleanup/enum-census.md). It stores reusable facts per unit
in the disposable build cache. Source contents, quoted include dependencies,
project headers read by Clang, flags, the VC6 mirror stamp, the Clang
path and scanner changes invalidate entries. Adding or removing files in
`src`, `include` or `vendor` invalidates the cache too, since a new header
can shadow an existing include. Use `--refresh` after
replacing a toolchain or SDK in place. `--jobs N` controls parallel
parsing. A unit with a parse error fails the command and is never cached
as a successful scan.

`--show` accepts a qualified name or a Clang identity, with substring
search when there is no exact match. `--follow` includes the downstream
integer copies whose type can be inferred. Pick an inferred declaration
and use `--upstream` to see which writers established its domain. Both
directions stop at an independent contract. `--locations` adds all
recorded reference sites. The display filters leave the check and the
export complete. `--unit` is different. It parses only the named units,
so callers and writers can be missing. Repeat it for a local investigation.
A partial scan cannot pass `--check`.

For example, the [quick hero window](../src/Game/quickherowindow.cpp)
has two loops with a local named `slot`. The first loop compares a slot
with `eCreatureNone`. This passes C++ type checking but can let an empty
stack index the traits table at -1. The `slot@1` query shows this
comparison and the reviewed reason for preserving it in the matching tree.

Another example spans several units. Look up `HeroExtra::Owner` and
`game::heroAllocInfo`. [Campaign setup](../src/Game/customcampaign.cpp)
copies the owner into the replacement's allocation byte at 0x486416.
[Hero initialization](../src/Game/hero.cpp) copies it to the hero at
0x4d8b7c. [Registration](../src/Game/game.cpp) excludes only allocation
65 at 0x4caef9, then sign-extends the owner at 0x4caf07 and indexes the
player record. If the displaced hero is a prisoner and the game finds a
replacement, -1 can reach this index. The Windows instructions establish
this conditional path. They do not establish that a shipped campaign
selects it.

The [generator](../src/Editor/rmg.cpp) has a separate team-count case.
The `HOMM3_RMG_HOTFIX` block clears overlapping seat flags before the
draw. The matching build and clean export use the original path. Compare
`assignRmgTeams#1` with the two eligibility arrays in `write_header`.

The [tavern](../src/Game/townmgr.cpp) shows how a pool limit can affect
the interface. After the last two eligible heroes are reserved, hiring
the first can leave slot zero empty. The replacement store at 0x4c86fe
writes -1 only to that slot. On reopening, the branch at 0x5d8027 skips
the image command at 0x5d8057. The call at 0x5d8120 sends the second
portrait filename as text. The [bitmap widget](../src/Game/border.cpp)
requires the image command at 0x45059e. The hero pointer is selected
at 0x5d8145, but the hint still consults the first slot at 0x5d7a5d.
This follows from the Windows code. It has not been tested in a live game.

Movement estimates and charges can also differ. In the
[AI shortcut search](../src/Game/ai_player.cpp), 0x430ce4 and 0x430cfc
use 200 points for Dimension Door at every mastery. The success path at
0x430f50–0x430f60 teleports the hero, spends mana and consumes one cast.
The branch at 0x4301d3 returns to cleanup without deducting movement.
Compare the human spell at 0x41d2a3 and AI Town Portal at 0x430532.
Both deduct 200 or 300 points according to mastery.

### Known boundaries

Two places to start when testing the checker on existing risks are
`homm3 type-flow --show combatManager::wallTargets` and
`homm3 type-flow --show LegacyArtifactInfo::guard_qty`.

* The [siege AI](../src/Game/ai.cpp) uses a wall section twice. The
  first subscript reads the section's strength. The next one reads a
  target's blocked row. At 0x42141d–0x421439 the second subscript still
  uses the section number. Section 6 selects the lower tower and passes
  -1 to `HexIsBlocked`. Sections 8, 9, 10 and 12 exceed the eight records
  at 0x63be60. The reverse mapping is visible in `DamageWall` at 0x4659a6.
* The [kingdom overview](../src/Game/overview.cpp) checks the resource
  subtype at 0x51ebe5, increments a byte at 0x51ebf4 and sign-extends it
  for decimal display at 0x51ec17. The 128th active mine of one resource
  owned by the local player changes the displayed count to −128. This
  threshold follows from the instructions. It does not establish that a
  shipped map reaches it.

* The [old save converter](../src/Game/mapcell.cpp) gives the creature
  ID a ninth bit. At 0x4fe728–0x4fe734 it shifts only bits 16–29 of the
  old artifact word into the new quantity field. Bit 30 is lost. Bit 31
  already marked a custom artifact. A count of 16,384 would become zero.
  We have no evidence that an original save writer produced such a count.

Some limits depend on control flow. The following cases come from static
inspection of the pinned Windows game. They give conditions to test
when modifying the engine.

* The [template reader](../src/Editor/rmg.cpp) subtracts one from a
  player number at 0x538620–0x53862a. Selection counts starting zones
  at 0x538374–0x5383fb. Assignment collapses repeated positions into
  flags at 0x5499dc–0x5499f4. When a search runs out of distinct
  positions, it writes past the nine-element `m_playerIndexMap` at
  0x549a75 or 0x549ab8. The human search also clears the low byte of
  the selected template index at 0x549a6b. The game reads that index
  again at 0x549ad5. The optional `HOMM3_RMG_HOTFIX` counts distinct
  positions. Whether any shipped template triggers this is unknown.
* The [encounter setup](../src/Game/events.cpp) has four callers at
  0x49eb9e, 0x4a3ade, 0x4a434a and 0x4a6c97. Only the pyramid supplies a
  second creature type. It reserves two stacks for the Diamond Golems.
  At 0x4ac6d9–0x4ac6ec the game subtracts the reserved stacks, applies a
  minimum of one and caps the result at the number of Gold Golems.
  The only reachable layouts at 0x63df94 are `reorder_map[1..5][0]`.
  Each is a permutation of slots 0 through 6. A seven-stack count would
  exceed a seven-entry axis if a new caller used the same lookup.
* The [summon check](../src/Game/spells.cpp) at 0x5a93a0 tests stack
  capacity and elemental type. It can succeed with no legal placement.
  The Water Elemental flag word at 0x6737e4 requires a double-wide stack.
  When all columns fail, 0x5a71a1 takes the same continuation as success.
  The call at 0x5a72f0 passes -1 and [`AddArmy`](../src/Game/command.cpp)
  reads `cell[-1]` at 0x47a179–0x47a188 if a stack slot is free. The
  [example layout](../scripts/homm3/clean/project/docs/engine-limits.md#elemental-placement)
  uses the hull table at 0x63d368. The layout and instructions establish
  the missing check. The battle and the outcome after the read have
  not been observed in a running game.
* The [typed reveal and reset commands](../src/Game/adventuremapwindow.cpp)
  pass (0, 0) and radius 200 at 0x402704 and 0x40275b. The
  [distance tests](../src/Game/event_record.cpp) add half a tile at
  0x49d1b8 and 0x49d436. They skip six tiles per XL layer. The menu reveal
  at 0x4f44d1 centers its smaller circle at (30, 30) and covers all of XL.
* The [AI university loop](../src/Game/philai.cpp) checks capacity at
  0x524ede. After buying the eighth skill it can still select the highest
  unlearned ID for a zero score at 0x524e99. If the class can learn it and
  the university offers it, 0x524f84 ignores the failed `GiveSS` result.
  The loop deducts another 2,000 gold and repeats while funds last at
  0x524fb0. The instructions establish this conditional path. No specific
  visit was reproduced in a running game.
* The [AI demand estimate](../src/Game/ai_player.cpp) obtains the
  buildable mask at 0x4287fc. It can include a legal, unbuilt Grail even
  without the artifact. The call at 0x428829 passes building ID 26 to
  [the price lookup](../src/Game/town.cpp). At 0x5c1086–0x5c10b8 it
  selects row 9 of a nine-row faction block. The first eight factions
  read row 0 of the next faction. Conflux reaches Castle inclusion masks
  at 0x6a8bb8. The seven words `0 0 1 0 3 0 7` can raise individual
  resource maxima at 0x42882e–0x428855. Purchase scoring rejects the
  Grail separately at 0x42aee0. This establishes no particular trade.
* The [recruitment reserve](../src/Game/ai_player.cpp) reads the low
  word of the creature AI value at 0x429bd4. The multiply at 0x429bdc
  retains 16 bits and 0x429be0 sign-extends the product into the 32-bit
  sort key. The sort at 0x429c26 compares signed keys. The last two
  entries supply the original counts for pricing at 0x429c9a–0x429cf7.
  Test with one Pikeman, one Archer and four Archangels available in
  a single Castle. Both stock Steam copies of `CRTRAITS.TXT` give the
  Archangels 8,776 each. Their key becomes −30,432 and the other two
  stacks account for the entire 160 gold reserve.
* The [attacker's peer](../src/Game/command.cpp) grants experience to
  the remote winner at 0x47774c and can make an AI skill choice at
  0x4dace3. The [defender](../src/Game/events.cpp) sends the human
  choice at 0x4ae329. At 0x556c8f–0x556cde the
  [receiver](../src/Game/remote.cpp) copies 28 mastery bytes, four
  primary stats and the skill count from the 60-byte message. A new
  skill only gets an order via `GiveSS` at 0x4e230a. If the peers chose
  different skills, the local order can disagree with the received
  mastery. The two arrays round-trip separately at 0x4d7e88 and 0x4d84e7.
* Below Expert, [Dispel](../src/Game/spells.cpp) accepts a positive
  duration anywhere in IDs 10–80 at 0x5a81a2–0x5a81b9. The mana
  debit and cast flag at 0x59ffdf–0x59fff6 precede cancellation.
  The single and mass loops skip Poison at 0x5a15e7 and 0x5a1675.
  Disrupting Ray takes the early return at 0x44452d.
* The [Slayer recast](../src/Game/army.cpp) takes the active-effect
  branch at 0x44495e. It can update mastery at 0x444986 and return
  before the cached level at 0x444d50 is set. A Master Genie supplies
  Advanced on ordinary terrain at 0x447fc0. After an Expert recast
  the attack against a Titan can still fail the test at 0x44249d.
* Under Basic Forgetfulness, the ordinary [ranged damage preview](../src/Game/drawing.cpp)
  uses the whole stack, unless it is blessed or cursed, at 0x4933f5–0x493407. The [shot](../src/Game/army.cpp)
  calls `ComputeBaseDamage(false)` at 0x43fd1c. The count at
  0x443166–0x44319f is halved with a minimum of one. See the
  [worked combat examples](../scripts/homm3/clean/project/docs/engine-limits.md#active-effects)
  for the stock conditions.

### Generated index

`--out DIR` writes seven disposable files. Tab-separated files have headers.

| File | How to use it |
| --- | --- |
| `declarations.tsv` | Find a field, local, enumerator, argument or result by name. Inspect its source type, canonical form, bit width, enum value, named bounds, value domain, index domains and reason. A conversion or range check can also have a literal endpoint. |
| `flows.tsv` | Follow initializers, assignments, arguments and returns. Raw buffer reads and writes include the byte count when known. Comparisons, bitwise operations, extents and subscripts have separate roles. Each row has the enclosing scope and source and target IDs. For subscripts, `index_limit` gives the visible extent or −1 when unavailable. |
| `uses.tsv` | Join a declaration ID to every reference, including uses in arithmetic and raw I/O. |
| `propagation.tsv` | Trace each inferred declaration back to the writers that supplied its domain. An intermediate pointer that was never dereferenced has no element ID, so the link joins the two visible element declarations. |
| `boundaries.tsv` | Divide work by domain and caller. Each row gives the locations in that file, conversion, count and the current review reason if available. |
| `review-queue.tsv` | Find new caller groups, groups with changed counts and stale reviews. Compare the current locations and count with the previous count and reason. |
| `summary.json` | Inspect coverage, errors and missing or stale reviews. |

Clang USRs distinguish overloads and join redeclarations. Locals in
different scopes have different IDs. A parameter is keyed by the
function and its zero-based position, so differing parameter names in
a header and a definition still join. IDs containing source offsets are
local to a generated index. Check in the two review files only.

## Review a change

Run `homm3 type-flow --check --out build/type-flow` after an edit.
Divide `review-queue.tsv` by source path or domain so each caller group
has one reviewer. Check all its locations in the source. A removed group
is marked `stale`. A changed conversion can appear as a stale group and
a new one. Check both before carrying a reason forward. Also check
`summary.json` for declaration or parsing errors. A partial `--unit`
scan writes only the queue header because it cannot confirm removals.

For example, consider two [packed points](../include/Game/struct.h)
named `source` and `target`. The two assignments below both parse as
C++ and produce different review entries.

| Assignment | Rule | What to check |
| --- | --- | --- |
| `target.x = source.y` | `domain` | Both fields are signed 10-bit values. Check whether the caller intentionally transposes the axes. |
| `target.z = 8` | `narrow` | The signed 4-bit level holds −8 through 7. Check the caller and the packed layout before changing either. |

1. Find the declaration in [type-domains.tsv](../config/reviews/type-domains.tsv).
   A field uses its qualified name. A return value adds `()`. A parameter
   adds `#N`. Either can take an arity, as in `GetMapExtra/3()` or
   `type_point::type_point/3#0`, to distinguish overloads. For equal
   arities use the signature, as in `hero::initialize(short)#0` or
   `min(int, int)` for the integer result. Include the method qualifier
   for a const overload, as in `game::GetTown(int) const#0`.
   Use `@1`, `@2` and so on for repeated locals, ordered by declaration
   within the same file and qualified name. Recheck all siblings when
   adding, removing or reordering one. A position can change meaning
   without a type change.
   An `enum NAME` row seeds all uses of that enum, including arrays and
   bitfields. A more specific row wins. For example, `THeroID::kNumHeroes`
   starts a count domain even though the enumerator has type `THeroID`.
2. Check storage and bounds. Record the canonical declaration, including
   `:bits` for packed fields. An enum family records its width in bits.
   An enum family alone leaves the values of its members open. For a
   count or sentinel, record the signed decimal value of the
   enumerator or integral constant in `value`. A macro expanding to a
   single integer literal gets the type and value Clang gives that literal.
   Compound macros can name a bound without supplying a typed value.
   Anonymous enums use `enum:32` for a 32-bit type.
   For an array or bitset, record each bound in source order, separated
   by commas. Use `+` between names within one expression, regardless of
   the arithmetic operation. Use `literal` for a dimension with no named
   bound. For example, `[8][WIDTH * HEIGHT]` gives `literal,WIDTH+HEIGHT`.
   Only the missing first dimension in an unsized declaration is skipped.
   An array with `[8]` and one with `[kNumPlayers]` have equal storage and
   different dependencies. Verify both declaration and definition.
   The 48-bit town visit mask uses `MAX_TOWNS_ON_MAP`, while
   the roster mask uses `THeroID::kNumHeroes`. Use `-` for an inapplicable column.
3. For checked subscripts supply one domain per dimension, outermost first.
   `combat-side,combat-slot` checks both dimensions independently.
   `hero-id|hero-portrait` allows either kind for a portrait table.
   A dash leaves a dimension open. The stored element has its own domain.
4. Run the check and read each changed site with its callers. Use native
   symbols and the [source facts](matching/source-facts.md) for historical
   declarations. Restore an existing enum or constant when the source
   supports it. For example, a tavern slot selects a `THeroID`, while
   Dreamcast records an integer argument to `playerData::FindHero`.
   The [AI](../src/Game/ai_player.cpp) copies a short target level into
   `attempt_step::savedZ`. The Windows code at 0x42fc50 sign-extends the
   level. A short local changed the load and spill at +0x14d. Keep the
   level domain on the 32-bit local.
5. Compare the affected translation units with `homm3 build --fast UNIT`.
   Follow the [matching guide](../AGENTS.md) for interface changes.
   A paired generator edit can also require the named map-editor unit.
   Preserve the original storage and sentinels in the matching build.
   Make compatible type changes in `engine-complete-4.0`. Keep bug fixes
   opt-in there and test both settings. Large refactors and platform
   work belong in `new-world`. Both branches preserve original gameplay.
6. Record necessary conversions individually in
   [type-boundaries.tsv](../config/reviews/type-boundaries.tsv). Specify
   the value and the reason it crosses that boundary. The key includes the
   domain, rule, path, source and destination names, conversion, role and
   enclosing function. Overloaded endpoints include the signature even
   for a parameter unique to one overload. A cast through a typedef keeps
   its canonical type too. If a writer loses its domain, even an unchanged
   narrowing conversion requires review.
   Repeated transfers in that context share a count. A mixed integer
   table can group lossless enum writes by family. Individual constants
   and sites remain in `flows.tsv`. Review the table when replacing one
   value with another in the same family. Neither moving a line nor
   replacing a value with the same conversion changes a review key.
   A changed count, new transfer, missing declaration, ambiguous selector
   or obsolete review must be resolved. Re-run the complete check.

## What the check proves

All observed writers of a propagated integer must agree. Inference repeats
through direct copies, including function calls, return values, chained
assignments and both arms of a conditional, until no further declaration
qualifies. In `maxMobility = currMobility = GetMobility()`, the second
copy reads the value already converted to `currMobility`. A
brace-elided initializer fills array and record fields in order. An explicit
cast, unknown writer, computation, mutation or observed address escape
stops inference. The direct conversion remains available for review.
For `(pick ? first : second) = value` the checker records both possible
destinations. It leaves them out of inference because the other destination
keeps its previous value. The same applies to a conditional array base.
A subscript never supplies the type of the array element. An indexed or
dereferenced pointer has a separate element entry, such as `mapExtra[]`.
For direct copies between identical pointer types, an unmodified local
can inherit the pointed-to domain. The pointer itself stays separate.

| Rule | Review trigger |
| --- | --- |
| `domain` | A transfer joins two known, different meanings, even at the same width. |
| `mixed` | Different known meanings reach one untyped integer. Check the writers that would otherwise be silent. A shared save buffer or a generic `min` parameter is a common example. |
| `untyped-source` | A tracked integer receives a direct copy from a declaration with no established meaning. Verify the source or review the caller. |
| `untyped-target` | A tracked value reaches a declaration where inference stops, even though its representation fits. Check for shared storage and other writers. |
| `narrow` | Storage shrinks at the destination or an intermediate cast. For an integer constant the actual value must be out of range. Packed fields use their bit widths. |
| `sign` | Signedness changes at the same width, or a signed value widens into unsigned storage. The check compares both the original and preceding type against each step, including after widening. |
| `erased` | An enum feeds integer storage without an explicit domain, even if a cast or a second writer stops propagation. |
| `ordinal` | An integer with unknown meaning supplies a tracked enum, including through an explicit cast. |
| `index` | A known index domain conflicts with the expected domain of that dimension, or an explicit cast risks changing the index value. |
| `untyped-index` | A checked dimension receives a direct index with no single known domain. Review each use of a shared counter in its own context. |
| `index-range` | A direct constant subscript lies outside a contracted array's visible bounds. A simultaneous domain mismatch for a named constant gives `index+range` or `untyped-index+range`. |
| `compare` | Different domains meet, a conversion risks changing either operand, or an unknown operand is cast to a tracked enum. The index retains the operator, explicit casts and implicit conversions to unsigned. |
| `bitwise` | The same risks occur between direct operands of AND, OR or XOR, including compound assignments. The result never propagates either operand's domain. |
| `io` | A tracked buffer reaches a raw file read or write. The review includes the direction and byte count. |

The file check follows the two-argument `read` and `write` signatures
used by `TAbstractFile`. It evaluates constants including `sizeof` in
the 32-bit Windows view. A byte count of -1 in the index means that the
size was unresolved. A changed constant size requires a fresh review.
Passing `p` transfers its elements, while `&p` transfers the pointer
itself. Passing an address to the recognized `write(const void*, unsigned)`
does not by itself block inference. A read can replace the value.
For concrete vectors, `&v[0]` belongs to `v[]`. Variable sizes, dependent
template expressions and pointer arithmetic still need inspection.

Direct literal writes to contracted signed and unsigned integers are
checked against the destination width, including bit fields. This covers
initializers, assignments, arguments and returns. For example, look up
`game::ultimateZ` to see the two stores of −1 that produce the unset
level byte 255. Subscript checks use each known array dimension, including
inner dimensions of array parameters. The outer bound of a decayed
parameter and the length behind a pointer are unknown. Taking the
address one past an array and unevaluated operands such as `sizeof`
are excluded. Explicitly cast literals, truth conversions and arithmetic
still need separate [literal review](cleanup/enums-constants.md).

The check covers observed source transfers. It cannot prove overflow
safety, bounds on computed expressions, indirect writes, virtual dispatch,
or the layout of a block written via `void*`. Arithmetic operands remain
searchable as references. Library result types such as `vector::size()`
can supply a value, but library implementations are outside the graph.
The subscript totals cover direct references on contracted dimensions.
Unknown domains are reported separately. A clean check says the measured
boundaries match the review. VC6 output remains the Windows verdict.

## Heroes II precedent

Heroes II's [strict enum pass](https://github.com/sushi-shi/homm2-decomp/blob/7b2d92806c9dd7b061d0ca481ff7629fbb07829e/docs/clang-strict-enum-build-errors.md)
keeps C++98 for matching analysis and selects a C++20 view for Clang
checks. Its [domain declarations](https://github.com/sushi-shi/homm2-decomp/blob/7b2d92806c9dd7b061d0ca481ff7629fbb07829e/include/Domains.h)
use scoped enums in the strict view. Its
[boolean field audit](https://github.com/sushi-shi/homm2-decomp/blob/7b2d92806c9dd7b061d0ca481ff7629fbb07829e/scripts/homm2/audit/bool_fields.py#L1195-L1360)
follows declaration identities through copies. Here Clang supplies the
declarations and the checked review describes the semantic types. This
keeps one set of ordinary VC6 declarations in the matching tree and in
its clean export. The [constant census](cleanup/enum-census.md) remains
the place to investigate the names of equal-valued constants.
