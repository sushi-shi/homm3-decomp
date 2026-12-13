# Heroes of Might and Magic III — The Shadow of Death 3.1

This branch reconstructs the **Simplified Chinese release** of
`Heroes3.exe` from July 2000. We compile the C++ source with Visual C++ 6.0
SP3 under Wine and compare it with the original executable, one function
at a time. The repository contains no game binaries or assets.

## Branches

- **`decomp-sod-chs-3.1`** is this game-only branch. Its [VC6 workspace](src/Game/Heroes3.dsw)
  contains just the game project. The game calls the C++ random map generator
  directly, so its [source files](src/Editor) keep their original paths.
- [`decomp-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0#branches)
  targets English Complete 4.0 and includes the Windows map and campaign editors.
  We keep shared game code and analysis tools in sync across the two branches.
- [`decomp-loki-1.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-loki-1.0#branches)
  targets the Loki Linux map editor.

The [version notes](docs/versions/sod-3.1-chs.md) document differences in
Chinese line wrapping, text entry, Conflux Grail spells and other behavior.

## Match status

<!-- od-match-score:start -->

**[Simplified Chinese SoD 3.1](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1#branches) (`/Od /ZI`, July 2000)**

- Current function matches (CUR) — 11,140 / 12,885 tracked definitions, including unpaired functions and version differences in the total.
- Exact in both SoD and Complete (CUR) — 3,255 functions, including 362 identified by position alone in SoD.
- Whole executable — byte identity has yet to be verified.

The [shared-source comparison](docs/reference/od-structure.md) sets aside 14 reviewed version differences. Of the remaining functions, 258 are unpaired and 2,112 are identified by position alone. Among the 12,613 paired functions, 11,136 reached an exact match (mean MAX 96.69%).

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
