// The same host runs natively and through the actual Win32 ABI with VC6.
#ifdef _WIN32
#include <windows.h>
#endif
#include "../bridge.h"
#include "chronicle_data.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <vector>

using namespace Era;
#ifndef _WIN32
extern "C" void* EraOpenV1(unsigned, const char*, const char*, Log, Error*);
extern "C" void* EraOpenSavedV1(unsigned, const char*, const char*, unsigned, Log, Error*);
extern "C" void EraCloseV1(void*);
extern "C" void EraTraceV1(void*, Log);
extern "C" int EraHandlesV1(void*, int);
extern "C" int EraSettingV1(void*, const char*);
extern "C" void EraChangeSettingV1(void*, const char*, int);
static ReadSetting setting = EraSettingV1;
static ChangeSetting changeSetting = EraChangeSettingV1;
extern "C" void EraTranslateV1(void*, Translation);
extern "C" int EraEmitV1(void*, int, const void*, unsigned, void*, unsigned, Error*);
extern "C" int EraEmitOneV1(void*, int, unsigned, const void*, unsigned, void*, unsigned, Error*);
extern "C" const char* EraListenerV2(void*, int, unsigned, int*);
extern "C" void EraDrawV1(void*, Draw);
extern "C" void EraDrawApartV1(void*, Draw);
extern "C" void EraFailuresV1(void*, Log);
static EmitOne invokeOne = EraEmitOneV1;
static ListenerAt listenerAt = EraListenerV2;
static Draws setDraw = EraDrawV1;
static Draws setDrawApart = EraDrawApartV1;
static Failures onFailure = EraFailuresV1;
static Open start = EraOpenV1;
static OpenSaved startSaved = EraOpenSavedV1;
static Close finish = EraCloseV1;
static Trace trace = EraTraceV1;
static Handles listens = EraHandlesV1;
static Emit invoke = EraEmitV1;
static Translations translations = EraTranslateV1;
#else
static Open start;
static OpenSaved startSaved;
static Close finish;
static Trace trace;
static Handles listens;
static ReadSetting setting;
static ChangeSetting changeSetting;
static Emit invoke;
static EmitOne invokeOne;
static ListenerAt listenerAt;
static Draws setDraw, setDrawApart;
static Failures onFailure;
static Translations translations;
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
    int total = 0;
    for (int i = 0; i < 8; ++i) {
        const ChronicleChecks::Chapter& chapter = ChronicleChecks::chapters[i];
        const int count = chapter.count;
        for (int map = 0; map <= count + 1; ++map) {
            Scenario event = {0};
            strcpy(event.campaign, chapter.file);
            event.scenario = map;
            event.loading = map & 1;
            ScenarioResult rules = { -1, "", "", 0, 8, 8 };
            check(emit(event, rules), "scenario");
            check(rules.maxHeroes == 5 && rules.maxSkills == 12 && rules.allowTownless,
                  "scenario rules");
            if (map >= 1 && map <= count) {
                char smallName[13], largeName[13];
                sprintf(smallName, "Tarnum%cS.pcx", chapter.portrait);
                sprintf(largeName, "Tarnum%cL.pcx", chapter.portrait);
                check(rules.portrait == chapter.hero &&
                      !strcmp(rules.portraitSmall, smallName) &&
                      !strcmp(rules.portraitLarge, largeName), chapter.file);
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
static const char* listener;
static void __cdecl activity(const char* line)
{
    if (!strncmp(line, "called ", 7) && !strcmp(line + 7, listener))
        ++called;
    else if (!strncmp(line, "changed ", 8) && !strcmp(line + 8, listener))
        ++changed;
    else
        ++other;
}

static void coverage()
{
    // A repeat of the same save key is a no-op. First Money now always
    // contributes, including to unoccupied player records.
    Save event = { 1, 3, 5 };
    SaveResult result = { "3", "\x13Saved!\x1f" };
    listener = "onSave quick_savings";
    trace(runtime, activity);
    check(emit(event, result) && emit(event, result) && called == 1 && !changed && !other,
          "an unchanged handler is reported once");
    event.key = 2;
    check(emit(event, result) && emit(event, result) && called == 1 && changed == 1 && !other &&
          !strcmp(result.slot, "Quick"), "a later contribution is reported once");
    trace(runtime, NULL);
}

static int nDraws, nApart, nReports;
static char reports[4][512];

static int __cdecl controlledDraw(int low, int high)
{
    check(low == 3 && high == 5, "listener draw bounds");
    return ++nDraws % 2 ? 3 : 5;
}

static int __cdecl controlledApart(int low, int high)
{
    check(low == 3 && high == 5, "independent draw bounds");
    ++nApart;
    return high;
}

static void __cdecl rememberFailure(const char* line)
{
    if (nReports < 4) {
        strncpy(reports[nReports], line, sizeof(reports[0])-1);
        reports[nReports][sizeof(reports[0])-1] = 0;
    }
    ++nReports;
}

static void ties(const char* digits)
{
    Save event = { 0, 1, 0 };
    SaveResult names = {{0}};
    check(emit(event, names) && !error.text[0] && !strcmp(names.slot, digits),
          "release number then profile order resolves equal priorities");
    NewGame startEvent = {0};
    NewGameResult result = {0};
    check(emit(startEvent, result) && !error.text[0] && result.bonuses[0].gold == 132,
          "priority then release number resolves the same profile differently for another event");
    check(setting(runtime, "rank_b") == 0 && !listenerAt(runtime, onNewGame, 3, NULL),
          "zero stays enabled and the excluded subscriber is absent");
    changeSetting(runtime, "rank_b", 6);
    result.bonuses[0].gold = 0;
    check(emit(startEvent, result) && !error.text[0] && result.bonuses[0].gold == 138,
          "live setting changes leave the initial profile and order intact");
}

static void ordered()
{
    const char* names[] = {"first", "middle", "invalid", "last"};
    const int priorities[] = {INT_MAX, 0, -1, INT_MIN};
    int priority = 0;
    for (unsigned i = 0; i < 4; ++i) {
        const char* name = listenerAt(runtime, onNewGame, i, &priority);
        check(name && !strcmp(name, names[i]) && priority == priorities[i],
              "signed listener priority and module name");
    }
    check(!listenerAt(runtime, onNewGame, 4, &priority) && !listenerAt(runtime, -1, 0, &priority) &&
          !listenerAt(NULL, onNewGame, 0, &priority), "listener enumeration ends at the active list");
    NewGame event = {0};
    NewGameResult result = {0};
    result.bonuses[0].gold = 2;
    check(!invokeOne(runtime, onNewGame, 4, &event, sizeof(event), &result, sizeof(result), &error) &&
          !invokeOne(runtime, onNewGame, 0, &event, 1, &result, sizeof(result), &error) &&
          !invokeOne(runtime, onNewGame, 0, &event, sizeof(event), &result, 1, &error) &&
          result.bonuses[0].gold == 2, "bad listener or layout preserves the result");
    listener = "onNewGame middle";
    trace(runtime, activity);
    setDraw(runtime, controlledDraw);
    onFailure(runtime, rememberFailure);
    check(invokeOne(runtime, onNewGame, 0, &event, sizeof(event), &result, sizeof(result), &error) &&
          result.bonuses[0].gold == 7 && other == 1 && !nDraws, "the first listener runs alone and is traced");
    result.bonuses[0].gold = 2;
    check(emit(event, result) && result.bonuses[0].gold == 75 && nDraws == 2 &&
          nReports == 2 && !strcmp(error.text, reports[0]) &&
          !strncmp(reports[0], "middle onNewGame: ", 18) && !strncmp(reports[1], "invalid onNewGame: ", 19),
          "keep the first edit and both draws, report both failures and run the last listener");
    check(!called && !changed && other == 2, "failed or invalid edits add no coverage");
    result.bonuses[0].gold = 2;
    check(emit(event, result) && result.bonuses[0].gold == 85 && nDraws == 4 &&
          nReports == 3 && !strcmp(error.text, reports[2]) && changed == 1 && other == 2,
          "the failed listener retries with its private state and publishes only a successful edit");

    Save save = {1, 2, 0};
    SaveResult untouched = {"Keep", "Before"};
    SaveResult before = untouched;
    check(!emit(save, untouched) && !memcmp(&before, &untouched, sizeof(before)) &&
          nReports == 5 && !strcmp(error.text, reports[3]), "all listeners failed and every byte survived");
    check(!invokeOne(runtime, onSave, 0, &save, sizeof(save), &untouched, sizeof(untouched), &error) &&
          !memcmp(&before, &untouched, sizeof(before)) && nReports == 6,
          "a single failed proposal is not applied");
}

// The Python fixture supplies a real event, a legal initial result and a
// one-field change. Use the same byte layout through both supported ABIs.
static void proposals(bool query)
{
    FILE* file = fopen("records.bin", "rb");
    char header[64];
    unsigned inputSize, resultSize;
    int event;
    if (!file || !fgets(header, sizeof(header), file) ||
        sscanf(header, "%d %u %u", &event, &inputSize, &resultSize) != 3 ||
        !inputSize || !resultSize || inputSize > 1024*1024 || resultSize > 1024*1024) {
        if (file)
            fclose(file);
        check(false, "valid proposal fixture header");
        return;
    }
    typedef std::vector<unsigned char> Buffer;
    Buffer input(inputSize), initial(resultSize), expected(resultSize);
    bool complete = fread(&input[0], 1, inputSize, file) == inputSize &&
                    fread(&initial[0], 1, resultSize, file) == resultSize &&
                    fread(&expected[0], 1, resultSize, file) == resultSize;
    fclose(file);
    if (!complete || initial == expected) {
        check(false, "proposal has distinct complete input and output");
        return;
    }
    Buffer data = input, result = initial;
    setDraw(runtime, controlledDraw);
    setDrawApart(runtime, controlledApart);
    if (query) {
        onFailure(runtime, rememberFailure);
        check(invoke(runtime, event, &data[0], inputSize, &result[0], resultSize, &error) &&
              nReports == 2 && strstr(reports[0], "cannot draw") && strstr(reports[1], "cannot draw") &&
              !nDraws && !nApart && result == expected,
              "both random streams are blocked and a later query still succeeds");
        result = initial;
        check(!invokeOne(runtime, event, 0, &data[0], inputSize, &result[0], resultSize, &error) &&
              strstr(error.text, "cannot draw") && !nDraws && !nApart && result == initial,
              "an individual query cannot draw through an imported library");
        check(invokeOne(runtime, event, 2, &data[0], inputSize, &result[0], resultSize, &error) &&
              !error.text[0] && result == expected, "an individual query returns its checked answer");
        NewGame ordinary = {0};
        NewGameResult response = {0};
        check(emit(ordinary, response) && !error.text[0] && nDraws == 1 && nApart == 1,
              "ordinary draws and a previously failed library import recover after a query");
    } else {
        check(!invoke(runtime, event, &data[0], inputSize, &result[0], resultSize, &error) &&
              strstr(error.text, "individual delivery") && !nDraws && result == initial,
              "group delivery cannot combine independent action proposals");
        onFailure(runtime, rememberFailure);
        check(!invokeOne(runtime, event, 0, &data[0], inputSize, &result[0], resultSize, &error) &&
              nReports == 1 && strstr(error.text, "refused") && nDraws == 1 && result == initial,
              "a failed action cannot publish its partial request");
        check(invokeOne(runtime, event, 1, &data[0], inputSize, &result[0], resultSize, &error) &&
              !error.text[0] && nDraws == 2 && result == expected, "the next action receives the next controlled draw");
    }
    check(data == input, "query and action input remain unchanged");
}

static unsigned loaded;

static void __cdecl rememberModule(const char* name)
{
    check(!strcmp(name, "ordinary"), "only selectable modules appear in profile logs");
    ++loaded;
}

static void emptyProfile()
{
    for (int i = 0; i < eventCount; ++i) {
        unsigned index = 0;
        const char* name;
        while ((name = listenerAt(runtime, i, index, NULL)) != NULL) {
            unsigned j = 0;
            while (j < sizeof(builtinNames)/sizeof(builtinNames[0]) && strcmp(name, builtinNames[j]))
                ++j;
            check(j < sizeof(builtinNames)/sizeof(builtinNames[0]), "only implicit listeners survive an empty profile");
            ++index;
        }
        check((listens(runtime, i) != 0) == (index != 0), "event presence matches the implicit listeners");
    }
}

static void builtins(bool selected)
{
    if (!selected)
        emptyProfile();
    check(loaded == unsigned(selected), "implicit rules do not change the loaded profile");
    check(setting(runtime, "ordinary") == (selected ? 0 : -1), "selectable zero survives activation");
    changeSetting(runtime, "engine_visits", 17);
    check(setting(runtime, "engine_visits") == -1, "an implicit rule has no editable setting");
    int priority = 1;
    const char* name = listenerAt(runtime, onNewGame, selected ? 1 : 0, &priority);
    check(name && !strcmp(name, "engine_visits") && priority == 0,
          "an implicit listener follows ordinary zero-priority ties");
    listener = "onNewGame engine_visits";
    trace(runtime, activity);
    NewGame event = {0};
    NewGameResult result = {0};
    check(emit(event, result) && !error.text[0] && result.bonuses[0].gold == (selected ? 512 : 12),
          "implicit subscribers use their declared order and can import libraries in an empty profile");
    check(changed == 1 && other == (selected ? 2 : 1), "implicit subscribers contribute to ordinary coverage");
}

static void learningStone(AdventureQuery& query, AdventureQueryResult& reward)
{
    query.purpose = 3; // experience
    query.offer.visit.object = 100;
    query.offer.visit.level = 9;
    reward.value = 1000;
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
        check(b.wood == 20 && b.ore == 20 && b.gold == 12000 &&
              b.crystal == 10 && b.mercury == 10 && b.gems == 10 && b.sulfur == 10,
              "First Money reaches every player record");
    }
    Save save = { 1, 3, 5 };
    SaveResult request = {0};
    check(emit(save, request) && !strcmp(request.slot, "3") &&
          !strcmp(request.notice, "\x13Saved!\x1f"), "day slot and white save notice");
    save.key = 2;
    check(emit(save, request) && !strcmp(request.slot, "Quick") &&
          !strcmp(request.notice, "\x13Quicksaved!\x1f"), "quick slot and white save notice");
    save.key = 0;
    check(emit(save, request) && !strcmp(request.slot, "3_End") &&
          !request.notice[0], "end turn slot");
    save.weekday = 8;
    check(!emit(save, request) && !strcmp(request.slot, "3_End"), "invalid weekday");
    AdventureQuery stone = {0};
    AdventureQueryResult xp = {0};
    learningStone(stone, xp);
    check(emit(stone, xp) && xp.value == 1800, "stone award before learning");
    check(!invoke(runtime, onAdventureQuery, &stone, 1, &xp, sizeof(xp), &error),
          "record sizes checked");
    check(!listens(runtime, eventCount), "unknown events");
}

// ERA 2.306. The longest released hoarder message and town upgrade question
// are Russian. Their bounds include the substituted names and numbers.
static char s_hoarder[484], s_upgrade[592];

static const char* __cdecl russian(const char* key)
{
    if (!strcmp(key, "es.795.events.9.end"))
        return s_hoarder;
    if (!strcmp(key, "gem_plugin.town_upgrade.confirmation"))
        return s_upgrade;
    return "unexpected lookup";
}

// The checked example is also loaded through a real launcher profile.
static void study(int amount, int expected, bool together = false)
{
    check(setting(runtime, "field_study") == amount, "Field study setting from the profile");
    // Other profiles include engine listeners for shrine hints and AI.
    // Only the two selectable rules should change this experience award.
    int field = -1, advanced = -1;
    for (int i = 0; ; ++i) {
        int priority = 0;
        const char* name = listenerAt(runtime, onAdventureQuery, i, &priority);
        if (!name)
            break;
        if (!strcmp(name, "field_study")) {
            check(priority == 20, "Field study runs at priority 20");
            field = i;
        } else if (!strcmp(name, "es_advanced_stones")) {
            advanced = i;
        }
    }
    check((field >= 0) == (amount >= 0), "Field study registers exactly when enabled, even at zero");
    check(together ? advanced > field : advanced < 0,
          "Advanced Learning Stones follows Field study when enabled");

    AdventureQuery stone = {0};
    AdventureQueryResult xp = {0};
    learningStone(stone, xp);
    check(emit(stone, xp) && xp.value == expected, "Field study award before Learning");
    if (amount > 0 && !together) {
        xp.value = 1000;
        stone.purpose = 1;
        check(emit(stone, xp) && xp.value == 1000, "A hint request leaves the reward alone");
        stone.purpose = 3;
        stone.offer.visit.object = 98;
        check(emit(stone, xp) && xp.value == 1000, "A different object receives no Learning Stone bonus");
        stone.offer.visit.object = 100;
        stone.offer.used = true;
        check(emit(stone, xp) && xp.value == 1000, "A repeated visit gives no further bonus");
        stone.offer.used = false;
        stone.offer.visit.level = 1;
        check(emit(stone, xp) && xp.value == 1000, "Level one receives no extra award");
        stone.offer.visit.level = INT_MAX;
        xp.value = 9999999;
        check(emit(stone, xp) && xp.value == 10000000, "Field study bounds the final experience");
    }
}

static void translated()
{
    memset(s_hoarder, 0xee, sizeof(s_hoarder) - 1);
    memset(s_upgrade, 0xf2, sizeof(s_upgrade) - 1);
    translations(runtime, russian);
    AdventureUse search = {0};
    AdventureUseResult story = {0};
    search.offer.visit.origin = VisitOriginSearch;
    check(invokeOne(runtime, onAdventureUse, 0, &search, sizeof(search), &story, sizeof(story), &error) &&
          !strcmp(story.cards.done, s_hoarder), "the full hoarder story");
    ScreenCommand event = {0};
    ScreenCommandResult question = {0};
    check(invokeOne(runtime, onScreenCommand, 0, &event, sizeof(event), &question, sizeof(question), &error) &&
          !strcmp(question.prompt.text, s_upgrade), "the full town upgrade question");
    // A successful lookup cannot waive the record bounds for another value.
    event.down = 1;
    check(!invokeOne(runtime, onScreenCommand, 0, &event, sizeof(event), &question, sizeof(question), &error) &&
          strstr(error.text, "text needs") && !strcmp(question.prompt.text, s_upgrade),
          "reject an oversized result without losing the previous text");
    translations(runtime, NULL);
    event.down = 0;
    check(invokeOne(runtime, onScreenCommand, 0, &event, sizeof(event), &question, sizeof(question), &error) &&
          !strcmp(question.prompt.text, "English"), "fall back after changing languages");
}

int __cdecl main(int argc, char** argv)
{
    if (argc != 4 && !(argc == 5 && !strcmp(argv[3], "reject"))) {
        puts("usage: spec file.pack profile.cfg core|ordered|ties|query|action|translated|"
             "study-default|study-25|study-zero|study-off|study-pair|study-rebuilt|"
             "disabled|builtin|builtin-selected|invalid|unfinished|load|reject [expected-error]");
        return 2;
    }
#ifdef _WIN32
    HMODULE library = LoadLibraryA("EraLuau.dll");
    if (!library)
        return 3;
    start = reinterpret_cast<Open>(GetProcAddress(library, "EraOpenV1"));
    startSaved = reinterpret_cast<OpenSaved>(GetProcAddress(library, "EraOpenSavedV1"));
    finish = reinterpret_cast<Close>(GetProcAddress(library, "EraCloseV1"));
    listens = reinterpret_cast<Handles>(GetProcAddress(library, "EraHandlesV1"));
    setting = reinterpret_cast<ReadSetting>(GetProcAddress(library, "EraSettingV1"));
    changeSetting = reinterpret_cast<ChangeSetting>(GetProcAddress(library, "EraChangeSettingV1"));
    invoke = reinterpret_cast<Emit>(GetProcAddress(library, "EraEmitV1"));
    invokeOne = reinterpret_cast<EmitOne>(GetProcAddress(library, "EraEmitOneV1"));
    listenerAt = reinterpret_cast<ListenerAt>(GetProcAddress(library, "EraListenerV2"));
    setDraw = reinterpret_cast<Draws>(GetProcAddress(library, "EraDrawV1"));
    setDrawApart = reinterpret_cast<Draws>(GetProcAddress(library, "EraDrawApartV1"));
    onFailure = reinterpret_cast<Failures>(GetProcAddress(library, "EraFailuresV1"));
    trace = reinterpret_cast<Trace>(GetProcAddress(library, "EraTraceV1"));
    translations = reinterpret_cast<Translations>(GetProcAddress(library, "EraTranslateV1"));
    if (!start || !startSaved || !finish || !listens || !invoke || !trace || !translations ||
        !invokeOne || !listenerAt || !setDraw || !setDrawApart || !onFailure || !setting || !changeSetting)
        return 4;
#endif
    check(!start(schemaId ^ 1, argv[1], argv[2], NULL, &error), "mismatched SDK");
    bool implicit = !strcmp(argv[3], "builtin") || !strcmp(argv[3], "builtin-selected");
    runtime = start(schemaId, argv[1], argv[2], implicit ? rememberModule : NULL, &error);
    if (!strcmp(argv[3], "reject")) {
        check(!runtime && error.text[0], "bad package or profile");
        if (argc == 5)
            check(strstr(error.text, argv[4]) != NULL, argv[4]);
    } else {
        check(runtime != NULL, "start");
        if (!runtime)
            return 1;
        if (!strcmp(argv[3], "core")) {
            core();
            scenarios();
        } else if (!strcmp(argv[3], "ordered")) {
            ordered();
        } else if (!strcmp(argv[3], "ties")) {
            ties("213");
            finish(runtime);
            const char reversed[] = "rank_off\nrank_c\nrank_a\nrank_b 0";
            runtime = startSaved(schemaId, argv[1], reversed, sizeof(reversed) - 1, NULL, &error);
            check(runtime != NULL, "restore a reversed profile from a save");
            if (runtime)
                ties("123");
        } else if (!strcmp(argv[3], "query") || !strcmp(argv[3], "action")) {
            proposals(!strcmp(argv[3], "query"));
        } else if (!strcmp(argv[3], "translated")) {
            translated();
        } else if (!strcmp(argv[3], "study-default")) {
            study(50, 1400);
            changeSetting(runtime, "field_study", 1000);
            changeSetting(runtime, "field_study", 1001);
            changeSetting(runtime, "field_study", -1);
            check(setting(runtime, "field_study") == 1000, "Invalid edits keep the last valid value");
            const char outside[] = "field_study 1001";
            void* invalid = startSaved(schemaId, argv[1], outside, sizeof(outside) - 1, NULL, &error);
            check(!invalid && strstr(error.text, "from 0 through 1000"), "The saved profile observes the same range");
            if (invalid)
                finish(invalid);
        } else if (!strcmp(argv[3], "study-25")) {
            study(25, 1200);
        } else if (!strcmp(argv[3], "study-zero")) {
            study(0, 1000);
        } else if (!strcmp(argv[3], "study-off")) {
            study(-1, 1000);
        } else if (!strcmp(argv[3], "study-pair")) {
            study(25, 2000, true);
        } else if (!strcmp(argv[3], "study-rebuilt")) {
            study(25, 1400);
        } else if (!strcmp(argv[3], "disabled")) {
            emptyProfile();
        } else if (implicit) {
            builtins(!strcmp(argv[3], "builtin-selected"));
        } else if (!strcmp(argv[3], "invalid")) {
            listener = "onNewGame wog_first_money";
            trace(runtime, activity);
            NewGame event = {0};
            event.players[0].occupied = 1;
            NewGameResult result = {0};
            result.bonuses[0].wood = 7;
            check(emit(event, result) && !strncmp(error.text, "bad onNewGame: ", 15) &&
                  result.bonuses[0].wood == 27 && result.bonuses[0].gold == 12000,
                  "a handler that fails takes nothing from the others");
            check(!called && changed == 1 && !other, "a handler that fails contributes no coverage");
        } else if (!strcmp(argv[3], "unfinished")) {
            NewGame event = {0};
            event.players[0].occupied = 1;
            NewGameResult result = {0};
            check(emit(event, result) && !strncmp(error.text, "bad onNewGame: ", 15) &&
                  result.bonuses[0].gold == 12000, "a failed handler discards its unfinished edits");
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
