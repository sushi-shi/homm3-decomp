#ifndef HOMM3_BORDER_H
#define HOMM3_BORDER_H

#include "fixed_ints.h"
#include "widget.h"

class border : public widget {
public:
    border(i32 x, i32 y, i32 w, i32 h, i32 id, i32 style);
    border();
    void initialize(i32 x, i32 y, i32 w, i32 h, i32 id, i32 style);
    virtual i32 Main(message& msg);
    virtual void zBufferDraw(u16* zBuffer, i32 id) const;
    virtual void Draw() const;
    // Main lets derived borders handle either mouse button.
    virtual bool handle_click(bool down_click,
                                       bool right_click);
    virtual ~border();
};

// Fills the whole rectangle with one color.
class coloredBorder : public border {
public:
    coloredBorder(i32 x, i32 y, i32 w, i32 h, i32 id, i32 color_, i32 style);
    virtual void zBufferDraw(u16* zBuffer, i32 id) const;
    virtual void Draw() const;
    i32 color;
};

// Draws just the edge. A message can change its color or enable
// player colors.
class coloredBorderFrame : public border {
public:
    // The game palette marks the selected skill, bonus or reward.
    enum { SELECTION_COLOR = 45 };
    coloredBorderFrame(i32 x, i32 y, i32 w, i32 h, i32 id,
                       i32 color_, i32 style);
    virtual i32 Main(message& msg);
    virtual void zBufferDraw(u16* zBuffer, i32 id) const;
    virtual void Draw() const;
    i32 color;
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

// TStatBar.pcx, or HD_TStat.pcx in the HD edition's windows, lies under the
// status line at the bottom of a screen or a window.
#define STATUS_BAR_HEIGHT 18

// An indexed bitmap can use a different palette for each player.
class bitmapBorder : public border {
public:
    Bitmap816* borderBitmap;
    bitmapBorder(i32 x, i32 y, i32 w, i32 h, i32 id,
                 const char* image, i32 style);
    virtual ~bitmapBorder();
    virtual void Draw() const;
    virtual i32 GetRealHeight() const;
    virtual i32 GetRealWidth() const;
    virtual void zBufferDraw(u16* zBuffer, i32 id) const;
    virtual i32 Main(message& msg);
    void SetPalette(const char* palette_name);
    void SetImage(const char* bitmap_name);
    virtual void SetPlayerPaletteColors(i32 whichPlayer);
};

class Bitmap16Bit;

// A direct-color bitmap.
class bitmapBorder16 : public border {
public:
    Bitmap16Bit* borderBitmap16;
    bitmapBorder16(i32 x, i32 y, i32 w, i32 h, i32 id,
                   const char* image, i32 style);
    virtual ~bitmapBorder16();
    virtual void zBufferDraw(u16* zBuffer, i32 id) const;
    virtual void Draw() const;
    void Draw2() const;
    virtual i32 GetRealWidth() const;
    virtual i32 GetRealHeight() const;
    virtual i32 Main(message& msg);
    void SetImage(const char* bitmap_name);
};

#endif
