# Enumerators where Dreamcast types the position as an enum

`homm3 enum-literals` (scripts/homm3/cleanliness/enum_literals.py) parses
every unit of the three images with libclang. It reports integer literals
written in positions that the original source typed as an enum. `homm3
enum-literals --fix` rewrites the ones it can name. The tool shares its
extraction driver with `homm3 bool-literals` (docs/cleanup/bool-literals.md).

## Native typing

Dreamcast `H3.EXE`'s CodeView types these positions:

- the parameters and return type of every procedure;
- the parameters and return type of every method a class declares, inline
  ones included;
- class data members and static members;
- globals;
- each procedure's named parameters, locals and function-local statics.

Its enum records give the original enumerator names. A literal counts as a
site only when the native type of its position is an enum. Our own enum
declarations are not evidence on their own.

Our declarations meet the native ones as follows:

- functions: by qualified name, arity and parameter categories;
- members and locals: by name, else by name modulo `m_`/`s_`/`g_`, a
  Hungarian prefix, case and underscores, when that is unique in the class or
  procedure.

## Positions

- `arg`, `default`: an argument or default argument.
- `store`: `=`, `|=`, `&=`, `^=`, an initializer, a constructor's member
  initializer, or a struct field's element in a brace initializer.
- `cmp`: `==`, `!=`.
- `limit`: `<`, `>`, `<=`, `>=`. Against `0` or `-1` these are sign tests,
  not sites.
- `mask`: `&`, `|`, for a flag enum only. `pond_resource & 7` packs bits and
  is not a site.
- `return`: a returned value.
- `case`: a label of a switch over a natively enum-typed expression.

Not sites:

- a literal in a macro's argument or body;
- anything in a template;
- subscripts. Dreamcast's LF_ARRAY records index every array by `short`, so
  no table is natively indexed by an enum.

## Values come from our enum

The native record identifies the enum. Our declaration decides the value,
because Complete moved some values (window widget IDs). The enum for native
`E` is our enum of the same qualified name. Failing that, it is the block
that spells the most of `E`'s enumerator names; for a nested `E`, the block
must sit in the same class. For example, `TPrimarySkill` maps to
`TPrimarySkill`, and `SeaChestRewardTypes` to the block that spells its
members.

When several enumerators share the value, the choice goes in this order:

1. the one native `E` spells with that value;
2. the only one that is not a count (`kNum*`, `*_COUNT`, ...);
3. as a bound, the count.

Statuses:

| status | meaning | `--fix` |
|---|---|---|
| fix | one enumerator, or an exact OR of single-bit enumerators of a flag enum, visible in every unit that compiles the site, accepted by the position | rewritten |
| no-value | our enum has no enumerator with the value: check whether Dreamcast names it and add it | report |
| no-enum | the tree declares no enum for E | report |
| hidden | the enum is not visible in some unit that compiles the site | report |
| conflict | the position is typed as another C++ enum, or an OR would reach an enum-typed one | report |
| ambiguous | several enumerators, none decided by the rules above | report |
| count | the only enumerator is a count and the position is not a bound | report |
| loop | a `for` statement's start, or the start of a local counter stepped by `++`, `+= n` or `x = x + n` | report |
| zero | `x = E(0)`, an explicit cast of zero stored: a reset to no particular member | report |

The enumerator is written bare inside its scope (the enclosing class, its
bases, the enclosing namespace). Elsewhere it is qualified, for example
`combatManager::eWallSectionGate`. A cast to the same enum is replaced
together with its literal: `static_cast<TCreatureType>(88)` becomes
`eCreatureOrc`. A `/* HOMM3_ENUM_CAST_REVISION_BOUNDARY */` admission after the cast
is removed with it.

## Widget ids: the second tier

Dreamcast never types a widget id as its window's ID enum. Ids travel as
`int id` (`bitmapBorder(int x, int y, int w, int h, int id, ...)`,
`TSingleSelectionWindow::ShowWidget(int id)`) and as `message::codeY`. The
window class's own nested `*WidgetIDs` enum is still native evidence that the
original source named those ids.

The `id` tier (`--tier id`) accepts a literal only when all of these hold:

- it is inside a member function of a class whose Dreamcast record nests a
  `*WidgetIDs` enum;
- it sits in an id position:
  - an argument to a Dreamcast parameter named `id`, `*ID` or `*Id`
    (procedure records, which carry parameter names; this covers the widget
    constructors' id argument);
  - the first argument of a `ShowWidget`/`GetWidget`/`DrawWidget`-style call;
  - a compare or `case` on `message::codeY`;
- exactly one enumerator of our enum(s) for that class has the value.

Its statuses are `id-fix`, `id-no-value`, `id-ambiguous`, `id-no-enum`,
`id-hidden` and `id-conflict`. An id parameter that bounds a range (`DrawWindow(update,
iLowID, iHighID)`) takes only a FIRST/LAST/BEGIN/END/MIN/MAX enumerator;
another name there is a value coincidence, `id-range`, left alone. `--fix` rewrites `id-fix` rows only with
`--tier id`, and `--owner CLASS` limits the run to one window. Report each
window before rewriting it, and review the rows.

## Declarations

`declare` rows list our parameters, returns, members and globals that are
another integer type here (`int`, `long`, `typedef int SpellID`) while
Dreamcast types them as an enum. `declare-other` rows are typed as a
different C++ enum.

`--fix --kind declare` retypes only parameters and returns, and only where
the Dreamcast decorated name agrees (`W4E@@`). A retype changes the mangled
name, and every caller passing an `int` stops compiling. Build every
includer and refresh targets with `homm3 delink --unit`.

## Bytes

An enumerator is the same constant as the literal it replaces, so a respelling
does not move an object. Build each touched unit in every image that compiles
it anyway, because VC6 codegen can depend on identifier spelling. A rewrite
that moves a function's bytes is reverted and recorded beside it.
