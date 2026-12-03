#ifndef HOMM3_BORDER_H
#define HOMM3_BORDER_H

#include "widget.h"

// Head model only: the retail dtor 0x44ff50 is an empty body (vtable
// store + tail-jump to ~widget), so no border members are proven yet.
// Vtable 0x63ba24.
class border : public widget {
public:
    border(int x, int y, int w, int h, int id, int style);
    border();
    void initialize(int x, int y, int w, int h, int id, int style,
                    unsigned char focusable = 0);
    virtual int Main(message& msg);  // slot 2, retail 0x44ff60
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;  // slot 4
    // Slot 13, appended past widget's twelve-plus-_onSleepChange exactly as
    // iconWidget appends its own twin (see iconwdgt.h). Main dispatches
    // it through `call [vptr+0x34]`, i.e. 13*4, which is what fixes the
    // index; the 4-byte `return 0` body ICF-folded onto iconWidget's.
    virtual bool handle_click(bool down_click,
                                       bool right_click);
    virtual ~border();  // retail 0x44ff50
};

// DC's simple filled border has no admitted standalone Complete identity.
// Preserve its ordinary source interface without claiming a retail vtable.
class coloredBorder : public border {
public:
    int color;  // DC color; immediately after the platform's widget base.
    coloredBorder(int x, int y, int w, int h, int id, int color_, int style);
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;
};

// Complete vtable 0x63ba5c belongs to the frame variant; its Main handles
// color/colorize messages, and its constructor proves the two member offsets.
class coloredBorderFrame : public border {
public:
    // Retail's constructor at 0x450130 stores these directly after the
    // 0x30-byte widget/border head.  Dreamcast gives the same member names.
    int color;
    unsigned char colorize;
    // Dreamcast ends this class with the one-byte colorize flag and
    // three alignment bytes. Retail constructor 0x450130 preserves that tail
    // after its smaller base, ending at 0x38.
    char m_paddingAfterColorize[3];
    coloredBorderFrame(int x, int y, int w, int h, int id,
                       int color_, int style);
    // Implicit destructor; CodeView dc 0x54dd8 compgenx.
    virtual int Main(message& msg);
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;  // slot 4, retail 0x4501e0
};
SIZE(coloredBorderFrame, 0x38);

class Bitmap816;

// The image member sits at +0x30 (first past widget), byte-proven by
// SetImage 0x4504c0 (name strcmp at image+4, Dispose vcall, reload
// through ResourceManager::GetBitmap816).
class bitmapBorder : public border {
public:
    // Before normalization (Dreamcast): borderBitmap.
    Bitmap816* borderBitmap;
    bitmapBorder(int x, int y, int w, int h, int id,
                 const char* image, int style);
    virtual ~bitmapBorder();
    virtual void Draw() const;
    virtual int GetRealHeight() const;
    virtual int GetRealWidth() const;
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual int Main(message& msg);
    void SetImage(const char* bitmap_name);
    void SetPalette(const char* palette_name);
    void SetPlayerPaletteColors(int whichPlayer);
};

class Bitmap16Bit;

// The 16-bit variant; image at +0x30 byte-proven by the dtor's
// Dispose vcall (0x450750).
class bitmapBorder16 : public border {
public:
    // Before normalization (Dreamcast): borderBitmap16.
    Bitmap16Bit* borderBitmap16;
    bitmapBorder16(int x, int y, int w, int h, int id,
                   const char* image, int style);
    virtual ~bitmapBorder16();
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;
    void Draw2() const;
    virtual int GetRealWidth() const;
    virtual int GetRealHeight() const;
    virtual int Main(message& msg);  // slot 2, retail 0x450860
    // DC dc 0x54c6c. Retail has NO row for it: Main below is its only call
    // site, /Ob2 expanded it there and /OPT:REF then dropped the orphaned
    // COMDAT. Its inlined `return` is what gives Main retail's single
    // `return 1` tail rather than a duplicated epilogue.
    void SetImage(const char* bitmap_name);
};

// The free palette painters (declared for button.cpp in button.h;
// re-declared here for the border family).
class palette;
class paletteHiColor;
class TPalette24;
void SetPlayerPaletteColors(unsigned short* pPalette, int whichPlayer);
void setPlayerPaletteColors(paletteHiColor* pal, int whichPlayer);
void SetPlayerPaletteColors(TPalette24& pal, int whichPlayer);

#endif  /* HOMM3_BORDER_H */
