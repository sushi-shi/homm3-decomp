// Victor JPEG input and output. Both scan loops catch errors raised by the
// codec.
//
// Evidence: Complete keeps the data and lock cleanup. SoD also keeps the
// baseline decoder, encoder and memory-file channels. The decoder uses the
// 1993 DOS helper names where the Win32 calls agree. The repfiles98.dll
// addresses below refer to the 1997 build.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

// Evidence: Victor's Win32 VICDEFS.H declares JpegData as the public
// jpeginfo result.
typedef struct {
    int ftype;
    unsigned width, length;
    unsigned comps;
    unsigned precision;
    unsigned sampFac[4];
    int vbitcount;
} JpegData;

// Layout of the marker segments in a JPEG stream. Multi-byte quantities
// following the marker are stored most significant byte first.
typedef struct VictorJpegSegment {
    unsigned short m_marker;
    unsigned short m_length;
} VictorJpegSegment;

typedef struct VictorJpegFrameHeader {
    VictorJpegSegment m_segment;
    unsigned char m_precision;
    unsigned char m_height[2];
    unsigned char m_width[2];
    unsigned char m_components;
    struct {
        unsigned char m_id;
        unsigned char m_sampling;
        unsigned char m_quant;
    } m_component[1];
} VictorJpegFrameHeader;

typedef struct VictorJpegScanHeader {
    VictorJpegSegment m_segment;
    unsigned char m_components;
    struct {
        unsigned char m_id;
        unsigned char m_tables;
    } m_component[1];
} VictorJpegScanHeader;

typedef struct VictorJpegAppHeader {
    VictorJpegSegment m_segment;
    char m_identifier[5];
} VictorJpegAppHeader;

typedef struct VictorJpegRestartHeader {
    VictorJpegSegment m_segment;
    unsigned short m_interval;
} VictorJpegRestartHeader;

// A Huffman table built for both directions: the values, each symbol's
// code and length, and the decoder's per-length bounds (JPEG's MAXCODE,
// MINCODE and VALPTR, indexed by code length).
typedef struct VictorJpegHuffman {
    unsigned char m_values[256];
    unsigned short m_codes[256];
    char m_sizes[256];
    long m_maxCode[18];
    unsigned short m_minCode[17];
    unsigned short m_valuePointer[17];
    unsigned char m_bits[17];
} VictorJpegHuffman;

// A table the header names: the built table, the file offset of its
// definition, and its precision (quantization) or value count (Huffman).
typedef struct VictorJpegTable {
    void* m_table;
    long m_offset;
    unsigned short m_info;
} VictorJpegTable;

// A frame component: sampling factors, its tables and the DC predictor.
typedef struct VictorJpegComponent {
    unsigned short m_horizontal;
    unsigned short m_vertical;
    unsigned short m_quantSelector;
    short* m_quant;
    unsigned short m_dcSelector;
    VictorJpegHuffman* m_dc;
    unsigned short m_acSelector;
    VictorJpegHuffman* m_ac;
    short m_predictor;
} VictorJpegComponent;

typedef struct VictorJpegFrame VictorJpegFrame;
typedef void (*VictorJpegPixels)(imgdes* image, unsigned char* pixels,
                                 unsigned int columns, unsigned int rows);

// The MCU layout: component planes of one MCU, each block's place in its
// plane and its 8x8 pixels, the block's component (one-based), the
// coefficient block, the largest sampling factors and the pixel movers
// between the image and the planes.
struct VictorJpegFrame {
    unsigned short m_components;
    unsigned short m_blocks;
    unsigned short m_mcuWidth;
    unsigned short m_mcuHeight;
    unsigned char* m_planes[4];
    unsigned char* m_blockTargets[10];
    unsigned char* m_blockPixels[10];
    unsigned char m_blockComponents[10];
    short* m_coefficients;
    unsigned short m_maxHorizontal;
    unsigned short m_maxVertical;
    VictorJpegPixels m_fetch;
    VictorJpegPixels m_store;
};

// YCbCr to RGB terms: Cr to red, Cb to blue (pixels), Cr to green and Cb
// to green (14-bit fractions).
typedef struct VictorJpegColorTables {
    short* m_redFromCr;
    short* m_blueFromCb;
    long* m_greenFromCr;
    long* m_greenFromCb;
} VictorJpegColorTables;

// Evidence: The same six fields as the TIFF buffer occupy 24 consecutive
// bytes in SoD (0x83bf90) and Victor 4.11 (0x41c4f0).
typedef struct VictorJpegBuffer {
    unsigned char* m_data;
    HFILE m_file;
    unsigned int m_position;
    unsigned int m_limit;
    unsigned int m_filled;
    int m_emptyReads;
} VictorJpegBuffer;

// Reload the count from the restart interval after each marker.
//
// Evidence: SoD 0x83bfa8 and 0x83bfaa. Victor 4.11 0x41c4e8 and 0x41c4ea.
typedef struct VictorJpegRestartState {
    unsigned short m_interval;
    unsigned short m_left;
    // Dead in retail (never read; SoD 3.1 /Od 0x0083bfac, unconfirmed in Complete):
    // The decoder accepts any restart marker.
    //
    // Evidence: The DOS decoder checked for RST0 through RST7 in sequence.
    // The Windows decoder keeps the slot.
    int m_nextMarker;
} VictorJpegRestartState;

// A memory file read through the file channel: handles 1..4.
typedef struct VictorJpegMemoryFile {
    int m_handle;
    unsigned char* m_buffer;
    long m_position;
} VictorJpegMemoryFile;

typedef int (__stdcall* VictorJpegClose)(int file);
typedef long (__stdcall* VictorJpegSeek)(int file, long offset, int origin);
typedef unsigned int (__stdcall* VictorJpegRead)(int file, void* buffer, unsigned int count);

// JPEG scan position to row-major coefficient index. Each following
// table begins on an eight-byte boundary.
DATA(0x00643e78) const unsigned char g_victorJpegZigzagOrder[64] = {
    0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5,
    12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51,
    58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63
};
// ITU T.81 Annex K.1/K.2 quantization tables in zigzag order.
DATA(0x00643eb8) const unsigned char g_victorJpegLuminanceQuantizer[64] = {
    16, 11, 12, 14, 12, 10, 16, 14, 13, 14, 18, 17, 16, 19, 24, 40,
    26, 24, 22, 22, 24, 49, 35, 37, 29, 40, 58, 51, 61, 60, 57, 51,
    56, 55, 64, 72, 92, 78, 64, 68, 87, 69, 55, 56, 80, 109, 81, 87,
    95, 98, 103, 104, 103, 62, 77, 113, 121, 112, 100, 120, 92, 101, 103, 99
};
DATA(0x00643ef8) const unsigned char g_victorJpegChrominanceQuantizer[64] = {
    17, 18, 18, 24, 21, 24, 47, 26, 26, 47, 99, 66, 56, 66, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99
};
// ITU T.81 Annex K.3 Huffman tables: 16 code-length counts, then the values.
// The format fixes the BITS lists at sixteen counts (code lengths 1..16), so
// the four lists are sized by their complete initializers, trailing zeros
// included.
DATA(0x00643f38) const unsigned char g_victorJpegDcLuminanceBits[] = {
    0, 1, 5, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0
};
DATA(0x00643f48) const unsigned char g_victorJpegDcLuminanceValues[12] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11
};
DATA(0x00643f58) const unsigned char g_victorJpegDcChrominanceBits[] = {
    0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0
};
DATA(0x00643f68) const unsigned char g_victorJpegDcChrominanceValues[12] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11
};
DATA(0x00643f78) const unsigned char g_victorJpegAcLuminanceBits[] = {
    0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 125
};
DATA(0x00643f88) const unsigned char g_victorJpegAcLuminanceValues[162] = {
    0x01, 0x02, 0x03, 0, 0x04, 0x11, 0x05, 0x12, 0x21, 0x31, 0x41, 0x06,
    0x13, 0x51, 0x61, 0x07, 0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xa1, 0x08,
    0x23, 0x42, 0xb1, 0xc1, 0x15, 0x52, 0xd1, 0xf0, 0x24, 0x33, 0x62, 0x72,
    0x82, 0x09, 0x0a, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x25, 0x26, 0x27, 0x28,
    0x29, 0x2a, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x43, 0x44, 0x45,
    0x46, 0x47, 0x48, 0x49, 0x4a, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59,
    0x5a, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6a, 0x73, 0x74, 0x75,
    0x76, 0x77, 0x78, 0x79, 0x7a, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89,
    0x8a, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9a, 0xa2, 0xa3,
    0xa4, 0xa5, 0xa6, 0xa7, 0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6,
    0xb7, 0xb8, 0xb9, 0xba, 0xc2, 0xc3, 0xc4, 0xc5, 0xc6, 0xc7, 0xc8, 0xc9,
    0xca, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8, 0xd9, 0xda, 0xe1, 0xe2,
    0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xf1, 0xf2, 0xf3, 0xf4,
    0xf5, 0xf6, 0xf7, 0xf8, 0xf9, 0xfa
};
DATA(0x00644030) const unsigned char g_victorJpegAcChrominanceBits[] = {
    0, 2, 1, 2, 4, 4, 3, 4, 7, 5, 4, 4, 0, 1, 2, 119
};
DATA(0x00644040) const unsigned char g_victorJpegAcChrominanceValues[162] = {
    0, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41,
    0x51, 0x07, 0x61, 0x71, 0x13, 0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91,
    0xa1, 0xb1, 0xc1, 0x09, 0x23, 0x33, 0x52, 0xf0, 0x15, 0x62, 0x72, 0xd1,
    0x0a, 0x16, 0x24, 0x34, 0xe1, 0x25, 0xf1, 0x17, 0x18, 0x19, 0x1a, 0x26,
    0x27, 0x28, 0x29, 0x2a, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x43, 0x44,
    0x45, 0x46, 0x47, 0x48, 0x49, 0x4a, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58,
    0x59, 0x5a, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6a, 0x73, 0x74,
    0x75, 0x76, 0x77, 0x78, 0x79, 0x7a, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87,
    0x88, 0x89, 0x8a, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9a,
    0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7, 0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4,
    0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xba, 0xc2, 0xc3, 0xc4, 0xc5, 0xc6, 0xc7,
    0xc8, 0xc9, 0xca, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8, 0xd9, 0xda,
    0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xf2, 0xf3, 0xf4,
    0xf5, 0xf6, 0xf7, 0xf8, 0xf9, 0xfa
};

// The JFIF identifier goes in the APP0 segment. The EOI marker closes the
// stream.
//
// Evidence: The string follows the data at 0x68d358.
DATA(0x0068d350) const char* g_victorJfifIdentifier =
    DATA_COMPGEN(0x0068d358, victorJfifText, "JFIF");
DATA(0x0068d354) unsigned char g_victorJpegEndOfImage[2] = { 0xff, 0xd9 };

// Entry 4 of g_victorModuleCleanups.
DATA(0x006aafe8) static VIC_CRITICAL_SECTION g_victorLock4 = { 0 };

// The module's state, shared by one call at a time under the lock. The
// tables' component arrays are indexed by the selectors the header gives.
// Evidence: The file-local names are inferred from their uses and the order in
// which VC5 emits the uninitialized objects.
static int g_colorModel;
static VictorJpegComponent g_victorJpegComponents[4];
static VictorJpegTable g_victorJpegQuantizers[4];
static VictorJpegTable g_victorJpegHuffDcTables[4];
static VictorJpegTable g_victorJpegHuffAcTables[4];
static long g_victorJpegScanStartOffset;
static VictorJpegColorTables g_victorJpegYccToRgb;
static VictorJpegRestartState g_victorJpegRestartInfo;
static VictorJpegBuffer g_victorJpegFileBuffer;
static unsigned long g_victorJpegErrorCode;
static VictorJpegFrame g_victorJpegMcuInfo;
static VictorJpegClose g_victorCloseFn;
static VictorJpegSeek g_victorSeekFn;
static VictorJpegRead g_victorReadFn;
// Evidence: The entropy coder's accumulator and bit count are common symbols
// in Victor 4.11 (0x41c01c and 0x41c020) and 4.25 (0x41f020 and 0x41f024).
// DOS savejpg.c also has two communal variables (HuffData_, JPEGMark_).
// /OPT:REF drops the common symbols with their readers. In Complete, 480
// bytes of state (488 with alignment) precede the lock.
unsigned long g_victorJpegBitBuffer;
int g_victorJpegBitCount;
// loadjpgfrombuffer reads through a table of memory files.
//
// Evidence: The initialized table follows the lock and JFIF pointer in .data
// in Victor 4.11 (0x41e698) and 4.25 (0x4215a4). VC5 emits it into .bss
// after the lock.
static VictorJpegMemoryFile g_victorJpegMemoryFiles[4] = { 0 };

static int victorJpegLoad(const char* filename, unsigned char* buffer, imgdes* image);
static void FreeAll(void);
static int ReadJpg(imgdes* image, JpegData* data,
                   unsigned int columns, unsigned int rows);
static int check_jpeg(imgdes* image, JpegData* data);
static int InitLoadJpeg(JpegData* data);
static int SetUpHuffTables(void);
static int GetQuantTables(void);
static void ZeroAllocVars(void);
static unsigned int __stdcall victorJpegReadMemory(int file, void* buffer, unsigned int count);
static long __stdcall victorJpegSeekMemory(int file, long offset, int origin);
static int __stdcall victorJpegCloseMemory(int file);
static int victorJpegOpenMemory(unsigned char* buffer, int mode);
static int victorJpegReadHeader(const char* filename, unsigned char* buffer,
                                JpegData* data);
static void victorJpegYccToRgb(VictorJpegFrame* frame, VictorJpegColorTables* tables);
static void DesampleBlocks(void);
static void RevDCT_(unsigned char* pixels, short* coefficients);
static void dequantize_(short* quant, short* coefficients);
static void victorJpegDecodeBlock(short* coefficients, VictorJpegComponent* component);
static void FindRestartMarker(JpegData* data);
static void PutABlockRGB(imgdes* image, unsigned char* pixels,
                         unsigned int columns, unsigned int rows);
static void PutABlockGS(imgdes* image, unsigned char* pixels,
                        unsigned int columns, unsigned int rows);
static unsigned int victorJpegGetBits(int count);
static void GetMoreData(void);
static void GetQuantTabFromFile(VictorJpegTable* table, short* quant);
static void GetHuffTabFromFile(VictorJpegTable* table, VictorJpegHuffman* huffman);
static void BuildHuffTable(const unsigned char* bits, const unsigned char* values,
                           int count, VictorJpegHuffman* huffman, int decoder);
static int WriteJpg(imgdes* image, unsigned int width, unsigned int height);
static int write_jpeg_header(int height, int width);
static int InitSaveJpeg(unsigned int components);
static int CreateHuffTables(void);
static int CreateQuantTables(int quality);
static void outBits(unsigned long code, int size);
static void compress(short* coefficients, VictorJpegComponent* component);
static void quantize_(short* quant, short* coefficients);
static void FwdDCT_(short* coefficients, unsigned char* pixels);
static void SampleBlocks(void);
static void ConvertRGBToYCC(void);
static void ExpandBlock(unsigned int columns, unsigned int rows);
static void GetABlockRGB(imgdes* image, unsigned char* pixels,
                         unsigned int columns, unsigned int rows);
static void GetABlockGS(imgdes* image, unsigned char* pixels,
                        unsigned int columns, unsigned int rows);
static void GetABlockPAL(imgdes* image, unsigned char* pixels,
                         unsigned int columns, unsigned int rows);
static int InitYCCToRGB(void);
static void DivQTab(VictorJpegTable* table, short* quant,
                    const unsigned char* base, int scale);
static void GetQtabOffsets(unsigned char* marker, long offset);
static void GetHtabOffsets(unsigned char* marker, long offset);
static void AddQtabToBuff(VictorJpegTable* table, unsigned char* out);
static int InitMcuInfo(unsigned int components);
static int victorJpegDecodeHuffman(VictorJpegHuffman* huffman);
static unsigned int victorJpegReadableLength(const void* pointer, unsigned int size);
static unsigned int victorJpegSegmentLength(VictorJpegSegment* marker);
static unsigned short victorJpegRestartLength(VictorJpegRestartHeader* marker);

#define victorJpegBigEndian16(p) \
    ((unsigned short)(*(unsigned short*)(p) << 8) | (*(unsigned short*)(p) >> 8))

// Evidence: repfiles98 0x40b9e0 (exported).
OD_ADDRESS(0x00736580, 0x17)
int _export WINAPI loadjpg(const char* fname, imgdes* desimg)
{
    return victorJpegLoad(fname, 0, desimg);
}

// Evidence: repfiles98 0x40bbac (exported).
OD_ADDRESS(0x007365a0, 0x17)
int _export WINAPI loadjpgfrombuffer(unsigned char* buff, imgdes* desimg)
{
    return victorJpegLoad(0, buff, desimg);
}

// Reopening the image after reading its header uses the same three
// callbacks as the first pass. Both passes select them after opening
// the input, but only the header reader returns immediately on failure.
static void victorJpegUseMemoryInput(void)
{
    g_victorCloseFn = victorJpegCloseMemory;
    g_victorSeekFn = victorJpegSeekMemory;
    g_victorReadFn = victorJpegReadMemory;
}

static void victorJpegUseFileInput(void)
{
    g_victorCloseFn = (VictorJpegClose)_lclose;
    g_victorSeekFn = (VictorJpegSeek)_llseek;
    g_victorReadFn = (VictorJpegRead)_lread;
}

// Reads the header, opens the file again (or the buffer), reads the tables
// and decodes the scan into the image area.
//
// Evidence: repfiles98 0x40b9f4.
OD_ADDRESS(0x007365c0, 0x4b6)
static int victorJpegLoad(const char* filename, unsigned char* buffer, imgdes* image)
{
    JpegData data;
    OFSTRUCT file;
    unsigned int rows;
    unsigned int columns;
    int status = checkrange_(image);
    if (status)
        return status;
    ENTER_CRITICAL_SECTION(g_victorLock4);
    status = victorJpegReadHeader(filename, buffer, &data);
    if (!status) {
        if (!filename) {
            g_victorJpegFileBuffer.m_file = victorJpegOpenMemory(buffer, 0);
            if (g_victorJpegFileBuffer.m_file < 0)
                status = BAD_OPN;
            victorJpegUseMemoryInput();
        } else {
            g_victorJpegFileBuffer.m_file = OpenFile(filename, &file, OF_SHARE_DENY_WRITE);
            if (g_victorJpegFileBuffer.m_file < 0)
                status = BAD_OPN;
            victorJpegUseFileInput();
        }
        if (!status) {
            rows = CALC_HEIGHT(image);
            if (rows > data.length)
                rows = data.length;
            columns = CALC_WIDTH(image);
            if (columns > data.width)
                columns = data.width;
            g_colorModel = data.comps == 1 ? 2 : 0;
            ZeroAllocVars();
            status = GetQuantTables();
            if (!status) {
                status = SetUpHuffTables();
                if (!status) {
                    status = InitLoadJpeg(&data);
                    if (!status) {
                        status = check_jpeg(image, &data);
                        if (!status) {
                            g_victorSeekFn(g_victorJpegFileBuffer.m_file,
                                             g_victorJpegScanStartOffset, 0);
                            status = ReadJpg(image, &data, columns, rows);
                        }
                    }
                }
            }
            FreeAll();
            g_victorCloseFn(g_victorJpegFileBuffer.m_file);
            if (g_colorModel == 2 && !status)
                CreateDefaultPalette_(image);
        }
    }
    LEAVE_CRITICAL_SECTION(g_victorLock4);
    return status;
}

// Each table group is one allocation, held by its first entry.
//
// Evidence: repfiles98 0x40bbc0.
static void FreeAll(void)
{
    if (g_victorJpegQuantizers[0].m_table)
        free(g_victorJpegQuantizers[0].m_table);
    if (g_victorJpegHuffDcTables[0].m_table)
        free(g_victorJpegHuffDcTables[0].m_table);
    if (g_victorJpegMcuInfo.m_blockPixels[0])
        free(g_victorJpegMcuInfo.m_blockPixels[0]);
    if (g_victorJpegYccToRgb.m_redFromCr)
        free(g_victorJpegYccToRgb.m_redFromCr);
}

// Links each component to its tables and lays out the MCU.
//
// Evidence: repfiles98 0x40bfd8.
static int InitLoadJpeg(JpegData* data)
{
    unsigned int i;
    int status;
    g_victorJpegFileBuffer.m_position = 0;
    g_victorJpegFileBuffer.m_limit = 0;
    g_victorJpegFileBuffer.m_filled = 0;
    g_victorJpegFileBuffer.m_emptyReads = 0;
    g_victorJpegRestartInfo.m_left = g_victorJpegRestartInfo.m_interval;
    for (i = 0; i < data->comps; ++i) {
        VictorJpegComponent* component = &g_victorJpegComponents[i];
        component->m_quant = (short*)g_victorJpegQuantizers[component->m_quantSelector].m_table;
        component->m_dc = (VictorJpegHuffman*)g_victorJpegHuffDcTables[component->m_dcSelector].m_table;
        component->m_ac = (VictorJpegHuffman*)g_victorJpegHuffAcTables[component->m_acSelector].m_table;
    }
    status = InitYCCToRGB();
    if (!status)
        status = InitMcuInfo(data->comps);
    return status;
}

// Builds the defined DC and AC tables in one block.
//
// Evidence: repfiles98 0x40c070.
static int SetUpHuffTables(void)
{
    int acTables = 0;
    int dcTables = 0;
    int i;
    unsigned int size;
    g_victorJpegBitBuffer = 0;
    g_victorJpegBitCount = 0;
    for (i = 0; i < 4; ++i) {
        if (g_victorJpegHuffDcTables[i].m_offset)
            ++dcTables;
        if (g_victorJpegHuffAcTables[i].m_offset)
            ++acTables;
    }
    size = (dcTables + acTables) * sizeof(VictorJpegHuffman);
    if (size) {
        VictorJpegHuffman* huffman = (VictorJpegHuffman*)(calloc(size, 1));
        if (!huffman)
            return BAD_MEM;
        if (dcTables) {
            VictorJpegTable* table = g_victorJpegHuffDcTables;
            do {
                GetHuffTabFromFile(table, huffman);
                ++huffman;
                ++table;
            } while (--dcTables);
        }
        if (acTables) {
            VictorJpegTable* table = g_victorJpegHuffAcTables;
            do {
                GetHuffTabFromFile(table, huffman);
                ++huffman;
                ++table;
            } while (--acTables);
        }
    }
    return 0;
}

// Reads the leading defined quantization tables into one block.
//
// Evidence: repfiles98 0x40c11c.
static int GetQuantTables(void)
{
    unsigned int tables = 0;
    unsigned int i;
    short* quant;
    for (i = 0; i < 4; ++i) {
        if (!g_victorJpegQuantizers[i].m_offset)
            break;
        ++tables;
    }
    if (tables) {
        quant = (short*)(calloc(tables * 64, sizeof(short)));
        if (!quant)
            return BAD_MEM;
        for (i = 0; i < tables; i++) {
            GetQuantTabFromFile(&g_victorJpegQuantizers[i], quant);
            quant += 64;
        }
    }
    return 0;
}


// Evidence: repfiles98 0x40c180.
static void ZeroAllocVars(void)
{
    g_victorJpegQuantizers[0].m_table = 0;
    g_victorJpegHuffDcTables[0].m_table = 0;
    g_victorJpegYccToRgb.m_redFromCr = 0;
    g_victorJpegMcuInfo.m_blockPixels[0] = 0;
}

// A memory file over the caller's buffer (read mode only).
//
// Evidence: repfiles98 0x40c280.
static int victorJpegOpenMemory(unsigned char* buffer, int mode)
{
    int handle = BAD_OPN;
    int i;
    if (!mode) {
        for (i = 0; i < 4; ++i) {
            if (!g_victorJpegMemoryFiles[i].m_handle) {
                handle = i + 1;
                g_victorJpegMemoryFiles[i].m_handle = handle;
                g_victorJpegMemoryFiles[i].m_buffer = buffer;
                g_victorJpegMemoryFiles[i].m_position = 0;
                break;
            }
        }
    }
    return handle;
}


// Decodes the scan MCU by MCU into the bottom-up DIB, clipped to the image
// area.
//
// Evidence: repfiles98 0x40bc20.
OD_ADDRESS(0x00736a80, 0x333)
static int ReadJpg(imgdes* image, JpegData* data,
                   unsigned int columns, unsigned int rows)
{
    int error;
    VictorJpegComponent* comp;
    unsigned int mcuCol;
    unsigned char* lineStart;
    unsigned short pixelWidth;
    int lastRow;
    unsigned char* dst;
    unsigned int mcuRows;
    unsigned int stride;
    unsigned int row;
    unsigned int blk;
    unsigned int width;
    unsigned int startOffset;
    unsigned int mcuStep;
    error = 0;
    pixelWidth = (unsigned short)(image->bmh->biBitCount >> 3);
    __try {
        mcuStep = g_victorJpegMcuInfo.m_mcuWidth * pixelWidth;
        stride = image->buffwidth * g_victorJpegMcuInfo.m_mcuHeight;
        mcuRows = g_victorJpegMcuInfo.m_mcuHeight;
        lastRow = image->bmh->biHeight - image->sty - 1;
        startOffset = image->stx * pixelWidth + lastRow * image->buffwidth;
        lineStart = image->ibuff + startOffset;
        for (row = 0; row < rows; row += g_victorJpegMcuInfo.m_mcuHeight) {
            width = g_victorJpegMcuInfo.m_mcuWidth;
            dst = lineStart;
            mcuCol = 0;
            while (mcuCol < data->width) {
                if (g_victorJpegRestartInfo.m_interval) {
                    if (!g_victorJpegRestartInfo.m_left)
                        FindRestartMarker(data);
                    --g_victorJpegRestartInfo.m_left;
                }
                for (blk = 0; blk < g_victorJpegMcuInfo.m_blocks; ++blk) {
                    comp =
                        &g_victorJpegComponents[g_victorJpegMcuInfo.m_blockComponents[blk] - 1];
                    victorJpegDecodeBlock(g_victorJpegMcuInfo.m_coefficients, comp);
                    dequantize_(comp->m_quant, g_victorJpegMcuInfo.m_coefficients);
                    RevDCT_(g_victorJpegMcuInfo.m_blockPixels[blk],
                            g_victorJpegMcuInfo.m_coefficients);
                }
                DesampleBlocks();
                victorJpegYccToRgb(&g_victorJpegMcuInfo, &g_victorJpegYccToRgb);
                if (g_victorJpegMcuInfo.m_mcuWidth + mcuCol > columns)
                    width = mcuCol > columns ? 0 : columns - mcuCol;
                if (g_victorJpegMcuInfo.m_mcuHeight + row > rows)
                    mcuRows = row > rows ? 0 : rows - row;
                g_victorJpegMcuInfo.m_store(image, dst, width, mcuRows);
                mcuCol += g_victorJpegMcuInfo.m_mcuWidth;
                dst += mcuStep;
            }
            lineStart -= stride;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_victorJpegErrorCode = GetExceptionCode();
        error = BAD_JPEG;
    }
    return error;
}

// Skips to the next restart marker and resets the predictors.
//
// Evidence: repfiles98 0x40d060.
static void FindRestartMarker(JpegData* data)
{
    unsigned int marker;
    int i;
    g_victorJpegBitCount &= 0xf8;
    do {
        do {
            marker = victorJpegGetBits(8);
        } while (marker != 0xff);
        do {
            marker = victorJpegGetBits(8);
        } while (marker == 0xff);
    } while (!marker);
    for (i = 0; i < (int)data->comps; ++i)
        g_victorJpegComponents[i].m_predictor = 0;
    g_victorJpegRestartInfo.m_left = g_victorJpegRestartInfo.m_interval;
}

// Copies each block's pixels into its plane, replicated by the component's
// subsampling.
//
// Evidence: repfiles98 0x40cac8.
OD_ADDRESS(0x00736dc0, 0x169)
static void DesampleBlocks(void)
{
    int width;
    int copy;
    int row;
    unsigned int blk;
    int last;
    int expandY;
    unsigned char* source;
    int expandX;
    unsigned char* dst;
    VictorJpegComponent* compptr;
    int ci;
    last = 0xff;
    width = g_victorJpegMcuInfo.m_mcuWidth;
    for (blk = 0; blk < g_victorJpegMcuInfo.m_blocks; blk++) {
        source = g_victorJpegMcuInfo.m_blockPixels[blk];
        dst = g_victorJpegMcuInfo.m_blockTargets[blk];
        ci = g_victorJpegMcuInfo.m_blockComponents[blk];
        if (last != ci) {
            compptr = &g_victorJpegComponents[ci - 1];
            expandX = g_victorJpegMcuInfo.m_maxHorizontal / compptr->m_horizontal;
            expandY = g_victorJpegMcuInfo.m_maxVertical / compptr->m_vertical;
            copy = compptr->m_horizontal == g_victorJpegMcuInfo.m_maxHorizontal
                && compptr->m_vertical == g_victorJpegMcuInfo.m_maxVertical;
            last = ci;
        }
        __asm {
            push edi
            push esi
            cld
            mov esi, source
            mov edi, dst
            mov row, 8
            cmp copy, 0
            je expand
            mov eax, width
            sub eax, 8
        nextCopy:
            dec row
            jl done
            mov ecx, 2
            rep movsd
            add edi, eax
            jmp nextCopy
        expand:
            mov edx, expandX
        nextRow:
            dec row
            jl done
            mov ebx, 8
        nextPixel:
            dec ebx
            jl repeatRows
            mov ecx, edx
            lodsb
            rep stosb
            jmp nextPixel
        repeatRows:
            push esi
            mov ebx, expandY
        nextRepeat:
            dec ebx
            je rowDone
            mov ecx, width
            mov esi, edi
            sub esi, ecx
            rep movsb
            jmp nextRepeat
        rowDone:
            pop esi
            jmp nextRow
        }
    done:
        __asm {
            pop esi
            pop edi
        }
    }
}

// The next bits of the entropy-coded data, skipping stuffed zero bytes.
//
// Evidence: repfiles98 0x40d184.
OD_ADDRESS(0x00736f30, 0x128)
static unsigned int victorJpegGetBits(int count)
{
    do {
        unsigned short value;
        if (g_victorJpegFileBuffer.m_position >= g_victorJpegFileBuffer.m_limit)
            GetMoreData();
        value = g_victorJpegFileBuffer.m_data[g_victorJpegFileBuffer.m_position];
        ++g_victorJpegFileBuffer.m_position;
        if (value == 0xff && !g_victorJpegFileBuffer.m_data[g_victorJpegFileBuffer.m_position])
            ++g_victorJpegFileBuffer.m_position;
        g_victorJpegBitBuffer <<= 8;
        g_victorJpegBitBuffer |= value;
        g_victorJpegBitCount += 8;
    } while (g_victorJpegBitCount <= 24);
    g_victorJpegBitCount -= count;
    return (g_victorJpegBitBuffer >> g_victorJpegBitCount) & ((1 << count) - 1);
}

// Accepts baseline and extended sequential frames of one or three 8-bit
// components whose tables are all defined, read into an image of the
// matching depth.
//
// Evidence: repfiles98 0x40be60.
OD_ADDRESS(0x00737060, 0x169)
static int check_jpeg(imgdes* image, JpegData* data)
{
    unsigned short i;
    if (data->ftype != 0 && data->ftype != 1) {
        g_victorJpegErrorCode = 0xe000007a;
        return BAD_JPEG;
    }
    if (data->width >= 0x8000 || data->length >= 0x8000 || !data->length)
        return BAD_RANGE;
    if (data->comps != 1 && data->comps != 3) {
        g_victorJpegErrorCode = 0xe0000079;
        return BAD_JPEG;
    }
    if (data->precision != 8) {
        g_victorJpegErrorCode = 0xe0000070;
        return BAD_JPEG;
    }
    if (g_victorJpegMcuInfo.m_blocks > 10) {
        g_victorJpegErrorCode = 0xe0000077;
        return BAD_JPEG;
    }
    for (i = 0; i < data->comps; ++i) {
        if (g_victorJpegComponents[i].m_horizontal < 1
            || g_victorJpegComponents[i].m_horizontal > 4
            || g_victorJpegComponents[i].m_vertical < 1
            || g_victorJpegComponents[i].m_vertical > 4
            || g_victorJpegComponents[i].m_quantSelector > 3
            || !g_victorJpegComponents[i].m_quant
            || g_victorJpegComponents[i].m_dcSelector > 3
            || !g_victorJpegComponents[i].m_dc
            || g_victorJpegComponents[i].m_acSelector > 3
            || !g_victorJpegComponents[i].m_ac) {
            g_victorJpegErrorCode = 0xe0000076;
            return BAD_JPEG;
        }
    }
    if (image->bmh->biBitCount == victorIndexedColor) {
        if (g_colorModel != 2)
            return BAD_BPP;
    } else if (g_colorModel != 0) {
        return BAD_BPP;
    }
    return 0;
}

// Reads one quantization table at its noted offset.
//
// Evidence: repfiles98 0x40d2bc.
static void GetQuantTabFromFile(VictorJpegTable* table, short* quant)
{
    // Read 128 bytes for either precision.
    //
    // Evidence: The DLL reserves 136 bytes. The DOS reader also requests
    // 128.
    unsigned char values[136];
    unsigned char* bytes;
    short* words;
    int i;
    table->m_table = quant;
    g_victorSeekFn(g_victorJpegFileBuffer.m_file, table->m_offset, 0);
    g_victorReadFn(g_victorJpegFileBuffer.m_file, values, 128);
    bytes = values;
    words = (short*)values;
    for (i = 64; i; --i) {
        int value;
        if (table->m_info) {
            // The high byte is shifted as a signed short.
            value = (unsigned short)(*words << 8) | (unsigned short)(*words >> 8);
            words++;
        } else {
            value = *bytes++;
        }
        *quant++ = (short)value;
    }
}

// Reads one Huffman table at its noted offset.
//
// Evidence: repfiles98 0x40d344.
OD_ADDRESS(0x007371d0, 0x64)
static void GetHuffTabFromFile(VictorJpegTable* table, VictorJpegHuffman* huffman)
{
    unsigned char values[0x140];
    table->m_table = huffman;
    g_victorSeekFn(g_victorJpegFileBuffer.m_file, table->m_offset, 0);
    g_victorReadFn(g_victorJpegFileBuffer.m_file, values, sizeof(values));
    BuildHuffTable(values, values + 16, table->m_info,
                   (VictorJpegHuffman*)table->m_table, 1);
}

// Write a sequential JFIF image. Indexed colour expands to three
// components. Greyscale uses one. A failed file is deleted.
//
// Evidence: Victor 4.11 0x40d4f0 writes directly to a file. The 4.12 DLL
// shares its writer with savejpgtobuffer and has four extra memory
// output records absent from Complete.
OD_ADDRESS(0x00737240, 0x3fc)
int _export WINAPI savejpg(const char* fname, imgdes* srcimg, int cmp)
{
    OFSTRUCT file;
    int components;
    int status = checkrange_(srcimg);
    if (status)
        return status;
    ENTER_CRITICAL_SECTION(g_victorLock4);
    g_victorJpegFileBuffer.m_file = OpenFile(fname, &file, OF_CREATE | OF_SHARE_EXCLUSIVE);
    if (g_victorJpegFileBuffer.m_file < 0) {
        status = BAD_CRT;
    } else {
        int width;
        int height;
        components = 3;
        g_colorModel = 0;
        if (srcimg->bmh->biBitCount == victorIndexedColor) {
            if (srcimg->imgtype & IMGTYPE_GRAYSCALE) {
                components = 1;
                g_colorModel = 2;
            } else {
                g_colorModel = 1;
            }
        }
        ZeroAllocVars();
        width = CALC_WIDTH(srcimg);
        height = CALC_HEIGHT(srcimg);
        status = CreateQuantTables(cmp);
        if (!status) {
            status = CreateHuffTables();
            if (!status) {
                status = InitSaveJpeg(components);
                if (!status) {
                    status = write_jpeg_header(height, width);
                    if (!status) {
                        status = WriteJpg(srcimg, width, height);
                        if (!status
                            && _lwrite(g_victorJpegFileBuffer.m_file,
                                       (const char*)g_victorJpegEndOfImage, 2) != 2)
                            status = BAD_DSK;
                    }
                }
            }
        }
        FreeAll();
        _lclose(g_victorJpegFileBuffer.m_file);
        if (status)
            OpenFile(fname, &file, OF_DELETE);
    }
    LEAVE_CRITICAL_SECTION(g_victorLock4);
    return status;
}

// A colour MCU covers 16 x 16 pixels. Each numbered block contains
// 8 x 8 samples. Each chroma block covers the whole MCU.
//
//    Y          Cb      Cr
//   +---+---+   +---+   +---+
//   | 0 | 1 |   | 4 |   | 5 |
//   +---+---+   +---+   +---+
//   | 2 | 3 |
//   +---+---+
//
// Evidence: repfiles98 0x40dd78
static int InitSaveJpeg(unsigned int components)
{
    int selector;
    int sampling;
    unsigned int i;
    memset(g_victorJpegComponents, 0, sizeof(g_victorJpegComponents));
    selector = 0;
    g_victorJpegFileBuffer.m_position = 0;
    for (i = 0; i < components; i++) {
        if (i == 0 && components > 1)
            sampling = 2;
        else
            sampling = 1;
        g_victorJpegComponents[i].m_horizontal = (unsigned char)sampling;
        g_victorJpegComponents[i].m_vertical = (unsigned char)sampling;
        g_victorJpegComponents[i].m_quantSelector = (unsigned char)selector;
        g_victorJpegComponents[i].m_quant = (short*)g_victorJpegQuantizers[selector].m_table;
        g_victorJpegComponents[i].m_dcSelector = (unsigned char)selector;
        g_victorJpegComponents[i].m_dc = (VictorJpegHuffman*)g_victorJpegHuffDcTables[selector].m_table;
        g_victorJpegComponents[i].m_acSelector = (unsigned char)selector;
        g_victorJpegComponents[i].m_ac = (VictorJpegHuffman*)g_victorJpegHuffAcTables[selector].m_table;
        selector = 1;
    }
    return InitMcuInfo(components);
}


// Builds the four standard Huffman tables for encoding.
//
// Evidence: repfiles98 0x40de20.
static int CreateHuffTables(void)
{
    VictorJpegHuffman* huffman;
    g_victorJpegBitBuffer = 0;
    g_victorJpegBitCount = 0;
    huffman = (VictorJpegHuffman*)(calloc(4 * sizeof(VictorJpegHuffman), 1));
    if (!huffman)
        return BAD_MEM;
    g_victorJpegHuffDcTables[0].m_table = huffman;
    BuildHuffTable(g_victorJpegDcLuminanceBits, g_victorJpegDcLuminanceValues, 12,
                   huffman, 0);
    g_victorJpegHuffAcTables[0].m_table = huffman + 1;
    BuildHuffTable(g_victorJpegAcLuminanceBits, g_victorJpegAcLuminanceValues, 162,
                   huffman + 1, 0);
    g_victorJpegHuffDcTables[1].m_table = huffman + 2;
    BuildHuffTable(g_victorJpegDcChrominanceBits, g_victorJpegDcChrominanceValues, 12,
                   huffman + 2, 0);
    g_victorJpegHuffAcTables[1].m_table = huffman + 3;
    BuildHuffTable(g_victorJpegAcChrominanceBits, g_victorJpegAcChrominanceValues, 162,
                   huffman + 3, 0);
    return 0;
}

// The quality (1..100) as the IJG percentage scale of the standard tables.
//
// Evidence: repfiles98 0x40ded8.
static int CreateQuantTables(int quality)
{
    int scale;
    short* quant;
    if (quality <= 0)
        quality = 1;
    else if (quality > 100)
        quality = 100;
    if (quality < 50)
        scale = 5000 / quality;
    else
        scale = 200 - (quality << 1);
    quant = (short*)(calloc(0x80, sizeof(short)));
    if (!quant)
        return BAD_MEM;
    DivQTab(&g_victorJpegQuantizers[0], quant,
            g_victorJpegLuminanceQuantizer, scale);
    DivQTab(&g_victorJpegQuantizers[1], quant + 64,
            g_victorJpegChrominanceQuantizer, scale);
    return 0;
}

// Encodes the bottom-up DIB area MCU by MCU, padding the partial MCUs at the
// right and bottom edges.
//
// Evidence: repfiles98 0x40d7ec.
OD_ADDRESS(0x00737640, 0x6f6)
static int WriteJpg(imgdes* image, unsigned int width, unsigned int height)
{
    int error;
    VictorJpegComponent* comp;
    unsigned int mcuCol;
    unsigned int pixelWidth;
    int lastRow;
    unsigned char* pix;
    unsigned char* begin;
    unsigned int mcuColumns;
    unsigned int rowStep;
    int partial;
    unsigned int mcuRows;
    unsigned int row;
    unsigned int blk;
    unsigned int startOffset;
    unsigned int mcuStep;
    error = 0;
    pixelWidth = image->bmh->biBitCount >> 3;
    __try {
        mcuStep = g_victorJpegMcuInfo.m_mcuWidth * pixelWidth;
        rowStep = image->buffwidth * g_victorJpegMcuInfo.m_mcuHeight;
        mcuRows = g_victorJpegMcuInfo.m_mcuHeight;
        lastRow = image->bmh->biHeight - image->sty - 1;
        startOffset = image->stx * pixelWidth + lastRow * image->buffwidth;
        begin = image->ibuff + startOffset;
        for (row = 0; row < height; row += g_victorJpegMcuInfo.m_mcuHeight) {
            mcuColumns = g_victorJpegMcuInfo.m_mcuWidth;
            pix = begin;
            partial = 0;
            for (mcuCol = 0; mcuCol < width; mcuCol += g_victorJpegMcuInfo.m_mcuWidth) {
                if (g_victorJpegMcuInfo.m_mcuWidth + mcuCol > width) {
                    mcuColumns = width - mcuCol;
                    partial = 1;
                }
                if (g_victorJpegMcuInfo.m_mcuHeight + row > height) {
                    mcuRows = height - row;
                    partial = 1;
                }
                g_victorJpegMcuInfo.m_fetch(image, pix, mcuColumns, mcuRows);
                pix += mcuStep;
                if (partial)
                    ExpandBlock(mcuColumns, mcuRows);
                ConvertRGBToYCC();
                SampleBlocks();
                for (blk = 0; blk < g_victorJpegMcuInfo.m_blocks; ++blk) {
                    FwdDCT_(g_victorJpegMcuInfo.m_coefficients,
                            g_victorJpegMcuInfo.m_blockPixels[blk]);
                    comp = &g_victorJpegComponents[g_victorJpegMcuInfo.m_blockComponents[blk] - 1];
                    quantize_(comp->m_quant, g_victorJpegMcuInfo.m_coefficients);
                    compress(g_victorJpegMcuInfo.m_coefficients, comp);
                }
            }
            begin -= rowStep;
        }
        outBits(0x7f, 7);
        if (_lwrite(g_victorJpegFileBuffer.m_file, (const char*)g_victorJpegFileBuffer.m_data,
                    g_victorJpegFileBuffer.m_position)
            != g_victorJpegFileBuffer.m_position)
            error = BAD_DSK;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_victorJpegErrorCode = GetExceptionCode();
        error = BAD_DSK;
    }
    return error;
}


// Copy each block from its plane. If the component uses subsampling, average
// the corresponding rectangle of input pixels and round to the nearest byte.
//
// Evidence: repfiles98 0x40e580. Both paths in the inlined loop count eight
// rows at EBP-0xa8. Local spellings are inferred from the VC5 frame.
static void SampleBlocks(void)
{
    unsigned int blk;
    unsigned char* srcbuf;
    int index, previndex;
    VictorJpegComponent* comp;
    int copyflag;
    unsigned int xfactor, yfactor;
    unsigned char* dptr;
    unsigned char* colptr;
    unsigned int nPixels;
    unsigned int xx, yy;
    unsigned int x, y;
    unsigned char* rowptr;
    unsigned int incr;
    unsigned int sum, rounder;
    previndex = 0xff;
    for (blk = 0; blk < g_victorJpegMcuInfo.m_blocks; ++blk) {
        dptr = g_victorJpegMcuInfo.m_blockPixels[blk];
        srcbuf = g_victorJpegMcuInfo.m_blockTargets[blk];
        index = g_victorJpegMcuInfo.m_blockComponents[blk];
        if (previndex != index) {
            comp = &g_victorJpegComponents[index - 1];
            xfactor = g_victorJpegMcuInfo.m_maxHorizontal / comp->m_horizontal;
            yfactor = g_victorJpegMcuInfo.m_maxVertical / comp->m_vertical;
            nPixels = yfactor * xfactor;
            rounder = nPixels >> 1;
            copyflag = comp->m_horizontal == g_victorJpegMcuInfo.m_maxHorizontal
                && comp->m_vertical == g_victorJpegMcuInfo.m_maxVertical;
            previndex = index;
        }
        if (copyflag) {
            for (yy = 0; yy < 8; ++yy) {
                memcpy(dptr, srcbuf, 8);
                srcbuf += g_victorJpegMcuInfo.m_mcuWidth;
                dptr += 8;
            }
        } else {
            incr = g_victorJpegMcuInfo.m_mcuWidth * yfactor;
            for (yy = 0; yy < 8; ++yy) {
                colptr = srcbuf;
                for (xx = 0; xx < 8; ++xx) {
                    rowptr = colptr;
                    sum = 0;
                    for (y = 0; y < yfactor; ++y) {
                        for (x = 0; x < xfactor; ++x)
                            sum += rowptr[x];
                        rowptr += g_victorJpegMcuInfo.m_mcuWidth;
                    }
                    *dptr++ = (unsigned char)((rounder + sum) / nPixels);
                    colptr += xfactor;
                }
                srcbuf += incr;
            }
        }
    }
}

// Converts the MCU's RGB planes to YCbCr in place (14-bit fractions of ITU-R
// BT.601).
//
// Evidence: repfiles98 0x40e710.
static void ConvertRGBToYCC(void)
{
    unsigned char* bluePos;
    unsigned char* redPos;
    unsigned char* cbPtr;
    int k;
    int lum;
    int len;
    unsigned char* yPlane;
    unsigned char* g;
    int cb;
    int cr;
    unsigned char* crPtr;
    if (g_victorJpegMcuInfo.m_components < 3)
        return;
    yPlane = g_victorJpegMcuInfo.m_planes[0];
    redPos = g_victorJpegMcuInfo.m_planes[0];
    cbPtr = g_victorJpegMcuInfo.m_planes[1];
    g = g_victorJpegMcuInfo.m_planes[1];
    crPtr = g_victorJpegMcuInfo.m_planes[2];
    bluePos = g_victorJpegMcuInfo.m_planes[2];
    len = g_victorJpegMcuInfo.m_mcuWidth * g_victorJpegMcuInfo.m_mcuHeight;
    for (k = 0; k < len; k++) {
        lum = (*redPos * 4899 + *g * 9617 + *bluePos * 1868 + 0x2000) >> 14;
        cb = (((*bluePos + 0x100) << 13) - *g * 5427 - *redPos * 2765) >> 14;
        cr = (((*redPos + 0x100) << 13) - *g * 6860 - *bluePos * 1332) >> 14;
        *yPlane++ = (unsigned char)lum;
        *cbPtr++ = (unsigned char)cb;
        *crPtr++ = (unsigned char)cr;
        redPos++;
        g++;
        bluePos++;
    }
}


// Fills a partial MCU's planes by repeating the last column and the last
// row.
//
// Evidence: repfiles98 0x40e854.
static void ExpandBlock(unsigned int columns, unsigned int rows)
{
    unsigned int plane;
    unsigned char* src;
    unsigned char* dest;
    unsigned int row;
    int value;
    for (plane = 0; plane < g_victorJpegMcuInfo.m_components; ++plane) {
        if (columns && columns < g_victorJpegMcuInfo.m_mcuWidth) {
            dest = g_victorJpegMcuInfo.m_planes[plane];
            for (row = 0; row < rows; ++row) {
                value = dest[columns - 1];
                memset(dest + columns, value, g_victorJpegMcuInfo.m_mcuWidth - columns);
                dest += g_victorJpegMcuInfo.m_mcuWidth;
            }
        }
        if (rows && rows < g_victorJpegMcuInfo.m_mcuHeight) {
            src = g_victorJpegMcuInfo.m_planes[plane] + (rows - 1) * g_victorJpegMcuInfo.m_mcuWidth;
            dest = src + g_victorJpegMcuInfo.m_mcuWidth;
            for (row = rows; row < g_victorJpegMcuInfo.m_mcuHeight; ++row) {
                memcpy(dest, src, g_victorJpegMcuInfo.m_mcuWidth);
                dest += g_victorJpegMcuInfo.m_mcuWidth;
            }
        }
    }
}


// The YCbCr to RGB terms for every chroma value (ITU-R BT.601 factors in
// 14-bit fractions of the doubled, centred value).
//
// Evidence: repfiles98 0x40eacc.
OD_ADDRESS(0x00737d40, 0x11e)
static int InitYCCToRGB(void)
{
    unsigned char* tables = (unsigned char*)(calloc(0xc00, 1));
    int i;
    if (!tables)
        return BAD_MEM;
    g_victorJpegYccToRgb.m_redFromCr = (short*)tables;
    g_victorJpegYccToRgb.m_blueFromCb = (short*)(tables + 0x200);
    g_victorJpegYccToRgb.m_greenFromCr = (long*)(tables + 0x400);
    g_victorJpegYccToRgb.m_greenFromCb = (long*)(tables + 0x800);
    for (i = 0; i < 256; ++i) {
        int value = i * 2 - 255;
        g_victorJpegYccToRgb.m_redFromCr[i] = (short)((value * 22970 / 2 + 0x2000) / 16384);
        g_victorJpegYccToRgb.m_blueFromCb[i] = (short)((value * 29032 / 2 + 0x2000) / 16384);
        g_victorJpegYccToRgb.m_greenFromCb[i] = -value * 5638 / 2;
        g_victorJpegYccToRgb.m_greenFromCr[i] = 0x2000 - value * 11700 / 2;
    }
    return 0;
}

// Appends bits to the entropy-coded data, stuffing a zero after each 0xff
// and flushing the buffer when nearly full.
//
// Evidence: repfiles98 0x40e070.
OD_ADDRESS(0x00737e60, 0xda)
static void outBits(unsigned long code, int size)
{
    unsigned long bits;
    int count;
    if (!size)
        return;
    bits = code & ((1 << size) - 1);
    count = g_victorJpegBitCount + size;
    bits <<= 32 - count;
    bits |= g_victorJpegBitBuffer;
    while (count >= 8) {
        unsigned int value;
        if (g_victorJpegFileBuffer.m_position >= 0xfff0) {
            if (_lwrite(g_victorJpegFileBuffer.m_file, (const char*)g_victorJpegFileBuffer.m_data,
                        g_victorJpegFileBuffer.m_position)
                != g_victorJpegFileBuffer.m_position)
                RaiseException(0x27, 0, 0, 0);
            g_victorJpegFileBuffer.m_position = 0;
        }
        value = bits >> 24;
        g_victorJpegFileBuffer.m_data[g_victorJpegFileBuffer.m_position] = (unsigned char)value;
        ++g_victorJpegFileBuffer.m_position;
        if (value == 0xff) {
            g_victorJpegFileBuffer.m_data[g_victorJpegFileBuffer.m_position] = 0;
            ++g_victorJpegFileBuffer.m_position;
        }
        bits <<= 8;
        count -= 8;
    }
    g_victorJpegBitBuffer = bits;
    g_victorJpegBitCount = count;
}

// Encode the DC difference first, followed by runs of zero AC coefficients
// and the next nonzero value.
//
// Evidence: repfiles98 0x40e148.
OD_ADDRESS(0x00737f40, 0x132)
static void compress(short* coefficients, VictorJpegComponent* component)
{
    VictorJpegHuffman* dc = component->m_dc;
    VictorJpegHuffman* ac = component->m_ac;
    int value = coefficients[0];
    int bits;
    int magnitude;
    int size;
    unsigned int run;
    short* coefficient;
    int i;
    coefficients[0] -= component->m_predictor;
    component->m_predictor = (short)value;
    bits = coefficients[0];
    magnitude = bits;
    if (bits < 0) {
        magnitude = -magnitude;
        --bits;
    }
    size = 0;
    while (magnitude) {
        ++size;
        magnitude >>= 1;
    }
    outBits(dc->m_codes[size], dc->m_sizes[size]);
    outBits(bits, (char)size);
    run = 0;
    coefficient = coefficients + 1;
    for (i = 63; i; --i, ++coefficient) {
        unsigned int symbol;
        bits = *coefficient;
        if (!bits) {
            ++run;
            continue;
        }
        while (run > 15) {
            outBits(ac->m_codes[0xf0], ac->m_sizes[0xf0]);
            run -= 16;
        }
        magnitude = bits;
        if (bits < 0) {
            magnitude = -magnitude;
            --bits;
        }
        size = 1;
        while (magnitude >>= 1)
            ++size;
        symbol = (run << 4) + size;
        outBits(ac->m_codes[symbol], ac->m_sizes[symbol]);
        outBits(bits, (char)size);
        run = 0;
    }
    if (run > 0)
        outBits(ac->m_codes[0], ac->m_sizes[0]);
}

// Scale and clamp the standard table. Any value above 255 requires 16-bit
// entries.
//
// Evidence: repfiles98 0x40ebc4.
OD_ADDRESS(0x00738080, 0x75)
static void DivQTab(VictorJpegTable* table, short* quant,
                    const unsigned char* base, int scale)
{
    int i;
    table->m_table = quant;
    table->m_info = 0;
    for (i = 64; i; --i) {
        int value = (*base++ * scale + 50) / 100;
        if (value <= 0)
            value = 1;
        else if (value > 0x7fff)
            value = 0x7fff;
        if (value > 255)
            table->m_info = 1;
        *quant++ = (short)value;
    }
}

// Evidence: repfiles98 0x40ec3c (exported).
OD_ADDRESS(0x00738100, 0x51)
int _export WINAPI jpeginfo(const char* fname, JpegData* jdat)
{
    int status;
    ENTER_CRITICAL_SECTION(g_victorLock4);
    status = victorJpegReadHeader(fname, 0, jdat);
    LEAVE_CRITICAL_SECTION(g_victorLock4);
    return status;
}

// Evidence: repfiles98 0x40ec88 (exported).
OD_ADDRESS(0x00738160, 0x51)
int _export WINAPI jpeginfofrombuffer(unsigned char* buff, JpegData* jinfo)
{
    int status;
    ENTER_CRITICAL_SECTION(g_victorLock4);
    status = victorJpegReadHeader(0, buff, jinfo);
    LEAVE_CRITICAL_SECTION(g_victorLock4);
    return status;
}

// Evidence: repfiles98 0x40ecd4.
VA(0x006046a0, 0x1f)  // g_victorModuleCleanups[4]; external Victor library
VA_AT(h3maped, 0x004fcee0, 0x1f)
VA_AT(h3ccmped, 0x00463c40, 0x1f)
OD_ADDRESS(0x007381c0, 0x1f)
void __cdecl victorDestroyLock4(void)
{
    if (g_victorLock4.initialized) {
        DeleteCriticalSection(&g_victorLock4.cs);
        g_victorLock4.initialized = 0;
    }
}

// Read markers up to the start of the scan. Remember table offsets
// for the second pass. Component IDs start at zero or one.
//
// Evidence: repfiles98 0x40c2d4. The archive checks each component index before
// filling its table selectors. The local names are inferred from the
// operations and VC5 exception frame.
OD_ADDRESS(0x007381e0, 0x99c)
static int victorJpegReadHeader(const char* filename, unsigned char* buffer,
                                JpegData* data)
{
    OFSTRUCT reOpenBuff;
    unsigned char* pmark;
    VictorJpegFrameHeader* frameptr;
    VictorJpegScanHeader* scanptr;
    VictorJpegAppHeader* app0;
    VictorJpegRestartHeader* restartptr;
    VictorJpegSegment* segmentptr;
    unsigned int i, ident, sample, hufftables;
    int firstcompid;
    unsigned int markerlen;
    long fileoffset;
    int checkSOI, checkJFIF;
    int rcode;
    rcode = BAD_JPEG;
    checkSOI = 1;
    checkJFIF = 1;
    fileoffset = 0;
    if (!filename) {
        if (IsBadHugeReadPtr(buffer, 100) == 1)
            return BAD_PTR;
        g_victorJpegFileBuffer.m_file = victorJpegOpenMemory(buffer, 0);
        if (g_victorJpegFileBuffer.m_file < 0)
            return BAD_OPN;
        victorJpegUseMemoryInput();
    } else {
        g_victorJpegFileBuffer.m_file = OpenFile(filename, &reOpenBuff, OF_SHARE_DENY_WRITE);
        if (g_victorJpegFileBuffer.m_file < 0)
            return BAD_OPN;
        victorJpegUseFileInput();
    }
    memset(data, 0, sizeof(*data));
    data->ftype = -1;
    memset(g_victorJpegHuffDcTables, 0, sizeof(g_victorJpegHuffDcTables));
    memset(g_victorJpegHuffAcTables, 0, sizeof(g_victorJpegHuffAcTables));
    memset(g_victorJpegQuantizers, 0, sizeof(g_victorJpegQuantizers));
    memset(g_victorJpegComponents, 0, sizeof(g_victorJpegComponents));
    g_victorJpegRestartInfo.m_interval = 0;
    g_victorJpegFileBuffer.m_data = (unsigned char*)(malloc(0x10000));
    if (!g_victorJpegFileBuffer.m_data) {
        rcode = BAD_MEM;
    } else {
        g_victorJpegFileBuffer.m_position = 0;
        g_victorJpegFileBuffer.m_limit = 0;
        g_victorJpegFileBuffer.m_filled = 0;
        g_victorJpegFileBuffer.m_emptyReads = 0;
        __try {
            for (;;) {
                if (g_victorJpegFileBuffer.m_position >= g_victorJpegFileBuffer.m_limit)
                    GetMoreData();
                if (g_victorJpegFileBuffer.m_data[g_victorJpegFileBuffer.m_position] == 0xff) {
                    pmark = g_victorJpegFileBuffer.m_data + g_victorJpegFileBuffer.m_position;
                    if (checkSOI == 1) {
                        if (*(unsigned short*)pmark != 0xd8ff)
                            break;
                        checkSOI = 0;
                    }
                    switch (*(unsigned short*)pmark) {
                    case 0x00ff: case 0x01ff:
                    case 0xd0ff: case 0xd1ff: case 0xd2ff: case 0xd3ff: case 0xd4ff:
                    case 0xd5ff: case 0xd6ff: case 0xd7ff: case 0xd8ff: case 0xffff:
                        g_victorJpegFileBuffer.m_position += 2;
                        fileoffset += 2;
                        continue;
                    case 0xc0ff: case 0xc1ff: case 0xc2ff: case 0xc3ff:
                    case 0xc9ff: case 0xcaff: case 0xcbff:
                        frameptr = (VictorJpegFrameHeader*)pmark;
                        markerlen = victorJpegSegmentLength(&frameptr->m_segment);
                        i = *(unsigned short*)pmark >> 8;
                        if (i >= 0xc0 && i <= 0xcb)
                            data->ftype = i & 0xf;
                        data->precision = frameptr->m_precision;
                        data->length = victorJpegBigEndian16(frameptr->m_height);
                        data->width = victorJpegBigEndian16(frameptr->m_width);
                        data->comps = frameptr->m_components;
                        data->vbitcount = data->comps == 1 ? 8 : 24;
                        firstcompid = frameptr->m_component[0].m_id != 0;
                        for (i = 0; i < frameptr->m_components; i++) {
                            ident = frameptr->m_component[i].m_id - firstcompid;
                            sample = frameptr->m_component[i].m_sampling;
                            // Retail bug: the sampling is stored before the
                            // identifier is range-checked.
                            data->sampFac[ident] = sample;
                            if (ident <= 3) {
                                g_victorJpegComponents[ident].m_horizontal = (unsigned char)(sample >> 4);
                                g_victorJpegComponents[ident].m_vertical = (unsigned char)(sample & 0xf);
                                g_victorJpegComponents[ident].m_quantSelector = frameptr->m_component[i].m_quant;
                            }
                        }
                        g_victorJpegFileBuffer.m_position += markerlen + 2;
                        fileoffset += markerlen + 2;
                        continue;
                    case 0xd9ff:
                        rcode = BAD_JPEG;
                        goto done;
                    case 0xdaff:
                        scanptr = (VictorJpegScanHeader*)pmark;
                        firstcompid = scanptr->m_component[0].m_id != 0;
                        for (i = 0; i < scanptr->m_components; i++) {
                            ident = scanptr->m_component[i].m_id - firstcompid;
                            hufftables = scanptr->m_component[i].m_tables;
                            if (ident <= 3) {
                                g_victorJpegComponents[ident].m_dcSelector = (unsigned char)(hufftables >> 4);
                                g_victorJpegComponents[ident].m_acSelector = (unsigned char)(hufftables & 0xf);
                            }
                        }
                        g_victorJpegScanStartOffset = fileoffset + scanptr->m_components * 2 + 8;
                        rcode = 0;
                        goto done;
                    case 0xe0ff:
                        app0 = (VictorJpegAppHeader*)pmark;
                        if (checkJFIF == 1
                            && lstrcmpA(app0->m_identifier, g_victorJfifIdentifier))
                            goto failed;
                        checkJFIF = 0;
                        markerlen = victorJpegSegmentLength(&app0->m_segment);
                        g_victorJpegFileBuffer.m_position += markerlen + 2;
                        fileoffset += markerlen + 2;
                        continue;
                    }
                    segmentptr = (VictorJpegSegment*)pmark;
                    markerlen = victorJpegSegmentLength(segmentptr);
                    if (g_victorJpegFileBuffer.m_position + markerlen > g_victorJpegFileBuffer.m_limit)
                        GetMoreData();
                    switch (segmentptr->m_marker) {
                    case 0xc4ff:
                        GetHtabOffsets((unsigned char*)segmentptr, fileoffset);
                        break;
                    case 0xdbff:
                        GetQtabOffsets((unsigned char*)segmentptr, fileoffset);
                        break;
                    case 0xddff:
                        restartptr = (VictorJpegRestartHeader*)pmark;
                        g_victorJpegRestartInfo.m_interval = victorJpegRestartLength(restartptr);
                        break;
                    }
                    g_victorJpegFileBuffer.m_position += markerlen + 2;
                    fileoffset += markerlen + 2;
                } else {
                    ++g_victorJpegFileBuffer.m_position;
                    ++fileoffset;
                }
            }
            goto done;
        failed:
            rcode = BAD_JPEG;
        done:;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            g_victorJpegErrorCode = GetExceptionCode();
            rcode = BAD_JPEG;
        }
        free(g_victorJpegFileBuffer.m_data);
    }
    g_victorCloseFn(g_victorJpegFileBuffer.m_file);
    return rcode;
}

// JPEG's code generation (ITU T.81 Annex C), plus the decoder's bounds
// (Annex F.2.2.3) when asked.
//
// Evidence: repfiles98 0x40d3a4.
OD_ADDRESS(0x00738b80, 0x1b4)
static void BuildHuffTable(const unsigned char* bits, const unsigned char* values,
                           int count, VictorJpegHuffman* huffman, int decoder)
{
    unsigned char sizes[257];
    unsigned short codes[257];
    int total;
    int length;
    int position;
    unsigned int size;
    unsigned short code;
    memcpy(&huffman->m_bits[1], bits, 16);
    memcpy(huffman->m_values, values, count);
    position = 0;
    for (length = 1; length <= 16; ++length) {
        int j;
        for (j = 1; j <= huffman->m_bits[length]; ++j)
            sizes[position++] = (unsigned char)length;
    }
    sizes[position] = 0;
    total = position;
    position = 0;
    size = sizes[0];
    code = 0;
    while (sizes[position]) {
        while (sizes[position] == (unsigned char)size)
            codes[position++] = code++;
        code <<= 1;
        ++size;
    }
    for (position = 0; position < total; ++position) {
        int value = values[position];
        huffman->m_codes[value] = codes[position];
        huffman->m_sizes[value] = sizes[position];
    }
    if (decoder) {
        position = 0;
        for (length = 1; length <= 16; ++length) {
            if (huffman->m_bits[length]) {
                huffman->m_valuePointer[length] = (unsigned short)position;
                huffman->m_minCode[length] = codes[position];
                position += huffman->m_bits[length];
                huffman->m_maxCode[length] = codes[position - 1];
            } else {
                huffman->m_maxCode[length] = -1;
            }
        }
        huffman->m_maxCode[17] = 0xfffff;
    }
}

// SOI, the JFIF APP0, the quantization tables, the frame, the standard
// Huffman tables (ITU T.81 Annex K.3) and the scan header, written in one
// block. The frame and scan lengths include the two marker bytes. The
// quantization length excludes them.
//
// Evidence: repfiles98 0x40da3c.
OD_ADDRESS(0x00738d40, 0x448)
static int write_jpeg_header(int height, int width)
{
    int used;
    int status = 0;
    unsigned char* header = (unsigned char*)(calloc(0x2fd, 1));
    if (!header) {
        status = BAD_MEM;
    } else {
        unsigned int size;
        unsigned int quantLength;
        unsigned int frameLength;
        unsigned int scanLength;
        unsigned char* marker;
        unsigned int i;
        *(unsigned short*)header = 0xd8ff;
        marker = header + 2;
        *(unsigned short*)marker = 0xe0ff;
        *(unsigned short*)(marker + 2) = 0x1000;
        memcpy(marker + 4, g_victorJfifIdentifier, 5);
        *(unsigned short*)(marker + 9) = 0x101;
        *(unsigned short*)(marker + 12) = 0x100;
        *(unsigned short*)(marker + 14) = 0x100;
        marker = header + 0x14;
        *(unsigned short*)marker = 0xdbff;
        size = g_victorJpegQuantizers[0].m_info ? 0x80 : 0x40;
        quantLength = size + 3;
        *(unsigned short*)(marker + 2) =
            (unsigned short)((quantLength << 8) | (quantLength >> 8));
        used = size + 0x19;
        marker[4] = (unsigned char)(g_victorJpegQuantizers[0].m_info << 4);
        AddQtabToBuff(&g_victorJpegQuantizers[0], marker + 5);
        if (g_victorJpegMcuInfo.m_components > 1) {
            marker = header + used;
            *(unsigned short*)marker = 0xdbff;
            size = g_victorJpegQuantizers[1].m_info ? 0x80 : 0x40;
            quantLength = size + 3;
            *(unsigned short*)(marker + 2) =
                (unsigned short)((quantLength << 8) | (quantLength >> 8));
            used += size + 5;
            marker[4] = (unsigned char)((g_victorJpegQuantizers[1].m_info << 4) + 1);
            AddQtabToBuff(&g_victorJpegQuantizers[1], marker + 5);
        }
        marker = header + used;
        *(unsigned short*)marker =
            (g_victorJpegQuantizers[0].m_info | g_victorJpegQuantizers[1].m_info) ? 0xc1ff : 0xc0ff;
        frameLength = g_victorJpegMcuInfo.m_components * 3 + 10;
        *(unsigned short*)(marker + 2) =
            (unsigned short)(((frameLength - 2) << 8) | ((frameLength - 2) >> 8));
        used += frameLength;
        marker[4] = 8;
        *(unsigned short*)(marker + 7) =
            (unsigned short)((width << 8) | (width >> 8));
        *(unsigned short*)(marker + 5) =
            (unsigned short)((height << 8) | (height >> 8));
        marker[9] = (unsigned char)g_victorJpegMcuInfo.m_components;
        for (i = 0; i < g_victorJpegMcuInfo.m_components; ++i) {
            marker[i * 3 + 10] = (unsigned char)(i + 1);
            marker[i * 3 + 11] = (unsigned char)((g_victorJpegComponents[i].m_horizontal << 4)
                                                 | (g_victorJpegComponents[i].m_vertical & 0xf));
            marker[i * 3 + 12] = (unsigned char)g_victorJpegComponents[i].m_quantSelector;
        }
        marker = header + used;
        *(unsigned short*)marker = 0xc4ff;
        *(unsigned short*)(marker + 2) = 0x1f00;
        used += 0x21;
        memcpy(marker + 5, g_victorJpegDcLuminanceBits, 16);
        memcpy(marker + 0x15, g_victorJpegDcLuminanceValues, 12);
        marker = header + used;
        *(unsigned short*)marker = 0xc4ff;
        *(unsigned short*)(marker + 2) = 0xb500;
        used += 0xb7;
        marker[4] = 0x10;
        memcpy(marker + 5, g_victorJpegAcLuminanceBits, 16);
        memcpy(marker + 0x15, g_victorJpegAcLuminanceValues, 162);
        if (g_victorJpegMcuInfo.m_components > 1) {
            marker = header + used;
            *(unsigned short*)marker = 0xc4ff;
            *(unsigned short*)(marker + 2) = 0x1f00;
            used += 0x21;
            marker[4] = 1;
            memcpy(marker + 5, g_victorJpegDcChrominanceBits, 16);
            memcpy(marker + 0x15, g_victorJpegDcChrominanceValues, 12);
            marker = header + used;
            *(unsigned short*)marker = 0xc4ff;
            *(unsigned short*)(marker + 2) = 0xb500;
            used += 0xb7;
            marker[4] = 0x11;
            memcpy(marker + 5, g_victorJpegAcChrominanceBits, 16);
            memcpy(marker + 0x15, g_victorJpegAcChrominanceValues, 162);
        }
        marker = header + used;
        *(unsigned short*)marker = 0xdaff;
        scanLength = g_victorJpegMcuInfo.m_components * 2 + 8;
        *(unsigned short*)(marker + 2) =
            (unsigned short)(((scanLength - 2) << 8) | ((scanLength - 2) >> 8));
        used += scanLength;
        marker[4] = (unsigned char)g_victorJpegMcuInfo.m_components;
        for (i = 0; i < g_victorJpegMcuInfo.m_components; ++i) {
            marker[i * 2 + 5] = (unsigned char)(i + 1);
            marker[i * 2 + 6] = (unsigned char)((g_victorJpegComponents[i].m_dcSelector << 4)
                                                | (g_victorJpegComponents[i].m_acSelector & 0xf));
        }
        header[used - 2] = 0x3f;
        if (_lwrite(g_victorJpegFileBuffer.m_file, (const char*)header, used) != used)
            status = BAD_DSK;
        free(header);
    }
    return status;
}

// Save the precision and file offset of each quantization table in a DQT
// segment.
//
// Evidence: repfiles98 0x40ecf4.
static void GetQtabOffsets(unsigned char* marker, long offset)
{
    VictorJpegSegment* segment = (VictorJpegSegment*)marker;
    unsigned int len;
    unsigned int segmentpos;
    unsigned char* p;
    unsigned int qtprec;
    unsigned int tsize;
    unsigned int table_id;
    len = victorJpegBigEndian16(&segment->m_length) + 2;
    segmentpos = 4;
    offset += 5;
    do {
        p = marker + segmentpos;
        qtprec = *p >> 4;
        tsize = (qtprec << 6) + 0x41;
        table_id = *p & 0xf;
        g_victorJpegQuantizers[table_id].m_offset = offset;
        g_victorJpegQuantizers[table_id].m_info = (unsigned short)qtprec;
        segmentpos += tsize;
        offset += tsize;
    } while (segmentpos < len);
}


// Save the value count and file offset of each Huffman table in a DHT
// segment.
//
// Evidence: repfiles98 0x40ed54.
static void GetHtabOffsets(unsigned char* marker, long offset)
{
    VictorJpegSegment* segment = (VictorJpegSegment*)marker;
    unsigned int len;
    unsigned int segmentpos, i, numcodes;
    unsigned char* huffbits;
    unsigned int tsize;
    unsigned int table_id;
    len = victorJpegBigEndian16(&segment->m_length) + 2;
    segmentpos = 4;
    offset += 5;
    do {
        huffbits = marker + segmentpos;
        numcodes = 0;
        for (i = 0; i < 16; i++)
            numcodes += huffbits[i + 1];
        tsize = numcodes + 17;
        table_id = *huffbits & 0xf;
        if (!(*huffbits & 0xf0)) {
            g_victorJpegHuffDcTables[table_id].m_offset = offset;
            g_victorJpegHuffDcTables[table_id].m_info = (unsigned short)numcodes;
        } else {
            g_victorJpegHuffAcTables[table_id].m_offset = offset;
            g_victorJpegHuffAcTables[table_id].m_info = (unsigned short)numcodes;
        }
        segmentpos += tsize;
        offset += tsize;
    } while (segmentpos < len);
}

// The length field of a marker segment.
static unsigned int victorJpegSegmentLength(VictorJpegSegment* marker)
{
    return victorJpegBigEndian16(&marker->m_length);
}

// A DRI segment's restart interval.
static unsigned short victorJpegRestartLength(VictorJpegRestartHeader* marker)
{
    return (unsigned short)victorJpegBigEndian16(&marker->m_interval);
}


// A quantization table's values, 8- or 16-bit (big-endian).
//
// Evidence: repfiles98 0x40edd8.
static void AddQtabToBuff(VictorJpegTable* table, unsigned char* out)
{
    short* quant = (short*)table->m_table;
    unsigned char* bytes = out;
    unsigned short* words = (unsigned short*)out;
    int i;
    for (i = 64; i; --i) {
        int value = *quant++;
        if (table->m_info)
            *words++ = (unsigned short)((value << 8) | (value >> 8));
        else
            *bytes++ = (unsigned char)value;
    }
}

// Select the pixel routines and allocate one buffer for all MCU data.
// FreeAll releases it through the first block.
//
//   +-------------+---------------+-----------+------------------+
//   | 8 x 8 blocks| colour planes | 64 KB I/O | 64 coefficients  |
//   +-------------+---------------+-----------+------------------+
//
// Evidence: repfiles98 0x40ee20
OD_ADDRESS(0x00739190, 0x2e2)
static int InitMcuInfo(unsigned int components)
{
    int target = 0;
    int block;
    VictorJpegComponent* component;
    unsigned int i;
    unsigned int planeSize;
    unsigned char* memory;
    memset(&g_victorJpegMcuInfo, 0, sizeof(g_victorJpegMcuInfo));
    g_victorJpegMcuInfo.m_components = (unsigned short)components;
    block = 0;
    component = g_victorJpegComponents;
    for (i = 0; i < components; ++i, ++component) {
        unsigned short horizontal = component->m_horizontal;
        unsigned int blocks, j;
        if (horizontal > g_victorJpegMcuInfo.m_maxHorizontal)
            g_victorJpegMcuInfo.m_maxHorizontal = horizontal;
        if (component->m_vertical > g_victorJpegMcuInfo.m_maxVertical)
            g_victorJpegMcuInfo.m_maxVertical = component->m_vertical;
        blocks = component->m_vertical * horizontal;
        g_victorJpegMcuInfo.m_blocks = (unsigned short)(g_victorJpegMcuInfo.m_blocks + blocks);
        for (j = blocks; j-- > 0; )
            g_victorJpegMcuInfo.m_blockComponents[block++] = (unsigned char)(i + 1);
    }
    g_victorJpegMcuInfo.m_mcuWidth = (unsigned short)(g_victorJpegMcuInfo.m_maxHorizontal << 3);
    g_victorJpegMcuInfo.m_mcuHeight = (unsigned short)(g_victorJpegMcuInfo.m_maxVertical << 3);
    planeSize = g_victorJpegMcuInfo.m_mcuWidth * g_victorJpegMcuInfo.m_mcuHeight;
    memory = (unsigned char*)(calloc(g_victorJpegMcuInfo.m_components * planeSize + (g_victorJpegMcuInfo.m_blocks << 6)
               + 0x10080, 1));
    if (!memory)
        return BAD_MEM;
    for (i = 0; i < g_victorJpegMcuInfo.m_blocks; ++i) {
        g_victorJpegMcuInfo.m_blockPixels[i] = memory;
        memory += 64;
    }
    for (i = 0; i < g_victorJpegMcuInfo.m_components; ++i) {
        g_victorJpegMcuInfo.m_planes[i] = memory;
        memory += planeSize;
    }
    g_victorJpegMcuInfo.m_store = !g_colorModel ? PutABlockRGB : PutABlockGS;
    if (!g_colorModel)
        g_victorJpegMcuInfo.m_fetch = GetABlockRGB;
    else
        g_victorJpegMcuInfo.m_fetch =
            g_colorModel == 1 ? GetABlockPAL : GetABlockGS;
    g_victorJpegFileBuffer.m_data = memory;
    g_victorJpegMcuInfo.m_coefficients = (short*)(memory + 0x10000);
    for (i = 0; i < g_victorJpegMcuInfo.m_components; ++i) {
        VictorJpegComponent* entry = &g_victorJpegComponents[i];
        unsigned char* row = g_victorJpegMcuInfo.m_planes[i];
        unsigned int blockWidth = g_victorJpegMcuInfo.m_mcuWidth / entry->m_horizontal;
        unsigned int blockHeight = g_victorJpegMcuInfo.m_mcuHeight / entry->m_vertical;
        unsigned int y;
        for (y = 0; y < entry->m_vertical; ++y) {
            unsigned char* place = row;
            unsigned int x;
            for (x = 0; x < entry->m_horizontal; ++x) {
                g_victorJpegMcuInfo.m_blockTargets[target++] = place;
                place += blockWidth;
            }
            row += g_victorJpegMcuInfo.m_mcuWidth * blockHeight;
        }
    }
    return 0;
}

// Stores the MCU's RGB planes as BGR pixels.
//
// Evidence: repfiles98 0x40d0b8.
OD_ADDRESS(0x00739480, 0x84)
static void PutABlockRGB(imgdes* image, unsigned char* pixels,
                         unsigned int columns, unsigned int rows)
{
    unsigned char* source;
    unsigned int stride;
    int mcu;
    unsigned int channel;
    unsigned char* destination;
    stride = image->buffwidth;
    mcu = g_victorJpegMcuInfo.m_mcuWidth;
    for (channel = 0; channel < 3; channel++) {
        destination = pixels + channel;
        source = g_victorJpegMcuInfo.m_planes[2 - channel];
        __asm {
            push edi
            push esi
            cld
            mov ebx, source
            mov edi, destination
            mov eax, stride
            mov edx, rows
        nextRow:
            dec edx
            jl done
            push edi
            mov esi, ebx
            mov ecx, columns
        nextColumn:
            dec ecx
            jl rowDone
            movsb
            inc edi
            inc edi
            jmp nextColumn
        rowDone:
            pop edi
            sub edi, eax
            add ebx, mcu
            jmp nextRow
        }
    done:
        __asm {
            pop esi
            pop edi
        }
    }
}

// Evidence: repfiles98 0x40d134.
OD_ADDRESS(0x00739510, 0x51)
static void PutABlockGS(imgdes* image, unsigned char* pixels,
                        unsigned int columns, unsigned int rows)
{
    unsigned char* source = g_victorJpegMcuInfo.m_planes[0];
    while (rows--) {
        memcpy(pixels, source, columns);
        pixels -= image->buffwidth;
        source += g_victorJpegMcuInfo.m_mcuWidth;
    }
}

// BGR pixels into the RGB planes.
//
// Evidence: repfiles98 0x40e968.
OD_ADDRESS(0x00739570, 0xa2)
static void GetABlockRGB(imgdes* image, unsigned char* pixels,
                         unsigned int columns, unsigned int rows)
{
    unsigned char* red = g_victorJpegMcuInfo.m_planes[0];
    unsigned char* green = g_victorJpegMcuInfo.m_planes[1];
    unsigned char* blue = g_victorJpegMcuInfo.m_planes[2];
    while (rows--) {
        unsigned char* from = pixels;
        unsigned int x;
        for (x = 0; x < columns; ++x) {
            blue[x] = *from++;
            green[x] = *from++;
            red[x] = *from++;
        }
        pixels -= image->buffwidth;
        blue += g_victorJpegMcuInfo.m_mcuWidth;
        green += g_victorJpegMcuInfo.m_mcuWidth;
        red += g_victorJpegMcuInfo.m_mcuWidth;
    }
}

// Evidence: repfiles98 0x40e9e0.
OD_ADDRESS(0x00739620, 0x51)
static void GetABlockGS(imgdes* image, unsigned char* pixels,
                        unsigned int columns, unsigned int rows)
{
    unsigned char* plane = g_victorJpegMcuInfo.m_planes[0];
    while (rows--) {
        memcpy(plane, pixels, columns);
        pixels -= image->buffwidth;
        plane += g_victorJpegMcuInfo.m_mcuWidth;
    }
}

// Palette indices into the RGB planes.
//
// Evidence: repfiles98 0x40ea30.
OD_ADDRESS(0x00739680, 0xc3)
static void GetABlockPAL(imgdes* image, unsigned char* pixels,
                         unsigned int columns, unsigned int rows)
{
    unsigned char* red = g_victorJpegMcuInfo.m_planes[0];
    unsigned char* green = g_victorJpegMcuInfo.m_planes[1];
    unsigned char* blue = g_victorJpegMcuInfo.m_planes[2];
    while (rows--) {
        unsigned char* from = pixels;
        unsigned int x;
        for (x = 0; x < columns; ++x) {
            RGBQUAD* color = &image->palette[*from++];
            blue[x] = color->rgbBlue;
            green[x] = color->rgbGreen;
            red[x] = color->rgbRed;
        }
        pixels -= image->buffwidth;
        blue += g_victorJpegMcuInfo.m_mcuWidth;
        green += g_victorJpegMcuInfo.m_mcuWidth;
        red += g_victorJpegMcuInfo.m_mcuWidth;
    }
}

// Read from the current position. Leave 32 bytes in reserve when
// possible. Raise an exception on read failure or the fourth empty read.
//
// Evidence: repfiles98 0x40d214
OD_ADDRESS(0x00739750, 0x9b)
static void GetMoreData(void)
{
    int margin;
    g_victorSeekFn(g_victorJpegFileBuffer.m_file,
                     g_victorJpegFileBuffer.m_position - g_victorJpegFileBuffer.m_filled, 1);
    g_victorJpegFileBuffer.m_filled = g_victorReadFn(g_victorJpegFileBuffer.m_file,
                                                   g_victorJpegFileBuffer.m_data, 0x10000);
    if (g_victorJpegFileBuffer.m_filled == (unsigned int)(-1))
        RaiseException(0xe0000074, 0, 0, 0);
    if (!g_victorJpegFileBuffer.m_filled) {
        ++g_victorJpegFileBuffer.m_emptyReads;
        if (g_victorJpegFileBuffer.m_emptyReads >= 4)
            RaiseException(0xe0000071, 0, 0, 0);
    }
    margin = (int)(g_victorJpegFileBuffer.m_filled - 32);
    g_victorJpegFileBuffer.m_limit = margin <= 0 ? g_victorJpegFileBuffer.m_filled : margin;
    g_victorJpegFileBuffer.m_position = 0;
}

// Subtract 128 from each pixel. Each fixed-point DCT pass transforms
// rows and writes columns, so the second pass restores the orientation.
//
// Evidence: repfiles98 0x40e2cc
OD_ADDRESS(0x007397f0, 0x34a)
static void FwdDCT_(short* coefficients, unsigned char* pixels)
{
    short t35;
    short t29;
    short t5;
    short t34;
    short t28;
    short t4;
    short t33;
    short t27;
    short pass;
    short t32;
    short t3;
    short t26;
    short t31;
    short t25;
    short t2;
    short t19;
    short i;
    short t23;
    short t17;
    short t0;
    short workspace[64];
    __asm {
        mov pass, 2
        cld
        mov esi, dword ptr pixels
        mov edi, dword ptr coefficients
        mov ecx, 0x40
    L021:
        lodsb
        xor ah, ah
        sub ax, 0x80
        stosw
        loop L021
        mov esi, dword ptr coefficients
        lea edi, workspace
    L035:
        mov i, 8
    L03e:
        dec i
        jge L05e
        lea esi, workspace
        mov edi, dword ptr coefficients
        dec pass
        jg L035
        jmp finished
    L05e:
        mov ax, word ptr [esi + 0xe]
        add ax, word ptr [esi]
        mov t33, ax
        mov ax, word ptr [esi + 0xc]
        add ax, word ptr [esi + 2]
        mov t28, ax
        mov ax, word ptr [esi + 0xa]
        add ax, word ptr [esi + 4]
        mov t34, ax
        mov ax, word ptr [esi + 8]
        add ax, word ptr [esi + 6]
        mov t5, ax
        mov ax, word ptr [esi + 6]
        sub ax, word ptr [esi + 8]
        mov t29, ax
        mov ax, word ptr [esi + 4]
        sub ax, word ptr [esi + 0xa]
        mov t35, ax
        mov ax, word ptr [esi + 2]
        sub ax, word ptr [esi + 0xc]
        mov t0, ax
        mov ax, word ptr [esi]
        sub ax, word ptr [esi + 0xe]
        mov t23, ax
        mov ax, t33
        add ax, t5
        mov t17, ax
        mov ax, t28
        add ax, t34
        mov t19, ax
        mov ax, t28
        sub ax, t34
        mov t2, ax
        mov ax, t33
        sub ax, t5
        mov t25, ax
        mov ax, t17
        mov cx, ax
        mov dx, t19
        add ax, dx
        movsx eax, ax
        or eax, eax
        je L151
        imul eax, eax, 0xb505
        add eax, 0x10000
        sar eax, 0x11
    L151:
        mov word ptr [edi], ax
        sub cx, dx
        movsx eax, cx
        or eax, eax
        je L16c
        imul eax, eax, 0xb505
        add eax, 0x10000
        sar eax, 0x11
    L16c:
        mov word ptr [edi + 0x40], ax
        movsx eax, t25
        or eax, eax
        je L181
        imul eax, eax, 0xec83
    L181:
        movsx ecx, t2
        or ecx, ecx
        je L192
        imul ecx, ecx, 0x61f8
    L192:
        add eax, ecx
        add eax, 0x10000
        sar eax, 0x11
        mov word ptr [edi + 0x20], ax
        movsx eax, t25
        or eax, eax
        je L1b1
        imul eax, eax, 0x61f8
    L1b1:
        movsx ecx, t2
        or ecx, ecx
        je L1c2
        imul ecx, ecx, 0xec83
    L1c2:
        sub eax, ecx
        add eax, 0x10000
        sar eax, 0x11
        mov word ptr [edi + 0x60], ax
        mov ax, t0
        mov cx, ax
        mov dx, t35
        add ax, dx
        movsx eax, ax
        or eax, eax
        je L1f9
        imul eax, eax, 0xb505
        add eax, 0x2000
        sar eax, 0xe
    L1f9:
        mov t3, ax
        sub cx, dx
        movsx eax, cx
        or eax, eax
        je L218
        imul eax, eax, 0xb505
        add eax, 0x2000
        sar eax, 0xe
    L218:
        mov t26, ax
        shl t29, 2
        shl t23, 2
        mov ax, t29
        mov cx, ax
        mov dx, t26
        add ax, dx
        mov t31, ax
        sub cx, dx
        mov t27, cx
        mov ax, t23
        mov cx, ax
        mov dx, t3
        add ax, dx
        mov t32, ax
        sub cx, dx
        mov t4, cx
        movsx eax, t32
        or eax, eax
        je L28a
        imul eax, eax, 0x3ec5
    L28a:
        movsx ecx, t31
        or ecx, ecx
        je L29b
        imul ecx, ecx, 0xc7c
    L29b:
        add eax, ecx
        add eax, 0x10000
        sar eax, 0x11
        mov word ptr [edi + 0x10], ax
        movsx eax, t32
        or eax, eax
        je L2ba
        imul eax, eax, 0xc7c
    L2ba:
        movsx ecx, t31
        or ecx, ecx
        je L2cb
        imul ecx, ecx, 0x3ec5
    L2cb:
        sub eax, ecx
        add eax, 0x10000
        sar eax, 0x11
        mov word ptr [edi + 0x70], ax
        movsx eax, t4
        or eax, eax
        je L2ea
        imul eax, eax, 0x238e
    L2ea:
        movsx ecx, t27
        or ecx, ecx
        je L2fb
        imul ecx, ecx, 0x3537
    L2fb:
        add eax, ecx
        add eax, 0x10000
        sar eax, 0x11
        mov word ptr [edi + 0x50], ax
        movsx eax, t4
        or eax, eax
        je L31a
        imul eax, eax, 0x3537
    L31a:
        movsx ecx, t27
        or ecx, ecx
        je L32b
        imul ecx, ecx, 0x238e
    L32b:
        sub eax, ecx
        add eax, 0x10000
        sar eax, 0x11
        mov word ptr [edi + 0x30], ax
        add esi, 0x10
        inc edi
        inc edi
        jmp L03e
    }
finished:
    ;
}

// Two transposing passes undo the DCT. Add 128 and clamp to a byte.
//
// Evidence: repfiles98 0x40cbfc
OD_ADDRESS(0x00739b40, 0x319)
static void RevDCT_(unsigned char* pixels, short* coefficients)
{
    short t36;
    short t6;
    short t35;
    short phase;
    short t29;
    short t5;
    long t34;
    long t28;
    long t4;
    long t33;
    long t27;
    long t32;
    long t3;
    long t26;
    short ctr;
    long t1;
    long t23;
    long t17;
    long t0;
    short workspace[64];
    short odd7;
    __asm {
        mov phase, 2
        cld
        mov esi, dword ptr coefficients
        lea edi, workspace
    L01f:
        mov ctr, 8
    L028:
        dec ctr
        jge L048
        lea esi, workspace
        mov edi, dword ptr coefficients
        dec phase
        jg L01f
        jmp L2f3
    L048:
        mov ax, word ptr [esi]
        add ax, word ptr [esi + 8]
        movsx eax, ax
        or eax, eax
        je L05c
        imul eax, eax, 0xb505
    L05c:
        mov t17, eax
        mov ax, word ptr [esi]
        sub ax, word ptr [esi + 8]
        movsx eax, ax
        or eax, eax
        je L076
        imul eax, eax, 0xb505
    L076:
        mov t1, eax
        movsx ecx, word ptr [esi + 4]
        or ecx, ecx
        je L08a
        imul ecx, ecx, 0x61f8
    L08a:
        movsx eax, word ptr [esi + 0xc]
        or eax, eax
        je L098
        imul eax, eax, 0xec83
    L098:
        sub ecx, eax
        mov t3, ecx
        movsx ecx, word ptr [esi + 0xc]
        or ecx, ecx
        je L0ae
        imul ecx, ecx, 0x61f8
    L0ae:
        movsx eax, word ptr [esi + 4]
        or eax, eax
        je L0bc
        imul eax, eax, 0xec83
    L0bc:
        add eax, ecx
        mov t27, eax
        mov eax, t17
        mov ecx, eax
        mov edx, t27
        add ecx, edx
        mov t33, ecx
        sub eax, edx
        mov t34, eax
        mov eax, t1
        mov ecx, eax
        mov edx, t3
        add ecx, edx
        mov t4, ecx
        sub eax, edx
        mov t28, eax
        mov ax, word ptr [esi + 6]
        add ax, word ptr [esi + 0xa]
        movsx eax, ax
        or eax, eax
        je L11d
        imul eax, eax, 0xb505
        add eax, 0x2000
        sar eax, 0xe
    L11d:
        mov t5, ax
        mov ax, word ptr [esi + 6]
        sub ax, word ptr [esi + 0xa]
        movsx eax, ax
        or eax, eax
        je L141
        imul eax, eax, 0xb505
        add eax, 0x2000
        sar eax, 0xe
    L141:
        mov t29, ax
        mov bx, word ptr [esi + 2]
        shl bx, 2
        mov cx, word ptr [esi + 0xe]
        shl cx, 2
        mov dx, bx
        mov ax, t5
        add dx, ax
        mov t35, dx
        sub bx, ax
        mov t36, bx
        mov dx, cx
        mov ax, t29
        add dx, ax
        mov t6, dx
        sub cx, ax
        mov odd7, cx
        movsx ecx, t35
        or ecx, ecx
        je L1a2
        imul ecx, ecx, 0x3ec5
    L1a2:
        movsx eax, t6
        or eax, eax
        je L1b3
        imul eax, eax, 0xc7c
    L1b3:
        add eax, ecx
        mov t0, eax
        movsx ecx, t35
        or ecx, ecx
        je L1cc
        imul ecx, ecx, 0xc7c
    L1cc:
        movsx eax, t6
        or eax, eax
        je L1dd
        imul eax, eax, 0x3ec5
    L1dd:
        sub ecx, eax
        mov t23, ecx
        movsx ecx, t36
        or ecx, ecx
        je L1f6
        imul ecx, ecx, 0x238e
    L1f6:
        movsx eax, odd7
        or eax, eax
        je L204
        imul eax, eax, 0x3537
    L204:
        add ecx, eax
        mov t26, ecx
        movsx ecx, t36
        or ecx, ecx
        je L21d
        imul ecx, ecx, 0x3537
    L21d:
        movsx eax, odd7
        or eax, eax
        je L22b
        imul eax, eax, 0x238e
    L22b:
        sub ecx, eax
        mov t32, ecx
        mov eax, t33
        mov edx, eax
        mov ebx, t0
        add eax, ebx
        add eax, 0x10000
        sar eax, 0x11
        mov word ptr [edi], ax
        sub edx, ebx
        add edx, 0x10000
        sar edx, 0x11
        mov word ptr [edi + 0x70], dx
        mov eax, t4
        mov edx, eax
        mov ebx, t32
        add eax, ebx
        add eax, 0x10000
        sar eax, 0x11
        mov word ptr [edi + 0x10], ax
        sub edx, ebx
        add edx, 0x10000
        sar edx, 0x11
        mov word ptr [edi + 0x60], dx
        mov eax, t28
        mov edx, eax
        mov ebx, t26
        add eax, ebx
        add eax, 0x10000
        sar eax, 0x11
        mov word ptr [edi + 0x20], ax
        sub edx, ebx
        add edx, 0x10000
        sar edx, 0x11
        mov word ptr [edi + 0x50], dx
        mov eax, t34
        mov edx, eax
        mov ebx, t23
        add eax, ebx
        add eax, 0x10000
        sar eax, 0x11
        mov word ptr [edi + 0x30], ax
        sub edx, ebx
        add edx, 0x10000
        sar edx, 0x11
        mov word ptr [edi + 0x40], dx
        add esi, 0x10
        inc edi
        inc edi
        jmp L028
    L2e8:
        xor ax, ax
        jmp L30f
    L2ed:
        mov ax, 0xff
        jmp L30f
    L2f3:
        mov esi, dword ptr coefficients
        mov edi, dword ptr pixels
        mov ecx, 0x40
    }
nextPixel:
    __asm {
        lodsw
        add ax, 0x80
        or ax, ax
        jl L2e8
        cmp ax, 0xff
        jg L2ed
    L30f:
        stosb
        loop nextPixel
    }
}

// Quantizes the block, rounding to nearest, into zigzag order.
//
// Evidence: repfiles98 0x40e268.
OD_ADDRESS(0x00739e60, 0x64)
static void quantize_(short* quant, short* coefficients)
{
    short ordered[64];
    __asm {
        cld
        mov esi, coefficients
        mov ebx, quant
        mov edi, offset g_victorJpegZigzagOrder
        lea ecx, ordered
        push ebp
        xor ebp, ebp
    }
nextCoefficient:
    __asm {
        movzx eax, byte ptr [edi+ebp]
        shl eax, 1
        mov ax, [esi+eax]
        mov dx, [ebx]
        shr dx, 1
        or ax, ax
        jge positive
        neg dx
    positive:
        add ax, dx
        cwd
        idiv word ptr [ebx]
        inc ebx
        inc ebx
        mov edx, ebp
        shl edx, 1
        mov [ecx+edx], ax
        inc ebp
        cmp ebp, 40h
        jb nextCoefficient
        pop ebp
        mov edi, esi
        mov esi, ecx
        mov ecx, 20h
        rep movsd
    }
}

// Dequantizes the block and undoes the zigzag order.
//
// Evidence: repfiles98 0x40ceac.
OD_ADDRESS(0x00739ed0, 0x67)
static void dequantize_(short* quant, short* coefficients)
{
    short natural[64];
    __asm {
        cld
        lea edi, natural
        mov ecx, 20h
        xor eax, eax
        rep stosd
        mov esi, coefficients
        mov ebx, quant
        mov edi, offset g_victorJpegZigzagOrder
        lea ecx, natural
        push ebp
        xor ebp, ebp
    }
nextCoefficient:
    __asm {
        mov ax, [esi]
        or ax, ax
        je zero
        imul word ptr [ebx]
        movzx edx, byte ptr [edi+ebp]
        shl edx, 1
        mov [ecx+edx], ax
    zero:
        inc esi
        inc esi
        inc ebx
        inc ebx
        inc ebp
        cmp ebp, 40h
        jb nextCoefficient
        pop ebp
        lea esi, natural
        mov edi, coefficients
        mov ecx, 20h
        rep movsd
    }
}

// Huffman-decodes one block (DC difference, then run-length AC terms).
//
// Evidence: repfiles98 0x40cf0c.
OD_ADDRESS(0x00739f40, 0x15b)
static void victorJpegDecodeBlock(short* coefficients, VictorJpegComponent* component)
{
    int raw;
    int nbits;
    int zeros;
    unsigned int k;
    __asm {
        cld
        mov edi, coefficients
        xor eax, eax
        mov ecx, 0x20
        rep stosd
        mov eax, component
        mov ecx, dword ptr [eax + 0x10]
        push ecx
        call victorJpegDecodeHuffman
        add esp, 4
        mov nbits, eax
        mov esi, nbits
        or esi, esi
        je dcDone
        mov ecx, g_victorJpegBitCount
        cmp ecx, esi
        jb dcRefill
        mov eax, g_victorJpegBitBuffer
        sub ecx, esi
        shr eax, cl
        mov edx, 1
        mov ecx, esi
        shl edx, cl
        dec edx
        and eax, edx
        mov raw, eax
        sub g_victorJpegBitCount, esi
        jmp dcExtend
    dcRefill:
        mov edx, nbits
        push edx
        call victorJpegGetBits
        add esp, 4
        mov raw, eax
    dcExtend:
        mov eax, raw
        mov edx, 1
        mov ecx, esi
        dec ecx
        shl edx, cl
        cmp eax, edx
        jge dcPositive
        mov edx, 0xffffffff
        mov ecx, esi
        shl edx, cl
        inc edx
        add eax, edx
    dcPositive:
        mov esi, eax
    dcDone:
        mov ebx, component
        add si, word ptr [ebx + 0x1c]
        mov word ptr [ebx + 0x1c], si
        mov ebx, coefficients
        mov word ptr [ebx], si
        mov k, 1
    nextCoefficient:
        cmp k, 0x40
        jae finished
        mov eax, component
        mov ecx, dword ptr [eax + 0x18]
        push ecx
        call victorJpegDecodeHuffman
        add esp, 4
        mov raw, eax
        mov eax, raw
        mov ebx, eax
        shr ebx, 4
        mov zeros, ebx
        mov esi, eax
        and esi, 0xf
        or esi, esi
        je zeroRun
        add k, ebx
        cmp k, 0x40
        jae finished
        mov ecx, g_victorJpegBitCount
        cmp ecx, esi
        jb acRefill
        mov eax, g_victorJpegBitBuffer
        sub ecx, esi
        shr eax, cl
        mov edx, 1
        mov ecx, esi
        shl edx, cl
        dec edx
        and eax, edx
        mov raw, eax
        sub g_victorJpegBitCount, esi
        jmp acExtend
    acRefill:
        mov nbits, esi
        mov edx, nbits
        push edx
        call victorJpegGetBits
        add esp, 4
        mov raw, eax
    acExtend:
        mov eax, raw
        mov edx, 1
        mov ecx, esi
        dec ecx
        shl edx, cl
        cmp eax, edx
        jge acStore
        mov edx, 0xffffffff
        mov ecx, esi
        shl edx, cl
        inc edx
        add eax, edx
    acStore:
        mov esi, k
        shl esi, 1
        mov ebx, coefficients
        mov word ptr [ebx + esi], ax
        inc k
        jmp nextCoefficient
    zeroRun:
        cmp zeros, 0xf
        jne finished
        add k, 0x10
        jmp nextCoefficient
    }
finished:
    ;
}

// Decode one Huffman symbol a bit at a time.
// Retail bug: In the refill path, pop ebx takes the argument 1.
// The saved register is still on the stack.
//
// Evidence: Chinese SoD 3.1 0x73a113..0x73a131. The callee uses a plain ret
// at 0x737057.
OD_ADDRESS(0x0073a0a0, 0xb1)
static int victorJpegDecodeHuffman(VictorJpegHuffman* huffman)
{
    unsigned long bitmask;
    int symbol;
    __asm {
        mov esi, huffman
        xor edi, edi
        mov ecx, g_victorJpegBitCount
        mov ebx, 1
        rol ebx, cl
        mov bitmask, ebx
        xor ebx, ebx
        mov edx, g_victorJpegBitBuffer
    nextBit:
        or ecx, ecx
        je refill
        dec ecx
        mov g_victorJpegBitCount, ecx
        ror bitmask, 1
        mov eax, edx
        and eax, bitmask
        neg eax
        shl eax, 1
    shiftIn:
        rcl edi, 1
        add ebx, 4
        cmp edi, dword ptr [esi + ebx + 0x400]
        jg nextBit
        cmp ebx, 0x40
        ja badCode
        shr ebx, 1
        xor ecx, ecx
        mov cx, word ptr [esi + ebx + 0x448]
        sub edi, ecx
        add di, word ptr [esi + ebx + 0x46a]
        movzx edi, di
        xor eax, eax
        mov al, byte ptr [esi + edi]
        mov symbol, eax
        jmp finished
    refill:
        push ebx
        push 1
        call victorJpegGetBits
        mov ecx, g_victorJpegBitCount
        mov edx, g_victorJpegBitBuffer
        mov ebx, 1
        rol ebx, cl
        mov bitmask, ebx
        pop ebx
        shr eax, 1
        jmp shiftIn
    badCode:
        push 0
        push 0
        push 0
        push 0xe0000075
        call dword ptr RaiseException
    }
finished:
    return symbol;
}

// Converts the MCU's planes from YCbCr to RGB in place (planes 0, 1, 2
// become red, green, blue).
//
// Evidence: repfiles98 0x40c9c4.
OD_ADDRESS(0x0073a160, 0x100)
static void victorJpegYccToRgb(VictorJpegFrame* frame, VictorJpegColorTables* tables)
{
    short pixels;
    unsigned char* cb;
    unsigned char* y;
    unsigned char* crpix;
    if (frame->m_components >= 3) {
        __asm {
            mov esi, frame
            mov eax, dword ptr [esi + 8]
            mov y, eax
            mov eax, dword ptr [esi + 0xc]
            mov cb, eax
            mov eax, dword ptr [esi + 0x10]
            mov crpix, eax
            mov ax, word ptr [esi + 4]
            mul word ptr [esi + 6]
            mov pixels, ax
            mov edi, tables
        L03e:
            dec pixels
            jl finished
            mov esi, crpix
            movzx ebx, byte ptr [esi]
            shl ebx, 2
            mov esi, dword ptr [edi + 8]
            mov eax, dword ptr [esi + ebx]
            mov esi, cb
            movzx ebx, byte ptr [esi]
            shl ebx, 2
            mov esi, dword ptr [edi + 0xc]
            add eax, dword ptr [esi + ebx]
            shr eax, 0xe
            mov esi, y
            movzx dx, byte ptr [esi]
            add ax, dx
            or ax, ax
            jl L086
            cmp ax, 0xff
            jg L080
            jmp L089
        L080:
            mov ax, 0xff
            jmp L089
        L086:
            xor ax, ax
        L089:
            mov ch, al
            mov esi, crpix
            movzx ebx, byte ptr [esi]
            shl ebx, 1
            mov esi, dword ptr [edi]
            mov ax, word ptr [esi + ebx]
            add ax, dx
            or ax, ax
            jl L0af
            cmp ax, 0xff
            jg L0a9
            jmp L0b2
        L0a9:
            mov ax, 0xff
            jmp L0b2
        L0af:
            xor ax, ax
        L0b2:
            mov cl, al
            mov esi, cb
            movzx ebx, byte ptr [esi]
            shl ebx, 1
            mov esi, dword ptr [edi + 4]
            mov ax, word ptr [esi + ebx]
            add ax, dx
            or ax, ax
            jl L0d9
            cmp ax, 0xff
            jg L0d3
            jmp L0dc
        L0d3:
            mov ax, 0xff
            jmp L0dc
        L0d9:
            xor ax, ax
        L0dc:
            mov ebx, crpix
            mov byte ptr [ebx], al
            inc crpix
            mov ebx, y
            mov byte ptr [ebx], cl
            inc y
            mov ebx, cb
            mov byte ptr [ebx], ch
            inc cb
            jmp L03e
        }
    }
finished:
    ;
}

// Evidence: repfiles98 0x40c25c.
OD_ADDRESS(0x0073a260, 0x2c)
static int __stdcall victorJpegCloseMemory(int file)
{
    if (file >= 1 && file <= 4) {
        memset(&g_victorJpegMemoryFiles[file - 1], 0, sizeof(VictorJpegMemoryFile));
    }
    return 0;
}

// The size of the memory file is unknown. A seek from the end only returns
// the current position.
//
// Evidence: repfiles98 0x40c20c.
OD_ADDRESS(0x0073a290, 0x43)
static long __stdcall victorJpegSeekMemory(int file, long offset, int origin)
{
    long position = -1;
    if (file >= 1 && file <= 4) {
        VictorJpegMemoryFile* memory = &g_victorJpegMemoryFiles[file - 1];
        switch (origin) {
        case 0:
            memory->m_position = offset;
            break;
        case 1:
            memory->m_position += offset;
            break;
        }
        position = memory->m_position;
    }
    return position;
}

// The memory file's read, shortened to what can be read.
//
// Evidence: repfiles98 0x40c1ac.
OD_ADDRESS(0x0073a2e0, 0x95)
static unsigned int __stdcall victorJpegReadMemory(int file, void* buffer, unsigned int count)
{
    unsigned int result = (unsigned int)(-1);
    if (file >= 1 && file <= 4) {
        VictorJpegMemoryFile* memory = &g_victorJpegMemoryFiles[file - 1];
        unsigned char* source = memory->m_buffer + memory->m_position;
        if (IsBadHugeReadPtr(source, count) == 1)
            count = victorJpegReadableLength(source, count);
        memcpy(buffer, source, count);
        memory->m_position += count;
        result = count;
    }
    return result;
}

// The readable length of a block, by bisection.
//
// Evidence: repfiles98 0x40f138.
static unsigned int victorJpegReadableLength(const void* pointer, unsigned int size)
{
    unsigned int readable = 0;
    while (size - readable > 1) {
        unsigned int middle = (size + readable) >> 1;
        if (IsBadHugeReadPtr(pointer, middle) == 1)
            size = middle;
        else
            readable = middle;
    }
    return readable;
}
