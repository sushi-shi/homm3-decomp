# Unresolved data fields

Eleven declarations from the original 332-field inventory still need a
semantic identification. Of the 321 handled so far, some retain inferred
types or spellings. See the [field layout evidence](../reconstruction/field-layouts.md).

Three former entries now have more specific evidence.

- Dreamcast places `RolloverWidget` after the volume. The briefing window
  retains [a likely counterpart at +0x68](../../include/Game/campaignbrief.h)
  after the added scenario vector and campaign pointer.
- The [map selection window](../../include/Game/singleselectionwindow.h)
  preserves the two question bitmaps after the portrait array. Dreamcast's
  member order and the Chinese 163-portrait loops put `randomHeroQuestion`
  at +0x358. The Windows field identity remains inferred.
- [type_map_creation_bar](../../src/Game/singleselectionwindow.cpp) occupies
  0x28 bytes. Adding a final word changes the 0xa0-byte frame and moves the
  receiver from ebp-0x5c at 0x5862ef.

## Open fields

Keep original spellings where available. For fields below, use evidence
from the field itself to distinguish proposed roles and types. Names of
neighboring fields can help locate a slot without identifying its purpose.

Offsets below are hexadecimal byte offsets unless explicitly marked as bits.
The declarations describe the current model, including its uncertainties.

| # | Owner and field | Current storage | Evidence gap and next useful check |
| :-- | :-- | :-- | :-- |
| 1 | [THeroTraits::m_pad3c](../../include/Game/herotraits.h#L56) | +0x3c, unsigned int | Retail table rows have zero bytes here. NH3API establishes only three neighboring flags; H3API also leaves +0x3c unknown. Find a discriminating consumer or matching type definition; zeros do not prove padding. |
| 2 | [THeroScreenWindow::m_field64](../../include/Game/hero.h#L939) | +0x64, widget* | Constructor 0x4de7e6 reads vector end-1 before the first widget push. Base constructors do not populate that vector. Trace the stored pointer's origin and uses; a background/last-base-widget interpretation is unsupported. |
| 3 | [SVideoDescriptor::m_unknown](../../include/Game/smackmgr.h#L80) | +0x0c, char[8] | All 141 rows end in eight zero bytes. Neither decoder reads past +0x0b. Follow aliases or recover the descriptor definition before claiming unused storage. |
| 4 | [SBolt::m_field1c](../../include/Game/cmbtmgr.h#L52) | +0x1c, int | No distinguishing member consumer or reference definition established. Trace bolt allocation, initialization and drawing accesses. |
| 5 | [strip::m_pad00](../../include/Game/strip.h#L42) | +0x00, char[0x1c] | Five recovered retail bodies leave this span untouched. HoMM2's strip starts with a window pointer and 24 unused bytes, the same 0x1c in all, so this is probably the old header ([ancestry](../reference/heroes2-ancestry.md)). Examine external owners and obtain a matching definition. |
| 6 | [strip::m_pad30](../../include/Game/strip.h#L48) | +0x30, char[0x34] | Same coverage limit as the leading gap; surrounding selection fields and seven army slots do not establish this span's members. Trace external accesses. |
| 7 | [THallWindow::m_field60](../../include/Game/townmgr.h#L242) | +0x60, int | Allocation proves extent, not type or role. Constructor/destructor and reconstructed SetupCastle provide no distinguishing access. Find an actual consumer or type record. |
| 8 | [TBlacksmithWindow::m_field68](../../include/Game/townmgr.h#L322) | +0x68, int | Constructor clears it, but zero initialization does not distinguish its role. Locate another access or the original member definition. |
| 9 | [TCombatPlacementSubWindow::m_pad038](../../include/Game/combatcontrolsubwindow.h#L55) | +0x38, char[4] | Allocation at 0x4721d0 is 0x3c versus the base's 0x38. No write identifies the extra word; hidden inheritance metadata is unproven. Recover the derived definition or a distinguishing access. |
| 10 | [TGiveResourceWindow::m_field80](../../include/Game/tradpost.h#L193) | +0x80, int | Follows seven recipient colors. At most seven other players are eligible, so this does not prove an eighth array element. Recover aggregate extent or a separate consumer. |
| 11 | [TSwapWindow::m_field60](../../include/Game/swapmgr.h#L25) | +0x60, int | Complete allocation proves a tail word; its role is unknown. H3API only forward-declares the corresponding dialog. Find a complete definition or meaningful access. |

## Completion criteria

Resolve each entry with a matching original definition or retail evidence for
its semantic role, type and extent. Qualify cross-version/reference inferences
explicitly. Update declarations, definitions and uses together; preserve ABI
and vendor boundaries. Remove opaque storage as alignment only when layout
and access evidence support it. Record the evidence beside the owning source
and remove the corresponding backlog entry once verified.

Batch source changes for retail validation. Documentation alone needs no build.
