# Solving the VC6 fold order offline

[VC6's ICF pass](link-layout.md#fold-survivors) sorts all its code
contributions, including ones later discarded. Which copies win the
sort and where those copies land are separate questions. The map of
the byte-exact diagnostic link gives a target **order**. It often
allows more than one choice of copy.

## The discarded font constructor

With the two [header boundaries](header-boundaries.md) restored,
the last misplaced group was the campaign map destructor. The source
change that resolves it is in [`font::font()`](../../src/ResourceManager/font.cpp).
The [version evidence](../versions/sod-3.1-chs.md#text-entry-and-layout)
supports clearing the payload count after construction of the base
and members. No Western executable examined retains this default
constructor, so the statement is an inference.

The two unmodified LINK runs used the same inputs except for
`font.obj`. In the 8,901-element sort input the only key change was
`??0font@@QAE@XZ` at zero-based index 2,777. VC6 emits a ten-byte
store to `[esi+0x125c]` after the vtable write. The body grows from
94 to 104 bytes. The aligned section grows from 96 to 112 bytes
and keeps eight relocations. LINK sorts the contribution before
discarding it. MSVCRT's unstable sort changes the order of other
entries with equal keys.

All 211 fold groups have the same members. Two selections change.

| Group | Before | With the count |
| --- | --- | --- |
| `campaignbrief.obj`, hero customizations | `~_Tree` at 0x45bfc0 | `~map` at 0x45b140 |
| `game.obj`, `save_vector` | `type_point` at 0x4d2ac0 | `long` at 0x4d2ac0 |

Only the campaign group crosses any of the 6,841 fixed bodies. Its
two copies both have key (112, 9). The new link puts every group at
its retail address and matches the [entire image](link-layout.md#complete-link-result-2026-12-19).
The earlier [reference table](../../config/retail/icf-survivors.tsv)
names a different member in 21 groups. These choices give identical
positions and bytes. The table is useful for identifying groups in
a map and is no longer an input to the link.

### English SoD 3.2 cross-check

We replayed both versions of `font.obj` with the English SoD 3.2
[game context and campaign video reconstruction](#recovering-ordinary-functions-from-the-shared-source).
For 181 game groups we could locate the folded body in that executable
using its callers, tables and cleanup handlers. With the 96-byte font
section, nine selections fall outside their observed positions.
With the 112-byte section, eight of those nine agree and the other
172 stay consistent.

The recovered groups in **English SoD 3.2** are at 0x43c770, 0x45ae20,
0x499b40, 0x4d68a0, 0x50f010, 0x5170e0, 0x54c650 and 0x5586b0.
The call operands at 0x4593db and 0x45adb3 identify 0x45ae20 as the
campaign destructor group. In both projections the remaining difference
is a `std::copy` of hero vectors at 0x48ddd0, identified by 0x489196
and 0x4bda82. The replay picks the const-source overload in `game.obj`
where the original places the group in `customcampaign.obj`.
The SoD result is a simulation. The Complete result comes from a full
byte comparison after linking.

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

## Testing compiled alternatives

Keep a copy of the input objects with the stock snapshot. Use the actual
VC6 output of a source change to supply its complete section order and
sort keys. For example, with `build/before` holding the original
`.obj` files, these two alternatives give four combinations.

```sh
homm3 verify icf-variants build/icf-stock.tsv --objects build/before \
    --variant forcefeedback=build/objdiff/base/forcefeedback.obj \
    --variant hero=build/objdiff/base/hero.obj --tsv build/swaps.tsv
```

Repeated options for one unit are alternatives. The command keeps its
original object as the first choice. Each row gives the minimum number of
fold survivors that would have to change to recover the target order.
`impossible` means even a free choice of every survivor cannot produce
that order. The report names folds that never select any eligible copy.
Two neighbouring folds with individually eligible winners can still be
out of order. The minimum accounts for that case.

The TSV also gives one minimum set of swaps per combination. In
`0x45b140:1397->1380`, LINK chose entry 1397 and entry 1380 would restore
the order at 0x45b140. Both are zero-based slots in the original snapshot,
even when the variant moves an entry. Follow changes in the address and
selected copy when the total stays the same. A one-swap variant may fix
the first address and expose another. Interleaved groups can have more
than one minimum solution.

The snapshot must admit all target addresses before sorting. The
original objects must reproduce its game inputs. The command checks
shared definitions and retained function bodies, including relocation
kinds and targets. It identifies renumbered VC6 local labels by section
and offset. It rejects checksum changes to existing fold members and
potential new byte-identical pairs with the same relocation targets.
Changes in library loads, reachability or fold membership require a new
stock capture. Even zero swaps only predicts survivor order. Compare
the linked executable to establish a byte match.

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
| mapcell | update_shipyards, readShipyardData, readMineData | 5a8530, 5a8850, 5a8900 | 1232e8, 12354c, 1235f0 |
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

## Testing whole families of arrays at 37f39db97

The following experiments use zero-based slots in the 8,871-entry
diagnostic snapshot. Keep the references, mapped bodies, fold groups
and library sequence fixed. The comparator is stock throughout.

### Keeping just one side of the first partition

After swapping the hypothesized middle with slot zero, consider the
two scans. Suppose a prefix contains at most H keys above the pivot
and the rest contains at least H + 1 keys below it. The right scan
cannot reach the prefix. The left scan skips every prefix key at or
below the pivot. Removing those skipped keys leaves the right subarray
unchanged. Reverse the scans and inequalities to keep the left subarray.
Count all optional keys against the bound and only guaranteed keys
towards the reserve.

`--upper` checks folds strictly above the pivot. `--lower` checks those
strictly below it. Equal keys can straddle the pivot. The solver keeps
the chosen pivot for the first partition and replays all later decisions
normally. `--vary-unmapped` permits dropping parents with their associated
sections. `inline` selects the 71 unmapped selection-2 contributions
before the first library. This includes compiler-generated code.

```sh
a=build/icf-probe-platform.tsv
homm3 verify icf-array "$a" --upper 4435 4434 --vary-unmapped inline --enumerate 2048
homm3 verify icf-array "$a" --lower 4433 4443 --vary-unmapped inline --enumerate 2048
```

For `Gray` at 4435 the prefix [1, 6289) has 1,948 possible high keys
against 1,949 guaranteed low keys in the suffix. Only 11 optional
parents remain relevant. Across all 2,048 subsets at least four of
18 larger folds have impossible winners. At 4434, only five parents
remain and 0x54d120 never wins in an eligible slot. At 4433 none of the
71 can change the seven misplaced small library folds.

These are **conditional exclusions**. Each trial permits the selected
first pivot even if the omissions alone would put another key in the
middle. A zero in the histogram only passes the individual slot checks
on that side. The middle, coupled groups and other side still matter.

### What the SoD objects constrain

**Provisional.** Take 57 of the 71 entries as present based on SoD
3.1 unoptimized bodies. These pairings use code, callers and position.
Some are ambiguous. The names come from the rebuilt objects.
There are 33 same-object and eight other-object pairings in the paired
baseline. Ten more same-object candidates have matching code in the
unoptimized comparison at slots 562, 1134, 4256, 4262, 4366, 4367,
5034, 5108, 5532 and 6808. Six template bodies of the anonymous
`t_editor_object` in random_object_placer match after accounting for the
build-specific namespace spelling. Slots 5145–5147 and 5149–5151 are
at 0x62ee60, 0x62ef00, 0x62f1e0, 0x62fcb0, 0x62fd10 and 0x6300a0.

Allow **every subset** of the other 14 entries. This deliberately
overestimates uncertainty. For example, the SoD deleting destructors
at 0x5ce260 and 0x5ce3c0 call 0x5ce2b0 and 0x5ce410 between the two
stream failure constructors and the next helpers.

```sh
set -- 561 1080 3296 3303 4257 4258 4259 4265 4266 4267 5134 5549 6807 7392
homm3 verify icf-array "$a" --lower 4433 4436 4437 --vary-unmapped "$@" --enumerate 16
homm3 verify icf-array "$a" --upper 4434 4435 4439 --vary-unmapped "$@" --enumerate 1024
```

There are ten optional entries before the palette, including two with
one exception section each, and four after. For L and R *omitted*
slots on either side, the original index of the new midpoint is
`floor((8871 - L - R) / 2) + L`. This exhausts the possible midpoints.

| Original slots | Pivot key | Subsets reaching these slots | Side checked | Folds on that side | At least this many impossible winners |
| --- | --- | ---: | --- | ---: | ---: |
| 4433 | 16, 0 | 1 | lower | 15 | 7 |
| 4434 | 512, 26 | 80 | upper | 10 | 6 |
| 4435 | 224, 8 | 872 | upper | 18 | 8 |
| 4436 | 32, 2 | 3,224 | lower | 107 | 54 |
| 4437, 4438, 4441 | 48, 2 | 10,023 | lower | 128 | 64 |
| 4439, 4440 | 80, 2 | 2,184 | upper | 30 | 8 |

The bounds cover all 54 minimum within-module permutations of the
compiled order. In each row they give the same projected keys, members
and eligible choices except for (48, 2). There the 54 permutations
give 54 projected sequences. Replaying all 16 relevant subsets for each
gives a minimum of 64 for 30 permutations and 65 for 24, including
the diagnostic order. Thus none of the 16,384 subsets can give the
mapped order under these assumptions.

### Trying the earlier emission order

Of the 49 same-object candidates, only objecttype has inversions
among these entries. Two offline alternatives keep the diagnostic
order of all mapped bodies. All slot numbers refer to the original
snapshot, with inclusive ranges below.

1. First estimate of SoD order within objecttype, superseded by
   the [throw records](#the-throw-records). Put 4203 before 4248, then
   4256, 4254–4255, 4257–4260 and 4262–4268 together before 4287.
   Put 4288 before 4297. SoD has the string erase at 0x5cb5a0,
   stream read before the failure constructor at 0x5ce1b0 and
   0x5ce220, and the long writer after writeBitset at 0x5cedf0.
2. Also try the earlier emitting objects. Move 3997, 4204, 4211,
   4253, 4287, 4298 and 4363 before 2193, 2128, 48, 671, 2182,
   3231 and 1013 respectively, moving associated sections with their
   owners. Keep 5107 in place. Its SoD pairing names random_object_placer,
   but 0x62bdc0 lies immediately before the two rmg copies at
   0x62be10 and 0x62be70, as in the current array.

With all entries present these alternatives change 63 and 134 winners
and need at least 122 and 118 changes respectively. Varying the same
14 entries still fails for every possible midpoint in each alternative.
The first emitting object depends on optimized callers. These trials
give no reason to move inline definitions in the headers.

## Recovering the losing copies

The map gives every member of a fold the same address. Treating every
mapped function as a fixed point concealed 99 ordinary definitions at
563f01c20. Of the 150 ordinary game definitions in folds, those 99
could never occupy their group's address in any ordered selection.
Bracket them like discarded definitions. Also check the relative order
of copies that can **both** win, since one can hide a misplaced copy
of the same body.

**Reconstructed.** These eight ordinary definitions have the following
positions. The slot numbers are zero-based in either 563f01c20 snapshot.
The last column is the position of the moved body in Chinese SoD 3.1.

| Slot | Definition | After slot | Native neighbours in order | SoD address |
| ---: | --- | ---: | --- | --- |
| 1621 | `type_combat_sub_window::DisableAllButtons` | 1613 | Base rollover buttons, derived constructor | 0x4c0e10 |
| 3059 | `game::CheckHeroConsistency` | 3062 | ProcessOnMapHeroes, TransmitSaveGame | 0x553180 |
| 3570 | `iconWidget::zBufferDraw` | 3573 | GetRealHeight, Draw | 0x586df0 |
| 3657 | `EarlyShutDownSystem` | 3664 | MemError, GameUnsaved | 0x5946a0 |
| 6361 | `slider::onValueChanged` | 6346 | SetState, KeyAccel | 0x68d1a0 |
| 6399 | `soundManager::Main` | 6396 | Close, ResumeSamples | 0x6927e0 |
| 6751 | `type_text_scroller::zBufferDraw` | 6745 | Destructor, Main | 0x6c8d80 |
| 6752 | `type_text_scroller::Draw` | 6747 | Main, refresh | 0x6c8fa0 |

Empty bodies alone make poor identifiers. SoD calls CheckHeroConsistency
at 0x5e62b9 and 0x6daee7 and EarlyShutDownSystem at 0x52c003. Dreamcast
lines 10132, 275 and 4187 and Mac offsets 0xe2410, 0x10c870 and
0x115f68 agree on the game, icon and shutdown positions. Two inlined
file statics in kb.cpp follow the same evidence. LoadGameData follows
GameUnsaved and CheckMem follows HandleRemoteDeadPlayerExit (SoD
0x594730 and 0x595de0, Dreamcast lines 4214 and 4855).

The slider and chat slider tables at slots 0x7cb26c and 0x7caca0
both point through 0x403ee0 to 0x68d1a0. The sound manager slot at
0x7c6d44 points through 0x404bba to 0x6927e0, between Close and the
desktop activation methods in SoD. The scroller slots at 0x7ce508
and 0x7ce50c point to the two empty methods flanking Main. Mac puts
these three bodies at 0x25b66c, 0x25b670 and 0x25b7b4.

**The combat window resolves an ambiguity.** Dreamcast lines 140,
148 and 177 and SoD addresses 0x4c0df0, 0x4c0e10 and 0x4c0f40 put the
base method before the derived constructor. Mac 0x77fc4 ends exactly
at the constructor at 0x780a0. The override at SoD 0x4c13f0 calls
the base through 0x40c78e. Optimized VC6 expands the call, producing
two identical copies. Only the override is between set_rollover and
the placement constructor, where Complete has 0x46bf90. The diagnostic
survivor table therefore selects the override. The stock link needs
no table to make this choice with the current compiled array.

**Verified emission.** Both arrays matched the prediction for all
8,871 contributions. Keys changed at 42 slots. All 869 named COFF
function bodies and all 447 tracked matches in the seven units held.
The unmodified link changed 31 winners. Normalized differences fell to
1,892,596 in `.text`, 4,382 in `.rdata` and 1,961 in `.data`.
Headers and `.rsrc` stayed exact. The diagnostic output was identical
to the preceding one. With diagnostic section order and stock sorting
the minimum changes rose from 126 to 130 while the number of ordered
selections halved to 1,080,721,145,856.

### The resource adapters

**Reconstructed.** In the 041b7a0bf stock array, swap slots 5380
and 5381 (`move resourcemanager.obj 8 6`, where 6 is the section
to insert after). SoD's stdio read and write slots at 0x7c9964 and
0x7c9968 resolve through the incremental link thunks to 0x63ee60
and 0x63eea0. The LOD pair at 0x7c9974 and 0x7c9978 resolves to
0x63eec0 and 0x63ef00. The two read implementations identify the
tables independently of the order of the identical writes.

Complete has both read slots at 0x641138 and 0x64112c pointing
to 0x5590f0 and 0x559110. Both write slots point to 0x559140.
Restoring SoD order leaves only the LOD write in the right gap.
This agrees with the editor placements and Mac's contiguous LOD
pair at 0x151ef4 and 0x151f38. The game still compares the shared
body through the stdio definition. The diagnostic survivor is LOD.

Recompiling this unit kept all 606 named COFF function bodies
byte-identical across the three images (200, 203, 203). All 291
tracked matches held. With the saved library loads, the compiled
stock input agrees with the predicted sequence of keys and symbols
at all 8,871 slots. Stock sorting still picks stdio. The only two
winner changes are at 0x4cef80 and 0x4cf730. This is a replay,
without a new executable comparison.

## Searching order and emission together

`--solve` searches the saved array without invoking CL or LINK. It stops
at the first solution and can write it with `--save-solution FILE`. A
solution reproduces the relative order of every mapped contribution
under the stock sort. The input still assumes the same live bodies,
fold membership and library loads. Source emission and the other
sections of the executable require separate evidence.

1. If all addresses already fit, keep their input order. Otherwise use
   `--enumerate LIMIT` to allow the minimum within-module moves above.
   The limit bounds placement attempts. Exceeding it reports an incomplete
   search. Keep exception sections with their parent through every move.
   All 1,232 associated entries in the 041b7a0bf capture follow their
   parent immediately.
2. `--vary-unmapped` permits omissions. Write `6023+6251` to omit
   both parents or neither, including any associated exception code.
   The parents can be far apart. `--max-drops` counts each such group
   once. `--try-before SRC:DST` gives a folded or
   unmapped inline a second possible first emitter. Keep it where it
   is or emit it before DST, exactly once. This choice takes precedence
   over omission. Use zero-based slots after any `--edits` and before
   minimum moves. Multiple sources for one gap follow argument order.
   The module and section in a saved solution identify the input copy,
   even in a different module's gap.
3. Consider both possible positions together, then constrain exactly
   one to be present. The longest subsequence on this larger array can
   admit extra winners. It cannot exclude a winner of a complete solution
   since every target address still occurs and each can be used only once.
4. For a pivot at slot m in this expanded array of n entries, let L and
   R count omitted slots before and after it. The pivot stays in the
   middle exactly when `L - R` is `2*m - n` or `2*m - n + 1`. Count
   completions by remaining signed weight and omission budget. Moving
   a family switches which copy is omitted. Its weight is the change in
   L minus R, including the exception code.
5. Branch first on choices visible in the cheaper first partition.
   The first impossible winner there rules out all counted completions.
   Reuse a rejection across permutations only with identical projected
   keys, choice positions, target eligibility and midpoint constraints.
   Replay each surviving array in full and check strict address order,
   including interleaved choices. First conflicts depend on the order
   of checking. They identify a contradiction, without assigning blame
   to the function that exposed it.

### Recovering a known change

Start with the 8,876 inputs at 662f540ad. Give each fold the address of
its members in the **unmodified** 37f39db97 map, keeping the earlier
inputs. Allow up to five omissions among all 24 unmapped ordinary bodies
in advmgr and command. Also allow the seven earlier emitters described
above. Of 7,098,240 possible combinations, the first solution omits slots
121, 1711, 1712, 1713 and 1719 and keeps all seven emitters. These are
exactly ProcessMapSelect2, both HighlightHex overloads, ValidAttackHex
and GetHexXY. The resulting 8,871 entries agree with the later capture
by module, symbol, size, relocation count and selection. This recovery
used neither the later input order nor a list of winning copies.

### Complete at 041b7a0bf

Use the compiled order, with target addresses from the diagnostic map.
The [SoD pairings](#what-the-sod-objects-constrain) still name the same
14 uncertain entries. The seven earlier emitters are separate choices.

```sh
a=build/icf-stock-fold-order.tsv
set -- 561 1080 3296 3303 4257 4258 4259 4265 4266 4267 5134 5549 6807 7392
homm3 verify icf-array "$a" --solve --enumerate 150 --vary-unmapped inline --max-drops 3
homm3 verify icf-array "$a" --solve --enumerate 150 --vary-unmapped "$@" --try-before \
    3997:2193 4204:2128 4211:48 4253:671 4287:2182 4298:3231 4363:1013
homm3 verify icf-array "$a" --solve --enumerate 150 --vary-unmapped "$@" --try-before \
    6558:13 5233:13
```

Each row covers the 54 minimum orders. The families overlap. None
produces all 5,508 addresses in order.

| Allowed changes | Trials | Partial sorts |
| --- | ---: | ---: |
| Up to three of 71 unmapped inline families omitted | 3,224,448 | 106,248 |
| Any of 14 omitted, seven earlier emitters varied independently | 113,246,208 | 276,560 |
| Same choices with the first estimate of SoD order inside objecttype | 113,246,208 | 276,560 |
| Any of 14 omitted, either or both chat destructors emitted in adventuremapwindow | 3,538,944 | 7,470 |

For the third row use the [objecttype moves](#trying-the-earlier-emission-order)
in step 1 above. The slot arguments change with the moves.

```sh
for pair in 161:318 334:437 330:334 331:330 335:331 337:335 339:337 340:339 \
            350:340 355:350 356:355 359:356 360:359 362:360 363:362 440:451
do
    printf 'move\tobjecttype.obj\t%s\t%s\n' "${pair%:*}" "${pair#*:}"
done > build/icf-sod-order.tsv
homm3 verify icf-array "$a" --solve --enumerate 150 --edits build/icf-sod-order.tsv \
    --vary-unmapped 561 1080 3296 3303 4276 4277 4278 4283 4284 4285 5134 5549 6807 7392 \
    --try-before 3997:2193 4203:2128 4210:48 4253:671 4287:2182 4298:3231 4363:1013
```

In that family the 552,960 trials reaching `AdjustHSV` at slot 4434
all fail at the 528-byte vector insertion at 0x54d120. Other pivots
expose different conflicts.

The chat alternatives put `~CGameChatEdit` and `~CChatEdit` between
Activate and SendChat. Both belong to the same fold and have identical
keys. Reversing them in this gap is equivalent. At pivots 4437, 4438
and 4441, all with key (48, 2), every trial in the chat family fails
at 0x6143c6. Only the `messages<char>::do_close` copy in xlocale.obj
can occupy that address. The other copies in wiostrea.obj and wlocale.obj
are too early.

### Varying the positions of folded copies

The 041b7a0bf diagnostic array has 635 selection-2 game entries in
folds whose addresses they cannot occupy in that order. Of those,
446 have a single SoD pairing in the same object and 76 in another.
For 54 of the latter the SoD object is earlier. Require a gap between
the nearest paired bodies on either side in that object, with only
associated exception code in between in Complete. This leaves 19
alternatives, including the two chat destructors. Within a gap keep
the SoD order. For example, events has the secondary skill vector size
at 0x52a0e0 before the spell vector constructor at 0x52a190, between
0x529cc0 and 0x52a1e0.

These are **provisional** alternatives. The pairing uses matched code,
call sites and order from the Chinese build. Expanding a call can remove
the need for a copy in the earlier object. Keep all bodies present for
this experiment and include the seven unmapped alternatives as well.

```sh
set -- 6558:13 5233:13 1392:46 1256:49 657:348 669:351 6530:354 662:357 \
       2766:691 3504:1019 4986:1334 2192:1427 2155:1592 5929:1759 4004:2696 \
       3898:2696 6285:3248 4012:3273 5651:4406
homm3 verify icf-array "$a" --solve --enumerate 150 --try-before "$@" \
    3997:2193 4204:2128 4211:48 4253:671 4287:2182 4298:3231 4363:1013
homm3 verify icf-array "$a" --solve --enumerate 150 --edits build/icf-sod-order.tsv \
    --try-before "$@" 3997:2193 4203:2128 4210:48 4253:671 4287:2182 4298:3231 4363:1013
```

**Looking through the first partition.** Seven of the moves cross the
palette. Exactly six put `Colorize` at the midpoint, original slot 4429,
key (848, 23). All folds have smaller keys. In the expanded array with
both positions for each choice, the prefix through slot 8305 contains
every variable entry. The left scan skips them all and the right scan
cannot touch them. Omitting any of them leaves the same exchanges and
the same final pivot swap, with indices shifted by those omissions.

Partition once. The left side has 8,306 entries before choosing positions,
8,280 after. Apply the midpoint equation to that side too, with signed
weights from the new positions. Carry both equations through the count.
The only possible second pivots are original slots 4128 through 4135.
One full replay at each second pivot agreed with every winner checked
on its projected side. This replaces 3,670,016 combinations per order
at `Colorize` with 13,824 partial sorts reusable across orders.

Each command covers 54 × 2²⁶ = **3,623,878,656 trials** in 13,970 partial
sorts. Neither order gives a solution. In both, every trial reaching
slot 4434 fails at 0x54d120 even when the long vector insertion in that
fold can move from ai_player to ai. These exclusions cover the specified
gaps with fixed membership. They leave open changes to the set of
emitted bodies, keys, or callers, and placements outside those gaps.

### A constraint outside the sort

**Provisional RMG input, kept out of the source.** Chinese SoD contains
two 109-byte connection lookups at 0x5f93f0 and 0x5f9480. They call the
const and mutable vector subscripts at 0x623950 and 0x623980 respectively.
The first lookup has no known caller. The two zone arguments at 0x609b22
and 0x609b2c use different getters, 0x609d60 and 0x602fc0. The connection
count at 0x609dc0 reads a const zone and a mutable generator vector.

`connectZones` reads and writes the byte at offset 0xa directly at
0x615b95 and 0x615bfc. Mac has no space for the two
inferred status methods between 0x245bd4 + 0x6e8 and 0x2462bc. The map
item's visited flag does have a setter. Calls to 0x6133a0 pass both one
and zero. Restoring those operations and the shared loop locals reproduces
the 1,889-byte SoD body with 71 calls after masking relocations.

Adding the read-only lookup and removing the two status methods gives
8,870 inputs in a replay using the experimental object and the existing
library loads. All 649 tracked functions in the affected game and editor
units still match. Two independent observations reject this placement.

* The generator deleting destructor at 0x536170 follows the terrain
  destructor pair. Complete puts it first. Of the two insertion gaps that
  restore the address order, one splits the generator constructor from
  its exception code. This leaves only the gap after the exception code.
* The [precompiled header merge](link-layout.md#inferred-choices-in-those-include-blocks)
  puts six terrain initializers before `tryAddObject` and four after.
  Complete has four before and six after. These entries are outside the
  fold array, so even a successful replay could miss this difference.

With the required destructor position, the 54 orders and all 16,384
subsets of the same 14 uncertain families still fail. No new link was
needed. Revisit the source stream ahead of the mask split before adopting
these source changes.

## Which searches the native evidence supports

Slots below refer to the 041b7a0bf stock array, before inserting any
new entries. The seven diagnostic moves affect only selection 2 and
its associated code. They preserve the order of selection 1.

### Keep the ordinary definitions in place

Compare external selection-1 definitions with unique Complete target
addresses in the same object. Match decorated names after stripping
the unit suffix and normalizing the anonymous namespace. Require a
single same-object SoD address in both the paired baseline and the
unoptimized comparison, with method `identical` or `site`. This avoids
using a pairing inferred from order to confirm order. Count pairs
within each object, including nonadjacent pairs.

Of 2,004 definitions in 115 objects with at least two matches,
**43,691 of 43,723 pairs** agree. Five bodies account for all 32
inversions. Allowing all unique baseline pairings and falling back
to unique unoptimized pairings gives 3,084 definitions in 126 objects.
This broader comparison includes pairings based on position. All
82 reversals among 104,143 pairs involve the following seven bodies.

| Slot | Body | SoD call → target | Complete call → target |
| ---: | --- | --- | --- |
| 939 | isCreatureSpellUsefulOnTarget | 4864a8 → 4864d0 | 44781c → 447a80 |
| 1901 | CampaignHeaderPointerLess::operator() | 4ebcad → 4ebcf0 | 483193 → 483240 |
| 4927 | getRmgGuardValue | 612b54 → 612ff0 | 545b76 → 545e00 |
| 6043 | CUpdatePlayerPosMsg constructor | 681ac8 → 681b10 | 5797fa → 579870 |
| 6147 | CNewPlayerUpdateMan::HeaderConfirmed | 680a7c → 680ac0 | 588d96 → 589270 |
| 6148 | CNewPlayerUpdateMan::HeaderRequested | 680900 → 680960 | 588e10 → 5892b0 |
| 6149 | CNewPlayerUpdateMan::PlayerDropped | 681833 → 6818d0 | 5889f4 → 589480 |

The changes are consistent with [emission after the first user](../vc6/emission-order.md).
For example, SoD calls the comparator from a sort template. Complete
calls it twice inside `loadCampaignList` and places it directly after
that function. Complete calls all three player update methods from
`HandleNetMsg` and emits them in Dreamcast definition order (lines
1484, 1492 and 1500). Keep their observed optimized positions.

### The throw records

All 71 unmapped selection-2 bodies have a local reference in the
saved optimized objects. Following references through weak aliases,
vtables, exception records and other helpers reaches 40 unmapped
ordinary parents. The 26 proposed earlier emitting objects have
no reference to the proposed symbol in the optimized input. Varying
their presence or moving them earlier requires a corresponding change
to the calling code or metadata.

The 14 previously uncertain entries all have SoD evidence. Ten
deleting destructors are visible through vtables installed by their
constructors. In slot order 561, 1080, 3296, 3303, 4257, 4265, 5134,
5549, 6807 and 7392, they resolve to 0x464720, 0x494510, 0x567ca0,
0x5684d0, 0x5ce260, 0x5ce3c0, 0x62e280, 0x64aa20, 0x6cd760 and
0x72b5b0. The two stream failures account for the remaining four.

| SoD operation | Throw record | Destructor | Copy constructor |
| --- | --- | --- | --- |
| read at 0x5ce1b0 | 0x7e75b8 | 4258 at 0x5ce2b0 | 4259 at 0x5cf790 |
| write at 0x5ce310 | 0x7e7610 | 4266 at 0x5ce410 | 4267 at 0x5cf7e0 |

The first catchable type of each throw names its copy constructor.
Both copies belong between `_Construct` at 0x5cf730 and the pair
destructor at 0x5cf830 in SoD. The earlier trial placed them next
to their destructors. SoD establishes their order in that build.
Release template emission remains a hypothesis.

### Constrain omissions through the callers

Of 802 paired unmapped ordinary externals, 12 cross a fixed anchor
after setting aside the seven first-use cases. Keep 4814, the
`TRmgObjectPropertiesRef` constructor, because 5137 references it.
The other 11 have no incoming optimized references. Allow them as
possible expansions at all uses. The strongest leads are as follows.

* The traits constructor takes the address of the creature bank level
  constructor (1754) at SoD 0x4d5015, resolving to 0x4d5090. Both
  Dreamcast definitions have line 25. Dreamcast and Mac emit traits
  first, then level. Complete expands the level initialization.
* The message constructors at 6000–6004 and handlers at 6023–6024
  match SoD bodies at 0x66b4c0, 0x681ca0, 0x66b4f0, 0x66b540,
  0x66bb40, 0x6809b0 and 0x680b00. Each follows a caller or a run of
  helpers for that caller. Dreamcast places 6001, 6004, 6023 and 6024
  before their callers (lines 544, 730, 1346 and 1355).
* `CNewPlayerUpdateProc::HeaderRequested` (6023) calls
  `_Construct<t_map_header_request>` (6251) at +0x84. Only this caller
  needs the copy. SoD's other two paths go through allocator::construct.
  Complete's `_Ucopy` and `_Ufill` inline the two DWORD copies at
  0x48dc21 and 0x48dc63. Keep 6023 and 6251 together.
* Separately, the width and height getters in random_object_placer
  (5130 and 5131) have no incoming optimized references. SoD emits
  the pair at 0x630150 and 0x630170 after the templates. Vary them
  together.

**Provisional addition.** Dreamcast newgame.cpp line 337 names the
empty `game::SetupNetPlayerNames()` between `InitNewGame` and
`ShowScenInfo`. SoD retains the same gap at 0x5c5200, 0x5c56a0
and 0x5c56c0. The middle body matches all 19 bytes of `SetupTowns`
at 0x552970. Use that ordinary member's optimized key (16, 0) in a
replay before slot 4162. There is no live Complete address claim.

### Joint replay

Starting with the 041b7a0bf snapshot, the following uses the
recovered adapter order and the corrected SoD stream order. The extra
row uses section -1 only as an identifier in the temporary snapshot.

```sh
awk -F '\t' 'BEGIN { OFS="\t" }
    $8 == "?SetupTowns@game@@QAEXXZ" { size=$3; relocs=$4; selection=$5 }
    $8 ~ /^\?ShowScenInfo@game@@/ {
        print "newgame.obj", -1, size, relocs, selection, 0, "-", "?SetupNetPlayerNames@game@@QAEXXZ"
    }
    { print }' build/icf-stock-fold-order.tsv > build/icf-setup.tsv

for pair in 161:318 334:437 330:334 331:330 335:331 337:335 350:337 \
            355:350 356:355 359:356 360:359 339:456 340:339 362:340 363:362 440:451
do
    printf 'move\tobjecttype.obj\t%s\t%s\n' "${pair%:*}" "${pair#*:}"
done > build/icf-throw-order.tsv
printf 'move\tresourcemanager.obj\t8\t6\n' >> build/icf-throw-order.tsv
homm3 verify icf-array build/icf-setup.tsv --edits build/icf-throw-order.tsv \
    --solve --enumerate 150 --vary-unmapped 43 1754 3387 4162 5131+5132 \
    6001 6002 6003 6004 6005 6024+6252 6025 6164
```

Including the new member shifts all later slot arguments by one.
Varying its presence along with the other 12 choices covers 54 ×
8,192 = **442,368 trials** in **86 partial sorts**. The experimental
RMG object with its destructor restored after section 319 gives the
same trial count in **135 partial sorts**. In the latter input,
subtract one from all slot arguments after 4162.

Neither family needs a full replay. In both, every trial with
`AdjustHue`, `AdjustSaturation` or `AdjustValue` in the middle fails
at 0x50ac00, every `getSize` trial fails at 0x61486d and every
`AdjustHSV` trial fails at 0x54d120. These exclusions depend on the
other emitted entries, sort keys, fold membership and library order.
They do not require any change to the original order of core functions.

### A bound for AdjustHSV

Condition on slot 4434 in the compiled input at 006393d81, with
key (512, 26). All 54 minimum orders give the same sequence of 1,235
game entries above that key and the same eligible winners for the ten
larger folds. The library suffix has 1,314 strictly smaller keys.
The right scan supplies every exchange, even with one more high key.
Any number of changes to game entries at or below the pivot have no
effect on these folds provided slot zero, the pivot, the order of the
higher entries and the library suffix stay fixed.

One unknown entry can be checked without guessing its size. Pack the
key as `(size << 16) | relocs`. Starting just above the pivot, replay
comparisons until the first impossible winner. Each true `unknown <= k`
or false `unknown > k` bounds the interval above by k. Strict upper
bounds end at k − 1. Every key up to the tightest bound takes exactly
this path. Resume at the next key. This includes exact ties.

* Inserting one unmapped high entry in any of 1,236 gaps took 14,824
  intervals. Changing the key of any of the 76 unmapped high entries
  took 818. Removing any one of them also fails.
* For a move, allow each of the 58 folded and five unmapped high
  selection-2 copies to occupy any of the 1,234 other positions. Ignore
  the moved fold entirely when computing eligibility and checking the
  other winners. Even that relaxation fails in all 77,742 cases.

These are exclusions of single changes to the higher entries. A new
caller can change several entries at once. They also leave open
changes to the middle key, library loads or fold membership.

### Reconstructing the lobby classes

**Reconstructed.** Dreamcast's message constructors form a continuous
run in singleselectionwindow.cpp, with the player update classes at
lines 1262–1553. Their short methods belong with the classes. The
map comparisons at lines 890–948 fall between the description loaders
and slider callbacks. Complete's six function objects replace the old
qsort comparisons. The placement of the added version comparison after
its base class is provisional.

With just the message constructors in their classes, VC6 omits exactly
6000–6004. The player update classes account for 6023, 6024, 6163
and 6251. The loss of the last entry confirms the predicted dependency
on 6023. At this point `CEnterNameEdit::OnKeyPress` differs by four
bytes. Keeping the comparison operators in their function objects at
the native comparison site restores all four bytes. Includes and
compiler settings are unchanged. The retained roster constructor and
manager callbacks still come out at their callers.

All 233 tracked functions match. All 439 retained named COFF bodies
agree with their previous bytes. The two link logs reproduce the
predicted snapshots at every one of **8,862** positions. The middle
is now `AdjustSaturation`. Stock sorting on the diagnostic order
needs at least 114 winner changes, down from 132 with the adapters
alone. The stock input still needs seven moves even with free winners.

The combined change since 041b7a0bf reduces normalized stock differences
by 74,479 bytes. The diagnostic image is byte-identical to the previous
diagnostic image. The comparison uses the linked view before the 461
documented post-link byte differences.

| Section | Stock VC6 differing bytes | Diagnostic differing bytes |
| --- | ---: | ---: |
| Headers | 0 | 0 |
| `.text` | 1,819,157 | 0 |
| `.rdata` | 3,736 | 0 |
| `.data` | 1,566 | 0 |
| `.rsrc` | 0 | 0 |
| Total | 1,824,460 | 0 |

### Keeping a template class together across emission rounds

**Reconstructed order, provisional cause.** The
[Chinese campaign groups](link-layout.md#campaign-hero-pools-across-releases)
put the inner hero vector after the hero ID vector and before the
starting options. Apply that order in each of VC6's
[template rounds](../vc6/emission-order.md). The second round moves
six members together, from `capacity` through `_Ucopy`. This puts
them ahead of five folded methods as well as the bitset's `_Tidy`.
Moving just `_Tidy` misses the five methods. A minimum number of
individual moves can exclude the compiler's actual grouping.

These are replay edits on the **stock** capture at 239c398a0. They
also apply after the getter changes below. Use `--edits` with this TSV.

```text
move	campaignwindow.obj	158	92
move	campaignwindow.obj	155	158
move	campaignwindow.obj	174	157
move	customcampaign.obj	844	826
move	customcampaign.obj	904	886
move	customcampaign.obj	906	904
move	customcampaign.obj	907	906
move	customcampaign.obj	908	907
move	customcampaign.obj	909	908
move	customcampaign.obj	910	909
move	customcampaign.obj	969	954
move	singleselectionwindow.obj	752	747
```

In the 8,862-entry replay, the three spans 1461–1482, 2104–2181
and 6248–6255 agree with the saved early-instantiation objects in
symbol, key and selection at all 108 positions. The archived objects
serve only to check emission. The header resize helper and include
changes in that experiment lack native support.

This order is outside the 54 minimum permutations. All 5,508 mapped
addresses fit before sorting. Nine winners differ from stock sorting
on the diagnostic order. For both `AdjustSaturation` and `AdjustHSV`,
the sequence of larger keys and their eligible winners agree with all
54 permutations.

**Conditional bound at 239c398a0.** Keep `AdjustSaturation` at the
middle, key (304, 14), and slot zero fixed. After the opening swap
the prefix through 6733 has 1,752 larger keys. The suffix has at least
1,754 smaller keys. Keep only the larger keys in the prefix and all
728 remaining game entries and 1,400 library entries. This leaves
3,880 entries for the upper partition, with one exchange to spare.
The [key interval search](#a-bound-for-adjusthsv) rejects all 365
single removals of unmapped game entries in that projection, all
50,870 intervals for changing one of their keys and all 268,834
intervals for one insertion in any of 2,481 game gaps. At least one
of the 17 larger folds fails in each case. This bound depends on the
pivot, the other projected entries, fold membership and library order.

### Bitmap and resource accessors

**Reconstructed.** Loki exports seven `Bitmap8Bit` getters at
0x0819649c–0x08196514 and two `TGenericResource` getters at 0x081b4308
and 0x081b4324. It also exports `Bitmap16Bit::GetWidth` and
`Bitmap24Bit::GetWidth` as text symbols at 0x08194e78 and 0x08195f60.
Dreamcast places those last two in the headers at lines 111 and 70.
An exported Loki body alone leaves its Windows source location open.

Chinese SoD keeps unused ordinary definitions. In bitmap8 the return
at 0x494c96 ends `importPCXFile`. Only 0xcc bytes follow through
0x494cff, then the string initializer starts. In genericresource
the destructor returns at 0x567d31, the virtual `getSize` runs from
0x567d50 through 0x567d6b and the initializer starts at 0x567d80.
Both gaps are entirely 0xcc. The nine unused accessors fit the same
in-class convention as their siblings.

The predicted omissions are bitmap8 sections 22, 24, 26, 28, 30, 32
and 34 and genericresource sections 10 and 12. VC6 omits exactly these
in the game. Both editors omit the two resource accessors. All 631
remaining named bodies in the affected objects retain their bytes,
including all 291 tracked ResourceManager functions across the images.
Both link logs reproduce the predicted 8,853 rows. The new midpoint
is `TPalette16::Gray` at slot 4426. Stock LINK changes 140 winners and
differs by 2,049,194 bytes in the linked view, 2,042,397 in `.text`,
4,884 in `.rdata` and 1,913 in `.data`. The diagnostic image is
unchanged. The template grouping above still admits all mapped
addresses and changes 12 stock winners relative to the diagnostic order.

### Reading the original callers

**Terrain.** In SoD 3.1 the constructor, adjacency helper and transition
scan all pass the address of the size at painter +0xc to the same point
methods as the cursor. In the scan there are 25 calls to `x()` and three
to `y()` on that member. The earlier pairing of 0x6c1980 with a width
getter fails on its calling convention. It returns with `ret 4`, adding
the index argument to the pointer from 0x6c2640. All 21 calls in the
scan use the edge-count vector at EBP − 0x20.

VC6 reproduces both images with the point methods, temporary neighbours
and tile constructor. The unused provisional paint-terrain getter had
lost its last caller. Sections 94, 96 and 99 of rmg_terrain disappear
from the game. Both objects retain every other named body byte for byte.

**Empty methods.** Chinese SoD has only 0xcc bytes at 0x4b7939–0x4b796f
between `chooseArrowTowerAction` and `ExperienceValueOfStack`. Mac's
return at 0x71e4c abuts the second method at 0x71e50. Dreamcast puts
`ComputeDamageModifier` there, returning 1.0. Keep its declaration
and exclude the stub from Windows (cmbtmgr section 532). Conversely,
the empty `OnNameSlider` at Dreamcast line 7139 has a counterpart
between `IsHost` and `OnChatWindowSlider` at SoD 0x682500. Keep that
definition even though its previous pairing was missing.

**Window manager.** The nine callers of the save at SoD 0x730c00
all call the fade at 0x730db0. The limits overloads themselves call
these bodies at 0x445cee and 0x445da2. The two gaps up to the fade
and release (0x730d50–0x730daf and 0x731167–0x73125f) contain only
0xcc. Mac has consecutive bodies at 0x20e0f0, 0x20e200 and 0x20e5e0.
The default 33 at 0x20e2b4 and bound 8 at 0x20e548 identify the
`FizzleForwardX` operation. The Windows spelling of the save is
inferred. The earlier pairing by bytes with Dreamcast's non-X save
does not support emitting two save operations.

The four removed winmgr sections are the two additional definitions
47 and 53 and their exception handlers 48 and 54. The 141 other named
bodies in cmbtmgr and 57 in winmgr keep their bytes. Both link logs
agree with the offline prediction at all 8,845 positions.

| Section | Stock VC6 differing bytes | Diagnostic differing bytes |
| --- | ---: | ---: |
| Headers | 1 | 0 |
| `.text` | 2,057,022 | 0 |
| `.rdata` | 5,169 | 0 |
| `.data` | 1,958 | 0 |
| `.rsrc` | 0 | 0 |
| Total in linked view | 2,064,150 | 0 |

Stock's entry point is at RVA 0x21a2c4, 16 bytes late. Its raw file
differs in 2,064,610 bytes. The diagnostic file still differs in 461.
The diagnostic order needs 109 changes to stock winners. The
campaign class order above needs 119.

**Conditional search.** Apply the campaign class moves above, then
insert the [provisional newgame method](#joint-replay) before slot
4152. Try the compiled objecttype order and the throw-record order
separately. For each, use the following arguments on the edited input.

```sh
homm3 verify icf-array build/class-setup.tsv --solve \
    --vary-unmapped 43 1746 3377 4152 4894+4895 5121+5122 5289
```

Keep the two connection methods and the two map dimensions in pairs.
Slot 5289 tests the provisional `setPrimarySkills` boundary. SoD
0x63b5c0 and 0x63b5da, Mac 0x214acc and 0x214adc and Dreamcast
0x11e8ba and 0x11e8ca all show two memory copies. The SoD calls go
straight to 0x761720 for 28 and four bytes respectively.

Seven partial sorts reject all 128 combinations in each order. In
92 of them `AdjustSaturation` or `AdjustValue` is the midpoint. Both
give the same upper partition within each order. At 0x50ac00 only
the spell vector assignment in mapcell can win. The compiled objecttype
order instead selects the integer vector in rmg. With the (304, 14)
pivot fixed, allowing any one of the 362 unmapped game entries in the
upper projection to disappear or change key still fails. The two
orders require 21,806 and 21,802 intervals respectively when the
high keys of the prefix stay above the pivot.

### Recovering a missing size and relocation count

Use the 8,845-entry capture at c5f8a847a with the [campaign class
moves](#keeping-a-template-class-together-across-emission-rounds)
and no insertion. Slot 4422 is `AdjustValue`. Slot 4423 tests a
different first pivot, `getSize`, conditional on it being the midpoint.

```sh
homm3 verify icf-array build/stock.tsv --edits build/class-order-moves.tsv \
    --upper 4422 --key-ranges game
homm3 verify icf-array build/stock.tsv --edits build/class-order-moves.tsv \
    --lower 4423 --key-ranges library
```

Each search varies one unmapped slot, keeping every other key, the
pivot, the references and the fold groups fixed. Use slot numbers for
specific entries, `projected` for visible game entries, or `game` and
`library` for either side of the first archive load. The projection
reserves an extra exchange. A skipped slot can cross the pivot, so
restore it in its original gap after the opening swap. Skipped slots
in the same gap generate identical comparisons. One replay covers all
of them. Intervals include both endpoints in (size, relocations) order
and cover all positive DWORD sizes and WORD counts, even impossible
combinations. Passing the chosen side is only a necessary condition.

**Control.** Use the unmodified link's own map as the reference and
replace one key at a time with a key on the opposite side of the
pivot. Slot 43, `SetAdvWinButtonPalette`, has key (32, 3). The lower
folds restrict it to (32, 2) through (35, 4). For `GrabAndBlur` at
1063 the upper folds allow (1536, 34) and above, including the actual
(1984, 100). For `Flash` at 7436 they allow three disjoint intervals.
The first, (704, 18) through (768, 18), contains the real (736, 36).

**Against Complete.** With the diagnostic map as reference, no single
key change can account for the difference in either objecttype order.
The 17 folds above `AdjustValue` reject every non-pivot slot below.

| Unmapped inputs | Slots | Intervals in compiled order | Intervals in throw-record order |
| --- | ---: | ---: | ---: |
| Game, including the skipped prefix | 1,980 | 88,579 | 83,722 |
| Libraries | 518 | 36,667 | 33,846 |

For the pivot itself a separate full-array sweep rejects all 2,325
intervals in each order. This leaves changes to multiple keys,
emissions, order, fold membership and library loads open.

With `getSize` as first pivot, the 15 smaller folds are particularly
selective. Grouping by gap reduces the 1,981 game slots to 38 searches
and 442 intervals. Only 12 slots pass, all after the last small
exception handler in winmgr and before the first import. They require
(10, 3) through (11, 1). All 6,373 ordinary game sections have sizes
divisible by 16. The only six game sections below 16 bytes are
exception handlers with key (10, 2). No observed game section supplies
the required key. None of the 518 unmapped library entries passes by
changing just its own key.

### Victor contributes to the sort before unused code is discarded

The [Chinese archive](../vc6/victor-library.md#retails-whole-members-in-the-od-sod-31-game-lane-ol-2026-12-07)
supplies optimized VC5 bodies even in the unoptimized game. Pairing
the four remaining bodies by their neighbours and calls gives 191
addresses in increasing order for the 192 Victor entries in the game.
Of those 191, 180 have the same size and relocation count. Four
new pairs close the following gaps.

| SoD 3.1 | Function | Key | Evidence |
| --- | --- | --- | --- |
| 0x7342d0 | `wtavgtwo` | 96, 2 | Row callback passed at 0x734288 |
| 0x740c30 | `convertpaltorgb` | 432, 5 | Called on the two image descriptors at 0x740e84 |
| 0x740de0 | `processPaletteColorImage` | 624, 15 | Dispatch after `lstrlen`, then palette selection and matching |
| 0x741210 | `victorClearBits` | 96, 2 | The two mask tables at 0x7d3530 and 0x7d3538 and a loop clearing whole bytes |

**Reconstructed.** The 1991 WTAVG.C gives the names, arithmetic and
order of the pointer increments. All three functions now match with
relocations masked. The COFF offsets put `Diff` before `Weight`,
matching the stores at 0x73428d and 0x734299 and the reads at 0x7342fd
and 0x7342f6. The palette callback tests for 's' with one and three
arguments. The table operation's three byte pointers support the
interpretation of 's'. Reading the required arguments in those arms
changes its key from (544, 15) to (624, 15). The key matches. The
body still differs, starting with the register holding `szTypes`.

The two captured arrays agree with their respective predictions at
all 8,845 positions. The three changed stock winners are 0x4d00e0
(game to rmg), 0x5089e0 (sacrifice_window to ai_player) and 0x54d330
(overview to rmg). There are still 109 required winner changes on the
diagnostic order. The diagnostic file is identical to the previous
one, with 461 raw differences and none in the linked view. Stock has
2,069,306 raw differences, 2,068,886 in the linked view. Of these,
2,061,912 are in `.text`, 5,096 in `.rdata`, 1,877 in `.data` and
one in the headers.

**Provisional archive replay.** For the eleven different keys,
use the following `--override` TSV with the game capture. The TGA entry
is a separate choice because the [footer data differs](../vc6/victor-library.md#matching-the-archives-bodies-round-4-lane-ok-2026-12-07).

```text
victor.lib(prtimage.obj)	15	1280	69
victor.lib(savejpg.obj)	39	2464	103
victor.lib(savetif.obj)	11	2272	151
victor.lib(savetif.obj)	14	2576	135
victor.lib(savetif.obj)	25	1104	72
victor.lib(savetif.obj)	27	1984	100
victor.lib(savetif.obj)	34	1264	76
victor.lib(savetga.obj)	17	1360	36
victor.lib(savebmp.obj)	4	1248	41
victor.lib(savebmp.obj)	8	544	0
victor.lib(resize.obj)	2	496	14
```

Also apply `drop` to section 16 of `victor.lib(savetif.obj)` in
the replay. In the 4.11 DLL two separate row coders contain the run
loop at 0x411a11 and 0x411b2d. The Chinese strip writer contains both
loops at 0x73b141 and 0x73b471. Only 14 nops separate its end from
`outBits` at 0x73b6b0. VC5 retained an extra copy of the run writer,
then the function `victorTiffPutRun`, in our object. A local macro
probe removed it but left the entire Group 4 row coder out of line.
The run writer is now the `VICTOR_TIFF_PUT_RUN` macro, which leaves no
extra copy (victor-library.md, "TIFF strip writer and bit output").

Use the [seven choices](#reading-the-original-callers) on the campaign
class order with the provisional newgame method. With section 16
omitted, each of the two TGA keys and two objecttype orders needs
nine partial sorts to exclude all 128 combinations. In 116 of 128
cases the first conflict is the spell vector assignment at 0x50ac00.
This tests the archive hypothesis together with those source choices.
The losing inline copies elsewhere remain open.

### Following one fold through the sort

Use the stock capture at b355882a9 with the [campaign class
moves](#keeping-a-template-class-together-across-emission-rounds).
The following search keeps the compiled Victor inputs. Slot numbers
are zero-based **after** applying the edits.

```sh
homm3 verify icf-array build/icf-stock.tsv --edits build/class-order-moves.tsv \
    --upper 4422 --fold-ranks 0x54d120 0x54d330 0x50ac00
```

`--fold-ranks` finds the first sorted member of each requested group
separately. This gives necessary conditions. Even if every group can win
in the right place, they may need incompatible choices.

* Fix the first pivot. For the upper side, consider neighbouring game
  entries whose keys are strictly larger. Stop at a module boundary or
  a larger entry with selection other than 2. Allow disjoint swaps where
  at least one endpoint is unmapped or cannot win in the starting order.
  Omit exchanges of equal keys with the same label. `--keep-pairs I:J`
  excludes a swap. All intervening smaller entries stay in their slots.
  This is a model of changes to the sort input. It does not move source
  definitions, model a whole object rebuild or permit arbitrary permutations.
* Bound eligible winners by admitting every possible position of each
  mapped entry independently. Walk the earlier addresses forward, taking
  the earliest available slot for each. Walk the later addresses backward
  taking the latest. An eligible copy must fit between those two bounds.
* Start each run independently. Resolve alternatives at the opening swap
  and where the two scans meet. Each remaining run supplies or consumes
  a fixed number of exchanges. Follow only the side containing the first
  member. The scans skip equal keys, so ties in an unresolved run stay
  on its side. Distinguish the actual members even among ties. For example
  36 entries have key (528, 2), of which 29 belong to 0x54d120 and two
  to [0x473600](link-layout.md#four-copies-of-the-528-byte-vector-insertion).
* Combine choices where their affected spans overlap in the child.
  Merge equivalent results, carrying their counts and which swaps occur
  in all or any orders. The reported example minimizes swaps for one
  eligible winner. Its full address order can still fail.

#### Reconstructed identities

Trace the callers before treating a
template as having changed modules. In SoD 3.1 the calls at 0x42574e
and 0x425784 pass the address of a temporary pointer and the address
of `advManager::CachedGraphics` at +0xd0. The body at 0x442530 calls
`end` and `insert` at 0x442c90 and 0x442cb0. The latter calls 0x443440.
This identifies the resource pointer vector. The old pairing of 0x443440
with the sprite pointer vector would put its insertion before the object
insertions at 0x55ed20 and 0x55eff0. The sprite path starts at 0x551319
with the vector at +0x1fb90 and goes through 0x5591b0 and 0x55b900 to
0x55f2c0. The hero ID
vector's resize and insertion at 0x4f7600 and 0x4fa030 both call 0x4fa090.
The [shared size operation](link-layout.md#the-campaigns-four-byte-vector-fill)
at 0x4a7980 identifies that vector.

**Conditional results.** With the compiled archive, slot 4422
(`AdjustValue`) is the midpoint. For 0x54d120 all 211,846,546,650,562,560,000
orders of the 42 runs select slot 3959, the map's quest pointers.
This takes 522 partitions and four terminal sorts. The [retail
neighbours](link-layout.md#three-shared-vector-operations-in-the-generator)
require a copy in RMG. Even the relaxed address bound only admits
5057, 5059, 5061 and 5067.

For the provisional archive, append the `savetif.obj` drop from above
to the campaign edits, and use the override TSV without the TGA row.
Also try appending just the `objecttype.obj` moves from the
[throw replay](#joint-replay). Leave out the provisional newgame method.
There are now 8,844 inputs. Both objecttype orders give these same sets
of possible first copies for 0x54d120, with all swaps allowed by the model.
Only 4422 is the real midpoint here. The other rows condition on a
different first pivot.

| First pivot | Possible first copies of 0x54d120 |
| --- | --- |
| 4420 AdjustHue | 53, 2164, 3918, 3959, 3963, 5643 |
| 4422 AdjustValue | 2164, 5644 |
| 4424 AdjustHSV | 53, 682, 3959 |

Two other groups show why applying a shortest example to the source
would be misleading. For this archive and pivot 4422, the following
constraints come from the callers.

* In the compiled objecttype order, 0x50ac00 can win in mapcell only
  with 4336 and 4338 reversed. SoD emits tree insertion at 0x5d1e20
  before iterator vector insertion at 0x5d2270. `TUniqueSet::add`
  at 0x5ce440 inserts into the map before appending its iterator.
  The throw-record order allows a mapcell winner without that reversal.
* In both orders, 0x54d330 can win in RMG only with **both** 3899:3910
  and 6511:6512 reversed. In SoD `loadSeerList` at 0x5a3e30 calls
  `vector<TSeerHut>::resize` at 0x5b0b30. The two black-box readers
  at 0x5a6840 and 0x5a7890 call the skill vector's resize at 0x5af9b0.
  Its count insertion at 0x5b1e70 comes a [round
  later](../vc6/emission-order.md#the-closing-batch-template-instances-2026-12-07-lane-fo-b).
  Optimized `NewfullMap::Load` calls the seer resize and both readers
  call the skill insertion. Keeping that order forces slot 4396 in
  overview. The second pair is the long vector insertion used by
  `HandleCastWallSpell` and the spell tree's `_Insert`.

With `--keep-pairs 3899:3910 4336:4338`, a full sort of one example
for every reported first copy agreed in all 164 cases across 15 folds,
two objecttype orders and pivots 4420 and 4422. The exclusions apply to
these inputs and local exchanges. They leave the source order of the
core functions intact and allow for changes in first emitters, whole
template families, membership and library inputs.

### Combining the seven emission choices with local swaps

Take the [seven choices](#reading-the-original-callers) independently
for both objecttype orders and each of the three archive inputs. The
table gives the number of subsets by first pivot. Slots refer to the
input before adding the optional method or dropping game entries.

| Victor input | 4419 | 4420 | 4421 | 4422 | 4423 | 4424 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Compiled | 1 | 17 | 46 | 46 | 17 | 1 |
| Provisional with either TGA key | 6 | 32 | 52 | 32 | 6 | 0 |

* **684 subsets** put a palette adjustment in the middle. For each
  such pivot, the upper projection skips all seven choices in the
  prefix. They have smaller keys, so they also leave the neighbouring
  pairs and the relative positions of all mapped entries unchanged.
  Slots 4421 and 4422 have equal keys. After the opening swap the left
  scan skips both positions in either case. Run `--fold-ranks 0x54d120`
  on 4420 and 4422 and, for the compiled archive, 4424. All fourteen
  searches fail even without `--keep-pairs`.
* **84 subsets** put `Colorize` or `getSize` in the middle. Exchanging
  two strictly larger keys preserves all first-partition comparisons
  and the entire lower side. At `getSize` every case fails at 0x61486d.
  At `Colorize` the first failure is at 0x6143c6 or 0x60e5e1. All
  copies of these groups are in LIBCPMT. The library order alone
  excludes the winning copies.

This rules out these 768 families with the specified exchanges above
their first pivot. A different first emitter, a change to the set of
keys, or even an exchange across the pivot can affect the result.

### The creature bank's generated constructors

**Reconstructed.** Dreamcast attributes the traits constructor,
destructor and level constructor at 0x714e0, 0x71514 and 0x7152c to
one line, creature_bank.cpp:25. Both class records are forward references.
The line alone cannot establish whether the developers wrote a body.
SoD 3.1 emits the three at 0x4d4fe0, 0x4d5060 and 0x4d5090. The traits
constructor takes the address of the level constructor at 0x4d5015.
Mac places the two constructors at 0x89f90 and 0x89fe4.

VC6 with the SoD flags reproduces the order and all three bodies with
implicit constructors. The old definitions emit the destructor first.
Empty bodies in the classes emit the level constructor before the
destructor. Optimized VC6 expands the level constructor completely.
In the b355882a9 stock array, replace slots 1745–1748 with 1747, 1748,
1745 and set the traits constructor's selection to 2. This also keeps
its exception code with it. Both captured arrays agree at all 8,844
positions. The 38 remaining named bodies and all three tracked matches
in creature_bank hold. The 64 other header readers keep all 7,368
named bodies. The Mac constructor still scores 100% via the generated
claim and the original PEF transition vector.

The unmodified link differs in 1,987,832 raw bytes and 1,987,411 in
the linked view. The latter comprise 1 in the headers, 1,980,629 in
`.text`, 4,890 in `.rdata` and 1,891 in `.data`. The diagnostic file
is unchanged. Stock still needs seven moves even with free winners.
The minimum winner changes under diagnostic ordering rose from 109 to
121. With the campaign class moves the minimum is 123. The new midpoint
is `getSize`, with seven impossible winners in the 159-entry lower
partition. These are all library groups.

### Following an inline from the class to the first user

`icf-native` reads the **stock** objects in response-file order. It
requires their pass-1 input to agree with the snapshot. It also reads
the source index, preprocesses the current includes, resolves the
Dreamcast file for each claimed address and follows direct calls and
function addresses in Chinese SoD. The JSON is bound to the exact TSV.
Recapture when the source or objects change. A loaded search uses only
the two saved files and any requested replay edits.

```sh
a=build/icf-stock.tsv
n=build/icf-native.json
homm3 verify icf-native "$a" --objects build/exe/stock/HEROES3.candidate.objs.rsp --save "$n"
homm3 verify icf-native "$a" --load "$n" --explain 5222 6538
homm3 verify icf-native "$a" --load "$n" --edits build/campaign.tsv --proposals --solve
homm3 verify icf-native "$a" --load "$n" --edits build/campaign.tsv --paired --solve
homm3 verify icf-native "$a" --load "$n" --edits build/campaign.tsv --tails --solve
homm3 verify icf-native "$a" --load "$n" --edits build/campaign.tsv --paired --extra 4 --fuzz 25
```

Here `campaign.tsv` contains the [template round moves](#keeping-a-template-class-together-across-emission-rounds).
Slot numbers are zero-based **after** any moves. The following observations
use 3d75f5f2e. Capture agrees on all 7,444 entries ahead of the libraries.

* **Source order.** Compare DC lines only within the same source and
  original file. Compare the object order with paired SoD addresses and
  unique Complete addresses within the same unit. Exclude templates,
  header bodies, inlines and generated bodies without an authored
  definition. Each count below is a pair of methods of one class.

  | Evidence | Increasing | Reversed | Tied |
  | --- | ---: | ---: | ---: |
  | Dreamcast | 55,335 | 83 | 3 |
  | Chinese SoD | 57,764 | 1 | 0 |
  | Complete | 47,401 | 0 | 0 |

  The 83 reversals involve just four cases. `SetNewPlayerSlot` accounts
  for 68, `readSeerData` for 13. SoD puts these later too, at 0x686cf0
  and 0x5aad40 respectively. Complete and Mac both place `AddBonusIcons`
  before `UpdateBonusIcons`. A `type_func_button` constructor precedes
  the destructor despite the destructor's attribution to an earlier
  line. Dreamcast's code addresses are 0x57cdc then 0x57e7c.
  Keep all four current positions.

  The lone SoD reversal is between `hero::isLevelUpCampaignOverride`
  and `hero::CheckLevel`. Class membership here comes from the current
  source. In SoD, 0x56f2c9 pushes the hero pointer, 0x56f2ca calls
  0x56fb30, and 0x56f2cf pops the argument through `add esp,4`. The
  predicate reads the pointer from the stack. Its older calling
  convention gives no reason to reverse two member definitions.

* **Header definitions.** Compare same-class definition offsets within
  one header with lines in one original header, including definitions
  absent from the sort. Of 538 paired methods, the comparable pairs
  give 4,020 in order and 50 reversed. All 158 pairs for which both
  definitions were identified in the array are in order.

  All 50 reversals are in CSpriteFrame. Four cropped accessors follow
  eleven draw wrappers in the current class. Two hero wrappers also
  follow three other wrappers that Dreamcast puts later. These are
  the two boundaries already recorded in
  [order placements](../../config/source/order_placements.tsv).
  Moving the bodies behind the class affects a campaign editor
  [constant handle](../vc6/handle-period.md). None of these 15 methods
  has its own entry in this game's sort. Any effect on this array
  would have to be indirect.

* **References.** For each external symbol, report emitting objects
  and referencing sections, resolving weak aliases and associating
  cleanup records with their parents. Follow local relocations from
  mapped sections through helpers, tables and exception records.
  Ignore self-references. Of 184 folded inline symbols emitted in
  multiple units, 177 first copies have a path from another mapped
  section. The remaining seven also have incoming local references.
  Keep the original emissions. An earlier definition can still cause
  LINK to discard one during pass 1.

* **Visibility.** Rank the definition header and headers with methods
  of the same class by native file attribution and first expansion
  in the current include graph. The Dreamcast file list gives positive
  evidence of inclusion. The unoptimized SoD call lists can reveal
  users that VC6 expanded in Complete. Indirect calls, unnamed callers
  and release changes limit coverage.

  For instance, Dreamcast attributes both chat destructors to remote.h
  line 489 by name. Both are visible in adventuremapwindow. SoD has a
  direct call from `~CGameChatEdit` at 0x41c8b0 to `~CChatEdit` at
  0x41c8e0. They fit between `Activate` and `SendChat` in that unit.
  In the optimized objects, the first copies are in swapmgr and
  remote respectively. The same source header can account for both
  placements.

* **Unit bounds.** The object in `od_baseline.tsv` owns the function
  in the reconstructed debug build. Assuming the same module order,
  3,747 ordinary pairs in 139 units give nondecreasing unit indices
  in original SoD address order. Use the preceding and following
  anchors to bound the possible units of each callee and caller.
  Of 1,403 paired inline entries, 254 are inside a single unit.
  In 198 cases the debug object's name is outside the permitted
  interval. The bounds resolve 40 of those directly. Another 139
  sit inside the span of matching first copies in just one permitted
  unit. Treat the latter results as provisional. Never use inferred
  assignments to extend the spans.

  For example, the paired `vector<hero>` destructor at 0x4aeb20
  is labeled game.obj. It lies between campaignwindow and castle.
  Campaignwindow is the only one with matching copies on both sides.
  The deleting destructor at 0x4aead0 calls it, and the optimized
  campaignwindow object already emits a copy.

* **Provisional search.** Leave every possible Complete winner in
  place. For a folded loser or unmapped inline, bracket its paired
  SoD address with the nearest two paired addresses in the proposed
  unit. Require an earlier gap, visibility for cross-unit moves and
  a local reference in either build. A caller assigned from the same
  provisional template span alone does not count. `--paired` relaxes
  the last requirement. Each alternative retains the complete family, its
  original keys and fold membership. Keep the SoD order when inserting
  several families at one gap.

  `--solve` explores every subset in the specified binary model.
  `--extra` also admits intervals containing up to that many other
  inline parents. For these, `--fuzz` samples batches with a repeatable
  seed. It prefers DC order within a class and header order between
  classes in the first batch. All subsets within a batch are checked
  with the midpoint solver. Batches can overlap.

The 26 proposals with caller evidence grow to 32 with `--paired`.
Five first-copy proposals now use a different unit from the debug
pairing table. For example, the `bitset<145>` subscript in slot 3107
has /Od address 0x4f7f10 and a caller in customcampaign. Its possible
earlier position is before 2104 in customcampaign, even though its
debug object is game. Both chat destructors enter gap 13 in their
original SoD order.

For the other 19 out-of-bounds owners, intersect the units between
the anchors with the units containing users. In 17 cases a SoD caller
points to one candidate. For two more there is a reference in the
optimized objects. These are weaker leads. A caller in another unit
can also use a body and unobserved callers can be missing.

`--tails` tries those leads. Allow a final family just before the
next unit's first ordinary address if its lower neighbour is the last
parent in the proposed unit. Three methods of `vector<type_artifact>`
fit in one gap before the hero construction helper in campaignwindow.
The copy constructor at 0x4aeff0, destructor at 0x4af080 and assignment
at 0x4af100 use the methods at 0x4af500, 0x4af550 and 0x4af5a0.
The fourth proposal is the `type_dialog_resource` construction helper
at 0x444050, just after the advmgr template group.

| Placement assumptions | Candidates | Subset trials | Partial sorts |
| --- | ---: | ---: | ---: |
| Tight gaps including weak caller evidence | 32 | 4,294,967,296 | 74,000 |
| Tight gaps plus tails with local references | 30 | 1,073,741,824 | 10,480 |
| Up to four intervening inline parents, weak evidence, 25 batches of 18 | 62 | 6,553,600 | 2,190 |

Every trial failed on a projected side of the sort. No full replay
was needed. The first two searches exhaust their respective binary
choices. The third samples alternatives. These sets overlap. They
leave open different keys, membership, late emissions, changes to
which members can win and different library inputs.

### Separating byte twins by the Chinese jump table

The [symbol hash and jump order](od-structure.md#reading-names-from-the-incremental-jump-table)
give an independent check on the emission-order assignment of otherwise
ambiguous byte twins. Refresh only the SoD evidence for the saved array.

```sh
homm3 verify icf-native stock.tsv --load native.json --ilt --save with-ilt.json
homm3 verify icf-native stock.tsv --load with-ilt.json --edits campaign.tsv --tails --solve
```

On the 8,844-entry array the second source of evidence retains all
5,169 previous assignments. Of 679 uniquely corroborated SoD pairs,
364 more are present under the same name in the optimized input.
They add 178 ordinary anchors and 186 inlines. There are now 3,925
ordinary anchors across 139 units. Of 1,589 inlines, 356 are bounded
to one unit by address, up from 254. The reconstructed debug owner
falls outside the bounds in 206 cases. Of these, 41 have a single
possible unit, 146 have provisional bounds from the first copies
and 19 have a single known user unit within the interval.

The campaign order keeps 5,508 addresses feasible before sorting.
With local users and tail placements, 34 binary alternatives give
17,179,869,184 subsets. All fail within 82,832 partial sorts. For
example, every subset with slot 4421 in the middle fails at 0x50ac00. The
result applies to the captured membership, keys and these particular
first-copy intervals. The window and widget sleep names recovered
from the table preserve the seven affected objects' section bytes
and keys. The old snapshot remains usable for these sort experiments.

### Class locations and later emissions

The capture indexes class definitions, including classes whose only
emitted methods are compiler generated. It accepts a unique definition
visible to every emitting unit. For a class defined in a source file,
only that unit can see it. Of 479 previously unlocated inline owners,
309 lead to headers and 164 to source files. Four library operators
and two IFC classes remain outside this index. The latest visible
template argument definition can break ties between possible gaps.
A forward declaration may suffice, so this rank never excludes a gap.

```sh
homm3 verify icf-native merged.tsv --objects merged.rsp --destructors --od-ledger matched.tsv --save owned.json
homm3 verify icf-native merged.tsv --load owned.json --edits campaign.tsv --tails --later --solve --case-budget 30000
```

The input reconstructed from the objects at fb8a55282 has 7,445 game
entries and the previous 1,400 library entries. One new ordinary
function, `game::SetupNetPlayerNames` at slot 4151, accounts for the
entire change in the sequence of modules, sizes, relocation counts
and selection kinds. The [deleting destructor calls](od-structure.md#deleting-destructors)
and refreshed SoD pairs give 3,930 ordinary anchors across 139 units
and 1,879 paired inlines. Address intervals pin 614 to one unit.
The debug owner inferred from the objects falls outside the interval
in 211 cases. With the campaign order hypothesis all 5,508 addresses
are feasible before sorting. The stock sort on that particular input
would need 112 winner changes. This is a prediction from the objects.

`--later` allows a delayed copy where the Chinese positions support
it, without crossing an ordinary definition or leaving the unit.
The 34 earlier and six later choices give 2^40 subsets. The budget
limits side replays per pivot case. A zero budget reports case sizes.
Omit it for an exhaustive run. A deferred case remains open.

With the budget above, only pivot 4419 followed by 4123 stays open.
Those two midpoint constraints admit 118,111,600,640 subsets. When
checking the upper side of the second partition, both positions of
slot 269 give the same adjacent key and fold eligibility. The two
positions of 3180 and the intervening key are all strictly below the
pivot. Either choice gives the same upper side. Both still count
toward the midpoint constraints and would enter any full replay.
This leaves 1,802,240 distinct side replays, each covering 65,536
subsets. An offline replay rejected every one, most often first at
0x5666f0. One sample from each of the 55 possible combinations with
nonzero midpoint weights agreed with the Python sort on the first
impossible winner. The other pivot cases also failed on one side.
This excludes just these placements with the specified campaign
order, membership, library inputs, keys and fold groups.

### Multiple positions for one inline definition

Use the saved object and evidence snapshots. Refresh the Chinese
identities once, then search without loading objects or running LINK.
The positions below are numbered after the campaign edits.

```sh
homm3 verify icf-native merged.tsv --load owned.json --od-ledger matched.tsv --destructors --vectors --save vectors.json
homm3 verify icf-native merged.tsv --load vectors.json --edits campaign.tsv --domains --save-domains positions.json
homm3 verify icf-native merged.tsv --load vectors.json --edits campaign.tsv --domains --solve --max-changes 4 --case-budget 0
```

The last command counts work. Remove `--case-budget 0` to execute it.
The optional limit applies separately to projected and full replays per
pivot case. Counts are assignments and can include equivalent orders.
The full product grows quickly. Use `--max-changes` to bound the number
of decisions that differ from the input, including changes in different
objects or to functions that can already win.

1. Keep each ordinary definition fixed. For every inline parent keep
   the original position, associated records and all supported gaps.
   The Chinese call and definition evidence can put a first copy in
   an earlier unit. A later placement can remain within the same
   inline run. Unlike the binary search, consider every gap between
   the two neighbours unless limited by `--extra`. A position in
   the JSON is the slot immediately following the proposed insertion.
   The parent's own number means leave it in place.
2. Limit local movement at positions where the observed COFF order
   agrees with SoD. For example, the next debug address after slot
   3122 is at 3255. Slots 3123 through 3129 also have later addresses,
   so their order already supports keeping 3122 ahead of them.
   `--relax-order` removes these bounds. `--all-copies` admits other
   recorded emission sites even if the original object has a local
   reference or the site is outside the debug unit interval. The
   section order of each such object supplies its own gap.
3. Keep consecutive methods of the same specialization together
   where their SoD order and proposed destinations agree. Also group
   a caller and callee from the same header if only that caller
   supports the callee in the new unit and both have the same single
   alternative. This groups the three artifact vector methods, two
   path-cell vector methods and the chat destructor chain. These
   groupings are hypotheses. `--independent` separates them.
4. Expand every choice, preserving the original origin of each row.
   Find every occurrence that can lie on a complete increasing path
   through the retail addresses. If only one decision can supply an
   address, discard its alternatives that cannot supply it. A losing
   copy can still affect the sort. Repeat until stable. The JSON
   records the address or intervening slot behind each exclusion.
5. Two moves that pass their individual bounds can still reverse two
   methods by moving both into the intervening gap. For pairs whose
   original order agrees with SoD, exclude these joint choices. In
   `positions.json` each `incompatible` triple lists this group's gap,
   the other group root and its conflicting gap. Enumerate within
   each connected set of conflicts and keep unrelated sets separate.
   The change count still charges every changed decision in the set.
6. Count each choice's contributions before the first and, if needed,
   second pivot. Sum the hidden choices that satisfy both midpoint
   equations and the change limit. If a projected winner cannot lie
   on any complete path, reject all those completions together. Only
   a full sort with one position per parent can establish a solution.

#### Refreshed debug object snapshot

The [vector calls](od-structure.md#vector-insertions) change five
inline identities on the 8,845-entry snapshot. The refreshed input
has 1,880 paired inlines. Of 1,998 inline parents, 516 have 2,177
alternatives before propagation. Agreement on local order removes
1,257, address order removes 444 and three adjacent swaps have two
equivalent descriptions. This leaves 1,769 parents with only their
current position in the model. The other 229 make up 225 decisions,
94 of them with more than two options.

| Changed decisions | Assignments with exactly that many changes |
|---:|---:|
| 0 | 1 |
| 1 | 469 |
| 2 | 108,223 |
| 3 | 16,397,029 |
| 4 | 1,836,537,367 |

All 1,853,043,089 assignments are contained in the earlier run before
the vector corrections with local order relaxed. The groups are the
same, each remaining position was present, and all five parents with
changed identities are now fixed. Consequently the order of multiple
arrivals at one gap is unchanged. The wider run rejected 53,454,337,909
assignments with up to four changes in 2,722,749 projected sorts.
The large cases used a temporary packed-key replay of the same side
sort with the first failing address checked against the Python model
at intervals. No full link was needed.

For example, with pivot 4422 and up to two changes in the wider run,
only two of 599,273 assignments selected the required spell vector
at 0x50ac00. Both moved 2146 before 1584 and 3190 before 258 or
259. Both full array sorts next chose the hero ID resize at 2098
over the required long vector resize at 3261 for 0x4d4aa0. The
second move depended on the incorrect sprite pairing at 0x443440.
Its removal illustrates why even a useful winner change requires
independent source evidence. Five or more decisions, different
emission sites, keys, membership and fold groups remain open.

#### Checked-in debug ledger at 4d6887d09

The six follow-up cleanups preserve the keys, selection kinds, order
and normalized symbol names of all 7,445 game rows. The checked-in
debug ledger gives a different set of pairs from the refreshed object
snapshot. Omit `--od-ledger matched.tsv` above to use that ledger.
Keep results from the two sets separate.

Of 2,238 alternatives for 511 inline parents, 1,299 cross an agreed
anchor, 433 fail address bounds and three describe a swap twice.
This fixes 1,768 of 1,998 positions within the model and leaves
230 parents in 226 decisions. Before enforcing joint order,
379,880 projected sorts exclude all 2,335,757,336 assignments with
up to four changes. The 124 incompatible pairs connect those decisions
into 168 independent sets, reducing that bound to 2,320,890,175.

The distinction matters for the spell vector. With 4422 in the
middle, only 12 of 2,201,284,136 assignments chose the required
`vector<SpellID>::operator=` at slot 3999 for 0x50ac00. All 12 moved
the artifact insertion from customcampaign to combat manager and the
spell insertion from mapcell to events. All also put the point-vector
resize ahead of the artifact-vector assignment. Both game.obj
(sections 824 and 828) and SoD (0x5654c0 and 0x565760) place the
assignment first. The joint order check rejects all 12 without a sort.
This holds for that midpoint and change bound. Other first copies or
changes to the input membership can change the conclusion.

### Bounding the first copy without limiting the number of moves

Use the [campaign edits](#keeping-a-template-class-together-across-emission-rounds)
on the saved stock input. A capture from before individual relocations
were counted needs a refresh from its existing objects for the optional
reference bounds. The rank search itself reads only the saved data.

```sh
homm3 verify icf-native merged.tsv --objects merged.rsp --vectors --save refs.json
homm3 verify icf-native merged.tsv --load refs.json --edits campaign.tsv \
    --domains --solve --rank-bounds 128 --case-budget 100
homm3 verify icf-native merged.tsv --load refs.json --edits campaign.tsv \
    --domains --solve --rank-bounds 128 --case-budget 100 \
    --reference-bounds counts --independent --relax-order
```

For each possible midpoint, project one side of the partition. Keep
each group of dependent moves together. If moving the group changes
the set of rows on this side, or spans more than 128 projected slots,
branch on it. The remaining groups permute fixed sets of rows, including
any exception records. Combine overlapping spans and follow one fold
through [VC6's partitions](#following-one-fold-through-the-sort).
Equal keys can share an identity if both are eligible members, both
are ineligible members, or neither belongs to this fold.

The span controls how the search is divided. No move is excluded by
its length. The midpoint equations count the completions of each
branch. The rank check can admit extra local orders, including ones
that violate a change limit. If **no** eligible copy can come first
even then, reject every completion. A pass leaves the branch open.
A positive case budget also moves oversized products of overlapping
spans into the branch count before expansion. Zero reports counts only.

On the 8,845 rows at d055645f5, without a change limit or a reference
bound, 60, 90 and 30 branches exclude midpoints 4420, 4421 and 4422
respectively. Four more exclude 4419 followed by 4122. Other midpoint
cases remain open. Moving the midpoint earlier than 4420 requires
at least three rows to cross it. Only six decisions can do this.

#### Which original calls could account for an earlier copy

**Conditional.** Of 5,463 emitted inline copies in the optimized
objects, 5,396 have a local incoming relocation. All 67 exceptions
are the same compiler helper at slot zero. `--reference-bounds counts`
keeps the number of non-self relocations to each final address in each
object, including uses discarded later. It allows their names to change.
Reserve one per first copy that cannot leave the object and had a local
user. Repeat as more copies become fixed. The bound leaves unmapped
entries free and does not charge for later discarded copies or for
competing optional arrivals. In the saved domains, `excluded_by_references`
gives the destination unit, address and number of available relocations
before reserving the mandatory copies.

| Earlier copy proposed from SoD | What the optimized input shows |
|---|---|
| Dialog resource vector construction in advmgr | Neither gift handler at 0x406a20 and 0x406bf0 calls 0x5157d0. The object has no reference to that address. |
| Artifact insertion in creature_bank | SoD 0x4d5590 calls through 0x4d5a00. Complete 0x47ae34, 0x47ae6f, 0x47aeaa and 0x47aee3 call the count overload at 0x54d120. No reference reaches 0x422f50 here. |
| Long insertion in ai | The single reference to 0x422f50 at 0x41f253 already supplies the army vector. SoD calls through 0x44fd00 in `find_attack_hexes`. Complete 0x420060 expands that path. |
| Two chat destructors in adventuremapwindow | The single reference at 0x57cd96 to 0x472890 already supplies the derived destructor. |
| Text widget vector destruction in overview | Other vectors also use 0x404140. The count alone permits this move. |
| Point construction in game | Three calls reach 0x404dc0. The count alone permits this move. |

With only the last two moves able to cross the midpoint, the 8,845-row
input fails at 0x422f50 or 0x50ac00 even with 256 independent decisions
and local agreement relaxed. This also holds for all 54 minimum
within-module repairs in place of the campaign edits. Separately, with
the campaign edits, both objecttype orders fail with the compiled
Victor archive, the extra TIFF copy omitted, and the provisional
archive keys with either TGA choice. All these exclusions use fixed
fold groups and the specified reference bound.

With `--all-copies --independent --relax-order --max-changes 1` the
solver also considered later recorded emitters and individual members
of the three inferred groups. All 2,116 assignments failed within 760
projected sorts.

### The seer hut's completion dialog

**Reconstructed.** Dreamcast's `TSeerHut::DoCompletionDialog` at
0x12d1a8 calls the hut's `GetRewardType` at 0x12d758. In Chinese SoD,
`DoSeerEvent` at 0x663c80 calls the reward record's getters at 0x6646c0
and 0x664810 and its payment path calls `giveReward` at 0x6642c0.
Only `GetName` at 0x663ff0 intervenes before reward valuation at
0x664030. Mac passes hut+5 to both getters at 0x169e00 and 0x169e0c
and to `giveReward` at 0x169eb0. The return at 0x169ecc immediately
precedes valuation. Complete 0x573670 checks the offer itself and
converges with the AI path before payment. Its call at 0x573919
also uses the separate reward record.

Keep the two private declarations and the reward-owned methods.
Omit the superseded hut methods. The empty dialog still has a direct
source caller and stays in place. The offline prediction omits
seerhut.obj sections 325, 326 (associated exception code) and 328.
VC6 confirms all three omissions. The other 234 named code sections
are byte-identical and all 136 scored routines remain exact.

The resulting 7,442 game rows agree with the prediction by symbol,
module, selection, size and relocation count. With 1,400 archived
library contributions and the campaign edits, all 5,508 addresses
fit before folding. The minimum stock winner corrections increase from
112 to 115. These are replay results. No executable was linked.

```sh
homm3 verify icf-native hut.tsv --load hut.json --edits campaign.tsv \
    --domains --solve --reference-bounds counts --rank-bounds 128 --case-budget 256
homm3 verify icf-native hut.tsv --load hut.json --edits campaign.tsv \
    --domains --solve --reference-bounds templates --rank-bounds 128 --case-budget 100 \
    --independent --relax-order
```

**Conditional.** With the local counts alone the remaining cases
both require the text widget destruction and point construction moves.
They put `Colorize` (4419) in the middle, followed by either 4123 or
4124. In game.obj the point constructor would need a call to 0x404dc0.
The three existing calls can be accounted for individually.

* The single insertion for `vector<int>` calls `_Construct<int>` twice,
  at 0x422fce and 0x422fe9 in the shared body.
* `type_creature_bank::operator=` at 0x4d4260 copies its artifact
  vector. Its call at 0x4d438b supplies the mandatory first copy of
  `_Construct<TArtifact>`.
* SoD's point allocator at 0x561fe0 has two users at 0x561850 and
  0x5618b0. Their optimized bodies at 0x574ce0 and 0x48d940 have no calls.

`--reference-bounds templates` preserves a callee's identity where
all its callers in the object are identified STL instantiations.
This keeps the two integer calls above. Mixed sites retain the weaker
count bound. With 255 decisions, no change limit, and the local pair
and class constraints relaxed, the remaining midpoints give these
incompatible winners. Numbers are original slots after the campaign edits.

| First pivot | Required address | Required first member | Possible first members |
|---|---|---|---|
| 4420 AdjustHue | 0x422f50 | 351, army insertion in ai | 5045, adventure object type insertion in rmg |
| 4421 AdjustSaturation | 0x50ac00 | 3999, spell assignment in mapcell | 3247, artifact assignment in game or 5116, integer assignment in rmg |

All 54 minimum within-module repairs of the new input also fail at
these two addresses, using the same template assumption. Their 162
individual fold queries reduce to six distinct projected inputs after
identifying equal keys by membership and eligibility.

These bounds depend on the input entries, their keys, available
positions, call constraints, fold membership and library order.
The evidence does not establish a unique original set of object files.

### Complete after the four SoD structure groups

The shared sources at `8c0f70802` change the sort keys of nine unmapped
functions. The `game.obj` copy of `std::copy<TBlackMarket*>` formerly
referenced by `LoadBlackMarkets` disappears. The 7,441 saved game entries
and 1,400 archived library entries retain every mapped key. With the
same campaign moves, all 5,508 addresses fit before folding. The minimum
number of stock winner changes remains 115.

The combined SoD ledger supplies 4,111 anchors in 140 objects. With
`--independent --relax-order --reference-bounds templates --rank-bounds 128`,
both possible pivots (4419 and 4420) conflict at 0x422f50 even with
249 independent placement decisions. The weaker count bound still
leaves pivot 4418 open at splits 4122 through 4125. These results are
conditional on the saved input and the stated caller assumptions.

### Following three gaps in the Chinese objects

The [SoD gaps](od-structure.md#looking-for-missing-definitions) exposed
three changes to the Complete input. These are source reconstructions.
The positions below were read from the compiled objects.

* The header predicate at SoD 0x4edf50 calls the hero vector's `size`.
  This brings the first Complete copy of `vector<THeroID>::size` forward
  six places in campaignbrief. SoD puts it at 0x4a7980, directly after
  the assignment operator at 0x4a7780. A body confined to customcampaign
  leaves it behind `capacity`.
* SoD 0x53be00 has its own incremental-link jump between the byte reader
  at 0x53bd80 and `playerData::load` at 0x53be60. Mac also retains the
  short reader at 0xcc878. External linkage gives Complete a discarded
  (64, 0) contribution at game section 104. `loadLossCondition` still
  expands the reader.
* With the seven request setters back in the class, the terrain map
  destructor and deleting destructor appeared behind `loadObjectPrototypes`.
  Reading the placement interface before the request put both ahead of
  the generator deleting destructor. Reading the request first, followed
  by the placement interface, tile, geometry and progress headers in the
  opening includes of `rmg.h`, restores the sequence at 0x536170, 0x5361a0,
  0x5361b0, 0x5361e0 and 0x536200. The ten terrain initializers still
  split four and six around `tryAddObject`. These constraints support
  the relative positions. The exact include list remains provisional.

The 7,442 game entries and the same 1,400 archived library entries give
8,842 sort inputs. With the twelve existing diagnostic moves all 5,508
mapped addresses fit before folding. The minimum stock winner changes
rise from 115 to 120. No additional moves are needed for the generator.

The 4,113 SoD anchors in 140 objects leave 248 independent choices with
the same relaxed ordering and template bounds. Both possible first
pivots (4420 and 4421) conflict at 0x422f50. Switching to counts alone
admits exactly one additional placement, moving `_Construct<type_point>`
from slot 6263 in singleselectionwindow to slot 3239 in game. That opens
pivot 4419 at splits 4120, 4123 and 4124. The three calls to 0x404dc0
discussed above still account for every reference in game. These are
unresolved branches of the weaker model. No executable was linked.

### Connection lookups and map geometry

The two consecutive SoD searches at 0x5f93f0 and 0x5f9480 call different
vector subscripts. The const overload adds one discarded game COMDAT.
The generator reads and writes the connection flag directly at 0x615b95
and 0x615bfc, eliminating the two unevidenced accessors. The three
position operators now sit with `TRmgMapPosition`. VC6 interleaves the
header and source streams with four terrain initializers before
`tryAddObject` and six after it. The generator and abstract map
destructors also retain their retail order.

The saved array now has 7,441 game and 1,400 library entries. With the
same twelve provisional moves, all 5,508 mapped addresses remain in
order before sorting. The midpoint changes from `AdjustSaturation` to
`AdjustHue`. The minimum number of stock winner changes goes from 120
to 111. These counts describe different partitions.

The Chinese build supplies 4,119 anchors in 140 objects. Keeping their
order, grouping related moves and using `--reference-bounds templates`
leaves 192 variable parents in 191 decisions. With `--rank-bounds 128
--case-budget 100`, pivot 4420 fails at 0x422f50. Pivot 4419 leaves
splits 4123 and 4124 open. The other four splits fail. A separate
`--max-changes 3 --case-budget 2200` replay rules out all 13 and 2,112
assignments in those two open splits respectively. Any solution under
these assumptions needs at least four more decisions changed from the
starting array. Relaxing order and grouping also leaves 4125 and 4126
open. These exclusions apply only to the recorded copies and positions.

### Three typed calls in the overview window

On the same 8,841-entry input, every assignment putting slot 4419 in the
middle needs a local copy of `vector<textWidget*>::_Destroy` in
`overview.obj`. This is the move from slot 5640 in sacrifice_window to
the gap before 4396. The Chinese build has a body at 0x5de6a0 called by
the text widget vector destructor and its insertion routine. In Complete
the four-byte pointer and eight-byte record specializations can share
the empty destructor loop at 0x404140. The receiver distinguishes them.

| Complete call to 0x404140 | Receiver evidence |
|---|---|
| 0x51faf8 | At 0x51fa98 the constructor takes `this + 0x30`, the base window's `Widgets`. It reserves 100 pointers, allocating 0x190 bytes and advancing by four. |
| 0x520c1f | The same constructor takes `this + 0x60` at 0x520c09. It advances by eight and uses the record copier at 0x48dc10. |
| 0x54cc5b | The single-record insertion at 0x54cba0 also advances by eight and calls 0x48dc10. The overview object's reference comes from section 99. |

These account for all three saved relocations. None uses the count
labels at `this + 0x70`. To preserve those callees, and the three game
calls discussed above, use the following options with the saved input,
object metadata and campaign edits.

```sh
--domains --solve --independent --relax-order --reference-bounds counts \
  --typed-references overview.obj:0x404140 --typed-references game.obj:0x404dc0 \
  --rank-bounds 128 --case-budget 100
```

**Conditional.** With 247 independent decisions and no change limit,
only pivot 4420 remains. All layouts fail at 0x422f50. The same result
holds with the shared order and class constraints, template bounds and
only the reviewed overview calls. This eliminates the recorded placement
alternatives under those call constraints. The starting list of emitted
sections, their keys, library order and the twelve provisional moves
remain hypotheses.

### Simultaneous winners

The rank search counts equivalent branches together when their visible
tags, midpoint contributions and change costs agree. If many small moves
overlap, it can first fix the family connecting two clusters. The two
remaining groups can then be evaluated independently. A local exchange
needs only its recipients and the opposite scan's strict keys in reverse
order. The complete sort still decides a proposed solution.

With `--joint-keys N` the solver tests the N distinct fold keys closest
to the pivot on the selected side. For each key the eligible winners must
occur in the same permutation. If the pivot ties that key, replay the
remaining local orders before following either child. A product above
`--case-budget` supplies no exclusion. A surviving case can still fail
on another key or on a constraint relaxed by the projection.

On the 191-decision model *without* typed references, `--rank-bounds
128 --joint-keys 2 --case-budget 5000` brings split 4124 to 960 rank
branches. All fail. The separate queries left 36 of them open.
No single ordering in those branches works for all five folds
with key (80, 0) at 0x434c70, 0x54c120, 0x434680, 0x434ba0 and 0x4d0e10.
The nearest two keys miss the earlier exclusion at 4121. Combining the
two searches leaves only 4123 open without the overview constraint.

### A discarded treasure-group method

SoD 0x622650 supplies a complete group removal routine. Adding it and
recovering the shared boundary and placement helpers changes the saved
game input sequence by one entry when comparing module, symbol, key
and selection. Slot 4966 is now `rmg.obj` section 597,
`removeTreasureGroup`, with key (672, 4). Its presence in Complete is
provisional. The replay uses 7,442 game and 1,400 library contributions.

With the same twelve provisional moves, all 5,508 mapped addresses
remain in order before sorting. The midpoint changes from `AdjustHue`
at 4420 to `AdjustSaturation` at 4421. The minimum number of stock
winner changes rises from 111 to 124 under the new partition.

Repeating the [typed call search](#three-typed-calls-in-the-overview-window)
with the new object references and 4,120 SoD anchors leaves 247 decisions.
The only pivot, 4421, still fails at 0x422f50. The four combinations
of [Victor archive keys](#victor-contributes-to-the-sort-before-unused-code-is-discarded)
using the two TGA alternatives and keeping or dropping TIFF section 16
fail there too, at 4421 or 4420 respectively. These are offline
predictions conditional on the saved fold groups and library order.

### The profiler's discarded code

The [SoD profiler](od-structure.md#the-profiler-between-philai-and-puzzlewindow)
supplies a missing set of inputs. Under Complete's optimized settings,
the saved object adds 13 consecutive entries at slot 4553. They include
the marker constructor's exception handler and five vector helpers.
All three surviving startup and cleanup bodies keep their masked bytes
and relocation sites. The vector has the same address claim.

With the previous library sequence and twelve provisional moves the
8,855 entries still have all 5,508 mapped addresses in order before
sorting. The pivot at 4427 is the deleting destructor for `TPalette24`
with key (48, 2). The minimum number of stock winner changes is 113.
Keeping the sort in release and compiling out just the trace adds four
more entries and gives 127. The HD release's empty report supplies the
evidence for the first form. The counts alone cannot decide between them.

Under the [typed call constraints](#three-typed-calls-in-the-overview-window)
the new pivot leaves the unrestricted rank search open. With the earlier
object evidence updated for the profiler and its references, 250 decisions
remain. Direct partial replay with `--max-changes 1` and no rank bound
rejects all 1,106 assignments, including the starting order. The most
frequent first conflict is the stream-buffer fold at 0x60e5e1. This
result assumes the saved live fold groups and library order.

### The archive cleanup vector

The [SoD archive calls](od-structure.md#the-archive-cleanup-vector)
identify a second four-byte vector specialization. Complete emits four
more COMDATs in `resourcemanager.obj` once they no longer share the
`vector<int>` names. All four fold destinations follow from Complete
itself.

| Operation | Reference | Destination |
| --- | --- | --- |
| Placement construction | 0x55a2af | 0x404dc0 |
| Range destruction | 0x55a2c7 and 0x55a4cf | 0x404140 |
| Size | 0x55a2e6 | 0x423110 |
| Vector destructor | 0x6308f3 in the unwind action at 0x6308f0 | 0x46a650 |

The handler at 0x630908 loads the function information at 0x652790.
Its unwind map at 0x6527b0 identifies the destructor action. This
also accounts for the fourth call outside the ordinary body of `Open`.

With the same saved library order and twelve provisional moves, all
5,508 mapped addresses still fit before sorting. The 8,859 inputs put
the first pivot at 4429, the `TPalette24` constructor with key (80, 2).
The minimum changes to stock winners rise from 113 to 119. With the
same typed references and at most one of the 250 decisions changed,
partial replay rejects all 1,106 assignments. The most frequent first
conflict is now 0x4b6be0. This leaves combinations of multiple changes
and the input inventory open.

### Transferring the SoD graphics cache and jump evidence

The [incremental jump and code references](od-structure.md#resolving-identical-bodies-using-code-references)
give Complete 4,141 SoD anchors in 141 objects, up from 4,127 on the
same array. The graphics cache, message allocator and scroll changes
leave the symbols, section IDs, order, sizes and relocation counts of
all 7,459 game inputs unchanged. Reuse the saved library contributions,
twelve provisional inline moves and the two sets of typed references.
Refresh the SoD evidence with `--od-ledger`, `--destructors` and
`--vectors` before replaying.

| Placement assumptions | Decisions | Maximum changed | Assignments rejected | Partial replays |
|---|---:|---:|---:|---:|
| Independent moves, relaxed common order, reference counts | 253 | 1 | 1,194 / 1,194 | 529 |
| Group related moves, preserve common order and template references | 191 | 2 | 78,109 / 78,109 | 11,185 |

Both searches keep pivot 4429 and most often fail first at 0x4b6be0,
the fold containing `std::runtime_error` and derived destructors. That
identifies an early contradiction. It does not establish that the
destructors themselves are wrong. The second result excludes solutions
with at most two changed decisions under the grouped assumptions.
It leaves other source layouts and omitted inputs open.

### The map readers' old sprite vector

The [Chinese map readers](od-structure.md#resource-disposal-and-map-objects)
identify an omitted specialization in the shared C++. In Complete,
`mapcell.obj` contributes `size` and `erase` for `vector<resource*>` and
loses `_Destroy` for `vector<CSprite*>`. Retail calls from the two
readers reach `0x423110`, `0x54cdb0` and `0x404140` respectively.
The resource specialization of `_Destroy` already occurs in `advmgr.obj`.

Replaying those objects with the same 1,400 library entries and twelve
provisional campaign moves changes 8,859 inputs to 8,860. The first
pivot moves from index 4,429 to 4,430 and still selects the same
`TPalette24` constructor. All 5,508 ordered addresses remain possible.
The minimum stock winner corrections stay at 119. In the Chinese
projection the extra resize and the two retired disposal overloads give
10,501 jumps against 10,468. The first body is 336 bytes late and the
end is 6,880 bytes early. These are object replays with no new link.

### Adventure window palette calls

With the map readers above in place, the [file-local palette
helper](od-structure.md#adventure-window-and-button-palettes) removes
one (32, 3) contribution from `adventuremapwindow.obj` at input 43.
The saved 1,400 library inputs and twelve provisional campaign moves
are unchanged. The array now has 8,859 entries. All 5,508 ordered
addresses still fit before sorting. The first pivot returns to index
4,429 and selects the same constructor. The minimum number of stock
winner changes falls from 119 to 110. Of these, 93 are already forced
in groups below the first pivot.

This measures the effect of the source change on the simulated sort.
The direct SoD calls and the absence of a jump entry independently
support the change. The lower count depends on the rest of the array.

### File-local helpers and the Voronoi source

The [SoD jump table](od-structure.md#file-local-helpers-and-the-map-generator)
identifies a jump for `computeRmgCircumcenter` at 0x726730. With external
linkage its Complete object contributes one additional unplaced entry.
The two file-local predicates keep their positions behind `insert`.

Using the same 1,400 library entries, the 8,860 inputs allow 5,500
increasing addresses before sorting. The twelve provisional campaign
moves bring that to 5,507 of 5,508. SoD's counted outline loops leave
the generator's deleting destructor behind the terrain map pair.
In the array only, moving section 325 of `rmg.obj` just after 319 puts
all three in order. With that thirteenth assumption the first pivot
is at 4,430, still the palette constructor. The minimum is 112 stock
winner changes, including 93 forced below the pivot.

The previous 110 and this 112 depend on different input arrays and
different assumptions. Neither is a distance to an exact executable.
The destructor move has no corresponding source fix yet.

The [campaign callbacks](od-structure.md#campaign-callbacks) change
linkage and explain five local static positions across both builds.
Replaying the Complete objects with those thirteen symbol changes still
gives 5,500 ordered bodies before the provisional moves, 5,507 after
the twelve campaign moves and 5,508 with the RMG assumption. The
conditional minimum stays at 112. SoD incremental jumps and Complete
folding decisions measure different properties of the same input.

### Recovering ordinary functions from the shared source

At 346417fa1, stock LINK needed at least 126 different survivors to
match Complete's map. The link still used the retail object and library
order. Restoring ordinary definitions in six units, the debug guard on
the adventure map scan and three inline terrain helpers brought that
minimum to **five**. The resulting 8,901 inputs pivot on
`TPalette16::get_memory_usage` with key (16, 0). An unmodified
6.00.8447 link selected all 211 predicted winners. Its image still
differs from the reference.

The HD Android 1.1.6 dynamic symbols give strong definitions for all
19 methods below. Dreamcast, Mac and the Chinese SoD image place the
definitions or their first users. Complete expands calls even to later
ordinary definitions. Only `IsLeftHero` retains a standalone body in
the final image. VC6 still writes the other 18 ordinary definitions in
the objects, so they participate in sorting.

| Unit | Ordinary definitions | Independent evidence |
| --- | --- | --- |
| army | `CheckLuck`, `DamageEnemy` | Android 0xc48f9, 0xc9b75 |
| command | `DoSurrender`, `CheckCastleAttack` | SoD 0x4d1660, 0x4d1c10 and Mac 0x85c98, 0x8627c |
| remote | `CGameTransferSmack::DrawCurrentFrame` | SoD 0x63bff0 between `SetPercentage` and `Stop` |
| singleselectionwindow | `OnChatWindowSlider`, `OnFileMenuSlider`, `OnDurationSlider`, `SendChat`, `GetHeroInPos`, `CalcPosition`, `CSingleSelectionNetMsgHandler` constructor | SoD 0x682520 through 0x682660, then 0x684f60, 0x686560 and 0x686970 |
| spells | `Resurrect(SpellID, ...)`, `ShowSpellCastFailure` | Dreamcast lines 4984 and 5041, Android 0x1ea5dd and 0x1e82bd |
| swapmgr | `ExitSwapManager`, `OnChatUpdate`, `IsLeftHero`, `IsRightHero`, `GetOtherHero` | Dreamcast lines 1660, 2140, 2231, 2241 and 2251, SoD 0x6b5e80 through 0x6b6f60 and the two following methods |

The Chinese debug build has a hero location logger at 0x427c90 and
the first `CLogFile::Log` at 0x427ef0. Mac and Dreamcast keep
`advManager::Main` adjacent to `ProcessKeyPress`. Both release builds
first emit `Log` in the combat command code. Dreamcast places it in
command.obj at 0x70ac4 and Mac puts it immediately after
`combatManager::Main` at 0x82798. Guarding the scan with `_DEBUG`
preserves the debug code and recovers that first release copy.

In TerrainPlacement.cpp, making the two cache readers `_getTileNum`
and `_getTileInfo` and the direction adapter `_computeAdjacentDirs`
inline leaves the combined gap test `_isInvalid` ordinary. All 83
game and 83 editor bodies still match, as do the 246 paired debug
bodies. The distinction between the last two getters and the gap test
is supported by the [painter evidence](od-structure.md) and by a second
replay. Replacing the discarded tile read with the ordinary gap test at
its native position takes Complete from 17 swaps to five. In an English
SoD 3.2 replay the same change reduces the number of incompatible choices
among 157 tracked groups from 38 to 11. That replay uses the SoD game
context and campaign video changes, including the additional cleanup
and different sizes of `oldmain` and `DoCampaignWindow`. It only
constrains the shared source.

### The force-feedback exception and the hero table

At five swaps, the remaining groups were 0x41bed0, 0x45b140, 0x515480,
0x533590 and 0x571530. The first, fourth and fifth depend on the order
of two entries in ForceFeedback.cpp. SoD 0x534750 emits the deleting
wrapper of `t_initialize_failure` before the body at 0x5347a0, which
calls its base without writing a vtable pointer. The explicit empty
destructor reversed that order. Restoring the implicit destructor on
its own loses the distinct wrapper required by the vtable at 0x63e60c.
Both exception wrappers then have checksum 0x062bff37 and fold together.

With `/YX` through the standard headers the first wrapper gets four
additional names in its checksum, in this order.

```text
??_Gruntime_error@std@@UAEPAXI@Z
??_Eruntime_error@std@@UAEPAXI@Z
??1exception@@UAE@XZ
??_7runtime_error@std@@6B@
```

Including the terminating zeros gives 0x3d185aa6 for the 48-byte section.
The other wrapper still has 0x062bff37. Stock LINK keeps 0x4b66d0 and
0x41bed0 and needs two swaps. Precompiling all includes changes the
order again. The boundary before the SDK is inferred. The
[static handles](header-boundaries.md#the-forcefeedback-initializer)
give the observed guard order without the classic stream header.

Hero.cpp uses the spreadsheet in `initialize_ballistics_table`
(Dreamcast line 329, Mac 0x0f2048). Reading `textresource.h` ahead of
`text.h` puts the spreadsheet vector's `size` before the widget
templates pulled in by `window.h`. Moving it only as far as the hero
header leaves the original order. In SoD all six reordered copies have
earlier owners in advmgr, adventuremapwindow or artifact. All 208 SoD
and 141 Complete bodies match. Stock LINK now keeps the bitset copy at
0x515480. The one remaining swap is the map destructor at 0x45b140.

### Combining evidence-backed VC6 objects

`homm3 verify icf-variants` accepts a JSON catalog of source edits.
Freeze the unmarked objects alongside the stock `icf-array` snapshot.
Keep the source edits, their compiler outputs and the catalog in
`build/`. Object paths in the catalog are relative to its directory.

```json
[
  {
    "name": "spreadsheet",
    "evidence": "supported",
    "source": "f15d9767b src/Game/hero.cpp",
    "basis": "DC line 329 and Mac 0x0f2048 use spreadsheet rows directly during ballistics setup.",
    "objects": {"hero": "spreadsheet/hero.obj"}
  }
]
```

```sh
homm3 verify icf-variants build/before/array.tsv --objects build/before/compiled \
    --catalog build/changes.json --upto 3 --tsv build/combinations.tsv
```

| Evidence | Treatment |
| --- | --- |
| `proven` | Required in every proposal. Keep the unmodified snapshot as a control. |
| `supported` | Try the source interpretation alone and in combinations. |
| `ambiguous` | Try interchangeable forms consistent with the known facts. |
| `contradicted` | Preserve the reason for exclusion. No object is required. |

The evidence applies to the **edit**. A callee name may be proven while
its header position is ambiguous. A shared header edit must supply all
affected objects together. Changes touching the same unit are alternatives.
To test both, compile their joint source as another entry. Apply overlapping
proven edits before taking the snapshot. The limit counts optional edits,
including ones which worsen the result on their own.

The replay checks pass-one ownership, live code, relocation targets and
possible fold changes. A later SELECT_ANY copy and its associated funclets
can appear or disappear if every choice retains the earlier external
SELECT_ANY winner. A possible change of first owner still requires a new
capture. A discarded function can change the sort even with no change
to a retained instruction. The TSV gives each swap as
`address:selected->needed` using the original snapshot indices. Two
one-swap rows can concern different addresses. Reachability, library loads
and the fold groups still need confirmation from the unmodified linker.

With the five-swap snapshot, the force feedback prefix alone needs two
swaps and the spreadsheet edit alone needs four. Both edits together
leave only `0x45b140:1397->1380`. The five-, two- and one-swap results
also agree with separate stock links.

In the 8,901-entry game capture, the map editor's bitset setter in the
game reader would remove four object sections. Two are copies of
`bitset<9>` proxy operations already selected from armygrp. Only the two
`bitset<48>` sections in objecttype enter the sort. Both the replay
and an unmodified LINK put the campaign fold back between the correct
neighbours and create 118 other crossings. Chinese SoD at 0x5cef10 and
0x5cefb0 and the Loki and campaign-editor readers retain the proxy.
The game keeps that source. Moving only the loop index declaration out
of the for statement shortens the discarded object reader from 928
bytes and 54 relocations to 880 and 52. The executable stays identical.

### Two releases keep the campaign destructors separate

At 0x45b140 Complete retains one body for two destructors of the
hero customization map. The question is whether each path really
existed before folding. CD Projekt's 2002 SoD and Buka's 2003 release
let us follow them separately. Only the map destructor calls `begin`
out of line in these builds.

| Operation | CD Projekt | Buka |
| --- | --- | --- |
| `TCampaignBrief` destructor | 0x45b110 | 0x45acf0 |
| Its call at +0x122 | 0x45b232 | 0x45ae12 |
| `map` destructor, 256 bytes | 0x45b2a0 | 0x45ae80 |
| Call to `begin` | 0x45b317 | 0x45aef7 |
| `begin` | 0x46a900 | 0x45bf40 |
| `map` constructor | 0x45c160 | 0x45bd40 |
| `_Tree` destructor, 240 bytes | 0x45c210 | 0x45bdf0 |

The +0x122 call is the only direct call to entry 1380 in the
8,901-entry Complete capture. All fourteen shared calls to entry 1397
go to the later destructor in both releases. VC6 also emits a call to
the later destructor in the discarded body of `OnNewMapHeaderInfo`.
The serialized receiver itself is shared. At 0x681980 Chinese SoD calls
its constructor (0x681a30), `receive` (0x5c4c00), `SetupOrigData`
(0x542d90) and the message destructor (0x681a70). Mac also ignores the
result of `receive` at 0x181a84. Chinese SoD keeps the earlier and later
bodies at 0x4a63f0 and 0x4a7de0. These callers support both definitions
and their relative order. The later builds use a different STL
implementation, so the two lengths above do not transfer to Complete.
Both Complete sections have length 112 and nine relocations.

### Discarded bodies retained in other Windows releases

The [Simplified Chinese Armageddon's Blade disc](retail-versions.md#chinese-discs-and-chronicles)
keeps four ordinary helper bodies that the Complete linker discards.
English SoD 3.1 keeps a fifth. In each case all bytes outside the COFF
relocation fields agree with the Complete object, including the final
alignment bytes. The call sites below are addresses of the call instructions
in the indicated release.

| Release | Body | Helper | Size, relocations | Calls from |
| --- | --- | --- | --- | --- |
| Chinese AB 2.0 | 0x423cf0 | `type_monster_data::cast_resurrection` | 64, 1 | 0x425f29 |
| Chinese AB 2.0 | 0x4ae940 | `searchArray::mark_enemy` | 96, 1 | 0x4aeca7, 0x4aed79 |
| Chinese AB 2.0 | 0x4fa9f0 | `NewfullMap::placeObjects` | 64, 1 | 0x4f286d |
| Chinese AB 2.0 | 0x59f880 | `swapManager::update_artifact_widget` | 112, 2 | 0x5a01d2, 0x5a01e7, 0x5a01f6, 0x5a0396, 0x5a03a4, 0x5a19a1 |
| English SoD 3.1 | 0x521700 | `TOverviewWindow::ClearButtons` | 96, 3 | 0x5226f2, 0x5228e9, 0x522ace |

The resurrection call goes to `get_resurrection_value` at 0x423c10.
The combat manager pointer is at 0x67e898. The map loop calls the
preceding `PlaceObject` at 0x4fa7f0. That callee has three different
field displacements, all shifted by 0x1170. The overview helper calls
the four-argument broadcast at 0x5ffa90 three times.

In the 8,901-entry Complete capture at ccd57fc9e, changing entry 6609 from two
relocations to one would resolve the campaign fold. The Chinese AB body
has 108 bytes of instructions and four alignment bytes. Both calls,
at +0x46 and +0x60, target `heroWindow::BroadcastMessage` at 0x5eef40.
The first sets an artifact's icon frame. The second shows or hides
the widget. The two calls explain both relocations.
