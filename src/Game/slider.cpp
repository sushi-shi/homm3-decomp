#include "va.h"

#include "slider.h"

#include "bitmap816.h"
#include "csprite.h"
#include "inputmgr.h"
#include "global.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "mousemgr.h"
#include "resourcemanager.h"
#include "soundmgr.h"
#include "window.h"
#include "winmgr.h"

// Save the mouse modifiers on press and restore them on release.
DATA(0x0069fdd4)
static int iLeftRightSave;

VA_COMPGEN(0x00596020, 0x21, SCALAR_DELETING_DTOR, slider)

DC_ADDRESS(0x1499f0, 0x58)
DC_LOC(35, 10)
slider::slider() : widget(0, 0, 0, 0, 0, 0)
{
    numStates = 0;
    sliderSprite = NULL;
    sliderFunction = NULL;
    pageSize = 0;
    scrolling = false;
    lastFocus = -1;
}

// The two buttons and the knob each take one sprite width (or height).
// knobPos measures the leading edge. Its travel excludes all three.
//
//     knob_start             last knob position
//          |                         |
//   [  <  ][knob ]-------------------[     ][  >  ]
//          |<------ knobRange ------>|
VA(0x00596050, 0x7D)
DC_ADDRESS(0x149a48, 0xa0)
MAC_ADDRESS(0x1892ac, 0xb4)
OD_ADDRESS(0x68ce20, 0xe6)
DC_LOC(50, 22)
void slider::initialize(const char* resource_name)
{
    if (width > height) {
        length = width;
        sliderSprite = ResourceManager::GetSprite(resource_name);
        sliderBitmap = ResourceManager::GetBitmap816(
            DATA_COMPGEN(0x00683980, sliderHorizontalBitmap, "slider.pcx"));
        knob_start = sliderSprite->GetWidth();
    } else {
        length = height;
        sliderSprite = ResourceManager::GetSprite(resource_name);
        sliderBitmap = ResourceManager::GetBitmap816(
            DATA_COMPGEN(0x00683974, sliderVerticalBitmap, "sliderV.pcx"));
        knob_start = sliderSprite->GetHeight();
    }

    knobPos = knob_start;
    knobRange = length - knob_start * 3;
    oldState = 0;
    currentState = 0;
}

VA(0x005960D0, 0xA8)
DC_ADDRESS(0x149ae8, 0xbc)
MAC_ADDRESS(0x189360, 0xc8)
OD_ADDRESS(0x68cf40, 0xe3)
DC_LOC(96, 26)
slider::slider(int x, int y, int w, int h, int id, int num,
               TSliderFunction func, EGraphics graphics, int page,
               bool hotKey)
    : widget(x, y, w, h, id, 1)
{
    pageSize = page;
    if (w > h) {
        if (graphics == BROWN)
            initialize(DATA_COMPGEN(0x006839A8, sliderBrownHorizontalSprite,
                                    "iGPCrDiv.def"));
        else
            initialize(DATA_COMPGEN(0x00660E1C, sliderBlueHorizontalSprite,
                                    "SlideBuH.def"));
    } else {
        if (graphics == BROWN)
            initialize(DATA_COMPGEN(0x0068399C, sliderBrownVerticalSprite,
                                    "OvButn2.def"));
        else
            initialize(DATA_COMPGEN(0x0068398C, sliderBlueVerticalSprite,
                                    "SlideBuV.def"));
    }
    sliderFunction = func;
    numStates = num;
    hotKeys = hotKey;
}

VA(0x00596180, 0x59)
DC_ADDRESS(0x149ba4, 0x46)
MAC_ADDRESS(0x189428, 0x88)
OD_ADDRESS(0x68d060, 0x6f)
DC_LOC(124, 4)
slider::~slider()
{
    ResourceManager::Dispose(sliderBitmap);
    ResourceManager::Dispose(sliderSprite);
}

VA(0x005961E0, 0x4C)
DC_ADDRESS(0x149bec, 0xa4)
MAC_ADDRESS(0x1894b0, 0x68)
OD_ADDRESS(0x68d0f0, 0x8c)
DC_LOC(143, 14)
void slider::SetState(int state)
{
    if (state < 0)
        state = 0;
    else if (state >= numStates)
        state = numStates - 1;

    oldState = currentState;
    currentState = state;
    if (numStates <= 1)
        knobPos = knob_start;
    else
        knobPos = knobRange * currentState / (numStates - 1) + knob_start;
}

// The scenario text slider overrides this change notification.
void slider::on_state_change()
{
}

VA(0x00596230, 0x2A2)
DC_ADDRESS(0x149c90, 0x272)
MAC_ADDRESS(0x18951c, 0x3e8)
OD_ADDRESS(0x68d1c0, 0x3ee)
DC_LOC(159, 83)
void slider::KeyAccel(int x1, int x2, int x3, int x4, int key)
{
    status |= WIDGET_SELECTED;
    sliderSprite->DrawInterface(
        x1, 0, 0, sliderSprite->GetWidth(), sliderSprite->GetHeight(),
        gpWindowManager->screenBitmap,
        parentWindow->x + x, parentWindow->y + y,
        false);
    sliderSprite->DrawInterface(
        x2, 0, 0, sliderSprite->GetWidth(), sliderSprite->GetHeight(),
        gpWindowManager->screenBitmap,
        parentWindow->x + x,
        parentWindow->y + y + length - knob_start,
        false);
    sliderBitmap->Draw(
        x3, 0, width, length - knob_start * 2,
        gpWindowManager->screenBitmap,
        parentWindow->x + x, parentWindow->y + y + knob_start, false);
    sliderSprite->DrawInterface(
        x4, 0, 0, sliderSprite->GetWidth(), sliderSprite->GetHeight(),
        gpWindowManager->screenBitmap,
        parentWindow->x + x, parentWindow->y + y + knobPos,
        false);
    gpWindowManager->UpdateScreen(
        parentWindow->x + x, parentWindow->y + y, width, height);
    glTimers[GLOBAL_BUTTON_REPEAT_TIMER_SLOT] =
        GameTime::Get() + BUTTON_REPEAT_DELAY_TICKS;

    if (oldState != currentState) {
        oldState = currentState;
        on_state_change();
        if (sliderFunction)
            sliderFunction(currentState, parentWindow);
    }

    switch (key) {
    case KEYCODE_PAGE_UP:
        SetState(currentState - pageSize);
        break;
    case KEYCODE_PAGE_DOWN:
        SetState(currentState + pageSize);
        break;
    case KEYCODE_UP:
        --currentState;
        knobPos = knobRange * currentState / (numStates - 1) + knob_start;
        break;
    case KEYCODE_DOWN:
        ++currentState;
        knobPos = knobRange * currentState / (numStates - 1) + knob_start;
        break;
    }

    status &= ~WIDGET_SELECTED;
    Draw();
    while (GameTime::ElapsedSince(glTimers[GLOBAL_BUTTON_REPEAT_TIMER_SLOT]) <= 0) {
        PollSound();
        Process1WindowsMessage();
    }
    gpWindowManager->UpdateScreen(
        parentWindow->x + x, parentWindow->y + y, width, height);

    if (oldState != currentState) {
        oldState = currentState;
        on_state_change();
        if (sliderFunction)
            sliderFunction(currentState, parentWindow);
    }
}

// Dragging tolerates movement just outside the track, up to 39 pixels
// perpendicular to the scrolling direction.
//
// Evidence: SoD 3.1 repeats the active check for keys and uses a forward
// goto on button release at 0x68dd9b via 0x68ddab.
VA(0x005964E0, 0x4A0)
DC_ADDRESS(0x149f04, 0x47a)
MAC_ADDRESS(0x189904, 0x620)
DC_LOC(244, 228)
int slider::Main(message& msg)
{
    const int dragMargin = 40;
    if (style == WIDGET_STYLE_AUTO_REPEAT && (status & WIDGET_SELECTED)
        && GameTime::ElapsedSince(glTimers[GLOBAL_BUTTON_REPEAT_TIMER_SLOT]) > 0)
        return Deselect(msg);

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
        switch (msg.codeX) {
        case WIDGET_SET_SLIDER_RESOLUTION:
            if (msg.codeY == id) {
                SetResolution(msg.extra);
                return MESSAGE_DISPATCH_CONSUME;
            }
            break;
        case WIDGET_SET_SLIDER_STATE:
            if (msg.codeY == id) {
                SetState(msg.extra);
                return MESSAGE_DISPATCH_CONSUME;
            }
        }
        break;

    case MESSAGE_KEY_UP:
        if (isDisabled)
            return 0;
        if (!(status & WIDGET_ACTIVE))
            break;
        if (!(status & WIDGET_DRAWN))
            break;
        if (status & WIDGET_DIMMED)
            break;
        if (hotKeys) {
            switch (msg.codeX) {
            case KEYCODE_PAGE_UP:
                KeyAccel(SLIDER_DECREASE_PRESSED, SLIDER_INCREASE_FRAME,
                         0, SLIDER_KNOB_FRAME, KEYCODE_PAGE_UP);
                break;
            case KEYCODE_PAGE_DOWN:
                KeyAccel(SLIDER_DECREASE_FRAME, SLIDER_INCREASE_PRESSED,
                         0, SLIDER_KNOB_FRAME, KEYCODE_PAGE_DOWN);
                break;
            case KEYCODE_LEFT:
            case KEYCODE_UP:
                if (currentState > 0)
                    KeyAccel(SLIDER_DECREASE_PRESSED, SLIDER_INCREASE_FRAME,
                             0, SLIDER_KNOB_FRAME, KEYCODE_UP);
                break;
            case KEYCODE_RIGHT:
            case KEYCODE_DOWN:
                if (currentState < numStates - 1)
                    KeyAccel(SLIDER_DECREASE_FRAME, SLIDER_INCREASE_PRESSED,
                             0, SLIDER_KNOB_FRAME, KEYCODE_DOWN);
                break;
            }
        }
        return 0;

    case MESSAGE_RIGHT_BUTTON_DOWN:
        if (!(status & WIDGET_DRAWN))
            break;
        clickX = msg.codeX - parentWindow->x;
        clickY = msg.codeY - parentWindow->y;
        if (clickX >= x && clickY >= y && clickX < x + width
            && clickY < y + height) {
            msg.id = MESSAGE_WIDGET;
            msg.codeX = WIDGET_RIGHT_SELECT;
            msg.codeY = id;
            msg.qualifier = MESSAGE_MODIFIER_RIGHT;
            return MESSAGE_DISPATCH_FORWARD;
        }
        return 0;

    case MESSAGE_LEFT_BUTTON_DOWN:
        if (!(status & WIDGET_DRAWN))
            break;
        if (isDisabled)
            return 0;
        clickX = msg.codeX - parentWindow->x;
        clickY = msg.codeY - parentWindow->y;
        if (!(status & WIDGET_DIMMED) && clickX >= x && clickY >= y
            && clickX < x + width && clickY < y + height) {
            Select(msg, false);
            while (msg.id != MESSAGE_LEFT_BUTTON_UP
                   && msg.id != MESSAGE_RIGHT_BUTTON_UP) {
                PollSound();
                gpMouseManager->Main(msg);
                if (msg.id == MESSAGE_MOUSE_MOVE) {
                    clickX = msg.codeX - parentWindow->x;
                    clickY = msg.codeY - parentWindow->y;
                    if (width > height) {
                        if (y - clickY < dragMargin && y - clickY > 0)
                            clickY = y;
                        if (clickY - (y + height) < dragMargin
                            && clickY - (y + height) > 0)
                            clickY = y;
                        if (clickX >= x + knob_start
                            && clickX < x + width - knob_start
                            && clickY >= y && clickY < y + height)
                            Select(msg, true);
                    } else {
                        if (x - clickX < dragMargin && x - clickX > 0)
                            clickX = x;
                        if (clickX - (x + width) < dragMargin
                            && clickX - (x + width) > 0)
                            clickX = x;
                        if (clickX >= x && clickY >= y + knob_start
                            && clickX < x + width
                            && clickY < y + height - knob_start)
                            Select(msg, true);
                    }
                }
                Process1WindowsMessage();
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
        goto passOn;
    }

passOn:
    return widget::Main(msg);
}

VA(0x00596980, 0x167)
DC_ADDRESS(0x14a380, 0x188)
MAC_ADDRESS(0x189f24, 0x264)
OD_ADDRESS(0x68dfb0, 0x291)
DC_LOC(477, 64)
int slider::Select(message& msg, bool dragging)
{
    status |= WIDGET_SELECTED;

    if (width > height) {
        int click = clickX - x;
        if (click >= knob_start && click < length - knob_start) {
            if (pageSize > 0 && !dragging) {
                // Horizontal paging assumes a standard frame. Vertical
                // paging uses the height read from the sprite.
                if (click < knobPos)
                    SetState(currentState - pageSize);
                else if (click < knobPos + SLIDER_FRAME_SIZE)
                    SetKnob(clickX);
                else
                    SetState(currentState + pageSize);
            } else {
                SetKnob(clickX);
            }
        }
    } else {
        int click = clickY - y;
        if (click >= knob_start && click < length - knob_start) {
            if (pageSize > 0 && !dragging) {
                if (click < knobPos)
                    SetState(currentState - pageSize);
                else if (click < knobPos + knob_start)
                    SetKnob(clickY);
                else
                    SetState(currentState + pageSize);
            } else {
                SetKnob(clickY);
            }
        }
    }

    Draw();
    gpWindowManager->UpdateScreen(
        parentWindow->x + x, parentWindow->y + y, width, height);
    msg.id = MESSAGE_WIDGET;
    msg.codeX = WIDGET_SELECT;
    msg.codeY = id;
    glTimers[GLOBAL_BUTTON_REPEAT_TIMER_SLOT] =
        GameTime::Get() + BUTTON_REPEAT_DELAY_TICKS;
    iLeftRightSave = msg.qualifier & MESSAGE_MODIFIER_MASK;

    if (oldState != currentState) {
        oldState = currentState;
        on_state_change();
        if (sliderFunction)
            sliderFunction(currentState, parentWindow);
    }
    return MESSAGE_DISPATCH_FORWARD;
}

VA(0x00596AF0, 0x143)
DC_ADDRESS(0x14a508, 0x174)
MAC_ADDRESS(0x18a188, 0x260)
OD_ADDRESS(0x68e2f0, 0x29d)
DC_LOC(545, 54)
int slider::Deselect(message& msg)
{
    if (!(status & WIDGET_SELECTED))
        return 0;
    status &= ~WIDGET_SELECTED;

    if (width > height) {
        if (clickX - x < knob_start && currentState > 0) {
            --currentState;
            knobPos = knobRange * currentState / (numStates - 1)
                + knob_start;
        } else if (clickX - x > length - knob_start
            && currentState < numStates - 1) {
            ++currentState;
            knobPos = knobRange * currentState / (numStates - 1)
                + knob_start;
        }
    } else {
        if (clickY - y < knob_start && currentState > 0) {
            --currentState;
            knobPos = knobRange * currentState / (numStates - 1)
                + knob_start;
        } else if (clickY - y > length - knob_start
            && currentState < numStates - 1) {
            ++currentState;
            knobPos = knobRange * currentState / (numStates - 1)
                + knob_start;
        }
    }

    Draw();
    gpWindowManager->UpdateScreen(
        parentWindow->x + x, parentWindow->y + y, width, height);
    msg.id = MESSAGE_WIDGET;
    msg.codeY = id;
    msg.codeX = WIDGET_DESELECT;
    msg.qualifier = iLeftRightSave;
    iLeftRightSave = 0;

    if (oldState != currentState) {
        oldState = currentState;
        on_state_change();
        if (sliderFunction)
            sliderFunction(currentState, parentWindow);
    }
    return MESSAGE_DISPATCH_FORWARD;
}

DC_ADDRESS(0x14a67c, 0x16)
MAC_ADDRESS(0x18a3e8, 0xc)
DC_LOC(602, 2)
int slider::GetRealWidth() const { return sliderSprite->GetWidth(); }

DC_ADDRESS(0x14a694, 0x16)
MAC_ADDRESS(0x18a3f4, 0xc)
DC_LOC(606, 2)
int slider::GetRealHeight() const { return sliderSprite->GetHeight(); }

DC_ADDRESS(0x14a6ac, 0x4)
MAC_ADDRESS(0x18a400, 0x4)
DC_LOC(610, 2)  // DC stub
void slider::zBufferDraw(unsigned short* zBuffer, int id) const
{
}

VA(0x00596C40, 0x3D5)
DC_ADDRESS(0x14a6b0, 0x3f0)
MAC_ADDRESS(0x18a404, 0x5e0)
OD_ADDRESS(0x68e6c0, 0x56c)
DC_LOC(613, 91)
void slider::Draw() const
{
    if (width > height) {
        if ((status & WIDGET_SELECTED) && clickX - x < knob_start) {
            sliderSprite->DrawInterface(
                SLIDER_DECREASE_PRESSED, 0, 0,
                sliderSprite->GetWidth(), sliderSprite->GetHeight(),
                gpWindowManager->screenBitmap,
                parentWindow->x + x, parentWindow->y + y, false);
        } else {
            sliderSprite->DrawInterface(
                SLIDER_DECREASE_FRAME, 0, 0,
                sliderSprite->GetWidth(), sliderSprite->GetHeight(),
                gpWindowManager->screenBitmap,
                parentWindow->x + x, parentWindow->y + y, false);
        }

        if ((status & WIDGET_SELECTED)
            && clickX - x > length - knob_start) {
            sliderSprite->DrawInterface(
                SLIDER_INCREASE_PRESSED, 0, 0,
                sliderSprite->GetWidth(), sliderSprite->GetHeight(),
                gpWindowManager->screenBitmap,
                parentWindow->x + x + length - knob_start,
                parentWindow->y + y, false);
        } else {
            sliderSprite->DrawInterface(
                SLIDER_INCREASE_FRAME, 0, 0,
                sliderSprite->GetWidth(), sliderSprite->GetHeight(),
                gpWindowManager->screenBitmap,
                parentWindow->x + x + length - knob_start,
                parentWindow->y + y, false);
        }

        sliderBitmap->Draw(
            0, 0, length - knob_start * 2, height,
            gpWindowManager->screenBitmap,
            parentWindow->x + x + knob_start, parentWindow->y + y, false);
        sliderSprite->DrawInterface(
            SLIDER_KNOB_FRAME, 0, 0,
            sliderSprite->GetWidth(), sliderSprite->GetHeight(),
            gpWindowManager->screenBitmap,
            parentWindow->x + x + knobPos, parentWindow->y + y, false);
    } else {
        if ((status & WIDGET_SELECTED) && clickY - y < knob_start) {
            sliderSprite->DrawInterface(
                SLIDER_DECREASE_PRESSED, 0, 0,
                sliderSprite->GetWidth(), sliderSprite->GetHeight(),
                gpWindowManager->screenBitmap,
                parentWindow->x + x, parentWindow->y + y, false);
        } else {
            sliderSprite->DrawInterface(
                SLIDER_DECREASE_FRAME, 0, 0,
                sliderSprite->GetWidth(), sliderSprite->GetHeight(),
                gpWindowManager->screenBitmap,
                parentWindow->x + x, parentWindow->y + y, false);
        }

        if ((status & WIDGET_SELECTED)
            && clickY - y > length - knob_start) {
            sliderSprite->DrawInterface(
                SLIDER_INCREASE_PRESSED, 0, 0,
                sliderSprite->GetWidth(), sliderSprite->GetHeight(),
                gpWindowManager->screenBitmap,
                parentWindow->x + x,
                parentWindow->y + y + length - knob_start, false);
        } else {
            sliderSprite->DrawInterface(
                SLIDER_INCREASE_FRAME, 0, 0,
                sliderSprite->GetWidth(), sliderSprite->GetHeight(),
                gpWindowManager->screenBitmap,
                parentWindow->x + x,
                parentWindow->y + y + length - knob_start, false);
        }

        sliderBitmap->Draw(
            0, 0, width, length - knob_start * 2,
            gpWindowManager->screenBitmap,
            parentWindow->x + x, parentWindow->y + y + knob_start, false);
        sliderSprite->DrawInterface(
            SLIDER_KNOB_FRAME, 0, 0,
            sliderSprite->GetWidth(), sliderSprite->GetHeight(),
            gpWindowManager->screenBitmap,
            parentWindow->x + x, parentWindow->y + y + knobPos, false);
    }
}

// Center the knob under the pointer and snap to the nearest state.
VA(0x00597020, 0x84)
DC_ADDRESS(0x14aaa0, 0xaa)
MAC_ADDRESS(0x18a9e4, 0xc4)
OD_ADDRESS(0x68ed90, 0xf3)
DC_LOC(706, 18)
void slider::SetKnob(int inX)
{
    if (width > height)
        inX = inX - x - knob_start - knob_start / 2;
    else
        inX = inX - y - knob_start - knob_start / 2;
    if (inX < 0)
        inX = 0;
    if (inX > knobRange)
        inX = knobRange;

    currentState = ((numStates - 1) * inX + knobRange / 2) / knobRange;
    if (numStates > 1)
        knobPos = knobRange * currentState / (numStates - 1) + knob_start;
    else
        knobPos = knob_start;
}

VA(0x005970B0, 0x35)
DC_ADDRESS(0x14ab4c, 0x2e)
MAC_ADDRESS(0x18aaa8, 0x54)
OD_ADDRESS(0x68eec0, 0x4f)
DC_LOC(726, 11)
void slider::UpdateResolution(int num)
{
    if (num == numStates)
        return;
    if (num > 0)
        numStates = num;
    else
        numStates = 1;
    SetState(currentState);
}

VA(0x005970F0, 0x2A)
DC_ADDRESS(0x14ab7c, 0x22)
MAC_ADDRESS(0x18aafc, 0x30)
OD_ADDRESS(0x68ef30, 0x50)
DC_LOC(739, 10)
void slider::SetResolution(int num)
{
    knobPos = knob_start;
    oldState = 0;
    currentState = 0;
    if (num > 0)
        numStates = num;
    else
        numStates = 1;
}

VA(0x00597120, 0x5)
DC_ADDRESS(0x14aba0, 0x8)
MAC_ADDRESS(0x18ab2c, 0xc)
OD_ADDRESS(0x68efa0, 0x1a)
DC_LOC(751, 2)
void slider::OnSetFocus()
{
    scrolling = true;
}

VA(0x00597130, 0x5)
DC_ADDRESS(0x14aba8, 0x8)
MAC_ADDRESS(0x18ab38, 0xc)
OD_ADDRESS(0x68efc0, 0x1a)
DC_LOC(756, 2)
void slider::OnKillFocus()
{
    scrolling = false;
}

VA(0x00597140, 0x45)
DC_ADDRESS(0x14abb0, 0x4c)
MAC_ADDRESS(0x18ab44, 0x74)
OD_ADDRESS(0x68efe0, 0x59)
DC_LOC(761, 12)
void slider::enable(bool arg)
{
    if (arg) {
        send_message(WIDGET_CLEAR_STATUS, WIDGET_DISABLED);
        send_message(WIDGET_CLEAR_STATUS, WIDGET_DIMMED_NODRAW);
    } else {
        send_message(WIDGET_SET_STATUS, WIDGET_DISABLED);
        send_message(WIDGET_SET_STATUS, WIDGET_DIMMED_NODRAW);
    }
}
