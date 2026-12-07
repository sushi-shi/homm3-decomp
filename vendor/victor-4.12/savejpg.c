// Reconstructed Victor JPEG module (Catenary Systems): lock 4 of the
// library's cleanup table (docs/vc6/victor-library.md, "The cleanup table
// and the lock members"). Retail links its data and its lock cleanup only:
// nothing in the images reads or writes JPEG files, so /OPT:REF drops every
// other function below (VC5's /O2 implies /Gy). The bodies are
// reconstructed from the 1997 Victor build `repfiles98.dll` (addresses
// below), where the module stands as one group (0x40b9e0..0x40f1d0): a
// baseline decoder and encoder with their memory-file channels. The block
// kernels use `cld`, string instructions and `rcl` bit steps there (inline
// assembly); they are written as C with the same control flow. Errors deep
// in the decoder and the encoder raise exceptions that the scan loops
// catch. The module's state is .bss (not claimed). The original source and
// object names are unknown; internal names are ours.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

// What jpeginfo reports: the frame type (the SOF marker's low nibble), the
// size, the component count, the sample precision, each component's
// sampling byte and the matching DIB depth. Type and member names are
// invented.
typedef struct VictorJpegData {
    int m_type;
    int m_width;
    int m_height;
    int m_components;
    int m_precision;
    int m_sampling[4];
    int m_bitsPerPixel;
} VictorJpegData;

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
typedef void (__stdcall* VictorJpegPixels)(imgdes* image, unsigned char* pixels,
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

// A memory file read through the file channel: handles 1..4.
typedef struct VictorJpegMemoryFile {
    int m_handle;
    unsigned char* m_buffer;
    long m_position;
} VictorJpegMemoryFile;

// A memory file written through the file channel: a ring of chunks.
typedef struct VictorJpegChunk VictorJpegChunk;
struct VictorJpegChunk {
    void* m_data;
    long m_size;
    VictorJpegChunk* m_next;
    VictorJpegChunk* m_previous;
};

typedef struct VictorJpegMemoryOutput {
    int m_handle;
    long m_size;
    int m_count;
    VictorJpegChunk* m_head;
    VictorJpegChunk* m_tail;
} VictorJpegMemoryOutput;

typedef int (__stdcall* VictorJpegClose)(int file);
typedef long (__stdcall* VictorJpegSeek)(int file, long offset, int origin);
typedef unsigned int (__stdcall* VictorJpegRead)(int file, void* buffer, unsigned int count);
typedef unsigned int (__stdcall* VictorJpegWrite)(int file, const void* buffer, unsigned int count);

// JPEG .rdata, behind the print member's dither matrix. Every table starts
// 8-byte aligned; the zero bytes after an unaligned end (four after each
// 12-entry value list, six after each 162-entry list) are that alignment and
// remain unclaimed. Extents come from each table's content; all names are
// invented.
// JPEG zigzag scan position -> natural (row-major) coefficient index.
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

// JPEG .data: the JFIF APP0 identifier pointer and the EOI marker bytes. The
// string literal follows the member's .data, as in retail (0x68d358).
DATA(0x0068d350) const char* g_victorJfifIdentifier =
    DATA_COMPGEN(0x0068d358, victorJfifText, "JFIF");
DATA(0x0068d354) unsigned char g_victorJpegEndOfImage[2] = { 0xff, 0xd9 };

// The module's lock and its cleanup, entry 4 of g_victorModuleCleanups:
// the table pulls this member through it (docs/vc6/victor-library.md).
// Retail places the lock in this member's .bss.
DATA(0x006aafe8) static VictorLock g_victorLock4;

// The module's state, shared by one call at a time under the lock. The
// tables' component arrays are indexed by the selectors the header gives.
static int g_victorJpegColorMode;
static VictorJpegComponent g_victorJpegComponents[4];
static VictorJpegTable g_victorJpegQuantTables[4];
static VictorJpegTable g_victorJpegDcTables[4];
static VictorJpegTable g_victorJpegAcTables[4];
static long g_victorJpegDataOffset;
static VictorJpegColorTables g_victorJpegColorTables;
static unsigned short g_victorJpegRestartInterval;
static unsigned short g_victorJpegRestartsLeft;
static unsigned char* g_victorJpegBuffer;
static int g_victorJpegFile;
static unsigned int g_victorJpegPosition;
static unsigned int g_victorJpegEnd;
static unsigned int g_victorJpegBytesRead;
static int g_victorJpegEmptyReads;
static unsigned long g_victorJpegError;
static VictorJpegFrame g_victorJpegFrame;
static VictorJpegClose g_victorJpegClose;
static VictorJpegSeek g_victorJpegSeek;
static VictorJpegRead g_victorJpegRead;
static VictorJpegWrite g_victorJpegWrite;
static unsigned long g_victorJpegBitBuffer;
static int g_victorJpegBitCount;
static VictorJpegMemoryFile g_victorJpegMemoryFiles[4];
static VictorJpegMemoryOutput g_victorJpegMemoryOutputs[4];

static int __stdcall victorJpegLoad(const char* filename, unsigned char* buffer, imgdes* image);
static void __stdcall victorJpegFreeTables(void);
static int __stdcall victorJpegDecodeImage(imgdes* image, VictorJpegData* data,
                                           unsigned int columns, unsigned int rows);
static int __stdcall victorJpegCheckFrame(imgdes* image, VictorJpegData* data);
static int __stdcall victorJpegStartScan(VictorJpegData* data);
static int __stdcall victorJpegReadHuffmanTables(void);
static int __stdcall victorJpegReadQuantTables(void);
static void __stdcall victorJpegClearTables(void);
static unsigned int __stdcall victorJpegReadMemory(int file, void* buffer, unsigned int count);
static long __stdcall victorJpegSeekMemory(int file, long offset, int origin);
static int __stdcall victorJpegCloseMemory(int file);
static int __stdcall victorJpegOpenMemory(unsigned char* buffer, int mode);
static int __stdcall victorJpegReadHeader(const char* filename, unsigned char* buffer,
                                          VictorJpegData* data);
static void __stdcall victorJpegYccToRgb(VictorJpegFrame* frame, VictorJpegColorTables* tables);
static void __stdcall victorJpegExpandBlocks(void);
static void __stdcall victorJpegInverseDct(unsigned char* pixels, short* coefficients);
static void __stdcall victorJpegDequantize(short* quant, short* coefficients);
static void __stdcall victorJpegDecodeBlock(short* coefficients, VictorJpegComponent* component);
static void __stdcall victorJpegRestart(VictorJpegData* data);
static void __stdcall victorJpegStoreRgb(imgdes* image, unsigned char* pixels,
                                         unsigned int columns, unsigned int rows);
static void __stdcall victorJpegStoreGray(imgdes* image, unsigned char* pixels,
                                          unsigned int columns, unsigned int rows);
static unsigned int __stdcall victorJpegGetBits(int count);
static void __stdcall victorJpegFillBuffer(void);
static void __stdcall victorJpegReadQuantTable(VictorJpegTable* table, short* quant);
static void __stdcall victorJpegReadHuffmanTable(VictorJpegTable* table, VictorJpegHuffman* huffman);
static void __stdcall victorJpegBuildHuffman(const unsigned char* bits, const unsigned char* values,
                                             int count, VictorJpegHuffman* huffman, int decoder);
static int __stdcall victorJpegSave(const char* filename, unsigned char** buffer, imgdes* image,
                                    int quality);
static int __stdcall victorJpegCopyMemoryOutput(int file, unsigned char** buffer);
static int __stdcall victorJpegEncodeImage(imgdes* image, unsigned int width, unsigned int height);
static int __stdcall victorJpegWriteHeaders(int height, int width);
static int __stdcall victorJpegSetupComponents(int components);
static int __stdcall victorJpegBuildEncoderTables(void);
static int __stdcall victorJpegScaleQuantTables(int quality);
static unsigned int __stdcall victorJpegWriteMemory(int file, const void* buffer, unsigned int count);
static int __stdcall victorJpegCloseMemoryOutput(int file);
static int __stdcall victorJpegCreateMemoryOutput(void);
static void __stdcall victorJpegPutBits(unsigned long code, int size);
static void __stdcall victorJpegEncodeBlock(short* coefficients, VictorJpegComponent* component);
static void __stdcall victorJpegQuantize(short* quant, short* coefficients);
static void __stdcall victorJpegForwardDct(short* coefficients, unsigned char* pixels);
static void __stdcall victorJpegReduceBlocks(void);
static void __stdcall victorJpegRgbToYcc(void);
static void __stdcall victorJpegPadEdges(unsigned int columns, unsigned int rows);
static void __stdcall victorJpegFetchRgb(imgdes* image, unsigned char* pixels,
                                         unsigned int columns, unsigned int rows);
static void __stdcall victorJpegFetchGray(imgdes* image, unsigned char* pixels,
                                          unsigned int columns, unsigned int rows);
static void __stdcall victorJpegFetchPalette(imgdes* image, unsigned char* pixels,
                                             unsigned int columns, unsigned int rows);
static int __stdcall victorJpegBuildColorTables(void);
static void __stdcall victorJpegScaleQuantTable(VictorJpegTable* table, short* quant,
                                                const unsigned char* base, int scale);
static void __stdcall victorJpegNoteQuantTables(unsigned char* marker, long offset);
static void __stdcall victorJpegNoteHuffmanTables(unsigned char* marker, long offset);
static void __stdcall victorJpegWriteQuantTable(VictorJpegTable* table, unsigned char* out);
static int __stdcall victorJpegSetupFrame(unsigned int components);
static int __stdcall victorJpegDecodeHuffman(VictorJpegHuffman* huffman);
static unsigned int __stdcall victorJpegReadableLength(const void* pointer, unsigned int size);
static VictorJpegChunk* __stdcall victorJpegAppendChunk(VictorJpegMemoryOutput* output);

#define victorJpegBigEndian16(p) \
    (unsigned int)(((p)[0] << 8) | (p)[1])

// repfiles98 0x40b9e0 (exported)
int __stdcall loadjpg(const char* filename, imgdes* image)
{
    return victorJpegLoad(filename, 0, image);
}

// repfiles98 0x40b9f4: reads the header, opens the file again (or the
// buffer), reads the tables and decodes the scan into the image area.
static int __stdcall victorJpegLoad(const char* filename, unsigned char* buffer, imgdes* image)
{
    VictorJpegData data;
    OFSTRUCT file;
    unsigned int rows;
    unsigned int columns;
    int status = victorValidateImage(image);
    if (status)
        return status;
    if (!g_victorLock4.m_initialized) {
        InitializeCriticalSection(&g_victorLock4.m_section);
        g_victorLock4.m_initialized = 1;
    }
    EnterCriticalSection(&g_victorLock4.m_section);
    status = victorJpegReadHeader(filename, buffer, &data);
    if (!status) {
        if (!filename) {
            g_victorJpegFile = victorJpegOpenMemory(buffer, 0);
            if (g_victorJpegFile < 0)
                status = -4;
            g_victorJpegClose = victorJpegCloseMemory;
            g_victorJpegSeek = victorJpegSeekMemory;
            g_victorJpegRead = victorJpegReadMemory;
        } else {
            g_victorJpegFile = OpenFile(filename, &file, OF_SHARE_DENY_WRITE);
            if (g_victorJpegFile < 0)
                status = -4;
            g_victorJpegClose = (VictorJpegClose)_lclose;
            g_victorJpegSeek = (VictorJpegSeek)_llseek;
            g_victorJpegRead = (VictorJpegRead)_lread;
        }
        if (!status) {
            rows = image->endy - image->sty + 1;
            if (rows > (unsigned int)data.m_height)
                rows = data.m_height;
            columns = image->endx - image->stx + 1;
            if (columns > (unsigned int)data.m_width)
                columns = data.m_width;
            g_victorJpegColorMode = data.m_components == 1 ? 2 : 0;
            victorJpegClearTables();
            status = victorJpegReadQuantTables();
            if (!status) {
                status = victorJpegReadHuffmanTables();
                if (!status) {
                    status = victorJpegStartScan(&data);
                    if (!status) {
                        status = victorJpegCheckFrame(image, &data);
                        if (!status) {
                            g_victorJpegSeek(g_victorJpegFile, g_victorJpegDataOffset, 0);
                            status = victorJpegDecodeImage(image, &data, columns, rows);
                        }
                    }
                }
            }
            victorJpegFreeTables();
            g_victorJpegClose(g_victorJpegFile);
            if (g_victorJpegColorMode == 2 && !status)
                victorInitializeGrayscalePalette(image);
        }
    }
    LeaveCriticalSection(&g_victorLock4.m_section);
    return status;
}

// repfiles98 0x40bbac (exported)
int __stdcall loadjpgfrombuffer(unsigned char* buffer, imgdes* image)
{
    return victorJpegLoad(0, buffer, image);
}

// repfiles98 0x40bbc0: each table group is one allocation, held by its
// first entry.
static void __stdcall victorJpegFreeTables(void)
{
    if (g_victorJpegQuantTables[0].m_table)
        free(g_victorJpegQuantTables[0].m_table);
    if (g_victorJpegDcTables[0].m_table)
        free(g_victorJpegDcTables[0].m_table);
    if (g_victorJpegFrame.m_blockPixels[0])
        free(g_victorJpegFrame.m_blockPixels[0]);
    if (g_victorJpegColorTables.m_redFromCr)
        free(g_victorJpegColorTables.m_redFromCr);
}

// repfiles98 0x40bc20: decodes the scan MCU by MCU into the bottom-up DIB,
// clipped to the image area.
static int __stdcall victorJpegDecodeImage(imgdes* image, VictorJpegData* data,
                                           unsigned int columns, unsigned int rows)
{
    int status = 0;
    unsigned int bytesPerPixel = image->bmh->biBitCount >> 3;
    unsigned int mcuStep = g_victorJpegFrame.m_mcuWidth * bytesPerPixel;
    unsigned int rowStep = image->buffwidth * g_victorJpegFrame.m_mcuHeight;
    unsigned int mcuRows = g_victorJpegFrame.m_mcuHeight;
    unsigned char* start = image->ibuff + image->stx * bytesPerPixel
        + (image->bmh->biHeight - image->sty - 1) * image->buffwidth;
    __try {
        unsigned int y;
        for (y = 0; y < rows; y += g_victorJpegFrame.m_mcuHeight) {
            unsigned int mcuColumns = g_victorJpegFrame.m_mcuWidth;
            unsigned char* pixels = start;
            unsigned int x;
            for (x = 0; x < (unsigned int)data->m_width;
                 x += g_victorJpegFrame.m_mcuWidth) {
                unsigned int block;
                if (g_victorJpegRestartInterval) {
                    if (!g_victorJpegRestartsLeft)
                        victorJpegRestart(data);
                    --g_victorJpegRestartsLeft;
                }
                for (block = 0; block < g_victorJpegFrame.m_blocks; ++block) {
                    VictorJpegComponent* component =
                        &g_victorJpegComponents[g_victorJpegFrame.m_blockComponents[block] - 1];
                    victorJpegDecodeBlock(g_victorJpegFrame.m_coefficients, component);
                    victorJpegDequantize(component->m_quant, g_victorJpegFrame.m_coefficients);
                    victorJpegInverseDct(g_victorJpegFrame.m_blockPixels[block],
                                         g_victorJpegFrame.m_coefficients);
                }
                victorJpegExpandBlocks();
                victorJpegYccToRgb(&g_victorJpegFrame, &g_victorJpegColorTables);
                if (g_victorJpegFrame.m_mcuWidth + x > columns) {
                    if (x > columns)
                        mcuColumns = 0;
                    else
                        mcuColumns = columns - x;
                }
                if (g_victorJpegFrame.m_mcuHeight + y > rows) {
                    if (y > rows)
                        mcuRows = 0;
                    else
                        mcuRows = rows - y;
                }
                g_victorJpegFrame.m_store(image, pixels, mcuColumns, mcuRows);
                pixels += mcuStep;
            }
            start -= rowStep;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_victorJpegError = GetExceptionCode();
        status = -62;
    }
    return status;
}

// repfiles98 0x40be60: accepts baseline and extended sequential frames of
// one or three 8-bit components whose tables are all defined, read into
// an image of the matching depth.
static int __stdcall victorJpegCheckFrame(imgdes* image, VictorJpegData* data)
{
    unsigned short i;
    if (data->m_type != 0 && data->m_type != 1) {
        g_victorJpegError = 0xe000007a;
        return -43;
    }
    if ((unsigned int)data->m_width >= 0x8000
        || (unsigned int)data->m_height >= 0x8000 || !data->m_height)
        return -1;
    if (data->m_components != 1 && data->m_components != 3) {
        g_victorJpegError = 0xe0000079;
        return -43;
    }
    if (data->m_precision != 8) {
        g_victorJpegError = 0xe0000070;
        return -43;
    }
    if (g_victorJpegFrame.m_blocks > 10) {
        g_victorJpegError = 0xe0000077;
        return -43;
    }
    for (i = 0; i < (unsigned int)data->m_components; ++i) {
        VictorJpegComponent* component = &g_victorJpegComponents[i];
        if (component->m_horizontal < 1 || component->m_horizontal > 4
            || component->m_vertical < 1 || component->m_vertical > 4
            || component->m_quantSelector > 3 || !component->m_quant
            || component->m_dcSelector > 3 || !component->m_dc
            || component->m_acSelector > 3 || !component->m_ac) {
            g_victorJpegError = 0xe0000076;
            return -43;
        }
    }
    if (image->bmh->biBitCount == 8) {
        if (g_victorJpegColorMode != 2)
            return -26;
    } else if (g_victorJpegColorMode != 0) {
        return -26;
    }
    return 0;
}

// repfiles98 0x40bfd8: links each component to its tables and lays out
// the MCU.
static int __stdcall victorJpegStartScan(VictorJpegData* data)
{
    unsigned int i;
    int status;
    g_victorJpegPosition = 0;
    g_victorJpegEnd = 0;
    g_victorJpegBytesRead = 0;
    g_victorJpegEmptyReads = 0;
    g_victorJpegRestartsLeft = g_victorJpegRestartInterval;
    for (i = 0; i < (unsigned int)data->m_components; ++i) {
        VictorJpegComponent* component = &g_victorJpegComponents[i];
        component->m_quant = (short*)g_victorJpegQuantTables[component->m_quantSelector].m_table;
        component->m_dc = (VictorJpegHuffman*)g_victorJpegDcTables[component->m_dcSelector].m_table;
        component->m_ac = (VictorJpegHuffman*)g_victorJpegAcTables[component->m_acSelector].m_table;
    }
    status = victorJpegBuildColorTables();
    if (!status)
        status = victorJpegSetupFrame(data->m_components);
    return status;
}

// repfiles98 0x40c070: builds the defined DC and AC tables in one block.
static int __stdcall victorJpegReadHuffmanTables(void)
{
    int acTables = 0;
    int dcTables = 0;
    int i;
    unsigned int size;
    g_victorJpegBitBuffer = 0;
    g_victorJpegBitCount = 0;
    for (i = 0; i < 4; ++i) {
        if (g_victorJpegDcTables[i].m_offset)
            ++dcTables;
        if (g_victorJpegAcTables[i].m_offset)
            ++acTables;
    }
    size = (dcTables + acTables) * sizeof(VictorJpegHuffman);
    if (size) {
        VictorJpegHuffman* huffman = (VictorJpegHuffman*)(calloc(size, 1));
        if (!huffman)
            return -14;
        if (dcTables) {
            VictorJpegTable* table = g_victorJpegDcTables;
            do {
                victorJpegReadHuffmanTable(table, huffman);
                ++huffman;
                ++table;
            } while (--dcTables);
        }
        if (acTables) {
            VictorJpegTable* table = g_victorJpegAcTables;
            do {
                victorJpegReadHuffmanTable(table, huffman);
                ++huffman;
                ++table;
            } while (--acTables);
        }
    }
    return 0;
}

// repfiles98 0x40c11c: reads the leading defined quantization tables into
// one block.
static int __stdcall victorJpegReadQuantTables(void)
{
    int tables = 0;
    VictorJpegTable* table;
    for (table = g_victorJpegQuantTables;
         table < g_victorJpegQuantTables + 4; ++table) {
        if (!table->m_offset)
            break;
        ++tables;
    }
    if (tables) {
        short* quant = (short*)(calloc(tables * 64, sizeof(short)));
        if (!quant)
            return -14;
        if (tables) {
            VictorJpegTable* table = g_victorJpegQuantTables;
            do {
                victorJpegReadQuantTable(table, quant);
                quant += 64;
                ++table;
            } while (--tables);
        }
    }
    return 0;
}

// repfiles98 0x40c180
static void __stdcall victorJpegClearTables(void)
{
    g_victorJpegQuantTables[0].m_table = 0;
    g_victorJpegDcTables[0].m_table = 0;
    g_victorJpegColorTables.m_redFromCr = 0;
    g_victorJpegFrame.m_blockPixels[0] = 0;
}

// repfiles98 0x40c1ac: the memory file's read, shortened to what can be
// read.
static unsigned int __stdcall victorJpegReadMemory(int file, void* buffer, unsigned int count)
{
    VictorJpegMemoryFile* memory;
    unsigned char* source;
    if (file < 1 || file > 4)
        return (unsigned int)(-1);
    memory = &g_victorJpegMemoryFiles[file - 1];
    source = memory->m_buffer + memory->m_position;
    if (IsBadHugeReadPtr(source, count) == 1)
        count = victorJpegReadableLength(source, count);
    memcpy(buffer, source, count);
    memory->m_position += count;
    return count;
}

// repfiles98 0x40c20c: the memory file's seek; the end is unknown, so
// origin 2 only reports the position.
static long __stdcall victorJpegSeekMemory(int file, long offset, int origin)
{
    VictorJpegMemoryFile* memory;
    if (file < 1 || file > 4)
        return -1;
    memory = &g_victorJpegMemoryFiles[file - 1];
    if (origin == 0) {
        memory->m_position = offset;
        return memory->m_position;
    }
    if (origin == 1) {
        memory->m_position += offset;
        return memory->m_position;
    }
    return memory->m_position;
}

// repfiles98 0x40c25c
static int __stdcall victorJpegCloseMemory(int file)
{
    if (file >= 1 && file <= 4)
        g_victorJpegMemoryFiles[file - 1].m_handle = 0;
    return 0;
}

// repfiles98 0x40c280: a memory file over the caller's buffer (read mode
// only).
static int __stdcall victorJpegOpenMemory(unsigned char* buffer, int mode)
{
    int i;
    if (mode)
        return -4;
    for (i = 0; i < 4; ++i) {
        if (!g_victorJpegMemoryFiles[i].m_handle) {
            g_victorJpegMemoryFiles[i].m_buffer = buffer;
            g_victorJpegMemoryFiles[i].m_position = 0;
            g_victorJpegMemoryFiles[i].m_handle = i + 1;
            return i + 1;
        }
    }
    return -4;
}

// repfiles98 0x40c2d4: reads the markers up to the scan: the frame, the
// table definitions (noted by offset, read later), the restart interval
// and the JFIF APP0 identifier. Sets the scan's data offset.
static int __stdcall victorJpegReadHeader(const char* filename, unsigned char* buffer,
                                          VictorJpegData* data)
{
    OFSTRUCT file;
    int status = -43;
    int expectStart = 1;
    int expectJfif = 1;
    long offset = 0;
    int i;
    if (!filename) {
        if (IsBadHugeReadPtr(buffer, 100) == 1)
            return -52;
        g_victorJpegFile = victorJpegOpenMemory(buffer, 0);
        if (g_victorJpegFile < 0)
            return -4;
        g_victorJpegClose = victorJpegCloseMemory;
        g_victorJpegSeek = victorJpegSeekMemory;
        g_victorJpegRead = victorJpegReadMemory;
    } else {
        g_victorJpegFile = OpenFile(filename, &file, OF_SHARE_DENY_WRITE);
        if (g_victorJpegFile < 0)
            return -4;
        g_victorJpegClose = (VictorJpegClose)_lclose;
        g_victorJpegSeek = (VictorJpegSeek)_llseek;
        g_victorJpegRead = (VictorJpegRead)_lread;
    }
    memset(data, 0, sizeof(*data));
    data->m_type = -1;
    for (i = 0; i < 4; ++i) {
        memset(&g_victorJpegComponents[i], 0, sizeof(g_victorJpegComponents[i]));
        memset(&g_victorJpegQuantTables[i], 0, sizeof(g_victorJpegQuantTables[i]));
        memset(&g_victorJpegAcTables[i], 0, sizeof(g_victorJpegAcTables[i]));
        memset(&g_victorJpegDcTables[i], 0, sizeof(g_victorJpegDcTables[i]));
    }
    g_victorJpegRestartInterval = 0;
    g_victorJpegBuffer = (unsigned char*)(malloc(0x10000));
    if (!g_victorJpegBuffer) {
        status = -14;
    } else {
        g_victorJpegPosition = 0;
        g_victorJpegEnd = 0;
        g_victorJpegBytesRead = 0;
        g_victorJpegEmptyReads = 0;
        __try {
            for (;;) {
                unsigned char* marker;
                unsigned int length;
                int code;
                if (g_victorJpegPosition >= g_victorJpegEnd)
                    victorJpegFillBuffer();
                marker = g_victorJpegBuffer + g_victorJpegPosition;
                if (*marker != 0xff) {
                    ++g_victorJpegPosition;
                    ++offset;
                    continue;
                }
                if (expectStart == 1) {
                    if (*(unsigned short*)marker != 0xd8ff)
                        break;
                    expectStart = 0;
                }
                code = *(unsigned short*)marker;
                switch (code) {
                case 0x00ff: case 0x01ff:
                case 0xd0ff: case 0xd1ff: case 0xd2ff: case 0xd3ff: case 0xd4ff:
                case 0xd5ff: case 0xd6ff: case 0xd7ff: case 0xd8ff: case 0xffff:
                    g_victorJpegPosition += 2;
                    offset += 2;
                    continue;
                case 0xc0ff: case 0xc1ff: case 0xc2ff: case 0xc3ff:
                case 0xc9ff: case 0xcaff: case 0xcbff: {
                    unsigned int type;
                    unsigned char* count;
                    unsigned char* specification;
                    VictorJpegComponent* component;
                    int* sampling;
                    unsigned int i;
                    length = victorJpegBigEndian16(marker + 2);
                    type = *(unsigned short*)marker >> 8;
                    if (type >= 0xc0 && type <= 0xcb)
                        data->m_type = type & 0xf;
                    data->m_precision = marker[4];
                    data->m_height = victorJpegBigEndian16(marker + 5);
                    data->m_width = victorJpegBigEndian16(marker + 7);
                    count = marker + 9;
                    data->m_components = *count;
                    data->m_bitsPerPixel = data->m_components == 1 ? 8 : 24;
                    specification = marker + 11;
                    component = g_victorJpegComponents;
                    sampling = data->m_sampling;
                    for (i = 0; i < *count; ++i) {
                        unsigned int factors;
                        if (component > &g_victorJpegComponents[3])
                            break;
                        *sampling = specification[0];
                        factors = *sampling;
                        component->m_horizontal = (unsigned short)((factors >> 4) & 0xff);
                        component->m_vertical = (unsigned short)(factors & 0xf);
                        component->m_quantSelector = specification[1];
                        specification += 3;
                        ++component;
                        ++sampling;
                    }
                    g_victorJpegPosition += length + 2;
                    offset += length + 2;
                    continue;
                }
                case 0xd9ff:
                    goto failed;
                case 0xdaff: {
                    unsigned char* count = marker + 4;
                    VictorJpegComponent* component = g_victorJpegComponents;
                    unsigned char* selectors = marker + 6;
                    unsigned int i;
                    for (i = 0; i < *count; ++i) {
                        unsigned int tables;
                        if (component > &g_victorJpegComponents[3])
                            break;
                        tables = *selectors;
                        component->m_dcSelector = (unsigned short)((tables >> 4) & 0xff);
                        component->m_acSelector = (unsigned short)(tables & 0xf);
                        ++component;
                        selectors += 2;
                    }
                    g_victorJpegDataOffset = *count * 2 + 8 + offset;
                    status = 0;
                    goto done;
                }
                case 0xe0ff:
                    if (expectJfif == 1 && lstrcmpA((char*)(marker + 4),
                                                    g_victorJfifIdentifier))
                        goto failed;
                    expectJfif = 0;
                    length = victorJpegBigEndian16(marker + 2);
                    g_victorJpegPosition += length + 2;
                    offset += length + 2;
                    continue;
                }
                length = victorJpegBigEndian16(marker + 2);
                if (g_victorJpegPosition + length > g_victorJpegEnd)
                    victorJpegFillBuffer();
                switch (*(unsigned short*)marker) {
                case 0xc4ff:
                    victorJpegNoteHuffmanTables(marker, offset);
                    break;
                case 0xdbff:
                    victorJpegNoteQuantTables(marker, offset);
                    break;
                case 0xddff:
                    g_victorJpegRestartInterval =
                        (unsigned short)(victorJpegBigEndian16(marker + 4));
                    break;
                }
                g_victorJpegPosition += length + 2;
                offset += length + 2;
            }
            goto done;
        failed:
            status = -43;
        done:;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            g_victorJpegError = GetExceptionCode();
            status = -43;
        }
        free(g_victorJpegBuffer);
    }
    g_victorJpegClose(g_victorJpegFile);
    return status;
}

// repfiles98 0x40c9c4: converts the MCU's planes from YCbCr to RGB in
// place (planes 0, 1, 2 become red, green, blue).
static void __stdcall victorJpegYccToRgb(VictorJpegFrame* frame, VictorJpegColorTables* tables)
{
    unsigned char* luminance;
    unsigned char* blue;
    unsigned char* red;
    short count;
    if (frame->m_components < 3)
        return;
    luminance = frame->m_planes[0];
    blue = frame->m_planes[1];
    red = frame->m_planes[2];
    count = frame->m_mcuWidth * frame->m_mcuHeight;
    while (--count >= 0) {
        short y = *luminance;
        short value = (short)((unsigned long)(tables->m_greenFromCr[*red] + tables->m_greenFromCb[*blue]) >> 14);
        unsigned char green;
        unsigned char r;
        value += y;
        green = value < 0 ? 0 : value > 255 ? 255 : (unsigned char)value;
        value = tables->m_redFromCr[*red] + y;
        r = value < 0 ? 0 : value > 255 ? 255 : (unsigned char)value;
        value = tables->m_blueFromCb[*blue] + y;
        *red++ = value < 0 ? 0 : value > 255 ? 255 : (unsigned char)value;
        *luminance++ = r;
        *blue++ = green;
    }
}

// repfiles98 0x40cac8: copies each block's pixels into its plane,
// replicated by the component's subsampling.
static void __stdcall victorJpegExpandBlocks(void)
{
    int last = 0xff;
    int width = g_victorJpegFrame.m_mcuWidth;
    unsigned int expandX;
    unsigned int expandY;
    int full;
    unsigned int block;
    for (block = 0; block < g_victorJpegFrame.m_blocks; ++block) {
        unsigned char* source = g_victorJpegFrame.m_blockPixels[block];
        unsigned char* destination = g_victorJpegFrame.m_blockTargets[block];
        int index = g_victorJpegFrame.m_blockComponents[block];
        int rows;
        if (last != index) {
            VictorJpegComponent* component = &g_victorJpegComponents[index - 1];
            expandX = g_victorJpegFrame.m_maxHorizontal / component->m_horizontal;
            expandY = g_victorJpegFrame.m_maxVertical / component->m_vertical;
            full = component->m_horizontal == g_victorJpegFrame.m_maxHorizontal
                && component->m_vertical == g_victorJpegFrame.m_maxVertical;
            last = index;
        }
        rows = 8;
        if (full) {
            while (--rows >= 0) {
                memcpy(destination, source, 8);
                source += 8;
                destination += width;
            }
        } else {
            while (--rows >= 0) {
                int column;
                unsigned int copy;
                for (column = 8; --column >= 0;) {
                    memset(destination, *source++, expandX);
                    destination += expandX;
                }
                for (copy = expandY; --copy;) {
                    int i;
                    for (i = 0; i < width; ++i)
                        destination[i] = destination[i - width];
                    destination += width;
                }
            }
        }
    }
}

// repfiles98 0x40cbfc: the 8x8 inverse DCT (two passes over 13-bit
// fractions), then level shift and clamp.
static void __stdcall victorJpegInverseDct(unsigned char* pixels, short* coefficients)
{
    short work[64];
    short* source = coefficients;
    short* destination = work;
    short passes = 2;
    int i;
    for (;;) {
        short column;
        for (column = 8; --column >= 0;) {
            long even0 = (short)(source[0] + source[4]) * 0xb505;
            long even1 = (short)(source[0] - source[4]) * 0xb505;
            long even2 = source[2] * 0x61f8 - source[6] * 0xec83;
            long even3 = source[6] * 0x61f8 + source[2] * 0xec83;
            long sum0 = even0 + even3;
            long sum3 = even0 - even3;
            long sum1 = even1 + even2;
            long sum2 = even1 - even2;
            short odd0 = (short)(((short)(source[3] + source[5]) * 0xb505 + 0x2000) >> 14);
            short odd1 = (short)(((short)(source[3] - source[5]) * 0xb505 + 0x2000) >> 14);
            short first = (short)(source[1] << 2);
            short last = (short)(source[7] << 2);
            short odd8 = first + odd0;
            short odd4 = first - odd0;
            short odd6 = last + odd1;
            short odd2 = last - odd1;
            long term0 = odd8 * 0x3ec5 + odd6 * 0xc7c;
            long term1 = odd8 * 0xc7c - odd6 * 0x3ec5;
            long term2 = odd4 * 0x238e + odd2 * 0x3537;
            long term3 = odd4 * 0x3537 - odd2 * 0x238e;
            destination[0] = (short)((sum0 + term0 + 0x10000) >> 17);
            destination[56] = (short)((sum0 - term0 + 0x10000) >> 17);
            destination[8] = (short)((sum1 + term3 + 0x10000) >> 17);
            destination[48] = (short)((sum1 - term3 + 0x10000) >> 17);
            destination[16] = (short)((sum2 + term2 + 0x10000) >> 17);
            destination[40] = (short)((sum2 - term2 + 0x10000) >> 17);
            destination[24] = (short)((sum3 + term1 + 0x10000) >> 17);
            destination[32] = (short)((sum3 - term1 + 0x10000) >> 17);
            source += 8;
            ++destination;
        }
        source = work;
        destination = coefficients;
        if (--passes <= 0)
            break;
    }
    source = coefficients;
    for (i = 64; i; --i) {
        short value = (short)(*source++ + 0x80);
        *pixels++ = value < 0 ? 0 : value > 255 ? 255 : (unsigned char)value;
    }
}

// repfiles98 0x40ceac: dequantizes the block and undoes the zigzag order.
static void __stdcall victorJpegDequantize(short* quant, short* coefficients)
{
    short natural[64];
    unsigned int i;
    memset(natural, 0, sizeof(natural));
    for (i = 0; i < 64; ++i) {
        if (coefficients[i])
            natural[g_victorJpegZigzagOrder[i]] = (short)(coefficients[i] * quant[i]);
    }
    memcpy(coefficients, natural, sizeof(natural));
}

// repfiles98 0x40cf0c: Huffman-decodes one block (DC difference, then
// run-length AC terms).
static void __stdcall victorJpegDecodeBlock(short* coefficients, VictorJpegComponent* component)
{
    int value;
    int size;
    unsigned int i;
    memset(coefficients, 0, 64 * sizeof(short));
    size = victorJpegDecodeHuffman(component->m_dc);
    if (size) {
        if ((unsigned int)g_victorJpegBitCount >= (unsigned int)size) {
            value = (g_victorJpegBitBuffer >> (g_victorJpegBitCount - size)) & ((1 << size) - 1);
            g_victorJpegBitCount -= size;
        } else {
            value = victorJpegGetBits(size);
        }
        if (value < 1 << (size - 1))
            value += (-1 << size) + 1;
        size = value;
    }
    component->m_predictor = (short)(component->m_predictor + size);
    coefficients[0] = component->m_predictor;
    for (i = 1; i < 64;) {
        int symbol = victorJpegDecodeHuffman(component->m_ac);
        unsigned int run = symbol >> 4;
        size = symbol & 0xf;
        if (size) {
            i += run;
            if (i >= 64)
                break;
            if ((unsigned int)g_victorJpegBitCount >= (unsigned int)size) {
                value = (g_victorJpegBitBuffer >> (g_victorJpegBitCount - size)) & ((1 << size) - 1);
                g_victorJpegBitCount -= size;
            } else {
                value = victorJpegGetBits(size);
            }
            if (value < 1 << (size - 1))
                value += (-1 << size) + 1;
            coefficients[i] = (short)value;
            ++i;
        } else {
            if (run != 15)
                break;
            i += 16;
        }
    }
}

// repfiles98 0x40d060: skips to the next restart marker and resets the
// predictors.
static void __stdcall victorJpegRestart(VictorJpegData* data)
{
    unsigned int marker;
    int i;
    g_victorJpegBitCount &= 0xf8;
    do {
        while (victorJpegGetBits(8) != 0xff) {
        }
        do {
            marker = victorJpegGetBits(8);
        } while (marker == 0xff);
    } while (!marker);
    for (i = 0; i < data->m_components; ++i)
        g_victorJpegComponents[i].m_predictor = 0;
    g_victorJpegRestartsLeft = g_victorJpegRestartInterval;
}

// repfiles98 0x40d0b8: stores the MCU's RGB planes as BGR pixels.
static void __stdcall victorJpegStoreRgb(imgdes* image, unsigned char* pixels,
                                         unsigned int columns, unsigned int rows)
{
    unsigned int stride = image->buffwidth;
    int width = g_victorJpegFrame.m_mcuWidth;
    unsigned int channel;
    for (channel = 0; channel < 3; ++channel) {
        unsigned char* destination = pixels + channel;
        unsigned char* source = g_victorJpegFrame.m_planes[2 - channel];
        int row;
        for (row = rows; --row >= 0;) {
            unsigned char* to = destination;
            unsigned char* from = source;
            int column;
            for (column = columns; --column >= 0;) {
                *to = *from++;
                to += 3;
            }
            destination -= stride;
            source += width;
        }
    }
}

// repfiles98 0x40d134
static void __stdcall victorJpegStoreGray(imgdes* image, unsigned char* pixels,
                                          unsigned int columns, unsigned int rows)
{
    unsigned char* source = g_victorJpegFrame.m_planes[0];
    while (rows--) {
        memcpy(pixels, source, columns);
        pixels -= image->buffwidth;
        source += g_victorJpegFrame.m_mcuWidth;
    }
}

// repfiles98 0x40d184: the next bits of the entropy-coded data, skipping
// stuffed zero bytes.
static unsigned int __stdcall victorJpegGetBits(int count)
{
    do {
        unsigned short value;
        if (g_victorJpegPosition >= g_victorJpegEnd)
            victorJpegFillBuffer();
        value = g_victorJpegBuffer[g_victorJpegPosition];
        ++g_victorJpegPosition;
        if (value == 0xff && !g_victorJpegBuffer[g_victorJpegPosition])
            ++g_victorJpegPosition;
        g_victorJpegBitBuffer = (g_victorJpegBitBuffer << 8) | value;
        g_victorJpegBitCount += 8;
    } while (g_victorJpegBitCount <= 24);
    g_victorJpegBitCount -= count;
    return (g_victorJpegBitBuffer >> g_victorJpegBitCount) & ((1 << count) - 1);
}

// repfiles98 0x40d214: refills the buffer from the current position,
// keeping 32 bytes in reserve; raises on a read error or at the end.
static void __stdcall victorJpegFillBuffer(void)
{
    g_victorJpegSeek(g_victorJpegFile, g_victorJpegPosition - g_victorJpegBytesRead, 1);
    g_victorJpegBytesRead = g_victorJpegRead(g_victorJpegFile, g_victorJpegBuffer, 0x10000);
    if (g_victorJpegBytesRead == (unsigned int)(-1))
        RaiseException(0xe0000074, 0, 0, 0);
    if (!g_victorJpegBytesRead) {
        ++g_victorJpegEmptyReads;
        if (g_victorJpegEmptyReads >= 4)
            RaiseException(0xe0000071, 0, 0, 0);
    }
    if ((int)(g_victorJpegBytesRead - 32) > 0) {
        g_victorJpegEnd = g_victorJpegBytesRead - 32;
        g_victorJpegPosition = 0;
        return;
    }
    g_victorJpegEnd = g_victorJpegBytesRead;
    g_victorJpegPosition = 0;
}

// repfiles98 0x40d2bc: reads one quantization table at its noted offset.
static void __stdcall victorJpegReadQuantTable(VictorJpegTable* table, short* quant)
{
    unsigned char values[128];
    unsigned char* bytes;
    unsigned short* words;
    int i;
    table->m_table = quant;
    g_victorJpegSeek(g_victorJpegFile, table->m_offset, 0);
    g_victorJpegRead(g_victorJpegFile, values, sizeof(values));
    bytes = values;
    words = (unsigned short*)values;
    for (i = 64; i; --i) {
        unsigned short value;
        if (table->m_info) {
            unsigned short word = *words++;
            value = (unsigned short)((word << 8) | ((short)word >> 8));
        } else {
            value = *bytes++;
        }
        *quant++ = value;
    }
}

// repfiles98 0x40d344: reads one Huffman table at its noted offset.
static void __stdcall victorJpegReadHuffmanTable(VictorJpegTable* table, VictorJpegHuffman* huffman)
{
    unsigned char values[0x140];
    table->m_table = huffman;
    g_victorJpegSeek(g_victorJpegFile, table->m_offset, 0);
    g_victorJpegRead(g_victorJpegFile, values, sizeof(values));
    victorJpegBuildHuffman(values, values + 16, table->m_info,
                           (VictorJpegHuffman*)table->m_table, 1);
}

// repfiles98 0x40d3a4: JPEG's code generation (ITU T.81 Annex C), plus the
// decoder's bounds (Annex F.2.2.3) when asked.
static void __stdcall victorJpegBuildHuffman(const unsigned char* bits, const unsigned char* values,
                                             int count, VictorJpegHuffman* huffman, int decoder)
{
    unsigned char sizes[260];
    unsigned short codes[260];
    int total;
    int length;
    int position;
    unsigned int size;
    unsigned short code;
    memcpy(&huffman->m_bits[1], bits, 16);
    memcpy(huffman->m_values, values, count);
    total = 0;
    for (length = 1; length <= 16; ++length) {
        unsigned int number = huffman->m_bits[length];
        if (number >= 1) {
            memset(&sizes[total], length, number);
            total += number;
        }
    }
    sizes[total] = 0;
    position = 0;
    size = sizes[0];
    code = 0;
    while (sizes[position]) {
        if (sizes[position] == size) {
            do {
                codes[position++] = code++;
            } while (sizes[position] == size);
        }
        ++size;
        code += code;
    }
    for (position = 0; position < total; ++position) {
        huffman->m_codes[values[position]] = codes[position];
        huffman->m_sizes[values[position]] = sizes[position];
    }
    if (decoder) {
        int length;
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

// repfiles98 0x40d510 (exported)
int __stdcall savejpg(const char* filename, imgdes* image, int quality)
{
    return victorJpegSave(filename, 0, image, quality);
}

// repfiles98 0x40d528: writes the image area as a baseline JFIF file, or
// into a global-memory block whose locked address goes to *buffer.
// Palette images are written as colour, grey ones (image type bit 0) as
// one component. A failed file is deleted.
static int __stdcall victorJpegSave(const char* filename, unsigned char** buffer, imgdes* image,
                                    int quality)
{
    OFSTRUCT file;
    int components;
    int status = victorValidateImage(image);
    if (status)
        return status;
    if (!g_victorLock4.m_initialized) {
        InitializeCriticalSection(&g_victorLock4.m_section);
        g_victorLock4.m_initialized = 1;
    }
    EnterCriticalSection(&g_victorLock4.m_section);
    if (!filename) {
        *buffer = 0;
        g_victorJpegFile = victorJpegCreateMemoryOutput();
        if (g_victorJpegFile < 0)
            status = -10;
        g_victorJpegClose = victorJpegCloseMemoryOutput;
        g_victorJpegWrite = victorJpegWriteMemory;
    } else {
        g_victorJpegFile = OpenFile(filename, &file, OF_CREATE | OF_SHARE_EXCLUSIVE);
        if (g_victorJpegFile < 0)
            status = -10;
        g_victorJpegClose = (VictorJpegClose)_lclose;
        g_victorJpegWrite = (VictorJpegWrite)_lwrite;
    }
    if (!status) {
        int width;
        int height;
        components = 3;
        g_victorJpegColorMode = 0;
        if (image->bmh->biBitCount == 8) {
            if (image->imgtype & 1) {
                components = 1;
                g_victorJpegColorMode = 2;
            } else {
                g_victorJpegColorMode = 1;
            }
        }
        victorJpegClearTables();
        width = image->endx - image->stx + 1;
        height = image->endy - image->sty + 1;
        status = victorJpegScaleQuantTables(quality);
        if (!status) {
            status = victorJpegBuildEncoderTables();
            if (!status) {
                status = victorJpegSetupComponents(components);
                if (!status) {
                    status = victorJpegWriteHeaders(height, width);
                    if (!status) {
                        status = victorJpegEncodeImage(image, width, height);
                        if (!status
                            && g_victorJpegWrite(g_victorJpegFile, g_victorJpegEndOfImage, 2) != 2)
                            status = -3;
                    }
                }
            }
        }
        victorJpegFreeTables();
        if (!filename) {
            if (status == -3)
                status = -14;
            if (g_victorJpegError == 0x27)
                g_victorJpegError = 14;
            if (!status)
                status = victorJpegCopyMemoryOutput(g_victorJpegFile, buffer);
        }
        g_victorJpegClose(g_victorJpegFile);
        if (status && filename)
            OpenFile(filename, &file, OF_DELETE);
    }
    LeaveCriticalSection(&g_victorLock4.m_section);
    return status;
}

// repfiles98 0x40d73c (exported)
int __stdcall savejpgtobuffer(unsigned char** buffer, imgdes* image, int quality)
{
    return victorJpegSave(0, buffer, image, quality);
}

// repfiles98 0x40d754: gathers a memory output's chunks into one locked
// global-memory block.
static int __stdcall victorJpegCopyMemoryOutput(int file, unsigned char** buffer)
{
    int status = -14;
    if (file >= 1 && file <= 4) {
        VictorJpegMemoryOutput* output = &g_victorJpegMemoryOutputs[file - 1];
        int count = output->m_count;
        if (output->m_size) {
            unsigned char* pixels = (unsigned char*)(GlobalLock(GlobalAlloc(GHND, output->m_size)));
            if (pixels) {
                VictorJpegChunk* chunk;
                *buffer = pixels;
                chunk = output->m_head;
                while (count-- > 0) {
                    output->m_tail = chunk->m_next;
                    if (chunk) {
                        memcpy(pixels, chunk->m_data, chunk->m_size);
                        pixels += chunk->m_size;
                    }
                    chunk = output->m_tail;
                }
                status = 0;
            }
        }
    }
    return status;
}

// repfiles98 0x40d7ec: encodes the bottom-up DIB area MCU by MCU, padding
// the partial MCUs at the right and bottom edges.
static int __stdcall victorJpegEncodeImage(imgdes* image, unsigned int width, unsigned int height)
{
    int status = 0;
    unsigned int bytesPerPixel = image->bmh->biBitCount >> 3;
    unsigned int mcuStep = g_victorJpegFrame.m_mcuWidth * bytesPerPixel;
    unsigned int rowStep = image->buffwidth * g_victorJpegFrame.m_mcuHeight;
    unsigned int mcuRows = g_victorJpegFrame.m_mcuHeight;
    unsigned char* start = image->ibuff + image->stx * bytesPerPixel
        + (image->bmh->biHeight - image->sty - 1) * image->buffwidth;
    __try {
        unsigned int y;
        for (y = 0; y < height; y += g_victorJpegFrame.m_mcuHeight) {
            unsigned int mcuColumns = g_victorJpegFrame.m_mcuWidth;
            unsigned char* pixels = start;
            int partial = 0;
            unsigned int x;
            for (x = 0; x < width; x += g_victorJpegFrame.m_mcuWidth) {
                unsigned int block;
                if (g_victorJpegFrame.m_mcuWidth + x > width) {
                    mcuColumns = width - x;
                    partial = 1;
                }
                if (g_victorJpegFrame.m_mcuHeight + y > height) {
                    mcuRows = height - y;
                    partial = 1;
                }
                g_victorJpegFrame.m_fetch(image, pixels, mcuColumns, mcuRows);
                pixels += mcuStep;
                if (partial)
                    victorJpegPadEdges(mcuColumns, mcuRows);
                victorJpegRgbToYcc();
                victorJpegReduceBlocks();
                for (block = 0; block < g_victorJpegFrame.m_blocks; ++block) {
                    VictorJpegComponent* component;
                    victorJpegForwardDct(g_victorJpegFrame.m_coefficients,
                                         g_victorJpegFrame.m_blockPixels[block]);
                    component = &g_victorJpegComponents[g_victorJpegFrame.m_blockComponents[block] - 1];
                    victorJpegQuantize(component->m_quant, g_victorJpegFrame.m_coefficients);
                    victorJpegEncodeBlock(g_victorJpegFrame.m_coefficients, component);
                }
            }
            start -= rowStep;
        }
        victorJpegPutBits(0x7f, 7);
        if (g_victorJpegWrite(g_victorJpegFile, g_victorJpegBuffer, g_victorJpegPosition)
            != g_victorJpegPosition)
            status = -3;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_victorJpegError = GetExceptionCode();
        status = -3;
    }
    return status;
}

// repfiles98 0x40da3c: SOI, the JFIF APP0, the quantization tables, the
// frame, the standard Huffman tables (ITU T.81 Annex K.3) and the scan
// header, written in one block.
static int __stdcall victorJpegWriteHeaders(int height, int width)
{
    int status = 0;
    unsigned char* header = (unsigned char*)(calloc(0x2fd, 1));
    if (!header) {
        status = -14;
    } else {
        unsigned int size;
        unsigned int length;
        unsigned int used;
        unsigned char* marker;
        unsigned char* specification;
        VictorJpegComponent* component;
        unsigned int i;
        unsigned char* selectors;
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
        size = g_victorJpegQuantTables[0].m_info ? 0x80 : 0x40;
        length = size + 3;
        *(unsigned short*)(marker + 2) =
            (unsigned short)((length << 8) | (length >> 8));
        used = size + 0x19;
        marker[4] = (unsigned char)(g_victorJpegQuantTables[0].m_info << 4);
        victorJpegWriteQuantTable(&g_victorJpegQuantTables[0], marker + 5);
        if (g_victorJpegFrame.m_components > 1) {
            marker = header + used;
            *(unsigned short*)marker = 0xdbff;
            size = g_victorJpegQuantTables[1].m_info ? 0x80 : 0x40;
            length = size + 3;
            *(unsigned short*)(marker + 2) =
                (unsigned short)((length << 8) | (length >> 8));
            used += size + 5;
            marker[4] = (unsigned char)((g_victorJpegQuantTables[1].m_info << 4) + 1);
            victorJpegWriteQuantTable(&g_victorJpegQuantTables[1], marker + 5);
        }
        marker = header + used;
        *(unsigned short*)marker =
            (g_victorJpegQuantTables[1].m_info | g_victorJpegQuantTables[0].m_info) ? 0xc1ff : 0xc0ff;
        length = g_victorJpegFrame.m_components * 3 + 10;
        *(unsigned short*)(marker + 2) =
            (unsigned short)(((length - 2) << 8) | ((length - 2) >> 8));
        used += length;
        marker[4] = 8;
        *(unsigned short*)(marker + 7) =
            (unsigned short)((width << 8) | (width >> 8));
        *(unsigned short*)(marker + 5) =
            (unsigned short)((height << 8) | (height >> 8));
        marker[9] = (unsigned char)g_victorJpegFrame.m_components;
        specification = marker + 10;
        component = g_victorJpegComponents;
        for (i = 0; i < g_victorJpegFrame.m_components; ++i) {
            specification[0] = (unsigned char)(i + 1);
            specification[1] = (unsigned char)((component->m_vertical & 0xf) | (component->m_horizontal << 4));
            specification[2] = (unsigned char)component->m_quantSelector;
            ++component;
            specification += 3;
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
        if (g_victorJpegFrame.m_components > 1) {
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
        length = g_victorJpegFrame.m_components * 2 + 8;
        *(unsigned short*)(marker + 2) =
            (unsigned short)(((length - 2) << 8) | ((length - 2) >> 8));
        used += length;
        marker[4] = (unsigned char)g_victorJpegFrame.m_components;
        selectors = marker + 5;
        component = g_victorJpegComponents;
        for (i = 0; i < g_victorJpegFrame.m_components; ++i) {
            selectors[0] = (unsigned char)(i + 1);
            selectors[1] = (unsigned char)((component->m_acSelector & 0xf) | (component->m_dcSelector << 4));
            ++component;
            selectors += 2;
        }
        header[used - 2] = 0x3f;
        if (g_victorJpegWrite(g_victorJpegFile, header, used) != used)
            status = -3;
        free(header);
    }
    return status;
}

// repfiles98 0x40dd78: the encoder's components: the first takes 2x2
// sampling and tables 0 when there are three; the others take tables 1.
static int __stdcall victorJpegSetupComponents(int components)
{
    unsigned short selector = 0;
    VictorJpegComponent* component;
    g_victorJpegPosition = 0;
    for (component = g_victorJpegComponents;
         component < g_victorJpegComponents + 4; ++component)
        memset(component, 0, sizeof(*component));
    if (components) {
        VictorJpegComponent* component = g_victorJpegComponents;
        int count = components;
        do {
            unsigned short sampling;
            if (component == g_victorJpegComponents && components > 1)
                sampling = 2;
            else
                sampling = 1;
            component->m_horizontal = sampling;
            component->m_vertical = sampling;
            component->m_quantSelector = selector;
            component->m_quant = (short*)g_victorJpegQuantTables[selector].m_table;
            component->m_dcSelector = selector;
            component->m_dc = (VictorJpegHuffman*)g_victorJpegDcTables[selector].m_table;
            component->m_acSelector = selector;
            component->m_ac = (VictorJpegHuffman*)g_victorJpegAcTables[selector].m_table;
            selector = 1;
            ++component;
        } while (--count);
    }
    return victorJpegSetupFrame(components);
}

// repfiles98 0x40de20: builds the four standard Huffman tables for
// encoding.
static int __stdcall victorJpegBuildEncoderTables(void)
{
    VictorJpegHuffman* huffman;
    g_victorJpegBitBuffer = 0;
    g_victorJpegBitCount = 0;
    huffman = (VictorJpegHuffman*)(calloc(4 * sizeof(VictorJpegHuffman), 1));
    if (!huffman)
        return -14;
    g_victorJpegDcTables[0].m_table = huffman;
    victorJpegBuildHuffman(g_victorJpegDcLuminanceBits, g_victorJpegDcLuminanceValues, 12,
                           huffman, 0);
    g_victorJpegAcTables[0].m_table = huffman + 1;
    victorJpegBuildHuffman(g_victorJpegAcLuminanceBits, g_victorJpegAcLuminanceValues, 162,
                           huffman + 1, 0);
    g_victorJpegDcTables[1].m_table = huffman + 2;
    victorJpegBuildHuffman(g_victorJpegDcChrominanceBits, g_victorJpegDcChrominanceValues, 12,
                           huffman + 2, 0);
    huffman += 3;
    g_victorJpegAcTables[1].m_table = huffman;
    victorJpegBuildHuffman(g_victorJpegAcChrominanceBits, g_victorJpegAcChrominanceValues, 162,
                           huffman, 0);
    return 0;
}

// repfiles98 0x40ded8: the quality (1..100) as the IJG percentage scale of
// the standard tables.
static int __stdcall victorJpegScaleQuantTables(int quality)
{
    int scale;
    short* quant;
    if (quality <= 0)
        quality = 1;
    else if (quality > 100)
        quality = 100;
    if (quality >= 50)
        scale = (100 - quality) * 2;
    else
        scale = 5000 / quality;
    quant = (short*)(calloc(0x80, sizeof(short)));
    if (!quant)
        return -14;
    victorJpegScaleQuantTable(&g_victorJpegQuantTables[0], quant,
                              g_victorJpegLuminanceQuantizer, scale);
    victorJpegScaleQuantTable(&g_victorJpegQuantTables[1], quant + 64,
                              g_victorJpegChrominanceQuantizer, scale);
    return 0;
}

// repfiles98 0x40df68: the memory output's write: one chunk per call.
static unsigned int __stdcall victorJpegWriteMemory(int file, const void* buffer, unsigned int count)
{
    unsigned int written = (unsigned int)(-1);
    if (file >= 1 && file <= 4) {
        VictorJpegMemoryOutput* output = &g_victorJpegMemoryOutputs[file - 1];
        VictorJpegChunk* chunk = victorJpegAppendChunk(output);
        if (chunk) {
            written = count;
            if (written) {
                chunk->m_data = calloc(written, 1);
                if (chunk->m_data)
                    memcpy(chunk->m_data, buffer, written);
            }
            chunk->m_size = written;
            output->m_size += written;
        }
    }
    return written;
}

// repfiles98 0x40dfe0: frees a memory output's chunks.
static int __stdcall victorJpegCloseMemoryOutput(int file)
{
    if (file >= 1 && file <= 4) {
        VictorJpegMemoryOutput* output = &g_victorJpegMemoryOutputs[file - 1];
        VictorJpegChunk* chunk = output->m_head;
        int count = output->m_count;
        while (count-- > 0) {
            output->m_tail = chunk->m_next;
            if (chunk) {
                free(chunk->m_data);
                free(chunk);
            }
            chunk = output->m_tail;
        }
        output->m_handle = 0;
    }
    return 0;
}

// repfiles98 0x40e040
static int __stdcall victorJpegCreateMemoryOutput(void)
{
    int i;
    for (i = 0; i < 4; ++i) {
        if (!g_victorJpegMemoryOutputs[i].m_handle) {
            memset(&g_victorJpegMemoryOutputs[i], 0, sizeof(g_victorJpegMemoryOutputs[i]));
            g_victorJpegMemoryOutputs[i].m_handle = i + 1;
            return i + 1;
        }
    }
    return -10;
}

// repfiles98 0x40e070: appends bits to the entropy-coded data, stuffing a
// zero after each 0xff and flushing the buffer when nearly full.
static void __stdcall victorJpegPutBits(unsigned long code, int size)
{
    unsigned long bits;
    int count;
    if (!size)
        return;
    bits = code & ((1 << size) - 1);
    count = g_victorJpegBitCount + size;
    bits <<= 32 - count;
    bits |= g_victorJpegBitBuffer;
    if (count >= 8) {
        unsigned int bytes = count >> 3;
        count -= bytes * 8;
        do {
            unsigned int value;
            if (g_victorJpegPosition >= 0xfff0) {
                if (g_victorJpegWrite(g_victorJpegFile, g_victorJpegBuffer, g_victorJpegPosition)
                    != g_victorJpegPosition)
                    RaiseException(0x27, 0, 0, 0);
                g_victorJpegPosition = 0;
            }
            value = bits >> 24;
            g_victorJpegBuffer[g_victorJpegPosition] = (unsigned char)value;
            ++g_victorJpegPosition;
            if (value == 0xff) {
                g_victorJpegBuffer[g_victorJpegPosition] = 0;
                ++g_victorJpegPosition;
            }
            bits <<= 8;
        } while (--bytes);
    }
    g_victorJpegBitBuffer = bits;
    g_victorJpegBitCount = count;
}

// repfiles98 0x40e148: Huffman-encodes one block: the DC difference, then
// the AC terms as runs of zeros, ZRL and EOB.
static void __stdcall victorJpegEncodeBlock(short* coefficients, VictorJpegComponent* component)
{
    VictorJpegHuffman* dc = component->m_dc;
    VictorJpegHuffman* ac = component->m_ac;
    short value = coefficients[0];
    int bits;
    int magnitude;
    int size;
    unsigned int run;
    short* coefficient;
    int i;
    coefficients[0] = (short)(value - component->m_predictor);
    component->m_predictor = value;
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
    victorJpegPutBits(dc->m_codes[size], dc->m_sizes[size]);
    victorJpegPutBits(bits, (char)size);
    run = 0;
    coefficient = coefficients + 1;
    for (i = 63; i; --i, ++coefficient) {
        unsigned int symbol;
        bits = *coefficient;
        if (!bits) {
            ++run;
            continue;
        }
        if (run > 15) {
            unsigned int zeros = run >> 4;
            run -= zeros << 4;
            do {
                victorJpegPutBits(ac->m_codes[0xf0], ac->m_sizes[0xf0]);
            } while (--zeros);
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
        victorJpegPutBits(ac->m_codes[symbol], ac->m_sizes[symbol]);
        victorJpegPutBits(bits, (char)size);
        run = 0;
    }
    if (run)
        victorJpegPutBits(ac->m_codes[0], ac->m_sizes[0]);
}

// repfiles98 0x40e268: quantizes the block, rounding to nearest, into
// zigzag order.
static void __stdcall victorJpegQuantize(short* quant, short* coefficients)
{
    short ordered[64];
    unsigned int i;
    for (i = 0; i < 64; ++i) {
        short value = coefficients[g_victorJpegZigzagOrder[i]];
        short half = (short)((unsigned short)quant[i] >> 1);
        if (value < 0)
            half = -half;
        ordered[i] = (short)((value + half) / quant[i]);
    }
    memcpy(coefficients, ordered, sizeof(ordered));
}

// repfiles98 0x40e2cc: level shift, then the 8x8 forward DCT (two passes
// over 13-bit fractions).
static void __stdcall victorJpegForwardDct(short* coefficients, unsigned char* pixels)
{
    short work[64];
    int i;
    short* source;
    short* destination;
    short passes;
    for (i = 64; i; --i)
        *coefficients++ = (short)(*pixels++ - 0x80);
    coefficients -= 64;
    source = coefficients;
    destination = work;
    passes = 2;
    for (;;) {
        short row;
        for (row = 8; --row >= 0;) {
            short sum07 = source[7] + source[0];
            short sum16 = source[6] + source[1];
            short sum25 = source[5] + source[2];
            short sum34 = source[4] + source[3];
            short difference34 = source[3] - source[4];
            short difference25 = source[2] - source[5];
            short difference16 = source[1] - source[6];
            short difference07 = source[0] - source[7];
            short even0 = sum07 + sum34;
            short even1 = sum16 + sum25;
            short even2 = sum16 - sum25;
            short even3 = sum07 - sum34;
            short odd0;
            short odd1;
            short odd6;
            short odd2;
            short odd8;
            short odd4;
            destination[0] = (short)(((short)(even0 + even1) * 0xb505 + 0x10000) >> 17);
            destination[32] = (short)(((short)(even0 - even1) * 0xb505 + 0x10000) >> 17);
            destination[16] = (short)((even3 * 0xec83 + even2 * 0x61f8 + 0x10000) >> 17);
            destination[48] = (short)((even3 * 0x61f8 - even2 * 0xec83 + 0x10000) >> 17);
            odd0 = (short)(((short)(difference16 + difference25) * 0xb505 + 0x2000) >> 14);
            odd1 = (short)(((short)(difference16 - difference25) * 0xb505 + 0x2000) >> 14);
            difference34 <<= 2;
            difference07 <<= 2;
            odd6 = difference34 + odd1;
            odd2 = difference34 - odd1;
            odd8 = difference07 + odd0;
            odd4 = difference07 - odd0;
            destination[8] = (short)((odd8 * 0x3ec5 + odd6 * 0xc7c + 0x10000) >> 17);
            destination[56] = (short)((odd8 * 0xc7c - odd6 * 0x3ec5 + 0x10000) >> 17);
            destination[40] = (short)((odd4 * 0x238e + odd2 * 0x3537 + 0x10000) >> 17);
            destination[24] = (short)((odd4 * 0x3537 - odd2 * 0x238e + 0x10000) >> 17);
            source += 8;
            ++destination;
        }
        source = work;
        destination = coefficients;
        if (--passes <= 0)
            break;
    }
}

// repfiles98 0x40e580: copies each block's pixels out of its plane,
// averaged down by the component's subsampling.
static void __stdcall victorJpegReduceBlocks(void)
{
    int last = 0xff;
    unsigned int reduceX;
    unsigned int reduceY;
    unsigned int area;
    unsigned int half;
    int full;
    unsigned int block;
    for (block = 0; block < g_victorJpegFrame.m_blocks; ++block) {
        unsigned char* destination = g_victorJpegFrame.m_blockPixels[block];
        unsigned char* source = g_victorJpegFrame.m_blockTargets[block];
        int index = g_victorJpegFrame.m_blockComponents[block];
        if (last != index) {
            VictorJpegComponent* component = &g_victorJpegComponents[index - 1];
            reduceX = (unsigned short)(g_victorJpegFrame.m_maxHorizontal / component->m_horizontal);
            reduceY = (unsigned short)(g_victorJpegFrame.m_maxVertical / component->m_vertical);
            area = reduceY * reduceX;
            half = area >> 1;
            full = g_victorJpegFrame.m_maxHorizontal == component->m_horizontal
                && g_victorJpegFrame.m_maxVertical == component->m_vertical;
            last = index;
        }
        if (full) {
            int row;
            for (row = 8; row; --row) {
                memcpy(destination, source, 8);
                source += g_victorJpegFrame.m_mcuWidth;
                destination += 8;
            }
        } else {
            unsigned int rowStep = g_victorJpegFrame.m_mcuWidth * reduceY;
            int row;
            for (row = 8; row; --row) {
                unsigned char* from = source;
                int column;
                for (column = 8; column; --column) {
                    unsigned int sum = 0;
                    unsigned char* line = from;
                    if (reduceY) {
                        unsigned int y;
                        for (y = reduceY; y; --y) {
                            unsigned int x;
                            for (x = 0; x < reduceX; ++x)
                                sum += line[x];
                            line += g_victorJpegFrame.m_mcuWidth;
                        }
                    }
                    *destination++ = (unsigned char)((half + sum) / area);
                    from += reduceX;
                }
                source += rowStep;
            }
        }
    }
}

// repfiles98 0x40e710: converts the MCU's RGB planes to YCbCr in place
// (14-bit fractions of ITU-R BT.601).
static void __stdcall victorJpegRgbToYcc(void)
{
    unsigned char* red;
    unsigned char* green;
    unsigned char* blue;
    int count;
    if (g_victorJpegFrame.m_components < 3)
        return;
    red = g_victorJpegFrame.m_planes[0];
    green = g_victorJpegFrame.m_planes[1];
    blue = g_victorJpegFrame.m_planes[2];
    count = g_victorJpegFrame.m_mcuWidth * g_victorJpegFrame.m_mcuHeight;
    if (count <= 0)
        return;
    do {
        int r = *red;
        int g = *green;
        int b = *blue;
        int y = (r * 4899 + g * 9617 + b * 1868 + 0x2000) >> 14;
        int cb = (((b + 0x100) << 13) - g * 5427 - r * 2765) >> 14;
        int cr = (((r + 0x100) << 13) - b * 1332 - g * 6860) >> 14;
        *red++ = (unsigned char)y;
        *green++ = (unsigned char)cb;
        *blue++ = (unsigned char)cr;
    } while (--count);
}

// repfiles98 0x40e854: fills a partial MCU's planes by repeating the last
// column and the last row.
static void __stdcall victorJpegPadEdges(unsigned int columns, unsigned int rows)
{
    unsigned int plane;
    for (plane = 0; plane < g_victorJpegFrame.m_components; ++plane) {
        if (columns && columns < g_victorJpegFrame.m_mcuWidth) {
            unsigned char* line = g_victorJpegFrame.m_planes[plane];
            unsigned int row;
            if (!rows)
                continue;
            for (row = rows; row; --row) {
                unsigned char* edge = line + columns;
                memset(edge, edge[-1], g_victorJpegFrame.m_mcuWidth - columns);
                line += g_victorJpegFrame.m_mcuWidth;
            }
        }
        if (rows && rows < g_victorJpegFrame.m_mcuHeight) {
            unsigned char* source = g_victorJpegFrame.m_planes[plane]
                + (rows - 1) * g_victorJpegFrame.m_mcuWidth;
            unsigned char* destination = source + g_victorJpegFrame.m_mcuWidth;
            unsigned int row;
            for (row = rows; row < g_victorJpegFrame.m_mcuHeight; ++row) {
                memcpy(destination, source, g_victorJpegFrame.m_mcuWidth);
                destination += g_victorJpegFrame.m_mcuWidth;
            }
        }
    }
}

// repfiles98 0x40e968: BGR pixels into the RGB planes.
static void __stdcall victorJpegFetchRgb(imgdes* image, unsigned char* pixels,
                                         unsigned int columns, unsigned int rows)
{
    unsigned char* red = g_victorJpegFrame.m_planes[0];
    unsigned char* green = g_victorJpegFrame.m_planes[1];
    unsigned char* blue = g_victorJpegFrame.m_planes[2];
    while (rows--) {
        unsigned char* from = pixels;
        unsigned int x;
        for (x = 0; x < columns; ++x) {
            blue[x] = *from++;
            green[x] = *from++;
            red[x] = *from++;
        }
        pixels -= image->buffwidth;
        blue += g_victorJpegFrame.m_mcuWidth;
        green += g_victorJpegFrame.m_mcuWidth;
        red += g_victorJpegFrame.m_mcuWidth;
    }
}

// repfiles98 0x40e9e0
static void __stdcall victorJpegFetchGray(imgdes* image, unsigned char* pixels,
                                          unsigned int columns, unsigned int rows)
{
    unsigned char* plane = g_victorJpegFrame.m_planes[0];
    while (rows--) {
        memcpy(plane, pixels, columns);
        pixels -= image->buffwidth;
        plane += g_victorJpegFrame.m_mcuWidth;
    }
}

// repfiles98 0x40ea30: palette indices into the RGB planes.
static void __stdcall victorJpegFetchPalette(imgdes* image, unsigned char* pixels,
                                             unsigned int columns, unsigned int rows)
{
    unsigned char* red = g_victorJpegFrame.m_planes[0];
    unsigned char* green = g_victorJpegFrame.m_planes[1];
    unsigned char* blue = g_victorJpegFrame.m_planes[2];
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
        blue += g_victorJpegFrame.m_mcuWidth;
        green += g_victorJpegFrame.m_mcuWidth;
        red += g_victorJpegFrame.m_mcuWidth;
    }
}

// repfiles98 0x40eacc: the YCbCr to RGB terms for every chroma value
// (ITU-R BT.601 factors in 14-bit fractions of the doubled, centred value).
static int __stdcall victorJpegBuildColorTables(void)
{
    unsigned char* tables = (unsigned char*)(calloc(0xc00, 1));
    int i;
    if (!tables)
        return -14;
    g_victorJpegColorTables.m_redFromCr = (short*)tables;
    g_victorJpegColorTables.m_blueFromCb = (short*)(tables + 0x200);
    g_victorJpegColorTables.m_greenFromCr = (long*)(tables + 0x400);
    g_victorJpegColorTables.m_greenFromCb = (long*)(tables + 0x800);
    for (i = 0; i < 256; ++i) {
        int value = i * 2 - 255;
        g_victorJpegColorTables.m_redFromCr[i] = (short)((value * 11485 + 0x2000) / 16384);
        g_victorJpegColorTables.m_blueFromCb[i] = (short)((value * 14516 + 0x2000) / 16384);
        g_victorJpegColorTables.m_greenFromCb[i] = -(value * 2819);
        g_victorJpegColorTables.m_greenFromCr[i] = 0x2000 - value * 5850;
    }
    return 0;
}

// repfiles98 0x40ebc4: one standard table scaled by percent and clamped;
// a value over 255 makes the table 16-bit.
static void __stdcall victorJpegScaleQuantTable(VictorJpegTable* table, short* quant,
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

// repfiles98 0x40ec3c (exported)
int __stdcall jpeginfo(const char* filename, VictorJpegData* data)
{
    int status;
    if (!g_victorLock4.m_initialized) {
        InitializeCriticalSection(&g_victorLock4.m_section);
        g_victorLock4.m_initialized = 1;
    }
    EnterCriticalSection(&g_victorLock4.m_section);
    status = victorJpegReadHeader(filename, 0, data);
    LeaveCriticalSection(&g_victorLock4.m_section);
    return status;
}

// repfiles98 0x40ec88 (exported)
int __stdcall jpeginfofrombuffer(unsigned char* buffer, VictorJpegData* data)
{
    int status;
    if (!g_victorLock4.m_initialized) {
        InitializeCriticalSection(&g_victorLock4.m_section);
        g_victorLock4.m_initialized = 1;
    }
    EnterCriticalSection(&g_victorLock4.m_section);
    status = victorJpegReadHeader(0, buffer, data);
    LeaveCriticalSection(&g_victorLock4.m_section);
    return status;
}

// repfiles98 0x40ecd4
VA(0x006046a0, 0x1f)  // g_victorModuleCleanups[4]; external Victor library
VA_AT(h3maped, 0x004fcee0, 0x1f)
VA_AT(h3ccmped, 0x00463c40, 0x1f)
void __cdecl victorDestroyLock4(void)
{
    if (g_victorLock4.m_initialized) {
        DeleteCriticalSection(&g_victorLock4.m_section);
        g_victorLock4.m_initialized = 0;
    }
}

// repfiles98 0x40ecf4: notes each table of a DQT segment: its precision and
// the file offset of its values.
static void __stdcall victorJpegNoteQuantTables(unsigned char* marker, long offset)
{
    unsigned int length = (unsigned short)((marker[2] << 8) | marker[3]) + 2;
    unsigned int position = 4;
    offset += 5;
    do {
        unsigned char specification = marker[position];
        unsigned int precision = specification >> 4;
        unsigned int size = (precision << 6) + 0x41;
        VictorJpegTable* table = &g_victorJpegQuantTables[specification & 0xf];
        table->m_offset = offset;
        table->m_info = (unsigned short)precision;
        position += size;
        offset += size;
    } while (length > position);
}

// repfiles98 0x40ed54: notes each table of a DHT segment: its value count
// and the file offset of its definition.
static void __stdcall victorJpegNoteHuffmanTables(unsigned char* marker, long offset)
{
    unsigned int length = (unsigned short)((marker[2] << 8) | marker[3]) + 2;
    unsigned int position = 4;
    offset += 5;
    do {
        unsigned int count = 0;
        unsigned char* bits = marker + position;
        unsigned int i;
        unsigned int size;
        unsigned char specification;
        VictorJpegTable* table;
        for (i = 1; i <= 16; ++i)
            count += bits[i];
        size = count + 17;
        specification = *bits;
        if (!(specification & 0xf0))
            table = &g_victorJpegDcTables[specification & 0xf];
        else
            table = &g_victorJpegAcTables[specification & 0xf];
        table->m_offset = offset;
        table->m_info = (unsigned short)count;
        position += size;
        offset += size;
    } while (length > position);
}

// repfiles98 0x40edd8: a quantization table's values, 8- or 16-bit
// (big-endian).
static void __stdcall victorJpegWriteQuantTable(VictorJpegTable* table, unsigned char* out)
{
    short* quant = (short*)table->m_table;
    unsigned short* words = (unsigned short*)out;
    unsigned char* bytes = out;
    int i;
    for (i = 64; i; --i) {
        int value = *quant++;
        if (table->m_info)
            *words++ = (unsigned short)((value << 8) | (value >> 8));
        else
            *bytes++ = (unsigned char)value;
    }
}

// repfiles98 0x40ee20: lays out the MCU for the components: its size, its
// blocks and their places in the planes, and one block of memory for the
// blocks, the planes, the I/O buffer and the coefficients; picks the pixel
// movers for the colour mode.
static int __stdcall victorJpegSetupFrame(unsigned int components)
{
    int target = 0;
    int block;
    VictorJpegComponent* component;
    unsigned int i;
    unsigned int planeSize;
    unsigned char* memory;
    memset(&g_victorJpegFrame, 0, sizeof(g_victorJpegFrame));
    g_victorJpegFrame.m_components = (unsigned short)components;
    block = 0;
    component = g_victorJpegComponents;
    for (i = 0; i < components; ++i, ++component) {
        unsigned short horizontal = component->m_horizontal;
        unsigned int blocks;
        if (g_victorJpegFrame.m_maxHorizontal < horizontal)
            g_victorJpegFrame.m_maxHorizontal = horizontal;
        if (g_victorJpegFrame.m_maxVertical < component->m_vertical)
            g_victorJpegFrame.m_maxVertical = component->m_vertical;
        blocks = component->m_vertical * horizontal;
        g_victorJpegFrame.m_blocks = (unsigned short)(g_victorJpegFrame.m_blocks + blocks);
        while (blocks--)
            g_victorJpegFrame.m_blockComponents[block++] = (unsigned char)(i + 1);
    }
    g_victorJpegFrame.m_mcuWidth = (unsigned short)(g_victorJpegFrame.m_maxHorizontal << 3);
    g_victorJpegFrame.m_mcuHeight = (unsigned short)(g_victorJpegFrame.m_maxVertical << 3);
    planeSize = g_victorJpegFrame.m_mcuWidth * g_victorJpegFrame.m_mcuHeight;
    memory = (unsigned char*)(calloc(g_victorJpegFrame.m_components * planeSize + (g_victorJpegFrame.m_blocks << 6)
               + 0x10080, 1));
    if (!memory)
        return -14;
    for (i = 0; i < g_victorJpegFrame.m_blocks; ++i) {
        g_victorJpegFrame.m_blockPixels[i] = memory;
        memory += 64;
    }
    for (i = 0; i < g_victorJpegFrame.m_components; ++i) {
        g_victorJpegFrame.m_planes[i] = memory;
        memory += planeSize;
    }
    g_victorJpegFrame.m_store = g_victorJpegColorMode ? victorJpegStoreGray : victorJpegStoreRgb;
    if (!g_victorJpegColorMode)
        g_victorJpegFrame.m_fetch = victorJpegFetchRgb;
    else
        g_victorJpegFrame.m_fetch =
            g_victorJpegColorMode == 1 ? victorJpegFetchPalette : victorJpegFetchGray;
    g_victorJpegBuffer = memory;
    g_victorJpegFrame.m_coefficients = (short*)(memory + 0x10000);
    component = g_victorJpegComponents;
    for (i = 0; i < g_victorJpegFrame.m_components; ++i, ++component) {
        unsigned char* row = g_victorJpegFrame.m_planes[i];
        unsigned int blockWidth = (unsigned short)(g_victorJpegFrame.m_mcuWidth / component->m_horizontal);
        unsigned int blockHeight = (unsigned short)(g_victorJpegFrame.m_mcuHeight / component->m_vertical);
        unsigned int y;
        for (y = 0; y < component->m_vertical; ++y) {
            unsigned char* place = row;
            unsigned int x;
            for (x = 0; x < component->m_horizontal; ++x) {
                g_victorJpegFrame.m_blockTargets[target++] = place;
                place += blockWidth;
            }
            row += g_victorJpegFrame.m_mcuWidth * blockHeight;
        }
    }
    return 0;
}

// repfiles98 0x40f084: decodes one Huffman symbol bit by bit; a code
// longer than 16 bits raises.
static int __stdcall victorJpegDecodeHuffman(VictorJpegHuffman* huffman)
{
    long code = 0;
    int length = 0;
    int value;
    do {
        if (!g_victorJpegBitCount) {
            code = (code << 1) | victorJpegGetBits(1);
        } else {
            --g_victorJpegBitCount;
            code = (code << 1) | ((g_victorJpegBitBuffer >> g_victorJpegBitCount) & 1);
        }
        ++length;
    } while (code > huffman->m_maxCode[length]);
    if (length <= 16)
        value = huffman->m_values[(unsigned short)(code - huffman->m_minCode[length] + huffman->m_valuePointer[length])];
    else
        RaiseException(0xe0000075, 0, 0, 0);
    return value;
}

// repfiles98 0x40f138: the readable length of a block, by bisection.
static unsigned int __stdcall victorJpegReadableLength(const void* pointer, unsigned int size)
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

// repfiles98 0x40f178: appends a chunk to a memory output's ring.
static VictorJpegChunk* __stdcall victorJpegAppendChunk(VictorJpegMemoryOutput* output)
{
    VictorJpegChunk* chunk = (VictorJpegChunk*)(calloc(1, sizeof(VictorJpegChunk)));
    if (!chunk)
        return 0;
    if (!output->m_head) {
        output->m_head = chunk;
        chunk->m_next = chunk;
        chunk->m_previous = chunk;
    } else {
        chunk->m_next = output->m_tail->m_next;
        chunk->m_previous = output->m_tail;
        chunk->m_next->m_previous = chunk;
        chunk->m_previous->m_next = chunk;
    }
    ++output->m_count;
    output->m_tail = chunk;
    return chunk;
}
