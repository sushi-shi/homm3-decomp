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

**Windows `HEROES3.EXE`: 99.86% matched (MAX)**

- Functions exact: 4,733 / 4,785 (98.9%); 10 non-exact proven equivalent
- Linked executable: 10.30% of the file identical to retail at the same offsets (281,360 / 2,732,032 bytes; file size equal, sizes differ: .text, .rdata, .data), linked 2026-12-07; per segment in the details

<details><summary>Details</summary>

Weighted by size over 2,000,564 bytes of code. CUR 4,725 exact (99.85%), HIST 4,741 exact (99.88%).

**Linked executable vs retail** (the candidate linked 2026-12-07): each PE segment byte for byte at the same file offset, so a size or position difference anywhere shifts every byte behind it; `.idata` is the import tables LINK merges into `.rdata`, and `.data`'s virtual size includes `.bss`. Retail is compared as LINK wrote it: the edits made to the shipped file after linking are reverted. They are listed one by one, with the evidence for LINK's byte, in [config/retail/post-link-edits.tsv](config/retail/post-link-edits.tsv): header fields, the SafeDisc marker, the no-CD patch of three functions, bytes appended behind `.text` and the version resource, and the import tables' DLL-name spelling, zeroed hints, descriptor timestamps and one orphan name. `homm3 link --post-link` applies them to the candidate to make the shipped file. Function-level scores are above.

| Segment    |     Identical bytes | Identical | Raw size (retail / ours) |    Virtual size (retail / ours) |
| :--------- | ------------------: | --------: | -----------------------: | ------------------------------: |
| `headers`  |       3,844 / 4,096 |    93.85% |            4,096 / 4,096 |                                 |
| `.text`    |  81,815 / 2,330,624 |     3.51% |    2,330,624 / 2,330,624 | 2,328,058 / 2,327,482 (differs) |
| `.rdata`   |    66,380 / 139,221 |    47.68% |        147,456 / 147,456 |     145,692 / 145,596 (differs) |
| `.data`    |    90,745 / 212,992 |    42.60% |        212,992 / 212,992 |     323,168 / 323,072 (differs) |
| `.rsrc`    |     36,864 / 36,864 |      100% |          36,864 / 36,864 |                 33,784 / 33,784 |
| `.idata`   |       1,712 / 8,235 |    20.79% |            8,235 / 8,235 |                                 |
| whole file | 281,360 / 2,732,032 |    10.30% |    2,732,032 / 2,732,032 |                                 |

| Module        | Units | Functions exact MAX | Fuzzy MAX |
| :------------ | ----: | ------------------: | --------: |
| `game`        |   123 | 3961 / 3997 (99.1%) |    99.87% |
| `rmg`         |     6 |   354 / 370 (95.7%) |    99.59% |
| `network`     |     4 |  280 / 280 (100.0%) |   100.00% |
| `zlib-1.1.3`  |    14 |    69 / 69 (100.0%) |   100.00% |
| `codec`       |     4 |    43 / 43 (100.0%) |   100.00% |
| `victor`      |    13 |    25 / 25 (100.0%) |   100.00% |
| `victor_flip` |     1 |      1 / 1 (100.0%) |   100.00% |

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

<!-- od-match-score:start -->

**Second target, the unoptimized Chinese SoD 3.1 build (/Od /ZI): 9,060 / 11,503 paired functions exact, 94.39% (MAX)** — 2,263 exact both here and in retail, 1,926 retail-exact functions differ here (structure leads); 1,207 unpaired, 1,984 paired by place alone, 8 reviewed SoD 3.1 changes apart ([od-structure](docs/reference/od-structure.md)).

<!-- od-match-score:end -->

<!-- h3maped-match-score:start -->

**GOG Complete map editor `h3maped.exe`: 99.88% matched (MAX)**

- Functions exact: 6,128 / 6,161 (99.5%); 6 non-exact proven equivalent
- Linked executable: 37.96% of the file identical to retail at the same offsets (810,156 / 2,134,016 bytes; file size equal, sizes differ: .text, .rdata, .data), linked 2026-12-07; per segment in the details

<details><summary>Details</summary>

Weighted by size over 821,520 bytes of code. CUR 6,106 exact (99.86%), HIST 6,128 exact (99.93%).

**Linked executable vs retail** (the candidate linked 2026-12-07): each PE segment byte for byte at the same file offset, so a size or position difference anywhere shifts every byte behind it; `.idata` is the import tables LINK merges into `.rdata`, and `.data`'s virtual size includes `.bss`. Function-level scores are above.

| Segment    |     Identical bytes | Identical | Raw size (retail / ours) |    Virtual size (retail / ours) |
| :--------- | ------------------: | --------: | -----------------------: | ------------------------------: |
| `headers`  |       4,087 / 4,096 |    99.78% |            4,096 / 4,096 |                                 |
| `.text`    |  41,959 / 1,236,992 |     3.39% |    1,236,992 / 1,236,992 | 1,236,494 / 1,236,974 (differs) |
| `.rdata`   |   214,321 / 295,399 |    72.55% |        307,200 / 307,200 |     304,046 / 304,086 (differs) |
| `.data`    |    88,110 / 126,976 |    69.39% |        126,976 / 126,976 |     206,312 / 206,408 (differs) |
| `.rsrc`    |   458,752 / 458,752 |      100% |        458,752 / 458,752 |               458,248 / 458,248 |
| `.idata`   |      2,927 / 11,801 |    24.80% |          11,801 / 11,801 |                                 |
| whole file | 810,156 / 2,134,016 |    37.96% |    2,134,016 / 2,134,016 |                                 |

| Module        | Units | Functions exact MAX | Fuzzy MAX |
| :------------ | ----: | ------------------: | --------: |
| `game`        |   164 | 5531 / 5544 (99.8%) |    99.91% |
| `rmg`         |     6 |   461 / 481 (95.8%) |    99.69% |
| `zlib-1.1.3`  |    12 |    56 / 56 (100.0%) |   100.00% |
| `codec`       |     4 |    54 / 54 (100.0%) |   100.00% |
| `victor`      |    13 |    25 / 25 (100.0%) |   100.00% |
| `victor_flip` |     1 |      1 / 1 (100.0%) |   100.00% |

Library and compiler-generated code (outside the scores; each function verified against what produced it):

| Category              | Functions | Verified | Code (B) | Status                                   | How verified                                                                                          |
| :-------------------- | --------: | -------: | -------: | :--------------------------------------- | :---------------------------------------------------------------------------------------------------- |
| `Platform libraries`  |     2,577 |    2,490 |  259,413 | library, verified                        | bytes and relocations equal pinned library members (config/retail/runtime-functions.tsv)              |
| `EH unwind funclets`  |     4,394 |      518 |   47,687 | compiler-generated, verified with parent | parent's `.text$x` COMDAT: bytes and every relocation target (library parents: their library section) |
| `init/cleanup thunks` |     3,706 |    1,039 |   82,062 | compiler-generated, verified             | source-emitted CRT bodies, bytes and named relocations                                                |
| `import thunks`       |        13 |       13 |       78 | linker-generated, verified               | `FF 25` through a named IAT slot (and the pinned import library where one exists)                     |

**Data:** 2,763 / 16,671 referenced data objects claimed (placements and the image's own `DATA()` claims).

</details>

<!-- h3maped-match-score:end -->

<!-- h3ccmped-match-score:start -->

**GOG Complete campaign editor `h3ccmped.exe`: 100.00% matched (MAX)**

- Functions exact: 1,609 / 1,609 (100.0%)
- Linked executable: 58.70% of the file identical to retail at the same offsets (711,689 / 1,212,416 bytes; file size equal, sizes differ: .text), linked 2026-12-09; per segment in the details

<details><summary>Details</summary>

Weighted by size over 265,949 bytes of code. CUR 1,607 exact (100.00%), HIST 1,609 exact (100.00%).

**Linked executable vs retail** (the candidate linked 2026-12-09): each PE segment byte for byte at the same file offset, so a size or position difference anywhere shifts every byte behind it; `.idata` is the import tables LINK merges into `.rdata`, and `.data`'s virtual size includes `.bss`. Function-level scores are above.

| Segment    |     Identical bytes | Identical | Raw size (retail / ours) | Virtual size (retail / ours) |
| :--------- | ------------------: | --------: | -----------------------: | ---------------------------: |
| `headers`  |       4,094 / 4,096 |    99.95% |            4,096 / 4,096 |                              |
| `.text`    |    57,557 / 548,864 |    10.49% |        548,864 / 548,864 |  547,530 / 547,514 (differs) |
| `.rdata`   |   103,760 / 112,197 |    92.48% |        122,880 / 122,880 |            119,736 / 119,736 |
| `.data`    |   134,187 / 135,168 |    99.27% |        135,168 / 135,168 |            176,520 / 176,520 |
| `.rsrc`    |   401,408 / 401,408 |      100% |        401,408 / 401,408 |            397,416 / 397,416 |
| `.idata`   |     10,683 / 10,683 |      100% |          10,683 / 10,683 |                              |
| whole file | 711,689 / 1,212,416 |    58.70% |    1,212,416 / 1,212,416 |                              |

| Module       | Units |  Functions exact MAX | Fuzzy MAX |
| :----------- | ----: | -------------------: | --------: |
| `game`       |    44 | 1486 / 1486 (100.0%) |   100.00% |
| `zlib-1.1.3` |    12 |     56 / 56 (100.0%) |   100.00% |
| `codec`      |     3 |     41 / 41 (100.0%) |   100.00% |
| `victor`     |    12 |     26 / 26 (100.0%) |   100.00% |

Library and compiler-generated code (outside the scores; each function verified against what produced it):

| Category              | Functions | Verified | Code (B) | Status                                   | How verified                                                                                          |
| :-------------------- | --------: | -------: | -------: | :--------------------------------------- | :---------------------------------------------------------------------------------------------------- |
| `Platform libraries`  |     2,332 |    2,267 |  234,759 | library, verified                        | bytes and relocations equal pinned library members (config/retail/runtime-functions.tsv)              |
| `EH unwind funclets`  |     1,624 |    1,367 |   16,589 | compiler-generated, verified with parent | parent's `.text$x` COMDAT: bytes and every relocation target (library parents: their library section) |
| `init/cleanup thunks` |       472 |      164 |    5,662 | compiler-generated, verified             | source-emitted CRT bodies, bytes and named relocations                                                |
| `import thunks`       |        13 |       13 |       78 | linker-generated, verified               | `FF 25` through a named IAT slot (and the pinned import library where one exists)                     |

**Data:** 3,760 / 9,375 referenced data objects claimed (placements and the image's own `DATA()` claims).

</details>

<!-- h3ccmped-match-score:end -->

Scores satisfy CUR ≤ MAX ≤ HIST. Editing a function resets its MAX to its new
CUR; HIST above MAX marks a lost peak worth recovering (`homm3 status hist-gap`
lists them; `homm3 status last-exact NAME --diff` shows what changed since).

## Branches

```text
decomp-complete-4.0 (you are here) ----> decomp-loki-1.0
    |---- homm3 clean ----> source-complete-4.0
    `---- Rust port ------> rust-hota-rmg
```

- [`decomp-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0#branches) — Complete 4.0 `HEROES3.EXE` (Sep 2000), VC6 SP3
- [`source-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0#branches) — the same Complete 4.0 sources (game, map editor, campaign editor) as ordinary C++, generated from `decomp-complete-4.0` by `homm3 clean`
- [`decomp-loki-1.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-loki-1.0#branches) — Loki Linux 1.0 map editor `h3maped`, GCC 2.95.2
- [`rust-hota-rmg`](https://github.com/sushi-shi/homm3-decomp/tree/rust-hota-rmg#branches) — the random map generator ported to Rust, with HotA's generator changes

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
