#ifndef ERA_REPAIRS_H
#define ERA_REPAIRS_H
#include <string>
class hero;
class army;
class armyGroup;
class combatManager;
class town;
class NewmapCell;
struct type_point;
namespace Era {
// The influence of a kind of creature on the morale and luck of a battle.
void setAura(int kind, int creature, int amount);
void clearAuras();
bool classicNotice();
bool redrawAdventureResources(int displayHeight);
bool rejectOutside(int x,int y,int left,int top,int width,int height);
int combatPrice(int unit);
int combatClamp(int damage);
int replaySpeed(int normal);
bool cheatCodes();
void checkSpeed();
bool waterBattle(const hero* defender);
bool chargeDimensionDoor(bool blocked);
// The engine changes of GEM's plugin ArchBugFixes.era.
bool archRepairs();
// GEM installs the town status marks separately from the other hooks.
bool buildingHints();
// The most that a primary skill can hold: with GEM's prima.dll 255.
int primaryLimit();
bool blockVisit(const hero& h);
// GEM's ArtGuard.dll: the monster that watches a treasure.
bool treasureGuard(const NewmapCell& cell,type_point point,type_point& guard);
int restoredGuildLimit(const town& city);
void repairMonsters();
bool personalDwellingGoal(int& kind,int& subtype);
// Only a view of a specific hero can compare gear or color components.
// Combination prompts already name their result, so they omit the recipe.
std::string artifactDetails(int id,const char* text,const hero* viewer=0,bool plain=false);
// Carries GEM's optional extra skill label across the game's two dialog calls.
// A nested dialog temporarily replaces the one whose text is being displayed.
class ArtifactPopup {
    const ArtifactPopup* m_previous;
public:
    std::string m_line;
    const char* m_font;
    bool m_below;
    int m_extraHeight;
    explicit ArtifactPopup(const char* text);
    ~ArtifactPopup();
    static const ArtifactPopup* takeLabel();
};
void regainTurn(army& stack);
bool freeAttackHex(int hex);
bool hasAttackSpace(const army& stack, int target);
bool meleeCommander(army& stack);
int tacticalChoice(combatManager& b,int spell,int hex);
enum Influence { MoraleAura, MoralePenalty, LuckAura, LuckPenalty };
int influence(const armyGroup* group,Influence kind,int* creature=0);
bool describeInfluence(const armyGroup* group,Influence kind,std::string& line);
bool omensReplaced();
bool expandedEquipment();
bool checkOwner();
int levelCap();
void limitExperience(hero& h);
bool levelNotice(int id);
bool workArtifact(hero& h,int slot,bool backpack,bool ask);
// Lines of the game's tables that "game bug fixes extended.dll" changes.
void pluginTables(bool restore);
// ERA writes large numbers as 12.3K, 123K or 1.23M.
std::string shortCount(int value,int digits=3);
void countText(char* text,int value);
void overviewExperience(char* text,int value);
// The lines of resources, with a space between the thousands.
void bankText(char* text,int value);
void mithrilText(char* text,int player);
}
#endif
