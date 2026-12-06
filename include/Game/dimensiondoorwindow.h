#ifndef HOMM3_DIMENSIONDOORWINDOW_H
#define HOMM3_DIMENSIONDOORWINDOW_H

#include "advmgr_popup.h"
#include "inputmgr.h"

class textWidget;

class TDimensionDoorWindow : public CAdvPopup {
public:
    enum EOtherWidgetIDs {
        MAP_ID = 0
    };

    TDimensionDoorWindow();
    virtual ~TDimensionDoorWindow();
    virtual int WindowHandler(message& msg);
    virtual int ExitDialog(message& msg);

private:
    textWidget* RolloverWidget;

    int convertID2HelpID(int id) const;
};

class TSkuttleBoatWindow : public CAdvPopup {
public:
    enum EOtherWidgetIDs {
        MAP_ID = 0
    };

    TSkuttleBoatWindow();
    virtual ~TSkuttleBoatWindow();
    virtual int WindowHandler(message& msg);
    virtual int ExitDialog(message& msg);

private:
    textWidget* RolloverWidget;

    int convertID2HelpID(int id) const;
};

#endif
