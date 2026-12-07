// Reconstructed Victor colour-matching module (Catenary Systems): lock 2
// of the library's cleanup table (docs/vc6/victor-library.md, "The cleanup
// table and the lock members"). Retail links only the lock cleanup: nothing
// in the images matches colours, so /OPT:REF drops every other function
// below (VC5's /O2 implies /Gy). The member has no .data or .rdata; its
// state is .bss (not claimed). The bodies are reconstructed from the 1997
// Victor build `repfiles98.dll` (addresses below), where the module stands
// as one group (0x402248..0x403018). The row matcher and both palette
// searches are hand assembly there and are written as C with the same
// operations. The original source and object names are unknown; internal
// names are ours.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

typedef int (__stdcall* VictorFindColor)(int red, int green, int blue, void* context);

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

// The module's lock and its cleanup, entry 6 of g_victorModuleCleanups:
// the table pulls this member through it (docs/vc6/victor-library.md).
// Retail places the lock in this member's .bss, behind the uninitialized
// statics (an explicit zero, see VictorLock in victor.h).
DATA(0x006aad98) static VictorLock g_victorLock2 = { 0 };

// The module's state, shared by one match at a time under the lock: the
// octree's depth, the 32K-entry result cache with its 4 KB of valid bits,
// the leaves gathered by a search, and the node pool, filled downward.
static unsigned int g_victorColorTreeDepth;
static unsigned char* g_victorMatchCache;
static unsigned char* g_victorMatchValid;
static VictorColorNode** g_victorColorLeaves;
static VictorColorNode* g_victorColorNodes;
static VictorColorNode* g_victorColorNodeTop;

static void __cdecl victorFreeColorTree(void);
static void __stdcall victorMatchRow(unsigned char* destination, unsigned char* rows,
                                     int count, int y, RGBQUAD* palette, void* context,
                                     VictorFindColor find, int dither);
static int __stdcall victorFindSortedColor(int red, int green, int blue, void* context);
static int __stdcall victorSortPalette(VictorSortedPalette* sorted);
static int __stdcall victorFindTreeColor(int red, int green, int blue, void* context);
static VictorColorNode* __stdcall victorBuildColorTree(RGBQUAD* palette, int colors);
static void __stdcall victorAddTreeColors(RGBQUAD* palette, int count, VictorColorNode* root);
static VictorColorNode* __stdcall victorCreateColorTree(unsigned int depth);
static VictorColorNode* __stdcall victorNewColorNode(const unsigned char* color, int depth);
static int __stdcall victorWidestAxis(const RGBQUAD* palette, int count);
static void __stdcall victorSortByKey(unsigned short* order, unsigned int count,
                                      const unsigned short* keys);

// repfiles98 0x402248
int __stdcall matchcolorimage(imgdes* source, imgdes* destination)
{
    return matchcolorimageex(source, destination, 1);
}

// repfiles98 0x40225c: maps each pixel of an 8- or 24-bit image to the
// nearest colour of the destination's palette, through an octree (modes 0
// and 1) or the palette sorted along its widest component (modes 2 and 3),
// with error diffusion in modes 1 and 3. The output runs one row behind
// the input.
int __stdcall matchcolorimageex(imgdes* source, imgdes* destination, int mode)
{
    unsigned int rows, columns, y;
    void* context;
    VictorFindColor find;
    VictorSortedPalette sorted;
    int status = victorValidateImage(source);
    int useTree;
    int dither;
    int bytesPerPixel;
    unsigned char* from;
    unsigned char* lastRow;
    unsigned char* to;
    int rowBytes;
    unsigned char* buffer;
    if (status)
        return status;
    status = victorValidateImage(destination);
    if (status)
        return status;
    if (source->bmh->biBitCount == victorMonochrome
        || destination->bmh->biBitCount != victorIndexedColor)
        return victorUnsupportedBitDepth;
    if (source->bmh->biBitCount == victorIndexedColor
        && (!source->palette || !source->colors))
        return -1;
    if (!destination->palette || !destination->colors)
        return -1;
    if (mode < 0 || mode > 3)
        return -5;
    useTree = mode != 2 && mode != 3;
    dither = mode == 3 || mode == 1;
    bytesPerPixel = source->bmh->biBitCount >> 3;
    from = source->ibuff + source->stx * bytesPerPixel
        + source->buffwidth * (source->bmh->biHeight - source->sty - 1);
    lastRow = source->ibuff + source->buffwidth;
    to = destination->ibuff + destination->stx
        + destination->buffwidth * (destination->bmh->biHeight - destination->sty - 1);
    victorMinimumDimensions(source, destination, &rows, &columns);
    rowBytes = bytesPerPixel * columns;
    buffer = (unsigned char*)(calloc((columns * 3 + 6) * 2, 1));
    if (!g_victorLock2.m_initialized) {
        InitializeCriticalSection(&g_victorLock2.m_section);
        g_victorLock2.m_initialized = 1;
    }
    EnterCriticalSection(&g_victorLock2.m_section);
    g_victorMatchCache = (unsigned char*)(calloc(0x9000, 1));
    if (buffer && g_victorMatchCache) {
        unsigned char* row;
        g_victorMatchValid = g_victorMatchCache + 0x8000;
        row = buffer + 3;
        if (useTree == 1) {
            context = victorBuildColorTree(destination->palette, destination->colors);
            if (!context)
                status = -14;
            find = victorFindTreeColor;
        } else {
            sorted.m_palette = destination->palette;
            sorted.m_colors = destination->colors;
            status = victorSortPalette(&sorted);
            context = &sorted;
            find = victorFindSortedColor;
        }
        if (!status) {
            ++rows;
            for (y = 0; y < rows; ++y) {
                memcpy(row, from, rowBytes);
                if (bytesPerPixel == 1)
                    victorExpandPalette(row, columns, source->palette);
                if (lastRow <= from)
                    from -= source->buffwidth;
                victorMatchRow(to, buffer, columns, y, destination->palette, context, find,
                               dither);
                if (y >= 1)
                    to -= destination->buffwidth;
            }
        }
        if (useTree == 1)
            victorFreeColorTree();
        else if (sorted.m_order)
            free(sorted.m_order);
    } else {
        status = -14;
    }
    if (g_victorMatchCache)
        free(g_victorMatchCache);
    LeaveCriticalSection(&g_victorLock2.m_section);
    if (buffer)
        free(buffer);
    if (destination->hBitmap)
        victorUploadPalette(destination);
    return status;
}

// repfiles98 0x4025d8
static void __cdecl victorFreeColorTree(void)
{
    if (g_victorColorLeaves)
        free(g_victorColorLeaves);
    if (g_victorColorNodes)
        free(g_victorColorNodes);
}

// repfiles98 0x402600 (assembly): matches the previous row (kept behind the
// new one) through the cache, diffusing 7/16, 3/16, 5/16 and 1/16 of each
// error when dithering, then keeps the new row for the next call.
static void __stdcall victorMatchRow(unsigned char* destination, unsigned char* rows,
                                     int count, int y, RGBQUAD* palette, void* context,
                                     VictorFindColor find, int dither)
{
    int stride = count * 3 + 6;
    unsigned char* base = rows;
    if (y > 0) {
        unsigned char* pixel = rows + stride + 3;
        while (--count >= 0) {
            int blue = pixel[0];
            int green = pixel[1];
            int red = pixel[2];
            unsigned int index = ((red >> 3) << 10) | ((green >> 3) << 5) | (blue >> 3);
            unsigned char bit = (unsigned char)(0x80 >> (index & 7));
            unsigned char value;
            unsigned char* current;
            if (g_victorMatchCache[0x8000 + (index >> 3)] & bit) {
                value = g_victorMatchCache[index];
            } else {
                value = (unsigned char)(find(red, green, blue, context));
                g_victorMatchCache[index] = value;
                g_victorMatchCache[0x8000 + (index >> 3)] |= bit;
            }
            *destination++ = value;
            current = pixel;
            pixel += 3;
            if (dither) {
                const RGBQUAD* match = &palette[value];
                int error[3];
                unsigned char* target;
                int i, sum;
                error[0] = blue - match->rgbBlue;
                error[1] = green - match->rgbGreen;
                error[2] = red - match->rgbRed;
                target = current + 3;
                for (i = 0; i < 3; ++i, ++target) {
                    sum = (error[i] * 7 >> 4) + *target;
                    *target = (unsigned char)(sum < 0 ? 0 : sum > 255 ? 255 : sum);
                }
                target = current - stride - 3;
                for (i = 0; i < 3; ++i, ++target) {
                    sum = (error[i] * 3 >> 4) + *target;
                    *target = (unsigned char)(sum < 0 ? 0 : sum > 255 ? 255 : sum);
                }
                for (i = 0; i < 3; ++i, ++target) {
                    sum = (error[i] * 5 >> 4) + *target;
                    *target = (unsigned char)(sum < 0 ? 0 : sum > 255 ? 255 : sum);
                }
                for (i = 0; i < 3; ++i, ++target) {
                    sum = (error[i] >> 4) + *target;
                    *target = (unsigned char)(sum < 0 ? 0 : sum > 255 ? 255 : sum);
                }
            }
        }
    }
    memcpy(base + stride, base, stride);
}

// repfiles98 0x402920 (assembly): searches outward from the sorted position
// nearest the colour's key component until the key distance alone exceeds
// the best full distance.
static int __stdcall victorFindSortedColor(int red, int green, int blue, void* context)
{
    VictorSortedPalette* sorted = (VictorSortedPalette*)context;
    int colors = sorted->m_colors;
    int axis = sorted->m_axis;
    int step = -1;
    int key = red;
    int start;
    int best;
    const unsigned char* palette;
    const unsigned short* order;
    const unsigned char* entry;
    int distance;
    int position;
    if ((char)axis == 0)
        key = blue;
    else if ((char)axis == 1)
        key = green;
    start = sorted->m_lookup[key];
    best = start;
    palette = (const unsigned char*)sorted->m_palette;
    order = sorted->m_order;
    entry = palette + order[start] * 4;
    distance = (entry[2] - red) * (entry[2] - red) + (entry[1] - green) * (entry[1] - green)
        + (entry[0] - blue) * (entry[0] - blue);
    position = start;
    while (distance) {
        int keyDistance;
        int candidate;
        position += step;
        if (position < 0) {
            step = 1;
            position = start + 1;
        }
        if (position >= colors)
            break;
        entry = palette + order[position] * 4;
        keyDistance = (entry[axis] - key) * (entry[axis] - key);
        if (keyDistance >= distance) {
            if (step > 0)
                break;
            step = 1;
            position = start;
            continue;
        }
        candidate = (entry[2] - red) * (entry[2] - red)
            + (entry[1] - green) * (entry[1] - green) + (entry[0] - blue) * (entry[0] - blue);
        if (candidate < distance) {
            distance = candidate;
            best = position;
        }
    }
    return order[best];
}

// repfiles98 0x402a4c: sorts the palette along its widest component and
// fills the 256-entry lookup with the sorted position nearest each value.
static int __stdcall victorSortPalette(VictorSortedPalette* sorted)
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

// repfiles98 0x402b8c (assembly): descends the octree as far as the colour
// leads, then takes the nearest leaf under the last branch (or the leaf's
// parent).
static int __stdcall victorFindTreeColor(int red, int green, int blue, void* context)
{
    VictorColorNode* stack[32];
    VictorColorNode* node = (VictorColorNode*)context;
    VictorColorNode* parent = node;
    VictorColorNode* chosen;
    unsigned char mask = 0x80;
    unsigned int level = 0;
    int leaves;
    int depth;
    unsigned int best;
    VictorColorNode** leaf;
    for (;;) {
        int slot;
        VictorColorNode* child;
        if (level >= g_victorColorTreeDepth)
            return -5;
        ++level;
        slot = ((red & mask) != 0) << 2 | ((green & mask) != 0) << 1 | ((blue & mask) != 0);
        mask >>= 1;
        child = node->m_children[slot];
        if (child == victorNoChild)
            break;
        parent = node;
        node = child;
    }
    leaves = 0;
    if (node->m_leaf == 1)
        node = parent;
    depth = 0;
    stack[depth++] = node;
    while (depth > 0) {
        node = stack[--depth];
        if (node->m_leaf == 1) {
            g_victorColorLeaves[leaves++] = node;
        } else {
            int k;
            for (k = 0; k < 8; ++k) {
                VictorColorNode* child = node->m_children[k];
                if (child != victorNoChild) {
                    stack[depth] = child;
                    if (depth < 27)
                        ++depth;
                }
            }
        }
    }
    best = 0x30000;
    leaf = g_victorColorLeaves;
    if (leaves <= 1) {
        chosen = *leaf;
    } else {
        while (--leaves >= 0) {
            unsigned int distance;
            node = *leaf++;
            distance = (node->m_color[2] - red) * (node->m_color[2] - red)
                + (node->m_color[1] - green) * (node->m_color[1] - green)
                + (node->m_color[0] - blue) * (node->m_color[0] - blue);
            if (distance < best) {
                best = distance;
                chosen = node;
            }
        }
    }
    return chosen->m_color[3];
}

// repfiles98 0x402cc8: an octree of depth 5 over the palette.
static VictorColorNode* __stdcall victorBuildColorTree(RGBQUAD* palette, int colors)
{
    VictorColorNode* root;
    g_victorColorLeaves = (VictorColorNode**)(malloc(0x400));
    root = victorCreateColorTree(5);
    if (g_victorColorLeaves && root) {
        victorAddTreeColors(palette, colors, root);
        return root;
    }
    return 0;
}

// repfiles98 0x402d30: inserts each palette colour, creating nodes down to
// a leaf, which records the colour's index.
static void __stdcall victorAddTreeColors(RGBQUAD* palette, int count, VictorColorNode* root)
{
    int index = 0;
    const unsigned char* color = (const unsigned char*)palette;
    while (index < count) {
        int mask = 0x80;
        int level = 0;
        VictorColorNode* node = root;
        for (;;) {
            int slot;
            VictorColorNode* parent;
            ++level;
            if (node->m_leaf == 1)
                break;
            slot = (((color[2] & mask) == mask) * 2 + ((color[1] & mask) == mask)) * 2
                + ((color[0] & mask) == mask);
            mask >>= 1;
            parent = node;
            node = node->m_children[slot];
            if (node == victorNoChild) {
                node = victorNewColorNode(color, level);
                parent->m_children[slot] = node;
            }
        }
        color += sizeof(RGBQUAD);
        node->m_color[3] = (unsigned char)index;
        ++index;
    }
}

// repfiles98 0x402df0: allocates the node pool for a tree of the given
// depth and creates its root.
static VictorColorNode* __stdcall victorCreateColorTree(unsigned int depth)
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
static VictorColorNode* __stdcall victorNewColorNode(const unsigned char* color, int depth)
{
    VictorColorNode* node = 0;
    if (g_victorColorNodeTop >= g_victorColorNodes) {
        int i;
        node = g_victorColorNodeTop--;
        node->m_color[0] = node->m_color[1] = node->m_color[2] = node->m_color[3] = 0;
        node->m_leaf = 0;
        for (i = 0; i < 8; ++i)
            node->m_children[i] = victorNoChild;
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

// repfiles98 0x402eb4: the palette's widest component (0 blue, 1 green,
// 2 red).
static int __stdcall victorWidestAxis(const RGBQUAD* palette, int count)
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
        if (maxBlue < entry[0])
            maxBlue = entry[0];
        if (minBlue > entry[0])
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

// repfiles98 0x402f54: Shell sort of the order by key, largest first.
static void __stdcall victorSortByKey(unsigned short* order, unsigned int count,
                                      const unsigned short* keys)
{
    unsigned int gap = 1;
    while (gap <= count / 9)
        gap = gap * 3 + 1;
    for (; gap; gap /= 3) {
        unsigned int i;
        for (i = gap; i < count; ++i) {
            unsigned short value = order[i];
            short key = (short)keys[value];
            int j = i - gap;
            while (j >= 0 && key > (short)(keys[order[j]])) {
                order[j + gap] = order[j];
                j -= gap;
            }
            order[j + gap] = value;
        }
    }
}

VA(0x00604660, 0x1f)  // g_victorModuleCleanups[6]; external Victor library
VA_AT(h3maped, 0x004fcea0, 0x1f)
VA_AT(h3ccmped, 0x00463c00, 0x1f)
void __cdecl victorDestroyLock2(void)
{
    if (g_victorLock2.m_initialized) {
        DeleteCriticalSection(&g_victorLock2.m_section);
        g_victorLock2.m_initialized = 0;
    }
}
