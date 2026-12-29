#ifndef HOMM3_ERA_LANDMARKS_H
#define HOMM3_ERA_LANDMARKS_H

#include "fixed_ints.h"

class hero;
class town;
class combatManager;
class NewmapCell;
class army;
class NewfullMap;
struct type_point;

namespace Era {
struct LandmarkView;
struct SpeciesImprovement;
struct Visit;
struct VisitResult;
void locate(Visit& e, const VisitResult& r);
bool matchesTarget(const Visit& e);
bool visitArtifactBan(int id);
int cachedMithril(const NewmapCell* cell);
bool prepareResourcePile(NewmapCell* cell);
bool isMithrilPile(const NewmapCell* cell);
extern i32 g_mapInMemory;
i32 mithrilWorth(const NewmapCell* cell, const double* weights, i32 fight);
int takeMithril(hero* who, NewmapCell* cell);
void resetSpecies();
void loadSpecies();
void describeSpecies(Visit& e, const hero& who);
bool canImproveSpecies(const hero& who, const Visit& e, const SpeciesImprovement& gain);
void improveSpecies(hero& who, const Visit& e, const SpeciesImprovement& gain);
void groundDevil(army& stack);
void readLandmarks(NewfullMap& map);
void configureLandmarks();
void clearLandmarkHistory(int heroId);
bool attachedLandmark(int object, bool replace);
bool ownsAttachment(int attach, const char* module);
void seedChests();
void seedEarlySites();
void startSites();
void joinArmy(hero* who, int type, int count, bool human);
void reopenLandmarks();
// The tavern takes part in the visits under a number no landmark has.
enum { eTavernSite = 98 };
// What the schools teach today.
void prepareLessons(int period);
void applyChestCurses(combatManager& battle);
void expireSkills();
int schoolMastery(const hero* who, int skill);
void castPrayers(combatManager& battle);
bool recordPowerLoss(const hero& who, int amount);
int innateSkill(const hero* who, int skill);
struct TownOrders;
struct TownOrdersResult;
bool describeOrders(TownOrders& orders, hero* who, town* city, bool human, bool garrison);
bool fulfillOrder(hero* who, town* city, const TownOrders& orders, const TownOrdersResult& result);
bool visitStep(hero* who, Visit& e, VisitResult& r);
// Only the awarding visit can ask to give a prize back. The host tracks
// the actual destination through the question, never a saved slot index.
struct VisitPrize {
    int id, slot;
    bool worn;
};
bool applyVisit(hero* who, const Visit& e, const VisitResult& r, VisitPrize* prize = 0);
// An offered town remains valid while its identity and owner still match.
struct TownChoice {
    int id, x, y, z, type, owner;
    town* resolve() const;
    bool before(const TownChoice& other) const;
};
bool mirrorDestination(const hero& who, TownChoice& chosen);
void mirrorArrival(const hero& who, int townId);
bool isMarketOfTime(const NewmapCell* cell);
void describeLandmark(LandmarkView& e, const NewmapCell& cell, const hero* who, const type_point& point);
bool landmarkValue(i32& value, const hero& visitor, const NewmapCell& cell, const type_point& point);
bool landmarkHint(char* buffer, const NewmapCell* cell, const hero* who, const char* separator);
void recallPrayer(const hero* who);
}
#endif
