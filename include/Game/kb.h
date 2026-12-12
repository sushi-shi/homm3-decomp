#ifndef HOMM3_KB_H
#define HOMM3_KB_H

#include <string>
#include <vector>

#include "border.h"
#include "town.h"

struct message;
class TDialogBox;
struct VictoryConditionStruct;
struct LossConditionStruct;

// Dreamcast supplies the identity, member function roster, and the source
// order consumed by set(). Retail independently fixes the Complete layout:
// two four-byte selectors, two VC6 strings, then seven dwords. The paired
// position fields remain split until a shared point type with an eight-byte
// retail layout is admitted.
struct type_dialog_icon {
    EGameResource m_resource;
    long m_qualifier;
    std::string m_spriteName;
    std::string m_text;
    long m_spriteFrameIndex;
    long m_spriteX;
    long m_spriteY;
    long m_spriteHeight;
    long m_spriteWidth;
    long m_textX;
    long m_textY;
    long m_textHeight;
    long m_textWidth;

    void set(EGameResource _resource, long _qualifier);
};
SIZE(type_dialog_icon, 0x4c);

// Dreamcast CodeView publishes the five named members of EMBType. Complete's
// DoNormalDialog jump table proves that the domain stays dense through ten.
// 3, 5 and 6 take HoMM2's KB.h names, which the arms bear out: 3 is OK beside
// Cancel, 5 a centred OK and 6 a centred Cancel, both run under WaitHandler
// (ExitNormalDialog answers 5 with OK). 8 and 9 have no arm and keep ordinal
// placeholders.
enum EMBType {
    NORMAL_DIALOG_DEFAULT = 1,
    NORMAL_DIALOG_YESNO = 2,
    NORMAL_DIALOG_OK_CANCEL = 3,
    NORMAL_DIALOG_POPUP = 4,
    NORMAL_DIALOG_WAIT_OK = 5,
    NORMAL_DIALOG_WAIT_CANCEL = 6,
    NORMAL_DIALOG_CHOOSE = 7,
    NORMAL_DIALOG_ORDINAL_8 = 8,
    NORMAL_DIALOG_ORDINAL_9 = 9,
    NORMAL_DIALOG_CHOOSE_OPTIONAL = 10
};

// Dreamcast supplies the record identity, all shared members and the array
// count. Complete adds text_expansion between the text rectangle and icons;
// retail's by-value DoNormalDialog ABI fixes every translated VC6 offset and
// the final 0x2a0 extent. The special members are intentionally implicit:
// CodeView marks them compiler-generated, and retail expands this aggregate's
// teardown while retaining type_dialog_icon's element destructor boundary.
struct TNormalDialogInfo {
    // Two rows of four icons at most (CalculateNormalDialogSize).
    enum { NORMAL_DIALOG_ICON_COUNT = 8 };

    std::string dialog_text;
    int x;
    int y;
    int width;
    int height;
    int text_widget_x;
    int text_widget_y;
    int text_widget_width;
    int text_widget_height;
    bool m_textExpansion;
    // The compiler supplies the three-byte alignment gap before icons.
    // Retail's implicit record copy skips it on both x86 and PowerPC.
    type_dialog_icon icons[NORMAL_DIALOG_ICON_COUNT];
    EMBType iMBType;
    int iSpecial;
    int timeout;
};
SIZE(TNormalDialogInfo, 0x2a0);

// The normal-dialog rollover frame has one canonical project-wide model.
// Retail's inlined constructor proves the base extent, derived vtable store
// and the two four-byte tail members.
class type_normal_dialog_frame : public coloredBorderFrame {
public:
    EGameResource m_resource;
    long m_qualifier;

    type_normal_dialog_frame(long _x, long _y, long _w, long _h, long _id,
                             EGameResource resource, long qualifier);
    virtual bool handle_click(bool down_click,
                                       bool right_click);
};
SIZE(type_normal_dialog_frame, 0x40);

// The six constant groups below (timer slots, the two-team count, the app
// menu commands and amounts, CheckEndGame's forced result, the congrats
// columns) are this project's names for literals: no Dreamcast, Loki, HD or
// Mac record has an enum for any of them, every parameter and field they
// meet is a plain int, and the menu commands are Developer Studio resource
// ids (ID_ range 40001..). They are macros, as the original resource.h ids
// and constants were, so they add no symbols: as enums they were 56 front-end
// handles (enum 1 + 1 per member) ahead of gText that the original kb.h did
// not have (2026-12-11, lane OT3: every game and h3maped rmg row unchanged
// but oldmain, 93.59 -> 93.79; the TCampaignBrief constructor's gText note
// is in campaignbrief.cpp).

// homm2's KB timer array survives (DC glTimers: unsigned long[10];
// retail base 0x698998 - button::Select stores slot 2 at 0x6989a0).
// Slot 2's name is the homm2 2.1 KB.h value. UpdateScreen independently
// proves slot 0's adventure-animation role from retail.
#define GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT 0
#define GLOBAL_BUTTON_REPEAT_TIMER_SLOT 2

// GetTeamNames selects the natural-language conjunction only for a team of
// exactly two active players; larger teams use comma-separated forms.
#define TEAM_NAMES_PAIR 2

// HandleAppSpecificMenuCommands' command domain. The shared names and values
// come from the original HoMM2 source lineage; Complete retail independently
// proves every retained value through its two jump tables and four range
// guards. Combat menu 113 supplies the captions for the three debug toggles.
// Both Complete and Collector's Edition end menu 113 at 47005. Command
// 47006 has its own empty arm in the Complete dispatch table.
#define APP_MENU_FORCE_VICTORY 0x9c7b
#define APP_MENU_FORCE_DEFEAT 0x9c7c
#define APP_MENU_TOGGLE_VIEW_ALL 0x9c7e
#define APP_MENU_EXIT 0x9ccc
#define APP_MENU_CHEAT_REVEAL 0x9ccd
#define APP_MENU_CHEAT_MOVEMENT 0x9cce
#define APP_MENU_CHEAT_RESOURCES 0x9cd0

#define APP_MENU_ARMY_FIRST 0xa028
#define APP_MENU_ARMY_LAST 0xa0b9
#define APP_MENU_SECONDARY_FIRST 0xa410
#define APP_MENU_SECONDARY_LAST 0xa480
#define APP_MENU_ARTIFACT_FIRST 0xafc8
#define APP_MENU_ARTIFACT_LAST 0xb058

#define APP_MENU_COMBAT_DISABLE_SPELLCASTING_LIMIT 0xb798
#define APP_MENU_COMBAT_DESTROY_OPPOSING_ARMY 0xb799
#define APP_MENU_COMBAT_DESTROY_ACTING_ARMY 0xb79a
#define APP_MENU_COMBAT_SHOW_HIDDEN_OBJECTS 0xb79b
#define APP_MENU_COMBAT_SHOW_BLOCKED_HEXES 0xb79c
#define APP_MENU_COMBAT_REBUILD_OBSTACLES 0xb79d
#define APP_MENU_COMBAT_ORDINAL_B79E 0xb79e

#define APP_MENU_SPELL_ALL 0xb3b0
#define APP_MENU_SPELL_SCHOOL_FIRST 0xb3b1
#define APP_MENU_SPELL_SCHOOL_SECOND 0xb3b2
#define APP_MENU_SPELL_SCHOOL_THIRD 0xb3b3
#define APP_MENU_SPELL_SCHOOL_FOURTH 0xb3b4
#define APP_MENU_SPELL_LEVEL_BASE 0xb3b4
#define APP_MENU_SPELL_LEVEL_ONE 0xb3b5
#define APP_MENU_SPELL_LEVEL_TWO 0xb3b6
#define APP_MENU_SPELL_LEVEL_THREE 0xb3b7
#define APP_MENU_SPELL_LEVEL_FOUR 0xb3b8
#define APP_MENU_SPELL_LEVEL_FIVE 0xb3b9
#define APP_MENU_SPELL_LAST 0xb415

#define APP_MENU_REVEAL_COORDINATE 30
#define APP_MENU_REVEAL_RADIUS 180
#define APP_MENU_MOVEMENT_BONUS 299999
#define APP_MENU_RESOURCE_BONUS 100
#define APP_MENU_GOLD_BONUS 100000
#define APP_MENU_ARMY_QUANTITY 5
#define APP_MENU_SPELL_POINTS 999

#define END_GAME_FORCE_VICTORY 1
#define END_GAME_FORCE_DEFEAT 2

// The five columns of the end-of-game score sheet CongratsWait draws.
// Retail dispatches the value line through a five-entry jump table on the
// column ordinal, and each arm is what names the column: the calendar day
// count, the base map score, the difficulty row from the ARRAYTXT table,
// the rated final score, and the rank string ShowCongrats formats.
#define CONGRATS_COLUMN_DAYS 0
#define CONGRATS_COLUMN_BASE_SCORE 1
#define CONGRATS_COLUMN_DIFFICULTY 2
#define CONGRATS_COLUMN_SCORE 3
#define CONGRATS_COLUMN_RANK 4
#define CONGRATS_COLUMN_COUNT 5

DATA(0x00698998) extern unsigned long glTimers[10];

// Retail .bss pointer cell used by both map-extra accessors. The complete
// linearization is ((z * height + y) * width + x), with 16-bit elements.
extern unsigned short* mapExtra;

// The shared fonts oldmain (0x4ee3e0) loads by name and ShutDown
// (0x4f3690) releases through the resource vtable, in retail's own .bss
// order: 0x698a04 tiny.fnt, 0x698a08 smalfont.fnt, 0x698a0c medfont.fnt,
// 0x698a10 bigfont.fnt, 0x698a14 Calli10R.fnt. Every cell takes the
// return of the same one-argument loader and the name is the string that
// load passes, which fixes both the type and the identity; ShutDown's
// `mov edx,[cell] / call [edx+4]` teardown independently proves they are
// resource pointers. The hill fort constructor's per-slot count widget
// takes its y as `0x7c - font->height`, reading font+0x21, i.e.
// TFontSpec::height at font+0x1c+5.
class font;
// CreditsWait reads the scrolling text from Credits[0] and its closing line
// from Credits[1] (retail .bss 0x6a7700 / 0x6a7704, defined in text.cpp)
// and draws the latter with smallFont (.bss 0x698a08, one of the fonts ShutDown disposes).
extern const char* Credits[];
// The last cell of the run (Calli10R.fnt): army::DrawToBuffer (0x43e140)
// draws the troop-count box's number with it.
extern font* caligFont;
// The first cell of the run (tiny.fnt). CWaitForReadyPlayersDlg passes it
// to CAnimatedDlg::Setup.
extern font* tinyFont;
// The third cell of the run (medfont.fnt): the lobby window's panel
// titles (TSingleSelectionWindow::Update, 0x584550) draw with it.
extern font* medFont;
extern font* bigFont;

unsigned short GetMapExtra(int x, int y, int z);
unsigned short* GetMapExtraPtr(int x, int y, int z);

// Live prototypes (claimed kb.cpp bodies; called from kbwin's
// AppCommand and exec's DoDialog).
void ShutDown(const char* cInExitMessage);               // 0x4f3690
// Dreamcast kb.cpp:4187 tears the CD/serial layer down; Complete's body
// is EMPTY - executive::ShutDownSystem's call lands on the image-wide
// `ret` at 0x5bc690 that /OPT:ICF folded every empty function onto.
void EarlyShutDownSystem();
void FileError(const char* cBuf);                        // 0x4f3a60
// The five .rdata score multipliers game::get_map_score indexes with
// setup.difficulty; kb.cpp owns the definition.
DATA(0x0067f558) extern float diffPercent[];
int HandleAppSpecificMenuCommands(int idItem);           // 0x4f4350
void CleanUpMenus();                                     // 0x4f4b50
int GetNextHumanPlayer(int start);                       // 0x4f4ba0
void NormalDialog(const char* cText, int iMBType, int x, int y,
    int iResType1, int iResExtra1, int iResType2, int iResExtra2,
    int iSpecial, int iTimeout, int iResType3, int iResExtra3);  // 0x4f6570
void NormalDialogTimeOut(const char* cText, int iMBType, int timeOut,
    int x, int y, int iResType1, int iResExtra1, int iResType2,
    int iResExtra2, int iSpecial, int iResType3, int iResExtra3); // 0x4f6530
void DoNormalDialog(TNormalDialogInfo dialog_info);              // 0x4f6990
// DC kb.cpp:5385 (dc 0xe5960); retail 0x4f5d80 (1,296 B), claimed in kb.cpp.
// NormalDialog sizes its info block through it before DoNormalDialog.
void CalculateNormalDialogSize(TNormalDialogInfo& dialog_info);
int EventWindowHandler(message& msg);
TDialogBox* GetCurrentNormalDialog();
void extended_dialog(const char* text,
    std::vector<type_dialog_resource>& resources,
    long x, long y, long timeout);
void __fastcall get_quickview_size(const char* text, int* width,
                                   int* height);                 // 0x4f62a0
// kb.cpp bodies kbwin's WinMain / AppWndProc call.
// WinMain's first gate. The retail row at 0x4ed650 is the Dreamcast
// EarlySetup - it guards on bEarlySetupDone, calls InitMainClasses,
// GetDesktopInfo, ReadPrefs/WritePrefs, ResourceManager::SetPath/Open and
// then the whole LoadGameData table run - NOT InitMainClasses, whose own
// body is the twelve manager `new`s at 0x4edb40.
int EarlySetup();                                        // 0x4ed650
int oldmain();
void CreditsWait();
void ShowCredits();
void LostGame();
// kb.obj's map-name buffer (Dreamcast kb.obj .bss): Complete's tutorial
// setup copies its selected filename here before loading the map header.
// Declared here, ahead of advmgr.h's gbBlackoutPlayer: retail's .bss (and
// Dreamcast's) holds gbBlackoutPlayer first in their shared bucket, the
// later entry.
extern char gMapName[256];
// Retail-only dword paired with the Dreamcast-named giHighMemBuffer in
// oldmain's low-debug-memory defaults. No surviving source symbol names it.
extern int giTotalHighMem;
// The image-wide allocation-failure handler: every `new` site that
// null-checks its result calls it (67 B at 0x4f42c0, no args, sprintf
// into gText then ShutDown). DC kb.obj MemError, dc 0xe44f0/64 B,
// kb.cpp:4168 - arity and role both agree.
void MemError();
void HandleRemoteDeadPlayerExit(int iDPGamePos, bool showMsg);
int GameUnsaved();                                       // 0x4f4310
void CheckEndGame(int bForceWin);                        // 0x4f2ce0
bool DisplayVCWinLoss(VictoryConditionStruct& VictoryCondition,
                      int& bGameWon, int& bGameLost, bool remoteCheck);
bool DisplayLCWinLoss(LossConditionStruct& LossCondition,
                      int& bGameWon, int& bGameLost, bool remoteCheck);
// PC-only zero-fill storage.  The command-line initialization path clears
// this word and philAI::DoAI is its only reader; no source symbol survives.
extern int giLimitPlayer;
int TrueFalseDialogHandler(message* msg);

// kb.cpp's shared text scratch buffer (.bss 0x6973d8 in kb's band;
// kbwin's WinMain sprintf's the already-running message into it,
// strip's DrawIcons the troop counts).
DATA(0x006973d8) extern char gText[768];

// homm2 gbForegroundApp (KB.cpp) lineage: AppWndProc's WM_ACTIVATEAPP
// arm stores the activation byte here (retail .data 0x6783d0, defined in
// kb.cpp; kbwin is the only known writer).
extern bool gbForegroundApp;

void IncProgressBar(bool bUpdate);
void ShowProgressBar();
void DrawProgressCount();
void UnloadProgressBar();
// kb.cpp:2270.
int NullHandler(message& msg);

#endif  /* HOMM3_KB_H */
