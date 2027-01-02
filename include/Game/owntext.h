// The game's own texts in a saved game. When a game begins, the names of its
// heroes and towns, the texts of quests without their own and a rumour are
// copied from the game's tables, in the language of that moment, and a saved
// game holds the copies. The settings hold the player's name in the same way,
// and a network game sends it. The copies are compared with the tables of all
// installed languages, so that the game can show them, and decide by them, in
// any:
//
//     saved "Orrin"  --->  hotraits.txt, row 2:  en Orrin, fr Orrin, ru ...
//                                                          |
//                          shown: the row in the selected language
//
// A text that no language has at that place is of the map or of a player, and
// stays as it is.
#ifndef HOMM3_OWNTEXT_H
#define HOMM3_OWNTEXT_H

#include "Platform/Utf8.h"
#include <vector>

#include "fixed_ints.h"

struct TMapOfText;

namespace language {

// A column of a table, or a file of plain rows with NO_COLUMN.
enum { NO_COLUMN = -1 };
struct TTable {
    utf8::View file;
    i32 column;
};

// The row of first..last that says this in an installed language, or -1. The
// selected language comes first, then English. A saved text may have been cut
// to kept bytes; 0 if not.
i32 RowOf(utf8::View text, const TTable& table, i32 first, i32 last, u32 kept = 0);

// Whether the text was made with this row as its format in an installed
// language; then arguments are what stands for the format's conversions, in
// their order in the call. inSelected: in the selected language, so that it
// needs no translation.
bool MadeWith(utf8::View text, const TTable& table, i32 row,
              std::vector<utf8::Text>* arguments = NULL, bool* inSelected = NULL);

// The same for a message of the program (messages.h).
bool IsMessage(utf8::View text, utf8::View code);
bool MadeWithMessage(utf8::View text, utf8::View code, std::vector<utf8::Text>& arguments);

// The saved texts on the screen. A translation of the map comes first.
utf8::View HeroName(utf8::View name, i32 id, const TMapOfText& from);
// town_type is -1 where it is not known. NULL where the name is no default one.
utf8::View TownName(utf8::View name, i32 townType);
// Whether a player has the name that the game gives to one without a name:
// "Player", or "Computer" where nobody plays. One who types it has it too, as
// in the original.
bool IsDefaultPlayerName(utf8::View name, bool human);
// That name in the selected language, or the one that somebody typed.
utf8::View PlayerName(utf8::View name, bool human);
// The name that playerData::GetName makes of a player's color, "Red", and
// whether a saved name is that in an installed language.
utf8::View ColorName(i32 color);
bool IsColorName(utf8::View name, i32 color);
// The name or description that the random map generator writes, or NULL.
utf8::View RandomMapText(utf8::View text);
// A tavern rumour of the game, or an empty one where it is the map's.
utf8::Text Rumour(utf8::View text);
// A row of CampHigh.txt from first on where both texts are of it, or -1.
i32 HighScoreRow(utf8::View name, utf8::View land, i32 first, i32 rows);

}

#endif
