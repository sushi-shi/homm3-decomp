#ifndef HOMM3_TOWNMGR_H
#define HOMM3_TOWNMGR_H

#include "advmgr_popup.h"
#include "armygrp.h"
#include "basemgr.h"
#include "text.h"
#include "remote.h"
#include "terrain_type.h"

struct type_point;

void DoMapTavern(type_point point);

// The nine columns of the thieves' guild table, in the order
// SetupThievesGuild builds them and GetCategoryStats dispatches them.
enum EThievesGuildStat {
    TG_STAT_TOWNS = 0,
    TG_STAT_HEROES = 1,
    TG_STAT_GOLD = 2,
    TG_STAT_WOOD_ORE = 3,
    TG_STAT_RARE_RESOURCES = 4,
    TG_STAT_OBELISKS = 5,
    TG_STAT_ARTIFACTS = 6,
    TG_STAT_ARMY_STRENGTH = 7,
    TG_STAT_INCOME = 8
};

// The three states townManager::SetupMage sorts a mage-guild slot into
// before it drives the page's two widget runs.
enum EMageGuildSlotState {
    // The slot holds a real spell: its frame stays drawn and the scroll
    // takes that spell's icon.
    MAGE_SLOT_KNOWN = 0,
    // The guild reaches this slot but the town has not rolled a spell
    // into it - frame drawn on icon 1, scroll hidden.
    MAGE_SLOT_EMPTY = 1,
    // The slot is past this guild level's width: both runs hidden.
    MAGE_SLOT_ABSENT = 999
};

class armyGroup;
class Bitmap816;
class border;
class CSprite;
class garrison;
class hero;
class iconWidget;
class textWidget;
class town;
class TResourceDisplay;

// CycleOutline walks the band data out of it with an induction variable
// - is exactly TPalette16's resource head (0x1c) plus 2*i, which places
// that struct's backColors[31] at data[0..30]. (palette.h declares it.)
class TPalette16;

// One drawable object of the town panorama - a building, its outline
// and its hotspot.
class townObject {
public:
    // Draw's two hard-coded animation bands, both on the Dungeon's
    // EXTRA_0 sprite: the mage-guild-5 variant cycles frames 10..19 and
    // the plain one 0..9, so 10 is the lit band's first frame and 20 the
    // index it wraps at.
    enum EGuildFrameBand {
        GUILD_LIT_FIRST_FRAME = 10,
        GUILD_LIT_FRAME_END = 20
    };
    int numFrames;
    int currFrame;
    int x;
    int y;
    int w;
    int h;

    townObject(int iTownType, int iObjPos, const char* basename);
    int visible;
    int objId;
    CSprite* objIcon;
    Bitmap816* objOutline;
    Bitmap816* objHotspot;
    border* objBorder;
    // Declared here, DEFINED in townmgr.cpp
    // - the four members it tears down need border.h, csprite.h and
    // bitmap816.h complete, and none of them may enter this header.
    ~townObject();
    void Draw(int incFrame, bool drawHotspots);
    void DrawOutline();
    void DrawHotspot();
};

enum ETownCommand {
    TOWN_COMMAND_SELECT_SLOT = 0,
    TOWN_COMMAND_VIEW_ARMY = 1,
    TOWN_COMMAND_MERGE_ARMY = 2,
    TOWN_COMMAND_SWAP_ARMY = 3,
    TOWN_COMMAND_VIEW_HERO = 4,
    TOWN_COMMAND_SPLIT_ARMY = 5,
    TOWN_COMMAND_MOVE_HERO_TO_GARRISON = 7,
    TOWN_COMMAND_MOVE_HERO_FROM_GARRISON = 8,
    TOWN_COMMAND_SWAP_HEROES = 9
};

extern const signed char g_townBuildingDrawOrder[9][44];
// gTownBackgroundPrefix: the "%sBack.pcx" stem, one per faction -
// TBCs, TBRm, TBTw, TBIn, TBNc, TBDn, TBSt, TBFr, TBEl.
extern const char* const g_townBackgroundPrefix[9];
// gTownBuildingSprites: `[objId + type*44]` scaled by four - a
// char*[9][44] of the .def stem per faction and building (Castle's row
// starts TBCsmage, TBCsmag2, TBCsmag3, TBCsmag4, TBCsmag5, TBCstvrn).
extern const char* const g_townBuildingSprites[9][44];
// gTownMusic: the town page's MP3 per faction - CstleTown, Rampart,
// TowerTown, InfernoTown, necroTown, dungeon, StrongHold,
// FortressTown, ElemTown.
extern const char* const g_townMusic[9];

// The town screen's own window, and the one member of the family that is
// NOT a CAdvPopup.
class TTownScreenWindow : public heroWindow {
public:
    // The exit button's id is DIALOG_RETURN_CLOSE (winmgr.h): townManager
    // stores that value in dialogReturn to leave the screen and its
    // handlers switch on it.
    enum {
        // Widget 50: townManager::SetCommandAndText's 0x32 arm reads a
        // rollover cell for it - domain unresolved, neutral ordinal
        // name.
        TOWN_WIDGET_50_ID = 0x32,
        // The failed hotspot remap's sentinel: SetCommandAndText's
        // switch carries it as a real case, sharing the default's empty
        // line.
        TOWN_HOTSPOT_NONE = -1,
        // The build-cheat latch's domain (giDebugBuildingToBuild, drained by
        // Main): 100 = build everything the town may ever build; 0x37 is a
        // value past MAX_BUILDING_TYPE that Main's eligibility test admits
        // unconditionally.
        TOWN_CHEAT_BUILD_ALL = 100,
        TOWN_CHEAT_BUILD_EXTRA = 0x37
    };
    // The guild-count ladder SetupThievesGuild maps onto category
    // counts (2/4/6/8/9 rows for 1/2/3/4/5+ guilds), and the player
    // column bound its skip-disabled scan runs to.
    enum EThievesGuildCounts {
        GUILD_COUNT_2 = 2,
        GUILD_COUNT_3 = 3,
        GUILD_COUNT_4 = 4,
        GUILD_COUNT_5 = 5,
        GUILD_PLAYER_COLUMNS = 8
    };
    enum EWidgetIDs {
        CREST_ID = 100,
        TOWN_GARRISON_0_ID = 101,
        TOWN_GARRISON_1_ID = 102,
        TOWN_GARRISON_2_ID = 103,
        TOWN_GARRISON_3_ID = 104,
        TOWN_GARRISON_4_ID = 105,
        TOWN_GARRISON_5_ID = 106,
        TOWN_GARRISON_6_ID = 107,
        TOWN_GARRISON_0_TEXT_ID = 108,
        TOWN_GARRISON_1_TEXT_ID = 109,
        TOWN_GARRISON_2_TEXT_ID = 110,
        TOWN_GARRISON_3_TEXT_ID = 111,
        TOWN_GARRISON_4_TEXT_ID = 112,
        TOWN_GARRISON_5_TEXT_ID = 113,
        TOWN_GARRISON_6_TEXT_ID = 114,
        TOWN_GARRISON_0_SELECTOR_ID = 115,
        TOWN_GARRISON_1_SELECTOR_ID = 116,
        TOWN_GARRISON_2_SELECTOR_ID = 117,
        TOWN_GARRISON_3_SELECTOR_ID = 118,
        TOWN_GARRISON_4_SELECTOR_ID = 119,
        TOWN_GARRISON_5_SELECTOR_ID = 120,
        TOWN_GARRISON_6_SELECTOR_ID = 121,
        GARRISON_PORTRAIT_ID = 122,
        GARRISON_PORTRAIT_SELECTOR_ID = 123,
        PORTRAIT_ID = 124,
        VISITING_PORTRAIT_SELECTOR_ID = 125,
        HERO_ARMY_0_ID = 126,
        HERO_ARMY_1_ID = 127,
        HERO_ARMY_2_ID = 128,
        HERO_ARMY_3_ID = 129,
        HERO_ARMY_4_ID = 130,
        HERO_ARMY_5_ID = 131,
        HERO_ARMY_6_ID = 132,
        HERO_ARMY_0_TEXT_ID = 133,
        HERO_ARMY_1_TEXT_ID = 134,
        HERO_ARMY_2_TEXT_ID = 135,
        HERO_ARMY_3_TEXT_ID = 136,
        HERO_ARMY_4_TEXT_ID = 137,
        HERO_ARMY_5_TEXT_ID = 138,
        HERO_ARMY_6_TEXT_ID = 139,
        HERO_ARMY_0_SELECTOR_ID = 140,
        HERO_ARMY_1_SELECTOR_ID = 141,
        HERO_ARMY_2_SELECTOR_ID = 142,
        HERO_ARMY_3_SELECTOR_ID = 143,
        HERO_ARMY_4_SELECTOR_ID = 144,
        HERO_ARMY_5_SELECTOR_ID = 145,
        HERO_ARMY_6_SELECTOR_ID = 146,
        PANORAMA_ID = 147,
        TOWN_BOTTOM_ID = 148,
        TOWN_NAME_ID = 149,
        TOWN_PORTRAIT_ID = 150,
        TOWN_TEXT_ID = 151,
        TOWN_UP_ARROW_ID = 152,
        TOWN_DOWN_ARROW_ID = 153,
        DIVIDE_ID = 154,
        TOWN_0_ID = 155,
        TOWN_1_ID = 156,
        TOWN_2_ID = 157,
        HALL_ICON_ID = 158,
        CASTLE_ICON_ID = 159,
        INCOME_TEXT_ID = 160,
        CREST_ICONS = 161,
        HERO_ICONS = 162,
        SELECTOR_ID = 163,
        BONUS_0_ID = 164,
        BONUS_1_ID = 165,
        BONUS_2_ID = 166,
        BONUS_3_ID = 167,
        BONUS_4_ID = 168,
        BONUS_5_ID = 169,
        BONUS_6_ID = 170,
        BONUS_7_ID = 171,
        BONUS_0_TEXT_ID = 172,
        BONUS_1_TEXT_ID = 173,
        BONUS_2_TEXT_ID = 174,
        BONUS_3_TEXT_ID = 175,
        BONUS_4_TEXT_ID = 176,
        BONUS_5_TEXT_ID = 177,
        BONUS_6_TEXT_ID = 178,
        BONUS_7_TEXT_ID = 179,
        TOWN_POP_ID = 180,
        HALL_DOWN = 181,
        HALL_UP = 182,
        GARRISON_ID = 183,
        NUM_TOWN_BUTTONS = 2
    };
    int topTown;  // town-list scroll offset (UpdateTownLocators)
    // The panorama's hotspot buffer, one word per pixel, freed with
    // plain operator delete.
    unsigned short* zBuffer;
    // The growth-bonus row the constructor builds in one eight-iteration
    // loop, each widget kept by the window as it is made.
    iconWidget* growth_bonus_icon[8];
    textWidget* growth_bonus_text[8];
    // The creature shown in each bonus slot, seeded -1 and written by
    // set_bonus_display.
    TCreatureType bonus_creatures[8];
    TTownScreenWindow();
    virtual ~TTownScreenWindow();
    void UpdateTownLocators();
    void DoTownKnob(bool up);
    void bonus_right_click(long id);
    void set_bonus_display(town* currTown);

private:
    void UpdateTownLocator(int i);
};

class TThievesGuildWindow : public CAdvPopup {
public:
    // The exit button's id is DIALOG_RETURN_CLOSE; the rest of this
    // dialog's widgets sit in the 40/600/700/800/900 bands and stay
    // literal. The best hero's primary-skill cells: SetupThievesGuild
    // prints GetPrimarySkill(0..3) of each column's best hero in four
    // rows, and the rollover and right-click arms show gStatNames[row]
    // and gStatDesc[row]. Each row runs over the eight player columns
    // (the attack row starts at 1, the others at row*10). All four rows
    // belong to the same source switch.
    enum {
        BEST_HERO_ATTACK_P0 = 1, BEST_HERO_ATTACK_P1, BEST_HERO_ATTACK_P2, BEST_HERO_ATTACK_P3,
        BEST_HERO_ATTACK_P4, BEST_HERO_ATTACK_P5, BEST_HERO_ATTACK_P6, BEST_HERO_ATTACK_P7,
        BEST_HERO_DEFENSE_P0 = 10, BEST_HERO_DEFENSE_P1, BEST_HERO_DEFENSE_P2, BEST_HERO_DEFENSE_P3,
        BEST_HERO_DEFENSE_P4, BEST_HERO_DEFENSE_P5, BEST_HERO_DEFENSE_P6, BEST_HERO_DEFENSE_P7,
        BEST_HERO_POWER_P0 = 20, BEST_HERO_POWER_P1, BEST_HERO_POWER_P2, BEST_HERO_POWER_P3,
        BEST_HERO_POWER_P4, BEST_HERO_POWER_P5, BEST_HERO_POWER_P6, BEST_HERO_POWER_P7,
        BEST_HERO_KNOWLEDGE_P0 = 30, BEST_HERO_KNOWLEDGE_P1, BEST_HERO_KNOWLEDGE_P2, BEST_HERO_KNOWLEDGE_P3,
        BEST_HERO_KNOWLEDGE_P4, BEST_HERO_KNOWLEDGE_P5, BEST_HERO_KNOWLEDGE_P6, BEST_HERO_KNOWLEDGE_P7,
        // The two portrait rows the right-click opens into a detail view: one
        // hero and one creature cell per player column.
        HERO_P0 = 0x2ee, HERO_P1, HERO_P2, HERO_P3,
        HERO_P4, HERO_P5, HERO_P6, HERO_P7,
        CREATURE_P0 = 0x352, CREATURE_P1, CREATURE_P2, CREATURE_P3,
        CREATURE_P4, CREATURE_P5, CREATURE_P6, CREATURE_P7
    };
    // One game-position per player column, filled by SetupThievesGuild.
    // WindowHandler's right-click arms gate the hero/creature view on
    // owners[player] == GetLocalPlayerGamePos(), so only the local player's own
    // column opens the detail view.
    int m_owners[8];
    // SetupThievesGuild's last act builds it - `new
    // TResourceDisplay(this, 1)` stored here and Update(0,0)'d - and
    // the destructor deletes it through slot 0 before the widget list.
    TResourceDisplay* m_resourceDisplay;
    TThievesGuildWindow(int num_guilds);
    virtual ~TThievesGuildWindow();
    void SetupThievesGuild(int iThievesGuilds);
    // The page's rollover line.
    void SetRolloverText(int codeY);
    virtual int WindowHandler(message& msg);
};

// The town hall page: one background per town type over a grid of
// building slots the constructor lays out from two tables it builds on
// its own stack.
class THallWindow : public CAdvPopup {
public:
    // Neither the constructor nor the destructor reads or writes it -
    // the constructor's only `this`-relative stores stop at CAdvPopup's
    // own members and the destructor walks the widget list and chains.
    // An external consumer is not established. Allocation extent alone
    // does not identify the slot's type or role.
    int m_field60;

    THallWindow(int which);
    virtual ~THallWindow();
    virtual int WindowHandler(message& msg);
};

// The mage guild, one full-screen page of five spell rows: twenty frame
// icons over twenty scroll icons, both runs numbered by row. Its
// constructor writes nothing past CAdvPopup's 0x60.
class TMageGuildWindow : public CAdvPopup {
public:
    TMageGuildWindow();
    virtual ~TMageGuildWindow();
    void SetRolloverText(int codeY);
    virtual int WindowHandler(message& msg);
};

class type_garrison_base_window : public CAdvPopup {
public:
    enum {
        BACKGROUND_ID = 148,
        DIVIDE_BUTTON_ID = 154,
        // The two seven-slot troop runs and the bottom strip's owner cell
        // - with the dialog's close id (DIALOG_RETURN_CLOSE) the four
        // The accept button is DIALOG_RETURN_OK.
        TOP_SLOT_FIRST_ID = 0x73,
        BOTTOM_OWNER_ID = 0x7c,
        BOTTOM_SLOT_FIRST_ID = 0x8c
    };
    // The status bar's TStatBar.pcx backing and its text, which
    // ShowText rewrites and redraws as a pair.
    enum EWidgetIDs {
        ROLLOVER_BACK_ID = 200,
        ROLLOVER_TEXT_ID = 201,
        ICON_ID = 202,
        TITLE_ID = 203
    };
    // Sixteen bytes of its own past CAdvPopup's 0x60.
    hero* thisHero;
    // The handler reaches them through msg->window, not through `this`.
    int lastHover;
    int lastQualifier;
    // A byte the base constructor clears and type_monster_join_window's
    // sets to 1.
    bool is_join_dialog;
    type_garrison_base_window(hero* inHero, int garrison_owner,
                              armyGroup& garrison_army);
    virtual ~type_garrison_base_window();

protected:
    void ViewArmy();

    virtual int WindowHandler(message& msg);
    // The dialog's status line, and the town page's pending command
    // with it.
    void SetCommandAndText(message& msg);
    void ShowText();
};

// The two derived garrison windows have EMPTY destructors.
class type_monster_join_window : public type_garrison_base_window {
public:

    type_monster_join_window(hero* inHero, armyGroup* monsters,
                             unsigned char flags);
};

class TGarrisonWindow : public type_garrison_base_window {
public:
    TGarrisonWindow(hero* inHero, int garrison_owner, armyGroup& garrison_army);
};

// The blacksmith, which sells one war machine per town type.
class TBlacksmithWindow : public CAdvPopup {
public:
    // The two buttons are DIALOG_RETURN_CANCEL and DIALOG_RETURN_OK:
    // townManager reads the purchase from dialogReturn. The widget the
    // cursor was last over.
    int m_lastHover;
    int m_townType;  // selects the machine and its artifact
    int m_field68;  // cleared by the constructor
    iconWidget* m_machineIcon;

    TBlacksmithWindow(int heroID, int townType);
    virtual ~TBlacksmithWindow();
    void SetRightClickText(int codeY);
    void SetRolloverText(int codeY);
    virtual int WindowHandler(message& msg);
};

// The shipyard dialog.
class TShipWindow : public CAdvPopup {
public:
    // The two buttons are DIALOG_RETURN_CANCEL and DIALOG_RETURN_OK.
    // The boat animation's current frame.
    int m_boatFrame;
    iconWidget* m_boatIcon;

    TShipWindow(int townType);
    virtual ~TShipWindow();
    void SetRightClickText(int codeY);
    void SetRolloverText(int codeY);
    virtual int WindowHandler(message& msg);
};

// The "build this?" confirmation popup.
class TBuyBuildWindow : public CAdvPopup {
public:
    // The two buttons the constructor and the handler share are
    // DIALOG_RETURN_CANCEL and DIALOG_RETURN_OK (BuyBuild returns
    // `dialogReturn == DIALOG_RETURN_OK`); the rest of this dialog's
    // widgets are numbered 1..9 and stay literal.
    textWidget* m_rolloverText;
    int m_buildingId;

    TBuyBuildWindow(int x2, int y2, int Id);
    virtual ~TBuyBuildWindow();
    void SetRolloverText(int codeY);
    void SetRightClickText(int codeY);
    void set_prerequisite_text(const town* current_town, int building);
    virtual int WindowHandler(message& msg);
};

// The tavern chooser.
class TTavernWindow : public CAdvPopup {
public:
    // The two portraits are consecutive because both bodies index
    // playerData::recruits with `id - RECRUIT_0_ID`, and the lit/dim pair
    // the handler broadcasts (`slot + 8` and `9 - slot`) is the same
    // two-wide family one band up. The cancel button is
    // DIALOG_RETURN_CLOSE.
    enum {
        RECRUIT_0_ID = 5,
        RECRUIT_1_ID = 6,
        THIEVES_GUILD_BUTTON_ID = 11,
        HIRE_BUTTON_ID = 12,
        RUMOR_PANEL_ID = 15
    };
    // The recruit slot the page has selected - 0 or 1, the index of the
    // portrait that was clicked. The constructor clears it and both bodies
    // below read it as the index into playerData::recruits.
    int m_selectedRecruit;  // cleared by the constructor
    int m_lastHover;
    int m_lastQualifier;
    textWidget* m_rolloverText;

    TTavernWindow(int x2, int y2);
    virtual ~TTavernWindow();
    void SetRolloverText(int id);
    virtual int Open(int newPriority, bool update);
    virtual void Close(bool update);
    virtual int WindowHandler(message& msg);
};

// The fort page: one row per creature dwelling - a separator strip, a
// faction background, the building picture out of the town's own hall
// .def, the creature's animation, a name, a growth count and six cost
// columns - laid out two rows across and four rows down. The fourth
// row carries two dwellings only when Dungeon's Portal of Summoning
// has an external dwelling to show, and one centred dwelling
// otherwise; `use8` is that switch, re-read before every row that has
// a bottom slot.
class TCastleWindow : public CAdvPopup {
public:
    // The page's widget-id families. Every family is EIGHT wide - one id
    // per dwelling row, the eighth being the summoning portal's - and the
    // constructor below builds each of them in a run at a fixed y. The
    // handler dispatches the two CLICKABLE families: the row frame and
    // the six stat labels. The stat VALUE families (0x29, 0x31, 0x69,
    // 0x71, 0x79, 0x81) and the name/growth lines (0x19, 0x21) carry no
    // case of their own.
    enum {
        // `border(x, y, 386, 126, id, 1)` - the whole row's hit box.
        ROW_FRAME_ID = 0x11,
        // The six stat-column captions, top to bottom (gpGeneralText
        // 191 / 192 / 200 / ... at x = 300 and 694).
        ROW_STAT_LABEL_1_ID = 0x39,
        ROW_STAT_LABEL_2_ID = 0x41,
        ROW_STAT_LABEL_3_ID = 0x49,
        ROW_STAT_LABEL_4_ID = 0x51,
        ROW_STAT_LABEL_5_ID = 0x59,
        ROW_STAT_LABEL_6_ID = 0x61,
        // The eighth member of every family - the summoning portal row,
        // which recruits through the generic dialog instead of ::Recruit.
        ROW_SUMMONING_OFFSET = 7
    };
    bool use8;
    TResourceDisplay* CastleBank;
    TCastleWindow();
    virtual ~TCastleWindow();
    virtual int WindowHandler(message& msg);

private:
    // The eight dwelling animations. The constructor fills all eight
    // BEFORE pushing any of them - the eighth goes into the widget list
    // on its own and a seven-trip loop pushes the rest.
    iconWidget* SpriteWidget[8];
    int castleType;
    void SetRolloverText(message& msg);
    void ShowText();
    void Recruit(int i);
};

class town;
class strip;
class townObject;
class heroWindow;
class widget;
class bitmapBorder16;
class CSprite;
class TResourceDisplay;
// SetupWell's argument. Defined above under the window gate; consumers
// that take the manager alone only need the name.
class TCastleWindow;
// DoHall's net-handler hand-over target. Defined above under the window
// gate; the manager only ever holds a pointer to it.
class CTownNetMsgHandler;

class townManager : public baseManager {
public:
    void GetLHWidget(int);

    town* currTown;
    // The panorama background, a bitmapBorder16 - UpdateTownInfo builds
    // it with `new bitmapBorder16(0, 0, 800, 374, 147, gText, 0x800)`
    // and Main paces its animation with the non-virtual Draw2.
    bitmapBorder16* panorama;
    CSprite* MonPix[7];
    townObject* objects[44];
    int numObjects;
    int loadedTownType;  // ctor -1

    // Ten entries including the neutral town type -1.
    static const TTerrainType TownNativeTerrains[10];
    heroWindow* saveWin;
    TTownScreenWindow* townWindow;
    // NewStrips binds garrison and visiting armies. select_army records the
    // current pair; DoCommand latches the source and merges/splits/swaps it
    // into the destination pair.
    strip* garrisonStrip;
    strip* heroStrip;
    strip* currStrip;
    int currIndex;  // ctor -1
    strip* srcStrip;
    int srcIndex;  // ctor -1
    strip* destStrip;
    int destIndex;  // ctor -1
    // The town page's resource bar.
    TResourceDisplay* townBank;
    TResourceDisplay* townPopupBank;
    char townText[0x50];
    int lastHover;  // ctor -1
    int lastQualifier;  // ctor -1
    int command;  // ctor -1
    __int64 canBuyMask;
    __int64 canBuildMask;

    // Naming the type here needs the forward declaration above, and that
    // is NOT free - measured, and name-independent (a dummy `class
    // HOMM3_PROBE_ZZ;` moves it by exactly the same amount), which
    // sharpens the standing note that bare forward declarations are
    // inert for the include-set wall. They are not, for this canary. The
    // room was bought in recruit.cpp.
    CTownNetMsgHandler* pNetMsgHandler;
    // The previous CDPlayHeroes message handler, saved by Open through
    // GetNetMsgHandler and restored by Close through SetNetMsgHandler.
    CNetMsgHandler* pNetMsgHandlerSave;
    // Inferno's Castle Gate.
    void DoTownGate();
    void UpdateTownInfo();
    void MoveHeroToGarrison();
    void MoveHeroFromGarrison();
    void NewStrips();
    void ArmyCommand(strip* whichStrip, int i, int shift, bool join_dialog);
    void SwapHeroes();
    void create_popup_bank(heroWindow* parent);
    int objToBuild;  // ctor -1
    // The town's current modal page.
    CAdvPopup* dialogWindow;
    heroWindow* multiWin;
    int divideStatus;  // ResetStrips
    char recruitSelected[0x4];
    // Seven bytes - the dwelling slot each of the fort page's seven
    // base rows is currently showing. TCastleWindow's constructor uses
    // each byte as the column of this town's 14-wide
    // gTownDwellingCreatures row.
    unsigned char currentDwellingIDOff[7];
    void ResetStrips();
    void SetCommandAndText(message& msg);
    void SetArmyCommand(int splitEnabled, bool join_dialog);
    void DoCommand(int inCommand, bool isGarrison)
    {
        DoCommand(inCommand, isGarrison, NULL);
    }
    void DoCommand(int inCommand, bool isGarrison,
                   type_garrison_base_window* garrisonWindow);

    void SetTown(town* townToView) { currTown = townToView; }
    void DrawTown(int update, int incFrame, bool drawHotspots);
    void CycleOutline(const int objectIndex, const int x, const int y,
                      const int w, const int h);
    // Prices `buildingId`, puts up TBuyBuildWindow over the town page
    // and, if the player confirms, debits the cost. `bQuickView` shows
    // the panel read-only through DoQuickView instead of running the
    // dialog, and makes the result unconditionally 0.
    int BuyBuild(int buildingId, int infoOnly, int bQuickView);
    // Commits a purchase to the town: builds it, re-syncs every
    // panorama object's visibility, fizzles the new building in over
    // the saved rectangle and cycles its outline.
    void BuildObj(int buildingId);
    int RecruitHero(int, int);
    void RedrawTownScreen();
    void Toggle(int);
    // Declared here, defined over there.
    void SetupCastle(heroWindow* inCasWin, int bIsReset);
    // Fills the fort page: eight dwelling frames, their names,
    // populations and creature names, and the six creature-stat columns.
    // Takes the page it is filling, because it broadcasts every one of
    // those through the window rather than through the manager.
    void SetupWell(TCastleWindow* wellWin);
    void SetupMage(heroWindow* mageWin);

    townManager();
    void ShowText();
    void ChangeTown(bool fade);
    void UnloadTown();
    void SetupTown(bool fade);
    void SetupExtraStuff();
    void MoveHero(town* fromTown, town* toTown);
    void DoPortalOfSummoning();

    static const char* GetTownTypeName(int type)
    {
        return gTownTypeNames[type + 1];
    }

    static TTerrainType GetNativeTerrain(int type)
    {
        return TownNativeTerrains[type + 1];
    }

private:
    void DoSkeletonTransformer();
    void DoHall();
    void select_army(strip* whichStrip, long i, bool join_dialog);
    void showBuildingInfo(int buildingId, bool rightClick);

public:
    // Conflux's Magic University: the page's hero, then either the
    // university window over the four elemental schools or the
    // building's own description when there is no hero to teach.
    void doUniversity();
    void handle_mage_guild_click();
    void SetHeroCommand();
    virtual int Open(int newPriority);
    virtual void Close();
    virtual int Main(message& msg);
    void DoTownTavern();

private:
    void handle_hall_click();
};

extern townManager* gpTownManager;

void DoShipyard(int type);

// --- type_monster_join_window ---

// The shared frame-pacing stamp.

#endif
