#ifndef HOMM3_TRADPOST_H
#define HOMM3_TRADPOST_H

#include "advmgr_popup.h"
#include "artifact.h"
#include "town.h"

// The gMarketWindow selector DoMarket dispatches on: the five dialog panes in
// the order the classes are declared.
enum EMarketWindow {
    MARKET_WINDOW_TRADE = 0,
    MARKET_WINDOW_GIVE = 1,
    MARKET_WINDOW_BUY = 2,
    MARKET_WINDOW_SELL_ARTIFACT = 3,
    MARKET_WINDOW_SELL_CREATURE = 4
};

// The gMarketSource pricing/mode selector the entry points seed (marketplace,
// trading post, black market, freelancer's guild). The Update methods branch
// label visibility and the title text on it.
enum EMarketSource {
    MARKET_SOURCE_MARKETPLACE = 0,
    MARKET_SOURCE_TRADING_POST = 1,
    MARKET_SOURCE_BLACK_MARKET = 2,
    MARKET_SOURCE_FREELANCER = 3
};

enum EMarketWidgetId {
    // The two command buttons every pane shares: TPMrkB.def makes the deal,
    // TPMrkBu6.def moves the slider to the maximum.
    MARKET_DEAL_ID = 5,
    MARKET_MAX_ID = 7,

    // The pane tabs. Each window carries the tabs of the other panes it can
    // switch to; its handler returns id - MARKET_TAB_TRADE_ID, the
    // EMarketWindow DoMarket opens next.
    MARKET_TAB_TRADE_ID = 16,
    MARKET_TAB_GIVE_ID = 17,
    MARKET_TAB_BUY_ARTIFACT_ID = 18,
    MARKET_TAB_SELL_ARTIFACT_ID = 19,
    MARKET_TAB_SELL_CREATURE_ID = 20,

    // Sell-side resource buttons, one per resource (WOOD..GOLD).
    MARKET_SELL_WOOD_ID = 0x1c,
    MARKET_SELL_MERCURY_ID = 0x1d,
    MARKET_SELL_ORE_ID = 0x1e,
    MARKET_SELL_SULFUR_ID = 0x1f,
    MARKET_SELL_CRYSTAL_ID = 0x20,
    MARKET_SELL_GEMS_ID = 0x21,
    MARKET_SELL_GOLD_ID = 0x22,

    // Buy-side resource buttons, same resource order.
    MARKET_BUY_WOOD_ID = 0x3f,
    MARKET_BUY_MERCURY_ID = 0x40,
    MARKET_BUY_ORE_ID = 0x41,
    MARKET_BUY_SULFUR_ID = 0x42,
    MARKET_BUY_CRYSTAL_ID = 0x43,
    MARKET_BUY_GEMS_ID = 0x44,
    MARKET_BUY_GOLD_ID = 0x45,

    // The shared exit/command widget (the same 0x7802 combatwindow names
    // COMBAT_PLACEMENT_COMMAND_1_ID).
    MARKET_COMMAND_ID = 0x7802
};

// The buy-artifact left column: one widget id per artifact-for-sale slot
// (0x3f..0x45). The same numeric range other windows use for the buy-side
// resource buttons here selects an artifact out of gpMarketArtifacts, so it
// needs its own named cases.
enum EMarketBuyArtifactSlotId {
    BUY_ARTIFACT_SLOT_0_ID = 0x3f,
    BUY_ARTIFACT_SLOT_1_ID, BUY_ARTIFACT_SLOT_2_ID,
    BUY_ARTIFACT_SLOT_3_ID, BUY_ARTIFACT_SLOT_4_ID,
    BUY_ARTIFACT_SLOT_5_ID, BUY_ARTIFACT_SLOT_6_ID
};

// The sell-artifact left column. Equipped slots 0..17 then the visible
// backpack rows; the SetRolloverText switch needs each as a named case
// rather than a magic label.
enum EMarketArtifactSlotId {
    MARKET_ARTIFACT_SLOT_00_ID = 0x6b,
    MARKET_ARTIFACT_SLOT_01_ID, MARKET_ARTIFACT_SLOT_02_ID,
    MARKET_ARTIFACT_SLOT_03_ID, MARKET_ARTIFACT_SLOT_04_ID,
    MARKET_ARTIFACT_SLOT_05_ID, MARKET_ARTIFACT_SLOT_06_ID,
    MARKET_ARTIFACT_SLOT_07_ID, MARKET_ARTIFACT_SLOT_08_ID,
    MARKET_ARTIFACT_SLOT_09_ID, MARKET_ARTIFACT_SLOT_10_ID,
    MARKET_ARTIFACT_SLOT_11_ID, MARKET_ARTIFACT_SLOT_12_ID,
    MARKET_ARTIFACT_SLOT_13_ID, MARKET_ARTIFACT_SLOT_14_ID,
    MARKET_ARTIFACT_SLOT_15_ID, MARKET_ARTIFACT_SLOT_16_ID,
    MARKET_ARTIFACT_SLOT_17_ID, MARKET_ARTIFACT_SLOT_18_ID,
    MARKET_ARTIFACT_SLOT_19_ID, MARKET_ARTIFACT_SLOT_20_ID,
    MARKET_ARTIFACT_SLOT_21_ID, MARKET_ARTIFACT_SLOT_22_ID
};

// The two backpack scroll arrows on the sell-artifact panel; its WindowHandler
// pages gBackpackStart on these and re-blits the five visible backpack-icon
// widgets (ids 0x66..0x6a).
enum EMarketArtifactArrowId {
    MARKET_ARTIFACT_LEFT_ARROW_ID = 0x82,
    MARKET_ARTIFACT_RIGHT_ARROW_ID = 0x83
};

// The sell-creature left column: one widget id per army slot (0x8b..0x91).
enum EMarketCreatureSlotId {
    MARKET_CREATURE_SLOT_0_ID = 0x8b,
    MARKET_CREATURE_SLOT_1_ID, MARKET_CREATURE_SLOT_2_ID,
    MARKET_CREATURE_SLOT_3_ID, MARKET_CREATURE_SLOT_4_ID,
    MARKET_CREATURE_SLOT_5_ID, MARKET_CREATURE_SLOT_6_ID
};

// The give-resource recipient column: one widget id per selectable player
// slot (0x46..0x4c). TGiveResourceWindow::SetRolloverText formats each with
// the player-colour name of the slot's stored colour id, so the seven ids
// need named cases rather than a magic-label range.
enum EGiveRecipientId {
    GIVE_RECIPIENT_SLOT_0_ID = 0x46,
    GIVE_RECIPIENT_SLOT_1_ID, GIVE_RECIPIENT_SLOT_2_ID,
    GIVE_RECIPIENT_SLOT_3_ID, GIVE_RECIPIENT_SLOT_4_ID,
    GIVE_RECIPIENT_SLOT_5_ID, GIVE_RECIPIENT_SLOT_6_ID
};

// Each of the five constructors is CAdvPopup(x2, y2, 601, 593, 0x12),
// Widgets.reserve(144) (Give: 151), a fixed widget list, the slider member
// store where one exists, and the AddWidget/MemError sweep. The slider
// callbacks live in the three after-the-ctor gaps. The three dialogs that
// build a `slider` (TradeResourceSlider, GiveResourceSlider,
// SellCreatureSlider) hold its widget pointer as a member; forward-declared
// here for the pointer, defined where the ctor `new`s it.
class slider;

class TTradeResourceWindow : public CAdvPopup {
    void SetWidgetOn(short id);
    void SetWidgetOff(short id);
    void SetWidgetDisabled(short id);
    void SetupNewTrade();
    slider* m_resourceSlider;   // set by the ctor (TradeResourceSlider)
    int m_lastHoverId;          // last widget the hover handler rolled over
    void ComputeTradeRatios(int inLeftResource, int inRightResource,
                            int* iInTradeRatio, int* bInLeftDenominated,
                            int* iInMaxUnitsToTrade);

public:
    TTradeResourceWindow(int x2, int y2);
    void Update(bool bUpdate);
    void SetRolloverText(int codeY);
    virtual int WindowHandler(message& msg);
    virtual ~TTradeResourceWindow();
};

class TGiveResourceWindow : public CAdvPopup {
    void SetWidgetOn(short id);
    void SetWidgetOff(short id);
    void SetWidgetDisabled(short id);
    void SetupNewTrade();
    void ComputeTradeRatios(int inLeftResource, int inRightResource,
                            int* iInTradeRatio, int* bInLeftDenominated,
                            int* iInMaxUnitsToTrade);
public:
    // The 0x46..0x4c recipient buttons index gPlayerColorNames by this
    // per-slot player-colour array.
    int m_recipientCount;
    int m_slotPlayerColor[7];
    int m_field80;
    slider* m_resourceSlider;   // set by the ctor (GiveResourceSlider)
    int m_lastHoverId;          // last widget the hover handler rolled over

    TGiveResourceWindow(int x2, int y2);
    void Update(bool bUpdate);
    void SetRolloverText(int codeY);
    virtual int WindowHandler(message& msg);
    virtual ~TGiveResourceWindow();
};

class TBuyArtifactWindow : public CAdvPopup {
    void SetWidgetOn(short id);
    void SetWidgetOff(short id);
    void SetWidgetDisabled(short id);
    void SetupNewTrade();
    void ComputeTradeRatios(int inLeftResource, int inRightResource,
                            int* iInTradeRatio, int* bInLeftDenominated,
                            int* iInMaxUnitsToTrade);
    int m_lastHoverId;          // last widget the hover handler rolled over

public:
    TBuyArtifactWindow(int x2, int y2);
    void Update(bool bUpdate);
    void SetRolloverText(int codeY);
    virtual int WindowHandler(message& msg);
    virtual ~TBuyArtifactWindow();
};

class TSellArtifactWindow : public CAdvPopup {
private:
    int m_lastHoverId;          // last widget the hover handler rolled over
    void SetWidgetOn(short id);
    void SetWidgetOff(short id);
    void SetWidgetDisabled(short id);
    void ComputeTradeRatios(int inLeftResource, int inRightResource,
                            int* iInTradeRatio, int* bInLeftDenominated,
                            int* iInMaxUnitsToTrade);
    void SetupNewTrade();
    void UpdateMarketBackpack();
    void increment_backpack_start();
    void decrement_backpack_start();
    void update_sell_artifact_widget(message& msg, long i);

public:
    TSellArtifactWindow(int x2, int y2);
    void Update(bool bUpdate);
    void SetRolloverText(int codeY);
    virtual int WindowHandler(message& msg);
    virtual ~TSellArtifactWindow();
};

class TSellCreatureWindow : public CAdvPopup {
private:
    void SetWidgetOn(short id);
    void SetWidgetOff(short id);
    void SetWidgetDisabled(short id);
    void ComputeTradeRatios(int inLeftResource, int inRightResource,
                            int* iInTradeRatio, int* bInLeftDenominated,
                            int* iInMaxUnitsToTrade);
    void SetupNewTrade();
    slider* m_creatureSlider;   // set by the ctor (SellCreatureSlider)
    int m_lastHoverId;          // last widget the hover handler rolled over

public:
    TSellCreatureWindow(int x2, int y2);
    void Update(bool bUpdate);
    void SetRolloverText(int codeY);
    virtual int WindowHandler(message& msg);
    virtual ~TSellCreatureWindow();
};

long get_market_value(EGameResource resource);

void DoTradingPost();
void DoMarketplace();
void DoArtifactMerchants();
void doFreelancersGuild(hero* inHero);
void DoFreelancersGuild(town* currentTown);
void DoBlackMarket(hero* inHero, TArtifact* blackArtifacts);

extern float fTradingPostEfficency[];

// The artifact-sale window divides an artifact's gold cost by the first; the
// creature-sale window divides a creature's gold cost by the second.
extern float fArtifactEfficency[];
extern float fCreatureEfficency[];

#endif
