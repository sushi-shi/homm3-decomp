#ifndef HOMM3_TEXTSCROLLER_H
#define HOMM3_TEXTSCROLLER_H

#include <string>
#include <vector>

#include "fixed_ints.h"
#include "slider.h"
#include "textwdgt.h"

class Bitmap16Bit;

// The selection window and scenario information popup share this scroller.
class type_text_scroller : public widget {
public:
    type_text_scroller(const char* text, i32 newX, i32 newY, i32 w, i32 h,
                       const char* fontName, font::TColor color,
                       slider::EGraphics graphics);
    virtual ~type_text_scroller();
    virtual i32 Open(i32 newPriority, heroWindow* parent);
    virtual i32 Main(message& msg);
    virtual void zBufferDraw(u16* zBuffer, i32 id) const;
    virtual void Draw() const;
    void set_text(const char* text);
    // In ERA Help and campaign descriptions, add a slider only after
    // checking whether every line will fit at the full width.
    void setArticle(const char* text);
    void scroll_to(i32 firstLine);

    const char* m_fontFilename;

    std::vector<std::string> m_textLines;

    std::vector<textWidget*> m_lineWidgets;

    slider* m_textSlider;

public:
    Bitmap16Bit* m_background;

private:
    void layoutText(const char* text, bool fit);
};

#endif
