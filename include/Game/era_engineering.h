#ifndef HOMM3_ERA_ENGINEERING_H
#define HOMM3_ERA_ENGINEERING_H
class hero;
namespace Era {
struct Engineering;
struct EngineeringChange;
struct HeroLevel;
struct HeroLevelResult;
bool canUpgrade(const Engineering& plan,const EngineeringChange& edit);
void describeLessons(hero* who,HeroLevel& level);
bool checkLesson(const HeroLevel& level,const HeroLevelResult& result);
void applyLessons(hero* who,const HeroLevel& level,const HeroLevelResult& result);
void engineering(const hero* who,Engineering& plan);
struct GearDetails;
void snapshotGear(const hero* who,GearDetails& gear);
int upgradeRank(const hero* who,int id);
int supplyDistance(const hero* who);
int supplyMana(const hero* who);
// Good morale is certain for whoever has any.
bool machineMorale();
void clearCare();
}
#endif
