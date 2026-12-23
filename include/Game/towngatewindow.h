#ifndef HOMM3_TOWNGATEWINDOW_H
#define HOMM3_TOWNGATEWINDOW_H

#include <vector>

#include "fixed_ints.h"
#include "advmgr_popup.h"

class TTownGateWindow : public CAdvPopup {
public:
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

    TTownGateWindow(bool _adventure_spell);
    virtual ~TTownGateWindow();
    void AddTown(i32 new_town);
    using CAdvPopup::DoModal;
    void DoModal();
    virtual i32 WindowHandler(message& msg);

private:
    static void TownGateSliderCallback(i32 state, heroWindow* parent_window);
    void UpdateTownLocators();
    void UpdateTownLocator(i32 i);

    typedef std::vector<i32> TownVector;
    TownVector Towns;
    i32 topTown;
    i32 selectedTown;
    bool adventure_spell;
};

#endif
