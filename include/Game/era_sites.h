#ifndef HOMM3_ERA_SITES_H
#define HOMM3_ERA_SITES_H

#include "adventureobjecttype.h"
#include "secondaryskill.h"
#include <bitset>

class hero;
class town;
class army;
class NewmapCell;
class CObjectType;
class TObjectType;
struct type_point;
struct TownExtra;

namespace Era {
// Trees, rocks, lakes and the like. Horn of the Abyss uses two of their
// numbers for places that heroes visit, see era_abyss.h.
inline bool scenery(int kind)
{
    return (kind >= TERRAIN_BRUSH && kind <= TERRAIN_REEF) || (kind >= TERRAIN_BRUSH_2 && kind <= TERRAIN_SWAMP_FOLIAGE);
}

bool hasTemplate(int kind, int subtype);
struct UnitRow;
bool monsterPicture(const UnitRow& row, int id, TObjectType& object);
struct SiteShape;
bool sitePicture(TAdventureObjectType kind, const SiteShape& site, TObjectType& picture);
bool addSiteTemplate(TAdventureObjectType kind, const SiteShape& site);
bool installLandmarks();
void restoreLandmarks();
const char* landmarkName(int id);
void addTown(const type_point& gate,const TownExtra& setup);
void addTown(const type_point& gate,int faction,int owner,const char* name,int guild,int fort);
bool editingWorld();
void moveMonster(int id, int data, const type_point& point);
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
// A rule chooses what a mine gives. From then on a captured abandoned mine
// shows its goods.
void reassignMine(int index, int resource);
bool reassignedMines();
CObjectType* mineImage(CObjectType* shape);
// Puts a pile of Mithril in place of an object.
bool placeMithril(NewmapCell* cell, const type_point& point, int bars);
// H3Quests_RefreshData: quests to defeat a monster follow a change of its kind.
void refreshQuests();
int randomArtifact(int category);
bool covered(const hero* who);
int concealedDays(const hero& who);
void conceal(hero& who, int days);
bool hiddenByCover(const hero* who, int observer);
bool hiddenVisitor(const NewmapCell* cell, int observer);
struct JoinPreview {
    int disposition, diplomacy;
    bool free, neverFlee;
};
JoinPreview previewJoin(const hero* who, const NewmapCell& cell, const type_point& point);
// Owners and stock belong to the same entrance. A cached award of Mithril
// replaces the visible resource, so nobody can receive both of them.
struct HarvestView {
    int resource, amount;   // -1 for other objects
    bool active, cached;
};
bool capturesSites();
void snapshotHarvest(HarvestView& site, const NewmapCell& cell);
// Hand the stock to a player and leave the site empty until its next week.
bool collectHarvest(const HarvestView& site, NewmapCell& cell, int receiver);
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
}

#endif
