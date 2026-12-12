#ifndef HOMM3_KBWIN_H
#define HOMM3_KBWIN_H

#include "platform.h"

#include "struct.h"

void AppExit();                         // 0x4f7fa0
void Process1WindowsMessage();          // 0x4f7fb0
void KBChangeMenu(HMENU newMenu);       // 0x4f8180, fastcall under /Gr
void SetNoDialogMenus(int bEnabled);     // 0x4f81e0, fastcall under /Gr
BOOL CALLBACK appAbout(HWND dialog, UINT message, WPARAM messageParam,
    LPARAM messageData);                // 0x4f8140
LRESULT AppCommand(HWND hwnd, UINT msg, WPARAM wParam,
    LPARAM lParam);                     // 0x4f8060, fastcall under /Gr

// The three surviving menu commands (homm2 kbwin.h values; homm3
// dropped the four window-size entries but kept the IDs, byte-proven
// by AppCommand's case values).
enum KbWinMenuCommand {
    KBWIN_MENU_FULLSCREEN = 0x9c49,
    KBWIN_MENU_HELP = 0x9c74,
    KBWIN_MENU_ABOUT = 0x9c75
};

// homm2 SMenuEnableStatus (KB_TYPES.h) minus its pack(1) reserved
// byte: retail's SetMenus scales the table index by 8 and reads the
// enable bytes at +4/+5, so the homm3 struct is naturally aligned.
struct SMenuEnableStatus {
    unsigned int m_command;
    unsigned char m_normalEnabled;
    unsigned char m_setupEnabled;
};

// Retail table 0x67f930..0x67f958 = 5 entries (homm2's
// MENU_ENABLE_STATUS_COUNT lineage; the four window-size rows are
// gone, a zero sentinel row leads).
enum { KBWIN_MENU_ENTRY_COUNT = 5 };

// kbwin globals (DC attests hwndApp; the rest are retail-only .bss
// slots named for their role - provisional).
extern HWND hwndApp;                    // 0x699600
extern HINSTANCE hInstApp;            // 0x6995b4
extern bool insideProcessMessage;    // 0x6995b8
extern HMENU hmnuCurrent;                  // 0x6995bc
extern HMENU hmnuApp;                // 0x699604
extern int gbNoDialogMenusOn;            // 0x699618
// The network-session latch: network initialization sets it and shutdown
// clears it; it gates message transmission and keeps the game from pausing
// when its window is deactivated.
extern int gbRemoteOn;                // 0x69954c
extern HMENU gDefaultMenu;                  // 0x6989e4 (CallManager's resume
                                        // arm restores it; name provisional)
// .bss 0x698a34, the /NWCGRAIL command-line switch (kb.cpp): InitVars and
// advManager::Open load the cheat menu pair 0x6f/0x71 instead of
// 0x6e/0x70 when it is set.
extern int gbCheatMenus;
extern HMENU gCombatMenu;                  // 0x6989e8 (dfltMenu's .bss
                                        // neighbour: kb's InitMainClasses
                                        // loads the pair, kb's CleanUpMenus
                                        // destroys the pair, and
                                        // advManager::Open /
                                        // combatManager::Open install it.
                                        // Name provisional)
extern int gbInSetupDialog;             // 0x6989d0 (homm2 name; selects the
                                        // setupEnabled column in SetMenus)
extern char g_windowClassName[];          // 0x67f820 WNDCLASSA::lpszClassName
extern char g_windowTitle[];              // 0x67f82c CreateWindowExA window title
extern HANDLE gEventHandle;              // 0x69960c (single-instance event)
// PC-only zero-fill storage.  The command-line initialization path clears
// this word and philAI::DoAI is its only reader; no source symbol survives.
extern int giLimitPlayer;
extern char gcCommandLine[61];          // 0x6995c0 (homm2 gcCommandLine)
extern LONG lTemp;            // 0x6995a8 (WM_MOVE style snapshot)
extern RECT rcTemp;             // 0x699598 GetWindowRect output
extern int gbClosingApp;                 // 0x6989fc (homm2 gbClosingApp)
extern bool bInShutDown;     // 0x699608 (WM_QUIT ShutDown guard;
                                        // name provisional)
extern bool bWasInactive;            // 0x699609 (system cursor shown while
                                        // switched away; name provisional)
extern bool g_musicWasPlaying;  // 0x699614 (deactivate latch; name
                                        // provisional)
extern SMenuEnableStatus g_menuEnableStatus[KBWIN_MENU_ENTRY_COUNT];
    // 0x67f930 (.data; homm2 kept the
                                        // table in KB.cpp - homm3 owner TU
                                        // unproven, defined in kbwin.cpp as
                                        // its only known consumer)

// The video bring-up hook. Retail's body is EMPTY - it ICF-folded onto the
// image's shared one-byte `ret` - but the CALL survives in
// heroWindowManager::Open.
void InitVideo();                                        // 0x5bc690 (ICF)

#endif  /* HOMM3_KBWIN_H */
