# Data layout

How VC6 places globals and statics inside one object's `.data` and `.bss`,
measured with the pinned compiler (`game_o2_mt_gr_windows` flags) on
generated test units. Each unit placed hundreds of objects of every size
and kind after `char p[n]` arrays with n = 1..17, 259, 260 and 297, and
the placement was read from the COFF symbol table. The size-from-slot proof
(see [data matching](../tooling/data-matching.md#verified-game-bytes)) uses
these rules.

## Order

- `.data` (initialized) is emitted in definition order.
- `.bss` holds two runs. Objects defined without an initializer come
  first, in an order VC6 derives from each symbol's own decorated name;
  objects defined with an explicit zero initializer (`int x = 0;`) follow,
  in definition order. Measured on a scratch source of fourteen globals,
  and visible in retail: the `global` object's `.bss` ends with 26 objects
  (0x6989c8..0x698a3b) in the order Dreamcast's `global.cpp` defines them,
  each a zero in Dreamcast's `.data`.
- The name order is a property of the names alone: renaming one local
  static moves only that static, and adding an unrelated global inserts it
  without reordering the rest (measured on the editors' cspriteframe.obj).
  The rule is recovered below ("Uninitialized data: the front end's symbol
  tables"); `homm3 verify bss-order` implements it.
- So the retail order of an object's uninitialized globals verifies their
  original spellings. Compiled under Dreamcast's names, in reversed
  definition order, the 45 uninitialized objects of `global`
  (`giSetupGameType` .. `bShowIt`) come out in retail's address order
  exactly, the byte flag `gbRetreatWin` flush behind `gLastFilename[351]`
  included; under this tree's `g_` names they do not. The ten `terrain.h`
  masks under Dreamcast's names (`kDirtMask` .. `kRockMask`) come out as
  Lava, Rock, Dirt, Snow, Rough, Swamp, Subterranean, Water, Grass, Sand,
  the order of every retail mask run's stores. Independent C1 runs of one
  source can still order `.bss` differently (see [inliner](inliner.md)):
  the anonymous-namespace names, which hold the compile second, are keys.

## Sections and literals of initialized data (lane OX, 2026-12-11)

Inside one `.data` or `.rdata` section objects lie in definition order
(above), but the sections themselves, and the string-literal COMDATs the
tables point at, are created from the unit's LAST definition backwards,
before any function. Scratch units (`/O2 /Gr /GX`):

- `const R tA[] = {.."A1".."A2"}; R tC[] = {.."C1".."C2"};` gives
  `.data` (tC), "C2", "C1", `.rdata` (tA), "A2", "A1": the later table's
  section and literals first, each table's literals last-first. Swapping the
  two definitions swaps the two groups. Functions come behind all of it.
- So an object's literals that stand AHEAD of its main `.data` in retail
  belong to tables defined BEHIND every `.data` definition (cmbtmgr,
  townmgr), and a table's names in reverse order are the normal case.
- A float literal (`1.5f`) is a COMDAT numbered when its first user is
  emitted, behind everything above; a named `static const float` is part
  of the main `.rdata` at its definition (ai_player 0x63ac78).
- VC6 drops an unread function-local `static const` array in Complete.
  The SoD `/Od /ZI` profile keeps it. The two resource display functions
  produce 28 bytes of read-only data in Complete and 56 in SoD. The
  sprite fallback at the end of the resource manager table similarly
  brings its size from 192 to 204 bytes. Unreferenced constants that
  survive optimization need external linkage or a reader removed by
  `/OPT:REF` (spells 0x6422fc).
- An array of an 8-byte class makes the main `.rdata` section ALIGN_8.
  The flat `TAdventureObjectType[]` table in objnames has four-byte
  alignment at 0x63a6e4. Each variant ID precedes its base ID.
  In Chinese SoD the `type_func_button` vtable at 0x7b11fc occupies
  52 bytes plus 12 for incremental linking and alignment. The next
  menu's three button rectangles begin at 0x7b1240, four bytes past
  that boundary. Three records of four shorts give this alignment in
  VC6. Three arrays of shorts start four bytes early until the alignment
  after `TCampaignWindow` absorbs the difference. Comparing both links
  removes the two false vtable extent differences. In Complete the same
  rectangles at 0x63bbf0 immediately follow the vtable at 0x63bbbc.
  Both representations give the same movsx loads in both games.
- The same holds for `.data` (lane FZ, 2026-12-12, scratch units): a
  function-local `static P t[2]` of `struct P { long a; long b; }` gives
  the section 0xc0400040 (ALIGN_8), `static long t[2][2]` 0xc0300040. A gap
  of four zero bytes ahead of an object's first table is therefore the
  table's element type, not an object (sacrifice_window 0x6830a4: the
  tables are `POINT[]`, as Dreamcast types them).
- An unreferenced initialized static keeps its cell and its symbol: a file
  `static int x = 1;` and an unreferenced local `static int y = 3;` both
  stay in `.data`, in definition order with the referenced ones (newgame
  0x681718; winmgr's `currScreenShot`, whose function `/OPT:REF` drops).
- Every initializer the front end folds to zero bytes goes to `.bss`, so a
  zero in `.data` is part of a nonzero object or padding: `0.0f`, `-0.0f`,
  `0.0`, an enumerator 0, `false`, a null pointer, `char s[4] = ""`,
  `char s[] = ""`, `P p = {0, 0}` and `int a[2] = {0}` (one scratch unit,
  all ten in `.bss`).

A class's vtable is emitted with the first constructor body the compiler
generates: an ordinary out-of-line constructor emits it at its definition,
even when every call expands it and `/OPT:REF` drops the body; an inline
one emits it where its first caller expands it, with the class's
destructor batch behind that caller. VC6 expands an inline function
defined after its caller. Unreferenced inline bodies are compiled (an
array of class objects in one emits `??_H` there) but emit no literals
and no vtable.

## Uninitialized data: the front end's symbol tables

Recovered 2026-12-06 from the pinned C1XX.DLL 12.00.8472 (and C1.DLL for C)
and confirmed on scratch units of up to 2,048 globals compiled with the
game profile: zero violations over every experiment (about 5,000 symbols
in 60 units). Every `.bss` section of the objects that do not read a
precompiled header follows it (`homm3 verify bss-order --model`): the
game's 118 (111 entirely, 7 end in their explicit zeros as rule 5 says),
the map editor's 28 and the campaign editor's 24 (one each ends in an
explicit zero, Victor's `g_victorAttachCount`). The objects that read
`stdafx.h` through `/Yu` follow rule 6 instead.

The front end, not C2, decides the order: the IL it hands the back end
(`/d1il`, [il-format](il-format.md)) already lists the global symbols in
the final `.bss` order (handles numbered in definition order, records in
walk order), and C2 lays `.bss` out in record order.

1. **The name hash** (C1XX 0x10401213 and its twin 0x10450c05, which intern
   identifiers; the lexer computes the same value inline while it scans an
   identifier, 0x1040d7ab..0x1040d8bc): over the name's bytes,
   `h = (h >> 4) + 4 * h + c` in 32 bits (`shr edx,4; lea eax,[edx+eax*4];
   add eax,c`). The intern table has 2,048 buckets (`h & 0x7ff`, at
   `[0x104d2430]`), moves a found name to its bucket's head, and keeps
   `check = (h >> 16) ^ (h & 0xffff)` in the entry's +8 word.
2. **The tables.** Each scope that holds variables keeps a hash table keyed
   by that 16-bit check: the file scope 1,024 buckets, a namespace 256
   (`check % size`; C1XX's generic tables compute a bucket as
   `hash(key) % size` with the size in a word, 0x1040bf5c, and insert at a
   bucket's head, 0x1040de5a). A bucket lists its entries most recently
   inserted first.
3. **The walk.** The uninitialized objects are emitted by walking the file
   scope's table bucket by bucket in ascending order. An entry that is a
   namespace (named, or anonymous with its internal name
   `?%<path><number>`) emits its own table there, recursively.
4. **What is entered where, under which name:**
   - a variable of the global namespace, a file `static`, an `extern "C"`
     variable, a `const` with a dynamic initializer: its identifier, in the
     file scope's table, at its **first declaration** (an `extern` in a
     header inserts it there, before any definition);
   - a variable of a namespace, `static` or not: its identifier, in that
     namespace's table (a static of internal linkage keeps its plain COFF
     name, so the object does not show the namespace: `std::_Ios_init`
     and `std::_Wios_init` of `<iostream>` are `__Ios_init`, `__Wios_init`);
   - a class's static data member: its decorated name, in the table of the
     namespace that holds the class (the file scope's for a class at file
     scope), at its declaration in the class;
   - a function-local static and its guard (`$S<n>`): the decorated name
     without the COFF underscore (`?x@?1??f@@YIHXZ@4HA`), always in the file
     scope's table, wherever the function is, when the function is
     defined. C1 (C sources) does the same with its own spelling
     (`?x@?1??g@@9@9`); a C file static compiled by C1 as `name$S<n>` (the
     Victor objects) is entered as `name`.
5. **The explicit zeros** (an initializer the front end folds to all-zero
   bytes: `= 0`, `= NULL`, `= {0}`) are not walked: they follow the walk in
   definition order. An object with a constructor or a dynamic initializer
   is walked like an uninitialized one. A zero string literal (`""`) is
   emitted into `.bss` as its own COMDAT.

6. **A precompiled header read with `/Yu` disables the walk.** The object
   then lists the symbols the precompiled part inserted, in reverse order
   of insertion, followed by the symbols the source inserted after it, in
   reverse order of insertion (scratch unit: header statics `hA hB hC hZ`
   and `extern gX`, then `aj zz bf cb q` and `f`'s `l1 l2` come out
   `gX hZ hC hB hA l2 l1 q cb bf zz aj`; compiled without the header
   precompiled, the same source gives the walk). Every map-editor and
   campaign-editor object built against `stdafx.h` shows it: their terrain
   masks are Rock, Water, Lava, Subterranean, Rough, Swamp, Snow, Grass,
   Sand, Dirt, the reverse of `terrain.h`'s declarations, in the
   candidate and in retail alike. `/Yc` and the game's `/YX` units (which
   create their own header) keep the walk.

   `/YX` keeps the walk when it REUSES a `.pch` as well, also one another
   source wrote (lane OY, 2026-12-11, scratch units and the game's
   `objnames`: a foreign `.pch` of its first 1, 2, 3, 4 or all 9 includes
   leaves its `.bss` guard, rows, nameBuffer). Any `/Yu` read reverses
   it, whatever the precompiled part holds: `objnames` with `/Yu` of only
   `va.h` (macros, no symbols), of `exceptions.h` or of its whole leading
   block gives nameBuffer, guard, rows at +0, +8, +0x10, retail's order
   and spacing (0x691688). So a reversed retail `.bss` means `/Yu`, never
   a `/YX` reuse, and a walk-ordered one rules `/Yu` out.

Measured consequences:

- Single-letter globals come out alphabetically (`h = c`), two-letter ones
  by `4 * c1 + c2 + (c1 >> 4)`: `pa` shares `of`'s bucket and `oe` precedes
  both. `aj`, `bf` and `cb` share bucket 500, so `int aj; int bf; int cb;`
  comes out `cb, bf, aj`, and `extern int cb; extern int aj;` ahead of the
  same definitions gives `bf, aj, cb`.
- Class statics `T::ak` (bucket 24) and `T::aj` (316) precede `::cb` (500)
  and `U::al` (762), `U::ai` (1007) follow it, whatever order the classes
  and definitions take.
- `namespace M` (bucket 77) and `namespace N` (78) put all of M's members,
  then all of N's, ahead of the global `bf`, `cb` (500); inside a namespace
  the order is the 256-bucket one.
- The terrain masks (`kLavaMask` 30, `kRockMask` 206, `kDirtMask` 243,
  `kSnowMask` 262, `kRoughMask` 467, `kSwampMask` 528, `kSubterraneanMask`
  794, `kWaterMask` 832, `kGrassMask` 952, `kSandMask` 991) are file statics
  of every including object, so they are fixed points of every game
  object's `.bss`: what retail places between two masks has a name whose
  bucket lies between theirs (or is a namespace entry there, or a decorated
  key there). `homm3 verify bss-order --unit X` prints those intervals.

Retail's order therefore constrains a name without proving it: a bucket
holds 1/1,024 of all names. It proves a spelling only together with a
candidate from native evidence (Dreamcast, Loki, Mac); an invented name
that merely lands in the right bucket is not a recovery.

An unreferenced static keeps its cell (lane OX2, 2026-12-11). A file
`static int x;`, an unreferenced function-local `static int x;`, a file
`static char c;` and a static object of a class with an empty inline
constructor all keep their storage in `.bss`, at their walk position, and
the object lists no symbol for them (scratch units: five 4-byte cells, three
symbols). So a retail `.bss` cell that no instruction references, between
two walked neighbours, is such a static of that object, and its name hashes
into the bucket interval of its neighbours; the candidate shows the same
cell only as a gap. `ai_player`'s `static type_AI_initializer` is one (a gap
between `const_artifact_effects` and `g_oneUseFlags` in the candidate, a cell
between `kSnowMask` and `kRoughMask` in retail, so its original name hashes
into 263..466), and Dreamcast's `CampaignBriefHandler::x`/`q` and binkmanager's
`gbPlayedThrough`/`bBinkNum`/`bMainDone` are others.

Observed while fixing the game's objects against retail (2026-12-06):

- Dreamcast's SH compiler shares the front end: a module's `.bss` symbols
  in Dreamcast address order follow the same walk under Dreamcast's names
  (text.obj, kbwin.obj, smackmgr.obj, resourcemanager.obj ...), and its
  `.data` keeps the explicit zeros in definition order. Dreamcast's `.bss`
  order is therefore evidence of declaration order within a bucket, of
  namespace membership (smackmgr's statics inside `SmackManager`), and of
  identity: a Dreamcast global whose name falls where retail keeps an
  unreferenced cell is that cell (kbwin's `iTempX`/`iTempY`, advmgr's
  `iThisMaxY`, inputmgr's `iLastBWOnScreenCheck`).
- A function-local static array with a dynamic initializer list
  (spellbookwindow's `level_strings`) is emitted with the explicit zeros,
  in definition order; only its guard is walked.
- Guards and dynamic initializers draw `$S<n>`/`$E<n>` from one counter
  per object: every namespace-scope object with a dynamic initializer takes
  three numbers (`$E`, `$E`, `$S`), and whatever the includes declare first
  shifts the count. A guard's walk key moves with that count, so where
  retail places a guard outside its key's interval (philai's `CheckDoMain`
  guard) retail's count differed, and no name fixes it. The count is
  evidence about the includes: `Editor/stdafx.h` (MFC) alone puts 198 names
  ahead of a source's first guard, and the editors' map-model and text
  sources that retail compiled without the precompiled header fit retail's
  walk only without it (MapEditorText, GameObject, Generator, ObjectSprites,
  TownTypeTraits, CampaignEditorText). CampaignEditorText's two
  `SText::initialize` guards and MapEditorText's remain 8 names above retail.
  The static data members that `bitmap16.h`, `palette.h` and
  `cspriteframe.h` declare through `resourcemanager.h`'s `csprite.h` are 8
  names, and without that include both text units' guards take retail's
  numbers; but h3ccmped's `TCampaign::_TImpl::importText`,
  `TCampaignMapWnd::initialUpdate` and the `TScenarioPropsSheet`
  constructor then lose their exact bytes (measured 2026-12-07 at
  c1cc3ee58; the three come back when Campaign.cpp reads `csprite.h`, not
  when a header declares 8 other static members), and h3ccmped's
  campaignmovie, campaignmusic and creaturetype guards and TownTypeTraits's
  first guard fit only with the 8 names. Those units reach
  `resourcemanager.h` through `campaignmap.h` and `ownership.h`, which use
  no CSprite, so no real include reconciles the two; the text units' 8
  names stay unexplained.

### Automatic header reuse in Chinese SoD 3.1

The original game keeps the same ten terrain masks in the same address
order in all 90 objects that have them. The order follows the name
hashes, starting with Lava, Rock and Dirt and ending with Grass and Sand.
Reading a shared header with `/Yu` instead puts Rock, Water and Lava
first. The difference is visible even in a unit with a mixed-case source
path. For example, the original contains `D:\Source_Code\Game\Remote.cpp`
at 0x7c9208, and the ten stores in that unit address masks laid out in hash order.

VC6 RTM with `/Od /ZI` distinguishes **creating** an automatic header
from **reusing** it. Creation folds the absolute source path to lower
case. Reuse preserves the spelling on the command line, including in
the anonymous namespace of CustomCampaign.cpp. Both keep the hash
order. A mixed-case path alone therefore does not identify `/Yu`.

The following controls used a common PDB and a common `/Fp` file in
each object directory. AdventureMapWindow went first, as in the
response file. The compiler clock followed each source's recorded
second. Setting `NO_FAKE_STAT=1` kept the headers' file timestamps
constant across those clock changes. Without it, VC6 rebuilt the
automatic header when the clock changed.

| Creator | Next compilation | Observed result |
| --- | --- | --- |
| `/Ycstring` | `/Yustring` | Mixed case, reversed masks |
| `/Ycstring` | `/YXstring` | CustomCampaign recreated the file and folded its path. Remote then reused it and kept its case. |
| `/YXstring` | `/YXstring` | Both kept their case and the mask order |
| `/YX` with the full leading include blocks | `/YX` | The differing blocks caused both files to rebuild the header and fold their paths |

The shared prefix in this link supplied `<new>` and `<string>`.
A project header with those includes followed by `#pragma hdrstop`
in the **source** also worked with plain `/YX`. Putting the pragma
inside the included file did not stop the scan. A named automatic
project header also worked, including a variant with `<windows.h>` and
`<vector>` after `<string>`. The four samples were AdventureMapWindow,
CustomCampaign, Remote and Artifact. The successful variants kept the
order, instructions and external references of all 1,597 emitted
functions. The original boundary, header name and full list remain
open. In particular `/YXstring` is a way to reproduce the boundary.

For the stock two-pass SoD link, 25 selected units were compiled with
`/FInew /FIstring /YXstring` and the shared file. All 6,469 emitted
functions retained their instruction bytes outside relocations, order
and external references. The other game objects were reused. The link
kept all 12,852 game addresses and successors, all 1,120 startup
pointers and the same 1,086 outstanding jump-order differences. The
15 reversed mask groups in the earlier mixed build all returned to
hash order. The raw comparison moved from 4,341,217 to 4,341,543 of
4,521,984 bytes. A separate control changing only AdvMgr had 4,348,273
equal bytes but still had 14 reversed groups. A downstream address
moving closer by coincidence can improve the file total.

The first remaining storage discrepancy in this range is in ArmyGrp.
The Angelic Alliance set belongs at 0x81febc, between the split window
and the construction guard. In Artifact the namespace containing the
recipes and traits belongs before the masks. Extrapolating the first eight
known compile times by response-file position puts Artifact near
05:45:19 UTC. The nearest candidate seconds on either side, 05:45:15
and 05:45:32, both reproduce those three arrays and the masks. Neither recovers the
guard at 0x8212e0 between the two string owners. Both leave the object
eight bytes short. Neither second is established by this observation.

For comparison, a surviving 3DO Windows project, Army Men, has
[explicit creation and reuse](https://github.com/OnyeNacho/ArmyMen/blob/1b4b9252f575c87e4fda1a9e281cc55384aac4d2/src/Armymen.mak#L2086-L2104)
and a [project header](https://github.com/OnyeNacho/ArmyMen/blob/1b4b9252f575c87e4fda1a9e281cc55384aac4d2/src/Stdafx.h#L8-L41)
covering MFC, DirectX, C headers including `<string.h>`, and game
declarations. That separate team's use of a project header gives no
evidence for the C++ `<string>` boundary in Heroes III.

### h3ccmped: object sizes against retail's spacing (lane FB, 2026-12-07)

An object's `.bss` size follows from its order: a one-byte guard that the
walk meets first is followed by the alignment of what comes next, and
retail's order tucks the same guard behind an array. Per object, from
the retail addresses of every placed symbol (`verify bss-order --unit`)
and the next object's start:

| object | candidate | retail | retail's order |
| --- | ---: | ---: | --- |
| artifact | 5,136 | 5,128 | slot masks (60), guard, `artifactSlotStrings`, combination table, traits storage, `aArtifactSlotTraitsImp`, `artifactStrings` |
| CampaignEditorText | 1,312 | 1,320 | the walk, with eight strings and both guards elsewhere (below) |
| creaturetype | 1,801 | 1,801 | `aNameAutoStrs`, `aPluralAutoStrs`, `special_ability_strings`, guard |
| GameResource | 41 | 37 | `pNames`, `aGameResourceTypeTraitsImp` (28), guard |
| herodefs | 1,601 | 1,601 | secondary-skill names, class guard, class names, hero names, secondary-skill guard, skill storage, descriptions, hero guard |
| Player | 200 | 193 | `aNames`, `aColorNames`, `aPlayerTraitsImp`, guard |
| PrimarySkillTraits | 32 | 25 | `pNames`, `aHeroPrimarySkillTraitsImp` (16), guard |
| SkillMasteryTraits | 28 | 25 | `aHeroSkillMasteryTraitsImp` (12), `pNames`, guard |
| spelldefs | 1,948 | 1,948 | guard, abbreviated names, descriptions, names |

Behind every other object of the image, MFC's, the CRT's and (since this
lane) Victor's included, the next one stands at the same distance from
retail's as the object itself. The three that move their successors are
artifact (+8), CampaignEditorText (-8) and GameResource (+8): everything
from MainFrame's object to the first common stands 8 bytes above retail.
Player, PrimarySkillTraits and SkillMasteryTraits end inside the
alignment of their successors.

In the four small editor units retail has the guard last. With the tree's
names that needs the guard's key above the namespace's and above
`pNames`' (Player 726 or more, GameResource 737, PrimarySkillTraits 919,
SkillMasteryTraits 927); only GameResource's `$S221` (749) is there, and
then no second from 01:43:00 to 01:44:30 gives `CampaignEditor\` or
`Editor\GameResource.cpp` a namespace between 737 and 749. No single
shift of the counter fits the other three (the nearest: Player -5..-3,
-1, 1..3, 5; PrimarySkillTraits 13, 16, .., 31; SkillMasteryTraits -5, 1,
4, 7, 10), and the functions' names in PrimarySkillTraits and
SkillMasteryTraits are inferred, so their keys are not evidence either
way.

CampaignEditorText's ten, with the walk buckets retail places each
between (the name's own bucket in brackets): `kReceiveBonusFmtStr` 91..116
[348], `kMapOldVersionFmtStr` 146..167 [450], `kHasPrologueStr` 203..229
[297], `kMapInvalidFmtStr` 275..307 [767], `kImportSucceededFmtStr`
572..586 [732], `kHasEpilogueStr` 658..691 [733], `kGiveBonusFmtStr`
694..706 [275], `kMapUnplayableFmtStr` 915..941 [36], the guards `$S467`
720..735 [966] and `$S476` 761..784 [109] (retail's `$S459`, `$S468`).
Retail's object starts at 0x4c6f50 and has four 4-byte alignment gaps,
ahead of the 8-byte `pAutoTextBuf` statics at 0x4c7068, 0x4c7090,
0x4c7148 and 0x4c7170.

What each of the three size-moving objects needs (lane OD, 2026-12-07):

- GameResource: the size follows from the order alone. Retail's `pNames`
  (8), `aGameResourceTypeTraitsImp` (28), guard (1) is 37 bytes; the tree's
  namespace first puts 4 bytes of alignment ahead of `pNames` (41). Under
  `CampaignEditor\GameResource.cpp`, as the campaign editor compiled its
  other copies of editor sources (Army, TownTypeTraits), the order fits at
  guard shift +1 only, in most seconds of the batch; at 0 in none.
- CampaignEditorText: laid out in retail's order (the eight strings in
  their windows) with the guards where the tree's numbers put them, the
  object is 1,324 bytes, 4 more than retail's 1,320 (now 1,312): fitting
  the strings' names alone moves everything behind it the other way. Both
  guards have to move as well, which takes the -8 (or -2, +4) counter shift.
- artifact (earlier reconstruction, since resolved): retail's order
  (slot masks, guard, `artifactSlotStrings`,
  combination table, traits storage and `aArtifactSlotTraitsImp` (both in
  the anonymous namespace), `artifactStrings`) is no walk of the tree's
  names under any path, second or guard number: `artifactSlotStrings`
  (key 902, fixed by its function's name and scope number ?CH@) stands
  ahead of `g_combinationArtifactTable` (635). The function's scopes ahead
  of the static and the names both differed. See
  [the two spreadsheet buffers](anonymous-namespace-names.md#the-two-spreadsheet-buffers-in-artifactcpp)
  for the shared source that orders them in all three images.

The counter as one solve over the campaign editor (lane OD, 2026-12-07).
Each walk-ordered (non-precompiled) object's guards were shifted together
by d and kept where every placed symbol of the object stays in walk order
(`build/` scratch `guards2.py`); the headers each object reads are ninja's
dependency lists (`ninja -t deps`; the `--beside` RawStream.h staged for
CampaignEditorText is no include of it). Allowed shifts: CampaignEditorText
{-8, -2, +4}; GameResource {-2, +1} and Player {-3, -1, +1, +2, +3} under
`CampaignEditor\`, SkillMasteryTraits {+1}; TownTypeTraits's first guard
{0, -2, -8}; campaignmap, campaignmovie, campaignmusic, creaturetype and
spelldefs their present 0 among many. A per-header delta (every reader of a
header shifts by it) has no one-header solution. Every two-header solution
gives +1 to `Editor/stdafx.h` (the one header GameResource, Player and
SkillMasteryTraits read and no other walk object does) and moves
CampaignEditorText alone by -8, -2 or +4 (its own header, its common.h or
its source ahead of `SText::initialize`); the alternatives move
`exceptions.h` by -2 or -8 with stdafx.h by +3 or +9, or `ownership.h` by
+4 with stdafx.h by +1. No evidence names any of them yet: no MFC header
adds 1, and CampaignEditorText's retail `.bss` holds exactly the tree's
static members (its four gaps are the alignment of the 8-byte buffers), so
no extra or missing group member is visible. TownTypeTraits's second guard
needs one number more than its first, between its two functions, which no
header delta gives. This is the campaign editor alone; the map editor's
non-precompiled readers of the same headers and the game's readers of the
shared ones are further constraints not yet in the solve.

What a developer of 2000 would have had in `stdafx.h` (lane OD,
2026-12-07), measured as GameResource's guard (221 now, 222 wanted): VC6
AppWizard's block (`VC_EXTRALEAN`, afxwin, afxext, afxdisp, afxdtctl,
afxcmn) 221, the same without Automation's afxdisp 221; VC5's block
(no afxdtctl) 219, without afxdisp 214. On either: `<afxadv.h>` (the MRU
list) +2, `<afxmt.h>` +5, `<afxcview.h>` +6, `<afxole.h>` +41,
`<afxdlgs.h>` and `<afxtempl.h>` 0; `<string>`, `<vector>`, `<map>`,
`<list>`, `<set>`, `<algorithm>`, `<fstream>` 0, `<iostream>` +11,
`<locale>` +1. So only VC6's block with `<locale>` gives 222, and
`<locale>` reads `<string>`, which the precompiled readers show was not
precompiled. CampaignEditorText's strings are namespace-scope references
with dynamic initializers, three numbers each, so its -8, -2 and +4 are
3k + 1 (k = -3, -1, +1): it too needs one single number that the
TownTypeTraits, campaignmovie, campaignmusic, campaignmap, creaturetype
and spelldefs counts do not get. `exceptions.h` is the one header all four
units needing that number read, and among the others only TownTypeTraits
reads it; Loki's h3maped exports one static of the family
(`TAllocationFailure::_s_kMessage`), as the tree has. (TownTypeTraits's
fit sets come from a key function that files its anonymous namespace's
plain statics, `kCastleGenerator1Traits` ..., at file scope; they are not
reliable.)

With the anonymous namespace's plain statics keyed in their namespace
(`plain_namespaces`, 2026-12-07) and the allowed shifts read from each
compiled object against its delinked retail object (`.bss` symbol order of
`objdiff/target`, names normalized; the delinked campaign editor objects
carry no guard names for CampaignEditorText, whose set stays the linked
one): TownTypeTraits's first guard ($S42) admits 0, -2, -6, -8 and its second
($S287) +1, +2, +7..+10, no common shift; the map editor's walk objects
whose guards the delink names are rmg, rmg_terrain, objecttype,
creaturetype, herodefs, spelldefs and objnames, and only objnames
(0 among -9..+7) has every other symbol in walk order; the rest carry an
anonymous namespace whose retail name (path and second) is unknown, so
their guards' intervals are not yet evidence. GameMap, Tile, PannerCtrl
and MapEditorText emit guards the delinked objects do not name. The joint
picture is three single numbers: one for the readers of `Editor/stdafx.h`
(GameResource, Player, SkillMasteryTraits), one between TownTypeTraits's
two functions, and CampaignEditorText's 3k + 1; the last cannot be the
same +1 as the others unless its own strings differ, which its retail
`.bss` rules out.

What takes a counter number without leaving a byte (lane OD, 2026-12-07,
scratch units, the game profile; a guarded local static's number read
behind each construct): +1 and no storage for a static data member declared
in a non-template class and not defined in the unit (`static int s;`,
`static const int kX;`, `static const char* s_a[3];`, a nested class's), and
for the instantiation of a class template that declares one (`TT<int>` used,
its member not); +1 with storage for a local static with a dynamic
initializer (its guard); +3 with storage for every namespace-scope object with
a dynamic initializer, even an unreferenced `static const int kY = five();`
whose initializer is an inline call. Nothing for enums, typedefs, using-
declarations, externs, static member functions, constant-initialized local
or namespace `static const` scalars and tables, unreferenced inline
functions with statics, uninstantiated templates. VC6 rejects an in-class
`static const int kX = 5;` (C2258), which is why the code base spells its
counts as enums. So the three places take one undeclared-elsewhere static
member (or one template instantiation) each: (a) only `Editor/stdafx.h` is
read by GameResource and Player and by no object that must stay; (b)
between TownTypeTraits's two functions; (c) CampaignEditorText cannot take
its 3k + 1 without storage at all (k != 0 needs a dynamic initializer, and
its retail `.bss` holds exactly the tree's), and no scope numbering of
`SText::initialize` puts its first guard (key window 720..735) there while
keeping `pAutoTextBuf@?5?` in its window (406..504). No natural form was
found for (a) or (b), and (c) is outside this model.

CampaignEditorText verified against retail (lane OD, 2026-12-07, with the
C1XX counter knob): the tree's source with the eight general strings
renamed into their windows and `HOMM3_C1XX_SSHIFT=22:-8` (eight fewer
counter numbers before `SText::initialize`) lays out all 178 `.bss` symbols
at retail's offsets (placed through link-diff's references; the delinked
target object puts SScenarioPropsCrossoverPageText's array 4 bytes off,
retail code reads it at 0x4c6fd8), 1,320 bytes. The eight numbers are
exactly the static members the object reads through `resourcemanager.h` ->
`csprite.h`: `Bitmap16Bit::red_mask`, `green_mask`, `blue_mask`,
`TPalette16::red_mask`, `green_mask`, `blue_mask`, `CSpriteFrame::div2mask`,
`div4mask`, every one a static member by Loki's h3maped symbols and retail
storage. So retail's object read `ResourceManager::GetText` without those
class definitions; `resourcemanager.h` forward-declares `CSprite` and needs
none of them, but dropping its `csprite.h` include would move every reader
(campaignmovie, campaignmusic, creaturetype and the game's), whose guards
the present names fit without the shift. The static members the other walk
objects read are as proven: `TAllocationFailure::_s_kMessage`, Hero.h's
traits pointers, `TGameObject::_s_objectTypeMap`, ObjectSpecializations.h's
and Town.h's traits and link-id members all have Loki symbols or retail
storage; none is a reconstruction's choice that could be an enum.

`resourcemanager.h` without `csprite.h` (lane OD, 2026-12-09, adopted):
the header declares `CSprite` and needed the class only for the inline
`Dispose(CSprite*)`. That overload moved behind the class in `csprite.h`
and was later retired after the [SoD jump analysis](../reference/od-structure.md#resource-disposal-and-map-objects).
At the time of the move, full builds of all three images kept every
function's MAX unchanged.
bss-misplaced game 196 -> 195, h3maped 1,025 -> 904 (MapEditorText
846 -> 727), h3ccmped 108 -> 23 with CampaignEditorText's eight remaining
names fitted (the object exact), campaignmovie and campaignmusic spelled
like campaignmap (`InitializeCampaign*TraitsTable`, `pAutoTextBuf`),
creaturetype at 01:43:32 and GameResource compiled as the campaign editor's
copy at 01:43:28 (both objects exact; GameResource needs no +1 any more).
Still open: Player (+1), SkillMasteryTraits (+9 now) and PrimarySkillTraits
(no fit with its inferred names), TownTypeTraits's second guard (+1 between
its functions), herodefs, artifact (+8 bytes: with CampaignEditorText's -8 and GameResource's +8
gone, it alone keeps everything behind MainFrame's object 8 above
retail), cspriteframe.
The campaign editor's RTTI emission order moved with the front-end heap
(data-order 10 -> 14; same-offset .rdata 5,506 -> 5,658, .data 987 -> 1,120,
.text 319,038 -> 318,325 bytes differing).

After the csprite.h change (lane OD, 2026-12-10): the four campaign-editor
readers of `stdafx.h` (GameResource, Player, PrimarySkillTraits,
SkillMasteryTraits) admit one common guard shift near 0, +3 (guard
intervals against each object's other placed symbols); 0 fails only
SkillMasteryTraits. +3 is VC5's AppWizard block (no afxdtctl) with
`<afxsock.h>` or `<afxmt.h>`, or one more header of three static members
(`bitmap16.h`, `palette.h`); the campaign editor imports no WSOCK32, uses
no MFC synchronization objects and no bitmap class in those units, so none
is a natural form. artifact: its two buffers' scope numbers and its guard
number cannot put retail's order in both the game (guard between the slot
masks and the combination table) and the campaign editor
(`artifactSlotStrings` before the combination table) with the
Dreamcast-named loader: `artifactStrings` sorts above the namespace in both
only at scope 17, where the game's guard would need number 11 (the tree
gives 20). Complete's Libraries objects (resource, sample, lodfile) run no
terrain-mask initializers in any image (the game's one unmatched
initializer sits between cspriteframe and cursor), so unlike SoD's they
read no mask header and their counters are unaffected.

What the unoptimized Chinese SoD 3.1 game (`homm3 odbuild`, 2026-12-10)
shows of these objects' `.bss`, from the data its paired /Od loaders
address (it has no symbols, so it orders the statics but does not name
them): artifact lays out the traits storage (0x820000, 4,608 bytes), the
slot traits (0x821200), the slot masks (0x821298), the first buffer
(0x8212d8), the guard (0x8212e0) and the second buffer (0x8212e8); its
loader is SoD's own (a six-entry column table local, separate loops), so its
scope numbers are not Complete's. herodefs lays out the secondary-skill
guard (0x826210), the class guard (0x826211), the hero names (0x826214), the
skill storage (0x826488), the class names (0x826648), the skill names
(0x826690), the descriptions (0x826700) and the hero guard (0x826850).
Retail Complete's game has names, three adjacent guards (skill, hero,
class), descriptions, then the storage, hero names and class names; with
the tree's names no guard shift and no anonymous-namespace second (path
`Game\herodefs.cpp`, 00:50..01:50) gives that order, with the storage at
file scope or inside the namespace, so herodefs's function or static
spellings or its function order differ from the tree's.

The earlier artifact model gave the two statics different names and put
the recipes outside the anonymous namespace. In that model the scope
numbers in the decorated names would put `artifactStrings` (scope 8, key
386) behind the namespace and so above 817, which scopes 1, 11, 12, 47, 59
give, and `artifactSlotStrings` (scope 39, key 902) between the guard and
`g_combinationArtifactTable` (635): scopes 4, 11, 12, 19, 25, 37, 49, 61.
The game's retail order (`artifactStrings`, then `artifactSlotStrings`, both
behind the namespace) wants the opposite of the second for the same source,
so those names could not reproduce both images. The two spreadsheet
blocks now declare the same local name in scopes 7 and 43.

#### What takes a counter number, and the guards as one cause (lane OB, 2026-12-07)

Measured by compiling probes into an h3ccmped unit and reading the number
of a guard defined behind them: a number is taken by every declaration of
a static data member of a class that is not a template (a nested class's
too), by every instantiation of a class template that declares one (a
`static int a;` in a template costs nothing until `X<int>` is used), and
three by every namespace-scope object with a dynamic initializer. Nothing
is taken by `extern` declarations, enumerations, typedefs, unreferenced
inline functions with statics, `throw`, `try`, temporaries or string
literals. By header, ahead of a source's own declarations:
`Editor/stdafx.h` 198 (without `<afxdisp.h>` 198, without `<afxdtctl.h>`
196, without `<afxcmn.h>` 170, `<afxwin.h>` alone 115; `VC_EXTRALEAN`,
`<afxtempl.h>` and `<afxpriv.h>` change nothing), `Editor/common.h` 14
(`<string>` 13, `exceptions.h`'s `_s_kMessage` 1; `CampaignEditor/common.h`
the same 14), `resourcemanager.h` 8 (the `csprite.h` statics), `va.h`,
`autoarrayptr.h`, `resourceptr.h`, `textresource.h` 0. So GameResource's
guard is 198 + 14 + 8 + 1, CampaignEditorText's first function sees 22
(its `ownership.h` reaches `resourcemanager.h`) and campaignmovie's 21
(`<string>` and `resourcemanager.h`).

Shifting every guard number of a unit by d (the static and function names
held), the guard-last order of retail's campaign editor and the
guard-behind-the-statics order of retail's map editor (where Player,
PrimarySkillTraits and SkillMasteryTraits walk too: aNames, aColorNames,
guard, namespace; namespace, pNames, guard) constrain d:

- GameResource, Player and SkillMasteryTraits together fit in -221..400
  only at d = -65, -59, -5 and +1 (-5 and +1 give the same keys: `$S216`
  and `$S222` hash alike). At +1 there are compile seconds for all three
  in the campaign editor's window (01:43:24..34 under `CampaignEditor\`:
  GameResource :26..:28 or :34, Player :24, :28 or :34, SkillMasteryTraits
  :24..:34 but :26) and for Player (01:40:43) and SkillMasteryTraits
  (01:41:42..45) in the map editor's second batch. No source of +1 or -5
  was found among the headers above.
- PrimarySkillTraits and SkillMasteryTraits read the same headers and get
  one number (`$S243`). With the tree's names their guards both exceed
  their `pNames` only at d = -236 and 553, so at least one of their
  inferred names (the function or the local static) is not retail's. The
  Loki pattern of the sibling tables (`a<X>Imp` filled by
  `Initialize<X>Table`, as for GameResource and Player) gives
  `InitializeHeroPrimarySkillTraitsTable` and
  `InitializeHeroSkillMasteryTraitsTable`; they fit the campaign editor at
  +1, but the first puts `pNames` in bucket 50, below every bucket
  PrimarySkillTraits's namespace gets at 01:40:43..46 in the map editor
  (61 and up), where retail has the namespace first.
- TownTypeTraits: `$S42` (`TIndeterminateGeneratorTraits::initialize`)
  fits only at 0, -2 and -8; `$S287` (`InitializeTownTypeTraitsTable`)
  needs +1, +2, +7..: the difference arises inside the source between the
  two functions, not in a header both read.
- CampaignEditorText's two guards fit at -8, -2 and +4. campaignmovie, with
  the same `resourcemanager.h` and `<string>` and one name fewer, fits at
  -7, -6, -1, 0 and 4 but not -8, so dropping the `csprite.h` statics from
  `resourcemanager.h` cannot serve both.

The +1 those three units need (lane OD, 2026-12-07): of the headers they
read, only `Editor/stdafx.h` is missing from TownTypeTraits (whose first
guard does not take the +1) and from CampaignEditorText, so the extra number
lies in what retail's stdafx.h read. Added one at a time behind it in
GameResource.cpp, no MFC header gives +1 (`<afxadv.h>` +2, `<afxmt.h>` and
`<afxsock.h>` +5, `<afxcview.h>` and `<afxhtml.h>` +6, `<afxdb.h>` +7,
`<afxdao.h>` +10, `<afxinet.h>` +12, `<afxole.h>` +41, `<afxrich.h>` +49,
`<afxodlgs.h>` +51, `<afxctl.h>` +71; `<afxdlgs.h>` 0); of the standard
headers only `<locale>` does (`<iostream>` +11, the rest 0). Nothing in
either editor's image shows `<locale>` in use, so it is a lead, not a
recovery; it would also enter every map-editor object through the
precompiled header.

No natural source reaches these numbers yet, and the local statics' names
(`pNames`, `aNames`, `aColorNames`) and two of the functions' names are
inferred, so nothing was renamed: fitting the four units at d = 0 would
take fitted names for both of Player's statics and for PrimarySkillTraits
or SkillMasteryTraits.

## Packing

Objects are packed without gaps beyond the alignment of the object that
follows. Object sizes and section sizes are not rounded up: a `char` or
`bool` directly follows a `char[n]` of any tested length, and 82 of the
tree's `.bss` sections have a size that is not a multiple of 4.

## Placement alignment

| Object | Placed on |
| --- | --- |
| 1-byte scalar or class (`char`, `bool`, `unsigned char`, a one-char struct) | 1 |
| 2-byte scalar or class (`short`, a two-char struct) | 2 |
| 4-byte scalar, pointer, enum, `float`, 4-byte class (`std::bitset<10>`, `struct { char x[4]; }`) | 4 |
| 8-byte scalar (`double`, `__int64`) | 8 |
| Class of 8 bytes or more, whatever its members (`struct { char x[9]; }`, a 212-byte `configStruct`) | 8 |
| Any array | max(4, the element's placement) |

Arrays are 4-aligned even when the element is a `char` and the array has
one or two elements; an array of 8-aligned elements (`double[2]`,
`struct { int a, b; }[2]`, `__int64[3]`) is 8-aligned. The rules hold in
`.data` and `.bss` alike.

Classes of 3, 5, 6 and 7 bytes are placed irregularly: a
`struct { char x[3]; }` after a one-byte array sits directly behind it, but
after a three-byte array it skips two bytes; a 5-byte struct skips four
bytes from some starts and none from others. The tooling does not derive a
bound from them.

## Function-local static names

Measured on scratch units (VC6 SP3, `/O2 /Gr /GX`) against clang 21
(`--target=i386-pc-windows-msvc`), 2026-12-05:

- cl's scope number (`?x@?N??f@@...`) is a running count of the scopes the
  function has opened so far, not an identity of the static's own scope. It
  never decreases in declaration order, but its value moves with every block
  above the declaration. Two statics can tie: in
  `{ { static int y = 2; } static int y = 3; }` no scope opens between the
  two declarations, and cl gives both objects the same decorated name
  (`_?y@?3??f@@YIHH@Z@4HA` twice in one symbol table; likewise a nested
  block's `z` and the function-scope `z` declared after it). `.data` holds
  the tied pair in definition order; in `.bss` their order comes from the
  names (see Order above), so the object alone does not tell them apart.
- What one statement adds to the count (2026-12-11, one function, statics
  declared between the statements): a braced `if` +3, an unbraced `if` +2,
  a braced `if`/`else` +5, an unbraced `for` with a declaration +1, a braced
  `while` +2, a `switch` +2, a braced `if` inside a braced `if` +6. The
  function body's first statics are `?1?`. A static's walk key moves with
  the count, so a static that retail walks elsewhere than this tree's may
  have been declared below other statements.
- clang's code generator numbers the same-named statics of a function 1, 2,
  3 in declaration order, whatever their scopes, encoded as rank + 1 (`?1?`
  .. `?9?`, `?L@` for the tenth, `?BA@` for the fifteenth). libclang's
  cursor mangling does not: it writes `?1?` for every one.
- cl folds a static it never has to store (a `static int y = 3;` that is
  only read): it emits no symbol, while clang still counts it.

So the declaration rank among a function's same-named statics is the
identity the two share. `homm3.core.msvc_names` spells rank 1 with the
canonical `?1??` alone and rank k as `?1??...$DECLk`
(`msvc_names.DECL_RANK`): the labels count it on clang's AST
(`retail_labels.data.static_local_ranks`, passed to `msvc_names.data`),
`mask_names` and `compare.canonicalize` take it from the order of cl's
numbers in one object. The comparison binds a claimed family by rank only when the
candidate emits exactly as many members as the model claims and the
claimed ranks are 1..n. Otherwise, and for a tie outside `.data`/`.rdata`,
the candidate's statics keep their own spellings (a `kept-raw` sidecar row).

## Sections and contributions

Game objects emit `.data` and `.bss` sections aligned to 4, or to 8 when
they hold an 8-aligned object (every object in the tree). LINK starts each
contribution on its section's alignment. An address that is not a multiple
of 4 therefore never starts a contribution; an address that is 4 but not 8
modulo 8 can only start a 4-aligned one.

## Consequence for a buffer's size

A buffer that ends before a verified neighbour in the same contribution is
shorter than its slot by less than the neighbour's placement alignment. A
neighbour on 1 byte fixes the size; one on 4 bytes leaves three sizes open.
Where the neighbour could open another compiland's contribution, the
contribution alignment bounds the gap instead (7 when the neighbour is
8-aligned).
