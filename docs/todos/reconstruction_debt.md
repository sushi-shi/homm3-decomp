# Reconstruction debt

The checklist is measured, not maintained by hand: `homm3 debt` counts each
category over `src/` and `include/`, and the checklist below renders the
same rows (`homm3 debt --write-readme`, or any README refresh of the game). Each row links its record under `docs/cleanup/` or
`docs/reconstruction/`, where dispositions, kept sites and rejected probes
are written. Reviewed sites that stay are kept by rows of
`config/reviews/debt.tsv` and leave the open count.

The [source cleanup review](../cleanup/README.md) tracks the H1/H2-style
enum, control-flow, type, naming and editor cleanup lanes.

## Checklist

<!-- reconstruction-debt:start -->

Source constructs a reconstruction introduces and the original probably did not have, one line per category: open sites (open / measured where some have a recorded verdict), over `src/` and `include/`. A count is a review input, not a defect total. `homm3 debt` measures it (`--sites KEY` lists the sites).

|  | Category | Open | Lane | What closes it | Record |
| --- | --- | ---: | --- | --- | --- |
| [ ] | Casts | 52 / 3,018 | C2: enum, reinterpret; D: record | every written named cast, until it has a verdict (needed at an ABI boundary, or the real type replaces it) | [casts](../cleanup/casts.md) |
| [ ] | Unions | 3 / 9 | D | union definitions; a member-resolution census per union, and no avoidable alternate views | [unions](../cleanup/unions.md) |
| [ ] | gotos | 12 / 40 | C2 | goto statements, each justified against retail's CFG; no address-derived labels | [goto-audit](../reconstruction/goto-audit.md) |
| [ ] | Placeholder and padding members | 1 / 82 | D | `m_unknown*`, `m_unk*`, `m_field*`, `m_pad*`, `m_*Padding`, `reserved*` declarations: name them from their readers or record why they are unused | [members](../cleanup/members.md) |
| [x] | Placeholder names | 0 / 1 | C2 | other unknown-role, ordinal and address-derived identifiers (distinct names) | [naming-ownership](../cleanup/naming-ownership.md) |
| [ ] | Project-named globals | 24 / 503 | N | distinct `g_` names: a Dreamcast/Loki spelling where a native reference proves one (docs/reference/original-names.tsv), else a recorded reason | [naming-ownership](../cleanup/naming-ownership.md) |
| [ ] | Reused and slot-holder locals | 22 / 84 | D | locals with slot-holder or generic names (`temp*`, `tmp*`, `unused*`, `dummy*`, `value2`, ...): split a local reused for unrelated values, name a slot holder by its role | [locals](../cleanup/locals.md) |
| [x] | Compiler warnings | 0 / 1,072 | D | clang uninitialized-read, sequencing, width and sign diagnostics without a triage verdict | [compiler-warnings](../cleanup/compiler-warnings.md) |
| [ ] | Per-TU compiler settings | 2 / 25 | D | units on a flag profile other than their image family's base (excluding precompiled headers): an original build setting or a fitting device | [inline-configuration](../cleanup/inline-configuration.md) |
| [ ] | 0/1 `int` functions | 5 / 64 | D | integer functions whose every return is 0/1 or a comparison: bool, enum or range candidates (native mangling decides interfaces) | [boolean-types](../cleanup/boolean-types.md) |
| [ ] | `bool` from native names | — | D | declarations a native decorated name types `bool` (Dreamcast `_N`, Loki `b`) and `0`/`1` meeting a `bool` (`homm3 bool-literals`, from its cache) | [bool-literals](../cleanup/bool-literals.md) |
| [ ] | Undecided literals | 124 | C2 | bare literals `homm3 constants --literals` ranks (score >= 2) that are neither named nor kept | [enums-constants](../cleanup/enums-constants.md) |
| [x] | Equal-valued enums | 0 | — | duplicate enum blocks without a reuse/retain decision (config/reviews/enum-reuse.tsv) | [enum-census](../cleanup/enum-census.md) |
| [ ] | Inline-budget devices | 18 / 22 | C2 | `HOMM3_RELEASE_VERIFY`, `__forceinline` and inline pragmas: each a recovered invariant or a lever to remove | [inline-configuration](../cleanup/inline-configuration.md) |
| [x] | MFC inline bodies by hand | 0 | D | AFX*.INL member bodies written out in the editors instead of `CWnd`/`CRect`/`CString`/`CButton` calls | [mfc-inline-helpers](../cleanup/mfc-inline-helpers.md) |
| [x] | SDK macros and constants by hand | 0 | D | `LOWORD`/`HIWORD`/`MAKELONG`, `HRESULT_CODE`, `DDERR_*`/`DSERR_*`/`DPERR_*`, `WM_*`/`VK_*`/`MB_*` written as numbers | [sdk-constants](../cleanup/sdk-constants.md) |
| [ ] | Bare blocks | 24 / 93 | C2 | `{ }` statement blocks with no control statement | [control-flow](../cleanup/control-flow.md) |
| [x] | `#if 0` regions | 0 | C2 | disabled source (carcass copies of library instantiations included) | [control-flow](../cleanup/control-flow.md) |
| [ ] | Flagged levers | 35 | C2 | `FLAGGED FOR CLEANUP` levers accepted for an exact match | [levers](../cleanup/levers.md) |
| [ ] | Compiler expansions written as source | — | K | `homm3 compgen-search` sites of the compiler-shaped kinds (`new` + init, bit guards, vftable stores, `memset(this)`, constructor calls, null-guarded adjusts, `!!`, `_ftol`, EH state locals, `if`+`do`/`while`) outside functions with a FLAGGED FOR CLEANUP note: write the construct | [compiler-expansions](../cleanup/compiler-expansions.md) |
| [x] | Negative offsets | 0 / 13 | D | `[-N]` indexing, pointer steps back and container-of | [address-arithmetic-audit](../reconstruction/address-arithmetic-audit.md) |
| [x] | `this`-relative arithmetic | 0 / 2 | D | pointer arithmetic on `this` | [owner-pointer-audit](../reconstruction/owner-pointer-audit.md) |
| [ ] | Manual varargs | 4 / 13 | D | `va_start` users and address-of-argument walks | [varargs](../cleanup/varargs.md) |
| [ ] | Dead declarations | 76 / 82 | D | functions declared in a header and spelled nowhere else | [naming-ownership](../cleanup/naming-ownership.md) |

<!-- reconstruction-debt:end -->

## Completed reviews

- [x] Artificial address arithmetic:
  [audit and retained arithmetic](../reconstruction/address-arithmetic-audit.md).
- [x] Owner recovery from member pointers:
  [owner-pointer audit](../reconstruction/owner-pointer-audit.md).
- [x] Out-of-object pointers:
  [repairs and allocation proofs](../reconstruction/pointer-boundary-repairs.md).
- [x] Preprocessor cleanup and shared-code macro search:
  [audit and retained macro](../reconstruction/preprocessor-audit.md).

Earlier recorded checkpoints of the open categories (casts, unions, gotos,
inlining pragmas) are in the
[union and pragma audit](../reconstruction/union-pragma-audit.md) and the
[goto audit](../reconstruction/goto-audit.md); the live counts are the
checklist's.
