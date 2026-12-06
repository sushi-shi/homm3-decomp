// savegame.h - the save-slot selector used by the game and keyboard modules.
#ifndef HOMM3_SAVEGAME_H
#define HOMM3_SAVEGAME_H

#include "playercount.h"
#include "gzfile.h"

// game::SaveGame formats it into "%s.GM%d" for an ordinary
// (non-campaign, non-tutorial) save, which is what makes the familiar
// .GM1 / .GM2 extensions - so it is a save-slot or player-count
// selector.
extern int giNumHumanPlayers;

// Saved human-player flags shared by game::Load and the selection
// window's saved-game and lobby slot restoration.
extern int g_wasHuman[kNumPlayers];

#endif
