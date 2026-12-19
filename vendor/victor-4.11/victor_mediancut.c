// Median-cut palette selection from a 15-bit color histogram.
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

static void victorAverageBoxes(const unsigned short* histogram,
                               const unsigned short* colors,
                               VictorColorBox* boxes, unsigned int count,
                               RGBQUAD* palette);
static void victorSortBox(VictorColorBox* box, unsigned short* colors);
static void victorHistogramImage(unsigned short* histogram, imgdes* image,
                                 unsigned int rows, unsigned int columns);
static void __cdecl victorHistogramRow(unsigned short* histogram,
                                       const unsigned char* pixels, int count);
static void __cdecl victorSortColors(unsigned short* colors, unsigned int count, int axis);

// Split the most populous box with more than one color, sorting by the
// widest channel and taking about half the pixels. Repeat until the
// palette fills or no box can split. Pad with the first color.
//
//     sorted colors      A    B    C    D    E
//     pixel counts       1    4    2    1    2
//     after split       [   5   ] [     5     ]
OD_ADDRESS(0x00742210, 0x44a)
int SelectPalette_(imgdes* srcimg, imgdes* desimg, int palcolors)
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
    RGBQUAD* entry;
    set_rows_cols_(srcimg, desimg, &rows, &columns);
    histogram = (unsigned short*)(calloc(victorHistogramColors, sizeof(unsigned short)));
    if (!histogram)
        return BAD_MEM;
    victorHistogramImage(histogram, srcimg, rows, columns);
    boxes = (VictorColorBox*)(calloc(palcolors + 2, sizeof(VictorColorBox)));
    if (!boxes) {
        status = BAD_MEM;
        goto freeHistogram;
    }
    used = 0;
    for (i = 0; i < victorHistogramColors; ++i)
        if (histogram[i])
            ++used;
    list = (unsigned short*)(calloc(used, sizeof(unsigned short)));
    if (!list) {
        status = BAD_MEM;
        goto freeBoxes;
    }
    total = 0;
    for (count = i = 0; i < victorHistogramColors; ++i) {
        if (histogram[i]) {
            list[count++] = (unsigned short)i;
            total += histogram[i];
        }
    }
    boxes[0].m_last = count - 1;
    boxes[0].m_pixels = total;
    boxCount = 1;
    while (boxCount < palcolors) {
        VictorColorBox* box;
        unsigned int span;
        const unsigned short* color;
        unsigned int split;
        VictorColorBox* added;
        for (largest = i = 0; i < boxCount; ++i) {
            if (boxes[i].m_first != boxes[i].m_last && boxes[i].m_pixels > largest) {
                largest = boxes[i].m_pixels;
                chosen = i;
            }
        }
        if (!largest)
            break;
        box = &boxes[chosen];
        span = box->m_last - box->m_first + 1;
        victorSortBox(box, list);
        color = list + box->m_first;
        for (sum = i = 0; i < span - 1; ++i) {
            if (sum >= box->m_pixels >> 1)
                break;
            sum += histogram[*color++];
        }
        split = box->m_first + i;
        added = &boxes[boxCount++];
        *added = *box;
        added->m_first = split;
        added->m_pixels -= sum;
        box->m_last = split - 1;
        box->m_pixels = sum;
    }
    victorAverageBoxes(histogram, list, boxes, boxCount, desimg->palette);
    free(list);
    entry = desimg->palette;
    for (i = 0; i < boxCount; ++i) {
        entry->rgbBlue <<= 3;
        entry->rgbGreen <<= 3;
        entry->rgbRed <<= 3;
        ++entry;
    }
    for (; boxCount < palcolors; ++boxCount)
        memcpy(entry++, desimg->palette, sizeof(RGBQUAD));
    desimg->colors = boxCount;
freeBoxes:
    free(boxes);
freeHistogram:
    free(histogram);
    return status;
}

// Each box's pixel-weighted mean colour, in 5-bit components.
//
// Evidence: repfiles98 0x4035e4.
static void victorAverageBoxes(const unsigned short* histogram,
                               const unsigned short* colors,
                               VictorColorBox* boxes, unsigned int count,
                               RGBQUAD* palette)
{
    unsigned int i;
    for (i = 0; i < count; ++i) {
        const unsigned short* color = colors + boxes->m_first;
        unsigned long pixels = boxes->m_pixels;
        unsigned int n = boxes->m_last - boxes->m_first + 1;
        unsigned long blue = 0, green = 0, red = 0;
        for (; n; --n) {
            unsigned short value = *color;
            unsigned int weight = histogram[value];
            red += (value >> 10) * weight;
            green += ((value & 0x3e0) >> 5) * weight;
            blue += (value & 0x1f) * weight;
            ++color;
        }
        palette->rgbRed = (unsigned char)(red / pixels);
        palette->rgbGreen = (unsigned char)(green / pixels);
        palette->rgbBlue = (unsigned char)(blue / pixels);
        ++palette;
        ++boxes;
    }
}

// Sorts a box's colours along its widest component (0 blue, 1 green, 2 red).
//
// Evidence: repfiles98 0x4036d0.
static void victorSortBox(VictorColorBox* box, unsigned short* colors)
{
    unsigned short* first = colors + box->m_first;
    unsigned int count = box->m_last - box->m_first + 1;
    int minBlue = 255, minGreen = 255, minRed = 255;
    int maxBlue = 0, maxGreen = 0, maxRed = 0;
    unsigned int n;
    int greenSpan;
    int redSpan;
    int blueSpan;
    int axis;
    for (n = 0; n < count; ++n) {
        unsigned short value = first[n];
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
    redSpan = maxRed - minRed;
    greenSpan = maxGreen - minGreen;
    blueSpan = maxBlue - minBlue;
    if (redSpan > blueSpan)
        axis = (greenSpan <= redSpan) + 1;
    else
        axis = greenSpan > blueSpan;
    victorSortColors(first, count, axis);
}

// Start at the top of the selected area in a bottom-up DIB.
static void victorHistogramImage(unsigned short* histogram, imgdes* image,
                                 unsigned int rows, unsigned int columns)
{
    const unsigned char* row = image->ibuff + image->stx * 3
        + image->buffwidth * (image->bmh->biHeight - image->sty - 1);
    while (rows--) {
        victorHistogramRow(histogram, row, columns);
        row -= image->buffwidth;
    }
}

// Count each color in a 5:5:5 histogram, saturating at 0xfffe.
//
//     index bits    14..10   9..5   4..0
//                   RRRRR    GGGGG  BBBBB
OD_ADDRESS(0x00742660, 0x47)
static void __cdecl victorHistogramRow(unsigned short* histogram,
                                       const unsigned char* pixels, int count)
{
    __asm {
        mov edi, histogram
        mov esi, pixels
        mov ecx, count
    nextPixel:
        dec ecx
        jl finished
        mov dx, [esi]
        mov bl, [esi+2]
        add esi, 3
        xchg bl, dh
        and edx, 0xf8f8
        and ebx, 0xf8
        shr edx, 1
        shr dl, 2
        shl ebx, 2
        or ebx, edx
        shl ebx, 1
        add ebx, edi
        cmp word ptr [ebx], 0xfffe
        je nextPixel
        inc word ptr [ebx]
        jmp nextPixel
    }
finished:
    ;
}

// Shell sort on the selected component, largest first. Start with a
// gap from the sequence 1, 4, 13, ... and work back down to one.
OD_ADDRESS(0x007426b0, 0xcf)
static void __cdecl victorSortColors(unsigned short* colors, unsigned int count, int axis)
{
    int shift;
    short key;
    unsigned short entry;
    unsigned int gap;
    __asm {
        mov eax, axis
        xor ecx, ecx
        cmp eax, 2
        jne notRed
        mov ecx, 10
        jmp haveShift
    notRed:
        cmp eax, 1
        jne haveShift
        mov ecx, 5
    haveShift:
        mov shift, ecx
        mov eax, count
        xor edx, edx
        mov esi, 9
        div esi
        mov ecx, 1
    growGap:
        cmp ecx, eax
        ja haveGap
        mov edx, ecx
        shl ecx, 1
        add ecx, edx
        inc ecx
        jmp growGap
    haveGap:
        mov gap, ecx
        mov ebx, colors
        mov ecx, shift
    nextGap:
        cmp gap, 0
        je finished
        mov eax, gap
        mov edi, eax
    nextItem:
        cmp edi, count
        jae shrinkGap
        mov esi, edi
        shl esi, 1
        xor eax, eax
        mov ax, [ebx+esi]
        mov entry, ax
        shr eax, cl
        and eax, 0x1f
        mov key, ax
        mov edx, edi
        sub edx, gap
    shiftBack:
        or edx, edx
        jl place
        mov esi, edx
        shl esi, 1
        xor eax, eax
        mov ax, [ebx+esi]
        push eax
        shr eax, cl
        and eax, 0x1f
        cmp key, ax
        pop eax
        jle place
        mov esi, edx
        add esi, gap
        shl esi, 1
        mov [ebx+esi], ax
        sub edx, gap
        jmp shiftBack
    place:
        mov esi, edx
        add esi, gap
        shl esi, 1
        mov ax, entry
        mov [ebx+esi], ax
        inc edi
        jmp nextItem
    shrinkGap:
        mov eax, gap
        xor edx, edx
        mov esi, 3
        div esi
        mov gap, eax
        jmp nextGap
    }
finished:
    ;
}
