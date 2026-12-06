#include <limits>
#include <math.h>
#include <string.h>

#include "bitmap24.h"

#include "bitmap16.h"
#include "hsv.h"
#include "pcx.h"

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

Bitmap24Bit::Bitmap24Bit()
    : resource(NULL, RType_null),
      m_dataSize(0), m_imageSize(0), m_width(0), m_height(0), m_data(NULL)
{
}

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

Bitmap24Bit::Bitmap24Bit(const char* name, const char* path)
    : resource(name, RType_bitmap24),
      m_dataSize(0), m_imageSize(0), m_width(0), m_height(0), m_data(NULL)
{
    char fileName[261];
    strcpy(fileName, path);
    strcat(fileName, name);
    importPCXFile(fileName);
}

Bitmap24Bit::~Bitmap24Bit()
{
    if (m_data)
        delete[] m_data;
}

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

int Bitmap24Bit::importPCXFile(const char* filename)
{
    PcxData pdat;
    imgdes pcxfile;
    int error = pcxinfo(filename, &pdat);
    if (error)
        return 1;

    m_width = pdat.width;
    m_height = pdat.length;
    m_imageSize = m_width * m_height * 3;
    m_dataSize = m_imageSize;
    m_data = new unsigned char[m_imageSize];
    if (!m_data)
        return 2;

    allocimage(&pcxfile, pdat.width, pdat.length,
               pdat.BPPixel * pdat.Nplanes);
    loadpcx(filename, &pcxfile);
    flipimage(&pcxfile, &pcxfile);

    for (int y = 0; y < m_height; ++y) {
        memcpy(m_data + y * GetPitch(),
               pcxfile.ibuff + y * pcxfile.buffwidth,
               GetPitch());
    }

    freeimage(&pcxfile);
    return 0;
}

void Bitmap24Bit::Draw(int sx, int sy, int sw, int sh, Bitmap16Bit* dst,
                       int dx, int dy) const
{
    Draw(sx, sy, sw, sh, dst->GetMap(0, 0), dx, dy,
         dst->GetWidth(), dst->GetHeight(), dst->GetPitch());
}

void Bitmap24Bit::Draw(int sx, int sy, int sw, int sh, unsigned short* dst,
                       int dx, int dy, int dw, int dh, int dpitch) const
{
    if (dx < 0) {
        sx -= dx;
        sw += dx;
        dx = 0;
    }
    if (dy < 0) {
        sy -= dy;
        sh += dy;
        dy = 0;
    }
    if (dx + sw > dw)
        sw = dw - dx;
    if (dy + sh > dh)
        sh = dh - dy;

    if (sw > 0 && sh > 0) {
        const unsigned char* src = m_data + sy * GetPitch() + sx * 3;
        dst = static_cast<unsigned short*>(static_cast<void*>(
            static_cast<unsigned char*>(static_cast<void*>(dst))
            + dy * dpitch + dx * 2));
        // The later-revision declaration order.
        const unsigned int rm1 = (Bitmap16Bit::red_mask << 1) & ~Bitmap16Bit::red_mask;
        const unsigned int gm1 = (Bitmap16Bit::green_mask << 1) & ~Bitmap16Bit::green_mask;
        const unsigned int bm1 = (Bitmap16Bit::blue_mask << 1) & ~Bitmap16Bit::blue_mask;

        for (int y = 0; y < sh; ++y) {
            const unsigned char* in = src;
            unsigned short* out = dst;
            for (int x = 0; x < sw; ++x) {
                unsigned int blue =
                    ((in[0] * bm1) >> 8) & Bitmap16Bit::blue_mask;
                unsigned int green =
                    ((in[1] * gm1) >> 8) & Bitmap16Bit::green_mask;
                unsigned int red =
                    ((in[2] * rm1) >> 8) & Bitmap16Bit::red_mask;
                *out++ = static_cast<unsigned short>(blue | red | green);
                in += 3;
            }
            dst = static_cast<unsigned short*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst))
                + dpitch));
            src += GetPitch();
        }
    }
}

unsigned int Bitmap24Bit::getSize() const
{
    return m_dataSize + sizeof(Bitmap24Bit);
}

void Bitmap24Bit::AdjustHSV(int x, int y, int w, int h, float hue,
                            float hue_adjust, float saturation_adjust,
                            float value_adjust)
{
    const unsigned int red_norm =
        std::numeric_limits<int>::max() / 255;
    const unsigned int greenNorm =
        std::numeric_limits<int>::max() / 255;
    const unsigned int blueNorm =
        std::numeric_limits<int>::max() / 255;

    unsigned char* src = m_data + y * GetPitch() + x * 3;
    for (int row = 0; row < h; ++row) {
        unsigned char* pixel = src;
        for (int column = 0; column < w; ++column) {
            unsigned int r = pixel[2] * red_norm;
            unsigned int g = pixel[1] * greenNorm;
            unsigned int b = pixel[0] * blueNorm;

            float h;
            float s;
            float v;
            RGBToHSV(r, g, b, &h, &s, &v);

            if (hue_adjust >= 0.0f) {
                float delta = hue - h;
                h += delta * hue_adjust;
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
                    s = (1.0f - v) * s * saturation_adjust * 4.0f;
                } else {
                    s = 1.0f - (1.0f - s) / saturation_adjust;
                }
            }

            HSVToRGB(h, s, v, &r, &g, &b);

            pixel[2] = static_cast<unsigned char>(r / red_norm);
            pixel[1] = static_cast<unsigned char>(g / greenNorm);
            pixel[0] = static_cast<unsigned char>(b / blueNorm);
            pixel += 3;
        }

        src += GetPitch();
    }
}

static void RGBToHSV(unsigned int r, unsigned int g, unsigned int b,
                     float* h, float* s, float* v)
{
    static const float redHue = 0.0f;

    const unsigned int max =
        (r > g ? r : g) > b ? (r > g ? r : g) : b;
    const unsigned int min =
        (r < g ? r : g) < b ? (r < g ? r : g) : b;

    *v = static_cast<float>(max) / std::numeric_limits<int>::max();
    *s = max ? static_cast<float>(max - min) / static_cast<float>(max)
             : 0.0f;

    if (max - min) {
        float rc = static_cast<float>(max - r) /
                   static_cast<float>(max - min);
        float gc = static_cast<float>(max - g) /
                   static_cast<float>(max - min);
        float bc = static_cast<float>(max - b) /
                   static_cast<float>(max - min);

        if (r == max) {
            *h = (bc - gc) / 6.0f + redHue;
        } else if (g == max) {
            *h = (rc - bc) / 6.0f + 1.0f / 3.0f;
        } else {
            *h = (gc - rc) / 6.0f + 2.0f / 3.0f;
        }

        if (*h < 0.0f)
            *h += 1.0f;
    } else {
        *h = 0.0f;
    }
}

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
