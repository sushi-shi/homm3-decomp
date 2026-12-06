#ifndef HOMM3_TEXTWDGT_H
#define HOMM3_TEXTWDGT_H

#include <string>
#include <vector>

#include "font.h"
#include "slider.h"
#include "widget.h"

// The dtor Disposes the font, the string teardown is implicit.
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
    virtual ~textWidget();
    void initialize(int x, int y, int w, int h, int id, int style,
                    const char* _text, const char* _font, font::TColor _color,
                    unsigned int _justify, bool focusable);
    virtual int Main(message& msg);
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;
    // Empty Dim overrides widget dimming.
    virtual void Dim() const;

    void SetColor(font::TColor new_color);

    void SetBackColor(int new_color) { BackColor = new_color; }

    virtual void SetText(const char* new_text) { Text = new_text; }

    void SetJustification(unsigned int justify);

    const char* GetText() { return Text.c_str(); }
};

inline void textWidget::SetColor(font::TColor new_color)
{
    Color = new_color;
}

class CSprite;
class iconBackedTextWidget : public textWidget {
public:
    iconBackedTextWidget();
    iconBackedTextWidget(int x, int y, int w, int h, const char* text,
                         const char* font, const char* back,
                         font::TColor color, int id, unsigned int justify,
                         int style);
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;
    void SetBackgroundFrame(int frame) { BackgroundFrame = frame; }

private:
    CSprite* Background;
    int BackgroundFrame;
};

class Bitmap816;
class Bitmap16Bit;

// It does NOT free the backing bitmap - that resource is borrowed.
class bitmapBackedTextWidget : public textWidget {
public:
    bitmapBackedTextWidget();
    bitmapBackedTextWidget(int x, int y, int w, int h, const char* text,
                           const char* font, const char* back,
                           font::TColor color, int id, unsigned justify,
                           int style);
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;

private:
    Bitmap816* Background;
};

#endif
