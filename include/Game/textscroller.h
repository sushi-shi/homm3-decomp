#ifndef HOMM3_TEXTSCROLLER_H
#define HOMM3_TEXTSCROLLER_H

#include "Platform/Utf8.h"
#include <vector>

#include "fixed_ints.h"
#include "slider.h"
#include "textwdgt.h"

class Bitmap16Bit;

// The selection window and scenario information popup share this scroller.
class type_text_scroller : public widget {
public:
    type_text_scroller(utf8::View text, i32 newX, i32 newY, i32 w, i32 h,
                       utf8::View fontName, font::TColor color,
                       slider::EGraphics graphics);
    virtual ~type_text_scroller();
    virtual i32 Open(i32 newPriority, heroWindow* parent);
    virtual i32 Main(message& msg);
    virtual void zBufferDraw(u16* zBuffer, i32 id) const;
    virtual void Draw() const;
    void set_text(utf8::View text);
    void scroll_to(i32 firstLine);

    utf8::View m_fontFilename;

    std::vector<utf8::Text> m_textLines;

    std::vector<textWidget*> m_lineWidgets;

    slider* m_textSlider;

public:
    Bitmap16Bit* m_background;
};

#endif
