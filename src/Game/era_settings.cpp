#include "platform.h"
#include "includes.h"
#include "font.h"
#include "inputmgr.h"
#include "misc.h"
#include "era.h"
#include "era_choices.h"
#include "era_settings.h"
#include "Platform/Input.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace Era {

// AdditionalConfig bounds the eight Settings.Extra integers. The two
// CombatStackHealthBar switches treat every nonzero value as true.
enum NumberRule { InRange, Bounded, Nonzero };

struct Number {
    const char* name;
    int Settings::* value;
    int standard;
    int high;
    NumberRule rule;
};

struct Fraction {
    const char* name;
    float Settings::* value;
    float standard;
    float low;
    float high;
};

// AdditionalConfig::Get (0x10002630), CombatHints::Get (0x10007a10) and
// creatureInfo::LoadPluginSettings (0x1000bc60).
enum { AnyValue = -1 };

static const Number g_numbers[] = {
    { "Combat.QuickAutoResolve", &Settings::quickAutoResolve, false, true, Bounded },
    { "Combat.BattleQueue", &Settings::battleQueue, true, true, Bounded },
    { "Combat.QuickCombatType", &Settings::quickCombatType, ManualCombat, AskForCombat, Bounded },
    { "Combat.ShowCreatureHealthBar", &Settings::healthBar, true, true, Bounded },
    { "Combat.SaveBeforeBattle", &Settings::saveBeforeBattle, true, true, Bounded },
    { "AdvMap.SmoothMapScroll", &Settings::smoothMapScroll, true, true, Bounded },
    { "Sound.AlternativeButtonClick", &Settings::alternativeClick, false, true, Bounded },
    { "Sound.BackgroundLooping", &Settings::backgroundLooping, true, true, Bounded },
    { "CombatStackHealthBar.held", &Settings::barHeld, false, true, Nonzero },
    { "CombatStackHealthBar.keyCode", &Settings::barKey, platform::keyControl, 255, InRange },
    { "CombatStackHealthBar.progressiveColor", &Settings::barProgressive, false, true, Nonzero },
    { "CreatureInformation.BattleDialog", &Settings::battleDialog, true, true },
    { "CreatureInformation.ArmyDialog", &Settings::armyDialog, true, true },
    { "CreatureInformation.RecruitmentDialog", &Settings::recruitmentDialog, true, true },
    { "CreatureInformation.CreatureSkills", &Settings::creatureSkills, true, true },
    { "CreatureInformation.InactiveCreatureSkills", &Settings::inactiveCreatureSkills, true, true },
    { "CreatureInformation.CommanderSkills", &Settings::commanderSkills, true, true },
    { "CreatureInformation.ExpandedBattleMonsterPanel", &Settings::battlePanel, true, true },
    // Signed settings. ReadDescriptionRect clips them to the window when it opens.
    { "CreatureInformation.Description.X", &Settings::descriptionX, 24, AnyValue },
    { "CreatureInformation.Description.Y", &Settings::descriptionY, 185, AnyValue },
    { "CreatureInformation.Description.Width", &Settings::descriptionWidth, 250, AnyValue },
    { "CreatureInformation.Description.Height", &Settings::descriptionHeight, 110, AnyValue },
    { "CreatureInformation.Description.Alignment", &Settings::descriptionAlignment, font::LEFT_JUSTIFIED, AnyValue }
};

static const Fraction g_fractions[] = {
    { "CombatStackHealthBar.fillColor", &Settings::barFill, 0.4f, 0.0f, 1.0f },
    { "CombatStackHealthBar.lossColor", &Settings::barLoss, 0.975f, 0.0f, 1.0f },
    { "CombatStackHealthBar.colorSaturation", &Settings::barSaturation, 0.8f, 0.0f, 1.0f },
    { "CombatStackHealthBar.yLabelShift", &Settings::barShift, 4.0f, -18.0f, 18.0f }
};

const int numNumbers = sizeof(g_numbers) / sizeof(g_numbers[0]);
const int numFractions = sizeof(g_fractions) / sizeof(g_fractions[0]);

// 0x1000c280 allows these places on the keyboard: 2..14, 16..27, 29..56.
bool barKeyAllowed(int key)
{
    return (key >= platform::key1 && key <= platform::keyBackspace) ||
           (key >= platform::keyQ && key <= platform::keyRightBracket) ||
           (key >= platform::keyControl && key <= platform::keyAlt);
}

static void reset(Settings& values, const char* part)
{
    int i;
    for (i = 0; i < numNumbers; ++i)
        if (strstr(g_numbers[i].name, part))
            values.*g_numbers[i].value = g_numbers[i].standard;
    for (i = 0; i < numFractions; ++i)
        if (strstr(g_fractions[i].name, part))
            values.*g_fractions[i].value = g_fractions[i].standard;
}

void resetHealthBar() { reset(settings(), "HealthBar"); }

static void refuse(const char* name, const char* found, double used)
{
    char line[200];
    sprintf(line, "The setting %.60s cannot be %.40s. The game uses %g.", name, found, used);
    report(line);
}

static void readNumber(Settings& values, platform::Settings key, const Number& entry)
{
    if (platform::settingIsText(key, entry.name)) {
        refuse(entry.name, "text", entry.standard);
        return;
    }
    i32 value;
    u32 size = sizeof(value);
    if (platform::readSetting(key, entry.name, &value, &size) && size == sizeof(value)) {
        if (entry.rule == Bounded)
            values.*entry.value = value < 0 ? 0 : value > entry.high ? entry.high : value;
        else if (entry.rule == Nonzero)
            values.*entry.value = value != 0;
        else if (u32(value) <= u32(entry.high) && (entry.value != &Settings::barKey || barKeyAllowed(value)))
            values.*entry.value = value;
        else {
            char text[20];
            sprintf(text, "%d", value);
            refuse(entry.name, text, entry.standard);
        }
    }
}

static void readFraction(Settings& values, platform::Settings key, const Fraction& entry)
{
    if (!platform::settingIsText(key, entry.name)) {
        i32 number;
        u32 size = sizeof(number);
        if (platform::readSetting(key, entry.name, &number, &size))
            refuse(entry.name, "a number", entry.standard);
        return;
    }
    char text[40];
    memset(text, 0, sizeof(text));
    u32 size = sizeof(text) - 1;
    if (!platform::readSetting(key, entry.name, text, &size)) {
        refuse(entry.name, "a long text", entry.standard);
        return;
    }
    char* end = text;
    errno = 0;
    const double found = strtod(text, &end);
    const bool number = end != text && errno != ERANGE;
    while (isspace(static_cast<unsigned char>(*end)))
        ++end;
    if (number && !*end && found >= entry.low && found <= entry.high)
        values.*entry.value = static_cast<float>(found);
    else
        refuse(entry.name, text, entry.standard);
}

void Settings::load(platform::Settings key)
{
    retrySave = false;
    reset(*this, "");
    if (!key)
        return;
    int i;
    for (i = 0; i < numNumbers; ++i)
        readNumber(*this, key, g_numbers[i]);
    for (i = 0; i < numFractions; ++i)
        readFraction(*this, key, g_fractions[i]);
}

Settings& settings()
{
    static bool read;
    static Settings current;
    if (!read) {
        read = true;
        platform::Settings key;
        if (!openPreferences(&key))
            key = NULL;
        current.load(key);
        if (key)
            platform::closeSettings(key);
    }
    return current;
}

void Settings::save(platform::Settings key) const
{
    int i;
    for (i = 0; i < numNumbers; ++i) {
        const i32 value = this->*g_numbers[i].value;
        platform::writeNumber(key, g_numbers[i].name, &value);
    }
    for (i = 0; i < numFractions; ++i) {
        char text[40];
        sprintf(text, "%.9g", this->*g_fractions[i].value);
        platform::writeText(key, g_fractions[i].name, text, strlen(text) + 1);
    }
}

bool saveSettings()
{
    Settings& now = settings();
    platform::Settings key;
    now.retrySave = !openPreferences(&key, true);
    if (now.retrySave)
        return false;
    now.save(key);
    platform::closeSettings(key);
    return true;
}

}
