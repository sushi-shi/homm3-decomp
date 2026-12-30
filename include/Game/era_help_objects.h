#ifndef HOMM3_ERA_HELP_OBJECTS_H
#define HOMM3_ERA_HELP_OBJECTS_H
// The creatures, artifacts, heroes, spells, skills and towns of the help window.
#include <string>
#include <vector>

class type_text_scroller;

namespace Era {
// With the numbers that the help uses in its search and its settings.
enum HelpTable {
    HelpNoTable = 0,
    HelpCreatures = 102, HelpArtifacts = 103, HelpTowns = 104, HelpHeroes = 107, HelpSkills = 108, HelpSpells = 109
};

enum { BattleSpells = 1, AdventureSpells, SpellsOfCreatures };   // the options of the first filter of the spells

struct HelpObject {
    enum { Facets = 2, NoOption = 0 };
    int id;
    std::string name;
    unsigned categories;    // a bit for each, category 1 is bit 0. A spell can have two schools
    int level;              // from 0, -1 for none
    int facets[Facets];     // the options it has in the two filters, from 1
    int town;               // of a creature
    const char* sprite;     // its small picture
    int frame;
};

// The menu can show the selected mod before the map runs its scripts.
bool previewClassHelp();
// A picture shared by an article and its search preview.
bool helpBitmapSize(const char* name, int& w, int& h);
// A scrollable document or a preview of it.
type_text_scroller* articleText(const char* body, int x, int y, int w, int h);
// The text at a place below "help.".
std::string helpText(const char* place);
// The part of its texts below "help.", such as "creatures".
const char* helpTableName(int table);
const std::vector<HelpObject>& helpObjects(int table);
const HelpObject* helpObject(int table, int id);
std::string helpTitle(const std::string& name, int id);
// Not to be found in the scenario that is open.
bool objectBanned(int table, int id);
// The back of a spell's picture, by its first school. NULL without one.
const char* spellBack(int id);
// Opens the card. "held" shows it for as long as the right button is down. False if there is
// no such object.
bool showHelpObject(int table, int id, bool held);
// A search preview has the first illustration and the text of the article.
void previewHelpArticle(const std::string& title, const std::string& mod, const std::string& text,
                        const std::string& picture, int frame);
}
#endif
