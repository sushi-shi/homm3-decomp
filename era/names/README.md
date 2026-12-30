# Names for the numbers in the ERA C++

No number in the ERA layer stands where a name is due. These three passes
find the ones that do. They read Clang's syntax tree of every unit, so they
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
python3 era/names literals --check       # fails while there are any
```

`--table FILE` writes the whole table of a pass and `--all` prints every row.
The facts of a unit are kept in `build/names/facts` until its sources change.

## What a number is

`literals` puts each number into one of these states:

| State | Meaning |
| --- | --- |
| `typed` | The declaration it meets has an enum for its type. |
| `named` | Members of an enum meet the same declaration elsewhere. |
| `flow` | The value comes from or goes to such a declaration. |
| `kept` | A row of [kept.tsv](kept.tsv) says what it measures or counts. |
| `waits` | A row of [waits.tsv](waits.tsv) has its name, which this branch cannot see yet. |
| `open` | Nobody has said yet what it is. |

`literals` ends with "0 open" while every number has a name or a reason. New
code that writes a bare number shows up there.

Take the name from the first of these that has it:

1. The engine's enumerator or constant: `COMBAT_ATTACKER` for a side that is
   0, `eHeroNone` or `NO_PLAYER` for a -1, `armyGroup::ARMY_GROUP_SLOT_COUNT`
   for a 7.
2. What the rules name too comes from the generated `era_choices.h`:
   `C.id.none` is `CatalogIdNone`. A thing has one name in one place, so do
   not write such an enum by hand.
3. [era_none.h](../../include/Game/era_none.h) for a -1 that neither names:
   `NoSlot`, `NoRow`, `NotSet`, `AnySubtype`.
4. An enum beside the code, for a kind that only this code knows. In a header
   only if two files need it.

A yes or no is `true` or `false`, also where the engine keeps it in an `int`.
A number that measures or counts stays a number, and a row of `kept.tsv` says
so by its place. No row may keep a number for its value alone.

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
if some count gives the old code again, nothing else changed.

Keep enumerators out of `era.h` and the engine's headers for this reason. Put
them into the header that only their users read.

## The names in Luau

`constants --export FILE` writes the names of the C++ side as `value`, `name`,
`kind`, `scope`, `file` and `line`. With the same list of the Luau side in
`build/names/luau-constants.tsv` (or `--luau FILE`), `constants` also reports
each value whose two names do not correspond: the Luau name is the enumerator
without what its enumeration shares, `eCreaturePitFiend` is
`C.creature.pitFiend`, and `C.quality.relic` is `CatalogQualityRelic`.
