# Complete 4.0 engine

This is the hand-edited `engine-complete-4.0` branch. Keep changes small
and reviewable. The default game and both editors should behave like the
English Complete 4.0 release. Machine code may change.

## Compatibility

- Prefer clearer control flow, safer interfaces and incremental C++17
  migration. Keep the Win32 C++17 and Visual C++ 6.0 builds working.
  Use the shared subset of the original STL and MFC where both require it.
  Update the [game](tests/engine_types.cpp) and [editor](tests/editor_types.cpp)
  compile-time checks when changing packed layouts or strongly typed interfaces.
- Preserve file layouts, numeric IDs, save and campaign state, network
  messages and random number consumption. For example, an early return
  that skips a random draw can change every later battle roll.
- Keep documented bugs in the default build. For a small optional fix, use
  a dedicated compile-time switch that defaults to the original path.
  Explain the triggering input and check the result with the switch both
  off and on. Preserve original gameplay on both engine branches.
- Build the affected programs with the commands in [README.md](README.md).
  Exercise the changed behavior against the reference where possible.
  The publication build compiles all three programs with VC6. Use
  `nix run .#cxx17 -- all` for the other compiler and the type checks.

## Where changes go

Base compatible engine PRs on `engine-complete-4.0`. Correct a mistake in
the reconstruction on `decomp-complete-4.0` first. The generated
`source-complete-4.0` is the byte-exact reference.

The [publication commands](https://github.com/sushi-shi/homm3-decomp/blob/decomp-complete-4.0/docs/tooling/ripple.md)
run from a matching checkout. Merge source into engine and engine into
`new-world`. Adapt incoming fixes to the hand-edited code. Never regenerate
this branch.
