#ifndef HOMM3_ARMYGRP_SPLIT_H
#define HOMM3_ARMYGRP_SPLIT_H

#include "advmgr.h"
#include "advmgr_popup.h"
#include "slider.h"
#include "textntry.h"
#include "widget.h"

class message;

// Its buttons and replies are winmgr.h's DIALOG_RETURN_CLOSE/CANCEL/OK.
enum TSplitWidgetId {
    SPLIT_WIDGET_SOURCE_ENTRY = 4,
    SPLIT_WIDGET_DESTINATION_ENTRY = 5
};

class TSplitWindow : public CAdvPopup {
public:
    slider* m_splitSlider;                // widget id 6
    textEntryWidget* m_sourceEntry;       // widget id 4
    textEntryWidget* m_destinationEntry;  // widget id 5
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
    void SetRolloverText(int codeY);
    virtual int WindowHandler(message& msg);
};

#endif
