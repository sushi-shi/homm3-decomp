# Saved players, towns and heroes

[Format index](README.md) | [Save order](saves.md) | [Object pools](save-world.md#object-pools)

For the port's current names and byte counts see [UTF-8 saves](saves.md#utf-8-saves).
The following layouts describe the original releases.

These records immediately follow the obelisk table. Only towns have a
count in front of them. Hero **slots** include heroes who are not on
the map. All thresholds below are save revisions.

```text
   players[8] -> town count:u8 -> towns[count] -> heroes[128 or 156]
                                                       |
   calendar  <--- player masks and allocation <---------+
```

A bare field is one byte. `army` and `point` use the
[saved layouts](save-world.md). Fixed character arrays include any
unused bytes. A variable string occupies its length field plus the text.

## Players

[The `playerData` reader](../../src/Game/game.cpp) walks the
[fields](../../include/Game/game.h) individually. Offsets start at the
player's color.

```text
     0   color                  1   active hero count
     2   current hero           3   hero IDs[8]
    11   tavern offers[2]      13   starting hero count
    14   personality:i32       18   extra puzzle pieces
    19   puzzle guess:point    23   elimination countdown
    24   town count            25   current town
    26   town IDs[72]          98   resources[7] as i32
   126   garden visits:u32    130   magic spring visits:u32
   134   skeleton visits:u32  138   lean-to visits:u32
   142   placement help
   143   offered combinations[2]   from revision 37
```

The last ordinary byte is at **offset 142**. A record occupies 143
bytes through 36, then 145 bytes. The two bytes pack
[12 combination offers](../../include/Game/artifact.h). For example,
in revision 42 the town count sits at offset 8 * 145 = 1160 from
the first player. There is no alignment gap between players.

## Towns

[The town reader](../../src/Game/town.cpp) consumes a fixed prefix, a
name and a fixed suffix. Its [population arrays](../../include/Game/town.h)
have 14 slots, seven basic and seven upgraded.

```text
   prefix       70 bytes
      ID   owner   built this turn   threatening heroes   town type
      x   y   z   boat x   boat y
      army[56]
      garrison hero   visiting hero   guild level   grouped formation

   name         before 25    characters[13]
                from 25      length:u16   characters[length]

   suffix       310 bytes
       28    14 * population:i16
       56    14 * growth bonus:i32
        5    spells available per level
       24    population, built and legal masks (8 bytes each)
      120    5 * 6 * spell ID:i32
       70    disabled spell buffer
        1    pond and Mana Vortex
        4    summoning creature:i32
        2    summoning population:i16
```

Thus a town occupies 393 bytes in an early save or 382 plus the name
length from revision 25. A town named `Hill` takes 386 bytes in 42.

```text
   disabled spell buffer
    0       1         ...         8         9                69
   | 0..7 | 8..15 |   ...   | 64..69, - - |     unused        |
   +------+-------+---------+-------------+-------------------+
        70 bits in the first 9 bytes          61 more bytes

   pond and Mana Vortex byte     bits 7  6 5 4  3 2 1  0
                                      -  R R R  N N N  V
   R resource    N amount    V vortex full
```

The writer clears the whole 70-byte buffer before packing the spell
bits. Skipping just nine bytes here moves the pond field 61 bytes
early. The hero spell arrays below use a third representation.

## Heroes

[hero::save and hero::load](../../src/Game/hero.cpp) use 128 records
before 25 and 156 thereafter. The same records appear in the newer
[campaign pools](saves.md#campaign-state). Start each hero with the
20-byte [covered cell](save-world.md#object-pools).

```text
   revision 25 and later, directly after the covered cell
       sex:i8    custom biography flag    length:u32    text[length]
```

The flag describes how to interpret the biography. The length field
is present even with the flag clear. Use the first byte after the text
as offset zero below. Before revision 25, offset zero is the first
byte after the covered cell.

```text
     0    owner   patrol radius   morale   luck   backpack count
     5    disguise   flight   water walk   Dimension Door casts   identify
    10    hero ID   class   portrait   patrol x   patrol y
    15    facing   formation   level seed   last Wisdom
    19    target x:i32   target y:i32   target z:i16
    29    last magic school level:i16
    31    max movement:i32   remaining movement:i32
    39    experience:i32   secondary skill count:i32
    47    mana:i16   level:i16   target distance:u16
    53    15 * flags:u32
   113    army[56]
   169    name[13]
   182    secondary levels[28]   secondary order[28]
   238    primary skills[4]
   242    in spell book[70]      available spells[70]
   382    equipped items         18 slots through 30, then 19
   ...    backpack               64 slots, regardless of count
   ...    locked slot counts[15] from 32
   ...    sleeping               one byte
   ...    town specials[6]       48 bits
```

The 15 flag words track the training grounds, defense tower, garden
of revelation, mercenary camp, school of magic power, tree of knowledge,
library, arena, magic school, war school, university, three shrines and
the hero's own flags, in order. Each spell list takes a byte per spell.
Each [item](../../include/Game/hero.h) takes two signed 32-bit values,
the artifact and the spell carried by a scroll. Empty slots still take
eight bytes. The extra equipment slot is the fifth miscellaneous slot.

```text
   revision    covered   sex, flag, length   common   equipment
   16..18        20              0             382       144
   25..30        20              6             382       144
   31            20              6             382       152
   32..42        20              6             382       152

               backpack       locked        final    total before text
   16..18       512              0               7      1065
   25..30       512              0               7      1071
   31           512              0               7      1079
   32..42       512             15               7      1094
```

Add the actual biography byte length to the indicated total. For
example, in revision 42 a five-byte biography puts the next record
1099 bytes after this one. After the last regular hero, continue with
[hero allocation and the calendar](saves.md#after-the-heroes).
