# New World

Use `new-world` for large refactors and cross-platform support. Preserve
the original gameplay. Check the behavior that a change could affect.
For example, keep the order of random draws when reorganizing combat
code and preserve the on-disk field widths when porting save readers.

- The game is one program for Windows, Linux, the Mac and the browser, over
  SDL3 and FFmpeg ([docs/porting.md](docs/porting.md)). Keep it one flow:
  what a system does in its own way goes into its folder of `src/Platform`
  behind `System.h`, and no other file asks which system it runs on. Do not
  bring back a second implementation of the platform layer, a 32-bit build
  (the browser's wasm32 is the only one) or code that only Windows needs.
- Build the affected programs using [README.md](README.md) and check
  the changed behavior. A change to the game needs `nix run .#linux` with
  `HOMM3_DATA` set, and `nix build .#windows`. Publication runs
  `nix run . -- all`: the Windows game and both editors.
- The two editors are MFC programs for Windows. VC6 builds them
  (`nix run .#vc6`), and `nix run .#cxx17` builds them with Clang and runs
  the compile-time [editor](tests/editor_types.cpp) checks; the game's own
  build compiles the [game's](tests/engine_types.cpp). They share the game's sources,
  so shared sources stay compilable by VC6.
  GitHub also builds them with [Visual Studio](docs/visual-studio.md).
  When `tools/Cargo.toml` is present, publication also runs the Rust
  workspace tests.
- Keep [optional fixes](docs/optional-fixes.md) together under
  `HOMM3_FIX_BUGS`, which defaults to off. Check both settings if a refactor
  touches such a path.
- A small refactor that keeps Complete behavior belongs upstream on
  `engine-complete-4.0`. A reconstruction error belongs on
  `decomp-complete-4.0`. Keep `source-complete-4.0` as the generated
  reference for the original game.
- Merge `engine-complete-4.0` into this branch with
  [`homm3 ripple merge new-world`](https://github.com/sushi-shi/homm3-decomp/blob/decomp-complete-4.0/docs/tooling/ripple.md#merge)
  from a matching checkout. Adapt upstream fixes to the refactored code.
  Never regenerate this branch.
