# Deriving a clean source tree

The matching tree carries scaffolding that exists only to prove the source
reproduces retail object code: address claims for three binaries (`VA`,
`DC_ADDRESS`, `DC_LOC`, `MAC_ADDRESS` and their compiler-generated forms), delinker
metadata (`DATA`, `DATA_COMPGEN`, `DATA_COMPGEN_GUARD`, `SIZE`), claim-only
`#if 0 // @carcass` blocks, the Classic Mac reference arms that let
CodeWarrior compile the same files, the clang analysis arms read by the label
tooling, the dual-build enum machinery and the comments that record
reconstruction evidence. `homm3 clean` resolves all of it to what the pinned
VC6 compiler already sees and writes ordinary C++, keeping the comments that
explain the game (see [Comments](#comments)).

```sh
homm3 clean                                   # generate build/clean
homm3 clean --constructs                      # ... and print the construct counts
homm3 clean --comments --sample 20            # ... and the comment decisions, with examples
homm3 clean --keep-offsets                    # ... keeping `// +0x1c` / `// slot 4` layout tags
homm3 clean --verify                          # ... and prove it with VC6
homm3 clean --verify --unit game:csprite --unit h3maped:Army
homm3 clean --publish source-complete-4.0     # commit onto a LOCAL generated branch
```

`homm3 clean` used to delete `build/`; that is now `homm3 distclean`.

The generator lives in `scripts/homm3/clean/` (`source.py` the passes, rule
table and self-checks; `comments.py` the comment classifier; `fallthrough.py`
the break-less `case` markers; `verify.py` the VC6 comparison; `publish.py`
the branch flow; `project/` the files the tree carries verbatim). Keep its rule
table in step with `include/Game/va.h` and `include/Game/platform.h`;
a test fails when either annotation header defines a macro the table does not
cover.

## What it produces

The tree holds every source and header the three pinned images compile:
the game (`config/units.toml`), the map editor and the campaign editor
(`config/units.<image>.toml`), found by following `#include`s from each
unit's source through the image's include roots after the passes below.
The three resource scripts (`homm3.build.resources.SCRIPTS`) are cleaned
like sources. `vendor/` is copied verbatim (its licence notices are
comments) and so is `maps/` (the texts of
Complete's maps, `CONTENT_TREES`), with the project `LICENSE`, a generated `README.md` and
`.gitignore`, the [reader's guide](../../scripts/homm3/clean/project/docs/README.md)
and the build descriptions of [Building the tree](#building-the-tree).
The guide lives under `scripts/homm3/clean/project/docs/`. Its Markdown
pages appear in `docs/` with their directory layout intact. Links there
are relative to the generated tree. Keep the dead-code tables in source
order under their file headings. The exporter links each site to its
cleaned comment when the table's states match the file's sequence of
labels. If a sequence changes, that section keeps just the file link
until the rows agree again. When adding a `Dead in retail` heading,
update the table and totals, then check the links in `build/clean`.

Headers no image reaches are left out. At `94583a2` that is 12 reference headers
(`bitmap8.h`, `crt0dat.h`, `ds_engine.h`, `dxplay_records.h`, `fly.h`,
`genericresource.h`, `global.h`, `keycolor.h`, `onexit.h`, `pegwmain.h`,
`playvideo.h`, `search.h`) plus the three dropped headers.

Counts are sites (files) at `94583a2`, 707 generated files.

| Construct | Becomes | Sites (files) |
|---|---|---|
| `// ...`, `/* ... */` | kept, rewritten or deleted by the [comment rules](#comments); a deleted own-line comment takes its line, another block comment leaves its line breaks, or one space inside a directive | 13,814 units at `a316a05`: 2,240 kept, 3,573 rewritten, 8,001 deleted |
| break-less `case` | `// fall through` added | 17 |
| `VA(addr, size)`, `VA_AT(image, addr, size)` | deleted | 7,086 (362), 110 (15) |
| `VA_COMPGEN(...)`, `VA_COMPGEN_AT(...)` | deleted | 1,847 (246), 39 (9) |
| `DC_ADDRESS(offset, size)` | deleted | 4,321 (177) |
| `DC_LOC(line, size)` | deleted | 4,313 (179), counted later than the rest |
| `MAC_ADDRESS(offset, size)`, `MAC_COMPGEN_ADDRESS(...)` | deleted | 4,119 (153), 54 (16) |
| `OD_ADDRESS(addr, size)` (the /Od SoD 3.1 game's body) | deleted | 224 (45) at `278efb6`, Victor included |
| `DATA(addr)` | deleted | 2,691 (196) |
| `DATA_COMPGEN(addr, name, value)` | `value` | 1,666 (63) |
| `DATA_COMPGEN_GUARD(addr, name, owner)` | deleted | 86 (55) |
| `SIZE(type, bytes);` | deleted with its `;` | 440 (126) |
| `OVERRIDE` | deleted (VC6 has no `override`) | 68 (6) |
| `HOMM3_RELEASE_VERIFY(expr)` | `static_cast<void>(expr)` | 8 (4) |
| `MEMSET(d, v, bytes, i)` | `for (i = 0; i < static_cast<int>(bytes / sizeof(d[0])); ++i) d[i] = v` | 22 (9) |
| `MEMCPY(d, s, bytes, i)` | the same loop copying `s[i]` | 2 (2) |
| `MEMSET_LOCAL(d, v, bytes, n, i);` | `for (int i = 0; i < n; ++i) { d[i] = v; }` | 3 (3) |
| `H3_ENUM_DECODE(name, value)` | `(name)value`, or `(name)(value)` for a compound value | 51 (10) |
| `H3_AT(a, i)`, `H3_IDX(v)`, `H3_ENUM_BEGIN/END/FORWARD/STORAGE/PARAM/RETURN/BITFIELD/STEPPED` | the production arm (`a[i]`, `v`, `enum name {`, `};`, the storage type, nothing) | 0 outside `domains.h` |
| `H3_NATIVE_KEY_CODE(windowsCode, macCode)` | `windowsCode` | 11 (1) |
| `#if 0` blocks (all `// @carcass`) | deleted | 36 (22) |
| `#if` over `HOMM3_TARGET_MAC` | the Windows arm | 39 (23) |
| `#if` over `__MWERKS__`, `__POWERPC__` | the Windows arm (with the CodeWarrior pragmas inside) | 6 (2), 6 (4) |
| `#if` over `__clang__` | the VC6 arm | 3 (3) |
| `#if` over `HOMM3_RMG_HOTFIX` | the retail arm (switch undefined) | 61 (3) |
| `#if H3_STRICT_ENUMS`, `HOMM3_SOURCE_OWNERSHIP` | the VC6 arm | only in `domains.h`, `va.h` |
| `include/Game/va.h` | an empty header with a short note (`STAND_INS`); every `#include` of it kept | 455 includes at `d126b03` |
| `include/Game/codewarrior_prefix.h` | not generated (only `platform.h`'s Mac arm includes it) | 0 |
| `#define` of a rule macro outside those headers | deleted (`H3_NATIVE_KEY_CODE` in `platform.h`) | 1 (1) |
| `#pragma inline_depth`, `#pragma auto_inline` | deleted | 0 today |
| `#pragma pack` | kept | 24 (8) |
| `#ifdef _WIN32`, `#if defined(_MSC_VER)`, `#ifdef min` and other conditionals | kept as written | |
| `__cdecl`, `__stdcall`, `__fastcall`, `__declspec` | kept | |
| string and character literals | untouched | |

`MEMSET`-family arguments keep the macro's parentheses unless the argument is a
single postfix expression, so `MEMSET(&m_t[1], 0, 4 * sizeof(m_t[0]), r)`
becomes `(&m_t[1])[r] = 0` with a parenthesized byte count, and every
expansion parses exactly as the macro did.

The rest of `platform.h` keeps its Windows definitions, including the
identity `LITTLE_ENDIAN_*` byte-order macros the shared loaders call.

## Why it is safe

Every rule reproduces the expansion VC6 performs today when it builds the
matching objects. The generator works on the project lexer's tokens
(`homm3.core.cpp_tokens`): it never reaches into a literal, never joins two
tokens when it deletes a comment, matches balanced parentheses and transforms
macro arguments innermost first.

Conditionals are evaluated with three-valued logic over the resolved
switches only: an arm decided by them is kept or dropped, `#elif`/`#else`
chains are rewritten around the dropped arms, and every other conditional
passes through unchanged. A directive that mixes a resolved switch with
something unknown (`defined(FOO) || defined(HOMM3_TARGET_MAC)`) fails the run
rather than guessing, as does a source `#define` of a resolved switch.

It fails closed on anything else it does not understand: a rule macro with
the wrong argument count or without arguments, an unclassified `#pragma`, a
dropped header still reached through an include, unbalanced conditionals, and
input containing its sentinel byte.

`PATCHES` holds file-targeted literal edits, each with its expected hit count;
any other count, or a patch naming a file that was not generated, fails the
run naming the file. None are needed today.

Two self-checks run after generation and fail the run:

- residue: no rule-macro call, `OVERRIDE`, resolved switch name,
  strict-enum helper (`H3EnumIndex`, ...), include of a dropped header,
  steering pragma or `#if 0` survives in any generated file, counted with the
  same lexer so literals such as `"VA(1)"` and the Windows `SIZE` type do not
  count; and every surviving comment is one the classifier keeps exactly as
  it stands, so the rules are a fixed point (a rewritten comment, read
  again, loses nothing more);
- stranded punctuation: no line reduced to `;` or `,` beyond those the input
  already has, measured as a delta against the comment-free input because a
  lone `;` can be a real empty statement;
- dead code (`dead_code_findings`, on the matching sources of `src/` and
  `include/`): every `Dead in retail (` heading reads
  `Dead in retail (<why>; [SoD 3.1[ /Od 0xADDR], ](confirmed|unconfirmed) in
  Complete):` with `<why>` one of `never read`, `never called`, `never
  reached`, `never used`, `redundant`, `debug build only`, and one stands
  directly above each definition claimed only by `OD_ADDRESS` (no `VA`) and
  each `#ifdef _DEBUG` block (a file-scope `debug build only` heading above a
  definition covers the blocks inside it). `homm3 claim-comments` and the
  full build's claim-comment gate report the same findings over the whole
  tree, and `homm3 build --fast` fails on them in the sources changed
  against HEAD.

Generation also fails closed before any recursive deletion. Output inside
the repository must be a child of `build/`; an existing output directory
must carry the generator's marker from a previous run; a Git worktree, a
symlink, the repository or one of its ancestors is never a valid output.
`--verify` keeps its objects in its own marked scratch directory and refuses
the matching build's state (`build/objdiff`, `gen`, `delink`, `exe`, `pdb`).

## Comments

Each comment is decided as a unit: a run of `//` lines on consecutive lines,
a trailing comment (with the aligned `//` lines under it), or a block
comment. `comments.py` holds the rule table; every decision names the rule
that made it, and `homm3 clean --comments` counts them (`--sample N` prints N
examples of each decision with the rule behind every dropped sentence), so
the table can be reviewed against the tree.

**Whole-unit rules**, in order:

| Rule | Decision |
|---|---|
| trailing an annotation line (`MAC_ADDRESS(...) // order-map`) | dropped |
| inside a directive (not trailing it) | dropped |
| a `//` comment continued onto the next line by `\` | dropped |
| licence or copyright notice | kept verbatim |
| `// namespace` closer, `#endif // GUARD` closer, `----` separator | kept verbatim |
| fall-through marker (`fall through`, `FALLS THROUGH ...`, `no break`) | normalized to `// fall through`, or `// fall through: <explanation>` |
| layout tag at the start (`+0x1c`, `slot 4`; a bare small hex number on a member's line) | dropped, unless `--keep-offsets`; the rest of the tag is classified as below (`// +0x24, defaults to gold` becomes `// defaults to gold`) |
| `Retail bug:` / `Retail quirk:` note | kept, its evidence sentences removed; the sentence that names the bug is always kept |
| `Dead in retail (...):` note (code Complete's source had that retail never runs) | kept like a `Retail bug:`; `SoD 3.1 /Od 0x...` in the heading becomes `SoD 3.1` |
| `SoD 3.1 (replaced in Complete):` note (older behaviour, comment only) | kept like a `Retail bug:`, with its `Complete ...` contrast; a leading `/Od 0x...` becomes `it` |
| a paragraph opened with `Evidence:` | dropped whole |
| `FLAGGED FOR CLEANUP` lever note | its paragraph dropped from the marker on (a heading line ends it); the lever itself is code and stays |
| anything else | sentence by sentence, below |

**Sentences.** The text is split into paragraphs (blank `//` lines), list
items and table rows (indented lines), sentences, and clauses (`;`, ` - `).
Before a clause is judged, evidence inside an explanation is pruned: a
parenthetical that holds evidence (`(h3maped 0x4395c8 stores the word 8)`),
an address phrase (`at 0x699240`), a `docs/` path (the clean tree carries no
docs), an evidence word used as an adjective
(`the retail artslots.txt table`, `the retained TeleportTo call`), a
trailing phrase that cites evidence (`, as in DC 0x44d0c and Mac 0x4a570`),
a leading one (`In DC, ...`), a short evidence label before a colon
(`Inlined into every CreateWin: push the widget ...`) and a leading offset
(`+0x60, the boat animation's current frame`). A clause is then dropped when
it hits an **evidence marker**:

| Marker | Examples |
|---|---|
| address | `0x4d1230`, `0x0057c780` (five or more hex digits) |
| offset | `+0x2c`, `-0x1c`, `@68`, `sp+0x20`, `at 0x5c` |
| dc-path, source-line | `E:\gamedcs\army.cpp`, `army.cpp:4864`, `line 457`, `DC 5410`, `1017..1103` |
| dreamcast, mac, loki | `HD` (a port), `Dreamcast`, `DC` (not an MFC device context), `CodeView`, `LF_ENUM`, `Mac`, `CodeWarrior`, PowerPC mnemonics, `Loki`, `h3maped`, `h3ccmped` |
| retail, build-variant | `retail`, `pinned`, `Complete-only`, `Complete adds ...`, `GOG only` |
| compiler, linker | `VC6`, `/Ob2`, `/Od`, `od:0x...`, `/OPT:ICF`, `codegen`, `COMDAT`, `ICF`, `fold`, `unwind`, `thunk`, `.rdata`, `RTTI`, `vtable`, `foo.obj` |
| inline | `inline`, `inlined`, `expands`, `out of line` |
| register | `EAX`, `[ebp+8]`, an instruction in backticks, `jump table`, `CFG`, `epilogue`, `thiscall`, `ret 8`, `ABI` |
| score | `97.8723%`, `MAX`, `CUR`, `scores 93`, `byte-exact`, `residual` |
| process | match outcomes (`Exact in both images`, `keeps it exact`, `is flat`, `lowers six functions`, `reproduces all 83 bytes`), `probe`, `measured`, `lever`, `FLAGGED`, `budget`, `claim`, `proves`, `evidence`, `recovered`, `provisional`, `canonical`, `retains`, `role-derived`, `source order`, `TODO` |
| native-name | `original name` (a bare `Original: Name.` sentence is kept), `?Turn@@QAAX_N@Z`, `_N`, `symbol name` |
| annotation | `VA`, `DC_ADDRESS`, `MAC_ADDRESS`, `DATA_COMPGEN`, `DC_LOC`, `@carcass` |

A clause that hits none is an explanation (or a tag, at five words or
fewer) and is kept, except that:

- the rest of a sentence that opens with evidence is dropped (`DC records it;
  the hero uses it`), unless the opening was a bare location;
- a piece that opens with a connective (`Both`, `Then`, `Also`, ...) after a
  dropped piece, or with a pronoun (`It`, `This`, `Their`, ...) when short, is
  dropped as its continuation;
- an instruction to the matcher (`Keep ...`, `Preserve ...`, `Do not ...`)
  is dropped;
- a sentence that lost clauses and keeps fewer than three words is a stub
  (`CampaignEditor.rc.`) and is dropped;
- a table whose rows were partly dropped is dropped whole;
- a **dense** paragraph, with at least two dropped sentences and more dropped
  than kept, keeps only its lead: the run of kept sentences it opens with
  (after any location notes such as a Dreamcast path or an offset). The
  scraps after the evidence explain the evidence;
- an indented table row made only of hex numbers is an address dump.

The three keep headings (`Retail bug:`, `Dead in retail (...):`, `SoD 3.1
(replaced in Complete):`) are never broken across lines, and one that opens
a source line still opens a line after rewrapping, so `grep -rn` finds
every note. The dense-paragraph rule never drops a heading's sentence.

An explanation whose colon introduces its evidence keeps the part before
the colon (`The eighteen combat hero animations, indexed [townType][sex]:
DC's ?sCmbtHero... is a [][2] table` keeps the first half).

A unit kept whole is written as it was. A rewritten unit keeps every
unchanged paragraph, list item and table row as written and rewraps the rest
at the unit's own width (at least 72 columns); a trailing comment stays on
its line.

**Fall through.** After the other passes, `fallthrough.py` marks every
non-empty `case`/`default` arm whose statements can complete normally with a
`// fall through` line after its last statement, at that statement's indent,
unless a comment between them already says so. The analysis is the "can
complete normally" rule on the lexer's tokens: `break`, `continue`,
`return`, `goto` and `throw` end a path, `if` completes when either branch
does or it has no `else`, a nested `switch` completes unless it has a
`default`, no `break` and an unreachable end, and loops complete unless
infinite. An arm it cannot judge (`try`, inline assembly, an infinite loop)
is left unmarked, as is a switch holding a preprocessor directive, a label
that shares its line with code, and a label nested inside another statement
(Duff's device in `cspriteframe.cpp`, the hall and castle labels inside
`if` blocks in `townmgr.cpp`). Against `clang -Wimplicit-fallthrough` on the
300 units clang parses at `189d5e4`, the markers cover every warning but
those nested labels, and add three genuine ones clang does not report
(`if (key != ESCAPE) break;` arms in `spells.cpp`).

## Choices

- **Enum domains** (`H3_ENUM_*`, `H3_AT`, `H3_IDX`, `H3_ENUM_DECODE`): the
  production integer arm. The strict arm needs C++20 (`enum class`, `using
  enum`, storage proxies), which VC6 cannot compile, so a strict tree could not
  be verified against retail. Like HoMM2's typed branch, a strict variant is a
  later step for a modern build.
- **`OVERRIDE`**: deleted, its VC6 expansion. `override` is a C++11 keyword;
  write it back when the tree gains a modern build.
- **`HOMM3_RELEASE_VERIFY(expr)`**: `static_cast<void>(expr)`, its expansion
  in both arms; the expression is still evaluated.
- **`MEMSET`/`MEMCPY`/`MEMSET_LOCAL`**: expanded to the counted loops they
  are. Replacing them with `memset`/`memcpy` changes the generated code and is
  a later, deliberate step.
- **`HOMM3_RMG_HOTFIX`**: resolved to the retail arm (switch undefined), so
  the tree behaves as retail, undefined behaviour included. The alternative,
  keeping the sanctioned opt-in switch and its arms, is equally
  retail-identical by default; that is a decision for the project
  (docs/reference/rmg-undefined-behavior.md).
- **`H3_NATIVE_KEY_CODE`**: the Windows key code; the tree is the Windows
  program.
- **`va.h`**: written as an empty header, and every `#include` of it kept.
  VC6 gives every header it opens a symbol handle
  ([handle order](../vc6/handle-order.md)), while the annotation macros,
  defined or invoked, cost none. Without `va.h`'s handle every later handle
  of a unit is one lower: `TCampaignBrief::TCampaignBrief` and Victor's
  `victorClearBits` are register-allocated differently
  ([period-64 effect](../vc6/handle-period.md)), `resourcemanager` and
  `random_object_placer` emit their sections in another order, and the
  `$SG`/`$L` counters of 131 more game objects move (measured at
  `d126b03`). The empty header is part of the
  matching tree's compiler state, not a recovered original header.
  `codewarrior_prefix.h` is not generated: only the Mac arm of `platform.h`
  includes it.
- **`_WIN32` and `_MSC_VER` conditionals** stay: they are ordinary
  compiler-defined portability tests that select the same arm under VC6, and a
  later modern build may need them.

## Verification

`homm3 clean --verify` compiles every unit of the three images twice, once
from the matching tree and once from the generated one, exactly as the
matching build compiles it (`homm3.core.cc_wrap`): the unit's manifest
profile and compiler, its source under the spelling CL is given there
(`retail_source.presentations`: retail's path, its directory, or the
checkout under `C:\Dev\Heroes 3 Exp 2\`), each include directory under its
fixed spelling (`config/retail/include-paths.tsv`) and the headers retail
kept beside the source (`header-paths.tsv`), all symbolic links in the
worktree's Wine prefix, with the clock frozen at the unit's second. Each
object gets a precompiled-header file of its own (`cc_wrap.precompiled_header`;
a `/Yc` object writes its project's shared one before any `/Yu` object
compiles): parallel `/YX` compiles sharing the default `vc60.pch` used to
crash CL (C1001 in `<exception>`) in both trees. The matching side is
therefore the matching build's object, byte for byte.

Both sides are copied in turn to the same staging directory,
`build/clean-verify/tree`, and compiled from there into
`build/clean-verify/<image>/{matching,clean}/`. Both sides are compiled
fresh, so the matching build's stale or newer objects never decide the
verdict, and its objects under `build/` are never touched; the prefix's
links are restaged by the next ordinary compile. Units compiled from
`vendor/` are copied verbatim and are not compiled. A full-tree run refuses
to start while a landing holds the repository lock (`homm3 land --status`);
`--unit [IMAGE:]UNIT` selects units and always runs. Failed compiles are
retried one at a time, because VC6 under Wine fails silently under load. A
full run also compiles the generated `src/Game/heroes3.rc` with the pinned RC
and gates every payload against the retail `.rsrc` (`homm3.build.resources`).

Each object pair is reported in `report.tsv` as:

- `identical`: equal bytes once the COFF header timestamp is masked;
- `equivalent`: every section's bytes, flags and relocations, the order of
  the sections and the symbol set are equal, once VC6's one running counter
  (`$SG1234`, `$L5678`, `_$E28` initializers, `$S12` local-static suffixes)
  is compared by rank, with literals and local data matched by content, and
  symbol-table order is ignored;
- `section order`: equivalent but for the order of the sections. LINK lays
  out an object's sections in that order, so the linked image differs;
- `data placement`: the code sections are exactly equal and every datum has
  the same contents and relocations, but static data sits in a different
  order inside `.data`/`.bss` (VC6 orders it by decorated name);
- `different`, naming each differing section.

The run fails unless every object is `identical` or `equivalent`. An
anonymous namespace's number (`?%C:\...\a.cpp1334815906@`) is still masked
in the comparison, but with both sides under one spelling and one frozen
second it no longer differs; `--control` (the matching tree twice, the
second copy's files a day newer) reports every object identical.

Keeping, rewriting or deleting comments changes no token, but it changes
line numbers, and those reach the objects: Visual C++ 6.0 writes each
statement's line into its intermediate code in one byte below line 128 and
in three from there, and orders a precompiled header's bodies against a
source's functions by their offsets in that code
([line records](../vc6/line-records.md)). The generated side is therefore
compiled with the rows of its `cmake/line-numbers.tsv` applied, as the
reproducible build compiles it ([below](#building-the-tree)). `__LINE__` is
read only in `wingraph.cpp` and `remote.cpp`, behind their own `#line`
directives, which both trees carry; `__FILE__`, `__DATE__`, `__TIME__` and
`__COUNTER__` are not used.

An automatic precompiled header (`/FIstring /YXstring`) is written by the
unit that writes it in the matching build's project order
(`homm3.build.configure.automatic_headers`) and read by the units after it,
on both sides, so a reader's object is the matching build's too.

`homm3 clean --parse` is the complement: it parses every unit from both trees
with the project's clang options (`homm3.core.compiler_profile`, the VC6
header mirror, the MFC overlays) and fails on a unit only the generated tree
cannot parse. `EXPECTED_CLANG_FAILURES` lists the reviewed units whose
matching source keeps a `#ifdef __clang__` arm only so clang accepts what VC6
does (`csprite.cpp`'s temporary bound to a non-const reference); each must
still fail, or the table is stale.

### Results

Full run at `025dff776` with the line table and the automatic precompiled
header in project order (2026-12-19, lane EXPORTEXACT), 449 compiled units
plus the resource script:

| Verdict | game | h3maped | h3ccmped | total |
|---|---|---|---|---|
| identical | 162 + `heroes3.rc` | 144 | 65 | 371 + 1 |
| equivalent | 6 | 0 | 0 | 6 |
| section order | 0 | 60 | 12 | 72 |
| data placement, different, not compiled | 0 | 0 | 0 | 0 |

The game's 6 equivalent units (`customcampaign`, `bottomviewsubwindow`,
`quickherowindow`, `singleselectionwindow`, `forcefeedback`,
`gzinflatebuf`) have the matching objects' sections, bytes and relocation
targets, with their symbol tables in another order; linking them changes no
byte of the game. Without the table the game has 3 section-order units
(`rmg`, `objecttype`, `forcefeedback`), the map editor 140 identical and 64
section-order units, the campaign editor 62 and 15. In the editors the table
makes 22 units identical and 15 others not: their remaining section-order
units are RTTI groups and end-of-unit batches, which the front end orders by
heap address, and a `#line` directive, blank lines, line numbers past 128
and the annotation calls all move that heap
([line records](../vc6/line-records.md#what-the-rule-does-not-cover)).

Full run at `d126b03` (2026-12-19), 449 compiled units (167 game, 204 map
editor, 77 campaign editor; the 14 zlib units per image are verbatim) plus
the resource script:

| Verdict | game | h3maped | h3ccmped | total |
|---|---|---|---|---|
| identical | 157 + `heroes3.rc` | 140 | 64 | 361 + 1 |
| equivalent | 9 | 0 | 0 | 9 |
| section order | 2 | 64 | 13 | 79 |
| data placement, different, not compiled | 0 | 0 | 0 | 0 |

**Equivalent (9 game units).** `customcampaign`, `adventuremapwindow`,
`bottomviewsubwindow`, `quickherowindow`, `singleselectionwindow`, `remote`,
`error`, `swapmgr` and `forcefeedback` list some undefined symbols (deleting
destructors a vtable names) in another order, so the vtables' relocations
use other symbol indices; sections, bytes and targets are equal. Linking
them changes no byte of the game (below).

**Section order (2 game units, 77 editor units).** `objecttype` emitted
`bitset<48>::set` ahead of `istrstream`'s deleting destructor (2 of 648
sections). `rmg` emitted `terrain.h`'s mask initializers, the two
`TAbstractMap` destructors and `TRiverOp`'s deleting destructor ahead of
`place_treasure`, `t_abstract_random_generator`'s deleting destructor,
`~TObjectTypeTable` and `place_obstacle` (15 of 862). In the editors the
RTTI groups moved as well. This was put down to the annotation macro
calls moving the front end's heap. It is the line numbers
([line records](../vc6/line-records.md), 2026-12-19). The two trees' tokens
are the same, and the decomp tree with every annotation call and comment
blanked to spaces, line numbers kept, compiles both units identically. In
these `/YX` units the precompiled bodies and the source's own functions are
ordered by their offsets in two streams, and a statement below line 128
takes two bytes less there. With the line table applied (above) both are
identical. In the game these two objects were the only ones that changed
the linked image.

`--control` on `objecttype`, `rmg`, `forcefeedback`, `creaturetype`,
`campaignbrief`, `onebit`, `h3maped:GUIGameObject` and
`h3ccmped:CampaignEditor` (with their projects' `StdAfx` writers) reports
every object identical.

`homm3 clean --parse` at `5db25bc`: of 387 units, 356 parse from both
trees, 28 parse from neither (existing clang gaps in the matching tree: Bink's
`Rad.h` inline assembly, VC6 `std::min`/`std::max` overloads, `rmg.cpp`'s
temporaries), 3 are the expected `csprite.cpp` failure (one per image), and
none fails only from the generated tree.

## Building the tree

The tree carries three build descriptions of the same build, all written by
`homm3.clean.build_files` from one model, `homm3.projects.model.workspace
(standalone=True)` (the unit manifests, the recovered link lines,
`config/project.toml` and `config/vc6-projects.toml`), so no unit, flag or
library is listed twice by hand:

| Files | Written by | For |
|---|---|---|
| `src/Heroes3.dsw`, `src/<project>/<project>.dsp` | `homm3.projects.dsp` | Visual C++ 6 (Developer Studio) |
| `src/Heroes3.sln`, `src/<project>/<project>.vcxproj` (+ `.filters`), `src/Heroes3.upgrade.md` | `homm3.projects.dsp2vcxproj`, from the written `.dsp` files | a current Visual Studio |
| `src/CMakeLists.txt`, `src/<project>/CMakeLists.txt` | `homm3.projects.cmake` | CMake and Ninja |
| `CMakeLists.txt`, `cmake/homm3.cmake`, `cmake/vc6-rules.cmake`, `cmake/vc6-wine.cmake`, `cmake/vc6-wine.py`, `cmake/vc6_lines.py` | verbatim, `scripts/homm3/clean/project/` | CMake and Ninja |
| `flake.nix`, `flake.lock` | verbatim, `scripts/homm3/clean/project/` | the one-step Linux build (Nix) |
| `tools/retail_inputs.py` | `homm3.build.retail_inputs` with its `IMAGES` table filled in | all three |
| `cmake/vendor-imports.tsv`, `cmake/resource-formats.tsv` | verbatim, `config/retail/` (`homm3 clean --write-manifests`) | `tools/retail_inputs.py` |
| `cmake/line-numbers.tsv` | `homm3.clean.lines`, from each generated file and its matching copy | the reproducible build |

The standalone workspace is the decomp tree's workspace
([vc6-projects.md](../reference/vc6-projects.md)) with what only exists in
our build replaced:

- **Victor and zlib are projects** (`vendor/victor-4.11/Victor.dsp`,
  `vendor/zlib-1.1.3/zlib.dsp`, beside their sources; `[standalone.library]` in `config/vc6-projects.toml`)
  instead of prebuilt archives in `build/`. The programs depend on them in
  retail's line order, so a program links its libraries, then `victor.lib`,
  `zlib.lib` (and the editors `Libraries.lib`), retail's line; the
  ResourceManager project depends on zlib instead of listing its archive.
  The installed compiler builds them; the CMake build under Wine can select
  Visual C++ 5.0 SP3 for Victor and 6.0 RTM for zlib (`HOMM3_MSVC5_DIR`,
  `HOMM3_MSVC6_RTM_DIR`, the environment variables of
  `config/project.toml [toolchain.compilers]`), as retail compiled them.
- **Nothing under `build/`**: the staged MFC 4.2 SP3 overlay
  (`build/mfc-sp3`, the toolchain's `mfc/INCLUDE`) is the installed Visual
  C++ 6.0 SP3's own MFC, and the prebuilt archives' library directory is
  gone.
- **Inputs written by `tools/retail_inputs.py`** are where a project of
  the time had them, and Git ignores them (the tree's `.gitignore`): the
  files a resource script names relative to the script, where the resource
  compiler looks first, so no `.dsp` needs an `# ADD RSC /i`. That is the
  game's `src/Game/heroes3.ico` beside `heroes3.rc` (a plain Win32
  application) and the `res/` folder AppWizard gave an MFC project beside
  the editors' scripts (`src/Editor/res/MapEditor.ico`, its bitmaps and
  cursors; `src/CampaignEditor/res/`). The projects list them in `Resource
  Files` whether or not they are there yet, as a project lists files a
  fresh checkout lacks. `retail/imports/` holds the import libraries of the
  vendor DLLs, a library directory of the game. `tools/retail_inputs.py`
  writes them (the pictures from the user's executables or as placeholders,
  below), the CMake build the libraries and stamps into `HOMM3_RETAIL_DIR`
  on its own. No retail evidence names the original
  files (no `.rc2` either, so none is added): the paths are the editors'
  scripts' own `res\` names.

**Resources and import libraries.** The tree carries no retail binary.
All three images have resource scripts (`src/Game/heroes3.rc`,
`src/Editor/MapEditor.rc`, `src/CampaignEditor/CampaignEditor.rc`); they
name 1, 29 and 3 icon, bitmap and cursor files. Given a pinned executable,
`tools/retail_inputs.py` rebuilds them from it with the builders
`homm3.build.resources` uses (`staged_files`: an `.ico` or `.cur` from the
group directory and its images, a `.bmp` behind a file header), byte for
byte the files the decomp build stages. Without one it writes placeholders
in the formats `cmake/resource-formats.tsv` lists (`config/retail/` here):
one row per icon or cursor image and per bitmap with every header field
of the file (BITMAPINFOHEADER, an icon's directory colour count, a
cursor's hotspot, the DIB's size, which for the two 24-bit splash bitmaps
is two bytes more than their rows). A placeholder has a grey-ramp palette,
grey pixels, an opaque frame for an icon and a black-and-white crosshair
at a cursor's hotspot; its file differs from the program's own only in the
palette and pixel bytes, so it compiles to resources of the same sizes and
the `.rsrc` section keeps its layout. The vendor import libraries (Miles
`mss32`, Smacker `smackw32`, Bink `binkw32`, `IFC20`) are written from
`cmake/vendor-imports.tsv`, the names and hints of the game's import table
(and the IFC enclosure overload the libraries supply at index 124), in the
old long format (`write_long_library`, as `homm3.build.import_libraries`
writes mss32 and smackw32): one member per name, public symbol and import
name as the game spells them. `mss32.lib` and `smackw32.lib` are
byte-identical to the decomp build's; for binkw32 and IFC20 the decomp
build links stub DLLs with the RTM linker to reproduce retail's Rich
header, which only a matching link needs. A given executable must match
its pin in `config/project.toml` and agree with both manifests
(`--no-check`, `HOMM3_CHECK_EXECUTABLES=OFF` accept another and only warn).
`homm3 clean --write-manifests` writes the two manifests from the staged
pinned executables, and every `homm3 clean` fails when the committed ones
differ from what those give. `--identify FILE` names the program a file is
(pin first, then file name), for the flake's arguments. The CMake build
runs the tool on every build of a program (`retail_<image>`): the pictures
sit in the source tree, where another build directory (`build/exact/` with
the game's icon, `build/` with placeholders) may have written the other
kind. It rewrites only files that differ and touches `<image>.stamp` only
then, and the resource compile depends on the stamp (Ninja `restat`).

**The CMake build** (`cmake/homm3.cmake`): each project's `CMakeLists.txt`
names its profiles as the manifest does (`homm3_profile`) and its units in
Developer Studio's order, which is the link order (`homm3_units`); every
unit gets exactly its profile as source options, in its own directory scope
because one source compiles with different profiles in different programs.
`cmake/vc6-rules.cmake` removes every default CMake adds for MSVC (flags,
standard libraries, the `/MD` runtime selection, `/machine`, the subsystem).
A `/Yc` and `/Yu` profile shares one `.pch` per project (`/Fp`, with the
`/Yu` compiles ordered behind the `/Yc` one), a `/YX` unit gets its own. On
Linux `cmake/vc6-wine.cmake` writes shims for `cl`, `link`, `lib` and `rc`
that run `cmake/vc6-wine.py`: Linux paths (also inside response files)
become Wine `Z:` paths, `INCLUDE` and `LIB` are set as `VCVARS32.BAT` would,
and a run that Wine loses silently is retried. CMake identifies the
compiler as MSVC 12.0 and uses its Visual C++ 6 rules (no `/showIncludes`,
so header changes do not rebuild dependent objects).

**Headers beside a source.** Retail compiled a copy of `Army.cpp` in each
editor's folder, beside that editor's own `RawStream.h`, and the map
editor's `ObjectType.cpp` beside the map editor's
(`config/retail/<image>/header-paths.tsv`); a quoted `#include
"RawStream.h"` found that copy before any `/I` directory. The matching
build stages the header beside the presented source (`cc_wrap --beside`).
The tree has one shared source and keeps the headers in
`include/<project>/`, and the projects' include lines put `include/Game`
first, so these units search the header's directory ahead of them:
`homm3.projects.model.beside_includes` gives a unit those directories
(`Unit.includes`) when the staged header changes what it reaches, and
raises if searching the directory would also find another header first;
the CMake files carry them as `homm3_source_includes` (the source's
`INCLUDE_DIRECTORIES`, which CMake puts ahead of the target's). Three
compiles have one: `Army` in both editors, `objecttype` in the map editor.
The `.dsp` files do not carry them: Developer Studio adds a file's own
`/I` to the project's directories, and whether it can stand ahead of them
is not verified here. So Developer Studio and the converted `.vcxproj`
resolve `RawStream.h` through the project's directories in these units
(`include/Game` first), as the decomp tree's own `.dsp` files do, and the
campaign editor's `Army.cpp` does not compile there. `homm3 projects check
--tree` compares the headers each such CMake unit reaches with those of
the matching compile.

**The reproducible game** (`-DHOMM3_REPRODUCIBLE=ON`, Linux only) compiles
and links `HEROES3.EXE` as the matching build does. `cmake/vc6-wine.cmake`
creates a private Wine prefix in the build directory with the Visual C++
6.0 SP3 `MSVCRT.DLL` 6.00.8397 (`HOMM3_MSVCRT`, checked by SHA-256) as the
linker's runtime, and the shims run the tools under libfaketime
(`HOMM3_FAKETIME_LIB`). For every unit of the game, Victor and zlib
projects, `vc6-wine.py` presents the source at the matching build's
spelling (`C:\Dev\Heroes 3 Exp 2\Game\<retail file name>` for the game,
the tree path under the same root for Victor and zlib), the include
directories under the same root and the toolchain's under its
installation path, and freezes the clock at the unit's second
(`SOURCE_NAMES` and `BUILD_TIMES`, filled in by `build_files.game_driver`
from `retail_source.presentations`). Victor compiles with Visual C++ 5.0
SP3 (`HOMM3_MSVC5_DIR`), zlib with 6.0 RTM (`HOMM3_MSVC6_RTM_DIR`), whose
librarian also writes the Bink and IFC20 import libraries in VC6's short
format, and the game links at retail's second, 2000-09-08 00:52:05 UTC,
in the object order of `config/retail/link-order.tsv`
(`build_files.game_order`).

These compiles also take the matching tree's line numbers where they
reach the objects ([line records](../vc6/line-records.md)).
`cmake/line-numbers.tsv` holds one row per place where a generated file's
code line would stand on the other side of line 128 than in its matching
copy: the file, a SHA-256 prefix of it as generated, the line, and the
number it has in the matching tree (after the files' own `#line`
directives). At `35bbe1ef5` there are 315 rows, one in each of 315 files.

`vc6-wine.py` builds a mirror of `include/` and `vendor/` in the build
directory (`vc6-wine/lines/tree`). It copies the listed files and links
the other entries. As in `homm3 clean --verify`, `vc6_lines.py` restores
the missing line breaks before each listed line in the copy. Adding a
`#line` directive there can itself change
[the order of two functions in `rmg.obj`](../vc6/line-records.md#a-two-byte-margin-in-the-map-generator).
The driver still supports `#line` for backwards jumps and numbers beyond
the compiler's 16-bit field. The current table needs neither.

The driver presents `C:\Dev\Heroes 3 Exp 2\include` and `vendor` from the
mirror, and a listed game source from its copy. Parallel compiles share
a lock while creating the mirror. Changes to a listed file, its directory,
the table or the driver invalidate the mirror. The exact game's objects
also depend on the driver and table. If you edit a source after generation,
its digest changes and the driver uses your line numbers. The generator
requires a safe insertion point outside macro arguments, continued lines
and conditional branches. Spellings, `__FILE__` and anonymous namespace
names stay the same. The depfiles name the original files in the tree.
The ordinary build reads those files directly.

The game's automatic precompiled header follows the matching build's
project order (`homm3_units`, as `homm3.build.configure.automatic_headers`):
the first file of a common prefix writes it, a file with its own
precompiled includes (bare `/YX`) replaces it, and the next file of the
prefix writes it again, so each of those writers numbers its symbols as a
writer does. With one writer for the whole project, `campaignbrief`
(the first common-prefix file after `campaign`) read another file's header,
and `TCampaignBrief::TCampaignBrief` compiled to other code.

**The one-step Linux build** (`flake.nix`) fetches the toolchains of the
`toolchain-vc6-sp3` release (Visual C++ 6.0 SP3 with the DirectX 7 SDK,
the MFC 4.2 SP3 overlay, the 6.0 RTM compiler composed with the SP3
headers and libraries, `MSVCRT.DLL` 6.00.8397), Visual C++ 5.0 SP3 from
the Gruntz release and libfaketime from nixpkgs, and exports the
variables of this section for all of them. `nix run . -- [ARG...]`
configures and builds `build/` (Victor with Visual C++ 5.0 and zlib with
6.0 RTM, as retail): each argument is a program (`game`, `h3maped`,
`h3ccmped`, a few aliases, or `all`) built with placeholder pictures, or
an executable, identified by `tools/retail_inputs.py --identify` (pin,
else file name, then without the pin check) and built with its own
pictures; no argument is `game`. Only the requested programs' targets are
built, and each `HOMM3_<KEY>_EXE` is set on every run (empty for a
placeholder build), so nothing stays in the cache from an earlier run.
`nix run .#exact -- HEROES3.EXE` builds the reproducible game in
`build/exact/`, printing its SHA-256, and refuses to run without the
executable, whose icon the original image holds; `nix develop` is a shell
with the same environment.

### Verified (2026-12-19, `025dff776`, the line table)

From a tree generated by `homm3 clean`, in a fresh copy (`git init`,
everything added), with the pinned `HEROES3.EXE` and the toolchains from
the Nix store:

- `nix run .#exact -- HEROES3.EXE` (188 steps, about 1 min 10 s at
  `CMAKE_BUILD_PARALLEL_LEVEL=4`): `HEROES3.EXE` SHA-256
  `be59a0885795071b482ed02400a699497781d9ee684865ccde193d4f1447fc27`,
  the matching build's candidate at the same commit (`homm3 link`; `homm3
  link --post-link` reports the pinned GOG executable). Its 182 objects
  against the matching build's: 176 identical, 6 equivalent (the game's
  equivalent units above).
- With the rows as blank lines instead of `#line`: the same image, 171
  objects identical and 11 equivalent.
- Without the table (the writers in project order): `9003dd888be28fda977caa49d48004d54f7041cb68ea51235be6cc9968c7c307`,
  as the export wrote before the shared prefix: `rmg` (15 sections),
  `objecttype` (2) and now `forcefeedback` (6, from `std::locale`'s
  constructor) stand elsewhere, and only the first two reach the image.
- With the table (as blank lines) but one writer of the automatic header
  for the whole project:
  `c83baafd65e9132614a0665ead462f47f542f50a2cf17a4f9adf4ef40f514fed`.
  `campaignbrief` read another file's precompiled header, and
  `TCampaignBrief::TCampaignBrief` compiled to other code.
- `homm3 projects check --tree` passes for all three images.

### Verified (2026-12-19, the one-step build)

From a tree generated by `homm3 clean`, each command in a fresh copy (`git
init`, everything added), with the pinned executables, the toolchains
fetched from the releases and the session's variables cleared:

- `nix run . -- HEROES3.EXE`: 187 steps, 54 s with Nix's evaluation;
  Victor compiles with Visual C++ 5.0 SP3 and zlib with 6.0 RTM; LINK
  writes a 2,732,032-byte `HEROES3.EXE`.
- `nix run . -- HEROES3.EXE h3maped.exe h3ccmped.exe`: 414 steps, 2 min
  2 s; `h3maped.exe` 2,138,112 bytes, `h3ccmped.exe` 1,216,512 (each 4,096
  bytes longer than retail's). Every object of the two editor projects and
  of ResourceManager against the matching build's object of the unit
  (`verify.compare`, anonymous scopes masked whole because the paths
  differ): map editor 77 equivalent, 74 section order, 15 data placement;
  campaign editor 14, 18, 7; ResourceManager 14 equivalent, 1 data
  placement; none different. `Army` (both editors) and `objecttype` are
  equivalent or data placement only, so they read their editor's
  `RawStream.h`.
- `nix run .#exact -- HEROES3.EXE`: 188 steps, 5 min 4 s at `-j6` on a
  loaded machine; `HEROES3.EXE` SHA-256
  `9003dd888be28fda977caa49d48004d54f7041cb68ea51235be6cc9968c7c307`.
  Rerunning its LINK command with only `rmg` and `objecttype` taken from
  the matching build (both "section order" against them) writes
  `be59a0885795071b482ed02400a699497781d9ee684865ccde193d4f1447fc27`, the
  matching build's image, as below.
- `nix develop` sets every variable the CMake build reads to the fetched
  toolchains; `homm3 projects check --tree` passes for all three images.

A plain `cmake` build of both editors outside the flake (SP3 for Victor
and zlib, `HOMM3_MSVC_OVERLAYS` the MFC overlay) links too, 266 steps.
Not verified: running any built program.

### Verified (2026-12-20, `95d34a025` plus the manifests, without executables)

The same way, each command in a fresh copy:

- `nix run .` builds the game with placeholder pictures (188 steps),
  2,732,032 bytes; `nix run . -- h3maped` and `nix run . --
  h3maped.exe` build only the map editor (225 steps, no game object),
  `nix run . -- HEROES3.EXE h3maped` the game with its icon and the map
  editor with placeholders, `nix run . -- all` all three. The editors are
  2,138,112 and 1,212,416 bytes either way, as from the export of
  `5f11a8a9e` before the change.
- Built in one build directory with and without the executables, each
  program keeps its section layout; `.text`, `.rdata` and `.data` are
  identical, and every differing byte of `.rsrc` lies in an RT_ICON,
  RT_CURSOR or RT_BITMAP payload: 11,874 of the game's 36,864, 386,401 of
  the map editor's 458,752, 374,630 of the campaign editor's 401,408. The
  header differs only in the link time.
- `-DHOMM3_REPRODUCIBLE=ON` without `HOMM3_GAME_EXE` writes
  `b75f7b476c05af09bdb403afc0555cab0b6867baa57c65cf1f2f34f4054fe4b2`, which
  differs from the original image `be59a088…` in those 11,874 icon bytes
  alone; `nix run .#exact -- HEROES3.EXE` still writes `be59a088…`, also
  after `nix run .` has written the placeholder icon beside `heroes3.rc`.
- The import libraries from `cmake/vendor-imports.tsv` are byte-identical
  to those the tool wrote from `HEROES3.EXE` before, in the long format and,
  under a fixed clock (LIB stamps its members with the time), in VC6's
  short format.

### Verified (2026-12-19, `d126b03`)

On Linux with the pinned toolchains under Wine, from a tree generated by
`homm3 clean` (`HOMM3_MSVC_DIR` the SP3 toolchain's `msvc/`, the VC5 SP3
and VC6 RTM toolchains, `build/linker-runtime/MSVCRT.DLL`, the build
shell's libfaketime, the pinned `HEROES3.EXE`):

- `cmake -G Ninja -DHOMM3_REPRODUCIBLE=ON` (configure 32 s) and `cmake
  --build --target Heroes3 -- -j6`: 188 steps, 2 min 25 s on a loaded
  machine; LINK reports no unresolved or duplicate symbols.
- Each of its 182 objects against the object `homm3 clean --verify`
  compiles from the matching tree: 157 identical, the 9 equivalent and 2
  section-order units of [Results](#results) (zlib is verbatim and not
  verified; both links below use the CMake build's zlib objects). So the
  CMake compile is the verify's compile.
- Its `HEROES3.EXE` (2,732,032 bytes, SHA-256
  `a904aea9ac10a0f936874aa081ecebc602091b7e0934ce0a2fbf4492e0caf2cc`)
  is not the matching build's candidate
  (`be59a0885795071b482ed02400a699497781d9ee684865ccde193d4f1447fc27`):
  the code of `rmg` and `objecttype` stands elsewhere, so references to it
  differ from `.text+0x47f` on. Rerunning the same LINK command with only
  those two objects taken from the matching tree writes the candidate byte
  for byte, and `homm3 link --post-link` turns that into the pinned GOG
  executable. The other 180 objects, the link line, the libraries, the
  import libraries, the resources and the clock are therefore the matching
  build's; the 9 equivalent objects change nothing.
- `homm3 projects check --tree` passes for all three images, including
  the converted `.vcxproj` files' source lists against CMake's.

Not verified here: the editors' CMake build (lower priority; they are
compiled with the ordinary shims, not reproducibly; verified above since).

### Verified earlier

At the commit that added the build files (tree of `cd08297`), on Linux with
the pinned toolchain under Wine (`HOMM3_MSVC_DIR` the toolchain's `msvc/`,
`HOMM3_MSVC_OVERLAYS=build/mfc-sp3`, Visual C++ 5.0 SP3 for Victor and 6.0
RTM for zlib):

- `homm3 clean`, then `cmake -G Ninja` (configure 93 s), and
  `cmake --build`: all three programs link, `HEROES3.EXE` (185 steps, 72 s
  at `-j6`), `h3maped.exe` (184 steps, 58 s) and `h3ccmped.exe` (41 steps,
  28 s); a second build has no work to do. `HEROES3.EXE` (2,732,032 bytes)
  and `h3maped.exe` (2,134,016) have retail's size, `h3ccmped.exe` is 4,096
  bytes smaller than retail's 1,212,416.
- Every resource of the three programs equals retail's (12, 213 and 54
  payloads: type, name, language and bytes), and each program imports the
  same names from the same DLLs as retail.
- Each of the 398 objects (145 game, 165 map editor, 38 campaign editor, 15
  `Libraries`, 21 Victor, 14 zlib) compared with the matching build's object
  of the unit (`verify.compare`, anonymous-namespace names masked whole
  because the source paths differ): 334 equivalent, 48 data placement (equal
  code, static data in another order: VC6 orders it by names and addresses
  that depend on the source path, which the matching build fixes to retail's
  and CMake does not), 16 different. Those 16 are game and Victor units, and
  each is equivalent to the same unit compiled from the same
  generated source by `homm3 clean --verify` (the decomp build's compiler
  wrapper): 10 of them were stale matching objects, and 6 are the
  generator's own differences from the matching tree, which `--verify`
  reports too (`game`, `kb`, `events`, `colproc`, `cover`,
  `savetif`, one or two functions each). Against [Results](#results),
  `events` and the three Victor units are new and `rmg` is equivalent now;
  not investigated here.
- `homm3 projects check --tree build/clean` reads the written `.dsp`, `.dsw`
  and `CMakeLists.txt` files back without the generator and compares every
  unit's compiler line (483 compiles of 398 objects: the shared archives
  once per image) with the `cl` edges of the configured build, the include
  directories, each link line against retail's, the link options and the
  resource scripts. `homm3.clean.test_build_files` does the same on files
  written to a scratch directory and converts them with dsp2vcxproj;
  `homm3.projects.test_dsp2vcxproj` covers the converter.

Not verified: Developer Studio and NMAKE (`MSDEV.EXE` is not in the staged
toolchain; NMAKE cannot read a `.dsp`, only a makefile the IDE exports), so
the `.dsp` files are checked by reading, not built; MSBuild and Visual Studio
(a current compiler does not build Visual C++ 6 code unchanged in any case);
the CMake build on a Windows host; running any of the programs.

## Branch flow

`source-complete-4.0` is GitHub's default branch, so the
[README template](../../scripts/homm3/clean/project/README.md) is the front
page of the repository.

`--publish BRANCH` writes a local branch. Use [`homm3 ripple
export --push`](ripple.md#export) to publish `source-complete-4.0` from
`decomp-complete-4.0` after the fresh-clone checks. This is the last
generated tree. It retains enough of the build to reproduce the original
game link without carrying the matching workspace.

Each export adds a commit on top of its predecessor. `homm3 ripple export`
takes `origin`'s source branch first when there is no local one; `--publish`
alone would then start a branch without a history. The hand-edited
`engine-complete-4.0` merges that commit with `homm3 ripple merge engine`.
Then `homm3 ripple merge new-world` takes the engine tip. Both branches
keep their own edits and can change the bytes. Engine preserves the
original behavior by default, including known bugs. New World keeps the
original gameplay through larger refactors and ports.

The local publisher requires the generated tree marker and a clean
checkout. It refuses to generate onto a decomp branch or any configured
merge destination. An existing output branch must carry the provenance
line `Generated by homm3 clean (scripts/homm3/clean).` and be free of
worktrees that have it checked out.

Each commit records `Source-Commit:` and `Source-Branch:` trailers. A
scratch index stages only generated files and preserves executable bits
even when `core.fileMode` is false. Publishing the same input commit and
tree again leaves the branch unchanged.

## Limits and later steps

- **Modern build.** The tree builds with Visual C++ 6.0 SP3 only
  ([Building the tree](#building-the-tree)); its Visual Studio solution is a
  converted description, not a working build. A modern build like HoMM2's
  clang/MinGW flake would need: the per-unit profiles (or one common
  profile) translated to clang-cl or MinGW; the strict enum arm and `override`
  (above); replacements for VC6-only library spellings (`<xutility>`,
  `<yvals.h>`, `strstream`, VC6 `std::min`/`std::max` shims already gated by
  `_MSC_VER`); the DirectX 6 era SDK headers (`ddraw.h`, `dplay.h`,
  `dplobby.h`, `dsound.h`) and import libraries for Bink, Smacker, Miles and
  IFC; and, for the two editors, MFC: they are MFC 4.2 (VC6 SP3) programs using
  `afxwin.h`, `afxext.h`, `afxcmn.h`, `afxdlgs.h`, document/view and message
  maps, so a modern build needs an MFC (Visual Studio's, which MinGW cannot
  link) or a port of the editor shells.
- **Not run here:** Developer Studio (`MSDEV.EXE` is not part of the staged
  toolchain, and NMAKE cannot read a `.dsp`), MSBuild and Visual Studio, and
  the CMake build on a Windows host. A program built from the tree is not
  started here either.
- **Classic view** (design note). As in HoMM2, `--classic-from TREE` would
  read an existing generated checkout and change only presentation: with the
  enum domains already integer-typed there is little to demote, so the HoMM3
  classic view would mainly drop the build files and README, keep the source,
  and could translate the remaining project spellings (`s32`/`u8` aliases)
  to the era's `long`/`unsigned char` where the Dreamcast or Loki symbols prove
  the original spelling. It would publish onto `classic-complete-4.0` with
  `--publish-parent decomp-complete-4.0`. Not implemented.
- **Mac-only declarations** outside conditionals: none are known; the
  Windows-only output is checked by the VC6 compile, not by a separate audit.
