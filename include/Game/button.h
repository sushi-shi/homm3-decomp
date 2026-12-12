// button.h - the widget/button family (basewin lineage; homm2's
// widget/button are the templates).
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

// Player-color palette targets. Both overloads of the free
// SetPlayerPaletteColors (0x5ffe20 / 0x5ffe40) copy a per-player run
// out of a global table; the two differ in stride and destination
// offset (16 dwords -> +0x1c0 vs 24 dwords -> +0x2bc), which is what
// proves they are distinct types. Opaque here - only the pointers
// cross this TU. Type NAMES are provisional (no DC/NH3API evidence).
class palette;
class paletteHiColor;
class TPalette24;
class sample;

void SetPlayerPaletteColors(unsigned short* pPalette, int whichPlayer);
void setPlayerPaletteColors(paletteHiColor* pal, int whichPlayer);
void SetPlayerPaletteColors(TPalette24& pal, int whichPlayer);

// Layout PROVEN by the retail ctor 0x455ef0 (member stores) and dtor
// 0x4560f0 (member teardown): buttonIcon@0x30, normalFrame@0x34,
// selectedFrame@0x38, disabledFrame@0x3c (ctor seeds 2), highlightedFrame
// @0x40 (ctor seeds 3 - retail-only, absent from the DC roster), endDialog@
// 0x44, hotKeyCodes@0x48 (VC6 std::vector<int>, 16 B), Text@0x58 (VC6
// std::string, 16 B; the dtor shows the native refcounted-string
// teardown, so retail uses VC6's own STL, not DC's STLport). Total 104.
// No SIZE assert: the clang arm's host STL sizes differ.
class button : public widget {
public:
    // Dreamcast's button::TButtonStates. The constructor and initialize
    // use the last two values for the default disabled and hover frames.
    enum TButtonStates {
        eButtonNormal, eButtonSelected, eButtonDisabled, eButtonHighlighted
    };

    // DC textButton::Draw (0x57b98, button.cpp:538) directly passes
    // button::Text at +84 to string::c_str; its field record is private.
    // Retail 0x456ca0 does the same at +0x58: this specific derived class
    // therefore needs friendship, with no intervening text accessor.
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
    // Retail .bss 0x694da4 (defined in button.cpp).
    static sample* click_sample;
    button(int x, int y, int w, int h, int id, const char* image, int normal, int selected, bool end, int hotkey, int style);
    int Select(message& msg);
    // E:\gamedcs\button.cpp:401
    int Deselect(message& msg);

    void set_disabled_frame(long frame);

    // Dreamcast homes SetText and set_hotkey in Button.h itself; the
    // wrapper is inlined at its call sites.
    DC_ADDRESS(0x057da4, 0x18)
    DC_LOC(78, 1)
    void SetText(const char* new_text) { Text = new_text; }
    // The later private highlight frame has no Dreamcast field; its outside
    // writer (TSingleSelectionWindow::createRandomMapOptionWidgets) takes the same
    // setter form beside set_disabled_frame. Project name.
    void setHighlightFrame(long frame) { m_highlightedFrame = frame; }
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
    // widget slot 12, overridden at 0x456a10 - the only override of it
    // in the image. Descriptive name inherited from widget.h.
    virtual void onSleepChange(bool goToSleep);
    void SetPlayerPaletteColors(int whichPlayer);
};

// Dreamcast button.h:99 (one store); used in the six loops of
// TSingleSelectionWindow::CreateFilterWidgets.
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
// Dreamcast declares remove_hotkey(int) between set_hotkey and
// clear_hotkeys. SoD 3.1 emits vector<int>::begin
// immediately after clear (0x41ff20), end only at 0x4204f0, and _Destroy
// at 0x4205e0 before the three-argument insert (0x420ef0). An indexed
// single erase accounts for all three. Searching by key with end() moves
// end ahead of clear. The argument name and body are inferred.
inline void button::remove_hotkey(int index)
{
    hotKeyCodes.erase(hotKeyCodes.begin() + index);
}

// Dreamcast button.h:120-122: the separate vector<int>::clear wrapper.
// TAdvMenu::SetSleepImage retains this call in its source line table.
DC_ADDRESS(0x002e30, 0x18)
DC_LOC(120, 3)
inline void button::clear_hotkeys()
{
    hotKeyCodes.clear();
}

// Dreamcast roster: Font@96, textColor@100 (font::TColor) - retail
// button is 104, so Font@0x68, textColor@0x6c (the dtor Disposes
// [this+0x68]). Total 112.
class textButton : public button {
public:
    textButton();
    textButton(int x, int y, int w, int h, int id, const char* image, const char* text_, const char* font_name, int normal, int selected, bool end, int hotkey, int style, font::TColor new_color);

    virtual void Draw() const;    // slot 4, retail 0x456ca0

    virtual ~textButton();  // retail 0x456bf0

    // DC assigns the inherited Text string directly, distinct from
    // button::SetText; inlined in TurnChatOn/Off.
    DC_ADDRESS(0x14762c, 0x24)
    DC_LOC(136, 1)
    void SetText(const char* new_text) { Text = new_text; }

private:
    font* Font;
    font::TColor textColor;
};

// DC gives only a forward ref. The dtor (retail 0x456db0) tears down
// exactly button's members, so the tail is POD; Main proves handler is
// a fastcall message handler at 0x68 (call [this+0x68] with ecx=msg).
struct type_icon_definition;

class type_func_button : public button {
public:
    typedef int (*handler_type)(message& msg);
    handler_type m_handler;
    type_func_button(long _x, long _y, long w, long h, long _id,
                     const char* image, handler_type newHandler,
                     int normal, int selected);
    type_func_button(const type_icon_definition& def, int _id, handler_type handler);
    virtual int Main(message& msg);  // slot 2, retail 0x456e50

    virtual ~type_func_button();  // retail 0x456db0
};

#endif  /* HOMM3_BUTTON_H */
