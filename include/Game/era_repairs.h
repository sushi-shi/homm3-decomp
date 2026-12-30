#ifndef ERA_REPAIRS_H
#define ERA_REPAIRS_H
#include <stddef.h>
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
int combatPrice(const hero* who, int unit);
int combatClamp(int damage);
int replaySpeed(int normal);
bool cheatCodes();
void checkSpeed();
bool waterBattle(const hero* defender);
bool chargeDimensionDoor(bool blocked);
// Small mistakes that GEM's plugins correct: the sum of seven large armies and
// of four large skills, the forecast for shooters with Forgetfulness, a spell of a
// creature after that of its hero, Demons raised without a free place, and the
// growth of dwellings of level 8. Also a hero who serves somebody and still shows
// up in a tavern, the bonus for defending after a stack is raised, the ground of
// a battle at sea, damage beyond the largest number, a second visit to a foreign
// town, the price of a blocked Dimension Door and experience past the last level.
bool engineRepairs();
// The same for mistakes of the original ERA, WoG and their mods, which every
// preset keeps: slips in the texts of the System Options, the description of a
// spell on a stack without its mastery, the log of a spell that hits several
// stacks without the bonus of artifacts, and what troops lose in a window that
// puts them into an army of its own.
bool originalRepairs();
// Parts of GEM's plugins that belong to the screens, see game.rules.
bool attackButton();
bool mapPictures();
bool mapHints();
bool resourceBar();
bool shortMessages();
// GEM installs the town status marks separately from the other hooks.
bool buildingHints();
// Whether primary skills above 99 count, and the most that one can hold: 127, or
// 255 if they do, as with GEM's prima.dll.
bool highSkills();
int primaryLimit();
bool blockVisit(const hero& h);
bool personalDwellingGoal(int& kind,int& subtype);
// Only a view of a specific hero can compare gear or color components.
// Combination prompts already name their result, so they omit the recipe.
std::string artifactDetails(int id,const char* text,const hero* viewer=NULL,bool plain=false);
// A rule has added to such a text. The box still knows it by its words.
void artifactReworded(const std::string& before,const std::string& after);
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
enum Influence { MoraleAura, MoralePenalty, LuckAura, LuckPenalty };
int influence(const armyGroup* group,Influence kind,int* creature=NULL);
bool describeInfluence(const armyGroup* group,Influence kind,std::string& line);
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
