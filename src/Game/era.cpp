#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "advmgr.h"
#include "remote.h"
#include "herotraits.h"
#include "modpicture.h"
#include "resourcemanager.h"
#include "expansion.h"
#include "font.h"
#include "era.h"
#include "misc.h"
#include "era_random.h"
#include <objbase.h>
#include "armygrp.h"
#include "era_arcana.h"
#include "era_repairs.h"
#include "era_window.h"
#include "era_festival.h"
#include "era_language.h"
#include "era_career.h"
#include "era_commanders.h"
#include "era_creatures.h"
#include "era_choice.h"
#include "era_generation.h"
#include "era_engineering.h"
#include "era_charter.h"
#include "era_trainer.h"
#include "era_balance.h"
#include "era_profile.h"
#include "era_calendar.h"
#include "era_battle.h"
#include "era_landmarks.h"
#include "era_skills.h"
#include "era_options.h"
#include "era_neutral.h"
#include "era_mortality.h"
#include "era_magic.h"
#include "era_ranks.h"
#include "era_translation.h"
#include "era_wallpaper.h"
#include "era_sites.h"
#include "era_bank.h"
#include "era_machines.h"
#include "artifact.h"
#include "sskilltraits.h"
#include "spelldefs.h"
#include "kb.h"
#include "kbwin.h"
#include "winmgr.h"
#include "text.h"
#include "bridge.h"
#include "era_rule_host.h"
#include "state.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern THeroTraits g_heroTraitsStorage[kNumHeroPortraits];

namespace Era {
static HMODULE g_library;
static void* g_runtime;
static void* s_menu;
static ScriptChoice s_selection;
static std::string s_menuProfile;
static std::string s_launchChoice;
static unsigned s_menuRevision;
static Close g_close;
static Handles g_handles;
static ReadSetting g_setting;
static ChangeSetting g_changeSetting;
static Emit g_emit;
static EmitOne g_emitOne;
static ListenerAt g_listenerAt;
static unsigned g_generation = 1;
static Rules::Api s_ruleGame, s_ruleMenu;
static unsigned s_pendingQuotes;
namespace Rules {
const Api* active() { return s_ruleGame.session ? &s_ruleGame : NULL; }
const Api* catalogue() { return g_runtime || !s_ruleMenu.session ? active() : &s_ruleMenu; }
unsigned generation() { return g_generation; }
void retainRuntime() { ++s_pendingQuotes; }
void releaseRuntime()
{
    if (!--s_pendingQuotes && !s_menu && !g_runtime && g_library) {
        FreeLibrary(g_library);
        g_library = NULL;
    }
}
}
static ScenarioResult g_rules = { -1, "", "", 0, 8, 8 };
static const char* g_originalSmall;
static const char* g_originalLarge;

static std::string logFile()
{
    return profileDirectory() ? std::string(profileDirectory()) + "\\era.log" : std::string("era.log");
}

static void __cdecl writeLog(const char* message)
{
    OutputDebugStringA(message);
    OutputDebugStringA("\n");
    FILE* file = fopen(logFile().c_str(), "at");
    if (file) {
        fprintf(file, "%s\n", message);
        fclose(file);
    }
}

// Headless runs intercept reports to check errors. Handler coverage uses
// the same output streams without entering the error callback.
void __cdecl report(const char* message)
{
    writeLog(message);
}

static void __cdecl handlerFailed(const char* failure)
{
    report(failure);
    scriptFailed(failure);
}

bool findProfile(char (&folder)[MAX_PATH], char (&config)[MAX_PATH])
{
    DWORD size = GetModuleFileNameA(NULL, folder, sizeof(folder));
    if (!size || size >= sizeof(folder))
        return false;
    char* base = strrchr(folder, '\\');
    if (!base || base - folder + 18 >= MAX_PATH)
        return false;
    base[1] = 0;
    if (profileDirectory()) {
        if (!profileConfig())
            return false;
        strcpy(config, profileConfig());
        return true;
    }
    sprintf(config, "%sera.cfg", folder);
    return GetFileAttributesA(config) != (DWORD)-1;
}

unsigned ObstacleRolls::s_depth;

ObstacleRolls::ObstacleRolls()
{
    ++s_depth;
    if (plugins()) {
        SRand(lastSeed());
        SRandom(0, 7);
    }
}

ObstacleRolls::~ObstacleRolls()
{
    --s_depth;
}

// Some port records store two bytes as one roll. Keep the order of those
// two draws independent of the width available to a single script request.
unsigned short roll16()
{
    int high = Random(0, 255);
    return static_cast<unsigned short>(high * 256 + Random(0, 255));
}

static unsigned independentSeed()
{
    GUID id;
    if (SUCCEEDED(CoCreateGuid(&id)))
        return id.Data1;
    return GetTickCount() ^ (GetCurrentProcessId() << 16);
}

// VR:T has its own stream, including on a reload (Erm.pas:8254).
int __cdecl randomApart(int low, int high)
{
    static RandomStream separate(independentSeed());
    return separate.between(low, high);
}

// RandomSkin.era 0x412B01 calls Delphi Random (0x402E74). The high
// 32 bits of the unsigned product select a slot, including slot zero.
int wallpaperIndex(unsigned& state, int count)
{
    state = state * 0x08088405u + 1;
    return static_cast<int>((static_cast<unsigned __int64>(state) * count) >> 32);
}

// Rainbow (0x4A3E10, 0x42B500) uses the new closing brace unless the
// setting is present, nonempty and different from the string "0".
static bool oldClosingBracketOpt()
{
    const char* key = "Text.OldClosingBracketOpt";
    char value[64] = "";
    if (!GetPrivateProfileStringA("Era", key, "", value, sizeof(value), ".\\heroes3.ini") &&
        ResourceManager::ExpansionDirectory()) {
        const std::string path = std::string(ResourceManager::ExpansionDirectory()) + "\\heroes3.ini";
        GetPrivateProfileStringA("Era", key, "", value, sizeof(value), path.c_str());
    }
    value[strcspn(value, " \t;")] = 0;
    return value[0] && strcmp(value, "0") != 0;
}

void prepareResources()
{
    char folder[MAX_PATH], config[MAX_PATH];
    if (findProfile(folder, config)) {
        ResourceManager::OpenExpansion();
        font::SetOldClosingBracketOpt(oldClosingBracketOpt());
        ResourceManager::OpenMods();
    }
}

static int __cdecl drawNumber(int low, int high)
{
    return Random(low, high);
}

static const char* __cdecl nameOf(int kind, int id)
{
    static const int sizes[] = { kNumCreatureAndSiegeWeaponTypes, kNumCreatureAndSiegeWeaponTypes,
                                 kNumArtifactTypes, kNumSpells, kNumSecSkills };
    if (unsigned(kind) >= thingKinds || unsigned(id) >= unsigned(sizes[kind]))
        return "";
    switch (kind) {
    case thingUnit: return akCreatureTypeTraits[id].m_name;
    case thingUnits: return akCreatureTypeTraits[id].m_plural_name;
    case thingArtifact: return akArtifactTraits[id].m_name;
    case thingSpell: return akSpellTraits[id].m_name;
    default: return akSSkillTraits[id].m_name;
    }
}

static const char* __cdecl translation(const char* name) { return translatedText(name); }
static const char* __cdecl withCommon(const char* name) { return findModText(name); }

static void __cdecl linePicture(const char* name, int group, int frame, const char* style, char* out, unsigned size)
{
    const std::string text = font::PictureText(name, group, frame, style);
    if (!text.empty() && text.size() < size) {
        strcpy(out, text.c_str());
        return;
    }
    char line[160];
    _snprintf(line, sizeof(line) - 1, "The picture %s:%d:%d in a text is missing", name, group, frame);
    line[sizeof(line) - 1] = 0;
    report(line);
}

// Use the saved game's selection in memory. Loading must leave era.cfg and options.dat
// alone, including between two scenarios of the same campaign.
static bool openRuntime(const std::string& choice, void*& runtime)
{
    char folder[MAX_PATH], config[MAX_PATH], pack[MAX_PATH], dll[MAX_PATH];
    if (!findProfile(folder, config)) {
        if (profileConfig())
            report("Cannot locate executable directory for EraLuau.dll and era.pack");
        return false;
    }
    sprintf(pack, "%sera.pack", folder);
    sprintf(dll, "%sEraLuau.dll", folder);
    if (!g_library)
        g_library = LoadLibraryA(dll);
    if (!g_library) {
        report("Could not load EraLuau.dll");
        return false;
    }

    Rules::OpenRules openRules = reinterpret_cast<Rules::OpenRules>(GetProcAddress(g_library, "EraOpenRulesV2"));
    if (openRules) {
        Rules::Api& api = &runtime == &s_menu ? s_ruleMenu : s_ruleGame;
        std::string profile(choice);
        if (&runtime != &s_menu && choice.empty() && !readFile(config, profile)) {
            report("Cannot read the rule profile");
            return false;
        }
        Error failure = {0};
        if (!openRules(schemaId, sizeof(api), pack, profile.c_str(), profile.size(), &api, &failure)) {
            report(failure.text);
            return false;
        }
        runtime = api.session;
        if (&runtime == &s_menu) {
            // The linked catalogue is sorted by feature. Report only
            // selected definitions, independent of the order in era.cfg.
            std::string enabled;
            for (unsigned i = 0; ; ++i) {
                const char* key = api.game->selected(runtime, i);
                if (!key)
                    break;
                if (!enabled.empty())
                    enabled += "\n";
                enabled += key;
            }
            if (!enabled.empty())
                writeLog(enabled.c_str());
        }
        g_close = api.close;
        g_setting = api.setting;
        g_changeSetting = api.configure;
        // The game resolves native systems in a fixed order. The public
        // author interface still consists solely of pure rule proposals.
        g_handles = api.game->handles;
        g_listenerAt = api.game->service;
        g_emit = api.game->combine;
        g_emitOne = api.game->action;
        if (&runtime != &s_menu)
            api.game->attach(runtime, drawNumber, nameOf, handlerFailed);
        return true;
    }

    // Only the separate reference interpreter exports this older protocol.
    Open open = reinterpret_cast<Open>(GetProcAddress(g_library, "EraOpenV1"));
    OpenSaved openSaved = reinterpret_cast<OpenSaved>(GetProcAddress(g_library, "EraOpenSavedV1"));
    g_close = reinterpret_cast<Close>(GetProcAddress(g_library, "EraCloseV1"));
    g_handles = reinterpret_cast<Handles>(GetProcAddress(g_library, "EraHandlesV1"));
    g_emit = reinterpret_cast<Emit>(GetProcAddress(g_library, "EraEmitV1"));
    g_emitOne = reinterpret_cast<EmitOne>(GetProcAddress(g_library, "EraEmitOneV1"));
    g_listenerAt = reinterpret_cast<ListenerAt>(GetProcAddress(g_library, "EraListenerV2"));
    g_setting = reinterpret_cast<ReadSetting>(GetProcAddress(g_library, "EraSettingV1"));
    g_changeSetting = reinterpret_cast<ChangeSetting>(GetProcAddress(g_library, "EraChangeSettingV1"));
    Draws draws = reinterpret_cast<Draws>(GetProcAddress(g_library, "EraDrawV1"));
    Draws apart = reinterpret_cast<Draws>(GetProcAddress(g_library, "EraDrawApartV1"));
    Names names = reinterpret_cast<Names>(GetProcAddress(g_library, "EraNamesV1"));
    LinePictures pictures = reinterpret_cast<LinePictures>(GetProcAddress(g_library, "EraPictureV1"));
    Failures failures = reinterpret_cast<Failures>(GetProcAddress(g_library, "EraFailuresV1"));
    TranslationsV2 translations = reinterpret_cast<TranslationsV2>(GetProcAddress(g_library, "EraTranslateV2"));
    const bool menu = &runtime == &s_menu;
    if (!open || ((menu || !choice.empty()) && !openSaved) || !g_close || !g_handles || !g_emit ||
        !g_emitOne || !g_listenerAt || !draws || !apart || !names || !pictures ||
        !failures || !translations || !g_setting || !g_changeSetting) {
        report("EraLuau.dll is missing a required entry point");
        return false;
    }
    Error error;
    if (choice.empty() && !menu)
        runtime = open(schemaId, pack, config, report, &error);
    else
        runtime = openSaved(schemaId, pack, choice.c_str(), choice.size(), report, &error);
    if (!runtime) {
        report(schemaMarker);
        report(error.text);
    } else {
        if (!menu) {
            draws(runtime, drawNumber);
            apart(runtime, randomApart);
            names(runtime, nameOf);
            pictures(runtime, linePicture);
        }
        failures(runtime, menu ? report : handlerFailed);
        translations(runtime, translation, withCommon);
        char enabled[2];
        if (GetEnvironmentVariableA("H3ERA_TRACE_EVENTS", enabled, sizeof(enabled)) == 1
            && enabled[0] == '1') {
            Trace trace = reinterpret_cast<Trace>(GetProcAddress(g_library, "EraTraceV1"));
            if (trace)
                trace(runtime, writeLog);
            else
                report("EraLuau.dll has no event trace support");
        }
    }
    return runtime != NULL;
}

void closeMenu()
{
    if (s_menu) {
        releaseGeneration();
        g_close(s_menu);
    }
    s_menu = NULL;
    memset(&s_ruleMenu, 0, sizeof(s_ruleMenu));
    s_menuProfile.erase();
    if (!g_runtime && !s_pendingQuotes && g_library) {
        FreeLibrary(g_library);
        g_library = NULL;
    }
}

static void closeRuntime()
{
    if (g_runtime) {
        g_close(g_runtime);
        if (!++g_generation)
            ++g_generation;
    }
    g_runtime = NULL;
    memset(&s_ruleGame, 0, sizeof(s_ruleGame));
    closeMenu();
}

// The preflight snapshot contains both era.cfg and the raw WoG options.
// Only a real scenario receives startup defaults, game actors and dice.
bool prepareMenu()
{
    if (!installed()) {
        closeMenu();
        return false;
    }
    ScriptChoice selection;
    std::string profile, error;
    if (!selection.load(error,false,&profile)) {
        closeMenu();
        report(error.c_str());
        return false;
    }
    if (s_menu && profile==s_menuProfile &&
        !memcmp(selection.options(),s_selection.options(),OptionCount*sizeof(int)))
        return true;
    closeMenu();
    if (!openRuntime(profile,s_menu)) {
        closeMenu();
        return false;
    }
    s_selection = selection;
    s_menuProfile.swap(profile);
    if (!++s_menuRevision)
        ++s_menuRevision;
    return true;
}

unsigned menuRevision() { return s_menu && !network() ? s_menuRevision : 0; }

int menuOption(int number)
{
    return menuRevision() && unsigned(number)<OptionCount ? s_selection.option(number) : 0;
}

bool dispatchMenu(Event event, const void* input, unsigned inputSize, void* output, unsigned outputSize)
{
    if (!menuRevision() || !g_handles || !g_handles(s_menu,event))
        return false;
    Error first;
    return g_emit(s_menu,event,input,inputSize,output,outputSize,&first)!=0;
}

GenerationLaunch::GenerationLaunch(bool generated)
{
    if (generated && menuRevision())
        s_launchChoice = s_selection.launchText();
}

GenerationLaunch::~GenerationLaunch()
{
    s_launchChoice.erase();
}

// Fail before the menu opens if this installation cannot run the selected rules.
bool preflightProfile()
{
    if (!installed()) {
        closeMenu();
        return network() || !profileConfig();
    }
    if (!prepareMenu())
        return false;
    markFreshestSavegame();
    return true;
}

bool ruleProfile() { return s_ruleMenu.session || s_ruleGame.session; }
bool running() { return g_runtime != NULL; }

bool handles(Event event)
{
    return g_runtime && g_handles && g_handles(g_runtime, event) != 0;
}

int moduleSetting(const char* module) { return g_runtime ? g_setting(g_runtime, module) : -1; }

int chosenModule(const char* module)
{
    return running() ? moduleSetting(module) : nextSetting(module);
}

void changeModuleSetting(const char* module, int value)
{
    if (g_runtime && g_changeSetting)
        g_changeSetting(g_runtime, module, value);
}

// The first failure of each module at each event in a scenario, as "module onEvent: error". The
// player sees them from s_told on.
static std::vector<std::string> s_failures;
static unsigned s_told;

static std::string failedPlace(const std::string& failure)
{
    const std::string::size_type end = failure.find(": ");
    return end == std::string::npos ? std::string() : failure.substr(0, end);
}

void scriptFailed(const char* failure)
{
    for (unsigned i = 0; i < s_failures.size(); ++i)
        if (failedPlace(s_failures[i]) == failedPlace(failure))
            return;
    s_failures.push_back(failure);
}

// ERA asks at once, in a window with the title "ERM Error", the error in red, its place and the
// question whether to save the variables (ReportErmError in Erm.pas). An event of the port can come
// from a battle, from an open window or from a computer's turn, so its window waits for the map.
void tellFailures()
{
    enum { AtOnce = 3 };
    char path[MAX_PATH], *name;
    for (int shown = 1; s_told < s_failures.size(); ++shown) {
        std::string place = failedPlace(s_failures[s_told]);
        std::string error = s_failures[s_told].substr(place.empty() ? 0 : place.size() + 2);
        ++s_told;
        // Luau begins an error with [string "script"]:line: and ERA gives the place as script:line.
        const std::string::size_type quote = error.find("\"]:"), end = error.find(": ");
        if (!error.compare(0, 9, "[string \"") && quote < end && end != std::string::npos) {
            place = error.substr(9, quote - 9) + error.substr(quote + 2, end - quote - 2) + " (" + place + ")";
            error.erase(0, end + 2);
        }
        // Braces color a text of the game.
        for (unsigned i = 0; i < error.size(); ++i)
            if (error[i] == '{' || error[i] == '}')
                error[i] = error[i] == '{' ? '(' : ')';
        std::string text = "{Script Error}\n\n\x1c" + error + "\x1f\n";
        if (!place.empty())
            text += "Location: " + place + "\n";
        text += "\n";
        if (shown == AtOnce && s_told < s_failures.size()) {
            char more[80];
            const int rest = int(s_failures.size() - s_told);
            sprintf(more, rest == 1 ? "One more error is only in the log.\n" :
                "%d more errors are only in the log.\n", rest);
            text += more;
            s_told = s_failures.size();
        }
        text += "The log is ";
        text += GetFullPathNameA(logFile().c_str(), sizeof(path), path, &name) ? path : logFile().c_str();
        NormalDialog(text.c_str(), NORMAL_DIALOG_DEFAULT);
    }
}

bool dispatch(Event event, const void* input, unsigned inputSize, void* output, unsigned outputSize)
{
    Error first;
    if (!handles(event))
        return false;
    return g_emit(g_runtime, event, input, inputSize, output, outputSize, &first) != 0;
}

static bool readListener(Event event, unsigned index, Listener& who)
{
    int priority = 0;
    const char* name = g_runtime && g_listenerAt ? g_listenerAt(g_runtime, event, index, &priority) : NULL;
    if (!name || strlen(name) >= sizeof(who.module)) {
        memset(&who, 0, sizeof(who));
        return false;
    }
    who.event = event;
    who.index = index;
    who.priority = priority;
    strcpy(who.module, name);
    who.generation = g_generation;
    return true;
}

bool firstListener(Event event, Listener& who)
{
    return readListener(event, 0, who);
}

bool activeListener(const Listener& who)
{
    if (!g_runtime || !g_listenerAt || who.generation != g_generation)
        return false;
    int priority = 0;
    const char* name = g_listenerAt(g_runtime, who.event, who.index, &priority);
    return name && who.priority == priority && !strncmp(name, who.module, sizeof(who.module));
}

bool nextListener(Listener& who)
{
    return activeListener(who) && readListener(who.event, who.index + 1, who);
}

bool subscribed(Event event, const char* module)
{
    if (!g_runtime || !g_listenerAt || !module)
        return false;
    for (unsigned i = 0; ; ++i) {
        int priority = 0;
        const char* name = g_listenerAt(g_runtime, event, i, &priority);
        if (!name)
            return false;
        if (!strcmp(name, module))
            return true;
    }
}

bool dispatchOne(Event expected, const Listener& who, const void* input, unsigned inputSize,
                 void* output, unsigned outputSize)
{
    if (who.event != expected || !activeListener(who))
        return false;
    Error first;
    return g_emitOne(g_runtime, expected, who.index, input, inputSize, output, outputSize, &first) != 0;
}

void rejectRequest(const Listener& who, const char* reason)
{
    if (!who.generation)
        return;
    Error error;
    _snprintf(error.text, sizeof(error.text) - 1, "%.64s %s: %s", who.module, eventLabel(who.event), reason);
    error.text[sizeof(error.text) - 1] = 0;
    // Keep an old scene's diagnostic out of the new player's dialogs.
    if (activeListener(who))
        handlerFailed(error.text);
    else
        report(error.text);
}

enum PatchSource { SELECTED_PROFILE, COMPLETE_SAVE };
static PatchSource s_patchSource = SELECTED_PROFILE;

bool profilePatches()
{
    return s_patchSource == SELECTED_PROFILE && !network() && (plugins() || moddedProfile());
}

bool useEraRolls()
{
    return profilePatches();
}

void loadPlainScenario()
{
    endScenario();
    clearState();
    s_patchSource = COMPLETE_SAVE;
}

void endScenario()
{
    s_patchSource = SELECTED_PROFILE;
    s_failures.clear();
    s_told = 0;
    startTrainer(false,false);
    clearWeek();
    resetSpecies();
    resetCharter();
    Rules::resetRosterValues();
    resetOptions();
    clearMapState();
    restoreHeroes();
    restoreNavigators();
    configureClassic(NULL);
    endFestival();
    restoreRoster();
    restoreTraits();
    restoreSpells();
    restoreBalance();
    classTemplates(true);
    if (g_runtime)
        pluginTables(true);
    clearCreatureBonuses();
    closeRuntime();
    configureRanks(NULL);
    configureMovement();

    if (g_originalSmall) {
        THeroTraits& traits = g_heroTraitsStorage[g_rules.portrait];
        traits.m_small_portrait_name = g_originalSmall;
        traits.m_large_portrait_name = g_originalLarge;
        g_originalSmall = NULL;
    }
    ScenarioResult defaults = { -1, "", "", 0, 8, 8 };
    g_rules = defaults;
    ResourceManager::ShowClassPictures(false);
    translateNames();
}

static bool safeName(const char* name)
{
    return name[0] && !name[strspn(name, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")];
}

bool bitmapAvailable(const char* name)
{
    char path[32], stem[13];
    size_t n = strlen(name);
    if (n < 5 || n > 12 || stricmp(name + n - 4, ".pcx"))
        return false;
    strcpy(stem, name);
    stem[n - 4] = 0;
    if (!safeName(stem))
        return false;
    sprintf(path, "DATA\\%s", name);
    return GetFileAttributesA(path) != (DWORD)-1 || ResourceManager::PointToBitmapResource(name) != NULL;
}

bool network() { return gbRemoteOn != 0; }

// 9000 wog - stdlib.erm:957: one number for the whole game, which makes a seed of
// a place on the map.
int scriptSeed()
{
    if (!read(ScriptSeed, 0))
        store(ScriptSeed, 0, randomApart(11, 55));
    return read(ScriptSeed, 0);
}

void restoreSearchDistance()
{
    if (!plugins() || !g_rules.searchSlot)
        return;
    // Older saves have no entry. Keep the scenario's configuration in
    // that case. The one-based encoding preserves an explicit UN:J4/0.
    const int saved = read(AISearchRadius, g_rules.searchSlot);
    if (saved)
        g_rules.searchDistance = saved - 1;
}

int currentCampaignId()
{
    if (!gbInCampaign)
        return -1;
    const int campaign = gpGame->sCampaign.getCurrentCampaign();
    return unsigned(campaign) <= CAMPAIGN_CUSTOM ? campaign : -1;
}

bool beginScenario(bool loading, const std::string& savedChoice)
{
    endScenario();
    if (!gbInCampaign || loading)
        clearState();
    // The original sends variables of the scripts to the other computers. This port
    // does not, and a modded game must never silently join an unmodded peer.
    if (network()) {
        char folder[MAX_PATH], config[MAX_PATH];
        if (findProfile(folder, config))
            report("No scripts run in a network game.");
        return true;
    }
    if (!installed())
        return savedChoice.empty() && s_launchChoice.empty();
    std::string choice(savedChoice);
    if (!loading && choice.empty())
        choice.swap(s_launchChoice);
    if (!beginChoice(choice) || !openRuntime(choice,g_runtime)) {
        closeRuntime();
        return false;
    }
    if (s_ruleGame.session && !loading)
        s_ruleGame.start(s_ruleGame.session, unsigned(lastSeed()));
    Scenario scenario = {{0}};
    scenario.loading = loading;
    scenario.campaignId = currentCampaignId();
    scenario.generated = generatedMap();
    scenario.expanded = unitAvailable(eCreatureSupremeArchangel);
    if (gbInCampaign) {
        const char* file = gpGame->sCampaign.CampaignFilename.c_str();
        const char* leaf = file;
        for (; *file; ++file)
            if (*file == '\\' || *file == '/')
                leaf = file + 1;
        if (strlen(leaf) < sizeof(scenario.campaign))
            strcpy(scenario.campaign, leaf);
        scenario.scenario = gpGame->sCampaign.get_scenario_id() + 1;
    }
    // Each map starts with the normal movement limit, even after a game
    // whose scripts had extended or restricted the computer's search.
    g_rules.searchDistance = 32000;
    emit(scenario, g_rules);
    if (!loading && g_rules.searchSlot)
        store(AISearchRadius, g_rules.searchSlot, g_rules.searchDistance + 1);
    ResourceManager::ShowClassPictures(g_rules.advanced != 0);
    if (g_rules.wallpapers)
        chooseWallpapers();
    configureClassic(&g_rules.classic);
    pluginTables(false);
    classTemplates(false);
    if (loading)
        mapComplete();
    else
        store(ScriptSeed, 0, randomApart(11, 55));
    configureOptions();
    configureBalance(loading);
    if (factionPolicy().neutral) g_rules.neutralTown = 1;
    configureTraits(g_rules.persistentRanks != 0);
    if (loading)
        lateClasses();
    configureRoster();
    if (!loading)
        Rules::loadRosterValues();
    configureLandmarks();
    sitePictures();
    configureSpells();
    keepSpells();
    configureRanks(&g_rules);
    configureMovement();
    if (g_rules.portrait >= 0 && gbInCampaign) {
        if (bitmapAvailable(g_rules.portraitSmall) && bitmapAvailable(g_rules.portraitLarge)) {
            THeroTraits& traits = g_heroTraitsStorage[g_rules.portrait];
            g_originalSmall = traits.m_small_portrait_name;
            g_originalLarge = traits.m_large_portrait_name;
            traits.m_small_portrait_name = g_rules.portraitSmall;
            traits.m_large_portrait_name = g_rules.portraitLarge;
        } else {
            report("Campaign portrait unavailable. Keeping the original portraits.");
        }
    }
    return true;
}

bool personalDwellingGoal(int& kind, int& subtype)
{
    const CampaignGoal& goal = g_rules.dwellingGoal;
    kind = goal.kind;
    subtype = goal.subtype;
    return gbInCampaign && goal.personal;
}

bool generatedMap()
{
    if (gbInCampaign)
        return false;
    // The scenario selector uses this directory for new and saved random
    // maps. Keep the same distinction when restoring a saved campaign.
    return stricmp(gpGame->sSetup.m_path, "random_maps") == 0;
}

int armorBonus(int level)
{
    return g_rules.armorBonusPerLevels ? level / g_rules.armorBonusPerLevels : 0;
}

bool allowTownless() { return g_rules.allowTownless != 0; }

bool neutralTown() { return g_rules.neutralTown != 0; }
bool hasMithril() { return g_rules.mithril != 0; }
int mithrilValue() { return hasMithril() && handles(onMithrilFind) ? g_rules.mithrilValue : 0; }
bool mithrilEnhancements() { return hasMithril() && handles(onEnhance); }
bool upgradedTent() { return g_rules.upgradedTent != 0; }
bool reMagic() { return g_rules.remagic != 0; }
bool bank() { return g_rules.bank != 0; }
bool transfers() { return g_rules.transfers || Rules::available(Rules::Market) || Rules::available(Rules::Project); }
bool smallLoans() { return !bank() && g_rules.smallLoans != 0; }
bool veil() { return g_rules.veil != 0; }
bool capturesSites() { return g_rules.captureSites != 0; }
int disguiseUnit() { return veil() ? g_rules.disguises : -1; }
int veilMorale() { return g_rules.veilMorale; }
int maxHeroes() { return g_rules.maxHeroes; }
int maxSkills() { return g_rules.maxSkills; }
int shownSkills() { return g_rules.tenSkills ? 10 : kNumSecSkillsPerHero; }
bool tavernPreview() { return g_rules.tavernPreview != 0; }
bool artifactInfo() { return g_rules.artifactInfo != 0; }
bool speciesTraining() { return g_rules.speciesTraining != 0; }
bool advancedClasses() { return g_runtime && g_rules.advanced!=0; }
bool guardGrowth() { return g_rules.guardGrowth!=0; }
void setGuardGrowth(bool on) { g_rules.guardGrowth=on; }
bool singleSlot() { return g_rules.singleSlot != 0; }
int unarmedSpeed() { return g_rules.unarmedSpeed; }

int searchDistance()
{
    return plugins() ? g_rules.searchDistance : 32000;
}

bool townEstates() { return g_rules.townEstates != 0; }
bool haveWorkers() { return g_rules.workers; }
// Advanced Classes has its own rule for the Eagle Eye.
bool canLearnInBattle() { return !g_rules.disableEagleEye && !advancedClasses(); }
int expertResistance() { return g_rules.expertResistance ? g_rules.expertResistance : 20; }
bool captureMachines() { return g_rules.captureMachines != 0; }
bool plugins() { return g_runtime != 0; }

bool installed()
{
    char folder[MAX_PATH], config[MAX_PATH];
    return !network() && findProfile(folder, config);
}

int nextSetting(const char* module, int standard)
{
    if (menuRevision())
        return g_setting(s_menu, module);
    // Initial resource loading and legacy starts can precede preflight.
    char folder[MAX_PATH], config[MAX_PATH];
    if (!findProfile(folder, config))
        return -1;
    FILE* file = fopen(config, "rt");
    if (!file)
        return -1;
    int setting = -1;
    char line[256], name[256];
    while (fgets(line, sizeof(line), file)) {
        char* remark = strchr(line, '#');
        if (remark)
            *remark = 0;
        int value;
        const int words = sscanf(line, "%255s %d", name, &value);
        if (words >= 1 && !strcmp(name, module))
            setting = words == 2 ? value : standard;
    }
    fclose(file);
    return setting;
}
static int between(int low, int score, int high)
{
    return score < low ? low : (score > high ? high : score);
}
int luckLimit(int luck)
{
    return between(g_rules.luckMin ? g_rules.luckMin : -3, luck,
                   g_rules.luckMax ? g_rules.luckMax : 3);
}
int moraleLimit(int morale)
{
    return between(g_rules.moraleMin ? g_rules.moraleMin : -3, morale,
                   g_rules.moraleMax ? g_rules.moraleMax : 3);
}
// A roll of 1 to the first number that does not exceed the second acts.
bool goodMorale(int score)
{
    if (machineMorale())
        return (g_rules.moraleRoll ? min(score, int(g_rules.moraleTop)) : moraleLimit(score)) >= 1;
    if (!g_rules.moraleRoll)
        return SRandom(1, GOOD_MORALE_LUCK_ROLL) <= moraleLimit(score);
    return SRandom(1, g_rules.moraleRoll) <= min(score, int(g_rules.moraleTop));
}
bool badMorale(int score)
{
    return SRandom(1, g_rules.badMoraleRoll ? g_rules.badMoraleRoll : 12) <= -moraleLimit(score);
}
void newGame()
{
    if (!handles(onNewGame))
        return;
    NewGame event = {{{0}}};
    NewGameResult result = {{{0}}};
    int i, j;
    for (i = 0; i < kNumPlayers; ++i) {
        event.players[i].occupied = !gpGame->playerDead[i];
        event.players[i].human = gpGame->player[i].IsHuman();
        event.players[i].color = i;
        strncpy(event.names[i], gpGame->GetPlayerName(i), sizeof(event.names[i]) - 1);
        strncpy(event.colors[i], gColors[i], sizeof(event.colors[i]) - 1);
    }
    if (!emit(event, result))
        return;

    i32 balances[kNumPlayers][NUM_RESOURCES];
    for (i = 0; i < kNumPlayers; ++i) {
        const Bonus& b = result.bonuses[i];
        const int grants[] = { b.wood, b.mercury, b.ore, b.sulfur, b.crystal, b.gems, b.gold };
        for (j = 0; j < NUM_RESOURCES; ++j) {
            i32 balance = gpGame->player[i].resources[j];
            if (balance > INT_MAX - grants[j]) {
                report("Rejected starting grants for balance overflow");
                return;
            }
            balances[i][j] = balance + grants[j];
        }
    }
    if (result.title[0]) {
        Box box;
        BoxResult marked;
        beginBox(box, BoxCheck, result.title);
        box.count = kNumPlayers;
        for (i = 0; i < kNumPlayers; ++i) {
            strcpy(box.rows[i], result.rows[i]);
            box.marks[i] = result.reveal[i];
        }
        showBox(box, marked);
        for (i = 0; i < kNumPlayers; ++i)
            result.reveal[i] = marked.marks[i];
    }
    for (i = 0; i < kNumPlayers; ++i) {
        // The player records exist for all eight colors, even on a two-player map.
        for (j = 0; j < NUM_RESOURCES; ++j)
            gpGame->player[i].resources[j] = balances[i][j];
        if (event.players[i].occupied && result.reveal[i]) {
            for (int z = 0; z < gpGame->GetNumMapLevels(); ++z)
                gpGame->SetVisibility(MAP_WIDTH / 2, MAP_HEIGHT / 2, z, i, MAP_WIDTH, false);
        }
    }
}

bool allowedSaveSlot(const char* name)
{
    if (!name || !*name || *name == ' ')
        return false;
    // The Russian catalog uses Cyrillic letters in CP1251 and a space
    // inside the name. The extension and directory still belong to the game.
    for (const unsigned char* p = (const unsigned char*)name; *p; ++p) {
        const int c = *p;
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '_' || c == '-' || (c == ' ' && p[1]) || c >= 0xC0 || c == 0xA8 || c == 0xB8)
            continue;
        return false;
    }
    static const char* devices[] = { "con", "aux", "prn", "nul" };
    for (int i = 0; i < 4; ++i)
        if (!stricmp(name, devices[i]))
            return false;
    return !(strlen(name) == 4 && name[3] >= '0' && name[3] <= '9' &&
             (!strnicmp(name, "com", 3) || !strnicmp(name, "lpt", 3)));
}

static bool localQuickSavings()
{
    return !network() && handles(onSave) && gpCurPlayer && gpCurPlayer->IsLocalHuman();
}

// Campaigns all share .CGM. Use their internal number, or the custom
// campaign's filename without the installation path or translated title.
static void campaignSlot(SaveResult& request)
{
    const int id = currentCampaignId();
    char suffix[24];
    if (unsigned(id) < CAMPAIGN_CUSTOM) {
        sprintf(suffix, " Campaign %d", id + 1);
    } else {
        const char* file = gpGame->sCampaign.CampaignFilename.c_str();
        unsigned value = 2166136261u;
        for (; *file; ++file) {
            unsigned char ch = *file;
            if (ch == '/' || ch == '\\') {
                value = 2166136261u;
                continue;
            }
            if (ch >= 'A' && ch <= 'Z')
                ch += 'a' - 'A';
            value = (value ^ ch) * 16777619u;
        }
        sprintf(suffix, " Map %08X", value);
    }
    request.slot[sizeof(request.slot) - strlen(suffix) - 1] = 0;
    strcat(request.slot, suffix);
}

bool saveGame(SaveKey key)
{
    if (!localQuickSavings() || gbGameOver)
        return false;
    Save event = { key, gpGame->day, giCurPlayer };
    SaveResult request = {{0}};
    if (!emit(event, request) || !request.slot[0])
        return false;
    if (gbInCampaign)
        campaignSlot(request);
    if (!allowedSaveSlot(request.slot)) {
        report("Rejected unsafe save slot");
        return false;
    }
    // Quick Savings:83 skips DemobilizeCurrHero so S and F5 leave the
    // cursor, route and current hero alone. Keep the hero on the saved
    // map even if a different hero will be selected first when it loads.
    const bool shortcut = key != Autosave;
    bool saved;
    {
        type_cell_adjuster heroOnMap;
        if (shortcut && gpAdvManager->bCurHeroMobile)
            heroOnMap.place_mobile_hero();
        saved = gpGame->SaveGame(request.slot, true, shortcut, true, false);
    }
    // Original bug (era - quick savings.erm, 83-86): even after the
    // save failed the script announced success. A rejected replacement
    // keeps the old file, so leave the failure message as the last word.
    if (saved && request.notice[0])
        chatMan.QuietMsg(request.notice);
    return true;
}

} // namespace Era
