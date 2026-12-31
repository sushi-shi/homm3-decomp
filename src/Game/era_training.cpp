#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "hero.h"
#include "era.h"
#include "era_hooks.h"
#include "era_rules.h"
#include "era_training.h"
#include "bridge.h"

namespace Era {

// What the rules add to the speed of a creature.
int battleSpeed(const hero& who, int unit, int speed)
{
    return heroNumber(HeroNumberSpeed, &who, speed, speed, unit) - speed;
}

bool replaceTactics() { return !setting(World::SettingTacticsPhase); }
}
