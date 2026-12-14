# Heroes of Might and Magic III Complete - reconstructed source

This tree is generated from the `decomp-complete-4.0` branch of the
byte-matching reconstruction by `homm3 clean`. It holds the same C++ with the
reconstruction machinery resolved away: address and delinker annotations,
claim-only carcass blocks, the Classic Mac reference arms, the clang analysis
arms, compiler-steering pragmas and the comments that record reconstruction
evidence. What remains is what the pinned Visual C++ 6.0 SP3 compiler sees
when it builds the retail objects, with the comments that explain the game:
what code, fields, constants and tables mean, the original program's bugs
(`Retail bug:`), and a `// fall through` on every `case` that runs into the
next.

Three comment headings mark notes about the program's history, each on one
line so `grep -rn` finds them all:

- `Retail bug:` - wrong behaviour the released game has, reproduced on
  purpose;
- `Dead in retail (<why>; <witness>):` - code the original source had that
  the released program never runs, kept as code. `<why>` is `never read`
  (a store or local nothing reads), `never called` (a function the linker
  drops), `never reached` (a branch no input takes), `never used` (data no
  code touches), `redundant` (a repeat of what is already there) or `debug
  build only`; the witness says whether only the older unoptimized SoD 3.1
  build shows it, or whether the Complete program confirms it;
- `SoD 3.1 (replaced in Complete):` - how the SoD 3.1 build did something
  Complete does differently; history only, no code.

Do not edit this tree or its branch by hand: it is a pure function of the
matching tree. Every change belongs upstream, in the matching source or the
generator (`scripts/homm3/clean`, documented in `docs/tooling/clean-source.md`
on the decomp branch).

Layout:

- `src/Game/`, `src/Editor/`, `src/CampaignEditor/`, `src/ResourceManager/`
  and `include/` - the game (`HEROES3.EXE`), the map editor (`h3maped.exe`),
  the campaign editor (`h3ccmped.exe`) and the editors' `Libraries` archive,
  with the shared sources all three compile, and each program's resource
  script;
- `vendor/` - third-party SDK headers (Bink, Smacker, Miles, IFC), zlib
  1.1.3 verbatim with their licence notices, and the Victor image library;
- the build descriptions, all generated from the same per-unit data:
  `src/Heroes3.dsw` and a `.dsp` per project (Visual C++ 6), `src/Heroes3.sln`
  and a `.vcxproj` per project (current Visual Studio), `CMakeLists.txt`,
  `cmake/` and a `CMakeLists.txt` per project (CMake and Ninja);
- `tools/retail_inputs.py` - rebuilds the build's binary inputs from your own
  copies of the programs: the icons, bitmaps and cursors the resource scripts
  name, where the scripts name them (`src/Game/heroes3.ico`, and `res/`
  beside each editor's script as AppWizard laid out an MFC project:
  `src/Editor/res/MapEditor.ico`, `src/CampaignEditor/res/Toolbar.bmp`), and
  the vendor import libraries under `retail/`. Git ignores all of them.

## Building

Every unit compiles with its own recovered compiler profile (`/O1` or `/O2`,
`/Gr`, `/Op`, the precompiled header and so on differ from unit to unit) and
every program links with its recovered library line. Built with Visual C++
6.0 SP3, the objects carry the code of the decomp branch's byte-matching
build (docs/tooling/clean-source.md there lists the few differences).

What you supply:

- **Visual C++ 6.0 with Service Pack 3** (`VC98`: `bin`, `include`, `lib`,
  `mfc/include`, `mfc/lib`; the editors link MFC 4.2 statically from
  `nafxcw.lib`). An RTM installation needs SP3's MFC files ahead of its own
  (`HOMM3_MSVC_OVERLAYS` below).
- **The DirectX SDK headers and libraries** of the time (`ddraw.h`,
  `dsound.h`, `dplay.h`, `dinput.h`, `ddraw.lib`, `dxguid.lib`; the DirectX 7
  SDK of September 1999 was used), installed over or ahead of the toolchain's
  own.
- **Your GOG Complete 4.0 `HEROES3.EXE`, `h3maped.exe` and `h3ccmped.exe`.**
  The tree carries no binary of the retail programs: `tools/retail_inputs.py`
  (Python 3, standard library) rebuilds from them the icons, bitmaps and
  cursors the resource scripts name, beside the scripts, and into `retail/`
  the import libraries of the vendor DLLs the game uses (Miles `mss32`,
  Smacker `smackw32`, Bink `binkw32`, `IFC20`), whose SDK libraries are not
  in the tree either. The vendor DLLs themselves ship with the game. It
  refuses an executable whose size or SHA-256 is not the pinned GOG
  Complete 4.0 build's (`--no-check` accepts it anyway).
- Optionally the compilers retail used for two archives: Visual C++ 5.0 SP3
  for Victor (`HOMM3_MSVC5_DIR`) and Visual C++ 6.0 RTM for zlib
  (`HOMM3_MSVC6_RTM_DIR`). Without them both compile with Visual C++ 6.0
  SP3; only the CMake build under Wine can select them.

### CMake and Ninja

On Linux, with `wine`, `python3`, CMake 3.20 or later and Ninja
(`cmake/vc6-wine.cmake` runs the Visual C++ tools under Wine and is selected
on its own):

```sh
cmake -G Ninja -S . -B build/cmake \
      -DHOMM3_MSVC_DIR=/path/to/VC98 \
      -DHOMM3_GAME_EXE=/path/to/HEROES3.EXE \
      -DHOMM3_H3MAPED_EXE=/path/to/h3maped.exe \
      -DHOMM3_H3CCMPED_EXE=/path/to/h3ccmped.exe
cmake --build build/cmake
```

On Windows, from a Visual C++ 6.0 command prompt (`VCVARS32.BAT`, with the
DirectX SDK on `INCLUDE` and `LIB`), the same without `HOMM3_MSVC_DIR`. A
program whose executable is not given is not built. The programs are
`build/cmake/src/Game/HEROES3.EXE`, `src/Editor/h3maped.exe` and
`src/CampaignEditor/h3ccmped.exe`. Cache variables: `HOMM3_MSVC_OVERLAYS`
(directories with `include/` and `lib/` searched ahead of the toolchain's
MFC), `HOMM3_MSVC5_DIR`, `HOMM3_MSVC6_RTM_DIR`, `HOMM3_RETAIL_DIR` (where
the rebuilt import libraries go, default `build/cmake/retail`; the resource
files go beside their scripts), `HOMM3_LINK_MAP` (a
`.map` beside each program) and `HOMM3_CHECK_EXECUTABLES` (off accepts
executables other than the pinned GOG builds).

### Opening the projects in Visual C++ 6 or Visual Studio

The projects list the icons, bitmaps and cursors of each program under
`Resource Files`, but a fresh checkout does not have them, so the resource
step fails until you rebuild them from your own executables (any subset of
the three; a program whose executable you leave out cannot be built):

```sh
python3 tools/retail_inputs.py --game HEROES3.EXE --h3maped h3maped.exe --h3ccmped h3ccmped.exe
```

This writes `src/Game/heroes3.ico`, `src/Editor/res/` and
`src/CampaignEditor/res/` (where the resource scripts name the files) and
the game's vendor import libraries into `retail/imports/` (where its
project's linker looks for them). Then open the projects as below.

### Visual C++ 6

Open `src/Heroes3.dsw` in Developer Studio and build the `Win32 Release`
configuration of `Heroes3`, `Map Editor` or `Campaign Editor`, or from a
command prompt: `msdev src\Heroes3.dsw /MAKE "Heroes3 - Win32 Release"`. The
workspace has the projects of the original (`Game`, `Editor`,
`CampaignEditor`, `ResourceManager`) and two that retail linked as prebuilt
archives, `Victor` and `zlib`.

### Current Visual Studio

`src/Heroes3.sln` and its `.vcxproj` files are the Visual C++ 6 projects
converted (`src/Heroes3.upgrade.md` lists what had no exact equivalent).
They describe the same build with the same rebuilt inputs, but a current
compiler and MFC do not accept Visual C++ 6 code unchanged: the solution is
a starting point for porting, not a working build, and never the retail
object code.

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
