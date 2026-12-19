#ifndef HOMM3_EXEC_H
#define HOMM3_EXEC_H

#include "basemgr.h"
#include "textresource.h"

// Managers form a double-linked list in priority order. MainLoop
// dispatches from the head and AddManager searches from the tail.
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
    // Dreamcast declares these two helpers. No bodies are known.
    void Terminate();
    void PrintManagerList();
};

extern executive* gpExec;

void AI_shut_down();

// The AI services input between movement and pathfinding calculations.
void CheckDoMain(int bForceMouseCheck, int bMouseOnly);         // 0x5242d0

#endif  /* HOMM3_EXEC_H */
