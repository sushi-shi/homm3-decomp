// textscroller.h - scenario-description scroller.
#ifndef HOMM3_TEXTSCROLLER_H
#define HOMM3_TEXTSCROLLER_H

#include <string>
#include <vector>

#include "slider.h"
#include "textwdgt.h"

class Bitmap16Bit;

// The scenario-description scroller shared by the selection window and the
// stand-alone scenario-info popup. Retail fixes its original type identity,
// constructor ABI, member offsets, and complete 0x5c extent.
class type_text_scroller : public widget {
public:
    type_text_scroller(const char* text, int newX, int newY, int w, int h,
                       const char* fontName, font::TColor color,
                       slider::EGraphics graphics);
    virtual ~type_text_scroller();
    virtual int Open(int newPriority, heroWindow* parent);
    virtual int Main(message& msg);
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;
    void set_text(const char* text);
    // Evidence: the name fits the SoD 3.1 jump table.
    void scroll_to(int firstLine);

    const char* m_fontFilename;

    std::vector<std::string> m_textLines;

    std::vector<textWidget*> m_lineWidgets;

    slider* m_textSlider;

public:
    Bitmap16Bit* m_background;
};
SIZE(type_text_scroller, 0x5c);

#endif  /* HOMM3_TEXTSCROLLER_H */
