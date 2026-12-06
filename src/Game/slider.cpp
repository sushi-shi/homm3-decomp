#include "slider.h"

#include "bitmap816.h"
#include "csprite.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "mousemgr.h"
#include "resourcemanager.h"
#include "soundmgr.h"
#include "window.h"
#include "winmgr.h"

static int iLeftRightSave;

slider::slider() : widget(0, 0, 0, 0, 0, 0)
{
    numStates = 0;
    sliderSprite = NULL;
    sliderFunction = NULL;
    pageSize = 0;
    scrolling = false;
    lastFocus = -1;
}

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
    knobRange = length - knobPos * 3;
    oldState = 0;
    currentState = 0;
}

slider::slider(int x, int y, int w, int h, int id, int num,
               TSliderFunction func, EGraphics graphics, int page,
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
        knobPos = knob_start + knobRange * state / (numStates - 1);
}

void slider::KeyAccel(int x1, int x2, int x3, int x4, int key)
{
    status |= WIDGET_SELECTED;
    sliderSprite->DrawInterface(
        x1, 0, 0, sliderSprite->GetWidth(), sliderSprite->GetHeight(),
        gpWindowManager->screenBitmap,
        x + parentWindow->x, y + parentWindow->y,
        false);
    int endY = parentWindow->y + y;
    endY -= knob_start;
    endY += length;
    sliderSprite->DrawInterface(
        x2, 0, 0, sliderSprite->GetWidth(), sliderSprite->GetHeight(),
        gpWindowManager->screenBitmap,
        x + parentWindow->x,
        endY,
        false);
    sliderBitmap->Draw(
        x3, 0, width, length - knob_start * 2,
        gpWindowManager->screenBitmap,
        x + parentWindow->x, y + parentWindow->y + knob_start, false);
    sliderSprite->DrawInterface(
        x4, 0, 0, sliderSprite->GetWidth(), sliderSprite->GetHeight(),
        gpWindowManager->screenBitmap,
        x + parentWindow->x, y + parentWindow->y + knobPos,
        false);
    gpWindowManager->UpdateScreen(
        x + parentWindow->x, y + parentWindow->y, width, height);
    glTimers[GLOBAL_BUTTON_REPEAT_TIMER_SLOT] = GameTime::Get() + 60;

    if (oldState != currentState) {
        oldState = currentState;
        onValueChanged();
        if (sliderFunction)
            sliderFunction(currentState, parentWindow);
    }

    switch (key) {
    case KEYCODE_KP_9:
        SetState(currentState - pageSize);
        break;
    case KEYCODE_KP_3:
        SetState(currentState + pageSize);
        break;
    case KEYCODE_KP_8:
        --currentState;
        knobPos = knobRange * currentState / (numStates - 1) + knob_start;
        break;
    case KEYCODE_KP_2:
        ++currentState;
        knobPos = knobRange * currentState / (numStates - 1) + knob_start;
        break;
    }

    status &= ~WIDGET_SELECTED;
    Draw();
    unsigned long repeatTime = glTimers[GLOBAL_BUTTON_REPEAT_TIMER_SLOT];
    while (GameTime::ElapsedSince(repeatTime) <= 0) {
        PollSound();
        Process1WindowsMessage();
        repeatTime = glTimers[GLOBAL_BUTTON_REPEAT_TIMER_SLOT];
    }
    gpWindowManager->UpdateScreen(
        x + parentWindow->x, y + parentWindow->y, width, height);

    if (oldState != currentState) {
        oldState = currentState;
        onValueChanged();
        if (sliderFunction)
            sliderFunction(currentState, parentWindow);
    }
}

int slider::Main(message& msg)
{
    if (style == WIDGET_STYLE_AUTO_REPEAT && (status & WIDGET_SELECTED)) {
        unsigned long repeatTime = glTimers[GLOBAL_BUTTON_REPEAT_TIMER_SLOT];
        if (GameTime::ElapsedSince(repeatTime) > 0)
            return Deselect(&msg);
    }

    if (!(status & WIDGET_ACTIVE)) {
        if (msg.id != MESSAGE_WIDGET)
            return 0;
        return widget::Main(msg);
    }

    bool isDisabled = false;
    if (status & WIDGET_DISABLED)
        isDisabled = true;

    switch (msg.id) {
    case MESSAGE_KEY_UP:
        if (isDisabled)
            return 0;
        if (!(status & WIDGET_DRAWN) || (status & WIDGET_DIMMED))
            break;
        if (!hotKeys)
            return 0;
        switch (msg.codeX) {
        case KEYCODE_KP_9:
            KeyAccel(1, 2, 0, 4, KEYCODE_KP_9);
            break;
        case KEYCODE_KP_3:
            KeyAccel(0, 3, 0, 4, KEYCODE_KP_3);
            break;
        case KEYCODE_KP_4:
        case KEYCODE_KP_8:
            if (currentState > 0)
                KeyAccel(1, 2, 0, 4, KEYCODE_KP_8);
            break;
        case KEYCODE_KP_6:
        case KEYCODE_KP_2:
            if (currentState < numStates - 1)
                KeyAccel(0, 3, 0, 4, KEYCODE_KP_2);
            break;
        }
        return 0;

    case MESSAGE_LEFT_BUTTON_DOWN:
        if (!(status & WIDGET_DRAWN))
            break;
        if (isDisabled)
            return 0;
        clickX = msg.codeX - parentWindow->x;
        clickY = msg.codeY - parentWindow->y;
        if (status & WIDGET_DIMMED)
            return 0;
        if (clickX < x || clickY < y || clickX >= x + width
            || clickY >= y + height)
            return 0;

        Select(&msg, false);
        for (;;) {
            if (msg.id == MESSAGE_LEFT_BUTTON_UP
                || msg.id == MESSAGE_RIGHT_BUTTON_UP)
                break;
            PollSound();
            gpMouseManager->Main(msg);
            if (msg.id == MESSAGE_MOUSE_MOVE) {
                clickX = msg.codeX - parentWindow->x;
                clickY = msg.codeY - parentWindow->y;
                if (width > height) {
                    int distance = y - clickY;
                    if (distance < 40 && distance > 0)
                        clickY = y;
                    distance = clickY - y - height;
                    if (distance < 40 && distance > 0)
                        clickY = y;
                    if (clickX >= x + knob_start
                        && clickX < x + width - knob_start
                        && clickY >= y && clickY < y + height)
                        Select(&msg, true);
                } else {
                    int distance = x - clickX;
                    if (distance < 40 && distance > 0)
                        clickX = x;
                    distance = clickX - x - width;
                    if (distance < 40 && distance > 0)
                        clickX = x;
                    if (clickX >= x && clickY >= y + knob_start
                        && clickX < x + width
                        && clickY < y + height - knob_start)
                        Select(&msg, true);
                }
            }
            Process1WindowsMessage();
            msg = gpInputManager->GetEvent();
            if (msg.id == MESSAGE_LEFT_BUTTON_UP)
                break;
        }
        if (status & WIDGET_SELECTED) {
            Deselect(&msg);
            return 2;
        }
        return 1;

    case MESSAGE_LEFT_BUTTON_UP:
        if (isDisabled)
            return 0;
        if (!(status & WIDGET_DRAWN) || !(status & WIDGET_SELECTED))
            break;
        return Deselect(&msg);

    case MESSAGE_RIGHT_BUTTON_DOWN:
        if (!(status & WIDGET_DRAWN))
            break;
        clickX = msg.codeX - parentWindow->x;
        clickY = msg.codeY - parentWindow->y;
        if (clickX < x || clickY < y || clickX >= x + width
            || clickY >= y + height)
            return 0;
        msg.id = MESSAGE_WIDGET;
        msg.codeX = WIDGET_RIGHT_SELECT;
        msg.codeY = id;
        msg.qualifier = MESSAGE_MODIFIER_RIGHT;
        return 2;

    case MESSAGE_WIDGET: {
        bool handled = false;
        switch (msg.codeX) {
        case WIDGET_SET_SLIDER_STATE:
            if (msg.codeY == id) {
                SetState(msg.extra);
                handled = true;
                break;
            }
            break;
        case WIDGET_SET_SLIDER_RESOLUTION:
            if (msg.codeY == id) {
                SetResolution(msg.extra);
                return 1;
            }
            break;
        }
        if (handled)
            return 1;
        break;
    }
    }

    return widget::Main(msg);
}

int slider::Select(message* msg, bool dragging)
{
    status |= WIDGET_SELECTED;

    if (width > height) {
        int click = clickX - x;
        if (click >= knob_start && click < length - knob_start) {
            if (pageSize > 0 && !dragging) {
                if (click < knobPos)
                    SetState(currentState - pageSize);
                else if (click < knobPos + 16)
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
                else if (click >= knobPos + knob_start)
                    SetState(currentState + pageSize);
                else
                    SetKnob(clickY);
            } else {
                SetKnob(clickY);
            }
        }
    }

    Draw();
    gpWindowManager->UpdateScreen(
        x + parentWindow->x, y + parentWindow->y, width, height);
    msg->id = MESSAGE_WIDGET;
    msg->codeX = WIDGET_SELECT;
    msg->codeY = id;
    glTimers[GLOBAL_BUTTON_REPEAT_TIMER_SLOT] = GameTime::Get() + 60;
    iLeftRightSave = msg->qualifier & MESSAGE_MODIFIER_MASK;

    if (oldState != currentState) {
        oldState = currentState;
        onValueChanged();
        if (sliderFunction)
            sliderFunction(currentState, parentWindow);
    }
    return 2;
}

int slider::Deselect(message* msg)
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
        x + parentWindow->x, y + parentWindow->y, width, height);
    msg->id = MESSAGE_WIDGET;
    msg->codeY = id;
    msg->codeX = WIDGET_DESELECT;
    msg->qualifier = iLeftRightSave;
    iLeftRightSave = 0;

    if (oldState != currentState) {
        oldState = currentState;
        onValueChanged();
        if (sliderFunction)
            sliderFunction(currentState, parentWindow);
    }
    return 2;
}

// These accessors share iconWidget's bodies.
int slider::GetRealWidth() const { return sliderSprite->GetWidth(); }

int slider::GetRealHeight() const { return sliderSprite->GetHeight(); }

void slider::zBufferDraw(unsigned short* zBuffer, int id) const
{
}

void slider::Draw() const
{
    if (width > height) {
        if ((status & WIDGET_SELECTED) && clickX - x < knob_start) {
            sliderSprite->DrawInterface(
                1, 0, 0, sliderSprite->GetWidth(), sliderSprite->GetHeight(),
                gpWindowManager->screenBitmap,
                x + parentWindow->x, y + parentWindow->y, false);
        } else {
            sliderSprite->DrawInterface(
                0, 0, 0, sliderSprite->GetWidth(), sliderSprite->GetHeight(),
                gpWindowManager->screenBitmap,
                x + parentWindow->x, y + parentWindow->y, false);
        }

        if ((status & WIDGET_SELECTED)
            && clickX - x > length - knob_start) {
            sliderSprite->DrawInterface(
                3, 0, 0, sliderSprite->GetWidth(), sliderSprite->GetHeight(),
                gpWindowManager->screenBitmap,
                x + parentWindow->x + length - knob_start,
                y + parentWindow->y, false);
        } else {
            sliderSprite->DrawInterface(
                2, 0, 0, sliderSprite->GetWidth(), sliderSprite->GetHeight(),
                gpWindowManager->screenBitmap,
                x + parentWindow->x + length - knob_start,
                y + parentWindow->y, false);
        }

        sliderBitmap->Draw(
            0, 0, length - knob_start * 2, height,
            gpWindowManager->screenBitmap,
            x + parentWindow->x + knob_start, y + parentWindow->y, false);
        sliderSprite->DrawInterface(
            4, 0, 0, sliderSprite->GetWidth(), sliderSprite->GetHeight(),
            gpWindowManager->screenBitmap,
            x + parentWindow->x + knobPos, y + parentWindow->y, false);
    } else {
        if ((status & WIDGET_SELECTED) && clickY - y < knob_start) {
            sliderSprite->DrawInterface(
                1, 0, 0, sliderSprite->GetWidth(), sliderSprite->GetHeight(),
                gpWindowManager->screenBitmap,
                x + parentWindow->x, y + parentWindow->y, false);
        } else {
            sliderSprite->DrawInterface(
                0, 0, 0, sliderSprite->GetWidth(), sliderSprite->GetHeight(),
                gpWindowManager->screenBitmap,
                x + parentWindow->x, y + parentWindow->y, false);
        }

        if ((status & WIDGET_SELECTED)
            && clickY - y > length - knob_start) {
            sliderSprite->DrawInterface(
                3, 0, 0, sliderSprite->GetWidth(), sliderSprite->GetHeight(),
                gpWindowManager->screenBitmap,
                x + parentWindow->x,
                y + parentWindow->y + length - knob_start, false);
        } else {
            sliderSprite->DrawInterface(
                2, 0, 0, sliderSprite->GetWidth(), sliderSprite->GetHeight(),
                gpWindowManager->screenBitmap,
                x + parentWindow->x,
                y + parentWindow->y + length - knob_start, false);
        }

        sliderBitmap->Draw(
            0, 0, width, length - knob_start * 2,
            gpWindowManager->screenBitmap,
            x + parentWindow->x, y + parentWindow->y + knob_start, false);
        sliderSprite->DrawInterface(
            4, 0, 0, sliderSprite->GetWidth(), sliderSprite->GetHeight(),
            gpWindowManager->screenBitmap,
            x + parentWindow->x, y + parentWindow->y + knobPos, false);
    }
}

void slider::SetKnob(int inX)
{
    if (width > height)
        inX -= knob_start / 2 + x + knob_start;
    else
        inX -= knob_start / 2 + y + knob_start;
    if (inX < 0)
        inX = 0;
    if (inX > knobRange)
        inX = knobRange;

    int maximum = numStates - 1;
    currentState = (maximum * inX + knobRange / 2) / knobRange;
    if (numStates > 1)
        knobPos = knob_start + currentState * knobRange / maximum;
    else
        knobPos = knob_start;
}

void slider::UpdateResolution(int num)
{
    if (num != numStates) {
        if (num > 0)
            numStates = num;
        else
            numStates = 1;
        SetState(currentState);
    }
}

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
        send_message(WIDGET_CLEAR_STATUS, WIDGET_STYLE_AUTO_REPEAT);
    } else {
        send_message(WIDGET_SET_STATUS, WIDGET_DISABLED);
        send_message(WIDGET_SET_STATUS, WIDGET_STYLE_AUTO_REPEAT);
    }
}

// The scenario text slider overrides this optional change notification.
void slider::onValueChanged()
{
}
