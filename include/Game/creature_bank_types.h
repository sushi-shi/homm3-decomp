#ifndef HOMM3_CREATURE_BANK_TYPES_H
#define HOMM3_CREATURE_BANK_TYPES_H

#include <vector>

#include "armygrp.h"
#include "artifact.h"

struct type_creature_bank {
public:
    armyGroup guards;
    int resources[NUM_RESOURCES];
    TCreatureType reward_creature;
    char reward_creatures;
    std::vector<TArtifact> artifacts;
    bool load(void* infile);
    bool save(void* outfile);
};

#endif
