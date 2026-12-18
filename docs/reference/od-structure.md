# Simplified Chinese SoD 3.1 on `decomp-sod-chs-3.1`

The Simplified Chinese SoD 3.1 `Heroes3.exe` (`versions/sod-chs-2000-disc`,
2000-07-18, two months before Complete) was linked from `/Od /ZI` objects:
incremental link, no `/OPT:REF`, no ICF, nothing inlined. Its frames keep
every local in declaration order (edit and continue), its objects lie in
link order (alphabetical by file name) and each object's functions in
emission order. [retail-versions](retail-versions.md) describes the image;
`homm3 odbuild` (scripts/homm3/analysis/od_build.py, od_ours.py) pairs our
functions with its bodies. With `HOMM3_OD_BUILD_DIR` unset, the reader
prefers the original game disc. It also accepts the collection copy in
`versions/sod-chs-2000` and checks the restored image against the
[disc hash](retail-versions.md#chinese-discs-and-chronicles).
Three commands use that pairing.

- `homm3 odbuild score [UNIT ...] [--bank] [--write-readme] [--list KIND]`
  (od_score.py): every game function of ours, compiled `/Od /ZI` `__cdecl`
  without `/Op` as that project was (`homm3 odbuild compile`), scored
  against its paired body; the ledger is `config/od_baseline.tsv`. (Its
  int-to-float conversions stay on the x87 stack where `/Op` stores and
  reloads them.)
- `homm3 odbuild structure` (od_structure.py): source files, definition
  order and helper first users read from the link.
- `homm3 odbuild layout` predicts game code addresses from saved objects
  and compares the accumulated addresses, local spans and jump counts.

`homm3 odbuild link` and `homm3 odbuild exe-diff` link the whole
executable from the objects and compare it with the original
([Linking the executable](#linking-the-executable)).

The [SoD branch](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1)
targets both the functions and the entire executable. Where the versions
agree, keep one C++ implementation that matches with both compiler profiles.
Use `homm3 odbuild score --no-compile --list leads` on a populated object
directory to find paired functions that match Complete and differ in SoD.
The README counts current matches in both ledgers separately from MAX.
The SoD total includes unpaired definitions and known version differences.
Function scores mask relocations and compare identified call targets.
The executable still needs a byte-for-byte comparison.

### Addresses in shared game source

Keep the two Windows addresses together in both branches. `VA` identifies
the English Complete function. `OD_ADDRESS` identifies the Simplified
Chinese SoD 3.1 body after any incremental-link jump. Both take a virtual
address and a byte length. The Chinese length excludes the trailing
`int 3` space reserved for incremental linking. Place `OD_ADDRESS` after
the other addresses and before `DC_LOC`.

For example, `textEntryWidget::OnKeyPress` has `VA(0x005bac50, 0x4FD)`
and `OD_ADDRESS(0x6c99c0, 0x4c7)`. Both branches can record the pair
even though only the Chinese source subtracts two from the line count.
The [version notes](../versions/sod-3.1-chs.md) explain the difference.

`homm3 odbuild addresses textntry` reports available annotations.
Add `--write` to insert missing ones. The command joins the game ledgers
by unit and decorated symbol, checks the current source fingerprint
against the exact Chinese row and reads the extent from the pinned
image. It skips ambiguous and unpaired functions, shared addresses,
and functions without a corresponding source-file VA. Existing claims
are preserved. A conflicting pair needs investigation.

`homm3 odbuild claims textntry` checks the claimed ranges against the
saved Chinese objects in `build/od-build/obj`. It masks relocations.
Use `homm3 odbuild score textntry` for the comparison with call targets.
The address annotations do not participate in pairing or scoring.
An address on its own establishes neither byte identity nor a version
difference.

Keep shared changes in their own commits so either branch can take them.
Keep verified differences in behavior, localization and build inputs on the
branch for that release. A lower score by itself is insufficient evidence
of a version difference. The [reviewed exceptions](../../config/od_exceptions.tsv)
remain in the SoD total even when the SoD implementation matches.

## Predicting the incremental game code layout

`homm3 odbuild layout` reads the saved `build/od-build/obj` objects
and writes `build/od-build/layout.tsv`. Use `--objects DIR` to replay a
different snapshot. It needs all the game objects and performs no compile
or link. The run covers the game's ordinary `.text` contributions up to
the first Victor archive member. The separate `.text$x` handlers,
libraries, jump order within the ILT and other PE sections remain outside
the prediction.

VC6 RTM LINK.EXE (SHA-256
`08d3a4c9701c8f6c871b2c48bd74d07422aa1f86e5d9a4ddb2c9bd6a88b857e7`)
counts defined external functions at 0x4368b0. A file-local function
has no jump. A weak external resolved to a function has its own jump to
that body. At 0x436969 the linker allocates five bytes per x86 jump, a
leading unused slot, and spare bytes equal to the occupied jump bytes
capped at 65,535. For the native 10,468 jumps the next 16-byte boundary
from 0x401000 is 0x41a8f0, exactly the first game body.

At 0x4610ec the linker adds a quarter of the code contribution's raw
size, rounded down, except when the increment would be one byte.
The next COFF contribution requires 16-byte alignment. This explains
all 12,852 native spans after stripping trailing INT3 bytes. The last
initializer at 0x7324f0 ends after 29 bytes. Its register restores and
return precede 19 bytes of INT3 padding, exactly the seven reserved bytes
plus twelve for alignment. The scanner can thus separate the first archive
member even though it has no frame prologue or ILT jump. The existing
`victorLibMain` claim in `vendor/victor-4.11/viccore.c` independently
confirms the boundary at 0x732520.

The object prediction uses each file's median Chinese address among
paired functions defined by just that file. Files without anchors take
a provisional position from the reviewed Complete order where available,
then filename order. It retains the first COMDAT in object and
section order and accumulates addresses continuously from the PE code
base. The TSV gives local spans, jump counts and successor agreement
alongside the running address difference. A matching span can hide
different instructions. An unpaired row can have a counterpart the
pairer missed.

For the 146 game objects with the graphics cache reconstruction, the
7,024-byte shortfall before Victor breaks down as follows. Positive
values advance the next address.

| Contribution | Difference from the original |
|---|---:|
| Jump table and alignment before the first function | +352 B |
| 333 paired functions occupying more space | +14,016 B |
| 517 paired functions occupying less space | −20,048 B |
| 197 unpaired object bodies versus 163 unpaired original bodies | −1,344 B |

These are aligned spans including the linker's incremental space.
Permuting the same contributions preserves their sum. Changing the
pairing can move bytes between categories. Closing the overall gap
requires recovering different contributions, sizes or jump counts.

### Adventure manager and event handlers

Dreamcast's line tables put AdvMgr.h before CSprite.h, MapCell.h,
Hero.h and Town.h, then Game.h before Findpath.h in the adventure
manager. These are the files that supplied code, a partial order.
In SoD, `DoAdvCommand` uses the town location before the map center.
VC6 emits the helpers in definition order. The map center comes first
at 0x427380, the hero target at 0x4275a0 and the town location at
0x4275f0. Likewise `OnSameTeam` at 0x42a080 precedes the search cell
at 0x42a0e0. The drawing group starts with `TDrawParts` at 0x4339a0,
then the sprite wrapper at 0x433a50 and the mask index at 0x433ae0.

The manager can declare its pointers without including the map cell,
town or adventure window definitions. Dreamcast puts the animation
setter in AdventureMapWindow.h. Keeping its class there also lets the
manager and window headers stand alone. MapCell.h needs explicit struct
tags for three records whose names are also adventure flag enumerators.
The manager now places 325 of 349 functions at their original addresses.
The 48-bit mask still follows the cached graphic vector where SoD
emits it first. The exact include list remains open.

In events, the black box subscript at 0x52a4b0 precedes the market and
sign subscripts at 0x52a4f0 and 0x52a520. The string vector starts at
0x52a550. Including SeerHut.h through Game.h instantiated that vector
before the last two subscripts. MapCell.h already forward declares
`TSeerHut`. The clients using its members include its definition, and
game.cpp reads quest.h for `type_quest::update`. All 269 contributions
in events now have their SoD addresses.

`DoCombat` uses the same local order and six text subscripts at SoD
0x528470 and Complete 0x4ad470. With the old declarations in events.h,
Complete sometimes sank the reload of `iRightPlayer` into both winner
arms (99.62%). The AI headers already work together. Use ai_combat.h's
one quick combat declaration, ai_player.h for the army arrangement
wrapper and townmgr.h for the garrison event. The two switches are
declared with their defining units, `gbGoSoloTest` with the adventure
window and `gbInCombat` with kb. Those header homes are inferred from
ownership. Both compilers now reproduce the function from one body.

### Campaign heroes and artifact slots

The SoD calls from `t_scenario::initializeCrossoverHero` at 0x4f01c0
identify the operations. The jumps narrow the desktop declarations
further. The table uses the 7,124-bucket hash and takes the
bounds from adjacent known names. An isolated fit can be a collision.

| Hero method | SoD | Bucket | Bounds |
| --- | --- | ---: | --- |
| `void clear_spellbook()` | 0x4f0e90 | 3543 | 3542–3544 |
| `bool has_custom_bio() const` | 0x4f0ef0 | 695 | 693–695 |
| `void set_custom_bio(const char*)` | 0x4f0f20 | 6734 | 6734 |
| `TSex get_sex() const` | 0x4f0f60 | 3596 | 3596–3597 |
| `void set_sex(TSex)` | 0x4f0f90 | 102 | 102–104 |
| `const char* get_biography() const` | 0x56d090 | 5704 | 5704–5706 |
| `bool equip_artifact(const type_artifact&, TArtifactSlot)` | 0x57b770 | 6395 | 6395 |

The getters read a byte at +0x3d9 and a dword at +0x3d5 directly.
The flag is Boolean. Dreamcast already names the sex enum on the hero
traits. The older Dreamcast equip method uses a long, which would put
the Windows symbol in 2234. The value −1 starts the search for the first
legal slot at 0x57b77c. `eArtifactSlotAny` is our name for it.

With an int slot and a call to the biography setter, Complete's VC6
leaves a call to `_Construct<THeroID>` in the final append (96.16%).
A slot of type `TArtifactSlot` or long restores that expansion. The
first type is shared by the getter, the removal method and the equip
method. It matches all seven equipment loops and the append in both
builds. Changing the separate army and backpack index alone had no
effect. The local type remains an inference.

The two `t_campaign_state::get_hero_pool(int)` overloads agree on
the name independently at 0x4eeea0 (3030) and 0x4f1920 (4202).
`get_artifact_pool(int) const` at 0x4f1bd0 fits 3515. The definition of
`game::SetRandomHeroArmies` at 0x550cc0 fits an int and two bools
(2543, bounds 2539–2544). Dreamcast's int second parameter gives
2350. The desktop function ignores this parameter and all callers
pass false.

### Cursor messages and university visits

In cursor.cpp SoD places `game::GetTeamMask` at 0x4e88f0 and the
`CMCMoveHero` constructor at 0x4e8990. Including netmsg.h from game.h
reverses this pair. The Dreamcast cursor line table visits game.h,
then remote.h and netmsg.h. The game declaration uses no message
types. Its clients that construct messages read netmsg.h themselves.
All 54 cursor contributions land at the SoD addresses.

The change also exposed a load-order difference after
`do_multi_head_attack` in Complete's `army::do_attack` at 0x441610.
The Dreamcast line table reads terrain.h and struct.h before includes.h
and the army definition. It then visits the bitmap, sprite frame,
sprite, hex cell and combat manager headers in that order. Following
this sequence restores the argument reload before the local reload
and keeps the SoD function order. No combat statement changed.

The Dreamcast university appraisal (philai.cpp line 3708) predates the
split into a shared calculation and a map cell adapter. On Mac the
calculation at 0x13eb18 ends where the adapter starts at 0x13ebfc.
Both precede the Conflux purchase decision in `buy_special_building`
(0x13ed50) and the two war factory appraisals (0x13f074 and 0x13f1d4).
Putting both definitions before that first use removes a forward
declaration. VC6 emits the calculation with the purchase decision
(SoD 0x5e5d80, Complete 0x525bf0). In SoD the two helpers first needed
by `AI_value_of_event` now follow that function in the original order,
university at 0x5ea010 and war factory at 0x5ea040. Complete expands
the adapter and retains the war factory helper at 0x5297d0.

### The army window and artifact queries

The SoD incremental linker places the army group constructor at
0x71a9a0 in buckets 808 through 810 of 7,124. The Dreamcast
`const armyGroup&` and the desktop upgrade argument of type
`TCreatureType`, followed by three bools, give bucket 809. The
creature-only constructor at 0x71b010 also takes `TCreatureType`
(6864, between 6863 and 6864). The caller at 0x54cd90 passes
`hasAngelicAlliance` directly. An unsigned byte local introduces an
extra conversion at 0x54cf5c.

The lookup at 0x45cef0 fits `game::get_creature_alignment(TCreatureType)
const` returning `TTownType` (2755, between 2753 and 2756). The former
`getAlignment(int)` returning int falls in 2128. Both windows can now
pass the result straight to the portrait builder. With nested tests
for version zero and the base elementals, Complete kept a call to
`t_limit` inside the luck widget in 0x5f3b50 and expanded
`generator::update_bonus` in 0x4c67b0. A single short-circuit test
matches both callers and both retained lookup bodies.

All four results below travel in AL in Complete. Given the other
parts of the declarations, only `bool` of the two byte types fits
each SoD jump. The older Dreamcast signatures differ.

| Method | SoD | Complete | Bucket | Neighbor bounds |
| --- | --- | --- | ---: | --- |
| `hero::HasArtifact(TArtifact) const` | 0x56d440 | 0x4d91b0 | 3989 | 3989–3990 |
| `hero::IsWieldingArtifact(TArtifact) const` | 0x56d4e0 | 0x4d91f0 | 2386 | 2386–2389 |
| `hero::GiveArtifact(const type_artifact&, bool, bool)` | 0x57c0c0 | 0x4e3070 | 834 | 834–835 |
| `combatManager::ShotIsThroughWall(const army*, int, int) const` | 0x4b9600 | 0x467510 | 6401 | 6401–6402 |

The player query at 0x53d200 passes the artifact on to
`IsWieldingArtifact`. Its callers supply artifact IDs, so it uses
`TArtifact` too. Its name and full declaration remain open.
`playerData::hasGivenArtifact` with that parameter lands in 6244,
outside the observed 2047–2049 range.

### Ordinary helpers and inline virtuals

In six cases the optimized game expands an ordinary definition. Each
body occupies its own position before its callers in both the Dreamcast
source lines and the unoptimized SoD code. Explicit `inline` delayed
the bodies past the callers in SoD. The same ordinary definitions keep
all the Complete callers exact.

| Unit | Helper | Chinese SoD |
| --- | --- | --- |
| combatwindow | `TCombatWindow::convertID2HelpID` | 0x4ca810 |
| combatwindow | `TCombatWindow::set_rollover` | 0x4caa20 |
| hero | `UpdateBackpackItem` | 0x570390 |
| remote | `IsValidHuman` | 0x63a5d0 |
| swapmgr | `swapManager::update_artifact_widget` | 0x6b3e40 |
| winfile | `File::Exists` | 0x72aff0 |

Dreamcast places the three trade message constructors in swapmgr.cpp at lines
120, 130 and 151. Each of the next two local classes defines its
virtual just after its constructor (192 and 196, 512 and 518).
SoD emits `SendChat` at 0x6b2ad0 and `HandleNetMsg` at 0x6b37c0,
each before the corresponding pair of generated destructors. Defining
both methods inside their classes recovers all 70 positions. Keeping
the message types private to this source also preserves Complete's
`DoCombat` in events.cpp, the other reader of swapmgr.h.

SeerHutText.h describes spreadsheet columns. The name vector belongs
to seerhuttext.cpp and clients reach it through the reference in
seerhut.h. The text joiner is local to seerhut.cpp. Removing their
unused declarations lets the quest vectors precede the string vector,
giving the 220 bodies in seerhut their original addresses. In
advspells.cpp the point definition precedes `<limits>` in the stream.

Both rectangle overloads in `winmgr.h` are first needed by
`advManager::SummonBoat`. Chinese SoD's call at 0x445cee reaches
the save at 0x730c00, and the call at 0x445da2 reaches the fade at
0x730db0. Defining `SaveFizzleSourceX` before `FizzleForwardX`
reproduces the sequence at 0x445cc0, 0x445d10, 0x445d40 and 0x445d70
with `Width` and `Height` between the wrappers. Dreamcast's WinMgr.h
lines 193 and 198 put the two definitions in the opposite order.
Complete's optimized advspells, command and spells objects are
byte-identical with either order.

The object types in `objecttype.h` bring in the 48-cell masks. SoD
instantiates `bitset<48>` before the resource pointer vector in
advmgr.cpp and before `bitset<144>` in customcampaign.cpp. Reading
the object types ahead of the manager and hero headers reproduces
both sequences. The inclusion route is inferred.

### Campaign progress and private records

The pre-v28 campaign record owns sixteen old heroes. SoD emits the
conversion at 0x4f63e0 before `t_old_campaign` at 0x4f6670 and
`t_old_hero` at 0x4f66b0. The two constructor names fit buckets
410 and 6593 in the same anonymous namespace as `TStreamBufFile`.
VC6 takes the file name of the first anonymous namespace in the unit.
Defining the stream adapter before reading `customcampaign.h` preserves
the observed `CustomCampaign.cpp` spelling for all three classes.
Dreamcast attributes the adventure window's array constructor iterator
to CustomCampaign.h:977. The inline campaign constructor in that header
emits the iterator before `Open` in SoD and Complete. Keeping the
conversion by the hero record ahead of the enclosing save reproduces
the order in `t_campaign_state::read`. Complete expands it and Mac
retains it at 0x98cb0.

The lobby copies the current campaign state from a saved header.
Its six private comparison classes give a second constraint. In
Chinese SoD the constructor at 0x67b660 admits
`f_alpha_compare(bool, bool)` under
`?%D:\Source_Code\Game\SingleSelectionWindow.cpp2986513053@`
at bucket 3963 in 3962–3963. Its call operator at 0x689e10 gives
5860 in 5858–5860. All sixty constructor, predicate and algorithm
jumps fit that scope. Reading the old records before these classes
gives the header's name under VC6 with the shared precompiled header.

The game and its save header both contain `t_campaign_state`.
They share the current progress records in `savegame.h`. Campaign
loaders and the callers of `set_cheated` also read `customcampaign.h`.
The lobby needs the state before the map tree. Without that direct
include the constructor of `vector<hero>` at 0x58fef0 follows the
tree helpers at 0x58ff80 and 0x58ffc0. The file names for the split
are inferred. In army.cpp the sample and resource declarations
used by `LoadResources` precede the drawing headers. This retains
the Dreamcast order from Bitmap16 to CSpriteFrame and CSprite, and
restores the argument load in `do_attack` at 0x441610.

The [shared stream prefix](../vc6/anonymous-namespace-names.md#which-source-path-survives-zi)
also recovers `std::_Fputc` and `char_traits<char>::not_eof` at
0x4f8880 and 0x4f88c0 while preserving the mixed-case adapter names.

### Startup order as a second view of the objects

The VC6 `.CRT$XCU` contribution lists a file's dynamic initializers in
registration order. Their bodies can appear in another order in `.text`.
For example, the road generator registers ten terrain masks, its own
initializer and the locale guard at 0x7f9fd0..0x7f9ffc. Its own initializer
at 0x64a3d0 precedes the masks at 0x64aac0 in code.

The `crt` pairing method looks for the whole row in the relocated
`.data` pointers to function bodies. These file-local functions have no
incremental jump. The surrounding objects' code addresses bound the
search when available. Every slot needs matching masked bytes and must
agree with the existing function and callee pairs. A unique placement
rules out overlapping alternatives for other files. Conflicting or
ambiguous placements stay unresolved. The matched wrappers can in turn
identify their callees. Identical bodies identified only by position
still count as ambiguous in the ledger.

`startup.tsv` takes the first direct game pointer at 0x7f9104 as its
origin. It predicts all subsequent slot offsets without resetting at
file boundaries. VC6 RTM LINK at 0x461121 reserves 20 percent of the
raw contribution size, rounded down to bytes, before aligning the next
array to four bytes. A 44-byte row therefore occupies 52 bytes and a
48-byte row occupies 60. The `paired` column checks which original
initializer belongs in the slot. The `predicted` column checks the
pointer value computed from the running code layout. Correct order can
coexist with every pointer value still being wrong.

The Chinese build provides a check on the model. The shared reconstruction
accounted for 1,119 of 1,120 registrations. The unmatched pointer at
0x7f99dc names a locale initializer at 0x586570 just behind the three
[Chinese font loader bodies](../versions/sod-3.1-chs.md#text-entry-and-layout).
The loader's own object accounts for that slot. With those sources the
simulator reproduces all 1,120 slot offsets and paired targets from the
observed origin. The pairer uses the table as evidence, so this checks
consistency and spacing. It does not independently prove every identity
or the absolute address of the table.

### Looking for missing definitions

`homm3 odbuild layout --gaps` ranks all consecutive unpaired native
functions in `unpaired-runs.tsv` by jump count, then by reserved span.
The end address is exclusive. The adjacent paired functions bound the
search even when a whole source file is missing between them. Their
units do not establish ownership of the gap.

For local searches the command also writes `gaps.tsv`. Each row is an
unpaired SoD body between two functions that are consecutive in the
same reconstructed object after duplicate removal. A paired function
anywhere inside the interval disqualifies it. The two pairing methods
help spot weak endpoints. Check the addresses in `callers` before
assuming a definition is absent. A misplaced copy, a mistaken pairing
or a change between editions can all leave this pattern.

Start with `called_by_left = 1`. VC6 emits pending inline bodies after
the first caller, in [definition order](../vc6/emission-order.md#inline-bodies-of-one-function-come-out-in-definition-order).
The lobby's `generateRandomMap` at 0x67c8a0 calls seven setters on one
request. It sets the human counts first, but the first emitted body
sets the computer counts at 0x67ce70. The argument order and the
definition order are independent. The recovered caller and its seven
successors match the SoD bodies and their sequence.

The map editor shares the request declaration. With the seven setters
in the class, the empty `TMapDoc` constructor matched at 96.29% when
both load exceptions were in the header. Only `MapDoc.cpp` uses the
specific file-version exception and the expected version. Defining
them beside its MFC registration at 0x45e320 keeps the general load
exception in the header and restores all 188 document functions.
The division between the two files is inferred.

Check the receiver as well. The call at the end of the successful
`getCrossoverPoolIndex` path goes to 0x4edf30, which sign-extends the
campaign byte at +0xc. The earlier call goes to 0x4edf50, which tests
the scenario's artifacts, placeholders and player quota. The earlier
pairing assigned 0x4edf30 to a scenario quota getter. The maximum query
at 0x4f2030 reads the quota directly, as does 0x4edf50. Restoring those
two distinct operations also allowed removal of the unused quota setter
while keeping Complete's `advManager::DoCombat` exact.

With the shared quest, text entry and lobby changes,
145 game objects predict 10,423 jumps and 12,804 bodies. The first body
lands 448 bytes early. Among 12,212 paired bodies, 12,181 jump counts,
11,338 spans, 11,146 successors and 14 accumulated addresses agree.
The predicted end 0x72e160 falls 17,344 bytes short. The first span
difference is `TAdventureMapWindow`'s constructor at 0x41b000. The first
ordering difference follows `TCheatCode::encode` at 0x41d580.
The first jump count difference is `SetAdvWinButtonPalette` at 0x41fab0.
Its paired body has no jump, which suggests checking file-local linkage.

SoD's `CGameChatEdit` constructor at 0x41c640 installs the vtable at
0x7ae378. Slots 15, 21, 25 and 26 lead to the next four bodies, from
`OnKeyPress` at 0x41c6d0 to `Activate` at 0x41c7f0. Slot zero enters
the deleting destructor at 0x41c860. Dreamcast puts these definitions
in `remote.h` at lines 441–489. Defining them in the class reproduces
the entire sequence, including the three destructors, as predicted by
[VC6 emission order](../vc6/emission-order.md#the-compilers-own-members-in-a-run-2026-12-07).

### The profiler between philai and puzzlewindow

The largest run by jump count was 0x5ee250–0x5ef4d0, with 51 bodies
and 43 incremental jumps. The first two bodies form philai's locale
guard. The remaining 49 belong to one profiling module. The earlier
same-file search missed it because its two neighbors are different
objects.

- SoD 0x5ee2a0 initializes the vector at 0x82b0f8. The first call to
  `type_profile_marker::update` at 0x5ee3d0 registers the marker.
  The timer at 0x5ee440 starts conditionally and stops on destruction.
  The report at 0x5ee560 sorts by decreasing elapsed time.
- The HD Android symbol table identifies the vector destructor at
  0x1b338d, `type_profile_marker::update(long)` at 0x1b33b1 and
  `type_profile_timer(type_profile_marker&, bool)` at 0x1b34a9.
  The HD report at 0x1b34e8 is a single Thumb return. That supports
  compiling the report body only in debug builds. Its release form in
  Complete and the filename `profile.cpp` are inferred.
- Complete constructs a file-local vector at 0x69ccd8 in this same
  interval. Replacing the provisional integer vector with the marker
  pointers preserves the initializer, cleanup and guard. The
  [Complete replay](icf-array.md#the-profilers-discarded-code) also
  sees the unused methods before reference elimination.

All 49 SoD bodies match after masking relocations and checking identified
callees. The 43 jumps and all 49 spans and successors agree. The 4,656 bytes
from 0x5ee2a0 to 0x5ef4d0 have no local drift. The entire run still
starts 5,632 bytes early. This measures layout, not jump table order.

| Saved Chinese objects | Before | With profiler | Original |
| --- | ---: | ---: | ---: |
| Incremental jumps | 10,435 | 10,478 | 10,468 |
| Game code contributions | 12,818 | 12,861 | 12,852 |
| First body relative to original | −320 B | +112 B | 0 B |
| End before Victor relative to original | −15,760 B | −10,912 B | 0 B |

The 145 game objects exclude the separate `gzio` library object that
appears in the function ledger. The profiler replaces six initializer
entries already counted there. It adds 43 definitions and resolves two
more in philai.

### The archive cleanup vector

The next two runs by jump count start at 0x647cd0 and 0x6460c0.
Both lead back to `ResourceManager::Open` at 0x640670. The two
Dreamcast flags survive. The added output receives the caught
`ResourceManager::t_open_errors`. With either candidate table size,
the [incremental jump](#reading-names-from-the-incremental-jump-table)
is bounded by bucket 3402 on both sides. The cdecl name
`?Open@ResourceManager@@YA_N_N0PAW4t_open_errors@1@@Z` gives 3402.
The previous `int*` gives 975.

The two unsigned countdowns test the result of the archive helper
directly. The exception path calls `empty` at 0x646270, which calls
`size` at 0x647d40. It then uses `back` as a four-byte index into
the LOD table. Neither loop pushes anything. These operations reproduce
all 528 bytes of `Open` after masking relocations.

Following those call sites recovers 20 library bodies, including six
at 0x6460c0 and eight at 0x647cd0. Each has the expected span, one
jump and the expected successor. They occupy 1,520 bytes including
incremental space. The old `vector<int>` functions still exist elsewhere.
Five of them now pair through rmg and towngatewindow at their original
addresses. The distinct specialization also explains
[four Complete fold inputs](icf-array.md#the-archive-cleanup-vector).

The eight LOD slots supply the meanings for the enum. Under the
provisional `ResourceManager::t_lod_index` none of its 20 decorated
library names landed in the observed jump interval; as `t_lod_id` in
ResourceManager's anonymous namespace
(`W4t_lod_id@?%d:\source_code\game\resourcemanager.cpp312454533@ResourceManager@@`)
14 of the 20 do. The enumerators keep their provisional names.

| Saved Chinese game objects | Before the archive change | With the change | Original |
| --- | ---: | ---: | ---: |
| Incremental jumps | 10,483 | 10,503 | 10,468 |
| Game code contributions | 12,867 | 12,887 | 12,852 |
| Unpaired original bodies | 217 | 197 | 0 |
| First body relative to original | +160 B | +352 B | 0 B |
| End before Victor relative to original | −8,704 B | −7,008 B | 0 B |

Both snapshots include the Chinese font code. The 1,120 startup
slots have the expected relative offsets and paired targets. The
pairing itself uses the initializer table. The independent prediction
of the absolute pointer values gets 12 right before the change and
zero afterward. A locally recovered run can expose excess code
elsewhere in the global layout.

## Linking the executable

```sh
homm3 odbuild compile            # /Od /ZI /MTd, the RTM passes when installed
homm3 odbuild link               # build/od-build/exe/Heroes3.candidate.exe + .map
homm3 odbuild exe-diff [--write-state]
```

`homm3 odbuild link` (od_link.py) links the 146 game objects with the
original's LINK.EXE and line; `homm3 odbuild exe-diff` (od_exe_diff.py)
compares the candidate with the original segment by segment and writes
every detail row to `build/od-build/exe/exe-diff.txt`. `--write-state`
records the figures in `config/od_link_state.tsv`, which the README block
of `homm3 odbuild score --write-readme` renders. Nothing in the link comes
from the original's addresses: no `/ORDER` file and no edited object.

### Incremental Chinese translation

The [Halfling luck message](../versions/sod-3.1-chs.md#window-identity-and-built-in-text-chinese)
fits a two-pass link. An English first pass followed by a Chinese update
puts the following artifact table at 0x7b0cd4. Only the 17 bytes at
0x7b0cbe through 0x7b0cce change during the update. A fresh Chinese link
instead starts the table at 0x7b0ccc. The publishing sequence remains
unknown.

The Chinese project's `homm3 odbuild link` runs both passes by default.
It builds the earlier English literal from the same SoD source with
`HOMM3_BEFORE_LUCK_TRANSLATION` defined only for `armygrp.cpp`. The
English object and its compiler receipts live under
`build/od-build/exe/before-localization/`. Both links use the same
temporary directory. The second replaces only its local `armygrp.obj`
and preserves the first executable and `.ilk` for LINK to update.
The regular objects stay Chinese.

To reproduce the two passes independently from Complete's source, run
`homm3 odbuild link --single-pass` in the Chinese tree for the clean
comparison. Set `ENGLISH_ARMYGRP` to the absolute path of a second
`armygrp.obj`. Compile it from Complete's
`src/Game/armygrp.cpp` **with the SoD flags and headers**. One way is to
use `homm3 odbuild compile armygrp` in a separate SoD worktree with just
that source file taken from Complete. Verify the only source difference
is the message. Keep the Chinese object in the main SoD build. From its
root, under the same Wine environment as the clean link, run this Bash
block. The response file changes only the two output names. Both passes
use that same file, the project object list and the original LINK.EXE.

```bash
set -eu
od="$PWD/build/od-build"
exe="$od/exe"
run=$(mktemp -d "$exe/translation.XXXXXX")
echo "$run"
cp config/od_objects.rsp "$run/objects.rsp"
while read -r obj || [ -n "$obj" ]; do
    cp -p "$od/obj/$obj" "$run/"
done < "$run/objects.rsp"
cp "$ENGLISH_ARMYGRP" "$run/armygrp.obj"
sed -e 's|^/OUT:.*|/OUT:Heroes3.exe|' -e 's|^/MAP:.*|/MAP:Heroes3.map|' \
    "$exe/Heroes3.candidate.rsp" > "$run/options.rsp"
(
    cd "$run"
    stock_link() {
        LD_PRELOAD="$HOMM3_FAKETIME_LIB" FAKETIME='2000-07-18 06:03:59' \
            TZ=UTC NO_FAKE_STAT=1 FAKETIME_DONT_FAKE_MONOTONIC=1 \
            wine "$exe/native-crt/link-rtm-native-crt.exe" @objects.rsp @options.rsp
    }
    stock_link
    sleep 2
    cp "$od/obj/armygrp.obj" armygrp.obj
    stock_link
)
homm3 odbuild exe-diff --candidate "$run/Heroes3.exe"
```

The two-second interval gives the replacement a distinct file timestamp
even at VC6's resolution. Both links see the original link clock and
real input modification times. The independent directory keeps the
clean link available for comparison.

### Comparing the archive and call targets

The game links the release build of `gzio` from `zlib.lib`. Its 24
sections occupy 0x744f70 through 0x745daf, including the NOP alignment
emitted by VC6. Eleven entry points have neither a direct caller nor a
jump. The returns and alignment between known entries separate them.
`homm3 odbuild score gzio` compares the same object that goes into the
archive, with the padding included. An older debug build of this member
left 20 functions unpaired and the four called by the game inexact.

The call at 0x59a99e targets the entry of `SetMenus` itself. Its COFF
REL32 field is a call site even though its destination lies inside the
body. A local jump to the entry still compares by displacement. At
0x5bb2c3 the game calls the same CRT function as the other directory
changes. VC6's `OLDNAMES.LIB` binds `_chdir` to `__chdir` at 0x767590.

### What the image proves about the link

| Input | Evidence in the original | The link |
| --- | --- | --- |
| VC6 RTM LINK 6.00.8168 | MajorLinkerVersion 6.0; Rich Linker600 8168 ×4; its jump-table and padding rules reproduce every native span | the msvc6-rtm `LINK.EXE` (`08d3a4c9…`), under the pinned native MSVCRT |
| `/INCREMENTAL:YES`, no `/DEBUG` | 10,468 jumps from 0x401005; `.idata` and `.reloc` kept (Characteristics 0x10E); empty debug directory, no CodeView record or PDB path in the file | the same options; the candidate's section table, flags and header characteristics agree |
| Windows 4.0 GUI, base 0x400000, 1 MB/4 KB stack and heap | header fields | LINK's defaults |
| TimeDateStamp 0x3973F34F | 2000-07-18 06:03:59 UTC | LINK's clock frozen there |
| Debug multithreaded runtime | `HeapValidate`, "Microsoft Visual C++ Debug Library", `TlsAlloc`/`CreateThread`/`ExitThread`; no MSVCRTD.DLL | objects compiled `/MTd` ask for LIBCMTD and LIBCPMTD; the candidate's 123 KERNEL32 names and hints are the original's |
| `/NODEFAULTLIB:LIBC` | `_strrev` and `_strupr` behind the runtime's KERNEL32 thunks are LIBCMTD's debug bodies | without the option the release LIBC supplies both (LNK4098) |
| RTM compiler | Rich: 172 C++ objects Utc12_CPP 8168 and none 8447 (146 game + 26 runtime) | `odbuild compile` uses RTM C2 with the pinned SP3 C++ front end. C2 supplies the original @comp.id |
| Import libraries | descriptors VERSION, WINMM, mss32, smackw32, DDRAW, WSOCK32, KERNEL32, USER32, GDI32, ADVAPI32, SHELL32, ole32, binkw32, IFC21 | Complete's line with `ifc21.lib`; the four vendor libraries rebuilt from the original's import table |
| Victor | 69 objects without @comp.id as in Complete; Complete's 0x603590 body at 0x732640; code before VERSION's first thunk, its KERNEL32 and GDI32 names in those DLLs' first hint runs | Complete's VC5 objects as `victor.lib`, searched before `version.lib` |
| zlib | Complete's 0x604830 body at 0x743080, behind the last IFC21 thunk | Complete's `/O2 /Gr` objects as `zlib.lib`, after `ifc21.lib` |
| Resources | 12 payloads in Complete's order; Rich Cvtres 5.00.1720 | `src/Game/heroes3.rc` compiled by RC 5.00.1641, its icon staged from the original |

Without `/OPT:REF` every loaded import member keeps its `jmp [IAT]`
thunk, so the image holds a thunk for each import: VERSION through IFC21
at 0x742aa0..0x74307c, between Victor and zlib, and the runtime's own
KERNEL32 names at 0x780090. A ~72.8 KB run of INT3 follows the last
runtime function and a ~9.2 KB run closes `.text`; the candidate has both
(72,833 and 9,219 bytes against 72,721 and 9,212).

**Project order.** The Chinese branch's `config/od_objects.rsp` contains
the 146 game object names, one per line. LINK.EXE reads this file from
the object directory, then reads the options, resource and libraries
from a second response file. All selection, COMDAT folding, jump table
construction and layout remain with LINK. The comparator uses the same
input sequence when attributing shared definitions.

The sequence generally follows the VC6 file view, case insensitive,
using known original names such as `random_map.cpp` from
`config/retail/compile-paths.tsv`. Five reconstructed file names sort
outside the intervals inferred for Complete in
[the project notes](vc6-projects.md). Chinese SoD independently
confirms those intervals. Follow the startup pointers from 0x7f9104
to their initializer bodies and identify the owning modules from the
calls. These are the first initializers for each of the three objects
in succession. The order is evidence for project inputs, while the
original file names remain open.

| Preceding unit | Reconstructed name | Following unit |
| --- | --- | --- |
| cursor 0x4e5d60 | customcampaignwindow 0x4e99f0 | customcampaign 0x4ec0f0 |
| inputmgr 0x588660 | gamecontext 0x58a5d0 | kb 0x58aab0 |
| soundmgr 0x691b20 | unnamed_59b2c0 0x694510 | spellbookwindow 0x694920 |
| text 0x6c4f70 | textscroller 0x6c93c0 | textntry 0x6cb120 |
| viewwrld 0x71dd40 | rmg_voronoi 0x727260 | widget 0x7289f0 |

**Library order (inferred).** Victor's place ahead of `version.lib` and
zlib's behind `ifc21.lib` are read from the image's layout; whether the
project named them on its library line or as dependencies is not known.
Both are archives: the candidate pulls the same 21 Victor members as the
original holds (`tablemod` and `usertab` stay out) and no Victor code is
left over on either side beyond the bodies that differ. The
LINK that wrote the original sorted each DLL's thunks with its own
MSVCRT's qsort; the link uses the pinned 6.00.8397, as Complete's does.

**Version-specific inputs.** English SoD 3.0, 3.1 and 3.2 import IFC20.dll;
only the Chinese link imports IFC21.dll. It also imports
`CImmEnclosure::buffer_ifr_data` and `CImmEffect::get_ffe_data`, protected
virtuals that vendor/ifc-2.0.3 does not declare. The Chinese branch's
`include/Game/ifc21.h` restores the project and effect declarations from
the IFC21 runtime. Its enclosure vtable puts the two protected methods
before the one-argument `Start`. The original's mss32
hints differ from Complete's manifest in all 31 names (another Miles
import library); smackw32's and binkw32's agree.
The Chinese `heroes3.rc` keeps the seven controls of About dialog 103
and the 3.1 version strings. Both menus (110 and 112) spell the Chinese
labels in GBK. Each byte becomes one WCHAR in the menu. The Help popup
contains only About, in agreement with `AppCommand` in kbwin.cpp. All
12 payloads match and VC6 LINK produces an identical 40,960-byte
`.rsrc` section.

### Reproducing the resource and runtime inputs

The SP3 overlay supplies CVTRES 5.00.1736 (Rich 6/1735). The original
records 6/1720. Microsoft's x86 CVTRES 5.00.1720.1 is still on the
WinCE SDK media in both `WCE200/BIN` and `WCE201/BIN`, SHA-256
`5e8377423582f57a94432209405fc3a96615e1799cbfab62787bed6ff40f8fe5`.
For the SoD link use a private copy of the RTM tree. With
`HOMM3_MSVC6_RTM_DIR` set by the build shell and `media` pointing
to the project's toolchain media directory, the following keeps the
installed toolchains unchanged.

```sh
parent=$(mktemp -d "$PWD/build/link-tools.XXXXXX")
cp -a "$HOMM3_MSVC6_RTM_DIR/." "$parent/msvc"
cp "$media/wince-dreamcast/wce21/vcce60/vcce/WCE/WCE200/BIN/cvtres.exe" "$parent/msvc/bin/CVTRES.EXE"
HOMM3_MSVC6_RTM_DIR="$parent/msvc" homm3 odbuild link
homm3 odbuild exe-diff
```

The save check at 0x6694c0 calls the open and close routines at
0x767f00 and 0x767dd0. Spelling these `_open` and `_close` brings
both members ahead of `threadex.obj`. Using `access` at 0x680e03
leaves the direct `_access` reference to winfile.obj and puts the
body at 0x7689f0 after the sound thread and trigonometry routines.
All five runtime order breaks from these references disappear and
all 12,288 import bytes agree, including the KERNEL32 order.

Both images record twelve OLDNAMES members. In addition to `access`,
the campaign header's `getcwd` at 0x4f3373 and the random map
filename comparison's `strcmpi` at 0x67e903 account for the three
previously missing members. The last two sites are inferred. Other
calls keep direct `_getcwd` and `_strcmpi` references, as required
by the positions of getcwd.obj and stricmp.obj. Those pairs reach
the same entries at 0x763290 and 0x767070, so the linker cannot tell
which of the equivalent callers used each spelling. With these shared
sources and CVTRES 1720, the entire Rich header and PE header offset
match. The remaining entry-point displacement is the same 0x180
bytes seen before the file routines. At this point the virtual data
size was 32 bytes short. With the recovered anonymous scopes and the
private campaign stream adapter, both virtual sizes are 0x4542c. This
still leaves individual variable positions to recover.

### First measurement

The first candidate (2026-12-14) is 4,526,080 bytes against 4,521,984.
Its section table matches the original's in names, order, flags and raw
sizes except `.rsrc` (one page more for Complete's resources), which moves
`.reloc` by a page.

| Segment | Identical at the same offset | Virtual size (original / candidate) |
| --- | ---: | ---: |
| headers | 3,757 / 4,096 | |
| `.text` | 500,170 / 3,854,336 | 3,852,319 / 3,850,982 |
| `.rdata` | 147,988 / 307,200 | 305,869 / 305,941 |
| `.data` | 122,975 / 151,552 | 283,692 / 283,532 |
| `.idata` | 5,015 / 12,288 | 11,890 / 11,786 |
| `.rsrc` | 30,942 / 40,960 | 40,841 / 41,052 |
| `.reloc` | 28,041 / 151,552 | 149,365 / 149,185 |

The jump table holds 10,475 jumps and the first game body follows at
0x41a940, as `homm3 odbuild layout` predicts from the objects (+7 jumps
and +80 bytes against the original's 10,468 and 0x41a8f0); Victor's entry
point lands at 0x731de0, the layout's predicted end (−1,856 bytes). The
jumps keep 7,905 of the original's 10,468 in order. Behind the game code
the candidate repeats the original's structure: Victor, the first-pass
thunks, zlib, LIBCPMTD and LIBCMTD, the runtime's KERNEL32 thunks, the
INT3 reserve and the exception funclets. Of its 24,964 code contributions
23,902 have an original identity. The comparison finds 290 breaks in code
order (24 behind the game code), 62,610 bytes of original code no
contribution covers and 62,302 bytes of candidate code without a
counterpart, 237,144 differing bytes inside paired bodies and 13,199
address fields reaching other targets. The import tables agree in DLL
order and, but for three names, in names and hints; `.rsrc` differs in the
four payloads listed above.

**Left to fix** (`homm3 odbuild exe-diff`, every row in
`build/od-build/exe/exe-diff.txt`):

- Seven extra jumps and 2,563 jumps out of the original's order: the
  objects define 44 unpaired external functions where the original has 37
  (singleselectionwindow 11, game 9, forcefeedback 6, rmg_terrain 3), and
  any name difference moves the hash order.
- Object order: eight files whose original names sort elsewhere than ours.
  The original places `customcampaign.cpp` between
  `customcampaignwindow.cpp` and `dialogbox.cpp`, `gamecontext.cpp`
  between `inputmgr.cpp` and `kb.cpp`, `gzfile.cpp` between
  `gzinflatebuf.cpp` and `hero.cpp`, `rmg_support.cpp` between
  `levelupwindow.cpp` and `lodfile.cpp`, `rmg_voronoi.cpp` between
  `viewwrld.cpp` and `widget.cpp`, `seerhut.cpp` between `seerhuttext.cpp`
  and `singleselectionpopups.cpp`, `textscroller.cpp` between `text.cpp`
  and `textntry.cpp` and `unnamed_59b2c0.cpp` between `soundmgr.cpp` and
  `spellbookwindow.cpp`. Recording the original names in
  config/retail/compile-paths.tsv orders them.
- Emission order inside objects: 266 game-code breaks, most in rmg (57),
  game, customcampaign (19 each), campaignbrief (15), rmg_terrain and
  mapcell (12 each), the successor differences of `odbuild layout`.
- Game bodies: about 12.8 KB of original game code is unpaired, led by
  0x6348a0 (1,932 B, next to our unpaired `QuickViewRecruit(TCreatureType,
  short*)`), 0x4cf7f0 (1,490 B, beside `combatManager::GetCommand`),
  0x731670 (1,463 B, beside `heroWindowManager::FadeBlit`), 0x72c510
  (three bodies after `DDBlit`) and 0x6754a0 (beside
  `rebuildRandomMapPlayerSetup`); 237,144 bytes differ in the non-exact
  paired bodies.
- Victor: 40.4 KB of the original's Victor code has no counterpart: the
  members Complete's `/OPT:REF` discarded (`savetifpage` has a 0x350-byte
  frame in the original and 0x354 in ours; `loadtifpage`, `savejpg`,
  `loadjpgfrombuffer`, the TGA, BMP, PCX and print functions). The
  original holds them whole at 0x732520..0x742aa0.
- Exception funclets: 7.1 KB each way, those of differing game bodies.
- Data: placed globals and vtables differ in 1,513 bytes and 1,808
  address fields; the string literals, RTTI names and runtime data have no
  anchor yet. The original's `__FILE__` strings and anonymous-namespace
  names spell `D:\Source_Code\Game\` (Remote.cpp, WINGRAPH.CPP,
  ForceFeedback.cpp3179019771); our objects carry Complete's
  `C:\Dev\Heroes 3 Exp 2\` paths and compile seconds.
- Imports: `WinHelpA` and the IFC 2.1 protected virtuals; the IAT order
  within KERNEL32, USER32 and IFC21 follows once the load sequence agrees.
- Resources and Rich header: the SoD script and Cvtres 5.00.1720 (our
  toolchains carry 5.00.1736, @comp.id 6/1735). When measured, 114 game
  objects still came from the SP3 passes (Utc12_CPP 8447, one more Rich
  entry, so `e_lfanew` 0xf8 against 0xf0); the 32 recompiled with the RTM
  passes count under 8168 and score exactly as before in `odbuild score`.
  A full `homm3 odbuild compile` gives the original's 172.

## Shared forms in preferences, sound and map generation

The Chinese build calls two file-local helpers directly. At 0x5bac60 the
registry reader queries a DWORD and writes the default if the query fails.
At 0x692360 the sound driver setup retries with waveOut. Complete expands
both helpers. Their names are inferred. Comparing call targets caught a
difference invisible in the registry reader's 1,681 masked bytes. The
missing-volume path calls `WritePrefs` at 0x5bb210. The outer `ReadPrefs`
calls `WritePrefsToRegistry` at 0x5bacd0 directly. Complete expands the
wrapper on the first path.

In the generator, SoD distinguishes the two template-zone lookups at
0x609d60 and 0x602fc0. The fixed center is const and the zone being
moved is mutable. The road painter at 0x61cb40 reuses one tile pointer
for both walks. The prison factory passes the ID last and by value.
These forms match both builds. `tryPlaceAdditionalTown` is still open.
Calling the same ID getter there matches SoD but changes Complete's
expansion of `clear()`. This is a compiler discrepancy with no evidence
yet of a change in game behavior.

With these shared forms, 145 objects predict 10,438 jumps and 12,820
bodies. The first body lands 288 bytes early. Of 12,216 paired bodies,
12,185 jump counts, 11,357 spans, 11,170 successors and 27 accumulated
addresses agree. The predicted end of the game code is 0x72e4e0, still
16,448 bytes short of 0x732520. These figures come from the saved objects
on the shared commit, before any SoD-only changes.

### Zone boundaries and treasure groups

The seven calls to 0x60c180 pass points by value. SoD reads boundary
points through 0x60d180 and entrances through 0x6179d0. Its clipping
helper at 0x60c270 has seven direct callers within the function at
0x60b970 and no incremental jump. The helper is file-local.

At 0x622650 the generator removes each object in the group and restores
the saved tile flags. All 481 bytes match after masking relocations,
and the identified callees agree. The name `remove_block` and
the presence of the unused body in Complete remain provisional. Two
operations that Complete expands also match their retained SoD bodies,
`mark_perimeter` at 0x5fdc70 and `replaceObjectWithTreasure` at
0x6228b0.

The shared source raises the generator unit from 832/977 to 847/975
exact SoD functions. All 264 game functions and 340 editor functions
compared in that unit remain exact. The direct minimum in
`traceZoneBoundary` matches SoD but changes Complete's vector expansions.
The iterator addition in `writeMapHeader` is also still open. Neither
discrepancy establishes a change in game behavior.

## Shared forms in text entry and the lobby

Dreamcast declares eleven `OnKeyPress` methods, four `IgnoreKey` methods
and `GetCharPressed` with `message&`. With all sixteen names excluded
from the ILT anchors, the reference spelling fits every Chinese jump
and the pointer spelling fits none. For example, the allowed range
for 0x41c6d0 is 1455–1466. The reference hashes to 1460 and the pointer
to 2847. Both candidate table sizes give the same verdict.

Fifteen of those methods now match both Windows builds. The combat
edit calls its immediate base (0x4ca070). The high-score and multiplayer
edits store the short Shift state, a flag and the return value
(0x584cc0, 0x5be350). The multiplayer window returns the base result
on its early exit (0x5bf6f0). The chat key is a `char` (0x637dd0) and
`GetCharPressed` masks the scan code and the low byte (0x6c9890).

In `CSaveGameEdit::IgnoreKey`, Dreamcast lines 1901–1913 and the SoD
switch at 0x6710d0 put the period case directly before the keys the
editor always rejects. An unshifted period returns immediately. Shift
falls through to the next return. The group rejected only with Shift
comes last. This keeps the `GetKeyState` call and removes the jump to
the old `ignore` label. Both builds match.

`textEntryWidget::OnKeyPress` has a real version difference. The SoD
frame puts `cTemp`, `cCore` and `cCoreSave` at offsets −0x264, −0x4bc
and −0x714. Dreamcast gives their names and separates the line count
at line 306 from the comparison at 307. Complete and Dreamcast compare
the count directly. Chinese SoD adds two at 0x5334a8 in `LineLength`
and cancels that adjustment at 0x6c9d97 in `OnKeyPress`. Both bodies
match (516 and 1,223 bytes). English SoD 3.0, 3.1 and 3.2 all use the
direct comparison. See the [version notes](../versions/sod-3.1-chs.md)
for the addresses and the other callers.

Dreamcast's `TSingleSelectionWindow::EOtherWidgetIDs` puts
`PLAYER_NAME_EDIT_1` through `_8` at 291–298. Complete's constructor,
name commit and focus calls use 353–360, the same +62 displacement as
the adjacent label and portrait ranges. The help loop stops just past
`HELP_END`. Restoring this block also recovers the stack slots in
`CEnterNameEdit::OnKillFocus`. Only the expansion's town heading name
is inferred.

`SaveValid` puts the buffer before the flag and sets the flag after the
filename copies (0x669550). The mouse loop breaks on shutdown and both
thread controls use early returns (0x6698a0–0x6699d0). Dreamcast line
1371 and SoD 0x66ac50 put construction of the confirmation message
inside the send call. The map writers at 0x5a3d80 and 0x5a5f60 write a
short list size and test the byte count directly. These last three
helpers are inlined in Complete and have no separate Complete score.

## Shared forms in the adventure map and quest log

Ten functions reached an exact match in both builds together. The SoD
frames at 0x41e4f0 and 0x41e7b0 use a separate counter for the second
loop that draws the selected hero or town. At 0x41ee40 the empty-town
case comes first. The defeat-hero quest at 0x65ec90 initializes the
target pointer and decrements the index before testing it.

The six calls in `UpdateQuestLogButton`, `DoQuestLog` and the two guard
text getters pass a 32-bit player index to 0x41f4c0. That body passes
only the low byte to `PlayerHasInfo`. Dreamcast's older method belongs
to `TSeerHut`. The new `TQuestGuard` interface uses the same `int` as
the callers. Dreamcast and SoD place the loop index ahead of the message
in `DoQuestLog`. The guard index adds the seer count to the loop index.
`UpdateQuestLocator` keeps a reference to the selected guard or hut.
`WindowHandler` immediately returns the result for a handled message.

### Adventure window and button palettes

Five more definitions match both builds. At 0x41b000 the window
constructor reuses the geometry and counter across columns. The
scanner at 0x41ca70 reuses one index across its army, resource and
spell loops. The hover handler at 0x41dfc0 dispatches by widget ID.
The message constructed at 0x41ea87 in the hero locator makes
this object the first to emit the default constructor at 0x41edc0.

The jump for 0x41dcf0 falls between buckets 3657 and 3661.
Dreamcast's `ProcessRightSelect(const message&)` gives 3657.
The pointer form gives 3065. The two forms pass the same address
on x86. The jump and Dreamcast resolve the choice.

All ten palette calls from `UpdateButtons` at 0x41f9a0 go straight
to 0x41fab0. There is no jump slot for that body. A file-local
function reproduces the calls, the ordering and the absence of a
standalone Complete body. Dreamcast puts the operation on
`TAdvMenu`, an older menu class. See the [folding replay](icf-array.md#adventure-window-palette-calls)
and the [adventure chat difference](../versions/sod-3.1-chs.md#adventure-chat-unclassified).

### File-local helpers and the map generator

The Chinese game calls nine helpers directly. Each has a body, no
incremental jump entry and callers in one translation unit. Defining
each helper as file-local reproduces those three observations. The
circumcenter has a jump entry and requires external linkage in this
reconstruction.

| Source | SoD bodies without jumps |
| --- | --- |
| `advmgr.cpp` | Mine help at 0x42e160 |
| `army.cpp` | Creature spell test at 0x4864d0 |
| `customcampaign.cpp` | Campaign bonus hero at 0x4ec870 |
| `rmg.cpp` | Distance at 0x5f9b90, template zones at 0x604070, guard value at 0x612ff0, prototype writer at 0x620e40 |
| `rmg_voronoi.cpp` | Orientation at 0x725a30 and squared distance at 0x725b80 |

The help routines follow the Dreamcast source lines where they survive.
Mac places mine help after creature bank help. SoD reads the abandoned
flag once, and its campaign hero picker passes the first hero ID straight
to `GetHero`, which already handles the empty slot.

At 0x5f6910, clearing a map cell finishes each layer's frame and flips
before starting the next. Writing the fields in that order removes two
temporary copies from the optimized reconstruction. At 0x5f9bf0 and
0x5ff480 the outline walks both try four turns, adding six modulo eight
before the test and reversing after the step.

At this point the 146 saved game objects predicted 10,492 jumps against 10,468,
down from 10,500. The first body is 240 bytes late. Of 12,691 paired
bodies, 11,866 have the same span and 11,709 the same successor.
Only ten absolute addresses agree. The end is 6,640 bytes early.
The first span discrepancy is still `TCheatCode::encode` at 0x41d580.
See the [Complete replay](icf-array.md#file-local-helpers-and-the-voronoi-source).

### Campaign callbacks

The SoD jump table separates a file-local callback from a static class
member even when both compile to the same instructions. The latter has
external linkage. Dreamcast has file-local handlers for both main windows.
In Windows each has an incremental jump. Treating them as private static
members also explains the positions of [five local statics in both
games](link-layout.md#campaign-handler-statics-in-the-incremental-link).

To check the proposed spellings, exclude all thirteen destinations below
from the anchor sequence together. The neighboring anchors give the same
bucket intervals at both table sizes (7,123 and 7,124). Hash the proposed
decorated names using SoD's calling conventions. The last row is a
nonstatic member. The custom selector callbacks are protected and the
other members private in this reconstruction.

| SoD address | Proposed member | Allowed | Computed |
| --- | --- | ---: | ---: |
| 0x4ad4e0 | `TCampaignWindow::CampaignWindowHandler` | 3969 | 3969 |
| 0x4a15e0 | `t_campaign_type_window::select_shadow` | 3528–3530 | 3528 |
| 0x4a1690 | `t_campaign_type_window::select_armageddon` | 3911–3912 | 3912 |
| 0x4a1740 | `t_campaign_type_window::select_custom` | 187–189 | 188 |
| 0x4a17f0 | `t_campaign_type_window::select_exit` | 3304–3305 | 3304 |
| 0x4a18a0 | `t_campaign_type_window::select_restoration` | 3424–3427 | 3425 |
| 0x4eb080 | `t_custom_campaign_window::start_campaign` | 3526–3527 | 3526 |
| 0x4eb110 | `t_custom_campaign_window::close_window` | 4762–4767 | 4765 |
| 0x4eb180 | `t_custom_campaign_window::slider_change` | 3551–3552 | 3551 |
| 0x4a6a80 | `TCampaignBrief::message_handler` | 3451–3452 | 3451 |
| 0x4a25f0 | `TCampaignBrief::decrease_difficulty` | 2170 | 2170 |
| 0x4a2690 | `TCampaignBrief::increase_difficulty` | 6675–6679 | 6678 |
| 0x4a3e30 | `TCampaignBrief::update_difficulty` | 6725–6728 | 6727 |

These are inferred names and access levels. Collisions remain possible.
For example, protected `UpdateDifficultyButton` also fits the last interval.
The private spelling agrees with the two arrows that call it. Mac RTTI
independently supplies the campaign type window's class name.

Nine paired jump discrepancies disappear. A tenth new jump belongs to
`start_campaign`, now paired at all 109 bytes after giving the window
pointer its own local. The other new exact SoD bodies are the generator
constructor (the Mac build also writes the owner twice), the saved header
loader (get the stream after the catch), and `game::LoadGame` (keep
Dreamcast's unused result and return success after stream destruction).
Removing two redundant template declarations in `game.cpp` keeps
`TransmitSaveGame` exact in Complete. Both definitions precede every use.

In the saved objects, 12,682 of 12,692 paired bodies now have the right
jump count. Five have an extra jump and five lack one. The total of
10,502 against 10,468 comes from the unpaired bodies, with 184 object
jumps and 150 native jumps. The previous surplus of 24 hid nine missing
jumps on paired bodies. The first body is now 352 bytes late, 11,869
spans and 11,711 successors agree, and the end is 6,480 bytes early.
Only three accumulated addresses agree. This prediction covers game
contributions and leaves executable identity open.

### Scalar file operations

A function template puts its instances in the closing batch. The thirteen
`TAbstractFile` scalar operations instead follow their first callers, as
ordinary header inlines do. For example, the float reader belongs after
`hero::loadUnversioned` at 0x56b490. The template placed it 83,792 bytes
later. In the campaign spell bonus, the hero is read before the spell. VC6
emits the pending unsigned byte reader before the short reader. This
gives their relative definition order.

The following cdecl names fit **all thirteen** independent jump intervals.
The four-byte readers return `long` and `unsigned long` (VC6 J and K).
The writes take values of the corresponding type and return `bool`.
The argument widths and return instructions resolve collisions among
some writer hashes. The pattern across the family supplies stronger
evidence than any single hash.

| Suffix | Reader address | Bucket | Writer address | Bucket |
| --- | --- | ---: | --- | ---: |
| `char` | 0x4eddf0 | 6898 | 0x4f49b0 | 4320 |
| `uchar` | 0x4ec750 | 4121 | 0x4f49f0 | 3937 |
| `short` | 0x4ec780 | 1079 | 0x4f6a80 | 4231 |
| `ushort` | 0x4ece50 | 4179 | 0x4f6ac0 | 2370 |
| `long` | 0x4ede20 | 756 | 0x528430 | 3318 |
| `ulong` | 0x4ef830 | 6450 | 0x4f4a30 | 508 |
| `float` | 0x56b490 | 2942 | — | — |

Use `read_` and `write_` before each suffix. The signed and unsigned
bodies of a given width can be identical. Following the actual SoD jumps
at all 729 scalar call sites distinguishes ten calls hidden by that
equivalence. In particular, the campaign map size, days and score
(0x4f22bf, 0x4f48ac, 0x4f48be) and the town reference (0x5a95c3) call
`read_ulong`. Completion order, index and placeholder owner (0x4f48d0,
0x4f48e5, 0x5ab476) call `read_char`. Target distance and both dwelling
masks (0x56aec5, 0x5aaec5, 0x5aaf85) call `read_ushort`.

The same convention explains the 32-bit length-prefixed string pair.
`read_string32` (0x4ef6b0) hashes to 332 in 329..334 and
`write_string32` (0x4f6b00) to 3658 in 3657..3659. The latter is a
free function used by campaigns, quests, heroes and the map header.
The uncalled map reader `read_string` (0x5aac80) has a distinct body
and fits bucket 3100. The bitset templates do occur in the closing
batch. All ten `read_bitset` and nine `write_bitset` instances fit their
own jump intervals with those names. These declarations are shared by
Complete and SoD.

The version checks in `TSingleSelectionWindow::SetupAdvancedOptions`
give another header boundary. VC6 emits `getGameVersion` at 0x676850,
the map and save conversions at 0x676870 and 0x6768b0 and
`ResetAdvancedOptions` at 0x6768f0. Defining both conversions in
`singleselectionwindow.h` after `game.h` and before the player class
reproduces the sequence. That interval leaves the exact original
header open. The window uses the common `includes.h` before the
Dreamcast header sequence and includes `array.h` for `CAutoArray`.
That order keeps both Complete name-entry overrides exact and places
all 458 contributions in SoD at their original addresses. The stack
slot choice in Complete's `OnKeyPress` depends on the declarations
already seen by VC6.

### Ordering evidence shared with Complete

The two army methods `WaitSample` (0x478f30) and
`ComputeDefenderDamageBonuses` (0x4811f0) precede their callers in
SoD. Ordinary definitions in `army.cpp` reproduce that order and
Complete still expands both. The sprite and sample specializations of
`t_resource_ptr` both emit assignment after the conversions. With
assignment last in the class, all 203 SoD contributions line up.

The random map generator emits the point and position default
constructors (0x5fd6a0 and 0x5fd6c0) followed by the three-coordinate
position constructor (0x5fd6f0), before the terrain masks. Keeping
that constructor in the position class reproduces the order. The
body constructs the base and assigns the coordinates individually.
Calling the two-coordinate base constructor in the initializer list
changes Complete's optimized callers.

### Terrain painter

The base destructor at 0x6ba600 precedes the normal terrain constructor,
as on Mac. This accounts for Complete's [vtable order](link-layout.md).
The base constructor follows its caller, then the special-tile check
at 0x6ba830 and the private range constructor at 0x6ba860. The rock
trait's tile check follows its destructor at 0x6bae00.

The point queries `_getTileTerrainType` and `_getTileCache` appear together
after `operator()` at 0x6bce40 and 0x6bce80. The horizontal and
vertical tests follow `_placeTile`. The combined test and direction
adapter follow the span test and precede the transition reader, as on
Mac at 0x2588c4 and 0x258a64. Loki's older layer-based functions are
weak at 0x836cde8, 0x836ce34, 0x836ce80 and 0x836cf20. On Windows the
painter owns the cache. Mac expands the frame and tile reads but retains
eight calls to the combined test. An ordinary `_isInvalid` and inline
`_computeAdjacentDirs`, `_getTileInfo` and `_getTileNum` reproduce the
Windows game and editor calls and improve the stock fold order in Complete
and the SoD 3.2 replay. The frame getter belongs after its user at 0x6c08f0.
Putting it next to the terrain getter brings the precompiled unsigned
limit ahead of `finish` in the debug object. The two remaining
interruptions in this run are the unsigned limit (0x6bf5f0) and the
terrain masks starting at 0x6c0f90. Both are precompiled header bodies.

### Object types, streams and the briefing window

The object type's default constructor at 0x5c74c0 follows the last
slot-traits initializer and precedes `setImageName`. This is the
ordinary source definition that Complete expands in the table loader.
By contrast, 0x5ca470..0x5ca56f contains the slot-category getter,
the nested image-info constructor and the type, subtype and underlay
setters, in that order. Keeping these bodies together in the header
also moves the first unsigned-long `bitset<48>` constructor to
0x5c8d20. Both games and the map editor share these definitions.

The raw stream exceptions take their counts through private
constructors. The private int forms of `TReadFailure` (0x5ce220)
and `TWriteFailure` (0x5ce380) fall in 4536 and 6418..6420. The
public forms fall in 3236 and 6207. Both procedures copy a full
dword to +0x20. The owning stream is a friend and the copy
constructors remain public.

The game’s `readBitset` and `writeBitset` take a pointer to the stream
and a reference to the mask. Only the writer's mask is const. The
first argument supplies the receiver of the array transfer, and the
second supplies the receiver of the bitset subscript. Interpreting both
arguments as references misses every Chinese SoD interval.

| Instance | SoD | Jump buckets | Stream pointer | Stream reference |
| --- | --- | --- | --- | --- |
| `readBitset<9>` | 0x5cefb0 | 3132..3133 | 3132 | 4266 |
| `readBitset<48>` | 0x5cef10 | 6698..6699 | 6699 | 3423 |
| `writeBitset<9>` | 0x5ced30 | 268..270 | 269 | 3279 |
| `writeBitset<48>` | 0x5cec70 | 3024..3025 | 3025 | 3552 |

Loki’s older map editor retains a reference to the stream in both
directions, a pointer to the read mask at 0x0837b630 and 0x0837b920,
and a reference to the write mask at 0x0837b380 and 0x0837b580.
The Windows stream operators wrapping the two helpers still take
references. For example, `operator>>` at 0x5c8250 takes
`TRawIStream&` and `TObjectType&`.

The game's string operators (0x5cb480 and 0x5cb900) convert lengths
between a file long and the string's size type through two references.
Both helpers return zero. The reader resizes and counts down with the
same variable. The writer takes the size a second time for the bytes.
The length converters and bulk transfers occupy function template
positions at 0x5ce180, 0x5ce1b0, 0x5ce2e0 and 0x5ce310. The two
failure copy constructors then land at 0x5cf790 and 0x5cf7e0.

At 0x5ce180 and 0x5ce2e0 the converters call the scalar stream operators
through 0x406249 and 0x4056af. These jumps resolve to 0x5cf050 and
0x5cedf0. Of `int`, `unsigned int`, `long` and `unsigned long`, only
signed `long` fits both operators' jump intervals (3195–3196 and
2898–2903). The reader alone also admits `unsigned int`.

The converters return zero in EAX after the copy. A pointer to the file
type explains how this type survives in VC6's name when the arguments
describe only the stream and the destination width. With a stream pointer
and a reference to the count, `readFrom` and `writeTo` returning `long*`
land in buckets 2731 and 2843, inside 2730–2731 and 2842–2843. The old
`int` helpers with stream references miss both. The new pair retains
all 643 object contributions in order and all 424 paired SoD procedures.
The writer's count also fits as a mutable reference. The const form
follows the scalar and mask writers. These signatures are a joint
inference, as the jump table does not store spelling or qualifiers.

SoD places the reader between the tree's `end` and `erase` at
0x5cb440 and 0x5cb660. The writer sits between the vector's
`_Destroy` and the allocator's `deallocate` at 0x5cb8b0 and 0x5cb960.
Two changes jointly recover all 407 addresses. The resource header
declares `GetReferenceCount` and its inline body accompanies the
only caller in `resourcemanager.cpp`. The object registry reads
`RawStream.h` before `UniqueSet.h`. Either change alone still puts
the reader after `erase`. The header order and definition site
are inferred.

The map editor's Army.obj puts both failure copies behind its short
operators (0x402428 and 0x402524). Making its bulk transfers templates
moves the copies to the end and drops the unwind path in ObjectType's
`~TReadFailure` (0x4023eb, 61 bytes to 28). Its bit reader also
expands `set` at 0x490a11. The game uses the subscript at 0x5cef10
and 0x5cefb0. The two games therefore share the Game header, while
the map editor reads the Editor header beside its own source. The
campaign editor has its own scalar forwarding layer.

SoD places the empty `CObjectType` constructor at 0x5af280 before
its conversion overload at 0x5af330. Defining it in the class puts
it ahead of `CObject` at 0x5ad450. VC6 emits the four
cell readers, the recommended terrain accessor, the subtype and
underlay getters, both dimensions and the coordinate helper in that
order at 0x5af5f0..0x5af7bf. Calls in the constructor itself
begin with the image and dimensions. In the template tail, the terrain
bitset precedes the skill list, the town and garrison pools precede
the editor templates, and the local skill vector precedes the graphics
vector. Including the whole adventure manager declares its graphics
cache too early. MapCell needs `mapExtra` from global.h and `hasFlag`
from the adventure object declarations. These boundaries reproduce
all 542 mapcell addresses.

The campaign file owns the movie records. Reading the briefing window
from `customcampaign.h` instantiates the preview vector before the
scenario progress vector. SoD orders them the other way round, with
the preview vector following the hero mask at 0x4a7f10. The window
only needs a forward declaration of the preview record. Its definition
lives in the briefing source, its only reader, with an implicit default
constructor. VC6 then emits the map header destructor, campaign header
deleting destructor, preview constructor and setup constructor at
0x4a6420, 0x4a6500, 0x4a6550 and 0x4a65c0. An explicit empty constructor
moves the last pair ahead of the first pair. All 213 briefing addresses
agree. Complete expands the preview constructor and still emits the
setup constructor at 0x45ac20 and the map header destructor at 0x45ad00.

The briefing's first pair puts `t_scenario::get_bonus_count`
(0x4a2200) before the header's `get_scenario` (0x4a2240). The run at
0x4a5df0..0x4a5fef puts the mutable scenario before the bonus setter,
the region colour before difficulty and the region map before the two
strings. The load-error getter reads a dword and `int get_error() const`
fits 4879..4882. The region description for a right click at 0x4a7520
fits the no-argument overload of `get_right_click_text`. The two-argument
overload supplies the bonus description. Both builds use these names.

### Campaign records and town bodies

In `customcampaign.cpp` and `town.cpp` the SoD frames mostly named plain
declaration facts: one counter declared ahead of the loops that share it,
a pointer to `gpGame->sCampaign` bound once, early returns in place of
nested tests, and members read at each use where the optimized source
had a copy. Four findings go beyond one function.

- **One writer and one reader per scalar type.** `SCampaign::save` at
  0x4f6740 writes through 0x4f49f0 (unsigned char), 0x4f49b0 (char),
  0x4f6a80 (short), 0x4f6ac0 (unsigned short) and the string writer at
  0x4f6b00; `CampaignScenarioInfo::write` uses 0x4f4a30 for both four-byte
  fields. The writers return a bool for a full write. The quest guard
  and seer hut save paths at 0x663ab0 and 0x664940 end on the call
  without converting the result.
- **A conversion temporary is built before the other arguments.**
  `initializeCrossoverHero` at 0x4f0761 constructs the spellbook artifact
  and only then pushes the slot. `equip_artifact(eArtifactSpellbook, eArtifactSlotAny)`
  through the converting constructor gives that order. An explicit
  `type_artifact(...)` argument is constructed between the pushes, and a
  named local takes a slot among the locals instead of the temporaries.
- **Const subscript.** `markCrossoverHeroes` at 0x4f1fc0 calls the const
  `vector<THeroID>::operator[]` at 0x4f76a0, so the method is const (done;
  Complete stays exact).

`t_campaign_state::read` at 0x4f59d0 uses the existing index `i` to
copy the seven legacy completion flags at 0x4f5ab0. With both arrays
typed as `bool`, that loop gives all of Complete's 0x48a310, including
the dword, word and byte transfers at 0x48a406. Writing `memcpy`
directly lost the surrounding code match (99.02%).

`MapTextStruct::play`
calls the raw-surface `Bitmap16Bit::Draw` with the screen bitmap's getters
written out (0x4f418f, 0x4f41f8, 0x4f4278); Complete compiles that same
source exactly, so the body is the SoD one.

### Generator writers, key tents and open rmg differences

The generator's object and header writers call the same six scalar
writers as `hero::save`: char at 0x4f49b0, a second one-byte type at
0x4f49f0 (taken as `unsigned char`), short at 0x4f6a80, unsigned short at
0x4f6ac0, int at 0x528430 and unsigned int at 0x4f4a30. No other
instantiation has these bytes, so `writeLittleEndianCopy` is not a
separate Windows helper, and the `long` and `signed char` writers used
elsewhere have no SoD body. Each SoD writer returns
`write(...) == sizeof(value)` as a byte, as the shared writer now does;
`writeMap` (0x620990) matches both builds.

The generator's key-tent vector is a `vector<bool>`. Its constructor
calls the campaign code's body at 0x4f6f00. The three boundary drawers
clamp through the by-value `max` and `min` (0x4297f0, 0x41d650), so
`cppMax<long>` and `cppMin<long>` are gone from the unit. An uncalled
member at 0x617a50 counts obstacle-fill cells and discards the total.
The uncalled method at 0x6015c0 tests an obstacle footprint against
terrain, path clearance and passability. The prototype pointer and a
position by value account for its 16 argument bytes. The provisional
name is `canPlaceObstacle`. A 19-byte empty member at 0x5fdc50 has one
incremental jump at 0x403b11. Neither address has a caller or a data
pointer to establish its purpose. The ordinary definition is between
`destroy` and `mark_perimeter` on that evidence alone. The class
is provisional and the name `unusedMember` carries no identity claim.
The byte match rests on emission order.

The zone boundary and entrance getters at 0x60d180 and 0x6179d0
use the same const subscript (0x623ef0) and const `begin` (0x626050).
The vector insert at 0x626090 calls its mutable `begin` at 0x6289f0
twice. Those two `begin` bodies have identical bytes. A single mutable
overload matched the instructions but lost a whole contribution.

The jumps also distinguish external from file-local helpers. All five
campaign video opens in kb.cpp jump through the table to 0x58ae70.
The seer hut reader calls 0x664e60 through the table too. In contrast,
the filename chooser at 0x67e7e0 has no jump. Its two direct callers
are the selection window's widget and begin-game handlers. Their Mac
counterparts call 0x17e424 from 0x17ecb0 and 0x1836cc.

The jump table settles the line painters' interface. Every override of
`TRiverOp` and `TRoadOp` (0x649a00..0x649bb0, 0x64a500..0x64a6b0) fits
only its private virtual spelling: `getTilesetTraits` as
`EBEABVTLineTilesetTraits@@I@Z` (buckets 2248..2251 and 5479..5481, the
struct spelling misses both), `_isCellBlocked` returning `bool`
(`EBE_N`, 4465..4467 and 5436..5441) and `_getCellType` returning
`unsigned int`. With them both painters' bodies match both builds;
Complete's `mov eax, 1` at 0x55ee00 is the bool return.

SoD's template order resolves several earlier placement questions.

- `operator+` at 0x62ba60 and 0x563260 takes a const iterator reference,
  copies it and calls `operator+=` at 0x62dc20 and 0x565e70 respectively.
  The free function template emits between the two range factories in
  the game. A friend definition emitted at 0x55b760 instead. Inequality
  is also a free template, following the class members at 0x5669e0.
  The equality template lands at 0x4ff310 in the campaign reader
  and 0x566d80 for the 128-bit copy. All these addresses now match. Complete's `GetRandomMonster` still
  retains an extra subscript call. The original type name remains open.
- In `game.cpp`, the first vector of booleans (0x558e90) precedes the
  48-bit mask (0x558ec0) and the vector of artifacts (0x558fe0).
  Reading `includes.h` and `hero.h` before `mapcell.h` gives that order.
  The player record precedes the map header. Its shipyard vector and
  12-bit mask at 0x559520 and 0x559740 precede the player slot hero list at
  0x559770. The random spell mask at 0x55afb0 precedes the gate indices
  at 0x55b0a0. Keeping the last fields with the teleporter accessors
  reproduces all 831 contribution addresses without changing an offset.
- In `artifact.cpp`, the mutable slot subscript at 0x48e6a0 precedes the
  component subscript at 0x48e7c0. The const iterator comparisons and
  distance are free function templates (0x48f020, 0x48f070, 0x48f1d0).
  Together these reproduce all 57 contribution addresses. Reading the
  slot directly through the const subscript as in SoD still gives 93.05%
  in Complete and 97.15% in the campaign editor. The map editor is exact.
- `traceZoneBoundary` (0x60b970) and `tryPlaceAdditionalTown` (0x618390)
  still differ in source. Removing the roughness locals and using the
  `min` clamp gave 97.10% in Complete. Passing `getNextObjectId()`
  directly gave 96.55%.
- `initializeObjectGenerators` (0x604c70) now shares the direct border
  tent lookup at 0x605615..0x605641 with Complete. Both creature loops
  test the count against zero and pass `TCreatureType` to the factories.
  This preserves the optimized insert calls and the map editor's stores.
  The seer hut setter at 0x621d70 takes `TArtifact`. Testing the pool
  with `!available` also preserves Complete's last destructor call.
- The placer's constructor (0x62deb0) passes a tile point by value and
  calls the two-coordinate `get_square`. The same source reproduces
  the map editor's optimized constructor at 0x4af463.

SoD's Pandora's Box stores `vector<SpellID>`. The calls at 0x5fad4e,
0x5fae4e, 0x5faf3b, 0x5faf65, 0x5faf79 and 0x6026c6 reach the same
constructor, destructor, two size calls, subscript and append functions as
the game map data. The helper at 0x6026b0 fits `add_spell(SpellID)`.
The jump positions for the reward pairs at 0x602610 and 0x6026e0
support `add_experience(long)` and `add_creatures(TCreatureType, int)`
in both the box and the seer hut. The positions of `get_link`
(0x601270), `get_weight` (0x61a660) and the quest artifact's three
accessors at 0x621da0..0x621de0 further constrain their owners. A
matching name hash narrows the possible spellings without proving one.

The template readers follow `loadTemplates` in SoD. The zone reader
(0x604070), its field predicate (0x604930) and the connection reader
(0x604980) have no incremental jumps. Mac also puts the zone reader
(0x236a28) before the connection reader (0x2370bc), both before the
coordinator (0x2372ec). Defining the two file-local readers in that
order works in both Windows builds.

The generated zone's count and position members follow other header
accessors at their first use. At 0x611430..0x6114ff the tile's distance
pair precedes the zone's count pair. At 0x60d180 and 0x6179d0 the point
getter precedes the count. The by-value generator lookup (0x601790)
comes between the map overloads and the river interface (0x6024d0).
The two objects sharing the half-edge definition constrain both ends
of the class. The generator emits next, twin, vertex and zone at
0x60c1d0..0x60c26f. Voronoi emits the vertex setter (0x7277f0) before
the computed flag (0x727830).

The terrain repair sets store `TTilePoint` and use the unsigned
comparison (Complete 0x5b8ca0). No caller uses the earlier reconstruction
of a signed `type_2d_point` set or its ordering operator. Position arguments
already convert to the planar base directly. Removing the unused
`getPoint()` and signed set leaves the bodies intact. These changes
and the [shared include order](header-boundaries.md#the-generators-precompiled-part)
put 899 of 993 SoD generator contributions and 69 of 72 Voronoi
contributions at their original addresses, up from 835 and 61.

`writeMapHeader` in Complete is sensitive to the unit's handle count.
`homm3 vc6 states 0x00549cb0 --knob handles` gives exact windows at +6
to +37 and +41 to +54 handles before `akArtifactTraits`. Removing or
adding declarations ahead of it moved it between 99.99% and 100% three
times in this pass.

## Reading names from the incremental jump table

```sh
homm3 odbuild ilt --sweep
homm3 odbuild ilt --shared
homm3 odbuild ilt --shared events
homm3 odbuild ilt --at 0x41af00 --dc 0x370
homm3 odbuild ilt --at 0x72a230 --symbol '?OnSleep@heroWindow@@MAEX_N@Z'
homm3 odbuild ilt --twins
homm3 odbuild ilt --destructors
homm3 odbuild ilt --vectors
```

The jumps beginning at 0x401005 give 10,468 observations of LINK's
external symbol order for 10,162 distinct bodies. A jump's destination
places the body in the image. Its position among the jumps also puts a
bound on the hash of the original decorated name. Several symbols can
share a body, and a local function can have no jump.

VC6 SP3 LINK.EXE (SHA-256
`9672e578fdfaa43bdb8e9c16071682988665cb90bba2904bf02f6a5576d8ffbc`)
at 0x43234f..0x432372 starts with zero. For each signed name byte
before the terminator it computes
`h = (h + (h ^ (h >> 1)) + byte * 0x40001) & 0xffffffff`.
The shift is logical. Reduce the result modulo 0x1eca9d3b.
The lookup at 0x432374 uses linear hashing. For N buckets, let B be
the greatest power of two at most N. Compute the residue modulo 2B
and subtract B if the residue is at least N. Advancing the split
at 0x432521 doubles B when the round finishes. The enumerator at
0x432660 walks the buckets in increasing order.

**Reconstructed bounds.** Use paired ledger entries with a single
name and a single jump. Strip the file-local suffix and try the
debug build's cdecl convention for /Gr free and static functions.
Keep the longest nondecreasing subsequence of buckets in jump order.
Among 8,203 samples, 7,123 and 7,124 buckets tie for the maximum of
6,114 in the 4,096 through 8,192 round. The residue 7,123 is still
ambiguous. For each size, use only the anchors shared by all maximum
chains. Bound a query by the preceding and following anchors, excluding
the queried jump itself. The endpoints are inclusive. This is a check
on a proposed name. The names used to calibrate the bounds come from
the reconstruction, and collisions can hide differences even in the
access bits. A missed bucket alone cannot disprove a pairing.

**Order within a bucket.** Use the Chinese `/ZI` objects to distinguish
tied endpoints. The optional report reads the current `score.tsv`,
the object order from `layout.tsv` and the matching `obj/` directory.
It does no compilation. Use files from one checkout and pairings
corresponding to those objects.

```sh
homm3 odbuild ilt --coff-order build/od-build --at 0x678ef0 \
    --symbol '?get_player_dead@t_save_game_header@@QBEPBDXZ'
```

Record an external when LINK first encounters it in object order.
Within a file, process definitions in COFF symbol order, then unresolved
references in COFF symbol order. A reference can introduce a name before
its defining object. Later references and definitions keep that position.
Jumps sharing a bucket run in reverse order of introduction. Compare the
neighbours on the original bucket-only chain so disagreements stay visible.

The paired objects at 18175751a and 2a9245576 give 9,558 single-name
jumps. At either candidate table size, 4,003 cross-object pairs and all
254 same-object pairs agree. Using one pass within each object instead
leaves 30 same-object reversals. The two remaining cross-object reversals
point to inferred interfaces in singleselectionwindow at 0x66a9c0 and
0x678ef0. A changed first reference could also cause a reversal. Apply
the narrower range only to proposals keeping that reference in place.

| Chinese SoD body | Bucket bounds | With first use | Evidence |
| --- | --- | --- | --- |
| 0x58c390 | 3539 | 3539 | The movie helper is first seen in kb between winmgr and creature_bank in reverse order. Android supplies ShowBorderedMovie. |
| 0x58f2c0 | 184–186 | 185 | kb comes after advmgr and before overview. Neither endpoint can tie. The TCP reader's name is still unknown. |
| 0x66a9c0 | 5674–5676 | 5675–5676 | objnames already references TDebugBreak. The later message constructor would precede it in 5674. |
| 0x678ef0 | 5912–5913 | 5913 | The rmg vector destructor helper precedes the getter. A const char pointer gives 5913, an unsigned one 5912. |

The later snapshot favours 7,124 buckets by one anchor. The last
jump goes to 0x628d40, the count insertion for the vector of
`type_map_def*`. Its hash gives 7,123 at size 7,124 and wraps to
3,027 at size 7,123. Another 26 names including this inferred class
fit the chain under both interpretations. Keep both sizes available
to distinguish an inferred template name from an independent pin.

A global operator uses just one delimiter after its name code. For
example, SoD's `operator>>(TRawIStream&, TObjectType&)` at 0x5c8250
lands in 3181..3182. Translating `??5@YI` to `??5@YA` yields 3182.
This calling convention change also places the other 34 paired global
operators in their original jump intervals. Member operators retain
their own calling conventions.

`/Gr` also changes the default convention of a callback parameter.
The two `type_func_button` constructors and `DoDialog` and
`DoDialogDraw` take an `int (*)(message&)`. The `slider` and
`CChatSlider` constructors take a `void (*)(int, heroWindow*)`.
All six enclosing methods keep their thiscall convention. With
`P6A` in place of `P6I` for the callback, each spelling fits the
SoD jump bounds. For example, `DoDialog` at 0x7300d0 fits bucket
1298 and `DoDialogDraw` at 0x730410 fits 581..582.

**File-local linkage.** The 10,162 jump destinations all pair with
external definitions in the reconstructed Chinese objects. None of the
322 paired file-local C++ functions has a jump. These counts use the
current paired game bodies, excluding generated initializers and C
libraries from the file-local count. In particular, Android exports
`CombatOptionsWindowHandler`, `CombatResultsWindowHandler`,
`GameTypeWindowHandler`, `HillFortWindowHandler`, `MainMenuHandler`,
`QuestSliderCallback`, `TownGateSliderCallback`, `UpdateCreatures`,
`UpdateHillFort` and `DDSetFullScreenStatus`. The corresponding SoD
bodies have no jump. Keep the Windows definitions file-local. An
export in a port can preserve a name without preserving its linkage.

### Names of exact shared functions

`--shared` keeps single-name, single-jump pairs currently exact in both
games, excluding reviewed version differences. The longest nondecreasing
bucket sequence bounds how many of those names can agree simultaneously.
This first calculation uses only that subset. For individual leads, the
second calculation uses the neighboring compulsory anchors from all
single-name pairs, including bodies still being matched. These two
counts can differ.

With a unit argument, exclude the entire unit from calibration and
query each of its exact shared names separately. A forward and reverse
pass find the longest chain on either side of each candidate bucket.
The probes never extend the chains used by other probes. If fitting a
name costs one existing neighbor, the two alternatives tie in total
length. Two or more displaced names mean a shorter chain even with the
candidate included. This is a reason to check a declaration or pairing.
It does not establish which name is wrong.

For example, the SoD jump at slot 3829 names `DoEventSurvivor`. With
`events` held out, bucket 3044 tied against a neighbor at 3045. Dreamcast
already agreed with our declaration. Slot 3827 was the better lead.
The public spelling of `TQuestLogWindow::UpdateQuestLocator` displaced
two neighbors with its own unit held out. Dreamcast's private member
gives 3044. Restoring it keeps the public plural method callable by the
slider and removes the apparent conflict in `events`.

The thirteen adventure handlers taking `ExtraInfoUnion*` all missed
their intervals. Dreamcast's `NewmapCell*` fits all thirteen. The base
starts at offset zero, so reading its packed record hides that distinction
in optimized code. At 0x51d342 SoD reads the full cell's object type
at +0x1e before the Mystical Garden reward dialog. Restoring the unused
local gives all 267 bytes. All 104 exact shared samples in `events`
now fit with the whole unit excluded from the anchors.

The same evidence puts `RequestConfirmation`, `HandleRequests` and
`Finish` in the protected section of `CNewPlayerUpdateProc`. Windows
adds a virtual slot for `Finish`. Its protected virtual name hashes to
397 and the older nonvirtual form to 396, both inside 393–398.
`CTownNetMsgHandler::HandleGiftMsg` is a protected override at 257
inside 256–261.

On the Chinese branch the shared sample grew from 2,866 to 2,867.
The maximum ordered subset grew from 2,298 to 2,315 at either table
size, leaving at least 552 conflicting assignments. The bound assumes
the current pairings, calling conventions and table sizes. It counts
names, not independent source edits or Complete folding decisions.
The [Complete replay](icf-array.md#file-local-helpers-and-the-voronoi-source)
still requires 112 winner changes with the provisional moves.

### Hero ID readers

The map reader at SoD 0x53bd00 and save reader at 0x53bd80 each
decode a byte. Their inferred names `read_hero_id` and `load_hero_id`
with return type `THeroID` land in LINK buckets 6473 and 432. The
neighboring jumps bound those buckets to 6472–6474 and 431–433.
Both feed hero ID fields directly, including the town garrison and
the map's nonrandom hero. Windows stores the setup heroes four bytes
apart where Dreamcast has signed bytes. The setup array, placeholder
and identity fields use the same enum by inference from these stores
and their use in selection and campaign lookup.

Complete retains both functions at 0x4ba1c0 and 0x4ba210. The map
remap applies to format 14, the save remap to versions below 25.
The 0xff sentinel becomes `eHeroNone` before either remap. The
independent short reader at SoD 0x53be00 still has a provisional
name. Complete expands it in the loss condition reader.

### Custom hero records in the map header

The map is `std::map<THeroID, CMapHeaderData::t_hero_customization>`.
All 79 SoD jumps for the class and its instantiations fit. The
destructor at 0x4ab020 and copy at 0x4aafd0 locate the nested
name. The pair destructor at 0x4aafa0 and construction at 0x4aab80
also identify the enum key and the class tag. At 0x54ab40 the
portrait parameter is itself a `THeroID`. The string and eight-player
mask are passed by value. The map and save readers keep the 0xff
portrait sentinel and the same on-disk bytes.

`GetDisplayFace` and `GetHeroInPos` at 0x684dc0 and 0x684f60 return
`THeroID`, as in Dreamcast. Its older `MakeHeroFilter` index was
an int. The later lookup takes the address of the index as a
`const THeroID&`, and the selected ID goes straight to the player's
available heroes. The two games use the same selection code here.

The minute table at 0x641ae8 (SoD 0x7ca930) has eleven entries,
including the final zero. Using the timer's unsigned long type keeps
both multiplies in `UpdateTurnDuration` at 0x68103c and 0x68103f.
In Complete the helper costs 41 instead of 42 in VC6's inline trace.
The final vector destructor in `BeginNewGame` costs 94 and gets
exactly 94 instead of 93. The preceding cleanup still calls it.
This recovers all 31 calls and all 57 relocations at 0x58c570.

### Campaign stream storage

When opening a campaign from an archive, `t_campaign_header::open`
at 0x4f32d0 allocates the resource by its byte count. The call at
0x4f34cd and the debug C++ library's `ostrstream` call at 0x74a259
both go through 0x408bca to 0x4f3a60. The library refers to
`??0strstreambuf@std@@QAE@PADH0@Z`, taking a writable `char*`.
The campaign buffer and its allocation now have that type in both
trees. The resource reader takes `void*`.

An `unsigned char*` buffer selects the `PAEH0` overload. Both
overloads have the same 108 bytes here and both hash to bucket 4037.
Only the plain `char*` form lets LINK discard the extra 0x70-byte
library constructor ahead of the `ostrstream` destructor. Complete expands the buffer initialization in
the campaign loader at 0x488880.

### The original entry point

The [Victor TIFF readers](../vc6/victor-library.md#tiff-strip-and-group-4-readers)
remove 0xb0 bytes. The campaign buffer saves another 0x70 and the
[strip writer](../vc6/victor-library.md#tiff-strip-writer-and-bit-output)
the final 0x60. With these changes Microsoft's LINK 6.00.8168
puts VERSION at 0x742aa0, zlib at 0x743080 and the program entry
at 0x768be0. The virtual size of `.text` is 0x3ac81f. Both images
have 57,788 relocations. The import and resource sections agree
byte for byte. The order of the jump table and the layout of data
still differ. These totals alone cannot identify individual bodies.

### Campaign scenario records

The briefing record is `struct TCampaignBrief::t_scenario_info`.
Both its constructor at 0x4a6550 and destructor at 0x4a66f0 support
the nesting. All 26 associated jumps fit, including the copy and
assignment operators and iterator helpers whose decorated names
refer back to both identifiers. The class declaration stays in
the window header. The definition in the briefing unit keeps all
213 contributions at their original addresses. Complete keeps the
same destructor at 0x45ae70 and vector insertion at 0x45c960.

### Multiplayer map requests

The queued row has the spelling `struct t_map_header_request`.
All 24 SoD vector, allocator and algorithm jumps fit this name.
The original Dreamcast integer queue predates the second map list.
The flag at +0 selects the list and the row at +4 selects its entry.

All five interfaces carrying the selector fit `bool` (`_N`) and miss
with `unsigned char` (`E`). At 7,124 buckets the constructors for
`CMapFileNameMsg` (0x66abb0), `CGameHeaderInfoMsg` (0x66ae80) and
`CMapHeaderRequestMsg` (0x680ca0) land at 6702, 5857 and 3724.
`HeaderRequested` on the manager (0x680960) and the sending process
(0x6809b0) lands at 2191 and 1088. Both games use the same boolean
through the message fields, queue and senders.

`GetFirstAvailable` (0x680780) fits the protected section next to
`GetProc` at 1143. `SetFilter` (0x67c450) fits private at 4057.
These recoveries add 31 jumps to the common order of the stock link.
Absolute jump slots still depend on the names of the rest of the game.

### Equal bodies and example names

**Equal bodies.** None of the 1,965 ambiguous ledger rows calibrate
the table. For each of them, compare the proposed name with every
original function sharing its masked bytes. Exactly one compatible
address agrees with the existing placement in 679 cases. Another nine
give a sole alternative. Keep those nine out of the placement search
pending caller evidence. For instance, the RMG vector destructor has
the same masked bytes at 0x6241a0 and 0x52a1e0. Check the referent
types before changing any pairing. The command leaves the ledger intact.

**Source examples.** Dreamcast's `game::SetupNetPlayerNames` at
.text+0x1037f4 predicts bucket 1505. The jump to the empty SoD member
at 0x5c56a0 lies between 1503 and 1505. This supports the SoD identity.
It leaves the presence of that unused body in Complete open.

| SoD body | Proposed x86 symbol | Bucket | Neighbour bounds |
| --- | --- | ---: | --- |
| 0x41af00 | `?SleepAllWidgets@TAdventureMapWindow@@QAEX_N@Z` | 762 | 758..765 |
| 0x72a1a0 | `?Sleep@heroWindow@@QAEX_N@Z` | 4013 | 4013..4015 |
| 0x72a230 | `?OnSleep@heroWindow@@MAEX_N@Z` | 3106 | 3106..3107 |
| 0x41fb00 | `?OnSleep@TAdventureMapWindow@@MAEX_N@Z` | 5419 | 5418..5420 |
| 0x728780 | `?on_sleep@widget@@MAEX_N@Z` | 3983 | 3983..3984 |
| 0x4a09a0 | `?on_sleep@button@@MAEX_N@Z` | 6588 | 6588..6588 |

Dreamcast 0x370 supplies the first name directly. The remaining names
and protected hooks are reconstructions. Each override agrees with
its base in spelling and signature. Retail dispatch and the calls from
unrelated classes establish a public, ordinary nesting operation.
The old flat loop and the inherited nesting operation can coexist.

### Deleting destructors

The VC6 object for `CGameChatEdit` names a vector deleting destructor
(`??_E`) in the vtable. Its COFF weak external record points to the
scalar deleting destructor (`??_G`). In SoD two ILT jumps enter the same
body at 0x41c860. `homm3 odbuild ours` reports this as `weak-vtable`.
The pairer resolves the slot after emission-order alignment, since the
alias has no emitted body of its own. It requires a single consistent
COFF default across objects, no strong definition of the alias, two
jumps and equal masked bytes. Existing placements and direct call-site
evidence take precedence. The wrapper's calls then supply ordinary
site evidence for the destructor and operator delete.

On the 146 cached group-4 objects this found 230 exact wrappers and
16 previously unpaired ordinary destructors, 13 exact. The three
remaining differences are `type_func_button` at 0x4a0e10,
`TCombatHeroSubWindow` at 0x4c2320 and `t_quest_artifact` at 0x5fb280.
Shared wrapper bytes without direct caller votes still carry the
ledger's ambiguous label. The independent ILT check below corroborates
223 of these 230 class assignments.

Follow the first call of each 54-byte deleting destructor that saves
`this`, calls operator delete at 0x749ee0 second and returns four
argument bytes. Require compatible jumps for the class's scalar
deleting destructor (`??_G`) and ordinary destructor (`??1`). If two
jumps enter the wrapper, reserve a distinct one for the vector alias
(`??_E`). Use one table size for the entire chain. Reject competing
owners and any disagreement with an existing assignment at either end.

On the ledger at 13c4f0982, 316 chains each have one compatible
placement. Of those, 315 agree with all existing assignments. This
resolves 111 ambiguous symbols and adds 277 previously unpaired ones.
The exception exposed a class ownership error. The name
`force_feedback::t_enclosure` had been given to the implementation
and the outer class had a provisional name. The jump to the wrapper
in the adventure window at 0x41aeb0 calls the outer destructor at
0x5353c0. The wrapper at 0x535d40 calls the inner one at 0x534fa0.
Complete's exception descriptor at 0x65f2b0 independently names
`force_feedback::t_enclosure::t_create_failure`.

The constructors also locate the destructors. SoD emits
`t_initializer::~t_initializer` at 0x534860 before `initialize` at
0x534950. The inner enclosure destructor at 0x534fa0 precedes
`get_boundary` at 0x535020, even though its first use comes much later.
Both are ordinary out-of-class definitions after the constructors.
Complete expands them into the exit thunk and the outer destructor.
Declaring the implementation with the enclosure operations also puts
the enclosure map at 0x535690 before the mouse and project smart pointers
at 0x535a30 and 0x535b50, then the inner enclosure pointer at 0x535c50.
All 131 force feedback contributions now have their SoD addresses.

The initialization exception's deleting wrapper at 0x534750 precedes
the implicit destructor at 0x5347a0. Both trees now use that order.
In Complete the precompiled standard headers give its wrapper checksum
0x3d185aa6 and keep it at 0x4b66d0, as required by the vtable at
0x63e60c. The [fold replay](icf-array.md#the-force-feedback-exception-and-the-hero-table)
distinguishes this case from the other exception classes.

The following SoD addresses and buckets support the reconstructed
public class and its private nested implementation.

| Member | t_enclosure | Bucket | t_enclosure::t_impl | Bucket |
|---|---|---:|---|---:|
| Constructor | 0x535300 | 4191 | 0x534c00 | 2969 |
| Destructor | 0x5353c0 | 1541 | 0x534fa0 | 2757 |
| Scalar deleting destructor | 0x41aeb0 | 3394 | 0x535d40 | 4540 |
| get_boundary | 0x5353f0 | 4644 | 0x535020 | 4722 |
| start | 0x535450 | 2130 | 0x535480 | 6201 |
| stop | 0x5354c0 | 4802 | 0x5354f0 | 756 |
| move | 0x535530 | 3218 | 0x5350e0 | 465 |
| change_parameters | 0x535570 | 5687 | 0x5351c0 | 3040 |

The four `auto_ptr<t_impl>` operations at 0x5355c0, 0x535600,
0x535660 and 0x535d90 also fit (572, 3556, 3478, 1076). The namespace
functions `initialize`, `on_window_moved` and `start_effect` fit at
0x534950, 0x534a30 and 0x534b50 (4036, 5178, 6680). Exact parameter
spellings remain provisional where several signatures share a bucket.
Only the implementation needs the IFC SDK. The users of the public
interface now include its own header.

Use `--od-ledger PATH` for a pairing snapshot of the same source
revision. A new measurement of the affected debug objects resolves
all 317 unique chains, including the two above. With the older ledger
`icf-native --destructors` withholds the disputed class's methods.
Reusing its name for a different class would otherwise silently assign
the old addresses to those methods.

### Vector insertions

The two `insert` overloads expose the value type even when many pointer
vectors produce the same bytes. In the Chinese image the one-element
overload pops eight argument bytes and calls `begin`, the count overload
and `begin` again. The count overload pops twelve bytes and starts with
three calls to `size`. Require all four names for **one specialization**
to fit their jumps with the same hash table size. A caller that pops four
bytes and calls `end` then the first overload can additionally identify
`push_back` and `end` if both hashes agree. Reject competing identities.

| Specialization | push_back | end | insert one | insert count |
|---|---|---|---|---|
| `vector<resource*>` | 0x442530 | 0x442c90 | 0x442cb0 | 0x443440 |
| `vector<CSprite*>` | 0x5591b0 | 0x55b8e0 | 0x55b900 | 0x55f2c0 |
| `vector<THeroID>` | | | 0x4fa030 | 0x4fa090 |

These are the [three caller paths](icf-array.md#reconstructed-identities)
through the graphics cache, sprite array and hero IDs. In particular
0x442530 receives the address of the resource vector at +0xd0. At
0x425732 and 0x425768, `advManager::Open` stores a sprite or bitmap
pointer. Each arm converts that pointer to a temporary `resource*`
and calls `push_back` directly. This accounts for both stack slots
in SoD and their reuse in Complete. The earlier `cacheGraphic` wrapper
was spurious. Removing it also removes one excess incremental jump.

With the same debug snapshot as the destructor analysis, 370 members
have this support. Eight conflicting pairs are withheld, including
resize methods whose identified count insertion belongs to another
specialization. The inference is local to the evidence report. The
vector report alone never changes a score.

### Resource disposal and map objects

The Chinese game has one 27-byte disposal helper at `0x426790`. Its
144 calls from 79 functions include sprite, sample and general resource owners. The one
incremental jump at `0x40c810` lies between buckets 6329 and 6331.
With the debug calling convention, `Dispose(resource*)` hashes to 6331.
The sprite and sample overloads hash to 3394 and 4796. The null guard
in the former sample wrapper also has no matching body. Dreamcast's
two platform-specific overloads handled different caches.

The shared Windows helper dispatches through virtual slot 1. Its callers
still distinguish a helper call from a direct virtual release. For example,
`advManager::Close` releases the monster attack sprite directly at
`0x42626b` and uses the helper for samples at `0x4263c8` and `0x426566`.
The original header boundary remains inferred. Dreamcast, Loki h3maped
and Android retain a four-argument `GetSoundFile`. In Chinese SoD the
two calls in the sample reader (0x6434ab and 0x6434da) pass a name,
an owning array and a size reference to 0x6430b0. The private
`ResourceManager` spelling `load_sample_data` fits the call and the
incremental jump interval (3139 within 3137 to 3140). Only `GetSample`
belongs in the public sample API. The briefing window uses neither API. The eight previously omitted
`eRS_Messages` enumerators come from Dreamcast CodeView.

Both map readers keep the old sprite pointers in `vector<resource*>`.
In `loadMapObjects`, the source vector uses `CSprite*` subscript at
`0x5ad754`, while the destination uses `resource*` subscript at
`0x5ad762`. Its resize at `0x5b1c70` was missing from our objects.
At `0x5ad862` the loop calls the virtual slot directly. Complete folds
the two vector specializations' identical methods. The call operands
alone cannot distinguish their source types.

Dreamcast records references for the following object parameters.
The Chinese jumps independently support the same declarations, retaining
the Windows stream and version arguments. The helper readers called
by `readObject` still take object pointers.

| NewfullMap member | Chinese body | Neighbour bounds | Reference | Pointer |
|---|---|---|---|---|
| readObject | 0x5ab4f0 | 2476..2478 | 2477 | 2299 |
| loadObject | 0x5abc00 | 3230..3233 | 3232 | 4870 |
| saveObjectType | 0x5ac2f0 | 2694 | 2694 | 6805 |
| loadObjectType | 0x5ac7e0 | 5319 | 5319 | 3498 |

The four `loadObject` reads and nine `loadObjectType` reads store their
lengths in `count` before testing them. Removing those assignments
from `loadObject` also makes VC6 expand it in Complete's loader. The
restored reader stays out of line as at the retail call site.

For `CSprite::GetNumSeqs`, check the local jump targets too. The SoD
table at `0x4d92b1` sends values 74 through 78 to the default at
`0x4d92a8`. Only 65, 72 and 79 select the explicit zero return at
`0x4d92a4`. Complete merges both returns at `0x47c1f7`.

### Resolving identical bodies using code references

The pairing pass uses the jump table after the ordinary call, order
and startup passes. Only unique masked bodies with a single jump
calibrate it. A name must fall between the compulsory neighbors in
every longest bucket sequence for both 7,123 and 7,124 buckets.
The same condition must hold for another body connected by a code
reference at the same byte offset in the object and the executable.
Both ends must be unique among these candidates in both directions.
An occupied address can change hands only if its old owner has an
equally supported destination with the same masked bytes. Repeat
that check until every remaining pair still has its partner.

On the 146 Chinese game objects this identifies 25 previously unpaired
bodies and corrects 17 assignments. For example, the count insertions
for resource and sprite pointers now resolve to 0x443440 and 0x55f2c0.
These are identification gains. The code at those addresses did not
change.

With the shared adventure screen, message allocation and combat edits,
the simulator counts 10,502 jumps and 12,886 game bodies, 34 extra
of each. It pairs 12,689 bodies, leaving 197 object and 163 native
bodies unpaired. The first predicted body is 352 bytes late and the
end before Victor is 7,024 bytes early. Of the paired bodies, 11,839
spans and 11,682 successors agree. No predicted absolute body address
agrees. The two builds still need separate layout checks. Complete's
7,459 game entries retained their order and folding keys.

## Shared forms in the sprite and bitmap code

All 41 paired `cspriteframe` bodies and every `bitmap16`, `bitmap24`
and `bitmap8` body match both Windows builds. The renderers share one
row loop. `Draw` at 0x4dc8e0 returns early on an empty extent, declares
`code` and `runLength` ahead of `skipped`, reads each packet inside the
skip loop, and ends every run copy on `--count > 0` (`ja` after the
decrement). A mirrored row starts at the row's pixel pointer plus `dx`
plus `sw`, two scaled additions. The packed-cell renderers decode
`*src >> 5` and `(*src & 31) + 1` without a packet local. Their flag
case is a `switch` that falls into the default when no flag colour is
given (0x4ddec0). The shadow renderers bind a palette they never read.

`Clip` at 0x4dcf60 keeps two deltas and two end coordinates in separate
locals, like the scaled clippers. The PCX importers declare the image,
one result for every Victor call, then the header (0x490b10, 0x4935d0,
0x494b00, 0x4da7b0). The encoders count the control byte before picking
the code and close their line loops on `--linesToGo > 0`.

`CSpriteFrame::DrawCombatHero` has no SoD body between 0x4e0980 and
0x4e1730. An in-class body removes ours, but moves Complete's
`TCampaignBrief` constructor to 99.82%. The member is a header wrapper now
(a3b959ddd); no object emits it.

## The ledger

The score is instruction-level, like objdiff's: both bodies with relocated
fields zeroed (base relocations and call displacements on the /Od side,
COFF relocations on ours), aligned instruction by instruction; an aligned
call counts only when both sides call the same function (paired to each
other, or two bodies with equal bytes). 100 means equal masked bytes and
no callee differing. Frame offsets are compared as they are: under `/ZI`
they encode declaration order.

`config/od_baseline.tsv` keeps CUR/MAX/HIST like `config/match_baseline.tsv`:
MAX holds while the function's source fingerprint (`status`'s `tokens1`)
is unchanged or unknown (a helper with no retail address has none) and a
changed fingerprint resets it; HIST keeps the peak. Each row carries its
pairing state: `paired`, `ambiguous` (equal bytes shared with other
functions on both sides with only emission order to distinguish them)
or `unpaired`.

`config/od_exceptions.tsv` lists the reviewed Complete-versus-SoD 3.1
changes. They stay in the overall SoD total. The shared-source
comparison reports them separately.

The [functional differences](../versions/sod-3.1-chs.md) cover the nine
Chinese font functions, the related text-entry adjustment and the Conflux
Grail spell rules. The latter agree across both 3.1 builds and change in
English 3.2. The notes also track differences still under investigation.

`widget::widget(short x6)` was listed too, as zeroing three more fields
and an `ostringstream` report; the three fields are Complete's own, stored
earlier, and the `ostrstream` off-screen report is `_DEBUG` code (DC's
release body leaves a 22-line gap in its place). Our source keeps it under
`#ifdef _DEBUG` and the body is exact at /Od /ZI /D_DEBUG.

`randomize_witch_hut` was listed too, as Complete's mask filtering; SoD 3.1
filters through the map's disabled skills as well (`game+0x4e658`), and
the body now has the /Od shape.

The /Od build links the debug CRT (`_CrtDbgReport`, `dbgheap.c`), so
`_DEBUG` code is present: `widget`'s report, the `ostringstream` diagnostic
in `resource::dispose`, `OutputDebugStringA` in `DDBlit` and
`DDRestoreSurfaces`, the `DEBUG_TRACE` lines. `homm3 odbuild compile`
therefore defines `_DEBUG`, now through `/MTd` (`DEBUG_RUNTIME`); over
ai, game and kb that raised LoadGame 79.64 -> 93.81, choose_shooter_action
41.49 -> 51.02 and four more, and lowered only TransmitSaveGame
(55.29 -> 47.82, a trace line of ours that SoD 3.1 does not have there).

### First numbers

At the ledger's first checkpoint (commit "odbuild score", on lane FC's
`native/chs-od-build` at 73ad97f51):

| | |
| --- | --- |
| our functions (each key once: a header inline counts in one unit) | 12,718 |
| paired with an /Od body | 11,504 (of them 1,993 ambiguous) |
| exact at /ZI | 9,011 (78.3%), fuzzy 94.29% |
| with a Windows ledger row | 4,228 |
| exact at both /ZI and retail | 2,213 |
| exact in retail, not at /ZI (structure leads) | 1,976 |
| unpaired | 1,206 |
| reviewed SoD 3.1 changes | 8 |

After this lane's fixes: 9,060 exact, 2,263 exact at both, 1,926 leads.

The unpaired 1,207 are 313 dynamic initializers (`_$E`), 213 compiler-made
deleting destructors, 172 `std` template instances, 234 functions with a
retail address (units with no unique identical anchor in the /Od image,
such as `global`, `gzio`, `hexcell`, `unnamed_59b2c0`, `playvideo`, and
Complete-only code) and 275 others.

Each non-exact pair gets a class (`score.tsv` column `kind`), first match
wins: `order` (equal once frame slots are numbered by first use: locals
declared in another order), `frame` (equal but for the frame size too: a
local nothing reads), `calls` (the call lists differ: a helper, an
accessor) and `code`. Over the 1,930 retail-exact leads: code 1,279, calls
573, order 77, frame 1. Comparing the prologues' `sub esp` over the
1,953 leads left after the first fixes: 906 equal frames, 676 where ours
is larger (a local or temporary the original does not have: `bool ok =
...; return ok;`, two locals where the original reuses one) and 371 where
the /Od frame is larger (a local ours folds away: a switch temporary, a
local constant table, a copied pointer).

`homm3 odbuild score UNIT` compiles the units (`/Od /ZI` and the `/Gr`
names), re-pairs (about 40 s for the whole image, which the pairing always
reads) and lists each listed unit's non-exact rows and MAX movements; with
no units it scores the objects in `build/od-build/obj`. That is too slow
for every `homm3 build --fast`, so it stays a separate command. The README
line under the game's score block is rendered from the ledger
(`--write-readme`).

## Source files

Over the 6,354 of our ordinary definitions (COMDAT selection NODUPLICATES
in our `/ZI` objects; inline bodies are ANY) that have an /Od pair:

- **no function lies in another unit's object.** Every unit is one run of
  the image. Our file assignment of these functions is the original's.
  (The pairing's `order` step aligns within a unit's own gaps, so a stray
  could only come from the identical, site, calls or vtable steps; none
  does.)
- **The units' order is retail's.** The ten adjacent pairs out of
  file-name order are those [vc6-projects](vc6-projects.md#units-whose-file-name-is-not-in-retails-object-slot)
  already lists from Complete's link: `objnames` (between `advmgr` and
  `advspells`), `customcampaignwindow` (ahead of `customcampaign`),
  `gzinflatebuf` (between `genericresource` and `gzfile`), `gamecontext`
  (between `inputmgr` and `kb`), `rmg_support` (between `levelupwindow`
  and `lodfile`), `rmg` (ahead of `random_object_placer`), `seerhuttext`
  (ahead of `seerhut`), `rmg_terrain` (between `systemoptionswindow` and
  `text`), `textscroller` (ahead of `textntry`), `rmg_voronoi` (between
  `viewwrld` and `widget`). An independent link two months older confirms
  every one of those name constraints and adds none.

## Definition order

### Comparing the two Windows executables

`homm3 odbuild structure --objects DIR` writes `shared-order.tsv`.
It sorts ordinary definitions by original Complete RVA and finds
the longest increasing sequences of original SoD addresses. Its input
is restricted to unique masked body matches in SoD. Tied Complete
addresses among the paired definitions are left out. A game-only
checkout reads the Complete RVAs from `config/match_baseline.tsv`
when the generated symbol CSV is absent.

With the restored graphics cache and the checked-in Complete ledger,
1,845 of 1,852 definitions fit a common order. The report distinguishes
three cases using the longest sequence ending and starting at each row.

| Membership | Rows | Interpretation |
|---|---:|---|
| `all` | 1,844 | The only possible occupant of that rank in a longest sequence |
| `some` | 2 | Either `isCreatureSpellUsefulOnTarget` or `is_valid_caliph_spell` can occupy rank 274 |
| `none` | 6 | Keeping this row would shorten the sequence |

The six exceptions are `DisableAllButtons`, `get_last_backpack_index`,
`value_of_learning`, `type_object::~type_object`, `getRmgGuardValue`
and `update_artifact_widget`. Check first use, emission and the surviving
Complete copy before inferring a source move. This sample excludes
inline COMDATs and cannot settle which copy of a folded body survived.

### Comparing our objects with SoD

VC6 emits an ordinary function where it is defined, with one exception
measured for this page (SP3 and RTM alike, `/Od /ZI`): a `static` function
whose body comes before its first reference is emitted right behind the
first function that references it, several such in definition order;
one defined after its first reference is emitted at its definition. Our
objects follow the same rule, so the two emission orders are compared
directly.

The per-file comparison in `structure.tsv` favors functions with a
Complete address. The same 146 objects have 6,817 paired ordinary
definitions in 146 runs. The comparison flags 81 rows without Complete
addresses and five with them. It compares our section order with SoD,
so the counts can differ from the direct address comparison above.

The earlier source inventory gave these leads:

- **232 functions without a retail address lie elsewhere in the /Od
  object** (189 of them not `static`): `ai_player` 27 (the
  `type_*_artifact` constructors each before their class's `get_value`),
  `singleselectionwindow` 25 (the `CNewPlayerUpdateMan` members among the
  network message handlers), `rmg` 20, `philai` 20, `game` 10,
  `rmg_support` 9, `mapcell` 9, `multiplayerwindow` 8, and 1 to 7 in 36
  other units. Without a retail address nothing contradicts the /Od place,
  but a body that Complete inlined everywhere must stay ahead of its
  callers for `/O2` to expand it, and a `static` one moves by its first
  reference, so each unit needs its own move-and-build pass; none is made
  yet. `structure.tsv` gives, for each, the function the /Od build has it
  behind.
- **24 functions with a retail address lie elsewhere in /Od than in
  Complete and ours** (kept): `army` `is_valid_caliph_spell`,
  `combatcontrolsubwindow` `type_combat_sub_window::DisableAllButtons`,
  `customcampaign` `t_start_bonus::setTown`, `customcampaignwindow`
  `CampaignHeaderPointerLess::operator()`, `event_record`
  `~type_event_record`, `multiplayerwindow` `CMPEdit::OnKeyPress`, five in
  `philai`, two in `rmg`, `rmg_river` `~TRiverPlacementOp`, `rmg_terrain`
  `paintRectangle`, `rmg_voronoi` `getRmgPointOrientation`, `seerhut`
  `type_experience_quest::loadFromMap`, six in `singleselectionwindow`,
  `smackmgr` `drawSmackerFrame`.

The [fold and discard evidence](link-layout.md#source-order-hidden-by-identical-bodies)
later resolved the campaign bonus, event record and experience quest
cases. Check which copy survives before treating a shared address as
an ordering constraint.

## Helper first users

An inline function's /Od copy lies behind its first caller in the first
object (in link order) that calls it. The 146-object comparison flags
41 differences in the first object. In 25 cases the object holding
the original body emits no such copy in our build. Review the
`first-user` rows in `structure.tsv` alongside native calls.

In the earlier inventory, 74 inline functions of ours had
their /Od copy in another object than our first caller; 32 are not `std`
templates, and in 23 the holding object of ours does not call the helper
at all, so the original called it there and ours does not:
`adventuremapwindow` calls `widget::sleep`, `message::message()` and
`min`; `advmgr` calls `CLogFile::Log`, `mouseManager::Enable` and
`Disable` and `game::get_cell`; `ai` calls `army::GetName`; `campaignbrief`
calls `SCampaign::getCurrentMap` and `getCurrentCampaign`; `command`
calls `combatManager::get_current_army`; `customcampaign` calls
`writeValue<unsigned char>`, `writeValue<unsigned short>`,
`readLittleEndianValue<short>` and `writeLittleEndianValue<int>`; `rmg`
calls `type_2d_vector::operator+`, `type_edge::get_reverse_edge`, `getLeftNext` and
`getOppositeSitePosition`; `rmg_support` calls `TPoint<unsigned>::x`/`y`
setters and `TUncopyable`'s constructor. These are leads for the helper
sweep (lane FC); the list is `structure.tsv`'s `first-user` rows.

## Locals and scopes: fixes made

Each change below is exact at `/ZI` and stays exact in retail (`homm3
build --fast`, all three images for the shared `resourcemanager`):

- **Declaration order** (21 functions, commit "Locals declared in the /Od
  build's order"): loop counters and read/write buffers declared at the top
  of their block, an initialization split into an assignment where the
  local is declared ahead of its first value. `ai`, `ai_combat`,
  `ai_tactical`, `creature_bank`, `cursor`, `findpath`, `mapcell` (6),
  `sacrifice_window` (3), `search`, `soundmgr`, `textscroller`, `u2dvers`,
  `window`.
- **No result local** (`dxplay`, 30 DirectPlay wrappers): `if (m_hRes < 0)
  return false; return true;` instead of `bool ok = m_hRes >= 0; return
  ok;`; 18 become exact at /ZI, 12 rise. Retail's `/O2` folds both into
  `setge al`.
- **One local reused** (`resourcemanager`, the six `Get*` resource
  getters): the cache hit and the loaded resource share one `result`.
- **No result local** (`event_record`, 13 `load`/`save` members): `if
  (file->read(...) != size) return false; return true;`; 4 become exact,
  9 rise (the /Od `type_record_erase::save`, for one, writes the type
  byte itself where ours calls `type_event_record::save`).

### Statement shapes the /Od bodies decide

Reading rules confirmed on the window and input units (each rewrite is
exact at `/ZI` and holds Complete):

- **Frame order.** Named locals take slots in declaration order, class
  temporaries follow them, and the temporaries of `switch` statements
  come last, in the order the switches open. A slot loaded once from
  `msg.codeY` and compared several times is a `switch`, not a local.
- **A forward `goto` leaves a stub.** `MouseMessageHandler` (0x588d30)
  ends each button arm with a jump to its own `jmp 0x588e8e` placed after
  the function's `return`, in reverse order. VC6 `/Od` emits one such
  stub per `goto` to a label not yet seen; `break` jumps straight to the
  end of the switch. The arms are `goto setPosition;` with the label
  inside the last arm. In a function with an exception frame the same
  `goto` jumps straight to its label with no stub (the hero screen's
  `WindowHandler` 0x5726d0 and `UpdateHeroScreenStatusBar` 0x570740 share
  one skill-range dispatch: two arms `goto showSkill`, the label inside the
  third range's block; only the handler, which has the frame, jumps
  directly).
- **A contiguous case range** compiles to two compares and a spare `jmp`
  (`cmp 0; jle out; cmp 5; jle body; jmp out`); `x > 0 && x <= 5` has no
  spare jump and reloads the operand.
- **An empty arm** shows as `jne next; jmp end` (`else if (msg.id ==
  MESSAGE_KEY_DOWN) { }` in the system options handler, 0x6b9ada).
- **A last case without `break`** has no jump before the switch's end
  (`THighScoreWindow`'s handler 0x586021, system options 0x6ba1ae).
- **`a++; a %= n;`** stores and reloads `a` between the two statements;
  `a = (a + 1) % n` does not (`inputManager::GetEvent` 0x5892e0).
- **`p = q = r = 0`** reads each stored value back into the next
  (`localEvent.qualifier = localEvent.codeX = localEvent.codeY = 0`).
- **An implicit conversion to a class argument** is constructed before
  any argument is pushed; an explicit `T(x)` temporary is built in
  argument order, after the arguments to its right
  (`equip_artifact(eArtifactSpellbook, eArtifactSlotSpellbook)` at
  0x57b820 through `type_artifact`'s converting constructor).
- **A conditional expression argument** is evaluated into a temporary
  ahead of the pushes; an `if`/`else` assigning a named local gives the
  same instructions, and only the slot order tells them apart.
- **A difference only a branch target shows.** `homm3 odbuild diff`
  prints branches without their targets, so a pair can score below 100
  with an empty diff when an `if` is nested instead of sequential or an
  arm ends in `continue` instead of `else` (`army::consider_attack`,
  `armyGroup::Add`, `combatManager::AreaEffect`,
  `advManager::TeleportTo`). Compare each branch's target as an
  instruction index relative to the branch to find it.
- **A loop that ends in `if (A && B) { ...; continue; } break;`** has no
  jump after its last `continue`: every failing test goes straight past
  the loop and the unreachable `break` and back edge disappear
  (`combatManager::place_obstacle`, 0x4b7cc8–0x4b7d31). Written as
  `if (!A || !B) break; ... if (!x) break;`, each final test keeps a
  `jcc skip; jmp exit` pair.

- **`__LINE__` under `/ZI`** is a per-function static (`movsx reg, word ptr
  [__LINE__Var]; add reg, N`) whose value is the line of the function's
  opening brace; N is the token's distance from it. Complete's `/O2`
  literals are the same sums, so `#line` before a definition (with the
  body's spacing, or a further `#line` where the body is shorter than the
  original) reproduces both builds (wingraph's DD* functions,
  `InitConnection`).
- **An enum tested for truth on the left of `&&`** (`attack_cursor[j] &&
  distance < closest`) makes VC6 `/Od` materialise the right-hand comparison
  with `setl` and test the byte; `attack_cursor[j] != SELECT_NULL && ...`
  gives the ordinary `cmp; jge` chain the SoD body has
  (`SetCombatDirections`).
- **`switch` case bodies follow source order at `/Od`** but not at `/O2`:
  DDSD's error names are in ddraw.h's order in SoD and either order is
  exact in Complete.

## Open leads

- A helper the /Od build calls can cost Complete bytes through the header
  alone. `heroWindow`'s sleep test (0x72fd30, called by
  `heroWindowManager::Main` at 0x72fcc4) moves Complete's `TCampaignBrief`
  constructor to CUR 99.82% when declared in `window.h`, in the class or
  after it; the campaign's cheater getter (0x584820) moved
  `army::do_attack` to 99.96% when defined after `SCampaign` and holds
  when defined in the class. A whole-tree `homm3 build --fast` does not
  print `CUR ... (MAX held)` lines; name the units to see them.
- 77 retail-exact functions still differ only in declaration order, most
  in units lane FC is editing: `game` 9, `ai_player` 7,
  `singleselectionwindow` 6, `hero` 6, `seerhut` 5, `rmg` 5, `town` 4,
  `townmgr`, `swapmgr`, `remote`, `customcampaign`, `army` 3 each, and 14
  more units. `homm3 odbuild score --list leads` with `odbuild diff NAME`
  (its second line maps the /Od declaration order onto our names) is the
  worklist.
- A temporary's slot: `CSprite::ResetPalette` (/Od 0x4d7ce0) has the
  `TPalette16` temporary of `SetPalette(TPalette16(palette24))` above the
  named `palette24`, while VC6 SP3 and RTM put temporaries below every
  named local. No spelling tried reproduces it (a chain of temporaries
  moves the construction order); the rule for that slot is not known.
- The 676 leads whose frame is larger in ours are the next class: a local
  the original did not have; `text`'s `Initialize*` tables, for one, use
  a second counter `j` where the /Od build has one `i`.
- The guard record's SoD class name is probably `type_quest_guard`, like
  `type_quest`: its constructor, `load` and a void `save` fit their tight
  jump windows (buckets 3372, 1256 and 983 in 3371..3373, 1255..1257 and
  979..985), where `TQuestGuard` misses all of them; no `read` spelling
  tried fits 7054..7059. The rename touches the map and events units.
- The scalar stream names were recovered from separate inline bodies.
  See [Scalar file operations](#scalar-file-operations).
- The game's `readFrom` and `writeTo` take a stream pointer and a count
  reference. The editors' `readValue(TRawIStream&)` takes one argument.
  The paired jump intervals above support the game's pointer return.

## Asserts, release checks and traces

What the /Od build can say about statements release code drops:

- **No assert is compiled into any game function.** The only callers of the
  debug CRT's `_CrtDbgReport` (0x76c3c0) are CRT functions; `_assert`
  (assert.c) is not linked at all, and the only game source paths in the
  image are `Remote.cpp` and `WINGRAPH.CPP`, both runtime error reports
  that retail keeps. The project defined `NDEBUG` beside its debug CRT:
  `TGzInflateBuf::underflow` (0x5693c0) stores `inflateEnd`'s result into
  a local that nothing reads, the release shape of Loki's
  `result = inflateEnd(...); assert(result == 0)`. So the build is neutral
  on `assert()`: absence of code is not evidence against one.
- **A release check (`HOMM3_RELEASE_VERIFY`) is visible only through its
  calls.** VC6 `/Od` emits nothing for a discarded comparison of loads
  (probe: `static_cast<void>(p != 0)`, `(i >= 0 && i < 8)`, `(gp == s)` and
  `(idx[1] >= 0)` compile to nothing), but keeps every call (`s->len()`).
- **Traces.** The debug build keeps `DebugOut` (game.cpp, 0x538e10)
  calls whose format strings retail lacks: `choose_shooter_action` ("%s
  shooting at hex %d", before `giNextAction = COMBAT_ACTION_ARMY_SHOOT_
  ATTACK`), `move_toward` and `place_shooter` ("%s moving to hex %d",
  before the next-action stores), `army::GoBerserk` ("Berserk %s shooting
  at %s", in the `can_shoot` arm), `game::SaveGame` ("Saving file [%s]"
  before the TGzFile, "Saved Game Elapsed Time: %dms" after the CTimer
  stop), `game::LoadGame` ("Loading game: [%s]" before the TGzFile),
  `TransmitSaveGame` (five), `ReceiveSaveGame` (three),
  `soundManager::Close` ("Waiting %d msec for threads to close..." after
  VideoShutDown) and an unpaired profiler dump ("%7i msec, %5i hits: %s",
  0x5ee560). `rmg.cpp` has its own `OutputDebugString` wrapper (0x5f6590)
  called from `openConnectionPath` ("(%i,%i,%i) is unconnected.") and
  `generate` ("zone %i (%i,%i,%i) size %i"); `random_object_placer` has an
  uncalled one (0x62de40). Our source has none of these calls.

- **Dead code moves the scratch registers.** VC6 `/Od` emits nothing for
  a statement under a constant false condition, but its register requests
  still advance the EAX, ECX, EDX rotation (probe: after a jump-table
  switch a loop increment takes EDX; with `if (0) { }`, `do { } while (0)`
  or `if (0) f("x")` in between it takes EAX, with `if (0) { a = b; }`
  ECX; a discarded `m;`, `(void)m` or `if (m) { }` leaves it alone). A body
  whose instructions all agree while every scratch register from one point
  on is one or two steps off therefore marks removed dead source there (a
  disabled trace or check macro), not a different statement.
  In `game::GetStartingHeroId` (0x53dc60), the two tests Dreamcast
  keeps at 0xa69a4 before its campaign carry-over lookup account for
  exactly two steps between the class switch and the loop. The lookup
  itself and its locals are gone. The surviving guard is inferred.
- **Where an argument's temporary is built.** An implicit conversion to a
  class argument (`GiveArtifact(eArtifactAngelicAlliance, 0, false)`) builds
  its temporary before any argument is pushed; the explicit
  `type_artifact(...)` builds it in argument order, after the pushes to its
  right (`game::NewMap`, 0x544391). A conditional argument is also
  evaluated into a temporary before the first push
  (`GetVictoryConditionText`, 0x5c5a8a), and the address of a temporary
  (`SendMapChange(&CMCBuildBoat(...))`) pushes the constructor's result
  (`CreateBoat`, 0x53d9e1).
- **A value stored before the outer call's first push, one slot per
  site,** is a named local, not an argument temporary. In
  `swapManager::SetRolloverText` (0x6b5ec0) each artifact and backpack case
  stores its slot difference before pushing `gText` for
  `get_artifact(slot).get_rollover_text(gText)`; four case-scoped locals
  take four slots after the earlier cases' locals. Written inline, the
  difference is computed after the push. Repeated layout constants are the
  same: `THillFortWindow`'s constructor (0x5818d0) stores x, y, width,
  height and the step into named locals before each widget loop.
- **A test that jumps to a return's `jmp`** is the left operand of an `||`
  whose last operand guards that return: `if (!gbRemoteOn ||
  !m_humanPlayerTrade) return;` gives `je` to the `jmp` behind the second
  test's `jne` (`swapManager::SendHeroUpdate`, 0x6b4d10). A body with no
  `jne next; jmp end` pairs at all is an if/else-if chain without early
  returns (`swapManager::handle_artifact_click`, 0x6b4640).

### The 24 release checks in src/Game

| Function (/Od) | Checks | Verdict | Outcome |
| --- | --- | --- | --- |
| `type_quest::load` (0x65d1d0), `loadFromMap` (0x65d360) | `m_completionText.length() <= size()` | contradicted: no `length`/`size` call | kept, flagged: without it six other `readLengthPrefixedString` callers drop |
| `TSingleSelectionWindow::UpdateGameVars` (0x678d20) | `begin() + currentMap < end()` | No `begin` or `end` call. | `t_save_game_header::get_player_dead` at 0x678ef0 and `get_was_human` at 0x678f20 restore the calls and match both builds. |
| `TThievesGuildWindow::SetupThievesGuild` (0x6fe080) | 11 index and pointer checks | not testable (comparisons) | all removed after centering each widget in its column and using the skill row offsets. Both builds match |
| `DisplayLCWinLoss` (0x592210) | `localPos != playerLoser` (2) | not testable; they sit in the empty else arms Dreamcast's zero-length scopes show | kept (retail 81.85% without); the body is now exact at /ZI |
| `heroWindow::RestoreBackground` (0x7297e0) | `background != NULL` | not testable; /Od body equal to ours | removed: the entry guard spelled `background == NULL` keeps `heroWindow::Close`'s call without it |
| `TCampaignBrief::AddBonusIcons` (0x4a2c10) | `m_startBonusBorders[i]`, `m_difficultyButtons[i]` | not testable | removed after restoring the conditional and constant locals. Both builds match |
| `game::saveString` (0x53ea20) | `outfile != NULL` | not testable | removed after clearing the buffer in bytes including the terminator. Both builds match |
| `game::Save` (0x541900) | `outfile`, `gpGame == this`, `MapExtraSize > 0`, `mapExtra` | not testable | removed after recovery of unsigned stream counts and the four comparisons with `false` (0x4be3f0 in Complete) |

### The 51 asserts in src/Game

Loki's `h3maped` keeps its asserts' texts (macros expanded), with one
string reference per site:

- **Same check in Loki** (29): `gzinflatebuf` 24 (GzBuf.cpp, site counts
  equal per function: six `result == 0`, one `result == 1`, five
  `result == 0 || (result == (-5) && ...)`, three `pptr()` bounds, the
  pointer, `next_in` and `egptr` checks), `tiles` 5 (TilePoint.cpp).
- **Same check, Complete's column count or spelling** (17): `herodefs` 330, 331, 356,
  394, 395 and 357 (Loki `>= 50`, ours `42 + kNumTownTypes`), `spelldefs`
  294, 295 (Loki 32, ours 33), 333, 336, 342 (`col == 11/12/16`), 348
  (Loki `col == 24`, ours 25), `artifact` 258, 259 (Loki 22, ours 23), 282
  (Loki `*resource[20] == 'S'`, ours the class byte from column 21),
  `creaturetype` 371 (Loki `id < kNumCreatureAndSiegeWeaponTypes`), 372
  (Loki 23, ours 24).
- **No native text** (5, guesses): `spelldefs` 356 (`column ==
  SPELL_TRAITS_COLUMN_DESCRIPTION`: Loki checks only four columns),
  `hero::GiveSS` 4660, `hero::GetHeroSpellBonus` 6379 and 6380, and
  `TCSLock`'s constructor (`mousemgr` 100). Their comments cite only
  Dreamcast line gaps (GiveSS 4628..4631, GetHeroSpellBonus 6432..6435,
  TCSLock 292..293), and TCSLock's says the assert is what keeps the
  constructor a call, a cost claim no native text supports.

Loki's two `GetBaseCreature` assertions belong to the
[earlier seven-entry table](removed-helpers.md#seven-entry-dwelling-table).
The later popup indexes each fourteen-entry row directly.

## Types the /Od bodies show (lane FV, 2026-12-12)

`/Od` code keeps what `/O2` folds away: a `char` is read with `movsx`, an
`unsigned char` or `bool` with `xor reg, reg / mov reg8`, a one-byte
parameter with `mov al, [ebp+N]`, an int-to-bool conversion with
`neg / sbb / neg`, and `ret N` counts the arguments. It cannot show
`const`, `int` against `long`, an enum against `int`, braces or release
checks. Three scratch sweeps over every paired, non-equal body (block-wise
instruction alignment of ours against the /Od one; access width and
extension per memory operand, `ret` immediates and parameter slots,
conversion triples) list the type differences; a row that is 100 in the
ledger has agreed on all of these already.

**Decorated labels record our declarations.** The names printed by
`odbuild show` and the ledger's `fn` column come from the reconstruction.
The unoptimized instructions in `game::NewMap` do not establish `const`
for either string. Separate evidence comes from the order of the Chinese
incremental jumps. With `type_game_type` as the fourth argument, two
`const char*` parameters give bucket 6937 at 0x544c30. The same enum
also fits `game::start_map` at 0x543ff0, the saved header's getter at
0x676850 and the lobby's install level conversion at 0x6768b0. Each
bucket is a constraint. Collisions remain possible.

#### Map products and installations

The two conversions in the selection window link the save format, the
map loader and the lobby. Column three gives a bucket for the declaration
in the current source, using the Chinese build's calling convention.

| Chinese address | Declaration or operation | Bucket |
| --- | --- | --- |
| 0x676850 | `type_game_type t_save_game_header::get_game_type() const` | 1448 |
| 0x544c30 | `NewMap(const char*, const char*, THeroID*, type_game_type)` | 6937 |
| 0x543ff0 | `start_map(TAbstractFile&, THeroID*, t_scenario*, type_game_type)` | 3386 |
| 0x547be0 | `load_map(TAbstractFile&)` | 2687 |
| 0x5c5200 | `initialize_new_game(int, int, NewSMapHeader*, TAbstractFile*)` | 805 |
| 0x676870 | `t_install_level get_map_version_install_level(int)` | 1470 |
| 0x6768b0 | `t_install_level get_game_type_install_level(type_game_type)` | 755 |
| 0x674750 | `CNetPlayerInfo(char*, unsigned long, t_install_level)` | 5459 |
| 0x686fa0 | `t_install_level TSingleSelectionWindow::calc_max_common_install_level() const` | 7047 |
| 0x58a6e0 | `detect_current_install_level(const char*)` | 2947 |

The maximum common level follows directly from an intersection of masks
and a descending search. Its exact spelling is inferred. The detector
also fits a mutable string. At 0x58a6b0 the constructor taking a const
reference to `std::bitset<4>` admits both `t_install_level_traits`
and `t_install_level_info`. The current name follows the two resource
traits. The reference and feature table names remain descriptive.

| Release | Binding code | Initial level and address | Binding and mask table |
| --- | --- | --- | --- |
| German RoE 1.3 | 0x4eae90 | 0 at 0x66b260 | 0x66b24c, 0x66b250 |
| English AB 2.1 | 0x4eae40 | 1 at 0x67c48c | 0x69611c, 0x696120 |
| Chinese SoD 3.1 | 0x58a5f9 | 2 at 0x80ecdc | 0x826a90, 0x826a94 |
| Complete | 0x4eccf0 | 3 at 0x67f554 | 0x69923c, 0x699240 |

The Chinese probe can set the backing value to 3 at 0x58a7b8.
The map and save conversions yield only levels 0 through 2. The lobby
advertises all four, including 3 for a full installation. The two
map header readers in the lobby use `game::SavedGameVersion`.
They pass 28 at 0x566d45 and 0x566ea6 in AB 2.0, then 42 at 0x669b7c
and 0x669e4c in Chinese SoD and 0x5778b2 and 0x577a16 in Complete.

Applied (retail unchanged, every unit reading the headers rebuilt):

| What | Was (source of the type) | /Od SoD 3.1 |
|---|---|---|
| `VictoryConditionStruct::AllowNormalVictory`, `AppliesToComputer` | `char` (Dreamcast CodeView, its 36-byte record) | zero-extended in ten bodies, `Type` beside them sign-extended: `bool` |
| `HeroExtra`'s five `bCustom...` flags | `char` (Dreamcast CodeView) | zero-extended in `hero::initialize_hero` (0x56c9e0): `bool` |
| `HeroExtra::m_primarySkills` | `signed char` (unevidenced) | zero-extended there: `unsigned char` |
| `town::ManaVortexFull` | `unsigned char` (Dreamcast 0x20) | `town::load` stores `(char_buffer & 1) != 0`: `bool` |
| `widget::on_sleep`, `button::on_sleep` | `int` (retail's `ret 4`) | one-byte flag (0x4a09a0): `bool` |
| `CSpriteFrame::DrawAdvObjWithFlagScaled50`, `DrawTileScaled50` | `skip = count & 1` | `(count & 1) != 0`, five sites; both bodies now equal |

Parked (proven, but four exact functions hold their handle windows on the
present count): `border::initialize`, `textWidget::initialize` and
`iconWidget::initialize` have no `focusable` parameter in SoD 3.1 (`ret
0x18`, `0x28`, `0x2c`; Dreamcast's older signatures end in it, and
`iconWidget` stores `flipped` as it comes). Each prototype loses one
handle: `army::do_attack` 99.96, `advManager::monsters_sell_out` 99.95,
`game::TransmitSaveGame` 99.98 and `TCampaignBrief`'s constructor 99.82.

Confirmed where ours already departs from Dreamcast (100 at /Od):
`get_alignment_count` and the `pick_*_alignment` family take an `int` mask,
`hero::GetManaCost`, `GetSpellSchoolLevel` and `get_spell_level` an `int`
terrain, `CMCDeadHero`/`CMCTeleportHero`/`CMCRecruitHero` an `int` id,
`ExtraInfoUnion::GetSkeletonArtifact` returns `int`,
`combatManager::SpellCastWorks` takes a `long` creature spell; and where
it follows other native evidence: `game::record_hide_hero(hero*, char,
bool)` (HD), `town::get_generator_bonus` returning `long`,
`TSubWindow::Draw(bool, ...)`, `heroWindow::Sleep(bool)`.

Leads not applied (statement forms and local types; retail-exact functions,
each needs its own VC6 pass):

- `CNetPlayerInfo(char*, unsigned long)` has a third argument in SoD
  (`ret 0xc`, unread by the body; `SetupLoadGameMode` passes the remote
  version through it).
- locals: `read_quest_definition` (`int questType`, declared behind `quest`),
  `town::load` (`int nameLength`; `count = heroArmy.load(...)`),
  `TSeerHut::read` (`char`
  reward bytes cast to unsigned), `NewSMapHeader::Load` (a `char` compared
  with -1), `hero::hero` (`fill_n` of an int zero; an unsigned count for the
  two artifact fills), `TCampaignWindow`'s constructor (a one-byte fill
  value), `TGzDeflateBuf::_putLong` (`x & 0xff`).
- bit tests written as masks where ours reads a bit field:
  `type_record_show_hero`'s constructor (`flags & 0x40000`),
  `type_record_hide_hero::load` (`& 0x40`), `THillFortWindow::HandleClick`
  (`& 0x200`).
- `button::initialize` stores the highlighted frame ahead of the normal
  one in SoD; ours follows the Mac body.

### File-static helpers behind their first caller (ai_player, 2026-12-13)

SoD emits `find_all_destinations` (0x45f130), `mark_destinations`
(0x45f6e0), `check_holy_grail` (0x45fcb0), `mark_strategic_map`
(0x45ff60), `net_value_of_location` (0x460850) and `unblock_lith`
(0x460c90) behind `AI_choose_destination` (0x45e9e0). That is the
[needed-and-lowest-offset rule](../vc6/emission-order.md) applied to
statics defined in Dreamcast line order (3044, 3164, 3225, 3390, 3498,
3573) ahead of their caller at 3645: the first one needed comes out
first and each later one in definition order. With the definitions in
that order both unpaired bodies pair and Complete's order is unchanged.

A converting constructor's temporary for a `const T&` parameter is built
ahead of the argument pushes at /Od (`AI_get_value_of_artifact(
eArtifactHolyGrail, owner)` at 0x45fcb0); the explicit `T(x)` spelling is
built in argument order, after the later arguments are pushed.

## Map, events and path finding (lane P3, 2026-12-14)

Shapes the /Od bodies of `events`, `victorylossconditions`, `findpath`,
`path`, `search` and the loaders decided, each exact at /ZI and in Complete:

- **A `const int` with a constant initializer** keeps its frame slot and
  its store, while every use is the folded constant (`exchange_spells`'
  `maxIcons = 7`, 0x51bcff). A slot written once and never read beside an
  immediate operand is such a constant, not a dead local.
- **One counter for every loop.** Most of these bodies declare one `i`
  (or `hex`) at function scope and reuse it across loops, and reuse a
  pointer local for a second object (`enter_town`'s town, `mark_teleport`'s
  hex counter). Two slots mean two declarations; VC6 /Od never shares a slot
  between sibling scopes.
- **`if (!human_player) { ...; break; }`** in a switch arm jumps straight to
  the switch end where an if/else jumps over the else arm first
  (`DispatchEvent`'s black market, university and war machine arms); a
  trailing `continue` likewise replaces an else chain in the generator loops.
- **The victory checks return the member** they have just set
  (`GameWon = true; return GameWon;`) and test the condition type, the
  player and the team in separate early returns.
- **Block scope decides a pointer's home in Complete.** `FindCombatPath`'s
  `path_cell` declared in its block takes a dead parameter's stack home at
  /O2 (0x4b3400); the same local at function scope gets a frame slot
  (99.92%). /Od cannot tell the two apart.
- **Names from the jump table.** The guard record is `type_quest_guard` with
  snake-case members (do_event, get_quest, get_log_text, get_rollover_text,
  get_right_click_text, has_log_text, has_quest); `t_complex_net_message`'s
  virtual `write` is not const (CCombatInitMsg 2579, both singleselection
  messages 3896 and 6733); the header accessor at 0x52a0c0 fits
  `get_header() const` (6616).

## Inventions audit against the jump table (lane P12, 2026-12-14)

`homm3 odbuild ilt --fit [UNIT ...]` checks every paired body's current
decorated name against the bounds of its incremental jumps (after
`odbuild layout`). On the audit tip 7,677 names fit and 2,485 miss; after the respellings
below 7,708 and 2,454. A miss
marks a spelling to review: the class or member name, a parameter or the
return type. File-local bodies have no jump and are not checked. The misses
concentrate in rmg (740), customcampaign (290), singleselectionwindow
(151), campaignbrief (133), resourcemanager (129), game (124) and seerhut
(117); most are STL instances over a provisional type.

The bounds also decide types that `/Od` code cannot show. The jump to the
first `AI_value_of_event` overload (0x5e90e0) fits only a `long` result,
as Dreamcast types it. The army's spell queue is `deque<SpellID>`: its 22
deque members in ai_tactical (0x477670..0x4783a0) and the allocator's
deallocate and `_Charalloc` (0x477c50, 0x4784f0) fit only with the enum
element. The three overrides of the complex net message's `write` are
non-const virtuals.

An object body the SoD image does not have is usually an invented helper.
`zlibBytes` (gzinflatebuf) and `game::getGameVersion` have no SoD body;
the callers cast or read the field themselves. A misplaced pairing of such
a body can take another object's body: `zlibBytes` paired by order onto
one of global's startup bodies (0x568200), which unpaired global's 13
registrations and dpnetwin's locale guard. A Mac-only helper can look
the same: the opaque blit (Mac 0x20ca9c) has no Windows body, and SoD's
`RobAppBlit` calls `DDBlit` itself.

Respelling a miss mechanically (member name style, `get` prefix, member
and pointer constness) finds names that fit narrow windows. Nine quest
types agree on `do_progress_dialog(const hero*)` and `do_proposal_dialog`;
the seer hut's texts are `get_rollover_text`, `get_right_click_text` and
`get_log_text() const`, the quest guard's spellings. Single members with
one- to three-bucket windows: `check_obstacle_attacks`,
`is_computer_action(const army*) const`, `GetNextChainLightningTarget(const
army*, int)`, `IsShown`, `DoEventBorderGate`, `SmackManager::PlaySmacker`,
`set_text`, `SaveSeerList`/`LoadSeerList`; and the resource virtual
`Dispose` (resource and CSprite both fit, beside the free
`Dispose(resource*)`). The quest types' other virtuals (questType,
isSatisfied, the requirement and description texts, load, loadFromMap,
setDefaultText) fit none of nine million one- to four-word snake_case
names across five classes at once. A single fit among some fifty
variants in a wide window can be chance (about one in fifty for fifty
variants against a three-bucket window); the remaining leads are in the lane
report.

`combatManager::AICheckRetreat` now divides directly with both float
casts parenthesized. That matches SoD 0x448300 and preserves Complete's
fight-value multiply at the normal compiler phase.

## The widget library, UI windows and resource code (era review R3, 2026-12-14)

The era review read every function of the widget and window units, the UI
dialogs and the sprite, bitmap, font and resource code. Where a body was
exact in Complete and not at `/Od`, the `/Od` form was written and
Complete kept its bytes, so the old form had been shaped to the optimizer:

- `slider::Main` (0x68d6b0): one named local (`isDisabled`), the widget
  arm first, the key arm with its own active/drawn/dimmed tests, a `while`
  over the two button-up messages, the 40-pixel snap tests spelled out
  twice, and a forward `goto` from the left-button-up arm to the
  `widget::Main` call (the stub at 0x68ddab behind the return). The old
  body had a timer local, a `handled` flag, `for (;;)` with two breaks and
  two `distance` locals.
- `TDialogBox::Setup` (0x500230) declares two counters first and reuses
  them in all five loops; the strips are guarded by `moreWidth > 0` and
  `moreHeight > 0` alone. `CTextDialog::CalcDimensions` (0x501130) forms
  the height as one product and adds 40 to the rounded width in its own
  statement. `TSubWindow::RestoreBackground` (0x6aae80) returns early.
- `heroWindowManager::FadeBlit` (0x731670) has `FizzleForwardX`'s form.
  Its red channel uses `red_mask` (0x8217e4) and its blue `blue_mask`
  (0x8217e0): the scores mask data relocations, so the swapped names of
  the Dreamcast-derived body scored 100.
- `font`'s measuring and drawing functions declare their locals where
  they are first used; `DrawBoundedString`'s loop head carries all three
  conditions. The remaining `/Od` differences in font.cpp are the Chinese
  double-byte hunks.
- A `break` that ends the last case of a switch emits no jump when the
  switch's end follows it, so `/Od` cannot tell it from a missing one
  (`slider::Main`'s two inner switches: both spellings are identical).
- An include can be the only source of a body: `border.obj` and
  `subwindow.obj` end in the guarded initializer pair of the library's
  stream headers (0x4973a0, 0x4973c0). With no such include our objects
  lose both bodies; `<string>` restores them (border.cpp had `<bitset>`).
- `heroWindow::RestoreBackground`'s release check is gone: the entry guard
  spelled `background == NULL` keeps `heroWindow::Close`'s call.
- `heroWindowManager::UpdateScreen()` is the default arguments of the
  four-argument body: every SoD caller pushes 600, 800, 0, 0 itself
  (0x41e6b7) and no forwarding body exists.

Names the incremental jump table fits (not yet applied; patches in
lane-notes/r3-era): the resource size virtual is `virtual int
get_memory_usage() const` (all twelve overrides fit only
`?get_memory_usage@<class>@@UBEHXZ`: Bitmap16Bit 597 in 597..599 ...
TTextResource 3922 in 3920..3922); `CSprite::CSprite()` and
`CSpriteFrame::CSpriteFrame()` are private (1869 in 1869..1873, 6555 in
6553..6557); Bitmap816's data constructor and `import` take `const
TPalette16&` and `SetPalette` takes `const TPalette24&` (2736 in
2736..2737, 2069 in 2064..2070, 6246 in 6246..6247; Loki mangles the
same); SmackManager's helpers follow BinkManager's Dreamcast names
(`OpenSmacker` 0x691020, `PlaySmacker` 0x691740, `DrawCurrentSmackFrame`
0x6913c0, `RestartSmack` 0x691410, `SetSmackFrame(int)` 0x6917b0, the
global `GetSmackFilePtr` 0x690b60). In resourcemanager the Dreamcast
names `TCacheMapKey`, `AddToCache`, `GetFromCache` and
`ReadFromBitmapResource` miss their jumps (`ReadFromResource` fits
0x644500); the game's anonymous-namespace scope for ResourceManager.cpp
is not recovered.

## Precompiled bodies as a ruler (lane P16, 2026-12-14)
A unit compiled against a precompiled header emits each header body that
was already needed when the source's own stream reaches the body's
offset. In SoD's `/Od` objects every used inline body exists, so each
such body stands between two source functions and bounds its own place
in the header stream from both sides; bodies released in one gap come out
in definition order. `tomo.py` (lane notes, `p16-pch`) prints the bounds
from our object's offsets. [Header boundaries](header-boundaries.md)
gives the order of the generator's geometry types, map and cell
operations. The cell getters appear before the setters, and both
maps have the height before the width. The river and road constructors
at 0x649970 and 0x64a470 are ordinary definitions in their own
sources. Reading `lineplacement.h` before the standard library puts
all 44 river, 43 road and 47 walker contributions at the native
addresses. The object placer has all 79 positions. The generator
reads `mapcell.h` after `rmg.h`. Its template and placement interfaces
are shared with the optimized game. The two unresolved differences
in the generator's callers are in the [version notes](../versions/sod-3.1-chs.md).

### Game and library header boundaries

Three SoD units bound the precompiled portion of the game sources.
The same definitions and VC6 automatic precompilation (`/YX`) keep
Complete's compared functions exact in all three. The observations
constrain the prefix but leave the exact original headers open.

| Unit | First-use emission without precompilation | Native SoD placement | Current reconstruction |
| --- | --- | --- | --- |
| `cspriteframe` | The two RLE initializers emit `numeric_limits<unsigned char>::max` at 0x4d9f30. | 0x4deb40, just before `DrawAdvObjShadowImpl` | Keep the game prefix supported by Complete's [static numbering](../vc6/runtime-link.md). End automatic precompilation after the standard headers. Reading csprite.h in the source restores all 41 addresses. |
| `dxplay` | `CreateSession` brings in GUID inequality and equality at 0x50a100 and 0x50a130. | Equality then inequality at 0x50f700 and 0x50f730 | Dreamcast records `objbase.h` before `dxplay.h`. End the precompiled section between them so the GUID comparisons are deferred and CDPlay members can follow their callers. Reading `<limits>` and `<vector>` before `objbase.h` places both comparisons after the address-element destructor. This prefix also preserves all 41 `cspriteframe` positions. The exact headers remain inferred. |
| `resourcemanager` | `hex` and `ios_base::setf` at 0x63fd70 and 0x63fda0 | 0x643660 and 0x643690, after `report_missing_sound_resource` | Keep the streams and graphics headers in the precompiled section, with the archive declarations outside so the archive initializers come first. Defining the two-argument sample reporter inline before its caller recovers both placements. Both editors keep their existing `/YX` profile. |

The first two sprite frame initializers use the same unsigned byte
maximum. Including the sprite declarations in the precompiled portion
put that function after `DrawTile` at 0x4e0960. With those declarations
in the source it follows `DrawAdvObjWithFlagAlpha`, just before
`DrawAdvObjShadowImpl`. No changes to the common game prefix are
needed. The first local static guard is still `$S38` for the game
and `$S15` for the editors. These constraints locate the boundary
between groups of headers. They do not prove an original pragma.

The Dreamcast class record declares `resource::GetReferenceCount`
without a body location. SoD puts its body at 0x644720 between
`ResourceManager::Report` at 0x644620 and `resource::Dispose` at
0x644740. Only the unused report calls it. Keeping the inline
definition there preserves Complete's expansion and also recovers
the string reader in ObjectType. The resource manager reads the
generic resource before the font and bitmaps, keeping the sprite
format setter behind `underflow`. These placements keep
Dreamcast's palette, 24-bit bitmap, 16-bit bitmap and sprite order, and
SoD now emits the bitmap widths after the sprite disposal at 0x644aa0
and the stream insertion at 0x644ba0. The sprite frame getter falls
between `pbackfail` and `underflow` at 0x6457b0.

The resource manager reads `resrce.h` directly, followed by the string,
platform and palette headers before the container and stream headers.
The sprite frame and DEF records precede the sprite class. The archive
and ownership helpers follow the precompiled group. This inferred order
puts the palette setter at 0x644530 before `Expunge` at 0x644570 and
keeps `underflow` at 0x6457f0 before the sprite setter at 0x645920.
The stock SoD link places all 231 contributions at their original
addresses. In Complete, the 199 bodies and relocation targets are
unchanged. The `ios_base` constructor and `TAbstractFile` deleting
destructor move within the object. Earlier copies come from ObjectType
and CustomCampaign respectively. Both editors previously placed `setf`
one function early, before `loadSpreadsheet`. The current order has
only been checked in the game.

## Jump-table names, lane P18 (2026-12-14)

**The refcounted resource pointer is `t_resource_ptr<T>`.** Its constructor,
copy constructor and destructor carry only the class name, so they test it
without guessing members: among 360 million generated class names only
`t_resource_ptr` fits both destructors and both copy constructors (CSprite
and sample), and then every other jump of the class fits too. The accessors
come in const pairs: `operator T*()` (0x487760, 0x487840) and
`operator const T*() const` (0x509ad0, emitted in drawing.obj for the
tower), `T* operator->()` (0x487780, 0x487860) and
`const T* operator->() const` (0x4877a0). The earlier reading of two equal
`operator CSprite*() const` bodies was the const pair.

**The campaign records are `t_campaign_state`, `t_campaign_header`,
`t_scenario`, `t_scenario_state` and `t_campaign_movie`** (era lane R2
read them; lane P18 applied them). Each class name fits its constructor
and destructor jumps, which carry nothing else, and the members then fit
with their own names: the start bonuses' `bonus_is_bitmap`,
`get_bonus_image_name`, `get_bonus_frame` and `get_right_click_text` fit
all seven leaf jumps each, `give_bonus` and `update(TTownType)` the
others; the options' `setup_map(t_scenario&)`, `update(NewSMapHeader&)`,
`get_hero_pool_id(const t_scenario&, int)` and `get_start_hero` returning
`THeroID`. The `void*` parameters that stood in for the campaign and its
header are typed references. The jump bound is weak on a name's last few
characters (a late one-byte change moves the hash by a few buckets), so
both `const` and non-`const` fit for some getters; those keep the
qualifier the callers need.

**Three generator records keep their STL names.** A provisional element
type is tested by every vector, list and allocator member over it: those
names are fixed apart from the type. `TRmgObjectPropertiesRef` is
`type_object_type_link` (26 of 26 jumps fit), `TRmgObjectPlacementRule`
`type_obstacle_weight` (44 of 44) and `TRmgZoneConnection`
`type_zone_connection` (23 of 23), all structs, the style of the editor's
RTTI names (`type_random_map_generator`, `type_treasure_def`). The same
search over one- to three-word names found nothing for the zone, map item,
point, map position, half edge, vector, template, template zone, noise
region or packed terrain cell.

The joint probability of several fits is not the product of the window
fractions when the varying part is a prefix: the 32-bit state after the
prefix decides every suffix, and the hash mixes weakly, so unrelated
prefixes reach states that fit the same windows (`uiViconPanorama` fits
all nine quest leaves' slot 14 alongside the natural `update`). A natural
name among such hits is still strong evidence; the junk rate measures the
chance (about 4e-8 per candidate for nine three- to eight-bucket
windows).

**Resource interface names from era lane R3.** The resource size virtual
is `virtual int get_memory_usage() const` (all twelve overrides' jumps fit;
`getSize` fits none); Bitmap816's constructor and `import` take
`const TPalette16&` and `SetPalette` takes `const TPalette24&` (the jumps
and Loki's mangled names agree); `CSprite()` and `CSpriteFrame()` are
private (`AAE` fits, public and protected do not). The quest leaves'
slot 14 is `update()`; Smacker's helpers are `SmackManager::OpenSmacker`,
`DrawCurrentSmackFrame`, `RestartSmack`, `SetSmackFrame(int)` and the
global `GetSmackFilePtr`.

**Anonymous namespaces carry SoD's own scope.** At P18, 108 missed
jumps involved a name containing `?%`. Chinese SoD compiled the game
from `D:\Source_Code\Game\`. Its RTTI preserves the source path and
number for ForceFeedback.cpp. CreatureType.cpp, HeroDefs.cpp and
SpellDefs.cpp each have four jumps whose hash intervals agree on a
single compile second for that path during the rebuild. Those four seconds and
the paths in the error messages (Remote.cpp and WINGRAPH.CPP) were
the first anchors. See
[the recovered paths](../../config/od_compile_paths.tsv) and
[VC6 scope numbering](../vc6/anonymous-namespace-names.md).

The case split comes from the precompiled header. The ordinary
`/ZI /Yu` compiles preserve the path and the `/ZI /YX` compiles fold
it after seeding. [The compiler evidence](../vc6/anonymous-namespace-names.md#which-source-path-survives-zi)
also explains why all ten recovered seconds follow project order.

**File adapters.** The private `TStreamBufFile` in CustomCampaign.cpp
uses its own anonymous namespace, just as MapDoc.cpp does in the editor.
The constructor (0x4f1e50), destructor (0x4f1f90), read (0x4ec4b0)
and write (0x4ec4f0) fit together at 05:46:43 UTC. For the ResourceManager
adapters the two constructors and destructors give 05:49:52 UTC.
Their four virtuals (0x63ee60–0x63ef00), the campaign pair, `TGzFile`
(0x569a10 and 0x569a40) and `t_net_file` (0x5c47d0 and 0x5c4850)
all fit `unsigned int` for both return value and byte count. Only this
pair of types fits all ten with the same three-slot interface. VC6
would decorate a `size_t` typedef the same way. The ABI is shared by
both games and both editors. The separate `LODFile::read` at 0x59fad0
still fits its signed signature.

In Complete, `game::Load` (0x4bcda0) now agrees on all 139 basic
blocks with direct calls through `infile->read` in `load_vector`.
`game::Save` (0x4be3f0) compares the four bool save results to
`false` and drops the four provisional release checks. Neither
spelling changes SoD's instructions. The two versions share both
bodies. In ResourceManager, the header order described above keeps
`hex` and `setf` at 0x643660 and 0x643690 after `report_missing_sound_resource`
and places the inline palette setter immediately before `Expunge`.

**LinePlacement.cpp.** With the case-folded path at 05:48:14 UTC,
`recalcLineShape` and `eraseLines` give two independent anchors. The
neighbour query at 0x59ca50 writes through a reference to eight bools
(`AAY07_N`), and the shape selection at 0x59cc40 reads them through a
const array reference (`AAY07$$CB_N`). Both arrays in the callers are
exactly `kNumDirs` long. The pointer signatures missed both jumps.

Open jump misses after lane P18 (1,906 of 10,162, from 2,428 at its
start), by blocker: map generator names with no native record (738: rmg
628, rmg_terrain 49, rmg_voronoi 46); STL and records over a type whose name is still open
(332: `CMapHeaderData::type_map_hero_info` maps and the resource cache map
key, `game::MonsterIdentifier`, `CampaignScenarioPreview`,
`overview_item_record`); campaign members (102, e.g. the crossover hero
helpers); anonymous namespaces (108); quest
virtuals other than the dialogs and `update` (98); other units (528, game
61, singleselectionwindow 46, hero 45).

## Complete state dips from SoD forms

Native-proven forms land even when the compiler state they create moves a
Complete function whose own source did not change (the user's decision,
2026-12-14). Each row is open state work: find the natural source that gives
the function back its state. Lanes append rows.

| Complete function | CUR | Cause | Notes |
| --- | ---: | --- | --- |
| `TCampaignBrief::TCampaignBrief(bool, bool)` | 99.82% | `TCheatCode::encode` calls `min` (8254bef0d); `hero::set_identify_level` in hero.h | Needs a uniform +4 handles from the top of the unit in the encode lane's best probe (lane-notes/k-encode). |
| `army::do_attack(army*, int)` | 99.96% | `TCheatCode::encode` calls `min` (8254bef0d) | Exact windows -4..+8, +11..+34, +36..+41, +43..+51 handles. |
| `game::TransmitSaveGame` | 99.98% | `hero::set_identify_level` held back alone (a99f3be39); with it restored, the merged round-2/3 headers | Exact again after the 12-17 takeover; back at 99.98% when the two jump-table name lanes were merged on 12-17 (each lane alone left it exact). The same period moves it, `CEnterNameEdit::OnKillFocus` and `type_sacrifice_window::create_artifact_widgets` in turn as the three palette copy members take their proven reference forms (palette.cpp). |
| `type_random_map_generator::writeMapHeader` | 99.99% | merged round-2/3 headers; its own SoD writer calls were exact at the map generator lane's tip | Exact windows +6..+37 and +41..+54 handles before `akArtifactTraits`. |
| `advManager::DoCombat` (0x4ad470) | 99.62% | includes.h's wrappers call the library's `_cpp_max`/`_cpp_min`, `max(double)` moves from army.cpp to includes.h, `homm3_minmax.h` goes (lane P2, min/max commit) | The same commit gives `army::do_attack` and `game::TransmitSaveGame` back their 100%. |
| `initialize_game_data` (0x4eb730) | 96.06% | abstractfile.h: one `readValue`/`writeValue` per type, `writeValue` returns bool (lane P2, abstractfile commit) | Its own source is unchanged. |
| `AI_enter_town` (0x5253d0) | 99.97% | same commit | |
| `combatManager::GetCommand` (0x476490) | 99.95% | same commit | |
| `CEnterNameEdit::OnKillFocus` (0x57cee0) | 99.87% | same commit | The same commit gives `advManager::DoCombat` and `type_random_map_generator::writeMapHeader` back their 100%. |
| `TCampaignBrief::message_handler` | 95.08% | `GameTime::NextFrameTime` selects with a conditional expression (lane P2, df0033761) | The old note priced the expanded body at 38, under the 41..61 its OK arm's map header needs. |
| `t_abstract_random_generator::scoreObjectPlacement` | 91.81% (map editor 80.79%) | `getMapItem(TRmgMapPosition)` in SoD's form (lane P2, 1b337bf68) | The other rows of that commit: `fillZoneArea` 97.53, `floodWaterZoneDistances` 94.22, `createRiverToJoin` 94.85, map editor `placeMineSite` 99.18; the getter's own two bodies stay exact. |
| `type_random_map_generator::createShipyardConnection` | 97.61% | `isConnectionVisited` compares explicitly (lane P2, 1b337bf68) | The expanded getRmgGuardValue takes other registers; inline decisions unchanged. |
| `CEnterNameEdit::OnKeyPress` | 99.89% | lane P2 header batch (getters, IsAsleep, SetPalette, facades, GetInfoFlag) | `type_random_map_generator::writeMapHeader` is back at 99.99 with the same batch; `TCampaignBrief::TCampaignBrief`, `advManager::DoCombat`, `AI_enter_town` and `combatManager::GetCommand` are exact again. |
| campaign editor `TCampaign::_TImpl::importText`, `TScenarioPropsSheet::TScenarioPropsSheet` | 99.99%, 99.98% | same batch | |
| `army::do_attack`, `combatManager::GetCommand`, `AI_enter_town`, `CEnterNameEdit::OnKeyPress` | 99.96%, 99.95%, 99.97%, 99.89% | the generator point and placement interfaces, quest text selectors and header boundaries taken over from Codex (a3706a0b4, 2026-12-17) | All four were exact at c8541d697. The same commit brings `initialize_game_data` from 58.91% to 92.75% and `CEnterNameEdit::OnKillFocus` from 99.87% to 100%. |
| `SCampaign::load` (0x48a310) | 99.02% | `convertLegacyCampaignHero`, which VC6 expands into it, reuses one index for its backpack, spell and primary-skill loops as SoD 0x4f63e0 does (lane P5) | `vc6 states --knob inline,rotate,color,priority`: every inline decision retail's; no single rotation, colouring or priority state reproduces retail. |
| `initialize_game_data` (0x4eb730) | 58.91% | `create_included_mask` in SoD 0x588270’s form, with a counted clear and the common list passed directly (lane P6) | The inline probe required 7 to 24 extra cost units in this helper. The [building ID loop](../cleanup/levers.md#building-inclusion-rows-2026-12-18) takes the cost from 67 to 74, restoring four expanded rows and five calls. |
| `game::GetRandomMonster` (0x4c92c0) | 95.93% | `bitset_iterator`'s `operator+` in SoD 0x563260's form: the iterator by const reference, copied and advanced through a member `operator+=` (0x565e70) (lane P6) | `vc6 states --knob inline`: root cost 623..642 where the body gives 609, or an `operator+` of cost 40 or less where this one costs 53; one `bitset::operator[]` stays a call. `type_random_map_generator::writeMapHeader` goes from 99.99 to 99.85 with it. |
| `TTerrainPlacementOp::_TImpl::getTransitions` (0x5b68a0) | 87.59% | `getTransType` tests both rules in place, as SoD 0x6bbda0 and Loki do (lane P7) | Inline budget: getTransType costs 74, so all eight calls expand; retail calls the eighth, which needs 84..100. getTransitions' own SoD form is byte-neutral. Exact (lane R): Loki's two terrain asserts at the top of getTransType (TerrainPlacement.cpp:900-901) cost two tuples each; compiled out in release, they bring it to 84. |
| `TTerrainPlacementOp::changeTerrain` (0x5b7520) | 81.30% | `_TImpl::changeTerrain` returns nothing, as SoD 0x6bccc0 and Mac 0x255ea4 show (lane P7) | Inline budget: the body costs 43, so finish gets 957 units and the set's tagged `_Distance` expands where retail calls it; 53 and up restores the call. The removed return of the old terrain (cost 54) had no native support. |
| `type_quest_creature_def::generate` (game) | 99.73% | rmg.h loses the unused `TRmgMapPosition::operator-=` (no SoD or Mac body; only the hotfix build's `getEntrance` used it) (lane P7) | The same edit gives `writeMapHeader` back its 100%. |
| `type_quest_creature_def::generate` (game) | 100% again | the generator's geometry ahead of `terrain.h` (lane P16, 4fa9ec79b) | `writeMapHeader` stays at 99.86. |
| `type_triangle_map::type_triangle_map` (game 0x5fd010) | 83.35% | `TRmgHalfEdge::splice` reads both successors as fields, as SoD 0x725800 does (lane P7) | The ctor expands the diagonal's `create_edge` call; the map editor stays exact. |
| `type_random_map_generator::fillZoneArea` | 100% again | lane P7's SoD forms of the generator passes (row above for 1b337bf68) | The neighbour rows as `item[-m_map.getWidth()]`/`item[m_map.getWidth()]`, as SoD 0x60d200 computes them, give the game back its bytes. |
| `TSingleSelectionWindow::HandleNetMsg` | 98.48% | SoD/Dreamcast/Mac forms of the helpers it expands: `CHostWaitDlg::Wait`'s while loop, `DeletePlayer` without the record local, `OnPlayerDroppedMsg` calling `remove_player`; then its own SoD form, the lost-session dialog repeated in the transfer case (0x67fbc0 is exact) (lane P4) | Inline budget: `OnPingMsg` is expanded where retail calls it. Root cost 1077..1081 gives 100 (now 1083, 1040 before its own change); branch sequences agree. A member-initializer constructor for `CHostWaitDlg` does not move it and costs the SoD constructor. Probe (era lane R3): declaring one of the three message-cast locals and assigning it afterwards does not move the root cost (still 98.48). Exact (lane R): `GetThisPlayer`'s early return braced, as Dreamcast's scopes show (7324/7326), costs two more tuples; VC6 then calls OnPingMsg. |
| `TSingleSelectionWindow::BeginNewGame` | 95.43%, then 100% | The timer uses two multiplies as in SoD 0x681020. | Resolved with the unsigned long minute table described above. |
| `TSpellbookWindow::WindowHandler` | 98.77% | `convertID2HelpID` returns through SoD's helpID local (lane P4); the handler itself is in SoD's full form (one-case switch, widget coordinate first; era lane R3) | English SoD 3.2's handler (0x59d340) has Complete's instructions, so this is not a version difference. `vc6 states`: handles +0..+63 and phase 0/1 give one assembly; inline decisions are retail's; the best single colouring (k=3 to esi) reaches 99.44, four together 99.36. Residue: the two `rollover = ""` assigns cross-jump one pair earlier in retail and the rollover widget sits in ESI. |
| `advManager::monsters_sell_out` | 99.95% | merge of lanes P4 and P10 (2026-12-14) | Was exact after lane P3; moved again with the merged headers. |
| `army::do_attack(army*, int)` | 99.96%, then 100% again | `CampaignScenarioPreview::isAvailable()`, a dead inferred accessor, leaves game.h (lane R1, e2f30f15d): one declaration fewer in every unit | Exact again once `game::GetTeam` takes its Dreamcast form (next row). `game::TransmitSaveGame` is exact again with the same game.h batch (keywords dropped, `GiveTimeEventReward` by reference). |
| `type_AI_player::buy_creatures` (0x42ba60) | 92.69% | `game::GetTeam` in Dreamcast's braced if/else form (game.h:865-873; both forms are one /Od body), which lets `advManager::DoEventShrine` be written as SoD 0x51f0d0 has it (lane R1) | The purchaser's vector `_Destroy` stays a call. The flagged braces in `buy_creatures` no longer change it (92.69% with and without) and are removed. philai's `MoveHero` stays exact. |
| `VictoryConditionStruct::CheckForArtifactWin` | 99.75% | same commit | |
| `type_random_map_generator::writeMapHeader` | 99.86% | not this lane's: measured the same with the base game.h (b6dfd80e9) | The rows above give 99.99 and 100; the merged tree has 99.86. |
| `type_AI_player::end_turn` | 77.00% | `town::HasBuilding` written unbraced as Dreamcast's line table shows (d351873ec, the user's decision 2026-12-14) | The braces only kept end_turn's inline decisions; SoD /Od is identical either way. `town::BuildBuilding`, 97.55% when measured alone, is exact on the merged tree. |
| `combatManager::ValidSpellTarget` (0x5a39c0) | 72.65% | `find_spell_target` declares its result without `= NULL`, as SoD 0x6a0e50 does; the flagged initializer goes (lane P9) | `vc6 states --knob inline`: find_spell_target costs 173 and is now expanded; retail needs 175 or more (+2..+48) at every site. English SoD 3.1 (0x5a4620) calls it out of line too, so the original body costs more for another reason. Exact (lane R): the hex test's body and both Sacrifice arms braced, as Dreamcast's scopes show (2607, 2615, 2617), bring find_spell_target to 179. |
| `combatManager::InitiateSpell` (0x59ec76) | 96.49%, then 95.96% | same; then (version audit, 2026-12-17) the mirror chance compared with `Random` directly, as SoD 0x69a89b does, without Complete's named local | expands find_spell_target. With the plain comparison this compile calls `Random` before the mirror chance, where English SoD 3.0, 3.1 and 3.2 and Complete call the chance first; reversed operands give 95.92%. With find_spell_target called (lane R) 99.46%. Recovered at 100% by including the random utility declarations before the combat classes, giving the mirror chance the higher VC6 operand rank. |
| `combatManager::CastSpell` | 97.59% | same; and the Death Ripple / Destroy Undead messages pass ComputeSpellDamage straight to sprintf as SoD does (lane P9) | expands find_spell_target. With find_spell_target out of line the old lane measured the straight call at 99.99% (register choice at MarkCreatureEffect, 0x5a13d3; no handle shift helped), so the stored `damage` was a fitted form. 99.99% with find_spell_target called (lane R). |
| `soundManager::SetMusicVolume` (0x5994b0) | 0.00% | `ConvertVolume` reads `gConfig.musicOn`/`soundOn` in place and multiplies `iVolumeValue * (setting + 1)`, as SoD 0x692040 does; the const-reference locals go (lane P9) | `vc6 states --knob inline`: ConvertVolume costs 170 and is now expanded; retail calls it, which needs 175 or more (+5..+48) at every site. find_spell_target's wall is the same (173 against 175): both native bodies are a few units cheaper than the original's. |
| `soundManager::ModifySample` | 57.31% | same | expands ConvertVolume |
| `soundManager::MemorySample` | 81.09% | same | expands ConvertVolume |
| `ProcessStopAndPlayMP3` (0x59a840) | 83.84% | same | expands ConvertVolume |
| `advManager::VWDrawRiver` (0x5f9220) | 97.92% | `VWClipScaleToScreenBuffer` keeps every edge sum in one scratch int and adds the row offset to GetMap in one expression, as SoD 0x7201c0 does (lane P9) | its expansion of the clip-scale helper; lane h-gfx measured the two forms separately (scratch int: VWDrawAdvObjShadow 86.41% at the time; single expression: VWDrawRiver 98.08%, VWDrawRoad 99.54%). |
| `advManager::VWDrawRoad` (0x5f95b0) | 97.99% | same, and VWDrawRoad reads giViewWorldScale for each coordinate as SoD 0x720da0 does (the fitted const reference goes) | with the old helper the reference was what kept the row product's registers (99.54% without it). |
| `type_sacrifice_window::backpack_click` (0x5636c0) | 89.03% | `update_all_slots` declares `slot` ahead of `slotCount` as SoD 3.1 /Od 0x64f090 (and Dreamcast's line table) show (lane P8, 5f5f4ee0b) | Inline trace: the cheaper callee (cb 65) now fits the 69 left for `put_down_artifact`'s nested call, so both `update_all_slots` sites expand where retail keeps the second call; retail's callee or the earlier expansions cost at least 5 more. `backpack_click`'s own SoD form (returns after the empty check and after `ViewArtifact`) is exact in Complete with the old callee. |
| `hero::GetLuck` (0x4e36c0), `hero::get_morale_description` (0x4dc320) | 94.23%, 92.02% | `hero::IsWieldingArtifact` reads `equipped[]` as SoD 3.1 /Od 0x56d4e0 does (lane P8) | The cheaper callee changes both callers' inline expansions; IsWieldingArtifact itself stays exact. |
| `TCampaignBrief::ScenarioStruct::placeCrossoverHeroes` (0x487290) | 98.52% | `SCampaign::addCrossoverHeroPool` instantiates `vector<hero>` at the end of `SCampaign` (lane P19) | Its expanded `vector<hero>::operator=` calls `size` and `capacity` in the other order and compares the other way round. The same edit gives `game::TransmitSaveGame`, `advManager::monsters_sell_out` and `searchArray::FindCombatPath` back their 100%. |
| `CEnterNameEdit::OnKillFocus` (0x57cee0) | 99.87% | same | Two saved registers swap frame slots. |
| `army::do_attack(army*, int)` | 99.96% | same | One argument load moves. |
| `hero::GiveArtifact` | 99.91% | merge of lanes P13 and P19 (2026-12-14; header declarations removed and `SCampaign::addCrossoverHeroPool` restored) | Exact in each lane alone; the combined headers move its state. |
| `army::do_attack(army*, int)` (0x441610) | 99.96% | `t_resource_ptr` accessors in their native const pairs (lane P18) | Handle oracle: exact at +2..+33 or +52..+63 handles before the top of the unit. |
| `advManager::DoCombat` (0x4ad470) | 99.62% | `t_resource_ptr` accessors in their native const pairs (lane P18) | Exact with the old handle class (same tree otherwise). |
| `CEnterNameEdit::OnKeyPress` (singleselectionwindow) | 99.89% | campaign record names (lane P18) | Exact before in this tree; the same function dipped under lane P2's header batch. |
| `army::do_attack(army*, int)` (0x441610) | 100% | exact again at the lane P18 tip (after the campaign and resource renames) | The 99.96% row above was transient. |
| `army::do_attack`, `advManager::DoCombat`, `CEnterNameEdit::OnKeyPress` | 100% | merge of lane P18 onto the coordinator tip (27dbec314) | All three exact again; the P18 rows above are superseded. |
| `combatManager::UpdateGrid` (drawing) | 99.98% | present at the coordinator tip 27dbec314 (measured with the tip's headers and drawing.cpp); not from P18 | The banked CUR is 100. |
| `searchArray::FindCombatPath` (0x4b3400) | 76.40% | `build_combat_path` keeps the opposite direction in a local, as SoD 0x52fde0 does (lane P22) | VC6 no longer expands `build_combat_path` here (retail expands it and calls `OppositeDirection`). `vc6 states --knob inline`: no root cost reproduces retail (best 85.43 at 1151..1183). |
