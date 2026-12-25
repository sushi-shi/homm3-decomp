#include "va.h"

#include <assert.h>
#include <limits>
#include <string.h>
// Evidence: With the standard headers precompiled, SoD emits
// numeric_limits<unsigned char>::max at 0x4deb40. Adding the sprite
// declarations to the prefix delays it until after DrawTile.
#pragma hdrstop

#include "csprite.h"
#include "pcx.h"

// Static mask storage, set by SetPixelFormat before sprite drawing.
DATA(0x006968a4) unsigned short CSpriteFrame::div2mask;
DATA(0x006968aa) unsigned short CSpriteFrame::div4mask;


// General RLE stores two bytes per run. Code 255 introduces literal
// palette indices. The second byte stores the pixel count minus one.
//
// Evidence: Dreamcast 0x79418 retains numeric_limits<unsigned char>::max.
// The initializers at 0x47c260 and 0x47c270 store 255 and 256.
DATA(0x006968a6) static const unsigned char kGeneralRLEOpaqueRunCode =
    std::numeric_limits<unsigned char>::max();
VA_COMPGEN_AT(h3maped, 0x004dec20, 0x8, STATIC_CTOR, kGeneralRLEOpaqueRunCode)
VA_COMPGEN_AT(h3ccmped, 0x0044b260, 0x8, STATIC_CTOR, kGeneralRLEOpaqueRunCode)

DATA(0x006968b0) static const unsigned int kGeneralRLEMaxRunLength =
    std::numeric_limits<unsigned char>::max() + 1;
VA_COMPGEN_AT(h3maped, 0x004dec40, 0xb, STATIC_CTOR, kGeneralRLEMaxRunLength)
VA_COMPGEN_AT(h3ccmped, 0x0044b280, 0xb, STATIC_CTOR, kGeneralRLEMaxRunLength)

// A packed run stores the code in the high three bits and length - 1
// in the low five. General RLE uses a whole byte for each.
const int kPackedLengthBits = 5;
const int kPackedLengthMask = ePackedRleMaxRunLength - 1;

// Offsets are measured in bytes from the start of the encoded map.
typedef unsigned int TGeneralRLEOffset;
typedef unsigned short TTilesetRLEOffset;
typedef unsigned short TAdvObjRLEOffset;

// Each 32-pixel span in an adventure object row has its own offset.
//
// Evidence: Loki GetPixel 0x819c301 checks CroppedWidth % kCellWidth.
static const unsigned int kCellWidth = 32;

DC_ADDRESS(0x074600, 0x64)
DC_LOC(67, 3)
CSpriteFrame::CSpriteFrame()
    : resource(NULL, RType_null),
      DataSize(0), ImageSize(0), EncodingMethod(eEncodeRaw),
      Width(0), Height(0), CroppedWidth(0), CroppedHeight(0),
      CroppedX(0), CroppedY(0), Pitch(0), map(NULL)
{
}

VA(0x0047c2b0, 0xa7)
DC_ADDRESS(0x074664, 0xaa)
MAC_ADDRESS(0x08b24c, 0xc8)
OD_ADDRESS(0x4da090, 0x111)
DC_LOC(76, 47)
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

VA(0x0047c360, 0xc9)
DC_ADDRESS(0x074710, 0xba)
MAC_ADDRESS(0x08b314, 0xd4)
OD_ADDRESS(0x4da1f0, 0x10f)
DC_LOC(130, 51)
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

DC_ADDRESS(0x0747cc, 0x6e)
DC_LOC(188, 11)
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

VA_COMPGEN(0x0047c280, 0x21, SCALAR_DELETING_DTOR, CSpriteFrame)

VA(0x0047c430, 0x22)
DC_ADDRESS(0x07483c, 0x6e)
MAC_ADDRESS(0x08b3e8, 0x70)  // vtable 0x63d6bc + resource::~resource
OD_ADDRESS(0x4da480, 0x42)
DC_LOC(202, 11)
CSpriteFrame::~CSpriteFrame()
{
    if (map)
        delete[] map;
}

// Windows owns the byte array. Dreamcast may also own a DirectDraw surface.
DC_ADDRESS(0x0748ac, 0x6a)
DC_LOC(217, 25)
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
//
//     565     RRRRRGGGGGGBBBBB
//     div2    0111101111101111
//     div4    0011100111100111
VA(0x0047c460, 0xF7)
DC_ADDRESS(0x074918, 0xfe)
MAC_ADDRESS(0x08b458, 0x2ac)
OD_ADDRESS(0x4da5b0, 0x16d)
DC_LOC(245, 34)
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

VA(0x0047c560, 0x07)
MAC_ADDRESS(0x08b704, 0xc)  // vtable slot 2: fixed object extent + owned bytes
OD_ADDRESS(0x4da780, 0x1c)
int CSpriteFrame::get_memory_usage() const
{
    return sizeof(*this) + DataSize;
}

// Convert the PCX to tightly packed rows, top row first.
DC_ADDRESS(0x074a18, 0xdc)
DC_LOC(283, 80)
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
DC_ADDRESS(0x074af4, 0x26a)
DC_LOC(368, 170)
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
DC_ADDRESS(0x074d60, 0x16a)
DC_LOC(542, 97)
CSpriteFrame::TPixel CSpriteFrame::GetPixel(int x, int y) const
{
    x -= CroppedX;
    if (x < 0 || x >= CroppedWidth)
        return 0;
    y -= CroppedY;
    if (y < 0 || y >= CroppedHeight)
        return 0;

    TPixel pixel;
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
    }
    return pixel;
}

// Crop a raw frame in memory using the same edge scans as the PCX importer.
DC_ADDRESS(0x074ecc, 0x1c6)
DC_LOC(645, 118)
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

DC_ADDRESS(0x075094, 0x44)
DC_LOC(768, 21)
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

// Count the output bytes before allocating the new map, then repeat the
// scan to write it. Indices 0 through 9 have their own run codes.
// All higher indices share a literal run of up to 256 pixels.
DC_ADDRESS(0x0750d8, 0x1b2)
DC_LOC(791, 101)
void CSpriteFrame::EncodeGeneral()
{
    typedef unsigned int TOffset;

    // Evidence: Dreamcast places both local copies beside Draw's statics.
    // Loki initializes them here on first use. Windows retains the storage
    // even when the linker discards the encoder.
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
DC_ADDRESS(0x07528c, 0x1b2)
DC_LOC(894, 116)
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
DC_ADDRESS(0x075440, 0x3d0)
DC_LOC(1012, 250)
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
//
// Evidence: Loki preserves the grouping width - (x + w).
DC_ADDRESS(0x079294, 0x184)
DC_LOC(1265, 89)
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
//
// Evidence: SoD 3.1 /Od 0x4dc8e0 tests the decremented unsigned count.
// Every nonempty run executes the copy loop at least once.
VA(0x0047c570, 0x465)
DC_ADDRESS(0x075810, 0x310)
MAC_ADDRESS(0x08b710, 0x430)
OD_ADDRESS(0x4dc8e0, 0x52c)
DC_LOC(1357, 196)
void CSpriteFrame::Draw(int sx, int sy, int sw, int sh,
                        unsigned short* dst, int dx, int dy, int dw, int dh,
                        int dpitch, TPalette16& pal, bool hflip,
                        bool tblit) const
{
    typedef unsigned int TOffset;
    typedef Bitmap16Bit::TPixel TDstPixel;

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
    DATA_COMPGEN_GUARD(0x006968b7, drawOpaqueRunCodeGuard, kOpaqueRunCode)
    DATA(0x0069689c)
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

// Alpha blends literal pixels equally with the destination. The outline
// color changes how three control codes treat the destination.
//
//     code        1      4      5       6       7
//     no outline  3/4    1/2    skip    1/2     3/4
//     outline     3/4    1/2    color   color   color
//
// Evidence: Dreamcast records TOffset, TDstPixel and aLineOffset.
// SoD 3.1 /Od 0x4dd2c0 uses the same run loops as Draw. The second
// dispatch arm shares Draw's else-if scope for kOpaqueRunCode.
VA(0x0047c9e0, 0x6BC)
DC_ADDRESS(0x075b20, 0x540)
MAC_ADDRESS(0x08bb40, 0x6f4)
OD_ADDRESS(0x4dd2c0, 0x98f)
DC_LOC(1878, 353)
void CSpriteFrame::DrawCreatureImpl(int sx, int sy, int sw, int sh,
                                    unsigned short* dst, int dx, int dy,
                                    int dw, int dh, int dpitch,
                                    TPalette16& pal, bool hflip,
                                    unsigned short outcolor,
                                    bool bAlpha) const
{
    typedef unsigned int TOffset;
    typedef Bitmap16Bit::TPixel TDstPixel;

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
    const TOffset* aLineOffset;
    const TDstPixel* palette;
    DATA_COMPGEN_GUARD(0x006968b4, creatureOpaqueRunCodeGuard, kOpaqueRunCode)
    DATA(0x006968b5)
    static const unsigned char kOpaqueRunCode = kGeneralRLEOpaqueRunCode;
    Clip(sx, sy, sw, sh, dx, dy, dw, dh, hflip, false);

    if (sw <= 0 || sh <= 0)
        return;

    aLineOffset =
        static_cast<const TOffset*>(static_cast<const void*>(map));
    palette = pal.Palette;
    if (!hflip) {
        TDstPixel* lineDst =
            static_cast<TDstPixel*>(static_cast<void*>(
            static_cast<unsigned char*>(static_cast<void*>(dst))
            + dy * dpitch + dx * 2));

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
                            *out = ((palette[*src++] >> 1) & div2mask)
                                 + ((*out >> 1) & div2mask);
                            ++out;
                        } while (--count > 0);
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
                        } while (--count > 0);
                        break;
                    }
                    case eRleControlShadow50:
                    case eRleControlOutline6: {
                        unsigned int count = runLength;
                        do {
                            *out = (*out >> 1) & div2mask;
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
                            *out = ((*out >> 1) & div2mask)
                                 + ((*out >> 2) & div4mask);
                            ++out;
                        } while (--count > 0);
                        break;
                    }
                    case eRleControlShadow50: {
                        unsigned int count = runLength;
                        do {
                            *out = (*out >> 1) & div2mask;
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
                            *out = ((palette[*src++] >> 1) & div2mask)
                                 + ((*out >> 1) & div2mask);
                        } while (--count > 0);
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
                        } while (--count > 0);
                        break;
                    }
                    case eRleControlShadow50:
                    case eRleControlOutline6: {
                        unsigned int count = runLength;
                        do {
                            --out;
                            *out = (*out >> 1) & div2mask;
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
                            *out = ((*out >> 1) & div2mask)
                                 + ((*out >> 2) & div4mask);
                        } while (--count > 0);
                        break;
                    }
                    case eRleControlShadow50: {
                        unsigned int count = runLength;
                        do {
                            --out;
                            *out = (*out >> 1) & div2mask;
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

// Start at the cell containing sx and scan to the first visible run.
// Code 7 copies literal colors. Code 5 draws a flag if a color was
// supplied. The remaining runs leave the background visible.
VA(0x0047d0a0, 0x44B)
DC_ADDRESS(0x076060, 0x324)
MAC_ADDRESS(0x08c234, 0x460) // retail packed-cell decoder + DC source identity
OD_ADDRESS(0x4ddec0, 0x4fc)
DC_LOC(2234, 207)
void CSpriteFrame::DrawAdvObjImpl(int sx, int sy, int sw, int sh,
                                  unsigned short* dst, int dx, int dy, int dw,
                                  int dh, int dpitch, TPalette16& pal,
                                  bool hflip,
                                  unsigned short flagcolor) const
{
    typedef unsigned short TOffset;
    typedef Bitmap16Bit::TPixel TDstPixel;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    unsigned int cellsPerLine;
    const TOffset* aCellOffset;

    if (EncodingMethod == eEncodeGeneralRLE) {
        // Retail bug: The source x argument is sw, as in DrawTile. The
        // game never draws a sprite with this encoding here.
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
    cellsPerLine = CroppedWidth / kCellWidth;
    aCellOffset = static_cast<const TOffset*>(static_cast<const void*>(map));
    const TDstPixel* const palette = pal.Palette;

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

// Blend both the literal pixels and the flag color halfway into the
// background. The caller has already selected adventure-object RLE.
//
// Evidence: DrawSpellEffect passes a zero flag color before hflip.
// DrawAdvObjImpl takes those two arguments in reverse order.
VA(0x0047d4f0, 0x43C)
DC_ADDRESS(0x076384, 0x302)
MAC_ADDRESS(0x08c694, 0x450)  // anchor-caller (DrawSpellEffect 0x47efca) + DC source identity
OD_ADDRESS(0x4de500, 0x4f9)
DC_LOC(2444, 198)
void CSpriteFrame::DrawAdvObjWithFlagAlpha(int sx, int sy, int sw, int sh,
                                           unsigned short* dst, int dx, int dy,
                                           int dw, int dh, int dpitch,
                                           TPalette16& pal,
                                           unsigned short flagcolor,
                                           bool hflip) const
{
    typedef unsigned short TOffset;
    typedef Bitmap16Bit::TPixel TDstPixel;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    unsigned int cellsPerLine;
    const TOffset* aCellOffset;

    assert(EncodingMethod == eEncodeAdvObjRLE);
    Clip(sx, sy, sw, sh, dx, dy, dw, dh, hflip, false);
    if (sw <= 0 || sh <= 0)
        return;

    assert(CroppedWidth % kCellWidth == 0);
    cellsPerLine = CroppedWidth / kCellWidth;
    aCellOffset = static_cast<const TOffset*>(static_cast<const void*>(map));
    const TDstPixel* const palette = pal.Palette;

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
                        *out = ((palette[*src++] >> 1) & div2mask)
                             + ((*out >> 1) & div2mask);
                        ++out;
                    } while (--count > 0);
                } else {
                    switch (code) {
                    case eRleControlOutline5:
                        if (flagcolor) {
                            unsigned int count = runLength;
                            do {
                                *out = ((flagcolor >> 1) & div2mask)
                                     + ((*out >> 1) & div2mask);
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
                    unsigned int count = runLength;
                    do {
                        --out;
                        *out = ((palette[*src++] >> 1) & div2mask)
                             + ((*out >> 1) & div2mask);
                    } while (--count > 0);
                } else {
                    switch (code) {
                    case eRleControlOutline5:
                        if (flagcolor) {
                            unsigned int count = runLength;
                            do {
                                --out;
                                *out = ((flagcolor >> 1) & div2mask)
                                     + ((*out >> 1) & div2mask);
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

// The adventure object and hero shadow passes darken existing pixels.
// Code 1 keeps three quarters of each channel, code 4 keeps half.
// Skip literal colors, which the foreground pass draws separately.
VA(0x0047d930, 0x40F)
DC_ADDRESS(0x076688, 0x2fe)
MAC_ADDRESS(0x08cae4, 0x440)  // anchor-callee (CSprite::DrawAdvObjShadow/DrawHeroShadow) + DC source identity
OD_ADDRESS(0x4deb60, 0x4da)
DC_LOC(2645, 208)
void CSpriteFrame::DrawAdvObjShadowImpl(int sx, int sy, int sw, int sh,
                                        unsigned short* dst, int dx, int dy,
                                        int dw, int dh, int dpitch,
                                        TPalette16& pal,
                                        bool hflip) const
{
    typedef unsigned short TOffset;
    typedef Bitmap16Bit::TPixel TDstPixel;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    unsigned int cellsPerLine;
    const TOffset* aCellOffset;

    assert(EncodingMethod == eEncodeAdvObjRLE);
    Clip(sx, sy, sw, sh, dx, dy, dw, dh, hflip, false);
    if (sw <= 0 || sh <= 0)
        return;

    assert(CroppedWidth % kCellWidth == 0);
    cellsPerLine = CroppedWidth / kCellWidth;
    aCellOffset = static_cast<const TOffset*>(static_cast<const void*>(map));
    // Dead in retail (never read; SoD 3.1 /Od 0x4debc6, unconfirmed in Complete):
    const TDstPixel* const palette = pal.Palette;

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
                            *out = ((*out >> 1) & div2mask)
                                 + ((*out >> 2) & div4mask);
                            ++out;
                        } while (--count > 0);
                        break;
                    }
                    case eRleControlShadow50: {
                        unsigned int count = runLength;
                        do {
                            *out = (*out >> 1) & div2mask;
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
                            *out = ((*out >> 1) & div2mask)
                                 + ((*out >> 2) & div4mask);
                        } while (--count > 0);
                        break;
                    }
                    case eRleControlShadow50: {
                        unsigned int count = runLength;
                        do {
                            --out;
                            *out = (*out >> 1) & div2mask;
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

// Read each tile from top left to bottom right. The flips select the
// starting corner and the direction of writes to the destination.
//
//       normal    horizontal    vertical    both
//        A B          B A          C D       D C
//        C D          D C          A B       B A
//
// Raw rows enter the eight-pixel copy loop at the remainder. Packed rows
// have one offset each and only literal runs supply colors.
VA(0x0047dd40, 0xAD8)
DC_ADDRESS(0x076988, 0x762)
MAC_ADDRESS(0x08cf24, 0x834) // retail raw/tileset decoder + DC source identity
OD_ADDRESS(0x4df170, 0x133d)
DC_LOC(2856, 506)
void CSpriteFrame::DrawTile(int sx, int sy, int sw, int sh, unsigned short* dst,
                            int dx, int dy, int dw, int dh, int dpitch,
                            TPalette16& pal, bool hFlipped,
                            bool vFlipped) const
{
    typedef unsigned short TOffset;
    typedef Bitmap16Bit::TPixel TDstPixel;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    if (EncodingMethod == eEncodeGeneralRLE) {
        // Retail bug: The source x argument is sw, as in DrawAdvObjImpl.
        // The game never draws a sprite with this encoding here.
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

    const TOffset* const aLineOffset = static_cast<const TOffset*>(
        static_cast<const void*>(map));
    const TDstPixel* const palette = pal.Palette;
    if (!vFlipped) {
        if (!hFlipped) {
            TDstPixel* lineDst =
                static_cast<TDstPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst)) +
                dy * dpitch)) + dx;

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

// Raw tiles have no shadow runs. In packed tiles codes 1 and 2 leave
// three quarters of the destination intensity, codes 3 and 4 leave half.
//
// Evidence: The jump table at 0x47ef20 pairs the four codes. Alignment
// determines whether VC6 reads div4mask as a word or a dword. The game
// places the mask at 0x6968aa between the run-code statics.
VA(0x0047e820, 0x740)
DC_ADDRESS(0x0770ec, 0x576)
MAC_ADDRESS(0x08d758, 0x7a0)  // anchor-callee (CSprite::DrawTileShadow/DrawShroudTile) + DC source identity
OD_ADDRESS(0x4e0980, 0xaf1)
DC_LOC(3365, 408)
void CSpriteFrame::DrawTileShadow(int sx, int sy, int sw, int sh,
                                  unsigned short* dst, int dx, int dy, int dw,
                                  int dh, int dpitch, TPalette16& pal,
                                  bool hFlipped,
                                  bool vFlipped) const
{
    typedef unsigned short TOffset;
    typedef Bitmap16Bit::TPixel TDstPixel;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    if (EncodingMethod == eEncodeRaw)
        return;

    assert(EncodingMethod == eEncodeTilesetRLE);
    Clip(sx, sy, sw, sh, dx, dy, dw, dh, hFlipped, vFlipped);
    if (sw <= 0 || sh <= 0)
        return;

    const TOffset* aLineOffset =
        static_cast<const TOffset*>(
            static_cast<const void*>(map));
    // Dead in retail (never read; SoD 3.1 /Od 0x4e09ea, unconfirmed in Complete):
    const TDstPixel* const palette = pal.Palette;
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
                                *out = ((*out >> 1) & div2mask)
                                     + ((*out >> 2) & div4mask);
                                ++out;
                            } while (--count > 0);
                            break;
                        }
                        case eRleControlShadow3:
                        case eRleControlShadow50: {
                            unsigned int count = runLength;
                            do {
                                *out = (*out >> 1) & div2mask;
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
                                *out = ((*out >> 1) & div2mask)
                                     + ((*out >> 2) & div4mask);
                            } while (--count > 0);
                            break;
                        }
                        case eRleControlShadow3:
                        case eRleControlShadow50: {
                            unsigned int count = runLength;
                            do {
                                --out;
                                *out = (*out >> 1) & div2mask;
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
                                *out = ((*out >> 1) & div2mask)
                                     + ((*out >> 2) & div4mask);
                                ++out;
                            } while (--count > 0);
                            break;
                        }
                        case eRleControlShadow3:
                        case eRleControlShadow50: {
                            unsigned int count = runLength;
                            do {
                                *out = (*out >> 1) & div2mask;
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
                                *out = ((*out >> 1) & div2mask)
                                     + ((*out >> 2) & div4mask);
                            } while (--count > 0);
                            break;
                        }
                        case eRleControlShadow3:
                        case eRleControlShadow50: {
                            unsigned int count = runLength;
                            do {
                                --out;
                                *out = (*out >> 1) & div2mask;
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

// Ordinary effects use a transparent blit. With alpha enabled, general
// RLE literals blend equally with the destination. Control runs still
// leave the background visible.
VA(0x0047ef60, 0x47C)
DC_ADDRESS(0x077664, 0x338)
MAC_ADDRESS(0x08def8, 0x44c)  // anchor-callee (CSprite::DrawSpellEffect) + DC source identity
OD_ADDRESS(0x4e1730, 0x525)
DC_LOC(3776, 170)
void CSpriteFrame::DrawSpellEffect(int sx, int sy, int sw, int sh,
                                   unsigned short* dst, int dx, int dy, int dw,
                                   int dh, int dpitch, TPalette16& pal,
                                   bool hflip,
                                   bool alpha) const
{
    typedef unsigned int TOffset;
    typedef Bitmap16Bit::TPixel TDstPixel;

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
    const TOffset* aLineOffset;
    DATA_COMPGEN_GUARD(0x006968a7, spellEffectOpaqueRunCodeGuard, kOpaqueRunCode)
    DATA(0x006968b6)
    static const unsigned char kOpaqueRunCode = kGeneralRLEOpaqueRunCode;
    Clip(sx, sy, sw, sh, dx, dy, dw, dh, hflip, false);

    if (sw <= 0 || sh <= 0)
        return;

    aLineOffset =
        static_cast<const TOffset*>(static_cast<const void*>(map));
    const TDstPixel* const palette = pal.Palette;
    if (!hflip) {
        TDstPixel* lineDst =
            static_cast<TDstPixel*>(static_cast<void*>(
            static_cast<unsigned char*>(static_cast<void*>(dst))
            + dy * dpitch + dx * 2));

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
                        *out = ((palette[*src++] >> 1) & div2mask)
                             + ((*out >> 1) & div2mask);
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
                        *out = ((palette[*src++] >> 1) & div2mask)
                             + ((*out >> 1) & div2mask);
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

// Work in half-size pixels while clipping. Round each crop edge up
// independently, then convert the visible span back to source pixels.
//
//     source x     0 1 2 3 4 5 6 7
//     crop [1,7)     . # . # . #       # = sampled
//     scaled x     0   1   2   3
DC_ADDRESS(0x07799c, 0x1d0)
DC_LOC(3949, 103)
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
DC_ADDRESS(0x077b6c, 0x1ea)
DC_LOC(4054, 129)
void CSpriteFrame::DrawAdvObjWithFlagScaled50(int sx, int sy, int sw, int sh,
                                              unsigned short* dst, int dx, int dy,
                                              int dw, int dh, int dpitch,
                                              TPalette16& pal,
                                              unsigned short flagcolor) const
{
    typedef unsigned short TOffset;
    typedef Bitmap16Bit::TPixel TDstPixel;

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
                    // Fall through when the flag has no color.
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

// Follow the same sampling grid as the flag pass, but write only shadows.
DC_ADDRESS(0x077d58, 0x240)
DC_LOC(4187, 140)
void CSpriteFrame::DrawAdvObjShadowScaled50(int sx, int sy, int sw, int sh,
                                            unsigned short* dst, int dx, int dy,
                                            int dw, int dh, int dpitch,
                                            TPalette16& pal) const
{
    typedef unsigned short TOffset;
    typedef Bitmap16Bit::TPixel TDstPixel;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    assert(EncodingMethod == eEncodeAdvObjRLE);
    ClipScaled50(sx, sy, sw, sh, dx, dy, dw, dh, false, false);
    if (sw <= 0 || sh <= 0)
        return;

    assert(CroppedWidth % kCellWidth == 0);
    unsigned int cellsPerLine = CroppedWidth / kCellWidth;
    const TOffset* const aCellOffset =
        static_cast<const TOffset*>(static_cast<const void*>(map));
    // Dead in retail (never read; SoD 3.1 /Od 0x4e2614, unconfirmed in Complete):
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

// Sample the first pixel of each 2x2 square. Read forward on every row,
// even when a flip reverses the order of destination pixels.
DC_ADDRESS(0x077f98, 0x606)
DC_LOC(4330, 469)
void CSpriteFrame::DrawTileScaled50(int sx, int sy, int sw, int sh,
                                    unsigned short* dst, int dx, int dy,
                                    int dw, int dh, int dpitch,
                                    TPalette16& pal, bool hFlipped, bool vFlipped) const
{
    typedef unsigned short TOffset;
    typedef Bitmap16Bit::TPixel TDstPixel;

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

// Clip the quarter-size image before converting back to source units.
DC_ADDRESS(0x0785a0, 0x1d4)
DC_LOC(4802, 103)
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
DC_ADDRESS(0x078774, 0x208)
DC_LOC(4907, 143)
void CSpriteFrame::DrawAdvObjWithFlagScaled25(int sx, int sy, int sw, int sh,
                                              unsigned short* dst, int dx, int dy,
                                              int dw, int dh, int dpitch,
                                              TPalette16& pal,
                                              unsigned short flagcolor) const
{
    typedef unsigned short TOffset;
    typedef Bitmap16Bit::TPixel TDstPixel;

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
                    // Fall through when the flag has no color.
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

// Keep the shadow samples aligned with the quarter-size foreground.
DC_ADDRESS(0x07897c, 0x262)
DC_LOC(5054, 144)
void CSpriteFrame::DrawAdvObjShadowScaled25(int sx, int sy, int sw, int sh,
                                            unsigned short* dst, int dx, int dy,
                                            int dw, int dh, int dpitch,
                                            TPalette16& pal) const
{
    typedef unsigned short TOffset;
    typedef Bitmap16Bit::TPixel TDstPixel;

    static const unsigned char kOpaqueRunCode = ePackedRleLiteral;

    assert(EncodingMethod == eEncodeAdvObjRLE);
    ClipScaled25(sx, sy, sw, sh, dx, dy, dw, dh, false, false);
    if (sw <= 0 || sh <= 0)
        return;

    assert(CroppedWidth % kCellWidth == 0);
    unsigned int cellsPerLine = CroppedWidth / kCellWidth;
    const TOffset* const aCellOffset =
        static_cast<const TOffset*>(static_cast<const void*>(map));
    // Dead in retail (never read; SoD 3.1 /Od 0x4e4524, unconfirmed in Complete):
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
                        *out = ((*out >> 1) & div2mask)
                             + ((*out >> 2) & div4mask);
                        out++;
                        count -= 4;
                    }
                    if (count > 0) {
                        *out = ((*out >> 1) & div2mask)
                             + ((*out >> 2) & div4mask);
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
                        *out = (*out >> 1) & div2mask;
                        out++;
                        count -= 4;
                    }
                    if (count > 0) {
                        *out = (*out >> 1) & div2mask;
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

// Sample the first pixel of each 4x4 square. In packed rows, track
// the distance to the next sample across color and transparent runs.
DC_ADDRESS(0x078be0, 0x67e)
DC_LOC(5201, 517)
void CSpriteFrame::DrawTileScaled25(int sx, int sy, int sw, int sh,
                                    unsigned short* dst, int dx, int dy,
                                    int dw, int dh, int dpitch,
                                    TPalette16& pal, bool hFlipped, bool vFlipped) const
{
    typedef unsigned short TOffset;
    typedef Bitmap16Bit::TPixel TDstPixel;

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
