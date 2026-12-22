#include <assert.h>
#include <limits>
#include <string.h>
#pragma hdrstop

#include "csprite.h"
#include "pcx.h"

// Static mask storage, set by SetPixelFormat before sprite drawing.
unsigned short CSpriteFrame::div2mask;
unsigned short CSpriteFrame::div4mask;

// General RLE stores two bytes per run. Code 255 introduces literal
// palette indices. The second byte stores the pixel count minus one.
static const unsigned char kGeneralRLEOpaqueRunCode =
    std::numeric_limits<unsigned char>::max();

static const unsigned int kGeneralRLEMaxRunLength =
    std::numeric_limits<unsigned char>::max() + 1;

// A packed run stores the code in the high three bits and length - 1
// in the low five. General RLE uses a whole byte for each.
const int kPackedLengthBits = 5;
const int kPackedLengthMask = ePackedRleMaxRunLength - 1;

// Offsets are measured in bytes from the start of the encoded map.
typedef unsigned int TGeneralRLEOffset;
typedef unsigned short TTilesetRLEOffset;
typedef unsigned short TAdvObjRLEOffset;

// Each 32-pixel span in an adventure object row has its own offset.
static const unsigned int kCellWidth = 32;

// Every draw writes the screen's pixel format (truecolor.h). Its pixel
// loop is written once, as a template over the destination pixel type,
// and the public draw picks the format after it has clipped:
//
//     16 bits   unsigned short   pal.Palette     colours as given
//     32 bits   TPixel32         pal.Palette32   colours widened
//
// The destination keeps its unsigned short* type in the interface; in
// the 32-bit format it points at TPixel32s. dpitch counts bytes in both,
// dx and dy pixels. An outline or flag colour arrives as RGB565 and is
// widened once per draw; it widens to zero only when it is zero, so the
// tests for a missing colour read the same in both formats.
static inline TPixel32* AsPixel32(unsigned short* dst)
{
    return static_cast<TPixel32*>(static_cast<void*>(dst));
}

// Half and quarter of every channel, the steps of the shadows and of
// the 50/50 blends: a 3/4 shadow is half plus quarter, a 1/2 shadow is
// half, a blend is half of each pixel. The 16-bit masks follow the
// display's channel widths (SetPixelFormat).
static inline unsigned short HalfPixel(unsigned short pixel)
{
    return static_cast<unsigned short>((pixel >> 1) & CSpriteFrame::div2mask);
}

static inline unsigned short QuarterPixel(unsigned short pixel)
{
    return static_cast<unsigned short>((pixel >> 2) & CSpriteFrame::div4mask);
}

static inline TPixel32 HalfPixel(TPixel32 pixel)
{
    return HalfPixel32(pixel);
}

static inline TPixel32 QuarterPixel(TPixel32 pixel)
{
    return QuarterPixel32(pixel);
}

CSpriteFrame::CSpriteFrame()
    : resource(NULL, RType_null),
      DataSize(0), ImageSize(0), EncodingMethod(eEncodeRaw),
      Width(0), Height(0), CroppedWidth(0), CroppedHeight(0),
      CroppedX(0), CroppedY(0), Pitch(0), map(NULL)
{
}

CSpriteFrame::CSpriteFrame(const char* name, int w, int h,
                           TPixel* data, int csize,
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
                           TPixel* data, int csize,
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

// Windows owns the byte array.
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

// After a right shift, clear the bits that crossed a channel boundary.
void CSpriteFrame::SetPixelFormat(unsigned rmask, unsigned gmask,
                                  unsigned bmask)
{
    int rBits = 0;
    int gBits = 0;
    int bBits = 0;
    int i;
    for (i = 0; i < 16; i++)
        if ((1 << i) & rmask)
            rBits++;
    for (i = 0; i < 16; i++)
        if ((1 << i) & gmask)
            gBits++;
    for (i = 0; i < 16; i++)
        if ((1 << i) & bmask)
            bBits++;

    div2mask = ((((1 << rBits) - 1) / 2) << (gBits + bBits))
        | ((((1 << gBits) - 1) / 2) << bBits)
        | (((1 << bBits) - 1) / 2);
    div4mask = ((((1 << rBits) - 1) / 4) << (gBits + bBits))
        | ((((1 << gBits) - 1) / 4) << bBits)
        | (((1 << bBits) - 1) / 4);
}

int CSpriteFrame::get_memory_usage() const
{
    return sizeof(*this) + DataSize;
}

// Convert the PCX to tightly packed rows, top row first.
int CSpriteFrame::importPCXFile(const char* filename)
{
    imgdes pcxfile;
    int result;
    PcxData pdat;

    result = pcxinfo(filename, &pdat);
    if (result)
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

    result = allocimage(&pcxfile, pdat.width, pdat.length,
                        pdat.BPPixel * pdat.Nplanes);
    result = loadpcx(filename, &pcxfile);
    result = flipimage(&pcxfile, &pcxfile);
    for (int y = 0; y < Height; ++y) {
        unsigned char* src = pcxfile.ibuff + y * pcxfile.buffwidth;
        unsigned char* dst = map + y * Width;
        memcpy(dst, src, Width);
    }
    freeimage(&pcxfile);
    return 0;
}

// Count fully transparent rows and columns from each edge.
//
//   ........    topoff = 1
//   ..##.#..
//   ...##...    CroppedWidth = 4, CroppedHeight = 2
//   ........    bottomoff = 1
//   ^^    ^^
// leftoff  rightoff
int CSpriteFrame::importCroppedPCXFile(const char* filename)
{
    imgdes pcxfile;
    int result;
    PcxData pdat;

    result = pcxinfo(filename, &pdat);
    if (result)
        return 1;

    Width = CroppedWidth = pdat.width;
    Height = CroppedHeight = pdat.length;
    Pitch = pdat.width;
    DataSize = ImageSize = Width * Height;
    result = allocimage(&pcxfile, pdat.width, pdat.length,
                        pdat.BPPixel * pdat.Nplanes);
    result = loadpcx(filename, &pcxfile);
    result = flipimage(&pcxfile, &pcxfile);

    unsigned char* src = pcxfile.ibuff;
    unsigned char* dst;
    int leftoff = -1;
    int rightoff = -1;
    int topoff = -1;
    int bottomoff = -1;
    int i;
    for (i = 0; i < Width; ++i) {
        for (int j = 0; j < Height; ++j) {
            if (src[pcxfile.buffwidth * j + i]) {
                leftoff = i;
                break;
            }
        }
        if (leftoff >= 0)
            break;
    }
    for (i = 0; i < Width; ++i) {
        for (int j = 0; j < Height; ++j) {
            if (src[pcxfile.buffwidth * j + Width - i - 1]) {
                rightoff = i;
                break;
            }
        }
        if (rightoff >= 0)
            break;
    }
    for (i = 0; i < Height; ++i) {
        for (int j = 0; j < Width; ++j) {
            if (src[pcxfile.buffwidth * i + j]) {
                topoff = i;
                break;
            }
        }
        if (topoff >= 0)
            break;
    }
    for (i = 0; i < Height; ++i) {
        for (int j = 0; j < Width; ++j) {
            if (src[pcxfile.buffwidth * (Height - i - 1) + j]) {
                bottomoff = i;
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

    dst = map;
    // Retail bug: In an empty frame both offsets stay at -1, so the
    // first row starts before the buffer.
    src = pcxfile.ibuff + topoff * pcxfile.buffwidth + leftoff;
    for (int y = 0; y < CroppedHeight; ++y) {
        memcpy(dst, src, CroppedWidth);
        dst += CroppedWidth;
        src += pcxfile.buffwidth;
    }
    // Retail bug: GetPixel uses this stride even after a horizontal crop.
    // The packed rows above are only CroppedWidth bytes apart.
    Pitch = pdat.width;
    freeimage(&pcxfile);
    return 0;
}

// Coordinates are relative to the original frame. Return transparent
// outside the crop, otherwise find the run containing x.
CSpriteFrame::TPixel CSpriteFrame::GetPixel(int x, int y) const
{
    x -= CroppedX;
    if (x < 0 || x >= CroppedWidth)
        return 0;
    y -= CroppedY;
    if (y < 0 || y >= CroppedHeight)
        return 0;

    // Unknown encoding methods have no pixel to decode.
    TPixel pixel = 0;
    switch (EncodingMethod) {
    case eEncodeRaw:
        pixel = map[y * Pitch + x];
        break;
    case eEncodeGeneralRLE: {
        const TGeneralRLEOffset* aLineOffset =
            static_cast<const TGeneralRLEOffset*>(static_cast<const void*>(map));
        const unsigned char* src = map + aLineOffset[y];
        unsigned int skipped = 0;
        unsigned char code;
        unsigned int runLength;
        for (;;) {
            code = *src++;
            runLength = *src++ + 1;
            if (skipped + runLength > static_cast<unsigned int>(x)) {
                if (code == kGeneralRLEOpaqueRunCode)
                    pixel = src[x - skipped];
                else
                    pixel = code;
                break;
            }
            skipped += runLength;
            if (code == kGeneralRLEOpaqueRunCode)
                src += runLength;
        }
        break;
    }
    case eEncodeTilesetRLE: {
        const TTilesetRLEOffset* aLineOffset =
            static_cast<const TTilesetRLEOffset*>(static_cast<const void*>(map));
        const unsigned char* src = map + aLineOffset[y];
        unsigned int skipped = 0;
        unsigned char code;
        unsigned int runLength;
        for (;;) {
            code = *src >> kPackedLengthBits;
            runLength = (*src & kPackedLengthMask) + 1;
            ++src;
            if (skipped + runLength > static_cast<unsigned int>(x)) {
                if (code == ePackedRleLiteral)
                    pixel = src[x - skipped];
                else
                    pixel = code;
                break;
            }
            skipped += runLength;
            if (code == ePackedRleLiteral)
                src += runLength;
        }
        break;
    }
    case eEncodeAdvObjRLE: {
        assert(CroppedWidth % kCellWidth == 0);
        const TAdvObjRLEOffset* aCellOffset =
            static_cast<const TAdvObjRLEOffset*>(static_cast<const void*>(map));
        unsigned int cellsPerLine = CroppedWidth / kCellWidth;
        const unsigned char* src =
            map + aCellOffset[y * cellsPerLine + x / kCellWidth];
        unsigned int skipped = x - x % kCellWidth;
        unsigned char code;
        unsigned int runLength;
        for (;;) {
            code = *src >> kPackedLengthBits;
            runLength = (*src & kPackedLengthMask) + 1;
            ++src;
            if (skipped + runLength > static_cast<unsigned int>(x)) {
                if (code == ePackedRleLiteral)
                    pixel = src[x - skipped];
                else
                    pixel = code;
                break;
            }
            skipped += runLength;
            if (code == ePackedRleLiteral)
                src += runLength;
        }
        break;
    }
    case kNumEncodingMethods:
        break;
    }
    return pixel;
}

// Crop a raw frame in memory using the same edge scans as the PCX importer.
int CSpriteFrame::Crop()
{
    unsigned char* src = map;
    unsigned char* dst;
    int leftoff = -1;
    int rightoff = -1;
    int topoff = -1;
    int bottomoff = -1;
    int i;
    for (i = 0; i < Width; ++i) {
        for (int j = 0; j < Height; ++j) {
            if (src[Width * j + i]) {
                leftoff = i;
                break;
            }
        }
        if (leftoff >= 0)
            break;
    }
    for (i = 0; i < Width; ++i) {
        for (int j = 0; j < Height; ++j) {
            if (src[Width * j + Width - i - 1]) {
                rightoff = i;
                break;
            }
        }
        if (rightoff >= 0)
            break;
    }
    for (i = 0; i < Height; ++i) {
        for (int j = 0; j < Width; ++j) {
            if (src[Width * i + j]) {
                topoff = i;
                break;
            }
        }
        if (topoff >= 0)
            break;
    }
    for (i = 0; i < Height; ++i) {
        for (int j = 0; j < Width; ++j) {
            if (src[Width * (Height - i - 1) + j]) {
                bottomoff = i;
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
    dst = newMap;
    // Retail bug: An empty frame leaves both offsets at -1.
    src = map + topoff * Width + leftoff;
    for (int y = 0; y < CroppedHeight; ++y) {
        memcpy(dst, src, CroppedWidth);
        dst += CroppedWidth;
        src += Width;
    }
    // Retail bug: The packed rows may be narrower than this stride.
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
    case eEncodeRaw:
    case kNumEncodingMethods:
        break;
    }
}

// Count the output bytes before allocating the new map, then repeat the
// scan to write it. Indices 0 through 9 have their own run codes.
// All higher indices share a literal run of up to 256 pixels.
void CSpriteFrame::EncodeGeneral()
{
    typedef unsigned int TOffset;

    static const unsigned char kOpaqueRunCode = kGeneralRLEOpaqueRunCode;
    static const unsigned int kMaxRunLength = kGeneralRLEMaxRunLength;
    unsigned int newDataSize = CroppedHeight * sizeof(TOffset);
    unsigned char* source = map;
    unsigned int linesToGo = CroppedHeight;
    do {
        newDataSize += 2;
        unsigned char code =
            source[0] < GENERAL_RLE_FIRST_COLOR ? source[0] : kOpaqueRunCode;
        unsigned int run = 0;
        int x = 1;
        for (;;) {
            ++run;
            if (code == kOpaqueRunCode)
                ++newDataSize;
            if (x >= CroppedWidth)
                break;
            unsigned char nextCode =
                source[x] < GENERAL_RLE_FIRST_COLOR ? source[x] : kOpaqueRunCode;
            if (nextCode != code || run == kMaxRunLength) {
                newDataSize += 2;
                code = nextCode;
                run = 0;
            }
            ++x;
        }
        source += CroppedWidth;
    } while (--linesToGo > 0);

    unsigned char* newMap = new unsigned char[newDataSize];
    TOffset* pLineOffset = static_cast<TOffset*>(static_cast<void*>(newMap));
    TOffset curOffset = CroppedHeight * sizeof(TOffset);
    source = map;
    linesToGo = CroppedHeight;
    do {
        *pLineOffset++ = curOffset;
        unsigned char code =
            source[0] < GENERAL_RLE_FIRST_COLOR ? source[0] : kOpaqueRunCode;
        newMap[curOffset++] = code;
        unsigned char* runLength = newMap + curOffset++;
        unsigned int run = 0;
        int x = 1;
        for (;;) {
            ++run;
            if (code == kOpaqueRunCode)
                newMap[curOffset++] = source[x - 1];
            if (x >= CroppedWidth)
                break;
            unsigned char nextCode =
                source[x] < GENERAL_RLE_FIRST_COLOR ? source[x] : kOpaqueRunCode;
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
    } while (--linesToGo > 0);
    assert(curOffset == newDataSize);
    delete[] map;
    map = newMap;
    DataSize = newDataSize;
    EncodingMethod = eEncodeGeneralRLE;
}

// Tiles containing only colors stay raw. Indices 0 through 4 require
// packed runs for transparency or shadows.
void CSpriteFrame::EncodeTileset()
{
    typedef unsigned short TOffset;

    bool hasControlPixels = false;
    for (int i = 0; i < DataSize; ++i) {
        if (map[i] < TILESET_RLE_FIRST_COLOR) {
            hasControlPixels = true;
            break;
        }
    }
    if (hasControlPixels) {
        static const unsigned int kOpaqueRunCode = ePackedRleLiteral;
        static const unsigned int kMaxRunLength = ePackedRleMaxRunLength;
        unsigned int newDataSize = CroppedHeight * sizeof(TOffset);
        unsigned char* source = map;
        unsigned int linesToGo = CroppedHeight;
        do {
            ++newDataSize;
            unsigned char code =
                source[0] < TILESET_RLE_FIRST_COLOR ? source[0] : kOpaqueRunCode;
            unsigned int run = 0;
            int x = 1;
            for (;;) {
                ++run;
                if (code == kOpaqueRunCode)
                    ++newDataSize;
                if (x >= CroppedWidth)
                    break;
                unsigned char nextCode =
                    source[x] < TILESET_RLE_FIRST_COLOR ? source[x] : kOpaqueRunCode;
                if (nextCode != code || run == kMaxRunLength) {
                    ++newDataSize;
                    code = nextCode;
                    run = 0;
                }
                ++x;
            }
            source += CroppedWidth;
        } while (--linesToGo > 0);

        unsigned char* newMap = new unsigned char[newDataSize];
        TOffset* pLineOffset = static_cast<TOffset*>(static_cast<void*>(newMap));
        TOffset curOffset = static_cast<TOffset>(CroppedHeight * sizeof(TOffset));
        source = map;
        linesToGo = CroppedHeight;
        do {
            *pLineOffset++ = curOffset;
            unsigned char code =
                source[0] < TILESET_RLE_FIRST_COLOR ? source[0] : kOpaqueRunCode;
            newMap[curOffset] = static_cast<unsigned char>(code << kPackedLengthBits);
            unsigned char* control = newMap + curOffset++;
            unsigned int run = 0;
            int x = 1;
            for (;;) {
                ++run;
                if (code == kOpaqueRunCode)
                    newMap[curOffset++] = source[x - 1];
                if (x >= CroppedWidth)
                    break;
                unsigned char nextCode =
                    source[x] < TILESET_RLE_FIRST_COLOR ? source[x] : kOpaqueRunCode;
                if (nextCode != code || run == kMaxRunLength) {
                    *control |= static_cast<unsigned char>(run - 1);
                    code = nextCode;
                    newMap[curOffset] = static_cast<unsigned char>(code << kPackedLengthBits);
                    control = newMap + curOffset++;
                    run = 0;
                }
                ++x;
            }
            *control |= static_cast<unsigned char>(run - 1);
            source += CroppedWidth;
        } while (--linesToGo > 0);
        assert(curOffset == newDataSize);
        delete[] map;
        map = newMap;
        DataSize = newDataSize;
        EncodingMethod = eEncodeTilesetRLE;
    }
}

// Pad the crop to cell boundaries with index zero. Even adjacent runs
// of one color split at the boundary, so each cell can be drawn alone.
//
//     x     0           32           64
//           |------------|------------|
//     crop      [################)
//     pad   ....#########|#######.....
//     row   ^            ^              one offset per cell
void CSpriteFrame::EncodeAdvObj()
{
    typedef unsigned short TOffset;

    static const unsigned int kOpaqueRunCode = ePackedRleLiteral;
    static const unsigned int kMaxRunLength = ePackedRleMaxRunLength;
    int croppedRight = CroppedX + CroppedWidth;
    int newCroppedX = CroppedX - CroppedX % kCellWidth;
    int newRight = croppedRight + (kCellWidth - 1) - (croppedRight + (kCellWidth - 1)) % kCellWidth;
    unsigned int newCroppedWidth = newRight - newCroppedX;
    unsigned int addLeft = CroppedX - newCroppedX;
    unsigned int addRight = newRight - croppedRight;
    unsigned int cellsPerLine = newCroppedWidth / kCellWidth;
    unsigned int newDataSize = CroppedHeight * cellsPerLine * sizeof(TOffset);
    unsigned char* source = map;
    unsigned int linesToGo = CroppedHeight;
    do {
        unsigned char code;
        unsigned char* pSrcCell = source;
        unsigned int cellsToGo = cellsPerLine;
        int pixelsDone = 0;
        if (addLeft > 0) {
            code = pSrcCell[0] < ADVOBJ_RLE_FIRST_COLOR ? pSrcCell[0] : kOpaqueRunCode;
            if (code != 0)
                ++newDataSize;
            ++newDataSize;
            unsigned int x = 1;
            ++pixelsDone;
            for (;;) {
                if (code == kOpaqueRunCode)
                    ++newDataSize;
                if (x >= kMaxRunLength - addLeft || pixelsDone >= CroppedWidth)
                    break;
                unsigned char nextCode =
                    pSrcCell[x] < ADVOBJ_RLE_FIRST_COLOR ? pSrcCell[x] : kOpaqueRunCode;
                if (nextCode != code) {
                    ++newDataSize;
                    code = nextCode;
                }
                ++x;
                ++pixelsDone;
            }
            pSrcCell += x;
            --cellsToGo;
        }
        while (cellsToGo > 0) {
            code = pSrcCell[0] < ADVOBJ_RLE_FIRST_COLOR ? pSrcCell[0] : kOpaqueRunCode;
            ++newDataSize;
            unsigned int x = 1;
            ++pixelsDone;
            for (;;) {
                if (code == kOpaqueRunCode)
                    ++newDataSize;
                if (x >= kMaxRunLength || pixelsDone >= CroppedWidth)
                    break;
                unsigned char nextCode =
                    pSrcCell[x] < ADVOBJ_RLE_FIRST_COLOR ? pSrcCell[x] : kOpaqueRunCode;
                if (nextCode != code) {
                    ++newDataSize;
                    code = nextCode;
                }
                ++x;
                ++pixelsDone;
            }
            pSrcCell += x;
            --cellsToGo;
        }
        if (addRight > 0 && code != 0)
            ++newDataSize;
        source += CroppedWidth;
    } while (--linesToGo > 0);

    unsigned char* newMap = new unsigned char[newDataSize];
    TOffset* pCellOffset = static_cast<TOffset*>(static_cast<void*>(newMap));
    TOffset curOffset =
        static_cast<TOffset>(CroppedHeight * cellsPerLine * sizeof(TOffset));
    source = map;
    linesToGo = CroppedHeight;
    do {
        unsigned char code;
        unsigned int run;
        unsigned char* control;
        unsigned char* pSrcCell = source;
        unsigned int cellsToGo = cellsPerLine;
        int srcLineX = 0;
        if (addLeft > 0) {
            *pCellOffset++ = curOffset;
            code = pSrcCell[0] < ADVOBJ_RLE_FIRST_COLOR ? pSrcCell[0] : kOpaqueRunCode;
            run = 0;
            if (code != 0) {
                newMap[curOffset] = 0;
                newMap[curOffset++] |= static_cast<unsigned char>(addLeft - 1);
            } else {
                run += addLeft;
            }
            newMap[curOffset] = static_cast<unsigned char>(code << kPackedLengthBits);
            control = newMap + curOffset++;
            unsigned int x = 1;
            ++srcLineX;
            for (;;) {
                ++run;
                if (code == kOpaqueRunCode)
                    newMap[curOffset++] = pSrcCell[x - 1];
                if (x >= kMaxRunLength - addLeft || srcLineX >= CroppedWidth)
                    break;
                unsigned char nextCode =
                    pSrcCell[x] < ADVOBJ_RLE_FIRST_COLOR ? pSrcCell[x] : kOpaqueRunCode;
                if (nextCode != code) {
                    *control |= static_cast<unsigned char>(run - 1);
                    code = nextCode;
                    newMap[curOffset] = static_cast<unsigned char>(code << kPackedLengthBits);
                    control = newMap + curOffset++;
                    run = 0;
                }
                ++x;
                ++srcLineX;
            }
            pSrcCell += x;
            if (--cellsToGo > 0)
                *control |= static_cast<unsigned char>(run - 1);
        }
        if (cellsToGo > 0) {
            for (;;) {
                *pCellOffset++ = curOffset;
                code =
                    pSrcCell[0] < ADVOBJ_RLE_FIRST_COLOR ? pSrcCell[0] : kOpaqueRunCode;
                newMap[curOffset] = static_cast<unsigned char>(code << kPackedLengthBits);
                control = newMap + curOffset++;
                run = 0;
                unsigned int x = 1;
                ++srcLineX;
                for (;;) {
                    ++run;
                    if (code == kOpaqueRunCode)
                        newMap[curOffset++] = pSrcCell[x - 1];
                    if (x >= kMaxRunLength || srcLineX >= CroppedWidth)
                        break;
                    unsigned char nextCode =
                        pSrcCell[x] < ADVOBJ_RLE_FIRST_COLOR ? pSrcCell[x] : kOpaqueRunCode;
                    if (nextCode != code) {
                        *control |= static_cast<unsigned char>(run - 1);
                        code = nextCode;
                        newMap[curOffset] = static_cast<unsigned char>(
                            code << kPackedLengthBits);
                        control = newMap + curOffset++;
                        run = 0;
                    }
                    ++x;
                    ++srcLineX;
                }
                pSrcCell += x;
                if (--cellsToGo == 0)
                    break;
                *control |= static_cast<unsigned char>(run - 1);
            }
        }
        assert(srcLineX == CroppedWidth);
        if (addRight > 0) {
            if (code != 0) {
                *control |= static_cast<unsigned char>(run - 1);
                newMap[curOffset] = 0;
                control = newMap + curOffset++;
                run = addRight;
            } else {
                run += addRight;
            }
        }
        *control |= static_cast<unsigned char>(run - 1);
        source += CroppedWidth;
    } while (--linesToGo > 0);
    assert(curOffset == newDataSize);
    // Retail bug: Replacing the map here leaks the original pixel array.
    map = newMap;
    DataSize = newDataSize;
    EncodingMethod = eEncodeAdvObjRLE;
    CroppedX = newCroppedX;
    CroppedWidth = newCroppedWidth;
}

// Mirror the requested rectangle in the full frame. Clip it against the
// destination, then against the stored crop. Return crop-relative indices.
//
//     normal   [A B C D]       flipped   [D C B A]
//     dx = -1   A|B C D                   D|C B A
//               sx moves to B            sx stays at A
inline void CSpriteFrame::Clip(int& sx, int& sy, int& sw, int& sh,
                               int& dx, int& dy, int dw, int dh,
                               bool bHFlip,
                               bool bVFlip) const
{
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
    if (dx + sw > dw) {
        if (bHFlip)
            sx += dx + sw - dw;
        sw = dw - dx;
    }
    if (dy + sh > dh) {
        if (bVFlip)
            sy += dy + sh - dh;
        sh = dh - dy;
    }

    if (sx < CroppedX) {
        int deltaX = CroppedX - sx;
        if (!bHFlip)
            dx += deltaX;
        sw -= deltaX;
        sx = CroppedX;
    }
    if (sy < CroppedY) {
        int deltaY = CroppedY - sy;
        if (!bVFlip)
            dy += deltaY;
        sh -= deltaY;
        sy = CroppedY;
    }
    int endX = CroppedX + CroppedWidth;
    if (sx + sw > endX) {
        if (bHFlip)
            dx += sx + sw - endX;
        sw = endX - sx;
    }
    int endY = CroppedY + CroppedHeight;
    if (sy + sh > endY) {
        if (bVFlip)
            dy += sy + sh - endY;
        sh = endY - sy;
    }

    sx -= CroppedX;
    sy -= CroppedY;
}

// Skip complete runs until sx lies inside the current one. A literal
// run also consumes one palette index per pixel skipped. Mirrored draws
// still read forward and write backward across the destination.
template <class TDstPixel>
static void DrawPixels(const CSpriteFrame& frame, int sx, int sy, int sw,
                       int sh, TDstPixel* dst, int dx, int dy, int dpitch,
                       const TDstPixel* palette, bool hflip, bool tblit)
{
    typedef unsigned int TOffset;

    const unsigned char kOpaqueRunCode = kGeneralRLEOpaqueRunCode;
    const unsigned char* const map = frame.GetMap();
    const TOffset* const aLineOffset =
        static_cast<const TOffset*>(static_cast<const void*>(map));
    if (!hflip) {
        TDstPixel* lineDst =
            static_cast<TDstPixel*>(static_cast<void*>(
            static_cast<unsigned char*>(static_cast<void*>(dst))
            + dy * dpitch)) + dx;
        for (int y = sy; y < sy + sh; ++y) {
            TDstPixel* out = lineDst;
            const unsigned char* src = map + aLineOffset[y];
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
                    } while (--count > 0);
                } else if (tblit) {
                    out += runLength;
                } else {
                    TDstPixel color = palette[code];
                    unsigned int count = runLength;
                    do {
                        *out++ = color;
                    } while (--count > 0);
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
            + dy * dpitch)) + dx + sw;
        for (int y = sy; y < sy + sh; ++y) {
            TDstPixel* out = lineDst;
            const unsigned char* src = map + aLineOffset[y];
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
                    } while (--count > 0);
                } else if (tblit) {
                    out -= runLength;
                } else {
                    TDstPixel color = palette[code];
                    unsigned int count = runLength;
                    do {
                        *--out = color;
                    } while (--count > 0);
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

void CSpriteFrame::Draw(int sx, int sy, int sw, int sh,
                        unsigned short* dst, int dx, int dy, int dw, int dh,
                        int dpitch, TPalette16& pal, bool hflip,
                        bool tblit) const
{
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
    Clip(sx, sy, sw, sh, dx, dy, dw, dh, hflip, false);

    if (sw <= 0 || sh <= 0)
        return;

    if (TrueColorScreen())
        DrawPixels(*this, sx, sy, sw, sh, AsPixel32(dst), dx, dy, dpitch,
                   pal.Palette32, hflip, tblit);
    else
        DrawPixels(*this, sx, sy, sw, sh, dst, dx, dy, dpitch,
                   pal.Palette, hflip, tblit);
}

// Alpha blends literal pixels equally with the destination. The outline
// color changes how three control codes treat the destination.
//
//     code        1      4      5       6       7
//     no outline  3/4    1/2    skip    1/2     3/4
//     outline     3/4    1/2    color   color   color
template <class TDstPixel>
static void DrawCreaturePixels(const CSpriteFrame& frame, int sx, int sy,
                               int sw, int sh, TDstPixel* dst, int dx,
                               int dy, int dpitch, const TDstPixel* palette,
                               bool hflip, TDstPixel outcolor, bool bAlpha)
{
    typedef unsigned int TOffset;

    const unsigned char kOpaqueRunCode = kGeneralRLEOpaqueRunCode;
    const unsigned char* const map = frame.GetMap();
    const TOffset* const aLineOffset =
        static_cast<const TOffset*>(static_cast<const void*>(map));
    if (!hflip) {
        TDstPixel* lineDst =
            static_cast<TDstPixel*>(static_cast<void*>(
            static_cast<unsigned char*>(static_cast<void*>(dst))
            + dy * dpitch)) + dx;

        for (int y = sy; y < sy + sh; ++y) {
            TDstPixel* out = lineDst;
            const unsigned char* src = map + aLineOffset[y];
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
                    if (!bAlpha) {
                        do {
                            *out++ = palette[*src++];
                        } while (--count > 0);
                    } else {
                        do {
                            *out = HalfPixel(palette[*src++]) + HalfPixel(*out);
                            ++out;
                        } while (--count > 0);
                    }
                } else if (!outcolor) {
                    switch (code) {
                    case eRleControlShadow75:
                    case eRleControlOutline7: {
                        unsigned int count = runLength;
                        do {
                            *out = HalfPixel(*out) + QuarterPixel(*out);
                            ++out;
                        } while (--count > 0);
                        break;
                    }
                    case eRleControlShadow50:
                    case eRleControlOutline6: {
                        unsigned int count = runLength;
                        do {
                            *out = HalfPixel(*out);
                            ++out;
                        } while (--count > 0);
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
                            *out = HalfPixel(*out) + QuarterPixel(*out);
                            ++out;
                        } while (--count > 0);
                        break;
                    }
                    case eRleControlShadow50: {
                        unsigned int count = runLength;
                        do {
                            *out = HalfPixel(*out);
                            ++out;
                        } while (--count > 0);
                        break;
                    }
                    case eRleControlOutline5:
                    case eRleControlOutline6:
                    case eRleControlOutline7: {
                        unsigned int count = runLength;
                        do {
                            *out++ = outcolor;
                        } while (--count > 0);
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
            }

            lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(lineDst)) + dpitch));
        }
    } else {
        TDstPixel* lineDst =
            static_cast<TDstPixel*>(static_cast<void*>(
            static_cast<unsigned char*>(static_cast<void*>(dst))
            + dy * dpitch)) + dx + sw;

        for (int y = sy; y < sy + sh; ++y) {
            TDstPixel* out = lineDst;
            const unsigned char* src = map + aLineOffset[y];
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
                    if (!bAlpha) {
                        do {
                            *--out = palette[*src++];
                        } while (--count > 0);
                    } else {
                        do {
                            --out;
                            *out = HalfPixel(palette[*src++]) + HalfPixel(*out);
                        } while (--count > 0);
                    }
                } else if (!outcolor) {
                    switch (code) {
                    case eRleControlShadow75:
                    case eRleControlOutline7: {
                        unsigned int count = runLength;
                        do {
                            --out;
                            *out = HalfPixel(*out) + QuarterPixel(*out);
                        } while (--count > 0);
                        break;
                    }
                    case eRleControlShadow50:
                    case eRleControlOutline6: {
                        unsigned int count = runLength;
                        do {
                            --out;
                            *out = HalfPixel(*out);
                        } while (--count > 0);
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
                            *out = HalfPixel(*out) + QuarterPixel(*out);
                        } while (--count > 0);
                        break;
                    }
                    case eRleControlShadow50: {
                        unsigned int count = runLength;
                        do {
                            --out;
                            *out = HalfPixel(*out);
                        } while (--count > 0);
                        break;
                    }
                    case eRleControlOutline5:
                    case eRleControlOutline6:
                    case eRleControlOutline7: {
                        unsigned int count = runLength;
                        do {
                            *--out = outcolor;
                        } while (--count > 0);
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
            }

            lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(lineDst)) + dpitch));
        }
    }
}

void CSpriteFrame::DrawCreatureImpl(int sx, int sy, int sw, int sh,
                                    unsigned short* dst, int dx, int dy,
                                    int dw, int dh, int dpitch,
                                    TPalette16& pal, bool hflip,
                                    unsigned short outcolor,
                                    bool bAlpha) const
{
    if (!bAlpha) {
        if (EncodingMethod == eEncodeTilesetRLE ||
            EncodingMethod == eEncodeRaw) {
            DrawTile(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch,
                     pal, hflip, false);
            return;
        }
        else if (EncodingMethod == eEncodeAdvObjRLE) {
            DrawAdvObjImpl(sx, sy, sw, sh, dst, dx, dy, dw, dh, dpitch,
                           pal, hflip, outcolor);
            return;
        }
    }

    assert(EncodingMethod == eEncodeGeneralRLE);
    Clip(sx, sy, sw, sh, dx, dy, dw, dh, hflip, false);

    if (sw <= 0 || sh <= 0)
        return;

    if (TrueColorScreen())
        DrawCreaturePixels(*this, sx, sy, sw, sh, AsPixel32(dst), dx, dy,
                           dpitch, pal.Palette32, hflip,
                           Pixel32FromRGB565(outcolor), bAlpha);
    else
        DrawCreaturePixels(*this, sx, sy, sw, sh, dst, dx, dy, dpitch,
                           pal.Palette, hflip, outcolor, bAlpha);
}

// Start at the cell containing sx and scan to the first visible run.
// Code 7 copies literal colors. Code 5 draws a flag if a color was
// supplied. The remaining runs leave the background visible.
template <class TDstPixel>
static void DrawAdvObjPixels(const CSpriteFrame& frame, int sx, int sy,
                             int sw, int sh, TDstPixel* dst, int dx, int dy,
                             int dpitch, const TDstPixel* palette,
                             bool hflip, TDstPixel flagcolor)
{
    typedef unsigned short TOffset;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    const unsigned char* const map = frame.GetMap();
    const unsigned int cellsPerLine = frame.GetCroppedWidth() / kCellWidth;
    const TOffset* const aCellOffset =
        static_cast<const TOffset*>(static_cast<const void*>(map));

    if (!hflip) {
        TDstPixel* lineDst =
            static_cast<TDstPixel*>(static_cast<void*>(
            static_cast<unsigned char*>(static_cast<void*>(dst)) +
            dy * dpitch)) + dx;

        for (int y = sy; y < sy + sh; ++y) {
            TDstPixel* out = lineDst;
            const unsigned char* src =
                map + aCellOffset[y * cellsPerLine + sx / kCellWidth];
            unsigned char code;
            unsigned int runLength;
            unsigned int skipped = sx & ~(kCellWidth - 1);
            for (;;) {
                code = *src >> kPackedLengthBits;
                runLength = (*src & kPackedLengthMask) + 1;
                ++src;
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
                    } while (--count > 0);
                } else {
                    switch (code) {
                    case eRleControlOutline5:
                        if (flagcolor) {
                            unsigned int count = runLength;
                            do {
                                *out++ = flagcolor;
                            } while (--count > 0);
                            break;
                        }
                        // fall through
                    default:
                        out += runLength;
                        break;
                    }
                }
                remaining -= runLength;
                if (!remaining)
                    break;
                code = *src >> kPackedLengthBits;
                runLength = (*src & kPackedLengthMask) + 1;
                ++src;
            }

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
            dy * dpitch)) + dx + sw;

        for (int y = sy; y < sy + sh; ++y) {
            TDstPixel* out = lineDst;
            const unsigned char* src =
                map + aCellOffset[y * cellsPerLine + sx / kCellWidth];
            unsigned char code;
            unsigned int runLength;
            unsigned int skipped = sx & ~(kCellWidth - 1);
            for (;;) {
                code = *src >> kPackedLengthBits;
                runLength = (*src & kPackedLengthMask) + 1;
                ++src;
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
                    } while (--count > 0);
                } else {
                    switch (code) {
                    case eRleControlOutline5:
                        if (flagcolor) {
                            unsigned int count = runLength;
                            do {
                                *--out = flagcolor;
                            } while (--count > 0);
                            break;
                        }
                        // fall through
                    default:
                        out -= runLength;
                        break;
                    }
                }
                remaining -= runLength;
                if (!remaining)
                    break;
                code = *src >> kPackedLengthBits;
                runLength = (*src & kPackedLengthMask) + 1;
                ++src;
            }

            lineDst =
                static_cast<TDstPixel*>(static_cast<void*>(
                    static_cast<unsigned char*>(
                        static_cast<void*>(lineDst)) +
                    dpitch));
        }
    }
}

void CSpriteFrame::DrawAdvObjImpl(int sx, int sy, int sw, int sh,
                                  unsigned short* dst, int dx, int dy, int dw,
                                  int dh, int dpitch, TPalette16& pal,
                                  bool hflip,
                                  unsigned short flagcolor) const
{
    if (EncodingMethod == eEncodeGeneralRLE) {
        // Retail bug: The source x argument is sw, as in DrawTile.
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
    if (sw <= 0 || sh <= 0)
        return;

    assert(CroppedWidth % kCellWidth == 0);
    if (TrueColorScreen())
        DrawAdvObjPixels(*this, sx, sy, sw, sh, AsPixel32(dst), dx, dy,
                         dpitch, pal.Palette32, hflip,
                         Pixel32FromRGB565(flagcolor));
    else
        DrawAdvObjPixels(*this, sx, sy, sw, sh, dst, dx, dy, dpitch,
                         pal.Palette, hflip, flagcolor);
}

// Blend both the literal pixels and the flag color halfway into the
// background. The caller has already selected adventure-object RLE.
template <class TDstPixel>
static void DrawAdvObjWithFlagAlphaPixels(const CSpriteFrame& frame, int sx,
                                          int sy, int sw, int sh,
                                          TDstPixel* dst, int dx, int dy,
                                          int dpitch,
                                          const TDstPixel* palette,
                                          TDstPixel flagcolor, bool hflip)
{
    typedef unsigned short TOffset;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    const unsigned char* const map = frame.GetMap();
    const unsigned int cellsPerLine = frame.GetCroppedWidth() / kCellWidth;
    const TOffset* const aCellOffset =
        static_cast<const TOffset*>(static_cast<const void*>(map));

    if (!hflip) {
        TDstPixel* lineDst =
            static_cast<TDstPixel*>(static_cast<void*>(
            static_cast<unsigned char*>(static_cast<void*>(dst)) +
            dy * dpitch)) + dx;

        for (int y = sy; y < sy + sh; ++y) {
            TDstPixel* out = lineDst;
            const unsigned char* src =
                map + aCellOffset[y * cellsPerLine + sx / kCellWidth];
            unsigned char code;
            unsigned int runLength;
            unsigned int skipped = sx & ~(kCellWidth - 1);
            for (;;) {
                code = *src >> kPackedLengthBits;
                runLength = (*src & kPackedLengthMask) + 1;
                ++src;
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
                        *out = HalfPixel(palette[*src++]) + HalfPixel(*out);
                        ++out;
                    } while (--count > 0);
                } else {
                    switch (code) {
                    case eRleControlOutline5:
                        if (flagcolor) {
                            unsigned int count = runLength;
                            do {
                                *out = HalfPixel(flagcolor) + HalfPixel(*out);
                                ++out;
                            } while (--count > 0);
                            break;
                        }
                        // fall through
                    default:
                        out += runLength;
                        break;
                    }
                }
                remaining -= runLength;
                if (!remaining)
                    break;
                code = *src >> kPackedLengthBits;
                runLength = (*src & kPackedLengthMask) + 1;
                ++src;
            }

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
            dy * dpitch)) + dx + sw;

        for (int y = sy; y < sy + sh; ++y) {
            TDstPixel* out = lineDst;
            const unsigned char* src =
                map + aCellOffset[y * cellsPerLine + sx / kCellWidth];
            unsigned char code;
            unsigned int runLength;
            unsigned int skipped = sx & ~(kCellWidth - 1);
            for (;;) {
                code = *src >> kPackedLengthBits;
                runLength = (*src & kPackedLengthMask) + 1;
                ++src;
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
                        --out;
                        *out = HalfPixel(palette[*src++]) + HalfPixel(*out);
                    } while (--count > 0);
                } else {
                    switch (code) {
                    case eRleControlOutline5:
                        if (flagcolor) {
                            unsigned int count = runLength;
                            do {
                                --out;
                                *out = HalfPixel(flagcolor) + HalfPixel(*out);
                            } while (--count > 0);
                            break;
                        }
                        // fall through
                    default:
                        out -= runLength;
                        break;
                    }
                }
                remaining -= runLength;
                if (!remaining)
                    break;
                code = *src >> kPackedLengthBits;
                runLength = (*src & kPackedLengthMask) + 1;
                ++src;
            }

            lineDst =
                static_cast<TDstPixel*>(static_cast<void*>(
                    static_cast<unsigned char*>(
                        static_cast<void*>(lineDst)) +
                    dpitch));
        }
    }
}

void CSpriteFrame::DrawAdvObjWithFlagAlpha(int sx, int sy, int sw, int sh,
                                           unsigned short* dst, int dx, int dy,
                                           int dw, int dh, int dpitch,
                                           TPalette16& pal,
                                           unsigned short flagcolor,
                                           bool hflip) const
{
    assert(EncodingMethod == eEncodeAdvObjRLE);
    Clip(sx, sy, sw, sh, dx, dy, dw, dh, hflip, false);
    if (sw <= 0 || sh <= 0)
        return;

    assert(CroppedWidth % kCellWidth == 0);
    if (TrueColorScreen())
        DrawAdvObjWithFlagAlphaPixels(*this, sx, sy, sw, sh, AsPixel32(dst),
                                      dx, dy, dpitch, pal.Palette32,
                                      Pixel32FromRGB565(flagcolor), hflip);
    else
        DrawAdvObjWithFlagAlphaPixels(*this, sx, sy, sw, sh, dst, dx, dy,
                                      dpitch, pal.Palette, flagcolor, hflip);
}

// The adventure object and hero shadow passes darken existing pixels.
// Code 1 keeps three quarters of each channel, code 4 keeps half.
// Skip literal colors, which the foreground pass draws separately.
template <class TDstPixel>
static void DrawAdvObjShadowPixels(const CSpriteFrame& frame, int sx, int sy,
                                   int sw, int sh, TDstPixel* dst, int dx,
                                   int dy, int dpitch, bool hflip)
{
    typedef unsigned short TOffset;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    const unsigned char* const map = frame.GetMap();
    const unsigned int cellsPerLine = frame.GetCroppedWidth() / kCellWidth;
    const TOffset* const aCellOffset =
        static_cast<const TOffset*>(static_cast<const void*>(map));

    if (!hflip) {
        TDstPixel* lineDst =
            static_cast<TDstPixel*>(static_cast<void*>(
            static_cast<unsigned char*>(static_cast<void*>(dst)) +
            dy * dpitch)) + dx;

        for (int y = sy; y < sy + sh; ++y) {
            TDstPixel* out = lineDst;
            const unsigned char* src =
                map + aCellOffset[y * cellsPerLine + sx / kCellWidth];
            unsigned char code;
            unsigned int runLength;
            unsigned int skipped = sx & ~(kCellWidth - 1);
            for (;;) {
                code = *src >> kPackedLengthBits;
                runLength = (*src & kPackedLengthMask) + 1;
                ++src;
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
                    out += runLength;
                    src += runLength;
                } else {
                    switch (code) {
                    case eRleControlShadow75: {
                        unsigned int count = runLength;
                        do {
                            *out = HalfPixel(*out) + QuarterPixel(*out);
                            ++out;
                        } while (--count > 0);
                        break;
                    }
                    case eRleControlShadow50: {
                        unsigned int count = runLength;
                        do {
                            *out = HalfPixel(*out);
                            ++out;
                        } while (--count > 0);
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
                code = *src >> kPackedLengthBits;
                runLength = (*src & kPackedLengthMask) + 1;
                ++src;
            }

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
            dy * dpitch)) + dx + sw;

        for (int y = sy; y < sy + sh; ++y) {
            TDstPixel* out = lineDst;
            const unsigned char* src =
                map + aCellOffset[y * cellsPerLine + sx / kCellWidth];
            unsigned char code;
            unsigned int runLength;
            unsigned int skipped = sx & ~(kCellWidth - 1);
            for (;;) {
                code = *src >> kPackedLengthBits;
                runLength = (*src & kPackedLengthMask) + 1;
                ++src;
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
                    out -= runLength;
                    src += runLength;
                } else {
                    switch (code) {
                    case eRleControlShadow75: {
                        unsigned int count = runLength;
                        do {
                            --out;
                            *out = HalfPixel(*out) + QuarterPixel(*out);
                        } while (--count > 0);
                        break;
                    }
                    case eRleControlShadow50: {
                        unsigned int count = runLength;
                        do {
                            --out;
                            *out = HalfPixel(*out);
                        } while (--count > 0);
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
                code = *src >> kPackedLengthBits;
                runLength = (*src & kPackedLengthMask) + 1;
                ++src;
            }

            lineDst =
                static_cast<TDstPixel*>(static_cast<void*>(
                    static_cast<unsigned char*>(
                        static_cast<void*>(lineDst)) +
                    dpitch));
        }
    }
}

void CSpriteFrame::DrawAdvObjShadowImpl(int sx, int sy, int sw, int sh,
                                        unsigned short* dst, int dx, int dy,
                                        int dw, int dh, int dpitch,
                                        TPalette16& pal,
                                        bool hflip) const
{
    assert(EncodingMethod == eEncodeAdvObjRLE);
    Clip(sx, sy, sw, sh, dx, dy, dw, dh, hflip, false);
    if (sw <= 0 || sh <= 0)
        return;

    assert(CroppedWidth % kCellWidth == 0);
    if (TrueColorScreen())
        DrawAdvObjShadowPixels(*this, sx, sy, sw, sh, AsPixel32(dst), dx, dy,
                               dpitch, hflip);
    else
        DrawAdvObjShadowPixels(*this, sx, sy, sw, sh, dst, dx, dy, dpitch,
                               hflip);
}

// Read each tile from top left to bottom right. The flips select the
// starting corner and the direction of writes to the destination.
//
//       normal    horizontal    vertical    both
//        A B          B A          C D       D C
//        C D          D C          A B       B A
//
// Raw rows enter the eight-pixel copy loop at the remainder. Packed rows
// have one offset each and only literal runs supply colors.
template <class TDstPixel>
static void DrawTilePixels(const CSpriteFrame& frame, int sx, int sy, int sw,
                           int sh, TDstPixel* dst, int dx, int dy, int dpitch,
                           const TDstPixel* palette, bool hFlipped,
                           bool vFlipped)
{
    typedef unsigned short TOffset;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    const unsigned char* const map = frame.GetMap();
    const int pitch = frame.GetPitch();
    const TEncodingMethod encoding = frame.GetEncodingMethod();
    const TOffset* const aLineOffset = static_cast<const TOffset*>(
        static_cast<const void*>(map));
    if (!vFlipped) {
        if (!hFlipped) {
            TDstPixel* lineDst =
                static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst)) +
                dy * dpitch)) + dx;

            if (encoding == eEncodeRaw) {
                const unsigned char* line = map + sy * pitch + sx;
                do {
                    TDstPixel* out = lineDst;
                    const unsigned char* src = line;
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
                    line += pitch;
                } while (--sh > 0);
            } else {
                for (int y = sy; y < sy + sh; ++y) {
                    TDstPixel* out = lineDst;
                    const unsigned char* src = map + aLineOffset[y];
                    unsigned char code;
                    unsigned int runLength;
                    unsigned int skipped = 0;
                    for (;;) {
                        code = *src >> kPackedLengthBits;
                        runLength = (*src & kPackedLengthMask) + 1;
                        ++src;
                        if (skipped + runLength >
                            static_cast<unsigned int>(sx)) {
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
                            } while (--count > 0);
                        } else {
                            out += runLength;
                        }
                        remaining -= runLength;
                        if (!remaining)
                            break;
                        code = *src >> kPackedLengthBits;
                        runLength = (*src & kPackedLengthMask) + 1;
                        ++src;
                    }
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst)) + dpitch));
                }
            }
        } else {
            TDstPixel* lineDst =
                static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst)) +
                dy * dpitch)) + dx + sw;

            if (encoding == eEncodeRaw) {
                const unsigned char* line = map + sy * pitch + sx;
                do {
                    TDstPixel* out = lineDst;
                    const unsigned char* src = line;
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
                    line += pitch;
                } while (--sh > 0);
            } else {
                for (int y = sy; y < sy + sh; ++y) {
                    TDstPixel* out = lineDst;
                    const unsigned char* src = map + aLineOffset[y];
                    unsigned char code;
                    unsigned int runLength;
                    unsigned int skipped = 0;
                    for (;;) {
                        code = *src >> kPackedLengthBits;
                        runLength = (*src & kPackedLengthMask) + 1;
                        ++src;
                        if (skipped + runLength >
                            static_cast<unsigned int>(sx)) {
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
                            } while (--count > 0);
                        } else {
                            out -= runLength;
                        }
                        remaining -= runLength;
                        if (!remaining)
                            break;
                        code = *src >> kPackedLengthBits;
                        runLength = (*src & kPackedLengthMask) + 1;
                        ++src;
                    }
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
                (dy + sh - 1) * dpitch)) + dx;

            if (encoding == eEncodeRaw) {
                const unsigned char* line = map + sy * pitch + sx;
                do {
                    TDstPixel* out = lineDst;
                    const unsigned char* src = line;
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
                    line += pitch;
                } while (--sh > 0);
            } else {
                for (int y = sy; y < sy + sh; ++y) {
                    TDstPixel* out = lineDst;
                    const unsigned char* src = map + aLineOffset[y];
                    unsigned char code;
                    unsigned int runLength;
                    unsigned int skipped = 0;
                    for (;;) {
                        code = *src >> kPackedLengthBits;
                        runLength = (*src & kPackedLengthMask) + 1;
                        ++src;
                        if (skipped + runLength >
                            static_cast<unsigned int>(sx)) {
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
                            } while (--count > 0);
                        } else {
                            out += runLength;
                        }
                        remaining -= runLength;
                        if (!remaining)
                            break;
                        code = *src >> kPackedLengthBits;
                        runLength = (*src & kPackedLengthMask) + 1;
                        ++src;
                    }
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst)) - dpitch));
                }
            }
        } else {
            TDstPixel* lineDst =
                static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst)) +
                (dy + sh - 1) * dpitch)) + dx + sw;

            if (encoding == eEncodeRaw) {
                const unsigned char* line = map + sy * pitch + sx;
                do {
                    TDstPixel* out = lineDst;
                    const unsigned char* src = line;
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
                    line += pitch;
                } while (--sh > 0);
            } else {
                for (int y = sy; y < sy + sh; ++y) {
                    TDstPixel* out = lineDst;
                    const unsigned char* src = map + aLineOffset[y];
                    unsigned char code;
                    unsigned int runLength;
                    unsigned int skipped = 0;
                    for (;;) {
                        code = *src >> kPackedLengthBits;
                        runLength = (*src & kPackedLengthMask) + 1;
                        ++src;
                        if (skipped + runLength >
                            static_cast<unsigned int>(sx)) {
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
                            } while (--count > 0);
                        } else {
                            out -= runLength;
                        }
                        remaining -= runLength;
                        if (!remaining)
                            break;
                        code = *src >> kPackedLengthBits;
                        runLength = (*src & kPackedLengthMask) + 1;
                        ++src;
                    }
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst)) - dpitch));
                }
            }
        }
    }
}

void CSpriteFrame::DrawTile(int sx, int sy, int sw, int sh, unsigned short* dst,
                            int dx, int dy, int dw, int dh, int dpitch,
                            TPalette16& pal, bool hFlipped,
                            bool vFlipped) const
{
    if (EncodingMethod == eEncodeGeneralRLE) {
        // Retail bug: The source x argument is sw, as in DrawAdvObjImpl.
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
    if (sw <= 0 || sh <= 0)
        return;

    if (TrueColorScreen())
        DrawTilePixels(*this, sx, sy, sw, sh, AsPixel32(dst), dx, dy, dpitch,
                       pal.Palette32, hFlipped, vFlipped);
    else
        DrawTilePixels(*this, sx, sy, sw, sh, dst, dx, dy, dpitch,
                       pal.Palette, hFlipped, vFlipped);
}

// Raw tiles have no shadow runs. In packed tiles codes 1 and 2 leave
// three quarters of the destination intensity, codes 3 and 4 leave half.
template <class TDstPixel>
static void DrawTileShadowPixels(const CSpriteFrame& frame, int sx, int sy,
                                 int sw, int sh, TDstPixel* dst, int dx,
                                 int dy, int dpitch, bool hFlipped,
                                 bool vFlipped)
{
    typedef unsigned short TOffset;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    const unsigned char* const map = frame.GetMap();
    const TOffset* aLineOffset =
        static_cast<const TOffset*>(
            static_cast<const void*>(map));
    if (!vFlipped) {
        if (!hFlipped) {
            TDstPixel* lineDst =
                static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst)) +
                dy * dpitch)) + dx;

            for (int y = sy; y < sy + sh; ++y) {
                TDstPixel* out = lineDst;
                const unsigned char* src = map + aLineOffset[y];
                unsigned char code;
                unsigned int runLength;
                unsigned int skipped = 0;
                for (;;) {
                    code = *src >> kPackedLengthBits;
                    runLength = (*src & kPackedLengthMask) + 1;
                    ++src;
                    if (skipped + runLength >
                        static_cast<unsigned int>(sx)) {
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
                        out += runLength;
                        src += runLength;
                    } else {
                        switch (code) {
                        case eRleControlShadow75:
                        case eRleControlShadow2: {
                            unsigned int count = runLength;
                            do {
                                *out = HalfPixel(*out) + QuarterPixel(*out);
                                ++out;
                            } while (--count > 0);
                            break;
                        }
                        case eRleControlShadow3:
                        case eRleControlShadow50: {
                            unsigned int count = runLength;
                            do {
                                *out = HalfPixel(*out);
                                ++out;
                            } while (--count > 0);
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
                    code = *src >> kPackedLengthBits;
                    runLength = (*src & kPackedLengthMask) + 1;
                    ++src;
                }

                lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                    static_cast<unsigned char*>(static_cast<void*>(lineDst)) + dpitch));
            }
        } else {
            TDstPixel* lineDst =
                static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst)) +
                dy * dpitch)) + dx + sw;

            for (int y = sy; y < sy + sh; ++y) {
                TDstPixel* out = lineDst;
                const unsigned char* src = map + aLineOffset[y];
                unsigned char code;
                unsigned int runLength;
                unsigned int skipped = 0;
                for (;;) {
                    code = *src >> kPackedLengthBits;
                    runLength = (*src & kPackedLengthMask) + 1;
                    ++src;
                    if (skipped + runLength >
                        static_cast<unsigned int>(sx)) {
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
                        out -= runLength;
                        src += runLength;
                    } else {
                        switch (code) {
                        case eRleControlShadow75:
                        case eRleControlShadow2: {
                            unsigned int count = runLength;
                            do {
                                --out;
                                *out = HalfPixel(*out) + QuarterPixel(*out);
                            } while (--count > 0);
                            break;
                        }
                        case eRleControlShadow3:
                        case eRleControlShadow50: {
                            unsigned int count = runLength;
                            do {
                                --out;
                                *out = HalfPixel(*out);
                            } while (--count > 0);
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
                    code = *src >> kPackedLengthBits;
                    runLength = (*src & kPackedLengthMask) + 1;
                    ++src;
                }

                lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                    static_cast<unsigned char*>(static_cast<void*>(lineDst)) + dpitch));
            }
        }
    } else {
        if (!hFlipped) {
            TDstPixel* lineDst =
                static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst)) +
                (dy + sh - 1) * dpitch)) + dx;

            for (int y = sy; y < sy + sh; ++y) {
                TDstPixel* out = lineDst;
                const unsigned char* src = map + aLineOffset[y];
                unsigned char code;
                unsigned int runLength;
                unsigned int skipped = 0;
                for (;;) {
                    code = *src >> kPackedLengthBits;
                    runLength = (*src & kPackedLengthMask) + 1;
                    ++src;
                    if (skipped + runLength >
                        static_cast<unsigned int>(sx)) {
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
                        out += runLength;
                        src += runLength;
                    } else {
                        switch (code) {
                        case eRleControlShadow75:
                        case eRleControlShadow2: {
                            unsigned int count = runLength;
                            do {
                                *out = HalfPixel(*out) + QuarterPixel(*out);
                                ++out;
                            } while (--count > 0);
                            break;
                        }
                        case eRleControlShadow3:
                        case eRleControlShadow50: {
                            unsigned int count = runLength;
                            do {
                                *out = HalfPixel(*out);
                                ++out;
                            } while (--count > 0);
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
                    code = *src >> kPackedLengthBits;
                    runLength = (*src & kPackedLengthMask) + 1;
                    ++src;
                }

                lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                    static_cast<unsigned char*>(static_cast<void*>(lineDst)) - dpitch));
            }
        } else {
            TDstPixel* lineDst =
                static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst)) +
                (dy + sh - 1) * dpitch)) + dx + sw;

            for (int y = sy; y < sy + sh; ++y) {
                TDstPixel* out = lineDst;
                const unsigned char* src = map + aLineOffset[y];
                unsigned char code;
                unsigned int runLength;
                unsigned int skipped = 0;
                for (;;) {
                    code = *src >> kPackedLengthBits;
                    runLength = (*src & kPackedLengthMask) + 1;
                    ++src;
                    if (skipped + runLength >
                        static_cast<unsigned int>(sx)) {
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
                        out -= runLength;
                        src += runLength;
                    } else {
                        switch (code) {
                        case eRleControlShadow75:
                        case eRleControlShadow2: {
                            unsigned int count = runLength;
                            do {
                                --out;
                                *out = HalfPixel(*out) + QuarterPixel(*out);
                            } while (--count > 0);
                            break;
                        }
                        case eRleControlShadow3:
                        case eRleControlShadow50: {
                            unsigned int count = runLength;
                            do {
                                --out;
                                *out = HalfPixel(*out);
                            } while (--count > 0);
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
                    code = *src >> kPackedLengthBits;
                    runLength = (*src & kPackedLengthMask) + 1;
                    ++src;
                }

                lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                    static_cast<unsigned char*>(static_cast<void*>(lineDst)) - dpitch));
            }
        }
    }
}

void CSpriteFrame::DrawTileShadow(int sx, int sy, int sw, int sh,
                                  unsigned short* dst, int dx, int dy, int dw,
                                  int dh, int dpitch, TPalette16& pal,
                                  bool hFlipped,
                                  bool vFlipped) const
{
    if (EncodingMethod == eEncodeRaw)
        return;

    assert(EncodingMethod == eEncodeTilesetRLE);
    Clip(sx, sy, sw, sh, dx, dy, dw, dh, hFlipped, vFlipped);
    if (sw <= 0 || sh <= 0)
        return;

    if (TrueColorScreen())
        DrawTileShadowPixels(*this, sx, sy, sw, sh, AsPixel32(dst), dx, dy,
                             dpitch, hFlipped, vFlipped);
    else
        DrawTileShadowPixels(*this, sx, sy, sw, sh, dst, dx, dy, dpitch,
                             hFlipped, vFlipped);
}

// Ordinary effects use a transparent blit. With alpha enabled, general
// RLE literals blend equally with the destination. Control runs still
// leave the background visible.
template <class TDstPixel>
static void DrawSpellEffectPixels(const CSpriteFrame& frame, int sx, int sy,
                                  int sw, int sh, TDstPixel* dst, int dx,
                                  int dy, int dpitch,
                                  const TDstPixel* palette, bool hflip)
{
    typedef unsigned int TOffset;

    const unsigned char kOpaqueRunCode = kGeneralRLEOpaqueRunCode;
    const unsigned char* const map = frame.GetMap();
    const TOffset* const aLineOffset =
        static_cast<const TOffset*>(static_cast<const void*>(map));
    if (!hflip) {
        TDstPixel* lineDst =
            static_cast<TDstPixel*>(static_cast<void*>(
            static_cast<unsigned char*>(static_cast<void*>(dst))
            + dy * dpitch)) + dx;

        for (int y = sy; y < sy + sh; ++y) {
            TDstPixel* out = lineDst;
            const unsigned char* src = map + aLineOffset[y];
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
                        *out = HalfPixel(palette[*src++]) + HalfPixel(*out);
                        ++out;
                    } while (--count > 0);
                } else {
                    out += runLength;
                }
                remaining -= runLength;
                if (!remaining)
                    break;
                code = *src++;
                runLength = *src++ + 1;
            }

            lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(lineDst)) + dpitch));
        }
    } else {
        TDstPixel* lineDst =
            static_cast<TDstPixel*>(static_cast<void*>(
            static_cast<unsigned char*>(static_cast<void*>(dst))
            + dy * dpitch)) + dx + sw;

        for (int y = sy; y < sy + sh; ++y) {
            TDstPixel* out = lineDst;
            const unsigned char* src = map + aLineOffset[y];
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
                        --out;
                        *out = HalfPixel(palette[*src++]) + HalfPixel(*out);
                    } while (--count > 0);
                } else {
                    out -= runLength;
                }
                remaining -= runLength;
                if (!remaining)
                    break;
                code = *src++;
                runLength = *src++ + 1;
            }

            lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(lineDst)) + dpitch));
        }
    }
}

void CSpriteFrame::DrawSpellEffect(int sx, int sy, int sw, int sh,
                                   unsigned short* dst, int dx, int dy, int dw,
                                   int dh, int dpitch, TPalette16& pal,
                                   bool hflip,
                                   bool alpha) const
{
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
    Clip(sx, sy, sw, sh, dx, dy, dw, dh, hflip, false);

    if (sw <= 0 || sh <= 0)
        return;

    if (TrueColorScreen())
        DrawSpellEffectPixels(*this, sx, sy, sw, sh, AsPixel32(dst), dx, dy,
                              dpitch, pal.Palette32, hflip);
    else
        DrawSpellEffectPixels(*this, sx, sy, sw, sh, dst, dx, dy, dpitch,
                              pal.Palette, hflip);
}

// Work in half-size pixels while clipping. Round each crop edge up
// independently, then convert the visible span back to source pixels.
//
//     source x     0 1 2 3 4 5 6 7
//     crop [1,7)     . # . # . #       # = sampled
//     scaled x     0   1   2   3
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
    if (dx + sw > dw) {
        if (bHFlip)
            sx += dx + sw - dw;
        sw = dw - dx;
    }
    if (dy + sh > dh) {
        if (bVFlip)
            sy += dy + sh - dh;
        sh = dh - dy;
    }
    int scaledCroppedX = (CroppedX + 1) >> 1;
    int scaledCroppedY = (CroppedY + 1) >> 1;
    int scaledCroppedWidth = ((CroppedX + CroppedWidth + 1) >> 1) - scaledCroppedX;
    int scaledCroppedHeight = ((CroppedY + CroppedHeight + 1) >> 1) - scaledCroppedY;
    if (sx < scaledCroppedX) {
        int deltaX = scaledCroppedX - sx;
        if (!bHFlip)
            dx += deltaX;
        sw -= deltaX;
        sx = scaledCroppedX;
    }
    if (sy < scaledCroppedY) {
        int deltaY = scaledCroppedY - sy;
        if (!bVFlip)
            dy += deltaY;
        sh -= deltaY;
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

// Sample every other source pixel. An odd tail sets skip so the next
// run starts on the same sampling grid.
//
//     runs      abc|de|fgh
//     samples   a.c|.e|.g.
template <class TDstPixel>
static void DrawAdvObjWithFlagScaled50Pixels(const CSpriteFrame& frame,
                                             int sx, int sy, int sw, int sh,
                                             TDstPixel* dst, int dx, int dy,
                                             int dpitch,
                                             const TDstPixel* palette,
                                             TDstPixel flagcolor)
{
    typedef unsigned short TOffset;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    const unsigned char* const map = frame.GetMap();
    unsigned int cellsPerLine = frame.GetCroppedWidth() / kCellWidth;
    const TOffset* const aCellOffset =
        static_cast<const TOffset*>(static_cast<const void*>(map));
    TDstPixel* lineDst = static_cast<TDstPixel*>(static_cast<void*>(
        static_cast<unsigned char*>(static_cast<void*>(dst))
        + dy * dpitch + dx * sizeof(TDstPixel)));
    for (int y = sy; y < sy + sh; y += 2) {
        TDstPixel* out = lineDst;
        const unsigned char* src =
            map + aCellOffset[y * cellsPerLine + sx / kCellWidth];
        unsigned char code;
        unsigned int runLength;
        unsigned int skipped = sx & ~(kCellWidth - 1);
        for (;;) {
            code = *src >> kPackedLengthBits;
            runLength = (*src & kPackedLengthMask) + 1;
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
                    // fall through: when the flag has no color.
                default: {
                    unsigned int count = runLength;
                    if (skip)
                        count--;
                    out += (count + 1) / 2;
                    skip = (count & 1) != 0;
                    break;
                }
                }
            }
            remaining -= runLength;
            if (remaining == 0)
                break;
            code = *src >> kPackedLengthBits;
            runLength = (*src & kPackedLengthMask) + 1;
            src++;
        }
        lineDst = static_cast<TDstPixel*>(static_cast<void*>(
            static_cast<unsigned char*>(static_cast<void*>(lineDst))
            + dpitch));
    }
}

void CSpriteFrame::DrawAdvObjWithFlagScaled50(int sx, int sy, int sw, int sh,
                                              unsigned short* dst, int dx, int dy,
                                              int dw, int dh, int dpitch,
                                              TPalette16& pal,
                                              unsigned short flagcolor) const
{
    assert(EncodingMethod == eEncodeAdvObjRLE);
    ClipScaled50(sx, sy, sw, sh, dx, dy, dw, dh, false, false);
    if (sw <= 0 || sh <= 0)
        return;

    assert(CroppedWidth % kCellWidth == 0);
    if (TrueColorScreen())
        DrawAdvObjWithFlagScaled50Pixels(*this, sx, sy, sw, sh,
                                         AsPixel32(dst), dx, dy, dpitch,
                                         pal.Palette32,
                                         Pixel32FromRGB565(flagcolor));
    else
        DrawAdvObjWithFlagScaled50Pixels(*this, sx, sy, sw, sh, dst, dx, dy,
                                         dpitch, pal.Palette, flagcolor);
}

// Follow the same sampling grid as the flag pass, but write only shadows.
template <class TDstPixel>
static void DrawAdvObjShadowScaled50Pixels(const CSpriteFrame& frame,
                                           int sx, int sy, int sw, int sh,
                                           TDstPixel* dst, int dx, int dy,
                                           int dpitch)
{
    typedef unsigned short TOffset;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    const unsigned char* const map = frame.GetMap();
    unsigned int cellsPerLine = frame.GetCroppedWidth() / kCellWidth;
    const TOffset* const aCellOffset =
        static_cast<const TOffset*>(static_cast<const void*>(map));
    TDstPixel* lineDst = static_cast<TDstPixel*>(static_cast<void*>(
        static_cast<unsigned char*>(static_cast<void*>(dst))
        + dy * dpitch + dx * sizeof(TDstPixel)));
    for (int y = sy; y < sy + sh; y += 2) {
        TDstPixel* out = lineDst;
        const unsigned char* src =
            map + aCellOffset[y * cellsPerLine + sx / kCellWidth];
        unsigned char code;
        unsigned int runLength;
        unsigned int skipped = sx & ~(kCellWidth - 1);
        for (;;) {
            code = *src >> kPackedLengthBits;
            runLength = (*src & kPackedLengthMask) + 1;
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
                skip = (count & 1) != 0;
            }
            else {
                switch (code) {
                case eRleControlShadow75: {
                    unsigned int count = runLength;
                    if (skip)
                        count--;
                    while (count > 1) {
                        *out = HalfPixel(*out) + QuarterPixel(*out);
                        out++;
                        count -= 2;
                    }
                    skip = count > 0;
                    if (skip) {
                        *out = HalfPixel(*out) + QuarterPixel(*out);
                        out++;
                    }
                    break;
                }
                case eRleControlShadow50: {
                    unsigned int count = runLength;
                    if (skip)
                        count--;
                    while (count > 1) {
                        *out = HalfPixel(*out);
                        out++;
                        count -= 2;
                    }
                    skip = count > 0;
                    if (skip) {
                        *out = HalfPixel(*out);
                        out++;
                    }
                    break;
                }
                default: {
                    unsigned int count = runLength;
                    if (skip)
                        count--;
                    out += (count + 1) / 2;
                    skip = (count & 1) != 0;
                    break;
                }
                }
            }
            remaining -= runLength;
            if (remaining == 0)
                break;
            code = *src >> kPackedLengthBits;
            runLength = (*src & kPackedLengthMask) + 1;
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
    assert(EncodingMethod == eEncodeAdvObjRLE);
    ClipScaled50(sx, sy, sw, sh, dx, dy, dw, dh, false, false);
    if (sw <= 0 || sh <= 0)
        return;

    assert(CroppedWidth % kCellWidth == 0);
    if (TrueColorScreen())
        DrawAdvObjShadowScaled50Pixels(*this, sx, sy, sw, sh, AsPixel32(dst),
                                       dx, dy, dpitch);
    else
        DrawAdvObjShadowScaled50Pixels(*this, sx, sy, sw, sh, dst, dx, dy,
                                       dpitch);
}

// Sample the first pixel of each 2x2 square. Read forward on every row,
// even when a flip reverses the order of destination pixels.
template <class TDstPixel>
static void DrawTileScaled50Pixels(const CSpriteFrame& frame, int sx, int sy,
                                   int sw, int sh, TDstPixel* dst, int dx,
                                   int dy, int dpitch,
                                   const TDstPixel* palette, bool hFlipped,
                                   bool vFlipped)
{
    typedef unsigned short TOffset;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    const unsigned char* const map = frame.GetMap();
    const int pitch = frame.GetPitch();
    const TEncodingMethod encoding = frame.GetEncodingMethod();
    const TOffset* const aLineOffset =
        static_cast<const TOffset*>(static_cast<const void*>(map));
    if (!vFlipped) {
        if (!hFlipped) {
            TDstPixel* lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst))
                + dy * dpitch + dx * sizeof(TDstPixel)));
            if (encoding == eEncodeRaw) {
                const unsigned char* line = map + sy * pitch + sx;
                do {
                    TDstPixel* out = lineDst;
                    const unsigned char* src = line;
                    int remaining = sw;
                    do {
                        *out++ = palette[*src];
                        src += 2;
                        remaining -= 2;
                    } while (remaining > 0);
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst))
                        + dpitch));
                    line += pitch * 2;
                    sh -= 2;
                } while (sh > 0);
            }
            else {
                for (int y = sy; y < sy + sh; y += 2) {
                    TDstPixel* out = lineDst;
                    const unsigned char* src = map + aLineOffset[y];
                    unsigned char code;
                    unsigned int runLength;
                    unsigned int skipped = 0;
                    for (;;) {
                        code = *src >> kPackedLengthBits;
                        runLength = (*src & kPackedLengthMask) + 1;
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
                            skip = (count & 1) != 0;
                        }
                        remaining -= runLength;
                        if (remaining == 0)
                            break;
                        code = *src >> kPackedLengthBits;
                        runLength = (*src & kPackedLengthMask) + 1;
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
            if (encoding == eEncodeRaw) {
                const unsigned char* line = map + sy * pitch + sx;
                do {
                    TDstPixel* out = lineDst;
                    const unsigned char* src = line;
                    int remaining = sw;
                    do {
                        *--out = palette[*src];
                        src += 2;
                        remaining -= 2;
                    } while (remaining > 0);
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst))
                        + dpitch));
                    line += pitch * 2;
                    sh -= 2;
                } while (sh > 0);
            }
            else {
                for (int y = sy; y < sy + sh; y += 2) {
                    TDstPixel* out = lineDst;
                    const unsigned char* src = map + aLineOffset[y];
                    unsigned char code;
                    unsigned int runLength;
                    unsigned int skipped = 0;
                    for (;;) {
                        code = *src >> kPackedLengthBits;
                        runLength = (*src & kPackedLengthMask) + 1;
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
                            skip = (count & 1) != 0;
                        }
                        remaining -= runLength;
                        if (remaining == 0)
                            break;
                        code = *src >> kPackedLengthBits;
                        runLength = (*src & kPackedLengthMask) + 1;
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
            if (encoding == eEncodeRaw) {
                const unsigned char* line = map + sy * pitch + sx;
                do {
                    TDstPixel* out = lineDst;
                    const unsigned char* src = line;
                    int remaining = sw;
                    do {
                        *out++ = palette[*src];
                        src += 2;
                        remaining -= 2;
                    } while (remaining > 0);
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst))
                        - dpitch));
                    line += pitch * 2;
                    sh -= 2;
                } while (sh > 0);
            }
            else {
                for (int y = sy; y < sy + sh; y += 2) {
                    TDstPixel* out = lineDst;
                    const unsigned char* src = map + aLineOffset[y];
                    unsigned char code;
                    unsigned int runLength;
                    unsigned int skipped = 0;
                    for (;;) {
                        code = *src >> kPackedLengthBits;
                        runLength = (*src & kPackedLengthMask) + 1;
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
                            skip = (count & 1) != 0;
                        }
                        remaining -= runLength;
                        if (remaining == 0)
                            break;
                        code = *src >> kPackedLengthBits;
                        runLength = (*src & kPackedLengthMask) + 1;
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
            if (encoding == eEncodeRaw) {
                const unsigned char* line = map + sy * pitch + sx;
                do {
                    TDstPixel* out = lineDst;
                    const unsigned char* src = line;
                    int remaining = sw;
                    do {
                        *--out = palette[*src];
                        src += 2;
                        remaining -= 2;
                    } while (remaining > 0);
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst))
                        - dpitch));
                    line += pitch * 2;
                    sh -= 2;
                } while (sh > 0);
            }
            else {
                for (int y = sy; y < sy + sh; y += 2) {
                    TDstPixel* out = lineDst;
                    const unsigned char* src = map + aLineOffset[y];
                    unsigned char code;
                    unsigned int runLength;
                    unsigned int skipped = 0;
                    for (;;) {
                        code = *src >> kPackedLengthBits;
                        runLength = (*src & kPackedLengthMask) + 1;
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
                            skip = (count & 1) != 0;
                        }
                        remaining -= runLength;
                        if (remaining == 0)
                            break;
                        code = *src >> kPackedLengthBits;
                        runLength = (*src & kPackedLengthMask) + 1;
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

void CSpriteFrame::DrawTileScaled50(int sx, int sy, int sw, int sh,
                                    unsigned short* dst, int dx, int dy,
                                    int dw, int dh, int dpitch,
                                    TPalette16& pal, bool hFlipped, bool vFlipped) const
{
    assert(EncodingMethod == eEncodeTilesetRLE || EncodingMethod == eEncodeRaw);
    ClipScaled50(sx, sy, sw, sh, dx, dy, dw, dh, hFlipped, vFlipped);
    if (sw <= 0 || sh <= 0)
        return;

    if (TrueColorScreen())
        DrawTileScaled50Pixels(*this, sx, sy, sw, sh, AsPixel32(dst), dx, dy,
                               dpitch, pal.Palette32, hFlipped, vFlipped);
    else
        DrawTileScaled50Pixels(*this, sx, sy, sw, sh, dst, dx, dy, dpitch,
                               pal.Palette, hFlipped, vFlipped);
}

// Clip the quarter-size image before converting back to source units.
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
    if (dx + sw > dw) {
        if (bHFlip)
            sx += dx + sw - dw;
        sw = dw - dx;
    }
    if (dy + sh > dh) {
        if (bVFlip)
            sy += dy + sh - dh;
        sh = dh - dy;
    }
    int scaledCroppedX = (CroppedX + 3) >> 2;
    int scaledCroppedY = (CroppedY + 3) >> 2;
    int scaledCroppedWidth = ((CroppedX + CroppedWidth + 3) >> 2) - scaledCroppedX;
    int scaledCroppedHeight = ((CroppedY + CroppedHeight + 3) >> 2) - scaledCroppedY;
    if (sx < scaledCroppedX) {
        int deltaX = scaledCroppedX - sx;
        if (!bHFlip)
            dx += deltaX;
        sw -= deltaX;
        sx = scaledCroppedX;
    }
    if (sy < scaledCroppedY) {
        int deltaY = scaledCroppedY - sy;
        if (!bVFlip)
            dy += deltaY;
        sh -= deltaY;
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

// At quarter size, skip can carry up to three pixels into the next
// run. A whole short run can fall between two samples.
template <class TDstPixel>
static void DrawAdvObjWithFlagScaled25Pixels(const CSpriteFrame& frame,
                                             int sx, int sy, int sw, int sh,
                                             TDstPixel* dst, int dx, int dy,
                                             int dpitch,
                                             const TDstPixel* palette,
                                             TDstPixel flagcolor)
{
    typedef unsigned short TOffset;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    const unsigned char* const map = frame.GetMap();
    unsigned int cellsPerLine = frame.GetCroppedWidth() / kCellWidth;
    const TOffset* const aCellOffset =
        static_cast<const TOffset*>(static_cast<const void*>(map));
    TDstPixel* lineDst = static_cast<TDstPixel*>(static_cast<void*>(
        static_cast<unsigned char*>(static_cast<void*>(dst))
        + dy * dpitch + dx * sizeof(TDstPixel)));
    for (int y = sy; y < sy + sh; y += 4) {
        TDstPixel* out = lineDst;
        const unsigned char* src =
            map + aCellOffset[y * cellsPerLine + sx / kCellWidth];
        unsigned char code;
        unsigned int runLength;
        unsigned int skipped = sx & ~(kCellWidth - 1);
        for (;;) {
            code = *src >> kPackedLengthBits;
            runLength = (*src & kPackedLengthMask) + 1;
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
                            // Retail bug: Advancing by two here makes
                            // long flag runs too wide.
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
                    // fall through: when the flag has no color.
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
            code = *src >> kPackedLengthBits;
            runLength = (*src & kPackedLengthMask) + 1;
            src++;
        }
        lineDst = static_cast<TDstPixel*>(static_cast<void*>(
            static_cast<unsigned char*>(static_cast<void*>(lineDst))
            + dpitch));
    }
}

void CSpriteFrame::DrawAdvObjWithFlagScaled25(int sx, int sy, int sw, int sh,
                                              unsigned short* dst, int dx, int dy,
                                              int dw, int dh, int dpitch,
                                              TPalette16& pal,
                                              unsigned short flagcolor) const
{
    assert(EncodingMethod == eEncodeAdvObjRLE);
    ClipScaled25(sx, sy, sw, sh, dx, dy, dw, dh, false, false);
    if (sw <= 0 || sh <= 0)
        return;

    assert(CroppedWidth % kCellWidth == 0);
    if (TrueColorScreen())
        DrawAdvObjWithFlagScaled25Pixels(*this, sx, sy, sw, sh,
                                         AsPixel32(dst), dx, dy, dpitch,
                                         pal.Palette32,
                                         Pixel32FromRGB565(flagcolor));
    else
        DrawAdvObjWithFlagScaled25Pixels(*this, sx, sy, sw, sh, dst, dx, dy,
                                         dpitch, pal.Palette, flagcolor);
}

// Keep the shadow samples aligned with the quarter-size foreground.
template <class TDstPixel>
static void DrawAdvObjShadowScaled25Pixels(const CSpriteFrame& frame,
                                           int sx, int sy, int sw, int sh,
                                           TDstPixel* dst, int dx, int dy,
                                           int dpitch)
{
    typedef unsigned short TOffset;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    const unsigned char* const map = frame.GetMap();
    unsigned int cellsPerLine = frame.GetCroppedWidth() / kCellWidth;
    const TOffset* const aCellOffset =
        static_cast<const TOffset*>(static_cast<const void*>(map));
    TDstPixel* lineDst = static_cast<TDstPixel*>(static_cast<void*>(
        static_cast<unsigned char*>(static_cast<void*>(dst))
        + dy * dpitch + dx * sizeof(TDstPixel)));
    for (int y = sy; y < sy + sh; y += 4) {
        TDstPixel* out = lineDst;
        const unsigned char* src =
            map + aCellOffset[y * cellsPerLine + sx / kCellWidth];
        unsigned char code;
        unsigned int runLength;
        unsigned int skipped = sx & ~(kCellWidth - 1);
        for (;;) {
            code = *src >> kPackedLengthBits;
            runLength = (*src & kPackedLengthMask) + 1;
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
                        *out = HalfPixel(*out) + QuarterPixel(*out);
                        out++;
                        count -= 4;
                    }
                    if (count > 0) {
                        *out = HalfPixel(*out) + QuarterPixel(*out);
                        // Retail bug: Missing out++ after a partial run.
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
                        *out = HalfPixel(*out);
                        out++;
                        count -= 4;
                    }
                    if (count > 0) {
                        *out = HalfPixel(*out);
                        // Retail bug: Missing out++ after a partial run.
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
            code = *src >> kPackedLengthBits;
            runLength = (*src & kPackedLengthMask) + 1;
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
    assert(EncodingMethod == eEncodeAdvObjRLE);
    ClipScaled25(sx, sy, sw, sh, dx, dy, dw, dh, false, false);
    if (sw <= 0 || sh <= 0)
        return;

    assert(CroppedWidth % kCellWidth == 0);
    if (TrueColorScreen())
        DrawAdvObjShadowScaled25Pixels(*this, sx, sy, sw, sh, AsPixel32(dst),
                                       dx, dy, dpitch);
    else
        DrawAdvObjShadowScaled25Pixels(*this, sx, sy, sw, sh, dst, dx, dy,
                                       dpitch);
}

// Sample the first pixel of each 4x4 square. In packed rows, track
// the distance to the next sample across color and transparent runs.
template <class TDstPixel>
static void DrawTileScaled25Pixels(const CSpriteFrame& frame, int sx, int sy,
                                   int sw, int sh, TDstPixel* dst, int dx,
                                   int dy, int dpitch,
                                   const TDstPixel* palette, bool hFlipped,
                                   bool vFlipped)
{
    typedef unsigned short TOffset;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    const unsigned char* const map = frame.GetMap();
    const int pitch = frame.GetPitch();
    const TEncodingMethod encoding = frame.GetEncodingMethod();
    const TOffset* const aLineOffset =
        static_cast<const TOffset*>(static_cast<const void*>(map));
    if (!vFlipped) {
        if (!hFlipped) {
            TDstPixel* lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst))
                + dy * dpitch + dx * sizeof(TDstPixel)));
            if (encoding == eEncodeRaw) {
                const unsigned char* line = map + sy * pitch + sx;
                do {
                    TDstPixel* out = lineDst;
                    const unsigned char* src = line;
                    int remaining = sw;
                    do {
                        *out++ = palette[*src];
                        src += 4;
                        remaining -= 4;
                    } while (remaining > 0);
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst))
                        + dpitch));
                    line += pitch * 4;
                    sh -= 4;
                } while (sh > 0);
            }
            else {
                for (int y = sy; y < sy + sh; y += 4) {
                    TDstPixel* out = lineDst;
                    const unsigned char* src = map + aLineOffset[y];
                    unsigned char code;
                    unsigned int runLength;
                    unsigned int skipped = 0;
                    for (;;) {
                        code = *src >> kPackedLengthBits;
                        runLength = (*src & kPackedLengthMask) + 1;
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
                        code = *src >> kPackedLengthBits;
                        runLength = (*src & kPackedLengthMask) + 1;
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
            if (encoding == eEncodeRaw) {
                const unsigned char* line = map + sy * pitch + sx;
                do {
                    TDstPixel* out = lineDst;
                    const unsigned char* src = line;
                    int remaining = sw;
                    do {
                        *--out = palette[*src];
                        src += 4;
                        remaining -= 4;
                    } while (remaining > 0);
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst))
                        + dpitch));
                    line += pitch * 4;
                    sh -= 4;
                } while (sh > 0);
            }
            else {
                for (int y = sy; y < sy + sh; y += 4) {
                    TDstPixel* out = lineDst;
                    const unsigned char* src = map + aLineOffset[y];
                    unsigned char code;
                    unsigned int runLength;
                    unsigned int skipped = 0;
                    for (;;) {
                        code = *src >> kPackedLengthBits;
                        runLength = (*src & kPackedLengthMask) + 1;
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
                        code = *src >> kPackedLengthBits;
                        runLength = (*src & kPackedLengthMask) + 1;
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
            if (encoding == eEncodeRaw) {
                const unsigned char* line = map + sy * pitch + sx;
                do {
                    TDstPixel* out = lineDst;
                    const unsigned char* src = line;
                    int remaining = sw;
                    do {
                        *out++ = palette[*src];
                        src += 4;
                        remaining -= 4;
                    } while (remaining > 0);
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst))
                        - dpitch));
                    line += pitch * 4;
                    sh -= 4;
                } while (sh > 0);
            }
            else {
                for (int y = sy; y < sy + sh; y += 4) {
                    TDstPixel* out = lineDst;
                    const unsigned char* src = map + aLineOffset[y];
                    unsigned char code;
                    unsigned int runLength;
                    unsigned int skipped = 0;
                    for (;;) {
                        code = *src >> kPackedLengthBits;
                        runLength = (*src & kPackedLengthMask) + 1;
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
                        code = *src >> kPackedLengthBits;
                        runLength = (*src & kPackedLengthMask) + 1;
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
            if (encoding == eEncodeRaw) {
                const unsigned char* line = map + sy * pitch + sx;
                do {
                    TDstPixel* out = lineDst;
                    const unsigned char* src = line;
                    int remaining = sw;
                    do {
                        *--out = palette[*src];
                        src += 4;
                        remaining -= 4;
                    } while (remaining > 0);
                    lineDst = static_cast<TDstPixel*>(static_cast<void*>(
                        static_cast<unsigned char*>(static_cast<void*>(lineDst))
                        - dpitch));
                    line += pitch * 4;
                    sh -= 4;
                } while (sh > 0);
            }
            else {
                for (int y = sy; y < sy + sh; y += 4) {
                    TDstPixel* out = lineDst;
                    const unsigned char* src = map + aLineOffset[y];
                    unsigned char code;
                    unsigned int runLength;
                    unsigned int skipped = 0;
                    for (;;) {
                        code = *src >> kPackedLengthBits;
                        runLength = (*src & kPackedLengthMask) + 1;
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
                        code = *src >> kPackedLengthBits;
                        runLength = (*src & kPackedLengthMask) + 1;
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

void CSpriteFrame::DrawTileScaled25(int sx, int sy, int sw, int sh,
                                    unsigned short* dst, int dx, int dy,
                                    int dw, int dh, int dpitch,
                                    TPalette16& pal, bool hFlipped, bool vFlipped) const
{
    assert(EncodingMethod == eEncodeTilesetRLE || EncodingMethod == eEncodeRaw);
    ClipScaled25(sx, sy, sw, sh, dx, dy, dw, dh, hFlipped, vFlipped);
    if (sw <= 0 || sh <= 0)
        return;

    if (TrueColorScreen())
        DrawTileScaled25Pixels(*this, sx, sy, sw, sh, AsPixel32(dst), dx, dy,
                               dpitch, pal.Palette32, hFlipped, vFlipped);
    else
        DrawTileScaled25Pixels(*this, sx, sy, sw, sh, dst, dx, dy, dpitch,
                               pal.Palette, hFlipped, vFlipped);
}
