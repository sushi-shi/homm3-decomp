# New World

Base new features, platform work, experiments and intentional changes to
the game on `new-world`. Changes can depart from Complete 4.0 behavior and
file formats. Explain player-visible effects and any impact on existing
maps, saves or network peers in the change that introduces them.

- Build the affected programs using [README.md](README.md) and check
  the changed behavior. Publication builds the game and both editors.
  When `tools/Cargo.toml` is present, it also runs the Rust workspace tests.
- A small refactor that keeps Complete behavior belongs upstream on
  `engine-complete-4.0`. A reconstruction error belongs on
  `decomp-complete-4.0`. Keep `source-complete-4.0` as the generated
  reference for the original game.
- Merge `engine-complete-4.0` into this branch with
  [`homm3 ripple merge new-world`](https://github.com/sushi-shi/homm3-decomp/blob/decomp-complete-4.0/docs/tooling/ripple.md#merge)
  from a matching checkout. Preserve deliberate New World changes while
  adapting upstream fixes. Never regenerate this branch.
