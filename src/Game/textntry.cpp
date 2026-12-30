#include <string.h>

#include "textntry.h"

#include "bitmap16.h"
#include "bitmap816.h"
#include "button.h"
#include "global.h"
#include "hdoptions.h"
#include "hdtext.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "resourcemanager.h"
#include "screengeometry.h"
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
    char cTemp[600];
    char cCore[600];
    char cCoreSave[600];

    strcpy(cCore, Text.c_str());
    if (cursorIndex > strlen(cCore))
        cursorIndex = static_cast<u16>(strlen(cCore));

    switch (msg.codeX) {
        case KEYCODE_END:
            cursorIndex = static_cast<u16>(strlen(cCore));
            break;

        case KEYCODE_HOME:
            cursorIndex = 0;
            break;

        case KEYCODE_DELETE:
            if (cursorIndex < strlen(cCore)) {
                strcpy(cTemp, &cCore[cursorIndex + 1]);
                strcpy(&cCore[cursorIndex], cTemp);
            }
            break;

        case KEYCODE_LEFT:
            if (cursorIndex > 0) {
                cursorIndex--;
                if (cursorIndex < displayOffset)
                    displayOffset = cursorIndex;
            }
            break;

        case KEYCODE_RIGHT:
            if (cursorIndex < strlen(cCore))
                cursorIndex++;
            break;

        default:
            gpInputManager->AsciiConvert(msg);
            if (msg.codeX == KEYCODE_ASCII_DEL) {
                if (cursorIndex > 0) {
                    strcpy(cTemp, &cCore[cursorIndex]);
                    strcpy(&cCore[cursorIndex - 1], cTemp);
                    cursorIndex--;
                    if (cursorIndex < displayOffset)
                        displayOffset = cursorIndex;
                }
            } else if (strlen(cCore) + 1 < bufferSize && msg.codeX) {
                strcpy(cCoreSave, cCore);
                char pressed = GetCharPressed(msg);
                if (pressed) {
                    strcpy(cTemp, Text.c_str());
                    Text = cCore;
                    cTemp[cursorIndex] = pressed;
                    cTemp[cursorIndex + 1] = 0;
                    strcat(cTemp, &cCore[cursorIndex]);
                    strcpy(cCore, cTemp);
                    cursorIndex++;
                    if (type != DISPLAY_TYPE_SCROLLED) {
                        // Retail bug: this measures Text before the insertion.
                        // A character that overflows the box can get through.
                        i32 lines = Font->LineLength(Text.c_str(), textWidth);
                        if (lines > textLines) {
                            strcpy(cCore, cCoreSave);
                            cursorIndex--;
                        }
                    }
                }
            }
            break;
    }

    SetupDisplayString(cCore, cursorIndex);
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

// The HD edition's text boxes: editing keys, the clipboard, and a click
// that places the cursor (UI.Ext.TextEditBox).
static bool HasHDTextEditing()
{
    return gHDOptions.active && (kHDTextEditExtensions & HD_TEXT_EDITING);
}

// The start of the word before a position: back over spaces, then over
// the word.
static u32 WordBefore(const std::string& text, u32 position)
{
    while (position > 0 && text[position - 1] == ' ')
        --position;
    while (position > 0 && text[position - 1] != ' ')
        --position;
    return position;
}

// The start of the word after a position, or the end of the text.
static u32 WordAfter(const std::string& text, u32 position)
{
    const u32 length = static_cast<u32>(text.length());
    while (position < length && text[position] != ' ')
        ++position;
    while (position < length && text[position] == ' ')
        ++position;
    return position;
}

// The text on the clipboard up to its first line end, brace or other
// character the boxes give a meaning to; empty when there is none.
// Unicode text comes in the code page of the game's texts, or in 1251
// when only that has its characters.
static std::string ClipboardText()
{
    const i32 limit = 559;

    std::string text;
    const bool unicode = IsClipboardFormatAvailable(CF_UNICODETEXT) != FALSE;
    if (!unicode && !IsClipboardFormatAvailable(CF_TEXT))
        return text;
    if (!OpenClipboard(hwndApp))
        return text;
    const HANDLE data = GetClipboardData(unicode ? CF_UNICODETEXT : CF_TEXT);
    const void* contents = data ? GlobalLock(data) : NULL;
    if (contents) {
        i32 length = 0;
        if (unicode) {
            const WCHAR* wide = static_cast<const WCHAR*>(contents);
            while (length < limit && wide[length])
                ++length;
            text = HDTextFromUnicode(wide, length, CODE_PAGE_CYRILLIC);
        } else {
            const char* narrow = static_cast<const char*>(contents);
            while (length < limit && narrow[length])
                ++length;
            text.assign(narrow, length);
        }
        GlobalUnlock(data);
    }
    CloseClipboard();

    const std::string::size_type end = text.find_first_of(
        "\r\n{}\x16\x17\x18\x19\x1a\x1b\x1c\x1d\x1e\x1f");
    if (end != std::string::npos)
        text.erase(end);
    return text;
}

static void CopyToClipboard(const std::string& text)
{
    if (!OpenClipboard(hwndApp))
        return;
    const HGLOBAL data = GlobalAlloc(GMEM_MOVEABLE, text.length() + 1);
    void* contents = data ? GlobalLock(data) : NULL;
    if (contents) {
        memcpy(contents, text.c_str(), text.length() + 1);
        GlobalUnlock(data);
        EmptyClipboard();
        // The clipboard owns the memory from here on.
        if (SetClipboardData(CF_TEXT, data))
            button::PlayClickSound();
        else
            GlobalFree(data);
    } else if (data) {
        GlobalFree(data);
    }
    CloseClipboard();
}

// A text that grows past the box's size loses its end.
i32 textEntryWidget::Paste(message& msg)
{
    std::string pasted;
    const std::string clipboard = ClipboardText();
    for (std::string::size_type i = 0; i < clipboard.length(); ++i) {
        if (!RefusesCharacter(clipboard[i]))
            pasted += clipboard[i];
    }
    if (pasted.empty() || bufferSize == 0)
        return MESSAGE_DISPATCH_CONSUME;

    const u32 limit = bufferSize - 1;
    u32 position = cursorIndex;
    if (position > Text.length())
        position = static_cast<u32>(Text.length());
    Text.insert(position, pasted);
    if (Text.length() > limit)
        Text.erase(limit);
    position += static_cast<u32>(pasted.length());
    if (position > limit)
        position = limit;
    button::PlayClickSound();
    return MoveCursor(msg, position);
}

bool textEntryWidget::OnEditingKey(message& msg, i32& result)
{
    // The right Alt key counts as Ctrl and Alt and types characters.
    const bool control = (msg.qualifier & MESSAGE_MODIFIER_CONTROL)
        && !(msg.qualifier & MESSAGE_MODIFIER_ALT);
    const bool shift = (msg.qualifier & MESSAGE_MODIFIER_SHIFT) != 0;
    u32 position = cursorIndex;
    if (position > Text.length())
        position = static_cast<u32>(Text.length());

    if ((control && msg.codeX == KEYCODE_V)
        || (shift && msg.codeX == KEYCODE_INSERT)) {
        result = Paste(msg);
        return true;
    }
    if (!control)
        return false;
    switch (msg.codeX) {
    case KEYCODE_C:
    case KEYCODE_INSERT:
        CopyToClipboard(Text);
        result = MESSAGE_DISPATCH_CONSUME;
        return true;
    case KEYCODE_BACKSPACE: {
        const u32 start = WordBefore(Text, position);
        Text.erase(start, position - start);
        result = MoveCursor(msg, start);
        return true;
    }
    case KEYCODE_LEFT:
        result = MoveCursor(msg, WordBefore(Text, position));
        return true;
    case KEYCODE_RIGHT:
        result = MoveCursor(msg, WordAfter(Text, position));
        return true;
    }
    return false;
}

i32 textEntryWidget::MoveCursor(message& msg, u32 position)
{
    heroWindow* const window = msg.window;
    msg = message();
    msg.id = MESSAGE_KEY_DOWN;
    msg.window = window;
    if (position == 0) {
        cursorIndex = 0;
        msg.codeX = KEYCODE_LEFT;
    } else {
        cursorIndex = static_cast<u16>(position - 1);
        msg.codeX = KEYCODE_RIGHT;
    }
    return OnKeyPress(msg);
}

u32 textEntryWidget::PositionAt(i32 windowX) const
{
    const u32 first = type == DISPLAY_TYPE_SCROLLED ? displayOffset : 0;
    const std::string shown = first < Text.length() ? Text.substr(first) : std::string();
    i32 left = textX;
    if (Justify & font::CENTER_JUSTIFIED)
        left += (textWidth - Font->LineWidth(shown.c_str())) / 2;
    else if (Justify & font::RIGHT_JUSTIFIED)
        left += textWidth - Font->LineWidth(shown.c_str());
    for (u32 i = 0; i < shown.length(); ++i) {
        if (windowX < left + Font->LineWidth(shown.substr(0, i + 1).c_str()))
            return first + i;
    }
    return static_cast<u32>(Text.length());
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
            if (focus && HasHDTextEditing()) {
                i32 result = 0;
                if (OnEditingKey(msg, result))
                    return result;
            }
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
                if (focus && HasHDTextEditing() && !(status & WIDGET_DIMMED))
                    return MoveCursor(msg, PositionAt(hitX));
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
        // On a larger screen a field wider than its picture, as the chat
        // line, repeats the picture. The original draws it once.
        const i32 backWidth = textBack->GetWidth();
        const i32 backEnd = gScreen.highResolutionLayout
            ? static_cast<i32>(textWidth) : min(backWidth, static_cast<i32>(textWidth));
        for (i32 left = 0; left < backEnd && backWidth > 0;
             left += backWidth)
            textBack->Draw(0, 0, min(backWidth, textWidth - left), textHeight,
                gpWindowManager->screenBitmap,
                parentWindow->x + x + left, parentWindow->y + y, false);
    } else if (saveBack) {
        if (!saveBack->IsSaved())
            SaveBackground();
        else
            saveBack->Draw(0, 0, textWidth, textHeight,
                gpWindowManager->screenBitmap,
                parentWindow->x + x, parentWindow->y + y, false);
    }

    if (type == DISPLAY_TYPE_SCROLLED) {
        char cDisplay[600];
        strcpy(cDisplay, Text.substr(displayOffset).c_str());
        i32 len = strlen(cDisplay);
        while (Font->LineWidth(cDisplay) > textWidth)
            cDisplay[--len] = 0;
        // Retail bug: the caret still uses its index in the full string,
        // even though the displayed substring starts at displayOffset.
        if (focus)
            Font->DrawBoundedString(cDisplay, gpWindowManager->screenBitmap,
                parentWindow->x + textX, parentWindow->y + textY,
                textWidth, textHeight, font::TColor(Color), Justify, cursorIndex);
        else
            Font->DrawBoundedString(cDisplay, gpWindowManager->screenBitmap,
                parentWindow->x + textX, parentWindow->y + textY,
                textWidth, textHeight, font::TColor(Color), Justify);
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

    if (inCursorIndex > 0)
        Text = std::string(cCore).substr(0, inCursorIndex);
    else
        Text.erase();

    if (strlen(cCore) > inCursorIndex)
        Text.append(cCore + inCursorIndex);

    if (type == DISPLAY_TYPE_SCROLLED) {
        i32 changed = 1;
        char cDisplay[300];
        while (changed) {
            changed = 0;
            strcpy(cDisplay, Text.substr(displayOffset).c_str());
            if (Font->LineWidth(cDisplay) > textWidth) {
                cDisplay[inCursorIndex - displayOffset + 1] = 0;
                if (Font->LineWidth(cDisplay) > textWidth) {
                    displayOffset++;
                    changed = 1;
                }
            }
        }
        if (displayOffset > 0) {
            changed = 1;
            // Retail bug: the flag is cleared at the top of every pass, so
            // the scroll back by one character runs at most once.
            while (changed) {
                changed = 0;
                strcpy(cDisplay, Text.substr(displayOffset - 1).c_str());
                if (Font->LineWidth(cDisplay) <= textWidth)
                    displayOffset--;
                else
                    changed = 0;
                if (displayOffset == 0)
                    changed = 0;
            }
        }
    }
}

void textEntryWidget::SetText(const char* new_text)
{
    textWidget::SetText(new_text);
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
