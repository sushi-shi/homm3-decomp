#ifndef HOMM3_PLAYERCOUNT_H
#define HOMM3_PLAYERCOUNT_H

#include "fixed_ints.h"

// An unowned map object or a neutral army has no player colour.
// The map stores this signed value as the byte 0xff.
#define NO_PLAYER (-1)

// Its TPlayerMask has one bit per seat, from red through pink, as do the
// game and map header player masks.
enum EPlayerCount {
    kNumPlayers = 8
};

const i32 ALL_PLAYERS_MASK = (1 << kNumPlayers) - 1;

const i32 kMaxHeroesPerPlayer = 8;

// The setup, save record and hot-seat list reserve one extra byte.
const i32 kMaxPlayerNameLength = 20;

#endif
