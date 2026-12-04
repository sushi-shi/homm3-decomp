# Configuration

- [`project.toml`](project.toml): pinned executable inputs, toolchain and build settings.
- [`units.toml`](units.toml): source units, modules and compiler profiles.
- [`vc6-projects.toml`](vc6-projects.toml): the workspace and project names of the reconstructed Visual C++ 6 project files (`homm3 projects`); everything else in them is read from the build.
- [`match_baseline.tsv`](match_baseline.tsv): generated per-function CUR/MAX/HIST ledger.
- [`retail/data-extents.tsv`](retail/data-extents.tsv): reviewed retail data extents and boundary evidence; source annotations continue to own names.

| Directory | Contents |
| --- | --- |
| [`retail/`](retail/) | Reviewed function boundaries, vtables, funclets, initialization thunks, relocations, runtime and zlib identities, and anonymous-namespace paths. |
| [`mac/`](mac/) | Mac PEF function spans and library labels, reviewed data bindings, CodeWarrior settings and the separate Mac CUR/MAX/HIST ledger. |
| [`source/`](source/) | Exact Dreamcast/Windows source exclusions, Dreamcast audit suppressions and accepted address-claim exceptions. |
| [`cleanliness/`](cleanliness/) | Source-cleanliness baseline. |
| [`matching/`](matching/) | Reviewed banked-match withdrawals and parked matching candidates. |
| [`reviews/`](reviews/) | The enum-reuse ledger: one reviewed decision per enum declaration, checked by `homm3 enums`. |

For source review, start with [`source/dc_only.tsv`](source/dc_only.tsv) and
[`source/win_only.tsv`](source/win_only.tsv). Compiler/library entries and whole
Windows-only modules remain in their separate companion tables.

Table headers describe ownership and update rules. Retail inventories are
reviewed inputs; generated analysis and scratch output belong in `build/`.

[`mac/units.toml`](mac/units.toml) holds the CodeWarrior flags for the full-TU
Mac objects, any per-unit override and whole-unit dispositions with one-line
evidence, keyed by `units.toml` unit names.

`mac/data/<TU>.toml` lets workers extend source-owned external storage
bindings and compiler literal pools independently. Identical shared
references coalesce; conflicting identities or spans fail. Literal `units`
scopes distinguish equal payloads in different linked pools.

Mac function addresses live in source, beside the Windows claim:
`VA(0x004d8720, 0x568) MAC_ADDRESS(0x0f3fe4, 0x568)`, or on its own line above
a definition with no Windows VA. Offsets are relative to the PEF code section;
the macro claims functions only. Mirroring `retail/`, [`mac/functions.tsv`](mac/functions.tsv)
holds every verified code span, [`mac/runtime-map.tsv`](mac/runtime-map.tsv)
and [`mac/runtime-aliases.tsv`](mac/runtime-aliases.tsv) label library code
with provenance, [`mac/glue-map.tsv`](mac/glue-map.tsv) and
[`mac/zlib-map.tsv`](mac/zlib-map.tsv) label import glue and vendored zlib,
[`mac/code-regions.tsv`](mac/code-regions.tsv) holds reviewed non-function
code-section regions,
and [`mac/dispositions.tsv`](mac/dispositions.tsv) records evidenced reasons a
source function has no Mac body. Every source claim and runtime label must be
one `functions.tsv` row. `homm3 mac parity` validates them and reports every
source function as located, unlocated or disposed (`build/gen/mac/parity.tsv`).
`homm3 mac inventory` accounts for every code-section byte and admits proven
function spans; `homm3 mac emitted` joins full-TU objects to source.

`homm3 mac build` scores every claim with a Windows VA whose body its unit's
full-TU object emits (`build/mac/obj/<unit>.o`), keyed by that VA in
[`mac/match_baseline.tsv`](mac/match_baseline.tsv).

[`source/header-fragments.toml`](source/header-fragments.toml) records ordinary
shared headers that still need include-site ownership.
