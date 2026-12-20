#ifndef HOMM3_ERA_INPUT_H
#define HOMM3_ERA_INPUT_H

#include <string>

class hero;
class combatManager;
struct message;
struct type_point;

namespace Era {
enum Screen {
    AdventureScreen, BattleScreen, HeroScreen, MeetingScreen, TownScreen,
    RecruitScreen, HallScreen, KingdomScreen
};
bool screenInput(Screen screen, const message& msg, hero* selected = 0,
                 const type_point* pointer = 0);
void ready(bool loading);
void battleSetup(combatManager& battle, const type_point& pos, int city, bool siege);
bool chat(std::string& line, bool battle, bool repeatClick = false);
}
#endif
