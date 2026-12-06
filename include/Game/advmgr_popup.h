// advmgr_popup.h - narrow adventure-dialog base used by split-army UI
#ifndef HOMM3_ADVMGR_POPUP_H
#define HOMM3_ADVMGR_POPUP_H

#include "window.h"

class CAdvPopup : public CHeroWindowEx {
protected:
    int exitId;
    int exitCodeX;
    int exitCommand;
    bool m_savedPlayerState;
    // The class's four-byte alignment supplies the trailing three
    // bytes; there is no additional member.

public:
    CAdvPopup(int winX, int winY, int winWidth, int winHeight,
              unsigned winType);
    virtual ~CAdvPopup();
    virtual int WindowHandler(message& msg);

protected:
    virtual int ExitDialog(message& msg);
};

#endif
