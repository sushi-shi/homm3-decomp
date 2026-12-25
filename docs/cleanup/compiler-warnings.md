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
unchanged. `homm3 debt` (row `warnings`) counts rows without one. Clang prints
no uninitialized-read diagnostic for a unit that stops at an error, so the
refresh names such units in the file's head and `homm3 debt` counts them.

The 2026-12-25 snapshot has 1,051 rows (506 width, 460 sign, 85
uninitialized, no sequencing) from all three images, each with a verdict. No
row is a mistake of the reconstruction. Seven problems are the original's own
and carry a `Retail bug:` comment in the source.

Eight Victor units are still read only up to an error: `colproc`,
`prtimage`, `resize`, `savejpg`, `savepcx`, `savetif`, `victor_colorreduce`
and `victor_mediancut`. Their inline assembly jumps to C labels, which Clang
does not accept. They were read once by hand with the assembly blanked out.
The further reads that shows are not mistakes: the assembly stores the value,
or the code before the read does.

In the 2026-12-04 snapshot 31 units had stopped early, 29 of them in the
game, and the debt row did not show it. Reading them to the end uncovered 11
more reads of possibly uninitialized locals in the game, none of them a
mistake. Owner: lane D.
