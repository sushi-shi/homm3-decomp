#ifndef HOMM3_DIMENSIONDOORWINDOW_H
#define HOMM3_DIMENSIONDOORWINDOW_H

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
    virtual int WindowHandler(message& msg);
    virtual int ExitDialog(message& msg);

private:
    const widget* RolloverWidget;

    // Dreamcast declares convertID2HelpID last in the class record and never
    // calls it; no native image has a body.
    int convertID2HelpID(int id) const;
};
SIZE(TDimensionDoorWindow, 0x64);

class TSkuttleBoatWindow : public CAdvPopup {
public:
    enum EOtherWidgetIDs {
        MAP_ID = 0
    };

    enum { NWIDGETS = 2 };

    TSkuttleBoatWindow();
    virtual ~TSkuttleBoatWindow();
    virtual int WindowHandler(message& msg);
    virtual int ExitDialog(message& msg);

private:
    const widget* RolloverWidget;

    // Dreamcast declares convertID2HelpID last in the class record and never
    // calls it; no native image has a body.
    int convertID2HelpID(int id) const;
};
SIZE(TSkuttleBoatWindow, 0x64);

#endif  /* HOMM3_DIMENSIONDOORWINDOW_H */
