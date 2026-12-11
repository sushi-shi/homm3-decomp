#ifndef HOMM3_COMMAND_H
#define HOMM3_COMMAND_H

#include "va.h"

// The extended-dialog row vocabulary the two victory presentations
// carry, all of it read straight off their bytes.

// The two victory presentations fill type_dialog_resource rows of town.h's
// native EGameResource picture kinds: show_looted_artifacts (0x4772b0)
// stores RES_ARTIFACT (`mov dword ptr [ebp-0x14], 8`) with a qualifier
// packing `extra<<16 | artifactId`, and show_eagle_eye (0x476fe0)
// RES_SPELL (`mov dword ptr [ebp-0x1c], 9`) with the bare SpellID.

// PAGE_SIZE is the batch at which either sweep raises a dialog and
// starts a new page: `and al,-8 / cmp eax,0x40` over the eight-byte
// element in show_looted_artifacts, `and ecx,-8 / cmp ecx,0x40` in
// show_eagle_eye. show_eagle_eye's list separator turns into " and " one
// row EARLIER (`cmp eax,7` against a size taken before the push), which
// is PAGE_SIZE - 1 and is spelled that way.
enum EVictoryDialog {
    VICTORY_DIALOG_PAGE_SIZE = 8
};

// DoVictory's Grail test: 1 - winningGroup, the side that lost the
// battle (2 when nobody won, so both heroes lose the Grail).
enum ELosingSide {
    LOSING_SIDE_ATTACKER = 0,
    LOSING_SIDE_DEFENDER = 1,
    LOSING_SIDE_BOTH = 2
};

// The two remote combat-control player positions. Dreamcast publishes the
// array name; retail ResetRound indexes [1-currentSide], producing relocs to
// both the base and its second element.
extern int iCombatControlNetPos[2];

#endif  /* HOMM3_COMMAND_H */
