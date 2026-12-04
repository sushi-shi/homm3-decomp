# Null pointer constants

The tree spells zero for its target, in the era's MSVC style: `NULL` where
zero is a null pointer, `0` (or `FALSE`, or the terminator convention below)
where it is a number, a Boolean or a character. VC6's C++ `NULL` is `0`
(`stddef.h`, `stdio.h`, `windef.h`: `#define NULL 0` under `__cplusplus`), so
the two spellings preprocess to the same token and every object is identical;
the choice is source readability only. No native source fixes the spelling:
Dreamcast and Mac evidence are object code, and the Loki strings recovered so
far (`docs/reference/original-names-loki.tsv`) carry names, not expressions.
The convention is therefore the tree's own: before this pass it already
wrote `NULL` at 4,986 of its 5,017 compiled pointer zeros.

Measured by `homm3 null-constants` (`scripts/homm3/analysis/null_constants.py`),
which parses every non-vendor unit of the three images with libclang
(`extract`, cached in `build/null-constants/`), and reads where each zero was
written (`clang_getFileLocation`), so a zero spelled as a macro argument
counts and a zero produced by a macro body (`DC_ADDRESS`, `VA_COMPGEN`,
`FALSE`, a project `#define`) does not. `census` gives counts per kind and
image (`--files`, `--roles`, `--sites`), `apply` respells the `zero-pointer`
kind in place and lists the functions whose banked CUR is below MAX.

## Rule

- `0` converted to a pointer or pointer-to-member (assignment,
  initialization, comparison, return, argument, default argument, member
  initializer, aggregate element) is written `NULL`.
- `NULL` meeting a non-pointer is written for its target: `0` for an
  integer, `WPARAM`/`LPARAM` or index, `FALSE` for a `BOOL`, `0` for a
  character (below).
- The `value` argument of the memset-shaped `MEMSET`/`MEMSET_LOCAL` macros
  (`include/Game/va.h`) stays `0` whatever the destination's element type: it is
  memset's int fill byte.
- Character terminators: either `0` or `'\0'` is fine. The tree writes `0`
  (69 assignments of `0` to a plain `char` against 5 of `'\0'`, and 815 `0`
  elements of `char` tables); keep a file's existing spelling.
- A zero in a template whose target depends on a template parameter is
  reported (`zero-dependent`) and decided by reading; all 17 are integer
  counts and reference counts.
- Text the compiler does not parse (`assert(...)` under `NDEBUG`) follows the
  same rule by reading.

`homm3 null-constants` does not see expressions inside the statements libclang
rejects (the 236 game and 147 map-editor errors helper-search also reports:
`min`/`max` ambiguity, Bink inline assembly, `rmg` temporaries bound to
references).

## Census (2026-12-04, base 5577ce8fe)

Unique sites (a header site counts once), with the images that compile them:

| Kind | Sites | game | h3maped | h3ccmped | Disposition |
| --- | ---: | ---: | ---: | ---: | --- |
| `zero-pointer` | 31 | 31 | 2 | 2 | 22 respelled `NULL` (overview.cpp 13, events.cpp 9); 8 are `MEMSET`/`MEMSET_LOCAL` fill values, kept; csequence.cpp's `f(0)` kept (below) |
| `null-pointer` | 4,986 | 4,108 | 1,938 | 1,720 | the convention |
| `null-integer`, `null-char` | 0 | 0 | 0 | 0 | - |
| `zero-cast` (`(T *)0`), `zero-other` (`0L`, `'\0'` to a pointer) | 0 | 0 | 0 | 0 | - |
| `zero-dependent` | 17 | 4 | 14 | 12 | template integers, kept |
| `char-zero` / `char-nul` | 926 / 5 | | | | terminator convention, kept |

Outside the parsed code, six pointer comparisons with `0` inside `assert`
were respelled `NULL` (gzinflatebuf.cpp 4, objecttype.cpp, mousemgr.cpp).

Every respelling was gated by object identity: each unit that compiles a
touched file, in every image, built from HEAD and from the tree and compared
section by section (raw bytes and relocations): game `events`, `overview`,
`gzinflatebuf`, `objecttype`, `mousemgr`; h3maped `gzinflatebuf`,
`objecttype`; h3ccmped `gzinflatebuf`. All were identical object files. No
touched function was below its banked MAX.

`CSequence::CSequence()` keeps `f(0)`: `src/ResourceManager/csequence.cpp` is also built by
both editors, where nothing it includes defines `NULL` (VC6 C2065). The game
build of `f(NULL)` was identical; adding a header only for the spelling is not
worth it. `apply` does not check that `NULL` is visible: compile every image
that builds a touched file.

## Debt row

`homm3 debt` counts `null_constants.open_sites`: sites of the kinds
`zero-pointer`, `zero-cast`, `zero-other`, `null-integer` and `null-char`,
minus `MEMSET`/`MEMSET_LOCAL` fill values, from the extracted cache (no row
value when nothing is extracted). The target is zero.
