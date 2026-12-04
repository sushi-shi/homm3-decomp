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

## Family verdicts (lane C3, 2026-12-04)

Each family was sampled (about a dozen sites, more where a family splits);
the rows in `config/reviews/debt.tsv` carry the reasons. Avoidable sites
found while sampling were fixed instead: ten `const_cast<hero*>` around the
already-const `get_number_in_backpack`/`get_primary_skill_total`, and
`TCampaignBrief::AddBonusIcons`' fifteen `static_cast<void>(sizeof(...))`
statements (bytes change, score holds at its MAX 98.81%).

| Family | Verdict |
| --- | --- |
| static enum (99) | Decode points. The board-admitted `HOMM3_ENUM_CAST_REVISION_BOUNDARY` sites cross a DC-proven enum ABI with a retail-only ordinal. The rest convert a DC-proven int interface (`SpellID`, `hero::Fly(int)`, `CChatEdit`'s colour index), a saved byte or packed `extraInfo` field, a message's int `codeX`, or an int loop index over an enum domain (wall targets, dwellings, town types, the `ESpellId` increment). `readHeroId`/`loadHeroId` have no typed native symbol and feed mostly int destinations (town garrison and occupying hero, `m_currHeroId`, victory/loss `HeroID`, starting heroes), so they keep returning int and the `THeroID` stores (`heroes[]`, `recruits[]`, DC-proven `nonRandomHeroId`) convert. |
| reinterpret (36) | ABI boundaries: the widget message's int `extra` word carries a text pointer; COM `void**` out-parameters; MFC profile bytes and `NMHDR` notifications; zlib's `Bytef*`; streambuf/istream byte I/O; a variable-length `CNetMsg` over raw bytes; the float rounding magic; 16-bit pixel rows at a byte pitch. |
| static pointer (994) | Byte views written through `void*` (676; pixel rows, records, the float magic: the named form of the original C cast while `reinterpret_cast` only drains), and downcasts to the known dynamic type behind DC-proven base interfaces (widgets, windows from `message.window`, net messages by id, map objects by type tag). |
| static narrowing (635) | Width conversions into DC-proven byte/short fields, file-format bytes and packed words. |
| static int/long (446) | Floating-to-integer conversions (`__ftol`) and int/long/`__int64` widening of DC-typed operands. |
| static floating (333) | Integer-to-floating promotions where retail computes in the FPU or in float precision. |
| static unsigned (165) | Conversions retail compiles as unsigned comparisons, shifts or divisions (stream byte counts against `sizeof`, pixel coordinates). |
| static class/typedef (79) | The project's typedef and template conversions (`domains.h` `Enum`/`Storage`, `s32`/`s64`, `abstractfile.h` `T`, `LPCTSTR`/`HWND`). |
| static void (2) | `HOMM3_RELEASE_VERIFY` discarding its expression. |
| dynamic (223) | The editors' object model uses RTTI under their `/GR` profiles. |
| const (93) | A const view passed to an interface the native symbols give non-const (hero/army/town members, `char*` text tables, C and MFC APIs). |
