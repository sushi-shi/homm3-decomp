# Heroes of Might and Magic III — The Shadow of Death 3.1

This branch reconstructs the **Simplified Chinese release** of
`Heroes3.exe` from July 2000. We compile the C++ source with Visual C++ 6.0
SP3 under Wine and compare it with the original executable, one function
at a time. The repository contains no game binaries or assets.

## Branches

```text
decomp-complete-4.0 -----------------> decomp-loki-1.0
    |
    +-----------------------+-----------------------+
    |                       |                       |
    v                       v                       v
decomp-sod-chs-3.1      source-complete-4.0     rust-hota-rmg
(you are here)
```

- [`decomp-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0#branches) — Complete 4.0 `HEROES3.EXE` (Sep 2000), VC6 SP3
- [`decomp-loki-1.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-loki-1.0#branches) — Loki Linux 1.0 map editor `h3maped`, GCC 2.95.2
- [`decomp-sod-chs-3.1`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1#branches) — Simplified Chinese Shadow of Death 3.1 `Heroes3.exe` (July 2000), VC6 `/Od /ZI`, targeting every function and the full incrementally linked executable
- [`source-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0#branches) — the same Complete 4.0 sources (game, map editor, campaign editor) as ordinary C++, generated from `decomp-complete-4.0` by `homm3 clean`
- [`rust-hota-rmg`](https://github.com/sushi-shi/homm3-decomp/tree/rust-hota-rmg#branches) — the random map generator ported to Rust, with HotA's generator changes

This branch is game-only: its [VC6 workspace](src/Game/Heroes3.dsw) contains
just the game project. The game calls the C++ random map generator directly,
so its [source files](src/Editor) keep their original paths. Shared game code
and analysis tools stay in sync with `decomp-complete-4.0`.

The [version notes](docs/versions/sod-3.1-chs.md) document differences in
Chinese line wrapping, text entry, Conflux Grail spells and other behavior.

## Match status

<!-- od-match-score:start -->

**[Simplified Chinese SoD 3.1](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1#branches) (`/Od /ZI`, July 2000)**

- Current function matches (CUR) — 12,762 / 12,868 tracked definitions, including unpaired functions and version differences in the total.
- Exact in both SoD and Complete (CUR) — 4,544 functions, including 336 identified by position alone in SoD.
- Whole executable — not identical to the original yet. Left to fix: incremental jumps 7 off; 2,563 jumps out of the original's table order; 290 breaks in code order; 62,610 bytes of original code not emitted; 62,302 bytes of code with no original counterpart; 237,144 differing bytes in placed code; 13,199 address fields in placed code reaching other targets; 1,513 differing bytes in placed data; 1,808 address fields in placed data reaching other targets; 16 differing header fields; 231 Rich header counts off; 6 import table differences; 4 differing resource payloads; section sizes 6,160 bytes off in total. Last linked 2026-12-14 (`homm3 odbuild link`, compared by `homm3 odbuild exe-diff`).

The [shared-source comparison](docs/reference/od-structure.md) sets aside 11 reviewed version differences; 40 more match through this branch's version hunks and count below. Of the remaining functions, 24 are unpaired and 1,782 are identified by position alone. Among the 12,833 paired functions, 12,767 reached an exact match (mean MAX 99.86%).

The linked candidate against the original, each PE segment byte for byte at the same file offset (a size or position difference shifts every byte behind it), the original's no-CD edits reverted to LINK's bytes:

| Segment    |     Identical bytes | Identical |      Raw size (original / ours) |  Virtual size (original / ours) |
| :--------- | ------------------: | --------: | ------------------------------: | ------------------------------: |
| `headers`  |       3,757 / 4,096 |    91.72% |                   4,096 / 4,096 |                                 |
| `.text`    | 500,170 / 3,854,336 |    12.98% |           3,854,336 / 3,854,336 | 3,852,319 / 3,850,982 (differs) |
| `.rdata`   |   147,988 / 307,200 |    48.17% |               307,200 / 307,200 |     305,869 / 305,941 (differs) |
| `.data`    |   122,975 / 151,552 |    81.14% |               151,552 / 151,552 |     283,692 / 283,532 (differs) |
| `.idata`   |      5,015 / 12,288 |    40.81% |                 12,288 / 12,288 |       11,890 / 11,786 (differs) |
| `.rsrc`    |     30,942 / 40,960 |    75.54% |       40,960 / 45,056 (differs) |       40,841 / 41,052 (differs) |
| `.reloc`   |    28,041 / 151,552 |    18.50% |               151,552 / 151,552 |     149,365 / 149,185 (differs) |
| whole file | 838,888 / 4,521,984 |    18.55% | 4,521,984 / 4,526,080 (differs) |                                 |

<!-- od-match-score:end -->

The [function ledger](config/od_baseline.tsv) records comparisons with
relocation fields masked and identified call targets checked. In the
[source](src/Game), `OD_ADDRESS(address, size)` gives the virtual address
of a SoD function body and its length in bytes. `VA` gives the corresponding
Complete address and length. We leave uncertain addresses unclaimed.

## Compare a function on Linux

You need Nix with flakes enabled, the VC6 SP3 toolchain and your own copy
of the Simplified Chinese executable. Point `HOMM3_TOOLCHAIN` at the
directory containing `msvc/` and `HOMM3_OD_BUILD_DIR` at the directory
containing `Heroes3.exe`.

```sh
export HOMM3_TOOLCHAIN=/path/to/homm3-toolchain-vc6-sp3
export HOMM3_OD_BUILD_DIR=/path/to/sod-chs-2000
nix develop .#build
homm3 odbuild score textntry
```

This compiles the text entry module with `/Od /ZI` and compares its functions
with SoD. Pairing uses other available objects, so results from a single
module can differ from the full ledger. The default `homm3 build` still uses
the Complete profile. Comparisons against Complete also require that executable.

| File | Bytes | SHA-256 |
| --- | ---: | --- |
| `Heroes3.exe` | 4,521,984 | `7f6d7ba781e51fb7f9121388f351588b15ebc8d0a3febcc44144d151ccebe207` |

## License and credits

The project's source and tools are available under [CC0 1.0](LICENSE).
Third-party files retain their own licenses. The dedication excludes game
binaries, assets and compilers. Thanks to [NH3API](https://github.com/void2012/NH3API)
for documenting game structures and names.
