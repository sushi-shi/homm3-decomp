#ifndef HOMM3_ERA_CAVE_H
#define HOMM3_ERA_CAVE_H
class hero;
class army;
class combatManager;
class NewmapCell;
struct type_point;
namespace Era {
struct Visit;
struct VisitResult;
void caveOffers(Visit& e);
void caveJournal(Visit& e, VisitResult& r);
bool caveJob(hero* who, const Visit& e, const VisitResult& r);
struct CaveSale;
struct CaveSaleResult;
bool caveOffer(hero* who, const NewmapCell* cell, const type_point& point,
               CaveSale& offer, CaveSaleResult& result);
void caveSale(hero* who, const NewmapCell* cell, const type_point& point, bool human);
void caveMorning(int owner);
void caveRound(combatManager& battle);
void caveStrike(army* attacker, army* defender);
void caveSpell(combatManager& battle, int spell, int hex);
void cavePoison(combatManager& battle, int hex);
}
#endif
