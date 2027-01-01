// The texts that a map or campaign brings, in the player's language.
#ifndef HOMM3_MAPTEXT_H
#define HOMM3_MAPTEXT_H

#include <string>

#include "fixed_ints.h"

// What a text of a map is: the last part of its code (docs/map-texts.md).
enum EMapText {
    MAP_TEXT_UNKNOWN,
    MAP_TEXT_NAME,
    MAP_TEXT_DESCRIPTION,
    MAP_TEXT_HERO_NAME,
    MAP_TEXT_BIOGRAPHY,
    MAP_TEXT_RUMOUR,
    MAP_TEXT_EVENT,             // a timed event of the map
    MAP_TEXT_TOWN_NAME,
    MAP_TEXT_TOWN_EVENT,
    MAP_TEXT_MESSAGE,           // of a treasure, a monster, a box or an event
    MAP_TEXT_SIGN,              // or a bottle
    MAP_TEXT_PROPOSAL,
    MAP_TEXT_PROGRESS,
    MAP_TEXT_COMPLETION,
    MAP_TEXT_CAMPAIGN_NAME,
    MAP_TEXT_CAMPAIGN_DESCRIPTION,
    MAP_TEXT_REGION,
    MAP_TEXT_PROLOGUE,
    MAP_TEXT_EPILOGUE
};

// A map's header keeps this many bytes of its name and description.
const u32 kKeptMapName = 59;
const u32 kKeptMapDescription = 299;

// The map that a text is from: a file of the maps folder or, for a campaign,
// also of the bitmap archives. Without a file the map is not known.
struct TMapOfText {
    std::string folder;
    std::string file;
    i32 scenario;       // of a campaign, from 1; 0 for the campaign's own text
                        // and for a map

    TMapOfText() : scenario(0) {}
    TMapOfText(const std::string& in, const std::string& name, i32 which = 0)
        : folder(in), file(name), scenario(which) {}
};

class t_campaign_state;
struct type_point;

namespace language {

// The map that is being played.
TMapOfText RunningMap();
// A map by its place and name; without a file where the name is not a map's.
TMapOfText MapOfFile(const char* folder, const char* file);
// The scenario that a campaign is at.
TMapOfText MapOfCampaign(const t_campaign_state& campaign);

// What the player sees where a map says original: the translation into the
// selected language that the map itself has, or the language pack, else into
// English, else the original UTF-8 text. The
// result stays valid while original does. The place on the map chooses
// between two objects that say the same in one language and not in another.
const char* Shown(const char* original, EMapText kind, const TMapOfText& from);
const char* Shown(const char* original, EMapText kind);
const char* Shown(const char* original, EMapText kind, const type_point& place);
// The translation alone, or NULL: for a text that may be the game's own
// (owntext.h) where the map has none.
const char* Translated(const char* original, EMapText kind);
const char* Translated(const char* original, EMapText kind, const TMapOfText& from);
const char* Translated(const char* original, EMapText kind, const type_point& place);

// The importer's optional control for ambiguous older maps.
std::string ImportLabel(const TMapOfText& from);
void SelectNextImport(const TMapOfText& from);

// The files of the maps folder may have changed: read them again when asked.
void MapsMayHaveChanged();

// Reports a text on the screen that a translation of the map was made for.
void WatchMapText(const char* text);

}

// The original and its display translation are both UTF-8. Changing
// the language selects another translation and leaves the original alone.
class MapText {
public:
    MapText() {}
    MapText(const std::string& original) : m_original(original) {}
    MapText(const char* original) : m_original(original) {}

    const std::string& original() const { return m_original; }
    bool empty() const { return m_original.empty(); }

    const char* shown(EMapText kind) const
    {
        return language::Shown(m_original.c_str(), kind);
    }
    const char* shown(EMapText kind, const type_point& place) const
    {
        return language::Shown(m_original.c_str(), kind, place);
    }
    const char* shown(EMapText kind, const TMapOfText& from) const
    {
        return language::Shown(m_original.c_str(), kind, from);
    }

private:
    std::string m_original;
};

#endif
