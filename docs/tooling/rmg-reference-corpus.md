# Local RMG reference corpus

The corpus records C++ outcomes for 100,000 deterministic requests in each of
retail and hotfix modes. Generated references stay under ignored `build/`;
only the checking tool belongs in Git. Rust never supplies reference values.

Each reference records the uncompressed H3M SHA-256 and byte length, final RNG
state, effective request, return code and x87 control words. Crashes, timeouts
and rejections remain distinct outcomes. These are hash tables, not retained
map files: a mismatch can be detected without C++, but locating its first byte
requires recapturing that case with the frozen oracle.

`manifest.json` fingerprints installation assets (including loose overrides),
the pinned retail image, frozen harness binaries, libraries and hotfix objects.
`cases.json` retains original requests, seeds and controlled stack/heap inputs.
`references.sqlite3` stores the indexed inputs and results. Retail replay uses
the recorded harness policy: heap-derived water-town permissions, alignment
matching when heap fill is nonzero, and the signed stack word as the initial
key-tent cursor. This policy is specific to these captures.

The native side is captured with the C++ oracle under Wine on
`decomp-complete-4.0`, whose `homm3 rmg rainbow` writes the same schema; its
[RMG rainbow tables guide](https://github.com/sushi-shi/homm3-decomp/blob/decomp-complete-4.0/docs/tooling/rmg-rainbow-tables.md)
covers creating, extending and capturing. This branch only reads a corpus.

Run the following commands in the repository's Nix environment (`nix develop`
puts `scripts/` on `PYTHONPATH`). Use an absolute corpus path so different
worktrees can share it.

```sh
export RMG_CORPUS=/absolute/path/to/build/rmg-reference
export RMG_DATA=/absolute/path/to/game/Data

python -m homm3.rmg.corpus --out "$RMG_CORPUS" status
```

A complete table includes fault outcomes; it does not mean every request
generated a map successfully.

Build the streaming Rust adapter once after code changes, then check either
mode without Wine. Assets and workspaces are reused between requests:

```sh
cargo build --release --manifest-path tools/Cargo.toml \
  -p homm3-rmg-cli --example corpus_replay

python -m homm3.rmg.corpus --out "$RMG_CORPUS" check \
  --mode hotfix --data "$RMG_DATA" \
  --runner tools/target/release/examples/corpus_replay \
  --report build/hotfix-comparison.jsonl
```

Adjust the runner path if `CARGO_TARGET_DIR` is set. Reports must be new paths;
the checker never overwrites prior evidence. `--limit`, `--start` and repeated
`--name` arguments select a subset. It stops at the first unexplained mismatch
unless `--keep-going` is supplied. Reports record individual results, the
runner's hash and the corpus manifest's hash. Installation changes fail before
comparison, including new loose-file overrides.

Byte hash/length, effective request and RNG must all match for `equal`.
The specific hotfix missing-town rejection also requires matching RNG and
request. Known out-of-array coast reads and unassigned-player-zone writes in
retail are reported as separate typed faults, never as equal maps. Native
crashes and timeouts are recorded separately and skipped during Rust checking.
