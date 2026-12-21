#ifndef HOMM3_TEXTNTRY_H
#define HOMM3_TEXTNTRY_H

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
    textEntryWidget(int textEntryWidgetX, int textEntryWidgetY,
                    int textEntryWidgetWidth, int textEntryWidgetHeight,
                    int textStringSize, const char* textString, const char* textFontName,
                    int color, unsigned justification, const char* backgroundIconName,
                    int textBackgroundFrame, int textEntryWidgetId,
                    int textEntryWidgetStyle, int iReadType,
                    int textInsetX, int textInsetY);
    virtual ~textEntryWidget();
    virtual int Main(message& msg);
    virtual void Draw() const;
    void SetupDisplayString(const char* cCore, unsigned short inCursorIndex);
    Bitmap816* textBack;
    CTextEntrySave* saveBack;
    unsigned short cursorIndex; // insertion point in Text
    unsigned short bufferSize;
    short textWidth;
    short textHeight;
    short textX;
    short textY;
    short textLines; // maximum number of lines
    short attributes;
    // Retail bug: neither constructor initializes the scrolling mode.
    short type;
    short displayOffset; // first character shown
    signed char cursorFlashOn;
    bool focus;
    char GetCharPressed(message& msg);
    virtual void OnSetFocus();
    virtual void OnKillFocus();
    virtual void SetText(const char* new_text);
    virtual void SetFocus(bool state);
    virtual int OnKeyPress(message& msg);
    virtual bool IgnoreKey(message& msg);
    virtual void SetAutoDraw(bool b);

protected:
    bool autoDraw;  // gates SetFocus's redraw

    virtual void SaveBackground() const;
};

#endif
