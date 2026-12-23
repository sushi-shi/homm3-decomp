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

class sample;

// Box64x30.pcx and Box64x32.pcx leave one pixel on each side.
// The widget sets the hit area. A 32-pixel slot can hold a 30-pixel
// sprite, as it does for both buttons at the university.
#define DIALOG_BUTTON_WIDTH 64
#define DIALOG_BUTTON_HEIGHT 30
#define TALL_BUTTON_HEIGHT 32
#define BUTTON_BOX_WIDTH (DIALOG_BUTTON_WIDTH + 2)
#define BUTTON_BOX_HEIGHT (DIALOG_BUTTON_HEIGHT + 2)
#define TALL_BUTTON_BOX_HEIGHT (TALL_BUTTON_HEIGHT + 2)

// The world and puzzle maps use Box66x32.pcx and iOkay32.def.
#define MAP_BUTTON_WIDTH 66
#define MAP_BUTTON_BOX_WIDTH (MAP_BUTTON_WIDTH + 2)

// HSBtns3.def and HSBtns5.def scroll the backpack left and right.
#define BACKPACK_ARROW_WIDTH 22
#define BACKPACK_ARROW_HEIGHT 46

// Windows adds a frame for the highlighted state.
class button : public widget {
public:
    // The constructor and initialize use the last two values for the
    // default disabled and hover frames.
    enum TButtonStates {
        eButtonNormal, eButtonSelected, eButtonDisabled, eButtonHighlighted
    };

    // textButton assigns and draws the inherited caption directly.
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
    button();
    void initialize(int x, int y, int w, int h, int id, const char* image, int normal, int selected, bool end, int hotkey, int style);
    void SetPalette(const char* palette_name);
    static sample* click_sample;
    button(int x, int y, int w, int h, int id, const char* image,
           int normal = eButtonNormal, int selected = eButtonSelected,
           bool end = false, int hotkey = 0, int style = widget::BUTTON);
    int Select(message& msg);
    int Deselect(message& msg);

    void set_disabled_frame(long frame);

    void SetText(const char* new_text) { Text = new_text; }
    // The random map window sets the highlight frame independently.
    void set_highlighted_frame(long frame) { m_highlightedFrame = frame; }
    virtual int Main(message& msg);

    virtual int GetRealWidth() const;
    virtual int GetRealHeight() const;
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;
    virtual void Dim() const;

    virtual ~button();

    void set_hotkey(int code);
    void remove_hotkey(int index);
    void clear_hotkeys();

protected:
    // The only override of widget slot 12 in the image.
    virtual void on_sleep(bool goToSleep);

public:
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

// Never called. Whether the argument was an index or a key code is
// unknown.
//
// Both a checked erase and a key search fit the Chinese order of the
// vector helpers.
inline void button::remove_hotkey(int index)
{
    if (static_cast<unsigned int>(index) < hotKeyCodes.size())
        hotKeyCodes.erase(hotKeyCodes.begin() + index);
}

inline void button::clear_hotkeys()
{
    hotKeyCodes.clear();
}

class textButton;

// The buttons of one window whose picture has an arrow in its first columns.
// The centered labels keep clear of it. Where one of them needs a lower size of
// the font for that and its language has one, all of them are shown in it:
//
//     +---------------------------+
//     | <|     Random Map     |   |
//     +---------------------------+
//      arrow                 arrow
class TArrowButtons {
public:
    explicit TArrowButtons(int arrow) : m_arrow(arrow) {}
    void add(const textButton* button) { m_buttons.push_back(button); }
    // Found from the labels each time, as the language can change.
    font& size(font& wanted) const;

private:
    int m_arrow;
    std::vector<const textButton*> m_buttons;
};

class textButton : public button {
public:
    textButton();
    // The window keeps the arrow buttons as long as it draws this one.
    textButton(int x, int y, int w, int h, int id, const char* image, const char* text_, const char* font_name, int normal, int selected, bool end, int hotkey, int style, font::TColor new_color, TArrowButtons* arrowButtons = NULL);

    virtual void Draw() const;

    virtual ~textButton();

    void SetText(const char* new_text) { Text = new_text; }

    // The first size from this one on that leaves the label a margin.
    font& sizeWithin(font& from, int margin) const
    {
        return from.sizeWithin(Text.c_str(), width - 2 * margin);
    }

private:
    font* Font;
    font::TColor textColor;
    const TArrowButtons* m_arrowButtons;
};

// The callback receives the original message with the parent window set.
struct type_icon_definition;

class type_func_button : public button {
public:
    typedef int (*handler_type)(message& msg);
    handler_type m_handler;
    type_func_button(long _x, long _y, long _width, long _height,
                     long _id, const char* _image, handler_type _handler,
                     int _normal = eButtonNormal, int _selected = eButtonSelected);
    type_func_button(const type_icon_definition& def, int _id,
                     handler_type _handler);
    virtual int Main(message& msg);
};

#endif
