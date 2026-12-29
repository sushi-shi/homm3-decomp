#ifndef ERA_TOWN_MENU_H
#define ERA_TOWN_MENU_H
#include "era_buttons.h"
class town;
class hero;
class heroWindow;
namespace Era {
int upgradeTarget(const town* city,const hero* owner,int unit);
struct Listener;
struct TownCommand;
struct TownCommandResult;
bool constructionRequested(const TownCommandResult& r);
bool snapshotTownCommand(TownCommand& e, const town& city, int player, const hero* leader);
struct UpgradeQuote;
struct ResourceDelta;
struct ScreenCommand;
struct ScreenCommandResult;
bool townOffers(town& city, UpgradeQuote& quote);
bool upgradePayment(const ScreenCommand& e, const ScreenCommandResult& r, ResourceDelta& payment);
bool upgradeUnits(town& city, const Listener& who, const ScreenCommand& e, const ScreenCommandResult& r);
// Shows the price of an upgrade in the status line of the town.
class UpgradeLine {
    bool m_shown;
public:
    UpgradeLine(const town* city,int from,int to,int count);
    ~UpgradeLine();
};
// Writes the status line of the open town.
void townHint(const char* text);
void upgradeKey(town& city,const heroWindow* panel,int widget,bool down);
void upgradeHover(town& city,int widget);
void closeUpgradeHint();
int chooseTownRow(const TownOptions& rows);
bool townMenu(town& city,bool keyboard);
bool buildingCommand(town& city,int building,bool* resumeDemolition = NULL);
bool activateBuilding(town& city,int building);
// The view of the towers in the guild of a faction.
const char* mageGuildPicture(int faction);
void showTownButtons(town& city, heroWindow* window);
}
#endif
