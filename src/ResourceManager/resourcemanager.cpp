#include "va.h"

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
// The Libraries project precompiles automatically (/YX, the editors'
// config/units.*.toml); the precompiled part ends here. Inferred from one
// window: both editors emit ios_base::setf between loadSpreadsheet and
// GetSpreadsheet and ios_base's constructor behind GetSpreadsheet, which
// holds with the precompiled part ending after genericresource.h and before
// textresource.h in this include order; with every header precompiled setf
// follows GetSoundFile, with the precompiled part ending at
// resourcemanager.h it follows reportMissingTypedResource. The original
// include order and boundary are unknown.
#pragma hdrstop
#include "sample.h"
#include "textresource.h"
#include "videogamestate.h"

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

// Dreamcast resourcemanager.cpp:121/126 proves the class, constructor and
// const operator< (original field: name). Retail 0x55ac20 copies twelve
// bytes and terminates byte 12; 0x55ebd0 compares these keys with _stricmp.
// Complete's map node has its key at +0xc and resource* at +0x1c. The
// editor's /Ob1 build expands the constructor at every use (h3maped
// 0x4db0a4), so it is an inline member, and calls operator< out of line with
// both keys on the stack and caller cleanup (0x4dafb0 from 0x4de3d9), a
// __cdecl member. The /Od SoD 3.1 game reads the name through an accessor
// (0x63f440, `return this`) in operator< (0x63f400, both keys) and in
// Report; the name of the accessor is not recorded.
class TCacheMapKey {
public:
    char name[13];
    VA(0x0055ac20, 0x20)
    DC_ADDRESS(0x122bd0, 0x28)
    OD_ADDRESS(0x63f5c0, 0x31)
    DC_LOC(121, 1)
    TCacheMapKey(const char* n)
    {
        strncpy(name, n, 12);
        name[12] = 0;
    }
    const char* getName() const { return name; }
    bool __cdecl operator<(const TCacheMapKey& y) const;
};

typedef std::map<TCacheMapKey, resource*> TCacheMap;
SIZE(TCacheMapKey, 13);
SIZE(TCacheMap, 16);

TGenericResource* loadGenericResource(const char* name);
TGenericResource* loadGenericResourceData(const char* name, TAbstractFile* stream,
                                          int fileSize);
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

// ResourceManager's retail archive pool is eight interleaved 0x190-byte
// slots. Open proves the leading dword is the archive pathname and every
// resource lookup independently proves the LODFile subobject at +4.
struct TResourceLODSlot {
    const char* m_archiveName;
    LODFile m_file;

    // Defined in the class: retail emits it (0x5591e0) between the slot
    // table's initializer (0x559150) and that initializer's cleanup stub
    // (0x559200), where VC6 puts an in-class body behind its first caller;
    // the implicit destructor (0x559220) follows the stub. Both editors keep
    // the same order.
    VA(0x005591e0, 0x1A)
    OD_ADDRESS(0x63eff0, 0x2b)
    TResourceLODSlot(const char* name)
        : m_archiveName(name)
    {
    }
};
SIZE(TResourceLODSlot, 0x190);

VA(0x005590f0, 0x1D)  // stdio adapter vtable slot 1
int ResourceManager::t_stdio_file_adapter::read(void* data, int size)
{
    return fread(data, 1, size, m_file);
}

// SoD 3.1 keeps each adapter's read and write together. The vtable slots
// at 0x7c9964 lead to 0x63ee60 and 0x63eea0, those at 0x7c9974 to
// 0x63eec0 and 0x63ef00. Complete shares both writes and
// CHeroWindowEx::OnWidgetDeselect at 0x559140.
VA(0x00559140, 0x5)
int ResourceManager::t_stdio_file_adapter::write(const void*, int)
{
    return 0;
}

VA(0x00559110, 0x21)
MAC_ADDRESS(0x151ef4, 0x44)  // LOD adapter vtable slot 1
int ResourceManager::t_lod_file_adapter::read(void* data, int size)
{
    return m_lodFile->read(data, size) ? 0 : size;
}

// Only this copy can follow the LOD read and precede the initializer
// (0x559110, 0x559140, 0x559150 in the game and 0x4dac80, 0x4daca0,
// 0x4dacc0 in the map editor). An in-class definition comes out behind
// the first function that constructs the adapter, much later at 0x55aa50.
MAC_ADDRESS(0x151f38, 0x8)  // one Mac vtable names it (1:0x4cc6c), behind the LOD read
int ResourceManager::t_lod_file_adapter::write(const void*, int)
{
    return 0;
}

// Definition order from retail's initializer table: the LOD slots (0x559150),
// the resource path (0x559230), the sound descriptors (0x5592b0), the archive
// contexts (0x559320) and the cache (0x559400) follow the two adapter reads,
// with TResourceLODSlot's in-class constructor (0x5591e0) emitted behind the
// slot table's initializer. Both
// editors keep the same order (h3maped 0x4dacc0, 0x4dadb0, 0x4dae40, 0x4daec0,
// 0x4dafe0).
// The archive slots, the resource path, the sound descriptors, the archive
// profiles and the cache live in ResourceManager's anonymous namespace, with
// the two file adapters: every image walks them inside that namespace's
// table (the map and campaign editors behind BlueBits, the game, compiled
// at another second, between RedShift and RedMask). Names fit retail's .bss
// order; no native spelling (LODPath is Dreamcast's).
namespace ResourceManager {
enum t_lod_index {
    lodBitmap, lodSprite, lodAbBitmap, lodAbSprite,
    lodPatchBitmap, lodPatchSprite, lodAbPatchBitmap, lodAbPatchSprite,
    lodCount
};

namespace {
DATA(0x0069d870)
TResourceLODSlot g_resourceLodArchives[lodCount] = {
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
VA_COMPGEN(0x00559220, 0x8, IMPLICIT_DTOR, TResourceLODSlot)
VA_COMPGEN_AT(h3maped, 0x004dad90, 0x8, IMPLICIT_DTOR, TResourceLODSlot)
VA_COMPGEN_AT(h3ccmped, 0x004442a0, 0x8, IMPLICIT_DTOR, TResourceLODSlot)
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
DATA(0x0069e500)
TSoundHeaderDescriptor g_soundHeaderDescriptors[3] = {
    TSoundHeaderDescriptor(&g_discSoundHeaders, &g_discSoundEntryCount,
                           &g_discSoundFile),
    TSoundHeaderDescriptor(&SoundHeader, &numSound, &SoundFile),
    TSoundHeaderDescriptor(&SoundHeaderCD, &numSoundCD, &SoundFileCD)
};
// The Libraries archive's CRT slot jumps over padding to this initializer.
VA_COMPGEN_AT(h3maped, 0x004dae40, 0x61, STATIC_CTOR, g_soundHeaderDescriptors)
VA_COMPGEN_AT(h3ccmped, 0x00444350, 0x61, STATIC_CTOR, g_soundHeaderDescriptors)
}
}

// Retail CRT 0x559320 supplies these twelve read-only lists and their
// counts. LOD indices address g_resourceLodArchives; sound indices address
// g_soundHeaderDescriptors. Context numbers follow g_installedGameContext.
DATA(0x00641028) static const int g_roeSpriteArchives[2] = { 5, 1 };
DATA(0x00641030) static const int g_roeBitmapArchives[2] = { 4, 0 };
DATA(0x00641038) static const int g_roeSoundArchives[2] = { 1, 0 };
DATA(0x00641040) static const int g_abSpriteArchives[3] = { 7, 3, 1 };
DATA(0x0064104c) static const int g_abBitmapArchives[3] = { 6, 2, 0 };
DATA(0x00641058) static const int g_abSoundArchives[3] = { 2, 1, 0 };
DATA(0x00641064) static const int g_sodSpriteArchives[1] = { 1 };
DATA(0x00641068) static const int g_sodBitmapArchives[1] = { 0 };
DATA(0x0064106c) static const int g_sodSoundArchives[2] = { 1, 0 };
DATA(0x00641074) static const int g_completeSpriteArchives[2] = { 1, 3 };
DATA(0x0064107c) static const int g_completeBitmapArchives[2] = { 0, 2 };
DATA(0x00641084) static const int g_completeSoundArchives[2] = { 1, 0 };

namespace ResourceManager {
namespace {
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
DC_ADDRESS(0x122bf8, 0x1c)
DC_LOC(126, 2)
bool __cdecl ResourceManager::TCacheMapKey::operator<(const TCacheMapKey& y) const
{
    return stricmp(getName(), y.getName()) < 0;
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
// defined right ahead of AddToCache: the editors keep it out of line there
// (h3ccmped 0x4445a0, h3maped 0x4db090, behind the cache map's destructor),
// as Mac does (0x152194, AddToCache 0x1521d0).
DC_ADDRESS(0x122928, 0x5c)
MAC_ADDRESS(0x152194, 0x3c)
DC_LOC(2377, 17)
resource* ResourceManager::GetFromCache(const char* name)
{
    TCacheMap::iterator found = g_resourceCacheMap.find(name);
    if (found == g_resourceCacheMap.end())
        return NULL;
    resource* value = found->second;
    value->AddRef();
    return value;
}

// The pair's conversion constructs TCacheMapKey from getName(), retaining
// DC 0x1229a0. Mac's backend is a hash/pointer array instead of the tree.
VA(0x005594b0, 0x40)
DC_ADDRESS(0x122984, 0x72)
MAC_ADDRESS(0x1521d0, 0x40)
OD_ADDRESS(0x63f600, 0x52)
DC_LOC(2397, 5)
void ResourceManager::AddToCache(resource* r)
{
    assert(*r->get_Name() != 0);
    g_resourceCacheMap.insert(std::make_pair(r->get_Name(), r));
    r->AddRef();
}

// The three archive helpers stand here, behind AddToCache and ahead of the
// missing-resource report, and none of the four is static. Mac keeps the three
// bodies at 0x152210, 0x1522ec and 0x152374, from AddToCache's end (0x152210)
// to RemapGraphics (0x1523fc). The editors' Libraries build (/O2 without
// /Ob2, so only `inline` functions expand) keeps all four out of line in
// definition order: h3maped 0x4db160 openArchiveResource, 0x4db220
// findSpriteResource, 0x4db2a0 findBitmapResource, 0x4db320
// reportMissingResource; h3ccmped 0x444670, 0x444730 and 0x4447b0 (it never
// calls findSpriteResource), each behind AddToCache. A static function that is
// called is emitted behind its first caller instead (reportMissingResource
// behind reportMissingTypedResource), which is not retail's order. The game
// expands all four and drops their bodies.
// So retail's resourcemanager.obj names g_installedGameContext (findBitmapResource)
// before any palette member, and its archive loads the game-context member
// right behind lodfile and ahead of font and palette (h3ccmped 0x44a660).
//
// Mac retains this ordinary per-archive opener, called for both sprite and
// bitmap archive lists: build the archive pathname, open its LODFile,
// destroy the pathname, and return whether the open succeeded.
MAC_ADDRESS(0x152210, 0x70)
bool openArchiveResource(int archiveIndex)
{
    const char* archiveName = ResourceManager::g_resourceLodArchives[archiveIndex].m_archiveName;
    LODFile* file = &ResourceManager::g_resourceLodArchives[archiveIndex].m_file;
    bool opened = file->open((ResourceManager::LODPath + archiveName).c_str(), 0) == 0;
    return opened;
}

// Mac retains the archive searches; resource loaders reuse them, and the
// public pointTo* wrappers near the end of this file stay separate. Both
// bind the selected context row.
// Both searches are the /Od SoD 3.1 bodies (od 0x63f740 and 0x63f7e0): an
// unsigned count, the archive's file named inside one do-while and
// returned from it, the step (advance the index, count down) written out
// as in every archive walk of this file. GetSprite expands the sprite
// search twice and is exact only with it (a step helper returning the
// count left two value-numbered expressions more ahead of the frame-name
// address, 97.98%); the editors' retained copies (h3maped 0x4db220) stay
// exact.
MAC_ADDRESS(0x1522ec, 0x88)
LODFile* findSpriteResource(const char* name)
{
    TResourceArchiveContext& context =
        ResourceManager::g_resourceArchiveProfiles[g_installedGameContext];
    unsigned int remaining = context.m_sprites.m_count;
    const int* archive = context.m_sprites.m_indices;
    do {
        LODFile* file = &ResourceManager::g_resourceLodArchives[*archive].m_file;
        if (file->pointAt(name))
            return file;
        ++archive;
        --remaining;
    } while (remaining > 0);

    return NULL;
}

MAC_ADDRESS(0x152374, 0x88)
LODFile* findBitmapResource(const char* name)
{
    TResourceArchiveContext& context =
        ResourceManager::g_resourceArchiveProfiles[g_installedGameContext];
    unsigned int remaining = context.m_bitmaps.m_count;
    const int* archive = context.m_bitmaps.m_indices;
    do {
        LODFile* file = &ResourceManager::g_resourceLodArchives[*archive].m_file;
        if (file->pointAt(name))
            return file;
        ++archive;
        --remaining;
    } while (remaining > 0);

    return NULL;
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

// Complete-only common diagnostic, reconstructed from the identical seven-part
// messages in 0x559510, 0x5599e0 and both 0x55c3c0 error paths. Retail evaluates
// typeName.c_str() before constructing the stream; an ordinary shared helper
// recovers that argument boundary and the stream's short lifetime. VC6 expands
// this body naturally: no source inline keyword or inline-depth controls.
// Both typed reporters use ordinary string assignments; pasting this body
// into those callers gives the wrong stream expansion.
// The original helper name and exact source location are not available.
void reportMissingResource(const char* caller, const char* typeName,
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
void reportMissingTypedResource(const char* caller,
                                int resourceType,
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

    reportMissingResource(caller, typeName.c_str(), resourceName);
}

// Complete splits sprite-family diagnostics from the common resource
// reporter above, with the same calling convention; this is the 64..79
// type-name mapping.
VA(0x005599e0, 0x448)  // anchor-caller + retail type-name jump table
OD_ADDRESS(0x63fd70, 0x23b)
void reportMissingSpriteResource(const char* caller,
                                 int resourceType,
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

    reportMissingResource(caller, typeName.c_str(), resourceName);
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
            std::auto_ptr<Bitmap16Bit> loaded(loadBitmap16(bitmap->get_Name()));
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
            std::auto_ptr<TPalette16> palette(loadPalette(
                DATA_COMPGEN(0x0067f780, resourceGamePaletteName,
                             "game.pal")));
            if (palette.get())
                static_cast<font*>(value)->SetPalette(*palette);
            break;
        }

        case RType_palette: {
            std::auto_ptr<TPalette16> loaded(loadPalette(value->get_Name()));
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
            std::auto_ptr<Bitmap16Bit> loaded(loadBitmap16(bitmap->get_Name()));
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
            std::auto_ptr<TPalette16> palette(loadPalette("game.pal"));
            if (palette.get())
                static_cast<font*>(value)->SetPalette(*palette);
            break;
        }

        case RType_palette: {
            std::auto_ptr<TPalette16> loaded(loadPalette(value->get_Name()));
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
VA_COMPGEN_AT(h3maped, 0x004de4d0, 0x11, STD_CONSTRUCT, t_lod_index)

// Retail bug: the inner handler drains a list of opened archives, but
// neither loop records a successful open. The list always stays empty.
//
// Dreamcast supplies the two flags and the sprite and bitmap walks.
// SoD 0x640670 calls a separate specialization from vector<int>.
// Its empty, back and pop_back bodies follow reserve at 0x646270,
// 0x6462a0 and 0x6462d0. The elements index the LOD table. The enum
// and its spelling are inferred. See docs/reference/od-structure.md.
//
// The Mac release retains openArchiveResource at 0:0x152210 and calls it from
// both archive lists; Complete auto-inlines the same ordinary helper. The
// direct archive-name and file expressions preserve Complete's separate field
// relocations. Saving the result of opening a temporary pathname before its
// destructor recovers the returned-string c_str load and matches all 0x2f1
// Windows bytes: 36/36 CFG blocks, sixteen branches and nineteen call sites.
// A shared slot reference/pointer is byte-flat at 97.41%; a named pathname
// reaches 99.91%; returning the direct temporary comparison without a saved
// result drops to 90.02% and adds three blocks. The Mac caller keeps thirteen
// ordered calls but is 516 bytes versus retail's 528 at this TU's measured
// -O3 profile, with a different vector frame/cleanup layout. File-static
// LODPath now emits its retained direct TOC address. A shared slot
// expression removes the Mac helper's extra index multiplication, but loses
// Complete's exact inlined lowering; both field expressions remain. Explicit
// else arms emit the two Mac post-throw
// branches and preserve Windows exactness. Throwing the named constant in the
// archive-index-one arm matches Mac's literal store and also preserves Windows
// exactness. The Mac frame gap remains.
// The flags arrive in ECX/EDX; ret 4 removes the added error-code pointer.
VA(0x0055a250, 0x2F1)
DC_ADDRESS(0x12173c, 0x144)
MAC_ADDRESS(0x152924, 0x210)  // sole retail caller + two flags/error output
OD_ADDRESS(0x640670, 0x210)
DC_LOC(298, 30)
bool ResourceManager::Open(bool open_sprites, bool open_bitmaps,
                           t_open_errors* errorCode)
{
    try {
        std::vector<t_lod_index> openedArchives;
        openedArchives.reserve(lodCount);

        try {
            TResourceArchiveContext* context =
                &g_resourceArchiveProfiles[g_installedGameContext];

            if (open_sprites) {
                unsigned int remaining = context->m_sprites.m_count;
                const int* archive = context->m_sprites.m_indices;
                do {
                    int archiveIndex = *archive;
                    if (!openArchiveResource(archiveIndex)) {
                        if (archiveIndex == lodSprite)
                            throw openErrorRequiredArchive;
                        else
                            throw openErrorGeneric;
                    }
                    ++archive;
                } while (--remaining > 0);
            }

            if (open_bitmaps) {
                unsigned int remaining = context->m_bitmaps.m_count;
                const int* archive = context->m_bitmaps.m_indices;
                do {
                    int archiveIndex = *archive;
                    if (!openArchiveResource(archiveIndex)) {
                        if (archiveIndex == lodBitmap)
                            throw openErrorRequiredArchive;
                        else
                            throw openErrorGeneric;
                    }
                    ++archive;
                } while (--remaining > 0);
            }

        } catch (...) {
            while (!openedArchives.empty()) {
                t_lod_index archiveIndex = openedArchives.back();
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
TGenericResource* ResourceManager::loadGenericResourceData(const char* name,
                                                           TAbstractFile* stream,
                                                           int fileSize)
{
    TAutoArrayPtr<char> data(new char[fileSize]);
    stream->read(data.get(), fileSize);
    return new TGenericResource(name, fileSize, data.get());
}

TGenericResource* ResourceManager::loadGenericResource(const char* name)
{
    FILE* file = fopen((LODPath + name).c_str(), "rb");

    if (file) {
        TGenericResource* result;
        try {
            fseek(file, 0, SEEK_END);
            int fileSize = ftell(file);
            fseek(file, 0, SEEK_SET);

            t_stdio_file_adapter stream(file);
            result = loadGenericResourceData(name, &stream, fileSize);
        }
        catch (...) {
            fclose(file);
            throw;
        }
        fclose(file);
        return result;
    }

    LODFile* lodFile = findBitmapResource(name);

    if (lodFile) {
        LODEntry* entry = lodFile->getItemIndex(name);
        int fileSize = entry->size;
        t_lod_file_adapter stream(lodFile);
        return loadGenericResourceData(name, &stream, fileSize);
    }
    return NULL;
}

DC_ADDRESS(0x121a2c, 0x9c)
DC_LOC(438, 98)
TGenericResource* ResourceManager::GetResource(const char* name)
{
    TGenericResource* cached = static_cast<TGenericResource*>(GetFromCache(name));
    if (cached)
        return cached;

    TGenericResource* loaded = loadGenericResource(name);
    if (loaded)
        AddToCache(loaded);
    else
        reportMissingTypedResource("GetResource", RType_data, name);
    return loaded;
}

VA_COMPGEN(0x0055a7a0, 0x21, SCALAR_DELETING_DTOR,
           t_stdio_file_adapter)
VA_COMPGEN(0x0055a7d0, 0x21, SCALAR_DELETING_DTOR,
           t_lod_file_adapter)

// The findBitmapResource helper serves name and default.pcx (both calls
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
    Bitmap816* result = static_cast<Bitmap816*>(GetFromCache(name));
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
            AddToCache(result);
        return result;
    }

    LODFile* lodFile = findBitmapResource(name);

    if (!lodFile) {
        reportMissingTypedResource(
            DATA_COMPGEN(0x00683030, getBitmap816ErrorContext,
                         "GetBitmap816"),
            RType_bitmap, name);

        // Each loader owns its fallback name as .rdata array storage
        // (two separate "default.pal" copies).
        DATA(0x0064108c) static const char fallbackName[] = "default.pcx";
        lodFile = findBitmapResource(fallbackName);

        if (!lodFile) {
            reportMissingTypedResource(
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
            &palette16, bmpHeader.DataSize);
        if (result)
            result->SetPalette(&palette24);
    }

    if (result)
        AddToCache(result);

    return result;
}

// Loki h3maped 0x0818ed60 places this getter between GetBitmap816 and
// GetBitmap16. Complete keeps the getter's fallback array between theirs
// in all three images. Its loose-file path follows the Windows siblings.
Bitmap24Bit* ResourceManager::GetBitmap24(const char* name)
{
    Bitmap24Bit* result = static_cast<Bitmap24Bit*>(GetFromCache(name));
    if (result)
        return result;

    FILE* file = fopen((LODPath + name).c_str(), "rb");
    if (file) {
        fclose(file);
        result = new Bitmap24Bit(name, LODPath.c_str());
        if (result)
            AddToCache(result);
        return result;
    } else {
        LODFile* lodFile = findBitmapResource(name);
        if (!lodFile) {
            reportMissingTypedResource("GetBitmap24", RType_bitmap24, name);
            DATA(0x00641098) static const char fallbackName[] = "dfault24.pcx";
            lodFile = findBitmapResource(fallbackName);
            if (!lodFile) {
                // As in GetBitmap816 and SoD 3.1 /Od (0x641500); Loki's
                // second report names the requested resource instead.
                reportMissingTypedResource("GetBitmap24", RType_bitmap24, fallbackName);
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

VA(0x0055ac40, 0x388)
MAC_ADDRESS(0x152fc8, 0x1b4)
OD_ADDRESS(0x6417c0, 0x3e5)
Bitmap16Bit* ResourceManager::loadBitmap16(const char* name)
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
        LODFile* lodFile = findBitmapResource(name);

        if (!lodFile) {
            reportMissingTypedResource(
                DATA_COMPGEN(0x00683040, loadBitmap16ErrorContext,
                             "GetBitmap16"),
                RType_bitmap16, name);

            DATA(0x006410a8) static const char fallbackName[] = "dfault24.pcx";
            lodFile = findBitmapResource(fallbackName);

            if (!lodFile) {
                reportMissingTypedResource(
                    DATA_COMPGEN(0x00683040, loadBitmap16ErrorContext,
                                 "GetBitmap16"),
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

// This getter family is one retail template: only the load callee and
// result type differ, and AddToCache takes the std::pair conversion. One
// local holds the cached and then the loaded resource, as the /Od SoD 3.1
// bodies (0x641ca0...) keep a single slot for both.
// Complete removes ignore_cache: the body always performs the shared cache
// lookup before loading.
VA(0x0055afd0, 0x8A)
MAC_ADDRESS(0x153204, 0x54)
OD_ADDRESS(0x641ca0, 0x4e)
Bitmap16Bit* ResourceManager::GetBitmap16(const char* name)
{
    Bitmap16Bit* result = static_cast<Bitmap16Bit*>(GetFromCache(name));
    if (result)
        return result;

    result = loadBitmap16(name);
    if (result)
        AddToCache(result);
    return result;
}

// Mac retains this reader before loadPalette; Complete inlines it in both
// its loose-file and archive paths. The helper name is inferred from the
// neighboring loadPalette24Data operation.
MAC_ADDRESS(0x153258, 0x104)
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

VA(0x0055b060, 0x377)
MAC_ADDRESS(0x15335c, 0x84)  // public GetPalette callee + retail conversion tuple
OD_ADDRESS(0x641eb0, 0x188)
TPalette16* ResourceManager::loadPalette(const char* name)
{
    FILE* file = fopen((LODPath + name).c_str(), "rb");

    if (file) {
        TPalette16* result;
        try {
            t_stdio_file_adapter stream(file);
            result = loadPaletteData(name, &stream);
        }
        catch (...) {
            fclose(file);
            throw;
        }
        fclose(file);
        return result;
    }

    LODFile* lodFile = findBitmapResource(name);

    if (!lodFile) {
        reportMissingTypedResource(
            DATA_COMPGEN(0x0068304c, loadPaletteErrorContext,
                         "GetPalette"),
            RType_palette, name);

        DATA(0x006410b8) static const char fallbackName[] = "default.pal";
        lodFile = findBitmapResource(fallbackName);

        if (!lodFile) {
            reportMissingTypedResource(
                DATA_COMPGEN(0x0068304c, loadPaletteErrorContext,
                             "GetPalette"),
                RType_palette, fallbackName);
            return NULL;
        }
    }

    t_lod_file_adapter stream(lodFile);
    return loadPaletteData(name, &stream);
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
    TPalette16* result = static_cast<TPalette16*>(GetFromCache(name));
    if (result)
        return result;

    result = loadPalette(name);
    if (result)
        AddToCache(result);
    return result;
}

// The retained Mac helper owns the header/RGBA buffers, reads both from the
// common stream, constructs a palette and applies saturation; its first
// argument is unused.
MAC_ADDRESS(0x153434, 0xa8)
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

// Mac's archive-only port calls findBitmapResource for the requested name
// and default.pal, then loadPalette24Data through an 8-byte LOD stream
// adapter; Complete also opens loose FILE resources and reports missing
// resources. Both helpers are inlined here; loadPalette24Data owns the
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
            result = loadPalette24Data(name, &stream);
        }
        catch (...) {
            fclose(file);
            throw;
        }
        fclose(file);
        return result;
    }

    LODFile* lodFile = findBitmapResource(name);

    if (!lodFile) {
        reportMissingTypedResource(
            DATA_COMPGEN(0x0068304c, loadPaletteErrorContext, "GetPalette"),
            RType_palette, name);

        DATA(0x006410c4) static const char fallbackName[] = "default.pal";
        lodFile = findBitmapResource(fallbackName);

        if (!lodFile) {
            reportMissingTypedResource(
                DATA_COMPGEN(0x0068304c, loadPaletteErrorContext,
                             "GetPalette"),
                RType_palette, fallbackName);
            return NULL;
        }
    }

    // Complete routes Dreamcast's two direct LODFile::read calls through the
    // t_lod_file_adapter::Read receiver.
    t_lod_file_adapter stream(lodFile);
    return loadPalette24Data(name, &stream);
}

// Dreamcast's older GetFont body records a TFontSpec local and calls the
// reference-taking font::SetPalette; *palette is passed directly.
VA(0x0055b750, 0x17A)
MAC_ADDRESS(0x153560, 0x260)
OD_ADDRESS(0x642430, 0x202)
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
            palette->dispose();
            throw;
        }
        palette->dispose();
    }

    return result.release();
}

// Mac's archive-only port calls findBitmapResource for name/default.fnt
// before getItemIndex(name) and loadFontData; Complete also opens loose
// FILE resources. Both findBitmapResource calls are inlined here.
VA(0x0055b8d0, 0x229)
MAC_ADDRESS(0x1538a8, 0x9c)
OD_ADDRESS(0x6426c0, 0x1db)
font* ResourceManager::loadFont(const char* name)
{
    FILE* file = fopen((LODPath + name).c_str(), "rb");

    if (file) {
        font* result;
        try {
            fseek(file, 0, SEEK_END);
            int fileSize = ftell(file);
            fseek(file, 0, SEEK_SET);

            t_stdio_file_adapter stream(file);
            result = loadFontData(name, &stream, fileSize);
        }
        catch (...) {
            fclose(file);
            throw;
        }
        fclose(file);
        return result;
    }

    LODFile* lodFile = findBitmapResource(name);

    if (!lodFile) {
        reportMissingTypedResource(
            DATA_COMPGEN(0x00683058, loadFontErrorContext, "GetFont"),
            RType_font, name);

        DATA(0x006410d0) static const char fallbackName[] = "default.fnt";
        lodFile = findBitmapResource(fallbackName);

        if (!lodFile) {
            reportMissingTypedResource(
                DATA_COMPGEN(0x00683058, loadFontErrorContext, "GetFont"),
                RType_font, fallbackName);
            return NULL;
        }
    }

    LODEntry* entry = lodFile->getItemIndex(name);
    int fileSize = entry->size;
    t_lod_file_adapter stream(lodFile);
    return loadFontData(name, &stream, fileSize);
}

VA(0x0055bb00, 0x8A)
DC_ADDRESS(0x121fac, 0xe0)
MAC_ADDRESS(0x153944, 0x54)
OD_ADDRESS(0x642920, 0x4e)
DC_LOC(1221, 125)
font* ResourceManager::GetFont(const char* name)
{
    font* result = static_cast<font*>(GetFromCache(name));
    if (result)
        return result;

    result = loadFont(name);
    if (result)
        AddToCache(result);
    return result;
}

// Mac retains this reader before loadText; Complete inlines it in its file
// and archive branches.
MAC_ADDRESS(0x153998, 0xb4)
TTextResource* ResourceManager::loadTextData(const char* name,
                                             TAbstractFile* stream,
                                             int fileSize)
{
    TAutoArrayPtr<char> data(new char[fileSize]);
    stream->read(data.get(), fileSize);
    return new TTextResource(name, fileSize, data.get());
}

VA(0x0055bb90, 0x240)
MAC_ADDRESS(0x153a4c, 0x8c)
OD_ADDRESS(0x642a90, 0x1b1)
TTextResource* ResourceManager::loadText(const char* name)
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
            result = loadTextData(name, &stream, fileSize);
        }
        catch (...) {
            fclose(file);
            throw;
        }
        fclose(file);
        return result;
    }

    LODFile* lodFile = findBitmapResource(name);

    if (!lodFile) {
        reportMissingTypedResource(
            DATA_COMPGEN(0x00683060, loadTextErrorContext, "GetText"),
            RType_text, name);
        return NULL;
    }

    LODEntry* entry = lodFile->getItemIndex(name);
    int fileSize = entry->size;
    t_lod_file_adapter stream(lodFile);
    return loadTextData(name, &stream, fileSize);
}

VA(0x0055bdd0, 0x8A)
DC_ADDRESS(0x12208c, 0xd8)
MAC_ADDRESS(0x153ad8, 0x54)
OD_ADDRESS(0x642cb0, 0x4e)
DC_LOC(1356, 95)
TTextResource* ResourceManager::GetText(const char* name)
{
    TTextResource* result = static_cast<TTextResource*>(GetFromCache(name));
    if (result)
        return result;

    result = loadText(name);
    if (result)
        AddToCache(result);
    return result;
}

// Mac retains the corresponding spreadsheet reader.
MAC_ADDRESS(0x153b2c, 0xb4)
TSpreadsheetResource* ResourceManager::loadSpreadsheetData(
    const char* name, TAbstractFile* stream, int fileSize)
{
    TAutoArrayPtr<char> data(new char[fileSize]);
    stream->read(data.get(), fileSize);
    return new TSpreadsheetResource(name, fileSize, data.get());
}

VA(0x0055be60, 0x240)
MAC_ADDRESS(0x153be0, 0x8c)
OD_ADDRESS(0x642e20, 0x1b1)
TSpreadsheetResource* ResourceManager::loadSpreadsheet(const char* name)
{
    FILE* file = fopen((LODPath + name).c_str(), "rb");

    if (file) {
        TSpreadsheetResource* result;
        try {
            fseek(file, 0, SEEK_END);
            int fileSize = ftell(file);
            fseek(file, 0, SEEK_SET);

            t_stdio_file_adapter stream(file);
            result = loadSpreadsheetData(name, &stream, fileSize);
        }
        catch (...) {
            fclose(file);
            throw;
        }
        fclose(file);
        return result;
    }

    LODFile* lodFile = findBitmapResource(name);

    if (!lodFile) {
        reportMissingTypedResource(
            DATA_COMPGEN(0x00683068, loadSpreadsheetErrorContext,
                         "GetSpreadsheet"),
            RType_text, name);
        return NULL;
    }

    LODEntry* entry = lodFile->getItemIndex(name);
    int fileSize = entry->size;
    t_lod_file_adapter stream(lodFile);
    return loadSpreadsheetData(name, &stream, fileSize);
}

VA(0x0055c0a0, 0x8A)
DC_ADDRESS(0x122164, 0x98)
MAC_ADDRESS(0x153c6c, 0x54)
OD_ADDRESS(0x643040, 0x4e)
DC_LOC(1461, 96)
TSpreadsheetResource* ResourceManager::GetSpreadsheet(const char* name)
{
    TSpreadsheetResource* result = static_cast<TSpreadsheetResource*>(GetFromCache(name));
    if (result)
        return result;

    result = loadSpreadsheet(name);
    if (result)
        AddToCache(result);
    return result;
}

// The direct Win32 file read replaces Dreamcast's separate data/header
// outputs. The buffer is a TAutoArrayPtr<char> and the walk names the
// archive index before its descriptor, as SoD 3.1 /Od (0x6430b0) has them.
VA(0x0055c130, 0x28F)
DC_ADDRESS(0x1221fc, 0xe4)
MAC_ADDRESS(0x153cc0, 0x144)  // dc GetSoundFile + caller/record layout
DC_LOC(1566, 37)
bool ResourceManager::GetSoundFile(const char* localName,
                                   TAutoArrayPtr<char>& data,
                                   int* size)
{
    std::string soundName = localName;
    std::string::size_type extension = soundName.find('.');
    if (extension != std::string::npos)
        soundName.erase(extension);

    TResourceArchiveContext& context =
        g_resourceArchiveProfiles[g_installedGameContext];
    unsigned int remaining = context.m_sounds.m_count;
    const int* archive = context.m_sounds.m_indices;

    do {
        int archiveIndex = *archive;
        TSoundHeaderDescriptor& descriptor =
            g_soundHeaderDescriptors[archiveIndex];
        for (int x = 0; x < *descriptor.m_count; ++x) {
            if (stricmp((*descriptor.m_sounds)[x].filename,
                        soundName.c_str()))
                continue;

            SoundHeaderStruct& header = (*descriptor.m_sounds)[x];
            *size = header.size;
            data = TAutoArrayPtr<char>(new char[*size]);
            SetFilePointer(*descriptor.m_file, header.offset, NULL,
                           FILE_BEGIN);
            DWORD bytesRead;
            ReadFile(*descriptor.m_file, data.get(), *size, &bytesRead, NULL);
            return true;
        }
        ++archive;
        --remaining;
    } while (remaining > 0);

    return false;
}

namespace ResourceManager {
sample* loadSample(const char* name);
}

// loadSample's two reports go through the shared diagnostic. Do not paste
// that helper's body back here or add an inline-depth control. The caller
// names its context (SoD 3.1 /Od 0x643630 takes it as the first argument).
static void reportMissingSample(const char* context, const char* name)
{
    reportMissingResource(
        context, DATA_COMPGEN(0x00683084, sampleResourceKind, "sfx"), name);
}

VA(0x0055c3c0, 0x356)
MAC_ADDRESS(0x153e04, 0x108)  // GetSample callee + GetSoundFile/default.wav graph
OD_ADDRESS(0x643300, 0x28d)
sample* ResourceManager::loadSample(const char* name)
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
    if (!GetSoundFile(name, data, &size)) {
        reportMissingSample(
            DATA_COMPGEN(0x00683078, getSampleErrorContext, "GetSample"),
            name);
        DATA(0x006410dc) static const char fallbackName[] = "default.wav";
        if (!GetSoundFile(fallbackName, data, &size)) {
            reportMissingSample(
                DATA_COMPGEN(0x00683078, getSampleErrorContext, "GetSample"),
                fallbackName);
            return NULL;
        }
    }

    return new sample(name, data.get(), size, 0, 127, 1);
}

VA(0x0055c720, 0x8A)
DC_ADDRESS(0x1222e0, 0x40)
MAC_ADDRESS(0x153f78, 0x54)
OD_ADDRESS(0x6436f0, 0x4e)
DC_LOC(1606, 86)
sample* ResourceManager::GetSample(const char* name)
{
    sample* result = static_cast<sample*>(GetFromCache(name));
    if (result)
        return result;

    result = loadSample(name);
    if (result)
        AddToCache(result);
    return result;
}

// Complete moved DEF parsing from CSprite::SpriteDataReload into getSprite,
// which inlines this body (deleting the old palette and constructing from
// the new value); the inline keyword is a source-model inference.
// Complete's palette copy interface takes a pointer, where DC takes a ref.
// SoD 3.1 /Od GetSprite (0x643760) instead calls CSprite::SetPalette
// (TPalette16&) and a 24-bit CSprite member of the same shape (0x645950);
// any declaration of that member in csprite.h moves TCampaignBrief's
// constructor in Complete (99.82%), so these helpers stay.
DC_ADDRESS(0x073b64, 0x48)
DC_LOC(978, 7)  // csprite.cpp
inline void addPal16(CSprite* sprite, const TPalette16* pal)
{
    if (sprite->p)
        delete sprite->p;
    sprite->p = new TPalette16(pal);
}

DC_ADDRESS(0x073bac, 0x48)
DC_LOC(986, 9)  // csprite.cpp
inline void addPal24(CSprite* sprite, const TPalette24* pal)
{
    if (sprite->p24)
        delete sprite->p24;
    sprite->p24 = new TPalette24(pal);
}

// Dreamcast proves the cache calls, archive load and local name Sdef; its
// frame decoder is platform-specific. The completed Linux loader supplies
// typed 13-byte frame names, indexed sequence/frame traversal and the advancing
// DEF cursor. Together these reproduce all map-editor retail bytes; the game
// retains its canonical cache/resource helpers (97.9790% until 2026-12-11,
// below; the residual was frame-name load scheduling in the expanded cache
// lookup and compact-frame constructor). Separate frame initialization and AddFrame status
// assignment are byte-flat; caching the name across allocation worsens both
// images. Mac reloads that table after allocation, supporting repeated indexing.
// Mac 0x153fcc..0x1545e4 independently supports the same DEF decoding and
// palette helpers. Its TempNewHandle/NewHandle buffer adapter remains an
// unresolved platform difference; Windows uses ordinary new[]/delete[].
// 2026-11-28, measured in all three images: a frame-name local declared
// just before the cache lookup is flat in the game and takes h3maped's
// exact copy to 98.47%; pointer arithmetic for the name and passing the
// sequence number unnamed to AllocateSeq are flat everywhere. The game's
// residual is the operand order of `index * 13 + names` (retail copies the
// index and adds the loaded table), a C2 expression-rank state like the one
// type_dialog_icon::set had.
// 2026-12-06 (game): compile-m gives no declaration state above 97.98. An
// inline accessor returning the name (m_frameNames[index], or the table
// cast to char* plus index * 13) is flat at all three uses, as is the
// index written first. A getter returning the name table at one
// constructor arm gives 98.75: the cache lookup and the other arm then
// take retail's registers, but that arm loads the table early where retail
// (and the plain member read) loads it late, so it is not the source. The
// table getter at the cache lookup 96.42, at both arms 96.97; a name or
// table local shared with either arm 94.56..96.05.
// 2026-12-10: the /Od SoD 3.1 body (0x643760) declares Sdef ahead of the
// buffer, takes the DEF cursor before the archive read, keeps AddFrame's
// result and starts the frame pointer at NULL: its frame layout, flat in
// all three images. It has none of the decode statements; leaving out the
// sequence header's two self-assignments costs 97.98 -> 96.17 here, and
// the other groups are flat. Its palette setters are CSprite members
// (0x4d7dc0, 0x645950), also flat.
// 2026-12-11 (lane FA): 97.98 -> 100 with the two things the /Od body says
// together. findSpriteResource in its /Od shape (above), and no decode
// statement on Windows: the Mac byte swaps are PowerPC-only source, as the
// frame-offset loop already was, not `x = (x)` assignments. Either alone is
// lower (the /Od search with the sequence header's two self-assignments
// 97.20, one of them 96.17). The rank trace named the state: the frame-name
// sum is `index * 13` (an expression symbol) plus the table loaded through
// a strength-reduced pointer, whose hash is its key's low two bits; the
// lookup's pointer needed them 0 or 1 and the constructor arms' 2 or 3,
// which is a count of value-numbered expressions, i.e. source
// (regalloc.md, "Which AND operand a HasBuilding chain overwrites").
VA(0x0055c7b0, 0x743)
VA_AT(h3maped, 0x004dcd20, 0x5e6)
DC_ADDRESS(0x122320, 0x112)
MAC_ADDRESS(0x153fcc, 0x618)  // anchor-caller/body records; wall
OD_ADDRESS(0x643760, 0x931)
DC_LOC(1888, 182)
CSprite* ResourceManager::GetSprite(const char* name)
{
    CSprite* sprite = static_cast<CSprite*>(GetFromCache(name));
    if (sprite)
        return sprite;

    LODFile* lodFile = findSpriteResource(name);

    if (!lodFile) {
#ifdef _WIN32
        // Complete reports failed archive lookups; Mac retries without a reporter.
        reportMissingSpriteResource(
            DATA_COMPGEN(0x00683088, getSpriteErrorContext, "GetSprite"),
            RType_sprite, name);
#endif

        lodFile = findSpriteResource(name);

        if (!lodFile) {
#ifdef _WIN32
            reportMissingSpriteResource(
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

    TSpriteDataHeader* sequences =
        new TSpriteDataHeader[Sdef.numseqs];

    int sequenceIndex;
    for (sequenceIndex = 0;
         sequenceIndex < Sdef.numseqs;
         ++sequenceIndex) {
        memcpy(&sequences[sequenceIndex], definitionPosition, sizeof(TSpriteDataHeader));
#if defined(__POWERPC__)
        sequences[sequenceIndex].m_sequenceNumber = LITTLE_ENDIAN_LONG(sequences[sequenceIndex].m_sequenceNumber);
        sequences[sequenceIndex].m_numFrames = LITTLE_ENDIAN_LONG(sequences[sequenceIndex].m_numFrames);
#endif
        definitionPosition += sizeof(TSpriteDataHeader);

        sequences[sequenceIndex].m_frameNames = new char[sequences[sequenceIndex].m_numFrames][13];
        memcpy(sequences[sequenceIndex].m_frameNames, definitionPosition,
               sequences[sequenceIndex].m_numFrames * 13);
        definitionPosition += sequences[sequenceIndex].m_numFrames * 13;

        sequences[sequenceIndex].m_frameOffsets = new int[sequences[sequenceIndex].m_numFrames];
        memcpy(sequences[sequenceIndex].m_frameOffsets, definitionPosition,
               sequences[sequenceIndex].m_numFrames * sizeof(int));
        definitionPosition += sequences[sequenceIndex].m_numFrames * sizeof(int);
#if defined(__POWERPC__)
        // Mac 154198..1541b8 decodes each acquired frame offset; retail
        // Windows has no corresponding offset traversal after its copy.
        for (int offsetIndex = 0; offsetIndex < sequences[sequenceIndex].m_numFrames; ++offsetIndex)
            sequences[sequenceIndex].m_frameOffsets[offsetIndex] =
                LITTLE_ENDIAN_LONG(sequences[sequenceIndex].m_frameOffsets[offsetIndex]);
#endif
    }

    for (sequenceIndex = 0;
         sequenceIndex < Sdef.numseqs;
         ++sequenceIndex) {
        // Retail saves this value before allocateSeq and retains it through
        // frame acquisition; Mac 15421c/154410 likewise owns it in r22.
        int sequenceNumber = sequences[sequenceIndex].m_sequenceNumber;
        sprite->AllocateSeq(sequenceNumber, sequences[sequenceIndex].m_numFrames);

        for (int frameIndex = 0; frameIndex < sequences[sequenceIndex].m_numFrames;
             ++frameIndex) {
            TCompactSpriteFrameHeader compactHeader;
            TCroppedSpriteFrameHeader croppedHeader;
            unsigned char* frameData;
            int added;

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
#if defined(__POWERPC__)
                croppedHeader.m_dataSize = LITTLE_ENDIAN_LONG(croppedHeader.m_dataSize);
                croppedHeader.m_encoding = TEncodingMethod(LITTLE_ENDIAN_LONG(croppedHeader.m_encoding));
                croppedHeader.m_width = LITTLE_ENDIAN_LONG(croppedHeader.m_width);
                croppedHeader.m_height = LITTLE_ENDIAN_LONG(croppedHeader.m_height);
                croppedHeader.m_croppedWidth = LITTLE_ENDIAN_LONG(croppedHeader.m_croppedWidth);
                croppedHeader.m_croppedHeight = LITTLE_ENDIAN_LONG(croppedHeader.m_croppedHeight);
                croppedHeader.m_croppedX = LITTLE_ENDIAN_LONG(croppedHeader.m_croppedX);
                croppedHeader.m_croppedY = LITTLE_ENDIAN_LONG(croppedHeader.m_croppedY);
#endif
                frameData = new unsigned char[croppedHeader.m_dataSize];
                memcpy(frameData, fileData + (sequences[sequenceIndex].m_frameOffsets[frameIndex] + sizeof(croppedHeader)),
                       croppedHeader.m_dataSize);
            } else {
                memcpy(&compactHeader, definitionPosition,
                       sizeof(compactHeader));
#if defined(__POWERPC__)
                compactHeader.m_dataSize = LITTLE_ENDIAN_LONG(compactHeader.m_dataSize);
                compactHeader.m_encoding = LITTLE_ENDIAN_LONG(compactHeader.m_encoding);
                compactHeader.m_width = LITTLE_ENDIAN_LONG(compactHeader.m_width);
                compactHeader.m_height = LITTLE_ENDIAN_LONG(compactHeader.m_height);
#endif
                definitionPosition += sizeof(compactHeader);
                frameData = new unsigned char[compactHeader.m_dataSize];
                memcpy(frameData,
                       fileData + sequences[sequenceIndex].m_frameOffsets[frameIndex],
                       compactHeader.m_dataSize);
            }

            CSpriteFrame* frame = NULL;
            frame = static_cast<CSpriteFrame*>(GetFromCache(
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
                    // header's encoding, which this arm never read (the
                    // map editor's copy of this function is exact).
                    frame = new CSpriteFrame(
                        sequences[sequenceIndex].m_frameNames[frameIndex],
                        compactHeader.m_width, compactHeader.m_height,
                        frameData, compactHeader.m_dataSize,
                        croppedHeader.m_encoding);
                }

                AddToCache(frame);
            }

            added = sprite->AddFrame(sequenceNumber, frame);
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

    TPalette24 palette24(reinterpret_cast<unsigned char*>(Sdef.pal));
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
        source->dispose();
    } else {
        reportMissingTypedResource(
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
        reportMissingTypedResource("GetBackdrop24", RType_bitmap, resName);
    }
}

VA(0x0055cf50, 0x83)
DC_ADDRESS(0x122484, 0x16)
MAC_ADDRESS(0x154660, 0x20)
OD_ADDRESS(0x644400, 0x1c)
DC_LOC(2110, 2)
LODFile* ResourceManager::PointToSpriteResource(const char* name)
{
    return findSpriteResource(name);
}

VA(0x0055cfe0, 0x83)
DC_ADDRESS(0x1224b4, 0x16)
MAC_ADDRESS(0x154680, 0x20)  // bitmap-field twin of PointToSpriteResource
OD_ADDRESS(0x644430, 0x1c)
DC_LOC(2120, 2)
LODFile* ResourceManager::PointToBitmapResource(const char* name)
{
    return findBitmapResource(name);
}

// Complete walks the context's bitmap archive indices until it finds the
// entry. Mac 0x1546a0 loads that index list. The walk counts down without
// testing the count (SoD 3.1 /Od 0x644460); that discarded countdown is
// what leaves retail's unused context-row address at 0x55d086 (96.77%
// without it).
VA(0x0055d070, 0x5C)
DC_ADDRESS(0x1224e4, 0x4c)
MAC_ADDRESS(0x1546a0, 0x88)  // retail archive-list walk + dc/hd name corroboration
OD_ADDRESS(0x644460, 0x7a)
DC_LOC(2130, 2)
int ResourceManager::GetBitmapResourceSize(const char* name)
{
    TResourceArchiveContext& context =
        g_resourceArchiveProfiles[g_installedGameContext];
    int remaining = context.m_bitmaps.m_count;
    const int* archive = context.m_bitmaps.m_indices;

    for (;;) {
        LODFile* file = &g_resourceLodArchives[*archive].m_file;
        LODEntry* entry = file->getItemIndex(name);
        if (entry)
            return entry->size;
        ++archive;
        --remaining;
    }
}

VA(0x0055d0d0, 0x11)
DC_ADDRESS(0x1224cc, 0x18)
MAC_ADDRESS(0x154728, 0x20)  // caller-family merge + explicit LOD receiver/ret 4
OD_ADDRESS(0x644500, 0x20)
DC_LOC(2125, 2)
int ResourceManager::ReadFromBitmapResource(LODFile* resource, void* data,
                                             int numBytes)
{
    return resource->read(data, numBytes);
}

// Expunge and Report stand behind the bitmap-resource helpers, as Mac has
// Expunge (0x154748, behind ReadFromBitmapResource's 0x154728) and the map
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
        fprintf(file, "%13s: %13s 0x%08x %d\n", position->first.getName(),
                value->get_Name(), value->get_resType(), value->GetReferenceCount());
    }

    fclose(file);
    return true;
}

VA(0x0055d0f0, 0xA1)
MAC_ADDRESS(0x1547c4, 0x78)  // resource vslot 1 + cache-key/lower-bound proof
OD_ADDRESS(0x644740, 0x27a)
void resource::dispose()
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
void CSprite::dispose()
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
                        image->dispose();
                }
            }
        }
        resource::dispose();
    }
}

VA_COMPGEN(0x0055D2C0, 0xBE, CLASS_CTOR, map)

VA_COMPGEN(0x0055d380, 0x2C, MAP_INSERT, TCacheMapKey)

VA_COMPGEN(0x0055d3b0, 0x56, MAP_FIND, TCacheMapKey)

VA_COMPGEN(0x0055e330, 0x56, TREE_FIND, TCacheMapKey)

VA_COMPGEN(0x0055dbc0, 0x12D, TREE_INSERT, TCacheMapKey)

VA_COMPGEN(0x0055e7e0, 0x301, TREE_NODE_INSERT, TCacheMapKey)

VA_COMPGEN(0x0055ec30, 0xB3, TREE_CONST_ITERATOR_DEC, TCacheMapKey)

VA_COMPGEN(0x0055d410, 0x117, CLASS_CTOR, basic_ostringstream)

VA_COMPGEN(0x0055d630, 0x1AD, STRINGBUF_OVERFLOW, char)

VA_COMPGEN(0x0055db40, 0x7D, IMPLICIT_DTOR, basic_stringbuf)

// The resource cache's own map teardown helper (keyed on TCacheMapKey), and
// the two remaining stringbuf members.
VA_COMPGEN(0x0055e760, 0x7E, TREE_ERASE, TCacheMapKey)

VA_COMPGEN(0x0055eaf0, 0xDC, STRINGBUF_INIT, char)

VA_COMPGEN(0x0055E390, 0xA3, TREE_CONST_ITERATOR_INC, TCacheMapKey)

VA_COMPGEN(0x0055e740, 0x17, TREE_LOWER_BOUND, TCacheMapKey)

VA_COMPGEN(0x0055ebd0, 0x5A, TREE_LBOUND, TCacheMapKey)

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

VA_COMPGEN(0x0055dcf0, 0x50F, TREE_ERASE_ITERATOR, TCacheMapKey)

// COMDAT pairing: _Tree<TCacheMapKey, resource*>::erase(first, last).
VA_COMPGEN(0x0055e200, 0x121, TREE_ERASE_RANGE, TCacheMapKey)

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
