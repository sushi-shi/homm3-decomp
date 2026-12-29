# ERA for Complete 4.0

This single-player variant merges `engine-complete-4.0`. Keep ERA rules,
the typed game interface, launcher and related tests on the ERA branch.
Preserve the original engine behavior when the corresponding mod is off.

## ERA checks

Use the [mod guide](era/README.md#verification-without-the-game-ui) to
check the affected rules in the compiled Luau runtime and their game
entry points in `EraIntegration`. When the schema changes, rebuild the
game, runtime and script pack together. Keep the player's game data and
saves separate from test installations.

## Shared engine compatibility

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
run from a checkout of `decomp-complete-4.0`. Upstream merges source into engine and
engine into `new-world`. Merge the published engine into ERA separately
and preserve the ERA integrations when resolving conflicts. Never
regenerate this branch.
