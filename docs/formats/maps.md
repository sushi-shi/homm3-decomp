# Scenario maps and tutorials

[Format index](README.md) | [Placed objects](objects.md) | [Campaigns](campaigns.md) | [Saved games](saves.md)

[Header](#header) / [Players](#player-slots) / [Objectives](#victory-and-loss) /
[Hero defaults](#before-the-terrain) / [Terrain](#terrain) /
[Templates](#templates-and-placement) / [Events](#timed-events-and-end-of-map) /
[Translations](#translations)

The game lists `.h3m` scenarios and `.tut` tutorials separately in
[scenario selection](../../src/Game/singleselectionwindow.cpp). Both
use the map reader. Start with the expanded bytes. A file on disk
normally passes through [gzip](archives.md#zlib-and-gzip). A campaign
already supplies a stream for the selected map.

```text
   version           first four bytes    name used here
   14                0E 00 00 00         RoE  Restoration of Erathia
   21                15 00 00 00         AB   Armageddon's Blade
   28                1C 00 00 00         SoD  Shadow of Death / Complete
   51                33 00 00 00         WoG  only with a profile, see below

   header ----------------------------------------------------+
   | identification, eight players, victory, loss, teams      |
   | hero availability, placeholders, custom names, padding   |
   +----------------------------------------------------------+
   | exclusions, rumors, hero defaults                        |
   +----------------------------------------------------------+
   | terrain, surface first, then underground if present       |
   +----------------------------------------------------------+
   | templates -> placed objects -> timed events -> [trailer]  |
   +----------------------------------------------------------+
```

With the [ERA and WoG rules](../../era/README.md) the game also reads maps
from WoG's editor, and writes such maps when it generates one with WoG's
objects. They have the layout of SoD, with sides of up to 252 tiles and
more kinds of objects. Scripts in the language of ERA (ERM) that a map
brings do not run.

All bare fields below occupy a byte. A `str` is a four-byte length
followed by that many bytes. A `pos` is three bytes in x, y, z order.
`AB+` includes SoD. A field marked `?name` has a one-byte presence flag
and carries its body only when the flag is set. Version tests consume
no flag.

## Header

[NewSMapHeader::Read](../../src/Game/game.cpp) can read the entire
header without touching the terrain. The first ten bytes give the
dimensions even when the map name and description are very long.

```text
   +0   version:i32
   +4   playable
   +5   side:i32
   +9   has underground
   +10  name:str  description:str  map difficulty  [level cap if AB+]

   8 * player slot
   victory  loss
   team count   [8 team numbers if count != 0]
   available heroes                  16 bytes RoE, 20 AB+
   AB+   placeholder count:u32        followed by that many hero IDs
   SoD   customization count          followed by that many rows
           hero ID   portrait   name:str   allowed players mask
   31 reserved bytes
```

A zero team count assigns each color its own team. A count of two
still takes **eight** team numbers. In a hero availability mask bit
`i % 8` of byte `i / 8` allows hero `i`. The hero ID is the key for
a customization row. Portrait FF means to use the default. These short
rows control identity and availability. The longer hero records after
the rumors control skills and equipment.

### Player slots

Read all eight slots, including inactive colors. The first two bytes
decide who may play the slot. Neither byte skips the rest of the slot.

```text
   human   computer   AI strategy:i8
     RoE     legal towns:u8
     AB      legal towns:u16
     SoD     custom towns flag   legal towns:u16
   random town
   ?main town
     AB+     generate hero   town type:i8
     all     town:pos
   random hero   hero ID
     if ID != FF     portrait   name:str
   AB+   placeholder count   named hero count:u32
         named hero count * [hero ID   name:str]
```

With no main town, hero ID FF and no named heroes a slot occupies
8 bytes in RoE, 14 in AB and 15 in SoD. A main town adds 3, 5 or 5
bytes respectively. RoE assumes a starting hero when it has a main
town. The AB+ placeholder count has no inline list of its own.

The editor uses the custom towns flag. The game skips it and consults
the mask. The game's `read_hero_id` maps FF to no hero. For RoE it also
translates 80 and 81 hex to
[Catherine and the end of the hero list](../../include/Game/heroid.h).
The SoD customization portrait above bypasses this conversion.

### Victory and loss

Both records begin with a type byte. FF ends that record immediately.
Every other victory type takes two more bytes before its payload,
`allow normal victory` and `applies to computer`. Loss has no such flags.

```text
   victory type (decimal)             payload in a map
    0  acquire artifact               artifact:item
    1  gather creatures               creature:item  amount:i32
    2  gather resource                resource       amount:i32
    3  upgrade town                   town:pos  hall level  fort level
    4  build Grail structure          town:pos (FF FF FF for any)
    5  defeat hero                    hero:pos
    6  capture town                   town:pos
    7  defeat monster                 stack:pos
    8  flag all dwellings             -
    9  flag all mines                 -
   10  transport artifact             artifact:u8    town:pos
   11  defeat all monsters            -
   12  survive                        days:i32

   loss type
    0  lose town                      town:pos
    1  lose hero                      hero:pos
    2  time expires                   days:u16

   item = one byte in RoE, two bytes in AB+
```

The game replaces `allow normal victory` for types 0, 4, 5 and 10. Type 5
always allows it. The others allow it unless one player is alone on the
map or the map is on a list of campaign scenarios in
`game::ValidateVictoryLossConditions`. The editor writes a fixed value for
these four and offers no choice.

A position is the square on which a hero enters the object. The anchor of
a placed town lies two squares to its right, that of a placed hero one. A
hero who starts in a town stands on the entrance of the town.

```text
     town             hero           hero who starts in a town
   . . . . .          . . .              . . . . .
   . . . . .          . E @              . . . . .
   . . E . @                             . . E h @

   E  position in the condition    @  anchor    h  hero's square before
                                                   the game moves him
```

Type 10 keeps its one-byte artifact even in SoD. For example,
`0A 01 00 07 12 0C 00` allows normal victory, exempts the computer
from this goal and asks for artifact 7 at (18, 12, 0). The next byte
is the loss type. [Condition types](../../include/Game/conditiontype.h)
11 and 12 go beyond the editor's list. The game also substitutes goals
in specific campaign scenarios after reading the stored victory.

### Intermediate editor headers

The [map editor](../../src/Editor/GameMapHeader.cpp) has more version
thresholds than the game. For a header between releases, follow each
field's test. For instance, in version 20 the creature victory takes a
short ID but the artifact victory still takes a byte.

```text
   since   change to the editor's header reader
       8   town masks, random town flag, available heroes
       9   main town and coordinates, drop legacy byte after slots
      10   playable flag
      13   random hero flag, hero ID and optional portrait and name
      16   wider town and hero masks
      17   main town generation and type, placeholder counts and IDs
      18   per-player named heroes
      20   hero level cap, two-byte creature victory ID
      21   two-byte artifact victory ID
      25   customization list
      26   custom towns flag and per-customization player mask
```

These are reader branches. The Complete game accepts just the three
versions listed at the top.

## Before the terrain

```text
   bytes                    RoE     AB    SoD     a set bit means
   artifact mask              0     17     18     disabled
   spell mask                 0      0      9     disabled
   secondary skill mask       0      0      4     disabled

   rumor count:i32
   repeat count * [editor name:str   text:str]

   SoD only, once for each of the 156 hero IDs in order
      ?hero defaults
         ?experience       points:i32
         ?skills           count:u32   count * [skill   level]
         ?artifacts        19 * artifact:i16
                           backpack count:i16   count * artifact:i16
         ?biography        text:str
         sex:i8            always present within a present record
         ?spells           mask[9]
         ?primary skills   attack   defense   power   knowledge
```

If all heroes use defaults this last block still costs 156 zero bytes.
One present hero with no optional fields adds seven bytes after its
presence flag, six flags and sex. FF leaves the default sex in place.
`game::readMapHeroSetups` restores the catapult slot after reading the
inventory. Compare the [placed hero](objects.md#heroes-and-prisons),
which can also have an army, owner and patrol radius.

In a generated SoD map the rumor count and the 156 presence flags
are all zero. The [generator](../../src/Editor/rmg.cpp) emits 156
zero bytes in `write_header` and another four in `save`. The loader
consumes the same 160 bytes as four followed by 156.

## Terrain

[NewfullMap::readMapLayer](../../src/Game/mapcell.cpp) starts at (0,0)
and advances x first. There are no row lengths or separators.

```text
   offset of tile (x,y,z) = terrain start + 7 * ((z*side + y)*side + x)

   +0       +1      +2      +3      +4     +5      +6
   | ground | frame | river | frame | road | frame | flags |
   +--------+-------+-------+-------+------+-------+-------+
                                                bit 7 .. 0
                                                - C v h V H y x
                                                  | |_| |_| |_|
                                                  | road | ground
                                                  |     river
                                                  coastal anchor
```

Bits 0/1, 2/3 and 4/5 flip ground, river and road horizontally and
vertically in that order. Bit 6 marks an anchor on land. On water the
game also recognizes shore from a ground frame below 20. Rock starts
blocked. For a 36 by 36 two-level map, skip 18144 bytes from terrain
start to reach the template count.

## Templates and placement

[The editor's object type](../../src/Editor/objecttype.cpp) stores four
masks. The game skips the two terrain masks and gets the object's size,
placement and shadow from the [MSK](images.md#msk) matching its image.

```text
   template count:i32
   repeat for each template
      DEF name:str
      +0    passable[6]       +6    trigger[6]
      +12   terrain[2]        +14   recommended terrain[2]
      +16   class:i32         +20   subtype:i32
      +24   slot category     +25   underlay
      +26   reserved[16]      +42   end (offsets from end of name)

   placed count:i32
   repeat for each placed object
      anchor:pos   template index:u32   reserved[5]
      payload selected by the template's class
```

The template holds the shared information. Ten copies of a mine
can share one image and subtype yet carry ten different owners. The
game narrows the template index to 16 bits. There is no payload size
to skip. Resolve the [object class](objects.md) before reading another
anchor. An editor town with a visiting hero produces two records.

## Timed events and end of map

```text
   count:i32
   repeat count times
      editor name:str  message:str
      7 * resource change:i32
      player mask   [human if SoD]   computer
      first day:u16   interval:u16   reserved[16]

   editor      124 zero bytes
   generator   end of stream after its zero event count
```

Resource order is wood, mercury, ore, sulfur, crystal, gems, gold.
Earlier versions assume the event applies to humans. The game adds one
to the stored day, so 0 and interval 7 give days 1, 8, 15 and so on.
A town event adds [buildings and creatures](objects.md#towns) to this
record. The map reader ends after the events. Compare the last writes in
[the editor](../../src/Editor/GameMap.cpp) and
[the generator](../../src/Editor/rmg.cpp) before treating a missing
trailer as truncation.

## Translations

This port reads one more section, after the trailer in the same gzip stream. It
names the map's own language and holds its texts in others. The original game
and editor stop before it, and the editor's next save leaves it out.

```text
   end of the map's data
   catalog       UTF-8 text, one line for each translation
   size:u32      of the catalog
   check:u32     CRC-32 of the catalog
   version:u32   1
   "H3MTEXTS"    the last eight bytes of the stream
```

The catalog's lines, the code of each text and how the game chooses among several
translations are in [the texts of maps](../map-texts.md).
