# New World

Use `new-world` for large refactors and cross-platform support. Preserve
the original gameplay. Check the behavior that a change could affect.
For example, keep the order of random draws when reorganizing combat
code and preserve the on-disk field widths when porting save readers.

GitHub's default branch is the generated `source-complete-4.0`, so name this
one in a clone (`git clone --branch new-world`) and in a pull request
(`gh pr create --base new-world`). `Fixes #N` closes no issue from here: close
it by hand when the change is merged.

- The game is one program for Windows, Linux, the Mac and the browser, over
  SDL3 and FFmpeg ([docs/porting.md](docs/porting.md)). Keep it one flow:
  what a system does in its own way goes into its folder of `src/Platform`
  behind `System.h`, and no other file asks which system it runs on. Do not
  bring back a second implementation of the platform layer, a 32-bit build
  (the browser's wasm32 is the only one) or code that only Windows needs.
- Build the affected programs using [README.md](README.md) and check
  the changed behavior. A change to the game needs `nix run .#linux` with
  `HOMM3_DATA` set, and `nix build .#windows`. Publication runs
  `nix run . -- all` for the game and its two editors on Linux and Windows,
  and `nix flake check` for the tests that need no game data.
  When `tools/Cargo.toml` is present, publication also runs the Rust
  workspace tests.
- The map editor (`src/Editor`) and the campaign editor (`src/CampaignEditor`)
  need neither MFC nor Windows, and share one
  [dialog library](docs/dialogs.md). Some dialogs of the map editor are still
  the original's sources, which nothing compiles. Keep the names
  of files, classes and functions, so that fixes of the engine branch, which
  builds the original editors, still fit. Do not bring back MFC or a build
  with VC6: all sources are C++17 for Clang.
- Keep [optional fixes](docs/optional-fixes.md) together under
  `HOMM3_FIX_BUGS`, which defaults to off. Check both settings if a refactor
  touches such a path.
- A small refactor that keeps Complete behavior belongs upstream on
  `engine-complete-4.0`. A reconstruction error belongs on
  `decomp-complete-4.0`. Keep `source-complete-4.0` as the generated
  reference for the original game.
- Merge `engine-complete-4.0` into this branch with
  [`homm3 ripple merge new-world`](https://github.com/sushi-shi/homm3-decomp/blob/decomp-complete-4.0/docs/tooling/ripple.md#merge)
  from a checkout of `decomp-complete-4.0`. This branch keeps its own
  `README.md` and `AGENTS.md`. Adapt upstream fixes to the refactored code.
  Never regenerate this branch.
