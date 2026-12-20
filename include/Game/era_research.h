#ifndef ERA_RESEARCH_H
#define ERA_RESEARCH_H
class town;
struct TownExtra;
namespace Era {
void setupResearch(town& city,const TownExtra& setup);
void researchLibrary(town& city);
bool researchEnabled(const town& city);
bool pendingResearch(const town& city,int row,int column);
bool researchSpell(town& city,int row,int column,int choice,bool finish);
bool researchScroll(town& city,int row,int column,bool right);
void researchHint(const town& city,int row,int column);
void researchHelp(const town& city,bool list);
}
#endif
