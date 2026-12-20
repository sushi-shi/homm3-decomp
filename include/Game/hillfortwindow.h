#ifndef HOMM3_HILLFORTWINDOW_H
#define HOMM3_HILLFORTWINDOW_H

#include "va.h"

#include "armygrp.h"
#include "window.h"

struct message;

extern const float hill_fort_discount[kNumCreatureLevels];

static void UpdateHillFort(bool bFirstUpdate);
static int HillFortWindowHandler(message& msg);

class THillFortWindow : public heroWindow {
    friend void UpdateHillFort(bool bFirstUpdate);
    friend int HillFortWindowHandler(message& msg);

public:
    THillFortWindow();
    virtual ~THillFortWindow();
    void DoModal();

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

    // Each row holds the creature count and the two costs as display text.
    struct TUpgradeSlot {
        char m_countText[10];             // +0x00
        char m_goldCost[10];              // +0x0a
        char m_resourceCost[12];          // +0x14
        long m_cost[NUM_RESOURCES];       // +0x20
        int m_resourceIndex;              // +0x3c
        TCreatureType m_type;             // +0x40
        int m_count;                      // +0x44
        int m_level;                      // +0x48
        int m_state;                      // +0x4c
    };

    // Both upgrade buttons use the same three icon colors.
    enum EUpgradeState {
        UPGRADE_STATE_NONE = 0,
        UPGRADE_STATE_AFFORDABLE = 1,
        UPGRADE_STATE_TOO_EXPENSIVE = 2,
        UPGRADE_STATE_COUNT
    };

private:
    TUpgradeSlot slot[armyGroup::ARMY_GROUP_SLOT_COUNT];  // +0x4c
    long totalCost[NUM_RESOURCES];                      // +0x27c
    int UpgradeAllButtonState;                          // +0x298
    enum { NWIDGETS = 60 };

    const widget* RolloverWidget;                       // +0x29c

    int convertID2HelpID(int id) const;
    void HandleClick(message& msg);
    void Recalculate(bool DrawDimmedButtons);
    void UpgradeSlot(int which, bool show_message);
    void UpgradeAll();

    DC_ADDRESS(0x0d7764, 0x10)
    DC_LOC(170, 1)
    TCreatureType GetCreatureType(int slotnum) const { return slot[slotnum].m_type; }
};
SIZE(THillFortWindow, 0x2a0);

#endif  /* HOMM3_HILLFORTWINDOW_H */
