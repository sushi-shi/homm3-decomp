// Reconstructed Victor resize module (Catenary Systems). No retail body:
// only the print member's dropped code and resize itself call these
// functions, so /OPT:REF drops every function below (VC5's /O2 implies
// /Gy). The member is pulled by the print member's dropped code
// (docs/vc6/victor-library.md, "Period copies of the library"). Each body
// is reconstructed from the 1997 Victor build `repfiles98.dll` (addresses
// below), where the module stands as one group (0x407630..0x407d98). The
// three row resamplers step their bit masks with `ror`/`adc` there (hand
// assembly or inline assembly); they are written as C with the same
// control flow. Internal names are ours.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

typedef void (__stdcall* VictorResampleRows)(unsigned char* source,
                                             unsigned char* destination,
                                             imgdes* sourceImage,
                                             imgdes* destinationImage,
                                             VictorScaleMap* columns,
                                             VictorScaleMap* rows, int width);

static int __stdcall victorImageAreasOverlap(imgdes* first, imgdes* second);
static void __stdcall victorResampleMonochromeRows(unsigned char* source,
    unsigned char* destination, imgdes* sourceImage, imgdes* destinationImage,
    VictorScaleMap* columns, VictorScaleMap* rows, int width);
static void __stdcall victorResampleTrueColorRows(unsigned char* source,
    unsigned char* destination, imgdes* sourceImage, imgdes* destinationImage,
    VictorScaleMap* columns, VictorScaleMap* rows, int width);
static void __stdcall victorResampleIndexedRows(unsigned char* source,
    unsigned char* destination, imgdes* sourceImage, imgdes* destinationImage,
    VictorScaleMap* columns, VictorScaleMap* rows, int width);

// repfiles98 0x407630: resizes the source area into the destination area.
// When both areas share one buffer and overlap, it resamples into a
// temporary image and copies that back.
int __stdcall resize(imgdes* source, imgdes* destination)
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
    status = victorValidateBitmap(source);
    if (status)
        return status;
    status = victorValidateBitmap(destination);
    if (status)
        return status;
    if (destination->bmh->biBitCount != source->bmh->biBitCount)
        return victorUnsupportedBitDepth;
    sourceWidth = source->endx - source->stx + 1;
    sourceHeight = source->endy - source->sty + 1;
    width = destination->endx - destination->stx + 1;
    height = destination->endy - destination->sty + 1;
    if (!(width && height))
        return -1;
    if (source->bmh->biBitCount == victorIndexedColor)
        resample = victorResampleIndexedRows;
    else if (source->bmh->biBitCount == victorTrueColor)
        resample = victorResampleTrueColorRows;
    else
        resample = victorResampleMonochromeRows;
    victorBuildScaleMap(&columns, width, sourceWidth);
    victorBuildScaleMap(&rows, height, sourceHeight);
    if (columns.m_steps && rows.m_steps) {
        unsigned char* from;
        unsigned char* to;
        if (victorImageAreasOverlap(source, destination) == 1)
            allocated = allocimage(&temporary, width, height, source->bmh->biBitCount);
        target = &temporary;
        if (allocated)
            target = destination;
        from = source->ibuff
            + source->buffwidth * (source->bmh->biHeight - source->sty - 1)
            + (source->bmh->biBitCount * source->stx >> 3);
        to = target->ibuff
            + target->buffwidth * (target->bmh->biHeight - target->sty - 1)
            + (target->bmh->biBitCount * target->stx >> 3);
        resample(from, to, source, target, &columns, &rows, width);
        if (!allocated) {
            if (!status)
                status = copyimagebits(&temporary, destination);
            freeimage(&temporary);
        }
        copyimagepalette(source, destination);
    } else {
        status = -14;
    }
    if (columns.m_steps)
        free(columns.m_steps);
    if (rows.m_steps)
        free(rows.m_steps);
    return status;
}

// repfiles98 0x40782c: 1 when two image areas in buffers of equal width
// overlap in memory, else 0.
static int __stdcall victorImageAreasOverlap(imgdes* first, imgdes* second)
{
    int overlap = 0;
    if (second->buffwidth == first->buffwidth) {
        unsigned char* firstStart;
        unsigned char* firstEnd;
        unsigned char* secondStart;
        unsigned char* secondEnd;
        if (second->stx < first->stx) {
            imgdes* swap = first;
            first = second;
            second = swap;
        }
        firstStart = first->ibuff + first->sty * first->buffwidth;
        firstEnd = first->ibuff + first->endy * first->buffwidth;
        secondStart = second->ibuff + second->sty * first->buffwidth;
        secondEnd = second->ibuff + second->endy * first->buffwidth;
        if (second->endx >= first->stx && second->stx <= first->endx
            && secondEnd >= firstStart && secondStart <= firstEnd)
            return 1;
        return 0;
    }
    return overlap;
}

// repfiles98 0x4078b8: a Bresenham bit map over the longer of the two
// lengths. Enlarging, a set bit takes the next source pixel and a clear bit
// repeats the last one; reducing, a set bit keeps the source pixel and a
// clear bit skips it.
void __stdcall victorBuildScaleMap(VictorScaleMap* map, int length, int sourceLength)
{
    map->m_enlarge = 1;
    map->m_count = length;
    if (sourceLength > length) {
        map->m_enlarge = 0;
        map->m_count = sourceLength;
    }
    map->m_steps = (unsigned char*)(calloc(map->m_count, 1));
    if (map->m_steps) {
        int longer = sourceLength;
        int shorter = length;
        int threshold;
        int position;
        unsigned char* step;
        unsigned char mask;
        unsigned int i;
        if (longer < shorter) {
            longer = length;
            shorter = sourceLength;
        }
        threshold = shorter;
        position = longer;
        step = map->m_steps;
        mask = 0x40;
        *step = 0x80;
        for (i = 1; i < map->m_count; ++i) {
            threshold += shorter;
            if (position < threshold) {
                position += longer;
                *step |= mask;
            }
            if ((mask >>= 1) == 0) {
                mask = 0x80;
                ++step;
            }
        }
    }
}

// repfiles98 0x407950: monochrome rows, bit by bit.
static void __stdcall victorResampleMonochromeRows(unsigned char* source,
    unsigned char* destination, imgdes* sourceImage, imgdes* destinationImage,
    VictorScaleMap* columns, VictorScaleMap* rows, int width)
{
    unsigned char* columnSteps = columns->m_steps;
    unsigned int columnCount = columns->m_count;
    int enlargeColumns = columns->m_enlarge;
    unsigned char* rowSteps = rows->m_steps;
    unsigned int rowCount = rows->m_count;
    int enlargeRows = rows->m_enlarge;
    int rowBytes = (destinationImage->endx >> 3) - (destinationImage->stx >> 3) + 1;
    unsigned char rowMask = 0x80;
    int pixel = 0;
    while (rowCount--) {
        if (*rowSteps & rowMask) {
            unsigned char* to = destination;
            unsigned char* from = source;
            unsigned char* step = columnSteps;
            unsigned char stepMask = 0x80;
            unsigned char fromMask = (unsigned char)(0x80 >> (sourceImage->stx & 7));
            unsigned char toMask = (unsigned char)(0x80 >> (destinationImage->stx & 7));
            unsigned int count;
            victorClearBits(destination, destinationImage->stx, width);
            count = columnCount;
            if (enlargeColumns == 1) {
                while (count--) {
                    if (*step & stepMask) {
                        pixel = *from & fromMask;
                        if (pixel)
                            *to |= toMask;
                        if ((fromMask >>= 1) == 0) {
                            fromMask = 0x80;
                            ++from;
                        }
                    } else if (pixel) {
                        *to |= toMask;
                    }
                    if ((toMask >>= 1) == 0) {
                        toMask = 0x80;
                        ++to;
                    }
                    if ((stepMask >>= 1) == 0) {
                        stepMask = 0x80;
                        ++step;
                    }
                }
            } else {
                while (count--) {
                    if (*step & stepMask) {
                        if (*from & fromMask)
                            *to |= toMask;
                        if ((toMask >>= 1) == 0) {
                            toMask = 0x80;
                            ++to;
                        }
                    }
                    if ((fromMask >>= 1) == 0) {
                        fromMask = 0x80;
                        ++from;
                    }
                    if ((stepMask >>= 1) == 0) {
                        stepMask = 0x80;
                        ++step;
                    }
                }
            }
            destination -= destinationImage->buffwidth;
            source -= sourceImage->buffwidth;
        } else if (enlargeRows) {
            memcpy(destination, destination + destinationImage->buffwidth, rowBytes);
            destination -= destinationImage->buffwidth;
        } else {
            source -= sourceImage->buffwidth;
        }
        if ((rowMask >>= 1) == 0) {
            rowMask = 0x80;
            ++rowSteps;
        }
    }
}

// repfiles98 0x407b54: 24-bit rows, three bytes a pixel.
static void __stdcall victorResampleTrueColorRows(unsigned char* source,
    unsigned char* destination, imgdes* sourceImage, imgdes* destinationImage,
    VictorScaleMap* columns, VictorScaleMap* rows, int width)
{
    unsigned char* columnSteps = columns->m_steps;
    int columnCount = columns->m_count;
    int enlargeColumns = columns->m_enlarge;
    unsigned char* rowSteps = rows->m_steps;
    unsigned int rowCount = rows->m_count;
    int enlargeRows = rows->m_enlarge;
    unsigned char rowMask = 0x80;
    while (rowCount--) {
        if (*rowSteps & rowMask) {
            unsigned char* to = destination;
            unsigned char* from = source;
            unsigned char* step = columnSteps;
            unsigned char stepMask = 0x80;
            int count = columnCount;
            if (enlargeColumns) {
                while (--count >= 0) {
                    if (*step & stepMask) {
                        to[0] = from[0];
                        to[1] = from[1];
                        to[2] = from[2];
                        from += 3;
                    } else {
                        to[0] = from[-3];
                        to[1] = from[-2];
                        to[2] = from[-1];
                    }
                    to += 3;
                    if ((stepMask >>= 1) == 0) {
                        stepMask = 0x80;
                        ++step;
                    }
                }
            } else {
                while (--count >= 0) {
                    if (*step & stepMask) {
                        to[0] = from[0];
                        to[1] = from[1];
                        to[2] = from[2];
                        to += 3;
                    }
                    from += 3;
                    if ((stepMask >>= 1) == 0) {
                        stepMask = 0x80;
                        ++step;
                    }
                }
            }
            destination -= destinationImage->buffwidth;
            source -= sourceImage->buffwidth;
        } else if (enlargeRows) {
            memcpy(destination, destination + destinationImage->buffwidth, width * 3);
            destination -= destinationImage->buffwidth;
        } else {
            source -= sourceImage->buffwidth;
        }
        if ((rowMask >>= 1) == 0) {
            rowMask = 0x80;
            ++rowSteps;
        }
    }
}

// repfiles98 0x407c80: 8-bit rows, one byte a pixel.
static void __stdcall victorResampleIndexedRows(unsigned char* source,
    unsigned char* destination, imgdes* sourceImage, imgdes* destinationImage,
    VictorScaleMap* columns, VictorScaleMap* rows, int width)
{
    unsigned char* columnSteps = columns->m_steps;
    int columnCount = columns->m_count;
    int enlargeColumns = columns->m_enlarge;
    unsigned char* rowSteps = rows->m_steps;
    unsigned int rowCount = rows->m_count;
    int enlargeRows = rows->m_enlarge;
    unsigned char rowMask = 0x80;
    while (rowCount--) {
        if (*rowSteps & rowMask) {
            unsigned char* to = destination;
            unsigned char* from = source;
            unsigned char* step = columnSteps;
            unsigned char stepMask = 0x80;
            int count = columnCount;
            if (enlargeColumns) {
                while (--count >= 0) {
                    if (*step & stepMask)
                        *to++ = *from++;
                    else
                        *to++ = from[-1];
                    if ((stepMask >>= 1) == 0) {
                        stepMask = 0x80;
                        ++step;
                    }
                }
            } else {
                while (--count >= 0) {
                    if (*step & stepMask)
                        *to++ = *from;
                    ++from;
                    if ((stepMask >>= 1) == 0) {
                        stepMask = 0x80;
                        ++step;
                    }
                }
            }
            destination -= destinationImage->buffwidth;
            source -= sourceImage->buffwidth;
        } else if (enlargeRows) {
            memcpy(destination, destination + destinationImage->buffwidth, width);
            destination -= destinationImage->buffwidth;
        } else {
            source -= sourceImage->buffwidth;
        }
        if ((rowMask >>= 1) == 0) {
            rowMask = 0x80;
            ++rowSteps;
        }
    }
}
