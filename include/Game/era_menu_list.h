#ifndef HOMM3_ERA_MENU_LIST_H
#define HOMM3_ERA_MENU_LIST_H
#include <string>
class heroWindow;
struct message;

// The buttons that ERA adds to the menus at the upper left, with the logo below them, and the
// notifications of the mods in the main menu. Without ERA these change nothing.
namespace Era {
enum MenuPlace { MainMenuPlace = 1, NewGamePlace = 2, LoadGamePlace = 4, CampaignPlace = 8 };
// To be called when the window has its own items, and before it loses them.
void addMenuList(heroWindow* window, MenuPlace place);
void dropMenuList(heroWindow* window);
// Handles a message that belongs to the list and empties it.
void menuListInput(message& msg);
// Before and after a frame of the video that plays below.
void liftMenuList();
void lowerMenuList();

// What the title of a notification may open: a page of the web, or a document in the
// folders of the mods. "target" is the whole address that the question shows.
enum LinkKind { RefusedLink, PageLink, FileLink };
LinkKind linkTarget(const std::string& link, std::string& target);
// Asks with the whole address and opens it. "owner" is named in the log when it is refused.
void followLink(const std::string& link, const std::string& owner);
// ShellExecute; more than 32 is a success. A test puts its own function here.
typedef int (*LinkOpener)(const char* target);
extern LinkOpener linkOpener;
}
#endif
