#include <assert.h>
#include <map>
#include <memory>
#include <sstream>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <string.h>
#include <utility>
#include "platform.h"
#if defined(_MSC_VER)
#include <yvals.h>
#endif

#include "resourcemanager.h"

#include "abstractfile.h"
#include "bitmap16.h"
#include "bitmap24.h"
#include "bitmap816.h"
#include "csprite.h"
#include "cspriteframe.h"
#include "font.h"
#include "genericresource.h"
#include "lodfile.h"
#include "ownership.h"
#include "palette.h"
#include "resource.h"
#include "resourcemanager_archive.h"
#include "resourcemanager_sprite_headers.h"
#include "sample.h"
#include "textresource.h"
#include "videogamestate.h"

namespace ResourceManager {
namespace {
class t_stdio_file_adapter : public TAbstractFile {
public:
    explicit t_stdio_file_adapter(FILE* value) : m_file(value) {}

    virtual int read(void* data, int size);
    virtual int write(const void*, int);

    FILE* m_file;
};

class t_lod_file_adapter : public TAbstractFile {
public:
    explicit t_lod_file_adapter(LODFile* value) : m_lodFile(value) {}

    virtual int read(void* data, int size);
    virtual int write(const void*, int);

    LODFile* m_lodFile;
};
}  // namespace

class TCacheMapKey {
public:
    char name[13];
    TCacheMapKey(const char* n)
    {
        strncpy(name, n, 12);
        name[12] = 0;
    }
    bool __cdecl operator<(const TCacheMapKey& y) const;
};

typedef std::map<TCacheMapKey, resource*> TCacheMap;

Bitmap16Bit* loadBitmap16(const char* name);
TPalette16* loadPalette(const char* name);
TPalette16* loadPaletteData(const char* name, TAbstractFile* stream);
TPalette24* GetPalette24(const char* name);
TPalette24* loadPalette24Data(const char* name, TAbstractFile* stream);
font* loadFont(const char* name);
font* loadFontData(const char* name, TAbstractFile* stream, int fileSize);
TTextResource* loadText(const char* name);
TTextResource* loadTextData(const char* name, TAbstractFile* stream,
                            int fileSize);

TSpreadsheetResource* loadSpreadsheet(const char* name);
TSpreadsheetResource* loadSpreadsheetData(const char* name,
                                          TAbstractFile* stream,
                                          int fileSize);
}

// ResourceManager's archive pool is eight interleaved 0x190-byte slots.
struct TResourceLODSlot {
    const char* m_archiveName;
    LODFile m_file;

    TResourceLODSlot(const char* name)
        : m_archiveName(name)
    {
    }
};

int ResourceManager::t_stdio_file_adapter::read(void* data, int size)
{
    return fread(data, 1, size, m_file);
}

int ResourceManager::t_lod_file_adapter::read(void* data, int size)
{
    return m_lodFile->read(data, size) ? 0 : size;
}

// The two `write` bodies are defined here, behind the reads; the map editor
// has the same run.
int ResourceManager::t_stdio_file_adapter::write(const void*, int)
{
    return 0;
}

int ResourceManager::t_lod_file_adapter::write(const void*, int)
{
    return 0;
}

TResourceLODSlot g_resourceLodSlots[8] = {
    "h3bitmap.lod",
    "h3sprite.lod",
    "h3ab_bmp.lod",
    "h3ab_spr.lod",
    "h3pbitma.lod",
    "h3psprit.lod",
    "h3abp_bm.lod",
    "h3abp_sp.lod"
};

// The archive-array cleanup takes this implicit destructor's address.

// Only this TU uses the path.
static std::string LODPath;

HANDLE SoundFileCD = INVALID_HANDLE_VALUE;
// The sound archive state is this object's.
HANDLE SoundFile = INVALID_HANDLE_VALUE;
SoundHeaderStruct* SoundHeader;
SoundHeaderStruct* SoundHeaderCD;
HANDLE g_discSoundFile = INVALID_HANDLE_VALUE;
SoundHeaderStruct* g_discSoundHeaders;
int numSound;
int numSoundCD;
int g_discSoundEntryCount;

TSoundHeaderDescriptor g_soundHeaderDescriptors[3] = {
    TSoundHeaderDescriptor(&g_discSoundHeaders, &g_discSoundEntryCount,
                           &g_discSoundFile),
    TSoundHeaderDescriptor(&SoundHeader, &numSound, &SoundFile),
    TSoundHeaderDescriptor(&SoundHeaderCD, &numSoundCD, &SoundFileCD)
};

// LOD indices address g_resourceLodSlots; sound indices address
// g_soundHeaderDescriptors. Context numbers follow g_installedGameContext.
static const int g_roeSpriteArchives[2] = { 5, 1 };
static const int g_roeBitmapArchives[2] = { 4, 0 };
static const int g_roeSoundArchives[2] = { 1, 0 };
static const int g_abSpriteArchives[3] = { 7, 3, 1 };
static const int g_abBitmapArchives[3] = { 6, 2, 0 };
static const int g_abSoundArchives[3] = { 2, 1, 0 };
static const int g_sodSpriteArchives[1] = { 1 };
static const int g_sodBitmapArchives[1] = { 0 };
static const int g_sodSoundArchives[2] = { 1, 0 };
static const int g_completeSpriteArchives[2] = { 1, 3 };
static const int g_completeBitmapArchives[2] = { 0, 2 };
static const int g_completeSoundArchives[2] = { 1, 0 };

TResourceArchiveContext g_resourceArchiveContexts[4] = {
    TResourceArchiveContext(2, g_roeSpriteArchives, 2, g_roeBitmapArchives,
                           2, g_roeSoundArchives),
    TResourceArchiveContext(3, g_abSpriteArchives, 3, g_abBitmapArchives,
                           3, g_abSoundArchives),
    TResourceArchiveContext(1, g_sodSpriteArchives, 1, g_sodBitmapArchives,
                           2, g_sodSoundArchives),
    TResourceArchiveContext(2, g_completeSpriteArchives, 2, g_completeBitmapArchives,
                           2, g_completeSoundArchives)
};

// The two tables' static initializers.

bool __cdecl ResourceManager::TCacheMapKey::operator<(const TCacheMapKey& y) const
{
    return stricmp(name, y.name) < 0;
}

ResourceManager::TCacheMap g_resourceCache;

void ResourceManager::AddToCache(resource* r)
{
    assert(*r->get_Name() != 0);
    g_resourceCache.insert(std::make_pair(r->get_Name(), r));
    r->AddRef();
}

// The three archive helpers stand here, behind AddToCache and ahead of the
// missing-resource report, and none of the four is static.
bool openArchiveResource(int archiveIndex)
{
    const char* archiveName = g_resourceLodSlots[archiveIndex].m_archiveName;
    LODFile* file = &g_resourceLodSlots[archiveIndex].m_file;
    bool opened = file->open((LODPath + archiveName).c_str(), 0) == 0;
    return opened;
}

// Steps an archive-list walk to its next LOD index; false after the last one.
// Every walker advances the index pointer and then counts down, and
// GetBitmapResourceSize steps without testing the result.
// ResourceManager::Open writes the same step out.
inline bool nextArchive(const int*& archive, int& remaining)
{
    ++archive;
    return --remaining != 0;
}

LODFile* findSpriteResource(const char* name)
{
    TResourceArchiveContext& context =
        g_resourceArchiveContexts[g_installedGameContext];
    int remaining = context.m_sprites.m_count;
    const int* archive = context.m_sprites.m_indices;
    LODFile* file = &g_resourceLodSlots[*archive].m_file;

    while (!file->pointAt(name)) {
        if (!nextArchive(archive, remaining))
            return NULL;
        file = &g_resourceLodSlots[*archive].m_file;
    }

    return file;
}

LODFile* findBitmapResource(const char* name)
{
    TResourceArchiveContext& context =
        g_resourceArchiveContexts[g_installedGameContext];
    int remaining = context.m_bitmaps.m_count;
    const int* archive = context.m_bitmaps.m_indices;
    LODFile* file = &g_resourceLodSlots[*archive].m_file;

    while (!file->pointAt(name)) {
        if (!nextArchive(archive, remaining))
            return NULL;
        file = &g_resourceLodSlots[*archive].m_file;
    }

    return file;
}

unsigned int Bitmap16Bit::green_mask;
unsigned int Bitmap16Bit::blue_mask;
unsigned int Bitmap16Bit::red_mask;
unsigned int TPalette16::green_mask;
unsigned int TPalette16::red_mask;
unsigned int TPalette16::blue_mask;
// SetPixelFormat's channel masks and their derived shift/bit counts. Only
// this unit names the nine, so they are declared by their definitions.
namespace ResourceManager {
unsigned long RedMask;
unsigned long GreenMask;
unsigned long BlueMask;
// Toggled by the adventure-map command that dispatches
// SaturateGraphics/RemapGraphics; every resource loader consults the byte.
bool SaturatedGraphicsEasterEgg;
int RedShift;
int RedBits;
int GreenShift;
int GreenBits;
int BlueShift;
int BlueBits;
}

void reportMissingResource(const char* caller, const char* typeName,
                           const char* resourceName)
{
    std::ostringstream message;
    message
        << "ResourceManager::"
        << caller
        << " could not find the \""
        << typeName
        << "\" resource \""
        << resourceName
        << "\".";
    MessageBoxA(
        GetForegroundWindow(), message.str().c_str(),
        "ResourceManager",
        MB_OK);
}

// The game's callers pass registers, the editor's push all three arguments.
// The dense 0..96 dispatch maps the admitted resource values to names and
// renders every gap as `0x` plus a hexadecimal value before building the
// diagnostic shown by the callers. It has ordinary C++ linkage (C linkage
// suppresses EH cleanup).
void reportMissingTypedResource(const char* caller,
                                int resourceType,
                                const char* resourceName)
{
    std::string typeName;
    switch (resourceType) {
    case RType_null:
        typeName = "null";
        break;
    case RType_data:
        typeName = "data";
        break;
    case RType_text:
        typeName = "text";
        break;
    case RType_bitmap:
        typeName = "bitmap8";
        break;
    case RType_bitmap24:
        typeName = "bitmap24";
        break;
    case RType_bitmap16:
        typeName = "bitmap16";
        break;
    case RType_bitmap565:
        typeName = "bitmap565";
        break;
    case RType_bitmap555:
        typeName = "bitmap555";
        break;
    case RType_bitmap1555:
        typeName = "bitmap1555";
        break;
    case RType_midi:
        typeName = "midi";
        break;
    case RType_font:
        typeName = "font";
        break;
    case RType_palette:
        typeName = "palette";
        break;
    default: {
        std::ostringstream numericType;
        numericType
            << "0x"
            << std::hex << resourceType;
        typeName = numericType.str();
        break;
    }
    }

    reportMissingResource(caller, typeName.c_str(), resourceName);
}

// Complete splits sprite-family diagnostics from the common resource
// reporter above, with the same calling convention; this is the 64..79
// type-name mapping.
void reportMissingSpriteResource(const char* caller,
                                 int resourceType,
                                 const char* resourceName)
{
    std::string typeName;
    switch (resourceType) {
    case RType_sprite:
        typeName = "sprite";
        break;
    case RType_spritedef:
        typeName = "spritedef";
        break;
    case RType_creature:
        typeName = "creature";
        break;
    case RType_advobj:
        typeName = "advobj";
        break;
    case RType_hero:
        typeName = "hero";
        break;
    case RType_tileset:
        typeName = "tileset";
        break;
    case RType_pointer:
        typeName = "pointer";
        break;
    case RType_interface:
        typeName = "interface";
        break;
    case RType_spriteframe:
        typeName = "sprite frame";
        break;
    case RType_combat_hero:
        typeName = "combat hero";
        break;
    case RType_advmask:
        typeName = "advmask";
        break;
    default: {
        std::ostringstream numericType;
        numericType
            << "0x"
            << std::hex << resourceType;
        typeName = numericType.str();
        break;
    }
    }

    reportMissingResource(caller, typeName.c_str(), resourceName);
}

void ResourceManager::RemapGraphics()
{
    for (TCacheMap::iterator position = g_resourceCache.begin();
         position != g_resourceCache.end(); position++) {
        resource* value = position->second;

        switch (value->get_resType()) {
        case RType_bitmap16: {
            std::auto_ptr<Bitmap16Bit> loaded(loadBitmap16(value->get_Name()));
            if (loaded.get()) {
                loaded->Draw(0, 0, loaded->GetWidth(), loaded->GetHeight(),
                             static_cast<Bitmap16Bit*>(value), 0, 0, false);
            }
            break;
        }

        case RType_creature:
        case RType_advobj:
        case RType_hero:
        case RType_tileset:
        case RType_pointer:
        case RType_interface:
        case RType_combat_hero:
            static_cast<CSprite*>(value)->ResetPalette();
            break;

        case RType_bitmap:
            static_cast<Bitmap816*>(value)->ResetPalette();
            break;

        case RType_font: {
            std::auto_ptr<TPalette16> palette(loadPalette(
                "game.pal"));
            if (palette.get())
                static_cast<font*>(value)->SetPalette(*palette);
            break;
        }

        case RType_palette: {
            TPalette16* destination = static_cast<TPalette16*>(value);
            std::auto_ptr<TPalette16> loaded(loadPalette(value->get_Name()));
            if (loaded.get())
                memcpy(destination->Palette, loaded->Palette, sizeof(destination->Palette));
            break;
        }
        }
    }
}

void ResourceManager::SaturateGraphics()
{
    for (TCacheMap::iterator position = g_resourceCache.begin();
         position != g_resourceCache.end(); position++) {
        resource* value = position->second;

        switch (value->get_resType()) {
        case RType_bitmap16: {
            std::auto_ptr<Bitmap16Bit> loaded(loadBitmap16(value->get_Name()));
            if (loaded.get()) {
                loaded->Draw(0, 0, loaded->GetWidth(), loaded->GetHeight(),
                             static_cast<Bitmap16Bit*>(value), 0, 0, false);
            }
            break;
        }

        case RType_creature:
        case RType_advobj:
        case RType_hero:
        case RType_tileset:
        case RType_pointer:
        case RType_interface:
        case RType_combat_hero: {
            CSprite* sprite = static_cast<CSprite*>(value);
            sprite->GetPalette24().AdjustHSV(-1.0f, -1.0f, 1.5f, 1.2f);
            sprite->ResetPalette();
            break;
        }

        case RType_bitmap: {
            Bitmap816* bitmap = static_cast<Bitmap816*>(value);
            bitmap->GetPalette24().AdjustHSV(-1.0f, -1.0f, 1.5f, 1.2f);
            bitmap->ResetPalette();
            break;
        }

        case RType_font: {
            std::auto_ptr<TPalette16> palette(loadPalette("game.pal"));
            if (palette.get())
                static_cast<font*>(value)->SetPalette(*palette);
            break;
        }

        case RType_palette: {
            TPalette16* destination = static_cast<TPalette16*>(value);
            std::auto_ptr<TPalette16> loaded(loadPalette(value->get_Name()));
            if (loaded.get())
                memcpy(destination->Palette, loaded->Palette, sizeof(destination->Palette));
            break;
        }
        }
    }
}

// The map editor's vector<int>::reserve expansion calls this 17-byte
// Dinkumware placement constructor at Open+0x57.

bool ResourceManager::Open(bool open_sprites, bool open_bitmaps, int* errorCode)
{
    try {
        std::vector<int> openedArchives;
        openedArchives.reserve(8);

        try {
            TResourceArchiveContext* context =
                &g_resourceArchiveContexts[g_installedGameContext];

            if (open_sprites) {
                int remaining = context->m_sprites.m_count;
                const int* archive = context->m_sprites.m_indices;
                do {
                    int archiveIndex = *archive;
                    bool opened = openArchiveResource(archiveIndex);
                    if (!opened) {
                        if (archiveIndex == 1)
                            throw openErrorRequiredArchive;
                        else
                            throw openErrorGeneric;
                    }
                    ++archive;
                } while (--remaining);
            }

            if (open_bitmaps) {
                int remaining = context->m_bitmaps.m_count;
                const int* archive = context->m_bitmaps.m_indices;
                do {
                    int archiveIndex = *archive;
                    bool opened = openArchiveResource(archiveIndex);
                    if (!opened) {
                        if (archiveIndex == 0)
                            throw openErrorRequiredArchive;
                        else
                            throw openErrorGeneric;
                    }
                    ++archive;
                } while (--remaining);
            }
        } catch (...) {
            while (openedArchives.size()) {
                int archiveIndex = openedArchives.back();
                openedArchives.pop_back();
                g_resourceLodSlots[archiveIndex].m_file.clear();
            }
            throw;
        }
    } catch (t_open_errors error) {
        if (errorCode)
            *errorCode = error;
        return false;
    }

    return true;
}

void ResourceManager::Close()
{
    Expunge();

    for (int i = 0; i < 8; ++i)
        g_resourceLodSlots[i].m_file.clear();
}

void ResourceManager::SetPath(const char* path)
{
    char fullpath[_MAX_PATH + 1];
    _fullpath(fullpath, path, _MAX_PATH);
    LODPath = fullpath;
}

void ResourceManager::SetPixelFormat(unsigned long red_mask,
                                     unsigned long green_mask,
                                     unsigned long blue_mask)
{
    CSprite::SetPixelFormat(red_mask, green_mask, blue_mask);
    Bitmap16Bit::SetPixelFormat(red_mask, green_mask, blue_mask);
    TPalette16::SetPixelFormat(red_mask, green_mask, blue_mask);
    RedMask = red_mask;
    GreenMask = green_mask;
    BlueMask = blue_mask;

    RedShift = 0;
    while (!(red_mask & 1) && red_mask) {
        red_mask >>= 1;
        ++RedShift;
    }
    RedBits = 0;
    while (red_mask) {
        ++RedBits;
        red_mask >>= 1;
    }

    GreenShift = 0;
    while (!(green_mask & 1) && green_mask) {
        green_mask >>= 1;
        ++GreenShift;
    }
    GreenBits = 0;
    while (green_mask) {
        ++GreenBits;
        green_mask >>= 1;
    }

    BlueShift = 0;
    while (!(blue_mask & 1) && blue_mask) {
        blue_mask >>= 1;
        ++BlueShift;
    }
    BlueBits = 0;
    while (blue_mask) {
        ++BlueBits;
        blue_mask >>= 1;
    }
}

TGenericResource* ResourceManager::GetResource(const char* name)
{
    TGenericResource* result = static_cast<TGenericResource*>(GetFromCache(name));
    if (result)
        return result;

    LODFile* lodFile = findBitmapResource(name);
    if (!lodFile) {
        reportMissingTypedResource("GetResource", RType_data, name);
        return NULL;
    }

    LODEntry* entry = lodFile->getItemIndex(name);
    if (!entry || entry->attrib != RType_data) {
        reportMissingTypedResource("GetResource", RType_data, name);
        return NULL;
    }

    int size = entry->size;
    unsigned char* data = new unsigned char[size];
    lodFile->read(data, size);
    result = new TGenericResource(name, size, data);
    delete[] data;

    if (result)
        AddToCache(result);

    return result;
}

// The findBitmapResource helper serves name and default.pcx.
Bitmap816* ResourceManager::GetBitmap816(const char* name)
{
    Bitmap816* cached = static_cast<Bitmap816*>(GetFromCache(name));
    if (cached)
        return cached;

    FILE* file = fopen((LODPath + name).c_str(), "rb");

    struct {
        int DataSize;
        int Width;
        int Height;
    } bmpHeader;
    Bitmap816* result;
    if (file) {
        fclose(file);
        result = new Bitmap816(
            name, LODPath.c_str(),
            RedBits, RedShift,
            GreenBits, GreenShift,
            BlueBits, BlueShift);
        if (result)
            AddToCache(result);
        return result;
    }

    LODFile* lodFile = findBitmapResource(name);

    if (!lodFile) {
        reportMissingTypedResource(
            "GetBitmap816",
            RType_bitmap, name);

        static const char fallbackName[] = "default.pcx";
        lodFile = findBitmapResource(fallbackName);

        if (!lodFile) {
            reportMissingTypedResource(
                "GetBitmap816",
                RType_bitmap, fallbackName);
            return NULL;
        }
    }

    {
        lodFile->read(&bmpHeader, sizeof(bmpHeader));
        TAutoArrayPtr<unsigned char> data(
            new unsigned char[bmpHeader.DataSize]);
        lodFile->read(data.get(), bmpHeader.DataSize);

        TPalette24 palette24;
        lodFile->read(palette24.Palette, sizeof(palette24.Palette));
        if (SaturatedGraphicsEasterEgg)
            palette24.AdjustHSV(-1.0f, -1.0f, 1.5f, 1.2f);

        TPalette16 palette16(
            palette24,
            RedBits, RedShift,
            GreenBits, GreenShift,
            BlueBits, BlueShift);

        result = new Bitmap816(
            name, bmpHeader.Width, bmpHeader.Height, data.get(),
            &palette16, bmpHeader.DataSize);
        if (result)
            result->SetPalette(&palette24);
    }

    if (result)
        AddToCache(result);

    return result;
}

Bitmap24Bit* ResourceManager::GetBitmap24(const char* name)
{
    Bitmap24Bit* result = static_cast<Bitmap24Bit*>(GetFromCache(name));
    if (result)
        return result;

    FILE* file = fopen((LODPath + name).c_str(), "rb");
    if (file) {
        fclose(file);
        result = new Bitmap24Bit(name, LODPath.c_str());
    } else {
        LODFile* lodFile = findBitmapResource(name);
        if (!lodFile) {
            reportMissingTypedResource("GetBitmap24", RType_bitmap24, name);
            static const char fallbackName[] = "dfault24.pcx";
            lodFile = findBitmapResource(fallbackName);
            if (!lodFile) {
                reportMissingTypedResource("GetBitmap24", RType_bitmap24, name);
                return NULL;
            }
        }

        TBitmapResourceHeader header;
        lodFile->read(&header, sizeof(header));
        TAutoArrayPtr<unsigned char> data(new unsigned char[header.DataSize]);
        lodFile->read(data.get(), header.DataSize);
        result = new Bitmap24Bit(name, header.Width, header.Height,
                                 data.get(), header.DataSize);
    }
    if (result)
        AddToCache(result);
    return result;
}

Bitmap16Bit* ResourceManager::loadBitmap16(const char* name)
{
    Bitmap16Bit* result = NULL;
    FILE* file = fopen((LODPath + name).c_str(), "rb");

    if (file) {
        fclose(file);

        std::auto_ptr<Bitmap24Bit> source(
            new Bitmap24Bit(name, LODPath.c_str()));
        if (SaturatedGraphicsEasterEgg)
            source->AdjustHSV(-1.0f, -1.0f, 1.5f, 1.2f);

        result = new Bitmap16Bit(
            name, source->GetWidth(), source->GetHeight());
        source->Draw(0, 0, source->GetWidth(), source->GetHeight(),
                     result, 0, 0);
        return result;
    } else {
        LODFile* lodFile = findBitmapResource(name);

        if (!lodFile) {
            reportMissingTypedResource(
                "GetBitmap16",
                RType_bitmap16, name);

            static const char fallbackName[] = "dfault24.pcx";
            lodFile = findBitmapResource(fallbackName);

            if (!lodFile) {
                reportMissingTypedResource(
                    "GetBitmap16",
                    RType_bitmap16, fallbackName);
                return NULL;
            }
        }

        TBitmapResourceHeader header;
        lodFile->read(&header, sizeof(header));
        TAutoArrayPtr<unsigned char> data(
            new unsigned char[header.DataSize]);
        lodFile->read(data.get(), header.DataSize);

        std::auto_ptr<Bitmap24Bit> source(new Bitmap24Bit(
            name, header.Width, header.Height, data.get(), header.DataSize));
        if (SaturatedGraphicsEasterEgg)
            source->AdjustHSV(-1.0f, -1.0f, 1.5f, 1.2f);

        result = new Bitmap16Bit(
            name, source->GetWidth(), source->GetHeight());
        source->Draw(0, 0, source->GetWidth(), source->GetHeight(),
                     result, 0, 0);
        return result;
    }
}

// This getter family is one template: only the load callee and result type
// differ, and AddToCache takes the std::pair conversion. Complete removes
// ignore_cache: the body always performs the shared cache lookup before
// loading.
Bitmap16Bit* ResourceManager::GetBitmap16(const char* name)
{
    Bitmap16Bit* cached = static_cast<Bitmap16Bit*>(GetFromCache(name));
    if (cached)
        return cached;

    Bitmap16Bit* loaded = loadBitmap16(name);
    if (loaded)
        AddToCache(loaded);
    return loaded;
}

TPalette16* ResourceManager::loadPaletteData(const char* name,
                                             TAbstractFile* stream)
{
    char header[24];
    TRGBA paletteData[256];
    stream->read(header, sizeof(header));
    stream->read(paletteData, sizeof(paletteData));
    TPalette24 palette24(paletteData);
    if (ResourceManager::SaturatedGraphicsEasterEgg)
        palette24.AdjustHSV(-1.0f, -1.0f, 1.5f, 1.2f);
    return new TPalette16(name, palette24,
        RedBits, RedShift,
        GreenBits, GreenShift,
        BlueBits, BlueShift);
}

TPalette16* ResourceManager::loadPalette(const char* name)
{
    FILE* file = fopen((LODPath + name).c_str(), "rb");

    if (file) {
        try {
            t_stdio_file_adapter stream(file);
            TAbstractFile* streamInterface = &stream;
            TPalette16* result = loadPaletteData(name, streamInterface);

            fclose(file);
            return result;
        }
        catch (...) {
            fclose(file);
            throw;
        }
    }

    LODFile* lodFile = findBitmapResource(name);

    if (!lodFile) {
        reportMissingTypedResource(
            "GetPalette",
            RType_palette, name);

        static const char fallbackName[] = "default.pal";
        lodFile = findBitmapResource(fallbackName);

        if (!lodFile) {
            reportMissingTypedResource(
                "GetPalette",
                RType_palette, fallbackName);
            return NULL;
        }
    }

    t_lod_file_adapter stream(lodFile);
    TAbstractFile* streamInterface = &stream;
    return loadPaletteData(name, streamInterface);
}

TPalette16* ResourceManager::GetPalette(const char* name)
{
    TPalette16* cached = static_cast<TPalette16*>(GetFromCache(name));
    if (cached)
        return cached;

    TPalette16* loaded = loadPalette(name);
    if (loaded)
        AddToCache(loaded);
    return loaded;
}

TPalette24* ResourceManager::loadPalette24Data(const char* name,
                                               TAbstractFile* stream)
{
    char header[24];
    TRGBA rgba[256];
    stream->read(header, sizeof(header));
    stream->read(rgba, sizeof(rgba));

    TPalette24* result = new TPalette24(rgba);
    if (ResourceManager::SaturatedGraphicsEasterEgg)
        result->AdjustHSV(-1.0f, -1.0f, 1.5f, 1.2f);
    return result;
}

TPalette24* ResourceManager::GetPalette24(const char* name)
{
    FILE* file = fopen((LODPath + name).c_str(), "rb");
    if (file) {
        try {
            t_stdio_file_adapter stream(file);
            TAbstractFile* streamInterface = &stream;
            TPalette24* result = loadPalette24Data(name, streamInterface);

            fclose(file);
            return result;
        }
        catch (...) {
            fclose(file);
            throw;
        }
    }

    LODFile* lodFile = findBitmapResource(name);

    if (!lodFile) {
        reportMissingTypedResource(
            "GetPalette",
            RType_palette, name);

        static const char fallbackName[] = "default.pal";
        lodFile = findBitmapResource(fallbackName);

        if (!lodFile) {
            reportMissingTypedResource(
                "GetPalette",
                RType_palette, fallbackName);
            return NULL;
        }
    }

    t_lod_file_adapter stream(lodFile);
    TAbstractFile* streamInterface = &stream;
    return loadPalette24Data(name, streamInterface);
}

font* ResourceManager::loadFontData(const char* name, TAbstractFile* stream,
                                    int fileSize)
{
    font::TFontSpec spec;
    stream->read(&spec, sizeof(spec));

    int dataSize = fileSize - sizeof(spec);
    TAutoArrayPtr<unsigned char> data(new unsigned char[dataSize]);
    stream->read(data.get(), dataSize);

    std::auto_ptr<font> result(
        new font(name, spec, dataSize, data.get()));
    data = TAutoArrayPtr<unsigned char>(NULL);

    TPalette16* palette = GetPalette("game.pal");
    if (palette) {
        try {
            result.get()->SetPalette(*palette);
        }
        catch (...) {
            ResourceManager::Dispose(palette);
            throw;
        }
        ResourceManager::Dispose(palette);
    }

    return result.release();
}

font* ResourceManager::loadFont(const char* name)
{
    FILE* file = fopen((LODPath + name).c_str(), "rb");

    if (file) {
        try {
            fseek(file, 0, SEEK_END);
            int fileSize = ftell(file);
            fseek(file, 0, SEEK_SET);

            t_stdio_file_adapter stream(file);
            TAbstractFile* streamInterface = &stream;
            font* result = loadFontData(name, streamInterface, fileSize);

            fclose(file);
            return result;
        }
        catch (...) {
            fclose(file);
            throw;
        }
    }

    LODFile* lodFile = findBitmapResource(name);

    if (!lodFile) {
        reportMissingTypedResource(
            "GetFont",
            RType_font, name);

        static const char fallbackName[] = "default.fnt";
        lodFile = findBitmapResource(fallbackName);

        if (!lodFile) {
            reportMissingTypedResource(
                "GetFont",
                RType_font, fallbackName);
            return NULL;
        }
    }

    int fileSize = lodFile->getItemIndex(name)->size;
    t_lod_file_adapter stream(lodFile);
    TAbstractFile* streamInterface = &stream;
    return loadFontData(name, streamInterface, fileSize);
}

font* ResourceManager::GetFont(const char* name)
{
    font* cached = static_cast<font*>(GetFromCache(name));
    if (cached)
        return cached;

    font* loaded = loadFont(name);
    if (loaded)
        AddToCache(loaded);
    return loaded;
}

TTextResource* ResourceManager::loadTextData(const char* name,
                                             TAbstractFile* stream,
                                             int fileSize)
{
    TAutoArrayPtr<char> data(new char[fileSize]);
    stream->read(data.get(), fileSize);
    return new TTextResource(name, fileSize, data.get());
}

TTextResource* ResourceManager::loadText(const char* name)
{
    FILE* file = fopen(
        (LODPath + name).c_str(),
        "rb");

    if (file) {
        try {
            fseek(file, 0, SEEK_END);
            int fileSize = ftell(file);
            fseek(file, 0, SEEK_SET);

            TTextResource* result;
            t_stdio_file_adapter stream(file);
            TAbstractFile* streamInterface = &stream;
            result = loadTextData(name, streamInterface, fileSize);

            fclose(file);
            return result;
        }
        catch (...) {
            fclose(file);
            throw;
        }
    }

    LODFile* lodFile = findBitmapResource(name);

    if (!lodFile) {
        reportMissingTypedResource(
            "GetText",
            RType_text, name);
        return NULL;
    }

    int fileSize = lodFile->getItemIndex(name)->size;
    t_lod_file_adapter stream(lodFile);
    TAbstractFile* streamInterface = &stream;
    return loadTextData(name, streamInterface, fileSize);
}

TTextResource* ResourceManager::GetText(const char* name)
{
    TTextResource* cached = static_cast<TTextResource*>(GetFromCache(name));
    if (cached)
        return cached;

    TTextResource* loaded = loadText(name);
    if (loaded)
        AddToCache(loaded);
    return loaded;
}

TSpreadsheetResource* ResourceManager::loadSpreadsheetData(
    const char* name, TAbstractFile* stream, int fileSize)
{
    TAutoArrayPtr<char> data(new char[fileSize]);
    stream->read(data.get(), fileSize);
    return new TSpreadsheetResource(name, fileSize, data.get());
}

TSpreadsheetResource* ResourceManager::loadSpreadsheet(const char* name)
{
    FILE* file = fopen((LODPath + name).c_str(), "rb");

    if (file) {
        try {
            fseek(file, 0, SEEK_END);
            int fileSize = ftell(file);
            fseek(file, 0, SEEK_SET);

            TSpreadsheetResource* result;
            t_stdio_file_adapter stream(file);
            TAbstractFile* streamInterface = &stream;
            result = loadSpreadsheetData(name, streamInterface, fileSize);

            fclose(file);
            return result;
        }
        catch (...) {
            fclose(file);
            throw;
        }
    }

    LODFile* lodFile = findBitmapResource(name);

    if (!lodFile) {
        reportMissingTypedResource(
            "GetSpreadsheet",
            RType_text, name);
        return NULL;
    }

    int fileSize = lodFile->getItemIndex(name)->size;
    t_lod_file_adapter stream(lodFile);
    TAbstractFile* streamInterface = &stream;
    return loadSpreadsheetData(name, streamInterface, fileSize);
}

TSpreadsheetResource* ResourceManager::GetSpreadsheet(const char* name)
{
    TSpreadsheetResource* cached = static_cast<TSpreadsheetResource*>(GetFromCache(name));
    if (cached)
        return cached;

    TSpreadsheetResource* loaded = loadSpreadsheet(name);
    if (loaded)
        AddToCache(loaded);
    return loaded;
}

void ResourceManager::Expunge()
{
    TCacheMap::iterator position = g_resourceCache.begin();
    while (position != g_resourceCache.end()) {
        resource* value = position->second;
        if (value)
            delete value;
        ++position;
    }

    g_resourceCache.clear();
}

// A cache hit adds a reference before returning the resource. One map
// lookup, end test, resource extraction and AddRef.
resource* ResourceManager::GetFromCache(const char* name)
{
    TCacheMap::iterator found = g_resourceCache.find(name);
    if (found == g_resourceCache.end())
        return NULL;
    resource* value = found->second;
    value->AddRef();
    return value;
}

bool ResourceManager::Report(const char* filename)
{
    return true;
}

namespace ResourceManager {
bool GetSoundFile(const char* localName, std::auto_ptr<char>& data, int* size);
}

bool ResourceManager::GetSoundFile(const char* localName,
                                   std::auto_ptr<char>& data,
                                   int* size)
{
    DWORD bytesRead;
    std::string soundName = localName;
    std::string::size_type extension = soundName.find('.');
    if (extension != std::string::npos)
        soundName.erase(extension);

    TResourceArchiveContext* context =
        &g_resourceArchiveContexts[g_installedGameContext];
    int remaining = context->m_sounds.m_count;
    const int* archive = context->m_sounds.m_indices;
    int x;

    do {
        x = 0;
        TSoundHeaderDescriptor& descriptor =
            g_soundHeaderDescriptors[*archive];
        for (; x < *descriptor.m_count; ++x) {
            if (stricmp((*descriptor.m_sounds)[x].filename,
                         soundName.c_str()) == 0) {
                SoundHeaderStruct& header = (*descriptor.m_sounds)[x];
                *size = header.size;
                data = std::auto_ptr<char>(new char[*size]);
                SetFilePointer(*descriptor.m_file, header.offset, NULL,
                               FILE_BEGIN);
                ReadFile(*descriptor.m_file, data.get(), *size, &bytesRead, NULL);
                return true;
            }
        }
    } while (nextArchive(archive, remaining));

    return false;
}

namespace ResourceManager {
sample* loadSample(const char* name);
}

// loadSample's two reports go through the shared diagnostic.
static void reportMissingSample(const char* name)
{
    reportMissingResource(
        "GetSample",
        "sfx", name);
}

sample* ResourceManager::loadSample(const char* name)
{
    FILE* file = fopen(
        (LODPath + name).c_str(),
        "rb");

    if (file) {
        sample* result;
        try {
            {
                fseek(file, 0, SEEK_END);
                int size = ftell(file);
                fseek(file, 0, SEEK_SET);
                std::auto_ptr<char> data(new char[size]);
                fread(data.get(), size, 1, file);
                result = new sample(name, data.get(), size, 0, 127, 1);
            }
            fclose(file);
            return result;
        } catch (...) {
            fclose(file);
            throw;
        }
    }

    std::auto_ptr<char> data;
    int size;
    if (!GetSoundFile(name, data, &size)) {
        reportMissingSample(name);
        static const char fallbackName[] = "default.wav";
        if (!GetSoundFile(fallbackName, data, &size)) {
            reportMissingSample(fallbackName);
            return NULL;
        }
    }

    return new sample(name, data.get(), size, 0, 127, 1);
}

sample* ResourceManager::GetSample(const char* name)
{
    sample* cached = static_cast<sample*>(GetFromCache(name));
    if (cached)
        return cached;

    sample* loaded = loadSample(name);
    if (loaded)
        AddToCache(loaded);
    return loaded;
}

// Complete moved DEF parsing from CSprite::SpriteDataReload into getSprite.
// Complete's palette copy interface takes a pointer.
inline void addPal16(CSprite* sprite, const TPalette16* pal)
{
    if (sprite->p)
        delete sprite->p;
    sprite->p = new TPalette16(pal);
}

inline void addPal24(CSprite* sprite, const TPalette24* pal)
{
    if (sprite->p24)
        delete sprite->p24;
    sprite->p24 = new TPalette24(pal);
}

CSprite* ResourceManager::GetSprite(const char* name)
{
    CSprite* sprite = static_cast<CSprite*>(GetFromCache(name));
    if (sprite)
        return sprite;

    LODFile* lodFile = findSpriteResource(name);

    if (!lodFile) {
#ifdef _WIN32
        // Complete reports failed archive lookups.
        reportMissingSpriteResource(
            "GetSprite",
            RType_sprite, name);
#endif

        lodFile = findSpriteResource(name);

        if (!lodFile) {
#ifdef _WIN32
            reportMissingSpriteResource(
                "GetSprite",
                RType_sprite, name);
#endif
            return NULL;
        }
    }

    LODEntry* entry = lodFile->getItemIndex(name);
    unsigned char* fileData = new unsigned char[entry->size];
    lodFile->read(fileData, entry->size);

    SpriteDefHeader Sdef;
    unsigned char* definitionPosition = fileData;
    memcpy(&Sdef, definitionPosition, sizeof(Sdef));
    definitionPosition += sizeof(Sdef);
    Sdef.type = EResourceType(LITTLE_ENDIAN_LONG(Sdef.type));
    Sdef.width = LITTLE_ENDIAN_LONG(Sdef.width);
    Sdef.height = LITTLE_ENDIAN_LONG(Sdef.height);
    Sdef.numseqs = LITTLE_ENDIAN_LONG(Sdef.numseqs);

    sprite = new CSprite(
        name, Sdef.type, Sdef.width, Sdef.height);
    if (!sprite)
        return NULL;

    TSpriteDataHeader* sequences =
        new TSpriteDataHeader[Sdef.numseqs];

    int sequenceIndex;
    for (sequenceIndex = 0;
         sequenceIndex < Sdef.numseqs;
         ++sequenceIndex) {
        memcpy(&sequences[sequenceIndex], definitionPosition, sizeof(TSpriteDataHeader));
        sequences[sequenceIndex].m_sequenceNumber = LITTLE_ENDIAN_LONG(sequences[sequenceIndex].m_sequenceNumber);
        sequences[sequenceIndex].m_numFrames = LITTLE_ENDIAN_LONG(sequences[sequenceIndex].m_numFrames);
        definitionPosition += sizeof(TSpriteDataHeader);

        sequences[sequenceIndex].m_frameNames = new char[sequences[sequenceIndex].m_numFrames][13];
        memcpy(sequences[sequenceIndex].m_frameNames, definitionPosition,
               sequences[sequenceIndex].m_numFrames * 13);
        definitionPosition += sequences[sequenceIndex].m_numFrames * 13;

        sequences[sequenceIndex].m_frameOffsets = new int[sequences[sequenceIndex].m_numFrames];
        memcpy(sequences[sequenceIndex].m_frameOffsets, definitionPosition,
               sequences[sequenceIndex].m_numFrames * sizeof(int));
        definitionPosition += sequences[sequenceIndex].m_numFrames * sizeof(int);
    }

    for (sequenceIndex = 0;
         sequenceIndex < Sdef.numseqs;
         ++sequenceIndex) {
        int sequenceNumber = sequences[sequenceIndex].m_sequenceNumber;
        sprite->AllocateSeq(sequenceNumber, sequences[sequenceIndex].m_numFrames);

        for (int frameIndex = 0; frameIndex < sequences[sequenceIndex].m_numFrames;
             ++frameIndex) {
            TCompactSpriteFrameHeader compactHeader;
            TCroppedSpriteFrameHeader croppedHeader;
            unsigned char* frameData;

            if (Sdef.type == RType_sprite ||
                Sdef.type == RType_creature ||
                Sdef.type == RType_advobj ||
                Sdef.type == RType_hero ||
                Sdef.type == RType_interface ||
                Sdef.type == RType_tileset ||
                Sdef.type == RType_pointer ||
                Sdef.type == RType_combat_hero) {
                memcpy(&croppedHeader,
                       fileData + sequences[sequenceIndex].m_frameOffsets[frameIndex], sizeof(croppedHeader));
                croppedHeader.m_dataSize = LITTLE_ENDIAN_LONG(croppedHeader.m_dataSize);
                croppedHeader.m_encoding = TEncodingMethod(LITTLE_ENDIAN_LONG(croppedHeader.m_encoding));
                croppedHeader.m_width = LITTLE_ENDIAN_LONG(croppedHeader.m_width);
                croppedHeader.m_height = LITTLE_ENDIAN_LONG(croppedHeader.m_height);
                croppedHeader.m_croppedWidth = LITTLE_ENDIAN_LONG(croppedHeader.m_croppedWidth);
                croppedHeader.m_croppedHeight = LITTLE_ENDIAN_LONG(croppedHeader.m_croppedHeight);
                croppedHeader.m_croppedX = LITTLE_ENDIAN_LONG(croppedHeader.m_croppedX);
                croppedHeader.m_croppedY = LITTLE_ENDIAN_LONG(croppedHeader.m_croppedY);
                frameData = new unsigned char[croppedHeader.m_dataSize];
                memcpy(frameData, fileData + (sequences[sequenceIndex].m_frameOffsets[frameIndex] + sizeof(croppedHeader)),
                       croppedHeader.m_dataSize);
            } else {
                memcpy(&compactHeader, definitionPosition,
                       sizeof(compactHeader));
                compactHeader.m_dataSize = LITTLE_ENDIAN_LONG(compactHeader.m_dataSize);
                compactHeader.m_encoding = LITTLE_ENDIAN_LONG(compactHeader.m_encoding);
                compactHeader.m_width = LITTLE_ENDIAN_LONG(compactHeader.m_width);
                compactHeader.m_height = LITTLE_ENDIAN_LONG(compactHeader.m_height);
                definitionPosition += sizeof(compactHeader);
                frameData = new unsigned char[compactHeader.m_dataSize];
                memcpy(frameData,
                       fileData + sequences[sequenceIndex].m_frameOffsets[frameIndex],
                       compactHeader.m_dataSize);
            }

            CSpriteFrame* frame = static_cast<CSpriteFrame*>(GetFromCache(
                sequences[sequenceIndex].m_frameNames[frameIndex]));

            if (!frame) {
                if (Sdef.type == RType_sprite ||
                    Sdef.type == RType_creature ||
                    Sdef.type == RType_advobj ||
                    Sdef.type == RType_hero ||
                    Sdef.type == RType_interface ||
                    Sdef.type == RType_tileset ||
                    Sdef.type == RType_pointer ||
                    Sdef.type == RType_combat_hero) {
                    frame = new CSpriteFrame(
                        sequences[sequenceIndex].m_frameNames[frameIndex],
                        croppedHeader.m_width, croppedHeader.m_height,
                        frameData, croppedHeader.m_dataSize,
                        croppedHeader.m_encoding,
                        croppedHeader.m_croppedWidth,
                        croppedHeader.m_croppedHeight,
                        croppedHeader.m_croppedX, croppedHeader.m_croppedY);
                } else {
                    // Retail bug: the compact arm passes the cropped
                    // header's encoding, which this arm never read.
                    frame = new CSpriteFrame(
                        sequences[sequenceIndex].m_frameNames[frameIndex],
                        compactHeader.m_width, compactHeader.m_height,
                        frameData, compactHeader.m_dataSize,
                        croppedHeader.m_encoding);
                }

                AddToCache(frame);
            }

            sprite->AddFrame(sequenceNumber, frame);
            delete[] frameData;
        }
    }

    for (sequenceIndex = 0;
         sequenceIndex < Sdef.numseqs;
         ++sequenceIndex) {
        delete[] sequences[sequenceIndex].m_frameNames;
        delete[] sequences[sequenceIndex].m_frameOffsets;
    }
    delete[] sequences;

    TPalette24 palette24(Sdef.pal);
    if (ResourceManager::SaturatedGraphicsEasterEgg)
        palette24.AdjustHSV(-1.0f, -1.0f, 1.5f, 1.2f);

    TPalette16 palette16(
        palette24,
        RedBits, RedShift,
        GreenBits, GreenShift,
        BlueBits, BlueShift);

    addPal16(sprite, &palette16);
    addPal24(sprite, &palette24);

    delete[] fileData;
    AddToCache(sprite);
    return sprite;
}

void ResourceManager::GetBackdrop(const char* resName, Bitmap16Bit* destBmap)
{
    Bitmap816* source = GetBitmap816(resName);
    if (source) {
        source->Draw(0, 0, source->GetWidth(), source->GetHeight(),
                     destBmap, 0, 0, false);
        ResourceManager::Dispose(source);
    } else {
        reportMissingTypedResource(
            "GetBackdrop",
            RType_bitmap, resName);
    }
}

LODFile* ResourceManager::PointToSpriteResource(const char* name)
{
    return findSpriteResource(name);
}

LODFile* ResourceManager::PointToBitmapResource(const char* name)
{
    return findBitmapResource(name);
}

// Complete walks the context's bitmap archive indices until it finds the
// entry. The walk never tests the count nextArchive returns.
int ResourceManager::GetBitmapResourceSize(const char* name)
{
    TResourceArchiveContext& context =
        g_resourceArchiveContexts[g_installedGameContext];
    int remaining = context.m_bitmaps.m_count;
    const int* archive = context.m_bitmaps.m_indices;

    for (;;) {
        LODEntry* entry = g_resourceLodSlots[*archive].m_file.getItemIndex(name);
        if (entry)
            return entry->size;
        nextArchive(archive, remaining);
    }
}

int ResourceManager::ReadFromBitmapResource(LODFile* resource, void* data,
                                             int numBytes)
{
    return resource->read(data, numBytes);
}

void resource::dispose()
{
    if (this) {
        Release();
        if (GetReferenceCount() == 0) {
            ResourceManager::TCacheMap::iterator found =
                g_resourceCache.find(get_Name());
            if (found != g_resourceCache.end()) {
                g_resourceCache.erase(found);
                delete this;
            }
        }
    }
}

// GetNumSeqs consumes resType, and every live frame is released before the
// base cache-removal path.
void CSprite::dispose()
{
    if (this) {
        Release();
        if (GetReferenceCount() == 0) {
            int sequenceCount = GetNumSeqs(get_resType());
            for (int sequence = 0; sequence < sequenceCount; ++sequence) {
                if (IsValidSeq(sequence)) {
                    int frameCount = GetNumFrames(sequence);
                    for (int frame = 0; frame < frameCount; ++frame) {
                        CSpriteFrame* image = GetFrame(sequence, frame);
                        if (image)
                            ResourceManager::Dispose(image);
                    }
                }
            }
            resource::dispose();
        }
    }
}

// The resource cache's own map teardown helper (keyed on TCacheMapKey), and
// the two remaining stringbuf members.

// Campaign stream destructors and EH cleanups call this base destructor.
