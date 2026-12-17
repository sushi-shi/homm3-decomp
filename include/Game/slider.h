// slider.h - retail slider widget (compiland slider.obj). Dreamcast CodeView
// supplies the public names and signatures; the Complete x86 bodies and
// vtable prove the retail layout.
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

    // Dreamcast declares hotKeys/scrolling as bytes followed by lastFocus;
    // retail shifts them to +0x5c/+0x5d and +0x60.

    slider();
    slider(int x, int y, int w, int h, int id, int num,
           TSliderFunction func, EGraphics graphics, int page,
           bool hotKey);
    virtual ~slider();

    virtual int Main(message& msg);                 // slot 2
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const; // slot 3
    virtual void Draw() const;                            // slot 4
    virtual int GetRealHeight() const;                    // slot 5
    virtual int GetRealWidth() const;                     // slot 6
    virtual void enable(bool arg);          // slot 9
    virtual void OnSetFocus();                      // slot 10
    virtual void OnKillFocus();                     // slot 11
    virtual void SetResolution(int num);            // slot 13
    virtual void SetState(int state);               // slot 14
    virtual void UpdateResolution(int num);         // slot 15

protected:
    // Retail reordered the Dreamcast fields after widget. Every offset below
    // is read or written by 0x596050..0x597184; the resulting size is 0x68.

    CSprite* sliderSprite;          // +0x30
    Bitmap816* sliderBitmap;        // +0x34
    int oldState;                   // +0x38

public:
    int currentState;               // +0x3c
    int knobPos;                    // +0x40

protected:
    int knobRange;                  // +0x44

public:
    int numStates;                  // +0x48

protected:
    int length;                     // +0x4c

public:
    int pageSize;                   // +0x50

protected:
    long knob_start;                // +0x54
    short clickX;                   // +0x58
    short clickY;                   // +0x5a
    bool hotKeys;                   // +0x5c
    bool scrolling;                 // +0x5d

    int lastFocus;                  // +0x60
    TSliderFunction sliderFunction; // +0x64

public:
    // Retail-only slot 16. The vtable points at the same empty `ret` body as
    // widget::Close (0x5bc690); no independent source body is claimable.
    //
    // Evidence: on_state_change fits the SoD 3.1 jump table.
    virtual void on_state_change();

    // The last state: Dreamcast (0x1285a8) and the /Od SoD 3.1 copy
    // (0x651440) both subtract the one here, not in the callers.
    DC_ADDRESS(0x1285a8, 0x8)
    DC_LOC(104, 2)
    int get_maximum() const { return numStates - 1; }
    // Dreamcast declares get_state after get_maximum and never calls it; no
    // native image has a body.
    int get_state() const;
    int Select(message& msg, bool dragging);
    int Deselect(message& msg);
    void KeyAccel(int x1, int x2, int x3, int x4, int key);

protected:
    void initialize(const char* resource_name);
    void SetKnob(int inX);

};
SIZE(slider, 0x68);

#endif  /* HOMM3_SLIDER_H */
