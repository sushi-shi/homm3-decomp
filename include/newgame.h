#ifndef HOMM3_NEWGAME_H
#define HOMM3_NEWGAME_H

#include "town.h"

// ShowScenInfo consumes the campaign brief's 111 reply
// (TCampaignBrief::RESTART_ID) and latches the main loop's restart command
// (TMainMenu::RESTART_ID, 107) into gGameCommand at 0x6976d8. The storage is
// defined in global.cpp; this is the owning new-game consumer declaration.
// The tree used to call these EXIT and QUIT: our naming error. A copy of
// those two domains, kept while showScenInfo is below its MAX.
extern int gGameCommand;

enum ENewGameDialogCommand {
    NEWGAME_CAMPAIGN_BRIEF_RESTART = 111,
    NEWGAME_COMMAND_RESTART = 107
};

long getAlignmentCount(int legalAlignments);
TTownType pickAlignment(int legalAlignments,
                         bool getFirstAvail);

// Complete keeps these ordinary definitions in singleselectionwindow.cpp,
// where the advanced-options handler expands the nine-town loops.
TTownType pickPrevAlignment(int legalAlignments, TTownType type);

TTownType pickNextAlignment(int legalAlignments, TTownType type);

#endif  /* HOMM3_NEWGAME_H */
