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

// The same box at any size, for windows with a layout of their own: the
// background and the frame in a player's colour, added to the window's
// widgets (ids from firstId on). The last tile is cut and the last
// frame piece of each side overlaps its neighbour. Returns the next
// free id.
int AddDialogBoxFrame(heroWindow& window, int firstId, int player);

class textWidget;
// The HD edition's status line in such a box: its bar picture
// (HD_TStat.pcx) under a centred line of text, 18 pixels high. Both
// widgets take the id, so that redrawing the id repaints the bar under a
// new text. Returns the text.
textWidget* AddStatusLine(heroWindow& window, int x, int y, int width, int id);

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
