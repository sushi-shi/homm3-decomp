# Complete 4.0 engine

This is the hand-edited `engine-complete-4.0` branch. Keep changes small
and reviewable. The default game and both editors should behave like the
English Complete 4.0 release. Machine code may change.

## Compatibility

- Prefer clearer control flow, safer interfaces and incremental C++17
  migration. Keep the Visual C++ 6.0, Clang C++17 and
  [Visual Studio](docs/visual-studio.md) builds working.
  Use the shared subset of the original STL and MFC where both require it.
  Update the [game](tests/engine_types.cpp) and [editor](tests/editor_types.cpp)
  compile-time checks when changing packed layouts or strongly typed interfaces.
- Preserve file layouts, numeric IDs, save and campaign state, network
  messages and random number consumption. For example, an early return
  that skips a random draw can change every later battle roll.
- Keep documented bugs in the default build. Use `#if HOMM3_FIX_BUGS`
  for all optional fixes. Document each trigger in [Optional fixes](docs/optional-fixes.md)
  and check both settings. The physical CD check has its own switch,
  `HOMM3_CHECK_GAME_DISC`. Both switches default to off.
- Build the affected programs with the commands in [README.md](README.md).
  Exercise the changed behavior against the reference where possible.
  The publication build compiles all three programs with VC6. Use
  `nix run .#cxx17 -- all` for the other compiler and the type checks.

## Where changes go

Base compatible engine PRs on `engine-complete-4.0`
(`gh pr create --base engine-complete-4.0`), and clone it by name
(`git clone --branch engine-complete-4.0`). GitHub's default branch is the
generated `source-complete-4.0`, which is the byte-exact reference. `Fixes #N`
closes no issue from here: close it by hand when the change is merged. Correct
a mistake in the reconstruction on `decomp-complete-4.0` first. Large refactors
and work on the platforms go to `new-world`.

The [publication commands](https://github.com/sushi-shi/homm3-decomp/blob/decomp-complete-4.0/docs/tooling/ripple.md)
run from a checkout of `decomp-complete-4.0`. They merge source into engine and
engine into `new-world`. Each branch keeps its own `README.md` and `AGENTS.md`.
Adapt incoming fixes to the hand-edited code. Never regenerate this branch.
