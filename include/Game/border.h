#ifndef HOMM3_BORDER_H
#define HOMM3_BORDER_H

#include "widget.h"

class border : public widget {
public:
    border(int x, int y, int w, int h, int id, int style);
    border();
    void initialize(int x, int y, int w, int h, int id, int style,
                    bool focusable = false);
    virtual int Main(message& msg);
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;
    // Slot 13, appended past widget's twelve-plus-_onSleepChange exactly as
    // iconWidget appends its own twin (see iconwdgt.h).
    virtual bool handle_click(bool down_click,
                                       bool right_click);
    virtual ~border();
};

class coloredBorder : public border {
public:
    coloredBorder(int x, int y, int w, int h, int id, int color_, int style);
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;
    int color;
};

class coloredBorderFrame : public border {
public:
    coloredBorderFrame(int x, int y, int w, int h, int id,
                       int color_, int style);
    virtual int Main(message& msg);
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;
    int color;
    bool colorize;
};

class Bitmap816;

class bitmapBorder : public border {
public:
    Bitmap816* borderBitmap;
    bitmapBorder(int x, int y, int w, int h, int id,
                 const char* image, int style);
    virtual ~bitmapBorder();
    virtual void Draw() const;
    virtual int GetRealHeight() const;
    virtual int GetRealWidth() const;
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual int Main(message& msg);
    void SetPalette(const char* palette_name);
    void SetImage(const char* bitmap_name);
    void SetPlayerPaletteColors(int whichPlayer);
};

class Bitmap16Bit;

// The 16-bit variant.
class bitmapBorder16 : public border {
public:
    Bitmap16Bit* borderBitmap16;
    bitmapBorder16(int x, int y, int w, int h, int id,
                   const char* image, int style);
    virtual ~bitmapBorder16();
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;
    void Draw2() const;
    virtual int GetRealWidth() const;
    virtual int GetRealHeight() const;
    virtual int Main(message& msg);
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

#endif
