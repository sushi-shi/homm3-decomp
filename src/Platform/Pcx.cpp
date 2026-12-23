// The five calls of the Victor image library with which the game reads a
// loose PCX picture of its data folder (vendor/victor-4.11/pcx.h). Victor
// itself is written on Windows' files and bitmaps. The kinds of picture
// the game can use are read here: 256 colors, and 24-bit RGB, which
// becomes blue, green, red as in a Windows bitmap.
//
//     file      | header | one long run of packed rows | 12, 256 x R G B |
//     a row     bytesPerLine of each plane, runs may cross rows
//     in memory the bottom row first, until flipimage
#include "pcx.h"

#include "Files.h"
#include "Host.h"
#include "Platform/File.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

enum { kOk = 0, kCannotOpen = -4, kNotPcx = -16, kBadDepth = -26, kBadSize = -1 };
const std::size_t kHeaderBytes = 128;
const std::size_t kPaletteBytes = 769;

bool readWhole(const char* name, std::vector<unsigned char>& bytes)
{
    std::FILE* file = platform::openFile(name, "rb");
    if (!file)
        return false;
    unsigned char block[4096];
    std::size_t count;
    while ((count = std::fread(block, 1, sizeof(block), file)) > 0)
        bytes.insert(bytes.end(), block, block + count);
    bool good = !std::ferror(file);
    std::fclose(file);
    return good;
}

int word(const std::vector<unsigned char>& bytes, std::size_t at)
{
    return bytes[at] | (bytes[at + 1] << 8);
}

int parseHeader(const char* name, const std::vector<unsigned char>& bytes, PcxData& data)
{
    std::memset(&data, 0, sizeof(data));
    if (bytes.size() < kHeaderBytes || bytes[0] != 10 || bytes[2] != 1) {
        platform::host::report("PCX", "%s is not a PCX picture", name);
        return kNotPcx;
    }
    data.PCXvers = bytes[1];
    data.BPPixel = bytes[3];
    data.width = static_cast<unsigned>(word(bytes, 8) - word(bytes, 4) + 1);
    data.length = static_cast<unsigned>(word(bytes, 10) - word(bytes, 6) + 1);
    data.Nplanes = bytes[65];
    data.BytesPerLine = word(bytes, 66);
    data.PalInt = word(bytes, 68);
    data.vbitcount = data.BPPixel * data.Nplanes;
    if (word(bytes, 8) < word(bytes, 4) || word(bytes, 10) < word(bytes, 6)
        || data.BPPixel != 8 || (data.Nplanes != 1 && data.Nplanes != 3)
        || static_cast<unsigned>(data.BytesPerLine) < data.width) {
        platform::host::report("PCX", "%s: %ux%u with %d planes of %d bits cannot be read", name,
                               data.width, data.length, data.Nplanes, data.BPPixel);
        return kNotPcx;
    }
    return kOk;
}

// Unpacks the pictures's rows, of all planes, into rows; what a short
// file lacks stays 0.
bool unpack(const std::vector<unsigned char>& bytes, std::vector<unsigned char>& rows)
{
    std::size_t in = kHeaderBytes;
    std::size_t out = 0;
    while (out < rows.size() && in < bytes.size()) {
        std::size_t run = 1;
        unsigned char value = bytes[in++];
        if (value > 0xc0) {
            run = value & 0x3f;
            if (in == bytes.size())
                break;
            value = bytes[in++];
        }
        for (; run && out < rows.size(); --run)
            rows[out++] = value;
    }
    return out == rows.size();
}

// The 256 colors at the file's end, or the header's 16 without them. A
// picture of another version keeps allocimage's shades of gray.
void readPalette(const std::vector<unsigned char>& bytes, int version, RGBQUAD* palette)
{
    if (version != 5 && version != 2)
        return;
    std::size_t colors = 256;
    std::size_t at = bytes.size() - std::min(bytes.size(), kPaletteBytes);
    if (bytes.size() < kHeaderBytes + kPaletteBytes || bytes[at] != 12) {
        colors = 16;
        at = 15;
    }
    for (std::size_t i = 0; i < colors; ++i) {
        const unsigned char* color = &bytes[at + 1 + i * 3];
        palette[i] = { color[2], color[1], color[0], 0 };
    }
}

}

int pcxinfo(const char* name, PcxData* data)
{
    std::vector<unsigned char> bytes;
    if (!readWhole(name, bytes)) {
        platform::host::report("PCX", "%s cannot be read", name);
        return kCannotOpen;
    }
    return parseHeader(name, bytes, *data);
}

int allocimage(imgdes* image, int width, int length, int bitsPerPixel)
{
    std::memset(image, 0, sizeof(*image));
    if (bitsPerPixel != 8 && bitsPerPixel != 24)
        return kBadDepth;
    if (width <= 0 || length <= 0)
        return kBadSize;
    image->buffwidth = (static_cast<unsigned>(bitsPerPixel) * width + 31) / 32 * 4;
    image->ibuff = new unsigned char[static_cast<std::size_t>(image->buffwidth) * length]();
    image->palette = new RGBQUAD[256];
    for (int i = 0; i < 256; ++i) {
        unsigned char shade = static_cast<unsigned char>(i);
        image->palette[i] = { shade, shade, shade, 0 };
    }
    image->colors = bitsPerPixel == 8 ? 256 : 0;
    image->endx = static_cast<unsigned>(width) - 1;
    image->endy = static_cast<unsigned>(length) - 1;
    return kOk;
}

int loadpcx(const char* name, imgdes* image)
{
    std::vector<unsigned char> bytes;
    PcxData data;
    if (!readWhole(name, bytes)) {
        platform::host::report("PCX", "%s cannot be read", name);
        return kCannotOpen;
    }
    int status = parseHeader(name, bytes, data);
    if (status != kOk)
        return status;
    if (!image->ibuff || data.width != image->endx + 1 || data.length != image->endy + 1
        || (data.Nplanes == 1) != (image->colors == 256)) {
        platform::host::report("PCX", "%s does not fit its image", name);
        return kBadSize;
    }
    std::size_t line = static_cast<std::size_t>(data.BytesPerLine);
    std::vector<unsigned char> rows(line * static_cast<std::size_t>(data.Nplanes) * data.length);
    if (!unpack(bytes, rows))
        platform::host::log("%s ends before its last row", name);
    for (std::size_t y = 0; y < data.length; ++y) {
        const unsigned char* in = &rows[y * line * static_cast<std::size_t>(data.Nplanes)];
        unsigned char* out = image->ibuff + (data.length - 1 - y) * image->buffwidth;
        if (data.Nplanes == 1) {
            std::memcpy(out, in, data.width);
            continue;
        }
        for (std::size_t x = 0; x < data.width; ++x) {
            out[x * 3] = in[line * 2 + x];
            out[x * 3 + 1] = in[line + x];
            out[x * 3 + 2] = in[x];
        }
    }
    if (data.Nplanes == 1)
        readPalette(bytes, data.PCXvers, image->palette);
    return kOk;
}

// The game flips an image onto itself.
int flipimage(imgdes* source, imgdes* target)
{
    if (source != target) {
        platform::host::report("flipimage", "two images");
        return kBadSize;
    }
    if (!source->ibuff)
        return kBadSize;
    unsigned rows = source->endy + 1;
    for (unsigned y = 0; y < rows / 2; ++y) {
        unsigned char* row = source->ibuff + static_cast<std::size_t>(y) * source->buffwidth;
        std::swap_ranges(row, row + source->buffwidth,
                         source->ibuff + static_cast<std::size_t>(rows - 1 - y) * source->buffwidth);
    }
    return kOk;
}

void freeimage(imgdes* image)
{
    delete[] image->ibuff;
    delete[] image->palette;
    std::memset(image, 0, sizeof(*image));
}
