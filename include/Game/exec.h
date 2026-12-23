#ifndef HOMM3_EXEC_H
#define HOMM3_EXEC_H

#include "fixed_ints.h"
#include "basemgr.h"
#include "textresource.h"

// Managers form a double-linked list in priority order. MainLoop
// dispatches from the head and AddManager searches from the tail.
class executive {
public:
    baseManager* headManager;
    baseManager* tailManager;
    baseManager* currentManager;
    i32 dialogReturn;

    executive();
    i32 InitSystem();
    void ShutDownSystem();
    i32 AddManager(baseManager* newManager, i32 newPriority);
    i32 DoDialog(baseManager* newDialog);
    void RemoveManager(baseManager* killManager);
    void CallManager(baseManager* newManager);
    void MainLoop();
    void Terminate();
    void PrintManagerList();
};

extern executive* gpExec;

void AI_shut_down();

// The AI services input between movement and pathfinding calculations.
void CheckDoMain(i32 bForceMouseCheck, i32 bMouseOnly);

#endif
