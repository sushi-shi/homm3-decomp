#ifndef HOMM3_HILLFORTWINDOW_H
#define HOMM3_HILLFORTWINDOW_H

#include "armygrp.h"
#include "window.h"

class message;

extern const float hill_fort_discount[7];

static void UpdateHillFort(bool update);
static int HillFortWindowHandler(message& msg);

class THillFortWindow : public heroWindow {
    friend void UpdateHillFort(bool update);
public:
    enum EWidgetIDs {
        BACKGROUND_ID = 200,
        ROLLOVER_ID = 201,
        TITLE_ID = 202,
        HERO_PORTRAIT_ID = 203,
        UPGRADE_ALL_BUTTON_ID = 204,
        CREATURE_PORTRAIT_1_ID = 205,
        CREATURE_PORTRAIT_2_ID = 206,
        CREATURE_PORTRAIT_3_ID = 207,
        CREATURE_PORTRAIT_4_ID = 208,
        CREATURE_PORTRAIT_5_ID = 209,
        CREATURE_PORTRAIT_6_ID = 210,
        CREATURE_PORTRAIT_7_ID = 211,
        CREATURE_NUM_1_ID = 212,
        CREATURE_NUM_2_ID = 213,
        CREATURE_NUM_3_ID = 214,
        CREATURE_NUM_4_ID = 215,
        CREATURE_NUM_5_ID = 216,
        CREATURE_NUM_6_ID = 217,
        CREATURE_NUM_7_ID = 218,
        GOLD_ICON_1_ID = 219,
        GOLD_ICON_2_ID = 220,
        GOLD_ICON_3_ID = 221,
        GOLD_ICON_4_ID = 222,
        GOLD_ICON_5_ID = 223,
        GOLD_ICON_6_ID = 224,
        GOLD_ICON_7_ID = 225,
        GOLD_COST_1_ID = 226,
        GOLD_COST_2_ID = 227,
        GOLD_COST_3_ID = 228,
        GOLD_COST_4_ID = 229,
        GOLD_COST_5_ID = 230,
        GOLD_COST_6_ID = 231,
        GOLD_COST_7_ID = 232,
        RES_ICON_1_ID = 233,
        RES_ICON_2_ID = 234,
        RES_ICON_3_ID = 235,
        RES_ICON_4_ID = 236,
        RES_ICON_5_ID = 237,
        RES_ICON_6_ID = 238,
        RES_ICON_7_ID = 239,
        RES_COST_1_ID = 240,
        RES_COST_2_ID = 241,
        RES_COST_3_ID = 242,
        RES_COST_4_ID = 243,
        RES_COST_5_ID = 244,
        RES_COST_6_ID = 245,
        RES_COST_7_ID = 246,
        TOTAL_RES_ICON_1_ID = 247,
        TOTAL_RES_ICON_2_ID = 248,
        TOTAL_RES_ICON_3_ID = 249,
        TOTAL_RES_ICON_4_ID = 250,
        TOTAL_RES_ICON_5_ID = 251,
        TOTAL_RES_ICON_6_ID = 252,
        TOTAL_RES_ICON_7_ID = 253,
        TOTAL_RES_COST_1_ID = 254,
        TOTAL_RES_COST_2_ID = 255,
        TOTAL_RES_COST_3_ID = 256,
        TOTAL_RES_COST_4_ID = 257,
        TOTAL_RES_COST_5_ID = 258,
        TOTAL_RES_COST_6_ID = 259,
        TOTAL_RES_COST_7_ID = 260,
        UPGRADE_BUTTON_1_ID = 261,
        UPGRADE_BUTTON_2_ID = 262,
        UPGRADE_BUTTON_3_ID = 263,
        UPGRADE_BUTTON_4_ID = 264,
        UPGRADE_BUTTON_5_ID = 265,
        UPGRADE_BUTTON_6_ID = 266,
        UPGRADE_BUTTON_7_ID = 267
    };

    enum { NWIDGETS = 60 };

    // One upgrade row.
    struct TUpgradeSlot {
        char m_countText[10];
        char m_goldCost[10];
        char m_resourceCost[12];
        long m_cost[NUM_RESOURCES];
        int m_resourceIndex;
        TCreatureType m_type;                 // (TCreatureType domain)
        int m_count;
        int m_level;
        int m_state;
    };

    // slot[].state and UpgradeAllButtonState share this domain.
    enum EUpgradeState {
        UPGRADE_STATE_NONE = 0,
        UPGRADE_STATE_AFFORDABLE = 1,
        UPGRADE_STATE_TOO_EXPENSIVE = 2
    };

    THillFortWindow();
    virtual ~THillFortWindow();
    void DoModal();

private:
    TUpgradeSlot slot[armyGroup::ARMY_GROUP_SLOT_COUNT];
    // The summed upgrade cost of every upgradable slot: a resource row
    // (GOLD-indexed, checked by CanAfford against the player's resources).
    long totalCost[NUM_RESOURCES];
    int UpgradeAllButtonState;
    const widget* RolloverWidget;

public:
    friend int HillFortWindowHandler(message& msg);

private:
    int convertID2HelpID(int id) const;
    void HandleClick(message& msg);
    void Recalculate(bool DrawDimmedButtons);
    void UpgradeSlot(int which, bool show_message);
private:
    friend int HillFortWindowHandler(message& msg);
    void UpgradeAll();

    TCreatureType GetCreatureType(int slotnum) const { return slot[slotnum].m_type; }
};

#endif
