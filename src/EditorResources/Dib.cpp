// A device-independent bitmap, which is a .bmp file without its first header:
//
//     +0   u32 40, the size of this header
//     +4   i32 width
//     +8   i32 height, of an icon and a cursor with the rows of their mask
//     +12  u16 1
//     +14  u16 bits of a pixel: 1, 4, 8 or 24
//     +16  u32 0, not packed
//     +32  u32 number of colors, or 0 for all that the bits can tell apart
//     +40  the colors: u8 blue, u8 green, u8 red, u8 0; none for 24 bits
//     then the rows, the lowest first, each filled up to four bytes
//
//          1 bit     7 6 5 4 3 2 1 0   a byte's highest bits are the
//          pixel     0 1 2 3 4 5 6 7   leftmost pixels
//          4 bits    [  0  ] [  1  ]
//          24 bits   blue, green, red
//
//     then of an icon and a cursor the mask, in rows of one bit a pixel
//
// Where the mask is set, Windows inverts the screen by the picture's color.
// Black leaves the screen as it is, and no picture of the editors has more
// than a nearly black color there, so such a pixel is transparent.
#include "Dib.h"

#include "Reader.h"

#include <algorithm>
#include <array>
#include <string>

namespace editorresources {
namespace {

enum class Shape { Plain, Masked };

u32 colorOf(const u8* blueGreenRed)
{
    return kOpaque | static_cast<u32>(blueGreenRed[0]) << 16 | static_cast<u32>(blueGreenRed[1]) << 8
           | blueGreenRed[2];
}

// Rows of pixels in a file, the lowest first, all of them there.
class Rows {
public:
    Rows(const Reader& file, u64 at, i32 width, i32 height, i32 bits)
        : m_bits(bits), m_height(height), m_stride((static_cast<u64>(width) * bits + 31) / 32 * 4),
          m_bytes(file.range(at, m_stride * height))
    {
    }

    size_t size() const { return m_bytes.size; }

    // Counted from the top left.
    const u8* byteOf(i32 x, i32 y) const
    {
        return m_bytes.first + static_cast<size_t>(m_stride) * (m_height - 1 - y)
               + static_cast<size_t>(x) * m_bits / 8;
    }
    // Of 1, 4 or 8 bits.
    u32 valueAt(i32 x, i32 y) const
    {
        const i32 below = 8 - m_bits - x * m_bits % 8;
        return *byteOf(x, y) >> below & ((1 << m_bits) - 1);
    }

private:
    i32 m_bits;
    i32 m_height;
    u64 m_stride;
    Bytes m_bytes;
};

IconSize readDib(Bytes bytes, Shape shape)
{
    const Reader dib(bytes);
    if (dib.u32At(0) != 40)
        throw Damaged("has a picture header of another kind");
    const i32 width = dib.i32At(4);
    const i32 rows = dib.i32At(8);
    const i32 height = shape == Shape::Masked ? rows / 2 : rows;
    // Far more than any resource, and little enough to count with.
    const i32 most = 0x4000;
    if (width < 1 || width > most || height < 1 || height > most)
        throw Damaged("has a size of " + std::to_string(width) + " by " + std::to_string(rows));
    const i32 bits = dib.u16At(14);
    if (bits != 1 && bits != 4 && bits != 8 && bits != 24)
        throw Damaged("has " + std::to_string(bits) + " bits a pixel");
    if (dib.u32At(16) != 0)
        throw Damaged("is packed");

    // A pixel can name a color that the file leaves out: that is black.
    std::array<u32, 256> colors;
    colors.fill(kOpaque);
    const u32 all = bits == 24 ? 0 : 1u << bits;
    const u32 given = dib.u32At(32);
    const u32 count = given ? given : all;
    if (count > colors.size())
        throw Damaged("has " + std::to_string(count) + " colors");
    for (u32 i = 0; i < count; ++i)
        colors[i] = colorOf(dib.range(40 + 4 * i, 4).first);

    const Rows pixels(dib, 40 + 4 * count, width, height, bits);
    IconSize result = { { width, height, std::vector<u32>(static_cast<size_t>(width) * height) }, bits };
    u32* pixel = result.picture.pixels.data();
    for (i32 y = 0; y < height; ++y) {
        for (i32 x = 0; x < width; ++x)
            *pixel++ = bits == 24 ? colorOf(pixels.byteOf(x, y)) : colors[pixels.valueAt(x, y)];
    }
    if (shape == Shape::Masked) {
        const Rows mask(dib, 40 + 4 * count + pixels.size(), width, height, 1);
        pixel = result.picture.pixels.data();
        for (i32 y = 0; y < height; ++y) {
            for (i32 x = 0; x < width; ++x, ++pixel) {
                if (mask.valueAt(x, y))
                    *pixel = 0;
            }
        }
    }
    return result;
}

}

Picture readBitmap(Bytes dib)
{
    return readDib(dib, Shape::Plain).picture;
}

IconSize readIcon(Bytes dib)
{
    return readDib(dib, Shape::Masked);
}

Cursor readCursor(Bytes cursor)
{
    const Reader reader(cursor);
    const i32 x = reader.u16At(0);
    const i32 y = reader.u16At(2);
    return { readDib(reader.range(4, reader.size() - 4), Shape::Masked).picture, x, y };
}

void makeTransparent(Picture& picture, u32 color)
{
    std::replace(picture.pixels.begin(), picture.pixels.end(), color, 0u);
}

}
