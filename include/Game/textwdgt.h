#ifndef HOMM3_TEXTWDGT_H
#define HOMM3_TEXTWDGT_H

#include "va.h"

#include <string>
#include <vector>

#include "font.h"
#include "slider.h"
#include "widget.h"

// A text widget owns its string and holds a reference to its font.
class textWidget : public widget {
public:
    textWidget();
    std::string Text;
    font* Font;
    font::TColor Color;
    int BackColor;
    unsigned int Justify;
    textWidget(int textWidgetX, int textWidgetY,
               int textWidgetWidth, int textWidgetHeight,
               const char* textString, const char* textFontName,
               font::TColor color, int textWidgetId,
               unsigned justify, int back_color = 0,
               int textWidgetStyle = widget::TEXT_WIDGET);
    virtual ~textWidget();  // retail 0x5bc3b0
    void initialize(int x, int y, int w, int h, int id, int style,
                    const char* _text, const char* _font, font::TColor _color,
                    unsigned int _justify);
    virtual int Main(message& msg);
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;
    // Draw chooses a dimmed font color, so there is no second dimming pass.
    virtual void Dim() const;

    void SetColor(font::TColor new_color);

    // Dreamcast declares SetBackColor after SetColor and never calls it;
    // no build has a body or a call.
    void SetBackColor(int new_color);

    VA(0x0057C6D0, 0xAC)
    DC_ADDRESS(0x1473f8, 0x24)
    MAC_ADDRESS(0x005bcc, 0x4c)  // textWidget vtable slot 13 + DC header COMDAT
    DC_LOC(64, 1)
    virtual void SetText(const char* new_text) { Text = new_text; }

    // Dreamcast declares SetJustification between SetText and GetText and
    // never calls it; no native image has a body.
    void SetJustification(unsigned int justify);

    DC_ADDRESS(0x0d8d14, 0x18)
    DC_LOC(67, 1)
    const char* GetText() { return Text.c_str(); }
};

DC_ADDRESS(0x1652f4, 0x6)
DC_LOC(78, 4)
inline void textWidget::SetColor(font::TColor new_color)
{
    Color = new_color;
}

class CSprite;
// Draw the requested sprite frame behind the text.
class iconBackedTextWidget : public textWidget {
public:
    iconBackedTextWidget();
    iconBackedTextWidget(int x, int y, int w, int h, const char* text,
                         const char* font, const char* back,
                         font::TColor color, int id, unsigned int justify,
                         int style);
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;
    // Dreamcast declares this setter after Draw and never calls it; no build
    // has a body or a call.
    void SetBackgroundFrame(int frame);

private:
    CSprite* Background;
    int BackgroundFrame;
};

class Bitmap816;
class Bitmap16Bit;

// Retail bug: GetBitmap816 acquires a reference, but this class has
// no destructor to release it. The base releases only the font.
class bitmapBackedTextWidget : public textWidget {
public:
    bitmapBackedTextWidget();
    bitmapBackedTextWidget(int x, int y, int w, int h, const char* text,
                           const char* font, const char* back,
                           font::TColor color, int id, unsigned justify,
                           int style);
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;  // slot 4, retail 0x5bc7f0

private:
    Bitmap816* Background;
};

#endif  /* HOMM3_TEXTWDGT_H */
