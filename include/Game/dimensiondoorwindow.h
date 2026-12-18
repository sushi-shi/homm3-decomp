#ifndef HOMM3_DIMENSIONDOORWINDOW_H
#define HOMM3_DIMENSIONDOORWINDOW_H

#include "advmgr_popup.h"
// EKeyCodes: both handlers in this compiland close on KEYCODE_ESCAPE.
#include "inputmgr.h"

class textWidget;

// The compiland's two classes are the same shape, and the Dreamcast record
// says so outright: both are 92 bytes over CAdvPopup with exactly one
// member, RolloverWidget, at +0x58. Retail's 8-byte wider base moves it to
// +0x60 in both. Their tables are 0x63db9c and 0x63dbd8 - 0x3c apart, so
// each holds the fifteen slots the CAdvPopup hierarchy declares, which is
// what puts ExitDialog in slot 14.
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

// DC places the sole derived member at its CAdvPopup end (+0x58). Retail's
// base widening moves it to +0x60, and the stack instance in the skuttle-boat
// adventure action proves the resulting 0x64-byte canonical layout.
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
