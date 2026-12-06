#ifndef HOMM3_RESOURCEDISPLAY_H
#define HOMM3_RESOURCEDISPLAY_H

#include "armygrp.h"
#include "subwindow.h"

class bitmapBorder;
class border;
class heroWindow;
class textWidget;

class TResourceDisplay : public TSubWindow {
public:
    // The widget-id bands the constructor stamps in its resource loop
    // (0x3e9 + i on the seven textWidgets, 0x3f1 + i on the seven
    // borders). townManager::SetCommandAndText dispatches rollover text
    // on both bands one id wider - the shared building-record table it
    // indexes carries eight rows.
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
        GOLD_ICON_ID = 0x3f7
    };

    TResourceDisplay(heroWindow* parent, bool is_small);
    virtual ~TResourceDisplay();

private:
    bool IsSmall;

    textWidget* ResourceWidgets[NUM_RESOURCES];
    border* ResourceIconWidgets[NUM_RESOURCES];
    bitmapBorder* BackgroundWidget;
    textWidget* DayWidget;
    static const char* const BackgroundPalettes[];

public:
    void Update(bool drawRequested, bool update);
    void Clear();
};

#endif
