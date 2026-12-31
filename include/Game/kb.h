#ifndef HOMM3_KB_H
#define HOMM3_KB_H

#include <string>
#include <vector>

#include "fixed_ints.h"
#include "border.h"
#include "primaryskill.h"
#include "screen.h"
#include "town.h"

struct message;
struct VictoryConditionStruct;
struct LossConditionStruct;

// In pskill.def and pskil32.def the four primary skills come first.
enum EPrimaryIconFrame {
    PRIMARY_ICON_EXPERIENCE = kNumPrimarySkills,
    PRIMARY_ICON_MANA
};

// PSkil42.def shows the spell points in the place of Knowledge, and
// Knowledge last.
#define PSKIL42_KNOWLEDGE_FRAME 5

struct type_dialog_icon {
    EGameResource m_resource;
    i32 m_qualifier;
    std::string m_spriteName;
    std::string m_text;
    i32 m_spriteFrameIndex;
    i32 m_spriteX;
    i32 m_spriteY;
    i32 m_spriteHeight;
    i32 m_spriteWidth;
    i32 m_textX;
    i32 m_textY;
    i32 m_textHeight;
    i32 m_textWidth;

    void set(EGameResource _resource, i32 _qualifier);
    void fitText();
};

// Values 8 and 9 have no buttons. ExitNormalDialog returns Cancel
// for either.
enum EMBType {
    NORMAL_DIALOG_DEFAULT = 1,
    NORMAL_DIALOG_YESNO = 2,
    NORMAL_DIALOG_OK_CANCEL = 3,
    NORMAL_DIALOG_POPUP = 4,
    NORMAL_DIALOG_WAIT_OK = 5,
    NORMAL_DIALOG_WAIT_CANCEL = 6,
    NORMAL_DIALOG_CHOOSE = 7,
    NORMAL_DIALOG_CHOOSE_OPTIONAL = 10
};

// A treasure chest offers gold or experience. The dialog centers
// the word "or" between the two rewards.
#define NORMAL_DIALOG_NO_SPECIAL (-1)
#define NORMAL_DIALOG_SHOW_OR_TEXT 1

// For RES_EXPERIENCE the Tree of Knowledge displays a level instead of points.
#define DIALOG_ONE_LEVEL (-1)

#define DIALOG_TIMEOUT_MS 15000
#define SOLO_DIALOG_TIMEOUT_MS 2000
#define PLAYER_DEFEATED_TIMEOUT_MS 5000

// DoNormalDialog receives the entire record by value.
struct TNormalDialogInfo {
    // Two rows of four icons at most (CalculateNormalDialogSize).
    enum { NORMAL_DIALOG_ICON_COUNT = 8 };

    std::string dialog_text;
    i32 x;
    i32 y;
    i32 width;
    i32 height;
    i32 text_widget_x;
    i32 text_widget_y;
    i32 text_widget_width;
    i32 text_widget_height;
    bool m_useTextScroller;
    type_dialog_icon icons[NORMAL_DIALOG_ICON_COUNT];
    i32 iMBType;
    i32 iSpecial;
    i32 timeout;
};

// Each clickable icon frame keeps the resource and its qualifier.
class type_normal_dialog_frame : public coloredBorderFrame {
public:
    EGameResource m_resource;
    i32 m_qualifier;

    type_normal_dialog_frame(i32 _x, i32 _y, i32 _w, i32 _h, i32 _id,
                             EGameResource _resource, i32 _qualifier);
    virtual bool handle_click(bool down_click, bool right_click);
};

// GetTeamNames uses a separate conjunction for exactly two players.
#define TEAM_NAMES_PAIR 2

// The two pairs of MENU resources in heroes3.rc.
#define MENU_ADVENTURE 110
#define MENU_ADVENTURE_CHEATS 111
#define MENU_COMBAT 112
#define MENU_COMBAT_CHEATS 113

// HandleAppSpecificMenuCommands shares command IDs with HoMM2.
// Menu 113 supplies the combat captions through 47005. Command 47006
// has an empty dispatch arm and no matching menu item.
#define APP_MENU_FORCE_VICTORY 0x9c7b
#define APP_MENU_FORCE_DEFEAT 0x9c7c
#define APP_MENU_TOGGLE_VIEW_ALL 0x9c7e
#define APP_MENU_EXIT 0x9ccc
#define APP_MENU_CHEAT_REVEAL 0x9ccd
#define APP_MENU_CHEAT_MOVEMENT 0x9cce
#define APP_MENU_CHEAT_RESOURCES 0x9cd0

// The menu tests exclude each END value.
#define APP_MENU_ARMY_FIRST 0xa028
#define APP_MENU_ARMY_END 0xa0b9
#define APP_MENU_SECONDARY_FIRST 0xa410
#define APP_MENU_SECONDARY_END 0xa480
#define APP_MENU_ARTIFACT_FIRST 0xafc8
#define APP_MENU_ARTIFACT_END 0xb058

#define APP_MENU_COMBAT_DISABLE_SPELLCASTING_LIMIT 0xb798
#define APP_MENU_COMBAT_DESTROY_OPPOSING_ARMY 0xb799
#define APP_MENU_COMBAT_DESTROY_ACTING_ARMY 0xb79a
#define APP_MENU_COMBAT_SHOW_HIDDEN_OBJECTS 0xb79b
#define APP_MENU_COMBAT_SHOW_BLOCKED_HEXES 0xb79c
#define APP_MENU_COMBAT_REBUILD_OBSTACLES 0xb79d
#define APP_MENU_COMBAT_ORDINAL_B79E 0xb79e

// The school commands shift eSchoolAir through the four TSpellSchool
// bits in order. The level commands subtract the preceding ID so the
// first level is 1.
#define APP_MENU_SPELL_ALL 0xb3b0
#define APP_MENU_SPELL_SCHOOL_AIR 0xb3b1
#define APP_MENU_SPELL_SCHOOL_FIRE 0xb3b2
#define APP_MENU_SPELL_SCHOOL_WATER 0xb3b3
#define APP_MENU_SPELL_SCHOOL_EARTH 0xb3b4
#define APP_MENU_SPELL_LEVEL_BASE 0xb3b4
#define APP_MENU_SPELL_LEVEL_ONE 0xb3b5
#define APP_MENU_SPELL_LEVEL_TWO 0xb3b6
#define APP_MENU_SPELL_LEVEL_THREE 0xb3b7
#define APP_MENU_SPELL_LEVEL_FOUR 0xb3b8
#define APP_MENU_SPELL_LEVEL_FIVE 0xb3b9
#define APP_MENU_SPELL_END 0xb415

#define APP_MENU_REVEAL_COORDINATE 30
#define APP_MENU_REVEAL_RADIUS 180
#define APP_MENU_MOVEMENT_POINTS 299999
#define APP_MENU_ARMY_QUANTITY 5
// "game bug fixes extended.dll" (0x4F4ED3, 0x4F5093 and two more).
#define APP_MENU_ARMY_QUANTITY_ERA 100
#define APP_MENU_SPELL_POINTS_ERA 9999

// The menu and the typed cheats give the same resources and spell points.
#define CHEAT_RESOURCE_BONUS 100
#define CHEAT_GOLD_BONUS 100000
#define CHEAT_SPELL_POINTS 999

// Without ERA the typed cheats start at (0, 0) and the menu at (30, 30).
#define CHEAT_VISIBILITY_RADIUS 200

// CongratsWait draws these columns from left to right.
#define CONGRATS_COLUMN_DAYS 0
#define CONGRATS_COLUMN_BASE_SCORE 1
#define CONGRATS_COLUMN_DIFFICULTY 2
#define CONGRATS_COLUMN_SCORE 3
#define CONGRATS_COLUMN_RANK 4
#define CONGRATS_COLUMN_COUNT 5

// oldmain loads the shared fonts. ShutDown releases caligFont,
// bigFont and smallFont through the resource interface.
class font;

// DoCombat sets this while the interactive combat screen is open.
extern i32 gbInCombat;

// CreditsWait scrolls Credits[0] and uses Credits[1] for the last line.
extern const char* Credits[];
// Calli10R.fnt supplies the numbers under army portraits.
extern font* caligFont;
// The lobby's waiting screen uses tiny.fnt.
extern font* tinyFont;
// The selection window uses medfont.fnt for panel titles.
extern font* medFont;
extern font* bigFont;

void ShutDown(const char* cInExitMessage);
void EarlyShutDownSystem();
void FileError(const char* cBuf);
// game::get_map_score indexes the five multipliers by difficulty.
extern float diffPercent[];
void HandleAppSpecificMenuCommands(i32 idItem);
void CleanUpMenus();
i32 GetNextHumanPlayer(i32 start);
void CalculateNormalDialogSize(TNormalDialogInfo& dialog_info);
void DoNormalDialog(TNormalDialogInfo dialog_info);

// DIALOG_CENTER works independently on each axis. Each icon takes a resource
// and a qualifier, such as a creature and its count. The third pair
// comes after the special text and timeout.
// While a choice box of the HD edition is open, and in every box opened
// from it, a double click stands for Enter.
bool DoubleClickConfirmsDialog();

void NormalDialog(const char* cText, i32 iMBType,
    i32 x = DIALOG_CENTER, i32 y = DIALOG_CENTER,
    i32 iResType1 = const_no_resource, i32 iResExtra1 = 0,
    i32 iResType2 = const_no_resource, i32 iResExtra2 = 0,
    i32 iSpecial = NORMAL_DIALOG_NO_SPECIAL, i32 iTimeout = 0,
    i32 iResType3 = const_no_resource, i32 iResExtra3 = 0);
void NormalDialogTimeOut(const char* cText, i32 iMBType, i32 timeOut,
    i32 x = DIALOG_CENTER, i32 y = DIALOG_CENTER,
    i32 iResType1 = const_no_resource, i32 iResExtra1 = 0,
    i32 iResType2 = const_no_resource, i32 iResExtra2 = 0,
    i32 iSpecial = NORMAL_DIALOG_NO_SPECIAL,
    i32 iResType3 = const_no_resource, i32 iResExtra3 = 0);

void extended_dialog(const char* text,
    std::vector<type_dialog_resource>& resources,
    i32 x = DIALOG_CENTER, i32 y = DIALOG_CENTER, i32 timeout = 0);
void get_quickview_size(const char* text, i32* width, i32* height);
// WinMain calls EarlySetup to create the managers and load game data.
i32 EarlySetup();
i32 oldmain();
// The tutorial stores its map filename here before loading the header.
extern char gMapName[255];
// CheckMem sets this alongside giHighMemBuffer.
extern i32 giTotalHighMem;
// Report allocation failure through ShutDown.
void MemError();
void PlayerDead(i32 iWhichPlayer);
void HandleRemoteDeadPlayerExit(i32 iDPGamePos, bool showMsg);
i32 GameUnsaved();
bool DisplayVCWinLoss(VictoryConditionStruct& VictoryCondition,
                      i32& bGameWon, i32& bGameLost, bool remoteCheck);
bool DisplayLCWinLoss(LossConditionStruct& LossCondition,
                      i32& bGameWon, i32& bGameLost, bool remoteCheck);
i32 NormalDialogHandler(message& msg);
i32 EventWindowHandler(message& msg);
i32 TrueFalseDialogHandler(message& msg);

// Shared scratch space for formatted messages and troop counts.
extern char gText[768];

// AppEvent updates this flag when the window gains or loses the focus.
extern bool gbForegroundApp;

// A part of the background of the menus, at its place on the canvas.
void drawMenuBack(i32 x = 0, i32 y = 0, i32 w = LAYOUT_WIDTH, i32 h = LAYOUT_HEIGHT);
void IncProgressBar(bool bUpdate);
void ShowProgressBar();
void UnloadProgressBar();

i32 NullHandler(message& msg);

#endif
