#ifndef HOMM3_ADVMGR_POPUP_H
#define HOMM3_ADVMGR_POPUP_H

#include "window.h"

// ExitDialog sends the message ID and code to the window and returns
// the command through the window manager.
class CAdvPopup : public CHeroWindowEx {
protected:
    int exitId;
    int exitCodeX;
    int exitCommand;
    // Restore the previous popup state when this dialog closes.
    bool m_wasInPopup;

public:
    CAdvPopup(int winX, int winY, int winWidth, int winHeight,
              unsigned winType);
    virtual ~CAdvPopup();
    virtual int WindowHandler(message& msg);             // slot 9

protected:
    virtual int ExitDialog(message& msg);                 // slot 14
};
SIZE(CAdvPopup, 0x60);

#endif /* HOMM3_ADVMGR_POPUP_H */
