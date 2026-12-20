#ifndef HOMM3_BORDER_H
#define HOMM3_BORDER_H

#include "widget.h"

class border : public widget {
public:
    border(int x, int y, int w, int h, int id, int style);
    border();
    void initialize(int x, int y, int w, int h, int id, int style);
    virtual int Main(message& msg);
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;
    // Main lets derived borders handle either mouse button.
    virtual bool handle_click(bool down_click,
                                       bool right_click);
    virtual ~border();
};

// Fills the whole rectangle with one color.
class coloredBorder : public border {
public:
    coloredBorder(int x, int y, int w, int h, int id, int color_, int style);
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;
    int color;
};

// Draws just the edge. A message can change its color or enable
// player colors.
class coloredBorderFrame : public border {
public:
    // The game palette marks the selected skill, bonus or reward.
    enum { SELECTION_COLOR = 45 };
    coloredBorderFrame(int x, int y, int w, int h, int id,
                       int color_, int style);
    virtual int Main(message& msg);
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;
    int color;
    bool colorize;
};

class Bitmap816;

// The hero table names a large portrait (HPL) and a small one (HPS).
// The inventory uses the large one for the hero and the small ones
// for the column of hero locators.
#define HERO_PORTRAIT_WIDTH 58
#define HERO_PORTRAIT_HEIGHT 64
#define SMALL_HERO_PORTRAIT_WIDTH 48
#define SMALL_HERO_PORTRAIT_HEIGHT 32

// An indexed bitmap can use a different palette for each player.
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

// A direct-color bitmap.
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

#endif
