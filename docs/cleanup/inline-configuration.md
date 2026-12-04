# Per-TU compiler settings and inline-budget devices

Two rows of the checklist cover compiler state that is not ordinary source.

## Per-TU compiler settings

A unit compiled with a flag profile other than its image family's base
profile. Some are the original project's settings (a library built
separately, a precompiled header); others may be fitting devices, flags
chosen because they make a unit match rather than because the original
build used them. Each needs its evidence written beside the profile in
`config/units*.toml` or a reason to remove it.

Measured by `homm3 debt` (row `profiles`): units whose profile differs from
the family's most common profile, ignoring precompiled-header creation and
use (`/Yc`, `/Yu`). `homm3 debt --sites profiles` prints each unit with the
flags it adds and drops. Counted 2026-12-04:

| Profile | Units | Difference | Recorded evidence |
| --- | --- | --- | --- |
| `game_o2_mt_gr_windows_string` | `bitmap16`, `bitmap24`, `bitmap816`, `font`, `csprite`, `palette`, `sample`, `resource`, `csequence` | `/FIstring` | `config/units.toml`: each game object ends with the `<string>` guard the game's precompiled header brought; the editors' copies do not |
| `game_o2_mt_gr_windows_yx` | `rmg`, `rmg_river`, `rmg_road`, `rmg_voronoi`, `rmg_terrain`, `objecttype` | `/YX` | [link layout](../reference/link-layout.md): their deferred initializers need the automatic precompiled header |
| `victor_kernels_o2_ogoff_ml_gd_windows` (three images) | `victor_pcx_kernels` | `/Og-`, no `/Ob2` | `config/units.toml`: the PCX kernels keep the RLE decoder's EBX save only with global optimization off |
| `editor_fastcall_o1_ob2_gr_windows` | `gzfile`, `gzinflatebuf` (h3maped) | `/Gr`, no PCH | to record |
| `libraries_fastcall_o2_gr_windows` (both editors) | `lodfile` | `/Gr` | to record |
| `ccmped_fastcall_o2_gr_windows` | `gzinflatebuf` (h3ccmped) | `/Gr` | to record |

## Inline-budget devices

`HOMM3_RELEASE_VERIFY` carriers, `__forceinline` and inline pragmas. A
retained `HOMM3_RELEASE_VERIFY` needs a meaningful recovered invariant with
line-table and codegen evidence (AGENTS.md); `__forceinline` and
`#pragma inline_depth`/`auto_inline` are levers unless native evidence
proves them. Measured by `homm3 debt` (row `inline-budget`). Five release verifications remain in `ai_player.cpp`, `game.cpp` and
`kb.cpp`. Their Dreamcast line evidence and VC6 controls are recorded in
[the lever review](levers.md). Three comparisons of string `size()` to
`length()` were removed from `seerhut.cpp`. Both forced-inline accessors
in `hero.h` have been restored to ordinary class members. There are no
inline-depth or auto-inline pragmas.
