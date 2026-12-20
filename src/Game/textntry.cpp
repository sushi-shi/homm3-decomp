#include "va.h"

#include <string.h>

#include "textntry.h"

#include "bitmap16.h"
#include "bitmap816.h"
#include "global.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "resourcemanager.h"
#include "window.h"
#include "winmgr.h"

// When no background image is supplied, the first draw saves the pixels
// under the field. Later draws restore them before writing the new text.
//
// Evidence: SetAutoDraw at 0x5bbac0 allocates 0x3c bytes. The flag after
// the Bitmap16Bit base is set by Save and tested by Draw.
class CTextEntrySave : public Bitmap16Bit {
private:
    bool m_saved;  // +0x38

public:
    DC_ADDRESS(0x16370c, 0x44)
    DC_LOC(38, 4)
    CTextEntrySave(int w, int h) : Bitmap16Bit(w, h) { m_saved = false; }

    DC_ADDRESS(0x163750, 0x2c)
    DC_LOC(44, 4)
    void Save(int x, int y)
    {
        m_saved = true;
        Grab(gpWindowManager->screenBitmap, x, y);
    }

    DC_ADDRESS(0x16377c, 0xa)
    DC_LOC(50, 2)
    bool IsSaved() { return m_saved; }
};

DC_ADDRESS(0x16298c, 0x5c)
DC_LOC(60, 12)
textEntryWidget::textEntryWidget() : textWidget()
{
    cursorIndex = 0;
    bufferSize = 0;
    textBack = NULL;
    displayOffset = 0;
    style = TEXT_ENTRY_WIDGET;
    focus = false;
    autoDraw = false;
    // DC lines 63 and 69 both initialize textBack; the intervening stores
    // set the editor's style/focus flags, and line 70 clears saveBack.
    textBack = NULL;
    saveBack = NULL;
}

VA(0x005ba920, 0x1B5)
DC_ADDRESS(0x1629e8, 0x10e)
MAC_ADDRESS(0x1af7b0, 0x174)
OD_ADDRESS(0x6c9500, 0x1af)
DC_LOC(92, 37)
textEntryWidget::textEntryWidget(
    int textEntryWidgetX, int textEntryWidgetY,
    int textEntryWidgetWidth, int textEntryWidgetHeight,
    int textStringSize, char* textString, char* textFontName,
    int color, unsigned justification, char* backgroundIconName,
    int textBackgroundFrame, int textEntryWidgetId, int textEntryWidgetStyle,
    int iReadType, int textInsetX, int textInsetY)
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
    bufferSize = static_cast<unsigned short>(textStringSize);
    Justify = justification;
    focus = false;
    if (textString)
        Text = textString;
    if (iReadType == READ_TYPE_INSET) {
        attributes = 1;
        textX = static_cast<short>(this->x + textInsetX);
        textY = static_cast<short>(this->y + textInsetY);
        textWidth = static_cast<short>(this->width - textInsetX * 2);
        textHeight = static_cast<short>(this->height - textInsetY * 2);
    } else {
        attributes = 0;
        textX = this->x;
        textY = this->y;
        textWidth = this->width;
        textHeight = this->height;
    }
    cursorIndex = static_cast<unsigned short>(Text.length());
}

VA_COMPGEN(0x005ba8f0, 0x21, SCALAR_DELETING_DTOR, textEntryWidget)

VA(0x005baae0, 0x62)
DC_ADDRESS(0x162af8, 0x58)
MAC_ADDRESS(0x1af924, 0xa0)
OD_ADDRESS(0x6c9720, 0x9f)
DC_LOC(158, 9)
textEntryWidget::~textEntryWidget()
{
    if (textBack)
        ResourceManager::Dispose(textBack);
    if (saveBack)
        delete saveBack;
}

// Evidence: the DC base method and both derived edits take bool.
VA(0x005bab50, 0x49)
DC_ADDRESS(0x162b50, 0x6c)
MAC_ADDRESS(0x1afa24, 0x7c)
OD_ADDRESS(0x6c97f0, 0x76)
DC_LOC(170, 9)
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
VA(0x005baba0, 0xA4)
DC_ADDRESS(0x162bbc, 0x6e)
MAC_ADDRESS(0x1afaa0, 0xa4)
OD_ADDRESS(0x6c9890, 0xea)
DC_LOC(181, 29)
char textEntryWidget::GetCharPressed(message& msg)
{
    char pressed = 0;

    if (msg.codeX >= 0x100) {
        int scanCode = (msg.codeX & 0xFF00) >> 8;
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
//
// Evidence: the methods from OnKeyPress through SetAutoDraw follow DC
// source order. The Windows vtable at 0x642d40 identifies the overrides.
VA(0x005bac50, 0x4FD)
DC_ADDRESS(0x162c2c, 0x2fe)
MAC_ADDRESS(0x1afb44, 0x38c)
OD_ADDRESS(0x6c99c0, 0x4c7)
DC_LOC(213, 119)
int textEntryWidget::OnKeyPress(message& msg)
{
    if (!focus)
        return 0;
    if (IgnoreKey(msg))
        return 0;

    cursorFlashOn = 1;
    short xLoc = parentWindow->x + x;
    short yLoc = parentWindow->y + y;
    char cTemp[600];
    char cCore[600];
    char cCoreSave[600];

    strcpy(cCore, Text.c_str());
    if (cursorIndex > strlen(cCore))
        cursorIndex = static_cast<unsigned short>(strlen(cCore));

    switch (msg.codeX) {
        case KEYCODE_END:
            cursorIndex = static_cast<unsigned short>(strlen(cCore));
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
                        //
                        // Chinese SoD subtracts the two extra lines returned
                        // by its font. English SoD and Complete use the count
                        // directly.
                        int lines = Font->LineLength(Text.c_str(), textWidth) - 2;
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

VA(0x005bb150, 0x2A6)
DC_ADDRESS(0x162f2c, 0x222)
MAC_ADDRESS(0x1afed0, 0x328)
OD_ADDRESS(0x6c9fc0, 0x3d5)
DC_LOC(335, 136)
int textEntryWidget::Main(message& msg)
{
    short hitX;
    short hitY;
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
                        bufferSize = static_cast<unsigned short>(msg.extra);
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
                        msg.extra = reinterpret_cast<int>(Text.c_str());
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
                // Evidence: DC records the unused message setFocus here.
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

VA(0x005bb400, 0x254)
DC_ADDRESS(0x163150, 0x288)
MAC_ADDRESS(0x1b01f8, 0x318)
OD_ADDRESS(0x6ca490, 0x3fa)
DC_LOC(477, 88)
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
        char cDisplay[600];
        strcpy(cDisplay, Text.substr(displayOffset).c_str());
        int len = strlen(cDisplay);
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
                textWidth, textHeight, font::TColor(Color), Justify, -1);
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
            font::TColor((status & WIDGET_DIMMED) ? font::PRIMARY_DIM : Color),
            Justify, -1);
    }
}

// In scrolling mode, shift the left edge until the text through the
// character at the insertion point fits.
//
//            displayOffset    cursorIndex
//                  |           |
//    Text     abcde[fghijklmnopqrs]tuv
//                  <--- visible -->
VA(0x005bb660, 0x2E7)
DC_ADDRESS(0x1633d8, 0x202)
MAC_ADDRESS(0x1b0510, 0x230)
OD_ADDRESS(0x6ca9b0, 0x340)
DC_LOC(568, 55)
void textEntryWidget::SetupDisplayString(char* cCore, unsigned short inCursorIndex)
{
    if (GameTime::IsPast(glTimers[GLOBAL_ANIMATION_TIMER_SLOT])) {
        cursorFlashOn = static_cast<signed char>(1 - cursorFlashOn);
        glTimers[GLOBAL_ANIMATION_TIMER_SLOT] = GameTime::Get() + 360;
    }

    if (inCursorIndex > 0)
        Text = std::string(cCore).substr(0, inCursorIndex);
    else
        Text.erase();

    if (strlen(cCore) > inCursorIndex)
        Text.append(cCore + inCursorIndex);

    if (type == DISPLAY_TYPE_SCROLLED) {
        int changed = 1;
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

VA(0x005bb950, 0xD0)
DC_ADDRESS(0x1635dc, 0x24)
MAC_ADDRESS(0x1b0740, 0x58)
OD_ADDRESS(0x6cadc0, 0x33)
DC_LOC(628, 5)
void textEntryWidget::SetText(const char* new_text)
{
    textWidget::SetText(new_text);
    cursorIndex = static_cast<unsigned short>(Text.length());
}

VA(0x005bba20, 0x22)
DC_ADDRESS(0x163600, 0x1e)
MAC_ADDRESS(0x1b0798, 0x38)
OD_ADDRESS(0x6cae00, 0x38)
DC_LOC(635, 10)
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

VA(0x005bba50, 0x8)
DC_ADDRESS(0x163620, 0x16)
MAC_ADDRESS(0x1b07d0, 0x30)
OD_ADDRESS(0x6cae50, 0x20)
DC_LOC(648, 3)
void textEntryWidget::OnSetFocus()
{
    SetFocus(true);
}

VA(0x005bba60, 0x8)
DC_ADDRESS(0x163638, 0x16)
MAC_ADDRESS(0x1b0800, 0x30)
OD_ADDRESS(0x6cae80, 0x20)
DC_LOC(653, 3)
void textEntryWidget::OnKillFocus()
{
    SetFocus(false);
}

VA(0x005bba70, 0x44)
DC_ADDRESS(0x163650, 0x2a)
MAC_ADDRESS(0x1b0830, 0x70)
OD_ADDRESS(0x6caeb0, 0x4f)
DC_LOC(658, 6)
void textEntryWidget::SaveBackground() const
{
    if (!saveBack)
        return;
    saveBack->Save(parentWindow->x + x, parentWindow->y + y);
}

VA(0x005bbac0, 0x82)
DC_ADDRESS(0x16367c, 0x90)
MAC_ADDRESS(0x1b08a0, 0x8c)
OD_ADDRESS(0x6caf70, 0xaf)
DC_LOC(666, 20)
void textEntryWidget::SetAutoDraw(bool b)
{
    autoDraw = b;
    if (autoDraw && !textBack && !saveBack)
        saveBack = new CTextEntrySave(textWidth, textHeight);
}
