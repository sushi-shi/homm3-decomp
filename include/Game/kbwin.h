#ifndef HOMM3_KBWIN_H
#define HOMM3_KBWIN_H

#include "platform.h"

#include "struct.h"

void AppExit();
void Process1WindowsMessage();
void KBChangeMenu(HMENU newMenu);
void SetNoDialogMenus(int bEnabled);
BOOL CALLBACK appAbout(HWND dialog, UINT message, WPARAM messageParam,
    LPARAM messageData);
LRESULT AppCommand(HWND window, UINT message, WPARAM messageParam,
    LPARAM messageData);

// The three surviving menu commands.
enum KbWinMenuCommand {
    KBWIN_MENU_FULLSCREEN = 0x9c49,
    KBWIN_MENU_HELP = 0x9c74,
    KBWIN_MENU_ABOUT = 0x9c75
};

// homm2 SMenuEnableStatus (KB_TYPES.h) minus its pack(1) reserved byte.
struct SMenuEnableStatus {
    unsigned int m_command;
    unsigned char m_normalEnabled;
    unsigned char m_setupEnabled;
};

enum { KBWIN_MENU_ENTRY_COUNT = 5 };

extern HWND hwndApp;
extern HINSTANCE hInstApp;
extern bool insideProcessMessage;
extern HMENU hmnuCurrent;
extern HMENU hmnuApp;
extern int gbNoDialogMenusOn;
// The network-session latch: network initialization sets it and shutdown
// clears it; it gates message transmission and keeps the game from pausing
// when its window is deactivated.
extern int gbRemoteOn;
extern HMENU gDefaultMenu;
                                        // arm restores it. Role wider than
                                        // that is unattested; ordinal name.
extern int gbCheatMenus;
extern HMENU gCombatMenu;
                                        // neighbour: kb's InitMainClasses
                                        // loads the pair, kb's CleanUpMenus
                                        // destroys the pair, and
                                        // advManager::Open /
                                        // combatManager::Open install it.
extern int gbInSetupDialog;
extern char g_windowClassName[];
extern char g_windowTitle[];
extern HANDLE gEventHandle;
extern char gcCommandLine[61];
extern LONG g_appWindowStyle;
extern RECT g_appWindowRect;
extern int gbClosingApp;
extern bool bInShutDown;
extern bool g_appDeactivated;
extern bool g_musicWasPlaying;
extern SMenuEnableStatus g_menuEnableStatus[KBWIN_MENU_ENTRY_COUNT];

// The video bring-up hook.
void InitVideo();

#endif
