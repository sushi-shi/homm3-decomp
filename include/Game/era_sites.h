#ifndef HOMM3_ERA_SITES_H
#define HOMM3_ERA_SITES_H

#include "secondaryskill.h"
#include <bitset>

class hero;
class town;
class army;
class NewmapCell;
class CObjectType;
struct type_point;
struct TownExtra;

namespace Era {
bool hasTemplate(int kind, int subtype);
void addTown(const type_point& gate,const TownExtra& setup);
void addTown(const type_point& gate,int faction,int owner,const char* name,int guild,int fort);
bool editingWorld();
void moveMonster(int id, int data, const type_point& point);
type_point siteEntrance(const type_point& corner, int kind, int subtype, int terrain);
// Anchor the replacement at the live gate. Exact placement also retains
// every closed square of the old building.
bool fitsSite(const NewmapCell& old, const type_point& point, int kind, int subtype, int terrain,
              type_point& corner, bool exact = false);
enum SiteChange { RetypeSite, EraseAndPlace };
bool placeSite(NewmapCell* old, const type_point& corner, int kind, int subtype, int terrain, int extra,
               SiteChange change = RetypeSite);
bool fitsSettlement(const NewmapCell& old, const type_point& gate, int kind, int subtype);
bool replaceSite(NewmapCell* cell, const type_point& point, int kind, int subtype, int extra,
                 SiteChange change = RetypeSite);
void refreshMinePicture(int index);
CObjectType* mineImage(CObjectType* shape);
// Puts a pile of Mithril in place of an object.
bool placeMithril(NewmapCell* cell, const type_point& point, int bars);
// H3Quests_RefreshData: quests to defeat a monster follow a change of its kind.
void refreshQuests();
int randomArtifact(int category);
// Filter before drawing. An empty class yields no prize.
int siteArtifact(int category, const int* excluded = 0);
void holdSpoils(int player, int artifact);
int claimSpoils(hero& visitor);
bool veil();
int disguiseUnit();
int disguiseLevel(bool human, bool network);
int veilTown();
int veilBuilding();
void disguiseHeroes();
int veilMorale();
bool covered(const hero* who);
bool hiddenByCover(const hero* who, int observer);
bool hiddenVisitor(const NewmapCell* cell, int observer);
void startSiege(hero* attacker, const town* site);
void endSiege(hero* attacker, hero* defender);
int siegePenalty(const hero* who);
bool dragonTowns();
bool buildTown(hero* who, NewmapCell* cell, const type_point& point, bool ask, type_point* entrance = 0);
void enterBank(const type_point& point);
void leaveBank();
bool offersFreeJoin(const hero* who, const NewmapCell& cell, const type_point& point);
void ownNeutrals(const type_point& point, int player);
struct JoinPreview {
    int disposition, diplomacy;
    bool free, neverFlee;
};
JoinPreview previewJoin(const hero* who, const NewmapCell& cell, const type_point& point);
struct DwellingStock {
    int types[4];
    int details[4];
    char notice[512];
};
bool dwellingStock(NewmapCell* cell, const type_point& point, hero* selected, int player,
                   DwellingStock& stock);
bool dwellingHint(NewmapCell* cell, const type_point& point, hero* selected, int player,
                  int mouseX, int mouseY, bool underlying = false);
struct HarvestView;
struct HarvestChange;
bool capturesSites();
int siteVision();
void snapshotHarvest(HarvestView& site, const NewmapCell& cell, int visitor);
bool harvestEdits(const HarvestChange& order);
bool checkHarvest(const HarvestView& site, const HarvestChange& order, const NewmapCell& cell,
                  int visitor, int& rows);
// Hand the stock to a player and leave the site empty until its next week.
bool collectHarvest(const HarvestView& site, NewmapCell& cell, int receiver);
void applyHarvest(const HarvestView& site, const HarvestChange& order, NewmapCell& cell, int visitor);
void reportHarvest(const HarvestView& site, const HarvestChange& order, int kind);
void revealSites();
// ERA Scripts 879 draws mills and gardens with the flag of their owner.
void sitePictures();
bool flaggedSite(int type);
int siteHolder(int object);
bool worldSiteFlag(int type, int object, bool explored, int& holder);
// With 879 the harvest, transfers and remote visits share the object's owner.
// PO:O remains available on existing saves and when the option is inactive.
int harvestOwner(const NewmapCell* entrance);
void setHarvestOwner(const NewmapCell* entrance, int owner);
int legacySiteOwner(const NewmapCell* entrance);
void setLegacySiteOwner(const NewmapCell* entrance, int owner);
// Option 879 changes the flags between moves in the other players' replay.
void discardSiteChanges(int removed);
void beginSiteReplay();
bool replaySites(int moves, bool undo);
void endSiteReplay();
// The holder of the flagged place that covers a tile of the small map.
bool siteCovers(const NewmapCell* cell, int& holder);
void siteHint(const NewmapCell* cell, int player, bool popup);
// The name of a kind of object, where ERA has another one than the game.
const char* objectName(int type, const char* name);
// What the hints call an object that has no text of its own.
const char* hintName(const NewmapCell* cell);
// The level of the spell that a shrine gets. "Shrine of Magic Gesture" (SHRINE2) of a kind
// above 0 teaches one spell that the kind names: kind 1 the spell 0, kind 2 the spell 1.
int shrineLevel(const NewmapCell* cell, int level);
void chooseShrineSpell(NewmapCell* cell);
// The name of a shrine or a University, whose kinds can have names of their own.
const char* kindName(const NewmapCell* cell);
// Leaves the skills that a University of this kind may teach.
void limitStudies(const NewmapCell* cell, std::bitset<kNumSecSkills>& skills);
// What the hint says of a kind the player knows.
const char* shrineHint(const NewmapCell* cell, const char* text);
bool skeleton(hero* who, NewmapCell* cell, const type_point& point, bool human);
void guard(army& stack);
void reinforce(army* who);
void reinforcementEnds();
}

#endif
