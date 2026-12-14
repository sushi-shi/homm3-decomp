# Heroes of Might and Magic III — random map generator in Rust

A native Rust port of the game's random map generator, with the changes Horn
of the Abyss made to it. It reads a Complete installation's `Data` directory
and writes `.h3m` maps for Restoration of Erathia, Armageddon's Blade and
Shadow of Death. Generation and replay run without the game, Wine or VC6.

The behavior reference is the C++ generator recovered on
[`decomp-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0#branches);
the retail executable is authoritative for retail behavior. The known
whole-map output and RNG differences are resolved; full corpus parity and
in-game playability are not yet established.

## Branches

```text
decomp-complete-4.0 -----------------> decomp-loki-1.0
    |
    +-----------------------+-----------------------+
    |                       |                       |
    v                       v                       v
decomp-sod-chs-3.1      source-complete-4.0     rust-hota-rmg
                                                (you are here)
```

- [`decomp-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0#branches) — Complete 4.0 `HEROES3.EXE` (Sep 2000), VC6 SP3
- [`decomp-loki-1.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-loki-1.0#branches) — Loki Linux 1.0 map editor `h3maped`, GCC 2.95.2
- [`decomp-sod-chs-3.1`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1#branches) — Simplified Chinese Shadow of Death 3.1 `Heroes3.exe` (July 2000), VC6 `/Od /ZI`, targeting every function and the full incrementally linked executable
- [`source-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0#branches) — the same Complete 4.0 sources (game, map editor, campaign editor) as ordinary C++, generated from `decomp-complete-4.0` by `homm3 clean`
- [`rust-hota-rmg`](https://github.com/sushi-shi/homm3-decomp/tree/rust-hota-rmg#branches) — the random map generator ported to Rust, with HotA's generator changes

## Build

```sh
nix develop
cargo build --manifest-path tools/Cargo.toml -p homm3-rmg-cli --locked
```

The generator's tables are not copied by hand: at build time `homm3-rmg-data`
extracts them from the recovered C++ definitions in this tree (`src/rmg.cpp`,
`src/rmg_terrain.cpp`, `src/game.cpp` and the headers under `include/`) with
Python and Clang, and a host C++ compiler evaluates the initializers.
`HOMM3_PYTHON` selects the Python that has the Clang bindings.

## Generate a map

```sh
homm3-rmg generate --data /games/HoMM3/Data --output /tmp/example.h3m \
  --mode hotfix --seed 42 --size 72 --levels 2 --format sod \
  --humans 2 --human-seats 0 --water normal
```

Each run also writes a `.rmg-replay` report that `homm3-rmg replay` repeats
exactly. Options, modes and the replay format are described in the
[CLI guide](tools/homm3-rmg-cli/README.md).

## Documentation

- [Architecture and compatibility](docs/reconstruction/rust-rmg.md)
- [HotA integration](docs/reconstruction/rust-rmg-hota.md)
- [Complete hotfix coverage](docs/reconstruction/rust-rmg-hotfix-coverage.md)
- [Reference corpus](docs/tooling/rmg-reference-corpus.md)
- [The Rust workspace and its crates](tools/README.md)

## License

[CC0 1.0](LICENSE) for the project's own code and documentation. Game binaries,
assets and compilers are not included.
