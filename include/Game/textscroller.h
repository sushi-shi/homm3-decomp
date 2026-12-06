#ifndef HOMM3_TEXTSCROLLER_H
#define HOMM3_TEXTSCROLLER_H

#include <string>
#include <vector>

#include "slider.h"
#include "textwdgt.h"

class Bitmap16Bit;

class type_text_slider;

// The scenario-description scroller shared by the selection window and the
// stand-alone scenario-info popup.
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
    void setText(const char* text);
    void refresh(int firstLine);

    const char* m_fontFilename;

    std::vector<std::string> m_textLines;

    std::vector<textWidget*> m_lineImages;

    type_text_slider* m_textSlider;

public:
    Bitmap16Bit* m_background;
};

typedef type_text_scroller CScrollTextWidget;

#endif
