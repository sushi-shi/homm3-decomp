// Reconstructed Victor TIFF module (Catenary Systems): lock 5 of the
// library's cleanup table (docs/vc6/victor-library.md, "The cleanup table
// and the lock members"). Retail links its data and its lock cleanup only:
// nothing in the images reads or writes TIFF files, so /OPT:REF drops every
// other function below (VC5's /O2 implies /Gy), and with them the string
// literal only they name ("NEW"). The bodies are reconstructed from
// the 1997 Victor build `repfiles98.dll` (addresses below): the module
// (0x410c4c..0x413dd4) and the LZW codecs (0x414304..0x414e7f). The DLLs
// keep the codecs in an object of their own, with the flag that unlocks
// them; retail's .bss has no room for that flag behind the last lock
// member, where the member would stand (docs/vc6/victor-library.md), and
// retail's member count none for the member, so they stand here with
// their caller. The PackBits coder the module calls is pack.c.
// The module's state is .bss (not claimed). Internal names are
// ours where VICDEFS.H gives none.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

// TIFF 6.0 field layouts. The in-memory IFD image keeps the on-disk packing
// (2-byte count, 12-byte entries at 2-byte offsets, next-IFD offset).
#pragma pack(push, 2)
typedef struct VictorTiffEntry {
    unsigned short m_tag;
    unsigned short m_type;
    unsigned long m_count;
    unsigned long m_value;
} VictorTiffEntry;
typedef struct VictorTiffIfd {
    unsigned short m_count;
    VictorTiffEntry m_entries[19];
    unsigned long m_nextIfd;
} VictorTiffIfd;
#pragma pack(pop)
SIZE(VictorTiffIfd, 0xea);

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

// Public TIFF information record from Victor 4.11 VICDEFS.H.
typedef struct {
    unsigned ByteOrder;
    unsigned width, length;
    unsigned BitsPSample;
    unsigned Comp;
    unsigned SamplesPPixel;
    unsigned PhotoInt;
    unsigned PlanarCfg;
    int vbitcount;
} TiffData;

// TIFF .rdata: starts 8-byte aligned behind the JPEG member's tables; the two
// zero bytes after the type sizes are alignment and remain unclaimed.
// TIFF 5.0 field-type byte sizes for types 0..5 (none, BYTE, ASCII, SHORT,
// LONG, RATIONAL).
DATA(0x006440e8) const unsigned char g_victorTiffTypeSizes[6] = {
    0, 1, 1, 2, 4, 8
};
// The page, predictor and color map defaults are 12-byte entries.
// VIC32__.DLL packs them at 0x41d098, 0x41d0a4 and 0x41d0b0.
DATA(0x006440f0) static const VictorTiffEntry g_victorTiffPageTag = { 0x129, 3, 2, 0 };
DATA(0x00644100) static const VictorTiffEntry g_victorTiffPredictorTag = { 0x13d, 3, 1, 1 };
DATA(0x00644110) static const VictorTiffEntry g_victorTiffColormapTag = { 0x140, 3, 0, 0 };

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

typedef struct VictorTiffResolution {
    unsigned m_x, m_y, m_unit;
} VictorTiffResolution;

// VIC32__.DLL separates the three resolution fields at 0x41ea4c
// from the compression choices at 0x41ea58. SAVETIF.C (1991) calls
// the latter comp_list. VC5 aligns each object to eight bytes.
DATA(0x0068d628) VictorTiffResolution g_victorTiffWriteDefaults = { 300, 300, 2 };
DATA(0x0068d638) static unsigned comp_list[] = { 1, 5, 0x8005, 2, 4 };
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
// (0x41eb74). The 36-byte record ends at 0x68d734. SoD keeps the
// "NEW" literal immediately after it (0x8186c4), then the TGA footer.
typedef struct VictorTiffCodecOptions {
    unsigned char m_writeSlackRows[16];
    unsigned char m_writeExtraRows[16];
    VictorTiffCompressionOption m_options[15];
    unsigned char m_readExtraRows[16];
    unsigned char m_readSlackRows[16];
    TiffData m_defaultData;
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
// statics (an explicit zero, see VIC_CRITICAL_SECTION in victor.h).
DATA(0x006ab0c0) static VIC_CRITICAL_SECTION g_victorLock5 = { 0 };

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
//
// The 1991 SAVETIF.C gives the names Cols, Rows, Comp, StripOffAddrs,
// StripCtAddrs, ColMapAddr, ColMapVals, RowsPStrip, Sotype, Sctype and
// MotType. Their VC5 order agrees with SoD. The other names, including
// the TIFF tag name FillOrder, are inferred. See docs/vc6/victor-library.md.
static VictorTiffResolution g_victorTiffResolutionValues;
static unsigned int Cols;
static unsigned int Rows;
static unsigned long g_victorTiffExceptionCode;
static unsigned long g_tiffBitWord;
static int g_tiffBitWordLength;
static VictorTiffBuffer g_victorTiffDataBuffer;
static VictorTiffStrips g_victorTiffStripDirectory;
static unsigned long Comp;
static unsigned short g_victorTiffBitsPerSample;
static int g_victorTiffCodec;
static long StripOffAddrs;
static long StripCtAddrs;
static long ColMapAddr;
static unsigned long ColMapVals;
static unsigned RowsPStrip;
// TIFF PageNumber is a pair of shorts. The in-memory order is the
// reverse of the two values written to the file by victorTiffWriteIfd.
static struct {
    short m_index;
    short m_count;
} g_victorTiffPageData;
static unsigned FillOrder;
static unsigned g_group3Options;
static unsigned int Sotype;
static unsigned int Sctype;
static int MotType;
// The Predictor field, which the LZW decoder reads. The period DLLs keep
// it among the commons (repfiles98 and 4.11 0x41c018, 4.25 0x41f01c): a
// tentative definition of the C original (the 1993 DOS library's savetif.c
// has a communal TIFMark_), which /OPT:REF drops with its readers.
unsigned g_victorTiffPredictor;

// Whether LZW may be used: repfiles98's unlockLZW (0x409fb0, the GIF
// module) sets it through victorUnlockLzw and the codecs refuse
// otherwise. repfiles98 initializes it (0x41ed54, behind the codecs' own
// copy of the T.4 tables): an explicit zero, which VC5 emits into .bss
// behind the lock (retail's four bytes between this member's lock and the
// TGA member).
static int g_victorLzwUnlocked = 0;

int _export WINAPI savetifpage(const char* fname, imgdes* srcimg, int cmprsn, int page);
int _export WINAPI loadtifpage(const char* fname, imgdes* desimg, int page);
int _export WINAPI loadtifpalettepage(const char* fname, RGBQUAD* paltab, int page);
int _export WINAPI tiffinfo(const char* fname, TiffData* tdat);
int _export WINAPI tiffinfopage(const char* fname, TiffData* tdat, int page);
static int victorTiffCopyFile(HFILE destination, HFILE source);
static int victorTiffSetPageCount(long ifdOffset);
static void victorTiffWriteIfd(imgdes* image, long ifdOffset);
static int victorTiffWriteStrips(unsigned char* pixels, imgdes* image,
                                 unsigned int rowBytes);
static int victorTiffAllocateStrips(void);
static int victorTiffScanPages(int* pageCount, int* pages, int maxPages,
                               VictorTiffPageLink* link);
static int victorTiffCodecIndex(int bits, int compression);
static void victorTiffPutBits(unsigned int code, int length);
static void victorTiffWriteG4Row(unsigned char* row, int width,
                                 VictorTiffChanges* changes);
static void victorTiffWriteRleRow(unsigned char* row, int width);
static void victorSwapRedBlue(unsigned char* pixels, int count);
static int victorTiffAllocateChanges(VictorTiffChanges* changes);
static void victorTiffConvertColormap(int toFile, unsigned short* map,
                                      RGBQUAD* palette);
static int victorTiffRunLength(int color, int position, unsigned char* row,
                               int width);
static void victorTiffFindChanges(unsigned char* row, VictorTiffChanges* changes,
                                  int width);
static int victorTiffReadStrips(unsigned char* pixels, imgdes* image,
                                unsigned int rowBytes, TiffData* data);
static int victorTiffSelectCodec(imgdes* image, TiffData* data);
static int victorTiffReadStripTables(void);
static int victorTiffReadInfo(const char* filename, TiffData* data, int page);
static void victorInvertBytes(unsigned char* bytes, short count);
void victorTiffReadG4Row(unsigned char* row, VictorTiffChanges* changes,
                         int width, VictorTiffDecodeTables* tables);
static void victorTiffReadRleRow(unsigned char* row, int width,
                                 VictorTiffDecodeTables* tables, unsigned int y);
static int victorTiffUnpackSamples(unsigned char* destination,
                                   unsigned char* source, unsigned int count,
                                   unsigned int bits, unsigned long mapped);
static void victorTiffFillBuffer(unsigned int rowBytes);
static void victorTiffBuildDecodeTable(unsigned char (*codes)[2],
                                       unsigned char* table, int count, int bits);
static void victorTiffReverseBits(unsigned char* bytes, int count);
static unsigned int victorTiffFillBits(int count);
static unsigned int victorTiffPeekBits(int count);
static void victorTiffSkipEol(int position, VictorTiffChanges* changes);
static void victorTiffReadValues(long offset, unsigned int type,
                                 unsigned long* values, int count);
static int victorTiffReadIfd(TiffData* data, long* next,
                             VictorTiffPageLink* link);
static int victorTiffReadHeader(void);
static void victorTiffEntryOffset(VictorTiffEntry* entry, long* offset,
                                  long position);
static int victorTiffEntryValue(VictorTiffEntry* entry, unsigned* value);
static void victorSwapShorts(void* data, int bytes);
static void victorSwapLongs(void* data, int bytes);
int victorLzwDecode(unsigned char* work, HFILE file, unsigned int columns,
                           unsigned int rows, int stripCount, unsigned char* pixels,
                           imgdes* image, unsigned long* offsets,
                           unsigned long* byteCounts, TiffData* data);
int victorLzwEncode(unsigned char* work, HFILE file, unsigned int columns,
                           unsigned int rows, int stripBytes, unsigned char* pixels,
                           imgdes* image, unsigned long* offsets);
// The PackBits coder (pack.c).
int __cdecl packbits_(unsigned char* destination, unsigned char* source, int count);
int __cdecl unpackbits_(unsigned char* destination, unsigned char* source, int count);

// Victor's set-bit-range helper (onebit.c, repfiles98 0x406198).
void victorSetBits(int offset, unsigned char* row, int count, int limit);

// Retail's library is built without the LZW codecs: both are stubs that
// report success, defined first in the member and expanded into their
// callers (the /Od SoD 3.1 game keeps their bodies at 0x73a380 and
// 0x73a390, ahead of savetif), so a page of an LZW mode allocates and frees
// its work buffer and writes or reads no strips. repfiles98 links its codec
// object instead (0x414304..0x414e7f).
OD_ADDRESS(0x0073a380, 0x3)
int victorLzwEncode(unsigned char* work, HFILE file, unsigned int columns,
                    unsigned int rows, int stripBytes, unsigned char* pixels,
                    imgdes* image, unsigned long* offsets)
{
    return 0;
}

OD_ADDRESS(0x0073a390, 0x3)
int victorLzwDecode(unsigned char* work, HFILE file, unsigned int columns,
                    unsigned int rows, int stripCount, unsigned char* pixels,
                    imgdes* image, unsigned long* offsets,
                    unsigned long* byteCounts, TiffData* data)
{
    return 0;
}

// repfiles98 0x410c4c (exported): writes the image as a single-page file.
OD_ADDRESS(0x0073a3a0, 0x19)
int _export WINAPI savetif(const char* fname, imgdes* srcimg, int cmp)
{
    return savetifpage(fname, srcimg, cmp, -1);
}

// repfiles98 0x410c64 (exported): writes the image area as a file in the
// mode's compression, or, for a page number of zero or more and an existing
// file, appends it as one more page: the file is copied to a temporary
// file (GetTempPathA, GetTempFileNameA), the page is written to the copy,
// the chain and page count are updated and the copy written back.
// Retail bug: a create failure returns with the lock held. An error
// opening, copying or scanning the temporary file can reach the delete
// check with ifdOffset still uninitialized (SoD 0x73a541, 0x73ac4b).
OD_ADDRESS(0x0073a3c0, 0x8e0)
int _export WINAPI savetifpage(const char* fname, imgdes* srcimg, int cmprsn, int page)
{
    OFSTRUCT file;
    OFSTRUCT tempFile;
    char tempPath[MAX_PATH];
    char tempName[MAX_PATH];
    VictorTiffPageLink link;
    long ifdOffset;
    int stripBytes;
    int rowBytes;
    int total;
    unsigned char* pixels;
    HFILE handle = 0;
    HFILE temp = 0;
    int status = checkrange1_(srcimg);
    int bytesPerPixel;
    if (status)
        return status;
    bytesPerPixel = srcimg->bmh->biBitCount >> 3;
    if (cmprsn < 0 || cmprsn > sizeof(comp_list) / sizeof(comp_list[0]) - 1)
        return -9;
    ENTER_CRITICAL_SECTION(g_victorLock5);
    Comp = comp_list[cmprsn];
    g_victorTiffCodec = victorTiffCodecIndex(srcimg->bmh->biBitCount, Comp);
    if (g_victorTiffCodec == -9) {
        status = -9;
        goto unlock;
    }
    if (page >= 0) {
        handle = OpenFile(fname, &file, OF_READWRITE | OF_SHARE_EXCLUSIVE);
        if (handle > 0) {
            int pageCount;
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
            g_victorTiffDataBuffer.m_file = temp;
            link.m_rewrite = 0;
            status = victorTiffScanPages(&pageCount, 0, 0, &link);
            if (status)
                goto close;
            g_victorTiffPageData.m_count = (short)(pageCount + 1);
        }
    }
    if (handle <= 0) {
        handle = OpenFile(fname, &file, OF_CREATE | OF_SHARE_EXCLUSIVE);
        if (handle < 0)
            return -10;
        g_victorTiffDataBuffer.m_file = handle;
        g_victorTiffPageData.m_count = page >= 0;
        _lwrite(handle, (LPCSTR)g_victorTiffHeader, 8);
    }
    g_victorTiffPageData.m_index = (short)page;
    ifdOffset = _llseek(g_victorTiffDataBuffer.m_file, 0, 1);
    Cols = srcimg->endx - srcimg->stx + 1;
    Rows = srcimg->endy - srcimg->sty + 1;
    if (srcimg->bmh->biBitCount == 1)
        rowBytes = (Cols + 7) >> 3;
    else
        rowBytes = Cols * bytesPerPixel;
    total = Rows * rowBytes;
    if (total <= 0x4000) {
        stripBytes = total;
        RowsPStrip = total / rowBytes;
        g_victorTiffStripDirectory.m_count = 1;
    } else {
        RowsPStrip = 0x4000 / rowBytes;
        if ((int)RowsPStrip < 1)
            RowsPStrip = 1;
        stripBytes = RowsPStrip * rowBytes;
        g_victorTiffStripDirectory.m_count = (stripBytes + total - 1) / stripBytes;
    }
    status = victorTiffAllocateStrips();
    if (status)
        goto close;
    ColMapVals = 0;
    if (srcimg->palette && srcimg->bmh->biBitCount == 8 && !(srcimg->imgtype & 1))
        ColMapVals = srcimg->colors * 3;
    _llseek(g_victorTiffDataBuffer.m_file,
            (g_victorTiffStripDirectory.m_count * 2 + 0x44 + ColMapVals) * 4, 1);
    pixels = srcimg->ibuff + ((srcimg->bmh->biBitCount * srcimg->stx) >> 3)
        + srcimg->buffwidth * (srcimg->bmh->biHeight - srcimg->sty - 1);
    if (g_victorTiffCodec != 7 && g_victorTiffCodec != 10) {
        status = victorTiffWriteStrips(pixels, srcimg, rowBytes);
    } else {
        unsigned char* work = (unsigned char*)(calloc(Cols * bytesPerPixel + 0x15000, 1));
        if (!work) {
            status = -14;
        } else {
            status = victorLzwEncode(work, g_victorTiffDataBuffer.m_file, Cols,
                                     Rows, stripBytes, pixels, srcimg,
                                     g_victorTiffStripDirectory.m_offsets);
            free(work);
        }
    }
    if (!status) {
        victorTiffWriteIfd(srcimg, ifdOffset);
        g_victorTiffWriteDefaults.m_y = 300;
        g_victorTiffWriteDefaults.m_x = 300;
        g_victorTiffWriteDefaults.m_unit = 2;
    }
    free(g_victorTiffStripDirectory.m_byteCounts);
    if (!status && ifdOffset != 8) {
        status = victorTiffSetPageCount(ifdOffset);
        if (!status)
            status = victorTiffCopyFile(handle, temp);
    }
close:
    if (temp > 0) {
        _lclose(temp);
        OpenFile(tempFile.szPathName, &tempFile, OF_DELETE);
    }
    _lclose(handle);
    if (status && ifdOffset == 8)
        OpenFile(fname, &file, OF_DELETE);
unlock:
    LEAVE_CRITICAL_SECTION(g_victorLock5);
    return status;
}

// repfiles98 0x4110a8: copies one file over another in 8 KB blocks.
static int victorTiffCopyFile(HFILE destination, HFILE source)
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
        if (count > 0 && _lwrite(destination, (LPCSTR)buffer, count) != count)
            status = -3;
    } while (count == 0x2000 && !status);
    free(buffer);
    return status;
}

// repfiles98 0x411130: links the new IFD behind the file's last page and
// writes the new page count into every page's PageNumber.
static int victorTiffSetPageCount(long ifdOffset)
{
    int pageCount;
    VictorTiffPageLink link;
    int* pages = (int*)(calloc(g_victorTiffPageData.m_count, 4));
    int status;
    if (!pages)
        return -14;
    link.m_nextIfd = ifdOffset;
    link.m_pageCount = g_victorTiffPageData.m_count;
    link.m_rewrite = 1;
    status = victorTiffScanPages(&pageCount, pages, g_victorTiffPageData.m_count, &link);
    free(pages);
    return status;
}

// repfiles98 0x4111a4: writes the strip tables and colour map behind the
// IFD image, fills the template's fields for this image and writes it at
// the IFD's offset; the entry after the last one used holds the next-IFD
// offset, zero.
static void victorTiffWriteIfd(imgdes* image, long ifdOffset)
{
    VictorTiffEntry* entries = g_victorTiffIfdTemplate.m_ifd.m_entries;
    unsigned int i;
    long position;
    unsigned long samples;
    unsigned long bits;
    long offsets;
    long byteCounts;
    unsigned int colormapSize;
    int count;
    for (i = 0; i < (unsigned int)g_victorTiffStripDirectory.m_count; ++i)
        g_victorTiffStripDirectory.m_byteCounts[i]
            = g_victorTiffStripDirectory.m_offsets[i + 1] - g_victorTiffStripDirectory.m_offsets[i];
    position = ifdOffset + 0x110;
    _llseek(g_victorTiffDataBuffer.m_file, position, 0);
    entries[2].m_value = Cols;
    entries[3].m_value = Rows;
    samples = 1;
    bits = image->bmh->biBitCount;
    if (image->bmh->biBitCount == 24) {
        samples = 3;
        bits = ifdOffset + 0xfa;
    }
    entries[4].m_count = samples;
    entries[4].m_value = bits;
    entries[5].m_value = Comp;
    if (image->bmh->biBitCount == 24)
        entries[6].m_value = 2;
    else if (g_victorTiffCodec == 8 || g_victorTiffCodec == 9)
        entries[6].m_value = 0;
    else
        entries[6].m_value = ColMapVals ? 3 : 1;
    entries[7].m_value = ifdOffset + 0x100;
    entries[8].m_count = g_victorTiffStripDirectory.m_count;
    entries[11].m_count = g_victorTiffStripDirectory.m_count;
    if (g_victorTiffStripDirectory.m_count == 1) {
        offsets = g_victorTiffStripDirectory.m_offsets[0];
        byteCounts = g_victorTiffStripDirectory.m_byteCounts[0];
    } else {
        unsigned int size;
        offsets = position;
        size = g_victorTiffStripDirectory.m_count * 4;
        _lwrite(g_victorTiffDataBuffer.m_file,
                (LPCSTR)g_victorTiffStripDirectory.m_offsets, size);
        position += size;
        byteCounts = position;
        _lwrite(g_victorTiffDataBuffer.m_file,
                (LPCSTR)g_victorTiffStripDirectory.m_byteCounts, size);
        position += size;
    }
    entries[8].m_value = offsets;
    entries[11].m_value = byteCounts;
    entries[9].m_value = image->bmh->biBitCount == 24 ? 3 : 1;
    entries[10].m_value = RowsPStrip;
    entries[15].m_value = g_victorTiffWriteDefaults.m_unit;
    entries[12].m_value = ifdOffset + 0xea;
    entries[13].m_value = ifdOffset + 0xf2;
    g_victorTiffIfdTemplate.m_xResolution[0] = g_victorTiffWriteDefaults.m_x;
    g_victorTiffIfdTemplate.m_yResolution[0] = g_victorTiffWriteDefaults.m_y;
    count = 16;
    if (g_victorTiffPageData.m_count > 0) {
        entries[count] = g_victorTiffPageTag;
        entries[count].m_value = ((long)g_victorTiffPageData.m_index << 16)
            | (long)g_victorTiffPageData.m_count;
        ++count;
    }
    if (Comp == victorTiffLzw)
        entries[count++] = g_victorTiffPredictorTag;
    colormapSize = ColMapVals;
    if (image->bmh->biBitCount == 8 && colormapSize) {
        unsigned int size = colormapSize * 2;
        unsigned short* map;
        entries[count] = g_victorTiffColormapTag;
        entries[count].m_count = colormapSize;
        entries[count].m_value = position;
        map = (unsigned short*)(malloc(size));
        if (map) {
            victorTiffConvertColormap(1, map, image->palette);
            _lwrite(g_victorTiffDataBuffer.m_file, (LPCSTR)map, size);
            free(map);
        }
        ++count;
    }
    *(unsigned long*)(&entries[count]) = 0;
    g_victorTiffIfdTemplate.m_ifd.m_count = (unsigned short)count;
    _llseek(g_victorTiffDataBuffer.m_file, ifdOffset, 0);
    _lwrite(g_victorTiffDataBuffer.m_file, (LPCSTR)(&g_victorTiffIfdTemplate),
            0x110);
}

// repfiles98 0x4118bc: one block for the strips' byte counts and, behind
// them, their offsets and the end of the last strip.
static int victorTiffAllocateStrips(void)
{
    int errcode = -14;
    if ((g_victorTiffStripDirectory.m_byteCounts = (unsigned long*)calloc(
            (2 * g_victorTiffStripDirectory.m_count + 1) * sizeof(long), 1)) != NULL) {
        g_victorTiffStripDirectory.m_offsets =
            &g_victorTiffStripDirectory.m_byteCounts[g_victorTiffStripDirectory.m_count];
        errcode = 0;
    }
    return errcode;
}

// repfiles98 0x411a70: the writer's codec for an image depth and a
// compression tag; -9 when the depth's list lacks the tag.
static int victorTiffCodecIndex(int bits, int compression)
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


// repfiles98 0x411474: codes the rows into strips through a 96 KB buffer
// and records each strip's offset. The CCITT bit writer raises the
// exceptions its write errors cause and the Group 4 coder those of an
// overlong row. Both errors end the save.
//
// Write8Tif in the 1991 SAVETIF.C names the return code, scratch row,
// compressed length and row counter rcode, exbuff, cbyts and yy. The
// other local names are inferred from their uses and VC5 frame slots.
OD_ADDRESS(0x0073aca0, 0xa02)
static int victorTiffWriteStrips(unsigned char* pixels, imgdes* image,
                                 unsigned int rowBytes)
{
    int rcode = 0;
    VictorTiffChanges ccitt;
    unsigned char* exbuff;
    int strip_start;
    unsigned int buffsize;
    int cbyts;
    unsigned int yy;
    __try {
        g_victorTiffExceptionCode = 0;
        g_victorTiffDataBuffer.m_position = 0;
        g_victorTiffStripDirectory.m_index = 0;
        ccitt.m_capacity = 0;
        g_victorTiffDataBuffer.m_limit = 0x18000
            - g_victorTiffCodecOptions.m_writeSlackRows[g_victorTiffCodec - 1] * rowBytes;
        buffsize = g_victorTiffCodecOptions.m_writeExtraRows[g_victorTiffCodec - 1] * (rowBytes + 4)
            + 0x18000;
        g_victorTiffDataBuffer.m_data = (unsigned char*)calloc(buffsize, 1);
        if (!g_victorTiffDataBuffer.m_data)
            return -14;
        cbyts = rowBytes;
        if (g_victorTiffCodec == 8 || g_victorTiffCodec == 9) {
            cbyts = 0;
            if (g_victorTiffCodec == 9) {
                rcode = victorTiffAllocateChanges(&ccitt);
                if (rcode == -14)
                    __leave;
            }
        }
        exbuff = g_victorTiffDataBuffer.m_data + 0x18000;
        for (yy = 0; yy < Rows; ++yy) {
            strip_start = yy % RowsPStrip == 0;
            if (strip_start == 1 || g_victorTiffDataBuffer.m_position >= g_victorTiffDataBuffer.m_limit) {
                if (strip_start == 1 && g_victorTiffCodec == 9) {
                    if (g_victorTiffStripDirectory.m_index) {
                        victorTiffPutBits(0x1001, 24);
                        victorTiffPutBits(0, 7);
                    }
                    g_tiffBitWord = 0;
                    g_tiffBitWordLength = 0;
                    ccitt.m_reference[0] = Cols;
                    ccitt.m_referenceCount = 1;
                }
                if (_lwrite(g_victorTiffDataBuffer.m_file,
                            (LPCSTR)g_victorTiffDataBuffer.m_data,
                            g_victorTiffDataBuffer.m_position)
                    != g_victorTiffDataBuffer.m_position) {
                    rcode = -3;
                    __leave;
                }
                if (strip_start == 1)
                    g_victorTiffStripDirectory.m_offsets[g_victorTiffStripDirectory.m_index++]
                        = _llseek(g_victorTiffDataBuffer.m_file, 0, 1);
                g_victorTiffDataBuffer.m_position = 0;
            }
            if (g_victorTiffCodec == 3) {
                memcpy(g_victorTiffDataBuffer.m_data + g_victorTiffDataBuffer.m_position,
                       pixels, rowBytes);
            } else if (g_victorTiffCodec == 4) {
                memcpy(g_victorTiffDataBuffer.m_data + g_victorTiffDataBuffer.m_position,
                       pixels, rowBytes);
                victorSwapRedBlue(g_victorTiffDataBuffer.m_data + g_victorTiffDataBuffer.m_position,
                                  Cols);
            } else if (g_victorTiffCodec == 6) {
                memcpy(exbuff, pixels, rowBytes);
                cbyts = packbits_(g_victorTiffDataBuffer.m_data + g_victorTiffDataBuffer.m_position,
                                   exbuff, rowBytes);
            } else {
                Align1bppBits_(exbuff, pixels, image->stx, Cols);
                if (g_victorTiffCodec == 5)
                    cbyts = packbits_(g_victorTiffDataBuffer.m_data + g_victorTiffDataBuffer.m_position,
                                       exbuff, rowBytes);
                else if (g_victorTiffCodec == 8)
                    victorTiffWriteRleRow(exbuff, Cols);
                else if (g_victorTiffCodec == 9)
                    victorTiffWriteG4Row(exbuff, Cols, &ccitt);
                else
                    memcpy(g_victorTiffDataBuffer.m_data + g_victorTiffDataBuffer.m_position,
                           exbuff, rowBytes);
            }
            pixels -= image->buffwidth;
            g_victorTiffDataBuffer.m_position += cbyts;
        }
        if (g_victorTiffCodec == 9) {
            victorTiffPutBits(0x1001, 24);
            victorTiffPutBits(0, 7);
        }
        if (g_victorTiffDataBuffer.m_position) {
            if (_lwrite(g_victorTiffDataBuffer.m_file,
                        (LPCSTR)g_victorTiffDataBuffer.m_data,
                        g_victorTiffDataBuffer.m_position)
                != g_victorTiffDataBuffer.m_position)
                rcode = -3;
            else
                g_victorTiffStripDirectory.m_offsets[g_victorTiffStripDirectory.m_index]
                    = _llseek(g_victorTiffDataBuffer.m_file, 0, 1);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_victorTiffExceptionCode = GetExceptionCode();
        rcode = -3;
        if (g_victorTiffExceptionCode == 0xe0000063)
            rcode = -44;
    }
    if (ccitt.m_capacity)
        free(ccitt.m_reference);
    free(g_victorTiffDataBuffer.m_data);
    return rcode;
}

// Emit the T.4 makeup codes and the terminating code. Both callers
// pass a local run length, consumed down to the last 0 to 63 pixels.
// The 4.11 DLL expands this loop in the two separate row writers at
// 0x411a11 and 0x411b2d. SoD expands both in the strip writer. A
// function leaves a separate run writer and expands FindChanges.
// Both row encoders keep the working variables in the function scope.
// Their slots interleave with the row indices in the inlined SEH frame.
#define VICTOR_TIFF_RUN_VARS \
    int terminating, makeUpIndex; \
    unsigned char (*codetable)[2]; \
    unsigned char* codeEntry
#define VICTOR_TIFF_PUT_RUN(color, length) do { \
    terminating = 0; \
    codetable = (color) == 1 \
        ? g_victorCcittWhiteCodes : g_victorCcittBlackCodes; \
    do { \
        if ((length) >= 2560) { \
            codeEntry = codetable[103]; \
            (length) -= 2560; \
        } else if ((length) >= 64) { \
            makeUpIndex = ((length) - 64) / 64; \
            codeEntry = codetable[64 + makeUpIndex]; \
            (length) += (-1 - makeUpIndex) * 64; \
        } else { \
            codeEntry = codetable[(length)]; \
            terminating = 1; \
        } \
        victorTiffPutBits(codeEntry[0], codeEntry[1]); \
    } while (!terminating); \
} while (0)

// repfiles98 0x411b74: codes one row in T.6 (Group 4) two-dimensional
// modes against the previous row's changing elements, then makes this
// row's the reference.
static void victorTiffWriteG4Row(unsigned char* row, int width,
                                 VictorTiffChanges* changes)
{
    VICTOR_TIFF_RUN_VARS;
    int refwhite, refblack, rowwhite, rowblack;
    int diff;
    int iref, icur;
    int runColor, runLength;
    int a0, a1, a2, b1, b2;
    int repeatCount;
    victorTiffFindChanges(row, changes, width);
    rowwhite = 0;
    refwhite = 0;
    rowblack = 1;
    refblack = 1;
    runColor = 1;
    a0 = -1;
    while (a0 < width) {
        a2 = Cols;
        a1 = a2;
        b2 = a2;
        b1 = a2;
        if (runColor == 1) {
            iref = refwhite;
            icur = rowwhite;
        } else {
            iref = refblack;
            icur = rowblack;
        }
        for (; iref < changes->m_referenceCount; iref += 2) {
            if (a0 < changes->m_reference[iref]) {
                b1 = changes->m_reference[iref];
                if (iref + 1 < changes->m_referenceCount)
                    b2 = changes->m_reference[iref + 1];
                break;
            }
        }
        for (; icur < changes->m_currentCount; icur += 2) {
            if (a0 < changes->m_current[icur]) {
                a1 = changes->m_current[icur];
                if (icur + 1 < changes->m_currentCount)
                    a2 = changes->m_current[icur + 1];
                break;
            }
        }
        if (runColor == 1) {
            refwhite = iref;
            rowwhite = icur;
        } else {
            refblack = iref;
            rowblack = icur;
        }
        if (b2 >= a1) {
            diff = b1 - a1;
            if (diff >= -3 && diff <= 3) {
                victorTiffPutBits(g_victorCcittModeCodes[diff + 3][0],
                                  g_victorCcittModeCodes[diff + 3][1]);
                a0 = a1;
                runColor ^= 1;
            } else {
                victorTiffPutBits(g_victorCcittModeCodes[8][0], g_victorCcittModeCodes[8][1]);
                repeatCount = 2;
                runLength = a1 - a0;
                if (a0 == -1)
                    --runLength;
                do {
                    VICTOR_TIFF_PUT_RUN(runColor, runLength);
                    runColor ^= 1;
                    runLength = a2 - a1;
                } while (--repeatCount > 0);
                a0 = a2;
            }
        } else {
            victorTiffPutBits(g_victorCcittModeCodes[7][0], g_victorCcittModeCodes[7][1]);
            a0 = b2;
        }
    }
    memcpy(changes->m_reference, changes->m_current, changes->m_currentCount * 4);
    changes->m_referenceCount = changes->m_currentCount;
}

// repfiles98 0x411dc4: codes one row in T.4 one-dimensional runs
// (alternating from white) and pads the stream to a byte.
static void victorTiffWriteRleRow(unsigned char* row, int width)
{
    int position = 0;
    int runColor, runLength;
    VICTOR_TIFF_RUN_VARS;
    g_tiffBitWord = 0;
    g_tiffBitWordLength = 0;
    runColor = 1;
    while (position < width) {
        runLength = victorTiffRunLength(runColor, position, row, width);
        position += runLength;
        VICTOR_TIFF_PUT_RUN(runColor, runLength);
        runColor ^= 1;
    }
    victorTiffPutBits(0, 7);
}

#undef VICTOR_TIFF_PUT_RUN
#undef VICTOR_TIFF_RUN_VARS

// repfiles98 0x411ebc: the two changing-element lists of a Group 4 coder,
// one row wide (at most 8192), the reference row all white.
static int victorTiffAllocateChanges(VictorTiffChanges* changes)
{
    changes->m_capacity = Cols + 1;
    if (changes->m_capacity > 0x2000)
        changes->m_capacity = 0x2000;
    changes->m_reference = (int*)(malloc(changes->m_capacity * 8));
    if (!changes->m_reference)
        return -14;
    changes->m_current = changes->m_reference + changes->m_capacity;
    changes->m_reference[0] = Cols;
    changes->m_referenceCount = 1;
    return 0;
}

// repfiles98 0x411abc: appends the code's low `length` bits to the CCITT
// bit stream, flushing whole bytes into the buffer and the buffer to the
// file; a failed write raises 0x27.
OD_ADDRESS(0x0073b6b0, 0xb4)
static void victorTiffPutBits(unsigned int code, int length)
{
    unsigned long bits;
    int count;
    if (!length)
        return;
    bits = ((1 << length) - 1) & code;
    count = length + g_tiffBitWordLength;
    bits <<= 32 - count;
    bits |= g_tiffBitWord;
    while (count >= 8) {
        if (g_victorTiffDataBuffer.m_position >= 0x17ff0) {
            if (_lwrite(g_victorTiffDataBuffer.m_file,
                        (LPCSTR)g_victorTiffDataBuffer.m_data,
                        g_victorTiffDataBuffer.m_position)
                != g_victorTiffDataBuffer.m_position)
                RaiseException(0x27, 0, 0, 0);
            g_victorTiffDataBuffer.m_position = 0;
        }
        g_victorTiffDataBuffer.m_data[g_victorTiffDataBuffer.m_position++]
            = (unsigned char)(bits >> 24);
        bits <<= 8;
        count -= 8;
    }
    g_tiffBitWord = bits;
    g_tiffBitWordLength = count;
}


// repfiles98 0x41203c (assembly): the length of the run of `color` bits
// (1 white) from `position` in a row of `width` bits: the bits of the
// first byte, whole bytes, then the bits of the last.
OD_ADDRESS(0x0073b770, 0xb6)
static int victorTiffRunLength(int color, int position, unsigned char* row,
                               int width)
{
    int run;
    __asm {
        xor esi, esi
        mov ebx, width
        mov eax, position
        mov ecx, eax
        sub ebx, eax
        mov edi, row
        shr eax, 3
        add edi, eax
        and ecx, 7
        mov edx, 8
        sub edx, ecx
        cmp ebx, edx
        jge clipped
        mov edx, ebx
    clipped:
        cmp edx, 8
        jge whole
        mov cx, word ptr position
        and cl, 7
        mov ch, 0x80
        shr ch, cl
        cmp byte ptr color, 0
        jne blackBits
    whiteBits:
        dec edx
        jl firstDone
        test byte ptr [edi], ch
        jne firstDone
        inc esi
        shr ch, 1
        jmp whiteBits
    blackBits:
        dec edx
        jl firstDone
        test byte ptr [edi], ch
        je firstDone
        inc esi
        shr ch, 1
        jmp blackBits
    firstDone:
        sub ebx, esi
        inc edi
    whole:
        cmp edx, -1
        je bytes
        cmp edx, 8
        jne done
    bytes:
        mov ecx, ebx
        shr ecx, 3
        xor dl, dl
        cmp byte ptr color, 0
        je nextByte
        mov dl, 0xff
    nextByte:
        dec ecx
        jl tail
        cmp byte ptr [edi], dl
        jne tail
        add esi, 8
        sub ebx, 8
        inc edi
        jmp nextByte
    tail:
        or ebx, ebx
        je done
        mov ch, 0x80
        cmp byte ptr color, 0
        jne blackTail
    whiteTail:
        dec ebx
        jl done
        test byte ptr [edi], ch
        jne done
        inc esi
        shr ch, 1
        jmp whiteTail
    blackTail:
        dec ebx
        jl done
        test byte ptr [edi], ch
        je done
        inc esi
        shr ch, 1
        jmp blackTail
    }
done:
    __asm mov run, esi
    return run;
}

// repfiles98 0x412108: lists the row's changing elements, the positions
// where each run ends, from white; an overlong list raises 0xe0000063.
OD_ADDRESS(0x0073b830, 0x63)
static void victorTiffFindChanges(unsigned char* row, VictorTiffChanges* changes,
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
OD_ADDRESS(0x0073b8a0, 0x14)
int _export WINAPI loadtif(const char* fname, imgdes* desimg)
{
    return loadtifpage(fname, desimg, -1);
}

// repfiles98 0x412178 (exported): reads a page (-1 the first) into the
// image area, and its colour map, if any, into the image's palette.
OD_ADDRESS(0x0073b8c0, 0x44d)
int _export WINAPI loadtifpage(const char* fname, imgdes* desimg, int page)
{
    TiffData data;
    OFSTRUCT file;
    unsigned char* work;
    unsigned char* pixels;
    unsigned offset;
    int status = checkrange1_(desimg);
    unsigned int rowBytes;
    if (status)
        return status;
    ENTER_CRITICAL_SECTION(g_victorLock5);
    memset(&g_victorTiffDataBuffer, 0, sizeof(g_victorTiffDataBuffer));
    memset(&g_victorTiffStripDirectory, 0, sizeof(g_victorTiffStripDirectory));
    if ((status = victorTiffReadInfo(fname, &data, page)) == 0) {
        if ((g_victorTiffDataBuffer.m_file = OpenFile(fname, &file, OF_SHARE_DENY_WRITE)) < 0) {
            status = -4;
        } else {
            Rows = desimg->endy - desimg->sty + 1;
            if (Rows > data.length)
                Rows = data.length;
            Cols = desimg->endx - desimg->stx + 1;
            if (Cols > data.width)
                Cols = data.width;
            offset = (desimg->bmh->biBitCount * desimg->stx >> 3)
                + (desimg->bmh->biHeight - desimg->sty - 1) * desimg->buffwidth;
            pixels = desimg->ibuff + offset;
            if ((status = victorTiffReadStripTables()) != 0)
                goto closeTiff;
            if ((status = victorTiffSelectCodec(desimg, &data)) == 0) {
                rowBytes = (data.width * data.SamplesPPixel * data.BitsPSample + 7) >> 3;
                if (g_victorTiffCodec != 7 && g_victorTiffCodec != 10) {
                    status = victorTiffReadStrips(pixels, desimg, rowBytes, &data);
                } else {
                    unsigned bytesPerPixel = desimg->bmh->biBitCount >> 3;
                    if ((work = (unsigned char*)malloc(bytesPerPixel * data.width + 0x23000)) == NULL)
                        status = -14;
                    else {
                        status = victorLzwDecode(work, g_victorTiffDataBuffer.m_file,
                                                 Cols, Rows,
                                                 g_victorTiffStripDirectory.m_count, pixels, desimg,
                                                 g_victorTiffStripDirectory.m_offsets,
                                                 g_victorTiffStripDirectory.m_byteCounts, &data);
                        free(work);
                    }
                }
            }
            free(g_victorTiffStripDirectory.m_byteCounts);
closeTiff:
            _lclose(g_victorTiffDataBuffer.m_file);
        }
    }
    LEAVE_CRITICAL_SECTION(g_victorLock5);
    // SoD 0x73bcbc also sets up the palette for BAD_TIFF (VICDEFS.H).
    if (!status || status == -6) {
        desimg->colors = desimg->palette ? loadtifpalettepage(fname, desimg->palette, page) : 0;
        desimg->imgtype &= ~1;
        if (!desimg->colors)
            CreateDefaultPalette_(desimg);
        if (desimg->hBitmap)
            updatebitmapcolortable(desimg);
    }
    return status;
}

// repfiles98 0x412914: the reader's codec for the page: by its depth and
// compression tag, Group 3 when the T4Options select one-dimensional
// coding, LZW only with no or horizontal prediction and RGB only as
// contiguous three-sample pixels. Returns 0, the codec's error, or -26 for
// a palette image that cannot take the file's depth.
static int victorTiffSelectCodec(imgdes* image, TiffData* data)
{
    VictorTiffCompressionOption* option = 0;
    g_victorTiffCodec = -6;
    if (StripOffAddrs) {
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
            if (option->m_compression == (int)data->Comp) {
                g_victorTiffCodec = option->m_option;
                break;
            }
        }
    }
    if (data->Comp == 3 && !(g_group3Options & 2))
        g_victorTiffCodec = 12;
    if (((g_victorTiffCodec == 7 || g_victorTiffCodec == 10)
         && g_victorTiffPredictor != 1 && g_victorTiffPredictor != 2)
        || ((g_victorTiffCodec == 4 || g_victorTiffCodec == 10)
            && (data->SamplesPPixel != 3 || data->PhotoInt != 2 || data->PlanarCfg != 1)))
        g_victorTiffCodec = -9;
    if (g_victorTiffCodec >= 1 && g_victorTiffCodec <= 12) {
        if (image->bmh->biBitCount != g_victorTiffBitsPerSample && image->bmh->biBitCount == 8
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
    int i, rcode;
    long here, end;
    if ((rcode = victorTiffAllocateStrips()) == 0) {
        here = _llseek(g_victorTiffDataBuffer.m_file, 0, 1);
        end = _llseek(g_victorTiffDataBuffer.m_file, 0, 2);
        _llseek(g_victorTiffDataBuffer.m_file, here, 0);
        victorTiffReadValues(StripOffAddrs, Sotype,
                             g_victorTiffStripDirectory.m_offsets, g_victorTiffStripDirectory.m_count);
        if (StripCtAddrs)
            victorTiffReadValues(StripCtAddrs,
                                 Sctype,
                                 g_victorTiffStripDirectory.m_byteCounts, g_victorTiffStripDirectory.m_count);
        if (g_victorTiffStripDirectory.m_count == 1 || !StripCtAddrs
            || g_victorTiffStripDirectory.m_byteCounts[0] > (unsigned long)end) {
            for (i = 0; i < g_victorTiffStripDirectory.m_count - 1; ++i)
                g_victorTiffStripDirectory.m_byteCounts[i]
                    = g_victorTiffStripDirectory.m_offsets[i + 1] - g_victorTiffStripDirectory.m_offsets[i];
            g_victorTiffStripDirectory.m_byteCounts[i] = end - g_victorTiffStripDirectory.m_offsets[i];
        }
    }
    return rcode;
}

// repfiles98 0x4124ec: decodes the strips row by row through a 96 KB
// buffer into the image: bilevel rows (raw, PackBits, CCITT) through the
// bit insertion, inverted when the file's photometric interpretation
// differs from the codec's, the others copied. Read errors and overlong
// Group 4 rows raise exceptions that end the load.
//
// The older SAVETIF.C supplies rcode, cbyts, yy and exbuff. The rest
// of the local names are inferred from the operations and SEH slots.
OD_ADDRESS(0x0073bd10, 0x7c0)
static int victorTiffReadStrips(unsigned char* pixels, imgdes* image,
                                unsigned int rowBytes, TiffData* data)
{
    int rcode = 0;
    VictorTiffChanges ccitt;
    unsigned int photoValue = 1;
    VictorTiffDecodeTables lutables;
    unsigned char* row;
    unsigned char* exbuff;
    unsigned int buffsize;
    unsigned int stride;
    unsigned int cbyts;
    unsigned int yy;
    unsigned int pixbytes;
    __try {
        ccitt.m_capacity = g_tiffBitWordLength = g_victorTiffExceptionCode = 0;
        pixbytes = (image->bmh->biBitCount >> 3) * Cols;
        stride = rowBytes + 4;
        buffsize = g_victorTiffCodecOptions.m_readExtraRows[g_victorTiffCodec - 1] * stride
            + 0x18000;
        if (g_victorTiffCodec == 8 || g_victorTiffCodec == 9 || g_victorTiffCodec == 12)
            buffsize += 0x4080;
        if ((g_victorTiffDataBuffer.m_data = (unsigned char*)calloc(buffsize, 1)) == NULL)
            return -14;
        row = g_victorTiffDataBuffer.m_data + 0x18000;
        exbuff = g_victorTiffDataBuffer.m_data + stride + 0x18000;
        cbyts = rowBytes;
        if (g_victorTiffCodec == 8 || g_victorTiffCodec == 9 || g_victorTiffCodec == 12) {
            photoValue = cbyts = 0;
            lutables.m_white = exbuff;
            lutables.m_black = g_victorTiffDataBuffer.m_data + stride + 0x1a000;
            victorTiffBuildDecodeTable(g_victorCcittWhiteCodes, lutables.m_white, 104, 13);
            victorTiffBuildDecodeTable(g_victorCcittBlackCodes, lutables.m_black, 104, 13);
            if (g_victorTiffCodec == 9) {
                lutables.m_mode = g_victorTiffDataBuffer.m_data + stride + 0x1c000;
                victorTiffBuildDecodeTable(g_victorCcittModeCodes, lutables.m_mode, 9, 7);
                rcode = victorTiffAllocateChanges(&ccitt);
                if (rcode)
                    goto cleanup;
            }
        }
        for (yy = 0; yy < Rows; ++yy) {
            if (g_victorTiffDataBuffer.m_position >= g_victorTiffDataBuffer.m_limit)
                victorTiffFillBuffer(rowBytes);
            switch (g_victorTiffCodec) {
            case 4:
                victorSwapRedBlue(g_victorTiffDataBuffer.m_data + g_victorTiffDataBuffer.m_position,
                                  Cols);
                // fall through
            case 3:
                memcpy(pixels, g_victorTiffDataBuffer.m_data + g_victorTiffDataBuffer.m_position,
                       pixbytes);
                break;
            case 6:
            case 11:
                cbyts = unpackbits_(row, g_victorTiffDataBuffer.m_data + g_victorTiffDataBuffer.m_position,
                                     rowBytes);
                if (g_victorTiffCodec == 11) {
                    memcpy(exbuff, row, rowBytes);
                    victorTiffUnpackSamples(row, exbuff, rowBytes, g_victorTiffBitsPerSample,
                                            ColMapVals);
                }
                memcpy(pixels, row, pixbytes);
                break;
            case 8:
            case 12:
                victorTiffReadRleRow(row, data->width, &lutables, yy);
                goto storeBits;
            case 9:
                victorTiffReadG4Row(row, &ccitt, data->width, &lutables);
                goto storeBits;
            case 5:
                cbyts = unpackbits_(row, g_victorTiffDataBuffer.m_data + g_victorTiffDataBuffer.m_position,
                                     rowBytes);
                goto storeBits;
            case 1:
                memcpy(row, g_victorTiffDataBuffer.m_data + g_victorTiffDataBuffer.m_position, rowBytes);
            storeBits:
                if (data->PhotoInt != photoValue)
                    victorInvertBytes(row, (short)rowBytes);
                Store1bppBits_(pixels, row, image->stx, Cols);
                break;
            case 2:
                cbyts = victorTiffUnpackSamples(row,
                    g_victorTiffDataBuffer.m_data + g_victorTiffDataBuffer.m_position, rowBytes,
                    g_victorTiffBitsPerSample, ColMapVals);
                memcpy(pixels, row, pixbytes);
                break;
            }
            g_victorTiffDataBuffer.m_position += cbyts;
            pixels -= image->buffwidth;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        unsigned int exceptionCode = GetExceptionCode();
        rcode = -6;
        if (exceptionCode == 0xe0000063)
            rcode = -44;
    }
cleanup:
    if (ccitt.m_capacity)
        free(ccitt.m_reference);
    free(g_victorTiffDataBuffer.m_data);
    return rcode;
}

// Pick the table for this color once, then accumulate the makeup codes
// until a terminating code supplies the last 0 to 63 pixels.
// The Group 3 row's SEH slots interleave this lookup with its own EOL
// and position variables. Group 4 also uses bitval for the mode code.
#define VICTOR_TIFF_DECODE_VARS \
    unsigned char* lut; \
    unsigned char (*codeset)[2]; \
    int entry, codelength
#define VICTOR_TIFF_GET_RUN(tables, color, bitval, run) do { \
    (run) = 0; \
    if ((color) == 0) { \
        lut = (tables)->m_black; \
        codeset = g_victorCcittBlackCodes; \
    } else { \
        lut = (tables)->m_white; \
        codeset = g_victorCcittWhiteCodes; \
    } \
    for (;;) { \
        (bitval) = victorTiffPeekBits(13); \
        entry = lut[(bitval)]; \
        codelength = codeset[entry][1]; \
        g_tiffBitWordLength -= codelength; \
        if (entry < 64) { \
            (run) += entry; \
            break; \
        } \
        (run) += (entry - 63) << 6; \
    } \
} while (0)

// repfiles98 0x412f44: decodes one T.4 one-dimensional row (CCITT RLE,
// byte-aligned, or Group 3 behind its EOL), setting the white runs.
static void victorTiffReadRleRow(unsigned char* row, int width,
                                 VictorTiffDecodeTables* tables, unsigned int y)
{
    int run;
    VICTOR_TIFF_DECODE_VARS;
    int linepos = 0;
    int color, eolbits, code;
    unsigned int bitval;
    memset(row, 0, (width + 7) / 8);
    color = 1;
    if (g_victorTiffCodec == 12) {
        for (;;) {
            eolbits = 12;
            if (g_group3Options == 4)
                eolbits = ((g_tiffBitWordLength + 4) & 7) + 12;
            code = victorTiffPeekBits(eolbits) & 0xfff;
            if (code > 1)
                break;
            if (code == 0)
                --g_tiffBitWordLength;
            else
                g_tiffBitWordLength -= eolbits;
        }
        if (y != 0 && y % RowsPStrip == 0)
            g_tiffBitWordLength &= 0xfff8;
    }
    while (linepos < width) {
        VICTOR_TIFF_GET_RUN(tables, color, bitval, run);
        if (color != 0)
            victorSetBits(linepos, row, run, width);
        linepos += run;
        color ^= 1;
    }
    if (g_victorTiffCodec == 8)
        g_tiffBitWordLength &= 0xfff8;
}

// The next `count` bits of the CCITT stream, read ahead as needed; the
// row decoders expand it.
static unsigned int victorTiffPeekBits(int count)
{
    return g_tiffBitWordLength >= count
        ? (g_tiffBitWord >> (g_tiffBitWordLength - count)) & ((1 << count) - 1)
        : victorTiffFillBits(count);
}

// repfiles98 0x4132b0: fills a decoding table: every `bits`-bit value that
// starts with a code word maps to the word's index.
static void victorTiffBuildDecodeTable(unsigned char (*codes)[2],
                                       unsigned char* table, int count, int bits)
{
    int i, offset, length;
    for (i = 0; i < count; ++i) {
        offset = codes[i][0] << (bits - codes[i][1]);
        length = 1 << (bits - codes[i][1]);
        memset(table + offset, i, length);
    }
}

// repfiles98 0x4133a8: skips an EOL (only valid before a row's first
// element; otherwise raises 0xe0000060), the fill to a byte and any zero
// bytes, and makes the reference row white.
static void victorTiffSkipEol(int position, VictorTiffChanges* changes)
{
    g_tiffBitWordLength -= 7;
    if (victorTiffPeekBits(17) != 0x1001 || position != -1)
        RaiseException(0xe0000060, 0, 0, 0);
    g_tiffBitWordLength -= 17;
    g_tiffBitWordLength &= 0xfff8;
    while (!victorTiffPeekBits(8))
        g_tiffBitWordLength -= 8;
    changes->m_reference[0] = Cols;
    changes->m_referenceCount = 1;
}

// repfiles98 0x413154: keeps the unread bytes and fills the rest of the
// buffer from the strips in turn, applying the fill order; a failed read
// raises 0xe0000061 and eight empty reads 0xe0000062.
OD_ADDRESS(0x0073c4d0, 0x159)
static void victorTiffFillBuffer(unsigned int rowBytes)
{
    int space, read;
    int kept;
    int limit;
    kept = g_victorTiffDataBuffer.m_filled - g_victorTiffDataBuffer.m_position;
    kept = kept < 0 ? 0 : kept;
    memcpy(g_victorTiffDataBuffer.m_data, g_victorTiffDataBuffer.m_data + g_victorTiffDataBuffer.m_position,
           kept);
    space = 0x18000 - kept;
    if (!g_victorTiffStripDirectory.m_left && g_victorTiffStripDirectory.m_index < g_victorTiffStripDirectory.m_count) {
        g_victorTiffStripDirectory.m_left = g_victorTiffStripDirectory.m_byteCounts[g_victorTiffStripDirectory.m_index];
        if (_llseek(g_victorTiffDataBuffer.m_file,
                    g_victorTiffStripDirectory.m_offsets[g_victorTiffStripDirectory.m_index], 0)
            != -1)
            ++g_victorTiffStripDirectory.m_index;
    }
    if (g_victorTiffStripDirectory.m_left - space >= 0) {
        g_victorTiffStripDirectory.m_left -= space;
    } else {
        space = g_victorTiffStripDirectory.m_left;
        g_victorTiffStripDirectory.m_left = 0;
    }
    read = _lread(g_victorTiffDataBuffer.m_file, g_victorTiffDataBuffer.m_data + kept, space);
    if (read == -1)
        RaiseException(0xe0000061, 0, 0, 0);
    g_victorTiffDataBuffer.m_filled = read + kept;
    if (!g_victorTiffDataBuffer.m_filled && ++g_victorTiffDataBuffer.m_emptyReads >= 8)
        RaiseException(0xe0000062, 0, 0, 0);
    if (FillOrder == 2)
        victorTiffReverseBits(g_victorTiffDataBuffer.m_data + kept, read);
    limit = g_victorTiffDataBuffer.m_filled
        - g_victorTiffCodecOptions.m_readSlackRows[g_victorTiffCodec - 1] * rowBytes;
    if (limit <= 0)
        g_victorTiffDataBuffer.m_limit = g_victorTiffDataBuffer.m_filled;
    else
        g_victorTiffDataBuffer.m_limit = limit;
    g_victorTiffDataBuffer.m_position = 0;
}

// repfiles98 0x413308 (assembly): reverses the bit order of each byte (fill
// order 2).
OD_ADDRESS(0x0073c630, 0x35)
static void victorTiffReverseBits(unsigned char* bytes, int count)
{
    __asm {
        mov ebx, bytes
    nextByte:
        dec count
        jl finished
        mov ah, [ebx]
        or ah, ah
        je keep
        cmp ah, 0ffh
        je keep
        xor al, al
        mov cx, 180h
    nextBit:
        test ah, cl
        je clear
        or al, ch
    clear:
        shl ch, 1
        shr cl, 1
        jne nextBit
        mov [ebx], al
    keep:
        inc ebx
        jmp nextByte
    }
finished:
    ;
}

// repfiles98 0x41333c: tops the bit accumulator up to more than 24 bits and
// returns its next `count`.
OD_ADDRESS(0x0073c670, 0x76)
static unsigned int victorTiffFillBits(int count)
{
    do {
        if (g_victorTiffDataBuffer.m_position >= g_victorTiffDataBuffer.m_limit)
            victorTiffFillBuffer(0x20);
        g_tiffBitWord <<= 8;
        g_tiffBitWord |= g_victorTiffDataBuffer.m_data[g_victorTiffDataBuffer.m_position++];
        g_tiffBitWordLength += 8;
    } while (g_tiffBitWordLength <= 24);
    return (g_tiffBitWord >> (g_tiffBitWordLength - count)) & ((1 << count) - 1);
}

// repfiles98 0x412c84: decodes one T.6 (Group 4) row against the reference
// row's changing elements, setting the white runs; an EOL ends the strip's
// rows and resets the reference. Overlong rows raise 0xe0000063.
OD_ADDRESS(0x0073c6f0, 0x4e4)
void victorTiffReadG4Row(unsigned char* row, VictorTiffChanges* changes,
                         int width, VictorTiffDecodeTables* tables)
{
    unsigned int bitval;
    int run;
    VICTOR_TIFF_DECODE_VARS;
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
        int mode;
        bitval = victorTiffPeekBits(7);
        if (!bitval) {
            victorTiffSkipEol(a0, changes);
            continue;
        }
        mode = tables->m_mode[bitval];
        g_tiffBitWordLength -= g_victorCcittModeCodes[mode][1];
        if (mode == 8) {
            int runs = 2;
            do {
                VICTOR_TIFF_GET_RUN(tables, color, bitval, run);
                if (color)
                    victorSetBits(position, row, run, width);
                position += run;
                if (count >= changes->m_capacity)
                    RaiseException(0xe0000063, 0, 0, 0);
                changes->m_current[count++] = position;
                color ^= 1;
            } while (--runs);
            a0 = position;
        } else {
            int b1 = Cols;
            int reference = color == 1 ? referenceWhite : referenceBlack;
            for (; reference < changes->m_referenceCount; reference += 2) {
                if (a0 < changes->m_reference[reference]) {
                    b1 = changes->m_reference[reference];
                    break;
                }
            }
            if (color == 1)
                referenceWhite = reference;
            else
                referenceBlack = reference;
            if (mode == 7) {
                int b2;
                if (reference + 1 < changes->m_referenceCount)
                    b2 = changes->m_reference[reference + 1];
                else
                    b2 = Cols;
                run = b2 - position;
                if (color)
                    victorSetBits(position, row, run, width);
                a0 = b2;
            } else {
                a0 = b1 - mode + 3;
                run = a0 - position;
                if (color)
                    victorSetBits(position, row, run, width);
                if (count >= changes->m_capacity)
                    RaiseException(0xe0000063, 0, 0, 0);
                changes->m_current[count++] = position + run;
                color ^= 1;
            }
        }
        position = a0;
    }
    memcpy(changes->m_reference, changes->m_current, count * 4);
    changes->m_referenceCount = count;
}

#undef VICTOR_TIFF_GET_RUN
#undef VICTOR_TIFF_DECODE_VARS

// repfiles98 0x413510 (exported): the resolution of the next save (each
// value below 32768, the unit 1 to 3).
OD_ADDRESS(0x0073cbe0, 0x45)
void _export WINAPI tiffsetxyresolution(unsigned int xres, unsigned int yres,
                                   unsigned int resUnit)
{
    if (resUnit >= 1 && resUnit <= 3)
        g_victorTiffWriteDefaults.m_unit = resUnit & 0xffff;
    if (xres < 0x8000)
        g_victorTiffWriteDefaults.m_x = xres & 0xffff;
    if (yres < 0x8000)
        g_victorTiffWriteDefaults.m_y = yres & 0xffff;
}

// repfiles98 0x413558 (exported): the first page's resolution.
OD_ADDRESS(0x0073cc30, 0x7e)
int _export WINAPI tiffgetxyresolution(const char* fname, unsigned int* xres,
                                  unsigned int* yres, unsigned int* resUnit)
{
    TiffData data;
    int status = tiffinfo(fname, &data);
    if (!status) {
        *resUnit = g_victorTiffResolutionValues.m_unit;
        *xres = g_victorTiffResolutionValues.m_x;
        *yres = g_victorTiffResolutionValues.m_y;
    }
    return status;
}

// repfiles98 0x4135ac (exported): the page count and the numbers of the
// first `maxPages` pages.
OD_ADDRESS(0x0073ccb0, 0xa7)
int _export WINAPI tiffgetpageinfo(const char* fname, int* totalPages, int* pageArray, int arrayElems)
{
    OFSTRUCT file;
    VictorTiffPageLink link;
    int status;
    link.m_rewrite = 0;
    ENTER_CRITICAL_SECTION(g_victorLock5);
    g_victorTiffDataBuffer.m_file = OpenFile(fname, &file, OF_SHARE_DENY_WRITE);
    if (g_victorTiffDataBuffer.m_file < 0) {
        status = -4;
    } else {
        status = victorTiffScanPages(totalPages, pageArray, arrayElems, &link);
        _lclose(g_victorTiffDataBuffer.m_file);
    }
    LEAVE_CRITICAL_SECTION(g_victorLock5);
    return status;
}

// repfiles98 0x4118fc: walks the open file's IFD chain from the header,
// listing each page's number until `maxPages` and, when the link asks for
// it, rewriting each PageNumber's count and linking the new IFD behind the
// last page; returns the page count. The file position is kept.
OD_ADDRESS(0x0073cd60, 0x204)
static int victorTiffScanPages(int* pageCount, int* pages, int maxPages,
                               VictorTiffPageLink* link)
{
    TiffData data;
    long next;
    long here;
    int listed = 0;
    long saved = _llseek(g_victorTiffDataBuffer.m_file, 0, 1);
    int status;
    _llseek(g_victorTiffDataBuffer.m_file, 0, 0);
    g_victorTiffPageData.m_index = 0;
    g_victorTiffPageData.m_count = -1;
    status = victorTiffReadHeader();
    if (!status) {
        for (;;) {
            status = victorTiffReadIfd(&data, &next, link);
            if (link->m_rewrite == 1) {
                here = _llseek(g_victorTiffDataBuffer.m_file, 0, 1);
                if (link->m_pageNumberEntry) {
                    _llseek(g_victorTiffDataBuffer.m_file, link->m_pageNumberEntry + 8, 0);
                    _lwrite(g_victorTiffDataBuffer.m_file,
                            (LPCSTR)(&link->m_pageCount), 2);
                }
                if (!next) {
                    _llseek(g_victorTiffDataBuffer.m_file, link->m_nextIfdPosition, 0);
                    _lwrite(g_victorTiffDataBuffer.m_file,
                            (LPCSTR)(&link->m_nextIfd), 4);
                }
                _llseek(g_victorTiffDataBuffer.m_file, here, 0);
            }
            if (g_victorTiffPageData.m_count == -1)
                ++g_victorTiffPageData.m_index;
            if (!pages || listed >= maxPages || status)
                break;
            pages[listed] = g_victorTiffPageData.m_index;
            ++listed;
            if (!next)
                break;
            if (_llseek(g_victorTiffDataBuffer.m_file, next, 0) != next) {
                status = -6;
                break;
            }
        }
    }
    if (g_victorTiffPageData.m_count == -1)
        g_victorTiffPageData.m_count = g_victorTiffPageData.m_index;
    *pageCount = g_victorTiffPageData.m_count;
    _llseek(g_victorTiffDataBuffer.m_file, saved, 0);
    return status;
}

// repfiles98 0x413598 (exported): the first page's description.
OD_ADDRESS(0x0073cf70, 0x51)
int _export WINAPI tiffinfo(const char* fname, TiffData* tdat)
{
    return tiffinfopage(fname, tdat, -1);
}

// repfiles98 0x413bfc (exported): a page's description (-1 the first).
OD_ADDRESS(0x0073cfd0, 0x54)
int _export WINAPI tiffinfopage(const char* fname, TiffData* tdat, int page)
{
    int status;
    ENTER_CRITICAL_SECTION(g_victorLock5);
    status = victorTiffReadInfo(fname, tdat, page);
    LEAVE_CRITICAL_SECTION(g_victorLock5);
    return status;
}

VA(0x006046c0, 0x1f)  // g_victorModuleCleanups[3]; external Victor library
VA_AT(h3maped, 0x004fcf00, 0x1f)
VA_AT(h3ccmped, 0x00463c60, 0x1f)
OD_ADDRESS(0x0073d030, 0x1f)
void __cdecl victorDestroyLock5(void)
{
    if (g_victorLock5.initialized) {
        DeleteCriticalSection(&g_victorLock5.cs);
        g_victorLock5.initialized = 0;
    }
}

// repfiles98 0x412b6c: reads the header and the IFDs up to the page asked
// for (-1 the first), counting pages; -51 when the file has no such page.
OD_ADDRESS(0x0073d050, 0x16e)
static int victorTiffReadInfo(const char* filename, TiffData* data, int page)
{
    OFSTRUCT file;
    VictorTiffPageLink link;
    long next;
    int status;
    g_victorTiffDataBuffer.m_file = OpenFile(filename, &file, OF_SHARE_DENY_WRITE);
    if (g_victorTiffDataBuffer.m_file < 0)
        return -4;
    link.m_rewrite = 0;
    g_victorTiffPageData.m_index = 0;
    g_victorTiffPageData.m_count = -1;
    status = victorTiffReadHeader();
    if (!status) {
        for (;;) {
            status = victorTiffReadIfd(data, &next, &link);
            if (g_victorTiffPageData.m_count == -1)
                ++g_victorTiffPageData.m_index;
            if (!next)
                break;
            if (status)
                goto close;
            if (page == -1 || page == g_victorTiffPageData.m_index)
                break;
            if (_llseek(g_victorTiffDataBuffer.m_file, next, 0) != next) {
                status = -6;
                break;
            }
        }
    }
    if (!status && page != -1 && page != g_victorTiffPageData.m_index)
        status = -51;
close:
    if (g_victorTiffPageData.m_count == -1)
        g_victorTiffPageData.m_count = g_victorTiffPageData.m_index;
    _lclose(g_victorTiffDataBuffer.m_file);
    return status;
}

// repfiles98 0x413b68: reads the header ("II" or "MM", 42) and seeks to the
// first IFD.
static int victorTiffReadHeader(void)
{
    VictorTiffHeader header;
    _lread(g_victorTiffDataBuffer.m_file, &header, 8);
    if (header.m_byteOrder == 0x4949) {
        MotType = 0;
    } else if (header.m_byteOrder == 0x4d4d) {
        MotType = 1;
        victorSwapShorts(&header.m_version, 2);
        victorSwapLongs(&header.m_firstIfd, 4);
    } else {
        return -6;
    }
    if (header.m_version == 42) {
        if (_llseek(g_victorTiffDataBuffer.m_file, header.m_firstIfd, 0) == header.m_firstIfd)
            return 0;
    }
    return -6;
}

// repfiles98 0x413648: reads the IFD at the file position into the
// description and the module's fields, recording for the page chain where
// the PageNumber entry and the next-IFD offset lie.
// Retail bug: a Motorola file's next-IFD offset is used unswapped.
OD_ADDRESS(0x0073d1c0, 0xb6d)
static int victorTiffReadIfd(TiffData* data, long* next,
                             VictorTiffPageLink* link)
{
    unsigned short count;
    int size;
    int offset;
    int status = 0;
    long valueOffset;
    long position;
    int bitsPerPixel;
    int photometric = 0;
    unsigned short bytes;
    unsigned char* entries;
    g_victorTiffPredictor = 1;
    FillOrder = 1;
    g_group3Options = 0;
    StripCtAddrs = StripOffAddrs = 0;
    ColMapVals = ColMapAddr = 0;
    g_victorTiffResolutionValues.m_x = 0;
    g_victorTiffResolutionValues.m_y = 0;
    g_victorTiffResolutionValues.m_unit = 2;
    link->m_pageNumberEntry = 0;
    g_victorTiffBitsPerSample = 1;
    *data = g_victorTiffCodecOptions.m_defaultData;
    data->ByteOrder = MotType == 1 ? 0x4d4d : 0x4949;
    _lread(g_victorTiffDataBuffer.m_file, &count, 2);
    if (MotType)
        victorSwapShorts(&count, 2);
    size = count * 12;
    bytes = (unsigned short)(size + 4);
    entries = (unsigned char*)(malloc(bytes));
    if (!entries)
        return -14;
    position = _llseek(g_victorTiffDataBuffer.m_file, 0, 1);
    link->m_nextIfdPosition = size + position;
    if (_lread(g_victorTiffDataBuffer.m_file, entries, bytes) != bytes) {
        status = -6;
    } else {
        *next = *(long*)(entries + size);
        for (offset = 0; offset < size; offset += 12) {
            VictorTiffEntry* entry = (VictorTiffEntry*)(entries + offset);
            if (MotType)
                victorSwapShorts(entry, 2);
            switch (entry->m_tag) {
            case 0x100:
                status = victorTiffEntryValue(entry, &data->width);
                break;
            case 0x101:
                status = victorTiffEntryValue(entry, &data->length);
                break;
            case 0x103:
                status = victorTiffEntryValue(entry, &data->Comp);
                break;
            case 0x115:
                status = victorTiffEntryValue(entry, &data->SamplesPPixel);
                break;
            case 0x116:
                status = victorTiffEntryValue(entry, &RowsPStrip);
                break;
            case 0x13d:
                status = victorTiffEntryValue(entry, &g_victorTiffPredictor);
                break;
            case 0x106:
                status = victorTiffEntryValue(entry, &data->PhotoInt);
                photometric = 1;
                break;
            case 0x10a:
                status = victorTiffEntryValue(entry, &FillOrder);
                break;
            case 0x124:
                status = victorTiffEntryValue(entry, &g_group3Options);
                break;
            case 0x11c:
                status = victorTiffEntryValue(entry, &data->PlanarCfg);
                break;
            case 0x102: {
                unsigned long bits[3];
                victorTiffEntryOffset(entry, &valueOffset, position + offset);
                if (entry->m_count <= 3) {
                    victorTiffReadValues(valueOffset, entry->m_type, bits, entry->m_count);
                    g_victorTiffBitsPerSample = (unsigned short)bits[0];
                    data->BitsPSample = bits[0] & 0xffff;
                    if (bits[2] == 8 && entry->m_count == 3)
                        g_victorTiffBitsPerSample = 24;
                } else {
                    status = -6;
                }
                break;
            }
            case 0x111:
                victorTiffEntryOffset(entry, &StripOffAddrs, position + offset);
                Sotype = entry->m_type;
                g_victorTiffStripDirectory.m_count = entry->m_count;
                break;
            case 0x117:
                victorTiffEntryOffset(entry, &StripCtAddrs,
                                      position + offset);
                Sctype = entry->m_type;
                break;
            case 0x11a:
            case 0x11b: {
                unsigned long resolution[2];
                victorTiffEntryOffset(entry, &valueOffset, position + offset);
                victorTiffReadValues(valueOffset, entry->m_type, resolution, entry->m_count);
                if (entry->m_tag == 0x11b)
                    g_victorTiffResolutionValues.m_y = resolution[0];
                else
                    g_victorTiffResolutionValues.m_x = resolution[0];
                break;
            }
            case 0x128:
                status = victorTiffEntryValue(entry, &g_victorTiffResolutionValues.m_unit);
                break;
            case 0x129: {
                unsigned long pages[2];
                link->m_pageNumberEntry = position + offset;
                victorTiffEntryOffset(entry, &valueOffset, link->m_pageNumberEntry);
                victorTiffReadValues(valueOffset, entry->m_type, pages, entry->m_count);
                g_victorTiffPageData.m_count = (short)pages[0];
                g_victorTiffPageData.m_index = (short)pages[1];
                break;
            }
            case 0x140:
                victorTiffEntryOffset(entry, &ColMapAddr, position + offset);
                ColMapVals = entry->m_count;
                break;
            }
            if (status)
                break;
        }
        if (data->Comp == 2 && !photometric)
            data->PhotoInt = 0;
        if (data->BitsPSample == 1)
            bitsPerPixel = 1;
        else if (data->BitsPSample == 8 && data->SamplesPPixel == 3)
            bitsPerPixel = 24;
        else
            bitsPerPixel = 8;
        data->vbitcount = bitsPerPixel;
    }
    free(entries);
    return status;
}

// repfiles98 0x413454: reads a field's values, byte-swapped in a Motorola
// file, SHORT values widened to dwords in place.
OD_ADDRESS(0x0073dd30, 0xc1)
static void victorTiffReadValues(long offset, unsigned int type,
                                 unsigned long* values, int count)
{
    int size = g_victorTiffTypeSizes[type];
    int bytes;
    unsigned char* value = (unsigned char*)values;
    if (_llseek(g_victorTiffDataBuffer.m_file, offset, 0) != offset)
        return;
    bytes = size * count;
    if (_lread(g_victorTiffDataBuffer.m_file, values, bytes) == (UINT)bytes
        && MotType && type >= 3) {
        int swaps;
        if (type == 5)
            count <<= 1;
        for (swaps = count; swaps > 0; --swaps) {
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

// repfiles98 0x413c68: where an entry's values lie: in the entry (its file
// offset + 8) when they fit four bytes, else at its offset.
OD_ADDRESS(0x0073de00, 0x72)
static void victorTiffEntryOffset(VictorTiffEntry* entry, long* offset,
                                  long position)
{
    if (MotType) {
        victorSwapShorts(&entry->m_type, 2);
        victorSwapLongs(&entry->m_count, 4);
    }
    if (g_victorTiffTypeSizes[entry->m_type] * entry->m_count <= 4) {
        *offset = position + 8;
        return;
    }
    if (MotType)
        victorSwapLongs(&entry->m_value, 4);
    *offset = entry->m_value;
}

// repfiles98 0x413ce0: an entry's single SHORT or LONG value (its low
// sixteen bits); -6 otherwise.
OD_ADDRESS(0x0073de80, 0x7f)
static int victorTiffEntryValue(VictorTiffEntry* entry, unsigned* value)
{
    if (MotType) {
        victorSwapShorts(&entry->m_type, 2);
        victorSwapLongs(&entry->m_count, 4);
    }
    if (entry->m_count != 1)
        return -6;
    if (entry->m_type == 3) {
        if (MotType)
            victorSwapShorts(&entry->m_value, 2);
    } else if (entry->m_type == 4) {
        if (MotType)
            victorSwapLongs(&entry->m_value, 4);
    } else
        return -6;
    *value = *(unsigned short*)&entry->m_value;
    return 0;
}

// repfiles98 0x413dc0 (exported): the first page's colour map.
OD_ADDRESS(0x0073df00, 0x14)
int _export WINAPI loadtifpalette(const char* fname, RGBQUAD* paltab)
{
    return loadtifpalettepage(fname, paltab, -1);
}

// repfiles98 0x4123c0 (exported): the colour map of a page with one
// palette sample per pixel, at most 256 entries; returns their count.
OD_ADDRESS(0x0073df20, 0x131)
int _export WINAPI loadtifpalettepage(const char* fname, RGBQUAD* paltab, int page)
{
    TiffData data;
    OFSTRUCT file;
    int count;
    ENTER_CRITICAL_SECTION(g_victorLock5);
    count = victorTiffReadInfo(fname, &data, page);
    if (!count) {
        if ((data.PhotoInt == 3 && data.SamplesPPixel == 1
            && (int)ColMapVals > 0
            && (int)ColMapVals <= 0x300) == 0) {
            count = 0;
        } else {
            g_victorTiffDataBuffer.m_file = OpenFile(fname, &file, OF_SHARE_DENY_WRITE);
            if (g_victorTiffDataBuffer.m_file < 0) {
                count = -4;
            } else {
                unsigned short* map;
                _llseek(g_victorTiffDataBuffer.m_file, ColMapAddr, 0);
                map = (unsigned short*)(malloc(ColMapVals * 2));
                if (map) {
                    _lread(g_victorTiffDataBuffer.m_file, map, ColMapVals * 2);
                    victorTiffConvertColormap(0, map, paltab);
                    free(map);
                }
                _lclose(g_victorTiffDataBuffer.m_file);
                count = (int)ColMapVals / 3;
            }
        }
    }
    LEAVE_CRITICAL_SECTION(g_victorLock5);
    return count;
}

// repfiles98 0x411f18: converts between the palette and a TIFF ColorMap
// (all reds, all greens, all blues, 16 bits each). Read back, a value's
// high byte is the colour: the low byte of an unswapped big-endian value.
OD_ADDRESS(0x0073e060, 0x130)
static void victorTiffConvertColormap(int toFile, unsigned short* map,
                                      RGBQUAD* palette)
{
    int colors = (int)ColMapVals / 3;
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
    shift = MotType ? 0 : 8;
    for (i = 0; i < colors; ++i)
        palette[i].rgbRed = (unsigned char)(*map++ >> shift);
    for (i = 0; i < colors; ++i)
        palette[i].rgbGreen = (unsigned char)(*map++ >> shift);
    for (i = 0; i < colors; ++i)
        palette[i].rgbBlue = (unsigned char)(*map++ >> shift);
}

// repfiles98 0x411ea0 (assembly): exchanges the first and third byte of
// each pixel (BGR and RGB).
OD_ADDRESS(0x0073e190, 0x1f)
static void victorSwapRedBlue(unsigned char* pixels, int count)
{
    __asm {
        mov ebx, pixels
        mov ecx, count
        jecxz finished
    nextPixel:
        mov al, [ebx]
        xchg al, [ebx+2]
        mov [ebx], al
        add ebx, 3
        loop nextPixel
    }
finished:
    ;
}

// repfiles98 0x4130d4 (assembly): unpacks `bits`-wide samples from big-endian
// order into bytes, scaled to the byte's top bits unless the page has a
// colour map; returns the bytes read.
OD_ADDRESS(0x0073e1b0, 0x7d)
static int victorTiffUnpackSamples(unsigned char* destination,
                                   unsigned char* source, unsigned int count,
                                   unsigned int bits, unsigned long mapped)
{
    short samples;
    int nread;
    unsigned char mask;
    __asm {
        mov ebx, bits
        mov eax, count
        shl ax, 3
        xor edx, edx
        div bx
        mov samples, ax
        mov cl, bl
        mov ax, 1
        shl ax, cl
        dec ax
        mov mask, al
        xor edx, edx
        mov edi, destination
        mov esi, source
        xor ebx, ebx
    nextSample:
        dec samples
        jl finished
        mov ebx, edx
        shr ebx, 3
        mov ax, [esi+ebx]
        xchg al, ah
        mov cl, 10h
        mov ch, dl
        and ch, 7
        add ch, byte ptr bits
        sub cl, ch
        shr ax, cl
        and al, mask
        cmp mapped, 0
        jne store
        mov cl, 8
        sub cl, byte ptr bits
        shl al, cl
    store:
        mov [edi], al
        inc edi
        add dx, word ptr bits
        jmp nextSample
    }
finished:
    __asm {
        mov eax, ebx
        inc eax
        mov nread, eax
    }
    return nread;
}

// repfiles98 0x413d74 (assembly): byte-swaps 16-bit values.
OD_ADDRESS(0x0073e230, 0x24)
static void victorSwapShorts(void* data, int bytes)
{
    __asm {
        mov ecx, bytes
        shr cx, 1
        mov ebx, data
    nextShort:
        dec cx
        jl finished
        mov ax, [ebx]
        xchg ah, al
        mov [ebx], ax
        inc ebx
        inc ebx
        jmp nextShort
    }
finished:
    ;
}

// repfiles98 0x413d94 (assembly): byte-swaps 32-bit values.
OD_ADDRESS(0x0073e260, 0x30)
static void victorSwapLongs(void* data, int bytes)
{
    __asm {
        mov ecx, bytes
        shr cx, 2
        mov ebx, data
    nextLong:
        dec cx
        jl finished
        mov ax, [ebx]
        mov dx, [ebx+2]
        xchg ah, al
        xchg dh, dl
        mov [ebx], dx
        mov [ebx+2], ax
        add ebx, 4
        jmp nextLong
    }
finished:
    ;
}

// repfiles98 0x412c6c (assembly): inverts the bytes.
OD_ADDRESS(0x0073e290, 0x1a)
static void victorInvertBytes(unsigned char* bytes, short count)
{
    __asm {
        mov ecx, dword ptr count
        mov ebx, bytes
    nextByte:
        dec cx
        jl finished
        not byte ptr [ebx]
        inc ebx
        jmp nextByte
    }
finished:
    ;
}
