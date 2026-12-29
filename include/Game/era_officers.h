#ifndef HOMM3_ERA_OFFICERS_H
#define HOMM3_ERA_OFFICERS_H
class hero;
class army;
class combatManager;
namespace Era {
struct Commander;
struct CommanderStats;
struct CommanderStatsResult;
struct Officer;
struct OfficerLessonResult;
struct Adventurer;
struct HeroLevel;
struct HeroLevelResult;
void forgetOfficer(int heroId);
void officerStats(const hero* who, CommanderStats& stats);
void beginOfficers();
void joinOfficer(army* a, hero* who, const Officer& officer, const CommanderStatsResult& stats);
// The commander's class, for officerIn only while it stands.
bool officerIn(int side, Officer& officer);
bool officerState(int side, Officer& officer);
bool officerOf(const hero* who, Officer& officer);
// A hero without a Commander gets the numbers of a new one.
bool officerRecord(hero& who, Commander& c, Officer& officer);
bool tentOfficer(int side, Officer& officer);
army* officerStack(int side);
// Fire lessons do not consume ordinary battle credits.
void officerCredit(int side);
void officerLesson(int side);
// After an action: the cast of a commander may count as a defeated stack.
void officerLearns(int side);
void officerTaught();
// Reset temporary effects when the engine reuses a battlefield slot.
void clearOfficerSlot(const army& stack);
void officerAuras(combatManager& battle,bool opening);
void officerTurn(combatManager& battle);
// The battles a hero has won with the items of the commander.
void officerWear(hero* who);
void officerSecrets(hero* const* sides);
void officerOpal(const hero* who);
void describeOfficer(hero* who, HeroLevel& level);
// Both kinds of level-up grant a single, bounded class lesson.
bool validOfficerLesson(const Commander& npc, const Adventurer& leader, const OfficerLessonResult& lesson);
void applyOfficerLesson(int heroId, int former, const OfficerLessonResult& lesson);
bool checkOfficer(const HeroLevel& level, const HeroLevelResult& result);
void applyOfficer(hero* who, const HeroLevel& level, const HeroLevelResult& result);
void finishOfficer(int side);
void castOfficer(int spell, int hex, int quantity, int mastery);
bool officerCloseShot(const army* a);
// Heals a stack that had "count" creatures and "lost" hit points.
void nourish(army& a, int count, int lost, int amount);
bool officerCast(army& a, int hex, int id, int power);
int officerQuantity(int spell,int raw);
// The spell an Arch Mage or a Warden casts.
bool studySpell(hero* who,bool battle);
void resetSecretClasses();
// The secret classes this player has found, 1 the Fire Mage and 2 the Ancient.
int secretClasses();
// The messages for the first game with Advanced Classes.
void greetings();
bool officerSpells(combatManager& battle,int hex);
// The words for a right click on a commander, side -1 outside a battle.
bool officerNote(hero* who,int side,int speed,char* text);
const char* stackDescription(const army* a);
void officerClue(int number);
}
#endif
