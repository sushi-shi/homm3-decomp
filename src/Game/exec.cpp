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
#include "cmbtmgr.h"
#include "game.h"
#include "era.h"
#include "era_hooks.h"
#include "townmgr.h"
#include "era_repairs.h"
#include "era_rematch.h"
#include "era_before_battle.h"

executive::executive()
{
    headManager = NULL;
    tailManager = NULL;
    currentManager = NULL;
    dialogReturn = 0;
}

i32 executive::InitSystem()
{
    if (gpInputManager->Open(-1))
        ShutDown((*GameText)[GENERAL_TEXT_INPUT_DEVICE_INITIALIZATION_ERROR]);
    if (AddManager(gpMouseManager, APPEND_PRIORITY))
        ShutDown((*GameText)[GENERAL_TEXT_MOUSE_INITIALIZATION_ERROR]);
    if (AddManager(gpWindowManager, APPEND_PRIORITY))
        ShutDown((*GameText)[GENERAL_TEXT_WINDOWS_INITIALIZATION_ERROR]);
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

// The nested loop borrows the mouse and window managers. Save their
// links and those of the other managers before assembling its list.
i32 executive::DoDialog(baseManager* newDialog)
{
    executive localExec;
    const i32 managerCapacity = 20;
    baseManager* inst[managerCapacity];
    baseManager* prev[managerCapacity];
    baseManager* next[managerCapacity];
    baseManager* m;
    i32 count = 0;
    i32 i;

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
i32 executive::AddManager(baseManager* newManager, i32 newPriority)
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
            if (newManager == gpTownManager)
                Era::townScreenClosed(gpTownManager->currTown);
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
            if (newManager != gpCombatManager || (!Era::rematchAsked() && !Era::unseenBattle()))
                gpAdvManager->RedrawAdvScreen();
            KBChangeMenu(gDefaultMenu);
            gpAdvManager->ForceNewHover();
            gpAdvManager->OverrideBottomView(
                advManager::BVTYPE_NONE, advManager::BOTTOM_VIEW_DEFAULT_TIME);
            if (gpWindowManager->isWaitingForFadeIn)
                gpWindowManager->FadeScreen(FADE_FROM_BLACK, DEFAULT_FADE_SPEED, false);
        } else {
            // Demolition can start a battle from inside the town. Opening
            // the town again uses the site of that battle (0x4B09D0).
            if (saved && saved == gpTownManager && newManager == gpCombatManager && Era::plugins()) {
                const type_point point = gpCombatManager->GetMapPoint();
                const i32 id = gpGame->GetTownId(point.x, point.y, point.z);
                if (id >= 0)
                    gpTownManager->SetTown(gpGame->GetTown(id));
            }
            if (AddManager(saved, APPEND_PRIORITY))
                ShutDown((*GameText)[GENERAL_TEXT_ADD_MANAGER_ERROR]);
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
    i32 done = 0;
    i32 dispatch = 1;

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
