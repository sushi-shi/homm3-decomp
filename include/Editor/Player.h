// The editor's players: the eight player colours, their masks and their
// names.
#ifndef HOMM3_EDITOR_PLAYER_H
#define HOMM3_EDITOR_PLAYER_H

#include "Platform/Utf8.h"

#include "fixed_ints.h"
#include "playercount.h"
#include <bitset>

enum TPlayer {
    ePlayerNone = NO_PLAYER,
    ePlayerFirst = 0,
    ePlayerLast = kNumPlayers - 1
};

// Map objects may be unowned. Only colours can index a player mask.
// Check the signed owner byte before converting it to TPlayer.
inline bool isPlayerColor(i32 player)
{
    return player >= ePlayerFirst && player <= ePlayerLast;
}

inline bool isPlayerOrNone(i32 player)
{
    return player == ePlayerNone || isPlayerColor(player);
}

// One bit per player.
typedef std::bitset<kNumPlayers> TPlayerMask;

// One record per player: the display name (kPlayerNameFmtStr with the
// player's number and colour) and the colour name from "plcolors.txt".
struct TPlayerTraits {
    utf8::View m_pName;
    utf8::View m_pColorName;
};

extern const TPlayerTraits* akPlayerTraits;

bool InitializePlayerTraitsTable();

#endif
