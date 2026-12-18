#ifndef HOMM3_GAMECONTEXT_H
#define HOMM3_GAMECONTEXT_H

#include <bitset>

#include "videogamestate.h"

// One installed-game context's feature mask. The table cinit at 0x4ecd00
// proves an entry type built from each mask by a one-argument constructor,
// and the readers use each entry as the bitset itself: see gamecontext.cpp.
// The Chinese constructor at 0x58a6b0 admits t_install_level_traits.
// Its suffix is inferred from the neighboring LOD and sound file traits.
// The jump also admits t_install_level_info.
struct t_install_level_traits : public std::bitset<4> {
    t_install_level_traits(const std::bitset<4>& features)
        : std::bitset<4>(features) {}
};

// The four installed-game feature masks at 0x699240.
extern const t_install_level_traits g_gameContextFeatures[4];

// Inspect the game directory for the installed expansion.
void detect_current_install_level(const char* path);

#endif
