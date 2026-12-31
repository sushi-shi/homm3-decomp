#ifndef HOMM3_KBWIN_H
#define HOMM3_KBWIN_H

#include "fixed_ints.h"
#include "platform.h"

#include "struct.h"
#include "Platform/Window.h"

void AppExit();
void Process1WindowsMessage();

// While one of these is in effect the message pump does not stop a minimised
// game: a movement drawn at 60 frames a second keeps its own time.
class TNoIdleWait {
public:
    explicit TNoIdleWait(bool inEffect = true) : m_inEffect(inEffect)
    {
        if (m_inEffect)
            ++s_count;
    }
    ~TNoIdleWait()
    {
        if (m_inEffect)
            --s_count;
    }
    static bool Any() { return s_count > 0; }

private:
    TNoIdleWait(const TNoIdleWait&) = delete;
    TNoIdleWait& operator=(const TNoIdleWait&) = delete;

    bool m_inEffect;
    static i32 s_count;
};

void KBChangeMenu(platform::Menu newMenu);
void SetNoDialogMenus(i32 bEnabled);
void AppCommand(i32 command);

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

extern bool insideProcessMessage;
extern platform::Menu hmnuCurrent;
extern platform::Menu hmnuApp;
extern i32 gbNoDialogMenusOn;
extern i32 gbRemoteOn;
extern platform::Menu gDefaultMenu;
extern platform::Menu gCombatMenu;
extern i32 gbCheatMenus;
extern i32 gbInSetupDialog;

extern const char szProductVersion[];
extern char szTitle[];
extern i32 giLimitPlayer;
extern char gcCommandLine[61];
extern i32 gbClosingApp;
extern bool bInShutDown;
extern bool bWasInactive;
extern bool g_musicWasPlaying;
extern SMenuEnableStatus gsMenuEnableStatus[KBWIN_MENU_ENTRY_COUNT];

#endif
