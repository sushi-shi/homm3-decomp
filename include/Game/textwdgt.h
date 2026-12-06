#ifndef HOMM3_TEXTWDGT_H
#define HOMM3_TEXTWDGT_H

#include "va.h"

#include <string>
#include <vector>

#include "font.h"
#include "slider.h"
#include "widget.h"

// Dreamcast roster with the STLport->VC6 string shift: Text@0x30
// (16 B), Font@0x40, Color@0x44, BackColor@0x48, Justify@0x4c - total
// 0x50. Vtable 0x642db0; the dtor Disposes the font, the string
// teardown is implicit.
class textWidget : public widget {
public:
    textWidget();
    std::string Text;
    font* Font;
    font::TColor Color;
    int BackColor;
    unsigned int Justify;
    textWidget(int textWidgetX, int textWidgetY, int w, int h, const char* text,
               const char* fontName, font::TColor color, int textWidgetId,
               unsigned justify, int backColor, int textWidgetStyle);
    textWidget(int x, int y, int w, int h, const char* text,
               const char* fontName, font::TColor color, int id,
               unsigned justify, int backColor, unsigned char focusable);
    virtual ~textWidget();  // retail 0x5bc3b0
    void initialize(int x, int y, int w, int h, int id, int style,
                    const char* _text, const char* _font, font::TColor _color,
                    unsigned int _justify, bool focusable);
    virtual int Main(message& msg);
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;
    // Dreamcast textwdgt.cpp:257: empty Dim overrides widget dimming.
    virtual void Dim() const;

    void SetColor(font::TColor new_color);

    // Dreamcast declares SetBackColor after SetColor and never calls it, so
    // it has no Dreamcast body; written as SetColor's twin for BackColor.
    // @dc-declaration-only: 0x3dfa
    void SetBackColor(int new_color) { BackColor = new_color; }

    VA(0x0057C6D0, 0xAC)
    DC_ADDRESS(0x1473f8, 0x24)
    MAC_ADDRESS(0x005bcc, 0x4c)  // textWidget vtable slot 13 + DC header COMDAT
    DC_LOC(64, 1)
    virtual void SetText(const char* new_text) { Text = new_text; }

    // Dreamcast declares SetJustification between SetText and GetText and
    // never calls it; no native image has a body.
    void SetJustification(unsigned int justify);

    // class-inline; DC emits this header helper
    // out of line, while Complete inlines the c_str() access into its
    // callers.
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
// DC's sprite-backed label. Its Background and BackgroundFrame members are
// borrowed drawing inputs; the generated destructor tears down textWidget.
// No standalone Complete address or vtable is asserted for this class.
class iconBackedTextWidget : public textWidget {
public:
    iconBackedTextWidget();
    iconBackedTextWidget(int x, int y, int w, int h, const char* text,
                         const char* font, const char* back,
                         font::TColor color, int id, unsigned int justify,
                         int style);
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;
    // Dreamcast declares this setter after Draw and never calls it, so it
    // has no Dreamcast body; written as the BackgroundFrame store.
    // @dc-declaration-only: 0x357f
    void SetBackgroundFrame(int frame) { BackgroundFrame = frame; }

private:
    CSprite* Background;
    int BackgroundFrame;
};

class Bitmap816;
class Bitmap16Bit;

// Retail dtor 0x5bc6d0 is the empty derived dtor: the inlined
// ~textWidget body under this class's vtable store, then ~widget.
// It does NOT free the backing bitmap - that resource is borrowed.
class bitmapBackedTextWidget : public textWidget {
public:
    bitmapBackedTextWidget();
    bitmapBackedTextWidget(int x, int y, int w, int h, const char* text,
                           const char* font, const char* back,
                           font::TColor color, int id, unsigned justify,
                           int style);
    // Implicit destructor; CodeView dc 0x1653b0 compgenx.
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;  // slot 4, retail 0x5bc7f0

private:
    // +0x50: the 11-argument constructor 0x5bc760 stores GetBitmap816's
    // result here, and Draw 0x5bc7f0 blits out of it after clamping the
    // widget extent against its +0x24/+0x28 Width/Height.
    Bitmap816* Background;
};

#endif  /* HOMM3_TEXTWDGT_H */
