# Immersion Foundation Classes 2.0 (IFC20.dll 2.0.3)

`orig/` is the unmodified header set of Immersion's IFC 2.0 SDK, the release
whose runtime is IFC20.dll 2.0.3 (`RelNotes.txt`: "IFC Version 2.0.2", Dec.
28, 1999; the DLL's version resource reads 2.0.3). `include/` is the copy the
project compiles against. It differs in two lines:

- `ImmBaseTypes.h.patch`: the SDK spells its include of `FeelitAPI.h` as
  `"FeelitApi.h"`, which a case-sensitive file system does not find (VC6
  under Wine does; the Clang tooling does not).
- `IFCErrors.h.patch`: `CIFCErrors::SetErrorHandling` is `__cdecl`, as
  IFC20.dll exports it. The game is compiled with `/Gr`. Visual C++ 6.0
  expands the function inline. A current compiler calls the DLL.

Nothing else is changed.

`ForceFeedback.cpp`, the adventure map window and `game.cpp` compile against
these headers without a source change (forcefeedback 35/35 and
adventuremapwindow 40/40 exact; in `game`, `game::TransmitSaveGame`,
0x4cafd0, measures exact with them, where two instructions stood swapped
before, and no other function moves). They replace a class surface that had
been reconstructed
from the DLL's layouts over the IFC 2.2.11 headers of the Jedi Academy source
release, which is no longer kept here.

## Source

The Logitech WingMan Force Feedback Mouse SDK CD carries the whole SDK:
<https://archive.org/details/wingman-sdk>, `WINGMAN_SDK.iso` (13,617,152
bytes, SHA-256
`166374cd703891c6421f8f80fd90f44b9e9215d9a32ef582ed8a6f1cbc5cf412`). Nothing
of it was executed; the files were read out of the ISO.

| file on the CD | bytes | SHA-256 |
|---|---:|---|
| `IFC dll/IFC20.dll` (2.0.3, PE timestamp 2000-01-06) | 135,168 | `e8c2afa0e2a19cd21d03685fd6f18a025160c598ae93a9770a124f2a389e3846` |
| `IFC lib/IFC20.lib` | 113,756 | `8e45de1788da5493752ede9d0224327fb324d5396cc17688846895a07c56cbe4` |
| `IFC Headers/IFC.h` | 1,900 | `69166f966af8145b10facfcdfd332cee92de235f304ac4189fa44e9c61147759` |
| `IFC Headers/ImmEnclosure.h` | | `aab5b49fd8fa440f7de8280ea186b7ce8ddcdb60cbb8e10bdb6d43616b3b27e5` |
| `IFC Headers/ImmEffect.h` | | `cb5980a38513332d5fea5a06e6c5f694634a0963d05d72552a4fa39b4ee657b2` |
| `IFC Headers/ImmCompoundEffect.h` | | `0e4234d55540c0bc469be3dc5153a4a498d1d15e75e7df551c0eb4b5f2e11eb3` |
| `IFC Headers/ImmProjects.h` | | `c41691b744be76557e2b938128eb2847c160fea0842cc667a66bd83a02be8f70` |
| `IFC Headers/ImmMouse.h` | | `f34c69a9897c04f787c52f9a3f1da3eadad6725626b9a11af525fbcf8cfa2e93` |
| `IFC Headers/ImmDevice.h` | | `fd53e38899edf9689ec5017e15b6da679262821002d25ad94ad8ddda307155cd` |

All 25 headers of `IFC Headers/` are here under their own names (CRLF, as
shipped). The same IFC20.dll ships with the game: the copy in archive.org's
`heroes3-pl-retro-portable` (`Heroes of Might and Magic III/IFC20.dll`) has
the same SHA-256.

## The runtime and its import library

- `exports.tsv` is IFC20.dll's export-name table: 323 names, sorted, ordinal
  = index + 1; 309 C++ members, then `_DllMain@12` and thirteen `_IFR...`
  functions. `kind` is the import type IFC20.lib gives the name (19 data: the
  two `CIFCErrors` statics and seventeen vftables). The game's 26 imports
  stand in it at the hints of the retail import table.
- `config/retail/imports/ifc20.def` is that table's C++ part; the link's
  import library is built from it (`homm3.build.import_libraries`), not from
  the vendor's file.
- The vendor's IFC20.lib holds the 323 short import members, the import
  descriptor, null descriptor and null thunk with `@comp.id` 4/8168 (LINK
  6.00 RTM, the linker `config/retail/import-libraries.tsv` reads off the
  game's Rich header), and one object, `FeelitGuid.obj` (`@comp.id` 11/8168,
  `.rdata` only: the effect GUIDs). The game does not load that object (its
  11/8168 count equals the candidate's).
