#ifndef HOMM3_TEXTNTRY_H
#define HOMM3_TEXTNTRY_H

#include "Platform/Utf8.h"
#include "fixed_ints.h"
#include "textwdgt.h"

class Bitmap816;

class CTextEntrySave;

// The focused field draws a caret. Its insertion point is an index in Text.
class textEntryWidget : public textWidget {
public:
    // Scrolled fields show a substring starting at displayOffset. Other
    // modes check the line count when inserting characters.
    enum EDisplayType {
        DISPLAY_TYPE_SCROLLED = 3
    };
    // The two army split counts use an inset text rectangle.
    enum EReadType {
        READ_TYPE_INSET = 4
    };

    textEntryWidget();
    textEntryWidget(i32 textEntryWidgetX, i32 textEntryWidgetY,
                    i32 textEntryWidgetWidth, i32 textEntryWidgetHeight,
                    i32 textStringSize, utf8::View textString, utf8::View textFontName,
                    i32 color, u32 justification, utf8::View backgroundIconName,
                    i32 textBackgroundFrame, i32 textEntryWidgetId,
                    i32 textEntryWidgetStyle, i32 iReadType,
                    i32 textInsetX, i32 textInsetY);
    virtual ~textEntryWidget();
    virtual i32 Main(message& msg);
    virtual void Draw() const;
    void SetupDisplayString(utf8::View cCore, u16 inCursorIndex);
    Bitmap816* textBack;
    CTextEntrySave* saveBack;
    u16 cursorIndex; // UTF-8 byte offset of the insertion point in Text
    u16 bufferSize; // characters including the terminator
    i16 textWidth;
    i16 textHeight;
    i16 textX;
    i16 textY;
    i16 textLines; // maximum number of lines
    i16 attributes;
    // Retail bug: neither constructor initializes the scrolling mode.
    i16 type;
    i16 displayOffset; // UTF-8 byte offset of the first character shown
    i8 cursorFlashOn;
    bool focus;
    char GetCharPressed(message& msg);
    virtual void OnSetFocus();
    virtual void OnKillFocus();
    virtual void SetText(utf8::View new_text);
    virtual void SetFocus(bool state);
    virtual i32 OnKeyPress(message& msg);
    virtual bool IgnoreKey(message& msg);
    virtual void SetAutoDraw(bool b);

protected:
    bool autoDraw;  // gates SetFocus's redraw

    virtual void SaveBackground() const;
};

#endif
