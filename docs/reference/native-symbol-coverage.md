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
- **Mac** PEF: its traceback names are MSL runtime only (`std::` streams);
  no game symbol names survive.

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

## Counts (2026-12-04)

| source | kind | total | claimed | used | recorded | respelled | comment | platform | unused |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| dreamcast | class | 806 | 0 | 359 | 0 | 3 | 10 | 412 | 22 |
| dreamcast | data | 489 | 0 | 91 | 3 | 65 | 22 | 199 | 109 |
| dreamcast | enum | 170 | 0 | 107 | 0 | 0 | 0 | 56 | 7 |
| dreamcast | enumerator | 3059 | 0 | 2526 | 0 | 27 | 61 | 65 | 380 |
| dreamcast | member | 5342 | 0 | 2148 | 12 | 140 | 144 | 2721 | 177 |
| dreamcast | method | 7167 | 0 | 3170 | 1 | 23 | 75 | 3693 | 205 |
| dreamcast | module | 141 | 0 | 121 | 0 | 0 | 0 | 19 | 1 |
| dreamcast | procedure | 9684 | 4322 | 167 | 0 | 18 | 74 | 4979 | 124 |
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
