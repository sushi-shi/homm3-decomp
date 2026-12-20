#ifndef HOMM3_SLIDER_H
#define HOMM3_SLIDER_H

#include "va.h"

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

    typedef void (*TSliderFunction)(int, heroWindow*);

    slider();
    slider(int x, int y, int w, int h, int id, int num,
           TSliderFunction func, EGraphics graphics, int page = 0,
           bool hotKey = false);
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
    // Evidence: on_state_change fits the Chinese SoD jump table.
    // The empty body shares an address with widget::Close.
    virtual void on_state_change();

    // States start at zero.
    DC_ADDRESS(0x1285a8, 0x8)
    DC_LOC(104, 2)
    int get_maximum() const { return numStates - 1; }
    // Evidence: Only the declaration survives on Dreamcast.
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
