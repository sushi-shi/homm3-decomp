#ifndef HOMM3_ERA_COMMANDERS_H
#define HOMM3_ERA_COMMANDERS_H
#include <string>

#include "fixed_ints.h"
class hero;
class town;
class army;
class armyGroup;
class combatManager;
class NewmapCell;
namespace Era {
struct Commander;
struct CommanderStatsResult;
struct Officer;
// The places in the record of a hero's Commander.
enum { CommanderStatus, CommanderFaction, CommanderLevel, CommanderExperience, CommanderAbilities, CommanderLessons,
       CommanderRanks, CommanderGear = CommanderRanks+6, CommanderBattles = CommanderGear+6,
       CommanderSpoils = CommanderBattles+6, CommanderStoneRow, CommanderResistance = CommanderStoneRow+4,
       CommanderFields };
struct CommanderRulesResult;
struct CompanionLesson;
bool describeCompanion(CompanionLesson& pupil, const hero* h, Commander& c);
bool commanderState(hero* who, Commander& c, CommanderRulesResult& config);
bool commanderState(hero* who, Commander& c);
// WoG keeps the numbers of a Commander for every hero. Without a hired one, or
// while the Commanders are off, they are those of a new one with status 0.
void commanderRecord(hero* who, Commander& c);
void saveCommander(int heroId, const Commander& c);
void resetCommander(int heroId);
bool commanderTown(hero* who, town* city, bool human);
int commanderXP(hero* who, int amount, bool interactive, bool initial=false);
// Experience of the hero that waits for the next look at the levels.
void commanderEarns(hero* who, int amount);
int commanderLevels(hero* who);
bool commandersEnabled();
bool enhancedCommanders();
bool isPowerStone(const NewmapCell* cell);
void foundCommanders(bool loading=false);
void grantCommanderSpecialties();
void welcomeBack(int winner);
// The log of a battle begins with the creatures that were sent home.
void tellAbsent(combatManager& battle);
// The title of the window for creatures that a Commander has won over, given out once.
std::string guestTitle();
bool commanderGuards(int heroId);
void equipCommanders(hero* who);
int commanderWorth(const hero* who);
enum { MostWorth = 20000000 };
i32 commandedValue(const armyGroup& group, i32 creatures);
// The button of the hero screen: the window, or with "popup" what it is for.
bool commanderPanel(hero* who, bool popup=false);
// TrainerX and the battlefield open the sheet without commands.
bool commanderSheet(hero* who);
// A creature without a Commander record opens the ordinary experience window.
bool commanderSheet(const army& actor);
bool giveCommander(hero* who, int item);
// CommanderStats.context distinguishes level choices from the hero's panel.
// Querying a planned deployment never changes the Commander already in battle.
enum CommanderUse { commanderPlain, commanderWindow, commanderBattle, commanderEstimate, commanderPromotion };
bool commanderNumbers(hero* who, const Commander& npc, bool enhanced, CommanderStatsResult& stats,
                      CommanderUse use, Officer* officer=NULL, const Officer* previous=NULL);
bool commanderStats(hero* who, CommanderStatsResult& stats, CommanderUse use=commanderPlain,
                    const Officer* previous=NULL);
void beginCommanders();
bool commanderHasRecord(const army& actor);
int commanderAbilities(const army* actor, hero* owner);
int putCommander(combatManager& battle, int side, int index, bool bank);
void commanderRound(army& actor);
void commanderTurn(army& actor);
bool commanderCanCast(const army& actor, int hex);
int commanderSpell(const army& actor);
void commanderCast(army& actor, int hex);
void commanderSecondSpell(combatManager& battle);
int commanderDefense(const army* attacker, int defense);
bool commanderCharge(const army* attacker);
bool commanderBlock(army* recipient);
// The magic power of the commander on this stack's side: 183 and above belong to the defender.
int commanderPower(const army& actor);
int commanderResist(const army* recipient, int damage);
bool revivable(const army* fallen);
bool dreadful(const army* stack);
bool commanderOverWalls(const army* shooter);
bool commanderLongShot(const army* shooter);
bool commanderParalyzes(const army* attacker);
int commanderStare(const army* attacker, const army* target, bool paralyzed);
// The death stare that a script has turned into poison.
bool commanderPoison(const army* a);
void commanderSpellChange(army& actor,int spell);
bool commanderRegen(const army* actor, bool elixir);
bool commanderHeals(const army* actor);
bool commanderBlocks(const army* actor);
int commanderRetals(const army* actor);
bool ballistaMaster(const hero* who);
}
#endif
