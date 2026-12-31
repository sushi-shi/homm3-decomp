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
  [dialog library](docs/dialogs.md). Keep the names
  of files, classes and functions, so that fixes of the engine branch, which
  builds the original editors, still fit. Do not bring back MFC or a build
  with VC6: all sources are C++17 for Clang.
- Keep [optional fixes](docs/optional-fixes.md) together under
  `HOMM3_FIX_BUGS`, which defaults to off. Check both settings if a refactor
  touches such a path.
- The [ERA and WoG rules](era/README.md) are Luau scripts in `era/rules` and
  the engine's side of them in `src/Game/era*.cpp`. They run only with a
  profile (an `era.cfg` in the player's folder, which the
  [ERA launcher](era/launcher/PLAYING.md) writes). Without one the game plays
  by Complete's rules: put what the rules change behind the `Era::` checks,
  with no other random draw, saved field or message on the way without them.
  Check both ways.
  `nix build .#era-pack` checks the scripts. Build the game and the pack
  together when the interface between them ([era/schema.py](era/schema.py))
  changes.
- The HD mod's features need its folder `_HD3_Data` in the installed game or
  in the player's. Check a change with and without the folder, and with
  and without rules. There is one screen (`gScreen`), of any size and with 16
  or 32 bits a pixel. Where both sides change the same thing, HD's version
  stays, and the rules get what they need inside it
  ([both together](docs/era-and-hd.md)).
- A small refactor that keeps Complete behavior belongs upstream on
  `engine-complete-4.0`. A reconstruction error belongs on
  `decomp-complete-4.0`. Keep `source-complete-4.0` as the generated
  reference for the original game.
- Merge `engine-complete-4.0` into this branch with
  [`homm3 ripple merge new-world`](https://github.com/sushi-shi/homm3-decomp/blob/decomp-complete-4.0/docs/tooling/ripple.md#merge)
  from a checkout of `decomp-complete-4.0`. This branch keeps its own
  `README.md` and `AGENTS.md`. Adapt upstream fixes to the refactored code.
  Never regenerate this branch.
