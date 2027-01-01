#ifndef HOMM3_ERA_WORLD_API_H
#define HOMM3_ERA_WORLD_API_H

#include "bridge.h"

namespace Era {
namespace World {
// While it lives, the host of a network game is asked too as the map is set
// up. The others get the map after the answers.
class Questions {
    Questions(const Questions&);
    Questions& operator=(const Questions&);
public:
    Questions();
    ~Questions();
};
// Every read and command of a running script, see era/world.py.
int __cdecl gate(Call* call);
// Closes the windows that the rules opened during its life and forgot.
class WindowScope {
    unsigned m_open;

public:
    WindowScope();
    ~WindowScope();
};
// Once after a handler: guard zones, quests and the view follow the changes
// it made on the map.
void settle();
// Puts the rules' saved changes of the game's tables back after loading.
void restoreCatalog();
// Creatures lose the titles and notes of rules.
void forgetTitles();
}
}

#endif
