#ifndef HOMM3_ERA_DWELLING_TYPES_H
#define HOMM3_ERA_DWELLING_TYPES_H

#include "armygrp.h"
#include "era_choices.h"

namespace Era {
// The kinds of CREATURE_GENERATOR_1 that WoG adds for its creatures.
inline bool addedDwelling(int subtype)
{
    return subtype >= CatalogDwellingSupremeArchangel && subtype <= CatalogDwellingDracolich;
}
// Those of the creatures of Catalog::creatureEighthLevel().
inline bool eighthLevelDwelling(int subtype)
{
    return subtype >= CatalogDwellingSupremeArchangel && subtype < CatalogDwellingLavaSharpshooter;
}
// The generator subtype comes from a signed 16-bit field of the map cell.
// Mod rows can be sparse. Ask for the actual creatures before using a row.
int dwellingLimit(int type);
const TCreatureType* dwellingCreatures(int type, int subtype);
const char* dwellingName(int type, int subtype);

// A frame of the dwelling's own group in the overview, or a separate
// picture. A negative source frame uses the first built-in portrait.
struct DwellingPortrait {
    int frame;
    const char* image;
    int imageFrame;

    DwellingPortrait() : frame(-1), image(NULL), imageFrame(0) {}
};
DwellingPortrait dwellingPortrait(int type, int subtype);
}

#endif
