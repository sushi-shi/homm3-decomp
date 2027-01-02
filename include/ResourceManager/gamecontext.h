#ifndef HOMM3_GAMECONTEXT_H
#define HOMM3_GAMECONTEXT_H

#include "Platform/Utf8.h"
#include <bitset>

#include "videogamestate.h"

// One bit per supported game type in this installation.
struct t_install_level_traits : public std::bitset<GAME_CONTEXT_COUNT> {
    t_install_level_traits(const std::bitset<GAME_CONTEXT_COUNT>& features)
        : std::bitset<GAME_CONTEXT_COUNT>(features) {}
};

extern const t_install_level_traits g_gameContextFeatures[GAME_CONTEXT_COUNT];

// Inspect the game directory for the installed expansion.
void detect_current_install_level(utf8::View path);

#endif
