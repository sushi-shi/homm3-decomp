# homm3-decomp

This repository reconstructs the C++ source of Heroes of Might and Magic III
Complete 4.0 from the released Windows programs. Built with the original
compiler, the game is identical to the English GOG release, byte for byte. The
map editor and the campaign editor are too, once the linker is given the
[original order of their parts](docs/reference/editor-link.md).

This branch, `decomp-complete-4.0`, is where that work happens. It has the
source with the original addresses, the evidence behind it and the tools that
compare it with the originals.

**To play the game on Windows, Linux, the Mac or in the browser, use
[`new-world`](https://github.com/sushi-shi/homm3-decomp/tree/new-world). To read or build the source, use
[`source-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0).**

You need your own copies of the original programs. The repository contains no
game files.

## Branches

```text
decomp-complete-4.0 (you are here) - - + - -> decomp-sod-chs-3.1
    |                                  :
    | export                           + - -> decomp-loki-1.0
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
| `decomp-complete-4.0` | The reconstruction of Complete 4.0, the English version that GOG sells, with its evidence and tools. The game is identical to the original. |
| [`source-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0) | The same source without the tools. It still builds the identical game. It is the repository's default branch. |
| [`engine-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0) | Small C++ improvements and optional bug fixes. The game plays the same, and saves and maps stay compatible. |
| [`new-world`](https://github.com/sushi-shi/homm3-decomp/tree/new-world) | Large refactors and the port to Windows, Linux, the Mac and the browser |
| [`decomp-sod-chs-3.1`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1) | The reconstruction of Shadow of Death 3.1, the Simplified Chinese version from July 2000. It helped to find the source of Complete. The work on it has ended. |
| [`decomp-loki-1.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-loki-1.0) | The reconstruction of the map editor in Loki's Linux version. It is identical to the original. |

A fix made here follows the solid arrows and reaches the branches below.
[How changes move between branches](docs/tooling/ripple.md)

## Getting started

You need [Nix](https://nixos.org/download) with flakes enabled and these files:

| Variable | File |
| --- | --- |
| `HOMM3_EXE` | `HEROES3.EXE` from the English GOG release |
| `HOMM3_DREAMCAST_EXE` | `H3.EXE` from the Dreamcast version. It still has its debug symbols. |
| `HOMM3_MAC_EXE` | `Heroes_III_raw.pef` from the Mac version |
| `HOMM3_MAC_TOOLCHAIN` | The folder with the CodeWarrior tools |

```sh
git clone --branch decomp-complete-4.0 https://github.com/sushi-shi/homm3-decomp
cd homm3-decomp
nix develop .#build
gh auth login        # for the compiler download
export HOMM3_EXE=/path/to/HEROES3.EXE
export HOMM3_DREAMCAST_EXE=/path/to/H3.EXE
export HOMM3_MAC_EXE=/path/to/Heroes_III_raw.pef
export HOMM3_MAC_TOOLCHAIN=/path/to/CodeWarrior/tools
homm3 init
```

Then build the game and compare it with yours:

```sh
ninja objects
homm3 link               # build/exe/HEROES3.candidate.EXE, as the original linker wrote it
homm3 link --post-link   # build/exe/HEROES3.shipped.EXE, with GOG's changes
```

The second file must be identical to your GOG executable, and the command
checks that. Everything it writes is in `build/`, which Git ignores.

## Working on a function

Most functions have a claim such as `VA(0x00524dd0, ...)` with the address of
the original. To compare one with the original, look at what is known about
it, change the source and rebuild its file:

```sh
homm3 sema disasm 0x00524dd0            # the original machine code
homm3 dreamcast show 0x00524dd0         # names, types and lines from the Dreamcast version
homm3 build --fast philai               # compile src/Game/philai.cpp and score it
homm3 sema diff 0x00524dd0 --summary    # what still differs
```

`homm3 status functions` lists the scores, and `homm3 mac show 0x00524dd0`
shows the Mac version of a function. The full method is in
[AGENTS.md](AGENTS.md).

## Documentation

- [All pages](docs/README.md)
- [Match scores](docs/scores.md)
- [Source written only to please the compiler](docs/cleanup/levers.md), which
  still needs a natural form
- [Fields whose purpose is unknown](docs/todos/unresolved-data-fields.md#open-fields)

## Pinned executables

The tools accept only these versions and check size and SHA-256, which are in
[config/project.toml](config/project.toml).

| File | Version | Compiler |
| --- | --- | --- |
| `HEROES3.EXE` | Complete 4.0, English, GOG, September 2000 | Visual C++ 6.0 SP3 |
| `h3maped.exe`, `h3ccmped.exe` | The editors of the same release | Visual C++ 6.0 SP3, MFC 4.2 |
| `H3.EXE` | Dreamcast, August 2000 | SH-4, with CodeView symbols |
| `Heroes_III_raw.pef` | Mac, December 2000 | CodeWarrior for PowerPC |
| `Heroes3.exe` | Shadow of Death 3.1, Simplified Chinese, July 2000 | Visual C++ 6.0, unoptimized. Set `HOMM3_OD_BUILD_DIR` to its folder. |

## License

The project's own source and tools are [CC0 1.0](LICENSE). Files with their
own notices, such as those in `vendor/`, keep their terms. The original
programs, the compilers and the game's data are not covered.

## Thanks

Most names come from versions of the game that were released with symbols, for
Dreamcast, Linux and Mac. About 130 names that those do not have follow
[NH3API](https://github.com/void2012/NH3API).
