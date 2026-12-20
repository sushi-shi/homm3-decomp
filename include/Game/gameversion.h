#ifndef HOMM3_GAMEVERSION_H
#define HOMM3_GAMEVERSION_H

// The map editor and saved games use the same three product ordinals.
// The game resolves a default selection before writing the header.
enum EGameVersion {
    GAME_VERSION_ROE = 0,
    GAME_VERSION_AB = 1,
    GAME_VERSION_SOD = 2,
    kNumGameVersions = GAME_VERSION_SOD + 1
};

#endif  // HOMM3_GAMEVERSION_H
