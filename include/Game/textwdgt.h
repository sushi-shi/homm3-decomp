#ifndef HOMM3_TEXTWDGT_H
#define HOMM3_TEXTWDGT_H

#include <string>
#include <vector>

#include "fixed_ints.h"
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
    i32 BackColor;
    u32 Justify;
    textWidget(i32 textWidgetX, i32 textWidgetY,
               i32 textWidgetWidth, i32 textWidgetHeight,
               const char* textString, const char* textFontName,
               font::TColor color, i32 textWidgetId,
               u32 justify, i32 back_color = 0,
               i32 textWidgetStyle = widget::TEXT_WIDGET);
    virtual ~textWidget();
    void initialize(i32 x, i32 y, i32 w, i32 h, i32 id, i32 style,
                    const char* _text, const char* _font, font::TColor _color,
                    u32 _justify);
    virtual i32 Main(message& msg);
    virtual void zBufferDraw(u16* zBuffer, i32 id) const;
    virtual void Draw() const;
    // Draw chooses a dimmed font color, so there is no second dimming pass.
    virtual void Dim() const;

    void SetColor(font::TColor new_color);

    void SetBackColor(i32 new_color);

    virtual void SetText(const char* new_text) { Text = new_text; }

    void SetJustification(u32 justify);

    const char* GetText() { return Text.c_str(); }
};

inline void textWidget::SetColor(font::TColor new_color)
{
    Color = new_color;
}

class CSprite;
// Draw the requested sprite frame behind the text.
class iconBackedTextWidget : public textWidget {
public:
    iconBackedTextWidget();
    iconBackedTextWidget(i32 x, i32 y, i32 w, i32 h, const char* text,
                         const char* font, const char* back,
                         font::TColor color, i32 id, u32 justify,
                         i32 style);
    virtual void zBufferDraw(u16* zBuffer, i32 id) const;
    virtual void Draw() const;
    void SetBackgroundFrame(i32 frame);

private:
    CSprite* Background;
    i32 BackgroundFrame;
};

class Bitmap816;
class Bitmap16Bit;

// Retail bug: GetBitmap816 acquires a reference, but this class has
// no destructor to release it. The base releases only the font.
class bitmapBackedTextWidget : public textWidget {
public:
    bitmapBackedTextWidget();
    bitmapBackedTextWidget(i32 x, i32 y, i32 w, i32 h, const char* text,
                           const char* font, const char* back,
                           font::TColor color, i32 id, u32 justify,
                           i32 style);
    virtual void zBufferDraw(u16* zBuffer, i32 id) const;
    virtual void Draw() const;
    // The file of the picture, for a text entry laid over this widget.
    const char* GetBackgroundName() const;
    void SetBackground(const char* name);

private:
    Bitmap816* Background;
};

#endif
