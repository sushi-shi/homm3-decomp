#ifndef HOMM3_GAMECONTEXT_H
#define HOMM3_GAMECONTEXT_H

#include <bitset>

#include "videogamestate.h"

// One bit per supported game type in this installation.
struct t_install_level_traits : public std::bitset<4> {
    t_install_level_traits(const std::bitset<4>& features)
        : std::bitset<4>(features) {}
};

extern const t_install_level_traits g_gameContextFeatures[4];

// Inspect the game directory for the installed expansion.
void detect_current_install_level(const char* path);

#endif
