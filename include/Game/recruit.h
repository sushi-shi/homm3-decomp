#ifndef HOMM3_RECRUIT_H
#define HOMM3_RECRUIT_H
#include "creaturetype_fwd.h"

#include <string.h>

#include "basemgr.h"
#include "palette.h"
#include "slider.h"
#include "window.h"

class armyGroup;
class button;
class hero;
class iconWidget;
class recruitUnit;
class town;

void GetMonsterCost(int monId, int* resCost);
void get_upgrade_cost(enum TCreatureType creature, enum TCreatureType upgrade,
    long amount, long* cost);
void QuickViewRecruit(town* newTown, int newDwellingIndex);
void QuickViewRecruit(enum TCreatureType MonType, short* numMon);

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
    // Per creature card (slot 0..3): the sprite, the selection frame and
    // the alignment background beneath them.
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

enum ERecruitCreatureSlot {
    RECRUIT_SLOT_0 = 0,
    RECRUIT_SLOT_1 = 1,
    RECRUIT_SLOT_2 = 2,
    RECRUIT_SLOT_3 = 3
};

// The recruit dialog's own window and its quick-view twin. Both derive
// DIRECTLY from heroWindow, not from CHeroWindowEx. The constructor,
// add_creature_widgets, Open and Update now close TRecruitWindow's own
// 0x20-byte tail exactly.

class TRecruitWindow : public heroWindow {
public:
    recruitUnit* m_recruitInfo;
    button* m_acceptButton;
    // Same ctor installs RECRUIT_MAXIMUM_ID (0x214) here.
    button* m_maximumButton;
    // Quantity control: update sets resolution=maxAvail+1 and state=numberToBuy.
    slider* m_quantitySlider;
    iconWidget* m_creatureWidgets[4];

    TRecruitWindow(int x2, int y2, int altResource,
                   recruitUnit* recruit_info);
    virtual ~TRecruitWindow();
    void add_creature_widgets(long start_x, long start_y, long name_y,
                              TCreatureType creature, long slot);
};

// The menu recruitUnit::Open parks before switching to the default one,
// and the menu ::Close puts back. Spelled through the HMENU handle tag
// rather than HMENU so this header keeps its promise not to drag
// <windows.h> into its five consumers.
extern struct HMENU__* hmnuRecruitSave;

class TRecruitQuickWindow : public heroWindow {
public:
    TRecruitQuickWindow(int x2, int y2);
    virtual ~TRecruitQuickWindow();
};

//   0x48 type          ctor1/2 store -1, ctor3 stores 0x62, Close
//                      compares 0x62
//   0x4c view_only     ctor1/2 store 0 (byte), ctor3 a setne result,
//                      Update reads it as a byte
//   0x50 monsterType   ctor arg, indexes the creature-record table
//   0x54 numAvail      short*; Update stores available[slot] into it
//   0x58 selectedPos.  ctors zero it, Update reads it as the default
//                      slot and as a widget-code offset
//   0x5c-0x68 MonType1..4 / 0x6c-0x78 available[4] - the ctor arg pairs
//   0x7c thisHero      ctor2 arg; Update passes it to hero::HasArtifact
//   0x84 goldPerTroop / 0x88 altResource / 0x8c resourcesPerTroop -
//                      the UpdateCost outputs
//   0x90 bInTownMainScreen  ctor3 arg, Close reads it
//   0x98 currArmyGroup / 0x9c bCurrArmyGroupIsTownGarrison - ctor1 args
//   0xa4 updateNeeded  Close reads it
//   0xac maxAvail / 0xb0 totalGold / 0xb4 totalResources /
//   0xb8 numberToBuy   Update computes and displays all four
class recruitUnit : public baseManager {
private:
    int CurrentSpriteFrame[4];

public:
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

    int type;
    bool view_only;
    TCreatureType monsterType;
    short* numAvail;
    int selectedPosition;
    TCreatureType MonType1;
    TCreatureType MonType2;
    TCreatureType MonType3;
    TCreatureType MonType4;
    short* available[4];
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
    long totalGold;
    int totalResources;
    int numberToBuy;
    // What opened this recruit. The two dialog flavours above leave -1;
    // only the town constructor tags itself, and ::Close tests the tag
    // before it refreshes the town page behind the dialog.
    enum ERecruitSource {
        RECRUIT_SOURCE_NONE = -1,
        RECRUIT_SOURCE_TOWN = 0x62
    };

    recruitUnit(town* newTown, int newDwellingIndex, int bInInTownMainScreen);

    // The definition follows GetMonsterCost in recruit.cpp.
    void UpdateCost();
    virtual int Open(int newPriority);
    virtual void Close();
    virtual int Main(message& msg);

    void Update(bool new_monster, long slot);
    void SetRolloverText(int codeY);
};

#endif
