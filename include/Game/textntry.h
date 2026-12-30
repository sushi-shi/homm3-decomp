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
    virtual void OnSetFocus();
    virtual void OnKillFocus();
    virtual void SetText(const char* new_text);
    virtual void SetFocus(bool state);
    virtual i32 OnKeyPress(message& msg);
    virtual bool IgnoreKey(message& msg);
    virtual void SetAutoDraw(bool b);
    // A character the box does not take, typed or pasted.
    virtual bool RefusesCharacter(char c) const { return false; }

protected:
    bool autoDraw;  // gates SetFocus's redraw

    virtual void SaveBackground() const;

private:
    // The editing keys of the HD edition's text boxes:
    //
    //     Ctrl+C, Ctrl+Insert    copy the whole text
    //     Ctrl+V, Shift+Insert   paste at the cursor
    //     Ctrl+Backspace         delete the word before the cursor
    //     Ctrl+Left, Ctrl+Right  go to the start of a word
    //
    // False when the key is another one.
    bool OnEditingKey(message& msg, i32& result);
    i32 Paste(message& msg);
    // Put the cursor at a position with the arrow key that arrives there,
    // so that the box redraws and tells its window as for any key.
    i32 MoveCursor(message& msg, u32 position);
    // The position in front of the character at a point, in window pixels;
    // the end of the text beyond the last one.
    u32 PositionAt(i32 windowX) const;
};

#endif
