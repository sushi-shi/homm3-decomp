#ifndef HOMM3_EXEC_H
#define HOMM3_EXEC_H

#include "basemgr.h"
#include "textresource.h"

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
    void Terminate();
    void PrintManagerList();
};

extern executive* gpExec;

void AI_shut_down();

void CheckDoMain(int bForceMouseCheck, int bMouseOnly);

#endif
