#include "va.h"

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

VA(0x004b0900, 0x10)
DC_ADDRESS(0x09e510, 0xe)
MAC_ADDRESS(0x0c3910, 0x18)
executive::executive()
{
    headManager = NULL;
    tailManager = NULL;
    currentManager = NULL;
    dialogReturn = 0;
}

// gpGeneralText is the canonical TTextResource loaded from genrltxt.txt.
VA(0x004b0910, 0x79)
DC_ADDRESS(0x09e520, 0x74)
MAC_ADDRESS(0x0c3928, 0xdc)
int executive::initSystem()
{
    if (gpInputManager->open(-1))
        shutDown(g_generalText->GetText(GENERAL_TEXT_INPUT_DEVICE_INITIALIZATION_ERROR));
    if (addManager(gpMouseManager, -1))
        shutDown(g_generalText->GetText(GENERAL_TEXT_MOUSE_INITIALIZATION_ERROR));
    if (addManager(gpWindowManager, -1))
        shutDown(g_generalText->GetText(GENERAL_TEXT_WINDOWS_INITIALIZATION_ERROR));
    return 0;
}

VA(0x004b0990, 0x78)
DC_ADDRESS(0x09e594, 0xd8)
MAC_ADDRESS(0x0c3a04, 0xf0)
void executive::shutDownSystem()
{
    g_shutDownDone = 1;
    gpSoundManager->close();
    earlyShutDownSystem();

    baseManager* thisManager = headManager;
    while (thisManager) {
        baseManager* nextManager = thisManager->nextManager;
        if (thisManager != gpWindowManager && thisManager != gpMouseManager)
            removeManager(thisManager);
        thisManager = nextManager;
    }
    if (gpWindowManager->status == baseManager::STATUS_ACTIVE)
        removeManager(gpWindowManager);
    if (gpMouseManager->status == baseManager::STATUS_ACTIVE)
        removeManager(gpMouseManager);
    gpInputManager->close();
}

VA(0x004b0a10, 0x10B)
DC_ADDRESS(0x09e66c, 0x10a)
MAC_ADDRESS(0x0c3af4, 0x2c0)
int executive::doDialog(baseManager* newDialog)
{
    executive dialogExec;
    baseManager* savedMgr[20];
    baseManager* savedPrev[20];
    baseManager* savedNext[20];
    baseManager* m;
    int count = 0;
    int i;

    for (m = headManager; m; count++) {
        savedMgr[count] = m;
        savedPrev[count] = m->prevManager;
        savedNext[count] = m->nextManager;
        m = m->nextManager;
    }
    if (addManager(newDialog, -1))
        shutDown(g_generalText->GetText(GENERAL_TEXT_ADD_MANAGER_ERROR));
    if (dialogExec.addManager(gpMouseManager, -1))
        shutDown(g_generalText->GetText(GENERAL_TEXT_ADD_MANAGER_ERROR));
    if (dialogExec.addManager(gpWindowManager, -1))
        shutDown(g_generalText->GetText(GENERAL_TEXT_ADD_MANAGER_ERROR));
    if (dialogExec.addManager(newDialog, -1))
        shutDown(g_generalText->GetText(GENERAL_TEXT_ADD_MANAGER_ERROR));
    dialogExec.mainLoop();
    removeManager(newDialog);
    for (i = 0; i < count; i++) {
        savedMgr[i]->prevManager = savedPrev[i];
        savedMgr[i]->nextManager = savedNext[i];
    }
    return dialogExec.dialogReturn;
}

VA(0x004b0b20, 0xCB)
DC_ADDRESS(0x09e778, 0xc0)
MAC_ADDRESS(0x0c3db4, 0x14c)
int executive::addManager(baseManager* newManager, int newPriority)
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
        if (newManager->open(newPriority))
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
void executive::removeManager(baseManager* killManager)
{
    if (!killManager)
        return;
    killManager->close();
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

VA(0x004b0c70, 0x1D0)
DC_ADDRESS(0x09e898, 0x118)
MAC_ADDRESS(0x0c3fc8, 0x258)
void executive::callManager(baseManager* newManager)
{
    baseManager* saved = currentManager;

    try {
        if (saved == gpAdvManager) {
            gpAdvManager->status = baseManager::STATUS_SUSPENDED;
            gpAdvManager->advWindow->sleepAllWidgets(1);
            gpAdvManager->m_heroLogoShowing = 0;
        } else {
            removeManager(currentManager);
        }
        try {
            if (addManager(newManager, -1))
                shutDown(g_generalText->GetText(GENERAL_TEXT_ADD_MANAGER_ERROR));
            try {
                mainLoop();
            } catch (...) {
                removeManager(newManager);
                throw;
            }
            removeManager(newManager);
        } catch (...) {
            if (saved == gpAdvManager) {
                gpAdvManager->status = baseManager::STATUS_ACTIVE;
                gpAdvManager->advWindow->sleepAllWidgets(0);
            } else {
                if (addManager(saved, -1))
                    shutDown(g_generalText->GetText(GENERAL_TEXT_ADD_MANAGER_ERROR));
            }
            throw;
        }
        if (saved == gpAdvManager) {
            gpAdvManager->status = baseManager::STATUS_ACTIVE;
            gpAdvManager->advWindow->sleepAllWidgets(0);
            gpAdvManager->redrawAdvScreen(1, 0);
            kbChangeMenu(gDefaultMenu);
            gpAdvManager->forceNewHover();
            gpAdvManager->overrideBottomView(
                advManager::BVTYPE_NONE, -1);
            if (gpWindowManager->isWaitingForFadeIn)
                gpWindowManager->fadeScreen(0, 4, 0);
        } else {
            if (addManager(saved, -1))
                shutDown(g_generalText->GetText(GENERAL_TEXT_ADD_MANAGER_ERROR));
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
void executive::mainLoop()
{
    message msg;
    int done = 0;
    int dispatch;

    if (!headManager)
        return;
    gpInputManager->flush();
    while (!done) {
        process1WindowsMessage();
        msg = gpInputManager->getEvent();
        dispatch = 1;
        currentManager = headManager;
        if (!currentManager)
            return;
        while (currentManager && dispatch && !done) {
            if (currentManager->status == baseManager::STATUS_ACTIVE
                    && (msg.id != MESSAGE_MOUSE_MOVE
                        || currentManager != gpWindowManager)) {
                switch (currentManager->main(msg)) {
                    case MESSAGE_DISPATCH_CONSUME:
                        dispatch = 0;
                        break;
                    case MESSAGE_DISPATCH_FORWARD:
                        if (msg.id & MESSAGE_EXECUTIVE) {
                            switch (msg.codeX) {
                                case EXECUTIVE_COMMAND_TERMINATE_LOOP:
                                    done = 1;
                                    break;
                                case EXECUTIVE_COMMAND_RETURN_RESULT:
                                    dialogReturn = msg.m_extra;
                                    done = 1;
                                    break;
                                case EXECUTIVE_COMMAND_REMOVE_MANAGER:
                                    removeManager(currentManager);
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
