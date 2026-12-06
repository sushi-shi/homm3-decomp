#ifndef HOMM3_COMMAND_H
#define HOMM3_COMMAND_H

// The extended-dialog row vocabulary the two victory presentations
// carry, all of it read straight off their bytes.

// The two victory presentations fill type_dialog_resource rows of town.h's
// EGameResource picture kinds: show_looted_artifacts stores RES_ARTIFACT
// with a qualifier packing `extra<<16 | artifactId`, and show_eagle_eye
// RES_SPELL with the bare SpellID.

// PAGE_SIZE is the batch at which either sweep raises a dialog and
// starts a new page. show_eagle_eye's list separator turns into " and "
// one row EARLIER, which is PAGE_SIZE - 1 and is spelled that way.
enum EVictoryDialog {
    VICTORY_DIALOG_PAGE_SIZE = 8
};

enum ELastAliveSide {
    LAST_ALIVE_ATTACKER = 0,
    LAST_ALIVE_DEFENDER = 1,
    LAST_ALIVE_NEITHER = 2
};

// The two remote combat-control player positions.
extern int iCombatControlNetPos[2];

#endif
