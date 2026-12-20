#ifndef ERA_CAREER_H
#define ERA_CAREER_H
class hero;
namespace Era {
struct Career;
enum CareerField {
    ChosenPath=28, DelayedChoice, ClassMedals, ActivePath, ActiveLevel,
    CommanderPath, CommanderKills, CareerSize
};
bool advancedClasses();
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
