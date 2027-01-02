#ifndef HOMM3_DIALOGBOX_H
#define HOMM3_DIALOGBOX_H

#include "Platform/Utf8.h"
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

class CTextDialog : public TDialogBox {
public:
    CTextDialog(utf8::View cText, font* pFont, u32 winType);
    CTextDialog(u32 winType);

    i32 ExitDialog(message& msg);
    using TDialogBox::Setup;
    virtual bool Setup(utf8::View cText, font* pFont);
    virtual void UpdateText(utf8::View cNewText);

protected:
    textWidget* pTextWidget;
    virtual void CalcDimensions(utf8::View cText, font* pFont,
                                i32& winX, i32& winY,
                                i32& winWidth, i32& winHeight);
};

#endif
