// The tests of the map editor's dialogs of heroes, armies, skills, spells and
// artifacts (docs/editors.md), run by a scripted player on the maps of an
// installed game:
//
//     homm3_editor_dialogs_heroes maps | edits | captions | pictures <folder>
//
// pictures is no test: it writes a picture of each dialog.
#ifndef HOMM3_TESTS_EDITOR_DIALOGS_HEROES_H
#define HOMM3_TESTS_EDITOR_DIALOGS_HEROES_H

#include <memory>
#include <string>
#include <vector>

#include "fixed_ints.h"
#include "Editor/GameMap.h"

namespace heroes_test {

// An object of a map.
struct Place {
    bool secondLayer;
    TMapLayerObjectID id;
};
std::vector<Place> objectsOf(const TGameMap& map);

// The hero on the map or in a town at a place, or NULL.
const THero* heroAt(const TGameMap& map, const Place& place);

// The heroes whose definition the map changes.
std::vector<THeroID> customizedHeroes(const TGameMap& map);

// The maps in the campaigns of the two archives, packed as they are there.
struct CampaignMap {
    std::string name;
    std::string data;
};
std::vector<CampaignMap> campaignMaps();
std::auto_ptr<TGameMap> load(const CampaignMap& map);

void maps();
void edits();
void captions();
void pictures(const std::string& folder);

}

#endif
