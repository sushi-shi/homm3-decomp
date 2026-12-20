// The editor's players: the eight player colours, their masks and their
// names.
//
// Evidence: Loki h3maped object 24.
#ifndef HOMM3_EDITOR_PLAYER_H
#define HOMM3_EDITOR_PLAYER_H

#include "playercount.h"
#include <bitset>

// Evidence: TTimedEvent shows TPlayer is an enum (passed by value,
// compared signed); GameMap.cpp's Loki asserts spell its "no player" value
// ePlayerNone. The players' own enumerator names are not recovered.
enum TPlayer {
    ePlayerNone = NO_PLAYER
};

// One bit per player.
//
// Evidence: Loki's TEditTimedEventGeneralPage constructor prints its
// parameter as "const TPlayerMask &" and mangles bitset<8, unsigned long>.
typedef std::bitset<kNumPlayers> TPlayerMask;

// One record per player: the display name (kPlayerNameFmtStr with the
// player's number and colour) and the colour name from "plcolors.txt".
struct TPlayerTraits {
    const char* m_pName;
    const char* m_pColorName;
};

extern const TPlayerTraits* akPlayerTraits;

bool InitializePlayerTraitsTable();

#endif  /* HOMM3_EDITOR_PLAYER_H */
