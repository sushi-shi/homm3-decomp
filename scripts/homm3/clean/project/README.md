# Heroes of Might and Magic III Complete - reconstructed source

This tree is generated from the `decomp-complete-4.0` branch of the
byte-matching reconstruction by `homm3 clean`. It holds the same C++ with the
reconstruction machinery resolved away: address and delinker annotations,
claim-only carcass blocks, the Classic Mac reference arms, the clang analysis
arms, compiler-steering pragmas and the comments that record reconstruction
evidence. What remains is what the pinned Visual C++ 6.0 SP3 compiler sees
when it builds the retail objects, with the comments that explain the game:
what code, fields, constants and tables mean, the original program's bugs
(`Retail bug:`), and a `// fall through` on every `case` that runs into the
next.

Do not edit this tree or its branch by hand: it is a pure function of the
matching tree. Every change belongs upstream, in the matching source or the
generator (`scripts/homm3/clean`, documented in `docs/tooling/clean-source.md`
on the decomp branch).

Layout:

- `src/`, `include/` - the game (`HEROES3.EXE`), and under `editor/` and
  `campaign_editor/` the map editor (`h3maped`) and campaign editor
  (`h3ccmped`), with the shared sources all three compile;
- `vendor/` - third-party SDK headers (Bink, Smacker, Miles, IFC) and zlib
  1.1.3, verbatim with their licence notices.

The tree carries no build system yet. The decomp branch compiles each unit
with its per-unit VC6 profile (`config/units*.toml` there); the editors also
need the VC6 SP3 MFC headers. The resource script `src/Game/heroes3.rc` names the
retail icon `heroes3.ico`, which is not part of this tree.

## Branches

```text
decomp-complete-4.0 ----> decomp-loki-1.0
    |---- homm3 clean ----> source-complete-4.0 (you are here)
    `---- Rust port ------> rust-hota-rmg
```

- [`decomp-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0#branches) — Complete 4.0 `HEROES3.EXE` (Sep 2000), VC6 SP3
- [`source-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0#branches) — the same Complete 4.0 sources (game, map editor, campaign editor) as ordinary C++, generated from `decomp-complete-4.0` by `homm3 clean`
- [`decomp-loki-1.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-loki-1.0#branches) — Loki Linux 1.0 map editor `h3maped`, GCC 2.95.2
- [`rust-hota-rmg`](https://github.com/sushi-shi/homm3-decomp/tree/rust-hota-rmg#branches) — the random map generator ported to Rust, with HotA's generator changes
