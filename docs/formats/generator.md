# Object tables and random map inputs

[Format index](README.md) | [Text readers](text.md) | [Output map](maps.md)

The [generator](../../src/Editor/rmg.cpp) uses three kinds of data.
An object template describes what can be placed. An obstacle rule
scores a proposed position. A zone template describes the whole map.

```text
   OBJECTS.TXT ----> picture + footprint --+--> placed objects
   RAND_TRN.TXT ---> obstacle rules -------+          |
   RMG.TXT --------> zones and connections -----------+--> H3M
```

## OBJECTS.TXT, HEROES.TXT and OBJTMPLT.TXT

The [object type reader](../../src/Editor/objecttype.cpp) takes a text
row for the count, then reads that many rows. Fields within one row
are separated by whitespace. Each mask is one string of binary digits.
Use all the digits, including leading zeroes.

```text
   row 0     decimal count N
   row 1..N  image  pass  trigger  allowed  preferred  type  sub  slot  under
              DEF    48     48        9         9      int   int  int   int
```

The [palette](../../src/Editor/ObjectTypeTable.cpp) and
[game](../../src/Game/mapcell.cpp) use OBJECTS. The
[hero editor](../../src/Editor/Hero.cpp) expects one HEROES row per
hero class and one for the random hero. When [saving a map](../../src/Editor/GameMap.cpp),
the editor starts the template list with OBJTMPLT before adding
templates used by objects on the map.

Read the passability and trigger digits from the anchor at the lower
right, going left and then up. The first digit is bit 47. The last is
bit 0. In the corresponding [binary masks](images.md#msk), bit 0 is
the low bit of the first byte.

```text
   digit position in the text, starting at zero

     47 46 45 44 43 42 41 40     first digit ----+
     39 38 37 36 35 34 33 32                     |
     31 30 29 28 27 26 25 24                     |
     23 22 21 20 19 18 17 16                     |
     15 14 13 12 11 10  9  8                     |
      7  6  5  4  3  2  1  0  <------------------+

   allowed and preferred, from the leftmost digit

      8      7     6             5      4      3     2      1     0
      water  lava  subterranean  rough  swamp  snow  grass  sand  dirt
```

The image name selects a matching MSK, falling back to `default.msk`.
Its placement mask makes cells outside the picture passable. Only
impassable cells can retain a trigger. The first remaining trigger in
text order gives the trigger location. Neither terrain mask includes
rock. For example, `000000101` selects grass and dirt.

Type and subtype identify the object. [Slot](../../include/Editor/objecttype.h)
is 0 generic, 1 town, 2 monster, 3 hero, 4 artifact or 5 treasure.
A nonzero final value marks an underlay. In a
[map template](maps.md#templates-and-placement) these last two values
occupy one byte each.

## RAND_TRN.TXT

The [spreadsheet](text.md) starts with three heading rows. Count
rules from row 3 up to the first empty or space-prefixed cell in
column 0, or the end of the sheet. Call this count N. Rule i occupies
row `3 + i`. The two grids to the right each have N columns.

```text
   col     0     1..2  3     4    5  6        7..15
           label   .   type  sub  .  terrain  ground scores, dirt to water

           16                  16+N                 16+2*N
           | adjacent scores   | blocked scores     |
           | 0 1 ... N-1       | 0 1 ... N-1        |

   N = 3      beside rule      on top of rule
   rule       0    1    2      0    1    2
   column    16   17   18     19   20   21
```

The generator looks up a prototype by base type, subtype and the
first recommended terrain in numeric order. The last matching row wins.
For the grass-and-dirt example above it looks up dirt. A prototype
without a recommended terrain gets no rule. Adding a rule moves the
start of the second grid on **every** row.

The scorer adds the scores for the distinct terrains under the blocked
part of the proposed obstacle. Rock gets the [invalid score](../../include/Editor/rmg.h)
of -5000. A sum below -1000 returns early. Without a positive ground
score the next test returns -1. Only positive final scores enter the
draw.

There is a catch when reading the second grid. The game loads both,
but overwrites the blocked mark with the adjacent mark. Even an object
under a blocked cell contributes as a neighbor. Changing a blocked
score alone has no effect on that choice.

## RMG.TXT

Start at row 3. Columns 0..2 introduce a template. Subsequent rows
whose first cell is empty or starts with a space belong to the same
template. The zone and connection parts of a row are independent.
The game reads all the zones before resolving any connection.

```text
   col  0      1    2     3 ................ 75    76 ............. 84
   row  name   min  max   zone and its settings    connection
    3   Twin    1    4    10  human ...            10 30 ...
    4                     20  computer ...         20 30 ...
    5                     30  treasure ...
    6   Next    4    8    ...

          10 -------- 30 -------- 20
   after filtering, renumber in row order
           0 --------- 2 --------- 1
```

Size is `width * height * levels / 1296` in integer arithmetic.
An island map halves the result, with a minimum of 1. A two-level
72 by 72 map has size 8, or 4 with islands. Both limits are inclusive.

### Zone columns

The zone needs an ID in column 3 and fields through column 75.
A mark means a nonempty field whose first byte is not a space. A
digit zero marks a box too. Counts and limits are decimal integers.

```text
    3        zone ID, as used in connections
    4..7     marks for human, computer, treasure, junction
    8        relative size
    9..12    minimum humans, maximum humans, minimum total, maximum total
   13        player number, starting at 1
   14..17    player towns    basic count, castle count, two densities
   18..21    neutral towns   same order
   22        neutral towns match zone
   23..31    allowed towns, Castle through Conflux
   32..38    mine counts, wood through gold
   39..45    mine densities, same order
   46        use the town's native terrain
   47..54    allowed land, dirt through lava
   55        monster strength, first letter
   56        guards match zone
   57..66    allowed guards, neutral then Castle through Conflux
   67..69    treasure band 1    minimum, maximum, density
   70..72    treasure band 2    minimum, maximum, density
   73..75    treasure band 3    minimum, maximum, density
```

The last marked kind wins. If no kind is marked, the zone holds
treasure. Subtract one from the player number to get the internal
slot. With no towns marked, the town picker returns neutral. With no
land marked, the reader enables dirt. Native terrain can override the
list. Underground,
the generator turns every chosen terrain except lava into subterranean.

Strength uses N for none, W for weak, A for average and S for strong,
ignoring case. Other values give average. For a Restoration of Erathia
map the loader removes Conflux from the towns. It clears the same
index in the guard list, which starts with neutral. This accidentally
clears Fortress guards.

### Connection columns

```text
   76  first zone    77  second zone     78  value
   79  Wide mark (unguarded)             80  Border Guard mark
   81..84   minimum humans, maximum humans, minimum total, maximum total
```

A connection needs fields through column 84. Both endpoints must
survive the zone limits. Keep both zone numbers explicit. A second
number containing only spaces can be read as zero because the space
test mistakenly checks column 76 again.

For both zones and connections, total players includes the computer
players. A surviving connection works both ways. A template needs
enough human starts for the humans and enough human plus computer
starts for everyone. Only then does the generator replace the zone IDs
with consecutive numbers.
