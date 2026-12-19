# homm3-decomp

> **Complete 4.0 matches byte for byte.** All 4,830 tracked game
> functions match. Unmodified VC6 LINK reproduces the pre-edit image.
> Applying the [documented release edits](config/retail/post-link-edits.tsv)
> gives the exact GOG `HEROES3.EXE`. See the [link commands and hashes](docs/reference/link-layout.md#complete-link-result-2026-12-19).

C++ reconstruction of **Heroes of Might and Magic III Complete**
(`HEROES3.EXE`, New World Computing, 2000), built with the original Visual C++
6.0 SP3 toolchain under Wine. The Dreamcast and Classic Mac ports are references
for source structure. Retail bytes are authoritative. Supply your own
executables.

## Match status

The tables below show the last repository-wide checkpoint. The newer
[Complete result](docs/reference/link-layout.md#complete-link-result-2026-12-19)
comes from targeted builds and a byte comparison of the whole game.
The editor scores track separate executables.

<!-- match-score:start -->

**Windows `HEROES3.EXE`: 99.93% matched (MAX)**

- Functions exact: 4,766 / 4,785 (99.6%)
- Linked executable: not identical to retail yet. Left to fix: 7 breaks in code order; 1,266 bytes of retail code not emitted; 1,024 bytes of code with no retail counterpart; 8 bytes of retail data not emitted; 11 uninitialized statics at the wrong address; 2 address fields pointing at unplaced targets; 16 differing padding bytes; section sizes 936 bytes off in total; `.bss` 16 bytes off. Last linked 2026-12-17; byte figures per section are in the details.

<details><summary>Details</summary>

Weighted by size over 2,000,564 bytes of code. CUR 4,764 exact (99.92%), HIST 4,785 exact (100.00%).

**Linked executable vs retail** (the candidate linked 2026-12-17): each PE segment byte for byte at the same file offset, so a size or position difference anywhere shifts every byte behind it; `.idata` is the import tables LINK merges into `.rdata`, and `.data`'s virtual size includes `.bss`. Retail is compared as LINK wrote it: the edits made to the shipped file after linking are reverted. They are listed one by one, with the evidence for LINK's byte, in [config/retail/post-link-edits.tsv](config/retail/post-link-edits.tsv): header fields, the SafeDisc marker, the no-CD patch of three functions, bytes appended behind `.text` and the version resource, and the import tables' DLL-name spelling, zeroed hints, descriptor timestamps and one orphan name. `homm3 link --post-link` applies them to the candidate to make the shipped file. Function-level scores are above.

| Segment    |     Identical bytes | Identical | Raw size (retail / ours) |    Virtual size (retail / ours) |
| :--------- | ------------------: | --------: | -----------------------: | ------------------------------: |
| `headers`  |       4,090 / 4,096 |    99.85% |            4,096 / 4,096 |                                 |
| `.text`    | 248,076 / 2,330,624 |    10.64% |    2,330,624 / 2,330,624 | 2,328,058 / 2,328,986 (differs) |
| `.rdata`   |    71,483 / 139,221 |    51.34% |        147,456 / 147,456 |     145,692 / 145,684 (differs) |
| `.data`    |   158,421 / 212,992 |    74.38% |        212,992 / 212,992 |               323,168 / 323,168 |
| `.rsrc`    |     36,864 / 36,864 |      100% |          36,864 / 36,864 |                 33,784 / 33,784 |
| `.idata`   |       1,839 / 8,235 |    22.33% |            8,235 / 8,235 |                                 |
| whole file | 520,773 / 2,732,032 |    19.06% |    2,732,032 / 2,732,032 |                                 |

| Module       | Units | Functions exact MAX | Fuzzy MAX |
| :----------- | ----: | ------------------: | --------: |
| `game`       |   123 | 3985 / 3997 (99.7%) |    99.94% |
| `rmg`        |     6 |   363 / 370 (98.1%) |    99.65% |
| `network`    |     4 |  280 / 280 (100.0%) |   100.00% |
| `zlib-1.1.3` |    14 |    69 / 69 (100.0%) |   100.00% |
| `codec`      |     4 |    43 / 43 (100.0%) |   100.00% |
| `victor`     |    12 |    26 / 26 (100.0%) |   100.00% |

Library and compiler-generated code (outside the scores; each function verified against what produced it):

| Category              | Functions | Verified | Code (B) | Status                                   | How verified                                                                                          |
| :-------------------- | --------: | -------: | -------: | :--------------------------------------- | :---------------------------------------------------------------------------------------------------- |
| `Platform libraries`  |       912 |      912 |  110,461 | library, verified                        | bytes and relocations equal pinned library members (config/retail/runtime-functions.tsv)              |
| `EH unwind funclets`  |     5,125 |    4,624 |   53,151 | compiler-generated, verified with parent | parent's `.text$x` COMDAT: bytes and every relocation target (library parents: their library section) |
| `init/cleanup thunks` |     1,174 |    1,164 |   95,354 | compiler-generated, verified             | source-emitted CRT bodies, bytes and named relocations                                                |
| `import thunks`       |        27 |       26 |      162 | linker-generated, verified               | `FF 25` through a named IAT slot (and the pinned import library where one exists)                     |

**Byte accountability:** 1,051 file bytes unclaimed; 0 bytes with conflicting claims; 703 unverified and 0 mismatching game data bytes; 568 bytes of exception records pending their functions' matches; 26,080 bytes of reviewed padding. 12,188 / 12,200 enrolled initializer comparisons exact. 973 source-emitted CRT bodies exact (89,376 bytes). [Data reports](docs/tooling/data-matching.md) separate ownership, raw byte comparisons and verified library ranges.

</details>

<!-- match-score:end -->

<!-- od-match-score:start -->

**[Simplified Chinese SoD 3.1](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1#branches) (`/Od /ZI`, July 2000)**

- Current function matches (CUR) — 11,233 / 12,903 tracked definitions, including unpaired functions and version differences in the total.
- Exact in both SoD and Complete (CUR) — 3,297 functions, including 358 identified by position alone in SoD.
- Whole executable — byte identity has yet to be verified.

The [shared-source comparison](docs/reference/od-structure.md) sets aside 15 reviewed version differences. Of the remaining functions, 219 are unpaired and 2,099 are identified by position alone. Among the 12,669 paired functions, 11,237 reached an exact match (mean MAX 96.80%).

<!-- od-match-score:end -->

<!-- h3maped-match-score:start -->

**GOG Complete map editor `h3maped.exe`: 99.97% matched (MAX)**

- Functions exact: 6,159 / 6,161 (100.0%)
- Linked executable: not identical to retail yet. Left to fix: 390 breaks in code order; 70 differing bytes in placed code; 4 bytes of data with no retail counterpart; 844 uninitialized statics at the wrong address; 73 differing padding bytes; section sizes 248 bytes off in total; `.bss` 32 bytes off. Last linked 2026-12-14; byte figures per section are in the details.

<details><summary>Details</summary>

Weighted by size over 821,520 bytes of code. CUR 6,159 exact (99.97%), HIST 6,161 exact (100.00%).

**Linked executable vs retail** (the candidate linked 2026-12-14): each PE segment byte for byte at the same file offset, so a size or position difference anywhere shifts every byte behind it; `.idata` is the import tables LINK merges into `.rdata`, and `.data`'s virtual size includes `.bss`. Function-level scores are above.

| Segment    |     Identical bytes | Identical | Raw size (retail / ours) |    Virtual size (retail / ours) |
| :--------- | ------------------: | --------: | -----------------------: | ------------------------------: |
| `headers`  |       4,089 / 4,096 |    99.83% |            4,096 / 4,096 |                                 |
| `.text`    |  45,971 / 1,236,992 |     3.72% |    1,236,992 / 1,236,992 | 1,236,494 / 1,236,670 (differs) |
| `.rdata`   |   200,558 / 295,399 |    67.89% |        307,200 / 307,200 |     304,046 / 304,086 (differs) |
| `.data`    |    65,064 / 126,976 |    51.24% |        126,976 / 126,976 |     206,312 / 206,280 (differs) |
| `.rsrc`    |   458,752 / 458,752 |      100% |        458,752 / 458,752 |               458,248 / 458,248 |
| `.idata`   |      2,927 / 11,801 |    24.80% |          11,801 / 11,801 |                                 |
| whole file | 777,361 / 2,134,016 |    36.43% |    2,134,016 / 2,134,016 |                                 |

| Module       | Units |  Functions exact MAX | Fuzzy MAX |
| :----------- | ----: | -------------------: | --------: |
| `game`       |   164 | 5544 / 5544 (100.0%) |   100.00% |
| `rmg`        |     6 |    479 / 481 (99.6%) |    99.77% |
| `zlib-1.1.3` |    12 |     56 / 56 (100.0%) |   100.00% |
| `codec`      |     4 |     54 / 54 (100.0%) |   100.00% |
| `victor`     |    12 |     26 / 26 (100.0%) |   100.00% |

Library and compiler-generated code (outside the scores; each function verified against what produced it):

| Category              | Functions | Verified | Code (B) | Status                                   | How verified                                                                                          |
| :-------------------- | --------: | -------: | -------: | :--------------------------------------- | :---------------------------------------------------------------------------------------------------- |
| `Platform libraries`  |     2,577 |    2,577 |  259,413 | library, verified                        | bytes and relocations equal pinned library members (config/retail/runtime-functions.tsv)              |
| `EH unwind funclets`  |     4,394 |      518 |   47,687 | compiler-generated, verified with parent | parent's `.text$x` COMDAT: bytes and every relocation target (library parents: their library section) |
| `init/cleanup thunks` |     3,706 |    1,039 |   82,062 | compiler-generated, verified             | source-emitted CRT bodies, bytes and named relocations                                                |
| `import thunks`       |        13 |       13 |       78 | linker-generated, verified               | `FF 25` through a named IAT slot (and the pinned import library where one exists)                     |

**Data:** 2,774 / 16,670 referenced data objects claimed (placements and the image's own `DATA()` claims).

</details>

<!-- h3maped-match-score:end -->

<!-- h3ccmped-match-score:start -->

**GOG Complete campaign editor `h3ccmped.exe`: 100.00% matched (MAX)**

- Functions exact: 1,609 / 1,609 (100.0%)
- Linked executable: not identical to retail yet. Left to fix: 75 breaks in code order; 10 uninitialized statics at the wrong address; 20 differing padding bytes; section sizes 48 bytes off in total; `.bss` 32 bytes off. Last linked 2026-12-14; byte figures per section are in the details.

<details><summary>Details</summary>

Weighted by size over 265,949 bytes of code. CUR 1,607 exact (100.00%), HIST 1,609 exact (100.00%).

**Linked executable vs retail** (the candidate linked 2026-12-14): each PE segment byte for byte at the same file offset, so a size or position difference anywhere shifts every byte behind it; `.idata` is the import tables LINK merges into `.rdata`, and `.data`'s virtual size includes `.bss`. Function-level scores are above.

| Segment    |     Identical bytes | Identical | Raw size (retail / ours) | Virtual size (retail / ours) |
| :--------- | ------------------: | --------: | -----------------------: | ---------------------------: |
| `headers`  |       4,094 / 4,096 |    99.95% |            4,096 / 4,096 |                              |
| `.text`    |    66,998 / 548,864 |    12.21% |        548,864 / 548,864 |  547,530 / 547,514 (differs) |
| `.rdata`   |   104,281 / 112,197 |    92.94% |        122,880 / 122,880 |            119,736 / 119,736 |
| `.data`    |   134,363 / 135,168 |    99.40% |        135,168 / 135,168 |  176,520 / 176,488 (differs) |
| `.rsrc`    |   401,408 / 401,408 |      100% |        401,408 / 401,408 |            397,416 / 397,416 |
| `.idata`   |     10,683 / 10,683 |      100% |          10,683 / 10,683 |                              |
| whole file | 721,827 / 1,212,416 |    59.54% |    1,212,416 / 1,212,416 |                              |

| Module       | Units |  Functions exact MAX | Fuzzy MAX |
| :----------- | ----: | -------------------: | --------: |
| `game`       |    44 | 1486 / 1486 (100.0%) |   100.00% |
| `zlib-1.1.3` |    12 |     56 / 56 (100.0%) |   100.00% |
| `codec`      |     3 |     41 / 41 (100.0%) |   100.00% |
| `victor`     |    12 |     26 / 26 (100.0%) |   100.00% |

Library and compiler-generated code (outside the scores; each function verified against what produced it):

| Category              | Functions | Verified | Code (B) | Status                                   | How verified                                                                                          |
| :-------------------- | --------: | -------: | -------: | :--------------------------------------- | :---------------------------------------------------------------------------------------------------- |
| `Platform libraries`  |     2,332 |    2,332 |  234,759 | library, verified                        | bytes and relocations equal pinned library members (config/retail/runtime-functions.tsv)              |
| `EH unwind funclets`  |     1,624 |    1,367 |   16,589 | compiler-generated, verified with parent | parent's `.text$x` COMDAT: bytes and every relocation target (library parents: their library section) |
| `init/cleanup thunks` |       472 |      164 |    5,662 | compiler-generated, verified             | source-emitted CRT bodies, bytes and named relocations                                                |
| `import thunks`       |        13 |       13 |       78 | linker-generated, verified               | `FF 25` through a named IAT slot (and the pinned import library where one exists)                     |

**Data:** 3,766 / 9,374 referenced data objects claimed (placements and the image's own `DATA()` claims).

</details>

<!-- h3ccmped-match-score:end -->

Scores satisfy CUR ≤ MAX ≤ HIST. Editing a function resets its MAX to its new
CUR; HIST above MAX marks a lost peak worth recovering (`homm3 status hist-gap`
lists them; `homm3 status last-exact NAME --diff` shows what changed since).

## Branches

```text
decomp-complete-4.0 (you are here) ---> decomp-loki-1.0
    |
    +-----------------------+-----------------------+
    |                       |                       |
    v                       v                       v
decomp-sod-chs-3.1      source-complete-4.0     rust-hota-rmg
```

- [`decomp-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0#branches) — Complete 4.0 `HEROES3.EXE` (Sep 2000), VC6 SP3
- [`decomp-loki-1.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-loki-1.0#branches) — Loki Linux 1.0 map editor `h3maped`, GCC 2.95.2
- [`decomp-sod-chs-3.1`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1#branches) — Simplified Chinese Shadow of Death 3.1 `Heroes3.exe` (July 2000), VC6 `/Od /ZI`, targeting every function and the full incrementally linked executable
- [`source-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0#branches) — the same Complete 4.0 sources (game, map editor, campaign editor) as ordinary C++, generated from `decomp-complete-4.0` by `homm3 clean`
- [`rust-hota-rmg`](https://github.com/sushi-shi/homm3-decomp/tree/rust-hota-rmg#branches) — the random map generator ported to Rust, with HotA's generator changes

The two Windows branches share fixes where the original behavior agrees. The
SoD branch keeps older behavior and Chinese localization. The
[version notes](docs/versions/sod-3.1-chs.md) distinguish those changes
using the English SoD builds. The SoD scores above measure the source
on the branch you are reading.

## Pinned executables

The Complete builds use the following inputs. The Dreamcast and Mac builds
provide source evidence. Supply your own copies. Sizes and SHA-256 hashes are pinned in
[config/project.toml](config/project.toml).

- `HEROES3.EXE`: English Complete 4.0, engine 3.2 (MSVC 6.0, Sep 2000)
- `h3maped.exe`: English Complete 4.0 map editor (MSVC 6.0 SP3, MFC 4.2, Sep 2000)
- `h3ccmped.exe`: English Complete 4.0 campaign editor (MSVC 6.0 SP3, MFC 4.2, Sep 2000)
- `H3.EXE`: Dreamcast port, SH-4 with CodeView symbols (Aug 2000)
- `Heroes_III_raw.pef`: Classic Mac OS port, PowerPC CodeWarrior (Dec 2000)
- `Heroes3.exe`: Simplified Chinese Shadow of Death 3.1 (MSVC 6.0 `/Od /ZI`, incremental link, Jul 2000)

For Chinese SoD, set `HOMM3_OD_BUILD_DIR` to the directory containing
`Heroes3.exe`. [The comparison tool](scripts/homm3/analysis/od_build.py)
checks its size (4,521,984 bytes) and SHA-256 before use.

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
`0x00524dd0` from `src/Game/philai.cpp`:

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

- [Documentation index](docs/README.md), the
  [reconstruction-debt checklist](docs/todos/reconstruction_debt.md) and the
  [source cleanup review](docs/cleanup/README.md)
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
