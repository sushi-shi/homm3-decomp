#ifndef HOMM3_ERA_CAVE_H
#define HOMM3_ERA_CAVE_H
#include <string>
#include <vector>
class hero;
class army;
class combatManager;
class NewmapCell;
struct type_point;
namespace Era {
struct Visit;
struct VisitResult;
struct Listener;
void configureJournal();
void journalLessons(int id, int* lessons);
void caveJournal(const Listener& listener, Visit& e, VisitResult& r);
bool caveJob(hero* who, const Visit& e, const VisitResult& r);
int heroNotes(int id, std::vector<std::string>& lines);
void caveTrail(hero* who, const type_point& point);
struct Turn;
struct TurnResult;
void snapshotContracts(Turn& e);
bool settleContract(const Turn& e, const TurnResult& r);
struct BattleStudy;
void describeStudies(const hero& who, BattleStudy& facts);
}
#endif
