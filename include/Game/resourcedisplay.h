#ifndef HOMM3_RESOURCEDISPLAY_H
#define HOMM3_RESOURCEDISPLAY_H

#include "armygrp.h"
#include "subwindow.h"

class bitmapBorder;
class border;
class heroWindow;
class iconWidget;
class textWidget;

class TResourceDisplay : public TSubWindow {
public:
    // The places a bar can take.
    enum ELayout {
        // The game's bars: 794 pixels wide in the town, 738 in the
        // windows over it and in the kingdom overview.
        BAR_WIDE,
        BAR_NARROW,
        // The adventure map's: at the bottom of the screen and as wide.
        BAR_MAP,
        // The high-resolution interface's bars, above the status line of
        // its framed screens (HasFramedScreenArt in canvas.h): the town,
        // its hall and its castle, and the kingdom overview. They have
        // no date.
        BAR_FRAMED_TOWN,
        BAR_FRAMED_OVERVIEW,
        // Nothing at all: the guilds' framed screens show no resources.
        BAR_HIDDEN
    };

    // Each resource has a quantity and a separate icon target. The day
    // label follows the quantities. The town screen checks eight IDs in
    // each group for rollover text.
    enum EWidgetIDs {
        BACKGROUND_ID = 0x3e8,
        WOOD_ID = 0x3e9,
        MERCURY_ID = 0x3ea,
        ORE_ID = 0x3eb,
        SULFUR_ID = 0x3ec,
        CRYSTAL_ID = 0x3ed,
        GEMS_ID = 0x3ee,
        GOLD_ID = 0x3ef,
        DAY_ID = 0x3f0,
        WOOD_ICON_ID = 0x3f1,
        MERCURY_ICON_ID = 0x3f2,
        ORE_ICON_ID = 0x3f3,
        SULFUR_ICON_ID = 0x3f4,
        CRYSTAL_ICON_ID = 0x3f5,
        GEMS_ICON_ID = 0x3f6,
        GOLD_ICON_ID = 0x3f7,
        // From the plugin for gameplay enhancements.
        MITHRIL_ID = 0x3f8,
        MITHRIL_ICON_ID = 0x3fb
    };

    // Adventure help lists gold first. The resource bar shows it last.
    enum EHelpIndex {
        HELP_GOLD = 18,
        HELP_WOOD,
        HELP_MERCURY,
        HELP_ORE,
        HELP_SULFUR,
        HELP_CRYSTAL,
        HELP_GEMS,
        HELP_DAY
    };

    TResourceDisplay(heroWindow* parent, ELayout layout);
    virtual ~TResourceDisplay();

private:
    textWidget* ResourceWidgets[NUM_RESOURCES];
    border* ResourceIconWidgets[NUM_RESOURCES];
    // NULL when the bar is hidden.
    bitmapBorder* BackgroundWidget;
    // NULL when the bar has no date.
    textWidget* DayWidget;
    textWidget* MithrilWidget;
    iconWidget* MithrilIconWidget;
    // The eighth place of the bar, and the column of the date behind it.
    i32 MithrilTextX;
    i32 MithrilIconX;
    i32 DateX;
    static const char* const BackgroundPalettes[];

public:
    bool HasRoomForMithril() const;
    void AddMithril();
    static const char* MithrilHelp();
    void Update(bool draw, bool update);
    void Clear();
};

#endif
