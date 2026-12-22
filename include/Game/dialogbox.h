#ifndef HOMM3_DIALOGBOX_H
#define HOMM3_DIALOGBOX_H

#include "window.h"

struct message;
class font;
class textWidget;

// The frame owns a consecutive range of widget IDs.
class TDialogBox : public heroWindow {
public:
    enum {
        EDGE_SIZE = 64,
        TILE_SIZE = 256
    };

    TDialogBox(int winX, int winY, int winWidth, int winHeight,
               unsigned winType);
    TDialogBox(unsigned winType);
    virtual ~TDialogBox();

    int beginID;
    int endID;
    virtual bool Setup(int winX, int winY,
                                int winWidth, int winHeight);
};

// HD's small windows: a box of any size in the dialog texture under the
// dialog frame in a player's colours. The widgets, numbered from firstId,
// go to the end of the list. A box with buttons below uses the frame's
// pieces for a button bar along its bottom.
void AddPlayerFrame(std::vector<widget*>& widgets, int width, int height,
                    int player, int firstId, bool buttonsBelow = false);

class CTextDialog : public TDialogBox {
public:
    CTextDialog(const char* cText, font* pFont, unsigned winType);
    CTextDialog(unsigned winType);

    int ExitDialog(message& msg);
    using TDialogBox::Setup;
    virtual bool Setup(const char* cText, font* pFont);
    virtual void UpdateText(const char* cNewText);

protected:
    textWidget* pTextWidget;
    virtual void CalcDimensions(const char* cText, font* pFont,
                                int& winX, int& winY,
                                int& winWidth, int& winHeight);
};

#endif
