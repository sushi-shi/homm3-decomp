# Line records: why line numbers move code

Two compiles of the same tokens can give objects whose sections stand in
another order when only the source's line numbers differ. This was the whole
difference between the decomp tree's `rmg` and `objecttype` objects and the
ones compiled from the tree `homm3 clean` writes (lane EXPORTEXACT,
2026-12-19). The cleaner deletes annotation lines and evidence comments, and
nothing else that the compiler sees.

## Mechanism

C1XX writes an info tuple `4f 01 <line>` into the `ex` stream for each
statement ([IL format](il-format.md#44-ex---the-tuple-grammar)). The line is
a small value: one signed byte up to 127, and `80` followed by a word from
line 128 on (`4f 01 33` is line 51, `4f 01 80 88 00` line 136). So every
statement a file has below line 128 makes the stream two bytes shorter than
the same statement at line 128 or later. A line's exact value matters only
on this side of 128. The rule holds after `#line`.

The stream offsets order functions
([function order](emission-order.md#function-order-ascending-offset-in-the-il-stream-2026-12-07)).
Within one stream every body keeps its place whatever the sizes, but a
compile with a precompiled header has two streams on one axis. The header's
bodies keep the offsets the precompiling compile gave them, and the source's
own functions start again at 0. Their interleaving therefore depends on how
many bytes each stream has before a given body, and with it on how many
statements of each file stand below line 128: the precompiled region's
headers for the one stream, and the source, plus the template instances
written at its end, for the other.

## The two objects

Both units were `/YX`: each precompiles its own leading includes. The
preprocessed tokens of the two trees were identical, apart from the `;` that
`SIZE(type, bytes);` leaves in the decomp tree. Put back, those make
`objecttype`'s tokens equal, and its object still moves. The precompiled
region ended at the same declaration in both trees.

Measured at `44df85e8a`. Both objects are the same at `025dff776`, which
added the game's shared precompiled prefix.

| Variant of the decomp tree | `objecttype` | `rmg` |
| --- | --- | --- |
| every annotation call blanked to spaces, line numbers kept | identical | identical |
| the same, and every comment blanked | identical | identical |
| annotation lines deleted, comments kept | the export's order | 2 sections from the decomp tree's order, 14 from the export's |
| the export, with `#line 137` before its line 101 | identical | - |
| the export, with each line's side of 128 restored | identical | identical |

`objecttype` (2 of 648 sections): the export's own stream is 174 bytes
shorter by the end of the source: 154 bytes within its first 10 KB, where
the fifteen slot objects' initializers and `TObjectType`'s constructor
stand within the export's first 127 lines (101 to 133) and past them in the
decomp tree (137 to 169), and 20 more from `TRawOStream::write` (offset
127,707) on. `bitset<48>::set` of the closing batch moves
from offset 70,850 to 70,676. It then comes before the precompiled
`istrstream` deleting destructor (70,798), which it follows in the decomp
tree.

`rmg` (15 of 862 sections): the source's own stream is the same length in
both trees. The precompiled stream is 236 bytes shorter in the export:
116 bytes come from before `GameTime::Elapsed`, 48 from `rmg_point.h`'s
vector operators, 20 from `textresource.h`, 44 from `objecttype.h`'s getters
and 8 from `town.h`. Every precompiled body behind them moves up by that
much against the source's functions:

- the `_$E` initializers of `terrain.h`'s masks move ahead of
  `type_treasure_block::place_treasure`;
- `TTerrainPlacementOp::TAbstractMap`'s destructor (85,610 to 85,374) and
  deleting destructor (85,702 to 85,466) move ahead of
  `t_abstract_random_generator`'s deleting destructor (85,499) and
  `~TObjectTypeTable` (85,677);
- `TRiverOp::TAbstractMap`'s deleting destructor (101,089 to 100,853) moves
  ahead of `place_obstacle` (101,053).

Why only these two of the game's units: a unit is exposed where a
precompiled body and one of its own functions stand within a few hundred
bytes of each other. The decomp tree's order is retail's, and only these two
objects had such a pair whose margin the export's deletions exceeded. The
game's shared `/FIstring /YXstring` prefix (`025dff776`) makes every
reading unit's first 127 lines count against `<string>`'s bodies. At that
tip a third object, `forcefeedback`, moves without the rows (6 sections,
from `std::locale`'s constructor), and the image without them is the same
as before the prefix (`9003dd88...`).

## The rule the export follows

Whether a statement's line is below 128 is a fact of the decomp tree's
layout, not of the original source's: the annotation lines and evidence
comments that put code past line 128 are ours. Retail's order shows only
that the original files had enough lines in the same places. The original
`ObjectType.cpp` had its two slot-trait asserts at lines 58 and 100 and
`setImageName`'s at 160, 169 and 172 (Loki h3maped's assert calls), where
the decomp tree has them at 51, 71, 199, 204 and 207.

`homm3 clean` therefore records, for each generated file, every place where
a code line's side of 128 would differ from the decomp tree's
(`homm3.clean.lines`, `cmake/line-numbers.tsv` in the generated tree: the
file, the line, and the number it has in the decomp tree, after the files'
own `#line` directives). Each row marks a change of side. The export
at `35bbe1ef5` has 315 rows in 315 files. All of them advance the line
number by at most 49.

The reproducible build and `homm3 clean --verify` both use
`cmake/vc6_lines.py` to restore the missing line breaks in temporary copies.
This keeps the matching tree's record widths without inserting directives
in the compiled files. An existing `#line` in the source still resets the
count for the next line. The ordinary build uses the generated files as
they stand.

## Blank lines and `#line` are not the same

A `#line` directive costs the front end memory of its own, so it moves
heap-ordered output (the RTTI groups and end-of-unit batches of
[emission order](emission-order.md), and the order of an object's symbol
table) otherwise than blank lines that give the same numbers. Neither form
reproduces all of that heap, which the decomp tree's annotation calls also
move. Measured at `025dff776`, each form applied to all 317 files:

| | rows as `#line` | rows as blank lines | no rows |
| --- | --- | --- | --- |
| game image (`nix run .#exact`) | `be59a088...` | `be59a088...` | `9003dd88...` |
| game objects identical / equivalent / section order | 176 / 6 / 0 | 171 / 11 / 0 | 169 / 10 / 3 |
| map editor units identical / section order (verify) | 144 / 60 | 151 / 53 | 140 / 64 |
| campaign editor units identical / section order (verify) | 65 / 12 | 63 / 14 | 62 / 15 |
| `h3ccmped:Campaign` | 50 of 1,350 sections | identical | identical |

The game's equivalent objects have the decomp objects' sections and bytes
with their symbol tables in another order; they link to the same image.
At that commit the reproducible build used `#line`.

### A two-byte margin in the map generator

At `35bbe1ef5` the width of the statement records still mattered, and a
new `#line` could also add an extra record. In the export of `rmg.cpp`,
`#line 128` before line 103 put the three bytes `4f 01 7f` at the
start of the source's `ex` stream. Added directives in headers advanced
the other stream by 27 bytes at the deleting destructor. Two functions
then traded places in the object, even though their instructions agreed.

| Body in `rmg.obj` | Matching offset | Export with directives | Export with line breaks |
| --- | ---: | ---: | ---: |
| `TTerrainPlacementOp::TAbstractMap` deleting destructor | 85,798 | 85,825 | 85,798 |
| `vector<type_object_type_link *>` default constructor | 85,800 | 85,803 | 85,800 |

This reversed sections 328 and 329. The game link changed from
`be59a088...` to `30f82da5...`. Restoring the missing line breaks brought
back both the order and every byte of the matching link. The table, source
tokens, compiler switches and linker were identical in both export builds.

## What the rule does not cover

In the editors the front end's heap, and with it the order of RTTI groups,
depends on the line numbers in more ways than this one. Measured at
`025dff776`, each object against the decomp tree's:

| Unit | Generated tree | With the rows as blank lines | Every line number kept |
| --- | --- | --- | --- |
| `h3maped:ArmyDlg` | 4 of 147 sections | identical | identical |
| `h3ccmped:Campaign` | identical | identical | identical |
| `h3ccmped:CampaignDoc` | 30 of 799 | 30 of 799 | identical |
| `h3maped:MapFrameWnd` | 37 of 297 | 29 of 297 | 4 of 297 |

`CampaignDoc` needs line numbers past 128 as well: with every comment and
annotation call blanked it is identical. No single generated file of the
37 it reads, swapped into that tree, moves it, so the effect adds up over
several files.
`MapFrameWnd` moves four sections (from `CWnd::DoDataExchange`) even with
every line number kept and only the annotation calls blanked: the
annotations' macro invocations reach that object by some other route. Not
investigated further. The editors are not built reproducibly, so none of
this reaches the exported game.

Not measured here: whether line records are also behind the renamed fields
that reordered four editor objects' external symbols the same day. A longer
name takes more of the front end's heap, which is a different input.

## Tools

The captures used the temporary files CL writes (`a<n>ex`, `gl`, `sy`,
`in`), hard-linked by inode as they appear in the Wine prefix's temp folder
([runtime link](runtime-link.md)); `gl` function records give each body's
`ex` offset. Scripts in the lane's ignored `build/lane-exportexact/`:
`capture.py` (compile one unit, keep its temporary files), `gl.py` (list
the function records), `blank.py` (decomp-tree variants), `perfile.py` (one
file swapped at a time), `secorder.py` (sections that moved).
