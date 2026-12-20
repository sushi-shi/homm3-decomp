#ifndef HOMM3_DIFFICULTY_H
#define HOMM3_DIFFICULTY_H

// The selected difficulty is a signed byte in SGameSetupOptions.
// It picks the starting resources, AI limits and score multiplier.
enum EGameDifficulty {
    GAME_DIFFICULTY_EASY = 0,
    GAME_DIFFICULTY_NORMAL = 1,
    GAME_DIFFICULTY_HARD = 2,
    GAME_DIFFICULTY_EXPERT = 3,
    GAME_DIFFICULTY_IMPOSSIBLE = 4,
    GAME_DIFFICULTY_COUNT
};

enum ENewMapHandicap {
    NEW_MAP_HANDICAP_NONE = 0,
    NEW_MAP_HANDICAP_MILD = 1,
    NEW_MAP_HANDICAP_SEVERE = 2,
    NEW_MAP_HANDICAP_COUNT
};

#endif  /* HOMM3_DIFFICULTY_H */
