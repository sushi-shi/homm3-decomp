#include <assert.h>
#include <limits>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "bitmap16.h"

#include "bitmap816.h"
#include "drawprobe.h"
#include "hsv.h"
#include "pcx.h"

// SetPixelFormat supplies these masks for the current display mode.
u32 Bitmap16Bit::green_mask;
u32 Bitmap16Bit::blue_mask;
u32 Bitmap16Bit::red_mask;
bool Bitmap16Bit::marginsOpen = false;

// The bias puts the rounded integer in the low 32 bits of the double.
static i32 ftol(double d)
{
    const u32 magic = 0x59c00000;
    d += *static_cast<const float*>(static_cast<const void*>(&magic));
    return *static_cast<i32*>(static_cast<void*>(&d));
}

// Windows owns a heap buffer.
Bitmap16Bit::Bitmap16Bit(i32 w, i32 h)
    : resource(NULL, RType_null),
      ImageSize(w * h * 2), Width(w), Height(h), Pitch(w * 2), Margin(0)
{
    DataSize = ImageSize;

    if (w && h) {
        map = new u16[DataSize / 2];
        referenced = false;
    } else {
        map = NULL;
    }
}

Bitmap16Bit::Bitmap16Bit(const char* name, i32 w, i32 h)
    : resource(name, RType_bitmap16),
      ImageSize(w * h * 2), Width(w), Height(h), Pitch(w * 2),
      referenced(false), Margin(0)
{
    assert(w >= 0);
    assert(h >= 0);
    DataSize = ImageSize;

    if (w > 0 && h > 0)
        map = new u16[DataSize / 2];
    else
        map = NULL;
}

Bitmap16Bit::Bitmap16Bit(const char* name, i32 w, i32 h,
                         const u16* data, i32 size)
    : resource(name, RType_bitmap16),
      ImageSize(w * h * 2), Width(w), Height(h), Pitch(w * 2), Margin(0)
{
    DataSize = size ? size : ImageSize;
    map = new u16[DataSize / 2];
    if (map)
        memcpy(map, data, DataSize);
    referenced = false;
}

Bitmap16Bit::Bitmap16Bit(const char* name, const char* path)
    : resource(name, RType_bitmap16),
      DataSize(0), ImageSize(0), Width(0), Height(0), Pitch(0), map(NULL), Margin(0)
{
    char fileName[_MAX_PATH + 1];
    strcpy(fileName, path);
    strcat(fileName, name);
    importPCXFile(fileName);
    referenced = false;
}

Bitmap16Bit::~Bitmap16Bit()
{
    if (map && !referenced)
        delete[] map;
}

// The two 16-bit formats share the same blue bits.
//
//   1555    A RRRRR GGGGG BBBBB
//   0565    RRRRR GGGGGG BBBBB
//   8888    A0000000 RRRRR000 GGGGG000 BBBBB000   (from 1555)
u32 color1555to8888(u16 color)
{
    u32 result = (color & 0x8000) << 16;
    result |= (color & 0x7c00) << 9;
    result |= (color & 0x3e0) << 6;
    result |= (color & 0x1f) << 3;
    return result;
}

u32 color0565to8888(u16 color)
{
    u32 result = (color & 0xf800) << 8;
    result |= (color & 0x7e0) << 5;
    result |= (color & 0x1f) << 3;
    return result;
}

u16 color8888to1555(u32 color)
{
    u32 result = (color & 0xf8) >> 3;
    result |= (color & 0xf800) >> 6;
    result |= (color & 0xf80000) >> 9;
    result |= (color & 0x80000000) >> 16;
    return static_cast<u16>(result);
}

u16 color8888to0565(u32 color)
{
    u32 result = (color & 0xf8) >> 3;
    result |= (color & 0xfc00) >> 5;
    result |= (color & 0xf80000) >> 8;
    return static_cast<u16>(result);
}

void Bitmap16Bit::Remap(i32 old_green_bits)
{
    if (old_green_bits == BITMAP_GREEN_BITS_565)
        assert(green_mask != 0x7e0);
    else
        assert(green_mask == 0x7e0);

    for (i32 col = 0; col < Width; col++) {
        for (i32 row = 0; row < Height; row++) {
            u16* pixel = GetMap(col, row);
            u32 color;
            if (old_green_bits == BITMAP_GREEN_BITS_565) {
                color = color0565to8888(*pixel);
                *pixel = color8888to1555(color);
            } else {
                color = color1555to8888(*pixel);
                *pixel = color8888to0565(color);
            }
        }
    }
}

i32 Bitmap16Bit::get_memory_usage() const
{
    return sizeof(*this) + DataSize;
}

void Bitmap16Bit::import(i32 w, i32 h, const u16* data, i32 size)
{
    clear();
    Width = w;
    Height = h;
    Pitch = w * 2;
    ImageSize = w * h * 2;
    DataSize = size ? size : ImageSize;
    map = new u16[DataSize / 2];
    if (map)
        memcpy(map, data, DataSize);
    referenced = false;
}

void Bitmap16Bit::reference(i32 w, i32 h, i32 pitch, u16* data)
{
    clear();
    Width = w;
    Height = h;
    Pitch = pitch;
    ImageSize = w * h * 2;
    DataSize = ImageSize;
    map = data;
    referenced = true;
    Margin = 0;
}

void Bitmap16Bit::referenceScreen(i32 w, i32 h, i32 pitch, u16* data, i32 margin)
{
    reference(w - 2 * margin, h, pitch, data + margin);
    Margin = margin;
}

// A borrowed buffer stays with its owner.
void Bitmap16Bit::clear()
{
    Width = 0;
    Height = 0;
    DataSize = 0;
    ImageSize = 0;
    if (map) {
        if (!referenced)
            delete[] map;
        map = NULL;
        referenced = false;
    }
}

i32 Bitmap16Bit::importPCXFile(const char* filename)
{
    imgdes pcxfile;
    i32 result;
    PcxData pdat;

    result = pcxinfo(filename, &pdat);
    if (result)
        return 1;

    Width = pdat.width;
    Height = pdat.length;
    Pitch = pdat.width * 2;
    ImageSize = Width * Height * 2;
    DataSize = ImageSize;
    map = new u16[DataSize / 2];
    if (!map)
        return 2;

    result = allocimage(&pcxfile, pdat.width, pdat.length,
                        pdat.BPPixel * pdat.Nplanes);
    result = loadpcx(filename, &pcxfile);
    result = flipimage(&pcxfile, &pcxfile);
    for (i32 y = 0; y < Height; ++y) {
        // Retail bug: Advance by Width bytes while copying Width words.
        // Adjacent rows overlap by half a scanline.
        u8* src = pcxfile.ibuff + y * pcxfile.buffwidth;
        u8* dst = reinterpret_cast<u8*>(map) + y * Width;
        memcpy(dst, src, Width * sizeof(u16));
    }
    freeimage(&pcxfile);
    return 0;
}

// Clip against the destination. At the left and top edges, skip the
// corresponding source pixels.
void Bitmap16Bit::Draw(i32 sx, i32 sy, i32 sw, i32 sh,
                       u16* dst, i32 dx, i32 dy, i32 dw,
                       i32 dh, i32 dpitch, bool alpha) const
{
    if (dx < 0) {
        sx += -dx;
        sw -= -dx;
        dx = 0;
    }
    if (dy < 0) {
        sy += -dy;
        sh -= -dy;
        dy = 0;
    }
    if (dx + sw > dw)
        sw = dw - dx;
    if (dy + sh > dh)
        sh = dh - dy;
    if (sw <= 0 || sh <= 0)
        return;

    const u16* src = GetMap(sx, sy);
    dst = reinterpret_cast<u16*>(
        reinterpret_cast<u8*>(dst) + dy * dpitch
        + dx * sizeof(u16));

    // With alpha enabled, pixel value 1 leaves the destination intact.
    if (alpha) {
        for (i32 row = 0; row < sh; ++row) {
            u16* out = dst;
            const u16* in = src;
            for (i32 col = 0; col < sw; ++col) {
                if (*in != static_cast<u16>(alpha))
                    *out = *in;
                ++in;
                ++out;
            }
            src = reinterpret_cast<const u16*>(
                reinterpret_cast<const u8*>(src) + Pitch);
            dst = reinterpret_cast<u16*>(
                reinterpret_cast<u8*>(dst) + dpitch);
        }
    } else {
        for (i32 row = 0; row < sh; ++row) {
            memcpy(dst, src, sw * sizeof(u16));
            src = reinterpret_cast<const u16*>(
                reinterpret_cast<const u8*>(src) + Pitch);
            dst = reinterpret_cast<u16*>(
                reinterpret_cast<u8*>(dst) + dpitch);
        }
    }
}

// A negative source origin leaves the leading destination pixels alone.
void Bitmap16Bit::Grab(const u16* src, i32 sx, i32 sy,
                       i32 sw, i32 sh, i32 spitch)
{
    i32 dx = 0;
    i32 dy = 0;
    i32 w = Width;
    i32 h = Height;

    if (sx < 0) {
        dx += -sx;
        w -= -sx;
        sx = 0;
    }
    if (sy < 0) {
        dy += -sy;
        h -= -sy;
        sy = 0;
    }
    if (w > sw - sx)
        w = sw - sx;
    if (h > sh - sy)
        h = sh - sy;

    if (w <= 0 || h <= 0)
        return;

    u8* dst = reinterpret_cast<u8*>(GetMap(dx, dy));
    const u8* source = reinterpret_cast<const u8*>(src)
                                + sy * spitch + sx * sizeof(u16);
    for (i32 row = 0; row < h; ++row) {
        memcpy(dst, source, w * sizeof(u16));
        dst += Pitch;
        source += spitch;
    }
}

// The rectangle operations clip the right and bottom edges only.
// The final row advance can leave an unused pointer beyond the bitmap.
void Bitmap16Bit::FillRect(i32 x, i32 y, i32 w, i32 h, u16 color)
{
    if (w > Width + GetMargin() - x)
        w = Width + GetMargin() - x;
    if (h > Height - y)
        h = Height - y;
    if (!w || !h)
        return;

    u16* dst = GetMap(x, y);
    for (i32 row = 0; row < h; ++row) {
        u16* pixel = dst;
        for (i32 col = 0; col < w; ++col)
            *pixel++ = color;
        dst = reinterpret_cast<u16*>(
            reinterpret_cast<u8*>(dst) + Pitch);
    }
}

// Only the first and last pixels of an interior row belong to the frame.
void Bitmap16Bit::FrameRect(i32 x, i32 y, i32 w, i32 h,
                            u16 color)
{
    if (w > Width + GetMargin() - x)
        w = Width + GetMargin() - x;
    if (h > Height - y)
        h = Height - y;
    if (!w || !h)
        return;

    u16* dst = GetMap(x, y);
    for (i32 row = 0; row < h; ++row) {
        u16* pixel = dst;
        if (row == 0 || row == h - 1) {
            for (i32 col = 0; col < w; ++col)
                *pixel++ = color;
        } else {
            pixel[0] = color;
            pixel[w - 1] = color;
        }
        dst = reinterpret_cast<u16*>(
            reinterpret_cast<u8*>(dst) + Pitch);
    }
}

// Halve the three channels together.
void Bitmap16Bit::Darken(i32 x, i32 y, i32 w, i32 h)
{
    if (w > Width + GetMargin() - x)
        w = Width + GetMargin() - x;
    if (h > Height - y)
        h = Height - y;

    if (!w || !h)
        return;
    HOMM3_PROBE_DIMMING(PROBE_SHADOW, 0, this, x, y, w, h);

    u32 shift_mask =
        (Bitmap16Bit::red_mask & (Bitmap16Bit::red_mask >> 1))
        | (Bitmap16Bit::green_mask & (Bitmap16Bit::green_mask >> 1))
        | (Bitmap16Bit::blue_mask & (Bitmap16Bit::blue_mask >> 1));
    u16* row = GetMap(x, y);

    for (i32 iy = 0; iy < h; ++iy) {
        u16* pixel = row;
        for (i32 ix = 0; ix < w; ++ix) {
            *pixel = static_cast<u16>(
                (*pixel >> 1) & shift_mask);
            ++pixel;
        }

        row = reinterpret_cast<u16*>(
            reinterpret_cast<u8*>(row) + Pitch);
    }
}

// Darken where the mask is nonzero. Its first row uses the stored pitch,
// but Bitmap816::GetPitch advances subsequent rows by the image width.
void Bitmap16Bit::Darken(i32 x, i32 y, i32 w, i32 h, Bitmap816* mask,
                         i32 sx, i32 sy)
{
    if (w > Width + GetMargin() - x)
        w = Width + GetMargin() - x;
    if (h > Height - y)
        h = Height - y;

    if (!w || !h)
        return;
    HOMM3_PROBE_DIMMING(PROBE_SHADOW, mask, this, x, y, w, h);

    u32 shift_mask =
        (Bitmap16Bit::red_mask & (Bitmap16Bit::red_mask >> 1))
        | (Bitmap16Bit::green_mask & (Bitmap16Bit::green_mask >> 1))
        | (Bitmap16Bit::blue_mask & (Bitmap16Bit::blue_mask >> 1));
    u8* maskRow = mask->GetMap(sx, sy);
    u16* row = GetMap(x, y);

    for (i32 iy = 0; iy < h; ++iy) {
        u8* maskPixel = maskRow;
        u16* pixel = row;
        for (i32 ix = 0; ix < w; ++ix) {
            if (*maskPixel) {
                *pixel = static_cast<u16>(
                    (*pixel >> 1) & shift_mask);
            }
            ++maskPixel;
            ++pixel;
        }
        maskRow += mask->GetPitch();
        row = reinterpret_cast<u16*>(
            reinterpret_cast<u8*>(row) + Pitch);
    }
}

void Bitmap16Bit::Colorize(i32 x, i32 y, i32 width, i32 height,
                           u16 color)
{
    float redLevel = static_cast<float>(color & Bitmap16Bit::red_mask)
                       / static_cast<float>(Bitmap16Bit::red_mask);
    float greenLevel = static_cast<float>(color & Bitmap16Bit::green_mask)
                        / static_cast<float>(Bitmap16Bit::green_mask);
    float blueLevel = static_cast<float>(color & Bitmap16Bit::blue_mask)
                      / static_cast<float>(Bitmap16Bit::blue_mask);

    float hue;
    float saturation;
    float min;
    float max;

    max = redLevel > greenLevel ? redLevel : greenLevel;
    if (max < blueLevel)
        max = blueLevel;

    min = redLevel > greenLevel ? greenLevel : redLevel;
    if (min > blueLevel)
        min = blueLevel;

    // Only the hue and saturation carry over to the image.
    saturation = max != 0.0 ? (max - min) / max : 0.0f;

    if (saturation == 0.0) {
        hue = 0.0f;
    } else {
        float span = max - min;
        if (redLevel == max)
            hue = (greenLevel - blueLevel) / span;
        else if (greenLevel == max)
            hue = (blueLevel - redLevel) / span + 2.0f;
        else
            hue = (redLevel - greenLevel) / span + 4.0f;
        hue *= 60.0f;
        if (hue < 0.0)
            hue += 360.0f;
    }
    hue /= 360.0f;
    Colorize(x, y, width, height, hue, saturation);
}

// Keep each pixel's brightness while replacing its hue and saturation.
// Scale the packed channels to a common range before taking their maximum.
void Bitmap16Bit::Colorize(i32 x, i32 y, i32 w, i32 h, float hue,
                           float saturation)
{
    if (w > Width + GetMargin() - x)
        w = Width + GetMargin() - x;
    if (h > Height - y)
        h = Height - y;

    if (!w || !h)
        return;

    const u32 red_norm =
        std::numeric_limits<i32>::max() / Bitmap16Bit::red_mask;
    const u32 green_norm =
        std::numeric_limits<i32>::max() / Bitmap16Bit::green_mask;
    const u32 blue_norm =
        std::numeric_limits<i32>::max() / Bitmap16Bit::blue_mask;

    u16* row = GetMap(x, y);

    for (i32 i = 0; i < h; ++i) {
        u16* pixel = row;
        for (i32 j = 0; j < w; ++j) {
            u32 r =
                (*pixel & Bitmap16Bit::red_mask) * red_norm;
            u32 g =
                (*pixel & Bitmap16Bit::green_mask) * green_norm;
            u32 b =
                (*pixel & Bitmap16Bit::blue_mask) * blue_norm;

            const float v = static_cast<float>(__max(__max(r, g), b));
            const float f =
                static_cast<float>(fmod(hue * 6.0f, 1.0));
            const float p = v * (1.0f - saturation);
            const float q = v * (1.0f - saturation * f);
            const float t = v * (1.0f - saturation * (1.0f - f));

            switch (static_cast<i32>(hue * 6.0f)) {
            case HSV_RED_SECTOR:
                r = ftol(v);
                g = ftol(t);
                b = ftol(p);
                break;
            case HSV_YELLOW_SECTOR:
                r = ftol(q);
                g = ftol(v);
                b = ftol(p);
                break;
            case HSV_GREEN_SECTOR:
                r = ftol(p);
                g = ftol(v);
                b = ftol(t);
                break;
            case HSV_CYAN_SECTOR:
                r = ftol(p);
                g = ftol(q);
                b = ftol(v);
                break;
            case HSV_BLUE_SECTOR:
                r = ftol(t);
                g = ftol(p);
                b = ftol(v);
                break;
            case HSV_MAGENTA_SECTOR:
                r = ftol(v);
                g = ftol(p);
                b = ftol(q);
                break;
            }

            *pixel = static_cast<u16>(
                ((r / red_norm) & Bitmap16Bit::red_mask)
                | ((g / green_norm) & Bitmap16Bit::green_mask)
                | ((b / blue_norm) & Bitmap16Bit::blue_mask));
            ++pixel;
        }
        row = reinterpret_cast<u16*>(
            reinterpret_cast<u8*>(row) + Pitch);
    }
}

void Bitmap16Bit::Gray(i32 x, i32 y, i32 w, i32 h)
{
    if (w > Width + GetMargin() - x)
        w = Width + GetMargin() - x;
    if (h > Height - y)
        h = Height - y;
    if (!w || !h)
        return;

    const u32 red_norm = std::numeric_limits<i32>::max() / Bitmap16Bit::red_mask;
    const u32 green_norm = std::numeric_limits<i32>::max() / Bitmap16Bit::green_mask;
    const u32 blue_norm = std::numeric_limits<i32>::max() / Bitmap16Bit::blue_mask;
    u16* row = GetMap(x, y);
    for (i32 i = 0; i < h; ++i) {
        u16* pixel = row;
        for (i32 j = 0; j < w; ++j) {
            u32 r = (*pixel & Bitmap16Bit::red_mask) * red_norm;
            u32 g = (*pixel & Bitmap16Bit::green_mask) * green_norm;
            u32 b = (*pixel & Bitmap16Bit::blue_mask) * blue_norm;
            u32 gray = __max(__max(r, g), b);
            *pixel = static_cast<u16>(
                ((gray / red_norm) & Bitmap16Bit::red_mask) |
                ((gray / green_norm) & Bitmap16Bit::green_mask) |
                ((gray / blue_norm) & Bitmap16Bit::blue_mask));
            ++pixel;
        }
        row = reinterpret_cast<u16*>(
            reinterpret_cast<u8*>(row) + Pitch);
    }
}

// Average the four neighbors in each direction, skipping the center and
// any samples beyond the source edges.
//
//     #
//     #
//     #
//     #
// ####.####   . = center, # = sample
//     #
//     #
//     #
//     #
void Bitmap16Bit::GrabAndBlur(const Bitmap16Bit* src, i32 sx, i32 sy)
{
    i32 w = Width;
    i32 h = Height;
    i32 sw = src->GetWidth();
    i32 sh = src->GetHeight();
    i32 sp = src->GetPitch();
    if (w > sw - sx)
        w = sw - sx;
    if (h > sh - sy)
        h = sh - sy;

    u16* dst_row = map;
    const u16* src_row = src->GetMap(sx, sy);
    for (i32 y = 0; y < h; ++y) {
        u16* d = dst_row;
        const u16* s = src_row;
        for (i32 x = 0; x < w; ++x) {
            u32 r = 0;
            u32 g = 0;
            u32 b = 0;
            i32 spp = sp / 2;
            if (sx + x >= 4 && sx + x < sw - 4 &&
                sy + y >= 4 && sy + y < sh - 4) {
                u16 color;
                color = s[-4];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[-3];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[-2];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[-1];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[1];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[2];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[3];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[4];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = *(s - spp * 4);
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = *(s - spp * 3);
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = *(s - spp * 2);
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = *(s - spp);
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[spp];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[spp * 2];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[spp * 3];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[spp * 4];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                r = (r / 16) & Bitmap16Bit::red_mask;
                g = (g / 16) & Bitmap16Bit::green_mask;
                b = (b / 16) & Bitmap16Bit::blue_mask;
            } else {
                i32 count = 0;
                u16 color;
                if (sx + x - 4 >= 0) {
                    color = s[-4];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sx + x - 3 >= 0) {
                    color = s[-3];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sx + x - 2 >= 0) {
                    color = s[-2];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sx + x - 1 >= 0) {
                    color = s[-1];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sx + x + 1 < sw) {
                    color = s[1];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sx + x + 2 < sw) {
                    color = s[2];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sx + x + 3 < sw) {
                    color = s[3];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sx + x + 4 < sw) {
                    color = s[4];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sy + y - 4 >= 0) {
                    color = *(s - spp * 4);
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sy + y - 3 >= 0) {
                    color = *(s - spp * 3);
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sy + y - 2 >= 0) {
                    color = *(s - spp * 2);
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sy + y - 1 >= 0) {
                    color = *(s - spp);
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sy + y + 1 < sh) {
                    color = s[spp];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sy + y + 2 < sh) {
                    color = s[spp * 2];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sy + y + 3 < sh) {
                    color = s[spp * 3];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sy + y + 4 < sh) {
                    color = s[spp * 4];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                r = (r / count) & Bitmap16Bit::red_mask;
                g = (g / count) & Bitmap16Bit::green_mask;
                b = (b / count) & Bitmap16Bit::blue_mask;
            }
            *d++ = static_cast<u16>(r | g | b);
            ++s;
        }
        src_row = reinterpret_cast<const u16*>(
            reinterpret_cast<const u8*>(src_row) + sp);
        dst_row = reinterpret_cast<u16*>(
            reinterpret_cast<u8*>(dst_row) + Pitch);
    }
}
