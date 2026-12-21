#ifndef HOMM3_ERA_LANDMARKS_H
#define HOMM3_ERA_LANDMARKS_H

class hero;
class town;
class combatManager;
class NewmapCell;
class NewfullMap;
struct type_point;

namespace Era {
struct Visit;
struct VisitResult;
void locate(Visit& e, const VisitResult& r);
int cachedMithril(const NewmapCell* cell);
bool takeMithril(hero* who, NewmapCell* cell, bool human);
void resetSpecies();
void loadSpecies();
bool improveSpecies(hero* who, const type_point& point, bool human);
void readLandmarks(NewfullMap& map);
void configureLandmarks();
void seedChest(NewmapCell* cell, const type_point& point);
bool openChest(hero* who, NewmapCell* cell, const type_point& point, bool human);
void applyChestCurses(combatManager& battle);
void placeLandmarks();
void expireSkills();
void prepareBlessings(hero* left, hero* right);
void finishBlessings();
void castPrayers(combatManager& battle);
int innateSkill(const hero* who, int skill);
bool orderFromTown(hero* who, town* city, bool human, bool garrison);
bool visitStep(hero* who, Visit& e, VisitResult& r);
bool applyVisit(hero* who, const Visit& e, const VisitResult& r);
bool visitLandmark(hero* who, NewmapCell* cell, const type_point& point, bool human);
bool landmarkHint(char* buffer, const NewmapCell* cell, const char* separator);
}
#endif
