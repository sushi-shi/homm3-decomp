#ifndef HOMM3_DIMENSIONDOORWINDOW_H
#define HOMM3_DIMENSIONDOORWINDOW_H

#include "fixed_ints.h"
#include "advmgr_popup.h"
#include "inputmgr.h"

class textWidget;

// Mouse movement sets dialogReturn before the click. A left click
// closes the overlay only while its cursor shows a target.
enum EMapSpellTarget {
    MAP_SPELL_TARGET_NONE = 0,
    MAP_SPELL_TARGET_READY = 1
};

// Both spells use a map overlay with a single rollover widget.
class TDimensionDoorWindow : public CAdvPopup {
public:
    enum EOtherWidgetIDs {
        MAP_ID = 0
    };

    enum { NWIDGETS = 2 };

    TDimensionDoorWindow();
    virtual ~TDimensionDoorWindow();
    virtual i32 WindowHandler(message& msg);
    virtual i32 ExitDialog(message& msg);

private:
    const widget* RolloverWidget;

    i32 convertID2HelpID(i32 id) const;
};

class TSkuttleBoatWindow : public CAdvPopup {
public:
    enum EOtherWidgetIDs {
        MAP_ID = 0
    };

    enum { NWIDGETS = 2 };

    TSkuttleBoatWindow();
    virtual ~TSkuttleBoatWindow();
    virtual i32 WindowHandler(message& msg);
    virtual i32 ExitDialog(message& msg);

private:
    const widget* RolloverWidget;

    i32 convertID2HelpID(i32 id) const;
};

#endif
