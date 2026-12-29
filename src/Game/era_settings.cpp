#include "platform.h"
#include "includes.h"
#include "misc.h"
#include "era.h"
#include "era_settings.h"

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
static const Number g_numbers[] = {
    { "Combat.QuickAutoResolve", &Settings::quickAutoResolve, 0, 1, Bounded },
    { "Combat.BattleQueue", &Settings::battleQueue, 1, 1, Bounded },
    { "Combat.QuickCombatType", &Settings::quickCombatType, ManualCombat, AskForCombat, Bounded },
    { "Combat.ShowCreatureHealthBar", &Settings::healthBar, 1, 1, Bounded },
    { "Combat.SaveBeforeBattle", &Settings::saveBeforeBattle, 1, 1, Bounded },
    { "AdvMap.SmoothMapScroll", &Settings::smoothMapScroll, 1, 1, Bounded },
    { "Sound.AlternativeButtonClick", &Settings::alternativeClick, 0, 1, Bounded },
    { "Sound.BackgroundLooping", &Settings::backgroundLooping, 1, 1, Bounded },
    { "CombatStackHealthBar.held", &Settings::barHeld, 0, 1, Nonzero },
    { "CombatStackHealthBar.keyCode", &Settings::barKey, VK_CONTROL, 255 },
    { "CombatStackHealthBar.progressiveColor", &Settings::barProgressive, 0, 1, Nonzero },
    { "CreatureInformation.BattleDialog", &Settings::battleDialog, 1, 1 },
    { "CreatureInformation.ArmyDialog", &Settings::armyDialog, 1, 1 },
    { "CreatureInformation.RecruitmentDialog", &Settings::recruitmentDialog, 1, 1 },
    { "CreatureInformation.CreatureSkills", &Settings::creatureSkills, 1, 1 },
    { "CreatureInformation.InactiveCreatureSkills", &Settings::inactiveCreatureSkills, 1, 1 },
    { "CreatureInformation.CommanderSkills", &Settings::commanderSkills, 1, 1 },
    { "CreatureInformation.ExpandedBattleMonsterPanel", &Settings::battlePanel, 1, 1 },
    // Signed settings. ReadDescriptionRect clips them to the window when it opens.
    { "CreatureInformation.Description.X", &Settings::descriptionX, 24, -1 },
    { "CreatureInformation.Description.Y", &Settings::descriptionY, 185, -1 },
    { "CreatureInformation.Description.Width", &Settings::descriptionWidth, 250, -1 },
    { "CreatureInformation.Description.Height", &Settings::descriptionHeight, 110, -1 },
    { "CreatureInformation.Description.Alignment", &Settings::descriptionAlignment, 0, -1 }
};

static const Fraction g_fractions[] = {
    { "CombatStackHealthBar.fillColor", &Settings::barFill, 0.4f, 0.0f, 1.0f },
    { "CombatStackHealthBar.lossColor", &Settings::barLoss, 0.975f, 0.0f, 1.0f },
    { "CombatStackHealthBar.colorSaturation", &Settings::barSaturation, 0.8f, 0.0f, 1.0f },
    { "CombatStackHealthBar.yLabelShift", &Settings::barShift, 4.0f, -18.0f, 18.0f }
};

const int numNumbers = sizeof(g_numbers) / sizeof(g_numbers[0]);
const int numFractions = sizeof(g_fractions) / sizeof(g_fractions[0]);

// The original asks for the place of the key on the keyboard (0x1000c280): 2..14, 16..27, 29..56.
bool barKeyAllowed(int key)
{
    const int scan = MapVirtualKeyA(key, 0);
    return (scan >= 2 && scan <= 14) || (scan >= 16 && scan <= 27) || (scan >= 29 && scan <= 56);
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

void resetSettings() { reset(settings(), ""); }
void resetHealthBar() { reset(settings(), "HealthBar"); }

static void refuse(const char* name, const char* found, double used)
{
    char line[200];
    sprintf(line, "The setting %.60s cannot be %.40s. The game uses %g.", name, found, used);
    report(line);
}

static void readNumber(Settings& values, HKEY key, const Number& entry)
{
    DWORD found = 0, type = REG_NONE, size = sizeof(found);
    LONG result = RegQueryValueExA(key, entry.name, NULL, &type,
                                   static_cast<BYTE*>(static_cast<void*>(&found)), &size);
    if (result == ERROR_FILE_NOT_FOUND)
        return;
    if (result == ERROR_SUCCESS && type == REG_DWORD && size == sizeof(found)) {
        const int value = static_cast<int>(found);
        if (entry.rule == Bounded)
            values.*entry.value = value < 0 ? 0 : value > entry.high ? entry.high : value;
        else if (entry.rule == Nonzero)
            values.*entry.value = value != 0;
        else if (found <= DWORD(entry.high) && (entry.value != &Settings::barKey || barKeyAllowed(value)))
            values.*entry.value = value;
        else {
            char text[20];
            sprintf(text, "%d", value);
            refuse(entry.name, text, entry.standard);
        }
        return;
    }
    refuse(entry.name, "text", entry.standard);
}

static void readFraction(Settings& values, HKEY key, const Fraction& entry)
{
    char text[40];
    DWORD type = REG_NONE, size = sizeof(text) - 1;
    memset(text, 0, sizeof(text));
    LONG result = RegQueryValueExA(key, entry.name, NULL, &type,
                                   static_cast<BYTE*>(static_cast<void*>(text)), &size);
    if (result == ERROR_FILE_NOT_FOUND)
        return;
    char* end = text;
    errno = 0;
    const double found = result == ERROR_SUCCESS && type == REG_SZ ? strtod(text, &end) : 0;
    const bool number = end != text && errno != ERANGE;
    while (isspace(static_cast<unsigned char>(*end)))
        ++end;
    if (number && !*end && found >= entry.low && found <= entry.high)
        values.*entry.value = static_cast<float>(found);
    else
        refuse(entry.name, text, entry.standard);
}

void Settings::load(HKEY key)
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
        HKEY key;
        if (openPreferences(&key) != ERROR_SUCCESS)
            key = NULL;
        current.load(key);
        if (key)
            RegCloseKey(key);
    }
    return current;
}

bool Settings::save(HKEY key)
{
    bool saved = true;
    int i;
    for (i = 0; i < numNumbers; ++i) {
        DWORD value = this->*g_numbers[i].value;
        if (RegSetValueExA(key, g_numbers[i].name, 0, REG_DWORD,
                static_cast<const BYTE*>(static_cast<const void*>(&value)), sizeof(value)) != ERROR_SUCCESS)
            saved = false;
    }
    for (i = 0; i < numFractions; ++i) {
        char text[40];
        sprintf(text, "%.9g", this->*g_fractions[i].value);
        if (RegSetValueExA(key, g_fractions[i].name, 0, REG_SZ,
                static_cast<const BYTE*>(static_cast<const void*>(text)), strlen(text) + 1) != ERROR_SUCCESS)
            saved = false;
    }
    retrySave = !saved;
    return saved;
}

bool saveSettings()
{
    Settings& now = settings();
    HKEY key;
    if (openPreferences(&key, true) != ERROR_SUCCESS) {
        now.retrySave = true;
        return false;
    }
    const bool saved = now.save(key);
    RegCloseKey(key);
    return saved;
}

}
