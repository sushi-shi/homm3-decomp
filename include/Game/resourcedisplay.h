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

    TResourceDisplay(heroWindow* parent, bool is_small);
    virtual ~TResourceDisplay();

private:
    bool IsSmall;

    textWidget* ResourceWidgets[NUM_RESOURCES];
    border* ResourceIconWidgets[NUM_RESOURCES];
    bitmapBorder* BackgroundWidget;
    textWidget* DayWidget;
    textWidget* MithrilWidget;
    iconWidget* MithrilIconWidget;
    static const char* const BackgroundPalettes[];

public:
    void AddMithril();
    void Update(bool draw, bool update);
    void Clear();
};

#endif
