#ifndef HOMM3_ERA_OPTIONS_H
#define HOMM3_ERA_OPTIONS_H
#include <vector>

class town;
class hero;
class NewmapCell;
struct type_point;

namespace Era {
struct EngineOptionsResult;
// What the options of WoG's own program are set to, scripts or not.
const EngineOptionsResult& engine();
bool cheatsDisabled();
bool generatedMap();
void configureOptions();
void resetOptions();
void applyArtifactRules();
bool extensionHeroes();
void applyRestrictions(bool loading);
bool guildBan(int spell);
bool optionBan(int id);
void restrictSources();
// "allowed" has a bit for each type of town that may stand there.
bool changeNeutralTown(town& city,int allowed);
void changeNeutralTowns();
// The trainer watches every construction. WoG 228 counts purchases only.
void trainerBuilding(town& city);
void construction(town& city,int building);
// Recruits go into the garrison. The seven basic dwellings come first, then
// the upgraded ones.
int recruitRoom(town& city,int unit);
int recruitPlaces(town& city);
bool recruitAt(town& city,int dwelling,int count);
std::vector<int> skillsInOrder(const hero& who);
bool arrangeSkills(hero& who, const int* skills, int count);
const char* signLine(const NewmapCell& cell,const type_point& p);
enum MessageTopic { SorceryNotice, CardsNotice, CombatNotice };
bool showMessage(int owner,MessageTopic topic);
}
#endif
