#ifndef HOMM3_CREATURETABLEROWS_H
#define HOMM3_CREATURETABLEROWS_H

// CRTRAITS.TXT and CRANIM.TXT use the same creature-id order. The
// original eight towns precede the four elementals and two golems.
// Conflux follows, then the expansion neutrals and the war machines.
// CRANIM.TXT has no final arrow-tower row.
enum ECreatureSpreadsheetRows {
    CREATURE_SHEET_HEADER_ROWS = 2,
    CREATURE_SHEET_GROUP_GAP = 3,
    CREATURE_SHEET_MIN_ROWS = 179,
    TOWN_CREATURE_ROWS = 14,
    ORIGINAL_NEUTRAL_CREATURE_ROWS = 6,
    EXPANSION_NEUTRAL_CREATURE_ROWS = 13,
    WAR_MACHINE_ROWS = 5
};

#endif
