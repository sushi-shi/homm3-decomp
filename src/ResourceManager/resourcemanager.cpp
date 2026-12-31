#include "resrce.h"
#include <string>
#include "platform.h"
#include "palette.h"

#include <assert.h>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <utility>
#include <vector>

#include "messages.h"
#include "resourcemanager.h"
#include "lodfile.h"
#include "expansion.h"
#include "modpicture.h"
#include "abstractfile.h"
#include "genericresource.h"
#include "font.h"
#include "bitmap24.h"
#include "bitmap16.h"
#include "bitmap816.h"
#include "cspriteframe.h"
#include "resourcemanager_sprite_headers.h"
#include "csprite.h"
#include "resourcemanager_archive.h"
#include "autoarrayptr.h"
#include "resourceptr.h"
#include "videogamestate.h"
#include "textresource.h"
#include "armygrp.h"
#include "hsv.h"
#include "spell_type.h"
#include "text_compare.h"
#include "Platform/File.h"
#include "Platform/Folder.h"
#include "Platform/Notice.h"
#include "Platform/OpenFile.h"
#include "Platform/Thread.h"

namespace ResourceManager {
// Give the resource readers a common input stream for disk files and
// entries selected in a LOD archive. Both adapters are read-only.
namespace {
class t_stdio_file_adapter : public TAbstractFile {
public:
    explicit t_stdio_file_adapter(FILE* value) : m_file(value) {}

    virtual u32 read(void* data, u32 size);
    virtual u32 write(const void*, u32);

    FILE* m_file;
};

class t_lod_file_adapter : public TAbstractFile {
public:
    explicit t_lod_file_adapter(LODFile* value) : m_lodFile(value) {}

    virtual u32 read(void* data, u32 size);
    virtual u32 write(const void*, u32);

    LODFile* m_lodFile;
};

// Cache keys use the first fifteen characters of the name. The comparison
// ignores case. Resources of different types share this namespace.
class t_resource_name {
public:
    resource::TResourceName name;
    t_resource_name(const char* n)
    {
        strncpy(name, n, sizeof(name) - 1);
        name[sizeof(name) - 1] = 0;
    }
    operator const char*() const { return name; }
};

bool operator<(const t_resource_name& x, const t_resource_name& y);

typedef std::map<t_resource_name, resource*> TCacheMap;

resource* get_from_cache(const char* name);
void add_to_cache(resource* r);
TGenericResource* find_and_load_generic_resource(const char* name);
TGenericResource* load_generic_resource(const char* name, TAbstractFile& stream,
                                        i32 fileSize);
Bitmap16Bit* find_and_load_bitmap16(const char* name);
TPalette16* find_and_load_palette(const char* name);
TPalette16* load_palette(const char* name, TAbstractFile& stream);
TPalette24* load_palette24(const char* name, TAbstractFile& stream);
font* find_and_load_font(const char* name);
font* load_font(const char* name, TAbstractFile& stream, i32 fileSize);
TTextResource* find_and_load_text(const char* name);
TTextResource* load_text(const char* name, TAbstractFile& stream,
                         i32 fileSize);

TSpreadsheetResource* find_and_load_spreadsheet(const char* name);
TSpreadsheetResource* load_spreadsheet(const char* name,
                                       TAbstractFile& stream,
                                       i32 fileSize);
CSprite* load_sprite(const char* name, const u8* fileData, bool shared);
CSprite* cache_sprite(CSprite* sprite);
bool mod_replaces(const char* name);
}  // namespace
}

u32 ResourceManager::t_stdio_file_adapter::read(void* data, u32 size)
{
    return fread(data, 1, size, m_file);
}

u32 ResourceManager::t_stdio_file_adapter::write(const void*, u32)
{
    return 0;
}

u32 ResourceManager::t_lod_file_adapter::read(void* data, u32 size)
{
    return m_lodFile->read(data, size) ? 0 : size;
}

u32 ResourceManager::t_lod_file_adapter::write(const void*, u32)
{
    return 0;
}

namespace ResourceManager {
namespace {
enum t_lod_id {
    lodBitmap, lodSprite, lodAbBitmap, lodAbSprite,
    lodPatchBitmap, lodPatchSprite, lodAbPatchBitmap, lodAbPatchSprite,
    lodCount
};

// Each archive keeps its file open between resource requests.
struct t_lod_traits {
    const char* m_archiveName;
    LODFile m_file;

    t_lod_traits(const char* name)
        : m_archiveName(name)
    {
    }
};

t_lod_traits g_resourceLodArchives[lodCount] = {
    "h3bitmap.lod",
    "h3sprite.lod",
    "h3ab_bmp.lod",
    "h3ab_spr.lod",
    "h3pbitma.lod",
    "h3psprit.lod",
    "h3abp_bm.lod",
    "h3abp_sp.lod"
};
}
}

namespace ResourceManager {
namespace {
static std::string LODPath;

// The resource folders, by file name without regard to case.
struct t_file_name_less {
    bool operator()(const std::string& x, const std::string& y) const
    {
        return compareIgnoringCase(x.c_str(), y.c_str()) < 0;
    }
};

typedef std::map<std::string, std::string, t_file_name_less> TOverrideMap;
TOverrideMap g_overrideFiles;

bool g_hdCorrections = false;

// The file that a resource folder has under fileName for the named resource,
// or NULL. The one that a mod brings comes first, see mod_replaces.
const char* replacement_file(const char* fileName, const char* name)
{
    const char* path = FindOverrideFile(fileName);
    return path && !mod_replaces(name) ? path : NULL;
}

// The path of a resource's loose file: the file a resource folder has
// for the name, else the one in the Data folder.
std::string loose_file_path(const char* name)
{
    const char* path = replacement_file(name, name);
    return path ? std::string(path) : LODPath + name;
}

static std::string g_expansionDirectory;
LODFile g_expansion;
bool g_expansionOpen;
LODFile g_classes;
bool g_classesOpen;
// The window of a hero in 10SSkills, see TPictureOwner.
LODFile g_tenSkills;
bool g_tenSkillsOpen;

// Archives with the windows and pictures of the other mods, in the order of the
// original: the last mod of its list comes first, within a mod the first name of the
// alphabet, and all of them come before the archives of the game.
struct TModArchive {
    const char* mod;
    const char* name;
};
const TModArchive g_modArchives[] = {
    { "Secondary Skills Scrolling", "secskills.pac" },
    { "Difficulty Mod", "difficulty mod.pac" },
    { "Mixed Neutrals", "mixed neutrals.pac" },
    { "ERA Scripts", "ERA Scripts.pac" },
    { "TrainerX", "Custom_BF.pac" },
    { "TrainerX", "Trainer.pac" },
    { "WoG Fix Lite", "WF_Advanced.pac" },
    { "WoG Fix Lite", "WF_Archer_Bonus.pac" },
    { "WoG Fix Lite", "WF_Archer_Fixes.pac" },
    { "WoG Fix Lite", "WF_Archer_Removal.pac" },
    { "WoG Fix Lite", "WF_Archer_Supplement.pac" },
    { "WoG Fix Lite", "WF_creatures.pac" },
    { "WoG Fix Lite", "WF_Objects.pac" },
    { "WoG Fix Lite", "WF_Towns.pac" },
    { "WoG Fix Lite", "WoG FiX.pac" },
    { "WoG Scripts", "wog scripts.pac" },
    { "Game Enhancement Mod", "gem_hota.pac" },
    { "Game Enhancement Mod", "gem_interface.pac" },
    { "Spells Description", "SpDescr.pac" },
    { "BattleQueue", "BattleQueue.pac" },
    { "WoG", "campaigns_data.pac" },
    { "WoG", "era_InterfaceAssets.pac" },
    { "WoG", "wog_HotaCreatureBanks.pac" },
    { "WoG", "wog_HotaObjects.pac" },
    // Advanced Classes comes before them all while its classes are on (g_classes). If they
    // are off, only names that nobody else has come from here.
    { "Advanced Classes Mod", "advanced classes mod.pac" },
    { "Advanced Classes Mod", "warmachines.pac" }
};
enum { modArchiveCount = sizeof(g_modArchives) / sizeof(g_modArchives[0]),
       // The place of hmm35wog.pac.
       modArchivesBeforeWog = modArchiveCount - 4,
       classArchive = modArchiveCount - 2,
       modArchivesBeforeGame = classArchive };
LODFile g_mods[modArchiveCount];
bool g_modOpen[modArchiveCount];

// Sounds of the mods, in the format of Heroes3.snd. The first archive that has
// a name wins, and all of them come before the game's. Advanced Classes replaces
// a sound of the game, so its archive opens only together with the classes.
const TModArchive g_modSounds[] = {
    { "Advanced Classes Mod", "mm7sounds.snd" },
    { "ERA Scripts", "ERA Scripts.snd" },
    { "TrainerX", "Trainer.snd" },
    { "Game Enhancement Mod", "gem_sounds.snd" },
    { "WoG", "wog_objects.snd" },
    { "WoG", "wog.snd" }
};
enum { classSounds = 0 };
enum { modSoundCount = sizeof(g_modSounds) / sizeof(g_modSounds[0]) };
struct TModSoundFile {
    FILE* file;
    std::vector<SoundHeaderStruct> entries;
    TModSoundFile() : file(NULL) {}
    ~TModSoundFile() { clear(); }
    void clear()
    {
        if (file)
            fclose(file);
        file = NULL;
        entries.clear();
    }
} g_modSoundFiles[modSoundCount];

// Pictures that ERA shows instead of those in the archives. The first file that
// has a picture wins, in the order of the mods in the original. Those of
// Advanced Classes come before them all, but only if it is switched on.
struct TModZip {
    const char* mod;
    const char* name;
    TPictureOwner owner;
};
const TModZip g_modPictures[] = {
    { "Difficulty Mod", "diff_mod.zip", PicturesOfMods },
    { "ERA Scripts", "ERA Scripts.zip", PicturesOfMods },
    { "TrainerX", "TrainerX_png.zip", PicturesOfMods },
    { "WoG Fix Lite", "wog_fix_lite.zip", PicturesOfMods },
    { "WoG Fix Lite", "WogGraphicFix.zip", PicturesOfMods },
    { "WoG Scripts", "wog scripts.zip", PicturesOfMods },
    { "Game Enhancement Mod", "gem_png_data.zip", PicturesOfMods },
    { "WoG", "wog_main_menu_localization.zip", PicturesOfMenus },
    { "WoG", "wog_png_data.zip", PicturesOfMods },
    { "Random wallpaper", "rwm_png.zip", PicturesOfWallpapers },
    { "10SSkills", "10SSkills.zip", PicturesOfTenSkills },
    { "Advanced Classes Mod", "acm_mod.zip", PicturesOfClasses },
    { "Advanced Classes Mod", "acm_com.zip", PicturesOfClasses },
    { "Advanced Classes Mod", "acm_wm_mod.zip", PicturesOfClasses }
};
bool g_modPicturesOpen;

// WoG has two pictures of the game under names of its own (h3era.exe 0x65F518, 0x451879).
const char* modName(const char* name)
{
    return !compareIgnoringCase(name, "CrStkPu.pcx") ? "ZrStkPu.pcx" : !compareIgnoringCase(name, "AdStatHr.pcx") ? "ZPic001.pcx" : name;
}

LODFile* lookup_mod_resource(const char* name, i32 count = modArchiveCount)
{
    name = modName(name);
    for (i32 i = 0; i < count; ++i) {
        if (i == modArchivesBeforeWog && g_expansionOpen && g_expansion.pointAt(name))
            return &g_expansion;
        if (g_modOpen[i] && g_mods[i].pointAt(name))
            return &g_mods[i];
    }
    return NULL;
}

// Files that the game's own archives give first. The texts that WoG replaces are listed
// below (g_wogTexts), and the tables of the creatures are read apart from the game's.
bool gameFirst(const char* name)
{
    const char* kind = strrchr(name, '.');
    return kind && !compareIgnoringCase(kind, ".txt");
}

// The part of a path after its last separator, of either kind.
const char* name_in_path(const char* path)
{
    const char* name = path;
    for (; *path; ++path)
        if (*path == '\\' || *path == '/')
            name = path + 1;
    return name;
}

// The folder of that file, with its trailing separator, for the picture
// readers that take a folder and a name.
std::string loose_file_folder(const char* name)
{
    const char* path = replacement_file(name, name);
    if (!path)
        return LODPath;
    return std::string(path, name_in_path(path) - path);
}

// The whole file a resource folder has for the name, in a buffer the
// caller deletes; NULL when there is none or it is empty.
u8* read_override_file(const char* name)
{
    const char* path = replacement_file(name, name);
    if (!path)
        return NULL;
    FILE* file = platform::openFile(path, "rb");
    if (!file)
        return NULL;
    u8* data = NULL;
    fseek(file, 0, SEEK_END);
    const i32 size = static_cast<i32>(ftell(file));
    fseek(file, 0, SEEK_SET);
    if (size > 0) {
        data = new u8[size];
        if (fread(data, 1, size, file) != static_cast<size_t>(size)) {
            delete[] data;
            data = NULL;
        }
    }
    fclose(file);
    return data;
}

// A .bmp file of a resource folder. Only uncompressed 8-bit
// pictures with a palette and 24-bit ones are read.
//
//     BITMAPFILEHEADER  14 bytes: "BM", file size, offset of the pixels
//     BITMAPINFOHEADER  40 bytes or more: width, height, planes, bits,
//                       compression, ..., colors used
//     palette           8-bit only: blue, green, red, unused per color
//     pixels            rows from the bottom up, each padded to 4 bytes;
//                       24-bit pixels are blue, green, red
//
// A negative height stores the rows from the top down.
class t_bmp_file {
public:
    // The bits of a pixel in the two kinds of picture that are read.
    enum { INDEXED_BITS = 8, BGR_BITS = 24 };

    bool read(const char* path, i32 bitsPerPixel);

    i32 width() const { return m_width; }
    i32 height() const { return m_height; }
    // Row y counted from the top of the picture.
    const u8* row(i32 y) const
    {
        const i32 stored = m_bottomUp ? m_height - 1 - y : y;
        return &m_file[m_pixels + stored * m_stride];
    }
    const RGBQUAD* palette() const { return m_palette; }

private:
    // Where the fields of the two headers lie in the file.
    enum {
        PIXELS_FIELD = 10,
        HEADER_SIZE_FIELD = 14,
        WIDTH_FIELD = 18,
        HEIGHT_FIELD = 22,
        BITS_PER_PIXEL_FIELD = 28,
        COMPRESSION_FIELD = 30,
        COLORS_USED_FIELD = 46
    };

    u32 field(u32 offset, u32 size) const
    {
        u32 value = 0;
        while (size-- > 0)
            value = value << 8 | m_file[offset + size];
        return value;
    }

    std::vector<u8> m_file;
    i32 m_width;
    i32 m_height;
    bool m_bottomUp;
    u32 m_pixels;
    u32 m_stride;
    RGBQUAD m_palette[PALETTE_COLOR_COUNT];
};

bool t_bmp_file::read(const char* path, i32 bitsPerPixel)
{
    FILE* file = platform::openFile(path, "rb");
    if (!file)
        return false;
    const u32 pieceSize = 4096;
    u8 buffer[pieceSize];
    size_t count;
    while ((count = fread(buffer, 1, sizeof(buffer), file)) > 0)
        m_file.insert(m_file.end(), buffer, buffer + count);
    fclose(file);

    const u32 fileHeaderSize = 14;
    const u32 infoHeaderSize = 40;
    const i32 largestSide = 0x8000;
    // The compression field of pixels stored as they are.
    const u32 uncompressed = 0;
    const u32 size = static_cast<u32>(m_file.size());
    if (size < fileHeaderSize + infoHeaderSize
        || m_file[0] != 'B' || m_file[1] != 'M')
        return false;
    const u32 headerSize = field(HEADER_SIZE_FIELD, sizeof(u32));
    const i32 width = static_cast<i32>(field(WIDTH_FIELD, sizeof(u32)));
    const i32 height = static_cast<i32>(field(HEIGHT_FIELD, sizeof(u32)));
    if (headerSize < infoHeaderSize
        || static_cast<i32>(field(BITS_PER_PIXEL_FIELD, sizeof(u16))) != bitsPerPixel
        || field(COMPRESSION_FIELD, sizeof(u32)) != uncompressed || width <= 0 || height == 0
        || width > largestSide || height > largestSide || height < -largestSide)
        return false;
    m_width = width;
    m_bottomUp = height > 0;
    m_height = m_bottomUp ? height : -height;
    m_stride = (m_width * bitsPerPixel + 31) / 32 * 4;
    m_pixels = field(PIXELS_FIELD, sizeof(u32));
    if (m_pixels > size || (size - m_pixels) / m_stride < static_cast<u32>(m_height))
        return false;

    memset(m_palette, 0, sizeof(m_palette));
    if (bitsPerPixel == INDEXED_BITS) {
        const u32 paletteStart = fileHeaderSize + headerSize;
        u32 colors = field(COLORS_USED_FIELD, sizeof(u32));
        // Zero stands for all of them.
        if (colors == 0 || colors > PALETTE_COLOR_COUNT)
            colors = PALETTE_COLOR_COUNT;
        if (paletteStart > size || (size - paletteStart) / sizeof(RGBQUAD) < colors)
            return false;
        memcpy(m_palette, &m_file[paletteStart], colors * sizeof(RGBQUAD));
    }
    return true;
}

// The name of the .bmp that stands for a picture: the same name with
// "bmp" for its last three letters.
std::string bmp_name(const char* name)
{
    const u32 extensionLength = 3;
    std::string result = name;
    if (result.size() >= extensionLength)
        result.replace(result.size() - extensionLength, extensionLength, "bmp");
    return result;
}
}
}

i32 ResourceManager::AddOverrideFolder(const char* folder)
{
    const std::string prefix = std::string(folder) + "\\";
    platform::FoundFile found;
    const intptr_t search = platform::findFirst((prefix + "*").c_str(), &found);
    if (search == -1)
        return 0;
    i32 count = 0;
    do {
        if (found.directory)
            continue;
        g_overrideFiles[found.name] = prefix + found.name;
        ++count;
    } while (platform::findNext(search, &found));
    platform::closeFind(search);
    return count;
}

void ResourceManager::AddOverrideFile(const char* name, const char* path)
{
    g_overrideFiles[name] = path;
}

// Only the part after the last separator names the file.
const char* ResourceManager::FindOverrideFile(const char* name)
{
    if (g_overrideFiles.empty())
        return NULL;
    TOverrideMap::const_iterator found = g_overrideFiles.find(name_in_path(name));
    return found == g_overrideFiles.end() ? NULL : found->second.c_str();
}

void ResourceManager::SetHDCorrections(bool on)
{
    g_hdCorrections = on;
}

bool ResourceManager::HDCorrections()
{
    return g_hdCorrections;
}

platform::FileHandle SoundFileCD = platform::noFile;
platform::FileHandle SoundFile = platform::noFile;
platform::FileHandle g_discSoundFile = platform::noFile;
SoundHeaderStruct* SoundHeader;
SoundHeaderStruct* SoundHeaderCD;
SoundHeaderStruct* g_discSoundHeaders;
i32 numSoundCD = 0;
i32 numSound = 0;
i32 g_discSoundEntryCount = 0;

namespace ResourceManager {
namespace {
enum t_sound_file_id {
    soundDisc, soundInstalled, soundExpansion, soundFileCount
};

// LoadSoundHeaders fills these variables after the table is built.
// Keep references so future lookups see the new directories and handles.
struct t_sound_file_traits {
    t_sound_file_traits(SoundHeaderStruct* const& sounds, const i32& count,
                        platform::FileHandle const& file)
        : m_sounds(sounds), m_count(count), m_file(file)
    {
    }

    SoundHeaderStruct* const& m_sounds;
    const i32& m_count;
    platform::FileHandle const& m_file;
};

t_sound_file_traits g_soundHeaderDescriptors[soundFileCount] = {
    t_sound_file_traits(g_discSoundHeaders, g_discSoundEntryCount, g_discSoundFile),
    t_sound_file_traits(SoundHeader, numSound, SoundFile),
    t_sound_file_traits(SoundHeaderCD, numSoundCD, SoundFileCD)
};

// Search from left to right and use the first matching name.
const t_lod_id g_roeSpriteArchives[2] = { lodPatchSprite, lodSprite };
const t_lod_id g_roeBitmapArchives[2] = { lodPatchBitmap, lodBitmap };
const t_sound_file_id g_roeSoundArchives[2] = { soundInstalled, soundDisc };
const t_lod_id g_abSpriteArchives[3] = { lodAbPatchSprite, lodAbSprite, lodSprite };
const t_lod_id g_abBitmapArchives[3] = { lodAbPatchBitmap, lodAbBitmap, lodBitmap };
const t_sound_file_id g_abSoundArchives[3] = { soundExpansion, soundInstalled, soundDisc };
const t_lod_id g_sodSpriteArchives[1] = { lodSprite };
const t_lod_id g_sodBitmapArchives[1] = { lodBitmap };
const t_sound_file_id g_sodSoundArchives[2] = { soundInstalled, soundDisc };
const t_lod_id g_completeSpriteArchives[2] = { lodSprite, lodAbSprite };
const t_lod_id g_completeBitmapArchives[2] = { lodBitmap, lodAbBitmap };
const t_sound_file_id g_completeSoundArchives[2] = { soundInstalled, soundDisc };

// g_installedGameContext selects the row. The first two lists index
// the LOD archives. The sound list indexes the sound descriptors.
struct TResourceArchiveContext {
    TResourceArchiveContext(i32 spriteCount, const t_lod_id* sprites,
                            i32 bitmapCount, const t_lod_id* bitmaps,
                            i32 soundCount, const t_sound_file_id* sounds)
        : m_spriteCount(spriteCount), m_sprites(sprites),
          m_bitmapCount(bitmapCount), m_bitmaps(bitmaps),
          m_soundCount(soundCount), m_sounds(sounds)
    {
    }

    i32 m_spriteCount;
    const t_lod_id* m_sprites;
    i32 m_bitmapCount;
    const t_lod_id* m_bitmaps;
    i32 m_soundCount;
    const t_sound_file_id* m_sounds;
};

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
}
}

namespace ResourceManager {
namespace {
bool operator<(const t_resource_name& x, const t_resource_name& y)
{
    return compareIgnoringCase(x, y) < 0;
}
}
}

// Each sound started with launch_sample has a thread that releases the
// sample when the sound has ended, while the game's thread loads and
// releases resources. The lock covers the map and the reference counts.
//
//     sound thread    Release -> 0 ............ erase, delete
//     game's thread             find -> AddRef          (freed sample)
//
// The original had no lock and lost this race when a sound was asked for
// again just as it ended.
namespace ResourceManager {
namespace {
platform::CriticalSection g_cacheSection = { 0, 0 };

class TCacheLock {
public:
    TCacheLock() { platform::enterCriticalSection(&g_cacheSection); }
    ~TCacheLock() { platform::leaveCriticalSection(&g_cacheSection); }

private:
    TCacheLock(const TCacheLock&);
    TCacheLock& operator=(const TCacheLock&);
};

ResourceManager::TCacheMap g_resourceCacheMap;

// The cached spreadsheets and sprites. Text and spreadsheet resources
// share RType_text, and a sprite of type RType_sprite looks like its
// frames, so a language switch looks here to know how to load one again.
std::set<const resource*> g_cachedSpreadsheets;
std::set<const resource*> g_cachedSprites;
}
}

// A cache hit gives the caller another reference to the resource.
namespace ResourceManager {
namespace {
resource* get_from_cache(const char* name)
{
    TCacheLock lock;
    TCacheMap::iterator i = g_resourceCacheMap.find(name);
    if (i == g_resourceCacheMap.end())
        return NULL;
    resource* value = i->second;
    value->AddRef();
    return value;
}

// The first reference goes to the caller. Dispose removes the cache
// entry when the last caller gives up its reference.
void add_to_cache(resource* r)
{
    assert(*r->get_Name() != 0);
    TCacheLock lock;
    g_resourceCacheMap.insert(std::make_pair(r->get_Name(), r));
    r->AddRef();
}

enum { LOD_READ_ONLY = 1 };    // the flags of LODFile::open

// A resource folder can replace an archive too.
bool open_lod(t_lod_id archiveIndex)
{
    const char* archiveName = g_resourceLodArchives[archiveIndex].m_archiveName;
    LODFile* file = &g_resourceLodArchives[archiveIndex].m_file;
    // Loading assets needs read access only, even when saves live on a
    // different drive and the installed game directory is read-only.
    if (file->open(loose_file_path(archiveName).c_str(), LOD_READ_ONLY) != LODFile::LOD_NO_ERROR)
        return false;
    // The installation needs populated resource archives. An empty
    // directory is still valid for editable LODs and optional PACs.
    if (file->numEntries)
        return true;
    file->clear();
    return false;
}

// A language pack's archive holds the members of the game's archives that
// its release localized (docs/localization.md). While one is selected,
// every sprite and bitmap lookup searches it first.
LODFile g_languageArchive;
bool g_languageArchiveOpen = false;

// All search lists contain at least one entry. Step to the next archive
// if any remain.
#define NEXT_ARCHIVE(archive, remaining) (++(archive), --(remaining) > 0)

// The entry of the Advanced Classes archive behind the name of a skill sheet.
const char* classSheet(const char* name)
{
    if (compareIgnoringCase(name, "acskil", 6))
        return name;
    return name[6] == '8' ? "secsk82.def" : name[6] == '3' ? "secsk32.def" : "secskill.def";
}

const char* sprite_entry(const LODFile& archive, const char* name)
{
    return &archive == &g_classes ? classSheet(name) : name;
}

// The archive of a mod that has the file in place of the game's own, or NULL.
LODFile* lookup_mod_replacement(const char* name)
{
    LODFile* mod = lookup_mod_resource(name, modArchivesBeforeGame);
    return mod && !gameFirst(name) ? mod : NULL;
}

// Sheets of the skills have names of their own here, see classSheet.
LODFile* lookup_class_sheet(const char* name)
{
    return g_classesOpen && compareIgnoringCase(name, "secsk", 5) && g_classes.pointAt(classSheet(name))
        ? &g_classes : NULL;
}

// The PointTo functions leave the file ready to read the selected entry.
LODFile* lookup_sprite_resource(const char* name)
{
    if (LODFile* sheet = lookup_class_sheet(name))
        return sheet;
    if (LODFile* mod = lookup_mod_replacement(name))
        return mod;
    if (g_languageArchiveOpen && g_languageArchive.pointAt(name))
        return &g_languageArchive;
    TResourceArchiveContext& context =
        g_resourceArchiveProfiles[g_installedGameContext];
    u32 remaining = context.m_spriteCount;
    const t_lod_id* archive = context.m_sprites;
    do {
        LODFile* file = &g_resourceLodArchives[*archive].m_file;
        if (file->pointAt(name))
            return file;
    } while (NEXT_ARCHIVE(archive, remaining));

    return lookup_mod_resource(name);
}

LODFile* lookup_bitmap_resource(const char* name)
{
    if (!compareIgnoringCase(name, "tenscr", 6))
        return g_tenSkillsOpen && g_tenSkills.pointAt((std::string("heroscr") + (name + 6)).c_str())
            ? &g_tenSkills : NULL;
    if (LODFile* mod = lookup_mod_replacement(name))
        return mod;
    if (g_languageArchiveOpen && g_languageArchive.pointAt(name))
        return &g_languageArchive;
    TResourceArchiveContext& context =
        g_resourceArchiveProfiles[g_installedGameContext];
    u32 remaining = context.m_bitmapCount;
    const t_lod_id* archive = context.m_bitmaps;
    do {
        LODFile* file = &g_resourceLodArchives[*archive].m_file;
        if (file->pointAt(name))
            return file;
    } while (NEXT_ARCHIVE(archive, remaining));

    return lookup_mod_resource(name);
}
}
}

namespace ResourceManager {
namespace {
// Texts and tables of the game that WoG brings again in its own archive, two of them under
// another name (h3era.exe 0x5B9BB1 and the patch of 0x660278). rmg.txt holds the templates of
// random maps and rand_trn.txt the places of their obstacles.
struct TWogText {
    const char* name;
    const char* own;
};
const TWogText g_wogTexts[] = {
    { "arraytxt.txt", "arraytxt.txt" },
    { "artevent.txt", "artevent.txt" },
    { "artraits.txt", "artraits.txt" },
    { "cranim.txt", "cranim.txt" },
    { "credits.txt", "zredits.txt" },
    { "crgen1.txt", "zcrgn1.txt" },
    { "genrltxt.txt", "genrltxt.txt" },
    { "objnames.txt", "objnames.txt" },
    { "rand_trn.txt", "rand_trn.txt" },
    { "randtvrn.txt", "randtvrn.txt" },
    { "restypes.txt", "restypes.txt" },
    { "rmg.txt", "rmg.txt" },
    { "sptraits.txt", "sptraits.txt" },
    { "sstraits.txt", "sstraits.txt" }
};

// The name of a text in WoG's archive, which is then ready to read it, or NULL.
const char* wogText(const char* name)
{
    for (u32 i = 0; g_expansionOpen && i < sizeof(g_wogTexts) / sizeof(g_wogTexts[0]); ++i)
        if (!compareIgnoringCase(name, g_wogTexts[i].name) && g_expansion.pointAt(g_wogTexts[i].own))
            return g_wogTexts[i].own;
    return NULL;
}

// The archive with a text. The name becomes the one that the text has there.
LODFile* lookup_text_resource(const char*& name)
{
    if (const char* own = wogText(name)) {
        name = own;
        return &g_expansion;
    }
    return lookup_bitmap_resource(name);
}

const SoundHeaderStruct* findModSound(const std::string& name, FILE** file);

// Whether the mods have a file of their own for a resource. Theirs belongs to
// the rules that run, so the one of a resource folder does not take its place.
//
//     the mods have it     Data folder -> mods
//     they do not          resource folder -> Data folder -> language pack -> game
bool mod_replaces(const char* name)
{
    if (!g_modPicturesOpen)
        return false;
    if (HasModPicture(name) || wogText(name) || lookup_class_sheet(name) || lookup_mod_replacement(name))
        return true;
    const char* kind = strrchr(name, '.');
    return kind && !compareIgnoringCase(kind, ".wav") && findModSound(std::string(name, kind), NULL);
}

// The whole file an archive holds under the name, in a buffer the caller
// deletes. The archive must be ready to read it.
u8* read_archive_file(LODFile* archive, const char* name)
{
    const i32 size = archive->getItemIndex(name)->size;
    u8* data = new u8[size];
    archive->read(data, size);
    return data;
}
}
}

// SetPixelFormat computes a bit count and shift for each channel.
namespace ResourceManager {
u32 RedMask;
i32 BlueBits;
u32 GreenMask;
u32 BlueMask;
i32 RedShift;
i32 RedBits;
i32 GreenShift;
i32 GreenBits;
i32 BlueShift;
// The adventure map's graphics cheat also applies to newly loaded art.
bool SaturatedGraphicsEasterEgg = false;
}

namespace ResourceManager {
namespace {
void report_missing_resource(const char* caller, const char* typeName,
                             const char* resourceName)
{
    std::vector<char> message(1024 + strlen(caller) + strlen(typeName) + strlen(resourceName));
    language::FormatText(&message[0], language::Tr("resource.error.missing"),
                         caller, typeName, resourceName);
    platform::showNotice(platform::activeWindow(), &message[0],
        "ResourceManager",
        platform::noticePlain);
}

// Report unknown bitmap archive types by their hexadecimal code.
void report_missing_bitmap_resource(const char* caller,
                                    EResourceType resourceType,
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

    report_missing_resource(caller, typeName.c_str(), resourceName);
}

// Sprite archives have their own set of type names.
void report_missing_sprite_resource(const char* caller,
                                    EResourceType resourceType,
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

    report_missing_resource(caller, typeName.c_str(), resourceName);
}
}
}

// Reload 16-bit pictures and palettes. Indexed images already have RGB
// colors to convert again.
void ResourceManager::RemapGraphics()
{
    TCacheLock lock;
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
                "game.pal"));
            if (palette.get())
                static_cast<font*>(value)->SetPalette(*palette);
            break;
        }

        case RType_palette: {
            std::auto_ptr<TPalette16> loaded(find_and_load_palette(value->get_Name()));
            if (loaded.get())
                *static_cast<TPalette16*>(value) = *loaded;
            break;
        }
        default:
            break;
        }
    }
}

// Retail bug: The graphics cheat changes the RGB palettes of cached
// sprites and indexed bitmaps in place. Turning it off calls RemapGraphics,
// which converts those same colors again. The boost lasts until reload.
void ResourceManager::SaturateGraphics()
{
    TCacheLock lock;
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
                *static_cast<TPalette16*>(value) = *loaded;
            break;
        }
        default:
            break;
        }
    }
}

// The game opens sprites before bitmaps. Missing base archives request
// a reinstall, while missing expansion and patch files use the generic error.
bool ResourceManager::Open(bool open_sprites, bool open_bitmaps,
                           t_open_errors* errorCode, bool skipMissing)
{
    const TResourceArchiveContext& context =
        g_resourceArchiveProfiles[g_installedGameContext];
    t_lod_id archives[lodCount];
    i32 count = 0;
    i32 i;
    if (open_sprites) {
        for (i = 0; i < context.m_spriteCount; ++i)
            archives[count++] = context.m_sprites[i];
    }
    if (open_bitmaps) {
        for (i = 0; i < context.m_bitmapCount; ++i)
            archives[count++] = context.m_bitmaps[i];
    }

    for (i = 0; i < count; ++i) {
        const t_lod_id archive = archives[i];
        if (open_lod(archive) || skipMissing)
            continue;

        // Retail bug: the old exception handler never recorded successful
        // opens, so a later failure left the earlier archives open.
#if HOMM3_FIX_BUGS
        while (i > 0) {
            --i;
            g_resourceLodArchives[archives[i]].m_file.clear();
        }
#endif
        if (errorCode) {
            const bool required = archive == lodSprite || archive == lodBitmap;
            *errorCode = required ? openErrorRequiredArchive : openErrorGeneric;
        }
        return false;
    }
    return true;
}

void ResourceManager::SetExpansionDirectory(const char* root)
{
    g_expansionDirectory = root ? root : "";
}

const char* ResourceManager::ExpansionDirectory()
{
    return g_expansionDirectory.empty() ? NULL : g_expansionDirectory.c_str();
}

// Prefer an existing game-local installation. A separately managed payload
// can fill in missing archives without writing into the Complete directory.
namespace ResourceManager {
static bool openModFile(LODFile& file, const char* mod, const char* name)
{
    std::string path = LODPath + name;
    if (file.open(path.c_str(), LOD_READ_ONLY) == LODFile::LOD_NO_ERROR)
        return true;
    std::string relative = std::string("Mods\\") + mod + "\\Data\\" + name;
    if (file.open(relative.c_str(), LOD_READ_ONLY) == LODFile::LOD_NO_ERROR)
        return true;
    if (g_expansionDirectory.empty())
        return false;
    path = g_expansionDirectory + "\\" + relative;
    return file.open(path.c_str(), LOD_READ_ONLY) == LODFile::LOD_NO_ERROR;
}

static void openModSounds(i32 index)
{
    TModSoundFile& sounds = g_modSoundFiles[index];
    if (sounds.file)
        return;
    const TModArchive& archive = g_modSounds[index];
    const std::string relative = std::string("Mods\\") + archive.mod + "\\Data\\" + archive.name;
    FILE* file = platform::openFile((LODPath + archive.name).c_str(), "rb");
    if (!file)
        file = platform::openFile(relative.c_str(), "rb");
    if (!file && !g_expansionDirectory.empty())
        file = platform::openFile((g_expansionDirectory + "\\" + relative).c_str(), "rb");
    if (!file)
        return;
    i32 count = 0;
    fread(&count, sizeof(count), 1, file);
    if (count > 0 && count < 65536) {
        sounds.entries.resize(count);
        count = fread(&sounds.entries[0], sizeof(SoundHeaderStruct), count, file);
        sounds.entries.resize(count);
    }
    sounds.file = file;
}

namespace {
// The sound of a mod by its name without the extension, and the file that has it.
const SoundHeaderStruct* findModSound(const std::string& name, FILE** file)
{
    for (i32 i = 0; i < modSoundCount; ++i) {
        const TModSoundFile& sounds = g_modSoundFiles[i];
        for (size_t k = 0; k < sounds.entries.size(); ++k) {
            const SoundHeaderStruct& entry = sounds.entries[k];
            if (compareIgnoringCase(entry.filename, name.c_str(), sizeof(entry.filename)) || entry.size <= 0)
                continue;
            if (file)
                *file = sounds.file;
            return &entry;
        }
    }
    return NULL;
}
}

static bool loadModSound(const char* name, TAutoArrayPtr<char>& data, i32& size)
{
    FILE* file;
    const SoundHeaderStruct* entry = findModSound(name, &file);
    if (!entry)
        return false;
    size = entry->size;
    data = TAutoArrayPtr<char>(new char[size]);
    return !fseek(file, entry->offset, SEEK_SET) && fread(data.get(), size, 1, file) == 1;
}
}

bool ResourceManager::OpenExpansion()
{
    if (g_expansionOpen)
        return true;
    if (!openModFile(g_expansion, "WoG", "hmm35wog.pac"))
        return false;
    g_expansionOpen = true;
    return true;
}

bool ResourceManager::ModsOpen()
{
    return g_modPicturesOpen;
}

void ResourceManager::OpenMods()
{
    for (i32 i = 0; i < modArchiveCount; ++i)
        if (!g_modOpen[i])
            g_modOpen[i] = openModFile(g_mods[i], g_modArchives[i].mod, g_modArchives[i].name);
    if (!g_tenSkillsOpen)
        g_tenSkillsOpen = openModFile(g_tenSkills, "10SSkills", "10SSkills.pac");
    for (i32 k = classSounds + 1; k < modSoundCount; ++k)
        openModSounds(k);
    if (g_modPicturesOpen)
        return;
    g_modPicturesOpen = true;
    for (i32 zip = 0; zip < sizeof(g_modPictures) / sizeof(g_modPictures[0]); ++zip) {
        const std::string path = std::string("Mods\\") + g_modPictures[zip].mod + "\\Data\\" + g_modPictures[zip].name;
        const TPictureOwner owner = g_modPictures[zip].owner;
        if (!OpenModPictures(path.c_str(), owner) && !g_expansionDirectory.empty())
            OpenModPictures((g_expansionDirectory + "\\" + path).c_str(), owner);
    }
}

bool ResourceManager::OpenClassSheets()
{
    if (!g_classesOpen)
        g_classesOpen = openModFile(g_classes, "Advanced Classes Mod", "advanced classes mod.pac");
    if (g_classesOpen)
        openModSounds(classSounds);
    return g_classesOpen;
}

void ResourceManager::Close()
{
    Expunge();
    if (g_classesOpen) {
        g_classes.clear();
        g_classesOpen=false;
    }
    if (g_expansionOpen) {
        g_expansion.clear();
        g_expansionOpen = false;
    }
    if (g_tenSkillsOpen) {
        g_tenSkills.clear();
        g_tenSkillsOpen = false;
    }
    CloseModPictures();
    CloseFilePictures();
    g_modPicturesOpen = false;
    for (i32 s = 0; s < modSoundCount; ++s)
        g_modSoundFiles[s].clear();
    for (i32 mod = 0; mod < modArchiveCount; ++mod) {
        if (g_modOpen[mod]) {
            g_mods[mod].clear();
            g_modOpen[mod] = false;
        }
    }

    for (i32 i = 0; i < lodCount; ++i)
        g_resourceLodArchives[i].m_file.clear();
}

void ResourceManager::SetPath(const char* path)
{
    LODPath = platform::absolutePath(path);
}

// A channel starts at the first set bit and spans the rest of the mask.
//
//     RGB 565     rrrrrggggggbbbbb
//     shift          11     5    0
//     bits            5     6    5
void ResourceManager::SetPixelFormat(u32 red_mask,
                                     u32 green_mask,
                                     u32 blue_mask)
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

// Never called.
// Generic data follows the same lookup order as text and pictures.
// GetResource is the only client of TGenericResource.
//
//     Cache miss -> loose file -> bitmap archives -> report failure
namespace ResourceManager {
namespace {
TGenericResource* load_generic_resource(const char* name,
                                        TAbstractFile& stream,
                                        i32 fileSize)
{
    TAutoArrayPtr<char> data(new char[fileSize]);
    stream.read(data.get(), fileSize);
    return new TGenericResource(name, fileSize, data.get());
}

TGenericResource* find_and_load_generic_resource(const char* name)
{
    FILE* file = platform::openFile(loose_file_path(name).c_str(), "rb");

    if (file) {
        TGenericResource* result;
        try {
            fseek(file, 0, SEEK_END);
            i32 fileSize = ftell(file);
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
        i32 fileSize = entry->size;
        t_lod_file_adapter stream(lodFile);
        return load_generic_resource(name, stream, fileSize);
    }
    return NULL;
}
}
}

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

namespace ResourceManager {
namespace {
// What SaturatedGraphicsEasterEgg makes of the colors of a picture.
const float SATURATED_GRAPHICS_SATURATION = 1.5f;
const float SATURATED_GRAPHICS_VALUE = 1.2f;

// An 8-bit picture of the resource folders, with its own palette.
Bitmap816* load_bmp8(const char* name, const char* path)
{
    t_bmp_file bmp;
    if (!bmp.read(path, t_bmp_file::INDEXED_BITS))
        return NULL;
    const i32 width = bmp.width();
    const i32 height = bmp.height();
    TAutoArrayPtr<u8> pixels(new u8[width * height]);
    for (i32 y = 0; y < height; ++y)
        memcpy(pixels.get() + y * width, bmp.row(y), width);

    TPalette24 palette24(bmp.palette());
    if (SaturatedGraphicsEasterEgg)
        palette24.AdjustHSV(HSV_UNCHANGED, HSV_UNCHANGED, SATURATED_GRAPHICS_SATURATION,
                            SATURATED_GRAPHICS_VALUE);
    TPalette16 palette16(
        palette24,
        RedBits, RedShift,
        GreenBits, GreenShift,
        BlueBits, BlueShift);
    // The size is width x height bytes.
    const i32 notPacked = 0;
    Bitmap816* result = new Bitmap816(name, width, height, pixels.get(),
                                      palette16, notPacked);
    result->SetPalette(palette24);
    return result;
}

// A 24-bit picture of the resource folders in display colors. Its rows
// already hold blue, green and red like the game's 24-bit pictures.
Bitmap16Bit* load_bmp24(const char* name, const char* path)
{
    t_bmp_file bmp;
    if (!bmp.read(path, t_bmp_file::BGR_BITS))
        return NULL;
    const i32 width = bmp.width();
    const i32 height = bmp.height();
    const i32 rowSize = width * Bitmap24Bit::PixelSize;
    TAutoArrayPtr<u8> pixels(new u8[rowSize * height]);
    for (i32 y = 0; y < height; ++y)
        memcpy(pixels.get() + y * rowSize, bmp.row(y), rowSize);

    std::auto_ptr<Bitmap24Bit> source(new Bitmap24Bit(
        name, width, height, pixels.get(), rowSize * height));
    if (SaturatedGraphicsEasterEgg)
        source->AdjustHSV(HSV_UNCHANGED, HSV_UNCHANGED, SATURATED_GRAPHICS_SATURATION,
                          SATURATED_GRAPHICS_VALUE);
    Bitmap16Bit* result = new Bitmap16Bit(name, width, height);
    source->Draw(0, 0, width, height, result, 0, 0);
    return result;
}

// The .bmp a resource folder has in place of the named picture.
const char* find_override_bmp(const char* name, std::string& bmpName)
{
    bmpName = bmp_name(name);
    return replacement_file(bmpName.c_str(), name);
}
}
}

Bitmap816* ResourceManager::LoadOverrideBitmap816(const char* fileName)
{
    const char* path = FindOverrideFile(fileName);
    return path ? load_bmp8(fileName, path) : NULL;
}

// An indexed picture in a LOD uses this layout, even with a .pcx name.
//
//     3 integers           DataSize bytes       256 triples
//     size, width, height | palette indices    | R G B R G B ...
//
// Cache the fallback picture under the requested name.
Bitmap816* ResourceManager::GetBitmap816(const char* name)
{
    Bitmap816* result = static_cast<Bitmap816*>(get_from_cache(name));
    if (result)
        return result;

    std::string bmpName;
    const char* bmpPath = find_override_bmp(name, bmpName);
    if (bmpPath) {
        result = load_bmp8(name, bmpPath);
        if (result) {
            add_to_cache(result);
            return result;
        }
    }

    const std::string folder = loose_file_folder(name);
    FILE* file = platform::openFile((folder + name).c_str(), "rb");
    if (file) {
        fclose(file);
        result = new Bitmap816(
            name, folder.c_str(),
            RedBits, RedShift,
            GreenBits, GreenShift,
            BlueBits, BlueShift);
        if (result)
            add_to_cache(result);
        return result;
    }

    LODFile* lodFile = lookup_bitmap_resource(name);

    if (!lodFile) {
        // Some pictures are only in the .zip files of the mods. Such a bitmap has the size of
        // its picture and is drawn as the picture.
        if (const ModPicture* picture = GetModPicture(name)) {
            std::vector<u8> blank(picture->width * picture->height);
            TPalette24 black;
            memset(black.Palette, 0, sizeof(black.Palette));
            result = new Bitmap816(name, picture->width, picture->height, &blank[0], TPalette16(black), 0);
            result->SetPalette(black);
            add_to_cache(result);
            return result;
        }

        report_missing_bitmap_resource(
            "GetBitmap816",
            RType_bitmap, name);

        static const char fallbackName[] = "default.pcx";
        lodFile = lookup_bitmap_resource(fallbackName);

        if (!lodFile) {
            report_missing_bitmap_resource(
                "GetBitmap816",
                RType_bitmap, fallbackName);
            return NULL;
        }
    }

    struct {
        i32 DataSize;
        i32 Width;
        i32 Height;
    } bmpHeader;
    lodFile->read(&bmpHeader, sizeof(bmpHeader));

    {
        TAutoArrayPtr<u8> data(
            new u8[bmpHeader.DataSize]);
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
Bitmap24Bit* ResourceManager::GetBitmap24(const char* name)
{
    Bitmap24Bit* result = static_cast<Bitmap24Bit*>(get_from_cache(name));
    if (result)
        return result;

    const std::string folder = loose_file_folder(name);
    FILE* file = platform::openFile((folder + name).c_str(), "rb");
    if (file) {
        fclose(file);
        result = new Bitmap24Bit(name, folder.c_str());
        if (result)
            add_to_cache(result);
        return result;
    } else {
        LODFile* lodFile = lookup_bitmap_resource(name);
        if (!lodFile) {
            report_missing_bitmap_resource("GetBitmap24", RType_bitmap24, name);
            static const char fallbackName[] = "dfault24.pcx";
            lodFile = lookup_bitmap_resource(fallbackName);
            if (!lodFile) {
                report_missing_bitmap_resource("GetBitmap24", RType_bitmap24, fallbackName);
                return NULL;
            }
        }

        struct {
            i32 DataSize;
            i32 Width;
            i32 Height;
        } bmpHeader;
        lodFile->read(&bmpHeader, sizeof(bmpHeader));
        TAutoArrayPtr<u8> data(new u8[bmpHeader.DataSize]);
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
Bitmap16Bit* find_and_load_bitmap16(const char* name)
{
    Bitmap16Bit* result;
    std::string bmpName;
    const char* bmpPath = find_override_bmp(name, bmpName);
    if (bmpPath) {
        result = load_bmp24(name, bmpPath);
        if (result)
            return result;
    }

    const std::string folder = loose_file_folder(name);
    FILE* file = platform::openFile((folder + name).c_str(), "rb");

    if (file) {
        fclose(file);

        std::auto_ptr<Bitmap24Bit> source(
            new Bitmap24Bit(name, folder.c_str()));
        if (SaturatedGraphicsEasterEgg)
            source->AdjustHSV(-1.0f, -1.0f, 1.5f, 1.2f);

        result = new Bitmap16Bit(
            name, source->GetWidth(), source->GetHeight());
        source->Draw(0, 0, source->GetWidth(), source->GetHeight(),
                     result, 0, 0);
        return result;
    } else {
        LODFile* lodFile = lookup_bitmap_resource(name);

        // Some pictures are only in the .zip files of the mods, see GetBitmap816.
        if (!lodFile)
            if (const ModPicture* picture = GetModPicture(name)) {
                result = new Bitmap16Bit(name, picture->width, picture->height);
                result->FillRect(0, 0, picture->width, picture->height, 0);
                return result;
            }

        if (!lodFile) {
            report_missing_bitmap_resource(
                "GetBitmap16",
                RType_bitmap16, name);

            static const char fallbackName[] = "dfault24.pcx";
            lodFile = lookup_bitmap_resource(fallbackName);

            if (!lodFile) {
                report_missing_bitmap_resource(
                    "GetBitmap16",
                    RType_bitmap16, fallbackName);
                return NULL;
            }
        }

        struct {
            i32 DataSize;
            i32 Width;
            i32 Height;
        } bmpHeader;
        lodFile->read(&bmpHeader, sizeof(bmpHeader));
        TAutoArrayPtr<u8> data(
            new u8[bmpHeader.DataSize]);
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
namespace ResourceManager {
namespace {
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

TPalette16* find_and_load_palette(const char* name)
{
    FILE* file = platform::openFile(loose_file_path(name).c_str(), "rb");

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
            "GetPalette",
            RType_palette, name);

        static const char fallbackName[] = "default.pal";
        lodFile = lookup_bitmap_resource(fallbackName);

        if (!lodFile) {
            report_missing_bitmap_resource(
                "GetPalette",
                RType_palette, fallbackName);
            return NULL;
        }
    }

    t_lod_file_adapter stream(lodFile);
    return load_palette(name, stream);
}
}
}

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

namespace ResourceManager {
namespace {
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
TPalette24* ResourceManager::GetPalette24(const char* name)
{
    FILE* file = platform::openFile(loose_file_path(name).c_str(), "rb");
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
            "GetPalette",
            RType_palette, name);

        static const char fallbackName[] = "default.pal";
        lodFile = lookup_bitmap_resource(fallbackName);

        if (!lodFile) {
            report_missing_bitmap_resource(
                "GetPalette",
                RType_palette, fallbackName);
            return NULL;
        }
    }

    t_lod_file_adapter stream(lodFile);
    return load_palette24(name, stream);
}

namespace ResourceManager {
namespace {
font* load_font(const char* name, TAbstractFile& stream, i32 fileSize)
{
    font::TFontSpec fs;
    stream.read(&fs, sizeof(fs));

    i32 dataSize = fileSize - sizeof(fs);
    TAutoArrayPtr<u8> data(new u8[dataSize]);
    stream.read(data.get(), dataSize);

    std::auto_ptr<font> result(
        new font(name, fs, dataSize, data.get()));
    // The font copied the glyphs. Free the temporary buffer before
    // loading the palette.
    data = TAutoArrayPtr<u8>(NULL);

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
font* find_and_load_font(const char* name)
{
    FILE* file = platform::openFile(loose_file_path(name).c_str(), "rb");

    if (file) {
        font* result;
        try {
            fseek(file, 0, SEEK_END);
            i32 fileSize = ftell(file);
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
            "GetFont",
            RType_font, name);

        static const char fallbackName[] = "default.fnt";
        lodFile = lookup_bitmap_resource(fallbackName);

        if (!lodFile) {
            report_missing_bitmap_resource(
                "GetFont",
                RType_font, fallbackName);
            return NULL;
        }
    }

    LODEntry* entry = lodFile->getItemIndex(name);
    i32 fileSize = entry->size;
    t_lod_file_adapter stream(lodFile);
    return load_font(name, stream, fileSize);
}
}
}

// Language packs can name loose files as well as archived fonts. Probe before
// asking GetFont to load one, since a missing face would raise a game error.
bool ResourceManager::HasFont(const char* name)
{
    size_t n = strlen(name);
    if (n < 5 || n >= 16 || strcspn(name, "\\/:.*?\"<>|") != n - 4 || compareIgnoringCase(name + n - 4, ".fnt"))
        return false;
    FILE* file = platform::openFile(loose_file_path(name).c_str(), "rb");
    if (file) {
        fclose(file);
        return true;
    }
    return lookup_bitmap_resource(name) != NULL;
}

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
TTextResource* load_text(const char* name, TAbstractFile& stream,
                         i32 fileSize)
{
    TAutoArrayPtr<char> data(new char[fileSize]);
    stream.read(data.get(), fileSize);
    return new TTextResource(name, fileSize, data.get());
}

TTextResource* find_and_load_text(const char* name)
{
    FILE* file = platform::openFile(
        loose_file_path(name).c_str(),
        "rb");

    if (file) {
        TTextResource* result;
        try {
            fseek(file, 0, SEEK_END);
            i32 fileSize = ftell(file);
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

    const char* entryName = name;
    LODFile* lodFile = lookup_text_resource(entryName);

    if (!lodFile) {
        report_missing_bitmap_resource(
            "GetText",
            RType_text, name);
        return NULL;
    }

    LODEntry* entry = lodFile->getItemIndex(entryName);
    i32 fileSize = entry->size;
    t_lod_file_adapter stream(lodFile);
    return load_text(name, stream, fileSize);
}
}
}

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
TSpreadsheetResource* load_spreadsheet(
    const char* name, TAbstractFile& stream, i32 fileSize)
{
    TAutoArrayPtr<char> data(new char[fileSize]);
    stream.read(data.get(), fileSize);
    return new TSpreadsheetResource(name, fileSize, data.get());
}

TSpreadsheetResource* find_and_load_spreadsheet(const char* name)
{
    FILE* file = platform::openFile(loose_file_path(name).c_str(), "rb");

    if (file) {
        TSpreadsheetResource* result;
        try {
            fseek(file, 0, SEEK_END);
            i32 fileSize = ftell(file);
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

    const char* entryName = name;
    LODFile* lodFile = lookup_text_resource(entryName);

    if (!lodFile) {
        report_missing_bitmap_resource(
            "GetSpreadsheet",
            RType_text, name);
        return NULL;
    }

    LODEntry* entry = lodFile->getItemIndex(entryName);
    i32 fileSize = entry->size;
    t_lod_file_adapter stream(lodFile);
    return load_spreadsheet(name, stream, fileSize);
}
}
}

namespace ResourceManager {
static TSpreadsheetResource* archiveSheet(LODFile& archive, const char* name)
{
    if (!archive.pointAt(name))
        return NULL;
    LODEntry* entry = archive.getItemIndex(name);
    if (!entry || !entry->size || entry->size > 4 * 1024 * 1024)
        return NULL;
    t_lod_file_adapter stream(&archive);
    return load_spreadsheet(name, stream, entry->size);
}
}

bool ResourceManager::HasSheet(const char* name)
{
    if (FILE* file = platform::openFile(loose_file_path(name).c_str(), "rb")) {
        fclose(file);
        return true;
    }
    return lookup_text_resource(name) != NULL;
}

TSpreadsheetResource* ResourceManager::ExpansionSheet(const char* name)
{
    return g_expansionOpen ? archiveSheet(g_expansion, name) : NULL;
}

TSpreadsheetResource* ResourceManager::ClassTable(const char* name)
{
    return OpenClassSheets() ? archiveSheet(g_classes, name) : NULL;
}

TSpreadsheetResource* ResourceManager::PreviewClassTable(const char* name)
{
    return g_modOpen[classArchive] ? archiveSheet(g_mods[classArchive], name) : NULL;
}

TSpreadsheetResource* ResourceManager::EraScriptsSheet(const char* name)
{
    LODFile archive;
    if (!openModFile(archive, "ERA Scripts", "ERA Scripts.pac"))
        return NULL;
    TSpreadsheetResource* sheet = archiveSheet(archive, name);
    archive.clear();
    return sheet;
}

TSpreadsheetResource* ResourceManager::GetSpreadsheet(const char* name)
{
    TSpreadsheetResource* result = static_cast<TSpreadsheetResource*>(get_from_cache(name));
    if (result)
        return result;

    result = find_and_load_spreadsheet(name);
    if (result) {
        add_to_cache(result);
        g_cachedSpreadsheets.insert(result);
    }
    return result;
}

TSpreadsheetResource* ResourceManager::GetSpreadsheetFile(const char* path)
{
    TSpreadsheetResource* result = static_cast<TSpreadsheetResource*>(get_from_cache(path));
    if (result)
        return result;

    FILE* file = platform::openFile(path, "rb");
    if (!file)
        return NULL;
    try {
        fseek(file, 0, SEEK_END);
        const i32 fileSize = static_cast<i32>(ftell(file));
        fseek(file, 0, SEEK_SET);
        t_stdio_file_adapter stream(file);
        result = load_spreadsheet(path, stream, fileSize);
    } catch (...) {
        fclose(file);
        throw;
    }
    fclose(file);
    if (result) {
        add_to_cache(result);
        g_cachedSpreadsheets.insert(result);
    }
    return result;
}

namespace ResourceManager {
namespace {
// A sound directory stores the name without its extension. Search the
// active archives in order and take the first match.
bool load_sample_data(const char* localName, TAutoArrayPtr<char>& data, i32& size)
{
    std::string soundName = localName;
    std::string::size_type extension = soundName.find('.');
    if (extension != std::string::npos)
        soundName.erase(extension);
    if (loadModSound(soundName.c_str(), data, size))
        return true;

    TResourceArchiveContext& context =
        g_resourceArchiveProfiles[g_installedGameContext];
    u32 remaining = context.m_soundCount;
    const t_sound_file_id* archive = context.m_sounds;

    do {
        t_sound_file_id archiveIndex = *archive;
        t_sound_file_traits& descriptor =
            g_soundHeaderDescriptors[archiveIndex];
        for (i32 x = 0; x < descriptor.m_count; ++x) {
            if (compareIgnoringCase(descriptor.m_sounds[x].filename, soundName.c_str()))
                continue;

            SoundHeaderStruct& header = descriptor.m_sounds[x];
            size = header.size;
            data = TAutoArrayPtr<char>(new char[size]);
            platform::seekFile(descriptor.m_file, header.offset, platform::seekBegin);
            u32 bytesRead;
            platform::readFile(descriptor.m_file, data.get(), size, &bytesRead);
            return true;
        }
    } while (NEXT_ARCHIVE(archive, remaining));

    return false;
}

sample* find_and_load_sample(const char* name);

inline void report_missing_sound_resource(const char* context, const char* name)
{
    report_missing_resource(
        context, "sfx", name);
}

sample* find_and_load_sample(const char* name)
{
    FILE* file = platform::openFile(
        loose_file_path(name).c_str(),
        "rb");

    if (file) {
        sample* result;
        try {
            fseek(file, 0, SEEK_END);
            i32 size = ftell(file);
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
    i32 size;
    if (!load_sample_data(name, data, size)) {
        report_missing_sound_resource(
            "GetSample",
            name);
        static const char fallbackName[] = "default.wav";
        if (!load_sample_data(fallbackName, data, size)) {
            report_missing_sound_resource(
                "GetSample",
                fallbackName);
            return NULL;
        }
    }

    return new sample(name, data.get(), size, 0, MILES_MAX_VOLUME, MILES_PLAY_ONCE);
}
}
}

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
// TrainerX Native.era resource 101 is the game's AVZevnt0.def. WoG has a
// different picture under that name, so keep the two cache entries apart.
CSprite* ResourceManager::TrainerEventMarker()
{
    const char* name = "txevent.def";
    CSprite* sprite = static_cast<CSprite*>(get_from_cache(name));
    if (sprite)
        return sprite;
    LODFile& game = g_resourceLodArchives[lodSprite].m_file;
    const char* entry = "avzevnt0.def";
    if (!game.pointAt(entry))
        return NULL;
    const TAutoArrayPtr<u8> fileData(read_archive_file(&game, entry));
    return cache_sprite(load_sprite(name, fileData.get(), true));
}

CSprite* ResourceManager::GetSprite(const char* name)
{
    CSprite* sprite = static_cast<CSprite*>(get_from_cache(name));
    if (sprite)
        return sprite;

    // A resource folder's file comes before the archives. A name without
    // a stem stands for default.def there.
    u8* fileData = read_override_file(
        *name == '\0' || compareIgnoringCase(name, ".def") == 0 ? "default.def" : name);
    if (!fileData) {
        LODFile* lodFile = lookup_sprite_resource(name);

        // A missing sprite is replaced by the fallback sprite default.def.
        // The original looked the missing name up a second time instead and
        // returned no sprite, which most callers use at once.
        if (!lodFile) {
            report_missing_sprite_resource(
                "GetSprite",
                RType_sprite, name);
            if (compareIgnoringCase(name, "default.def") == 0)
                return NULL;
            return GetSprite("default.def");
        }

        fileData = read_archive_file(lodFile, sprite_entry(*lodFile, name));
    }

    sprite = cache_sprite(load_sprite(name, fileData, true));
    delete[] fileData;
    return sprite;
}

namespace ResourceManager {
namespace {
CSprite* cache_sprite(CSprite* sprite)
{
    if (sprite) {
        add_to_cache(sprite);
        g_cachedSprites.insert(sprite);
    }
    return sprite;
}

// Build the sprite of a DEF file. A shared load takes each frame from the
// cache by its name and caches the new ones. The private copy that a
// language switch loads does neither.
CSprite* load_sprite(const char* name, const u8* fileData, bool shared)
{
    CSprite* sprite;
    SpriteDefHeader Sdef;
    const u8* definitionPosition = fileData;
    memcpy(&Sdef, definitionPosition, sizeof(Sdef));
    definitionPosition += sizeof(Sdef);

    sprite = new CSprite(
        name, Sdef.type, Sdef.width, Sdef.height);
    if (!sprite)
        return NULL;

    SpriteSequence* sequences =
        new SpriteSequence[Sdef.numseqs];

    i32 sequenceIndex;
    for (sequenceIndex = 0;
         sequenceIndex < Sdef.numseqs;
         ++sequenceIndex) {
        SpriteDataHeader header;
        memcpy(&header, definitionPosition, sizeof(header));
        definitionPosition += sizeof(header);
        sequences[sequenceIndex].seqnumber = header.seqnumber;
        sequences[sequenceIndex].numframes = header.numframes;

        sequences[sequenceIndex].fname =
            new SpriteFrameName[sequences[sequenceIndex].numframes];
        memcpy(sequences[sequenceIndex].fname, definitionPosition,
               sequences[sequenceIndex].numframes * sizeof(SpriteFrameName));
        definitionPosition += sequences[sequenceIndex].numframes * sizeof(SpriteFrameName);

        sequences[sequenceIndex].frameOffsets = new i32[sequences[sequenceIndex].numframes];
        memcpy(sequences[sequenceIndex].frameOffsets, definitionPosition,
               sequences[sequenceIndex].numframes * sizeof(i32));
        definitionPosition += sequences[sequenceIndex].numframes * sizeof(i32);
    }

    for (sequenceIndex = 0;
         sequenceIndex < Sdef.numseqs;
         ++sequenceIndex) {
        // Directory position and animation number can differ.
        i32 sequenceNumber = sequences[sequenceIndex].seqnumber;
        sprite->AllocateSeq(sequenceNumber, sequences[sequenceIndex].numframes);

        for (i32 frameIndex = 0; frameIndex < sequences[sequenceIndex].numframes;
             ++frameIndex) {
            struct {
                i32 DataSize;
                i32 EncodingMethod;
                i32 Width;
                i32 Height;
            } sfHdr;
            struct {
                i32 DataSize;
                i32 EncodingMethod;
                i32 Width;
                i32 Height;
                i32 CroppedWidth;
                i32 CroppedHeight;
                i32 CroppedX;
                i32 CroppedY;
            } CroppedsfHdr;
            u8* framedata;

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
                framedata = new u8[CroppedsfHdr.DataSize];
                memcpy(framedata, fileData + (sequences[sequenceIndex].frameOffsets[frameIndex] + sizeof(CroppedsfHdr)),
                       CroppedsfHdr.DataSize);
            } else {
                memcpy(&sfHdr, definitionPosition,
                       sizeof(sfHdr));
                definitionPosition += sizeof(sfHdr);
                framedata = new u8[sfHdr.DataSize];
                memcpy(framedata,
                       fileData + sequences[sequenceIndex].frameOffsets[frameIndex],
                       sfHdr.DataSize);
            }

            CSpriteFrame* frame = NULL;
            if (shared)
                frame = static_cast<CSpriteFrame*>(get_from_cache(
                    sequences[sequenceIndex].fname[frameIndex]));
            const char* frameName = sequences[sequenceIndex].fname[frameIndex];
            // Some sprites give their own pictures the names of another's
            // (scnrvict.def and scnrvl.def, the spell effects C01spW0.def
            // and c01spw.def). Keep a different picture under a name of its
            // own. Retail bug: the original draws whichever was loaded
            // first.
            char ownName[16];
            if (frame && !frame->IsImage(
                    CroppedsfHdr.EncodingMethod, CroppedsfHdr.Width, CroppedsfHdr.Height,
                    CroppedsfHdr.CroppedWidth, CroppedsfHdr.CroppedHeight,
                    CroppedsfHdr.CroppedX, CroppedsfHdr.CroppedY,
                    framedata, CroppedsfHdr.DataSize)) {
                static u32 ownNames = 0;
                frame->Dispose();
                frame = NULL;
                sprintf(ownName, "#%u", ++ownNames);
                frameName = ownName;
            }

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
                        frameName,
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
                        frameName,
                        sfHdr.Width, sfHdr.Height,
                        framedata, sfHdr.DataSize,
                        TEncodingMethod(CroppedsfHdr.EncodingMethod));
                }

                if (shared)
                    add_to_cache(frame);
            }

            sprite->AddFrame(sequenceNumber, frame);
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

    TPalette24 pal24(reinterpret_cast<u8*>(Sdef.pal));
    if (ResourceManager::SaturatedGraphicsEasterEgg)
        pal24.AdjustHSV(-1.0f, -1.0f, 1.5f, 1.2f);

    TPalette16 pal16(
        pal24,
        RedBits, RedShift,
        GreenBits, GreenShift,
        BlueBits, BlueShift);

    sprite->SetPalette(pal16);
    sprite->SetPalette(pal24);

    // Three files of the game have two frames of their first sequence in
    // each other's place: the View Earth and View Air spell icons, two
    // small creature portraits and two pairs of the kingdom overview's
    // dwellings. The HD edition puts each pair back when the file is read,
    // unless the file is already right.
    if (HDCorrections()) {
        // A dwelling's frame is its row in gCreatureGenerator1Types.
        enum {
            FIRE_LAKE_FRAME = 14,
            WOLF_PEN_FRAME = 19,
            ORC_TOWER_FRAME = 39,
            HELL_HOLE_FRAME = 40
        };
        if (compareIgnoringCase(name, "spells.def") == 0)
            sprite->SwapFrames(CSprite::FIRST_SEQUENCE, eSpellViewEarth, eSpellViewAir,
                               "Sp04VwEr.pcx");
        if (compareIgnoringCase(name, "CPRSMALL.def") == 0)
            sprite->SwapFrames(CSprite::FIRST_SEQUENCE,
                               CREATURE_PORTRAIT_FIRST_FRAME + eCreatureWight,
                               CREATURE_PORTRAIT_FIRST_FRAME + eCreatureWraith,
                               "CPrS060N.pcx");
        if (compareIgnoringCase(name, "FlagPort.def") == 0) {
            sprite->SwapFrames(CSprite::FIRST_SEQUENCE, WOLF_PEN_FRAME, ORC_TOWER_FRAME,
                               "Flag088S.pcx");
            sprite->SwapFrames(CSprite::FIRST_SEQUENCE, FIRE_LAKE_FRAME, HELL_HOLE_FRAME,
                               "Flag050I.pcx");
        }
    }

    return sprite;
}
}
}

void ResourceManager::AddSprite(CSprite* sprite)
{
    add_to_cache(sprite);
}

bool ResourceManager::IsCached(const char* name)
{
    TCacheLock lock;
    return g_resourceCacheMap.find(name) != g_resourceCacheMap.end();
}

void ResourceManager::GetBackdrop(const char* resName, Bitmap16Bit* destBmap)
{
    Bitmap816* source = GetBitmap816(resName);
    if (source) {
        source->Draw(0, 0, source->GetWidth(), source->GetHeight(),
                     destBmap, 0, 0, false);
        source->Dispose();
    } else {
        report_missing_bitmap_resource(
            "GetBackdrop",
            RType_bitmap, resName);
    }
}

// Never called.
// Draw a 24-bit background. The error message calls it an 8-bit bitmap.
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

LODFile* ResourceManager::PointToSpriteResource(const char* name)
{
    return lookup_sprite_resource(name);
}

LODFile* ResourceManager::PointToBitmapResource(const char* name)
{
    return lookup_bitmap_resource(name);
}

// The size of the file that PointToBitmapResource finds, 0 without one. It
// stays ready to be read.
i32 ResourceManager::GetBitmapResourceSize(const char* name)
{
    LODFile* file = lookup_bitmap_resource(name);
    LODEntry* entry = file ? file->getItemIndex(modName(name)) : NULL;
    return entry ? entry->size : 0;
}

i32 ResourceManager::ReadFromResource(LODFile* resource, void* data,
                                       i32 numBytes)
{
    return resource->read(data, numBytes);
}

// Shutdown frees every cached entry regardless of its reference count.
void ResourceManager::Expunge()
{
    TCacheLock lock;
    for (TCacheMap::iterator position = g_resourceCacheMap.begin();
         position != g_resourceCacheMap.end(); ++position)
        delete position->second;

    g_resourceCacheMap.clear();
    g_cachedSpreadsheets.clear();
    g_cachedSprites.clear();
}

// Never called.
// Write one line per entry with the key, resource name, type and
// reference count.
bool ResourceManager::Report(const char* filename)
{
    FILE* file = platform::openFile(filename, "w");
    if (!file)
        return false;

    TCacheLock lock;
    for (TCacheMap::const_iterator position = g_resourceCacheMap.begin();
         position != g_resourceCacheMap.end(); ++position) {
        resource* value = position->second;
        fprintf(file, "%13s: %13s 0x%08x %d\n", static_cast<const char*>(position->first),
                value->get_Name(), value->get_resType(), value->GetReferenceCount());
    }

    fclose(file);
    return true;
}

// Never called.
// Only the unused cache report reads the count.
inline i32 resource::GetReferenceCount() const
{
    return ReferenceCount;
}

i32 resource::AddRef()
{
    ResourceManager::TCacheLock lock;
    return ++ReferenceCount;
}

i32 resource::Release()
{
    ResourceManager::TCacheLock lock;
    if (ReferenceCount > 0)
        --ReferenceCount;
    return ReferenceCount;
}

// The count, the search and the deletion are one step for the other
// threads.
void resource::Dispose()
{
    ResourceManager::TCacheLock lock;
    i32 referenceCount = Release();
    if (referenceCount == 0) {
        ResourceManager::TCacheMap::iterator found =
            ResourceManager::g_resourceCacheMap.find(get_Name());
        if (found != ResourceManager::g_resourceCacheMap.end()) {
            ResourceManager::g_resourceCacheMap.erase(found);
            ResourceManager::g_cachedSpreadsheets.erase(this);
            ResourceManager::g_cachedSprites.erase(this);
            delete this;
        }
        // Debug only. The report of a resource missing from
        // the cache.
#ifdef _DEBUG
        else {
            std::ostringstream message;
            message << "ResourceManager::Dispose tried to find '" << get_Name()
                    << "' in the cache and failed.";
            platform::showNotice(platform::activeWindow(), message.str().c_str(),
                        "ResourceManager", platform::noticePlain);
        }
#endif
    }
    // Debug only. The report of a resource the manager does not own.
#ifdef _DEBUG
    else if (referenceCount < 0) {
        std::ostringstream message;
        message << "ResourceManager::Dispose tried to dispose '" << get_Name()
                << "' but this object is not maintained by ResourceManager.";
        platform::showNotice(platform::activeWindow(), message.str().c_str(),
                    "ResourceManager", platform::noticePlain);
    }
#endif
}

// A sprite holds a reference for each frame in each sequence. Give
// them all back before removing the sprite. Release stops at zero, so
// the base call can still remove the cache entry.
void CSprite::Dispose()
{
    ResourceManager::TCacheLock lock;
    i32 referenceCount = Release();
    if (referenceCount == 0) {
        i32 sequenceCount = GetNumSeqs(get_resType());
        for (i32 sequence = 0; sequence < sequenceCount; ++sequence) {
            if (IsValidSeq(sequence)) {
                i32 frameCount = GetNumFrames(sequence);
                for (i32 frame = 0; frame < frameCount; ++frame) {
                    CSpriteFrame* image = GetFrame(sequence, frame);
                    if (image)
                        image->Dispose();
                }
            }
        }
        resource::Dispose();
    }
}

// A language switch reloads each cached resource that the previous or the
// next language archive holds and exchanges the contents of the two
// copies. Every window, widget and table that holds the cached object then
// draws the new language. The old contents stay allocated until the game
// ends: text tables may still point into them.
namespace ResourceManager {
namespace {
std::vector<resource*> g_replacedLanguageContents;

void add_archive_names(const LODFile& archive, std::vector<std::string>& names)
{
    for (i32 i = 0; i < archive.numEntries; ++i)
        if (archive.subindex[i].name[0])
            names.push_back(archive.subindex[i].name);
}

bool listed(const std::vector<std::string>& names, const char* name)
{
    for (std::vector<std::string>::const_iterator i = names.begin();
         i != names.end(); ++i)
        if (compareIgnoringCase(i->c_str(), name, sizeof(resource::TResourceName) - 1) == 0)
            return true;
    return false;
}

// Load a second copy of a sprite and exchange its frames and colors with
// the cached one, frame by frame where both have the same sequences. The
// frames are resources of their own that other sprites may share. A copy
// with other sequences (Buka's sysob12.def has a fourth frame) gives the
// cached sprite all of its own frames instead.
bool reload_sprite(CSprite& cached)
{
    // A resource folder's file is the same in every language.
    if (replacement_file(cached.get_Name(), cached.get_Name()))
        return false;
    LODFile* lodFile = lookup_sprite_resource(cached.get_Name());
    if (!lodFile)
        return false;
    TAutoArrayPtr<u8> fileData(
        read_archive_file(lodFile, sprite_entry(*lodFile, cached.get_Name())));
    CSprite* fresh = load_sprite(cached.get_Name(), fileData.get(), false);
    if (!fresh)
        return false;
    bool same = fresh->GetNumSeqs() == cached.GetNumSeqs();
    i32 sequence;
    for (sequence = 0; same && sequence < cached.GetNumSeqs(); ++sequence)
        same = fresh->IsValidSeq(sequence) == cached.IsValidSeq(sequence)
            && fresh->GetNumFrames(sequence) == cached.GetNumFrames(sequence);
    if (same) {
        for (sequence = 0; sequence < cached.GetNumSeqs(); ++sequence) {
            for (i32 frame = 0; frame < cached.GetNumFrames(sequence); ++frame) {
                CSpriteFrame* mine = cached.GetFrame(sequence, frame);
                CSpriteFrame* theirs = fresh->GetFrame(sequence, frame);
                if (mine && theirs)
                    mine->swap_content(*theirs);
            }
        }
        swap_resource_value(cached.GetPalette16(), fresh->GetPalette16());
        swap_resource_value(cached.GetPalette24(), fresh->GetPalette24());
    } else {
        cached.swap_content(*fresh);
    }
    g_replacedLanguageContents.push_back(fresh);
    return true;
}

template <class T>
void exchange(T* cached, T* fresh)
{
    if (!fresh)
        return;
    cached->swap_content(*fresh);
    g_replacedLanguageContents.push_back(fresh);
}

void reload(resource& cached)
{
    const char* name = cached.get_Name();
    switch (cached.get_resType()) {
    case RType_text:
        if (g_cachedSpreadsheets.count(&cached))
            exchange(static_cast<TSpreadsheetResource*>(&cached),
                     find_and_load_spreadsheet(name));
        else
            exchange(static_cast<TTextResource*>(&cached), find_and_load_text(name));
        break;
    case RType_font:
        exchange(static_cast<font*>(&cached), find_and_load_font(name));
        break;
    case RType_bitmap16:
        exchange(static_cast<Bitmap16Bit*>(&cached), find_and_load_bitmap16(name));
        break;
    case RType_bitmap8:
    case RType_bitmap24:
        // Both read through their Get functions, which consult the cache
        // first. Take the cached copy out of it for the moment.
        {
            TCacheMap::iterator entry = g_resourceCacheMap.find(name);
            if (entry == g_resourceCacheMap.end() || entry->second != &cached)
                break;
            g_resourceCacheMap.erase(entry);
            resource* fresh;
            if (cached.get_resType() == RType_bitmap8)
                fresh = GetBitmap816(name);
            else
                fresh = GetBitmap24(name);
            TCacheMap::iterator added = g_resourceCacheMap.find(name);
            if (added != g_resourceCacheMap.end())
                g_resourceCacheMap.erase(added);
            g_resourceCacheMap.insert(std::make_pair(t_resource_name(name), &cached));
            if (fresh && fresh != &cached) {
                if (cached.get_resType() == RType_bitmap8)
                    exchange(static_cast<Bitmap816*>(&cached), static_cast<Bitmap816*>(fresh));
                else
                    exchange(static_cast<Bitmap24Bit*>(&cached), static_cast<Bitmap24Bit*>(fresh));
            }
        }
        break;
    default:
        if (g_cachedSprites.count(&cached))
            reload_sprite(*static_cast<CSprite*>(&cached));
        break;
    }
}

// The archive that has the file: the one at path, which opened keeps, or for
// NULL one of the game's own. NULL if none has it.
LODFile* archive_with(const char* path, const char* name, LODFile& opened)
{
    if (path)
        return opened.open(path, 1) == 0 && opened.pointAt(name) ? &opened : NULL;
    bool selected = g_languageArchiveOpen;
    g_languageArchiveOpen = false;
    LODFile* archive = lookup_bitmap_resource(name);
    g_languageArchiveOpen = selected;
    return archive;
}
}
}

font* ResourceManager::LoadFontOf(const char* path, const char* name)
{
    LODFile opened;
    LODFile* archive = archive_with(path, name, opened);
    if (!archive)
        return NULL;
    i32 size = archive->getItemIndex(name)->size;
    t_lod_file_adapter stream(archive);
    return load_font(name, stream, size);
}

bool ResourceManager::ReadTextOf(const char* path, const char* name, std::string& data)
{
    LODFile opened;
    LODFile* archive = archive_with(path, name, opened);
    if (!archive)
        return false;
    data.resize(archive->getItemIndex(name)->size);
    return !data.empty() && archive->read(&data[0], data.size()) == 0;
}

bool ResourceManager::SelectLanguageArchive(const char* path)
{
    std::vector<std::string> names;
    if (g_languageArchiveOpen)
        add_archive_names(g_languageArchive, names);

    LODFile* next = NULL;
    LODFile opened;
    if (path) {
        if (opened.open(path, 1) != 0)
            return false;
        next = &opened;
        add_archive_names(opened, names);
    }

    g_languageArchive.clear();
    g_languageArchiveOpen = false;
    if (next) {
        if (g_languageArchive.open(path, 1) != 0)
            return false;
        g_languageArchiveOpen = true;
    }

    // Reloading cannot add or remove cache entries other than its own, and
    // the lock keeps the sound threads from doing it.
    TCacheLock lock;
    std::vector<resource*> affected;
    for (TCacheMap::iterator i = g_resourceCacheMap.begin();
         i != g_resourceCacheMap.end(); ++i)
        if (listed(names, i->second->get_Name()))
            affected.push_back(i->second);
    for (std::vector<resource*>::iterator j = affected.begin(); j != affected.end(); ++j)
        reload(**j);
    return true;
}
