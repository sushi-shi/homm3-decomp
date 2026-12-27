# Heroes of Might and Magic III — Loki 1.0 map editor

C++ reconstruction of the **Heroes of Might and Magic III map editor** in Loki
Software's Linux port (`h3maped` 1.0, Restoration of Erathia), built with GCC
2.95.2 and SGI STL 3.2. Every function and every data byte matches, and the
linked file is byte-identical to the original. The editor shares its engine
source with the Windows game on `decomp-complete-4.0`; this branch keeps only
the editor and that shared engine.

**To play the game on Windows, Linux, the Mac or in the browser, use
[`new-world`](https://github.com/sushi-shi/homm3-decomp/tree/new-world). To read or build the source of Complete, use
[`source-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0).**

You need your own copy of the original program and of the toolchain packages.
The repository contains neither.

## Branches

```text
decomp-complete-4.0 - - + - -> decomp-sod-chs-3.1
    |                   :
    | export            + - -> decomp-loki-1.0 (you are here)
    v
source-complete-4.0
    |
    | merge
    v
engine-complete-4.0
    |
    | merge
    v
new-world
```

An **export** generates the whole branch from the one above it, so nobody edits
it by hand. A **merge** brings the new commits over. A dashed arrow shows where a
branch began; nothing is carried along it any more.

| Branch | Contents |
| --- | --- |
| [`decomp-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-complete-4.0) | The reconstruction of Complete 4.0, the English version that GOG sells, with its evidence and tools. The game is identical to the original. |
| [`source-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/source-complete-4.0) | The same source without the tools. It still builds the identical game. It is the repository's default branch. |
| [`engine-complete-4.0`](https://github.com/sushi-shi/homm3-decomp/tree/engine-complete-4.0) | Small C++ improvements and optional bug fixes. The game plays the same, and saves and maps stay compatible. |
| [`new-world`](https://github.com/sushi-shi/homm3-decomp/tree/new-world) | Large refactors and the port to Windows, Linux, the Mac and the browser |
| [`decomp-sod-chs-3.1`](https://github.com/sushi-shi/homm3-decomp/tree/decomp-sod-chs-3.1) | The reconstruction of Shadow of Death 3.1, the Simplified Chinese version from July 2000. It helped to find the source of Complete. The work on it has ended. |
| `decomp-loki-1.0` | The reconstruction of the map editor in Loki's Linux version. It is identical to the original. |

A fix that also applies to the Windows game is made there separately.
[How changes move between branches](https://github.com/sushi-shi/homm3-decomp/blob/decomp-complete-4.0/docs/tooling/ripple.md)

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

## Pinned executable

Supply your own copy; its size and SHA-256 hash are pinned in
[config/project.toml](config/project.toml).

- `h3maped`: Loki Linux map editor 1.0 (ELF i386, GCC 2.95.2)

## Quickstart

With Nix flakes enabled, clone this branch and run from its root. `homm3 loki
init` stages the image and the pinned GCC 2.95.2 toolchain, whose packages and
hashes are listed in [config/loki/toolchain.toml](config/loki/toolchain.toml);
`homm3 loki build` compiles, delinks and compares every unit. The 2000-era
binaries run unmodified, without Wine.

```sh
git clone --branch decomp-loki-1.0 https://github.com/sushi-shi/homm3-decomp
cd homm3-decomp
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

Names come first from the game's own releases with symbols (Dreamcast,
Linux, Mac). Where those are silent, names follow
[NH3API](https://github.com/void2012/NH3API).
