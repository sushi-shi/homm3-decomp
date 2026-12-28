#ifndef HOMM3_CREATURE_BANK_TYPES_H
#define HOMM3_CREATURE_BANK_TYPES_H

#include <vector>

#include "fixed_ints.h"
#include "armygrp.h"
#include "artifact.h"

// Each bank on the adventure map keeps its own guards and prizes.
struct type_creature_bank {
public:
    armyGroup guards;
    i32 resources[NUM_RESOURCES];
    TCreatureType reward_creature;
    char reward_creatures;
    std::vector<TArtifact> artifacts;
    bool load(TAbstractFile* infile);
    bool save(TAbstractFile* outfile);
};

#endif
