#ifndef HOMM3_ERA_H
#define HOMM3_ERA_H

#include "fixed_ints.h"

#include <string>

class army;
class hero;
class mine;
class playerData;
class generator;
class town;
class TAbstractFile;
struct type_point;
class NewmapCell;
struct TCreatureTypeTraits;

// Game-facing entry points. The Win32 DLL sees only the records in
// era/schema.py. All decisions about live game state remain on this side.
namespace Era {
unsigned short roll16();
void prepareResources();
void clearState();
void clearMapState();
void carryHero(int id);
void transferHero(int id);
bool saveState(TAbstractFile* out);
bool loadState(TAbstractFile* in);
void beginMap();
bool landMap();
int choose(const char* question, const char* const* choices, int count);
void seedMonster(NewmapCell* cell, const type_point& point);
void announceMonster(NewmapCell* cell, const type_point& point);
enum MonsterOutcome { Won, Released, Joined };
void encounter(hero* who, NewmapCell* cell, const type_point& point,
               int count, MonsterOutcome outcome, bool human);
bool lootReminder(int owner);
bool exchange(hero* who, int subtype, bool human);
int discount(const hero* who);
int disposition(const hero* who, int original);
void mapRules();
void waterRules(int surface, int water);
void configureMovement();
void replaceNavigators();
void restoreNavigators();
void changeNavigation(int id, const char* text);
void landSkills(hero* who);
int terrainCost(int surface, int mastery, int ordinary);
int seaMovement(int rank, int ordinary, int base);
int board(const hero* who);
void newDay();
void setupTown(town& site);
void setupDwelling(generator& site);
void treasure(NewmapCell* cell);
void shrine(hero* who, const type_point& point, int level);
bool useMonolith(int owner, bool human);
void endScenario();
void beginScenario(bool loading);
void newGame();
void configureTraits();
void restoreTraits();
void endTurn();
bool levelUp(hero* who, int primary);
bool primaryClick(hero* who, int primary);
bool spendPrimary(hero* who, int primary, int amount);
void studyMovement(int player);
bool studyMovement(hero* who, bool inTown, int survivors);
bool restoreMana();
int manaWell(const hero* who);
int manaRate(const hero* who, int guild, bool well);
bool manaHint(const hero* who, bool map = false);
int hillFort(int type);
int hitPointBonus(const hero* owner, int type, int original);
void tentHealing(const hero* owner, int count, int& low, int& high);
bool specialty(int level, int type, TCreatureTypeTraits& t);
float necromancy(int rank, float base);
bool raiseOwnDead();
int siegeDamage(const hero* defender, int damage, bool moat);
bool meleeAction(army* stack, std::string& message);
int unarmedSpeed();
int searchDistance();
void startAI();
void heroMeeting(hero* first, hero* other, bool human);
void prepareArmy(hero* who, bool tavern);
void returnToTavern(hero* who);
void focusAI();
int aiTownValue(int player, int townId);
void capTown(town& site);
bool townEstates();
const char* workerButton();
const char* workerEmpty();
int townIncome(const town& site, int base);
void economyHint(const hero* who, int skill);
bool workers(town& site, bool popup);
bool hireWorkers(town& site, int slot, bool confirm);
void treasury(town& site, int newOwner, bool visible);
void initMines();
void drainMines();
bool depleted(int index);
void mineHint(int index);
int mineLife(int width, bool underground);
int armorBonus(int level);
int artifactSpell(int id);
int artifactBonus(int id, int skill);
bool freeAttack(const hero* who);
int packMobility(const hero* who, bool sea);
int packIncome(const hero* who, int id);
bool allowTownless();
int maxHeroes();
int maxSkills();
bool tavernPreview();
bool artifactInfo();
bool singleSlot();
bool pagedSkills();
bool captureMachines();
bool discardMachine(hero* who, int slot);
bool canLearnInBattle();
bool criticalMagic();
int expertResistance();
void suppressMagic(const hero* left, const hero* right);
int schoolLevel(const hero* who, int level);
int manaArrow(const hero* caster, bool computer, bool visible);
int magicDamage(const hero* caster, const hero* target, int spell, int base,
                int damage, bool* critical);
class Cast {
public:
    Cast(const hero* who, int spell);
    ~Cast();
    static bool active(int spell);
    static const hero* source();
private:
    const hero* m_who;
    int m_spell;
    const Cast* m_previous;
};
int fortune(int score);
int physicalDamage(const army* attacker, const army* defender, int damage,
                   bool ranged, bool simulated, bool* devour, bool indirect = false);
bool avoidSpell(const army* target, bool indirect);
army* intercept(army* target, int side, int& secondary);
bool maneuver(army* who, int destination, bool human);
bool toggleMode(army* who);
bool stackAction(army* who, army* target, bool computer, bool apply, std::string* hint);
bool autoAction(army* who);
int machines(const hero* who);
void repair(hero* who, int before, bool human);
void afterHit(army* attacker, army* defender, bool ranged, int previousHp, bool devoured);
bool counter(army* attacker, army* defender, bool ranged);
void afterMelee(army* attacker, army* defender);
void growArmy(hero* who, int week);
void transferRecruits(generator& source);
bool reorder(playerData* player, bool towns, int first, int selected, int modifiers);
bool divest(NewmapCell* cell);
bool study(town& current);
bool studySpell(hero* who, int spell, i32& gold, int price);
int townUpgrade(const town* site, int unit, int ordinary);
bool skillClick(hero* who, int skill);
bool necromancyDisabled(int id);
int heroSkills(hero* current, int requested, int* visible, int& totalPages);
enum NameKind { HeroName, TownName };
struct RenameResult;
bool requestName(NameKind kind, int owner, const char* name, RenameResult& result);
bool nameHint(NameKind kind, int owner, const char* name, char* hint);
bool rename(NameKind kind, int owner, const char* name, std::string& result);
int learningStone(int level);
enum SaveKey { Autosave, ShortcutS, ShortcutF5 };
bool saveGame(SaveKey key);
}

#endif
