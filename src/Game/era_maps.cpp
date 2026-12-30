// Maps that the game alone does not have: those larger than 144 squares, as "XXL.era" of
// ERA shows them, and those of WoG's editor. The game makes its fields as large as the map,
// so for the size only the small map and the lists need rules.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "mapformat.h"
#include "resourcemanager.h"
#include "expansion.h"
#include "csprite.h"
#include "singleselectionwindow.h"
#include "gzfile.h"
#include "gameversion.h"
#include "kb.h"
#include "winmgr.h"
#include "savegame.h"
#include "mapcell.h"
#include "era.h"
#include "era_choices.h"
#include "era_none.h"
#include "era_maps.h"
#include "era_cells.h"
#include <map>
#include "era_profile.h"
#include <io.h>
#include <limits.h>
#include <stdio.h>
#include <string>
#include <string.h>
#include <vector>

namespace Era {
bool mapFolders(std::vector<std::string>& folders)
{
    folders.clear();
    folders.push_back("Maps");
    if (!installed())
        return false;

    const char* maps = "Mods\\WoG\\Maps";
    folders.push_back(maps);
    const char* root = ResourceManager::ExpansionDirectory();
    if (root)
        folders.push_back(std::string(root) + "\\" + maps);
    return true;
}

// 0x4EF418 copies "Zutorial.tut" into the chosen map. Installations
// without the optional tutorial can still play the one from Complete.
std::string tutorialFolder()
{
    std::vector<std::string> folders;
    if (mapFolders(folders)) {
        for (unsigned i = 0; i < folders.size(); ++i) {
            const DWORD flags = GetFileAttributesA((folders[i] + "\\Zutorial.tut").c_str());
            if (flags != INVALID_FILE_ATTRIBUTES && !(flags & FILE_ATTRIBUTE_DIRECTORY))
                return folders[i];
        }
    }
    return "";
}

void showMapStartError()
{
    NormalDialog("Could not start this map. Check the map or campaign file. "
                 "For details, look in era.log in the profile directory or "
                 "beside the game.", NORMAL_DIALOG_DEFAULT);
}

// Placed heroes, returning heroes and a generated town hero share one
// list. Garrison heroes and unused placeholders do not take a slot.
static bool checkStartingRoster()
{
    return plugins() && (gbInCampaign || hugeMap() || wogMap(gpGame->sMapHeader.iVersion));
}

bool checkStartingHeroSlot(int owner)
{
    if (unsigned(owner) < kNumPlayers &&
        unsigned(gpGame->player[owner].numHeroes) < playerData::HERO_SLOT_COUNT)
        return true;
    if (!checkStartingRoster())
        return true;
    char text[128];
    if (unsigned(owner) >= kNumPlayers)
        sprintf(text, "Invalid starting hero owner %d", owner);
    else
        sprintf(text, "Player %d cannot start with more than %d active heroes", owner + 1,
                playerData::HERO_SLOT_COUNT);
    report(text);
    return false;
}

bool checkStartingHeroPool(int owner, int count)
{
    if (count || !checkStartingRoster())
        return true;
    char text[128];
    sprintf(text, "No starting hero is available for player %d", owner + 1);
    report(text);
    return false;
}

bool hugeMap()
{
    return MAP_WIDTH > MAP_DIMENSION_EXTRA_LARGE && MAP_HEIGHT > MAP_DIMENSION_EXTRA_LARGE && plugins();
}

// RMG_CustomizeObjectProperties.era intercepts SetVisibility (0x100171C0)
// and ResetVisibility (0x10017220). Even the radius of 360 set at 0x4026FA
// and 0x402751 by game bug fixes extended.dll is replaced at the call.
void cheatVisibility(MapCheat command)
{
    const bool menu = command == MenuRevealCheat;
    int x = menu ? APP_MENU_REVEAL_COORDINATE : 0;
    int y = x;
    int radius = menu ? APP_MENU_REVEAL_RADIUS : CHEAT_VISIBILITY_RADIUS;
    if (plugins()) {
        x = MAP_WIDTH / 2;
        y = MAP_HEIGHT / 2;
        radius = max(MAP_WIDTH, MAP_HEIGHT);
    }
    for (int level = 0; level < gpGame->GetNumMapLevels(); ++level) {
        if (command == HideCheat)
            gpGame->ResetVisibility(x, y, level, NO_PLAYER, radius);
        else
            gpGame->SetVisibility(x, y, level, giCurPlayer, radius, menu);
    }
}

// 0x10001EF0
int radarPixel(int square, int pixels, int squares) { return square * pixels / squares; }

float radarScale(int pixels, int squares) { return float(pixels) / float(squares); }

int radarOrigin(int pointer, int first, int pixels, float divisor, int squares, int visible)
{
    if (pointer <= first || visible >= squares || divisor <= 0)
        return 0;
    if (pointer >= first + pixels)
        return squares - visible;
    const int center = int((pointer - first) / divisor);
    return min(max(0, center - visible / 2), squares - visible);
}

// 0x10001D90. The next smaller number, if the quotient is rounded up. Otherwise a click on
// the first pixel of a square would find the square before it.
float radarDivisor(int pixels, int squares)
{
    float scale = radarScale(pixels, squares);
    if (double(scale) * squares > pixels) {
        unsigned int bits;
        memcpy(&bits, &scale, sizeof(bits));
        --bits;
        memcpy(&scale, &bits, sizeof(bits));
    }
    return scale;
}

// "mapSizeColumn" in XXL.json, shown at 0x584A7D
const char* sizeLetters(int size)
{
    const char* letters = size == MAP_DIMENSION_HUGE ? "H"
                        : size == MAP_DIMENSION_EXTRA_HUGE ? "XH"
                        : size == MAP_DIMENSION_GIANT ? "G" : NULL;
    return letters && installed() ? letters : NULL;
}

// scnrmpsz.def of the game and of "era_InterfaceAssets.pac":
//
//     36 72 108 144 all          36 72 108 144 180 216 252 all
int sizeFrame(int size, int frames)
{
    const int all = frames - 1, frame = size / MAP_DIMENSION_SMALL - 1;
    return size > 0 && size % MAP_DIMENSION_SMALL == 0 && frame < all ? frame : all;
}

int sizeFrames(const CSprite* icons)
{
    return icons ? icons->GetNumFrames(0) : MAP_SIZE_FRAME_ALL + 1;
}

// The archive with the seven sizes has the pictures of all buttons.
bool moreSizes(int frames)
{
    return installed() && frames > MAP_DIMENSION_GIANT / MAP_DIMENSION_SMALL;
}

// 0x10017620, 0x10017670
bool sizeShown(int size, int button, bool more)
{
    if (!button || size == button)
        return true;
    return more && size > button - MAP_DIMENSION_SMALL && (size < button || button == MAP_DIMENSION_GIANT);
}

// 0x10017460, 0x10017540
std::string sizeText(int size)
{
    char text[32] = "";
    if (size > 0)
        sprintf(text, "%dx%d", size, size);
    return text;
}

enum { pluginLimit = 0xffff, NoCount = -1 };

int boatLimit() { return plugins() ? pluginLimit : MAX_BUILT_BOATS; }
int boxLimit() { return plugins() ? pluginLimit : MAX_EVENTS_ON_MAP + MAX_BLACK_BOXES_ON_MAP; }

// The scripts of a game are part of version 43 (era_choice.h).
bool wideSave()
{
    return running() || gpGame->signPool.size() > UCHAR_MAX || gpGame->minePool.size() > UCHAR_MAX ||
        gpGame->garrisonPool.size() > UCHAR_MAX || gpGame->boatPool.size() > UCHAR_MAX;
}

int readCount(TAbstractFile* file, int saveVersion)
{
    int count = 0;
    const int size = saveVersion >= SAVE_FORMAT_WIDE_POOLS ? sizeof(count) : 1;
    if (file->read(&count, size) != size || unsigned(count) > pluginLimit)
        return NoCount;
    return count;
}

bool writeCount(TAbstractFile* file, int count)
{
    const int size = wideSave() ? sizeof(count) : 1;
    if (unsigned(count) > (size == 1 ? UCHAR_MAX : pluginLimit))
        return false;
    return file->write(&count, size) == size;
}

typedef std::map<int, std::vector<type_point> > LithPools;
static LithPools s_liths;
}

int game::addLith(int color, const type_point& point)
{
    if (color < 0 || color > SHRT_MAX || !point.is_valid() || unsigned(point.z) >= worldMap.GetNumLevels())
        return Era::NoRow;
    std::vector<type_point>& points =
        color < MONOLITH_POOL_COUNT ? two_way_liths[color] : Era::s_liths[color];
    points.push_back(point);
    return points.size() - 1;
}

const std::vector<type_point>& game::get_liths(i32 color) const
{
    if (unsigned(color) < MONOLITH_POOL_COUNT)
        return two_way_liths[color];
    static const std::vector<type_point> noExits;
    Era::LithPools::const_iterator pool = Era::s_liths.find(color);
    if (pool == Era::s_liths.end())
        return noExits;
    return pool->second;
}

namespace Era {
// What a saved game holds in front of the exits of a color.
enum LithHead { LithColor, LithCount, LithHeadSize };

void clearLiths() { s_liths.clear(); }

bool saveLiths(TAbstractFile* file)
{
    const int kinds = s_liths.size();
    if (file->write(&kinds, sizeof(kinds)) != sizeof(kinds))
        return false;
    for (LithPools::const_iterator pool = s_liths.begin(); pool != s_liths.end(); ++pool) {
        const int head[LithHeadSize] = { pool->first, int(pool->second.size()) };
        const int size = head[LithCount] * sizeof(type_point);
        if (file->write(head, sizeof(head)) != sizeof(head) || file->write(&pool->second[0], size) != size)
            return false;
    }
    return true;
}

bool loadLiths(TAbstractFile* file)
{
    // Each kind is the signed short objectIndex of a map cell. A second record for
    // a kind would silently replace its destinations, leaving bad indices in the map.
    LithPools loaded;
    const int layers = gpGame->GetNumMapLevels(), squares = MAP_WIDTH * MAP_HEIGHT * layers;
    int kinds;
    if (file->read(&kinds, sizeof(kinds)) != sizeof(kinds) ||
        kinds < 0 || kinds > SHRT_MAX + 1 - MONOLITH_POOL_COUNT)
        return false;
    for (; kinds > 0; --kinds) {
        int head[LithHeadSize];
        if (file->read(head, sizeof(head)) != sizeof(head) || head[LithColor] < MONOLITH_POOL_COUNT ||
            head[LithColor] > SHRT_MAX || loaded.find(head[LithColor]) != loaded.end() || head[LithCount] <= 0 || head[LithCount] > squares)
            return false;
        std::vector<type_point>& pool = loaded[head[LithColor]];
        pool.resize(head[LithCount]);
        const int size = head[LithCount] * sizeof(type_point);
        if (file->read(&pool[0], size) != size)
            return false;
        for (int i = 0; i < pool.size(); ++i)
            if (unsigned(pool[i].x) >= MAP_WIDTH || unsigned(pool[i].y) >= MAP_HEIGHT || unsigned(pool[i].z) >= layers)
                return false;
    }
    s_liths.swap(loaded);
    return true;
}

static bool isTwoWay(const type_point& at)
{
    if (!at.is_valid() || unsigned(at.z) >= gpGame->GetNumMapLevels())
        return false;
    const NewmapCell* cell = gpGame->get_cell(at);
    return cell->type != BOAT && canUncover(cell) && cell->cell_is_trigger() &&
           cell->get_map_object() == LITH_TWOWAY;
}

void findLiths(std::vector<type_point>* exits)
{
    clearLiths();
    if (!plugins())
        return;
    type_point at(0, 0, 0);
    for (at.z = 0; at.z < gpGame->GetNumMapLevels(); ++at.z)
        for (at.y = 0; at.y < MAP_HEIGHT; ++at.y)
            for (at.x = 0; at.x < MAP_WIDTH; ++at.x) {
                NewmapCell* cell = gpGame->get_cell(at);
                if (cell->objectIndex < MONOLITH_POOL_COUNT || !isTwoWay(at))
                    continue;
                // It gets a new number, or a monolith that comes later may get the same one.
                Uncovered bare(cell);
                cell->extraInfo = gpGame->addLith(cell->objectIndex, at);
            }
    if (s_liths.empty())
        return;
    for (int i = 0; i < MONOLITH_POOL_COUNT; ++i)
        for (int j = exits[i].size(); j--;)
            if (isTwoWay(exits[i][j]))
                exits[i].erase(exits[i].begin() + j);
}

// A protected map, _B1.cpp LoadProtected:
//
//     version (4)  filler                  the rest of the map
//     b x y z      ? ? ? ... ? ? 0 0 0     ...
//                  |---- length ----|
//
// The length is b with its two halves swapped, plus the smaller half, minus 1.
// The game refuses a map with the version 1.
enum { UnreadableVersion = 1 };

int unprotect(TAbstractFile* file, unsigned int version)
{
    const int high = version >> 4 & 15, low = version & 15;
    const int length = low * 16 + high + (low < high ? low : high) - 1;
    char filler[256 + 16];
    if (length < 3 || file->read(filler, length) != length || filler[length - 1] ||
        filler[length - 2] || filler[length - 3])
        return UnreadableVersion;
    return MAP_FORMAT_WAKE_OF_GODS;
}

int mapVersion(TAbstractFile* file, int version)
{
    return unsigned(version) > MAP_FORMAT_WAKE_OF_GODS && installed() ? unprotect(file, version) : version;
}

// 0x4C415D, 0x513790, 0x5836DE, 0x585BD6, 0x58C167: everything from Shadow of Death on, and
// "no hota maps.bin" takes out 32.
bool wogMap(int version)
{
    return version > MAP_FORMAT_SHADOW_OF_DEATH && version <= MAP_FORMAT_WAKE_OF_GODS &&
        version != MAP_FORMAT_HORN_OF_THE_ABYSS && installed();
}

// CheckFileTypeN at 0x5849C7 uses the map version in the row, including
// on the load screen. ScSelC.def in hmm35wog.pac adds the fourth frame.
int versionFrame(int version, const CSprite* icons)
{
    if (!wogMap(version))
        return CatalogFrameNone;
    return icons->HasFrame(0, kNumGameVersions) ? kNumGameVersions : GAME_VERSION_SOD;
}

// Erm.pas LoadMapInternalScripts, GameExt.pas 314: timed events whose text begins with
// "ZVSE", and the files in the folder of the map. A text in a map follows its length.
static const char scriptMark[] = "ZVSE";
enum { scriptMarkSize = sizeof(scriptMark) - 1 };

static bool mapScriptFiles(const char* name)
{
    std::string folder("Maps\\Resources\\");
    const char* dot = strrchr(name, '.');
    folder.append(name, dot ? dot - name : strlen(name));
    folder += "\\Data\\s\\";
    // Erm.pas LoadFixedScriptSet can name global scripts without any local .erm.
    const DWORD list = GetFileAttributesA((folder + "load only these scripts.txt").c_str());
    if (list != INVALID_FILE_ATTRIBUTES && !(list & FILE_ATTRIBUTE_DIRECTORY))
        return true;

    _finddata_t item;
    const intptr_t found = _findfirst((folder + "*.erm").c_str(), &item);
    if (found == -1)
        return false;
    bool scripts = false;
    do {
        scripts = !(item.attrib & _A_SUBDIR);
    } while (!scripts && _findnext(found, &item) == 0);
    _findclose(found);
    return scripts;
}

// A preview cannot instantiate the world's objects to find the event list.
// Skip the header (a map title can itself begin with ZVSE) and scan for a
// complete length-prefixed script and enough bytes for the event fields.
// Keep only the last seven bytes to catch split lengths and signatures.
//
//   [length:4][ZVSE][...message...][resources, players, dates, reserved]
//             |<----- length ----->|<--------- 50 or 51 bytes -------->|
static bool embeddedScript(TGzFile& file)
{
    NewSMapHeader header;
    if (header.Read(&file, GAME_SCENARIO_0) < 0)
        return false;
    const unsigned fields = NUM_RESOURCES * sizeof(int) + 2 + 2 * sizeof(short) + kNumTimedEventReserved +
        (header.iVersion >= MAP_FORMAT_SHADOW_OF_DEATH);
    enum { block = 8192, overlap = sizeof(int) + scriptMarkSize - 1 };
    char part[block + overlap];
    unsigned kept = 0;
    unsigned pending = UINT_MAX;
    for (;;) {
        const unsigned got = file.read(part + kept, block);
        if (!got || got > block)
            return false;
        if (pending != UINT_MAX) {
            if (got >= pending)
                return true;
            pending -= got;
        }
        const unsigned total = kept + got;
        for (unsigned i = sizeof(int); i + scriptMarkSize <= total; ++i) {
            if (part[i] != scriptMark[0] || memcmp(part + i, scriptMark, scriptMarkSize))
                continue;
            int length;
            memcpy(&length, part + i - sizeof(length), sizeof(length));
            if (length <= scriptMarkSize)
                continue;
            const unsigned needed = unsigned(length) + fields;
            const unsigned available = total - i;
            if (needed <= available)
                return true;
            if (needed - available < pending)
                pending = needed - available;
        }
        kept = total < overlap ? total : overlap;
        memmove(part, part + total - kept, kept);
    }
}

bool ownScripts(const char* directory, const char* name)
{
    if (mapScriptFiles(name))
        return true;
    std::string path(fileDirectory(directory));
    path += "\\";
    path += name;
    try {
        TGzFile file(path.c_str(), "rb");
        return embeddedScript(file);
    } catch (const TGzFile::TOpenFailure&) {
        return false;
    }
}

const char* ownScriptsNote()
{
    return "This map has scripts of its own. They will not run, so parts of the map may not work.";
}

bool acceptOwnScripts(const char* directory, const char* file)
{
    if (!installed() || !ownScripts(directory, file))
        return true;
    std::string text(ownScriptsNote());
    text += "\n\nPlay it all the same?";
    NormalDialog(text.c_str(), NORMAL_DIALOG_YESNO);
    return gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT;
}

void reportOwnScripts()
{
    const std::vector<TTimedEvent>& events = gpGame->worldMap.TimedEventList;
    for (int i = 0; i < events.size(); ++i)
        if (events[i].Message.size() > scriptMarkSize &&
            !strncmp(events[i].Message.c_str(), scriptMark, scriptMarkSize)) {
            report(ownScriptsNote());
            return;
        }
}
}
