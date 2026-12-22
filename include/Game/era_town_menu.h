#ifndef ERA_TOWN_MENU_H
#define ERA_TOWN_MENU_H
class town;
class hero;
namespace Era {
int upgradeTarget(const town* city,const hero* owner,int unit);
bool upgradeUnits(town& city,int widget,bool all,bool ask,char* hint=NULL);
bool townMenu(town& city);
bool townControl(int widget,bool menu);
}
#endif
