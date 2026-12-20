// The editor's players: the eight player colours, their masks and their
// names.
#ifndef HOMM3_EDITOR_PLAYER_H
#define HOMM3_EDITOR_PLAYER_H

#include "playercount.h"
#include <bitset>

enum TPlayer {
    ePlayerNone = NO_PLAYER
};

// One bit per player.
typedef std::bitset<kNumPlayers> TPlayerMask;

// One record per player: the display name (kPlayerNameFmtStr with the
// player's number and colour) and the colour name from "plcolors.txt".
struct TPlayerTraits {
    const char* m_pName;
    const char* m_pColorName;
};

extern const TPlayerTraits* akPlayerTraits;

bool InitializePlayerTraitsTable();

#endif
