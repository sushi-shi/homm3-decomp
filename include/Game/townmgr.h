#ifndef HOMM3_TOWNMGR_H
#define HOMM3_TOWNMGR_H

#include <string>
#include <vector>

#include "fixed_ints.h"
#include "advmgr_popup.h"
#include "armygrp.h"
#include "basemgr.h"
#include "text.h"
#include "remote.h"
#include "resourcedisplay.h"
#include "terrain_type.h"
#include "town.h"

struct type_point;

void DoMapTavern(type_point point);

class armyGroup;
class Bitmap816;
class bitmapBorder;
class border;
class CSprite;
class CTownChatEdit;
class garrison;
class hero;
class iconWidget;
class textWidget;
class town;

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
    i32 numFrames;
    i32 currFrame;
    i32 x;
    i32 y;
    i32 w;
    i32 h;

    townObject(TTownType iTownType, i32 iObjPos, const char* basename);
    i32 visible;
    i32 objId;
    CSprite* objIcon;
    Bitmap816* objOutline;
    Bitmap816* objHotspot;
    border* objBorder;
    ~townObject();
    void Draw(i32 incFrame, bool drawHotspots);
    void DrawOutline();
    void DrawHotspot();
};

// DoCommand handles command IDs 0 through 11. Slot 6 is unused.
enum ETownCommand {
    // Neither does anything: the command is cleared each time the pointer
    // comes to something else, and is none when the screen opens and for a
    // move that is not allowed.
    TOWN_COMMAND_CLEARED = -2,
    TOWN_COMMAND_NONE = -1,
    TOWN_COMMAND_SELECT_SLOT = 0,
    TOWN_COMMAND_VIEW_ARMY = 1,
    TOWN_COMMAND_MERGE_ARMY = 2,
    TOWN_COMMAND_SWAP_ARMY = 3,
    TOWN_COMMAND_VIEW_HERO = 4,
    TOWN_COMMAND_SPLIT_ARMY = 5,
    TOWN_COMMAND_MOVE_HERO_TO_GARRISON = 7,
    TOWN_COMMAND_MOVE_HERO_FROM_GARRISON = 8,
    TOWN_COMMAND_SWAP_HEROES = 9,
    // The HD edition lets a hero's only stack go to the other army,
    // except one creature: into an empty slot or onto the same creature.
    TOWN_COMMAND_MOVE_ALL_BUT_ONE = 10,
    TOWN_COMMAND_MERGE_ALL_BUT_ONE = 11
};

// One per creature tier, plus the Dungeon's Portal of Summoning.
#define GROWTH_BONUS_SLOTS (kNumCreatureTypesPerTown + 1)

// The town screen itself derives from heroWindow. Its modal dialogs
// derive from CAdvPopup.
class TTownScreenWindow : public heroWindow {
public:
    enum {
        // Widget 50 clears the rollover line.
        TOWN_WIDGET_50_ID = 0x32,
        // A failed hotspot lookup also clears the rollover line.
        TOWN_HOTSPOT_NONE = -1,
        // Main accepts 100 to build everything and 0x37 even though
        // it falls outside the normal range of building IDs.
        TOWN_CHEAT_BUILD_ALL = 100,
        TOWN_CHEAT_BUILD_EXTRA = 0x37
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
        // Chat in the HD edition.
        CHAT_TEXT_ID = 7000,
        CHAT_EDIT_ID = 7001,
        NUM_TOWN_BUTTONS = 2,
        // ERA only.
        EXCHANGE_ID = 200
    };
    // The panorama fills the upper part. Below it lie the town's panel, the
    // two army strips beside it and the status line:
    //
    //         0         241                    800
    //       0 +--------------------------------+
    //         |            panorama            |
    //     374 +---------+----------------------+
    //         |  panel  | garrison strip       | 387
    //         |         | visiting strip       | 483
    //     555 +---------+----------------------+
    //         |          status line           |
    //         +--------------------------------+
    enum ETownScreenLayout {
        PANORAMA_HEIGHT = 374,
        STRIP_X = 241,
        GARRISON_STRIP_Y = 387,
        VISITING_STRIP_Y = 483,
        STATUS_X = 7,
        STATUS_Y = 555,
        STATUS_WIDTH = 734,
        STATUS_HEIGHT = 19,
        // The quick views a right click opens for a town of the list and
        // for the owner of a strip.
        TOWN_VIEW_X = 520,
        HERO_VIEW_X = 320,
        QUICK_VIEW_Y = 370,
        // Lines of chat over the panorama.
        CHAT_LINES = 15
    };
    // The lower part is the high-resolution interface's picture
    // (HasFramedScreenArt in canvas.h).
    bool m_framedArt;
    i32 topTown;  // town-list scroll offset (UpdateTownLocators)
    // One building hotspot ID per panorama pixel.
    u16* zBuffer;
    // The building under a screen point, or TOWN_HOTSPOT_NONE for none and
    // for a point outside the window.
    i32 BuildingAt(i32 screenX, i32 screenY) const
    {
        if (!Contains(screenX, screenY))
            return TOWN_HOTSPOT_NONE;
        return zBuffer[(screenY - y) * width + screenX - x] - 1;
    }
    iconWidget* growth_bonus_icon[GROWTH_BONUS_SLOTS];
    textWidget* growth_bonus_text[GROWTH_BONUS_SLOTS];
    // A vacant growth bonus slot holds -1.
    TCreatureType bonus_creatures[GROWTH_BONUS_SLOTS];
    TTownScreenWindow();
    virtual ~TTownScreenWindow();
    void UpdateTownLocators();
    void DoTownKnob(bool up);
    void bonus_right_click(i32 id);
    void set_bonus_display(town* currTown);

    // The HD edition's chat in the town: the last lines over the
    // panorama, and a line to type in over the status line, opened with
    // Tab as on the adventure map.
    //
    // Take over new lines and drop old ones; the next drawing of the
    // window shows them.
    void UpdateChatText();
    // The same, and draw them on the panorama.
    void DrawChatText();
    // The typed line, over the status line, while the player types.
    void DrawChatEdit() const;
    bool IsTyping() const;

private:
    void UpdateTownLocator(i32 i);
    void AddChat();

    // NULL without the HD data folder.
    textWidget* m_chatText;
    CTownChatEdit* m_chatEdit;
};

// The HD edition's G key (town screen, adventure map): the Thieves' Guild
// of the kingdom when the player owns a town with a Tavern or a Castle
// with the Brotherhood of the Sword. Returns false when there is none.
bool OpenKingdomThievesGuild();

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
    enum { BACKGROUND_ID = 0 };
    // In place of a number of guilds: those in the local player's towns.
    enum { OWN_GUILDS = -1 };
    // The background is the high-resolution interface's.
    bool m_framedArt;
    // Only the local player's column opens a hero or creature detail view.
    i32 m_owners[kNumPlayers];
    TResourceDisplay* m_resourceDisplay;
    TThievesGuildWindow(i32 num_guilds);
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
    enum ELayout {
        STATUS_X = 9,
        STATUS_Y = 556,
        STATUS_WIDTH = 734
    };
    void SetupThievesGuild(i32 iThievesGuilds);
    void SetRolloverText(i32 codeY);
public:
    virtual i32 WindowHandler(message& msg);
};

// The town hall shows building choices in a grid.
class THallWindow : public CAdvPopup {
public:
    enum { BACKGROUND_ID = 0 };
    enum ELayout {
        STATUS_X = 3,
        STATUS_Y = 555,
        STATUS_WIDTH = 741
    };
    // The background is the high-resolution interface's.
    bool m_framedArt;
    i32 m_field60;

    THallWindow(TTownType which);
    virtual ~THallWindow();
    virtual i32 WindowHandler(message& msg);
};

// The Mage Guild shows twenty scrolls in five rows.
class TMageGuildWindow : public CAdvPopup {
public:
    enum {
        BACKGROUND_ID = 0,
        ROLLOVER_BACK_ID = 2,
        ROLLOVER_TEXT_ID = 3,
        TITLE_BACK_ID = 400,
        TITLE_TEXT_ID = 401
    };
    // The status line's text. Its bar is a pixel shorter on either side.
    enum ELayout {
        STATUS_X = 8,
        STATUS_Y = 556,
        STATUS_WIDTH = 736
    };
    // The background is the high-resolution interface's: the wall with
    // the scrolls hangs lower, below a title bar.
    bool m_framedArt;

    TMageGuildWindow();
    virtual ~TMageGuildWindow();
private:
    void SetRolloverText(i32 codeY);
public:
    virtual i32 WindowHandler(message& msg);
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
    i32 lastHover;
    i32 lastQualifier;
    // The join dialog passes this flag to select_army and SetArmyCommand.
    bool is_join_dialog;
    type_garrison_base_window(hero* inHero, i32 garrison_owner,
                              armyGroup& garrison_army);
    virtual ~type_garrison_base_window();

    void ViewArmy();

protected:
    virtual i32 WindowHandler(message& msg);
    void SetCommandAndText(message& msg);
    void ShowText();

private:
    i32 HandleMessage(message& msg);
};

class type_monster_join_window : public type_garrison_base_window {
public:

    // Mine visits use the same dialog with the Leave Guards title.
    type_monster_join_window(hero* inHero, armyGroup& monsters,
                             bool leaveGuards);
};

void do_monster_join_dialog(hero* inHero, TCreatureType type, i32 amount);
void do_monster_join_dialog(hero* inHero, armyGroup& monsters, bool leaveGuards);
void DoEventGarrison(hero* inHero, garrison* thisGarrison);

class TGarrisonWindow : public type_garrison_base_window {
public:
    TGarrisonWindow(hero* inHero, i32 garrison_owner, armyGroup& garrison_army);
};

// Each town type sells one war machine.
class TBlacksmithWindow : public CAdvPopup {
public:
    // Retail bug: the first mouseover reads this before initialization.
    i32 m_lastHover;
    TTownType m_townType;  // selects the machine and its artifact
    i32 m_field68;  // cleared by the constructor
    iconWidget* m_machineIcon;

    TBlacksmithWindow(THeroID heroID, TTownType townType);
    virtual ~TBlacksmithWindow();
private:
    void SetRightClickText(i32 codeY);
    void SetRolloverText(i32 codeY);
public:
    virtual i32 WindowHandler(message& msg);
};

class TShipWindow : public CAdvPopup {
public:
    // The adventure animation timer advances the boat frame.
    i32 m_boatFrame;
    iconWidget* m_boatIcon;

    TShipWindow(TTownType townType);
    virtual ~TShipWindow();
    void SetRightClickText(i32 codeY);
private:
    void SetRolloverText(i32 codeY);
public:
    virtual i32 WindowHandler(message& msg);
};

// Building purchase confirmation. Widget 5 lists prerequisites or
// explains the refusal. Widget 7 shows rollover text.
class TBuyBuildWindow : public CAdvPopup {
public:
    textWidget* m_prerequisiteText;
    i32 m_buildingId;

    TBuyBuildWindow(i32 x2, i32 y2, i32 Id);
    virtual ~TBuyBuildWindow();
private:
    void SetRolloverText(i32 codeY);
    void SetRightClickText(i32 codeY);
public:
    void set_prerequisite_text(const town* current_town, type_building_id buildingId);
    virtual i32 WindowHandler(message& msg);
};

// The hero the player invites to the tavern (HD edition with
// UI.Tavern.InviteHero, single-player games only). The tavern window
// lists the free heroes that could take the place of one offer; when
// the player hires, the invited hero refills the emptied place instead
// of a hero drawn at random. The choice is not saved and stays until
// the list is made again, when a tavern window opens or a portrait is
// clicked.
class TTavernInvitation {
public:
    TTavernInvitation();
    // The tavern window shows the invitation row.
    static bool Offered();
    // The candidates for the place of offer slot: free heroes of the
    // local player's pool, of another class than the other offer when
    // there are such heroes. Without another offer the list is empty.
    // The choice goes back to a random hero.
    enum { FIRST_OFFER = 0 };
    void Rebuild(i32 slot);
    // Step through the candidates; before the first and after the last
    // comes the random hero.
    void Previous();
    void Next();
    // eHeroNone for a random hero.
    THeroID Chosen() const;
    // The hero that refills an offer of this player, eHeroNone to draw
    // one.
    THeroID InvitedBy(i32 playerPos) const;

private:
    // m_chosen when a hero is drawn at random.
    enum { RANDOM_HERO = -1 };
    std::vector<THeroID> m_candidates;
    i32 m_chosen;
};

extern TTavernInvitation gTavernInvitation;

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
        HIRE_COST_PANEL_ID = 15,
        // The invitation row below the offers (TTavernInvitation).
        INVITE_PORTRAIT_ID = 400,
        INVITE_PREVIOUS_ID = 401,
        INVITE_NEXT_ID = 402,
        INVITE_LABEL_ID = 403
    };
    // The portrait of the invited hero between its two arrows.
    enum EInvitationLayout {
        INVITE_X = 214,
        INVITE_Y = 427,
        INVITE_ARROW_WIDTH = 11,
        INVITE_ARROW_HEIGHT = 24,
        INVITE_ARROW_GAP = 2
    };
    // Index into playerData::recruits.
    i32 m_selectedRecruit;  // cleared by the constructor
    i32 m_lastHover;
    i32 m_lastQualifier;
    textWidget* m_rolloverText;
    // NULL without the invitation row.
    bitmapBorder* m_invitePortrait;

    TTavernWindow(i32 x2, i32 y2);
    virtual ~TTavernWindow();
    void SetRolloverText(i32 codeY);
    // The invitation row's portrait and the status line for the chosen
    // hero.
    void ShowInvitation();
    i32 HandleInvitation(message& msg);
    virtual i32 Open(i32 newPriority, bool update);
    virtual void Close(bool update);
    virtual i32 WindowHandler(message& msg);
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
    enum { BACKGROUND_ID = 0 };
    enum ELayout {
        STATUS_X = 3,
        STATUS_Y = 555,
        STATUS_WIDTH = 741
    };
    bool use8;
    // The background is the high-resolution interface's.
    bool m_framedArt;
    // Recruit updates the resource bar after a purchase.
    TResourceDisplay* CastleBank;
    TCastleWindow();
    virtual ~TCastleWindow();
    virtual i32 WindowHandler(message& msg);

private:
    // One animation per dwelling.
    iconWidget* SpriteWidget[ROW_SLOT_COUNT];
    type_building_id castleType;
    void SetRolloverText(message& msg);
    void ShowText();
    void Recruit(i32 i);
};

class strip;
class bitmapBorder16;
class CTownNetMsgHandler;

class townManager final : public baseManager {
public:
    void GetLHWidget(i32);

    town* currTown;
    bitmapBorder16* panorama;
    // SetupTown loads one shared creature sprite per dwelling.
    CSprite* MonPix[kNumCreatureTypesPerTown];
    townObject* objects[MAX_BUILDING_TYPE];
    i32 numObjects;
    TTownType loadedTownType;

    // Index 0 is the neutral town type (-1).
    static const TTerrainType TownNativeTerrains[];
    heroWindow* saveWin;
    TTownScreenWindow* townWindow;
    // select_army records the clicked stack. DoCommand saves the source
    // and destination for merges, splits and swaps.
    strip* garrisonStrip;
    strip* heroStrip;
    strip* currStrip;
    i32 currIndex;
    strip* srcStrip;
    i32 srcIndex;
    strip* destStrip;
    i32 destIndex;
    TResourceDisplay* townBank;
    // The modal page has its own resource bar.
    TResourceDisplay* townPopupBank;
    // RedrawTownScreen sends this buffer to the status widget.
    // The mods write prices with pictures into it.
    char townText[0x200];
    // Update the rollover line when either value changes.
    i32 lastHover;
    i32 lastQualifier;
    i32 command;
    // Affordability and building prerequisites are checked separately.
    i64 canBuyMask;
    i64 canBuildMask;
    CTownNetMsgHandler* pNetMsgHandler;
    // Open saves the previous network handler and Close restores it.
    CNetMsgHandler* pNetMsgHandlerSave;
    // Inferno's Castle Gate.
    void DoTownGate();
    void UpdateTownInfo();
    void MoveHeroToGarrison();
    void MoveHeroFromGarrison();
    void NewStrips();
    void RebuildStrips();
    void ArmyCommand(strip* whichStrip, i32 i, i32 shift, bool join_dialog);
    void SwapHeroes();
    // The resource bar of a window over the town.
    void create_popup_bank(heroWindow* parent,
                           TResourceDisplay::ELayout layout);
    void handle_mage_guild_click();
    i32 objToBuild;
    // The current modal town page.
    CAdvPopup* dialogWindow;
    heroWindow* multiWin;
    // After a click on Split the next slot takes a part of the stack.
    enum EDivideStatus { NOT_DIVIDING = 0, DIVIDING = 1 };
    i32 divideStatus;
    i32 recruitSelected;
    u8 currentDwellingIDOff[kNumCreatureTypesPerTown];
    void ResetStrips();
    void SetCommandAndText(message& msg);
    void SetArmyCommand(i32 splitEnabled, bool join_dialog);
    void SetHeroCommand();
    void DoCommand(i32 inCommand, bool isGarrison);
    void DoCommand(i32 inCommand, bool isGarrison,
                   type_garrison_base_window* garrisonWindow);
    bool IsCommandAllowed(i32 inCommand, bool isGarrison) const;
    // The quick army management (armyshortcuts.h) for a left click on
    // slot (0..6, or NO_ARMY_SLOT for the portrait) of a strip. Returns
    // whether it took the click.
    bool DoArmyShortcut(strip* clicked, i32 slot, i32 qualifier);
    // Swap the garrison and the visiting army slot by slot (Ctrl on a
    // portrait in the HD edition).
    void SwapStripArmies();
    // Forget the selected stacks and redraw both strips.
    void ClearArmySelection();
    // The creature panel of the HD edition: the dwelling level (0..6) of
    // a panel slot, kNumCreatureTypesPerTown for the Portal of
    // Summoning, NO_PANEL_LEVEL for an empty slot.
    enum { NO_PANEL_LEVEL = -1 };
    i32 GetPanelLevel(i32 slot) const;
    // Buy as many creatures of a level (or the portal) as the pool and
    // the treasury allow into the garrison; basic buys the level's
    // basic creature from the same pool. Returns the number bought.
    i32 BuyAvailable(i32 level, bool basic);
    // The status line text of a panel slot, its icon or its number.
    std::string GetPanelText(i32 slot, bool onIcon) const;
    void SetPanelText(i32 slot, bool onIcon);
    // A left click on a panel slot: the recruit window, Ctrl buys all
    // that can be afforded, Alt the same as basic creatures.
    void RecruitFromPanel(i32 slot, i32 qualifier);
    // A left click on the fort icon: Ctrl buys every level, Alt every
    // level as basic creatures, highest level first; without them the
    // recruit-all window opens.
    void RecruitAllFromPanel(i32 qualifier);
    // The panel's places act as buttons (HD edition with its
    // high-resolution layout): the eight portraits, the fort and the hall.
    bool HasPanelButtons() const;
    i32 GetPanelPlaceAt(i32 screenX, i32 screenY) const;
    // Press, release and right press on those places; returns whether
    // the message was taken.
    bool HandlePanelButton(message& msg);
    // The HD edition's keys and wheel in the town screen; returns whether
    // it took the message.
    bool HandleHDKey(message& msg);
    // A click on a trade building that is closed now (HD+).
    bool RefusesBuilding(const message& msg) const;
    // S (or Space): the visiting hero into the garrison, the garrison hero
    // out, or the two swapped.
    void MoveOrSwapHeroes();
    // Redraw the panel, the resources and the garrison after a purchase.
    void RefreshAfterRecruit();

    void SetTown(town* townToView) { currTown = townToView; }
    void DrawTown(i32 update, i32 incFrame, bool drawHotspots);
    void CycleOutline(const i32 objectIndex, const i32 x, const i32 y,
                      const i32 w, const i32 h);
    // Quick view only shows the panel and always returns 0.
    i32 BuyBuild(i32 buildingId, i32 infoOnly, i32 bQuickView);
    // Build the object and animate its appearance in the panorama.
    void BuildObj(i32 buildingId);
    i32 RecruitHero(i32, i32);
    void RedrawTownScreen();
    void ShowBuildings();
    void Toggle(i32);
    void SetupCastle(heroWindow* inCasWin, i32 bIsReset);
    void SetupWell(TCastleWindow* wellWin);
    void SetupMage(heroWindow* mageWin);

    townManager();
    virtual i32 Main(message& msg);
    virtual i32 Open(i32 newPriority);
    virtual void Close();
    void ShowText();
    void ChangeTown(bool fade);
    void UnloadTown();
    void SetupTown(bool fade);
    void SetupExtraStuff();
    void MoveHero(town* fromTown, town* toTown);
    void DoTownTavern();
    void DoPortalOfSummoning();

    static const char* GetTownTypeName(TTownType type)
    {
        return gTownTypeNames[type + 1];
    }

    static TTerrainType GetNativeTerrain(TTownType type)
    {
        return TownNativeTerrains[type + 1];
    }

private:
    void DoSkeletonTransformer();
    void DoHall();
    void handle_hall_click();
    void select_army(strip* whichStrip, i32 i, bool join_dialog);
    strip* GetTownArmySlot(i32 id, i32& slot) const;
    void showBuildingInfo(i32 buildingId, bool rightClick);

public:
    // Conflux's Magic University shows its description if no hero can visit.
    void doUniversity();
};

extern townManager* gpTownManager;

void DoShipyard(TTownType type);

// Close the town screen at its next message when it is open.
void RequestTownScreenClose();

#endif
