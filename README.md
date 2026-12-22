# homm3-decomp

C++ reconstruction of **Heroes of Might and Magic III Complete 4.0**
(New World Computing, 2000). We use the original Visual C++ 6.0 SP3 toolchain
under Wine and compare the results with the English GOG release.

**[Read or build the C++ source](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0)** ·
[Modernize the engine](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0) ·
[Work on the decompilation](#quickstart) · [Branch map](#branches)

## Match status

**The Complete game matches byte for byte.** Unmodified VC6 LINK puts the
code in the original order with zero swaps. The [release edits](config/retail/post-link-edits.tsv)
then reproduce the English GOG `HEROES3.EXE`.
[Build commands and both hashes](docs/reference/link-layout.md#complete-link-result-2026-12-19)

The [workaround index](docs/cleanup/levers.md#current-workarounds) links to
each source choice we kept only because VC6 needs it and explains why it
remains. A [second list](docs/cleanup/levers.md#forms-still-to-be-judged-2026-12-22)
holds forms that look fitted and still need evidence or a natural replacement.
The [list of unidentified fields](docs/todos/unresolved-data-fields.md#open-fields)
gives each field's offset and the evidence we still need to identify its purpose.

<!-- match-score:start -->

**Windows `HEROES3.EXE`: 100.00% matched (MAX)**

- Functions exact: 4,785 / 4,785 (100.0%)
- The current build matches **4,830 / 4,830 tracked functions**. The module score above excludes 45 tracked bodies counted separately in the code inventory.
- Linked executable: all 2,732,032 bytes match the original link (2026-12-19).

<details><summary>Details</summary>

Weighted by size over 2,000,564 bytes of code. CUR 4,785 exact (100.00%), HIST 4,785 exact (100.00%).

**Raw link compared with the original build on 2026-12-19.** The table compares bytes at the same file offsets. LINK merges the import tables into `.rdata`. The virtual size of `.data` includes `.bss`. The [release edits](config/retail/post-link-edits.tsv) record the changes between the original link and the shipped executable. Run `homm3 link` to link the current objects, then `homm3 link --post-link` to reproduce the released file.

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

**Both Complete editors match byte for byte with the original link order.**
The [map editor comparison](docs/reference/editor-link.md#map-editor-byte-match)
shows how to reproduce the result. The tables below also show what changes
when the linker chooses its own layout.

<details><summary>Chinese SoD and the two editors</summary>

These are separate programs. Each table shows its last recorded build.

<!-- od-match-score:start -->

**[Simplified Chinese SoD 3.1](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1#branches) (`/Od /ZI`, July 2000)**

- Current function matches (CUR) — 11,233 / 12,903 tracked definitions, including unpaired functions and version differences in the total.
- Exact in both SoD and Complete (CUR) — 3,297 functions, including 358 identified by position alone in SoD.
- Whole executable — byte identity has yet to be verified.

The [shared-source comparison](docs/reference/od-structure.md) sets aside 15 reviewed version differences. Of the remaining functions, 219 are unpaired and 2,099 are identified by position alone. Among the 12,669 paired functions, 11,237 reached an exact match (mean MAX 96.80%).

<!-- od-match-score:end -->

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

</details>

CUR measures the current build. MAX is the highest score for the current
source of each function. HIST records its best result across all revisions.
`homm3 status hist-gap` lists losses. `homm3 status last-exact NAME --diff`
shows changes since the last exact build.

## Branches

Choose a pull request base by the scope of the change. For example, recover
the original drawing code on decomp, simplify a clipping check on engine,
or replace the Windows rendering backend on New World. Source only accepts
[checked exports](docs/tooling/ripple.md).

| Branch | What goes here | Compatibility |
| --- | --- | --- |
| [`decomp-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0) | Reconstruction, evidence and matching tools | 100% identical game link. The release edits reproduce the GOG executable. |
| [`source-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0) | Read-only C++ export with matching annotations and most tooling removed | A fresh checkout must reproduce the same game link byte for byte. |
| [`engine-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0) | Small, hand-written C++ improvements, stronger types and steps toward C++17 | Preserve Complete behavior, bugs and file formats by default. Machine code may change. |
| [`new-world`](https://github.com/sushi-shi/homm3-decomp/tree/new-world) | Large-scale refactoring and cross-platform support | Preserve the original gameplay across platforms. |

```text
decomp --export--> source --merge--> engine --merge--> new-world
                                        |                  |
                                        +-- ERA*           +-- ERA*
                                        +-- HotA*          +-- HotA*
                                        +-- HD*            +-- HD*
```

An asterisk marks a planned branch. Engine can offer a narrowly scoped bug
fix behind an opt-in compile-time switch. The default build keeps the
original behavior. New World can reorganize entire subsystems while
keeping the same game rules.

<details><summary>Other decompilations</summary>

- [Simplified Chinese Shadow of Death 3.1](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1) preserves the July 2000 Windows game and its localization.
- [Loki 1.0](https://github.com/sushi-shi/homm3-decomp/tree/decomp-loki-1.0) covers the Linux map editor built with GCC 2.95.2.

Complete and Chinese SoD share fixes where the games agree.
The [version notes](docs/versions/sod-3.1-chs.md) track verified differences
and comparisons with the English SoD builds. The SoD scores above describe
the source on this branch.

</details>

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

Use Nix with flakes enabled. Supply the Complete, Dreamcast and Mac
executables and the pinned CodeWarrior tools. From the repository root,
initialize the toolchains and Wine, then compile a single unit.

```sh
nix develop .#build
gh auth login        # needed for the toolchain download
HOMM3_EXE=/absolute/path/to/HEROES3.EXE \
HOMM3_DREAMCAST_EXE=/absolute/path/to/H3.EXE \
HOMM3_MAC_EXE=/absolute/path/to/Heroes_III_raw.pef \
HOMM3_MAC_TOOLCHAIN=/absolute/path/to/CodeWarrior/tools \
  homm3 init
homm3 build --fast philai
```

To reproduce the game, compile the objects, link them and apply the release
edits in that order. The last command checks the resulting executable against
your GOG copy. To run it, use the data and DLLs from your installation.

```sh
ninja objects
homm3 link
homm3 link --post-link
```

The raw link is `build/exe/HEROES3.candidate.EXE`. The release step writes a
separate `build/exe/HEROES3.shipped.EXE`. Run `homm3 link` again after changing
objects, since the release step uses the existing candidate.

Retail inputs, the toolchain, Wine state and generated reports stay in ignored
`build/`. The shell also provides clangd and keeps `compile_commands.json` up
to date for editors.

## Improve a function

For a source improvement, compare the code with the native evidence, then
rebuild its unit to check the match. This example uses `0x00524dd0` from
`src/Game/philai.cpp`.

```sh
homm3 status functions
homm3 sema disasm 0x00524dd0
homm3 dreamcast show 0x00524dd0
homm3 dreamcast asm 0x00524dd0 --blocks
homm3 build --fast philai
homm3 sema diff 0x00524dd0 --summary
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

Names come first from the game's own releases with symbols (Dreamcast,
Linux, Mac). Where those are silent, about 130 names (key codes, creature
flags, combat actions, magic terrains and dialog types) follow
[NH3API](https://github.com/void2012/NH3API).
