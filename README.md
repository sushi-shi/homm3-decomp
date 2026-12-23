# homm3-decomp: Shadow of Death 3.1, Simplified Chinese

This branch reconstructs the C++ source of the Simplified Chinese release of
Heroes III: The Shadow of Death, from July 2000. Almost all functions already
compile to the same machine code as the original. The finished program is not
identical yet. [Scores](docs/scores.md)

This release was shipped without compiler optimization, so its machine code
follows the original source closely. That makes it the best evidence for the
source of [Complete 4.0](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0),
the main branch of this project, which shares its game code and tools with this
one.

You need your own copy of the original program. The repository contains no game
files.

## What is here

- [src/Game](src/Game) is the game. The random map generator is in
  [src/Editor](src/Editor), as in the original. The map editor and the campaign
  editor are only on the main branch.
- [What this release does differently](docs/versions/sod-3.1-chs.md), such as
  line wrapping and text entry in Chinese.
- [config/od_baseline.tsv](config/od_baseline.tsv) has the score of every
  function.

In the source, `OD_ADDRESS(address, size)` is a function's place in this
release and `VA(address, size)` its place in Complete.

## Getting started

You need [Nix](https://nixos.org/download) with flakes enabled, the
[compiler](https://github.com/sushi-shi/homm3-decomp/releases/tag/toolchain-vc6-sp3)
and the [original `Heroes3.exe`](#pinned-executables).

```sh
export HOMM3_TOOLCHAIN=/path/to/homm3-toolchain-vc6-sp3   # the folder with msvc
export HOMM3_OD_BUILD_DIR=/path/to/sod                    # the folder with Heroes3.exe
nix develop .#build
```

## Working on a function

```sh
homm3 odbuild score textntry
```

This compiles `src/Game/textntry.cpp` and compares its functions
with the original. The scores of a single file can differ a little from the
full list, because some functions are recognized by their neighbors.

`homm3 build` compares with Complete instead and needs that program too.

## Pinned executables

| File | Size | SHA-256 |
| --- | --- | --- |
| `Heroes3.exe` | 4,521,984 bytes | `7f6d7ba781e51fb7f9121388f351588b15ebc8d0a3febcc44144d151ccebe207` |

## Branches

Shared game code and tools are changed on
[`decomp-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0)
first and then carried here. To read, build or change the game itself, use
[`source-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0).

## License

The project's own source and tools are [CC0 1.0](LICENSE). Files with their
own notices, such as those in `vendor/`, keep their terms. The original
programs, the compilers and the game's data are not covered.

## Thanks

[NH3API](https://github.com/void2012/NH3API) documents many of the game's
structures and names.
