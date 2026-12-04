# homm3-decomp

> **Work in progress.** Most functions of `HEROES3.EXE` match; the remaining
> functions and data are being reconstructed.

C++ reconstruction of **Heroes of Might and Magic III Complete**
(`HEROES3.EXE`, New World Computing, 2000), built with the original Visual C++
6.0 SP3 toolchain under Wine. The Dreamcast and Classic Mac ports are references
for source structure. Retail bytes are authoritative. Supply your own
executables.

## Match status

<!-- match-score:start -->

**Windows `HEROES3.EXE`: 99.75% matched (MAX)**

- Functions exact: 4,707 / 4,785 (98.4%)
- Linked executable: code 99.6% (199,394 bytes sit in functions that are not yet exact; 8,881 of those bytes differ), data 99.9% of retail bytes in place

<details><summary>Details</summary>

Weighted by size over 2,000,564 bytes of code. CUR 4,699 exact (99.73%), HIST 4,715 exact (99.78%).

**Linked executable vs retail:** code 99.6% (10,277 of 2,328,058 bytes differ or are misplaced; 199,394 bytes sit in functions that are not yet exact, and 8,881 of those bytes differ when each function is aligned with retail's instruction by instruction (68,897 read position by position, where one instruction more or fewer shifts everything behind it); 99.9% leaving aside the inside of non-exact functions), data 99.9% (312 of 358,684 initialized bytes), resources exact; 239 code-order breaks, 245 import differences, 1 unpaired static initializers, 31 address fields not comparable yet (their target is unplaced; not in the percentages). Counted per contribution at its retail address ([`homm3 verify link-diff`](docs/vc6/runtime-link.md)); a byte-identical file also needs every function at its retail size.

| Module         | Units | Functions exact MAX | Fuzzy MAX |
| :------------- | ----: | ------------------: | --------: |
| `game`         |   123 | 3942 / 3997 (98.6%) |    99.76% |
| `rmg`          |     6 |   347 / 370 (93.8%) |    99.43% |
| `network`      |     4 |  280 / 280 (100.0%) |   100.00% |
| `zlib-1.1.3`   |    14 |    69 / 69 (100.0%) |   100.00% |
| `codec`        |     4 |    43 / 43 (100.0%) |   100.00% |
| `victor`       |     6 |    18 / 18 (100.0%) |   100.00% |
| `victor_locks` |     1 |      8 / 8 (100.0%) |   100.00% |

Library and compiler-generated code (outside the scores; each function verified against what produced it):

| Category              | Functions | Verified | Code (B) | Status                                   | How verified                                                                                          |
| :-------------------- | --------: | -------: | -------: | :--------------------------------------- | :---------------------------------------------------------------------------------------------------- |
| `Platform libraries`  |       912 |      912 |  110,461 | library, verified                        | bytes and relocations equal pinned library members (config/retail/runtime-functions.tsv)              |
| `EH unwind funclets`  |     5,125 |    4,624 |   53,151 | compiler-generated, verified with parent | parent's `.text$x` COMDAT: bytes and every relocation target (library parents: their library section) |
| `init/cleanup thunks` |     1,173 |    1,164 |   95,322 | compiler-generated, verified             | source-emitted CRT bodies, bytes and named relocations                                                |
| `import thunks`       |        27 |       26 |      162 | linker-generated, verified               | `FF 25` through a named IAT slot (and the pinned import library where one exists)                     |

**Byte accountability:** 1,051 file bytes unclaimed; 0 bytes with conflicting claims; 703 unverified and 0 mismatching game data bytes; 568 bytes of exception records pending their functions' matches; 26,080 bytes of reviewed padding. 12,188 / 12,200 enrolled initializer comparisons exact. 973 source-emitted CRT bodies exact (89,376 bytes). [Data reports](docs/tooling/data-matching.md) separate ownership, raw byte comparisons and verified library ranges.

</details>

<!-- match-score:end -->

<!-- h3maped-match-score:start -->

**GOG Complete map editor `h3maped.exe`: 99.81% matched (MAX)**

- Functions exact: 6,101 / 6,162 (99.0%)
- Linked executable: code 99.6% (79,178 bytes sit in functions that are not yet exact; 3,394 of those bytes differ), data 100.0% of retail bytes in place

<details><summary>Details</summary>

Weighted by size over 821,521 bytes of code. CUR 6,053 exact (99.77%), HIST 6,102 exact (99.87%).

**Linked executable vs retail:** code 99.6% (4,582 of 1,236,494 bytes differ or are misplaced; 79,178 bytes sit in functions that are not yet exact, and 3,394 of those bytes differ when each function is aligned with retail's instruction by instruction (24,037 read position by position, where one instruction more or fewer shifts everything behind it); 99.9% leaving aside the inside of non-exact functions), data 100.0% (73 of 431,022 initialized bytes), resources exact; 513 code-order breaks, 408 import differences, 2 unpaired static initializers, 54 address fields not comparable yet (their target is unplaced; not in the percentages). Counted per contribution at its retail address ([`homm3 verify link-diff`](docs/vc6/runtime-link.md)); a byte-identical file also needs every function at its retail size.

| Module         | Units | Functions exact MAX | Fuzzy MAX |
| :------------- | ----: | ------------------: | --------: |
| `game`         |   163 | 5518 / 5545 (99.5%) |    99.84% |
| `rmg`          |     6 |   447 / 480 (93.1%) |    99.49% |
| `zlib-1.1.3`   |    12 |    56 / 56 (100.0%) |   100.00% |
| `codec`        |     3 |    53 / 53 (100.0%) |   100.00% |
| `victor`       |     6 |    18 / 18 (100.0%) |   100.00% |
| `victor_locks` |     1 |      8 / 8 (100.0%) |   100.00% |
| `log`          |     1 |      1 / 1 (100.0%) |   100.00% |
| `(unmatched)`  |     — |        0 / 1 (0.0%) |      0.0% |

Library and compiler-generated code (outside the scores; each function verified against what produced it):

| Category              | Functions | Verified | Code (B) | Status                                   | How verified                                                                                          |
| :-------------------- | --------: | -------: | -------: | :--------------------------------------- | :---------------------------------------------------------------------------------------------------- |
| `Platform libraries`  |     2,576 |    2,490 |  259,412 | library, verified                        | bytes and relocations equal pinned library members (config/retail/runtime-functions.tsv)              |
| `EH unwind funclets`  |     4,394 |      518 |   47,687 | compiler-generated, verified with parent | parent's `.text$x` COMDAT: bytes and every relocation target (library parents: their library section) |
| `init/cleanup thunks` |     3,706 |    1,039 |   82,062 | compiler-generated, verified             | source-emitted CRT bodies, bytes and named relocations                                                |
| `import thunks`       |        13 |       13 |       78 | linker-generated, verified               | `FF 25` through a named IAT slot (and the pinned import library where one exists)                     |

**Data:** 2,756 / 16,671 referenced data objects claimed (placements and the image's own `DATA()` claims).

</details>

<!-- h3maped-match-score:end -->

<!-- h3ccmped-match-score:start -->

**GOG Complete campaign editor `h3ccmped.exe`: 99.64% matched (MAX)**

- Functions exact: 1,599 / 1,610 (99.3%)
- Linked executable: code 99.4% (17,435 bytes sit in functions that are not yet exact; 1,883 of those bytes differ), data 100.0% of retail bytes in place

<details><summary>Details</summary>

Weighted by size over 265,950 bytes of code. CUR 1,593 exact (99.37%), HIST 1,599 exact (99.65%).

**Linked executable vs retail:** code 99.4% (3,430 of 547,530 bytes differ or are misplaced; 17,435 bytes sit in functions that are not yet exact, and 1,883 of those bytes differ when each function is aligned with retail's instruction by instruction (8,277 read position by position, where one instruction more or fewer shifts everything behind it); 99.7% leaving aside the inside of non-exact functions), data 100.0% (46 of 254,904 initialized bytes), resources exact; 131 code-order breaks, 388 import differences, 0 unpaired static initializers, 6 address fields not comparable yet (their target is unplaced; not in the percentages). Counted per contribution at its retail address ([`homm3 verify link-diff`](docs/vc6/runtime-link.md)); a byte-identical file also needs every function at its retail size.

| Module         | Units | Functions exact MAX | Fuzzy MAX |
| :------------- | ----: | ------------------: | --------: |
| `game`         |    44 | 1476 / 1486 (99.3%) |    99.59% |
| `zlib-1.1.3`   |    12 |    56 / 56 (100.0%) |   100.00% |
| `codec`        |     3 |    41 / 41 (100.0%) |   100.00% |
| `victor`       |     6 |    18 / 18 (100.0%) |   100.00% |
| `victor_locks` |     1 |      8 / 8 (100.0%) |   100.00% |
| `(unmatched)`  |     — |        0 / 1 (0.0%) |      0.0% |

Library and compiler-generated code (outside the scores; each function verified against what produced it):

| Category              | Functions | Verified | Code (B) | Status                                   | How verified                                                                                          |
| :-------------------- | --------: | -------: | -------: | :--------------------------------------- | :---------------------------------------------------------------------------------------------------- |
| `Platform libraries`  |     2,331 |    2,267 |  234,758 | library, verified                        | bytes and relocations equal pinned library members (config/retail/runtime-functions.tsv)              |
| `EH unwind funclets`  |     1,624 |    1,367 |   16,589 | compiler-generated, verified with parent | parent's `.text$x` COMDAT: bytes and every relocation target (library parents: their library section) |
| `init/cleanup thunks` |       472 |      164 |    5,662 | compiler-generated, verified             | source-emitted CRT bodies, bytes and named relocations                                                |
| `import thunks`       |        13 |       13 |       78 | linker-generated, verified               | `FF 25` through a named IAT slot (and the pinned import library where one exists)                     |

**Data:** 3,754 / 9,375 referenced data objects claimed (placements and the image's own `DATA()` claims).

</details>

<!-- h3ccmped-match-score:end -->

Scores satisfy CUR ≤ MAX ≤ HIST. Editing a function resets its MAX to its new
CUR; HIST above MAX marks a lost peak worth recovering (`homm3 status hist-gap`
lists them; `homm3 status last-exact NAME --diff` shows what changed since).

## Reconstruction debt

<!-- reconstruction-debt:start -->

Source constructs a reconstruction introduces and the original probably did not have, one line per category: open sites (open / measured where some have a recorded verdict), over `src/` and `include/`. A count is a review input, not a defect total. `homm3 debt` measures it (`--sites KEY` lists the sites).

|  | Category | Open | Lane | What closes it | Record |
| --- | --- | ---: | --- | --- | --- |
| [x] | Casts | 0 / 3,326 | C2: enum, reinterpret; D: record | every written named cast, until it has a verdict (needed at an ABI boundary, or the real type replaces it) | [casts](docs/cleanup/casts.md) |
| [x] | Unions | 0 / 8 | D | union definitions; a member-resolution census per union, and no avoidable alternate views | [unions](docs/cleanup/unions.md) |
| [x] | gotos | 0 / 36 | C2 | goto statements, each justified against retail's CFG; no address-derived labels | [goto-audit](docs/reconstruction/goto-audit.md) |
| [x] | Placeholder and padding members | 0 / 94 | D | `m_unknown*`, `m_unk*`, `m_field*`, `m_pad*`, `m_*Padding`, `reserved*` declarations: name them from their readers or record why they are unused | [members](docs/cleanup/members.md) |
| [x] | Placeholder names | 0 / 1 | C2 | other unknown-role, ordinal and address-derived identifiers (distinct names) | [naming-ownership](docs/cleanup/naming-ownership.md) |
| [x] | Project-named globals | 0 / 570 | N | distinct `g_` names: a Dreamcast/Loki spelling where a native reference proves one (docs/reference/original-names.tsv), else a recorded reason | [naming-ownership](docs/cleanup/naming-ownership.md) |
| [x] | Reused and slot-holder locals | 0 / 51 | D | locals with slot-holder or generic names (`temp*`, `tmp*`, `unused*`, `dummy*`, `value2`, ...): split a local reused for unrelated values, name a slot holder by its role | [locals](docs/cleanup/locals.md) |
| [x] | Compiler warnings | 0 / 1,073 | D | clang uninitialized-read, sequencing, width and sign diagnostics without a triage verdict | [compiler-warnings](docs/cleanup/compiler-warnings.md) |
| [x] | Per-TU compiler settings | 0 / 23 | D | units on a flag profile other than their image family's base (excluding precompiled headers): an original build setting or a fitting device | [inline-configuration](docs/cleanup/inline-configuration.md) |
| [x] | 0/1 `int` functions | 0 / 139 | D | integer functions whose every return is 0/1 or a comparison: bool, enum or range candidates (native mangling decides interfaces) | [boolean-types](docs/cleanup/boolean-types.md) |
| [x] | Undecided literals | 0 | C2 | bare literals `homm3 constants --literals` ranks (score >= 2) that are neither named nor kept | [enums-constants](docs/cleanup/enums-constants.md) |
| [x] | Equal-valued enums | 0 | — | duplicate enum blocks without a reuse/retain decision (config/reviews/enum-reuse.tsv) | [enum-census](docs/cleanup/enum-census.md) |
| [x] | Inline-budget devices | 0 / 3 | C2 | `HOMM3_RELEASE_VERIFY`, `__forceinline` and inline pragmas: each a recovered invariant or a lever to remove | [inline-configuration](docs/cleanup/inline-configuration.md) |
| [x] | MFC inline bodies by hand | 0 | D | AFX*.INL member bodies written out in the editors instead of `CWnd`/`CRect`/`CString`/`CButton` calls | [mfc-inline-helpers](docs/cleanup/mfc-inline-helpers.md) |
| [x] | SDK macros and constants by hand | 0 | D | `LOWORD`/`HIWORD`/`MAKELONG`, `HRESULT_CODE`, `DDERR_*`/`DSERR_*`/`DPERR_*`, `WM_*`/`VK_*`/`MB_*` written as numbers | [sdk-constants](docs/cleanup/sdk-constants.md) |
| [x] | Bare blocks | 0 / 95 | C2 | `{ }` statement blocks with no control statement | [control-flow](docs/cleanup/control-flow.md) |
| [x] | `#if 0` regions | 0 | C2 | disabled source (carcass copies of library instantiations included) | [control-flow](docs/cleanup/control-flow.md) |
| [x] | Flagged levers | 0 | C2 | `FLAGGED FOR CLEANUP` levers accepted for an exact match | [levers](docs/cleanup/levers.md) |
| [x] | Compiler expansions written as source | 0 | K | `homm3 compgen-search` sites of the compiler-shaped kinds (`new` + init, bit guards, vftable stores, `memset(this)`, constructor calls, null-guarded adjusts, `!!`, `_ftol`, EH state locals, `if`+`do`/`while`) outside functions with a FLAGGED FOR CLEANUP note: write the construct | [compiler-expansions](docs/cleanup/compiler-expansions.md) |
| [x] | Negative offsets | 0 / 14 | D | `[-N]` indexing, pointer steps back and container-of | [address-arithmetic-audit](docs/reconstruction/address-arithmetic-audit.md) |
| [x] | `this`-relative arithmetic | 0 / 2 | D | pointer arithmetic on `this` | [owner-pointer-audit](docs/reconstruction/owner-pointer-audit.md) |
| [x] | Manual varargs | 0 / 10 | D | `va_start` users and address-of-argument walks | [varargs](docs/cleanup/varargs.md) |
| [x] | Dead declarations | 0 / 7 | D | functions declared in a header and spelled nowhere else | [naming-ownership](docs/cleanup/naming-ownership.md) |

<!-- reconstruction-debt:end -->

### Code cleanup on 2026-12-04

- Restored the seven creature slots in `armyGroup` and `HeroExtra` as `TCreatureType[7]`. Two affected functions regained their retail bytes. The other 4,491 measured game code sections were byte-identical. The spell loader now writes the native school field directly and remains exact in the game and both editors. [Record layouts](docs/cleanup/unions.md)
- Restored the integer `message::extra` field that widgets use to pass text and image names. All 1,592 code sections and relocation tables across its 19 direct consumers were identical before and after. The initial availability flags for all 163 heroes also match the Windows executable byte for byte. [Union and ABI evidence](docs/cleanup/unions.md)
- Recovered the Miles stream-position helpers and the desktop LOD archive writer. The archive model now reproduces the order of the five retained CRT members from `ftell` through `realloc`, and places zlib compression before decompression. Two discarded CRT members still lack an identity. [Game link layout](docs/reference/executable-libraries.md)
- Restored the campaign editor’s import order for all 398 surviving named imports. Restored the map editor’s two invalid-object-ID constants from Loki symbols. Both editors now pair the 11-byte initializer that binds the installed game context to its backing word. [Editor link layout](docs/reference/editor-link.md)
- Restored native Boolean declarations across the game and both editors. All 89 emitted retail bodies identified in the recovery match exactly. The evidence record distinguishes Windows interfaces that genuinely return an integer or a byte. [Boolean return types](docs/cleanup/boolean-types.md)
- Removed 19 disabled source regions. The live template instantiations and library bodies now carry their 29 retail address claims. All 2,283 measured game function fingerprints in the 13 affected units held. [Compiler-generated code](docs/cleanup/compiler-expansions.md)
- The game, generator and both map-header readers now use the same RoE hero roster limit. Campaign crossover code uses the AB artifact count, named heroes and scenario ordinals. The cinematic F4 test matches the native key code on both Windows and Mac. Of 1,864 game code sections compared, 1,863 kept identical bytes and relocations. VC6 reordered two instructions in the unchanged `game::TransmitSaveGame` body. [Format and constant evidence](docs/cleanup/enums-constants.md)
- Restored `combatManager::TDoorStatus` and all 33 constants in the original combat-grid and drawing enum. The four final constants identify the two combat sides, the invalid hex, the lower-right wall hex and the base animation period. Of 967 code sections checked, 966 kept identical bytes. VC6 swapped two independent loads in the unchanged `army::do_attack`. [Combat enums](docs/cleanup/enum-census.md)
- The campaign editor now uses the scenario-index getter, scans for the first positive skill and reads the font metric directly. Three cleaned functions remain byte-exact. Removing the remaining five workarounds put their Windows matches at 87.90–99.26%. The other 336 functions checked alongside those five kept their bytes. [Source changes and individual scores](docs/cleanup/levers.md)
- Restored the Victor library’s eight private locks and four TIFF compression lookup lists. All 2,778 checked bytes of initialized Victor data match in the game and both editors. [Library layout](docs/reference/executable-libraries.md)
- Restored the two `GetLastError()` calls and the SDK’s `DPERR_NOMESSAGES` case inside the failed DirectPlay receive path. Both `CDPlayHeroes::PollRemote` and its caller match retail, including all 39 basic blocks and all 39 relocations. [DirectPlay evidence](docs/cleanup/sdk-constants.md)
- Restored the terrain-cost interfaces and the generator’s terrain tables. The Rust extractor reads the recovered declarations and reproduces all 35,040 bytes of its generated tables. [Generator terrain data](docs/reference/rmg-terrain-shapes.md)
- Dreamcast names the town-growth coordinates `bonus_location` and the sound-volume table `iLastVolume`. The marketplace dialog identifies its unnamed trade-accepted flag, and the town artwork loaders identify the crest, fort, mage guild and shipyard tables. [Naming evidence](docs/cleanup/naming-ownership.md)
- Restored the wagon setters to their original header and six locals to their original switch cases. VC6 still expands the resource setter and omits its 39-byte standalone body. The caller measures 93.44%. The same record documents the separate `heroWindow::Close` regression. [Windows code-generation differences](docs/cleanup/levers.md#wagon-setter-and-caller)

## Branches

```text
decomp-complete-4.0 (you are here) ----> decomp-loki-1.0
```

- [`decomp-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0#branches) — Complete 4.0 `HEROES3.EXE` (Sep 2000), VC6 SP3
- [`decomp-loki-1.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-loki-1.0#branches) — Loki Linux 1.0 map editor `h3maped`, GCC 2.95.2

## Pinned executables

`HEROES3.EXE` is the target; the Dreamcast and Mac builds are evidence. Supply your own
copies; sizes and SHA-256 hashes are pinned in
[config/project.toml](config/project.toml).

- `HEROES3.EXE`: English Complete 4.0, engine 3.2 (MSVC 6.0, Sep 2000)
- `h3maped.exe`: English Complete 4.0 map editor (MSVC 6.0 SP3, MFC 4.2, Sep 2000)
- `h3ccmped.exe`: English Complete 4.0 campaign editor (MSVC 6.0 SP3, MFC 4.2, Sep 2000)
- `H3.EXE`: Dreamcast port, SH-4 with CodeView symbols (Aug 2000)
- `Heroes_III_raw.pef`: Classic Mac OS port, PowerPC CodeWarrior (Dec 2000)

## Quickstart

With Nix flakes enabled, the three executables and the pinned CodeWarrior
tools, run from the repository root. `homm3 init` verifies the inputs and both
compilers and sets up Wine; `homm3 build` compiles and compares every Windows
module and runs the checks. It does not yet produce a playable game.

```sh
nix develop .#build
gh auth login        # needed for the toolchain download
HOMM3_EXE=/absolute/path/to/HEROES3.EXE \
HOMM3_DREAMCAST_EXE=/absolute/path/to/H3.EXE \
HOMM3_MAC_EXE=/absolute/path/to/Heroes_III_raw.pef \
HOMM3_MAC_TOOLCHAIN=/absolute/path/to/CodeWarrior/tools \
  homm3 init
homm3 build
```

Retail inputs, the toolchain, Wine state and generated reports stay in ignored
`build/`. The shell also provides clangd and keeps `compile_commands.json` up
to date for editors.

## Improve a function

Pick a function whose MAX is below 100%, read the retail assembly and the
Dreamcast evidence, edit the C++, and rebuild its unit. The example uses
`0x00524dd0` from `src/philai.cpp`:

```sh
homm3 status functions
homm3 sema disasm 0x00524dd0
homm3 dreamcast show 0x00524dd0
homm3 dreamcast asm 0x00524dd0 --blocks
homm3 build --fast philai
homm3 sema diff 0x00524dd0 --summary
homm3 status update --write-readme   # bank the scores and regenerate this README
```

`homm3 mac show`, `mac diff` and `mac calls` show a function's Mac counterpart;
`homm3 mac build philai` scores the unit's Mac pairs. `homm3 status check`
reports score changes and `homm3 status merge-baseline` resolves a conflicted
score ledger.

## Data matching

`homm3 compare` compares existing objects without rebuilding.
`homm3 build --data` adds byte accounting: unclaimed bytes, overlapping ranges
and initializer differences.

## Documentation

- [Documentation index](docs/README.md) and
  [reconstruction debt](docs/todos/reconstruction_debt.md)
- [Data matching](docs/tooling/data-matching.md) and the
  [Mac tooling guide](docs/tooling/mac-matching-roadmap.md)
- Contributor rules and the full evidence pass are in [AGENTS.md](AGENTS.md)

## License

Project-authored source and tooling use [CC0 1.0](LICENSE). Files with their
own notices, notably everything under `vendor/`, keep their terms; retail
inputs, compiler binaries and game assets are excluded.

## Thanks

[NH3API](https://github.com/void2012/NH3API) documented game structures and
their layouts, and supplied naming references beyond the Dreamcast symbols.
