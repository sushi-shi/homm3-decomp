# Images: more than one linked program

The repository reconstructs the game, `HEROES3.EXE`, and the programs built
from the same source tree. Each program is an **image**. The game is the
default image `game`. Another image is a pin in `config/project.toml` with
`image = true`; its key selects it on the command line:

```sh
homm3 --image h3maped census --write
homm3 --image h3maped placements --write
homm3 --image h3maped delink
```

`--image KEY` comes before the subcommand. It sets `$HOMM3_IMAGE`, which every
child process inherits (`homm3.core.images`). Without it every command works
on the game exactly as before.

| Image | Executable | Compiler profile |
| --- | --- | --- |
| `game` | GOG Complete 4.0 `HEROES3.EXE` | `/O2 /Ob2 /Oy- /Op /MT /Gr /GX` |
| `h3maped` | GOG Complete 4.0 `h3maped.exe` (map editor) | `/O1 /Ob2 /GR` for its own objects; `/O2 /GR` for the prebuilt Libraries archive; zlib and Victor reuse the game's objects |
| `h3ccmped` | GOG Complete 4.0 `h3ccmped.exe` (campaign editor) | `/O2 /GR` for its own objects and the prebuilt Libraries archive; zlib and Victor reuse the game's objects |

## Where an image keeps its state

| What | Game | Another image |
| --- | --- | --- |
| Retail tables | `config/retail/` | `config/retail/<image>/` |
| Units and profiles | `config/units.toml` | `config/units.<image>.toml` |
| Score ledger | `config/match_baseline.tsv` | `config/match_baseline.<image>.tsv` |
| Generated state | `build/{gen,objdiff,delink,pdb}` | `build/<image>/{gen,objdiff,delink,pdb}` |
| Ninja graph | `build.ninja` | `build/<image>/build.ninja` |
| Block in `docs/scores.md` | `match-score` | `<image>-match-score` |

The toolchain, the Wine prefix, the staged executables under `build/orig/`
and the Dreamcast and Mac evidence are shared. `homm3.core.images.path()`
maps a game-relative per-image path (`build/gen/...`, `config/retail/...`,
the ledger, the manifest) to the selected image's spelling; for the game it
returns the path unchanged, so the game's files, scores and gates do not move.

## The census of another image

The game's census was carved once and is hand-owned. Another image derives
its census from its pinned executable (`homm3.census`):

- `functions.tsv`: function starts from recursive descent over seeds of
  decreasing strength (entry, EH funclets, call and tail targets, the code
  after a zero-displacement `jmp`, runs of code pointers in data, immediate
  code addresses, isolated data pointers, then the code after each decoded
  extent). Extents partition `.text` to the next start minus padding. A C++
  EH registration stub (`mov eax, offset FuncInfo; jmp ___CxxFrameHandler`)
  is never a start: as in the game's census it closes its parent's
  `.text$x` group, so the parent's `offset stub` reads as the last funclet
  plus its size, the form the comparison canonicalizes (also for the
  editor's `/O1` prologue `mov eax, offset stub; call __EH_prolog`).
  An explicitly reviewed whole-library section also anchors a body at its
  start, whichever of its symbols the row names (strchr.obj opens with an
  unlabelled block before `_strchr`). After ordinary descent, such verified
  anchors recover otherwise missed entries without another heuristic gap sweep.
- `vtables.tsv`: RTTI vtables (the dword before each is its Complete Object
  Locator, which names the class) and tables that code stores as a vptr.
- `relocs.tsv` and `reloc-evidence.tsv`: the vendored `find_relocs` channels.
  A data dword pointing into a function's interior is dropped.
  An instruction's immediate can also look like an image address. The
  editors use `0x0040ffff` as a mask and the map editor passes the GDI
  raster operation `0x005a0049`. For a reviewed library function the
  instruction must be reached from its named entry and the pinned section
  must reproduce every fixed byte. If none of the immediate's four bytes
  carries a COFF relocation, the evidence row records the member, section
  and offset and the relocation list omits the scalar. This rule leaves
  memory displacements and switch tables alone.
- `funclets.tsv` and `init-thunks.tsv`: EH funclets with their parent
  functions (the function whose `__ehhandler` stub names their FuncInfo),
  and the `.CRT$XCU` initializer table (the larger table the CRT hands to
  `_initterm`). An `/O1` slot holds a `jmp $+5`, so the initializer body
  after it joins the table, and so do the cleanups the initializers
  register with `_atexit` (slot `-`): like the game's, they are
  compiler-generated and outside the scores. A slot wrapper consisting of
  a direct call and a tail jump also names a separate registration body
  when that body is exactly `push cleanup; call _atexit; pop ecx; ret`.
  That body inherits the slot; the wrapper's first callee is not classified
  merely because the wrapper calls it.
- `runtime-map.tsv`: statically linked library functions, each the unique
  masked match of a LIBCMT, LIBCPMT or SP3 NAFXCW member function. Compiler
  NOP/INT3 tails are removed only at decoded instruction boundaries: a final
  `90` or `CC` inside an immediate or short-jump displacement remains code.
  They are named, not matched, and excluded from the scores.
  Explicit whole-section owners also supply their original public COFF entry
  names at existing census starts, provided each complete census body fits
  inside the verified section; the last one may run over the 0xCC fill
  before the next section, shorter than 16 bytes and ending on a 4-byte
  boundary (`_sqrt` before `__ftol`). Internal labels and new starts are not inferred.
  Reviewed `alias` contributions can preserve a second native-proven name at
  an already named runtime entry. They never create a runtime owner: a
  library alias folded into game code remains game-owned.
  If a reviewed export contradicts the heuristic primary, only verified
  exports and explicit aliases can restore other names at that address.
  For example, the map editor's `CToolBarCtrl::Create` loads the string
  `ToolbarWindow32`. Two other `Create` methods have the same fixed
  instructions but reference different class names.

`homm3 --image KEY census --check` fails when the committed tables no longer
match the derivation.

## Shared units and placements

A unit that the game or another image also compiles is the same source
file. Its `VA()` claims spell its owner's addresses, so the image never reads
them: the campaign editor compiles the map editor's `src/Editor/Player.cpp`
and places it like a game source. The `$E` initializers and static
destructors of such a unit take the owner's compiler-function names (the
owner's `build/<image>/gen/compgen_claims.tsv`, so `homm3 build` builds the
images in pin order). The image
compiles the file with its own profile and **places** its functions
(`homm3.census.placements`, `config/retail/<image>/placements.tsv`):

1. a compiled body that equals exactly one census function of the same size,
   relocation fields masked; a body equal at several (one template member
   instantiated for two element types) is placed at the one start whose
   referents agree with retail's, once the other steps have placed them;
2. the callees and referents named by the relocations of each placed body,
   read from the retail bytes (where the layouts differ, the absolute
   operands pair by order when both bodies have the same number). A shared
   unit's `$E` initializers and static destructors take the game's
   compiler-function names (`__h3cg$...`), which the image's comparison
   claims unsized;
3. the slots of each RTTI-named vtable;
4. string literals: a `??_C@` literal whose bytes sit at exactly one retail
   address that code references anchors the compiled functions that use it.
   A function still unplaced is placed where retail references all of its
   anchored literals together, when that is one unclaimed census function;
5. masked prefixes: a function still unplaced whose masked bytes agree with
   the start of exactly one unclaimed census function for 32 fixed bytes,
   8 more than any other start, with a size within a factor of two (a body
   whose tail the image's compile changes).

Steps 2 and 3 follow every other step. A placed body names a referent only
where the opcode byte before its relocation field agrees with retail, so a
body that differs elsewhere still names its callees where it agrees. Steps 4
and 5 never contradict an earlier placement. A name that reaches two
addresses (or one the runtime map already gives a library address), or an
address that receives two names, is dropped, except an
`/OPT:ICF` fold: when the names that reach only that address have compiled
bodies that agree byte for byte, the first of them places it, and the
comparison names the others' references after it (`vector<T*>::push_back`
for every pointer `T`). Names keep
their checkout-independent anonymous-namespace spelling. The label model
reads the table as the image's claims (channel `placement`).

A compiler-generated reference initializer can have only three fixed bytes:
`mov [destination], backing-address; ret`. The general byte threshold stays
unchanged. This form is admitted only for a source-owned `STATIC_CTOR`, with
an independently placed destination, a unique census body reached directly
or through one jump from a CRT slot, exactly the two reviewed relocations,
and a matching, unrelocated four-byte backing object. Conflicting identities
and multiple matching bodies remain unplaced.

A shared source may also name the image's address of a definition with
`VA_AT(image, addr, size)` (HoMM2's marker): a body the image compiles
differently from the game (the map editor's `/O1` forms of the line
walker's helpers), or one only the image keeps, which the game links
unreferenced and `/OPT:REF` drops (the map editor's river and road erase
operations in `src/Editor/rmg_river.cpp` and `src/Editor/rmg_road.cpp`). The game reads
the file as written and never sees the marker. The image extracts the
shared source like its own (`homm3.retail_labels.source.image_view`): its
`VA_AT(image, ...)` markers are its `VA()` claims and every game claim is
blanked; placement never repeats or contradicts such a claim. A definition
with a `VA_AT` and no `VA()` is not an unclaimed game function: the game's
source-ownership and source-inventory gates account for it as
`other_image` instead of requiring a Windows-only row.

Sources only the image compiles spell the image's own addresses in
`VA()`/`DATA()` and are extracted like game sources. They live in the
image's source directory, the pin's `sources` key (`editor` for h3maped, the
original's `Editor\` directory, `src/Editor/` and `include/Editor/`;
`campaign_editor` for h3ccmped, the original's `CampaignEditor\`). The
game's and every other image's claim, ownership, cleanliness and accounting
scans skip those trees (`homm3.core.images.foreign`); the image's scans read
only them. The cleanliness board (`homm3.cleanliness.board`) runs once per
image with the same rules: the game's counts every file outside the editors'
trees against `config/cleanliness/baseline.tsv`, an editor's counts only its
own trees against `config/cleanliness/baseline.<KEY>.tsv` (its enum, macro
and local-class registries still see the game's trees it compiles).

The image's own units take part in placement too. A function or datum an
own unit places is normally a suggestion for its `VA()`/`DATA()` claim
(`placements --suggest UNIT`), never a table row. The exception is a
pick-any COMDAT (`IMAGE_COMDAT_SELECT_ANY`: a header inline, a template
instance, a ThrowInfo or a string literal; `/Gy` packages ordinary
functions as no-duplicates COMDATs instead): its header may sit in another
image's tree, whose claims spell that image's addresses, so no source can
claim it. Such a placement is a table row when no own source claims its
address, no shared unit's name labels it, and no other own name reaches it
(the campaign editor's inline `TRawOStream::TWriteFailure(int)`, which every
writer in CampaignDoc.cpp calls, is placed this way). An own unit's body
whose masked bytes equal retail at its own `VA()` claim also seeds the
reference propagation of step 2, so the template instances it calls are
named (the campaign editor's `TScenarioStartingBonusCloner::setClone<T>`,
whose masked bodies coincide across `T`); `placements` refreshes the own
units' claim fragments first.

## The SP3 MFC overlay

The shared toolchain carries the RTM MFC (`mfc/LIB/NAFXCW.LIB`, members
stamped C++ 8168). The editors link SP3's library (members stamped 8447) and
compile against SP3's changed headers. `homm3 --image h3maped init --mfc-sp3
DIR` verifies the pinned files of the extracted `vc98/mfc` from VS6 SP3
(`config/project.toml [toolchain.mfc_sp3.files]`, the TechNet disc the
toolchain release already uses) and copies them to `build/mfc-sp3/`. The
image's units put `build/mfc-sp3/include` ahead of the toolchain's MFC headers,
and the census names MFC code from `build/mfc-sp3/lib/nafxcw.lib`.

## Building an image

A full `homm3 build` builds the game, then every other pinned image, each
in its own process; a failed image fails the build. An image whose
executable (staged copy or `$HOMM3_<KEY>_EXE`) or SP3 MFC overlay
(`build/mfc-sp3` or `$HOMM3_MFC_SP3`) is missing fails the build before the
game compiles, so a tree without the editors can never pass as green.
`homm3 build --skip-image KEY` is the explicit opt-out; the closing summary
names every skipped image. `homm3 worktree new` stages each image from the
seed's copy or its `$HOMM3_<KEY>_EXE` override. `homm3 --image h3maped build [--fast TU]`
builds one image alone: configure, ninja, the placements check, delink,
report, ledger, the banked-rows and VA-claim gates, its cleanliness board
and its README block.
The game's `--fast` loop never builds an image. The steps by hand:

```sh
homm3 --image h3maped init --exe /path/to/h3maped.exe --mfc-sp3 /path/to/vc98/mfc
homm3 --image h3maped census --write        # after a census-tool change
homm3 --image h3maped configure
ninja -f build/h3maped/build.ninja -j4 objects
homm3 --image h3maped placements --write    # after a compile of shared units
homm3 --image h3maped delink
homm3 --image h3maped status update --write-readme
```

Compile before the first delink. Label extraction binds each `VA_COMPGEN`
claim to the name the unit's base object gives that compiler-generated body,
so a `homm3 --image KEY delink --unit U` run in a fresh worktree, before the
image's objects exist, leaves every such claim on its `__h3cg$...`
placeholder. The next `build --fast` then compiles everything and stops in
normalize with `unclaimed semantic compiler functions: __h3cg$<unit>$...`.
A delink after the compile binds them: `delink --unit U` for the units being
scored (the others keep their placeholders and are not scored), or the whole
`homm3 --image KEY delink`.

The game's commands, ledger, README block and gates are unchanged by any of
these.
