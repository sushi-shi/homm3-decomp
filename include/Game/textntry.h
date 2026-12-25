#ifndef HOMM3_TEXTNTRY_H
#define HOMM3_TEXTNTRY_H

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
                    i32 textStringSize, const char* textString, const char* textFontName,
                    i32 color, u32 justification, const char* backgroundIconName,
                    i32 textBackgroundFrame, i32 textEntryWidgetId,
                    i32 textEntryWidgetStyle, i32 iReadType,
                    i32 textInsetX, i32 textInsetY);
    virtual ~textEntryWidget();
    virtual i32 Main(message& msg);
    virtual void Draw() const;
    void SetupDisplayString(const char* cCore, u16 inCursorIndex);
    // For a widget that moved to the left by half of what it grew.
    void SetBackground(const char* back, i32 wider);
    Bitmap816* textBack;
    CTextEntrySave* saveBack;
    u16 cursorIndex; // insertion point in Text
    u16 bufferSize;
    i16 textWidth;
    i16 textHeight;
    i16 textX;
    i16 textY;
    i16 textLines; // maximum number of lines
    i16 attributes;
    // Retail bug: neither constructor initializes the scrolling mode.
    i16 type;
    i16 displayOffset; // first character shown
    i8 cursorFlashOn;
    bool focus;
    char GetCharPressed(message& msg);
    // Let the player edit the text in the host's own keyboard, if it has
    // one (Platform/ScreenKeyboard.h). True if the text changed.
#if HOMM3_CONSOLE_INPUT
    bool EditWholeText();
#else
    bool EditWholeText() { return false; }
#endif
    virtual void OnSetFocus();
    virtual void OnKillFocus();
    virtual void SetText(const char* new_text);
    virtual void SetFocus(bool state);
    virtual i32 OnKeyPress(message& msg);
    virtual bool IgnoreKey(message& msg);
    virtual void SetAutoDraw(bool b);

protected:
    bool autoDraw;  // gates SetFocus's redraw

    virtual void SaveBackground() const;
};

#endif
