# Boolean contracts

This review follows the H1/H2 Boolean cleanup while retaining H3's native type
evidence. H1 commits `0d6fd211` and `3f404239` and H2 commits `fd66871fe` and
`86ed7e76a` distinguish Boolean values from general integers and preserve storage
widths. Their typedef-based cleanup is not proof that an H3 interface originally
used an integer alias: H3 has original decorated Dreamcast public symbols.

## File and CFindFile

The original public names in the pinned Dreamcast `H3.EXE` encode a `bool`
result with `_N`. The CodeView primitive `0x20` printed as unsigned char is a
lowered representation here. Restore `bool` and the original method spelling
together; generated Windows names are not independent type evidence.

| Owner | Original Boolean methods | Independent public evidence |
| --- | --- | --- |
| `File` | `Exists`, `Delete` | `?Exists@File@@SA_NPBD@Z`, `?Delete@File@@SA_NPBD@Z` |
| `File` | `Close`, `IsOpen` | `?Close@File@@UAA_NXZ`, `?IsOpen@File@@UAA_NXZ` |
| `File` | `Open` | `?Open@File@@UAA_NPBDW4FileMode@@@Z` |
| `File` | `Rename` | `?Rename@File@@QAA_NPAD0@Z` |
| `File` | `SetAttribute` | `?SetAttribute@File@@QAA_NPADW4FileAttribute@@@Z` |
| `CFindFile` | `FindFile` | `?FindFile@CFindFile@@QAA_NPBD@Z` |
| `CFindFile` | `FindNext`, `IsReadOnly`, `IsSystem`, `IsNormal`, `IsDots`, `IsDirectory`, `IsHidden`, `IsArchived` | Each corresponding public has suffix `@CFindFile@@QAA_NXZ` |

The seven `File` and nine `CFindFile` declarations change from unsigned char
to bool. The five authored `File` definitions use the same result type, with
`true`/`false` for their Boolean returns. `Delete`'s local receives the comparison
`DeleteFileA(filename) != 0`, so it is Boolean too. `Exists` stays inline at its
original source position before its callers. The only changed outside call
sites are `File` operations in `game.cpp`'s map transfer routines.

The existing retail evidence pairs four emitted predicates at `0x005ffb60`,
`0x005ffb70`, `0x005ffb90`, and `0x005ffbc0`; `Exists` expands into the last two.
`Rename`, `SetAttribute`, and the entire `CFindFile` method family remain
declaration-only because their retail bodies have not been identified. Restoring
their proven interfaces does not claim that Windows emits those methods.

## Boundaries and remaining work

- `File::m_open` stays an unsigned byte. Its initialization to zero and its
  CodeView byte type do not independently prove original Boolean storage.
- Win32 `BOOL` APIs retain their platform declarations. Their nonzero results
  are explicitly compared with zero when converted to a game Boolean result.
- Other byte-returning game interfaces need their own decorated public and
  retail/caller review. A name such as `IsWinner` is only a lead.
- The other normalized `File` method and field names are outside this predicate
  review; changing a proven original name requires refreshing the affected
  compared symbols and consumers together.

## Verification

The starting ledger records all 14 emitted `winfile` functions at MAX 100%.
The SSD worktree compiled the owning units and refreshed their retail target
labels through its initialization delink. The final command
`homm3 build --fast winfile game multiplayerwindow` passed with no MAX changes:

| Target | Before MAX | After CUR / MAX |
| --- | ---: | ---: |
| All 14 emitted `winfile` functions | 100% each | 100% / 100% each |
| `game::TransmitSaveGame`, `0x004cafd0` | 97.4264% | 97.4264% / 97.4264% |
| `game::ReceiveSaveGame`, `0x004cbd40` | 100% | 100% / 100% |

The renamed predicates now have `_N` result types in their generated VC6 names;
those generated names record the adopted declarations and are not the native
evidence that justified them. `multiplayerwindow` also compiles with the shared
header and reports no MAX change. There is no Mac function claim on the File
bodies, and this cleanup did not use a Mac comparison to infer their types.
The existing non-exact TransmitSaveGame residual is unchanged.
`homm3 status update --write-readme` migrated the four emitted predicate
symbols, reported zero MAX resets, and preserved their 100% HIST values; the
README score block remained unchanged.

## The 0/1 result census

The December 4 census found 239 functions returning only 0, 1 or a comparison.
Pairing the owning source's `DC_ADDRESS` with the original Dreamcast procedure
and public identified 99 Boolean results. Their declarations, definitions and
overrides now use `bool`. The two former `int` results also have independent
Windows caller evidence. Complete tests `IsBaseCreature` in AL at 0x004ac75a
and `VictoryConditionStruct::applies_to_player` in AL at 0x00529bdc.

| Native evidence | Sites | Windows source disposition |
| --- | ---: | --- |
| Dreamcast public returns `_N` | 99 | Restored `bool` for 97 former byte and two former int results |
| Dreamcast public returns `H`, Windows takes an int result | 48 | Retained `int` |
| File-static Dreamcast procedure has an int type record | 6 | Retained `int` |
| File-static Dreamcast procedure has type 0x20 | 14 | Retained the byte type. This record also represents lowered `bool` |
| Dreamcast public returns `H`, Windows uses a byte result | 3 | Recovered three Windows `bool` results from the SoD jump table |
| Dreamcast public returns void, Windows uses a byte result | 1 | Recovered a `bool` result for `hero::GiveArtifact` |
| Point-comparison helper beneath the native Boolean town predicate | 1 | Restored `bool`. Returning a byte introduced an extra conversion at 0x005f2160 |
| Other cases without a corresponding Dreamcast return type | 67 | Retained each authored type, including Complete-only RMG and seer-hut interfaces and methods overriding int-returning base interfaces |

Complete's calling convention narrows these results to one byte. `hero::HasArtifact` writes only AL at 0x004d91e1 and 0x004d91e8.
`hero::IsWieldingArtifact` tests AL after its recursive call at 0x004d9244.
`combatManager::ShotIsThroughWall` clears AL at 0x004675f3, and its three
callers all test AL. `hero::GiveArtifact` sets AL at 0x004e3399, and the
callers at 0x0046a0f8 and 0x00487b41 test it. The [SoD linker order](../reference/od-structure.md#the-army-window-and-artifact-queries)
distinguishes `bool` from `unsigned char` for all four signatures.

The recovered families include the startup text, animation, sound and traits
loaders, the `IgnoreKey` and `ProcessRightSelect` overrides, army and combat
queries, victory conditions, chat and DirectPlay operations, and `CAutoArray`
insertion, deletion and assignment. The editor startup declarations and
the template's retained retail label declarations follow the same interfaces.
`army::ValidPath` also takes the Boolean second parameter shown by
`?ValidPath@army@@QAA_NH_N@Z`.

The original census found zero open sites and 139 reviewed integer or byte results.
The reconstructed short-circuit expression matches the single Dreamcast
source attribution in `applies_to_player`. Both this predicate and the
town-pointer `IsGrailTarget` reproduce their retail bytes. All 20
`victorylossconditions` functions hold MAX 100%. The editor comparisons
found no MAX change in the four map-editor units or five campaign-editor units.

The combined game comparison covered 44 owner and caller units. All 89
selected, retained retail bodies and template instances for these contracts
scored 100% in the live comparison. Inlined predicates were compiled through
their callers.
