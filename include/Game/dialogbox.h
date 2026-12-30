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

    // The pieces of a box's frame in dialgbox.def, and in the sprites the
    // HD edition draws the same way. The last three make the bottom of a
    // box with a bar below.
    //
    //     0 6 6 6 1      0 6 6 6 1
    //     4       5      4       5
    //     2 7 7 7 3      8 10  10 9
    enum EFramePiece {
        FRAME_TOP_LEFT,
        FRAME_TOP_RIGHT,
        FRAME_BOTTOM_LEFT,
        FRAME_BOTTOM_RIGHT,
        FRAME_LEFT,
        FRAME_RIGHT,
        FRAME_TOP,
        FRAME_BOTTOM,
        FRAME_BAR_LEFT,
        FRAME_BAR_RIGHT,
        FRAME_BAR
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

// The HD edition's popups, their shadow counted, stand in the middle of
// the screen: the left and the top edge of one that size.
i32 CenteredPopupX(i32 width);
i32 CenteredPopupY(i32 height);

// The same box at any size, for windows with a layout of their own: the
// frame of AddPlayerFrame below, of the window's size, added to the window
// and its widgets (ids from firstId on). Returns the next free id.
i32 AddDialogBoxFrame(heroWindow& window, i32 firstId, i32 player,
                      bool barBelow = false);

// The first id for the frame of a small window whose own widgets have lower
// ones or start far enough above it.
enum { POPUP_FRAME_FIRST_ID = 200 };

class textWidget;
// The HD edition's status line in such a box: its bar picture
// (HD_TStat.pcx) under a centred line of text, 18 pixels high. Both
// widgets take the id, so that redrawing the id repaints the bar under a
// new text. Returns the text.
textWidget* AddStatusLine(heroWindow& window, i32 x, i32 y, i32 width, i32 id);

// HD's small windows: a box of any size in the dialog texture under the
// dialog frame in a player's colours. The widgets, numbered from firstId,
// go to the end of the list. A box with a bar below, for a status line or
// buttons, uses the frame's pieces for one along its bottom.
void AddPlayerFrame(std::vector<widget*>& widgets, i32 width, i32 height,
                    i32 player, i32 firstId, bool barBelow = false);
// The same with HD's own blue texture and frame (DlgBluBk, DlgBluBo), the
// box of its set-up dialogs; without them the game's box in player 1's
// colour.
void AddBlueFrame(std::vector<widget*>& widgets, i32 width, i32 height,
                  i32 firstId);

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
