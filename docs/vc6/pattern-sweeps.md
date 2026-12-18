# Pattern sweeps: mechanisms that closed a wall once, checked image-wide

`homm3 patterns` (scripts/homm3/analysis/patterns.py) turns each mechanism
that closed a function once into a scored candidate list over every image
(game, h3maped, h3ccmped). It reads the paired comparison objects
(`build/<image>/objdiff/normalized/{base,target}`) with each image's ledger
and unit profiles; it edits nothing. Rows without a ledger row are skipped:
an unscored name can pair two unrelated bodies.

| Command | Mechanism | Signal |
| --- | --- | --- |
| `cc` | wrong calling convention (explicit keyword or image default) | callee `ret N` and ecx/edx live on entry; caller cleanup after each paired call site |
| `flags` | per-profile flags (`/Op`) | x87 store/reload pairs, inline `fabs` vs `_fabs` calls |
| `flags --try UNITS --drop F --add F` | profile A/B control | compiles the units with the changed profile and scores every body with the build's normalization; calling-convention-only renames are paired |
| `inline` | /Ob1 expansion (only declared-inline bodies expand) | per-callee call/expand asymmetries; unnamed retail callees that pair with ours site for site |
| `loops` | rotated vs unrotated loops | conditional vs unconditional back edges |
| `ctors` | constructor shape behind store order | same-base store permutations |
| `literals` | a wrong constant or field offset | instruction pairs equal except for an immediate or a non-frame displacement; `sema diff --asm` masks these |
| `rotation` | a member read through an inlined getter (or a local copy) where ours reads it directly | EAX/ECX/EDX rotation that starts at a member load retail keeps in EAX ([regalloc 3a-1](regalloc.md)) |

## Profile decisions (retail-backed controls, 2026-10-11)

Each control compiles every unit of the profile both ways and scores every
function against retail (`homm3 patterns flags --try`).

| Image / profile | Change tested | Result | Decision |
| --- | --- | --- | --- |
| game `game_o2_mt_gr_windows` | drop `/Op` | 282 bodies worse, 0 better (AdjustHSV, the army damage/value math, bolt/chain-lightning geometry, AI valuations) | keep `/Op` |
| h3maped `editor_o1_ob2_gr_windows` | drop `/Op` | 5 better, 0 worse: placeExtraMines 97.06 -> 100, TRmgVector::length 82.86 -> 100, readBitset 99.82 -> 100 (two copies), TTownDistanceLess::operator() 67.38 -> 72.59 | drop `/Op` |
| h3maped `editor_fastcall_o1_ob2_gr_windows` (gzinflatebuf) | drop `/Op` | no body moves | drop, as the map-editor profile it extends |
| h3maped `libraries_o2_gr_windows` | add `/Ob2` | 33 worse, 0 better | keep `/O2` (= `/Ob1`) |
| h3ccmped `ccmped_o2_gr_windows` | add `/Ob2` | 135 worse, 4 better | keep `/O2` (= `/Ob1`) |
| h3ccmped `ccmped_o2_gr_windows` | drop `/Op` | no body moves | no evidence; unchanged |
| h3maped RMG (`rmg_river`, `rmg_road`, `rmg_voronoi`) | drop `/Gr` | both onTerrainTypeChanged hooks 94.35 -> 100, addSite 99.08 -> 100 once the two ecx helpers are explicit `__fastcall` | the RMG uses the map-editor profile (`__cdecl`) |

The `/Op` signature in the editors: `/Op` stores each float temporary and
reloads it (`fstp [ebp-x]; fld [ebp-x]`) and calls `_fabs`; without it VC6
keeps temporaries on the x87 stack and emits `fabs`. The game's float code
has the stores (282 bodies prove it), the map editor's own objects and both
editors' Libraries do not.

## Calling conventions

The game builds with `/Gr`, so an explicit `__fastcall` there is redundant
and an omitted one is invisible; the editors default to `__cdecl`, which is
where a wrong declaration shows. `cc` compares, per compared function, the
bytes the callee pops and whether ecx/edx are live on entry, and per paired
call site whether the caller pops the arguments.

- isRmgPointInsideCircle (h3maped 0x4ccc7a) pops nothing and its caller
  releases 32 bytes: the editor RMG is `__cdecl`, not `/Gr`.
- flipRmgEdge (0x4cc68e) and isRmgPointOnSegment (0x4cc6f2, `ret 8`) still
  take the edge in ecx under `__cdecl`: explicit `__fastcall`. As
  TRmgHalfEdge members (thiscall, the same bytes in the editor) the game's
  addSite stops expanding them (100 -> 54.82), so the members are wrong.

## Library identities the census cannot see

`inline`'s unnamed-callee list found 26 statically linked library bodies
(MFC NAFXCW, LIBCMT, LIBCPMT) whose masked bytes equal the archive member
exactly but that the census leaves unnamed: an empty release body is a lone
`ret` (CPropertyPage::OnOK, CDocument::DeleteContents), or several identical
starts compete. They are reviewed rows in each image's
`runtime-contributions.tsv`. One such row closed 41 property pages' OnOK.

## Constructor shape behind store order

When retail stores one object's fields in another order than ours, the
source shape of the construction differs. Seen so far:

- **A later store to the same member.** type_sacrifice_window::
  create_artifact_widgets: the default-constructed offering stores its payload
  -1 before its id. Dreamcast line 455 assigns the id again after the
  generated constructor; VC6 drops the constructor's id store and keeps the
  later one, so the payload lands first. Other default type_artifact
  constructions keep id first. Measured flat: a member initializer list, a
  defaulted second payload parameter (two regressions; DC's constructor has
  one parameter), user-written offering constructors.
- **Member initializer vs body assignment.** type_spell_scroll: the map
  editor's expansion stores the vtable before m_spell. A member initializer
  runs before the vptr store, a body assignment after it.
- Not yet resolved by shape: CalculateNormalDialogSize's zero loop (both
  arrays, retail second array first), SCampaign::completeCurrentMap,
  fillZoneArea's flag byte, TObstacleToolkit's constructor locals.

## Game and map-editor disagreements on the same RMG source

When one spelling helps one image and hurts the other, a third factor
differs. For src/Editor/rmg.cpp (2026-10-11, after the editor RMG became `__cdecl`):

- **Wrong shape, not a build difference.** isPlacementBlocked and
  addObject: descending cursors and scalar lookups split the images
  (editor +15/+6, game -11.5/-1.25). Mac 0x22e0a0/0x22e96c computes each
  cell's position from the anchor (a TRmgMapPosition temporary; one local
  whose level is set once). That spelling is exact in both images.
- **Inline budget, not source.** createMonolithConnection's second two-way
  registry: retail h3maped calls push_back there, so push_back is the
  source; the game's retail expands push_back and calls the one-element
  insert, while our game build expands that insert too. `insert(end(), x)`
  in the game (+2) only skips one inline level.
- **Profiles are per image, not per object.** h3maped's RMG band
  0x499bda-0x4af28f is one object: a single terrain-mask initializer run
  opens it, and the next run opens random_object_placer (0x4af2b5). Its
  controls: /O2 265 worse, /Oy- 79 worse (1 better), /Ob1 88 worse
  (1 better), no /GX 94 worse. The game's RMG: /O1 252 worse, no /Oy- 236
  worse, no /Op 6 worse, no /Ob2 142 worse.
- **Headers differ.** The editor's RMG object includes terrain.h (its
  mask initializers open the band, as in every editor object); the game's
  RMG TU does not (no run between quicktownwindow 0x530d30 and the RMG's
  first body 0x530e20). Forcing terrain.h into our h3maped rmg moves no
  scored body, so no per-image include is adopted yet; the initializers
  stay unclaimed.

## Default arguments and overload sets (2026-12-04)

`heroWindowManager::UpdateScreen()` was an in-class overload forwarding to
`UpdateScreen(0, 0, 800, 600)`; retail has the rectangle function's default
arguments, and three functions could not match until the declaration said
so ([the mechanism](inliner.md#a-forwarding-overload-is-not-a-default-argument-2026-12-04)).
`homm3 default-args` (scripts/homm3/analysis/default_args.py) looks for the
same question elsewhere. It parses every unit of the three images with
libclang (`extract`, cached in `build/default-args/`), keeps each function
declaration with its default arguments, the shape of each one-call body and
every call site with the constants written there, and joins Dreamcast's
CodeView method lists and procedures and Loki's g++ symbols. It edits
nothing.

| Command | Lists | Bytes can move |
| --- | --- | --- |
| `forwarders` | overloads whose body is one call to their own name: parameters first, constants after. Grade A: a native build declares only the long signature. B: no native symbol, no retail body. C: a native build declares both. D (`--all`): retail or Mac has the short body | yes: the overload is an inline candidate at every call |
| `uniform` | functions whose trailing parameters get one constant from every caller in every image | no, unless an overload of the name or a caller that spells the default out is listed with it |
| `reverse` | functions declared with default arguments where a native build declares the shorter signature too | yes: the native overload's site is missing |
| `missing` | native signatures no overload of the tree accepts. `overload`: the native build has more overloads (an inline one shows `no body` in Dreamcast). `signature`: a parameter list changed | yes, where callers write the missing overload's body out |
| `wrappers` | one-call bodies with constants or reshaped arguments that are not a trailing-constant overload; `--unproven` keeps those without a claim, a virtual slot or a native name | yes: each is an inline site an invented helper adds |

Results over the tree at 411813804:

- **Forwarding overloads: none left.** Run against e4b1a5f69's parent the
  command lists exactly `UpdateScreen()` (grade C, with Dreamcast's
  no-argument body). The one row it lists now is the restored
  `townManager::DoCommand(int, unsigned char)` below (grade C: Dreamcast
  declares both forms). 57 other functions forward to an overload of their own
  name with a computed argument (`SaveFizzleSource(const SLimitData&)`,
  `CSprite::Draw*(..., Bitmap16Bit*, ...)`, `hero::GetManaCost(int)`); every
  one has a retail body or is in a native overload set, except
  `type_random_map::getMapItem(TRmgPoint)`.
- **Default arguments are rare in the tree:** 36 functions declare one.
  `uniform` lists 56 functions whose callers all write the same trailing
  constant (`bitmapBorder`'s style `0x800` at 297 sites, `IncProgressBar(true)`
  at 44, `army::OffsetToFront(-1)` at 39, `NormalDialogTimeOut`'s last five
  arguments). Those are candidates for a default that would change no byte;
  they are not rewritten.
- **`reverse`: two rows.** `UpdateScreen` (the Dreamcast body above) and
  `TMapDoc::SetModifiedFlag(BOOL = TRUE)`, which overrides MFC's virtual with
  MFC's default; Loki's port has no MFC and emits `()` and `(bool)`.
- **`missing --kind overload`: 14 Dreamcast names, 20 Loki names.** The
  Dreamcast ones are inline overloads with no emitted body: `Bitmap16Bit::
  Gray()` and `Colorize(float, float)` (whole-bitmap forms; no caller in the
  tree passes a whole bitmap's rectangle), `CSprite::GetNumSeqs()` beside the
  static `GetNumSeqs(int)` (`CSprite::dispose` writes
  `GetNumSeqs(get_resType())`), the `Bitmap16Bit*` destination forms of six
  `CSprite::Draw*Scaled25/50` and `DrawAdvObjWithFlagAlpha`, two short
  `DrawTile` forms, `CDPlayPlayer::GetName(DPNAME*)`,
  `heroWindowManager::UpdateScreen(const SLimitData&)` and
  `townManager::DoCommand(int, unsigned char)` beside the three-parameter
  body. Those two are restored as in-class forwarding overloads:
  `combatManager::UpdateCombatArea(const SLimitData&)` wrote the first one's
  four arguments out and `townManager::Main` passed `NULL` third at two
  sites. Of 3,279 functions in the 85 units that include either header only
  `oldmain` moves (89.05 to 89.13, a count-sensitive row); the ten exact
  callers of `UpdateCombatArea`'s extent overload, the missile animators
  among them, keep their bytes. Loki emits `TMapEditWnd::brushMode()`
  (`_setMode` alone, no caller) beside `brushMode(const CSize&)`; retail's
  `selectionMode`, `brushMode(const CSize&)` and `fillMode` are contiguous,
  so Complete has no such body.
- **`wrappers`: 208, four unproven:** three `TGameMap::_TImpl` tag-dispatch
  overloads taking `TNoObjectTypes*` and `report_missing_sound_resource`.

`signature` rows mostly record Complete's later parameters against the
older builds; read them when a function's interface is in question.

## Literals and register rotation (2026-11-29)

Both sweeps came from matches other tooling had hidden.

`literals`: `game::SetupDynamicStuff` carried widget id 185 where retail has
186. The masked asm view printed "identical asm" for that pair; only the byte
view showed it. Rows marked `[2]` have equal instructions on both sides and
are the ones to read first. Rows marked `[0]` or `[1]` are usually two loads
scheduled in the other order, which the sweep cannot always pair up.

`rotation`: the first run listed the campaign editor's general page
(OnInitDialog, OnImportButton, OnOK) with the scenario index at `0x2f0`. One
inline getter for that member made four of its functions exact and a fifth
followed. Read `share` as how much of the remaining difference is
register-only: a high share with one or two starts is the clean case. The
member displacement names what to look for in the class.

