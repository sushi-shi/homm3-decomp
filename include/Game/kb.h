#ifndef HOMM3_KB_H
#define HOMM3_KB_H

#include <string>
#include <vector>

#include "border.h"
#include "town.h"

class message;
class TDialogBox;
struct VictoryConditionStruct;
struct LossConditionStruct;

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

enum EMBType {
    NORMAL_DIALOG_DEFAULT = 1,
    NORMAL_DIALOG_YESNO = 2,
    NORMAL_DIALOG_ORDINAL_3 = 3,
    NORMAL_DIALOG_POPUP = 4,
    NORMAL_DIALOG_ORDINAL_5 = 5,
    NORMAL_DIALOG_ORDINAL_6 = 6,
    NORMAL_DIALOG_CHOOSE = 7,
    NORMAL_DIALOG_ORDINAL_8 = 8,
    NORMAL_DIALOG_ORDINAL_9 = 9,
    NORMAL_DIALOG_CHOOSE_OPTIONAL = 10
};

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
    type_dialog_icon icons[NORMAL_DIALOG_ICON_COUNT];
    EMBType iMBType;
    int iSpecial;
    int timeout;
};

// The normal-dialog rollover frame has one project-wide model.
class type_normal_dialog_frame : public coloredBorderFrame {
public:
    EGameResource m_resource;
    long m_qualifier;

    type_normal_dialog_frame(long _x, long _y, long _w, long _h, long _id,
                             EGameResource resource, long qualifier);
    virtual bool handle_click(bool down_click,
                                       bool right_click);
};

// homm2's KB timer array survives. Slot 2's name is the homm2 2.1 KB.h
// value.
enum EKbTimerSlots {
    GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT = 0,
    GLOBAL_BUTTON_REPEAT_TIMER_SLOT = 2
};

// GetTeamNames selects the natural-language conjunction only for a team of
// exactly two active players; larger teams use comma-separated forms.
enum EKbTeamNameCount {
    TEAM_NAMES_PAIR = 2
};

// HandleAppSpecificMenuCommands' command domain. Combat menu 113 supplies
// the captions for the three debug toggles. Both Complete and Collector's
// Edition end menu 113 at 47005. Command 47006 has its own empty arm in the
// Complete dispatch table.
enum EAppMenuCommand {
    APP_MENU_FORCE_VICTORY = 0x9c7b,
    APP_MENU_FORCE_DEFEAT = 0x9c7c,
    APP_MENU_TOGGLE_VIEW_ALL = 0x9c7e,
    APP_MENU_EXIT = 0x9ccc,
    APP_MENU_CHEAT_REVEAL = 0x9ccd,
    APP_MENU_CHEAT_MOVEMENT = 0x9cce,
    APP_MENU_CHEAT_RESOURCES = 0x9cd0,

    APP_MENU_ARMY_FIRST = 0xa028,
    APP_MENU_ARMY_LAST = 0xa0b9,
    APP_MENU_SECONDARY_FIRST = 0xa410,
    APP_MENU_SECONDARY_LAST = 0xa480,
    APP_MENU_ARTIFACT_FIRST = 0xafc8,
    APP_MENU_ARTIFACT_LAST = 0xb058,

    APP_MENU_COMBAT_DISABLE_SPELLCASTING_LIMIT = 0xb798,
    APP_MENU_COMBAT_DESTROY_OPPOSING_ARMY = 0xb799,
    APP_MENU_COMBAT_DESTROY_ACTING_ARMY = 0xb79a,
    APP_MENU_COMBAT_SHOW_HIDDEN_OBJECTS = 0xb79b,
    APP_MENU_COMBAT_SHOW_BLOCKED_HEXES = 0xb79c,
    APP_MENU_COMBAT_REBUILD_OBSTACLES = 0xb79d,
    APP_MENU_COMBAT_ORDINAL_B79E = 0xb79e,

    APP_MENU_SPELL_ALL = 0xb3b0,
    APP_MENU_SPELL_SCHOOL_FIRST = 0xb3b1,
    APP_MENU_SPELL_SCHOOL_SECOND = 0xb3b2,
    APP_MENU_SPELL_SCHOOL_THIRD = 0xb3b3,
    APP_MENU_SPELL_SCHOOL_FOURTH = 0xb3b4,
    APP_MENU_SPELL_LEVEL_BASE = 0xb3b4,
    APP_MENU_SPELL_LEVEL_ONE = 0xb3b5,
    APP_MENU_SPELL_LEVEL_TWO = 0xb3b6,
    APP_MENU_SPELL_LEVEL_THREE = 0xb3b7,
    APP_MENU_SPELL_LEVEL_FOUR = 0xb3b8,
    APP_MENU_SPELL_LEVEL_FIVE = 0xb3b9,
    APP_MENU_SPELL_LAST = 0xb415
};

enum EAppMenuConstant {
    APP_MENU_REVEAL_COORDINATE = 30,
    APP_MENU_REVEAL_RADIUS = 180,
    APP_MENU_MOVEMENT_BONUS = 299999,
    APP_MENU_RESOURCE_BONUS = 100,
    APP_MENU_GOLD_BONUS = 100000,
    APP_MENU_ARMY_QUANTITY = 5,
    APP_MENU_SPELL_POINTS = 999
};

enum ECheckEndGameForcedResult {
    END_GAME_FORCE_VICTORY = 1,
    END_GAME_FORCE_DEFEAT = 2
};

// The five columns of the end-of-game score sheet CongratsWait draws.
enum ECongratsColumn {
    CONGRATS_COLUMN_DAYS = 0,
    CONGRATS_COLUMN_BASE_SCORE = 1,
    CONGRATS_COLUMN_DIFFICULTY = 2,
    CONGRATS_COLUMN_SCORE = 3,
    CONGRATS_COLUMN_RANK = 4,
    CONGRATS_COLUMN_COUNT = 5
};

extern unsigned long glTimers[10];

// The complete linearization is ((z * height + y) * width + x), with
// 16-bit elements.
extern unsigned short* mapExtra;

// Every cell takes the return of the same one-argument loader and the
// name is the string that load passes, which fixes both the type and the
// identity. The hill fort constructor's per-slot count widget takes its
// y as `0x7c - font->height`, reading font+0x21, i.e. TFontSpec::height
// at font+0x1c+5.
class font;
// CreditsWait reads the scrolling text from Credits[0] and its closing line from
// Credits[1] and draws the latter with smallFont.
extern const char* Credits[];
// The last cell of the run (Calli10R.fnt): army::DrawToBuffer draws the
// troop-count box's number with it.
extern font* caligFont;
// The first cell of the run (tiny.fnt). CWaitForReadyPlayersDlg passes it
// to CAnimatedDlg::Setup.
extern font* tinyFont;
// The third cell of the run (medfont.fnt): the lobby window's panel
// titles draw with it.
extern font* medFont;
extern font* bigFont;

unsigned short GetMapExtra(int x, int y, int z);
unsigned short* GetMapExtraPtr(int x, int y, int z);

void ShutDown(const char* cInExitMessage);
void EarlyShutDownSystem();
void FileError(const char* cBuf);
extern float diffPercent[];
int HandleAppSpecificMenuCommands(int idItem);
void CleanUpMenus();
int GetNextHumanPlayer(int start);
void NormalDialog(const char* cText, int iMBType, int x, int y,
    int iResType1, int iResExtra1, int iResType2, int iResExtra2,
    int iSpecial, int iTimeout, int iResType3, int iResExtra3);
void NormalDialogTimeOut(const char* cText, int iMBType, int timeOut,
    int x, int y, int iResType1, int iResExtra1, int iResType2,
    int iResExtra2, int iSpecial, int iResType3, int iResExtra3);
void DoNormalDialog(TNormalDialogInfo dialog_info);
// NormalDialog sizes its info block through it before DoNormalDialog.
void CalculateNormalDialogSize(TNormalDialogInfo& dialog_info);
int EventWindowHandler(message& msg);
TDialogBox* GetCurrentNormalDialog();
void extended_dialog(const char* text,
    std::vector<type_dialog_resource>& resources,
    long x, long y, long timeout);
void __fastcall get_quickview_size(const char* text, int* width,
                                   int* height);
// kb.cpp bodies kbwin's WinMain / AppWndProc call. WinMain's first gate.
int EarlySetup();
int oldmain();
void CreditsWait();
void ShowCredits();
void LostGame();
extern int giTotalHighMem;
// The image-wide allocation-failure handler: every `new` site that
// null-checks its result calls it (67 B, no args, sprintf into gText
// then ShutDown). Arity and role both agree.
void MemError();
void HandleRemoteDeadPlayerExit(int iDPGamePos, bool showMsg);
int GameUnsaved();
void CheckEndGame(int bForceWin);
bool DisplayVCWinLoss(VictoryConditionStruct& VictoryCondition,
                      int& bGameWon, int& bGameLost, bool remoteCheck);
bool DisplayLCWinLoss(LossConditionStruct& LossCondition,
                      int& bGameWon, int& bGameLost, bool remoteCheck);
// PC-only zero-fill storage. The command-line initialization path clears
// this word and philAI::DoAI is its only reader.
extern int giLimitPlayer;
int TrueFalseDialogHandler(message* msg);

// kb.cpp's shared text scratch buffer.
extern char gText[];

// homm2 gbForegroundApp (KB.cpp) lineage: AppWndProc's WM_ACTIVATEAPP
// arm stores the activation byte here.
extern bool gbForegroundApp;

void IncProgressBar(bool bUpdate);
void ShowProgressBar();
void DrawProgressCount();
void UnloadProgressBar();
int NullHandler(message& msg);

#endif
