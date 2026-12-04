# Compiler expansions written out as source

A decompiler-style reconstruction can transcribe what VC6 emitted for a C++
construct instead of the construct: the allocation, null test and constructor
call of a `new T(args)`, the destructor call and `operator delete` of a
`delete p`, the guard bit of a function-local static, a vftable store in a
constructor body, a rotated loop. The original programmer wrote the
construct; the source restores it.

Measured by `homm3 compgen-search` (`scripts/homm3/analysis/compgen_search.py`),
which reads `homm3 helper-search extract`'s normalized libclang trees of the
three images. `--summary` gives per-kind counts, `--family F --kind K` the
sites, `--exact`/`--non-exact` filter by ledger MAX. Every row is a lead for
review against Dreamcast and Mac, not proof.

## Rule

- Native evidence (a Dreamcast `new`/`delete`/initializer-list shape, its
  line layout, a Mac call) decides the construct.
- Keep an evidenced language or library construct through a score change.
  Measure the affected callers under their own VC6 profiles. Where native
  evidence has no corresponding source construct, retain the observed
  operation and record the reason beside it.

## Census (2026-12-04, base af38461a9)

| Family | Kind | Sites | Disposition |
| --- | --- | ---: | --- |
| new | `p = new unsigned char[n]; if (p) ...` | 6 | Natural: the original's own null checks after a byte-block `new` (Bitmap24Bit, Bitmap816, CSpriteFrame, TFileVersionInfo). No allocate + null-test + constructor expansion exists. |
| new | default `new T` then `if (p) p->Init(...)`; `operator new(n) ? init : 0` | 0 | - |
| delete | explicit destructor call | 2 | Editor `TArray` placement-destroy (`p->~T()`): container code. Loki ObjectSprites 0x81771da invokes the vector destructor on 0x8509690 and 0x81771ee calls placement new on the same address. Both source operations are explicit. |
| delete | `::operator delete(buf)` | 17 | Ten releases now use the unsigned-byte array owned by the player address or a compound-address builder. Seven raw releases remain at the SDK descriptor and untyped player/group-data interfaces. |
| guard | `if (!(g & 1)) { g \|= 1; ... }` | 0 | The 88 VC6 guards in the tree are `DATA_COMPGEN_GUARD` claims on local statics (lane N2 converted philai's `iLastFrameRateTimer`). |
| guard | `if (!flag) { flag = 1; ... }` | 11 | Real program flags: re-entrancy (`gbInPollSound` and the `__inside__` statics in `ShutDown` and `MemError`), lazy loads (`loadBar`, `mainBack`, editor cursors and clipboard format), `g_coInitialized`, `lastActiveUpdate`, `g_tavernHero`. |
| ctor | vftable/`__vfptr` stores, `memset(this)`, constructor calls as statements | 0 | The 156 `vtable` mentions are comments. |
| ctor | init helper called from a constructor | 37 | Native: Dreamcast calls the same helper after the base constructor (bitmapBorder: `border::border()` then `border::initialize`). |
| copy | `memcpy(a, b, sizeof ...)` | 70 | Arrays and buffer (de)serialization are natural. 4 int-to-enum puns and 5 whole-object copies rewritten (below). |
| copy | `memset(..., sizeof ...)` | 151 | Arrays and Win32 structures; natural. |
| copy | zero loops | 26 | `sizeof a / sizeof a[0]` loops; natural. |
| conversion | `p ? p + k : 0`, `!!x`, `_ftol` | 0 | - |
| conversion | `c ? 1 : 0` | 21 | Idiomatic stores into int fields; left. |
| eh | try-level/unwind locals | 0 | - |
| eh | `__asm` | 3 | victor_pcx_kernels.cpp: the Victor library's hand-written kernels, not compiler output. |
| loop | `if (c) { do ... while (c') }` | 4 | All four former guarded loop transcriptions now use head-tested loops. |
| loop | counter set, then `do ... while (counter < n)` | 6 | Blitter and outline loops with real do/while semantics; hero's component loop is a recorded probe (do/while on purpose). |
| loop | range test of a switch value before the switch | 9 | Real early-outs (`if (id < 0) return -1;` in convertID2HelpID and similar). |

## Adopted

| Function | Transcription | Construct | Result |
| --- | --- | --- | --- |
| `pick_alignment` | `memcpy(&alignment, &i, sizeof alignment)` | `static_cast<TTownType>(i)` | 100 -> 100 |
| `type_sacrifice_window::update_slot` | `memcpy(&artifactSlot, &slot, ...)` | `static_cast<TArtifactSlot>(slot)` | 100 -> 100 |
| `NewfullMap::readObjectType` (2 sites) | `memcpy(&tempObjectType.Type, &value, ...)` | `static_cast<TAdventureObjectType>(...)` | 100 -> 100 |
| `isUsableRmgPrototype` (RMG hotfix only) | `memcpy(&mappedType, &...m_nameRow, ...)` | plain read | not in retail |
| `army::LoadResources` | `memcpy(sMonFrameInfo.iMissileOffset, &g_monFrameInfo[t], sizeof(SMonFrameInfo))` | `sMonFrameInfo = g_monFrameInfo[t]` | 100 -> 100 |
| `TCampaignWindow::openPreview`, `~TCampaignWindow` (2), `CampaignWindowHandler` | `memcpy` of `BinkManagerStruct` | struct assignment | 100 -> 100 |
| `font::longest_word_length` | `if (*p) do {...} while (*p)` | `while (*p != 0)`; Dreamcast tests at the head (line 576) and closes at 591 | 100 -> 100 |
| `TSingleSelectionWindow::Update` | `i = 0; if (rows > 0) do {...; ++i} while (i < rows)` | `for (int i = 0; i < rows; ++i)` | 100 -> 100 |
| `hero::canEquipArtifactInEmptySlot` | `for (; src != end; ++dst, ++src) *dst = *src;` | `std::copy` (the Dinkumware loop) | 100 -> 100 |

The SDK fills opaque session and connection descriptors whose size it
supplies at runtime. Their successful calls transfer that raw allocation to
the caller. The player and group data APIs likewise return `void*`.
Dreamcast records `unsigned char* pData` for their working pointer. The
game's load dialog takes player data into a scalar `std::auto_ptr<int>`.
By contrast, `GetPlayerAddress` returns `unsigned char*`, and the four
compound-address builders release their own temporary bytes after the
`CDPlayConnection` constructor copies them. SH4 calls the same scalar
allocation entry at 0x8b4e2 as a primitive array allocation at 0x526c0,
so its runtime symbol alone cannot distinguish the source form.

## Additional recovered loops

The outer slot scan in `hero::canEquipArtifactInEmptySlot` is a plain
post-tested loop, `do { ... ++slot; } while (--remaining != 0);` (lane GM2,
100% Windows): the count is 1 or 19, Mac 0x103238 enters the body with no
entry test or branch to the latch, and retail's latch and return order
follow. The count tested in a `for` header measured 98.73%; the earlier
exact form had wrapped the same post-test in a redundant `if (remaining !=
0)`. Its inner component scan retains the native post-test.
`repairWaterZoneBorders` uses its
rectangle's minimum and maximum x in the column loop header (99.83%
game, 97.66% map-editor CUR). Finding the first eligible tile still
breaks the column scan before incrementing its position.

## Checklist row (proposal)

Count the sites of `homm3 compgen-search` kinds that are transcriptions by
construction, minus the reviewed natural ones: `new/*+if-init`, `new/new+init`,
`new/assign?:`, `guard/bit-guard`, `ctor/vfptr-store`, `ctor/memset-this`,
`ctor/ctor-call-stmt`, `conversion/null-guarded-adjust`, `conversion/not-not`,
`conversion/ftol`, `eh/state-local`, and `loop/if-do-while` sites without a
`FLAGGED FOR CLEANUP` comment in the function. The two explicitly flagged loop expansions above have been removed.

## Remaining native constructs

The integrated source's compiler-shaped census returns zero rows after
refreshing the four original guarded-loop owners and the shared RMG/blitter
units. The refreshed RMG trees still report clang diagnostics but include
the reviewed functions in both images. Native comparisons and direct source
inspection cover the four surviving textual guard/do pairs:

- `Process1WindowsMessage` blocks on GetMessage while the local window is
  minimized. A non-minimized empty queue leaves the outer message pump.
- `TSingleSelectionWindow::GetHeroFace` selects direction before stepping
  at least once. Its loop tests whether the resulting portrait is taken.
- The two sprite blitter pairs choose opaque or alpha blending before
  consuming a run. Their loop counts come from the RLE command, separate
  from the alpha test.

The seven remaining DirectPlay releases accompany raw SDK descriptors or
the untyped group/player-data interface. The load dialog takes player
version data into `auto_ptr<int>`. Dreamcast's packet factory likewise
calls scalar operator new at 0x0bd14a for the header plus variable payload.
The existing code preserves these distinct ownership contracts.
