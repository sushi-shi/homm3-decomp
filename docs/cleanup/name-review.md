# Reviewing the game’s inferred names

A spelling can come from the original developers, from a reconstruction
choice or from the C++ language itself. The [review decisions](../../config/reviews/name-review.tsv)
record our judgments about individual declarations. Source annotations
continue to own the names. The review does not emit labels, rename source,
or determine linkage.

## Reproduce the work list

Run `homm3 name-review` in the build shell. It refreshes changed units
from [the game manifest](../../config/units.toml), uses two Clang workers
by default and writes reports to ignored `build/name-review/`. Use
`--jobs 1` on a busy machine. No VC6 build or link is run. The game,
Dreamcast image and VC6 header mirror need to be staged as for ordinary
analysis. The [native inventory](../reference/native-symbol-coverage.md)
describes the other inputs. The readers support `HOMM3_LOKI_DYNSYM`,
`HOMM3_LOKI_BINARIES`, `HOMM3_HD_ANDROID_SO`,
`HOMM3_HD_WINDOWS_DIR` and `HOMM3_OD_BUILD_DIR`.
Without `HOMM3_LOKI_BINARIES` the Loki map editor and game binaries are
looked up in `orig/` or `homm3-orig/` beside the checkout, as the
dynamic-symbol table is. A missing one is an `evidence` gap.

The default command reports incomplete coverage and fails on invalid
review entries. `homm3 name-review --check` also fails if any spelling is
open or there are any gaps. Missing evidence is a gap. The strict check
intentionally remains red during the review. Neither command changes the
tracked decisions.

| Report | Contents |
| --- | --- |
| `names.tsv` | One row per named declaration, definition, macro or formal. The path, line, column, lexical role, scope, signature, zero-based parameter slot, exact spelling evidence, other leads and prior review references remain visible. |
| `open.tsv` | Only outstanding names, in the tracked decision format. This includes unresolved questions and proposed changes. |
| `inferred.tsv` | Every spelling that no native record supplies: the reviewed `keep` and `nh3api` names and every open one, with its decision (`undecided` when it has none), what would settle an open one and the ledger's evidence and rationale. This is the coverage list of the names we chose ourselves. |
| `files.tsv` and `kinds.tsv` | Units, included headers, excluded vendor sources, skipped lines, coverage by file and by declaration kind. |
| `sources.tsv` | Available records by evidence source. A record can support several declarations or none. |
| `gaps.tsv` | Per-unit Clang diagnostics, manifest and include gaps, ambiguous source forms, missing native inputs and invalid review rows. |
| `extensions.tsv` | Each use of a VC6 language extension modeled in the analysis buffer, with file and source line. |
| `inactive.tsv` | Paths, line ranges and opening directives skipped in every game profile that includes the file. |
| `generated.tsv` | Labels and owner references in compiler-generated claims, outside the declaration count. |
| `unnamed.tsv` | Counts by file and kind, using the highest count across including units. Anonymous declarations have no spelling to decide. |
| `variants.tsv` | Same-token forms that differ only by Clang inferring `noexcept`. Other disagreements are gaps. |

## Initial scope on 18 December 2026

The first pass with evaluated enum values and the text corrections found
54,120 spellings. Independent records attest 30,423. Another 1,455 have
language-defined spelling, 343 are project support and 106 are inactive
macro names or formals. That leaves **21,793 decisions** before importing
the first reviewed batches, including 871 native leads that need judgment.

| Source family | Files | Spellings | Need a decision |
| --- | ---: | ---: | ---: |
| `src/Game` | 122 | 23,077 | 9,277 |
| `include/Game` | 191 | 19,893 | 5,497 |
| `src/Editor` | 8 | 3,021 | 2,875 |
| `include/Editor` | 13 | 2,107 | 1,803 |
| `src/ResourceManager` | 15 | 2,795 | 1,331 |
| `include/ResourceManager` | 21 | 3,227 | 1,010 |

The reports, regenerated from source, give the current work list. The
initial parse included 85 project diagnostics in nine units and 250
diagnostics from the VC6 include mirror. It recorded 146 skipped ranges.
No quoted game header was missing from the active parses.

## First full set of decisions

Each declaration that needed judgment has a decision in
[`config/reviews/name-review.tsv`](../../config/reviews/name-review.tsv).
These counts record the first pass with a decision for every active
game declaration on each branch. The current report takes precedence
after an edit.

| Game | Independent spelling matches | Confirmed by hand | Inferred and retained | Unresolved |
| --- | ---: | ---: | ---: | ---: |
| Complete | 31,011 | 1,906 | 19,264 | 108 |
| Chinese SoD | 31,009 | 1,931 | 19,391 | 112 |

The last column stays in `open.tsv`. The refresh after the comment
and constant cleanup, the NH3API class and the current counts are in
[the naming audit](semantic-naming.md#coverage-of-the-names-we-chose-lane-naming-2026-12-19). An unused store can establish
a type and an initial value without identifying a purpose. A jump
table can reject a proposed method name without supplying the right
one. The other open cases include fields whose readers are unknown.
The two trees have different active interfaces. For example, only the
Chinese game declares the IFC 2.1 classes. Its 2.1 exports identify
the class and method names. Parameters shared with IFC 2.0.2 and
2.0.3 use the SDK spellings as inferences.

### Assigning an original name to the right local

Check what enters and leaves a location within the paired procedure.
Matching type and spelling alone can put a native name on the wrong
declaration. In optimized code, several variables can use one slot
and the value being tracked can live in a register.

| Procedure | Evidence for the role |
| --- | --- |
| `AI_attempt_puzzle_guess` | Dreamcast 0x11608a stores the fixed `center_mark`. The point tested at 0x1161f4 is `guess`. The coordinates written at 0x116250 address the puzzle as `puzzle_point`. |
| `move_toward` | At 0x024c16 the speed becomes `limit` at SP+0x20. The index passed to `get_step` is `step` at SP+0x1c. The rounded product written at 0x024cbe is `minimum_move` at SP+0x3c. |
| `get_exchange_effect` | At 0x03cbd8 the initial `enemy_total` goes to SP+0x24. The mutable hit counts at SP+0x1c and SP+0x20 are passed by reference to `simulate_attack`. The matching `our_total` spelling comes from the adjacent `get_simple_attack_effect`. |
| `oldmain` | At 0x0e0b8c `unused` belongs to the output of the older `ExtractCampaignMap` call. The Windows menu exit flag keeps the inferred name `done`. |

## Boundaries

The manifest and its includes set the scope. Shared `Editor` and
`ResourceManager` code is included. Standalone editor applications,
vendored sources, libraries, generated code and the standalone Rust tools
are outside this review. A header appears once even when many units include
it. A parameter in an interface and the corresponding definition are
separate rows. Function statics are distinguished from ordinary locals
and file statics. Overloads, repeated names and shadowed declarations can
be inspected independently. Explicit typedefs, enumerators, labels, macro
names and macro arguments are included.

The active AST follows each unit’s analysis profile. Template bodies are
parsed before instantiation so unused declarations stay visible. The Clang
mirror declares the VC6 algorithm helpers before their callers using the
overloads in the original library headers. VC6 still reads the original
headers.

VC6 permits a loop counter to outlive its first loop. When Clang diagnoses
a later use in the same enclosing block, the naming pass reparses a
temporary copy with the zero-initialized counter declared immediately
before the loop. It also makes the null conversion explicit when Clang
rejects an ordered pointer comparison with literal zero. The game retains
the original expression, including the unsigned test in
`value_of_horde`. Each adjustment is listed in `extensions.tsv`. Declarations and
uses are mapped back to offsets in the original file. Remaining diagnostics
appear in `gaps.tsv` and require investigation.

A separate lexical pass inventories `#define` and its formal arguments,
including inactive definitions. Inactive C++ bodies outside the game
profiles have ranges only. The inventory makes no completeness claim for
them. The language fixes constructor, destructor and operator spellings.
The corresponding class and parameter names remain in scope. Project
include guards and matching support macros in `include/Game/va.h` are
identified separately.

## General text evidence

The [US Platinum resource archive](../reference/retail-versions.md#game-data-lod-archives)
supplies Complete's `GENRLTXT.TXT`. Read it from `H3bitmap.lod` first.
The SHA-256 of the 30,703-byte member is
`1e61c55cafde5fa234db1e438362d0e7cd426ac3b80811788f491e4d03163ad3`.
Row zero is a heading. Split on CRLF, preserving line feeds in quoted
cells. The game has 744 named indices among the 764 following rows.
Each decision cites a row and at least one consumer. A name describing
how the game uses a string is an inference, even when both the exact
string and the numeric index survive.

For example, the buyer selects an artifact from the goods on offer at
row 268. The seller selects one from the hero's inventory at row 269.
Row 270 sells creatures. Reading the merchant's words alone can reverse
who gives what. `TBuyArtifactWindow::Update`, `TSellArtifactWindow::Update`
and `TSellCreatureWindow::Update` settle the direction.

## Evidence and decisions

`attested` means an independent native record of the same kind and scope
has the **exact spelling**. This name evidence says nothing about whether
the type, storage duration, body or binding in Complete was identical.
Dreamcast procedures are paired by their actual `DC_ADDRESS` claims,
including paired interfaces with one matching implementation. Parameter
evidence uses the position after removing implicit `this` and the hidden
structure result. A local must have a unique spelling in both the paired
procedure and our body to qualify automatically. A conflicting built-in
scalar type or a change between an array and a single value requires
review. CodeView can lower a C++ bool to an unsigned byte. For example,
the Dreamcast first-aid routine at 0x6f824 calls its message string
`result`. The amount healed cannot inherit that evidence.

A record or pointer also needs review when the matching token denotes
a different record and another native local has the authored type.
In Dreamcast
`OnRequestHeroFaceMsg` at 0x14196c, `pMsg` points to the request and
`msg` is the reply. The token `msg` alone would attest the wrong variable.

A file static needs its own Dreamcast compiland when relying on CodeView.
For a nested anonymous enum the owner, spelling and evaluated value must
all agree. Dreamcast class 17481 links to enum 17498, which confirms
`TCampaignBrief::NWIDGETS = 80`. It cannot establish the value of a
same-named constant in another window. The native readers also expose scoped Dreamcast type
records, Loki symbols and retained strings, Android game symbols, Mac RTTI
and Windows RTTI from Complete, Chinese SoD and HD. Our own generated
Windows symbols supply no independent evidence.

A different spelling at a paired slot, a normalized spelling hit or an
ambiguous match yields a `candidate`. Check first for added, removed or
reordered arguments and platform-specific changes. `pending` has no such
lead. Both need decisions. Prior [function](../matching/function-name-review.tsv)
and [global](../../config/reviews/global-names.tsv) review pointers help
locate the relevant evidence. They never close rows automatically.

Copy the applicable rows of `open.tsv` to the tracked TSV, retaining its
single header. Fill in the three trailing columns.

| Decision | Evidence and rationale |
| --- | --- |
| `native` | Cite independent evidence the mechanical join missed and explain how it identifies this exact spelling. |
| `keep` | Identify what the declaration stores or does, a concrete reader, writer or caller, and why the inferred spelling fits that role and nearby vocabulary. |
| `nh3api` | The spelling is the one the NH3API modding headers use, and no native record spells it. Cite the NH3API header and the game's own reader that fixes the role. It counts as reviewed, and the class stays listable until a native spelling replaces it. |
| `rename` | Give the proposed spelling and evidence against the current one. End the rationale with `Settled by:` and the change. This remains open until the source changes and the new spelling is checked. |
| `unresolved` | Record the discrepancy, then `Settled by:` and the fact still needed to decide. This remains open. |

`Settled by:` is one spelling so that the report can collect it into
`inferred.tsv`'s `settled_by` column. The summary counts the unresolved
rows that still lack one. List a class with, for example,
`awk -F'\t' '$7 == "nh3api"' build/name-review/inferred.tsv` or
`awk -F'\t' '$6 == "open"' build/name-review/inferred.tsv`.

Use the same reasoning for related entries only if it applies to each of
them. A convention alone cannot show what an identifier means. Preserve
native spelling, including original case and prefixes. For a reconstructed
name follow the fallback rules in [AGENTS.md](../../AGENTS.md).

The ID is a digest of file, role, declaration or definition, qualified
spelling, declared and enclosing type, parameter slot and occurrence among
identical keys. Moving lines and changing comments preserve identity.
The fingerprint covers the declaration’s C++ tokens, the enclosing
function for locals, the matching implementation where available, and
resolved use statements for nonlocals. It deliberately omits unrelated
file contents and line numbers. Re-read changed code before replacing a
stale row. Removed names, duplicate decisions, changed locators and changed
fingerprints cannot silently retain credit. A clean fingerprint does not
replace judgment about new external evidence or references Clang missed.
