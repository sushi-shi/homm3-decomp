// Maps larger than 144 squares, and the versions that WoG's editor writes. Included by
// integration.cpp. The rules are those of "XXL.era"; see era/parity/maps.md.
#include "era_maps.h"
#include "era_map_names.h"
#include "era_calendar.h"
#include "era_creature_bank.h"
#include "event_record.h"
#include "era_emissary.h"
#include "era_abyss.h"
#include "events.h"
#include "era_visits.h"
#include "era_forest.h"
#include "era_demolition.h"
#include "era_lang.h"
#include "era_spell_market.h"
#include "era_generation.h"
#include "philai.h"
#include "era_sites.h"
#include "era_cells.h"
#include "era_quest_log.h"
#include "seerhut.h"
#include <algorithm>

extern const TTextResource* AdventureEventText;

namespace Maps {
typedef std::vector<char> Bytes;

static void write(const char* name, const Bytes& bytes)
{
    TGzFile file(name, "wb6");
    if (!bytes.empty())
        file.write(&bytes[0], bytes.size());
}

static Bytes readAll(const char* name)
{
    Bytes bytes;
    TGzFile file(name, "rb");
    char part[4096];
    for (int got; (got = file.read(part, sizeof(part))) > 0;)
        bytes.insert(bytes.end(), part, part + got);
    return bytes;
}

// Ground without objects or events. One square of each layer is rock, so that a wrong width
// of the rows shows.
static bool loadGround(int size, bool deep)
{
    const int layers = deep ? 2 : 1;
    Bytes map(size * size * 7 * layers + 3 * sizeof(int));
    for (int z = 0; z < layers; ++z)
        map[(size * size * z + size * (size - 2) + size - 3) * 7] = eTerrainRock;
    MAP_WIDTH = MAP_HEIGHT = size;
    write("maps-test.gz", map);
    TGzFile file("maps-test.gz", "rb");
    return gpGame->worldMap.Read(&file, size, deep, game::MapVersion) == 0;
}

//     0 . . . . . pixels - 1
//     +-----------+
//     |0,0        |   every square is inside, no pixel stays empty,
//     |           |   and a click on a pixel finds one of its squares
//     |        n,n|
//     +-----------+
static void checkRadar(int size)
{
    const int pixels = 144;
    char text[96];
    bool inside = true, full = true, found = true;
    int last = -1;
    for (int square = 0; square < size; ++square) {
        const int pixel = Era::radarPixel(square, pixels, size);
        inside = inside && pixel >= 0 && pixel < pixels;
        full = full && pixel >= last && pixel - last <= 1;
        last = pixel;
    }
    const float divisor = Era::radarDivisor(pixels, size);
    for (int pixel = 0; pixel < pixels; ++pixel) {
        const int square = int(pixel / divisor);
        // The first square of a pixel, or the one before it if that one covers its left part.
        const int at = Era::radarPixel(square, pixels, size);
        found = found && square < size && (at == pixel || at == pixel - 1);
    }
    sprintf(text, "the squares of a map of %d stay inside the small map", size);
    check(inside, text);
    sprintf(text, "the squares of a map of %d fill the small map", size);
    check(full && last == pixels - 1, text);
    sprintf(text, "a click on the small map finds a square of a map of %d", size);
    check(found, text);

    const float zoom[] = { VIEW_WORLD_TILE_SCALE_FULL, VIEW_WORLD_TILE_SCALE_MID, VIEW_WORLD_TILE_SCALE_FAR };
    for (int level = 0; level < 3; ++level) {
        const int shown = min(size, advManager::ADVENTURE_SCREEN_WIDTH / int(zoom[level]));
        check(Era::radarOrigin(-200, 644, pixels, divisor, size, shown) == 0 &&
              Era::radarOrigin(644 + pixels - 1, 644, pixels, divisor, size, shown) == size - shown &&
              Era::radarOrigin(644 + pixels, 644, pixels, divisor, size, shown) == size - shown &&
              Era::radarOrigin(4096, 8, pixels, divisor, size, shown) == size - shown &&
              Era::radarOrigin(644 + 72, 644, pixels, divisor, size, shown) == size / 2 - shown / 2,
              "world radar dragging beyond an edge stays on the last page at every zoom");
    }
}

// HE:P with flag 1 records a teleport even when the hero had no tile.
static void checkSummoning()
{
    hero lord;
    lord.type_obscuring_object::initialize();
    lord.id = eHeroXeron;
    lord.facing = MAP_DIRECTION_EAST;
    const type_point arrival(2, 1, 1), next(3, 1, 1);
    const int first = gpGame->get_cell(arrival)->type;
    const int second = gpGame->get_cell(next)->type;
    type_record_teleport summoned(&lord, arrival);
    lord.mapX = arrival.x;
    lord.mapY = arrival.y;
    lord.mapZ = arrival.z;
    lord.obscure_cell();
    type_record_teleport moved(&lord, next);
    lord.restore_cell();
    lord.mapX = next.x;
    lord.obscure_cell();
    moved.undo();
    check(lord.is_on_map() && lord.get_location() == arrival &&
          gpGame->get_cell(arrival)->type == HERO && gpGame->get_cell(next)->type == second,
          "undo a later teleport to restore the previous square underground");
    summoned.undo();
    check(!lord.is_on_map() && lord.get_location() == type_point(-1, -1, -1) &&
          gpGame->get_cell(arrival)->type == first,
          "undo the first teleport of a summoned hero without covering a square");
}

// SetVisibility indexes mapExtra by MAP_WIDTH and MAP_HEIGHT. Exercise the
// second layer as well as a tall rectangle where only the longer radius fits.
static void checkCheatVisibility(int width, int height)
{
    const int oldWidth = MAP_WIDTH, oldHeight = MAP_HEIGHT, player = giCurPlayer;
    const i32 history = gpGame->recordedEventCount();
    unsigned short* const oldExtra = mapExtra;
    const int cells = 2 * width * height;
    std::vector<unsigned short> bits(cells, MAP_EXTRA_MONSTER);
    mapExtra = &bits[0];
    MAP_WIDTH = width;
    MAP_HEIGHT = height;
    giCurPlayer = 0;
    const unsigned short shown = MAP_EXTRA_MONSTER | gpGame->GetTeamMask(giCurPlayer);
    Era::cheatVisibility(Era::MenuRevealCheat);
    check(!MapExtraPosAndAdjacentsSet(-1, -1, -1, 1) && !MapExtraPosAndAdjacentsSet(0, 0, 2, 1) &&
          MapExtraPosAndAdjacentsSet(-1, 0, 1, 1) && MapExtraPosAndAdjacentsSet(width - 1, height - 1, 1, 1),
          "teleport visibility ignores absent layers and keeps the edge squares");
    check(std::count(bits.begin(), bits.end(), shown) == cells && gpGame->recordedEventCount() == history,
          "the Reveal menu uncovers both layers for the current team without recording a replay");
    Era::cheatVisibility(Era::HideCheat);
    check(std::count(bits.begin(), bits.end(), MAP_EXTRA_MONSTER) == cells &&
          gpGame->recordedEventCount() == history + 2,
          "the typed hide cheat keeps the monster bit and records both layers");
    Era::cheatVisibility(Era::RevealCheat);
    check(std::count(bits.begin(), bits.end(), shown) == cells && gpGame->recordedEventCount() == history + 4,
          "the typed reveal cheat records both layers");
    gpGame->clear_event_records();
    giCurPlayer = player;
    MAP_WIDTH = oldWidth;
    MAP_HEIGHT = oldHeight;
    mapExtra = oldExtra;
}

static void checkSizes()
{
    static const int sizes[] = { 180, 216, 252 };
    checkRadar(144);
    int i;
    for (i = 0; i < 3; ++i)
        checkRadar(sizes[i]);
    // 0x10001D90 takes the next smaller number for all three.
    check(double(Era::radarDivisor(144, 180)) * 180 <= 144 && int(140 / Era::radarDivisor(144, 180)) == 175,
          "pixel 140 of a map of 180 is square 175, not 174");
    check(Era::sizeFrames(NULL) == 5 && !Era::moreSizes(5) && !Era::moreSizes(7) &&
          Era::moreSizes(8) == Era::installed(),
          "only a complete set of icons with ERA installed offers the three larger buttons");
    check(Era::sizeFrame(36, 8) == 0 && Era::sizeFrame(144, 8) == 3 && Era::sizeFrame(180, 8) == 4 &&
          Era::sizeFrame(216, 8) == 5 && Era::sizeFrame(252, 8) == 6 && Era::sizeFrame(0, 8) == 7 &&
          Era::sizeFrame(288, 8) == 7 && Era::sizeFrame(100, 8) == 7,
          "the pictures of the seven sizes");
    check(Era::sizeFrame(144, 5) == 3 && Era::sizeFrame(180, 5) == 4 && Era::sizeFrame(0, 5) == 4,
          "without the pictures of the mods a large map has the one for all sizes");
    // RMG_CustomizeObjectProperties.era, 0x10017620: jle 0x10017651 (size <= button), then
    // size > button - 36; a larger size only at the button of 252.
    check(Era::sizeShown(72, 72, true) && Era::sizeShown(37, 72, true) && !Era::sizeShown(36, 72, true) &&
          !Era::sizeShown(73, 72, true) && Era::sizeShown(73, 108, true),
          "a button of the list takes the sizes above the one before it");
    check(Era::sizeShown(252, 252, true) && Era::sizeShown(300, 252, true) && Era::sizeShown(217, 252, true) &&
          !Era::sizeShown(216, 252, true) && !Era::sizeShown(300, 216, true),
          "the last button takes all larger maps");
    check(Era::sizeShown(72, 72, false) && !Era::sizeShown(71, 72, false) && Era::sizeShown(180, 0, false) &&
          Era::sizeShown(180, 0, true), "in the game a button takes its own size only, and the last one all maps");
    check(Era::sizeText(252) == "252x252" && Era::sizeText(36) == "36x36" && Era::sizeText(0).empty(),
          "the size below its picture");

    const int width = MAP_WIDTH, height = MAP_HEIGHT;
    for (i = 0; i < 3; ++i) {
        char text[96];
        const int size = sizes[i];
        bool good = loadGround(size, true) && Era::hugeMap();
        if (good) {
            if (size == 252) {
                checkSummoning();
                checkCheatVisibility(252, 252);
                checkCheatVisibility(71, 251);
            }
            {
                TGzFile file("maps-first.gz", "wb6");
                good = gpGame->worldMap.Save(&file, size, true) == 0;
            }
            if (good) {
                TGzFile file("maps-first.gz", "rb");
                good = gpGame->worldMap.Load(&file, size, true, game::SavedGameVersion) == 0;
            }
            NewfullMap& map = gpGame->worldMap;
            good = good && map.cell(size - 3, size - 2, 1)->GroundSet == eTerrainRock &&
                map.cell(size - 3, size - 2, 0)->GroundSet == eTerrainRock &&
                map.cell(size - 1, size - 1, 1)->GroundSet == eTerrainDirt;
            if (good) {
                TGzFile file("maps-second.gz", "wb6");
                good = map.Save(&file, size, true) == 0;
            }
            good = good && readAll("maps-first.gz") == readAll("maps-second.gz");
        }
        sprintf(text, "a map of %d with two layers is the same after a saved game", size);
        check(good, text);
    }
    check(loadGround(144, false) && !Era::hugeMap(), "a map of 144 keeps the game's small map");
    // A version 42 surface stores 22 bytes per cell. Then come two
    // four-byte object counts, five two-byte lists and two event counts.
    // The test surface has one rock. Other cells are passable dirt.
    {
        const int cells = 144 * 144;
        Bytes expected(22 * cells + 26);
        for (int n = 0; n < cells; ++n) {
            const int pos = 22 * n;
            if (n == 142 * 144 + 141) {
                expected[pos] = 9;
                expected[pos + 7] = 1;
            } else {
                expected[pos + 6] = 64;
            }
            memset(&expected[pos + 10], 0xff, 4);
        }
        bool saved;
        {
            TGzFile file("maps-xl.gz", "wb6");
            saved = gpGame->worldMap.Save(&file, 144, false) == 0;
        }
        check(saved && readAll("maps-xl.gz") == expected,
              "an XL surface keeps the original version 42 cell and list bytes");
        DeleteFileA("maps-xl.gz");
    }
    check(NewfullMap::canPlaySize(37) && NewfullMap::canPlaySize(252) && NewfullMap::canPlaySize(300) &&
          NewfullMap::canPlaySize(511), "non-standard map sides fit the signed map cursor");
    {
        NewfullMap& map = gpGame->worldMap;
        TGzFile file("maps-test.gz", "rb");
        check(map.Read(&file, 0, false, game::MapVersion) < 0 &&
              map.Read(&file, -1, false, game::MapVersion) < 0 &&
              map.Load(&file, 512, true, game::SavedGameVersion) < 0 &&
              map.Load(&file, 65536, true, SAVE_FORMAT_WIDE_POOLS) < 0 &&
              map.GetNumLevels() == 1 && map.cell(141, 142, 0)->GroundSet == eTerrainRock,
              "an impossible map side leaves the active layers intact");
    }
    {
        TGzFile file("maps-side.gz", "wb6");
        check(gpGame->worldMap.Save(&file, 144, true) < 0 && gpGame->worldMap.Save(&file, 145, false) < 0,
              "a save must use the active layer count and row width");
    }
    DeleteFileA("maps-side.gz");
    loadEmptySurface();
    MAP_WIDTH = width;
    MAP_HEIGHT = height;
}
}

namespace Maps {
static void add(Bytes& bytes, const void* data, int size)
{
    const char* from = static_cast<const char*>(data);
    bytes.insert(bytes.end(), from, from + size);
}

static void number(Bytes& bytes, int value) { add(bytes, &value, sizeof(value)); }

static void text(Bytes& bytes, const char* words)
{
    number(bytes, strlen(words));
    add(bytes, words, strlen(words));
}

// The header of a map in the layout of Shadow of Death, after its version.
static void header(Bytes& bytes, const char* title = "Gods")
{
    // Human, computer, behaviour, towns (3), random town, main town, random hero, hero,
    // places kept for heroes, names of heroes (4).
    static const unsigned char seat[] = { 1, 1, 0, 0, 0xff, 1, 0, 0, 0, 0xff, 0, 0, 0, 0, 0 };
    static const char zero[64] = { 0 };
    bytes.push_back(1);
    number(bytes, 252);
    bytes.push_back(1);
    text(bytes, title);
    text(bytes, "A map of the editor");
    bytes.push_back(2);
    bytes.push_back(0);
    for (int i = 0; i < kNumPlayers; ++i)
        add(bytes, seat, sizeof(seat));
    bytes.push_back(-1);               // victory
    bytes.push_back(-1);               // loss
    bytes.push_back(0);                // teams
    add(bytes, zero, (kNumHeroes + 7) / 8);
    number(bytes, 0);                  // kept places
    bytes.push_back(0);                // changed heroes
    add(bytes, zero, kNumMapReserved);
}

// The filler of a protected map: version 0x12345637 has 0x73 + 3 - 1 bytes.
static Bytes protect(int length, int last)
{
    Bytes bytes;
    number(bytes, 0x12345637);
    for (int i = 0; i < length; ++i)
        bytes.push_back(i < length - 3 ? char(i * 7 + 1) : 0);
    bytes[bytes.size() - 1] = last;
    return bytes;
}

// The version that a map has after its header is read, or 0 if that fails or stops at the
// wrong byte.
static int readHeader(Bytes bytes)
{
    header(bytes);
    bytes.push_back(0x5a);
    write("maps-header.gz", bytes);
    TGzFile file("maps-header.gz", "rb");
    NewSMapHeader map;
    char next = 0;
    if (map.Read(&file, 0) < 0 || file.read(&next, 1) != 1 || next != 0x5a ||
        map.Name != "Gods" || map.Size != 252 || !map.HasTwoLayers || map.numPlayers != kNumPlayers)
        return 0;
    return map.iVersion;
}

static bool scripts(const char* words, int length, int offset = 100, int fields = 51)
{
    Bytes bytes;
    number(bytes, MAP_FORMAT_WAKE_OF_GODS);
    header(bytes, "ZVSE in a title is not a script");
    bytes.resize(bytes.size() + offset);
    number(bytes, length);
    add(bytes, words, strlen(words));
    bytes.resize(bytes.size() + fields);
    write("maps-scripts.h3m", bytes);
    return Era::ownScripts(".", "maps-scripts.h3m");
}

static void checkLongEvent()
{
    loadEmptySurface();
    std::string message("ZVSE");
    message.resize(40000, '!');
    Bytes data(36 * 36 * 7 + 2 * sizeof(int));
    number(data, 1);
    text(data, "Day one");
    text(data, message.c_str());
    data.resize(data.size() + 51, 0);
    write("maps-message.gz", data);
    NewfullMap& map = gpGame->worldMap;
    bool ok;
    {
        TGzFile file("maps-message.gz", "rb");
        ok = map.Read(&file, 36, false, MAP_FORMAT_WAKE_OF_GODS) == 0 && map.TimedEventList.size() == 1 &&
             map.TimedEventList[0].Message == message;
    }
    {
        TGzFile file("maps-message.gz", "wb6");
        ok = ok && map.Save(&file, 36, false) == 0;
    }
    if (ok) {
        TGzFile file("maps-message.gz", "rb");
        ok = map.Load(&file, 36, false, SAVE_FORMAT_WIDE_POOLS) == 0 && map.TimedEventList.size() == 1 &&
             map.TimedEventList[0].Message == message && map.TimedEventList[0].FirstTime == 1;
    }
    check(ok, "a 40000-byte map event keeps its message and date through a saved game");
    {
        TGzFile file("maps-message.gz", "wb6");
        message.resize(65536, '!');
        check(game::saveString(&file, message) < 0, "a message too large for two bytes cannot wrap");
    }
    DeleteFileA("maps-message.gz");
    loadEmptySurface();
}

static void checkScriptFolder()
{
    CreateDirectoryA("Maps", NULL);
    CreateDirectoryA("Maps\\Resources", NULL);
    CreateDirectoryA("Maps\\Resources\\maps-scripts", NULL);
    CreateDirectoryA("Maps\\Resources\\maps-scripts\\Data", NULL);
    CreateDirectoryA("Maps\\Resources\\maps-scripts\\Data\\s", NULL);
    const char* paths[] = {
        "Maps\\Resources\\maps-scripts\\Data\\s\\quests.erm",
        "Maps\\Resources\\maps-scripts\\Data\\s\\load only these scripts.txt"
    };
    for (int i = 0; i < 2; ++i) {
        FILE* file = fopen(paths[i], "wb");
        const bool created = file != NULL;
        if (created) {
            fputs(i ? "global.erm\n" : "ZVSE\n", file);
            fclose(file);
        }
        check(created && Era::ownScripts(".", "maps-scripts.h3m"),
              i ? "a map can request a fixed list of global scripts" : "a map can bring its own ERM files");
        DeleteFileA(paths[i]);
    }
    check(!Era::ownScripts(".", "maps-scripts.h3m"), "an empty script folder does not trigger a warning");
    RemoveDirectoryA("Maps\\Resources\\maps-scripts\\Data\\s");
    RemoveDirectoryA("Maps\\Resources\\maps-scripts\\Data");
    RemoveDirectoryA("Maps\\Resources\\maps-scripts");
}

static void checkVersions()
{
    static const struct { int version; bool plays; const char* what; } versions[] = {
        { MAP_FORMAT_SHADOW_OF_DEATH, true, "a map of Shadow of Death is read" },
        { MAP_FORMAT_WAKE_OF_GODS, true, "a map of WoG's editor is read like one of Shadow of Death" },
        { 29, true, "the version immediately after Shadow of Death uses the same header" },
        { 31, true, "the version before Horn of the Abyss remains visible" },
        { MAP_FORMAT_HORN_OF_THE_ABYSS, false, "a map of Horn of the Abyss is refused" },
        { 33, true, "the version after Horn of the Abyss remains visible" },
        { 50, true, "the last version before WoG keeps its version marker" },
        { 1, false, "an unknown old version is refused" }
    };
    for (int i = 0; i < sizeof(versions) / sizeof(versions[0]); ++i) {
        Bytes bytes;
        number(bytes, versions[i].version);
        check(readHeader(bytes) == (versions[i].plays ? versions[i].version : 0), versions[i].what);
    }
    // _B1.cpp LoadProtected
    check(readHeader(protect(117, 0)) == MAP_FORMAT_WAKE_OF_GODS, "a protected map is read behind its filler");
    check(readHeader(protect(117, 1)) == 0, "a protected map is refused if its filler does not end with zeros");
    check(readHeader(protect(116, 0)) == 0, "the length of the filler comes from the version");
    Bytes tiny;
    number(tiny, 0x100);
    check(readHeader(tiny) == 0, "a protected map without filler is refused");

    // Erm.pas 3028: timed events that begin with ZVSE.
    check(scripts("ZVSE\r\n!#VRv1:S1;", 16), "a map with a script in an event has scripts of its own");
    check(!scripts("ZVSE\r\n!#VRv1:S1;", 1 << 24) && !scripts("A ZVSE", 6) && !scripts("Good morning", 12) &&
          !scripts("ZVSE", 4) && !scripts("zvse!", 5) && !scripts("ZVSE!", 5, 100, 50),
          "a title, a short or lowercase signature and a truncated event are not scripts");
    std::string longEvent("ZVSE");
    longEvent.resize(18000, '!');
    check(scripts("ZVSE!", 5, 8190) && scripts("ZVSE!", 5, 8186) &&
          scripts(longEvent.c_str(), longEvent.size(), 8184),
          "split lengths, split signatures and multi-block event texts are detected");
    scripts("ZVSE\r\n!#VRv1:S1;", 16);
    Headless::said.clear();
    Headless::answers.clear();
    Headless::answers.push_back(DIALOG_RETURN_CANCEL);
    check(!Era::acceptOwnScripts(".", "maps-scripts.h3m") && Headless::said.size() == 1,
          "the player can go back to the list");
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    check(Era::acceptOwnScripts(".", "maps-scripts.h3m"), "the player can start a map with scripts of its own");
    Headless::said.clear();
    scripts("Good morning", 12);
    check(Era::acceptOwnScripts(".", "maps-scripts.h3m") && Headless::said.empty(),
          "a map without scripts starts without a question");
    checkScriptFolder();
    checkLongEvent();
}
}

extern std::vector<std::string> g_seerHutNames;

namespace Maps {
static BlackBoxData emptyBox()
{
    BlackBoxData box;
    box.HasCustomGuardians = false;
    box.ExperienceBonus = box.ManaBonus = 0;
    box.MoraleBonus = box.LuckBonus = 0;
    memset(box.ResQty, 0, sizeof(box.ResQty));
    memset(box.PrimarySkillBonus, 0, sizeof(box.PrimarySkillBonus));
    box.Guardians.Initialize();
    box.Creatures.Initialize();
    return box;
}

// Ban Town Portal and Dimension Door. WoG passes them to PA:S in
// this order, even though Dimension Door has the smaller spell ID.
static void checkBoxSpells()
{
    NewfullMap& map = gpGame->worldMap;
    NewmapCell* cell = map.cell(13, 13, 0);
    const NewmapCell old = *cell;
    cell->type = BLACK_BOX;
    cell->is_trigger = 1;
    cell->black_box_info.set_index(map.BlackBoxList.size());
    map.BlackBoxList.push_back(emptyBox());
    BlackBoxData::TSpellList& spells = map.BlackBoxList.back().Spells;
    spells.push_back(eSpellPortal);
    spells.push_back(eSpellDimensionWalk);
    spells.push_back(eSpellMagicBolt);
    spells.push_back(eSpellCure);
    Era::restrictSources();
    check(spells.size() == 2 && spells[0] == eSpellCure && spells[1] == eSpellMagicBolt,
          "the last spell fills each hole in WoG's ban order");
    spells.clear();
    spells.push_back(eSpellPortal);
    spells.push_back(eSpellPortal);
    spells.push_back(eSpellMagicBolt);
    Era::restrictSources();
    check(spells.size() == 2 && spells[0] == eSpellMagicBolt && spells[1] == eSpellPortal,
          "PA:S removes just the first occurrence of a banned spell");
    map.BlackBoxList.pop_back();
    *cell = old;
}

// Events and Pandora's Boxes beyond the ten bits that the game has for their number.
static void checkBoxes()
{
    static const int numbers[] = { 0, 399, 1023, 1024, 1500, 65534 };
    bool event = true, box = true;
    for (int i = 0; i < 6; ++i) {
        const int number = numbers[i], high = number / 1024 << 20, low = number % 1024;
        ExtraInfoUnion cell;
        cell.extraInfo = 0;
        cell.black_box_info.set_index(number);
        box = box && cell.extraInfo == high + low && cell.black_box_info.get_index() == number;
        cell.event_info.allow_player = 0xff;
        cell.event_info.allow_computer = cell.event_info.cancel_after_visit = 1;
        cell.event_info.set_index(number);
        event = event && cell.extraInfo == high + (0x3ff << 10) + low &&
            cell.event_info.get_index() == number;
    }
    // 0x10002AE8
    check(box, "a Pandora's Box has a number of 16 bits, the upper six in bits 20 to 25");
    check(event, "an event has the same number beside its players");

    loadEmptySurface();
    NewfullMap& map = gpGame->worldMap;
    map.BlackBoxList.resize(1500, emptyBox());
    // A message is saved only with the custom treasure record.
    map.BlackBoxList[1400].HasCustomTreasure = true;
    map.BlackBoxList[1400].Message = "number 1400";
    map.cell(5, 6, 0)->black_box_info.set_index(1400);
    bool good;
    {
        TGzFile file("maps-first.gz", "wb6");
        good = map.Save(&file, 36, false) == 0;
    }
    map.BlackBoxList.clear();
    if (good) {
        TGzFile file("maps-first.gz", "rb");
        good = map.Load(&file, 36, false, game::SavedGameVersion) == 0;
    }
    const unsigned int at = map.cell(5, 6, 0)->black_box_info.get_index();
    check(good && map.BlackBoxList.size() == 1500 && at == 1400 && map.BlackBoxList[at].Message == "number 1400",
          "1500 Pandora's Boxes come back from a saved game");
    loadEmptySurface();
}

//   x-1 x
//   +---+---+   The left cell should lead to the trigger, even when the
//   | # | @ |   unsigned drawing entry has its high bit set.
//   +---+---+
static bool objectTrigger(NewfullMap& map, int x, int index)
{
    NewmapCell* entrance = map.cell(x, 6, 0);
    NewmapCell* side = map.cell(x - 1, 6, 0);
    return entrance->object_type_index == index && entrance->is_trigger &&
        side->object_type_index == index && !side->is_trigger && side->get_trigger_cell() == entrance &&
        side->ObjectCellList.size() == 1 && side->ObjectCellList[0].ObjectIndex == index;
}

static CObjectType triggerShape(TAdventureObjectType kind, int subtype, int width)
{
    CObjectType shape;
    shape.ImageName = "pskill.def";
    shape.Type = kind;
    shape.Extra = subtype;
    shape.Width = width;
    shape.Height = 1;
    shape.IsUnderlay = false;
    shape.PlacementMask.set();
    shape.ShadowMask.reset();
    shape.TriggerMask.reset();
    shape.TriggerMask.set(CObjectType::_getBitPos(0, 0));
    shape.PassableMask.reset();
    return shape;
}

static void checkMapLabels()
{
    unsigned char flags[MaxInfoFlags] = { 0 };
    flags[WitchHutInfo] = flags[TreeOfKnowledgeInfo] = flags[BuoyInfo] = 3;
    flags[Shrine1Info] = flags[Shrine2Info] = 1;
    flags[Shrine3Info] = 2;
    gpGame->ExchangeInfoFlags(flags);
    unsigned char first[MaxInfoFlags], second[MaxInfoFlags];
    Era::mapNameInfo(first, 0);
    Era::mapNameInfo(second, 1);
    gpGame->ExchangeInfoFlags(flags);
    check(first[Shrine1Info] == 1 && first[Shrine2Info] == 1 && first[Shrine3Info] == 0 &&
          second[Shrine1Info] == 0 && second[Shrine2Info] == 0 && second[Shrine3Info] == 2 &&
          first[WitchHutInfo] == 1 && second[TreeOfKnowledgeInfo] == 2 &&
          !first[BuoyInfo] && !second[BuoyInfo] && flags[Shrine2Info] == 1 && flags[Shrine3Info] == 2,
          "Alt labels retain each viewer's knowledge of all shrine levels without teaching other players");

    NewmapCell person, vessel, site;
    person.type = HERO;
    vessel.type = BOAT;
    site.type = TOWN;
    Era::beginNames();
    check(Era::reserveMapName(person, -1, 0, 0, 0) && Era::reserveMapName(person, -1, 1, 0, 0) &&
          Era::reserveMapName(vessel, 65535, 0, 1, 0) && Era::reserveMapName(vessel, 65535, 0, 1, 1) &&
          !Era::reserveMapName(vessel, -1, 0, 1, 0),
          "two heroes and two boats on separate squares or levels get one Alt label each");
    check(Era::reserveMapName(person, 12, 5, 6, 0) && Era::reserveMapName(site, 12, 5, 6, 0) &&
          !Era::reserveMapName(site, 12, 4, 6, 0) && Era::reserveMapName(site, 65534, 3, 5, 0),
          "an occupant does not consume the label of a wide site or the highest real object number");
    Era::beginNames();
    check(Era::reserveMapName(site, 12, 5, 6, 0) && Era::reserveMapName(person, -1, 1, 0, 0),
          "a redraw starts a fresh set of Alt labels");
}

static void checkObjectIndices()
{
    loadEmptySurface();
    NewfullMap& map = gpGame->worldMap;
    map.ObjectTypes.push_back(triggerShape(SIGN, 0, 2));
    map.Sprites.push_back(ResourceManager::GetSprite(map.ObjectTypes[0].ImageName.c_str()));
    map.Objects.assign(65535, CObject(4, 6, 0, 0, 0));
    map.Objects[32768].x = 8;
    map.Objects[65534].x = 12;
    bool good = map.PlaceObject(32767, true) == 0 && map.PlaceObject(32768, true) == 0 &&
        map.PlaceObject(65534, true) == 0 && objectTrigger(map, 4, 32767) &&
        objectTrigger(map, 8, 32768) && objectTrigger(map, 12, 65534);
    check(good, "the high bit of an object index still leads to its trigger");
    map.Objects.push_back(CObject(16, 6, 0, 0, 0));
    check(map.PlaceObject(65535, true) < 0 && map.cell(16, 6, 0)->object_type_index == -1 &&
          map.cell(16, 6, 0)->ObjectCellList.empty(), "the absent object number cannot alias a live object");
    map.ObjectTypes.push_back(triggerShape(EVENT, 0, 1));
    map.Sprites.push_back(ResourceManager::GetSprite(map.ObjectTypes[1].ImageName.c_str()));
    map.Objects.back().TypeID = 1;
    check(map.PlaceObject(65535, true) == 0 && map.cell(16, 6, 0)->type == EVENT &&
          map.cell(16, 6, 0)->ObjectCellList.empty(),
          "a map can hold events after its final drawable object");
    {
        TGzFile file("maps-objects.gz", "wb6");
        good = good && map.Save(&file, 36, false) == 0;
    }
    if (good) {
        TGzFile file("maps-objects.gz", "rb");
        good = map.Load(&file, 36, false, game::SavedGameVersion) == 0;
    }
    check(good && map.Objects.size() == 65536 && objectTrigger(map, 4, 32767) &&
          objectTrigger(map, 8, 32768) && objectTrigger(map, 12, 65534) &&
          map.cell(16, 6, 0)->object_type_index == -1 && map.cell(16, 6, 0)->type == EVENT,
          "saved object indices distinguish 65534 from an event with no drawing index");
    if (good) {
        Bytes data = readAll("maps-objects.gz");
        // Each object has three coordinates and a two-byte template ID.
        // Five two-byte lists and two four-byte event counts follow it.
        const int offset = data.size() - (sizeof(int) + 65536 * 5 + 18);
        int declared = 0;
        if (offset > 0)
            memcpy(&declared, &data[offset], sizeof(declared));
        bool refused = false;
        if (declared == 65536) {
            declared = INT_MAX;
            memcpy(&data[offset], &declared, sizeof(declared));
            data.resize(offset + sizeof(int) + 5);
            write("maps-objects.gz", data);
            TGzFile file("maps-objects.gz", "rb");
            refused = map.Load(&file, 36, false, game::SavedGameVersion) < 0;
        }
        check(refused, "an inflated object count with a truncated table fails without a giant allocation");
    }
    DeleteFileA("maps-objects.gz");
    loadEmptySurface();
}

static void putMapObject(Bytes& bytes, int x, int type)
{
    bytes.push_back(char(x));
    bytes.push_back(4);
    bytes.push_back(0);
    number(bytes, type);
    bytes.resize(bytes.size() + kNumObjectReserved, 0);
}

static bool refusedObject(const Bytes& data)
{
    write("maps-object.gz", data);
    TGzFile file("maps-object.gz", "rb");
    CObject object;
    return gpGame->worldMap.readObject(&file, object, MAP_FORMAT_WAKE_OF_GODS) < 0;
}

static void checkObjectBounds()
{
    loadEmptySurface();
    NewfullMap& map = gpGame->worldMap;
    CObject candidate(4, 4, 0, 9, 0);
    check(!map.setObjectType(&candidate, ADVENTURE_OBJECT_TRAIT_COUNT, 0, -1) &&
          !map.setObjectType(&candidate, SIGN, 0, kNumTerrainTypes) &&
          !map.setObjectType(&candidate, SIGN, 123456, -1) &&
          candidate.TypeID == 9 && map.ObjectTypes.empty(),
          "a missing object template leaves its destination intact");
    gpGame->InsertObject(4, 4, 0, SIGN, 123456, 0);
    gpGame->InsertObject(-1, 4, 0, TERRAIN_HOLE, 0, 0);
    gpGame->InsertObject(MAP_WIDTH, 4, 0, TERRAIN_HOLE, 0, 0);
    check(map.Objects.empty(), "an invalid insertion cannot leave a stray drawing on the map");
    map.m_objectTypeTemplates[SIGN].push_back(triggerShape(SIGN, 32767, 1));
    map.ObjectTypes.resize(TMapObjectIndex::absent);
    check(!map.setObjectType(&candidate, SIGN, 32767, -1) && candidate.TypeID == 9 &&
          map.m_objectTypeTemplates[SIGN].back().m_mapTypeId == -1 &&
          map.ObjectTypes.size() == TMapObjectIndex::absent,
          "a full template table cannot claim the absent template index");
    NewmapCell trigger;
    trigger.is_trigger = 1;
    trigger.type = ARTIFACT;
    trigger.object_type_index = 0;
    trigger.objectIndex = 0;
    map.Objects.push_back(candidate);
    gpGame->ConvertObject(&trigger);
    check(map.Objects[0].TypeID == 9 && map.ObjectTypes.size() == TMapObjectIndex::absent,
          "changing a picture cannot append the absent template number");
    map.Objects.clear();
    map.ObjectTypes.clear();
    map.m_objectTypeTemplates[SIGN].pop_back();
    map.ObjectTypes.push_back(triggerShape(SIGN, 0, 1));
    map.ObjectTypes.push_back(triggerShape(BOAT, 0, 1));
    Bytes data;
    putMapObject(data, 4, 65536);
    text(data, "first");
    data.resize(data.size() + kNumSignReserved, 0);
    check(refusedObject(data) && gpGame->signPool.empty(),
          "a four-byte template ID cannot wrap to the first template");
    data.clear();
    putMapObject(data, 4, 0);
    text(data, "short");
    check(refusedObject(data) && gpGame->signPool.empty(),
          "a truncated sign fails the object read and does not occupy a slot");

    data.clear();
    putMapObject(data, 4, 1);
    data[2] = 1;
    const bool layer = refusedObject(data);
    data[2] = 0;
    map.ObjectTypes[1].TriggerMask.reset();
    check(layer && refusedObject(data) && gpGame->boatPool.empty(),
          "a boat needs a real trigger on an existing layer");

    map.ObjectTypes.push_back(triggerShape(MINE, WOOD, 1));
    data.clear();
    putMapObject(data, 4, 2);
    const int field = data.size();
    number(data, kNumPlayers);
    const bool badOwner = refusedObject(data);
    data[field] = NO_PLAYER;
    map.ObjectTypes[2].Extra = 256;
    check(badOwner && refusedObject(data) && gpGame->minePool.empty(),
          "a mine cannot name an absent player or wrap an invalid subtype to wood");
    map.ObjectTypes[2].Extra = ABANDONED;
    data[field] = 0;
    const bool empty = refusedObject(data);
    data[field] = char(0x80);
    check(empty && refusedObject(data) && gpGame->minePool.empty(),
          "an abandoned mine needs at least one of the seven resources");
    data[field] = char(0x80 | (1 << GOLD));
    check(!refusedObject(data) && gpGame->minePool.size() == 1 &&
          gpGame->minePool[0].is_abandoned && gpGame->minePool[0].type == GOLD,
          "an unused mask bit cannot displace the sole eligible resource");
    if (gpGame->minePool.size() == 1) {
        NewmapCell* gate = map.cell(4, 4, 0);
        gate->type = MINE;
        gate->is_trigger = true;
        gate->extraInfo = 0;
        type_point start(-1, 0, 0);
        gpGame->minePool[0].type = -1;
        check(Era::nextMine(start) == -1, "an unused saved mine slot cannot receive a deed");
    }

    map.ObjectTypes.push_back(triggerShape(RESOURCE, 8, 1));
    data.clear();
    putMapObject(data, 4, 3);
    data.push_back(0);
    number(data, 7);
    data.resize(data.size() + kNumGameResourceReserved, 0);
    const bool ninth = refusedObject(data);
    map.ObjectTypes[3].Extra = 65543;
    check(ninth && refusedObject(data), "a pile cannot use a ninth resource or wrap a large ID to Mithril");
    data.resize(5);
    write("maps-object.gz", data);
    {
        TGzFile file("maps-object.gz", "rb");
        CObject object;
        check(map.loadObject(&file, object) < 0, "a saved drawing also checks the pile's full subtype");
    }

    data.clear();
    number(data, 100);
    data.resize(data.size() + 100, 'x');
    write("maps-object.gz", data);
    {
        TGzFile file("maps-object.gz", "rb");
        CObjectType shape;
        check(map.readObjectType(&file, shape) < 0, "an overlong template name is rejected before resource lookup");
    }

    map.ObjectTypes.push_back(triggerShape(HERO_PLACEHOLDER, 0, 1));
    data.clear();
    putMapObject(data, 4, 4);
    data.push_back(3);
    check(refusedObject(data), "a campaign placeholder needs a hero selector");
    data.push_back(char(kNumHeroes));
    check(refusedObject(data), "an unknown hero cannot be reserved for a campaign");
    data.back() = char(eHeroGelu);
    data[data.size() - 2] = NO_PLAYER;
    check(refusedObject(data), "a returning hero needs a player");
    data[data.size() - 2] = 3;
    data[2] = 1;
    check(refusedObject(data), "a hero cannot return on an absent map layer");
    data[2] = 0;
    map.ObjectTypes[4].TriggerMask.reset();
    check(refusedObject(data), "a placeholder needs an entrance on the map");
    map.ObjectTypes[4].TriggerMask.set(CObjectType::_getBitPos(0, 0));
    data.back() = char(t_hero_placeholder::HERO_ID_BY_POWER_RATING);
    check(refusedObject(data) && map.m_heroPlaceholders.empty(),
          "a truncated rank must not register the placeholder");

    // Clash of the Dragons, map three, has two named heroes and a
    // rank-one placeholder for player three. Only the ranked one has
    // a third byte. Keep all three object records adjacent here.
    data.clear();
    putMapObject(data, 4, 4);
    data.push_back(3);
    data.push_back(char(eHeroGelu));
    putMapObject(data, 5, 4);
    data.push_back(3);
    data.push_back(eHeroAlagar);
    putMapObject(data, 6, 4);
    data.push_back(3);
    data.push_back(char(t_hero_placeholder::HERO_ID_BY_POWER_RATING));
    data.push_back(1);
    write("maps-object.gz", data);
    map.Objects.resize(3);
    {
        TGzFile file("maps-object.gz", "rb");
        const std::vector<t_hero_placeholder>& heroes = map.m_heroPlaceholders;
        check(map.readObject(&file, map.Objects[0], MAP_FORMAT_SHADOW_OF_DEATH) >= 0 &&
              map.readObject(&file, map.Objects[1], MAP_FORMAT_SHADOW_OF_DEATH) >= 0 &&
              map.readObject(&file, map.Objects[2], MAP_FORMAT_SHADOW_OF_DEATH) >= 0 &&
              heroes.size() == 3 && heroes[0].m_heroId == eHeroGelu &&
              heroes[1].m_heroId == eHeroAlagar && heroes[2].m_heroId == eHeroNone &&
              heroes[2].m_powerRating == 1 && heroes[2].m_owner == 3 &&
              heroes[2].m_object == &map.Objects[2],
              "the named and ranked campaign records keep their owners, heroes and locations");
    }

    loadEmptySurface();
    {
        TGzFile file("maps-object.gz", "wb6");
        check(map.Save(&file, 36, false) == 0, "save the empty surface for invalid reference checks");
    }
    const Bytes saved = readAll("maps-object.gz");
    if (saved.size() >= 22) {
        // The first saved cell has a two-byte object ID at 12 and a
        // four-byte drawing list size at 18. The object table is empty.
        data = saved;
        data[12] = data[13] = 0;
        write("maps-object.gz", data);
        {
            TGzFile file("maps-object.gz", "rb");
            check(map.Load(&file, 36, false, game::SavedGameVersion) < 0,
                  "a saved trigger cannot refer to an empty object table");
        }
        data = saved;
        data[7] |= 0x10; // trigger bit 12
        data[8] = RESOURCE;
        data[9] = 0;
        data[10] = 8;
        data[11] = 0;
        write("maps-object.gz", data);
        {
            TGzFile file("maps-object.gz", "rb");
            check(map.Load(&file, 36, false, SAVE_FORMAT_WIDE_POOLS) < 0,
                  "a saved trigger cannot introduce a ninth resource");
        }
        data = saved;
        data[20] = 1;
        write("maps-object.gz", data);
        {
            TGzFile file("maps-object.gz", "rb");
            check(map.Load(&file, 36, false, SAVE_FORMAT_WIDE_POOLS) < 0,
                  "a saved cell cannot draw more objects than it can name");
        }
    }
    if (saved.size() == 36 * 36 * 22 + 26) {
        // Count offsets after the cells. Corrupt the two custom lists
        // and each of the two event lists independently.
        static const int offsets[] = { 10, 12, 18, 22 };
        bool refused = true;
        for (int i = 0; i < 4; ++i) {
            data = saved;
            memset(&data[36 * 36 * 22 + offsets[i]], 0xff, i < 2 ? 2 : 4);
            write("maps-object.gz", data);
            TGzFile file("maps-object.gz", "rb");
            refused = refused && map.Load(&file, 36, false, SAVE_FORMAT_WIDE_POOLS) < 0;
        }
        check(refused, "negative treasure, monster and event list sizes fail before allocation");
    }
    DeleteFileA("maps-object.gz");
    loadEmptySurface();
}

// The sign's left tile overlaps the camp entrance. EraseObj removes
// both parts of the sign and refreshes the surviving trigger.
//
//    8  9       8  9
//   [C][S]  -> [C][ ]
static void checkRefugeeCamp()
{
    loadEmptySurface();
    NewfullMap& map = gpGame->worldMap;
    map.ObjectTypes.push_back(triggerShape(REFUGEE_CAMP, 0, 1));
    map.ObjectTypes.push_back(triggerShape(SIGN, 0, 2));
    for (int i = 0; i < 2; ++i) {
        map.Sprites.push_back(ResourceManager::GetSprite(map.ObjectTypes[i].ImageName.c_str()));
        map.Objects.push_back(CObject(8 + i, 6, 0, i, 0));
        check(map.PlaceObject(i, true) == 0, "place the camp and its neighboring sign");
    }
    NewmapCell& camp = *map.cell(8, 6, 0);
    const int seed = lastSeed();
    SRand(2);
    gpGame->RandomizeEvents();
    SRand(seed);
    const int unit = camp.objectIndex;
    const u32 stock = camp.extraInfo;
    check(camp.ObjectCellList.size() == 2 && unit > 0 && unit < kNumCreatureTypes &&
          int(stock) == akCreatureTypeTraits[unit].growthRate,
          "the camp offers a week's growth of a creature other than its template subtype");

    static advManager view;
    static soundManager silent;
    advManager* const oldView = gpAdvManager;
    soundManager* const oldSound = gpSoundManager;
    view.map = &map;
    gpAdvManager = &view;
    gpSoundManager = &silent;
    view.EraseObj(map.cell(9, 6, 0), type_point(9, 6, 0), true);
    gpSoundManager = oldSound;
    gpAdvManager = oldView;
    check(camp.ObjectCellList.size() == 1 && camp.is_trigger && camp.type == REFUGEE_CAMP &&
          camp.objectIndex == unit && camp.extraInfo == stock,
          "removing the neighboring sign preserves the camp's creature and quantity");
    map.CalculateCellExtra(camp, true);
    check(camp.objectIndex == 0, "a full placement still reads the refugee camp template");
    gpGame->clear_event_records();
    loadEmptySurface();
}

// HC3 starts hero 134 one square below a friendly town. The level
// awarded by the map adds ten squares to the town's radius-five disk.
//
//    x = 0123456789
//    y7  ....T.....    T = town
//    y8  ....H.....    H = hero
//   y10  .........+    + = first new square
//   y11  +.......+
//   y12  .+.....+
//   y13  ..+++++
static void checkStartingSight()
{
    game& g = *gpGame;
    const int setup = gbInNewGameSetup, cap = g.sMapHeader.m_maxHeroLevel;
    gbInNewGameSetup = 1;
    g.sMapHeader.m_maxHeroLevel = MAP_NO_HERO_LEVEL_LIMIT;
    g.SetVisibility(4, 7, 0, 6, TOWN_VISIBILITY_RADIUS, false);
    const i32 history = g.recordedEventCount();
    const int known = std::count(mapExtra, mapExtra + MAP_WIDTH * MAP_HEIGHT, 0x40);
    hero leader;
    leader.initialize(THeroID(134));
    leader.heroArmy.Initialize();
    leader.heroArmy.Add(eCreatureOgre, 10, 0);
    leader.experience = 0;
    leader.iLevelSeed = 71;
    HeroExtra data;
    data.initialize(leader.id);
    data.Owner = 6;
    data.location = type_point(4, 8, 0);
    data.m_customExperience = true;
    data.Experience = hero::GetExperience(8);
    // Keep Scouting out of the random level offers for this geometry.
    data.bCustomSecondarySkills = true;
    data.NumSecondarySkills = kNumSecSkillsPerHero;
    for (int i = 0; i < data.NumSecondarySkills; ++i) {
        data.secondarySkill[i] = 4 + i;
        data.secondarySkillLevel[i] = eMasteryExpert;
    }
    leader.initialize(&data);
    g.SetVisibility(4, 8, 0, 6, leader.GetVisibility(), true);
    check(leader.Level == 8 && g.recordedEventCount() == history + 1 &&
          std::count(mapExtra, mapExtra + MAP_WIDTH * MAP_HEIGHT, 0x40) == known + 10 &&
          *GetMapExtraPtr(9, 10, 0) == 0x40 && *GetMapExtraPtr(4, 13, 0) == 0x40 &&
          !*GetMapExtraPtr(4, 14, 0),
          "a map's level award records sight before ProcessOnMapHeroes repeats the reveal");
    g.clear_event_records();
    g.sMapHeader.m_maxHeroLevel = cap;
    gbInNewGameSetup = setup;
}

// A visiting hero belongs to player 5. Only that player and ally 4
// should see the eastern edge of each new radius, even on Red's turn.
//
//    hero  ...  5  6  7  8  9 10 11
//                |        |  |  |
//              base  expert  S  G    S = Speculum, G = Spyglass
static void checkHeroSight()
{
    game& g = *gpGame;
    const playerData owner = g.player[5];
    const int seed = lastSeed(), turn = giCurPlayer;
    const int allocation = g.heroAllocInfo[eHeroGier];
    const bool allowed = g.m_heroPoolMap[eHeroGier][5];
    char teams[kNumPlayers];
    memcpy(teams, g.sMapHeader.teamInfo, sizeof(teams));
    for (int i = 0; i < kNumPlayers; ++i)
        g.sMapHeader.teamInfo[i] = i;
    g.sMapHeader.teamInfo[4] = 5;
    const unsigned short allies = (1 << 4) | (1 << 5);
    giCurPlayer = 0;

    hero& scout = g.heroPool[eHeroGier];
    hero saved = scout;
    scout.initialize(eHeroGier);
    scout.heroArmy.Initialize();
    scout.heroArmy.Add(eCreaturePikeman, 10, 0);
    scout.iLevelSeed = 1;
    scout.SetSS(eSecSkillScouting, eMasteryNone);
    *GetMapExtraPtr(15, 10, 0) = MAP_EXTRA_MONSTER;
    scout.PlaceInMap(5, type_point(10, 10, 0), true);
    check(*GetMapExtraPtr(15, 10, 0) == (MAP_EXTRA_MONSTER | allies) && !*GetMapExtraPtr(16, 10, 0),
          "placing a hero immediately reveals five tiles to its team and keeps the monster bit");
    check(scout.GiveSS(eSecSkillScouting, eMasteryExpert) == eMasteryExpert &&
          *GetMapExtraPtr(18, 10, 0) == allies && !*GetMapExtraPtr(19, 10, 0),
          "learning Expert Scouting reveals the eighth tile before moving");
    check(scout.equip_artifact(eArtifactSpeculum, eArtifactSlotAny) &&
          *GetMapExtraPtr(19, 10, 0) == allies && !*GetMapExtraPtr(20, 10, 0),
          "equipping the Speculum immediately reveals the ninth tile");
    check(scout.equip_artifact(eArtifactSpyglass, eArtifactSlotAny) &&
          *GetMapExtraPtr(20, 10, 0) == allies && !*GetMapExtraPtr(21, 10, 0),
          "the Spyglass adds a tenth tile to the Speculum's sight");

    g.ResetVisibility(10, 10, 0, NO_PLAYER, 0);
    const i32 history = g.recordedEventCount();
    check(!scout.GiveSS(eSecSkillScouting, 1) && !*GetMapExtraPtr(10, 10, 0),
          "an unchanged Scouting rank leaves darkness in place");
    const char* names[kNumPrimarySkills];
    memcpy(names, gStatNames, sizeof(names));
    for (int rank = 0; rank < kNumPrimarySkills; ++rank)
        if (!gStatNames[rank])
            gStatNames[rank] = "Skill";
    scout.experience = hero::GetExperience(2);
    scout.CheckLevel();
    check(scout.Level == 2 && *GetMapExtraPtr(10, 10, 0) == allies && g.recordedEventCount() == history + 1,
          "gaining a level clears the darkness and records the changed sight once");

    g.clear_event_records();
    scout.restore_cell();
    loadEmptySurface();
    g.player[5] = owner;
    scout.assignMapPosition(5, type_point(10, 10, 0), true);
    check(!*GetMapExtraPtr(10, 10, 0) && !g.recordedEventCount(),
          "a Tyrant assignment waits for the shared sight pass after the town captures");
    scout.restore_cell();
    checkStartingSight();
    memcpy(gStatNames, names, sizeof(names));
    scout = saved;
    g.heroAllocInfo[eHeroGier] = allocation;
    g.m_heroPoolMap[eHeroGier][5] = allowed;
    g.player[5] = owner;
    memcpy(g.sMapHeader.teamInfo, teams, sizeof(teams));
    giCurPlayer = turn;
    SRand(seed);
    loadEmptySurface();
}

static void checkStartingDwellings()
{
    const int seed = lastSeed(), setup = gbInNewGameSetup;
    const playerData owner = gpGame->player[5];
    std::vector<town> previous;
    previous.swap(gpGame->townPool);
    gpGame->townPool.resize(3);
    TownExtra data;
    data.townType = eTownCastle;
    data.playerOwner = 5;
    data.bCustomArmies = false;
    data.BuildingBuiltMask = bitNumber[3]; // The custom list has only the Fort (editor slot 3).
    data.BuildingDisabledMask = 0;
    data.SpellDisabledMask.set(); // Isolate the dwelling roll from the guild draws.
    gbInNewGameSetup = 1;
    SRand(1);
    for (int i = 0; i < 3; ++i) {
        town& city = gpGame->townPool[i];
        city.id = i;
        city.mapX = 6 + 8 * i;
        city.mapY = 10;
        city.mapZ = 0;
        data.bCustomBuildings = i == 2;
        data.HasFort = i != 1;
        city.initialize(&data);
    }
    gbInNewGameSetup = setup;
    const town& fort = gpGame->townPool[0];
    const town& village = gpGame->townPool[1];
    const town& custom = gpGame->townPool[2];
    check(fort.HasBuilding(CASTLE_FORT_ID, false) && fort.HasBuilding(DWELLING_0_ID, false) &&
          fort.HasBuilding(DWELLING_1_ID, false) && !fort.HasBuilding(DWELLING_2_ID, false) &&
          fort.population[0] == akCreatureTypeTraits[eCreaturePikeman].growthRate &&
          fort.population[1] == akCreatureTypeTraits[eCreatureLightCrossbowman].growthRate,
          "a player's Castle with a fort starts with Pikemen and Archers for hire");
    check(Random(1, 100) == 88, "starting dwellings skip the old thirty percent roll");
    check(village.HasBuilding(TAVERN_ID, false) && !village.HasBuilding(DWELLING_0_ID, false) &&
          !village.HasBuilding(DWELLING_1_ID, false) && custom.HasBuilding(CASTLE_FORT_ID, false) &&
          !custom.HasBuilding(DWELLING_0_ID, false) && !custom.HasBuilding(DWELLING_1_ID, false),
          "an unfortified town and a custom building list receive no extra dwellings");
    SRand(seed);
    gpGame->townPool.swap(previous);
    gpGame->player[5] = owner;
    gpGame->clear_event_records();
    loadEmptySurface();
}

static void checkMessengerDwelling()
{
    game& g = *gpGame;
    const int month = g.month, week = g.week, day = g.day;
    const type_point point(5, 6, 0);
    NewmapCell& cell = *g.worldMap.cell(point);
    cell.type = CREATURE_GENERATOR_1;
    cell.objectIndex = 93;
    g.generatorPool.push_back(generator());
    generator& home = g.generatorPool.back();
    home.mapX = point.x;
    home.mapY = point.y;
    home.mapZ = point.z;
    home.genClass = CREATURE_GENERATOR_1;
    home.genType = 93;
    home.Initialize(NO_PLAYER);
    check(home.type[0] == eCreatureFireMessenger, "the Messenger dwelling starts with Fire Messengers");

    const TCreatureType visitors[] = {
        eCreatureEarthMessenger, eCreatureAirMessenger, eCreatureWaterMessenger, eCreatureFireMessenger
    };
    g.month = g.week = 1;
    home.population[0] = 2;
    bool good = true;
    for (g.day = 1; g.day <= 4; ++g.day) {
        home.guards.Initialize();
        Era::changeMessengers(cell, point);
        good = good && home.type[0] == visitors[g.day - 1] && home.guards.armies[0] == home.type[0] &&
               home.guards.numTroops[0] == 10 && home.population[0] == 2 && home.get_owner() == NO_PLAYER;
    }
    check(good, "An unclaimed Messenger dwelling changes its ten guards with the day");
    home.set_owner(5);
    home.guards.Initialize();
    g.month = 1171;
    g.week = g.day = 2;
    Era::changeMessengers(cell, point);
    check(home.type[0] == eCreatureEarthMessenger && !home.guards.HasCreatures(),
          "A captured dwelling still rotates recruits on day 32769 without posting new guards");
    home.guards.Add(eCreaturePikeman, 3);
    Era::changeMessengers(cell, point);
    check(home.guards.armies[0] == eCreaturePikeman && home.guards.numTroops[0] == 3,
          "A visit preserves the captured dwelling's existing garrison");
    home.guards.Initialize();
    cell.objectIndex = 92;
    Era::changeMessengers(cell, point);
    check(!home.guards.HasCreatures(), "a different dwelling on the same square has no Messenger guards");
    g.month = month;
    g.week = week;
    g.day = day;
    g.generatorPool.pop_back();
}

static NewmapCell& testSetupCell(int i)
{
    // Reserve the first thirteen rows for a TrainerX placement.
    return *gpGame->worldMap.cell(i % 72, 13 + i / 72, 0);
}

static void checkSetupPools()
{
    NewfullMap& map = gpGame->worldMap;
    gpGame->sMapHeader.Size = 72;
    gpGame->sMapHeader.HasTwoLayers = false;
    check(loadGround(72, false), "load a map with room for all setup slots");
    map.CustomMonsterList.clear();
    const int oldVersion = gpGame->sMapHeader.iVersion;
    gpGame->sMapHeader.iVersion = MAP_FORMAT_WAKE_OF_GODS;
    const int oldLinks = gpGame->m_monsterLinks.size();
    Bytes monsters;
    for (int j = 0; j < 257; ++j) {
        number(monsters, j + 1);
        monsters.push_back(10);
        monsters.push_back(0);
        monsters.push_back(MONSTER_DISPOSITION_COMPLIANT);
        monsters.push_back(1);
        text(monsters, j ? "Later" : "First");
        for (int r = 0; r < NUM_RESOURCES; ++r)
            number(monsters, r == GOLD ? 1000 + j : 0);
        monsters.push_back(eArtifactCentaursAxe);
        monsters.push_back(0);
        monsters.resize(monsters.size() + 2 + kNumMonsterReserved, 0);
    }
    write("maps-monsters.gz", monsters);
    {
        TGzFile file("maps-monsters.gz", "rb");
        CObject monster(2, 1, 0, 0, 0);
        bool read = true;
        for (int slot = 0; slot < 256; ++slot) {
            read = read && map.readMonsterData(&file, &monster) == 0 &&
                   monster.monster_info.custom && monster.monster_info.index == slot;
            NewmapCell& cell = testSetupCell(slot);
            cell.type = MONSTER;
            cell.is_trigger = true;
            cell.extraInfo = monster.extraInfo;
            if (slot == 254 || slot == 255)
                check(read && map.CustomMonsterList.size() == slot + 1 &&
                      map.CustomMonsterList[slot].ResQty[GOLD] == 1000 + slot,
                      slot == 254 ? "the 255th band has its own reward" : "the 256th band uses the last index");
        }
        Headless::expectedReport = "The map has more than 256 custom monster records. A monster can only address records 0 through 255.";
        check(map.readMonsterData(&file, &monster) < 0 && Headless::expectedReport.empty() &&
              !monster.monster_info.custom && map.CustomMonsterList.size() == 256,
              "an unrepresentable 257th band fails map loading with an explanation");
        Headless::expectedReport = "";
    }
    DeleteFileA("maps-monsters.gz");
    gpGame->m_monsterLinks.resize(oldLinks);
    gpGame->sMapHeader.iVersion = oldVersion;
    ExtraInfoUnion data;
    data.extraInfo = 17;
    check(!Era::canPlaceBand() && !Era::setUpBand(data, "Extra", eArtifactNone) &&
          data.extraInfo == 17 && map.CustomMonsterList.size() == 256,
          "a full live band list stops a purchase or placement before replacing existing rewards");
    testSetupCell(88).is_trigger = false;
    testSetupCell(88).type = NOTHING;
    check(Era::setUpBand(data, "Replacement", eArtifactNone) && data.monster_info.index == 88 &&
          map.CustomMonsterList.size() == 256 && map.CustomMonsterList[88].ResQty[GOLD] == 0,
          "a free band slot is reused without inheriting treasure");

    std::vector<TreasureData>& piles = map.CustomTreasureList;
    piles.clear();
    piles.resize(4095);
    piles[0].Message = "Guarded";
    piles[0].HasCustomGuardians = true;
    piles[0].Guardians.Initialize();
    piles[0].Guardians.Add(eCreaturePikeman, 7, 0);
    data.extraInfo = 0;
    data.custom_spell_scroll_info.spell = eSpellFlight;
    check(Era::setUpPlaced(SPELL_SCROLL, data) && data.get_custom_index() == 4095 &&
          data.custom_spell_scroll_info.spell == eSpellFlight && piles.size() == 4096,
          "the last pickup setup can hold a scroll and keeps its spell");
    for (int i = 0; i < 4096; ++i) {
        NewmapCell& c = testSetupCell(i);
        c.type = i % 3 == 0 ? SPELL_SCROLL : i % 3 == 1 ? ARTIFACT : RESOURCE;
        c.is_trigger = true;
        c.extraInfo = data.extraInfo;
        c.custom_resource_info.index = i;
    }
    data.extraInfo = 10;
    check(!Era::setUpPlaced(RESOURCE, data) && !Era::setUpPlaced(ARTIFACT, data) &&
          data.extraInfo == 10 && piles.size() == 4096 && piles[0].Message == "Guarded",
          "all three kinds of pickup reserve their shares of the same list");
    testSetupCell(222).is_trigger = false;
    testSetupCell(222).type = NOTHING;
    piles[222] = piles[0];
    check(Era::setUpPlaced(RESOURCE, data) && data.get_custom_index() == 222 &&
          data.custom_resource_info.qty == 10 && piles[222].Message.empty() && !piles[222].HasCustomGuardians,
          "a reused resource setup keeps its quantity and discards obsolete guards and text");
    {
        TGzFile file("maps-setups.gz", "wb6");
        check(map.saveMonsterList(&file) == 0 && map.saveTreasureList(&file) == 0,
              "write both full setup lists in the existing save layout");
    }
    piles.clear();
    map.CustomMonsterList.clear();
    {
        TGzFile file("maps-setups.gz", "rb");
        check(map.loadMonsterList(&file) == 0 && map.loadTreasureList(&file) == 0 &&
              map.CustomMonsterList.size() == 256 && map.CustomMonsterList[0].Message == "First" &&
              map.CustomMonsterList[0].ResQty[GOLD] == 1000 && map.CustomMonsterList[88].Message == "Replacement" &&
              map.CustomMonsterList[255].ResQty[GOLD] == 1255 && piles.size() == 4096 &&
              piles[0].Message == "Guarded" && piles[0].HasCustomGuardians &&
              piles[0].Guardians.numTroops[0] == 7 && piles[222].Message.empty(),
              "reloading preserves the first rewards, the final band and the reused slots independently");
    }
    DeleteFileA("maps-setups.gz");
    piles.clear();
    map.CustomMonsterList.clear();
}

static void checkPlacedBank()
{
    loadEmptySurface();
    NewfullMap& map = gpGame->worldMap;
    map.ObjectTypes.push_back(triggerShape(CREATURE_BANK, 0, 2));
    map.Sprites.push_back(ResourceManager::GetSprite(map.ObjectTypes[0].ImageName.c_str()));
    ExtraInfoUnion data;
    data.extraInfo = 0;
    const unsigned prior = gpGame->creature_banks.size();
    gpGame->creature_banks.resize(4095);
    check(Era::setUpPlaced(CREATURE_BANK, data), "the final bank entrance still fits");
    gpGame->creature_banks.resize(prior);
    map.Objects.push_back(CObject(8, 6, 0, 0, data.extraInfo));
    const bool placed = map.PlaceObject(0, true) == 0;
    const NewmapCell& gate = *map.cell(8, 6, 0);
    const NewmapCell& side = *map.cell(7, 6, 0);
    check(placed && gate.is_trigger && gate.extraInfo == 0xfdffe01fUL &&
          gate.creature_bank_info.index == 4095 && !gate.creature_bank_info.visited_bits &&
          !gate.creature_bank_info.empty && !side.is_trigger && side.type == CREATURE_BANK &&
          side.extraInfo == 0xffffffffUL,
          "UN:I assigns a fresh bank number at the entrance and leaves the other bits set");
    gpGame->sMapHeader.Size = 72;
    check(loadGround(72, false), "load a map with room for all bank entrances");

    // TrainerX's Place Object uses UN:I. The four objects with a bank
    // of their own all have subtype zero, but draw from different rows.
    static const TAdventureObjectType types[] = { DERELICT_SHIP, DRAGON_CITY, SEPULCHER, SHIPWRECK, CREATURE_BANK };
    static const int rows[] = { 8, 10, 9, 7, 0 };
    static advManager view;
    advManager* const oldView = gpAdvManager;
    unsigned short* const oldExtra = mapExtra;
    std::vector<unsigned short> bits(MAP_WIDTH * MAP_HEIGHT);
    mapExtra = &bits[0];
    view.map = &map;
    gpAdvManager = &view;
    const int first = gpGame->creature_banks.size();
    for (int i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i) {
        const TAdventureObjectType type = types[i];
        CObjectType shape = triggerShape(type, 0, 2);
        shape.m_mapTypeId = map.ObjectTypes.size();
        map.ObjectTypes.push_back(shape);
        map.Sprites.push_back(ResourceManager::GetSprite(shape.ImageName.c_str()));
        map.m_objectTypeTemplates[type].push_back(shape);
        type_creature_bank_traits& traits = Era::bankTraits(rows[i]);
        const type_creature_bank_traits saved = traits;
        traits.m_name = "Bank";
        type_creature_bank_level& level = traits.m_levels[0];
        level.m_guards.Initialize();
        memset(level.m_resources, 0, sizeof(level.m_resources));
        level.m_rewardCreature = eCreatureNone;
        level.m_rewardCreatures = level.m_upgradeChance = 0;
        level.m_treasureArtifacts = level.m_minorArtifacts = 0;
        level.m_majorArtifacts = level.m_relicArtifacts = 0;
        level.m_guards.Add(eCreaturePikeman, 40, 0);
        level.m_chance = 100;
        level.m_resources[GOLD] = 1000 + rows[i];
        Era::EditDialogResult order = {0};
        order.command = Era::EditMap;
        order.index = 4;
        order.object = type;
        const type_point p(6 + i * 4, 8, 0);
        SRand(2306 + i);
        const int frame = Random(0, 255);
        SRand(2306 + i);
        const bool ok = Era::trainerAction(NULL, NULL, &p, order, false);
        const NewmapCell& door = *map.cell(p);
        check(ok && gpGame->creature_banks.size() == first + i + 1 && door.type == type &&
              door.objectIndex == 0 && door.creature_bank_info.index == first + i &&
              !door.creature_bank_info.empty && !door.creature_bank_info.visited_bits &&
              gpGame->creature_banks[first + i].resources[GOLD] == 1000 + rows[i],
              "placing a bank creates a separate reward from the right row without changing the map subtype");
        check(ok && !map.Objects.empty() && map.Objects.back().frameOffset == frame &&
              map.cell(p.x - 1, p.y, p.z)->extraInfo == 0xffffffffUL,
              "the bank picture is drawn before the guards and the side tile has no index");
        if (type == CREATURE_BANK) {
            gpGame->creature_banks.resize(4096);
            gpGame->creature_banks[0].resources[GOLD] = 123;
            for (int j = 0; j < 4096; ++j) {
                NewmapCell& c = testSetupCell(j);
                c.type = CREATURE_BANK;
                c.is_trigger = true;
                c.extraInfo = 0;
                c.creature_bank_info.index = j;
            }
            const type_point more(26, 8, 0);
            const unsigned total = map.Objects.size();
            check(!Era::trainerAction(NULL, NULL, &more, order, false) &&
                  gpGame->creature_banks.size() == 4096 && map.Objects.size() == total &&
                  map.cell(more)->type == NOTHING && map.cell(25, 8, 0)->type == NOTHING &&
                  gpGame->creature_banks[0].resources[GOLD] == 123,
                  "a full bank list leaves the new site and the first bank untouched");
            testSetupCell(4095).is_trigger = false;
            testSetupCell(4095).type = NOTHING;
            const bool reused = Era::trainerAction(NULL, NULL, &more, order, false);
            const NewmapCell& later = *map.cell(more);
            check(reused && gpGame->creature_banks.size() == 4096 && later.type == CREATURE_BANK &&
                  later.creature_bank_info.index == 4095 && later.get_creature_bank().resources[GOLD] == 1000 &&
                  gpGame->creature_banks[0].resources[GOLD] == 123,
                  "a vacated bank slot receives fresh guards and prizes, ignoring the side tile's spare bits");
        }
        traits = saved;
        map.m_objectTypeTemplates[type].pop_back();
    }
    gpGame->creature_banks.resize(first);
    gpAdvManager = oldView;
    mapExtra = oldExtra;
    loadEmptySurface();
}

// The Living Skull takes an axe and leaves the six bars paid for it.
// Only the native pile should enter the map's list of saved types.
static void checkPlacedMithril()
{
    loadEmptySurface();
    NewfullMap& map = gpGame->worldMap;
    map.ObjectTypes.push_back(triggerShape(ARTIFACT, eArtifactCentaursAxe, 1));
    map.Sprites.push_back(ResourceManager::GetSprite(map.ObjectTypes[0].ImageName.c_str()));
    map.Objects.push_back(CObject(8, 6, 0, 0, 0));
    check(map.PlaceObject(0, true) == 0, "place an axe for the Living Skull");
    std::vector<CObjectType>& choices = map.m_objectTypeTemplates[RESOURCE];
    const int count = choices.size();
    choices.push_back(triggerShape(RESOURCE, CRYSTAL, 1));
    choices.back().m_mapTypeId = -1;
    choices.push_back(triggerShape(RESOURCE, 7, 1));
    choices.back().m_mapTypeId = -1;
    NewmapCell* cell = map.cell(8, 6, 0);
    {
        hero& buyer = *gpGame->GetHero(eHeroRion);
        const hero saved = buyer;
        const bool dead = gpGame->playerDead[0];
        gpGame->playerDead[0] = false;
        buyer.initialize(eHeroRion);
        buyer.playerOwner = 0;
        buyer.setPlace(eArtifactSlotRightHand, type_artifact(eArtifactCentaursAxe));
        for (int i = 0; i < HERO_BACKPACK_CAPACITY; ++i)
            buyer.add_to_backpack(type_artifact(eArtifactCentaursAxe), -1);
        const int before = Era::read(Era::Mithril, 0);
        Era::store(Era::Mithril, 0, 6);
        Era::Visit search = {0};
        search.site = 50;
        search.hero = buyer.id;
        search.player = buyer.playerOwner;
        Era::VisitResult delivery = {0};
        Era::visitStep(&buyer, search, delivery);
        delivery.search = Era::LookupArtifact;
        delivery.target = eArtifactCentaursAxe;
        Era::locate(search,delivery);
        check(Era::matchesTarget(search) && search.match == eArtifactCentaursAxe &&
              search.targetX == 8 && search.targetY == 6 && search.wallet.resources[7] == 6,
              "the Skull identifies the actual axe instance and the buyer's six bars");
        delivery.bring = 6;
        delivery.payment.change[7] = -6;
        check(!Era::applyVisit(&buyer, search, delivery) &&
              buyer.get_number_in_backpack(true) == HERO_BACKPACK_CAPACITY &&
              Era::read(Era::Mithril, 0) == 6 && cell->type == ARTIFACT && map.Objects.size() == 1,
              "The Living Skull leaves a full buyer's payment and the map prize intact");
        buyer.clearBackpackSlot(0);
        ++search.targetInstance;
        check(!Era::applyVisit(&buyer,search,delivery) && buyer.get_backpack(0).type == eArtifactNone &&
              Era::read(Era::Mithril,0) == 6 && cell->type == ARTIFACT && map.Objects.size() == 1,
              "an offer for another axe instance cannot collect this one");
        --search.targetInstance;
        choices.back().TriggerMask.reset();
        check(!Era::applyVisit(&buyer, search, delivery) && buyer.get_backpack(0).type == eArtifactNone &&
              Era::read(Era::Mithril, 0) == 6 && cell->type == ARTIFACT && map.Objects.size() == 1,
              "No Mithril entrance means no delivery, debit or erased prize");
        choices.back().TriggerMask.set(CObjectType::_getBitPos(0, 0));
        const int cached = Era::read(Era::MithrilCache, 1);
        Era::store(Era::Mithril,0,7);
        check(!Era::applyVisit(&buyer,search,delivery) && buyer.get_backpack(0).type == eArtifactNone &&
              Era::read(Era::Mithril,0) == 7 && Era::read(Era::MithrilCache,1) == cached &&
              cell->type == ARTIFACT && map.Objects.size() == 1,
              "a changed balance invalidates the Skull's quote before displacing the axe");
        Era::store(Era::Mithril,0,6);
        check(Era::applyVisit(&buyer, search, delivery) && buyer.get_backpack(0).type == eArtifactCentaursAxe &&
              !Era::read(Era::Mithril, 0) && Era::read(Era::MithrilCache, 1) == 6,
              "The same offer now delivers the axe and transfers the six bars to its old square");
        Era::store(Era::MithrilCache, 1, cached);
        Era::store(Era::Mithril, 0, before);
        buyer = saved;
        gpGame->playerDead[0] = dead;
    }
    check(map.Objects.size() == 2 && map.Objects[1].TypeID == 1 &&
          map.ObjectTypes.size() == 2 && map.ObjectTypes[1].Type == RESOURCE &&
          map.ObjectTypes[1].Extra == 7 && choices[count].m_mapTypeId == -1 &&
          cell->objectIndex == 7 && cell->custom_resource_info.qty == 6,
          "paying for the axe adds one 79/7 type and no spare crystal type");
    choices.resize(count);
    gpGame->clear_event_records();
    loadEmptySurface();
}

// A hand-placed 79/7 keeps its original quantity and custom information.
static void checkMithrilPile(bool enabled)
{
    loadEmptySurface();
    game& g = *gpGame;
    NewfullMap& map = g.worldMap;
    map.ObjectTypes.push_back(triggerShape(RESOURCE, 7, 1));
    map.Sprites.push_back(ResourceManager::GetSprite(map.ObjectTypes[0].ImageName.c_str()));
    map.Objects.resize(1);
    Bytes bytes;
    putMapObject(bytes, 4, 0);
    bytes.push_back(1);
    text(bytes, "Guarded bars");
    bytes.push_back(1);
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        const short guard[2] = { short(i ? eCreatureNone : eCreaturePikeman), short(i ? 0 : 7) };
        add(bytes, guard, sizeof(guard));
    }
    bytes.resize(bytes.size() + kNumTreasureReserved, 0);
    number(bytes, 12);
    bytes.resize(bytes.size() + kNumGameResourceReserved, 0);
    write("maps-pile.gz", bytes);
    const int version = g.sMapHeader.iVersion;
    g.sMapHeader.iVersion = MAP_FORMAT_WAKE_OF_GODS;
    bool read;
    {
        TGzFile file("maps-pile.gz", "rb");
        read = map.readObject(&file, map.Objects[0], MAP_FORMAT_WAKE_OF_GODS) >= 0 &&
            map.PlaceObject(0, true) == 0;
    }
    g.sMapHeader.iVersion = version;
    DeleteFileA("maps-pile.gz");
    NewmapCell* cell = map.cell(4, 4, 0);
    int interval[2] = {0};
    Era::seedMithril(cell, type_point(4, 4, 0), interval);
    check(read && Era::isMithrilPile(cell) && !Era::plainPickup(*cell) &&
          map.CustomTreasureList.size() == 1 && map.CustomTreasureList[0].Message == "Guarded bars" &&
          map.CustomTreasureList[0].Guardians.numTroops[0] == 7,
          "a hand-placed pile of twelve bars keeps its message and guardians");
    hero* who = g.GetHero(eHeroRion);
    const hero oldHero = *who;
    who->initialize(eHeroRion);
    who->playerOwner = 0;
    static advManager view;
    advManager* const saved = gpAdvManager;
    view.map = &map;
    gpAdvManager = &view;
    double* weights = g.player[0].ai.resource_value;
    double oldWeights[NUM_RESOURCES];
    for (int kind = 0; kind < NUM_RESOURCES; ++kind) {
        oldWeights[kind] = weights[kind];
        weights[kind] = kind == GOLD ? 1 : kind == SULFUR ? 7 : 2;
    }
    who->heroArmy.Initialize();
    who->heroArmy.Add(eCreatureArchangel, 10, 0);
    const i32 battle = AI_value_of_combat(who, NULL, map.CustomTreasureList[0].Guardians, NULL, cell);
    check(AI_value_of_event(who, type_point(4, 4, 0)) == battle + 12 * (enabled ? 500 : 4),
          "the computer values bars or replacement resources after the usual guardian cost");
    memcpy(weights, oldWeights, sizeof(oldWeights));
    gpAdvManager = saved;
    if (enabled) {
        // Script 42's old quantity-only test erased these records.
        // A ready replacement must neither draw nor consume the interval.
        const type_point at(4, 4, 0);
        const NewmapCell savedPile = *cell;
        TreasureData& treasure = map.CustomTreasureList[0];
        Era::RandomStream after(42);
        SRand(42);
        int wait[2] = {1, 9};
        cell->objectIndex = WOOD;
        cell->custom_resource_info.qty = 9;
        Era::seedMithril(cell, at, wait);
        bool protectedAll = !wait[0] && wait[1] == 9;
        for (int kind = 0; kind < 5; ++kind) {
            treasure.HasCustomGuardians = kind == 0 || kind == 2;
            treasure.Message = kind == 0 || kind == 1 ? "Guarded bars" : "";
            cell->custom_resource_info.index = kind == 3 ? 1 : 0;
            cell->objectIndex = kind == 4 ? 7 : WOOD;
            const unsigned word = cell->extraInfo;
            Era::seedMithril(cell, at, wait);
            protectedAll = protectedAll && !wait[0] && wait[1] == 9 && cell->extraInfo == word &&
                           !Era::read(Era::MithrilCache, cell->object_type_index);
        }
        check(protectedAll && Random(0, 35) == after.between(0, 35),
              "messages, guards, missing records and authored bars survive a ready replacement");
        treasure.HasCustomGuardians = true;
        treasure.Message = "Guarded bars";
        *cell = savedPile;
        const int before = Era::read(Era::Mithril, 0);
        check(Era::prepareResourcePile(cell) && Era::cachedMithril(cell) == 12 &&
              !Era::plainPickup(*cell) && Era::read(Era::Mithril, 0) == before,
              "preparing a visit leaves the reward behind the guards");
        check(Era::takeMithril(who, cell) == 12 && !Era::takeMithril(who, cell) &&
              Era::read(Era::Mithril, 0) == before + 12,
              "taking the guarded pile credits its original amount once");
        std::vector<CObjectType>& choices = map.m_objectTypeTemplates[RESOURCE];
        const int count = choices.size();
        choices.push_back(triggerShape(RESOURCE, 7, 1));
        choices.back().m_mapTypeId = -1;
        cell->objectIndex = WOOD;
        cell->extraInfo = 8;
        const int next = after.between(0, 35);
        Era::seedMithril(cell, at, wait);
        check(wait[0] == next && wait[1] == 9 && Era::isMithrilPile(cell) &&
              Era::cachedMithril(cell) == 5 && Era::takeMithril(who, cell) == 5 &&
              !Era::takeMithril(who, cell) && Era::read(Era::Mithril, 0) == before + 17,
              "the next plain wood pile converts and pays once without affecting campfires");
        choices.resize(count);
        gpGame->clear_event_records();
        Era::store(Era::Mithril, 0, before);
    } else {
        bool ok = true;
        for (int seed = 1; seed <= 32; ++seed) {
            SRand(seed);
            const int resource = Random(MERCURY, GEMS);
            SRand(seed);
            cell->objectIndex = 7;
            // A hand-placed pile has no cache. A delivery from the Skull does.
            if (seed % 2)
                Era::store(Era::MithrilCache, cell->object_type_index, 12);
            ok = ok && Era::prepareResourcePile(cell) &&
                cell->objectIndex == (resource == ORE ? SULFUR : resource) && cell->custom_resource_info.qty == 12 &&
                !Era::read(Era::MithrilCache, cell->object_type_index);
        }
        check(ok, "without Mithril both placed and delivered bars become a rare resource, exchanging ore for sulfur");
    }
    *who = oldHero;
    loadEmptySurface();
}

// A WoG item can stand on the map or be requested by a Seer. The random
// artifact masks in the map header and the save still end at 143.
static void checkMapArtifacts()
{
    loadEmptySurface();
    game& g = *gpGame;
    NewfullMap& map = g.worldMap;
    bool reserved[kNumArtifacts], allocated[kNumArtifacts];
    memcpy(reserved, g.reservedArtifactInfo, sizeof(reserved));
    memcpy(allocated, g.artifactAllocInfo, sizeof(allocated));
    memset(g.reservedArtifactInfo, 0, sizeof(reserved));

    map.ObjectTypes.push_back(triggerShape(ARTIFACT, eArtifactWarlordsBanner, 1));
    map.ObjectTypes.push_back(triggerShape(RANDOM_ARTIFACT_1, 0, 1));
    map.Sprites.push_back(ResourceManager::GetSprite(map.ObjectTypes[0].ImageName.c_str()));
    map.Sprites.push_back(ResourceManager::GetSprite(map.ObjectTypes[1].ImageName.c_str()));
    map.Objects.resize(2);
    Bytes bytes;
    putMapObject(bytes, 4, 0);
    bytes.push_back(1);
    text(bytes, "The banner");
    bytes.push_back(0);
    bytes.resize(bytes.size() + kNumTreasureReserved, 0);
    putMapObject(bytes, 5, 1);
    bytes.push_back(0);
    write("maps-items.gz", bytes);
    bool good;
    {
        TGzFile file("maps-items.gz", "rb");
        good = map.readObject(&file, map.Objects[0], MAP_FORMAT_WAKE_OF_GODS) >= 0 &&
            map.readObject(&file, map.Objects[1], MAP_FORMAT_WAKE_OF_GODS) >= 0 &&
            map.PlaceObject(0, true) == 0 && map.PlaceObject(1, true) == 0;
    }
    NewmapCell* banner = map.cell(4, 4, 0);
    NewmapCell* randomItem = map.cell(5, 4, 0);
    g.InitRandomArtifacts();
    check(good && banner->GetArtifactIndex() == eArtifactWarlordsBanner &&
          banner->custom_artifact_info.custom && map.CustomTreasureList.size() == 1 &&
          map.CustomTreasureList[0].Message == "The banner" &&
          !g.reservedArtifactInfo[eArtifactWarlordsBanner - kNumArtifacts],
          "a placed Warlord's Banner keeps its message and does not change scenario exclusions");

    int picked = 0;
    while (picked < kNumArtifacts &&
           (akArtifactTraits[picked].m_disabled || !(akArtifactTraits[picked].m_class & ArtifactClassTreasure)))
        ++picked;
    if (good && picked < kNumArtifacts) {
        memset(g.reservedArtifactInfo, 1, sizeof(reserved));
        g.reservedArtifactInfo[picked] = false;
        g.InitRandomArtifacts();
        g.ProcessRandomObjects();
    }
    check(good && picked < kNumArtifacts && randomItem->type == ARTIFACT &&
          randomItem->GetArtifactIndex() == picked && g.artifactAllocInfo[picked] &&
          banner->GetArtifactIndex() == eArtifactWarlordsBanner,
          "a random treasure picks the only allowed item beside the fixed WoG item");

    unsigned char flags[MaxInfoFlags] = { 0 };
    g.ExchangeInfoFlags(flags);
    memset(g.reservedArtifactInfo, 0, sizeof(reserved));
    const short items[] = { eArtifactCentaursAxe, eArtifactWarlordsBanner };
    bytes.clear();
    bytes.push_back(2);
    add(bytes, items, sizeof(items));
    number(bytes, -1);
    text(bytes, "");
    text(bytes, "");
    text(bytes, "");
    write("maps-items.gz", bytes);
    type_artifact_quest task(true);
    {
        TGzFile file("maps-items.gz", "rb");
        task.read_definition(&file);
    }
    g.ExchangeInfoFlags(flags);
    bool intact = true;
    for (int i = 0; i < MaxInfoFlags; ++i)
        intact = intact && !flags[i];
    check(intact && task.m_artifacts.size() == 2 && task.m_artifacts[1] == eArtifactWarlordsBanner &&
          g.reservedArtifactInfo[eArtifactCentaursAxe],
          "a Seer can request both items without changing any player's information flags");

    memcpy(g.reservedArtifactInfo, reserved, sizeof(reserved));
    memcpy(g.artifactAllocInfo, allocated, sizeof(allocated));
    DeleteFileA("maps-items.gz");
    loadEmptySurface();
}

static void putMapEquipment(Bytes& bytes, int version, short count)
{
    const int slots = version >= MAP_FORMAT_SHADOW_OF_DEATH ? kNumArtifactSlots : kNumRoEArtifactSlots;
    for (int i = 0; i < slots; ++i) {
        const short id = i == eArtifactSlotHead ? eArtifactSkullHelmet :
                         i == eArtifactSlotMisc5 ? eArtifactDragonheart : eArtifactNone;
        if (version == MAP_FORMAT_RESTORATION_OF_ERATHIA)
            bytes.push_back(char(id));
        else
            add(bytes, &id, sizeof(id));
    }
    add(bytes, &count, sizeof(count));
    if (count > HERO_BACKPACK_CAPACITY)
        return;
    for (int j = 0; j < count; ++j) {
        const short item = version == MAP_FORMAT_WAKE_OF_GODS ? eArtifactWarlordsBanner : eArtifactCentaursAxe;
        if (version == MAP_FORMAT_RESTORATION_OF_ERATHIA)
            bytes.push_back(char(item));
        else
            add(bytes, &item, sizeof(item));
    }
}

// Read the scenario-wide overrides, then a smaller inventory on the placed
// hero. Neither the old contents nor the following patrol byte are an item.
static void checkHeroEquipment()
{
    loadEmptySurface();
    game& g = *gpGame;
    HeroExtra& setup = g.heroExtraPool[eHeroGier];
    const HeroExtra before = setup;
    const signed char owner = g.heroAllocInfo[eHeroGier];
    const int version = g.sMapHeader.iVersion;
    g.sMapHeader.iVersion = MAP_FORMAT_WAKE_OF_GODS;
    setup.initialize(eHeroGier);

    Bytes data;
    data.push_back(1); // hero 0 has custom settings
    data.push_back(0); // experience
    data.push_back(1); // skills
    number(data, 1);
    data.push_back(eSecSkillWisdom);
    data.push_back(eMasteryAdvanced);
    data.push_back(1);
    putMapEquipment(data, MAP_FORMAT_WAKE_OF_GODS, HERO_BACKPACK_CAPACITY);
    data.push_back(1);
    text(data, "After the backpack");
    data.push_back(MAP_HERO_DEFAULT_SEX);
    data.push_back(0); // spells
    data.push_back(0); // primary skills
    data.resize(data.size() + kNumHeroes - 1, 0);
    data.push_back(0x5a);
    write("maps-hero.gz", data);
    {
        TGzFile file("maps-hero.gz", "rb");
        char last = 0;
        check(g.readMapHeroSetups(&file, MAP_FORMAT_WAKE_OF_GODS) && file.read(&last, 1) == 1 && last == 0x5a &&
              setup.NumSecondarySkills == 1 && setup.secondarySkill[0] == eSecSkillWisdom &&
              setup.artifacts[eArtifactSlotMisc5].type == eArtifactDragonheart &&
              setup.artifacts[eArtifactSlotWarMachine4].type == eArtifactCatapult &&
              setup.numInBackpack == HERO_BACKPACK_CAPACITY &&
              setup.backpack[HERO_BACKPACK_CAPACITY - 1].type == eArtifactWarlordsBanner &&
              setup.m_biography == "After the backpack",
              "WoG scenario overrides keep the fifth slot, 64 items and the following biography");
    }

    g.worldMap.ObjectTypes.push_back(triggerShape(HERO, 0, 1));
    data.clear();
    putMapObject(data, 5, 0);
    number(data, 444); // quest identifier
    data.push_back(0);
    data.push_back(eHeroGier);
    data.push_back(1);
    text(data, "ABCDEFGHIJKLMNO");
    data.resize(data.size() + 5, 0); // experience, portrait, skills, army and formation
    data.push_back(1);
    putMapEquipment(data, MAP_FORMAT_WAKE_OF_GODS, 1);
    data.push_back(6); // patrol
    data.push_back(0);
    data.push_back(MAP_HERO_DEFAULT_SEX);
    data.resize(data.size() + 2 + kNumHeroReserved, 0);
    write("maps-hero.gz", data);
    {
        TGzFile file("maps-hero.gz", "rb");
        CObject placed;
        check(g.worldMap.readObject(&file, placed, MAP_FORMAT_WAKE_OF_GODS) >= 0 &&
              setup.m_mapIdentifier == 444 && !strcmp(setup.Name, "ABCDEFGHIJKL") && setup.PatrolRadius == 6 &&
              setup.numInBackpack == 1 && setup.backpack[0].type == eArtifactWarlordsBanner &&
              setup.backpack[1].type == eArtifactNone && setup.backpack[HERO_BACKPACK_CAPACITY - 1].type == eArtifactNone,
              "a placed WoG hero can replace the scenario inventory with a shorter one");
    }
    const int versions[] = { MAP_FORMAT_RESTORATION_OF_ERATHIA, MAP_FORMAT_ARMAGEDDONS_BLADE,
                             MAP_FORMAT_SHADOW_OF_DEATH };
    bool legacy = true;
    for (int i = 0; i < 3; ++i) {
        data.clear();
        putMapEquipment(data, versions[i], 1);
        data.push_back(0x5a);
        write("maps-hero.gz", data);
        TGzFile file("maps-hero.gz", "rb");
        char last = 0;
        legacy = legacy && setup.readMapArtifacts(&file, versions[i]) && file.read(&last, 1) == 1 && last == 0x5a &&
            setup.artifacts[eArtifactSlotHead].type == eArtifactSkullHelmet &&
            setup.backpack[0].type == eArtifactCentaursAxe;
    }
    check(legacy, "older maps keep their original slot counts and artifact widths");

    data.clear();
    putMapEquipment(data, MAP_FORMAT_WAKE_OF_GODS, HERO_BACKPACK_CAPACITY + 1);
    write("maps-hero.gz", data);
    {
        TGzFile file("maps-hero.gz", "rb");
        check(!setup.readMapArtifacts(&file, MAP_FORMAT_WAKE_OF_GODS) &&
              setup.numInBackpack == 1 && setup.backpack[0].type == eArtifactCentaursAxe,
              "an overfull backpack cannot overwrite a hero's current inventory");
    }
    data.clear();
    number(data, kNumSecSkillsPerHero + 1);
    write("maps-hero.gz", data);
    {
        TGzFile file("maps-hero.gz", "rb");
        check(!setup.readMapSkills(&file), "map skill counts cannot overflow the hero setup");
    }
    DeleteFileA("maps-hero.gz");
    setup = before;
    g.heroAllocInfo[eHeroGier] = owner;
    g.sMapHeader.iVersion = version;
    loadEmptySurface();
}

static void checkPoolCounts()
{
    Bytes bytes;
    bytes.push_back(char(255));
    number(bytes, 0);
    number(bytes, 255);
    number(bytes, 256);
    number(bytes, 65535);
    number(bytes, 65536);
    number(bytes, -1);
    bytes.push_back(1);
    write("maps-pool.gz", bytes);
    const int wide = SAVE_FORMAT_WIDE_POOLS;
    {
        TGzFile file("maps-pool.gz", "rb");
        check(Era::readCount(&file, game::SavedGameVersion) == 255 &&
              Era::readCount(&file, wide) == 0 && Era::readCount(&file, wide) == 255 &&
              Era::readCount(&file, wide) == 256 && Era::readCount(&file, wide) == 65535,
              "save versions 42 and 43 read exactly one byte and four bytes respectively");
        check(Era::readCount(&file, wide) == -1 && Era::readCount(&file, wide) == -1 &&
              Era::readCount(&file, wide) == -1,
              "a count over 65535, negative or truncated is rejected");
    }
    {
        TGzFile file("maps-pool.gz", "wb6");
        check(Era::writeCount(&file, 65535) && !Era::writeCount(&file, 65536) &&
              !Era::writeCount(&file, -1), "only representable counts can be written");
    }
    bytes.clear();
    number(bytes, 65535);
    check(readAll("maps-pool.gz") == bytes, "a refused count writes no bytes");
    DeleteFileA("maps-pool.gz");
}

// One boat on each square, row by row.
static void checkBoats()
{
    loadEmptySurface();
    gpGame->boatPool.clear();
    bool good = true;
    int i;
    for (i = 0; i < 300 && good; ++i) {
        const int x = i % MAP_WIDTH, y = i / MAP_WIDTH;
        good = gpGame->CreateBoat(x, y, 0, NO_PLAYER, true, 0) == i && gpGame->GetBoat(i)->id == i &&
            gpGame->worldMap.cell(x, y, 0)->extraInfo == i;
    }
    check(good && gpGame->GetBoatsBuilt() == 300, "a map can have 300 boats");
    if (good) {
        const int id = 299;
        const type_point origin = gpGame->GetBoat(id)->get_location();
        const type_point target(15, 11, 0);
        type_record_hide_boat embark(gpGame->GetBoat(id), true, eHeroNone);
        // Keep both old allocations alive. Replaying into either copy would
        // change its flags or position, even when the allocator reuses slots.
        std::vector<boat> first(gpGame->boatPool);
        gpGame->boatPool.swap(first);
        embark.replay(false);
        check(embark.currentBoat() == gpGame->GetBoat(id) &&
              gpGame->GetBoat(id)->occupied && !first[id].occupied &&
              !gpGame->GetBoat(id)->is_on_map(), "embark finds the same boat after more ships are built");
        type_record_show_boat land(gpGame->GetBoat(id), target);
        std::vector<boat> second(gpGame->boatPool);
        gpGame->boatPool.swap(second);
        land.replay(false);
        check(!gpGame->GetBoat(id)->occupied && second[id].occupied &&
              gpGame->get_cell(target)->type == BOAT && gpGame->get_cell(target)->extraInfo == id,
              "landing puts the boat at the destination after the boat list moves again");
        land.undo();
        embark.undo();
        check(!gpGame->GetBoat(id)->occupied && gpGame->get_cell(origin)->type == BOAT &&
              gpGame->get_cell(origin)->extraInfo == id && gpGame->get_cell(target)->type != BOAT,
              "undo restores the original boat and square");

        Bytes record;
        record.push_back(0);
        number(record, 300);
        record.resize(record.size() + 6, 0);
        write("maps-boat.gz", record);
        {
            TGzFile file("maps-boat.gz", "rb");
            check(!embark.load(&file, SAVE_FORMAT_WIDE_POOLS),
                  "a saved replay cannot refer past the end of the boat list");
        }
        record.clear();
        record.push_back(0);
        number(record, id);
        record.resize(record.size() + 5, 0);
        write("maps-boat.gz", record);
        {
            TGzFile file("maps-boat.gz", "rb");
            check(!embark.load(&file, SAVE_FORMAT_WIDE_POOLS),
                  "a saved replay needs both hero IDs");
        }
        DeleteFileA("maps-boat.gz");
        check(gpGame->get_new_boat_id() == 300 && gpGame->GetBoat(300)->id == 300 &&
              !gpGame->GetBoat(300)->allocated && !gpGame->GetBoat(300)->is_on_map(),
              "checking for a free boat leaves a valid unused slot");
        if (gpGame->boatPool.size() == 301) {
            type_record_show_boat build(gpGame->GetBoat(300), target);
            type_record_show_boat move(gpGame->GetBoat(id), target);
            check(build.m_previousOccupied && !build.m_occupied &&
                  build.m_previousOccupyingHero == eHeroNone && !move.m_previousOccupied,
                  "rewind hides a boat before construction and keeps a floating boat available");
        }
    }
    loadEmptySurface();
    gpGame->boatPool.clear();
}

// 0x10002EF0: 48 entries, and the number 49 begins again with the first.
static void checkObelisks()
{
    loadEmptySurface();
    const bool layers = gpGame->sMapHeader.HasTwoLayers;
    gpGame->sMapHeader.HasTwoLayers = false;
    gpGame->numObelisks = 0;
    int i;
    for (i = 0; i < 100; ++i) {
        NewmapCell* cell = gpGame->worldMap.cell(i % MAP_WIDTH, i / MAP_WIDTH, 0);
        cell->type = OBELISK;
        cell->is_trigger = 1;
        cell->extraInfo = 1000;
    }
    gpGame->RandomizeEvents();
    bool good = gpGame->numObelisks == 48;
    for (i = 0; i < 100; ++i)
        good = good && gpGame->worldMap.cell(i % MAP_WIDTH, i / MAP_WIDTH, 0)->extraInfo == i % 48;
    check(good, "obelisks above 48 share the entries of the first ones");
    gpGame->numObelisks = 0;
    gpGame->sMapHeader.HasTwoLayers = layers;
    loadEmptySurface();
}

// The name pool starts over for each new group of 48 huts.
static void checkHuts()
{
    std::vector<std::string> names = g_seerHutNames;
    g_seerHutNames.clear();
    int i;
    for (i = 0; i < 48; ++i)
        g_seerHutNames.push_back(std::string(1, char('0' + i)));
    // No quest, no reward, two unused bytes.
    write("maps-huts.gz", Bytes(110 * 4));
    std::vector<TSeerHut>& huts = gpGame->worldMap.SeerHutList;
    huts.clear();
    const int version = gpGame->sMapHeader.iVersion;
    gpGame->sMapHeader.iVersion = game::MapVersion;
    bool named = true, fresh = true;
    const int seed = lastSeed();
    SRand(2306);
    for (i = 0; i < 110; ++i)
        GameRand();
    const int next = GameRand();
    SRand(2306);
    {
        TGzFile file("maps-huts.gz", "rb");
        for (i = 0; i < 110; ++i) {
            TSeerHut hut;
            hut.read_definition(&file);
            const char name = *hut.GetName();
            named = named && name >= '0' && name < '0' + 48;
            const int cycle = i / 48 * 48;
            for (int j = cycle; j < i; ++j)
                fresh = fresh && *huts[j].GetName() != name;
            huts.push_back(hut);
        }
    }
    check(GameRand() == next, "choosing a name consumes one draw per hut across cycle boundaries");
    SRand(seed);
    check(named, "110 seer huts have names");
    check(fresh, "each group of 48 seer huts has unique names, including the second and third groups");
    gpGame->sMapHeader.iVersion = version;
    huts.clear();
    g_seerHutNames = names;
}

static void checkQuestRows()
{
    Era::QuestPage page(170);
    check(page.positions() == 155 && page.task(50) == 0 && page.task(65) == 15 &&
          page.task(66) == -1, "sixteen slots at the top of a long quest list");
    page.scroll(1);
    check(page.task(65) == 16, "the first scroll reaches the seventeenth quest");
    page.scroll(59);
    check(page.task(50) == 59 && page.task(51) == 60 && page.task(110) == -1,
          "the sixty-first quest has its own row, separate from the title");
    page.scroll(149);
    check(page.task(50) == 149 && page.task(51) == 150 && page.task(200) == -1,
          "quests past the original click limit still respond through the same row slots");
    page.scroll(154);
    page.scroll(155);
    check(page.task(65) == 169 && page.task(4) == -1 && page.task(DIALOG_RETURN_ACCEPT) == -1 &&
          Era::QuestPage(0).task(50) == -1 && Era::QuestPage(1).task(51) == -1 &&
          Era::QuestPage(16).positions() == 1, "only occupied row slots select a quest");

    struct VisitedGuard : type_quest_guard {
        void visit(type_quest* quest) { m_quest = quest; playerInfo = 3; }
    } guard;
    type_quest_text_set words;
    words.m_quest[eQuestBelongToASpecificPlayer].m_descriptionFormat = "Jugador %s";
    const type_quest_text_set* saved = g_questGuardText;
    g_questGuardText = &words;
    const char* color = gColors[1];
    gColors[1] = "Azul";
    type_belong_to_player_quest quest(false);
    quest.m_requiredOwner = 1;
    quest.m_textVariant = 0;
    guard.visit(&quest);
    std::string label;
    check(Era::questRow(guard, 1) && Era::questRow(guard, 0, &label) &&
          label == "Jugador azul" && !Era::questRow(guard, 2),
          "the color quest alone enables the log for both visitors and has a translated row");
    guard.visit(NULL);
    check(!Era::questRow(guard, 1), "a completed color quest disappears");
    type_experience_quest other(false);
    other.m_textVariant = 0;
    guard.visit(&other);
    check(!Era::questRow(guard, 0), "an unrelated blank quest remains hidden");
    gColors[1] = color;
    g_questGuardText = saved;
}

static void checkOccupiedGuard()
{
    const type_point at(4, 6, 0), other(6, 6, 0), door(4, 6, 1);
    gpGame->sMapHeader.HasTwoLayers = true;
    check(loadGround(36, true), "load both quest levels");
    NewmapCell* gate = gpGame->get_cell(at);
    gate->type = QUEST_GUARD;
    gate->is_trigger = 1;
    gate->extraInfo = 3;
    hero& who = gpGame->heroPool[5];
    who.initialize(THeroID(5));
    who.mapX = at.x;
    who.mapY = at.y;
    who.mapZ = at.z;
    who.obscure_cell();
    type_point found;
    check(Era::findQuestSite(false, 3, found) && found == at &&
          !Era::findQuestSite(false, 5, found) && !Era::findQuestSite(true, 3, found) &&
          gate->type == HERO && gate->GetHeroId() == 5,
          "an occupied guard uses the guard index and leaves its visitor in place");
    NewmapCell* second = gpGame->get_cell(other);
    second->type = QUEST_GUARD;
    second->extraInfo = 5;
    second->is_trigger = 1;
    check(Era::findQuestSite(false, 5, found) && found == other,
          "a different guard can have the visitor's number");
    who.restore_cell();
    NewmapCell* hut = gpGame->get_cell(door);
    hut->type = SEER;
    hut->extraInfo = 3;
    hut->is_trigger = 1;
    NewmapCell* roof = gpGame->get_cell(type_point(5, 5, 1));
    roof->type = SEER;
    roof->extraInfo = 3;
    roof->is_trigger = 0;
    who.mapZ = 1;
    who.obscure_cell();
    check(Era::findQuestSite(true, 3, found) && found == door && hut->type == HERO &&
          Era::findQuestSite(false, 3, found) && found == at, "the covered seer entrance is below the guard");
    who.restore_cell();
    check(Era::findQuestSite(true, 3, found) && found == door, "center the entrance instead of the roof");
    hut->type = NOTHING;
    check(!Era::findQuestSite(true, 3, found), "a roof alone cannot be selected");
    who.playerOwner = -1;
    loadEmptySurface();
}

// ------------------------------------------------- Emissaries, WoG's Monsters.cpp

// The bank of a god: 13 War, 14 Peace, 15 Mana, 16 Lore.
static void visitGod(hero& who, int bank, bool empty, bool joins, bool human, bool& over)
{
    NewmapCell& cell = *gpGame->worldMap.cell(3, 3, 0);
    cell.type = CREATURE_BANK;
    cell.objectIndex = bank;
    cell.creature_bank_info.empty = empty;
    Headless::silence();
    Era::GodVisit visit(&who, cell, human);
    over = visit.over();
    if (joins)
        who.heroArmy.Add(TCreatureType(147 + bank), 1, -1);
}

static hero& freshHero(int id, int player)
{
    hero& who = gpGame->heroPool[id];
    who.initialize(THeroID(id));
    who.playerOwner = player;
    who.heroArmy.Initialize();
    who.heroArmy.armies[0] = eCreaturePikeman;
    who.heroArmy.numTroops[0] = 10;
    for (int skill = 0; skill < kNumPrimarySkills; ++skill) {
        who.SetPrimarySkill(skill, 5);
        Era::store(Era::EmissaryPoints, id * 4 + skill, 0);
    }
    return who;
}

static bool heardRow(int row) { return *Era::wogText(row) && Headless::heard(Era::wogText(row)); }

static void checkGodBanks()
{
    hero& who = freshHero(5, 0);
    bool over;
    visitGod(who, 14, false, true, true, over);
    // AddGod 1050, EnterOutOfBank 2047
    check(!over && heardRow(46) && heardRow(47) && Era::emissary(&who) == 1 &&
          Era::emissaryPoints(&who) == 1 && who.GetStoredPrimarySkill(1) == 6 && who.GetStoredPrimarySkill(0) == 5,
          "the Emissary of Peace joins and gives a point of defence");
    // 2032 to 2037
    visitGod(who, 15, false, false, true, over);
    check(over && heardRow(46) && heardRow(45) && !heardRow(47) && Era::emissaryPoints(&who) == 1,
          "a second god has nothing for a hero with an Emissary");
    // 2028
    visitGod(who, 13, true, false, true, over);
    check(over && heardRow(48) && !heardRow(46), "an empty bank of a god says so and nothing more");
    hero& computer = freshHero(6, 1);
    visitGod(computer, 16, false, true, false, over);
    check(!over && Headless::said.empty() && computer.GetStoredPrimarySkill(3) == 6,
          "a computer's hero gets an Emissary without windows");
    hero& capped = freshHero(7, 0);
    const int maximum = Era::archRepairs() ? 249 : 99;
    capped.SetPrimarySkill(0, maximum);
    visitGod(capped, 13, false, true, true, over);
    check(Era::emissary(&capped) == 0 && !Era::emissaryPoints(&capped) &&
          capped.GetStoredPrimarySkill(0) == maximum, "A new Emissary cannot wrap a full primary skill");
    capped.heroArmy.Initialize();
    Era::emissaryLost(&capped);
    check(capped.GetStoredPrimarySkill(0) == maximum, "An Emissary takes only the points it gave");
    hero& loser = freshHero(7, 0);
    visitGod(loser, 13, false, false, true, over);
    check(!over && !heardRow(47) && loser.GetStoredPrimarySkill(0) == 5, "who loses in the bank gets nothing");
    visitGod(loser, 10, false, false, true, over);
    check(!over && Headless::said.empty(), "other banks know no god");
}

// DaylyGodsBonus: 1 to 3 points on each Monday, but no skill above 99.
static void checkGodMornings()
{
    hero& who = freshHero(5, 0);
    bool over;
    visitGod(who, 13, false, true, false, over);
    const int day = gpGame->day, week = gpGame->week, month = gpGame->month;
    gpGame->month = 1;
    gpGame->week = 2;
    gpGame->day = 2;
    Era::emissaryMorning(0);
    check(Era::emissaryPoints(&who) == 1, "no points on a Tuesday");
    gpGame->day = 1;
    Era::emissaryMorning(1);
    check(Era::emissaryPoints(&who) == 1, "no points on another player's Monday");
    bool good = true, seen[4] = { false, false, false, false };
    for (int i = 0; i < 40; ++i) {
        const int before = Era::emissaryPoints(&who), skill = who.GetStoredPrimarySkill(0);
        if (skill > 95)
            who.AdjustPrimarySkill(0, -40);
        const int from = who.GetStoredPrimarySkill(0);
        Era::emissaryMorning(0);
        const int gain = Era::emissaryPoints(&who) - before;
        good = good && gain >= 1 && gain <= 3 && who.GetStoredPrimarySkill(0) == from + gain;
        if (gain >= 1 && gain <= 3)
            seen[gain] = true;
    }
    check(good && seen[1] && seen[2] && seen[3], "a Monday brings 1 to 3 points of the Emissary's skill");
    int points = Era::emissaryPoints(&who);
    who.SetPrimarySkill(0, 98);
    Era::emissaryMorning(0);
    good = who.GetStoredPrimarySkill(0) == 99 && Era::emissaryPoints(&who) == points + 1;
    Era::emissaryMorning(0);
    check(good && who.GetStoredPrimarySkill(0) == 99 && Era::emissaryPoints(&who) == points + 1,
          "no Emissary lifts a skill above 99");
    gpGame->day = day;
    gpGame->week = week;
    gpGame->month = month;
}

static void checkGodDrawOrder()
{
    hero& first = freshHero(7, 0);
    hero& second = freshHero(5, 0);
    hero& replacement = freshHero(6, 0);
    bool over;
    visitGod(first, 16, false, true, false, over);
    visitGod(second, 13, false, true, false, over);
    const int day = gpGame->day, seed = lastSeed();
    gpGame->day = 1;
    // ERA 2.306 FastRand with seed 1 gives 3 then 1. Seed 0 gives
    // equal bonuses and cannot distinguish the two orders.
    const int orderSeed = 1, firstRoll = 3, secondRoll = 1;
    SRand(orderSeed);
    Era::emissaryMorning(0);
    check(Era::emissaryPoints(&first) == 1 + firstRoll &&
          Era::emissaryPoints(&second) == 1 + secondRoll,
          "an Emissary that joined first receives the first Monday roll even on hero 7 before hero 5");

    first.heroArmy.Initialize();
    Era::emissaryLost(&first);
    visitGod(replacement, 14, false, true, false, over);
    SRand(orderSeed);
    Era::emissaryMorning(0);
    check(!Era::emissaryPoints(&first) && Era::emissaryPoints(&replacement) == 1 + firstRoll &&
          Era::emissaryPoints(&second) == 1 + secondRoll * 2,
          "the next Emissary reuses the first free row ahead of the remaining hero");

    Era::clearMapState();
    Era::store(Era::EmissaryPoints, 5 * 4, 0x10001);
    Era::store(Era::EmissaryPoints, 6 * 4 + 1, 0x10001);
    SRand(orderSeed);
    Era::emissaryMorning(0);
    check(Era::emissaryPoints(&second) == 1 + firstRoll &&
          Era::emissaryPoints(&replacement) == 1 + secondRoll,
          "older saves without the Emissary rows retain hero order");
    check(Random(0, 65535) == 44362, "only the two active Emissaries used a Monday roll");
    gpGame->day = day;
    SRand(seed);
}

// M2MCheck, M2MCheckAfter, M2MRequest
static void checkGodMoves()
{
    hero& who = freshHero(5, 0);
    hero& taker = freshHero(6, 0);
    armyGroup garrison;
    garrison.Initialize();
    bool over;
    visitGod(who, 15, false, true, false, over);
    armyGroup &from = who.heroArmy, &to = taker.heroArmy;
    Headless::silence();
    check(!Era::EmissaryMove(from, 1, garrison, 0).allowed() && heardRow(50), "only heroes take an Emissary");
    Headless::silence();
    check(Era::EmissaryMove(from, 0, garrison, 0).allowed() && Era::EmissaryMove(from, 1, from, 3).allowed() &&
          Headless::said.empty(), "other troops and moves in one army need no question");
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    check(!Era::EmissaryMove(from, 1, to, 2).allowed() && heardRow(52), "the person can keep the Emissary");
    {
        Headless::silence();
        Era::EmissaryMove move(from, 1, to, 0);
        const bool allowed = move.allowed();
        from.Swap(1, &to, 0);
        move.done();
        check(allowed && who.GetStoredPrimarySkill(2) == 5 && taker.GetStoredPrimarySkill(2) == 6 &&
              !Era::emissaryPoints(&who) && Era::emissaryPoints(&taker) == 1,
              "the giver loses the points, the taker begins with one");
    }
    {
        // The other side has the Emissary: the troops go there, and he comes here.
        Headless::silence();
        Era::EmissaryMove move(from, 0, to, 0);
        const bool allowed = move.allowed();
        from.Swap(0, &to, 0);
        move.done();
        check(allowed && heardRow(52) && Era::emissaryPoints(&who) == 1 && !Era::emissaryPoints(&taker) &&
              taker.GetStoredPrimarySkill(2) == 5, "an exchange can bring the Emissary from the other side");
    }
    visitGod(taker, 13, false, true, false, over);
    Headless::silence();
    check(!Era::EmissaryMove(from, 0, to, 3).allowed() && heardRow(51), "a hero takes only one Emissary");

    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    check(!Era::dismissTroops(from, 0) && heardRow(49) && Era::emissaryPoints(&who) == 1,
          "the person can keep the Emissary from being dismissed");
    Headless::silence();
    check(Era::dismissTroops(from, 0) && !Era::emissaryPoints(&who) && who.GetStoredPrimarySkill(2) == 5,
          "a dismissed Emissary takes the points along");

    // G2B_After
    Era::emissaryLost(&taker);
    const bool kept = Era::emissaryPoints(&taker) == 1;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
        if (to.armies[i] == eCreatureEmissaryOfWar)
            to.Dismiss(i);
    Era::emissaryLost(&taker);
    check(kept && !Era::emissaryPoints(&taker) && taker.GetStoredPrimarySkill(0) == 5,
          "an Emissary lost in a battle takes the points along");
}

// CrossOverGodBonus: the skills go to the next map without the points.
static void checkGodCampaign()
{
    hero& who = freshHero(5, 0);
    bool over;
    visitGod(who, 16, false, true, false, over);
    Era::carryEmissary(5);
    Era::clearMapState();
    const bool forgotten = !Era::emissaryPoints(&who);
    Era::leavePoints(&who);
    check(forgotten && who.GetStoredPrimarySkill(3) == 5, "the points stay on the map where they were given");
}

// _Monster2Battle. A place of M2B_BFPos: 0x5D is row 5, column 8.
struct Step {
    int from, enemy, to;
};
static void checkGodBattle()
{
    static const Step steps[] = {
        { 0x5D, 0x5E, 0x5C },   // the enemy to the right
        { 0x5D, 0x5C, 0x5E },   // to the left
        { 0x5D, 0x4C, 0x6D },   // above, right
        { 0x5D, 0x4B, 0x6E },   // above, left
        { 0x5D, 0x6E, 0x4B },   // below, right
        { 0x01, 0x02, 0x01 },   // no way out of the corner
        { 0xB9, 0xA8, 0xB9 },
        { 0x12, 0x01, 0x23 },   // the edge
    };
    const char human = gpGame->player[0].isHuman;
    gpGame->player[0].isHuman = true;
    TestBattle match;
    combatManager& battle = *match.battle;
    battle.currArmyGroup = battle.currControl = COMBAT_ATTACKER;
    battle.currArmyIndex = 0;
    battle.autoCombatOn = 0;
    battle.gbThisNetHasControl = 0;
    army& god = battle.Armies[0][0];
    god.Init(eCreatureEmissaryOfWar, 1, NULL, COMBAT_ATTACKER, 0, 0x5D, 0);
    battle.giNextAction = COMBAT_ACTION_ARMY_MOVE;
    Era::emissaryOrder(battle);
    check(battle.giNextAction == COMBAT_ACTION_ARMY_DEFENSE,
          "the computer lets an Emissary defend and runs BG0");

    gConfig.QuickCombat = 0;
    Era::emissaryBattle();
    Headless::silence();
    battle.giNextAction = COMBAT_ACTION_ARMY_MOVE;
    battle.giNextActionGridIndex = 0x60;
    Era::emissaryOrder(battle);
    bool good = battle.giNextAction == COMBAT_ACTION_ARMY_MOVE &&
        battle.giNextActionGridIndex == 0x60 && Headless::said.empty();
    check(good, "a person moves an Emissary freely");
    good = true;
    for (int i = 0; i < sizeof(steps) / sizeof(steps[0]); ++i) {
        god.gridIndex = steps[i].from;
        battle.giNextAction = COMBAT_ACTION_ARMY_MELEE_ATTACK;
        battle.giNextActionGridIndex = steps[i].enemy;
        Era::emissaryOrder(battle);
        good = good && battle.giNextAction == COMBAT_ACTION_ARMY_MOVE &&
            battle.giNextActionGridIndex == steps[i].to;
    }
    check(good, "an Emissary goes away from the enemy instead of striking");
    battle.giNextAction = COMBAT_ACTION_ARMY_MELEE_ATTACK;
    battle.giNextActionGridIndex = -1;
    Era::emissaryOrder(battle);
    check(battle.giNextAction == COMBAT_ACTION_ARMY_DEFENSE, "an Emissary with no retreat hex defends");
    check(Headless::said.size() == 1 && heardRow(59), "the game explains it once in a battle");
    gConfig.QuickCombat = 1;
    gpGame->player[0].isHuman = human;
}

static void checkEmissaries()
{
    loadEmptySurface();
    checkGodBanks();
    checkGodMornings();
    checkGodMoves();
    checkGodDrawOrder();
    checkGodCampaign();
    checkGodBattle();
    for (int id = 5; id < 8; ++id)
        gpGame->heroPool[id].playerOwner = -1;
    loadEmptySurface();
}

// ------------------- Warehouses, Colosseum and Gazebo, Objects_CommonHotaObjectsPack.era

// Row 8: the warehouses 0 to 7. Row 9: two Colosseums and two Gazebos in turn, two Spell Markets.
static NewmapCell& warehouse(int kind) { return *gpGame->worldMap.cell(kind, 8, 0); }
static NewmapCell& colosseum(int number) { return *gpGame->worldMap.cell(number * 2, 9, 0); }
static NewmapCell& gazebo(int number) { return *gpGame->worldMap.cell(number * 2 + 1, 9, 0); }

static NewmapCell& market(int number) { return *gpGame->worldMap.cell(number + 4, 9, 0); }

static void placeAbyss()
{
    loadEmptySurface();
    for (int i = 0; i < 14; ++i) {
        NewmapCell& cell = i < 8 ? warehouse(i) : *gpGame->worldMap.cell(i - 8, 9, 0);
        cell.type = i < 8 ? Era::Warehouse : Era::AbyssPlace;
        cell.objectIndex = i < 8 ? i : i >= 12 ? Era::SpellMarket : i % 2 ? Era::Gazebo : Era::Colosseum;
        cell.object_type_index = i;
        cell.is_trigger = 1;
        cell.extraInfo = 1000;
    }
    const bool layers = gpGame->sMapHeader.HasTwoLayers;
    gpGame->sMapHeader.HasTwoLayers = false;
    gpGame->RandomizeEvents();
    gpGame->sMapHeader.HasTwoLayers = layers;
}

// 0x10003FF0
static bool stocked(int bars)
{
    static const int amounts[7] = { 10, 6, 10, 6, 6, 6, 2000 };
    bool good = true;
    for (int kind = 0; kind < 7; ++kind)
        good = good && Era::warehouseKind(&warehouse(kind)) == kind &&
            Era::warehouseStock(&warehouse(kind)) == amounts[kind];
    const int last = Era::warehouseKind(&warehouse(7)), stock = Era::warehouseStock(&warehouse(7));
    return good && (bars ? last == 7 && stock == bars : last == GOLD && stock == 2000);
}

static type_point lessonPoint(const NewmapCell& cell)
{
    if (cell.type == SHRINE2)
        return type_point(3,3,0);
    const int column = cell.objectIndex == Era::SpellMarket ? cell.extraInfo + 4 :
        cell.extraInfo * 2 + (cell.objectIndex == Era::Gazebo);
    return type_point(column,9,0);
}

static i32 lessonValue(const hero& who, const NewmapCell& cell)
{
    return Era::adventureValue(who,cell,lessonPoint(cell));
}

static void useLesson(hero& who, NewmapCell& cell, bool human)
{
    Era::AdventureVisit visit(who,cell,lessonPoint(cell),human);
    check(!visit.use(),"a plugin lesson claims the visit including refusals and cancellations");
}

static bool visitSays(hero& who, NewmapCell& cell, const char* name, const char* words)
{
    Headless::said.clear();
    if (cell.type == Era::Warehouse)
        Era::visitWarehouse(&who, &cell, true);
    else
        useLesson(who, cell, true);
    return Headless::said.size() == 1 && Headless::heard(name) && Headless::heard(words);
}

static void checkWarehouses(hero& who, hero& computer)
{
    i32* mine = gpGame->player[0].resources;
    i32* theirs = gpGame->player[1].resources;
    memset(mine, 0, sizeof(gpGame->player[0].resources));
    memset(theirs, 0, sizeof(gpGame->player[1].resources));
    check(stocked(0), "the warehouses are full at the start, and without Mithril the last one has gold");
    check(visitSays(who, warehouse(WOOD), "{Warehouse of Wood}", "The warehouse keeper announces") && mine[WOOD] == 10 &&
          !Era::warehouseStock(&warehouse(WOOD)) && warehouse(WOOD).PlayerKnowsCell(0),
          "the first visitor takes the wood");
    check(visitSays(who, warehouse(WOOD), "{Warehouse of Wood}", "there are no resources at the moment") &&
          mine[WOOD] == 10, "nothing is left for the second visit");
    check(visitSays(who, warehouse(GOLD), "{Warehouse of Gold}", "The warehouse keeper announces") && mine[GOLD] == 2000,
          "the warehouse of gold has 2000");
    Headless::said.clear();
    Era::visitWarehouse(&computer, &warehouse(GEMS), false);
    check(Headless::said.empty() && theirs[GEMS] == 6 && !mine[GEMS], "a computer takes the gems without a window");

    // 0x100041E0
    gpCurPlayer = &gpGame->player[1];
    giCurPlayer = 1;
    double* worth = gpCurPlayer->ai.resource_value;
    for (int i = 0; i < NUM_RESOURCES; ++i)
        worth[i] = i + 1.5;
    check(!Era::abyssValue(&computer, &warehouse(GEMS)) && Era::abyssValue(&computer, &warehouse(ORE)) == 35 &&
          Era::abyssValue(&computer, &warehouse(7)) == 15000, "a computer knows the worth of a warehouse");

    // 0x10004090
    for (int kind = 0; kind < 8; ++kind)
        Era::refillAbyss(&warehouse(kind));
    check(stocked(0) && !warehouse(WOOD).PlayerKnowsCell(0) && !warehouse(GEMS).PlayerKnowsCell(1),
          "a new week fills the warehouses and forgets the visitors");
}

// 0x10002C50, 0x10003000
static void checkColosseum(hero& who, hero& computer)
{
    check(colosseum(0).extraInfo == 0 && colosseum(1).extraInfo == 1 && gazebo(0).extraInfo == 0 &&
          gazebo(1).extraInfo == 1, "the places of each kind are numbered from 0");
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_CANCEL);
    check(visitSays(who, colosseum(0), "{Colosseum of the Magi}", "exhibition performances") &&
          who.GetStoredPrimarySkill(2) == 5 && who.GetStoredPrimarySkill(3) == 5, "a hero may leave the Colosseum");
    Headless::answers.push_back(DIALOG_RETURN_CHOICE_2);
    check(visitSays(who, colosseum(0), "{Colosseum of the Magi}", "exhibition performances") &&
          who.GetStoredPrimarySkill(2) == 5 && who.GetStoredPrimarySkill(3) == 7,
          "and come again for two points of knowledge");
    check(visitSays(who, colosseum(0), "{Colosseum of the Magi}", "recognizing you") &&
          who.GetStoredPrimarySkill(3) == 7, "the Colosseum teaches a hero once");
    Headless::answers.push_back(DIALOG_RETURN_CHOICE_1);
    check(visitSays(who, colosseum(1), "{Colosseum of the Magi}", "exhibition performances") &&
          who.GetStoredPrimarySkill(2) == 7, "another Colosseum teaches the same hero");

    computer.turnExperienceToRVRatio = 2.0f;
    const i32 worth = lessonValue(computer, colosseum(0));
    Headless::said.clear();
    useLesson(computer, colosseum(0), false);
    const bool power = computer.GetStoredPrimarySkill(2) == 7 && computer.GetStoredPrimarySkill(3) == 5;
    useLesson(computer, colosseum(1), false);
    check(power && computer.GetStoredPrimarySkill(3) == 7 && Headless::said.empty(),
          "a computer raises the smaller of the two, power if they are equal");
    check(worth == 4 * computer.GetExperienceIncrement() && !lessonValue(computer, colosseum(0)),
          "a computer knows the worth of the Colosseum");
}

// 0x10003880, 0x100035B0
static void checkGazebo(hero& who, hero& computer)
{
    i32* mine = gpGame->player[0].resources;
    i32* theirs = gpGame->player[1].resources;
    const int before = who.experience;
    gpCurPlayer = &gpGame->player[0];
    giCurPlayer = 0;
    mine[GOLD] = 999;
    check(visitSays(who, gazebo(0), "{Gazebo}", "If you scrape together a thousand coins") && mine[GOLD] == 999 &&
          who.experience == before, "the knight wants 1000 gold");
    mine[GOLD] = 1000;
    Headless::answers.push_back(DIALOG_RETURN_CANCEL);
    check(visitSays(who, gazebo(0), "{Gazebo}", "A thousand coins will be enough") && mine[GOLD] == 1000 &&
          who.experience == before, "a person may refuse");
    check(visitSays(who, gazebo(0), "{Gazebo}", "A thousand coins will be enough") && !mine[GOLD] &&
          who.experience == before + 2000, "1000 gold buy 2000 points of experience");
    mine[GOLD] = 5000;
    check(visitSays(who, gazebo(0), "{Gazebo}", "A mighty snore") && mine[GOLD] == 5000 &&
          who.experience == before + 2000, "the knight teaches a hero once");

    gpCurPlayer = &gpGame->player[1];
    giCurPlayer = 1;
    const int start = computer.experience;
    gpCurPlayer->ai.resource_value[GOLD] = 1.5;
    computer.turnExperienceToRVRatio = 2.0f;
    theirs[GOLD] = 999;
    const i32 poor = lessonValue(computer, gazebo(0));
    theirs[GOLD] = 1500;
    check(!poor && lessonValue(computer, gazebo(0)) == 2500, "a computer knows the worth of the Gazebo");
    Headless::said.clear();
    useLesson(computer, gazebo(0), false);
    check(Headless::said.empty() && theirs[GOLD] == 500 && computer.experience == start + 2000 &&
          !lessonValue(computer, gazebo(0)), "a computer pays without a question");
}

// ------------------- The Spell Market, RMG_CustomizeObjectProperties.era 0x1002BCC0

static void shelves(int number, int first, int second)
{
    Era::store(Era::MarketSpell, number * 2, first + 1);
    Era::store(Era::MarketSpell, number * 2 + 1, second + 1);
}

static bool onShelves(int number, int first, int second)
{
    return Era::marketSpell(&market(number), 0) == first && Era::marketSpell(&market(number), 1) == second;
}

// 0x1002C870. The map allows only three spells of the fourth level.
static void checkMarketStock()
{
    bool usual[kNumSpells];
    memcpy(usual, gpGame->m_spellDisabledInfo, sizeof(usual));
    int allowed[3], count = 0;
    for (int spell = 0; spell < kNumSpells; ++spell) {
        const bool sell = count < 3 && akSpellTraits[spell].m_flags && akSpellTraits[spell].m_level == 4;
        gpGame->m_spellDisabledInfo[spell] = !sell;
        if (sell)
            allowed[count++] = spell;
    }
    check(count == 3 && market(0).extraInfo == 0 && market(1).extraInfo == 1, "two markets with three eligible spells");
    if (count == 3) {
        const int seed = lastSeed();
        Era::store(Era::MarketVisit, 5, 1);
        SRand(0);                         // 38 chooses the first, 7719 its replacement from the end
        Era::refillAbyss(&market(0));
        check(onShelves(0, allowed[0], allowed[2]) && !Era::read(Era::MarketVisit, 5),
              "a weekly restock uses the market's shuffle and clears the visits");
        const int next = SRandom(0, 32767);
        Era::refillAbyss(&market(1));
        SRand(0);
        check(onShelves(1, allowed[0], allowed[2]) && next == SRandom(0, 32767),
              "markets share a seed without consuming draws from the game");
        SRand(10022);                     // discard 32766, then 19832 and 11612
        Era::refillAbyss(&market(0));
        check(onShelves(0, allowed[1], allowed[0]), "a new seed restocks the shelves and retries the short tail");
        check(Era::g_generationRandom.next() == 31248,
              "the shuffle consumes the last spell before returning to the generation dice");
        gpGame->m_spellDisabledInfo[allowed[2]] = true;
        Era::refillAbyss(&market(0));
        check(onShelves(0, allowed[0], allowed[1]), "two spells stay in table order");
        gpGame->m_spellDisabledInfo[allowed[0]] = true;
        Era::refillAbyss(&market(0));
        check(onShelves(0, allowed[1], -1), "one eligible spell leaves the second shelf empty");
        SRand(seed);
    }
    memset(gpGame->m_spellDisabledInfo, 1, sizeof(usual));
    Era::refillAbyss(&market(0));
    check(onShelves(0, -1, -1), "without such spells the shelves stay empty");
    memcpy(gpGame->m_spellDisabledInfo, usual, sizeof(usual));
}

// 0x1002CB00, 0x1002C2E0
static void checkMarket(hero& who, hero& computer)
{
    const int storm = eSpellChainLightning, stars = eSpellMeteorShower;
    i32* mine = gpGame->player[0].resources;
    i32* theirs = gpGame->player[1].resources;
    checkMarketStock();
    Headless::silence();
    who.clearArtifactSlot(eArtifactSlotSpellbook);
    who.clear_spellbook();
    mine[GOLD] = 1999;
    bool good = visitSays(who, market(0), "{Spell Market}", "The shelves are empty");
    shelves(0, storm, stars);
    good = good && visitSays(who, market(0), "{Spell Market}", "without a book of magic");
    who.equip_artifact(eArtifactSpellbook, eArtifactSlotSpellbook);
    good = good && visitSays(who, market(0), "{Spell Market}", "do not have the wisdom");
    who.SSLevel[eSecSkillWisdom] = eMasteryAdvanced;
    good = good && visitSays(who, market(0), "{Spell Market}", "One spell costs 2000 gold");
    who.AddSpell(storm);
    who.AddSpell(stars);
    good = good && visitSays(who, market(0), "{Spell Market}", "has no spell that you do not know");
    check(good && mine[GOLD] == 1999, "a market tells why it sells nothing");

    who.clear_spellbook();
    mine[GOLD] = 5000;
    Headless::answers.push_back(DIALOG_RETURN_CANCEL);
    good = visitSays(who, market(0), "{Spell Market}", "Which one do you want?") && mine[GOLD] == 5000 &&
        !Era::visitedMarket(&market(0), &who);
    Headless::answers.push_back(DIALOG_RETURN_CHOICE_1);
    good = good && visitSays(who, market(0), "{Spell Market}", "Which one do you want?") && mine[GOLD] == 3000 &&
        who.is_in_spellbook(SpellID(storm)) && !who.is_in_spellbook(SpellID(stars));
    check(good && onShelves(0, stars, -1), "a hero buys one spell for 2000 gold, or leaves");
    check(visitSays(who, market(0), "{Spell Market}", "Come back next week") && mine[GOLD] == 3000,
          "and only one a week");
    shelves(1, stars, storm);
    who.clear_spellbook();
    who.AddSpell(stars);
    Headless::answers.push_back(DIALOG_RETURN_CHOICE_1);
    check(visitSays(who, market(1), "{Spell Market}", "Which one do you want?") && who.is_in_spellbook(SpellID(storm)) &&
          mine[GOLD] == 1000 && onShelves(1, stars, -1), "buying the only eligible spell removes the second shelf");

    gpCurPlayer = &gpGame->player[1];
    giCurPlayer = 1;
    computer.equip_artifact(eArtifactSpellbook, eArtifactSlotSpellbook);
    computer.SSLevel[eSecSkillWisdom] = eMasteryAdvanced;
    computer.clear_spellbook();
    gpCurPlayer->ai.resource_value[GOLD] = 0.25;
    theirs[GOLD] = 1999;
    check(!lessonValue(computer, market(1)), "a computer ignores a market when one gold short");
    theirs[GOLD] = 2500;
    const i32 one = AI_get_spell_value(&computer, SpellID(stars));
    const i32 two = AI_get_spell_value(&computer, SpellID(storm));
    check(one > 0 && two > 0 && lessonValue(computer, market(1)) == one - 500,
          "only the remaining spell contributes to the next hero's estimate");
    shelves(1, stars, storm);
    check(lessonValue(computer, market(1)) == one + two - 500,
          "a computer compares the available spells with the price");
    computer.AddSpell(storm);
    check(lessonValue(computer, market(1)) == one - 500,
          "a spell the computer knows cannot inflate its offer");
    computer.AddSpell(stars);
    useLesson(computer, market(1), false);
    check(!lessonValue(computer, market(1)) && theirs[GOLD] == 2500 && onShelves(1,stars,storm) &&
          !Era::visitedMarket(&market(1), &computer), "a computer cannot pay for a known spell");
    computer.clear_spellbook();
    computer.SSLevel[eSecSkillWisdom] = eMasteryBasic;
    useLesson(computer, market(1), false);
    check(!lessonValue(computer, market(1)) && theirs[GOLD] == 2500 && onShelves(1,stars,storm) &&
          !Era::visitedMarket(&market(1), &computer), "a computer keeps its gold when neither spell can be learned");
    computer.SSLevel[eSecSkillWisdom] = eMasteryAdvanced;
    Headless::said.clear();
    useLesson(computer, market(1), false);
    check(Headless::said.empty() && theirs[GOLD] == 500 && computer.is_in_spellbook(SpellID(storm)) &&
          !computer.is_in_spellbook(SpellID(stars)) && !lessonValue(computer, market(1)) &&
          onShelves(1, stars, -1), "a computer buys and removes the last eligible spell");
}

static bool hint(const char* wanted, const NewmapCell& cell, const hero* who, bool popup)
{
    char text[512];
    return Era::abyssHint(text, &cell, who, 0, popup) && !strcmp(text, wanted);
}

static void checkAbyssHints(const hero& who, hero& stranger)
{
    std::string rows;
    for (int line = 0; line <= GENERAL_TEXT_UNVISITED_OBJECT; ++line)
        rows += line == GENERAL_TEXT_VISITED_OBJECT ? "(old)\r\n" : line == GENERAL_TEXT_UNVISITED_OBJECT ? "(new)\r\n"
                                                                                                  : "-\r\n";
    TTextResource texts("GENRLTXT.TXT", rows.size(), rows.c_str());
    const TTextResource* const usual = GameText;
    GameText = &texts;
    warehouse(MERCURY).SetCellVisited(0);
    check(hint("Warehouse of Mercury (old)", warehouse(MERCURY), &who, false) &&
          hint("Warehouse of Ore", warehouse(ORE), &who, false), "the hint of a warehouse tells of the player");
    check(hint("Colosseum of the Magi (old)", colosseum(0), &who, false) &&
          hint("Colosseum of the Magi\n\n(new)", colosseum(0), &stranger, true) && hint("Gazebo", gazebo(0), NULL, true),
          "the hint of a Colosseum or a Gazebo tells of the hero");
    check(hint("Spell Market (Learn a 4th level spell for 2000 gold) (old)", market(0), &who, false) &&
          hint("Spell Market\n(Learn a 4th level spell for 2000 gold)\n\n(new)", market(0), &stranger, true),
          "the hint of a market tells what it sells");
    // Give four of these test cells a second square of the same object.
    // The trigger has the visit data, the other square has only an object ID.
    NewfullMap& map = gpGame->worldMap;
    NewmapCell* entries[] = {&gazebo(1), &colosseum(1), &market(1), &warehouse(MERCURY)};
    const int columns[] = {3, 2, 5, MERCURY};
    for (int i = 0; i < 4; ++i) {
        NewmapCell& entrance = *entries[i];
        const int id = entrance.object_type_index;
        entrance.object_type_index = map.Objects.size();
        map.Objects.push_back(CObject(columns[i], i == 3 ? 8 : 9, 0, map.ObjectTypes.size(), 0));
        map.ObjectTypes.push_back(triggerShape(entrance.type, entrance.objectIndex, 2));
        NewmapCell wall = entrance;
        wall.is_trigger = 0;
        wall.extraInfo = 0;
        for (int popup = 0; popup < 2; ++popup) {
            char expected[512];
            check(Era::abyssHint(expected, &entrance, &who, 0, popup != 0) &&
                  hint(expected, wall, &who, popup != 0), "All squares show their own entrance's visit status");
        }
        if (i == 0) {
            check(hint("Gazebo\n\n(new)", wall, &who, true), "The second Gazebo stays unvisited off its entrance");
            wall.object_type_index = -1;
            check(hint("Gazebo", wall, &who, false), "An orphaned footprint never borrows a different visit");
        }
        if (i == 3) {
            const type_point old = stranger.get_location();
            stranger.mapX = columns[i];
            stranger.mapY = 8;
            stranger.mapZ = 0;
            stranger.obscure_cell();
            check(entrance.type == HERO && hint("Warehouse of Mercury (old)", wall, &who, false) &&
                  entrance.type == HERO, "A visitor covers the entrance without hiding the warehouse visit");
            stranger.restore_cell();
            stranger.mapX = old.x;
            stranger.mapY = old.y;
            stranger.mapZ = old.z;
        }
        map.ObjectTypes.pop_back();
        map.Objects.pop_back();
        entrance.object_type_index = id;
    }
    GameText = usual;
}

// A file with texts for places, as somebody adds it with a map.
struct PlaceTexts {
    explicit PlaceTexts(const char* text)
    {
        CreateDirectoryA("Lang", NULL);
        FILE* file = fopen("Lang\\checks.json", "wb");
        if (file) {
            fwrite(text, 1, strlen(text), file);
            fclose(file);
        }
        Era::reloadPlaceTexts();
    }
    ~PlaceTexts()
    {
        DeleteFileA("Lang\\checks.json");
        Era::reloadPlaceTexts();
    }
};

static bool placeSays(int type, int subtype, const char* what, const char* wanted)
{
    return !strcmp(Era::placeText(type, subtype, what, "none"), wanted);
}

static void checkPlaceTexts()
{
    int number = 5;
    {
        // A mark for UTF-8 at the start, comments, a comma too many and one that is missing.
        PlaceTexts texts("\xEF\xBB\xBF// comment\r\n{\"RMG\": {\"objectGeneration\": {\r\n"
                         "\"89\": {\"7\": {\"name\": \"A \\\"B\\\"\", \"text\": {\"visit\": \"one\\ntwo\",}}}\r\n"
                         "/* , */ \"104\": {\"2\": {\"skills\": {\"allowed\": [\"7\", 14]}, \"value\": 0x10}}},\r\n"
                         "\"text\": 3}, \"RMG.objectGeneration.88.4.text.hint\": \"\\u0041bc\"}");
        check(placeSays(89, 7, "name", "A \"B\"") && placeSays(89, 7, "text.visit", "one\ntwo") &&
              placeSays(104, 2, "skills.allowed.1", "14") && placeSays(88, 4, "text.hint", "Abc") &&
              placeSays(89, 8, "name", "none"), "the texts of a mod for its places are read");
        check(Era::placeNumber(104, 2, "skills.allowed.0", number) && number == 7 &&
              Era::placeNumber(104, 2, "value", number) && number == 16 && !Era::placeNumber(89, 7, "name", number) &&
              !Era::placeNumber(104, 2, "skills.allowed.2", number) && number == 16, "and the numbers");
        check(!strcmp(Era::placeName(89, 7), "A \"B\"") && Era::placeName(89, 8) == gQuickViewText[SHRINE2] &&
              Era::placeName(89, 0) == gQuickViewText[SHRINE2], "a place without a name has that of its type");
    }
    {
        PlaceTexts texts("{\"XXL\": {\"rmcHint\": {\"3000\": \"huge\"}}, \"RMG\": {\"text\": {\"title\": \"T\"}},"
                         " \"era\": {\"title\": \"U\"}}");
        const bool read = !strcmp(Era::modText("XXL.rmcHint.3000"), "huge") && !strcmp(Era::modText("RMG.text.title"), "T");
        Headless::allowReports = true;
        check(read && !strcmp(Era::modText("XXL.rmcHint.1"), "XXL.rmcHint.1"),
              "a text that no file has comes back as its name");
        Headless::allowReports = false;
    }
    {
        Headless::allowReports = true;
        PlaceTexts texts("{\"RMG\": {\"objectGeneration\": {\"89\": {\"7\": {\"name\": \"C\", \"text\": }}}}}");
        Headless::allowReports = false;
        check(placeSays(89, 7, "name", "C") && placeSays(89, 7, "text", "none"),
              "a file with a mistake counts up to the mistake");
    }
    check(placeSays(89, 7, "name", "none"), "without the file nothing is left of it");
}

// RMG_CustomizeObjectProperties.era, 0x4C1974 and 0x40DA24
static void checkShrines()
{
    NewmapCell shrine = *gpGame->worldMap.cell(3, 3, 0);
    static const int levels[][2] = { { 0, 1 }, { 1, 2 }, { 3, 4 }, { 4, 5 }, { 9, 5 } };
    bool good = true;
    shrine.type = SHRINE1;
    for (int i = 0; i < 5; ++i) {
        shrine.objectIndex = levels[i][0];
        good = good && Era::shrineLevel(&shrine, 1) == levels[i][1];
    }
    check(good, "the kind of a shrine gives the level of its spell, at most the fifth");
    shrine.objectIndex = 3;
    good = !strcmp(Era::shrineHint(&shrine, "usual"), "(Learn 4th level spell)");
    shrine.type = SHRINE3;
    check(good && Era::shrineLevel(&shrine, 3) == 3 && !strcmp(Era::shrineHint(&shrine, "usual"), "usual"),
          "the other shrines stay as they are");

    // 0x4C1A0E: kind 1 has the first spell, and the last spell ends the list.
    static const int spells[][2] = { { 1, 0 }, { 16, 15 }, { 70, 69 }, { 90, 69 } };
    shrine.type = SHRINE2;
    good = true;
    for (int k = 0; k < 4; ++k) {
        shrine.objectIndex = spells[k][0];
        shrine.extraInfo = 0;
        shrine.shrine_info.spell = SpellID(33);
        shrine.shrine_info.visited_bits = 0x81;
        Era::chooseShrineSpell(&shrine);
        good = good && shrine.shrine_info.spell == spells[k][1] && shrine.shrine_info.visited_bits == 0x81;
    }
    shrine.objectIndex = 0;
    shrine.shrine_info.spell = SpellID(33);
    Era::chooseShrineSpell(&shrine);
    check(good && shrine.shrine_info.spell == 33, "the kind of a second shrine names its spell");

    // The trigger in the live map is checked again after the dialog.
    hero& who = gpGame->heroPool[6];
    who.Level = 14;
    who.clear_spellbook();
    who.SSLevel[eSecSkillWisdom] = eMasteryAdvanced;
    NewmapCell& place = *gpGame->worldMap.cell(3,3,0);
    place.type = SHRINE2;
    place.objectIndex = 0;
    place.object_type_index = 52;
    place.is_trigger = 1;
    place.extraInfo = 0;
    place.shrine_info.spell = eSpellChainLightning;
    const SpellID spell = eSpellChainLightning;
    const i32 worth = AI_get_spell_value(&who,spell);
    check(worth > 0 && lessonValue(who,place) == worth, "a normal shrine has no special level test");
    useLesson(who,place,false);
    check(who.is_in_spellbook(spell), "a level 14 hero learns at a normal shrine");

    std::string rows;
    for (int line = 0; line <= ADV_EVENT_TEXT_SHRINE_SPELL_KNOWN_SUFFIX; ++line)
        rows += line == ADV_EVENT_TEXT_SHRINE2_PREFIX ? "Usual text\r\n" : "-\r\n";
    TTextResource messages("ADVEVENT.TXT", rows.size(), rows.c_str());
    const TTextResource* const usual = AdventureEventText;
    AdventureEventText = &messages;
    who.clear_spellbook();
    place.objectIndex = 20;
    place.shrine_info.visited_bits = 0;
    Era::chooseShrineSpell(&place);
    Headless::allowReports = true;
    check(visitSays(who,place,"Usual text","RMG.objectGeneration.89.20.text.level") &&
          !strcmp(Era::shrineHint(&place,"usual"),"RMG.objectGeneration.89.20.text.hint"),
          "without a translation the prefix falls back to the game and the refusal to the mod key");
    Headless::allowReports = false;
    {
        PlaceTexts texts("{\"RMG\": {\"objectGeneration\": {\"89\": {\"20\": {\"name\": \"Shrine of Fire\", \"text\": "
                         "{\"visit\": \"You see \", \"level\": \" Later.\", \"hint\": \"(Fire)\"}}}}}}");
        check(!strcmp(Era::kindName(&place), "Shrine of Fire") && visitSays(who,place,"You see "," Later.") &&
              !strcmp(Era::shrineHint(&place, "usual"), "(Fire)"), "an authored shrine uses its own texts");
        check(!lessonValue(who,place), "a computer skips the named shrine below level 15");
        useLesson(who,place,false);
        check(!who.is_in_spellbook(spell) && place.PlayerKnowsCell(who.playerOwner),
              "the named shrine refuses a level 14 visitor and records the visit");
        who.Level = 15;
        who.clearArtifactSlot(eArtifactSlotSpellbook);
        useLesson(who,place,false);
        check(!lessonValue(who,place) && !who.is_in_spellbook(spell), "a spellbook is still required at level 15");
        who.equip_artifact(eArtifactSpellbook,eArtifactSlotSpellbook);
        who.SSLevel[eSecSkillWisdom] = eMasteryBasic;
        useLesson(who,place,false);
        check(!lessonValue(who,place) && !who.is_in_spellbook(spell), "the authored shrine still checks Wisdom");
        who.SSLevel[eSecSkillWisdom] = eMasteryAdvanced;
        check(lessonValue(who,place) == AI_get_spell_value(&who,spell) && lessonValue(who,place) > 0,
              "an eligible level 15 hero values the named spell");
        useLesson(who,place,false);
        check(who.is_in_spellbook(spell) && !lessonValue(who,place), "after learning the spell its value is zero");
    }
    AdventureEventText = usual;
}

static bool teaches(int kind, const int* wanted, int count)
{
    NewmapCell place = *gpGame->worldMap.cell(3, 3, 0);
    place.type = UNIVERSITY;
    place.objectIndex = kind;
    std::bitset<kNumSecSkills> skills, right;
    skills.set();
    skills.reset(9);
    Era::limitStudies(&place, skills);
    for (int i = 0; i < count; ++i)
        right.set(wanted[i]);
    return skills == right;
}

// RMG_CustomizeObjectProperties.era, 0x1002D0F0 and 0x4C03B0
static void checkUniversities()
{
    static const int full[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27 };
    static const int five[] = { 7, 14, 15, 16, 17 }, two[] = { 0, 1, 7, 14 }, late[] = { 0, 1, 2, 7 };
    PlaceTexts texts("{\"RMG\": {\"objectGeneration\": {\"104\": {\"1\": {\"skills\": {\"allowed\": [7, 14, 15, 16, 17]}},"
                     "\"2\": {\"skills\": {\"allowed\": [7, 14]}, \"name\": \"Academy\"},"
                     "\"3\": {\"skills\": {\"allowed\": {\"2\": 7, \"4\": 20}}},"
                     "\"4\": {\"skills\": {\"allowed\": [9, 7, 14, 15]}}, \"0\": {\"skills\": {\"allowed\": [7, 14, 15, 16, 17]}}}}}}");
    check(teaches(1, five, 5), "a mod chooses the skills of a University");
    check(teaches(2, two, 4) && teaches(3, late, 4), "fewer than four are filled up from the first skill on");
    check(teaches(0, full, 27) && teaches(5, full, 27) && teaches(4, full, 27),
          "without a choice of four a University teaches everything that the map allows");

    // The draw itself, twenty times.
    NewmapCell place = *gpGame->worldMap.cell(3, 3, 0);
    place.type = UNIVERSITY;
    place.objectIndex = 1;
    bool good = !strcmp(Era::kindName(&place), gQuickViewText[UNIVERSITY]);
    const int before = gpGame->university_pool.size();
    for (int k = 0; k < 20; ++k) {
        gpGame->openUniversity(&place);
        const type_university& school = gpGame->university_pool.back();
        for (int i = 0; i < UNIVERSITY_SKILL_COUNT; ++i)
            good = good && std::find(five, five + 5, int(school.skills[i])) != five + 5;
    }
    gpGame->university_pool.resize(before);
    place.objectIndex = 2;
    check(good && !strcmp(Era::kindName(&place), "Academy"), "and the draw takes only those");
}

// ------------------------------------------------- The burning tree 207/1, WoG 0x709A2E

// The squares that the six cells of a tree show, from the right.
static bool shows(int number, int square, bool open)
{
    const CObject& tree = gpGame->worldMap.Objects[number];
    bool good = gpGame->worldMap.cell(tree.x, tree.y, tree.z)->IsBlocked == !open;
    for (int column = 0; column < 6 && column <= tree.x; ++column) {
        const NewmapCell& cell = *gpGame->worldMap.cell(tree.x - column, tree.y, tree.z);
        bool found = false;
        for (int i = 0; i < cell.ObjectCellList.size(); ++i)
            if (cell.ObjectCellList[i].ObjectIndex == number)
                found = cell.ObjectCellList[i].CellX == (column ? 5 : square) && !cell.ObjectCellList[i].CellY;
        good = good && found;
    }
    return good;
}

static void checkForest()
{
    loadEmptySurface();
    NewfullMap& map = gpGame->worldMap;
    CObjectType shape;
    shape.ImageName = "zzzz.def";
    shape.Type = TERRAIN_DIRT_HILLS;
    shape.Extra = 1;
    shape.Width = 6;
    shape.Height = 1;
    shape.IsUnderlay = false;
    shape.PlacementMask.set();
    shape.ShadowMask.reset();
    shape.TriggerMask.reset();
    shape.PassableMask.set();
    shape.PassableMask.reset(CObjectType::_getBitPos(0, 0));
    const int type = map.ObjectTypes.size();
    CSprite blank("tree", RType_advobj, 192, 32);
    map.Sprites.resize(type, &blank);
    map.ObjectTypes.push_back(shape);
    map.Sprites.push_back(&blank);
    // The ruin stands at 20/20. The first three trees are near enough, the others one step too far away.
    static const int at[][2] = { { 23, 21 }, { 17, 17 }, { 20, 19 }, { 24, 20 }, { 16, 20 }, { 20, 22 }, { 20, 16 }, { 2, 30 } };
    const int trees = sizeof(at) / sizeof(at[0]);
    const int first = map.Objects.size();
    int i;
    for (i = 0; i < trees; ++i) {
        map.Objects.push_back(CObject(at[i][0], at[i][1], 0, type, 0));
        map.PlaceObject(first + i, false);
    }
    Era::plantTrees();
    bool good = true;
    for (i = 0; i < trees; ++i)
        good = good && shows(first + i, 0, false);
    check(good, "the strip 207/1 shows one tree and five empty squares, also at the edge of the map");
    checkSavedValue(Era::ForestFire, first, 16, true, "load a tree about to catch fire");
    checkSavedValue(Era::ForestFire, first, 81, true, "load a tree with two days left to regrow");
    checkSavedValue(Era::ForestFire, first, -16, false, "reject a negative tree stage");
    checkSavedValue(Era::ForestFire, first, 82, false, "reject an impossible countdown to regrowth");
    checkSavedValue(Era::ForestFire, first, 96, false, "reject a tree stage past the last square");

    std::vector<town> towns;
    towns.swap(gpGame->townPool);
    gpGame->townPool.resize(1);
    town& city = gpGame->townPool[0];
    city.id = 0;
    city.mapX = city.mapY = 20;
    city.mapZ = 0;
    city.playerOwner = -1;
    city.garrisonHero = city.occupyingHero = eHeroNone;
    Era::ruinMorning(0);
    Era::burnTrees();
    check(shows(first, 0, false), "nothing burns near a town");
    // The state of a haunted town.
    Era::store(Era::TownRuin, 0, -1);
    static const struct { int square; bool open; } days[] = {
        { 1, false }, { 1, false }, { 2, false }, { 3, false }, { 3, false }, { 4, true }, { 4, true }, { 0, false }, { 1, false }
    };
    bool burns = true, spared = true;
    for (int day = 0; day < sizeof(days) / sizeof(days[0]); ++day) {
        Era::ruinMorning(0);
        Era::ruinMorning(5);
        Era::burnTrees();
        for (i = 0; i < trees; ++i)
            if (i < 3)
                burns = burns && shows(first + i, days[day].square, days[day].open);
            else
                spared = spared && shows(first + i, 0, false);
    }
    check(burns, "trees near a ruin burn down in five days, let heroes pass for two and grow again");
    check(spared, "trees further away do not burn");

    // DaylyCastle and Enter2Castle give the player who razed the town a day's head start.
    NewmapCell gate;
    gate.type = TOWN;
    gate.is_trigger = 1;
    gate.extraInfo = city.id;
    const int player = giCurPlayer;
    const int today = gpGame->get_current_turn();
    Era::store(Era::TownRuin, 4, 5);
    static const struct { int age, owner; bool closed; } visits[] = {
        { 5, 5, true }, { 6, 5, false }, { 6, 0, true }, { 7, 0, false }
    };
    for (i = 0; i < sizeof(visits) / sizeof(visits[0]); ++i) {
        Era::store(Era::TownRuin, 3, today - visits[i].age);
        giCurPlayer = visits[i].owner;
        Era::ruinMorning(giCurPlayer);
        check(gpGame->get_cell(city.get_location())->IsBlocked == visits[i].closed &&
              Era::ruinClosed(gate) == visits[i].closed,
              "The ruin opens to its destroyer on day six and to everyone else on day seven");
    }
    giCurPlayer = player;
    Era::store(Era::TownRuin, 3, 0);
    Era::store(Era::TownRuin, 4, 0);
    for (i = 0; i < trees; ++i)
        Era::store(Era::ForestFire, first + i, 0);
    Era::store(Era::TownRuin, 0, 0);
    gpGame->townPool.swap(towns);
    map.Objects.clear();
    map.ObjectTypes.pop_back();
    map.Sprites.clear();
    loadEmptySurface();
}

static hero& pupil(int id, int player)
{
    hero& who = freshHero(id, player);
    // 2000 points are less than the next level needs.
    who.Level = 12;
    who.experience = hero::GetExperience(12);
    memset(who.SSLevel, 0, sizeof(who.SSLevel));
    return who;
}

static void checkAbyss()
{
    playerData* const player = gpCurPlayer;
    const int number = giCurPlayer;
    // Who pays looks at the closed adventure map.
    advManager* const usual = gpAdvManager;
    static advManager closed;
    gpAdvManager = &closed;
    placeAbyss();
    // The preceding campaign check left the game between maps.
    Era::startMemory();
    gpGame->playerDead[0] = gpGame->playerDead[1] = false;
    hero& who = pupil(5, 0);
    hero& computer = pupil(6, 1);
    hero& stranger = pupil(7, 0);
    checkWarehouses(who, computer);
    checkColosseum(who, computer);
    checkGazebo(who, computer);
    shelves(0, -1, -1);
    Headless::allowReports = true;
    check(visitSays(who, market(0), "{", "RMG.objectGeneration.144.12.text.noSpells") &&
          !strcmp(Era::marketHint(&market(0)), "RMG.objectGeneration.144.12.text.hint"),
          "a Spell Market without mod texts displays its translation keys");
    Headless::allowReports = false;
    {
        PlaceTexts marketTexts("{\"RMG\":{\"objectGeneration\":{\"144\":{\"12\":{\"name\":\"Spell Market\",\"text\":{"
                               "\"visit\":\"Which one do you want?\",\"noSpells\":\"The shelves are empty\","
                               "\"noMoney\":\"One spell costs 2000 gold\",\"noWisdom\":\"do not have the wisdom\","
                               "\"noSpellBook\":\"without a book of magic\",\"learned\":\"has no spell that you do not know\","
                               "\"visited\":\"Come back next week\",\"hint\":\"(Learn a 4th level spell for 2000 gold)\"}}}}}}");
        checkMarket(who, computer);
        checkAbyssHints(who, stranger);
    }
    checkPlaceTexts();
    checkShrines();
    checkUniversities();
    who.playerOwner = computer.playerOwner = stranger.playerOwner = -1;
    gpCurPlayer = player;
    giCurPlayer = number;
    gpAdvManager = usual;
    Headless::silence();
    loadEmptySurface();
}

//     x    0   2   4   6   8   10
//     y 30 8a  8b  15a 15b 0>  8c      two-way monoliths of the kinds 8 and 15, a one-way
//                  hero                exit of the kind 0, all squares entrances
static NewmapCell& lith(int number) { return *gpGame->worldMap.cell(number * 2, 30, 0); }
static type_point lithAt(int number) { return type_point(number * 2, 30, 0); }

static void placeLiths(int last)
{
    static const int kinds[] = { 8, 8, 15, 15, 0, 8 };
    for (int i = 0; i <= last; ++i) {
        lith(i).type = i == 4 ? LITH_ONEWAY_EXIT : LITH_TWOWAY;
        lith(i).objectIndex = kinds[i];
        lith(i).is_trigger = 1;
        lith(i).extraInfo = 1000;
    }
}

static bool lithPools(int first, int last)
{
    const std::vector<type_point>& eighth = gpGame->get_liths(8);
    const std::vector<type_point>& last15 = gpGame->get_liths(15);
    return eighth.size() == first && last15.size() == last && eighth[0] == lithAt(0) && eighth[1] == lithAt(1) &&
        last15[0] == lithAt(2) && last15[1] == lithAt(3);
}

static void checkLiths()
{
    loadEmptySurface();
    Era::clearLiths();
    placeLiths(4);
    const int exits = gpGame->get_lith_exits(0).size();
    const bool layers = gpGame->sMapHeader.HasTwoLayers;
    gpGame->sMapHeader.HasTwoLayers = false;
    gpGame->RandomizeEvents();
    gpGame->sMapHeader.HasTwoLayers = layers;
    check(lithPools(2, 2) && gpGame->get_lith_exits(0).size() == exits + 1 && gpGame->get_lith_exits(7).empty(),
          "monoliths of the kinds 8 and 15 have pools of their own");
    bool good = true;
    type_point to;
    int i;
    for (i = 0; i < 4; ++i)
        good = good && gpGame->get_random_lith(lith(i).objectIndex, lith(i).extraInfo, to) && to == lithAt(i ^ 1);
    check(good, "each of them leads to the other one of its kind");
    check(gpGame->get_liths(300).empty() && !gpGame->get_random_lith(300, 0, to), "a kind without monoliths leads nowhere");
    check(gpGame->get_lith_exits(8).empty() && !gpGame->get_random_lith_exit(8, to) &&
          gpGame->get_lith_exits(-1).empty(), "one-way exits still have only eight kinds");
    check(gpGame->addLith(-1, lithAt(5)) == -1 && gpGame->addLith(32768, lithAt(5)) == -1,
          "a monolith must have a kind that fits on its map square");
    check(gpGame->addLith(7, type_point(-1, 0, 0)) == -1 &&
          gpGame->addLith(8, type_point(0, MAP_HEIGHT, 0)) == -1 &&
          gpGame->addLith(15, type_point(0, 0, 1)) == -1 && lithPools(2, 2),
          "a new exit must be on the map, including its layer");
    NewmapCell gate;
    gate.type = UNDERGROUND_GATE;
    gate.extraInfo = 0xffffffff;
    check(gpGame->get_underground_gate_exit(&gate) == NO_PATH_POINT,
          "an unpaired underground gate with no entry in the gate list leads nowhere");

    {
        TGzFile file("liths-test.gz", "wb6");
        good = Era::saveLiths(&file);
    }
    const Bytes saved = readAll("liths-test.gz");
    Era::clearLiths();
    {
        TGzFile file("liths-test.gz", "rb");
        good = good && Era::loadLiths(&file);
    }
    check(good && lithPools(2, 2) && saved.size() == sizeof(int) + 2 * (2 * sizeof(int) + 2 * sizeof(type_point)),
          "the pools are the same after a saved game");
    // The end is missing, a kind of the game, no square, a square outside the map.
    for (i = 0; i < 4; ++i) {
        Bytes bad(saved);
        if (i == 0)
            bad.pop_back();
        else
            bad[i == 1 ? 4 : i == 2 ? 8 : 12] = static_cast<char>(i == 1 ? 7 : i == 2 ? 0 : 200);
        write("liths-test.gz", bad);
        TGzFile file("liths-test.gz", "rb");
        good = good && !Era::loadLiths(&file);
    }
    check(good, "a saved game with impossible pools is refused");

    // Duplicate and unrepresentable kinds have no map square of their own.
    // The failed load must not replace the first good pool before it sees the bad one.
    static const int invalidKinds[] = { 8, 32768, -1 };
    for (i = 0; i < 3; ++i) {
        Bytes bad(saved);
        const int second = 3 * sizeof(int) + 2 * sizeof(type_point);
        memcpy(&bad[second], &invalidKinds[i], sizeof(int));
        write("liths-test.gz", bad);
        TGzFile file("liths-test.gz", "rb");
        good = good && !Era::loadLiths(&file) && lithPools(2, 2);
    }
    check(good, "a duplicate or out-of-range kind cannot replace a pool in a saved game");

    // A saved game from before: kind 8 stands among the one-way exits of kind 0, 15 among those of 7.
    std::vector<type_point> old[MONOLITH_POOL_COUNT];
    for (i = 0; i < 5; ++i) {
        const int pool = lith(i).objectIndex & 7;
        lith(i).extraInfo = old[pool].size();
        old[pool].push_back(lithAt(i));
    }
    hero& who = freshHero(5, 0);
    who.mapX = lithAt(2).x;
    who.mapY = lithAt(2).y;
    who.mapZ = 0;
    who.obscure_cell();
    // Two invalid visitors ahead of the first real entrance have no
    // underlying object for UN:U or the old save's monolith scan.
    NewmapCell& noHero = *gpGame->worldMap.cell(4, 1, 0);
    noHero.type = HERO;
    noHero.objectIndex = 8;
    noHero.extraInfo = kNumHeroes;
    NewmapCell& noBoat = *gpGame->worldMap.cell(5, 1, 0);
    noBoat.type = BOAT;
    noBoat.objectIndex = 8;
    noBoat.extraInfo = gpGame->boatPool.size();
    type_point scan(-1, 0, 0);
    check(!Era::canUncover(&noHero) && !Era::canUncover(&noBoat) &&
          Era::nextObject(LITH_TWOWAY, -1, scan) == &lith(0),
          "skip a missing hero and boat while scanning for map objects");
    Era::findLiths(old);
    noHero.type = noBoat.type = NOTHING;
    check(lithPools(2, 2) && old[0].size() == 1 && old[0][0] == lithAt(4) && old[7].empty(),
          "an older saved game finds the monoliths on its map, also under a hero");
    check(lith(2).type == HERO && lith(2).GetHeroId() == 5, "the hero still stands on his monolith");
    who.restore_cell();
    check(lith(2).type == LITH_TWOWAY && lith(2).extraInfo == 0 && lith(3).extraInfo == 1, "and leaves it as it was");
    placeLiths(5);
    lith(0).extraInfo = 0;
    lith(1).extraInfo = 1;
    lith(5).extraInfo = gpGame->addLith(8, lithAt(5));
    check(lith(5).extraInfo == 2, "a new monolith gets a number of its own");
    who.playerOwner = -1;
    Era::clearLiths();
    loadEmptySurface();
}

// Option 131 appends a town picture even when the same picture is
// already on the map. A visiting hero keeps the underlying town ID.
static void checkTownPictures()
{
    loadEmptySurface();
    NewfullMap& map = gpGame->worldMap;
    gpGame->townPool.resize(1);
    town& city = gpGame->townPool[0];
    city.id = 0;
    city.townType = eTownCastle;
    city.mapX = city.mapY = 4;
    city.mapZ = 0;
    city.playerOwner = -1;
    city.garrisonHero = city.occupyingHero = eHeroNone;
    city.clearBuildings();
    city.mark(HALL_VILLAGE_ID);
    CObjectType shape = triggerShape(TOWN, eTownCastle, 1);
    shape.ImageName = gTownSpriteNames[eTownCastle];
    map.ObjectTypes.push_back(shape);
    map.Sprites.push_back(ResourceManager::GetSprite(shape.ImageName.c_str()));
    map.Objects.push_back(CObject(4, 4, 0, 0, 0));
    map.PlaceObject(0, true);
    Era::setupTown(city);
    check(map.ObjectTypes.size() == 2 && map.Objects[0].TypeID == 1 &&
          map.ObjectTypes[1].ImageName == shape.ImageName && !city.IsCastle(),
          "a town without a fort receives another copy of its picture");
    city.mark(CASTLE_FORT_ID);
    city.mark(CASTLE_CITADEL_ID);
    city.mark(CASTLE_CASTLE_ID);
    hero& who = freshHero(5, 0);
    who.mapX = city.mapX;
    who.mapY = city.mapY;
    who.mapZ = 0;
    who.obscure_cell();
    Era::setupTown(city);
    const NewmapCell* gate = map.cell(4, 4, 0);
    check(gate->type == HERO && gate->get_map_object() == TOWN && gate->get_map_extraInfo() == 0 &&
          city.occupyingHero == who.id && map.Objects[0].TypeID == 2 &&
          !city.IsCastle() && city.HasBuilding(HALL_VILLAGE_ID, false),
          "resetting the town picture clears all three forts under a visiting hero");
    who.restore_cell();
    who.playerOwner = -1;
    loadEmptySurface();
}

// Option 879 and Mithril, which the released settings have.
static void checkWarehouseOwners()
{
    char* const teams = gpGame->sMapHeader.teamInfo;
    const char team[2] = { teams[0], teams[5] };
    teams[0] = 0;
    teams[5] = 1;
    placeAbyss();
    check(stocked(2), "with Mithril in the game the last warehouse has two bars");
    hero& who = pupil(5, 0);
    const int bars = Era::read(Era::Mithril, 0);
    Headless::silence();
    Era::visitWarehouse(&who, &warehouse(7), true);
    check(Era::read(Era::Mithril, 0) == bars + 2 && Headless::heard("{Warehouse of Mithril}"), "a hero takes the Mithril");

    NewmapCell& ore = warehouse(ORE);
    i32* mine = gpGame->player[0].resources;
    i32* theirs = gpGame->player[5].resources;
    mine[ORE] = theirs[ORE] = 0;
    check(visitCrop(0,type_point(ORE,8,0)) && Era::read(Era::SiteOwner, ore.object_type_index) == 1 &&
          Era::warehouseStock(&ore) == 10, "a visit takes the warehouse and leaves the ore to the visit itself");
    check(Era::flaggedSite(Era::Warehouse) && Era::siteHolder(ore.object_type_index) == 0, "the warehouse shows its owner");
    check(deliverCrops() && mine[ORE] == 10 && !Era::warehouseStock(&ore) && ore.PlayerKnowsCell(0),
          "the owner gets the ore of a new week");
    check(deliverCrops() && mine[ORE] == 10, "but only once");
    check(visitCrop(5,type_point(ORE,8,0)) && Era::read(Era::SiteOwner, ore.object_type_index) == 6,
          "an enemy takes the warehouse over");
    Era::refillAbyss(&ore);
    check(deliverCrops() && theirs[ORE] == 10 && mine[ORE] == 10, "and gets the next ore");
    NewmapCell& bank = warehouse(7);
    check(visitCrop(5,type_point(7,8,0)), "a warehouse of Mithril also uses its own visit");
    Era::refillAbyss(&bank);
    const int before = Era::read(Era::Mithril, 5);
    check(deliverCrops() && Era::read(Era::Mithril, 5) == before + 2, "the owner gets Mithril too");
    Era::store(Era::SiteOwner, ore.object_type_index, 0);
    Era::store(Era::SiteOwner, bank.object_type_index, 0);
    teams[0] = team[0];
    teams[5] = team[1];
    who.playerOwner = -1;
    Headless::silence();
    loadEmptySurface();
}
}

static void checkWarehouseOwners()
{
    Maps::checkMithrilPile(true);
    Maps::checkTownPictures();
    Maps::checkWarehouseOwners();
}

static void checkMaps()
{
    Maps::checkSizes();
    Maps::checkVersions();
    Maps::checkBoxes();
    Maps::checkObjectIndices();
    Maps::checkMapLabels();
    Maps::checkObjectBounds();
    Maps::checkRefugeeCamp();
    Maps::checkHeroSight();
    Maps::checkStartingDwellings();
    Maps::checkMessengerDwelling();
    Maps::checkSetupPools();
    Maps::checkPlacedBank();
    Maps::checkMapArtifacts();
    Maps::checkPlacedMithril();
    Maps::checkMithrilPile(false);
    Maps::checkHeroEquipment();
    Maps::checkPoolCounts();
    Maps::checkBoats();
    Maps::checkObelisks();
    Maps::checkHuts();
    Maps::checkOccupiedGuard();
    Maps::checkQuestRows();
    Maps::checkEmissaries();
    Maps::checkAbyss();
    Maps::checkForest();
    Maps::checkLiths();
}
