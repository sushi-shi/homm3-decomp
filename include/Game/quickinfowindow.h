#ifndef HOMM3_QUICKINFOWINDOW_H
#define HOMM3_QUICKINFOWINDOW_H

#include "fixed_ints.h"
#include "armygrp.h"
#include "dialogbox.h"
#include "advmgr.h"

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
                         TDisposition disposition, i32 cost);
    virtual ~TQuickCreatureWindow();
    void QuickWindowWait();
};

// HD: a right click on a visible artifact on the map shows its picture and
// name, under the object's name, in a small box in the local player's
// colours over the cell, whose place in the map view is given.
class TQuickArtifactWindow : public heroWindow {
public:
    TQuickArtifactWindow(i32 artifact, i32 cellX, i32 cellY);
    virtual ~TQuickArtifactWindow();
    void QuickWindowWait();

private:
    // The box starts BEFORE_CELL pixels left of and above its cell.
    enum { SIZE = 164, BEFORE_CELL = (SIZE - ADV_TILE_SIZE) / 2 };
};

#endif
