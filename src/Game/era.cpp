#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "advmgr.h"
#include "herotraits.h"
#include "resourcemanager.h"
#include "expansion.h"
#include "era.h"
#include "misc.h"
#include "era_repairs.h"
#include "era_festival.h"
#include "era_career.h"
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
#include "era_sites.h"
#include "era_bank.h"
#include "artifact.h"
#include "kb.h"
#include "winmgr.h"
#include "text.h"
#include "bridge.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

extern THeroTraits g_heroTraitsStorage[kNumHeroPortraits];

namespace Era {
static HMODULE g_library;
static void* g_runtime;
static Close g_close;
static Handles g_handles;
static Emit g_emit;
static ScenarioResult g_rules = { -1, "", "", 0, 8, 8 };
static const char* g_originalSmall;
static const char* g_originalLarge;

static void __cdecl report(const char* message)
{
    OutputDebugStringA(message);
    OutputDebugStringA("\n");
    char log[MAX_PATH];
    if (profileDirectory())
        sprintf(log, "%s\\era.log", profileDirectory());
    else
        strcpy(log, "era.log");
    FILE* file = fopen(log, "at");
    if (file) {
        fprintf(file, "%s\n", message);
        fclose(file);
    }
}

static bool findProfile(char (&folder)[MAX_PATH], char (&config)[MAX_PATH])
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

// Both game RNG entry points use VC6 rand(), whose largest result is
// 32767. Assemble a full 16-bit roll from two equally likely bytes for
// script events and saved seeds. Keep the stock 15-bit rolls unchanged.
unsigned short roll16()
{
    int high = Random(0, 255);
    return static_cast<unsigned short>(high * 256 + Random(0, 255));
}

void prepareResources()
{
    char folder[MAX_PATH], config[MAX_PATH];
    if (findProfile(folder, config))
        ResourceManager::OpenExpansion();
}

static bool openRuntime()
{
    char folder[MAX_PATH], config[MAX_PATH], pack[MAX_PATH], dll[MAX_PATH];
    if (!findProfile(folder, config)) {
        if (profileConfig())
            report("Cannot locate executable directory for EraLuau.dll and era.pack");
        return false;
    }
    sprintf(pack, "%sera.pack", folder);
    sprintf(dll, "%sEraLuau.dll", folder);
    g_library = LoadLibraryA(dll);
    if (!g_library) {
        report("Could not load EraLuau.dll");
        return false;
    }

    Open open = reinterpret_cast<Open>(GetProcAddress(g_library, "EraOpenV1"));
    g_close = reinterpret_cast<Close>(GetProcAddress(g_library, "EraCloseV1"));
    g_handles = reinterpret_cast<Handles>(GetProcAddress(g_library, "EraHandlesV1"));
    g_emit = reinterpret_cast<Emit>(GetProcAddress(g_library, "EraEmitV1"));
    if (!open || !g_close || !g_handles || !g_emit) {
        report("EraLuau.dll is missing the V1 interface");
        return false;
    }
    Error error;
    g_runtime = open(schemaId, pack, config, report, &error);
    if (!g_runtime) {
        report(schemaMarker);
        report(error.text);
    } else {
        char enabled[2];
        if (GetEnvironmentVariableA("H3ERA_TRACE_EVENTS", enabled, sizeof(enabled)) == 1
            && enabled[0] == '1') {
            Trace trace = reinterpret_cast<Trace>(GetProcAddress(g_library, "EraTraceV1"));
            if (trace)
                trace(g_runtime, report);
            else
                report("EraLuau.dll has no event trace support");
        }
    }
    return g_runtime != NULL;
}

static void closeRuntime()
{
    if (g_runtime)
        g_close(g_runtime);
    g_runtime = NULL;
    if (g_library)
        FreeLibrary(g_library);
    g_library = NULL;
}

// Verify the selected scripts before displaying the main menu. A launcher
// profile that fails to load must never play or save with default rules.
bool preflightProfile()
{
    if (!profileConfig())
        return true;
    bool opened = openRuntime();
    closeRuntime();
    return opened;
}

bool handles(Event event)
{
    return g_runtime && g_handles(g_runtime, event) != 0;
}

bool dispatch(Event event, const void* input, unsigned inputSize, void* output, unsigned outputSize)
{
    if (!handles(event))
        return false;
    Error error;
    if (!g_emit(g_runtime, event, input, inputSize, output, outputSize, &error)) {
        report(error.text);
        return false;
    }
    return true;
}

void endScenario()
{
    startTrainer(false,false);
    clearWeek();
    resetSpecies();
    resetCharter();
    resetOptions();
    clearMapState();
    restoreHeroes();
    restoreNavigators();
    classicRules(true);
    endFestival();
    restoreRoster();
    restoreTraits();
    restoreSpells();
    restoreBalance();
    classTemplates(true);
    mature(-1);
    closeRuntime();
    configureRanks(false, false);
    configureMovement();

    if (g_originalSmall) {
        THeroTraits& traits = g_heroTraitsStorage[g_rules.portrait];
        traits.m_small_portrait_name = g_originalSmall;
        traits.m_large_portrait_name = g_originalLarge;
        g_originalSmall = NULL;
    }
    ScenarioResult defaults = { -1, "", "", 0, 8, 8 };
    g_rules = defaults;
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

void beginScenario(bool loading)
{
    endScenario();
    if (!gbInCampaign || loading)
        clearState();
    // A modded simulation must never silently join an unmodded peer.
    if (gpGame->IsMultiplayer() || !openRuntime())
        return;

    Scenario scenario = {{0}};
    scenario.loading = loading;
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
    emit(scenario, g_rules);
    classicRules(false,scenario.campaign,scenario.scenario);
    classTemplates(false);
    configureBalance();
    configureOptions();
    if (factionPolicy().neutral) g_rules.neutralTown = 1;
    configureTraits();
    configureRoster();
    configureLandmarks();
    configureSpells();
    configureRanks(g_rules.halfSeventh != 0, g_rules.basicRanks != 0);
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
}

bool generatedMap()
{
    if (gbInCampaign)
        return false;
    // The scenario selector uses this directory for new and saved random
    // maps. Keep the same distinction when restoring a saved campaign.
    return stricmp(gpGame->sSetup.m_path, "random_maps") == 0;
}

bool raiseOwnDead() { return g_rules.raiseOwnDead != 0; }

int armorBonus(int level)
{
    return g_rules.armorBonusPerLevels ? level / g_rules.armorBonusPerLevels : 0;
}

bool allowTownless() { return g_rules.allowTownless != 0; }
bool neutralTown() { return g_rules.neutralTown != 0; }
bool hasMithril() { return g_rules.mithril != 0; }
bool upgradedTent() { return g_rules.upgradedTent != 0; }
bool reMagic() { return g_rules.remagic != 0; }
bool bank() { return g_rules.bank != 0; }
bool transfers() { return g_rules.transfers != 0; }
bool smallLoans() { return !bank() && g_rules.smallLoans != 0; }
bool veil() { return g_rules.veil != 0; }
int visionUnit() { return veil() ? g_rules.visions : -1; }
int veilMorale() { return g_rules.veilMorale; }
int maxHeroes() { return g_rules.maxHeroes; }
int maxSkills() { return g_rules.maxSkills; }
bool tavernPreview() { return g_rules.tavernPreview != 0; }
bool artifactInfo() { return g_rules.artifactInfo != 0; }
bool wildStacks() { return g_rules.wildStacks!=0; }
bool advancedClasses() { return g_runtime && g_rules.advanced!=0; }
bool guardGrowth() { return g_rules.guardGrowth!=0; }
bool singleSlot() { return g_rules.singleSlot != 0; }
int unarmedSpeed() { return g_rules.unarmedSpeed; }
int searchDistance() { return g_rules.searchDistance ? g_rules.searchDistance : 32000; }
bool townEstates() { return g_rules.townEstates != 0; }
const char* workerButton() { return g_rules.workerButton; }
const char* workerEmpty() { return g_rules.workerEmpty; }
bool canLearnInBattle() { return !g_rules.disableEagleEye; }
bool criticalMagic() { return g_rules.criticalMagic != 0; }
int expertResistance() { return g_rules.expertResistance ? g_rules.expertResistance : 20; }
bool captureMachines() { return g_rules.captureMachines != 0; }
int fortune(int score)
{
    int low = g_rules.moraleMin ? g_rules.moraleMin : -3;
    int high = g_rules.moraleMax ? g_rules.moraleMax : 3;
    return score < low ? low : (score > high ? high : score);
}
bool discardMachine(hero* who, int slot)
{
    if (!g_rules.machineDiscard[0] || who->playerOwner < 0 ||
        who->playerOwner != gpGame->GetLocalPlayerGamePos())
        return false;
    TArtifact id = who->get_artifact(TArtifactSlot(slot)).type;
    if (id < eArtifactBallista || id > eArtifactFirstAidTent)
        return false;
    NormalDialog(g_rules.machineDiscard, NORMAL_DIALOG_YESNO, -1, -1,
                 RES_ARTIFACT, id, -1, 0, -1, 0, -1, 0);
    if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
        who->remove_artifact(TArtifactSlot(slot));
    return true;
}

int learningStone(int level)
{
    LearningStone event = { level };
    LearningStoneResult result = { 1000 };
    emit(event, result);
    return result.experience;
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
    }
    if (!emit(event, result))
        return;

    long balances[kNumPlayers][NUM_RESOURCES];
    for (i = 0; i < kNumPlayers; ++i) {
        const Bonus& b = result.bonuses[i];
        const int grants[] = { b.wood, b.mercury, b.ore, b.sulfur, b.crystal, b.gems, b.gold };
        for (j = 0; j < NUM_RESOURCES; ++j) {
            long balance = gpGame->player[i].resources[j];
            if (balance > LONG_MAX - grants[j] || (grants[j] && !event.players[i].occupied)) {
                report("Rejected starting grants for missing player or balance overflow");
                return;
            }
            balances[i][j] = balance + grants[j];
        }
    }
    if (g_rules.chooseVisibility) {
        for (i = 0; i < kNumPlayers; ++i) {
            if (!event.players[i].occupied)
                continue;
            char prompt[220];
            sprintf(prompt, "Reveal the map to %.20s (%.32s)?", gpGame->GetPlayerName(i), gColors[i]);
            NormalDialog(prompt, NORMAL_DIALOG_YESNO, -1, -1, RES_COLOR, i, -1, 0, -1, 0, -1, 0);
            result.reveal[i] = gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT;
        }
    }
    for (i = 0; i < kNumPlayers; ++i) {
        if (!event.players[i].occupied)
            continue;
        for (j = 0; j < NUM_RESOURCES; ++j)
            gpGame->player[i].resources[j] = balances[i][j];
        if (result.reveal[i]) {
            for (int z = 0; z < gpGame->GetNumMapLevels(); ++z)
                gpGame->SetVisibility(MAP_WIDTH / 2, MAP_HEIGHT / 2, z, i, MAP_WIDTH, false);
        }
    }
}

static bool allowedSlot(const char* name)
{
    if (!safeName(name))
        return false;
    static const char* devices[] = { "con", "aux", "prn", "nul" };
    for (int i = 0; i < 4; ++i)
        if (!stricmp(name, devices[i]))
            return false;
    return !(strlen(name) == 4 && name[3] >= '0' && name[3] <= '9' &&
             (!strnicmp(name, "com", 3) || !strnicmp(name, "lpt", 3)));
}

bool saveGame(SaveKey key)
{
    if (!handles(onSave) || !gpCurPlayer->IsLocalHuman() || gbGameOver)
        return false;
    Save event = { key, gpGame->day, giCurPlayer };
    SaveResult request = {{0}};
    if (!emit(event, request) || !request.slot[0])
        return false;
    if (!allowedSlot(request.slot)) {
        report("Rejected unsafe save slot");
        return false;
    }
    if (gpGame->SaveGame(request.slot, true, false, true, false) && request.notice[0] &&
        gpAdvManager && gpAdvManager->advWindow)
        gpAdvManager->DrawRolloverText(request.notice);
    return true;
}

} // namespace Era
