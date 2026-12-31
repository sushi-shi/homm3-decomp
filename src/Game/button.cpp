#include "button.h"
#include "era.h"
#include "era_buttons.h"
#include "era_sounds.h"
#include "era_wallpaper.h"

#include "hdoptions.h"
#include "text_compare.h"

#include "bitmap16.h"
#include "inputmgr.h"
#include "global.h"
#include "kb.h"
#include "kbwin.h"
#include "language.h"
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

// The click sound and the saved mouse modifiers are shared by all buttons.
sample* button::click_sample = NULL;

static i32 g_leftRightSave = 0;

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

// UI.SpaceAsEnter (HD edition): Space also presses the buttons that Enter
// presses, and a few OK buttons by their picture. The town screen's
// buttons take it only with UI.Town.SpaceAsEnter, which gives Space to
// them instead of the hero move.
static bool TakesSpaceAsEnter(i32 hotkey, const char* image)
{
    if (!gHDOptions.active || !gHDOptions.spaceAsEnter || !image)
        return false;
    static const char* const okImages[] = {
        "IOK6432.DEF", "iOKAY.def", "IOKAY32.DEF", "TPMAGE1.def", "MuBchck.def",
        "stbut_ok.def"
    };
    for (size_t i = 0; i < sizeof(okImages) / sizeof(okImages[0]); ++i) {
        if (compareIgnoringCase(image, okImages[i]) == 0)
            return true;
    }
    // Space places the next stack where these two end the placement.
    return hotkey == KEYCODE_ENTER && compareIgnoringCase(image, "icm012.def") != 0
        && compareIgnoringCase(image, "icm012q.def") != 0
        && (gHDOptions.townSpaceAsEnter || compareIgnoringCase(image, "tsbtns.def") != 0);
}

button::button(i32 x, i32 y, i32 w, i32 h, i32 id, const char* image, i32 normal, i32 selected, bool end, i32 hotkey, i32 style)
    : widget(x, y, w, h, id, style)
{
    disabled_frame = eButtonDisabled;
    normalFrame = normal;
    selectedFrame = selected;
    m_highlightedFrame = eButtonHighlighted;
    endDialog = end;
    hotKeyCodes.push_back(hotkey);
    buttonIcon = ResourceManager::GetSprite(image);
    // A language's button of another size lies elsewhere.
    i32 left, top, wide, high;
    if (language::PlaceOf(image, left, top, wide, high)) {
        this->x = left;
        this->y = top;
        width = wide;
        height = high;
    }
    if (TakesSpaceAsEnter(hotkey, image) || Era::spaceConfirms(id, hotkey, image))
        hotKeyCodes.push_back(KEYCODE_SPACE);
}

button::~button()
{
    Era::buttonGone(*this);
    ResourceManager::Dispose(buttonIcon);
}

void button::SetPalette(const char* palette_name)
{
    if (!buttonIcon)
        return;
    TPalette16* newPalette = ResourceManager::GetPalette(palette_name);
    if (newPalette) {
        buttonIcon->SetPalette(*newPalette);
        ResourceManager::Dispose(newPalette);
    }
}

void button::initialize(i32 x, i32 y, i32 w, i32 h, i32 id,
                        const char* image, i32 normal, i32 selected,
                        bool end, i32 hotkey, i32 style)
{
    widget::initialize(x, y, w, h, id, style);
    disabled_frame = eButtonDisabled;
    m_highlightedFrame = eButtonHighlighted;
    normalFrame = normal;
    selectedFrame = selected;
    endDialog = end;
    hotKeyCodes.push_back(hotkey);
    buttonIcon = ResourceManager::GetSprite(image);
    if (TakesSpaceAsEnter(hotkey, image))
        hotKeyCodes.push_back(KEYCODE_SPACE);
}

// Right-click help is available on disabled buttons. A left click
// tracks the pointer until release, deselecting when it moves off
// the button and selecting again when it returns.
i32 button::Main(message& msg)
{
    i16 mouseX;
    i16 mouseY;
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
                SetSprite(reinterpret_cast<const char*>(msg.extra));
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
        for (u32 key = 0; key < hotKeyCodes.size(); key++) {
            if (hotKeyCodes[key] == msg.codeX) {
                // "wog native dialogs.era" (0x4562C7): a held key presses once.
                if ((status & WIDGET_SELECTED) && (Era::plugins() || Era::installed()))
                    return MESSAGE_DISPATCH_FORWARD;
                return Select(msg);
            }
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
        for (u32 key = 0; key < hotKeyCodes.size(); key++) {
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
void button::PlayClickSound()
{
    if (click_sample) {
        i32 saved = gpSoundManager->m_playSounds;
        gpSoundManager->m_playSounds = 1;
        click_sample->memSample.memVolume = BUTTON_CLICK_VOLUME;
        click_sample->memSample.memLooping = MILES_PLAY_ONCE;
        click_sample->memSample.memCindex = SOUND_CHANNEL_EFFECTS;
        gpSoundManager->MemorySample(click_sample);
        gpSoundManager->m_playSounds = saved;
    }
}

// Remember which mouse button started the press until Deselect.
i32 button::Select(message& msg)
{
    status |= WIDGET_SELECTED;
    PlayClickSound();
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
i32 button::Deselect(message& msg)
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
// The picture of a button that a mod brings can be missing. Such a button
// draws nothing, only a caption, and keeps its keys.
i32 button::GetRealWidth() const
{
    return buttonIcon ? buttonIcon->GetWidth() : 0;
}

i32 button::GetRealHeight() const
{
    return buttonIcon ? buttonIcon->GetHeight() : 0;
}

void button::zBufferDraw(u16* zBuffer, i32 id) const
{
}

// A selected button suppresses its hover frame. Use frame zero if
// the sprite has no frame for the requested state.
i32 button::FrameNow() const
{
    i32 frame = normalFrame;
    i32 frameCount = buttonIcon ? buttonIcon->GetNumFrames() : 0;
    if ((status & WIDGET_HIGHLIGHTED) && !(status & WIDGET_SELECTED))
        frame = m_highlightedFrame;
    else if ((status & WIDGET_DIMMED) || (status & WIDGET_DISABLED))
        frame = disabled_frame;
    else if (status & WIDGET_SELECTED)
        frame = selectedFrame;
    if (frame >= frameCount)
        frame = 0;
    return frame;
}

void button::Draw() const
{
    Era::buttonDrawn(*this);
    if (!(status & WIDGET_DRAWN) || !buttonIcon)
        return;
    i32 frame = FrameNow();
    Era::restoreMenu(*this, buttonIcon->get_Name(), frame);
    buttonIcon->DrawInterface(frame, 0, 0, buttonIcon->GetWidth(), buttonIcon->GetHeight(),
                              gpWindowManager->screenBitmap,
                              parentWindow->x + x, parentWindow->y + y,
                              false);
}

// Draw already selects the dimmed frame.
void button::Dim() const
{
}

void button::SetPlayerPaletteColors(i32 whichPlayer)
{
    if (!buttonIcon)
        return;
    ::SetPlayerPaletteColors(buttonIcon->GetPalette16(), whichPlayer);
    ::SetPlayerPaletteColors(buttonIcon->GetPalette24(), whichPlayer);
    ::SetPlayerPaletteColors(buttonIcon->get_Name(), whichPlayer);
}

// The Windows button classes share this override of widget slot 12.
void button::on_sleep(bool goToSleep)
{
    widget::on_sleep(goToSleep);
}

textButton::textButton() : button(), m_arrowButtons(NULL)
{
}

textButton::textButton(i32 x, i32 y, i32 w, i32 h, i32 id, const char* image, const char* text_, const char* font_name, i32 normal, i32 selected, bool end, i32 hotkey, i32 style, font::TColor new_color, TArrowButtons* arrowButtons)
    : button(), m_arrowButtons(arrowButtons)
{
    initialize(x, y, w, h, id, image, normal, selected, end, hotkey, style);
    Text = text_;
    Font = ResourceManager::GetFont(font_name);
    textColor = new_color;
    if (arrowButtons)
        arrowButtons->add(this);
}

textButton::~textButton()
{
    Era::removeButton(*this);
    ResourceManager::Dispose(Font);
}

// Each label starts at the size that the ones before it need.
font& TArrowButtons::size(font& wanted) const
{
    font* size = &wanted;
    for (i32 i = 0; i < m_buttons.size(); ++i)
        size = &m_buttons[i]->sizeWithin(*size, m_arrow);
    return *size;
}

void textButton::Draw() const
{
    if (!(status & WIDGET_DRAWN))
        return;
    button::Draw();
    bool dimmed = (status & WIDGET_DIMMED) || (status & WIDGET_DISABLED);
    font& size = m_arrowButtons ? m_arrowButtons->size(*Font) : *Font;
    size.DrawBoundedString(Text.c_str(), gpWindowManager->screenBitmap,
        (status & WIDGET_SELECTED) ? parentWindow->x + x + 1 : parentWindow->x + x,
        (status & WIDGET_SELECTED) ? parentWindow->y + y : parentWindow->y + y - 1,
        width, height,
        font::TColor(dimmed ? textColor + font::DIM_COLOR_OFFSET : textColor),
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
}

type_func_button::type_func_button(i32 _x, i32 _y, i32 _width,
                                   i32 _height, i32 _id,
                                   const char* _image,
                                   handler_type _handler,
                                   i32 _normal, i32 _selected)
    : button(_x, _y, _width, _height, _id, _image,
             _normal, _selected)
{
    m_handler = _handler;
}

type_func_button::type_func_button(const type_icon_definition& def, i32 _id,
                                   handler_type _handler)
    : button(def.m_x, def.m_y, def.m_width, def.m_height, _id, def.m_image)
{
    m_handler = _handler;
}

i32 type_func_button::Main(message& msg)
{
    i32 result = button::Main(msg);
    if (result == MESSAGE_DISPATCH_CONSUME || !(status & WIDGET_ACTIVE) || is_asleep())
        return result;
    if (msg.id != MESSAGE_WIDGET || msg.codeY != id)
        return result;
    msg.window = parentWindow;
    return m_handler(msg);
}

void button::SetSprite(const char* image)
{
    if (buttonIcon)
        ResourceManager::Dispose(buttonIcon);
    buttonIcon = ResourceManager::GetSprite(image);
}

void button::FitToImage()
{
    if (buttonIcon) {
        width = static_cast<i16>(buttonIcon->GetWidth());
        height = static_cast<i16>(buttonIcon->GetHeight());
    }
}

void button::SetFrames(i32 normal, i32 selected)
{
    normalFrame = normal;
    selectedFrame = selected;
}
