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
function bodies byte identical.

The zlib objects legitimately use `/ML`. Their four retail references at
0x6063f3, 0x6065e8, 0x60669c and 0x606768 address the global `errno` at 0x6ab15c,
between Victor's last and LIBCPMT's first uninitialized data. NWC's
[gzio.c](../../vendor/zlib-1.1.3/gzio.c), the only member that uses it,
carries that definition (`gzio.c.patch` records it beside their other
edit of the file). The game uses
LIBCMT's separate thread-local `_errno()` through the usual `/MT` headers.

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
| `advManager::Main` | 99.7919% | 99.7919% | 100% → 99.7919% |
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

Two existing functions gained MAX 100% (`army::do_attack` and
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
retail roles. The placeholder `g_unnamed6968e8` denotes the private byte
cleared beside `bHeroMoving` in `animate_move`. Android HD performs both
stores too. Its second store at 0xffe44 addresses 0x2a2f84 directly,
between the exported `hWalkSample` and `newWalkSample`. No reader or
original name has been established, so its role remains unknown.

Four former screen-geometry globals were fields of `InitWin`, and fourteen
other definitions duplicated fields of `gConfig`. The consumers now access
the canonical objects. This matters at runtime: DirectDraw surface updates and
preference changes must be visible to the window manager, sound and UI code.
The trading dialogs retain their own separate window coordinates.

`widget::on_sleep` describes the retail-only virtual slot 12; its empty
out-of-line definition and button's qualified base call remain intact. Removing
the redundant `emptyText` local keeps `CHeroWindowEx::ProcessHover` exact, as do
the corrected `heroWindowManager::Open` and renamed button override.

Relative to the linked implementation above, this cleanup changes exact MAX
from 4,241 to 4,237. Three losses reset unchanged lower CUR scores after a
source rename (`ProcessDeSelect`, `ProcessSelect`, `updateMouseGrid`). The
system-options constructor has a new CUR/MAX decrease from 100% to 99.3013%
after accessing the shared preferences object. `ScreenScroll` and `EarlySetup`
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
`AI_enter_town` and three `cspriteframe` functions leave 100%, while
`combatManager::GetCommand`, rmg's `type_quest_creature_def::generate` and
two `CEnterNameEdit` members reach it. The whole-project form is not
applied: the real header held more than `<string>`, and where it sat
decides entity numbering. cspriteframe is the sharp case: its local-static
guards need the numbering of a source that saw nothing before it (`$S12`,
see the note in cspriteframe.cpp), with `<string>` forced or precompiled
(`/YX`) first they are `$S25`, and yet its retail object runs the guard.
`gzfile`, `tiles` and `log` have no guard in retail, so they did not see
the header at all.

For cspriteframe alone, forcing `<iosfwd>` before the source preserves
`$S12` but emits no ctype guard. `<xlocale>` gives `$S20`, `<ios>` and
`<streambuf>` give `$S23`, and `<ostream>` gives `$S24`, all without
the guard. The public headers that do emit it are `<istream>` and
`<string>` (`$S25`) and `<locale>` (`$S26`). After DrawSpellEffect the
eight scaled functions in the unoptimized Loki editor call only their
clippers, assertions and the Linux pixel conversion `convert555to565`.
Those calls identify no later Windows stream or locale dependency. The
initializer table proves the guard at 0x47f3e0 ran. Its exact include path
and position in the original game source remain unknown.

Resolved (2026-12-11, lane OV4): the `$S12` requirement came from a wrong
local-static name, not from the header. A static's decorated name carries
the scope it opens in, and DrawCreatureImpl's `else if` dispatch (Draw's
form) numbers its kOpaqueRunCode `?M@` rather than `?L@`. With that name the
walk model reproduces the game's retail `.bss` only at `$S38` and the
editor's at `$S15` or `$S21`; the forced `<string>` (`$S25`) gives the game
its word AND and the editors' bare compile (`$S12`) their dword AND, so
the first version of the game_o2_mt_gr_windows_string profile preserved
the function matches in all three images. The remaining question was
what numbered 26 entities in the game and 3 or 9 in the editors.

The Dreamcast `cspriteframe` and `csprite` modules record the same ten
file-scope `S_UDT` names in the same order, including `CSprite`,
`CSequence`, `Bitmap16Bit` and both palettes. Reading `csprite.h` and
using `Bitmap16Bit::TPixel` for `TDstPixel` gives the map editor
`$S15` and preserves all 34 function sections in an isolated compile.
The game's forced `<string>` puts the same source at `$S28`. It moves
`div2mask` from offset 8 to 10 while `div4mask` stays at 14. Seven
game function sections change, including `DrawTileShadow`. Adding the
DirectDraw declarations seen in Dreamcast leaves the game at `$S28`.

**Reconstructed prefix, provisional header (2026-12-12).** In the
editors the sprite declarations account for eight static data members,
and the two RLE initializers take three numbers each. That puts the
first guard at 15. The game needs 23 further numbers. The known
`<string>` prefix supplies 13. Independently, the shared
[hero table source](anonymous-namespace-names.md#herodefscpp) reads
`<string>` in both builds. With the traits declarations alone it
numbers its first guard 14 in both editors and needs 24 or 30 in
the game. Both sources therefore admit ten additional numbers from
the game's common headers.

VC6's classic `<iostream.h>` includes `<ios.h>`. Under `/MT`, class
`ios` declares three format masks, the `stdioflush` pointer,
`x_maxbit`, `x_curindex`, `sunk_with_stdio`, `x_statebuf`, `fLockcInit`
and `x_lockc`. These ten declarations require no object definitions
in a reader. The header does add a default-library request for
`LIBCIMT`. The candidate map contains no members of that library,
consistent with [the library inventory](../reference/executable-libraries.md).
The game profile that already models the extra `<string>` include uses
both headers for all its readers, including HeroDefs. The editor
profiles use neither forced header. The sprite guard is now 38 in the
game and 15 in the editors. The first hero guard is 24 and 14.

The game's sprite order also holds in RoE 1.4 US, AB 2.1 and 2.2 US,
SoD 3.0 through 3.2 US, Buka SoD 2000, CD Projekt 2002 and Buka 2003.
Relative to `kGeneralRLEOpaqueRunCode`, the three guards in Draw,
DrawCreatureImpl and DrawSpellEffect are at +17, +14 and +1. Their
stored values are at −10, +15 and +16. The masks are at −2 and +4
and the maximum run length at +10. Follow the stores in each
initializer and drawing method to identify these positions.

No surviving project file or classic stream call identifies which
public header brought in these declarations. The forced includes
represent a possible shared prefix. Applying the same prefix to
every game file contradicts the guard order in other objects,
including creaturetype and spelldefs. A better-supported header
with the same effect would supersede this choice.

Six more game objects take the forced header (2026-12-03): `font`,
`csprite`, `palette`, `sample`, `resource` and `csequence`. Both editors
link the same six from the Libraries archive and neither retail image runs
a guard for them, while the game's objects do (0x4b6190, 0x47c240,
0x5235e0, 0x566ea0, 0x5587b0, 0x47b8d0). So the sources reach no
`<istream>` themselves. They did here: `<string>` or `<bitset>` written
into four of them, `font.h`'s `<string>` (its `std::vector<std::string>&`
parameter needs only `<vector>`, whose `<stdexcept>` brings `<xstring>`),
and `hero.h` in csprite.cpp for `hero_seqid`. Without those and on the
forced profile every function of the six stays exact in all three images,
the game objects keep their guard and the twelve editor objects have none.
A header added for `hero_seqid` alone was measured and dropped: a new
header file shifts the declaration count of every `hero.h` reader by
itself (behavior catalog C15), so the enum stands at the end of
`herotraits.h`, the last header `hero.h` reads ahead of it.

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
object is the same when the `.pch` is created and when it is reused);
the rule that produces these measurements is in the next section:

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
  `TTerrainPlacementOp::_TImpl::~_TImpl`) and after the slot-traits classes (objecttype;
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
  relocation targets of the first ten `.CRT$XCU` entries in every one of
  the six editor objects now identify `kDirtMask` through `kRockMask`.

So these six objects, all sources the game shares with the map editor,
were compiled against a precompiled header that held `terrain.h` (and, for
`objecttype`, `<iostream>` after it) but not `rmg.h`; every other object
that includes `terrain.h` parsed it outside any precompiled part, since its
masks open its code. The Dreamcast roster has a module
`DC_precompiledheaders` and `includes.h` includes that header there, so a
project-wide precompiled header existed; whether the other game objects
used one (with `terrain.h` after it) is open. The six units compile on the
`game_o2_mt_gr_windows_yx` profile (next section).

### The back end merges two streams by offset

Measured 2026-12-03 by keeping the compiler's intermediate files (the front
end C1XX writes `<tmp>ex`, `gl`, `sy` and `in` into the Wine prefix's temp
directory and the back end C2 reads them; a hard link taken while the
compile runs survives their deletion). `gl` holds one record per function:
its name, the offset of its body in the `ex` stream, the offset of its
symbols in `sy` and a flag byte. That explains every observation of the
previous section, and turns the placement of a precompiled initializer into
arithmetic.

- **The front end writes a function's body where the function is defined**,
  an in-class member's at the class, a header's dynamic initializer at the
  header, a deleting destructor where its vtable is first needed, and the
  bodies of template members at the end of the source, in instantiation
  order. Without a precompiled header there is one stream and the back end
  walks it in order: it compiles what must exist, skips an inline body until
  a compiled function has referred to it, and then compiles it at once.
  That is "an inline function follows its first caller".
- **With a precompiled header there are two streams.** Everything up to the
  end of the precompiled region is in the `.pch`; the temporary `ex` holds
  only what follows and its offsets start again at 0. `gl` names the `.pch`
  and marks its functions (flag bit 0); their offsets stay those of the
  precompiled stream. **The back end takes both in ONE ascending order of
  offset.** A precompiled function that must exist (a dynamic initializer,
  or an inline body already referred to) is compiled just before the first
  function of the source's own stream whose offset is larger. A precompiled
  inline body that is first referred to after its offset was passed follows
  that caller, as without the header. Bodies do not change; the object is
  the same whether the `.pch` was written or reused by that compile.
  Check: a header of two inline classes, one inline function and two
  initializers at offsets 1019, 1347, 1444, 1594, 1830, 2110 and 2233, and
  sixty 78-byte functions. `A::fa` (1019), referred to by the third function,
  comes out between the functions at 948 and 1026; the initializers between
  2040 and 2118 and between 2196 and 2274; `B::fb` (1594), first referred to
  by the function at 2352, directly behind that one.
- So what counts is **bytes of function bodies**, not text: the Windows and
  C headers add nothing, the standard C++ headers add their non-template
  classes (`<string>` with `<istream>` 40.9 KB, `<vector>` 17.6 KB for
  `vector<bool>`, `<strstream>` 7.0 KB, `<math.h>` 5.0 KB), a game header
  adds its in-class bodies (`mapcell.h` 14.3 KB, `rmg.h` 14.2 KB, `hero.h`
  7.5 KB, `objecttype.h` 4.0 KB). And headers read AFTER the precompiled
  region push the source's own functions to higher offsets, which is why the
  same headers gave two different positions in the earlier probes.
- Measured again with marker functions (lane P16, 2026-12-14, `cum.py`;
  `/O2`, `/Od /ZI` within one percent): `<vector>` 31.5 KB when it is the
  first standard header and 35.9 KB behind `windows.h`, `<bitset>` (with
  `<string>` and `<istream>`) 31.2 KB behind it, `windows.h` 3.6 KB,
  `<math.h>` 5.0 KB, `includes.h`'s own bodies 1.5 KB, `exceptions.h`
  1.1 KB, `rmg_request.h` 1.0 KB, `map_io.h` 0.7 KB, `abstractfile.h`
  0.3 KB, `rmg_point.h` 3.1 KB, `objecttype.h` 4.3 KB, `lineplacement.h`
  4.6 KB, `mapcell.h` 20.5 KB, the rest of `rmg.h` 21 KB. A precompiled
  header body's place can be read from SoD 3.1's emission order
  ([header boundaries](../reference/header-boundaries.md)).
- **What `/YX` precompiles.** The region is the source's leading run of
  preprocessor lines and ends at its first declaration: `using namespace`,
  a forward `class X;`, an `extern`, a `typedef` or a `const` between two
  includes ends it there; `#define`, `#undef`, `#pragma warning`, `#pragma
  pack`, `#if`/`#endif` do not. And an existing `.pch` is REUSED whenever
  its list of headers is a prefix of the source's includes; the rest of the
  includes are then compiled into the source's own stream. It is written
  anew only when it is not a prefix. With one `.pch` for a project (the
  Developer Studio default) the precompiled part of a source can therefore
  be shorter than its own leading block, by the source compiled before it.
- **What a reused `.pch` changes in the source's own code** (lane OY,
  2026-12-11; `/d1il` captures and objects, scratch units and the game's
  `events`, `game`, `hero`, `campaignbrief`, `kb`). The `.pch` carries the
  handle counter: every symbol of the precompiled part keeps the handle a
  parse gives it. Created by the same source, a reused `.pch` changes
  nothing; created by ANOTHER source (any creator with the same header
  list, whatever its own code), it adds exactly one handle where the
  source's own text resumes (behind the includes compiled after the
  `.pch`, or at the first function body when the `.pch` holds the whole
  leading block), so the source's own symbols are +1 (high-water +1 in
  all five units, at a prefix of 1, 4 or all of their includes). A
  compile that writes the `.pch` gives the object a compile without a
  precompiled header gives, byte for byte. `/YX` cannot reuse a `/Yc`
  file: it writes it anew. A `.pch` written for another object directory
  is written anew too: the file records the default `vc60.pdb` beside
  `/Fo`, so a seeded `.pch` must come from a compile into the same
  directory.
- An in-class member of a class template is written at the end of the
  source with the other template bodies, so `/YX` does not move it; a
  non-template class of a standard header (`ctype<char>`, `logic_error`,
  `strstreambuf`) is an ordinary precompiled inline.

Tools, in ignored `build/layoutC/yx/` of the layout lane: `run.py DIR
[flags]` compiles a probe and keeps the intermediate files, `gl.py` reads the
records, `chk.py DIR` joins an object's section order with the offsets,
`retail.py UNIT DIR` adds retail addresses, `cum.py UNIT` and `flat.py SRC`
measure the bytes each include adds.

Those scripts are gone; the capture is quick to redo (lane P15,
2026-12-14). `/d1il` cannot be combined with `/YX`: the front end stops
with C1001 at the source's first definition. Compile the unit as
`cc_wrap` does instead and hard-link every file that appears in the
worktree's Wine temp directory (`build/wineprefix/drive_c/users/<user>/
AppData/Local/Temp`, files `a<n>ex`, `gl`, `in`, `sy`) while CL runs. Key
the links by inode: the precompiled `ex` is renamed into the `.pch`, and a
second file of the same name then holds the source's own stream. A `gl`
function record is `0e <u32 handle> 00 <name> 00 <4 attribute bytes> 00
<F> <ex> <sy>`, each of the last three a signed byte or `80` and a signed
dword; F is 0 under `/O2` and a line number under `/ZI`. A precompiled
function's `sy` offset lies beyond the source's own `sy` stream (above
160,000 in `rmg`), which separates the two streams; their `ex` offsets
overlap.

What retail's six objects require, in bytes of precompiled function bodies
ahead of `terrain.h`'s first mask (K), with the source's own offsets taken
from this tree:

| object | retail position of the masks | K |
| --- | --- | --- |
| `objecttype` | behind `ctype<char>`'s members, ahead of `??_GTObjectSlotTraits`, `<iostream>`'s pair, `strstreambuf`, all of it between `basic_istream::ipfx` and `bitset<48>::flip` | 61,402 to about 62,800; `objecttype.h`, `<iostream>`, `<strstream>` next in that order |
| `rmg` | four, `TRmgTreasureGroup::tryAddObject`, six | 79,480 to 79,640 when the whole block is precompiled; then `objecttype.h` and `terrainplacement.h` at once (`TTerrainPlacementOp::TAbstractMap`'s destructor lands 5.7 to 6.7 KB behind the first mask, at 0x5361a0), and `type_random_map::getMapItem` 21.3 to 22.0 KB behind it (0x5378e0, with `lineplacement.h`'s two `TAbstractMap` deleting destructors behind it) |
| `rmg_terrain` | behind `TTerrainPlacementOp::_TImpl::~_TImpl`, ahead of the template tail | 88,400 to 113,500 |
| `rmg_river`, `rmg_road` | behind the trailing guard | above 59,400 (the source's whole stream) |
| `rmg_voronoi` | behind the last template body, ahead of the guard | 61,000 to 68,000, with `rmg.h`'s `TRmgVector` operators not precompiled or ahead of offset 8,700 |

In `objecttype`, `rmg` and `rmg_terrain` the masks stand directly ahead of
`objecttype.h`'s bodies, so in these sources `terrain.h` was read at the top
of that header or just before it. `objecttype` is applied (2026-12-03): the
masks and `<iostream>`'s pair are at retail's place and pair with it, and
the slot-traits deleting destructor stands between them since its body is
written in `objecttype.h`. The following measurements describe the
2026-12-03 sources, with `rmg` and `rmg_terrain` on `/YX` as well.
See [link layout](../reference/link-layout.md#sources-compiled-against-a-precompiled-header)
for the current includes and the three images' initializer tables.

- `rmg_terrain`: first mask at 74,945, the ten behind
  `TTerrainPlacementOp::_TImpl::~_TImpl` as in retail (the table's 88,400 to 113,500 was
  measured with another include order and is not derived again).
- `rmg`: the includes ahead of `rmg.h` put the first mask at 80,405 and all
  ten between `canFitObject` and `tryAddObject`; retail's four, function,
  six needs 81,428 to 81,616 (the table's 79,480 to 79,640 was measured
  before `~TRmgMapItem` and three constructors were written out of `rmg.h`
  into the source, which moves both streams). `exceptions.h` ahead of
  `rmg.h` adds 1,193 and gives retail's split; it is an inferred choice,
  listed with `objecttype`'s in link layout, and both windows admit the
  same 1,023 to 1,211 bytes.
- `rmg_river`, `rmg_road`: first mask at 60,985, behind the guard (57,744):
  guard, ten masks, then `lineplacement.h`'s inline destructor, where
  `terrain.h` as the last include gave guard, destructor, masks. Retail
  folds that destructor and shows guard, masks.
- `rmg_voronoi`: first mask at 66,333, inside its window, but `rmg.h`'s
  `TRmgVector` operators stay deferred; the two readings of that are in
  link layout, "The Voronoi source".

The [map adapters](../reference/link-layout.md#the-generators-map-adapters)
and [object placement](../reference/link-layout.md#placing-objects-in-the-generator)
now account for the terrain destructor, map lookup and four/six split.
The road and river sources read the terrain and line interfaces directly.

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
  `vendor/victor-4.11/victor.cpp` defines the tables in retail order; the residue is the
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
