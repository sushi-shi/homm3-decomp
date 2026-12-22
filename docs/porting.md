# Porting

New World is moving the game from Win32 to other hosts: first 32-bit
Linux, then the browser (wasm32), maybe Android later. Each port must
play the same game as Complete. That means the same random sequence,
file formats, saved games and network messages. The Win32 builds (VC6
and clang-cl) stay as they are.

So far the resource layer runs on i686 Linux. zlib, all of
[ResourceManager](../src/ResourceManager) and a small platform layer
build with the host's GCC or Clang and its C++ standard library. A
headless test reads an installed game's archives.

## Layering

```text
include/Platform/            interfaces called by shared game code
include/Platform/Win32Shim/  temporary <windows.h> and Microsoft runtime names
src/Platform/                portable implementations
src/Platform/Posix/          the POSIX backend
src/Platform/Win32Shim/      definitions behind the shim
tests/posix/                 tests of the POSIX build
cmake/posix.cmake            the POSIX build (HOMM3_PLATFORM=POSIX)
```

Shared game code is still built by VC6. It calls the interfaces in
VC6-era C++. Files that only the POSIX build compiles may use C++17.

- [File.h](../include/Platform/File.h): `platform::openFile` and
  `platform::resolvePath`. The game writes paths the Windows way, for
  example `.\DATA\h3bitmap.lod` for `Data/H3bitmap.lod`. The POSIX
  backend turns backslashes into slashes. Then it matches each path
  component in its directory. An exact match wins; otherwise the one
  entry that differs only in ASCII case is used. A missing or ambiguous
  component keeps the spelling it was given, so new files can be
  written. On Windows both functions are the C runtime's own, inline,
  so no extra unit is compiled.
- [Random.h](../include/Platform/Random.h): `platform::msvcRand` and
  `platform::msvcSrand`. This is the generator of the Microsoft runtime
  that the game links (`/MT`): the same multiplier and increment,
  `RAND_MAX` 0x7fff, one state per thread, starting at seed 1. The game
  does not call it yet. On Windows the runtime's own `rand` is the same
  generator.

The POSIX build puts `include/Platform/Win32Shim` first on the include
path, so `platform.h` finds its `<windows.h>`. It also includes
`msvcrt.h` ahead of every shared source. A use stays on the shim when
POSIX has the same contract, or when its interface belongs to a later
milestone. It moves to an interface when the host needs a policy that
Windows did not.

| Use | Where | Route |
| --- | --- | --- |
| `fopen` of a game path | `lodfile.cpp`, `resourcemanager.cpp` | `platform::openFile`: needs case and separator handling |
| `stricmp`, `_strcmpi` | `csprite.cpp`, `lodfile.cpp`, `resourcemanager.cpp` | shim: folds A to Z in the C locale and returns the byte difference, as VC6 does. LOD directories are sorted this way |
| `_fullpath`, `_MAX_PATH` | `ResourceManager::SetPath` | shim: lexical only; `openFile` fixes case later |
| `__min`, `__max`, `__cdecl` | bitmap and palette code, the LOD sort and cache key comparisons | shim macros |
| `RGBQUAD`, `BITMAPINFOHEADER`, `HBITMAP`, `WINAPI`, `MAX_PATH` | `palette.cpp`, `pcx.h`, picture constructors | shim, with 32-bit Windows layouts |
| `MessageBoxA`, `GetForegroundWindow` | missing-resource reports | shim: prints `caption: text` to stderr. The report interface comes with the window milestone |
| `HANDLE`, `SetFilePointer`, `ReadFile` | sound archives (`resourcemanager_archive.h`) | shim: fails as for an invalid handle. Only `smackmgr.cpp` opens these handles; the audio milestone replaces them |
| Victor `pcxinfo`, `loadpcx` and friends | loose `.pcx` files in the data folder | shim that stops the program with a message. Victor needs GDI; archive pictures do not use it |

Two shared-source edits were needed for the host library:
`TSpreadsheetResource`'s destructor took a vector iterator as a raw
pointer, which only VC6's STL allows, and `font.h` got the
`<string>` include it relied on. zlib stays unmodified: gzio.c defines
its own `errno`, and [zlib_errno.h](../src/Platform/Posix/zlib_errno.h)
gives that variable a separate name, as on Windows.

The game sources are compiled with `-fsigned-char -fwrapv
-fno-strict-aliasing` to keep what they assume of VC6 on x86. The build
is 32-bit: CMake adds `-m32` on a 64-bit compiler and stops if that
cannot link.

## Build and test on Linux

```sh
HOMM3_DATA=/path/to/Heroes3 nix run .#linux -- -j4
```

This configures, builds and tests the `linux` preset in `build/linux`
with nixpkgs' i686 GCC. Arguments go to the build step. Without Nix,
use a multilib GCC or Clang and CMake 3.20 or newer:

```sh
nix develop .#linux                 # or a host with g++-multilib
export HOMM3_DATA=/path/to/Heroes3
cmake --preset linux
cmake --build --preset linux
ctest --preset linux
```

`HOMM3_DATA` names the installation or its `Data` folder. It is read
when CMake configures; to change it, configure again. Without it the
two resource tests are skipped. `nix build .#checks.x86_64-linux.linux`
builds in the sandbox and runs the tests that need no data.

| Test | Checks |
| --- | --- |
| `platform` | `msvcRand` against the runtime's published first values for seeds 1 and 0, wrapping, per-thread state; path resolution; the `stricmp` and `_fullpath` shims |
| `resources` | every archive: entry count, directory CRC-32, CRC-32 over all expanded members; `GENRLTXT.TXT`, `ARRAYTXT.TXT`, `CRTRAITS.TXT`, `ARTRAITS.TXT` with their first rows; `game.pal`, an 8-bit and a 24-bit picture, `bigfont.fnt`, and `radar.def` when the sprite archives are present |
| `resources_repeatable` | two runs print the same bytes |

## Where the game calls `rand`

These calls must use `platform::msvcRand` on hosts whose `rand`
differs. The game seeds through `SRand` in `misc.cpp`, using network
command seeds (`command.cpp`), `SetupCombat`'s x and y (`cmbtmgr.cpp`),
the player for the puzzle map (`game.cpp`) and the clock
(`singleselectionwindow.cpp`).
`kbwin.cpp` calls `srand` directly in `WM_CREATE`. Most draws go through
`Random` and `SRandom` in `misc.cpp`, which have about 190 callers.

| File | Direct calls |
| --- | --- |
| `src/Game/misc.cpp` | `Random`, `SRand`, `SRandom` |
| `src/Game/singleselectionwindow.cpp` | 5, random map settings |
| `src/Game/seerhut.cpp` | 4 |
| `src/Game/army.cpp`, `cmbtmgr.cpp` | 2 each |
| `src/Game/town.cpp`, `game.cpp`, `kb.cpp`, `kbwin.cpp` | 1 each |
| `src/Editor/rmg.cpp` (also in the game) | 52, seeded by `srand(m_randomSeed)` |
| `src/Editor/rmg_terrain.cpp`, `rmg_support.cpp` (also in the game) | 5, 1 |
| map editor only: `NewMapDlg.cpp`, `GUIGameObject.cpp`, `GameMap.cpp`, `MapEditor.cpp` | 5, 2, 1, `srand(GetTickCount())` |

## 32-bit assumptions met so far

- `font::TFontSpec` is read from a `.fnt` file with `sizeof`. It holds
  five pointers and `unsigned long` fields.
- `SpriteDataHeader` is copied from DEF bytes with `sizeof`. It holds two
  pointer fields.
- The shim's `DWORD` and `LONG` are `long`, as on 32-bit Windows.
- `byteorder.h` assumes little-endian data.
- File sizes come from `ftell` into `int`.

## Next milestones

1. Window, input and drawing under SDL3, with input replay and a
   screenshot hook for headless checks.
2. Audio (Miles) and video (Smacker, Bink).
3. The browser: wasm32 with Asyncify, saves in IndexedDB and
   preloaded data.
4. Remove the Win32 shim. Move its remaining uses behind interfaces.
5. Sanitizers and a ledger of retail bugs they find.
6. Languages: an in-game switch fed by published translations.
7. Network play.

## Open questions

- How long must `new-world` compile with VC6? Shared code is still
  C++98 with VC6's library: `std::auto_ptr`, `throw()` specifications and
  iterator assumptions. libc++ (Emscripten, the Android NDK) removes
  `auto_ptr` in C++17 unless `_LIBCPP_ENABLE_CXX17_REMOVED_AUTO_PTR` is
  defined.
- Floating point. VC6 code runs on x87 at Windows' default 53-bit
  precision. i686 GCC uses x87 at 64 bits by default, and wasm uses IEEE
  single and double. About 30 game files use `float` or `double`;
  compare their results before gameplay depends on them.
- `ResourceManager::Open` opens archives `rb+`, so read-only data (a
  package, the Nix store) fails to open. Should the port open them
  read-only?
- Loose PCX files: port Victor's reader, or write a small one?
- glibc's `_FORTIFY_SOURCE`, which distribution compilers enable,
  turns some silent overflows of the original into aborts.
- Case matching covers the whole absolute path and ASCII letters only.
  Localized installations with non-ASCII file names would need byte-exact
  names.
- `rand` keeps per-thread state. The game also runs a mouse thread
  (`singleselectionwindow.cpp`); a port with different threads must
  keep each thread's sequence.
