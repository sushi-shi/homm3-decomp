# Names for the numbers in the ERA C++

A name goes where a reader would have to look something up to know what a
number means: which creature, which side, what a -1 stands for as an
argument. Where the line says it already, the number stays. These three
passes find the places. They read Clang's syntax tree of every unit, so they
know what a number is compared with, passed as, stored in or returned as.

They cover `src/Game/era*.cpp`, `include/Game/era*.h` and the lines that this
branch added to the engine's files. Names come from everything ERA code can
see: ERA's enums, the generated `era_choices.h` and the engine's headers.

Build with Clang first (`nix run .#cxx17`): the passes take the compiler's
arguments and the generated headers from `build/cxx17`. Then, in `nix develop`:

```sh
python3 era/names constants              # values with a name that are also written bare
python3 era/names constants 141 -1       # every name and every bare use of a value
python3 era/names enums                  # duplicate enums, look-alikes, members never used
python3 era/names enums BuildingEdit     # one enum: its members, their uses, what they meet
python3 era/names literals               # numbers where a name is due
python3 era/names literals --all         # and those where one may be, with the reasons of the others
python3 era/names literals --check       # fails while there are any
```

`--table FILE` writes the whole table of a pass and `--all` prints every row.
The facts of a unit are kept in `build/names/facts` until its sources change.

## What a number is

`literals` puts each number into one of these states. The first three are due:
look at the line, then write the name or a row of [kept.tsv](kept.tsv).

| State | Meaning |
| --- | --- |
| `typed` | A name exists: the declaration it meets has an enum for its type. |
| `named` | A name exists: members of an enum meet the same declaration elsewhere. |
| `unclear` | A -1 as an argument, for which there is no name yet. |
| `flow` | A name may exist: the value comes from or goes to such a declaration. |
| `kept` | A row of kept.tsv says why it stays although a name exists. |
| `plain` | Its place says what it is: a sign test, one more or less, a loop's start, pixels. |
| `amount` | Nothing that it meets has a name for it. |

What makes a place plain stands in `PLAIN` and `KINDS` of
[literals.py](literals.py). kept.tsv has the exceptions only.

These get a name:

```c++
item->flag = NO_PLAYER;                                  // -1
destination.Add(type, count, Era::NoSlot);               // -1: any place of the army
if (cell->objectIndex == CatalogShrineFourthLevel)       // 3
const int left = row.number(SheetRow::Left);             // 3
```

These stay numbers, and a name would only be longer:

```c++
for (int side = 0; side < 2; ++side)
return row < m_count ? row : -1;
int best = -1;
if (roundNow() >= 0)
FrameWindow(-1, -1, 640, 464)
```

Take the name from the first of these that has it:

1. The engine's enumerator or constant: `COMBAT_ATTACKER` for a side that is
   0, `eHeroNone` or `NO_PLAYER` for a -1, `armyGroup::ARMY_GROUP_SLOT_COUNT`
   for a 7.
2. What the rules name too comes from the generated `era_choices.h`:
   `C.shrine.fourthLevel` is `CatalogShrineFourthLevel`. A thing has one name
   in one place, so do not write such an enum by hand.
3. [era_none.h](../../include/Game/era_none.h) for a -1 that neither names:
   `NoSlot`, `NoRow`, `NotSet`.
4. An enum beside the code, for a kind that only this code knows. In a header
   only if two files need it. No enumerator that only spells out a 0 or a 1.

Two end points do not tell which things lie between them. Membership in a set
is asked by a function whose name says what the set is: `IsSiegeWeapon()` of
the engine where it has one, else a part of the domain, which one line in
`era/domains.py` gives to both languages: `Catalog::spellElemental(id)` is
`C.spells.elemental(id)`. What only C++ asks is an inline function in the
header of the thing, such as `scenery()` in era_sites.h.
Limits of a real order stay: a rank at least expert, a level, a day.

A yes or no is `true` or `false`, also where the engine keeps it in an `int`.

## What a new name does to the compiled code

A name for a number is the same constant, so Visual C++ 6.0 must write the
same code. [objects.py](objects.py) compares two builds:

```sh
python3 era/names/objects.py BEFORE AFTER          # each unit whose object differs, and where
python3 era/names/objects.py BEFORE AFTER --shift  # and whether only the compiler's numbering differs
```

BEFORE and AFTER are build directories of the same checkout path, or copies of
their objects. Two things differ without a change of the code. A unit with an
unnamed namespace gets a new number into its symbols at every compilation. And
the compiler numbers all declarations and chooses between two equally good
registers by these numbers, so one more enumerator in a header can swap two
registers in a function that nobody touched. This repeats every 64
declarations. `--shift` compiles such a unit with more declarations in front:
if each function comes out as before with some count, nothing else changed.

Keep enumerators out of `era.h` and the engine's headers for this reason. Put
them into the header that only their users read.

## The names in Luau

`constants --export FILE` writes the names of the C++ side as `value`, `name`,
`kind`, `scope`, `file` and `line`. With the same list of the Luau side in
`build/names/luau-constants.tsv` (or `--luau FILE`), `constants` also reports
each value whose two names do not correspond: the Luau name is the enumerator
without what its enumeration shares, `eCreaturePitFiend` is
`C.creature.pitFiend`, and `C.quality.relic` is `CatalogQualityRelic`.
