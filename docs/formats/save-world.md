# Saved world, local state and object pools

[Format index](README.md) | [Save order](saves.md) | [Players, towns and heroes](save-heroes.md)

Start here after the black markets in a [saved game](saves.md#from-the-header-to-the-world).
Use the save revision for all thresholds. Bare fields take a byte.
`str16` and `str32` start with two- and four-byte lengths respectively.
`pos` below means three individual bytes. A packed point takes four.

## The saved map

[NewfullMap::Load](../../src/Game/mapcell.cpp) reads the surface and
then the underground if present. Each level contains side * side cells,
x increasing first. The cell count comes from the header.

```text
   offset   one cell
       0    ground, frame, river, frame, road, frame
       6    cell flags:u16
       8    class:u16
      10    subtype:i16                (objectIndex)
      12    selected placement:i16     (object_type_index)
      14    extra information:u32
      18    covering object count:i32
      22    count * [object index:u16  YX:u8  height:i8]

   YX        high nibble = cells up, low nibble = cells left
   origin    bottom right of the object's footprint
```

A cell with two covering objects takes 30 bytes. A value of 12 hex
in the YX byte puts the cell one row above and two columns left of the
anchor. The drawing list is ordered from lowest to highest. A cell can
hold a trigger and still have several objects drawn over it.
The selected placement and each covering index address the object list.
The selected field is signed, so slot 32768 becomes negative. The
covering list can represent slots through 65535. Each object in turn
has a separate unsigned index into the template list.

```text
   cell flags    bits 0..5   ground, river, road flips as in H3M
                       6     passable       7    animated
                       8     blocked        9    coast
                      10     unused        11    AI boat site
                      12     trigger    13..15   unused
```

On an [H3M tile](maps.md#terrain), bit 6 served as the coastal anchor
flag. Using that interpretation here would mistake passable tiles for
coast. [ExtraInfoUnion](../../include/Game/mapcell.h) gives the meaning
of the next state word for each class. For example, a monster has this
layout, from low to high bits.

```text
   bits      0..11   12..16    17    18    19..26    27..30    31
   now       count   temper    stay  fixed index     fraction  custom
   pre-25    count   temper    stay  fixed index.............  custom
```

Stay prevents flight, fixed prevents growth. The four fraction bits
hold sixteenths of a creature. Before 25 all twelve bits from 19 to
30 belonged to the index. `convert_extra_info` copies it into an
eight-bit field and clears the fraction, losing the top four bits.
It also converts artifacts, skeletons, pyramids, treasure chests,
wagons and warriors' tombs.

### Templates and objects

```text
   template count:i32
   each template
      image name:str16    width    height
      placement[6]   passable[6]   shadow[6]   trigger[6]
      class:u16   subtype:i32   underlay

   object count:i32
   each object
      anchor:pos   template index:u16
```

A template has 33 bytes after its name. It stores all four
[footprint masks](images.md#msk). Each object has just five bytes.
Its class can be resolved through the template. The state that would
follow an [H3M placement](objects.md) now lives in cells and lists.

## Custom lists

The order below is significant. The first five counts take **two**
bytes each. Guard lists are absent before revision 25. Both event
counts take **four** bytes.

```text
   count:i16   boxes (also used by adventure events)
   count:i16   treasures
   count:i16   custom monsters
   count:i16   Seer's huts
   count:u16   quest guards, from 25 only
   count:i32   global timed events
   count:i32   town timed events
```

The [saved army](../../src/Game/armygrp.cpp) occupies 56 bytes. It
keeps all seven IDs together and all seven counts together.

```text
   saved army    id0  id1  id2  id3  id4  id5  id6     7 * i32
                 qty0 qty1 qty2 qty3 qty4 qty5 qty6    7 * i32

   treasure      message:str16   has guards   [saved army if set]
   monster       message:str16   7 * resource:i32   artifact:u8

   box           has treasure   [treasure if set]
                 experience:i32   mana:i32   morale:i8   luck:i8
                 7 * resource:i32   4 primary bonuses
                 count   count * [secondary skill   level]
                 count   count * artifact:u8
                 count   count * spell:u8
                 count   count * [creature   quantity:i16]
```

The last creature ID takes one byte before 25 and two thereafter.
A box still uses **one** byte per artifact. The box and treasure have
no map padding. Resources always follow wood, mercury, ore, sulfur,
crystal, gems, gold.

### Quests and rewards

[The save reader](../../src/Game/seerhut.cpp) preserves visits and
resolved targets. Compare [the scenario records](objects.md#seers-huts-and-quest-guards).

```text
   hut before 28   required artifact:i32   reward[12]
                   done   completed by   visits   given   variant   name
   hut from 28     quest   reward[12]   completed by   visits   name
   guard           quest   visits

   quest           tag:u8
                   if tag != 0
                      requirement (below)
                      is hut   text variant   deadline:i32
                      proposal:str32   progress:str32   completion:str32

   tag             requirement
    0              none, skip the entire conditional part
    1              level:u16
    2              primary levels[4]
    3              hero:i16  [satisfied players mask in 30 and 36+]
    4              packed point[4]   creature:i16   defeated by:i8
    5              count   count * artifact:i16
    6              count   count * [creature:u16   amount:u32]
    7              7 * resource:i32
    8              hero:i16
    9              player
```

The defeat-hero mask disappeared in 31 and returned in 36. A test
for "30 or later" alone consumes the first common byte as a mask for
five revisions. The older hut always takes 22 bytes, including the
required artifact even if the quest was completed.

The [reward](../../include/Game/seerhut.h) is a four-byte tag followed
by an eight-byte union. It occupies 12 bytes even for no reward. The
tag numbers match the [map reward table](objects.md#seers-huts-and-quest-guards).
Use only the selected alternative. A resource reward has two full
words, type and amount. A creature reward has the type in the first
word and the troop count in the low 16 bits of the second.

### Timed events

```text
   common     message:str16   7 * resource change:i32   player mask
              [human from 42]   computer   first day:u16   interval:u16
   town only  town number   building mask[8]   7 * growth bonus:u16
```

The editor name and reserved tail are gone. The first day is already
in game numbering. Earlier revisions assume humans participate.
Town records now form a separate list, so each needs a town number.

## Object pools

[game::Load](../../src/Game/game.cpp) continues with these lists. Each
count is immediately followed by its records. Only the obelisk table
has a fixed number of entries independent of the count.

```text
   count   list         one entry
   byte    signs        text:str16   has text
   byte    mines        owner   type   abandoned   guards   trigger:pos
   i16     dwellings    owner   class   subtype   creatures[4]
                        4 * population:i16   pos   army[56]   town ID
   byte    garrisons    owner   army[56]   pos   [removable from 28]
   byte    boats        allocated   ID   type   facing   owner
                        occupying hero:u16   occupied   covered cell[20]
   byte    obelisks     always 48 visit bytes in total
```

Mine guards are two bytes, type and quantity, before revision 25.
Thereafter they use the saved army. A mine therefore grows from 8 to
62 bytes. Lighthouses share the mine pool. A dwelling takes 75 bytes,
a garrison 60 or 61 and a boat 28. The removable flag defaults to
true in older garrisons.

The [covered cell](../../src/Game/hero.cpp) lets a boat or hero restore
what was underneath when it moves away.

```text
   +0    map x:i16   y:i16   z:i16
   +6    valid
   +7    packed location[4]
   +11   covered class:i32
   +15   was trigger
   +16   extra information:u32
   +20   end
```

The [packed location](../../include/Game/struct.h) is two little-endian
words. The coordinates are signed. The unused bits can change when a game
is loaded and saved again, even if the hero stays put.

```text
   word    15..14    13..10    9..0
   +7      [   unused (6)   ] [ x (10) ]
   +9      [unused] [ z (4) ] [ y (10) ]
```

Continue with the [player, town and hero records](save-heroes.md).
The following travel lists come much later, after the
[calendar and extra tile data](saves.md#after-the-heroes).

## Travel and banks

The [point](../../include/Game/struct.h) occupies two little-endian
16-bit words. Its signed fields cross a storage boundary. Sign-extend
each field after extracting it.

```text
                 15    14 13      10 9                  0
   first word    [       unused    ][ x, signed 10 bits ]
   second word   [unused][ z, 4    ][ y, signed 10 bits ]

   x=5, y=7, z=1   ->   words 0005 0407   ->   05 00 07 04
```

Read a short count before each list. The [game](../../include/Game/game.h)
keeps 3 lists per monolith group before 32 and 8 from 32.

```text
   two-way monoliths    one point list per color
   one-way exits        one point list per color
   whirlpools           points
   underground gates    points
   gate exits           indices:i32 into the gate list
   universities         records of 4 * secondary skill:i32
   creature banks       records as below

   one bank
      guards[56]   7 * resource:i32   reward creature:i32   quantity
      artifact count:i16   count * artifact:i32
```

A gate's exit is an index, even though it takes the same four bytes
as a point. A [bank](../../include/Game/creature_bank_types.h) takes
91 bytes before any reward artifacts. Next come the
[recorded events](replay.md).
