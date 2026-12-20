#ifndef HOMM3_KB_H
#define HOMM3_KB_H

#include <string>
#include <vector>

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

// Dreamcast names the icon and set(). CodeView 0x4750 is a forward
// declaration. Complete's 0x4c-byte record has two selectors, two
// strings and nine longs for the frame and the two rectangles.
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

// Values 8 and 9 have no buttons. ExitNormalDialog returns Cancel
// for either.
//
// Evidence: No native record names the modes. DEFAULT, YESNO, POPUP,
// CHOOSE and CHOOSE_OPTIONAL are NH3API's labels; the other three are
// ours. DoNormalDialog receives an int.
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

// Complete adds a flag for scrolling text before the eight icons.
// DoNormalDialog receives the entire record by value.
//
// Dreamcast type 0x4754 names the shared fields. Both compilers
// generate the copy and destruction operations.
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
    bool m_useTextScroller;
    // The compiler supplies the three-byte alignment gap before icons.
    // Retail's implicit record copy skips it on both x86 and PowerPC.
    type_dialog_icon icons[NORMAL_DIALOG_ICON_COUNT];
    int iMBType;
    int iSpecial;
    int timeout;
};
SIZE(TNormalDialogInfo, 0x2a0);

// Each clickable icon frame keeps the resource and its qualifier.
class type_normal_dialog_frame : public coloredBorderFrame {
public:
    EGameResource m_resource;
    long m_qualifier;

    type_normal_dialog_frame(long _x, long _y, long _w, long _h, long _id,
                             EGameResource _resource, long _qualifier);
    virtual bool handle_click(bool down_click, bool right_click);
};
SIZE(type_normal_dialog_frame, 0x40);

// Evidence: Developer Studio menu IDs were macros. Declaring these
// as enums changes the code generated for oldmain.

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

// The menu and the typed cheats give the same resources and spell points.
#define CHEAT_RESOURCE_BONUS 100
#define CHEAT_GOLD_BONUS 100000
#define CHEAT_SPELL_POINTS 999

// Typed cheats reveal or hide the map from (0, 0). The menu starts at (30, 30).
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
extern int gbInCombat;

// CreditsWait scrolls Credits[0] and uses Credits[1] for the last line.
extern const char* Credits[];
// Calli10R.fnt supplies the numbers under army portraits.
extern font* caligFont;
// The lobby's waiting screen uses tiny.fnt.
extern font* tinyFont;
// The selection window uses medfont.fnt for panel titles.
extern font* medFont;
extern font* bigFont;

void ShutDown(const char* cInExitMessage);               // 0x4f3690
// Dreamcast shuts down the CD and serial layer here. Complete keeps
// an empty hook called by executive::ShutDownSystem.
void EarlyShutDownSystem();
void FileError(const char* cBuf);                        // 0x4f3a60
// game::get_map_score indexes the five multipliers by difficulty.
DATA(0x0067f558) extern float diffPercent[];
int HandleAppSpecificMenuCommands(int idItem);           // 0x4f4350
void CleanUpMenus();                                     // 0x4f4b50
int GetNextHumanPlayer(int start);                       // 0x4f4ba0
void DoNormalDialog(TNormalDialogInfo dialog_info);      // 0x4f6990

// DIALOG_CENTER works independently on each axis. Each icon takes a resource
// and a qualifier, such as a creature and its count. The third pair
// comes after the special text and timeout.
//
// Evidence: The trailing defaults are inferred from the callers.
// Dreamcast records all twelve parameters of each function as given.
void NormalDialog(const char* cText, int iMBType,
    int x = DIALOG_CENTER, int y = DIALOG_CENTER,
    int iResType1 = const_no_resource, int iResExtra1 = 0,
    int iResType2 = const_no_resource, int iResExtra2 = 0,
    int iSpecial = NORMAL_DIALOG_NO_SPECIAL, int iTimeout = 0,
    int iResType3 = const_no_resource, int iResExtra3 = 0);  // 0x4f6570
void NormalDialogTimeOut(const char* cText, int iMBType, int timeOut,
    int x = DIALOG_CENTER, int y = DIALOG_CENTER,
    int iResType1 = const_no_resource, int iResExtra1 = 0,
    int iResType2 = const_no_resource, int iResExtra2 = 0,
    int iSpecial = NORMAL_DIALOG_NO_SPECIAL,
    int iResType3 = const_no_resource, int iResExtra3 = 0);  // 0x4f6530

void extended_dialog(const char* text,
    std::vector<type_dialog_resource>& resources,
    long x = DIALOG_CENTER, long y = DIALOG_CENTER, long timeout = 0);
void __fastcall get_quickview_size(const char* text, int* width,
                                   int* height);                 // 0x4f62a0
// WinMain calls EarlySetup to create the managers and load game data.
int EarlySetup();                                        // 0x4ed650
int oldmain();
// The tutorial stores its map filename here before loading the header.
//
// Evidence: This declaration precedes gbBlackoutPlayer in advmgr.h.
// Complete and Dreamcast place gbBlackoutPlayer first in their shared bucket.
extern char gMapName[255];
// CheckMem sets this alongside giHighMemBuffer.
extern int giTotalHighMem;
// Report allocation failure through ShutDown.
void MemError();
void HandleRemoteDeadPlayerExit(int iDPGamePos, bool showMsg);
int GameUnsaved();                                       // 0x4f4310
bool DisplayVCWinLoss(VictoryConditionStruct& VictoryCondition,
                      int& bGameWon, int& bGameLost, bool remoteCheck);
bool DisplayLCWinLoss(LossConditionStruct& LossCondition,
                      int& bGameWon, int& bGameLost, bool remoteCheck);
int NormalDialogHandler(message& msg);
int EventWindowHandler(message& msg);
int TrueFalseDialogHandler(message& msg);

// Shared scratch space for formatted messages and troop counts.
DATA(0x006973d8) extern char gText[768];

// AppWndProc updates this flag on WM_ACTIVATEAPP.
extern bool gbForegroundApp;

void IncProgressBar(bool bUpdate);
void ShowProgressBar();
void UnloadProgressBar();

int NullHandler(message& msg);

#endif  /* HOMM3_KB_H */
