#ifndef HOMM3_ERA_HELP_H
#define HOMM3_ERA_HELP_H
#include <string>
#include <vector>

#include "era.h"
#include "era_choices.h"
#include "town_type.h"

class heroWindow;

// The help of the mods, "ERA_HelpDialog.era": what they write about themselves, their keys,
// and catalogues of the creatures, artifacts, heroes, spells, skills and towns.
namespace Era {
// A query matches words in a title or a catalogue number. Articles and
// hotkeys have no catalogue number.
class HelpQuery {
    std::vector<std::string> m_words;
    int m_number;

public:
    explicit HelpQuery(const std::string& query);
    bool matches(const std::string& title, int id = CatalogIdNone) const;
};

// Opens it over the window that is open. Does nothing while it is open already.
void helpWindow();
// A quick view belongs to a town or a garrison. F1 uses the town type
// only while a quick view of this kind is on top.
void helpAboutTown(const heroWindow* view, int townType = eTownNeutral);
int townForHelp(const heroWindow* top);
}
#endif
