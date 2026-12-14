// 15 functions in link order.
#include "va.h"

#include <limits>
#include <math.h>
#include <string.h>

#include "bitmap24.h"

#include "bitmap16.h"
#include "hsv.h"
#include "pcx.h"

// Dreamcast exposes these three source helpers as standalone bitmap24.cpp
// functions; all are inlined into AdjustHSV. The ftol dossier proves its
// double parameter and sole named local, const unsigned long magic. DC
// bitmap24.cpp:40 initializes magic, line 42 updates d, and line 43 reads
// its low word. Declared inline because the editors' /Ob1 Libraries build
// still expands it in HSVToRGB.
DC_ADDRESS(0x0525b4, 0x62)
DC_LOC(39, 5)
static inline long ftol(double d)
{
    const unsigned long magic = 0x59c00000;
    d += *static_cast<const float*>(static_cast<const void*>(&magic));
    return *static_cast<long*>(static_cast<void*>(&d));
}

static void RGBToHSV(unsigned int r, unsigned int g, unsigned int b,
                     float* h, float* s, float* v);
static void HSVToRGB(float h, float s, float v,
                     unsigned int* r, unsigned int* g, unsigned int* b);

VA_COMPGEN(0x0044ed20, 0x21, SCALAR_DELETING_DTOR, Bitmap24Bit)

DC_ADDRESS(0x052618, 0x54)
DC_LOC(55, 4)
Bitmap24Bit::Bitmap24Bit()
    : resource(NULL, RType_null),
      m_dataSize(0), m_imageSize(0), m_width(0), m_height(0), m_data(NULL)
{
}

VA(0x0044ed50, 0xAA)
DC_ADDRESS(0x05266c, 0x7a)
MAC_ADDRESS(0x05ce9c, 0xc4)
OD_ADDRESS(0x493200, 0xdc)
DC_LOC(64, 11)
Bitmap24Bit::Bitmap24Bit(const char* name, int w, int h,
                         const unsigned char* data, int size)
    : resource(name, RType_bitmap24),
      m_imageSize(w * h * 3), m_width(w), m_height(h)
{
    m_dataSize = size ? size : m_imageSize;
    m_data = new unsigned char[m_dataSize];
    if (m_data)
        memcpy(m_data, data, m_dataSize);
}

VA(0x0044ee00, 0xC0)
DC_ADDRESS(0x0526e8, 0x6c)
OD_ADDRESS(0x493320, 0xc6)
DC_LOC(80, 9)
Bitmap24Bit::Bitmap24Bit(const char* name, const char* path)
    : resource(name, RType_bitmap24),
      m_dataSize(0), m_imageSize(0), m_width(0), m_height(0), m_data(NULL)
{
    char fileName[261];
    strcpy(fileName, path);
    strcat(fileName, name);
    importPCXFile(fileName);
}

VA(0x0044eec0, 0x22)
DC_ADDRESS(0x052754, 0x3e)
MAC_ADDRESS(0x05cf60, 0x70)
OD_ADDRESS(0x493420, 0x42)
DC_LOC(94, 4)
Bitmap24Bit::~Bitmap24Bit()
{
    if (m_data)
        delete[] m_data;
}

DC_ADDRESS(0x052794, 0x5a)
DC_LOC(101, 17)
void Bitmap24Bit::import(int w, int h, const unsigned char* data, int size)
{
    clear();
    m_width = w;
    m_height = h;
    m_imageSize = w * h * 3;
    m_dataSize = size ? size : m_imageSize;
    m_data = new unsigned char[m_dataSize];
    if (m_data)
        memcpy(m_data, data, m_dataSize);
}

DC_ADDRESS(0x0527f0, 0x2a)
DC_LOC(123, 13)
void Bitmap24Bit::clear()
{
    m_width = 0;
    m_height = 0;
    m_dataSize = 0;
    m_imageSize = 0;
    if (m_data) {
        delete[] m_data;
        m_data = NULL;
    }
}

VA(0x0044eef0, 0xDB)
DC_ADDRESS(0x05281c, 0xdc)
OD_ADDRESS(0x4935d0, 0x141)
DC_LOC(225, 46)
int Bitmap24Bit::importPCXFile(const char* filename)
{
    imgdes pcxfile;
    int result;
    PcxData pdat;

    result = pcxinfo(filename, &pdat);
    if (result)
        return 1;

    m_width = pdat.width;
    m_height = pdat.length;
    m_imageSize = m_width * m_height * 3;
    m_dataSize = m_imageSize;
    m_data = new unsigned char[m_dataSize];
    if (!m_data)
        return 2;

    result = allocimage(&pcxfile, pdat.width, pdat.length,
                        pdat.BPPixel * pdat.Nplanes);
    result = loadpcx(filename, &pcxfile);
    result = flipimage(&pcxfile, &pcxfile);

    for (int y = 0; y < m_height; ++y) {
        unsigned char* src = pcxfile.ibuff + y * pcxfile.buffwidth;
        unsigned char* dst = m_data + y * m_width * 3;
        memcpy(dst, src, m_width * 3);
    }

    freeimage(&pcxfile);
    return 0;
}

VA(0x0044efd0, 0x37)
DC_ADDRESS(0x0528f8, 0x70)
MAC_ADDRESS(0x05cfd0, 0x3c)
OD_ADDRESS(0x493770, 0x5d)
DC_LOC(274, 3)
void Bitmap24Bit::Draw(int sx, int sy, int sw, int sh, Bitmap16Bit* dst,
                       int dx, int dy) const
{
    Draw(sx, sy, sw, sh, dst->GetMap(0, 0), dx, dy,
         dst->GetWidth(), dst->GetHeight(), dst->GetPitch());
}

// Dreamcast proves the clipped rectangle,
// source pointer, three channel-scale locals, nested row/pixel scopes and the
// two GetPitch boundaries; Complete converts 24-bit to 16-bit channels.
// Dreamcast line 342 advances both row pointers after the inner pixel loop.
// SoD 3.1 /Od 0x4937f0 form: the clip arithmetic, the early return, out
// before in, and red, green, blue computed and joined in that order.
VA(0x0044f010, 0x161)
DC_ADDRESS(0x052968, 0x13e)
MAC_ADDRESS(0x05d00c, 0x210)  // source-order bracket + RGB mask/data flow
OD_ADDRESS(0x4937f0, 0x1db)
DC_LOC(280, 65)
void Bitmap24Bit::Draw(int sx, int sy, int sw, int sh, unsigned short* dst,
                       int dx, int dy, int dw, int dh, int dpitch) const
{
    if (dx < 0) {
        sx += -dx;
        sw -= -dx;
        dx = 0;
    }
    if (dy < 0) {
        sy += -dy;
        sh -= -dy;
        dy = 0;
    }
    if (dx + sw > dw)
        sw = dw - dx;
    if (dy + sh > dh)
        sh = dh - dy;
    if (sw <= 0 || sh <= 0)
        return;

    const unsigned char* src = m_data + sy * GetPitch() + sx * 3;
    dst = static_cast<unsigned short*>(static_cast<void*>(
        static_cast<unsigned char*>(static_cast<void*>(dst))
        + dy * dpitch + dx * 2));
    // The later-revision declaration order, with all three DC-named
    // scale locals.
    const unsigned int rm1 = (Bitmap16Bit::red_mask << 1) & ~Bitmap16Bit::red_mask;
    const unsigned int gm1 = (Bitmap16Bit::green_mask << 1) & ~Bitmap16Bit::green_mask;
    const unsigned int bm1 = (Bitmap16Bit::blue_mask << 1) & ~Bitmap16Bit::blue_mask;

    for (int y = 0; y < sh; ++y) {
        unsigned short* out = dst;
        const unsigned char* in = src;
        for (int x = 0; x < sw; ++x) {
            unsigned int red =
                ((in[2] * rm1) >> 8) & Bitmap16Bit::red_mask;
            unsigned int green =
                ((in[1] * gm1) >> 8) & Bitmap16Bit::green_mask;
            unsigned int blue =
                ((in[0] * bm1) >> 8) & Bitmap16Bit::blue_mask;
            *out++ = static_cast<unsigned short>(red | green | blue);
            in += 3;
        }
        dst = static_cast<unsigned short*>(static_cast<void*>(
            static_cast<unsigned char*>(static_cast<void*>(dst))
            + dpitch));
        src += GetPitch();
    }
}

VA(0x0044f180, 0x7)
MAC_ADDRESS(0x05d21c, 0xc)
OD_ADDRESS(0x493a80, 0x1c)
unsigned int Bitmap24Bit::getSize() const
{
    return m_dataSize + sizeof(Bitmap24Bit);
}

VA(0x0044f190, 0x5F8)
DC_ADDRESS(0x052aa8, 0x424)
MAC_ADDRESS(0x05d228, 0x2f8)  // source-order bracket + inlined HSV helpers
OD_ADDRESS(0x493ab0, 0x2a3)
DC_LOC(349, 92)
void Bitmap24Bit::AdjustHSV(int x, int y, int w, int h, float hue,
                            float hue_adjust, float saturation_adjust,
                            float value_adjust)
{
    const unsigned int red_norm =
        std::numeric_limits<int>::max() / 255;
    const unsigned int green_norm =
        std::numeric_limits<int>::max() / 255;
    const unsigned int blue_norm =
        std::numeric_limits<int>::max() / 255;

    unsigned char* src = m_data + y * GetPitch() + x * 3;
    for (int row = 0; row < h; ++row) {
        unsigned char* pixel = src;
        for (int column = 0; column < w; ++column) {
            unsigned int r = pixel[2] * red_norm;
            unsigned int g = pixel[1] * green_norm;
            unsigned int b = pixel[0] * blue_norm;

            float h;
            float s;
            float v;
            RGBToHSV(r, g, b, &h, &s, &v);

            if (hue_adjust >= 0.0f) {
                float delta = hue - h;
                h += hue_adjust * delta;
                if (fabs(delta) > 0.5) {
                    if (delta > 0.0) {
                        h += 1.0f - hue_adjust;
                    } else {
                        h += hue_adjust;
                    }
                    if (h >= 1.0)
                        h -= 1.0;
                }
            }

            if (value_adjust >= 0.0) {
                if (value_adjust <= 1.0f) {
                    v *= value_adjust;
                } else {
                    v = 1.0f - (1.0f - v) / value_adjust;
                }
            }

            if (saturation_adjust >= 0.0f) {
                if (saturation_adjust <= 1.0f) {
                    s *= saturation_adjust;
                } else if (v > 0.75 && s < 0.25) {
                    s *= (1.0f - v) * saturation_adjust * 4.0f;
                } else {
                    s = 1.0f - (1.0f - s) / saturation_adjust;
                }
            }

            HSVToRGB(h, s, v, &r, &g, &b);

            pixel[2] = static_cast<unsigned char>(r / red_norm);
            pixel[1] = static_cast<unsigned char>(g / green_norm);
            pixel[0] = static_cast<unsigned char>(b / blue_norm);
            pixel += 3;
        }

        src += GetPitch();
    }
}

DC_ADDRESS(0x052ecc, 0x1b6)
MAC_ADDRESS(0x05d520, 0x1c8)
DC_LOC(446, 32)
static void RGBToHSV(unsigned int r, unsigned int g, unsigned int b,
                     float* h, float* s, float* v)
{
    // Retail reads all three hue offsets from adjacent float statics
    // {0, 1/3, 2/3} of this object's .rdata (h3ccmped 0x491534; the same
    // three in the game and the map editor), not from shared constants.
    static const float redHue = 0.0f;
    static const float greenHue = 1.0f / 3.0f;
    static const float blueHue = 2.0f / 3.0f;

    const unsigned int max =
        (r > g ? r : g) > b ? (r > g ? r : g) : b;
    const unsigned int min =
        (r < g ? r : g) < b ? (r < g ? r : g) : b;

    *v = static_cast<float>(max) / std::numeric_limits<int>::max();
    *s = max ? static_cast<float>(max - min) / static_cast<float>(max)
             : 0.0f;

    if (max - min) {
        float delta = static_cast<float>(max - min);
        float rc = static_cast<float>(max - r) / delta;
        float gc = static_cast<float>(max - g) / delta;
        float bc = static_cast<float>(max - b) / delta;

        if (r == max) {
            *h = (bc - gc) / 6.0f + redHue;
        } else if (g == max) {
            *h = (rc - bc) / 6.0f + greenHue;
        } else {
            *h = (gc - rc) / 6.0f + blueHue;
        }

        if (*h < 0.0f)
            *h += 1.0f;
    } else {
        *h = 0.0f;
    }
}

DC_ADDRESS(0x053084, 0x32c)
MAC_ADDRESS(0x05d6e8, 0x248)
DC_LOC(481, 25)
static void HSVToRGB(float h, float s, float v,
                     unsigned int* r, unsigned int* g, unsigned int* b)
{
    if (s != 0.0f) {
        const float f = static_cast<float>(fmod(h * 6.0f, 1.0));

        v *= static_cast<float>(std::numeric_limits<int>::max());
        const float p = v * (1.0f - s);
        const float q = v * (1.0f - s * f);
        const float t = v * (1.0f - s * (1.0f - f));

        switch (static_cast<int>(h * 6.0f)) {
        case HSV_RED_SECTOR:
            *r = ftol(v);
            *g = ftol(t);
            *b = ftol(p);
            break;
        case HSV_YELLOW_SECTOR:
            *r = ftol(q);
            *g = ftol(v);
            *b = ftol(p);
            break;
        case HSV_GREEN_SECTOR:
            *r = ftol(p);
            *g = ftol(v);
            *b = ftol(t);
            break;
        case HSV_CYAN_SECTOR:
            *r = ftol(p);
            *g = ftol(q);
            *b = ftol(v);
            break;
        case HSV_BLUE_SECTOR:
            *r = ftol(t);
            *g = ftol(p);
            *b = ftol(v);
            break;
        case HSV_MAGENTA_SECTOR:
            *r = ftol(v);
            *g = ftol(p);
            *b = ftol(q);
            break;
        }
    } else {
        *r = *g = *b = ftol(
            v * static_cast<float>(std::numeric_limits<int>::max()));
    }
}
