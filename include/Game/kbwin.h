#ifndef HOMM3_KBWIN_H
#define HOMM3_KBWIN_H

#include "fixed_ints.h"
#include "platform.h"

#include "struct.h"
#include "Platform/Instance.h"
#include "Platform/Window.h"

void AppExit();
void Process1WindowsMessage();
void KBChangeMenu(platform::Menu newMenu);
void SetNoDialogMenus(i32 bEnabled);
i32 AppCommand(platform::WindowHandle hwnd, u32 msg, u32 wParam, i32 lParam);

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

extern platform::WindowHandle hwndApp;
extern platform::ProgramHandle hInstApp;
extern bool insideProcessMessage;
extern platform::Menu hmnuCurrent;
extern platform::Menu hmnuApp;
extern i32 gbNoDialogMenusOn;
extern i32 gbRemoteOn;
extern platform::Menu gDefaultMenu;
extern platform::Menu gCombatMenu;
extern i32 gbCheatMenus;
extern i32 gbInSetupDialog;

extern char szAppName[];
extern char szTitle[];
extern platform::Instance gEventHandle;
extern i32 giLimitPlayer;
extern char gcCommandLine[61];
extern i32 gbClosingApp;
extern bool bInShutDown;
extern bool bWasInactive;
extern bool g_musicWasPlaying;
extern SMenuEnableStatus gsMenuEnableStatus[KBWIN_MENU_ENTRY_COUNT];

// The program after its entry: WinMain on Windows, main elsewhere
// (src/Platform/Posix/Main.cpp). commandLine holds the arguments alone.
i32 AppMain(platform::ProgramHandle program, const char* commandLine);

// The Windows hook is empty. The hero window still calls it.
void InitVideo();

#endif
