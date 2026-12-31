#ifndef HOMM3_BUTTON_H
#define HOMM3_BUTTON_H

#include <string>
#include <string.h>
#include <vector>

#include "fixed_ints.h"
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
    i32 normalFrame;
    i32 selectedFrame;
    i32 disabled_frame;
    i32 m_highlightedFrame;
    bool endDialog;
    std::vector<i32> hotKeyCodes;
    std::string Text;

public:
    button();
    void initialize(i32 x, i32 y, i32 w, i32 h, i32 id, const char* image, i32 normal, i32 selected, bool end, i32 hotkey, i32 style);
    void SetPalette(const char* palette_name);
    static sample* click_sample;
    // The click of a pressed button, played even with sounds off.
    static void PlayClickSound();
    button(i32 x, i32 y, i32 w, i32 h, i32 id, const char* image,
           i32 normal = eButtonNormal, i32 selected = eButtonSelected,
           bool end = false, i32 hotkey = 0, i32 style = widget::BUTTON);
    i32 Select(message& msg);
    i32 Deselect(message& msg);

    void set_disabled_frame(i32 frame);

    void SetText(const char* new_text) { Text = new_text; }
    // The random map window sets the highlight frame independently.
    void set_highlighted_frame(i32 frame) { m_highlightedFrame = frame; }
    i32 FrameNow() const;
    virtual i32 Main(message& msg);

    virtual i32 GetRealWidth() const;
    virtual i32 GetRealHeight() const;
    virtual void zBufferDraw(u16* zBuffer, i32 id) const;
    virtual void Draw() const;
    virtual void Dim() const;

    virtual ~button();

    void set_hotkey(i32 code);
    void remove_hotkey(i32 index);
    void clear_hotkeys();
    // Replace the picture (WIDGET_SET_ICON_NAME).
    void SetSprite(const char* image);
    // Size the button to its picture.
    void FitToImage();
    // The frames shown up and pressed, for a face that follows the
    // modifier keys, and for the marks of ERA's radio buttons and tick boxes.
    void SetFrames(i32 normal, i32 selected);

protected:
    // The only override of widget slot 12 in the image.
    virtual void on_sleep(bool goToSleep);

public:
    void SetPlayerPaletteColors(i32 whichPlayer);
};

inline void button::set_disabled_frame(i32 frame)
{
    disabled_frame = frame;
}

inline void button::set_hotkey(i32 code)
{
    hotKeyCodes.push_back(code);
}

// Never called. Whether the argument was an index or a key code is
// unknown.
//
// Both a checked erase and a key search fit the Chinese order of the
// vector helpers.
inline void button::remove_hotkey(i32 index)
{
    if (static_cast<u32>(index) < hotKeyCodes.size())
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
    explicit TArrowButtons(i32 arrow) : m_arrow(arrow) {}
    void add(const textButton* button) { m_buttons.push_back(button); }
    // Found from the labels each time, as the language can change.
    font& size(font& wanted) const;

private:
    i32 m_arrow;
    std::vector<const textButton*> m_buttons;
};

class textButton : public button {
public:
    textButton();
    // The window keeps the arrow buttons as long as it draws this one.
    textButton(i32 x, i32 y, i32 w, i32 h, i32 id, const char* image, const char* text_, const char* font_name, i32 normal, i32 selected, bool end, i32 hotkey, i32 style, font::TColor new_color, TArrowButtons* arrowButtons = NULL);

    virtual void Draw() const;

    virtual ~textButton();

    void SetText(const char* new_text) { Text = new_text; }

    // The first size from this one on that leaves the label a margin.
    font& sizeWithin(font& from, i32 margin) const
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
    typedef i32 (*handler_type)(message& msg);
    handler_type m_handler;
    type_func_button(i32 _x, i32 _y, i32 _width, i32 _height,
                     i32 _id, const char* _image, handler_type _handler,
                     i32 _normal = eButtonNormal, i32 _selected = eButtonSelected);
    type_func_button(const type_icon_definition& def, i32 _id,
                     handler_type _handler);
    virtual i32 Main(message& msg);
};

#endif
