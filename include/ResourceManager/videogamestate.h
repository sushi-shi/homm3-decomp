// videogamestate.h - the values the code tests on g_installedGameContext, the
// installed-game context (gamecontext.h).
#ifndef HOMM3_VIDEOGAMESTATE_H
#define HOMM3_VIDEOGAMESTATE_H

// The installation selects the archive profile and the set of supported
// games. Players exchange this value in CNetPlayerInfo::m_installLevel.
// The masks at 0x699240 are 1, 3, 5 and 15. A Shadow of Death installation
// can lack Armageddon's Blade. Complete supports both.
//
// Chinese 0x674750 takes t_install_level. The map and game type
// conversion helpers at 0x676870 and 0x6768b0 return it.
enum t_install_level {
    GAME_CONTEXT_ROE = 0,
    GAME_CONTEXT_AB = 1,
    GAME_CONTEXT_SOD = 2,
    GAME_CONTEXT_COMPLETE = 3
};

// The installed-game context cell (.bss 0x69923c), bound to the Complete
// default at startup; gamecontext.cpp owns the definition.
extern const t_install_level& g_installedGameContext;

#endif  // HOMM3_VIDEOGAMESTATE_H
