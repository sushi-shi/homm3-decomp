#ifndef HOMM3_TOWNGATEWINDOW_H
#define HOMM3_TOWNGATEWINDOW_H

#include <vector>

#include "advmgr_popup.h"

static void TownGateSliderCallback(int state, heroWindow* parentWindow);

class TTownGateWindow : public CAdvPopup {
public:
    // Complete's constructor independently uses every value in the same
    // roles.
    enum EWidgetIDs {
        BACKGROUND_ID = 0,
        TITLE_TEXT_ID = 1,
        SELECT_TEXT_ID = 2,
        ICON_ID = 3,
        TOWN_0_ID = 4,
        TOWN_1_ID = 5,
        TOWN_2_ID = 6,
        TOWN_3_ID = 7,
        TOWN_4_ID = 8,
        TOWN_5_ID = 9,
        TOWN_6_ID = 10,
        TOWN_7_ID = 11,
        TOWN_8_ID = 12,
        SELECTOR_ID = 13,
        SLIDER_ID = 14,
        NUM_TOWN_ENTRIES = 9
    };

private:
    typedef std::vector<int> TownVector;
    TownVector Towns;
    int topTown;
    int selectedTown;
    bool adventure_spell;

public:
    TTownGateWindow(bool _adventure_spell);
    virtual ~TTownGateWindow();
    void AddTown(int new_town);

private:
    void UpdateTownLocator(int i);

public:
    friend void TownGateSliderCallback(int state, heroWindow* parentWindow);
    void DoModal();
    virtual int WindowHandler(message& msg);

private:
    void UpdateTownLocators();
};

#endif
