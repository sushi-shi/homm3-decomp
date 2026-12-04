// Reconstructed Victor Image Processing Library member (Catenary Systems): the
// TIFF module with its CCITT Group 3 code tables, of which only the data and
// the lock cleanup are linked. The original source and object names are
// unknown; see "Library members" in docs/vc6/victor-library.md for how retail
// fixes this member's place.
#include "va.h"

#include "victor.h"

// The IFD image with its value area. Type and member names are invented.
#pragma pack(push, 2)
struct VictorTiffIfdImage {
    VictorTiffIfd m_ifd;
    unsigned long m_xResolution[2];
    unsigned long m_yResolution[2];
    unsigned short m_bitsPerSample[3];
    char m_documentName[16];
};
#pragma pack(pop)
SIZE(VictorTiffIfdImage, 0x110);

// TIFF .rdata: starts 8-byte aligned behind the JPEG member's tables; the two
// zero bytes after the type sizes are alignment and remain unclaimed.
// TIFF 5.0 field-type byte sizes for types 0..5 (none, BYTE, ASCII, SHORT,
// LONG, RATIONAL).
DATA(0x006440e8) extern const unsigned char g_victorTiffTypeSizes[6] = {
    0, 1, 1, 2, 4, 8
};
// PageNumber, Predictor and ColorMap tag rows; the IFD template below ends
// with the same three tags.
DATA(0x006440f0) extern const VictorTiffTagDefault g_victorTiffTagDefaults[3] = {
    { 0x129, 3, 2, 0, 0 },
    { 0x13d, 3, 1, 1, 0 },
    { 0x140, 3, 0, 0, 0 }
};

// TIFF .data.
// ITU T.4 (CCITT Group 3) code words as { code, bit length }: 64 terminating
// codes, 27 make-up codes (64..1728) and the 13 shared extended make-up codes
// (1792..2560) for each color, then the nine T.4 two-dimensional mode codes
// (VR3, VR2, VR1, V0, VL1, VL2, VL3, pass, horizontal).
DATA(0x0068d360) unsigned char g_victorCcittWhiteCodes[104][2] = {
    { 0x35, 8 }, { 0x07, 6 }, { 0x07, 4 }, { 0x08, 4 }, { 0x0b, 4 }, { 0x0c, 4 }, { 0x0e, 4 }, { 0x0f, 4 },
    { 0x13, 5 }, { 0x14, 5 }, { 0x07, 5 }, { 0x08, 5 }, { 0x08, 6 }, { 0x03, 6 }, { 0x34, 6 }, { 0x35, 6 },
    { 0x2a, 6 }, { 0x2b, 6 }, { 0x27, 7 }, { 0x0c, 7 }, { 0x08, 7 }, { 0x17, 7 }, { 0x03, 7 }, { 0x04, 7 },
    { 0x28, 7 }, { 0x2b, 7 }, { 0x13, 7 }, { 0x24, 7 }, { 0x18, 7 }, { 0x02, 8 }, { 0x03, 8 }, { 0x1a, 8 },
    { 0x1b, 8 }, { 0x12, 8 }, { 0x13, 8 }, { 0x14, 8 }, { 0x15, 8 }, { 0x16, 8 }, { 0x17, 8 }, { 0x28, 8 },
    { 0x29, 8 }, { 0x2a, 8 }, { 0x2b, 8 }, { 0x2c, 8 }, { 0x2d, 8 }, { 0x04, 8 }, { 0x05, 8 }, { 0x0a, 8 },
    { 0x0b, 8 }, { 0x52, 8 }, { 0x53, 8 }, { 0x54, 8 }, { 0x55, 8 }, { 0x24, 8 }, { 0x25, 8 }, { 0x58, 8 },
    { 0x59, 8 }, { 0x5a, 8 }, { 0x5b, 8 }, { 0x4a, 8 }, { 0x4b, 8 }, { 0x32, 8 }, { 0x33, 8 }, { 0x34, 8 },
    { 0x1b, 5 }, { 0x12, 5 }, { 0x17, 6 }, { 0x37, 7 }, { 0x36, 8 }, { 0x37, 8 }, { 0x64, 8 }, { 0x65, 8 },
    { 0x68, 8 }, { 0x67, 8 }, { 0xcc, 9 }, { 0xcd, 9 }, { 0xd2, 9 }, { 0xd3, 9 }, { 0xd4, 9 }, { 0xd5, 9 },
    { 0xd6, 9 }, { 0xd7, 9 }, { 0xd8, 9 }, { 0xd9, 9 }, { 0xda, 9 }, { 0xdb, 9 }, { 0x98, 9 }, { 0x99, 9 },
    { 0x9a, 9 }, { 0x18, 6 }, { 0x9b, 9 }, { 0x08, 11 }, { 0x0c, 11 }, { 0x0d, 11 }, { 0x12, 12 }, { 0x13, 12 },
    { 0x14, 12 }, { 0x15, 12 }, { 0x16, 12 }, { 0x17, 12 }, { 0x1c, 12 }, { 0x1d, 12 }, { 0x1e, 12 }, { 0x1f, 12 }
};
DATA(0x0068d430) unsigned char g_victorCcittBlackCodes[104][2] = {
    { 0x37, 10 }, { 0x02, 3 }, { 0x03, 2 }, { 0x02, 2 }, { 0x03, 3 }, { 0x03, 4 }, { 0x02, 4 }, { 0x03, 5 },
    { 0x05, 6 }, { 0x04, 6 }, { 0x04, 7 }, { 0x05, 7 }, { 0x07, 7 }, { 0x04, 8 }, { 0x07, 8 }, { 0x18, 9 },
    { 0x17, 10 }, { 0x18, 10 }, { 0x08, 10 }, { 0x67, 11 }, { 0x68, 11 }, { 0x6c, 11 }, { 0x37, 11 }, { 0x28, 11 },
    { 0x17, 11 }, { 0x18, 11 }, { 0xca, 12 }, { 0xcb, 12 }, { 0xcc, 12 }, { 0xcd, 12 }, { 0x68, 12 }, { 0x69, 12 },
    { 0x6a, 12 }, { 0x6b, 12 }, { 0xd2, 12 }, { 0xd3, 12 }, { 0xd4, 12 }, { 0xd5, 12 }, { 0xd6, 12 }, { 0xd7, 12 },
    { 0x6c, 12 }, { 0x6d, 12 }, { 0xda, 12 }, { 0xdb, 12 }, { 0x54, 12 }, { 0x55, 12 }, { 0x56, 12 }, { 0x57, 12 },
    { 0x64, 12 }, { 0x65, 12 }, { 0x52, 12 }, { 0x53, 12 }, { 0x24, 12 }, { 0x37, 12 }, { 0x38, 12 }, { 0x27, 12 },
    { 0x28, 12 }, { 0x58, 12 }, { 0x59, 12 }, { 0x2b, 12 }, { 0x2c, 12 }, { 0x5a, 12 }, { 0x66, 12 }, { 0x67, 12 },
    { 0x0f, 10 }, { 0xc8, 12 }, { 0xc9, 12 }, { 0x5b, 12 }, { 0x33, 12 }, { 0x34, 12 }, { 0x35, 12 }, { 0x6c, 13 },
    { 0x6d, 13 }, { 0x4a, 13 }, { 0x4b, 13 }, { 0x4c, 13 }, { 0x4d, 13 }, { 0x72, 13 }, { 0x73, 13 }, { 0x74, 13 },
    { 0x75, 13 }, { 0x76, 13 }, { 0x77, 13 }, { 0x52, 13 }, { 0x53, 13 }, { 0x54, 13 }, { 0x55, 13 }, { 0x5a, 13 },
    { 0x5b, 13 }, { 0x64, 13 }, { 0x65, 13 }, { 0x08, 11 }, { 0x0c, 11 }, { 0x0d, 11 }, { 0x12, 12 }, { 0x13, 12 },
    { 0x14, 12 }, { 0x15, 12 }, { 0x16, 12 }, { 0x17, 12 }, { 0x1c, 12 }, { 0x1d, 12 }, { 0x1e, 12 }, { 0x1f, 12 }
};
DATA(0x0068d500) unsigned char g_victorCcittModeCodes[9][2] = {
    { 0x03, 7 }, { 0x03, 6 }, { 0x03, 3 }, { 0x01, 1 }, { 0x02, 3 }, { 0x02, 6 }, { 0x02, 7 }, { 0x01, 4 },
    { 0x01, 3 }
};
// The TIFF 6.0 IFD image a writer fills: 19 entries ending with next-IFD 0,
// then the value area the entries' placeholders stand for (XResolution and
// YResolution rationals, three BitsPerSample, the 16-character DocumentName).
// Retail's object is 272 bytes (0x68d518..0x68d628): the value area follows
// the next-IFD offset without padding.
DATA(0x0068d518) VictorTiffIfdImage g_victorTiffIfdTemplate = {
    {
        19,
        {
            { 0xfe, 4, 0x1, 0x0 },
            { 0xff, 3, 0x1, 0x1 },
            { 0x100, 3, 0x1, 0xff },
            { 0x101, 3, 0x1, 0xff },
            { 0x102, 3, 0xff, 0xff },
            { 0x103, 3, 0x1, 0xff },
            { 0x106, 3, 0x1, 0xff },
            { 0x10d, 2, 0x10, 0xff },
            { 0x111, 4, 0xff, 0xff },
            { 0x115, 3, 0x1, 0xff },
            { 0x116, 4, 0x1, 0xff },
            { 0x117, 4, 0xff, 0xff },
            { 0x11a, 5, 0x1, 0xff },
            { 0x11b, 5, 0x1, 0xff },
            { 0x11c, 3, 0x1, 0x1 },
            { 0x128, 3, 0x1, 0xff },
            { 0x129, 3, 0x2, 0xff },
            { 0x13d, 3, 0x1, 0x1 },
            { 0x140, 3, 0xff, 0xff }
        },
        0
    },
    { 0xff, 1 },
    { 0xff, 1 },
    { 8, 8, 8 },
    "Victor"
};
// Ten dwords behind the IFD image (0x68d628), copied from retail. 300 by 300
// and 2 read as a resolution in dots per inch and 0x8005 as TIFF's PackBits
// compression code; the roles of the rest are unknown and nothing linked
// reads the record. The name is invented.
DATA(0x0068d628) unsigned long g_victorTiffWriteDefaults[10] = {
    300, 300, 2, 0, 1, 5, 0x8005, 2, 4, 0
};
// TIFF 6.0 little-endian file header: "II", 42, first IFD at offset 8. The
// format fixes the header at these eight bytes.
DATA(0x0068d650) unsigned char g_victorTiffHeader[] = { 'I', 'I', 42, 0, 8, 0, 0, 0 };
// Four lists map TIFF compression tags to Victor option numbers. Each list
// starts with uncompressed data and ends with {0xffff, 0}. Only the first
// accepts the CCITT bilevel methods. The surviving Windows code does not
// identify the preceding 32 bytes or the following 80 bytes.
enum VictorTiffCompression {
    victorTiffUncompressed = 1,
    victorTiffCcittRle = 2,
    victorTiffGroup4 = 4,
    victorTiffLzw = 5,
    victorTiffPackBits = 0x8005,
    victorTiffEndOfOptions = 0xffff
};

struct VictorTiffCompressionOption {
    VictorTiffCompression m_compression;
    int m_option;
};

struct VictorTiffCodecOptions {
    unsigned char m_beforeCompression[32];
    VictorTiffCompressionOption m_options[15];
    unsigned char m_afterCompression[80];
};

DATA(0x0068d658) VictorTiffCodecOptions g_victorTiffCodecOptions = {
    {
        1, 1, 1, 1, 2, 2, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0,
        1, 1, 0, 0, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0
    },
    {
        { victorTiffUncompressed, 1 },
        { victorTiffPackBits, 5 },
        { victorTiffCcittRle, 8 },
        { victorTiffGroup4, 9 },
        { victorTiffEndOfOptions, 0 },

        { victorTiffUncompressed, 2 },
        { victorTiffPackBits, 11 },
        { victorTiffEndOfOptions, 0 },

        { victorTiffUncompressed, 3 },
        { victorTiffLzw, 7 },
        { victorTiffPackBits, 6 },
        { victorTiffEndOfOptions, 0 },

        { victorTiffUncompressed, 4 },
        { victorTiffLzw, 10 },
        { victorTiffEndOfOptions, 0 }
    },
    {
        1, 2, 0, 0, 1, 1, 0, 1, 1, 0, 2, 1, 0, 0, 0, 0,
        1, 1, 1, 1, 2, 2, 2, 1, 1, 1, 2, 1, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0,
        1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    }
};

// The module's lock and its cleanup, entry 7 of g_victorModuleCleanups:
// the table pulls this member through it (docs/vc6/victor-library.md).
// Retail places the lock in this member's .bss. Only its cleanup survives.
DATA(0x006aad60) static VictorLock g_victorLock1;

VA(0x00604640, 0x1f)  // g_victorModuleCleanups[7]; external Victor library
VA_AT(h3maped, 0x004fce80, 0x1f)
VA_AT(h3ccmped, 0x00463be0, 0x1f)
void __cdecl victorDestroyLock1()
{
    if (g_victorLock1.m_initialized) {
        DeleteCriticalSection(&g_victorLock1.m_section);
        g_victorLock1.m_initialized = 0;
    }
}
