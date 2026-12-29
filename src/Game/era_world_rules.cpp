#include "era_world_impl.h"
#include "era_creatures.h"
#include "resourcemanager.h"
#include "era_repairs.h"
#include "era_rules.h"
#include "bridge.h"

#include <string>
#include <string.h>

namespace Era {
namespace {

struct SettingRow {
    const char* name;
    int low, high, start;
    bool on;
};

const SettingRow s_rows[] = {
#include "world_settings.inc"
};

int s_values[World::SettingCount];
bool s_filled;

// The .def files of the heroes in battles, by class and sex.
enum { Professions = 18 };
std::string s_generals[Professions][2];

}

int setting(World::Setting which)
{
    if (!s_filled)
        plainRules();
    return s_values[which];
}

void changeSetting(World::Setting which, int value)
{
    setting(which);
    s_values[which] = value;
}

void plainRules()
{
    for (int i = 0; i < World::SettingCount; ++i)
        s_values[i] = s_rows[i].start;
    s_filled = true;
    clearAuras();
    for (int k = 0; k < Professions; ++k)
        s_generals[k][0] = s_generals[k][1] = "";
}

std::string generalSprite(int profession, bool female)
{
    return unsigned(profession) < Professions ? s_generals[profession][female] : std::string();
}

int* settingValues()
{
    plainRules();
    return s_values;
}

namespace World {

int readSetting(Call& c, Setting which) { return number(c, setting(which)); }

int assignSetting(Call& c, Setting which)
{
    const SettingRow& row = s_rows[which];
    if (c.args[0] < row.low || c.args[0] > row.high)
        return fault(c, "the value is out of its range");
    changeSetting(which, c.args[0]);
    return Done;
}

int rulesGeneral(Call& c)
{
    if (unsigned(c.args[0]) >= Professions)
        return fault(c, "unknown hero class");
    if (!ResourceManager::PointToSpriteResource(c.text))
        return refuse(c, "the picture is missing");
    s_generals[c.args[0]][c.args[1] != 0] = c.text;
    return Done;
}

int rulesAura(Call& c)
{
    static const char* const kinds[] = { "morale", "enemyMorale", "luck", "enemyLuck" };
    int kind = 0;
    while (kind < 4 && strcmp(c.text, kinds[kind]))
        ++kind;
    if (kind == 4 || c.args[2] < 0 || c.args[2] > 5)
        return fault(c, "an aura is morale, enemyMorale, luck or enemyLuck of 0 to 5");
    if (!unitAvailable(c.args[0]))
        return refuse(c, "this game lacks the creature");
    setAura(kind, c.args[0], c.args[2]);
    return Done;
}

}
}
