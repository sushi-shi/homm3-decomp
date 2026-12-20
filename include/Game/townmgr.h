#ifndef HOMM3_TOWNMGR_H
#define HOMM3_TOWNMGR_H

#include "va.h"

#include "advmgr_popup.h"
#include "armygrp.h"
#include "basemgr.h"
#include "text.h"
#include "remote.h"
#include "terrain_type.h"
#include "town.h"

struct type_point;

void DoMapTavern(type_point point);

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

// A building in the town panorama. Each has a sprite, an outline, a
// hotspot and a border.
class townObject {
public:
    // The Mana Vortex uses frames 10..19 with a level 5 Mage Guild
    // and 0..9 otherwise.
    enum EGuildFrameBand {
        GUILD_LIT_FIRST_FRAME = 10,
        GUILD_LIT_FRAME_END = 20
    };
    int numFrames;  // +0x00
    int currFrame;  // +0x04
    int x;  // +0x08
    int y;  // +0x0c
    int w;  // +0x10
    int h;  // +0x14

    townObject(int iTownType, int iObjPos, const char* basename);
    int visible;  // +0x18
    int objId;  // +0x1c
    CSprite* objIcon;  // +0x20
    Bitmap816* objOutline;  // +0x24
    Bitmap816* objHotspot;  // +0x28
    border* objBorder;  // +0x2c
    ~townObject();
    void Draw(int incFrame, bool drawHotspots);
    void DrawOutline();
    void DrawHotspot();
};
SIZE(townObject, 0x30);

// DoCommand handles command IDs 0 through 9. Slot 6 is unused.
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

// One per creature tier, plus the Dungeon's Portal of Summoning.
#define GROWTH_BONUS_SLOTS (kNumCreatureTypesPerTown + 1)

// The town screen itself derives from heroWindow. Its modal dialogs
// derive from CAdvPopup.
class TTownScreenWindow : public heroWindow {
public:
    enum {
        // Widget 50 clears the rollover line. TCommand.txt row 25
        // is empty in both US SoD 3.0 and Complete.
        TOWN_WIDGET_50_ID = 0x32,
        // A failed hotspot lookup also clears the rollover line.
        TOWN_HOTSPOT_NONE = -1,
        // Main accepts 100 to build everything and 0x37 even though
        // it falls outside the normal range of building IDs.
        TOWN_CHEAT_BUILD_ALL = 100,
        TOWN_CHEAT_BUILD_EXTRA = 0x37
    };
    // Dreamcast TTownScreenWindow::EWidgetIDs, CodeView 0x71a1.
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
    int topTown;  // +0x4c  town-list scroll offset (UpdateTownLocators)
    // One building hotspot ID per panorama pixel.
    unsigned short* zBuffer;
    iconWidget* growth_bonus_icon[GROWTH_BONUS_SLOTS];
    textWidget* growth_bonus_text[GROWTH_BONUS_SLOTS];
    // A vacant growth bonus slot holds -1.
    TCreatureType bonus_creatures[GROWTH_BONUS_SLOTS];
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
    // The best hero's skill ratings occupy four rows of eight player
    // columns. Attack starts at 1 and the other rows at multiples of 10.
    enum {
        BEST_HERO_ATTACK_P0 = 1, BEST_HERO_ATTACK_P1, BEST_HERO_ATTACK_P2, BEST_HERO_ATTACK_P3,
        BEST_HERO_ATTACK_P4, BEST_HERO_ATTACK_P5, BEST_HERO_ATTACK_P6, BEST_HERO_ATTACK_P7,
        BEST_HERO_DEFENSE_P0 = 10, BEST_HERO_DEFENSE_P1, BEST_HERO_DEFENSE_P2, BEST_HERO_DEFENSE_P3,
        BEST_HERO_DEFENSE_P4, BEST_HERO_DEFENSE_P5, BEST_HERO_DEFENSE_P6, BEST_HERO_DEFENSE_P7,
        BEST_HERO_POWER_P0 = 20, BEST_HERO_POWER_P1, BEST_HERO_POWER_P2, BEST_HERO_POWER_P3,
        BEST_HERO_POWER_P4, BEST_HERO_POWER_P5, BEST_HERO_POWER_P6, BEST_HERO_POWER_P7,
        BEST_HERO_KNOWLEDGE_P0 = 30, BEST_HERO_KNOWLEDGE_P1, BEST_HERO_KNOWLEDGE_P2, BEST_HERO_KNOWLEDGE_P3,
        BEST_HERO_KNOWLEDGE_P4, BEST_HERO_KNOWLEDGE_P5, BEST_HERO_KNOWLEDGE_P6, BEST_HERO_KNOWLEDGE_P7,
        ROLLOVER_BACK_ID = 40, ROLLOVER_TEXT_ID = 41,
        HERO_P0 = 0x2ee, HERO_P1, HERO_P2, HERO_P3,
        HERO_P4, HERO_P5, HERO_P6, HERO_P7,
        CREATURE_P0 = 0x352, CREATURE_P1, CREATURE_P2, CREATURE_P3,
        CREATURE_P4, CREATURE_P5, CREATURE_P6, CREATURE_P7
    };
    // Only the local player's column opens a hero or creature detail view.
    int m_owners[kNumPlayers];
    TResourceDisplay* m_resourceDisplay;
    TThievesGuildWindow(int num_guilds);
    virtual ~TThievesGuildWindow();
private:
    // Each guild reveals another detail. The fifth adds daily income
    // to the rankings.
    enum {
        GUILDS_FOR_BEST_HERO = 1,
        GUILDS_FOR_HERO_SKILLS = 2,
        GUILDS_FOR_PERSONALITY = 3,
        GUILDS_FOR_BEST_CREATURE = 4,
        GUILDS_FOR_INCOME = 5
    };
    void SetupThievesGuild(int iThievesGuilds);
    void SetRolloverText(int codeY);
public:
    virtual int WindowHandler(message& msg) OVERRIDE;   // slot 9, 0x5c9930

};

// The town hall shows building choices in a grid.
class THallWindow : public CAdvPopup {
public:
    // Evidence: DoHall allocates 0x64 bytes. The last four bytes have no known use.
    int m_field60;  // +0x60

    THallWindow(int which);
    virtual ~THallWindow();
    virtual int WindowHandler(message& msg) OVERRIDE;
};

// The Mage Guild shows twenty scrolls in five rows.
class TMageGuildWindow : public CAdvPopup {
public:
    TMageGuildWindow();
    virtual ~TMageGuildWindow();
private:
    void SetRolloverText(int codeY);
public:
    virtual int WindowHandler(message& msg) OVERRIDE;   // slot 9, 0x5ce370
};

class type_garrison_base_window : public CAdvPopup {
public:
    // Both armies use EStripWidgetIds. The selectors sit over the
    // troop pictures and counts, so the window receives the selector
    // ID for a click anywhere in a slot. Only the visiting hero has
    // a clickable portrait here.
    enum {
        BACKGROUND_ID = 148,
        DIVIDE_BUTTON_ID = 154
    };
    // ShowText redraws the status bar's background and text together.
    enum EWidgetIDs {
        ROLLOVER_BACK_ID = 200,
        ROLLOVER_TEXT_ID = 201,
        ICON_ID = 202,
        TITLE_ID = 203
    };
    hero* thisHero;
    // WindowHandler checks both values before updating the status line.
    int lastHover;  // +0x64
    int lastQualifier;  // +0x68
    // The join dialog passes this flag to select_army and SetArmyCommand.
    bool is_join_dialog;
    type_garrison_base_window(hero* inHero, int garrison_owner,
                              armyGroup& garrison_army);
    virtual ~type_garrison_base_window();

    void ViewArmy();

protected:
    virtual int WindowHandler(message& msg) OVERRIDE;   // slot 9, 0x5d0910
    void SetCommandAndText(message& msg);
    void ShowText();
};

class type_monster_join_window : public type_garrison_base_window {
public:

    // Mine visits use the same dialog with the Leave Guards title.
    type_monster_join_window(hero* inHero, armyGroup& monsters,
                             bool leaveGuards);

    // Implicit destructor; CodeView dc 0x181638 compgenx.
};

void do_monster_join_dialog(hero* inHero, TCreatureType type, int amount);
void do_monster_join_dialog(hero* inHero, armyGroup& monsters, bool leaveGuards);
void DoEventGarrison(hero* inHero, garrison* thisGarrison);

class TGarrisonWindow : public type_garrison_base_window {
public:
    TGarrisonWindow(hero* inHero, int garrison_owner, armyGroup& garrison_army);

    // Implicit destructor; CodeView dc 0x181684 compgenx.
};

// Each town type sells one war machine.
class TBlacksmithWindow : public CAdvPopup {
public:
    // Retail bug: the first mouseover reads this before initialization.
    int m_lastHover;  // +0x60
    int m_townType;  // +0x64  selects the machine and its artifact
    int m_field68;  // +0x68  cleared by the constructor
    iconWidget* m_machineIcon;  // +0x6c

    TBlacksmithWindow(int heroID, int townType);
    virtual ~TBlacksmithWindow();
private:
    void SetRightClickText(int codeY);
    void SetRolloverText(int codeY);
public:
    virtual int WindowHandler(message& msg) OVERRIDE;   // slot 9, 0x5d1c60
};

class TShipWindow : public CAdvPopup {
public:
    // The adventure animation timer advances the boat frame.
    int m_boatFrame;  // +0x60
    iconWidget* m_boatIcon;  // +0x64

    TShipWindow(int townType);
    virtual ~TShipWindow();
    void SetRightClickText(int codeY);
private:
    void SetRolloverText(int codeY);
public:
    virtual int WindowHandler(message& msg) OVERRIDE;   // slot 9, 0x5d25a0
};

// Building purchase confirmation. Widget 5 lists prerequisites or
// explains the refusal. Widget 7 shows rollover text.
class TBuyBuildWindow : public CAdvPopup {
public:
    textWidget* m_prerequisiteText;  // +0x60
    int m_buildingId;  // +0x64

    TBuyBuildWindow(int x2, int y2, int Id);
    virtual ~TBuyBuildWindow();
private:
    void SetRolloverText(int codeY);
    void SetRightClickText(int codeY);
public:
    void set_prerequisite_text(const town* current_town, type_building_id buildingId);
    virtual int WindowHandler(message& msg) OVERRIDE;   // slot 9, 0x5d6810
};

// Open and Close start and stop the tavern's background video.
class TTavernWindow : public CAdvPopup {
public:
    // Both recruit portraits share one summary. Selecting a portrait
    // draws its frame and hides the other one.
    //
    //   playerData::recruits     [0]   [1]
    //   portrait                   5     6
    //   selection frame            8     9
    enum {
        RECRUIT_0_ID = 5,
        RECRUIT_1_ID = 6,
        HERO_SUMMARY_ID = 7,
        RECRUIT_0_FRAME_ID = 8,
        RECRUIT_1_FRAME_ID = 9,
        THIEVES_GUILD_BUTTON_ID = 11,
        HIRE_BUTTON_ID = 12,
        HIRE_COST_PANEL_ID = 15
    };
    // Index into playerData::recruits.
    int m_selectedRecruit;  // +0x60  cleared by the constructor
    int m_lastHover;  // +0x64
    int m_lastQualifier;  // +0x68
    textWidget* m_rolloverText;  // +0x6c

    TTavernWindow(int x2, int y2);
    virtual ~TTavernWindow();
    void SetRolloverText(int codeY);
    virtual int Open(int newPriority, bool update);  // slot 1
    virtual void Close(bool update);            // slot 2
    virtual int WindowHandler(message& msg) OVERRIDE;    // slot 9, 0x5d7b30
};

// The fort shows two dwellings per row, each with a portrait, a growth
// count and six statistics. The last row centers the seventh dwelling
// unless the Dungeon's Portal of Summoning supplies an eighth.
class TCastleWindow : public CAdvPopup {
public:
    // Add the dwelling's slot to each base ID. Centering the last
    // dwelling changes its position on screen but keeps its ID.
    //
    //       Normal fort       With the Portal of Summoning
    //        [0]  [1]              [0]  [1]
    //        [2]  [3]              [2]  [3]
    //        [4]  [5]              [4]  [5]
    //           [6]                [6]  [7]
    enum {
        ROW_FRAME_ID = 0x11,
        ROW_AVAILABLE_ID = 0x21,
        ROW_ATTACK_LABEL_ID = 0x39,
        ROW_DEFENSE_LABEL_ID = 0x41,
        ROW_DAMAGE_LABEL_ID = 0x49,
        ROW_HEALTH_LABEL_ID = 0x51,
        ROW_SPEED_LABEL_ID = 0x59,
        ROW_GROWTH_LABEL_ID = 0x61,
        ROW_DAMAGE_ID = 0x69,
        ROLLOVER_BACK_ID = 0x89,
        ROLLOVER_TEXT_ID = 0x8a,
        // The Portal of Summoning opens a separate recruitment dialog.
        ROW_SUMMONING_OFFSET = kNumCreatureTypesPerTown,
        ROW_SLOT_COUNT = ROW_SUMMONING_OFFSET + 1
    };
    bool use8;
    // Recruit updates the resource bar after a purchase.
    TResourceDisplay* CastleBank;
    TCastleWindow();
    virtual ~TCastleWindow();
    virtual int WindowHandler(message& msg) OVERRIDE;   // slot 9, 0x5dcf80

private:
    // One animation per dwelling.
    iconWidget* SpriteWidget[ROW_SLOT_COUNT];
    type_building_id castleType;
    void SetRolloverText(message& msg);
    void ShowText();
    void Recruit(int i);
};

class strip;
class bitmapBorder16;
class CTownNetMsgHandler;

class townManager : public baseManager {
public:
    // Dreamcast declares GetLHWidget here and never calls it; no native
    // image has a body.
    void GetLHWidget(int);

    town* currTown;  // +0x38
    bitmapBorder16* panorama;  // +0x3c
    // SetupTown loads one shared creature sprite per dwelling.
    CSprite* MonPix[kNumCreatureTypesPerTown];
    townObject* objects[MAX_BUILDING_TYPE];
    int numObjects;  // +0x10c
    int loadedTownType;  // +0x110

    // Index 0 is the neutral town type (-1).
    static const TTerrainType TownNativeTerrains[];
    heroWindow* saveWin;  // +0x114
    TTownScreenWindow* townWindow;  // +0x118
    // select_army records the clicked stack. DoCommand saves the source
    // and destination for merges, splits and swaps.
    strip* garrisonStrip;  // +0x11c
    strip* heroStrip;  // +0x120
    strip* currStrip;  // +0x124
    int currIndex;  // +0x128
    strip* srcStrip;  // +0x12c
    int srcIndex;  // +0x130
    strip* destStrip;  // +0x134
    int destIndex;  // +0x138
    TResourceDisplay* townBank;  // +0x13c
    // The modal page has its own resource bar.
    TResourceDisplay* townPopupBank;  // +0x140
    // RedrawTownScreen sends this buffer to the status widget.
    char townText[0x50];  // +0x144
    // Update the rollover line when either value changes.
    int lastHover;  // +0x194
    int lastQualifier;  // +0x198
    int command;  // +0x19c
    // Affordability and building prerequisites are checked separately.
    __int64 canBuyMask;  // +0x1a0
    __int64 canBuildMask;  // +0x1a8
    CTownNetMsgHandler* pNetMsgHandler;  // +0x1b0
    // Open saves the previous network handler and Close restores it.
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
    void handle_mage_guild_click();
    int objToBuild;  // +0x1b8
    // The current modal town page.
    CAdvPopup* dialogWindow;  // +0x1bc
    heroWindow* multiWin;  // +0x1c0
    int divideStatus;  // +0x1c4
    int recruitSelected;  // +0x1c8  untouched by the retail bodies
    // Each dwelling selects its base or upgraded creature in the town's
    // fourteen-entry roster.
    unsigned char currentDwellingIDOff[kNumCreatureTypesPerTown];
    void ResetStrips();
    void SetCommandAndText(message& msg);
    void SetArmyCommand(int splitEnabled, bool join_dialog);
    void SetHeroCommand();
    // Dreamcast also declares a two-argument overload. Main calls the
    // three-argument function with a null garrison window for shortcuts.
    // @dc-declaration-only: 0x1baf
    void DoCommand(int inCommand, bool isGarrison);
    void DoCommand(int inCommand, bool isGarrison,
                   type_garrison_base_window* garrisonWindow);

    // Inlined in town::View (Complete's +0x38 field).
    DC_ADDRESS(0x168e24, 0x6)
    DC_LOC(686, 1)
    void SetTown(town* townToView) { currTown = townToView; }
    void DrawTown(int update, int incFrame, bool drawHotspots);
    void CycleOutline(const int objectIndex, const int x, const int y,
                      const int w, const int h);
    // Quick view only shows the panel and always returns 0.
    int BuyBuild(int buildingId, int infoOnly, int bQuickView);
    // Build the object and animate its appearance in the panorama.
    void BuildObj(int buildingId);
    // Dreamcast declares RecruitHero here and never calls it; no native image has
    // a body.
    int RecruitHero(int, int);
    void RedrawTownScreen();
    // Dreamcast declares Toggle here and never calls it; no native image has
    // a body.
    void Toggle(int);
    void SetupCastle(heroWindow* inCasWin, int bIsReset);
    void SetupWell(TCastleWindow* wellWin);
    void SetupMage(heroWindow* mageWin);

    townManager();
    virtual int Main(message& msg) OVERRIDE;
    virtual int Open(int newPriority) OVERRIDE;  // slot 0, 0x5c63c0
    virtual void Close() OVERRIDE;  // slot 1, 0x5c71b0
    void ShowText();
    void ChangeTown(bool fade);
    void UnloadTown();
    void SetupTown(bool fade);
    void SetupExtraStuff();
    void MoveHero(town* fromTown, town* toTown);
    void DoTownTavern();
    void DoPortalOfSummoning();

    DC_ADDRESS(0x020280, 0x18)
    DC_LOC(738, 5)
    static const char* GetTownTypeName(int type)
    {
        return gTownTypeNames[type + 1];
    }

    DC_ADDRESS(0x04cc8c, 0x10)
    DC_LOC(745, 4)
    static TTerrainType GetNativeTerrain(int type)
    {
        return TownNativeTerrains[type + 1];
    }

private:
    void DoSkeletonTransformer();
    void DoHall();
    void handle_hall_click();
    void select_army(strip* whichStrip, long i, bool join_dialog);
    void showBuildingInfo(int buildingId, bool rightClick);

public:
    // Conflux's Magic University shows its description if no hero can visit.
    void doUniversity();
};

extern townManager* gpTownManager;

void DoShipyard(int type);

#endif  /* HOMM3_TOWNMGR_H */
