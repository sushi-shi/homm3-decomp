#ifndef HOMM3_QUICKINFOWINDOW_H
#define HOMM3_QUICKINFOWINDOW_H

#include "armygrp.h"
#include "dialogbox.h"

class TQuickCreatureWindow : public TDialogBox {
public:
    enum TViewLevel {
        ViewNone = 0,
        ViewAll = 1
    };

    enum TDisposition {
        Flee = 0,
        Attack = 1,
        Join = 2,
        JoinPrice = 3
    };

    TQuickCreatureWindow(TViewLevel view_level, TCreatureType id, int count,
                         TDisposition disposition, int cost);
    virtual ~TQuickCreatureWindow();
    void QuickWindowWait();
};
SIZE(TQuickCreatureWindow, 0x54);

#endif  /* HOMM3_QUICKINFOWINDOW_H */
