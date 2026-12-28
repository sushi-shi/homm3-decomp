#ifndef HOMM3_ADVMGR_POPUP_H
#define HOMM3_ADVMGR_POPUP_H

#include "fixed_ints.h"
#include "window.h"

// ExitDialog sends the message ID and code to the window and returns
// the command through the window manager.
class CAdvPopup : public CHeroWindowEx {
protected:
    i32 exitId;
    i32 exitCodeX;
    i32 exitCommand;
    // Restore the previous popup state when this dialog closes.
    bool m_wasInPopup;

public:
    CAdvPopup(i32 winX, i32 winY, i32 winWidth, i32 winHeight,
              u32 winType);
    virtual ~CAdvPopup();
    virtual i32 WindowHandler(message& msg);

protected:
    virtual i32 ExitDialog(message& msg);
};

#endif
