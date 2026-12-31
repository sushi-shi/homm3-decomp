#include "slider.h"

#include "bitmap816.h"
#include "csprite.h"
#include "era_window.h"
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
static i32 iLeftRightSave;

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
void slider::initialize(const char* resource_name)
{
    if (width > height) {
        length = width;
        sliderSprite = ResourceManager::GetSprite(resource_name);
        sliderBitmap = ResourceManager::GetBitmap816(
            "slider.pcx");
        knob_start = sliderSprite->GetWidth();
    } else {
        length = height;
        sliderSprite = ResourceManager::GetSprite(resource_name);
        sliderBitmap = ResourceManager::GetBitmap816(
            "sliderV.pcx");
        knob_start = sliderSprite->GetHeight();
    }

    knobPos = knob_start;
    knobRange = length - knob_start * 3;
    oldState = 0;
    currentState = 0;
}

slider::slider(i32 x, i32 y, i32 w, i32 h, i32 id, i32 num,
               TSliderFunction func, EGraphics graphics, i32 page,
               bool hotKey)
    : widget(x, y, w, h, id, 1)
{
    pageSize = page;
    if (w > h) {
        if (graphics == BROWN)
            initialize("iGPCrDiv.def");
        else
            initialize("SlideBuH.def");
    } else {
        if (graphics == BROWN)
            initialize("OvButn2.def");
        else
            initialize("SlideBuV.def");
    }
    sliderFunction = func;
    numStates = num;
    hotKeys = hotKey;
}

slider::~slider()
{
    ResourceManager::Dispose(sliderBitmap);
    ResourceManager::Dispose(sliderSprite);
}

void slider::SetState(i32 state)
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

void slider::KeyAccel(i32 x1, i32 x2, i32 x3, i32 x4, i32 key)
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
i32 slider::Main(message& msg)
{
    const i32 dragMargin = 40;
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

    // Every slider level with the pointer takes the turn, and the window
    // may use it too.
    case MESSAGE_MOUSE_WHEEL:
        TurnWheel(msg);
        return 0;
    }

passOn:
    return widget::Main(msg);
}

// The mouse wheel (HD edition) moves the slider by a state for each
// notch, away from the player towards the start. The pointer need not be
// on the slider, only level with it, so a list scrolls with the pointer
// over its rows:
//
//     +----------------------+---+
//     | row                  | ^ |
//     | row        *         | # |   * the pointer, between the top and
//     | row                  | v |     the bottom of a vertical slider
//     +----------------------+---+
//
// A horizontal slider asks the same of its left and right ends.
void slider::TurnWheel(const message& msg)
{
    if (!(status & WIDGET_DRAWN) || (status & WIDGET_DIMMED))
        return;
    i32 along;
    i32 extent;
    if (width > height) {
        along = msg.mouseX - parentWindow->x - x;
        extent = width;
    } else {
        along = msg.mouseY - parentWindow->y - y;
        extent = height;
    }
    if (along < 0 || along > extent)
        return;
    // A window of the mods does not scroll by this turn again.
    Era::takeWheel();

    i32 state = currentState - msg.codeX;
    if (state >= numStates)
        state = numStates - 1;
    if (state < 0)
        state = 0;
    if (state == currentState)
        return;
    SetState(state);
    oldState = currentState;
    Draw();
    gpWindowManager->UpdateScreen(
        parentWindow->x + x, parentWindow->y + y, width, height);
    on_state_change();
    if (sliderFunction)
        sliderFunction(currentState, parentWindow);
}

i32 slider::Select(message& msg, bool dragging)
{
    status |= WIDGET_SELECTED;

    if (width > height) {
        i32 click = clickX - x;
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
        i32 click = clickY - y;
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

i32 slider::Deselect(message& msg)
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

i32 slider::GetRealWidth() const { return sliderSprite->GetWidth(); }

i32 slider::GetRealHeight() const { return sliderSprite->GetHeight(); }

void slider::zBufferDraw(u16* zBuffer, i32 id) const
{
}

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
void slider::SetKnob(i32 inX)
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

void slider::UpdateResolution(i32 num)
{
    if (num == numStates)
        return;
    if (num > 0)
        numStates = num;
    else
        numStates = 1;
    SetState(currentState);
}

void slider::SetResolution(i32 num)
{
    knobPos = knob_start;
    oldState = 0;
    currentState = 0;
    if (num > 0)
        numStates = num;
    else
        numStates = 1;
}

void slider::OnSetFocus()
{
    scrolling = true;
}

void slider::OnKillFocus()
{
    scrolling = false;
}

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
