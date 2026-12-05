// bitmap8.cpp - E:\gamedcs\bitmap8.cpp
//
// Retail links this object between bitmap24 and bitmap816. Its one
// surviving contribution is the <string> guard at 0x44f7b0, behind
// bitmap24's own guard 0x44f790 and ahead of Bitmap816's deleting
// destructor 0x44f7d0. Nothing in Complete references Bitmap8Bit, so the
// linker's /OPT:REF removed every function below and the class's vtable
// (none lies between Bitmap24Bit's 0x63b9f4 and Bitmap816's 0x63ba14): no
// function here has a retail body.
//
// Dreamcast's bitmap8.obj defines the class: three constructors
// (bitmap8.cpp lines 32, 40, 55), the destructor (68), import (75), clear
// (102), exportPCXFile (208) and importPCXFile (248). Loki h3maped compiles
// Bitmap8.cpp with all of it (0x08196074..0x08196514), the seven accessors
// included, its PCX bodies emptied for Linux; the bodies below follow
// Dreamcast. exportPCXFile calls Victor's allocimage, savepcx and freeimage,
// importPCXFile pcxinfo, allocimage, loadpcx, flipimage and freeimage.
// savepcx is declared here: declaring it in pcx.h changes VC5's code for
// victorInsertBits (docs/vc6/victor-library.md).
#include <string>

#include <string.h>

#include "bitmap8.h"

#include "pcx.h"

int __stdcall savepcx(const char* filename, imgdes* image);

enum { bitmap8PaletteColors = 256 };

DC_ADDRESS(0x0533f0, 0x58)
DC_LOC(32, 3)
Bitmap8Bit::Bitmap8Bit()
    : resource(NULL, RType_null),
      m_dataSize(0), m_imageSize(0), m_width(0), m_height(0), m_data(NULL)
{
}

DC_ADDRESS(0x053448, 0x84)
DC_LOC(40, 10)
Bitmap8Bit::Bitmap8Bit(const char* name, int w, int h, unsigned char* data,
                       const TPalette24& p24, int csize)
    : resource(name, RType_bitmap),
      m_imageSize(w * h), m_width(w), m_height(h), m_palette(&p24)
{
    m_dataSize = csize ? csize : m_imageSize;
    m_data = new unsigned char[m_dataSize];
    if (m_data)
        memcpy(m_data, data, m_dataSize);
}

DC_ADDRESS(0x0534cc, 0x74)
DC_LOC(55, 9)
Bitmap8Bit::Bitmap8Bit(const char* name, const char* path)
    : resource(name, RType_bitmap),
      m_dataSize(0), m_imageSize(0), m_width(0), m_height(0), m_data(NULL)
{
    char fileName[261];
    strcpy(fileName, path);
    strcat(fileName, name);
    importPCXFile(fileName);
}

DC_ADDRESS(0x053540, 0x46)
DC_LOC(68, 4)
Bitmap8Bit::~Bitmap8Bit()
{
    if (m_data)
        delete[] m_data;
}

DC_ADDRESS(0x053588, 0x64)
DC_LOC(75, 22)
void Bitmap8Bit::import(int w, int h, unsigned char* data, const TPalette24& p24,
                        int csize)
{
    clear();
    m_width = w;
    m_height = h;
    m_imageSize = w * h;
    m_dataSize = csize ? csize : m_imageSize;
    m_data = new unsigned char[m_dataSize];
    if (m_data)
        memcpy(m_data, data, m_dataSize);
    m_palette = p24;
}

DC_ADDRESS(0x0535ec, 0x2a)
DC_LOC(102, 13)
void Bitmap8Bit::clear()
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

// Dreamcast stores the second palette byte in rgbBlue and the third in
// rgbGreen, the reverse of importPCXFile's order; kept as compiled.
DC_ADDRESS(0x053618, 0xf0)
DC_LOC(208, 35)
int Bitmap8Bit::exportPCXFile(const char* filename)
{
    imgdes pcxfile;
    if (!m_data)
        return 2;

    allocimage(&pcxfile, m_width, m_height, 8);
    for (int y = 0; y < m_height; ++y) {
        memcpy(pcxfile.ibuff + y * pcxfile.buffwidth, m_data + y * m_width,
               m_width);
    }
    for (int i = 0; i < bitmap8PaletteColors; ++i) {
        pcxfile.palette[i].rgbRed = m_palette.Palette[i * 3];
        pcxfile.palette[i].rgbBlue = m_palette.Palette[i * 3 + 1];
        pcxfile.palette[i].rgbGreen = m_palette.Palette[i * 3 + 2];
    }
    savepcx(filename, &pcxfile);
    freeimage(&pcxfile);
    return 0;
}

DC_ADDRESS(0x053708, 0x118)
DC_LOC(248, 55)
int Bitmap8Bit::importPCXFile(const char* filename)
{
    PcxData pdat;
    imgdes pcxfile;
    int error = pcxinfo(filename, &pdat);
    if (error)
        return 1;

    m_width = pdat.width;
    m_height = pdat.length;
    m_imageSize = m_width * m_height;
    m_dataSize = m_imageSize;
    m_data = new unsigned char[m_imageSize];
    if (!m_data)
        return 2;

    allocimage(&pcxfile, pdat.width, pdat.length, pdat.BPPixel * pdat.Nplanes);
    loadpcx(filename, &pcxfile);
    flipimage(&pcxfile, &pcxfile);

    for (int y = 0; y < m_height; ++y) {
        memcpy(m_data + y * m_width, pcxfile.ibuff + y * pcxfile.buffwidth,
               m_width);
    }
    for (int i = 0; i < bitmap8PaletteColors; ++i) {
        m_palette.Palette[i * 3] = pcxfile.palette[i].rgbRed;
        m_palette.Palette[i * 3 + 1] = pcxfile.palette[i].rgbGreen;
        m_palette.Palette[i * 3 + 2] = pcxfile.palette[i].rgbBlue;
    }
    freeimage(&pcxfile);
    return 0;
}

// Loki h3maped 0x0819649c..0x08196514, behind importPCXFile.
int Bitmap8Bit::GetDataSize() const
{
    return m_dataSize;
}

int Bitmap8Bit::GetImageSize() const
{
    return m_imageSize;
}

int Bitmap8Bit::GetWidth() const
{
    return m_width;
}

int Bitmap8Bit::GetHeight() const
{
    return m_height;
}

int Bitmap8Bit::GetPitch() const
{
    return m_width;
}

TPalette24* Bitmap8Bit::GetPalette()
{
    return &m_palette;
}

unsigned char* Bitmap8Bit::GetMap(int x, int y)
{
    return m_data + y * GetPitch() + x;
}
