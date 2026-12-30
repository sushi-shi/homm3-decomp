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
| `open` | Nobody has said yet what it is. |

Use the engine's enumerator where the engine names the thing. Add an ERA enum
only for a kind that is ERA's own. A number that measures or counts stays a
number, and a row of `kept.tsv` says so by its place. No row may keep a
number for its value alone: a zero that means a side of the battle is
`COMBAT_ATTACKER`, and a -1 that means no hero is `eHeroNone`.

## The names in Luau

`constants --export FILE` writes the names of the C++ side as `value`, `name`,
`kind`, `scope`, `file` and `line`. With the same list of the Luau side in
`build/names/luau-constants.tsv` (or `--luau FILE`), `constants` also reports
each value whose two names do not correspond.
