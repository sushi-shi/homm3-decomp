#ifndef HOMM3_CREATURE_BANK_TYPES_H
#define HOMM3_CREATURE_BANK_TYPES_H

#include "va.h"

#include <vector>

#include "armygrp.h"
#include "artifact.h"

// Each bank on the adventure map keeps its own guards and prizes.
//
// Dreamcast type 0x2fa9 names all five fields. The vector occupies
// 16 bytes on Windows and 12 on Dreamcast. Both start at +0x5c.
struct type_creature_bank {
public:
    armyGroup guards;
    int resources[NUM_RESOURCES];
    TCreatureType reward_creature;
    char reward_creatures;
    std::vector<TArtifact> artifacts;
    bool load(TAbstractFile* infile);
    bool save(TAbstractFile* outfile);
};
SIZE(type_creature_bank, 0x6c);

#endif  // HOMM3_CREATURE_BANK_TYPES_H
