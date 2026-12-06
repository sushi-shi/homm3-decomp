#include <assert.h>
#include <limits>
#include <string.h>

#include "cspriteframe.h"

#include "palette.h"
#include "pcx.h"

// Static mask storage, set by SetPixelFormat before sprite drawing.
unsigned short CSpriteFrame::div2mask;
unsigned short CSpriteFrame::div4mask;

// The TU initializer installs the general-RLE literal-run code.
static const unsigned char kGeneralRLEOpaqueRunCode =
    std::numeric_limits<unsigned char>::max();

// A file-static const unsigned int.
static const unsigned int kGeneralRLEMaxRunLength =
    std::numeric_limits<unsigned char>::max() + 1;

typedef unsigned int TGeneralRLEOffset;
typedef unsigned short TTilesetRLEOffset;
typedef unsigned short TAdvObjRLEOffset;

static const unsigned int kCellWidth = 32;

CSpriteFrame::CSpriteFrame()
    : resource(NULL, RType_null),
      DataSize(0), ImageSize(0), EncodingMethod(eEncodeRaw),
      Width(0), Height(0), CroppedWidth(0), CroppedHeight(0),
      CroppedX(0), CroppedY(0), Pitch(0), map(NULL)
{
}

CSpriteFrame::CSpriteFrame(const char* name, int w, int h,
                           unsigned char* data, int csize,
                           TEncodingMethod encoding)
    : resource(name, RType_sprite),
      ImageSize(w * h), EncodingMethod(encoding), Width(w), Height(h),
      CroppedWidth(w), CroppedHeight(h), CroppedX(0), CroppedY(0), Pitch(w)
{
    assert(csize >= 0);
    assert(encoding == eEncodeRaw || csize > 0);
    DataSize = csize ? csize : ImageSize;
    map = new unsigned char[DataSize];
    if (map)
        memcpy(map, data, DataSize);
}

CSpriteFrame::CSpriteFrame(const char* name, int w, int h,
                           unsigned char* data, int csize,
                           TEncodingMethod encoding,
                           int cw, int ch, int cx, int cy)
    : resource(name, RType_sprite),
      ImageSize(cw * ch), EncodingMethod(encoding), Width(w), Height(h),
      CroppedWidth(cw), CroppedHeight(ch), CroppedX(cx), CroppedY(cy),
      Pitch(cw)
{
    assert(csize >= 0);
    assert(encoding == eEncodeRaw || csize > 0);
    DataSize = csize ? csize : ImageSize;
    map = new unsigned char[DataSize];
    if (map)
        memcpy(map, data, DataSize);
}

CSpriteFrame::CSpriteFrame(const char* name, bool cropped)
    : resource(name, RType_sprite),
      DataSize(0), ImageSize(0), EncodingMethod(eEncodeRaw),
      Width(0), Height(0), CroppedWidth(0), CroppedHeight(0),
      CroppedX(0), CroppedY(0), Pitch(0), map(NULL)
{
    if (!cropped)
        importPCXFile(name);
    else
        importCroppedPCXFile(name);
}

CSpriteFrame::~CSpriteFrame()
{
    if (map)
        delete[] map;
}

// As in its destructor, the remaining map is always an owned byte
// allocation.
void CSpriteFrame::clear()
{
    Width = 0;
    Height = 0;
    CroppedWidth = 0;
    CroppedHeight = 0;
    CroppedX = 0;
    CroppedY = 0;
    Pitch = 0;
    DataSize = 0;
    ImageSize = 0;
    EncodingMethod = eEncodeRaw;
    if (map) {
        delete[] map;
        map = NULL;
    }
}

void CSpriteFrame::SetPixelFormat(unsigned rmask, unsigned gmask,
                                  unsigned bmask)
{
    int i;
    int rBits = 0;
    int gBits = 0;
    int bBits = 0;
    for (i = 0; i < 16; i++)
        if (rmask & (1 << i))
            rBits++;
    for (i = 0; i < 16; i++)
        if (gmask & (1 << i))
            gBits++;
    for (i = 0; i < 16; i++)
        if (bmask & (1 << i))
            bBits++;

    div2mask = ((((1 << rBits) - 1) / 2) << (gBits + bBits))
        | ((((1 << gBits) - 1) / 2) << bBits)
        | (((1 << bBits) - 1) / 2);
    div4mask = ((((1 << rBits) - 1) / 4) << (gBits + bBits))
        | ((((1 << gBits) - 1) / 4) << bBits)
        | (((1 << bBits) - 1) / 4);
}

int CSpriteFrame::importPCXFile(const char* filename)
{
    PcxData pdat;
    imgdes pcxfile;
    int error = pcxinfo(filename, &pdat);
    if (error)
        return 1;

    Width = pdat.width;
    Height = pdat.length;
    Pitch = pdat.width;
    DataSize = ImageSize = Width * Height;
    CroppedX = 0;
    CroppedY = 0;
    CroppedWidth = Width;
    CroppedHeight = Height;
    map = new unsigned char[DataSize];
    if (!map)
        return 2;

    allocimage(&pcxfile, pdat.width, pdat.length,
               pdat.BPPixel * pdat.Nplanes);
    loadpcx(filename, &pcxfile);
    flipimage(&pcxfile, &pcxfile);
    for (int y = 0; y < Height; ++y)
        memcpy(map + y * Width,
               pcxfile.ibuff + y * pcxfile.buffwidth, Width);
    freeimage(&pcxfile);
    return 0;
}

int CSpriteFrame::importCroppedPCXFile(const char* filename)
{
    PcxData pdat;
    imgdes pcxfile;
    int error = pcxinfo(filename, &pdat);
    if (error)
        return 1;

    Width = CroppedWidth = pdat.width;
    Height = CroppedHeight = pdat.length;
    Pitch = pdat.width;
    DataSize = ImageSize = Width * Height;
    allocimage(&pcxfile, pdat.width, pdat.length,
               pdat.BPPixel * pdat.Nplanes);
    loadpcx(filename, &pcxfile);
    flipimage(&pcxfile, &pcxfile);

    int x;
    int y;
    int leftoff = -1;
    int rightoff = -1;
    int topoff = -1;
    int bottomoff = -1;
    for (x = 0; x < Width; ++x) {
        for (y = 0; y < Height; ++y) {
            if (pcxfile.ibuff[y * pcxfile.buffwidth + x]) {
                leftoff = x;
                break;
            }
        }
        if (leftoff >= 0)
            break;
    }
    for (x = 0; x < Width; ++x) {
        for (y = 0; y < Height; ++y) {
            if (pcxfile.ibuff[y * pcxfile.buffwidth + Width - x - 1]) {
                rightoff = x;
                break;
            }
        }
        if (rightoff >= 0)
            break;
    }
    for (y = 0; y < Height; ++y) {
        for (x = 0; x < Width; ++x) {
            if (pcxfile.ibuff[y * pcxfile.buffwidth + x]) {
                topoff = y;
                break;
            }
        }
        if (topoff >= 0)
            break;
    }
    for (y = 0; y < Height; ++y) {
        for (x = 0; x < Width; ++x) {
            if (pcxfile.ibuff[(Height - y - 1) * pcxfile.buffwidth + x]) {
                bottomoff = y;
                break;
            }
        }
        if (bottomoff >= 0)
            break;
    }
    if (leftoff >= 0) {
        CroppedX += leftoff;
        CroppedWidth -= leftoff;
    }
    if (rightoff >= 0)
        CroppedWidth -= rightoff;
    if (topoff >= 0) {
        CroppedY += topoff;
        CroppedHeight -= topoff;
    }
    if (bottomoff >= 0)
        CroppedHeight -= bottomoff;
    DataSize = CroppedWidth * CroppedHeight;
    map = new unsigned char[DataSize];
    if (!map)
        return 2;

    unsigned char* dest = map;
    unsigned char* source = pcxfile.ibuff + topoff * pcxfile.buffwidth + leftoff;
    for (y = 0; y < CroppedHeight; ++y) {
        memcpy(dest, source, CroppedWidth);
        dest += CroppedWidth;
        source += pcxfile.buffwidth;
    }
    Pitch = pdat.width;
    freeimage(&pcxfile);
    return 0;
}

// Row directories use the same dword/word formats as the renderers.
unsigned char CSpriteFrame::GetPixel(int x, int y) const
{
    x -= CroppedX;
    if (x < 0 || x >= CroppedWidth)
        return 0;
    y -= CroppedY;
    if (y < 0 || y >= CroppedHeight)
        return 0;

    unsigned char pixel;
    switch (EncodingMethod) {
    case eEncodeRaw:
        pixel = map[y * Pitch + x];
        break;
    case eEncodeGeneralRLE: {
        const TGeneralRLEOffset* lineOffsets =
            static_cast<const TGeneralRLEOffset*>(static_cast<const void*>(map));
        const unsigned char* source = map + lineOffsets[y];
        unsigned int position = 0;
        unsigned char code = *source++;
        unsigned int run = *source++ + 1;
        while (position + run <= static_cast<unsigned int>(x)) {
            position += run;
            if (code == kGeneralRLEOpaqueRunCode)
                source += run;
            code = *source++;
            run = *source++ + 1;
        }
        if (code == kGeneralRLEOpaqueRunCode)
            pixel = source[x - position];
        else
            pixel = code;
        break;
    }
    case eEncodeTilesetRLE: {
        const TTilesetRLEOffset* lineOffsets =
            static_cast<const TTilesetRLEOffset*>(static_cast<const void*>(map));
        const unsigned char* source = map + lineOffsets[y];
        unsigned int position = 0;
        unsigned char control = *source;
        unsigned char code = control >> 5;
        unsigned int run = (control & 31) + 1;
        ++source;
        while (position + run <= static_cast<unsigned int>(x)) {
            position += run;
            if (code == ePackedRleLiteral)
                source += run;
            control = *source;
            code = control >> 5;
            run = (control & 31) + 1;
            ++source;
        }
        if (code == ePackedRleLiteral)
            pixel = source[x - position];
        else
            pixel = code;
        break;
    }
    case eEncodeAdvObjRLE: {
        assert(CroppedWidth % kCellWidth == 0);
        unsigned int cellsPerRow = static_cast<unsigned int>(CroppedWidth) >> 5;
        const TAdvObjRLEOffset* cellOffsets =
            static_cast<const TAdvObjRLEOffset*>(static_cast<const void*>(map));
        const unsigned char* source = map + cellOffsets[y * cellsPerRow + (static_cast<unsigned int>(x) >> 5)];
        unsigned int position = x - (x & 31);
        unsigned char control = *source;
        unsigned char code = control >> 5;
        unsigned int run = (control & 31) + 1;
        ++source;
        while (position + run <= static_cast<unsigned int>(x)) {
            position += run;
            if (code == ePackedRleLiteral)
                source += run;
            control = *source;
            code = control >> 5;
            run = (control & 31) + 1;
            ++source;
        }
        if (code == ePackedRleLiteral)
            pixel = source[x - position];
        else
            pixel = code;
        break;
    }
    }
    return pixel;
}

int CSpriteFrame::Crop()
{
    int x;
    int y;
    int leftoff = -1;
    int rightoff = -1;
    int topoff = -1;
    int bottomoff = -1;
    for (x = 0; x < Width; ++x) {
        for (y = 0; y < Height; ++y) {
            if (map[y * Width + x]) {
                leftoff = x;
                break;
            }
        }
        if (leftoff >= 0)
            break;
    }
    for (x = 0; x < Width; ++x) {
        for (y = 0; y < Height; ++y) {
            if (map[y * Width + Width - x - 1]) {
                rightoff = x;
                break;
            }
        }
        if (rightoff >= 0)
            break;
    }
    for (y = 0; y < Height; ++y) {
        for (x = 0; x < Width; ++x) {
            if (map[y * Width + x]) {
                topoff = y;
                break;
            }
        }
        if (topoff >= 0)
            break;
    }
    for (y = 0; y < Height; ++y) {
        for (x = 0; x < Width; ++x) {
            if (map[(Height - y - 1) * Width + x]) {
                bottomoff = y;
                break;
            }
        }
        if (bottomoff >= 0)
            break;
    }
    if (leftoff >= 0) {
        CroppedX += leftoff;
        CroppedWidth -= leftoff;
    }
    if (rightoff >= 0)
        CroppedWidth -= rightoff;
    if (topoff >= 0) {
        CroppedY += topoff;
        CroppedHeight -= topoff;
    }
    if (bottomoff >= 0)
        CroppedHeight -= bottomoff;
    DataSize = CroppedWidth * CroppedHeight;
    unsigned char* newMap = new unsigned char[DataSize];
    if (!newMap)
        return 2;
    unsigned char* dest = newMap;
    unsigned char* source = map + topoff * Width + leftoff;
    for (y = 0; y < CroppedHeight; ++y) {
        memcpy(dest, source, CroppedWidth);
        dest += CroppedWidth;
        source += Width;
    }
    Pitch = Width;
    delete[] map;
    map = newMap;
    return 0;
}

void CSpriteFrame::Encode(TEncodingMethod method)
{
    assert(EncodingMethod == eEncodeRaw);
    assert(method > eEncodeRaw && method < kNumEncodingMethods);
    assert(CroppedWidth > 0 && CroppedHeight > 0);
    switch (method) {
    case eEncodeGeneralRLE: EncodeGeneral(); break;
    case eEncodeTilesetRLE: EncodeTileset(); break;
    case eEncodeAdvObjRLE: EncodeAdvObj(); break;
    }
}

void CSpriteFrame::EncodeGeneral()
{
    typedef unsigned int TOffset;

    // Both copies are dynamically initialized from the file statics.
    static const unsigned char kOpaqueRunCode = kGeneralRLEOpaqueRunCode;
    static const unsigned int kMaxRunLength = kGeneralRLEMaxRunLength;
    unsigned int newDataSize = CroppedHeight * sizeof(TOffset);
    unsigned int linesToGo = CroppedHeight;
    unsigned char* source = map;
    do {
        unsigned char code = source[0] < 10 ? source[0] : kOpaqueRunCode;
        newDataSize += 2;
        unsigned int run = 0;
        int x = 1;
        bool opaque = code == kOpaqueRunCode;
        while (1) {
            ++run;
            if (opaque)
                ++newDataSize;
            if (x >= CroppedWidth)
                break;
            unsigned char nextCode = source[x] < 10 ? source[x] : kOpaqueRunCode;
            if (nextCode != code || run == kMaxRunLength) {
                newDataSize += 2;
                code = nextCode;
                run = 0;
                opaque = code == kOpaqueRunCode;
            }
            ++x;
        }
        source += CroppedWidth;
    } while (--linesToGo);

    unsigned char* newMap = new unsigned char[newDataSize];
    TOffset* lineOffset = static_cast<TOffset*>(static_cast<void*>(newMap));
    linesToGo = CroppedHeight;
    TOffset curOffset = CroppedHeight * sizeof(TOffset);
    source = map;
    do {
        *lineOffset++ = curOffset;
        unsigned char code = source[0] < 10 ? source[0] : kOpaqueRunCode;
        newMap[curOffset++] = code;
        unsigned char* runLength = newMap + curOffset++;
        unsigned int run = 0;
        int x = 1;
        while (1) {
            ++run;
            if (code == kOpaqueRunCode)
                newMap[curOffset++] = source[x - 1];
            if (x >= CroppedWidth)
                break;
            unsigned char nextCode = source[x] < 10 ? source[x] : kOpaqueRunCode;
            if (nextCode != code || run == kMaxRunLength) {
                *runLength = static_cast<unsigned char>(run - 1);
                code = nextCode;
                newMap[curOffset++] = code;
                runLength = newMap + curOffset++;
                run = 0;
            }
            ++x;
        }
        *runLength = static_cast<unsigned char>(run - 1);
        source += CroppedWidth;
    } while (--linesToGo);
    assert(curOffset == newDataSize);
    delete[] map;
    map = newMap;
    DataSize = newDataSize;
    EncodingMethod = eEncodeGeneralRLE;
}

void CSpriteFrame::EncodeTileset()
{
    typedef unsigned short TOffset;

    bool hasControlPixels = false;
    for (int i = 0; i < DataSize; ++i) {
        if (map[i] < 5) {
            hasControlPixels = true;
            break;
        }
    }
    if (hasControlPixels) {
        static const unsigned int kOpaqueRunCode = ePackedRleLiteral;
        static const unsigned int kMaxRunLength = ePackedRleMaxRunLength;
        unsigned int linesToGo = CroppedHeight;
        unsigned int newDataSize = CroppedHeight * sizeof(TOffset);
        unsigned char* source = map;
        do {
            unsigned char code = source[0] < 5 ? source[0] : kOpaqueRunCode;
            ++newDataSize;
            unsigned int run = 0;
            int x = 1;
            bool opaque = code == kOpaqueRunCode;
            while (1) {
                ++run;
                if (opaque)
                    ++newDataSize;
                if (x >= CroppedWidth)
                    break;
                unsigned char nextCode = source[x] < 5 ? source[x] : kOpaqueRunCode;
                if (nextCode != code || run == kMaxRunLength) {
                    ++newDataSize;
                    code = nextCode;
                    run = 0;
                    opaque = code == kOpaqueRunCode;
                }
                ++x;
            }
            source += CroppedWidth;
        } while (--linesToGo);

        unsigned char* newMap = new unsigned char[newDataSize];
        TOffset* pLineOffset = static_cast<TOffset*>(static_cast<void*>(newMap));
        linesToGo = CroppedHeight;
        TOffset curOffset = static_cast<TOffset>(CroppedHeight * sizeof(TOffset));
        source = map;
        do {
            *pLineOffset++ = curOffset;
            unsigned char code = source[0] < 5 ? source[0] : kOpaqueRunCode;
            bool opaque = code == kOpaqueRunCode;
            unsigned char* control = newMap + curOffset;
            *control = static_cast<unsigned char>(code << 5);
            ++curOffset;
            unsigned int run = 0;
            int x = 1;
            while (1) {
                ++run;
                if (opaque)
                    newMap[curOffset++] = source[x - 1];
                if (x >= CroppedWidth)
                    break;
                unsigned char nextCode = source[x] < 5 ? source[x] : kOpaqueRunCode;
                if (nextCode != code || run == kMaxRunLength) {
                    *control |= static_cast<unsigned char>(run - 1);
                    code = nextCode;
                    control = newMap + curOffset;
                    *control = static_cast<unsigned char>(code << 5);
                    ++curOffset;
                    run = 0;
                    opaque = code == kOpaqueRunCode;
                }
                ++x;
            }
            *control |= static_cast<unsigned char>(run - 1);
            source += CroppedWidth;
        } while (--linesToGo);
        assert(curOffset == newDataSize);
        delete[] map;
        map = newMap;
        DataSize = newDataSize;
        EncodingMethod = eEncodeTilesetRLE;
    }
}

void CSpriteFrame::EncodeAdvObj()
{
    typedef unsigned short TOffset;

    static const unsigned int kOpaqueRunCode = ePackedRleLiteral;
    static const unsigned int kMaxRunLength = ePackedRleMaxRunLength;
    int oldWidth = CroppedWidth;
    int right = CroppedX + oldWidth;
    int newCroppedX = CroppedX - (CroppedX & 31);
    int newRight = right + 31 - ((right + 31) & 31);
    unsigned int newCroppedWidth = newRight - newCroppedX;
    unsigned int addLeft = CroppedX - newCroppedX;
    unsigned int addRight = newRight - right;
    unsigned int cellsPerLine = newCroppedWidth >> 5;
    unsigned int newDataSize = 2 * cellsPerLine * CroppedHeight;
    unsigned int linesToGo = CroppedHeight;
    unsigned char* source = map;
    do {
        unsigned char* sourceCell = source;
        int pixelsDone = 0;
        unsigned int cellsToGo = cellsPerLine;
        unsigned char code;
        if (addLeft) {
            code = source[0] < 6 ? source[0] : kOpaqueRunCode;
            if (code != 0)
                ++newDataSize;
            ++newDataSize;
            unsigned int x = 1;
            while (1) {
                ++pixelsDone;
                if (code == kOpaqueRunCode)
                    ++newDataSize;
                if (x >= kMaxRunLength - addLeft || pixelsDone >= oldWidth)
                    break;
                unsigned char nextCode = source[x] < 6 ? source[x] : kOpaqueRunCode;
                if (nextCode != code) {
                    ++newDataSize;
                    code = nextCode;
                }
                ++x;
            }
            sourceCell += x;
            --cellsToGo;
        }
        while (cellsToGo) {
            code = sourceCell[0] < 6 ? sourceCell[0] : kOpaqueRunCode;
            ++newDataSize;
            unsigned int x = 1;
            while (1) {
                ++pixelsDone;
                if (code == kOpaqueRunCode)
                    ++newDataSize;
                if (x >= kMaxRunLength || pixelsDone >= oldWidth)
                    break;
                unsigned char nextCode = sourceCell[x] < 6 ? sourceCell[x] : kOpaqueRunCode;
                if (nextCode != code) {
                    ++newDataSize;
                    code = nextCode;
                }
                ++x;
            }
            sourceCell += x;
            --cellsToGo;
        }
        if (addRight && code != 0)
            ++newDataSize;
        source += oldWidth;
    } while (--linesToGo);

    unsigned char* newMap = new unsigned char[newDataSize];
    TOffset* pCellOffset = static_cast<TOffset*>(static_cast<void*>(newMap));
    TOffset curOffset = static_cast<TOffset>(2 * cellsPerLine * CroppedHeight);
    source = map;
    linesToGo = CroppedHeight;
    do {
        unsigned char* sourceCell = source;
        int srcLineX = 0;
        unsigned int cellsToGo = cellsPerLine;
        unsigned char code;
        unsigned char* control;
        unsigned int run;
        if (addLeft) {
            *pCellOffset++ = curOffset;
            code = source[0] < 6 ? source[0] : kOpaqueRunCode;
            run = 0;
            if (code != 0) {
                newMap[curOffset] = 0;
                newMap[curOffset++] |= static_cast<unsigned char>(addLeft - 1);
            } else {
                run += addLeft;
            }
            control = newMap + curOffset;
            *control = static_cast<unsigned char>(code << 5);
            ++curOffset;
            unsigned int x = 1;
            while (1) {
                ++srcLineX;
                ++run;
                if (code == kOpaqueRunCode)
                    newMap[curOffset++] = source[x - 1];
                if (x >= kMaxRunLength - addLeft || srcLineX >= oldWidth)
                    break;
                unsigned char nextCode = source[x] < 6 ? source[x] : kOpaqueRunCode;
                if (nextCode != code) {
                    *control |= static_cast<unsigned char>(run - 1);
                    code = nextCode;
                    control = newMap + curOffset;
                    *control = static_cast<unsigned char>(code << 5);
                    ++curOffset;
                    run = 0;
                }
                ++x;
            }
            sourceCell += x;
            if (--cellsToGo)
                *control |= static_cast<unsigned char>(run - 1);
        }
        while (cellsToGo) {
            *pCellOffset++ = curOffset;
            code = sourceCell[0] < 6 ? sourceCell[0] : kOpaqueRunCode;
            control = newMap + curOffset;
            *control = static_cast<unsigned char>(code << 5);
            ++curOffset;
            run = 0;
            unsigned int x = 1;
            while (1) {
                ++srcLineX;
                ++run;
                if (code == kOpaqueRunCode)
                    newMap[curOffset++] = sourceCell[x - 1];
                if (x >= kMaxRunLength || srcLineX >= oldWidth)
                    break;
                unsigned char nextCode = sourceCell[x] < 6 ? sourceCell[x] : kOpaqueRunCode;
                if (nextCode != code) {
                    *control |= static_cast<unsigned char>(run - 1);
                    code = nextCode;
                    control = newMap + curOffset;
                    *control = static_cast<unsigned char>(code << 5);
                    ++curOffset;
                    run = 0;
                }
                ++x;
            }
            sourceCell += x;
            if (!--cellsToGo)
                break;
            *control |= static_cast<unsigned char>(run - 1);
        }
        assert(srcLineX == CroppedWidth);
        if (addRight) {
            if (code != 0) {
                *control |= static_cast<unsigned char>(run - 1);
                control = newMap + curOffset;
                *control = 0;
                ++curOffset;
                run = addRight;
            } else {
                run += addRight;
            }
        }
        *control |= static_cast<unsigned char>(run - 1);
        source += oldWidth;
    } while (--linesToGo);
    assert(curOffset == newDataSize);
    map = newMap;
    DataSize = newDataSize;
    EncodingMethod = eEncodeAdvObjRLE;
    CroppedX = newCroppedX;
    CroppedWidth = newCroppedWidth;
}

unsigned int CSpriteFrame::getSize() const
{
    return sizeof(*this) + DataSize;
}

inline void CSpriteFrame::Clip(int& sx, int& sy, int& sw, int& sh,
                               int& dx, int& dy, int dw, int dh,
                               bool bHFlip,
                               bool bVFlip) const
{
    int deltaX;

    if (bHFlip)
        sx = Width - (sx + sw);
    if (bVFlip)
        sy = Height - (sy + sh);

    if (dx < 0) {
        if (!bHFlip)
            sx -= dx;
        sw += dx;
        dx = 0;
    }
    if (dy < 0) {
        if (!bVFlip)
            sy -= dy;
        sh += dy;
        dy = 0;
    }
    if (sw + dx > dw) {
        if (bHFlip)
            sx += sw + dx - dw;
        sw = dw - dx;
    }
    if (sh + dy > dh) {
        if (bVFlip)
            sy += sh + dy - dh;
        sh = dh - dy;
    }

    if (sx < CroppedX) {
        deltaX = CroppedX - sx;
        if (!bHFlip)
            dx += deltaX;
        sw -= deltaX;
        sx = CroppedX;
    }
    if (sy < CroppedY) {
        deltaX = CroppedY - sy;
        if (!bVFlip)
            dy += deltaX;
        sh -= deltaX;
        sy = CroppedY;
    }
    deltaX = CroppedX + CroppedWidth;
    if (sw + sx > deltaX) {
        if (bHFlip)
            dx += sw + sx - deltaX;
        sw = deltaX - sx;
    }
    deltaX = CroppedY + CroppedHeight;
    if (sh + sy > deltaX) {
        if (bVFlip)
            dy += sh + sy - deltaX;
        sh = deltaX - sy;
    }

    sx -= CroppedX;
    sy -= CroppedY;
}

// General-RLE lines begin with a dword offset table. Each line then contains
// (code,count-minus-one) runs; code 255 denotes a literal byte string, while
// other codes denote a repeated palette index. Raw/tile and adventure-object
// encodings dispatch to their specialized renderers before this path. Every
// run holds at least one pixel, and the renderers copy runs with `do ...
// while (--count)`.
void CSpriteFrame::Draw(int sx, int sy, int sw, int sh,
                        unsigned short* dst, int dx, int dy, int dw, int dh,
                        int dpitch, TPalette16& pal, bool hflip,
                        bool tblit) const
{
    typedef unsigned int TOffset;
    typedef unsigned short TDstPixel;

    if (EncodingMethod == eEncodeTilesetRLE || EncodingMethod == eEncodeRaw) {
        DrawTile(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch,
                 pal, hflip, false);
        return;
    }
    else if (EncodingMethod == eEncodeAdvObjRLE) {
        DrawAdvObjImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch,
                       pal, hflip, 0);
        return;
    }

    assert(EncodingMethod == eEncodeGeneralRLE);
    static const unsigned char kOpaqueRunCode = kGeneralRLEOpaqueRunCode;
    Clip(sx, sy, sw, sh, dx, dy, dw, dh, hflip, false);

    if (sw <= 0 || sh <= 0)
        return;

    const TOffset* const aLineOffset =
        static_cast<const TOffset*>(static_cast<const void*>(map));
    const TDstPixel* const palette = pal.Palette;
    if (!hflip) {
        TDstPixel* lineDst =
            static_cast<TDstPixel*>(static_cast<void*>(
            static_cast<unsigned char*>(static_cast<void*>(dst))
            + dy * dpitch + dx * 2));
        for (int y = sy; y < sy + sh; ++y) {
            TDstPixel* out = lineDst;
            unsigned char* src = map + aLineOffset[y];
            unsigned char code;
            unsigned int runLength;
            unsigned int skipped = 0;
            for (;;) {
                code = *src++;
                runLength = *src++ + 1;
                assert(runLength > 0);
                if (skipped + runLength > static_cast<unsigned int>(sx)) {
                    runLength -= sx - skipped;
                    if (code == kOpaqueRunCode)
                        src += sx - skipped;
                    skipped = sx;
                    break;
                }
                skipped += runLength;
                if (code == kOpaqueRunCode)
                    src += runLength;
            }

            unsigned int remaining = sw;
            for (;;) {
                assert(runLength > 0);
                if (runLength > remaining)
                    runLength = remaining;
                if (code == kOpaqueRunCode) {
                    unsigned int count = runLength;
                    do {
                        *out++ = palette[*src++];
                    } while (--count);
                } else if (tblit) {
                    out += runLength;
                } else {
                    TDstPixel color = palette[code];
                    unsigned int count = runLength;
                    do {
                        *out++ = color;
                    } while (--count);
                }
                remaining -= runLength;
                if (!remaining)
                    break;
                code = *src++;
                runLength = *src++ + 1;
            }

            lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(lineDst))
                + dpitch));
        }
    } else {
        TDstPixel* lineDst =
            static_cast<TDstPixel*>(static_cast<void*>(
            static_cast<unsigned char*>(static_cast<void*>(dst))
            + dy * dpitch + (dx + sw) * 2));
        for (int y = sy; y < sy + sh; ++y) {
            TDstPixel* out = lineDst;
            unsigned char* src = map + aLineOffset[y];
            unsigned char code;
            unsigned int runLength;
            unsigned int skipped = 0;
            for (;;) {
                code = *src++;
                runLength = *src++ + 1;
                assert(runLength > 0);
                if (skipped + runLength > static_cast<unsigned int>(sx)) {
                    runLength -= sx - skipped;
                    if (code == kOpaqueRunCode)
                        src += sx - skipped;
                    skipped = sx;
                    break;
                }
                skipped += runLength;
                if (code == kOpaqueRunCode)
                    src += runLength;
            }

            unsigned int remaining = sw;
            for (;;) {
                assert(runLength > 0);
                if (runLength > remaining)
                    runLength = remaining;
                if (code == kOpaqueRunCode) {
                    unsigned int count = runLength;
                    do {
                        *--out = palette[*src++];
                    } while (--count);
                } else if (tblit) {
                    out -= runLength;
                } else {
                    TDstPixel color = palette[code];
                    unsigned int count = runLength;
                    do {
                        *--out = color;
                    } while (--count);
                }
                remaining -= runLength;
                if (!remaining)
                    break;
                code = *src++;
                runLength = *src++ + 1;
            }

            lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(lineDst))
                + dpitch));
        }
    }
}

// General-RLE creature drawing extends Draw's literal runs with optional
// half-alpha blending. Encoded control runs darken the destination to
// three quarters or to one half, or install the caller's outline color.

void CSpriteFrame::DrawCreatureImpl(int sx, int sy, int sw, int sh,
                                    unsigned short* dst, int dx, int dy,
                                    int dw, int dh, int dpitch,
                                    TPalette16& pal, bool hflip,
                                    unsigned short outcolor,
                                    bool bAlpha) const
{
    typedef unsigned int TOffset;
    typedef unsigned short TDstPixel;

    if (!bAlpha) {
        if (EncodingMethod == eEncodeTilesetRLE ||
            EncodingMethod == eEncodeRaw) {
            DrawTile(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch,
                     pal, hflip, false);
            return;
        }
        if (EncodingMethod == eEncodeAdvObjRLE) {
            DrawAdvObjImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch,
                           pal, hflip, outcolor);
            return;
        }
    }

    assert(EncodingMethod == eEncodeGeneralRLE);
    const TOffset* lineOffset;
    const unsigned short* palette;
    static const unsigned char kOpaqueRunCode = kGeneralRLEOpaqueRunCode;
    Clip(sx, sy, sw, sh, dx, dy, dw, dh, hflip, false);

    if (sw > 0 && sh > 0) {
        lineOffset =
            static_cast<const TOffset*>(static_cast<const void*>(map));
        palette = pal.Palette;
        if (!hflip) {
            unsigned short* lineDst =
                static_cast<unsigned short*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst))
                + dy * dpitch + dx * 2));

            for (int y = sy; y < sy + sh; ++y) {
                unsigned short* out = lineDst;
                const unsigned char* src = map + lineOffset[y];
                unsigned int skipped = 0;
                unsigned char code = *src++;
                unsigned int runLength = *src++ + 1;
                assert(runLength > 0);

                while (skipped + runLength <= static_cast<unsigned int>(sx)) {
                    skipped += runLength;
                    if (code == kOpaqueRunCode)
                        src += runLength;
                    code = *src++;
                    runLength = *src++ + 1;
                }

                runLength += skipped - sx;
                if (code == kOpaqueRunCode)
                    src += sx - skipped;

                unsigned int remaining = sw;
                do {
                    assert(runLength > 0);
                    if (runLength > remaining)
                        runLength = remaining;
                    if (code == kOpaqueRunCode) {
                        unsigned int count = runLength;
                        if (!bAlpha) {
                            do {
                                *out++ = palette[*src++];
                            } while (--count);
                        } else {
                            do {
                                *out = (div2mask
                                        & (palette[*src++] >> 1))
                                     + (div2mask & (*out >> 1));
                                ++out;
                            } while (--count);
                        }
                    } else if (!outcolor) {
                        switch (code) {
                        case eRleControlShadow75:
                        case eRleControlOutline7: {
                            unsigned int count = runLength;
                            do {
                                *out = ((*out >> 1) & div2mask)
                                     + ((*out >> 2) & div4mask);
                                ++out;
                            } while (--count);
                            break;
                        }
                        case eRleControlShadow50:
                        case eRleControlOutline6: {
                            unsigned int count = runLength;
                            do {
                                *out = (*out >> 1) & div2mask;
                                ++out;
                            } while (--count);
                            break;
                        }
                        default:
                            out += runLength;
                            break;
                        }
                    } else {
                        switch (code) {
                        case eRleControlShadow75: {
                            unsigned int count = runLength;
                            do {
                                *out = ((*out >> 1) & div2mask)
                                     + ((*out >> 2) & div4mask);
                                ++out;
                            } while (--count);
                            break;
                        }
                        case eRleControlShadow50: {
                            unsigned int count = runLength;
                            do {
                                *out = (*out >> 1) & div2mask;
                                ++out;
                            } while (--count);
                            break;
                        }
                        case eRleControlOutline5:
                        case eRleControlOutline6:
                        case eRleControlOutline7: {
                            unsigned int count = runLength;
                            do {
                                *out++ = outcolor;
                            } while (--count);
                            break;
                        }
                        default:
                            out += runLength;
                            break;
                        }
                    }
                    remaining -= runLength;
                    if (!remaining)
                        break;
                    code = *src++;
                    runLength = *src++ + 1;
                } while (remaining);

                lineDst = static_cast<unsigned short*>(static_cast<void*>(
                    static_cast<unsigned char*>(static_cast<void*>(lineDst)) + dpitch));
            }
        } else {
            unsigned short* lineDst =
                static_cast<unsigned short*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst))
                + dy * dpitch + (dx + sw) * 2));

            for (int y = sy; y < sy + sh; ++y) {
                unsigned short* out = lineDst;
                const unsigned char* src = map + lineOffset[y];
                unsigned int skipped = 0;
                unsigned char code = *src++;
                unsigned int runLength = *src++ + 1;
                assert(runLength > 0);

                while (skipped + runLength <= static_cast<unsigned int>(sx)) {
                    skipped += runLength;
                    if (code == kOpaqueRunCode)
                        src += runLength;
                    code = *src++;
                    runLength = *src++ + 1;
                }

                runLength += skipped - sx;
                if (code == kOpaqueRunCode)
                    src += sx - skipped;

                unsigned int remaining = sw;
                do {
                    assert(runLength > 0);
                    if (runLength > remaining)
                        runLength = remaining;
                    if (code == kOpaqueRunCode) {
                        unsigned int count = runLength;
                        if (!bAlpha) {
                            do {
                                *--out = palette[*src++];
                            } while (--count);
                        } else {
                            do {
                                --out;
                                *out = (div2mask
                                        & (palette[*src++] >> 1))
                                     + (div2mask & (*out >> 1));
                            } while (--count);
                        }
                    } else if (!outcolor) {
                        switch (code) {
                        case eRleControlShadow75:
                        case eRleControlOutline7: {
                            unsigned int count = runLength;
                            do {
                                --out;
                                *out = ((*out >> 1) & div2mask)
                                     + ((*out >> 2) & div4mask);
                            } while (--count);
                            break;
                        }
                        case eRleControlShadow50:
                        case eRleControlOutline6: {
                            unsigned int count = runLength;
                            do {
                                --out;
                                *out = (*out >> 1) & div2mask;
                            } while (--count);
                            break;
                        }
                        default:
                            out -= runLength;
                            break;
                        }
                    } else {
                        switch (code) {
                        case eRleControlShadow75: {
                            unsigned int count = runLength;
                            do {
                                --out;
                                *out = ((*out >> 1) & div2mask)
                                     + ((*out >> 2) & div4mask);
                            } while (--count);
                            break;
                        }
                        case eRleControlShadow50: {
                            unsigned int count = runLength;
                            do {
                                --out;
                                *out = (*out >> 1) & div2mask;
                            } while (--count);
                            break;
                        }
                        case eRleControlOutline5:
                        case eRleControlOutline6:
                        case eRleControlOutline7: {
                            unsigned int count = runLength;
                            do {
                                *--out = outcolor;
                            } while (--count);
                            break;
                        }
                        default:
                            out -= runLength;
                            break;
                        }
                    }
                    remaining -= runLength;
                    if (!remaining)
                        break;
                    code = *src++;
                    runLength = *src++ + 1;
                } while (remaining);

                lineDst = static_cast<unsigned short*>(static_cast<void*>(
                    static_cast<unsigned char*>(static_cast<void*>(lineDst)) + dpitch));
            }
        }
    }
}

// Adventure-object rows are divided into 32-pixel cells. Each cell has a word
// offset into map and contains packed (three-bit control, five-bit
// count-minus-one) runs. Control seven carries literal palette indexes;
// control five optionally draws the caller's flag colour, and the remaining
// controls are transparent in this renderer.
void CSpriteFrame::DrawAdvObjImpl(int sx, int sy, int sw, int sh,
                                  unsigned short* dst, int dx, int dy, int dw,
                                  int dh, int dpitch, TPalette16& pal,
                                  bool hflip,
                                  unsigned short flagcolor) const
{
    typedef unsigned short TOffset;
    typedef unsigned short TDstPixel;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    unsigned int cellsPerLine;
    const TOffset* cellOffset;

    if (EncodingMethod == eEncodeGeneralRLE) {
        // Retail bug: sw is passed as the source x, as in DrawTile's
        // delegation to Draw.
        DrawCreature(sw, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip,
                     flagcolor);
        return;
    }
    if (EncodingMethod == eEncodeTilesetRLE || EncodingMethod == eEncodeRaw) {
        DrawTile(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip, false);
        return;
    }

    assert(EncodingMethod == eEncodeAdvObjRLE);
    Clip(sx, sy, sw, sh, dx, dy, dw, dh, hflip, false);
    if (sw > 0) {
        if (sh > 0) {
            assert(CroppedWidth % kCellWidth == 0);
            cellsPerLine = static_cast<unsigned int>(CroppedWidth) >> 5;
            cellOffset = static_cast<const TOffset*>(static_cast<const void*>(map));
            const TDstPixel* const palette = pal.Palette;

            if (!hflip) {
                TDstPixel* lineDst =
                    static_cast<TDstPixel*>(static_cast<void*>(
                    static_cast<unsigned char*>(static_cast<void*>(dst)) +
                    dy * dpitch + dx * 2));

                for (int y = sy; y < sy + sh; ++y) {
                    TDstPixel* out = lineDst;
                    unsigned int skipped = static_cast<unsigned int>(sx) & ~31U;
                    const unsigned char* src =
                        map + cellOffset[y * cellsPerLine +
                                          (static_cast<unsigned int>(sx) >> 5)];
                    unsigned char packet = *src;
                    unsigned char code = packet >> 5;
                    unsigned int runLength = (packet & 31) + 1;
                    ++src;

                    while (skipped + runLength <= static_cast<unsigned int>(sx)) {
                        skipped += runLength;
                        if (code == kOpaqueRunCode)
                            src += runLength;
                        packet = *src;
                        code = packet >> 5;
                        runLength = (packet & 31) + 1;
                        ++src;
                    }

                    runLength += skipped - sx;
                    if (code == kOpaqueRunCode)
                        src += sx - skipped;

                    unsigned int remaining = sw;
                    do {
                        assert(runLength > 0);
                        if (runLength > remaining)
                            runLength = remaining;
                        if (code == kOpaqueRunCode) {
                            unsigned int count = runLength;
                            do {
                                *out++ = palette[*src++];
                            } while (--count);
                        } else if (code == eRleControlOutline5 && flagcolor) {
                            unsigned int count = runLength;
                            do {
                                *out++ = flagcolor;
                            } while (--count);
                        } else {
                            out += runLength;
                        }
                        remaining -= runLength;
                        if (!remaining)
                            break;
                        packet = *src;
                        code = packet >> 5;
                        runLength = (packet & 31) + 1;
                        ++src;
                    } while (remaining);

                    lineDst =
                        static_cast<TDstPixel*>(static_cast<void*>(
                            static_cast<unsigned char*>(
                                static_cast<void*>(lineDst)) +
                            dpitch));
                }
            } else {
                TDstPixel* lineDst =
                    static_cast<TDstPixel*>(static_cast<void*>(
                    static_cast<unsigned char*>(static_cast<void*>(dst)) +
                    dy * dpitch + (dx + sw) * 2));

                for (int y = sy; y < sy + sh; ++y) {
                    TDstPixel* out = lineDst;
                    unsigned int skipped = static_cast<unsigned int>(sx) & ~31U;
                    const unsigned char* src =
                        map + cellOffset[y * cellsPerLine +
                                          (static_cast<unsigned int>(sx) >> 5)];
                    unsigned char packet = *src;
                    unsigned char code = packet >> 5;
                    unsigned int runLength = (packet & 31) + 1;
                    ++src;

                    while (skipped + runLength <= static_cast<unsigned int>(sx)) {
                        skipped += runLength;
                        if (code == kOpaqueRunCode)
                            src += runLength;
                        packet = *src;
                        code = packet >> 5;
                        runLength = (packet & 31) + 1;
                        ++src;
                    }

                    runLength += skipped - sx;
                    if (code == kOpaqueRunCode)
                        src += sx - skipped;

                    unsigned int remaining = sw;
                    do {
                        assert(runLength > 0);
                        if (runLength > remaining)
                            runLength = remaining;
                        if (code == kOpaqueRunCode) {
                            unsigned int count = runLength;
                            do {
                                *--out = palette[*src++];
                            } while (--count);
                        } else if (code == eRleControlOutline5 && flagcolor) {
                            unsigned int count = runLength;
                            do {
                                *--out = flagcolor;
                            } while (--count);
                        } else {
                            out -= runLength;
                        }
                        remaining -= runLength;
                        if (!remaining)
                            break;
                        packet = *src;
                        code = packet >> 5;
                        runLength = (packet & 31) + 1;
                        ++src;
                    } while (remaining);

                    lineDst =
                        static_cast<TDstPixel*>(static_cast<void*>(
                            static_cast<unsigned char*>(
                                static_cast<void*>(lineDst)) +
                            dpitch));
                }
            }
        }
    }
}

// The alpha adventure-object pass, and DrawAdvObjImpl's packed-cell decoder
// verbatim: same `sx & ~31` cell entry, same word cell table, same packet
// walk, same three run arms. Only the writes differ - the literal run and the
// flag-color run are each blended half-and-half against the destination
// instead of stored - and the encoding dispatch is gone, because this entry is
// only ever reached from DrawSpellEffect's own eEncodeAdvObjRLE arm, which has
// already made that decision.

// The identity comes from its caller, which passes the flag color 0 in slot
// 12 and hflip in slot 13; DrawAdvObjImpl takes hflip in slot 12 and its
// flag color last.

// Each row's cell source is computed before the skipped-pixel base `sx &
// ~31`. A single row cursor.
void CSpriteFrame::DrawAdvObjWithFlagAlpha(int sx, int sy, int sw, int sh,
                                           unsigned short* dst, int dx, int dy,
                                           int dw, int dh, int dpitch,
                                           TPalette16& pal,
                                           unsigned short flagcolor,
                                           bool hflip) const
{
    typedef unsigned short TOffset;
    typedef unsigned short TDstPixel;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    unsigned int cellsPerLine;
    const TOffset* cellOffset;

    assert(EncodingMethod == eEncodeAdvObjRLE);
    Clip(sx, sy, sw, sh, dx, dy, dw, dh, hflip, false);
    if (sw > 0) {
        if (sh > 0) {
            assert(CroppedWidth % kCellWidth == 0);
            cellsPerLine = static_cast<unsigned int>(CroppedWidth) >> 5;
            cellOffset = static_cast<const TOffset*>(static_cast<const void*>(map));

            const TDstPixel* const palette = pal.Palette;

            if (!hflip) {
                TDstPixel* lineDst =
                    static_cast<TDstPixel*>(static_cast<void*>(
                    static_cast<unsigned char*>(static_cast<void*>(dst)) +
                    dy * dpitch + dx * 2));

                for (int y = sy; y < sy + sh; ++y) {
                    TDstPixel* out = lineDst;
                    const unsigned char* src =
                        map + cellOffset[y * cellsPerLine +
                                          (static_cast<unsigned int>(sx) >> 5)];
                    unsigned int skipped = static_cast<unsigned int>(sx) & ~31U;
                    unsigned char packet = *src;
                    unsigned char code = packet >> 5;
                    unsigned int runLength = (packet & 31) + 1;
                    ++src;

                    while (skipped + runLength <= static_cast<unsigned int>(sx)) {
                        skipped += runLength;
                        if (code == kOpaqueRunCode)
                            src += runLength;
                        packet = *src;
                        code = packet >> 5;
                        runLength = (packet & 31) + 1;
                        ++src;
                    }

                    runLength += skipped - sx;
                    if (code == kOpaqueRunCode)
                        src += sx - skipped;

                    unsigned int remaining = sw;
                    do {
                        assert(runLength > 0);
                        if (runLength > remaining)
                            runLength = remaining;
                        if (code == kOpaqueRunCode) {
                            unsigned int count = runLength;
                            do {
                                *out = (div2mask
                                        & (palette[*src++] >> 1))
                                     + (div2mask & (*out >> 1));
                                ++out;
                            } while (--count);
                        } else if (code == eRleControlOutline5 && flagcolor) {
                            unsigned int count = runLength;
                            do {
                                *out = (div2mask & (flagcolor >> 1))
                                     + (div2mask & (*out >> 1));
                                ++out;
                            } while (--count);
                        } else {
                            out += runLength;
                        }
                        remaining -= runLength;
                        if (!remaining)
                            break;
                        packet = *src;
                        code = packet >> 5;
                        runLength = (packet & 31) + 1;
                        ++src;
                    } while (remaining);

                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst)) + dpitch));
                }
            } else {
                TDstPixel* lineDst =
                    static_cast<TDstPixel*>(static_cast<void*>(
                    static_cast<unsigned char*>(static_cast<void*>(dst)) +
                    dy * dpitch + (dx + sw) * 2));

                for (int y = sy; y < sy + sh; ++y) {
                    TDstPixel* out = lineDst;
                    const unsigned char* src =
                        map + cellOffset[y * cellsPerLine +
                                          (static_cast<unsigned int>(sx) >> 5)];
                    unsigned int skipped = static_cast<unsigned int>(sx) & ~31U;
                    unsigned char packet = *src;
                    unsigned char code = packet >> 5;
                    unsigned int runLength = (packet & 31) + 1;
                    ++src;

                    while (skipped + runLength <= static_cast<unsigned int>(sx)) {
                        skipped += runLength;
                        if (code == kOpaqueRunCode)
                            src += runLength;
                        packet = *src;
                        code = packet >> 5;
                        runLength = (packet & 31) + 1;
                        ++src;
                    }

                    runLength += skipped - sx;
                    if (code == kOpaqueRunCode)
                        src += sx - skipped;

                    unsigned int remaining = sw;
                    do {
                        assert(runLength > 0);
                        if (runLength > remaining)
                            runLength = remaining;
                        if (code == kOpaqueRunCode) {
                            unsigned int count = runLength;
                            do {
                                --out;
                                *out = (div2mask
                                        & (palette[*src++] >> 1))
                                     + (div2mask & (*out >> 1));
                            } while (--count);
                        } else if (code == eRleControlOutline5 && flagcolor) {
                            unsigned int count = runLength;
                            do {
                                --out;
                                *out = (div2mask & (flagcolor >> 1))
                                     + (div2mask & (*out >> 1));
                            } while (--count);
                        } else {
                            out -= runLength;
                        }
                        remaining -= runLength;
                        if (!remaining)
                            break;
                        packet = *src;
                        code = packet >> 5;
                        runLength = (packet & 31) + 1;
                        ++src;
                    } while (remaining);

                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst)) + dpitch));
                }
            }
        }
    }
}

// The adventure-object shadow pass. DrawAdvObjImpl's packed-cell decoder with
// the palette gone - nothing here reads `pal`, and the literal run that
// renderer draws is SKIPPED, because an object's opaque pixels are not what
// casts its shadow. What is drawn instead are the two control runs, darkening
// what is already on the destination by a quarter or a half.

// Its two callers name it: CSprite::DrawAdvObjShadow and
// CSprite::DrawHeroShadow both reach this address through
// `s[..]->f[framenum]->DrawAdvObjShadowImpl`, and nothing else calls it.

// The dispatch is a COMPARE CHAIN. The arms emerge in reverse of the
// ascending dispatch order (the half blend first, the quarter-plus-half
// second).

// The forward half blend reads the destination through a widening `unsigned
// int color`; the reverse one must not. The row cursor is single: an extra
// base/offset pair changes the surrounding lifetimes.
void CSpriteFrame::DrawAdvObjShadowImpl(int sx, int sy, int sw, int sh,
                                        unsigned short* dst, int dx, int dy,
                                        int dw, int dh, int dpitch,
                                        TPalette16& pal,
                                        bool hflip) const
{
    typedef unsigned short TOffset;
    typedef unsigned short TDstPixel;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    unsigned int cellsPerLine;
    const TOffset* cellOffset;

    assert(EncodingMethod == eEncodeAdvObjRLE);
    Clip(sx, sy, sw, sh, dx, dy, dw, dh, hflip, false);
    if (sw > 0) {
        if (sh > 0) {
            assert(CroppedWidth % kCellWidth == 0);
            cellsPerLine = static_cast<unsigned int>(CroppedWidth) >> 5;
            cellOffset = static_cast<const TOffset*>(static_cast<const void*>(map));

            if (!hflip) {
                TDstPixel* lineDst =
                    static_cast<TDstPixel*>(static_cast<void*>(
                    static_cast<unsigned char*>(static_cast<void*>(dst)) +
                    dy * dpitch + dx * 2));

                for (int y = sy; y < sy + sh; ++y) {
                    TDstPixel* out = lineDst;
                    const unsigned char* src =
                        map + cellOffset[y * cellsPerLine +
                                          (static_cast<unsigned int>(sx) >> 5)];
                    unsigned int skipped = static_cast<unsigned int>(sx) & ~31U;
                    unsigned char packet = *src;
                    unsigned char code = packet >> 5;
                    unsigned int runLength = (packet & 31) + 1;
                    ++src;

                    while (skipped + runLength <= static_cast<unsigned int>(sx)) {
                        skipped += runLength;
                        if (code == kOpaqueRunCode)
                            src += runLength;
                        packet = *src;
                        code = packet >> 5;
                        runLength = (packet & 31) + 1;
                        ++src;
                    }

                    runLength += skipped - sx;
                    if (code == kOpaqueRunCode)
                        src += sx - skipped;

                    unsigned int remaining = sw;
                    do {
                        assert(runLength > 0);
                        if (runLength > remaining)
                            runLength = remaining;
                        if (code == kOpaqueRunCode) {
                            out += runLength;
                            src += runLength;
                        } else {
                            switch (code) {
                            case eRleControlShadow75: {
                                unsigned int count = runLength;
                                do {
                                    *out = ((*out >> 1) & div2mask)
                                         + ((*out >> 2) & div4mask);
                                    ++out;
                                } while (--count);
                                break;
                            }
                            case eRleControlShadow50: {
                                unsigned int count = runLength;
                                do {
                                    unsigned int color = *out;
                                    *out = (color >> 1) & div2mask;
                                    ++out;
                                } while (--count);
                                break;
                            }
                            default:
                                out += runLength;
                                break;
                            }
                        }
                        remaining -= runLength;
                        if (!remaining)
                            break;
                        packet = *src;
                        code = packet >> 5;
                        runLength = (packet & 31) + 1;
                        ++src;
                    } while (remaining);

                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst)) + dpitch));
                }
            } else {
                TDstPixel* lineDst =
                    static_cast<TDstPixel*>(static_cast<void*>(
                    static_cast<unsigned char*>(static_cast<void*>(dst)) +
                    dy * dpitch + (dx + sw) * 2));

                for (int y = sy; y < sy + sh; ++y) {
                    TDstPixel* out = lineDst;
                    const unsigned char* src =
                        map + cellOffset[y * cellsPerLine +
                                          (static_cast<unsigned int>(sx) >> 5)];
                    unsigned int skipped = static_cast<unsigned int>(sx) & ~31U;
                    unsigned char packet = *src;
                    unsigned char code = packet >> 5;
                    unsigned int runLength = (packet & 31) + 1;
                    ++src;

                    while (skipped + runLength <= static_cast<unsigned int>(sx)) {
                        skipped += runLength;
                        if (code == kOpaqueRunCode)
                            src += runLength;
                        packet = *src;
                        code = packet >> 5;
                        runLength = (packet & 31) + 1;
                        ++src;
                    }

                    runLength += skipped - sx;
                    if (code == kOpaqueRunCode)
                        src += sx - skipped;

                    unsigned int remaining = sw;
                    do {
                        assert(runLength > 0);
                        if (runLength > remaining)
                            runLength = remaining;
                        if (code == kOpaqueRunCode) {
                            out -= runLength;
                            src += runLength;
                        } else {
                            switch (code) {
                            case eRleControlShadow75: {
                                unsigned int count = runLength;
                                do {
                                    --out;
                                    *out = ((*out >> 1) & div2mask)
                                         + ((*out >> 2) & div4mask);
                                } while (--count);
                                break;
                            }
                            case eRleControlShadow50: {
                                unsigned int count = runLength;
                                do {
                                    --out;
                                    *out = (*out >> 1) & div2mask;
                                } while (--count);
                                break;
                            }
                            default:
                                out -= runLength;
                                break;
                            }
                        }
                        remaining -= runLength;
                        if (!remaining)
                            break;
                        packet = *src;
                        code = packet >> 5;
                        runLength = (packet & 31) + 1;
                        ++src;
                    } while (remaining);

                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst)) + dpitch));
                }
            }
        }
    }
}

// Raw tiles are palette-indexed rows; encoded tiles use a word row-offset
// table and the same packed packet byte as adventure cells. Only code seven
// carries pixels in this renderer.

// Retail bug: sw is passed as the source x. `pal.Palette` is loaded once,
// right after the line-table pointer and before the flip dispatch.
void CSpriteFrame::DrawTile(int sx, int sy, int sw, int sh, unsigned short* dst,
                            int dx, int dy, int dw, int dh, int dpitch,
                            TPalette16& pal, bool hFlipped,
                            bool vFlipped) const
{
    typedef unsigned short TOffset;
    typedef unsigned short TDstPixel;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    if (EncodingMethod == eEncodeGeneralRLE) {
        Draw(sw, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hFlipped, true);
        return;
    }
    if (EncodingMethod == eEncodeAdvObjRLE) {
        DrawAdvObjImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hFlipped,
                       0);
        return;
    }

    assert(EncodingMethod == eEncodeTilesetRLE || EncodingMethod == eEncodeRaw);
    Clip(sx, sy, sw, sh, dx, dy, dw, dh, hFlipped, vFlipped);
    if (sw > 0) {
        if (sh > 0) {
            const TOffset* const aLineOffset = static_cast<const TOffset*>(
                static_cast<const void*>(map));
            const TDstPixel* const palette = pal.Palette;
            if (!vFlipped) {
                if (!hFlipped) {
                    TDstPixel* lineDst =
                        static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(dst)) +
                        dy * dpitch + dx * 2));

                    if (EncodingMethod == eEncodeRaw) {
                        unsigned char* line = map + sy * Pitch + sx;
                        do {
                            TDstPixel* out = lineDst;
                            unsigned char* src = line;
                            int remaining = sw;
                            switch (remaining & 7) {
                                do {
                                case eRawRowUnroll8:
                                    *out++ = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll7:
                                    *out++ = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll6:
                                    *out++ = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll5:
                                    *out++ = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll4:
                                    *out++ = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll3:
                                    *out++ = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll2:
                                    *out++ = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll1:
                                    *out++ = palette[*src++];
                                    --remaining;
                                } while (remaining > 0);
                            }
                            lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                                static_cast<unsigned char*>(static_cast<void*>(lineDst)) + dpitch));
                            line += Pitch;
                        } while (--sh > 0);
                    } else {
                        for (int y = sy; y < sy + sh; ++y) {
                            TDstPixel* out = lineDst;
                            const unsigned char* src = map + aLineOffset[y];
                            unsigned int skipped = 0;
                            unsigned char packet = *src;
                            unsigned char code = packet >> 5;
                            unsigned int runLength = (packet & 31) + 1;
                            ++src;

                            while (skipped + runLength <=
                                   static_cast<unsigned int>(sx)) {
                                skipped += runLength;
                                if (code == kOpaqueRunCode)
                                    src += runLength;
                                packet = *src;
                                code = packet >> 5;
                                runLength = (packet & 31) + 1;
                                ++src;
                            }
                            runLength += skipped - sx;
                            if (code == kOpaqueRunCode)
                                src += sx - skipped;

                            unsigned int remaining = sw;
                            do {
                                assert(runLength > 0);
                                if (runLength > remaining)
                                    runLength = remaining;
                                if (code == kOpaqueRunCode) {
                                    unsigned int count = runLength;
                                    do {
                                        *out++ = palette[*src++];
                                    } while (--count);
                                } else {
                                    out += runLength;
                                }
                                remaining -= runLength;
                                if (!remaining)
                                    break;
                                packet = *src;
                                code = packet >> 5;
                                runLength = (packet & 31) + 1;
                                ++src;
                            } while (remaining);
                            lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                                static_cast<unsigned char*>(static_cast<void*>(lineDst)) + dpitch));
                        }
                    }
                } else {
                    TDstPixel* lineDst =
                        static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(dst)) +
                        dy * dpitch + (dx + sw) * 2));

                    if (EncodingMethod == eEncodeRaw) {
                        unsigned char* line = map + sy * Pitch + sx;
                        do {
                            TDstPixel* out = lineDst;
                            unsigned char* src = line;
                            int remaining = sw;
                            switch (remaining & 7) {
                                do {
                                case eRawRowUnroll8:
                                    *--out = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll7:
                                    *--out = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll6:
                                    *--out = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll5:
                                    *--out = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll4:
                                    *--out = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll3:
                                    *--out = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll2:
                                    *--out = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll1:
                                    *--out = palette[*src++];
                                    --remaining;
                                } while (remaining > 0);
                            }
                            lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                                static_cast<unsigned char*>(static_cast<void*>(lineDst)) + dpitch));
                            line += Pitch;
                        } while (--sh > 0);
                    } else {
                        for (int y = sy; y < sy + sh; ++y) {
                            TDstPixel* out = lineDst;
                            const unsigned char* src = map + aLineOffset[y];
                            unsigned int skipped = 0;
                            unsigned char packet = *src;
                            unsigned char code = packet >> 5;
                            unsigned int runLength = (packet & 31) + 1;
                            ++src;

                            while (skipped + runLength <=
                                   static_cast<unsigned int>(sx)) {
                                skipped += runLength;
                                if (code == kOpaqueRunCode)
                                    src += runLength;
                                packet = *src;
                                code = packet >> 5;
                                runLength = (packet & 31) + 1;
                                ++src;
                            }
                            runLength += skipped - sx;
                            if (code == kOpaqueRunCode)
                                src += sx - skipped;

                            unsigned int remaining = sw;
                            do {
                                assert(runLength > 0);
                                if (runLength > remaining)
                                    runLength = remaining;
                                if (code == kOpaqueRunCode) {
                                    unsigned int count = runLength;
                                    do {
                                        *--out = palette[*src++];
                                    } while (--count);
                                } else {
                                    out -= runLength;
                                }
                                remaining -= runLength;
                                if (!remaining)
                                    break;
                                packet = *src;
                                code = packet >> 5;
                                runLength = (packet & 31) + 1;
                                ++src;
                            } while (remaining);
                            lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                                static_cast<unsigned char*>(static_cast<void*>(lineDst)) + dpitch));
                        }
                    }
                }
            } else {
                if (!hFlipped) {
                    TDstPixel* lineDst =
                        static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(dst)) +
                        (dy + sh - 1) * dpitch + dx * 2));

                    if (EncodingMethod == eEncodeRaw) {
                        unsigned char* line = map + sy * Pitch + sx;
                        do {
                            TDstPixel* out = lineDst;
                            unsigned char* src = line;
                            int remaining = sw;
                            switch (remaining & 7) {
                                do {
                                case eRawRowUnroll8:
                                    *out++ = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll7:
                                    *out++ = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll6:
                                    *out++ = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll5:
                                    *out++ = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll4:
                                    *out++ = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll3:
                                    *out++ = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll2:
                                    *out++ = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll1:
                                    *out++ = palette[*src++];
                                    --remaining;
                                } while (remaining > 0);
                            }
                            lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                                static_cast<unsigned char*>(static_cast<void*>(lineDst)) - dpitch));
                            line += Pitch;
                        } while (--sh > 0);
                    } else {
                        for (int y = sy; y < sy + sh; ++y) {
                            TDstPixel* out = lineDst;
                            const unsigned char* src = map + aLineOffset[y];
                            unsigned int skipped = 0;
                            unsigned char packet = *src;
                            unsigned char code = packet >> 5;
                            unsigned int runLength = (packet & 31) + 1;
                            ++src;

                            while (skipped + runLength <=
                                   static_cast<unsigned int>(sx)) {
                                skipped += runLength;
                                if (code == kOpaqueRunCode)
                                    src += runLength;
                                packet = *src;
                                code = packet >> 5;
                                runLength = (packet & 31) + 1;
                                ++src;
                            }
                            runLength += skipped - sx;
                            if (code == kOpaqueRunCode)
                                src += sx - skipped;

                            unsigned int remaining = sw;
                            do {
                                assert(runLength > 0);
                                if (runLength > remaining)
                                    runLength = remaining;
                                if (code == kOpaqueRunCode) {
                                    unsigned int count = runLength;
                                    do {
                                        *out++ = palette[*src++];
                                    } while (--count);
                                } else {
                                    out += runLength;
                                }
                                remaining -= runLength;
                                if (!remaining)
                                    break;
                                packet = *src;
                                code = packet >> 5;
                                runLength = (packet & 31) + 1;
                                ++src;
                            } while (remaining);
                            lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                                static_cast<unsigned char*>(static_cast<void*>(lineDst)) - dpitch));
                        }
                    }
                } else {
                    TDstPixel* lineDst =
                        static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(dst)) +
                        (dy + sh - 1) * dpitch + (dx + sw) * 2));

                    if (EncodingMethod == eEncodeRaw) {
                        unsigned char* line = map + sy * Pitch + sx;
                        do {
                            TDstPixel* out = lineDst;
                            unsigned char* src = line;
                            int remaining = sw;
                            switch (remaining & 7) {
                                do {
                                case eRawRowUnroll8:
                                    *--out = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll7:
                                    *--out = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll6:
                                    *--out = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll5:
                                    *--out = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll4:
                                    *--out = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll3:
                                    *--out = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll2:
                                    *--out = palette[*src++];
                                    --remaining;
                                case eRawRowUnroll1:
                                    *--out = palette[*src++];
                                    --remaining;
                                } while (remaining > 0);
                            }
                            lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                                static_cast<unsigned char*>(static_cast<void*>(lineDst)) - dpitch));
                            line += Pitch;
                        } while (--sh > 0);
                    } else {
                        for (int y = sy; y < sy + sh; ++y) {
                            TDstPixel* out = lineDst;
                            const unsigned char* src = map + aLineOffset[y];
                            unsigned int skipped = 0;
                            unsigned char packet = *src;
                            unsigned char code = packet >> 5;
                            unsigned int runLength = (packet & 31) + 1;
                            ++src;

                            while (skipped + runLength <=
                                   static_cast<unsigned int>(sx)) {
                                skipped += runLength;
                                if (code == kOpaqueRunCode)
                                    src += runLength;
                                packet = *src;
                                code = packet >> 5;
                                runLength = (packet & 31) + 1;
                                ++src;
                            }
                            runLength += skipped - sx;
                            if (code == kOpaqueRunCode)
                                src += sx - skipped;

                            unsigned int remaining = sw;
                            do {
                                assert(runLength > 0);
                                if (runLength > remaining)
                                    runLength = remaining;
                                if (code == kOpaqueRunCode) {
                                    unsigned int count = runLength;
                                    do {
                                        *--out = palette[*src++];
                                    } while (--count);
                                } else {
                                    out -= runLength;
                                }
                                remaining -= runLength;
                                if (!remaining)
                                    break;
                                packet = *src;
                                code = packet >> 5;
                                runLength = (packet & 31) + 1;
                                ++src;
                            } while (remaining);
                            lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                                static_cast<unsigned char*>(static_cast<void*>(lineDst)) - dpitch));
                        }
                    }
                }
            }
        }
    }
}

// The tileset shadow pass: same packed-row walk as DrawTile above, where the
// palette write becomes a blend of what is already on the destination.
// Nothing here reads `pal` - the parameter survives because CSprite's two
// wrappers pass it - and nothing reads the raw encoding either, which is why
// the body opens by returning on eEncodeRaw instead of carrying DrawTile's
// unrolled raw arm.

// Only two blends exist: codes 1 and 2 take three quarters of the
// destination (`(p>>2)&div4mask + (p>>1)&div2mask`), 3 and 4 take a half,
// code 7's opaque run is skipped over rather than drawn, and every other
// code just advances.

void CSpriteFrame::DrawTileShadow(int sx, int sy, int sw, int sh,
                                  unsigned short* dst, int dx, int dy, int dw,
                                  int dh, int dpitch, TPalette16& pal,
                                  bool hFlipped,
                                  bool vFlipped) const
{
    typedef unsigned short TOffset;
    typedef unsigned short TDstPixel;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    if (EncodingMethod == eEncodeRaw)
        return;

    assert(EncodingMethod == eEncodeTilesetRLE);
    Clip(sx, sy, sw, sh, dx, dy, dw, dh, hFlipped, vFlipped);
    if (sw > 0) {
        if (sh > 0) {
            const TOffset* lineOffset =
                static_cast<const TOffset*>(
                    static_cast<const void*>(map));
            if (!vFlipped) {
                if (!hFlipped) {
                    TDstPixel* lineDst =
                        static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(dst)) +
                        dy * dpitch + dx * 2));

                    for (int y = sy; y < sy + sh; ++y) {
                        TDstPixel* out = lineDst;
                        const unsigned char* src = map + lineOffset[y];
                        unsigned int skipped = 0;
                        unsigned char packet = *src;
                        unsigned char code = packet >> 5;
                        unsigned int runLength = (packet & 31) + 1;
                        ++src;

                        while (skipped + runLength <=
                               static_cast<unsigned int>(sx)) {
                            skipped += runLength;
                            if (code == kOpaqueRunCode)
                                src += runLength;
                            packet = *src;
                            code = packet >> 5;
                            runLength = (packet & 31) + 1;
                            ++src;
                        }
                        runLength += skipped - sx;
                        if (code == kOpaqueRunCode)
                            src += sx - skipped;

                        unsigned int remaining = sw;
                        do {
                            assert(runLength > 0);
                            if (runLength > remaining)
                                runLength = remaining;
                            if (code == kOpaqueRunCode) {
                                out += runLength;
                                src += runLength;
                            } else {
                                switch (code) {
                                case eRleControlShadow75:
                                case eRleControlShadow2: {
                                    unsigned int count = runLength;
                                    do {
                                        *out = ((*out >> 1) & div2mask)
                                             + ((*out >> 2) & div4mask);
                                        ++out;
                                    } while (--count);
                                    break;
                                }
                                case eRleControlShadow3:
                                case eRleControlShadow50: {
                                    unsigned int count = runLength;
                                    do {
                                        unsigned int color = *out;
                                        *out = (color >> 1) & div2mask;
                                        ++out;
                                    } while (--count);
                                    break;
                                }
                                default:
                                    out += runLength;
                                    break;
                                }
                            }
                            remaining -= runLength;
                            if (!remaining)
                                break;
                            packet = *src;
                            code = packet >> 5;
                            runLength = (packet & 31) + 1;
                            ++src;
                        } while (remaining);

                        lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                            static_cast<unsigned char*>(static_cast<void*>(lineDst)) + dpitch));
                    }
                } else {
                    TDstPixel* lineDst =
                        static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(dst)) +
                        dy * dpitch + (dx + sw) * 2));

                    for (int y = sy; y < sy + sh; ++y) {
                        TDstPixel* out = lineDst;
                        const unsigned char* src = map + lineOffset[y];
                        unsigned int skipped = 0;
                        unsigned char packet = *src;
                        unsigned char code = packet >> 5;
                        unsigned int runLength = (packet & 31) + 1;
                        ++src;

                        while (skipped + runLength <=
                               static_cast<unsigned int>(sx)) {
                            skipped += runLength;
                            if (code == kOpaqueRunCode)
                                src += runLength;
                            packet = *src;
                            code = packet >> 5;
                            runLength = (packet & 31) + 1;
                            ++src;
                        }
                        runLength += skipped - sx;
                        if (code == kOpaqueRunCode)
                            src += sx - skipped;

                        unsigned int remaining = sw;
                        do {
                            assert(runLength > 0);
                            if (runLength > remaining)
                                runLength = remaining;
                            if (code == kOpaqueRunCode) {
                                out -= runLength;
                                src += runLength;
                            } else {
                                switch (code) {
                                case eRleControlShadow75:
                                case eRleControlShadow2: {
                                    unsigned int count = runLength;
                                    do {
                                        --out;
                                        *out = ((*out >> 1) & div2mask)
                                             + ((*out >> 2) & div4mask);
                                    } while (--count);
                                    break;
                                }
                                case eRleControlShadow3:
                                case eRleControlShadow50: {
                                    unsigned int count = runLength;
                                    do {
                                        --out;
                                        *out = (*out >> 1) & div2mask;
                                    } while (--count);
                                    break;
                                }
                                default:
                                    out -= runLength;
                                    break;
                                }
                            }
                            remaining -= runLength;
                            if (!remaining)
                                break;
                            packet = *src;
                            code = packet >> 5;
                            runLength = (packet & 31) + 1;
                            ++src;
                        } while (remaining);

                        lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                            static_cast<unsigned char*>(static_cast<void*>(lineDst)) + dpitch));
                    }
                }
            } else {
                if (!hFlipped) {
                    TDstPixel* lineDst =
                        static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(dst)) +
                        (dy + sh - 1) * dpitch + dx * 2));

                    for (int y = sy; y < sy + sh; ++y) {
                        TDstPixel* out = lineDst;
                        const unsigned char* src = map + lineOffset[y];
                        unsigned int skipped = 0;
                        unsigned char packet = *src;
                        unsigned char code = packet >> 5;
                        unsigned int runLength = (packet & 31) + 1;
                        ++src;

                        while (skipped + runLength <=
                               static_cast<unsigned int>(sx)) {
                            skipped += runLength;
                            if (code == kOpaqueRunCode)
                                src += runLength;
                            packet = *src;
                            code = packet >> 5;
                            runLength = (packet & 31) + 1;
                            ++src;
                        }
                        runLength += skipped - sx;
                        if (code == kOpaqueRunCode)
                            src += sx - skipped;

                        unsigned int remaining = sw;
                        do {
                            assert(runLength > 0);
                            if (runLength > remaining)
                                runLength = remaining;
                            if (code == kOpaqueRunCode) {
                                out += runLength;
                                src += runLength;
                            } else {
                                switch (code) {
                                case eRleControlShadow75:
                                case eRleControlShadow2: {
                                    unsigned int count = runLength;
                                    do {
                                        *out = ((*out >> 1) & div2mask)
                                             + ((*out >> 2) & div4mask);
                                        ++out;
                                    } while (--count);
                                    break;
                                }
                                case eRleControlShadow3:
                                case eRleControlShadow50: {
                                    unsigned int count = runLength;
                                    do {
                                        unsigned int color = *out;
                                        *out = (color >> 1) & div2mask;
                                        ++out;
                                    } while (--count);
                                    break;
                                }
                                default:
                                    out += runLength;
                                    break;
                                }
                            }
                            remaining -= runLength;
                            if (!remaining)
                                break;
                            packet = *src;
                            code = packet >> 5;
                            runLength = (packet & 31) + 1;
                            ++src;
                        } while (remaining);

                        lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                            static_cast<unsigned char*>(static_cast<void*>(lineDst)) - dpitch));
                    }
                } else {
                    TDstPixel* lineDst =
                        static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(dst)) +
                        (dy + sh - 1) * dpitch + (dx + sw) * 2));

                    for (int y = sy; y < sy + sh; ++y) {
                        TDstPixel* out = lineDst;
                        const unsigned char* src = map + lineOffset[y];
                        unsigned int skipped = 0;
                        unsigned char packet = *src;
                        unsigned char code = packet >> 5;
                        unsigned int runLength = (packet & 31) + 1;
                        ++src;

                        while (skipped + runLength <=
                               static_cast<unsigned int>(sx)) {
                            skipped += runLength;
                            if (code == kOpaqueRunCode)
                                src += runLength;
                            packet = *src;
                            code = packet >> 5;
                            runLength = (packet & 31) + 1;
                            ++src;
                        }
                        runLength += skipped - sx;
                        if (code == kOpaqueRunCode)
                            src += sx - skipped;

                        unsigned int remaining = sw;
                        do {
                            assert(runLength > 0);
                            if (runLength > remaining)
                                runLength = remaining;
                            if (code == kOpaqueRunCode) {
                                out -= runLength;
                                src += runLength;
                            } else {
                                switch (code) {
                                case eRleControlShadow75:
                                case eRleControlShadow2: {
                                    unsigned int count = runLength;
                                    do {
                                        --out;
                                        *out = ((*out >> 1) & div2mask)
                                             + ((*out >> 2) & div4mask);
                                    } while (--count);
                                    break;
                                }
                                case eRleControlShadow3:
                                case eRleControlShadow50: {
                                    unsigned int count = runLength;
                                    do {
                                        --out;
                                        *out = (*out >> 1) & div2mask;
                                    } while (--count);
                                    break;
                                }
                                default:
                                    out -= runLength;
                                    break;
                                }
                            }
                            remaining -= runLength;
                            if (!remaining)
                                break;
                            packet = *src;
                            code = packet >> 5;
                            runLength = (packet & 31) + 1;
                            ++src;
                        } while (remaining);

                        lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                            static_cast<unsigned char*>(static_cast<void*>(lineDst)) - dpitch));
                    }
                }
            }
        }
    }
}

void CSpriteFrame::DrawCombatHero(int sx, int sy, int sw, int sh,
                                  unsigned short* dst, int dx, int dy,
                                  int dw, int dh, int dpitch,
                                  TPalette16& pal, bool hflip) const
{
    DrawCreature(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip, 0);
}

// The general-RLE spell-effect pass. Without alpha it is Draw's transparent
// blit verbatim (`tblit` true), so the whole body below is the alpha case:
// literal runs are blended half-and-half against what is already on the
// destination, and every encoded control run is skipped rather than filled -
// which is the one place it departs from Draw, whose non-literal arm
// installs palette[code].

// Both delegations follow Draw: the tileset/raw encodings go to DrawTile
// with a trailing false, the adventure-object encoding through DrawHeroAlpha
// to DrawAdvObjWithFlagAlpha. The delegated member is spelled `Draw`.
void CSpriteFrame::DrawSpellEffect(int sx, int sy, int sw, int sh,
                                   unsigned short* dst, int dx, int dy, int dw,
                                   int dh, int dpitch, TPalette16& pal,
                                   bool hflip,
                                   bool alpha) const
{
    typedef unsigned int TOffset;
    typedef unsigned short TDstPixel;

    if (!alpha) {
        Draw(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip, true);
        return;
    }

    if (EncodingMethod == eEncodeTilesetRLE || EncodingMethod == eEncodeRaw) {
        DrawTile(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch,
                 pal, hflip, false);
        return;
    }
    else if (EncodingMethod == eEncodeAdvObjRLE) {
        DrawHeroAlpha(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch, pal, hflip);
        return;
    }

    assert(EncodingMethod == eEncodeGeneralRLE);
    const TOffset* lineOffset;
    static const unsigned char kOpaqueRunCode = kGeneralRLEOpaqueRunCode;
    Clip(sx, sy, sw, sh, dx, dy, dw, dh, hflip, false);

    if (sw > 0 && sh > 0) {
        lineOffset =
            static_cast<const TOffset*>(static_cast<const void*>(map));
        const TDstPixel* const palette = pal.Palette;
        if (!hflip) {
            TDstPixel* lineDst =
                static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst))
                + dy * dpitch + dx * 2));

            for (int y = sy; y < sy + sh; ++y) {
                TDstPixel* out = lineDst;
                unsigned int skipped = 0;
                const unsigned char* src = map + lineOffset[y];
                unsigned char code = *src++;
                unsigned int runLength = *src++ + 1;
                assert(runLength > 0);

                while (skipped + runLength <= static_cast<unsigned int>(sx)) {
                    skipped += runLength;
                    if (code == kOpaqueRunCode)
                        src += runLength;
                    code = *src++;
                    runLength = *src++ + 1;
                }

                runLength += skipped - sx;
                if (code == kOpaqueRunCode)
                    src += sx - skipped;

                unsigned int remaining = sw;
                do {
                    assert(runLength > 0);
                    if (runLength > remaining)
                        runLength = remaining;
                    if (code == kOpaqueRunCode) {
                        unsigned int count = runLength;
                        do {
                            *out = (div2mask
                                    & (palette[*src++] >> 1))
                                 + (div2mask & (*out >> 1));
                            ++out;
                        } while (--count);
                    } else {
                        out += runLength;
                    }
                    remaining -= runLength;
                    if (!remaining)
                        break;
                    code = *src++;
                    runLength = *src++ + 1;
                } while (remaining);

                lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                    static_cast<unsigned char*>(static_cast<void*>(lineDst)) + dpitch));
            }
        } else {
            TDstPixel* lineDst =
                static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst))
                + dy * dpitch + (dx + sw) * 2));

            for (int y = sy; y < sy + sh; ++y) {
                TDstPixel* out = lineDst;
                unsigned int skipped = 0;
                const unsigned char* src = map + lineOffset[y];
                unsigned char code = *src++;
                unsigned int runLength = *src++ + 1;
                assert(runLength > 0);

                while (skipped + runLength <= static_cast<unsigned int>(sx)) {
                    skipped += runLength;
                    if (code == kOpaqueRunCode)
                        src += runLength;
                    code = *src++;
                    runLength = *src++ + 1;
                }

                runLength += skipped - sx;
                if (code == kOpaqueRunCode)
                    src += sx - skipped;

                unsigned int remaining = sw;
                do {
                    assert(runLength > 0);
                    if (runLength > remaining)
                        runLength = remaining;
                    if (code == kOpaqueRunCode) {
                        unsigned int count = runLength;
                        do {
                            --out;
                            *out = (div2mask
                                    & (palette[*src++] >> 1))
                                 + (div2mask & (*out >> 1));
                        } while (--count);
                    } else {
                        out -= runLength;
                    }
                    remaining -= runLength;
                    if (!remaining)
                        break;
                    code = *src++;
                    runLength = *src++ + 1;
                } while (remaining);

                lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                    static_cast<unsigned char*>(static_cast<void*>(lineDst)) + dpitch));
            }
        }
    }
}

void CSpriteFrame::ClipScaled50(int& sx, int& sy, int& sw, int& sh,
                                    int& dx, int& dy, int dw, int dh,
                                    bool bHFlip, bool bVFlip) const
{
    int scaledWidth = (Width + 1) >> 1;
    int scaledHeight = (Height + 1) >> 1;
    if (bHFlip)
        sx = scaledWidth - (sx + sw);
    if (bVFlip)
        sy = scaledHeight - (sy + sh);
    if (dx < 0) {
        if (!bHFlip)
            sx -= dx;
        sw += dx;
        dx = 0;
    }
    if (dy < 0) {
        if (!bVFlip)
            sy -= dy;
        sh += dy;
        dy = 0;
    }
    if (sw + dx > dw) {
        if (bHFlip)
            sx += sw + dx - dw;
        sw = dw - dx;
    }
    if (sh + dy > dh) {
        if (bVFlip)
            sy += sh + dy - dh;
        sh = dh - dy;
    }
    int scaledCroppedX = (CroppedX + 1) >> 1;
    int scaledCroppedY = (CroppedY + 1) >> 1;
    int scaledCroppedWidth = ((CroppedX + CroppedWidth + 1) >> 1) - scaledCroppedX;
    int scaledCroppedHeight = ((CroppedY + CroppedHeight + 1) >> 1) - scaledCroppedY;
    if (sx < scaledCroppedX) {
        int delta = scaledCroppedX - sx;
        if (!bHFlip)
            dx += delta;
        sw -= delta;
        sx = scaledCroppedX;
    }
    if (sy < scaledCroppedY) {
        int delta = scaledCroppedY - sy;
        if (!bVFlip)
            dy += delta;
        sh -= delta;
        sy = scaledCroppedY;
    }
    int endX = scaledCroppedX + scaledCroppedWidth;
    if (sx + sw > endX) {
        if (bHFlip)
            dx += sx + sw - endX;
        sw = endX - sx;
    }
    int endY = scaledCroppedY + scaledCroppedHeight;
    if (sy + sh > endY) {
        if (bVFlip)
            dy += sy + sh - endY;
        sh = endY - sy;
    }
    sx <<= 1;
    sy <<= 1;
    sw <<= 1;
    sh <<= 1;
    sx -= CroppedX;
    sy -= CroppedY;
}

void CSpriteFrame::DrawAdvObjWithFlagScaled50(int sx, int sy, int sw, int sh,
                                              unsigned short* dst, int dx, int dy,
                                              int dw, int dh, int dpitch,
                                              TPalette16& pal,
                                              unsigned short flagcolor) const
{
    typedef unsigned short TOffset;
    typedef unsigned short TDstPixel;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    assert(EncodingMethod == eEncodeAdvObjRLE);
    ClipScaled50(sx, sy, sw, sh, dx, dy, dw, dh, false, false);
    if (sw <= 0 || sh <= 0)
        return;

    assert(CroppedWidth % kCellWidth == 0);
    unsigned int cellsPerLine = CroppedWidth / kCellWidth;
    const TOffset* const aCellOffset =
        static_cast<const TOffset*>(static_cast<const void*>(map));
    const TDstPixel* const palette = pal.Palette;
    TDstPixel* lineDst = static_cast<TDstPixel*>(static_cast<void*>(
        static_cast<unsigned char*>(static_cast<void*>(dst))
        + dy * dpitch + dx * sizeof(TDstPixel)));
    for (int y = sy; y < sy + sh; y += 2) {
        TDstPixel* out = lineDst;
        unsigned char* src = map + aCellOffset[y * cellsPerLine + sx / kCellWidth];
        unsigned char code;
        unsigned int runLength;
        unsigned int skipped = sx & ~(kCellWidth - 1);
        for (;;) {
            code = *src >> 5;
            runLength = (*src & 31) + 1;
            src++;
            if (skipped + runLength > sx) {
                runLength -= sx - skipped;
                if (code == kOpaqueRunCode)
                    src += sx - skipped;
                skipped = sx;
                break;
            }
            skipped += runLength;
            if (code == kOpaqueRunCode)
                src += runLength;
        }

        bool skip = false;
        unsigned int remaining = sw;
        for (;;) {
            assert(runLength > 0);
            if (runLength > remaining)
                runLength = remaining;
            if (code == kOpaqueRunCode) {
                unsigned int count = runLength;
                if (skip) {
                    src++;
                    count--;
                }
                while (count > 1) {
                    *out++ = palette[*src];
                    src += 2;
                    count -= 2;
                }
                skip = count > 0;
                if (skip)
                    *out++ = palette[*src++];
            }
            else {
                switch (code) {
                case eRleControlOutline5:
                    if (flagcolor != 0) {
                        unsigned int count = runLength;
                        if (skip)
                            count--;
                        while (count > 1) {
                            *out++ = flagcolor;
                            count -= 2;
                        }
                        skip = count > 0;
                        if (skip)
                            *out++ = flagcolor;
                        break;
                    }
                    // Without a flag colour the run falls through.
                default: {
                    unsigned int count = runLength;
                    if (skip)
                        count--;
                    out += (count + 1) / 2;
                    skip = count & 1;
                    break;
                }
                }
            }
            remaining -= runLength;
            if (remaining == 0)
                break;
            code = *src >> 5;
            runLength = (*src & 31) + 1;
            src++;
        }
        lineDst = static_cast<TDstPixel*>(static_cast<void*>(
            static_cast<unsigned char*>(static_cast<void*>(lineDst))
            + dpitch));
    }
}

void CSpriteFrame::DrawAdvObjShadowScaled50(int sx, int sy, int sw, int sh,
                                            unsigned short* dst, int dx, int dy,
                                            int dw, int dh, int dpitch,
                                            TPalette16& pal) const
{
    typedef unsigned short TOffset;
    typedef unsigned short TDstPixel;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    assert(EncodingMethod == eEncodeAdvObjRLE);
    ClipScaled50(sx, sy, sw, sh, dx, dy, dw, dh, false, false);
    if (sw <= 0 || sh <= 0)
        return;

    assert(CroppedWidth % kCellWidth == 0);
    unsigned int cellsPerLine = CroppedWidth / kCellWidth;
    const TOffset* const aCellOffset =
        static_cast<const TOffset*>(static_cast<const void*>(map));
    TDstPixel* lineDst = static_cast<TDstPixel*>(static_cast<void*>(
        static_cast<unsigned char*>(static_cast<void*>(dst))
        + dy * dpitch + dx * sizeof(TDstPixel)));
    for (int y = sy; y < sy + sh; y += 2) {
        TDstPixel* out = lineDst;
        unsigned char* src = map + aCellOffset[y * cellsPerLine + sx / kCellWidth];
        unsigned char code;
        unsigned int runLength;
        unsigned int skipped = sx & ~(kCellWidth - 1);
        for (;;) {
            code = *src >> 5;
            runLength = (*src & 31) + 1;
            src++;
            if (skipped + runLength > sx) {
                runLength -= sx - skipped;
                if (code == kOpaqueRunCode)
                    src += sx - skipped;
                skipped = sx;
                break;
            }
            skipped += runLength;
            if (code == kOpaqueRunCode)
                src += runLength;
        }

        bool skip = false;
        unsigned int remaining = sw;
        for (;;) {
            assert(runLength > 0);
            if (runLength > remaining)
                runLength = remaining;
            if (code == kOpaqueRunCode) {
                unsigned int count = runLength;
                if (skip)
                    count--;
                out += (count + 1) / 2;
                src += runLength;
                skip = count & 1;
            }
            else {
                switch (code) {
                case eRleControlShadow75: {
                    unsigned int count = runLength;
                    if (skip)
                        count--;
                    while (count > 1) {
                        *out = ((*out >> 1) & div2mask)
                                               + ((*out >> 2) & div4mask);
                        out++;
                        count -= 2;
                    }
                    skip = count > 0;
                    if (skip) {
                        *out = ((*out >> 1) & div2mask)
                                               + ((*out >> 2) & div4mask);
                        out++;
                    }
                    break;
                }
                case eRleControlShadow50: {
                    unsigned int count = runLength;
                    if (skip)
                        count--;
                    while (count > 1) {
                        *out = (*out >> 1) & div2mask;
                        out++;
                        count -= 2;
                    }
                    skip = count > 0;
                    if (skip) {
                        *out = (*out >> 1) & div2mask;
                        out++;
                    }
                    break;
                }
                default: {
                    unsigned int count = runLength;
                    if (skip)
                        count--;
                    out += (count + 1) / 2;
                    skip = count & 1;
                    break;
                }
                }
            }
            remaining -= runLength;
            if (remaining == 0)
                break;
            code = *src >> 5;
            runLength = (*src & 31) + 1;
            src++;
        }
        lineDst = static_cast<TDstPixel*>(static_cast<void*>(
            static_cast<unsigned char*>(static_cast<void*>(lineDst))
            + dpitch));
    }
}

void CSpriteFrame::DrawTileScaled50(int sx, int sy, int sw, int sh,
                                    unsigned short* dst, int dx, int dy,
                                    int dw, int dh, int dpitch,
                                    TPalette16& pal, bool hFlipped, bool vFlipped) const
{
    typedef unsigned short TOffset;
    typedef unsigned short TDstPixel;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    assert(EncodingMethod == eEncodeTilesetRLE || EncodingMethod == eEncodeRaw);
    ClipScaled50(sx, sy, sw, sh, dx, dy, dw, dh, hFlipped, vFlipped);
    if (sw <= 0 || sh <= 0)
        return;

    const TOffset* const aLineOffset =
        static_cast<const TOffset*>(static_cast<const void*>(map));
    const TDstPixel* const palette = pal.Palette;
    if (!vFlipped) {
        if (!hFlipped) {
            TDstPixel* lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst))
                + dy * dpitch + dx * sizeof(TDstPixel)));
            if (EncodingMethod == eEncodeRaw) {
                unsigned char* line = map + sy * Pitch + sx;
                do {
                    TDstPixel* out = lineDst;
                    unsigned char* src = line;
                    int remaining = sw;
                    do {
                        *out++ = palette[*src];
                        src += 2;
                        remaining -= 2;
                    } while (remaining > 0);
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst))
                        + dpitch));
                    line += Pitch * 2;
                    sh -= 2;
                } while (sh > 0);
            }
            else {
                for (int y = sy; y < sy + sh; y += 2) {
                    TDstPixel* out = lineDst;
                    unsigned char* src = map + aLineOffset[y];
                    unsigned char code;
                    unsigned int runLength;
                    unsigned int skipped = 0;
                    for (;;) {
                        code = *src >> 5;
                        runLength = (*src & 31) + 1;
                        src++;
                        if (skipped + runLength > sx) {
                            runLength -= sx - skipped;
                            if (code == kOpaqueRunCode)
                                src += sx - skipped;
                            skipped = sx;
                            break;
                        }
                        skipped += runLength;
                        if (code == kOpaqueRunCode)
                            src += runLength;
                    }

                    bool skip = false;
                    unsigned int remaining = sw;
                    for (;;) {
                        assert(runLength > 0);
                        if (runLength > remaining)
                            runLength = remaining;
                        if (code == kOpaqueRunCode) {
                            unsigned int count = runLength;
                            if (skip) {
                                src++;
                                count--;
                            }
                            while (count > 1) {
                                *out++ = palette[*src];
                                src += 2;
                                count -= 2;
                            }
                            skip = count > 0;
                            if (skip)
                                *out++ = palette[*src++];
                        }
                        else {
                            unsigned int count = runLength;
                            if (skip)
                                count--;
                            out += (count + 1) / 2;
                            skip = count & 1;
                        }
                        remaining -= runLength;
                        if (remaining == 0)
                            break;
                        code = *src >> 5;
                        runLength = (*src & 31) + 1;
                        src++;
                    }
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst))
                        + dpitch));
                }
            }
        }
        else {
            TDstPixel* lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst))
                + dy * dpitch + dx * sizeof(TDstPixel) + (sw >> 1) * sizeof(TDstPixel)));
            if (EncodingMethod == eEncodeRaw) {
                unsigned char* line = map + sy * Pitch + sx;
                do {
                    TDstPixel* out = lineDst;
                    unsigned char* src = line;
                    int remaining = sw;
                    do {
                        *--out = palette[*src];
                        src += 2;
                        remaining -= 2;
                    } while (remaining > 0);
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst))
                        + dpitch));
                    line += Pitch * 2;
                    sh -= 2;
                } while (sh > 0);
            }
            else {
                for (int y = sy; y < sy + sh; y += 2) {
                    TDstPixel* out = lineDst;
                    unsigned char* src = map + aLineOffset[y];
                    unsigned char code;
                    unsigned int runLength;
                    unsigned int skipped = 0;
                    for (;;) {
                        code = *src >> 5;
                        runLength = (*src & 31) + 1;
                        src++;
                        if (skipped + runLength > sx) {
                            runLength -= sx - skipped;
                            if (code == kOpaqueRunCode)
                                src += sx - skipped;
                            skipped = sx;
                            break;
                        }
                        skipped += runLength;
                        if (code == kOpaqueRunCode)
                            src += runLength;
                    }

                    bool skip = false;
                    unsigned int remaining = sw;
                    for (;;) {
                        assert(runLength > 0);
                        if (runLength > remaining)
                            runLength = remaining;
                        if (code == kOpaqueRunCode) {
                            unsigned int count = runLength;
                            if (skip) {
                                src++;
                                count--;
                            }
                            while (count > 1) {
                                *--out = palette[*src];
                                src += 2;
                                count -= 2;
                            }
                            skip = count > 0;
                            if (skip)
                                *--out = palette[*src++];
                        }
                        else {
                            unsigned int count = runLength;
                            if (skip)
                                count--;
                            out -= (count + 1) / 2;
                            skip = count & 1;
                        }
                        remaining -= runLength;
                        if (remaining == 0)
                            break;
                        code = *src >> 5;
                        runLength = (*src & 31) + 1;
                        src++;
                    }
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst))
                        + dpitch));
                }
            }
        }
    }
    else {
        if (!hFlipped) {
            TDstPixel* lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst))
                + (dy + (sh >> 1) - 1) * dpitch + dx * sizeof(TDstPixel)));
            if (EncodingMethod == eEncodeRaw) {
                unsigned char* line = map + sy * Pitch + sx;
                do {
                    TDstPixel* out = lineDst;
                    unsigned char* src = line;
                    int remaining = sw;
                    do {
                        *out++ = palette[*src];
                        src += 2;
                        remaining -= 2;
                    } while (remaining > 0);
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst))
                        - dpitch));
                    line += Pitch * 2;
                    sh -= 2;
                } while (sh > 0);
            }
            else {
                for (int y = sy; y < sy + sh; y += 2) {
                    TDstPixel* out = lineDst;
                    unsigned char* src = map + aLineOffset[y];
                    unsigned char code;
                    unsigned int runLength;
                    unsigned int skipped = 0;
                    for (;;) {
                        code = *src >> 5;
                        runLength = (*src & 31) + 1;
                        src++;
                        if (skipped + runLength > sx) {
                            runLength -= sx - skipped;
                            if (code == kOpaqueRunCode)
                                src += sx - skipped;
                            skipped = sx;
                            break;
                        }
                        skipped += runLength;
                        if (code == kOpaqueRunCode)
                            src += runLength;
                    }

                    bool skip = false;
                    unsigned int remaining = sw;
                    for (;;) {
                        assert(runLength > 0);
                        if (runLength > remaining)
                            runLength = remaining;
                        if (code == kOpaqueRunCode) {
                            unsigned int count = runLength;
                            if (skip) {
                                src++;
                                count--;
                            }
                            while (count > 1) {
                                *out++ = palette[*src];
                                src += 2;
                                count -= 2;
                            }
                            skip = count > 0;
                            if (skip)
                                *out++ = palette[*src++];
                        }
                        else {
                            unsigned int count = runLength;
                            if (skip)
                                count--;
                            out += (count + 1) / 2;
                            skip = count & 1;
                        }
                        remaining -= runLength;
                        if (remaining == 0)
                            break;
                        code = *src >> 5;
                        runLength = (*src & 31) + 1;
                        src++;
                    }
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst))
                        - dpitch));
                }
            }
        }
        else {
            TDstPixel* lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst))
                + (dy + (sh >> 1) - 1) * dpitch + dx * sizeof(TDstPixel) + (sw >> 1) * sizeof(TDstPixel)));
            if (EncodingMethod == eEncodeRaw) {
                unsigned char* line = map + sy * Pitch + sx;
                do {
                    TDstPixel* out = lineDst;
                    unsigned char* src = line;
                    int remaining = sw;
                    do {
                        *--out = palette[*src];
                        src += 2;
                        remaining -= 2;
                    } while (remaining > 0);
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst))
                        - dpitch));
                    line += Pitch * 2;
                    sh -= 2;
                } while (sh > 0);
            }
            else {
                for (int y = sy; y < sy + sh; y += 2) {
                    TDstPixel* out = lineDst;
                    unsigned char* src = map + aLineOffset[y];
                    unsigned char code;
                    unsigned int runLength;
                    unsigned int skipped = 0;
                    for (;;) {
                        code = *src >> 5;
                        runLength = (*src & 31) + 1;
                        src++;
                        if (skipped + runLength > sx) {
                            runLength -= sx - skipped;
                            if (code == kOpaqueRunCode)
                                src += sx - skipped;
                            skipped = sx;
                            break;
                        }
                        skipped += runLength;
                        if (code == kOpaqueRunCode)
                            src += runLength;
                    }

                    bool skip = false;
                    unsigned int remaining = sw;
                    for (;;) {
                        assert(runLength > 0);
                        if (runLength > remaining)
                            runLength = remaining;
                        if (code == kOpaqueRunCode) {
                            unsigned int count = runLength;
                            if (skip) {
                                src++;
                                count--;
                            }
                            while (count > 1) {
                                *--out = palette[*src];
                                src += 2;
                                count -= 2;
                            }
                            skip = count > 0;
                            if (skip)
                                *--out = palette[*src++];
                        }
                        else {
                            unsigned int count = runLength;
                            if (skip)
                                count--;
                            out -= (count + 1) / 2;
                            skip = count & 1;
                        }
                        remaining -= runLength;
                        if (remaining == 0)
                            break;
                        code = *src >> 5;
                        runLength = (*src & 31) + 1;
                        src++;
                    }
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst))
                        - dpitch));
                }
            }
        }
    }
}

void CSpriteFrame::ClipScaled25(int& sx, int& sy, int& sw, int& sh,
                                    int& dx, int& dy, int dw, int dh,
                                    bool bHFlip, bool bVFlip) const
{
    int scaledWidth = (Width + 3) >> 2;
    int scaledHeight = (Height + 3) >> 2;
    if (bHFlip)
        sx = scaledWidth - (sx + sw);
    if (bVFlip)
        sy = scaledHeight - (sy + sh);
    if (dx < 0) {
        if (!bHFlip)
            sx -= dx;
        sw += dx;
        dx = 0;
    }
    if (dy < 0) {
        if (!bVFlip)
            sy -= dy;
        sh += dy;
        dy = 0;
    }
    if (sw + dx > dw) {
        if (bHFlip)
            sx += sw + dx - dw;
        sw = dw - dx;
    }
    if (sh + dy > dh) {
        if (bVFlip)
            sy += sh + dy - dh;
        sh = dh - dy;
    }
    int scaledCroppedX = (CroppedX + 3) >> 2;
    int scaledCroppedY = (CroppedY + 3) >> 2;
    int scaledCroppedWidth = ((CroppedX + CroppedWidth + 3) >> 2) - scaledCroppedX;
    int scaledCroppedHeight = ((CroppedY + CroppedHeight + 3) >> 2) - scaledCroppedY;
    if (sx < scaledCroppedX) {
        int delta = scaledCroppedX - sx;
        if (!bHFlip)
            dx += delta;
        sw -= delta;
        sx = scaledCroppedX;
    }
    if (sy < scaledCroppedY) {
        int delta = scaledCroppedY - sy;
        if (!bVFlip)
            dy += delta;
        sh -= delta;
        sy = scaledCroppedY;
    }
    int endX = scaledCroppedX + scaledCroppedWidth;
    if (sx + sw > endX) {
        if (bHFlip)
            dx += sx + sw - endX;
        sw = endX - sx;
    }
    int endY = scaledCroppedY + scaledCroppedHeight;
    if (sy + sh > endY) {
        if (bVFlip)
            dy += sy + sh - endY;
        sh = endY - sy;
    }
    sx <<= 2;
    sy <<= 2;
    sw <<= 2;
    sh <<= 2;
    sx -= CroppedX;
    sy -= CroppedY;
}

void CSpriteFrame::DrawAdvObjWithFlagScaled25(int sx, int sy, int sw, int sh,
                                              unsigned short* dst, int dx, int dy,
                                              int dw, int dh, int dpitch,
                                              TPalette16& pal,
                                              unsigned short flagcolor) const
{
    typedef unsigned short TOffset;
    typedef unsigned short TDstPixel;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    assert(EncodingMethod == eEncodeAdvObjRLE);
    ClipScaled25(sx, sy, sw, sh, dx, dy, dw, dh, false, false);
    if (sw <= 0 || sh <= 0)
        return;

    assert(CroppedWidth % kCellWidth == 0);
    unsigned int cellsPerLine = CroppedWidth / kCellWidth;
    const TOffset* const aCellOffset =
        static_cast<const TOffset*>(static_cast<const void*>(map));
    const TDstPixel* const palette = pal.Palette;
    TDstPixel* lineDst = static_cast<TDstPixel*>(static_cast<void*>(
        static_cast<unsigned char*>(static_cast<void*>(dst))
        + dy * dpitch + dx * sizeof(TDstPixel)));
    for (int y = sy; y < sy + sh; y += 4) {
        TDstPixel* out = lineDst;
        unsigned char* src = map + aCellOffset[y * cellsPerLine + sx / kCellWidth];
        unsigned char code;
        unsigned int runLength;
        unsigned int skipped = sx & ~(kCellWidth - 1);
        for (;;) {
            code = *src >> 5;
            runLength = (*src & 31) + 1;
            src++;
            if (skipped + runLength > sx) {
                runLength -= sx - skipped;
                if (code == kOpaqueRunCode)
                    src += sx - skipped;
                skipped = sx;
                break;
            }
            skipped += runLength;
            if (code == kOpaqueRunCode)
                src += runLength;
        }

        unsigned int skip = 0;
        unsigned int remaining = sw;
        for (;;) {
            assert(runLength > 0);
            if (runLength > remaining)
                runLength = remaining;
            if (code == kOpaqueRunCode) {
                if (skip < runLength) {
                    unsigned int count = runLength - skip;
                    src += skip;
                    while (count > 3) {
                        *out++ = palette[*src];
                        src += 4;
                        count -= 4;
                    }
                    if (count > 0) {
                        *out++ = palette[*src];
                        src += count;
                        skip = 4 - count;
                    }
                    else {
                        skip = 0;
                    }
                }
                else {
                    src += runLength;
                    skip -= runLength;
                }
            }
            else if (skip < runLength) {
                switch (code) {
                case eRleControlOutline5:
                    if (flagcolor != 0) {
                        unsigned int count = runLength - skip;
                        while (count > 3) {
                            *out++ = flagcolor;
                            // Retail bug: this run steps by 2 where every
                            // other quarter-size loop steps by 4, so a flag
                            // run is drawn too wide.
                            count -= 2;
                        }
                        if (count > 0) {
                            *out++ = flagcolor;
                            skip = 4 - count;
                        }
                        else {
                            skip = 0;
                        }
                        break;
                    }
                    // Without a flag colour the run falls through.
                default: {
                    unsigned int count = runLength - skip;
                    out += (count + 3) / 4;
                    skip = (count & 3) > 0 ? 4 - (count & 3) : 0;
                    break;
                }
                }
            }
            else {
                skip -= runLength;
            }
            remaining -= runLength;
            if (remaining == 0)
                break;
            code = *src >> 5;
            runLength = (*src & 31) + 1;
            src++;
        }
        lineDst = static_cast<TDstPixel*>(static_cast<void*>(
            static_cast<unsigned char*>(static_cast<void*>(lineDst))
            + dpitch));
    }
}

void CSpriteFrame::DrawAdvObjShadowScaled25(int sx, int sy, int sw, int sh,
                                            unsigned short* dst, int dx, int dy,
                                            int dw, int dh, int dpitch,
                                            TPalette16& pal) const
{
    typedef unsigned short TOffset;
    typedef unsigned short TDstPixel;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    assert(EncodingMethod == eEncodeAdvObjRLE);
    ClipScaled25(sx, sy, sw, sh, dx, dy, dw, dh, false, false);
    if (sw <= 0 || sh <= 0)
        return;

    assert(CroppedWidth % kCellWidth == 0);
    unsigned int cellsPerLine = CroppedWidth / kCellWidth;
    const TOffset* const aCellOffset =
        static_cast<const TOffset*>(static_cast<const void*>(map));
    TDstPixel* lineDst = static_cast<TDstPixel*>(static_cast<void*>(
        static_cast<unsigned char*>(static_cast<void*>(dst))
        + dy * dpitch + dx * sizeof(TDstPixel)));
    for (int y = sy; y < sy + sh; y += 4) {
        TDstPixel* out = lineDst;
        unsigned char* src = map + aCellOffset[y * cellsPerLine + sx / kCellWidth];
        unsigned char code;
        unsigned int runLength;
        unsigned int skipped = sx & ~(kCellWidth - 1);
        for (;;) {
            code = *src >> 5;
            runLength = (*src & 31) + 1;
            src++;
            if (skipped + runLength > sx) {
                runLength -= sx - skipped;
                if (code == kOpaqueRunCode)
                    src += sx - skipped;
                skipped = sx;
                break;
            }
            skipped += runLength;
            if (code == kOpaqueRunCode)
                src += runLength;
        }

        unsigned int skip = 0;
        unsigned int remaining = sw;
        for (;;) {
            assert(runLength > 0);
            if (runLength > remaining)
                runLength = remaining;
            if (code == kOpaqueRunCode) {
                if (skip < runLength) {
                    unsigned int count = runLength - skip;
                    out += (count + 3) / 4;
                    skip = (count & 3) > 0 ? 4 - (count & 3) : 0;
                }
                else {
                    skip -= runLength;
                }
                src += runLength;
            }
            else if (skip < runLength) {
                switch (code) {
                case eRleControlShadow75: {
                    unsigned int count = runLength - skip;
                    while (count > 3) {
                        *out = ((*out >> 1) & div2mask)
                                               + ((*out >> 2) & div4mask);
                        out++;
                        count -= 4;
                    }
                    if (count > 0) {
                        *out = ((*out >> 1) & div2mask)
                                               + ((*out >> 2) & div4mask);
                        // Retail bug: the partial quarter-size shadow
                        // run does not advance out.
                        skip = 4 - count;
                    }
                    else {
                        skip = 0;
                    }
                    break;
                }
                case eRleControlShadow50: {
                    unsigned int count = runLength - skip;
                    while (count > 3) {
                        *out = (*out >> 1) & div2mask;
                        out++;
                        count -= 4;
                    }
                    if (count > 0) {
                        *out = (*out >> 1) & div2mask;
                        // Retail bug: the partial quarter-size shadow
                        // run does not advance out.
                        skip = 4 - count;
                    }
                    else {
                        skip = 0;
                    }
                    break;
                }
                default: {
                    unsigned int count = runLength - skip;
                    out += (count + 3) / 4;
                    skip = (count & 3) > 0 ? 4 - (count & 3) : 0;
                    break;
                }
                }
            }
            else {
                skip -= runLength;
            }
            remaining -= runLength;
            if (remaining == 0)
                break;
            code = *src >> 5;
            runLength = (*src & 31) + 1;
            src++;
        }
        lineDst = static_cast<TDstPixel*>(static_cast<void*>(
            static_cast<unsigned char*>(static_cast<void*>(lineDst))
            + dpitch));
    }
}

void CSpriteFrame::DrawTileScaled25(int sx, int sy, int sw, int sh,
                                    unsigned short* dst, int dx, int dy,
                                    int dw, int dh, int dpitch,
                                    TPalette16& pal, bool hFlipped, bool vFlipped) const
{
    typedef unsigned short TOffset;
    typedef unsigned short TDstPixel;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    assert(EncodingMethod == eEncodeTilesetRLE || EncodingMethod == eEncodeRaw);
    ClipScaled25(sx, sy, sw, sh, dx, dy, dw, dh, hFlipped, vFlipped);
    if (sw <= 0 || sh <= 0)
        return;

    const TOffset* const aLineOffset =
        static_cast<const TOffset*>(static_cast<const void*>(map));
    const TDstPixel* const palette = pal.Palette;
    if (!vFlipped) {
        if (!hFlipped) {
            TDstPixel* lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst))
                + dy * dpitch + dx * sizeof(TDstPixel)));
            if (EncodingMethod == eEncodeRaw) {
                unsigned char* line = map + sy * Pitch + sx;
                do {
                    TDstPixel* out = lineDst;
                    unsigned char* src = line;
                    int remaining = sw;
                    do {
                        *out++ = palette[*src];
                        src += 4;
                        remaining -= 4;
                    } while (remaining > 0);
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst))
                        + dpitch));
                    line += Pitch * 4;
                    sh -= 4;
                } while (sh > 0);
            }
            else {
                for (int y = sy; y < sy + sh; y += 4) {
                    TDstPixel* out = lineDst;
                    unsigned char* src = map + aLineOffset[y];
                    unsigned char code;
                    unsigned int runLength;
                    unsigned int skipped = 0;
                    for (;;) {
                        code = *src >> 5;
                        runLength = (*src & 31) + 1;
                        src++;
                        if (skipped + runLength > sx) {
                            runLength -= sx - skipped;
                            if (code == kOpaqueRunCode)
                                src += sx - skipped;
                            skipped = sx;
                            break;
                        }
                        skipped += runLength;
                        if (code == kOpaqueRunCode)
                            src += runLength;
                    }

                    unsigned int skip = 0;
                    unsigned int remaining = sw;
                    for (;;) {
                        assert(runLength > 0);
                        if (runLength > remaining)
                            runLength = remaining;
                        if (code == kOpaqueRunCode) {
                            if (skip < runLength) {
                                unsigned int count = runLength - skip;
                                src += skip;
                                while (count > 3) {
                                    *out++ = palette[*src];
                                    src += 4;
                                    count -= 4;
                                }
                                if (count > 0) {
                                    *out++ = palette[*src];
                                    src += count;
                                    skip = 4 - count;
                                }
                                else {
                                    skip = 0;
                                }
                            }
                            else {
                                src += runLength;
                                skip -= runLength;
                            }
                        }
                        else if (skip < runLength) {
                            unsigned int count = runLength - skip;
                            out += (count + 3) / 4;
                            skip = (count & 3) > 0 ? 4 - (count & 3) : 0;
                        }
                        else {
                            skip -= runLength;
                        }
                        remaining -= runLength;
                        if (remaining == 0)
                            break;
                        code = *src >> 5;
                        runLength = (*src & 31) + 1;
                        src++;
                    }
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst))
                        + dpitch));
                }
            }
        }
        else {
            TDstPixel* lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst))
                + dy * dpitch + dx * sizeof(TDstPixel) + (sw >> 2) * sizeof(TDstPixel)));
            if (EncodingMethod == eEncodeRaw) {
                unsigned char* line = map + sy * Pitch + sx;
                do {
                    TDstPixel* out = lineDst;
                    unsigned char* src = line;
                    int remaining = sw;
                    do {
                        *--out = palette[*src];
                        src += 4;
                        remaining -= 4;
                    } while (remaining > 0);
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst))
                        + dpitch));
                    line += Pitch * 4;
                    sh -= 4;
                } while (sh > 0);
            }
            else {
                for (int y = sy; y < sy + sh; y += 4) {
                    TDstPixel* out = lineDst;
                    unsigned char* src = map + aLineOffset[y];
                    unsigned char code;
                    unsigned int runLength;
                    unsigned int skipped = 0;
                    for (;;) {
                        code = *src >> 5;
                        runLength = (*src & 31) + 1;
                        src++;
                        if (skipped + runLength > sx) {
                            runLength -= sx - skipped;
                            if (code == kOpaqueRunCode)
                                src += sx - skipped;
                            skipped = sx;
                            break;
                        }
                        skipped += runLength;
                        if (code == kOpaqueRunCode)
                            src += runLength;
                    }

                    unsigned int skip = 0;
                    unsigned int remaining = sw;
                    for (;;) {
                        assert(runLength > 0);
                        if (runLength > remaining)
                            runLength = remaining;
                        if (code == kOpaqueRunCode) {
                            if (skip < runLength) {
                                unsigned int count = runLength - skip;
                                src += skip;
                                while (count > 3) {
                                    *--out = palette[*src];
                                    src += 4;
                                    count -= 4;
                                }
                                if (count > 0) {
                                    *--out = palette[*src];
                                    src += count;
                                    skip = 4 - count;
                                }
                                else {
                                    skip = 0;
                                }
                            }
                            else {
                                src += runLength;
                                skip -= runLength;
                            }
                        }
                        else if (skip < runLength) {
                            unsigned int count = runLength - skip;
                            out -= (count + 3) / 4;
                            skip = (count & 3) > 0 ? 4 - (count & 3) : 0;
                        }
                        else {
                            skip -= runLength;
                        }
                        remaining -= runLength;
                        if (remaining == 0)
                            break;
                        code = *src >> 5;
                        runLength = (*src & 31) + 1;
                        src++;
                    }
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst))
                        + dpitch));
                }
            }
        }
    }
    else {
        if (!hFlipped) {
            TDstPixel* lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst))
                + (dy + (sh >> 2) - 1) * dpitch + dx * sizeof(TDstPixel)));
            if (EncodingMethod == eEncodeRaw) {
                unsigned char* line = map + sy * Pitch + sx;
                do {
                    TDstPixel* out = lineDst;
                    unsigned char* src = line;
                    int remaining = sw;
                    do {
                        *out++ = palette[*src];
                        src += 4;
                        remaining -= 4;
                    } while (remaining > 0);
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst))
                        - dpitch));
                    line += Pitch * 4;
                    sh -= 4;
                } while (sh > 0);
            }
            else {
                for (int y = sy; y < sy + sh; y += 4) {
                    TDstPixel* out = lineDst;
                    unsigned char* src = map + aLineOffset[y];
                    unsigned char code;
                    unsigned int runLength;
                    unsigned int skipped = 0;
                    for (;;) {
                        code = *src >> 5;
                        runLength = (*src & 31) + 1;
                        src++;
                        if (skipped + runLength > sx) {
                            runLength -= sx - skipped;
                            if (code == kOpaqueRunCode)
                                src += sx - skipped;
                            skipped = sx;
                            break;
                        }
                        skipped += runLength;
                        if (code == kOpaqueRunCode)
                            src += runLength;
                    }

                    unsigned int skip = 0;
                    unsigned int remaining = sw;
                    for (;;) {
                        assert(runLength > 0);
                        if (runLength > remaining)
                            runLength = remaining;
                        if (code == kOpaqueRunCode) {
                            if (skip < runLength) {
                                unsigned int count = runLength - skip;
                                src += skip;
                                while (count > 3) {
                                    *out++ = palette[*src];
                                    src += 4;
                                    count -= 4;
                                }
                                if (count > 0) {
                                    *out++ = palette[*src];
                                    src += count;
                                    skip = 4 - count;
                                }
                                else {
                                    skip = 0;
                                }
                            }
                            else {
                                src += runLength;
                                skip -= runLength;
                            }
                        }
                        else if (skip < runLength) {
                            unsigned int count = runLength - skip;
                            out += (count + 3) / 4;
                            skip = (count & 3) > 0 ? 4 - (count & 3) : 0;
                        }
                        else {
                            skip -= runLength;
                        }
                        remaining -= runLength;
                        if (remaining == 0)
                            break;
                        code = *src >> 5;
                        runLength = (*src & 31) + 1;
                        src++;
                    }
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst))
                        - dpitch));
                }
            }
        }
        else {
            TDstPixel* lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst))
                + (dy + (sh >> 2) - 1) * dpitch + dx * sizeof(TDstPixel) + (sw >> 2) * sizeof(TDstPixel)));
            if (EncodingMethod == eEncodeRaw) {
                unsigned char* line = map + sy * Pitch + sx;
                do {
                    TDstPixel* out = lineDst;
                    unsigned char* src = line;
                    int remaining = sw;
                    do {
                        *--out = palette[*src];
                        src += 4;
                        remaining -= 4;
                    } while (remaining > 0);
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst))
                        - dpitch));
                    line += Pitch * 4;
                    sh -= 4;
                } while (sh > 0);
            }
            else {
                for (int y = sy; y < sy + sh; y += 4) {
                    TDstPixel* out = lineDst;
                    unsigned char* src = map + aLineOffset[y];
                    unsigned char code;
                    unsigned int runLength;
                    unsigned int skipped = 0;
                    for (;;) {
                        code = *src >> 5;
                        runLength = (*src & 31) + 1;
                        src++;
                        if (skipped + runLength > sx) {
                            runLength -= sx - skipped;
                            if (code == kOpaqueRunCode)
                                src += sx - skipped;
                            skipped = sx;
                            break;
                        }
                        skipped += runLength;
                        if (code == kOpaqueRunCode)
                            src += runLength;
                    }

                    unsigned int skip = 0;
                    unsigned int remaining = sw;
                    for (;;) {
                        assert(runLength > 0);
                        if (runLength > remaining)
                            runLength = remaining;
                        if (code == kOpaqueRunCode) {
                            if (skip < runLength) {
                                unsigned int count = runLength - skip;
                                src += skip;
                                while (count > 3) {
                                    *--out = palette[*src];
                                    src += 4;
                                    count -= 4;
                                }
                                if (count > 0) {
                                    *--out = palette[*src];
                                    src += count;
                                    skip = 4 - count;
                                }
                                else {
                                    skip = 0;
                                }
                            }
                            else {
                                src += runLength;
                                skip -= runLength;
                            }
                        }
                        else if (skip < runLength) {
                            unsigned int count = runLength - skip;
                            out -= (count + 3) / 4;
                            skip = (count & 3) > 0 ? 4 - (count & 3) : 0;
                        }
                        else {
                            skip -= runLength;
                        }
                        remaining -= runLength;
                        if (remaining == 0)
                            break;
                        code = *src >> 5;
                        runLength = (*src & 31) + 1;
                        src++;
                    }
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst))
                        - dpitch));
                }
            }
        }
    }
}
