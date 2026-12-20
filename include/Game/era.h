#ifndef HOMM3_ERA_H
#define HOMM3_ERA_H

#include <string>

class army;
class hero;
struct TCreatureTypeTraits;

// Game-facing entry points. The Win32 DLL sees only the records in
// era/schema.py. All decisions about live game state remain on this side.
namespace Era {
void endScenario();
void beginScenario(bool loading);
void newGame();
void configureTraits();
void restoreTraits();
void endTurn();
int hillFort(int type);
int hitPointBonus(const hero* owner, int type, int original);
void tentHealing(const hero* owner, int count, int& low, int& high);
bool specialty(int level, int type, TCreatureTypeTraits& t);
float necromancy(int rank, float base);
bool raiseOwnDead();
int siegeDamage(const hero* defender, int damage, bool moat);
bool meleeAction(army* stack, std::string& message);
int armorBonus(int level);
bool allowTownless();
int maxHeroes();
int maxSkills();
bool tavernPreview();
bool artifactInfo();
bool singleSlot();
bool pagedSkills();
int heroSkills(hero* current, int requested, int* visible, int& totalPages);
enum NameKind { HeroName, TownName };
bool nameHint(NameKind kind, int owner, const char* name, char* hint);
bool rename(NameKind kind, int owner, const char* name, std::string& result);
int learningStone(int level);
enum SaveKey { Autosave, ShortcutS, ShortcutF5 };
bool saveGame(SaveKey key);
}

#endif
