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


class iconWidget;
class textWidget;
class town;

// HD's Town Portal window (UI.Ext.TownPortalDlg): every town of the
// player and then of the allies, each with its portrait and name, nine
// rows at a time. Clicking a town marks it and shows it on the radar;
// OK takes the marked town when it is free and not the hero's own,
// on the player's turn. A right click shows the town's quick view.
//
// The Castle Gate of an Inferno town uses it too, for the towns with a
// gate: the player's, and with HD+ those of the allies. The town the hero
// leaves is listed, greyed as every town with a visiting hero, and the
// radar stays.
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
    // caster: the hero casting the spell, or NULL for the Castle Gate.
    explicit TTownPortalWindow(const class hero* caster);
    virtual ~TTownPortalWindow();
    // The chosen town, or NO_TOWN_ID.
    i32 Choose();
    virtual i32 WindowHandler(message& msg);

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
    // m_marked while no town is marked.
    enum { NO_MARK = -1 };
    // The rows with a stripe above and below each, and the buttons under
    // them.
    enum ELayout {
        ROWS_X = 32,
        ROWS_Y = 163,
        SLIDER_X = 277,
        // Rows a click beside the slider's box moves the list.
        SLIDER_PAGE = 18,
        OK_X = ROWS_X,
        CANCEL_X = 228,
        BUTTONS_Y = 483
    };
    // tp_sel.def, laid over the portrait of a row.
    enum EMarkFrame { MARK_FRAME_EMPTY = 0, MARK_FRAME_MARKED = 1 };
    // itpa.def, for a row without a town.
    enum { EMPTY_PORTRAIT_FRAME = 0 };
    static void SliderMoved(i32 position, heroWindow* window);
    bool Reaches(const town* entry) const;
    bool Greyed(const town* entry) const;
    void ShowRows();
    void Mark(i32 index);

    std::vector<i32> m_towns;
    bool m_castleGate;
    i32 m_heroTown;
    i32 m_top;
    i32 m_marked;
    iconWidget* m_portraits[ROWS];
    textWidget* m_names[ROWS];
    iconWidget* m_marks[ROWS];
};

#endif
