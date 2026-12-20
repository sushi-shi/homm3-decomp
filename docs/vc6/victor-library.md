# Reconstructing the external Victor library

The former PCX exclusion conflated missing vendor source with inability to
reconstruct its identified functions. `imgdes`, the public PCX API and the
Win32 ownership calls establish Victor Image Processing Library ownership.
The reconstructed library lives in `vendor/victor-4.11/`, one C file per
retail object under the library's original module names (`viccore.c`,
`flip.c`, `savepcx.c`, `onebit.c` and the rest; see "Members: original
source modules" and "All members as C" below). The sections before
"Primary Victor sources" are the history of the reconstruction: they name
units and files as they were when each was written (`victor.cpp`,
`victor_loadpcx`, `victor_bits`, ...).

## Compiler: Visual C++ 5.0 SP3 (confirmed)

The Victor objects were not built by the game's VC6 SP3. The retail Rich
header counts 145 C++ objects from C2 8447 (the game), 26 from 8168 and 69
unmarked objects; compilers before VC6 do not emit `@comp.id`. Every map
editor build carries 80 unmarked objects whatever its own compiler (RoE VC6
RTM through Buka 2003 VC6 SP5), and the SoD-era editors contain the same
Victor bytes as the game: a prebuilt library linked unchanged.

Compiling the unchanged `vendor/victor-4.11/victor.cpp` with each available compiler and
`/O2 /Ob2 /ML /Gd` gives 11 exact functions under VC6 SP3 (VC6 RTM is
identical), 2 under VC4.0 and VC4.1, and 14 under VC5.0 SP3 (C1XX/C2
11.00.7303). VC5 alone makes `freeimage` and `set_rows_cols_` exact:
it saves ESI at entry and compares through memory before one shared epilogue,
the two residuals that no VC6 source or flag reproduced. Under VC5 `/O2`
equals `/Ox`, `/G5` is flat, `/G6` and `/Oy-` are worse, and `/Ob2` improves
the inlined palette initializer. The RLE decoder's EBX save comes from
the kernels' own source ("One PCX object"). The four Victor units therefore name
`compiler = "msvc5.0"` in `config/units.toml`; `nix develop .#build` exports
the toolchain as `HOMM3_MSVC5_DIR` (the pinned Gruntz VC5 SP3 archive), and
`homm3.core.cc_wrap` selects it from the unit owning the compiled source.

Until the last two functions closed, the service pack was unconfirmed: SP3
was only the best fit, and the RTM, SP1 and SP2 compilers were not
available. Both residuals then closed under SP3 with ordinary source (see
"Closing the last two functions" below), so every Victor function is
byte-exact with SP3 and the earlier service packs were not needed.

The register, schedule and tail-merge findings below were measured with VC6
SP3 before this identification. Treat them as history: re-measure a residual
under VC5 before relying on one.

## Calling conventions and kernels

The public allocation and validation wrappers use `stdcall`; the allocation
worker and dimension helper use `cdecl`. The 37-byte `allocimage` wrapper
loads the process-wide mode, forwards five stack arguments, cleans the worker's
arguments, and returns with `ret 16`. The 32-byte bitmap validator preserves
all statuses except the unsupported-depth result for a one-bit image.
Resolving the three known relocation targets makes both complete byte ranges
identical to retail. Keeping EBP frames with `/Oy-` changes both wrappers.

The minimal admitted profile is `/O2 /ML /Gd /D_WINDOWS`, with public calling
conventions explicit in the declarations. Default and `/G5` tuning are flat;
`/G6` changes the dimension helper without fixing it. `/GX`, `/Ob2`, their
combination, and a C-front-end control do not fix the outstanding differences.
These functions do not identify the original CRT mode or compiler generation.

Two planar kernels need their assembly structure preserved. The RGB kernel
uses a signed 16-bit counter and temporarily repurposes EBP as twice the
plane stride. An ordinary VC6 `__asm` block with symbolic C++ arguments
reproduces its explicit EBP save inside the compiler-generated EBP frame,
including all three callee saves: all 52 bytes are exact. A high-level C++
short-counter loop emits 58 different bytes. The four-plane unpacker likewise
packs its bit index/mask in CL/CH and source bytes in four byte registers;
the ordinary inline-assembly definition matches all 99 bytes. Neither needs
a naked function, raw byte directives, or hand-written outer prologue.

The adjacent RLE decoder distinguishes the assembly compilation profile:
ordinary `/O2` removes its unused EBX save and restore, producing 81 bytes.
Disabling global optimization with `/O2 /Og-` reproduces all 83 bytes without
changing any source operation. Both neighboring assembly kernels remain
exact, giving 234 directly compared bytes with no relocations. `/Od` also
matches all three bodies, so these results do not determine the other original
optimization switches. `/O2 /Os` and `/O1 /Oi` instead shorten the RLE body to
79 bytes and change the ordinary allocation wrapper from 37 to 33 bytes.

The three consecutive kernels now share `vendor/victor-4.11/savepcx.c` and the
profile with global optimization disabled. This is a provisional semantic
grouping, not a claim that the original library's object boundaries or source
filename have been recovered. The ordinary C++ wrappers retain their `/O2`
profile: applying `/Og-` to those functions breaks both exact wrappers and
lengthens the release/dimension helpers. `freeimage` and the dimension helper
retain their documented register-save/comparison scheduling residuals.

The shared PCX descriptor now imports the real Windows `RGBQUAD`,
`BITMAPINFOHEADER` and `HBITMAP` types. Its layout remains eleven dwords.
`NOMINMAX` keeps those SDK imports compatible with Bitmap24Bit's existing
`numeric_limits::max()` calls. Both PCX importers and every previously
banked function remain unchanged in the full-build comparison.

The image validator's first delta was the tail-merge class: retail kept four
return sequences while SP3 kept two. A complete 64-state source family crossed
equivalent constant expressions for its region and stride failures; all 64
sources emitted one object. Both the VC6 RTM back-end and full RTM front/back-
end controls emit that same SP3 object, so the topology is not a compiler-
generation effect. A later 20-state structural family finds the missing source
fact: an explicit success `else` after the compression error raises the body
from 79.9457% to 88.6413%. Candidate and retail now both have twenty blocks,
thirteen branches and four returns. The remaining split is narrower: retail
keeps the initial `-42` in EBP and shares the final status exit, and separates
the null/region `-1` epilogue from the stride failure. Twenty-five nested error/
stride joins collapse to two objects; a separate 25-state bad-pointer early-
return/goto/else family has twenty valid sources and six objects. Neither beats
the explicit-else control.

The palette initializer's first broad source family crossed entry guards,
color-count construction, and loop-local order over 120 candidates. A named
bitmap-header pointer preserves retail's otherwise redundant depth reload and
raises the body from 88.8478% to 94.6087%. A later real per-iteration index
snapshot raises it again to 95.1630%: it reproduces retail's EBX/EBP entry saves
and final restore order. The loop still retains a separate scaled old-index
temporary and allocates colors/index/shade to EBP/EDI/EDX where retail uses
EDI/EDX/ECX. Four follow-ups exhaust 66 scalar-type/update combinations, thirteen
zero-initialization orders, eleven coalescing forms, sixty header/count/loop
register-hint combinations, and twelve real member-reference/pointer bindings.
They produce six, two, five, four, and six distinct objects respectively without
exceeding the retained snapshot. This bounds the remaining register schedule
without changing the ordinary upload-helper boundary.

The upload helper retains its natural stack-resident status and failure-only
`-14` assignment at 77.1403%. A 97-state family crossed declaration position,
initialization and failure flow; its 77 retained states emit only two objects,
and no alternative improves the nested form. A nine-state storage diagnostic
likewise finds no natural register recovery: a volatile preinitialized status
reaches only 78.0702% and simultaneously drops the inlined initializer from
94.6087% to 82.8261%. Applying `/Og-` to the Victor profile breaks several
neighboring rows and is therefore not evidence for changing this unit.
A later 60-state failure-flow/resource-lifetime cross exhausts six emitted
objects and again leaves 77.1403% as the best ordinary implementation.

For `pcxinfo`, a 60-state family crossed extent construction, metadata store
order, and the final depth-normalization CFG. Four named PCX extrema restore
retail's load schedule and raise the body from 83.1429% to 91.8452%. A complete
72-state follow-up exhausts all 24 metadata orders against three normalization
forms. Storing planes, stride, palette type, then depth raises the body to
98.5714%; the other eleven Victor rows are unchanged. The combined condition
remains stronger than the two independent `if` statements (96.6667% under the
winning metadata order). A further 192-state family exhausts all coordinate-
declaration orders and eight shared-store CFG forms; six ordinary/goto forms
compile to the same retained object and none improves it. Eight nested-label/
switch controls produce two objects and no gain.

Retail nevertheless preserves its four-bit fallback comparison after the
monochrome/planes arm. An eight-state lvalue family shows why: projecting the
already stored integer `m_bpPixel` back to its source byte for that fallback
removes the candidate's redundant jump and raises the body to 99.0476%. The CFG
is now exact in all ten blocks, six branches and two returns. The residual is
only the output-byte memory compare versus retail's retained DL and the EBX/EDI
save order. Eight unprojected header/output combinations, ten depth snapshots,
twelve entry-declaration orders and ten named-predicate/value forms exercise 40
sources and yield twenty family-level distinct-object results without improving
this peak. `/Oa`, `/Ow`, `/Oi-`, `/Ob1`, `/Ot` and `/Op` controls are flat for
`pcxinfo` or damage sibling rows.

Two final raw-header families exhaust the remaining ordinary expression-tree
route. Sixty equality-tree alternatives produce thirteen distinct objects; an
XOR fallback preserves the ten-block retail flow and the live `DL` value, but
emits `xor dl, 4` rather than retail's `cmp dl, 4`. Sixty equivalent closed/open
one-value range predicates produce eleven distinct objects and either restore
C2's extra jump or add comparisons. Neither family exceeds 99.0476%. A bounded
nine-form inline-assembly diagnostic produces six objects and falls to 18.32%
or below because VC6 treats the block as a whole-function optimization barrier.
It is rejected rather than retained as a codegen patch. The natural output-byte
fallback remains the finished residual: all semantic operations, blocks,
branches, calls and relocations agree; only the byte compare source and coupled
EBX/EDI save order differ.

The palette reader has the same 21 CFG blocks, twelve branches, nine calls and
ten relocations as retail. Its broad declaration-scope family emits one object,
and putting the status call before the color-count initialization is worse.
Retail instead computes the real `buffer + 1` source pointer before the palette
`memset`; moving that declaration across the intrinsic raises the body from
85.2844% to 92.5688%. It simultaneously recovers retail's 0xAC frame, spilled
file handle, EBX color count and ESI filename. Index and countdown loop forms
are byte-identical. The remaining delta is EDI save shrink-wrapping and the
source/destination register pair around the copy loop. Moving the source
initialization earlier is worse, and five named/indexed destination cursors
fall to 82.5688%. A ten-form source/file-scope retry emits one object. A final
73-state old-C family hoists buffer, file, source and index in all 24 orders and
crosses nested, shared-goto and early-return flows: nested/goto forms reproduce
92.5688%, while early returns fall to 78.2569%. This bounds the residual without
inventing an extra operation to force EDI live at entry.

The bit-range extractor remains at 74.24%. Retail has seven CFG blocks and
three conditional branches like the reconstruction, but keeps two return
sites, saves EBX/ESI/EDI before the empty-count branch, and updates the first
remaining-count step with `lea eax,[eax+edx-8]`; the reconstruction merges its
tail and hoists `offset - 8` into EBP. The earlier count and empty-exit probes
tested those facts separately. An exhaustive 60-state follow-up crossed six
real empty-tail/cursor lifetimes with ten equivalent count-update spellings.
All states compiled, produced four distinct code/relocation results, and none
exceeded 74.24%; every arithmetic spelling collapsed within its control-flow
family. The two-return families score 51.14%, 55.32%, or 65.50%, so none is
adopted. This bounds that interaction but does not identify the missing source
or compilation-context fact.

The insertion helper now reaches 94.4444%. Candidate and retail already had
the same six CFG blocks, three branches, return, registers, calls and bit
operations, but the saved mask occupied different dead parameter homes.
A ten-form declaration/initialization family shows that declaring the signed
shift before the destination cursor places the mask in retail's dead `offset`
home and makes the entire prologue and epilogue exact. On that new parent,
rebased families exhaust seven update/store schedules, eight explicit
destination-byte lifetimes and twenty signed count-expression trees. They emit
two, one and one distinct objects respectively and do not improve the peak.
The only remaining instruction delta is candidate `lea temp,[shift-8]` plus
`add count,temp` before the shifts versus retail's later single
`lea count,[count+shift-8]`; every other block is exact.
Thirty-six further states cross a real loop-count copy with inclusive-end
snapshots, and seventy states recombine source-byte staging with all post-fix
store/update schedules. Both finite families emit only two objects and retain
the parameter-count control at 94.4444%.

`flipimage` now lives in the provisional `victor_flip.cpp` grouping. Retail
calls the bitmap validator twice, the dimension helper once, and the two
bit-range helpers twice each. Making all those bodies visible in the current
`victor.cpp` `/Ob2` context expands them and produces a 0% comparison. Keeping
their canonical declarations in the flip caller's unit restores all nine
named calls (including allocation and free). Status-scope reconstruction first
reaches 77.5040%; named source/destination depth snapshots then reproduce the
four-instruction retail comparison, and a real destination-stride snapshot
improves allocation setup, reaching 77.8629%. Thirty-two pointer register-hint
states, six declaration-lifetime states, eight source-row intermediates and
eight declaration orders are flat or worse. Six destination-stride forms emit
two objects and favor the retained snapshot; six row-distance forms emit three
objects and are worse. This is a body-visibility hypothesis, not proof of an
original library object name or boundary. The palette initializer and its
ordinary upload helper remain together because retail expands that helper.

A later extractor register-allocation family crossed 64 real cursor, count and
shift lifetimes after the structural family above. All 64 sources emitted the
same 74.24% object. The insertion helper's corresponding loop family attempted
50 states; 45 compiled into two distinct objects and none exceeded 94.4074%.
VC6 RTM and SP3 emit identical retained objects for both helpers. `/Oa` and
`/Ow` are worse, while `/Oi-`, `/Ox`, `/Ob1`, `/Ob0`, `/Oy` and `/Ol-` are
flat. These controls bound the residual register schedules without changing
the canonical helpers or manufacturing alternate declarations.

The reconstructed `loadpcx` body now has the same 73 CFG blocks, 37 branches,
two returns and 15 real calls as retail. A 60-state refill family identifies
the branchless nonnegative remainder clamp (`sets`/`dec`/`and`), raising the
body from 69.0159% to 74.0928%. Rechecking four validation structures in that
new context favors the two early exits and reaches 76.2573%; four failure-tail
gotos do not improve it. Forty-eight decode-state declaration orders then reach
76.4138%. Six nibble-arm forms recover retail's low-arm fallthrough, and a
seven-state result-lifetime follow-up identifies one full-width shared value.
That makes the complete 21-instruction nibble loop byte-identical and raises
the function to 78.4456%.

The remaining loader delta is dominated by a whole-function allocation wall:
retail carries the image/destination chain in EBX and the consumed-byte count
in ESI, while SP3 carries the image in ESI and spills the count. Six mode
classifiers, six status declarations, four parameter-storage forms, all 16
loop-state `register` combinations, eight consumed declaration scopes, ten
destination/address lifetimes, four shared switch exits and four palette-loop
orders each emit one unchanged object. Explicit gotos therefore do not recover
retail's shared row-advance block in this profile. These finite negative
controls leave the natural implementation intact rather than adding a dummy
operation solely to rotate registers.
A complete 64-state follow-up hoists and reorders the function prelude,
decode-state and allocation-success declarations while preserving runtime
initialization order. All 64 sources emit the same 78.4456% object. Two prior
60-state crosses likewise show that parameter/status/consumed ownership and a
meaningful reuse of status as the consumed-byte count are byte-flat.

## Closing the last two functions

A classified permutation campaign under SP3 (about 3,300 compiled states over
statement order, declaration order and scope, types, temporaries,
expression forms, inline helper boundaries, `register`, unit context,
includes and flags) closed both remaining functions. The levers were
statement order, declaration order and one expression form; every other
dimension was flat or worse:

- `victorAllocateImage` (99.37%): computing the palette byte count before
  the row stride gives retail's EBP/EDI width and height and its separate
  palette-size/total registers.
- `loadpcx` (92.59%): computing the destination before the copy width
  (95.82%), initializing the row count and read index before the refill
  counts (97.57%), declaring the locals C-style at the top of the function
  (98.71%), and writing the refill point as `limit = buffered - 2 * rowBytes;
  refillAt = limit <= 0 ? buffered : limit;` (100%). With top declarations,
  VC5's register choices follow declaration order: the refill counts precede
  the input buffer, which precedes its read index. Natural orders that break
  either relation lose 0.03-1.4%.

Under SP3 the 64 type combinations that keep the semantics compile
identically, and `register`, include sets and probe declarations
before the function never move the allocation. Flags other than the
pinned profile (`/G6`, `/Oa`, `/Ow`, `/Oi-`, `/Oy-`, `/Og-`, `/Os`, `/O1`)
are all worse. Compiling the same source with the C front end gives the
same allocation, so the C++ build is kept. Probe and
search scripts were disposable and are not kept.

## Shared declarations and the editors' last register mismatch

The pinned game and both Complete editors contain the same 132-byte
`Store1bppBits_`, after accounting for its two mask-table addresses. Its
last operation loads the destination into BL, combines the inverse mask and
saved bits in CL, then stores CL. The current-source game MAX was already
100%, but later builds used DL for this operation; both editors therefore
remained at 99.54%. A recorded MAX is not a claim about today's object.

The last exact checkpoint predates the move of the lock cleanup bodies to
`victor_locks.cpp`. That move added eight lock-storage extern declarations to
`victor.h`, visible even to the unrelated bit helpers. Moving those externs
to `victor_locks.h`, included only by the defining `victor.cpp` and the
consuming `victor_locks.cpp`, restores the exact insertion bytes without
changing either bit helper. The shared lock type remains in `victor.h`.
This is an ordinary declaration-ownership choice supported by the actual consumers;
the original vendor header layout is not recovered. Equivalent rewrites of
the final mask expression and the shared NO_STRICT define were byte-flat.

The TIFF member's own layout types stay in `savetif.c` for the same
reason. `VictorTiffIfdImage`, and on 2026-12-04 `VictorTiffCompression`
alone or with `VictorTiffCompressionOption` and `VictorTiffCodecOptions`,
each return `Store1bppBits_` to the DL form (100% to 99.54% in the game)
when declared at the end of `victor.h`; no other section of the fourteen
Victor objects changes. Only `savetif.c` reads the four types, and the
cleanliness board's `.cpp`-local floors admit them there.

This is another reason to inspect a shared interface's consumers when a
small register residual appears after unrelated work. It does not justify
unused declarations, arbitrary header permutations, or changing a helper's
semantics to steer allocation.

## Linked data of unlinked Victor code

Retail keeps the data of Victor objects whose functions it drops: the JPEG,
TIFF, TGA, CCITT and colour-reduction tables between the DirectPlay GUIDs and
zlib in `.rdata` (0x643e38-0x644450), `.data` (0x68d278-0x68d77c) and `.bss`
(0x6aad24-0x6ab15c). No linked code reads them apart from the two bit masks,
the PCX palette and scratch rows, and the lock cleanups. The tables whose
extents their content fixes are declared by name: the ITU T.81 Annex K
quantization and Huffman tables, the zigzag and coefficient-offset
permutations, the 6x6x6 colour-cube, dither, `/51` and `%51` tables, the
T.4 code tables, the TIFF 6.0 IFD image with its value area and header, the
TGA footer signature, the eight module locks and the cleanup-pointer table.
The data at 0x68d678..0x68d6f0 contains four lists of pairs of dwords.
Each list begins with the uncompressed TIFF tag and ends with `{0xffff, 0}`.
The first also maps CCITT RLE, Group 4 and PackBits. The other three use
PackBits, LZW or both. The second dword distinguishes eleven Victor options
across the lists. The roles of the 32 bytes before the lists and the 80
bytes after them are unknown. All 232 bytes of this object and all 2,778
initialized bytes across the 38 declared Victor data objects agree with
each of the three Windows images after resolving pointers. The TIFF tag
values are documented in the [LibTIFF tag reference](https://libtiff.gitlab.io/libtiff/api/group__libtiff__public__tiff__tags.html).

The 120-byte PCX member data at 0x68d2d8, parts of the TIFF writer defaults
at 0x68d628 and (until lane VR3) the eight bytes at 0x68d768 still have no surviving caller
to establish their roles. Each of these three ranges and the 232-byte TIFF
range occurs once in each of 20 historical Windows map and campaign editors
(RoE, AB, SoD and localized releases). Disassembly shows no direct code
operand into any of the four ranges. The neighboring PCX palette has live
code references in all 20 editors. Names throughout this inventory are inferred.

VC5 starts every object's `.data`, `.rdata` and `.bss` 8-byte aligned and
aligns a variable of eight bytes or more to 8, so the zero bytes behind an
unaligned end (behind each 12-entry Huffman value list, the TIFF type sizes,
the cleanup table) remain unclaimed padding. The `.bss` gaps between the
locks (12 to 492 bytes) are the lock members' other statics; nothing linked
reads them. Their extents are accounted for member by member in "The lock
members' .bss" below.

The cleanup table points at nine bodies: `vendor/victor-4.11/victor.cpp` claims
`victorReleaseNothing`, a bare `ret` at 0x603b10, and each lock member
claims its own `victorDestroyLock<n>`, eight 31-byte `if (m_initialized) {
DeleteCriticalSection(&m_section); m_initialized = 0; }` cleanups at
0x604620-0x604700, one per `VIC_CRITICAL_SECTION` in address order. With the bodies
claimed the table's raw initializer comparison resolves every pointer.

## Library members

The game links Victor as a library (`library = "victor"`), so LINK places
its members after every game object in the order it pulls them: it walks
the list of unresolved symbols in order and appends each pulled member's
own externals to the end of the list (the candidate reproduces this). Each
section of the image shows that one member order. All three images link
the same library: the editors' `.text` and data have the game's relative
layout (h3ccmped's code from 0x462db0 has the game's offsets from 0x603810).

Victor is C: its three uninitialized globals (`g_victorDibMode` and
the two GDI entry points) are COMMON symbols at the end of retail's `.bss`
(0x6abaa4..), among the other images' commons, and the locks, which lie in
the members' own `.bss`, are file statics. Each owning VC5 object now
emits its own 28-byte lock and its 31-byte cleanup. All eight cleanups in
all three images read the initialized flag at +0x18 and pass the base to
`DeleteCriticalSection`. Both editors' placements identify the internal
symbols through these references. The cleanup table in the allocation member pulls
those eight members in, together with their tables, while `/OPT:REF` (VC5's
`/O2` implies `/Gy`) drops the rest of their code.

The order, by section:

| member (unit) | `.text` | `.rdata` | `.data` | `.bss` |
| --- | --- | --- | --- | --- |
| `victor`: allocation, validation, cleanup table | 0x603590-0x603b10 | | 0x68d278 table | (commons at the end) |
| `victor_flip` | 0x603b20 | | | |
| `savepcx` | 0x603e00 | | 0x68d2a0 palette, scratch rows | |
| `savepcx` | 0x6042a0 | | | |
| `savepcx` (pulled last in the candidate, see below) | 0x604510-0x604614 | | | |
| `wtavg` (lock 0) | 0x604620 | | | 0x6aad38 |
| `cover` (lock 1) | 0x604640 | | | 0x6aad60 |
| `colproc` (lock 2) | 0x604660 | | | 0x6aad98 |
| `prtimage` (lock 3) | 0x604680 | 0x643e38 dither matrix | 0x68d2d8 diffusion taps | 0x6aade0 |
| `savejpg` (lock 4) | 0x6046a0 | 0x643e78 | 0x68d350 JFIF pointer, EOI, "JFIF" | 0x6aafe8 |
| `savetif` (lock 5) | 0x6046c0 | 0x6440e8 | 0x68d360 CCITT codes, IFD image, 40 B, header, 232 B | 0x6ab0c0 |
| `savetga` (lock 6) | 0x6046e0 | | 0x68d738 footer, pointer, "Victor Image" | 0x6ab100 |
| `savebmp` (lock 7) | 0x604700 | | 0x68d768 six row factors (lane VR3, extent from SoD) | 0x6ab140 |
| `onebit` | 0x604720 | 0x644120 masks | low-bit masks | |
| `victor_palette` (pulled after the bits, through the colour-reduction member) | | 0x644130 colour tables | | |

The PCX kernels are the one place the candidate's code order still
differs (retail: kernels, lock cleanups, bits; candidate: lock cleanups,
bits, kernels). The allocation member names the cleanups (through the table)
and `flipimage`'s member names the bits before `loadpcx`'s member names the
kernels, so a kernel member of their own is pulled last. For retail's order
the kernels' symbols must be on the list ahead of the cleanup table's: the
kernels inside a member the game pulls directly (the `pcxinfo` or `loadpcx`
member), or dropped code ahead of the table in the allocation member naming
them. The first needs per-function optimization: the kernels need `/O2
/Og-` (see above), and under that profile `pcxinfo` falls to 22%,
`loadpcxpalette` to 15% and `loadpcx` to 27% (measured 2026-12-03 with
the five functions in one unit). Neither reading can be confirmed from
retail's bytes. The register saves the kernels keep (EBX unused by the RLE
decoder) are also what MASM's `PROC USES ebx esi edi` emits, so the kernels
may have been an assembly module; that does not change the member problem.
(Resolved by the one PCX object: the kernels' exits to C labels keep them
unoptimized and out of line under the archive's profile.)

String literals are COMDATs placed behind their object's plain `.data`
(`/Gf` comes with `/O2`): retail's "JFIF" directly behind the EOI bytes and
"Victor Image" directly behind the TGA pointer put a member boundary behind
each, so the JPEG, TIFF, TGA and bits data are four objects. The bits
member's `.rdata` (0x644120) stands between the TIFF tables and the colour
tables while its code is the last of the library: the colour tables come
from a member pulled after it.

Inferred choices (each listed in docs/reference/link-layout.md): the
8-byte stretch in the bits member; the 40- and 232-byte stretches in the
TIFF member (they share its records' PackBits code). The lock of each
member, the print member's 64 + 120 bytes and the colour tables' member
were inferred too until the period DLLs fixed them (see "The cleanup table
and the lock members" below; lane VR2 moved them).

Retail's Rich header counts 69 objects without `@comp.id`, 21 of them
Victor's (lane E's census): this layout has 14 members, the other seven
are members that only dropped code reached and that contribute nothing.
The dropped code also named `GetProcAddress`, `LoadLibraryA` and
`GetVersion` (the second KERNEL32 run of the import pull order starts with
them, ahead of the allocation member's `GlobalFree`) and loaded `malloc`
ahead of `calloc`; neither is reproduced.

The surviving game code only reads the DIB mode at 0x603590 and calls
through the two GDI pointers at 0x603720, 0x603871 and 0x603a93. No
direct write to these three commons survives. The game contains no
`CreateDIBSection` or `SetDIBColorTable` name string. The Windows map
editor's extra `GDI32.DLL` literal at the calls in 0x5085eb and 0x508621
belongs to MFC's `CDC::GetLayout` and `SetLayout`. Its
`CreateDIBSection` name is part of the import table. These images do not
identify a Victor lookup by name versus ordinal, or a particular
function or archive member containing the lookups.

## Members, their imports and the seven missing members (2026-12-05)

Per member, the functions each image keeps and what they import (the
editors' copies are the same bytes and name the same imports). The DIB
mode and the two GDI entry points are the commons `g_victorDibMode`,
`g_victorCreateDibSection` and `g_victorSetDibColorTable`; nothing linked
writes them.

| member (unit) | functions kept | KERNEL32 | USER32 | GDI32 | LIBCMT |
| --- | --- | --- | --- | --- | --- |
| `victor` | `allocimage`, `freeimage`, the allocation worker, palette upload, two validators, grey palette, minimum dimensions, `victorReleaseNothing`; the cleanup table | GlobalAlloc, GlobalLock, GlobalHandle, GlobalUnlock, GlobalFree, IsBadReadPtr | GetDesktopWindow, GetDC, ReleaseDC | DeleteObject, CreateCompatibleDC, SelectObject, DeleteDC (CreateDIBSection and SetDIBColorTable through the commons) | |
| `victor_flip` | `flipimage` | | | | calloc, free |
| `savepcx` | `loadpcx` | OpenFile, _llseek, _lread, _lclose | | | malloc, free |
| `savepcx` | `pcxinfo`, the palette reader | OpenFile, _llseek, _lread, _lclose | | | calloc, free |
| `savepcx` | RLE decoder, plane unpacker, RGB-planes converter | | | | |
| `wtavg`, `cover`, `colproc`, `prtimage`, `savejpg`, `savetif`, `savetga`, `savebmp` | lock cleanups 0..7 (and the print, JPEG, TIFF and TGA tables) | DeleteCriticalSection | | | |
| `onebit` | bit insert and extract | | | | |

Correspondence with the library's own modules. Victor's public API is
grouped by task, one entry point per file format and operation:
image buffers (`allocimage`, `freeimage`, `copyimage`, `zeroimage`,
DIB/DDB conversion), per-format readers, writers and info calls
(`loadpcx`, `savepcx`, `pcxinfo`, and the same triple for BMP, GIF, TIFF,
TGA and JPEG), geometry (`flipimage`, `mirrorimage`, rotations, resizing)
and colour reduction (palette matching, dithering). The six names
Dreamcast's stubs give (`pcxinfo`, `allocimage`, `loadpcx`, `freeimage`,
`flipimage`, `savepcx`; dc 0x80148..0x8015c, called by `Bitmap8Bit`) are
all PCX or buffer calls. Read against that API, our members stand for:
the buffer-management module (`victor`: allocation, release, validation,
palette, the cleanup table of every locked module); the geometry module
holding `flipimage` (`victor_flip`, with the bit helpers `onebit` it
calls); the PCX reader and the PCX info call as two members (the member
boundaries above); the PCX assembly kernels; and eight modules that keep
nothing but a lock, three of them with the JPEG, TIFF and TGA tables.
None of the real object names survives. `loadpcx` and `pcxinfo` being
separate members makes a separate `savepcx` member the likely shape, but
the image cannot tell a dropped `savepcx` in a linked member from one in a
missing member. (Lane VR2: once `Bitmap8Bit` names it, the Rich count does;
see "Bitmap8Bit and savepcx" below.)

What the missing Victor code supplies. Rich 0/0 is retail +7 in all three
images, presumably the same seven members in each. The imports of everything only
dropped code reached (the seven members and the dropped functions of the
fourteen) are counted in Rich 1/0 and fixed per run by the IAT
(docs/reference/link-layout.md, "Where the dropped imports were loaded"):

| image | pass 2 KERNEL32 | pass 2 USER32 | pass 2 GDI32 | of which not Victor |
| --- | ---: | ---: | ---: | --- |
| game | +9 or +11 | new run of 2 | +21 or +19 | LIBCMT's two extra members (10/8168 +2) share the KERNEL32 count |
| h3maped | +2 | 0 | +10 | none (10/8168 equal) |
| h3ccmped | +3 | 0 | +11 | one KERNEL32 import: its extra LIBCMT member (10/8168 +1) |

An import already loaded by an earlier member is not counted again, so the
counts differ by what each image's own objects already import. They bound
the dropped Victor import set S:

- GDI32: the game's objects import 6 GDI32 functions, the map editor's 66,
  the campaign editor's 56 (all of the campaign editor's are the map
  editor's). S holds at least 21 (or 19) GDI32 functions, at least 11 (or
  9) of them among the map editor's imports, and exactly one more of the
  map editor's ten that the campaign editor lacks than of the rest: one of
  CreatePen, Ellipse, GetPixel, GetRegionData, LineTo, MoveToEx, Polyline,
  Rectangle, SetROP2, SetTextAlign (GetPixel is the plausible library
  call).
- USER32: two functions the game does not import and both editors do (the
  editors add none); the campaign editor's USER32 set is the map editor's
  minus 20, so both lie in the campaign editor's.
- KERNEL32: two (map editor) and two (campaign editor, if its extra
  LIBCMT member brings the third) not otherwise imported, none of them among the fifteen the map
  editor imports and the campaign editor does not. GetVersion,
  LoadLibraryA and GetProcAddress open the game's second KERNEL32 run,
  ahead of the allocation member's GlobalFree: dropped Victor code loaded
  them first (the dynamic CreateDIBSection lookup that writes the
  commons), but they are named imports, not part of these counts.

## Period copies of the library (lane VR, 2026-12-05)

Builds of Victor for 32-bit Windows that shipped as DLLs with other
products were parsed (never run; scratch tools in `build/victor-vr/`).
Each DLL links the library's objects in its own order, so neighbouring
functions in its `.text` are module neighbours. Its exports name the public
entry points, including the internal helpers `checkrange_`, `checkrange1_`,
`CreateDefaultPalette_`, `Store1bppBits_` and `Align1bppBits_`.

| DLL | built | linker | file API | DIB sections | cleanup table |
| --- | --- | --- | --- | --- | --- |
| `dv95_9606` | 1995-08-31 | 2.23 | OpenFile, `_lread`, LocalAlloc | | |
| `corel8` | 1995-10-25 | 2.23 | OpenFile, `_lread`, LocalAlloc | dynamic | 9 |
| `sd95` | 1995-12-14 | 2.23 | OpenFile, `_lread`, LocalAlloc | dynamic | 9 |
| `dv95_124` | 1996-04-10 | 3.10 | OpenFile, `_lread`, LocalAlloc | dynamic | |
| `demvic32` (demo 4.11) | 1996-07-03 | 2.23 | OpenFile, `_lread` | dynamic | 9 |
| `repfiles98` (= `mm35`, rebased) | 1997-02-03 | 2.23 | OpenFile, `_lread`, `_lwrite` | dynamic | 9 |
| `setupr6`, `radtools` | 1999 | 5.0 | CreateFileA, ReadFile | imported | 11 |

Their version resources read FileVersion 4.05 (`corel8`), 4.08
(`dv95_124`), 4.10 (`demvic32`), 4.12 (`repfiles98`, `mm35`) and 5.00
(`radtools`). The source directory is named after 4.12
(`vendor/victor-4.11`), the closest build available; retail may be a
nearby 4.1x build (see the GDI32 surplus below).

Retail's retained `loadpcx` and `pcxinfo` use OpenFile, `_llseek`, `_lread`
and `_lclose`, and its allocation worker calls CreateDIBSection through a
pointer: the 1995-97 generation. In those DLLs `DllMain` resolves the
pointer. On attach it calls GetVersion, then `LoadLibraryA("GDI32.DLL")` and
GetProcAddress for CreateDIBSection and SetDIBColorTable. On detach it calls
FreeLibrary and then the cleanup table. That is the dropped writer of
`g_victorCreateDibSection` that opens retail's pass-2 KERNEL32 run, and it
lies directly ahead of the allocation worker (repfiles98 0x415470). The 1999
builds import CreateDIBSection and use CreateFileA. They are newer than
retail's library.

### The cleanup table and the lock members

The 1995-97 table has nine entries. `DllMain` calls them from the last to the
first. Each entry is the lock cleanup of one module: GIF, BMP, TGA, TIFF,
JPEG, print, colour matching (`matchcolorimageex`), `cover`, `wtaverage`.
Retail's table holds `victorReleaseNothing` and then locks 7 down to 0. GIF
(LZW) was compiled out to a bare return, and by table position the locks
are:

| lock | module | retail cleanup |
| --- | --- | --- |
| 0 | `wtaverage` | 0x604620 |
| 1 | `cover` | 0x604640 |
| 2 | colour matching | 0x604660 |
| 3 | print | 0x604680 |
| 4 | JPEG | 0x6046a0 |
| 5 | TIFF | 0x6046c0 |
| 6 | TGA | 0x6046e0 |
| 7 | BMP | 0x604700 |

This replaces the inferred "JPEG, TIFF and TGA take locks 0, 1, 2": they
are locks 4, 5 and 6. The data bytes are the same. The 64 bytes at retail
.rdata 0x643e38 and the 120 bytes at .data 0x68d2d8 are read in every DLL
by the print module's halftone helpers (repfiles98 0x407284, 0x407350,
0x4073ec). They are the print member's data, which is pulled ahead of the
JPEG member. They are not JPEG's or `loadpcx`'s data.

### Our members against repfiles98

| member (unit) | repfiles98 |
| --- | --- |
| `victor` | `allocimage` 0x415848, worker 0x4155b8, `freeimage` 0x41589c, `updatebitmapcolortable` 0x415db8 (upload), `checkrange_` 0x415e38, `checkrange1_` 0x415f30, `CreateDefaultPalette_` 0x4157b0, minimum dimensions 0x415f50 |
| `victor_flip` | `flipimage` 0x404a30 |
| `onebit` | `Store1bppBits_` 0x4060a4 (insert), `Align1bppBits_` 0x40612c (extract) |
| `savepcx` | `loadpcx` 0x40f1d0 |
| `savepcx` | `pcxinfo` 0x40f774, `loadpcxpalette` 0x40f360 (the palette reader) |
| colour tables (in `onebit`) | shared by `colordither`, `convert8bitto1bit` and the reduction helpers 0x401d64, 0x402090 |

`savepcx` (0x40f998, with helpers 0x40fa9c, 0x40facc and 0x40fc34) opens
its file with OpenFile and writes with `_lwrite`.

### Dropped imports per version

These are the imports of the allocation, flip, PCX and bit members and the
eight lock modules, plus their call closure, that the retail image does not
otherwise hold (`build/victor-vr/tools/evalS.py`):

| | game | h3maped | h3ccmped | target (lane IM) |
| --- | --- | --- | --- | --- |
| KERNEL32 | 7 + LIBCMT | 2 (IsBadHugeReadPtr, `_lwrite`) | 3 (+ GetTempPathA) | 9/11, 2, 3 |
| USER32 | 2 (CopyRect, GetWindowTextA, print) | 0 | 0 | 2, 0, 0 |
| GDI32 | 19 | 11 | 13 | 21/19, 10, 11 |

Only repfiles98 gives both editors' KERNEL32 counts: demvic32's JPEG lacks
IsBadHugeReadPtr, and the 1999 builds lack `_lwrite`. The GDI32 surplus
holds in every version from 1995 to 1999:

- The view function in the allocation module calls `victowinpal`
  (CreatePalette).
- The print module's frame helper imports both CreatePen and Rectangle.

The import-run model accepts h3ccmped's counts only as KERNEL32 +3 / GDI32
+11, and +2 / +12 fails one DLL (IM's `runsearch2`).

### Restored members and functions (lane VR)

Every function below has no retail body: nothing calls it and `/OPT:REF`
drops it. Each is reconstructed from repfiles98's code, with the address
recorded beside it. Its bytes are not compared (`victor_savepcx` is
`compare = false`). Its imports and references are the point.

- `victor`, the allocation member:
  - Ahead of `allocimage`: the library initializer (repfiles98's `DllMain`,
    0x415470) and the cleanup runner (0x4155a0). Placed there, as in the
    DLL, their GetVersion, LoadLibraryA and GetProcAddress open the pass-2
    KERNEL32 run ahead of the worker's GlobalFree, exactly as in retail.
    Defined at the end of the file, they came after IsBadReadPtr.
  - The initializer's attach count is this member's zero dword at
    0x68d29c, behind the table. In repfiles98 it lies directly ahead of the
    table.
  - Behind the retained functions: `zeroimgdes`, `allocDIB`, `copyimgdes`,
    `imageareatorect`, `recttoimagearea`, `setimagearea`, `setupimgdes`
    and the colour-count helper (0x4159e0).
  - All nine retained functions stay exact.
- `victor_savepcx`, a member of its own (lane VR2 moved it into the
  `pcxinfo` member, see below): `savepcx` (0x40f998), the header
  writer (0x40fc34), the row writer (0x40facc), the palette packer
  (0x40fa9c) and the two RLE encoding kernels (assembly in the DLL, 0x40fd20
  and 0x40fd90). At that stage declaring `savepcx` in `pcx.h` changed
  `Store1bppBits_` to the DL form (100% to 99.54%). The shared declarations
  below now preserve both functions.

Game relink after these: `rich` 44 to 43, `imports` 261 to 252, `data` 18
to 10, Rich 1/0 235 to 236 (FreeLibrary). `code-order` moved from 221 to
229 in game objects only; the editors: h3maped `data` 26 to 18, `code-order` 477 to 486, h3ccmped `code-order` 123 to 129, imports unchanged (408, 388: both already import the initializer's functions in pass 1). The fold survivors' order follows the qsort over
every COMDAT, so the order shifts whenever the count of dropped COMDATs
changes (lane IM2 saw the same).

### Lane VR2: the print cascade and the lock re-mapping

- The lock members are re-mapped to the cleanup table's order (lane VR2):
  `wtavg`, `cover`, `colproc`, `prtimage`,
  `savejpg`, `savetif`, `savetga` and `savebmp` hold locks 0
  to 7. The JPEG, TIFF and TGA tables keep their bytes and order. The
  print member takes the 64-byte dither matrix (from the JPEG member) and
  the 120 bytes of diffusion taps (from the `loadpcx` member).
- `prtimage`, the print module (repfiles98 0x406948..0x4074dc):
  `VicAbortProc` 0x406948, `printimage` 0x4069c4 and its worker 0x4069ec,
  `printimagenoeject` 0x406b20, `printimagestartdoc` 0x406b48,
  `printimageenddoc` 0x406ba0, the stretched print 0x406bc8, the halftone
  print 0x406cb8, the page-area conversion 0x406f50, the frame 0x407000,
  the band flush 0x407058, the halftone row loop 0x40709c and row 0x407284,
  and the three external halftone kernels 0x407350, 0x407390 and 0x4073ec
  (the DLL's `convert8bitto1bit` calls them too). Its state (the page area,
  the progress count, the abort flag and the callback) is `.bss`, not
  claimed. 0x406680, which the DLL places just ahead, is `pixellize`'s
  worker, not print code.
- `copy` (0x403d44..0x403fc0): `copyimage`, its palette and
  bits workers, `copyimagebits`, `copyimagepalette`.
- `resize` (0x407630..0x407d98): `resize`, the overlap test, the
  scale map (the print member calls it) and the three row resamplers.
- `onebit` gains the bit-range clear 0x40624c (the monochrome
  resampler's).

Relinks after the print cascade and the re-mapping: game `rich` 43 to 24,
`imports` 252 to 233, `data` 10 to 18, `code-order` 229 to 224; h3maped
`rich` 21 to 13, `imports` 408 to 315, `data` 18, `code-order` 486 to 501;
h3ccmped `rich` 24 to 15, `imports` 388 to 332, `data` 0, `code-order` 129
to 130. The game's new `data` findings are 4-byte vtable slots and two
1-byte temporaries in game objects (forcefeedback, sacrifice_window,
seerhut): fold-survivor choices that move with the COMDAT count, like
`code-order`, not Victor bytes.

### Lane VR2: the view functions and the colour cascade

The allocation member's view functions (repfiles98 0x415a08..0x415db5:
the drawing worker 0x415a08, the display reduction 0x415bc4, `viewimage`
0x415ca4, `viewimageex` 0x415cc8) stand between `freeimage` and the
palette upload, as in every period DLL. They pull five members, none
with a retail body:

- `victor_palconv`: `victowinpal` 0x4152f0, `wintovicpal` 0x415398.
  `usetable` (0x4152d4) stands directly ahead of them in the 1995-97
  builds but apart from them in `dv95_124`, and its worker (0x413fa4)
  would pull a member of its own; it is not reconstructed.
- `rgbtopal`: `convertrgbtopal` 0x407d98, `convertrgbtopalex`
  0x407db0, `convertpaltorgb` 0x407e68 and the palette-image operation
  wrapper 0x408028.
- `victor_mediancut`: the optimized palette 0x403360 and its helpers
  0x4035e4, 0x4036d0, 0x4037ac, 0x4037fc, 0x403848.
- `victor_colorreduce`: `colordither` 0x401a94, the palette expansion
  0x401d0c (`matchcolorimageex` calls it too), the two ordered-dither row
  kernels 0x401d64 and 0x401df8, `colorscatter` 0x401e54 and its row
  kernel 0x402090.
- `victor_palette`: `defaultpalette` 0x416038 and `rainbowpalette`
  0x4160b4, with the colour tables. repfiles98's `.data` order puts the
  tables (its 0x41edb8..0x41f0d8, the same 800 bytes as retail's
  0x644130..0x644450) in the object between `Victorversion` and
  `wtaverage`, the one holding these two functions. The colour-reduction
  member names the tables and the two functions, so LINK pulls this member
  after the bits member, which is retail's `.rdata` order. This replaces
  the inferred placement of the tables in `onebit`.

`colproc` (lock 2) gains the colour-matching module (0x402248..
0x403018: `matchcolorimage`, `matchcolorimageex`, the row matcher, the
octree and sorted-palette searches and their builders). `onebit`
gains the set-bit-range helper 0x406198, which reads the bits member's
low-bit masks (repfiles98 keeps the masks with the bits module's data).
0x416198, behind `rainbowpalette`, is `wtaverage`'s row kernel (it reads
`wtaverage`'s weights), not the palette module's.

Rich `@comp.id 0/0` now matches retail in all three images (69, 80, 80):
the view cascade adds exactly the five members retail's count lacked.
Relinks after it: game `rich` 24 to 12, `imports` 233 to 169, `data` 18 to
14, `code-order` 224 to 222; h3maped `rich` 13 to 4, `imports` 315 to 147,
`data` 18, `code-order` 501 to 480; h3ccmped `rich` 15 to 6, `imports` 332
to 247, `data` 0, `code-order` 130 to 119. Rich `1/0` (import objects) is
now short of retail by 10, 2 and 3: the editors are no longer over in any
DLL, and the GDI32 surplus measured by the import-run model does not show
in the link.

### Lane VR2: Bitmap8Bit and savepcx

`src/Game/bitmap8.cpp` now holds `Bitmap8Bit` (Dreamcast bitmap8.obj and
Loki h3maped: three constructors, the destructor, `import`, `clear`,
`exportPCXFile`, `importPCXFile` and Loki's seven accessors), none of it
with a retail body. Its `exportPCXFile` names `savepcx`, so LINK loads the
member that defines it. As a member of its own, `savepcx` made Rich 0/0
70 against retail's 69 (and nothing else moved: `imports` 169 to 171 with
`_lwrite`, `code-order` 222 to 214). Inside the `pcxinfo` member or the
`loadpcx` member the count matches again (69), with the same `imports`
(171) and `code-order` (214) either way, and `pcxinfo` and
`loadpcxpalette` stay exact. The writer therefore shares a linked
member; it stands in the `pcxinfo` member, its neighbour in every period
DLL. The game now gets the writer declaration from `pcx.h`.

The editors have no `Bitmap8Bit`, but they link the same `pcxinfo` member,
which now carries the writer's `_lwrite`: Rich 1/0 moves to retail -1 in
h3maped (525 of 526) and -2 in h3ccmped (502 of 504), the pass-2 KERNEL32
import the editors' counts predicted. Relinks against the view cascade:
game `rich` 12 to 11, `imports` 169 to 171, `data` 14, `code-order` 222
to 214; h3maped `rich` 4 to 3, `imports` 147 to 252, `data` 18,
`code-order` 480 to 486; h3ccmped `rich` 6 to 5, `imports` 247 to 119,
`data` 0, `code-order` 119 to 124. The `imports` swings follow the IAT
qsort, which reorders whenever one more thunk is loaded.

### Lane VR2: the GDI32 surplus does not stand in the link

The import-run model left both editors one or two GDI32 imports over in
every DLL version (the view's `CreatePalette` through `victowinpal`, the
print frame's `CreatePen` and `Rectangle`). With the print and view
cascades and the PCX writer linked, Rich 1/0 (import objects LINK loads)
is retail -1 in h3maped (525 of 526) and -2 in h3ccmped (502 of 504), with
all three of those GDI32 imports loaded. The modules still missing (JPEG,
TIFF with its codecs, TGA, BMP, `wtaverage` and `cover` with the
arithmetic helper 0x414e80) and their call closure import only two names
the editors do not already load: IsBadHugeReadPtr (JPEG, both editors) and
GetTempPathA (TIFF's `savetifpage`, h3ccmped only). That closes both
counts exactly, so the 1997 build fits the editors with no GDI32 surplus
and no source-level difference is needed. (The game would gain
IsBadHugeReadPtr, lstrcmpA, GetTempPathA, GetTempFileNameA and lstrcpyA:
261 + 5 against retail's 270; the rest are the game's own open items in
docs/reference/link-layout.md.) The count does not prove the same set; the
`imports` order metric settles that once the modules are in.

### Lane VR3: the JPEG, TIFF, TGA and BMP modules

- `savejpg` (lock 4) gains the JPEG module (repfiles98
  0x40b9e0..0x40f1d0): `loadjpg`, `loadjpgfrombuffer`, `savejpg`,
  `savejpgtobuffer`, `jpeginfo`, `jpeginfofrombuffer` and their workers, a
  baseline decoder and encoder (header parser, Huffman build, decode and
  encode, the integer DCTs, colour conversion, subsampling) and the
  memory-file channels the buffer variants read and write through. Its
  scan loops catch the exceptions (RaiseException) that read and write
  errors raise. The header parser reads the JFIF identifier and the
  encoder the standard tables and the EOI bytes, all of them the
  member's retained data. Its state is `.bss`. The lock cleanup stays
  exact in all three images.
  Relinks: game `rich` 11 to 9, `imports` 171 to 170, `data` 14 to 18,
  `code-order` 214 to 215, Rich 1/0 261 to 263 (IsBadHugeReadPtr,
  lstrcmpA); h3maped `rich` 3 to 2, `imports` 252 to **0** (the whole
  import table equals retail's), `data` 18, `code-order` 486 to 490, Rich
  1/0 equal (526); h3ccmped `rich` 5 to 4, `imports` 119 to 241, `data` 0,
  `code-order` 124 to 131, Rich 1/0 503 of 504 (GetTempPathA, the TIFF
  writer's, remains). h3maped's remaining `rich` entries are LIBCMT's
  11/8447 and 12/7291, not Victor's.
- `savetga` (lock 6) gains the TGA module (0x40fdd0..0x410c4c):
  `loadtga`, `loadtgapalette`, `savetga`, `tgainfo`, the header and
  footer reader, the run-length unpacker and packer, the pixel and colour
  map converters and the header writer (lstrcpyA of the software name).
  repfiles98 writes the footer from a 26-byte record (two zero offsets and
  the signature, 0x41e778) and compares against a second copy of the
  signature (0x41e7a8). SoD confirms both objects below. `loadtgapalette` closes an unopened
  handle when the file has no colour map (a retail bug, kept). Relinks:
  game `rich` 9 to 8, `imports` 170 to 161, `code-order` 215 to 216, Rich
  1/0 264 (lstrcpyA); h3maped unchanged (`imports` 0); h3ccmped
  `code-order` 131 to 129, Rich 1/0 503 of 504.
- `savebmp` (lock 7) gains the BMP module (0x408ce4..0x409cc8):
  `loadbmp`, `loadbmppalette`, `savebmp`, `bmpinfo`, the header reader
  (OS/2 core headers widened), the RLE8 and RLE4 unpackers, the RLE8
  packer and the palette converters. Its pixel reader indexes
  repfiles98's 0x41e274. In Complete the eight-byte interval between
  the TGA data and the masks contains six row factors at 0x68d768 and
  two bytes of alignment. In Chinese SoD the operand at 0x73f345
  addresses 0x81870b plus the layout number (1 through 6), giving
  0x81870c for the first entry. The 1-, 4-, 8- and 24-bit rows and the
  RLE4 and RLE8 rows use `{0, 2, 0, 0, 2, 1}`. VC5 gives this array
  four-byte alignment. Counting the two trailing zeroes as entries
  instead requires eight-byte alignment and puts the first factor
  four bytes late. In both cases the next member's bit masks start at
  0x818718. The shared six-entry table fits both links.
  The cleanup stays exact. Relinks: game `rich` 8, `imports` 161,
  `code-order` 216 to 228; h3maped `code-order` 490 to 487; h3ccmped
  `code-order` 129 to 124; Rich 1/0 unchanged (264, 526, 503).
- `wtavg` (lock 0) and `cover` (lock 1) gain
  `wtaverage` (0x4161e8) with its row kernel (0x416198) and `cover`
  (0x404058) with its row kernel (0x403fc0). Both call the two-image row
  driver 0x414e80 and, through it, its palette helper 0x415258. In
  repfiles98 those two stand directly ahead of `usetable`, `victowinpal`
  and `wintovicpal` (0x4152d4..), so they go into the linked
  `victor_palconv` member as `twoimagefcts_` (declared in
  `victor.h`): Rich 0/0 stays 69/80/80. The driver reaches the colour
  cascade members already linked (`ConvertPalToRGB_`,
  `convertrgbtopalex`, `convertpaltorgb`, `allocDIB`, the bit helpers).
  No imports change (game 1/0 264, h3maped 526, h3ccmped 503); game
  `rich` 8, `imports` 161, `data` 18, `code-order` 228; h3maped `rich`
  2, `imports` 0, `data` 26 (vtable and temporary fold noise only),
  `code-order` 476; h3ccmped `rich` 4, `imports` 241, `data` 0,
  `code-order` 130. All retained Victor functions stay exact in the
  three images.

### Lane VR4: the TIFF module, its codecs and `usetable`

- `savetif` (lock 5) gains the TIFF module (repfiles98
  0x410c4c..0x413dd4): `savetif`, `savetifpage` (appending a page goes
  through a temporary copy: GetTempPathA, GetTempFileNameA), `loadtif`,
  `loadtifpage`, `loadtifpalettepage`, `loadtifpalette`, `tiffinfo`,
  `tiffinfopage`, `tiffgetpageinfo`, `tiffsetxyresolution`,
  `tiffgetxyresolution`, the IFD reader and writer, the strip reader and
  writer, the page-chain walker, the T.4/T.6 (CCITT RLE, Group 3, Group 4)
  coders and decoders and the byte-order helpers. With it: the table
  worker that `usetable` calls (0x413fa4, 0x414004, 0x414104), the LZW
  codecs (0x414304..0x414e7f, refused until the GIF module's `unlockLZW`
  calls 0x414e74) and the PackBits packer and unpacker (0x4062f8,
  0x406430, 0x406478). The jump tables at 0x4128e4 and 0x413a64 fill the
  two "unlisted" gaps of the loader and the IFD reader. `usetable`
  (0x4152d4) joins `victor_palconv` ahead of `victowinpal`, as in the
  1995-97 DLLs.
- Member ownership. repfiles98's object order reads as alphabetical by
  source file (`orimage`, then the PackBits pair, then
  `pixelcount`, `pixellize`; the TIFF module, then `setpixelcolor`,
  `subimage`, the table worker, `threshold`, then the LZW codecs), so
  the worker, the codecs and PackBits are objects of their own there.
  The `.data` run agrees: the TIFF object's data (its own copy of the T.4
  tables at 0x41e7bc, the IFD image, ..., "NEW") is followed by "sss" (the
  worker's argument string for the palette-image wrapper) and by a second,
  unreferenced copy of the T.4 tables and the LZW unlock flag (0x41eba0,
  0x41ed54): the codecs' object. Retail holds one copy of the tables and
  its member count (69/80/80) has no room for further members, so the
  worker, the codecs and PackBits, whose only callers are the TIFF module
  and `usetable`, stand in the TIFF member. `setpixelcolor`,
  `getpixelcolor`, `subimage` and `threshold` (0x413dd4..0x414304) are
  exported functions nothing calls; they are left out (`threshold` would
  need the monochrome helper 0x405db0 of the `mirrorimage` object).
- The "NEW" literal. Retail holds no "NEW", "sss", "GDI32.DLL",
  "CreateDIBSection" or "TRUEVISION-XFILE" (without the dot) anywhere: VC5's
  `/Gf` literals are COMDATs and `/OPT:REF` drops those only dropped code
  names, as the allocation member's initializer and TGA's footer check
  show (their literals leave no bytes; the allocation member's data ends
  exactly at the `loadpcx` member's 0x68d2a0). The sixteen zero bytes at
  0x68d730 are not literal space. The TIFF member's data maps one to one
  onto repfiles98's with every array of eight bytes or more 8-aligned
  (the resolution 0x41eaa4 = 0x68d628, the compression tags 0x41eab0 =
  0x68d638, the header, the writer's two twelve-byte row tables 0x41eacc
  and 0x41ead8 = 0x68d658 and 0x68d668, the four option lists, the
  reader's row tables 0x41eb5c and 0x41eb68 = 0x68d6f0 and 0x68d700, and
  the 36-byte record tiffinfo starts from, 0x41eb74 = 0x68d710..0x68d734);
  it ends at 0x68d734. TGA's 8-aligned data then starts at 0x68d738 with
  the footer record repfiles98 writes (0x41e778: two zero dwords, the
  extension and developer offsets, then "TRUEVISION-XFILE."), whose
  signature begins at 0x68d740. Thus 0x68d734..0x68d737 is alignment
  and 0x68d738..0x68d73f holds the record's two offsets. The source
  now ends the TIFF structure at its default data and defines the full
  TGA footer. The older twelve-byte tail counted the alignment and the
  beginning of the next object as part of the TIFF table.
- The editors' `victorDestroyLock5` reads CUR 97.86% after this change
  (MAX held; the game stays 100%): the placement tables name the lock by
  VC5's static-symbol suffix (`_g_victorLock5$S29127`), which the new
  statics renumber (`$S29279`). The bytes are the same; regenerating the
  editors' placement tables restores it.
- Relinks: game `rich` 8 to 6, `imports` 161 to 153, `data` 18 to 10,
  `code-order` 228 to 231, Rich 1/0 264 to 266 (GetTempPathA,
  GetTempFileNameA); h3maped `rich` 2, `imports` 0, `data` 26 to 18,
  `code-order` 476 to 471, Rich 1/0 equal; h3ccmped `rich` 4 to 3,
  `imports` 241 to **0** (the whole import table equals retail's), `data`
  0, `code-order` 130 to 123, Rich 1/0 equal (504, GetTempPathA). Rich
  0/0 stays 69/80/80.
- The game's last four short imports: with the candidate's run lengths
  only lane IM's first solution remains feasible (build/victor-vr4/im):
  KERNEL32 pass 1 +2 and IFC20 +1 (dropped game code, no native record)
  and KERNEL32 pass 2 +1. Victor's pass-2 GDI32 run (25 loaded) is now
  exactly that solution's +21; the pass-2 KERNEL32 import fits the game's
  two missing LIBCMT members (10/8168, 176 of 178), not Victor.
- `pixellize` (0x406630) and its worker (0x406680) form an object of
  their own that nothing calls; they import nothing new and stand in no
  member. 0x40f944 is retail's `unpackpcx_` (0x604510, the same
  assembly; stdcall there, cdecl in retail). repfiles98 keeps all four PCX
  kernels (0x40f864 = `victorConvertRgbPlanesToBgr`, 0x40f89c =
  `expand4to8`, a nibble unpacker without a retail body of its own,
  0x40f8d8 = `conv4to8_`, 0x40f944) inside its PCX object, between
  `pcxinfo` and `savepcx`; retail orders the three it keeps the other way
  round.

## Primary Victor sources (lane VX, 2026-12-07)

Downloaded files were parsed with our own scripts and never run. They are
stored under `/home/sheep/src/homm3-orig/victor-research/<source>/` (outside the repository), and each is listed with
its SHA-256 below.

### Sources

| source | what | version / date | SHA-256 (first 16) |
| --- | --- | --- | --- |
| discmaster `/file/34859/pegasus_grafik.iso/programm/source/victor.zip` | Victor for DOS **source**: 66 `.C` and 24 `.ASM` files, `MAKMSVIC.BAT`, `VICDEFS.H`/`VICFCTS.H`, `MSVIC.LIB` | 2.0, 1991 | `9f29d4bba5f750d7` |
| GitHub `amiadKorman/RTOS_2023` `BORLANDC/LIB/MSVIC.LIB` (SZDD-compressed) and `BORLANDC/INCLUDE/VICTOR.H` | Victor for DOS static library (OMF, 109 modules, each with its source file name and an "MS C" translator record) and its header | (c) 1989-1993 | `b1f3caea243b38da`, `8c6e573d0f571e27` |
| GitHub `wilee-tootech/LaserNotchingSys` `VIC32__.DLL` | full (not demo) VIC32.DLL, linker 2.23 | **4.11**, 1996-08-26 | `92cd982026910497` |
| GitHub `wilee-tootech/LaserNotchingSys` `VICDEFS.H` | Win32 header whose function list equals the 4.11 DLL's exports | 4.11 era | `b481b060b2c1e608` |
| Wayback `catenary.com/download/vic425e.zip` (1998-04-28) | eval `VIC32.DLL` (FileVersion 4.25eval, 1998-03-30), `VICDEFS.H` (1997-11-19), import libraries, README | 4.25 | `462596092f19ee4f` |
| Wayback `catenary.com/demvic32.zip` (1998-04-28) | `DEMVIC32.DLL` 4.25 (1997-12-05) | 4.25 | `5e2dc73c68f04aff` |
| Wayback `catenary.com/download/vic_libe.zip` (1999) and `vicheaders.zip` (2006) | `VICDEFS.H` 5.0 (1999-01) and 2004; **import libraries only**, no static archive | 5.x | `778151c5e92fb405`, `0d784bb25cff2d1a` |
| Wayback `catenary.com/download/vic32e.zip` (2000) | `vic32.dll` 5.11e, VC6 linker with Rich header | 5.11e | `a001f2a17338e2c1` |
| Wayback `catenary.com/docs/filelist.txt` (2002), `news/new.html` (2000) | packing list for 5.4; release notes | | `bbb5bc277e15a059`, `024917b42aaaf1d8` |
| discmaster `PC Plus 124` `componen/victorip/kits/*.cik` | ComponentSource encrypted product kits, not decrypted | 1996-11 | `598690a8c6b3e057`, `6f086febf1307d1d` |

No 32-bit Victor static library (`.lib` with objects) was found. Every
32-bit `VIC32MS.LIB`/`VIC32BC.LIB` found is an import library. Catenary
sold the static form as "Option S" (`news/new.html`, v5.0 era). On
discmaster, the FileVersion strings of 159 `VIC32.DLL` copies read 4.05,
4.08, 4.10, 4.12, 4.25, 5.00, 5.10, 5.30, 5.32 and 5.40. No build between
4.12 and 4.25 turned up.

### The library is C

- The 1991 sources are `.C` files compiled with `cl` and `.ASM` files
  assembled with `masm` (`MAKMSVIC.BAT`). Every C module of the 1993 DOS
  library carries an "MS C" translator comment.
- The 1993 library's uninitialized globals are communal (OMF `COMDEF`):
  `HuffData_` and `JPEGMark_` (savejpg.c), `TIFMark_` (savetif.c), and
  `VIinfo_` and `Vflags_` (viewimag.c). These are C tentative definitions,
  the same pattern as retail's three COMMON Victor globals.
- The 4.25 README says: "The demo programs and C source code modules
  provided with Victor can be compiled with C compilers from Microsoft or
  Borland."
- The 5.4 packing list ships `VICCORE.C`, "Source file for core Victor
  functions", to every customer.
- The headers wrap the declarations in `#ifdef __cplusplus extern "C"` for
  C++ clients only.
- Types follow C style. `typedef struct { ... } imgdes;` and
  `typedef struct { ... } PcxData;` are anonymous typedefs. `UCHAR` is a
  `#define`. Error codes are `#define`s: `BAD_RANGE -1`, `BAD_OPN -4`,
  `BAD_DIB -12`, `BAD_MEM -14`, `BAD_PCX -16`, `BAD_BPP -26`, `BAD_LOCK -40`,
  `BAD_IBUF -42`, `BAD_PTR -52`.

### Calling conventions: the DLLs were built `/Gz`, retail's library `/Gd`

The original header (4.11 and 4.25 `VICDEFS.H`) declares the public API
and these internal helpers `_export WINAPI`: `checkrange_`, `checkrange1_`,
`CreateDefaultPalette_`, `Align1bppBits_`, `Store1bppBits_`, `allocDIB`
and `updatebitmapcolortable`. It declares the "Local routines" with no
calling-convention keyword: `calc_DIBcolors_`, `drawRepBits_`,
`matrixall_`, `modifyImage_`, `ConvertPalToRGB_`, `set_rows_cols_`,
`table_mod_`, `twoimagefcts_` and `SelectPalette_`. The variadic
`processPaletteColorImage` alone is declared `_cdecl`, which a build only
needs if its default convention is stdcall.

- In the 4.11 and 4.25 DLLs, the allocation worker returns with `ret 0x14`
  and the PCX kernels with `ret 0xc`/`ret 0x10`. Unmarked functions are
  therefore stdcall there (`/Gz`).
- In retail, the worker, `set_rows_cols_` (our `set_rows_cols_`)
  and the kernels are cdecl, while every `WINAPI` helper is stdcall.
  Retail's library was built `/Gd`.
- The DOS library declared the same helpers `_pascal`. The Win32 header
  turned the exported ones into `WINAPI`.

Consequence: helpers copied from repfiles98's `/Gz` bytes as `__stdcall`
are probably `__cdecl` in retail's library. This applies to the Local
routines and to file-static helpers:

- `calc_DIBcolors_` = `calc_DIBcolors_`
- `twoimagefcts_` = `twoimagefcts_`, together with its row callback
- `ConvertPalToRGB_` = `ConvertPalToRGB_(UCHAR *buff, unsigned pels2conv, RGBQUAD *palette)`
- `SelectPalette_` = `SelectPalette_(imgdes *srcimg, imgdes *desimg, int palcolors)`
- the colour-reduction, scale-map and print row helpers

These functions have no retail bodies, so the change moves no compared
bytes.

### Original names (header-proven)

| ours | original |
| --- | --- |
| `checkrange_` | `checkrange_` |
| `checkrange1_` | `checkrange1_` |
| `CreateDefaultPalette_` | `CreateDefaultPalette_` |
| `Store1bppBits_` | `Store1bppBits_(UCHAR *des, UCHAR *sbuff, int stx, int bits2mov)` |
| `Align1bppBits_` | `Align1bppBits_(UCHAR *dbuff, UCHAR *src, int stx, int bits2mov)` |
| `updatebitmapcolortable` | `updatebitmapcolortable` |
| `set_rows_cols_` | `set_rows_cols_(imgdes *srcimg, imgdes *desimg, unsigned *rows, unsigned *cols)` |
| `calc_DIBcolors_` | `calc_DIBcolors_(BITMAPINFOHEADER *bmHdr)` |
| `twoimagefcts_` | `twoimagefcts_(srcimg, oprimg, desimg, void (*twofct)(UCHAR*,UCHAR*,UCHAR*,int), BOOL allowOneBitFctn)` |
| `processPaletteColorImage` | `processPaletteColorImage` |
| `loadpcxpalette` | `loadpcxpalette(const char *fname, RGBQUAD *paltab)` |
| `VIC_CRITICAL_SECTION` | `VIC_CRITICAL_SECTION { CRITICAL_SECTION cs; BOOL initialized; }` |

Modules enter a `VIC_CRITICAL_SECTION` through the `ENTER_CRITICAL_SECTION`
and `LEAVE_CRITICAL_SECTION` macros, which initialize the section lazily.
The struct is in both the 4.11 and 4.25 headers.

The 1991 `COVER.C` explains why `cover` has a lock: its row callback reads
the module static `static int Threshold`.

Naming conventions:
- Internal names end in `_`, for example `Hbuff_` and `twoimagefcts_`.
- File statics are capitalized, for example `Threshold`.

### Members: original source modules

The 1993 DOS library names each module after its source file. The
4.11/4.25 DLLs link their objects in alphabetical source order: add, and,
blur, ..., colproc, conv1to8, copy, cover, ctogray, ..., flip, ..., onebit,
..., prtimage, ..., resize, rgbtopal, ..., savejpg, savepcx, savetga,
savetif, ..., usertab, viccore, ..., wtavg, xor, zerobuff. The functions
fall in the same groups as in DOS:

| unit as it was | original module | evidence |
| --- | --- | --- |
| `victor` | `viccore.c` | DOS 1993: freeimage, the alloc family, CHECKRANGE_, CHECKRANGE1_, CREATEDEFAULTPALETTE_, SET_ROWS_COLS_, zeroimgdes, copyimgdes, imageareatorect, recttoimagearea, setimagearea, Victorversion. The 4.11 DLL keeps the same group in one run; the 5.4 package ships `VICCORE.C`. |
| `victor_flip` | `flip.c` | DOS module `flip.c` |
| `victor_bits` | `onebit.c` | DOS: `STORE1BPPBITS_`, `ALIGN1BPPBITS_` |
| `victor_loadpcx`, `victor_pcxinfo`, `victor_pcx_kernels`, savepcx | `savepcx.c`, one object | DOS: `pcxinfo savepcx loadpcx loadpcxpalette`, with the kernels in `writepcx.asm` (`unpackpcx_ conv4to8_ packpcx_`). In both 4.11 and 4.25 the four PCX entry points are one contiguous object, and the kernels sit between `pcxinfo` and `savepcx`: RGB planes, a nibble helper, four planes, RLE. The 4.11 addresses are 0x40f568..0x40f698. |
| `victor_wtaverage`, `victor_cover` | `wtavg.c`, `cover.c` | DOS |
| `victor_colormatch` | `colproc.c` (DOS: matchcolorimage, hsv2rgb, rgb2hsv) | the DLL keeps matchcolorimage then hsv2rgb/rgb2hsv |
| `victor_print`, `victor_jpeg`, `victor_tiff`, `victor_tga`, `victor_bmp` | `prtimage.c` (DOS also has `prtcore.c`), `savejpg.c`, `savetif.c`, `savetga.c`, `savebmp.c` (GIF: `savegif.c`) | DOS |
| `victor_copyimage`, `victor_resize`, `victor_convert` | `copy.c`, `resize.c`, `rgbtopal.c` | DOS: copy.c = copyimage, copyimagebits, copyimagepalette |
| `victor_mediancut` | probably `colredn.c` (DOS: AssignPalette_, SelectVgapals_, ...) | weak |
| `victor_colorreduce`, `victor_palconv`, `victor_palette` | unknown | names fall alphabetically between col8to4 and colproc, between usertab and viccore, and between viccore and wtavg |

The kernels are inline `__asm` in C functions, not MASM procedures. The
4.25 RLE decoder keeps retail's pattern: a frame with one local and
`mov [ebp-4],esi / mov eax,[ebp-4]`, which is
`int n; __asm{...; mov n,esi} return n;`. The 4.11 and 4.25 kernels have
the same instruction bodies as retail, except for the save sets and their
stdcall `ret`.

The single-object PCX member is what the "Library members" section needs
for retail's code order (kernels ahead of the lock cleanups). Retail's
order inside it differs from the DLLs' source order:

- retail: loadpcx, pcxinfo, loadpcxpalette, then RLE, four-plane, RGB
- DLLs: loadpcx, loadpcxpalette, pcxinfo, then RGB, nibble, four-plane, RLE

The kernels come out exactly reversed. This is consistent with static
kernel functions being emitted after their user.

Points to test:
- merging the three PCX units drops two members from the Rich 0/0 count;
- the kernels' `/Og-` need could be a per-function
  `#pragma optimize("g", off)` in `savepcx.c`. Superseded: the kernels'
  jumps to C labels give it (see "One PCX object").

### Version

Both 4.25 builds (demo 1997-12-05, eval 1998-03-30) read files with
CreateFileA/ReadFile/SetFilePointer and import no OpenFile or `_lread`.
Their `pcxinfo` and `loadpcxpalette` call CreateFileA. Retail's
OpenFile/`_lread` library therefore predates 4.25: it is 4.12 (1997-02) or
a 4.13-4.2x build from 1997. None of those builds was found.

The full 4.11 DLL (1996-08) already imports IsBadHugeReadPtr, `_lwrite` and
GetTempPathA. The demo 4.11 build lacked IsBadHugeReadPtr.

The 4.11-era `VICDEFS.H` matches the 4.11 exports exactly, so it is the
closest header to retail's.

**Settled for 4.11 (lane FV, 2026-12-07).** Checked against the full 4.11
DLL module by module:

- Code: for `allocimage`, `freeimage`, `checkrange_`, `checkrange1_`,
  `CreateDefaultPalette_`, `updatebitmapcolortable`, `flipimage`,
  `loadpcx`, `pcxinfo`, `loadpcxpalette`, `Store1bppBits_` and
  `Align1bppBits_` the DLL's sequence of calls is retail's, with VC5's
  `/Ob2` expansions (see "What the 4.11 DLL says about helpers").
  `checkrange_` has the same limits (65535 columns at one bit, 32768
  otherwise).
- Data: every table retail keeps is in the DLL byte for byte: the GDI
  names, the PCX palette and scratch rows, the three bit-mask tables, the
  dither matrix and diffusion taps, the JFIF name and all JPEG tables, the
  CCITT code tables, the IFD template and header, the TGA signature and
  "Victor Image", the BMP row factors and the five colour tables. The TIFF
  defaults and codec options are there with the DLL's packing (12-byte
  records that VC5 spaces at 16).
- Imports: all 61 imports of the reconstructed members are among the
  DLL's; what the DLL imports beyond them belongs to its CRT and to
  modules retail does not link (CreateDIBitmap, TextOutA, the viewport
  calls, wsprintfA).
- `.bss`: lane FB's lock offsets and sizes are the 4.11 DLL's.
- 4.12 is excluded by `savejpgtobuffer` (no room for its table), 4.25 by
  CreateFileA, the demo builds by IsBadHugeReadPtr. The editors' GDI32
  surplus of the import-run model does not stand in the link (lane VR2),
  so it tells no version apart.

The directory is `vendor/victor-4.11`. The dropped bodies reconstructed
from `repfiles98.dll` are 4.12 code and keep their address comments; where
4.11 is known to differ (`savejpg`) the 4.11 form is in.

## Compiled as C (lane CB3, 2026-12-07)

`viccore.c` (formerly `victor.cpp`, unit `viccore`) is compiled as C by
VC5's C1, as the library was. `pcx.h` and `victor.h` wrap their
declarations in `extern "C"` for the C++ members and the game's callers,
as the original `VICDEFS.H` does, and take `typedef struct` types, so every
Victor function and datum now has a C name (`_allocimage@16`,
`_victorAllocateImage`, `_g_victorDibMode`). The C89 body needs its
declarations at block starts; `checkrange_` (our `checkrange_`)
keeps `status = 0` ahead of its two locals' assignments, as retail's
code orders them. Every Victor function's code is byte-identical in all
three images to the C++ build's.

The three uninitialized globals become COMMON symbols. C1 lists a C
object's commons in its symbol table in the reverse of the front end's
walk (descending name keys; inside a bucket, oldest first: measured on a
scratch `int aj, bf, cb, zz, q, hA, hB;`), and LINK allocates them in the
reverse of that, so the walk order of their names is their address order.
Retail has the DIB mode, then the DIB-section and colour-table pointers:
`g_victorUseDibSection` would follow the two pointers, so the mode is
`g_victorDibMode` (a name ours, in the walk's slot).

h3ccmped, full build at e04f6a90a, before and after: the commons now
interleave as retail's do (`std::fpos::_Stz`, the `ctype<unsigned short>`
id guard, the three Victor globals, then the `num_put` and `numpunct`
guards), `bss-misplaced` 114 to 113, `rich` unchanged at 1 (VC5 objects
carry no `@comp.id`, so C or C++ does not move a Rich count),
`bss-size` 96 to 128 and `section-sizes` 208 to 240: the candidate's
commons start 0x80 above retail's, and with the three Victor globals among
them `___pioinfo` now takes the same 32-byte slot after the `collate` id
guard as in retail, so the full 0x80 excess (from contributions ahead of
the commons) shows instead of 0x60.

## All members as C (lane FV, 2026-12-07)

Every member is now C under its original module name, compiled by VC5's C1
with the library's one profile (`/O2 /Ob2 /ML /Gd`):

| unit and file | was | retained in retail |
| --- | --- | --- |
| `viccore.c` | `victor.cpp` | allocation, validation, palette helpers, cleanup table |
| `flip.c` | `victor_flip.cpp` | `flipimage` |
| `savepcx.c` | `victor_loadpcx.cpp`, `victor_pcxinfo.cpp`, `victor_pcx_kernels.cpp` | `loadpcx`, `pcxinfo`, `loadpcxpalette`, three kernels |
| `onebit.c` | `victor_bits.cpp` | `Store1bppBits_`, `Align1bppBits_` |
| `wtavg.c`, `cover.c`, `colproc.c`, `prtimage.c`, `savejpg.c`, `savetif.c`, `savetga.c`, `savebmp.c` | `victor_wtaverage`, `victor_cover`, `victor_colormatch`, `victor_print`, `victor_jpeg`, `victor_tiff`, `victor_tga`, `victor_bmp` | one lock cleanup each |
| `copy.c`, `resize.c`, `rgbtopal.c` | `victor_copyimage`, `victor_resize`, `victor_convert` | nothing |
| `victor_mediancut.c`, `victor_colorreduce.c`, `victor_palconv.c`, `victor_palette.c` | the same names, `.cpp` | nothing (module names unknown; `victor_palette` keeps the colour tables) |

C89 form: locals at the start of their block, C casts, `typedef struct`
types, `(void)` parameter lists. With `/Ob0` nearly every function has the
C++ build's bytes (the rest differ by register choice); under `/Ob2` C1
expands a few more static helpers than C1XX did. None of those functions
has a retail body.

### Names and calling conventions

The header-proven names of "Original names (header-proven)" are in the
source: `checkrange_`, `checkrange1_`, `CreateDefaultPalette_`,
`Store1bppBits_`, `Align1bppBits_`, `updatebitmapcolortable`,
`set_rows_cols_`, `calc_DIBcolors_`, `twoimagefcts_`,
`processPaletteColorImage` (variadic, `_cdecl`), `ConvertPalToRGB_`,
`SelectPalette_`, `loadpcxpalette`, `table_mod_` (the table worker
`usetable` calls, VICDEFS.H's local routine with that signature) and
`VIC_CRITICAL_SECTION` with `ENTER_CRITICAL_SECTION` and
`LEAVE_CRITICAL_SECTION`. `IMGTYPE_GRAYSCALE` is the header's define.
Every function VICDEFS.H declares takes the header's parameter names (61
API functions and the local routines) and is written `_export WINAPI` as
the header writes it (`pcx.h` defines `_export` away, as VICDEFS.H does for
Win32).

Helpers copied from the `/Gz` DLLs without a retail body are cdecl now
(194 of them were `__stdcall`), as retail's `/Gd` library compiles an
unmarked function. Four stay `__stdcall` because they are called through
a `WINAPI` pointer: the three JPEG memory-file routines (they stand in for
`_lclose`, `_llseek` and `_lread`) and the table row worker passed to
`processPaletteColorImage` as its `ipfct`.

### The declaration count: `Store1bppBits_` and `loadpcx`

CB3's two blockers are one effect, and neither is a source shape. VC5's C2
has VC6's period-64 handle effect ([handle-period.md](handle-period.md)):
the register allocator's tie-breaks depend on the IL handles, modulo 64, of
the data symbols a function addresses, so on the number of declarations
ahead of them in the TU. Measured by putting k prototypes behind
`#include "victor.h"`:

- `Store1bppBits_` (it addresses the two mask tables) has retail's final
  merge (`mov bl,[edi]; not cl; and cl,bl`) for 26 of 64 residues and the
  other (`mov dl,[edi]; not cl; and dl,cl`) for the rest. C or C++, operand
  order, `&=`/`|=` and local types do not move it; a function compiled ahead
  of it does, by its handles.
- `loadpcx` (the default palette and the scratch-row table) reloads the
  file handle and the image after `free` in retail's order
  (`mov ebp,[esp+38h]` then `mov ebx,[esp+100h]`) for 33 of 64 residues.
  The C++ unit at origin had the other order (CUR 99.97 under a banked MAX
  100, counted through its equivalence row), so the C form CB3 measured
  against it and rejected was the retail one.

What sets the count is the header. `victor.h` carried declarations that
belong to one module each: the PCX file header and decode modes
(`savepcx.c`) and the TIFF directory records (`savetif.c`). VICDEFS.H has
none of them. With those in their modules both functions are byte-exact,
as is every other retained function, with no declaration added for the
purpose.

The 4.11 `VICDEFS.H` (SHA-256 prefix `b481b060b2c1e608`) puts
`loadpcx`, `loadpcxpalette`, `pcxinfo` and `savepcx` in the public API at
lines 251, 252, 268 and 292. Both 4.11 and 4.25 give the two one-bit
helpers mutable input pointers. They declare `drawRepBits_` among the local
routines, with a start bit, output row, run width and row width. That is
the clipped run writer called by the TIFF decoders at SoD 3.1 0x741160.

Moving the writer into `pcx.h` alone reverses the two reloads in the
current `loadpcx`. Adding the shared bit-run prototype and confining the
allocation worker and cleanup callback to `viccore.c` restores the
reloads. Only that module calls the worker or takes the callback's
address. All 23 library objects and five game bitmap users retain their
section bytes and relocation records. The symbol tables reflect the
recovered name and changes in generated label numbers. The original
public header has more declarations, so this does not establish a
unique header split.

### One PCX object

`savepcx.c` holds the DOS file's functions in the DOS file's order:
`loadpcx`, `savepcx` (with its helpers), `pcxinfo`, `loadpcxpalette`, then
the kernels where SAVEPCX.C keeps the C versions of its WRITEPCX.ASM
routines. Retail's order (loadpcx, pcxinfo, the palette reader, the RLE
decoder, the four-plane unpacker, the RGB converter) is that order with
the writer dropped. VC5 emits functions in source order with one
exception, measured: a file-static function defined ahead of its first
caller is emitted behind that caller. So the kernels stand behind the
palette reader in the source too, in retail's order. (The 4.11 and 4.25
DLLs have loadpcx, loadpcxpalette, pcxinfo, then the RGB, nibble,
four-plane and RLE kernels: their source order differs from retail's in
both pairs.)

The kernels are file-static inline-assembly functions, and retail calls
them. Each leaves its `__asm` block by a jump to a C label: the RLE
decoder's exits land on `finished:` ahead of a second block that computes
the consumed count, the four-plane unpacker's on `finished: return;` and
the RGB converter's on `finished:` ahead of `__asm pop ebp`. VC5 neither
optimizes globally nor expands a function whose control flow leaves an
`__asm` block (it gives no diagnostic; later compilers warn C4740), so
one natural source form gives all three retail facts under the archive's
`/O2 /Ob2`:

- loadpcx calls the three kernels. With the labels inside the assembly
  VC5 expands all three into `loadpcx` (static or external, prototyped or
  K&R, defined ahead or behind; `optimize("", off)` does not stop it).
  Moving one kernel's label out keeps that kernel alone out of line.
- the RLE decoder keeps its unused EBX save (83 bytes; with global
  optimization 81). The VC6-built 5.11 DLL (vic32.dll, 2000-08) has the
  same save under its `/O1`-like profile (`leave` epilogue), so the source
  kept global optimization away from the kernels there too.
- the three kernels are padded with int3 and the module's other functions
  with nop: VC5 pads an optimized function's COMDAT with nops itself and
  leaves an unoptimized one to the linker's int3.

`loadpcx`, `pcxinfo` and `loadpcxpalette` are byte-identical to the
`/Ob1` object's, and the unit keeps the archive's profile. Neither `#pragma optimize("g", off)` nor
`#pragma auto_inline(off)`, nor a per-unit profile without `/Ob2`, is
needed (lane OV, 2026-12-07).

The merge takes two members out of the link (21 units to 19).

### h3ccmped, full build

With all of the above and lane FB's `.bss` layout (full build, all gates
pass, placements regenerated): MAX 1608/1610 as before; link-diff headers
0, rich 3, imports 0, size 0, section-sizes 0 (was 112), bss-size 0,
code-order 102 (was 112), padding 4 (was 13), bss-misplaced 113, data 0.
Rich `@comp.id` 0/0 is retail 80, candidate 78: with the PCX code in one
object, two members that only dropped code reaches are still missing (the
split PCX units stood in for them in the count; found below).

### The two members the merge left (lane OL, 2026-12-07)

The 4.11 DLL links the library's objects in alphabetical source order, so
an internal helper that sits between two exports' modules is an object of
its own. Read against the DOS library's sources, four helpers the
reconstruction had folded into linked members are separate modules:

| module | DOS source | 4.11 DLL | callers in the 4.11 DLL | loaded in retail |
| --- | --- | --- | --- | --- |
| `twoimage.c`: `twoimagefcts_` and its palette helper | TWOIMAGE.C (`Contents: twoimagefcts_`) | 0x414b5c..0x414fbb, between the LZW codecs and `usetable` | every two-image operation (`addimage`, `andimage`, `cover`, `orimage`, `subimage`, `wtaverage`, `xorimage`) | yes: `wtavg` and `cover` name it |
| `pack.c`: `packbits_`, `unpackbits_`, `calc_freq` | PACK.C (the same three names) | 0x4062d4..0x4064df, between `orimage` and `pixelcount` | the TIFF module only | yes: `savetif` names both |
| `tablemod.c`: `table_mod_` | TABLEMOD.C | 0x413c94..0x413e7f, between `subimage` and `threshold` | `usetable`, `threshold` and the level operations | no |
| `usertab.c`: `usetable` | USERTAB.C (`usetable` alone) | 0x414fbc, ahead of `victowinpal` (apart from it in dv95_124) | none | no |

So `twoimage` and `pack` are the two members Rich 0/0 lacked since the PCX
merge, and the units now follow the modules: 0/0 is 80 in the campaign
editor's link again (`rich` 3 -> 1). Nothing linked names `usetable` or the
level operations, so `tablemod` and `usertab` stay in the archive unloaded;
before, `usetable` stood in `victor_palconv` and `table_mod_` in `savetif`,
which put their COMDATs into LINK's ICF array.

The LZW codecs are a third object in the 4.11 DLL (0x413f98..0x414b5b,
between `threshold` and `twoimagefcts_`, with the unlock flag in its own
data, 0x41ecfc). They stay in `savetif.c`: a member of their own would be
loaded behind the last lock member (the TIFF module names it, and LINK
loads in the order of the unresolved list), and retail's `.bss` has the
commons (`MainFrame`'s `commandTexts` guard first, 0x4ce284) directly behind
lock 7; the member count has no room for it either.

The ICF array changed with the members (and `__init_dummy`, setlocal's
copy, is now retail's survivor of the `_matherr` group): h3ccmped's
`.text` VirtualSize is retail's (`section-sizes` 16 -> 0), `data-absent`
105 -> 59, `padding` 24 -> 20; `code-order` 82 -> 83 is the fold survivors'
reshuffle ([fold survivors](../reference/link-layout.md#fold-survivors)).
The library's functions' bytes are unchanged.

### Retail's whole members in the /Od SoD 3.1 game (lane OL, 2026-12-07)

The unoptimized Chinese SoD 3.1 game (`versions/sod-chs-2000/Heroes3.exe`,
[retail versions](../reference/retail-versions.md)) links the same
prebuilt Victor archive as Complete, but its debug link has no `/OPT:REF`:
every function of every loaded member stays, in retail's own VC5 `/O2
/Gd` bytes. The retained functions are there byte for byte (masked
relocations): the allocation worker at 0x732670, `freeimage` 0x7328a0,
`updatebitmapcolortable` 0x732f40, `checkrange_` 0x732fe0,
`CreateDefaultPalette_` 0x7330f0, `flipimage` 0x733310, `loadpcx`
0x7335f0, `pcxinfo` 0x733e10, `loadpcxpalette` 0x733f40, the three PCX
kernels, `Store1bppBits_` 0x741050 and `Align1bppBits_` 0x7410e0. The
eight lock cleanups (0x734330, 0x734480, 0x734a80, 0x735dc0, 0x7381c0,
0x73d030, 0x73f180, 0x7401d0) close their members, so the members stand
in LINK's load order with their full code:

| member | /Od range | note |
| --- | --- | --- |
| `viccore` | ..0x733300 | the view functions between `freeimage` and the upload (0x7329a0..0x732f20) |
| `flip` | 0x733310..0x7335f0 | |
| `savepcx` | 0x7335f0..0x734240 | `savepcx` and its writer kernels between `loadpcx` and `pcxinfo` |
| `wtavg`, `cover` | 0x734240..0x7344a0 | |
| `colproc` | 0x7344a0..0x734aa0 | |
| `prtimage` | 0x734aa0..0x735de0 | |
| `savejpg` | 0x735de0..0x7381e0 | |
| `savetif` | 0x7381e0..0x73d050 | |
| `savetga`, `savebmp` | 0x73d050..0x7401f0 | |
| `victor_palconv` | 0x7401f0..0x740370 | `victowinpal` 0xb0, `wintovicpal` 0xd0: our sizes |
| `victor_colorreduce`, `rgbtopal`, `onebit` | 0x740370..0x741270 | |
| `twoimage` | 0x741270.. | one 0x450-byte driver (ours 0x460) |
| `resize` | ..0x741e00 | |
| `pack` | 0x741e00..0x7420a0 | `packbits_` 0x1f0, `unpackbits_` 0xb0: our sizes |
| `victor_palette`, `victor_mediancut`, `copy` | 0x7420a0..0x742aa0 | the median cut is six functions (0xf0, 0x230, 0x130, 0x50, 0xd0, 0x90); ours inlines the five helpers into one 0x5c0 body |

That confirms `twoimage` and `pack` as members in the places the load
order gives them, and `tablemod` and `usertab` as unloaded (no body of
either is there). Of the 186 functions our Victor units compile, 73 equal
an /Od body with relocations masked, among them dropped ones (`prtimage`
9, `savejpg` 10, `savetif` 9, `savetga` 6). The other 113, the 4.12-based
reconstructions, now have a byte target: matching them makes the
`/OPT:ICF` array's Victor keys retail's in all three images (scratch:
`odmatch.py`, which searches each compiled function's masked bytes in
0x732000..0x743000).

### Matching the archive's bodies (lane OL, 2026-12-07)

`OD_ADDRESS(addr, size)` claims a function's body in the /Od game and
`homm3 --image h3ccmped odbuild claims [UNIT] [--keys] [--disasm NAME]`
compares it with the unit's object (relocated fields masked); `--keys`
also compares each section's `/OPT:ICF` key, the nop-padded size (VC5 pads
an optimized COMDAT to 16 bytes; the int3-padded assembly kernels are not
padded) and the relocation count. First results: 73 claims, 67 exact, 71
with retail's key.

- `victor_palconv`: `wintovicpal` compares the entry count with the
  capacity (`count > capacity`): both functions exact.
- `twoimage`: the palette helper is expanded into `twoimagefcts_` (the
  archive calls `allocDIB`, `copyimgdes`, `setimagearea` and
  `convertpaltorgb` from the driver itself), defined ahead of it; size and
  key retail's, bytes 17% (register and slot choices). On a palette
  conversion error the branch at SoD 0x741464 reaches the common row
  cleanup at 0x741683. The earlier leak was in the reconstruction.
- `victor_mediancut`: the histogram and Shell-sort kernels are hand
  assembly, out of line and int3-padded (0x742660, 0x7426b0) like the PCX
  kernels; the histogram kernel is exact, the sort's frame slots differ.
  `SelectPalette_` is 0x44a in the archive against our 0x480.

The lock cleanups do not close their members: the TIFF member runs on
past its cleanup (0x73d030) to 0x73e2b0, where `loadtga` starts with our
key (0x4f0, 34 relocations), and the colour-matching member's helpers
stand behind its cleanup (0x734a80). VC5 emits a member's functions in
source order, so the archive's order is each original source's order:
`viccore`, for example, has the small descriptor functions (`allocDIB`,
`copyimgdes`, `imageareatorect`, `recttoimagearea`, `setimagearea`,
`setupimgdes`) directly behind the allocation worker and `zeroimgdes`
ahead of the palette upload. A key-by-key alignment of our 185 compiled
Victor functions, in load and section order, with the archive's 203 pairs
77 with equal keys; the rest is the remaining work: the source order of
`viccore`, `savepcx` (the writer's helpers), `colproc` (three archive
functions where we have eight), `prtimage`, `savejpg` (26 against 33),
`savetif` and `savetga` (the TIFF member's tail), `victor_colorreduce` (7
against 5), `rgbtopal` (6 against 4), `resize` (6 against 5) and `copy`.

h3ccmped, full build with these: MAX 1610/1610; `padding` 20 -> 4 (one
two-byte `.data` gap is left), `AddressOfEntryPoint` and every other header
field retail's but the Rich block (the 10/8168 object), `code-order` 69. The
LIBCMT fold survivors (`_strncnt`, the unwind filter) now come out as
retail's; with the array still partly wrong that is not yet stable, and
the remaining Victor keys are what decides it.

### Matching the archive's bodies, round 2 (lane OL, 2026-12-07)

- `viccore` takes the archive's source order (initializer; allocation;
  `allocDIB`, `copyimgdes`; `freeimage`; the area functions and
  `setupimgdes`; the view; `zeroimgdes`; upload, checks, palette, extents;
  `calc_DIBcolors_`; `Victorversion`, VICDEFS.H's `WORD Victorversion(void)`
  reading the module's version resource; the empty cleanup). The
  initializer is a `switch` on the reason and walks the cleanup table by
  index. 20 of its 22 bodies exact, all 22 with retail's key; the retained
  functions stay exact.
- `savepcx`: the RLE writer's row encoder and packet emitter are hand
  assembly (0x7340e0, 0x734150), between the reader's RLE kernel and the
  plane kernels; `savepcx` expands the rest of the writer.
- The colour-matching member (0x7344a0..0x735730) is, behind its lock
  cleanup: the row matcher (assembly, 0x734aa0), a 0x206-byte tree builder,
  the tree release, the palette sort, the two search callbacks (assembly),
  a further assembly helper (0xb7) and `hsv2rgb` and `rgb2hsv` (0x735450,
  0x735610; exported by the 4.11 DLL, absent from our member): open.

Claims: 82, 73 exact, 80 with retail's key. Full build: `code-order` 65,
`data-absent` 0, MAX 1610/1610; the LIBCMT survivors (`_matherr`,
`_strncnt`, the unwind filter) flipped back (`section-sizes` 16, `padding`
32): the survivors follow the whole array and settle only when every
Victor key is retail's.

### Matching the archive's bodies, round 3 (lane OK, 2026-12-07)

Two compiler facts carry most of this round:

- **An assembly kernel's frame takes its locals in a name walk.** A
  function whose control flow leaves an `__asm` block for a C label is
  compiled unoptimized (int3-padded, never expanded). Its locals get their
  frame slots in the walk of a 16-bucket table keyed by C1's identifier
  hash (`h = (h >> 4) + 4 * h + c`, `check = (h >> 16) ^ (h & 0xffff)`,
  bucket `check % 16`; [data-layout](data-layout.md) rule 1), buckets in
  ascending order, within a bucket the later declaration first, the first
  walked nearest EBP; arrays take part like scalars. Measured on every
  kernel below: `gap`/`key`/`item` against `gap`/`key`/`entry` (the sort
  kernel), the row matcher's ten slots, the halftone loop's fourteen. An
  optimized kernel (no exit to C) lays out its frame by use instead, and
  is nop-padded. The kernels' local names are ours, chosen to give the
  archive's slots (scratch `pick.py`).
- **A non-static helper of 175 or more tuples is never saved for
  expansion** ([inliner](inliner.md), the save gate), so its callers call
  it: the resize overlap test, the BMP RLE8 packer. And the nested budget
  arithmetic of the inliner reproduces the archive's split exactly where
  the helpers' and callers' front-end sizes are right:
  `matchcolorimageex` expands the tree builder with its pool and root
  node and calls the insertion at cb 722 (DOS-style explicit tests and
  if/else mode flags; 674 with bare truth tests expands the insertion
  instead), and the BMP reader keeps the RLE8 unpacker out of line once
  its two explicit tests bring it to cb 663.

Per member (keys are `odbuild claims --keys`):

- `colproc`: the archive's order (`matchcolorimageex`, the lock cleanup,
  the row matcher, the tree builder `WINAPI` and the tree release, both
  external, the insertion, the two search callbacks, the key sort,
  `hsv2rgb`, `rgb2hsv`); the callbacks were claimed the wrong way round.
  The row matcher and both searches are `WINAPI` assembly; `hsv2rgb` and
  `rgb2hsv` (VICDEFS.H 4.11) come from DOS COLPROC.C with the archive's
  rounding and indexed palettes. The palette sort's lookup fill moves the
  current key to the midpoint under one loop condition. 9/12 exact
  (`matchcolorimageex` 99.2%), 12/12 keys.
- `victor_colorreduce`: both dither rows, the scatter row (two counts C
  ahead of the assembly) and `ConvertPalToRGB_` are assembly, in the
  archive's order; 5/6 exact, 6/6 keys.
- `resize`: the three row resamplers (column loops assembly between C
  statements, `ror`/`adc` mask steps) exact; the scale map steps its mask
  in assembly; the overlap test external. 5/6 keys (`resize` 0x200
  against 0x1f0).
- `prtimage`: the worker follows the exports, the lock cleanup the
  worker; the halftone loop is an unoptimized frame (it calls
  `victorSetupDiffusion` and `VicAbortProc`), the two row kernels
  assembly. 13/15 exact, 14/15 keys (the worker 0x4f0 against 0x500).
- `copy`: VC5 expands `copy_palette` into `copyimagepalette` and
  `copyimage`. The worker `copy_bits` comes last, calls `memmove` to
  move rows and returns one status. 4/4 keys.
- `victor_mediancut`: the 5-bit components widen by a plain shift (no
  rounding, as the 4.11 DLL); the colour sort's slots. 3/3 keys.
- `savetga`: archive order; the info reader is one 0x18a body. 9/10 keys
  (`savetga` 0x590 against 0x550).
- `savebmp`: archive order; the RLE8 packer and the nibble unpacker
  external, the literal packer returns the output position. 7/10 keys
  (`loadbmp` 0x4d0/0x4e0, the packer 0x230/0x220, `loadbmppalette`
  0x180/0x170).
- `savetif`: **retail's TIFF member has no LZW codec.** The archive calls
  nothing for an LZW page: `savetifpage` and `loadtifpage` allocate and
  free the work buffer (0x73a7be, 0x73bc56); the codecs are stubs
  reporting success. The codec tables keep their LZW rows (retail data).
  Archive order; the entry decoders out of line behind the IFD reader;
  the six byte kernels, the run length and the bit reversal assembly.
  The member's .bss is unchanged (0xa8). 20/33 exact, 27/33 keys; open:
  `savetifpage`, the strip writer and reader (the G4 row reader expanded
  into the reader), `loadtifpage`, the IFD reader (one entry-offset call
  more than the archive).
- Smaller: `cover`'s row kernel (ternary byte select, 3-byte copy),
  `drawRepBits_` (the bit offset in a local of its own), `rainbowpalette`.
- `savejpg`: the archive's order and a claim on every archive body
  (37). The quantizer and dequantizer are assembly whose loop head is a C
  label between two `__asm` blocks (the back edge leaves the assembly, so
  VC5 keeps them unoptimized and out of line); the Huffman decoder reads
  the bit buffer in assembly and calls the bit reader (0x736f30, which
  holds the refill) and `RaiseException` through the import (`call dword
  ptr RaiseException`); the block decoder is assembly. Open: the decoder
  (it expands what the archive calls), the two DCTs (assembly frames with
  some twenty slots), the block upsampler and the colour conversion
  (unoptimized frames), the RGB store, the restart, the loader, the
  encoder and the header reader and writer. 15/37 exact, 18/37 keys.

Claims 185, 120 exact, 154 with retail's key (from 90/73/81). Full
builds: MAX 1610/1610 throughout; after the TIFF work `code-order` 60
(65), `padding` 7, `section-sizes` 16, after the JPEG reorder
`section-sizes` 0, `code-order` 69, `padding` 17 (the fold survivors
still churn while the remaining keys converge).

### Matching the archive's bodies, round 4 (lane OK, 2026-12-07)

- **The archive's key undercounted every SEH function.** A `__try`
  frame's `fs:[0]` operands are DIR32 relocations to `__except_list` in
  the object, but the image has no base relocation for them; `odbuild
  claims --keys` now counts them (four per frame here). That alone gave
  the JPEG decoder and encoder, the TIFF strip reader and others their
  retail relocation counts.
- **The name walk also lays out an optimized SEH frame.** In a function
  with `__try`, every local assigned inside the guarded body is stored at
  each assignment, so each takes a slot; the slots follow the same
  16-bucket walk as the assembly kernels when the locals share one scope
  (C style, all at the top). An expanded helper's locals follow, in the
  order the helpers are expanded. The JPEG decoder, encoder and header
  reader were set up this way (hash-picked names; `reOpenBuff`, the
  Windows parameter name, puts the header reader's `OFSTRUCT` nearest EBP
  as in the archive, which moves every scalar to a 32-bit displacement).
  Statements computed before the `__try` (the archive's bytes-per-pixel)
  are not stored.
- **An expanded helper's parameter is stored in a guarded body when its
  argument is an expression**, not when it is a plain variable. The
  archive's header reader stores the marker pointer for each marker case
  (seven more slots); no spelling tried reproduces it, so it stays 0x30
  bytes short with the right relocations.
- **Strength reduction picks its base from the declarations in scope.**
  The JPEG header writer's component loops take the archive's base
  register only with three more (unreferenced) locals declared; not
  adopted.
- Shapes found in the archive (a later Victor than repfiles98): the
  colour tables scale by the full-precision constants (22970, 29032,
  5638, 11700) and halve; the frame check, the header writer, the
  component setup and the SOF/SOS readers index the component table
  rather than walking a pointer; the SOF/SOS readers number components
  from the frame's first identifier; the quantization and Huffman noting
  index the tables; the memory-file callbacks return through one result
  (the close clears the whole entry); the BMP colour table is converted
  through the `RGBQUAD` fields; the G4 row reader is external (0x73c6f0).

An initial probe added the TGA footer but kept its first eight bytes
in the TIFF table too. That shifted the editor's data by eight bytes.
See the corrected ownership below.

Claims 187, 130 exact, 175 with retail's key (from 120/154). Open keys:
`savetga` (above), the print worker, `resize` (its zero-size return is laid out at the end,
the archive's in line), `loadbmp`, the RLE8 packer (register choice:
the archive spills the run, ours the source), the JPEG header reader,
`savetifpage`, the strip writer, `loadtifpage`, the strip reader and G4
row reader (FillBits expanded once in the archive), the IFD reader. Full
h3ccmped build: MAX 1610/1610, `code-order` 70, `padding` 17,
`section-sizes` 0, data 0.

### Matching the archive's bodies, round 5 (lane OK, 2026-12-07)

- **The state oracle does not reach these bodies.** `homm3 vc6 states`
  replays a unit through the patched VC6 C2 and scores against a retail
  symbol; the Victor members compile with VC5 and their targets are the
  archive's `OD_ADDRESS` bodies, so the register and slot residues below
  stay open until the oracle has a VC5 shim and an archive target.
- **The IFD reader's key came from its switch layout and the expansion
  split.** The archive's jump table orders the tag cases 0x100, 0x101,
  0x103, 0x115, 0x116, 0x13d, 0x106, 0x10a, 0x124, 0x11c, 0x102, 0x111,
  0x117, 0x11a/b, 0x128, 0x129, 0x140; VC5 lays the case bodies out in
  source order, so the cases follow it. The bits-per-sample, resolution
  and page-number cases read into arrays of their own (the archive's frame
  holds three). The expansion split (every entry-value site but 0x128, the
  entry-offset at 0x129) follows from the budget arithmetic of
  [inliner](inliner.md): the entry value costs 127 (an unbraced `else
  return`), the reader 888 (`!= 0` tests, a pixel-depth local, the
  page-number position passed from the stored field). 99%.
- The CCITT bit writer is exact once it counts its bytes down from an
  unsigned shift and steps the bit count per byte.
- The print worker's body is guarded by the range check (one exit), which
  puts the status in ESI as the archive; the frame and device bounds are
  compared as the archive orders them and the halftone row bytes are
  unsigned. 46%, key still 0x4f0 (register choice in the expanded area
  setup).
- Open, with what each needs: the strip writer (the archive expands the
  strip-start bit writes and the run writer in both row writers; the VC6
  budget model does not predict our VC5 split here), the strip reader and
  G4 row reader (the archive expands `FillBits` at the EOL peek only; a
  single run-table site plus a static G4 reader reproduces the reader's
  calls but expands the G4 reader), `savetifpage` and `loadtifpage`
  (globals cached in registers), `loadbmp` (three more frame slots), the
  RLE8 packer and `resize` (register and block placement), the JPEG
  header reader (marker slots), `savetga` (retail data, above).

Claims 187, 131 exact, 176 with retail's key.

### TIFF and TGA share one source across both links

SoD keeps the parts of the archive that Complete discards. The TIFF
default record ends at 0x8186c4, where the temporary-file prefix
`"NEW"` starts. The writer pushes 26 and 0x8186c8 at 0x73ef3e.
The footer therefore owns both zero offsets and the signature at
0x8186d0. Its software name pointer and string follow at 0x8186e4
and 0x8186e8. The reader at 0x73f01f uses a separate 16-character
`"TRUEVISION-XFILE"` literal at 0x8186f8. The stock link reproduces
all these addresses.

In Complete and both editors the writer and reader are dead. The
linker drops the TGA reader's comparison string and the TIFF
writer's temporary-file prefix. The four bytes after the default
record in Complete are alignment before the footer at 0x68d738.
The signature stays at 0x68d740 and the name pointer at 0x68d754.
The same offsets relative to the signature also fit English SoD
3.0 and 3.1 (0x68e788), 3.2 (0x68d790) and the campaign editor
(0x4c59e8). There is no evidence here of a different Victor version.

The writer's common return for the range check, the buffer limit
before the row count in bytes (4.11 DLL 0x4104f5..0x410508) and the
single run test after either lookahead (0x410810) recover the 0x550
section with 36 relocations. All ten TGA section sizes and relocation
counts agree. In the complete writer at SoD 0x73ea50, a failed flush
and a failed final write each set the status before the shared buffer
cleanup. The reader at 0x73e2b0 keeps the unconsumed bytes, computes
the next refill margin as a signed value and truncates a split packet
header only when it writes the header back. Both bodies match, including
the targets of the 36 writer and 34 reader relocations.

### BMP rows and palette conversion

SoD links all ten BMP contributions. Complete and the two editors
retain only the lock cleanup. They use the same archive source.

- At 0x73f6bf the RLE8 source pointer advances during the fill. At
  0x73f9f1..0x73fa01 the RLE4 literal branches select a nibble for a
  single store, advancing the source on the high nibble.
- At 0x73fb81 the Windows palette loop indexes RGBQUADs. The OS/2
  loop at 0x73fbac walks RGBTRIPLEs. Both return the capped count.
  At 0x7400ab the header reader loads the one used for the Windows
  flag and for the default colour count, zero for 24-bit input.
- The 4.11 DLL at 0x4095d8 and SoD at 0x73f760 both leave 0x108 bytes
  for the run table. Both lookahead paths return to a single run
  test (DLL 0x409680, SoD 0x73f8ef). The DLL adds the number of bytes
  returned by the literal writer to the destination at each call.

The writer at 0x73fc00 stores the capped color count through the
output pointer before writing the palette. It handles failed writes
like the TGA writer. All 39 relocation targets agree in the 1,030-byte
body. Nine of ten bodies match, including the RLE8 packer. All ten
section sizes agree. The reader at 0x73f1a0 still differs.

### TIFF strip writer and bit output

At 0x73aca0 the writer keeps the allocation size in a local. The
stores and packing calls use the buffer position directly. In Group 4
the vertical and horizontal cases precede the pass case. The second
horizontal run is computed after emitting the first.

The 4.11 DLL calls the two row writers at 0x41146e and 0x41148e.
Each expands the same makeup and terminating code loop (0x411a11
and 0x411b2d) and calls the bit writer at 0x4117c8. SoD has the
same loops at 0x73b144 and 0x73b471 inside the expanded row writers.
The C macro for this shared operation is inferred. An ordinary
function or a static inline function leaves an extra copy in the
archive, expands the change finder at 0x73b830 and misses the bit
writer expansion in the one-dimensional case.

The guarded body tests the pending bit count against eight on every
iteration at 0x73b1de. It shifts the accumulator before reducing
the count. The same loop at 0x73b6b0 outside the exception frame
optimizes to a countdown of whole bytes. The earlier explicit byte
counter reproduced only the standalone function. VC5 now produces
the original 0xa02 bytes in length with 135 relocations. All remaining
instruction differences are local frame displacements. The library
loses 96 bytes and ends exactly at the first VERSION thunk, 0x742aa0.
That total includes opposing size differences in the print, JPEG,
TIFF and resize objects.

### TIFF strip and Group 4 readers

The SoD strip reader's jump table at 0x73c4a0 puts the cases in
the order 4, 3, 6/11, 8/12, 9, 5, 1, 2. Case 4 calls the channel
swap, reloads the buffer position and falls through into case 3.
Cases 8/12, 9 and 5 converge with case 1 at 0x73c387. The buffer
stride is computed at 0x73bd73 and reused for the sample and decode
tables. Each table entry has a start and a length.

At 0x73c950 the Group 4 reader selects the pair of black or white
tables once for the whole run. The same selection occurs at 0x73c241
in the strip reader and in the 4.11 DLL at 0x412d19. Both decoders
accumulate the length through the terminating code. The run output
argument recovers the addition at 0x73c9ff. The pass case reads the
column limit again at 0x73caf0 when the reference has no second change.

VC5 now expands the refill at the strip EOL and calls 0x73c670
at 0x73c28b for the 13-bit lookup. Its four Group 4 refills expand.
The strip and row readers recover their original sizes and relocation
counts. The strip reader still differs in frame slots, register choices
and scheduling. At 0x73cb7a the row reader adds into ESI where the
archive uses EDI, and stores that result. Those are its last two
differing bytes. The two readers together remove 176 bytes from the
linked member. The retained lock cleanup is unchanged in Complete
and both editors.

### The VC5 rotation probe (lane OK, round 6, 2026-12-07)

`homm3 --image h3ccmped odbuild rotate UNIT --pass P [--requests LO:HI]
[--steps 1,2]` (and `--find-passes LO:HI`) is the state oracle's `rotate`
knob ported to VC5. VC5's backend is `c2.exe` 11.00, whose local register
selector is the VC6 one in an older build: the selector at `0x435c37`, the
rotation flag at `0x48fb60`, the cursor at `0x491120` over the
EAX/ECX/EDX table at `0x491100`, reset per allocation pass at `0x42a90e`
and wrapped at `0x435e34`. A private VC5 tree gets a patched `c2.exe`
(code in the `.text` slack at `0x48cf00`) that counts passes and rotating
requests and moves the cursor at one (pass, request); every `OD_ADDRESS`
claim of the unit is scored. Pass 0 is inert (byte-identical object).
Probes run one at a time: `cc_wrap`'s retail-path staging names one
toolchain tree in the shared Wine prefix, so the build cannot run beside
a sweep either.

Result: no single rotation (one or two steps, any request) brings a claim
to retail: `matchcolorimageex` (pass 2, 220 requests), the cover row
kernel, `loadbmp` (35.44 to 35.6 at best), the RLE8 unpacker and `resize`
(36.38 to 36.79). `matchcolorimageex` and `colorscatter` share one residue,
the image row setup (`from`, `lastRow = ibuff + buffwidth`): the archive
holds `buffwidth` in EDX and `ibuff` in ECX, ours the reverse, under every
operand and statement order tried. Their residues are not the rotating cursor: the preferred-register
path or C2's global coloring and spill priorities decide them, and porting
the `color` and `priority` knobs needs VC5's coloring pass located and
hooked as the VC6 shim does (`shim/register_trace.c`, about a hundred
hook offsets in `inline_trace.c`), which is not a bounded port. The open
keys are worked by hand.

### The VC5 colour trace (2026-12-17)

`homm3 [--image IMAGE] odbuild color-trace UNIT [--function NAME]` shows
VC5's global register colouring, as `homm3 vc6 color-trace` does for VC6.
VC5's `c2.exe` has the VC6 routines in an older build
([regalloc.md, 3b](regalloc.md#3b-global-assignment-uses-register-costs-2026-09-07)):

| | VC6 `C2.DLL` (RVA) | VC5 `c2.exe` |
| --- | --- | --- |
| colouring routine (group in ECX, class in EDX) | `0x245c3` | `0x41b785` |
| cost array, nine dwords | `0x9d868` | `0x4931d8` |
| register order table, by class | `0xa0a14` | `0x4931d0` |
| chosen register in EDI | `0x24748` | `0x41b8fb` |
| candidate-set membership test | `0x19b5` | `0x40181e` |
| driver takes the list head | | `0x4171fd` |
| the driver's only call of the routine | | `0x4171cf` |

The group fields are at the same offsets: priority `+0x0c`, handle `+0x1c`,
candidate set `+0x20`, preferences `+0x34`, weight `+0x3c`, tie key `+0x40`.
The driver skips a group whose weight is not positive. A group that gets
no register can come back later in the pass under the same handle with
other flags and another priority.

The tool adds a section to a private copy of `c2.exe` (source in
`scripts/homm3/analysis/od_colors.asm`) and patches three sites. It logs
through the C runtime the compiler already imports. Each row is one group:
decision number, priority, tie key, weight, handle, flags, the register
chosen, the eligible registers and their non-zero costs. A row without a
decision number is a group the driver took and gave no register.

C2 names neither the function of a pass nor the variable of a group.
`--function NAME` finds the pass by forcing one decision and looking at
which function's bytes move. `--force N=REG` forces decision `N` and prints
the changed instructions, which identify the group.

Worked case, SoD's `savepcx` at 0x733a90 (Complete discards it). With the
row-byte count written as `if (bits == 1) ... else ...` in `WritePcxData`,
the constant `1` has four uses that a register would shorten and gets weight
1 and priority -24. The file handle returned by OpenFile, carried to the
header's `_lwrite`, has priority -26. Both can only take EBX. The constant
is coloured first, and the handle is then reloaded from the stack. SoD
keeps the handle in EBX and compares with the immediate. With a `switch`
on the bit count the constant has three uses and weight 0, the driver skips
it, and every register of the function agrees with SoD. Two instruction
groups remain: the `switch` itself, and the first-pixel sum, which SoD
forms in EAX and copies to EDI. The natural source that keeps the handle
ahead of the constant is not found.

### What the 4.11 DLL says about helpers

Call sequences of the full 4.11 DLL against retail's retained functions
agree call for call once VC5's `/Ob2` expansions are counted:

- `freeimage` ends with a call to `zeroimgdes`; retail has the eleven
  dwords cleared in line. Restored: `freeimage` calls `zeroimgdes` and VC5
  expands it to retail's bytes.
- `CreateDefaultPalette_` calls a colour-count helper (4.11 0x4156c8,
  `calc_DIBcolors_`) and `updatebitmapcolortable`; retail has both in line.
  Restored: the colour count is the `calc_DIBcolors_` call, exact.
- `loadpcx` calls `check_pcx` before the seek, then `ReadPcxData`.
  The latter calls `expand4to8`. At 0x40f5b1 and 0x40f5b5 in VIC32__.DLL
  the two cursors start on the last packed byte and the last output pixel.
  Each step decrements the output pointer. Only a high nibble decrements
  the input pointer. VC5 folds all three helpers into the 1,172-byte
  function shared by Complete and Chinese SoD.
- The 1991 `SAVEPCX.C` declares the kernels, reader and writer before the
  first function. The 1993 MSVIC.LIB lists `ReadPcxData`, `expand4to8` and
  `check_pcx` at +0x1a0, +0x412 and +0x466, then `victopcx`, `WritePcxData`
  and `write_pcx_header` at +0x5f8, +0x64e and +0x7fe. VIC32__.DLL places
  the writer helpers in the same order at 0x40f7a0, 0x40f7d0 and 0x40f938.
  Grouping the necessary prototypes above the tables gives the reload
  order [described above](#the-declaration-count-store1bppbits_-and-loadpcx).
  All 15 section payloads and 55 relocation sites, kinds and targets agree
  with the earlier exact object after resolving local symbols to offsets.
  The Win32 prototype order remains an inference.
- TIFF has three 12-byte tag defaults, contiguous in VIC32__.DLL at
  0x41d098, 0x41d0a4 and 0x41d0b0. The DLL separates the write resolution
  at 0x41ea4c from `comp_list` at 0x41ea58. VC5 aligns each of these
  objects to eight bytes in the Windows game.

## The lock members' .bss (lane FB, 2026-12-07)

Retail keeps the eight locks 0x28, 0x38, 0x48, 0x208, 0xd8, 0x40 and 0x40
bytes apart in all three images (game 0x6aad38..0x6ab140, h3ccmped
0x4cde60..0x4ce268), and the image's commons begin right behind lock 7.
The candidate's lock members were 0x78 bytes longer in total, which put
every common of h3ccmped (MFC's and the CRT's included) 0x80 above
retail's. The `.bss` of two period DLLs, read through their relocations
(scratch tools, not kept), says what each module keeps where. Both DLLs
come from an older compiler, which keeps the commons at the start of
`.bss`, each object's uninitialized statics behind them in link
(alphabetical) order, and initialized data in `.data`, zeros included:

| module | 4.11 `.bss` (1996-08) | 4.25 `.bss` (1998-03) | initialized (`.data`) |
| --- | --- | --- | --- |
| commons | 0x41c000..0x41c024: DIB mode, SetDIBColorTable, CreateDIBSection, Windows version, platform, instance (allocation module); the TIFF predictor; the JPEG bit accumulator and count | 0x41f000..0x41f028, one more in the allocation module | |
| colour matching | 24 (six pointers) | 52 | lock 0x41e108 |
| `cover` | 8 | 8 | lock 0x41e12c |
| print | 36 (24-byte area, three values) | 36 | lock 0x41e184 |
| BMP | 28 | 32 | lock 0x41e258 |
| JPEG | 476 | 476 | lock 0x41e678, JFIF pointer, the four memory files (48), EOI; 4.25 adds the four memory outputs (80) behind the files |
| TGA | 28 | 28 | lock 0x41e70c |
| TIFF | 132 | 128 | lock 0x41ea30; the LZW unlock flag in the codecs' object |
| allocation (`viccore`) | 4 (the GDI32 handle, 0x41c63c) | 4 | attach count 0x41ed00 |
| `wtaverage` | 8 | 8 | lock 0x41f080 |

VC5 emits an initializer of all zeros into `.bss`, behind the object's
uninitialized statics and in definition order (docs/vc6/data-layout.md
rule 5; measured on `victor_cover`: `= { 0 }` moves the lock from the
front to the end). Read that way, retail's spacing is the DLLs' modules
one by one, each member starting 8-aligned:

| member | `.bss` | lock at | retail (h3ccmped; game) |
| --- | --- | --- | --- |
| `viccore` | handle, attach count | | 0x4cde50; 0x6aad24 |
| `victor_wtaverage` | 8, lock | +0x08 | 0x4cde58; 0x6aad30 |
| `victor_cover` | 8, lock | +0x08 | 0x4cde80; 0x6aad58 |
| `victor_colormatch` | 24, lock | +0x18 | 0x4cdea8; 0x6aad80 |
| `victor_print` | 36 and 4 of alignment, lock | +0x28 | 0x4cdee0; 0x6aadb8 |
| `victor_jpeg` | 476 and 12 of alignment, lock, the memory files (48) | +0x1e8 | 0x4cdf28; 0x6aae00 |
| `victor_tiff` | 130 and 6 of alignment, lock, the LZW flag | +0x88 | 0x4ce160; 0x6ab038 |
| `victor_tga` | 28, lock | +0x20 | 0x4ce208; 0x6ab0e0 |
| `victor_bmp` | 28, lock | +0x20 | 0x4ce248; 0x6ab120 |

The game's Victor `.bss` begins at 0x6aad24, the allocation member's
handle, and ends with lock 7 at 0x6ab15c; both images agree on every row.
What follows for the sources:

- The locks are initialized definitions (`= { 0 }`), as are the JPEG
  memory files and the LZW unlock flag.
- The allocation module's Windows version, platform and instance are
  tentative definitions like the DIB mode and the two GDI entry points:
  commons, which `/OPT:REF` drops together with the initializer that
  alone reads them (h3ccmped's link holds three Victor commons before and
  after).
- The JPEG bit accumulator and count and the TIFF predictor are commons
  too. `victor_jpeg.cpp` and `victor_tiff.cpp` are still C++, which has no
  tentative definitions, so the three stand as `__declspec(selectany)`
  zeros, COMDATs that `/OPT:REF` drops the same way. That is a stand-in
  to remove when the two members are compiled as C.
- Retail's library has no memory outputs: the 80-byte table of 4.25 (and
  of repfiles98's `savejpgtobuffer`) has no room between locks 4 and 5,
  whose 188 bytes are the memory files and the TIFF state. Its JPEG writer
  is the 4.11 one (`savejpg` 0x40d4f0 opens, writes with `_lwrite` and
  closes itself; no `savejpgtobuffer`). So retail's library is older than
  repfiles98's 4.12 in this module, or a build without the buffer writer;
  the full 4.11 DLL fits the editors' dropped imports as well.
- The alignment inside the JPEG and TIFF members depends on VC5's walk,
  that is on the statics' names, and no original name is known. The JPEG
  member's names give retail's 488 bytes as they are. The TIFF member's
  gave 140, with four bytes ahead of the strips' block;
  `g_victorTiffPageIndex` (for `g_victorTiffPage`) is a name chosen to fit
  and marked so. (The page index and count are now the two fields of
  `g_victorTiffPageData`.)

h3ccmped, full builds before and after: `bss-size` 128 to 0,
`section-sizes` 240 to 112, `bss-misplaced` 113 (none of it Victor's),
`imports` 0, `data` 0, `rich` 1, `code-order` 114 to 112. Every common
from the second on stands at retail's address (all were 0x80 above). The
lock members have retail's sizes and lock offsets and stand a uniform 8
bytes above retail's, like the MFC and CRT objects ahead of them, until
artifact, CampaignEditorText and GameResource order their statics as
retail does (docs/vc6/data-layout.md); the first common's alignment
absorbs those 8 bytes. The 17 retained functions stay exact in the
three images (the editors' lock cleanups read CUR 97.86 until their
placement tables are regenerated, since VC5's static-symbol suffixes
moved).

### SoD print, resize, cover and JPEG recovery

The 191 Victor bodies in the Chinese executable include library code
discarded from Complete by /OPT:REF. Both builds use the same C sources
and VC5 SP3. The older 187-claim measurements above used an earlier
inventory. Against the 191 bodies, 147 now agree outside COFF fixups,
up from 138. All 147 fixups in the nine new matches resolve to the
expected original targets after applying their addends. This comparison
uses the original addresses of the targets. Several statics still occupy
different offsets in the linked image.

| SoD address | Function | Bytes | Fixups |
| --- | --- | ---: | ---: |
| 0x7343e0 | covertwo | 146 | 3 |
| 0x7358c0 | victorPrintImage | 1268 | 69 |
| 0x7363f0 | victorSetupDiffusion | 63 | 1 |
| 0x736f30 | victorJpegGetBits | 296 | 26 |
| 0x737e60 | outBits | 218 | 17 |
| 0x739750 | `GetMoreData` | 155 | 16 |
| 0x7416c0 | resize | 492 | 14 |
| 0x741ce0 | generate_ftable | 147 | 1 |
| 0x741d80 | victorImageAreasOverlap | 124 | 0 |

The 1991 PRTIMAGE.C groups the dimensions and scratch count before the
byte pointers. With that order and the unsigned byte count in the band,
VC5 keeps the width in EDI until 0x735c3a and emits both address
calculations at 0x735bda and 0x735bfd. VIC32__.DLL uses the band field
directly at 0x406cf8, 0x406d14 and 0x406da3. The 64 entries of the
earlier Halftone64 are identical. The older source supports the grouping
and table name. The Win32 private declarations remain inferred.

The two JPEG records are inferred from the six consecutive fields at
0x83bf90 (VIC32__.DLL 0x41c4f0) and the restart counter copies at
0x736915 and 0x736936 (DLL 0x40bfbd and 0x40bfc3). The reader reserves
the last 32 bytes only on longer reads. The writer consumes a byte for
each full group of eight bits. The two records together preserve the
0x238-byte storage block. Their positions within it still differ.

In a stock incremental SoD link the print worker gains one 16-byte
alignment interval and resize loses one. Fixing either alone shifts
later code. Together they restore the entry point and put 162 of the
191 bodies at their original starts, up from 72. Three span differences
remain. The JPEG header reader at 0x7381e0 ends 48 bytes early,
savetifpage at 0x73a3c0 takes 16 extra bytes and loadtifpage at
0x73b8c0 takes 32 extra bytes. The next 23 bodies after the JPEG reader
are 48 bytes early and the next six after savetifpage are 32 bytes
early. The shifts cancel after loadtifpage.

### TIFF directories, runs, palettes and bit ranges

Nineteen more bodies bring the SoD comparison to 166 of 191. The eight
affected VC5 members have 68 matching bodies out of 77. All 10,817 bytes
of the nineteen bodies agree outside the 451 COFF fields. Their targets
agree at the original addresses, including the directory reader's local
switch labels. The placements of the three remaining size differences
are unchanged.

* In SAVETIF.C, the directory count, size, index and status precede the
  long offsets. The first directory seek compares its return value with
  the header field itself (SoD 0x73d10e). Both page scanners inline this
  operation. The value reader swaps twice as many words for rational
  entries. The refill uses the entire short read. One run length shared
  by the horizontal, pass and vertical cases in the Group 4 reader
  accounts for the last two bytes at 0x73cb7b and 0x73cb7d.
* The 1991 PACK.C allocates 130 bytes for 127 input bytes. A final run at
  index 126 needs four bytes for the count and terminators. Its loop
  reads the count once where the literal and repeated paths meet. The
  RLE8 writer in savebmp.c has the same join at SoD 0x73f8ef and
  VIC32__.DLL 0x409680. Its run table has 264 bytes.
* The palette copy saves the source image type before clearing the
  destination grayscale bit (VIC32__.DLL 0x403d40). The descriptors may
  alias. The two color reduction loops retain the source base when
  computing their final row, resolving the earlier register difference.
  The palette converter checks both ranges before converting rows and
  the processing callback frees a temporary DIB only after allocation
  succeeds (0x74103f).
* The one-bit writer at 0x741160 shifts the first mask by eight minus
  both the bit position and the run length in that byte. The clearer at
  0x741210 uses the last bit index for both the byte and the mask.

These members share one source in both games. Complete and the editors
retain only a subset of the library. Their retained functions in these
members still match.

### Restoring the Victor contribution sizes and TIFF storage

Stock VC6 RTM LINK now places all 191 SoD Victor bodies at their original
starts. All padded spans agree. The VC5 objects match 172 of the 191 bodies
outside relocations. The six additions cover 5,679 bytes and 249 COFF
fields. At the original symbol addresses all 249 targets agree, including
the addends. A linked address can still differ if its data moved.

| SoD address | Function | Bytes | Fields |
| --- | --- | ---: | ---: |
| 0x732c40 | `viewimageex` | 730 | 18 |
| 0x738080 | `DivQTab` | 117 | 0 |
| 0x738b80 | `BuildHuffTable` | 436 | 0 |
| 0x738d40 | `write_jpeg_header` | 1096 | 51 |
| 0x739190 | `InitMcuInfo` | 738 | 45 |
| 0x73aca0 | `WriteTif` | 2562 | 135 |

The display routine subtracts each scroll origin once and negates a
negative difference for the screen coordinate. The reduction path
computes its color mode before choosing the operation. VICDEFS.H gives
`setupimgdes` a byte pointer and `calc_DIBcolors_` a mutable header.
The former still differs by register assignment. Only the latter needs
a declaration for calls from other reconstructed members.

The JPEG reader uses distinct views of the frame, scan, application,
restart and generic segments. Its five saved pointers and the two
table readers' local views restore 48 bytes at 0x7381e0. The body still
differs. The header writer tests quantization table 0 before table 1.
Reversing the operands of the OR preserves the instructions but
exchanges 0x83c038 and 0x83c044 at +0x172 and +0x178. The Huffman builder
walks the symbol sizes through a terminating zero. Frame setup indexes
the component descriptors without narrowing the dimensions first.

The TIFF page writer at 0x73a3c0 loses 16 bytes. The page scan owns its
local count. The delete call at 0x73ac3a uses the path inside the temporary
file's OFSTRUCT. The reader at 0x73b8c0 loses 32 bytes. It calculates the
destination byte offset before reading the strip tables. Its palette
path also runs on BAD_TIFF (-6, 0x73bcbc). The 4.11 DLL at 0x412069
takes that path only on success. Complete discards this code, so that
difference cannot establish separate behavior in the two games.
Both page functions still have code differences.

The strip writer uses `rcode`, `exbuff`, `cbyts` and `yy` for the
same jobs as Write8Tif in the 1991 SAVETIF.C. The SEH frame puts the
run encoder's working variables among each row writer's own locals.
In both the one- and two-dimensional cases, the end flag, makeup index,
code pointer and table pointer occur in that order. The Group 4 slots
interleave those four with the changing elements a0, a1, a2, b1 and b2.
The row and reference indices start in pairs, first white then black.
The inferred variable names fit the VC5 frame walk. The frame alone
cannot prove their original spellings.

The 1991 file also supplies eleven static names and `comp_list`.
The VC5 name walk puts Sctype, StripOffAddrs, RowsPStrip, ColMapVals,
Sotype, ColMapAddr, Cols, Comp, Rows, MotType and StripCtAddrs in
exactly that order in SoD. The 4.11 DLL has three adjacent resolution
fields at 0x41c5b8 and a pair of shorts at 0x41c624. SoD has the
same groups at 0x83c158 and 0x83c1b0. Two separately declared shorts
gain two unwanted bytes between them. The 25 field locations relative
to the start of this member now agree, including both shorts. Its lock
remains at +0x88. The other private names are hypotheses constrained
by their uses and the compiler's name walk.

The PageNumber, Predictor and ColorMap defaults are private 12-byte
IFD entries, packed together in VIC32__.DLL at 0x41d098. VC5 aligns
each to eight bytes in the archive. The same alignment separates the
resolution, five compression choices and file header in initialized
data. The linker supplies the gap before the next aligned contribution.
The stock link reproduces the entries at 0x7d34e0 and the full initialized
TIFF block at 0x8182f0. In the comparison with the same 146 game objects
the raw match rose from 4,293,695 to 4,304,721 of 4,521,984 bytes.
The whole Victor uninitialized block still stood eight bytes early there,
including 91 operands in the strip writer. Its other 44 fields matched
directly. The library uses the same source in both games and the two
editors.

### Palette octree

The two remaining color-tree bodies bring the SoD comparison to 174 of
191. All twelve colproc.c bodies match. The builder at 0x734db0 and the
insertion routine at 0x734ff0 cover 807 bytes and 20 relocation fields.
The fields agree at the original addresses, including their addends.

VIC32__.DLL 0x402d24 starts the current node and its parent at the root.
After allocating a child, insertion continues from the new node. SoD
keeps both pointers live in the expansion at 0x734f68, stores the child
in its parent at 0x734f6a and updates the parent at 0x734f74. The leaf
stores its palette index in the fourth byte of the color. An RGBQUAD
for both the source and the leaf reproduces the two callers' code.
The original C type spelling remains inferred.

### JPEG quality scale

With both TGA entry points, the BMP writer and the JPEG writer at
0x737240, VC5 reproduces 178 of the 191 SoD bodies. These four occupy
4,656 bytes. All 184 COFF fields agree at the original addresses,
including the addends. The stock link keeps all 191 starts in place.

After the clamp, qualities from 50 through 100 use
`200 - (quality << 1)`. SoD doubles the quality before subtracting at
0x73734a. Multiplication by two lets VC5 subtract from 100 first and
double the result, changing the registers in the quantizer loop. The
source spelling is inferred. Complete and the editors use the same
source and retain only the lock cleanup from each of these modules.

### PCX row width and two-image cleanup

The PCX writer at 0x733a90 uses the number of bytes to decide when to
flush, then passes the original width in pixels to `Align1bppBits_` at
0x733cd5. A 17-pixel bilevel row needs three bytes and the aligner
receives 17. VIC32__.DLL shows the same distinction at 0x40f7ed and
0x40f8a0. In `twoimagefcts_`, palette conversion failure frees the
row allocation independently of the helper's temporary RGB image.

Complete and the editors discard both functions. The shared source
preserves the six retained PCX functions in each. All 14 and 20
relocation targets respectively agree in SoD. The bodies still have
387 and 809 unequal positions outside those fields.

### TIFF strip reader

The shared VC5 source matches 179 of 191 SoD Victor bodies. The strip
reader at 0x73bd10 covers 1,984 bytes and 100 relocation fields,
including the twelve switch cases. All targets agree when resolved at
the original addresses. The exception table at 0x7d3520 links directly
to the filter at 0x73c41c and the handler at 0x73c42c.

The 1991 SAVETIF.C supplies `rcode`, `yy`, `cbyts` and `exbuff`.
The other local names remain inferred. Group 3's 13-bit input, table
entry and code length at 0x73c299, 0x73c2a6 and 0x73c2b8 share a scope
with the row position and end-of-line variables. A common run macro
also lets Group 4 reuse its mode variable for the run lookup. Allocation
failure branches to cleanup at 0x73bfc2.

With the same 146 game objects the stock incremental link gained 1,421
matching bytes. Of the reader's 100 fields, 44 match directly and 56
point eight bytes early into the displaced Victor uninitialized data.
Both page functions remain open. Complete and the two editors each
retain one exact function from this member.

### BMP row decoding and archive visibility

The BMP reader at 0x73f1a0 completes all ten BMP bodies. VC5 now
matches 180 of 191 Victor bodies in SoD. The reader's 1,236 bytes
include 41 relocation fields. All resolve to the original targets
when each symbol is placed at its native address.

MSVIC.LIB publishes `bmpdecomp8_`, `bmpdecomp4_`, `bmpcomp8_`
and `expand4to8_` in its SAVEBMP.C PUBDEF at file offset 0xaace.
BCVIC.LIB independently publishes the four at 0xc5b4 through 0xc5f6.
MSVIC's local records at 0xaa76 and 0xab3d name `ReadBmp`, `WriteBmp`,
`check_bmp`, `write_palette_data`, `mixed_rec` and `calc_freq`.
These are DOS names. Their use in Windows remains inferred.
Making the 8-bit decoder file-local expands it into the reader and
loses its standalone body. The 4-bit decoder can match either way.

The jump table at 0x73f65c sends the six formats to offsets 0x3f0,
0x362, 0x2f1, 0x3c5, 0x302 and 0x315 in the reader. Both compressed
cases share the result check at 0x73f4c3. The packed line size uses
the file depth before converting four bits to eight for the output.
The initial height check and the bottom-of-loop test give the short
exit at 0x73f5d6. A single palette-count assignment joins the two
paths at 0x73f634, as in the older PCX reader.

Both DOS archives keep the six-byte BMP buffer table private to this
member (MSVIC 0xab57, BCVIC 0xdad3). The Windows values differ.
The 1991 SAVEGIF.C uses `Fhandle`, `Cols` and `Rows` for the same
roles. Their use in SAVEBMP.C and the four BMP-specific names are
inferred. All 41 accesses to those seven objects agree on their
positions relative to the lock.

On the same game objects the stock incremental link preserves the
jump table. Of the reader's 41 fields, 24 match directly and 17 point
eight bytes early into the displaced Victor uninitialized data.
All 191 Victor bodies start at their original addresses.
Complete and each editor retain one exact body from this member.

### JPEG header reader

At 0x7381e0 the first marker dispatch and the frame type read the
same word from the input. The second dispatch reads the generic
segment header. An end-of-image marker before the scan returns -43
through the same cleanup as the failed JFIF check. The two expanded
refills assign the limit once, reserving 32 bytes when possible.
The names in the reader and the two expanded table helpers give
the observed VC5 exception frame. Their spelling remains inferred.

All 2,460 bytes match with the 103 references resolved at the
original addresses. The scope table at 0x7d34c8 points to the
filter at 0x738b15 and the handler at 0x738b28. The other 36 bodies
and their references are unchanged. This brings SoD to 181 of 191
Victor bodies. The retained lock cleanup in Complete and each editor
is still exact.

With the same 146 game objects the stock incremental link gains
31,410 matching bytes, including 29,952 in the relocation section.
Its directory size now agrees, while the section's virtual size
is four bytes short. Only 24 reader references match directly.
The remaining 79 point into the displaced JPEG storage.

### JPEG restart state and file-local storage

MSVIC.LIB's SAVEJPG.C initializes the third word of the restart
state to RST0 at 0x2c13. Its `FindRestartMarker` compares the
marker at 0xa67 and advances the expected value at 0xaa4–0xab1.
The interval, remaining count and expected marker occupy 0x88,
0x8a and 0x8c. BCVIC.LIB uses 0x0e, 0x10 and 0x12 for the same
sequence at 0x2a6b–0x2a71, 0x9fe and 0xa2d–0xa3a.
These are offsets within the DOS member.

SoD leaves four bytes after the two counters, from 0x83bfac to
the read callback at 0x83bfb0. The DLLs leave the same space after
the counter pairs at 0x41c4e8 (4.11), 0x41f524 (4.25) and 0x1002e4d8
(5.11e). None of these Windows builds directly accesses the slot.
An unused Win32 `int` for the expected marker is inferred from that
layout and the DOS logic. The Windows decoder still accepts the
whole range of restart markers.

The private names describe the uses and fit VC5's ordering of
uninitialized objects. Their original spelling is unknown. With
these names and only two counters the read callback lands four bytes
early and the lock eight early. With the third field all 16 objects
have their observed relative positions within the 0x238 bytes.
All 294 references in the 34 exact JPEG bodies agree relative to the
start of the block. The stock incremental link still puts the entire
block eight bytes early. Of the 103 header reader fields, 24 match
directly and 79 have this displacement. The same 146 game objects
give 858 displaced code references across the image, down from 1,129.

### DIB colour count and median cut

The 4.11 DLL's `calc_DIBcolors_` at 0x4156c8 reads `biClrUsed`
into the result register. Only a zero count needs the fallback
based on bit depth. Keeping the result in one local gives the
140-byte expansion in `setupimgdes` at 0x7329a0. Its source call,
the 30-byte helper and the expansion in `CreateDefaultPalette_`
are preserved.

The median cut at 0x742210 uses the inclusive colour count to
sort a box, then leaves its final entry for the second half.
The decrement at +0x26f follows the sort. Each of the histogram,
box selection and split loops initializes its counters together.
The final palette cursor advances once per colour. The four-byte
copy at +0x415 fills each remaining slot from the first colour,
as in the DLL at 0x403578. The sorter still receives the colour
list, count and axis.

All 1,098 bytes of `SelectPalette_` match, including its nine
calls. The other 23 bodies in these two objects keep their bytes
and references. All nine retained core routines remain exact in
Complete and each editor. The median cut is discarded there.

SoD now has 183 of 191 exact Victor bodies at native symbol
addresses. On the fixed 17-break game snapshot, the stock
incremental link changes only the two recovered bodies. It gains
49 and 908 matching bytes respectively, for 4,346,133 of 4,521,984
identical file bytes without normalization.

### JPEG encoder and input callbacks

The SoD encoder at 0x737640 inlines the block reduction loop
visible separately at 0x40e580 in the 4.11 DLL. Its frame takes
0x228 bytes. Both the copy and subsampling paths count eight rows
upwards in the same slot at EBP-0xa8. Each component change sets
the sampling factors and the rounding term. For each reduced
pixel, the inner loops sum the corresponding rectangle of samples
and add half the area before dividing by the area. Local names are
inferred from the operations and the VC5 frame layout.

Both input passes install close, seek and read callbacks together.
The memory and file sequences start at 0x7382b5 and 0x73830a in
the header reader and 0x736681 and 0x7366d1 in the loader. VC5
inlines the two shared helpers. The original helper boundaries
remain inferred. Factoring these operations preserves the other
36 JPEG bodies and all 578 of their reference fields, including
the operand order in quantization and header output.

All 1,782 encoder bytes match after accounting for the 55 reference
fields. Ten fields match directly in the linked image. The other
45 refer to the correct JPEG storage eight bytes below its original
address. The scope table at 0x7d34b8 matches, including both handler
addresses. The retained cleanup routine remains exact in Complete
and both editors.

This brings SoD to 184 of 191 exact Victor bodies. With the same
12 code-order breaks in the game objects, stock incremental linking
gains 1,555 identical file bytes. The gain includes eight bytes
after the body, three in the scope table and three in the relocation
section, giving 4,350,280 of 4,521,984 without normalization.

### JPEG information record

The 4.11-era and 4.25 Win32 `VICDEFS.H` headers agree on the
40-byte `JpegData` returned by `jpeginfo`. The dimensions, component
count, precision and four sampling factors are unsigned. The file
type and Victor bit depth are signed. SoD initializes `ftype` to
-1 in the header reader at 0x7381e0.

The restart loop in the decoder uses a signed comparison at
0x736c29 even though `comps` is unsigned. Converting the count to
`int` there preserves that branch. The input count comes from a
single byte in the frame header. The restored declaration leaves
all 37 JPEG bodies and their 633 reference fields unchanged.

### JPEG quantizer input

SoD's loader at 0x7365c0 scans the offset fields from 0x83c034
in 12-byte steps, ending at 0x83c064. An indexed loop over four
tables gives VC5 both addresses. The previous pointer loop checked
the same entries but used the table bases for the induction variable.

The 4.11 DLL at 0x40d29c reserves 136 bytes and requests 128 from
the read callback. The DOS MSVIC library's reader at module offset
0x872 also requests 128, with its input at BP-0x8e below six bytes
of locals. The array bound is inferred from these frames and SoD's
0x288-byte frame after inlining. The caller still consumes 64 values
in either precision.

The loader remains partial. Differing positions after masking VC5
relocations fall from 771 to 469. All 85 targets agree by identity.
In the stock link, 25 match directly, 59 point eight bytes early,
and the bit accumulator is at 0x83cc04 instead of 0x83cbf8. The
other 36 JPEG bodies and their 548 references are unchanged. The
same source preserves the retained cleanup in Complete and both
editors. With the game objects held at zero code-order breaks,
the two-pass link gains 435 identical bytes, reaching 4,340,381
of 4,521,984 without normalization.

### TIFF page reader and first pixel

The 4.11 DLL computes the same offset in the writer at
0x410c47–0x410c66 and the reader at 0x411f5e–0x411f7d. Both
calculate the bottom-up row and the horizontal byte offset
before adding the buffer address. The shared helper is inferred.
VC5 expands it in both functions.

The reader at 0x73b8c0 now matches all 1,101 bytes after accounting
for 60 absolute fields and 12 relative calls. In the linked image,
23 references match directly and 49 point to Victor data eight
bytes early. The other 33 routines outside the two page functions
retain their bytes and all 690 references. The retained cleanup
still matches in Complete and both editors.

The writer at 0x73a3c0 remains partial. Its differences after masking
relocations fall from 1,386 to 1,091, but the stack frame grows
from 0x350 to 0x354. The link still lacks one base relocation.
After accounting for storage movement, the writer has an extra
reference to the directory entry base at 0x8184aa and lacks the
two indexed stores at 0x8184ae and 0x8184b2.

The stock incremental link gains 421 identical bytes, 378 in the
writer, 37 in the reader and six in the relocation section. The
raw match is 4,340,802 of 4,521,984. All 191 Victor bodies start at
their original addresses and 185 match after relocation accounting.

### Copying overlapping image areas

The 4.11 DLL at 0x403db8 and SoD at 0x7428b0 validate the two
descriptors in sequence and reject a depth mismatch before calling
`set_rows_cols_`. SoD loads the destination depth into a word
register for this comparison. Both implementations compare the
first rows in bottom-up buffer coordinates. If the source row
number is larger, they start at the opposite ends of both areas.
For overlapping copies this keeps unread rows intact.

Keeping the two initial coordinates separate from the selected
starting rows lets VC5 subtract the common height and increment
each result at 0x742937–0x74293f. Updating the original coordinates
in place made VC5 compute one minus the height first. The exact
version keeps the existing signed divisions for horizontal offsets.

All 489 bytes, including the eight calls, match directly in the
stock SoD link. The other three routines and six reference fields
in `copy.c` are unchanged. Complete and the editors discard these
functions. The link gains 412 matching bytes in the body and three
in the following alignment, with no other changes. The raw total
is 4,341,217 of 4,521,984. This brings Victor to 186 of 191 exact
bodies.

### Victor helper names and call boundaries

The DOS MSVIC.LIB local symbols identify the private helpers. The 4.11
Win32 DLL retains separate calls to them. The Windows private spellings
are inferred where those call sites and operations agree. The public
Win32 header supplies `CALC_WIDTH`, `CALC_HEIGHT`, `BUFFER_BYTES` and
`isPaletteColorImage`. Both games use the same definitions.

- In DOS COPY.C, `copyimage` calls `copy_bits` then `copy_palette`.
  Each narrower export calls one of them. The DLL calls the palette
  helper at 0x403d32 and 0x403f8c. VC5 expands it into both SoD
  bodies at 0x742780 and 0x742830 and retains `copy_bits` at 0x7428b0.
- DOS SAVEPCX.C calls `write_pcx_header`, `WritePcxData` and `victopcx`
  at module offsets 0x53d, 0x54d and 0x59f. The DLL repeats the calls
  at 0x40f70d, 0x40f717 and 0x40f74b. Its header writer also uses
  `victopcx` at 0x40f9fa. SoD expands all three into 0x733a90 and
  calls the row encoder `packpcx_` at 0x7340e0.
- DOS SAVEJPG.C calls `ZeroAllocVars`, `GetQuantTables`, `SetUpHuffTables`,
  `InitLoadJpeg`, `check_jpeg`, `ReadJpg` and `FreeAll` between offsets
  0x9f and 0x10b. In the DLL the file and memory entry points share
  0x40b9b0, which calls `ReadJpg` at 0x40bb21. In SoD the corresponding
  worker at 0x7365c0 retains that call to 0x736a80. The surrounding
  table readers and restart logic are partly inlined.
- DOS SAVETIF.C calls `check_comp_type`, `AllocStrips`, `WriteTif` and
  `write_tif_header` in that order. The DLL page writer at 0x410968
  keeps these operations. SoD's writer at 0x73a3c0 calls `WriteTif`
  at 0x73aca0. Both palette paths use `fix_pal` at 0x73e060.
  The DOS writer has no equivalent of the Win32 page append path.

DOS TWOIMAGE.C tracks three row positions and shares the second row
buffer with the result. In the DLL at 0x414d00–0x414d36 all three
bottom-up row indices are calculated before choosing the temporary
RGB destination. SoD at 0x74146a uses the original destination's height
even when the later store uses the RGB copy. On conversion failure
the row buffer still needs freeing.

The shared source keeps the other affected VC5 bodies and their
relocations unchanged. In `twoimagefcts_` at 0x741270 the 20 reference
targets agree in order. Differences in the original 1,098 bytes after
masking relocations fall from 809 to 525. The new code uses all 1,104
bytes of the aligned span. The first source address and destination
bit offset still have different register assignments. Complete drops
this member. The exact count in SoD remains 186 of 191.

With the same 146 game objects on the SSD before and after this
change, stock Microsoft LINK.EXE gains 306 matching bytes, from
4,340,867 to 4,341,173 of 4,521,984. This comparison uses a different
game snapshot from the previous copy measurement. Only the span
0x741270–0x7416bf changes. All 20 linked targets match SoD. The first
12 reference fields now have the original offsets and the last eight
are six bytes late. `resize` still starts at 0x7416c0.

### Original names and the stock link (2026-12-19)

The recovered names and helper boundaries leave every Victor object with
the same executable sections in the same order, with the same sizes and
relocation counts. VC5 expands the new PCX reader helpers into `loadpcx`
and the other split helpers into their callers. Only the number of
declarations in `victor.h` changes code, through the
[period-64 handle effect](handle-period.md).

VICDEFS.H declares the colour-matching modes as the enumeration `CR_VAR`
(`CR_OCTREENODIFF`, `CR_OCTREEDIFF`, `CR_TSDNODIFF`, `CR_TSDDIFF`, with
`CR_LOW` and `CR_HIGH`). In `victor.h` it adds six symbols ahead of every
module's own. With the other header changes the module symbols start
three later than before. VC5 then assigns other registers in
`victorAddTreeColors` and its section shrinks from 304 to 288 bytes. SoD
3.1 keeps the body at 0x734ff0 with 0x121 bytes, which fills 304.
Complete discards the function, but LINK sorts its section with the
others first. With the key (288, 4), fourteen runs of game symbols move
in the stock link, from 0x422f50 in `ai.obj` to 0x54d120 in `rmg.obj`.
The same tree linked with the earlier `colproc.obj` gives the exact map.
A replay of the stock sort on the exact link's capture (`homm3 verify
icf-array --override`) varied only this entry over every size from 16
to 4,096 bytes and every relocation count from 0 to 8. The retail
survivors need no change only for 304 to 320 bytes, or exactly 400 with
three or four relocations. The 288-byte section needs nine different
survivors. The retail survivors therefore agree with the 304-byte
section that SoD shows.

The modes therefore stay numbers in `colproc.c`, `rgbtopal.c` and
`viccore.c`, and `victor.h` names them in a comment. The module symbols
now start three earlier than before. All 23 objects keep their section
keys and the stock link reproduces the GOG executable. Four bodies that
Complete discards take other registers at the same size. SoD now has
182 of 191 exact Victor bodies instead of 186.

| SoD 3.1 | Function | Key |
| --- | --- | --- |
| 0x7342d0 | `wtavgtwo` | 96, 2 |
| 0x738080 | `DivQTab` | 128, 0 |
| 0x738d40 | `write_jpeg_header` | 1104, 51 |
| 0x741210 | `victorClearBits` | 96, 2 |

Adding k declarations behind `#include "victor.h"` moves a module's
symbols by s = k - 3 from the earlier tree. Each module was compiled for
s from -3 to 60. These bodies keep their SoD bytes in the ranges shown.

| Body | s |
| --- | --- |
| `loadpcx` (Complete) | -3..28, 57..58 |
| `Store1bppBits_` (Complete) | -3..8, 31..40, 57..60 |
| `victorAddTreeColors` | -3..2, 19..34, 51..60 |
| `wtavgtwo` | -2..2, 4, 6..10, 12, 30..34, 36, 38..42, 44 |
| `covertwo` | -3..0, 13..32, 45..60 |
| `loadtga` | -3..2 |
| `victorClearBits` | 0..15, 32..54 |
| `DivQTab` | -2..13, 30..45 |
| `write_jpeg_header` | -2..0, 4..8, 12..16, 20..24, 28..32, 36..40 |

Only s = 0, the count before the names, keeps all of them. Several
other shifts change keys as well: `savetga` grows from 1360 to 1376 or
1392 bytes for s of 8 and above, and `write_jpeg_header` grows to 1120
bytes from 43. The old count would need the invented status enumeration,
the PCX kernel prototypes in `victor.h` and the table prototypes outside
it, against VICDEFS.H and the 1991 SAVEPCX.C. The original header has
many more declarations, so neither count is evidence of its own.
