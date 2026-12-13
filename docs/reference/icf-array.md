# Solving the VC6 fold order offline

[VC6's ICF pass](link-layout.md#fold-survivors) sorts all its code
contributions, including ones later discarded. Which copies win the
sort and where those copies land are separate questions. The map of
the byte-exact diagnostic link gives a target **order**. It often
allows more than one choice of copy.

## Replay

Capture while the objects and archives still match the response file.
Use the [stock and diagnostic logs](link-layout.md#which-fold-choices-matter)
for the same source revision. The first snapshot has the compiled order.
The second has the diagnostic section order. Both replay the stock sort.

```sh
ref=build/exe/probe/HEROES3.candidate.map
homm3 verify icf-array build/icf-stock.tsv --reference-map "$ref" \
    --from-log build/exe/stock/HEROES3.candidate.link.log
homm3 verify icf-array build/icf-probe.tsv --reference-map "$ref" \
    --from-log build/exe/probe/HEROES3.candidate.link.log
```

These commands read existing files. After capture, just the TSV suffices.

```sh
homm3 verify icf-array build/icf-stock.tsv --enumerate 150
homm3 verify icf-array build/icf-probe.tsv --groups
homm3 verify icf-array build/icf-probe.tsv --edits build/icf-native-edits.tsv
```

Each row is a pass-1 input. The key is (size, relocations). Section
numbers identify the original object sections, independent of row
order. Repeated import members with the same DLL name and section
number carry their symbol in brackets. Selection 5 names an associated
section, with the parent's section number in the same object.
The target column gives **every** member of a fold the same
reference address. A dash means no mapped function in the comparison.
This includes exception code laid out separately in `.text$x`.

Capture checks the verbose groups and replacement order against the
objects. The snapshot omits all comparator marks. `--edits` accepts
tab-separated `move MODULE SECTION AFTER_SECTION` and
`drop MODULE SECTION` as in `icf-survivors`. A move affects one row.
A drop includes its associated sections. `--override` takes
`MODULE SECTION SIZE RELOCS`. These operations change only the replay.
Keep the same live bodies and fold groups. A source change that affects
references, first definitions, code equality or library loading needs
a fresh capture to establish its actual effect.

## Which arrays can work

For the game at 5a00628db the two replays reproduce the sorted positions
of all 1,049 members of 211 groups in the corresponding unmodified LINK
logs. There are 5,297 other mapped ICF bodies. The [full map
comparison](link-layout.md#which-fold-choices-matter) has 6,841 fixed
bodies because it also sees code outside the sort.

1. Read target addresses in **input** order, skipping dashes. A strictly
   increasing subsequence can use at most one copy of each body. For
   each slot, add the longest lengths ending and starting there and
   subtract one. If the result equals the overall longest length,
   some maximum placement uses that slot.
2. With the compiled objects, at most 5,501 of 5,508 addresses fit
   even with a free choice of every winner. Six addresses occur in no
   longest subsequence, 0x45fc50, 0x45fc90, 0x45ff00, 0x48d480,
   0x48d970 and 0x58fef0. One more move must separate
   `vector<hero>::size` at 0x48b470 and the scenario vector's `clear`
   at 0x48b4a0. Either can move. This bounds single-entry moves for
   this input, independently of qsort.
3. For each missing address, the earliest prefix and latest suffix of
   the retained addresses bound its insertion gap. Restrict each copy
   to its module and check the whole order again. There are **54**
   distinct minimum permutations. The size/clear pair has nine options,
   `_Tidy` three and `_Ufill` two. The other four moves are fixed.
   These are mathematical possibilities. No assumption about which
   ones VC6 can emit is required.
4. Replay qsort. The first sorted member of each group wins. To count
   all order-compatible choices, step through the distinct target
   addresses in order. At each candidate slot, sum the counts from
   smaller preceding slots. To find the fewest changes to stock, keep
   the minimum prior cost and add one when choosing a different winner.

The 54 permutations give seven different winner sequences. **97 groups**
never choose an eligible copy in any of them. The minimum costs and
counts are 121 (6), 126 (15), 127 (1), 128 (30) and 129 (2). The
seven documented moves attain 121. Their array has 176 unique choices
and 35 ambiguous groups. Three pairs interleave, so individually
possible winners can be incompatible with each other.

| Earlier body | Later body | Allowed pairs |
| --- | --- | ---: |
| 0x485340 | 0x485370 | 61 of 64 |
| 0x4d0ba0 | 0x4d0e10 | 3 of 4 |
| 0x54d120 | 0x54d330 | 4 of 6 |

The resulting 2,161,442,291,712 ordered selections satisfy the mapped
order alone. They need not all be reachable by qsort. None of these
counts measures distance to the original source.

## Order from the other builds

**Reconstructed.** Use Complete's live bodies as anchors. For ordinary
definitions absent from the map, compare same-module positions using
Dreamcast CodeView source lines in the owning source file, Chinese
SoD 3.1 unoptimized emission order, paired Mac body offsets and Loki
editor symbols for shared code. Exclude ambiguous names and overloaded
names without a specific pairing. Where some anchors disagree, a longest
increasing set of anchors gives a provisional bracket. Preserve the
ordering of exception sections with their owners. A different bracket
in an older build is a lead to inspect.

Five discarded ordinary definitions have these supported positions.
The numbers in each evidence column follow the three bodies in order.

| Unit | Predecessor, discarded definition, successor | SoD 3.1 /Od | Mac section 0 |
| --- | --- | --- | --- |
| command | CheckSetMouseDirection, GetPointer, is_computer_action | 4cd7f0, 4cda70, 4cdab0 | 082cb0, 082e98, 082ebc |
| mapcell | initializeShipyardBoatPositions, readShipyardData, readMineData | 5a8530, 5a8850, 5a8900 | 1232e8, 12354c, 1235f0 |
| misc | SetGameDefaults, SetDefaultSystemOptions, SetDefaultCombatOptions | 5ba0e0, 5ba260, 5ba2f0 | 13107c, 131144, 131180 |
| singleselectionwindow | SetDifficultyHiLite, OnClickMsg, generateRandomMap | 67c790, 67c850, 67c8a0 | 17dd94, 17de80, 17dee0 |
| singleselectionwindow | DoModal, assignPlayerToOpenHumanSlot, SetHumanSlot | 67a980, 67aa20, 67ab10 | 17c860, 17c8f0, 17c9b0 |

Two gaps in the SoD pairing can be read directly. The reader called
at 0x5ab6cb reads one byte and then three, rejects short reads and
sets both boat coordinates to 0xff. The function at 0x5ba0e0 calls
both defaults helpers at 0x5ba0e9 and 0x5ba0ee. Dreamcast gives those
three definitions at misc.cpp lines 300, 352 and 371. The name for the
seat assignment is provisional. SoD calls it at 0x6815be and the loop
tests at most eight seats.

To reproduce the original prediction, use this tab-separated
`build/icf-native-edits.tsv` **only on the 5a00628db snapshots**.
The source now has these positions. Rebuilding renumbers sections.

```text
move	command.obj	43	44
move	mapcell.obj	126	127
move	misc.obj	65	67
move	singleselectionwindow.obj	387	382
move	singleselectionwindow.obj	449	373
```

**Verified emission.** Reordering those definitions in the four source
files preserved all 901 named COFF bodies and all 434 tracked matches.
With both the compiled and diagnostic orders, all 8,876 contributions
agreed with the predicted sequence by module, symbol, size, relocation
count, selection and target. The keys changed at 47 positions.

The unmodified link changed the winners for 0x51a110, 0x55eda0,
0x5654b0, 0x575a10 and 0x576530. The normalized differences from the
reference went from 2,058,347 to 2,058,083 in `.text`, 5,070 to 4,999
in `.rdata` and 1,888 to 1,853 in `.data`. The one header difference
remained and `.rsrc` stayed exact. The diagnostic link stayed byte-exact.

Replaying the stock comparator on the **diagnostic order** changed five
other winners, 0x48dc10, 0x54c6f0, 0x54cdb0, 0x55f350 and 0x622fb2.
All mapped bodies still fit. The minimum number of winner changes for
that order rose from 121 to 122. The reason for adopting these positions
is their independent agreement across the original builds.

**Inline bodies.** In 239 non-STL game COMDATs with a single SoD
pairing and unique Dreamcast procedure name, 200 have the same emitting
module in all three. In 24, Dreamcast and SoD agree on an earlier
module. Moving each separately to every slot there rules out 22 by
Complete's mapped order. An earlier caller can inline the operation
fully in the optimized build.

The two remaining destructors, `~CGameChatEdit` and `~CChatEdit`,
are in the 0x472890 fold. SoD emits them at 0x41c8b0 and 0x41c8e0
between Activate and SendChat. Dreamcast has them in reverse order
at 0x3220 and 0x3238. Both permutations have the same keys and change
124 winners. Complete stores the two base vtable addresses 0x6423bc
and 0x640e30 at 0x5aac53 and 0x5541ef. The adventure window stores
the derived table 0x63a578 at 0x401ff5. Keep the Windows first emitters
in swapmgr and remote pending evidence that separates their destructors
from their tables.

## A constraint on the first pivot at 5a00628db and 662f540ad

The palette order around the current middle is well supported. Dreamcast
palette.cpp lines 412, 454 and 496 and Loki editor symbols 0x81a8b94,
0x81a8d80 and 0x81a8f70 give AdjustSaturation, AdjustValue and AdjustHSV.
SoD places getSize at 0x5e0a10 between AdjustValue and AdjustHSV.
Its position *within the whole array* is still unknown.

**Conditional exclusion.** At 8,876 entries the middle is slot 4,438,
`TPalette16::getSize`, key (16, 0). The first partition puts 159
entries on the left. All 15 folds with smaller keys are decided there.
Seven choose an impossible location. No permutation confined to the
right partition can change them.

The left scan skips keys at most (16, 0). The right scan supplies the
strictly smaller keys in reverse input order. For this pivot, slot zero
moves to the middle and is larger than the pivot. Only these early
slots pass the left scan without a swap, with 73 the one smaller key.

```text
7 8 49 51 71 73 79 80 83 115 127 143
```

Slot 73 is the (10, 2) exception contribution of `basic_string::_Copy`.
Five more (10, 2) sections belong to CallManager, initImmMouse,
DoDialog, DoDialogDraw and DoQuickView. The libraries supply another
142 smaller entries. Keeping this sequence fixes the small folds even
if the later game keys at or above (16, 0) change arbitrarily, provided
the first pivot and the opening scan stay the same.

As an exclusion experiment, allow any subset of the 13 unmapped
selection-1 entries through slot 143 to be absent. Hold the pivot,
all other early slots in relative order and the smaller-key suffix
fixed. The optional slots are 4, 43, 87, 100, 109, 114, 121, 122,
123, 124, 127, 130 and 140. The 8,192 subsets give 440 distinct patterns of early keys at
or below the pivot. Also allowing the Mac bracket for the cell adjuster
constructor and `restore_cell`, after `set_witch_hut_help_text`, gives
740 patterns in the union. Full qsort replay of each pattern leaves
at least one of the 15 library groups outside its allowed slots.
For this conditional calculation, skip omitted entries in the prefix
and append them immediately after slot 189. This keeps the pivot in
place. All 13 keys pass the right scan there. This is equivalent for
the smaller groups only and implies no source deletion or move.

Thus within those assumptions a change to the middle entry is needed.
If the palette method stays in place relative to its neighbours, let
L and R be net entry count changes before and after it. It remains
the middle exactly when R minus L is 0 or 1. This gives a way to reject
families of array hypotheses without compiling. A different early inline
order, extra exception contributions or a different sequence of small
library members requires revisiting the exclusion.

## Which Dreamcast bodies belong in the Windows array

**Reconstructed.** At 662f540ad, 73 of the 867 unmapped ordinary game
definitions lacked a direct SoD pairing. That alone says little. For
example, the unpaired `iconWidget::initialize` and
`textWidget::initialize` are present at 0x586790 and 0x6cd150 with
changed interfaces. Five others have a different explanation.

| Dreamcast definition | SoD 3.1 unoptimized code | Mac section 0 |
| --- | --- | --- |
| advmgr.cpp 2624, ProcessMapSelect2 | From the end of the ProcessMapSelect switch table at 0x429e85 to set_town_help at 0x42a190, only GetMapExtra, OnSameTeam and searchArray::get_cell | ProcessMapSelect ends exactly where set_town_help starts at 0xae24 |
| command.cpp 860, 866, 888, both HighlightHex overloads and ValidAttackHex | Only 0xcc bytes from the end of SetCombatDirections at 0x4cd6a8 to CheckSetMouseDirection at 0x4cd7f0 | Adjacent at 0x82cb0 |
| command.cpp 1638, GetHexXY | Between ProcessCombatMsg and ResetRound at 0x4ceff0, only InCombatArea and the CEndPlacementPhaseMsg constructor | Adjacent at 0x83e10 |

Complete's ProcessMapSelect returns where Dreamcast line 2558 calls
the second dispatcher. The Dreamcast callers of ValidAttackHex at
lines 757 and 878 and GetHexXY at 1668 belong to the controller code
already excluded from Windows. The two HighlightHex overloads lie in
that same block. Complete's ProcessCombatMsg updates the mouse grid
and chooses the direction from the pointer. The class declarations
remain as recorded by Dreamcast. The evidence concerns emission of
definitions and does not resolve the Windows header text.

Omitting advmgr.obj section 265 and command.obj sections 40, 41, 42
and 54 predicted both new arrays exactly. The two VC6 objects retained
all other 261 named bodies byte for byte and all 167 tracked matches.
The stock link changed 136 winners. Its normalized differences are
2,048,001 bytes in `.text`, 4,695 in `.rdata` and 1,975 in `.data`.
The headers and `.rsrc` match. The diagnostic image is unchanged.

With 8,871 entries the middle is now slot 4,435, `TPalette16::Gray`,
key (224, 8). The first partition puts 6,293 entries on the left.
On the diagnostic order the stock comparator changes 137 winners
relative to 662f540ad and still needs at least 126 changes for the
mapped order. Seven of the 15 small library folds remain incompatible,
including three that were compatible before. The earlier conditional
exclusion for `getSize` no longer describes this first partition.
