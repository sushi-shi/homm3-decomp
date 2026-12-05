# Native symbol coverage

Which symbols the native builds name, whether the source uses them, and what
the unused ones reveal (lane M, 2026-12-04). Regenerate with

```sh
PYTHONPATH=scripts python3 -m homm3.analysis.native_census --calls
```

It writes `build/mining-m/census.tsv` (every symbol), `unused.tsv`,
`respelled.tsv`, `comment.tsv`, `summary.md`, the Dreamcast call graph cache
`dc-calls.json` and `unclaimed-procedures.tsv` (each unclaimed game procedure
with its Dreamcast callers and their source claims).

## Sources

- **Dreamcast** `H3.EXE` NB11 CodeView (older RoE pressing): procedures, data
  (globals, file statics, function-local statics), classes with their data
  members, methods (inline ones included) and nested types, enumerations and
  enumerators (type stream and `S_CONSTANT`), typedefs (`S_UDT` naming a
  different type) and compiland modules.
- **Loki** `h3maped` dynamic symbols (g++ 2.95), functions and data.
- **Loki game** `heroes3` is stripped: 343 dynamic imports and 12
  `__PRETTY_FUNCTION__`-style strings (`skNetPlay::*`), no game inventory.
- **Mac** PEF: its traceback names are MSL runtime only (`std::` streams).
  No game function names survive, but each vtable's RTTI `type_info` keeps
  the original class spelling (298 names; see the Mac section below).

## Status

| status | meaning |
|---|---|
| claimed | a `DC_ADDRESS` claim pairs a source body with the procedure |
| used | the exact spelling appears in code; members, methods and scoped procedures are looked up in their class body |
| recorded | a `docs/reference/*.tsv` row records the native name as deliberately not taken |
| respelled | the source has it modulo case, underscores, `m_`/`g_`/`s_` and a Hungarian prefix: a missed-rename lead |
| comment | the spelling occurs only in comments: an evidence note left by earlier review |
| platform | SDK, CRT, STLport, zlib, Bink, DirectX, GTK/glade/libxml, compiler-generated (`$E`, `` `vftable' ``) or a Dreamcast platform compiland (`DC_*`, `ResSw`, `ds_engine` callers aside) |
| unused | nothing in the source names it |

## Counts (2026-12-04, after the lane M renames)

| source | kind | total | claimed | used | recorded | respelled | comment | platform | unused |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| dreamcast | class | 806 | 0 | 359 | 0 | 8 | 9 | 412 | 18 |
| dreamcast | data | 489 | 0 | 177 | 12 | 41 | 2 | 198 | 59 |
| dreamcast | enum | 170 | 0 | 109 | 0 | 0 | 0 | 56 | 5 |
| dreamcast | enumerator | 3059 | 0 | 2676 | 0 | 26 | 61 | 65 | 231 |
| dreamcast | member | 5342 | 0 | 2288 | 17 | 2 | 142 | 2721 | 172 |
| dreamcast | method | 7167 | 0 | 3192 | 1 | 1 | 75 | 3693 | 205 |
| dreamcast | module | 141 | 0 | 121 | 0 | 0 | 0 | 19 | 1 |
| dreamcast | procedure | 9684 | 4322 | 183 | 0 | 2 | 74 | 4979 | 124 |
| dreamcast | typedef | 381 | 0 | 54 | 0 | 0 | 2 | 298 | 27 |
| loki | data | 550 | 0 | 238 | 0 | 1 | 1 | 285 | 25 |
| loki | procedure | 6592 | 0 | 1676 | 3 | 1 | 89 | 4251 | 572 |

Of the 4,705 non-platform Dreamcast procedures, 4,322 (91.9%) carry a source
claim. Every Dreamcast compiland but `ds_engine.obj` (the Dreamcast sound
engine) maps onto a source file of the same name.

## What the unused ones reveal

- **Procedures without a claim** (`unclaimed-procedures.tsv`): Dreamcast-only
  controller, VMU and sound-engine code (`TAdvMenu`, `TTownMenu`,
  `VRKeyboard`, `combatManager::DoKeyboardNavigation`/`MoveCursor*`,
  `VM*File`, `ds_engine`/`ds_genericsample`/`wavfile`); helpers Windows
  expands in its callers (the list for the inline-helper lane: game names
  with claimed Dreamcast callers and no Windows body); and functions the
  source has under a lowerCamel spelling with no claim (missed renames).
- **Methods and members** respelled inside the owning class body: the
  earlier member pass covered the large classes; the residue is nested and
  small structs (`ExtraInfoUnion`, `combatManager::TArcher*`, `TWallTraits`,
  `TObstacle*`, `TPlayerSlotAttributes`, `CAutoArray`, `BinkManagerStruct`)
  and unclaimed methods (`File`, `CFindFile`, `TSeerHut`, `game`).
  Static data members (`s_*`) are data: lane N.
- **Enumerations**: `widget::ETypes`, `widget::EQualifiers`,
  `button::TButtonStates`, `TRace`, `TSex`; per-window widget-ID enums
  (`TSingleSelectionWindow::EOtherWidgetIDs` and siblings) the source writes
  as literals or other names.
- **Typedefs**: `TCustomHeroPool`, `TCustomCampaignMapTraits`,
  `TGeneralRLEOffset`, `TTilesetRLEOffset`, `TAdvObjRLEOffset`,
  `TObjectHeightMap`, `army_array`, `TTime`, `sbyte`/`sword`/`uchar`.
- **Data** globals and statics: listed for lane N, not renamed here.
- **Loki**: the unused rest is the GTK port (`_TImpl` pimpls, property-page
  signal handlers) and small accessors (`THero::getProtoNum`) that the MFC
  editor writes inline.

## Applied (lane M)

Methods without a claim, nested and small-struct members, static data
members (rows in `original-function-names.tsv`, `original-member-names.tsv`
and `original-names.tsv`), `TSex`/`TRace` as the types of
`THeroTraits::m_sex`/`m_race`, and `TSingleSelectionWindow::EOtherWidgetIDs`.
Still open: `widget::ETypes`/`EQualifiers` and `button::TButtonStates` (no
typed Dreamcast field records which values carry them), `TSeerData`'s twelve
fields (need offset pairing), the typedefs (CodeView keeps underlying types at
their uses), and the per-slot widget ids of the other windows.

## Mac function inventory (lane MU, 2026-12-05)

`homm3 mac inventory` divides PEF code section 0 into rows. A row is
*unowned* when no `MAC_ADDRESS`/`MAC_COMPGEN_ADDRESS` claim and no
runtime, glue or zlib label owns it.

| rows | before | after |
|---|---:|---:|
| source claims | 4199 | 4335 |
| runtime labels (`runtime-map.tsv`) | 438 | 634 |
| vendor (`zlib-map.tsv`) | 31 | 37 |
| glue | 362 | 362 |
| unowned | 1891 (0x5c9f0 bytes, 13.3%) | 1553 (0x5440c bytes, 12.1%) |
| unresolved gaps | 113 (0x24828) | 113 (0x24828) |

How the rows were identified:
- Relocation-masked matches of full-TU CodeWarrior hunks: lane listings
  of 162 units, read-only.
- Retail calls aligned with the CodeWarrior candidates' call names in each
  paired function.
- Mac vtables named through their RTTI. Word 0 of each vtable points to a
  `type_info`, which points to the class name. Each named vtable is
  aligned slot by slot with the claimed bodies.

Added:
- 35 standalone `MAC_ADDRESS` claims, all for source functions that have
  no retail body. Examples: readRmgTemplateConnections,
  TRmgMapItem::getObjectType, findConnection, the two-argument
  selectBaseFrame, isRmgPointRightOfEdge, and the ICF-folded empty or
  constant virtual overrides.
- 1 Windows-VA pair: CMPEdit::OnKeyPress, which on Mac uses Mac key codes.
- 100 class destructors from vtable slot 0:
  - 28 paired with the class's `VA_COMPGEN`
  - 72 standalone `MAC_COMPGEN_ADDRESS` (Mac-only bodies; Windows shares
    another class's deleting wrapper)
- 196 MSL template instances in `runtime-map.tsv`, owner `msl_cxx`.
- 6 zlib `trees.c` bodies in `zlib-map.tsv`.

No helper restoration was needed. Every helper call the Mac evidence shows
from a non-exact Windows function already exists in source. The 74 unowned
callees of the 96 Mac-paired non-exact game functions are MSL template
instances (vector, bitset, set, sort, string), plus the six helpers claimed
above.

Remaining unowned rows by class. The classes are leads; the per-row table
is `build/mac-mu/unowned.tsv`.

| class | rows | bytes | reading |
|---|---:|---:|---|
| library_region | 496 | 0x158ec | after the last game TU (>= 0x268b2c): CW runtime, MSL C/C++, the Mac port layer, Smacker |
| library_platform | 118 | 0x8f98 | same region; calls Toolbox glue (mac_port / mac_platform) |
| vendor_zlib_region | 40 | 0x4bc0 | between zlib labels; zlib 1.1.3 source order identifies most |
| global_dtor | 182 | 0x49c0 | deleting-destructor shape, reached only through TOC transition vectors: destructors registered for global objects (`__register_global_object`), mostly MSL containers |
| static_init | 135 | 0x10488 | per-TU static initializers called from the startup routine at 0x0, e.g. the header-defined `bitset<10>` mask table repeated in many TUs |
| unowned_callers_only | 142 | 0xadf4 | called only by other unowned rows: sort, tree, deque and vector internals |
| template_shape / tiny_leaf / template | 175 | 0x6a18 | MSL template bodies without an exact hunk (allocator/compressed_pair constructors `stw r4,0(r3)`, iterator steps, bitset words) or under 0x14 bytes |
| virtual / msl_virtual / class_dtor / msl_class_dtor | 95 | 0x16d8 | RTTI-named slots without a unique source method: duplicate per-TU vtable copies, MSL exception/stream classes, header-only classes |
| address_taken | 42 | 0xc5c | function pointers taken through the TOC (callbacks) |
| unknown / no_refs / game_objmatch / platform | 128 | 0x8c40 | to review; mostly MSL container internals for game types |

Mac RTTI spellings absent from the source (passed to the naming lane):
`t_start_<kind>_bonus` (eight bonus classes) and `t_start_bonus`,
`t_crossover_options`, `t_start_hero_options`, `t_bonus_options`,
`t_scenario_start_options`, `t_campaign_type_window`,
`t_custom_campaign_window`, `t_net_file`, `CMPInputDlg1`, `CAdvancedOption`
and `type_map_creation_bar`.

