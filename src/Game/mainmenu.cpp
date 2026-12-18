// Retail contribution (inside the lodfile->mapcell gap 0xfac34..0xfbf90):
//   terrain.h $E head 0xfaeb0..0xfb29f (12 bitset<10> init/atexit thunks, excluded
//   class), then 5 real rows 0xfb2a0..0xfbb94; mapcell's own $E head follows at
//   0xfbba0. The row at 0xfac40 is NOT mainmenu: it is lodfile's STL-COMDAT tail
//   (vector<LODEntry> insert, 32-byte elements, sole caller LODFile::open).
// VideomodeChoice (5 DC rows, 0xea9b0..0xeb370) has no retail slot: the retail
//   contribution is fully accounted for and its non-COMDAT globals would have to
//   sit in this run -> DC-port-only class; recorded unlocated, not forced.
#include "va.h"
#include "text.h"

// DC S_LPROC32: TU-local. Declared before the header so the friend binds to it.
struct message;
static int MainMenuHandler(message& msg);
#include "mainmenu.h"

#include "button.h"
#include "dxplay.h"
#include "exec.h"
#include "gametypewindow.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "remote.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "terrain.h"
#include "widget.h"
#include "winmgr.h"

// The open main menu: the constructor sets it, the destructor clears it.
// Dreamcast's `mainMenu` is a global of kb.obj; retail's cell is this
// object's and walks between the Swamp and Subterranean masks, where
// `mainMenu` (295) cannot.
//
// Evidence: the HD Edition exports this pointer as MainMenu, set and
// cleared by TMainMenu's constructor and destructor and read by
// MainMenuHandler; its bucket (717) walks between the two masks.
DATA(0x00699660) static TMainMenu* MainMenu;
// Set after the one-time missing-CD notice has been shown. The constructor
// uses it only as the persistent suppression latch; the disk-space check has
// its own static local in MainMenuHandler.
// Defined with a zero, as is g_lobbyLaunchTime behind it: retail lays both
// out behind mainmenu's walk-ordered .bss in this order
// (docs/vc6/data-layout.md); Dreamcast's mainmenu.cpp keeps bShowedMessage
// in .data.
DATA(0x00699674) static bool bShowedMessage = false;
// The lobby-launch timestamp: the constructor stamps it when the game was
// started from a lobby, and MainMenuHandler starts a new game once ten
// seconds have elapsed since then. Project spelling (was
// g_lastDiskSpaceCheck; no native name).
DATA(0x00699678) static unsigned long g_lobbyLaunchTime = 0;

DATA(0x0063ff28)
static const TMainMenuButtonRect g_mainMenuButtonRects[5] = {
    {540,  10, 207, 121},
    {532, 132, 226, 120},
    {524, 251, 239, 106},
    {557, 359, 173, 110},
    {586, 469, 114, 102}
};

VA(0x004fb2a0, 0x385)
DC_ADDRESS(0x0ea2ec, 0x28c)
MAC_ADDRESS(0x11c674, 0x550)
OD_ADDRESS(0x5a0af0, 0x3b9)
DC_LOC(66, 44)
TMainMenu::TMainMenu()
    : heroWindow(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, 0)
{
    MainMenu = this;
    bShowCDMessage = gbNoCDRom && !bShowedMessage;

    Widgets.reserve(NWIDGETS);
    Widgets.push_back(new button(
        g_mainMenuButtonRects[0].m_x, g_mainMenuButtonRects[0].m_y,
        g_mainMenuButtonRects[0].m_width, g_mainMenuButtonRects[0].m_height,
        NEW_GAME_ID, "mmenung.def", 0, 1, false, 49, 2));
    Widgets.push_back(new button(
        g_mainMenuButtonRects[1].m_x, g_mainMenuButtonRects[1].m_y,
        g_mainMenuButtonRects[1].m_width, g_mainMenuButtonRects[1].m_height,
        LOAD_GAME_ID, "mmenulg.def", 0, 1, false, 38, 2));
    Widgets.push_back(new button(
        g_mainMenuButtonRects[2].m_x, g_mainMenuButtonRects[2].m_y,
        g_mainMenuButtonRects[2].m_width, g_mainMenuButtonRects[2].m_height,
        HIGH_SCORE_ID, "mmenuhs.def", 0, 1, false, 35, 2));
    Widgets.push_back(new button(
        g_mainMenuButtonRects[3].m_x, g_mainMenuButtonRects[3].m_y,
        g_mainMenuButtonRects[3].m_width, g_mainMenuButtonRects[3].m_height,
        CREDITS_ID, "mmenucr.def", 0, 1, false, 46, 2));
    Widgets.push_back(new button(
        g_mainMenuButtonRects[4].m_x, g_mainMenuButtonRects[4].m_y,
        g_mainMenuButtonRects[4].m_width, g_mainMenuButtonRects[4].m_height,
        QUIT_ID, "mmenuqt.def", 0, 1, false, 1, 2));

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    if (g_lobbyLaunched) {
        if (pDPlay && pDPlay->IsHost()) {
            // DC mainmenu.cpp:102/103 calls widget::hide at both sites.
            GetWidget(HIGH_SCORE_ID)->hide();
            GetWidget(CREDITS_ID)->hide();
        }
        g_lobbyLaunchTime = GameTime::Get();
    }
}

VA_COMPGEN(0x004fb630, 0x21, SCALAR_DELETING_DTOR, TMainMenu)

VA(0x004fb660, 0x75)
DC_ADDRESS(0x0ea578, 0x72)
MAC_ADDRESS(0x11cbc4, 0xb4)
OD_ADDRESS(0x5a0ff0, 0xb2)
DC_LOC(113, 7)
TMainMenu::~TMainMenu()
{
    MainMenu = NULL;
    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        delete *it;
    }
}

VA(0x004fb6e0, 0x2C)
DC_ADDRESS(0x0ea5ec, 0x2c)
MAC_ADDRESS(0x11cc78, 0x58)
DC_LOC(122, 4)
void TMainMenu::DoModal()
{
    gpSoundManager->StartMP3("MainMenu", 0, true);
    gpWindowManager->DoDialog(this, MainMenuHandler, 0);
}

// 90.0704 -> 93.1606: both CD-dialog arms pass format_string's temporary
// directly to NormalDialog; caching gpGeneralText or naming either
// std::string creates the wrong live ranges/stack slots.
// The wrong-edition arm (disc codes 5 and 6) comes first: retail's unwind map gives
// that arm's temporary EH state 0 and the generic arm's state 1, and Mac's
// specific-edition arm also precedes its generic warning (which on Mac
// passes the text without format_string). Adopting that order moved MAX
// 94.08 -> 93.48 (states and block layout agree).
// Mac 0x11ccf0..0x11cd28 guards two function-local statics around the two
// flag initializers: lastIMHoverID (-1), the flags, then check_disk_space
// (Dreamcast prints both names undecorated). Mac 0x11d058 switches on the
// widget command and leaves the declined quit with a break; its tail at
// 0x11d1d0..0x11d22c sets the exit flag on the lobby timeout and tests it
// again for the one end-dialog return. Dreamcast's only stack local,
// updatePlease (sp+0x33), is the redraw flag set at line 257 and read with
// VideoNeedsUpdate at 276; the exit flag is its r9 and has no recorded name.
// These forms are byte-identical to the earlier `confirmed` flag and
// early-return tail under VC6 (93.48%).
// The Chinese build's /Od handler compares hoverID directly. Without
// Complete's lever, Complete keeps both format_string temporaries in one
// slot ([ebp-0x20], frame 0x14) and drops both destructors' _Tidy zeroing
// stores, while this source gets two slots (frame 0x24), keeps the zeroing
// stores of the generic arm and caches zero in ESI. VC6 gives the last-created
// stack-memory local its own bin (docs/vc6/regalloc.md): any later local
// whose address is taken, such as a pointer or reference bound to helpID,
// hoverID, id or w, makes the two temporaries share and the function exact,
// with no other byte moving. Neither Dreamcast nor Mac shows such a local,
// so Complete's reference bound to hoverID is a lever (LEVER: eec66f3a9),
// not recovered source. With Mac's unformatted generic
// arm compiled for Mac, its frame (0xe0) and the one temporary's slot (0xa8)
// equal retail's, so the Mac build has no further memory local and the
// missing one is in Windows-only code. Not triggers: unused locals,
// the static locals, the address of a flag or of requiredEdition, named strings
// (90.3%), braces, else-if nesting (91.7%), a switch on the edition (86.5%),
// ternaries (78.4..91.6%), an inline const-reference dialog wrapper.
// FLAGGED FOR CLEANUP (accepted for 100%): the hoverRef reference bound to
// hoverID, the later address-taken local described above (93.48% without);
// the /Od SoD 3.1 body (0x5a1120) has no such local (frame 4 bytes smaller,
// hoverID compared directly). English SoD 3.0 (0x4fb980), 3.1 (0x4fc1c0)
// and 3.2 (0x4fbda0) have Complete's frame and instructions, so the plain
// source built the shared slot and nothing was added in Complete.
// Evidence: the /Od body stores dialogReturn before setting done in both the
// low-disk and the button arms.
VA(0x004fb710, 0x484)
DC_ADDRESS(0x0ea618, 0x398)
MAC_ADDRESS(0x11ccd0, 0x574)  // admitted row includes the jump table/padding; decoded body ends at +0x46d
DC_LOC(135, 165)
static int MainMenuHandler(message& msg)
{
    DATA(0x0067fa60) static int lastIMHoverID = -1;
    bool done = false;
    bool updatePlease = false;
    DATA(0x0067fa64) static bool check_disk_space = true;

    if (check_disk_space) {
        if (get_available_disk_space() < 5 * 1024 * 1024) {
            NormalDialog((*GameText)[GENERAL_TEXT_MAIN_MENU_LOW_DISK],
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            gpWindowManager->dialogReturn = TMainMenu::QUIT_ID;
            done = true;
        }
        check_disk_space = false;
    }

    if (MainMenu->bShowCDMessage && !done) {
        const char* requiredEdition = (*GameText)[GENERAL_TEXT_SHADOW_OF_DEATH];

        MainMenu->DrawWindow(true, heroWindow::MIN_WIDGET_ID,
                               heroWindow::MAX_WIDGET_ID);
        if (g_cdRomErr == CD_ROM_RESTORATION_OF_ERATHIA_DISC ||
            g_cdRomErr == CD_ROM_ARMAGEDDONS_BLADE_DISC) {
            const char* discEdition = g_cdRomErr == CD_ROM_RESTORATION_OF_ERATHIA_DISC
                ? (*GameText)[GENERAL_TEXT_RESTORATION_OF_ERATHIA]
                : (*GameText)[GENERAL_TEXT_ARMAGEDDONS_BLADE];
            NormalDialog(format_string(
                (*GameText)[GENERAL_TEXT_WRONG_CD_EDITION_FORMAT],
                discEdition, requiredEdition, requiredEdition,
                requiredEdition, requiredEdition).c_str(),
                1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else {
#if defined(HOMM3_TARGET_MAC)
            // Mac 0x11cec8..0x11cf10 passes the generic text unformatted.
            NormalDialog(
                (*GameText)[GENERAL_TEXT_CD_REQUIRED_GENERIC_FORMAT],
                1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
#else
            NormalDialog(format_string(
                (*GameText)[GENERAL_TEXT_CD_REQUIRED_GENERIC_FORMAT],
                requiredEdition, requiredEdition,
                requiredEdition, requiredEdition).c_str(),
                1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
#endif
        }
        bShowedMessage = true;
        MainMenu->bShowCDMessage = false;
    }

    PollSound();
    if (gpWindowManager->isWaitingForFadeIn)
        gpWindowManager->FadeScreen(0, 4, false);

    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
        if ((msg.codeX == widget::WIDGET_SELECT ||
             msg.codeX == widget::WIDGET_RIGHT_SELECT)) {
            int helpID;
            switch (msg.codeY) {
            case TMainMenu::NEW_GAME_ID:  helpID = 0; break;
            case TMainMenu::LOAD_GAME_ID: helpID = 1; break;
            case TMainMenu::HIGH_SCORE_ID: helpID = 2; break;
            case TMainMenu::CREDITS_ID: helpID = 3; break;
            case TMainMenu::QUIT_ID: helpID = 4; break;
            default: helpID = -1; break;
            }
            if (helpID >= 0 && !g_lobbyLaunched)
                NormalDialog(gMainMenuHelp[helpID].RightClick, 4, -1, -1,
                             -1, 0, -1, 0, -1, 0, -1, 0);
        }
    } else if (msg.id == MESSAGE_WIDGET) {
        if (msg.codeY < TMainMenu::NEW_GAME_ID ||
            msg.codeY > TMainMenu::QUIT_ID)
            return 0;

        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            if (msg.codeY == TMainMenu::QUIT_ID) {
                VideoPause();
                if (!g_lobbyLaunched) {
                    NormalDialog((*GameText)[GENERAL_TEXT_QUIT_PROMPT],
                                 2, -1, -1, -1, 0, -1, 0,
                                 -1, 0, -1, 0);
                    VideoResume();
                    if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT) {
                        done = false;
                        break;
                    }
                }
            }
            gpWindowManager->dialogReturn = msg.codeY;
            done = true;
            break;
        }
    } else if (msg.id == MESSAGE_MOUSE_MOVE) {
        int hoverID = MainMenu->findWidget(msg.mouseX, msg.mouseY);
        const int& hoverRef = hoverID;
        if (hoverRef != lastIMHoverID) {
            updatePlease = true;
            lastIMHoverID = hoverID;
            for (int id = TMainMenu::NEW_GAME_ID;
                 id <= TMainMenu::QUIT_ID; ++id) {
                widget* w = MainMenu->GetWidget(id);
                if (w)
                    w->send_message(widget::WIDGET_CLEAR_STATUS,
                                    widget::WIDGET_HIGHLIGHTED);
            }
            if (hoverID != -1) {
                MainMenu->GetWidget(hoverID)->send_message(
                    widget::WIDGET_SET_STATUS, widget::WIDGET_HIGHLIGHTED);
            }
        }
    }

    if (VideoNeedsUpdate() || updatePlease) {
        MainMenu->DrawWindow(false, TMainMenu::NEW_GAME_ID,
                               TMainMenu::QUIT_ID);
        gpWindowManager->UpdateScreen(520, 4, 250, 567);
        VideoDrawRects();
    }

    if (!done) {
        if (g_lobbyLaunched) {
            if (GameTime::ElapsedSince(g_lobbyLaunchTime) > 10000) {
                gpWindowManager->dialogReturn = TMainMenu::NEW_GAME_ID;
                done = true;
            }
        }
    }

    if (done) {
        msg.id = MESSAGE_WIDGET;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}
