# Placed objects in a scenario

[Format index](README.md) | [Map stream](maps.md#templates-and-placement) | [Saved world](save-world.md)

[Short records](#short-records) / [Dwellings](#random-dwellings) /
[Monsters](#monsters) / [Heroes](#heroes-and-prisons) / [Towns](#towns) /
[Boxes and events](#pandoras-boxes-and-events) / [Quests](#seers-huts-and-quest-guards)

The class number belongs to the **template**. Every placement starts
with a 12-byte prefix. The next 12-byte prefix is only as far away as
this object's payload requires.

```text
   x y z   index:u32   pad[5]   payload                 next x y z ...
              |                     ^
              v                     |
   template[index] -> base class ---+  choose reader
                   -> subtype ------+  choose variant
```

[Object IDs](../../include/Game/adventureobjecttype.h) run from 0 to
231. [The class table](../../src/Game/objnames.cpp) makes the following
substitutions before [readObject](../../src/Game/mapcell.cpp) chooses a
reader. All numbers in the tables are decimal.

```text
   stored      165..189  190  191..205  219  220  221  223  230
   base        114..138  143  147..161   33   53   99   21   46
```

After substitution, any class absent from the lists below consumes
**zero** extra bytes. That includes boats (8), whose state comes from
the template and location. A class outside the table is unknown.

## Shared layouts

A bare field is one byte. `pad[n]` consumes n bytes. `?name` reads a
presence byte and, if set, the indicated body. `str` is a four-byte
length and that many bytes. Read the [map version](maps.md) first.

```text
   item        1 byte in RoE, 2 in AB and SoD (AB+)
   stack       creature:item   quantity:i16
   army        7 * stack, even for empty slots
   resources   7 * i32 in wood, mercury, ore, sulfur, crystal, gems,
               gold order
   primary     attack   defense   power   knowledge
   ownership   owner:i8   pad[3]
   treasure    message:str   ?guards(army)   pad[4]
```

A seven-slot army is 21 bytes in RoE and 28 in AB+. The game reads the
quantity through a signed short, so 00 80 becomes -32768. A list of
rewards can use a count and just the stacks it gives. A treasure with
an empty message and no guards still takes 9 bytes, plus the outer flag
where the treasure itself is optional.

## Short records

```text
   class       object                       bytes after the prefix
   5, 65..69   artifact, random artifact    ?treasure
   93          scroll                       ?treasure  spell  pad[3]
   76, 79      random or fixed resource     ?treasure  amount:i32  pad[4]
   17, 20      dwellings                    ownership
   42, 87      lighthouse, shipyard         ownership
   53          mine, subtype other than 7   ownership
   53          abandoned mine, subtype 7    resource mask  pad[3]
   36          Grail                        radius   pad[3]
   88..90      shrine                       spell    pad[3]
   59, 91      ocean bottle, sign           text:str   pad[4]
   81          scholar                      kind:i8  value  pad[6]
   113         witch hut                    AB+ only, allowed skills[4]
   33          garrison                     ownership  army
                                            [removable if AB+]  pad[8]
   214         hero placeholder             owner  hero  [rank if hero=FF]
```

For example, a scroll with no message or guards has five payload
bytes. A mine always has four. On a stored class 220 with subtype 7,
the low byte gives the possible resources from which the game draws
one. Treating that byte as an owner would put the mine in the wrong
hands. A scholar uses kind 0 for primary skill, 1 for secondary skill
and 2 for spell. The random case draws a reward at load time.

## Random dwellings

```text
   216   ownership   faction source   min level  max level
   217   ownership   faction source
   218   ownership                    min level  max level

   faction source
      linked town ID:i32
          0       read allowed factions:u16
          other   use the town with this ID, no mask follows
```

Class 217 fixes the level through the template subtype. Class 218
fixes the faction there. The game resolves town links after loading
the other objects, so the referenced town can appear later in the file.

## Monsters

Classes 54, 71 through 75 and 162 through 164 share this layout.

```text
   AB+   identifier:u32
   all   quantity:i16   disposition
         ?reward(message:str  resources  artifact:item)
         never flee    do not grow    pad[2]
```

The [monster reader](../../src/Game/mapcell.cpp) retains only the low
twelve bits of the quantity. The identifier lets a quest refer to the
stack. A victory condition can refer to the same stack by its position.
The reward here
does not contain a second army. The monster itself is the guard.

## Heroes and prisons

Classes 34, 62 and 70 use the same reader. See
[readHeroData](../../src/Game/mapcell.cpp), the
[editor writer](../../src/Editor/Hero.cpp) and
[spell and patrol sentinels](../../include/Game/mapformat.h).

```text
   AB+   identifier:u32
   all   owner:i8   hero ID   ?name(str)
   RoE, AB     experience:i32
   SoD         ?experience(i32)
   all   ?portrait(u8)
         ?secondary(count:i32   count * [skill  level])
         ?troops(army)
         grouped formation
         ?artifacts
            equipped slots * item
            backpack count:i16   count * item
         patrol radius:i8
   AB+   ?biography(str)   sex:i8
   AB    starting spell:i8
   SoD   ?spells(mask[9])   ?primary skills(primary)
   all   pad[16]

                  RoE          AB          SoD
   equipped       18 * 1       18 * 2      19 * 2 bytes
   starting       absent       one byte    flag and optional mask
   spell field
```

FF disables patrol. In the sex field it leaves the default unchanged.
The backpack count takes two bytes on disk even though the game keeps
a byte-sized count. SoD adds the fifth miscellaneous slot.

```text
   AB spell byte       FE       FF       07
   result              default  none     just spell 7

   SoD spell flag      00       01       01
   next nine bytes     absent   all 00   80 00 00 00 00 00 00 00 00
```

In particular, an empty explicit mask clears every spell. See the
[version comparison](../versions.md) for the earlier reader's handling
of AB heroes. A hero in a prison still has an owner byte. A placeholder
(214) has the much shorter record above.

## Towns

Random towns (77) and towns (98) share these fields. A town's
identifier can bind a dwelling to it. Its template subtype and the
player used for random alignment serve different purposes.

```text
   AB+    identifier:u32
   all    owner   ?name(str)   ?garrison(army)   grouped formation
          custom buildings flag
             0   has fort
             1   built[6]   disabled[6]
   AB+    fixed spells[9]
   all    disabled spells[9]
          event count:i32
          repeat event count times
              timed event (including its 16 reserved bytes)
              buildings to add[6]   7 * growth bonus:u16   pad[4]
   SoD    alignment player:i8
   all    pad[3]
```

In the custom branch the first building mask replaces the single
fort byte. The two spell masks have opposite meanings. Each local
event adds 24 bytes after a [map timed event](maps.md#timed-events-and-end-of-map).
Its town is implicit in this nesting. A visitor appears as a separate
placed hero immediately after the town when the editor writes the map.

## Pandora's boxes and events

Class 6 is the box. Class 26 adds trigger rules to the end of the same
reward. These are objects a hero steps on. Calendar events belong to
the map or town event lists.

```text
   ?treasure
   experience:i32   mana:i32   morale:i8   luck:i8
   resources   primary
   secondary count   count * [skill   level]
   artifact count    count * item
   spell count       count * spell
   stack count       count * stack          at most 7
   pad[8]

   class 26 only
   player mask   allow computer   remove after visit   pad[4]
```

All four counts take one byte each. A box with no treasure, no bonuses
and four empty lists still takes 55 bytes. The event form takes 62.

## Seer's huts and quest guards

[The quest definitions](../../src/Game/seerhut.cpp) use separate
[requirement](../../include/Game/questtype.h) and
[reward](../../include/Game/seerrewardtype.h) tags. The same number
has different meanings at the two positions.

```text
   215  quest guard     quest
    83  Seer's hut      RoE   required artifact:i8 (FF for none)
                       AB+   quest
                       all   reward   pad[2]

   quest = tag:u8    if nonzero, read requirement, then
           deadline:i32   proposal:str   progress:str   completion:str

   tag   requirement
    0    no quest, end immediately
    1    required level:u32
    2    primary
    3    target hero identifier:u32
    4    target monster identifier:u32
    5    count   count * artifact:i16
    6    count   count * [creature:u16   quantity:u16]
    7    resources
    8    hero ID
    9    player color

   reward = tag:u8   followed by the corresponding fields
   tag   reward
    0    none
    1    experience:i32
    2    mana:i32
    3    morale:i8
    4    luck:i8
    5    resource   amount:i32
    6    primary skill   increase
    7    secondary skill   mastery
    8    artifact:item
    9    spell
   10    stack
```

A deadline of -1 is none. The editor stores `(month - 1) * 28 +
(week - 1) * 7 + (day - 1)`, and the game compares the number with a turn
that starts at 1. The number is therefore the last day on which the quest
can be done, [one day before](../bugs.md#heroes-and-the-adventure-map) the
one in the editor.

The creature requirement reads unsigned 16-bit quantities. A creature
reward also reads an unsigned word, then assigns it to the signed
16-bit quantity in [TCreatureStack](../../include/Game/seerhut.h).

A hut still has a reward tag after an empty quest. In AB and SoD,
`00 00 00 00` consumes the empty quest, empty reward and two reserved
bytes. An empty quest guard consumes just the first byte. A
[saved quest](save-world.md) adds state such as the chosen text
variant so it can resume the same conversation.
