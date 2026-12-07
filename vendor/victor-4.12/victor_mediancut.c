// Reconstructed Victor optimized-palette module (Catenary Systems): a
// median cut over a 15-bit colour histogram. No retail body: only dropped
// code calls these functions, so /OPT:REF drops every function below
// (VC5's /O2 implies /Gy). The member is pulled by the palette-conversion
// member's dropped code (docs/vc6/victor-library.md, "Period copies of the
// library"). Each body is reconstructed from the 1997 Victor build
// `repfiles98.dll` (addresses below), where the module stands as one group
// (0x403360..0x403920). The histogram kernel is hand assembly there and is
// written as C with the same operations. Internal names are ours.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

enum { victorHistogramColors = 0x8000, victorHistogramLimit = 0xfffe };

// A box of the median cut: a run of the sorted colour list and the pixels
// it covers.
typedef struct VictorColorBox {
    unsigned long m_pixels;
    unsigned int m_first;
    unsigned int m_last;
} VictorColorBox;

static void __stdcall victorAverageBoxes(const unsigned short* histogram,
                                         const unsigned short* colors,
                                         VictorColorBox* boxes, unsigned int count,
                                         RGBQUAD* palette);
static void __stdcall victorSortBox(VictorColorBox* box, unsigned short* colors);
static void __stdcall victorHistogramImage(unsigned short* histogram, imgdes* image,
                                           unsigned int rows, unsigned int columns);
static void __stdcall victorHistogramRow(unsigned short* histogram,
                                         const unsigned char* pixels, int count);
static void __stdcall victorSortColors(unsigned short* colors, unsigned int count, int axis);

// repfiles98 0x403360: builds a palette of up to `colors` entries for the
// common area of both images; a short palette is padded with its first
// entry.
int __stdcall victorBuildOptimizedPalette(imgdes* source, imgdes* destination,
                                          unsigned int colors)
{
    int status = 0;
    unsigned int rows, columns;
    unsigned int boxCount, chosen, i;
    unsigned long largest, sum;
    unsigned short* histogram;
    VictorColorBox* boxes;
    unsigned int used;
    unsigned short* list;
    unsigned long total;
    unsigned int count;
    unsigned char* entry;
    victorMinimumDimensions(source, destination, &rows, &columns);
    histogram = (unsigned short*)(calloc(victorHistogramColors, sizeof(unsigned short)));
    if (!histogram)
        return -14;
    victorHistogramImage(histogram, source, rows, columns);
    boxes = (VictorColorBox*)(calloc(colors + 2, sizeof(VictorColorBox)));
    if (!boxes) {
        status = -14;
        goto freeHistogram;
    }
    used = 0;
    for (i = 0; i < victorHistogramColors; ++i)
        if (histogram[i])
            ++used;
    list = (unsigned short*)(calloc(used, sizeof(unsigned short)));
    if (!list) {
        status = -14;
        goto freeBoxes;
    }
    total = 0;
    count = 0;
    for (i = 0; i < victorHistogramColors; ++i) {
        if (histogram[i]) {
            list[count++] = (unsigned short)i;
            total += histogram[i];
        }
    }
    boxes[0].m_last = count - 1;
    boxes[0].m_pixels = total;
    boxCount = 1;
    if (colors > 1) {
        VictorColorBox* next = &boxes[1];
        do {
            VictorColorBox* box;
            unsigned int span;
            const unsigned short* color;
            unsigned int split;
            VictorColorBox* added;
            largest = 0;
            for (i = 0; i < boxCount; ++i) {
                if (boxes[i].m_first != boxes[i].m_last && largest < boxes[i].m_pixels) {
                    largest = boxes[i].m_pixels;
                    chosen = i;
                }
            }
            if (!largest)
                break;
            box = &boxes[chosen];
            span = box->m_last - box->m_first;
            victorSortBox(box, list);
            color = list + box->m_first;
            sum = 0;
            for (i = 0; i < span; ++i) {
                if (sum >= box->m_pixels >> 1)
                    break;
                sum += histogram[*color++];
            }
            split = box->m_first + i;
            added = next++;
            ++boxCount;
            *added = *box;
            added->m_first = split;
            added->m_pixels -= sum;
            box->m_last = split - 1;
            box->m_pixels = sum;
        } while (boxCount < colors);
    }
    victorAverageBoxes(histogram, list, boxes, boxCount, destination->palette);
    free(list);
    entry = (unsigned char*)destination->palette;
    for (i = boxCount; i; --i) {
        entry[0] = (unsigned char)((entry[0] >> 2) | (entry[0] << 3));
        entry[1] = (unsigned char)((entry[1] >> 2) | (entry[1] << 3));
        entry[2] = (unsigned char)((entry[2] >> 2) | (entry[2] << 3));
        entry += sizeof(RGBQUAD);
    }
    if (boxCount < colors) {
        RGBQUAD* pad = (RGBQUAD*)entry;
        for (i = colors - boxCount, boxCount = colors; i; --i)
            *pad++ = destination->palette[0];
    }
    destination->colors = boxCount;
freeBoxes:
    free(boxes);
freeHistogram:
    free(histogram);
    return status;
}

// repfiles98 0x4035e4: each box's pixel-weighted mean colour, in 5-bit
// components.
static void __stdcall victorAverageBoxes(const unsigned short* histogram,
                                         const unsigned short* colors,
                                         VictorColorBox* boxes, unsigned int count,
                                         RGBQUAD* palette)
{
    while (count--) {
        const unsigned short* color = colors + boxes->m_first;
        unsigned long pixels = boxes->m_pixels;
        unsigned int n = boxes->m_last - boxes->m_first + 1;
        unsigned long red = 0, green = 0, blue = 0;
        for (; n; --n) {
            unsigned short value = *color++;
            unsigned int weight = histogram[value];
            red += (value >> 10) * weight;
            green += ((value & 0x3e0) >> 5) * weight;
            blue += (value & 0x1f) * weight;
        }
        palette->rgbRed = (unsigned char)(red / pixels);
        palette->rgbGreen = (unsigned char)(green / pixels);
        palette->rgbBlue = (unsigned char)(blue / pixels);
        ++palette;
        ++boxes;
    }
}

// repfiles98 0x4036d0: sorts a box's colours along its widest component
// (0 blue, 1 green, 2 red).
static void __stdcall victorSortBox(VictorColorBox* box, unsigned short* colors)
{
    unsigned short* first = colors + box->m_first;
    unsigned int count = box->m_last - box->m_first + 1;
    int minBlue = 255, minGreen = 255, minRed = 255;
    int maxBlue = 0, maxGreen = 0, maxRed = 0;
    const unsigned short* color = first;
    unsigned int n;
    int greenSpan;
    int redSpan;
    int blueSpan;
    int axis;
    for (n = count; n; --n) {
        unsigned short value = *color++;
        int red = value >> 10;
        int green;
        int blue;
        if (red > maxRed)
            maxRed = red;
        if (red < minRed)
            minRed = red;
        green = (value & 0x3e0) >> 5;
        if (green > maxGreen)
            maxGreen = green;
        if (green < minGreen)
            minGreen = green;
        blue = value & 0x1f;
        if (blue > maxBlue)
            maxBlue = blue;
        if (blue < minBlue)
            minBlue = blue;
    }
    greenSpan = maxGreen - minGreen;
    redSpan = maxRed - minRed;
    blueSpan = maxBlue - minBlue;
    if (redSpan > blueSpan)
        axis = (greenSpan <= redSpan) + 1;
    else
        axis = greenSpan > blueSpan;
    victorSortColors(first, count, axis);
}

// repfiles98 0x4037ac: the histogram of an image area, bottom row first.
static void __stdcall victorHistogramImage(unsigned short* histogram, imgdes* image,
                                           unsigned int rows, unsigned int columns)
{
    const unsigned char* row = image->ibuff + image->stx * 3
        + image->buffwidth * (image->bmh->biHeight - image->sty - 1);
    while (rows--) {
        victorHistogramRow(histogram, row, columns);
        row -= image->buffwidth;
    }
}

// repfiles98 0x4037fc (assembly): counts each BGR pixel's 5-5-5 colour,
// saturating at 0xfffe.
static void __stdcall victorHistogramRow(unsigned short* histogram,
                                         const unsigned char* pixels, int count)
{
    while (--count >= 0) {
        unsigned int index = ((pixels[2] >> 3) << 10) | ((pixels[1] >> 3) << 5)
            | (pixels[0] >> 3);
        pixels += 3;
        if (histogram[index] != victorHistogramLimit)
            ++histogram[index];
    }
}

// repfiles98 0x403848: Shell sort (gaps 1, 4, 13, ...) on one 5-bit
// component, largest first.
static void __stdcall victorSortColors(unsigned short* colors, unsigned int count, int axis)
{
    int shift = 0;
    unsigned int gap;
    if (axis == 2)
        shift = 10;
    else if (axis == 1)
        shift = 5;
    gap = 1;
    while (gap <= count / 9)
        gap = gap * 3 + 1;
    for (; gap; gap /= 3) {
        unsigned int i;
        for (i = gap; i < count; ++i) {
            unsigned short value = colors[i];
            short key = (short)((value >> shift) & 0x1f);
            int j = i - gap;
            while (j >= 0 && key > (short)((colors[j] >> shift) & 0x1f)) {
                colors[j + gap] = colors[j];
                j -= gap;
            }
            colors[j + gap] = value;
        }
    }
}
