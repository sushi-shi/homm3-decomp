# Heroes III Windows builds: catalogue and clues

Lane OX, 2026-12-07. Every Windows release of Heroes of Might and Magic III
that could be identified, in chronological order, with the binaries each one
contains, who linked them, and whether we have them. Retail GOG Complete 4.0
stays the only byte target; everything here is evidence.

Nothing was executed. Images were read through HTTP range requests (ISO
9660 and raw MODE1/MODE2 2352-byte images) or streamed once through
archive.org's archive view; InstallShield 5/6/7 cabinets were unpacked by a
reader written for this lane (`iscab.py`), GOG installers by innoextract.
Every binary kept is in `/home/sheep/src/homm3-orig/versions/<name>/`
with a `SOURCE.txt` (item, file, URL, date, SHA-256), next to the earlier
editor set in `/home/sheep/src/homm3-orig/editors/`. Scripts:
`/tmp/nix-shell.i0TcMj/claude-1000/s/808502094157/scratchpad/OX/` (`ia.py`
archive access, `pull.py` image/cabinet extraction, `pe2.py` PE survey,
`table.py`, `fncmp.py` + `disc2.py` function matching against Complete,
`summ.py`); raw comparison output in `cmp/*.json`.

## Headlines

Round 2 (later the same day) added, in order of value:

- **An unoptimized build of the game.** The Simplified Chinese SoD 3.1
  `Heroes3.exe` (`v/sod-chs-2000`, 2000-07-18, localizer tree
  `D:\Source_Code`, VC6 RTM) is a `/Od` link with incremental linking and
  the debug CRT: about 10,000 functions, nothing inlined, nothing
  discarded. It names `CImmEnclosure::ChangeParameters` in an unreferenced
  forcefeedback wrapper (0x535570 -> 0x5351c0), a strong candidate for the
  IFC20 import Complete's link dropped.
- **Four 3DO product links of Complete's source state in five minutes on
  2000-09-08**: SoD 3.2 (00:50:34), Complete (00:52:05), AB 2.2 (00:54:11),
  RoE 1.4 (00:55:07), all now readable (the official updates were applied
  under Wine; SoD 3.2's output is SafeDisc, an unwrapped copy is readable).
  The Exp 2 tree's ladder SoD 3.0 / AB 2.1 / SoD 3.1 / SoD 3.2 is complete.
- **Windows HD Edition** (`v/hd-windows-steam-2015`): VS2012, an RSDS
  record naming `HOMM3 2.0.pdb` (not shipped), 262 RTTI types, 1,158
  `src\*.cpp` assert/log paths; plus the original MFC map editor rebuilt
  with VS2012 (861 RTTI types). Both are SteamStub-wrapped (code encrypted).
- Japanese RoE 1.1J is readable. Japanese AB is packed. The Simplified
  Chinese [original discs](#chinese-discs-and-chronicles) supply readable
  RoE 1.1 and AB 2.0 games alongside the older packed copies.
- Heroes Chronicles: all eight executables (`C:\Dev\HChron\Game`), six on
  Complete's toolchain and two (2001) on a later VC6 back end (8799).
- CD Projekt's 1999 RoE 1.2 exists as a delta only; the German RoE 1.2 and
  SoD 3.1 links stay encrypted (the redump images keep SafeDisc's bad-sector
  signature, but no key derivation is documented).

Round 1:

1. **No PDB, MAP, DBG or CodeView record exists in any 1999-2004 Windows build found.** (The 2015 HD Edition names a PDB path; the PDB itself is not shipped.)
   Every PE has an empty debug directory, no COFF symbol table, and no
   `.pdb`/`.map`/`.dbg` file is on any disc or in any cabinet listing
   (checked for all images: US, German, Italian, Russian, Taiwanese, Polish,
   Czech, French, EU, demo, Chronicles).
2. **Symbols do exist outside Windows: the HD Edition Android port.**
   `libhomm3.so` (Ubisoft/DotEmu 2015, ARM, an RoE-era copy of the original
   source) keeps its dynamic symbol table: 7,187 defined symbols, 5,494
   functions with full C++ signatures, 765 of them weak (inline functions and
   template bodies emitted out of line, i.e. header-inline helpers with their
   original names and parameter types), plus globals (`gpAdvManager`,
   `gTownNames`, ...). 2,495 function names coincide with our game bindings.
   Secured in `versions/hd-android-1.1.6/`. The iOS 1.2.0 binary is stripped
   (13 symbols).
3. **The localization kits were real source drops, and most localized
   executables are recompiles.** Build paths in the binaries (anonymous
   namespace names, `__FILE__` of `Remote.cpp`/`WINGRAPH.CPP`) identify ten
   different source trees besides 3DO's `C:\Dev\Heroes 3*`:
   Buka `D:\Users\const\MyProjects\HeroesIII` (1999), Italy
   `F:\H3 Sources\Source\Source new`, Germany `D:\heroes3\main`, Taiwan
   `D:\H3\DEVSRC`, the French-speaking localizer `G:\3DO\...` (German and
   French SoD 3.1 kits, the German RoE 1.3 and French AB 2.1 patch trees, the
   French AB editors' "Lockit Addon"), Buka 2000 `C:\hero3.prj\Source_Code`,
   China `D:\Source_Code`, CD Projekt `J:\wawka\heroes\SourceCode`
   (2002 and 2004) and Buka 2003 `E:\Users\igorl\VSS\HMM\HMM3\Source`.
4. **Three compiler generations and two optimisation settings are covered.**
   VC6 RTM (8168) builds of the whole game (Buka SoD 2000, all RoE builds),
   SP3 (8447, Complete's own), SP5 (8966: CD Projekt 2002, Buka 2003) and SP6
   (9782: CD Projekt 2004). The RoE demo and all four 1999 localizer RoE
   builds (Buka, Italian, German, Taiwanese) were compiled **without frame
   pointers** (about 5% of functions open with `push ebp; mov ebp,esp`
   against 76-78% in every 3DO retail build and in Complete), so their
   projects used plain `/O2` where 3DO's used `/Oy-`.
5. **Unprotected copies exist for nearly every SafeDisc release.** US SoD
   3.0, AB 2.0, German RoE 1.2, German SoD 3.1 and the EU Complete disc ship
   SafeDisc 1 loaders whose `.icd` has encrypted `.text`/`.data` (entropy
   8.0; `.rdata` and `.rsrc` are clear). The same or equivalent code is
   available unprotected: the AB 2.0 link as an unwrapped copy on the US
   disc (`crack/h3blade.exe`), Complete's link three times (Czech
   Collector's, US Platinum, GOG), and the SoD-era source as French SoD 3.1,
   French AB 2.1 and German RoE 1.3, all built with Complete's own SP3
   toolchain.
6. **3DO's AB 2.2 game, linked two minutes after Complete from the same
   tree, is on the Hungarian AB disc** (`v/ab-2.2-hu/H3Blade.exe`,
   2000-09-08 00:54:11, unprotected). Of 5,428 functions paired with
   Complete, 5,112 are identical with addresses masked; the call-list
   differences are all AB-product `#ifdef`s (no force feedback, fewer
   cheats).
7. **No build keeps out of line a helper that Complete inlines.**
   Every build compiled with Complete's SP3 (and the RTM Buka SoD) keeps
   Complete's helper boundaries exactly; the SP5/SP6 rebuilds inline *more*
   (`advManager::UpdateScreen` into `DoAdvCommand`, `map::insert` into
   `ResourceManager::GetSprite`). In the campaign editor
   `TScenario::_TImpl::setMap` is byte-identical in every SP3 build back to
   AB 2.0 (1999-08) and differs in one `jb`/`jl` in the RTM builds: its
   source and register assignment are settled, and the RTM Buka SoD copy
   (0x408d50) is a second exact target. Different anonymous-namespace
   compile seconds give eight more ground-truth layout samples for the
   `.bss`/emission-order model (details below).
8. **None of the three dropped link items of link-layout.md appears in any
   build.** The French SoD's extra IFC21 imports come from the IFC 2.1
   headers; the extra `GetFileAttributesA` in SoD-product builds is the
   gamecontext install check, present in 3DO's own SoD 3.1 and absent from
   AB 2.2, so Complete's source removed it.

## Chronological catalogue

Dates are the PE TimeDateStamps (UTC) of the binaries, not street dates.
"Link" says who produced the code: **3DO** (New World Computing's own
link), **recompile** (a different compile and link of the source by a
localizer or publisher), **same link** (3DO's bytes, possibly patched or
SafeDisc-wrapped). Status: **have** (path under `homm3-orig/`),
**available** (archive.org item, not fetched), **not found**.
`v/` = `/home/sheep/src/homm3-orig/versions/`, `e/` = `.../editors/`.

| date | release | publisher / language | binaries (FileVersion, TimeDateStamp) | link | status |
|---|---|---|---|---|---|
| 1999-02-17 | RoE 1.0 | 3DO, US English | HEROES3.EXE 1.0 (02-17 00:38, `C:\h3src\Game`); h3maped 1.00 (02-16) | 3DO, VC6 RTM, `/Oy-` | have `v/roe-1.0-us`, `e/roe-1.0` (item `Heroes_III_New_World_Computing_1999`; also `homm3cc`) |
| 1999-03-06 | RoE demo ("MSDemo") | 3DO, English | h3demo.exe 1.0 (03-06, `f:\H3SRC\MSDemo`) | 3DO, RTM, **no frame pointers** | have `v/roe-demo-1999` (items `h3demo`, `HeroesOfMightAndMagicIiiTheRestorationOfErathia`, same installer) |
| 1999-03-17 | RoE "1.001" | Buka, Russian | HEROES3.EXE 1.001 (03-17, `D:\Users\const\MyProjects\HeroesIII\Game`); h3maped 1.001 | recompile, RTM, no frame pointers | have `v/roe-ru-buka-1999`, `e/ru-buka-roe-1999` (item `heroes-3_202207`) |
| 1999-03-24 | RoE 1.1 | 3DO, US English | HEROES3.EXE 1.1 (03-24, `E:\heroes3\Game`); h3maped 1.10 (03-18) | 3DO, RTM, `/Oy-` | have `v/roe-1.1-us`, `e/roe-1.1` (item `homm3cc`). Same bytes: Spanish CloneCD (`heroesofmightandmagiciiispanishclonecdbyblad`), editor on Millennium Edition disc 3 and the Polish 2007 RoE disc |
| 1999-04-16 | RoE 1.1 | Italian | HEROES3.EXE 1.1 (04-16, `F:\H3 Sources\Source\Source new\Game`); h3maped 1.10 (04-15) | recompile, RTM, no frame pointers | have `v/roe-it-1999`, `e/roe-it-1999` (item `HeroesOfMightAndMagicIII`) |
| 1999-05-06 | RoE 1.1 | German | Heroes3.exe 1.1 (05-06, `D:\heroes3\main\Game`); h3maped 1.10 (`D:\heroes3\test\Editor`) | recompile, RTM, no frame pointers | have `v/roe-de-1999`, `e/de-roe-1999` (item `h3_german`, `roe/Heroes3.bin`) |
| 1999 | RoE | CD Projekt, Polish (first edition) | unknown | probably recompile | not found (the 2007 Polish RoE disc carries a 2002 rebuild) |
| 1999 (patches) | RoE 1.2, 1.3, 1.4 | 3DO, US | game 1.2-1.4 only as RTPatch deltas (`h310to14.exe` ... `h313to14.exe`); h3maped 1.20 (1999-09-17) reconstructed earlier under Wine | 3DO | patches have `e/_downloads/patches` (item `h310to14`); RoE 1.4 game produced in round 2 (`v/roe-1.4-us`); 1.2/1.3 game exes not found |
| 1999-09-01 | AB 2.0 | 3DO, US/EU English (German disc identical) | h3blade.exe SafeDisc loader + H3BLADE.icd 2.0 (09-01 23:00, encrypted); third-party unwrapped `crack/h3blade.exe` (same link, `C:\heroes3_expansion`, `.newimps` section); h3bmaped 2.00, h3camped 2.00 (09-02, `C:\Dev\Heroes 3 Exp 1`); unblade.dll | 3DO, RTM+SP3 (141 C++ objects 8447) | have `v/ab-2.0-us`, `e/ab-2.0` (item `heroes-3-armageddons-blade`; `h3_german` `ab/H3_BLADE.bin`) |
| 1999-09-30 | RoE 1.1 | Traditional Chinese (Taiwan) | HEROES3.EXE 1.1 (09-30, `D:\H3\DEVSRC\Game`); h3maped 1.10 (10-08, `D:\H3\DEVSRC\Editor`) | recompile, RTM, no frame pointers | have `v/roe-cht-1999` (item `Heroes3_CHT_3DO`) |
| 1999-12-21 | RoE 1.2 update | German | Heroes3.exe SafeDisc loader + Heroes3.icd 1.2 (12-21, encrypted, RTM) | localizer link | have `v/roe-de-1.2-patch` (encrypted) |
| 2000-01-13 | AB 2.0 editors | French | h3bmaped 2.00, h3camped 2.00 (`G:\3DO\AddOn\Lockit Addon\Source`) | recompile (RTM for nearly all C++ objects) | have `v/gog-french-28740` |
| 2000-02-25 | AB 2.1 (editor) | 3DO, US | h3bmaped 2.10; game 2.1/2.2 only as RTPatch (`ab20to22.exe`, `ab21to22.exe`) | 3DO | editor have `e/ab-2.1`; game 2.1 unwrapped and 2.2 produced in round 2 (`v/ab-2.1-us-unwrapped`, `v/ab-2.2-us`) |
| 2000-03-09 | SoD 3.0 | 3DO, US | Heroes3.exe SafeDisc loader + HEROES3.ICD 3.0 (03-09 21:39, encrypted); h3maped/h3ccmped 3.00 (02-29, `C:\Dev\Heroes 3 Exp 2`) | 3DO, SP3 | have `v/sod-3.0-us`, `e/sod-3.0` (item `homm3cc`); unwrapped copies in round 2 |
| 2000-05-04 | SoD 3.1 | Buka, Russian | Heroes3.exe 3.1 (05-04, `C:\hero3.prj\Source_Code\Game`, unprotected); h3ccmped (04-26), h3maped (05-03) | recompile, **all objects RTM 8168** | have `v/sod-ru-buka-2000`, `e/ru-buka-sod-2000` (item `ho-mm-3-so-d`; editors also on `drs-0034`) |
| 2000-06-16 | SoD 3.1 | German | Heroes3.exe SafeDisc loader + Heroes3.icd 3.1 (06-16, encrypted); h3maped/h3ccmped 3.00 (06-14, `G:\3DO\kitH3addon\Source Code Allemand`) | localizer link, SP3 | have `v/sod-de-3.1-2000` (game encrypted), `e/de-sod-2000` |
| 2000-06-27 | SoD 3.1 | French | Heroes3.exe 3.1 (06-27, `G:\3DO\kitH3addon\Source Code Francais\Game`, unprotected, IFC 2.1); h3ccmped/h3maped 3.00 (06-22) | localizer link, **SP3 like Complete** | have `v/gog-french-28740` (item `heroes-of-might-and-magic-iii-gog_202404`) |
| 2000-07-08 | SoD editors | Chinese (Simplified) | h3maped 3.00 and h3ccmped (`D:\Source_Code`) | recompile, RTM | `v/sod-chs-2000-disc`, same code and data as the collection |
| 2000-07-18 | SoD 3.1 | Chinese (Simplified) | Heroes3.exe | VC6 /Od /ZI, incremental | `v/sod-chs-2000-disc` and the edited `v/sod-chs-2000` |
| 2000-08-01 | AB 2.1 | French | H3Blade.exe 2.1 (08-01, `...\Patch Francais H3 AB\H3x1-v21_source_code\game`, unprotected) | localizer link, SP3 | have `v/gog-french-28740` |
| 2000-08-17 | RoE 1.3 update | German | Heroes3.exe 1.3 (08-17, `...\patch1_3h3 Allemand\Heroes3-v13_source_code\game`, unprotected); RoE product built from the SoD-era source | localizer link, SP3 | have `v/roe-de-1.3-patch` (on `h3_german` `sod/H3_Shadow.bin`, `Patches/`) |
| 2000-09-08 | Complete 4.0 | 3DO, English | HEROES3.EXE 4.0 (09-08 00:52:05, `C:\Dev\Heroes 3 Exp 2\Game`); h3maped/h3ccmped 3.00 (09-05) | 3DO, SP3 (**the target**) | pinned `build/orig`; EU disc = SafeDisc loader + ICD of the same link `v/complete-eu-2000` (item `heroes-3-2`); US Platinum Edition disc 3 = unprotected same link, 467 bytes differ `v/complete-us-platinum`; Czech Collector's = same link, 648 bytes differ `v/complete-cz-collectors`; GOG 28740 EN = pinned |
| 2000-09-08 | AB 2.2 | 3DO; found on the Hungarian AB disc | H3Blade.exe 2.2 (09-08 **00:54:11**, `C:\Dev\Heroes 3 Exp 2\Game`, unprotected); editors = AB 2.0/2.1 bytes; unblade.dll | **3DO, SP3, linked two minutes after Complete's HEROES3.EXE from the same tree**: the AB-product link of Complete's source state | have `v/ab-2.2-hu` (item `ibmpccompatiblehungary.redump`) |
| 2000-2001 | Heroes Chronicles (8 chapters) | 3DO, US/German/Russian | per chapter: SafeDisc loader (2000-07-07) + ICD (encrypted); Final Chapters (2001-05-07) SafeDisc 2 wrapped, C++ objects stamped 8799 | 3DO | German chapters examined, not stored (`h3_german` `chr-*`), Russian (`h3-chronicles`) = Elements ICD; US items available (`heroes-chronicles-*-us-2000-win-1.0`, `20230606_20230606_0828`) |
| 2002-06-16 | SoD 3.2 (CD Projekt rebuild) | Polish | Heroes3.exe 3.2 (06-16); h3maped/h3ccmped 3.00 (06-15) | recompile, SP5 (8966) | have `v/pl-cdp-2002-sod`, `e/pl-cdp-2002` (item `h3_SOD`) |
| 2002-08-26 | RoE and AB products, 3.2 (CD Projekt) | Polish | Heroes3.exe 3.2 RoE product (08-26 14:18); h3blade.exe 3.2 AB product (08-26 12:55) | recompile, SP5 | have `v/pl-cdp-2002-roe` (item `heroes-3_202407`), `v/pl-cdp-2004-zlota/h3blade.exe` |
| 2003-04-16 | Complete 4.0 «Полное собрание» | Buka, Russian | Heroes3.exe 4.0 (04-16, `E:\Users\igorl\VSS\HMM\HMM3\Source\Game`); editors (04-03) | recompile, SP5 | have `v/buka-2003`, `e/buka-2003` (item `homm-antologiya-platinum-buka`; also `geroi-mexa-i-magii-novogodnee`); GOG Russian = same link, 8 bytes differ `v/gog-russian-28740` |
| 2004-06-28 | Złota Edycja | CD Projekt, Polish | Heroes3.exe 3.2 (06-28, `J:\WAWKA\heroes\SourceCode\Game`) | recompile, **SP6 (9782)** | have `v/pl-cdp-2004-zlota` (Złota and Saga redumps, `heroes3-pl-retro-portable`); GOG Polish = same link, 9 bytes differ `v/gog-polish-28740` |
| 2004 | Complete Collector's Edition | Ubisoft, Europe | HEROES3.COLLECTORS (same link as GOG, per coordinator) | same link | available (`heroes-of-might-and-magic-iii-complete-collectors-edition-europe`, 7z) |
| 2008 | GOG Complete 4.0 (28740; later 77075) | GOG, EN/FR/PL/RU | EN = pinned; FR = French SoD 3.1 + AB 2.1 + editors; PL = CDP 2004; RU = Buka 2003 | as listed | have; 77075 installers available (`3.-heroes-of-might-and-magic-3-complete`), not checked |
| 2011 | Complete Collector's Edition | Czech | HEROES3.EXE = Complete link, patched | same link | have `v/complete-cz-collectors` (item `hmam3-collectors-cz`); Score 259 DVD (2015) is pure UDF, not read |
| 2015 | HD Edition | Ubisoft/DotEmu | Windows (Steam): `HOMM3 2.0.exe`, `mapEditor.exe` | VS2012 port | have `v/hd-windows-steam-2015` (round 2) |
| 2015 | HD Edition Android 1.1.6 | Ubisoft/DotEmu | libhomm3.so with dynamic symbols | port of an RoE-era source | have `v/hd-android-1.1.6` (item `homm-3-hdandroid`) |
| 2015 | HD Edition iOS 1.2.0 | Ubisoft/DotEmu | armv7 Mach-O, stripped (cryptid 0) | port | have `v/hd-ios-1.2.0` |
| - | AB and SoD demos | - | no evidence they existed for Windows; the only Windows demo is the RoE one (a Mac "Complete demo" exists, item `heroes_3_complete_demo`) | | not found |
| - | Korean release (1999) | - | known to exist, no copy found; Japanese: see round 2 | | not found |

Round 2 adds the rows in "New entries for the chronological catalogue" below.

## Chinese discs and Chronicles

The disc images in `H3.zip` contain InstallShield media. Each directory
below is relative to `versions/`. Its `SOURCE.txt` records the archive
member, file sizes, complete SHA-256 digests and COFF times. The identifier
in this table is the first 16 hex digits of the executable's SHA-256.

| Directory | Game | Other evidence |
| --- | --- | --- |
| `roe-chs-1999-disc` | RoE 1.1, 1999-06-01, `abfb6a11a005c5b7` | 149 VC6 RTM C++ objects, `F:\Source.1\Game`. The editor's code matches `roe-chs-1999`. |
| `ab-chs-2000-disc` | AB 2.0, 2000-01-24, `19c45dad65bb4bdc` | 169 VC6 RTM C++ objects, `D:\h3addon\Source\Game`. Both editors are readable. The separate ICD matches the US disc. |
| `sod-chs-2000-disc` | SoD 3.1, 2000-07-18, `3f5068703f25f392` | Both editors are byte-identical to the collection copies. |
| `sod-cht-2001-disc` | SoD 3.2, 2001-04-10, `c05d181c47820bdf` | The game's code is packed. The two readable editors mix several VC6 compiler builds. |

The Simplified Chinese SoD disc supplies the original 4,521,984-byte
`Heroes3.exe`. The collection differs at eight bytes across three
branch sites. Restoring those [three instructions](../../config/od_post_link_edits.tsv)
yields the exact disc SHA-256,
`3f5068703f25f392a61e9e120f2f1f00016c4b83e04c714f169333618c0218f4`.
This establishes a common link and preserves the same jump-table and
function evidence for both copies.

In the Chinese AB game, two destructors match the instruction pattern at
Complete 0x45b140 after masking nine relocations. Their first calls
(0x45e4a0 to 0x465d20 and 0x54ca50 to 0x5504f0, by function start) reach
the simpler tree erase body used by the spell and resource containers.
Neither matches the hero-customization erase at 0x45c070. The AB map
format predates that field. These matches cannot determine which copy
of the customization destructor survived in Complete.

`chronicles-cht-2001-disc` contains Warlords, Underworld and Elements.
`chronicles-cht-2001-standalone` comes from `Heroes Chronicles.zip` and
also contains Dragons. Each shared executable differs at 18 immediate
bytes in the code section. All other bytes, including the timestamps and
resources, agree within each pair. Use the disc as the reference for
the three shared episodes. A standalone variant supplies no independent
evidence of a different link. These games carry the source path
`E:\HEROES Chronicle\SourceCode\Game\WINGRAPH.CPP`.

## Toolchains

Rich headers record a count of objects per (tool, build). VC6's compiler
stamps objects with the C2 back-end build:

| build | meaning | seen in |
|---|---|---|
| 8168 | VC6 RTM | every 1999 RoE game build and the RoE 1.0/1.1 editors (the 1.2 editor is SP3); 26 C++ + 178 C objects (libraries, CRT) in all 3DO SoD-era links; **all 171 C++ objects** of Buka SoD 2000 and of its/China's editors; the French AB editors |
| 8447 | VC6 SP3 (SP4 kept this back end) | 3DO AB 2.0 onwards (141-145 game C++ objects), Complete, French/German localizer links, German RoE 1.3, Hungarian AB 2.2 |
| 8966 | VC6 SP5 | CD Projekt 2002 (game 145, editors 54/181), Buka 2003 |
| 8047, 8569 | library stamps of the SP5-era installations | CD Projekt and Buka 2003: CRT objects 8047; Buka 2003 editors' MFC objects 8569 (CD Projekt's 8168) |
| 9782 | VC6 SP6 (C2 12.00.9782) | CD Projekt 2004 (157 C++ + 158 C objects, i.e. the CRT too) |
| 8797/8799 | a later VC6 build (C2 8799, C 8797) | Heroes Chronicles: Final Chapters 2001 (SafeDisc 2) |

Linkers: all game and editor links are LINK 6.00; the SafeDisc loaders are
5.00/5.10. The resource compiler stamp separates two installations: Cvtres
1720 in every 1999 RoE link and in the Buka and Chinese 2000 recompiles,
1735 in 3DO's links from AB 2.0 on and in the French/German/Polish/Buka-2003
SoD-era links.

"%EBP frames" in the next table counts direct-call targets that open with
`55 8B EC`. Every 3DO retail game link and every SoD-era recompile is at
76-78%. The demo and all 1999 localizer game builds are at 5%: they omit
frame pointers (`/O2` alone implies `/Oy`), while 3DO's retail projects add
`/Oy-`. The editors are at 23-38% in every build (MFC-heavy, same setting
throughout).

## Binary survey

All binaries kept, plus the pinned targets. Sizes in bytes; sha256 is the
first 16 hex digits (full hashes are in each `SOURCE.txt`). "call targets"
is the number of distinct direct-call destinations, a rough count of
out-of-line functions. "RTTI" counts `.?AV`/`.?AU` type descriptors.

| file | size | sha256 | TimeDateStamp (UTC) | linker | FileVersion | C/C++ objects by build | %EBP frames | call targets | RTTI | protection | debug dir | build path in strings |
|---|---:|---|---|---|---|---|---:|---:|---:|---|---|---|
| editors/ab-2.0/h3bmaped.exe | 2043904 | `1266a7a400697d22` | 1999-09-02 17:40:32 | 6.00 | 2.00 | C8168x204 C8447x1 CPP8168x25 CPP8447x266 | 37.6 | 3163 | 541 | none | none | C:\Dev\Heroes 3 Exp 1\Editor |
| editors/ab-2.0/h3camped.exe | 1150976 | `0f3fa9ce1c26259c` | 1999-09-02 18:15:51 | 6.00 | 2.00 | C8168x197 C8447x1 CPP8168x26 CPP8447x150 | 23.1 | 1641 | 233 | none | none | C:\Dev\Heroes 3 Exp 1\CampaignEditor |
| editors/ab-2.1/h3bmaped.exe | 2043904 | `647feae7041cafd6` | 2000-02-25 21:25:40 | 6.00 | 2.10 | C8168x204 C8447x1 CPP8168x25 CPP8447x266 | 37.7 | 3163 | 541 | none | none | C:\Dev\Heroes 3 Exp 1\Editor |
| editors/buka-2003/h3ccmped.exe | 1220608 | `62c61af2f61f4a91` | 2003-04-03 16:36:58 | 6.00 | 3.00 | C8047x187 C8168x13 C8447x1 CPP8047x24 CPP8569x100 CPP8966x54 | 23.2 | 1752 | 240 | none | none | E:\Users\igorl\VSS\HMM\HMM3\Source\CampaignEditor; E:\Users\igorl\VSS\HMM\HMM3\Source\ResourceManager |
| editors/buka-2003/h3maped.exe | 2134016 | `28b3634a38eac794` | 2003-04-03 16:37:30 | 6.00 | 3.00 | C8047x189 C8168x14 C8447x1 CPP8047x25 CPP8569x104 CPP8966x181 | 37.0 | 3339 | 566 | none | none | E:\Users\igorl\VSS\HMM\HMM3\Source\MapEditor; E:\Users\igorl\VSS\HMM\HMM3\Source\ResourceManager |
| editors/de-roe-1999/h3maped.exe | 1466368 | `4010c449596991da` | 1999-05-06 14:49:42 | 6.00 | 1.10 | C8168x203 CPP8168x260 | 34.4 | 2590 | 458 | none | none | D:\heroes3\test\Editor\Editor |
| editors/de-sod-2000/h3ccmped.exe | 1212416 | `2b98b435e46c96bb` | 2000-06-14 23:10:55 | 6.00 | 3.00 | C8168x200 C8447x1 CPP8168x24 CPP8447x154 | 22.8 | 1734 | 240 | none | none | G:\3DO\kitH3addon\Source Code Allemand\CampaignEditor; G:\3DO\kitH3addon\Source Code Allemand\ResourceManager |
| editors/de-sod-2000/h3maped.exe | 2138112 | `371f1bc1b5b95d16` | 2000-06-14 23:27:56 | 6.00 | 3.00 | C8168x203 C8447x1 CPP8168x25 CPP8447x285 | 37.1 | 3340 | 566 | none | none | G:\3DO\kitH3addon\Source Code Allemand\Editor; G:\3DO\kitH3addon\Source Code Allemand\ResourceManager |
| editors/pl-cdp-2002/h3ccmped.exe | 1216512 | `1b83e7fb53ac5f71` | 2002-06-15 20:34:32 | 6.00 | 3.00 | C8047x187 C8168x13 C8447x1 CPP8047x24 CPP8168x100 CPP8966x54 | 23.0 | 1753 | 240 | none | none | J:\wawka\heroes\SourceCode\CampaignEditor; J:\wawka\heroes\SourceCode\ResourceManager |
| editors/pl-cdp-2002/h3maped.exe | 2138112 | `7fc931aef550d00a` | 2002-06-15 20:33:06 | 6.00 | 3.00 | C8047x189 C8168x14 C8447x1 CPP8047x25 CPP8168x104 CPP8966x181 | 36.9 | 3341 | 566 | none | none | J:\wawka\heroes\SourceCode\Editor; J:\wawka\heroes\SourceCode\ResourceManager |
| editors/roe-1.0/h3maped.exe | 1462272 | `e17a2b99397aeb42` | 1999-02-16 20:07:25 | 6.00 | 1.00 | C8168x203 CPP8168x260 | 34.4 | 2591 | 458 | none | none | C:\Dev\Heroes 3\Editor |
| editors/roe-1.1/h3maped.exe | 1462272 | `b6d3cc6e3d317357` | 1999-03-18 22:07:31 | 6.00 | 1.10 | C8168x203 CPP8168x260 | 34.4 | 2591 | 458 | none | none | C:\Dev\Heroes 3\Editor |
| editors/roe-1.2/h3maped.exe | 1449984 | `a9e20d3343747f63` | 1999-09-17 00:53:11 | 6.00 | 1.20 | C8168x202 C8447x1 CPP8168x24 CPP8447x236 | 34.1 | 2587 | 458 | none | none | C:\Dev\Heroes 3\Editor |
| editors/roe-it-1999/h3maped.exe | 1466368 | `a381e48967a3b005` | 1999-04-15 13:59:45 | 6.00 | 1.10 | C8168x202 CPP8168x260 | 34.4 | 2596 | 458 | none | none | F:\H3 Sources\Source\Editor\Editor |
| editors/ru-buka-roe-1999/h3maped.exe | 1454080 | `7ac6bed43a374153` | 1999-03-17 17:21:12 | 6.00 | 1.001 | C8168x203 CPP8168x260 | 34.1 | 2580 | 458 | none | none | D:\Users\const\MyProjects\HeroesIII\Editor\Editor |
| editors/ru-buka-sod-2000/h3ccmped.exe | 1212416 | `97c552f69febdf02` | 2000-04-26 07:32:44 | 6.00 | 3.00 | C8168x201 CPP8168x178 | 22.8 | 1730 | 240 | none | none | C:\hero3.prj\Source_Code\CampaignEditor; C:\hero3.prj\Source_Code\ResourceManager |
| editors/ru-buka-sod-2000/h3maped.exe | 2138112 | `97af7bc729b239e3` | 2000-05-03 12:56:21 | 6.00 | 3.00 | C8168x204 CPP8168x310 | 37.1 | 3340 | 566 | none | none | C:\hero3.prj\Source_Code\Editor; C:\hero3.prj\Source_Code\ResourceManager |
| editors/sod-3.0/h3ccmped.exe | 1212416 | `9feb05b415b543b9` | 2000-02-29 19:35:07 | 6.00 | 3.00 | C8168x200 C8447x1 CPP8168x24 CPP8447x154 | 22.8 | 1735 | 240 | none | none | C:\Dev\Heroes 3 Exp 2\CampaignEditor; C:\Dev\Heroes 3 Exp 2\Libraries\ResourceManager |
| editors/sod-3.0/h3maped.exe | 2138112 | `6f19e2e14598af1e` | 2000-02-29 19:34:25 | 6.00 | 3.00 | C8168x203 C8447x1 CPP8168x25 CPP8447x285 | 37.1 | 3343 | 566 | none | none | C:\Dev\Heroes 3 Exp 2\Editor; C:\Dev\Heroes 3 Exp 2\Libraries\ResourceManager |
| editors/zh-2000/h3cmaped.exe | 2134016 | `d4346b2bf0b8d348` | 2000-07-08 07:46:45 | 6.00 | 3.00 | C8168x204 CPP8168x310 | 37.1 | 3338 | 566 | none | none | D:\Source_Code\Editor; D:\Source_Code\ResourceManager |
| versions/ab-2.0-us/crack__h3blade.exe | 2629632 | `092721ea4c700915` | 1999-09-01 23:00:03 | 6.00 | 2.0 | C8168x178 CPP8168x26 CPP8447x141 | 76.8 | 4029 | 64 | none | none | C:\heroes3_expansion |
| versions/ab-2.0-us/h3blade.exe | 280349 | `006ab5ccb0907fa2` | 1999-08-07 13:27:12 | 5.00 | 2.0 | - | 0.0 | 0 | 0 | SafeDisc signature string, code entropy 7.997 | none | - |
| versions/ab-2.0-us/H3BLADE.icd | 2621485 | `efe8709633edffc8` | 1999-09-01 23:00:03 | 6.00 | 2.0 | C8168x178 CPP8168x26 CPP8447x141 | 0.0 | 0 | 0 | SafeDisc signature string, code entropy 7.996 | none | - |
| versions/ab-2.1-us-unwrapped/h3blade.exe | 2719744 | `a26b8f6dd33d2de0` | 2000-03-21 00:43:35 | 6.00 | 2.1 | C8168x178 CPP8168x26 CPP8447x144 | 78.1 | 4134 | 65 | none | none | C:\Dev\Heroes 3 Exp 2\Game |
| versions/ab-2.2-hu/H3Blade.exe | 2719744 | `7aafb12141370036` | 2000-09-08 00:54:11 | 6.00 | 2.2 | C8168x178 CPP8168x26 CPP8447x144 | 78.1 | 4126 | 65 | none | none | C:\Dev\Heroes 3 Exp 2\Game |
| versions/ab-2.2-us/H3Blade.exe | 2719744 | `7aafb12141370036` | 2000-09-08 00:54:11 | 6.00 | 2.2 | C8168x178 CPP8168x26 CPP8447x144 | 78.1 | 4126 | 65 | none | none | C:\Dev\Heroes 3 Exp 2\Game |
| versions/ab-chs-2000/H3BLADE_encrypted.exe | 2621440 | `78521c538fbcb67b` | 2000-02-14 04:18:28 | 6.00 | 2.0 | C8168x178 CPP8168x169 | 0.0 | 0 | 0 | code entropy 8.0 | none | - |
| versions/ab-jp-1.3/H3bladej.exe | 249077 | `183c6cc68a286126` | 1999-12-07 09:49:27 | 5.00 | 2.0 | - | 0.0 | 0 | 0 | SafeDisc signature string, code entropy 7.996 | none | - |
| versions/ab-jp-1.3/H3bladej.icd | 2641965 | `c60f95044b1c197c` | 2000-07-10 09:44:31 | 6.00 | 2.0 | C8168x178 CPP8168x168 | 0.0 | 0 | 0 | SafeDisc signature string, code entropy 7.995 | none | - |
| versions/buka-2003/Heroes3.exe | 2744320 | `2b777dcf02706adf` | 2003-04-16 13:53:51 | 6.00 | 4.0 | C8047x164 C8168x14 CPP8047x26 CPP8966x145 | 77.8 | 4165 | 66 | none | none | E:\Users\igorl\VSS\HMM\HMM3\Source\Game |
| versions/chronicles-gog-2.1.0.4x/Beastmaster.exe | 2359296 | `464831854c8521f6` | 2001-05-07 22:20:42 | 6.00 | 1.0 | C8168x20 C8797x158 CPP8168x15 CPP8797x12 CPP8799x134 | 76.5 | 3711 | 66 | SafeDisc signature string | none | C:\Dev\HChron\Game |
| versions/chronicles-gog-2.1.0.4x/Dragons.exe | 2347008 | `31fc5aafdd89dc74` | 2000-07-07 16:20:48 | 6.00 | 1.0 | C8168x178 CPP8168x27 CPP8447x134 | 76.8 | 3701 | 66 | SafeDisc signature string | none | C:\Dev\HChron\Game |
| versions/chronicles-gog-2.1.0.4x/Elements.exe | 2347008 | `c04536b1d6a492df` | 2000-07-07 16:20:48 | 6.00 | 1.0 | C8168x178 CPP8168x27 CPP8447x134 | 76.7 | 3702 | 66 | SafeDisc signature string | none | C:\Dev\HChron\Game |
| versions/chronicles-gog-2.1.0.4x/FieryMoon.exe | 2355200 | `8220307f4fe6b638` | 2000-10-27 23:00:24 | 6.00 | 1.0 | C8168x178 CPP8168x27 CPP8447x134 | 76.9 | 3692 | 66 | none | none | C:\Dev\HChron\Game |
| versions/chronicles-gog-2.1.0.4x/Sword.exe | 2359296 | `7ef1cdf0c4924bac` | 2001-05-07 22:28:08 | 6.00 | 1.0 | C8168x20 C8797x158 CPP8168x15 CPP8797x12 CPP8799x134 | 76.5 | 3711 | 66 | SafeDisc signature string | none | C:\Dev\HChron\Game |
| versions/chronicles-gog-2.1.0.4x/Underworld.exe | 2347008 | `ab7a6e43ee9c6515` | 2000-07-07 16:20:48 | 6.00 | 1.0 | C8168x178 CPP8168x27 CPP8447x134 | 76.8 | 3697 | 66 | SafeDisc signature string | none | C:\Dev\HChron\Game |
| versions/chronicles-gog-2.1.0.4x/Warlords.exe | 2347008 | `5469340ef8365887` | 2000-07-07 16:20:48 | 6.00 | 1.0 | C8168x178 CPP8168x27 CPP8447x134 | 76.8 | 3697 | 66 | SafeDisc signature string | none | C:\Dev\HChron\Game |
| versions/chronicles-gog-2.1.0.4x/WorldTree.exe | 2347008 | `b355166515a3a030` | 2000-09-21 23:14:37 | 6.00 | 1.0 | C8168x178 CPP8168x27 CPP8447x134 | 76.8 | 3699 | 66 | none | none | C:\Dev\HChron\Game |
| versions/chronicles-unwrapped/Beastmaster.exe | 2359296 | `6defed93860ed54c` | 1996-02-26 04:38:09 | 6.00 | 1.0 | C8168x20 C8797x158 CPP8168x15 CPP8797x12 CPP8799x134 | 76.5 | 3711 | 66 | SafeDisc signature string | none | C:\Dev\HChron\Game |
| versions/chronicles-unwrapped/de_dragons.exe | 2355200 | `a3850115457a90b7` | 1996-02-26 04:38:09 | 6.00 | 1.0 | C8168x178 CPP8168x27 CPP8447x134 | 76.9 | 3694 | 66 | SafeDisc signature string | none | C:\Dev\HChron\Game |
| versions/chronicles-unwrapped/de_Elements.exe | 2355200 | `65622fdbac65cc88` | 1996-02-26 04:38:09 | 6.00 | 1.0 | C8168x178 CPP8168x27 CPP8447x134 | 76.9 | 3694 | 66 | SafeDisc signature string | none | C:\Dev\HChron\Game |
| versions/chronicles-unwrapped/de_Underworld.exe | 2355200 | `1c22fcc72b632015` | 1996-02-26 04:38:09 | 6.00 | 1.0 | C8168x178 CPP8168x27 CPP8447x134 | 76.9 | 3694 | 66 | SafeDisc signature string | none | C:\Dev\HChron\Game |
| versions/chronicles-unwrapped/de_Warlords.exe | 2355200 | `b37611eabbe9dbab` | 1996-02-26 04:38:09 | 6.00 | 1.0 | C8168x178 CPP8168x27 CPP8447x134 | 76.9 | 3694 | 66 | SafeDisc signature string | none | C:\Dev\HChron\Game |
| versions/chronicles-unwrapped/Sword.exe | 2359296 | `1eac0e46d12bfd7d` | 1996-02-26 04:38:09 | 6.00 | 1.0 | C8168x20 C8797x158 CPP8168x15 CPP8797x12 CPP8799x134 | 76.5 | 3711 | 66 | SafeDisc signature string | none | C:\Dev\HChron\Game |
| versions/chronicles-unwrapped/us_Warlords.exe | 2347008 | `829103069f41e84d` | 1996-02-26 04:38:09 | 6.00 | 1.0 | C8168x178 CPP8168x27 CPP8447x134 | 76.8 | 3697 | 66 | SafeDisc signature string | none | C:\Dev\HChron\Game |
| versions/complete-cz-collectors/HEROES3.EXE | 2732032 | `056f326232f78162` | 2000-09-08 00:52:05 | 6.00 | 4.0 | C8168x178 CPP8168x26 CPP8447x145 | 78.2 | 4149 | 66 | none | none | C:\Dev\Heroes 3 Exp 2\Game |
| versions/complete-eu-2000/HEROES3.EXE | 344927 | `c27ca97d4f099678` | 2000-07-07 16:20:48 | 5.10 | 4.0 |  | 0.0 | 0 | 0 | SafeDisc signature string, code entropy 7.997 | none | - |
| versions/complete-eu-2000/HEROES3.ICD | 2732077 | `4ed855204e01bc90` | 2000-09-08 00:52:05 | 6.00 | 4.0 | C8168x178 CPP8168x26 CPP8447x145 | 0.0 | 0 | 0 | SafeDisc signature string, code entropy 8.0 | none | - |
| versions/complete-us-platinum/HEROES3.EXE | 2732032 | `0da1c7772567f2ad` | 2000-09-08 00:52:05 | 6.00 | 4.0 | C8168x178 CPP8168x26 CPP8447x145 | 78.2 | 4149 | 66 | none | none | C:\Dev\Heroes 3 Exp 2\Game |
| versions/gog-77075-en/Heroes3.exe | 2732032 | `aac39e8cf7ff46fb` | 2000-09-08 00:52:05 | 6.00 | 4.0 | C8168x178 CPP8168x26 CPP8447x145 | 78.1 | 4149 | 66 | SafeDisc signature string | none | C:\Dev\Heroes 3 Exp 2\Game |
| versions/gog-french-28740/H3Blade.exe | 2719744 | `b99a2d560b4c2d62` | 2000-08-01 14:19:53 | 6.00 | 2.1 | C8168x178 CPP8168x26 CPP8447x144 | 78.1 | 4132 | 65 | none | none | G:\3DO\3DO Patches H3 + AB\Patch Francais H3 AB\H3x1-v21_source_code\game |
| versions/gog-french-28740/h3bmaped.exe | 2060288 | `6d9dae4d4a4cfd1a` | 2000-01-13 20:59:41 | 6.00 | 2.00 | C8168x205 CPP8168x277 CPP8447x14 | 37.8 | 3170 | 541 | none | none | G:\3DO\AddOn\Lockit Addon\Source\Editor |
| versions/gog-french-28740/h3camped.exe | 1163264 | `1baecb43ef918657` | 2000-01-13 20:49:02 | 6.00 | 2.00 | C8168x198 CPP8168x162 CPP8447x14 | 23.5 | 1650 | 233 | none | none | G:\3DO\AddOn\Lockit Addon\Source\CampaignEditor |
| versions/gog-french-28740/h3ccmped.exe | 1208320 | `d7ed883a238702c0` | 2000-06-22 15:24:19 | 6.00 | 3.00 | C8168x200 C8447x1 CPP8168x24 CPP8447x154 | 22.8 | 1734 | 240 | none | none | G:\3DO\kitH3addon\Source Code Francais\CampaignEditor; G:\3DO\kitH3addon\Source Code Francais\ResourceManager |
| versions/gog-french-28740/h3maped.exe | 2138112 | `1d59716235334f80` | 2000-06-22 15:26:04 | 6.00 | 3.00 | C8168x203 C8447x1 CPP8168x25 CPP8447x285 | 37.1 | 3341 | 566 | none | none | G:\3DO\kitH3addon\Source Code Allemand\Editor; G:\3DO\kitH3addon\Source Code Francais\ResourceManager |
| versions/gog-french-28740/Heroes3.exe | 2736173 | `f7f5a863e4c9dae0` | 2000-06-27 19:04:22 | 6.00 | 3.1 | C8168x178 CPP8168x26 CPP8447x145 | 78.1 | 4159 | 66 | none | none | G:\3DO\kitH3addon\Source Code Francais\Game |
| versions/gog-polish-28740/Heroes3.exe | 2744320 | `396ef1a67a8a1ac4` | 2004-06-28 16:43:25 | 6.00 | 3.2 | C8047x6 C8168x14 C9782x158 CPP8047x14 CPP9782x157 | 77.8 | 4165 | 66 | none | none | J:\WAWKA\heroes\SourceCode\Game |
| versions/gog-russian-28740/Heroes3.exe | 2744320 | `7cbffd546ffd0556` | 2003-04-16 13:53:51 | 6.00 | 4.0 | C8047x164 C8168x14 CPP8047x26 CPP8966x145 | 77.8 | 4165 | 66 | none | none | E:\Users\igorl\VSS\HMM\HMM3\Source\Game |
| versions/hd-windows-steam-2015/HOMM3 2.0.exe | 3595896 | `b494418d26ab8a83` | 2015-04-02 07:55:10 | 11.00 | - | - | 0.0 | 0 | 262 | code entropy 8.0 | 2:D:\heros\sources\svn_export_28112014\HOMM3 2.0_SteamR - release ANGLE\HOMM3 2.0.pdb | D:\heros\sources\svn_export_28112014\HOMM3 2.0_SteamR - release ANGLE; d:\heros\sources\svn_export_28112014\homm3 2.0\src |
| versions/hd-windows-steam-2015/mapEditor.exe | 4516984 | `3a726749443723b6` | 2015-03-20 10:49:31 | 11.00 | 1.20 | - | 0.0 | 0 | 861 | code entropy 8.0 | none | G:\; f:\dd\vctools\vc7libs\ship\atlmfc\src\mfc |
| versions/pl-cdp-2002-roe/Heroes3.exe | 2551808 | `58cae96269f7375c` | 2002-08-26 14:18:39 | 6.00 | 3.2 | C8047x164 C8168x14 CPP8047x26 CPP8966x144 | 76.9 | 3883 | 65 | none | none | J:\wawka\heroes\SourceCode\Game |
| versions/pl-cdp-2002-sod/Heroes3.exe | 2744320 | `2d8894a6681fc1dc` | 2002-06-16 23:56:42 | 6.00 | 3.2 | C8047x164 C8168x14 CPP8047x26 CPP8966x145 | 77.7 | 4173 | 66 | none | none | J:\wawka\heroes\SourceCode\Game |
| versions/pl-cdp-2004-zlota/h3blade.exe | 2727936 | `e1da897ce515f063` | 2002-08-26 12:55:24 | 6.00 | 3.2 | C8047x164 C8168x14 CPP8047x26 CPP8966x144 | 77.9 | 4142 | 65 | none | none | J:\wawka\heroes\SourceCode\Game |
| versions/pl-cdp-2004-zlota/Heroes3.exe | 2744320 | `b516794cb8971994` | 2004-06-28 16:43:25 | 6.00 | 3.2 | C8047x6 C8168x14 C9782x158 CPP8047x14 CPP9782x157 | 77.8 | 4165 | 66 | none | none | J:\WAWKA\heroes\SourceCode\Game |
| versions/roe-1.0-0218/HEROES3.EXE | 2064384 | `f7d674b1e63f1ca3` | 1999-02-18 21:35:32 | 6.00 | 1.0 | C8168x163 CPP8168x142 | 75.7 | 3168 | 18 | none | none | C:\h3src\Game |
| versions/roe-1.0-us/h3maped.exe | 1462272 | `e17a2b99397aeb42` | 1999-02-16 20:07:25 | 6.00 | 1.00 | C8168x203 CPP8168x260 | 34.4 | 2591 | 458 | none | none | C:\Dev\Heroes 3\Editor |
| versions/roe-1.0-us/HEROES3.EXE | 2064384 | `e46b1288b128fe9c` | 1999-02-17 00:38:36 | 6.00 | 1.0 | C8168x163 CPP8168x142 | 75.7 | 3168 | 18 | none | none | C:\h3src\Game |
| versions/roe-1.1-us/h3maped.exe | 1462272 | `b6d3cc6e3d317357` | 1999-03-18 22:07:31 | 6.00 | 1.10 | C8168x203 CPP8168x260 | 34.4 | 2591 | 458 | none | none | C:\Dev\Heroes 3\Editor |
| versions/roe-1.1-us/HEROES3.EXE | 2072576 | `0ef44ec22258d5bd` | 1999-03-24 18:49:13 | 6.00 | 1.1 | C8168x164 CPP8168x145 | 76.0 | 3175 | 18 | none | none | E:\heroes3\Game |
| versions/roe-1.4-us/h3maped.exe | 1449984 | `a9e20d3343747f63` | 1999-09-17 00:53:11 | 6.00 | 1.20 | C8168x202 C8447x1 CPP8168x24 CPP8447x236 | 34.1 | 2587 | 458 | none | none | C:\Dev\Heroes 3\Editor |
| versions/roe-1.4-us/Heroes3.exe | 2543616 | `c8eb96422fabaa1d` | 2000-09-08 00:55:07 | 6.00 | 1.4 | C8168x178 CPP8168x26 CPP8447x144 | 77.1 | 3866 | 65 | none | none | C:\Dev\Heroes 3 Exp 2\Game |
| versions/roe-chs-1999/H3MAPED.EXE | 1576960 | `200da9ca31a45767` | 2104-11-12 18:28:34 | 6.00 | 1.10 | C8168x203 CPP8168x260 | 34.3 | 2572 | 458 | none | none | D:\Source.1\Editor\Editor |
| versions/roe-chs-1999/HEROES3.EXE | 2138196 | `06a2ed536b6b3b03` | 2104-11-12 18:28:34 | 6.00 | 1.1 | C8168x163 CPP8168x149 | 0.0 | 0 | 0 | none | none | - |
| versions/roe-cht-1999/h3maped.exe | 1449984 | `fc92b0c47c7d0f06` | 1999-10-08 03:14:46 | 6.00 | 1.10 | C8168x203 CPP8168x260 | 34.1 | 2583 | 458 | none | none | D:\H3\DEVSRC\Editor\Editor |
| versions/roe-cht-1999/HEROES3.EXE | 2088960 | `0cd4a14f45c8a7f1` | 1999-09-30 01:42:58 | 6.00 | 1.1 | C8168x163 CPP8168x149 | 5.1 | 3134 | 18 | none | none | D:\H3\DEVSRC\Game |
| versions/roe-de-1.2-patch/Heroes3.exe | 249259 | `fa1e04e3c06a49f0` | 1999-12-05 12:04:09 | 5.00 | 1.2 | - | 0.0 | 0 | 0 | SafeDisc signature string, code entropy 7.996 | none | - |
| versions/roe-de-1.2-patch/Heroes3.icd | 2076717 | `3d7f0c5abb2704bc` | 1999-12-21 15:17:00 | 6.00 | 1.2 | C8168x164 CPP8168x145 | 0.0 | 0 | 0 | SafeDisc signature string, code entropy 7.995 | none | - |
| versions/roe-de-1.3-patch/Heroes3.exe | 2543616 | `90b9dbf7400a622e` | 2000-08-17 23:24:02 | 6.00 | 1.3 | C8168x178 CPP8168x26 CPP8447x144 | 77.1 | 3871 | 65 | none | none | G:\3DO\3DO Patches H3 + AB\patch1_3h3 Allemand\Heroes3-v13_source_code\game |
| versions/roe-de-1999/Heroes3.exe | 2093056 | `a021825dad8b88fd` | 1999-05-06 11:54:00 | 6.00 | 1.1 | C8168x163 CPP8168x148 | 5.5 | 3120 | 18 | none | none | D:\heroes3\main\Game |
| versions/roe-demo-1999/h3demo.exe | 2068480 | `fd9e66162d6632ab` | 1999-03-06 10:27:33 | 6.00 | 1.0 | C8168x162 CPP8168x145 | 5.5 | 3091 | 18 | none | none | f:\H3SRC\MSDemo |
| versions/roe-it-1999/HEROES3.EXE | 2093056 | `ba1da270332e13ee` | 1999-04-16 16:01:19 | 6.00 | 1.1 | C8168x163 CPP8168x148 | 5.5 | 3126 | 18 | none | none | F:\H3 Sources\Source\Source new\Game |
| versions/roe-jp-1.1a/Heroes3j.exe | 2117632 | `5675af04c45183a0` | 1999-09-28 09:01:10 | 6.00 | 1.1J | C8168x163 CPP8168x148 | 5.4 | 3143 | 18 | none | none | E:\Heroes3\source\Game |
| versions/roe-ru-buka-1999/HEROES3.EXE | 2068480 | `975cfb6fb69fb482` | 1999-03-17 16:58:00 | 6.00 | 1.001 | C8168x162 CPP8168x142 | 5.2 | 3093 | 18 | none | none | D:\Users\const\MyProjects\HeroesIII\Game |
| versions/sod-3.0-us/Heroes3.exe | 249197 | `0ffcd95d6144d1a4` | 1999-12-07 09:49:27 | 5.00 | 3.0 | - | 0.0 | 0 | 0 | SafeDisc signature string, code entropy 7.996 | none | - |
| versions/sod-3.0-us/HEROES3.ICD | 2736173 | `9788c36f37bc8fd4` | 2000-03-09 21:39:59 | 6.00 | 3.0 | C8168x178 CPP8168x26 CPP8447x145 | 0.0 | 0 | 0 | SafeDisc signature string, code entropy 7.995 | none | - |
| versions/sod-3.0-us-unwrapped/Heroes3.exe | 2744320 | `9478ae648f1a6e99` | 2000-03-09 21:39:59 | 6.00 | 3.0 | C8168x178 CPP8168x26 CPP8447x145 | 78.1 | 4156 | 66 | none | none | C:\Dev\Heroes 3 Exp 2\Game |
| versions/sod-3.1-en-unwrapped/heroes3_31_crk.exe | 2736173 | `a8c55d9ed7f40075` | 2022-11-15 05:19:46 | 6.00 | 3.1 | C8168x178 CPP8168x26 CPP8447x145 | 78.1 | 4155 | 66 | SafeDisc signature string | none | C:\Dev\Heroes 3 Exp 2\Game |
| versions/sod-3.2-us/Heroes3.exe | 344951 | `e94fd33f041d9bd3` | 2000-07-07 16:20:48 | 5.10 | 3.2 |  | 0.0 | 0 | 0 | SafeDisc signature string, code entropy 7.997 | none | - |
| versions/sod-3.2-us/HEROES3.ICD | 2732077 | `5693263f72cdb7a5` | 2000-09-08 00:50:34 | 6.00 | 3.2 | C8168x178 CPP8168x26 CPP8447x145 | 0.0 | 0 | 0 | SafeDisc signature string, code entropy 8.0 | none | - |
| versions/sod-3.2-us-unwrapped/Heroes3.exe | 2732032 | `c9ae6f99bac6b302` | 1996-02-26 04:38:09 | 6.00 | 3.2 | C8168x178 CPP8168x26 CPP8447x145 | 78.2 | 4150 | 66 | SafeDisc signature string | none | C:\Dev\Heroes 3 Exp 2\Game |
| versions/sod-chs-2000/h3ccmped.exe | 1212416 | `e98d3d9e6303d9d4` | 2000-07-08 07:51:31 | 6.00 | 3.00 | C8168x201 CPP8168x178 | 22.8 | 1730 | 240 | none | none | D:\Source_Code\CampaignEditor; D:\Source_Code\ResourceManager |
| versions/sod-chs-2000/h3cmaped.exe | 2134016 | `d4346b2bf0b8d348` | 2000-07-08 07:46:45 | 6.00 | 3.00 | C8168x204 CPP8168x310 | 37.1 | 3338 | 566 | none | none | D:\Source_Code\Editor; D:\Source_Code\ResourceManager |
| versions/sod-chs-2000/Heroes3.exe | 4521984 | `7f6d7ba781e51fb7` | 2000-07-18 06:03:59 | 6.00 | 3.1 | C8168x183 CPP8168x172 | 90.1 | 2650 | 71 | none | none | D:\Source_Code\Game |
| versions/sod-de-3.1-2000/Heroes3.exe | 345003 | `88510b366b01d4cb` | 2000-07-07 16:20:48 | 5.10 | 3.1 |  | 0.0 | 0 | 0 | SafeDisc signature string, code entropy 7.997 | none | - |
| versions/sod-de-3.1-2000/Heroes3.icd | 2736173 | `94562f062dfc8d8e` | 2000-06-16 14:44:10 | 6.00 | 3.1 | C8168x178 CPP8168x26 CPP8447x145 | 0.0 | 0 | 0 | SafeDisc signature string, code entropy 8.0 | none | - |
| versions/sod-ru-buka-2000/Heroes3.exe | 2727936 | `d6dbf4ce0f88fe15` | 2000-05-04 06:10:54 | 6.00 | 3.1 | C8168x178 CPP8168x171 | 78.2 | 4145 | 66 | none | none | C:\hero3.prj\Source_Code\Game |
| versions/sod-us-unwrapped-nicol/Geroes3.exe | 2744320 | `9f2c69e6ced83fb9` | 2000-03-09 21:39:59 | 6.00 | 3.0 | C8168x178 CPP8168x26 CPP8447x145 | 78.1 | 4156 | 66 | SafeDisc signature string | none | C:\Dev\Heroes 3 Exp 2\Game |
| versions/sod-us-unwrapped-nicol/heroes3_31_crk.exe | 2736173 | `a8c55d9ed7f40075` | 2022-11-15 05:19:46 | 6.00 | 3.1 | C8168x178 CPP8168x26 CPP8447x145 | 78.1 | 4155 | 66 | SafeDisc signature string | none | C:\Dev\Heroes 3 Exp 2\Game |
| versions/sod-us-unwrapped-nicol/Heroes3.exe | 2744320 | `731da56a618b8d67` | 2000-03-09 21:39:59 | 6.00 | 3.0 | C8168x178 CPP8168x26 CPP8447x145 | 78.1 | 4156 | 66 | SafeDisc signature string | none | C:\Dev\Heroes 3 Exp 2\Game |
| versions/sod-us-unwrapped-nicol/r3bl.exe | 2629632 | `8aba08880e1de857` | 1999-09-01 23:00:03 | 6.00 | 2.0 | C8168x178 CPP8168x26 CPP8447x141 | 76.8 | 4029 | 64 | none | none | C:\heroes3_expansion |
| pinned build/orig/HEROES3.EXE | 2732032 | `057c9d88e7206f66` | 2000-09-08 00:52:05 | 6.00 | 4.0 | C8168x178 CPP8168x26 CPP8447x145 | 78.1 | 4149 | 66 | SafeDisc signature string | none | C:\Dev\Heroes 3 Exp 2\Game |
| pinned build/orig/h3maped.exe | 2134016 | `4480fba145c9f885` | 2000-09-05 18:10:57 | 6.00 | 3.00 | C8168x203 C8447x1 CPP8168x25 CPP8447x285 | 37.2 | 3335 | 566 | none | none | C:\Dev\Heroes 3 Exp 2\Editor; C:\Dev\Heroes 3 Exp 2\Libraries\ResourceManager |
| pinned build/orig/h3ccmped.exe | 1212416 | `93e98214c1d21d32` | 2000-09-05 18:16:24 | 6.00 | 3.00 | C8168x200 C8447x1 CPP8168x24 CPP8447x154 | 22.8 | 1738 | 240 | none | none | C:\Dev\Heroes 3 Exp 2\CampaignEditor; C:\Dev\Heroes 3 Exp 2\Libraries\ResourceManager |

## Matching other builds against Complete

`fncmp.py` finds each build's functions (recursive descent from call
targets, data pointers and padding boundaries), fingerprints them with
absolute addresses and call targets masked, and pairs them with Complete's
named functions (`build/*/gen/bindings.tsv`) by unique fingerprints, unique
string references, call-graph order and vtable slots. Its automatic
"inlined in Complete" and "helper Complete lacks" lists are **not
evidence by themselves**: the campaign-editor review found that every
candidate it produced there came from splitting a function at a
mid-function `ret` before a catch funclet or from a mispairing. Every lead
below was checked by disassembling both bodies.

| image | build | functions found | paired with Complete | of them identical (addresses masked) | Complete source functions not paired |
|---|---|---:|---:|---:|---:|
| h3ccmped | ab20-camped | 5465 | 2851 | 2679 | 672 |
| h3ccmped | buka2003 | 5725 | 3195 | 3040 | 413 |
| h3ccmped | chs | 5750 | 3259 | 3128 | 358 |
| h3ccmped | de-sod | 5751 | 3136 | 3045 | 418 |
| h3ccmped | fr-abcamped | 5478 | 2839 | 2647 | 678 |
| h3ccmped | fr-sod | 5750 | 3136 | 3045 | 418 |
| h3ccmped | pl-sod | 5721 | 3213 | 3049 | 413 |
| h3ccmped | ru-sod | 5749 | 3259 | 3129 | 358 |
| h3ccmped | sod30 | 5749 | 3145 | 3052 | 417 |
| game | ab20crack | 11315 | 4160 | 1353 | 1417 |
| game | ab21 | 11805 | 5429 | 5099 | 171 |
| game | buka2003 | 11792 | 5353 | 4423 | 239 |
| game | chr-fierymoon | 10412 | 4494 | 3590 | 1077 |
| game | chr-sword | 10355 | 4504 | 3449 | 1062 |
| game | chr-warlords-us | 10418 | 4552 | 3636 | 1018 |
| game | chr-warlords | 10418 | 4552 | 3637 | 1018 |
| game | chr-worldtree | 10410 | 4552 | 3632 | 1019 |
| game | chs-od | 21642 | 1683 | 127 | 3340 |
| game | cht | 8525 | 2725 | 605 | 2506 |
| game | cz | 11865 | 5467 | 5374 | 131 |
| game | de-roe | 8525 | 2656 | 598 | 2579 |
| game | de13 | 11168 | 5054 | 4734 | 542 |
| game | demo | 8410 | 2668 | 597 | 2565 |
| game | fr-ab21 | 11799 | 5431 | 5097 | 169 |
| game | fr-sod31 | 11884 | 5450 | 5126 | 150 |
| game | hu-ab22 | 11800 | 5428 | 5112 | 170 |
| game | it | 8512 | 2634 | 596 | 2600 |
| game | jp-roe | 8553 | 2678 | 602 | 2554 |
| game | pl-ab | 11696 | 5379 | 4868 | 212 |
| game | pl-sod | 11788 | 5390 | 4893 | 203 |
| game | pl2002 | 11088 | 5011 | 4559 | 577 |
| game | pl2004 | 11787 | 5395 | 4880 | 196 |
| game | roe10 | 8595 | 2738 | 745 | 2519 |
| game | roe10b | 8595 | 2738 | 745 | 2519 |
| game | roe11 | 8640 | 2783 | 763 | 2474 |
| game | roe14 | 11141 | 5056 | 4744 | 538 |
| game | ru-roe | 8443 | 2699 | 600 | 2532 |
| game | ru-sod | 11857 | 5427 | 5084 | 175 |
| game | sod30-unwrapped | 11866 | 5453 | 5139 | 147 |
| game | sod30u | 11868 | 5453 | 5138 | 147 |
| game | sod31-crk | 11869 | 5452 | 5141 | 148 |
| game | sod31en | 11869 | 5452 | 5141 | 148 |
| game | sod32 | 11870 | 5451 | 5155 | 147 |
| h3maped | ab20 | 13927 | 5641 | 4989 | 2816 |
| h3maped | ab21 | 13910 | 5618 | 4975 | 2822 |
| h3maped | buka2003 | 14602 | 6609 | 6068 | 1806 |
| h3maped | cht | 11295 | 3754 | 3357 | 4600 |
| h3maped | cn-roe | 10930 | 3495 | 3190 | 4756 |
| h3maped | de-sod | 14906 | 7095 | 6888 | 1390 |
| h3maped | pl-sod | 14614 | 7029 | 6437 | 1431 |
| h3maped | roe10 | 11341 | 3763 | 3351 | 4589 |
| h3maped | roe12 | 11324 | 3832 | 3408 | 4542 |
| h3maped | ru-roe | 11318 | 3789 | 3382 | 4574 |
| h3maped | ru-sod | 14796 | 6948 | 6639 | 1528 |
| h3maped | sod30 | 14844 | 6681 | 6492 | 1740 |
| h3maped | zh2000 | 14812 | 6977 | 6683 | 1495 |

Reading the table: "identical" counts pairs whose masked bytes are equal.
The SoD-era 8447 links (French SoD 3.1, French AB 2.1, Hungarian AB 2.2,
German RoE 1.3) agree with Complete in about 94% of their pairs; the RTM
Buka SoD in 94%; the SP5/SP6 Polish and Russian rebuilds in 83-91%; the 1999 RoE builds pair only about a third of Complete's functions (older source).

## Builds that leave more clues than Complete

In order of expected value (round 2 entries marked):

0. *(round 2)* **Simplified Chinese SoD 3.1 `/Od` build** (`v/sod-chs-2000`):
   no inlining and no `/OPT:REF`, so every helper body and every dropped
   body is present; the direct witness for helper boundaries once paired
   with Complete (see the round 2 section). Next to it, **SoD 3.2, AB 2.2
   and RoE 1.4**, linked minutes before and after Complete from the same
   tree, are second byte targets whose differences are product deltas.
1. **HD Edition Android `libhomm3.so`** (`v/hd-android-1.1.6`): original
   function and global names with full parameter types for about 5,500
   functions, including 765 weak definitions (inline member functions and
   templates the port emitted out of line). It is an RoE-era tree (classes
   such as `Bitmap8Bit`, `CAdvancedOption`, `CMPInputDlg` that Loki also
   shows as RoE-only), ported by DotEmu (`*_HD`, `Android*`, `THEORA_video`,
   `DotEmu_ReceiveMsg` are port additions). Use it for names, signatures,
   `const`, reference-vs-pointer and `bool` facts on RoE-era interfaces;
   ARM code cannot testify to x86 inlining. Symbol dumps:
   `libhomm3.dynsym.txt`, `libhomm3.dynsym.demangled.txt`.
2. **Hungarian AB 2.2 `H3Blade.exe`** (`v/ab-2.2-hu`): linked 2000-09-08
   00:54:11 from `C:\Dev\Heroes 3 Exp 2\Game`, two minutes after
   Complete's `HEROES3.EXE`, with Complete's exact Rich profile. It is
   3DO's AB-product link of the very source state Complete was built from,
   so every body, function, import or data item that differs between the two
   is a product-configuration (`#ifdef`) or TU-state effect, never a compiler
   one.
3. **SoD-era links with Complete's SP3 toolchain from other trees or dates**:
   French SoD 3.1 (2000-06-27), French AB 2.1 (2000-08-01), German RoE 1.3
   (2000-08-17, RoE product of the SoD-era source), US AB 2.0 (1999-09-01,
   via the unwrapped copy), and for the editors SoD 3.0 (2000-02-29),
   German SoD (06-14), French SoD (06-22). Same compiler, older source:
   differences in emission or inlining point at source or TU changes made
   before Complete.
4. **Whole-program recompiles with other compiler generations**:
   Buka SoD 2000 (every object RTM 8168, including the 26 objects that are
   RTM in Complete and the 145 that are SP3), Buka/China editors 2000 (RTM),
   French AB editors 2000-01 (RTM), CD Projekt 2002 (SP5) in three
   products, Buka 2003 (SP5), CD Projekt 2004 (SP6). An RTM build gives a
   second byte target for functions whose Complete object may be one of the
   26 RTM objects; SP5/SP6 builds change register allocation and some
   inlining (for example SP5 inlines `bitset<5>::reference::operator=` into
   `TScenarioCrossover::read` where SP3 calls it).
5. **1999 RoE builds**: US 1.0/1.1 (3DO, `/Oy-`), the demo and four
   localizer recompiles (no frame pointers). They show the source a year
   earlier (fewer RTTI types: 18 against 66; no IFC; different KERNEL32/
   USER32 import sets) and, through the missing frame pointer, a second
   register-allocation view of each function.
6. Product variants of one source: RoE product (German 1.3, CD Projekt
   2002 RoE), AB product (French AB 2.1, Hungarian AB 2.2, CD Projekt 2002
   AB), SoD/Complete product. Functions present in one product and not
   another identify the conditional code.

Builds that add nothing beyond Complete: Czech Collector's, US Platinum,
EU Complete disc and GOG English (same link); Spanish RoE (= US 1.1);
GOG Polish/Russian (= CD Projekt 2004 / Buka 2003 with a few bytes
patched); the SafeDisc `.icd` files (code encrypted; only `.rdata`,
`.rsrc`, headers and imports are readable).

## Campaign editor (h3ccmped)

Compared builds: SoD 3.0 (US), German SoD, French SoD, Buka SoD (RTM), CD
Projekt and Buka 2003 (SP5), AB 2.0 `h3camped`, French AB `h3camped`
(RTM). Scripts and outputs: `.../OX/ccfork/`.

- **`TScenario::_TImpl::setMap`** (Complete 0x408dd0, MAX 96.73) is
  byte-identical (addresses masked) in SoD 3.0 0x408d90, German SoD
  0x408da0, French SoD 0x408da0 and AB 2.0 `h3camped` 0x4071b0. The RTM
  builds (Buka SoD 0x408d50, French AB 0x407210) differ in one instruction:
  Complete 0x409086 `jb 0x40906a` is `jl` (the strength-reduced player-loop
  guard, the known RTM/SP3 delta). Every 8447 and 8168 build since AB's
  Campaign.cpp (compiled 1999-08-06) produces exactly retail's register
  assignment, so the setMap source has not changed since AB and the open
  tie is not a late source change. Only the SP5 builds (CD Projekt 0x408ca0,
  Buka 2003 0x408cd0) allocate differently (this/firstPlayer swap ebx and
  ebp), with the same call sequence. Untested lead: compile our Campaign.cpp
  with the pinned RTM back end and compare against Buka SoD 0x408d50, a
  second exact target.
- `importText` (0x405fc0) is identical in SoD 3.0, German, French and Buka;
  AB has neither it nor the `TImportTextFailure` RTTI, so it was added for
  SoD.
- **No code difference between SoD 3.0 and Complete** in any paired game
  function of the campaign editor (apart from switch tables). Buka's RTM
  build differs only by `jb`/`jl` flips on strength-reduced loop guards
  (`InitializeGameResourceTypeTraitsTable` 0x424f4c/0x425001,
  `_initPlayers` 0x422081, `TIndeterminateGeneratorTraits::initialize`
  0x432c2c/0x432cdb/0x432d2e).
- No out-of-line helper missing from Complete was found in any campaign
  editor. AB's `h3camped` uses an older ResourceManager (its trait tables
  call `loadText`/`loadSpreadsheet`, ostrstream, `reportMissingResource`
  and `LODFile::open` in the `g_resourceLodArchives` static constructor,
  where Complete uses `GetText`/`GetSpreadsheet` and `t_lod_traits`).
- **Anonymous-namespace numbers as compile clocks.** Each build's RTTI
  carries `?%<path><number>@`; inverting the number (homm3.core.retail_source)
  gives one plausible second per unit, confirming the generator on eight
  more images. Compile times found: SoD 3.0 incremental (Campaign.cpp,
  CampaignDoc, EditStartingBonusDlg, ScenarioPropsStartingOptionsPage
  2000-02-15 23:00-23:01; Campaign Editor.cpp 02-22; TownTypeTraits 02-24;
  ResourceManager 02-29 19:33:36); German 2000-06-14 23:07-23:10; French
  06-22 15:21-15:23; Buka 04-20 07:07-07:09; CD Projekt 2002-06-15;
  Buka 2003 2003-02-27; AB 2.0 1999-08-06 (Campaign Editor.cpp and
  CampaignDoc 1999-09-02); French AB 2000-01-13. Every full rebuild
  compiles the units in the same order: Campaign.cpp, TownTypeTraits,
  Campaign Editor.cpp, CampaignDoc, EditStartingBonusDlg,
  ScenarioPropsStartingOptionsPage.
- **Layout samples for the .bss/emission model.** Identical code, different
  anonymous-namespace names, different layouts:
  - `.bss`: CampaignEditorText `?akGeneralStringImp` at SoD 0x4c6fb0
    (early) against Complete 0x4c71f0 (late); Buka RTM matches Complete's
    CampaignEditorText order exactly, German/French/CD Projekt/Buka 2003
    move 2/11/20/17 symbols. herodefs `InitializeSSkillTraits`
    `aNameAutoStrs` Complete 0x4c7cb8, SoD 0x4c82cc. spelldefs,
    TownTypeTraits (`_s_akBaseName`, the initialize guard `$S`),
    creaturetype, Player (`aPlayerTraitsImp`, moved in German/French/Buka)
    and resourcemanager (`g_resourceLodArchives`, `LODPath`,
    `g_resourceCacheMap`) differ too.
  - Function placement: anonymous-namespace classes leave the early batch
    (`TScenarioStartingBonusCloner` destructor Complete 0x4053b0, SoD
    0x40eea0; `TStartingBonusSpellDlg`/`BuildingDlg` `OnOK`/`setBonus`/
    `create` move as well).
  - Template COMDATs: Complete places `vector<int>::~vector` /
    `_Construct<int>` at 0x436ea0/0x436ed0 after TownTypeTraits and
    `vector<char*>::insert` at 0x44c500 in textresource; SoD, German,
    French and Buka swap them (`insert` 0x436ed0, `~vector<int>`
    0x44c6e0), which explains the uniform +0x1f0 shift across the MFC
    region.
  - Suggested test: compile the campaign units at each build's path and
    second and compare with the per-build address maps
    `ccfork/dm-*.txt`.

## Game executable

Compared builds: Hungarian AB 2.2, French SoD 3.1, French AB 2.1, German
RoE 1.3, Buka SoD 2000 (RTM), CD Projekt 2002 SoD/RoE/AB and 2004 (SP5/
SP6), Buka 2003 (SP5), AB 2.0 (unwrapped), Czech Complete; the RoE builds
partly. The automatic lists were replaced by a comparison of each paired
function's ordered call list (pairs with sizes within 0.85-1.18), and every
hit was disassembled. Scripts and per-build lists: `.../OX/gmfork/`
(`ins-<build>.txt`; `agg.py nonexact` joins them with `match_baseline.tsv`).

- **Builds with Complete's compiler keep Complete's helper boundaries.**
  Hungarian AB 2.2: 5,428 pairs, 5,112 identical, 22 call-list differences,
  all product changes. French SoD 3.1 (16) and Buka SoD (22): besides
  product changes, two source changes made after SoD 3.1, both in functions
  already exact: `TSingleSelectionWindow::IsVersionCompatible` (0x589d30,
  0x265 bytes) does not exist in 3.1 (`OnNewPlayerMsg` 0x589fa0 and
  `OnGameHeaderInfoInitMsg` 0x58a440 call `_strcmpi` twice instead; French
  0x58a4e0/0x58aa60, Buka 0x589c80/0x58a200); and in 3.1 the
  `CNetPlayerHandlerPlayer` constructor (0x57c790) expands
  `CNetMsg::CNetMsg(eRS, ...)` plus an EH vector-constructor loop.
- **Product (`#ifdef`) differences, AB product** (Hungarian AB 2.2, French
  AB 2.1, CD Projekt AB, AB 2.0): `CheckAdvCheatCode` (0x402450) calls
  `advManager::UpdBottomView` twice and lacks `_strcmpi`,
  `game::ResetVisibility` and `ResetAllPlayerVisibility`; no force feedback
  at all (no IFC imports; the six `force_feedback::start_effect` and three
  `force_feedback::t_enclosure::start` calls are absent); some cheats are absent
  (`cheatKillSide`, `GiveArtifact`, `GetManaCost`); `SavedGameHeader::Load`
  (0x4bc750) places its `_Tidy` call differently.
- **SP5/SP6 inline more than SP3, never less** (CD Projekt 2002/2004, Buka
  2003 agree): `advManager::DoAdvCommand` (0x407b80, MAX 97.98) calls
  `advManager::UpdateScreen(0,0)` in Complete, SP5 expands it
  (`heroWindowManager::UpdateScreen`, `GameTime::Get`,
  `Process1WindowsMessage`); `ResourceManager::GetSprite` (0x55c7b0, MAX
  97.98) calls `map::insert` in Complete, SP5/SP6 inline it down to
  `_Tree::_Insert`, `_Dec`, `_strcmpi`; `VideoOpen` calls
  `BinkManager::OpenBink` out of line in SP5 (our source already calls it,
  `smackmgr.cpp:324`). The only bodies SP5 emits that Complete lacks are
  standard-library template members (set/map tree code in
  `combatManager::InitNonVisualVars`, 1039/198/89/62 bytes; an 81-byte body
  in `NewSMapHeader::Load`). No project helper is missing from `src/`.
- **The four dropped items of link-layout.md**:
  - IFC20: the French SoD's three extra IFC21 imports come from the IFC 2.1
    headers, not from extra game code. `??0CImmProject@@QAE@XZ` is out of
    line in 2.1 (inline in 2.0) and is called by `t_initializer` (French
    0x4b6380); `buffer_ifr_data`/`get_ffe_data` are two new protected
    virtual slots of the French CImmEnclosure vtable (`.rdata`
    0x63f668/0x63f66c). Complete's CImmEnclosure vtable (0x63e644..
    0x63e658) holds all six imported slots, so the dropped IFC20 name is
    not a vtable slot. Around the deleting destructor the French build has
    a `runtime_error`-derived deleting destructor 0x4b6d00, `runtime_error`'s
    destructor 0x4b6d30, `??_GCImmEnclosure` 0x4b6d80, then the
    `t_create_failure` copy constructor 0x4b6db0: no extra body there either.
  - KERNEL32 between dxplay and mousemgr: the order of first KERNEL32
    references in that stretch is the same in Hungarian AB 2.2, French AB
    2.1, German RoE 1.3, AB 2.0, CD Projekt 2002 RoE/AB and Buka 2003. The
    SoD-product builds (French SoD 3.1, Buka SoD, CD Projekt SoD 2002 and
    2004) add `GetFileAttributesA` right after `GlobalLock` (French
    0x4ed3b5, Buka 0x4ed0e5): the gamecontext install-detection body already
    documented for CD Projekt 2004. New: 3DO's own SoD 3.1 has it and AB 2.2
    does not, so Complete's source removed it. No build references a
    KERNEL32 name there that Complete lacks. `GetEnvironmentVariableA`
    (RoE, CD Projekt, Buka 2003) is C-runtime heap start-up (RoE 1.1
    0x5a1650, CD Projekt SoD 0x622c2f, right after `__callnewh`), not game
    code.
  - LIBCMT near `_beginthread`: `_beginthreadex` to `_atan2` spans 0x28d
    with identical internal offsets in Hungarian AB 2.2, French SoD 3.1,
    French AB 2.1, German RoE 1.3, Buka SoD, CD Projekt SoD and Buka 2003;
    no extra member anywhere.
  - (soundmgr was closed before this lane.)
- **RoE code that Complete dropped**: the `TCampaignBrief` handler for
  command 0x7802 does `sprintf("camp%02d.tmp")`, `_chdir("maps")`,
  `remove("campaign.tmp")`, `rename(..., "campaign.tmp")` (RoE 1.1 call
  0x46fbd4 to CRT `rename` 0x59a28f; Taiwan 0x5a15b8; demo 0x599c60), which
  is where RoE's `MoveFileA` import comes from. RoE also imports
  `GetDlgItem`/`GetWindowTextA`/`SetWindowTextA`, called just after
  `AppCommand` (RoE 1.1 0x41ec05..0x41eca1).
- **Debug remnants: none.** Every game build's only file paths are the
  `__FILE__` names of Remote.cpp and WINGRAPH.CPP (the build trees listed
  above). The demo adds demo strings ("The demo map could not be
  opened...", "buynow", `h3demo.h3m`). RoE keeps its cheat strings ROT13.
- Unresolved: in Hungarian AB 2.2 a few address stretches are longer than
  Complete's (ProcessOnMapHeroes..TransmitSaveGame +563 bytes, the
  `ResourceManager::Get*` stretch +276, around
  `kb::HandleAppSpecificMenuCommands`), probably AB-product code or
  function-discovery artifacts. In AB 2.0 and Taiwan RoE,
  `game::RandomizeEvents` (0x4c0cc0, MAX 93.4) calls `Random()` twice where
  Complete does not, and `value_of_hiring` (0x431bd0, MAX 98.19) calls
  `AI_consolidate_army` and `dump_extra_creature` in AB 2.0; both look like
  older source but were not checked against SoD-era builds.

## Not obtained

See "Still missing" in the round 2 section below; round 1's list was
largely resolved there.

## Round 2 additions (2026-12-07)

### How the new builds were obtained

- **Official US updates, applied.** With the user's approval the 3DO
  RTPatch updaters were run under Wine 11.8 in a throwaway prefix
  (`versions/_patchwork/prefix`, deleted), inside `bwrap --unshare-net`, on
  headless Xvfb, against copies of the base files (`-NOCONFIRM -NOBACKUP
  -NOUNDO -NOMESSAGE`; the "Heroes III Directory" prompt answered with
  Return). Scripts: `.../OX/patchfork/`. Each output's `SOURCE.txt` records
  the base and patch hashes.
- **Unwrapped copies of SafeDisc links** (third-party "fixed" executables)
  from GameCopyWorld (served to owners of the original), the Russian pirate
  compilation "12 in 1" (Nicol, `geroi-mecha-i-magii`, `hmm3.rar`), the
  Twilight #048 DVD, and GOG's Chronicles installers. They carry a few
  patched CD-check bytes and often falsified TimeDateStamps; their section
  layout identifies the original link. Kept for analysis only.
- **Patch archives:** the `video-game-patches_h` 7z holds the Japanese
  updates, whose LHA self-extractors carry full executables.
- **Chinese compilation DVD** `dvd_20210501` (`03.藏經閣DVD超白金收藏版-英雄无敌收藏全集.iso`):
  Wise installers carved with our own raw-deflate walker
  (`.../OX/searchfork/wisechain.py`, `mzscan.py`).
- A UDF reader (`udf.py`) for UDF-only discs (Score 259).

### New entries for the chronological catalogue

| date | release | publisher / language | binaries | link | status |
|---|---|---|---|---|---|
| 1999-02-18 (header) | RoE 1.0 "fixed" | third party | US 1.0 link with 23 code bytes NOPed (0xe431c-0xe455b), header date rewritten | same link, cracked | `v/roe-1.0-0218` (record only) |
| 1999-07-30 (street) / 1999-09-28 | RoE 1.1J (update 1.1a) | Imagineer, Japanese | Heroes3j.exe 1.1J (09-28, `E:\Heroes3\source\Game`) | recompile, RTM, no frame pointers | have `v/roe-jp-1.1a` (`video-game-patches_h`); Japanese discs not found |
| 1999-10-01 | RoE 1.2 | CD Projekt, Polish | only an LFPatch delta (`HOMM12PL.LFP`) against the unfound first Polish edition; the delta carries the new header: 122 C++ objects 8447 + 23 RTM | CD Projekt recompile | `v/pl-cdp-1999-roe-1.2-patch` (delta only) |
| 1999 (header edited to 2104) | RoE 1.1 | Simplified Chinese | HEROES3.EXE (149 C++ RTM, `.text` encrypted by a packer stub); H3MAPED.EXE 1.10 (`D:\Source.1\Editor\Editor`, RTM, unprotected) | recompile | have `v/roe-chs-1999` (game code packed) |
| 2000-02-14 | AB 2.0 | Simplified Chinese ("Localized by Shi Xiaoming") | H3BLADE image, all 169 C++ RTM, `.text`/`.data` encrypted, no loader found | recompile | `v/ab-chs-2000` (encrypted) |
| 2000-03-09 | SoD 3.0 (US) unwrapped | third party | Heroes3.exe = the SoD 3.0 ICD link, code readable | 3DO link | have `v/sod-3.0-us-unwrapped` (Twilight #048), `v/sod-us-unwrapped-nicol` (Nicol) |
| 2000-03-21 | AB 2.1 (US) | 3DO | h3blade.exe 2.1 (`C:\Dev\Heroes 3 Exp 2\Game`, unwrapped) | 3DO, SP3 | have `v/ab-2.1-us-unwrapped` (GameCopyWorld) |
| 2000-04 (header rewritten) | SoD 3.1 (English) | 3DO | heroes3_31_crk.exe (unwrapped 3.1 ICD) | 3DO, SP3 | have `v/sod-3.1-en-unwrapped`, `v/sod-us-unwrapped-nicol` |
| 2000-07-08 / 07-18 | SoD 3.1 | Simplified Chinese (`D:\Source_Code`) | **Heroes3.exe 3.1, 4,521,984 bytes, `/Od` debug-CRT incremental link** (07-18); h3ccmped (07-08, RTM, release); h3cmaped (= `e/zh-2000`) | recompile, RTM | have `v/sod-chs-2000` |
| 2000-07-10 | AB 1.3J | Imagineer, Japanese | SafeDisc loader + encrypted H3bladej.icd (all 168 C++ RTM) | recompile | `v/ab-jp-1.3` (encrypted) |
| 2000-07-07..2001-05-07 | Heroes Chronicles 1-8 | 3DO (GOG re-release) | 8 executables, `C:\Dev\HChron\Game`; ch. 1-6 SP3, ch. 7-8 C2 8799 | 3DO | have `v/chronicles-gog-2.1.0.4x` (ch. 1-4, 7-8 unwrapped by GOG; 5-6 never protected), `v/chronicles-unwrapped` (German 1-4, US 1, 7, 8 from GameCopyWorld) |
| **2000-09-08 00:50:34** | SoD 3.2 (US) | 3DO | official update output = SafeDisc loader + HEROES3.ICD 3.2; unwrapped copy readable | 3DO, SP3 | have `v/sod-3.2-us` (patched, encrypted), `v/sod-3.2-us-unwrapped` |
| **2000-09-08 00:55:07** | RoE 1.4 (US) | 3DO | Heroes3.exe 1.4 (unprotected; RoE product of the Exp 2 tree); h3maped 1.20 | 3DO, SP3 | have `v/roe-1.4-us` (patched from 1.0 and from 1.1, identical) |
| 2000-09-08 00:54:11 | AB 2.2 (US) | 3DO | official update output = unprotected H3Blade.exe, byte-identical to the Hungarian disc's | 3DO, SP3 | have `v/ab-2.2-us`, `v/ab-2.2-hu` |
| 2004 | Collector's Edition | Ubisoft, Europe | disc 1 HEROES3.EXE = the US Platinum file (Complete link, 467 bytes differ from GOG); editors = Complete's | same link | checked (item `heroes-of-might-and-magic-iii-complete-collectors-edition-europe`), not stored |
| 2015 | Score 259 DVD | Czech magazine | HEROES3.EXE = Czech Collector's file | same link | checked with `udf.py` |
| 2024 | GOG 77075 (EN) | GOG | Heroes3.exe = pinned link with 9 data bytes changed; editors identical | same link | have `v/gog-77075-en` |
| 2015-03-20 / 04-02 | HD Edition, Windows | Ubisoft/DotEmu | see the HD section | VS2012 port | have `v/hd-windows-steam-2015` |

Checked and not new: Collector's Edition disc 2 (extras only); DRS 2001
(`drs-0034`) SoD = Buka SoD 2000 with 10 bytes changed, its AB = AB 2.0
(SafeDisc), its Chronicles setup is not a RAR archive (not unpacked);
`her-3-rusandeng` and Gold Games #139 carry unwrapped AB 2.0 copies of the
1999-09-01 link; every magazine demo (PC Gamer 4.13, PC Zone #78, Computer
Games CGCD105, PC Open 30, Win.ini Plus 6/99, K-CD 9/99) is the same
English installer; PC Zone #78 and Komputer Świat GRY 09/2000 carry only
the US updates; Bravo Screenfun 01/2005 carries the German RoE 1.1
(a021825d). A 1999 Korean localization existed, but no copy was found.

### Four product links of one source state, 2000-09-08

Patching and the Hungarian disc show that 3DO linked four products from
`C:\Dev\Heroes 3 Exp 2\Game` within five minutes, all with Complete's
toolchain (SP3 back end, 26 RTM C++ objects):

| link | TimeDateStamp | `.text` size | functions paired with Complete | identical (masked) |
|---|---|---:|---:|---:|
| SoD 3.2 (`v/sod-3.2-us-unwrapped`) | 00:50:34 | 2,329,586 | 5,451 | 5,155 |
| **Complete 4.0** (target) | 00:52:05 | 2,328,082 | - | - |
| AB 2.2 (`v/ab-2.2-us`) | 00:54:11 | | 5,428 | 5,112 |
| RoE 1.4 (`v/roe-1.4-us`) | 00:55:07 | | 5,056 | 4,744 |

Together with SoD 3.0 (2000-03-09), AB 2.1 (03-21) and SoD 3.1 they form the
version ladder of 3DO's Exp 2 tree. Bodies that differ between SoD 3.2 and
Complete are product constants and switch tables (241 functions, mostly 1-16
bytes; `.../OX/patchfork/sod32-diff.txt`), among them non-exact functions
`oldmain` (MAX 89.18), `advManager::DoAdvCommand` (97.98),
`game::RandomizeEvents` (93.44), `townManager::Main` (96.51), `CastSpell`,
`AI_value_of_event`, `SetupCastle`, `TransmitSaveGame`, `DispatchEvent`:
for these, SoD 3.2 is a second byte target from the same compile session
whose differing bytes are known product deltas.

### The Simplified Chinese SoD 3.1: an unoptimized build

`v/sod-chs-2000/Heroes3.exe` (sha256 `7f6d7ba7...7e207`), linked
2000-07-18 06:03:59 from `D:\Source_Code\Game` (the localizer tree of the
2000 Chinese editors), all 172 C++ and 183 C objects VC6 RTM:

- **`/Od` with incremental linking and the debug CRT**: 10,468 jump thunks
  at 0x401005 lead to about 10,162 functions; classic `/Od` code (`mov
  [ebp-4],ecx`, all locals in stack slots, 90% EBP frames); `.text`
  3.85 MB against Complete's 2.33 MB; `.reloc` and separate `.idata`;
  "Microsoft Visual C++ Debug Library", `HeapValidate`,
  `OutputDebugStringA`. No PDB, no debug directory, no game assert strings.
- **Nothing is inlined and nothing is discarded**: every inline member,
  header helper and template body is its own function, and the debug link
  keeps unreferenced functions (no `/OPT:REF`). It is the direct witness
  of helper boundaries and of bodies Complete's link dropped.
- **The dropped IFC20 import (link-layout.md) has a strong candidate
  here.** The build imports `?ChangeParameters@CImmEnclosure@@QAEHPBUtagRECT@@JJKKKKKKPAVCImmEffect@@J@Z`
  and `?SetErrorHandling@CIFCErrors@@SAXK@Z`, which Complete lacks.
  0x535570 is an unreferenced thiscall wrapper (6 arguments, `ret 0x18`:
  a rect, three ints, two bools) that fetches an object through 0x407086 and
  calls 0x5351c0, which copies the RECT, calls a USER32 routine through IAT
  0x83fec0 with globals 0x823e60/64, builds flags 0x66/0x99 from the bools,
  calls `CImmEnclosure::ChangeParameters(rect, a,a, b,b, c,c, flags,
  0x80000000 x3)` at 0x535257 and on success stores the rect into a map at
  0x823e50. Both sit in the forcefeedback stretch right after
  `force_feedback::start_effect` (0x534b50). If Complete's source has the same unreferenced
  body, `/OPT:REF` discards it while its import stays named in the object:
  `ChangeParameters` is on link-layout.md's candidate list. Where
  `SetErrorHandling` is called was not traced; Complete keeps only one
  dropped IFC20 name, so at most one of the two can be it.
- Extra KERNEL32 users include `GetTickCount` from `font::DrawBoundedString`
  at 0x532bc0 and `DrawStringExecute` at 0x5326d0, and `GetFileSize`
  from the [Chinese font loader](../versions/sod-3.1-chs.md#text-entry-and-layout)
  at 0x5863b0 between hiscore and iconwdgt. The rest are debug-CRT names.
- 5 more RTTI types than Complete (`TReadFailure@TRawIStream`,
  `TWriteFailure@TRawOStream`, `strstream`, `basic_iostream`,
  `overflow_error`).
- **Paired through our own source compiled `/Od /ZI` (lane OU,
  `homm3 odbuild`).** The build's objects were `/Od /ZI` (edit-and-continue:
  0x40 extra frame bytes, ebx/esi/edi always saved), and VC6 RTM and SP3
  emit the same `/Od` code, so our units compiled that way (`odbuild
  compile`, keeping `/Gr`) are a byte reference: of our 10,481 functions,
  2,740 have masked bytes equal to exactly one `/Od` body, 3,525 more pair
  in emission order by instruction similarity (1,117 at >= 0.9), and 1,765
  `/Od` functions none of ours took are named from paired callers' call
  lists. Through names, 4,771 of Complete's 5,974 named functions pair;
  RTTI (only 60 `/Od` vtables carry it), vtable slots, unique strings,
  import sets and the call graph, checked against each function's
  convention and argument bytes and the link order, cover library code.
  Facts used: the `/Od` project was `__cdecl` (Complete's `/Gr` functions
  take their arguments on the stack there); `/Od` gives each local its own
  frame slot in declaration order from the frame pointer down (sibling
  blocks' same-named locals get separate slots), so `odbuild diff` prints
  the original declaration order of our variables (it took
  `town::BuildBuilding` from 99.58% to exact); inline functions are emitted
  behind their first caller and ordinary ones in source order, which tells
  an inline helper from an out-of-line one. Restored from it: the dropped
  `t_impl::get_boundary`, `move` and `change_parameters` and their
  `t_enclosure` forwarders (the missing IFC20 import), and game.cpp's
  `debugTrace` (the missing KERNEL32 import, `OutputDebugStringA`); see
  [link-layout](link-layout.md#the-four-that-were-left-lane-fi-2026-12-07).
  Leads not acted on: where the `/Od` build calls `TTextResource::operator[]`
  ours calls `GetText` (identical bodies, ambiguous; GetText is kept by
  rule), and SoD-era sites that index `mines`/obstacles directly where ours
  calls `GetMine`/`GetObstacle` (exact in Complete either way). The LIBCMT
  member behind `_beginthread` cannot be read here: the build links the
  debug CRT. Caveat: a localizer tree with changed font code (its
  `GetTickCount`, `GetFileSize` and "Init Font Error" loader are Chinese
  font code) and SoD 3.1's source, so a difference is a lead, not proof.
- **Lane FC (2026-12-09/10): the pairing redone, and what the bodies gave.**
  The units are compiled as the /Od project was: `/Od /ZI` and `__cdecl`
  (no `/Gr`, `/D__fastcall=`; a second `/Gr` compile only supplies our
  names). 9,019 of our 12,715 functions are then byte-equal to an /Od body,
  frame offsets included. Equal bodies name each other's callees and data
  field by field (`scripts/homm3/analysis/od_ours.py`), so one of many equal
  template instances is told by its callers; 11,508 of ours pair and 5,239
  of Complete's 5,974 named functions. The /Od link order is alphabetical
  by file name; our unit names that fall out of order show the original
  file names began otherwise (`rmg` between quicktownwindow and
  random_object_placer, `rmg_terrain` among the `t`, `rmg_voronoi` among
  the `v`, `rmg_support` among the `l`, `gamecontext` between inputmgr and
  kb, customcampaignwindow ahead of customcampaign).
  - **The frames are declaration order, not name hashes.** `/Od /ZI` (edit
    and continue) lays locals out as declared, `this` first; the name-hash
    buckets of plain `/Od` (behavior catalog E1) do not apply
    (`homm3.analysis.od_slots`, `homm3 odbuild frames`).
  - **A body byte-equal at /Od is not yet exact at /O2**: what a function
    expands matters as much. `TOverviewWindow::WindowHandler` went from
    98.29% to exact only with two facts together, each of which alone
    lowered it: a local in the static `get_last_backpack_index` it expands
    and two dead `if (rightMouse) break;` guards in its own body. Work a
    non-exact function together with the callees `odbuild ours` shows
    unequal.
  - **What /O2 drops still counts**: locals nothing reads
    (`townManager::BuyBuild`, two zeroed ints: 99.98% -> exact), local
    constants (`SetupCastle`), a guard that is constant false, two
    identical switch arms written out separately (`SetupCastle`, Dungeon
    and Stronghold: 99.45% -> exact), an `if` whose statement is empty
    (`~TSingleSelectionWindow`: Dreamcast's `if (!saveGameMode)
    del_Spr_from_Cache();` with the sweep compiled away; nothing at /Od,
    100% against 96.94% at /O2).
  - **Dreamcast-only calls are visible**: the /Od game has no
    `del_Spr_from_Cache` body or call (32 sites removed;
    `TCastleWindow`'s constructor 99.97% -> exact).
  - **Text lookups**: `TTextResource::operator[]` is a forwarder (0x41d320)
    to `GetText` (0x41d350): 1,418 calls in 411 functions against 75 direct
    `GetText` calls, all in the `Initialize*Text` loaders. Restored at 842
    sites; the copy retail retains (0x5cc8d0) is `operator[]`.
  - **SoD 3.1 is not Complete everywhere.** Written as the /Od bodies have
    them, `t_crossover_options::getText` with
    `SCampaign::findLatestCrossoverScenario` drops from 98.71% to 75.91%
    and `randomize_witch_hut` lowers `RandomizeEvents`. `RandomizeArtifact`
    is a full guard-and-price routine in SoD and three lines in Complete,
    but that is not a SoD-to-Complete change: SoD 3.1 already zeroes the
    roll right after making it (the priced map artifacts were switched off
    in RoE 1.4), and VC6 /O2 folds that body into Complete's three lines.
    The witch hut likewise filters the map's disabled skills in both
    builds; only the code shape differs ([dead code](../research/dead-code.md)).
    These are recorded beside the functions. Fitted exact
    bodies that contradict the /Od shape (`advManager::DoCombat`,
    `TViewArmyWindow::WindowHandler`) stay exact with the shape noted.
  - **Helper queue** (`homm3 odbuild compare`, callee by callee): the /Od
    build calls, where ours reads fields, `TPoint<unsigned>::x()/y()` (20
    functions), `TRmgMapItem::getZone` (17), a `(x, y) -> item` accessor of
    the random map (0x6014c0, 17), `type_random_map::get_width/get_height`
    (11), `SCampaign`'s score accessor (0x4a5e40, 7) and its two getters
    (0x4a29b0, 0x4a3920; restored in `ValidateVictoryLossConditions`, 12
    and 24 more callers to go), a `return m_2c > 0` predicate (0x496310,
    11). Ours calls where SoD 3.1 read fields: `hero::get_secondary_skill`
    (49 functions), `game::GetMine` (15), `army::get_owning_side` (14),
    `combatManager::GetObstacle` (7): later helpers, left alone.
  - `homm3 odbuild sites` lists the call sites of equal bodies whose
    callees paired apart and says what each row rests on: `distinct` (two
    different bodies: a real difference), `twin` (equal bodies told apart
    only by other sites' votes: a shape, not a spelling), `one-body` (one
    /Od function for two of our names). The former sprite and sample
    disposal overloads now share the single evidenced Windows helper
    [Dispose(resource*)](od-structure.md#resource-disposal-and-map-objects).
- Its `h3ccmped.exe` (2000-07-08, RTM, release) is 5,748 of 5,750 functions
  identical to the Buka SoD 2000 campaign editor: no new campaign-editor
  evidence. Its `h3cmaped.exe` is `editors/zh-2000` byte for byte. Both are
  optimized release links (no incremental-link thunks, no `.reloc`), unlike
  the game.

### SafeDisc: German RoE 1.2 and SoD 3.1

No unprotected copy of either German link was found (GameCopyWorld's German
entries are RoE 1.0 tools and the Chronicles; archive.org's other German
items are RoE 1.1 copies; web searches found nothing). The redump raw images
in `h3_german` do preserve SafeDisc 1's disc signature (deliberately bad-EDC
sectors: `sod/H3_Shadow.bin` 575 between LBA 0 and 11000 from LBA 841,
`roe/Heroes3.bin` 811 from LBA 807; scanner `patchfork/edcscan.py`), but no
static SafeDisc 1 key derivation is documented, and running the loader would
need a drive emulator that reports raw read errors. The German RoE 1.2 key
also depends on which German RoE disc the update expects. Not attempted.

### Other comparisons

New `fncmp` runs (raw JSON in `cmp/`): unwrapped SoD 3.0 5,453 pairs / 5,139
identical; SoD 3.1 (English) 5,452 / 5,141; AB 2.1 5,429 / 5,099; Japanese
RoE 2,678 / 602 (older source, like the other RoE builds); Chronicles World
Tree 4,552 / 3,632, Fiery Moon 4,494 / 3,590, Warlords 4,552 / 3,637, Sword
of Frost (C2 8799) 4,504 / 3,449. Helper-boundary validation was not repeated
for these: the SP3 builds of the Exp 2 tree behaved like the French and
Hungarian ones in round 1.

### Still missing

- US RoE 1.2 and 1.3 game executables: no 1.0->1.2 or ->1.3 update was
  found (only ->1.4 and 1.0->1.1); the 2001 Wayback captures of
  3do.com/support carry only the final set (->1.4, ->2.2, ->3.2).
- German RoE 1.2 and SoD 3.1 code in clear (see above).
- Japanese discs (RoE, AB, any SoD/Complete), the Korean 1999 release, the
  first CD Projekt RoE edition (1999), AB/SoD demos (no evidence any
  existed). The [Chinese discs](#chinese-discs-and-chronicles) supplied
  the missing readable AB and RoE games.
- Not read: Igromania 1999-05 and SOS #1 (UDF-only; `udf.py` can now read
  them), PC Action 06/1999 and PC Games 07/1999 (large 7z), the
  `h-3-ro-e-ab-so-d` RAR repack, the Chinese Chronicles installers, two ACE
  2.0 archives from GameCopyWorld ("Complete v1.2 US/Canada" and "Complete
  v1.0 English" fixed exes; in `patchfork/gcw/dl/`, need an ACE 2.0
  extractor).

## HD Edition (Ubisoft/DotEmu, 2015)

A port of the original game source to SDL2/OpenGL ES (ANGLE on Windows),
RoE content only at launch (AB/SoD were never added officially). DotEmu's
tree was an SVN export of 2014-11-28
(`D:\heros\sources\svn_export_28112014\homm3 2.0\src\`).

| build | date | binary | compiler | symbols / debug | status |
|---|---|---|---|---|---|
| Windows (Steam app 297000), game | 2015-04-02 07:55:10 | `HOMM3 2.0.exe` 3,595,896 bytes | VS2012 (LINK 11.00, MSVCR110/MSVCP110), dynamic SDL2, steam_api; **wrapped by Steam DRM (SteamStub: `.bind` section, `.text` encrypted, entropy 8.0)** | RSDS record naming `D:\heros\sources\svn_export_28112014\HOMM3 2.0_SteamR - release ANGLE\HOMM3 2.0.pdb` (PDB not shipped); 262 RTTI types (the game's polymorphic classes: `CAdvPopup`, `CBonusDlg`, `CHeroDlg`, `CNetMsgHandler`, `Bitmap816`, ...); 442 "Assert Failed" and many `DOTEMU_ASSERT(...)` sites with `__FILE__` names `src\advmgr.cpp`, `src\game.cpp`, `src\hero.cpp`, `src\kb.cpp`, `src\netplay.cpp`, ... | have `v/hd-windows-steam-2015` (archive.org `heroes-3-hd-edition-cz`, a Czech-translated copy of the Steam install) |
| Windows, map editor | 2015-03-20 10:49:31 | `mapEditor.exe` 4,516,984 bytes, FileVersion 1.20, "The 3DO Company" | VS2012, static MFC 11 (feature pack); also SteamStub-wrapped | 861 RTTI types; no debug record. The original RoE 1.2 MFC map editor rebuilt with a modern compiler | have, same directory |
| Windows, launcher | 2015-03-20 | `HOMM3Launcher.exe` (Qt 5) | VS2012 | none | have |
| Android 1.1.6 | 2015-09-25 | `libhomm3.so` (ARMv7) | GCC/NDK | **unstripped dynamic symbol table**: 7,187 symbols, about 5,500 functions with C++ signatures | have `v/hd-android-1.1.6` |
| iOS 1.1.8, 1.2.0 | 2015 | armv7 Mach-O | Clang | stripped (13 symbols) | 1.2.0 have `v/hd-ios-1.2.0`; 1.1.8 and a 1.2.0 IPA zip available (`Heroes__of_Might___Magic__III___HD_Edition_1.1.8_ios_0.0`, `heroes-iii-hd-edition-ubisoft-v-1.2.0`) |

Steam received at least three updates in 2015 ("Update #3", March 2015);
the archived copy is the 2015-04-02 build. A current Steam install should
be compared with it (hash and TimeDateStamp of `HOMM3 2.0.exe`).

Both Windows executables are SteamStub-wrapped: headers, `.rdata` (RTTI,
strings, imports) and resources are readable, the code is not. Unwrapping
SteamStub is a documented static transformation (the open-source Steamless
tool implements it); a Python reimplementation, or the user's own Steam
install (possibly the same wrapped file), is needed before any code
comparison.

How to use them against Complete:

1. **Names.** Label the HD Windows exe's functions from `libhomm3.so`
   (same source, same strings): pair by unique string references and by
   call-graph order across the two ports, then carry the names into
   Complete through the same anchors (`fncmp.py`'s string and call-graph
   passes work across compilers; masked-byte hashes do not). Result: the
   original name and parameter types for each Complete function that
   survives in the port, `const`/reference/`bool` facts, and the names of
   inline helpers that the port emitted (the 765 weak symbols).
2. **Classes.** The HD exe's 262 RTTI types and their base-class arrays
   give the polymorphic class hierarchy as DotEmu's tree had it; the map
   editor's 861 types do the same for the editor (497 types not in
   Complete's h3maped RTTI are mostly MFC 11; the game-editor classes can
   be compared one by one with Complete's 566).
3. **Code shape.** VS2012 inlines far more aggressively than VC6, so its
   code cannot testify to VC6 helper boundaries; use it only for
   statement order, constants and the existence of functions.
4. **Assert and log sites.** The exe holds 1,158 `src\*.cpp` path strings
   (one per assert/log site, string pooling off) and 442 "Assert Failed"
   strings: a function that contains such a site is attributed to its
   source file. DotEmu's `DOTEMU_ASSERT` expressions are port code; check
   whether any original assert expressions survive.


## Game data (LOD archives)

Complete's `H3bitmap.lod` (105,724,954 bytes, sha256 `774cbfa7…a5a8`) and
`H3ab_bmp.lod` (44,019,475 bytes, sha256 `3cc4256e…f347`) come from the
Platinum (USA) disc 3, which is Complete disc 1; the EU 2000 Complete disc has
byte-identical archives, and SoD 3.0 US's `H3bitmap.lod` carries the same
editor texts. Copies, member listings and extracted editor texts live outside
the repo under `homm3-orig/data/<release>/`, each with a `SOURCE.txt`.
Complete searches `h3bitmap.lod` before `h3ab_bmp.lod`, so the latter's
older AB-era texts are shadowed.

`CmpEditr.txt` (163 CRLF records: a note line, then 14 headings each followed
by its strings) has exactly `CampaignEditorText.h`'s groups, order and counts
(General 50); the loader's `baseID = 2`, `+= n + 1` lands on each heading.
The AB-era copy has 41 general strings and lacks the text import/export and
campaign-version entries.
