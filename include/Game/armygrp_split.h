#ifndef HOMM3_ARMYGRP_SPLIT_H
#define HOMM3_ARMYGRP_SPLIT_H

#include "fixed_ints.h"
#include "advmgr_popup.h"
#include "armygrp.h"
#include "era_troop_view.h"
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
    i32 m_totalTroops;
    i32 m_sourceTroops;
    i32 m_destinationTroops;
    i8 m_minimumTransfer;
    i8 m_sourceMustKeep;

public:
    TCreatureType m_creature;

    TSplitWindow(i32 x2, i32 y2, const armyGroup& source, i32 from, const armyGroup& target, i32 to);
    virtual ~TSplitWindow();
    void UpdateSplitArmy(bool bUpdate);
    bool Confirm(armyGroup& source, i32 from, armyGroup& target, i32 to) const
    {
        return m_hint.confirm(source, from, target, to, m_destinationTroops);
    }
private:
    Era::SplitHint m_hint;
    void SetRolloverText(i32 codeY);
    virtual i32 WindowHandler(message& msg);
};

#endif
