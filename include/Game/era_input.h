#ifndef HOMM3_ERA_INPUT_H
#define HOMM3_ERA_INPUT_H

#include "platform.h"
#include <string>

class hero;
class army;
class combatManager;
struct message;
struct type_point;

namespace Era {
enum Screen {
    AdventureScreen, BattleScreen, HeroScreen, MeetingScreen, TownScreen,
    RecruitScreen, HallScreen, KingdomScreen, OptionsScreen, GuildScreen, TownMenuScreen, BattleMarginScreen, SpellbookScreen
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
int textEntryScanCode(int scan);
bool windowInput(HWND window, UINT msg, WPARAM value);
bool screenInput(Screen screen, const message& msg, hero* selected = 0,
                 const type_point* pointer = 0, bool* quickLoad = 0);
bool quickHeroScreen(hero* who);
bool cancelWalk(const army& stack,int goal);
std::string dateHelp(const char* original);
void ready(bool loading);
// The clicks on the small map that open the cheat menu.
void forgetClicks();
void battleSetup(combatManager& battle, const type_point& pos, int city, bool siege);
bool chat(std::string& line, bool battle, bool repeatClick = false);
}
#endif
