#include "resrce.h"
#include <string>
#include "platform.h"
#include "palette.h"

#include <assert.h>
#include <map>
#include <memory>
#include <sstream>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <utility>
#include <vector>

#include "resourcemanager.h"
#include "lodfile.h"
#include "abstractfile.h"
#include "genericresource.h"
#include "font.h"
#include "bitmap24.h"
#include "bitmap16.h"
#include "bitmap816.h"
#include "cspriteframe.h"
#include "resourcemanager_sprite_headers.h"
#include "csprite.h"

// Evidence: The order of the Chinese SoD palette and sprite accessors
// relative to ReadFromResource, Expunge and underflow helps locate
// the precompiled header boundary.
#pragma hdrstop
#include "resourcemanager_archive.h"
#include "autoarrayptr.h"
#include "resourceptr.h"
#include "videogamestate.h"
#include "textresource.h"

namespace ResourceManager {

// Give the resource readers a common input stream for disk files and
// entries selected in a LOD archive. Both adapters are read-only.
//
// Evidence: The map editor's RTTI places both classes in this anonymous
// namespace. Chinese SoD keeps the separate read and write slots at
// 0x7c9964 and 0x7c9974.
namespace {

class t_stdio_file_adapter : public TAbstractFile {
public:
    explicit t_stdio_file_adapter(FILE* value) : m_file(value) {}

    virtual unsigned int read(void* data, unsigned int size);
    virtual unsigned int write(const void*, unsigned int);

    FILE* m_file;
};

class t_lod_file_adapter : public TAbstractFile {
public:
    explicit t_lod_file_adapter(LODFile* value) : m_lodFile(value) {}

    virtual unsigned int read(void* data, unsigned int size);
    virtual unsigned int write(const void*, unsigned int);

    LODFile* m_lodFile;
};

// Cache keys use the first twelve characters of the name. The comparison
// ignores case. Resources of different types share this namespace.
//
// Evidence: The map editor expands the constructor at 0x4db0a4 and calls
// the free operator< at 0x4dafb0. Chinese SoD uses the conversion at
// 0x63f440 in both operator< and Report. The class and free comparison
// fit all 69 relevant jumps, including the map instantiations.
// Dreamcast's older TCacheMapKey uses a member comparison.
class t_resource_name {
public:
    resource::TResourceName name;
    VA(0x0055ac20, 0x20)
    DC_ADDRESS(0x122bd0, 0x28)
    OD_ADDRESS(0x63f5c0, 0x31)
    DC_LOC(121, 1)
    t_resource_name(const char* n)
    {
        strncpy(name, n, sizeof(name) - 1);
        name[sizeof(name) - 1] = 0;
    }
    operator const char*() const { return name; }
};

bool __cdecl operator<(const t_resource_name& x, const t_resource_name& y);

typedef std::map<t_resource_name, resource*> TCacheMap;
SIZE(t_resource_name, 13);
SIZE(TCacheMap, 16);

resource* get_from_cache(const char* name);
void add_to_cache(resource* r);
TGenericResource* find_and_load_generic_resource(const char* name);
TGenericResource* load_generic_resource(const char* name, TAbstractFile& stream,
                                        int fileSize);
Bitmap16Bit* find_and_load_bitmap16(const char* name);
TPalette16* find_and_load_palette(const char* name);
TPalette16* load_palette(const char* name, TAbstractFile& stream);
TPalette24* load_palette24(const char* name, TAbstractFile& stream);
font* find_and_load_font(const char* name);
font* load_font(const char* name, TAbstractFile& stream, int fileSize);
TTextResource* find_and_load_text(const char* name);
TTextResource* load_text(const char* name, TAbstractFile& stream,
                         int fileSize);

TSpreadsheetResource* find_and_load_spreadsheet(const char* name);
TSpreadsheetResource* load_spreadsheet(const char* name,
                                       TAbstractFile& stream,
                                       int fileSize);

}  // namespace

}

VA(0x005590f0, 0x1D)  // stdio adapter vtable slot 1
unsigned int ResourceManager::t_stdio_file_adapter::read(void* data, unsigned int size)
{
    return fread(data, 1, size, m_file);
}

// Evidence: Chinese SoD keeps each adapter's read and write together.
// The two writes share one body in Complete.
VA(0x00559140, 0x5)
unsigned int ResourceManager::t_stdio_file_adapter::write(const void*, unsigned int)
{
    return 0;
}

VA(0x00559110, 0x21)
MAC_ADDRESS(0x151ef4, 0x44)  // LOD adapter vtable slot 1
unsigned int ResourceManager::t_lod_file_adapter::read(void* data, unsigned int size)
{
    return m_lodFile->read(data, size) ? 0 : size;
}

// Evidence: The write follows the LOD read in both editors and on Mac.
// An in-class definition would follow the first use of the adapter.
MAC_ADDRESS(0x151f38, 0x8)  // one Mac vtable names it (1:0x4cc6c), behind the LOD read
unsigned int ResourceManager::t_lod_file_adapter::write(const void*, unsigned int)
{
    return 0;
}

// Evidence: The game and both editors initialize the LOD slots, path,
// sound descriptors, archive profiles and cache in that order. The
// order of the remaining globals places them in the same anonymous
// namespace as the file adapters. Dreamcast gives the name LODPath.
namespace ResourceManager {
namespace {
enum t_lod_id {
    lodBitmap, lodSprite, lodAbBitmap, lodAbSprite,
    lodPatchBitmap, lodPatchSprite, lodAbPatchBitmap, lodAbPatchSprite,
    lodCount
};

// Each archive keeps its file open between resource requests.
//
// Evidence: Chinese SoD 0x63eff0 and 0x63f090 admit t_lod_traits in
// this namespace alongside t_lod_id and the file adapters.
struct t_lod_traits {
    const char* m_archiveName;
    LODFile m_file;

    // Evidence: The in-class constructor appears between the array
    // initializer and its cleanup in the game and both editors.
    VA(0x005591e0, 0x1A)
    OD_ADDRESS(0x63eff0, 0x2b)
    t_lod_traits(const char* name)
        : m_archiveName(name)
    {
    }
};
SIZE(t_lod_traits, 0x190);

DATA(0x0069d870)
t_lod_traits g_resourceLodArchives[lodCount] = {
    DATA_COMPGEN(0x00682ef8, resourceBitmapArchiveName, "h3bitmap.lod"),
    DATA_COMPGEN(0x00682ee8, resourceSpriteArchiveName, "h3sprite.lod"),
    DATA_COMPGEN(0x00682ed8, resourceAbBitmapArchiveName, "h3ab_bmp.lod"),
    DATA_COMPGEN(0x00682ec8, resourceAbSpriteArchiveName, "h3ab_spr.lod"),
    DATA_COMPGEN(0x00682eb8, resourcePBitmapArchiveName, "h3pbitma.lod"),
    DATA_COMPGEN(0x00682ea8, resourcePSpriteArchiveName, "h3psprit.lod"),
    DATA_COMPGEN(0x00682e98, resourceAbPBitmapArchiveName, "h3abp_bm.lod"),
    DATA_COMPGEN(0x00682e88, resourceAbPSpriteArchiveName, "h3abp_sp.lod")
};

VA_COMPGEN(0x00559220, 0x8, IMPLICIT_DTOR, t_lod_traits)
VA_COMPGEN_AT(h3maped, 0x004dad90, 0x8, IMPLICIT_DTOR, t_lod_traits)
VA_COMPGEN_AT(h3ccmped, 0x004442a0, 0x8, IMPLICIT_DTOR, t_lod_traits)
}
}

// Evidence: Mac 0x15221c accesses this file-static object directly.
namespace ResourceManager {
namespace {
DATA(0x0069e4f0) static std::string LODPath;
VA_COMPGEN_AT(h3maped, 0x004dadb0, 0x1d, STATIC_CTOR, LODPath)
VA_COMPGEN_AT(h3ccmped, 0x004442c0, 0x1d, STATIC_CTOR, LODPath)
}
}

DATA(0x00682e7c) HANDLE SoundFileCD = INVALID_HANDLE_VALUE;
// Evidence: Both editors retain this storage without the sound manager.
// Dreamcast has the first two pairs. The game adds the disc copy of
// heroes3.snd in LoadSoundHeaders (0x5984a0).
DATA(0x00682e80) HANDLE SoundFile = INVALID_HANDLE_VALUE;
DATA(0x0069d848) SoundHeaderStruct* SoundHeader;
DATA(0x0069d850) SoundHeaderStruct* SoundHeaderCD;
DATA(0x00682e84) HANDLE g_discSoundFile = INVALID_HANDLE_VALUE;
DATA(0x0069d84c) SoundHeaderStruct* g_discSoundHeaders;
// Evidence: Loki GetSoundFile gives numSound and numSoundCD. The zero
// initializers follow Dreamcast and the three Windows data layouts.
DATA(0x0069e5a4) int numSoundCD = 0;
DATA(0x0069e5a8) int numSound = 0;
DATA(0x0069e5ac) int g_discSoundEntryCount = 0;

namespace ResourceManager {
namespace {

enum t_sound_file_id {
    soundDisc, soundInstalled, soundExpansion, soundFileCount
};

// LoadSoundHeaders fills these variables after the table is built.
// Keep references so future lookups see the new directories and handles.
//
// Evidence: Chinese SoD 0x63f250 passes three addresses. The const
// references fit its jump. The map editor expands it at 0x4dae40.
struct t_sound_file_traits {
    t_sound_file_traits(SoundHeaderStruct* const& sounds, const int& count,
                        HANDLE const& file)
        : m_sounds(sounds), m_count(count), m_file(file)
    {
    }

    SoundHeaderStruct* const& m_sounds;
    const int& m_count;
    HANDLE const& m_file;
};
SIZE(t_sound_file_traits, 0x0c);

DATA(0x0069e500)
t_sound_file_traits g_soundHeaderDescriptors[soundFileCount] = {
    t_sound_file_traits(g_discSoundHeaders, g_discSoundEntryCount,
                        g_discSoundFile),
    t_sound_file_traits(SoundHeader, numSound, SoundFile),
    t_sound_file_traits(SoundHeaderCD, numSoundCD, SoundFileCD)
};
VA_COMPGEN_AT(h3maped, 0x004dae40, 0x61, STATIC_CTOR, g_soundHeaderDescriptors)
VA_COMPGEN_AT(h3ccmped, 0x00444350, 0x61, STATIC_CTOR, g_soundHeaderDescriptors)

// Search from left to right and use the first matching name.
//
//     Installed game     Sprites and bitmaps       Sound
//     RoE                Patch > Base              Installed > Disc
//     AB                 AB patch > AB > Base      AB > Installed > Disc
//     SoD                Base                      Installed > Disc
//     Complete           Base > AB                 Installed > Disc
DATA(0x00641028) const t_lod_id g_roeSpriteArchives[2] = { lodPatchSprite, lodSprite };
DATA(0x00641030) const t_lod_id g_roeBitmapArchives[2] = { lodPatchBitmap, lodBitmap };
DATA(0x00641038) const t_sound_file_id g_roeSoundArchives[2] = { soundInstalled, soundDisc };
DATA(0x00641040) const t_lod_id g_abSpriteArchives[3] = { lodAbPatchSprite, lodAbSprite, lodSprite };
DATA(0x0064104c) const t_lod_id g_abBitmapArchives[3] = { lodAbPatchBitmap, lodAbBitmap, lodBitmap };
DATA(0x00641058) const t_sound_file_id g_abSoundArchives[3] = { soundExpansion, soundInstalled, soundDisc };
DATA(0x00641064) const t_lod_id g_sodSpriteArchives[1] = { lodSprite };
DATA(0x00641068) const t_lod_id g_sodBitmapArchives[1] = { lodBitmap };
DATA(0x0064106c) const t_sound_file_id g_sodSoundArchives[2] = { soundInstalled, soundDisc };
DATA(0x00641074) const t_lod_id g_completeSpriteArchives[2] = { lodSprite, lodAbSprite };
DATA(0x0064107c) const t_lod_id g_completeBitmapArchives[2] = { lodBitmap, lodAbBitmap };
DATA(0x00641084) const t_sound_file_id g_completeSoundArchives[2] = { soundInstalled, soundDisc };

// g_installedGameContext selects the row. The first two lists index
// the LOD archives. The sound list indexes the sound descriptors.
//
// Evidence: Chinese SoD 0x63f3a0 writes the six members in order.
// The map editor expands the constructor at 0x4daec0.
struct TResourceArchiveContext {
    TResourceArchiveContext(int spriteCount, const t_lod_id* sprites,
                            int bitmapCount, const t_lod_id* bitmaps,
                            int soundCount, const t_sound_file_id* sounds)
        : m_spriteCount(spriteCount), m_sprites(sprites),
          m_bitmapCount(bitmapCount), m_bitmaps(bitmaps),
          m_soundCount(soundCount), m_sounds(sounds)
    {
    }

    int m_spriteCount;
    const t_lod_id* m_sprites;
    int m_bitmapCount;
    const t_lod_id* m_bitmaps;
    int m_soundCount;
    const t_sound_file_id* m_sounds;
};
SIZE(TResourceArchiveContext, 0x18);

DATA(0x0069e538)
TResourceArchiveContext g_resourceArchiveProfiles[4] = {
    TResourceArchiveContext(2, g_roeSpriteArchives, 2, g_roeBitmapArchives,
                           2, g_roeSoundArchives),
    TResourceArchiveContext(3, g_abSpriteArchives, 3, g_abBitmapArchives,
                           3, g_abSoundArchives),
    TResourceArchiveContext(1, g_sodSpriteArchives, 1, g_sodBitmapArchives,
                           2, g_sodSoundArchives),
    TResourceArchiveContext(2, g_completeSpriteArchives, 2, g_completeBitmapArchives,
                           2, g_completeSoundArchives)
};

VA_COMPGEN(0x00559150, 0x84, STATIC_CTOR, g_resourceLodArchives)
VA_COMPGEN(0x00559200, 0x17, STATIC_DTOR, g_resourceLodArchives)
VA_COMPGEN(0x00559320, 0xD1, STATIC_CTOR, g_resourceArchiveProfiles)
}
}

namespace ResourceManager {
namespace {
// Evidence: Dreamcast calls this ResourceManager::TCacheMapKey::operator<.
// The map editor keeps this comparison between the archive table
// initializers and the cache initializer at 0x4dafb0.
DC_ADDRESS(0x122bf8, 0x1c)
DC_LOC(126, 2)
bool __cdecl operator<(const t_resource_name& x, const t_resource_name& y)
{
    return stricmp(x, y) < 0;
}
}
}

namespace ResourceManager {
namespace {
DATA(0x0069e528)
ResourceManager::TCacheMap g_resourceCacheMap;
VA_COMPGEN_AT(h3maped, 0x004dafe0, 0x17, STATIC_CTOR, g_resourceCacheMap)
VA_COMPGEN_AT(h3ccmped, 0x004444f0, 0x17, STATIC_CTOR, g_resourceCacheMap)
}
}

VA_COMPGEN(0x00559440, 0x6E, IMPLICIT_DTOR, map)

// A cache hit gives the caller another reference to the resource.
//
// Evidence: Dreamcast has GetFromCache and AddToCache. The private
// get_from_cache and add_to_cache fit both Chinese SoD jumps.
// Mac 0x152194 and 0x1521d0 use a hash table.
namespace ResourceManager {
namespace {
DC_ADDRESS(0x122928, 0x5c)
MAC_ADDRESS(0x152194, 0x3c)
DC_LOC(2377, 17)
resource* get_from_cache(const char* name)
{
    TCacheMap::iterator i = g_resourceCacheMap.find(name);
    if (i == g_resourceCacheMap.end())
        return NULL;
    resource* value = i->second;
    value->AddRef();
    return value;
}

// The first reference goes to the caller. Dispose removes the cache
// entry when the last caller gives up its reference.
VA(0x005594b0, 0x40)
DC_ADDRESS(0x122984, 0x72)
MAC_ADDRESS(0x1521d0, 0x40)
OD_ADDRESS(0x63f600, 0x52)
DC_LOC(2397, 5)
void add_to_cache(resource* r)
{
    assert(*r->get_Name() != 0);
    g_resourceCacheMap.insert(std::make_pair(r->get_Name(), r));
    r->AddRef();
}

// Evidence: Mac and both editors place this helper before the searches.
// Chinese SoD 0x63f670 accepts t_lod_id at jump 3075 and excludes int.
MAC_ADDRESS(0x152210, 0x70)
bool open_lod(t_lod_id archiveIndex)
{
    const char* archiveName = g_resourceLodArchives[archiveIndex].m_archiveName;
    LODFile* file = &g_resourceLodArchives[archiveIndex].m_file;
    bool opened = file->open((LODPath + archiveName).c_str(), 0) == 0;
    return opened;
}

// All search lists contain at least one entry. Step to the next archive
// if any remain.
//
// Evidence: Chinese SoD expands this operation in both lookup functions,
// both Open loops, load_sample_data and GetBitmapResourceSize.
#define NEXT_ARCHIVE(archive, remaining) (++(archive), --(remaining) > 0)

// The PointTo functions leave the file ready to read the selected entry.
//
// Evidence: Chinese SoD 0x63f740 and 0x63f7e0 retain both helpers.
MAC_ADDRESS(0x1522ec, 0x88)
LODFile* lookup_sprite_resource(const char* name)
{
    TResourceArchiveContext& context =
        g_resourceArchiveProfiles[g_installedGameContext];
    unsigned int remaining = context.m_spriteCount;
    const t_lod_id* archive = context.m_sprites;
    do {
        LODFile* file = &g_resourceLodArchives[*archive].m_file;
        if (file->pointAt(name))
            return file;
    } while (NEXT_ARCHIVE(archive, remaining));

    return NULL;
}

MAC_ADDRESS(0x152374, 0x88)
LODFile* lookup_bitmap_resource(const char* name)
{
    TResourceArchiveContext& context =
        g_resourceArchiveProfiles[g_installedGameContext];
    unsigned int remaining = context.m_bitmapCount;
    const t_lod_id* archive = context.m_bitmaps;
    do {
        LODFile* file = &g_resourceLodArchives[*archive].m_file;
        if (file->pointAt(name))
            return file;
    } while (NEXT_ARCHIVE(archive, remaining));

    return NULL;
}
}
}

VA_COMPGEN(0x005594f0, 0x14, VBASE_DTOR, basic_ostringstream)

// SetPixelFormat computes a bit count and shift for each channel.
//
// Evidence: Loki's map editor exports all nine names in ResourceManager.
namespace ResourceManager {
DATA(0x0069e598) unsigned long RedMask;
// Evidence: BlueBits and GreenMask share a bucket. Both Windows and
// Dreamcast allocate GreenMask first.
DATA(0x0069e5a0) int BlueBits;
DATA(0x0069e59c) unsigned long GreenMask;
DATA(0x0069d858) unsigned long BlueMask;
DATA(0x0069d868) int RedShift;
DATA(0x0069d860) int RedBits;
DATA(0x0069d864) int GreenShift;
DATA(0x0069d854) int GreenBits;
DATA(0x0069d85c) int BlueShift;
// The adventure map's graphics cheat also applies to newly loaded art.
DATA(0x0069e5b0) bool SaturatedGraphicsEasterEgg = false;
}

namespace ResourceManager {
namespace {
// Evidence: All three reporters call this helper at Chinese SoD 0x63f880.
void report_missing_resource(const char* caller, const char* typeName,
                             const char* resourceName)
{
    std::ostringstream message;
    message
        << DATA_COMPGEN(0x00682f18, sampleErrorPrefix,
                        "ResourceManager::")
        << caller
        << DATA_COMPGEN(0x00682f2c, missingResourcePrefix,
                        " could not find the \"")
        << typeName
        << DATA_COMPGEN(0x00682f44, missingResourceMiddle, "\" resource \"")
        << resourceName
        << DATA_COMPGEN(0x00682f54, missingResourceSuffix, "\".");
    MessageBoxA(
        GetForegroundWindow(), message.str().c_str(),
        DATA_COMPGEN(0x00682f08, resourceManagerCaption,
                     "ResourceManager"),
        MB_OK);
}

// Report unknown bitmap archive types by their hexadecimal code.
VA(0x00559510, 0x4C1)  // caller ABI + retail type-name jump table/message graph
OD_ADDRESS(0x63fa20, 0x29b)
void report_missing_bitmap_resource(const char* caller,
                                    EResourceType resourceType,
                                    const char* resourceName)
{
    std::string typeName;
    switch (resourceType) {
    case RType_null:
        typeName = DATA_COMPGEN(0x00682fc8, nullResourceType, "null");
        break;
    case RType_data:
        typeName = DATA_COMPGEN(0x00682fc0, dataResourceType, "data");
        break;
    case RType_text:
        typeName = DATA_COMPGEN(0x00682fb8, textResourceType, "text");
        break;
    case RType_bitmap:
        typeName = DATA_COMPGEN(0x00682fb0, bitmap8ResourceType, "bitmap8");
        break;
    case RType_bitmap24:
        typeName = DATA_COMPGEN(0x00682fa4, bitmap24ResourceType, "bitmap24");
        break;
    case RType_bitmap16:
        typeName = DATA_COMPGEN(0x00682f98, bitmap16ResourceType, "bitmap16");
        break;
    case RType_bitmap565:
        typeName = DATA_COMPGEN(0x00682f8c, bitmap565ResourceType, "bitmap565");
        break;
    case RType_bitmap555:
        typeName = DATA_COMPGEN(0x00682f80, bitmap555ResourceType, "bitmap555");
        break;
    case RType_bitmap1555:
        typeName = DATA_COMPGEN(0x00682f74, bitmap1555ResourceType,
                                     "bitmap1555");
        break;
    case RType_midi:
        typeName = DATA_COMPGEN(0x00682f6c, midiResourceType, "midi");
        break;
    case RType_font:
        typeName = DATA_COMPGEN(0x00682f64, fontResourceType, "font");
        break;
    case RType_palette:
        typeName = DATA_COMPGEN(0x00682f5c, paletteResourceType, "palette");
        break;
    default: {
        std::ostringstream numericType;
        numericType
            << DATA_COMPGEN(0x00682f58, resourceTypeHexPrefix, "0x")
            << std::hex << resourceType;
        typeName = numericType.str();
        break;
    }
    }

    report_missing_resource(caller, typeName.c_str(), resourceName);
}

// Sprite archives have their own set of type names.
VA(0x005599e0, 0x448)  // anchor-caller + retail type-name jump table
OD_ADDRESS(0x63fd70, 0x23b)
void report_missing_sprite_resource(const char* caller,
                                    EResourceType resourceType,
                                    const char* resourceName)
{
    std::string typeName;
    switch (resourceType) {
    case RType_sprite:
        typeName = DATA_COMPGEN(0x0067555c, spriteResourceType, "sprite");
        break;
    case RType_spritedef:
        typeName = DATA_COMPGEN(
            0x00682ff4, spriteDefinitionResourceType, "spritedef");
        break;
    case RType_creature:
        typeName = DATA_COMPGEN(0x00675550, creatureResourceType, "creature");
        break;
    case RType_advobj:
        typeName = DATA_COMPGEN(
            0x00675548, adventureObjectResourceType, "advobj");
        break;
    case RType_hero:
        typeName = DATA_COMPGEN(0x00675540, heroResourceType, "hero");
        break;
    case RType_tileset:
        typeName = DATA_COMPGEN(0x00675538, tilesetResourceType, "tileset");
        break;
    case RType_pointer:
        typeName = DATA_COMPGEN(0x00675530, pointerResourceType, "pointer");
        break;
    case RType_interface:
        typeName = DATA_COMPGEN(0x00675524, interfaceResourceType, "interface");
        break;
    case RType_spriteframe:
        typeName = DATA_COMPGEN(0x00682fe4, spriteFrameResourceType,
                                     "sprite frame");
        break;
    case RType_combat_hero:
        typeName = DATA_COMPGEN(0x00682fd8, combatHeroResourceType,
                                     "combat hero");
        break;
    case RType_advmask:
        typeName = DATA_COMPGEN(0x00682fd0, adventureMaskResourceType,
                                     "advmask");
        break;
    default: {
        std::ostringstream numericType;
        numericType
            << DATA_COMPGEN(0x00682f58, resourceTypeHexPrefix, "0x")
            << std::hex << resourceType;
        typeName = numericType.str();
        break;
    }
    }

    report_missing_resource(caller, typeName.c_str(), resourceName);
}
}
}

// When the display format changes, reload 16-bit pictures and palettes.
// Indexed images already have RGB colors to convert to the new format.
VA(0x00559e30, 0x1E5)
DC_ADDRESS(0x1213a0, 0x182)
MAC_ADDRESS(0x1523fc, 0x1f4)
OD_ADDRESS(0x640040, 0x253)
DC_LOC(158, 59)
void ResourceManager::RemapGraphics()
{
    for (TCacheMap::iterator position = g_resourceCacheMap.begin();
         position != g_resourceCacheMap.end(); ++position) {
        resource* value = position->second;

        switch (value->get_resType()) {
        case RType_bitmap16: {
            Bitmap16Bit* bitmap = static_cast<Bitmap16Bit*>(value);
            std::auto_ptr<Bitmap16Bit> loaded(find_and_load_bitmap16(bitmap->get_Name()));
            if (loaded.get()) {
                loaded->Draw(0, 0, loaded->GetWidth(), loaded->GetHeight(),
                             bitmap, 0, 0, false);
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
            std::auto_ptr<TPalette16> palette(find_and_load_palette(
                DATA_COMPGEN(0x0067f780, resourceGamePaletteName,
                             "game.pal")));
            if (palette.get())
                static_cast<font*>(value)->SetPalette(*palette);
            break;
        }

        case RType_palette: {
            std::auto_ptr<TPalette16> loaded(find_and_load_palette(value->get_Name()));
            if (loaded.get())
                memcpy(static_cast<TPalette16*>(value)->Palette,
                       loaded->Palette, sizeof(loaded->Palette));
            break;
        }
        }

    }
}

// Retail bug: The graphics cheat changes the RGB palettes of cached
// sprites and indexed bitmaps in place. Turning it off calls RemapGraphics,
// which converts those same colors again. The boost lasts until reload.
VA(0x0055a020, 0x221)
DC_ADDRESS(0x121524, 0x216)
MAC_ADDRESS(0x152700, 0x224)
OD_ADDRESS(0x640330, 0x299)
DC_LOC(222, 61)
void ResourceManager::SaturateGraphics()
{
    for (TCacheMap::iterator position = g_resourceCacheMap.begin();
         position != g_resourceCacheMap.end(); ++position) {
        resource* value = position->second;

        switch (value->get_resType()) {
        case RType_bitmap16: {
            Bitmap16Bit* bitmap = static_cast<Bitmap16Bit*>(value);
            std::auto_ptr<Bitmap16Bit> loaded(find_and_load_bitmap16(bitmap->get_Name()));
            if (loaded.get()) {
                loaded->Draw(0, 0, loaded->GetWidth(), loaded->GetHeight(),
                             bitmap, 0, 0, false);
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
            static_cast<CSprite*>(value)->GetPalette24().AdjustHSV(
                -1.0f, -1.0f, 1.5f, 1.2f);
            static_cast<CSprite*>(value)->ResetPalette();
            break;

        case RType_bitmap:
            static_cast<Bitmap816*>(value)->GetPalette24().AdjustHSV(
                -1.0f, -1.0f, 1.5f, 1.2f);
            static_cast<Bitmap816*>(value)->ResetPalette();
            break;

        case RType_font: {
            std::auto_ptr<TPalette16> palette(find_and_load_palette("game.pal"));
            if (palette.get())
                static_cast<font*>(value)->SetPalette(*palette);
            break;
        }

        case RType_palette: {
            std::auto_ptr<TPalette16> loaded(find_and_load_palette(value->get_Name()));
            if (loaded.get())
                memcpy(static_cast<TPalette16*>(value)->Palette,
                       loaded->Palette, sizeof(loaded->Palette));
            break;
        }
        }

    }
}

VA_COMPGEN_AT(h3maped, 0x004de4d0, 0x11, STD_CONSTRUCT, t_lod_id)

// Retail bug: the inner handler drains a list of opened archives, but
// neither loop records a successful open. The list always stays empty.
//
// Evidence: Chinese SoD reserves a distinct vector, then calls empty,
// back and pop_back. The jumps for this specialization support t_lod_id.
// The game expands both calls to open_lod, retained at 0x63f670 in
// Chinese SoD and 0x152210 on Mac.
VA(0x0055a250, 0x2F1)
DC_ADDRESS(0x12173c, 0x144)
MAC_ADDRESS(0x152924, 0x210)  // sole retail caller + two flags/error output
OD_ADDRESS(0x640670, 0x210)
DC_LOC(298, 30)
bool ResourceManager::Open(bool open_sprites, bool open_bitmaps,
                           t_open_errors* errorCode)
{
    try {
        std::vector<t_lod_id> openedArchives;
        openedArchives.reserve(lodCount);

        try {
            TResourceArchiveContext* context =
                &g_resourceArchiveProfiles[g_installedGameContext];

            if (open_sprites) {
                unsigned int remaining = context->m_spriteCount;
                const t_lod_id* archive = context->m_sprites;
                do {
                    t_lod_id archiveIndex = *archive;
                    if (!open_lod(archiveIndex)) {
                        if (archiveIndex == lodSprite)
                            throw openErrorRequiredArchive;
                        else
                            throw openErrorGeneric;
                    }
                } while (NEXT_ARCHIVE(archive, remaining));
            }

            if (open_bitmaps) {
                unsigned int remaining = context->m_bitmapCount;
                const t_lod_id* archive = context->m_bitmaps;
                do {
                    t_lod_id archiveIndex = *archive;
                    if (!open_lod(archiveIndex)) {
                        if (archiveIndex == lodBitmap)
                            throw openErrorRequiredArchive;
                        else
                            throw openErrorGeneric;
                    }
                } while (NEXT_ARCHIVE(archive, remaining));
            }

        } catch (...) {
            while (!openedArchives.empty()) {
                t_lod_id archiveIndex = openedArchives.back();
                openedArchives.pop_back();
                g_resourceLodArchives[archiveIndex].m_file.clear();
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

VA(0x0055a550, 0x67)
DC_ADDRESS(0x121880, 0x1c)
MAC_ADDRESS(0x152b9c, 0x60)
OD_ADDRESS(0x640910, 0x43)
DC_LOC(338, 7)
void ResourceManager::Close()
{
    Expunge();

    for (int i = 0; i < lodCount; ++i)
        g_resourceLodArchives[i].m_file.clear();
}

VA(0x0055a5c0, 0xE2)
DC_ADDRESS(0x12189c, 0x26)
MAC_ADDRESS(0x152bfc, 0x3c)
OD_ADDRESS(0x640970, 0x3c)
DC_LOC(357, 7)
void ResourceManager::SetPath(const char* path)
{
#if defined(HOMM3_TARGET_MAC)
    LODPath = path;
#else
    char fullpath[_MAX_PATH + 1];
    _fullpath(fullpath, path, _MAX_PATH);
    LODPath = fullpath;
#endif
}

// A channel starts at the first set bit and spans the rest of the mask.
//
//     RGB 565     rrrrrggggggbbbbb
//     shift          11     5    0
//     bits            5     6    5
VA(0x0055a6b0, 0xEF)
DC_ADDRESS(0x1218c4, 0x168)
MAC_ADDRESS(0x152c38, 0x16c)
OD_ADDRESS(0x6409c0, 0x176)
DC_LOC(374, 54)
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
        ++RedShift;
        red_mask >>= 1;
    }
    RedBits = 0;
    while (red_mask) {
        ++RedBits;
        red_mask >>= 1;
    }

    GreenShift = 0;
    while (!(green_mask & 1) && green_mask) {
        ++GreenShift;
        green_mask >>= 1;
    }
    GreenBits = 0;
    while (green_mask) {
        ++GreenBits;
        green_mask >>= 1;
    }

    BlueShift = 0;
    while (!(blue_mask & 1) && blue_mask) {
        ++BlueShift;
        blue_mask >>= 1;
    }
    BlueBits = 0;
    while (blue_mask) {
        ++BlueBits;
        blue_mask >>= 1;
    }
}

// Dead in retail (never called; SoD 3.1 /Od 0x641030, unconfirmed in Complete):
// Generic data follows the same lookup order as text and pictures.
// GetResource is the only client of TGenericResource.
//
//     Cache miss -> loose file -> bitmap archives -> report failure
//
// Evidence: Chinese SoD retains the reader and loader at 0x640ba0
// and 0x640ca0 before the adapter destructors. Dreamcast and Loki
// have one function that looks up DATA in the bitmap archive.
namespace ResourceManager {
namespace {
TGenericResource* load_generic_resource(const char* name,
                                        TAbstractFile& stream,
                                        int fileSize)
{
    TAutoArrayPtr<char> data(new char[fileSize]);
    stream.read(data.get(), fileSize);
    return new TGenericResource(name, fileSize, data.get());
}

TGenericResource* find_and_load_generic_resource(const char* name)
{
    FILE* file = fopen((LODPath + name).c_str(), "rb");

    if (file) {
        TGenericResource* result;
        try {
            fseek(file, 0, SEEK_END);
            int fileSize = ftell(file);
            fseek(file, 0, SEEK_SET);

            t_stdio_file_adapter stream(file);
            result = load_generic_resource(name, stream, fileSize);
        }
        catch (...) {
            fclose(file);
            throw;
        }
        fclose(file);
        return result;
    }

    LODFile* lodFile = lookup_bitmap_resource(name);

    if (lodFile) {
        LODEntry* entry = lodFile->getItemIndex(name);
        int fileSize = entry->size;
        t_lod_file_adapter stream(lodFile);
        return load_generic_resource(name, stream, fileSize);
    }
    return NULL;
}
}
}

DC_ADDRESS(0x121a2c, 0x9c)
DC_LOC(438, 98)
TGenericResource* ResourceManager::GetResource(const char* name)
{
    TGenericResource* cached = static_cast<TGenericResource*>(get_from_cache(name));
    if (cached)
        return cached;

    TGenericResource* loaded = find_and_load_generic_resource(name);
    if (loaded)
        add_to_cache(loaded);
    else
        report_missing_bitmap_resource("GetResource", RType_data, name);
    return loaded;
}

VA_COMPGEN(0x0055a7a0, 0x21, SCALAR_DELETING_DTOR,
           t_stdio_file_adapter)
VA_COMPGEN(0x0055a7d0, 0x21, SCALAR_DELETING_DTOR,
           t_lod_file_adapter)

// An indexed picture in a LOD uses this layout, even with a .pcx name.
//
//     3 integers           DataSize bytes       256 triples
//     size, width, height | palette indices    | R G B R G B ...
//
// Cache the fallback picture under the requested name.
//
// Evidence: Dreamcast names the anonymous bmpHeader. Chinese SoD places
// it after lodFile. The pixel buffer and palettes expire before insertion.
VA(0x0055a800, 0x41F)
DC_ADDRESS(0x121ac8, 0x194)
MAC_ADDRESS(0x152df8, 0x1d0)  // bitmapBorder::SetImage loader;
OD_ADDRESS(0x6410b0, 0x36e)
DC_LOC(729, 77)
Bitmap816* ResourceManager::GetBitmap816(const char* name)
{
    Bitmap816* result = static_cast<Bitmap816*>(get_from_cache(name));
    if (result)
        return result;

    FILE* file = fopen((LODPath + name).c_str(), "rb");
    if (file) {
        fclose(file);
        result = new Bitmap816(
            name, LODPath.c_str(),
            RedBits, RedShift,
            GreenBits, GreenShift,
            BlueBits, BlueShift);
        if (result)
            add_to_cache(result);
        return result;
    }

    LODFile* lodFile = lookup_bitmap_resource(name);

    if (!lodFile) {
        report_missing_bitmap_resource(
            DATA_COMPGEN(0x00683030, getBitmap816ErrorContext,
                         "GetBitmap816"),
            RType_bitmap, name);

        DATA(0x0064108c) static const char fallbackName[] = "default.pcx";
        lodFile = lookup_bitmap_resource(fallbackName);

        if (!lodFile) {
            report_missing_bitmap_resource(
                DATA_COMPGEN(0x00683030, getBitmap816ErrorContext,
                             "GetBitmap816"),
                RType_bitmap, fallbackName);
            return NULL;
        }
    }

    struct {
        int DataSize;
        int Width;
        int Height;
    } bmpHeader;
    lodFile->read(&bmpHeader, sizeof(bmpHeader));

    {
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
            palette16, bmpHeader.DataSize);
        if (result)
            result->SetPalette(palette24);
    }

    if (result)
        add_to_cache(result);

    return result;
}

// A 24-bit picture stores three bytes per pixel with no palette.
//
// Evidence: Loki 0x0818ed60 places this getter between GetBitmap816
// and GetBitmap16. The fallback name has the same position in Windows.
Bitmap24Bit* ResourceManager::GetBitmap24(const char* name)
{
    Bitmap24Bit* result = static_cast<Bitmap24Bit*>(get_from_cache(name));
    if (result)
        return result;

    FILE* file = fopen((LODPath + name).c_str(), "rb");
    if (file) {
        fclose(file);
        result = new Bitmap24Bit(name, LODPath.c_str());
        if (result)
            add_to_cache(result);
        return result;
    } else {
        LODFile* lodFile = lookup_bitmap_resource(name);
        if (!lodFile) {
            report_missing_bitmap_resource("GetBitmap24", RType_bitmap24, name);
            DATA(0x00641098) static const char fallbackName[] = "dfault24.pcx";
            lodFile = lookup_bitmap_resource(fallbackName);
            if (!lodFile) {
                // Evidence: Chinese SoD reports the missing fallback here.
                // Loki repeats the original name.
                report_missing_bitmap_resource("GetBitmap24", RType_bitmap24, fallbackName);
                return NULL;
            }
        }

        struct {
            int DataSize;
            int Width;
            int Height;
        } bmpHeader;
        lodFile->read(&bmpHeader, sizeof(bmpHeader));
        TAutoArrayPtr<unsigned char> data(new unsigned char[bmpHeader.DataSize]);
        lodFile->read(data.get(), bmpHeader.DataSize);
        result = new Bitmap24Bit(name, bmpHeader.Width, bmpHeader.Height,
                                 data.get(), bmpHeader.DataSize);
    }
    if (result)
        add_to_cache(result);
    return result;
}

namespace ResourceManager {
namespace {
// Convert a 24-bit picture to display colors only after adjusting it.
VA(0x0055ac40, 0x388)
MAC_ADDRESS(0x152fc8, 0x1b4)
OD_ADDRESS(0x6417c0, 0x3e5)
Bitmap16Bit* find_and_load_bitmap16(const char* name)
{
    Bitmap16Bit* result;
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
        LODFile* lodFile = lookup_bitmap_resource(name);

        if (!lodFile) {
            report_missing_bitmap_resource(
                DATA_COMPGEN(0x00683040, loadBitmap16ErrorContext,
                             "GetBitmap16"),
                RType_bitmap16, name);

            DATA(0x006410a8) static const char fallbackName[] = "dfault24.pcx";
            lodFile = lookup_bitmap_resource(fallbackName);

            if (!lodFile) {
                report_missing_bitmap_resource(
                    DATA_COMPGEN(0x00683040, loadBitmap16ErrorContext,
                                 "GetBitmap16"),
                    RType_bitmap16, fallbackName);
                return NULL;
            }
        }

        struct {
            int DataSize;
            int Width;
            int Height;
        } bmpHeader;
        lodFile->read(&bmpHeader, sizeof(bmpHeader));
        TAutoArrayPtr<unsigned char> data(
            new unsigned char[bmpHeader.DataSize]);
        lodFile->read(data.get(), bmpHeader.DataSize);

        std::auto_ptr<Bitmap24Bit> source(new Bitmap24Bit(
            name, bmpHeader.Width, bmpHeader.Height, data.get(), bmpHeader.DataSize));
        if (SaturatedGraphicsEasterEgg)
            source->AdjustHSV(-1.0f, -1.0f, 1.5f, 1.2f);

        result = new Bitmap16Bit(
            name, source->GetWidth(), source->GetHeight());
        source->Draw(0, 0, source->GetWidth(), source->GetHeight(),
                     result, 0, 0);
        return result;
    }
}
}
}

// Evidence: Chinese SoD keeps one result for the cache lookup and
// the load. Windows always consults the cache.
VA(0x0055afd0, 0x8A)
MAC_ADDRESS(0x153204, 0x54)
OD_ADDRESS(0x641ca0, 0x4e)
Bitmap16Bit* ResourceManager::GetBitmap16(const char* name)
{
    Bitmap16Bit* result = static_cast<Bitmap16Bit*>(get_from_cache(name));
    if (result)
        return result;

    result = find_and_load_bitmap16(name);
    if (result)
        add_to_cache(result);
    return result;
}

// Skip the RIFF palette header. Each entry has four bytes.
// The conversion uses the first three and drops the flags byte.
//
//     byte 0          12           24               1048
//          RIFF PAL   data header  R G B f ...      extra chunks
//
// Evidence: Mac keeps this reader before find_and_load_palette.
// Game.pal and Players.pal both carry 256 entries and an offl chunk.
namespace ResourceManager {
namespace {
MAC_ADDRESS(0x153258, 0x104)
TPalette16* load_palette(const char* name, TAbstractFile& stream)
{
    char header[24];
    TRGBA rgba[PALETTE_COLOR_COUNT];
    stream.read(header, sizeof(header));
    stream.read(rgba, sizeof(rgba));
    TPalette24 palette24(rgba);
    if (ResourceManager::SaturatedGraphicsEasterEgg)
        palette24.AdjustHSV(-1.0f, -1.0f, 1.5f, 1.2f);
    return new TPalette16(name, palette24,
        RedBits, RedShift,
        GreenBits, GreenShift,
        BlueBits, BlueShift);
}

VA(0x0055b060, 0x377)
MAC_ADDRESS(0x15335c, 0x84)  // public GetPalette callee + retail conversion tuple
OD_ADDRESS(0x641eb0, 0x188)
TPalette16* find_and_load_palette(const char* name)
{
    FILE* file = fopen((LODPath + name).c_str(), "rb");

    if (file) {
        TPalette16* result;
        try {
            t_stdio_file_adapter stream(file);
            result = load_palette(name, stream);
        }
        catch (...) {
            fclose(file);
            throw;
        }
        fclose(file);
        return result;
    }

    LODFile* lodFile = lookup_bitmap_resource(name);

    if (!lodFile) {
        report_missing_bitmap_resource(
            DATA_COMPGEN(0x0068304c, loadPaletteErrorContext,
                         "GetPalette"),
            RType_palette, name);

        DATA(0x006410b8) static const char fallbackName[] = "default.pal";
        lodFile = lookup_bitmap_resource(fallbackName);

        if (!lodFile) {
            report_missing_bitmap_resource(
                DATA_COMPGEN(0x0068304c, loadPaletteErrorContext,
                             "GetPalette"),
                RType_palette, fallbackName);
            return NULL;
        }
    }

    t_lod_file_adapter stream(lodFile);
    return load_palette(name, stream);
}
}
}

// Evidence: Dreamcast has an extra ignore_cache argument.
VA(0x0055b3e0, 0x8A)
DC_ADDRESS(0x121d90, 0x138)
MAC_ADDRESS(0x1533e0, 0x54)  // dc public GetPalette + retail getter family
OD_ADDRESS(0x6420a0, 0x4e)
DC_LOC(1027, 97)
TPalette16* ResourceManager::GetPalette(const char* name)
{
    TPalette16* result = static_cast<TPalette16*>(get_from_cache(name));
    if (result)
        return result;

    result = find_and_load_palette(name);
    if (result)
        add_to_cache(result);
    return result;
}

// Evidence: Mac 0x153434 reads the header and entries itself.
// The first parameter is unused.
namespace ResourceManager {
namespace {
MAC_ADDRESS(0x153434, 0xa8)
TPalette24* load_palette24(const char* name, TAbstractFile& stream)
{
    char header[24];
    TRGBA rgba[PALETTE_COLOR_COUNT];
    stream.read(header, sizeof(header));
    stream.read(rgba, sizeof(rgba));

    TPalette24* result = new TPalette24(rgba);
    if (ResourceManager::SaturatedGraphicsEasterEgg)
        result->AdjustHSV(-1.0f, -1.0f, 1.5f, 1.2f);
    return result;
}
}
}

// Each request for the full RGB palette returns a separate copy.
// GetPalette can cache the 16-bit version under the same name.
//
// Evidence: Mac reads from the archive only. Windows tries a loose
// file first. Both use load_palette24.
VA(0x0055b470, 0x2D1)
DC_ADDRESS(0x121ec8, 0xe4)
MAC_ADDRESS(0x1534dc, 0x84)  // dc/hd public identity + retail palette-file shape
DC_LOC(1133, 75)
TPalette24* ResourceManager::GetPalette24(const char* name)
{
    FILE* file = fopen((LODPath + name).c_str(), "rb");
    if (file) {
        TPalette24* result;
        try {
            t_stdio_file_adapter stream(file);
            result = load_palette24(name, stream);
        }
        catch (...) {
            fclose(file);
            throw;
        }
        fclose(file);
        return result;
    }

    LODFile* lodFile = lookup_bitmap_resource(name);

    if (!lodFile) {
        report_missing_bitmap_resource(
            DATA_COMPGEN(0x0068304c, loadPaletteErrorContext, "GetPalette"),
            RType_palette, name);

        DATA(0x006410c4) static const char fallbackName[] = "default.pal";
        lodFile = lookup_bitmap_resource(fallbackName);

        if (!lodFile) {
            report_missing_bitmap_resource(
                DATA_COMPGEN(0x0068304c, loadPaletteErrorContext,
                             "GetPalette"),
                RType_palette, fallbackName);
            return NULL;
        }
    }

    t_lod_file_adapter stream(lodFile);
    return load_palette24(name, stream);
}

// Evidence: Dreamcast's GetFont has a TFontSpec local and calls
// font::SetPalette by reference. Chinese SoD accesses the palette
// through auto_ptr::operator-> at 0x6465b0.
namespace ResourceManager {
namespace {
VA(0x0055b750, 0x17A)
MAC_ADDRESS(0x153560, 0x260)
OD_ADDRESS(0x642430, 0x202)
font* load_font(const char* name, TAbstractFile& stream, int fileSize)
{
    font::TFontSpec fs;
    stream.read(&fs, sizeof(fs));

    int dataSize = fileSize - sizeof(fs);
    TAutoArrayPtr<unsigned char> data(new unsigned char[dataSize]);
    stream.read(data.get(), dataSize);

    std::auto_ptr<font> result(
        new font(name, fs, dataSize, data.get()));
    // The font copied the glyphs. Free the temporary buffer before
    // loading the palette.
    data = TAutoArrayPtr<unsigned char>(NULL);

    TPalette16* palette = GetPalette("game.pal");
    if (palette) {
        try {
            result->SetPalette(*palette);
        }
        catch (...) {
            palette->Dispose();
            throw;
        }
        palette->Dispose();
    }

    return result.release();
}

// Retail bug: If the requested font is missing and default.fnt exists,
// the size lookup still uses the missing name and dereferences a null
// directory entry.
//
// Evidence: Mac 0x1538a8 also retains the original name. Neither US
// Platinum bitmap archive includes default.fnt.
VA(0x0055b8d0, 0x229)
MAC_ADDRESS(0x1538a8, 0x9c)
OD_ADDRESS(0x6426c0, 0x1db)
font* find_and_load_font(const char* name)
{
    FILE* file = fopen((LODPath + name).c_str(), "rb");

    if (file) {
        font* result;
        try {
            fseek(file, 0, SEEK_END);
            int fileSize = ftell(file);
            fseek(file, 0, SEEK_SET);

            t_stdio_file_adapter stream(file);
            result = load_font(name, stream, fileSize);
        }
        catch (...) {
            fclose(file);
            throw;
        }
        fclose(file);
        return result;
    }

    LODFile* lodFile = lookup_bitmap_resource(name);

    if (!lodFile) {
        report_missing_bitmap_resource(
            DATA_COMPGEN(0x00683058, loadFontErrorContext, "GetFont"),
            RType_font, name);

        DATA(0x006410d0) static const char fallbackName[] = "default.fnt";
        lodFile = lookup_bitmap_resource(fallbackName);

        if (!lodFile) {
            report_missing_bitmap_resource(
                DATA_COMPGEN(0x00683058, loadFontErrorContext, "GetFont"),
                RType_font, fallbackName);
            return NULL;
        }
    }

    LODEntry* entry = lodFile->getItemIndex(name);
    int fileSize = entry->size;
    t_lod_file_adapter stream(lodFile);
    return load_font(name, stream, fileSize);
}
}
}

VA(0x0055bb00, 0x8A)
DC_ADDRESS(0x121fac, 0xe0)
MAC_ADDRESS(0x153944, 0x54)
OD_ADDRESS(0x642920, 0x4e)
DC_LOC(1221, 125)
font* ResourceManager::GetFont(const char* name)
{
    font* result = static_cast<font*>(get_from_cache(name));
    if (result)
        return result;

    result = find_and_load_font(name);
    if (result)
        add_to_cache(result);
    return result;
}

namespace ResourceManager {
namespace {
MAC_ADDRESS(0x153998, 0xb4)
TTextResource* load_text(const char* name, TAbstractFile& stream,
                         int fileSize)
{
    TAutoArrayPtr<char> data(new char[fileSize]);
    stream.read(data.get(), fileSize);
    return new TTextResource(name, fileSize, data.get());
}

VA(0x0055bb90, 0x240)
MAC_ADDRESS(0x153a4c, 0x8c)
OD_ADDRESS(0x642a90, 0x1b1)
TTextResource* find_and_load_text(const char* name)
{
    FILE* file = fopen(
        (LODPath + name).c_str(),
        DATA_COMPGEN(0x00677d6c, resourceReadMode, "rb"));

    if (file) {
        TTextResource* result;
        try {
            fseek(file, 0, SEEK_END);
            int fileSize = ftell(file);
            fseek(file, 0, SEEK_SET);

            t_stdio_file_adapter stream(file);
            result = load_text(name, stream, fileSize);
        }
        catch (...) {
            fclose(file);
            throw;
        }
        fclose(file);
        return result;
    }

    LODFile* lodFile = lookup_bitmap_resource(name);

    if (!lodFile) {
        report_missing_bitmap_resource(
            DATA_COMPGEN(0x00683060, loadTextErrorContext, "GetText"),
            RType_text, name);
        return NULL;
    }

    LODEntry* entry = lodFile->getItemIndex(name);
    int fileSize = entry->size;
    t_lod_file_adapter stream(lodFile);
    return load_text(name, stream, fileSize);
}
}
}

VA(0x0055bdd0, 0x8A)
DC_ADDRESS(0x12208c, 0xd8)
MAC_ADDRESS(0x153ad8, 0x54)
OD_ADDRESS(0x642cb0, 0x4e)
DC_LOC(1356, 95)
TTextResource* ResourceManager::GetText(const char* name)
{
    TTextResource* result = static_cast<TTextResource*>(get_from_cache(name));
    if (result)
        return result;

    result = find_and_load_text(name);
    if (result)
        add_to_cache(result);
    return result;
}

namespace ResourceManager {
namespace {
MAC_ADDRESS(0x153b2c, 0xb4)
TSpreadsheetResource* load_spreadsheet(
    const char* name, TAbstractFile& stream, int fileSize)
{
    TAutoArrayPtr<char> data(new char[fileSize]);
    stream.read(data.get(), fileSize);
    return new TSpreadsheetResource(name, fileSize, data.get());
}

VA(0x0055be60, 0x240)
MAC_ADDRESS(0x153be0, 0x8c)
OD_ADDRESS(0x642e20, 0x1b1)
TSpreadsheetResource* find_and_load_spreadsheet(const char* name)
{
    FILE* file = fopen((LODPath + name).c_str(), "rb");

    if (file) {
        TSpreadsheetResource* result;
        try {
            fseek(file, 0, SEEK_END);
            int fileSize = ftell(file);
            fseek(file, 0, SEEK_SET);

            t_stdio_file_adapter stream(file);
            result = load_spreadsheet(name, stream, fileSize);
        }
        catch (...) {
            fclose(file);
            throw;
        }
        fclose(file);
        return result;
    }

    LODFile* lodFile = lookup_bitmap_resource(name);

    if (!lodFile) {
        report_missing_bitmap_resource(
            DATA_COMPGEN(0x00683068, loadSpreadsheetErrorContext,
                         "GetSpreadsheet"),
            RType_text, name);
        return NULL;
    }

    LODEntry* entry = lodFile->getItemIndex(name);
    int fileSize = entry->size;
    t_lod_file_adapter stream(lodFile);
    return load_spreadsheet(name, stream, fileSize);
}
}
}

VA(0x0055c0a0, 0x8A)
DC_ADDRESS(0x122164, 0x98)
MAC_ADDRESS(0x153c6c, 0x54)
OD_ADDRESS(0x643040, 0x4e)
DC_LOC(1461, 96)
TSpreadsheetResource* ResourceManager::GetSpreadsheet(const char* name)
{
    TSpreadsheetResource* result = static_cast<TSpreadsheetResource*>(get_from_cache(name));
    if (result)
        return result;

    result = find_and_load_spreadsheet(name);
    if (result)
        add_to_cache(result);
    return result;
}

namespace ResourceManager {
namespace {
// A sound directory stores the name without its extension. Search the
// active archives in order and take the first match.
//
// Evidence: Dreamcast, Loki and Android retain a four-argument
// GetSoundFile. Chinese SoD 0x6430b0 takes three arguments and updates
// the TAutoArrayPtr at 0x6431de.
VA(0x0055c130, 0x28F)
DC_ADDRESS(0x1221fc, 0xe4)
MAC_ADDRESS(0x153cc0, 0x144)
OD_ADDRESS(0x6430b0, 0x1d4)
DC_LOC(1566, 37)
bool load_sample_data(const char* localName, TAutoArrayPtr<char>& data, int& size)
{
    std::string soundName = localName;
    std::string::size_type extension = soundName.find('.');
    if (extension != std::string::npos)
        soundName.erase(extension);

    TResourceArchiveContext& context =
        g_resourceArchiveProfiles[g_installedGameContext];
    unsigned int remaining = context.m_soundCount;
    const t_sound_file_id* archive = context.m_sounds;

    do {
        t_sound_file_id archiveIndex = *archive;
        t_sound_file_traits& descriptor =
            g_soundHeaderDescriptors[archiveIndex];
        for (int x = 0; x < descriptor.m_count; ++x) {
            if (stricmp(descriptor.m_sounds[x].filename,
                        soundName.c_str()))
                continue;

            SoundHeaderStruct& header = descriptor.m_sounds[x];
            size = header.size;
            data = TAutoArrayPtr<char>(new char[size]);
            SetFilePointer(descriptor.m_file, header.offset, NULL,
                           FILE_BEGIN);
            DWORD bytesRead;
            ReadFile(descriptor.m_file, data.get(), size, &bytesRead, NULL);
            return true;
        }
    } while (NEXT_ARCHIVE(archive, remaining));

    return false;
}

sample* find_and_load_sample(const char* name);

// Evidence: Chinese SoD emits this inline helper just after its only
// caller, ahead of the stream manipulators. An ordinary definition
// would follow them.
inline void report_missing_sound_resource(const char* context, const char* name)
{
    report_missing_resource(
        context, DATA_COMPGEN(0x00683084, sampleResourceKind, "sfx"), name);
}

VA(0x0055c3c0, 0x356)
MAC_ADDRESS(0x153e04, 0x108)  // GetSample callee and default.wav fallback
OD_ADDRESS(0x643300, 0x28d)
sample* find_and_load_sample(const char* name)
{
    FILE* file = fopen(
        (LODPath + name).c_str(),
        DATA_COMPGEN(0x00677d6c, sampleReadMode, "rb"));

    if (file) {
        sample* result;
        try {
            fseek(file, 0, SEEK_END);
            int size = ftell(file);
            fseek(file, 0, SEEK_SET);
            TAutoArrayPtr<char> data(new char[size]);
            fread(data.get(), size, 1, file);
            result = new sample(name, data.get(), size, 0, MILES_MAX_VOLUME, MILES_PLAY_ONCE);
        }
        catch (...) {
            fclose(file);
            throw;
        }
        fclose(file);
        return result;
    }

    TAutoArrayPtr<char> data;
    int size;
    if (!load_sample_data(name, data, size)) {
        report_missing_sound_resource(
            DATA_COMPGEN(0x00683078, getSampleErrorContext, "GetSample"),
            name);
        DATA(0x006410dc) static const char fallbackName[] = "default.wav";
        if (!load_sample_data(fallbackName, data, size)) {
            report_missing_sound_resource(
                DATA_COMPGEN(0x00683078, getSampleErrorContext, "GetSample"),
                fallbackName);
            return NULL;
        }
    }

    return new sample(name, data.get(), size, 0, MILES_MAX_VOLUME, MILES_PLAY_ONCE);
}
}
}

VA(0x0055c720, 0x8A)
DC_ADDRESS(0x1222e0, 0x40)
MAC_ADDRESS(0x153f78, 0x54)
OD_ADDRESS(0x6436f0, 0x4e)
DC_LOC(1606, 86)
sample* ResourceManager::GetSample(const char* name)
{
    sample* result = static_cast<sample*>(get_from_cache(name));
    if (result)
        return result;

    result = find_and_load_sample(name);
    if (result)
        add_to_cache(result);
    return result;
}

// Read all the sequence directories first. Each offset is relative
// to the start of the DEF, but its target depends on the frame layout.
//
//     Cropped frame   offset -> [size, encoding, w, h][crop w,h,x,y][pixels]
//     Compact frame   cursor -> [size, encoding, w, h]
//                     offset -> [pixels]
//
// Frames with the same name share a cache entry, even across sequences.
//
// Evidence: Dreamcast has the same two frame headers in SpriteDataReload
// (0x73bf4). Loki's map editor uses the 13-byte names and offset arrays.
// Chinese SoD declares Sdef ahead of the buffer, sets the cursor before
// the read, saves the result of AddFrame and calls both palette setters.
// Only PowerPC swaps byte order.
VA(0x0055c7b0, 0x743)
VA_AT(h3maped, 0x004dcd20, 0x5e6)
DC_ADDRESS(0x122320, 0x112)
MAC_ADDRESS(0x153fcc, 0x618)  // anchor-caller/body records; wall
OD_ADDRESS(0x643760, 0x931)
DC_LOC(1888, 182)
CSprite* ResourceManager::GetSprite(const char* name)
{
    CSprite* sprite = static_cast<CSprite*>(get_from_cache(name));
    if (sprite)
        return sprite;

    LODFile* lodFile = lookup_sprite_resource(name);

    if (!lodFile) {
#ifdef _WIN32
        report_missing_sprite_resource(
            DATA_COMPGEN(0x00683088, getSpriteErrorContext, "GetSprite"),
            RType_sprite, name);
#endif

        // Dead in retail (never read; SoD 3.1 /Od 0x7c9794, unconfirmed in Complete):
        // This was to be the fallback sprite.
        static const char fallbackName[] = "default.def";
        // Retail bug: The second lookup repeats the original name.
        lodFile = lookup_sprite_resource(name);

        if (!lodFile) {
#ifdef _WIN32
            report_missing_sprite_resource(
                DATA_COMPGEN(0x00683088, getSpriteErrorContext, "GetSprite"),
                RType_sprite, name);
#endif
            return NULL;
        }
    }

    LODEntry* entry = lodFile->getItemIndex(name);
    SpriteDefHeader Sdef;
    unsigned char* fileData = new unsigned char[entry->size];
    unsigned char* definitionPosition = fileData;
    lodFile->read(fileData, entry->size);
    memcpy(&Sdef, definitionPosition, sizeof(Sdef));
    definitionPosition += sizeof(Sdef);
#if defined(__POWERPC__)
    Sdef.type = EResourceType(LITTLE_ENDIAN_LONG(Sdef.type));
    Sdef.width = LITTLE_ENDIAN_LONG(Sdef.width);
    Sdef.height = LITTLE_ENDIAN_LONG(Sdef.height);
    Sdef.numseqs = LITTLE_ENDIAN_LONG(Sdef.numseqs);
#endif

    sprite = new CSprite(
        name, Sdef.type, Sdef.width, Sdef.height);
    if (!sprite)
        return NULL;

    SpriteDataHeader* sequences =
        new SpriteDataHeader[Sdef.numseqs];

    int sequenceIndex;
    for (sequenceIndex = 0;
         sequenceIndex < Sdef.numseqs;
         ++sequenceIndex) {
        memcpy(&sequences[sequenceIndex], definitionPosition, sizeof(SpriteDataHeader));
#if defined(__POWERPC__)
        sequences[sequenceIndex].seqnumber = LITTLE_ENDIAN_LONG(sequences[sequenceIndex].seqnumber);
        sequences[sequenceIndex].numframes = LITTLE_ENDIAN_LONG(sequences[sequenceIndex].numframes);
#endif
        definitionPosition += sizeof(SpriteDataHeader);

        sequences[sequenceIndex].fname =
            new SpriteFrameName[sequences[sequenceIndex].numframes];
        memcpy(sequences[sequenceIndex].fname, definitionPosition,
               sequences[sequenceIndex].numframes * sizeof(SpriteFrameName));
        definitionPosition += sequences[sequenceIndex].numframes * sizeof(SpriteFrameName);

        sequences[sequenceIndex].frameOffsets = new int[sequences[sequenceIndex].numframes];
        memcpy(sequences[sequenceIndex].frameOffsets, definitionPosition,
               sequences[sequenceIndex].numframes * sizeof(int));
        definitionPosition += sequences[sequenceIndex].numframes * sizeof(int);
#if defined(__POWERPC__)
        for (int offsetIndex = 0; offsetIndex < sequences[sequenceIndex].numframes; ++offsetIndex)
            sequences[sequenceIndex].frameOffsets[offsetIndex] =
                LITTLE_ENDIAN_LONG(sequences[sequenceIndex].frameOffsets[offsetIndex]);
#endif
    }

    for (sequenceIndex = 0;
         sequenceIndex < Sdef.numseqs;
         ++sequenceIndex) {
        // Directory position and animation number can differ.
        int sequenceNumber = sequences[sequenceIndex].seqnumber;
        sprite->AllocateSeq(sequenceNumber, sequences[sequenceIndex].numframes);

        for (int frameIndex = 0; frameIndex < sequences[sequenceIndex].numframes;
             ++frameIndex) {
            struct {
                int DataSize;
                int EncodingMethod;
                int Width;
                int Height;
            } sfHdr;
            struct {
                int DataSize;
                int EncodingMethod;
                int Width;
                int Height;
                int CroppedWidth;
                int CroppedHeight;
                int CroppedX;
                int CroppedY;
            } CroppedsfHdr;
            unsigned char* framedata;
            int added;

            if (Sdef.type == RType_sprite ||
                Sdef.type == RType_creature ||
                Sdef.type == RType_advobj ||
                Sdef.type == RType_hero ||
                Sdef.type == RType_interface ||
                Sdef.type == RType_tileset ||
                Sdef.type == RType_pointer ||
                Sdef.type == RType_combat_hero) {
                memcpy(&CroppedsfHdr,
                       fileData + sequences[sequenceIndex].frameOffsets[frameIndex], sizeof(CroppedsfHdr));
#if defined(__POWERPC__)
                CroppedsfHdr.DataSize = LITTLE_ENDIAN_LONG(CroppedsfHdr.DataSize);
                CroppedsfHdr.EncodingMethod = LITTLE_ENDIAN_LONG(CroppedsfHdr.EncodingMethod);
                CroppedsfHdr.Width = LITTLE_ENDIAN_LONG(CroppedsfHdr.Width);
                CroppedsfHdr.Height = LITTLE_ENDIAN_LONG(CroppedsfHdr.Height);
                CroppedsfHdr.CroppedWidth = LITTLE_ENDIAN_LONG(CroppedsfHdr.CroppedWidth);
                CroppedsfHdr.CroppedHeight = LITTLE_ENDIAN_LONG(CroppedsfHdr.CroppedHeight);
                CroppedsfHdr.CroppedX = LITTLE_ENDIAN_LONG(CroppedsfHdr.CroppedX);
                CroppedsfHdr.CroppedY = LITTLE_ENDIAN_LONG(CroppedsfHdr.CroppedY);
#endif
                framedata = new unsigned char[CroppedsfHdr.DataSize];
                memcpy(framedata, fileData + (sequences[sequenceIndex].frameOffsets[frameIndex] + sizeof(CroppedsfHdr)),
                       CroppedsfHdr.DataSize);
            } else {
                memcpy(&sfHdr, definitionPosition,
                       sizeof(sfHdr));
#if defined(__POWERPC__)
                sfHdr.DataSize = LITTLE_ENDIAN_LONG(sfHdr.DataSize);
                sfHdr.EncodingMethod = LITTLE_ENDIAN_LONG(sfHdr.EncodingMethod);
                sfHdr.Width = LITTLE_ENDIAN_LONG(sfHdr.Width);
                sfHdr.Height = LITTLE_ENDIAN_LONG(sfHdr.Height);
#endif
                definitionPosition += sizeof(sfHdr);
                framedata = new unsigned char[sfHdr.DataSize];
                memcpy(framedata,
                       fileData + sequences[sequenceIndex].frameOffsets[frameIndex],
                       sfHdr.DataSize);
            }

            CSpriteFrame* frame = NULL;
            frame = static_cast<CSpriteFrame*>(get_from_cache(
                sequences[sequenceIndex].fname[frameIndex]));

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
                        sequences[sequenceIndex].fname[frameIndex],
                        CroppedsfHdr.Width, CroppedsfHdr.Height,
                        framedata, CroppedsfHdr.DataSize,
                        TEncodingMethod(CroppedsfHdr.EncodingMethod),
                        CroppedsfHdr.CroppedWidth,
                        CroppedsfHdr.CroppedHeight,
                        CroppedsfHdr.CroppedX, CroppedsfHdr.CroppedY);
                } else {
                    // Retail bug: The compact frame uses an uninitialized
                    // encoding from the cropped header. No sprite in the
                    // game's archives has compact frames.
                    frame = new CSpriteFrame(
                        sequences[sequenceIndex].fname[frameIndex],
                        sfHdr.Width, sfHdr.Height,
                        framedata, sfHdr.DataSize,
                        TEncodingMethod(CroppedsfHdr.EncodingMethod));
                }

                add_to_cache(frame);
            }

            added = sprite->AddFrame(sequenceNumber, frame);
            delete[] framedata;
        }
    }

    for (sequenceIndex = 0;
         sequenceIndex < Sdef.numseqs;
         ++sequenceIndex) {
        delete[] sequences[sequenceIndex].fname;
        delete[] sequences[sequenceIndex].frameOffsets;
    }
    delete[] sequences;

    TPalette24 pal24(reinterpret_cast<unsigned char*>(Sdef.pal));
    if (ResourceManager::SaturatedGraphicsEasterEgg)
        pal24.AdjustHSV(-1.0f, -1.0f, 1.5f, 1.2f);

    TPalette16 pal16(
        pal24,
        RedBits, RedShift,
        GreenBits, GreenShift,
        BlueBits, BlueShift);

    sprite->SetPalette(pal16);
    sprite->SetPalette(pal24);

    delete[] fileData;
    add_to_cache(sprite);
    return sprite;
}

VA(0x0055cf00, 0x4B)
DC_ADDRESS(0x122434, 0x4e)
MAC_ADDRESS(0x1545e4, 0x7c)
OD_ADDRESS(0x6442e0, 0x6d)
DC_LOC(2080, 12)
void ResourceManager::GetBackdrop(const char* resName, Bitmap16Bit* destBmap)
{
    Bitmap816* source = GetBitmap816(resName);
    if (source) {
        source->Draw(0, 0, source->GetWidth(), source->GetHeight(),
                     destBmap, 0, 0, false);
        source->Dispose();
    } else {
        report_missing_bitmap_resource(
            DATA_COMPGEN(0x00683094, getBackdropErrorContext, "GetBackdrop"),
            RType_bitmap, resName);
    }
}

// Dead in retail (never called; SoD 3.1 /Od 0x644370, unconfirmed in Complete):
// Draw a 24-bit background. The error message calls it an 8-bit bitmap.
OD_ADDRESS(0x644370, 0x6c)
void ResourceManager::GetBackdrop24(const char* resName, Bitmap16Bit* destBmap)
{
    Bitmap24Bit* source = GetBitmap24(resName);
    if (source) {
        source->Draw(0, 0, source->GetWidth(), source->GetHeight(),
                     destBmap, 0, 0);
        ResourceManager::Dispose(source);
    } else {
        report_missing_bitmap_resource("GetBackdrop24", RType_bitmap, resName);
    }
}

VA(0x0055cf50, 0x83)
DC_ADDRESS(0x122484, 0x16)
MAC_ADDRESS(0x154660, 0x20)
OD_ADDRESS(0x644400, 0x1c)
DC_LOC(2110, 2)
LODFile* ResourceManager::PointToSpriteResource(const char* name)
{
    return lookup_sprite_resource(name);
}

VA(0x0055cfe0, 0x83)
DC_ADDRESS(0x1224b4, 0x16)
MAC_ADDRESS(0x154680, 0x20)  // bitmap-field twin of PointToSpriteResource
OD_ADDRESS(0x644430, 0x1c)
DC_LOC(2120, 2)
LODFile* ResourceManager::PointToBitmapResource(const char* name)
{
    return lookup_bitmap_resource(name);
}

// The caller must first locate the file with PointToBitmapResource, as both
// callers do. The loop ignores the result of NEXT_ARCHIVE, so a missing name
// would take the search past the end of the archive list.
//
// Evidence: Chinese SoD counts down without a test. Complete discards
// the countdown but retains the row address at 0x55d086.
VA(0x0055d070, 0x5C)
DC_ADDRESS(0x1224e4, 0x4c)
MAC_ADDRESS(0x1546a0, 0x88)  // retail archive-list walk + dc/hd name corroboration
OD_ADDRESS(0x644460, 0x7a)
DC_LOC(2130, 2)
int ResourceManager::GetBitmapResourceSize(const char* name)
{
    TResourceArchiveContext& context =
        g_resourceArchiveProfiles[g_installedGameContext];
    int remaining = context.m_bitmapCount;
    const t_lod_id* archive = context.m_bitmaps;

    for (;;) {
        LODFile* file = &g_resourceLodArchives[*archive].m_file;
        LODEntry* entry = file->getItemIndex(name);
        if (entry)
            return entry->size;
        NEXT_ARCHIVE(archive, remaining);
    }
}

VA(0x0055d0d0, 0x11)
DC_ADDRESS(0x1224cc, 0x18)
MAC_ADDRESS(0x154728, 0x20)  // caller-family merge + explicit LOD receiver/ret 4
OD_ADDRESS(0x644500, 0x20)
DC_LOC(2125, 2)
int ResourceManager::ReadFromResource(LODFile* resource, void* data,
                                       int numBytes)
{
    return resource->read(data, numBytes);
}

// Shutdown frees every cached entry regardless of its reference count.
DC_ADDRESS(0x1228ac, 0x7c)
MAC_ADDRESS(0x154748, 0x7c)
DC_LOC(2359, 10)
void ResourceManager::Expunge()
{
    for (TCacheMap::iterator position = g_resourceCacheMap.begin();
         position != g_resourceCacheMap.end(); ++position)
        delete position->second;

    g_resourceCacheMap.clear();
}

// Dead in retail (never called; SoD 3.1 /Od 0x644620, confirmed in Complete):
// Write one line per entry with the key, resource name, type and
// reference count.
//
// Evidence: Chinese SoD keeps the loop and format string. The game's
// file mode literal at 0x6830a0 and the campaign editor's dependency
// on fprintf both point to this function. Dreamcast returns true.
DC_ADDRESS(0x1229f8, 0x68)
OD_ADDRESS(0x644620, 0xcc)
DC_LOC(2404, 18)
bool ResourceManager::Report(const char* filename)
{
    FILE* file = fopen(filename, "w");
    if (!file)
        return false;

    for (TCacheMap::const_iterator position = g_resourceCacheMap.begin();
         position != g_resourceCacheMap.end(); ++position) {
        resource* value = position->second;
        fprintf(file, "%13s: %13s 0x%08x %d\n", static_cast<const char*>(position->first),
                value->get_Name(), value->get_resType(), value->GetReferenceCount());
    }

    fclose(file);
    return true;
}

// Dead in retail (never called; SoD 3.1 /Od 0x644720, unconfirmed in Complete):
// Only the unused cache report reads the count.
//
// Evidence: Chinese SoD places the accessor between Report and Dispose.
OD_ADDRESS(0x644720, 0x19)
inline int resource::GetReferenceCount() const
{
    return ReferenceCount;
}

VA(0x0055d0f0, 0xA1)
MAC_ADDRESS(0x1547c4, 0x78)  // resource vslot 1 + cache-key/lower-bound proof
OD_ADDRESS(0x644740, 0x27a)
void resource::Dispose()
{
    if (!this)
        return;
    int referenceCount = Release();
    if (referenceCount == 0) {
        ResourceManager::TCacheMap::iterator found =
            ResourceManager::g_resourceCacheMap.find(get_Name());
        if (found != ResourceManager::g_resourceCacheMap.end()) {
            ResourceManager::g_resourceCacheMap.erase(found);
            delete this;
        }
        // Dead in retail (debug build only; SoD 3.1 /Od 0x644740,
        // unconfirmed in Complete): the report of a resource missing from
        // the cache.
#ifdef _DEBUG
        else {
            std::ostringstream message;
            message << "ResourceManager::Dispose tried to find '" << get_Name()
                    << "' in the cache and failed.";
            MessageBoxA(GetForegroundWindow(), message.str().c_str(),
                        "ResourceManager", MB_OK);
        }
#endif
    }
    // Dead in retail (debug build only; SoD 3.1 /Od 0x644740, unconfirmed
    // in Complete): the report of a resource the manager does not own.
#ifdef _DEBUG
    else if (referenceCount < 0) {
        std::ostringstream message;
        message << "ResourceManager::Dispose tried to dispose '" << get_Name()
                << "' but this object is not maintained by ResourceManager.";
        MessageBoxA(GetForegroundWindow(), message.str().c_str(),
                    "ResourceManager", MB_OK);
    }
#endif
}

// A sprite holds a reference for each frame in each sequence. Give
// them all back before removing the sprite. Release stops at zero, so
// the base call can still remove the cache entry.
//
// Evidence: Dreamcast has a free function for this operation. Windows
// and Mac have the virtual override.
VA(0x0055d1a0, 0x118)
MAC_ADDRESS(0x15483c, 0x118)
OD_ADDRESS(0x644aa0, 0xca)
void CSprite::Dispose()
{
    if (!this)
        return;
    int referenceCount = Release();
    if (referenceCount == 0) {
        int sequenceCount = GetNumSeqs(get_resType());
        for (int sequence = 0; sequence < sequenceCount; ++sequence) {
            if (IsValidSeq(sequence)) {
                int frameCount = GetNumFrames(sequence);
                for (int frame = 0; frame < frameCount; ++frame) {
                    CSpriteFrame* image = GetFrame(sequence, frame);
                    if (image)
                        image->Dispose();
                }
            }
        }
        resource::Dispose();
    }
}

VA_COMPGEN(0x0055D2C0, 0xBE, CLASS_CTOR, map)

VA_COMPGEN(0x0055d380, 0x2C, MAP_INSERT, t_resource_name)

VA_COMPGEN(0x0055d3b0, 0x56, MAP_FIND, t_resource_name)

VA_COMPGEN(0x0055e330, 0x56, TREE_FIND, t_resource_name)

VA_COMPGEN(0x0055dbc0, 0x12D, TREE_INSERT, t_resource_name)

VA_COMPGEN(0x0055e7e0, 0x301, TREE_NODE_INSERT, t_resource_name)

VA_COMPGEN(0x0055ec30, 0xB3, TREE_CONST_ITERATOR_DEC, t_resource_name)

VA_COMPGEN(0x0055d410, 0x117, CLASS_CTOR, basic_ostringstream)

VA_COMPGEN(0x0055d630, 0x1AD, STRINGBUF_OVERFLOW, char)

VA_COMPGEN(0x0055db40, 0x7D, IMPLICIT_DTOR, basic_stringbuf)

VA_COMPGEN(0x0055e760, 0x7E, TREE_ERASE, t_resource_name)

VA_COMPGEN(0x0055eaf0, 0xDC, STRINGBUF_INIT, char)

VA_COMPGEN(0x0055E390, 0xA3, TREE_CONST_ITERATOR_INC, t_resource_name)

VA_COMPGEN(0x0055e740, 0x17, TREE_LOWER_BOUND, t_resource_name)

VA_COMPGEN(0x0055ebd0, 0x5A, TREE_LBOUND, t_resource_name)

VA_COMPGEN(0x0055dae0, 0x30, SCALAR_DELETING_DTOR, basic_ostringstream)

VA_COMPGEN(0x0055db10, 0x21, SCALAR_DELETING_DTOR, basic_stringbuf)

VA_COMPGEN(0x0055e440, 0xFF, CLASS_CTOR, basic_stringbuf)

VA_COMPGEN(0x0055d530, 0xC2, IMPLICIT_DTOR, basic_ostringstream)
VA_COMPGEN_AT(h3maped, 0x004dd4c0, 0xf, IMPLICIT_DTOR, basic_ostream)
VA_COMPGEN_AT(h3ccmped, 0x00445ec0, 0xf, IMPLICIT_DTOR, basic_ostream)

VA_COMPGEN_AT(h3ccmped, 0x00415930, 0x4d, IMPLICIT_DTOR, basic_streambuf)

VA_COMPGEN(0x0055dcf0, 0x50F, TREE_ERASE_ITERATOR, t_resource_name)

VA_COMPGEN(0x0055e200, 0x121, TREE_ERASE_RANGE, t_resource_name)

VA_COMPGEN(0x0055e570, 0x1C5, STRINGBUF_STR, char)

VA_COMPGEN(0x0055d8a0, 0x15B, STRINGBUF_SEEKOFF, char)

VA_COMPGEN(0x0055da00, 0xD8, STRINGBUF_SEEKPOS, char)

VA_COMPGEN(0x0055d7e0, 0x5D, STRINGBUF_PBACKFAIL, char)

VA_COMPGEN(0x0055d840, 0x5A, STRINGBUF_UNDERFLOW, char)

VA_COMPGEN(0x0055ecf0, 0x18, PAIR_CTOR, cstr_resource_pair)

VA_COMPGEN(0x004b7ec0, 0x114, BASIC_STRING_CONCAT, char)

VA_COMPGEN(0x0048d7d0, 0x28, LOCALE_FACET_INCREF, char)

VA_COMPGEN(0x0055d600, 0x21, OSTRINGSTREAM_STR, char)

VA_COMPGEN(0x0055e540, 0x21, STREAMBUF_SETG, char)
