#ifndef HOMM3_QUICKINFOWINDOW_H
#define HOMM3_QUICKINFOWINDOW_H

#include "fixed_ints.h"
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

    TQuickCreatureWindow(TViewLevel view_level, TCreatureType id, i32 count,
                         TDisposition disposition, i32 cost, const char* sizeName = 0);
    virtual ~TQuickCreatureWindow();
    void QuickWindowWait();
};

#endif
