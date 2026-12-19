// Ordered dithering and error diffusion to the VGA palette or a 6x6x6
// color cube. The palette tables live in victor_palette.c.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

typedef void (*VictorDitherRow)(unsigned char* destination,
                                const unsigned char* source, int count,
                                int y, const unsigned char* matrix);
typedef int (__stdcall* VictorSetPalette)(imgdes* image);

static void victorDitherCubeRow(unsigned char* destination,
                                const unsigned char* source, int count,
                                int y, const unsigned char* matrix);
static void victorDitherVgaRow(unsigned char* destination,
                               const unsigned char* source, int count,
                               int y, const unsigned char* matrix);
static void victorScatterRow(unsigned char* destination, unsigned char* errors,
                             int count, int y, int mode);

// Mode zero scales the 8x8 thresholds by five for the VGA palette.
//
// Retail bug: Both reduction routines scale the destination x by the
// input pixel size. For RGB input this advances three bytes per column
// in the one-byte output.
OD_ADDRESS(0x00740370, 0x239)
int _export WINAPI colordither(imgdes* srcimg, imgdes* desimg, int colorMode)
{
    unsigned char matrix[64];
    VictorDitherRow ditherRow;
    VictorSetPalette setPalette;
    unsigned int rows, columns, y;
    int scale;
    unsigned int i;
    int status;
    int bytesPerPixel;
    unsigned char* from;
    unsigned char* to;
    int rowBytes;
    unsigned char* indices;
    unsigned char* rgb;
    if (colorMode == COLORDITHER16) {
        scale = 5;
        ditherRow = victorDitherVgaRow;
        setPalette = defaultpalette;
    } else {
        scale = 1;
        ditherRow = victorDitherCubeRow;
        setPalette = rainbowpalette;
    }
    for (i = 0; i < 64; ++i)
        matrix[i] = (unsigned char)(g_victorOrderedDither[i] * scale);
    status = checkrange_(srcimg);
    if (status)
        return status;
    status = checkrange_(desimg);
    if (status)
        return status;
    if ((srcimg->bmh->biBitCount != victorIndexedColor
         && srcimg->bmh->biBitCount != victorTrueColor)
        || desimg->bmh->biBitCount != victorIndexedColor)
        return BAD_BPP;
    if (!desimg->palette)
        return BAD_RANGE;
    bytesPerPixel = srcimg->bmh->biBitCount >> 3;
    from = srcimg->ibuff + srcimg->stx * bytesPerPixel
        + srcimg->buffwidth * (srcimg->bmh->biHeight - srcimg->sty - 1);
    to = desimg->ibuff + desimg->stx * bytesPerPixel
        + desimg->buffwidth * (desimg->bmh->biHeight - desimg->sty - 1);
    set_rows_cols_(srcimg, desimg, &rows, &columns);
    rowBytes = bytesPerPixel * columns;
    indices = (unsigned char*)(calloc(columns * 4 + 4, 1));
    if (!indices)
        return BAD_MEM;
    rgb = indices + ((columns + 3) & ~3);
    for (y = 0; y < rows; ++y) {
        memcpy(rgb, from, rowBytes);
        from -= srcimg->buffwidth;
        if (bytesPerPixel == 1)
            ConvertPalToRGB_(rgb, columns, srcimg->palette);
        ditherRow(indices, rgb, columns, y, matrix);
        memcpy(to, indices, columns);
        to -= desimg->buffwidth;
    }
    free(indices);
    setPalette(desimg);
    desimg->imgtype &= ~IMGTYPE_GRAYSCALE;
    if (desimg->hBitmap)
        updatebitmapcolortable(desimg);
    return status;
}

// The remaining pixel count selects a threshold from right to left.
// Round each channel to one of six levels and index by B + 6*G + 36*R.
OD_ADDRESS(0x007405b0, 0x92)
static void victorDitherCubeRow(unsigned char* destination,
                                const unsigned char* source, int count,
                                int y, const unsigned char* matrix)
{
    __asm {
        push ebp
        cld
        mov esi, dword ptr source
        mov edi, dword ptr destination
        mov edx, dword ptr matrix
        mov eax, dword ptr y
        and eax, 7
        shl eax, 3
        add edx, eax
        xor eax, eax
        mov ebp, dword ptr count
    L021:
        dec ebp
        jl finished
        mov ebx, ebp
        and ebx, 7
        mov ch, byte ptr [ebx + edx]
        push edx
        lodsb
        mov ebx, offset g_victorDivide51
        mov cl, byte ptr [ebx + eax]
        mov ebx, offset g_victorModulo51
        cmp ch, byte ptr [ebx + eax]
        adc cl, 0
        lodsb
        mov ebx, offset g_victorDivide51
        mov dl, byte ptr [ebx + eax]
        mov ebx, offset g_victorModulo51
        cmp ch, byte ptr [ebx + eax]
        adc dl, 0
        shl dl, 1
        add cl, dl
        shl dl, 1
        add cl, dl
        lodsb
        mov ebx, offset g_victorDivide51
        mov dl, byte ptr [ebx + eax]
        mov ebx, offset g_victorModulo51
        cmp ch, byte ptr [ebx + eax]
        adc dl, 0
        shl dl, 2
        add cl, dl
        shl dl, 3
        add cl, dl
        mov ebx, offset g_victorColorCubeIndices
        movzx eax, cl
        mov al, byte ptr [ebx + eax]
        mov byte ptr [edi], al
        inc edi
        pop edx
        jmp L021
    }
finished:
    __asm pop ebp
}

// Ordered dither of a BGR row to the eight pure VGA colours.
//
// Evidence: repfiles98 0x401df8 (assembly).
OD_ADDRESS(0x00740650, 0x58)
static void victorDitherVgaRow(unsigned char* destination,
                               const unsigned char* source, int count,
                               int y, const unsigned char* matrix)
{
    __asm {
        push ebp
        mov esi, dword ptr source
        mov edi, dword ptr destination
        mov ecx, dword ptr count
        mov edx, dword ptr matrix
        mov eax, dword ptr y
        and eax, 7
        shl eax, 3
        add edx, eax
        mov ebp, offset g_victorRgbToVgaIndex
    L023:
        dec ecx
        jl finished
        mov ebx, ecx
        and ebx, 7
        mov ah, byte ptr [ebx + edx]
        xor al, al
        cmp byte ptr [esi], ah
        jbe L036
        or al, 1
    L036:
        cmp byte ptr [esi + 1], ah
        jbe L03d
        or al, 2
    L03d:
        cmp byte ptr [esi + 2], ah
        jbe L044
        or al, 4
    L044:
        movzx ebx, al
        mov al, byte ptr [ebx + ebp]
        mov byte ptr [edi], al
        inc edi
        add esi, 3
        jmp L023
    }
finished:
    __asm pop ebp
}

// Floyd-Steinberg error diffusion converts 8- or 24-bit pixels to an 8-bit
// image. The output follows one row behind the input.
//
// Evidence: repfiles98 0x401e54.
OD_ADDRESS(0x007406b0, 0x20d)
int _export WINAPI colorscatter(imgdes* srcimg, imgdes* desimg, int colorMode)
{
    unsigned int rows, columns, y;
    int status = checkrange_(srcimg);
    int bytesPerPixel;
    unsigned char* from;
    unsigned char* lastRow;
    unsigned char* base;
    unsigned char* to;
    int rowBytes;
    unsigned char* indices;
    unsigned char* errors;
    if (status)
        return status;
    status = checkrange_(desimg);
    if (status)
        return status;
    if ((srcimg->bmh->biBitCount != victorIndexedColor
         && srcimg->bmh->biBitCount != victorTrueColor)
        || desimg->bmh->biBitCount != victorIndexedColor)
        return BAD_BPP;
    bytesPerPixel = srcimg->bmh->biBitCount >> 3;
    base = srcimg->ibuff;
    from = base + srcimg->stx * bytesPerPixel;
    from += srcimg->buffwidth * (srcimg->bmh->biHeight - srcimg->sty - 1);
    lastRow = base + srcimg->buffwidth;
    to = desimg->ibuff + desimg->stx * bytesPerPixel;
    to += desimg->buffwidth * (desimg->bmh->biHeight - desimg->sty - 1);
    set_rows_cols_(srcimg, desimg, &rows, &columns);
    rowBytes = bytesPerPixel * columns;
    ++rows;
    indices = (unsigned char*)(malloc((columns * 3 + 8) * 2 + columns));
    if (!indices)
        return BAD_MEM;
    errors = indices + ((columns + 6) & ~3);
    for (y = 0; y < rows; ++y) {
        memcpy(errors, from, rowBytes);
        if (bytesPerPixel == 1)
            ConvertPalToRGB_(errors, columns, srcimg->palette);
        if (from >= lastRow)
            from -= srcimg->buffwidth;
        victorScatterRow(indices, errors - 3, columns, y, colorMode);
        if (y >= 1) {
            memcpy(to, indices, columns);
            to -= desimg->buffwidth;
        }
    }
    free(indices);
    if (colorMode == COLORSCATTER16)
        defaultpalette(desimg);
    else
        rainbowpalette(desimg);
    desimg->imgtype &= ~IMGTYPE_GRAYSCALE;
    if (desimg->hBitmap)
        updatebitmapcolortable(desimg);
    return status;
}

// Quantize the previous row and spread each channel's error. The first
// call just saves a row. Each subsequent call emits the saved row and
// keeps the new one with the accumulated error.
//
//     saved row       .     X    7/16
//     new row       3/16  5/16   1/16
OD_ADDRESS(0x007408c0, 0x19d)
static void victorScatterRow(unsigned char* destination, unsigned char* errors,
                             int count, int y, int mode)
{
    int components;
    int stride;
    components = count * 3;
    stride = components + 6;
    __asm {
        cld
        cmp word ptr y, 1
        jb L025
        jmp L042
    L025:
        mov esi, dword ptr errors
        mov edi, esi
        mov ecx, stride
        mov eax, ecx
        and eax, 3
        add edi, ecx
        shr ecx, 2
        rep movsd
        mov ecx, eax
        rep movsb
        jmp finished
    L042:
        mov edi, dword ptr errors
        add edi, stride
        add edi, 3
        mov cx, 0x100
    L04f:
        dec components
        jl L025
        cmp word ptr mode, 0
        je L0ab
        movzx eax, byte ptr [edi]
        mov ebx, offset g_victorDivide51
        mov dl, byte ptr [ebx + eax]
        mov ebx, offset g_victorModulo51
        mov al, byte ptr [ebx + eax]
        cbw
        mov si, ax
        cmp si, 0x19
        jb L07f
        sub si, 0x33
        inc dl
    L07f:
        mov al, dl
        mul ch
        add cl, al
        shl ch, 1
        mov al, ch
        shl ch, 1
        add ch, al
        cmp ch, 0x24
        jbe L0e0
        mov ebx, offset g_victorColorCubeIndices
        movzx eax, cl
        mov al, byte ptr [ebx + eax]
        mov ebx, dword ptr destination
        inc dword ptr destination
        mov byte ptr [ebx], al
        mov cx, 0x100
        jmp L0e0
    L0ab:
        xor dl, dl
        mov al, byte ptr [edi]
        cbw
        or al, al
        jns L0b9
        inc ax
        inc dl
    L0b9:
        mov si, ax
        mov al, dl
        mul ch
        add cl, al
        shl ch, 1
        cmp ch, 4
        jbe L0e0
        mov ebx, offset g_victorRgbToVgaIndex
        movzx eax, cl
        mov al, byte ptr [ebx + eax]
        mov ebx, dword ptr destination
        inc dword ptr destination
        mov byte ptr [ebx], al
        mov cx, 0x100
    L0e0:
        mov ebx, edi
        sub ebx, stride
        mov ax, si
        sar ax, 4
        movzx edx, byte ptr [ebx + 3]
        add ax, dx
        or ax, ax
        jl L100
        cmp ax, 0xff
        jg L105
        jmp L109
    L100:
        xor ax, ax
        jmp L109
    L105:
        mov ax, 0xff
    L109:
        mov byte ptr [ebx + 3], al
        mov ax, si
        shl ax, 1
        add ax, si
        sar ax, 4
        mov dl, byte ptr [ebx - 3]
        add ax, dx
        or ax, ax
        jl L12c
        cmp ax, 0xff
        jg L131
        jmp L135
    L12c:
        xor ax, ax
        jmp L135
    L131:
        mov ax, 0xff
    L135:
        mov byte ptr [ebx - 3], al
        mov ax, si
        shl ax, 2
        add ax, si
        sar ax, 4
        mov dl, byte ptr [ebx]
        add ax, dx
        or ax, ax
        jl L158
        cmp ax, 0xff
        jg L15d
        jmp L161
    L158:
        xor ax, ax
        jmp L161
    L15d:
        mov ax, 0xff
    L161:
        mov byte ptr [ebx], al
        mov ax, si
        shl ax, 3
        sub ax, si
        sar ax, 4
        mov dl, byte ptr [edi + 3]
        add ax, dx
        or ax, ax
        jl L184
        cmp ax, 0xff
        jg L189
        jmp L18d
    L184:
        xor ax, ax
        jmp L18d
    L189:
        mov ax, 0xff
    L18d:
        mov byte ptr [edi + 3], al
        inc edi
        jmp L04f
    }
finished:
    ;
}

// Copy the indices into the last third so the output can grow in place.
//
//     before   i0 i1 i2 | .. .. .. | .. .. ..
//     moved    i0 i1 i2 | .. .. .. | i0 i1 i2
//     result   B0 G0 R0 | B1 G1 R1 | B2 G2 R2
OD_ADDRESS(0x00740a60, 0x52)
void ConvertPalToRGB_(unsigned char* buff, unsigned int pels2conv, RGBQUAD* palette)
{
    __asm {
        cld
        mov esi, dword ptr buff
        mov edi, esi
        mov ecx, dword ptr pels2conv
        add edi, ecx
        add edi, ecx
        mov ebx, edi
        mov edx, esi
        push ecx
        mov eax, ecx
        and eax, 3
        shr ecx, 2
        rep movsd
        mov ecx, eax
        rep movsb
        pop ecx
        mov esi, ebx
        mov edi, edx
        mov edx, dword ptr palette
    L02e:
        dec ecx
        jl finished
        movzx ebx, byte ptr [esi]
        inc esi
        shl ebx, 2
        add ebx, edx
        mov al, byte ptr [ebx]
        mov byte ptr [edi], al
        inc edi
        mov al, byte ptr [ebx + 1]
        mov byte ptr [edi], al
        inc edi
        mov al, byte ptr [ebx + 2]
        mov byte ptr [edi], al
        inc edi
        jmp L02e
    }
finished:
    ;
}
