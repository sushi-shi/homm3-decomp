#include "va.h"

#include "button.h"

#include "bitmap16.h"
#include "inputmgr.h"
#include "global.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "mousemgr.h"
#include "palette.h"
#include "resourcemanager.h"
#include "sacrifice_window.h"
#include "sample.h"
#include "soundmgr.h"
#include "window.h"
#include "wingraph.h"
#include "winmgr.h"
#include "winmm_thunks.h"

// The click sound and the saved mouse modifiers are shared by all buttons.
DATA(0x00694da4)
sample* button::click_sample = NULL;

DATA(0x00694da8)
static int g_leftRightSave = 0;

DC_ADDRESS(0x0570a4, 0x8c)
MAC_ADDRESS(0x062ab8, 0xb0)
DC_LOC(43, 9)
button::button()
    : widget(0, 0, 0, 0, 0, 0)
{
    buttonIcon = NULL;
    normalFrame = 0;
    selectedFrame = 0;
    disabled_frame = eButtonDisabled;
    m_highlightedFrame = eButtonHighlighted;
    endDialog = false;
}

VA_COMPGEN(0x00455ec0, 0x21, SCALAR_DELETING_DTOR, button)

// The Windows constructor omits Dreamcast's final focus argument.
VA(0x00455ef0, 0x1F7)
DC_ADDRESS(0x057130, 0xbc)
MAC_ADDRESS(0x062c6c, 0x12c)  // linkorder bracket; GetSprite/widget-ctor callees byte-proven
OD_ADDRESS(0x49f9d0, 0xea)
DC_LOC(69, 11)
button::button(int x, int y, int w, int h, int id, const char* image, int normal, int selected, bool end, int hotkey, int style)
    : widget(x, y, w, h, id, style)
{
    disabled_frame = eButtonDisabled;
    normalFrame = normal;
    selectedFrame = selected;
    m_highlightedFrame = eButtonHighlighted;
    endDialog = end;
    hotKeyCodes.push_back(hotkey);
    buttonIcon = ResourceManager::GetSprite(image);
}

VA(0x004560f0, 0x9A)
DC_ADDRESS(0x0571ec, 0x48)
MAC_ADDRESS(0x062d98, 0x9c)
OD_ADDRESS(0x49fb00, 0x7e)
DC_LOC(82, 3)
button::~button()
{
    ResourceManager::Dispose(buttonIcon);
}

DC_ADDRESS(0x057234, 0x32)
MAC_ADDRESS(0x062e34, 0x60)
DC_LOC(104, 8)
void button::SetPalette(const char* palette_name)
{
    TPalette16* newPalette = ResourceManager::GetPalette(palette_name);
    if (newPalette) {
        buttonIcon->SetPalette(newPalette->Palette);
        ResourceManager::Dispose(newPalette);
    }
}

DC_ADDRESS(0x057268, 0x66)
MAC_ADDRESS(0x062e94, 0xd4)
DC_LOC(115, 13)
void button::initialize(int x, int y, int w, int h, int id,
                        const char* image, int normal, int selected,
                        bool end, int hotkey, int style)
{
    widget::initialize(x, y, w, h, id, style);
    disabled_frame = eButtonDisabled;
    m_highlightedFrame = eButtonHighlighted;
    normalFrame = normal;
    selectedFrame = selected;
    endDialog = end;
    hotKeyCodes.push_back(hotkey);
    buttonIcon = ResourceManager::GetSprite(image);
}

// Right-click help is available on disabled buttons. A left click
// tracks the pointer until release, deselecting when it moves off
// the button and selecting again when it returns.
VA(0x00456190, 0x6CF)
DC_ADDRESS(0x0572d0, 0x460)
MAC_ADDRESS(0x062f68, 0x554)  // linkorder bracket; Select/widget-Main/manager callees byte-proven
OD_ADDRESS(0x49fcb0, 0x633)
DC_LOC(131, 229)
int button::Main(message& msg)
{
    short mouseX;
    short mouseY;
    if (style == WIDGET_STYLE_AUTO_REPEAT && (status & WIDGET_SELECTED)
        && GameTime::ElapsedSince(glTimers[GLOBAL_BUTTON_REPEAT_TIMER_SLOT]) > 0)
        return Deselect(msg);
    if (is_asleep())
        return 0;
    if (!(status & WIDGET_ACTIVE)) {
        if (msg.id == MESSAGE_WIDGET)
            return widget::Main(msg);
        return 0;
    }
    bool isDisabled = false;
    if (status & WIDGET_DISABLED)
        isDisabled = true;
    switch (msg.id) {
    case MESSAGE_WIDGET:
        if (msg.codeY == id) {
            switch (msg.codeX) {
            case widget::WIDGET_SET_PALETTE:
                SetPalette(reinterpret_cast<const char*>(msg.extra));
                return MESSAGE_DISPATCH_CONSUME;
            case widget::WIDGET_SET_ICON_NAME:
                if (buttonIcon)
                    ResourceManager::Dispose(buttonIcon);
                buttonIcon = ResourceManager::GetSprite(reinterpret_cast<const char*>(msg.extra));
                return MESSAGE_DISPATCH_CONSUME;
            case widget::WIDGET_SET_TEXT:
                SetText(reinterpret_cast<const char*>(msg.extra));
                return MESSAGE_DISPATCH_CONSUME;
            case widget::WIDGET_SET_PLAYER_PALETTE_COLORS:
                SetPlayerPaletteColors(msg.extra);
                return MESSAGE_DISPATCH_CONSUME;
            }
            break;
        }
        break;
    case MESSAGE_KEY_DOWN: {
        if (isDisabled)
            return 0;
        if (!(status & WIDGET_DRAWN))
            break;
        if (status & WIDGET_DIMMED)
            break;
        // Retail bug: a held key sends this message again and again, and
        // each one plays the click sound. A second hotkey also presses its
        // own button while the first one is still down.
        for (unsigned int key = 0; key < hotKeyCodes.size(); key++) {
            if (hotKeyCodes[key] == msg.codeX)
                return Select(msg);
        }
        return 0;
    }
    case MESSAGE_KEY_UP: {
        if (isDisabled)
            return 0;
        if (!(status & WIDGET_DRAWN))
            break;
        if (status & WIDGET_DIMMED)
            break;
        for (unsigned int key = 0; key < hotKeyCodes.size(); key++) {
            if (hotKeyCodes[key] == msg.codeX)
                return Deselect(msg);
        }
        return 0;
    }
    case MESSAGE_RIGHT_BUTTON_DOWN:
        if (!(status & WIDGET_DRAWN))
            break;
        mouseX = msg.codeX - parentWindow->x;
        mouseY = msg.codeY - parentWindow->y;
        if (mouseX >= x && mouseY >= y && mouseX < x + width
            && mouseY < y + height) {
            msg.id = MESSAGE_WIDGET;
            msg.codeX = widget::WIDGET_RIGHT_SELECT;
            msg.codeY = id;
            msg.qualifier = MESSAGE_MODIFIER_RIGHT;
            return MESSAGE_DISPATCH_FORWARD;
        }
        return 0;
    case MESSAGE_LEFT_BUTTON_DOWN:
        if (isDisabled)
            return 0;
        if (!(status & WIDGET_DRAWN))
            break;
        mouseX = msg.codeX - parentWindow->x;
        mouseY = msg.codeY - parentWindow->y;
        if (!(status & WIDGET_DIMMED) && mouseX >= x && mouseY >= y
            && mouseX < x + width && mouseY < y + height) {
            Select(msg);
            while (msg.id != MESSAGE_LEFT_BUTTON_UP
                   && msg.id != MESSAGE_RIGHT_BUTTON_UP) {
                gpMouseManager->Main(msg);
                if (msg.id == MESSAGE_MOUSE_MOVE) {
                    mouseX = msg.codeX - parentWindow->x;
                    mouseY = msg.codeY - parentWindow->y;
                    if (mouseX >= x && mouseY >= y && mouseX < x + width
                        && mouseY < y + height) {
                        if (!(status & WIDGET_SELECTED))
                            Select(msg);
                    } else if (status & WIDGET_SELECTED) {
                        Deselect(msg);
                    }
                }
                Process1WindowsMessage();
                PollSound();
                msg = gpInputManager->GetEvent();
            }
            if (status & WIDGET_SELECTED) {
                Deselect(msg);
                return MESSAGE_DISPATCH_FORWARD;
            }
            return MESSAGE_DISPATCH_CONSUME;
        }
        return 0;
    case MESSAGE_LEFT_BUTTON_UP:
        if (isDisabled)
            return 0;
        if (!(status & WIDGET_DRAWN))
            break;
        if (status & WIDGET_SELECTED)
            return Deselect(msg);
        break;
    default:
        if (isDisabled)
            return 0;
        break;
    }
    return widget::Main(msg);
}

// Always play a loaded click sample, then restore the sound setting.
// Remember which mouse button started the press until Deselect.
VA(0x00456860, 0xDA)
DC_ADDRESS(0x057730, 0x122)
MAC_ADDRESS(0x0634bc, 0x124)  // linkorder bracket; MemorySample/UpdateScreen callees byte-proven
OD_ADDRESS(0x4a04a0, 0x123)
DC_LOC(366, 29)
int button::Select(message& msg)
{
    status |= WIDGET_SELECTED;
    if (click_sample) {
        int saved = gpSoundManager->m_playSounds;
        gpSoundManager->m_playSounds = 1;
        click_sample->memSample.memVolume = BUTTON_CLICK_VOLUME;
        click_sample->memSample.memLooping = MILES_PLAY_ONCE;
        click_sample->memSample.memCindex = SOUND_CHANNEL_EFFECTS;
        gpSoundManager->MemorySample(click_sample);
        gpSoundManager->m_playSounds = saved;
    }
    Draw();
    gpWindowManager->UpdateScreen(parentWindow->x + x, parentWindow->y + y, width, height);
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SELECT;
    msg.codeY = id;
    glTimers[GLOBAL_BUTTON_REPEAT_TIMER_SLOT] =
        GameTime::Get() + BUTTON_REPEAT_DELAY_TICKS;
    g_leftRightSave = msg.qualifier & MESSAGE_MODIFIER_MASK;
    return MESSAGE_DISPATCH_FORWARD;
}

// Windows uses the parent window origin even on the combat screen.
//
// Chinese SoD 3.1 at 0x4a06ab and Complete compare endDialog to one.
// Testing the byte for any nonzero value changes the inlined test.
DC_ADDRESS(0x057854, 0xbc)
MAC_ADDRESS(0x0635e0, 0xd8)
DC_LOC(401, 23)
int button::Deselect(message& msg)
{
    if (!(status & WIDGET_SELECTED))
        return 0;
    status &= ~WIDGET_SELECTED;
    Draw();
    gpWindowManager->UpdateScreen(parentWindow->x + x, parentWindow->y + y, width, height);
    msg.id = MESSAGE_WIDGET;
    msg.codeY = id;
    if (endDialog == true)
        msg.codeX = widget::WIDGET_END_DIALOG;
    else
        msg.codeX = widget::WIDGET_DESELECT;
    msg.qualifier = g_leftRightSave;
    g_leftRightSave = 0;
    return MESSAGE_DISPATCH_FORWARD;
}

// Report the sprite dimensions. The mouse tests in Main use the widget box.
DC_ADDRESS(0x057910, 0x12)
MAC_ADDRESS(0x0636b8, 0xc)
DC_LOC(429, 2)
int button::GetRealWidth() const
{
    return buttonIcon->GetWidth();
}

DC_ADDRESS(0x057924, 0x12)
MAC_ADDRESS(0x0636c4, 0xc)
DC_LOC(435, 2)
int button::GetRealHeight() const
{
    return buttonIcon->GetHeight();
}

DC_ADDRESS(0x057938, 0x4)
MAC_ADDRESS(0x0636d0, 0x4)
DC_LOC(441, 2)  // DC stub
void button::zBufferDraw(unsigned short* zBuffer, int id) const
{
}

// A selected button suppresses its hover frame. Use frame zero if
// the sprite has no frame for the requested state.
VA(0x00456940, 0x99)
DC_ADDRESS(0x05793c, 0xe6)
MAC_ADDRESS(0x0636d4, 0x110)  // vtable-slot 4 of button (0x63bb54)
OD_ADDRESS(0x4a07a0, 0x110)
DC_LOC(446, 22)
void button::Draw() const
{
    if (!(status & WIDGET_DRAWN))
        return;
    int frame = normalFrame;
    int frameCount = buttonIcon->GetNumFrames();
    if ((status & WIDGET_HIGHLIGHTED) && !(status & WIDGET_SELECTED))
        frame = m_highlightedFrame;
    else if ((status & WIDGET_DIMMED) || (status & WIDGET_DISABLED))
        frame = disabled_frame;
    else if (status & WIDGET_SELECTED)
        frame = selectedFrame;
    if (frame >= frameCount)
        frame = 0;
    buttonIcon->DrawInterface(frame, 0, 0, buttonIcon->GetWidth(), buttonIcon->GetHeight(),
                              gpWindowManager->screenBitmap,
                              parentWindow->x + x, parentWindow->y + y,
                              false);
}

// Draw already selects the dimmed frame.
DC_ADDRESS(0x057a24, 0x4)
MAC_ADDRESS(0x0637e4, 0x4)
DC_LOC(471, 3)  // DC stub
void button::Dim() const
{
}

VA(0x004569e0, 0x2E)
DC_ADDRESS(0x057a28, 0x32)
MAC_ADDRESS(0x0637e8, 0x54)  // anchor-global
OD_ADDRESS(0x4a0920, 0x45)
DC_LOC(477, 6)
void button::SetPlayerPaletteColors(int whichPlayer)
{
    ::SetPlayerPaletteColors(buttonIcon->GetPalette(), whichPlayer);
    ::SetPlayerPaletteColors(buttonIcon->GetPalette24(), whichPlayer);
}

// The Windows button classes share this override of widget slot 12.
// Chinese SoD 3.1 calls the base implementation at 0x4a09a0.
VA(0x00456a10, 0x10)
MAC_ADDRESS(0x06383c, 0x20)  // anchor-vtable (slot 12 of 0x63bb54/0x63bb88/0x63bbbc), retail-only
void button::on_sleep(bool goToSleep)
{
    widget::on_sleep(goToSleep);
}

VA_COMPGEN(0x00456a20, 0x21, SCALAR_DELETING_DTOR, textButton)

DC_ADDRESS(0x057a5c, 0x58)
DC_LOC(487, 2)
textButton::textButton() : button()
{
}

VA(0x00456a50, 0x193)
DC_ADDRESS(0x057ab4, 0xa8)
MAC_ADDRESS(0x06385c, 0xd4)  // linkorder bracket; initialize/GetSprite/GetFont callees byte-proven
OD_ADDRESS(0x4a0a50, 0xb4)
DC_LOC(508, 9)
textButton::textButton(int x, int y, int w, int h, int id, const char* image, const char* text_, const char* font_name, int normal, int selected, bool end, int hotkey, int style, font::TColor new_color)
    : button()
{
    initialize(x, y, w, h, id, image, normal, selected, end, hotkey, style);
    Text = text_;
    Font = ResourceManager::GetFont(font_name);
    textColor = new_color;
}

VA(0x00456bf0, 0xAB)
DC_ADDRESS(0x057b5c, 0x3a)
MAC_ADDRESS(0x063930, 0x74)  // anchor-global
OD_ADDRESS(0x4a0b40, 0x60)
DC_LOC(519, 3)
textButton::~textButton()
{
    ResourceManager::Dispose(Font);
}

VA(0x00456ca0, 0x82)
DC_ADDRESS(0x057b98, 0xb4)
MAC_ADDRESS(0x0639a4, 0xf4)
OD_ADDRESS(0x4a0bc0, 0x13c)
DC_LOC(525, 15)
void textButton::Draw() const
{
    if (!(status & WIDGET_DRAWN))
        return;
    button::Draw();
    bool dimmed = (status & WIDGET_DIMMED) || (status & WIDGET_DISABLED);
    Font->DrawBoundedString(Text.c_str(), gpWindowManager->screenBitmap,
        (status & WIDGET_SELECTED) ? parentWindow->x + x + 1 : parentWindow->x + x,
        (status & WIDGET_SELECTED) ? parentWindow->y + y : parentWindow->y + y - 1,
        width, height,
        font::TColor(dimmed ? textColor + font::DIM_COLOR_OFFSET : textColor),
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
}

VA(0x00456d30, 0x46)
DC_ADDRESS(0x057c4c, 0x90)
MAC_ADDRESS(0x063a98, 0x6c)
OD_ADDRESS(0x4a0d50, 0x58)
DC_LOC(557, 3)
type_func_button::type_func_button(long _x, long _y, long _width,
                                   long _height, long _id,
                                   const char* _image,
                                   handler_type _handler,
                                   int _normal, int _selected)
    : button(_x, _y, _width, _height, _id, _image,
             _normal, _selected)
{
    m_handler = _handler;
}

DC_ADDRESS(0x057cdc, 0x6a)
DC_LOC(565, 3)
type_func_button::type_func_button(const type_icon_definition& def, int _id,
                                   handler_type _handler)
    : button(def.m_x, def.m_y, def.m_width, def.m_height, _id, def.m_image)
{
    m_handler = _handler;
}

VA_COMPGEN(0x00456d80, 0x21, SCALAR_DELETING_DTOR, type_func_button)

// Chinese SoD 3.1 at 0x4a0e10 calls the base destructor without
// reinstalling the derived vtable.
VA_COMPGEN(0x00456db0, 0x9A, IMPLICIT_DTOR, type_func_button)

VA(0x00456e50, 0x44)
DC_ADDRESS(0x057d48, 0x5c)
MAC_ADDRESS(0x063b04, 0x90)  // vtable-slot 2 of type_func_button (0x63bbbc)
OD_ADDRESS(0x4a0ec0, 0x81)
DC_LOC(574, 10)
int type_func_button::Main(message& msg)
{
    int result = button::Main(msg);
    if (result == MESSAGE_DISPATCH_CONSUME || !(status & WIDGET_ACTIVE) || is_asleep())
        return result;
    if (msg.id != MESSAGE_WIDGET || msg.codeY != id)
        return result;
    msg.window = parentWindow;
    return m_handler(msg);
}

