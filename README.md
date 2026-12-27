# homm3-decomp: Shadow of Death 3.1, Simplified Chinese

This branch reconstructs the C++ source of the Simplified Chinese release of
Heroes III: The Shadow of Death, from July 2000. Almost all functions already
compile to the same machine code as the original. The finished program is not
identical yet. [Scores](docs/scores.md)

This release was shipped without compiler optimization, so its machine code
follows the original source closely. That made it the best evidence for the
source of [Complete 4.0](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0),
which shares its game code and tools with this branch. The game of Complete is
identical to its original now, so the work on this branch has ended.

**To play the game on Windows, Linux, the Mac or in the browser, use
[`new-world`](https://github.com/sushi-shi/homm3-decomp/tree/new-world). To read or build the source of Complete, use
[`source-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0).**

You need your own copy of the original program. The repository contains no game
files.

## Branches

```text
decomp-complete-4.0 - - + - -> decomp-sod-chs-3.1 (you are here)
    |                   :
    | export            + - -> decomp-loki-1.0
    v
source-complete-4.0
    |
    | merge
    v
engine-complete-4.0
    |
    | merge
    v
new-world
```

An **export** generates the whole branch from the one above it, so nobody edits
it by hand. A **merge** brings the new commits over. A dashed arrow shows where a
branch began; nothing is carried along it any more.

| Branch | Contents |
| --- | --- |
| [`decomp-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0) | The reconstruction of Complete 4.0, the English version that GOG sells, with its evidence and tools. The game is identical to the original. |
| [`source-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0) | The same source without the tools. It still builds the identical game. It is the repository's default branch. |
| [`engine-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0) | Small C++ improvements and optional bug fixes. The game plays the same, and saves and maps stay compatible. |
| [`new-world`](https://github.com/sushi-shi/homm3-decomp/tree/new-world) | Large refactors and the port to Windows, Linux, the Mac and the browser |
| `decomp-sod-chs-3.1` | The reconstruction of Shadow of Death 3.1, the Simplified Chinese version from July 2000. It helped to find the source of Complete. The work on it has ended. |
| [`decomp-loki-1.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-loki-1.0) | The reconstruction of the map editor in Loki's Linux version. It is identical to the original. |

A correction of the game belongs on [`decomp-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0).
[How changes move between branches](https://github.com/sushi-shi/homm3-decomp/blob/decomp-complete-4.0/docs/tooling/ripple.md)

## What is here

- [src/Game](src/Game) is the game. The random map generator is in
  [src/Editor](src/Editor), as in the original. The map editor and the campaign
  editor are only on `decomp-complete-4.0`.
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
git clone --branch decomp-sod-chs-3.1 https://github.com/sushi-shi/homm3-decomp
cd homm3-decomp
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

## License

The project's own source and tools are [CC0 1.0](LICENSE). Files with their
own notices, such as those in `vendor/`, keep their terms. The original
programs, the compilers and the game's data are not covered.

## Thanks

[NH3API](https://github.com/void2012/NH3API) documents many of the game's
structures and names.
