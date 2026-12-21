# Complete 4.0 engine

This is the hand-edited `engine-complete-4.0` branch. Keep changes small
and reviewable. The default game and both editors should behave like the
English Complete 4.0 release. Machine code may change.

## Compatibility

- Prefer clearer control flow, safer interfaces and incremental C++17
  migration. The current build still uses Visual C++ 6.0.
- Preserve file layouts, numeric IDs, save and campaign state, network
  messages and random number consumption. For example, an early return
  that skips a random draw can change every later battle roll.
- Keep documented bugs in the default build. For a small optional fix, use
  a dedicated compile-time switch that defaults to the original path.
  Explain the triggering input and check the result with the switch both
  off and on. Changes to the default rules belong on `new-world`.
- Build the affected programs with the commands in [README.md](README.md).
  Exercise the changed behavior against the reference where possible.
  The publication build compiles all three programs. It does not test
  behavioral compatibility by itself.

## Where changes go

Base compatible engine PRs on `engine-complete-4.0`. Correct a mistake in
the reconstruction on `decomp-complete-4.0` first. The generated
`source-complete-4.0` is the byte-exact reference.

The [publication commands](https://github.com/sushi-shi/homm3-decomp/blob/decomp-complete-4.0/docs/tooling/ripple.md)
run from a matching checkout. Merge source into engine and engine into
`new-world`. Adapt incoming fixes to the hand-edited code. Never regenerate
this branch.
