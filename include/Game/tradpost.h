#ifndef HOMM3_TRADPOST_H
#define HOMM3_TRADPOST_H

#include "fixed_ints.h"
#include "advmgr_popup.h"
#include "artifact.h"
#include "playercount.h"
#include "town.h"

// DoMarket opens the dialog selected by g_tradePane.
enum EMarketWindow {
    MARKET_WINDOW_TRADE = 0,
    MARKET_WINDOW_GIVE = 1,
    MARKET_WINDOW_BUY = 2,
    MARKET_WINDOW_SELL_ARTIFACT = 3,
    MARKET_WINDOW_SELL_CREATURE = 4
};

// A town uses its owner's market count. The adventure map buildings
// use the price of five markets and have different tabs and titles.
enum EMarketSource {
    MARKET_SOURCE_MARKETPLACE = 0,
    MARKET_SOURCE_TRADING_POST = 1,
    MARKET_SOURCE_BLACK_MARKET = 2,
    MARKET_SOURCE_FREELANCER = 3
};

enum EMarketWidgetId {
    MARKET_BACKGROUND_ID = 0,
    MARKET_TITLE_ID = 1,
    MARKET_MESSAGE_ID = 2,

    // The bottom row previews the deal. The selected items depend on
    // the tab, but the left and right labels stay in place.
    MARKET_OFFER_RESOURCE_ID = 3,
    MARKET_OFFER_TEXT_ID = 4,
    MARKET_DEAL_ID = 5,
    MARKET_SLIDER_ID = 6,
    MARKET_MAX_ID = 7,
    MARKET_RECEIVE_ARTIFACT_ID = 8,
    MARKET_OFFER_ARTIFACT_ID = 9,
    MARKET_OFFER_CREATURE_ID = 10,
    MARKET_RECEIVE_RESOURCE_ID = 11,
    MARKET_RECEIVE_TEXT_ID = 12,
    MARKET_RECIPIENT_ID = 13,
    MARKET_LEFT_HEADING_ID = 14,
    MARKET_RIGHT_HEADING_ID = 15,

    // Subtract MARKET_TAB_TRADE_ID to get the next EMarketWindow.
    MARKET_TAB_TRADE_ID = 16,
    MARKET_TAB_GIVE_ID = 17,
    MARKET_TAB_BUY_ARTIFACT_ID = 18,
    MARKET_TAB_SELL_ARTIFACT_ID = 19,
    MARKET_TAB_SELL_CREATURE_ID = 20,

    // Each grid cell has separate widgets for its picture, label and
    // click target. One slot index selects the matching three widgets.
    MARKET_SELL_ICON_FIRST_ID = 21,

    // Sell-side resource buttons, one per resource (WOOD..GOLD).
    MARKET_SELL_WOOD_ID = 0x1c,
    MARKET_SELL_MERCURY_ID = 0x1d,
    MARKET_SELL_ORE_ID = 0x1e,
    MARKET_SELL_SULFUR_ID = 0x1f,
    MARKET_SELL_CRYSTAL_ID = 0x20,
    MARKET_SELL_GEMS_ID = 0x21,
    MARKET_SELL_GOLD_ID = 0x22,

    MARKET_LEFT_LABEL_FIRST_ID = 35,
    MARKET_BUY_ICON_FIRST_ID = 42,
    MARKET_CREST_FIRST_ID = 49,
    MARKET_STOCK_ICON_FIRST_ID = 56,

    // Buy-side resource buttons, same resource order.
    MARKET_BUY_WOOD_ID = 0x3f,
    MARKET_BUY_MERCURY_ID = 0x40,
    MARKET_BUY_ORE_ID = 0x41,
    MARKET_BUY_SULFUR_ID = 0x42,
    MARKET_BUY_CRYSTAL_ID = 0x43,
    MARKET_BUY_GEMS_ID = 0x44,
    MARKET_BUY_GOLD_ID = 0x45,

    MARKET_RIGHT_LABEL_FIRST_ID = 77,
    MARKET_ARTIFACT_ICON_FIRST_ID = 84,
    MARKET_BACKPACK_ICON_FIRST_ID = MARKET_ARTIFACT_ICON_FIRST_ID + kNumRoEArtifactSlots,
    MARKET_CREATURE_ICON_FIRST_ID = 132,
    MARKET_STATUS_BAR_ID = 146,
    MARKET_STATUS_TEXT_ID = 147,

    // ERA adds the visiting hero to the Buy tab.
    MARKET_BUYER_FRAME_ID = 399,
    MARKET_BUYER_ID = 400,
    // Close the dialog.
    MARKET_COMMAND_ID = 0x7802
};

// On the Buy Artifacts pane the seven right-hand buttons select
// entries in g_availableGoods.
enum EMarketBuyArtifactSlotId {
    BUY_ARTIFACT_SLOT_0_ID = 0x3f,
    BUY_ARTIFACT_SLOT_1_ID, BUY_ARTIFACT_SLOT_2_ID,
    BUY_ARTIFACT_SLOT_3_ID, BUY_ARTIFACT_SLOT_4_ID,
    BUY_ARTIFACT_SLOT_5_ID, BUY_ARTIFACT_SLOT_6_ID
};

// Equipment slots, followed by the five visible backpack slots.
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

// Scroll the five backpack icons on the Sell Artifacts pane.
enum EMarketArtifactArrowId {
    MARKET_ARTIFACT_LEFT_ARROW_ID = 0x82,
    MARKET_ARTIFACT_RIGHT_ARROW_ID = 0x83
};

// The sell window shows the original equipment slots and a scrolling
// strip of five backpack items.
enum EMarketArtifactCount {
    MARKET_ARTIFACT_SLOTS = MARKET_ARTIFACT_SLOT_22_ID - MARKET_ARTIFACT_SLOT_00_ID + 1,
    MARKET_BACKPACK_SLOTS = MARKET_ARTIFACT_SLOTS - kNumRoEArtifactSlots
};

// The HD edition's place for the fifth miscellaneous artifact, left of
// the fourth (UI.Ext.ArtMerchantDlg): its background, its icon and the
// selection frame that takes the clicks. Its offer index follows the
// backpack places.
enum EMarketMisc5Id {
    MARKET_MISC5_ICON_ID = 0x466,
    MARKET_MISC5_SLOT_ID = 0x467,
    MARKET_MISC5_BACKGROUND_ID = 0x84e,
    MARKET_MISC5_OFFER = MARKET_ARTIFACT_SLOTS
};

// The left column has one button per army slot for selling creatures.
enum EMarketCreatureSlotId {
    MARKET_CREATURE_SLOT_0_ID = 0x8b,
    MARKET_CREATURE_SLOT_1_ID, MARKET_CREATURE_SLOT_2_ID,
    MARKET_CREATURE_SLOT_3_ID, MARKET_CREATURE_SLOT_4_ID,
    MARKET_CREATURE_SLOT_5_ID, MARKET_CREATURE_SLOT_6_ID
};

// Up to seven other players can receive a gift.
enum EGiveRecipientId {
    GIVE_RECIPIENT_SLOT_0_ID = 0x46,
    GIVE_RECIPIENT_SLOT_1_ID, GIVE_RECIPIENT_SLOT_2_ID,
    GIVE_RECIPIENT_SLOT_3_ID, GIVE_RECIPIENT_SLOT_4_ID,
    GIVE_RECIPIENT_SLOT_5_ID, GIVE_RECIPIENT_SLOT_6_ID
};

class slider;

// Retail bug: All five windows compare m_lastHoverId on the first
// mouse move without initializing it in their constructors.
class TTradeResourceWindow : public CAdvPopup {
    void SetWidgetOn(i16 id);
    void SetWidgetOff(i16 id);
    void SetWidgetDisabled(i16 id);
    void SetupNewTrade();
    slider* m_resourceSlider;
    i32 m_lastHoverId;
    void ComputeTradeRatios(i32 inLeftResource, i32 inRightResource,
                            i32* iInTradeRatio, i32* bInLeftDenominated,
                            i32* iInMaxUnitsToTrade);

public:
    TTradeResourceWindow(i32 x2, i32 y2);
    void Update(bool bUpdate);
private:
    void SetRolloverText(i32 codeY);
public:
    virtual i32 WindowHandler(message& msg);
    virtual ~TTradeResourceWindow();
};

class TGiveResourceWindow : public CAdvPopup {
    void SetWidgetOn(i16 id);
    void SetWidgetOff(i16 id);
    void SetWidgetDisabled(i16 id);
    void SetupNewTrade();
    void ComputeTradeRatios(i32 inLeftResource, i32 inRightResource,
                            i32* iInTradeRatio, i32* bInLeftDenominated,
                            i32* iInMaxUnitsToTrade);
public:
    // DoMarket fills one color per eligible opponent or ally. The
    // rollover text uses the same slot number to look up that color.
    i32 m_recipientCount;
    i32 m_slotPlayerColor[kNumPlayers - 1];
    i32 m_field80;
    slider* m_resourceSlider;
    i32 m_lastHoverId;

    TGiveResourceWindow(i32 x2, i32 y2);
    void Update(bool bUpdate);
private:
    void SetRolloverText(i32 codeY);
public:
    virtual i32 WindowHandler(message& msg);
    virtual ~TGiveResourceWindow();
};

class TBuyArtifactWindow : public CAdvPopup {
    void SetWidgetOn(i16 id);
    void SetWidgetOff(i16 id);
    void SetWidgetDisabled(i16 id);
    void SetupNewTrade();
    void ComputeTradeRatios(i32 inLeftResource, i32 inRightResource,
                            i32* iInTradeRatio, i32* bInLeftDenominated,
                            i32* iInMaxUnitsToTrade);
    i32 m_lastHoverId;

public:
    TBuyArtifactWindow(i32 x2, i32 y2);
    void Update(bool bUpdate);
private:
    void SetRolloverText(i32 codeY);
public:
    virtual i32 WindowHandler(message& msg);
    virtual ~TBuyArtifactWindow();
};

class TSellArtifactWindow : public CAdvPopup {
private:
    i32 m_lastHoverId;
    void SetWidgetOn(i16 id);
    void SetWidgetOff(i16 id);
    void SetWidgetDisabled(i16 id);
    void ComputeTradeRatios(i32 inLeftResource, i32 inRightResource,
                            i32* iInTradeRatio, i32* bInLeftDenominated,
                            i32* iInMaxUnitsToTrade);
    void SetupNewTrade();
    void UpdateMarketBackpack();
    void increment_backpack_start();
    void decrement_backpack_start();
    void update_sell_artifact_widget(message& msg, i32 i);
    // The HD edition's pane (UI.Ext.ArtMerchantDlg): the fifth
    // miscellaneous slot can be sold, a sale from the backpack offers
    // the next artifact of the place at once, and the wheel turns the
    // backpack strip.
    static bool HasHDSellPane();
    void UpdateMisc5Place();
    bool OfferNextFromBackpack(i32 soldOffer);

public:
    TSellArtifactWindow(i32 x2, i32 y2);
    void Update(bool bUpdate);
private:
    void SetRolloverText(i32 codeY);
public:
    virtual i32 WindowHandler(message& msg);
    virtual ~TSellArtifactWindow();
};

class TSellCreatureWindow : public CAdvPopup {
private:
    void SetWidgetOn(i16 id);
    void SetWidgetOff(i16 id);
    void SetWidgetDisabled(i16 id);
    void ComputeTradeRatios(i32 inLeftResource, i32 inRightResource,
                            i32* iInTradeRatio, i32* bInLeftDenominated,
                            i32* iInMaxUnitsToTrade);
    void SetupNewTrade();
    slider* m_creatureSlider;
    i32 m_lastHoverId;

public:
    TSellCreatureWindow(i32 x2, i32 y2);
    void Update(bool bUpdate);
private:
    void SetRolloverText(i32 codeY);
public:
    virtual i32 WindowHandler(message& msg);
    virtual ~TSellCreatureWindow();
};

i32 get_market_value(EGameResource resource);

extern hero* g_dealHero;
void DoTradingPost();
void DoMarketplace();
// The HD edition's B key in a town: the marketplace, from any town once
// the player owns one with a Marketplace, at the rate of the player's
// marketplaces. The visiting hero deals (sells artifacts) only in a town
// with its own Marketplace (none on the adventure map, currentTown
// NULL). Returns false when the player has none.
class town;
bool DoKingdomMarketplace(town* currentTown);
void DoArtifactMerchants();
void DoFreelancersGuild(hero* inHero);
void DoFreelancersGuild(const town* currentTown);
void DoBlackMarket(hero* inHero, TArtifact* blackArtifacts);
i32 artifactOfferPrice(TArtifact item, i32 resource, i32 markets);

// Town markets use the number of active marketplaces, capped at the
// last table row. The three adventure map traders always use row five.
enum EMarketRate {
    ADVENTURE_MARKET_COUNT = 5,
    MARKETPLACE_COUNT_LIMIT = 10
};
extern float fTradingPostEfficency[MARKETPLACE_COUNT_LIMIT + 1];
extern float fArtifactEfficency[MARKETPLACE_COUNT_LIMIT + 1];
extern float fCreatureEfficency[MARKETPLACE_COUNT_LIMIT + 1];

double get_trade_ratio(EGameResource source, EGameResource dest,
                       double efficiency);

#endif
