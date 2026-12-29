#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "artifact.h"
#include "creaturetype.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_creatures.h"
#include "era_options.h"
#include "era_career.h"
#include "era_profile.h"
#include "era_ranks.h"
#include "era_start_options.h"
#include "kbwin.h"
#include "ai_profile.h"
#include "era_window.h"
#include "bridge.h"
#include "state.h"
#include "module_memory.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace Era {

// Only a feature-local name crosses the profile boundary. A notice without
// a key is useful for map-specific rules that should be explained each game.
void greetings()
{
    const char* folder = profileDirectory();
    const std::string path = std::string(folder ? folder : ".") + "\\EraProgress.ini";
    Greeting e = {currentCampaignId(), generatedMap()};
    Listener who;
    for (bool more=firstListener(onGreeting,who); more; more=nextListener(who)) {
        GreetingResult r;
        memset(&r, 0, sizeof r);
        const int count = sizeof(r.notices)/sizeof(r.notices[0]);
        for (int i=0; i<count; ++i)
            r.notices[i].unit = -1;
        if (!emitOne(who,e,r))
            continue;
        for (int j=0; j<count; ++j) {
            const Notice& note = r.notices[j];
            if (!note.text[0])
                continue;
            if (note.key[strspn(note.key,"abcdefghijklmnopqrstuvwxyz0123456789_")]) {
                rejectRequest(who,"an introduction needs a lowercase name, digits or underscores");
                continue;
            }
            const std::string key = std::string("notice.") + note.key;
            if (note.key[0] && GetPrivateProfileIntA(who.module,key.c_str(),0,path.c_str()))
                continue;
            if (note.unit >= 0 && unitAvailable(note.unit))
                NormalDialog(note.text,NORMAL_DIALOG_DEFAULT,-1,-1,RES_MONSTER,note.unit);
            else
                NormalDialog(note.text,NORMAL_DIALOG_DEFAULT);
            if (!activeListener(who))
                return;
            if (note.key[0] && !WritePrivateProfileStringA(who.module,key.c_str(),"1",path.c_str()))
                report("Could not save an introduction in EraProgress.ini");
        }
    }
}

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

// Bind preferences to the same selection and event ordering as the save.
// Zero is a valid selection. In the save a missing row means no choice yet.
static void applyFlags(const Listener& who, int original, int value)
{
    if (original == value || !activeListener(who))
        return;
    changeModuleSetting(who.module, value);
    if (provides(who, "careers"))
        careerRates();
    Preferences e = {original, value, true};
    PreferencesResult redraw = {{0}};
    if (emitOne(who, e, redraw)) {
        for (int id = 0; id < kNumArtifactTypes && id < sizeof(redraw.describe)/sizeof(redraw.describe[0]); ++id)
            if (redraw.describe[id])
                describeArtifact(id);
    }
}

static void chooseFlags(const Listener& who)
{
    const int initial = moduleSetting(who.module);
    if (initial < 0 || initial >= (1 << 30))
        return;
    Preferences e = {initial, initial, false};
    PreferencesResult choices = {{0}};
    if (!emitOne(who, e, choices) || !*choices.title || !choices.flags[0].bit)
        return;
    Box box;
    beginBox(box, BoxCheck, choices.title);
    int mask = 0;
    for (int i = 0; i < 12 && choices.flags[i].bit; ++i) {
        const OptionFlag& flag = choices.flags[i];
        if (!*flag.label || (flag.bit & (flag.bit-1)) || (flag.bit & mask)) {
            rejectRequest(who, "an option needs a label and a distinct single bit");
            return;
        }
        mask |= flag.bit;
        strcpy(box.rows[i], flag.label);
        box.count = i+1;
    }
    const char* folder = profileDirectory();
    const std::string path = std::string(folder ? folder : ".") + "\\EraOptions.ini";
    int value = initial;
    if (GetPrivateProfileIntA(who.module, "default", -1, path.c_str()) == initial) {
        const int past = GetPrivateProfileIntA(who.module, "value", initial, path.c_str());
        value = (initial & ~mask) | (past & mask);
    }
    if (provides(who, "careers") && subscribed(onWindow, who.module) && haveWindow(WindowKindClassOptions)) {
        WindowState state;
        state.player = giCurPlayer;
        state.values[0] = value;
        state.values[1] = maxSkills() >= 10;
        if (showWindow(WindowKindClassOptions, state))
            value = (initial & ~mask) | (state.values[0] & mask);
    } else {
        int row;
        for (row = 0; row < box.count; ++row)
            box.marks[row] = (value & choices.flags[row].bit) != 0;
        BoxResult reply = {0};
        if (showBox(box, reply) < 0)
            return;
        value = initial & ~mask;
        for (row = 0; row < box.count; ++row)
            if (reply.marks[row])
                value |= choices.flags[row].bit;
    }
    if (!activeListener(who) || (!read(RuleSettings, who.index) && !fitsState(1)))
        return;
    char text[16];
    sprintf(text, "%d", initial);
    WritePrivateProfileStringA(who.module, "default", text, path.c_str());
    sprintf(text, "%d", value);
    WritePrivateProfileStringA(who.module, "value", text, path.c_str());
    store(RuleSettings, who.index, value+1);
    applyFlags(who, initial, value);
}

void chooseRuleSettings()
{
    Listener who;
    if (firstListener(onPreferences, who)) {
        do {
            chooseFlags(who);
        } while (nextListener(who));
    }
}

void loadRuleSettings()
{
    Listener who;
    if (firstListener(onPreferences, who)) {
        do {
            const int saved = read(RuleSettings, who.index);
            if (saved > 0 && saved <= (1 << 30))
                applyFlags(who, moduleSetting(who.module), saved-1);
        } while (nextListener(who));
    }
}

} // namespace Era
