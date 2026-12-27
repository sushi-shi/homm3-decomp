# Documentation

Start with [Getting started](../README.md#getting-started) and
[Working on a function](../README.md#working-on-a-function). The
[match scores](scores.md) are on a page of their own.

## Matching

- [Source ownership](matching/source-ownership.md) and [source facts](matching/source-facts.md)
- [Dreamcast line tables](matching/dc-line-tables.md)
- [Project-inferred helper audit](matching/inferred-helpers.md)
- [Classic Mac second target and labeling](matching/mac-second-target-plan.md)
- [Naming conventions](matching/naming.md)
- [Source hypothesis runner](matching/source-hypotheses.md)
- [VC6 compiler reference](vc6/README.md)

## Formats and oracles

- [Codec module](formats/codec-module.md), [LOD and DEF](formats/lod-def-formats.md), [format matrix](formats/resource-format-matrix.md), [events, quests and texts of maps](formats/map-texts.md), [the texts of Complete's maps](../maps/README.md)
- [RMG oracle](oracles/rmg.md) and [Victor oracle](oracles/victor.md)

## Reconstruction

- [Engine limits and type propagation](engine-limits.md) with `homm3 type-flow`
- [Source cleanup review](cleanup/README.md) with H1/H2 precedent, review tools, evidence and retained cases
- [Field layout evidence](reconstruction/field-layouts.md)
- [Game source models](reconstruction/game-source-models.md), [RMG source models](reconstruction/rmg-source-models.md), [historical match recovery](reconstruction/historical-matches.md)
- [Address arithmetic](reconstruction/address-arithmetic-audit.md), [owner pointers](reconstruction/owner-pointer-audit.md), [pointer boundaries](reconstruction/pointer-boundary-repairs.md)
- [Gotos](reconstruction/goto-audit.md), [unions and pragmas](reconstruction/union-pragma-audit.md), [preprocessor](reconstruction/preprocessor-audit.md)

## Tooling and reference

- [C and C++ readability checks](tooling/lint.md) with `homm3 lint`
- [Landing lane commits](tooling/land.md): `homm3 land`, the FIFO landing lock and the gate cycle it runs
- [Branch roles and publication order](tooling/ripple.md) for the exact reconstruction, generated source, compatible engine and New World
- [Clean source tree](tooling/clean-source.md): `homm3 clean`, the generated tree without decomp machinery, its VC6 verification and the local generated-branch flow
- [Data flow](tooling/data-flow.md), [telemetry](tooling/telemetry.md), [performance measurement](tooling/performance.md), [compiler warnings](tooling/compiler-warnings.md)
- [Retail data coverage and linking](tooling/data-coverage.md)
- [Images](tooling/images.md): the GOG map editor `h3maped` beside the game, `homm3 --image`, its census and placements
- [RMG rainbow tables](tooling/rmg-rainbow-tables.md): precomputed native RMG results for Rust checks without Wine
- [Mac tooling implementation report and current phase](tooling/mac-matching-report.md)
- [Mac matching tooling rollout and worker readiness](tooling/mac-matching-roadmap.md)
- [Bugs of the original that are still unfixed](../scripts/homm3/clean/project/docs/unfixed-bugs.md)
- [Dead code and hidden functions](research/dead-code.md), and [unused and unfinished mechanics](research/unused-mechanics.md) that hint at dropped plans
- [Executable libraries](reference/executable-libraries.md)
- [What Heroes III took from Heroes II](reference/heroes2-ancestry.md), with every shared function, class and table
- [Visual C++ 6 workspace and project files](reference/vc6-projects.md) (reconstructed), and [upgrading them](reference/vc6-projects.md#upgrading-to-a-current-visual-studio), or any `.dsw`/`.dsp`, to a `.sln` with `.vcxproj` files: `homm3 projects upgrade`, the stand-alone `dsp2vcxproj.py`
- [RMG undefined behavior](reference/rmg-undefined-behavior.md) and [Voronoi provenance](reference/rmg-voronoi-provenance.md)
- [RMG terrain and line shapes](reference/rmg-terrain-shapes.md)

## Outstanding work

- [Reconstruction debt](todos/reconstruction_debt.md)
- [Unresolved fields](todos/unresolved-data-fields.md) and [data matching](todos/data-matching.md)
- [Import table post-link edits](todos/import-table-post-link-edits.md)
- [Save-game oracle](todos/save-game-oracle.md)
- [Tooling](todos/tooling.md)
- [VC6 out-of-line helpers](todos/vc6-budget-free-out-of-line-functions.md)
- [VC6 name-keyed compiler state](todos/vc6-name-keyed-state.md)
