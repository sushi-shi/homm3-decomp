#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "artifact.h"
#include "era.h"
#include "era_career.h"
#include "era_profile.h"
#include "era_ranks.h"
#include "era_start_options.h"
#include "kbwin.h"
#include "ai_profile.h"
#include "era_window.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace Era {

// The original keeps the answers in ini files. "launcher" there is the setting
// of the launcher when they were written: a new choice in the launcher comes
// before the old answer.
class Answers {
    std::string m_path;
    const char* m_section;
    bool m_current;
    bool m_kept;

public:
    Answers(const char* file, const char* section, int launcher, int original = -1) : m_section(section), m_kept(true)
    {
        const char* folder = profileDirectory();
        m_path = std::string(folder ? folder : ".") + "\\" + file;
        m_current = GetPrivateProfileIntA(m_section, "launcher", original, m_path.c_str()) == launcher;
        keep("launcher", launcher);
    }

    ~Answers()
    {
        if (!m_kept)
            report(("The answers cannot be written to " + m_path).c_str());
    }

    int last(const char* key, int missing) const
    {
        return m_current ? GetPrivateProfileIntA(m_section, key, missing, m_path.c_str()) : missing;
    }

    void keep(const char* key, int value)
    {
        char text[16];
        sprintf(text, "%d", value);
        m_kept = WritePrivateProfileStringA(m_section, key, text, m_path.c_str()) && m_kept;
    }

    void forget(const char* key)
    {
        m_kept = WritePrivateProfileStringA(m_section, key, NULL, m_path.c_str()) && m_kept;
    }
};

// Keep a custom set atomic. Cancelling or entering only part of a line
// leaves all of the current values in force.
bool enterRates(const char* prompt, const char* title, int* values, int count, int maximum)
{
    Box box;
    beginBox(box, BoxLine, prompt);
    box.cancel = true;
    strncpy(box.title, title, sizeof(box.title) - 1);
    int i, entered[4];
    if (count < 1 || count > 4)
        return false;
    for (i = 0; i < count; ++i)
        sprintf(box.line + strlen(box.line), "%s%d", i ? " " : "", values[i]);
    BoxResult result;
    if (showBox(box, result) < 0)
        return false;
    char* at = result.line;
    for (i = 0; i < count; ++i) {
        while (*at == ' ') ++at;
        if (*at < '0' || *at > '9')
            return false;
        const long value = strtol(at, &at, 10);
        if (value < 0 || value > maximum || (*at && *at != ' '))
            return false;
        entered[i] = int(value);
    }
    while (*at == ' ') ++at;
    if (*at)
        return false;
    for (i = 0; i < count; ++i)
        values[i] = entered[i];
    return true;
}

void chooseTrainingRates()
{
    if (!handles(onTrainingMenu) || gbRemoteOn)
        return;
    bool custom = false;
    TrainingPolicy policy;
    trainingRates(policy, &custom);
    if (!custom)
        return;
    TrainingMenu e = { { policy.army, policy.garrison, policy.base, policy.human } };
    int i;
    if (read(TrainingChoices, 5))
        for (i = 0; i < 4; ++i)
            e.values[i] = read(TrainingChoices, i);
    TrainingMenuResult r;
    memset(&r, 0, sizeof(r));
    if (!emit(e, r))
        return;
    r.box.start = read(TrainingChoices, 4);
    const int choice = showBox(r.box) - 1;
    if (unsigned(choice) > Rivals::CustomRates)
        return;
    if (choice == Rivals::CustomRates) {
        if (!enterRates(r.prompts[0], r.title, e.values, 4, 10000)) {
            beginBox(r.box, BoxMessage, r.wrong);
            showBox(r.box);
            return;
        }
        for (i = 0; i < 4; ++i)
            store(TrainingChoices, i, e.values[i]);
        store(TrainingChoices, 5, 1);
    }
    store(TrainingChoices, 4, choice);
}

// The density is needed only while the host places the gates. The gates
// themselves and their guard records are part of the resulting map.
int askGarrisons()
{
    if (!handles(onGarrisonPlan))
        return 0;
    GarrisonPlan e = {1};
    GarrisonPlanResult r;
    memset(&r, 0, sizeof(r));
    if (!emit(e, r))
        return 0;
    const int selection = showBox(r.box) - 1;
    return max(0, selection);
}

// The bits of the module's setting and their names in the original's file.
struct ClassOption {
    int bit;
    const char* key;
};

enum { SpellTrainer = 1, Berserker = 32 };

static const ClassOption s_options[] = {
    { SpellTrainer, "Spell_Trainer_Mod" },
    { 2, "Easier_Class_option" },
    { 512, "Classic_Skin_Mod" },
    { 4, "Alternative_Necromancy_Mod" },
    { 64, "Tactics_enabled" },
    { 128, "acm_Weak_Commanders" },
    { 8, "Spell_Duration_Mod" },
    { 256, "acm_Classic_Diplomacy" },
    { 16, "acm_optionChooseClass" },
    { Berserker, "acm_optionNoSkillDependenciesOnClass" }
};

static const char s_classes[] = "advanced_classes";

static void useClassOptions(int options)
{
    const int changed = moduleSetting(s_classes) ^ options;
    if (!changed)
        return;
    changeModuleSetting(s_classes, options);
    careerRates();
    if (changed & SpellTrainer) {
        // The Orb, Collar, Ring and Cape for the duration of spells.
        static const int items[] = { 76, 77, 78, 139 };
        for (int i = 0; i < sizeof(items) / sizeof(items[0]); ++i)
            describeArtifact(items[i]);
    }
}

// "advanced classes skills.erm", line 1072: window 271 at the start of a map. It
// has no Cancel.
void chooseClassOptions()
{
    const int launcher = moduleSetting(s_classes);
    if (!advancedClasses() || launcher < 0)
        return;
    const int count = sizeof(s_options) / sizeof(s_options[0]);
    int i, options = 0;
    Answers answers("advanced classes.ini", "advanced classes", launcher);
    for (i = 0; i < count; ++i)
        if (answers.last(s_options[i].key, (launcher & s_options[i].bit) != 0))
            options |= s_options[i].bit;
    WindowState state;
    state.player = giCurPlayer;
    state.values[0] = options;
    state.values[1] = maxSkills() >= 10;
    if (!haveWindow(WindowKindClassOptions)) {
        // The extra class templates are optional. The ordinary checkbox
        // dialog edits the same saved profile, including a zero selection.
        static const char* labels[] = {
            "Train spells through practice", "Earn extra class points from level 20",
            "Use classic skill icons", "Choose undead raised by Necromancy",
            "Keep Tactics deployment", "Use weaker Commanders", "Shorten spell duration",
            "Use classic Diplomacy prices", "Choose a career manually", "Allow mastery outside your class"
        };
        Box box;
        BoxResult reply;
        beginBox(box, BoxCheck, "Advanced Classes");
        box.count = count;
        for (i = 0; i < count; ++i) {
            strcpy(box.rows[i], labels[i]);
            box.marks[i] = (options & s_options[i].bit) != 0;
        }
        showBox(box, reply);
        options = 0;
        for (i = 0; i < count; ++i)
            if (reply.marks[i])
                options |= s_options[i].bit;
    } else if (showWindow(WindowKindClassOptions, state)) {
        options = state.values[0];
    }
    for (i = 0; i < count; ++i)
        answers.keep(s_options[i].key, (options & s_options[i].bit) != 0);
    answers.keep("acm_ACM_Core", !(options & Berserker));
    store(ClassOptions, 0, 1 + options);
    useClassOptions(options);
}

void loadClassOptions()
{
    const int saved = read(ClassOptions, 0);
    if (saved && advancedClasses())
        useClassOptions(saved - 1);
}

} // namespace Era
