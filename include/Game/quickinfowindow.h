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

// HD: a right click on a visible artifact on the map shows its picture and
// name, under the object's name, in a small box in the local player's
// colours in the middle of the screen.
class TQuickArtifactWindow : public heroWindow {
public:
    explicit TQuickArtifactWindow(int artifact);
    virtual ~TQuickArtifactWindow();
    void QuickWindowWait();

private:
    enum { SIZE = 164, SHADOW = 8 };
};

#endif
