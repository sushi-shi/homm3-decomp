#ifndef HOMM3_RECRUIT_H
#define HOMM3_RECRUIT_H
#include "creaturetype_fwd.h"

#include "va.h"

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

void getMonsterCost(int monId, int* resCost);
void getUpgradeCost(enum TCreatureType creature, enum TCreatureType upgrade,
    long amount, long* cost);
void quickViewRecruit(town* newTown, int newDwellingIndex);
void quickViewRecruit(enum TCreatureType monType, short* numMon);

// Recruit-window widget ids, fixed by the constructor's widget ids and by
// recruitUnit::Main's retail switch tables. The quick-view window reuses
// the cost, availability and creature-card ids for its own widgets. Names
// are invented from each widget's role; no native enumerator survives.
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
// DIRECTLY from heroWindow, not from CHeroWindowEx: their retail
// destructors (0x54fb20 / 0x5516e0) store ONE vptr (0x640c4c /
// 0x640c7c) and then call heroWindow::~heroWindow (0x5fea80) - an
// intermediate class with its own vtable would have stored its vptr
// first. The constructor, add_creature_widgets, Open and Update now close
// TRecruitWindow's own 0x20-byte tail exactly.

// Three widget handles are byte-proven, by recruitUnit::Update's enable pass
// (0x550306..0x5503b7): +0x50 is enabled only when
// numberToBuy != 0 && maxAvail > 0 && !view_only (the confirm
// control), +0x54 on maxAvail > 0 && !view_only, and +0x58 is the
// dialog's slider - the same pass drives its SetResolution/SetState
// slots. Their NAMES are unattested, so they keep ordinal
// placeholders. The constructor proves +0x4c is recruit_info and proves
// +0x50/+0x54 are button pointers: their derived-to-widget conversions
// materialize the exact temporary consumed by vector<widget*>::push_back.
class TRecruitWindow : public heroWindow {
public:
    recruitUnit* m_recruitInfo;
    // Retail ctor 0x54e850 installs RECRUIT_ACCEPT_ID (0x7802) here;
    // update enables it only for a valid, nonzero purchase quantity.
    button* m_acceptButton;
    // Same ctor installs RECRUIT_MAXIMUM_ID (0x214) here.
    button* m_maximumButton;
    // Quantity control: update sets resolution=maxAvail+1 and state=numberToBuy.
    // These three names are role-derived; no original member names recovered.
    slider* m_quantitySlider;
    // Four creature portraits, byte-proven by
    // add_creature_widgets' [this + slot*4 + 0x5c] stores. recruitUnit::Open
    // allocates 0x6c bytes for this class, closing the tail exactly.
    iconWidget* m_creatureWidgets[4];

    TRecruitWindow(int x2, int y2, int altResource,
                   recruitUnit* recruitInfo);
    virtual ~TRecruitWindow();
    void addCreatureWidgets(long startX, long startY, long nameY,
                              TCreatureType creature, long slot);
};
SIZE(TRecruitWindow, 0x6c);

// recruit.obj's own .bss 0x69d5f4 - the menu recruitUnit::Open parks
// before switching to the default one, and the menu ::Close puts back.
// Spelled through the HMENU handle tag rather than HMENU so this header
// keeps its promise not to drag <windows.h> into its five consumers.
extern struct HMENU__* g_recruitSavedMenu;

// The game palette uses indices 31 and 36 for normal and selected recruit
// borders, index 45 for level-up selection, and indices starting at 64 for players.
extern TPalette16* g_systemPalette;

class TRecruitQuickWindow : public heroWindow {
public:
    TRecruitQuickWindow(int x2, int y2);
    virtual ~TRecruitQuickWindow();
};

// PROVEN layout. Base is baseManager (0x38): all three retail
// constructors (0x551350 / 0x551460 / 0x551560) open with
// `call baseManager::baseManager` (0x44d530) and then store the vptr
// 0x640c70 at [this], and recruitUnit::Close (0x5502d0) parks
// baseManager::status at [this+0x34]. Own fields 0x38..0xbb, size
// 0xbc.

// Every named field below is byte-proven on THIS image; the Dreamcast
// roster (via the Ghidra struct recovery) supplies only the spellings,
// and its offsets line up one-for-one:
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
// The gaps (0x38, 0x80, 0x94, 0xa0, 0xa8) stay padding: the Dreamcast
// names them but no retail body reconstructed here touches them.
class recruitUnit : public baseManager {
public:
    // Dreamcast array type 0x3dcc: four ints; NH3API agrees at +0x38.
    int m_currentSpriteFrame[4];
    int m_type;
    unsigned char m_viewOnly;
    TCreatureType m_monsterType;
    short* m_numAvail;
    int m_selectedPosition;
    TCreatureType m_monType1;
    TCreatureType m_monType2;
    TCreatureType m_monType3;
    TCreatureType m_monType4;
    short* m_available[4];
    hero* m_thisHero;
    // Dreamcast primitive pointer 0x474 and NH3API: int* at +0x80.
    int* m_availSource;
    long m_goldPerTroop;
    int m_altResource;
    int m_resourcesPerTroop;
    int m_inTownMainScreen;
    // Dreamcast pointer 0x4811 and NH3API: heroWindow* at +0x94.
    heroWindow* m_errorWin;
    armyGroup* m_currArmyGroup;
    unsigned char m_currArmyGroupIsTownGarrison;
    // Naturally aligned at +0xa0 between the +0x9c flag and +0xa4 updateNeeded.
    int m_addIndex;

    recruitUnit(armyGroup* newGroup, unsigned char groupIsTownGarrison,
        TCreatureType monType1, short* numMon1,
        TCreatureType monType2, short* numMon2,
        TCreatureType monType3, short* numMon3,
        TCreatureType monType4, short* numMon4);
    recruitUnit(hero* thisHero,
        TCreatureType monType1, short* numMon1,
        TCreatureType monType2, short* numMon2,
        TCreatureType monType3, short* numMon3,
        TCreatureType monType4, short* numMon4);
    int m_updateNeeded;
    int m_errorExit;
    int m_maxAvail;
    long m_totalGold;
    int m_totalResources;
    int m_numberToBuy;
    // What opened this recruit. The two dialog flavours above leave -1;
    // only the town constructor tags itself, and ::Close tests the tag
    // before it refreshes the town page behind the dialog. The 0x62
    // spelling is retail's own immediate, stored and compared; the name
    // is the house ordinal placeholder.
    enum ERecruitSource {
        RECRUIT_SOURCE_NONE = -1,
        RECRUIT_SOURCE_TOWN = 0x62
    };

    recruitUnit(town* newTown, int newDwellingIndex, int inInTownMainScreen);

    // The definition follows GetMonsterCost in recruit.cpp, as Dreamcast's
    // recruit.cpp line table attests. VC6 auto-inlines this ordinary helper
    // at the recruitUnit call sites; Mac retains calls to its own body.
    void updateCost();
    // The three baseManager slots of vtable 0x640c70. Only Close is
    // reconstructed; the other two are declared so the class is
    // concrete, which is what `new recruitUnit(...)` at the fort page's
    // buy button and the refugee camp's frame-built one in events.obj
    // (0x4a4600) both need.
    virtual int open(int newPriority) OVERRIDE;      // slot 0, 0x54fea0
    virtual void close() OVERRIDE;                   // slot 1, 0x5502d0
    virtual int main(message& msg) OVERRIDE;         // slot 2, 0x550940

    void update(bool newMonster, long slot);
    void setRolloverText(int codeY);
};
SIZE(recruitUnit, 188);

#endif  /* HOMM3_RECRUIT_H */
