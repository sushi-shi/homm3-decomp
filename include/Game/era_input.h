#ifndef HOMM3_ERA_INPUT_H
#define HOMM3_ERA_INPUT_H

#include "era_choices.h"
#include "platform.h"
#include <string>

class hero;
class town;
class army;
struct message;
struct type_point;

namespace Era {
enum Screen {
    AdventureScreen = ScreenAdventure, BattleScreen = ScreenBattle, HeroScreen = ScreenHero,
    MeetingScreen = ScreenMeeting, TownScreen = ScreenTown, RecruitScreen = ScreenRecruit, HallScreen = ScreenHall,
    KingdomScreen = ScreenKingdom, OptionsScreen = ScreenOptions, GuildScreen = ScreenGuild,
    TownMenuScreen = ScreenTownMenu, BattleMarginScreen = ScreenBattleMargin, SpellbookScreen = ScreenSpellbook,
    DialogScreen = ScreenDialog
};
struct Listener;
struct ScreenCommand;
struct ScreenCommandResult;
void screenKey(ScreenCommand& e, unsigned key);
void screenModifiers(ScreenCommand& e, int modifiers);
// For targets whose host owns a live quote or map subject. The caller
// checks that subject again before accepting a purchase or showing it.
bool screenCommand(ScreenCommand& e, ScreenCommandResult& r, Listener& who, const Listener* controls = 0);
bool altShortcut(unsigned key);
// A key with Alt held that a rule waits for in a battle. True if it was taken.
bool altKeyPressed(const message& msg);
int textEntryScanCode(int scan);
bool windowInput(HWND window, UINT msg, WPARAM value);
bool screenInput(Screen screen, const message& msg, hero* selected = 0,
                 const type_point* pointer = 0, bool* quickLoad = 0);
// Whether a key of the catalog's list is down.
bool heldKey(int key);
// The adventure map leaves for the list of saved games after this input.
bool askLoad();
// Movement points of the selected hero's way to an explored square, or -1.
int distanceTo(const hero& who, const type_point& at);
bool showGeneral(hero* who);
// A click on a building of the town screen. True if a rule took it.
bool buildingClicked(const town& city, int building, bool right);
// Lets the rules rewrite the line below a screen for one of its widgets,
// and show a box for a widget the game has nothing to say about.
void itemHint(Screen screen, int id, hero* selected, char* text, unsigned size);
bool itemPopup(Screen screen, int id, hero* selected);
// The box that lists what adds to the growth of a town's dwelling.
std::string growthHint(const town& where, int slot, const std::string& text);
bool quickHeroScreen(hero* who);
std::string dateHelp(const char* original);
void ready(bool loading);
}
#endif
