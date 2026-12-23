#include <stdlib.h>
#include <string.h>

#include <map>
#include <string>
#include <vector>

#include "owntext.h"

#include "charset.h"
#include "game.h"
#include "herotraits.h"
#include "hiscore.h"
#include "language.h"
#include "maptext.h"
#include "platform.h"
#include "misc.h"
#include "resourcemanager.h"
#include "text.h"
#include "textresource.h"
#include "town.h"

namespace language {
namespace owntext {

struct TRow {
    std::vector<std::string> cells;
};
typedef std::vector<TRow> TRows;

// The cells as the game's own reader makes them, of one language's file.
const TRows& rowsOf(int language, const TTable& table)
{
    static std::map<std::string, TRows*> read;
    TRows*& rows = read[Code(language) + "\n" + table.file];
    if (rows)
        return *rows;
    rows = new TRows;
    std::string data;
    std::string archive = FileOf(language, "lang.lod");
    // A pack leaves a file out that is the English one.
    if ((archive.empty() || !ResourceManager::ReadTextOf(archive.c_str(), table.file, data))
            && !ResourceManager::ReadTextOf(NULL, table.file, data))
        return *rows;
    int i;
    if (table.column == NO_COLUMN) {
        TTextResource text(table.file, data.size(), data.data());
        for (i = 0; i < text.GetNumberOfStrings(); ++i) {
            rows->push_back(TRow());
            rows->back().cells.push_back(text.GetText(i));
        }
    } else {
        TSpreadsheetResource sheet(table.file, data.size(), data.data());
        for (i = 0; i < sheet.GetNumberOfRows(); ++i) {
            rows->push_back(TRow());
            for (int j = 0; j < sheet.GetNumberOfColumns(i); ++j)
                rows->back().cells.push_back(sheet.GetSpreadsheet(i, j));
        }
    }
    return *rows;
}

const std::string& cellOf(int language, const TTable& table, int row)
{
    static const std::string none;
    const TRows& rows = rowsOf(language, table);
    unsigned column = table.column == NO_COLUMN ? 0 : table.column;
    if (row < 0 || row >= static_cast<int>(rows.size()) || column >= rows[row].cells.size())
        return none;
    return rows[row].cells[column];
}

// The languages in the order in which they are asked: the selected one,
// English, the packs.
int languageAt(int place)
{
    int current = Current();
    if (place == 0)
        return current;
    return place <= current ? place - 1 : place;
}

// A copy that was cut may have lost the first byte of a character too.
bool isCopy(const std::string& saved, const std::string& own, unsigned kept)
{
    if (saved == own)
        return !own.empty();
    return kept && own.size() > kept && saved.size() + 1 >= kept && saved.size() <= kept
        && own.compare(0, saved.size(), saved) == 0;
}

struct TPiece {
    std::string literal;    // before the conversion
    int argument;           // from 0; -1 after the last conversion
};

// "The %s has 10%% of %2$d" is [("The ", 0), (" has 10% of ", 1), ("", -1)].
std::vector<TPiece> piecesOf(const std::string& format)
{
    std::vector<TPiece> pieces;
    TPiece piece;
    int next = 0;
    unsigned i = 0;
    while (i < format.size()) {
        if (format[i] != '%') {
            piece.literal += format[i++];
            continue;
        }
        ++i;
        if (i < format.size() && format[i] == '%') {
            piece.literal += format[i++];
            continue;
        }
        unsigned digits = i;
        while (digits < format.size() && format[digits] >= '0' && format[digits] <= '9')
            ++digits;
        piece.argument = digits > i && digits < format.size() && format[digits] == '$'
            ? atoi(format.c_str() + i) - 1 : next++;
        while (i < format.size() && !strchr("disuxXc", format[i]))
            ++i;
        ++i;
        pieces.push_back(piece);
        piece.literal.erase();
    }
    piece.argument = -1;
    pieces.push_back(piece);
    return pieces;
}

bool isMadeWith(const std::string& text, const std::string& format,
                std::vector<std::string>* arguments)
{
    if (format.empty())
        return false;
    std::vector<TPiece> pieces = piecesOf(format);
    std::vector<std::string> found;
    std::string::size_type at = pieces[0].literal.size();
    if (text.compare(0, at, pieces[0].literal) != 0)
        return false;
    for (unsigned i = 1; i < pieces.size(); ++i) {
        const std::string& literal = pieces[i].literal;
        std::string::size_type end;
        if (pieces[i].argument >= 0) {
            end = text.find(literal, at);
            if (end == std::string::npos)
                return false;
        } else {
            if (text.size() < at + literal.size())
                return false;
            end = text.size() - literal.size();
            if (text.compare(end, literal.size(), literal) != 0)
                return false;
        }
        unsigned argument = pieces[i - 1].argument;
        if (argument >= found.size())
            found.resize(argument + 1);
        found[argument] = text.substr(at, end - at);
        at = end + literal.size();
    }
    if (at != text.size())
        return false;
    if (arguments)
        arguments->swap(found);
    return true;
}

}

using namespace owntext;

int RowOf(const char* text, const TTable& table, int first, int last, unsigned kept)
{
    std::string saved = text;
    if (saved.empty())
        return -1;
    for (int place = 0; place < Count(); ++place)
        for (int row = first; row <= last; ++row)
            if (isCopy(saved, cellOf(languageAt(place), table, row), kept))
                return row;
    return -1;
}

bool MadeWith(const char* text, const TTable& table, int row,
              std::vector<std::string>* arguments, bool* inSelected)
{
    std::string saved = text;
    for (int place = 0; !saved.empty() && place < Count(); ++place) {
        if (isMadeWith(saved, cellOf(languageAt(place), table, row), arguments)) {
            if (inSelected)
                *inSelected = place == 0;
            return true;
        }
    }
    return false;
}

bool IsMessage(const char* text, const char* code)
{
    for (int language = 0; *text && language < Count(); ++language)
        if (stricmp(text, MessageOf(language, code)) == 0)
            return true;
    return false;
}

bool MadeWithMessage(const char* text, const char* code, std::vector<std::string>& arguments)
{
    std::string saved = text;
    for (int place = 0; !saved.empty() && place < Count(); ++place)
        if (isMadeWith(saved, MessageOf(languageAt(place), code), &arguments))
            return true;
    return false;
}

const char* HeroName(const char* name, int id, const TMapOfText& from)
{
    const char* translated = Translated(name, MAP_TEXT_HERO_NAME, from);
    const char* shown = translated ? translated : name;
    const TTable table = { "hotraits.txt", 0 };
    const int row = id + kFirstHeroTraitsRow;
    if (id >= 0 && id < kNumHeroes && RowOf(shown, table, row, row, kMaxHeroNameLength) >= 0)
        return akHeroTraits[id].m_name;
    return translated ? translated : Shown(name, MAP_TEXT_HERO_NAME, from);
}

const char* TownName(const char* name, int townType)
{
    // The names of the town's own type first: one name is in two types, and a
    // type whose names are all in use takes those of another.
    const TTable table = { "townname.txt", 0 };
    const int first = townType * TOWN_NAMES_PER_FACTION;
    int row = -1;
    if (townType >= 0)
        row = RowOf(name, table, first, first + TOWN_NAMES_PER_FACTION - 1);
    if (row < 0)
        row = RowOf(name, table, 0, kNumTownTypes * TOWN_NAMES_PER_FACTION - 1);
    return row < 0 ? NULL : gTownNames[row / TOWN_NAMES_PER_FACTION][row % TOWN_NAMES_PER_FACTION];
}

bool IsDefaultPlayerName(const char* name, bool human)
{
    const TTable texts = { "genrltxt.txt", NO_COLUMN };
    const int row = GENERAL_TEXT_DEFAULT_PLAYER_NAME;
    return human ? IsMessage(name, "player.default_name") : RowOf(name, texts, row, row) >= 0;
}

const char* PlayerName(const char* name, bool human)
{
    if (!IsDefaultPlayerName(name, human))
        return name;
    return human ? Tr("player.default_name") : (*GameText)[GENERAL_TEXT_DEFAULT_PLAYER_NAME];
}

const char* ColorName(int color)
{
    static std::string names[kNumPlayers];
    names[color] = gColors[color];
    names[color][0] = toupper(names[color][0]);
    return names[color].c_str();
}

bool IsColorName(const char* name, int color)
{
    const TTable colors = { "plcolors.txt", NO_COLUMN };
    std::string lower = name;
    if (lower.empty())
        return false;
    if (lower[0] >= 'A' && lower[0] <= 'Z')
        lower[0] += 'a' - 'A';
    return RowOf(name, colors, color, color) >= 0
        || RowOf(lower.c_str(), colors, color, color) >= 0;
}

namespace owntext {

// Whether text goes on at at with this message, which at then is behind.
bool passes(const std::string& text, std::string::size_type& at, const char* message)
{
    const unsigned length = strlen(message);
    if (!length || text.compare(at, length, message) != 0)
        return false;
    at += length;
    return true;
}

bool passesOneOf(const std::string& text, std::string::size_type& at, int language,
                 const char* const codes[], int count, std::string& result)
{
    for (int i = 0; i < count; ++i) {
        if (passes(text, at, MessageOf(language, codes[i]))) {
            result += Tr(codes[i]);
            return true;
        }
    }
    return false;
}

const char* const kEditions[] = {
    HOMM3_CODE("random_map.edition.original"),
    HOMM3_CODE("random_map.edition.first_expansion"),
    HOMM3_CODE("random_map.edition.second_expansion")
};
const char* const kWaters[] = {
    HOMM3_CODE("random_map.water.none"), HOMM3_CODE("random_map.water.normal"),
    HOMM3_CODE("random_map.water.islands")
};
const char* const kColors[] = {
    HOMM3_CODE("random_map.color.red"), HOMM3_CODE("random_map.color.blue"),
    HOMM3_CODE("random_map.color.tan"), HOMM3_CODE("random_map.color.green"),
    HOMM3_CODE("random_map.color.orange"), HOMM3_CODE("random_map.color.purple"),
    HOMM3_CODE("random_map.color.teal"), HOMM3_CODE("random_map.color.pink")
};
const char* const kTowns[] = {
    HOMM3_CODE("random_map.town.castle"), HOMM3_CODE("random_map.town.rampart"),
    HOMM3_CODE("random_map.town.tower"), HOMM3_CODE("random_map.town.inferno"),
    HOMM3_CODE("random_map.town.necropolis"), HOMM3_CODE("random_map.town.dungeon"),
    HOMM3_CODE("random_map.town.stronghold"), HOMM3_CODE("random_map.town.fortress"),
    HOMM3_CODE("random_map.town.conflux")
};
enum {
    TEMPLATE, SEED, SIZE, LEVELS, HUMANS, COMPUTERS, WATER, MONSTERS_AND_REST,
    DESCRIPTION_ARGUMENTS
};

// type_random_map_generator::write_header reversed, for one language:
//
//     [description with 8 arguments][edition][, red is human][, blue town
//     choice is rampart]...
//
// A map header keeps only its beginning, so the end may be missing; what is left
// of a cut part is dropped.
bool describe(const std::string& text, int language, std::string& result)
{
    std::vector<std::string> arguments;
    if (!isMadeWith(text, MessageOf(language, "random_map.description"), &arguments)
            || arguments.size() != DESCRIPTION_ARGUMENTS)
        return false;
    std::string water;
    std::string::size_type at = 0;
    if (!passesOneOf(arguments[WATER], at, language, kWaters, 3, water))
        return false;
    result = format_string(Tr("random_map.description"), arguments[TEMPLATE].c_str(),
                           atol(arguments[SEED].c_str()), atoi(arguments[SIZE].c_str()),
                           atoi(arguments[LEVELS].c_str()), atoi(arguments[HUMANS].c_str()),
                           atoi(arguments[COMPUTERS].c_str()), water.c_str(),
                           atoi(arguments[MONSTERS_AND_REST].c_str()));
    const std::string& rest = arguments[MONSTERS_AND_REST];
    at = 0;
    while (at < rest.size() && ((rest[at] >= '0' && rest[at] <= '9') || rest[at] == '-'))
        ++at;
    if (at == 0)
        return false;
    if (at < rest.size())
        passesOneOf(rest, at, language, kEditions, 3, result);
    while (at < rest.size()) {
        std::string part;
        if (!passes(rest, at, ", ") || !passesOneOf(rest, at, language, kColors, 8, part))
            break;
        if (passes(rest, at, MessageOf(language, "random_map.player_is_human"))) {
            part += Tr("random_map.player_is_human");
        } else {
            if (!passes(rest, at, MessageOf(language, "random_map.town_choice")))
                break;
            part += Tr("random_map.town_choice");
            if (!passesOneOf(rest, at, language, kTowns, 9, part))
                break;
        }
        result += ", " + part;
    }
    return at == rest.size() || text.size() >= kKeptMapDescription;
}

}

const char* RandomMapText(const char* text)
{
    // The screens keep the pointer.
    static std::map<std::string, std::string> found;
    if (!*text)
        return NULL;
    std::string& result = found[Code(Current()) + "\n" + text];
    if (result.empty()) {
        std::vector<std::string> none;
        result = text;
        if (MadeWithMessage(text, "random_map.name", none))
            result = Tr("random_map.name");
        else
            for (int place = 0; place < Count(); ++place)
                if (describe(text, languageAt(place), result))
                    break;
    }
    return result == text ? NULL : result.c_str();
}

namespace owntext {

// The leading player, by the name of that day in a saved rumour.
std::string leader(const std::string& name)
{
    for (int i = 0; i < kNumPlayers; ++i) {
        const playerData& player = gpGame->player[i];
        if (name == player.cName)
            return player.get_shown_name();
        if (!player.has_typed_name() && IsColorName(name.c_str(), player.color))
            return ColorName(player.color);
    }
    return name;
}

}

std::string Rumour(const char* text)
{
    int i;
    for (i = 0; i < static_cast<int>(gpGame->MapRumours.size()); ++i)
        if (gpGame->MapRumours[i].RumourText.original() == text)
            return std::string();
    const TTable stock = { "randtvrn.txt", NO_COLUMN };
    const TTable formats = { "genrltxt.txt", NO_COLUMN };
    const TTable words = { "arraytxt.txt", NO_COLUMN };
    const int row = RowOf(text, stock, 0, RANDOM_TAVERN_RUMOUR_COUNT - 1);
    if (row >= 0)
        return cRandomTavernText[row];
    std::vector<std::string> arguments;
    for (i = 0; i < 4; ++i) {
        const int format = GENERAL_TEXT_RUMOR_STANDINGS_FIRST_FORMAT + i;
        if (MadeWith(text, formats, format, &arguments) && arguments.size() == 1
                && !arguments[0].empty())
            return format_string((*GameText)[format], leader(arguments[0]).c_str());
    }
    const int grail[] = {
        GENERAL_TEXT_RUMOR_GRAIL_ABOVE_GROUND_FORMAT, GENERAL_TEXT_RUMOR_GRAIL_BELOW_GROUND_FORMAT,
        GENERAL_TEXT_RUMOR_GRAIL_TERRAIN_FORMAT
    };
    for (i = 0; i < 3; ++i) {
        if (!MadeWith(text, formats, grail[i], &arguments) || arguments.size() != 1)
            continue;
        const bool terrain = grail[i] == GENERAL_TEXT_RUMOR_GRAIL_TERRAIN_FORMAT;
        const int first = terrain ? ARRAY_TEXT_RUMOR_TERRAIN : ARRAY_TEXT_DIRECTION;
        const int last = first + (terrain ? kNumTerrainTypes : DIRECTION_TEXT_CENTER + 1) - 1;
        const int word = RowOf(arguments[0].c_str(), words, first, last);
        if (word >= 0)
            return format_string((*GameText)[grail[i]], terrain ? cRumourTerrainDescriptions[word - first]
                                                                : cDirections[word - first]);
    }
    return std::string();
}

int HighScoreRow(const char* name, const char* land, int first, int rows)
{
    const TTable names = { "camphigh.txt", 1 };
    const TTable lands = { "camphigh.txt", 2 };
    const unsigned kept = sizeof(gpHighScoreManager->m_highScores[0][0].m_land);
    for (int row = first; row < first + rows; ++row)
        if (RowOf(name, names, row, row, kept) >= 0 && RowOf(land, lands, row, row, kept) >= 0)
            return row;
    return -1;
}

}
