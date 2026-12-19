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
    SPLIT_WIDGET_SOURCE_ENTRY = 4,
    SPLIT_WIDGET_DESTINATION_ENTRY = 5
};

class TSplitWindow : public CAdvPopup {
public:
    slider* m_splitSlider;                // +0x60, widget id 6
    textEntryWidget* m_sourceEntry;       // +0x64, widget id 4
    textEntryWidget* m_destinationEntry;  // +0x68, widget id 5
    int m_totalTroops;             // +0x6c
    int m_sourceTroops;            // +0x70
    int m_destinationTroops;       // +0x74
    signed char m_minimumTransfer; // +0x78
    signed char m_sourceMustKeep;  // +0x79

public:
    TCreatureType m_creature;      // +0x7c

    TSplitWindow(int x2, int y2, TCreatureType thisArmy);
    virtual ~TSplitWindow();
    void UpdateSplitArmy(bool bUpdate);
private:
    void SetRolloverText(int codeY);
    virtual int WindowHandler(message& msg);
};
SIZE(TSplitWindow, 0x80);

#endif  /* HOMM3_ARMYGRP_SPLIT_H */
