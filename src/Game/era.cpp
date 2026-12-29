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
#include "era_world_api.h"
#include "era_schema.h"
#include "misc.h"
#include "era_random.h"
#include <objbase.h>
#include "armygrp.h"
#include "era_arcana.h"
#include "era_repairs.h"
#include "era_window.h"
#include "era_festival.h"
#include "era_career.h"
#include "era_commanders.h"
#include "era_creatures.h"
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
#include "era_market.h"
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
static std::string s_menuProfile;
static std::string s_launchChoice;
static unsigned s_menuRevision;
static unsigned g_generation = 1;
static Rules::Api s_ruleGame, s_ruleMenu;
static unsigned s_pendingQuotes;
namespace Rules {
const Api* active() { return s_ruleGame.session ? &s_ruleGame : NULL; }
const Api* catalogue() { return !s_ruleGame.session && s_ruleMenu.session ? &s_ruleMenu : active(); }
unsigned generation() { return g_generation; }
void retainRuntime() { ++s_pendingQuotes; }
void releaseRuntime()
{
    if (!--s_pendingQuotes && !s_ruleMenu.session && !s_ruleGame.session && g_library) {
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

// A preflight catalogue has no actors or random stream. The game session
// opens the same pack with a fresh profile or the choice stored in a save.
static bool openRuntime(Rules::Api& api, const char* folder, const std::string& profile)
{
    char pack[MAX_PATH], dll[MAX_PATH];
    sprintf(pack, "%sera.pack", folder);
    sprintf(dll, "%sEraLuau.dll", folder);
    if (!g_library)
        g_library = LoadLibraryA(dll);
    if (!g_library) {
        report("Could not load EraLuau.dll");
        return false;
    }

    Rules::OpenRules openRules = reinterpret_cast<Rules::OpenRules>(GetProcAddress(g_library, "EraOpenRulesV2"));
    if (!openRules) {
        report("EraLuau.dll does not support ERA Rules");
        return false;
    }
    Error failure = {0};
    if (!openRules(schemaId, sizeof(api), pack, profile.c_str(), profile.size(), &api, &failure)) {
        report(schemaMarker);
        report(failure.text);
        return false;
    }
    if (&api == &s_ruleGame) {
        api.game->attach(api.session, drawNumber, nameOf, handlerFailed, World::gate);
    } else {
        std::string enabled;
        for (unsigned i = 0; ; ++i) {
            const char* key = api.game->selected(api.session, i, NULL);
            if (!key)
                break;
            if (!enabled.empty())
                enabled += "\n";
            enabled += key;
        }
        if (!enabled.empty())
            writeLog(enabled.c_str());
    }
    return true;
}

void closeMenu()
{
    if (s_ruleMenu.session) {
        releaseGeneration();
        s_ruleMenu.close(s_ruleMenu.session);
    }
    memset(&s_ruleMenu, 0, sizeof(s_ruleMenu));
    s_menuProfile.erase();
    if (!s_ruleGame.session && !s_pendingQuotes && g_library) {
        FreeLibrary(g_library);
        g_library = NULL;
    }
}

static void closeRuntime()
{
    if (s_ruleGame.session) {
        s_ruleGame.close(s_ruleGame.session);
        if (!++g_generation)
            ++g_generation;
    }
    memset(&s_ruleGame, 0, sizeof(s_ruleGame));
    closeMenu();
}

bool prepareMenu()
{
    char folder[MAX_PATH], config[MAX_PATH];
    if (network() || !findProfile(folder, config)) {
        closeMenu();
        return false;
    }
    std::string profile;
    if (!readFile(config, profile)) {
        closeMenu();
        report("Cannot read the rule profile");
        return false;
    }
    if (s_ruleMenu.session && profile == s_menuProfile)
        return true;
    closeMenu();
    if (!openRuntime(s_ruleMenu, folder, profile)) {
        closeMenu();
        return false;
    }
    s_menuProfile.swap(profile);
    if (!++s_menuRevision)
        ++s_menuRevision;
    return true;
}

unsigned menuRevision() { return s_ruleMenu.session && !network() ? s_menuRevision : 0; }

bool dispatchMenu(Event event, const void* input, unsigned inputSize, void* output, unsigned outputSize)
{
    if (!menuRevision() || !s_ruleMenu.game->handles(s_ruleMenu.session, event))
        return false;
    Error first;
    return s_ruleMenu.game->combine(s_ruleMenu.session, event, input, inputSize, output, outputSize, &first) != 0;
}

GenerationLaunch::GenerationLaunch(bool generated)
{
    if (generated && menuRevision())
        // A selected empty profile must survive a later change to era.cfg.
        s_launchChoice = s_menuProfile.empty() ? std::string("#\n") : s_menuProfile;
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

bool running() { return s_ruleGame.session != NULL; }

bool handles(Event event)
{
    return s_ruleGame.session && s_ruleGame.game->handles(s_ruleGame.session, event) != 0;
}

int moduleSetting(const char* module) { return s_ruleGame.session ? s_ruleGame.setting(s_ruleGame.session, module) : -1; }

int chosenModule(const char* module)
{
    return running() ? moduleSetting(module) : nextSetting(module);
}

void changeModuleSetting(const char* module, int value)
{
    if (s_ruleGame.session)
        s_ruleGame.configure(s_ruleGame.session, module, value);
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
    const World::WindowScope windows;
    return s_ruleGame.game->combine(s_ruleGame.session, event, input, inputSize, output, outputSize, &first) != 0;
}

static bool readListener(Event event, unsigned index, Listener& who)
{
    int priority = 0;
    const char* name = s_ruleGame.session ? s_ruleGame.game->service(s_ruleGame.session, event, index, &priority) : NULL;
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
    if (!s_ruleGame.session || who.generation != g_generation)
        return false;
    int priority = 0;
    const char* name = s_ruleGame.game->service(s_ruleGame.session, who.event, who.index, &priority);
    return name && who.priority == priority && !strncmp(name, who.module, sizeof(who.module));
}

bool nextListener(Listener& who)
{
    return activeListener(who) && readListener(who.event, who.index + 1, who);
}

const char* providerId(const char* role)
{
    return running() ? s_ruleGame.game->provider(s_ruleGame.session, role) : NULL;
}

bool nextProvider(const char* role)
{
    return s_ruleMenu.session && s_ruleMenu.game->provider(s_ruleMenu.session, role) != NULL;
}

bool hasProvider(const char* role)
{
    return providerId(role) != NULL;
}

bool provides(const Listener& who, const char* role)
{
    const char* owner = providerId(role);
    return owner && activeListener(who) && !strcmp(owner, who.module);
}

bool provider(Event event, const char* role, Listener& who)
{
    const char* owner = providerId(role);
    if (!owner || !firstListener(event, who))
        return false;
    do {
        if (!strcmp(owner, who.module))
            return true;
    } while (nextListener(who));
    return false;
}

bool subscribed(Event event, const char* module)
{
    if (!s_ruleGame.session || !module)
        return false;
    for (unsigned i = 0; ; ++i) {
        int priority = 0;
        const char* name = s_ruleGame.game->service(s_ruleGame.session, event, i, &priority);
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
    const World::WindowScope windows;
    return s_ruleGame.game->action(s_ruleGame.session, expected, who.index, input, inputSize, output, outputSize, &first) != 0;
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
    if (s_ruleGame.session)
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
    char folder[MAX_PATH], config[MAX_PATH];
    if (!findProfile(folder, config))
        return savedChoice.empty() && s_launchChoice.empty();
    std::string choice(savedChoice);
    if (!loading && choice.empty())
        choice.swap(s_launchChoice);
    if (choice.empty() && !readFile(config, choice)) {
        report("Cannot read the rule profile");
        return false;
    }
    if (!openRuntime(s_ruleGame, folder, choice)) {
        closeRuntime();
        return false;
    }
    if (!loading)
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
    g_rules.skillRanks = 3;
    g_rules.searchDistance = 32000;
    emit(scenario, g_rules);
    if (!loading)
        for (int face=0; face<2; ++face)
            if (g_rules.classPictures[face])
                store(ClassPicture,face,g_rules.classPictures[face]);
    if (!loading && g_rules.searchSlot)
        store(AISearchRadius, g_rules.searchSlot, g_rules.searchDistance + 1);
    ResourceManager::ShowClassPictures(classMedia());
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

bool allowTownless() { return g_rules.allowTownless != 0; }

bool neutralTown() { return g_rules.neutralTown != 0; }
bool hasMithril() { return g_rules.mithril != 0; }
int mithrilValue() { return hasMithril() && handles(onMithrilFind) ? g_rules.mithrilValue : 0; }
bool mithrilEnhancements() { return hasMithril() && handles(onEnhance); }
bool upgradedTent() { return g_rules.upgradedTent != 0; }
bool transfers() { return g_rules.transfers || Rules::available(Rules::Market) || Rules::available(Rules::Project); }
bool veil() { return g_rules.veil != 0; }
bool capturesSites() { return g_rules.captureSites != 0; }
int siteVision() { return g_rules.siteVision; }
int veilTown() { return g_rules.veilTown; }
int veilBuilding() { return g_rules.veilBuilding; }
int disguiseUnit() { return veil() ? g_rules.disguises : -1; }
int disguiseLevel(bool human, bool network)
{
    const DisguiseLevels& levels = g_rules.disguiseLevels;
    if (network)
        return human ? levels.networkHuman : levels.networkComputer;
    return human ? levels.human : levels.computer;
}
int veilMorale() { return g_rules.veilMorale; }
int maxHeroes() { return g_rules.maxHeroes; }
std::string guildProgress(int player, int guilds)
{
    ScreenHint e = {HintGuildCount};
    e.player = player;
    e.available = guilds;
    ScreenHintResult r = {{0}};
    return emit(e,r) ? r.message : "";
}

int maxSkills() { return g_rules.maxSkills; }
int skillPages() { return max(1, int(g_rules.skillPages)); }
const LevelDialog& levelDialog() { return g_rules.levelDialog; }
int shownSkills() { return g_rules.tenSkills ? 10 : kNumSecSkillsPerHero; }
bool tavernPreview() { return g_rules.tavernPreview != 0; }
bool artifactInfo() { return g_rules.artifactInfo != 0; }
bool speciesTraining() { return g_rules.speciesTraining != 0; }
bool hasCareers() { return hasProvider("careers"); }
int skillRanks() { return max(3, int(g_rules.skillRanks)); }
bool classMedia() { return running() && g_rules.classMedia != 0; }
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
bool canLearnInBattle() { return !g_rules.disableEagleEye; }
int expertResistance() { return g_rules.expertResistance ? g_rules.expertResistance : 20; }
bool captureMachines() { return g_rules.captureMachines != 0; }
bool plugins() { return running(); }

bool installed()
{
    char folder[MAX_PATH], config[MAX_PATH];
    return !network() && findProfile(folder, config);
}

int nextSetting(const char* module, int standard)
{
    if (menuRevision())
        return s_ruleMenu.setting(s_ruleMenu.session, module);
    // Initial resource loading can precede preflight.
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
