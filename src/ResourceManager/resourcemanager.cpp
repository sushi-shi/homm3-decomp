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

// SoD puts the palette setter between ReadFromResource and
// Expunge, and the frame getter and sprite setter on either side of
// underflow. The archive initializers precede the loaders. These
// sequences constrain the automatic precompiled header boundary.
#pragma hdrstop
#include "resourcemanager_archive.h"
#include "ownership.h"
#include "videogamestate.h"
#include "textresource.h"

namespace ResourceManager {

// Complete's resource readers adapt either an ordinary FILE or a selected
// LODFile to the common three-slot stream ABI. The HD names are admitted only
// after retail proves both layouts (vptr + one pointer), vtable slots and read
// behavior at these addresses. These implementation types are used only by
// this resource-loading module; they have no shared header interface.
// The map editor's RTTI places both in an anonymous namespace of
// ResourceManager: its descriptor for the LOD adapter reads
// `.?AVt_lod_file_adapter@?%C:\Dev\Heroes 3 Exp 2\Libraries\ResourceManager\ResourceManager.cpp207539485@ResourceManager@@`.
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

// The resource cache's key: a resource name of up to twelve characters.
// Retail 0x55ac20 copies twelve bytes and terminates byte 12; 0x55ebd0
// compares these keys with _stricmp. Complete's map node has its key at
// +0xc and resource* at +0x1c. The editor's /Ob1 build expands the
// constructor at every use (h3maped 0x4db0a4), so it is an inline member,
// and calls operator< out of line with both keys on the stack and caller
// cleanup (0x4dafb0 from 0x4de3d9), a __cdecl function. The /Od SoD 3.1 game
// reads the name through the conversion (0x63f440, `return this`) in
// operator< (0x63f400, both keys) and in Report.
//
// Evidence: the class, its constructor, the conversion operator and the free
// operator< fit the SoD 3.1 jump table (69 jumps, the std::map
// instantiations over the key among them). Dreamcast resourcemanager.cpp:121/126
// has the older ResourceManager::TCacheMapKey with a const member operator<
// (field: name).
class t_resource_name {
public:
    char name[13];
    VA(0x0055ac20, 0x20)
    DC_ADDRESS(0x122bd0, 0x28)
    OD_ADDRESS(0x63f5c0, 0x31)
    DC_LOC(121, 1)
    t_resource_name(const char* n)
    {
        strncpy(name, n, 12);
        name[12] = 0;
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

// SoD 3.1 keeps each adapter's read and write together. The vtable slots
// at 0x7c9964 lead to 0x63ee60 and 0x63eea0, those at 0x7c9974 to
// 0x63eec0 and 0x63ef00. Complete shares both writes and
// CHeroWindowEx::OnWidgetDeselect at 0x559140.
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

// Only this copy can follow the LOD read and precede the initializer
// (0x559110, 0x559140, 0x559150 in the game and 0x4dac80, 0x4daca0,
// 0x4dacc0 in the map editor). An in-class definition comes out behind
// the first function that constructs the adapter, much later at 0x55aa50.
MAC_ADDRESS(0x151f38, 0x8)  // one Mac vtable names it (1:0x4cc6c), behind the LOD read
unsigned int ResourceManager::t_lod_file_adapter::write(const void*, unsigned int)
{
    return 0;
}

// Definition order from retail's initializer table: the LOD slots (0x559150),
// the resource path (0x559230), the sound descriptors (0x5592b0), the archive
// contexts (0x559320) and the cache (0x559400) follow the two adapter reads,
// with the t_lod_traits constructor (0x5591e0) emitted behind the
// slot table's initializer. Both
// editors keep the same order (h3maped 0x4dacc0, 0x4dadb0, 0x4dae40, 0x4daec0,
// 0x4dafe0).
// The archive slots, the resource path, the sound descriptors, the archive
// profiles and the cache live in ResourceManager's anonymous namespace, with
// the two file adapters: every image walks them inside that namespace's
// table (the map and campaign editors behind BlueBits, the game, compiled
// at another second, between RedShift and RedMask). The table names are
// inferred from their consumers and constrained by this order. Dreamcast
// supplies LODPath. The Chinese constructors constrain the row types below.
namespace ResourceManager {
namespace {
enum t_lod_id {
    lodBitmap, lodSprite, lodAbBitmap, lodAbSprite,
    lodPatchBitmap, lodPatchSprite, lodAbPatchBitmap, lodAbPatchSprite,
    lodCount
};

// One path and its open archive per slot. The file follows the name
// pointer at +4, repeated every 0x190 bytes.
//
// Evidence: the Chinese SoD constructor (0x63eff0) and destructor
// (0x63f090) both admit t_lod_traits here, at buckets 4215 and 6218.
// The anonymous namespace also contains t_lod_id and the file adapters.
struct t_lod_traits {
    const char* m_archiveName;
    LODFile m_file;

    // Defined in the class: retail emits it (0x5591e0) between the slot
    // table's initializer (0x559150) and that initializer's cleanup stub
    // (0x559200), where VC6 puts an in-class body behind its first caller;
    // the implicit destructor (0x559220) follows the stub. Both editors keep
    // the same order.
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

// The archive-array cleanup takes this implicit destructor's address.
VA_COMPGEN(0x00559220, 0x8, IMPLICIT_DTOR, t_lod_traits)
VA_COMPGEN_AT(h3maped, 0x004dad90, 0x8, IMPLICIT_DTOR, t_lod_traits)
VA_COMPGEN_AT(h3ccmped, 0x004442a0, 0x8, IMPLICIT_DTOR, t_lod_traits)
}
}

// Only this TU uses the path. File-static linkage makes CodeWarrior address
// the same-TU object directly through TOC 1+0x5494, as at Mac 0:0x15221c.
namespace ResourceManager {
namespace {
DATA(0x0069e4f0) static std::string LODPath;
VA_COMPGEN_AT(h3maped, 0x004dadb0, 0x1d, STATIC_CTOR, LODPath)
VA_COMPGEN_AT(h3ccmped, 0x004442c0, 0x1d, STATIC_CTOR, LODPath)
}
}

DATA(0x00682e7c) HANDLE SoundFileCD = INVALID_HANDLE_VALUE;
// The sound archive state is this object's: the game's handles sit in .data
// just before its LOD-name literals (0x682e88), the header pointers in .bss
// just before GreenBits (0x69d848..0x69d850) and the counts between BlueBits
// and SaturatedGraphicsEasterEgg (0x69e5a4..0x69e5ac). Both editors, which
// link no smackmgr.obj, keep the same neighbours in their Libraries copy.
// Dreamcast proves the first two file/header pairs and their types in
// DeleteSoundHeaders (dc 0x14acc8); Complete's loader at 0x5984a0 adds the
// disc copy of heroes3.snd. smackmgr's teardown proves the sentinel states: file
// handles live in .data as INVALID_HANDLE_VALUE, header arrays in .bss as
// null pointers.
DATA(0x00682e80) HANDLE SoundFile = INVALID_HANDLE_VALUE;
DATA(0x0069d848) SoundHeaderStruct* SoundHeader;
DATA(0x0069d850) SoundHeaderStruct* SoundHeaderCD;
DATA(0x00682e84) HANDLE g_discSoundFile = INVALID_HANDLE_VALUE;
DATA(0x0069d84c) SoundHeaderStruct* g_discSoundHeaders;
// Loki h3maped's ResourceManager::GetSoundFile spells the two counts it
// loops SoundHeader and SoundHeaderCD by: numSound and numSoundCD.
// Defined with zeros, in this order: retail's three images lay them out
// behind the walk in definition order, and Dreamcast keeps numSound and
// numSoundCD in .data.
DATA(0x0069e5a4) int numSoundCD = 0;
DATA(0x0069e5a8) int numSound = 0;
DATA(0x0069e5ac) int g_discSoundEntryCount = 0;

// Retail CRT 0x5592b0 binds the disc, installed and expansion sound archives in that order.
namespace ResourceManager {
namespace {

enum t_sound_file_id {
    soundDisc, soundInstalled, soundExpansion, soundFileCount
};

// Each entry refers to the variables filled by LoadSoundHeaders. The
// directories, counts and file handles change after this table is built.
//
// Evidence: the Chinese SoD constructor at 0x63f250 takes the addresses
// of all three variables. The const references with this name give bucket
// 1652 (1650..1652). The map editor expands it at 0x4dae40.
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
// The Libraries archive's CRT slot jumps over padding to this initializer.
VA_COMPGEN_AT(h3maped, 0x004dae40, 0x61, STATIC_CTOR, g_soundHeaderDescriptors)
VA_COMPGEN_AT(h3ccmped, 0x00444350, 0x61, STATIC_CTOR, g_soundHeaderDescriptors)

// Retail CRT 0x559320 supplies these twelve read-only lists and their
// counts. LOD indices address g_resourceLodArchives; sound indices address
// g_soundHeaderDescriptors. Context numbers follow g_installedGameContext.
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

// Each row gives the three search orders for an installed game.
// Sprite and bitmap lists use LOD IDs. The last list indexes the
// three sound archives.
//
// The Chinese constructor at 0x63f3a0 writes the six members in order.
// The map editor expands it at 0x4daec0 even with /Ob1.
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

// The two tables' static initializers (h3maped InitLodFiles 0x4dacc0 and
// InitLodDescriptors 0x4daec0 build the same tables).
VA_COMPGEN(0x00559150, 0x84, STATIC_CTOR, g_resourceLodArchives)
VA_COMPGEN(0x00559200, 0x17, STATIC_DTOR, g_resourceLodArchives)
VA_COMPGEN(0x00559320, 0xD1, STATIC_CTOR, g_resourceArchiveProfiles)
}
}

// Dreamcast defines the comparison behind the key class (line 126); the
// editors' definition-order build keeps it at h3maped 0x4dafb0, behind
// the archive tables' initializers and ahead of the cache's (0x4dafe0).
namespace ResourceManager {
namespace {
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

// A cache hit adds a reference before returning the resource.
// Mac's cache backend is a hash/resource array; Windows has the typed
// std::map lookup below.
// Dreamcast resourcemanager.cpp:2377/2380/2382/2391: one map lookup, end
// test, resource extraction and AddRef; inlined in the getters. It is
// defined right ahead of add_to_cache: the editors keep it out of line there
// (h3ccmped 0x4445a0, h3maped 0x4db090, behind the cache map's destructor),
// as Mac does (0x152194, add_to_cache 0x1521d0).
//
// Evidence: get_from_cache and add_to_cache fit the SoD 3.1 jump table in
// ResourceManager's anonymous namespace; Dreamcast has the older public
// GetFromCache and AddToCache.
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

// The pair's conversion constructs t_resource_name from the name, retaining
// DC 0x1229a0. Mac's backend is a hash/pointer array instead of the tree.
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

// Open one archive for the sprite or bitmap list.
//
// Evidence: Mac keeps the opener and both searches between add_to_cache
// and RemapGraphics (0x152210..0x1523fc). The map editor emits them and
// report_missing_resource in order at 0x4db160, 0x4db220, 0x4db2a0 and
// 0x4db320. The campaign editor omits the sprite search and keeps the
// rest at 0x444670, 0x444730 and 0x4447b0. With static linkage VC6 moved
// the common reporter behind its first caller. The game inlines all four.
// The bitmap search references g_installedGameContext before the palette
// members, placing gamecontext just after lodfile (h3ccmped 0x44a660).
// Chinese SoD 3.1 calls 0x63f670 from both loops in Open. Its jump at
// slot 3075 admits buckets 2439..2440. In this namespace open_lod(t_lod_id)
// lands in 2440, while open_lod(int) lands in 4780.
MAC_ADDRESS(0x152210, 0x70)
bool open_lod(t_lod_id archiveIndex)
{
    const char* archiveName = g_resourceLodArchives[archiveIndex].m_archiveName;
    LODFile* file = &g_resourceLodArchives[archiveIndex].m_file;
    bool opened = file->open((LODPath + archiveName).c_str(), 0) == 0;
    return opened;
}

// The step every archive walk of this file takes: advance the index and
// count down, true while archives remain.
//
// Evidence: SoD 3.1 /Od has no body for it and expands the same step at all
// six walks (both searches, Open's two loops, load_sample_data,
// GetBitmapResourceSize); the macro compiles byte-identically in the game,
// both editors and SoD.
#define NEXT_ARCHIVE(archive, remaining) (++(archive), --(remaining) > 0)

// Both searches advance through the archives for the current context.
// The public PointTo* wrappers call these same helpers.
//
// Evidence: Chinese SoD 3.1 retains both at 0x63f740 and 0x63f7e0.
// Their names in this namespace fit the two incremental jumps.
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

// The ostringstream used by both missing-resource reporters makes VC6 retain
// this Dinkumware vbase-destructor closure. The base object's ??_D public and
// both retail calls independently identify it.
VA_COMPGEN(0x005594f0, 0x14, VBASE_DTOR, basic_ostringstream)

// SetPixelFormat's channel masks and their derived shift/bit counts; Loki
// h3maped's SetPixelFormat stores its first argument in RedMask
// (0x850d2d4) and exports all nine as ResourceManager:: objects.
// Only this unit names the nine, so they are declared by their definitions.
namespace ResourceManager {
DATA(0x0069e598) unsigned long RedMask;
// BlueBits is entered ahead of GreenMask: the two share a bucket of the
// namespace's table, and retail (with Dreamcast) holds GreenMask first,
// the later entry.
DATA(0x0069e5a0) int BlueBits;
DATA(0x0069e59c) unsigned long GreenMask;
DATA(0x0069d858) unsigned long BlueMask;
DATA(0x0069d868) int RedShift;
DATA(0x0069d860) int RedBits;
DATA(0x0069d864) int GreenShift;
DATA(0x0069d854) int GreenBits;
DATA(0x0069d85c) int BlueShift;
// Toggled by the retail adventure-map command that dispatches
// SaturateGraphics/RemapGraphics; every resource loader consults the byte.
// Defined with a zero, the last of the object's zero run (retail's three
// images; Dreamcast keeps it in .data).
DATA(0x0069e5b0) bool SaturatedGraphicsEasterEgg = false;
}

namespace ResourceManager {
namespace {
// The message box both typed reporters and report_missing_sound_resource show.
//
// Evidence: SoD 3.1 /Od 0x63f880, which all three call; Complete expands it in
// each caller. report_missing_resource and its three callers' names, in this
// anonymous namespace, fit their slots in the SoD jump table.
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

// Complete's common missing-resource reporter has no Dreamcast identity.
// The game's callers pass registers (/Gr), the editor's push all three
// arguments. The dense 0..96 dispatch maps the admitted resource values to
// names and renders every gap as `0x` plus a hexadecimal value before
// building the diagnostic shown by the callers. It has ordinary C++ linkage
// (C linkage suppresses EH cleanup).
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

// Complete splits sprite-family diagnostics from the common resource
// reporter above, with the same calling convention; this is the 64..79
// type-name mapping.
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

// SoD 3.1 /Od 0x640040 form: the prefix increment, the 16-bit bitmap named
// once and the other casts written at each use.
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

// SoD 3.1 /Od 0x640330 form: the prefix increment, the 16-bit bitmap named
// once and the other casts written at each use.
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

// The map editor's reserve expansion at Open+0x57 constructs one
// four-byte LOD index. Its 17-byte body also fits a plain int.
VA_COMPGEN_AT(h3maped, 0x004de4d0, 0x11, STD_CONSTRUCT, t_lod_id)

// Retail bug: the inner handler drains a list of opened archives, but
// neither loop records a successful open. The list always stays empty.
//
// Evidence: Dreamcast supplies the two flags and the sprite and bitmap walks.
// SoD 3.1 /Od 0x640670 calls a vector specialization of its own: its reserve,
// empty, back and pop_back (0x646270, 0x6462a0, 0x6462d0) are not
// vector<int>'s. The elements index the LOD table, so the element type is an
// enum; SoD's jumps for that specialization fit t_lod_id in
// ResourceManager's anonymous namespace (14 of 20). Both walks call
// open_lod (SoD 0x63f670, Mac 0:0x152210), which Complete expands.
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

    for (int i = 0; i < 8; ++i)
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

// The generic (DATA) resources load as every other type does: a reader
// over the open stream, a loader that tries the loose file and then the
// bitmap archives, and the cache wrapper. The unoptimized Simplified Chinese
// SoD 3.1 build keeps all three (0x640ba0, 0x640ca0, 0x641030), the reader
// and loader between SetPixelFormat and the file adapters' deleting
// destructors, which their first constructions bring in; the editors'
// Libraries objects emit them there too (h3ccmped's adapters at 0x4452e0,
// behind SetPixelFormat, the three unlinked). Dreamcast and Loki keep one
// function instead: the item looked up in their one bitmap archive with a
// DATA type test (Dreamcast's lines below are that function's; Loki
// h3maped 0x0818e828). Nothing calls GetResource, so /OPT:REF drops the three
// from every Complete image, but they are the one reference to
// TGenericResource: the editors' Libraries archive loads genericresource for
// them.
//
// Evidence: each loader family's reader (load_X, overloads taking the open
// stream) and loader (find_and_load_X) fit the SoD 3.1 jump table in
// ResourceManager's anonymous namespace.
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

// The lookup_bitmap_resource helper serves name and default.pcx (both calls
// inlined here). Dreamcast names the anonymous bmpHeader local; it is
// function-scoped, declared after the archive (SoD 3.1 /Od 0x6410b0 holds
// result, file, lodFile, bmpHeader in that order), and the loaded pixels
// and palettes are released before the cache insert. Complete's frame
// (0x590) needs bmpHeader outside their block.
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

        // Each loader owns its fallback name as .rdata array storage
        // (two separate "default.pal" copies).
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

// Loki h3maped 0x0818ed60 places this getter between GetBitmap816 and
// GetBitmap16. Complete keeps the getter's fallback array between theirs
// in all three images. Its loose-file path follows the Windows siblings.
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
                // As in GetBitmap816 and SoD 3.1 /Od (0x641500); Loki's
                // second report names the requested resource instead.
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

// This getter family is one retail template: only the load callee and
// result type differ, and add_to_cache takes the std::pair conversion. One
// local holds the cached and then the loaded resource, as the /Od SoD 3.1
// bodies (0x641ca0...) keep a single slot for both.
// Complete removes ignore_cache: the body always performs the shared cache
// lookup before loading.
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

// Mac retains this reader before find_and_load_palette; Complete inlines it
// in both its loose-file and archive paths.
namespace ResourceManager {
namespace {
MAC_ADDRESS(0x153258, 0x104)
TPalette16* load_palette(const char* name, TAbstractFile& stream)
{
    char header[24];
    TRGBA rgba[256];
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

// Like GetBitmap16, Complete always consults the cache and removes the
// Dreamcast ignore_cache argument.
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

// The retained Mac helper owns the header/RGBA buffers, reads both from the
// common stream, constructs a palette and applies saturation; its first
// argument is unused.
namespace ResourceManager {
namespace {
MAC_ADDRESS(0x153434, 0xa8)
TPalette24* load_palette24(const char* name, TAbstractFile& stream)
{
    char header[24];
    TRGBA rgba[256];
    stream.read(header, sizeof(header));
    stream.read(rgba, sizeof(rgba));

    TPalette24* result = new TPalette24(rgba);
    if (ResourceManager::SaturatedGraphicsEasterEgg)
        result->AdjustHSV(-1.0f, -1.0f, 1.5f, 1.2f);
    return result;
}
}
}

// Mac's archive-only port calls lookup_bitmap_resource for the requested name
// and default.pal, then load_palette24 through an 8-byte LOD stream
// adapter; Complete also opens loose FILE resources and reports missing
// resources. Both helpers are inlined here; load_palette24 owns the
// header/RGBA locals recorded in Dreamcast's older direct-reader function.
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

    // Complete routes Dreamcast's two direct LODFile::read calls through the
    // t_lod_file_adapter::Read receiver.
    t_lod_file_adapter stream(lodFile);
    return load_palette24(name, stream);
}

// Dreamcast's older GetFont body records a TFontSpec local and calls the
// reference-taking font::SetPalette; *palette is passed directly. The
// palette goes through auto_ptr's operator->, which SoD 3.1 /Od calls
// (0x6465b0, itself calling get at 0x647f70).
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

// Mac's archive-only port calls lookup_bitmap_resource for name/default.fnt
// before getItemIndex(name) and load_font; Complete also opens loose
// FILE resources. Both lookup_bitmap_resource calls are inlined here.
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

// Mac retains this reader before find_and_load_text; Complete inlines it in
// its file and archive branches.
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

// Mac retains the corresponding spreadsheet reader.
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
// Read a sample from the first matching sound archive.
//
// Evidence: Dreamcast 0x1221fc, Loki h3maped and Android 0x1bfec5
// retain the public GetSoundFile with four parameters ending in int&. The
// three-argument Windows helper at Chinese SoD 0x6430b0 has a single
// caller. Its private name and int& output give bucket 3139 in
// 3137..3140. The data assignment uses TAutoArrayPtr<char> at 0x6431de.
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

// Evidence: SoD emits this helper at 0x643630, immediately after its
// only caller and before the delayed stream manipulators. An ordinary
// definition after find_and_load_sample came out behind both. Inlining
// also keeps "GetSample" (0x683078) ahead of "sfx" (0x683084) in Complete.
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
            result = new sample(name, data.get(), size, 0, 127, 1);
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

    return new sample(name, data.get(), size, 0, 127, 1);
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

// Evidence: Dreamcast proves the cache calls, the archive load and the local
// name Sdef; its frame decoder is platform-specific. The Linux map editor's
// loader supplies the 13-byte frame names, the indexed sequence and frame walk
// and the advancing DEF cursor; Mac 0x153fcc..0x1545e4 has the same DEF
// decoding and palette helpers (its TempNewHandle/NewHandle buffer is the
// Mac's own). The SoD 3.1 /Od body (0x643760) declares Sdef ahead of the
// buffer, takes the DEF cursor before the archive read, keeps AddFrame's
// result, starts the frame pointer at NULL and has no decode statement: the
// byte swaps are PowerPC-only source. Its palette setters are CSprite members
// (0x4d7dc0, 0x645950).
//
// DC CSprite::SpriteDataReload (0x73bf4) has the same two frame
// records, frame payload and two palettes. Its sprite cache is specific
// to Dreamcast. Windows performs those reads in the loader itself.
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
        // Complete reports failed archive lookups; Mac retries without a reporter.
        report_missing_sprite_resource(
            DATA_COMPGEN(0x00683088, getSpriteErrorContext, "GetSprite"),
            RType_sprite, name);
#endif

        // Dead in retail (never read; SoD 3.1 /Od 0x7c9794, unconfirmed in Complete):
        // The sprite loader keeps a fallback name after the sound
        // loader's default.wav but retries the original name.
        static const char fallbackName[] = "default.def";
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
    // Mac 154068..154098 decodes the copied DEF scalar header in place.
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

        sequences[sequenceIndex].fname = new char[sequences[sequenceIndex].numframes][13];
        memcpy(sequences[sequenceIndex].fname, definitionPosition,
               sequences[sequenceIndex].numframes * 13);
        definitionPosition += sequences[sequenceIndex].numframes * 13;

        sequences[sequenceIndex].frameOffsets = new int[sequences[sequenceIndex].numframes];
        memcpy(sequences[sequenceIndex].frameOffsets, definitionPosition,
               sequences[sequenceIndex].numframes * sizeof(int));
        definitionPosition += sequences[sequenceIndex].numframes * sizeof(int);
#if defined(__POWERPC__)
        // Mac 154198..1541b8 decodes each acquired frame offset; retail
        // Windows has no corresponding offset traversal after its copy.
        for (int offsetIndex = 0; offsetIndex < sequences[sequenceIndex].numframes; ++offsetIndex)
            sequences[sequenceIndex].frameOffsets[offsetIndex] =
                LITTLE_ENDIAN_LONG(sequences[sequenceIndex].frameOffsets[offsetIndex]);
#endif
    }

    for (sequenceIndex = 0;
         sequenceIndex < Sdef.numseqs;
         ++sequenceIndex) {
        // Retail saves this value before allocateSeq and retains it through
        // frame acquisition; Mac 15421c/154410 likewise owns it in r22.
        int sequenceNumber = sequences[sequenceIndex].seqnumber;
        sprite->AllocateSeq(sequenceNumber, sequences[sequenceIndex].numframes);

        for (int frameIndex = 0; frameIndex < sequences[sequenceIndex].numframes;
             ++frameIndex) {
            TCompactSpriteFrameHeader sfHdr;
            TCroppedSpriteFrameHeader CroppedsfHdr;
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
                CroppedsfHdr.EncodingMethod = TEncodingMethod(LITTLE_ENDIAN_LONG(CroppedsfHdr.EncodingMethod));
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
                        CroppedsfHdr.EncodingMethod,
                        CroppedsfHdr.CroppedWidth,
                        CroppedsfHdr.CroppedHeight,
                        CroppedsfHdr.CroppedX, CroppedsfHdr.CroppedY);
                } else {
                    // Retail bug: the compact arm passes the cropped
                    // header's encoding, which this arm never read (the
                    // map editor's copy of this function is exact).
                    frame = new CSpriteFrame(
                        sequences[sequenceIndex].fname[frameIndex],
                        sfHdr.Width, sfHdr.Height,
                        framedata, sfHdr.DataSize,
                        CroppedsfHdr.EncodingMethod);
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

// Dead in retail (never called; SoD 3.1 /Od 0x644370, unconfirmed in
// Complete): nothing calls it, so the linker drops its body.
// GetBackdrop's 24-bit twin. Unreferenced in SoD 3.1 (/Od 0x644370, right
// after GetBackdrop) and linked out of every retail image; its error
// context string spells its name, which Complete's game lacks. It reports
// the 8-bit type, as GetBackdrop does (the /Od body pushes 16).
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

// Complete walks the context's bitmap archive indices until it finds the
// entry. Mac 0x1546a0 loads that index list. The walk counts down without
// testing the count (SoD 3.1 /Od 0x644460); that discarded countdown is
// what leaves the unused context-row address in Complete's body (0x55d086).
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

// Expunge and Report stand behind the bitmap-resource helpers, as Mac has
// Expunge (0x154748, behind ReadFromResource's 0x154728) and the map
// editor's Libraries object does (h3maped 0x4dd340, behind 0x4dd320).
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
// nothing calls it, so the linker drops its body.
// Writes the resource cache, one line per entry. Nothing calls it, so retail
// keeps no body (/OPT:REF), but its literals and C-library calls remain:
// - the /Od SoD 3.1 game keeps the body (0x644620, behind Expunge): fopen
//   "w", the cache walk, fprintf with "%13s: %13s 0x%08x %d\n", fclose;
// - retail's game holds this object's "w" behind GetBackdrop's name
//   (0x6830a0), the last of its literals: LIBCPMT's fiopen.obj references
//   the "w" COMDAT, so the first definition stays, and nothing else in the
//   object names "w";
// - the campaign editor loads fprintf.obj for it alone (Rich 10/8168; the
//   game and the map editor load it for zlib's gzio).
// Dreamcast keeps only `return true` (lines 2405..2420 leave no code: the
// console build compiles the body out).
// The unoptimized SoD 3.1 game's body (/Od 0x644620, unreferenced) walks
// the cache with a const_iterator.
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
        fprintf(file, "%13s: %13s 0x%08x %d\n", (const char*)position->first,
                value->get_Name(), value->get_resType(), value->GetReferenceCount());
    }

    fclose(file);
    return true;
}

// Dead in retail (never called; SoD 3.1 /Od 0x644720, unconfirmed in Complete):
// Only the unused cache report reads the count. SoD puts this accessor
// between Report and Dispose. Its source file is inferred.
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

// CSprite's retail vtable fixes this Complete-only override as slot 1; DC's
// CSprite has no Dispose virtual. GetNumSeqs consumes resType, and every
// live frame is released before the base cache-removal path, through its
// own virtual: SoD 3.1 /Od (0x644aa0) calls it directly, where DC 0x122652's
// older free sprite-disposal function goes through the resource facade.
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

// The resource cache's own map teardown helper (keyed on t_resource_name), and
// the two remaining stringbuf members.
VA_COMPGEN(0x0055e760, 0x7E, TREE_ERASE, t_resource_name)

VA_COMPGEN(0x0055eaf0, 0xDC, STRINGBUF_INIT, char)

VA_COMPGEN(0x0055E390, 0xA3, TREE_CONST_ITERATOR_INC, t_resource_name)

VA_COMPGEN(0x0055e740, 0x17, TREE_LOWER_BOUND, t_resource_name)

VA_COMPGEN(0x0055ebd0, 0x5A, TREE_LBOUND, t_resource_name)

// COMDAT pairing: basic_ostringstream::_G?$basic_ostringstream.
VA_COMPGEN(0x0055dae0, 0x30, SCALAR_DELETING_DTOR, basic_ostringstream)

VA_COMPGEN(0x0055db10, 0x21, SCALAR_DELETING_DTOR, basic_stringbuf)

// COMDAT pairing: basic_stringbuf::0?$basic_stringbuf.
VA_COMPGEN(0x0055e440, 0xFF, CLASS_CTOR, basic_stringbuf)

// COMDAT pairing: basic_ostringstream::1?$basic_ostringstream.
// The Libraries archive keeps basic_ostream<char>'s vbase vtable fixup apart.
VA_COMPGEN(0x0055d530, 0xC2, IMPLICIT_DTOR, basic_ostringstream)
VA_COMPGEN_AT(h3maped, 0x004dd4c0, 0xf, IMPLICIT_DTOR, basic_ostream)
VA_COMPGEN_AT(h3ccmped, 0x00445ec0, 0xf, IMPLICIT_DTOR, basic_ostream)

// Campaign stream destructors and EH cleanups call this retained base
// destructor: streambuf vptr, locale reference release, and _Lockit pair.
VA_COMPGEN_AT(h3ccmped, 0x00415930, 0x4d, IMPLICIT_DTOR, basic_streambuf)

VA_COMPGEN(0x0055dcf0, 0x50F, TREE_ERASE_ITERATOR, t_resource_name)

// COMDAT pairing: _Tree<t_resource_name, resource*>::erase(first, last).
VA_COMPGEN(0x0055e200, 0x121, TREE_ERASE_RANGE, t_resource_name)

// COMDAT pairing: str on the char instantiation.
VA_COMPGEN(0x0055e570, 0x1C5, STRINGBUF_STR, char)

// COMDAT pairing: seekoff on the char instantiation.
VA_COMPGEN(0x0055d8a0, 0x15B, STRINGBUF_SEEKOFF, char)

// COMDAT pairing: seekpos on the char instantiation.
VA_COMPGEN(0x0055da00, 0xD8, STRINGBUF_SEEKPOS, char)

// COMDAT pairing: pbackfail on the char instantiation.
VA_COMPGEN(0x0055d7e0, 0x5D, STRINGBUF_PBACKFAIL, char)

// COMDAT pairing: underflow on the char instantiation.
VA_COMPGEN(0x0055d840, 0x5A, STRINGBUF_UNDERFLOW, char)

VA_COMPGEN(0x0055ecf0, 0x18, PAIR_CTOR, cstr_resource_pair)

// COMDAT pairing: std::operator+(const string&, const char*), reached from
// ResourceManager::Open, GetBitmap816, LoadBitmap16 and LoadPalette
// (seerhut's is the (const&, const&) form).
VA_COMPGEN(0x004b7ec0, 0x114, BASIC_STRING_CONCAT, char)

VA_COMPGEN(0x0048d7d0, 0x28, LOCALE_FACET_INCREF, char)

// COMDAT pairing: basic_ostringstream<char>::str and
// basic_streambuf<char>::setg (33 bytes each).
VA_COMPGEN(0x0055d600, 0x21, OSTRINGSTREAM_STR, char)

VA_COMPGEN(0x0055e540, 0x21, STREAMBUF_SETG, char)
