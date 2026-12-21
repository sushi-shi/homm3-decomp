# New World

Use `new-world` for large refactors and cross-platform support. Preserve
the original gameplay. Check the behavior that a change could affect.
For example, keep the order of random draws when reorganizing combat
code and preserve the on-disk field widths when porting save readers.

- Build the affected programs using [README.md](README.md) and check
  the changed behavior. Publication builds the game and both editors
  with VC6. Run `nix run .#cxx17 -- all` for Clang and the compile-time
  [game](tests/engine_types.cpp) and [editor](tests/editor_types.cpp) checks.
  When `tools/Cargo.toml` is present, it also runs the Rust workspace tests.
- Preserve the defaults of [optional fixes](docs/optional-fixes.md).
  If a refactor touches one, check the affected behavior in both modes.
- A small refactor that keeps Complete behavior belongs upstream on
  `engine-complete-4.0`. A reconstruction error belongs on
  `decomp-complete-4.0`. Keep `source-complete-4.0` as the generated
  reference for the original game.
- Merge `engine-complete-4.0` into this branch with
  [`homm3 ripple merge new-world`](https://github.com/sushi-shi/homm3-decomp/blob/decomp-complete-4.0/docs/tooling/ripple.md#merge)
  from a matching checkout. Adapt upstream fixes to the refactored code.
  Never regenerate this branch.
