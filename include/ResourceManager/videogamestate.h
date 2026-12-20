#ifndef HOMM3_VIDEOGAMESTATE_H
#define HOMM3_VIDEOGAMESTATE_H

// The installation selects the archive profile and the supported games.
// Players exchange this value in CNetPlayerInfo::m_installLevel.
//
//                  RoE   AB   SoD   Complete
//     RoE           +    .     .        .
//     AB            +    +     .        .
//     SoD           +    .     +        .
//     Complete      +    +     +        +
//
// Evidence: Chinese SoD 0x674750 accepts t_install_level. The map and game
// type converters at 0x676870 and 0x6768b0 return it. The masks at
// 0x699240 are 1, 3, 5 and 15.
enum t_install_level {
    GAME_CONTEXT_ROE = 0,
    GAME_CONTEXT_AB = 1,
    GAME_CONTEXT_SOD = 2,
    GAME_CONTEXT_COMPLETE = 3
};
const int GAME_CONTEXT_COUNT = GAME_CONTEXT_COMPLETE + 1;

// Bound at startup to the installation selected by gamecontext.cpp.
extern const t_install_level& g_installedGameContext;

#endif  // HOMM3_VIDEOGAMESTATE_H
