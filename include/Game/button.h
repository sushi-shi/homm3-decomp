// button.h - the widget/button family (basewin lineage; homm2's
// widget/button are the templates).
#ifndef HOMM3_BUTTON_H
#define HOMM3_BUTTON_H

#include <string>
#include <string.h>
#include <vector>

#include "csprite.h"
#include "font.h"
#include "inputmgr.h"
#include "resource.h"
#include "widget.h"

// Player-color palette targets. Both overloads of the free
// SetPlayerPaletteColors copy a per-player run out of a global table;
// the two differ in stride and destination offset. Opaque here - only
// the pointers cross this TU.
class palette;
class paletteHiColor;
class TPalette24;
class sample;

void SetPlayerPaletteColors(unsigned short* pPalette, int whichPlayer);
void setPlayerPaletteColors(paletteHiColor* pal, int whichPlayer);
void SetPlayerPaletteColors(TPalette24& pal, int whichPlayer);

class button : public widget {
public:
    friend class textButton;

private:
    CSprite* buttonIcon;
    int normalFrame;
    int selectedFrame;
    int disabled_frame;
    int m_highlightedFrame;
    bool endDialog;
    std::vector<int> hotKeyCodes;
    std::string Text;

public:
    // homm2 BUTTON.cpp's REPEAT_DELAY_TICKS, verbatim value.
    enum EButtonConstants {
        BUTTON_REPEAT_DELAY_TICKS = 60
    };
    button();
    void initialize(int x, int y, int w, int h, int id, const char* image, int normal, int selected, bool end, int hotkey, int style);
    void SetPalette(const char* palette_name);
    static sample* click_sample;
    button(int x, int y, int w, int h, int id, const char* image, int normal, int selected, bool end, int hotkey, int style);
    int Select(message& msg);
    int Deselect(message& msg);

    void set_disabled_frame(long frame);

    void SetText(const char* new_text) { Text = new_text; }
    void setHighlightFrame(long frame) { m_highlightedFrame = frame; }
    virtual int Main(message& msg);

    virtual int GetRealWidth() const;
    virtual int GetRealHeight() const;
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;
    virtual void Dim() const;

    virtual ~button();

    void set_hotkey(int code);
    void clear_hotkeys();
    // widget slot 12, overridden - the only override of it in the
    // image. Descriptive name inherited from widget.h.
    virtual void onSleepChange(int on);
    void SetPlayerPaletteColors(int whichPlayer);
};

inline void button::set_disabled_frame(long frame)
{
    disabled_frame = frame;
}

inline void button::set_hotkey(int code)
{
    hotKeyCodes.push_back(code);
}

// The separate vector<int>::clear wrapper.
inline void button::clear_hotkeys()
{
    hotKeyCodes.clear();
}

// Total 112.
class textButton : public button {
public:
    textButton();
    textButton(int x, int y, int w, int h, int id, const char* image, const char* text_, const char* font_name, int normal, int selected, bool end, int hotkey, int style, font::TColor new_color);

    virtual void Draw() const;

    virtual ~textButton();

    void SetText(const char* new_text) { Text = new_text; }

private:
    font* Font;
    font::TColor textColor;
};

// The dtor tears down exactly button's members, so the tail is POD.
struct type_icon_definition;

class type_func_button : public button {
public:
    typedef int (*handler_type)(message& msg);
    handler_type m_handler;
    type_func_button(long _x, long _y, long w, long h, long _id,
                     const char* image, handler_type newHandler,
                     int normal, int selected);
    type_func_button(const type_icon_definition& def, int _id, handler_type handler);
    virtual int Main(message& msg);

    virtual ~type_func_button();
};

#endif
