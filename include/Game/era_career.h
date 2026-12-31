#ifndef ERA_CAREER_H
#define ERA_CAREER_H
class hero;
struct type_movement_constants;
class NewmapCell;
class town;
class armyGroup;
namespace Era {
// The last level that a hero reaches in the usual way.
enum { HighestLevel = 74 };
// What the ranks of the skills give for this scenario, see `rules:skillPower`.
void plainSkillPower();
bool setSkillPower(int skill, int rank, int amount);
int skillValue(const hero* h, int skill, int original);
float skillPercent(const hero* h, int skill, float original);
float skillSpecialty();
int spellLimit(const hero* who);
int movementBySpeed(const hero& who, const type_movement_constants& table, int slowest);
int teachLevel(const hero* who);
int learnLevel(const hero* who);
int raisedCreature(const hero* h, int original);
float raisingFactor(const hero* h, float power);
int skillRanks();
bool classMedia();
int volleyRange(const hero* who);
int unite(const hero* who, int alignments);
void noteStride(hero* who);
// A hero who is made anew has no history.
void resetCareer(int id);
void classTemplates(bool restore);
void tableHeroes();
int skillRank(const hero* who, int skill);
void changeSkillLevel(const hero* who, int skill, int level);
void setRank(hero* who, int skill, int level);
const char* rankName(int rank);
int skillOffer(int skill, int rank);
int offeredSkill(int offer);
int offeredRank(int offer);
const char* offerText(int offer);
int offeredFrame(int offer);
const char* skillSheet(const char* name);
const char* skillText(const hero* who, int skill);
struct LevelPlan;
bool rankedLevel(hero* who, LevelPlan& plan, const char* note, const int* offered);
}
#endif
