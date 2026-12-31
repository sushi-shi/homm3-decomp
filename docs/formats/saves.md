# Saved games

[Format index](README.md) | [World](save-world.md) | [Players, towns and heroes](save-heroes.md) | [Recorded events](replay.md)

[Versions](#three-version-numbers) / [Map header](#saved-map-header) /
[Objectives](#objectives) / [Setup](#setup-and-header-tail) /
[Campaign](#campaign-state) / [World order](#from-the-header-to-the-world) /
[After the heroes](#after-the-heroes) / [ERA rules](#games-with-the-era-rules) /
[Gzip checksum](#gzip-checksum)

`game::SaveGame` chooses `.GM1`, `.GM2` and so on by **human** player
count. Campaigns use `.CGM` and tutorials use `.TGM`. The file is a
[gzip member](archives.md#zlib-and-gzip). A standard reader can report
a [checksum error](#gzip-checksum) even on a fresh save. All offsets
here refer to the expanded stream.

The [header loader and game loader](../../src/Game/game.cpp) run in
sequence. The browser can stop after the header. Loading a game continues
through the world and the final record of visible actions.

```text
   save ID and version ----> saved map header ----> setup
                                                      |
   header tail <----------- [campaign state] <-- campaign flag
       |
       v
   flags and rumors -> markets -> world -> object pools
                                                |
   hero availability <- heroes <- towns <- players
       |
       v
   calendar and flags -> extra tile data -> travel links
                                                |
   recorded events <--- creature banks <--- universities
```

A bare field is one byte. `str16` starts with a signed 16-bit length
and `str32` with a 32-bit length. Each is followed by the text bytes
without a final zero. An empty string still costs its length field.
Fixed character arrays occupy their full width even when empty.

## Three version numbers

```text
   expanded file       0          8          12         16         48
   versions 40..42     | ID[8]    | save:i32 | game:i32 | pad[32]  |
   versions 16..39     | ID[8]    | save:i32 | pad[32]        |
                                                             44
   next word           original map version:i32

   ID for ordinary or tutorial    48 33 53 56 47 00 00 00   H3SVG
   ID for campaign                48 33 53 56 43 00 00 00   H3SVC
```

[Save revisions](../../include/Game/savegame.h) control the layout of
every following record. The [product](../../include/Game/gameversion.h)
identifies the rules in use. The [map version](maps.md) records where
the scenario came from. A revision 42 save can contain product 2
and map version 14, for a RoE scenario played under SoD rules.

| Save revision | Product at header load | Map header begins at |
| --- | --- | --- |
| 16 to 18 | 0, RoE | 44 |
| 19 to 24 | rejected | - |
| 25 to 30 | 1, AB | 44 |
| 31 to 39 | 2, SoD | 44 |
| 40 to 42 | explicit four-byte field | 48 |

The Complete reader also rejects revisions below 16 or above 42. A game
with the [ERA rules](#games-with-the-era-rules) has revision 43.
The installation can further restrict products. A later one-byte
product field still exists in every file. For revisions below 40 the
full game loader takes its value from there.

## Saved map header

`NewSMapHeader::Load` reads this form. Compare
[the original map](maps.md#header), where strings have wider lengths,
objectives can refer to coordinates, and hero availability is in the
header itself.

```text
   map version:i32   playable   side:i32   has underground
   name:str16   description:str16   difficulty   [level cap from 27]

   8 * player slot
     human   computer   AI strategy
     legal towns (1 byte through 27, 2 from 28)
     random alignment   generate hero
     if generating     town x   y   z
     hero ID
     if ID != FF       portrait   name:str16

   victory   loss
   team count   [8 team numbers if count != 0]

   from 30   customization count
             count * [hero   portrait   name:str32   [players from 31]]
```

The version 30 customization defaults to all players. There is no
31-byte H3M padding here. The first byte after the saved header is
the first player's color in the setup block.

### Objectives

As in [the map](maps.md#victory-and-loss), FF ends the record. Any other
victory type takes two flags for normal victory and computer players.
The following sizes exclude the type and flags. A position is three
bytes in x, y, z order.

```text
   victory     saved payload
     0         artifact:u8
     1         creature:u8   amount:i32
     2         resource:u8   amount:i32
     3         town position   hall level   fort level
     4         Grail town position
     5         hero ID:u8
     6, 7      town or monster position
     8, 9, 11  no payload
    10         artifact:u8   town position
    12         days:i32

   loss        saved payload
     0         town position
     1         hero position in revision 16, hero ID:i16 thereafter
     2         days:i16
```

For example, the victory "defeat hero" followed by the loss "lose
hero" can use one byte and two bytes respectively for the two IDs.
Both targets were positions when the scenario was first opened.

## Setup and header tail

The [setup structure](../../include/Game/game.h) contains wider hero
IDs in memory. Its writer emits one byte per starting hero. Offsets
below begin at the first color. They total 436 bytes.

```text
     0   colors[8]                         8   colors again[8]
    16   alignments[8] as i32             48   player positions[8]
    56   selected difficulty              57   map filename[251]
   308   directory[100]                  408   can switch to computer[8]
   416   selected player                 417   initialized
   418   initial human count             419   turn duration
   420   starting heroes[8]              428   starting bonuses[8]
   436   end of setup

   campaign flag:i16
   if set    campaign state (below)
   game filename[351]
   difficulty rating:i16   eliminated count   eliminated[8]
   8 * was human:i32   current player:i32
```

The second color row is a game bug. It occupies the space intended
for handicaps. The reader also writes it into colors, leaving handicaps
alone. Before revision 28 the loader replaces the directory with
`maps` after reading all 100 bytes. The last 398 bytes starting with
the game filename always follow the optional campaign state.

The original leaves the 32 reserved header bytes, the unused filename
tail and some fields of towns, heroes, boats and absent players
uninitialized. Files for the same position can differ there. The games built
from this source [set them](../porting.md#what-a-save-held-from-uninitialized-memory).
The campaign flag determines whether to read the next block.

## Campaign state

The [campaign reader](../../src/Game/customcampaign.cpp) restores
progress and crossover pools. The [H3C](campaigns.md) contains the
maps and their starting choices.

```text
   revisions 28..42
   cheated   secret active   current map   campaign number
   region count   crossover index   briefing choice
   campaign filename:str32
   completed flags[14 before 36, 21 from 36]

   score count
   repeat count * [completed   days:i32   score:i32   order   pool]

   pool count
   repeat for each pool
      hero count       count * saved hero
      item count:u16   count * [artifact:i16   spell:i16]

   assignment count    count * assigned hero:i16
```

The score record takes 11 bytes. The completion order comes before the
pool index in the file. A custom campaign moves from ordinal 13 to 20
in revision 36. A region map index in an H3C uses a separate numbering
system. A [saved hero](save-heroes.md#heroes) here uses the same version
rules as the main hero pool.

Earlier saves use a single packed
[t_old_campaign](../../src/Game/customcampaign.cpp) of 0x66A9 bytes.
Even an unused hero slot occupies its full space.

```text
   offset   length    old campaign field
       0        5     map, campaign, cheated, secret, custom
       5        4     region count
       9       61     filename
      70       40     selectable scenarios[8] and maps[32]
     110      256     won[8][32]
     366      512     days[8][32] as i16
     878      512     scores[8][32] as i16
    1390        8     campaign completion
    1398        4     briefing choice
    1402     6912     8 * 32 * map traits[27]
    8314        5     artifact:i32 and guard bit byte
    8319    17952     2 * 8 * old hero[1122]
   26271        2     pool sizes
   26273        8     assigned carryovers
   26281              end
```

Only the first seven completion flags transfer. Each old hero has
18 equipped slots. The conversion loop tries to load a nineteenth and
can equip the first backpack item as well as copying it to the pack.

## From the header to the world

```text
   from 41   player who found the Grail
   from 25   reserved artifacts[N]   allocated artifacts[N]
             N = 129 through 33, 144 from 34
   from 29   disabled secondary skills[28]
   current rumor:str16   rumor allocation[256]
   rumor count:i32       count * [text:str16   unavailable]
   black market count    count * [7 * artifact:i32]
```

The artifact and skill tables use **one byte per entry**. Treating
them as the packed masks found in an H3M shifts every following
record. Continue with the [saved world](save-world.md), including the
object pools, then the [eight players, towns and heroes](save-heroes.md).

## After the heroes

```text
   before 31   old tavern offers[8]
   all         hero allocation[128 before 25, 156 from 25]
   from 31     156 * allowed players mask:u8

   new campaign   player count
   Grail x:i16   y:i16   z   radius   valid
   old product   cheated
   day:u16   week:u16   month:u16

   8 * system ID[4]            7 * market artifact:i32
   information flags[32]       guard flags[8]
   3 * cartographer mask:u16   cartographer flags[3]
   unused:i32                  written as zero
   width * height * levels * extra tile:u16

   P * vector of two-way monolith points
   P * vector of one-way exit points
   whirlpool points   underground gates   gate exit indices
   universities   creature banks   recorded events
```

The fixed stretch from the new campaign byte to the start of the
extra tile array takes 17 + 109 + 4 = 130 bytes. The product field at
this position remains even in revision 42.

P is 3 before revision 32 and 8 thereafter. Each travel vector starts
with a short count followed by four-byte elements. That makes 9 or 19
counts including the last three travel vectors. Even a map with no
portals has those counts. The [pool descriptions](save-world.md#travel-and-banks)
continue up to the [recorded events](replay.md) at the end of the file.

## Games with the ERA rules

A game that runs [ERA and WoG rules](../../era/README.md) is saved as
revision 43. So is one with more than 255 signs, mines, garrisons or boats.
Complete does not read such a file. The records are those of revision 42
with these differences:

```text
   where                             in revision 43
   after the header tail             size:i32   names of the chosen rules
   signs, mines, garrisons, boats    count:i32 in place of one byte
   a boat, a recorded boat           its number:i32 in place of one byte
   after the one-way exits           kinds:i32
                                     kinds * [kind:i32   count:i32   count * point]
   after the recorded events         rule state, below
```

The kinds are two-way monoliths from the ninth on, which have no pool of
their own in Complete. Without rules the size of the names is zero, and any
player can load the game. Otherwise the file needs a profile and starts the
rules that it names, with the same pack.

```text
   rule state   "ERAL"   version:u32   count:u32
                count * [key:u32   value:i32]       in the order of the keys
   version 4    mark[2]:u32                         the pack and the selection
                the fields that the rules store     (era_store.cpp)
```

With [HD+](../hd-menus.md#hd-block) on, its block follows the rule state, or the
recorded events in a game without rules.

[era_maps.cpp](../../src/Game/era_maps.cpp) has the counts,
[era_choice.cpp](../../src/Game/era_choice.cpp) the names and
[era_world.cpp](../../src/Game/era_world.cpp) the state. A network game is
played by Complete's rules and never has them.

## Gzip checksum

The Windows revision 42 writer can restart the gzip CRC in the middle
of a save. In one game on Arrogance the CRC restarted just after the
empty university count.

```text
   0                277865   277867             281747
   +---------------------+-------+-------------------+
   | header, world, links| 00 00 | banks and events  |
   +---------------------+-------+-------------------+
                          count=0 <-- 3880 checked -->
   <----------------- ISIZE = 281747 ---------------->
```

By default, [save_vector](../../src/Game/game.cpp) writes a two-byte
count and calls [write](../../src/Game/gzfile.cpp) for the elements.
With a null buffer, the zero-byte write resets the running CRC to
zero. The trailer then checks only the bytes after that count. An empty
vector can still own storage from an earlier map, so counting back to the
last empty list alone can give the wrong starting point.

With [`HOMM3_FIX_BUGS`](../optional-fixes.md#saved-games)
enabled, and always in revision 43, the writer skips empty element transfers
after the count, so the checksum covers the whole file. This concerns the
one-byte black market count and the two-byte counts for travel lists,
universities and bank artifacts. The game can load older saves in either
mode. A reader that computes a different CRC can receive the last record in
full and then see a zlib error on a further read. The game stops after the recorded events.

Check the full CRC first. For a Windows save with this quirk, verify the
deflate end marker, expanded length and complete record layout. Check
the boundaries after empty black market, travel, university or bank
artifact counts. Report the length the CRC actually covers. Damage to
earlier bytes may go undetected.
