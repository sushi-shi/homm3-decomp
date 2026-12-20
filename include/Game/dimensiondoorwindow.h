#ifndef HOMM3_DIMENSIONDOORWINDOW_H
#define HOMM3_DIMENSIONDOORWINDOW_H

#include "advmgr_popup.h"
#include "inputmgr.h"

class textWidget;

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

    int convertID2HelpID(int id) const;
};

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

    int convertID2HelpID(int id) const;
};

#endif
