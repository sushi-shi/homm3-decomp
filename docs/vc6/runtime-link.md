# Linking the reconstructed game

`homm3 build` now requires a successful full link and writes
`build/exe/HEROES3.candidate.EXE`. Fast builds skip linking. To run the link
separately or select a different output, run:

```sh
homm3 link --out build/exe/HEROES3.linked.EXE
```

The default link includes all 152 objects and retains their COMDATs. It uses
`WinMainCRTStartup`, LIBCMT/LIBCPMT from the pinned VC6 SP3 toolchain, Windows
import libraries and generated vendor import libraries. It rejects unresolved
symbols, duplicate-symbol diagnostics, `/FORCE` overrides and linker timeouts.
No opt-in flag is needed for these checks or the game libraries.

The vendor libraries contain loader import records, not substitute implementations.
`llvm-dlltool` generates them from the pinned executable's named imports. Its short
import records must use `IMPORT_NAME`: `IMPORT_NAME_NOPREFIX` strips significant
leading underscores even when dlltool receives `--no-leading-underscore`. The
linked PE was checked against retail for all 13 Bink, 31 Miles, 11 Smacker and 26
IFC20 import identities. IFC20's error-handling flags are a data import.

## Runtime selection

Retail uses the multithreaded static CRT and C++ runtime; see
[executable libraries](../reference/executable-libraries.md). All game TUs now
use `/MT`. The earlier `/ML` profile was provisional: it emitted an empty
`std::_Lockit` destructor where retail uses LIBCPMT's lock release. Focused
`/ML`→`/MT` comparisons left all 207 `hero`, 59 `viewwrld`, and 10 `gzfile`
function bodies byte identical. `gzfile` explicitly retains zlib's separate
C-linkage `errno` cell because `/MT` defines `errno` as `_errno()` in VC6 headers.
Whole-tree score and link verification remain for the next full build.

The zlib objects legitimately use `/ML`. Their four retail references at
0x6063f3, 0x6065e8, 0x60669c and 0x606768 address the global `errno` at 0x6ab15c;
that datum is defined at the project boundary in gzfile.cpp. LIBCMT's `_errno()`
continues to provide its separate thread-local state. Vendor sources stay pristine.

## Source and data validation

Missing storage was reconstructed in its owning source using typed initializers,
real string literals and relocatable references to project objects. Field views,
biased table bases and alternate names now reach their canonical storage, including
object traits, quest text, movement constants and creature animation data. Genuine
release-only empty methods are identified by their retail vtable/caller evidence.
There are no unresolved-symbol fallback bodies or pointers into the retail image.

VC6 object data checks compared 112 restored tables (82,559 bytes), resolving and
checking 3,267 string referents against the pinned image. These disposable checks
and extraction manifests live in ignored `build/`. The ordinary build refreshes
retail targets and runs the source inventory, ownership and address-claim gates.
The ledger separates CUR (the latest compile) from MAX (the best score for the
current function source hash) and HIST (the peak across source revisions).
Changing a function's source hash resets MAX to CUR, even if its current score
is unchanged. That explains all seven formerly MAX-exact entries in this PR:

| Function | Parent CUR | PR CUR | Parent MAX → PR MAX |
| --- | ---: | ---: | ---: |
| `advManager::main` | 99.7919% | 99.7919% | 100% → 99.7919% |
| `TCampaignBrief::~TCampaignBrief` | 62.7417% | 62.7417% | 100% → 62.7417% |
| `combatManager::DrawFrame` | 98.0274% | 98.0274% | 100% → 98.0274% |
| `TRmgTreasureGroup::canFitObject` | 87.4868% | 87.4868% | 100% → 87.4868% |
| `type_belong_to_player_quest::setDefaultText` | 87.4421% | 87.4421% | 100% → 87.4421% |
| `type_resource_quest::setDefaultText` | 91.2333% | 91.2333% | 100% → 91.2333% |
| `TSingleSelectionWindow::~TSingleSelectionWindow` | 86.6265% | 86.6265% | 100% → 86.6265% |

The comparison is commit `66275fba` against its parent `e4b68c84`. These seven
current scores did not worsen; their source hashes changed when declarations,
names and data access were corrected. HIST retains the previous exact peaks.
Across all 20 MAX decreases, 18 have unchanged CUR, one has lower CUR
(`armyGroup::get_morale_description`) and one has slightly higher CUR
(`type_monster_quest::setDefaultText`).

Two existing functions gained MAX 100% (`army::doAttack` and
`swapManager::SetRolloverText`). The two new inventory entries are retail's
campaign difficulty arrow callbacks at 0x457f70 and 0x457fc0, both 73 bytes and
both exact. They replace the unresolved shared callback declaration, which
incorrectly identified the copy-assignment body at 0x457cb0 as a button handler.
Thus exact MAX is 4,244 − 7 + 2 + 2 = 4,241, and the function count grows from
4,766 to 4,768. No gameplay functions were invented to increase the count.

CUR is a separate result: ten existing functions lost current exact status,
three existing functions gained it, and the two new callbacks are exact, giving
4,182 − 10 + 3 + 2 = 4,177. The ten losses occur in quest description/log builders
after the typed quest-text accessor changes. Their previous MAX peaks remain
where their own source hashes are unchanged. The implementation remains
partially matched; the successful link does not establish byte identity.

## Shared storage and names

The naming audit reduced `g_unnamed*` / `g_unk*` globals from 83 to one. It
also removed address suffixes from named globals. Original names come from
positive Dreamcast references where available, including `gConfig`, `InitWin`,
`gbRemoteOn`, `currentLoop` and `waitingLoop`; other names describe proven
retail roles. The sole remaining placeholder, `g_unnamed6968e8`, is a
retail-only byte cleared by `animate_move`. No reader or original name has been
established, so its role remains unknown.

Four former screen-geometry globals were fields of `InitWin`, and fourteen
other definitions duplicated fields of `gConfig`. The consumers now access
the canonical objects. This matters at runtime: DirectDraw surface updates and
preference changes must be visible to the window manager, sound and UI code.
The trading dialogs retain their own separate window coordinates.

`widget::onSleepChange` describes the retail-only virtual slot 12; its empty
out-of-line definition and button's qualified base call remain intact. Removing
the redundant `emptyText` local keeps `CHeroWindowEx::ProcessHover` exact, as do
the corrected `heroWindowManager::open` and renamed button override.

Relative to the linked implementation above, this cleanup changes exact MAX
from 4,241 to 4,237. Three losses reset unchanged lower CUR scores after a
source rename (`processDeSelect`, `processSelect`, `updateMouseGrid`). The
system-options constructor has a new CUR/MAX decrease from 100% to 99.3013%
after accessing the shared preferences object. `screenScroll` and `EarlySetup`
also reset already-inexact MAX to unchanged CUR. HIST retains every prior peak.
Exact CUR is 4,176, and executable MAX is 96.87%.

## Static initializers name each unit's headers

The C runtime runs every object's `.CRT$XCU` pointers from one table,
`__xc_a`..`__xc_z`, laid out in object order with each object's entries in
source order. Read from the linked image, the table lists what each retail
object initializes, and so which headers it parsed:

- A unit that includes `terrain.h` runs ten mask initializers (89, 96, 97
  and seven of 95 bytes) before its own code: VC6 emits a header's dynamic
  initializers at the include point.
- A unit that reaches `<string>` runs one 32-byte `std::ctype<wchar_t>::id`
  guard after its own code: a template static member is deferred to the end
  of the unit.

Retail (2026-11-29) runs 1,145 initializers: 900 masks in 90 objects and 136
guards. Almost every game object has the guard, including `basemgr`, whose
one function calls `strcpy`. That fits a header every source includes, not
per-file `<string>` includes; the direct includes in thirteen units stand
in for it until that header is recovered.

The guard says a unit reached `<string>`, not where. Including it at the
top of the source is wrong for cspriteframe and the three bitmap units: the
editor images compile the same files, and with `<string>` first their
destructors call the array `operator delete` (47-97%). For the bitmap
units the header came from the game's build, as `<new>` did (see the
`/FInew` note in `config/units.toml`): bitmap16, bitmap24 and bitmap816
compile on the `game_o2_mt_gr_windows_string` profile, which forces
`<string>` as well. Each then runs its guard where retail does and every
function stays exact.

That forced header stands for the project's precompiled header. The
Dreamcast roster has a module `precompiledheaders.obj` with no
contribution between `playvideo` and `puzzlewindow`, the stub source that
creates such a header, and a project applies one to sources that do not
name it by forcing the include. Forcing `<string>` into EVERY game unit
was measured (2026-12-02, 161 units): no function's MAX moves, and the
link comparison improves (code-exact 7401 to 7328, code-absent 13026 to
12898), but current scores shift in both directions: `philai`'s
`aiEnterTown` and three `cspriteframe` functions leave 100%, while
`combatManager::GetCommand`, rmg's `type_quest_creature_def::generate` and
two `CEnterNameEdit` members reach it. The whole-project form is not
applied: the real header held more than `<string>`, and where it sat
decides entity numbering. cspriteframe is the sharp case: its local-static
guards need the numbering of a source that saw nothing before it (`$S12`,
see the note in cspriteframe.cpp), with `<string>` forced or precompiled
(`/YX`) first they are `$S25`, and yet its retail object runs the guard.
`gzfile`, `tiles` and `log` have no guard in retail, so they did not see
the header at all.

`homm3 verify link-diff` pairs these functions between the two images and
`--detail initializers` lists, per unit, those only one image runs. A
guard inside one of our units' retail ranges marks a boundary between two
original sources that this tree compiles as one; a mask run inside a range
does so only when the table also runs it there, and otherwise comes from a
precompiled header (next but one section). The per-object findings are in
[link layout](../reference/link-layout.md).

### Automatic precompiled headers are not the cause

HoMM2's BASE library needed `/YX` for its final exact link: the flag moves
header-inline functions and a precompiled class's deleting destructor to
the end of a `/Gy` object. Compiling `ai_player`, `objecttype`,
`customcampaign`, `campaignbrief` and `basemgr` with `/YX` and comparing
each object's section order with retail addresses gives 30, 58, 63, 26 and
0 order breaks against 24, 55, 60, 26 and 0 without it: retail keeps a
header-inline function next to its first caller, as the build without the
flag does.

### A precompiled header defers its initializers into the unit's code

Six retail objects run the `terrain.h` masks FIRST in the initializer table
but hold their code late: `rmg` between `TRmgTreasureGroup::canFitObject`
and `updateBounds` (0x5357e0..0x535def, four masks, `tryAddObject`, six
masks), `objecttype` at 0x516190 (followed by `<iostream>`'s
`ios_base::Init` and `_Winit` initializers at 0x516590/0x5165c0, which the
table also runs before the unit's own), `rmg_terrain` at 0x5b7900,
`rmg_river` and `rmg_road` after their trailing guard, `rmg_voronoi` before
it. That is not a second source inside the unit: it is how VC6 emits
initializers that came out of a precompiled header.

Measured with the pinned compiler and the game flags plus `/YX` (the
object is the same when the `.pch` is created and when it is reused):

- A header's dynamic initializers keep their `.CRT$XCU` position (first),
  but their code is merged into the unit's functions further down. On a
  header of six `static const int aN = f(N);` and a source of forty
  one-call functions the order is `g0..g10, $E, g11, g12, $E, g13, $E, ...`;
  with twelve twenty-call functions `g0, g1, $E, $E, $E, g2, $E, $E, $E, g3`;
  with three functions all six follow the last one.
- The merge point grows with the amount of header content precompiled
  BEFORE the initializers: 200 small classes ahead of them push all six
  past the fortieth function, the same classes after them change nothing,
  and `<string>` ahead of them gives `g0..g39, guard, $E...`, the
  `rmg_river`/`rmg_road` order.
- Function bytes do not change: `rmg` compiled with and without `/YX` has
  the same 514 code sections with identical bytes outside relocated fields.
- `rmg` with `terrain.h` as the last precompiled header and
  `#pragma hdrstop` before `rmg.h` puts two masks after `markCoastalTiles`,
  then `floodConnectionCosts`, then eight (retail: four, `tryAddObject`,
  six, about 0x4400 bytes later), and keeps the unit's 20 order breaks.
  With the whole leading include block precompiled (`/YX` alone) three
  header-inline functions of `rmg.h` and `terrainplacement.h`
  (`type_random_map::getMapItem`, `TTerrainPlacementOp::TAbstractMap`'s
  destructor, `type_random_map`'s deleting destructor) move as well and the
  breaks rise to 22: retail's precompiled part ended before those headers.

- In the tree (2026-12-03), with a fresh per-object `.pch` (`cc_wrap`
  adds `/Fp<obj>.pch` and deletes it first, as HoMM2's BASE build did) and
  the game flags plus `/YX`. HoMM2's final exact link needed `/YX` on its
  BASE library too, for the same kind of deferral of header-inline bodies
  (`homm2-buka/docs/patterns/yx-defers-header-inline-emission.md`); its notes
  say nothing about dynamic initializers. `rmg_river`, whose retail order is
  pattern initializer, river functions, `??_GTRiverPlacementOp`, guard
  (0x55ef00), ten masks (0x55ef20):
  - `<string>`, `terrain.h`, `#pragma hdrstop`, then `rmg.h`: masks first,
    then the unit's own initializer and code.
  - `<string>`, `<vector>`, `<bitset>`, `terrain.h`, `hdrstop`, then
    `rmg.h`: the code, then the ten masks, then the library COMDATs, the
    guard last. `~TRiverOp` stays in place.
  - The whole include block precompiled with `terrain.h` last (`/YX` alone,
    or `hdrstop` after `rmg.h`/`rmg_terrain.h`): the code, the guard, then
    `rmg.h`'s header-inline `~TRiverOp`, then the masks (split by library
    COMDATs that LINK discards): retail's order apart from `~TRiverOp`,
    which `rmg.h` pulls in through `lineplacement.h`.
  The same whole-block profile on `rmg_road` and `rmg_voronoi` gives
  their retail order too (masks after the guard; before it for
  `rmg_voronoi`), and then the run at 0x5fdf50 is `rmg_voronoi`'s, so
  `widget` runs no masks in retail. On `rmg`, `rmg_terrain` and
  `objecttype` it defers the masks into the code at other points than
  retail's. Linked with river, road and voronoi on `/YX` (and widget off
  `terrain.h`): code-order 284 to 277, but `link-diff` pairs only road's
  and voronoi's masks (river's stop at the deferred `~TRiverOp`, a placed
  neighbour inside its pairing window), unpaired initializers 108 to 122,
  code-unplaced 2544 to 4288, code-exact 7083 to 7283; no MAX moves. Not
  applied: the precompiled prefix that keeps `lineplacement.h` out while
  deferring the masks past the guard is still open, and `rmg`, `rmg_terrain`
  and `objecttype` need theirs.
- The linked trial's exact setup, for re-measuring once `link-diff` pairs
  across a deferred header-inline body: a `game_o2_mt_gr_windows_yx` profile
  (`game_o2_mt_gr_windows` plus `/YX`, no `/Fp`: `cc_wrap` supplies the
  per-object file) on `rmg_river`, `rmg_road` and `rmg_voronoi`;
  `#include "terrain.h"` appended as the last line of each unit's leading
  include block (after `tiles.h` in river and road, after `rmg.h` in
  voronoi), no `#pragma hdrstop`; `widget.cpp` without its `terrain.h`
  include. In the same build `rmg`, `rmg_terrain` and `objecttype` with
  `terrain.h` appended (before `<iostream>` in objecttype, after `town.h` in
  rmg, after `tiles.h` in rmg_terrain) and `/YX` put their masks after
  `usesBitmapIcon` (rmg; retail: four around `TRmgTreasureGroup::tryAddObject`,
  six after), after `pickTransitionTile` (rmg_terrain; retail: after
  `~TRmgTerrainPainter`) and after the slot-traits classes (objecttype;
  retail: after `~ctype<char>`, before the `<iostream>` pair).
- Answered (2026-12-03, `link-diff` reworked): the trial's rises were the
  comparison's, not the objects'.
  - code-unplaced: rmg_river and rmg_road have identical `TRiverOp` and
    `TRoadOp` members, which ICF folds; retail kept river's `setTile`
    (0x55edc0) and road's `setLineType` and `getTile` (0x55f330, 0x55f350).
    `link-diff` read each folded copy as a function of the object that
    names it, so road's range began inside river's and river's pairing
    window ended at 0x55edc0, before its guard (0x55ef00) and masks
    (0x55ef20..0x55f290). Each unpaired mask is about 96 bytes of
    code-unplaced. The deferred `~TRiverOp` bounded the window as well.
  - code-exact: the trial was measured without a delink.
    `build/gen/address_identities.tsv` names `_$E22` as the body of the
    pattern-table initializer (0x55ed90 in river, 0x55f310 in road); under
    `/YX` the masks are numbered first and `_$E22` is the Dirt mask, which
    was then compared at that address (92 and 91 bytes). After
    `homm3 delink --unit rmg_river --unit rmg_road --unit rmg_voronoi --unit
    widget` the row names `_$E52`.
  - Re-measured with both corrected, the same tree with and without the
    trial: code-absent 11,959 to 10,065, unpaired initializers 102 to 82,
    code-order 278 to 274; code-exact (89), code-unplaced (2,400), data and
    data-unplaced do not move. Every initializer of river and road pairs.
- The map editor's retail image shows the other side of the same header.
  Its objects of these six sources run the ten masks directly BEFORE their
  first function, as an ordinary include at the top of a source does: the
  thunks at 0x48fde5 (objecttype), 0x499bf6 (rmg), 0x4b39d6 (rmg_river),
  0x4b403c (rmg_road), 0x4ba6b0 (rmg_terrain) and 0x4cc3f5 (rmg_voronoi),
  ten each, 0x2c apart (`homm3 --image h3maped verify link-diff --detail
  initializer-list`). So the sources themselves reach `terrain.h` before
  their own code, and it is the game's build that precompiles it; the
  candidate's editor objects of the six run no masks at present.

So these six objects, all sources the game shares with the map editor,
were compiled against a precompiled header that held `terrain.h` (and, for
`objecttype`, `<iostream>` after it) but not `rmg.h`; every other object
that includes `terrain.h` parsed it outside any precompiled part, since its
masks open its code. The Dreamcast roster has a module
`DC_precompiledheaders` and `includes.h` includes that header there, so a
project-wide precompiled header existed; whether the other game objects
used one (with `terrain.h` after it) is open. The build profile for the
six units has not been changed.

## Library data rows in link-diff are not source

After the game's own tables were put in retail order (December 2026), the
remaining `data` rows of `homm3 verify link-diff` in library members are not
source facts, so they need no source change:

- libcpmt/LIBCMT vtables (`string`, `ios`, `strstrea`, `locale0`, `locale`,
  `iostream`, `wiostrea`, `nomemory`, `wlocale`, `xlocale`, `stdexcpt`,
  `typinfo`): `config/retail/runtime-contributions.tsv` records each vtable
  section's start (where its RTTI locator pointer sits) under the vtable's
  own name, while the link-diff identity takes that row as the symbol, four
  bytes further in. `??_7logic_error@std@@6B@`'s section starts at 0x6455b8
  (locator 0x646cf0, then `??_Glogic_error` 0x404660), and the compare reads
  retail from 0x6455b4, so every slot "differs". A tooling fix (read the
  rows as section starts), not a source one.
- Victor (`g_victorJpegCoefficientOffsets`, `g_victorModuleCleanups`):
  `src/victor.cpp` defines the tables in retail order; the residue is the
  data-only members the reconstruction does not have and the 8-byte member
  starts VC6 does not reproduce for byte arrays (see
  [victor-library.md](victor-library.md#linked-data-of-unlinked-victor-code)).

## Execution status

The linker completed with zero unresolved symbols and zero duplicate
warnings. The PE entry point was verified to be `WinMainCRTStartup`.

A launch in the isolated Wine prefix exits with loader status `c0000135`: the
runtime DLLs BINKW32.DLL, MSS32.DLL, SMACKW32.DLL and IFC20.dll are unavailable.
The repository does not distribute those DLLs or the game resources. No menu,
map, battle or gameplay execution has been verified. A successful link is not
proof that remaining reconstruction differences are safe at runtime.
