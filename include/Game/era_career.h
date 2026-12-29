#ifndef ERA_CAREER_H
#define ERA_CAREER_H
class hero;
class NewmapCell;
class town;
class armyGroup;
namespace Era {
struct Career;
struct Adventurer;
struct CareerRatesResult;
const CareerRatesResult& rates(int rank);
void adventurer(const hero* who, Adventurer& info);
int skillValue(const hero* h, int skill, int original);
float skillPercent(const hero* h, int skill, float original);
float skillSpecialty();
int recoverPoints(const hero* who);
int minimumMovement(const hero* h, int base);
void meetScholar(hero* h, hero* other);
int teachLevel(const hero* who);
int learnLevel(const hero* who);
int raisedCreature(const hero* h, int original);
float raisingFactor(const hero* h, float power);
bool chooseUndead(hero* h);
bool deployTactics();
bool classicDiplomacy();
enum CareerField {
    ChosenPath=28, DelayedChoice, ClassMedals, ActivePath, ActiveLevel,
    CommanderPath, CommanderKills, NecroTarget, AncientTraining,
    InheritedPath=AncientTraining+8, OfficerSpellId, SecondPassive,
    SpellPurchase, MachineUpgrades=SpellPurchase+70,
    ServiceBonus=MachineUpgrades+24, ResistanceBonus, RelicClaims, SetVictories,
    Discoveries=SetVictories+3, SpellProgress=Discoveries+6, SpellUpgrade=SpellProgress+70,
    DruidMemory=SpellUpgrade+70, ArrowWins=DruidMemory+15, BattlesWon, HeroesDefeated, CareerSize
};
bool advancedClasses();
int volleyRange(const hero* who);
int unityBonus(const hero* who);
bool timeMarket(town& city);
int adventureStep(hero* who,NewmapCell* cell,int cost);
void bankMedal(hero* who,bool human);
void snapshotStock(int player);
void claimStudy(hero* who,int object,const int* before,bool announce);
void nobleVisit(hero* who,town& site,bool enemy,bool announce);
void nobleGuests(town& site);
void skillLoot(hero* who,armyGroup* troops,const int* units,const int* counts,bool attack,bool enemy);
int careerValue(int id, int field);
void setCareerValue(int id, int field, int n);
void moveCareer(int id, bool restore);
void resetCareer(int id);
void classTemplates(bool restore);
int skillRank(const hero* who, int skill);
void setRank(hero* who, int skill, int level);
void resetRank(hero* who, int skill);
const char* rankName(int rank);
const char* skillText(const hero* who, int skill);
void getCareer(const hero* who, Career& state);
void reviewCareer(hero* who, bool interactive);
const char* occupation(const hero* who);
bool careerInfo(hero* who, int view);
void prepareLevel(hero* who, int& primary, signed char* levels);
bool careerPromotion(hero* who, int primary, int first, int second, const signed char* levels);
}
#endif
