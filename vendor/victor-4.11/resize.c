// Reconstructed Victor resize module (Catenary Systems). No retail body:
// only the print member's dropped code and resize itself call these
// functions, so /OPT:REF drops every function below (VC5's /O2 implies
// /Gy). The member is pulled by the print member's dropped code
// (docs/vc6/victor-library.md, "Period copies of the library"). Each body
// is reconstructed from the 1997 Victor build `repfiles98.dll` (addresses
// below), where the module stands as one group (0x407630..0x407d98). The
// archive's member (/Od SoD 3.1 game 0x7416c0..0x741dfc) keeps this order:
// resize, the three row resamplers, the scale map and the overlap test
// (external, too large to be saved for expansion). The masks step with
// `ror`/`adc` in inline assembly; the byte resamplers' column loops are
// assembly between C statements (unoptimized frames whose locals take the
// name walk, docs/vc6/victor-library.md). Internal names are ours.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

typedef void (*VictorResampleRows)(unsigned char* source,
                                   unsigned char* destination,
                                   imgdes* sourceImage,
                                   imgdes* destinationImage,
                                   VictorScaleMap* columns,
                                   VictorScaleMap* rows, int width);

int victorImageAreasOverlap(imgdes* first, imgdes* second);
static void victorResampleMonochromeRows(unsigned char* source,
    unsigned char* destination, imgdes* sourceImage, imgdes* destinationImage,
    VictorScaleMap* columns, VictorScaleMap* rows, int width);
static void victorResampleTrueColorRows(unsigned char* source,
    unsigned char* destination, imgdes* sourceImage, imgdes* destinationImage,
    VictorScaleMap* columns, VictorScaleMap* rows, int width);
static void victorResampleIndexedRows(unsigned char* source,
    unsigned char* destination, imgdes* sourceImage, imgdes* destinationImage,
    VictorScaleMap* columns, VictorScaleMap* rows, int width);

// repfiles98 0x407630: resizes the source area into the destination area.
// When both areas share one buffer and overlap, it resamples into a
// temporary image and copies that back.
//
// The 1993 resize.c checks both ranges together. It and VIC32__.DLL
// (0x407688) first form the logical AND of the two extents. VC5 gives
// this test the short branches at 0x74173e and 0x741742. Separate zero
// tests put the error return at the end and enlarge the aligned span by 16.
OD_ADDRESS(0x007416c0, 0x1ec)
int _export WINAPI resize(imgdes* srcimg, imgdes* desimg)
{
    int status;
    int allocated = -14;
    VictorResampleRows resample;
    VictorScaleMap columns, rows;
    imgdes temporary;
    imgdes* target;
    int sourceWidth;
    int sourceHeight;
    int width;
    int height;
    if ((status = checkrange1_(srcimg)) != 0 ||
        (status = checkrange1_(desimg)) != 0)
        return status;
    if (srcimg->bmh->biBitCount != desimg->bmh->biBitCount)
        return victorUnsupportedBitDepth;
    sourceWidth = srcimg->endx - srcimg->stx + 1;
    sourceHeight = srcimg->endy - srcimg->sty + 1;
    width = desimg->endx - desimg->stx + 1;
    height = desimg->endy - desimg->sty + 1;
    if ((width && height) == 0)
        return -1;
    if (srcimg->bmh->biBitCount == victorIndexedColor)
        resample = victorResampleIndexedRows;
    else if (srcimg->bmh->biBitCount == victorTrueColor)
        resample = victorResampleTrueColorRows;
    else
        resample = victorResampleMonochromeRows;
    victorBuildScaleMap(&columns, width, sourceWidth);
    victorBuildScaleMap(&rows, height, sourceHeight);
    if (columns.m_steps && rows.m_steps) {
        unsigned char* from;
        unsigned char* to;
        if (victorImageAreasOverlap(srcimg, desimg) == 1)
            allocated = allocimage(&temporary, width, height, srcimg->bmh->biBitCount);
        target = &temporary;
        if (allocated)
            target = desimg;
        from = srcimg->ibuff
            + srcimg->buffwidth * (srcimg->bmh->biHeight - srcimg->sty - 1)
            + (srcimg->bmh->biBitCount * srcimg->stx >> 3);
        to = target->ibuff
            + target->buffwidth * (target->bmh->biHeight - target->sty - 1)
            + (target->bmh->biBitCount * target->stx >> 3);
        resample(from, to, srcimg, target, &columns, &rows, width);
        if (!allocated) {
            // Both the DOS scratch copy and VIC32__.DLL (0x407793) test
            // success here. VC5 already knows the last range check passed.
            if (status == 0)
                status = copyimagebits(&temporary, desimg);
            freeimage(&temporary);
        }
        copyimagepalette(srcimg, desimg);
    } else {
        status = -14;
    }
    if (columns.m_steps)
        free(columns.m_steps);
    if (rows.m_steps)
        free(rows.m_steps);
    return status;
}

// repfiles98 0x407c80: 8-bit rows, one byte a pixel. The column loops are assembly between C statements (an unoptimized frame).
OD_ADDRESS(0x007418b0, 0x11e)
static void victorResampleIndexedRows(unsigned char* source,
    unsigned char* destination, imgdes* sourceImage, imgdes* destinationImage,
    VictorScaleMap* columns, VictorScaleMap* rows, int width)
{
    int yenlarge;
    unsigned char* xmap;
    unsigned int xcount;
    int xgrow;
    unsigned char* ysteps;
    unsigned int ny;
    unsigned char ymask;
    xmap = columns->m_steps;
    xcount = columns->m_count;
    xgrow = columns->m_enlarge;
    ysteps = rows->m_steps;
    ny = rows->m_count;
    yenlarge = rows->m_enlarge;
    __asm cld
    ymask = 0x80;
    while (ny-- > 0) {
        if (*ysteps & ymask) {
            __asm {
                mov edi, destination
                mov esi, source
                mov ebx, xmap
                mov edx, 80h
                mov ecx, xcount
                cmp xgrow, 0
                je reduce
            enlarge:
                dec ecx
                jl rowDone
                test byte ptr [ebx], dl
                je repeat
                movsb
                ror dl, 1
                adc ebx, 0
                jmp enlarge
            repeat:
                mov al, [esi-1]
                stosb
                ror dl, 1
                adc ebx, 0
                jmp enlarge
            reduce:
                dec ecx
                jl rowDone
                test byte ptr [ebx], dl
                je skip
                movsb
                ror dl, 1
                adc ebx, 0
                jmp reduce
            skip:
                inc esi
                ror dl, 1
                adc ebx, 0
                jmp reduce
            }
        rowDone:
            destination -= destinationImage->buffwidth;
            source -= sourceImage->buffwidth;
        } else if (yenlarge) {
            memcpy(destination, destination + destinationImage->buffwidth, width);
            destination -= destinationImage->buffwidth;
        } else {
            source -= sourceImage->buffwidth;
        }
        __asm {
            ror ymask, 1
            adc ysteps, 0
        }
    }
}

// repfiles98 0x407b54: 24-bit rows, three bytes a pixel.
OD_ADDRESS(0x007419d0, 0x12d)
static void victorResampleTrueColorRows(unsigned char* source,
    unsigned char* destination, imgdes* sourceImage, imgdes* destinationImage,
    VictorScaleMap* columns, VictorScaleMap* rows, int width)
{
    int yenlarge;
    unsigned char* xmap;
    unsigned int xcount;
    int xgrow;
    unsigned char* ysteps;
    unsigned int ny;
    unsigned char ymask;
    xmap = columns->m_steps;
    xcount = columns->m_count;
    xgrow = columns->m_enlarge;
    ysteps = rows->m_steps;
    ny = rows->m_count;
    yenlarge = rows->m_enlarge;
    __asm cld
    ymask = 0x80;
    while (ny-- > 0) {
        if (*ysteps & ymask) {
            __asm {
                mov edi, destination
                mov esi, source
                mov ebx, xmap
                mov edx, 80h
                mov ecx, xcount
                cmp xgrow, 0
                je reduce
            enlarge:
                dec ecx
                jl rowDone
                test byte ptr [ebx], dl
                je repeat
                movsw
                movsb
                ror dl, 1
                adc ebx, 0
                jmp enlarge
            repeat:
                mov ax, [esi-3]
                stosw
                mov al, [esi-1]
                stosb
                ror dl, 1
                adc ebx, 0
                jmp enlarge
            reduce:
                dec ecx
                jl rowDone
                test byte ptr [ebx], dl
                je skip
                movsw
                movsb
                ror dl, 1
                adc ebx, 0
                jmp reduce
            skip:
                add esi, 3
                ror dl, 1
                adc ebx, 0
                jmp reduce
            }
        rowDone:
            destination -= destinationImage->buffwidth;
            source -= sourceImage->buffwidth;
        } else if (yenlarge) {
            memcpy(destination, destination + destinationImage->buffwidth, width * 3);
            destination -= destinationImage->buffwidth;
        } else {
            source -= sourceImage->buffwidth;
        }
        __asm {
            ror ymask, 1
            adc ysteps, 0
        }
    }
}

// repfiles98 0x407950: monochrome rows, bit by bit. Each mask steps with
// a `ror`/`adc` pair in assembly, which carries into its byte pointer.
OD_ADDRESS(0x00741b00, 0x1dc)
static void victorResampleMonochromeRows(unsigned char* source,
    unsigned char* destination, imgdes* sourceImage, imgdes* destinationImage,
    VictorScaleMap* columns, VictorScaleMap* rows, int width)
{
    unsigned char* xmap = columns->m_steps;
    unsigned int xcount = columns->m_count;
    int xgrow = columns->m_enlarge;
    unsigned char* ysteps = rows->m_steps;
    unsigned int ny = rows->m_count;
    int yenlarge = rows->m_enlarge;
    int rowBytes = (destinationImage->endx >> 3) - (destinationImage->stx >> 3) + 1;
    unsigned char ymask = 0x80;
    int pixel;
    while (ny-- > 0) {
        if (*ysteps & ymask) {
            unsigned char* to = destination;
            unsigned char* from = source;
            unsigned char* step = xmap;
            unsigned char stepMask = 0x80;
            unsigned char fromMask = (unsigned char)(0x80 >> (sourceImage->stx & 7));
            unsigned char toMask = (unsigned char)(0x80 >> (destinationImage->stx & 7));
            unsigned int count;
            victorClearBits(destination, destinationImage->stx, width);
            count = xcount;
            if (xgrow == 1) {
                while (count-- > 0) {
                    if (*step & stepMask) {
                        pixel = *from & fromMask;
                        if (pixel)
                            *to |= toMask;
                        __asm {
                            ror fromMask, 1
                            adc from, 0
                        }
                    } else if (pixel) {
                        *to |= toMask;
                    }
                    __asm {
                        ror toMask, 1
                        adc to, 0
                        ror stepMask, 1
                        adc step, 0
                    }
                }
            } else {
                while (count-- > 0) {
                    if (*step & stepMask) {
                        if (*from & fromMask)
                            *to |= toMask;
                        __asm {
                            ror toMask, 1
                            adc to, 0
                        }
                    }
                    __asm {
                        ror fromMask, 1
                        adc from, 0
                        ror stepMask, 1
                        adc step, 0
                    }
                }
            }
            destination -= destinationImage->buffwidth;
            source -= sourceImage->buffwidth;
        } else if (yenlarge) {
            memcpy(destination, destination + destinationImage->buffwidth, rowBytes);
            destination -= destinationImage->buffwidth;
        } else {
            source -= sourceImage->buffwidth;
        }
        __asm {
            ror ymask, 1
            adc ysteps, 0
        }
    }
}

// repfiles98 0x4078b8: a Bresenham bit map over the longer of the two
// lengths. Enlarging, a set bit takes the next source pixel and a clear bit
// repeats the last one; reducing, a set bit keeps the source pixel and a
// clear bit skips it. VIC32__.DLL 0x4078d4 saves the source length
// during the swap and sets the two counters before the step pointer.
// The same order puts the pointer at [ebp+0x10] in the SoD loop.
OD_ADDRESS(0x00741ce0, 0x93)
void victorBuildScaleMap(VictorScaleMap* map, int length, int sourceLength)
{
    map->m_enlarge = 1;
    map->m_count = length;
    if (sourceLength > length) {
        map->m_enlarge = 0;
        map->m_count = sourceLength;
    }
    map->m_steps = (unsigned char*)(calloc(map->m_count, 1));
    if (map->m_steps) {
        unsigned char* step;
        unsigned char mask;
        unsigned int threshold;
        unsigned int position;
        unsigned int i;
        if (length > sourceLength) {
            int swap = sourceLength;
            sourceLength = length;
            length = swap;
        }
        threshold = length;
        position = sourceLength;
        step = map->m_steps;
        *step = 0x80;
        mask = 0x40;
        for (i = 1; i < map->m_count; ++i) {
            threshold += length;
            if (threshold > position) {
                position += sourceLength;
                *step |= mask;
            }
            __asm {
                ror mask, 1
                adc step, 0
            }
        }
    }
}

// repfiles98 0x40782c: 1 when two image areas in buffers of equal width
// overlap in memory, else 0.
// VIC32__.DLL 0x40782f loads both buffer bases after the swap and
// before computing the four row addresses. SoD returns the initialized
// result on a stride mismatch at 0x741d96.
OD_ADDRESS(0x00741d80, 0x7c)
int victorImageAreasOverlap(imgdes* first, imgdes* second)
{
    int overlap = 0;
    if (first->buffwidth == second->buffwidth) {
        unsigned char *firstBase, *secondBase;
        unsigned char* firstStart;
        unsigned char* firstEnd;
        unsigned char* secondStart;
        unsigned char* secondEnd;
        if (first->stx > second->stx) {
            imgdes* swap = first;
            first = second;
            second = swap;
        }
        firstBase = first->ibuff;
        secondBase = second->ibuff;
        firstStart = firstBase + first->sty * first->buffwidth;
        firstEnd = firstBase + first->endy * first->buffwidth;
        secondStart = secondBase + second->sty * first->buffwidth;
        secondEnd = secondBase + second->endy * first->buffwidth;
        overlap = first->stx <= second->endx && first->endx >= second->stx
            && firstStart <= secondEnd && firstEnd >= secondStart;
    }
    return overlap;
}
