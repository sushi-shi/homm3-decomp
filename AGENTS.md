# Rust random map generator guide

This branch holds the Rust port of the Heroes III random map generator with
HotA's generator changes. The recovered C++ generator on `decomp-complete-4.0`
is its behavior reference; the retail executable is authoritative for retail
behavior. C++ matching, VC6 builds and native oracle captures happen there,
not here.

## Tree

- `tools/` is the Cargo workspace: `homm3-rmg` (the generator),
  `homm3-rmg-cli` (installation loading, the `homm3-rmg` binary and the
  `corpus_replay` example), `homm3-rmg-data` (source-derived tables) and the
  readers they use, `homm3-lod`, `homm3-resource` and `homm3-map`.
- `src/`, `include/` and `vendor/*/include/` are the C++ translation units and
  headers that `homm3-rmg-data` parses at build time, copied from
  `decomp-complete-4.0`. `config/units.toml` gives their compiler profiles.
  C++ changes belong on that branch first.
- `scripts/homm3/` holds only the Python modules the extraction imports and
  the reference-corpus checker (`python -m homm3.rmg.corpus`).

## Build and check

Enter `nix develop`. The extraction also needs the VC6 SP3 headers (see
README.md). Then, from the repository root:

```sh
cargo build --manifest-path tools/Cargo.toml -p homm3-rmg-cli --locked
cargo test --manifest-path tools/Cargo.toml --workspace --all-targets --locked
cargo clippy --manifest-path tools/Cargo.toml --workspace --all-targets --locked -- -D warnings
cargo fmt --manifest-path tools/Cargo.toml --all -- --check
```

Keep `Cargo.lock` usable with the workspace's declared Rust 1.82.

## Rust code

These rules apply to every change in `tools/` (the Rust crates, the random
map generator among them):

- **State transitions over stored boolean flags.** A value's phase is its
  type or an enum variant, and a step consumes one state and returns the next.
  Do not keep `bool` fields (`placed`, `connected`, `done`) that must agree
  with other fields or with the order of calls.
- **Parse, don't validate.** Turn raw input (map and template bytes, packs,
  command-line requests) into types that carry the guarantee once, at the
  boundary. Inner code takes those types and does not check again or return
  errors for cases the parsed type already excludes.
- **Make illegal states unrepresentable.** Use enums with data instead of
  combinations of `Option`s and flags, newtypes for identifiers, coordinates
  and indices with checked constructors, and fixed-size or non-empty types
  where the shape is fixed.
- **Draw the geometry.** Code that works on something visual (zones, borders,
  connections, paths, placement masks, object footprints, guard positions,
  water and islands, map cells) carries a small comment diagram of the shape it
  handles, in plain 7-bit ASCII (`+ - | . # @`, no Unicode box drawing).
- **Do not over-abstract.** No trait with a single implementation, no
  generic parameter, builder or layer without at least two real users. Prefer
  concrete types and plain functions; a new type exists because it carries an
  invariant, not for symmetry.
