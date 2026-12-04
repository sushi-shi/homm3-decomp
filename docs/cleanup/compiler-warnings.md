# Compiler-warning triage

Clang diagnoses source a reconstruction tends to produce: reads of locals
that may be uninitialized, unsequenced modifications, and conversions that
change width or sign. Each diagnostic in those classes gets a verdict: a
real defect of the reconstruction (fix it without moving any MAX), retail
behavior the original had (keep it, say why), or a false positive.

The classes, by Clang option:

| Class | Options |
| --- | --- |
| uninitialized | `-Wuninitialized`, `-Wsometimes-uninitialized`, `-Wconditional-uninitialized` |
| sequencing | `-Wunsequenced` |
| width | `-Wimplicit-int-conversion`, `-Wshorten-64-to-32`, `-Wconstant-conversion` |
| sign | `-Wsign-compare` |

`-Wsign-conversion` (about 2,600 project diagnostics) is outside the
checklist: it fires on most mixed signed/unsigned arithmetic VC6-era code
writes.

## Snapshot and verdicts

`config/reviews/compiler-warnings.tsv` is the triaged snapshot: one row per
project diagnostic of those classes (class, code, path, line, message,
source line, verdict). An empty verdict is open. Refresh it after a full run
of each image ([compiler warnings](../tooling/compiler-warnings.md)):

```sh
homm3 warnings --compiler clang
homm3 --image h3maped warnings --compiler clang
homm3 --image h3ccmped warnings --compiler clang
homm3 debt --refresh-warnings build/compiler-warnings/<game run> \
    build/h3maped/compiler-warnings/<run> build/h3ccmped/compiler-warnings/<run>
```

The refresh keeps a verdict whose path, option, message and source line are
unchanged. `homm3 debt` (row `warnings`) counts rows without one.

Until 2026-12-04 every editor unit failed in Clang (`afxwin.h` not found:
the staged MFC headers are upper case); the audit now reads the lowercase
mirror the editor database uses. The 2026-12-04 snapshot (1,075 rows: 545
width, 492 sign, 38 uninitialized, no sequencing) covers all three images,
but 29 game units and two map-editor units (`rmg`, `rmg_terrain`) stop with
Clang errors: VC6's for-loop scope (`use of undeclared identifier 'zone'`),
the Bink header's inline assembly and ambiguous `min` overloads. Their
diagnostics before the first error are counted; the rest of those units is
not covered. Owner: lane D.
