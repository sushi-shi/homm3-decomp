# Engine limits

[Guide](README.md) | [File formats](formats/README.md)

A map can declare a side length that its individual objects cannot store.
Start with the value you want to change, then follow it through the live
world, generation, save files and multiplayer messages. The numbers below
describe the Complete game on 32-bit Windows. The larger examples show
where an increase would exceed the original limits.

Keep default behavior and file compatibility on `engine-complete-4.0`.
Use [`HOMM3_FIX_BUGS`](optional-fixes.md) for fixes and test both settings.
Use `new-world` for large refactors and platform support. Preserve
original gameplay on both branches.

The game's build compiles [engine_types.cpp](../tests/engine_types.cpp).
It checks selected Win32 layouts, field types and function signatures,
including hero IDs and the two direction systems. Review it when changing a
limit.

The [ERA and WoG rules](../era/README.md) raise some of these limits
while they run. Without a profile every number below holds.

| Limit | Complete | With the rules |
| --- | --- | --- |
| Side of a generated map | 144 | [252](../include/Game/mapformat.h) |
| Boats | 64 | [65,535](../src/Game/era_maps.cpp) |
| Events and Pandora's Boxes together | 400 | 65,535 |
| Signs, mines and garrisons in a saved game | one byte for the count | four bytes ([revision 43](formats/saves.md#games-with-the-era-rules)) |
| Kinds of two-way monoliths | 8 | 32,768 |

## Map size and positions

| Value | Representation | First place to check |
| --- | --- | --- |
| Side in tiles | 36, 72, 108 or 144 in [EMapDimension](../include/Game/mapformat.h) | The [setup window](../src/Game/singleselectionwindow.cpp) sends the side and level count as two integers. The [map header](formats/maps.md) writes a four-byte side and a one-byte underground flag. |
| Plane | One or two levels | The game and [generator](../include/Editor/rmg.h) use zero-based level indices. The level count and the flag encode different values. |
| Anchor | Three unsigned bytes | [CObject](../include/Game/mapcell.h) uses the bottom-right tile. A column of 256 becomes zero. A trigger can be several tiles away. |
| Packed point | Four bytes | [type_point](../include/Game/struct.h) stores signed 10-bit X, 10-bit Y and 4-bit Z. Z shares the second short with Y. |
| Missing position | Depends on the consumer | Some gate and dock code uses 255. The any-town Grail objective translates the byte sentinel to -1. A real column 255 first collides with that sentinel on a side of 256. |
| Radar | 144 by 144 pixels | [UpdateRadar](../src/Game/advmgr.cpp) draws pixels only for the four standard heights. Input defaults to one pixel per tile. The [View World](../src/Game/viewwrld.cpp) drag clamp assumes two. |

Packed X and Y hold -512 through 511. Z holds -8 through 7.
[type_point::is_valid](../src/Game/findpath.cpp) checks only X and Y.
A loop that increments the packed field itself needs space for its
stopping value too. In
[searchArray::Clear](../src/Game/findpath.cpp), an exclusive bottom of 512
is already out of range. Byte anchors and the value 255 used for missing
positions become problems earlier.

Square maps hide mismatched bounds. The [shipyard and monthly creature
scans](../src/Game/game.cpp) test rows against width and columns against
height. [ValidMove](../src/Game/cursor.cpp) checks the destination row
against width. [DrawGround](../src/Game/advmgr.cpp) checks a bottom-border
column against height. For rectangular maps, test 36 by 72 and 72 by 36,
including the last row, last column and bottom border. The
[puzzle search](../src/Game/puzzlewindow.cpp) also uses width in a vertical
extent before clipping the result against height.

The [generator](../src/Editor/rmg.cpp) already writes object anchors and
starting town positions as individual bytes. [Saves](../src/Game/game.cpp)
write whole packed points for monoliths, whirlpools and underground gates,
with a signed 16-bit count per vector. The [move message](../include/Game/netmsg.h)
stores a byte hero ID at offset 20, a signed direction byte at 21 and a
four-byte point at 23 in 28 bytes. Teleport uses a full hero ID.
[Adventure directions](../include/Game/struct.h) run clockwise from
north (0) through northwest (7). The [replay record](../src/Game/event_record.cpp)
stores the direction in one byte and the hero ID in four. Changing the
point layout affects saves, replays and multiplayer.

[Location text](../src/Game/text.cpp) adds a ninth label for the center.
On a 36-tile side, [monster quests](../src/Game/seerhut.cpp) use integer
thirds, so column 24 is still in the middle. [Grail rumours](../src/Game/game.cpp)
and [monster victory conditions](../src/Game/newgame.cpp) use 0.33 and
0.66 of the side, placing column 24 in the last third. By default the
rumour uses X for both axes and the victory text calls the entire middle
column central. [`HOMM3_FIX_BUGS`](optional-fixes.md#names-and-movies) restores
the Y check in both cases.

Shroud changes have their own limit. Building the Grail in a Tower can
reveal a whole level in one [visibility record](../src/Game/event_record.cpp).
Each changed tile adds a packed point and two words. Save writes a signed
16-bit count and loops up to that count. A fully changed 181 by 181 level
has 32,761 entries. At 182 by 182 the 33,124 entries become -32,412 and
the loop writes none. Surface and underground use separate records.

The [typed visibility commands](../src/Game/adventuremapwindow.cpp)
`nwcWhatIsTheMatrix` and `nwcIgnoranceIsBliss` use a radius of 200
centered at (0, 0). The distance test includes half a tile of tolerance.
On a 144 by 144 layer, 20,730 tiles pass and six fall outside the circle.

| Row | Columns skipped |
| ---: | --- |
| 141 | 143 |
| 142 | 142, 143 |
| 143 | 141, 142, 143 |

Reveal adds the acting team's visibility bits. Reset clears all players'
bits inside the circle, keeps the monster bit and then recomputes normal
sight. The six skipped tiles can already be visible. The menu's reveal
starts at (30, 30) with radius 180 and covers the entire standard XL map.

## Movement and generation

The [hero](../src/Game/hero.cpp) keeps the current and daily movement
budgets in 32-bit integers. Land allowance uses the slowest stack and a
table ending at speed 20. Each [search array](../src/Game/findpath.cpp)
allocates two [records](../include/Game/findpath.h) per tile for stopping
and transit. Each record stores cost, adjusted cost and remaining movement
as three unsigned 16-bit values. The visited bit distinguishes a zero-cost start
from an unreached cell. The [AI](../src/Game/ai_player.cpp) also uses
65535 as the initial best allied arrival cost and saves a 16-bit target
distance. Some event appraisals take a signed short. Both
`mark_strategic_map` and `AI_choose_destination` use a signed 16-bit
index to scan a destination vector. With 32,768 candidates the last
index fits but the loop's exclusive end does not.

The route request called `PATH_UNLIMITED_MOBILITY` passes 59,999.
[PushPoint](../src/Game/findpath.cpp) has a separate queue threshold of
500. At even 50 points per step, 1,439 straight steps cost 71,950, more
than either the request limit or an unsigned word can hold.

Exercise both the cost estimate and the movement balance after a spell.
The [AI shortcut search](../src/Game/ai_player.cpp) estimates Dimension
Door at 200 points for every mastery. A successful jump spends mana and
one daily cast while leaving the movement balance unchanged. The
[human spell](../src/Game/advspells.cpp) and AI Town Portal charge
200 points at Expert mastery or 300 at lower levels.

The [random map generator](../src/Editor/rmg.cpp) has its own limits.

* Templates measure area in units of 36 by 36 tiles. For two levels,
  integer division by 1,296 gives 32 units at side 144 and 3,200 at side
  1,440. Islands adjust the result again. Check available templates as
  well as the request parameters.
* Zone filtering tracks occupancy in a two-entry array, one for each
  level. The template's area and number of levels are separate constraints.
* [Voronoi construction](../src/Editor/rmg_voronoi.cpp) uses fixed bounds
  of -200 and 400. Zone IDs are renumbered and water zones can be added.
  The signed eight-bit fields in a square reach 127.
* Zone rectangles usually store columns in X and rows in Y. The island
  noise mask transposes those axes and indexes the array with
  `minimumY + minimumX * width`. Preserve the distinction when changing
  rectangle or coordinate types.
* Center, border and entrance costs use unsigned words. The generator
  clears them to 32,700, resets route costs to 32,000 and tests against
  30,000 in connection and road searches. The comparisons differ at equality.
* The generator translates release ordinals 0, 1 and 2 into
  [map formats](../include/Game/mapformat.h) 14, 21 and 28.
* A template player number becomes a zero-based position. Neutral zones
  can use -1. The [generator](../src/Editor/rmg.cpp) indexes
  `m_playerIndexMap` at that position plus one. Row zero and unassigned
  rows hold -1. Assigned rows 1 through 8 contain game seats 0 through 7.
  Selection counts starting zones, but assignment needs distinct positions.
  For example, two human starts both marked player 1 can pass selection
  for two humans. The second search then reaches the end of the flags,
  and the generator goes on with the first template, as the original does.
  [`HOMM3_FIX_BUGS`](optional-fixes.md#campaigns-and-random-maps) counts
  distinct positions before it accepts a template.
* Human and computer teams are drawn separately. The draw indexes
  `playersPerTeam` by a local offset. Adding `firstTeam` produces the
  saved team ID. The first computer team follows the last human team.
* A seat with both human and computer starting zones can enter both
  team draws while counting only as human. If team assignment runs,
  the computer draw can exhaust its allotted places and take a remainder
  with divisor zero. An optional fix can remove overlapping computer
  flags before counting so each seat consumes exactly one place.

For two 1,440 by 1,440 levels there are 4,147,200 tiles. These are the
individual array sizes before allocator overhead, variable lists and
other working storage. They need not all be live together.

| Array | Bytes per tile | Bytes for both levels |
| --- | ---: | ---: |
| Generated squares | 48 | 199,065,600 |
| Adventure cells | 38 | 157,593,600 |
| One search array, two records per tile | 60 | 248,832,000 |
| One extra word per tile | 2 | 8,294,400 |

## Object identity

[Object loading](../src/Game/mapcell.cpp) maintains separate template
and placement vectors. Both counts occupy four bytes. A single tile can
hold several drawing entries and one selected placement.

```text
cell.object_type_index (i16) -----+
                                  v
drawing.ObjectIndex (u16) --> Objects[placement]
                                  |
                                  +-- TypeID (u16) --> ObjectTypes[template]
                                                           |       |
                                                         Type    Extra
                                                           |       |
cell.type <------------- base class after alias lookup ----+       |
cell.objectIndex (i16) <-------------- subtype --------------------+
```

* The 38-byte adventure cell is the in-memory layout. A
  [saved cell](formats/save-world.md) uses a 22-byte prefix and four bytes
  per drawing entry. The entry packs column and row into signed four-bit
  fields. An 8 by 6 object fits at offsets 0 through 7 and 0 through 5.
* When placement stamps a selected slot into the cell, slot 32,768
  becomes negative. Erase rejects negative slots and 65,535 becomes -1,
  the value for no selection. Drawing indices wrap at 65,536. Heroes,
  boats, the Grail and placeholders skip this stamping path. Events use
  a separate direct write.
* A [map placement](formats/objects.md) has a four-byte template index.
  The live object and [saved placement](formats/save-world.md) have two.
  The base-template cache treats every negative short as a miss, so it
  can append a duplicate template as early as slot 32,768.
* H3M stores the class and subtype in two four-byte fields. Saving writes
  the mapped base class in two bytes and the subtype in four. The selected
  cell also narrows the subtype to a signed short. Use all 232 trait
  entries when sizing a class table. `MAX_EVENT_TYPE` is 165, also the
  value of `TERRAIN_BRUSH_2`. A four-byte quest or linked-town identifier
  is independent of every vector slot above.
* The map reader allows 4,000 custom treasure entries shared by three
  kinds of treasure with 12-bit indices. Boxes and events share 400
  entries with 10-bit indices. Custom monsters have a separate 4,000-entry
  check, but store only eight index bits. Entry 257 therefore refers back
  to slot zero. Saves before version 25 used twelve bits before four went
  to fractional growth. Saved lists use signed 16-bit counts and load
  without the map reader's quotas.
* The [sign and bottle pool](../src/Game/game.cpp) writes its size in a
  signed byte. A map with 128 entries reaches the editor's limit and
  saves a count that loads as -128.
* [Black markets](../include/Game/game.h) also have a signed byte count.
  Each shop holds seven artifact IDs and occupies 28 bytes. The
  [writer](../src/Game/game.cpp) narrows the count before calculating the
  block size. At 128 markets that calculation already uses a negative
  count. Check both the count and the record size when adding stock.

* The [kingdom overview](../src/Game/overview.cpp) tracks active mines
  owned by the local player in one signed byte per resource. With 128
  mines of one kind the displayed count becomes −128. A larger mine pool
  needs wider display counters as well as a compatible save format.

* The [save converter](../src/Game/mapcell.cpp) repacks ordinary artifact
  guards in early saves. The creature ID grows from eight to nine bits.
  The count shrinks from fifteen to fourteen bits, so it loses the high
  bit for quantities above 16,383. Custom map guards use separate army
  records. Keep these paths distinct when expanding the creature list.

## Heroes, players and towns

| Domain | Count | Dependencies |
| --- | ---: | --- |
| [Hero roster](../include/Game/heroid.h) | 156 in Complete | Live heroes, map overrides, the 128-hero RoE encoding and save-version conversion |
| [Portraits](../include/Game/herotraits.h) | 163 | Biography and portrait lookup, including portrait-only entries starting at 156 |
| Player seats | 8 | Starting heroes, team data, ownership and per-hero eligibility masks |
| [Active heroes per player](../include/Game/game.h) | 8 | Mobile roster, adventure locators, hiring, transfers into and out of garrisons |
| Tavern offers per player | 2 | Shared by the player's taverns. Replacing a recruit also consults the other slot. |
| [Lobby choices](../include/Game/singleselectionwindow.h) | 16 | Filtered hero IDs per player. The selected index is a slot in this list. |
| [Playable factions](../include/Game/town_type.h) | 9 | Conflux adds a ninth bit. RoE reads a byte for legal factions, later maps a word. |
| Town references | 72 per player, 48 bits for special building visits | The player list stores signed bytes. The [hero visit mask](../include/Game/hero.h) uses town indices. |

[Hero allocation](../src/Game/game.cpp) records free (-1), owned (0 to 7),
reserved (64) or imprisoned (65) separately from the allowed-player
mask. A prison reserves an identity before rescue. For a RoE map,
the reader expands the 128-bit availability mask and enables IDs 128
through 143 outside campaigns. Pre-AB game rules separately reserve
IDs 128 through 155. Ordinary tavern offers check player eligibility.

Try a player with two remaining eligible recruits. Hire the first,
then reopen the [tavern](../src/Game/townmgr.cpp). When no replacement
is available, the second hero is still selected but the portrait can be
blank. Only the first slot sets the image command, and the Hire hint
initially uses that empty slot. The [tavern fix](optional-fixes.md#heroes-and-towns)
sets each image command independently and keeps the selected slot in sync
with the remaining hero.

The [generator](../src/Editor/rmg.cpp) gives each prisoner a concrete
hero ID and writes -1 in the owner byte. The [map reader](../src/Game/mapcell.cpp)
uses that signed byte as a player index before handling prisons. It reads
the four bytes immediately before `startingHero` and writes the hero ID
there if it finds -1. The [prison fix](optional-fixes.md#heroes-and-towns)
checks the owner before accessing `startingHero`. Test with a fixed
prisoner and an owner byte of 0xff.

Exercise a campaign carryover with the same ID as a prisoner too.
If [campaign setup](../src/Game/customcampaign.cpp) finds a replacement,
it copies the prisoner's owner (-1) into the new allocation byte. This
means free, so hero registration can use -1 as a player slot. This is a
conditional code path. Its occurrence in shipped scenarios is unknown.

The [lobby](../include/Game/singleselectionwindow.h) has 163 portrait
pointers. It stores and releases the random portrait through index 163,
which overlaps the following pointer. A separate random portrait slot
is worth checking when expanding the roster.

The lobby transfers the full 460-byte `SGameSetupOptions` record with
handicaps. Its [save and load methods](../src/Game/game.cpp) transfer
the eight color bytes twice, including in the space for handicaps.
Check both the lobby exchange and save compatibility when changing seats.
The acting player and the local viewer can differ on a network turn.
Each has an eight-bit mask. [New game setup](../src/Game/newgame.cpp)
assigns human-only seats before flexible ones. Each signed byte in
`playerPos` holds a zero-based human seat number, -1 for an inactive
slot or 10 for a computer. The save header stores the current player in
four bytes.

On allied maps, player and team numbers can differ. The
[defeat-hero objective](../src/Game/game.cpp) passes the owner directly
to `IsHumanTeam`. The capture-town check calls `GetTeam` first. Use a
scenario where the target's seat and team differ to expose the difference.

Exhaustion differs by caller. The weighted recruit picker can return
`eHeroNone`. Starting selection can fall back to all eligible classes
and read the first uninitialized choice when none qualify. In the first
two tutorial weeks the scan checks only class and free status. It can
reach ID 156 on exhaustion. Exercise each path when extending the pool.
The eight-byte save signature has no dependency on player count.

### Buildings and town events

| What the number selects | Size | Example |
| --- | ---: | --- |
| [Internal building ID](../include/Game/town.h) | 44 | The five Mage Guild levels use IDs 0–4. Town Hall has ID 11. The Grail has ID 26. |
| Building bit mask | 64 bits | The high bits can fit more buildings, but the prerequisite and inclusion tables still have only 44 columns. |
| [Editor building slot](../src/Game/town.cpp) | 41 | Event slot 11 translates to the first Mage Guild level. Slot 17 translates to the Grail. |
| [Hall menu](../src/Game/townmgr.cpp) | 18 positions | [Faction tables](../src/Game/castle.cpp) use 16 to 18 positions. The first seven are dwellings. A position can select different buildings as construction progresses. |
| Dwelling row | 14 | Seven tiers have separate normal and upgraded populations. The town screen displays seven active positions. |

[Town events](../src/Game/mapcell.cpp) read six map bytes for the 41
slots. Saves transfer the whole eight-byte mask. Two cases matter when
changing the format or importing custom maps.

* The reward loop tests 44 bits before translating them. Set padding
  bits 41 through 43 can take it past the faction's translation row.
* Some slots have no building for that faction. They translate to 44.
  Custom starting buildings can use that value directly as an inclusion
  index. A [campaign bonus](../src/Game/customcampaign.cpp) also reads a
  one-byte editor slot, translates it and uses the result for its icon.
  Validate the input slot and the translated ID separately in an importer.

The [AI's construction budget](../src/Game/ai_player.cpp) reads nine
special price rows per faction, starting at building ID 17. An unbuilt
Grail can pass the legality and prerequisite checks even without the
artifact. ID 26 selects the row past the ninth price. On Windows the
first eight factions then read the next faction's first price. Conflux
reads the beginning of Castle's inclusion masks. When other building
costs are lower, the AI can estimate a demand of 1 ore, 3 crystal and
7 gold from these masks. The separate purchase score excludes the Grail.

### Recruitment reserves

The [AI](../src/Game/ai_player.cpp) ranks available stacks separately
for each town and budgets for the top two. The population and its product
with the creature's AI value pass through a signed short. The sorting
field is already 32 bits when it receives the truncated product.

Try a single Castle with just these three offers.

| Offer | Value before truncation | Signed sort key | Gold price |
| --- | ---: | ---: | ---: |
| 1 Pikeman | 80 | 80 | 60 |
| 1 Archer | 126 | 126 | 100 |
| 4 Archangels | 4 × 8,776 = 35,104 | −30,432 | 20,000 |

The game reserves 160 gold. [`HOMM3_FIX_BUGS`](optional-fixes.md#armies-and-ai)
keeps the full product through the sort and selects the Archer and
Archangels for 20,100 gold. Both paths use the original stack sizes for
pricing. Also check a town with only one offer. Subtracting two from
the unsigned list size wraps and skips that town's reserve.
The same setting uses a signed count and includes that single stack.

### Skill capacity

The [hero](../include/Game/hero.h) stores four primary attributes in
signed bytes. `GetPrimarySkill` limits the effective value to 99. The
minimum is zero for attack and defense and one for power and knowledge.
The setter and adjustments work on the raw byte.

There are 28 secondary skill IDs and eight learned slots. The
[AI university routine](../src/Game/philai.cpp) checks for room when
the hero arrives. If a purchase fills slot eight, the loop can still
choose the highest numbered unlearned skill when the university offers
it and the class can learn it. Each failed purchase then costs 2,000
gold until the player has less than that left. For example, 4,500 gold
after filling the last slot can fall to 500. A map university can offer
the necessary skill. The Conflux university only offers IDs 14–17 and
at least two of IDs 18–27 must still be unlearned.

The [hero save](../src/Game/hero.cpp) has 28 signed mastery bytes and
28 unsigned acquisition-order bytes. A newly learned skill gets order
one through eight. Zero means absent. Mastery runs from zero for None
to three for Expert. `GiveSS` caps gains at Expert. `SetSS` can overwrite
an existing level directly. A value of four would index past the
four-entry movement and bonus tables. The [skill descriptions](../src/Game/herodefs.cpp)
have only three trained entries. Basic selects the first one.

The [level update message](../include/Game/netmsg.h) contains the skill
levels and count. The [receiver](../src/Game/remote.cpp) keeps the
existing acquisition order. Test a remote human defender who wins a
battle with seven skills and gains a level. If the attacker's peer chose
an upgrade but the defender learns a new skill, that peer can have eight
skills and only seven order entries. `GetNthSS(7)` then returns −1 and
`HasSecondarySkill` misses the newly learned skill. A subsequent hero
save preserves both arrays independently.

## Spells and creature effects

| What the number selects | Entries | First boundary to check |
| --- | ---: | --- |
| [Hero spells](../include/Game/spell_type.h) | 70 | Adventure spells occupy IDs 0–9 and combat spells 10–69. A hero stores separate learned and available lists, each 70 bytes. |
| [Spell traits](../include/Game/armygrp.h) and [stack effects](../include/Game/army.h) | 81 | IDs 70–80 run from Stone Gaze through Acid Breath. Each stack has 81 durations and 81 mastery values. |
| [Combat animations](../include/Game/spelleffect_type.h) | 83 | The trait's `m_effect` selects an animation. Using the spell ID here can play the wrong effect. |
| [Guild offers](../src/Game/town.cpp) | 5 × 6 | Guild level one selects row zero. The normal limits are five, four, three, two and one. The Tower Library can add one per row. |
| [Spellbook controls](../src/Game/spellbookwindow.cpp) | 12 | A school's first page uses the first two positions for its heading. Empty positions carry `eSpellNone`. |

The [traits loader](../src/Game/spelldefs.cpp) expects at least 92 rows
in `SPTRAITS.TXT`. Counting from zero, it reads rows 5–14, 18–77 and
81–91. Each data row needs 33 columns. The release build can index
past a short row even if the sheet has enough rows. The 136-byte trait
record includes nine faction weights and four entries apiece for mana,
mastery bonuses, AI values and descriptions. The [school flags](../include/Game/spellschool.h)
can be combined. Four means Water as a mask and also happens to be the
number of schools.

Changing the ordinary spell count affects three layouts independently.

* The [map generator](../src/Editor/rmg.cpp) writes a fixed nine-byte
  town ban mask. AB and SoD also write nine bytes for fixed spells before
  the bans. The [map reader](../src/Game/mapcell.cpp) rounds the spell
  count up to whole bytes. IDs 70 and 71 still fit the masks. With 73
  ordinary spells, the reader consumes a tenth byte per mask and loses
  the start of the town events. Adding an ordinary spell also requires
  a plan for the existing creature IDs starting at 70.
* The [town save](../src/Game/town.cpp) writes 120 bytes of guild spell
  IDs and then **70 bytes** for the ban mask. Only the first nine carry
  bits. Adding one entry to the buffer shifts the following fields even
  when the map masks still fit.
* [Hero saves](../src/Game/hero.cpp) use a byte per spell in each list.
  The [old campaign hero](../src/Game/customcampaign.cpp) embeds both
  lists in a fixed 0x462-byte record. Conversion restores learned spells
  through `AddSpell`. Check the saved layout separately from the map's
  [starting spell field](formats/objects.md).

### Active effects

Use the following cases when changing spell counts, mastery storage
or the way the game applies and removes effects.

* [Dispel](../src/Game/spells.cpp) below Expert checks for any active
  combat spell or creature effect. Poison and Disrupting Ray can each
  qualify a friendly target alone. Both survive cancellation. With no
  Sphere of Permanence, an otherwise eligible caster can spend the mana
  and the round's cast without removing the condition.
* [Recasting Slayer](../src/Game/army.cpp) at higher mastery can raise
  the mastery table entry while leaving the first cast's `slayerLevel`
  in use. On ordinary terrain, have a Master Genie cast Advanced Slayer
  on Pikemen against an army with a Green Dragon and a Titan. The Dragon
  makes Slayer a possible random choice. If a hero then casts Expert
  Slayer on those Pikemen before the first effect expires, they still
  miss the +8 Attack against the Titan. A fresh Expert cast grants it.
* [Basic Forgetfulness](../src/Game/drawing.cpp) lets shooters fire.
  The ordinary preview still multiplies both damage bounds by the whole
  stack. The [attack](../src/Game/army.cpp) rolls damage for half the
  shooters, rounded down with a minimum of one. Try ten Archers against
  ten healthy Gnoll Marauders five hexes away. Use a clear shot, equal
  effective Attack and Defense, zero Luck, no Archery or Armorer and
  no other effects. The preview gives 20–30 damage. The shot deals 10–15.

## Armies and combat

* [Adventure armies](../include/Game/armygrp.h) have seven slots. Most
  map stack quantities pass through signed 16-bit storage.
  `armyGroup::save` writes seven 32-bit IDs followed by seven 32-bit
  counts. Box and event rewards use a signed byte count and read that
  many pairs without checking the seven destination slots.
  [Swap](../src/Game/armygrp.cpp) still uses a signed short temporary.
  The [quest and reward readers](formats/objects.md#seers-huts-and-quest-guards)
  have different rules.
* The [encounter setup](../src/Game/events.cpp) reorders mixed armies
  using a seven by seven by seven table. The first and third creature
  types' stack counts choose a permutation. Each output slot then picks
  one input slot for both creature and quantity. Only the pyramid uses
  this path. Twenty Diamond Golems occupy two stacks, leaving one to
  five stacks of Gold Golems and no third creature type. Check both
  counts against 0 through 6 and the total against seven before reusing
  this table for another encounter.
* The [creature market](../src/Game/tradpost.cpp) draws both columns
  using the resource count. Seven rows happen to fit both the army and
  the resources. Increasing either count alone can hide a stack or read
  past the army. Exercise both the last slot and an empty slot.
* In the [quick hero window](../src/Game/quickherowindow.cpp), the
  disguise scan compares a slot number to the missing creature ID.
  An empty slot after a nonempty one can read creature traits at -1.
  The [Disguise fix](optional-fixes.md#armies-and-ai)
  checks the creature ID before looking up its traits.
* Wandering monsters have a 12-bit quantity and four fractional growth
  bits. Weekly growth caps the integer part at 4,000. A dwelling has
  four creature entries with signed short populations. The
  [AI](../src/Game/ai_player.cpp) also adds growth and sums recruits
  across towns in signed 16-bit storage.
* A [creature bank](../src/Game/creature_bank.cpp) narrows its reward
  quantity to a signed byte. A count of 128 becomes negative and the
  reward check then skips the troops.
* [Combat](../include/Game/cmbtmgr.h) tracks twenty searchable armies per
  side, allocates a twenty-first entry and has twenty effect flags per
  side. A [hex](../include/Game/hexcell.h) tracks fourteen bodies in
  parallel arrays. Wide creatures can leave a body in two hexes.
  [Combat directions](../include/Game/path.h) run clockwise from northeast
  (0) through northwest (5). A wide creature has two extra attack
  positions, above (6) and below (7).
* A stack attack uses a side and slot. [Hypnotize](../include/Game/army.h)
  changes which side controls a stack without changing its owner.
  A wall attack uses side -1 and an aim hex or a tower code, 254 or 255.
  After [melee](../src/Game/army.cpp) the side can be -1 while the previous
  slot remains. Check the command before interpreting the target.

### Elemental placement

The [summon spell](../src/Game/spells.cpp) checks the side's stack count
and its previous elemental type. A Water Elemental also needs two adjacent
hexes in one row. If every placement fails, the search leaves the hex at
-1. With a free stack slot, [`AddArmy`](../src/Game/command.cpp) then
reads `cell[-1]` before the new stack checks its position.

This example uses the [two-ship layout](../src/Game/cmbtmgr.cpp).
Each `AA` or `BB` marks one double-wide stack. The hulls block `#`,
three Force Fields block `F` and the dots are empty.

```text
AA.AA####.BB.BB
.F.AA.###.BB.BB
.F.AA.AA.BB.BB.
.F.AA.###.F.BB.
.AA.AA###.F.BB.
.F.AA.###.F.BB.
.F.AA.###.BB.BB
.F.AA.###.BB.BB
.AA.AA.AA.BB.BB
AA.AA#####BB.BB
AA.AA#####BB.BB
```

Side A has 18 stacks and side B has 19. Both have room in their army
arrays. All 50 empty hexes are isolated horizontally. To test this case,
use two manual heroes with ample mana in boats, keep the original stacks
alive and move Water summons into place with Expert Teleport. Cast two
Advanced Force Fields at 53 and 96 in one round. The next round, cast
the third at 121 before the other hero summons Water. A fix can reject
the summon before spending mana when no pair fits.

### Siege targets

The [siege tables](../src/Game/cmbtmgr.cpp) link eight catapult targets
to eighteen wall sections. Each target has an aim point and an optional
blocked row. Destroying a section opens the hex given by that row.
The mid upper wall illustrates the difference. Its aim point is hex 62
and its opening is hex 78.

`walls.txt` needs one heading row, then two heading rows and eighteen
sections per town. Nine towns require 181 rows. The loader accepts 179
and reads through row 180, so a sheet missing either of its last two
rows can pass the initial check.

| Breach | Section | Target | Blocked row | Hex |
| --- | ---: | ---: | ---: | ---: |
| Upper wall | 6 | 1 | 1 | 29 |
| Mid upper wall | 8 | 2 | 4 | 78 |
| Gate | 9 | 3 | 5 | 96 |
| Mid lower wall | 10 | 4 | 7 | 130 |
| Lower wall | 12 | 5 | 10 | 182 |

The [defending AI](../src/Game/ai.cpp) checks these five sections for
breaches in `should_stay_in_castle`. It reuses the section number when
looking up a target. Section 6 reaches the lower tower, whose blocked
row is -1. The other four section numbers exceed the target table.
Keep the section, target and row separate when changing siege layouts.

[Earthquake](../src/Game/spells.cpp) counts only targets with strength
left after pending hits. It then selects among targets with strength
left before those hits. An early wall already due to fall can take
another hit, leaving a later wall out of the draw.
