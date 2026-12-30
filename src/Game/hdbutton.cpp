#include "platform.h"
#include <string.h>

#include <string>
#include <vector>

#include "hdbutton.h"

#include "bitmap816.h"
#include "canvas.h"
#include "hdoptions.h"
#include "hdtext.h"
#include "resourcemanager.h"
#include "window.h"
#include "winmgr.h"

namespace {
const char kPlatePicture[] = "GldBtn.pcx";
enum { PLATE_EDGE = 4 };

// The room of the caption inside the plate.
enum { CAPTION_MARGIN = 6 };

// What the VC6 headers lack: a font for this program alone (Windows 2000),
// and letters with ClearType at their natural widths (Windows XP).
typedef int (WINAPI* TAddFontResourceEx)(LPCSTR, DWORD, PVOID);
const DWORD kPrivateFont = 0x10;
const DWORD kClearTypeNaturalQuality = 6;

// Install a font file of the edition's Common folder while the game runs.
bool InstallFont(const char* fileName)
{
    const TAddFontResourceEx addFontResource = reinterpret_cast<TAddFontResourceEx>(
        GetProcAddress(GetModuleHandleA("gdi32.dll"), "AddFontResourceExA"));
    if (!addFontResource)
        return false;
    const std::string path = gHDOptions.DataPath("Common\\") + fileName;
    return addFontResource(path.c_str(), kPrivateFont, NULL) != 0;
}

const char* TextFaceName()
{
    static const bool installed = InstallFont("ncs75.otf");
    return installed ? "NewCenturySchoolbookC" : "Times New Roman";
}

// NULL without the edition's symbols.
const char* SymbolFaceName()
{
    static const bool installed = InstallFont("icons.otf");
    return installed ? "icons" : NULL;
}

// A 32-bit picture, 0x00RRGGBB from the top row down, that Windows can
// write on.
class TWritingPlane {
public:
    TWritingPlane(i32 width, i32 height);
    ~TWritingPlane();

    // False when Windows has no memory left for the picture.
    bool Ready() const { return m_pixels != NULL; }
    u32* Row(i32 y) { return m_pixels + y * m_width; }
    void Write(const std::vector<wchar_t>& text, HFONT font, i32 left, i32 top,
               i32 width, i32 height, COLORREF color);

private:
    HDC m_dc;
    HBITMAP m_bitmap;
    HGDIOBJ m_formerBitmap;
    u32* m_pixels;
    i32 m_width;
};

TWritingPlane::TWritingPlane(i32 width, i32 height)
    : m_dc(CreateCompatibleDC(NULL)), m_bitmap(NULL), m_formerBitmap(NULL),
      m_pixels(NULL), m_width(width)
{
    if (!m_dc)
        return;
    BITMAPINFO info;
    memset(&info, 0, sizeof(info));
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = kPixel32Bits;
    info.bmiHeader.biCompression = BI_RGB;
    void* memory = NULL;
    m_bitmap = CreateDIBSection(m_dc, &info, DIB_RGB_COLORS, &memory, NULL, 0);
    if (!m_bitmap)
        return;
    m_formerBitmap = SelectObject(m_dc, m_bitmap);
    SetBkMode(m_dc, TRANSPARENT);
    m_pixels = static_cast<u32*>(memory);
}

TWritingPlane::~TWritingPlane()
{
    if (m_bitmap) {
        SelectObject(m_dc, m_formerBitmap);
        DeleteObject(m_bitmap);
    }
    if (m_dc)
        DeleteDC(m_dc);
}

// The text in the middle of the rectangle, on several lines when it is too
// long for one.
void TWritingPlane::Write(const std::vector<wchar_t>& text, HFONT font, i32 left,
                          i32 top, i32 width, i32 height, COLORREF color)
{
    const UINT format = DT_CENTER | DT_VCENTER | DT_WORDBREAK | DT_NOPREFIX | DT_EDITCONTROL;
    const i32 length = static_cast<i32>(text.size());
    if (length == 0)
        return;
    const HGDIOBJ formerFont = SelectObject(m_dc, font);
    SetTextColor(m_dc, color);
    RECT room;
    SetRect(&room, left, top, left + width, top + height);
    DrawTextW(m_dc, &text[0], length, &room, format | DT_CALCRECT);
    const i32 textHeight = room.bottom - room.top;
    const i32 textTop = top + (height - textHeight) / 2;
    SetRect(&room, left, textTop, left + width, textTop + textHeight);
    DrawTextW(m_dc, &text[0], length, &room, format);
    GdiFlush();
    SelectObject(m_dc, formerFont);
}

// The edition's texts are in the code page of its language file.
std::vector<wchar_t> ToUnicode(const char* text)
{
    const i32 size = static_cast<i32>(strlen(text));
    std::vector<wchar_t> wide(size);
    if (size > 0)
        wide.resize(MultiByteToWideChar(static_cast<UINT>(HDTextCodePage()), MB_PRECOMPOSED,
                                        text, size, &wide[0], size));
    return wide;
}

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

// Light letters one pixel to the right and down, then dark ones; small
// letters are written twice, which hardens their smoothed edges.
void WriteCaption(TWritingPlane& plane, i32 width, i32 height, const char* caption,
                  THDButton::EFace face, i32 captionHeight)
{
    const char* faceName = TextFaceName();
    DWORD charset = RUSSIAN_CHARSET;
    if (face == THDButton::SYMBOL_FACE) {
        if (SymbolFaceName()) {
            faceName = SymbolFaceName();
            charset = ANSI_CHARSET;
        } else {
            caption = "X";
        }
    }
    const HFONT font = CreateFontA(captionHeight, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                   charset, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                   kClearTypeNaturalQuality, DEFAULT_PITCH, faceName);
    if (!font)
        return;
    const std::vector<wchar_t> text = ToUnicode(caption);
    const COLORREF lightEdge = RGB(240, 240, 232);
    const COLORREF softInk = RGB(35, 35, 35);
    const COLORREF ink = RGB(0, 0, 0);
    const i32 smallLetters = 20;
    const i32 margin = CAPTION_MARGIN;
    const i32 roomWidth = width - 2 * margin;
    const i32 roomHeight = height - 2 * margin;
    plane.Write(text, font, margin + 1, margin + 1, roomWidth, roomHeight, lightEdge);
    if (captionHeight <= smallLetters)
        plane.Write(text, font, margin, margin, roomWidth, roomHeight, softInk);
    plane.Write(text, font, margin, margin, roomWidth, roomHeight, ink);
    DeleteObject(font);
}

// Every channel at so many 256ths.
u32 Shade(u32 color, u32 level)
{
    return MakePixel32(RedOfPixel32(color) * level >> 8, GreenOfPixel32(color) * level >> 8,
                       BlueOfPixel32(color) * level >> 8);
}

// The pressed button: darker, a dark line along the inside of the edge and
// a black one on it.
void PressPlate(TWritingPlane& plane, i32 width, i32 height)
{
    const u32 pressed = 155;
    const u32 line = 100;
    i32 x;
    i32 y;
    for (y = 0; y < height; ++y) {
        for (x = 0; x < width; ++x)
            plane.Row(y)[x] = Shade(plane.Row(y)[x], pressed);
    }
    for (x = 1; x < width - 1; ++x) {
        plane.Row(1)[x] = Shade(plane.Row(1)[x], line);
        plane.Row(height - 2)[x] = Shade(plane.Row(height - 2)[x], line);
    }
    for (y = 1; y < height - 1; ++y) {
        plane.Row(y)[1] = Shade(plane.Row(y)[1], line);
        plane.Row(y)[width - 2] = Shade(plane.Row(y)[width - 2], line);
    }
    for (x = 0; x < width; ++x) {
        plane.Row(0)[x] = kBlackPixel;
        plane.Row(height - 1)[x] = kBlackPixel;
    }
    for (y = 0; y < height; ++y) {
        plane.Row(y)[0] = kBlackPixel;
        plane.Row(y)[width - 1] = kBlackPixel;
    }
}

void CopyPlane(TWritingPlane& plane, Bitmap16Bit& bitmap)
{
    for (i32 y = 0; y < bitmap.GetHeight(); ++y) {
        for (i32 x = 0; x < bitmap.GetWidth(); ++x)
            bitmap.SetColor(x, y, plane.Row(y)[x]);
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
    m_down.FillRect(0, 0, width, height, kBlackPixel);
    Bitmap816* picture = ResourceManager::GetBitmap816(kPlatePicture);
    if (picture) {
        DrawPlate(*picture, m_up);
        DrawPlate(*picture, m_down);
        ResourceManager::Dispose(picture);
    }

    TWritingPlane plane(width, height);
    if (!plane.Ready())
        return;
    for (i32 row = 0; row < height; ++row) {
        for (i32 column = 0; column < width; ++column)
            plane.Row(row)[column] = m_up.GetColor(column, row);
    }
    WriteCaption(plane, width, height, caption, face, captionHeight);
    CopyPlane(plane, m_up);
    PressPlate(plane, width, height);
    CopyPlane(plane, m_down);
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
