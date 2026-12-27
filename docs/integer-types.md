# Integer types

`long` has 32 bits on Windows and 64 bits on 64-bit Linux and Android. The
game's own code therefore names its integers by size. The names come from
[fixed_ints.h](../include/fixed_ints.h) and work in Visual C++ 6.0 too.

| Use | For |
| --- | --- |
| `i8` `i16` `i32` `i64` | signed numbers |
| `u8` `u16` `u32` `u64` | unsigned numbers and raw bytes |
| `intptr_t`, `uintptr_t` | a number that can also hold a pointer |
| `size_t` | a size in memory, or a position from `std::string::find` |
| `char` | text |
| `DWORD`, `LONG`, `WPARAM`, `LPARAM` ... | values that Windows, DirectX or MFC defines |
| `uLongf` | sizes for zlib |

Files and network messages use the fixed sizes only. `size_t` and
`intptr_t` change with the target and must not appear in them. Print `i32`
with `%d` and `u32` with `%u`.

The original types remain where another interface fixes them: `afx_msg`
handlers, functions with a Windows calling convention, and `vendor/`.

The Bink and Smacker headers define macros named `u8`, `u16` and `u32`.
`fixed_ints.h` removes them, so include it after those headers.

## Converting code

[tools/fixed_ints.py](../tools/fixed_ints.py) changes the original types to
these names. It leaves comments, strings and preprocessor lines alone.
Running it again changes nothing.

```sh
nix shell nixpkgs#python3 -c python3 -I tools/fixed_ints.py check
nix shell nixpkgs#python3 -c python3 -I tools/fixed_ints.py convert
nix shell nixpkgs#python3 -c python3 -I tools/fixed_ints.py convert src/Game/town.cpp
```

`check` lists the files that still have original types. The script adds
the include to headers only. A source file that includes none of them needs
it by hand. Two things also need a person: `%ld` and `%lu` formats, and a
`long*` that goes to a Windows, zlib or C library function. The compiler
finds both.

## Merging a branch that has the original types

`source-complete-4.0` keeps the original types. In an ordinary merge every
incoming line with such a type conflicts or brings the old type back.
`merge` first makes converted copies of the common ancestor and of the
incoming branch. It merges those, so only the real changes are left:

```sh
nix shell nixpkgs#python3 -c python3 -I tools/fixed_ints.py merge origin/source-complete-4.0
```

It leaves the merge uncommitted. Resolve what conflicts, build, then run
`git commit`. The commit has both branches as parents, as usual.
`homm3 ripple merge engine` stops at the conflicts. Run `git merge --abort`
in the checkout that it reports, then the command above. This branch keeps its
own `README.md` and `AGENTS.md`: run `git checkout HEAD -- README.md AGENTS.md`
before you commit there.
A small merge may pass without a conflict and still bring in original types.
`check` finds them.

A branch that receives this conversion for the first time needs one step
before its merge. Take the header and the script, convert, and commit:

```sh
git checkout origin/engine-complete-4.0 -- include/fixed_ints.h tools/fixed_ints.py
nix shell nixpkgs#python3 -c python3 -I tools/fixed_ints.py convert
git commit -am "Name the integer types by size"
nix shell nixpkgs#python3 -c python3 -I tools/fixed_ints.py merge origin/engine-complete-4.0
```

Files that only that branch has may stay as they are. Give `convert` the
folders to change in that case.

## 64-bit programs

The port runs in 64 bits on Linux and the Mac. The game's screens, sound
and saved games are the same there as in 32 bits. The Windows programs
stay 32-bit.

[record_layouts.cpp](../tests/record_layouts.cpp) checks the records that go
to a file or to another player as one block of bytes. It cannot see the
messages that are declared inside `singleselectionwindow.cpp` and
`swapmgr.cpp`. Four records of the original hold pointers:

- `font::TFontSpec` is the start of a `.fnt` file. The file has five 32-bit
  addresses at byte 12, which nothing reads. They are numbers here.
- `SpriteDataHeader` is a sequence of a DEF, with two such addresses.
  `SpriteSequence` holds it in memory, with the pointers.
- `CTradeRequestMsg` and `CHeroUpdateMsg` send two whole `hero` objects. A
  hero contains a `std::string` with the custom biography. Its pointer would
  go to the other player, where it means nothing. `THeroRecord` in
  [hero.h](../include/Game/hero.h) keeps the 16 bytes of the original string,
  but fills them with zeros.

Compilers do not warn when a record with pointers is copied by its size, or
when several fields are cleared as one block and the pointers between them
leave gaps. All 2,070 `sizeof` expressions of the game were compared between
the two builds. Those that differ are array lengths, a record's own memory
and the records above.

Places that still assume 32 bits, in the Windows programs and the texts:

- `type_random_map_generator` holds pointers. The check of its size in
  [editor_types.cpp](../tests/editor_types.cpp) is for a 32-bit build.
- Smacker, Bink and Miles Sound System take pointers as 32-bit numbers. The
  libraries exist for 32-bit Windows only.
- The editors pass pointers through `LPARAM` and `MAKEINTRESOURCE`. The
  Visual C++ 6.0 headers define both with 32 bits. A newer Windows SDK is
  enough to fix that.
- The English text `random_map.description` in
  [messages.def](../locales/messages.def) prints the seed, an `i32`, with
  `%ld`. A language pack repeats the English texts it was made for, and the
  game refuses a pack whose text differs, so a change here needs new packs.
- Counts from `size()` and `strlen` go into `i32`. The values are small, so
  this is safe.
