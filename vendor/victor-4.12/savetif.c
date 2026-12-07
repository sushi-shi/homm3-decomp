// Reconstructed Victor TIFF module (Catenary Systems): lock 5 of the
// library's cleanup table (docs/vc6/victor-library.md, "The cleanup table
// and the lock members"). Retail links its data and its lock cleanup only:
// nothing in the images reads or writes TIFF files, so /OPT:REF drops every
// other function below (VC5's /O2 implies /Gy), and with them the string
// literals only they name ("NEW", "sss"). The bodies are reconstructed from
// the 1997 Victor build `repfiles98.dll` (addresses below): the module
// (0x410c4c..0x413dd4), the table worker behind it that `usetable` calls
// (0x413fa4..0x414190), the LZW codecs (0x414304..0x414e7f) and the
// PackBits packer and unpacker (0x4062f8..0x406504). The DLL keeps the
// last three in objects of their own; retail's member count leaves no room
// for them outside a linked member, and the TIFF module is their caller.
// The module's state is .bss (not claimed). The original source and object
// names are unknown; internal names are ours.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

// The IFD image with its value area. Type and member names are invented.
#pragma pack(push, 2)
typedef struct VictorTiffIfdImage {
    VictorTiffIfd m_ifd;
    unsigned long m_xResolution[2];
    unsigned long m_yResolution[2];
    unsigned short m_bitsPerSample[3];
    char m_documentName[16];
} VictorTiffIfdImage;
#pragma pack(pop)
SIZE(VictorTiffIfdImage, 0x110);

// What tiffinfo reports: the file's byte order, the image's size, the
// fields that select a codec and the matching DIB depth. Type and member
// names are invented.
typedef struct VictorTiffData {
    unsigned long m_byteOrder;
    unsigned long m_width;
    unsigned long m_length;
    unsigned long m_bitsPerSample;
    unsigned long m_compression;
    unsigned long m_samplesPerPixel;
    unsigned long m_photometric;
    unsigned long m_planarConfiguration;
    int m_bitsPerPixel;
} VictorTiffData;

// TIFF .rdata: starts 8-byte aligned behind the JPEG member's tables; the two
// zero bytes after the type sizes are alignment and remain unclaimed.
// TIFF 5.0 field-type byte sizes for types 0..5 (none, BYTE, ASCII, SHORT,
// LONG, RATIONAL).
DATA(0x006440e8) const unsigned char g_victorTiffTypeSizes[6] = {
    0, 1, 1, 2, 4, 8
};
// PageNumber, Predictor and ColorMap tag rows; the IFD template below ends
// with the same three tags. The writer copies a row's first twelve bytes
// (one IFD entry) into the template.
DATA(0x006440f0) const VictorTiffTagDefault g_victorTiffTagDefaults[3] = {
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
// Ten dwords behind the IFD image (0x68d628), copied from retail. The
// writer's resolution (300 by 300 dots per inch, [0] to [2], which
// tiffsetxyresolution changes for one save) and, 8-byte aligned at [4] to
// [8], the TIFF compression tag of each savetif mode 0..4 (none, LZW,
// PackBits, CCITT RLE, Group 4). [3] and [9] are alignment: repfiles98
// keeps the same values without them (0x41eaa4, 0x41eab0). The name is
// invented.
DATA(0x0068d628) unsigned long g_victorTiffWriteDefaults[10] = {
    300, 300, 2, 0, 1, 5, 0x8005, 2, 4, 0
};
// TIFF 6.0 little-endian file header: "II", 42, first IFD at offset 8. The
// format fixes the header at these eight bytes.
DATA(0x0068d650) unsigned char g_victorTiffHeader[] = { 'I', 'I', 42, 0, 8, 0, 0, 0 };
// Four lists map TIFF compression tags to Victor codec numbers 1..11 (the
// reader adds 12, CCITT Group 3 without two-dimensional coding). Each list
// starts with uncompressed data and ends with {0xffff, 0}: the first is the
// bilevel list, the second serves 4- to 6-bit files (read only), the third
// 8-bit and the fourth 24-bit images.
typedef enum VictorTiffCompression {
    victorTiffUncompressed = 1,
    victorTiffCcittRle = 2,
    victorTiffGroup4 = 4,
    victorTiffLzw = 5,
    victorTiffPackBits = 0x8005,
    victorTiffEndOfOptions = 0xffff
} VictorTiffCompression;

typedef struct VictorTiffCompressionOption {
    VictorTiffCompression m_compression;
    unsigned char m_option;
} VictorTiffCompressionOption;

// Around the lists, per codec 1..12, the writer's and the reader's buffer
// rows (repfiles98 0x41eacc, 0x41ead8, 0x41eb5c and 0x41eb68, twelve bytes
// each; retail aligns each to 8) and the record tiffinfo starts from
// (0x41eb74). The last twelve bytes are zero in retail: four bytes of
// alignment and the two zero offsets that open the TGA member's footer
// record, which repfiles98 keeps (0x41e778) and retail's TGA member claims
// as its signature alone (docs/vc6/victor-library.md).
typedef struct VictorTiffCodecOptions {
    unsigned char m_writeSlackRows[16];
    unsigned char m_writeExtraRows[16];
    VictorTiffCompressionOption m_options[15];
    unsigned char m_readExtraRows[16];
    unsigned char m_readSlackRows[16];
    VictorTiffData m_defaultData;
    unsigned char m_tail[12];
} VictorTiffCodecOptions;

DATA(0x0068d658) VictorTiffCodecOptions g_victorTiffCodecOptions = {
    { 1, 1, 1, 1, 2, 2, 1, 1, 1, 0, 0, 0 },
    { 1, 1, 0, 0, 1, 1, 1, 1, 1, 0, 0, 0 },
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
    { 1, 2, 0, 0, 1, 1, 0, 1, 1, 0, 2, 1 },
    { 1, 1, 1, 1, 2, 2, 2, 1, 1, 1, 2, 1 },
    { 0, 0, 0, 1, 1, 1, 1, 1, 0 }
};

// The module's lock and its cleanup, entry 3 of g_victorModuleCleanups:
// the table pulls this member through it (docs/vc6/victor-library.md).
// Retail places the lock in this member's .bss, behind the uninitialized
// statics (an explicit zero, see VictorLock in victor.h).
DATA(0x006ab0c0) static VictorLock g_victorLock5 = { 0 };

// The open file's buffer: allocated block, file, read or write position,
// the position that triggers a refill or flush, the bytes held and the
// count of empty reads. Cleared as one block. Names are invented.
typedef struct VictorTiffBuffer {
    unsigned char* m_data;
    HFILE m_file;
    unsigned int m_position;
    unsigned int m_limit;
    int m_filled;
    int m_emptyReads;
} VictorTiffBuffer;

// The strips: their count, the next to read, the bytes left of the current
// one and the two tables (one block: byte counts, then count + 1 offsets).
typedef struct VictorTiffStrips {
    int m_count;
    int m_index;
    int m_left;
    unsigned long* m_offsets;
    unsigned long* m_byteCounts;
} VictorTiffStrips;

// The changing elements of the reference and current rows of a Group 4
// row coder; m_capacity is zero until the lists are allocated.
typedef struct VictorTiffChanges {
    int* m_reference;
    int m_referenceCount;
    int* m_current;
    int m_currentCount;
    int m_capacity;
} VictorTiffChanges;

// The CCITT decoding tables: a code's index by its first 13 (7 for the
// mode codes) bits.
typedef struct VictorTiffDecodeTables {
    unsigned char* m_white;
    unsigned char* m_black;
    unsigned char* m_mode;
} VictorTiffDecodeTables;

// The page chain's state for appending a page: the PageNumber entry's
// file offset and where the last IFD keeps its next-IFD offset (both read),
// and the new IFD offset and page count to write there when m_rewrite is 1.
typedef struct VictorTiffPageLink {
    long m_pageNumberEntry;
    long m_nextIfdPosition;
    long m_nextIfd;
    short m_pageCount;
    int m_rewrite;
} VictorTiffPageLink;

// The 8-byte file header.
typedef struct VictorTiffHeader {
    unsigned short m_byteOrder;
    unsigned short m_version;
    unsigned long m_firstIfd;
} VictorTiffHeader;

// The module's state, shared by one call at a time under the lock: the
// file's resolution, the columns and rows to transfer, the last exception,
// the CCITT bit accumulator, the buffer and strips, the codec and the
// fields of the IFD being read or written.
static unsigned long g_victorTiffXResolution;
static unsigned long g_victorTiffYResolution;
static unsigned long g_victorTiffResolutionUnit;
static unsigned int g_victorTiffColumns;
static unsigned int g_victorTiffRows;
static unsigned long g_victorTiffException;
static unsigned long g_victorTiffBits;
static int g_victorTiffBitCount;
static VictorTiffBuffer g_victorTiffBuffer;
static VictorTiffStrips g_victorTiffStrips;
static unsigned long g_victorTiffCompression;
static unsigned short g_victorTiffBitsPerSample;
static int g_victorTiffCodec;
static long g_victorTiffStripOffsetsOffset;
static long g_victorTiffStripByteCountsOffset;
static long g_victorTiffColormapOffset;
static unsigned long g_victorTiffColormapSize;
static unsigned long g_victorTiffRowsPerStrip;
// Name fits retail's .bss order; no native spelling. (The member's 25
// uninitialized statics are 130 bytes; retail has 136 ahead of the lock,
// which leaves no alignment gap in front of either block. Under
// g_victorTiffPage the strips' block stood four bytes off.)
static short g_victorTiffPageIndex;
static short g_victorTiffPageCount;
static unsigned long g_victorTiffFillOrder;
static unsigned long g_victorTiffT4Options;
static unsigned int g_victorTiffStripOffsetsType;
static unsigned int g_victorTiffStripByteCountsType;
static int g_victorTiffMotorola;
// The Predictor field, which the LZW decoder reads. The period DLLs keep
// it among the commons (repfiles98 and 4.11 0x41c018, 4.25 0x41f01c): a
// tentative definition of the C original (the 1993 DOS library's savetif.c
// has a communal TIFMark_), which /OPT:REF drops with its readers.
unsigned long g_victorTiffPredictor;

// Whether LZW may be used: repfiles98's unlockLZW (0x409fb0, the GIF
// module) sets it through victorUnlockLzw and the codecs refuse
// otherwise. repfiles98 initializes it (0x41ed54, behind the codecs' own
// copy of the T.4 tables): an explicit zero, which VC5 emits into .bss
// behind the lock (retail's four bytes between this member's lock and the
// TGA member).
static int g_victorLzwUnlocked = 0;

int __stdcall savetifpage(const char* filename, imgdes* image, int compression, int page);
int __stdcall loadtifpage(const char* filename, imgdes* image, int page);
int __stdcall loadtifpalettepage(const char* filename, RGBQUAD* palette, int page);
int __stdcall tiffinfo(const char* filename, VictorTiffData* data);
int __stdcall tiffinfopage(const char* filename, VictorTiffData* data, int page);
static int __stdcall victorTiffCopyFile(HFILE destination, HFILE source);
static int __stdcall victorTiffSetPageCount(long ifdOffset);
static void __stdcall victorTiffWriteIfd(imgdes* image, long ifdOffset);
static int __stdcall victorTiffWriteStrips(unsigned char* pixels, imgdes* image,
                                           unsigned int rowBytes);
static int victorTiffAllocateStrips(void);
static int __stdcall victorTiffScanPages(int* pageCount, int* pages, int maxPages,
                                         VictorTiffPageLink* link);
static int __stdcall victorTiffCodecIndex(int bits, int compression);
static void __stdcall victorTiffPutBits(unsigned int code, int length);
static void __stdcall victorTiffWriteG4Row(unsigned char* row, int width,
                                           VictorTiffChanges* changes);
static void __stdcall victorTiffWriteRleRow(unsigned char* row, int width);
static void __stdcall victorSwapRedBlue(unsigned char* pixels, int count);
static int __stdcall victorTiffAllocateChanges(VictorTiffChanges* changes);
static void __stdcall victorTiffConvertColormap(int toFile, unsigned short* map,
                                                RGBQUAD* palette);
static int __stdcall victorTiffRunLength(int color, int position, unsigned char* row,
                                         int width);
static void __stdcall victorTiffFindChanges(unsigned char* row, VictorTiffChanges* changes,
                                            int width);
static int __stdcall victorTiffReadStrips(unsigned char* pixels, imgdes* image,
                                          unsigned int rowBytes, VictorTiffData* data);
static int __stdcall victorTiffSelectCodec(imgdes* image, VictorTiffData* data);
static int victorTiffReadStripTables(void);
static int __stdcall victorTiffReadInfo(const char* filename, VictorTiffData* data, int page);
static void __stdcall victorInvertBytes(unsigned char* bytes, short count);
static void __stdcall victorTiffReadG4Row(unsigned char* row, VictorTiffChanges* changes,
                                          int width, VictorTiffDecodeTables* tables);
static void __stdcall victorTiffReadRleRow(unsigned char* row, int width,
                                           VictorTiffDecodeTables* tables, unsigned int y);
static int __stdcall victorTiffUnpackSamples(unsigned char* destination,
                                             unsigned char* source, unsigned int count,
                                             unsigned int bits, unsigned long mapped);
static void __stdcall victorTiffFillBuffer(unsigned int rowBytes);
static void __stdcall victorTiffBuildDecodeTable(unsigned char (*codes)[2],
                                                 unsigned char* table, int count, int bits);
static void __stdcall victorTiffReverseBits(unsigned char* bytes, int count);
static unsigned int __stdcall victorTiffFillBits(int count);
static void __stdcall victorTiffSkipEol(int position, VictorTiffChanges* changes);
static void __stdcall victorTiffReadValues(long offset, unsigned int type,
                                           unsigned long* values, int count);
static int __stdcall victorTiffReadIfd(VictorTiffData* data, long* next,
                                       VictorTiffPageLink* link);
static int victorTiffReadHeader(void);
static void __stdcall victorTiffEntryOffset(VictorTiffEntry* entry, long* offset,
                                            long position);
static int __stdcall victorTiffEntryValue(VictorTiffEntry* entry, unsigned long* value);
static void __stdcall victorSwapShorts(void* data, int bytes);
static void __stdcall victorSwapLongs(void* data, int bytes);
int __stdcall victorApplyTables(unsigned char* red, unsigned char* green, unsigned char* blue,
                                imgdes* source, imgdes* destination);
static int __stdcall victorApplyTablesToRows(unsigned char* red, unsigned char* green,
                                             unsigned char* blue, imgdes* source,
                                             imgdes* destination);
static void __stdcall victorApplyTablesToRow(unsigned int count, int bits, unsigned char* red,
                                             unsigned char* green, unsigned char* blue,
                                             unsigned char* source, unsigned char* destination);
static int __stdcall victorLzwDecode(unsigned char* work, HFILE file, unsigned int columns,
                                     unsigned int rows, int stripCount, unsigned char* pixels,
                                     imgdes* image, unsigned long* offsets,
                                     unsigned long* byteCounts, VictorTiffData* data);
static int __stdcall victorLzwEncode(unsigned char* work, HFILE file, unsigned int columns,
                                     unsigned int rows, int stripBytes, unsigned char* pixels,
                                     imgdes* image, unsigned long* offsets);
int __cdecl victorPackBits(unsigned char* destination, unsigned char* source, int count);
static void __stdcall victorCountRuns(unsigned char* source, unsigned char* runs, int count);
int __cdecl victorUnpackBits(unsigned char* destination, unsigned char* source, int count);

// Victor's set-bit-range helper (onebit.c, repfiles98 0x406198).
void __stdcall victorSetBits(int offset, unsigned char* row, int count, int limit);
// The palette-image operation wrapper (rgbtopal.c, 0x408028).
int __cdecl victorFilterPaletteImage(VictorImageOperation operation, imgdes* source,
                                     imgdes* destination, const char* arguments,
                                     int first, int second, int third);

// repfiles98 0x410c4c (exported): writes the image as a single-page file.
int __stdcall savetif(const char* filename, imgdes* image, int compression)
{
    return savetifpage(filename, image, compression, -1);
}

// repfiles98 0x410c64 (exported): writes the image area as a file in the
// mode's compression, or, for a page number of zero or more and an existing
// file, appends it as one more page: the file is copied to a temporary
// file (GetTempPathA, GetTempFileNameA), the page is written to the copy,
// the chain and page count are updated and the copy written back. Retail
// bug: when the file cannot be created it returns with the lock held.
int __stdcall savetifpage(const char* filename, imgdes* image, int compression, int page)
{
    OFSTRUCT file;
    OFSTRUCT tempFile;
    char tempName[MAX_PATH];
    char tempPath[MAX_PATH];
    VictorTiffPageLink link;
    int pageCount;
    long ifdOffset;
    unsigned int stripBytes;
    int rowBytes;
    int total;
    unsigned char* pixels;
    HFILE temp = 0;
    HFILE handle = 0;
    int status = victorValidateBitmap(image);
    int bytesPerPixel;
    if (status)
        return status;
    bytesPerPixel = image->bmh->biBitCount >> 3;
    if (compression < 0 || compression > 4)
        return -9;
    if (!g_victorLock5.m_initialized) {
        InitializeCriticalSection(&g_victorLock5.m_section);
        g_victorLock5.m_initialized = 1;
    }
    EnterCriticalSection(&g_victorLock5.m_section);
    g_victorTiffCompression = g_victorTiffWriteDefaults[4 + compression];
    g_victorTiffCodec = victorTiffCodecIndex(image->bmh->biBitCount, g_victorTiffCompression);
    if (g_victorTiffCodec == -9) {
        status = -9;
        goto unlock;
    }
    if (page >= 0) {
        handle = OpenFile(filename, &file, OF_READWRITE | OF_SHARE_EXCLUSIVE);
        if (handle > 0) {
            GetTempPathA(MAX_PATH, tempPath);
            GetTempFileNameA(tempPath, "NEW", 0, tempName);
            temp = OpenFile(tempName, &tempFile, OF_CREATE | OF_SHARE_EXCLUSIVE);
            if (temp < 0) {
                status = -10;
                goto close;
            }
            status = victorTiffCopyFile(temp, handle);
            if (status)
                goto close;
            g_victorTiffBuffer.m_file = temp;
            link.m_rewrite = 0;
            status = victorTiffScanPages(&pageCount, 0, 0, &link);
            if (status)
                goto close;
            g_victorTiffPageCount = (short)(pageCount + 1);
        }
    }
    if (handle <= 0) {
        handle = OpenFile(filename, &file, OF_CREATE | OF_SHARE_EXCLUSIVE);
        if (handle < 0)
            return -10;
        g_victorTiffBuffer.m_file = handle;
        g_victorTiffPageCount = page >= 0;
        _lwrite(handle, (LPCSTR)g_victorTiffHeader, 8);
    }
    g_victorTiffPageIndex = (short)page;
    ifdOffset = _llseek(g_victorTiffBuffer.m_file, 0, 1);
    g_victorTiffColumns = image->endx - image->stx + 1;
    g_victorTiffRows = image->endy - image->sty + 1;
    if (image->bmh->biBitCount == 1)
        rowBytes = (g_victorTiffColumns + 7) >> 3;
    else
        rowBytes = g_victorTiffColumns * bytesPerPixel;
    total = g_victorTiffRows * rowBytes;
    if (total <= 0x4000) {
        stripBytes = total;
        g_victorTiffRowsPerStrip = total / rowBytes;
        g_victorTiffStrips.m_count = 1;
    } else {
        g_victorTiffRowsPerStrip = 0x4000 / rowBytes;
        if ((int)g_victorTiffRowsPerStrip < 1)
            g_victorTiffRowsPerStrip = 1;
        stripBytes = g_victorTiffRowsPerStrip * rowBytes;
        g_victorTiffStrips.m_count = (total + (int)stripBytes - 1)
            / (int)stripBytes;
    }
    status = victorTiffAllocateStrips();
    if (status)
        goto close;
    g_victorTiffColormapSize = 0;
    if (image->palette && image->bmh->biBitCount == 8 && !(image->imgtype & 1))
        g_victorTiffColormapSize = image->colors * 3;
    _llseek(g_victorTiffBuffer.m_file,
            (g_victorTiffStrips.m_count * 2 + 0x44 + g_victorTiffColormapSize) * 4, 1);
    pixels = image->ibuff + ((image->bmh->biBitCount * image->stx) >> 3)
        + image->buffwidth * (image->bmh->biHeight - image->sty - 1);
    if (g_victorTiffCodec != 7 && g_victorTiffCodec != 10) {
        status = victorTiffWriteStrips(pixels, image, rowBytes);
    } else {
        unsigned char* work = (unsigned char*)(calloc(g_victorTiffColumns * bytesPerPixel + 0x15000, 1));
        if (!work) {
            status = -14;
        } else {
            status = victorLzwEncode(work, g_victorTiffBuffer.m_file, g_victorTiffColumns,
                                     g_victorTiffRows, stripBytes, pixels, image,
                                     g_victorTiffStrips.m_offsets);
            free(work);
        }
    }
    if (!status) {
        victorTiffWriteIfd(image, ifdOffset);
        g_victorTiffWriteDefaults[1] = 300;
        g_victorTiffWriteDefaults[0] = 300;
        g_victorTiffWriteDefaults[2] = 2;
    }
    free(g_victorTiffStrips.m_byteCounts);
    if (!status && ifdOffset != 8) {
        status = victorTiffSetPageCount(ifdOffset);
        if (!status)
            status = victorTiffCopyFile(handle, temp);
    }
close:
    if (temp > 0) {
        _lclose(temp);
        OpenFile(tempName, &tempFile, OF_DELETE);
    }
    _lclose(handle);
    if (status && ifdOffset == 8)
        OpenFile(filename, &file, OF_DELETE);
unlock:
    LeaveCriticalSection(&g_victorLock5.m_section);
    return status;
}

// repfiles98 0x4110a8: copies one file over another in 8 KB blocks.
static int __stdcall victorTiffCopyFile(HFILE destination, HFILE source)
{
    UINT count;
    int status = 0;
    unsigned char* buffer = (unsigned char*)(calloc(0x2000, 1));
    if (!buffer)
        return -14;
    _llseek(destination, 0, 0);
    _llseek(source, 0, 0);
    do {
        count = _lread(source, buffer, 0x2000);
        if (count && _lwrite(destination, (LPCSTR)buffer, count) != count)
            status = -3;
    } while (count == 0x2000 && !status);
    free(buffer);
    return status;
}

// repfiles98 0x411130: links the new IFD behind the file's last page and
// writes the new page count into every page's PageNumber.
static int __stdcall victorTiffSetPageCount(long ifdOffset)
{
    int pageCount;
    VictorTiffPageLink link;
    int* pages = (int*)(calloc(g_victorTiffPageCount, 4));
    int status;
    if (!pages)
        return -14;
    link.m_nextIfd = ifdOffset;
    link.m_pageCount = g_victorTiffPageCount;
    link.m_rewrite = 1;
    status = victorTiffScanPages(&pageCount, pages, g_victorTiffPageCount, &link);
    free(pages);
    return status;
}

// repfiles98 0x4111a4: writes the strip tables and colour map behind the
// IFD image, fills the template's fields for this image and writes it at
// the IFD's offset; the entry after the last one used holds the next-IFD
// offset, zero.
static void __stdcall victorTiffWriteIfd(imgdes* image, long ifdOffset)
{
    VictorTiffEntry* entries = g_victorTiffIfdTemplate.m_ifd.m_entries;
    unsigned int i;
    long position;
    unsigned long samples;
    unsigned long bits;
    long offsets;
    long byteCounts;
    int count;
    for (i = 0; i < (unsigned int)g_victorTiffStrips.m_count; ++i)
        g_victorTiffStrips.m_byteCounts[i]
            = g_victorTiffStrips.m_offsets[i + 1] - g_victorTiffStrips.m_offsets[i];
    position = ifdOffset + 0x110;
    _llseek(g_victorTiffBuffer.m_file, position, 0);
    entries[2].m_value = g_victorTiffColumns;
    entries[3].m_value = g_victorTiffRows;
    samples = 1;
    bits = image->bmh->biBitCount;
    if (image->bmh->biBitCount == 24) {
        samples = 3;
        bits = ifdOffset + 0xfa;
    }
    entries[4].m_count = samples;
    entries[4].m_value = bits;
    entries[5].m_value = g_victorTiffCompression;
    if (image->bmh->biBitCount == 24)
        entries[6].m_value = 2;
    else if (g_victorTiffCodec == 8 || g_victorTiffCodec == 9)
        entries[6].m_value = 0;
    else
        entries[6].m_value = g_victorTiffColormapSize ? 3 : 1;
    entries[7].m_value = ifdOffset + 0x100;
    entries[8].m_count = g_victorTiffStrips.m_count;
    entries[11].m_count = g_victorTiffStrips.m_count;
    if (g_victorTiffStrips.m_count == 1) {
        offsets = g_victorTiffStrips.m_offsets[0];
        byteCounts = g_victorTiffStrips.m_byteCounts[0];
    } else {
        unsigned int size;
        offsets = position;
        size = g_victorTiffStrips.m_count * 4;
        _lwrite(g_victorTiffBuffer.m_file,
                (LPCSTR)g_victorTiffStrips.m_offsets, size);
        position += size;
        byteCounts = position;
        _lwrite(g_victorTiffBuffer.m_file,
                (LPCSTR)g_victorTiffStrips.m_byteCounts, size);
        position += size;
    }
    entries[8].m_value = offsets;
    entries[11].m_value = byteCounts;
    entries[9].m_value = image->bmh->biBitCount == 24 ? 3 : 1;
    entries[10].m_value = g_victorTiffRowsPerStrip;
    entries[15].m_value = g_victorTiffWriteDefaults[2];
    entries[12].m_value = ifdOffset + 0xea;
    entries[13].m_value = ifdOffset + 0xf2;
    g_victorTiffIfdTemplate.m_xResolution[0] = g_victorTiffWriteDefaults[0];
    g_victorTiffIfdTemplate.m_yResolution[0] = g_victorTiffWriteDefaults[1];
    count = 16;
    if (g_victorTiffPageCount > 0) {
        memcpy(&entries[16], &g_victorTiffTagDefaults[0], sizeof(VictorTiffEntry));
        entries[16].m_value = ((long)g_victorTiffPageIndex << 16)
            | (long)g_victorTiffPageCount;
        count = 17;
    }
    if (g_victorTiffCompression == victorTiffLzw)
        memcpy(&entries[count++], &g_victorTiffTagDefaults[1], sizeof(VictorTiffEntry));
    if (image->bmh->biBitCount == 8 && g_victorTiffColormapSize) {
        unsigned int size;
        unsigned short* map;
        memcpy(&entries[count], &g_victorTiffTagDefaults[2], sizeof(VictorTiffEntry));
        entries[count].m_count = g_victorTiffColormapSize;
        entries[count].m_value = position;
        size = g_victorTiffColormapSize * 2;
        map = (unsigned short*)(malloc(size));
        if (map) {
            victorTiffConvertColormap(1, map, image->palette);
            _lwrite(g_victorTiffBuffer.m_file, (LPCSTR)map, size);
            free(map);
        }
        ++count;
    }
    *(unsigned long*)(&entries[count]) = 0;
    g_victorTiffIfdTemplate.m_ifd.m_count = (unsigned short)count;
    _llseek(g_victorTiffBuffer.m_file, ifdOffset, 0);
    _lwrite(g_victorTiffBuffer.m_file, (LPCSTR)(&g_victorTiffIfdTemplate),
            0x110);
}

// repfiles98 0x411474: codes the rows into strips through a 96 KB buffer
// and records each strip's offset. The CCITT bit writer raises the
// exceptions its write errors cause and the Group 4 coder those of an
// overlong row; both end the save.
static int __stdcall victorTiffWriteStrips(unsigned char* pixels, imgdes* image,
                                           unsigned int rowBytes)
{
    VictorTiffChanges changes;
    unsigned char* row;
    unsigned int y;
    int startStrip;
    int length;
    int status = 0;
    __try {
        g_victorTiffException = 0;
        g_victorTiffBuffer.m_position = 0;
        g_victorTiffStrips.m_index = 0;
        changes.m_capacity = 0;
        g_victorTiffBuffer.m_limit = 0x18000
            - g_victorTiffCodecOptions.m_writeSlackRows[g_victorTiffCodec - 1] * rowBytes;
        g_victorTiffBuffer.m_data = (unsigned char*)(calloc(
            g_victorTiffCodecOptions.m_writeExtraRows[g_victorTiffCodec - 1] * (rowBytes + 4)
                + 0x18000,
            1));
        if (!g_victorTiffBuffer.m_data)
            return -14;
        length = rowBytes;
        if (g_victorTiffCodec == 8 || g_victorTiffCodec == 9) {
            length = 0;
            if (g_victorTiffCodec == 9) {
                status = victorTiffAllocateChanges(&changes);
                if (status == -14)
                    __leave;
            }
        }
        row = g_victorTiffBuffer.m_data + 0x18000;
        for (y = 0; y < g_victorTiffRows; ++y) {
            unsigned char* out;
            startStrip = y % g_victorTiffRowsPerStrip == 0;
            if (startStrip == 1 || g_victorTiffBuffer.m_position >= g_victorTiffBuffer.m_limit) {
                if (startStrip == 1 && g_victorTiffCodec == 9) {
                    if (g_victorTiffStrips.m_index) {
                        victorTiffPutBits(0x1001, 24);
                        victorTiffPutBits(0, 7);
                    }
                    g_victorTiffBits = 0;
                    g_victorTiffBitCount = 0;
                    changes.m_reference[0] = g_victorTiffColumns;
                    changes.m_referenceCount = 1;
                }
                if (_lwrite(g_victorTiffBuffer.m_file,
                            (LPCSTR)g_victorTiffBuffer.m_data,
                            g_victorTiffBuffer.m_position)
                    != g_victorTiffBuffer.m_position) {
                    status = -3;
                    __leave;
                }
                if (startStrip == 1)
                    g_victorTiffStrips.m_offsets[g_victorTiffStrips.m_index++]
                        = _llseek(g_victorTiffBuffer.m_file, 0, 1);
                g_victorTiffBuffer.m_position = 0;
            }
            out = g_victorTiffBuffer.m_data + g_victorTiffBuffer.m_position;
            if (g_victorTiffCodec == 3) {
                memcpy(out, pixels, rowBytes);
            } else if (g_victorTiffCodec == 4) {
                memcpy(out, pixels, rowBytes);
                victorSwapRedBlue(out, g_victorTiffColumns);
            } else if (g_victorTiffCodec == 6) {
                memcpy(row, pixels, rowBytes);
                length = victorPackBits(out, row, rowBytes);
            } else {
                victorExtractBits(row, pixels, image->stx, g_victorTiffColumns);
                if (g_victorTiffCodec == 5)
                    length = victorPackBits(out, row, rowBytes);
                else if (g_victorTiffCodec == 8)
                    victorTiffWriteRleRow(row, g_victorTiffColumns);
                else if (g_victorTiffCodec == 9)
                    victorTiffWriteG4Row(row, g_victorTiffColumns, &changes);
                else
                    memcpy(out, row, rowBytes);
            }
            pixels -= image->buffwidth;
            g_victorTiffBuffer.m_position += length;
        }
        if (g_victorTiffCodec == 9) {
            victorTiffPutBits(0x1001, 24);
            victorTiffPutBits(0, 7);
        }
        if (g_victorTiffBuffer.m_position) {
            if (_lwrite(g_victorTiffBuffer.m_file,
                        (LPCSTR)g_victorTiffBuffer.m_data,
                        g_victorTiffBuffer.m_position)
                != g_victorTiffBuffer.m_position)
                status = -3;
            else
                g_victorTiffStrips.m_offsets[g_victorTiffStrips.m_index]
                    = _llseek(g_victorTiffBuffer.m_file, 0, 1);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_victorTiffException = GetExceptionCode();
        status = -3;
        if (g_victorTiffException == 0xe0000063)
            status = -44;
    }
    if (changes.m_capacity)
        free(changes.m_reference);
    free(g_victorTiffBuffer.m_data);
    return status;
}

// repfiles98 0x4118bc: one block for the strips' byte counts and, behind
// them, their offsets and the end of the last strip.
static int victorTiffAllocateStrips(void)
{
    int status = -14;
    g_victorTiffStrips.m_byteCounts = (unsigned long*)(calloc(g_victorTiffStrips.m_count * 8 + 4, 1));
    if (g_victorTiffStrips.m_byteCounts) {
        g_victorTiffStrips.m_offsets
            = g_victorTiffStrips.m_byteCounts + g_victorTiffStrips.m_count;
        status = 0;
    }
    return status;
}

// repfiles98 0x4118fc: walks the open file's IFD chain from the header,
// listing each page's number until `maxPages` and, when the link asks for
// it, rewriting each PageNumber's count and linking the new IFD behind the
// last page; returns the page count. The file position is kept.
static int __stdcall victorTiffScanPages(int* pageCount, int* pages, int maxPages,
                                         VictorTiffPageLink* link)
{
    VictorTiffData data;
    long next;
    long here;
    int listed = 0;
    long saved = _llseek(g_victorTiffBuffer.m_file, 0, 1);
    int status;
    _llseek(g_victorTiffBuffer.m_file, 0, 0);
    g_victorTiffPageIndex = 0;
    g_victorTiffPageCount = -1;
    status = victorTiffReadHeader();
    if (!status) {
        for (;;) {
            status = victorTiffReadIfd(&data, &next, link);
            if (link->m_rewrite == 1) {
                here = _llseek(g_victorTiffBuffer.m_file, 0, 1);
                if (link->m_pageNumberEntry) {
                    _llseek(g_victorTiffBuffer.m_file, link->m_pageNumberEntry + 8, 0);
                    _lwrite(g_victorTiffBuffer.m_file,
                            (LPCSTR)(&link->m_pageCount), 2);
                }
                if (!next) {
                    _llseek(g_victorTiffBuffer.m_file, link->m_nextIfdPosition, 0);
                    _lwrite(g_victorTiffBuffer.m_file,
                            (LPCSTR)(&link->m_nextIfd), 4);
                }
                _llseek(g_victorTiffBuffer.m_file, here, 0);
            }
            if (g_victorTiffPageCount == -1)
                ++g_victorTiffPageIndex;
            if (!pages || listed >= maxPages || status)
                break;
            *pages++ = g_victorTiffPageIndex;
            ++listed;
            if (!next)
                break;
            if (_llseek(g_victorTiffBuffer.m_file, next, 0) != next) {
                status = -6;
                break;
            }
        }
    }
    if (g_victorTiffPageCount == -1)
        g_victorTiffPageCount = g_victorTiffPageIndex;
    *pageCount = g_victorTiffPageCount;
    _llseek(g_victorTiffBuffer.m_file, saved, 0);
    return status;
}

// repfiles98 0x411a70: the writer's codec for an image depth and a
// compression tag; -9 when the depth's list lacks the tag.
static int __stdcall victorTiffCodecIndex(int bits, int compression)
{
    VictorTiffCompressionOption* option;
    if (bits == 8)
        option = &g_victorTiffCodecOptions.m_options[8];
    else if (bits == 24)
        option = &g_victorTiffCodecOptions.m_options[12];
    else
        option = &g_victorTiffCodecOptions.m_options[0];
    for (; option->m_compression != victorTiffEndOfOptions; ++option) {
        if (option->m_compression == compression)
            return option->m_option;
    }
    return -9;
}

// repfiles98 0x411abc: appends the code's low `length` bits to the CCITT
// bit stream, flushing whole bytes into the buffer and the buffer to the
// file; a failed write raises 0x27.
static void __stdcall victorTiffPutBits(unsigned int code, int length)
{
    unsigned long bits;
    int count;
    if (!length)
        return;
    bits = ((1 << length) - 1) & code;
    count = g_victorTiffBitCount + length;
    bits = (bits << (32 - count)) | g_victorTiffBits;
    if (count >= 8) {
        int bytes = count >> 3;
        count -= bytes * 8;
        do {
            if (g_victorTiffBuffer.m_position >= 0x17ff0) {
                if (_lwrite(g_victorTiffBuffer.m_file,
                            (LPCSTR)g_victorTiffBuffer.m_data,
                            g_victorTiffBuffer.m_position)
                    != g_victorTiffBuffer.m_position)
                    RaiseException(0x27, 0, 0, 0);
                g_victorTiffBuffer.m_position = 0;
            }
            g_victorTiffBuffer.m_data[g_victorTiffBuffer.m_position++]
                = (unsigned char)(bits >> 24);
            bits <<= 8;
        } while (--bytes);
    }
    g_victorTiffBits = bits;
    g_victorTiffBitCount = count;
}

// The T.4 code words of one run: extended make-up codes of 2560, a
// make-up code, then the terminating code. The two row coders expand it.
static void victorTiffPutRun(unsigned char (*codes)[2], int run)
{
    int done = 0;
    do {
        unsigned char* code;
        if (run >= 2560) {
            code = codes[103];
            run -= 2560;
        } else if (run >= 64) {
            int makeUp = (run - 64) / 64;
            code = codes[64 + makeUp];
            run += (-1 - makeUp) * 64;
        } else {
            code = codes[run];
            done = 1;
        }
        victorTiffPutBits(code[0], code[1]);
    } while (!done);
}

// repfiles98 0x411b74: codes one row in T.6 (Group 4) two-dimensional
// modes against the previous row's changing elements, then makes this
// row's the reference.
static void __stdcall victorTiffWriteG4Row(unsigned char* row, int width,
                                           VictorTiffChanges* changes)
{
    int referenceWhite;
    int currentWhite;
    int referenceBlack;
    int currentBlack;
    int color;
    int a0;
    victorTiffFindChanges(row, changes, width);
    referenceWhite = 0;
    currentWhite = 0;
    referenceBlack = 1;
    currentBlack = 1;
    color = 1;
    a0 = -1;
    while (a0 < width) {
        int a2 = g_victorTiffColumns;
        int a1 = a2;
        int b2 = a2;
        int b1 = a2;
        int reference;
        int current;
        if (color == 1) {
            reference = referenceWhite;
            current = currentWhite;
        } else {
            reference = referenceBlack;
            current = currentBlack;
        }
        for (; reference < changes->m_referenceCount; reference += 2) {
            if (changes->m_reference[reference] > a0) {
                b1 = changes->m_reference[reference];
                if (reference + 1 < changes->m_referenceCount)
                    b2 = changes->m_reference[reference + 1];
                break;
            }
        }
        for (; current < changes->m_currentCount; current += 2) {
            if (changes->m_current[current] > a0) {
                a1 = changes->m_current[current];
                if (current + 1 < changes->m_currentCount)
                    a2 = changes->m_current[current + 1];
                break;
            }
        }
        if (color == 1) {
            referenceWhite = reference;
            currentWhite = current;
        } else {
            referenceBlack = reference;
            currentBlack = current;
        }
        if (b2 < a1) {
            victorTiffPutBits(g_victorCcittModeCodes[7][0], g_victorCcittModeCodes[7][1]);
            a0 = b2;
        } else {
            int offset = b1 - a1;
            if (offset >= -3 && offset <= 3) {
                victorTiffPutBits(g_victorCcittModeCodes[offset + 3][0],
                                  g_victorCcittModeCodes[offset + 3][1]);
                a0 = a1;
                color ^= 1;
            } else {
                int runs = 2;
                int run;
                int next;
                victorTiffPutBits(g_victorCcittModeCodes[8][0], g_victorCcittModeCodes[8][1]);
                run = a1 - a0;
                if (a0 == -1)
                    --run;
                next = a2 - a1;
                do {
                    victorTiffPutRun(color == 1 ? g_victorCcittWhiteCodes
                                                : g_victorCcittBlackCodes,
                                     run);
                    color ^= 1;
                    run = next;
                } while (--runs > 0);
                a0 = a2;
            }
        }
    }
    memcpy(changes->m_reference, changes->m_current, changes->m_currentCount * 4);
    changes->m_referenceCount = changes->m_currentCount;
}

// repfiles98 0x411dc4: codes one row in T.4 one-dimensional runs
// (alternating from white) and pads the stream to a byte.
static void __stdcall victorTiffWriteRleRow(unsigned char* row, int width)
{
    int position = 0;
    int color;
    g_victorTiffBits = 0;
    g_victorTiffBitCount = 0;
    color = 1;
    while (position < width) {
        int run = victorTiffRunLength(color, position, row, width);
        position += run;
        victorTiffPutRun(color == 1 ? g_victorCcittWhiteCodes : g_victorCcittBlackCodes, run);
        color ^= 1;
    }
    victorTiffPutBits(0, 7);
}

// repfiles98 0x411ea0 (assembly): exchanges the first and third byte of
// each pixel (BGR and RGB).
static void __stdcall victorSwapRedBlue(unsigned char* pixels, int count)
{
    while (count--) {
        unsigned char first = pixels[0];
        pixels[0] = pixels[2];
        pixels[2] = first;
        pixels += 3;
    }
}

// repfiles98 0x411ebc: the two changing-element lists of a Group 4 coder,
// one row wide (at most 8192), the reference row all white.
static int __stdcall victorTiffAllocateChanges(VictorTiffChanges* changes)
{
    changes->m_capacity = g_victorTiffColumns + 1;
    if (changes->m_capacity > 0x2000)
        changes->m_capacity = 0x2000;
    changes->m_reference = (int*)(malloc(changes->m_capacity * 8));
    if (!changes->m_reference)
        return -14;
    changes->m_current = changes->m_reference + changes->m_capacity;
    changes->m_reference[0] = g_victorTiffColumns;
    changes->m_referenceCount = 1;
    return 0;
}

// repfiles98 0x411f18: converts between the palette and a TIFF ColorMap
// (all reds, all greens, all blues, 16 bits each). Read back, a value's
// high byte is the colour: the low byte of an unswapped big-endian value.
static void __stdcall victorTiffConvertColormap(int toFile, unsigned short* map,
                                                RGBQUAD* palette)
{
    int colors = (int)g_victorTiffColormapSize / 3;
    int i;
    unsigned char shift;
    if (toFile == 1) {
        for (i = 0; i < colors; ++i)
            *map++ = (unsigned short)(palette[i].rgbRed << 8);
        for (i = 0; i < colors; ++i)
            *map++ = (unsigned short)(palette[i].rgbGreen << 8);
        for (i = 0; i < colors; ++i)
            *map++ = (unsigned short)(palette[i].rgbBlue << 8);
        return;
    }
    memset(palette, 0, colors * sizeof(RGBQUAD));
    shift = g_victorTiffMotorola < 1 ? 8 : 0;
    for (i = 0; i < colors; ++i)
        palette[i].rgbRed = (unsigned char)(*map++ >> shift);
    for (i = 0; i < colors; ++i)
        palette[i].rgbGreen = (unsigned char)(*map++ >> shift);
    for (i = 0; i < colors; ++i)
        palette[i].rgbBlue = (unsigned char)(*map++ >> shift);
}

// repfiles98 0x41203c (assembly): the length of the run of `color` bits
// (1 white) from `position` in a row of `width` bits: the bits of the
// first byte, whole bytes, then the bits of the last.
static int __stdcall victorTiffRunLength(int color, int position, unsigned char* row,
                                         int width)
{
    int run = 0;
    int left = width - position;
    unsigned char* bytes = row + ((unsigned int)position >> 3);
    int bits = 8 - (position & 7);
    if (left < bits)
        bits = left;
    if (bits < 8) {
        unsigned char mask = (unsigned char)(0x80 >> (position & 7));
        if (!(unsigned char)color) {
            while (--bits >= 0 && !(*bytes & mask)) {
                ++run;
                mask >>= 1;
            }
        } else {
            while (--bits >= 0 && (*bytes & mask)) {
                ++run;
                mask >>= 1;
            }
        }
        left -= run;
        ++bytes;
    }
    if (bits == -1 || bits == 8) {
        int count = (unsigned int)left >> 3;
        unsigned char fill = (unsigned char)color ? 0xff : 0;
        while (--count >= 0 && *bytes == fill) {
            run += 8;
            left -= 8;
            ++bytes;
        }
        if (left) {
            unsigned char mask = 0x80;
            if (!(unsigned char)color) {
                while (--left >= 0 && !(*bytes & mask)) {
                    ++run;
                    mask >>= 1;
                }
            } else {
                while (--left >= 0 && (*bytes & mask)) {
                    ++run;
                    mask >>= 1;
                }
            }
        }
    }
    return run;
}

// repfiles98 0x412108: lists the row's changing elements, the positions
// where each run ends, from white; an overlong list raises 0xe0000063.
static void __stdcall victorTiffFindChanges(unsigned char* row, VictorTiffChanges* changes,
                                            int width)
{
    int position = 0;
    int color = 1;
    changes->m_currentCount = 0;
    while (position < width) {
        position += victorTiffRunLength(color, position, row, width);
        if (changes->m_currentCount >= changes->m_capacity)
            RaiseException(0xe0000063, 0, 0, 0);
        changes->m_current[changes->m_currentCount++] = position;
        color ^= 1;
    }
}

// repfiles98 0x412164 (exported): reads the first page.
int __stdcall loadtif(const char* filename, imgdes* image)
{
    return loadtifpage(filename, image, -1);
}

// repfiles98 0x412178 (exported): reads a page (-1 the first) into the
// image area, and its colour map, if any, into the image's palette.
int __stdcall loadtifpage(const char* filename, imgdes* image, int page)
{
    VictorTiffData data;
    OFSTRUCT file;
    int status = victorValidateBitmap(image);
    if (status)
        return status;
    if (!g_victorLock5.m_initialized) {
        InitializeCriticalSection(&g_victorLock5.m_section);
        g_victorLock5.m_initialized = 1;
    }
    EnterCriticalSection(&g_victorLock5.m_section);
    memset(&g_victorTiffBuffer, 0, sizeof(g_victorTiffBuffer));
    memset(&g_victorTiffStrips, 0, sizeof(g_victorTiffStrips));
    status = victorTiffReadInfo(filename, &data, page);
    if (!status) {
        g_victorTiffBuffer.m_file = OpenFile(filename, &file, OF_SHARE_DENY_WRITE);
        if (g_victorTiffBuffer.m_file < 0) {
            status = -4;
        } else {
            unsigned char* pixels;
            g_victorTiffRows = image->endy - image->sty + 1;
            if (g_victorTiffRows > data.m_length)
                g_victorTiffRows = data.m_length;
            g_victorTiffColumns = image->endx - image->stx + 1;
            if (g_victorTiffColumns > data.m_width)
                g_victorTiffColumns = data.m_width;
            pixels = image->ibuff
                + ((image->bmh->biBitCount * image->stx) >> 3)
                + image->buffwidth * (image->bmh->biHeight - image->sty - 1);
            status = victorTiffReadStripTables();
            if (!status) {
                status = victorTiffSelectCodec(image, &data);
                if (!status) {
                    unsigned int rowBytes
                        = (data.m_samplesPerPixel * data.m_width * data.m_bitsPerSample + 7) >> 3;
                    if (g_victorTiffCodec != 7 && g_victorTiffCodec != 10) {
                        status = victorTiffReadStrips(pixels, image, rowBytes, &data);
                    } else {
                        unsigned char* work = (unsigned char*)(malloc((image->bmh->biBitCount >> 3) * data.m_width + 0x23000));
                        status = -14;
                        if (work) {
                            status = victorLzwDecode(work, g_victorTiffBuffer.m_file,
                                                     g_victorTiffColumns, g_victorTiffRows,
                                                     g_victorTiffStrips.m_count, pixels, image,
                                                     g_victorTiffStrips.m_offsets,
                                                     g_victorTiffStrips.m_byteCounts, &data);
                            free(work);
                        }
                    }
                }
                free(g_victorTiffStrips.m_byteCounts);
            }
            _lclose(g_victorTiffBuffer.m_file);
        }
    }
    LeaveCriticalSection(&g_victorLock5.m_section);
    if (!status || status == -62) {
        if (image->palette)
            image->colors = loadtifpalettepage(filename, image->palette, page);
        else
            image->colors = 0;
        image->imgtype &= ~1;
        if (!image->colors)
            victorInitializeGrayscalePalette(image);
        if (image->hBitmap)
            victorUploadPalette(image);
    }
    return status;
}

// repfiles98 0x4123c0 (exported): the colour map of a page with one
// palette sample per pixel, at most 256 entries; returns their count.
int __stdcall loadtifpalettepage(const char* filename, RGBQUAD* palette, int page)
{
    VictorTiffData data;
    OFSTRUCT file;
    int count;
    if (!g_victorLock5.m_initialized) {
        InitializeCriticalSection(&g_victorLock5.m_section);
        g_victorLock5.m_initialized = 1;
    }
    EnterCriticalSection(&g_victorLock5.m_section);
    count = victorTiffReadInfo(filename, &data, page);
    if (!count) {
        int mapped = data.m_photometric == 3 && data.m_samplesPerPixel == 1
            && (int)g_victorTiffColormapSize > 0
            && (int)g_victorTiffColormapSize <= 0x300 ? 1 : 0;
        if (!mapped) {
            count = 0;
        } else {
            g_victorTiffBuffer.m_file = OpenFile(filename, &file, OF_SHARE_DENY_WRITE);
            if (g_victorTiffBuffer.m_file < 0) {
                count = -4;
            } else {
                unsigned short* map;
                _llseek(g_victorTiffBuffer.m_file, g_victorTiffColormapOffset, 0);
                map = (unsigned short*)(malloc(g_victorTiffColormapSize * 2));
                if (map) {
                    _lread(g_victorTiffBuffer.m_file, map, g_victorTiffColormapSize * 2);
                    victorTiffConvertColormap(0, map, palette);
                    free(map);
                }
                _lclose(g_victorTiffBuffer.m_file);
                count = (int)g_victorTiffColormapSize / 3;
            }
        }
    }
    LeaveCriticalSection(&g_victorLock5.m_section);
    return count;
}

// repfiles98 0x4124ec: decodes the strips row by row through a 96 KB
// buffer into the image: bilevel rows (raw, PackBits, CCITT) through the
// bit insertion, inverted when the file's photometric interpretation
// differs from the codec's, the others copied. Read errors and overlong
// Group 4 rows raise exceptions that end the load.
static int __stdcall victorTiffReadStrips(unsigned char* pixels, imgdes* image,
                                          unsigned int rowBytes, VictorTiffData* data)
{
    VictorTiffChanges changes;
    VictorTiffDecodeTables tables;
    unsigned char* row;
    unsigned char* samples;
    unsigned int length;
    unsigned int pixelBytes;
    unsigned int y;
    int status = 0;
    unsigned int photometric = 1;
    __try {
        unsigned int size;
        g_victorTiffException = 0;
        g_victorTiffBitCount = 0;
        changes.m_capacity = 0;
        pixelBytes = (image->bmh->biBitCount >> 3) * g_victorTiffColumns;
        size = g_victorTiffCodecOptions.m_readExtraRows[g_victorTiffCodec - 1] * (rowBytes + 4)
            + 0x18000;
        if (g_victorTiffCodec == 8 || g_victorTiffCodec == 9 || g_victorTiffCodec == 12)
            size += 0x4080;
        g_victorTiffBuffer.m_data = (unsigned char*)(calloc(size, 1));
        if (!g_victorTiffBuffer.m_data)
            return -14;
        row = g_victorTiffBuffer.m_data + 0x18000;
        samples = g_victorTiffBuffer.m_data + (rowBytes + 4) + 0x18000;
        length = rowBytes;
        if (g_victorTiffCodec == 8 || g_victorTiffCodec == 9 || g_victorTiffCodec == 12) {
            length = 0;
            photometric = 0;
            tables.m_white = samples;
            tables.m_black = g_victorTiffBuffer.m_data + (rowBytes + 4) + 0x1a000;
            victorTiffBuildDecodeTable(g_victorCcittWhiteCodes, tables.m_white, 104, 13);
            victorTiffBuildDecodeTable(g_victorCcittBlackCodes, tables.m_black, 104, 13);
            if (g_victorTiffCodec == 9) {
                tables.m_mode = g_victorTiffBuffer.m_data + (rowBytes + 4) + 0x1c000;
                victorTiffBuildDecodeTable(g_victorCcittModeCodes, tables.m_mode, 9, 7);
                status = victorTiffAllocateChanges(&changes);
                if (status == -14)
                    __leave;
            }
        }
        for (y = 0; y < g_victorTiffRows; ++y) {
            unsigned char* in;
            if (g_victorTiffBuffer.m_position >= g_victorTiffBuffer.m_limit)
                victorTiffFillBuffer(rowBytes);
            in = g_victorTiffBuffer.m_data + g_victorTiffBuffer.m_position;
            switch (g_victorTiffCodec) {
            case 1:
                memcpy(row, in, rowBytes);
                break;
            case 2:
                length = victorTiffUnpackSamples(row, in, rowBytes, g_victorTiffBitsPerSample,
                                                 g_victorTiffColormapSize);
                memcpy(pixels, row, pixelBytes);
                goto next;
            case 3:
                memcpy(pixels, in, pixelBytes);
                goto next;
            case 4:
                victorSwapRedBlue(in, g_victorTiffColumns);
                memcpy(pixels, in, pixelBytes);
                goto next;
            case 5:
                length = victorUnpackBits(row, in, rowBytes);
                break;
            case 6:
            case 11:
                length = victorUnpackBits(row, in, rowBytes);
                if (g_victorTiffCodec == 11) {
                    memcpy(samples, row, rowBytes);
                    victorTiffUnpackSamples(row, samples, rowBytes, g_victorTiffBitsPerSample,
                                            g_victorTiffColormapSize);
                }
                memcpy(pixels, row, pixelBytes);
                goto next;
            case 8:
            case 12:
                victorTiffReadRleRow(row, data->m_width, &tables, y);
                break;
            case 9:
                victorTiffReadG4Row(row, &changes, data->m_width, &tables);
                break;
            default:
                goto next;
            }
            if (data->m_photometric != photometric)
                victorInvertBytes(row, (short)rowBytes);
            victorInsertBits(pixels, row, image->stx, g_victorTiffColumns);
        next:
            g_victorTiffBuffer.m_position += length;
            pixels -= image->buffwidth;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        status = -6;
        if (GetExceptionCode() == 0xe0000063)
            status = -44;
    }
    if (changes.m_capacity)
        free(changes.m_reference);
    free(g_victorTiffBuffer.m_data);
    return status;
}

// repfiles98 0x412914: the reader's codec for the page: by its depth and
// compression tag, Group 3 when the T4Options select one-dimensional
// coding, LZW only with no or horizontal prediction and RGB only as
// contiguous three-sample pixels. Returns 0, the codec's error, or -26 for
// a palette image that cannot take the file's depth.
static int __stdcall victorTiffSelectCodec(imgdes* image, VictorTiffData* data)
{
    VictorTiffCompressionOption* option = 0;
    g_victorTiffCodec = -6;
    if (g_victorTiffStripOffsetsOffset) {
        if (g_victorTiffBitsPerSample == 8)
            option = &g_victorTiffCodecOptions.m_options[8];
        else if (g_victorTiffBitsPerSample == 24)
            option = &g_victorTiffCodecOptions.m_options[12];
        else if (g_victorTiffBitsPerSample == 1)
            option = &g_victorTiffCodecOptions.m_options[0];
        else if (g_victorTiffBitsPerSample >= 4 && g_victorTiffBitsPerSample <= 6)
            option = &g_victorTiffCodecOptions.m_options[5];
    }
    if (option) {
        g_victorTiffCodec = -9;
        for (; option->m_compression != victorTiffEndOfOptions; ++option) {
            if (option->m_compression == (int)data->m_compression) {
                g_victorTiffCodec = option->m_option;
                break;
            }
        }
    }
    if (data->m_compression == 3 && !(g_victorTiffT4Options & 2))
        g_victorTiffCodec = 12;
    if ((g_victorTiffCodec == 7 || g_victorTiffCodec == 10)
        && g_victorTiffPredictor != 1 && g_victorTiffPredictor != 2)
        g_victorTiffCodec = -9;
    if ((g_victorTiffCodec == 4 || g_victorTiffCodec == 10)
        && (data->m_samplesPerPixel != 3 || data->m_photometric != 2
            || data->m_planarConfiguration != 1))
        g_victorTiffCodec = -9;
    if (g_victorTiffCodec >= 1 && g_victorTiffCodec <= 12) {
        unsigned short bits = image->bmh->biBitCount;
        if (g_victorTiffBitsPerSample != bits && bits == 8
            && (g_victorTiffBitsPerSample < 4 || g_victorTiffBitsPerSample > 6))
            return -26;
        return 0;
    }
    return g_victorTiffCodec;
}

// repfiles98 0x412a84: reads the strip tables; with one strip, without byte
// counts or with a first count past the end of the file the counts are the
// distances between the offsets and to the end.
static int victorTiffReadStripTables(void)
{
    int status = victorTiffAllocateStrips();
    if (!status) {
        long here = _llseek(g_victorTiffBuffer.m_file, 0, 1);
        long end = _llseek(g_victorTiffBuffer.m_file, 0, 2);
        _llseek(g_victorTiffBuffer.m_file, here, 0);
        victorTiffReadValues(g_victorTiffStripOffsetsOffset, g_victorTiffStripOffsetsType,
                             g_victorTiffStrips.m_offsets, g_victorTiffStrips.m_count);
        if (g_victorTiffStripByteCountsOffset)
            victorTiffReadValues(g_victorTiffStripByteCountsOffset,
                                 g_victorTiffStripByteCountsType,
                                 g_victorTiffStrips.m_byteCounts, g_victorTiffStrips.m_count);
        if (g_victorTiffStrips.m_count == 1 || !g_victorTiffStripByteCountsOffset
            || g_victorTiffStrips.m_byteCounts[0] > (unsigned long)end) {
            int i;
            for (i = 0; i < g_victorTiffStrips.m_count - 1; ++i)
                g_victorTiffStrips.m_byteCounts[i]
                    = g_victorTiffStrips.m_offsets[i + 1] - g_victorTiffStrips.m_offsets[i];
            g_victorTiffStrips.m_byteCounts[i] = end - g_victorTiffStrips.m_offsets[i];
        }
    }
    return status;
}

// repfiles98 0x412b6c: reads the header and the IFDs up to the page asked
// for (-1 the first), counting pages; -51 when the file has no such page.
static int __stdcall victorTiffReadInfo(const char* filename, VictorTiffData* data, int page)
{
    OFSTRUCT file;
    VictorTiffPageLink link;
    long next;
    int status;
    g_victorTiffBuffer.m_file = OpenFile(filename, &file, OF_SHARE_DENY_WRITE);
    if (g_victorTiffBuffer.m_file < 0)
        return -4;
    link.m_rewrite = 0;
    g_victorTiffPageIndex = 0;
    g_victorTiffPageCount = -1;
    status = victorTiffReadHeader();
    if (!status) {
        for (;;) {
            status = victorTiffReadIfd(data, &next, &link);
            if (g_victorTiffPageCount == -1)
                ++g_victorTiffPageIndex;
            if (!next)
                break;
            if (status)
                goto close;
            if (page == -1 || g_victorTiffPageIndex == page)
                break;
            if (_llseek(g_victorTiffBuffer.m_file, next, 0) != next) {
                status = -6;
                break;
            }
        }
    }
    if (!status && page != -1 && g_victorTiffPageIndex != page)
        status = -51;
close:
    if (g_victorTiffPageCount == -1)
        g_victorTiffPageCount = g_victorTiffPageIndex;
    _lclose(g_victorTiffBuffer.m_file);
    return status;
}

// repfiles98 0x412c6c (assembly): inverts the bytes.
static void __stdcall victorInvertBytes(unsigned char* bytes, short count)
{
    while (--count >= 0) {
        *bytes = (unsigned char)(~*bytes);
        ++bytes;
    }
}

// The next `count` bits of the CCITT stream, read ahead as needed; the
// row decoders expand it.
static unsigned int victorTiffPeekBits(int count)
{
    if (g_victorTiffBitCount >= count)
        return (g_victorTiffBits >> (g_victorTiffBitCount - count)) & ((1 << count) - 1);
    return victorTiffFillBits(count);
}

// The length of the next run in the given code table.
static int victorTiffGetRun(unsigned char* table, unsigned char (*codes)[2])
{
    int run = 0;
    for (;;) {
        int index = table[victorTiffPeekBits(13)];
        g_victorTiffBitCount -= codes[index][1];
        if (index < 64)
            return run + index;
        run += (index - 63) << 6;
    }
}

// repfiles98 0x412c84: decodes one T.6 (Group 4) row against the reference
// row's changing elements, setting the white runs; an EOL ends the strip's
// rows and resets the reference. Overlong rows raise 0xe0000063.
static void __stdcall victorTiffReadG4Row(unsigned char* row, VictorTiffChanges* changes,
                                          int width, VictorTiffDecodeTables* tables)
{
    int count = 0;
    int referenceWhite = 0;
    int referenceBlack = 1;
    int color;
    int a0;
    int position;
    memset(row, 0, (width + 7) / 8);
    color = 1;
    a0 = -1;
    position = 0;
    while (a0 < width) {
        unsigned int bits = victorTiffPeekBits(7);
        int mode;
        if (!bits) {
            victorTiffSkipEol(a0, changes);
            continue;
        }
        mode = tables->m_mode[bits];
        g_victorTiffBitCount -= g_victorCcittModeCodes[mode][1];
        if (mode == 8) {
            int runs = 2;
            do {
                int run = color ? victorTiffGetRun(tables->m_white, g_victorCcittWhiteCodes)
                                : victorTiffGetRun(tables->m_black, g_victorCcittBlackCodes);
                if (color)
                    victorSetBits(position, row, run, width);
                position += run;
                if (changes->m_capacity <= count)
                    RaiseException(0xe0000063, 0, 0, 0);
                changes->m_current[count++] = position;
                color ^= 1;
            } while (--runs);
            a0 = position;
        } else {
            int b2 = g_victorTiffColumns;
            int b1 = b2;
            int reference = color == 1 ? referenceWhite : referenceBlack;
            for (; reference < changes->m_referenceCount; reference += 2) {
                if (changes->m_reference[reference] > a0) {
                    b1 = changes->m_reference[reference];
                    break;
                }
            }
            if (color == 1)
                referenceWhite = reference;
            else
                referenceBlack = reference;
            if (mode == 7) {
                if (reference + 1 < changes->m_referenceCount)
                    b2 = changes->m_reference[reference + 1];
                if (color)
                    victorSetBits(position, row, b2 - position, width);
                a0 = b2;
            } else {
                int run;
                a0 = b1 - mode + 3;
                run = a0 - position;
                if (color)
                    victorSetBits(position, row, run, width);
                if (changes->m_capacity <= count)
                    RaiseException(0xe0000063, 0, 0, 0);
                changes->m_current[count++] = run + position;
                color ^= 1;
            }
        }
        position = a0;
    }
    memcpy(changes->m_reference, changes->m_current, count * 4);
    changes->m_referenceCount = count;
}

// repfiles98 0x412f44: decodes one T.4 one-dimensional row (CCITT RLE,
// byte-aligned, or Group 3 behind its EOL), setting the white runs.
static void __stdcall victorTiffReadRleRow(unsigned char* row, int width,
                                           VictorTiffDecodeTables* tables, unsigned int y)
{
    int position = 0;
    int color;
    memset(row, 0, (width + 7) / 8);
    color = 1;
    if (g_victorTiffCodec == 12) {
        for (;;) {
            int length = 12;
            unsigned int code;
            if (g_victorTiffT4Options == 4)
                length = ((g_victorTiffBitCount + 4) & 7) + 12;
            code = victorTiffPeekBits(length) & 0xfff;
            if (code > 1)
                break;
            if (!code)
                --g_victorTiffBitCount;
            else
                g_victorTiffBitCount -= length;
        }
        if (y && !(y % g_victorTiffRowsPerStrip))
            g_victorTiffBitCount &= 0xfff8;
    }
    while (position < width) {
        int run = color ? victorTiffGetRun(tables->m_white, g_victorCcittWhiteCodes)
                        : victorTiffGetRun(tables->m_black, g_victorCcittBlackCodes);
        if (color)
            victorSetBits(position, row, run, width);
        position += run;
        color ^= 1;
    }
    if (g_victorTiffCodec == 8)
        g_victorTiffBitCount &= 0xfff8;
}

// repfiles98 0x4130d4 (assembly): unpacks `bits`-wide samples from big-endian
// order into bytes, scaled to the byte's top bits unless the page has a
// colour map; returns the bytes read.
static int __stdcall victorTiffUnpackSamples(unsigned char* destination,
                                             unsigned char* source, unsigned int count,
                                             unsigned int bits, unsigned long mapped)
{
    short samples = (short)((unsigned short)(count << 3)
                                       / (unsigned short)bits);
    unsigned char mask = (unsigned char)((1 << bits) - 1);
    unsigned short bit = 0;
    unsigned int index = 0;
    while (--samples >= 0) {
        unsigned short word;
        unsigned char value;
        index = bit >> 3;
        word = (unsigned short)((source[index] << 8) | source[index + 1]);
        value = (unsigned char)((word >> (16 - ((bit & 7) + bits))) & mask);
        if (!mapped)
            value = (unsigned char)(value << (8 - bits));
        *destination++ = value;
        bit = (unsigned short)(bit + bits);
    }
    return index + 1;
}

// repfiles98 0x413154: keeps the unread bytes and fills the rest of the
// buffer from the strips in turn, applying the fill order; a failed read
// raises 0xe0000061 and eight empty reads 0xe0000062.
static void __stdcall victorTiffFillBuffer(unsigned int rowBytes)
{
    int kept = g_victorTiffBuffer.m_filled - g_victorTiffBuffer.m_position;
    int space;
    int read;
    int limit;
    if (kept < 0)
        kept = 0;
    memcpy(g_victorTiffBuffer.m_data, g_victorTiffBuffer.m_data + g_victorTiffBuffer.m_position,
           kept);
    space = 0x18000 - kept;
    if (!g_victorTiffStrips.m_left && g_victorTiffStrips.m_index < g_victorTiffStrips.m_count) {
        g_victorTiffStrips.m_left = g_victorTiffStrips.m_byteCounts[g_victorTiffStrips.m_index];
        if (_llseek(g_victorTiffBuffer.m_file,
                    g_victorTiffStrips.m_offsets[g_victorTiffStrips.m_index], 0)
            != -1)
            ++g_victorTiffStrips.m_index;
    }
    if (g_victorTiffStrips.m_left - space >= 0) {
        g_victorTiffStrips.m_left -= space;
    } else {
        space = g_victorTiffStrips.m_left;
        g_victorTiffStrips.m_left = 0;
    }
    read = _lread(g_victorTiffBuffer.m_file, g_victorTiffBuffer.m_data + kept, space);
    if (read == -1)
        RaiseException(0xe0000061, 0, 0, 0);
    g_victorTiffBuffer.m_filled = read + kept;
    if (!g_victorTiffBuffer.m_filled && ++g_victorTiffBuffer.m_emptyReads >= 8)
        RaiseException(0xe0000062, 0, 0, 0);
    if (g_victorTiffFillOrder == 2)
        victorTiffReverseBits(g_victorTiffBuffer.m_data + kept, read);
    limit = g_victorTiffBuffer.m_filled
        - g_victorTiffCodecOptions.m_readSlackRows[g_victorTiffCodec - 1] * rowBytes;
    if (limit > 0)
        g_victorTiffBuffer.m_limit = limit;
    else
        g_victorTiffBuffer.m_limit = g_victorTiffBuffer.m_filled;
    g_victorTiffBuffer.m_position = 0;
}

// repfiles98 0x4132b0: fills a decoding table: every `bits`-bit value that
// starts with a code word maps to the word's index.
static void __stdcall victorTiffBuildDecodeTable(unsigned char (*codes)[2],
                                                 unsigned char* table, int count, int bits)
{
    int i;
    for (i = 0; i < count; ++i) {
        int shift = bits - codes[i][1];
        memset(table + (codes[i][0] << shift), i, 1 << shift);
    }
}

// repfiles98 0x413308 (assembly): reverses the bit order of each byte (fill
// order 2).
static void __stdcall victorTiffReverseBits(unsigned char* bytes, int count)
{
    while (--count >= 0) {
        unsigned char value = *bytes;
        if (value && value != 0xff) {
            unsigned char reversed = 0;
            unsigned char from = 0x80;
            unsigned char to = 1;
            do {
                if (from & value)
                    reversed |= to;
                to <<= 1;
                from >>= 1;
            } while (from);
            *bytes = reversed;
        }
        ++bytes;
    }
}

// repfiles98 0x41333c: tops the bit accumulator up to more than 24 bits and
// returns its next `count`.
static unsigned int __stdcall victorTiffFillBits(int count)
{
    do {
        if (g_victorTiffBuffer.m_position >= g_victorTiffBuffer.m_limit)
            victorTiffFillBuffer(0x20);
        g_victorTiffBits = (g_victorTiffBits << 8)
            | g_victorTiffBuffer.m_data[g_victorTiffBuffer.m_position++];
        g_victorTiffBitCount += 8;
    } while (g_victorTiffBitCount <= 24);
    return (g_victorTiffBits >> (g_victorTiffBitCount - count)) & ((1 << count) - 1);
}

// repfiles98 0x4133a8: skips an EOL (only valid before a row's first
// element; otherwise raises 0xe0000060), the fill to a byte and any zero
// bytes, and makes the reference row white.
static void __stdcall victorTiffSkipEol(int position, VictorTiffChanges* changes)
{
    g_victorTiffBitCount -= 7;
    if (victorTiffPeekBits(17) != 0x1001 || position != -1)
        RaiseException(0xe0000060, 0, 0, 0);
    g_victorTiffBitCount -= 17;
    g_victorTiffBitCount &= 0xfff8;
    while (!victorTiffPeekBits(8))
        g_victorTiffBitCount -= 8;
    changes->m_reference[0] = g_victorTiffColumns;
    changes->m_referenceCount = 1;
}

// repfiles98 0x413454: reads a field's values, byte-swapped in a Motorola
// file, SHORT values widened to dwords in place.
static void __stdcall victorTiffReadValues(long offset, unsigned int type,
                                           unsigned long* values, int count)
{
    int size = g_victorTiffTypeSizes[type];
    int bytes;
    if (_llseek(g_victorTiffBuffer.m_file, offset, 0) != offset)
        return;
    bytes = size * count;
    if (_lread(g_victorTiffBuffer.m_file, values, bytes) == (UINT)bytes
        && g_victorTiffMotorola) {
        int swaps;
        unsigned char* value;
        if (type < 3)
            return;
        swaps = count;
        if (type == 5)
            swaps += swaps;
        value = (unsigned char*)values;
        for (; swaps > 0; --swaps) {
            if (type >= 4)
                victorSwapLongs(value, size);
            else
                victorSwapShorts(value, size);
            value += size;
        }
    }
    if (type == 3) {
        unsigned short* from = (unsigned short*)values + count - 1;
        unsigned long* to = values + count - 1;
        while (count--)
            *to-- = *from--;
    }
}

// repfiles98 0x413510 (exported): the resolution of the next save (each
// value below 32768, the unit 1 to 3).
void __stdcall tiffsetxyresolution(unsigned int xResolution, unsigned int yResolution,
                                   unsigned int unit)
{
    if (unit >= 1 && unit <= 3)
        g_victorTiffWriteDefaults[2] = unit & 0xffff;
    if (xResolution < 0x8000)
        g_victorTiffWriteDefaults[0] = xResolution & 0xffff;
    if (yResolution < 0x8000)
        g_victorTiffWriteDefaults[1] = yResolution & 0xffff;
}

// repfiles98 0x413558 (exported): the first page's resolution.
int __stdcall tiffgetxyresolution(const char* filename, unsigned int* xResolution,
                                  unsigned int* yResolution, unsigned int* unit)
{
    VictorTiffData data;
    int status = tiffinfo(filename, &data);
    if (!status) {
        *unit = g_victorTiffResolutionUnit;
        *xResolution = g_victorTiffXResolution;
        *yResolution = g_victorTiffYResolution;
    }
    return status;
}

// repfiles98 0x413598 (exported): the first page's description.
int __stdcall tiffinfo(const char* filename, VictorTiffData* data)
{
    return tiffinfopage(filename, data, -1);
}

// repfiles98 0x4135ac (exported): the page count and the numbers of the
// first `maxPages` pages.
int __stdcall tiffgetpageinfo(const char* filename, int* pageCount, int* pages, int maxPages)
{
    OFSTRUCT file;
    VictorTiffPageLink link;
    int status;
    link.m_rewrite = 0;
    if (!g_victorLock5.m_initialized) {
        InitializeCriticalSection(&g_victorLock5.m_section);
        g_victorLock5.m_initialized = 1;
    }
    EnterCriticalSection(&g_victorLock5.m_section);
    g_victorTiffBuffer.m_file = OpenFile(filename, &file, OF_SHARE_DENY_WRITE);
    status = -4;
    if (g_victorTiffBuffer.m_file >= 0) {
        status = victorTiffScanPages(pageCount, pages, maxPages, &link);
        _lclose(g_victorTiffBuffer.m_file);
    }
    LeaveCriticalSection(&g_victorLock5.m_section);
    return status;
}

// repfiles98 0x413648: reads the IFD at the file position into the
// description and the module's fields, recording for the page chain where
// the PageNumber entry and the next-IFD offset lie. Retail bug: a Motorola
// file's next-IFD offset is used unswapped.
static int __stdcall victorTiffReadIfd(VictorTiffData* data, long* next,
                                       VictorTiffPageLink* link)
{
    unsigned short count;
    long position;
    long valueOffset;
    unsigned long values[3];
    int status = 0;
    int photometric = 0;
    int size;
    unsigned short bytes;
    unsigned char* entries;
    g_victorTiffPredictor = 1;
    g_victorTiffFillOrder = 1;
    g_victorTiffT4Options = 0;
    g_victorTiffStripOffsetsOffset = 0;
    g_victorTiffStripByteCountsOffset = 0;
    g_victorTiffColormapOffset = 0;
    g_victorTiffColormapSize = 0;
    g_victorTiffXResolution = 0;
    g_victorTiffYResolution = 0;
    g_victorTiffResolutionUnit = 2;
    link->m_pageNumberEntry = 0;
    g_victorTiffBitsPerSample = 1;
    *data = g_victorTiffCodecOptions.m_defaultData;
    data->m_byteOrder = g_victorTiffMotorola == 1 ? 0x4d4d : 0x4949;
    _lread(g_victorTiffBuffer.m_file, &count, 2);
    if (g_victorTiffMotorola)
        victorSwapShorts(&count, 2);
    size = count * 12;
    bytes = (unsigned short)(size + 4);
    entries = (unsigned char*)(malloc(bytes));
    if (!entries)
        return -14;
    position = _llseek(g_victorTiffBuffer.m_file, 0, 1);
    link->m_nextIfdPosition = size + position;
    if (_lread(g_victorTiffBuffer.m_file, entries, bytes) != bytes) {
        status = -6;
    } else {
        int offset;
        *next = *(long*)(entries + size);
        for (offset = 0; offset < size; offset += 12) {
            VictorTiffEntry* entry = (VictorTiffEntry*)(entries + offset);
            if (g_victorTiffMotorola)
                victorSwapShorts(entry, 2);
            switch (entry->m_tag) {
            case 0x100:
                status = victorTiffEntryValue(entry, &data->m_width);
                break;
            case 0x101:
                status = victorTiffEntryValue(entry, &data->m_length);
                break;
            case 0x102:
                victorTiffEntryOffset(entry, &valueOffset, position + offset);
                if (entry->m_count <= 3) {
                    victorTiffReadValues(valueOffset, entry->m_type, values, entry->m_count);
                    g_victorTiffBitsPerSample = (unsigned short)values[0];
                    data->m_bitsPerSample = values[0] & 0xffff;
                    if (values[2] == 8 && entry->m_count == 3)
                        g_victorTiffBitsPerSample = 24;
                } else {
                    status = -6;
                }
                break;
            case 0x103:
                status = victorTiffEntryValue(entry, &data->m_compression);
                break;
            case 0x106:
                status = victorTiffEntryValue(entry, &data->m_photometric);
                photometric = 1;
                break;
            case 0x10a:
                status = victorTiffEntryValue(entry, &g_victorTiffFillOrder);
                break;
            case 0x111:
                victorTiffEntryOffset(entry, &g_victorTiffStripOffsetsOffset, position + offset);
                g_victorTiffStripOffsetsType = entry->m_type;
                g_victorTiffStrips.m_count = entry->m_count;
                break;
            case 0x115:
                status = victorTiffEntryValue(entry, &data->m_samplesPerPixel);
                break;
            case 0x116:
                status = victorTiffEntryValue(entry, &g_victorTiffRowsPerStrip);
                break;
            case 0x117:
                victorTiffEntryOffset(entry, &g_victorTiffStripByteCountsOffset,
                                      position + offset);
                g_victorTiffStripByteCountsType = entry->m_type;
                break;
            case 0x11a:
            case 0x11b:
                victorTiffEntryOffset(entry, &valueOffset, position + offset);
                victorTiffReadValues(valueOffset, entry->m_type, values, entry->m_count);
                if (entry->m_tag == 0x11b)
                    g_victorTiffYResolution = values[0];
                else
                    g_victorTiffXResolution = values[0];
                break;
            case 0x11c:
                status = victorTiffEntryValue(entry, &data->m_planarConfiguration);
                break;
            case 0x124:
                status = victorTiffEntryValue(entry, &g_victorTiffT4Options);
                break;
            case 0x128:
                status = victorTiffEntryValue(entry, &g_victorTiffResolutionUnit);
                break;
            case 0x129:
                link->m_pageNumberEntry = position + offset;
                victorTiffEntryOffset(entry, &valueOffset, position + offset);
                victorTiffReadValues(valueOffset, entry->m_type, values, entry->m_count);
                g_victorTiffPageCount = (short)values[0];
                g_victorTiffPageIndex = (short)values[1];
                break;
            case 0x13d:
                status = victorTiffEntryValue(entry, &g_victorTiffPredictor);
                break;
            case 0x140:
                victorTiffEntryOffset(entry, &g_victorTiffColormapOffset, position + offset);
                g_victorTiffColormapSize = entry->m_count;
                break;
            }
            if (status)
                break;
        }
        if (data->m_compression == 2 && !photometric)
            data->m_photometric = 0;
        if (data->m_bitsPerSample == 1)
            data->m_bitsPerPixel = 1;
        else if (data->m_bitsPerSample == 8 && data->m_samplesPerPixel == 3)
            data->m_bitsPerPixel = 24;
        else
            data->m_bitsPerPixel = 8;
    }
    free(entries);
    return status;
}

// repfiles98 0x413b68: reads the header ("II" or "MM", 42) and seeks to the
// first IFD.
static int victorTiffReadHeader(void)
{
    VictorTiffHeader header;
    _lread(g_victorTiffBuffer.m_file, &header, 8);
    if (header.m_byteOrder == 0x4949) {
        g_victorTiffMotorola = 0;
    } else if (header.m_byteOrder == 0x4d4d) {
        g_victorTiffMotorola = 1;
        victorSwapShorts(&header.m_version, 2);
        victorSwapLongs(&header.m_firstIfd, 4);
    } else {
        return -6;
    }
    if (header.m_version == 42) {
        long offset = header.m_firstIfd;
        if (_llseek(g_victorTiffBuffer.m_file, offset, 0) == offset)
            return 0;
    }
    return -6;
}

// repfiles98 0x413bfc (exported): a page's description (-1 the first).
int __stdcall tiffinfopage(const char* filename, VictorTiffData* data, int page)
{
    int status;
    if (!g_victorLock5.m_initialized) {
        InitializeCriticalSection(&g_victorLock5.m_section);
        g_victorLock5.m_initialized = 1;
    }
    EnterCriticalSection(&g_victorLock5.m_section);
    status = victorTiffReadInfo(filename, data, page);
    LeaveCriticalSection(&g_victorLock5.m_section);
    return status;
}

VA(0x006046c0, 0x1f)  // g_victorModuleCleanups[3]; external Victor library
VA_AT(h3maped, 0x004fcf00, 0x1f)
VA_AT(h3ccmped, 0x00463c60, 0x1f)
void __cdecl victorDestroyLock5(void)
{
    if (g_victorLock5.m_initialized) {
        DeleteCriticalSection(&g_victorLock5.m_section);
        g_victorLock5.m_initialized = 0;
    }
}

// repfiles98 0x413c68: where an entry's values lie: in the entry (its file
// offset + 8) when they fit four bytes, else at its offset.
static void __stdcall victorTiffEntryOffset(VictorTiffEntry* entry, long* offset,
                                            long position)
{
    if (g_victorTiffMotorola) {
        victorSwapShorts(&entry->m_type, 2);
        victorSwapLongs(&entry->m_count, 4);
    }
    if (g_victorTiffTypeSizes[entry->m_type] * entry->m_count <= 4) {
        *offset = position + 8;
        return;
    }
    if (g_victorTiffMotorola)
        victorSwapLongs(&entry->m_value, 4);
    *offset = entry->m_value;
}

// repfiles98 0x413ce0: an entry's single SHORT or LONG value (its low
// sixteen bits); -6 otherwise.
static int __stdcall victorTiffEntryValue(VictorTiffEntry* entry, unsigned long* value)
{
    if (g_victorTiffMotorola) {
        victorSwapShorts(&entry->m_type, 2);
        victorSwapLongs(&entry->m_count, 4);
    }
    if (entry->m_count != 1)
        return -6;
    if (entry->m_type == 3) {
        if (g_victorTiffMotorola)
            victorSwapShorts(&entry->m_value, 2);
    } else if (entry->m_type == 4) {
        if (g_victorTiffMotorola)
            victorSwapLongs(&entry->m_value, 4);
    } else {
        return -6;
    }
    *value = *(unsigned short*)(&entry->m_value);
    return 0;
}

// repfiles98 0x413d74 (assembly): byte-swaps 16-bit values.
static void __stdcall victorSwapShorts(void* data, int bytes)
{
    unsigned short* value = (unsigned short*)data;
    short count = (short)((unsigned short)bytes >> 1);
    while (--count >= 0) {
        *value = (unsigned short)((*value << 8) | (*value >> 8));
        ++value;
    }
}

// repfiles98 0x413d94 (assembly): byte-swaps 32-bit values.
static void __stdcall victorSwapLongs(void* data, int bytes)
{
    unsigned short* value = (unsigned short*)data;
    short count = (short)((unsigned short)bytes >> 2);
    while (--count >= 0) {
        unsigned short low = (unsigned short)((value[0] << 8) | (value[0] >> 8));
        unsigned short high = (unsigned short)((value[1] << 8) | (value[1] >> 8));
        value[0] = high;
        value[1] = low;
        value += 2;
    }
}

// repfiles98 0x413dc0 (exported): the first page's colour map.
int __stdcall loadtifpalette(const char* filename, RGBQUAD* palette)
{
    return loadtifpalettepage(filename, palette, -1);
}

// repfiles98 0x413fa4: maps each sample of the source area through a
// lookup table (red, green and blue in RGB images, red otherwise) into the
// destination; palette images go through RGB (victorFilterPaletteImage).
// `usetable` (victor_palconv.c) calls it.
int __stdcall victorApplyTables(unsigned char* red, unsigned char* green, unsigned char* blue,
                                imgdes* source, imgdes* destination)
{
    int palette = source->bmh->biBitCount == 8 && !(source->imgtype & 1) ? 1 : 0;
    if (!palette)
        return victorApplyTablesToRows(red, green, blue, source, destination);
    return victorFilterPaletteImage((VictorImageOperation)victorApplyTablesToRows,
                                    source, destination, "sss",
                                    (int)red, (int)green,
                                    (int)blue);
}

// repfiles98 0x414004: the rows the two areas share, one at a time.
static int __stdcall victorApplyTablesToRows(unsigned char* red, unsigned char* green,
                                             unsigned char* blue, imgdes* source,
                                             imgdes* destination)
{
    unsigned int rows;
    unsigned int columns;
    int status = victorValidateImage(source);
    unsigned short bits;
    int bytesPerPixel;
    unsigned char* from;
    unsigned char* to;
    if (status)
        return status;
    status = victorValidateImage(destination);
    if (status)
        return status;
    bits = source->bmh->biBitCount;
    bytesPerPixel = bits >> 3;
    if (destination->bmh->biBitCount != bits)
        return -26;
    victorMinimumDimensions(source, destination, &rows, &columns);
    from = source->ibuff + source->stx * bytesPerPixel
        + source->buffwidth * (source->bmh->biHeight - source->sty - 1);
    to = destination->ibuff + destination->stx * bytesPerPixel
        + destination->buffwidth * (destination->bmh->biHeight - destination->sty - 1);
    while (rows--) {
        victorApplyTablesToRow(columns, source->bmh->biBitCount, red, green, blue, from, to);
        from -= source->buffwidth;
        to -= destination->buffwidth;
    }
    return status;
}

// repfiles98 0x414104 (assembly): one row: each byte through the red
// table, or in RGB pixels blue, green and red each through its own.
static void __stdcall victorApplyTablesToRow(unsigned int count, int bits, unsigned char* red,
                                             unsigned char* green, unsigned char* blue,
                                             unsigned char* source, unsigned char* destination)
{
    unsigned int i;
    if (!count)
        return;
    if (bits != 24) {
        for (i = 0; i < count; ++i)
            destination[i] = red[source[i]];
        return;
    }
    for (i = 0; i < count; ++i)
        destination[i * 3] = blue[source[i * 3]];
    for (i = 0; i < count; ++i)
        destination[i * 3 + 1] = green[source[i * 3 + 1]];
    for (i = 0; i < count; ++i)
        destination[i * 3 + 2] = red[source[i * 3 + 2]];
}

// The LZW codecs. Type and member names are invented.
// A string-table entry of the decoder: the prefix code and the last byte.
#pragma pack(push, 1)
typedef struct VictorLzwString {
    unsigned short m_prefix;
    unsigned char m_suffix;
} VictorLzwString;
// An entry of the encoder's code tree: the first longer string, the next
// string with the same prefix and the last byte.
typedef struct VictorLzwNode {
    short m_child;
    short m_sibling;
    unsigned char m_suffix;
} VictorLzwNode;
#pragma pack(pop)

// The decoder's state over its work buffer: the 12 KB string table, the
// code buffer (32 KB), the byte stack (32 KB), the 64 KB input buffer and
// the row.
typedef struct VictorLzwDecoder {
    unsigned char* m_row;
    unsigned short* m_input;
    unsigned short* m_inputPosition;
    unsigned short* m_inputEnd;
    unsigned char* m_stack;
    unsigned char* m_stackEnd;
    unsigned char* m_pixels;
    unsigned char* m_rowPosition;
    unsigned short* m_codePosition;
    unsigned short* m_codes;
    unsigned short* m_codesEnd;
    VictorLzwString* m_strings;
    unsigned long m_stripBytes;
    HFILE m_file;
    unsigned short m_rootBits;
    unsigned short m_clear;
    unsigned short m_end;
    unsigned short m_first;
    unsigned short m_initialLimit;
    unsigned short m_next;
    unsigned short m_previous;
    unsigned short m_limit;
    unsigned short m_samples;
    short m_rowBytes;
    unsigned short m_lastByte;
    short m_rows;
    short m_columns;
    short m_rowLeft;
    unsigned short m_codeBits;
    short m_bitPosition;
    short m_counter;
} VictorLzwDecoder;
SIZE(VictorLzwDecoder, 0x5c);

// The encoder's state over its work buffer: the 20 KB code tree, the
// output buffer (64 KB) and the row.
typedef struct VictorLzwEncoder {
    unsigned char* m_row;
    unsigned char* m_output;
    unsigned char* m_outputEnd;
    unsigned char* m_outputPosition;
    unsigned char* m_rowPosition;
    unsigned char* m_pixels;
    VictorLzwNode* m_nodes;
    HFILE m_file;
    unsigned short m_rootBits;
    unsigned short m_clear;
    unsigned short m_end;
    unsigned short m_first;
    unsigned short m_initialLimit;
    unsigned short m_next;
    unsigned short m_prefix;
    unsigned short m_bytesPerPixel;
    unsigned short m_bits;
    unsigned short m_limit;
    short m_found;
    short m_hasChild;
    short m_byte;
    short m_stripRows;
    short m_rows;
    short m_columns;
    short m_rowLeft;
    short m_codeBits;
    short m_freeBits;
    short m_counter;
} VictorLzwEncoder;
SIZE(VictorLzwEncoder, 0x48);

static int __stdcall victorLzwDecodeStrip(imgdes* image, VictorLzwDecoder* decoder);
static short __stdcall victorLzwFlushRow(imgdes* image, VictorLzwDecoder* decoder);
static unsigned short __stdcall victorLzwFillCodes(VictorLzwDecoder* decoder);
static void __stdcall victorLzwResetDecoder(VictorLzwDecoder* decoder);
static int __stdcall victorLzwReadInput(VictorLzwDecoder* decoder);
static void __stdcall victorLzwDecodeCodes(VictorLzwDecoder* decoder);
static int __stdcall victorLzwEncodeStrip(imgdes* image, VictorLzwEncoder* encoder);
static int __stdcall victorLzwWrite(int count, VictorLzwEncoder* encoder);
static int __stdcall victorLzwPack(int bytes, VictorLzwEncoder* encoder);
static void __stdcall victorLzwPutCode(unsigned int code, VictorLzwEncoder* encoder);
static void __stdcall victorLzwClearTree(VictorLzwEncoder* encoder);
static void __stdcall victorLzwAddNode(unsigned int code, VictorLzwEncoder* encoder);
static unsigned short __stdcall victorLzwFindNode(VictorLzwEncoder* encoder);
static short __stdcall victorLzwNextByte(VictorLzwEncoder* encoder, imgdes* image);
static void __stdcall victorLzwResetEncoder(VictorLzwEncoder* encoder);

// repfiles98 0x414304: decodes an LZW page strip by strip into the image;
// -53 while LZW is locked.
static int __stdcall victorLzwDecode(unsigned char* work, HFILE file, unsigned int columns,
                                     unsigned int rows, int stripCount, unsigned char* pixels,
                                     imgdes* image, unsigned long* offsets,
                                     unsigned long* byteCounts, VictorTiffData* data)
{
    int status = 0;
    VictorLzwDecoder* decoder;
    int strip;
    if (!g_victorLzwUnlocked)
        return -53;
    decoder = (VictorLzwDecoder*)(calloc(sizeof(VictorLzwDecoder), 1));
    if (!decoder)
        return -14;
    decoder->m_strings = (VictorLzwString*)work;
    decoder->m_codes = (unsigned short*)(work + 0x3000);
    decoder->m_codesEnd = (unsigned short*)(work + 0xb000);
    decoder->m_stack = work + 0xb000;
    decoder->m_stackEnd = work + 0x13000;
    decoder->m_input = (unsigned short*)(work + 0x13000);
    decoder->m_inputEnd = (unsigned short*)(work + 0x23000);
    decoder->m_row = work + 0x23000;
    decoder->m_samples = (unsigned short)data->m_samplesPerPixel;
    decoder->m_rowBytes = (short)(data->m_width * decoder->m_samples);
    decoder->m_rowLeft = decoder->m_rowBytes;
    decoder->m_columns = (short)columns;
    decoder->m_rows = (short)rows;
    decoder->m_file = file;
    decoder->m_rootBits = 8;
    decoder->m_initialLimit = 0x200;
    decoder->m_clear = 0x100;
    decoder->m_end = 0x101;
    decoder->m_first = decoder->m_clear + 2;
    decoder->m_pixels = pixels;
    strip = 0;
    while (decoder->m_rows > 0 && strip < stripCount && !status) {
        _llseek(decoder->m_file, *offsets, 0);
        decoder->m_stripBytes = *byteCounts;
        ++byteCounts;
        ++offsets;
        ++strip;
        status = victorLzwDecodeStrip(image, decoder);
    }
    free(decoder);
    return status;
}

// The next code of the code buffer, decoding more as needed.
static unsigned short victorLzwNextCode(VictorLzwDecoder* decoder)
{
    if (decoder->m_codesEnd > ++decoder->m_codePosition)
        return *decoder->m_codePosition;
    return victorLzwFillCodes(decoder);
}

// repfiles98 0x414444: decodes one strip's codes into rows until the end
// code or the last row; -62 on a code out of the table.
static int __stdcall victorLzwDecodeStrip(imgdes* image, VictorLzwDecoder* decoder)
{
    unsigned short code;
    unsigned short first;
    int status = 0;
    victorLzwReadInput(decoder);
    decoder->m_inputPosition = decoder->m_input;
    decoder->m_codePosition = decoder->m_codesEnd;
    decoder->m_rowPosition = decoder->m_row;
    decoder->m_bitPosition = 16;
    victorLzwResetDecoder(decoder);
    for (;;) {
        unsigned char* stack;
        unsigned short current;
        code = victorLzwNextCode(decoder);
        if (decoder->m_end == code)
            break;
        if (decoder->m_clear == code) {
            decoder->m_next = decoder->m_first;
            decoder->m_previous = victorLzwNextCode(decoder);
            first = decoder->m_previous;
            decoder->m_lastByte = first;
            *decoder->m_rowPosition++ = (unsigned char)first;
            if (--decoder->m_rowLeft <= 0
                && victorLzwFlushRow(image, decoder) == (short)0xffff)
                break;
            continue;
        }
        if (decoder->m_next < code) {
            status = -62;
            break;
        }
        stack = decoder->m_stack;
        if (decoder->m_next == code) {
            *stack++ = (unsigned char)first;
            current = decoder->m_previous;
        } else {
            current = code;
        }
        while (decoder->m_clear <= current) {
            if (decoder->m_stackEnd > stack)
                *stack++ = decoder->m_strings[current].m_suffix;
            current = decoder->m_strings[current].m_prefix;
        }
        first = current;
        decoder->m_lastByte = current;
        if (decoder->m_stackEnd > stack)
            *stack = (unsigned char)current;
        do {
            *decoder->m_rowPosition++ = *stack;
            if (--decoder->m_rowLeft <= 0
                && victorLzwFlushRow(image, decoder) == (short)0xffff)
                return status;
            --stack;
        } while (decoder->m_stack <= stack);
        decoder->m_strings[decoder->m_next].m_suffix
            = (unsigned char)decoder->m_lastByte;
        decoder->m_strings[decoder->m_next].m_prefix = decoder->m_previous;
        if (++decoder->m_next > 0x1000) {
            status = -62;
            break;
        }
        decoder->m_previous = code;
    }
    return status;
}

// repfiles98 0x4145ec: stores a decoded row (RGB to BGR, horizontal
// prediction undone) and starts the next; -1 after the last row.
static short __stdcall victorLzwFlushRow(imgdes* image, VictorLzwDecoder* decoder)
{
    int samples = decoder->m_samples;
    if (samples == 3)
        victorSwapRedBlue(decoder->m_row, decoder->m_columns);
    if (g_victorTiffPredictor == 2) {
        unsigned char* sample = decoder->m_row + samples;
        int count = (decoder->m_columns - 1) * samples;
        while (count-- > 0) {
            *sample += sample[-samples];
            ++sample;
        }
    }
    memcpy(decoder->m_pixels, decoder->m_row, decoder->m_columns * samples);
    decoder->m_pixels -= image->buffwidth;
    if (--decoder->m_rows <= 0)
        return (short)0xffff;
    decoder->m_rowPosition = decoder->m_row;
    decoder->m_rowLeft = decoder->m_rowBytes;
    return 0;
}

// repfiles98 0x41468c: decodes the next block of codes and returns the
// first.
static unsigned short __stdcall victorLzwFillCodes(VictorLzwDecoder* decoder)
{
    victorLzwDecodeCodes(decoder);
    decoder->m_codePosition = decoder->m_codes;
    return *decoder->m_codePosition;
}

// repfiles98 0x4146a4: the code size and table limit of a cleared table.
static void __stdcall victorLzwResetDecoder(VictorLzwDecoder* decoder)
{
    decoder->m_counter = decoder->m_first;
    decoder->m_codeBits = decoder->m_rootBits + 1;
    decoder->m_limit = decoder->m_initialLimit;
}

// repfiles98 0x4146c8 (assembly): reads 64 KB of input as
// big-endian 16-bit words; returns the bytes read.
static int __stdcall victorLzwReadInput(VictorLzwDecoder* decoder)
{
    unsigned short* word = decoder->m_input;
    int count = _lread(decoder->m_file, decoder->m_input, 0x10000);
    unsigned int words;
    for (words = (unsigned int)count >> 1; words; --words) {
        *word = (unsigned short)((*word << 8) | (*word >> 8));
        ++word;
    }
    return count;
}

// repfiles98 0x414710: splits the input into 16384 codes of the current
// code size, widening it as the table grows and resetting it at each clear
// code.
static void __stdcall victorLzwDecodeCodes(VictorLzwDecoder* decoder)
{
    unsigned short* input = decoder->m_inputPosition;
    unsigned short* codes = decoder->m_codes;
    short bitPosition = decoder->m_bitPosition;
    unsigned short mask = (unsigned short)((1 << decoder->m_codeBits) - 1);
    short left = 0x3fff;
    do {
        unsigned short code;
        short shift = bitPosition - decoder->m_codeBits;
        if (shift > 0) {
            bitPosition = shift;
            code = (unsigned short)((*input >> shift) & mask);
        } else if (shift < 0) {
            short need = -shift;
            code = (unsigned short)((*input << need) & mask);
            if (decoder->m_inputEnd <= ++input) {
                if (!victorLzwReadInput(decoder))
                    break;
                input = decoder->m_input;
            }
            bitPosition = 16 - need;
            code |= *input >> bitPosition;
        } else {
            code = (unsigned short)(*input & mask);
            if (decoder->m_inputEnd <= ++input) {
                if (!victorLzwReadInput(decoder))
                    break;
                input = decoder->m_input;
            }
            bitPosition = 16;
        }
        *codes++ = code;
        if (decoder->m_clear == code) {
            victorLzwResetDecoder(decoder);
            mask = (unsigned short)((1 << decoder->m_codeBits) - 1);
        } else if (decoder->m_limit <= ++decoder->m_counter && decoder->m_codeBits < 12) {
            decoder->m_limit <<= 1;
            ++decoder->m_codeBits;
            mask = (unsigned short)((1 << decoder->m_codeBits) - 1);
        }
    } while (left--);
    decoder->m_inputPosition = input;
    decoder->m_bitPosition = bitPosition;
}

// repfiles98 0x414850: codes the image in LZW strips of `stripBytes`,
// recording each strip's offset and the end of the last; -53 while LZW is
// locked.
static int __stdcall victorLzwEncode(unsigned char* work, HFILE file, unsigned int columns,
                                     unsigned int rows, int stripBytes, unsigned char* pixels,
                                     imgdes* image, unsigned long* offsets)
{
    int status = 0;
    VictorLzwEncoder* encoder;
    int stripRows;
    if (!g_victorLzwUnlocked)
        return -53;
    encoder = (VictorLzwEncoder*)(calloc(sizeof(VictorLzwEncoder), 1));
    if (!encoder)
        return -14;
    encoder->m_rows = (short)rows;
    encoder->m_columns = (short)columns;
    encoder->m_file = file;
    encoder->m_nodes = (VictorLzwNode*)work;
    encoder->m_output = work + 0x5000;
    encoder->m_outputEnd = work + 0x14ffc;
    encoder->m_row = work + 0x15000;
    *offsets = _llseek(encoder->m_file, 0, 1);
    encoder->m_bytesPerPixel = image->bmh->biBitCount >> 3;
    stripRows = stripBytes / (encoder->m_columns * encoder->m_bytesPerPixel);
    encoder->m_rootBits = 8;
    encoder->m_initialLimit = 0x200;
    encoder->m_clear = 0x100;
    encoder->m_end = 0x101;
    encoder->m_first = encoder->m_clear + 2;
    encoder->m_pixels = pixels;
    ++offsets;
    while (encoder->m_rows > 0 && !status) {
        encoder->m_stripRows = (short)stripRows;
        status = victorLzwEncodeStrip(image, encoder);
        *offsets++ = _llseek(encoder->m_file, 0, 1);
    }
    free(encoder);
    return status;
}

// repfiles98 0x414974: codes one strip, starting with a clear code; a write
// error (exception 0x27) ends it with -3.
static int __stdcall victorLzwEncodeStrip(imgdes* image, VictorLzwEncoder* encoder)
{
    int status = 0;
    __try {
        unsigned short prefix;
        int length;
        encoder->m_rootBits = 8;
        encoder->m_initialLimit = 0x200;
        encoder->m_clear = 0x100;
        encoder->m_end = encoder->m_clear + 1;
        encoder->m_first = encoder->m_clear + 2;
        victorLzwResetEncoder(encoder);
        encoder->m_bits = 0;
        encoder->m_freeBits = 16;
        encoder->m_outputPosition = encoder->m_output;
        encoder->m_rowLeft = encoder->m_columns * encoder->m_bytesPerPixel;
        encoder->m_rowPosition = encoder->m_row;
        memcpy(encoder->m_rowPosition, encoder->m_pixels, encoder->m_rowLeft);
        encoder->m_pixels -= image->buffwidth;
        if (encoder->m_bytesPerPixel == 3)
            victorSwapRedBlue(encoder->m_rowPosition, encoder->m_columns);
        victorLzwClearTree(encoder);
        victorLzwPutCode(encoder->m_clear, encoder);
        prefix = victorLzwNextByte(encoder, image);
        for (;;) {
            encoder->m_prefix = prefix;
            encoder->m_byte = victorLzwNextByte(encoder, image);
            if (encoder->m_byte == (short)0xffff)
                break;
            prefix = victorLzwFindNode(encoder);
            if (encoder->m_found)
                continue;
            victorLzwAddNode(prefix, encoder);
            victorLzwPutCode(encoder->m_prefix, encoder);
            prefix = encoder->m_byte;
            if (encoder->m_next > 0xffe) {
                victorLzwPutCode(encoder->m_clear, encoder);
                victorLzwClearTree(encoder);
            }
        }
        victorLzwPutCode(encoder->m_prefix, encoder);
        victorLzwPutCode(encoder->m_end, encoder);
        length = victorLzwPack(encoder->m_outputPosition - encoder->m_output, encoder);
        *encoder->m_outputPosition++ = (unsigned char)(encoder->m_bits >> 8);
        *encoder->m_outputPosition = (unsigned char)encoder->m_bits;
        length += (0x17 - encoder->m_freeBits) / 8;
        victorLzwWrite(length, encoder);
    } __except (GetExceptionCode() == 0x27) {
        status = -3;
    }
    return status;
}

// repfiles98 0x414b54: writes the output buffer's first bytes; a short
// write raises 0x27.
static int __stdcall victorLzwWrite(int count, VictorLzwEncoder* encoder)
{
    int written = _lwrite(encoder->m_file, (LPCSTR)encoder->m_output, count);
    if (written != count)
        RaiseException(0x27, 0, 0, 0);
    return written;
}

// repfiles98 0x414b84: packs the buffered 16-bit codes in place into a
// big-endian bit stream of the growing code size, keeping a partial word;
// returns the packed bytes.
static int __stdcall victorLzwPack(int bytes, VictorLzwEncoder* encoder)
{
    short count = (short)(bytes / 2);
    unsigned short* input = (unsigned short*)encoder->m_output;
    unsigned short* output = input;
    while (count--) {
        unsigned short code = *input++;
        short shift = encoder->m_freeBits - encoder->m_codeBits;
        if (shift < 0) {
            unsigned short word;
            shift = -shift;
            word = (unsigned short)((code >> shift) | encoder->m_bits);
            *output++ = (unsigned short)((word << 8) | (word >> 8));
            encoder->m_freeBits = 16 - shift;
            encoder->m_bits = (unsigned short)(code << encoder->m_freeBits);
        } else if (shift > 0) {
            encoder->m_bits |= code << shift;
            encoder->m_freeBits -= encoder->m_codeBits;
        } else {
            unsigned short word = (unsigned short)(code | encoder->m_bits);
            *output++ = (unsigned short)((word << 8) | (word >> 8));
            encoder->m_bits = 0;
            encoder->m_freeBits = 16;
        }
        if (encoder->m_clear == code) {
            victorLzwResetEncoder(encoder);
        } else if (encoder->m_limit <= ++encoder->m_counter) {
            ++encoder->m_codeBits;
            encoder->m_limit <<= 1;
        }
    }
    encoder->m_outputPosition = (unsigned char*)output;
    return (unsigned char*)output - encoder->m_output;
}

// repfiles98 0x414cac: buffers a code, packing and writing a full buffer.
static void __stdcall victorLzwPutCode(unsigned int code, VictorLzwEncoder* encoder)
{
    *(unsigned short*)encoder->m_outputPosition
        = (unsigned short)code;
    encoder->m_outputPosition += 2;
    if (encoder->m_outputEnd <= encoder->m_outputPosition) {
        victorLzwWrite(victorLzwPack(encoder->m_outputPosition - encoder->m_output, encoder),
                       encoder);
        encoder->m_outputPosition = encoder->m_output;
    }
}

// repfiles98 0x414ce4: empties the code tree.
static void __stdcall victorLzwClearTree(VictorLzwEncoder* encoder)
{
    memset(encoder->m_nodes, 0xff, 0x5000);
    encoder->m_next = encoder->m_first;
}

// repfiles98 0x414d04: adds the current byte behind `code` as the next code.
static void __stdcall victorLzwAddNode(unsigned int code, VictorLzwEncoder* encoder)
{
    if (!encoder->m_hasChild)
        encoder->m_nodes[code].m_child = encoder->m_next;
    else
        encoder->m_nodes[code].m_sibling = encoder->m_next;
    encoder->m_nodes[encoder->m_next].m_suffix = (unsigned char)encoder->m_byte;
    ++encoder->m_next;
}

// repfiles98 0x414d4c: looks the prefix and current byte up; returns the
// string's code when found, else the node to extend.
static unsigned short __stdcall victorLzwFindNode(VictorLzwEncoder* encoder)
{
    unsigned short code = encoder->m_prefix;
    int child;
    encoder->m_found = 0;
    encoder->m_hasChild = 0;
    child = encoder->m_nodes[code].m_child;
    if (child != -1) {
        encoder->m_hasChild = 1;
        code = (unsigned short)child;
        while (encoder->m_nodes[code].m_suffix != encoder->m_byte) {
            int sibling = encoder->m_nodes[code].m_sibling;
            if (sibling == -1)
                return code;
            code = (unsigned short)sibling;
        }
        encoder->m_found = 1;
    }
    return code;
}

// repfiles98 0x414db4: the next byte of the strip, loading rows (BGR to
// RGB) as needed; -1 after the strip's or the image's last row.
static short __stdcall victorLzwNextByte(VictorLzwEncoder* encoder, imgdes* image)
{
    if (encoder->m_rowLeft-- <= 0) {
        if (--encoder->m_rows <= 0 || --encoder->m_stripRows <= 0)
            return (short)0xffff;
        encoder->m_rowLeft = encoder->m_columns * encoder->m_bytesPerPixel;
        encoder->m_rowPosition = encoder->m_row;
        memcpy(encoder->m_rowPosition, encoder->m_pixels, encoder->m_rowLeft);
        encoder->m_pixels -= image->buffwidth;
        if (encoder->m_bytesPerPixel == 3)
            victorSwapRedBlue(encoder->m_rowPosition, encoder->m_columns);
        --encoder->m_rowLeft;
    }
    return *encoder->m_rowPosition++;
}

// repfiles98 0x414e50: the code size and limit of a cleared tree.
static void __stdcall victorLzwResetEncoder(VictorLzwEncoder* encoder)
{
    encoder->m_counter = encoder->m_first;
    encoder->m_codeBits = encoder->m_rootBits + 1;
    encoder->m_limit = encoder->m_initialLimit;
}

// repfiles98 0x414e74: allows LZW (unlockLZW, 0x409fb0, calls it).
void __stdcall victorUnlockLzw(void)
{
    g_victorLzwUnlocked = 1;
}

// repfiles98 0x4062f8: PackBits-codes `count` bytes (TIFF compression
// 32773) in chunks of up to 127, from their runs: single bytes and pairs
// between them collect into literal packets, longer runs become repeat
// packets. Returns the coded length.
int __cdecl victorPackBits(unsigned char* destination, unsigned char* source, int count)
{
    unsigned char runs[128];
    unsigned char* start = destination;
    while (count) {
        int chunk = count < 127 ? count : 127;
        int literal;
        int i;
        int run;
        victorCountRuns(source, runs, chunk);
        literal = 0;
        i = 0;
        run = runs[0];
        while (run) {
            if (run == 1) {
                ++literal;
                if (runs[i + 1] == 1) {
                    ++literal;
                    i += 2;
                    run = runs[i];
                    continue;
                }
                if (runs[i + 1] == 2 && runs[i + 2] == 1) {
                    literal += 2;
                    i += 2;
                    run = runs[i];
                    continue;
                }
                *destination++ = (unsigned char)(literal - 1);
                memcpy(destination, source, literal);
                destination += literal;
                source += literal;
                literal = 0;
            } else {
                if (literal) {
                    *destination++ = (unsigned char)(literal - 1);
                    memcpy(destination, source, literal);
                    destination += literal;
                    source += literal;
                    literal = 0;
                }
                *destination++ = (unsigned char)(1 - run);
                *destination++ = *source;
                source += run;
            }
            run = runs[++i];
        }
        if (literal) {
            *destination++ = (unsigned char)(literal - 1);
            memcpy(destination, source, literal);
            destination += literal;
            source += literal;
        }
        count -= chunk;
    }
    return destination - start;
}

// repfiles98 0x406430 (assembly): the lengths of the runs of equal bytes,
// ended by a zero.
static void __stdcall victorCountRuns(unsigned char* source, unsigned char* runs, int count)
{
    int run = 1;
    unsigned char value = *source++;
    while (--count) {
        unsigned char next = *source++;
        if (next == value) {
            ++run;
        } else {
            *runs++ = (unsigned char)run;
            value = next;
            run = 1;
        }
    }
    *(int*)runs = run;
}

// repfiles98 0x406478: unpacks PackBits packets into `count` bytes;
// returns the coded bytes read.
int __cdecl victorUnpackBits(unsigned char* destination, unsigned char* source, int count)
{
    unsigned char* start = source;
    while (count > 0) {
        int code = *source++;
        int repeat = code & 0x80;
        int length = repeat ? 0x101 - code : code + 1;
        count -= length;
        if (count < 0)
            length += count;
        if (repeat) {
            memset(destination, *source, length);
            ++source;
        } else {
            memcpy(destination, source, length);
            source += length;
        }
        destination += length;
    }
    return source - start;
}
