# The order of an object's external references

A VC6 object lists its undefined externals in an order that the code fixes,
and LINK meets them in that order. The order survives in the linked image as
the order in which import names and library members were pulled, so retail
shows, for symbols no earlier object names, which of two functions of one
source was compiled first, including functions that left no bytes.

## The rule

Measured with the pinned compiler (`cl` 12.00.8168, game flags) on a probe of
eight functions, each with its own imports and one structure (straight line,
`if`, `if` with an early return, loop with `break`, loop without, search
loop followed by a second use, `if`/`else`, `while`), by comparing the
symbol table with the relocations of each function:

- Functions contribute in the order they are compiled (the order of their
  code in the object).
- **Within one function the new externals are listed in reverse order of
  their first relocation by address.** `a1(); a2(); a3(); a4();` lists `a4,
  a3, a2, a1`. It is the emitted code that counts, not the source: in
  `if (x) v = g1(v); else v = g2(v); return g3(v);` the `else` arm is laid
  out behind the duplicated tail, the relocations run `g1, g3, g2, g3` and
  the list is `g2, g3, g1`; a loop body that ends in `break` is laid out
  behind the code that follows the loop and is listed ahead of it.
- A name already listed by an earlier function is not listed again.
- Compiler helpers the function needs (`__ftol`, `__fltused`) follow the
  function's own list.
- The order does not depend on how many declarations precede the function
  (1, 2, 3, 7 and 32 extra `extern` declarations ahead of `soundmgr.cpp`
  give the same list), unlike the allocation effects of
  [handle-period](handle-period.md).

So a function whose bytes and relocation targets equal retail's contributes
the same list as retail's did. When retail's order differs for such a
function, the names were first referred to by code compiled EARLIER in the
same object: a body the image no longer holds, typically an ordinary
function whose calls were all expanded and which `/OPT:REF` then dropped.

## Reading retail

LINK takes undefined symbols first come, first served, so the hint/name
entries of one DLL lie in the order the objects first named its imports
(the IAT slots are a permutation of that order and say less). Per object,
walk its functions in address order and collect the imports no earlier
object names; where retail's order is not the reverse of the first
relocations, a dropped body stood between.

## Applied

- `wingraph`: retail pulls USER32's `MoveWindow`, `AdjustWindowRectEx` ahead
  of `EndPaint`, `GetClientRect`, `BeginPaint`. The paint handler
  (0x601820) supplies the trio; the first two belong to `ResizeWindow`,
  which retail expands into `DDSetFullScreenStatus` (0x601a00, behind the
  paint handler). So `ResizeWindow`'s own body was compiled ahead of the
  paint handler: its Dreamcast place, behind `DDRestoreSurfaces`. With the
  definition there the object lists the five in retail's order.

- `lodfile`: in the unstripped Loki editor, `LODFile::GetFileSize`
  (0x081965b4) uses `ftell`/`fseek` on a `FILE*`. The following method,
  `create` (0x08196628), opens the archive with `"wb+"` and writes the
  header and 10,000 zeroed directory records. Complete's retained CRT
  members are ftell.obj, fopen.obj, fread.obj, stricmp.obj, realloc.obj.
  Find uses the `stricmp` spelling seen in all three Dreamcast calls,
  which the desktop OLDNAMES library resolves later. After open names
  fread, the qsort comparator names the CRT entry `_strcmpi` directly.
  The two spellings reach the same retained body. Finally `squishme`
  (Loki 0x08197930) resizes a scratch buffer with realloc and calls
  `addItem` (0x08196b34) to rewrite each entry. The game archive
  resolution model reproduces all five retained CRT members in order,
  with the same OLDNAMES member count. Its additional printf.obj, from
  addItem's file-offset message, has no retained function in the image.
  Every compared lodfile function is still exact in all three images.

## The MP3 workers in `soundmgr`

Retail's last six mss32 names are `AIL_set_stream_position`,
`AIL_start_stream`, `AIL_open_stream`, `AIL_set_stream_loop_count`,
`AIL_stream_position`, `AIL_stream_volume`. `ProcessStopAndPlayMP3`
(0x59a840, exact) holds the first four at ascending addresses in the order
open, loop count, set position, start, and by itself lists them `start,
set_position, loop_count, open`; `ThreadStopMP3` (0x59b080, exact) holds
position ahead of volume and lists `volume, position`. Retail's order
therefore needs bodies compiled ahead of these two functions that named
some of the six first:

- `AIL_set_stream_position`, `AIL_start_stream` and `AIL_open_stream` were
  all named before `ProcessStopAndPlayMP3` was compiled, in that listing
  order, and `ProcessStopAndPlayMP3` itself added only
  `AIL_set_stream_loop_count`;
- `AIL_stream_position` was named before `ThreadStopMP3`, which added only
  `AIL_stream_volume`.

The two table searches take locks through `gpSoundManager`, including the
search inside the member `ThreadStopMP3`. Ordinary source-file helpers
`SaveMP3Position` and `GetMP3Position` reproduce the lock,
lookup and update blocks. VC6 expands both calls and both workers stay
byte-exact. With file-static definitions VC6 omits their separate bodies
and the import list stays in the workers' order. With ordinary external
definitions it emits both bodies and the object first names set position,
start, loop count, open, position, volume. Only open and loop count remain
transposed. An earlier body must have named open before the worker named
loop count. Neither the Dreamcast thread nor the Mac playback code has an
equivalent Miles open that identifies that body's operation.

The two helper names are inferred from the Chinese SoD incremental
link table and the reciprocal operations on the same saved-position
records. Using that build’s cdecl convention, `GetMP3Position()` maps to
6855 in the 6854–6855 interval at 0x6936f0 and `SaveMP3Position()` to
5778 in 5777–5778 at 0x693f00. The former retrieves the saved value and
seeks the stream to it. The play-only worker’s provisional name remains
unresolved. Its `ProcessMP3Play(void*)` signature maps to 6978, outside
the one-bucket interval at 3879 for 0x6937e0.

**The play-only worker (lane FI, 2026-12-07).** The body that named start
and open stood between `GetMP3Position` (which names set position)
and `ProcessStopAndPlayMP3`, held open at a lower address than start and
did not set a loop count; had it been expanded into the worker, the
worker's own order (open, loop count, set position, start) would have put
the loop count between them, so nothing called it. Dreamcast's line table
has the room: `ProcessMP3Stop` is lines 1068..1071 and
`ProcessStopAndPlayMP3` begins at 1162, ninety source lines for which that
build emits nothing (the next gaps are 30 lines behind `ResumeStream` and 4
ahead of `ThreadStopMP3`). The two retained thread procedures are the stop
worker and the stop-and-play worker; `ProcessMP3Play`, a play-only worker
that reopens the current stream and starts it, is the third. With it defined
there the object lists the six names in retail's order and all 29
functions of `soundmgr` stay exact: `imports-pull` 264 of 264, every named
import of the game in retail's load order. Only the two calls and their
order are evidenced; the rest of the body follows the playing half of
`ProcessStopAndPlayMP3` and the name follows the other two workers'.
