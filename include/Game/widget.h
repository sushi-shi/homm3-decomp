// widget.h - the basewin widget base.
#ifndef HOMM3_WIDGET_H
#define HOMM3_WIDGET_H

class heroWindow;
class message;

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
    // widget::style values; 0x1000 is homm2's WIDGET_KIND_AUTO_REPEAT
    // role (button::Main's repeat-timer head keys on it).
    enum EStyles {
        WIDGET_STYLE_AUTO_REPEAT = 0x1000
    };
    enum EReturnCodes {
        WIDGET_END_DIALOG = 10,
        WIDGET_SELECT = 12,
        WIDGET_DESELECT = 13,
        WIDGET_RIGHT_SELECT = 14,
        WIDGET_RETURN_32 = 0x20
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
    widget();
    widget(short widgetX, short widgetY, short widgetWidth, short widgetHeight, short widgetId, short widgetStyle);
    virtual ~widget();
    void initialize(int _x, int _y, int _w, int _h, int _id, int _style);
    virtual int Open(int newPriority, heroWindow* parent);
    // The ordinary definition remains in widget.cpp.
    void Close();
    virtual int Main(message& msg) = 0;
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const = 0;
    // These hooks write to the destination bitmap through its pointer.
    virtual void Draw() const = 0;

    virtual int GetRealHeight() const { return height; }

    virtual int GetRealWidth() const { return width; }
    virtual void process_hover();
    virtual void Dim() const;
    virtual void enable(bool arg);

    void force_update() { send_message(WIDGET_SET_STATUS, WIDGET_UPDATE); }

    void hide()
    {
        send_message(WIDGET_CLEAR_STATUS, WIDGET_ACTIVE | WIDGET_DRAWN);
    }

    void show()
    {
        send_message(WIDGET_SET_STATUS, WIDGET_ACTIVE | WIDGET_DRAWN);
    }

    const char* get_help_text() const { return RollOver; }

    const char* get_rclick_text() const
    {
        return RightClick ? RightClick : RollOver;
    }
    void set_help_text(const char* text, const char* rclick, bool copyText);

    void set_visible(bool arg)
    {
        if (arg)
            send_message(WIDGET_SET_STATUS, WIDGET_DRAWN);
        else
            send_message(WIDGET_CLEAR_STATUS, WIDGET_DRAWN);
    }

    void sleep(bool go_to_sleep)
    {
        if (go_to_sleep) {
            if (m_sleepCount++ == 0)
                onSleepChange(1);
        } else {
            if (--m_sleepCount == 0)
                onSleepChange(0);
        }
    }
    int send_message(widget::ECommands command, int extra);

    static void clear_hover_widget() { last_hover_widget = NULL; }

    virtual void OnSetFocus() {}

    virtual void OnKillFocus() {}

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

public:
    // Slot 12.
    virtual void onSleepChange(int on);
};

#endif
