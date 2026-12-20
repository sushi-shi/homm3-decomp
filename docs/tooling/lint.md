# C and C++ readability checks

Run `homm3 lint` on a checkout to find code worth a second read. No game
binary, compiler or name database is needed. A path can be a file or a
directory, relative to the repository root.

```sh
homm3 --image game lint
homm3 lint src/Game/ai.cpp
homm3 lint src/Game src/Editor/rmg.cpp --only long-condition --limit 20
homm3 lint --only literal-clamp --json
homm3 lint --changed-lines origin/decomp-complete-4.0 --check
homm3 lint --max-terms 3 --max-tokens 36 --max-depth 5 --check src/Game/philai.cpp
```

With no paths the command reads the same reconstructed sources as
[`homm3 constants`](../cleanup/enums-constants.md#bare-literals-lane-c-2026-12-04).
This includes both editors and the reconstructed Victor library. Overlapping
paths are scanned once. Diagnostics give the file, line, column, rule and
source excerpt. `--only` is repeatable. `--limit` affects the displayed
warnings only. The counts in the text and JSON summaries cover every
selected file and rule.

To scan a single program, put `--image game`, `--image h3maped` or
`--image h3ccmped` before `lint`. This uses the same unit manifests
and quoted includes as `homm3 enums`. For example, the game scan
includes the map generator under `src/Editor` and skips the editor
applications and vendor code. An explicit path narrows that selection.

By default, warnings are advisory. `--check` returns 1 for any selected
warning and 0 for none. Invalid arguments, including paths that match no
reconstructed source, return 2. These checks do not run in the matching gate.

For a patch, `--changed-lines REF` compares the working tree with a Git
commit. It includes staged edits, unstaged edits and new source files
that Git sees. A warning appears when an added or edited line touches the test,
the check through its assignment, the control header through its opening
brace, or the span between nested question marks. This includes edits to
continuation lines. Git supplies the line ranges. The scanner still reads
each affected file in full to measure nesting, so the condition and skip
counts cover those files. Deletions alone have no new lines to report.

## What triggers a warning

| Rule | Measurement |
| --- | --- |
| `long-condition` | Over 40 C++ tokens **or** over four logical terms in an `if`, `while`, `switch` or the test part of a `for`. The control keyword and outer parentheses do not count. Each `&&` or `\|\|` adds one term, including inside calls. |
| `deep-nesting` | First braced control block deeper than six levels. Loops, conditionals and switches count. Function bodies, initializer lists and plain scopes do not. |
| `nested-ternary` | Another `?:` inside either arm of a conditional expression. Separate function arguments can each have a choice. |
| `literal-clamp` | A simple comparison followed immediately by assignment to the same target, using the same numeric bound or the adjacent integer for an inclusive test. Bounds of 0, 1 and -1 are ignored. |

The initial limits focus review on unusually long tests. On Complete at
`cec5ac807`, 142 of the 20,410 measured engine conditions exceeded at
least one of those limits. Adjust either limit independently. Splitting
an expression across lines or padding it with comments leaves the counts
unchanged.

The scanner reads tokens as written. It skips comments and preprocessor
directives, counts a string or character literal as one token and does
not expand macros. It reads both arms of source conditionals separately
when they contain complete statements. Tests cut by directives are
reported in the skipped count. Separate counts avoid treating a partial
read as a pass. The scanner cannot resolve types, decide whether two
calls have the same effect or infer a rule from every use of a number.

## Reviewing a finding

```cpp
if (times_castable >= 14)
    times_castable = 13;
```

Here the number of rows and the last usable index belong to one table.
Derive the row count from the initializer, name the final row and look for
other readers of the same table. This check also sees rules with no named
counterpart and ignores the earlier keep decisions in
`config/reviews/literals.tsv`. The constant index and `homm3 enums --resolve`
can help identify names to reuse.

Sometimes the number is the clearest way to express the rule. For
example, a defense calculation that floors the damage multiplier at
`0.3` can use a short comment explaining the 70% reduction cap.
An accurate diagram or surrounding code may already explain it. The
checker leaves these judgments to the reader and still reports the
measurement when a comment is present.

For a long condition, first identify which calls must stay behind a guard.
A short explanation of the decision or a diagram may be clearer than
introducing a new variable. Keep an explicit list when that is how a reader
can best verify membership. Confirm source changes with the affected VC6
units and check the link before claiming executable identity.
