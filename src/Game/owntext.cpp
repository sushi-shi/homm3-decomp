#include "messages.h"
#include <stdlib.h>
#include <string.h>

#include <map>
#include <string>
#include <vector>

#include "Platform/Utf8.h"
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
#include "text_compare.h"
#include "textresource.h"
#include "town.h"

namespace language {
namespace owntext {

struct TRow {
    std::vector<utf8::Text> cells;
};
typedef std::vector<TRow> TRows;

// The cells as the game's own reader makes them, of one language's file.
const TRows& rowsOf(i32 language, const TTable& table)
{
    static std::map<utf8::Text, TRows*> read;
    TRows*& rows = read[Code(language) + "\n" + table.file];
    if (rows)
        return *rows;
    rows = new TRows;
    utf8::Text data;
    utf8::Text archive = FileOf(language, "lang.lod");
    // A pack leaves a file out that is the English one.
    if ((archive.empty() || !ResourceManager::ReadTextOf(archive, table.file, data))
            && !ResourceManager::ReadTextOf(NULL, table.file, data))
        return *rows;
    i32 i;
    if (table.column == NO_COLUMN) {
        TTextResource text(table.file, data);
        for (i = 0; i < text.GetNumberOfStrings(); ++i) {
            rows->push_back(TRow());
            rows->back().cells.push_back(text.GetText(i));
        }
    } else {
        TSpreadsheetResource sheet(table.file, data);
        for (i = 0; i < sheet.GetNumberOfRows(); ++i) {
            rows->push_back(TRow());
            for (i32 j = 0; j < sheet.GetNumberOfColumns(i); ++j)
                rows->back().cells.push_back(sheet.GetSpreadsheet(i, j));
        }
    }
    return *rows;
}

const utf8::Text& cellOf(i32 language, const TTable& table, i32 row)
{
    static const utf8::Text none;
    const TRows& rows = rowsOf(language, table);
    u32 column = table.column == NO_COLUMN ? 0 : table.column;
    if (row < 0 || row >= static_cast<i32>(rows.size()) || column >= rows[row].cells.size())
        return none;
    return rows[row].cells[column];
}

// The languages in the order in which they are asked: the selected one,
// English, the packs.
i32 languageAt(i32 place)
{
    i32 current = Current();
    if (place == 0)
        return current;
    return place <= current ? place - 1 : place;
}

// A fixed-width copy ends at the last complete character that fits.
bool isCopy(const utf8::Text& saved, const utf8::Text& own, u32 kept)
{
    if (saved == own)
        return !own.empty();
    return kept && own.size() > kept && saved.size() == utf8::fit(own.bytes(), kept)
        && utf8::View(own).startsWith(saved);
}

bool isMadeWith(const utf8::Text& text, const utf8::Text& format,
                std::vector<utf8::Text>* arguments)
{
    if (format.empty())
        return false;
    const auto pieces = formatPieces(format);
    std::vector<utf8::Text> found;
    size_t at = pieces[0].literal.size();
    if (!utf8::View(text).startsWith(pieces[0].literal))
        return false;
    for (u32 i = 1; i < pieces.size(); ++i) {
        const utf8::Text& literal = pieces[i].literal;
        size_t end;
        if (pieces[i].argument >= 0) {
            end = text.find(literal, at);
            if (end == utf8::Text::npos)
                return false;
        } else {
            if (text.size() < at + literal.size())
                return false;
            end = text.size() - literal.size();
            if (utf8::View(text).suffix(end) != literal)
                return false;
        }
        u32 argument = pieces[i - 1].argument;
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

i32 RowOf(utf8::View text, const TTable& table, i32 first, i32 last, u32 kept)
{
    utf8::Text saved = text;
    if (saved.empty())
        return -1;
    for (i32 place = 0; place < Count(); ++place)
        for (i32 row = first; row <= last; ++row)
            if (isCopy(saved, cellOf(languageAt(place), table, row), kept))
                return row;
    return -1;
}

bool MadeWith(utf8::View text, const TTable& table, i32 row,
              std::vector<utf8::Text>* arguments, bool* inSelected)
{
    utf8::Text saved = text;
    for (i32 place = 0; !saved.empty() && place < Count(); ++place) {
        if (isMadeWith(saved, cellOf(languageAt(place), table, row), arguments)) {
            if (inSelected)
                *inSelected = place == 0;
            return true;
        }
    }
    return false;
}

bool IsMessage(utf8::View text, utf8::View code)
{
    for (i32 language = 0; !text.empty() && language < Count(); ++language)
        if (compareIgnoringCase(text, MessageOf(language, code)) == 0)
            return true;
    return false;
}

bool MadeWithMessage(utf8::View text, utf8::View code, std::vector<utf8::Text>& arguments)
{
    utf8::Text saved = text;
    for (i32 place = 0; !saved.empty() && place < Count(); ++place)
        if (isMadeWith(saved, MessageOf(languageAt(place), code), &arguments))
            return true;
    return false;
}

utf8::View HeroName(utf8::View name, i32 id, const TMapOfText& from)
{
    utf8::View translated = Translated(name, MAP_TEXT_HERO_NAME, from);
    utf8::View shown = translated ? translated : name;
    const TTable table = { "hotraits.txt", 0 };
    const i32 row = id + kFirstHeroTraitsRow;
    if (id >= 0 && id < kNumHeroes && RowOf(shown, table, row, row) >= 0)
        return akHeroTraits[id].m_name;
    return translated ? translated : Shown(name, MAP_TEXT_HERO_NAME, from);
}

utf8::View TownName(utf8::View name, i32 townType)
{
    // The names of the town's own type first: one name is in two types, and a
    // type whose names are all in use takes those of another.
    const TTable table = { "townname.txt", 0 };
    const i32 first = townType * TOWN_NAMES_PER_FACTION;
    i32 row = -1;
    if (townType >= 0)
        row = RowOf(name, table, first, first + TOWN_NAMES_PER_FACTION - 1);
    if (row < 0)
        row = RowOf(name, table, 0, kNumTownTypes * TOWN_NAMES_PER_FACTION - 1);
    return row < 0 ? NULL : gTownNames[row / TOWN_NAMES_PER_FACTION][row % TOWN_NAMES_PER_FACTION];
}

bool IsDefaultPlayerName(utf8::View name, bool human)
{
    const TTable texts = { "genrltxt.txt", NO_COLUMN };
    const i32 row = GENERAL_TEXT_DEFAULT_PLAYER_NAME;
    return human ? IsMessage(name, "player.default_name") : RowOf(name, texts, row, row) >= 0;
}

utf8::View PlayerName(utf8::View name, bool human)
{
    if (!IsDefaultPlayerName(name, human))
        return name;
    return human ? Tr("player.default_name") : (*GameText)[GENERAL_TEXT_DEFAULT_PLAYER_NAME];
}

utf8::View ColorName(i32 color)
{
    return gColors[color];
}

bool IsColorName(utf8::View name, i32 color)
{
    const TTable colors = { "plcolors.txt", NO_COLUMN };
    return RowOf(name, colors, color, color) >= 0
        || RowOf(utf8::Text::lowerAscii(name), colors, color, color) >= 0;
}

namespace owntext {

// Whether text goes on at at with this message, which at then is behind.
bool passes(const utf8::Text& text, size_t& at, utf8::View message)
{
    const u32 length = message.size();
    if (!length || !utf8::View(text).suffix(at).startsWith(message))
        return false;
    at += length;
    return true;
}

bool passesOneOf(const utf8::Text& text, size_t& at, i32 language,
                 const utf8::View codes[], i32 count, utf8::Text& result)
{
    for (i32 i = 0; i < count; ++i) {
        if (passes(text, at, MessageOf(language, codes[i]))) {
            result += Tr(codes[i]);
            return true;
        }
    }
    return false;
}

const utf8::View kEditions[] = {
    HOMM3_CODE("random_map.edition.original"),
    HOMM3_CODE("random_map.edition.first_expansion"),
    HOMM3_CODE("random_map.edition.second_expansion")
};
const utf8::View kWaters[] = {
    HOMM3_CODE("random_map.water.none"), HOMM3_CODE("random_map.water.normal"),
    HOMM3_CODE("random_map.water.islands")
};
const utf8::View kColors[] = {
    HOMM3_CODE("random_map.color.red"), HOMM3_CODE("random_map.color.blue"),
    HOMM3_CODE("random_map.color.tan"), HOMM3_CODE("random_map.color.green"),
    HOMM3_CODE("random_map.color.orange"), HOMM3_CODE("random_map.color.purple"),
    HOMM3_CODE("random_map.color.teal"), HOMM3_CODE("random_map.color.pink")
};
const utf8::View kTowns[] = {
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
bool describe(const utf8::Text& text, i32 language, utf8::Text& result)
{
    std::vector<utf8::Text> arguments;
    if (!isMadeWith(text, MessageOf(language, "random_map.description"), &arguments)
            || arguments.size() != DESCRIPTION_ARGUMENTS)
        return false;
    utf8::Text water;
    size_t at = 0;
    if (!passesOneOf(arguments[WATER], at, language, kWaters, 3, water))
        return false;
    result = language::FormatText(Tr("random_map.description"), arguments[TEMPLATE],
                           std::atol(arguments[SEED].c_str()), utf8::integer(arguments[SIZE]),
                           utf8::integer(arguments[LEVELS]), utf8::integer(arguments[HUMANS]),
                           utf8::integer(arguments[COMPUTERS]), water,
                           utf8::integer(arguments[MONSTERS_AND_REST]));
    const utf8::Text& rest = arguments[MONSTERS_AND_REST];
    at = 0;
    while (at < rest.size() && ((rest.bytes()[at] >= '0' && rest.bytes()[at] <= '9') || rest.bytes()[at] == '-'))
        ++at;
    if (at == 0)
        return false;
    if (at < rest.size())
        passesOneOf(rest, at, language, kEditions, 3, result);
    while (at < rest.size()) {
        utf8::Text part;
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
    return at == rest.size();
}

}

utf8::View RandomMapText(utf8::View text)
{
    // The screens keep the pointer.
    static std::map<utf8::Text, utf8::Text> found;
    if (text.empty())
        return NULL;
    utf8::Text& result = found[Code(Current()) + "\n" + text];
    if (result.empty()) {
        std::vector<utf8::Text> none;
        result = text;
        if (MadeWithMessage(text, "random_map.name", none))
            result = Tr("random_map.name");
        else
            for (i32 place = 0; place < Count(); ++place)
                if (describe(text, languageAt(place), result))
                    break;
    }
    return result == text ? utf8::View() : utf8::View(result);
}

namespace owntext {

// The leading player, by the name of that day in a saved rumour.
utf8::Text leader(const utf8::Text& name)
{
    for (i32 i = 0; i < kNumPlayers; ++i) {
        const playerData& player = gpGame->player[i];
        if (name == player.cName)
            return player.get_shown_name();
        if (!player.has_typed_name() && IsColorName(name, player.color))
            return ColorName(player.color);
    }
    return name;
}

}

utf8::Text Rumour(utf8::View text)
{
    i32 i;
    for (i = 0; i < static_cast<i32>(gpGame->MapRumours.size()); ++i)
        if (gpGame->MapRumours[i].RumourText.original() == text)
            return utf8::Text();
    const TTable stock = { "randtvrn.txt", NO_COLUMN };
    const TTable formats = { "genrltxt.txt", NO_COLUMN };
    const TTable words = { "arraytxt.txt", NO_COLUMN };
    const i32 row = RowOf(text, stock, 0, RANDOM_TAVERN_RUMOUR_COUNT - 1);
    if (row >= 0)
        return cRandomTavernText[row];
    std::vector<utf8::Text> arguments;
    for (i = 0; i < 4; ++i) {
        const i32 format = GENERAL_TEXT_RUMOR_STANDINGS_FIRST_FORMAT + i;
        if (MadeWith(text, formats, format, &arguments) && arguments.size() == 1
                && !arguments[0].empty())
            return language::FormatText((*GameText)[format], leader(arguments[0]));
    }
    const i32 grail[] = {
        GENERAL_TEXT_RUMOR_GRAIL_ABOVE_GROUND_FORMAT, GENERAL_TEXT_RUMOR_GRAIL_BELOW_GROUND_FORMAT,
        GENERAL_TEXT_RUMOR_GRAIL_TERRAIN_FORMAT
    };
    for (i = 0; i < 3; ++i) {
        if (!MadeWith(text, formats, grail[i], &arguments) || arguments.size() != 1)
            continue;
        const bool terrain = grail[i] == GENERAL_TEXT_RUMOR_GRAIL_TERRAIN_FORMAT;
        const i32 first = terrain ? ARRAY_TEXT_RUMOR_TERRAIN : ARRAY_TEXT_DIRECTION;
        const i32 last = first + (terrain ? kNumTerrainTypes : DIRECTION_TEXT_CENTER + 1) - 1;
        const i32 word = RowOf(arguments[0], words, first, last);
        if (word >= 0)
            return language::FormatText((*GameText)[grail[i]], terrain ? cRumourTerrainDescriptions[word - first]
                                                                : cDirections[word - first]);
    }
    return utf8::Text();
}

i32 HighScoreRow(utf8::View name, utf8::View land, i32 first, i32 rows)
{
    const TTable names = { "camphigh.txt", 1 };
    const TTable lands = { "camphigh.txt", 2 };
    const u32 kept = sizeof(gpHighScoreManager->m_highScores[0][0].m_land) - 1;
    for (i32 row = first; row < first + rows; ++row)
        if (RowOf(name, names, row, row, kept) >= 0 && RowOf(land, lands, row, row, kept) >= 0)
            return row;
    return -1;
}

}
