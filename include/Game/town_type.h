#ifndef HOMM3_TOWN_TYPE_H
#define HOMM3_TOWN_TYPE_H

// Town/faction ids - the domain of town::type and of the creature
// traits' townType column (armygrp's alignment switches case on it:
// good 0-2 / evil 3-5 / neutral 6-8). Dreamcast's TTownType enum names
// and numbers 0..7; Conflux is Complete-era, absent from the AB-age
// Dreamcast roster, and takes the same eTown spelling.
enum TTownType {
    // Dreamcast NB11 type 0x1ab5: the unassigned/neutral town sentinel.
    eTownNeutral = -1,
    eTownCastle = 0x0,
    eTownRampart = 0x1,
    eTownTower = 0x2,
    eTownInferno = 0x3,
    eTownNecropolis = 0x4,
    eTownDungeon = 0x5,
    eTownStronghold = 0x6,
    eTownFortress = 0x7,
    eTownConflux = 0x8,
    // Dreamcast TTownType::kNumTownTypes, after Complete's Conflux.
    kNumTownTypes
};

#endif
