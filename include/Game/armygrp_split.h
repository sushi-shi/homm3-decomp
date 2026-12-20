#ifndef HOMM3_ARMYGRP_SPLIT_H
#define HOMM3_ARMYGRP_SPLIT_H

#include "va.h"

#include "advmgr_popup.h"
#include "armygrp.h"
#include "slider.h"
#include "textntry.h"
#include "widget.h"

struct message;

enum TSplitWidgetId {
    SPLIT_WIDGET_BACKGROUND = 0,
    SPLIT_WIDGET_TITLE = 1,
    SPLIT_WIDGET_SOURCE_CREATURE = 2,
    SPLIT_WIDGET_DESTINATION_CREATURE = 3,
    SPLIT_WIDGET_SOURCE_ENTRY = 4,
    SPLIT_WIDGET_DESTINATION_ENTRY = 5,
    SPLIT_WIDGET_SLIDER = 6,
    SPLIT_WIDGET_ROLLOVER_BACK = 7,
    SPLIT_WIDGET_ROLLOVER_TEXT = 8
};

class TSplitWindow : public CAdvPopup {
public:
    slider* m_splitSlider;
    textEntryWidget* m_sourceEntry;
    textEntryWidget* m_destinationEntry;
    int m_totalTroops;
    int m_sourceTroops;
    int m_destinationTroops;
    signed char m_minimumTransfer;
    signed char m_sourceMustKeep;

public:
    TCreatureType m_creature;

    TSplitWindow(int x2, int y2, TCreatureType thisArmy);
    virtual ~TSplitWindow();
    void UpdateSplitArmy(bool bUpdate);
private:
    void SetRolloverText(int codeY);
    virtual int WindowHandler(message& msg);
};

#endif
