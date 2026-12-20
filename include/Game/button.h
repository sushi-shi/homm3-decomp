#ifndef HOMM3_BUTTON_H
#define HOMM3_BUTTON_H

#include "va.h"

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

// Windows adds a frame for the highlighted state. The key list and
// caption follow the dialog flag at +0x48 and +0x58.
class button : public widget {
public:
    // Dreamcast's button::TButtonStates. The constructor and initialize
    // use the last two values for the default disabled and hover frames.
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

    DC_ADDRESS(0x057da4, 0x18)
    DC_LOC(78, 1)
    void SetText(const char* new_text) { Text = new_text; }
    // The random map window sets the highlight frame independently.
    void set_highlighted_frame(long frame) { m_highlightedFrame = frame; }
    virtual int Main(message& msg);  // slot 2, retail 0x456190

    virtual int GetRealWidth() const;  // slot 6, folded retail 0x4eab20
    virtual int GetRealHeight() const; // slot 5, folded retail 0x4eab30
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const; // slot 3
    virtual void Draw() const;  // slot 4, retail 0x456940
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

DC_ADDRESS(0x0669f4, 0x6)
DC_LOC(99, 2)
inline void button::set_disabled_frame(long frame)
{
    disabled_frame = frame;
}

VA(0x004e1370, 0x1AF)
DC_ADDRESS(0x002e10, 0x20)
DC_LOC(104, 3)
inline void button::set_hotkey(int code)
{
    hotKeyCodes.push_back(code);
}

// Dead in retail (never called; SoD 3.1, unconfirmed in Complete):
// Dreamcast declares remove_hotkey(int). Whether the argument was an
// index or a key code is unknown.
//
// Both a checked erase and a key search fit the Chinese order of
// the vector helpers. See docs/reference/link-layout.md.
// @dc-declaration-only: 0x57ee
inline void button::remove_hotkey(int index)
{
    if (static_cast<unsigned int>(index) < hotKeyCodes.size())
        hotKeyCodes.erase(hotKeyCodes.begin() + index);
}

DC_ADDRESS(0x002e30, 0x18)
DC_LOC(120, 3)
inline void button::clear_hotkeys()
{
    hotKeyCodes.clear();
}

class textButton : public button {
public:
    textButton();
    textButton(int x, int y, int w, int h, int id, const char* image, const char* text_, const char* font_name, int normal, int selected, bool end, int hotkey, int style, font::TColor new_color);

    virtual void Draw() const;    // slot 4, retail 0x456ca0

    virtual ~textButton();  // retail 0x456bf0

    DC_ADDRESS(0x14762c, 0x24)
    DC_LOC(136, 1)
    void SetText(const char* new_text) { Text = new_text; }

private:
    font* Font;
    font::TColor textColor;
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
    virtual int Main(message& msg);  // slot 2, retail 0x456e50
};

#endif  /* HOMM3_BUTTON_H */
