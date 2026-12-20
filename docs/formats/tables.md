# Gameplay spreadsheets

[Format index](README.md) | [Tabs, quotes and line endings](text.md) | [Generator inputs](generator.md)

Row and column numbers start at zero and include headings. A range
includes both ends. Numbers are decimal text. Some tables use a **mark**
instead. In those cells the reader checks only the first byte. An empty
cell or a leading space means no. Even a literal `0` means yes.

```text
   resources   wood  mercury  ore  sulfur  crystal  gems  gold
   towns       Castle  Rampart  Tower  Inferno  Necropolis
               Dungeon  Stronghold  Fortress  Conflux
   mastery     none  basic  advanced  expert
   primary     attack  defense  spell power  knowledge
```

## Creatures and animation

[CRTRAITS.TXT](../../src/Game/creaturetype.cpp) and
[CRANIM.TXT](../../src/Game/monframeinfo.cpp) use the
[same groups](../../include/Game/creaturetablerows.h). The two tables
advance the creature ID once per data row. Each gap takes three rows.

```text
   rows          IDs        group
     2..15         0..13    Castle
    19..32        14..27    Rampart
       ...                  first row = 2 + 17 * town
   121..134       98..111   Fortress
   138..143      112..117   four elementals, two golems
   147..160      118..131   Conflux
   164..176      132..144   expansion neutrals
   180..183      145..148   war machines
   184           149        arrow tower (CRTRAITS only)
```

For example, the first Conflux creature has ID 118. Reading row
`2 + 118` would land in the gap before Fortress.

| CRTRAITS columns | Meaning |
| --- | --- |
| 0, 1 | Singular and plural names |
| 2..8 | Resource costs in wood through gold order |
| 9, 10 | Fight value and AI value |
| 11, 12 | Growth and horde growth |
| 13..16 | Hit points, speed, attack, defense |
| 17..20 | Low and high damage, shots, spell casts |
| 21, 22 | Low and high wandering group size |
| 23 | Special ability text |

| CRANIM columns | Meaning |
| --- | --- |
| 0 | Fidget frequency x 9000 |
| 1, 2 | Walk cycle and attack start cycle, each x 500 |
| 3 | Flight span x 115 |
| 4..9 | Three missile offset pairs, x then y |
| 10..21 | Twelve arrow angles |
| 22 | Extra x offset for the troop count |
| 23 | Attack frames |

The animation loader truncates the first four scaled results to integers.
Angles in columns 10..21 are floats. Changing the ability description
in CRTRAITS leaves the creature flags in the C++ table alone.

## Creature banks

[CRBANKS.TXT](../../src/Game/creature_bank.cpp) has four consecutive
rows for each of eleven banks. The first row supplies the name for
all four levels. The game takes the creature IDs from `guard_types`
and `reward_types` in the loader. It skips the cells naming them.

```text
   row = 2 + 4 * bank + level     bank 0..10   level 0..3

   col    0     1   2     3     4   5          6  7   8  9  10 11  12
          name  .   odds  qty0  .   upgrade %  q1 .   q2 .  q3 .   .

         13..19     20          21   22        23     24     25
         resources  reward qty  .    treasure  minor  major  relic
```

Dots mark skipped cells. The last four cells count artifacts by class.
The initial length check accepts fewer rows than the loop uses. A full
table runs through row 45.

## Spells

[SPTRAITS.TXT](../../src/Game/spelldefs.cpp) follows the
[spell IDs](../../include/Game/spell_type.h). The first five rows
precede the data. Two more gaps separate the groups.

```text
   rows     5..14           18..77          81..91
   IDs      0..9            10..69          70..80
            adventure       combat          creature effects

   col      0  name                  11      power factor
            1  abbreviation          12..15  bonus by mastery
            2  level                 16..24  chance by town
         3..6  school marks          25..28  AI value by mastery
        7..10  mana by mastery       29..32  description by mastery
```

The school marks run earth, water, fire, air. More than one can be set.

## Heroes and skills

The [hero and class loaders](../../src/Game/herodefs.cpp) and
[specialty loader](../../src/Game/hero.cpp) start each table at row 2.
Use the hero, class or skill ID as the offset from there.

```text
   HOTRAITS.TXT   hero   0 name
                         1..2  .  4..5  .  7..8  .
                         min/max for each of three starting stacks

   HEROSPEC.TXT   hero   0 short    1 medium    2 long specialty text
   SSTRAITS.TXT   skill  0 name     1 basic     2 advanced    3 expert

   HCTRAITS.TXT   class  0 name     1 aggression (float)
                         2..5       starting primary skills
                         6..9       primary gain chances, early levels
                         10..13     second set of primary gain chances
                         14..41     secondary skill weights
                         42..50     chance of finding this class by town
```

HOTRAITS supplies the stack sizes. The starting creature types come
from the hero definitions. The class loader reads each group of four
primary values in the order at the top of this page.

## Movement and ballistics

[The hero code](../../src/Game/hero.cpp) reads three independent lists
side by side in MOVEMENT.TXT. Each starts at row 2.

```text
   row   col 1, land speed    col 3, sea mastery    col 5, bonus
     2         0                    none             Equestrian's Gloves
     3         1                    basic            Boots of Speed
     4         2                    advanced         Ocean Guidance
     5         3                    expert           Sea Captain's Hat
     6         4                                     Stables
     7         5                                     Lighthouse
    ...       ...
    22        20

   BALLIST.TXT     rows 2..5 in mastery order
   col 2..5        chance to hit main building, tower, drawbridge, wall
       6           shots
       7..9        chances for the three damage outcomes
```

## Artifacts

[ARTRAITS.TXT](../../src/Game/artifact.cpp) uses row `2 + artifact ID`.
Columns 0 and 1 give name and cost. The next 19 marks set the allowed
equipment slots. The fifth miscellaneous slot interrupts the descending
[slot numbers](../../include/Game/artifact.h).

```text
   column   2  3  4  5  6  7  8  9 10 11 12 13 14 15 16 17 18 19 20
   slot    17 16 15 14 13 18 12 11 10  9  8  7  6  5  4  3  2  1  0
                          ^^
                         misc 5

   column 21   R relic    J major    N minor    T treasure    S special
          22   description

   ARTSLOTS.TXT   row = slot number    column 0 = slot name
```

ARTSLOTS starts at row 0. To display the name for ARTRAITS column 7,
look up row 18. Combination recipes and the list of disabled artifacts
are in the loader. Assembling the recipe adds the component costs.

## Buildings and siege walls

[BUILDING.TXT](../../src/Game/town.cpp) uses columns 0..6 for resource
costs. Use town index `t` from 0 to 8. The middle block is shared.

```text
   first row      rows per group    purpose              last group
     4 + 11*t            9          town specials         92..100
   104                  17          common buildings     104..120
   125 + 16*t           14          dwellings            253..266

   WALLS.TXT
     3 + 20*t           18          wall sections        163..180
```

[WALLS.TXT](../../src/Game/cmbtmgr.cpp) holds the section name in
column 0 and hit points in column 1. The last section needs row 180,
even though the game's length check accepts a shorter sheet.
