#ifndef HOMM3_TEXTNTRY_H
#define HOMM3_TEXTNTRY_H

#include "textwdgt.h"

class Bitmap816;

// The snapshot implementation is local to textntry.cpp.
class CTextEntrySave;

// textEntryWidget derives from textWidget in (the dtor calls
// ~textWidget as its base). The slot->body assignment is forced from
// both ends.

// The 0x58..0x6e tail is read out of those ten bodies. Every field is
// a 16-bit slot except the three trailing flags.
class textEntryWidget : public textWidget {
public:
    // The domain of m_type below. Nothing in the image writes the
    // field.
    enum EField68 {
        FIELD_68_SCROLLED = 3
    };
    // The constructor's readType domain. Only one value is recoverable.
    enum EReadType {
        READ_TYPE_INSET = 4
    };

    textEntryWidget();
    textEntryWidget(int textEntryWidgetX, int textEntryWidgetY, int w, int h, int textSize,
                    char* text, char* fontName,
                    font::TColor color, unsigned justification,
                    char* backgroundIcon, int backgroundFrame, int textEntryWidgetId,
                    int textEntryWidgetStyle, int readType, int insetX, int insetY);
    virtual ~textEntryWidget();
    virtual int Main(message& msg);
    virtual void Draw() const;
    void SetupDisplayString(char* cCore, unsigned short inCursorIndex);
    Bitmap816* textBack;  // ResourceManager::GetBitmap816
    CTextEntrySave* saveBack;
    unsigned short cursorIndex;  // = Text.size() after every edit
    unsigned short bufferSize;  // the ctor's textStringSize
    short textWidth;  // the inset text box
    short textHeight;
    short textX;
    short textY;
    short textLines;  // ctor stores 1. OnKeyPress
                                 // compares it against
                                 // Font->LineLength(Text, boxWidth) and
                                 // rolls the edit back when the typed
                                 // character pushes the string past it,
                                 // i.e. a line-count ceiling.
    short attributes;  // ctor stores the inset flag
    short type;  // compared against 3 by Draw /
                                 // SetupDisplayString / OnKeyPress.
    short displayOffset;  // first shown character
    signed char cursorFlashOn;
                                 // forces it to 1 on every keystroke and
                                 // SetupDisplayString toggles it (`1 -
                                 // cursorFlashOn`) every 360 ticks off
                                 // glTimers[0]. Nothing in the image READS
                                 // it in this class.
    bool focus;
    char GetCharPressed(message* msg);
    virtual void OnSetFocus();
    virtual void OnKillFocus();
    virtual void SetText(const char* new_text);
    virtual void SetFocus(bool state);
    virtual int OnKeyPress(message* msg);
    virtual bool IgnoreKey(message* msg);
    virtual void SetAutoDraw(bool b);

protected:
    bool autoDraw;  // gates SetFocus's redraw

    virtual void SaveBackground() const;
};

#endif
