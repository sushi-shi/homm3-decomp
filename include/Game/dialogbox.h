#ifndef HOMM3_DIALOGBOX_H
#define HOMM3_DIALOGBOX_H

#include "fixed_ints.h"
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

    TDialogBox(i32 winX, i32 winY, i32 winWidth, i32 winHeight,
               u32 winType);
    TDialogBox(u32 winType);
    virtual ~TDialogBox();

    i32 beginID;
    i32 endID;
    virtual bool Setup(i32 winX, i32 winY,
                                i32 winWidth, i32 winHeight);
};

// The same box at any size, for windows with a layout of their own: the
// background and the frame in a player's colour, added to the window's
// widgets (ids from firstId on). The last tile is cut and the last
// frame piece of each side overlaps its neighbour. Returns the next
// free id.
i32 AddDialogBoxFrame(heroWindow& window, i32 firstId, i32 player);

class textWidget;
// The HD edition's status line in such a box: its bar picture
// (HD_TStat.pcx) under a centred line of text, 18 pixels high. Both
// widgets take the id, so that redrawing the id repaints the bar under a
// new text. Returns the text.
textWidget* AddStatusLine(heroWindow& window, i32 x, i32 y, i32 width, i32 id);

// HD's small windows: a box of any size in the dialog texture under the
// dialog frame in a player's colours. The widgets, numbered from firstId,
// go to the end of the list. A box with buttons below uses the frame's
// pieces for a button bar along its bottom.
void AddPlayerFrame(std::vector<widget*>& widgets, i32 width, i32 height,
                    i32 player, i32 firstId, bool buttonsBelow = false);

class CTextDialog : public TDialogBox {
public:
    CTextDialog(const char* cText, font* pFont, u32 winType);
    CTextDialog(u32 winType);

    i32 ExitDialog(message& msg);
    using TDialogBox::Setup;
    virtual bool Setup(const char* cText, font* pFont);
    virtual void UpdateText(const char* cNewText);

protected:
    textWidget* pTextWidget;
    virtual void CalcDimensions(const char* cText, font* pFont,
                                i32& winX, i32& winY,
                                i32& winWidth, i32& winHeight);
};

#endif
