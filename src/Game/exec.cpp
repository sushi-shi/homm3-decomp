#include "va.h"

#include "exec.h"

#include "advmgr.h"
#include "adventuremapwindow.h"
#include "basemgr.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "mousemgr.h"
#include "soundmgr.h"
#include "terrain.h"
#include "window.h"
#include "winmgr.h"

VA(0x004b0900, 0x10)
DC_ADDRESS(0x09e510, 0xe)
MAC_ADDRESS(0x0c3910, 0x18)
OD_ADDRESS(0x52bec0, 0x3d)
DC_LOC(37, 3)
executive::executive()
{
    headManager = NULL;
    tailManager = NULL;
    currentManager = NULL;
    dialogReturn = 0;
}

VA(0x004b0910, 0x79)
DC_ADDRESS(0x09e520, 0x74)
MAC_ADDRESS(0x0c3928, 0xdc)
OD_ADDRESS(0x52bf10, 0x9e)
DC_LOC(43, 14)
int executive::InitSystem()
{
    if (gpInputManager->Open(-1))
        ShutDown((*GameText)[GENERAL_TEXT_INPUT_DEVICE_INITIALIZATION_ERROR]);
    if (AddManager(gpMouseManager, APPEND_PRIORITY))
        ShutDown((*GameText)[GENERAL_TEXT_MOUSE_INITIALIZATION_ERROR]);
    if (AddManager(gpWindowManager, APPEND_PRIORITY))
        ShutDown((*GameText)[GENERAL_TEXT_WINDOWS_INITIALIZATION_ERROR]);
    return 0;
}

VA(0x004b0990, 0x78)
DC_ADDRESS(0x09e594, 0xd8)
MAC_ADDRESS(0x0c3a04, 0xf0)
OD_ADDRESS(0x52bfe0, 0xb5)
DC_LOC(63, 32)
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

// The nested loop borrows the mouse and window managers. Save their
// links and those of the other managers before assembling its list.
//
// Chinese SoD 3.1 adds the dialog to the outer list at 0x52c16a,
// adds all three managers to localExec, then removes the dialog through
// the outer executive at 0x52c215.
VA(0x004b0a10, 0x10B)
DC_ADDRESS(0x09e66c, 0x10a)
MAC_ADDRESS(0x0c3af4, 0x2c0)
DC_LOC(103, 41)
int executive::DoDialog(baseManager* newDialog)
{
    executive localExec;
    const int managerCapacity = 20;
    baseManager* inst[managerCapacity];
    baseManager* prev[managerCapacity];
    baseManager* next[managerCapacity];
    baseManager* m;
    int count = 0;
    int i;

    m = headManager;
    while (m) {
        inst[count] = m;
        prev[count] = m->prevManager;
        next[count] = m->nextManager;
        m = m->nextManager;
        count++;
    }
    if (AddManager(newDialog, APPEND_PRIORITY))
        ShutDown((*GameText)[GENERAL_TEXT_ADD_MANAGER_ERROR]);
    if (localExec.AddManager(gpMouseManager, APPEND_PRIORITY))
        ShutDown((*GameText)[GENERAL_TEXT_ADD_MANAGER_ERROR]);
    if (localExec.AddManager(gpWindowManager, APPEND_PRIORITY))
        ShutDown((*GameText)[GENERAL_TEXT_ADD_MANAGER_ERROR]);
    if (localExec.AddManager(newDialog, APPEND_PRIORITY))
        ShutDown((*GameText)[GENERAL_TEXT_ADD_MANAGER_ERROR]);
    localExec.MainLoop();
    RemoveManager(newDialog);
    for (i = 0; i < count; i++) {
        inst[i]->prevManager = prev[i];
        inst[i]->nextManager = next[i];
    }
    return localExec.dialogReturn;
}

// A priority of -1 appends the manager. For equal priorities, existing
// managers receive messages first.
VA(0x004b0b20, 0xCB)
DC_ADDRESS(0x09e778, 0xc0)
MAC_ADDRESS(0x0c3db4, 0x14c)
OD_ADDRESS(0x52c300, 0x142)
DC_LOC(147, 60)
int executive::AddManager(baseManager* newManager, int newPriority)
{
    if (!newManager)
        return 3;
    if (newPriority == APPEND_PRIORITY) {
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

VA(0x004b0bf0, 0x79)
DC_ADDRESS(0x09e838, 0x60)
MAC_ADDRESS(0x0c3f00, 0xc8)
OD_ADDRESS(0x52c4a0, 0xc9)
DC_LOC(219, 45)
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

// Keep the adventure screen alive during a nested manager call. Other
// managers close and reopen. Only a normal return redraws the map.
VA(0x004b0c70, 0x1D0)
DC_ADDRESS(0x09e898, 0x118)
MAC_ADDRESS(0x0c3fc8, 0x258)
OD_ADDRESS(0x52c5a0, 0x243)
DC_LOC(268, 55)
void executive::CallManager(baseManager* newManager)
{
    baseManager* saved = currentManager;

    try {
        if (saved == gpAdvManager) {
            gpAdvManager->status = baseManager::STATUS_SUSPENDED;
            gpAdvManager->advWindow->Sleep(true);
            gpAdvManager->bHeroLogoShowing = 0;
        } else {
            RemoveManager(currentManager);
        }
        try {
            if (AddManager(newManager, APPEND_PRIORITY))
                ShutDown((*GameText)[GENERAL_TEXT_ADD_MANAGER_ERROR]);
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
                gpAdvManager->advWindow->Sleep(false);
            } else {
                if (AddManager(saved, APPEND_PRIORITY))
                    ShutDown((*GameText)[GENERAL_TEXT_ADD_MANAGER_ERROR]);
            }
            throw;
        }
        if (saved == gpAdvManager) {
            gpAdvManager->status = baseManager::STATUS_ACTIVE;
            gpAdvManager->advWindow->Sleep(false);
            gpAdvManager->RedrawAdvScreen(true, false);
            KBChangeMenu(gDefaultMenu);
            gpAdvManager->ForceNewHover();
            gpAdvManager->OverrideBottomView(
                advManager::BVTYPE_NONE, advManager::BOTTOM_VIEW_DEFAULT_TIME);
            if (gpWindowManager->isWaitingForFadeIn)
                gpWindowManager->FadeScreen(FADE_FROM_BLACK, DEFAULT_FADE_SPEED, false);
        } else {
            if (AddManager(saved, APPEND_PRIORITY))
                ShutDown((*GameText)[GENERAL_TEXT_ADD_MANAGER_ERROR]);
        }
    } catch (...) {
        currentManager = saved;
        throw;
    }
    currentManager = saved;
}

VA(0x004b0e40, 0xF5)
DC_ADDRESS(0x09e9b0, 0x130)
MAC_ADDRESS(0x0c4220, 0x198)
DC_LOC(340, 84)
void executive::MainLoop()
{
    message execMessage;
    int done = 0;
    int dispatch = 1;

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
                                    done++;
                                    break;
                                case EXECUTIVE_COMMAND_RETURN_RESULT:
                                    dialogReturn = execMessage.extra;
                                    done++;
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
