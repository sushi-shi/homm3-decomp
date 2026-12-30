# Rust workspace

This workspace holds the native random map generator and the small, safe format
readers it uses: `no_std` codec crates at the bottom, and `std` generation and
command-line crates at the edge.

| Crate | Runtime boundary | Purpose |
| --- | --- | --- |
| `homm3-lod` | `no_std`, no allocation, no dependencies | Validate a LOD directory and borrow stored/zlib member bytes |
| `homm3-resource` | `no_std`, no allocation, no dependencies | Parse PCX/PAL/FNT/MSK/TXT payloads and IFF/XMIDI envelopes |
| `homm3-map` | `no_std`, no allocation, no dependencies | Parse complete H3M/TUT streams and H3C campaign descriptors/maps; the CLI tests read generated maps back with it |
| `homm3-rmg-data` | generated plain data | Bind existing C++ RMG domains without duplicating numeric definitions |
| `homm3-rmg` | `std`, owned reusable storage | Native random-map generation; see [architecture and compatibility](https://github.com/sushi-shi/homm3-decomp/blob/decomp-complete-4.0/docs/reconstruction/rust-rmg.md) on the decomp branch |
| `homm3-rmg-cli` | `std` | Installation loading, the `homm3-rmg` binary and the `corpus_replay` example; see [the CLI guide](homm3-rmg-cli/README.md) |

The libraries contain no `unsafe` code. The format codecs remain independent
of the bindgen-derived generation definitions. Callers own all input and output
buffers, and the readers return structured errors for every bad extent, offset
and size they recognize. They model the retail loaders without calling the
game's C++ parsers or sharing their pointer arithmetic.

## Build and test

`homm3-rmg-data` extracts its tables from the C++ sources in `src/` at build
time. Run these commands from the repository root in `nix develop`. The shell
supplies Rust, Clang's Python bindings and the C++17 headers used by the game.

```sh
cargo build --manifest-path tools/Cargo.toml -p homm3-rmg-cli --locked
cargo test --manifest-path tools/Cargo.toml --workspace --all-targets --locked
cargo clippy --manifest-path tools/Cargo.toml --workspace --all-targets --locked -- -D warnings
cargo fmt --manifest-path tools/Cargo.toml --all -- --check
```

Tests that need a game installation or native checkpoints read their paths
from environment variables (`HOMM3_RMG_DATA`, `HOMM3_RMG_ORACLE` and others).
Without them they are ignored or skip; `-- --ignored` runs the ignored ones
once the variables are set. The extraction's own Python contracts run with
`"$HOMM3_PYTHON" -B -m unittest discover -s tools/homm3-rmg-data -p 'test_*.py'`.
