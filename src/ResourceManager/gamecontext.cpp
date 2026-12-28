#include "gamecontext.h"

// The installed game determines which archives and maps are available.
static t_install_level g_defaultGameContext = GAME_CONTEXT_COMPLETE;

const t_install_level& g_installedGameContext = g_defaultGameContext;

// Each row gives the feature bits for one installation.
const t_install_level_traits g_gameContextFeatures[GAME_CONTEXT_COUNT] = {
    std::bitset<GAME_CONTEXT_COUNT>(1u),
    std::bitset<GAME_CONTEXT_COUNT>(3u),
    std::bitset<GAME_CONTEXT_COUNT>(5u),
    std::bitset<GAME_CONTEXT_COUNT>(15u)
};

void detect_current_install_level(const char* path)
{
}
