// armygrp_split.h - source-private split-army dialog reconstruction
#ifndef HOMM3_ARMYGRP_SPLIT_H
#define HOMM3_ARMYGRP_SPLIT_H

#include "va.h"

#include "advmgr.h"
#include "advmgr_popup.h"
#include "slider.h"
#include "textntry.h"
#include "widget.h"

class message;

// Widget ids proven by TSplitWindow's constructor and handler. Its buttons
// and replies are winmgr.h's DIALOG_RETURN_CLOSE/CANCEL/OK.
enum TSplitWidgetId {
    SPLIT_WIDGET_SOURCE_ENTRY = 4,
    SPLIT_WIDGET_DESTINATION_ENTRY = 5
};

// Retail allocates 0x80 bytes for this source-private dialog.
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

private:
    // The retail constructor places the two keep-army bytes at
    // +0x78/+0x79 and the creature dword at +0x7c; these bytes align that word.
    char m_paddingBeforeCreature[2];

public:
    TCreatureType m_creature;      // +0x7c

    TSplitWindow(int x2, int y2, TCreatureType thisArmy);
    virtual ~TSplitWindow();
    void UpdateSplitArmy(unsigned char bUpdate);
    void SetRolloverText(int codeY);
    virtual int WindowHandler(message& msg);
};
SIZE(TSplitWindow, 0x80);

#endif  /* HOMM3_ARMYGRP_SPLIT_H */
