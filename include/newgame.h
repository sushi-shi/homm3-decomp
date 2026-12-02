#ifndef HOMM3_NEWGAME_H
#define HOMM3_NEWGAME_H

#include "town.h"

// ShowScenInfo consumes the campaign dialog's 111 reply and translates it
// into the shared main-loop quit command stored at 0x6976d8. The storage is
// defined in global.cpp; this is the owning new-game consumer declaration.
extern int gGameCommand;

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

#endif  /* HOMM3_NEWGAME_H */
