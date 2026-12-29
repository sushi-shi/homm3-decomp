// The same host runs natively and through the actual Win32 ABI with VC6.
#ifdef _WIN32
#include <windows.h>
#endif
#include "../bridge.h"
#include <stdio.h>
#include <string.h>

using namespace Era;
#ifndef _WIN32
extern "C" void* EraOpenV1(unsigned, const char*, const char*, Log, Error*);
extern "C" void EraCloseV1(void*);
extern "C" void EraTraceV1(void*, Log);
extern "C" int EraHandlesV1(void*, int);
extern "C" int EraEmitV1(void*, int, const void*, unsigned, void*, unsigned, Error*);
static Open start = EraOpenV1;
static Close finish = EraCloseV1;
static Trace trace = EraTraceV1;
static Handles listens = EraHandlesV1;
static Emit invoke = EraEmitV1;
#else
static Open start;
static Close finish;
static Trace trace;
static Handles listens;
static Emit invoke;
#endif

static int checks, failures;
static void* runtime;
static Error error;

static void check(bool result, const char* message)
{
    ++checks;
    if (!result) {
        ++failures;
        printf("FAIL %s %s\n", message, error.text);
    }
}

bool Era::dispatch(Event event, const void* input, unsigned inputSize,
                   void* output, unsigned outputSize)
{
    return invoke(runtime, event, input, inputSize, output, outputSize, &error) != 0;
}

static void scenarios()
{
    static const char* campaigns[] = {
        "HC1 - Warlords of the Wasteland.h3c", "HC2 - Conquest of the Underworld.h3c",
        "HC3 - Masters of the Elements.h3c", "HC4 - Clash of the Dragons.h3c",
        "HC5 - The World Tree.h3c", "HC6 - The Fiery Moon.h3c",
        "HC7 - Revolt of the Beastmasters.h3c", "HC8 - The Sword of Frost.h3c"
    };
    static const int heroes[] = {102, 6, 147, 148, 102, 102, 112, 151};
    const char* art = "WUECWWBF";
    int total = 0;
    for (int i = 0; i < 8; ++i) {
        int count = i == 4 || i == 5 ? 5 : 8;
        for (int map = 0; map <= count + 1; ++map) {
            Scenario event = {0};
            strcpy(event.campaign, campaigns[i]);
            event.scenario = map;
            event.loading = map & 1;
            ScenarioResult rules = { -1, "", "", 0, 8, 8 };
            check(emit(event, rules), "scenario");
            check(rules.maxHeroes == 5 && rules.maxSkills == 12 && rules.allowTownless,
                  "scenario rules");
            if (map >= 1 && map <= count) {
                char smallName[13], largeName[13];
                sprintf(smallName, "Tarnum%cS.pcx", art[i]);
                sprintf(largeName, "Tarnum%cL.pcx", art[i]);
                check(rules.portrait == heroes[i] &&
                      !strcmp(rules.portraitSmall, smallName) &&
                      !strcmp(rules.portraitLarge, largeName), campaigns[i]);
                ++total;
            } else {
                check(rules.portrait == -1, "scenario out of range");
            }
        }
    }
    check(total == 58, "all campaign scenarios");
    Scenario scenario = {0};
    ScenarioResult rules = { -1, "", "", 0, 8, 8 };
    check(emit(scenario, rules) && rules.portrait == -1, "standalone map");
}

static int called, changed, other;
static void __cdecl activity(const char* line)
{
    if (!strcmp(line, "called onNewGame wog_first_money"))
        ++called;
    else if (!strcmp(line, "changed onNewGame wog_first_money"))
        ++changed;
    else
        ++other;
}

static void coverage()
{
    NewGame event = {0};
    NewGameResult result = {0};
    trace(runtime, activity);
    check(emit(event, result) && emit(event, result) && called == 1 && !changed && !other,
          "an unchanged handler is reported once");
    event.players[0].occupied = 1;
    check(emit(event, result) && emit(event, result) && called == 1 && changed == 1 && !other &&
          result.bonuses[0].gold == 24000, "a later contribution is reported once");
    trace(runtime, NULL);
}

static void core()
{
    coverage();
    NewGame event = {0};
    NewGameResult result = {0};
    for (int i = 0; i < 8; ++i)
        event.players[i].color = i;
    event.players[0].occupied = event.players[0].human = 1;
    event.players[4].occupied = 1;
    check(emit(event, result), "starting awards");
    for (int j = 0; j < 8; ++j) {
        const Bonus& b = result.bonuses[j];
        int n = (j == 0 || j == 4);
        check(b.wood == n * 20 && b.ore == n * 20 && b.gold == n * 12000 &&
              b.crystal == n * 10 && b.mercury == n * 10 &&
              b.gems == n * 10 && b.sulfur == n * 10, "occupied seats only");
    }
    Save save = { 1, 3, 5 };
    SaveResult request = {0};
    check(emit(save, request) && !strcmp(request.slot, "3") &&
          !strcmp(request.notice, "Saved!"), "day slot");
    save.key = 2;
    check(emit(save, request) && !strcmp(request.slot, "Quick") &&
          !strcmp(request.notice, "Quicksaved!"), "quick slot");
    save.key = 0;
    check(emit(save, request) && !strcmp(request.slot, "3_End") &&
          !request.notice[0], "end turn slot");
    save.weekday = 8;
    check(!emit(save, request) && !strcmp(request.slot, "3_End"), "invalid weekday");
    LearningStone stone = { 9 };
    LearningStoneResult xp = { 1000 };
    check(emit(stone, xp) && xp.experience == 1800, "stone award before learning");
    check(!invoke(runtime, onLearningStone, &stone, 1, &xp, sizeof(xp), &error),
          "record sizes checked");
    check(!listens(runtime, eventCount), "unknown events");
}

int __cdecl main(int argc, char** argv)
{
    if (argc != 4) {
        puts("usage: spec file.pack profile.cfg core|disabled|invalid|reject|load");
        return 2;
    }
#ifdef _WIN32
    HMODULE library = LoadLibraryA("EraLuau.dll");
    if (!library)
        return 3;
    start = reinterpret_cast<Open>(GetProcAddress(library, "EraOpenV1"));
    finish = reinterpret_cast<Close>(GetProcAddress(library, "EraCloseV1"));
    listens = reinterpret_cast<Handles>(GetProcAddress(library, "EraHandlesV1"));
    invoke = reinterpret_cast<Emit>(GetProcAddress(library, "EraEmitV1"));
    trace = reinterpret_cast<Trace>(GetProcAddress(library, "EraTraceV1"));
    if (!start || !finish || !listens || !invoke || !trace)
        return 4;
#endif
    check(!start(schemaId ^ 1, argv[1], argv[2], NULL, &error), "mismatched SDK");
    runtime = start(schemaId, argv[1], argv[2], NULL, &error);
    if (!strcmp(argv[3], "reject")) {
        check(!runtime && error.text[0], "bad package or profile");
    } else {
        check(runtime != NULL, "start");
        if (!runtime)
            return 1;
        if (!strcmp(argv[3], "core")) {
            core();
            scenarios();
        } else if (!strcmp(argv[3], "disabled")) {
            for (int i = 0; i < eventCount; ++i)
                check(!listens(runtime, i), "disabled");
        } else if (!strcmp(argv[3], "invalid")) {
            trace(runtime, activity);
            NewGame event = {0};
            event.players[0].occupied = 1;
            NewGameResult result = {0};
            result.bonuses[0].wood = 7;
            NewGameResult before = result;
            check(!emit(event, result) && error.text[0] &&
                  !memcmp(&before, &result, sizeof(result)), "transaction rollback");
            check(!called && !changed && !other, "a failed event contributes no coverage");
        } else if (strcmp(argv[3], "load")) {
            return 2;
        }
    }
    finish(runtime);
#ifdef _WIN32
    FreeLibrary(library);
#endif
    printf("%d/%d checks passed (%s)\n", checks - failures, checks, argv[3]);
    return failures ? 1 : 0;
}
