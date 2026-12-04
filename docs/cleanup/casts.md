# Casts

Every written cast needs a verdict: it is required (an ABI or SDK boundary,
a retail width or signedness conversion VC6 only emits for the cast form),
or the real type replaces it. C-style casts are banned at 0 by the
cleanliness board; this record covers the named casts.

Measured by `homm3 debt` (row `casts`); `homm3 debt --sites casts` lists the
open sites with their family. Owner: lane C2 for casts to enum types and
`reinterpret_cast`; the families below take family-level verdicts.

## Families

A static cast's family is its target type: `static enum`, `static pointer`
(pointers and references), `static narrowing` (`char`, `short`, `BYTE`,
`WORD` and their unsigned forms), `static unsigned`, `static int/long`,
`static floating`, `static bool`, `static void` (a discarded value) and
`static class/typedef`. `const`, `dynamic` and `reinterpret` casts are
families of their own. Counted 2026-12-04 over `src/` and `include/`:

| Family | Sites |
| --- | ---: |
| static pointer | 994 |
| static narrowing | 635 |
| static int/long | 447 |
| static floating | 333 |
| dynamic | 223 |
| static unsigned | 166 |
| const | 103 |
| static enum | 95 |
| static class/typedef | 79 |
| reinterpret | 32 |
| static void | 17 |

## Verdicts

A verdict is a row of `config/reviews/debt.tsv` (tab-separated `category`,
`file`, `detail`, `reason`). The category may name a family:
`casts:static narrowing` keeps every narrowing cast its `file` and `detail`
globs match (`detail` is the stripped, whitespace-normalized source line).
One row can close a family across the tree when one reason covers it, for
example narrowing stores into byte fields whose width retail proves; narrower
rows record exceptions. `homm3 debt --kept casts` lists kept sites with their
reasons and `homm3 debt --stale` lists rows that keep nothing.

A replacement must leave every function's MAX unchanged in every image that
compiles the file; VC6 output can depend on the cast form (behavior-catalog
C12), so the build decides each family.
