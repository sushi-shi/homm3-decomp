#ifndef HOMM3_SLIDER_H
#define HOMM3_SLIDER_H

#include "va.h"

#include "widget.h"

class Bitmap816;
class CSprite;

class slider : public widget {
public:
    enum EGraphics {
        BROWN = 0,
        BLUE = 1
    };

    typedef void (*TSliderFunction)(int, heroWindow*);

    slider();
    slider(int x, int y, int w, int h, int id, int num,
           TSliderFunction func, EGraphics graphics, int page,
           bool hotKey);
    virtual ~slider();

    virtual int Main(message& msg);
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;
    virtual int GetRealHeight() const;
    virtual int GetRealWidth() const;
    virtual void enable(bool arg);
    virtual void OnSetFocus();
    virtual void OnKillFocus();
    virtual void SetResolution(int num);
    virtual void SetState(int state);
    virtual void UpdateResolution(int num);

protected:
    CSprite* sliderSprite;
    Bitmap816* sliderBitmap;
    int oldState;

public:
    int currentState;
    int knobPos;

protected:
    int knobRange;

public:
    int numStates;

protected:
    int length;

public:
    int pageSize;

protected:
    long knob_start;
    short clickX;
    short clickY;
    bool hotKeys;
    bool scrolling;

    int lastFocus;
    TSliderFunction sliderFunction;

public:
    virtual void on_state_change();

    // States start at zero.
    int get_maximum() const { return numStates - 1; }
    int get_state() const;
    int Select(message& msg, bool dragging);
    int Deselect(message& msg);
    void KeyAccel(int x1, int x2, int x3, int x4, int key);

protected:
    void initialize(const char* resource_name);
    void SetKnob(int inX);
};

#endif
