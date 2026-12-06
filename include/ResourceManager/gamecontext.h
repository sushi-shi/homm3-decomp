#ifndef HOMM3_GAMECONTEXT_H
#define HOMM3_GAMECONTEXT_H

#include <bitset>

#include "videogamestate.h"

// One installed-game context's feature mask.
struct TGameContextFeatures : public std::bitset<4> {
    TGameContextFeatures(const std::bitset<4>& features)
        : std::bitset<4>(features) {}
};

// The four installed-game feature masks.
extern TGameContextFeatures g_gameContextFeatures[4];

#endif
