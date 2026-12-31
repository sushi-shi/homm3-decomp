// Names of the objects on the map while Alt is held, as the class AdventureMapHints of
// "Gameplay_GameplayEnhancementPlugin.era" (0x100026B0 to 0x10005000) draws them.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "advmgr.h"
#include "font.h"
#include "findpath.h"
#include "inputmgr.h"
#include "message.h"
#include "hero.h"
#include "kb.h"
#include "kbwin.h"
#include "mapcell.h"
#include "misc.h"
#include "resourcedisplay.h"
#include "text.h"
#include "textresource.h"
#include "bitmap16.h"
#include "winmgr.h"
#include "era.h"
#include "era_rules.h"
#include "era_ini.h"
#include "era_language.h"
#include "era_map_names.h"
#include "era_profile.h"
#include "era_repairs.h"
#include "era_window.h"
#include "bridge.h"
#include "state.h"
#include "Platform/Input.h"
#include <stdio.h>
#include <string.h>
#include <set>
#include <string>
#include <vector>

namespace Era {
namespace {
enum {
    Kinds = 232,
    FrameColor = 0xbca7,
    Shadow = 3
};

// The file has the key by its number in Windows, as the original's file has.
enum WindowsKey { AnyShift = 16, AnyControl = 17, AnyAlt = 18, FirstWindowsKey = 1, LastWindowsKey = 255 };

// Whether such a key is down.
bool held(int code)
{
    switch (code) {
    case AnyShift: return platform::isModifierDown(platform::modifierShift);
    case AnyControl: return platform::isModifierDown(platform::modifierControl);
    case AnyAlt: return platform::isModifierDown(platform::modifierAlt);
    }
    static const struct { int first; const unsigned char keys[27]; } rows[] = {
        { 8, { platform::keyBackspace, platform::keyTab, 0, 0, 0, platform::keyEnter } },
        { 20, { platform::keyCapsLock, 0, 0, 0, 0, 0, 0, platform::keyEscape } },
        { 32, { platform::keySpace, platform::keyPageUp, platform::keyPageDown, platform::keyEnd, platform::keyHome,
                platform::keyLeft, platform::keyUp, platform::keyRight, platform::keyDown } },
        { 45, { platform::keyInsert, platform::keyDelete } },
        { '0', { platform::key0, platform::key1, platform::key2, platform::key3, platform::key4, platform::key5,
                 platform::key6, platform::key7, platform::key8, platform::key9 } },
        { 'A', { platform::keyA, platform::keyB, platform::keyC, platform::keyD, platform::keyE, platform::keyF,
                 platform::keyG, platform::keyH, platform::keyI, platform::keyJ, platform::keyK, platform::keyL,
                 platform::keyM, platform::keyN, platform::keyO, platform::keyP, platform::keyQ, platform::keyR,
                 platform::keyS, platform::keyT, platform::keyU, platform::keyV, platform::keyW, platform::keyX,
                 platform::keyY, platform::keyZ } },
        // The keypad's digits, then its signs and F1 to F12.
        { 96, { platform::keyInsert, platform::keyEnd, platform::keyDown, platform::keyPageDown, platform::keyLeft,
                platform::keyKeypad5, platform::keyRight, platform::keyHome, platform::keyUp, platform::keyPageUp,
                platform::keyKeypadMultiply, platform::keyKeypadPlus, 0, platform::keyKeypadMinus, platform::keyDelete,
                platform::keySlash } },
        { 112, { platform::keyF1, platform::keyF2, platform::keyF3, platform::keyF4, platform::keyF5, platform::keyF6,
                 platform::keyF7, platform::keyF8, platform::keyF9, platform::keyF10, platform::keyF11,
                 platform::keyF12 } },
        { 144, { platform::keyNumLock, platform::keyScrollLock } },
        // Shift, Ctrl and Alt on either side.
        { 160, { platform::keyLeftShift, platform::keyRightShift, platform::keyControl, platform::keyControl,
                 platform::keyAlt, platform::keyAlt } },
        { 186, { platform::keySemicolon, platform::keyEquals, platform::keyComma, platform::keyMinus,
                 platform::keyPeriod, platform::keySlash, platform::keyGrave } },
        { 219, { platform::keyLeftBracket, platform::keyBackslash, platform::keyRightBracket,
                 platform::keyApostrophe } },
        { 226, { platform::keyExtraBackslash } }
    };
    for (const auto& row : rows) {
        const int place = code - row.first;
        if (place >= 0 && place < int(sizeof(row.keys)) && row.keys[place])
            return platform::isKeyDown(static_cast<platform::Key>(row.keys[place]));
    }
    return false;
}

// "Runtime/gem_AdventureMapHints.ini" of the original, in the player's folder: which objects
// carry a name, by their number, and the key.
const char g_settingsFile[] = ".\\gem_AdventureMapHints.ini";

struct Settings {
    bool named[Kinds];
    int key;

    Settings()
    {
        static const unsigned char byDefault[] = {
            ARENA, ARTIFACT, BLACK_BOX, BLACK_MARKET, BOAT, BORDER_GUARD, BORDER_TENT, BUOY, CAMPFIRE, CARTOGRAPHER,
            CLOVER_FIELD, CREATURE_BANK, CREATURE_GENERATOR_1, CREATURE_GENERATOR_4, DEAD_GUY, DEFENSE_TOWER,
            DERELICT_SHIP, DRAGON_CITY, FLOTSAM, FOUNTAIN_OF_FORTUNE, GARDEN_OF_REVELATION, HILL_FORT, LIBRARY,
            LIGHTHOUSE, LITH_ONEWAY_ENTRANCE, LITH_ONEWAY_EXIT, LITH_TWOWAY, MAGIC_SCHOOL, MAGIC_SPRING, MAGIC_WELL,
            MERC_CAMP, MERMAID, MINE, MONSTER, MYSTICAL_GARDEN, OBELISK, OBSERVATORY, PILLAR_OF_FIRE, POWER_SCHOOL,
            PYRAMID, RALLY_FLAG, RESOURCE, SCHOLAR, SEA_CHEST, SEER, SEPULCHER, SHIPWRECK, SHIPWRECK_SURVIVOR,
            SHIPYARD, SHRINE1, SHRINE2, SHRINE3, SIREN, SPELL_SCROLL, STABLES, TAVERN, TRAINING_GROUNDS,
            TREASURE_CHEST, TREE_OF_KNOWLEDGE, UNIVERSITY, WAGON, WAR_MACHINE_FACTORY, WAR_SCHOOL, WARRIOR_TOMB,
            WATER_WHEEL, WINDMILL, WITCH_HUT, TERRAIN_RIVER_4, TERRAIN_ROAD_1, TERRAIN_ROAD_2, TERRAIN_ROAD_3,
            BORDER_GATE, QUEST_GUARD
        };
        int i;
        for (i = 0; i < Kinds; ++i)
            named[i] = false;
        for (i = 0; i < sizeof(byDefault); ++i)
            named[byDefault[i]] = true;
        key = AnyAlt;

        const IniFile file(g_settingsFile);
        if (!file.found()) {
            write();
            return;
        }
        for (i = 0; i < Kinds; ++i)
            named[i] = file.number("StaticHintsDrawByType", numberText(i), named[i]) != 0;
        const int chosen = file.number("ControlSettings", "KeyCode", AnyAlt);
        if (chosen >= FirstWindowsKey && chosen <= LastWindowsKey)
            key = chosen;
    }

    void write() const
    {
        std::string text = "[StaticHintsDrawByType]\n";
        for (int i = 0; i < Kinds; ++i)
            text += numberText(i) + "=" + numberText(named[i]) + "\n";
        text += "[ControlSettings]\nKeyCode=" + numberText(key) + "\n";
        if (!replaceFile(g_settingsFile, text))
            report("The settings for the names on the map cannot be written to gem_AdventureMapHints.ini");
    }
};

const Settings& settings()
{
    static const Settings all;
    return all;
}

// A name on the screen with its shadow, and the column of the map it belongs to.
struct Shown {
    int left;
    int top;
    int right;
    int bottom;
    int x;
};

std::vector<Shown> s_shown;
std::set<int> s_named;
bool s_drawing;
bool s_naming;
bool s_showPath;
int s_player;

bool named(int kind) { return unsigned(kind) < Kinds && settings().named[kind]; }

const CObjectType* kindOf(int object)
{
    const NewfullMap& map = gpGame->worldMap;
    if (unsigned(object) >= map.Objects.size() || map.Objects[object].TypeID >= map.ObjectTypes.size())
        return NULL;
    return &map.ObjectTypes[map.Objects[object].TypeID];
}

// The width of an object in squares, up to the last column with a picture, a barrier or
// the entrance.
int columns(const NewmapCell& cell)
{
    const CObjectType* kind = kindOf(static_cast<unsigned short>(cell.object_type_index));
    if (!kind)
        return 1;
    const int width = min(int(kind->Width), int(OBJECT_MASK_WIDTH));
    const int height = min(int(kind->Height), int(OBJECT_MASK_HEIGHT));
    int last = -1;
    for (int x = 0; x < width; ++x)
        for (int y = 0; y < height; ++y) {
            const unsigned at = CObjectType::_getBitPos(x, y);
            if (kind->PlacementMask[at] || !kind->PassableMask[at] || kind->TriggerMask[at])
                last = x;
        }
    return last < 0 ? width : last + 1;
}

// The text of the line below the map, without the remarks on what an object does in
// general, and in several lines:
//
//     Arena               {a horde}
//     (Not Visited)       Pikemen
std::string textOf(NewmapCell& cell, int x, int y, int z)
{
    TTextResource& texts = const_cast<TTextResource&>(*GameText);
    if (s_naming || texts.GetNumberOfStrings() <= GENERAL_TEXT_UNVISITED_OBJECT)
        return "";
    unsigned char known[MaxInfoFlags];
    mapNameInfo(known, s_player);
    // WriteRollover copies the visit state into fixed-size buffers. Pass through
    // short marks and expand the chosen translation on the complete label.
    char seen[] = "\x1fV\x1f", unseen[] = "\x1fU\x1f";
    const std::string line = gText;

    s_naming = true;
    gpGame->ExchangeInfoFlags(known);
    char* const visited = texts.ExchangeText(GENERAL_TEXT_VISITED_OBJECT, seen);
    char* const unvisited = texts.ExchangeText(GENERAL_TEXT_UNVISITED_OBJECT, unseen);
    gpAdvManager->WriteRollover(&cell, x, y, type_point(x, y, z));
    texts.ExchangeText(GENERAL_TEXT_VISITED_OBJECT, visited);
    texts.ExchangeText(GENERAL_TEXT_UNVISITED_OBJECT, unvisited);
    gpGame->ExchangeInfoFlags(known);
    s_naming = false;

    std::string result = gText;
    strcpy(gText, line.c_str());
    const size_t knownAt = result.find(seen), unknownAt = result.find(unseen);
    if (knownAt != std::string::npos)
        result.replace(knownAt, sizeof(seen) - 1, mapHint(VisitedHint, visited));
    else if (unknownAt != std::string::npos)
        result.replace(unknownAt, sizeof(unseen) - 1, mapHint(UnvisitedHint, unvisited));
    return result;
}

// The middle of what the player sees of an object: of its squares with a picture that are
// revealed, each as large as the window of the map leaves it.
//
//     +---+---+---+
//     | . | # | # |   x, y: the square of the map at the left and upper corner,
//     +---+---+---+   left, top: where it stands on the screen
//     | # | # | # |
//     +---+---+---+
bool middleOf(const CObjectType& kind, int x, int y, int z, int left, int top, int& midX, int& midY)
{
    int area = 0;
    int sumX = 0;
    int sumY = 0;
    for (int row = 0; row < kind.Height; ++row)
        for (int column = 0; column < kind.Width; ++column) {
            const int x0 = max(left + column * ADV_TILE_SIZE, int(ADVENTURE_VIEW_LEFT));
            const int y0 = max(top + row * ADV_TILE_SIZE, int(ADVENTURE_VIEW_TOP));
            const int x1 = min(left + column * ADV_TILE_SIZE + ADV_TILE_SIZE, int(gScreen.mapViewRight));
            const int y1 = min(top + row * ADV_TILE_SIZE + ADV_TILE_SIZE, int(gScreen.mapViewBottom));
            const unsigned fromRight = kind.Width - column - 1;
            const unsigned fromBottom = kind.Height - row - 1;
            if (x0 >= x1 || y0 >= y1 || fromRight >= OBJECT_MASK_WIDTH || fromBottom >= OBJECT_MASK_HEIGHT ||
                unsigned(x + column) >= MAP_WIDTH || unsigned(y + row) >= MAP_HEIGHT ||
                !kind.PlacementMask[CObjectType::_getBitPos(fromRight, fromBottom)] ||
                !(::GetMapExtra(x + column, y + row, z) & 1 << s_player))
                continue;
            const int part = (x1 - x0) * (y1 - y0);
            area += part;
            sumX += (x0 + x1 - 1) * part;
            sumY += (y0 + y1 - 1) * part;
        }
    if (!area)
        return false;
    midX = sumX / (area * 2);
    midY = sumY / (area * 2);
    return true;
}

// Draws the name of the object with its entrance in this square. Without "middle" it
// stands above the square.
//
//     +------------+
//     |   Arena    |#
//     +------------+#
//      ##############   the shadow
void drawName(NewmapCell& cell, int x, int y, int z, int left, int top, int object, const int* middle)
{
    if (!named(cell.type) || !reserveMapName(cell, object, x, y, z))
        return;
    std::string text = textOf(cell, x, y, z);
    if (text.empty() || !tinyFont)
        return;
    int width = tinyFont->LongestLineWidth(text.c_str());
    const int widest = (columns(cell) + 1) * ADV_TILE_SIZE;
    if (widest < width) {
        std::vector<std::string> lines;
        tinyFont->wrap_text(text.c_str(), widest, lines);
        text = "";
        for (int i = 0; i < lines.size(); ++i)
            text += lines[i] + "\n";
        if (!text.empty())
            text.resize(text.size() - 1);
        width = tinyFont->LongestLineWidth(text.c_str());
    }
    const int boxWidth = width + 4;
    const int boxHeight = (tinyFont->fs.height + 1) * tinyFont->LineLength(text.c_str(), width) + 2;
    Bitmap16Bit box(boxWidth, boxHeight);
    box.FillRect(0, 0, boxWidth, boxHeight, 0);
    tinyFont->DrawBoundedString(text.c_str(), &box, 2, 0, width, boxHeight, font::PRIMARY,
                                font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
    box.FrameRect(0, 0, boxWidth, boxHeight, FrameColor);

    // The height above an object that fills one square, from the settings of the plugin.
    int above = 0;
    switch (cell.type) {
    case HERO:
        above = 38;
        break;
    case ARTIFACT:
    case BLACK_BOX:
    case RESOURCE:
    case SPELL_SCROLL:
    case TREASURE_CHEST:
        above = 16;
        break;
    default:
        break;
    }
    int boxLeft = left - ((width - 28) >> 1);
    int boxTop = top - boxHeight + above;
    if (middle) {
        boxLeft = middle[0] - boxWidth / 2;
        boxTop = middle[1] - boxHeight / 2;
    }
    // Beside the name of an object further left it moves by 8 pixels.
    for (int i = 0; i < s_shown.size(); ++i) {
        const Shown& other = s_shown[i];
        if (other.x < x && boxLeft < other.right && other.left < boxLeft + boxWidth + Shadow &&
            boxTop < other.bottom && other.top < boxTop + boxHeight + Shadow) {
            boxTop += ((x + y) & 1) * 16 - 8;
            break;
        }
    }
    if (middle) {
        boxLeft = min(boxLeft, max(int(ADVENTURE_VIEW_LEFT), int(gScreen.mapViewRight) - boxWidth - Shadow));
        boxTop = min(boxTop, max(int(ADVENTURE_VIEW_TOP), int(gScreen.mapViewBottom) - boxHeight - Shadow));
    }

    Shown now;
    now.x = x;
    now.left = max(boxLeft, int(ADVENTURE_VIEW_LEFT));
    now.top = max(boxTop, int(ADVENTURE_VIEW_TOP));
    const int seenWidth = min(boxWidth - (now.left - boxLeft), int(gScreen.mapViewRight) - now.left);
    const int seenHeight = min(boxHeight - (now.top - boxTop), int(gScreen.mapViewBottom) - now.top);
    if (seenWidth <= 0 || seenHeight <= 0)
        return;
    Bitmap16Bit* screen = gpWindowManager->screenBitmap;
    box.Draw(now.left - boxLeft, now.top - boxTop, seenWidth, seenHeight, screen, now.left, now.top, true);
    now.right = now.left + seenWidth;
    now.bottom = now.top + seenHeight;
    const int beside = min(int(gScreen.mapViewRight) - now.right, int(Shadow));
    const int below = min(int(gScreen.mapViewBottom) - now.bottom, int(Shadow));
    screen->Darken(now.right, now.top, beside, seenHeight + below);
    screen->Darken(now.left, now.bottom, seenWidth, below);
    now.right += beside;
    now.bottom += below;
    s_shown.push_back(now);
}
}

bool namingMap() { return s_naming; }

// A human can view the map during another player's turn. Read both the
// general remark and the particular spell, skill or price for that viewer.
int mapInfoPlayer() { return s_naming ? s_player : InformedPlayer(); }

void mapNameInfo(unsigned char* flags, int player)
{
    for (int i = 0; i < MaxInfoFlags; ++i) {
        const bool kept = i == WitchHutInfo || i == TreeOfKnowledgeInfo ||
                          i == Shrine1Info || i == Shrine2Info || i == Shrine3Info;
        flags[i] = kept && gpGame->GetInfoFlag(GlobalInfoFlags(i), player) ? 1 << player : 0;
    }
}

bool reserveMapName(const NewmapCell& cell, int object, int x, int y, int z)
{
    // An occupant shares the index of the site beneath it, or ffff on
    // empty ground. Keep those labels separate from fixed object IDs.
    if (cell.type == HERO || cell.type == BOAT || unsigned(object) >= TMapObjectIndex::absent)
        object = TMapObjectIndex::absent + tile(type_point(x, y, z));
    return s_named.insert(object).second;
}

// GEM 0x10004B7C..0x10004C40 reads all three forms again on a language change.
std::string mapHint(MapHint hint, const char* text, const char* other)
{
    const char* key = hint == MonsterHint ? "creature_format" :
                      hint == VisitedHint ? "visited_format" : "not_visited_format";
    const char* form = findModText(std::string("gem_plugin.adventure_hints.") + key);
    if (!form)
        form = hint == MonsterHint ? "{%s}\n{~r}%s}" :
               hint == VisitedHint ? "{~LightGreen}\n%s}" : "{~Orange}\n%s}";
    return richText(fillText(form, text, other));
}

void addSteps(char* text, int size, int id)
{
    const hero* who = setting(World::SettingMovementHint) ? gpGame->GetHero(THeroID(id)) : NULL;
    if (!who || who->playerOwner != gpGame->GetLocalPlayerGamePos())
        return;
    // GEM 0x10004639 supplies the leading space and punctuation in the language file.
    const char* form = findModText("gem_plugin.adventure_map_dlg.pathfinder_hints.movepoints_left");
    const std::string steps = fillText(form ? form : " ({Movement Points:} %d / %d)",
                                       numberText(who->currMobility), numberText(who->maxMobility));
    if (int(strlen(text) + steps.size()) < size)
        strcat(text, steps.c_str());
}

// GEM 0x10004500. Alt press and release refresh the last square even
// without mouse movement. System keys can also change between messages.
bool changePathHint(const message& msg, bool typing, const type_point& where)
{
    const bool key = (msg.id == MESSAGE_KEY_DOWN || msg.id == MESSAGE_KEY_UP) && msg.codeX == KEYCODE_ALT;
    const bool pressed = key ? msg.id == MESSAGE_KEY_DOWN : platform::isModifierDown(platform::modifierAlt);
    const bool before = s_showPath;
    s_showPath = !typing && pressed;
    // ProcessWaitingHover remembers the square even in the shroud. Alt
    // must change state there without asking for the route or object text.
    if (typing || (!key && before == s_showPath) || !mapExtra ||
        !where.is_valid() || unsigned(where.z) >= gpGame->GetNumMapLevels())
        return false;
    const int viewer = gpGame->GetLocalPlayerGamePos();
    return unsigned(viewer) < kNumPlayers && (GetMapExtra(where) & (1 << viewer)) != 0;
}

// 0x100042D0, 0x10004750. This is the text below the map. The Alt and
// right-click popup has separate formats and rules in gem_scripts.erm.
bool pathHint(advManager& map)
{
    if (!s_showPath || !mapHints() || !gpSearchArray || !gpCurPlayer)
        return false;
    const type_point where = map.last_map_hover;
    if (!where.is_valid() || unsigned(where.z) >= gpGame->GetNumMapLevels())
        return false;
    const THeroID selected = gpGame->GetLocalPlayer()->currHero;
    if (unsigned(selected) >= kNumHeroes)
        return false;
    const hero* who = gpGame->GetHero(selected);
    if (who->mapX == where.x && who->mapY == where.y && who->mapZ == where.z)
        return false;
    const char* key = "cannot_reach";
    int cost = 0;
    if (who->mapZ == where.z) {
        map.SeedTo(where);
        const pathCell* dest = gpSearchArray->get_cell(where, false);
        if (!dest)
            return false;
        if (dest->visited) {
            cost = dest->cost;
            key = cost <= who->currMobility && gpCurPlayer->IsLocalHuman() ? "enough" : "not_enough";
        }
    }
    const char* form = findModText(std::string("gem_plugin.adventure_map_dlg.pathfinder_hints.") + key);
    if (!form)
        return false;
    const std::string line = fillText(form, who->get_name(), numberText(cost), numberText(who->currMobility - cost));
    if (line.size() >= sizeof(gText))
        return false;
    strcpy(gText, line.c_str());
    return true;
}

// GEM 0x1000BFC0. Unlike the abbreviated bar, the hover line uses
// DecorateInt even for millions and follows the local player.
bool resourceHint(int id)
{
    if (!mapHints())
        return false;
    int slot;
    if (id >= TResourceDisplay::WOOD_ID && id <= TResourceDisplay::GOLD_ID)
        slot = id - TResourceDisplay::WOOD_ID;
    else if (id >= TResourceDisplay::WOOD_ICON_ID && id <= TResourceDisplay::GOLD_ICON_ID)
        slot = id - TResourceDisplay::WOOD_ICON_ID;
    else if (id == TResourceDisplay::MITHRIL_ID || id == TResourceDisplay::MITHRIL_ICON_ID)
        slot = NUM_RESOURCES;
    else
        return false;
    const int player = gpGame->GetLocalPlayerGamePos();
    if (unsigned(player) >= kNumPlayers || !gResourceNames[slot])
        return false;
    const int value = slot == NUM_RESOURCES ? read(Mithril, player) : gpGame->player[player].resources[slot];
    std::string amount = numberText(value);
    if (unsigned(value) >= 10000) {
        const char* separator = findModText("era.locale.thousand_separator");
        for (int i = int(amount.size()) - 3; i > (value < 0 ? 1 : 0); i -= 3)
            amount.insert(i, separator ? separator : " ");
    }
    const std::string line = std::string("{") + gResourceNames[slot] + "}: " + amount;
    if (line.size() >= sizeof(gText))
        return false;
    strcpy(gText, line.c_str());
    return true;
}

// 0x100033F0, before the objects of the map are drawn.
void beginNames()
{
    s_shown.clear();
    s_named.clear();
    s_drawing = setting(World::SettingMapLabels) && !gbAllBlack && held(settings().key);
    s_player = gpGame->GetLocalPlayerGamePos();
}

// 0x100036A0, after each square of the shroud. Each object gets its name at the first of its
// squares, and the shroud further right and below covers it.
void drawNames(int x, int y, int z, int left, int top)
{
    if (!s_drawing || unsigned(x) >= MAP_WIDTH || unsigned(y) >= MAP_HEIGHT ||
        !(::GetMapExtra(x, y, z) & 1 << s_player))
        return;
    NewmapCell* const cell = gpGame->worldMap.cell(x, y, z);
    bool found = false;
    for (int i = 0; i < cell->ObjectCellList.size(); ++i) {
        const NewmapCell::TObjectCell& part = cell->ObjectCellList[i];
        const int object = part.ObjectIndex;
        const CObjectType* kind = kindOf(object);
        const unsigned fromRight = part.CellX & 15;
        const unsigned fromBottom = part.CellY & 15;
        if (!kind || !named(kind->Type) || fromRight >= OBJECT_MASK_WIDTH || fromBottom >= OBJECT_MASK_HEIGHT ||
            fromRight >= kind->Width || fromBottom >= kind->Height ||
            !kind->PlacementMask[CObjectType::_getBitPos(fromRight, fromBottom)])
            continue;
        if (object == cell->object_type_index && kind->Type == cell->type)
            found = true;
        if (s_named.find(object) != s_named.end())
            continue;
        int gateX = -1;
        int gateY = -1;
        gpGame->worldMap.Objects[object].FindTrigger(gateX, gateY);
        if (unsigned(gateX) >= MAP_WIDTH || unsigned(gateY) >= MAP_HEIGHT)
            continue;
        const int gateZ = gpGame->worldMap.Objects[object].z;
        NewmapCell* const gate = gpGame->worldMap.cell(gateX, gateY, gateZ);
        if (!gate->is_trigger || !named(gate->type) || gate->type != kind->Type)
            continue;
        const int gateLeft = left + (gateX - x) * ADV_TILE_SIZE;
        const int gateTop = top + (gateY - y) * ADV_TILE_SIZE;
        if (kind->Type == HERO || kind->Type == MONSTER || kind->Type == BOAT) {
            drawName(*gate, gateX, gateY, z, gateLeft, gateTop, object, NULL);
            continue;
        }
        const int fromLeft = kind->Width - fromRight - 1;
        const int fromTop = kind->Height - fromBottom - 1;
        int middle[2];
        if (!middleOf(*kind, x - fromLeft, y - fromTop, z, left - fromLeft * ADV_TILE_SIZE,
                      top + ADVENTURE_VIEW_TOP - fromTop * ADV_TILE_SIZE, middle[0], middle[1]))
            continue;
        middle[1] -= 8;
        drawName(*gate, gateX, gateY, z, gateLeft, gateTop, object, middle);
    }
    if (!found && cell->is_trigger)
        drawName(*cell, x, y, z, left, top, cell->object_type_index, NULL);
}
}
