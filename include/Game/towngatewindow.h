#ifndef HOMM3_TOWNGATEWINDOW_H
#define HOMM3_TOWNGATEWINDOW_H

#include <vector>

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
    void AddTown(int new_town);
    using CAdvPopup::DoModal;
    void DoModal();
    virtual int WindowHandler(message& msg);

private:
    static void TownGateSliderCallback(int state, heroWindow* parent_window);
    void UpdateTownLocators();
    void UpdateTownLocator(int i);

    typedef std::vector<int> TownVector;
    TownVector Towns;
    int topTown;
    int selectedTown;
    bool adventure_spell;
};


class iconWidget;
class textWidget;
class town;

// HD's Town Portal window (UI.Ext.TownPortalDlg): every town of the
// player and then of the allies, each with its portrait and name, nine
// rows at a time. Clicking a town marks it and shows it on the radar;
// OK takes the marked town when it is free and not the hero's own,
// on the player's turn. A right click shows the town's quick view.
//
//   +---------------------------+
//   |        Town Portal        |  325 x 567, in the player's colours
//   |          [scroll]         |
//   |    Select a destination   |
//   |  [pic] Town name       |^ |  nine rows of 32 pixels
//   |  [pic] Town name       |  |
//   |   ...                  |v |
//   |  [OK]               [X]    |
//   +---------------------------+
class TTownPortalWindow : public CAdvPopup {
public:
    explicit TTownPortalWindow(const class hero* caster);
    virtual ~TTownPortalWindow();
    // The chosen town, or NO_TOWN_ID.
    int Choose();
    virtual int WindowHandler(message& msg);

private:
    enum {
        WIDTH = 325,
        HEIGHT = 567,
        ROWS = 9,
        ROW_HEIGHT = 32,
        TITLE_ID = 1,
        SELECT_TEXT_ID = 2,
        ICON_ID = 3,
        PORTRAIT_ID = 10,
        NAME_ID = 100,
        MARK_ID = 300,
        SLIDER_ID = 1000
    };
    static void SliderMoved(int position, heroWindow* window);
    bool Greyed(const town* entry) const;
    void ShowRows();
    void Mark(int index);

    std::vector<int> m_towns;
    int m_heroTown;
    int m_top;
    int m_marked;
    iconWidget* m_portraits[ROWS];
    textWidget* m_names[ROWS];
    iconWidget* m_marks[ROWS];
};

#endif
