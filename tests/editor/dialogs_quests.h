// The tests of the map editor's dialogs of seer's huts and quest guards, with
// their quests and rewards (docs/editors.md), on the maps of the installed
// game:
//
//     homm3_editor_dialogs_quests unchanged | rewritten | edits | captions
//     homm3_editor_dialogs_quests pictures FOLDER
//
// The last one is no test: it writes pictures to look at.
#ifndef HOMM3_TESTS_EDITOR_DIALOGS_QUESTS_H
#define HOMM3_TESTS_EDITOR_DIALOGS_QUESTS_H

#include "map_test.h"

#include "Dialogs/Script.h"
#include "Editor/GameMap.h"
#include "Editor/MapObjectRef.h"
#include "Editor/QuestLocation.h"
#include "Editor/SeersHut.h"

namespace quests_test {

using Step = dialogs::Script::Step;

// The seer's huts and the quest guards of a map.
std::vector<TMapObjectRef> questLocationsOf(const TGameMap& map);
const TQuestLocation& locationAt(const TGameMap& map, const TMapObjectRef& ref);
// nullptr for a quest guard.
const TSeersHut* hutAt(const TGameMap& map, const TMapObjectRef& ref);
std::string nameOf(const TGameMap& map, const TMapObjectRef& ref);

// The number of a quest's kind, which is that of its radio button and of its
// record in the map, and the same of a reward. 0 for none.
i32 kindOf(const TQuest* quest);
i32 kindOf(const TSeersHut::TReward* reward);

// Opens the properties of an object on a copy of the map, as TMapView's
// onEditEditObject and onEditProperties do, plays the step and keeps the copy
// if the dialog says that it changed something. Returns whether it did. The
// step closes the dialog. What it puts into the script is for the dialogs over
// that one.
bool edit(TGameMap& map, const TMapObjectRef& ref, dialogs::Script& script, const Step& step);

// The page that a kind of quest or reward has in the dialog.
dialogs::Dialog& panel(dialogs::Dialog& parent, i32 id);

// The panel and the list of the quests that have one, artifacts and creatures.
struct QuestList {
    i32 kind;
    i32 panel;
    i32 list;
};
extern const QuestList kQuestLists[2];

void edits();

}

#endif
