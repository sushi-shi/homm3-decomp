# homm3-decomp

> **All functions match.** Every function of the Loki `h3maped` image matches;
> data matching is in progress.

C++ reconstruction of the **Heroes of Might and Magic III map editor** in Loki
Software's Linux port (`h3maped` 1.0, Restoration of Erathia), built with GCC
2.95.2 and SGI STL 3.2. All functions match; data is in progress. The editor
shares its engine source with the Windows game on `decomp-complete-4.0`; this
branch keeps only the editor and that shared engine.
Retail bytes are authoritative. Supply your own executable and toolchain
packages.

## Match status

<!-- loki-match-score:start -->

**Loki Linux `h3maped` 1.0 (map editor, GCC 2.95.2): 7,432 / 7,432 functions exact (100.00%) &middot; 100.00% fuzzy &middot; 565,928 / 565,928 data bytes (100.00%) (MAX).**

A separate image with its own scores; `homm3 loki build --bank` banks `config/loki/match_baseline.tsv`, and this block renders from it.

| Phase | Objects | Functions exact MAX | Fuzzy MAX | Data bytes MAX |
| :---- | ------: | ------------------: | --------: | -------------: |
| engine (shared with the game) | 29 | 1,001 / 1,001 (100.0%) | 100.00% | 102,048 / 102,048 (100.00%) |
| editor | 74 | 6,431 / 6,431 (100.0%) | 100.00% | 463,880 / 463,880 (100.00%) |

_CUR / MAX / HIST: 7,432 / 7,432 / 7,432 exact &middot; 100.00% / 100.00% / 100.00% fuzzy, weighted by size &middot; 565,928 / 565,928 / 565,928 data bytes. Project functions only: the 3,120 `.text` functions and 4,312 kept linkonce bodies of the 103 GCC 2.95.2 project objects (103 built units); GTK+/glib/libglade/libxml/zlib and libstdc++ are excluded. Data bytes are the objects' `.rodata`, `.data`, `.bss`, `.gcc_except_table`, `.ctors`/`.dtors` slices of the image, their kept linkonce data (vtables) and COMMON type_info nodes, relocations resolved; jump tables count with their functions._

<!-- loki-match-score:end -->

## Branches

```text
decomp-complete-4.0 -----------------> decomp-loki-1.0 (you are here)
    |
    +-----------------------+-----------------------+
    |                       |                       |
    v                       v                       v
decomp-sod-chs-3.1      source-complete-4.0     rust-hota-rmg
```

- [`decomp-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0#branches) — Complete 4.0 `HEROES3.EXE` (Sep 2000), VC6 SP3
- [`decomp-loki-1.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-loki-1.0#branches) — Loki Linux 1.0 map editor `h3maped`, GCC 2.95.2
- [`decomp-sod-chs-3.1`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1#branches) — Simplified Chinese Shadow of Death 3.1 `Heroes3.exe` (July 2000), VC6 `/Od /ZI`, targeting every function and the full incrementally linked executable
- [`source-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0#branches) — the same Complete 4.0 sources (game, map editor, campaign editor) as ordinary C++, generated from `decomp-complete-4.0` by `homm3 clean`
- [`rust-hota-rmg`](https://github.com/sushi-shi/homm3-decomp/tree/rust-hota-rmg#branches) — the random map generator ported to Rust, with HotA's generator changes

## Pinned executable

Supply your own copy; its size and SHA-256 hash are pinned in
[config/project.toml](config/project.toml).

- `h3maped`: Loki Linux map editor 1.0 (ELF i386, GCC 2.95.2)

## Quickstart

With Nix flakes enabled, run from the repository root. `homm3 loki init`
stages the image and the pinned GCC 2.95.2 toolchain, whose packages and
hashes are listed in [config/loki/toolchain.toml](config/loki/toolchain.toml);
`homm3 loki build` compiles, delinks and compares every unit. The 2000-era
binaries run unmodified, without Wine.

```sh
nix develop .#build
homm3 loki init --exe /path/to/h3maped --debs DIR --sgi-stl DIR \
  --binutils DIR --gcc DIR --gtk DIR
homm3 loki census --check
homm3 loki build -v
```

Retail inputs, the toolchain and generated reports stay in ignored `build/`.

## Improve a function

```sh
homm3 loki disasm _getC__13TGzInflateBuf   # retail, references named
homm3 loki diff Error __11TDebugBreak      # one function, base | retail
homm3 loki build Error
homm3 loki build --bank                    # bank scores and refresh this README
```

Engine units compile the engine sources under `src/` that the editor shares
with the Windows game; the game itself lives on `decomp-complete-4.0`.

## Data matching

`homm3 loki build` also compares each object's data with its slice of the
image: `.rodata`, `.data`, `.bss`, exception tables, constructors and
vtables. `homm3 loki emitorder` checks function emission order against the
image's.

## Link

`homm3 loki toolchain --libs DIR` stages the era link media pinned in
[config/loki/toolchain.toml](config/loki/toolchain.toml); `homm3 loki link`
then links the image and runs the link gate. The linked file is
byte-identical to the image. Two inputs whose original media are lost are
reconstructed from the image itself: zlib's 1.0.4 copyright line, a patch in
[config/loki/patches](config/loki/patches), and stub X libraries generated
from the image's `.dynsym`
([config/retail/h3maped-loki/x-imports.tsv](config/retail/h3maped-loki/x-imports.tsv)).
Any byte a future link differs in must be a reviewed retail fact in
[config/retail/h3maped-loki/link-differences.toml](config/retail/h3maped-loki/link-differences.toml).

## Documentation

- [Loki h3maped image](docs/loki/README.md): toolchain, flags, census, ledger
  and source rules
- [Documentation index](docs/README.md); contributor rules are in
  [AGENTS.md](AGENTS.md)

## License

Project-authored source and tooling use [CC0 1.0](LICENSE). Files with their
own notices, notably everything under `vendor/`, keep their terms; retail
inputs, compiler binaries and game assets are excluded.

## Thanks

[NH3API](https://github.com/void2012/NH3API) documented game structures and
their layouts, and supplied naming references beyond the Dreamcast symbols.
