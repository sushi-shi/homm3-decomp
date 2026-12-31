#include "platform.h"
#include "includes.h"
#include "armygrp.h"
#include "bitmap16.h"
#include "bitmap816.h"
#include "creaturetype.h"
#include "font.h"
#include "game.h"
#include "global.h"
#include "inputmgr.h"
#include "kb.h"
#include "misc.h"
#include "slider.h"
#include "textwdgt.h"
#include "era.h"
#include "era_choices.h"
#include "era_frame.h"
#include "era_health_bars.h"
#include "era_language.h"
#include "era_pixels.h"
#include "era_settings.h"
#include "Platform/Input.h"

#include <math.h>
#include <string.h>

namespace Era {

static const Rgb g_light = { 0x7A, 0x65, 0x48 };
static const Rgb g_dark = { 0x31, 0x21, 0x10 };

// The lines and places that the window has carved into its background.
class Carving : public border {
    void line(int left, int top, int w, int h, const Rgb& color) const
    {
        fillColor(*gpWindowManager->screenBitmap, parentWindow->x + left, parentWindow->y + top, w, h, color);
    }

    void edge(int left, int top, int w, int h, const Rgb& color) const
    {
        line(left, top, w, 1, color);
        line(left, top + 1, 1, h - 2, color);
        line(left + w - 1, top + 1, 1, h - 2, color);
        line(left, top + h - 1, w, 1, color);
    }

    // The same color with its strongest part changed by so much.
    void shade(int left, int top, int w, int h, int change) const
    {
        Bitmap16Bit& screen = *gpWindowManager->screenBitmap;
        for (int row = 0; row < h; ++row)
            for (int column = 0; column < w; ++column) {
                const int screenX = parentWindow->x + left + column, screenY = parentWindow->y + top + row;
                Rgb color = pixelColor(screen, screenX, screenY);
                const int old = max(color.red, max(color.green, color.blue));
                if (!old && change < 0)
                    continue;
                const int now = max(0, min(old + change, 255));
                color.red = old ? color.red * now / old : now;
                color.green = old ? color.green * now / old : now;
                color.blue = old ? color.blue * now / old : now;
                setPixelColor(screen, screenX, screenY, color);
            }
    }

public:
    Carving(int w, int h) : border(0, 0, w, h, NO_WIDGET_ID, widget::BORDER) {}
    virtual void Draw() const
    {
        const int depth = 50;
        shade(25, 31, 124, 1, -depth);
        shade(25, 32, 1, 118, -depth);
        shade(26, 150, 124, 1, depth);
        shade(149, 32, 1, 118, depth);
        line(158, 24, 1, 122, g_light);
        line(159, 24, 1, 122, g_dark);
        edge(16, 164, 418, 52, g_light);
        edge(17, 165, 416, 50, g_dark);
        const Rgb black = { 0, 0, 0 };
        line(300, 179, 126, 26, black);
        line(24, 222, 402, 1, g_light);
        line(24, 223, 402, 1, g_dark);
    }
};

// The number of a stack with the strip as a battle shows it. With the colors that follow the
// health it runs empty and begins again.
class HealthPreview : public border {
    enum { Rest = 16, Step = 100 };
    Bitmap816* m_box;
    int m_width;
    int m_next;

    HealthPreview(const HealthPreview&);
    void operator=(const HealthPreview&);

public:
    HealthPreview(int right, int bottom)
        : border(right - 25, bottom - 30, 0, 0, NO_WIDGET_ID, widget::BITMAP_BORDER),
          m_box(ResourceManager::GetBitmap816("CmNumWin.pcx")), m_width(HEALTH_BAR_WIDTH),
          m_next(GameTime::Get())
    {
        width = m_box->GetWidth();
        height = m_box->GetHeight();
    }
    virtual ~HealthPreview() { ResourceManager::Dispose(m_box); }
    // True if it must be drawn again.
    bool advance()
    {
        if (!GameTime::IsPast(m_next))
            return false;
        m_next = GameTime::NextFrameTime(m_next, Step);
        if (!settings().barProgressive)
            return false;
        m_width = m_width < 2 ? HEALTH_BAR_WIDTH : m_width - 1;
        return true;
    }
    virtual void Draw() const
    {
        Bitmap16Bit* screen = gpWindowManager->screenBitmap;
        const int left = parentWindow->x + x;
        const int top = parentWindow->y + y;
        const int shift = static_cast<int>(settings().barShift);
        m_box->Draw(0, 0, width, height, screen, left, top - shift, true);
        m_box->Draw(0, 0, width, height, screen, left, top, true);
        screen->Colorize(left + 1, top + 1, width - 2, height - 2, 0.75f, 0.8f);
        tinyFont->DrawBoundedString("505", screen, left, top, width, height, font::PRIMARY,
                                    font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        const HealthStrip strip(top, height, shift);
        const int still = settings().barProgressive ? m_width : int(Rest);
        if (strip.height > 0)
            drawHealth(*gpWindowManager->screenBitmap, left + 1, strip.top, strip.height, still, float(still) / HEALTH_BAR_WIDTH);
    }
};

static const struct {
    float Settings::* value;
    int positions;
    const char* text;
} g_levels[] = {
    { &Settings::barFill, 101, "gem_plugin.combat_hints.text.color_health" },
    { &Settings::barLoss, 101, "gem_plugin.combat_hints.text.color_loss" },
    { &Settings::barSaturation, 11, "gem_plugin.combat_hints.text.saturation" },
    { &Settings::barShift, 37, "gem_plugin.combat_hints.text.height" }
};

static const struct {
    int Settings::* value;
    const char* text;
} g_switches[] = {
    { &Settings::healthBar, "gem_plugin.combat_hints.text.enable" },
    { &Settings::barHeld, "gem_plugin.combat_hints.text.held" },
    { &Settings::barProgressive, "gem_plugin.combat_hints.text.progressive" }
};

enum {
    Levels = sizeof(g_levels) / sizeof(g_levels[0]),
    Shift = Levels - 1,
    Switches = sizeof(g_switches) / sizeof(g_switches[0]),
    HighestShift = 18
};

// Of a key that barKeyAllowed takes.
static std::string keyName(int key)
{
    static const struct {
        int key;
        const char* name;
    } s_names[] = {
        { platform::keyBackspace, "backspace" }, { platform::keyLeftShift, "shift" },
        { platform::keyRightShift, "shift" }, { platform::keyControl, "ctrl" },
        { platform::keyAlt, "alt" }, { platform::keyGrave, "tilde" }
    };
    const std::string names = "gem_plugin.combat_hints.text.key_names.";
    for (int i = 0; i < sizeof(s_names) / sizeof(s_names[0]); ++i)
        if (s_names[i].key == key)
            return modText(names + s_names[i].name);
    std::string text = modText(names + "character");
    const std::string mark = "@key@";
    const std::string::size_type at = text.find(mark);
    if (at != std::string::npos)
        text.replace(at, mark.size(), 1, static_cast<char>(gpInputManager->scanCodeTable[key]));
    return text;
}

// SettingsDlg (0x10008FF0 to 0x1000A0C0) of "ERA_SystemOptionsExtension.era". Each change
// counts at once, a battle shows it with the next picture.
//
//        24       150 170                     394
//   20   | [creature] ||  Enable ...           [v] |
//        |            ||  Only with the key    [v] |
//        |      [505] ||  Progressive colours  [v] |
//  164   | +-------------------------------------+ |
//        | | [key]  Change held hotkey   ['CTRL']| |
//  222   | --------------------------------------- |
//        |      Change Health Bar appearance:      |
//  264   | [<---o--->]  Set colour for ...         |  four bars, 34 pixels apart
//  410   | [Default]                        [ OK ] |
class HealthBarOptions : public FrameWindow {
    enum Item { Key = 15, KeyNamed = 17, KeyWords = 23, Default = 9, Switch = 7, SwitchWords = 20, Level = 100,
                LevelWords = 200, Heading = 24 };
    enum { DefaultFrame = 12, DefaultPressedFrame };   // of wogbttn.def

    class LevelBar : public slider {
        HealthBarOptions& m_window;

    public:
        LevelBar(HealthBarOptions& window, int level)
            : slider(24, 264 + 34 * level, 160, 16, Level + level, g_levels[level].positions, NULL, BROWN, 2, false),
              m_window(window) {}
        virtual void on_state_change() { m_window.move(id - Level, currentState); }
    };
    friend class LevelBar;

    HealthPreview* m_preview;
    bool m_waiting;             // for the key that the player wants

    // The numbers of the original are 7, 8 and 10; 9 is the button for the defaults.
    static int switchItem(int i) { return i < Default - Switch ? Switch + i : Switch + i + 1; }

    void move(int level, int state)
    {
        settings().*g_levels[level].value =
            level == Shift ? float(state - HighestShift) : float(state) / (g_levels[level].positions - 1);
        DrawWindow(true);
    }

    static int stateOf(int level)
    {
        const float value = settings().*g_levels[level].value;
        if (level == Shift)
            return static_cast<int>(value) + HighestShift;
        return static_cast<int>(floor(value * (g_levels[level].positions - 1) + 0.5));
    }

    void refresh()
    {
        int i;
        for (i = 0; i < Switches; ++i)
            static_cast<iconWidget*>(GetWidget(switchItem(i)))->SetIconFrame(settings().*g_switches[i].value != 0);
        for (i = 0; i < Levels; ++i) {
            widget* bar = GetWidget(Level + i);
            widget* words = GetWidget(LevelWords + i);
            static_cast<slider*>(bar)->SetState(stateOf(i));
            if (i == Shift)
                continue;
            if (settings().barProgressive) {
                bar->status = (bar->status & ~widget::WIDGET_ACTIVE) | widget::WIDGET_DIMMED;
                words->status |= widget::WIDGET_DIMMED;
            } else {
                bar->status = (bar->status & ~widget::WIDGET_DIMMED) | widget::WIDGET_ACTIVE;
                words->status &= ~widget::WIDGET_DIMMED;
            }
        }
        static_cast<textWidget*>(GetWidget(KeyNamed))->SetText(keyName(settings().barKey).c_str());
        DrawWindow(true);
    }

    // Until a key comes nothing in the window answers.
    void wait(bool begin)
    {
        m_waiting = begin;
        for (int i = 0; i < Widgets.size(); ++i)
            if (begin)
                Widgets[i]->status &= ~widget::WIDGET_ACTIVE;
            else
                Widgets[i]->status |= widget::WIDGET_ACTIVE;
        GetWidget(Key)->set_visible(!begin);
        static_cast<textWidget*>(GetWidget(KeyWords))
            ->SetText(modText(begin ? "gem_plugin.combat_hints.text.press_any" : "gem_plugin.combat_hints.text.set_hotkey"));
    }

    void words(int x, int y, int w, int h, const char* text, font::TColor color, int id, unsigned justify)
    {
        append(new textWidget(x, y, w, h, text, "medfont.fnt", color, id, justify | font::VERT_CENTER_JUSTIFIED));
    }

public:
    HealthBarOptions() : FrameWindow(-1, -1, 450, 470), m_waiting(false)
    {
        const int player = gpGame->GetLocalPlayerGamePos();
        frame(player, false);
        append(new Carving(width, height));
        append(new bitmapBorder(349, 409, 66, 32, NO_WIDGET_ID, "Box66x32.pcx", widget::BITMAP_BORDER));
        append(new button(350, 410, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT, DIALOG_RETURN_OK, "iOkay32.def",
                          button::eButtonNormal, button::eButtonSelected, true, KEYCODE_ENTER));
        append(new iconWidget(30, 20, 100, 130, NO_WIDGET_ID, akCreatureTypeTraits[eCreatureDualHornedDemon].m_sprite_name,
                              0, cs_wait, false, 0, widget::ICON_WIDGET_CREATURE));
        m_preview = new HealthPreview(130, 150);
        append(m_preview);
        int i;
        for (i = 0; i < Switches; ++i) {
            const int top = 28 + 38 * i;
            CSprite* sprite = ResourceManager::GetSprite("sysopchk.def");
            const int w = sprite->GetWidth();
            const int h = sprite->GetHeight();
            ResourceManager::Dispose(sprite);
            append(new iconWidget(394, top, w, h, switchItem(i), "sysopchk.def", false));
            outline(393, top - 1, w + 2, h + 2, NO_WIDGET_ID, joinColor(g_light));
            words(170, top - 5, 218, 34, modText(g_switches[i].text), font::PRIMARY, SwitchWords + i,
                  font::LEFT_JUSTIFIED);
        }
        GetWidget(switchItem(Switches - 1))->set_help_text(
            NULL, modText("gem_plugin.combat_hints.text.progressive_hint"), true);
        button* change = new button(24, 176, 0, 0, Key, "iam009.def",
                                    button::eButtonNormal, button::eButtonSelected, false, KEYCODE_NONE);
        change->width = change->GetRealWidth();
        change->height = change->GetRealHeight();
        change->SetPlayerPaletteColors(player);
        append(change);
        words(66, 175, 218, 34, modText("gem_plugin.combat_hints.text.set_hotkey"), font::PRIMARY, KeyWords,
              font::LEFT_JUSTIFIED);
        words(300, 179, 126, 26, "", font::WHITE, KeyNamed, font::CENTER_JUSTIFIED);
        outline(299, 178, 128, 28, NO_WIDGET_ID, joinColor(g_light));
        words(24, 230, 402, 24, modText("gem_plugin.combat_hints.text.handlers"), font::HEADING, Heading,
              font::CENTER_JUSTIFIED);
        for (i = 0; i < Levels; ++i) {
            append(new LevelBar(*this, i));
            words(196, 261 + 34 * i, 230, 24, modText(g_levels[i].text), font::PRIMARY, LevelWords + i,
                  font::LEFT_JUSTIFIED);
        }
        append(new bitmapBorder(23, 409, BUTTON_BOX_WIDTH, BUTTON_BOX_HEIGHT, NO_WIDGET_ID, "Box64x30.pcx",
                                widget::BITMAP_BORDER));
        append(new button(24, 410, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT, Default, "wogbttn.def",
                          DefaultFrame, DefaultPressedFrame, false,
                          KEYCODE_D));
        GetWidget(Default)->set_help_text(modText("gem_plugin.combat_hints.text.default"), NULL, true);
        refresh();
    }

    virtual int handle_message(message& msg)
    {
        if (m_waiting) {
            if (msg.id == MESSAGE_KEY_DOWN) {
                wait(false);
                if (barKeyAllowed(msg.codeX))
                    settings().barKey = msg.codeX;
                else
                    NormalDialog(modText("gem_plugin.combat_hints.text.wrong_hotkey"), NORMAL_DIALOG_DEFAULT);
                refresh();
            }
        } else if (msg.id == MESSAGE_WIDGET && msg.codeX == widget::WIDGET_SELECT) {
            for (int i = 0; i < Switches; ++i)
                if (msg.codeY == switchItem(i)) {
                    settings().*g_switches[i].value = !(settings().*g_switches[i].value);
                    clickSound();
                    refresh();
                }
        } else if (msg.id == MESSAGE_WIDGET && msg.codeX == widget::WIDGET_RIGHT_SELECT) {
            const widget* item = GetWidget(msg.codeY);
            const char* help = item ? item->get_rclick_text() : NULL;
            if (help && *help)
                NormalDialog(help, NORMAL_DIALOG_POPUP);
        } else if (msg.id == MESSAGE_WIDGET && msg.codeX == widget::WIDGET_DESELECT) {
            if (msg.codeY == DIALOG_RETURN_OK)
                return finish(msg, msg.codeY);
            if (msg.codeY == Default) {
                resetHealthBar();
                refresh();
            } else if (msg.codeY == Key) {
                wait(true);
                DrawWindow(true);
            }
        }
        if (m_preview->advance())
            DrawWindow(true);
        return MESSAGE_DISPATCH_CONSUME;
    }

    void run() { show(); }
};

void healthBarOptions()
{
    const char* const pictures[] = { "iam009.def", "wogbttn.def", "sysopchk.def" };
    for (int i = 0; i < sizeof(pictures) / sizeof(pictures[0]); ++i)
        if (!havePicture("with the settings of the health bars", pictures[i], true))
            return;
    {
        HealthBarOptions window;
        window.run();
    }
    if (!saveSettings())
        report("Cannot save the settings of the health bars");
}

}
