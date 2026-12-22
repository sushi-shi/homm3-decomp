#ifndef HOMM3_ERA_INPUT_H
#define HOMM3_ERA_INPUT_H

#include <string>

class hero;
class army;
class combatManager;
struct message;
struct type_point;

namespace Era {
enum Screen {
    AdventureScreen, BattleScreen, HeroScreen, MeetingScreen, TownScreen,
    RecruitScreen, HallScreen, KingdomScreen
};
bool altShortcut(unsigned key);
bool screenInput(Screen screen, const message& msg, hero* selected = 0,
                 const type_point* pointer = 0, bool* quickLoad = 0);
bool quickHeroScreen(hero* who);
bool cancelWalk(const army& stack,int goal);
std::string dateHelp(const char* original);
void ready(bool loading);
void battleSetup(combatManager& battle, const type_point& pos, int city, bool siege);
bool chat(std::string& line, bool battle, bool repeatClick = false);
}
#endif
