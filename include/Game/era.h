#ifndef HOMM3_ERA_H
#define HOMM3_ERA_H

#include <string>
#include "fixed_ints.h"
#include "heroid.h"

class army;
class combatManager;
class hero;
class mine;
class playerData;
class generator;
class town;
class TAbstractFile;
struct type_point;
class NewmapCell;
class iconWidget;
struct TCreatureTypeTraits;

// Game-facing entry points. The Win32 DLL sees only the records in
// era/schema.py. All decisions about live game state remain on this side.
namespace Era {
unsigned short roll16();
// VR:T: a number from a generator that the game does not use.
int __cdecl randomApart(int low, int high);
int scriptSeed();
// Append one line to era.log.
void __cdecl report(const char* message);
// Keeps the failure of a handler until tellFailures(), which needs a moment when a window can open.
void scriptFailed(const char* failure);
void tellFailures();
void prepareResources();
void clearState();
void clearMapState();
// The destination seat comes from the new campaign placeholder. Its owner
// and enabled scripts may both differ from those at the previous victory.
struct CampaignActor;
bool campaignActor(CampaignActor& actor, const hero& source, const hero* recipient, int owner);
void carryHero(const hero& source);
void transferHero(const hero& source, const hero& recipient, int owner);
bool saveState(TAbstractFile* out);
bool loadState(TAbstractFile* in, bool allowModules = true);
void startMemory();
void readInstructions();
void mapComplete();
// The scripts of the first day. Alone or at one computer they run when the map is
// on the screen, in a network before the host sends the game to the others.
void firstDay();
bool landMap();
int choose(const char* question, const char* const* choices, int count);
int monsterMood(const NewmapCell& cell);
void announceMonster(NewmapCell* cell, const type_point& point);
int monsterGiftAt(const type_point& point);
int discount(const hero* who);
void bargainMonster(const hero* who, NewmapCell* cell);
void mapRules(bool loading);
void waterRules(int surface, int water);
void configureMovement();
void replaceSailingLessons();
void replaceNavigators();
void restoreNavigators();
void changeNavigation(int id, const char* text);
void landSkills(hero* who);
int terrainCost(int surface, int mastery, int ordinary, const hero* traveler = NULL);
int seaMovement(int rank, int ordinary, int base, int specialty);
int board(const hero* who);
void newDay();
void tavernArmies(int player);
void updateExchange();
// The creature of the next window that a held right button shows moves.
void animateView(iconWidget* sprite, int creature);
// View Earth and View Air of today, one more than the skill, 0 without the spell.
int worldSight(int player, bool air);
void rememberSight(int player, bool air, int level);
void setupTown(town& site);
int upgradedMonster(int type, int ordinary, bool mapSetup);
void endScenario();
// A new map reads the profile. A saved map can supply its original choice of scripts instead.
int currentCampaignId();
bool beginScenario(bool loading, const std::string& savedChoice = std::string());
void newGame();
void configureTraits(bool persistentRanks);
void lateClasses();
void describeArtifact(int id);
const char* plainSkillName(int id);
// Borrowed until the corresponding game or menu closes.
const char* providerId(const char* role);
bool nextProvider(const char* role);
// A missing feature reads as -1. A change lasts for this map.
int moduleSetting(const char* module);
// The same, and between the scenarios the setting for the next one.
int chosenModule(const char* module);
void changeModuleSetting(const char* module, int value);
void restoreTraits();
void endTurn();
void handOver(int from);
void startTurn(int player);
// Permanent gains stop at the displayed maximum. Temporary effects that
// the game has to reverse may impose a lower ceiling.
int primaryCap();
int primaryRoom(const hero* who, int primary, int limit = 249);
int studyBuildings(const town* site, int& guild);
void prepareRecovery();
bool restoreMana(int& refillItem);
void finishRecovery();
int recoveryBonus(const hero* who, bool display, int ordinary = 0);
int manaWell(const hero* who);
int manaRate(const hero* who, int guild, bool well);
// Adds the hint to gText and returns the points of the next night.
int manaHint(const hero* who, bool map = false);
int hillFort(int type);
int hitPointBonus(const hero* owner, int type, int original);
void tentHealing(const hero* owner, int count, int& low, int& high);
bool specialty(int level, int subject, int type, TCreatureTypeTraits& t);
float necromancy(int rank, float base);
float necromancyGrail(const hero& who);
float elementalOrb(const hero& who);
int specialtyAmount(const hero& who, int base);
int specialtyAmount(const hero& who, int base, int ordinary, int targetLevel);
int siegeDamage(const hero* defender, int damage, bool moat);
int unarmedSpeed();
int searchDistance();
void startAI();
void heroMeeting(hero* first, hero* other, bool human);
void prepareArmy(hero* who, bool tavern);
void returnToTavern(hero* who);
void focusAI();
int aiTownValue(int player, int townId);
void capTown(town& site);
void capTowns(int player);
bool townEstates();
bool haveWorkers();
int townIncome(const town& site, int base);
int estatesBonus(const hero& who);
bool workers(town& site);
void treasury(town& site, int newOwner, bool visible);
void initMines();
void drainMines();
bool depleted(int index);
bool mineHint(int index);
int mineLife(int width, bool underground);
int artifactSpell(int id);
int artifactBonus(int id, int skill);
bool freeAttack(const hero* who);
int packMobility(const hero* who, bool sea);
int packIncome(const hero* who, int id);
bool allowTownless();
int maxHeroes();
std::string guildProgress(int player, int guilds);
int maxSkills();
int skillPages();
struct LevelDialog;
const LevelDialog& levelDialog();
// How many secondary skills the window of a hero shows, eight or ten.
int shownSkills();
bool tavernPreview();
bool artifactInfo();
bool speciesTraining();
bool singleSlot();
bool pagedSkills();
bool captureMachines();
bool canLearnInBattle();
int expertResistance();
// A confirmed proposal to spend the remaining mana on a stronger hit.
// A cast holds its own copy, including when another spell resolves inside it.
struct CastCharge {
    int damage;
    int effect;
    int flashes;
};
class Cast {
public:
    static CastCharge prepare(const combatManager& battle, int spell, int hex, int mastery);
    Cast(const hero* who, int spell, const CastCharge* charge = 0);
    ~Cast();
    int quantity(const combatManager& battle, int power, int level, int ordinary, const int* counts = 0) const;
    static bool active(int spell);
    static const hero* source();
    static bool chargeHit(const combatManager& battle, const hero* caster, int spell, const army& target, i32& damage);
private:
    const hero* m_who;
    int m_spell;
    CastCharge m_charge;
    Cast* m_previous;
};
bool goodMorale(int score);
bool badMorale(int score);
// The WoG mod's plugins patch the engine in every ERA game, whatever
// options are chosen. True while an ERA profile is loaded.
bool plugins();
// ERA uses unsigned milliseconds since the last poll even across tick wrap.
bool pollDue(u32 now, u32& last);
// Whether games will have them: before a scenario is open.
bool installed();
// The setting that a module has in the next game, "standard" if era.cfg names none, or -1 if
// the module does not run. For the menus, where moduleSetting knows nothing yet.
int nextSetting(const char* module, int standard = 1);
bool specialCreature(int subject, int unit);
void lookAround(const hero* who);
void townLesson(hero* first, hero* second);
int luckLimit(int luck);
int moraleLimit(int morale);
int stackDamage(const army* attacker, const army* defender, int damage, bool ranged, bool simulated);
// A devour request is provisional until the defender takes lethal damage.
int physicalDamage(const army* attacker, const army* defender, int damage, bool ranged, bool indirect,
                   bool& lands, int* preyHp = NULL, bool* blind = NULL);
bool avoidSpell(const army* target, bool indirect);
// A stack order is checked at the cursor and again when it is committed.
bool stackAction(army* who, army* target, bool computer, bool apply, std::string* hint,
                 int* cursor = NULL, int* selection = NULL);
bool hasStackOrders();
bool autoAction(army* who);
void afterHit(army* attacker, army* defender, bool ranged, int devoured = 0);
bool strikeResponse(army* attacker, army* defender, bool ranged);
void afterMelee(army* attacker, army* defender);
void meleeHit(army& attacker, army& defender);
bool firstSpellTargetLives(const combatManager& battle, int hex);
void castAs(const army& who, int spell, int hex, int mastery, int power, bool look);
const army& spellCasterSlot(const combatManager& battle);
// While a creature casts, the side is that of the creature.
class CasterSide {
    combatManager* m_battle;
    unsigned m_attempt;
    int m_control, m_group, m_index;
    CasterSide(const CasterSide&);
    CasterSide& operator=(const CasterSide&);
public:
    CasterSide(combatManager& battle, int kind);
    ~CasterSide();
    static int depth();
};
// While a stack strikes back, it is the acting one. turnStack() is still the stack
// whose turn it is.
class Answer {
    combatManager* m_battle;
    unsigned m_attempt;
    Answer(const Answer&);
    Answer& operator=(const Answer&);
public:
    explicit Answer(const army& striker);
    ~Answer();
};
bool answering();
const army* turnStack();
THeroID listedHero(const playerData* player, int row);
int listedTown(const playerData* player, int row);
int locatorRow(const playerData* player, bool towns, int id);
bool reorder(playerData* player, bool towns, int first, int selected, int modifiers);
bool divest(NewmapCell* cell);
int townUpgrade(const town* site, int unit, int ordinary);
bool necromancyDisabled(int id);
void countSkills(int player);
void recountSkills(hero& who);
enum NameKind { HeroName, TownName };
struct RenameResult;
bool requestName(NameKind kind, int owner, const char* name, RenameResult& result);
bool nameHint(NameKind kind, int owner, const char* name, char* hint);
bool rename(NameKind kind, int owner, const char* name, std::string& result);
enum SaveKey { Autosave, ShortcutS, ShortcutF5 };
bool allowedSaveSlot(const char* name);
bool saveGame(SaveKey key);
// People at several computers. Scripts do not run there. They do in a hot seat game.
bool network();
bool takeEndTurnClick();
// Plugin: shows the route again when the hero may move farther or less far.
void refreshRoute();
}

#endif
