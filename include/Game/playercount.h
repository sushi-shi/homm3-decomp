#ifndef HOMM3_PLAYERCOUNT_H
#define HOMM3_PLAYERCOUNT_H

// Loki h3maped asserts name kNumPlayers. Its TPlayerMask has one bit per
// seat, from red through pink, as do the game and map header player masks.
enum EPlayerCount {
    kNumPlayers = 8
};

#endif
