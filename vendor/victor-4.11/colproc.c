// Reconstructed Victor colour-matching module (Catenary Systems): lock 2
// of the library's cleanup table (docs/vc6/victor-library.md, "The cleanup
// table and the lock members"). Retail links only the lock cleanup: nothing
// in the images matches colours, so /OPT:REF drops every other function
// below (VC5's /O2 implies /Gy). The member has no .data or .rdata; its
// state is .bss (not claimed). The bodies are reconstructed from the 1997
// Victor build `repfiles98.dll` (addresses below), where the module stands
// as one group (0x402248..0x403018). The definitions follow the archive's
// member (/Od SoD 3.1 game 0x7344a0..0x735730), which VC5 emits in source
// order; the octree's pool and node helpers, the palette sort and the
// widest-axis scan are file statics that every caller expands, so the
// archive has no body of them. The row matcher, both palette searches and
// the key sort are hand assembly: framed functions that leave their
// assembly through a C label, which keeps VC5 from optimizing or expanding
// them (int3-padded, like the PCX kernels). Such an unoptimized frame takes
// its locals in the walk of the function's 16-bucket name table (C1's
// identifier hash, docs/vc6/data-layout.md, `check % 16`, ascending; within
// a bucket the later declaration first), the first walked nearest EBP; the
// kernels' local names are ours, chosen to give the archive's slots.
// Internal names are ours where VICDEFS.H gives none.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

typedef int (WINAPI *VictorFindColor)(int red, int green, int blue, void* context);

// A node of the colour octree: a leaf holds a palette colour and its
// index in m_color[3]. Unused children are -1.
typedef struct VictorColorNode VictorColorNode;
struct VictorColorNode {
    unsigned char m_color[4];
    int m_leaf;
    VictorColorNode* m_children[8];
    int m_depth;
};

// The palette sorted along its widest component, with the sorted position
// nearest to each component value.
typedef struct VictorSortedPalette {
    RGBQUAD* m_palette;
    int m_colors;
    int m_axis;
    unsigned short* m_order;
    unsigned short* m_lookup;
} VictorSortedPalette;

#define victorNoChild (VictorColorNode*)(-1)

// VICDEFS.H's HSV palette entry.
typedef struct tagHSVTRIPLE {
    unsigned char hue;
    unsigned char saturation;
    unsigned char value;
} HSVTRIPLE;

// The module's lock and its cleanup, entry 6 of g_victorModuleCleanups:
// the table pulls this member through it (docs/vc6/victor-library.md).
// Retail places the lock in this member's .bss, behind the uninitialized
// statics (an explicit zero, see VIC_CRITICAL_SECTION in victor.h).
DATA(0x006aad98) static VIC_CRITICAL_SECTION g_victorLock2 = { 0 };

// The module's state, shared by one match at a time under the lock: the
// octree's depth, the 32K-entry result cache with its 4 KB of valid bits,
// the leaves gathered by a search, and the node pool, filled downward.
static unsigned int g_victorColorTreeDepth;
static unsigned char* g_victorMatchCache;
static unsigned char* g_victorMatchValid;
static VictorColorNode** g_victorColorLeaves;
static VictorColorNode* g_victorColorNodes;
static VictorColorNode* g_victorColorNodeTop;

static void WINAPI victorMatchRow(unsigned char* destination, unsigned char* rows,
                                  int count, int y, RGBQUAD* palette, void* context,
                                  VictorFindColor find, int dither);
static int WINAPI victorFindSortedColor(int red, int green, int blue, void* context);
static int victorSortPalette(VictorSortedPalette* sorted);
static int WINAPI victorFindTreeColor(int red, int green, int blue, void* context);
VictorColorNode* WINAPI victorBuildColorTree(RGBQUAD* palette, int colors);
void __cdecl victorFreeColorTree(void);
static void victorAddTreeColors(RGBQUAD* palette, int count, VictorColorNode* root);
static VictorColorNode* victorCreateColorTree(unsigned int depth);
static VictorColorNode* victorNewColorNode(const unsigned char* color, int depth);
static int victorWidestAxis(const RGBQUAD* palette, int count);
static void __cdecl victorSortByKey(unsigned short* order, unsigned int count,
                            const unsigned short* keys);

// repfiles98 0x402248
OD_ADDRESS(0x007344a0, 0x14)
int _export WINAPI matchcolorimage(imgdes* srcimg, imgdes* desimg)
{
    return matchcolorimageex(srcimg, desimg, 1);
}

// repfiles98 0x40225c: maps each pixel of an 8- or 24-bit image to the
// nearest colour of the destination's palette, through an octree (modes 0
// and 1) or the palette sorted along its widest component (modes 2 and 3),
// with error diffusion in modes 1 and 3. The output runs one row behind
// the input. Its tests are written as the DOS sources write them (explicit
// comparisons, the mode flags as if/else): with that front-end mass VC5
// expands the tree builder with the pool and the root node and keeps the
// insertion a call, the archive's split (bare truth tests leave a smaller
// budget, which expands the insertion and calls the node helper instead).
OD_ADDRESS(0x007344c0, 0x5c0)
int _export WINAPI matchcolorimageex(imgdes* srcimg, imgdes* desimg, int mode)
{
    unsigned int rows, columns, y;
    void* context;
    VictorFindColor find;
    VictorSortedPalette sorted;
    int status = checkrange_(srcimg);
    int useTree;
    int dither;
    int bytesPerPixel;
    unsigned char* from;
    unsigned char* lastRow;
    unsigned char* to;
    int rowBytes;
    unsigned char* buffer;
    if (status != 0)
        return status;
    status = checkrange_(desimg);
    if (status != 0)
        return status;
    if (srcimg->bmh->biBitCount == victorMonochrome
        || desimg->bmh->biBitCount != victorIndexedColor)
        return victorUnsupportedBitDepth;
    if (srcimg->bmh->biBitCount == victorIndexedColor
        && (srcimg->palette == 0 || srcimg->colors == 0))
        return -1;
    if (desimg->palette == 0 || desimg->colors == 0)
        return -1;
    if (mode < 0 || mode > 3)
        return -5;
    if (mode == 2 || mode == 3)
        useTree = 0;
    else
        useTree = 1;
    if (mode == 3 || mode == 1)
        dither = 1;
    else
        dither = 0;
    bytesPerPixel = srcimg->bmh->biBitCount >> 3;
    from = srcimg->ibuff + srcimg->stx * bytesPerPixel
        + srcimg->buffwidth * (srcimg->bmh->biHeight - srcimg->sty - 1);
    lastRow = srcimg->ibuff + srcimg->buffwidth;
    to = desimg->ibuff + desimg->stx
        + desimg->buffwidth * (desimg->bmh->biHeight - desimg->sty - 1);
    set_rows_cols_(srcimg, desimg, &rows, &columns);
    rowBytes = bytesPerPixel * columns;
    buffer = (unsigned char*)(calloc((columns * 3 + 6) * 2, 1));
    ENTER_CRITICAL_SECTION(g_victorLock2);
    g_victorMatchCache = (unsigned char*)(calloc(0x9000, 1));
    if (buffer != 0 && g_victorMatchCache != 0) {
        unsigned char* row;
        g_victorMatchValid = g_victorMatchCache + 0x8000;
        row = buffer + 3;
        if (useTree == 1) {
            context = victorBuildColorTree(desimg->palette, desimg->colors);
            if (context == 0)
                status = -14;
            find = victorFindTreeColor;
        } else {
            sorted.m_palette = desimg->palette;
            sorted.m_colors = desimg->colors;
            status = victorSortPalette(&sorted);
            context = &sorted;
            find = victorFindSortedColor;
        }
        if (status == 0) {
            ++rows;
            for (y = 0; y < rows; ++y) {
                memcpy(row, from, rowBytes);
                if (bytesPerPixel == 1)
                    ConvertPalToRGB_(row, columns, srcimg->palette);
                if (lastRow <= from)
                    from -= srcimg->buffwidth;
                victorMatchRow(to, buffer, columns, y, desimg->palette, context, find,
                               dither);
                if (y >= 1)
                    to -= desimg->buffwidth;
            }
        }
        if (useTree == 1)
            victorFreeColorTree();
        else if (sorted.m_order != 0)
            free(sorted.m_order);
    } else {
        status = -14;
    }
    if (g_victorMatchCache != 0)
        free(g_victorMatchCache);
    LEAVE_CRITICAL_SECTION(g_victorLock2);
    if (buffer != 0)
        free(buffer);
    if (desimg->hBitmap != 0)
        updatebitmapcolortable(desimg);
    return status;
}

VA(0x00604660, 0x1f)  // g_victorModuleCleanups[6]; external Victor library
VA_AT(h3maped, 0x004fcea0, 0x1f)
VA_AT(h3ccmped, 0x00463c00, 0x1f)
OD_ADDRESS(0x00734a80, 0x1f)
void __cdecl victorDestroyLock2(void)
{
    if (g_victorLock2.initialized) {
        DeleteCriticalSection(&g_victorLock2.cs);
        g_victorLock2.initialized = 0;
    }
}

// repfiles98 0x402600 (assembly): matches the previous row (kept behind the
// new one) through the cache, diffusing 7/16, 3/16, 5/16 and 1/16 of each
// error when dithering, then keeps the new row for the next call.
OD_ADDRESS(0x00734aa0, 0x309)
static void WINAPI victorMatchRow(unsigned char* destination, unsigned char* rows,
                                  int count, int y, RGBQUAD* palette, void* context,
                                  VictorFindColor find, int dither)
{
    int rowlen;
    unsigned char* buffer;
    int red, grn, blu;
    int rerr, gerr, berr;
    unsigned int cindex;
    unsigned char cbit;
    __asm {
        cld
        mov eax, count
        mov edx, eax
        shl eax, 1
        add eax, edx
        add eax, 6
        mov rowlen, eax
        mov esi, rows
        mov buffer, esi
        cmp y, 0
        jle keepRow
        add esi, eax
        add esi, 3
        mov rows, esi
    nextPixel:
        dec count
        jl keepRow
        mov esi, rows
        mov dx, word ptr [esi]
        mov bl, byte ptr [esi + 2]
        xor eax, eax
        mov al, dl
        mov blu, eax
        mov al, dh
        mov grn, eax
        mov al, bl
        mov red, eax
        xchg bl, dh
        and edx, 0xf8f8
        and ebx, 0xf8
        shr edx, 1
        shr dl, 2
        shl ebx, 2
        or ebx, edx
        mov cindex, ebx
        mov cl, bl
        and cl, 7
        mov dl, 0x80
        shr dl, cl
        mov cbit, dl
        mov edi, g_victorMatchCache
        mov eax, ebx
        shr ebx, 3
        test byte ptr [edi + ebx + 0x8000], dl
        je search
        mov al, byte ptr [edi + eax]
        jmp storeIndex
    search:
        push edi
        push context
        push blu
        push grn
        push red
        call find
        pop edi
        mov ebx, cindex
        mov byte ptr [edi + ebx], al
        mov cl, cbit
        shr ebx, 3
        or byte ptr [edi + ebx + 0x8000], cl
    storeIndex:
        mov ebx, destination
        inc destination
        mov byte ptr [ebx], al
        mov esi, rows
        add rows, 3
        cmp dither, 0
        jne diffuse
        jmp nextPixel
    diffuse:
        xor ebx, ebx
        mov bl, al
        shl ebx, 2
        mov edi, palette
        add ebx, edi
        mov eax, blu
        xor edx, edx
        mov dl, byte ptr [ebx]
        sub eax, edx
        mov berr, eax
        mov eax, grn
        mov dl, byte ptr [ebx + 1]
        sub eax, edx
        mov gerr, eax
        mov eax, red
        mov dl, byte ptr [ebx + 2]
        sub eax, edx
        mov rerr, eax
        mov ebx, esi
        add ebx, 3
        mov cl, 4
        xor edx, edx
        mov eax, berr
        mov edi, eax
        shl eax, 3
        sub eax, edi
        sar eax, cl
        mov dl, byte ptr [ebx]
        add eax, edx
        or eax, eax
        jl zero1
        cmp eax, 0xff
        jg full1
        jmp store1
    zero1:
        xor eax, eax
        jmp store1
    full1:
        mov eax, 0xff
    store1:
        mov byte ptr [ebx], al
        inc ebx
        mov eax, gerr
        mov edi, eax
        shl eax, 3
        sub eax, edi
        sar eax, cl
        mov dl, byte ptr [ebx]
        add eax, edx
        or eax, eax
        jl zero2
        cmp eax, 0xff
        jg full2
        jmp store2
    zero2:
        xor eax, eax
        jmp store2
    full2:
        mov eax, 0xff
    store2:
        mov byte ptr [ebx], al
        inc ebx
        mov eax, rerr
        mov edi, eax
        shl eax, 3
        sub eax, edi
        sar eax, cl
        mov dl, byte ptr [ebx]
        add eax, edx
        or eax, eax
        jl zero3
        cmp eax, 0xff
        jg full3
        jmp store3
    zero3:
        xor eax, eax
        jmp store3
    full3:
        mov eax, 0xff
    store3:
        mov byte ptr [ebx], al
        mov ebx, esi
        sub ebx, rowlen
        sub ebx, 3
        mov eax, berr
        mov edi, eax
        shl eax, 1
        add eax, edi
        sar eax, cl
        mov dl, byte ptr [ebx]
        add eax, edx
        or eax, eax
        jl zero4
        cmp eax, 0xff
        jg full4
        jmp store4
    zero4:
        xor eax, eax
        jmp store4
    full4:
        mov eax, 0xff
    store4:
        mov byte ptr [ebx], al
        inc ebx
        mov eax, gerr
        mov edi, eax
        shl eax, 1
        add eax, edi
        sar eax, cl
        mov dl, byte ptr [ebx]
        add eax, edx
        or eax, eax
        jl zero5
        cmp eax, 0xff
        jg full5
        jmp store5
    zero5:
        xor eax, eax
        jmp store5
    full5:
        mov eax, 0xff
    store5:
        mov byte ptr [ebx], al
        inc ebx
        mov eax, rerr
        mov edi, eax
        shl eax, 1
        add eax, edi
        sar eax, cl
        mov dl, byte ptr [ebx]
        add eax, edx
        or eax, eax
        jl zero6
        cmp eax, 0xff
        jg full6
        jmp store6
    zero6:
        xor eax, eax
        jmp store6
    full6:
        mov eax, 0xff
    store6:
        mov byte ptr [ebx], al
        inc ebx
        mov eax, berr
        mov edi, eax
        shl eax, 2
        add eax, edi
        sar eax, cl
        mov dl, byte ptr [ebx]
        add eax, edx
        or eax, eax
        jl zero7
        cmp eax, 0xff
        jg full7
        jmp store7
    zero7:
        xor eax, eax
        jmp store7
    full7:
        mov eax, 0xff
    store7:
        mov byte ptr [ebx], al
        inc ebx
        mov eax, gerr
        mov edi, eax
        shl eax, 2
        add eax, edi
        sar eax, cl
        mov dl, byte ptr [ebx]
        add eax, edx
        or eax, eax
        jl zero8
        cmp eax, 0xff
        jg full8
        jmp store8
    zero8:
        xor eax, eax
        jmp store8
    full8:
        mov eax, 0xff
    store8:
        mov byte ptr [ebx], al
        inc ebx
        mov eax, rerr
        mov edi, eax
        shl eax, 2
        add eax, edi
        sar eax, cl
        mov dl, byte ptr [ebx]
        add eax, edx
        or eax, eax
        jl zero9
        cmp eax, 0xff
        jg full9
        jmp store9
    zero9:
        xor eax, eax
        jmp store9
    full9:
        mov eax, 0xff
    store9:
        mov byte ptr [ebx], al
        inc ebx
        mov eax, berr
        sar eax, cl
        mov dl, byte ptr [ebx]
        add eax, edx
        or eax, eax
        jl zero10
        cmp eax, 0xff
        jg full10
        jmp store10
    zero10:
        xor eax, eax
        jmp store10
    full10:
        mov eax, 0xff
    store10:
        mov byte ptr [ebx], al
        inc ebx
        mov eax, gerr
        sar eax, cl
        mov dl, byte ptr [ebx]
        add eax, edx
        or eax, eax
        jl zero11
        cmp eax, 0xff
        jg full11
        jmp store11
    zero11:
        xor eax, eax
        jmp store11
    full11:
        mov eax, 0xff
    store11:
        mov byte ptr [ebx], al
        inc ebx
        mov eax, rerr
        sar eax, cl
        mov dl, byte ptr [ebx]
        add eax, edx
        or eax, eax
        jl zero12
        cmp eax, 0xff
        jg full12
        jmp store12
    zero12:
        xor eax, eax
        jmp store12
    full12:
        mov eax, 0xff
    store12:
        mov byte ptr [ebx], al
        jmp nextPixel
    }
keepRow:
    __asm {
        mov esi, buffer
        mov edi, esi
        mov ecx, rowlen
        add edi, ecx
        mov eax, ecx
        and eax, 3
        shr ecx, 2
        rep movsd
        mov ecx, eax
        rep movsb
    }
}

// repfiles98 0x402cc8: an octree of depth 5 over the palette. Not static
// (the archive keeps a body although matchcolorimageex expands it; there
// the insertion stays a call once the pool and root have taken the nested
// budget).
OD_ADDRESS(0x00734db0, 0x206)
VictorColorNode* WINAPI victorBuildColorTree(RGBQUAD* palette, int colors)
{
    VictorColorNode* root;
    g_victorColorLeaves = (VictorColorNode**)(malloc(0x400));
    root = victorCreateColorTree(5);
    if (g_victorColorLeaves && root)
        victorAddTreeColors(palette, colors, root);
    else
        root = 0;
    return root;
}

// repfiles98 0x4025d8; not static either (a body without callers).
OD_ADDRESS(0x00734fc0, 0x25)
void __cdecl victorFreeColorTree(void)
{
    if (g_victorColorLeaves)
        free(g_victorColorLeaves);
    if (g_victorColorNodes)
        free(g_victorColorNodes);
}

// repfiles98 0x402d30: inserts each palette colour, creating nodes down to
// a leaf, which records the colour's index.
OD_ADDRESS(0x00734ff0, 0x121)
static void victorAddTreeColors(RGBQUAD* palette, int count, VictorColorNode* root)
{
    int index;
    const unsigned char* color = (const unsigned char*)palette;
    for (index = 0; index < count; ++index) {
        int mask = 0x80;
        int level = 0;
        int slot;
        VictorColorNode* parent;
        VictorColorNode* node = root;
        for (;;) {
            while (node != victorNoChild) {
                ++level;
                if (node->m_leaf == 1)
                    goto leaf;
                slot = (((color[2] & mask) == mask) * 2 + ((color[1] & mask) == mask)) * 2
                    + ((color[0] & mask) == mask);
                mask >>= 1;
                parent = node;
                node = node->m_children[slot];
            }
            node = victorNewColorNode(color, level);
            parent->m_children[slot] = node;
        }
    leaf:
        node->m_color[3] = (unsigned char)index;
        color += sizeof(RGBQUAD);
    }
}

// repfiles98 0x402df0: allocates the node pool for a tree of the given
// depth and creates its root.
static VictorColorNode* victorCreateColorTree(unsigned int depth)
{
    unsigned char color[4];
    VictorColorNode* root = 0;
    unsigned int size;
    g_victorColorTreeDepth = depth;
    size = ((depth << 8) + depth - 0x2ba) * sizeof(VictorColorNode);
    g_victorColorNodes = (VictorColorNode*)(malloc(size));
    if (g_victorColorNodes) {
        g_victorColorNodeTop = (VictorColorNode*)((unsigned char*)g_victorColorNodes + size) - 1;
        root = victorNewColorNode(color, 0);
    }
    return root;
}

// repfiles98 0x402e48: takes the next node from the pool; a node at the
// last level is a leaf with the colour.
static VictorColorNode* victorNewColorNode(const unsigned char* color, int depth)
{
    VictorColorNode* node = 0;
    if (g_victorColorNodeTop >= g_victorColorNodes) {
        node = g_victorColorNodeTop--;
        memset(node, 0, 8);
        memset(node->m_children, -1, sizeof(VictorColorNode) - 8);
        node->m_depth = depth;
        node->m_leaf = 0;
        if ((int)g_victorColorTreeDepth - 1 <= depth) {
            node->m_leaf = 1;
            node->m_color[2] = color[2];
            node->m_color[1] = color[1];
            node->m_color[0] = color[0];
        }
    }
    return node;
}

// repfiles98 0x402b8c (assembly): descends the octree as far as the colour
// leads, then takes the nearest leaf under the last branch (or the leaf's
// parent).
OD_ADDRESS(0x00735120, 0x134)
static int WINAPI victorFindTreeColor(int red, int green, int blue, void* context)
{
    VictorColorNode* stk[28];
    int nleaves;
    VictorColorNode* best;
    VictorColorNode* parent;
    int palno;
    __asm {
        mov esi, context
        mov parent, esi
        mov bl, 0x80
        xor ecx, ecx
        mov dl, byte ptr green
        mov dh, byte ptr red
        mov ch, byte ptr blue
    descend:
        cmp cl, byte ptr g_victorColorTreeDepth
        jae tooDeep
        inc cl
        xor edi, edi
        mov ah, dh
        and ah, bl
        neg ah
        rcl edi, 1
        mov ah, dl
        and ah, bl
        neg ah
        rcl edi, 1
        mov ah, ch
        and ah, bl
        neg ah
        rcl edi, 1
        shl edi, 2
        shr bl, 1
        mov edi, dword ptr [esi + edi + 8]
        cmp edi, -1
        je branch
        mov parent, esi
        mov esi, edi
        jmp descend
    tooDeep:
        mov eax, 0xfffffffb
        jmp done
    branch:
        mov nleaves, 0
        cmp dword ptr [esi + 4], 1
        jne gather
        mov esi, parent
    gather:
        xor edx, edx
        lea edi, stk
        mov ebx, edx
        shl ebx, 2
        mov dword ptr [edi + ebx], esi
        inc edx
    popNode:
        or edx, edx
        jle nearest
        dec edx
        mov ebx, edx
        shl ebx, 2
        mov esi, dword ptr [edi + ebx]
        cmp dword ptr [esi + 4], 1
        je addLeaf
        xor ebx, ebx
    nextChild:
        cmp ebx, 0x20
        jge popNode
        mov eax, dword ptr [esi + ebx + 8]
        cmp eax, -1
        je skipChild
        mov ecx, edx
        shl ecx, 2
        mov dword ptr [edi + ecx], eax
        cmp edx, 0x1b
        jae skipChild
        inc edx
    skipChild:
        add ebx, 4
        jmp nextChild
    addLeaf:
        mov ebx, g_victorColorLeaves
        mov eax, nleaves
        shl eax, 2
        mov dword ptr [ebx + eax], esi
        inc nleaves
        jmp popNode
    nearest:
        mov esi, 0x30000
        mov ebx, g_victorColorLeaves
        cmp nleaves, 1
        jg nextLeaf
        mov edi, dword ptr [ebx]
        mov best, edi
        jmp chosen
    nextLeaf:
        dec nleaves
        jl chosen
        mov edi, dword ptr [ebx]
        add ebx, 4
        xor eax, eax
        mov al, byte ptr [edi + 2]
        sub eax, red
        imul eax
        mov ecx, eax
        xor eax, eax
        mov al, byte ptr [edi + 1]
        sub eax, green
        imul eax
        add ecx, eax
        xor eax, eax
        mov al, byte ptr [edi]
        sub eax, blue
        imul eax
        add eax, ecx
        cmp eax, esi
        jae nextLeaf
        mov esi, eax
        mov best, edi
        jmp nextLeaf
    chosen:
        mov edi, best
        xor eax, eax
        mov al, byte ptr [edi + 3]
    }
done:
    __asm mov palno, eax
    return palno;
}

// repfiles98 0x402920 (assembly): searches outward from the sorted position
// nearest the colour's key component until the key distance alone exceeds
// the best full distance.
OD_ADDRESS(0x00735260, 0x12a)
static int WINAPI victorFindSortedColor(int red, int green, int blue, void* context)
{
    int axis;
    int first;
    int ncolors;
    int palno;
    int bestndx;
    int step;
    int error;
    int target;
    __asm {
        mov edi, context
        mov eax, dword ptr [edi + 4]
        mov ncolors, eax
        mov eax, dword ptr [edi + 8]
        mov axis, eax
        mov step, 0xffffffff
        mov ebx, red
        cmp al, 0
        jne L02b
        mov ebx, blue
        jmp L032
    L02b:
        cmp al, 1
        jne L032
        mov ebx, green
    L032:
        mov target, ebx
        mov esi, dword ptr [edi + 0x10]
        shl ebx, 1
        xor edx, edx
        mov dx, word ptr [esi + ebx]
        mov bestndx, edx
        mov first, edx
        mov esi, dword ptr [edi]
        mov edi, dword ptr [edi + 0xc]
        push edx
        shl edx, 1
        xor ebx, ebx
        mov bx, word ptr [edi + edx]
        shl ebx, 2
        add ebx, esi
        xor eax, eax
        mov al, byte ptr [ebx + 2]
        sub eax, red
        imul eax
        mov ecx, eax
        xor eax, eax
        mov al, byte ptr [ebx + 1]
        sub eax, green
        imul eax
        add ecx, eax
        xor eax, eax
        mov al, byte ptr [ebx]
        sub eax, blue
        imul eax
        add eax, ecx
        mov error, eax
        pop edx
    L080:
        cmp error, 0
        je L110
        add edx, step
        or edx, edx
        jge L09c
        mov step, 1
        mov edx, first
        inc edx
    L09c:
        cmp edx, ncolors
        jge L110
        mov eax, edx
        shl eax, 1
        xor ebx, ebx
        mov bx, word ptr [edi + eax]
        shl ebx, 2
        add ebx, esi
        mov ecx, ebx
        add ecx, axis
        xor eax, eax
        mov al, byte ptr [ecx]
        sub eax, target
        push edx
        imul eax
        pop edx
        cmp eax, error
        jl L0d7
        cmp step, 0
        jg L110
        mov step, 1
        mov edx, first
        jmp L080
    L0d7:
        push edx
        xor eax, eax
        mov al, byte ptr [ebx + 2]
        sub eax, red
        imul eax
        mov ecx, eax
        xor eax, eax
        mov al, byte ptr [ebx + 1]
        sub eax, green
        imul eax
        add ecx, eax
        xor eax, eax
        mov al, byte ptr [ebx]
        sub eax, blue
        imul eax
        add eax, ecx
        pop edx
        cmp eax, error
        jge L080
        mov error, eax
        mov bestndx, edx
        jmp L080
    }
L110:
    __asm {
        mov ebx, bestndx
        shl ebx, 1
        xor eax, eax
        mov ax, word ptr [edi + ebx]
        mov palno, eax
    }
    return palno;
}

// repfiles98 0x402a4c: sorts the palette along its widest component and
// fills the 256-entry lookup with the sorted position nearest each value.
static int victorSortPalette(VictorSortedPalette* sorted)
{
    unsigned short* keys;
    const unsigned char* component;
    int i;
    int current;
    int next;
    int filled;
    sorted->m_order = (unsigned short*)(calloc(0x300, sizeof(unsigned short)));
    if (!sorted->m_order)
        return -14;
    sorted->m_lookup = sorted->m_order + 0x100;
    keys = sorted->m_order + 0x200;
    sorted->m_axis = victorWidestAxis(sorted->m_palette, sorted->m_colors);
    component = (const unsigned char*)sorted->m_palette
        + sorted->m_axis;
    for (i = 0; i < sorted->m_colors; ++i) {
        sorted->m_order[i] = (unsigned short)i;
        keys[i] = *component;
        component += sizeof(RGBQUAD);
    }
    victorSortByKey(sorted->m_order, sorted->m_colors, keys);
    i = sorted->m_colors - 1;
    current = keys[sorted->m_order[i]];
    next = current;
    filled = 0;
    while (i > 0) {
        int half;
        int n;
        while (i > 0) {
            --i;
            next = keys[sorted->m_order[i]];
            if (current != next)
                break;
        }
        half = (next - current) / 2;
        if (filled <= half + current) {
            for (n = current - filled + half + 1; n; --n)
                sorted->m_lookup[filled++] = (unsigned short)(i + 1);
        }
        if (next >= filled) {
            for (n = next - filled + 1; n; --n)
                sorted->m_lookup[filled++] = (unsigned short)i;
        }
        current = next;
        if (filled >= 0x100)
            break;
    }
    return 0;
}

// repfiles98 0x402eb4: the palette's widest component (0 blue, 1 green,
// 2 red).
static int victorWidestAxis(const RGBQUAD* palette, int count)
{
    int minBlue = 255, minGreen = 255, minRed = 255;
    int maxBlue = 0, maxGreen = 0, maxRed = 0;
    const unsigned char* entry = (const unsigned char*)palette;
    int greenSpan;
    int redSpan;
    int blueSpan;
    while (count-- > 0) {
        if (entry[2] > maxRed)
            maxRed = entry[2];
        if (entry[2] < minRed)
            minRed = entry[2];
        if (entry[1] > maxGreen)
            maxGreen = entry[1];
        if (entry[1] < minGreen)
            minGreen = entry[1];
        if (entry[0] > maxBlue)
            maxBlue = entry[0];
        if (entry[0] < minBlue)
            minBlue = entry[0];
        entry += sizeof(RGBQUAD);
    }
    greenSpan = maxGreen - minGreen;
    redSpan = maxRed - minRed;
    blueSpan = maxBlue - minBlue;
    if (blueSpan < redSpan)
        return (greenSpan <= redSpan) + 1;
    return blueSpan < greenSpan;
}

// Shell sort of palette indices by their keys, largest first.
OD_ADDRESS(0x00735390, 0xb7)
static void __cdecl victorSortByKey(unsigned short* order, unsigned int count,
                                    const unsigned short* keys)
{
    unsigned int gap;
    short key;
    unsigned short entry;
    __asm {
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
        mov ebx, order
        mov ecx, keys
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
        mov esi, eax
        shl esi, 1
        mov ax, [ecx+esi]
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
        mov esi, eax
        shl esi, 1
        mov ax, [ecx+esi]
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

// VICDEFS.H (4.11) declares both exports with HSVTRIPLE palettes; the
// archive keeps them behind the key sort (/Od game 0x735450, 0x735610), and
// the DOS COLPROC.C gives their operations. This build rounds each
// quotient (the hue rescale, the minimum and the interpolations).
OD_ADDRESS(0x00735450, 0x1b2)
void _export WINAPI hsv2rgb(HSVTRIPLE* hsvpal, RGBQUAD* rgbpal, int colors)
{
    int j, red, grn, blu, shue, sat, intens, min;
    for (j = 0; j < colors; j++) {
        shue = hsvpal[j].hue;
        sat = hsvpal[j].saturation;
        intens = hsvpal[j].value;
        shue = (360 * shue + 128) >> 8;
        if (sat == 0) {
            red = grn = blu = intens;
        } else {
            min = ((255 - sat) * intens + 127) / 255;
            if (shue <= 120) {
                blu = min;
                if (shue <= 60) {
                    red = intens;
                    grn = min + (shue * (intens - min) + (120 - shue) / 2) / (120 - shue);
                } else {
                    grn = intens;
                    red = min + ((120 - shue) * (intens - min) + shue / 2) / shue;
                }
            } else if (shue <= 240) {
                red = min;
                if (shue <= 180) {
                    grn = intens;
                    blu = min + ((shue - 120) * (intens - min) + (240 - shue) / 2) / (240 - shue);
                } else {
                    blu = intens;
                    grn = min + ((240 - shue) * (intens - min) + (shue - 120) / 2) / (shue - 120);
                }
            } else {
                grn = min;
                if (shue <= 300) {
                    blu = intens;
                    red = min + ((shue - 240) * (intens - min) + (360 - shue) / 2) / (360 - shue);
                } else {
                    red = intens;
                    blu = min + ((360 - shue) * (intens - min) + (shue - 240) / 2) / (shue - 240);
                }
            }
        }
        rgbpal[j].rgbRed = (unsigned char)red;
        rgbpal[j].rgbGreen = (unsigned char)grn;
        rgbpal[j].rgbBlue = (unsigned char)blu;
    }
}

// DOS COLPROC.C: the hue of a colour from its two larger components.
static int calchue(int angle, int col1, int col2, int min)
{
    return ((angle << 8) + 120 * 256 * (col1 - min) / (col1 + col2 - (min << 1)) + 180) / 360;
}

// DOS COLPROC.C: the largest and smallest of three values.
static void maxmin(int* max, int* min, int val1, int val2, int val3)
{
    if (val1 >= val2) {
        if (val1 >= val3) {
            *max = val1;
            *min = (val2 <= val3) ? val2 : val3;
        } else {
            *max = val3;
            *min = val2;
        }
    } else {
        if (val2 >= val3) {
            *max = val2;
            *min = (val1 <= val3) ? val1 : val3;
        } else {
            *max = val3;
            *min = val1;
        }
    }
}

OD_ADDRESS(0x00735610, 0x115)
void _export WINAPI rgb2hsv(RGBQUAD* rgbpal, HSVTRIPLE* hsvpal, int colors)
{
    int hue, sat, red, grn, blu, col1, col2, angle;
    int j, max, min;
    for (j = 0; j < colors; j++) {
        red = rgbpal[j].rgbRed;
        grn = rgbpal[j].rgbGreen;
        blu = rgbpal[j].rgbBlue;
        maxmin(&max, &min, red, grn, blu);
        if (max == min) {
            hue = 0;
            sat = 0;
        } else {
            if (min == blu) {
                angle = 0;
                col1 = grn;
                col2 = red;
            } else if (min == red) {
                angle = 120;
                col1 = blu;
                col2 = grn;
            } else {
                angle = 240;
                col1 = red;
                col2 = blu;
            }
            hue = calchue(angle, col1, col2, min);
            sat = (255 * (max - min) + max / 2) / max;
        }
        hsvpal[j].hue = (unsigned char)hue;
        hsvpal[j].saturation = (unsigned char)sat;
        hsvpal[j].value = (unsigned char)max;
    }
}
