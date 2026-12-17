# Functional differences between Chinese SoD 3.1 and English Complete 4.0

This ledger follows the HoMM2 version notes. Record a difference here
when the two games perform different operations. Include the affected
input, the effect in each build and the native evidence. Check another
release when possible. A different compiler, build date or match score
alone cannot identify a change in behavior.

| Classification | Evidence |
| --- | --- |
| **[3.1]** | Chinese and English SoD 3.1 agree. English SoD 3.2 and Complete differ from them. |
| **[Chinese]** | The change belongs to the Chinese text implementation. English SoD 3.1 provides a control. |
| **[Complete]** | An edition-specific operation in Complete. |
| **[Unclassified]** | The two targets differ. The cause or effect still needs evidence. |

Addresses are Windows virtual addresses in the named executable, with
image base 0x400000. See the [executable inventory](../reference/retail-versions.md)
for the images and provenance. The English SoD controls are the unwrapped
3.0, 3.1 and 3.2 copies. Use the instructions in the relevant bodies for
comparison. Some PE headers have been rewritten.

## Text entry and layout

**[Chinese] The two extra lines cancel in the edit control.** The Chinese
implementation of `font::LineLength` returns the number of lines it counted
plus two. The non-scrolling edit field subtracts two before checking
`textLines`. For the same counted lines, the field has the same limit as
the English field. The different wrapping rules can still change how many
lines a string occupies. Keep these two operations together when porting
either function.

| Image | `LineLength` entry | `textEntryWidget::OnKeyPress` entry | Check after the call |
| --- | --- | --- | --- |
| English SoD 3.0 | 0x4b5510 | 0x5bb8b0 | Compare directly at 0x5bbce8 |
| English SoD 3.1 | 0x4b59e0 | 0x5bb8e0 | Compare directly at 0x5bbd18 |
| Chinese SoD 3.1 | 0x5332b0 | 0x6c99c0 | Add two at 0x5334a8, subtract two at 0x6c9d97, compare at 0x6c9da7 |
| English SoD 3.2 | 0x4b5580 | 0x5bb000 | Compare directly at 0x5bb438 |
| English Complete 4.0 | 0x4b5820 | 0x5bac50 | Compare directly at 0x5bb088 |

The four English `LineLength` bodies agree over 242 bytes with addresses
masked. Dreamcast line 307 also compares the count directly. Other Chinese
callers use the count for different purposes. For example, the calls at
0x532c6f and 0x532cdd in `DrawBoundedString` feed vertical text placement.
Keep the subtraction local to the edit control.

**[Chinese] Character measurement and wrapping.** English Complete handles
one byte at a time. The Chinese code has two distinct byte thresholds.

| Function | Chinese SoD | English Complete |
| --- | --- | --- |
| `get_string_width` | 0x5331f0 measures the leading byte and skips the next byte for values **at least** 0xa0. | 0x4b57d0 measures each byte. |
| `LineWidth` | 0x533540 skips the next byte for values **above** 0xa0. | 0x4b5920 advances by one. |
| `LongestLineWidth` | 0x533650 checks for a second byte inside the line and after advancing past its end. | 0x4b5990 advances one byte at each step. |
| `LineLength`, `LongestWrappedLineWidth` | 0x5332b0 and 0x5338d0 check for bytes above 0xa0 when scanning forward and backing up to a break. | 0x4b5820 and 0x4b5a80 walk single bytes in both directions. |
| `fillLinesVector` | 0x533c5a–0x533cb1 measures one glyph before checking the available width. A byte **at least** 0xa0 consumes a pair. This permits a break between characters without a space. | 0x4b5b90 measures a word before deciding whether it fits. |

**[Chinese] Loading fonts.** On the first font construction, the game
loads `HZK12` twice at 12×12 and `HZK24h` once at 24×24. The constructor
at 0x531d60 also saves the 16-pixel font's header and pixels for later
20-pixel requests. It leaves the payload size used by `getSize`
uninitialized. The English 3.1 constructor at 0x4b5210 and Complete's
at 0x4b5070 agree over 155 bytes after masking addresses. They use the
requested font and record its data size.

The loader at 0x5863b0 opens the file by name and reads the entire file.
If opening fails it displays “Init Font Error” and returns with a null
data pointer. The class is `CHZFont`: its constructor, taking a `char*`
file name, and its destructor both fit their slots in the Chinese build's
jump table under that name. The object sits between `hiscore` and
`iconwdgt`. Neither English image contains the two file names or the
error message.

**[Chinese] Drawing.** `DrawCharacter` at 0x532230 takes a pointer.
For a lead byte at least 0xa0 it reads both bytes, indexes a 94-column
glyph table at 0x5325e0 and draws a one-bit bitmap. Heights below 24
select the 12-pixel glyphs, including the nominal 16-pixel case.
`DrawCursor` at 0x532650 passes the address of a local underscore.
English 3.1 at 0x4b5340 and Complete at 0x4b51a0 agree over 169 bytes
after masking addresses and take a single character by value.

`DrawStringExecute` at 0x5326d0 advances the cursor position by two
for double-byte glyphs. `DrawBoundedString` at 0x532bc0 can break
between glyphs and skips a second byte only above 0xa0. It consumes
consecutive newlines after drawing a line. Both functions retain calls
to `GetTickCount` whose return values are discarded. The bounded
drawer calls `atoi` before checking for null. The English 3.1 entries
at 0x4b5400 and 0x4b5640 have no such calls.

**[Chinese] Dialog width.** `longest_word_length` returns 300 at
0x5337b3 for every string. The Chinese executable retains the rest of
the word scan at 0x5337bd behind an unconditional jump. English 3.1
at 0x4b5bd0 and Complete at 0x4b5a10 both run the scan. Their 111
bytes agree after masking addresses.

**[Chinese] Widget drawing guards.** Two widget painters gained checks
that the English builds lack. The Chinese `textWidget::Draw` at 0x6cd570
narrows the width it passes to `DrawBoundedString` (0x6cd5f9–0x6cd633):
when the right edge would reach column 800 and `800 - 2 * left` is
positive, the string is bounded by that value, so a label near the right
edge wraps inside a window centred on the screen. English SoD 3.0
(0x5bd290), 3.1 (0x5bd2c0), 3.2 (0x5bca10) and Complete (0x5bc5f0) pass
the widget's own width; their 146 bytes agree after masking addresses.
The Chinese `iconWidget::Draw` at 0x586e10 returns at 0x586e19 when the
frame index is negative. English SoD 3.0 (0x4ea800), 3.1 (0x4eb040), 3.2
(0x4eac20) and Complete (0x4eab40) draw without the test, over 1,200
equal bytes. With either check added, the shared source matches the
Chinese body exactly.

## Town spells

**[3.1] Conflux Grail.** In `town::GiveSpells`, an eligible hero with a
spellbook visiting a Conflux with a Mage Guild and the Grail learns every
enabled spell in 3.1. The mask check leads straight to `AddSpell` in
Chinese 0x6cfe22–0x6cfe39 and English 0x5bede1–0x5bedea. English 3.2
at 0x5be53a–0x5be55d and Complete at 0x5be030 also require the spell
level to be below Wisdom plus three and exclude Titan's Lightning Bolt.
The ordinary Mage Guild loop is separate.

## Combat spell book

**[3.1] Casting after a spell this round.** In 3.1 neither
`combatManager::ViewSpells` nor `InitiateSpell` tests the side's
already-cast flag. The book opens whenever the side has a hero and no
anti-magic applies, and a chosen spell is initiated. Only the hero-tent
command tests the flag after the book closes and shows the already-cast
message (English 3.1 0x476a7b). English 3.2 and Complete add the test,
skipped when the debug spell limit is off, at the top of both functions:
`ViewSpells` returns −1 before opening the book and `InitiateSpell`
returns without casting.

| Image | `ViewSpells` after the hero test | `InitiateSpell` entry |
| --- | --- | --- |
| English SoD 3.0 | 0x59f58e tests the anti-magic garrison | 0x59f8f0 tests the spell for −1 |
| English SoD 3.1 | 0x59f5ce tests the anti-magic garrison | 0x59f8d0 tests the spell for −1 |
| Chinese SoD 3.1 | 0x69a1b2 tests the anti-magic garrison | 0x69a5f0 tests the spell for −1 |
| English SoD 3.2 | 0x59ec3e tests the cast flag (+0x54b4) and the debug flag (+0x13d74) | 0x59ef86 tests the same two flags |
| English Complete 4.0 | 0x59e948 tests the same two flags | 0x59ec76 tests the same two flags |

The rest of the Chinese `ViewSpells` (0x69a170) matches the shared
source.

## Arrow towers

**[Complete] Damage against a protected stack.** `combatManager::KeepAttack`
sums 2 to 4 damage per archer and applies the target's
`ComputeDefenderDamageReduction` factor (Air Shield, Stone and the
defending hero's defense factor, each below 1). Every SoD build divides
the sum by that factor, so a protected stack takes more damage from a
tower than an unprotected one. Complete multiplies, so the protection
lowers the damage, as it does for creature attacks.

| Image | Reduction applied |
| --- | --- |
| English SoD 3.0 | 0x465d63 `fdivr` |
| English SoD 3.1 | 0x465b23 `fdivr` |
| Chinese SoD 3.1 | 0x4b767a `fdivr` |
| English SoD 3.2 | 0x465943 `fdivr` |
| English Complete 4.0 | 0x465d63 `fmul` |

The rest of the Chinese `KeepAttack` (0x4b73e0) matches the shared
source.

**[Complete] The computer's ballista target.**
`combatManager::ChooseBallistaTarget` prices each enemy stack by the
ballista's average damage and the stack's `ComputeDefenderDamageReduction`
factor in both of its scans. Every SoD build divides by the factor, so the
computer prefers to shoot a protected stack; Complete multiplies, as for
the arrow towers.

| Image | Reduction applied (first scan, second scan) |
| --- | --- |
| English SoD 3.0 | 0x41e4b3, 0x41e5ef `fdivr` |
| English SoD 3.1 | 0x41e203, 0x41e33f `fdivr` |
| Chinese SoD 3.1 | 0x447ca9 and its second scan `fdivr` |
| English SoD 3.2 | 0x41e3a3, 0x41e4df `fdivr` |
| English Complete 4.0 | 0x41e223, 0x41e35f `fmul` |

## Hero selection

**[3.1] Picking a hero for no player.** `game::GetNewHeroId` counts the
unallocated heroes a player may hire and then picks one of them. In 3.1
both loops test the hero's availability mask with the player index
directly: Chinese 0x53e02a–0x53e06e and 0x53e2c8–0x53e30c, English 3.0
0x4bb316–0x4bb344 and English 3.1 0x4bb7c6–0x4bb7f4. An index of −1
is outside the eight-player mask and reaches the bitset range error.
English 3.2 at 0x4bb323 and Complete at 0x4bb663 compare the index with
−1 first and then accept every unallocated hero. The rest of the body is
shared: with the two tests removed the source matches the Chinese body.

## Map hero records

**[3.1] An Armageddon's Blade hero with no starting spell.** In an
Armageddon's Blade map each placed hero carries one spell byte: 254 keeps
the hero's own spells, any other value replaces them with that one spell.
`NewfullMap::readHeroData` in SoD 3.1 sets the bit for every value except
254, so 255 (no spell) reaches `bitset<70>::operator[]` with position −1
and throws `out_of_range`. SoD 3.2 and Complete clear the spells and skip
the store for 255.

| Image | Test for 254 | Store |
| --- | --- | --- |
| English SoD 3.0 | 0x5028fd | Range check at 0x50292c, no test for 255 |
| English SoD 3.1 | 0x50316d | Range check at 0x50319c, no test for 255 |
| Chinese SoD 3.1 | 0x5aa648 | `operator[]` at 0x5aa6a1 and `reference::operator=` at 0x5aa6a8, no test for 255 |
| English SoD 3.2 | 0x502d4d | Tests 255 at 0x502d7c before the range check |
| English Complete 4.0 | 0x5026fd | Tests 255 at 0x50272c before the range check |

The optimized English 3.1 body also shows what the edit did to the
statement. Its second bit store, in the Shadow of Death spell mask loop,
keeps a call to `basic_string::assign` on the range error path (0x50335f)
and loads the stream's vtable into EAX for the next read (0x5032d5). The
shared source with `m_spells[spell] = true` reproduces both. Complete
expands that `assign` and uses EDX (0x502868): the earlier statement no
longer charges the two `reference` expansions to the caller's inline
budget. A guarded `m_spells.set(spell)` reproduces Complete; the guarded
subscript does not. The shared source keeps Complete's statement, so the
Chinese body differs there by the test and the direct `set` call.

## Installed-game detection

**[Complete] Looking for Armageddon's Blade.** At startup `EarlySetup`
hands the game directory to a probe in the game-context unit. Every SoD
build starts the installed-game context at 2 and lets the probe raise it
to 3: it unscrambles five XOR-scrambled file names for the duration of
the call (h3blade.exe, data\h3ab_bmp.lod, data\h3ab_spr.lod,
data\h3ab_ahd.snd, data\h3ab_ahd.vid), appends each to the directory,
returns at the first name `GetFileAttributesA` cannot find and stores 3
when all five exist. Complete starts the context at 3 (0x67f554) and
calls an empty function (0x5bc690): it has no scrambled names, no name
table and no toggle.

| Image | Toggle | Name table reference | Store of 3 | Initial value |
| --- | --- | --- | --- | --- |
| English SoD 3.0 | 0x4ec9a0 | 0x4ece92 | 0x4ed014 | 2 at 0x680554 |
| English SoD 3.1 | 0x4ed1e0 | 0x4ed6d2 | 0x4ed854 | 2 at 0x680554 |
| English SoD 3.2 | 0x4ecdc0 | 0x4ed2b2 | 0x4ed434 | 2 at 0x67f554 |
| Chinese SoD 3.1 | 0x589ff0 | 0x58a769 (probe 0x58a6e0) | 0x58a7b8 | 2 at 0x80ecdc |
| English Complete 4.0 | none | none | none | 3 at 0x67f554 |

The Chinese probe's scope object is 0x58a830 (constructor) and 0x58a860
(destructor); both call the toggle. The SoD hunk (toggle, names, table,
scope class and probe body, with the default at 2) compiles all fifteen
gamecontext bodies exact at /ZI; the shared source keeps Complete's empty
function.

## Adventure screen menus [Unclassified]

In the Chinese debug game, `InitVars` selects the two menu handles at
0x592efa–0x592f37. When the adventure screen opens, `advManager::Open`
returns from `RedrawAdvScreen` at 0x425c8d and passes the existing
default menu to `KBChangeMenu` at 0x425c93.

English SoD 3.1 reloads the normal menus (resources 110 and 112) for
multiplayer at 0x407623 and 0x40762e. In single player with cheat menus
enabled, it loads 111 and 113 at 0x40764c and 0x40765b. The same 2,006
bytes of `Open` match after masking addresses in English SoD 3.0, 3.1,
3.2 and Complete. Dreamcast also tests multiplayer and the cheat flag.

The shared source uses `#ifndef _DEBUG` around the reload. That guard
is provisional. The available controls distinguish the two paths but
cannot separate a debug build choice from a localization change.

## Adventure chat [Unclassified]

In Chinese SoD 3.1 the adventure chat handler passes the text to
`CheckAdvCheatCode` at 0x41c94c immediately after constructing the
string. The handler then compares the result with `gosolo`. This path
has no multiplayer test before the scanner. Whether a multiplayer
session can reach it under every game configuration remains unverified.

English SoD 3.1 and Complete call `IsMultiplayer` at 0x402334 and skip
the scanner call at 0x402340 when it returns true. English SoD 3.0
(0x401734) and 3.2 (0x402334) have the same check. That rules out a
general 3.1 to 3.2 change. The Chinese executable alone cannot tell
us whether this was a debug setting or an edit to that release.

## Combat chat [Unclassified]

The combat chat edit has the same difference. In Chinese SoD 3.1
`CCombatChatEdit::SendChat` at 0x4ca180 constructs the string and calls
`CheckCombatCheatCode` at 0x4ca1bc with no test in between. A chat line
typed during a multiplayer battle is therefore scanned for the three
combat codes.

English SoD 3.0, 3.1 and 3.2 call `IsMultiplayer` at 0x4726dd, 0x4726cd
and 0x47227d and skip the scanner when it returns true. Complete does
the same at 0x47272d. The shared source keeps the test. As with the
adventure chat, the Chinese executable alone cannot separate a debug
setting from an edit to that release.

## Kingdom overview artifact pages [3.1]

**[3.1] The page buttons refresh the equipped page in place.** In the
kingdom overview each hero row has buttons for the equipped, miscellaneous
and backpack artifact pages. In SoD 3.1 the equipped and miscellaneous
buttons both store the equipped page (0). Leaving the backpack page
rebuilds the overview (`game::SetupNewOverviewType`); otherwise the row's
nine artifact icons are redrawn in place (`UpdateArtifacts`), the three
page buttons are cleared and the pressed one is highlighted. The
miscellaneous page therefore never shows its own nine slots. SoD 3.2 and
Complete store page 0 or 1 from the button pressed and always rebuild the
overview, so `UpdateArtifacts` has no caller there.

| Image | Row-0 page arms | Behaviour |
| --- | --- | --- |
| English SoD 3.0 | `UpdateArtifacts` call at 0x521f39 (to 0x522a90) | stores 0, refreshes in place |
| English SoD 3.1 | 0x5224a2; `UpdateArtifacts` call at 0x5224d9 (to 0x523030) | stores 0, refreshes in place |
| Chinese SoD 3.1 | `TOverviewWindow::artifact_mode_click` 0x5dd160, `UpdateArtifacts` 0x5dd220 | stores 0, refreshes in place |
| English SoD 3.2 | 0x521fc9 | stores 0 or 1, rebuilds |
| English Complete 4.0 | 0x521b09 (inside `TOverviewWindow::WindowHandler` 0x521960) | stores 0 or 1, rebuilds |

The SoD branch carries the 3.1 body of `artifact_mode_click`; the shared
source keeps Complete's and the 3.1 `UpdateArtifacts` (dead in Complete).

## Window identity and built-in text [Chinese]

`WinMain` (0x599bd0) uses 魔法门之英雄无敌III for the instance event
(0x7c6db4). The window class and initial title use the same name at
0x80eda0 and 0x80edb4. English SoD 3.1 uses "Heroes III" and "Heroes of
Might and Magic III" at 0x680870 and 0x68087c, as do English 3.0, 3.2 and
Complete (0x67f820 and 0x67f82c). The title buffer holds MAX_PATH bytes
in both targets. The debug title in `AppInit` (0x599d30) also contains
` Jul 18 2000 13:48:09` at 0x7c6dcc. This is the compiler's local clock
for `__DATE__` and `__TIME__`. At UTC+8 the corresponding 05:48:09 UTC
falls between the independently dated HeroDefs and SpellDefs objects.
The kbwin path in `config/od_compile_paths.tsv` is inferred.

The following strings are compiled into the game. The Chinese source
uses byte escapes for the GBK text. The English columns give the
corresponding literals for the same events. Addresses within a group
are representative where several messages share the same operation.

| Trigger and Chinese result | Chinese 3.1 | English 3.1 | Complete |
| --- | --- | --- | --- |
| Army luck report, "%s一直交好运" | 0x7b0cbc | 0x661b50 | 0x660b50 |
| Select campaign, "选择战役" | 0x7bf8c4 | 0x676580 | 0x675580 |
| Initialization failure and missing file warnings | 0x7c6a6c, 0x7c6aa4 | 0x680658, 0x6806a8 | 0x67f5fc, 0x67f64c |
| Victory after surviving the monsters | 0x7c6cd8, 0x7c6cf4 | 0x6807e4 | 0x67f798, 0x67f7b8 |
| Shutdown caption | 0x7c6d2c | 0x680840 | 0x67f7f4 |
| Already running and 65536-color desktop warnings | 0x7c6d8c, 0x7c6e00 | 0x6809a8, 0x680a08 | 0x67f958, 0x67f9b8 |
| Kingdom overview labels for golems and elementals | 0x7c7e24, 0x7c7e2c | 0x682898, 0x6828a0 | 0x681848, 0x681850 |
| Serial, modem, IPX, TCP/IP and MPlayer connection names | 0x7c91bc–0x7c91f0, 0x7c9284 | 0x683bbc, 0x683c74 | 0x682b6c, 0x682c24 |
| Generated map description | 0x7c8b5c | 0x6838bc | 0x68286c |
| Seer hut underground location, "地下" | 0x7ca608 | 0x684278 | 0x683228 |
| Acid breath defense loss, "毒液使%s的防御力降低%i" | 0x7cd054 | 0x689498 | 0x688450 |

**The Halfling luck message fits an incremental translation.** In
Chinese SoD, 0x48cd58 points to `%s一直交好运` at 0x7b0cbc. The
reference at 0x48ddc5 reaches the artifact slot table at 0x7b0cd4.
A fresh VC6 incremental link allocates 16 bytes for the 13-byte GBK
literal including its terminator. This puts the table at 0x7b0ccc,
eight bytes early.

Microsoft LINK 6.00.8168 reproduces both original addresses and every
byte between them when it updates an earlier English contribution.
Build the two versions of `armygrp.cpp` with the same SoD flags. They
differ only in this literal. First link the SoD objects with the English
`armygrp.obj`. Its `%s are always lucky` takes 20 bytes with the
terminator and LINK reserves 24. Keep the executable and its `.ilk`,
replace just that object with the Chinese build under the same name,
then rerun the same `/INCREMENTAL:YES` command. LINK reuses the space
and clears the unused bytes. With both link timestamps fixed to
2000-07-18 06:03:59 UTC, the only changed bytes in the file are
0x7b0cbe–0x7b0cce (17 bytes). All 24 bytes at 0x7b0cbc now match.

The second link must see a changed object modification time. Under
libfaketime use `NO_FAKE_STAT=1` for both links and allow distinct
modification seconds. In the Chinese tree, `homm3 odbuild link` starts
a fresh image and preserves its `.ilk` between these two passes.
`homm3 odbuild link --single-pass` reproduces the eight-byte shift.
This sequence accounts for the bytes. The executable alone cannot
prove which translation workflow the publisher used.

The debug random map options include an immediate generation button.
The constructor at 0x671440 passes “生成” (GBK at 0x7cafa8, operand
0x6714f8) and `adopb2b.def` (0x7caf98). Neither string for this button
appears in English SoD 3.0, 3.1 or 3.2 or Complete. “Generate” in
Complete's debug-only source is a translation. The English release
builds have no such button.

The startup error caption, disk and memory warnings also have Chinese
literals at 0x7c6bac, 0x7c6a7c and 0x7c6d5c (Complete 0x67f728, 0x67f614
and 0x67f694). The TCP/IP label depends on the address. With an address
0x639988 still uses "TCP/IP Connection". With a null address 0x6399a3
uses "TCP/IP连接". The random map writer (0x61f804) writes "随机地图"
(0x7c8bec) and builds the description with localized options
(0x7c8390–0x7c8428) and suffixes (0x7c8b08–0x7c8b4c).

## Sound and Credits defaults [Complete]

- The initial format for `soundManager::Open` is 22050 Hz, 16-bit mono
  in Chinese SoD (0x812da8) and English SoD 3.0, 3.1 and 3.2 (0x684ef0,
  0x685af0, 0x684af8). Complete starts at 44100 Hz, 16-bit stereo
  (0x684aa8). These are the defaults before any subsequent overrides.
- With Bink preferred and an eligible installed game, the Credits
  descriptor permits Bink in Chinese SoD (row 33, `m_useBink` at
  0x812304) and English 3.1 and 3.2 (0x684ca4, 0x683cac). Complete
  clears this flag (0x683c5c) and uses Smacker for Credits. The selection
  logic at 0x68f300 and 0x5972d0 can stay shared.

## Other observed differences

These are comparisons of native images. Their presence here does not
mean that the corresponding source has already been recovered.

| Area | Chinese SoD 3.1 | English Complete 4.0 |
| --- | --- | --- |
| **[Complete]** Intro and campaign video | `oldmain` at 0x58c710 lacks the third framed intro. The campaign video uses origin 370. | 0x4ee3e0 plays video 30 with `introrim.pcx` after videos 28 and 29 succeed. The campaign video uses origin zero. |
| **[Chinese]** Dialog starting size | `NormalDialog` at 0x5979e0 and `extended_dialog` at 0x599600 give the size calculation a 612 by 356 dialog (0x264, 0x164) to start from. | 0x4f6570 and 0x4f7690 start from 256 by 128, as English SoD 3.0, 3.1 and 3.2 do (one `0x100`, `0x80`, `0x14` store sequence in each image, none of the Chinese pair). |
| **[Chinese]** Dialog size calculation | `CalculateNormalDialogSize` at 0x596c50 keeps the caller's width for the icon pass (no reset to 40), takes at least 612 for the text column and the box (0x264 at 0x596e61 and 0x596fd8), starts the box height from 0 (no 60-pixel frame) and keeps it at least 356 (0x164 at 0x59707b). | 0x4f5d80 resets the width to 40, uses 256 for both minimums, starts from 60 and keeps at least 128, as English SoD 3.0 (0x4f5ff0), 3.1 (0x4f6830) and 3.2 (0x4f6410) do. |
| **[Unclassified]** Normal dialog bounds | In `DoNormalDialog` (0x597e60), a negative x or a right edge at or beyond 800 resets x to 16 and width to 768, independently for the box (0x597fad) and text (0x597fcf). Before quick view the game centers the popup horizontally (0x598f0b). | English SoD 3.0/3.1/3.2 and Complete pass the incoming bounds to the constructors and go straight to quick view (popup branches at 0x4f774e, 0x4f7f8e, 0x4f7b6e and 0x4f74de). The Chinese build uses the debug runtime. These writes change layout, but the available binaries do not distinguish a localization change from a debug-only guard. |
| **[Chinese]** Monster recruitment | `monsters_sell_out` passes the actual stack count to `GetArmyName` at 0x52125e in the plural dialog. | 0x4a7250 passes 2 for the plural name and reads the plural with no count test (0x4a7360), as English SoD 3.0 (0x4a6e20), 3.1 (0x4a7540) and 3.2 (0x4a6fd0) do. The displayed quantity is still the actual count; a stack of one takes the other dialog, so both builds show the plural name. With the count passed, the shared source matches the Chinese body exactly. |
| **[Chinese]** Window redraw | `heroWindow::DrawWindow` disables the mouse at 0x72951a and enables it at 0x72961d around the widget walk and screen update. | 0x5ff020 performs the redraw without that pair, as English SoD 3.0 (0x5ffc70), 3.1 (0x5ffc70) and 3.2 (0x5ff5e0) do over all 222 bytes. With the pair added, the shared source matches the Chinese body. |
| **[Unclassified]** DirectDraw errors | `DDBlit`, `DDBlitToFront` and `DDBlitFromFront` at 0x72c360, 0x72c510 and 0x72ca10 report a busy surface and return (`DDERR_SURFACEBUSY` operands at 0x72c46c, 0x72c611 and 0x72cb0f). Other failures go through `DDSD` (lines 576, 456 and 515). | The paths in 0x6001d0 and English 3.1 at 0x600e30 return unless the surface was lost. No English SoD 3.0, 3.1 or 3.2 image and no Complete image contains a `DDERR_SURFACEBUSY` operand. The debug traces alone do not establish an edition change. |
| **[Chinese]** CD check | `SetupCDDrive` at 0x5bb270 has two-byte `nop` pairs at 0x5bb373 and 0x5bb3cf where the compiler's `je` instructions belong: after `IsCDDrive` for the registered drive and after `file != -1`. `EarlySetup` at 0x58b410 has `jmp` and `nop` at 0x58b549 where the compiler's `jne` on the CD error belongs, so the video-archive scan never runs. The patched image accepts the registered drive letter without a CD drive or the video archive. The rest of each body matches the shared source; config/od_post_link_edits.tsv reverts the three edits for scoring. | 0x50c1c0 keeps both tests. The GOG image has its own `jmp` edit in `EarlySetup` at 0x4ed9df, which scoring reverts to the linked `jne` (config/retail/post-link-edits.tsv). No source difference: the bytes were patched in the linked image. |
| **[Unclassified]** AI garrison valuation | `value_of_garrison` at 0x5ead30 values the computer's own garrison only outside an early campaign (0x5ead62) and returns 0 when its troops cannot be removed (0x5ead8a), as English SoD 3.1 does at 0x529827 and 0x52983e. | 0x528a83 (inside `AI_value_of_event`) tests the removable troops together with the owner, so a fixed garrison reaches the same-team test, which also returns 0. The value is the same; only the order of the tests differs. |
| **[Chinese]** AI attack boost spells | `type_AI_spellcaster::get_attack_boost_value` at 0x470aa0 multiplies the target's combat value by the duration modifier and then scales that product by `sqrt(increase) - 1`. | The eight expansions in Complete (0x4375a2, 0x4377cc, 0x4379b8, 0x43863d, 0x438771, 0x4388ed, 0x43a0f3 and 0x43a30a) scale by `sqrt(increase) - 1`, then multiply by the combat value and the modifier, as English SoD 3.0 (0x437732), 3.1 (0x437212) and 3.2 (0x4371f2) do. The only difference is the floating-point rounding of the product. |
| **[Chinese]** Scholar spell exchange message | `exchange_spells` at 0x51b9e0 appends the "from <hero>" fragment (general text 143) at 0x51bd69, ahead of the "learns" fragment (141) at 0x51bdbd and the learned spell names. | 0x4a2940 appends "learns" at 0x4a2c9c, the names, then "from <hero>" at 0x4a2d90, as English SoD 3.0 (0x4a275c, 0x4a2850), 3.1 (0x4a2e7c, 0x4a2f70) and 3.2 (0x4a290c, 0x4a2a00) do. With the fragment moved, the shared source matches the Chinese body exactly. |
| **[3.1]** Lobby version check | `IsVersionCompatible` at 0x6813a0 accepts an equal version, any version below 1.0, or 1.3 with 3.1. English SoD 3.1 has only the 3.1, 1.3 and 1.0 strings. | 0x589d30 also accepts any mix of 1.4, 3.2 and 4.0, as English SoD 3.2 does (its strings 4.0 and 3.2 beside 3.1 and 1.3). |
| **[3.1]** Saved campaign icon | In the save and load lists `TSingleSelectionWindow::Update` at 0x67a060 draws each row's version icon from the map format. English SoD 3.0 and 3.1 (0x584d08, 0x584e28) go from the format test straight to the player count. | 0x584718 gives a saved campaign game its campaign's icon (RoE, AB or SoD by campaign), as English SoD 3.2 does at 0x5849e8. |
| **[Complete]** About box and version | Dialog 103 at 0x845a78 matches English 3.1 at 0x6b18e8 byte for byte. It displays “The Shadow of Death” and “Version 3.1”. Both 3.1 version resources record 3.0.0.0 in the numeric fields and 3.1 in the strings (0x849ed8 and 0x6b5dd8). Only the Chinese copy sets `VS_FF_DEBUG`. | Dialog 103 at 0x6b08e8 displays “Complete” and “Version 4.0” and separates the last trademark notice. The version resource at 0x6b4df8 gives 4.0.0.0 and 4.0. |
| **[Chinese]** Help menu | Menus 110 and 112 at 0x8490b8 and 0x849118 have Chinese labels. Help contains only About. `AppCommand` at 0x59a670 handles About and the full-screen toggle. | Menus at 0x6b3f48 and 0x6b3ff0 include the online manual (command 0x9c74), as in English SoD 3.1 at 0x6b4f28 and 0x6b4fd0. `AppCommand` at 0x4f8060 opens `.\HEROES3.HLP` with `WinHelpA`, as English SoD 3.0, 3.1 (0x4f8b71) and 3.2 do. |
| **[Chinese]** Force feedback SDK | The game imports `IFC21.dll` (Immersion IFC 2.1). `t_initializer`'s constructor allocates a 0x124-byte `CImmProject` at 0x534481, `t_enclosure::t_impl` a 0xf4-byte `CImmEnclosure` at 0x534c24, and `t_impl::start` calls `CImmEnclosure::Start` through vtable slot +0x20 at 0x5354a1. | English SoD 3.0, 3.1 and 3.2 and Complete import `IFC20.dll` (2.0.3, `vendor/ifc-2.0.3`): 0x10 bytes at 0x4b65fb, 0xe0 at 0x4b6a6f and slot +0x18 at 0x4b6f3a. The game code is the same; only the SDK headers differ. |
| **[3.1]** Combination artifacts | `hero::GiveArtifact` at 0x57c0c0 checks for a completed combination whenever `equip_artifact` succeeds, in any game version, as English SoD 3.0 (0x4e2ef0) and 3.1 (0x4e36f0) do. | English SoD 3.2 (0x4e32e0) and Complete (0x4e3070) test `game::iGameType >= 2` first (0x4e30a6), so a RoE or AB game never offers or marks an assembly. |
| **[3.1]** Fifth miscellaneous slot | `hero::canEquipArtifactInEmptySlot` at 0x57b200 accepts the nineteenth equipment slot in any game version, as English SoD 3.0 (0x4e23e0) and 3.1 (0x4e2be0) do. | English SoD 3.2 (0x4e27c0) and Complete (0x4e2550) refuse that slot first when `game::iGameType < 2`, so a RoE or AB game cannot fill it. |

## Source differences still under investigation

The following pairs are open reconstruction work. The Chinese build
retains calls and locals that Complete can optimize away. A lower
Complete score after copying a statement does not establish a version
change. Prefer one implementation that reproduces both compilers'
output. The separate behavior table above includes the IFC SDK change. Addresses in this table refer to Chinese SoD.

| Source and site | Chinese evidence and remaining difference in Complete |
| --- | --- |
| `rmg.cpp` 0x60b970, 0x618390 | The neighbor minimum in `traceZoneBoundary` and the direct `getNextObjectId()` argument during additional town placement still differ. |
| `ai.cpp` 0x448300 | The retreat calculation still uses different quotient expressions. See the shared formula below. |
| `artifact.cpp` 0x48db00 | The const subscript at 0x48e310 calls 0x48e670. Complete still has the `slotType` copy and `test()`. |
| `combatwindow.cpp` 0x4cae50, `drawing.cpp` 0x503890 | SoD computes an unused first message index and an unused target creature type. Restoring each affects Complete's inline choices. |
| `events.cpp` 0x517f30 | The mana adjustment local and join dialog scope in `GiveBlackBoxReward` differ. |
| `forcefeedback.cpp` 0x5347a0 | SoD uses the implicit initialization failure destructor. Complete spells it out for the virtual table. |
| `game.cpp` 0x547be0, 0x557c80 | SoD assigns the packed mask directly, calls `fill_n` for skills and passes a temporary player mask to `fill_n`. Complete retains named copies and a counted loop. |
| `gametypewindow.cpp` 0x5671e0 | SoD iterates widgets directly. Complete still guards the first iterator. |
| `hero.cpp` 0x56c400 | The two spell flag fills pass `false` in SoD and an unsigned byte zero in Complete. |
| `mainmenu.cpp` 0x5a1120 | The hover comparison reads the saved ID directly in SoD. Complete binds an alias. |
| `mapcell.cpp` 0x5acc80 | The object template reindexing loop differs in its index lifetimes, reverse search and string comparison. |
| `sacrifice_window.cpp` 0x64c1b0, 0x651ea0 | The altar binds the overloaded backpack handler by cast or by a typed local. The skeleton window uses `push_back` or end insertion. |
| `singleselectionwindow.cpp` 0x66bb80, 0x679280, 0x6754a0 | Review `GameText` subscripts versus direct `GetText`, the portrait loop and the three map version arms versus a ternary. Both choose 28, 21 or 14 for the same contexts. |
| `townmgr.cpp` 0x6f3810 | The tavern recruit uses a saved hero or reloads the global. |

The game-only tree omits editor address claims on shared definitions
and has its own VC6 workspace, resource script and response file.
Those differences carry no evidence of a change to the game logic.

## Investigated and kept shared

- A carried hero with a custom biography keeps both its flag and its
  text. SoD calls `set_custom_bio` at 0x4f0f20 during crossover
  (0x4f01c0). Complete inlines that same setter in 0x486590. Using
  [the equipment slot type](../reference/od-structure.md#campaign-heroes-and-artifact-slots)
  in the loops also reproduces the final hero ID insertion.
- For a save older than version 28, `t_campaign_state::read` clears
  the completion array and copies the first seven of eight legacy flags.
  Both trees use the same loop over `bool` elements. The Chinese build
  keeps the loop at 0x4f5ab0. VC6 optimizes it into four-, two- and
  one-byte copies at 0x48a406 in Complete. English SoD 3.1 (0x48a366)
  and 3.2 (0x489f46) have the same block copy. The eighth flag remains
  clear in every build.
- The army portrait uses `get_creature_alignment(ArmyType)` directly in
  both trees (SoD 0x71a9a0, Complete 0x5f3b50). The helper returns
  `eTownNeutral` for a base elemental in a version zero game. The same
  condition at 0x45cef0 and 0x4c6690 also reproduces `ClaimGenerator`
  (0x54c820 and 0x4c67b0). The [constructor and artifact types](../reference/od-structure.md#the-army-window-and-artifact-queries)
  are shared, including the Boolean result of `GiveArtifact`. Its game
  version check remains a separate behavior difference above.

- `TResourceDisplay::Clear` keeps the same seven resource indices as
  `Update`. Dreamcast names both local arrays `slot_order`. SoD retains
  both at 0x7c9650 and 0x7c966c. Only `Update` reads the table (operand
  0x63eb76). `Clear` blanks the text. VC6 drops the unused copy in
  Complete, leaving one 28-byte table at 0x641008.
- `ResourceManager::GetSprite` retries the requested name on failure.
  SoD keeps an unread `default.def` at 0x7c9794, directly after
  `default.wav`. The loader is inferred from this sequence. The
  optimized build drops the unused array, and the same source matches
  both retries (SoD 0x643760, Complete 0x55c7b0).
- The [Victor TIFF and TGA members](../vc6/victor-library.md#tiff-and-tga-share-one-source-across-both-links)
  share their footer format. SoD writes all 26 bytes at 0x8186c8 and
  compares the first 16 signature characters against a separate string
  at 0x8186f8. Complete retains the record at 0x68d738 and discards
  the unused reader, writer and comparison string.
- `CanAfford` and `recruitUnit::SetRolloverText` are ordinary functions
  immediately before their callers (SoD 0x582880 and 0x6330e0). An
  explicit inline moves them behind those callers. Complete expands
  them in `Recalculate` at 0x4e7eb0 and `Main` at 0x550940.
- The [terrain painter](../reference/od-structure.md#terrain-painter)
  shares its constructors, destructor and helper boundaries. Complete
  folds both derived terrain destructors at 0x5b3850. SoD calls the
  base destructor at 0x6ba600 from each.
- `TCampaignBrief::t_scenario_info` uses its implicit default constructor in
  the briefing source. SoD calls it at 0x4a6550 and it calls the
  setup constructor at 0x4a65c0. Complete expands the first and keeps
  the second at 0x45ac20. The campaign movie record belongs to the
  campaign data, so reading that data no longer declares the window.
- Both games use the same `Game/RawStream.h`. SoD reads and writes
  string lengths through conversion helpers (0x5ce180 and 0x5ce2e0)
  and assigns the terrain and placement bits by subscript (0x5cef10
  and 0x5cefb0). Complete drops the unused operators and retains the
  string resize at 0x515010. Its map editor uses its own header with
  ordinary bulk transfers and `bitset::set` (0x490a11). Both read
  the same bits. The [stream and object type evidence](../reference/od-structure.md#object-types-streams-and-the-briefing-window)
  distinguishes the projects without assuming a localization change.
- `CObjectType` has an out-of-line default constructor immediately
  before the constructor that converts an editor template (SoD
  0x5af280 and 0x5af330). Complete retains the conversion at
  0x506080. Both games use the same cell, mask and size accessors.
- `town::initialize_spells` (0x6d0440 and 0x5be600) has four scalars
  ahead of the bitset. Using a `SpellID` for the spell scan lets Complete
  inline `bitset::_Tidy` with that same order. The draw reuses the total
  weight and the final guild scan reuses the level.
- `town::SwapHeroes` calls `std::swap<THeroID>` at 0x6d02b4. The jump
  to 0x6d43a0 fits this type, and the int swap already has a separate
  body at 0x48d220. Both resident hero fields use `THeroID`
  in both builds. Complete inlines the swap at 0x5be450.
- `EnumLobbyConnections` at 0x50e680 chooses NULL for `GUID_NULL` and
  the GUID address otherwise (0x50e6c2), stores the choice in a local and
  then passes the address anyway (0x50e6e5). Complete's 0x499900 and
  English SoD 3.0, 3.1 and 3.2 always pass the address; with the unused
  choice in the shared source, Complete's compile is byte-identical.
- `DoBolt` at 0x6a3cd0 and `Earthquake` at 0x6a6ff0 present the
  affected rectangle through `UpdateScreen`. Complete's 0x5a5c20 and
  0x5a7c80 are the same calls: Dreamcast's scroll-then-repaint facades
  compile to nothing on the fixed Windows viewport, and the direct calls
  match both games.
- `FizzleCenter` at 0x5277d0 calls the single save and forward pair
  at 0x730c00 and 0x730db0. The earlier helper name suggested a different
  effect. The call targets and eight-frame fade agree with Complete.
- `openConnectionPath` reports an unreachable cell at 0x611a20. The
  existing debug trace accounts for it. The early return is shared.
- The seer hut's empty dialog at 0x663c80 is expanded in place, and the
  diagonal movement cost at 0x52d4e0 is a local float. Neither establishes
  a different dialog or movement cost.
- `InterpretCommandLine` at 0x58f330 also accepts `/P` (debug level,
  0x58f596) and `/K` (clears the session keep-alive flag, 0x58f5b6). The
  English SoD 3.1 release body (file offset 0xf1236) tests `I`, `N` and
  `S` alone, as Complete's 0x4f0690 does, so the two cases are debug
  code. The shared source keeps them under `_DEBUG`.
- Both games filter witch-hut skills. The extra widget report is debug
  code. See the [comparison notes](../reference/od-structure.md#the-ledger).
- `AICheckRetreat` scales the besieged side's saved value by 1.1 at
  0x448300, and Complete's 0x41e570 multiplies the accumulator. The
  shared spelling, `iSideFV[side] * 1.1`, compiles to both, so the value
  is the same. Both divide that side's value by the sum as floats. The
  Chinese body loads the two integers and divides them directly, while
  Complete rounds both to float first. This is a difference in compiled
  code, not in the formula.

The [score exceptions](../../config/od_exceptions.tsv) are the reviewed
subset excluded from the shared-source score. Every definition remains
in the Chinese target total. The `decomp-sod-chs-3.1` branch carries a
source hunk for each difference that source can express; a row whose
body matches there counts as an exact function. Keep source-order and compiler findings in
[the reconstruction notes](../reference/od-structure.md).
