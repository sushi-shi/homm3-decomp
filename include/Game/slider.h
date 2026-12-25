#ifndef HOMM3_SLIDER_H
#define HOMM3_SLIDER_H

#include "fixed_ints.h"
#include "widget.h"

class Bitmap816;
class CSprite;

// Both colors use square frames for the arrows and knob. The campaign
// difficulty buttons reuse the horizontal pair.
#define SLIDER_FRAME_SIZE 16
#define SLIDER_DECREASE_FRAME 0
#define SLIDER_DECREASE_PRESSED 1
#define SLIDER_INCREASE_FRAME 2
#define SLIDER_INCREASE_PRESSED 3
#define SLIDER_KNOB_FRAME 4

class slider : public widget {
public:
    enum EGraphics {
        BROWN = 0,
        BLUE = 1
    };

    typedef void (*TSliderFunction)(i32, heroWindow*);

    slider();
    slider(i32 x, i32 y, i32 w, i32 h, i32 id, i32 num,
           TSliderFunction func, EGraphics graphics, i32 page = 0,
           bool hotKey = false);
    virtual ~slider();

    virtual i32 Main(message& msg);
    virtual void zBufferDraw(u16* zBuffer, i32 id) const;
    virtual void Draw() const;
    virtual i32 GetRealHeight() const;
    virtual i32 GetRealWidth() const;
    virtual void enable(bool arg);
    virtual void OnSetFocus();
    virtual void OnKillFocus();
    virtual void SetResolution(i32 num);
    virtual void SetState(i32 state);
    virtual void UpdateResolution(i32 num);
    // Moves on by so many states, as the knob does, and tells the window.
    void ScrollBy(i32 states);

protected:
    CSprite* sliderSprite;
    Bitmap816* sliderBitmap;
    i32 oldState;

public:
    i32 currentState;
    i32 knobPos;

protected:
    i32 knobRange;

public:
    i32 numStates;

protected:
    i32 length;

public:
    i32 pageSize;

protected:
    i32 knob_start;
    i16 clickX;
    i16 clickY;
    bool hotKeys;
    bool scrolling;

    i32 lastFocus;
    TSliderFunction sliderFunction;

public:
    virtual void on_state_change();

    // States start at zero.
    i32 get_maximum() const { return numStates - 1; }
    i32 get_state() const;
    i32 Select(message& msg, bool dragging);
    i32 Deselect(message& msg);
    void KeyAccel(i32 x1, i32 x2, i32 x3, i32 x4, i32 key);

protected:
    void initialize(const char* resource_name);
    void SetKnob(i32 inX);
};

#endif
