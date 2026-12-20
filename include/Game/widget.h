#ifndef HOMM3_WIDGET_H
#define HOMM3_WIDGET_H

#include "va.h"

class heroWindow;
struct message;

// Labels and artwork can share this ID. findWidget returns it for a miss
// too, so use findWidgetPtr when the distinction matters.
#define NO_WIDGET_ID (-1)

// Widgets belong to one window and form a priority-ordered list.
//
// Evidence: The Windows constructor and vtable give 48 bytes and 13 slots.
// Open is virtual here. Windows replaces the DC focusable and on fields
// with a sleep counter and adds the protected on_sleep(bool) callback.
// SoD 3.1 jumps at 0x728780 and 0x4a09a0 support the base and button hooks.
class widget {
public:
    enum EStatusFlags {
        WIDGET_STATUS_MASK = 0xFFFF,
        WIDGET_SELECTED = 1,
        WIDGET_ACTIVE = 2,
        WIDGET_DRAWN = 4,
        WIDGET_DIMMED = 8,
        WIDGET_HIGHLIGHTED = 16,
        WIDGET_DISABLED = 32,
        WIDGET_DIMMED_NODRAW = 4096,
        WIDGET_ASLEEP = 8192,
        WIDGET_UPDATE = 16384
    };
    // WIDGET_REDRAW_DIALOG invokes the draw callback again without exiting.
    enum EReturnCodes {
        WIDGET_END_DIALOG = 10,
        WIDGET_SELECT = 12,
        WIDGET_DESELECT = 13,
        WIDGET_RIGHT_SELECT = 14,
        WIDGET_REDRAW_DIALOG = 0x20
    };
    enum ECommands {
        WIDGET_ACTIVATE = 1,
        WIDGET_DRAW = 2,
        WIDGET_SET_TEXT = 3,
        WIDGET_SET_ICON_FRAME = 4,
        WIDGET_SET_STATUS = 5,
        WIDGET_CLEAR_STATUS = 6,
        WIDGET_GET_TEXT = 7,
        WIDGET_SET_ICON_COLOR = 8,
        WIDGET_SET_COLOR = 8,
        WIDGET_SET_ICON_NAME = 9,
        WIDGET_SET_PALETTE = 10,
        WIDGET_SET_IMAGE = 11,
        WIDGET_SET_ICON_SEQUENCE = 12,
        WIDGET_SET_PLAYER_PALETTE_COLORS = 13,
        WIDGET_SET_SLIDER_STATE = 49,
        WIDGET_SET_SLIDER_RESOLUTION = 50,
        WIDGET_SET_TEXT_LEN = 51,
        WIDGET_SET_X = 52,
        WIDGET_SET_Y = 53,
        WIDGET_SET_ITEM = 54,
        WIDGET_GET_ITEM = 55,
        WIDGET_ADD_ITEM = 56,
        WIDGET_CHANGE_ITEM = 57,
        WIDGET_DELETE_ITEM = 58,
        WIDGET_DELETE_ALL_ITEMS = 59,
        WIDGET_SET_WIDTH = 61,
        WIDGET_SET_HEIGHT = 62,
        WIDGET_SET_COLORIZE = 63,
        WIDGET_SET_FOCUS = 64
    };
    enum EQualifiers {
        WIDGET_SINGLE_CLICK = 1,
        WIDGET_DOUBLE_CLICK = 2
    };
    enum ETypes {
        NULL_WIDGET = 0,
        BORDER = 1,
        BUTTON = 2,
        TEXT_BUTTON = 3,
        DRAGBAR = 4,
        TEXT_WIDGET = 8,
        ICON_WIDGET = 16,
        // Center horizontally and leave two pixels below the image if it fits.
        ICON_WIDGET_XC_YBM2 = 17,
        // Creature portraits use the crop rectangle of the waiting pose.
        ICON_WIDGET_CREATURE = 18,
        UPDATE_WIDGET = 32,
        DIMMER_WIDGET = 64,
        MONO_WIDGET = 128,
        TEXT_ENTRY_WIDGET = 256,
        COLORED_BORDER = 1024,
        BITMAP_BORDER = 2048,
        HIT_SELECT_BUTTON = 4096,
        REL_VERIFY_BUTTON = 8192,
        USER = 16384
    };
    // Buttons and sliders repeat while held in this style.
    enum EStyles {
        WIDGET_STYLE_AUTO_REPEAT = HIT_SELECT_BUTTON
    };
    widget();
    widget(short widgetX, short widgetY, short widgetWidth, short widgetHeight, short widgetId, short widgetStyle);
    virtual ~widget();  // slot 0
    void initialize(int _x, int _y, int _w, int _h, int _id, int _style);
    virtual int Open(int newPriority, heroWindow* parent);  // slot 1
    void Close();
    // Overrides may call the shared body explicitly.
    virtual int Main(message& msg) = 0;  // slot 2
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const = 0;  // slot 3
    virtual void Draw() const = 0;  // slot 4

    VA(0x004021d0, 0x5)
    DC_ADDRESS(0x002de4, 0x4)
    MAC_ADDRESS(0x0041b4, 0x8)  // vtable slot 5 + exact height read, retail-only
    DC_LOC(144, 1)  // DC stub
    virtual int GetRealHeight() const { return height; }  // slot 5

    VA(0x004021e0, 0x5)
    DC_ADDRESS(0x002de8, 0x4)
    MAC_ADDRESS(0x0041bc, 0x8)  // vtable slot 6 + exact width read, retail-only
    DC_LOC(147, 1)  // DC stub
    virtual int GetRealWidth() const { return width; }  // slot 6
    virtual void process_hover();  // slot 7
    virtual void Dim() const;  // slot 8
    virtual void enable(bool arg);  // slot 9

    void force_update();
    void hide();
    void show();
    const char* get_help_text() const;
    const char* get_rclick_text() const;
    void set_help_text(const char* text, const char* rclick, bool copyText);
    void set_visible(bool arg);
    void sleep(bool go_to_sleep);
    bool is_asleep() const;
    int send_message(widget::ECommands command, int extra);
    static void clear_hover_widget();

    VA(0x00404df0, 0x1)
    DC_ADDRESS(0x054d1c, 0x4)
    MAC_ADDRESS(0x05ef60, 0x4)  // shared empty focus hook, vtable slots 10/11;
    DC_LOC(186, 1)  // DC stub
    virtual void OnSetFocus() {}  // slot 10

    DC_ADDRESS(0x054d20, 0x4)
    DC_LOC(187, 1)  // DC stub
    virtual void OnKillFocus() {}  // slot 11

    heroWindow* parentWindow;
    widget* prevWidget;
    widget* nextWidget;
    short id;
    short priority;
    short style;
    short status;
    short x;
    short y;
    short width;
    short height;

protected:
    char* RollOver;
    char* RightClick;
    bool freeText;

public:
    int m_sleepCount;

protected:
    static widget* last_hover_widget;

    virtual void on_sleep(bool goToSleep);  // slot 12
};
SIZE(widget, 48);

DC_ADDRESS(0x12859c, 0xc)
DC_LOC(225, 2)
inline void widget::clear_hover_widget()
{
    last_hover_widget = NULL;
}

DC_ADDRESS(0x06a3e8, 0x4)
DC_LOC(231, 2)  // DC stub
inline const char* widget::get_help_text() const
{
    return RollOver;
}

// Fall back to the rollover text when there is no separate right-click help.
DC_ADDRESS(0x05abe4, 0x10)
DC_LOC(236, 3)
inline const char* widget::get_rclick_text() const
{
    if (RightClick)
        return RightClick;
    else
        return RollOver;
}

// Sleeps nest. Only the first sleep and the matching final wake notify
// the widget, even if several modal windows cover it.
//
//        sleep    sleep    wake     wake
//   0 --------> 1 -----> 2 -----> 1 -----> 0
//       on_sleep(true)           on_sleep(false)
DC_ADDRESS(0x002dec, 0x24)
DC_LOC(244, 4)
inline void widget::sleep(bool go_to_sleep)
{
    if (go_to_sleep) {
        if (m_sleepCount++ == 0)
            on_sleep(true);
    } else {
        if (--m_sleepCount == 0)
            on_sleep(false);
    }
}

inline bool widget::is_asleep() const
{
    return m_sleepCount > 0;
}

DC_ADDRESS(0x05abf4, 0x24)
DC_LOC(251, 4)
inline void widget::hide()
{
    send_message(WIDGET_CLEAR_STATUS, WIDGET_ACTIVE | WIDGET_DRAWN);
}

DC_ADDRESS(0x05ac18, 0x24)
DC_LOC(257, 4)
inline void widget::show()
{
    send_message(WIDGET_SET_STATUS, WIDGET_ACTIVE | WIDGET_DRAWN);
}

VA(0x005629b0, 0x22)  // hd-crossbuild; Widget.h:263
DC_ADDRESS(0x056df8, 0x28)
DC_LOC(263, 6)
inline void widget::set_visible(bool arg)
{
    if (arg)
        send_message(WIDGET_SET_STATUS, WIDGET_DRAWN);
    else
        send_message(WIDGET_CLEAR_STATUS, WIDGET_DRAWN);
}

DC_ADDRESS(0x056e20, 0x1c)
DC_LOC(271, 3)
inline void widget::force_update()
{
    send_message(WIDGET_SET_STATUS, WIDGET_UPDATE);
}

#endif  /* HOMM3_WIDGET_H */
