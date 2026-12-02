#ifndef HOMM3_NEWGAME_H
#define HOMM3_NEWGAME_H

#include "town.h"

// ShowScenInfo consumes the campaign dialog's 111 reply and translates it
// into the shared main-loop quit command stored at 0x6976d8. The storage is
// claimed by advmgr.cpp; this is the owning new-game consumer declaration.
extern int g_gameCommand;

enum ENewGameDialogCommand {
    NEWGAME_CAMPAIGN_BRIEF_EXIT = 111,
    NEWGAME_COMMAND_QUIT = 107
};

long getAlignmentCount(int legalAlignments);
TTownType pickAlignment(int legalAlignments,
                         bool getFirstAvail);

// Complete keeps these ordinary definitions in singleselectionwindow.cpp,
// where the advanced-options handler expands the nine-town loops.
TTownType pickPrevAlignment(int legalAlignments, TTownType type);

TTownType pickNextAlignment(int legalAlignments, TTownType type);

// The seven resource names (retail 0x6a5e64, defined in text.cpp);
// GetVictoryConditionText's resource arm formats one. Consumer-side plain
// extern, the advmgr.h / ai_player.h pattern.
extern const char* g_resourceNames[8];

#endif  /* HOMM3_NEWGAME_H */
