#ifndef ERA_CAREER_H
#define ERA_CAREER_H
class hero;
struct type_movement_constants;
class NewmapCell;
class town;
class armyGroup;
namespace Era {
struct Career;
struct ClassFacts;
void snapshotClassFacts(const hero& h, ClassFacts& facts);
struct Adventurer;
struct SkillRulesResult;
const SkillRulesResult& rates(int rank);
void adventurer(const hero* who, Adventurer& info);
int skillValue(const hero* h, int skill, int original);
float skillPercent(const hero* h, int skill, float original);
float skillSpecialty();
int spellLimit(const hero* who);
int movementBySpeed(int rank, const type_movement_constants& table, int slowest);
void meetScholar(hero* h, hero* other);
int teachLevel(const hero* who);
int learnLevel(const hero* who);
int raisedCreature(const hero* h, int original);
float raisingFactor(const hero* h, float power);
bool chooseUndead(hero* h);
bool deployTactics();
enum { kMaxCareerPath=255 };
enum CareerField {
    ChosenPath=28, DelayedChoice, ActivePath=31, ActiveLevel,
    CommanderPath, CommanderKills, NecroTarget, AncientTraining,
    InheritedPath=AncientTraining+8, OfficerSpellId, SecondPassive,
    SpellPurchase, MachineUpgrades=SpellPurchase+70,
    ServiceBonus=MachineUpgrades+24, ResistanceBonus, RelicClaims, SetVictories,
    Discoveries=SetVictories+3, SpellProgress=Discoveries+6, SpellUpgrade=SpellProgress+70,
    // 15 free numbers behind the lessons.
    ArrowWins=SpellUpgrade+85, BattlesWon, HeroesDefeated, RingWins,
    OpalVisits, AncientTotal, GearWins,
    // Marks, then for 16 stacks the creature and the ranks of its spells.
    DruidRecord=GearWins+10,
    GoblinGold=DruidRecord+49, TreatmentGold, ChambersTaken, ScoutingGold, BruteGold, EstateGold,
    // Damage the hero has dealt, by weapons and by spells.
    WeaponDamage, SpellDamage,
    // The last chance to find something, the tent's points of the last attack
    // and the health of the last stack a Succubus could have charmed.
    ScoutLimit, TentCapacity, CharmLimit, CareerSize
};
bool hasCareers();
bool classMedia();
bool wornOnce(const hero* who,int artifact);
int volleyRange(const hero* who);
int unite(const hero* who, int alignments);
bool timeMarket(town& city);
void noteStride(hero* who);
void heroSteps(hero* who);
bool guestRecruits(town& site,int item);
void conquestRecruits(hero* who,town& site,int previous);
// Counts the minutes a player at this computer spends on a turn.
void turnClock(int player, bool start);
void snapshotStock(int player);
void spoils(hero* const* sides,const int units[2][7],const int counts[2][7],int winner,bool human);
int careerValue(int id, int field);
void setCareerValue(int id, int field, int n);
void countCareer(int id, int field, int n);
void moveCareer(int id, bool restore);
void resetCareer(int id);
void careerRates();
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
int skillPicture(const hero* who, int skill);
const char* skillSheet(const char* name);
const char* skillText(const hero* who, int skill);
void getCareer(const hero* who, Career& state);
void reviewCareer(hero* who, bool interactive);
// The portraits of the classes on this map.
void chooseClassPictures();
const char* occupation(const hero* who);
bool careerInfo(hero* who, int view, bool popup=false);
bool showHeroNote(const hero* who, int topic, bool popup);
// An offer of this value is left to the game's own draw.
enum { GameOffer=-2 };
struct LevelPlan;
void prepareLevel(hero* who, LevelPlan& plan);
bool careerPromotion(hero* who, LevelPlan& plan, int first, int second);
}
#endif
