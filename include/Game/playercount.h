#ifndef HOMM3_PLAYERCOUNT_H
#define HOMM3_PLAYERCOUNT_H

// An unowned map object or a neutral army has no player colour.
// The map stores this signed value as the byte 0xff.
#define NO_PLAYER (-1)

// Loki h3maped asserts name kNumPlayers. Its TPlayerMask has one bit per
// seat, from red through pink, as do the game and map header player masks.
enum EPlayerCount {
    kNumPlayers = 8
};

const int ALL_PLAYERS_MASK = (1 << kNumPlayers) - 1;

// A player's roster holds this many active heroes.
const int kMaxHeroesPerPlayer = 8;

// The setup, save record and hot-seat list reserve one extra byte.
const int kMaxPlayerNameLength = 20;

#endif
