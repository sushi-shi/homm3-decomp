#include "hdbutton.h"

#include "bitmap816.h"
#include "canvas.h"
#include "font.h"
#include "hdtext.h"
#include "kb.h"
#include "resourcemanager.h"
#include "window.h"
#include "winmgr.h"

namespace {
const char kPlatePicture[] = "GldBtn.pcx";
enum { PLATE_EDGE = 4 };

// The room of the caption inside the plate.
enum { CAPTION_MARGIN = 6 };

// A plate of the bitmap's size out of the picture: its middle from the
// middle, its edges from the left and the top of the picture's edges.
//
//     +--+----------+--+
//     +--+----------+--+   4 pixels
//     |  |          |  |
//     +--+----------+--+
//     +--+----------+--+
void DrawPlate(const Bitmap816& picture, Bitmap16Bit& plate)
{
    const i32 edge = PLATE_EDGE;
    const i32 width = plate.GetWidth();
    const i32 height = plate.GetHeight();
    const i32 innerWidth = width - 2 * edge;
    const i32 innerHeight = height - 2 * edge;
    const i32 right = picture.GetWidth() - edge;
    const i32 bottom = picture.GetHeight() - edge;
    picture.Draw((picture.GetWidth() - width) / 2 + edge, (picture.GetHeight() - height) / 2 + edge,
                 innerWidth, innerHeight, &plate, edge, edge, false);
    picture.Draw(edge, 0, innerWidth, edge, &plate, edge, 0, false);
    picture.Draw(edge, bottom, innerWidth, edge, &plate, edge, height - edge, false);
    picture.Draw(0, edge, edge, innerHeight, &plate, 0, edge, false);
    picture.Draw(right, edge, edge, innerHeight, &plate, width - edge, edge, false);
    picture.Draw(0, 0, edge, edge, &plate, 0, 0, false);
    picture.Draw(right, 0, edge, edge, &plate, width - edge, 0, false);
    picture.Draw(0, bottom, edge, edge, &plate, 0, height - edge, false);
    picture.Draw(right, bottom, edge, edge, &plate, width - edge, height - edge, false);
}

// Every channel at so many 256ths.
u32 Shade(u32 color, u32 level)
{
    return MakePixel32(RedOfPixel32(color) * level >> 8, GreenOfPixel32(color) * level >> 8,
                       BlueOfPixel32(color) * level >> 8);
}

// The colour under ink that covers so many 255ths of the pixel.
u32 CoverWithInk(u32 color, u32 ink, u32 coverage)
{
    const u32 whole = kPixel32ChannelMask;
    const u32 rest = whole - coverage;
    return MakePixel32((RedOfPixel32(color) * rest + RedOfPixel32(ink) * coverage) / whole,
                       (GreenOfPixel32(color) * rest + GreenOfPixel32(ink) * coverage) / whole,
                       (BlueOfPixel32(color) * rest + BlueOfPixel32(ink) * coverage) / whole);
}

// Light letters one pixel to the right and down, then black ones on them:
//
//     #.  #.
//      #.#.       #  ink
//       #.        .  light edge
//      #.#.
//     #.  #.
void WriteCaption(Bitmap16Bit& plate, const char* caption, font& letters)
{
    const i32 width = plate.GetWidth();
    const i32 height = plate.GetHeight();
    // Written in white on black first, where a font's own shadow leaves no
    // trace: the brightness of a pixel is how much of it the letters cover.
    Bitmap16Bit written(width, height);
    written.FillRect(0, 0, width, height, kBlackPixel);
    letters.DrawBoundedString(caption, &written, CAPTION_MARGIN, 0, width - 2 * CAPTION_MARGIN,
                              height, font::WHITE,
                              font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
    const u32 lightEdge = MakePixel32(240, 240, 232);
    const u32 ink = kBlackPixel;
    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x) {
            u32 color = plate.GetColor(x, y);
            if (x > 0 && y > 0)
                color = CoverWithInk(color, lightEdge,
                                     GreenOfPixel32(written.GetColor(x - 1, y - 1)));
            color = CoverWithInk(color, ink, GreenOfPixel32(written.GetColor(x, y)));
            plate.SetColor(x, y, color);
        }
    }
}

// The pressed button: darker, a dark line along the inside of the edge and
// a black one on it.
void PressPlate(Bitmap16Bit& plate)
{
    const u32 pressed = 155;
    const u32 line = 100;
    const i32 right = plate.GetWidth() - 1;
    const i32 bottom = plate.GetHeight() - 1;
    for (i32 y = 0; y <= bottom; ++y) {
        for (i32 x = 0; x <= right; ++x) {
            u32 color = Shade(plate.GetColor(x, y), pressed);
            if (x == 0 || y == 0 || x == right || y == bottom)
                color = kBlackPixel;
            else if (x == 1 || y == 1 || x == right - 1 || y == bottom - 1)
                color = Shade(color, line);
            plate.SetColor(x, y, color);
        }
    }
}
}

THDButton::THDButton(i32 x, i32 y, i32 width, i32 height, i32 id, const char* caption,
                     EFace face, i32 captionHeight, i32 hotkey)
    : button(x, y, width, height, id, "default.def", eButtonNormal, eButtonNormal, true,
             hotkey, widget::BUTTON),
      m_up(width, height), m_down(width, height)
{
    m_up.FillRect(0, 0, width, height, kBlackPixel);
    Bitmap816* picture = ResourceManager::GetBitmap816(kPlatePicture);
    if (picture) {
        DrawPlate(*picture, m_up);
        ResourceManager::Dispose(picture);
    }

    // The game's fonts have no sign of a cross but the letter.
    WriteCaption(m_up, face == SYMBOL_FACE ? "X" : caption,
                 captionHeight <= SMALLER_CAPTION_HEIGHT ? *smallFont : *medFont);
    m_down.Grab(&m_up, 0, 0);
    PressPlate(m_down);
}

THDButton::~THDButton()
{
}

void THDButton::Draw() const
{
    if (!(status & WIDGET_DRAWN))
        return;
    const Bitmap16Bit& face = (status & WIDGET_SELECTED) ? m_down : m_up;
    face.Draw(0, 0, face.GetWidth(), face.GetHeight(), gpWindowManager->screenBitmap,
              parentWindow->x + x, parentWindow->y + y, false);
}

i32 THDButton::CaptionHeight()
{
    return HDTextNumber("LC_SmallerFontSize") != 0 ? SMALLER_CAPTION_HEIGHT : CAPTION_HEIGHT;
}

bool THDButton::HasPlate()
{
    return HasInterfaceArt(kPlatePicture);
}
