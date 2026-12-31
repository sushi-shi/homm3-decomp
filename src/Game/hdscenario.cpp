#include "platform.h"

#include "hdscenario.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <algorithm>

#include "Platform/Folder.h"
#include "Platform/OpenFile.h"
#include "Platform/Random.h"
#include "Platform/Time.h"
#include "advmgr_popup.h"
#include "bitmap816.h"
#include "border.h"
#include "button.h"
#include "canvas.h"
#include "dialogbox.h"
#include "difficulty.h"
#include "font.h"
#include "gamefolders.h"
#include "hdoptions.h"
#include "hdtext.h"
#include "iconwdgt.h"
#include "includes.h"
#include "inputmgr.h"
#include "kb.h"
#include "mapformat.h"
#include "message.h"
#include "prefs.h"
#include "resourcemanager.h"
#include "rmg_request.h"
#include "screengeometry.h"
#include "singleselectionpopups.h"
#include "slider.h"
#include "terrain_type.h"
#include "text.h"
#include "text_compare.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"

bool HDScenarioExtensions()
{
    return gHDOptions.active && (kHDScenarioWindowExtensions & HD_SCENARIO_CHOICES) != 0;
}

namespace {

// Weak, normal and strong are numbered from 0.
const i32 kStrongMonsters = RMG_MONSTER_STRENGTH_COUNT - 1;

// In EScenarioSetting's order.
const i32 kScenarioSettingDefaults[SCENARIO_SETTING_COUNT] = {
    GAME_DIFFICULTY_EXPERT, MAP_DIMENSION_MEDIUM, MAP_LEVELS_WITH_UNDERGROUND,
    2, 0, // human and computer players
    RMG_WATER_NONE, kStrongMonsters, GAME_TEMPLATE_INDEX,
    0, 0, 0, // never read
    true, true, true // dirt, gravel and cobblestone roads
};

} // namespace

i32 ScenarioSettingDefault(EScenarioSetting setting)
{
    return kScenarioSettingDefaults[setting];
}

i32 ScenarioSetting(EScenarioSetting setting)
{
    const std::vector<i32>& values = gHDOptions.scenarioSettings;
    if (setting < static_cast<i32>(values.size()))
        return values[setting];
    return kScenarioSettingDefaults[setting];
}

i32 RememberedDifficulty()
{
    const i32 difficulty = ScenarioSetting(SCENARIO_SETTING_DIFFICULTY);
    if (difficulty < 0 || difficulty >= GAME_DIFFICULTY_COUNT)
        return kScenarioSettingDefaults[SCENARIO_SETTING_DIFFICULTY];
    return difficulty;
}

// ---------------------------------------------------------------------
// Templates

namespace {

// The columns of rmg.txt read here (the generator's ERmgTemplateColumn):
// a template's first row has its name and size range, and a zone row
// marks a human start with an 'x'. Three header rows come first.
enum {
    TEMPLATE_FIRST_ROW = 3,
    TEMPLATE_COLUMN_NAME = 0,
    TEMPLATE_COLUMN_MINIMUM_SIZE = 1,
    TEMPLATE_COLUMN_MAXIMUM_SIZE = 2,
    TEMPLATE_COLUMN_HUMAN_START = 4
};

// The sizes the window offers with their names, from the smallest. The
// larger ones are there with the mods only.
struct TMapSizeName {
    i32 units;
    const char* name;
    bool larger;
};
const TMapSizeName kMapSizes[] = {
    { RANDOM_MAP_UNITS_S, "S", false }, { RANDOM_MAP_UNITS_S_U, "S+U", false },
    { RANDOM_MAP_UNITS_M, "M", false }, { RANDOM_MAP_UNITS_M_U, "M+U", false },
    { RANDOM_MAP_UNITS_L, "L", false }, { RANDOM_MAP_UNITS_XL, "XL", false },
    { RANDOM_MAP_UNITS_L_U, "L+U", false }, { RANDOM_MAP_UNITS_H, "H", true },
    { RANDOM_MAP_UNITS_XL_U, "XL+U", false }, { RANDOM_MAP_UNITS_XH, "XH", true },
    { RANDOM_MAP_UNITS_G, "G", true }, { RANDOM_MAP_UNITS_H_U, "H+U", true },
    { RANDOM_MAP_UNITS_XH_U, "XH+U", true }, { RANDOM_MAP_UNITS_G_U, "G+U", true }
};
const i32 kMapSizeCount = sizeof(kMapSizes) / sizeof(kMapSizes[0]);
bool g_offersLargerMaps = false;

bool OffersSize(const TMapSizeName& size)
{
    return g_offersLargerMaps || !size.larger;
}

// What a file of templates allows, as written.
struct TTemplateLimits {
    bool read;
    i32 players;
    i32 minimumSize;
    i32 maximumSize;
};

std::vector<TRandomMapTemplate> g_templates;
std::vector<TTemplateLimits> g_templateLimits;
bool g_templatesListed = false;

bool LessByName(const TRandomMapTemplate& a, const TRandomMapTemplate& b)
{
    return compareIgnoringCase(a.name.c_str(), b.name.c_str()) < 0;
}

bool IsHotATemplate(const std::string& name)
{
    static const char prefix[] = "{[hota]}";
    return compareIgnoringCase(name.c_str(), prefix, sizeof(prefix) - 1) == 0;
}

void ListTemplates()
{
    g_templatesListed = true;
    TRandomMapTemplate own;
    own.name = HDText("DefaultTemplateName", "Default");
    g_templates.push_back(own);
    if (!gHDOptions.active)
        return;

    const std::string folder = gHDOptions.DataPath("Templates");
    std::vector<TRandomMapTemplate> found;
    platform::FoundFile item;
    const intptr_t search = platform::findFirst((folder + "\\*").c_str(), &item);
    if (search != -1) {
        do {
            if (!item.directory || item.name[0] == '.')
                continue;
            TRandomMapTemplate entry;
            entry.name = item.name;
            entry.file = folder + "\\" + item.name + "\\rmg.txt";
            if (platform::fileExists(entry.file.c_str()))
                found.push_back(entry);
        } while (platform::findNext(search, &item));
        platform::closeFind(search);
    }
    std::sort(found.begin(), found.end(), LessByName);
    g_templates.insert(g_templates.end(), found.begin(), found.end());

    // HotA's own templates come right after the game's, each one found
    // put before those already moved.
    for (size_t i = GAME_TEMPLATE_INDEX + 2; i < g_templates.size(); ++i) {
        if (IsHotATemplate(g_templates[i].name)) {
            TRandomMapTemplate moved = g_templates[i];
            g_templates.erase(g_templates.begin() + i);
            g_templates.insert(g_templates.begin() + (GAME_TEMPLATE_INDEX + 1), moved);
        }
    }
}

// The templates' limits: the smallest minimum and the largest maximum
// size of all templates in the file, and the most human starts any of
// them has.
TTemplateLimits ReadTemplateLimits(const TRandomMapTemplate& entry)
{
    const i32 aboveEverySize = 144;
    TTemplateLimits limits;
    limits.read = true;
    limits.players = 0;
    limits.minimumSize = aboveEverySize;
    limits.maximumSize = 0;

    TSpreadsheetResource* sheet = NULL;
    if (!entry.file.empty())
        sheet = ResourceManager::GetSpreadsheetFile(entry.file.c_str());
    if (!sheet)
        sheet = ResourceManager::GetSpreadsheet("rmg.txt");
    if (!sheet)
        return limits;

    i32 humans = 0;
    for (i32 row = TEMPLATE_FIRST_ROW; row < sheet->GetNumberOfRows(); ++row) {
        const TSpreadsheetResource::TStringVector& values = sheet->GetRow(row);
        if (values.size() > TEMPLATE_COLUMN_MAXIMUM_SIZE
                && values[TEMPLATE_COLUMN_NAME] && values[TEMPLATE_COLUMN_NAME][0]
                && !isspace(static_cast<u8>(values[TEMPLATE_COLUMN_NAME][0]))) {
            limits.minimumSize = min(limits.minimumSize,
                atoi(values[TEMPLATE_COLUMN_MINIMUM_SIZE]));
            limits.maximumSize = max(limits.maximumSize,
                atoi(values[TEMPLATE_COLUMN_MAXIMUM_SIZE]));
            humans = 0;
        }
        if (values.size() > TEMPLATE_COLUMN_HUMAN_START
                && values[TEMPLATE_COLUMN_HUMAN_START]
                && tolower(static_cast<u8>(values[TEMPLATE_COLUMN_HUMAN_START][0])) == 'x') {
            ++humans;
            limits.players = max(limits.players, humans);
        }
    }
    ResourceManager::Dispose(sheet);
    return limits;
}

const TTemplateLimits& TemplateLimits(i32 index)
{
    if (g_templateLimits.size() != g_templates.size()) {
        TTemplateLimits unread;
        unread.read = false;
        g_templateLimits.assign(g_templates.size(), unread);
    }
    if (!g_templateLimits[index].read)
        g_templateLimits[index] = ReadTemplateLimits(g_templates[index]);
    return g_templateLimits[index];
}

const char* MapSizeName(i32 units, char* buffer)
{
    for (i32 i = 0; i < kMapSizeCount; ++i) {
        if (kMapSizes[i].units == units)
            return kMapSizes[i].name;
    }
    sprintf(buffer, "%d", units);
    return buffer;
}

} // namespace

const std::vector<TRandomMapTemplate>& RandomMapTemplates()
{
    if (!g_templatesListed)
        ListTemplates();
    return g_templates;
}

void OfferLargerRandomMaps(bool offered)
{
    g_offersLargerMaps = offered;
}

// The smallest offered size at least the template's minimum, and the
// largest at most its maximum.
TRandomMapTemplateRange RandomMapTemplateRange(i32 index, bool islands)
{
    TRandomMapTemplateRange range;
    const std::vector<TRandomMapTemplate>& templates = RandomMapTemplates();
    if (index < 0 || index >= static_cast<i32>(templates.size()))
        index = GAME_TEMPLATE_INDEX;
    const TTemplateLimits& limits = TemplateLimits(index);
    i32 minimum = limits.minimumSize;
    i32 maximum = limits.maximumSize;
    if (islands) {
        minimum *= 2;
        maximum *= 2;
    }
    range.players = limits.players;
    range.minimumSize = kMapSizes[kMapSizeCount - 1].units + 1;
    range.maximumSize = 0;
    i32 i;
    for (i = 0; i < kMapSizeCount; ++i) {
        if (OffersSize(kMapSizes[i]) && kMapSizes[i].units >= minimum) {
            range.minimumSize = kMapSizes[i].units;
            break;
        }
    }
    for (i = kMapSizeCount - 1; i >= 0; --i) {
        if (OffersSize(kMapSizes[i]) && kMapSizes[i].units <= maximum) {
            range.maximumSize = kMapSizes[i].units;
            break;
        }
    }
    return range;
}

std::string RandomMapTemplateCaption(i32 index, bool islands)
{
    const std::vector<TRandomMapTemplate>& templates = RandomMapTemplates();
    if (index <= GAME_TEMPLATE_INDEX || index >= static_cast<i32>(templates.size()))
        return templates[GAME_TEMPLATE_INDEX].name;
    const TRandomMapTemplateRange range = RandomMapTemplateRange(index, islands);
    char text[400];
    if (range.maximumSize < range.minimumSize) {
        sprintf(text, "%.300s {{{(%dp; ?)}}}", templates[index].name.c_str(),
                range.players);
    } else {
        char minimumBuffer[16];
        char maximumBuffer[16];
        const char* minimum = MapSizeName(range.minimumSize, minimumBuffer);
        if (range.minimumSize == range.maximumSize) {
            sprintf(text, "%.300s {{{(%dp; %s)}}}", templates[index].name.c_str(),
                    range.players, minimum);
        } else {
            sprintf(text, "%.300s {{{(%dp; %s - %s)}}}", templates[index].name.c_str(),
                    range.players, minimum, MapSizeName(range.maximumSize, maximumBuffer));
        }
    }
    return text;
}

i32 RandomMapSizeUnits(i32 width, i32 levels)
{
    return width * width * levels / (MAP_DIMENSION_SMALL * MAP_DIMENSION_SMALL);
}

// ---------------------------------------------------------------------
// Session choices

TRandomMapChoices& RandomMapChoices()
{
    static TRandomMapChoices choices;
    static bool read = false;
    if (!read) {
        read = true;
        choices.templateIndex = HDScenarioExtensions()
            ? ScenarioSetting(SCENARIO_SETTING_TEMPLATE) : GAME_TEMPLATE_INDEX;
        for (i32 road = 0; road < RANDOM_MAP_ROAD_KINDS; ++road) {
            choices.roads[road] = !HDScenarioExtensions()
                || ScenarioSetting(EScenarioSetting(SCENARIO_SETTING_DIRT_ROADS + road)) != 0;
        }
    }
    return choices;
}

static i32 g_randomMapRoadType = eRoadNone;

void DrawRandomMapRoadType()
{
    const TRandomMapChoices& choices = RandomMapChoices();
    const i32 number = platform::msvcRand();
    i32 allowed[RANDOM_MAP_ROAD_KINDS];
    i32 count = 0;
    for (i32 road = 0; road < RANDOM_MAP_ROAD_KINDS; ++road) {
        if (choices.roads[road])
            allowed[count++] = road;
    }
    switch (count) {
    case RANDOM_MAP_ROAD_KINDS:
        g_randomMapRoadType = eRoadDirt + number % RANDOM_MAP_ROAD_KINDS;
        break;
    case 2:
        g_randomMapRoadType = eRoadDirt + allowed[number & 1];
        break;
    case 1:
        g_randomMapRoadType = eRoadDirt + allowed[0];
        break;
    default:
        g_randomMapRoadType = eRoadNone;
        break;
    }
}

i32 RandomMapRoadType()
{
    return g_randomMapRoadType;
}

// ---------------------------------------------------------------------
// Names

namespace {

const char kRandomMapMark = '\x12';
const char kPlayerMark = '\x01';
const char kPartMark = '\x02';

// The most a map's name gives to the name of its saves.
const size_t kLongestMapSaveName = 247;

} // namespace

void MakeRandomMapNames(const std::vector<std::string>& players,
                        const std::string& templateName,
                        std::string& fileName, std::string& mapName)
{
    const time_t now = platform::currentTime();
    char date[32];
    strftime(date, sizeof(date), "%Y.%m.%d %H;%M", gmtime(&now));

    std::string joined;
    mapName = kRandomMapMark;
    for (size_t i = 0; i < players.size(); ++i) {
        if (i)
            joined += ",";
        joined += players[i];
        mapName += kPlayerMark;
        mapName += players[i];
    }
    fileName = FileSystemName((joined + " " + date + " " + templateName).c_str());
    mapName += kPartMark;
    mapName += date;
    mapName += kPartMark;
    mapName += templateName;
}

bool IsRandomMapName(const char* mapName)
{
    return mapName && mapName[0] == kRandomMapMark;
}

namespace {

// The days from 1601 to the first of a month: the days of the whole years,
// of which every fourth is a leap year but only every fourth century, and
// of the months. -1 when there is no such month.
i32 DaysSince1601(u32 year, u32 month)
{
    static const i32 daysBefore[] = {
        0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334
    };
    if (year < 1601 || year > 9999 || month < 1 || month > 12)
        return -1;
    const i32 years = year - 1601;
    const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    return years * 365 + years / 4 - years / 100 + years / 400 + daysBefore[month - 1]
        + (leap && month > 2);
}

// "YYYY.MM.DD HH;MM" in UTC as the same in local time; unchanged when it
// does not read as such a date.
std::string LocalDate(const std::string& utc)
{
    u32 year;
    u32 month;
    u32 day;
    u32 hour;
    u32 minute;
    if (sscanf(utc.c_str(), "%u.%u.%u %u;%u", &year, &month, &day, &hour, &minute) != 5)
        return utc;
    const i32 days = DaysSince1601(year, month);
    if (days < 0 || day < 1 || day > 31 || hour > 23 || minute > 59)
        return utc;
    const i64 minutes = (static_cast<i64>(days + day - 1) * 24 + hour) * 60 + minute;
    const u64 units = static_cast<u64>(minutes) * 60 * 10000000;
    platform::FileTime universal;
    universal.low = static_cast<u32>(units);
    universal.high = static_cast<u32>(units >> 32);
    const platform::FileDate local = platform::localFileDate(universal);
    char text[64];
    sprintf(text, "%.4d.%.2d.%.2d %.2d;%.2d", local.year, local.month, local.day,
            local.hour, local.minute);
    return text;
}

} // namespace

std::string MapSaveName(const char* mapName, bool nested)
{
    if (!IsRandomMapName(mapName)) {
        std::string name(mapName ? mapName : "");
        if (name.size() > kLongestMapSaveName)
            name.erase(kLongestMapSaveName);
        return FileSystemName(name.c_str());
    }
    const char* localPlayer = gConfig.cNetName;
    std::vector<std::string> players;
    std::string date;
    std::string templateName;
    const char* c = mapName + 1;
    while (*c == kPlayerMark) {
        const char* end = c + 1;
        while (*end && *end != kPlayerMark && *end != kPartMark)
            ++end;
        players.push_back(std::string(c + 1, end));
        c = end;
    }
    if (*c == kPartMark) {
        const char* end = strchr(c + 1, kPartMark);
        if (end) {
            date.assign(c + 1, end);
            templateName = end + 1;
        } else {
            date = c + 1;
        }
    }

    bool droppedLocal = false;
    std::string others;
    for (size_t i = 0; i < players.size(); ++i) {
        if (!droppedLocal && localPlayer && players[i] == localPlayer) {
            droppedLocal = true;
            continue;
        }
        if (!others.empty())
            others += ",";
        others += players[i];
    }
    if (!nested) {
        std::string flat(" ");
        if (!others.empty())
            flat += others + " ";
        return FileSystemName((flat + LocalDate(date)).c_str());
    }
    std::string folder("Random");
    if (!others.empty())
        folder += "\\" + FileSystemName(others.c_str());
    folder += "\\" + FileSystemName((LocalDate(date) + " " + templateName).c_str());
    return folder;
}

// ---------------------------------------------------------------------
// The template list

namespace {

class TTemplateList;
void ScrollTemplateList(i32 state, heroWindow* window);

// The list that drops from the Template box: rows of 25 pixels on HD's
// frame (List18Fr.bmp), 18 at a time, with a slider beside them when
// there are more. The row under the pointer is lit; a click on a row
// picks it, a click anywhere else closes the list unchanged.
//
//     0                       232   252
//   0 +------------------------+----+
//     | row 0                  | s  |
//  25 +------------------------+ l  |
//     | ...                    | i  |
//     +------------------------+ d  |
//     | row 17                 | e  |
// 452 +------------------------+----+
class TTemplateList : public CAdvPopup {
public:
    enum {
        ROWS = 18,
        ROW_HEIGHT = 25,
        ROW_WIDTH = 232,
        LIST_WIDTH = 252,
        LIST_HEIGHT = 452,
        TEXT_INSET = 5,
        // The box's picture ends in its arrow; only its left part is used.
        BOX_PIECE_WIDTH = 200,
        TEXTURE_WIDTH = 256,
        FRAME_ID = 1,
        SLIDER_ID = 2
    };
    // No row is lit, or a point is on none.
    enum { NO_ROW = -1 };

    TTemplateList(i32 screenX, i32 screenY, bool islands, i32 current)
        : CAdvPopup(screenX, screenY, LIST_WIDTH, LIST_HEIGHT, SAVEBACK),
          m_top(0),
          m_lit(NO_ROW),
          m_choice(current),
          m_rowPicture(GetInterfaceArt("DrDoCoBk.bmp")),
          m_gamePicture(NULL),
          m_frame(GetInterfaceArt("List18Fr.bmp"))
    {
        const i32 count = static_cast<i32>(RandomMapTemplates().size());
        for (i32 i = 0; i < count; ++i)
            m_captions.push_back(RandomMapTemplateCaption(i, islands));
        if (!m_rowPicture)
            m_gamePicture = ResourceManager::GetBitmap816("DiBoxBck.pcx");
        if (current >= ROWS)
            m_top = min(current, count - ROWS);

        if (count > ROWS) {
            slider* bar = new slider(ROW_WIDTH + 2, 0, SLIDER_FRAME_SIZE, LIST_HEIGHT,
                                     SLIDER_ID, count - ROWS + 1, ScrollTemplateList,
                                     slider::BLUE, ROWS);
            bar->SetState(m_top);
            m_widgets.push_back(bar);
        }
        for (size_t w = 0; w < m_widgets.size(); ++w)
            AddWidget(m_widgets[w], APPEND_PRIORITY);
    }

    virtual ~TTemplateList()
    {
        for (size_t w = 0; w < m_widgets.size(); ++w)
            delete m_widgets[w];
        delete m_rowPicture;
        delete m_frame;
        ResourceManager::Dispose(m_gamePicture);
    }

    i32 Choice() const { return m_choice; }

    void Scroll(i32 top)
    {
        m_top = top;
        DrawRows();
        DrawWindow(true);
    }

    virtual void DrawWindow(bool update, i32 iLowID = MIN_WIDGET_ID,
                            i32 iHighID = MAX_WIDGET_ID)
    {
        if (iLowID == MIN_WIDGET_ID && iHighID == MAX_WIDGET_ID)
            DrawRows();
        CAdvPopup::DrawWindow(update, iLowID, iHighID);
    }

    virtual i32 WindowHandler(message& msg)
    {
        if (msg.id == MESSAGE_MOUSE_MOVE) {
            const i32 lit = RowAt(msg.mouseX, msg.mouseY);
            if (lit != m_lit) {
                m_lit = lit;
                DrawWindow(true);
            }
        } else if (msg.id == MESSAGE_LEFT_BUTTON_DOWN) {
            const i32 row = RowAt(msg.codeX, msg.codeY);
            if (row >= 0) {
                m_choice = row;
                button::PlayClickSound();
                return ExitDialog(msg);
            }
            if (!Contains(msg.codeX, msg.codeY))
                return ExitDialog(msg);
        } else if (msg.id == MESSAGE_KEY_DOWN && msg.codeX == KEYCODE_ESCAPE) {
            return ExitDialog(msg);
        }
        return CAdvPopup::WindowHandler(msg);
    }

private:
    // The template at a screen point, or NO_ROW.
    i32 RowAt(i32 screenX, i32 screenY) const
    {
        const i32 rowX = screenX - x;
        const i32 rowY = screenY - y;
        if (rowX < 0 || rowX >= ROW_WIDTH || rowY < 0 || rowY >= ROWS * ROW_HEIGHT)
            return NO_ROW;
        const i32 row = m_top + rowY / ROW_HEIGHT;
        return row < static_cast<i32>(m_captions.size()) ? row : i32(NO_ROW);
    }

    // Each row on a strip of the box's own picture (the game's dialog
    // texture without it), its name lit under the pointer.
    void DrawRows() const
    {
        TScreenView view(*this);
        const Bitmap816* picture = m_rowPicture ? m_rowPicture : m_gamePicture;
        const i32 pieceWidth = m_rowPicture ? BOX_PIECE_WIDTH : TEXTURE_WIDTH;
        for (i32 r = 0; r < ROWS; ++r) {
            const i32 top = r * ROW_HEIGHT;
            if (picture) {
                const i32 pieceHeight = min(picture->GetHeight(), ROW_HEIGHT);
                for (i32 dy = 0; dy < ROW_HEIGHT; dy += pieceHeight) {
                    for (i32 dx = 0; dx < ROW_WIDTH; dx += pieceWidth) {
                        picture->Draw(0, 0, min(pieceWidth, ROW_WIDTH - dx),
                                      min(pieceHeight, ROW_HEIGHT - dy),
                                      &view, dx, top + dy, false);
                    }
                }
            }
            const i32 index = m_top + r;
            if (index < static_cast<i32>(m_captions.size())) {
                smallFont->DrawBoundedString(
                    m_captions[index].c_str(), &view, TEXT_INSET, top,
                    ROW_WIDTH - 2 * TEXT_INSET, ROW_HEIGHT,
                    index == m_lit ? font::HEADING : font::PRIMARY,
                    font::LEFT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
            }
        }
        if (m_frame)
            m_frame->Draw(0, 0, m_frame->GetWidth(), m_frame->GetHeight(), &view,
                          0, 0, true);
    }

    std::vector<std::string> m_captions;
    std::vector<widget*> m_widgets;
    i32 m_top;
    i32 m_lit;
    i32 m_choice;
    Bitmap816* m_rowPicture;
    Bitmap816* m_gamePicture;
    // The lines between the rows, drawn over them.
    Bitmap816* m_frame;
};

void ScrollTemplateList(i32 state, heroWindow* window)
{
    static_cast<TTemplateList*>(window)->Scroll(state);
}

} // namespace

i32 ChooseRandomMapTemplate(i32 screenX, i32 screenY, i32 current, bool islands)
{
    TTemplateList list(screenX, screenY, islands, current);
    list.DoModal(false);
    return list.Choice();
}

// ---------------------------------------------------------------------
// Teams

void NormalizeRandomMapTeams(const bool inPlay[kNumPlayers],
                             u8 teamOfColour[kNumPlayers])
{
    // Every value of the byte that holds a team.
    const i32 teamValues = 256;
    u8 renumbered[kNumPlayers];
    i32 next = 0;
    i32 colour;
    for (colour = 0; colour < kNumPlayers; ++colour)
        renumbered[colour] = teamOfColour[colour];
    for (i32 team = 0; team < teamValues; ++team) {
        bool used = false;
        for (colour = 0; colour < kNumPlayers; ++colour) {
            if (inPlay[colour] && teamOfColour[colour] == team) {
                renumbered[colour] = static_cast<u8>(next);
                used = true;
            }
        }
        if (used)
            ++next;
    }
    for (colour = 0; colour < kNumPlayers; ++colour)
        teamOfColour[colour] = renumbered[colour];
}

namespace {

// One row per possible team, one column per colour in play; each
// column's flag stands in the row of its team.
//
//          32     100   131   ...
//    0  +--------------------------+
//   32  |      Team Alignments     |
//   74  | Team 1 [ F ] [   ] [   ] |   cell 31 x 31, the flag at (11, 8)
//  105  | Team 2 [   ] [ F ] [ F ] |
//       |        ...               |
//       |      [OK]   [Cancel]     |
//       +--------------------------+
class TTeamSetupDialog : public TDialogBox {
public:
    enum {
        MARGIN = 32,
        TITLE_HEIGHT = 42,
        FIRST_ROW_Y = MARGIN + TITLE_HEIGHT,
        LABEL_WIDTH = 68,
        CELL = 31,
        MIN_CELLS_WIDTH = 63,
        FLAG_INSET_X = 11,
        FLAG_INSET_Y = 8,
        BUTTON_WIDTH = 66,
        BUTTON_HEIGHT = 32,
        // From the window's middle to each button.
        BUTTON_INSET = 4,
        BUTTONS_FROM_BOTTOM = 72,
        // What the window has above and below its cells.
        HEIGHT_WITHOUT_CELLS = 204,

        // A cell's id tells its row and column.
        CELL_IDS_PER_ROW = 10,
        FIRST_CELL_ID = 100,
        FIRST_FLAG_ID = 200,
        FIRST_FRAME_ID = 300
    };

    TTeamSetupDialog(const bool inPlay[kNumPlayers],
                     const u8 teamOfColour[kNumPlayers])
        : TDialogBox(SAVEBACK | DROP_SHADOW)
    {
        m_columns = 0;
        i32 colour;
        for (colour = 0; colour < kNumPlayers; ++colour) {
            m_team[colour] = teamOfColour[colour];
            if (inPlay[colour])
                m_colourOfColumn[m_columns++] = colour;
        }
        NormalizeRandomMapTeams(inPlay, m_team);

        const i32 cellsWidth = max(CELL * m_columns, i32(MIN_CELLS_WIDTH));
        width = cellsWidth + LABEL_WIDTH + 2 * MARGIN;
        height = HEIGHT_WITHOUT_CELLS + CELL * m_columns;
        x = CenteredPopupX(width);
        y = CenteredPopupY(height);
        std::vector<widget*> frame;
        AddBlueFrame(frame, width, height, FIRST_FRAME_ID);
        for (size_t piece = 0; piece < frame.size(); ++piece)
            Add(frame[piece]);
        const i32 left = MARGIN;
        m_left = left;
        const i32 black = 0;

        Add(new textWidget(0, MARGIN, width, TITLE_HEIGHT,
            (*GameText)[GENERAL_TEXT_TEAM_ALIGNMENTS_CAPTION], "medfont.fnt",
            font::PRIMARY, NO_WIDGET_ID, font::CENTER_JUSTIFIED));
        char text[64];
        for (i32 team = 0; team < m_columns; ++team) {
            const i32 rowY = FIRST_ROW_Y + CELL * team;
            sprintf(text, (*GameText)[GENERAL_TEXT_TEAM_NUMBER_FORMAT], team + 1);
            Add(new textWidget(left, rowY, LABEL_WIDTH, CELL, text, "smalfont.fnt",
                font::PRIMARY, NO_WIDGET_ID,
                font::LEFT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
            for (i32 column = 0; column < m_columns; ++column) {
                const i32 cellX = left + LABEL_WIDTH + CELL * column;
                if (ResourceManager::FindOverrideFile("TeamPlSl.bmp"))
                    Add(new bitmapBorder(cellX, rowY, CELL, CELL, NO_WIDGET_ID,
                        "TeamPlSl.pcx", widget::BITMAP_BORDER));
                else
                    Add(new coloredBorderFrame(cellX, rowY, CELL, CELL, NO_WIDGET_ID,
                        black, widget::BITMAP_BORDER));
                Add(new CHotspotWidget(cellX, rowY, CELL, CELL,
                    FIRST_CELL_ID + CELL_IDS_PER_ROW * team + column));
            }
        }
        for (i32 column = 0; column < m_columns; ++column) {
            iconWidget* flag = new iconWidget(0, 0, FLAG_WIDTH, FLAG_HEIGHT,
                FIRST_FLAG_ID + column, "itgflags.def");
            flag->SetIconFrame(m_colourOfColumn[column]);
            Add(flag);
            PlaceFlag(column);
        }
        Add(new button(width / 2 - (BUTTON_INSET + BUTTON_WIDTH), height - BUTTONS_FROM_BOTTOM,
            BUTTON_WIDTH, BUTTON_HEIGHT, DIALOG_RETURN_ACCEPT,
            "CAMPCHK.def", button::eButtonNormal, button::eButtonSelected, true,
            KEYCODE_ENTER));
        Add(new button(width / 2 + BUTTON_INSET, height - BUTTONS_FROM_BOTTOM,
            BUTTON_WIDTH, BUTTON_HEIGHT, DIALOG_RETURN_CANCEL,
            "CAMPCAN.def", button::eButtonNormal, button::eButtonSelected, true,
            KEYCODE_ESCAPE));
    }

    virtual ~TTeamSetupDialog()
    {
        for (size_t w = 0; w < m_widgets.size(); ++w)
            delete m_widgets[w];
    }

    const u8* Teams() const { return m_team; }

    virtual i32 handle_message(message& msg)
    {
        if (msg.id == MESSAGE_WIDGET && msg.codeX == widget::WIDGET_SELECT
                && msg.codeY >= FIRST_CELL_ID
                && msg.codeY < FIRST_CELL_ID + CELL_IDS_PER_ROW * kNumPlayers) {
            const i32 team = (msg.codeY - FIRST_CELL_ID) / CELL_IDS_PER_ROW;
            const i32 column = (msg.codeY - FIRST_CELL_ID) % CELL_IDS_PER_ROW;
            if (column < m_columns && team < m_columns) {
                button::PlayClickSound();
                m_team[m_colourOfColumn[column]] = static_cast<u8>(team);
                PlaceFlag(column);
                DrawWindow(true);
            }
            return MESSAGE_DISPATCH_CONSUME;
        }
        return TDialogBox::handle_message(msg);
    }

private:
    void Add(widget* w)
    {
        m_widgets.push_back(w);
        AddWidget(w, APPEND_PRIORITY);
    }

    void PlaceFlag(i32 column)
    {
        widget* flag = GetWidget(FIRST_FLAG_ID + column);
        if (!flag)
            return;
        // Flags of columns not yet placed in a row start in the first.
        i32 team = m_team[m_colourOfColumn[column]];
        if (team >= m_columns)
            team = 0;
        flag->x = static_cast<i16>(m_left + LABEL_WIDTH + CELL * column + FLAG_INSET_X);
        flag->y = static_cast<i16>(FIRST_ROW_Y + CELL * team + FLAG_INSET_Y);
    }

    std::vector<widget*> m_widgets;
    u8 m_team[kNumPlayers];
    i32 m_colourOfColumn[kNumPlayers];
    i32 m_columns;
    i32 m_left;
};

} // namespace

bool SetupRandomMapTeams(const bool inPlay[kNumPlayers],
                         u8 teamOfColour[kNumPlayers])
{
    TTeamSetupDialog dialog(inPlay, teamOfColour);
    dialog.DoModal(false);
    if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
        return false;
    memcpy(teamOfColour, dialog.Teams(), kNumPlayers);
    NormalizeRandomMapTeams(inPlay, teamOfColour);
    return true;
}
