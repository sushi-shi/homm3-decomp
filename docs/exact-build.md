# Building the original executable

[Source guide](README.md)

You do not need this to build or play the game. It is for checking that the
source is complete and correct: the result is the original `HEROES3.EXE`, byte
for byte. It works on Linux only.

## With Nix

```sh
nix run .#exact -- /path/to/HEROES3.EXE
```

The path is your English GOG executable, whose icon is part of the file. The
command writes two files to `build/exact/src/Game`:

- `HEROES3.EXE` is the game as the original linker wrote it in September
  2000. Its SHA-256 is
  `be59a0885795071b482ed02400a699497781d9ee684865ccde193d4f1447fc27`.
- `HEROES3-GOG.EXE` is the same file with the 461 bytes that differ in GOG's
  release: the CD check, the import table and leftovers of the copy
  protection ([full list](../cmake/gog-edits.tsv)). The build checks that it is
  identical to yours.

## Without Nix

Set up [the normal build](../README.md#build-without-nix) first. The compiler
and linker put times and folder names into the program, and the original build
used three compiler versions. These options repeat that:

| Option | What it is for |
| --- | --- |
| `HOMM3_REPRODUCIBLE=ON` | Uses the original folder names, line numbers and build times. |
| `HOMM3_FAKETIME_LIB` | [libfaketime](https://github.com/wolfcw/libfaketime), which makes the compiler and linker see the original date and time. The compiler makes up some names from the current time, and they decide where data ends up in the file. Most distributions have a package for it. |
| `HOMM3_MSVC5_DIR` | [Visual C++ 5.0 SP3](https://github.com/sushi-shi/gruntz-decomp/releases/tag/toolchain-vc50-sp3-r3), which compiled the Victor library. |
| `HOMM3_MSVC6_RTM_DIR` | The first release of Visual C++ 6.0, which compiled zlib. The archive on the toolchain page has only `bin`, so copy `include`, `lib`, `lib-rtm` and `mfc` from the SP3 toolchain next to it. |
| `HOMM3_MSVCRT` | `MSVCRT.DLL` from Visual C++ 6.0 SP3, also on the toolchain page. The linker runs on it, and it decides the order of the imports. |

```sh
cmake -S . -B build/exact -G Ninja -DHOMM3_REPRODUCIBLE=ON \
  -DHOMM3_MSVC_DIR=/path/to/VC98 \
  -DHOMM3_MSVC5_DIR=/path/to/VC5/VC \
  -DHOMM3_MSVC6_RTM_DIR=/path/to/VC6-RTM/VC98 \
  -DHOMM3_MSVCRT=/path/to/MSVCRT.DLL \
  -DHOMM3_FAKETIME_LIB=/path/to/libfaketime.so.1 \
  -DHOMM3_GAME_EXE=/path/to/HEROES3.EXE
cmake --build build/exact --target Heroes3
```
