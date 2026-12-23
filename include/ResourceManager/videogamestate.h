#ifndef HOMM3_VIDEOGAMESTATE_H
#define HOMM3_VIDEOGAMESTATE_H

#include "fixed_ints.h"

// The installation selects the archive profile and the supported games.
// Players exchange this value in CNetPlayerInfo::m_installLevel.
enum t_install_level {
    GAME_CONTEXT_ROE = 0,
    GAME_CONTEXT_AB = 1,
    GAME_CONTEXT_SOD = 2,
    GAME_CONTEXT_COMPLETE = 3
};
const i32 GAME_CONTEXT_COUNT = GAME_CONTEXT_COMPLETE + 1;

// Bound at startup to the installation selected by gamecontext.cpp.
extern const t_install_level& g_installedGameContext;

#endif
