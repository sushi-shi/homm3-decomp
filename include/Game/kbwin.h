#ifndef HOMM3_KBWIN_H
#define HOMM3_KBWIN_H

#include "fixed_ints.h"
#include "platform.h"

#include "struct.h"

void AppExit();
void Process1WindowsMessage();
void KBChangeMenu(HMENU newMenu);
void SetNoDialogMenus(i32 bEnabled);
LRESULT AppCommand(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

// The menu and the F1 and F4 shortcuts use the same commands.
enum KbWinMenuCommand {
    KBWIN_MENU_FULLSCREEN = 0x9c49,
    KBWIN_MENU_HELP = 0x9c74,
    KBWIN_MENU_ABOUT = 0x9c75
};

// SetMenus chooses the flag for normal play or the setup dialog.
struct SMenuEnableStatus {
    u32 m_command;
    u8 m_normalEnabled;
    u8 m_setupEnabled;
};

// Four commands and a fallback row for everything else.
enum { KBWIN_MENU_ENTRY_COUNT = 5 };

extern HWND hwndApp;
extern HINSTANCE hInstApp;
extern bool insideProcessMessage;
extern HMENU hmnuCurrent;
extern HMENU hmnuApp;
extern i32 gbNoDialogMenusOn;
extern i32 gbRemoteOn;
extern HMENU gDefaultMenu;
extern HMENU gCombatMenu;
extern i32 gbCheatMenus;
extern i32 gbInSetupDialog;

extern char g_windowClassName[];
extern char g_windowTitle[];
extern HANDLE gEventHandle;
extern i32 giLimitPlayer;
extern char gcCommandLine[61];
extern LONG lTemp;
extern RECT rcTemp;
extern i32 gbClosingApp;
extern bool bInShutDown;
extern bool bWasInactive;
extern bool g_musicWasPlaying;
extern SMenuEnableStatus g_menuEnableStatus[KBWIN_MENU_ENTRY_COUNT];

// The Windows hook is empty. The hero window still calls it.
void InitVideo();

#endif
