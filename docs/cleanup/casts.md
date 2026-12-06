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
| static enum (99) | Decode points. The board-admitted `HOMM3_ENUM_CAST_REVISION_BOUNDARY` sites cross a DC-proven enum ABI with a retail-only ordinal. The rest convert a DC-proven int interface (the spell ids Dreamcast types `int`, such as `CastSpell`'s `giNextActionExtra`, `hero::Fly(int)`, `CChatEdit`'s colour index), a saved byte or packed `extraInfo` field, a message's int `codeX`, or an int loop index over an enum domain (wall targets, dwellings, town types, the `SpellID` increment). `readHeroId`/`loadHeroId` have no typed native symbol and feed mostly int destinations (town garrison and occupying hero, `m_currHeroId`, victory/loss `HeroID`, starting heroes), so they keep returning int and the `THeroID` stores (`heroes[]`, `recruits[]`, DC-proven `nonRandomHeroId`) convert. |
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

### Bitmap row pointers

Dreamcast types `Bitmap16Bit::map` as `unsigned short*`.
`Colorize` and `Gray` retain a word pointer named `row`, and
`GrabAndBlur` retains `src_row` and `dst_row`. The two fizzle functions
also retain 16-bit row pointers. `FadeToBlack` records a 32-bit destination
at DC 0x19c1bc, and `FadeFromBlack` records both 32-bit pointers at DC
0x19c3b8. Their retail loops read and write two pixels per word.

`Pitch` and external surface pitches are byte counts. The pixel loops
convert to a byte pointer to add the full pitch, then return to the
typed row. The raw `Grab` copy can keep both rows as byte pointers.
`importPCXFile` adds `y * Width` bytes before copying `Width` 16-bit
pixels, as recorded at DC 0x51310. The game board admits the 29 written
casts in bitmap16.cpp and the 32 in winmgr.cpp at these boundaries.
The editor boards count their editor-specific trees.

### Map cell tileset bitfields

`NewmapCell::GroundSet`, `RiverSet` and `RoadSet` are `TTerrainType`,
`TRiverType` and `TRoadType` bitfields. Dreamcast's bitfield records for the
three (types 0x3e11, 0x3e13, 0x3e15) name three distinct non-primitive base
types, where `GroundIndex`, `RiverIndex` and `RoadIndex` name `int`. The
linker left a bitfield's non-primitive base index module-local, so it
resolves to an unrelated record of the merged table. The 28 such records
are the map records' artifact, spell, skill, resource, creature, price and
object-type fields, one index per domain within a module (0x170b for the
resource of `MapArtifactInfo`, the garden, the wagon and the windmill); no
count or index field has one. In puzzlewindow's
module the same three indices type `type_AI_puzzle_tile`'s `terrain`,
`river` and `road`, which its constructor assigns from the cell, and
`CalcTerrainCost` (DC 0x9f034) takes the road and terrain enums. With the
fields typed, findpath's ten casts at the `CalcTerrainCost` calls are gone;
`readMapLayer` and `loadMapLayer` convert the six file bytes where they
enter the cell and carry the board's marker.

### Selector calls and casts against Dreamcast types (lane CS, 2026-12-06)

`homm3 dreamcast audit` now compares each call's resolved overload with
the Dreamcast callee's decorated signature, constant argument registers
with the source's argument positions, and casts of locals, parameters and
members with the CodeView types of the same variables
(docs/matching/source-facts.md). Over the 4,354 claimed game functions it
checked 20,032 call overloads, 5,997 argument-register calls, 385 variable
and 292 member casts.

- No game call passes a Dreamcast constant in another argument position
  once mark_strategic_map takes DC's order (0c610dc61).
- max/min: Dreamcast's int wrappers take long operands without casts or
  `L` literals; those were dropped (make_gift, AI_value_of_observatory,
  calculate_demand, AI_AttemptMove, the two bonus helpers, the first aid
  tent, the radar view, CalculateNormalDialogSize), and AI_get_equip_value
  and ProcessNextAction call the int wrapper DC calls. Dreamcast's
  `std::max<long>`/`std::min<long>` come from the WinCE library; VC6's
  XUTILITY has none, so retail's long selectors are the by-value int
  wrappers (homm3_minmax.h's reference selectors drop five exact
  ai_player artifact values). Retail's poison penalty compares in double
  where DC selects `std::max<float>`, and TCheatCode::encode keeps the
  reference selector (the wrapper is 83.42%). These carry suppression rows.
- The RMG's `cppMax<long>`/`cppMin<long>` and `static_cast<int>` of
  TTilePoint's unsigned coordinates are retail- and Mac-backed (their
  owning comments); MapEditWnd's `max(roadCells.top, 0L)` has no native
  counterpart to decide it.
- No `static int/long` or `static narrowing` cast of a local, parameter or
  member converts to the type Dreamcast records for that variable while
  its declaration differs: those families' verdicts hold for every
  correlated variable operand. The cast-declaration findings are enum
  retypes (TArtifactSlot slots, SpellID, THeroID, TSecondarySkill,
  TTownType, EGameResource) for the enum-cast owner, and font::Data,
  now Dreamcast's `unsigned char*`.
- The editors' C-style casts (47 in h3maped, 3 in h3ccmped) are the
  board's admitted baseline: MFC notification idioms (`(NM_UPDOWN*)pNMHDR`),
  Loki assert text in GameMap and the toolkit's pixel-row views.

