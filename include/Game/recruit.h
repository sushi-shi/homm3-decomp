#ifndef HOMM3_RECRUIT_H
#define HOMM3_RECRUIT_H

#include "armygrp.h"
#include "artifact_type.h"
#include "basemgr.h"
#include "window.h"

class button;
class hero;
class iconWidget;
class recruitUnit;
class slider;
class town;

void GetMonsterCost(TCreatureType monId, int (&resCost)[NUM_RESOURCES]);
void get_upgrade_cost(enum TCreatureType creature, enum TCreatureType upgrade,
    long amount, long (&cost)[NUM_RESOURCES]);
TCreatureType siege_artifact_to_creature(TArtifact engine);
void QuickViewRecruit(town* newTown, int newDwellingIndex);
void QuickViewRecruit(enum TCreatureType MonType, short* numMon);

// The full dialog and quick view share IDs for the creature portrait,
// availability and cost. Four consecutive IDs are reserved for each
// layer of the creature cards.
enum ERecruitWidgetId {
    RECRUIT_COST_LABEL_ID = 0x1f4,
    RECRUIT_COST_GOLD_ICON_ID = 0x1f8,
    RECRUIT_COST_RESOURCE_ICON_ID = 0x1fc,
    RECRUIT_COST_GOLD_ID = 0x200,
    RECRUIT_COST_RESOURCE_ID = 0x204,
    RECRUIT_AVAILABLE_LABEL_ID = 0x208,
    RECRUIT_AVAILABLE_ID = 0x209,
    RECRUIT_QUANTITY_LABEL_ID = 0x20d,
    RECRUIT_QUANTITY_ID = 0x20e,
    RECRUIT_TOTAL_LABEL_ID = 0x20f,
    RECRUIT_TOTAL_GOLD_ICON_ID = 0x210,
    RECRUIT_TOTAL_RESOURCE_ICON_ID = 0x211,
    RECRUIT_TOTAL_GOLD_ID = 0x212,
    RECRUIT_TOTAL_RESOURCE_ID = 0x213,
    RECRUIT_MAXIMUM_ID = 0x214,
    RECRUIT_CREATURE_ICON_0_ID = 0x216,
    RECRUIT_CREATURE_0_ID = 0x21a,
    RECRUIT_CREATURE_1_ID = 0x21b,
    RECRUIT_CREATURE_2_ID = 0x21c,
    RECRUIT_CREATURE_3_ID = 0x21d,
    RECRUIT_CREATURE_BACKGROUND_0_ID = 0x21e,
    RECRUIT_CREATURE_NAME_ID = 0x222,
    RECRUIT_TITLE_ID = 0x226,
    RECRUIT_COST_FRAME_ID = 0x227,
    RECRUIT_TOTAL_FRAME_ID = 0x228,
    RECRUIT_AVAILABLE_FRAME_ID = 0x229,
    RECRUIT_QUANTITY_FRAME_ID = 0x22a,
    RECRUIT_SLIDER_ID = 0x22f,
    RECRUIT_STATUS_BAR_ID = 0x230,
    RECRUIT_STATUS_ID = 0x231,
    RECRUIT_CANCEL_ID = 0x7801,
    RECRUIT_ACCEPT_ID = 0x7802
};

#define RECRUIT_SLOT_COUNT (RECRUIT_CREATURE_3_ID - RECRUIT_CREATURE_0_ID + 1)

class TRecruitWindow : public heroWindow {
public:
    recruitUnit* m_recruitInfo;
    button* m_acceptButton;
    button* m_maximumButton;
    // One position per quantity from zero through maxAvail.
    slider* m_quantitySlider;
    iconWidget* m_creatureWidgets[RECRUIT_SLOT_COUNT];

    TRecruitWindow(int x2, int y2, int altResource,
                   recruitUnit* recruit_info);
    virtual ~TRecruitWindow();
private:
    void add_creature_widgets(long start_x, long start_y, long name_y,
                              TCreatureType creature, long slot);
};

class TRecruitQuickWindow : public heroWindow {
public:
    TRecruitQuickWindow(int x2, int y2);
    virtual ~TRecruitQuickWindow();
};

// The manager holds up to four creature choices. Each available entry
// points at the stock to debit for that choice.
// The HD edition's window that recruits from every dwelling of a town at
// once (a click on the fort icon of the town screen). One column per
// built dwelling level, highest levels planned first: the creature (a
// click switches between the basic and the upgraded creature when the
// dwelling offers both), the number left for hire, the number to buy
// (typed, with the slider or the minimum and maximum buttons) and its
// cost, and the total cost below. Maximum fills the levels from the
// highest one that is not yet full down, or empties them all when every
// level is full. Recruit buys into army, each level onto the largest
// stack of its kind or into an empty slot; a level that finds no room is
// skipped and costs nothing. Only for the owner of the town; buying only
// in the owner's turn. Returns whether anything was bought.
bool RecruitAllFromTown(town* recruitTown, armyGroup* army);

class recruitUnit HOMM3_FINAL : public baseManager {
public:
    // Milliseconds between creature animation frames.
    enum EWidgetIDs { DELAY = 100 };

private:
    int CurrentSpriteFrame[RECRUIT_SLOT_COUNT];

public:
    recruitUnit();
    recruitUnit(town* newTown, int newDwellingIndex, int bInInTownMainScreen);
    recruitUnit(armyGroup* newGroup, bool bGroupIsTownGarrison,
        TCreatureType _MonType1, short* _numMon1,
        TCreatureType _MonType2, short* _numMon2,
        TCreatureType _MonType3, short* _numMon3,
        TCreatureType _MonType4, short* _numMon4);
    recruitUnit(hero* _thisHero,
        TCreatureType _MonType1, short* _numMon1,
        TCreatureType _MonType2, short* _numMon2,
        TCreatureType _MonType3, short* _numMon3,
        TCreatureType _MonType4, short* _numMon4);

    // TOWN for a town dwelling, -1 for a hero or an army group.
    int type;
    bool view_only;
    TCreatureType monsterType;
    short* numAvail;
    int selectedPosition;
    TCreatureType MonType1;
    TCreatureType MonType2;
    TCreatureType MonType3;
    TCreatureType MonType4;
    short* available[RECRUIT_SLOT_COUNT];
    hero* thisHero;
    int* availSource;
    long goldPerTroop;
    int altResource;
    int resourcesPerTroop;
    int bInTownMainScreen;
    heroWindow* errorWin;
    armyGroup* currArmyGroup;
    bool bCurrArmyGroupIsTownGarrison;
    int addIndex;
    int updateNeeded;
    int errorExit;
    int maxAvail;
    void UpdateCost();
    long totalGold;
    int totalResources;
    int numberToBuy;

    virtual int Main(message& msg);
    virtual int Open(int newPriority);
    virtual void Close();

    void Update(bool new_monster, long slot);
    // Set the count to buy, within what can be afforded, and redraw.
    void SetQuantity(int count);
    void SetRolloverText(int codeY);
};

#endif
