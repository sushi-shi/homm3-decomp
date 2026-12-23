# Match scores

[Documentation](README.md)

How much of each original program the source reproduces. `homm3 status
update --write-readme` writes the figures.

- **CUR** is the score of the current build.
- **MAX** is the best score of a function's current source. It can be higher
  than CUR, because the compiler's output for one function also depends on the
  code around it.
- **HIST** is the best score any version of the function has had.

`homm3 status hist-gap` lists functions that were better before, and
`homm3 status last-exact NAME --diff` shows what changed in one of them.

## Heroes III Complete

<!-- match-score:start -->

**Windows `HEROES3.EXE`: 100.00% matched (MAX)**

- Functions exact: 4,785 / 4,785 (100.0%)
- The current build matches **4,830 / 4,830 tracked functions**. The module score above excludes 45 tracked bodies counted separately in the code inventory.
- Linked executable: all 2,732,032 bytes match the original link (2026-12-19).

<details><summary>Details</summary>

Weighted by size over 2,000,564 bytes of code. CUR 4,785 exact (100.00%), HIST 4,785 exact (100.00%).

**Raw link compared with the original build on 2026-12-19.** The table compares bytes at the same file offsets. LINK merges the import tables into `.rdata`. The virtual size of `.data` includes `.bss`. The [release edits](../config/retail/post-link-edits.tsv) record the changes between the original link and the shipped executable. Run `homm3 link` to link the current objects, then `homm3 link --post-link` to reproduce the released file.

| Segment    |       Identical bytes | Identical | Raw size (retail / ours) | Virtual size (retail / ours) |
| :--------- | --------------------: | --------: | -----------------------: | ---------------------------: |
| `headers`  |         4,096 / 4,096 |      100% |            4,096 / 4,096 |                              |
| `.text`    | 2,330,624 / 2,330,624 |      100% |    2,330,624 / 2,330,624 |        2,328,058 / 2,328,058 |
| `.rdata`   |     139,221 / 139,221 |      100% |        147,456 / 147,456 |            145,692 / 145,692 |
| `.data`    |     212,992 / 212,992 |      100% |        212,992 / 212,992 |            323,168 / 323,168 |
| `.rsrc`    |       36,864 / 36,864 |      100% |          36,864 / 36,864 |              33,784 / 33,784 |
| `.idata`   |         8,235 / 8,235 |      100% |            8,235 / 8,235 |                              |
| whole file | 2,732,032 / 2,732,032 |      100% |    2,732,032 / 2,732,032 |                              |

| Module       | Units |  Functions exact MAX | Fuzzy MAX |
| :----------- | ----: | -------------------: | --------: |
| `game`       |   123 | 3997 / 3997 (100.0%) |   100.00% |
| `rmg`        |     6 |   370 / 370 (100.0%) |   100.00% |
| `network`    |     4 |   280 / 280 (100.0%) |   100.00% |
| `zlib-1.1.3` |    14 |     69 / 69 (100.0%) |   100.00% |
| `codec`      |     4 |     43 / 43 (100.0%) |   100.00% |
| `victor`     |    12 |     26 / 26 (100.0%) |   100.00% |

The code inventory records separate checks for library and compiler-generated code. The Verified column shows the last recorded checks for each category.

| Category              | Functions | Verified | Code (B) | Status                                   | How verified                                                                                          |
| :-------------------- | --------: | -------: | -------: | :--------------------------------------- | :---------------------------------------------------------------------------------------------------- |
| `Platform libraries`  |       912 |      912 |  110,461 | library, verified                        | bytes and relocations equal pinned library members (config/retail/runtime-functions.tsv)              |
| `EH unwind funclets`  |     5,125 |    4,624 |   53,151 | compiler-generated, verified with parent | parent's `.text$x` COMDAT: bytes and every relocation target (library parents: their library section) |
| `init/cleanup thunks` |     1,174 |    1,164 |   95,354 | compiler-generated, verified             | source-emitted CRT bodies, bytes and named relocations                                                |
| `import thunks`       |        27 |       26 |      162 | linker-generated, verified               | `FF 25` through a named IAT slot (and the pinned import library where one exists)                     |

</details>

<!-- match-score:end -->

## Simplified Chinese Shadow of Death 3.1

The figures are for the source on this branch. The game has
[a branch of its own](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1).

<!-- od-match-score:start -->

**[Simplified Chinese SoD 3.1](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1#branches) (`/Od /ZI`, July 2000)**

- Current function matches (CUR) — 11,233 / 12,903 tracked definitions, including unpaired functions and version differences in the total.
- Exact in both SoD and Complete (CUR) — 3,297 functions, including 358 identified by position alone in SoD.
- Whole executable — byte identity has yet to be verified.

The [shared-source comparison](reference/od-structure.md) sets aside 15 reviewed version differences. Of the remaining functions, 219 are unpaired and 2,099 are identified by position alone. Among the 12,669 paired functions, 11,237 reached an exact match (mean MAX 96.80%).

<!-- od-match-score:end -->

## Map editor

<!-- h3maped-match-score:start -->

**GOG Complete map editor `h3maped.exe`: 100.00% matched (MAX)**

- Functions exact: 6,160 / 6,160 (100.0%)
- The current build matches **6,273 / 6,273 tracked functions**. The module score above excludes 113 tracked bodies counted separately in the code inventory.
- Linked executable: the stock link lays these objects out differently from retail, and that stays as it is: 331 breaks in code order; 4 bytes of data with no retail counterpart; 836 uninitialized statics at the wrong address; 37 differing padding bytes; section sizes 304 bytes off in total; `.bss` 32 bytes off. Last linked 2026-12-20; byte figures per section are in the details.
- Forced link (retail's order imposed on the same objects, `homm3 --image h3maped link --forced`): identical to retail.

<details><summary>Details</summary>

Weighted by size over 821,517 bytes of code. CUR 6,160 exact (100.00%), HIST 6,160 exact (100.00%).

**Linked executable vs retail** (the candidate linked 2026-12-20): each PE segment byte for byte at the same file offset, so a size or position difference anywhere shifts every byte behind it; `.idata` is the import tables LINK merges into `.rdata`, and `.data`'s virtual size includes `.bss`. Function-level scores are above.

| Segment    |     Identical bytes | Identical | Raw size (retail / ours) |    Virtual size (retail / ours) |
| :--------- | ------------------: | --------: | -----------------------: | ------------------------------: |
| `headers`  |       4,092 / 4,096 |    99.90% |            4,096 / 4,096 |                                 |
| `.text`    |  45,433 / 1,236,992 |     3.67% |    1,236,992 / 1,236,992 | 1,236,494 / 1,236,222 (differs) |
| `.rdata`   |   245,990 / 295,399 |    83.27% |        307,200 / 307,200 |               304,046 / 304,046 |
| `.data`    |    64,957 / 126,976 |    51.16% |        126,976 / 126,976 |     206,312 / 206,280 (differs) |
| `.rsrc`    |   458,752 / 458,752 |      100% |        458,752 / 458,752 |               458,248 / 458,248 |
| `.idata`   |     11,801 / 11,801 |      100% |          11,801 / 11,801 |                                 |
| whole file | 831,025 / 2,134,016 |    38.94% |    2,134,016 / 2,134,016 |                                 |

| Module       | Units |  Functions exact MAX | Fuzzy MAX |
| :----------- | ----: | -------------------: | --------: |
| `game`       |   164 | 5543 / 5543 (100.0%) |   100.00% |
| `rmg`        |     6 |   481 / 481 (100.0%) |   100.00% |
| `zlib-1.1.3` |    12 |     56 / 56 (100.0%) |   100.00% |
| `codec`      |     4 |     54 / 54 (100.0%) |   100.00% |
| `victor`     |    12 |     26 / 26 (100.0%) |   100.00% |

The code inventory records separate checks for library and compiler-generated code. The Verified column shows the last recorded checks for each category.

| Category              | Functions | Verified | Code (B) | Status                                   | How verified                                                                                          |
| :-------------------- | --------: | -------: | -------: | :--------------------------------------- | :---------------------------------------------------------------------------------------------------- |
| `Platform libraries`  |     2,578 |    2,578 |  259,416 | library, verified                        | bytes and relocations equal pinned library members (config/retail/runtime-functions.tsv)              |
| `EH unwind funclets`  |     4,394 |    4,394 |   47,687 | compiler-generated, verified with parent | parent's `.text$x` COMDAT: bytes and every relocation target (library parents: their library section) |
| `init/cleanup thunks` |     3,706 |    3,698 |   82,062 | compiler-generated, verified             | source-emitted CRT bodies, bytes and named relocations                                                |
| `import thunks`       |        13 |       13 |       78 | linker-generated, verified               | `FF 25` through a named IAT slot (and the pinned import library where one exists)                     |

**Data:** 2,774 / 16,670 referenced data objects claimed (placements and the image's own `DATA()` claims).

</details>

<!-- h3maped-match-score:end -->

## Campaign editor

<!-- h3ccmped-match-score:start -->

**GOG Complete campaign editor `h3ccmped.exe`: 100.00% matched (MAX)**

- Functions exact: 1,609 / 1,609 (100.0%)
- The current build matches **1,610 / 1,610 tracked functions**. The module score above excludes 1 tracked body counted separately in the code inventory.
- Linked executable: the stock link lays these objects out differently from retail, and that stays as it is: 75 breaks in code order; 10 uninitialized statics at the wrong address; 20 differing padding bytes; section sizes 48 bytes off in total; `.bss` 32 bytes off. Last linked 2026-12-14; byte figures per section are in the details.
- Forced link (retail's order imposed on the same objects, `homm3 --image h3ccmped link --forced`): identical to retail.

<details><summary>Details</summary>

Weighted by size over 265,949 bytes of code. CUR 1,609 exact (100.00%), HIST 1,609 exact (100.00%).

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

The code inventory records separate checks for library and compiler-generated code. The Verified column shows the last recorded checks for each category.

| Category              | Functions | Verified | Code (B) | Status                                   | How verified                                                                                          |
| :-------------------- | --------: | -------: | -------: | :--------------------------------------- | :---------------------------------------------------------------------------------------------------- |
| `Platform libraries`  |     2,332 |    2,332 |  234,759 | library, verified                        | bytes and relocations equal pinned library members (config/retail/runtime-functions.tsv)              |
| `EH unwind funclets`  |     1,624 |    1,367 |   16,589 | compiler-generated, verified with parent | parent's `.text$x` COMDAT: bytes and every relocation target (library parents: their library section) |
| `init/cleanup thunks` |       472 |      164 |    5,662 | compiler-generated, verified             | source-emitted CRT bodies, bytes and named relocations                                                |
| `import thunks`       |        13 |       13 |       78 | linker-generated, verified               | `FF 25` through a named IAT slot (and the pinned import library where one exists)                     |

**Data:** 3,766 / 9,374 referenced data objects claimed (placements and the image's own `DATA()` claims).

</details>

<!-- h3ccmped-match-score:end -->
