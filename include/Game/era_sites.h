#ifndef HOMM3_ERA_SITES_H
#define HOMM3_ERA_SITES_H

class hero;
class town;
class army;
class NewmapCell;
struct type_point;

namespace Era {
bool hasTemplate(int kind, int subtype);
void addTown(const type_point& gate,int faction,int owner,const char* name,int guild,int fort);
bool editingWorld();
void moveMonster(int id, int data, const type_point& point);
bool replaceSite(NewmapCell* cell, const type_point& point, int kind, int subtype, int extra);
int randomArtifact(int category, bool monster);
bool veil();
int visionUnit();
int veilMorale();
bool visitCover(hero* who, const NewmapCell* cell, bool visible);
bool covered(const hero* who);
void startSiege(hero* attacker, const town* site);
void endSiege(hero* attacker, hero* defender);
int siegePenalty(const hero* who);
bool dragonTowns();
bool buildTown(hero* who, NewmapCell* cell, const type_point& point, bool ask);
bool seedSites();
void seedBank(NewmapCell* cell, const type_point& point);
void enterBank(const type_point& point);
void leaveBank();
bool freeJoin(const hero* who, int disposition, const type_point& point);
struct DwellingStock {
    int types[4];
    int details[4];
};
struct DwellingHintResult;
bool dwellingStock(NewmapCell* cell, hero* selected, int player,
                   DwellingStock& stock, DwellingHintResult& result);
bool dwellingHint(NewmapCell* cell, hero* selected, int player);
void seedSite(NewmapCell* cell, const type_point& point);
bool harvest(NewmapCell* cell, int visitor, bool visible);
void siteHint(const NewmapCell* cell, int player, bool popup);
enum ScholarLesson { StandardLesson, Stay, Learned };
ScholarLesson scholar(hero* who, NewmapCell* cell, bool ask);
bool skeleton(hero* who, NewmapCell* cell, const type_point& point);
void guard(army& stack);
void reinforce(army* who);
}

#endif
