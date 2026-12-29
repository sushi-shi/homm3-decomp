#ifndef HOMM3_ERA_TRAINING_H
#define HOMM3_ERA_TRAINING_H
class hero;
class armyGroup;
class combatManager;
namespace Era {
struct HeroLevel;
struct HeroLevelResult;
struct LevelPlan;
void describeStudy(const hero* who, HeroLevel& level);
bool studySpell(hero* who, LevelPlan& plan, const HeroLevel& level, const HeroLevelResult& result);
void skillWeek(hero* who, bool human);
void skillMorning(int owner);
void disarmVisible(combatManager& battle);
void disarmRound(combatManager& battle);
int tacticsSpeed(const hero* who);
bool replaceTactics();

class Disarmed {
    const hero* leader;
    armyGroup* group;
    int before[7], after[7];
public:
    Disarmed();
    void apply(const hero* who, armyGroup* target);
    void restore();
    // The next fight shows the light and the message once more (75 wog 454, 493).
    void again();
};
}
#endif
