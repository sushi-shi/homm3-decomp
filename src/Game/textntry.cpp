#include <string.h>

#include "textntry.h"
#include "Platform/Utf8.h"

#include "bitmap16.h"
#include "bitmap816.h"
#include "global.h"
#include "includes.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "resourcemanager.h"
#include "window.h"
#include "winmgr.h"

// When no background image is supplied, the first draw saves the pixels
// under the field. Later draws restore them before writing the new text.
class CTextEntrySave : public Bitmap16Bit {
private:
    bool m_saved;

public:
    CTextEntrySave(i32 w, i32 h) : Bitmap16Bit(w, h) { m_saved = false; }

    void Save(i32 x, i32 y)
    {
        m_saved = true;
        Grab(gpWindowManager->screenBitmap, x, y);
    }

    bool IsSaved() { return m_saved; }
};

textEntryWidget::textEntryWidget() : textWidget()
{
    cursorIndex = 0;
    bufferSize = 0;
    textBack = NULL;
    displayOffset = 0;
    style = TEXT_ENTRY_WIDGET;
    focus = false;
    autoDraw = false;
    textBack = NULL;
    saveBack = NULL;
}

textEntryWidget::textEntryWidget(
    i32 textEntryWidgetX, i32 textEntryWidgetY,
    i32 textEntryWidgetWidth, i32 textEntryWidgetHeight,
    i32 textStringSize, const char* textString, const char* textFontName,
    i32 color, u32 justification, const char* backgroundIconName,
    i32 textBackgroundFrame, i32 textEntryWidgetId, i32 textEntryWidgetStyle,
    i32 iReadType, i32 textInsetX, i32 textInsetY)
    : textWidget(textEntryWidgetX, textEntryWidgetY,
                 textEntryWidgetWidth, textEntryWidgetHeight,
                 textString, textFontName, static_cast<font::TColor>(color),
                 textEntryWidgetId, justification, 0, TEXT_ENTRY_WIDGET)
{
    cursorIndex = 0;
    autoDraw = false;
    textBack = NULL;
    saveBack = NULL;
    if (backgroundIconName)
        textBack = ResourceManager::GetBitmap816(backgroundIconName);
    displayOffset = 0;
    textLines = 1;
    bufferSize = static_cast<u16>(textStringSize);
    Justify = justification;
    focus = false;
    if (textString)
        Text = textString;
    if (iReadType == READ_TYPE_INSET) {
        attributes = 1;
        textX = static_cast<i16>(this->x + textInsetX);
        textY = static_cast<i16>(this->y + textInsetY);
        textWidth = static_cast<i16>(this->width - textInsetX * 2);
        textHeight = static_cast<i16>(this->height - textInsetY * 2);
    } else {
        attributes = 0;
        textX = this->x;
        textY = this->y;
        textWidth = this->width;
        textHeight = this->height;
    }
    cursorIndex = static_cast<u16>(Text.length());
}

textEntryWidget::~textEntryWidget()
{
    if (textBack)
        ResourceManager::Dispose(textBack);
    if (saveBack)
        delete saveBack;
}

void textEntryWidget::SetFocus(bool state)
{
    focus = state;
    if (autoDraw) {
        Draw();
        gpWindowManager->UpdateScreen(parentWindow->x + x, parentWindow->y + y,
            width, height);
    }
}

// Keypad digits arrive in the high byte after conversion. Reject braces
// in ordinary text because the font uses them to change colors.
char textEntryWidget::GetCharPressed(message& msg)
{
    char pressed = 0;

    if (msg.codeX >= 0x100) {
        i32 scanCode = (msg.codeX & 0xFF00) >> 8;
        switch (scanCode) {
            case KEYCODE_KP_0:  // numpad Ins
                pressed = '0';
                break;
            case KEYCODE_KP_1:  // numpad End
                pressed = '1';
                break;
            case KEYCODE_KP_2:  // numpad Down
                pressed = '2';
                break;
            case KEYCODE_KP_3:  // numpad PgDn
                pressed = '3';
                break;
            case KEYCODE_KP_4:  // numpad Left
                pressed = '4';
                break;
            case KEYCODE_KP_5:  // numpad center
                pressed = '5';
                break;
            case KEYCODE_KP_6:  // numpad Right
                pressed = '6';
                break;
            case KEYCODE_KP_7:  // numpad Home
                pressed = '7';
                break;
            case KEYCODE_KP_8:  // numpad Up
                pressed = '8';
                break;
            case KEYCODE_KP_9:  // numpad PgUp
                pressed = '9';
                break;
        }
    } else {
        pressed = static_cast<char>(msg.codeX & 0xFF);
        if (pressed == '{' || pressed == '}')
            pressed = 0;
    }
    return pressed;
}

// Edit a working copy, then update the text and visible range together.
// The parent receives a selection message for each accepted keystroke.
i32 textEntryWidget::OnKeyPress(message& msg)
{
    if (!focus)
        return 0;
    if (IgnoreKey(msg))
        return 0;

    cursorFlashOn = 1;
    i16 xLoc = parentWindow->x + x;
    i16 yLoc = parentWindow->y + y;
    std::string edited = Text;
    if (cursorIndex > edited.size())
        cursorIndex = static_cast<u16>(edited.size());

    switch (msg.codeX) {
        case KEYCODE_END:
            cursorIndex = static_cast<u16>(edited.size());
            break;
        case KEYCODE_HOME:
            cursorIndex = 0;
            break;
        case KEYCODE_DELETE:
            edited.erase(cursorIndex, utf8::length(edited.c_str() + cursorIndex));
            break;
        case KEYCODE_LEFT:
            cursorIndex -= utf8::lengthBefore(edited.c_str(), cursorIndex);
            break;
        case KEYCODE_RIGHT:
            cursorIndex += utf8::length(edited.c_str() + cursorIndex);
            break;
        default: {
            gpInputManager->AsciiConvert(msg);
            if (msg.codeX == KEYCODE_ASCII_DEL) {
                const i32 length = utf8::lengthBefore(edited.c_str(), cursorIndex);
                cursorIndex -= length;
                edited.erase(cursorIndex, length);
                break;
            }
            std::string pressed;
            if (msg.extra)
                utf8::append(pressed, static_cast<u32>(msg.extra));
            else if (char key = GetCharPressed(msg))
                pressed += key;
            // The original checks the line count before insertion.
            if (!pressed.empty() && edited.size() + pressed.size() < bufferSize
                    && (type == DISPLAY_TYPE_SCROLLED || Font->LineLength(Text.c_str(), textWidth) <= textLines)) {
                edited.insert(cursorIndex, pressed);
                cursorIndex += pressed.size();
            }
            break;
        }
    }

    SetupDisplayString(edited.c_str(), cursorIndex);
    if (autoDraw) {
        Draw();
        gpWindowManager->UpdateScreen(xLoc, yLoc, width, height);
    }
    gbTextEntryEscaped = 0;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = WIDGET_SELECT;
    msg.codeY = id;
    return MESSAGE_DISPATCH_FORWARD;
}

i32 textEntryWidget::Main(message& msg)
{
    i16 hitX;
    i16 hitY;
    if (is_asleep())
        return 0;

    bool disabled = false;
    if (status & WIDGET_DISABLED)
        disabled = true;

    switch (msg.id) {
        case MESSAGE_WIDGET:
            switch (msg.codeX) {
                case WIDGET_SET_TEXT_LEN:
                    if (msg.codeY == id) {
                        bufferSize = static_cast<u16>(msg.extra);
                        return MESSAGE_DISPATCH_CONSUME;
                    }
                    break;
                case WIDGET_SET_TEXT:
                    if (msg.codeY == id) {
                        SetText(reinterpret_cast<const char*>(msg.extra));
                        return MESSAGE_DISPATCH_CONSUME;
                    }
                    break;
                case WIDGET_GET_TEXT:
                    if (msg.codeY == id) {
                        msg.extra = reinterpret_cast<intptr_t>(Text.c_str());
                        return MESSAGE_DISPATCH_CONSUME;
                    }
                    break;
                case WIDGET_SET_FOCUS:
                    if (msg.codeY == id) {
                        if (!focus)
                            SetFocus(true);
                    } else if (focus) {
                        SetFocus(false);
                    }
                    return 0;
            }
            break;

        case MESSAGE_KEY_DOWN:
            if (disabled)
                return 0;
            if (!(status & WIDGET_DRAWN))
                break;
            if (status & WIDGET_DIMMED)
                break;
            return OnKeyPress(msg);

        case MESSAGE_LEFT_BUTTON_DOWN:
            if (disabled)
                return 0;
            // fall through
        case MESSAGE_RIGHT_BUTTON_DOWN:
            if (!(status & WIDGET_DRAWN))
                return 0;
            hitX = msg.codeX - parentWindow->x;
            hitY = msg.codeY - parentWindow->y;
            if (msg.id == MESSAGE_RIGHT_BUTTON_DOWN) {
                if (hitX >= x && hitY >= y && hitX < x + width
                    && hitY < y + height) {
                    msg.id = MESSAGE_WIDGET;
                    msg.codeX = WIDGET_RIGHT_SELECT;
                    msg.codeY = id;
                    msg.qualifier = MESSAGE_MODIFIER_RIGHT;
                    return MESSAGE_DISPATCH_FORWARD;
                }
                return 0;
            }
            if (hitX >= x && hitY >= y && hitX < x + width
                && hitY < y + height) {
                if (!focus) {
                    message setFocus;
                    if (parentWindow)
                        parentWindow->SetFocus(id);
                }
                msg.id = MESSAGE_WIDGET;
                msg.codeX = WIDGET_SELECT;
                msg.codeY = id;
                return MESSAGE_DISPATCH_FORWARD;
            }
            return 0;

        default:
            if (disabled)
                return 0;
            break;
    }
    return widget::Main(msg);
}

void textEntryWidget::Draw() const
{
    if (!(status & WIDGET_DRAWN))
        return;

    if (textBack) {
        textBack->Draw(0, 0, textWidth, textHeight,
            gpWindowManager->screenBitmap,
            parentWindow->x + x, parentWindow->y + y, false);
    } else if (saveBack) {
        if (!saveBack->IsSaved())
            SaveBackground();
        else
            saveBack->Draw(0, 0, textWidth, textHeight,
                gpWindowManager->screenBitmap,
                parentWindow->x + x, parentWindow->y + y, false);
    }

    if (type == DISPLAY_TYPE_SCROLLED) {
        std::string visible = Text.substr(displayOffset);
        while (!visible.empty() && Font->LineWidth(visible.c_str()) > textWidth)
            visible.resize(visible.size() - utf8::lengthBefore(visible.c_str(), visible.size()));
        Font->DrawBoundedString(visible.c_str(), gpWindowManager->screenBitmap,
            parentWindow->x + textX, parentWindow->y + textY,
            textWidth, textHeight, font::TColor(Color), Justify, focus ? cursorIndex - displayOffset : -1);
    } else if (focus) {
        Font->DrawBoundedString(Text.c_str(), gpWindowManager->screenBitmap,
            parentWindow->x + textX, parentWindow->y + textY,
            textWidth, textHeight,
            font::TColor((status & WIDGET_DIMMED) ? font::PRIMARY_DIM : Color),
            Justify, cursorIndex);
    } else {
        Font->DrawBoundedString(Text.c_str(), gpWindowManager->screenBitmap,
            parentWindow->x + textX, parentWindow->y + textY,
            textWidth, textHeight,
            font::TColor((status & WIDGET_DIMMED) ? font::PRIMARY_DIM : Color), Justify);
    }
}

// In scrolling mode, shift the left edge until the text through the
// character at the insertion point fits.
//
//            displayOffset    cursorIndex
//                  |           |
//    Text     abcde[fghijklmnopqrs]tuv
//                  <--- visible -->
void textEntryWidget::SetupDisplayString(const char* cCore, u16 inCursorIndex)
{
    if (GameTime::IsPast(glTimers[GLOBAL_ANIMATION_TIMER_SLOT])) {
        cursorFlashOn = static_cast<i8>(1 - cursorFlashOn);
        glTimers[GLOBAL_ANIMATION_TIMER_SLOT] = GameTime::Get() + 360;
    }

    Text = cCore;
    cursorIndex = inCursorIndex;
    if (displayOffset > cursorIndex)
        displayOffset = cursorIndex;
    if (type != DISPLAY_TYPE_SCROLLED)
        return;

    const size_t end = cursorIndex + utf8::length(Text.c_str() + cursorIndex);
    while (displayOffset < cursorIndex && Font->LineWidth(Text.substr(displayOffset, end - displayOffset).c_str()) > textWidth)
        displayOffset += utf8::length(Text.c_str() + displayOffset);
    // The original scrolls back by at most one character per key.
    if (displayOffset > 0) {
        const i32 previous = displayOffset - utf8::lengthBefore(Text.c_str(), displayOffset);
        if (Font->LineWidth(Text.c_str() + previous) <= textWidth)
            displayOffset = previous;
    }
}

void textEntryWidget::SetText(const char* new_text)
{
    textWidget::SetText(new_text);
    displayOffset = 0;
    cursorIndex = static_cast<u16>(Text.length());
}

bool textEntryWidget::IgnoreKey(message& msg)
{
    switch (msg.codeX) {
        case KEYCODE_ESCAPE:
        case KEYCODE_TAB:
        case KEYCODE_ENTER:
            return true;
    }
    return false;
}

void textEntryWidget::OnSetFocus()
{
    SetFocus(true);
}

void textEntryWidget::OnKillFocus()
{
    SetFocus(false);
}

void textEntryWidget::SaveBackground() const
{
    if (!saveBack)
        return;
    saveBack->Save(parentWindow->x + x, parentWindow->y + y);
}

void textEntryWidget::SetAutoDraw(bool b)
{
    autoDraw = b;
    if (autoDraw && !textBack && !saveBack)
        saveBack = new CTextEntrySave(textWidth, textHeight);
}
