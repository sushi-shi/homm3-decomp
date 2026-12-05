#ifndef HOMM3_EXEC_H
#define HOMM3_EXEC_H

#include "basemgr.h"
#include "textresource.h"

// Dreamcast roster verbatim: headManager@0, tailManager@4,
// currentManager@8, dialogReturn@12 - byte-corroborated by the retail
// Add/RemoveManager list walks (tail-first, like heroWindow's widget
// list).
class executive {
public:
    baseManager* headManager;
    baseManager* tailManager;
    baseManager* currentManager;
    long dialogReturn;

    executive();
    int InitSystem();
    void ShutDownSystem();
    int AddManager(baseManager* newManager, int newPriority);
    int DoDialog(baseManager* newDialog);
    void RemoveManager(baseManager* killManager);
    void CallManager(baseManager* newManager);
    void MainLoop();
    // Dreamcast declares Terminate and PrintManagerList here and never calls them; no native image has
    // a body.
    void Terminate();
    void PrintManagerList();
};

// events.obj's refugee camp (0x4a4600) runs its recruit dialog through
// gpExec->DoDialog.
extern executive* gpExec;

void AI_shut_down();

// philai.obj's cooperative main-loop pump. ai_player.obj calls it between
// each enemy mobility calculation and path seed; keeping the declaration in
// this narrow executive surface avoids importing philai.h's skill roster.
void CheckDoMain(int bForceMouseCheck, int bMouseOnly);         // 0x5242d0

#endif  /* HOMM3_EXEC_H */
