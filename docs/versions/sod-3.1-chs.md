# Differences between Chinese SoD 3.1 and English Complete 4.0

The project keeps the game's source twice: the `decomp-sod-chs-3.1` tree
builds the Simplified Chinese Shadow of Death 3.1 game (a debug build of
2000-07-18), and the `decomp-complete-4.0` tree builds English Complete
(engine 3.2). The model is that Complete is the Chinese tree plus
documented changes: the Chinese build's own changes taken out, and the
work done between SoD 3.1 and Complete added. This document is the index
of every place where the two trees still differ in the game sources
(`src/Game`, `src/ResourceManager`, `include/Game`,
`include/ResourceManager`). Each difference is either a change in what
the game does, described below with the affected input and the evidence
in each executable, or one of the kinds counted in the
[closing section](#accounting-of-the-remaining-differences).

| Tag | Meaning |
| --- | --- |
| **[Chinese]** | Only the Chinese build has it. English SoD 3.1 (and, where checked, 3.0, 3.2 and the Russian SoD 3.1) has Complete's form. |
| **[3.1]** | Chinese and English SoD 3.1 agree. English SoD 3.2 and Complete differ from them. |
| **[Complete]** | Every SoD build, 3.2 included, agrees with the Chinese build. Only Complete differs. |
| **[Unclassified]** | The two builds differ and the cause is not settled. Each entry says what evidence is missing. |
| **Bytes only** | The two trees spell the same operation differently because each build needs its own spelling to compile exactly, and no source reason for the difference is known. |

## Method

Addresses are Windows virtual addresses in the named executable, with
image base 0x400000. See the [executable inventory](../reference/retail-versions.md)
for the images and their provenance. The controls are the unwrapped
English SoD 3.0, 3.1 and 3.2 copies, and the Russian SoD 3.1 from Buka
(`sod-ru-buka-2000`), a release build made by another localizer from a
`Source_Code` tree like the Chinese one. Some PE headers have been
rewritten; compare the instructions, not the dates.

A function is found in a control by its instruction shape: decode both
bodies, replace absolute addresses and call and jump targets with
placeholders, and compare the instruction sequences. "Equal" below means
every instruction of the body has the same masked form.

A difference is real when each tree's form compiles its own executable's
bytes and the two forms cannot both be exact in one build. The English
control decides between the first two tags: if English SoD 3.1 has
Complete's form, the difference belongs to the Chinese build; if it has
the Chinese build's form, the developers changed it after 3.1. The Chinese
build is also the only debug build available. A Chinese-only difference
that concerns text, fonts, dialog layout or resources is tagged
**[Chinese]**; one that could equally be code compiled only into a debug
build stays **[Unclassified]**.

English SoD 3.1 is not always the Chinese build's base. In
`font::DrawStringExecute` English SoD 3.0 and 3.1 index the bearing table
through a signed character (`movsx`) where the Chinese build, English 3.2
and Complete zero-extend it, and English SoD 3.1's `DrawBoundedString`
(0x4b5640) differs from Complete's in its vertical centring and register
use (English 3.2
at 0x4b51f0 equals Complete over all 309 instructions). For those two
functions English SoD 3.2 is the control for everything except the
double-byte handling.

## The Chinese build's own changes

### Text entry and layout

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
| `LineLength`, `LongestWrappedLineWidth` | 0x5332b0 and 0x5338d0 check for bytes above 0xa0 when scanning forward and backing up to a break, and measure the byte they back up over. | 0x4b5820 and 0x4b5a80 walk single bytes in both directions and subtract a space's width. |
| `wrap_text` | 0x533c5a–0x533cb1 measures one glyph before checking the available width. A byte **at least** 0xa0 consumes a pair. This permits a break between characters without a space. | 0x4b5b90 measures a word before deciding whether it fits. |

English SoD 3.1 equals Complete in `get_string_width`, `LineLength`,
`LineWidth`, `LongestLineWidth`, `longest_word_length`,
`LongestWrappedLineWidth`, `wrap_text`, the constructor and
`DrawCharacter`.

**[Chinese] Loading fonts.** On the first font construction, the game
loads `HZK12` twice at 12×12 and `HZK24h` once at 24×24. The constructor
at 0x531d60 also saves the 16-pixel font's header and pixels for later
20-pixel requests, and gives every character from 0xa0 up a 12- or
24-pixel cell. It leaves the payload size used by `get_memory_usage`
uninitialized. The English 3.1 constructor at 0x4b5210 and Complete's
at 0x4b5070 agree over 155 bytes after masking addresses. They use the
requested font and record its data size.

**[Chinese] The font payload count.** The Chinese AB 2.0 loader already
has a separate implementation. It allocates 0x125c bytes at 0x54e078,
loads HZK fonts and substitutes the cached 16-pixel font for a 20-pixel
one at 0x4b01a8–0x4b01f5. Chinese SoD allocates 0x1260 at 0x6424cb,
but its loading constructor writes the pixel pointer at 0x531f6c and
leaves the new count at +0x125c untouched. Its default constructor
at 0x531c70 clears the pointer at 0x531cb8 and skips the count too.
Consequently `get_memory_usage` at 0x5326af reads an uninitialized
value. The English loading constructors set it to the supplied byte
count at 0x4b5279 in SoD 3.1, 0x4b4e39 in SoD 3.2 and 0x4b50d9 in
Complete.

The two new counts appeared together in the English releases. The
addresses in the first two columns are allocation sites.

| Release | `font` size | `TSpreadsheetResource` size | Loading constructor stores |
| --- | --- | --- | --- |
| US AB 2.0 (unwrapped) | 0x125c at 0x54bd06 | 0x30 at 0x54c235 | Neither field fits |
| US AB 2.1 | 0x1260 at 0x5595fe | 0x34 at 0x559d60 | 0x4b4f49 and 0x5ba5d2 |
| Complete | 0x1260 at 0x55b7be | 0x34 at 0x55bf20 | 0x4b50d9 and 0x5bbec2 |

**Inference for an empty Western font.** The spreadsheet default
constructor survives in Chinese SoD. It clears the data pointer at
0x6cb6c3, installs the vtable at 0x6cb6cd and clears the count at
0x6cb6d6. We use the same body assignment in `font::font()`, so an
empty font accounts for `sizeof(font)`. The Western game discards
this constructor. Its [effect on LINK's sort](../reference/icf-array.md#the-discarded-font-constructor)
supports the reconstruction without proving the original statement.

The loader at 0x5863b0 opens the file by name and reads the entire file.
If opening fails it displays “Init Font Error” and returns with a null
data pointer. The class is `CHZFont`: its constructor, taking a `char*`
file name, and its destructor both fit their slots in the Chinese build's
jump table under that name. The object sits between `hiscore` and
`iconwdgt`. Neither English image contains the two file names or the
error message. The Chinese tree adds `hzkfont.cpp` and `hzkfont.h` to its
project for this class.

**[Chinese] Drawing.** `DrawCharacter` at 0x532230 takes a pointer.
For a lead byte at least 0xa0 it reads both bytes, indexes a 94-column
glyph table at 0x5325e0 and draws a one-bit bitmap. The lead-byte
test at 0x5322b6 admits 0xa0 even though the row calculation at
0x5325f3 subtracts 0xa1. The input pair 0xa0 0xa1 reads before
the glyph table. The English drawer treats the two bytes separately.
The Chinese renderer reads pixels down each column, most significant
bit first (0x5323d2 through 0x532406). Heights below 24
select the 12-pixel glyphs, including the nominal 16-pixel case.
`DrawCursor` at 0x532650 passes the address of a local underscore.
English 3.1 at 0x4b5340 and Complete at 0x4b51a0 agree over 169 bytes
after masking addresses and take a single character by value, which they
range-check.

`DrawStringExecute` at 0x5326d0 advances the cursor position by two
for double-byte glyphs and tests `x + 1` against the clip edge where
Complete tests `x` plus the next glyph's leading bearing. `DrawBoundedString` at 0x532bc0 can
break between glyphs and skips a second byte only above 0xa0; it has no
backward search for a space. It consumes consecutive newlines after
drawing a line. Both functions retain calls to `GetTickCount` whose
return values are discarded: `DrawStringExecute` after finding the GB2312
words for "player" and "this morning", or a lead byte in a string not 12
bytes long. The bounded drawer calls `atoi` before checking for null.
The English 3.1 entries at 0x4b5400 and 0x4b5640 have no such calls.
Each tree's source marks its own sign-extension bug in the bearing
adjustments with a `Retail bug:` comment.

**[Chinese] Dialog width.** `longest_word_length` returns 300 at
0x5337b3 for every string. The Chinese executable retains the rest of
the word scan at 0x5337bd behind an unconditional jump. English 3.1
at 0x4b5bd0 and Complete at 0x4b5a10 both run the scan. Their 111
bytes agree after masking addresses.

**[Chinese] Dialog starting size.** `NormalDialog` at 0x5979e0 and
`extended_dialog` at 0x599600 give the size calculation a 612 by 356
dialog (0x264, 0x164) to start from. Complete's 0x4f6570 and 0x4f7690
start from 256 by 128, as English SoD 3.0, 3.1 and 3.2 do (one `0x100`,
`0x80`, `0x14` store sequence in each image, none of the Chinese pair).

**[Chinese] Dialog size calculation.** `CalculateNormalDialogSize` at
0x596c50 keeps the caller's width for the icon pass (no reset to 40),
takes at least 612 for the text column and the box (0x264 at 0x596e61
and 0x596fd8), starts the box height from 0 (no 60-pixel frame) and
keeps it at least 356 (0x164 at 0x59707b). Complete's 0x4f5d80 resets
the width to 40, uses 256 for both minimums, starts from 60 and keeps at
least 128, as English SoD 3.0 (0x4f5ff0), 3.1 (0x4f6830) and 3.2
(0x4f6410) do.

For a quick view with no icons, the Chinese caller at 0x597640 leaves
the width unset. Its constructor at 0x597760 initializes only the
string and the eight icons. The calculation skips the icon pass at
0x596df5 and reads the incoming width at 0x596f82. Prior stack contents
can therefore influence the returned width. Complete initializes the
width to 40 at 0x4f5e8d, as do English SoD 3.0 at 0x4f60fd, 3.1 at
0x4f693d and 3.2 at 0x4f651d.

**[Chinese] Widget drawing guards.** Two widget painters gained checks
that the English builds lack. The Chinese `textWidget::Draw` at 0x6cd570
narrows the width it passes to `DrawBoundedString` (0x6cd5f9–0x6cd633):
when the right edge would reach column 800 and `800 - 2 * left` is
positive, the string is bounded by that value, so a label near the right
edge wraps inside a window centred on the screen. English SoD 3.0
(0x5bd290), 3.1 (0x5bd2c0), 3.2 (0x5bca10), the Russian SoD 3.1
(0x5bce20) and Complete (0x5bc5f0) pass the widget's own width; their 146
bytes agree after masking addresses. The Chinese `iconWidget::Draw` at
0x586e10 returns at 0x586e19 when the frame index is negative. English
SoD 3.0 (0x4ea800), 3.1 (0x4eb040), 3.2 (0x4eac20), the Russian SoD 3.1
(0x4ea900) and Complete (0x4eab40) draw without the test, over 1,200
equal bytes. The icon guard is not text code; a debug-only origin is not
excluded.

**[Chinese] Window redraw.** `heroWindow::DrawWindow` disables the mouse
at 0x72951a and enables it at 0x72961d around the widget walk and screen
update. Complete's 0x5ff020 performs the redraw without that pair, as
English SoD 3.0 (0x5ffc70), 3.1 (0x5ffc70) and 3.2 (0x5ff5e0) and the
Russian SoD 3.1 (0x5ff810) do over all 222 bytes. This is not text code;
a debug-only origin is not excluded.

### Messages

**[Chinese] Monster recruitment.** `monsters_sell_out` passes the actual
stack count to `GetArmyName` at 0x52125e in the plural dialog. Complete's
0x4a7250 passes 2 for the plural name and reads the plural with no count
test (0x4a7360), as English SoD 3.0 (0x4a6e20), 3.1 (0x4a7540) and 3.2
(0x4a6fd0) do. The displayed quantity is still the actual count; a stack
of one takes the other dialog, so both builds show the plural name.

**[Chinese] Scholar spell exchange message.** `exchange_spells` at
0x51b9e0 appends the "from <hero>" fragment (general text 143) at
0x51bd69, ahead of the "learns" fragment (141) at 0x51bdbd and the
learned spell names. Complete's 0x4a2940 appends "learns" at 0x4a2c9c,
the names, then "from <hero>" at 0x4a2d90, as English SoD 3.0
(0x4a275c, 0x4a2850), 3.1 (0x4a2e7c, 0x4a2f70) and 3.2 (0x4a290c,
0x4a2a00) do. The Chinese order follows Chinese word order.

### Window identity and built-in text [Chinese]

**[Chinese] Window identity.** `WinMain` (0x599bd0) uses
魔法门之英雄无敌III for the instance event (0x7c6db4). The window class
and initial title use the same name at 0x80eda0 and 0x80edb4. English SoD
3.1 uses "Heroes III" and "Heroes of Might and Magic III" at 0x680870 and
0x68087c, as do English 3.0, 3.2 and Complete (0x67f820 and 0x67f82c).
The title buffer holds MAX_PATH bytes in both targets; the Chinese class
name takes 20 bytes, Complete's 12. The debug title in `AppInit`
(0x599d30) also contains ` Jul 18 2000 13:48:09` at 0x7c6dcc. This is the
compiler's local clock for `__DATE__` and `__TIME__`. At UTC+8 the
corresponding 05:48:09 UTC falls between the independently dated
HeroDefs and SpellDefs objects. The kbwin path in
`config/od_compile_paths.tsv` is inferred.

**[Chinese] Help menu.** Menus 110 and 112 at 0x8490b8 and 0x849118 have
Chinese labels. Help contains only About. `AppCommand` at 0x59a670
handles About and the full-screen toggle and has no help arm. Complete's
menus at 0x6b3f48 and 0x6b3ff0 include the online manual (command
0x9c74), as English SoD 3.1's at 0x6b4f28 and 0x6b4fd0 do. `AppCommand`
at 0x4f8060 opens `.\HEROES3.HLP` with `WinHelpA`, as English SoD 3.0,
3.1 (0x4f8b71) and 3.2 do. The Chinese resource script stores each GBK
byte of the menu labels as a separate character, as the image has them.
The Chinese executable's version resource also sets `VS_FF_DEBUG`.

F1 still sends command 0x9c74 from the active game window outside
chat. The Chinese keyboard handler at 0x588c35 calls `AppCommand`
through 0x4097b4. It forwards the command at 0x59a719 to
`HandleAppSpecificMenuCommands`, whose first command is 0x9c7b.
No manual opens. The menu status table at 0x80eeb8 still includes
0x9c74. English SoD 3.0, 3.1, 3.2 and Complete send the same command
at 0x4ebf09, 0x4ec749, 0x4ec329 and 0x4ec249 respectively. In
Complete it reaches `WinHelpA` at 0x4f80e7.

**[Chinese] Built-in text.** The following strings are compiled into the
game. The Chinese source uses byte escapes for the GBK text. The English
columns give the corresponding literals for the same events. Addresses
within a group are representative where several messages share the same
operation.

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
The Chinese tree's `HOMM3_BEFORE_LUCK_TRANSLATION` switch selects the
English literal for the first of the two links.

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
uses "TCP/IP连接"; that literal has no Complete counterpart, so the
Chinese tree writes it without a data claim. The random map writer
(0x61f804) writes "随机地图" (0x7c8bec) and builds the description with
localized options (0x7c8390–0x7c8428) and suffixes (0x7c8b08–0x7c8b4c);
those sources live under `src/Editor`, outside this accounting.

### Libraries and numerics

**[Chinese] Force feedback SDK.** The game imports `IFC21.dll` (Immersion
IFC 2.1). `t_initializer`'s constructor allocates a 0x124-byte
`CImmProject` at 0x534481, `t_enclosure::t_impl` a 0xf4-byte
`CImmEnclosure` at 0x534c24, and `t_impl::start` calls
`CImmEnclosure::Start` through vtable slot +0x20 at 0x5354a1. English SoD
3.0, 3.1 and 3.2 and Complete import `IFC20.dll` (2.0.3,
`vendor/ifc-2.0.3`): 0x10 bytes at 0x4b65fb, 0xe0 at 0x4b6a6f and slot
+0x18 at 0x4b6f3a. The game code is the same; the Chinese tree carries
the reconstructed 2.1 classes in `include/Game/ifc21.h` and its own size
checks.

**[Chinese] AI attack boost spells.**
`type_AI_spellcaster::get_attack_boost_value` at 0x470aa0 keeps the
target's combat value in a long, multiplies it by the duration modifier
and then scales that product by `sqrt(increase) - 1`. The eight
expansions in Complete (0x4375a2, 0x4377cc, 0x4379b8, 0x43863d,
0x438771, 0x4388ed, 0x43a0f3 and 0x43a30a) scale by `sqrt(increase) - 1`,
then multiply by the combat value and the modifier, as English SoD 3.0
(0x437732), 3.1 (0x437212) and 3.2 (0x4371f2) do. The only difference is
the floating-point rounding of the product. This is not text code, and a
debug build does not reorder arithmetic; the cause is unknown.

## Changes between SoD 3.1 and Complete

### Town spells

**[3.1] Conflux Grail.** In `town::GiveSpells`, an eligible hero with a
spellbook visiting a Conflux with a Mage Guild and the Grail learns every
enabled spell in 3.1. The mask check leads straight to `AddSpell` in
Chinese 0x6cfe22–0x6cfe39 and English 0x5bede1–0x5bedea. English 3.2
at 0x5be53a–0x5be55d and Complete at 0x5be030 also require the spell
level to be below Wisdom plus three and exclude Titan's Lightning Bolt.
The ordinary Mage Guild loop is separate.

### Combat spell book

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

### Arrow towers and the ballista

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
source. English SoD 3.1's body (0x465890) equals Complete's but for that
one instruction.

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

The Mac game divides in both functions too. Complete's tree keeps the
division for its Mac compile under `HOMM3_TARGET_MAC`; the Chinese tree
needs no switch. How Complete's multiplications are spelled is covered
under [B2 and B3](#b2-b3-the-converted-damage).

### Hero selection

**[3.1] Picking a hero for no player.** `game::GetNewHeroId` counts the
unallocated heroes a player may hire and then picks one of them. In 3.1
both loops test the hero's availability mask with the player index
directly: Chinese 0x53e02a–0x53e06e and 0x53e2c8–0x53e30c, English 3.0
0x4bb316–0x4bb344 and English 3.1 0x4bb7c6–0x4bb7f4. An index of −1
is outside the eight-player mask and reaches the bitset range error.
English 3.2 at 0x4bb323 and Complete at 0x4bb663 compare the index with
−1 first and then accept every unallocated hero. The rest of the body is
shared: with the two tests removed the source matches the Chinese body.

### Map hero records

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

### Artifacts

**[3.1] Combination artifacts.** `hero::GiveArtifact` at 0x57c0c0 checks
for a completed combination whenever `equip_artifact` succeeds, in any
game version, as English SoD 3.0 (0x4e2ef0) and 3.1 (0x4e36f0) do.
English SoD 3.2 (0x4e32e0) and Complete (0x4e3070) test
`game::iGameType >= 2` first (0x4e30a6), so a RoE or AB game never offers
or marks an assembly.

**[3.1] Fifth miscellaneous slot.** `hero::canEquipArtifactInEmptySlot`
at 0x57b200 accepts the nineteenth equipment slot in any game version, as
English SoD 3.0 (0x4e23e0) and 3.1 (0x4e2be0) do. English SoD 3.2
(0x4e27c0) and Complete (0x4e2550) refuse that slot first when
`game::iGameType < 2`, so a RoE or AB game cannot fill it.

### Installed-game detection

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
(destructor); both call the toggle. The Chinese tree carries the toggle,
names, table, scope class and probe body, with the default at 2, and
compiles all fifteen gamecontext bodies exact at /ZI; Complete's tree
keeps the empty function.

### Kingdom overview artifact pages

**[3.1] The page buttons refresh the equipped page in place.** In the
kingdom overview each hero row has buttons for the equipped, miscellaneous
and backpack artifact pages. In SoD 3.1 the equipped and miscellaneous
buttons both store the equipped page (0). Leaving the backpack page
rebuilds the overview (`game::SetupNewOverviewType`); otherwise the row's
nine artifact icons are redrawn in place (`UpdateArtifacts`), the three
page buttons are cleared and the pressed one is highlighted. The
miscellaneous page therefore never shows its own nine slots. SoD 3.2 and
Complete store page 0 or 1 from the button pressed and always rebuild the
overview, so `UpdateArtifacts` has no caller there and the slot argument
goes unused.

| Image | Row-0 page arms | Behaviour |
| --- | --- | --- |
| English SoD 3.0 | `UpdateArtifacts` call at 0x521f39 (to 0x522a90) | stores 0, refreshes in place |
| English SoD 3.1 | 0x5224a2; `UpdateArtifacts` call at 0x5224d9 (to 0x523030) | stores 0, refreshes in place |
| Chinese SoD 3.1 | `TOverviewWindow::artifact_mode_click` 0x5dd160, `UpdateArtifacts` 0x5dd220 | stores 0, refreshes in place |
| English SoD 3.2 | 0x521fc9 | stores 0 or 1, rebuilds |
| English Complete 4.0 | 0x521b09 (inside `TOverviewWindow::WindowHandler` 0x521960) | stores 0 or 1, rebuilds |

The Chinese tree carries the 3.1 body of `artifact_mode_click`; both
trees keep the 3.1 `UpdateArtifacts` (dead in Complete).

### Computer player

**[3.1] AI garrison valuation.** `value_of_garrison` at 0x5ead30 values
the computer's own garrison only outside an early campaign (0x5ead62) and
returns 0 when its troops cannot be removed (0x5ead8a). English SoD 3.0
and 3.1 do the same inside `AI_value_of_event` (English 3.1 0x529827 and
0x52983e). English SoD 3.2 (`AI_value_of_event` at 0x528520) and
Complete (0x528a83, inside `AI_value_of_event` at 0x528040) test the
removable troops together with the owner, so a fixed garrison reaches the
same-team test, which also returns 0; their bodies are equal. The value
is the same; only the order of the tests differs.

### Lobby and scenario list

**[3.1] Lobby version check.** `IsVersionCompatible` at 0x6813a0 accepts
an equal version, any version below 1.0, or 1.3 with 3.1. English SoD 3.1
has only the 3.1, 1.3 and 1.0 strings. Complete's 0x589d30 also accepts
any mix of 1.4, 3.2 and 4.0, as English SoD 3.2 does (its strings 4.0
and 3.2 beside 3.1 and 1.3).

**[3.1] Saved campaign icon.** In the save and load lists
`TSingleSelectionWindow::Update` at 0x67a060 draws each row's version
icon from the map format. English SoD 3.0 and 3.1 (0x584d08, 0x584e28)
go from the format test straight to the player count. Complete's
0x584718 gives a saved campaign game its campaign's icon (RoE, AB or SoD
by campaign), as English SoD 3.2 does at 0x5849e8.

### Videos and sound

**[Complete] Intro and main-menu video.** `oldmain` at 0x58c710 plays
videos 28 and 29 and stops. Complete's 0x4ee3e0 plays video 30 with
`introrim.pcx` after videos 28 and 29 succeed (0x4ee7e8–0x4ee7f6);
English SoD 3.0 (`oldmain` 0x4ee650), 3.1 (0x4eee90) and 3.2 (0x4eea70)
have no such call. The video that `openCampaignVideo` opens behind the
main menu and the campaign screens (number 33) starts 370 pixels down in
the Chinese build (0x58ae70) and in English SoD 3.0, 3.1 and 3.2 (`push
0x172` at 0x4eead8, 0x4ef318 and 0x4eeef8 in their `oldmain`, and at
every expanded call in English 3.1 and 3.2); Complete opens it at the top
(`push 0` at 0x4ee87b and its other calls).

**[Complete] Sound and Credits defaults.**

- The initial format for `soundManager::Open` is 22050 Hz, 16-bit mono
  in Chinese SoD (0x812da8) and English SoD 3.0, 3.1 and 3.2 (0x684ef0,
  0x685af0, 0x684af8). Complete starts at 44100 Hz, 16-bit stereo
  (0x684aa8). These are the defaults before any subsequent overrides.
- With Bink preferred and an eligible installed game, the Credits
  descriptor permits Bink in Chinese SoD (row 33, `m_useBink` at
  0x812304) and English 3.1 and 3.2 (0x684ca4, 0x683cac). Complete
  clears this flag (0x683c5c) and uses Smacker for Credits. The selection
  logic at 0x68f300 and 0x5972d0 can stay shared.

### About box and version

**[Complete] About box and version.** Dialog 103 at 0x845a78 matches
English 3.1 at 0x6b18e8 byte for byte. It displays “The Shadow of Death”
and “Version 3.1”. Both 3.1 version resources record 3.0.0.0 in the
numeric fields and 3.1 in the strings (0x849ed8 and 0x6b5dd8). Complete's
dialog 103 at 0x6b08e8 displays “Complete” and “Version 4.0” and
separates the last trademark notice. Its version resource at 0x6b4df8
gives 4.0.0.0 and 4.0.

## Still unclassified

The four entries below are differences only the Chinese build has: every
English control, and the Russian SoD 3.1, has Complete's form. The
Chinese build is a debug build, and none of them concerns text, so the
available executables cannot tell a Chinese edition change from code
compiled only into a debug build. Any one of these would settle them: a
release build of the Chinese SoD 3.1 game from the same `D:\Source_Code`
tree, or a debug build of an English SoD. The Chinese map editors are
release builds of that tree, but neither contains these functions.

### Adventure chat [Unclassified]

In Chinese SoD 3.1 the adventure chat handler passes the text to
`CheckAdvCheatCode` at 0x41c94c immediately after constructing the
string. The handler then compares the result with `gosolo`. This path
has no multiplayer test before the scanner. Whether a multiplayer
session can reach it under every game configuration remains unverified.

English SoD 3.1 and Complete call `IsMultiplayer` at 0x402334 and skip
the scanner call at 0x402340 when it returns true. English SoD 3.0
(0x401734) and 3.2 (0x402334) and the Russian SoD 3.1 (0x4022e0, equal to
Complete) have the same check. That rules out a general 3.1 to 3.2
change. The Chinese tree's `OD_ADDRESS` claim pairs its body with the
Chinese handler.

### Combat chat [Unclassified]

The combat chat edit has the same difference. In Chinese SoD 3.1
`CCombatChatEdit::SendChat` at 0x4ca180 constructs the string and calls
`CheckCombatCheatCode` at 0x4ca1bc with no test in between. A chat line
typed during a multiplayer battle is therefore scanned for the three
combat codes.

English SoD 3.0, 3.1 and 3.2 call `IsMultiplayer` at 0x4726dd, 0x4726cd
and 0x47227d and skip the scanner when it returns true. Complete does
the same at 0x47272d, and the Russian SoD 3.1 body (0x472860) equals it.

### Normal dialog bounds [Unclassified]

In `DoNormalDialog` (0x597e60), a negative x or a right edge at or beyond
800 resets x to 16 and width to 768, independently for the box (0x597fad)
and text (0x597fcf). Before quick view the game centers the popup
horizontally (0x598f0b). English SoD 3.0/3.1/3.2 and Complete pass the
incoming bounds to the constructors and go straight to quick view (popup
branches at 0x4f774e, 0x4f7f8e, 0x4f7b6e and 0x4f74de); the Russian SoD
3.1 body (0x4f6d40) equals Complete's. These writes
change layout, and they serve the Chinese 612-pixel dialogs, but the
available binaries do not distinguish a localization change from a
debug-only guard.

### DirectDraw errors [Unclassified]

`DDBlit`, `DDBlitToFront` and `DDBlitFromFront` at 0x72c360, 0x72c510
and 0x72ca10 loop while `Blt` fails: a lost surface is restored and the
copy retried, a busy surface is traced and the copy abandoned
(`DDERR_SURFACEBUSY` operands at 0x72c46c, 0x72c611 and 0x72cb0f), and
any other failure goes through `DDSD` (lines 576, 456 and 515) before the
retry. Complete's 0x6001d0 (with both helpers expanded) and English 3.1
at 0x600e30 retry only a lost surface and return on any other result; no
English SoD 3.0, 3.1 or 3.2 image and no Complete image contains a
`DDERR_SURFACEBUSY` operand, and the Russian SoD 3.1 `DDBlit` (0x6009c0)
equals Complete's. The Chinese tree writes the loops as `do ... while`
with `#line` directives for the three `DDSD` lines; the nineteen differing
blocks in `wingraph.cpp` are these three loops.

### Adventure screen menus [Unclassified]

This one has no differing block: both trees keep the same source. In the
Chinese debug game, `InitVars` selects the two menu handles at
0x592efa–0x592f37. When the adventure screen opens, `advManager::Open`
returns from `RedrawAdvScreen` at 0x425c8d and passes the existing
default menu to `KBChangeMenu` at 0x425c93.

English SoD 3.1 reloads the normal menus (resources 110 and 112) for
multiplayer at 0x407623 and 0x40762e. In single player with cheat menus
enabled, it loads 111 and 113 at 0x40764c and 0x40765b. The same 2,006
bytes of `Open` match after masking addresses in English SoD 3.0, 3.1,
3.2 and Complete. Dreamcast also tests multiplayer and the cheat flag.

The shared source uses `#ifndef _DEBUG` around the reload. That guard
is provisional, for the reason given above.

## Differences only the bytes justify

In the December 17 comparison, the two trees spelled each operation
below two ways. The
Chinese build's /Od body shows the developers' statement directly
(locals in declaration order, each statement and call in place). English
SoD 3.1's optimized body has exactly Complete's instructions (every
masked instruction equal), and English SoD 3.1 was built from the same
source as the Chinese build there, so the developers' compiler turned
the Chinese build's statement into Complete's instructions. This
project's compile of Complete's unit does not: it needs another spelling
to reach the same bytes. Each Complete spelling is marked in the source
(`FLAGGED FOR CLEANUP` or an "Open" note) and the gap is in the compiler
state of the reconstruction (inline budget, register and slot ties,
value numbering, COMDAT checksums), not in anything the developers
added between releases. The original Complete source most likely has the
Chinese spelling at all eighteen places.

"In Complete" gives the function's score in the Complete tree with the
Chinese build's spelling; "In Chinese" gives the Chinese /Od score with
Complete's spelling (2026-12-17). Every function listed is exact in its
own tree. The individual notes record subsequent recoveries.

| | Function | Chinese /Od | English 3.1 (equal) | Complete | In Complete | In Chinese |
| --- | --- | --- | --- | --- | --- | --- |
| B1 | `MainMenuHandler` | 0x5a1120 | 0x4fc1c0 | 0x4fb710 | 93.48% | 81.65% |
| B2 | `combatManager::ChooseBallistaTarget` | 0x447bf0 | 0x41e170 (but `fdivr`) | 0x41e190 | 96.40% | n/a (a frame slot) |
| B3 | `combatManager::KeepAttack` | 0x4b73e0 | 0x465890 (but `fdivr`) | 0x465ad0 | 98.28% | n/a (a frame slot) |
| B4 | `combatManager::AICheckRetreat` | 0x448300 | 0x41e550 | 0x41e570 | 99.56% | 95.49% |
| B5 | `InitializeArtifactTraitsTable` | 0x48db00 | 0x44c9b0 | 0x44cd50 | 93.09% | 89.33% |
| B6 | `TCombatWindow::combat_message` | 0x4cae50 | 0x472e20 | 0x472e90 | 94.65% | 78.01% |
| B7 | `combatManager::CombatMessage` | 0x503890 | 0x4928a0 | 0x492840 | 96.02% | 69.43% |
| B8 | `advManager::GiveBlackBoxReward` | 0x517f30 | 0x49fc70 | 0x49fa90 | 99.52% | 55.66% |
| B9 | `t_initialize_failure` destructor | 0x5347a0 | separate wrapper 0x4b6890 | separate wrapper 0x4b66d0 | folds without precompilation (resolved) | 93.75% |
| B10 | `game::LoadMap` | 0x547be0 | 0x4c25b0 | 0x4c2450 | 91.72% | 76.66% |
| B11 | `game::game` | 0x557c80 | 0x4ce080 | 0x4cdf20 | 96.70% | 75.33% |
| B12 | `TGameTypeWindow::TGameTypeWindow` | 0x5671e0 | 0x4d5b40 | 0x4d54c0 | 93.71% | 74.79% |
| B13 | `hero::initialize` | 0x56c400 | 0x4d8db0 | 0x4d8720 | 95.88% | 99.36% |
| B14 | `NewfullMap::set_base_type_ids` | 0x5acc80 | 0x504d00 | 0x5042c0 | 99.89% | 59.13% |
| B15 | `type_skeleton_window::type_skeleton_window` | 0x651ea0 | 0x565ab0 | 0x5654f0 | 98.35% | 59.45% |
| B16 | `TSingleSelectionWindow::set_random_header` | 0x6754a0 | 0x580b40 | 0x580430 | 97.69% | 62.40% |
| B17 | `TSingleSelectionWindow::TSingleSelectionWindow` | 0x66bb80 | 0x57a0b0 | 0x579960 | 99.997% | 99.46% |
| B18 | `TTavernWindow::WindowHandler` | 0x6f3810 | 0x5d87e0 | 0x5d7b30 | 99.19% | 96.47% |

English SoD 3.0 and 3.2 have the same instructions as English 3.1 and
Complete for every row checked (B1, B4–B8, B10–B18).

### B1: the main menu's hover alias

The mouse-move arm of `MainMenuHandler` compares the widget under the
pointer with the last one. The Chinese body compares `hoverID` directly
(its frame is 4 bytes smaller). Complete binds `const int& hoverRef =
hoverID;` and compares the reference. The address-taken local is the last
stack-memory local VC6 creates, so the two `format_string` temporaries
of the other arms share one slot ([ebp-0x20], frame 0x14) and both
destructors drop their `_Tidy` zeroing stores, as retail does; without it
this compile gives them two slots (frame 0x24) and caches zero in ESI.
Neither Dreamcast nor Mac has such a local. English SoD 3.0 (0x4fb980),
3.1 and 3.2 (0x4fbda0) have Complete's frame and instructions, so the
plain comparison built the shared slot. This is one of the two examples
the audit started from; the other, the mirror chance in `InitiateSpell`,
is now shared (see below).

### B2, B3: the converted damage

Only Complete multiplies by the reduction factor (see Arrow towers).
English SoD 3.1 converts the damage to a double and stores it before the
call (`fild; fstp [ebp-8]`), then applies `fdivr [ebp-8]`; Complete has
the same instructions with `fmul`. Written as `average_damage *
factor` (or `damage * factor` in `KeepAttack`), this compile calls the
reduction first because the product commutes; an explicit
`static_cast<double>` does not change that. Complete therefore converts
into a named double first (`damage` in `ChooseBallistaTarget`,
`scaledDamage` in `KeepAttack`). In the Chinese build a named double
would be a frame slot its bodies do not have. Whether the developers
wrote a local when they changed the operator cannot be told: no English
build multiplies.

### B4 resolved in the retreat ratio

`AICheckRetreat` divides the active side's fight value by the sum of
both sides. Parentheses around each float cast preserve the two integer
loads followed by `fdivp` in Chinese SoD at 0x448300. The same source
reproduces Complete at 0x41e570, including the earlier fight-value
multiply from memory. Neither the helper nor the operand checks remain.

### B5: the artifact slot search

The slot-class search in `InitializeArtifactTraitsTable` tests
`aArtifactSlotMasks[mask][slot]` through the const bitset subscript in
the Chinese body (0x48e310 calls 0x48e670). Complete copies the slot into
`slotType` and calls `test()`. Without the copy the game body falls to
93.09%, h3ccmped's to 97.15%, and h3maped tests `[word + mask]` where its
retail has `[mask + word]`: an operand-rank tie decided by value-number
hashes, which the copy moves past 0x3ff.

### B6, B7: two unread locals

The Chinese bodies compute values nobody reads: `combat_message` the
first line of an old two-line view (stored at [ebp-0x28], 0x4cb12c to
0x4cb13d), `CombatMessage` the target's creature type beside the target
pointer (with braces around the pair). An unread local costs nothing in
optimized code, but in this compile each statement changes Complete's
inline decisions: `combat_message` stops expanding the early
`IsQuickCombat` test, `CombatMessage` expands `GetArmyName` and keeps a
string `_Tidy` out of line. Complete's source therefore leaves both out.
English SoD 3.1, built with them, has Complete's instructions.

### B8 resolved in the black box reward

Chinese SoD 3.1 at 0x517f30 reads `ManaBonus` in both limit tests
and the final branch. Each branch sets `amount` separately. Dreamcast
0x9138c and Mac 0xaac80 support these assignments. Dreamcast also
braces the join dialog and declares `type_dialog_resource::resource`
as `EGameResource` in CodeView type 0x1d3b.

With that enum and the shared branches, explicit zero comparisons
cost 2338 in VC6 and expand `vector::erase` after the spell rewards
(99.52%). Direct tests for mana, its amount, morale, luck and resources
reduce the cost to 2325. Testing the existing secondary skill level
with `!` brings it to 2322 and preserves the call. This spelling is
inferred. Both games now use the same body, exact across all 987
instructions in Chinese SoD and all 1,373 in Complete. English SoD
3.0, 3.1 and 3.2 share Complete's instructions.

### B9 resolved in the force-feedback exception

Both trees now leave `t_initializer::t_initialize_failure`'s destructor
implicit. In Chinese SoD the deleting wrapper at 0x534750 precedes
0x5347a0, where the base destructor runs without a vtable store.
An explicit empty destructor adds that store and scores 93.75%.

Complete's vtable at 0x63e60c points to its own wrapper at 0x4b66d0.
English SoD 3.0, 3.1 and 3.2 keep the same separation at 0x4b63c0,
0x4b6890 and 0x4b6430. Without a precompiled header the implicit form
folded into 0x41bed0. Precompiling the standard headers before the
Immersion SDK gives the two wrappers different COMDAT checksums and
retains both addresses. See [the LINK evidence](../reference/icf-array.md#the-force-feedback-exception-and-the-hero-table).
Chinese SoD keeps its shared `/Yustring` profile and IFC 2.1 headers.
Complete uses automatic precompilation and IFC 2.0.

### B10 and B11 resolved in the map loader and game constructor

Both builds assign the return of `read_bitset` directly to
`disabledArtifacts` and use `std::fill_n` for the 28 skill flags.
The Chinese load routine at 0x547be0 supplies both calls. Iterating
through expansion heroes and artifacts with `THeroID` and `TArtifact`
recovers Complete's inline choices at 0x4c2450. The loop types are
inferred. The signed integer operations alone do not identify an enum.

The game constructor passes the complemented player mask straight to
`fill_n` at 0x557c80. Taking the address of the first element for the
array fills retains the expansion of `bitset<8>::flip` at 0x4cdf20.
Neither routine needs an extra copy.

### B12 resolved with five separate button rectangles

Chinese SoD 0x567541, Mac 0xf14dc and Dreamcast 0xc9416 start the
widget loop with one `begin()`. Mac 0xf0fb0..0xf0fcc loads five
addresses for the button rectangles from five TOC entries. Each
button reads four signed shorts at offsets 0, 2, 4 and 6. The main
menu constructor at 0x11c674 instead uses increasing offsets from
one base. Both sets of rectangles occupy 40 contiguous bytes.

Removing the extra iterator guard alone gives 93.71% in Complete.
Individual rectangles save two VC6 cost units per field and reduce
the constructor's cost from 783 to 743. The native `char* NewLoadPic[2]`
adds one conversion. At 744, `reserve` calls `_Destroy` and expands
`size` as in Complete and English SoD. The same source matches all 288
Chinese instructions. The rectangle names remain inferred.

### B13 resolved with boolean spell table fills

Chinese SoD 0x56c44d and 0x56c469 both call `fill_n<bool*, unsigned int,
bool>`. Mac 0xf3fe4 has two loops that load byte values, distinct
from the integer zeros used for skill levels and locked artifact slots.
All seven fills in `hero::initialize(short)` now take the address of
their first element, as in the game constructor. Both spell tables
receive `false`.

With bare arrays VC6 keeps the primary skill loop counter in ECX
and the method measures 95.88% in Complete. Taking the two spell
addresses alone leaves that code unchanged. With all seven addresses
the compiler reuses the argument slot at 0x4d8878 and matches Complete
and English SoD. The same source matches all 312 Chinese instructions.

### B14 resolved with the signed template index

Chinese SoD 0x5acc80 reuses two indices across both loops and keeps
only the class and extra in additional locals. The reverse search
calls `ImageName.compare` after testing the extra. Mac reloads the
map's object vector in the same arm at 0x1271fc.

The template's index starts at -1. Mac 0x127244 and 0x128ad0 narrow
both assigned values to signed short. Mac 0x128abc loads the index
with `lha`, Chinese SoD 0x5af155 uses `movsx` and Complete 0x505ff4
uses a signed branch. With an unsigned field VC6 reloads the object
vector pointer third at 0x504408 (99.89%). A signed field restores
the first reload with the four Chinese locals and direct comparison.
The same source matches all 115 Chinese rebuild instructions and all
122 in `setObjectType`.

### B15 resolved in the skeleton transformer's icon rows

The Chinese constructor calls `push_back` for all nine widgets, including
the title, as Dreamcast also does for that title. Passing the six whole
icon, selection and label rows directly to the two 3 × 2 grids now lets
the same calls match Complete. Each [array conversion](../vc6/inliner.md#array-arguments-and-nested-inlining)
adds one unit to VC6's inline cost. The seventh slots still pass their
individual addresses. All 524 Chinese constructor instructions match.

### B16 resolved with the window's eight generator settings

Chinese SoD 0x6754a0 and Mac 0x178800–0x178834 assign map format 28,
21 or 14 in three separate branches. The lobby sends and receives its
eight generator settings one field at a time through CNewSetupInfoMsg.
Declaring those settings directly on the window too removes two VC6
tuples at each of the eight reads in `set_random_header`.
With the recovered `t_install_level` the three unbraced branches keep
the final `~vector<THeroID>` call. VC6 selects 21 or 14 without a branch as
in Complete and English SoD 3.0, 3.1 and 3.2 at 0x580b89, 0x580ca9 and
0x580869. All 241 Chinese instructions match.

### B17: the scenario window's twenty labels

At 0x66bb80 the Chinese constructor calls `TTextResource::operator[]` for
all twenty labels, each forwarded to `GetText`. The Complete source uses
`GetText` directly. Both spellings inline the lookups. Subscripts change
one byte at 0x57c440 in the portrait load, exchanging the base and index
without changing the effective address. The player setup loop stays exact.
These encodings leave the original English lookup spelling open. The
[VC6 rank trace](../vc6/regalloc.md#portrait-address-in-the-scenario-window)
records what changes in the compiler.

### B18 resolved in the tavern's artifact count

The Chinese `TTavernWindow::WindowHandler` uses `current_hero` for
both counts at 0x6f3a60. Complete at 0x5d7b30 now matches with the
same receiver. With the tavern and guild state exported, the receiver
change alone gave 99.19%. Restoring [private storage](../reference/link-layout.md#private-town-screen-state)
allows the two calls to share that local. All six variables retain
their previous offsets in the object's uninitialized data.

## Investigated and made shared

These differences were ours: one tree had not followed the other, and one
spelling now compiles both builds exactly (2026-12-17).

- `TSingleSelectionWindow::~TSingleSelectionWindow` disposes of the hero
  portraits with a signed bound, `int(kNumHeroPortraits) + 1`, in both
  trees. The Chinese /Od body needs the signed compare (99.57% without
  it); Complete's destructor is byte-identical either way. The count is
  unsigned because the editors compare against it that way.
- The destructor ends after the save header, as at 0x679280 in Chinese
  SoD and 0x17b504 on Mac. Dreamcast alone sweeps the sprite cache.
  Separating the network-mode test on line 4013 from the pointer test
  on line 4015 recovers the member destructor expansions in Complete
  at 0x583b40. Both trees have dropped the old empty condition.
- `type_sacrifice_window::create_artifact_widgets` casts the overloaded
  `empty_backpack` handler in place, as the Chinese body does (Complete's
  typed local scored 68.23% there); Complete stays exact. CodeWarrior
  accepts the overloaded name only in an initializer, so a Mac compile of
  this unit needs a typed local here (the unit's Mac compile currently
  stops earlier, in `widget.h`).
- `combatManager::InitiateSpell` compares the mirror chance directly
  with `Random(1, 100)` in both trees. Chinese SoD 3.1 (0x69a89b) keeps
  the chance in ESI across the roll. Complete (0x59eeca) uses EDI.
  Declaring the random utility before the combat classes gives the
  same call order under /O2 as in English SoD 3.0, 3.1 and 3.2.
- Both shipyard scans stop when they find a square whose connection
  has already been visited. Chinese SoD 3.1 compares the bit to zero
  at 0x613370. Complete's reconstruction selects true or false in the
  getter to reproduce the guard calculation at 0x541ad0 under /O2.
  This spelling is inferred. Both forms give the same answer.
- Both builds pass the common building inclusions directly before
  the town list. The [building ID loop](../cleanup/levers.md#building-inclusion-rows-2026-12-18)
  preserves all 35 Chinese instructions at 0x588270 and the four
  expanded rows in Complete at 0x4eb730.
- Magic Arrow, Ice Bolt, Lightning Bolt and Implosion use one damage
  local in both trees. Chinese SoD 3.1 (0x69bcb0) stores all four
  results at [ebp-0x4c]. Using `SpellID` for the three dispel loops
  restores all five address bytes in Complete (0x59fe30) with the
  shared local. Both builds pass the fallback damage directly to the
  Death Ripple and Destroy Undead messages.
- The video table's Credits row uses the table's `1`/`0` spelling in both
  trees; the value differs (Sound and Credits defaults).
- Every remaining code difference now carries one comment that reads the
  same in both trees and names the build it describes (`SoD 3.1 (replaced
  in Complete):`, "Chinese:", or the Chinese body's form beside
  Complete's measured spelling).

## Investigated and kept shared

- A monster disposition grade outside 0 through 4 leaves `disposition`
  uninitialized in `NewfullMap::readMonsterData`. The two trees share the
  same switch without a default. Chinese SoD 3.1 jumps from 0x5a8dec to
  0x5a8e35 and reads a separate, unwritten byte from the stack. Optimized
  English SoD 3.0, 3.1, 3.2 and Complete reload the grade itself at
  0x5016de, 0x501f4e, 0x501b2e and 0x5014de respectively. All versions
  retain the low five bits. The compiler's choice of storage matters only
  for malformed input.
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
- On the collection copy, `SetupCDDrive` at 0x5bb270 has two-byte `nop` pairs at
  0x5bb373 and 0x5bb3cf where the compiler's `je` instructions belong,
  after `IsCDDrive` for the registered drive and after `file != -1`.
  `EarlySetup` at 0x58b410 has `jmp` and `nop` at 0x58b549 where the
  compiler's `jne` on the CD error belongs, so the video-archive scan
  never runs. The patched image accepts the registered drive letter
  without a CD drive or the video archive. The rest of each body matches
  the shared source. The [original Simplified Chinese disc](../reference/retail-versions.md#chinese-discs-and-chronicles)
  preserves all three branches. Its entire executable agrees with the
  restored collection image. Complete's 0x50c1c0 keeps both tests; the GOG image
  has its own `jmp` edit in `EarlySetup` at 0x4ed9df, which scoring
  reverts (`config/retail/post-link-edits.tsv`). No source difference:
  the bytes were patched in the linked images.

The [score exceptions](../../config/od_exceptions.tsv) are the reviewed
subset excluded from the shared-source score. Every definition remains
in the Chinese target total. The `decomp-sod-chs-3.1` branch carries a
source hunk for each difference that source can express; a row whose
body matches there counts as an exact function. Keep source-order and
compiler findings in [the reconstruction notes](../reference/od-structure.md).

Outside the four game source folders, the game's random map generator
under `src/Editor` also differs between the trees: its translated option
and description strings, and two open reconstruction items (the
neighbour minimum in `traceZoneBoundary` at 0x60b970 and the direct
`getNextObjectId()` argument during additional town placement at
0x618390).

## Accounting of the remaining differences

On 2026-12-17 the two trees differ in 258 blocks (`git diff -U0`
between the branch tips over `src/Game`, `src/ResourceManager`,
`include/Game` and `include/ResourceManager`; a file present in one tree
only is one block). The audit started from 294: 36 were ours and are
gone (5 by sharing code, 31 by sharing comments).

| Kind | Blocks | Where |
| --- | --- | --- |
| Chinese build's own code (text, fonts, dialogs, widgets, messages, SDK, AI rounding) | 69 | `font.cpp` 45, `kb.cpp` dialog sizes 7, `ifc21.h`, `font.h`, `hzkfont.h`, `hzkfont.cpp`, `forcefeedback.cpp` SDK 2, `events.cpp` 3, `textwdgt.cpp` 2, `window.cpp` 2, `iconwdgt.cpp`, `textntry.cpp`, `ai_tactical.cpp`, `kbwin.cpp` help arm |
| Translated strings | 33 | `kb.cpp` 13, `kbwin.cpp` 7, `remote.cpp` 6, `overview.cpp` 2, `armygrp.cpp` (with its incremental-link switch), `customcampaignwindow.cpp`, `seerhut.cpp`, `singleselectionwindow.cpp`, `spells.cpp` |
| Changes between SoD 3.1 and Complete | 33 | `ai.cpp` 4, `cmbtmgr.cpp`, `game.cpp` 2, `hero.cpp` 5, `kb.cpp` 2, `mapcell.cpp`, `overview.cpp` 4, `philai.cpp` 2, `singleselectionwindow.cpp` 2, `smackmgr.cpp`, `soundmgr.cpp` 2, `spells.cpp` 2, `town.cpp`, `gamecontext.cpp` 4 |
| Still unclassified | 23 | `wingraph.cpp` 19, `kb.cpp` 2, `adventuremapwindow.cpp`, `combatwindow.cpp` |
| Only the bytes justify | 48 | B1–B18 (`singleselectionwindow.cpp` 22, `events.cpp` 5, `mapcell.cpp` 4, `drawing.cpp` 3, `game.cpp` 3, `ai.cpp` 2, `artifact.cpp` 2, and one each in `combatwindow.cpp`, `forcefeedback.cpp`, `gametypewindow.cpp`, `hero.cpp`, `mainmenu.cpp`, `sacrifice_window.cpp`, `townmgr.cpp`); B3 shares its block in `cmbtmgr.cpp` with the arrow tower change |
| Address claims for one executable | 23 | Chinese /Od claims (`OD_ADDRESS`) in `font.cpp` 6 and `adventuremapwindow.cpp`, on bodies only that build has; map editor claims (`VA_AT`, `VA_COMPGEN_AT` for h3maped and h3ccmped) in `resourcemanager.cpp` 8, `artifact.cpp` 3, `cspriteframe.cpp` 2, `gamecontext.cpp` 2, `campaignmovie.cpp`, which the game-only tree omits |
| Resource script | 21 | `heroes3.rc`: menu labels 12 (Chinese), About box 2 and version fields 4 (Complete, the Chinese `VS_FF_DEBUG` flag among them), header comments 3 |
| Project files | 4 | the Chinese tree's game-only workspace `Heroes3.dsw` and its two `hzkfont` entries in `Heroes3.dsp`; Complete's `ResourceManager.dsp` |
| Comments on each tree's own code | 4 | `font.cpp` 3 (each tree's own bearing-table bug and the Chinese line-count and width notes), `forcefeedback.cpp` (which SDK the size checks follow) |

The 69 + 33 + 33 + 23 + 48 + 23 + 21 + 4 + 4 blocks make the 258.
