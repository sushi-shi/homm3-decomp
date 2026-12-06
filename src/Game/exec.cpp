#include "exec.h"

#include "advmgr.h"
#include "basemgr.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "mousemgr.h"
#include "soundmgr.h"
#include "terrain.h"
#include "window.h"
#include "winmgr.h"

executive::executive()
{
    headManager = NULL;
    tailManager = NULL;
    currentManager = NULL;
    dialogReturn = 0;
}

// gpGeneralText is the TTextResource loaded from genrltxt.txt.
int executive::InitSystem()
{
    if (gpInputManager->Open(-1))
        ShutDown(GameText->GetText(GENERAL_TEXT_INPUT_DEVICE_INITIALIZATION_ERROR));
    if (AddManager(gpMouseManager, -1))
        ShutDown(GameText->GetText(GENERAL_TEXT_MOUSE_INITIALIZATION_ERROR));
    if (AddManager(gpWindowManager, -1))
        ShutDown(GameText->GetText(GENERAL_TEXT_WINDOWS_INITIALIZATION_ERROR));
    return 0;
}

void executive::ShutDownSystem()
{
    bInShutDown = true;
    gpSoundManager->Close();
    EarlyShutDownSystem();

    baseManager* thisManager = headManager;
    while (thisManager) {
        baseManager* nextManager = thisManager->nextManager;
        if (thisManager != gpWindowManager && thisManager != gpMouseManager)
            RemoveManager(thisManager);
        thisManager = nextManager;
    }
    if (gpWindowManager->status == baseManager::STATUS_ACTIVE)
        RemoveManager(gpWindowManager);
    if (gpMouseManager->status == baseManager::STATUS_ACTIVE)
        RemoveManager(gpMouseManager);
    gpInputManager->Close();
}

int executive::DoDialog(baseManager* newDialog)
{
    executive localExec;
    baseManager* inst[20];
    baseManager* prev[20];
    baseManager* next[20];
    baseManager* m;
    int count = 0;
    int i;

    for (m = headManager; m; count++) {
        inst[count] = m;
        prev[count] = m->prevManager;
        next[count] = m->nextManager;
        m = m->nextManager;
    }
    if (AddManager(newDialog, -1))
        ShutDown(GameText->GetText(GENERAL_TEXT_ADD_MANAGER_ERROR));
    if (localExec.AddManager(gpMouseManager, -1))
        ShutDown(GameText->GetText(GENERAL_TEXT_ADD_MANAGER_ERROR));
    if (localExec.AddManager(gpWindowManager, -1))
        ShutDown(GameText->GetText(GENERAL_TEXT_ADD_MANAGER_ERROR));
    if (localExec.AddManager(newDialog, -1))
        ShutDown(GameText->GetText(GENERAL_TEXT_ADD_MANAGER_ERROR));
    localExec.MainLoop();
    RemoveManager(newDialog);
    for (i = 0; i < count; i++) {
        inst[i]->prevManager = prev[i];
        inst[i]->nextManager = next[i];
    }
    return localExec.dialogReturn;
}

int executive::AddManager(baseManager* newManager, int newPriority)
{
    if (!newManager)
        return 3;
    if (newPriority == -1) {
        if (!tailManager)
            newPriority = 0;
        else
            newPriority = tailManager->priority + 1;
    }
    if (!newManager->status) {
        if (newManager->Open(newPriority))
            return 3;
    }
    baseManager* current = tailManager;
    while (current && current->priority > newPriority)
        current = current->prevManager;
    if (!current) {
        newManager->nextManager = headManager;
        newManager->prevManager = NULL;
        if (headManager)
            headManager->prevManager = newManager;
        headManager = newManager;
        if (!tailManager)
            tailManager = newManager;
    } else if (!current->nextManager) {
        newManager->prevManager = tailManager;
        newManager->nextManager = NULL;
        tailManager->nextManager = newManager;
        tailManager = newManager;
    } else {
        newManager->prevManager = current;
        newManager->nextManager = current->nextManager;
        current->nextManager->prevManager = newManager;
        current->nextManager = newManager;
    }
    return 0;
}

void executive::RemoveManager(baseManager* killManager)
{
    if (!killManager)
        return;
    killManager->Close();
    baseManager* prev = killManager->prevManager;
    if (!prev) {
        if (headManager == tailManager) {
            tailManager = NULL;
            headManager = NULL;
        } else {
            headManager = killManager->nextManager;
            headManager->prevManager = NULL;
        }
        killManager->prevManager = NULL;
        killManager->nextManager = NULL;
        return;
    }
    prev->nextManager = killManager->nextManager;
    if (!prev->nextManager)
        tailManager = prev;
    else
        prev->nextManager->prevManager = prev;
    killManager->prevManager = NULL;
    killManager->nextManager = NULL;
}

void executive::CallManager(baseManager* newManager)
{
    baseManager* saved = currentManager;

    try {
        if (saved == gpAdvManager) {
            gpAdvManager->status = baseManager::STATUS_SUSPENDED;
            gpAdvManager->advWindow->sleepAllWidgets(true);
            gpAdvManager->bHeroLogoShowing = 0;
        } else {
            RemoveManager(currentManager);
        }
        try {
            if (AddManager(newManager, -1))
                ShutDown(GameText->GetText(GENERAL_TEXT_ADD_MANAGER_ERROR));
            try {
                MainLoop();
            } catch (...) {
                RemoveManager(newManager);
                throw;
            }
            RemoveManager(newManager);
        } catch (...) {
            if (saved == gpAdvManager) {
                gpAdvManager->status = baseManager::STATUS_ACTIVE;
                gpAdvManager->advWindow->sleepAllWidgets(false);
            } else {
                if (AddManager(saved, -1))
                    ShutDown(GameText->GetText(GENERAL_TEXT_ADD_MANAGER_ERROR));
            }
            throw;
        }
        if (saved == gpAdvManager) {
            gpAdvManager->status = baseManager::STATUS_ACTIVE;
            gpAdvManager->advWindow->sleepAllWidgets(false);
            gpAdvManager->RedrawAdvScreen(true, false);
            KBChangeMenu(gDefaultMenu);
            gpAdvManager->ForceNewHover();
            gpAdvManager->OverrideBottomView(
                advManager::BVTYPE_NONE, -1);
            if (gpWindowManager->isWaitingForFadeIn)
                gpWindowManager->FadeScreen(0, 4, false);
        } else {
            if (AddManager(saved, -1))
                ShutDown(GameText->GetText(GENERAL_TEXT_ADD_MANAGER_ERROR));
        }
    } catch (...) {
        currentManager = saved;
        throw;
    }
    currentManager = saved;
}

void executive::MainLoop()
{
    message execMessage;
    int done = 0;
    int dispatch;

    if (!headManager)
        return;
    gpInputManager->Flush();
    while (!done) {
        Process1WindowsMessage();
        execMessage = gpInputManager->GetEvent();
        dispatch = 1;
        currentManager = headManager;
        if (!currentManager)
            return;
        while (currentManager && dispatch && !done) {
            if (currentManager->status == baseManager::STATUS_ACTIVE
                    && (execMessage.id != MESSAGE_MOUSE_MOVE
                        || currentManager != gpWindowManager)) {
                switch (currentManager->Main(execMessage)) {
                    case MESSAGE_DISPATCH_CONSUME:
                        dispatch = 0;
                        break;
                    case MESSAGE_DISPATCH_FORWARD:
                        if (execMessage.id & MESSAGE_EXECUTIVE) {
                            switch (execMessage.codeX) {
                                case EXECUTIVE_COMMAND_TERMINATE_LOOP:
                                    done = 1;
                                    break;
                                case EXECUTIVE_COMMAND_RETURN_RESULT:
                                    dialogReturn = execMessage.extra;
                                    done = 1;
                                    break;
                                case EXECUTIVE_COMMAND_REMOVE_MANAGER:
                                    RemoveManager(currentManager);
                                    currentManager = NULL;
                                    break;
                            }
                        }
                        break;
                }
            }
            if (currentManager)
                currentManager = currentManager->nextManager;
        }
    }
}
