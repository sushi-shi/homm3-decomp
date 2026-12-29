/* Runs inside the original game (h3era.exe 2.306) as an ERA plugin.
 *
 * It takes the menu's place: the requested scenario starts at once, and
 * instead of the player's turn a list of commands runs. What the game does
 * in between is written to records that oracle.py reads:
 *
 *     draw   a random number: range, result, script line or code address
 *     line   a script line that ran, once per command
 *     wrote  bytes of a hero, player or town that a script line changed
 *     say    the script line that shows a dialog, its kind, text, pictures
 *            and the answer given
 *
 * Addresses are those of h3era.exe. Their names in H3era.dbgmap and in this
 * repository are given beside them.
 */
#define _WIN32_WINNT 0x0501
#include <windows.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef RECORD_PLAY
#define RECRUITS
#define MAPPLACE
#endif

#ifdef RECRUITS                 /* the plugin of files with "inrecruit" */
#define PICTURES
#endif

#define FAST __attribute__((fastcall))
#define THISC __attribute__((thiscall))
#define FN(type, address) ((type)(address))
#define I32(address) (*(int*)(address))
#define PTR(address) (*(char**)(address))

/* Globals of the game. */
#define THE_GAME PTR(0x699538)
#define ADV_MANAGER PTR(0x6992B8)
#define TOWN_MANAGER PTR(0x69954C)
#define WINDOW_MANAGER PTR(0x6992D0)
#define COMBAT_MANAGER PTR(0x699420)
#define GAME_COMMAND I32(0x697728)
#define CURRENT_PLAYER I32(0x69CCF4)
#define THIS_PLAYER I32(0x6995A4)
#define ERM_COMMAND PTR(0x840E0C)
#define WOG_OPTIONS ((int(*)[1000])0x2771920)
#define PREFERENCES ((int*)0x6987A8)                         /* configStruct gConfig */

#define HERE "Z:\\work\\out\\"

typedef void* Plugin;
typedef struct { const char* name; void* data; int size; } Event;
typedef void (WINAPI *Handler)(Event*);
enum { CDECL_ = 0, STDCALL_, THISCALL_, FASTCALL_ };

static Plugin(WINAPI *CreatePlugin)(const char*);
static void(WINAPI *RegisterHandler)(Handler, const char*);
static void*(WINAPI *Splice)(Plugin, void*, void*, int, int, int*, void**);
static void(WINAPI *ExecErmCmd)(const char*);
static void(WINAPI *FireErmEvent)(int);
static int*(WINAPI *GetArgXVars)(void);
static int(WINAPI *AllocErmFunc)(const char*, int*);
static int(WINAPI *GetAssocVarIntValue)(const char*);
static int (WINAPI *RandomRangeWithFreeParam)(int, int, int);
static void(WINAPI *SetAssocVarIntValue)(const char*, int);
static int(WINAPI *GetButtonID)(const char*);
static void(WINAPI *ClearAllIniCache)(void);
#ifdef PICTURES
static int(WINAPI *WriteStrToIni)(const char*, const char*, const char*, const char*);
static int(WINAPI *SaveIni)(const char*);
#endif
static char* era;     /* address of offset 0 in Era.dbgmap */
static Plugin self;
static FILE* records;
static DWORD started;
/* Milliseconds of processor time left for the current command. Counting the
 * time on the clock would stop good runs on a busy machine. */
static volatile LONG patience = 40000;
static LONG allowance = 30000;          /* the patience with one command or action of a battle */
static LONG used(void);

/* More than twice what the longest case writes. Only a script that never ends
 * gets there. */
enum { CASE_LIMIT = 24 << 20 };
static unsigned recorded;               /* since the case began */
static void fail(const char* format, ...);

static void record(const char* format, ...)
{
    va_list list;
    va_start(list, format);
    recorded += vfprintf(records, format, list) + 1;
    va_end(list);
    fputc('\n', records);
    fflush(records);
    if (recorded > CASE_LIMIT) {
        recorded = 0;
        fail("more than %d MB of records, something does not end", CASE_LIMIT >> 20);
    }
}

static void quit(int code)
{
    record("end\t%d\t%lu", code, GetTickCount() - started);
    fclose(records);
    TerminateProcess(GetCurrentProcess(), code);
}

static void fail(const char* format, ...)
{
    char text[2048];
    va_list list;
    va_start(list, format);
    vsnprintf(text, sizeof(text), format, list);
    va_end(list);
    record("fail\t%s", text);
    quit(3);
}

/* Records are lines of tab-separated fields. */
static const char* field(const char* text)
{
    static char buffers[32][16384];
    static int next;
    char* start = buffers[next++ & 31];
    char* out = start;
    if (!text) return "";
    for (; *text && out < start + sizeof(buffers[0]) - 5; ++text) {
        unsigned char c = *text;
        if (c == '\t') { *out++ = '\\'; *out++ = 't'; }
        else if (c == '\n') { *out++ = '\\'; *out++ = 'n'; }
        else if (c == '\\') { *out++ = '\\'; *out++ = '\\'; }
        else if (c < 32) out += sprintf(out, "\\x%02x", c);
        else *out++ = c;
    }
    *out = 0;
    return start;
}

/* ----- where the scripts are ------------------------------------------- */

/* Erm.AddrToScriptNameAndLine uses Borland's register convention: the first
 * three arguments in EAX, EDX and ECX, the last one on the stack. */
static int scriptLine(const char* at, char** name, int* line)
{
    int column = 0, found;
    int* columnAt = &column;
    void* function = era + 0x8EDE0;
    *name = NULL;
    *line = 0;
    __asm__ volatile("pushl %[column]\n\tcall *%[function]"
                     : "=a"(found), "+d"(name), "+c"(line)
                     : "0"(at), [column] "S"(columnAt), [function] "D"(function)
                     : "memory", "cc");
    return found & 255;
}

/* That function counts the lines from the start of the script, which takes
 * milliseconds in a long one. So the lines found so far are kept, sorted by
 * address, and only those since the last one before are counted. A script ends
 * with a zero. */
static struct { const char *at, *name; int line; } known[100000];
static int knownCount;

static void WINAPI forgetLines(void* event) { (void)event; knownCount = 0; }

static const char* sameName(const char* name)
{
    static char* names[2000];
    int i;
    for (i = 0; names[i]; ++i)
        if (!strcmp(names[i], name)) return names[i];
    if (i == sizeof(names) / sizeof(*names) - 1) fail("too many scripts");
    return names[i] = _strdup(name);
}

static int findLine(const char* at, const char** name, int* line)
{
    static unsigned counted;
    int low = 0, high = knownCount, found = 0;
    char* named;
    if (!at) return 0;
    while (low < high) {                    /* the first one after "at" */
        int middle = (low + high) / 2;
        if (known[middle].at <= at) low = middle + 1;
        else high = middle;
    }
    if (low) {
        const char* text = known[low - 1].at;
        *name = known[low - 1].name;
        *line = known[low - 1].line;
        if (text == at) return 1;
        for (; text < at && *text; ++text) *line += *text == '\n';
        found = text == at;
    }
    if (!found || ++counted % 64 == 0) {
        int exact;
        if (!scriptLine(at, &named, &exact) || !named) return 0;
        if (found && (exact != *line || strcmp(named, *name)))
            fail("counted %s:%d where the game has %s:%d", *name, *line, named, exact);
        *name = sameName(named);
        *line = exact;
    }
    if (knownCount == sizeof(known) / sizeof(*known)) fail("too many lines of scripts");
    memmove(known + low + 1, known + low, (knownCount++ - low) * sizeof(*known));
    known[low].at = at;
    known[low].name = *name;
    known[low].line = *line;
    return 1;
}

static const char* place(const char* at)
{
    static char text[300];
    const char* name;
    int line;
    if (findLine(at, &name, &line))
        snprintf(text, sizeof(text), "%s:%d", name, line);
    else
        strcpy(text, "?");
    return text;
}

/* The commands being executed, innermost last. */
static struct { const char* at; } running[256];
static int depth;
/* That of the commands that began the battle: they draw nothing until it ends. */
static int battleDepth;

enum { SEEN = 1 << 16 };
static const char* seen[SEEN];

static void clearSeen(void) { memset(seen, 0, sizeof(seen)); }

/* What scripts write: the players, heroes and towns are compared with a copy
 * around each command that may change them. */
static struct { const char* kind; char* at; int stride, size; char* copy; } written[] = {
    {"player", NULL, 0x168, 8 * 0x168, NULL},
    {"hero", NULL, 0x492, 156 * 0x492, NULL},
    {"town", NULL, 0x168, 0, NULL},
};
static int gameRan = 1;         /* since the copy was made */

/* Records what differs from the copy as written by "by", if given. */
static void compareWritten(const char* by)
{
    char* game = THE_GAME;
    char* now[3] = {game + 0x20AD0, game + 0x21620, PTR(game + 0x21614)};
    unsigned k;
    if (!game) return;
    for (k = 0; k < 3; ++k) {
        int size = k == 2 ? I32(game + 0x21618) - I32(game + 0x21614) : written[k].size, i, end;
        if (written[k].at != now[k] || written[k].size != size || !written[k].copy) {
            written[k].at = now[k];
            written[k].size = size;
            free(written[k].copy);
            written[k].copy = malloc(size + 1);
            memcpy(written[k].copy, now[k], size);
        }
        if (!memcmp(written[k].copy, now[k], size)) continue;
        for (i = 0; by && i < size; i = end + 1) {
            for (end = i; end < size && end / written[k].stride == i / written[k].stride
                          && written[k].copy[end] != now[k][end]; ++end) ;
            if (end > i)
                record("wrote\t%s\t%d\t%d\t%d\t%s", written[k].kind, i / written[k].stride, i % written[k].stride,
                       end - i, by);
        }
        memcpy(written[k].copy, now[k], size);
    }
}

/* 0x741DF0 ProcessCmd(command, 0, instruction) */
static int WINAPI onCommand(int (__cdecl *original)(void*, int, int), void* command, int zero, int instruction)
{
    /* ProcessErm has just stored the text of the command here for errors. */
    const char* at = ERM_COMMAND;
    int writes = strchr("HOCUS", *at) && strstr("HE OW CA UN SN", (char[]){at[0], at[1], 0});
    unsigned slot = ((unsigned)at * 2654435761u) >> 16;
    int result;
    while (seen[slot] && seen[slot] != at) slot = (slot + 1) & (SEEN - 1);
    if (!seen[slot]) {
        seen[slot] = at;
        record("line\t%s", place(at));
    }
    if (writes && gameRan) {
        compareWritten(NULL);
        gameRan = 0;
    }
    if (depth < 255) running[depth].at = at;
    ++depth;
    result = original(command, zero, instruction);
    --depth;
    if (writes) compareWritten(place(at));
    return result;
}

/* 0x74C816 ProcessErm(): the triggers of an event. */
static int WINAPI onEvent(int (__cdecl *original)(void))
{
    gameRan = 1;
    return original();
}

/* ----- hooks ----------------------------------------------------------- */

static void* splice(int address, void* handler, int convention, int arguments)
{
    void* applied = NULL;
    return Splice(self, (void*)address, handler, convention, arguments, NULL, &applied);
}

enum { CALL = 0xE8, JUMP = 0xE9 };

/* Puts a jump at the start of a function that must not run, or another call in
 * the place of one. */
static void replace(int address, int instruction, void* handler)
{
    char* at = (char*)address;
    DWORD old;
    VirtualProtect(at, 5, PAGE_EXECUTE_READWRITE, &old);
    *at = (char)instruction;
    I32(at + 1) = (char*)handler - (at + 5);
    VirtualProtect(at, 5, old, &old);
}

/* ----- random numbers -------------------------------------------------- */

static int recordDraws = 1;

/* "name.dll+1234" for code that a plugin brought along. */
static const char* pluginAt(void* code)
{
    static char texts[4][300];
    static int next;
    char* text = texts[next++ & 3];
    char path[260], *name;
    HMODULE module = NULL;
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            code, &module)
        || !module || module == GetModuleHandleA(NULL) || !GetModuleFileNameA(module, path, sizeof(path))
        || strstr(CharLowerA(path), "\\system32\\"))
        return "";
    name = strrchr(path, '\\');
    snprintf(text, sizeof(texts[0]), "%s+%x", name ? name + 1 : path, (unsigned)((char*)code - (char*)module));
    return text;
}

/* The function that draws and those that may have called it, as far as they
 * belong to plugins: "era.dll+318dc<era.dll+1234". */
static const char* plugins(void* caller)
{
    static char text[700];
    int used = snprintf(text, 300, "%s", pluginAt(caller)), i, found = 0;
    void** stack = (void**)&caller;
    /* Code outside of all modules is a bridge that a hook made. */
    if (used || (unsigned)caller > 0x2940000)
        for (i = 0; i < 200 && found < 3 && used < 380; ++i) {
            unsigned char* code = stack[i];
            const char* name;
            if (code == caller || (unsigned)code < 0x10000 || IsBadReadPtr(code - 5, 5) || code[-5] != 0xE8) continue;
            name = pluginAt(code);
            if (!*name || strstr(name, "oracle.era")) continue;
            used += sprintf(text + used, used ? "<%.300s" : "%.300s", name);
            ++found;
        }
    return text;
}

static void drew(const char* kind, int low, int high, int result, void* caller)
{
    if (recordDraws && low < high) {
        /* The plugins come with the line: they also draw in a battle that a script began. */
        const char* chain = plugins(caller);
        const char* line = depth > battleDepth && depth < 256 ? place(running[depth - 1].at) : "";
        /* onCommand reports each line just once. On a second call the last
         * line reported can belong to a different script. For a library draw
         * keep the innermost calling script, even through nested libraries. */
        const char* user = "";
        int library = strstr(line, "stdlib.er") != NULL;
        if (library) {
            int i;
            for (i = depth - 2; i >= battleDepth; --i) {
                const char* name;
                int number;
                if (findLine(running[i].at, &name, &number) && !strstr(name, "stdlib.er")) {
                    user = name;
                    break;
                }
            }
        }
        record("draw\t%s\t%d\t%d\t%d\t%p\t%s%s%s%s%s", kind, low, high, result, caller,
               line, *line && *chain ? "<" : "", chain, library ? "\t" : "", user);
    }
}

/* Results the case wants from the draws of a line, whatever the game draws:
 * "roll SCRIPT:LINE VALUE". */
static struct { char at[150]; int value, times; } rolls[32];
static int rollCount;

static void readRoll(const char* text)
{
    const char* value = strrchr(text, ' ');
    if (!value || rollCount == 32 || value - text >= (int)sizeof(rolls[0].at)) fail("cannot use roll %s", text);
    sprintf(rolls[rollCount].at, "%.*s", (int)(value - text), text);
    rolls[rollCount].times = 0;
    rolls[rollCount++].value = atoi(value);
}

static int rolled(int low, int high, int result)
{
    const char* at = rollCount && depth > 0 && depth < 256 ? place(running[depth - 1].at) : "";
    int i;
    for (i = 0; i < rollCount && *at; ++i)
        if (!strcmp(at, rolls[i].at)) {
            if (rolls[i].value < low || rolls[i].value > high)
                fail("%s draws from %d to %d, not %d", at, low, high, rolls[i].value);
            ++rolls[i].times;
            return rolls[i].value;
        }
    return result;
}

static void endRolls(void)
{
    int i;
    for (i = 0; i < rollCount; ++i)
        if (!rolls[i].times) fail("%s drew nothing", rolls[i].at);
    rollCount = 0;
}

#ifdef PICTURES
static int selectionDraw; /* which of gamselb0.pcx and gamselb1.pcx the scenario window asks for */
#endif

/* 0x50C7C0 Random(low, high) */
static int WINAPI onRandom(int (FAST *original)(int, int), int low, int high)
{
    int result = original(low, high);
    void* caller = __builtin_return_address(0);
    /* WoG's wrapper at 0x710509 sets up EBP and calls Random at
     * 0x71052D. The splice preserves EBP. Read the wrapper's return
     * address directly, including indirect calls such as the Santa
     * Gremlins draw at era.dll+72b8e. */
    if (caller == (void*)0x71052F) {
        void** frame = *(void***)__builtin_frame_address(0);
        if (IsBadReadPtr(frame, 4 * sizeof(*frame)) || (int)frame[2] != low || (int)frame[3] != high)
            fail("unexpected WoG Random frame for %d to %d", low, high);
        caller = frame[1];
    }
    result = rolled(low, high, result);
#ifdef PICTURES
    /* TSingleSelectionWindow calls Random(1, 100) and tests the result
     * against 51. Consume the draw as usual, then select the fixture. */
    if (selectionDraw && caller == (void*)0x57A292) {
        if (low != 1 || high != 100) fail("unexpected scenario background draw %d..%d", low, high);
        result = selectionDraw;
    }
#endif
    drew("random", low, high, result, caller);
    return result;
}

/* RandomRangeWithFreeParam(low, high, parameter) of era.dll, for VR:R with a parameter. */
static int WINAPI onOwnRandom(int (WINAPI *original)(int, int, int), int low, int high, int parameter)
{
    int result = rolled(low, high, original(low, high, parameter));
    drew("random", low, high, result, __builtin_return_address(0));
    return result;
}

/* FastRand.Rng.RandomRange(low, high) of era.dll, the generator of VR:T. */
#define DELPHI __attribute__((regparm(3)))
static int DELPHI onApartRandom(void* generator, int low, int high)
{
    int (DELPHI *original)(void*, int, int) = (*(void***)generator)[6];
    int result = rolled(low, high, original(generator, low, high));
    drew("random", low, high, result, __builtin_return_address(0));
    return result;
}

/* Both places of Erm.VR_Random: mov esi, [eax]; call [esi+24]. */
static void hookApartRandom(void)
{
    static const int places[] = {0x99A3B, 0x99A77};
    unsigned i;
    for (i = 0; i < sizeof(places) / sizeof(*places); ++i) {
        if (memcmp(era + places[i], "\x8B\x30\xFF\x56\x18", 5)) fail("an unknown version of era.dll");
        replace((int)era + places[i], CALL, onApartRandom);
    }
}

/* 0x50C7B0 SRand(seed) */
static int WINAPI onSeed(int (FAST *original)(int), int seed)
{
    record("seed\t%d", seed);
    return original(seed);
}

/* 0x61842C rand(), unless called from inside Random(). */
static int WINAPI onRand(int (__cdecl *original)(void))
{
    int result = original();
    int caller = (int)__builtin_return_address(0);
    if (caller != 0x50C7DB)
        drew("random", 0, 0x7FFF, result, (void*)caller);
    return result;
}

/* "game bug fixes extended.dll" has some calls of the game's random functions
 * use generators of its own, by hooks of patcher_x86 that know their address. */
static int WINAPI onPrivateRandom(int (WINAPI *original)(char*, int, int), char* hook, int low, int high)
{
    int result = original(hook, low, high);
    drew("random", low, high, result, PTR(hook + 4) + 5);
    return result;
}

static void hookPrivateRandom(void)
{
    /* Where each is passed on to be hooked in, and the function. */
    static const int found[][2] = {{0x6AA5, 0x5EF0}, {0x6B02, 0x5FD0}, {0xBC77, 0x6ED0}};
    char* module = (char*)GetModuleHandleA("game bug fixes extended.dll");
    unsigned i;
    if (!module) return;
    for (i = 0; i < sizeof(found) / sizeof(*found); ++i) {
        if (module[found[i][0]] != 0x68 || PTR(module + found[i][0] + 1) != module + found[i][1])
            fail("an unknown version of game bug fixes extended.dll");
        splice((int)module + found[i][1], onPrivateRandom, STDCALL_, 3);
    }
}

/* Observe the release's own sequential draws. Even in a local battle
 * SequentialRand for a Phoenix is not the game's 15-bit rand(). */
static int WINAPI onRebirth(int (__cdecl *original)(void))
{
    int result = original();
    drew("random", 0, INT_MAX, result, __builtin_return_address(0));
    return result;
}

static int WINAPI onDeathStare(int (__cdecl *original)(int, int), int low, int high)
{
    int result = rolled(low, high, original(low, high));
    drew("random", low, high, result, __builtin_return_address(0));
    return result;
}

static void hookSequentialRandom(void)
{
    if (*(unsigned char*)0x4690CA != CALL || *(unsigned char*)0x75D72E != CALL || *(unsigned char*)0x75D760 != CALL)
        fail("an unknown version of era.dll");
    splice((int)era + 0x72400, onRebirth, CDECL_, 0);
    splice((int)era + 0x7242C, onDeathStare, CDECL_, 2);
    splice((int)era + 0x72418, onRandom, FASTCALL_, 2);
}

/* ----- starting a scenario --------------------------------------------- */

static char scenario[260] = "Case.h3m";
static int difficulty = 1;
static int seed = 1;
static int humanPlayer, randomMap;
static char saved[260];                                     /* the game to load */
#ifdef PLAYERMENU
#include "../../hotseat/menu.h"
static int menuLoad;
static void checkLocalPlayers(void);
#endif
static struct { int number, value; } options[1000];
static int optionCount;
static int released;            /* the options are those of a game without an options file */
static char* first[64];                                     /* commands before the first day */
static int firstCount;
static void runGuarded(char* line);
#ifdef PICTURES
static int showsWindows;        /* pictures.h */
static int showsLoading;
static void takePicture(const char* format, ...);
static char garrisonDensity[2]; /* the original reads the last choice from wog.ini */
static void finishMenu(void);
#endif

/* Start comparing gameplay at the same point as beforeMap() in the port. */
static void beforeMap(void)
{
    int i;
#ifdef PICTURES
    if (showsWindows) {
        finishMenu();
        /* 36 wog, line 820. Use ERA's own cache in this private game for
         * a density explicitly selected in the scenario's configuration. */
        if (*garrisonDensity && (!WriteStrToIni("value", garrisonDensity, "Select_Garissons_Density", "wog.ini")
                                 || !SaveIni("wog.ini")))
            fail("cannot select garrison density %s", garrisonDensity);
    }
#endif
    record("menu\t%lu", GetTickCount() - started);
    /* An option that the scenario does not name is off, not at the default of
     * WoG's option window. Scripts may still change some at the start. */
    if (released)
        for (i = 0; i < 1000; ++i)
            if (WOG_OPTIONS[0][i]) record("default\t%d\t%d", i, WOG_OPTIONS[0][i]);
    if (!released) memset(WOG_OPTIONS, 0, 2 * sizeof(WOG_OPTIONS[0]));
    for (i = 0; !released && i < optionCount; ++i)
        WOG_OPTIONS[0][options[i].number] = WOG_OPTIONS[1][options[i].number] = options[i].value;
    I32(0x6987CC) = 0;                                      /* gConfig.QuickCombat, as in the port */
    FN(void (THISC*)(int), 0x50C7B0)(seed);                 /* SRand */
    THE_GAME[0x1F69D] = 0;                                      /* is_tutorial */
}

#ifdef CHRONICLES
/* The real briefing replaces the single-map loader. Share the capture
 * boundary so both routes record preferences, options and random rolls. */
static int WINAPI onScenarioWindow(int (__cdecl *original)(void))
{
    (void)original;
    fail("the campaign returned to the scenario list");
    return 0;
}
static void playBriefing(void* original, void* manager);
static int startChapter(void* original, void* manager)
#else
/* 0x4F0B20 DoSinglePlayerWindow(): the window that lists scenarios. The
 * steps are those of the tutorial button in the same menu. */
static int WINAPI onScenarioWindow(int (__cdecl *original)(void))
#endif
{
#if !defined(CHRONICLES) && !defined(PLAYERMENU)
    char* game = THE_GAME;
    char* setup = game + 0x1F6A0;
    char* header = game + 0x1F86C;
#endif
    int i;
#ifdef PLAYERMENU
    /* The selector itself starts Case.h3m. No ResetGame or manual seats. */
    if (!original()) fail("the hot-seat scenario did not start");
    checkLocalPlayers();
#else
#if defined(PICTURES) && !defined(CHRONICLES)
    if (showsWindows) original();
#endif
    beforeMap();
#ifdef CHRONICLES
    playBriefing(original, manager);
#else
    FN(void (__cdecl*)(void), 0x4ED9E0)();                  /* ShowProgressBar */
#ifdef PICTURES
    if (showsLoading) takePicture("map loading");
#endif
    strcpy(setup + 0x39, scenario);                         /* cFilename */
    strcpy(setup + 0x134, randomMap ? "random_maps" : "maps"); /* m_path */
    if (FN(int (THISC*)(void*, const char*, const char*, int), 0x4C5AC0)
            (header, setup + 0x134, setup + 0x39, 0))       /* NewSMapHeader::Get */
        fail("cannot read the header of %s", scenario);
    FN(void (THISC*)(void*, int, int, void*), 0x4CE970)(game, difficulty, 0, NULL); /* ResetGame */
    game[0x20AD0 + 0x168 * humanPlayer + 0xE1] = 1;         /* playerData::isLocal */
    game[0x20AD0 + 0x168 * humanPlayer + 0xE2] = 1;         /* playerData::isHuman */
    THIS_PLAYER = humanPlayer;
    (void)original;
    FN(void (THISC*)(void*), 0x4C02F0)(game);            /* SetupFirstPlayer */
    if (!(FN(int (THISC*)(void*, const char*, const char*, void*, int), 0x4C01E0)
            (game, setup + 0x134, setup + 0x39, NULL, -1) & 255)) /* NewMap */
        fail("cannot start %s", scenario);
#endif
#endif
    for (i = 0; i < firstCount; ++i)
        runGuarded(first[i]);
    for (i = 0; i < 1000; ++i)
        if (WOG_OPTIONS[0][i]) record("option\t%d\t%d", i, WOG_OPTIONS[0][i]);
    {
        /* All but what sounds, scrolls and places the window: Computer Walk Speed, Walk Speed,
         * Autosave, Show Route, Move Reminder, Quick Combat, Animate SpellBook, Blackout Computer,
         * Combat Auto Creatures, Auto Spells, Catapult, Ballista, First Aid Tent, Show Combat Grid,
         * Show Combat Mouse Hex, Combat Shade Level, Combat Army Info Level. */
        static const int which[] = {0, 1, 6, 7, 8, 9, 12, 14, 15, 16, 17, 18, 19, 25, 26, 27, 28};
        char values[200] = "";
        for (i = 0; i < (int)(sizeof(which) / sizeof(*which)); ++i)
            sprintf(values + strlen(values), " %d", PREFERENCES[which[i]]);
        record("preferences\t%s", values + 1);
    }
    record("started\t%lu", GetTickCount() - started);
    return 1;
}

/* 0x4F0CA0 PickLoadGame() */
static int WINAPI onLoadWindow(void* original)
{
    const char* name = saved;
    (void)original;
#ifdef PLAYERMENU
    name = privateSnapshot(saved);
    if (menuLoad) {
        if (!FN(int (__cdecl*)(void), original)()) fail("the hot-seat save was not selected");
        checkLocalPlayers();
        menuLoad = 0;
    } else
#endif
    {
        FN(void (__cdecl*)(void), 0x4ED9E0)();              /* ShowProgressBar */
        if (!FN(int (THISC*)(void*, const char*, int, int), 0x4BEFF0)(THE_GAME, name, 0, 0)) /* LoadGame */
            fail("cannot load %s", saved);
    }
    record("loaded\t%lu\t%s", GetTickCount() - started, saved);
    return 1;
}

/* 0x4FBD70: runs the main menu and leaves the answer in the window manager. */
static int WINAPI onMainMenu(void* original, void* menu)
{
    (void)original; (void)menu;
#ifdef PICTURES
    /* A visit to WoG Options alone changes the raw states of subordinate
     * checkboxes. Keep the installation defaults separately from the array
     * observed on leaving the menus in onScenarioWindow. */
    if (showsWindows && !saved[0] && released) {
        static int observed;
        if (!observed) {
            int i;
            observed = 1;
            for (i = 0; i < 1000; ++i)
                if (!i || WOG_OPTIONS[0][i]) record("beforemenu\t%d\t%d", i, WOG_OPTIONS[0][i]);
        }
    }
    if (showsWindows && !saved[0]) FN(void (THISC*)(void*), original)(menu);
#ifdef PLAYERMENU
    if (!saved[0] && I32(WINDOW_MANAGER + 0x38) != 0x65) fail("New Game was not selected");
#endif
#endif
    I32(WINDOW_MANAGER + 0x38) = saved[0] ? 0x66 : 0x65;    /* TMainMenu::LOAD_GAME_ID, NEW_GAME_ID */
    return 0;
}

#ifdef MENUCLOCK
static volatile LONG timingMenu;
#endif

/* 0x4D5B20 TGameTypeWindow::DoModal() */
static int WINAPI onGameType(void* original, void* window)
{
    (void)original; (void)window;
#ifdef PICTURES
    int showMenu = !saved[0];
#ifdef PLAYERMENU
    showMenu = showMenu || menuLoad;
#endif
    if (showsWindows && showMenu) {
#ifdef MENUCLOCK
        timingMenu = 1;
#endif
        FN(void (THISC*)(void*), original)(window);
#ifdef MENUCLOCK
        timingMenu = 0;
#endif
#ifdef PLAYERMENU
        if (I32(WINDOW_MANAGER + 0x38) != 0x66) fail("Multiplayer was not selected");
        return 0;
#endif
        /* Allow the route to the campaign chooser. The game returns here on Back. */
        if (I32(WINDOW_MANAGER + 0x38) == 0x65) return 0;    /* TGameTypeWindow::CAMPAIGN_ID */
    }
#endif
    I32(WINDOW_MANAGER + 0x38) = 0x64;                      /* TGameTypeWindow::SINGLE_ID */
    return 0;
}

/* ----- dialogs --------------------------------------------------------- */

/* The script line that runs, or nothing. */
static const char* ranAt(void)
{
    return depth > 0 && depth < 256 ? place(running[depth - 1].at) : "";
}

/* The strings of Visual C++ 6. */
typedef struct { int allocator; const char* text; int length, capacity; } String;
typedef struct { int resource, value; String sprite, text; int frame, place[8]; } Icon;
typedef struct {
    String text;
    int place[8], scrolls;
    Icon icons[8];
    int kind, special, timeout;
} Dialog;

/* The answers of the case, used in turn. Without one the first button is
 * pressed: "yes", or the first of two choices. */
static int answers[256], answerCount, answerNext;

static void readAnswers(const char* text)
{
    char* end;
    for (answerCount = answerNext = 0; answers[answerCount] = strtol(text, &end, 0), end != text; text = end)
        if (++answerCount == 256) fail("too many answers");
}

/* A question that comes back for the third time in one event gets the same
 * answer for ever: the case has to give another one. */
static struct { unsigned hash; int times; } asked[1024];
static int askedCount;

static void unanswered(const char* question, const char* choices)
{
    unsigned hash = 2166136261u;
    const char* c;
    int i;
    for (c = question; *c; ++c) hash = (hash ^ (unsigned char)*c) * 16777619u;
    for (c = choices; *c; ++c) hash = (hash ^ (unsigned char)*c) * 16777619u;
    for (i = 0; i < askedCount && asked[i].hash != hash; ++i) ;
    if (i == 1024) fail("too many questions in one event");
    if (i == askedCount) { asked[i].hash = hash; asked[i].times = 0; ++askedCount; }
    if (++asked[i].times == 3) fail("no answer for: %.300s", question);
}

static int answer(int kind, const char* question, const char* choices)
{
    if (kind == 2 || kind == 3 || kind == 7 || kind == 10) {
        if (answerNext < answerCount) {
            if (answers[answerNext] < 0x7800) fail("answer %d, of a list, to a question", answers[answerNext]);
            return answers[answerNext++];
        }
        unanswered(question, choices);
    }
    return kind == 7 || kind == 10 ? 0x7809 : kind == 2 ? 0x7805 : 0x7802;
}

#ifdef RECORD_PLAY
/* Only record.py builds this variant. Its input is an explicit choice in
 * the test window. No system input is observed. */
static int playing;
/* -1 while drawing the choices, then the picture number until answered. */
static int dialogPreview;
static int playDialog(Dialog* info, char** title);
static int playRows(const char* question, const char** texts, int* places, int count, int marks, int radio);
static void playView(void);
static int playWindow(const char* kind);
static int playClick(char* window, int id, int town, int* part, int* keys);
static int playBattle(void);
static void playSteps(void);
#endif

#include "pictures.h"

/* 0x4F7020 DoNormalDialog(info): every message of the game and of "!!IF:M". */
static void FAST onDialogInfo(int unused1, int unused2, Dialog info)
{
    char icons[4096];
    int i, used = 0, pressed;
#ifdef RECORD_PLAY
    int playerChooses = playing && !showsDialog;
    char* title = NULL;
#endif
    (void)unused1; (void)unused2;
    icons[0] = 0;
    for (i = 0; i < 8; ++i)
        if (info.icons[i].resource != -1 && used < (int)sizeof(icons))
            used += snprintf(icons + used, sizeof(icons) - used, "%d:%d:%s:%s ", info.icons[i].resource,
                             info.icons[i].value, field(info.icons[i].sprite.text), field(info.icons[i].text.text));
#ifdef RECORD_PLAY
    if (playerChooses) {
        /* Resource and artifact choices often have no words on them.
         * Show the real icons beside the buttons before asking. */
        pressed = playDialog(&info, &title);
        info.text.text = title;
    } else
#endif
        pressed = answer(info.kind, field(info.text.text), icons);
    record("say\t%s\tdialog\t%d\t%s\t%s\t%x", ranAt(), info.kind, field(info.text.text), icons, pressed);
#ifdef PICTURES
#ifdef RECORD_PLAY
    if (playerChooses) {
        free(title);
        if (dialogPreview > 0) record("picture\t%d\tdialog", dialogPreview);
        dialogPreview = 0;
    } else
#endif
        if (showsWindows) showDialog(&info);
#endif
    I32(WINDOW_MANAGER + 0x38) = pressed;
}

#ifdef PICTURES
/* The button IDs in wog native dialogs.era are 1 for OK (0x1000F6DD)
 * and 34 plus the visible row (0x1000F78A, 0x1000F8BC). */
enum { RowButtons = 13 };
static int rowsToClick = -1;
#else
enum { RowButtons = 0 };
#endif

/* 0x772FED CheckBoxes(title, state, texts[12], radio): "!!IF:G". Returns the boxes
 * that are set. Without an answer they stay as the script set them. The answer
 * to a radio list is the number of the line, from 0 and without the empty
 * ones, otherwise the boxes, 1 for the first, 2 for the second, 4 ... */
static int WINAPI onCheckBoxes(void* original, const char* title, int state, const char** texts, char radio)
{
    char all[16384];
    int i, used = 0, line = 0, count = 0, places[12], marks = 0;
#ifdef PICTURES
    int initial = state, presses = 0;
#endif
    (void)original;
    all[0] = 0;
#define TEXT_OR_NUMBER(text) ((unsigned)(text) > 0xFFFF ? (text) : "")  /* unused ones are numbers */
    title = TEXT_OR_NUMBER(title);
    for (i = 0; i < 12; ++i)
        if (*TEXT_OR_NUMBER(texts[i])) {
            if (used < (int)sizeof(all))
                used += snprintf(all + used, sizeof(all) - used, "%s|", texts[i]);
            marks |= (state >> i & 1) << count;
            places[count++] = i;
        }
#ifdef RECORD_PLAY
    if (playing && !showsDialog && count) {
        answers[0] = playRows(title, texts, places, count, marks, radio);
        answerNext = 0;
        answerCount = 1;
    }
#endif
    if (answerNext < answerCount) {
#ifdef PICTURES
        int was = marks;
#endif
        marks = answers[answerNext++];
        if (marks < 0 || marks >= (radio ? count : 1 << count)) fail("answer %d to a list of %d", marks, count);
        if (radio) marks = 1 << marks;
#ifdef PICTURES
        presses = radio ? marks : marks ^ was;
#endif
        for (state = i = 0; i < count; ++i) state |= (marks >> i & 1) << places[i];
    } else unanswered(field(title), all);
    while (line < count && !(marks >> line & 1)) ++line;
    record("say\t%s\t%s\t%d\t%s\t%s\t%d", ranAt(), radio ? "choose" : "checks", count, field(title), field(all),
           radio ? line : marks);
#ifdef PICTURES
    if (showsWindows && count) {
        /* Open on the script's initial choices. Photograph the changes just
         * as answerRows does instead of pre-filling the player's answer. */
        int before = showsDialog, reply;
        showsDialog = 1;
        rowsToClick = presses;
        reply = FN(int (__cdecl*)(const char*, int, const char**, char), original)(title, initial, texts, radio);
        showsDialog = before;
        if (rowsToClick >= 0) fail("no window for the list %.100s", title);
        for (i = 0; i < count; ++i)
            if ((reply ^ state) >> places[i] & 1)
                fail("row %d of %.100s did not take the answer", i, title);
    }
#endif
    return state;
}

static int WINAPI onMessageBox(HWND owner, const char* text, const char* title, UINT type)
{
    (void)owner; (void)type;
    record("say\t%s\tmessagebox\t%s\t%s", ranAt(), field(title), field(text));
    return IDOK;
}

/* "79 80+shift 81+right": the parts of the hero screen to click. */
static struct { int part, keys; } clicks[32];
static int clickCount;

/* The keys held during a click, as a message has them. */
enum { MENU_DELAY = 0x80000,       /* wait milliseconds, then send an idle message */
       POSITION = 0x40000,          /* x and y in the low and high halves */
       KEYBOARD = 0x10000,          /* not a part to click but a key to press: "key59+alt" */
       HOVER = 0x20000 };           /* no click, the pointer only moves there: "151+hover" */

static int keysOf(const char* text)
{
    return (strstr(text, "+shift") ? 1 : 0) | (strstr(text, "+ctrl") ? 4 : 0) | (strstr(text, "+alt") ? 0x20 : 0)
        | (strstr(text, "+rctrl") ? 8 : 0)
        | (strstr(text, "+right") ? 0x200 : 0) | (strstr(text, "+hover") ? HOVER : 0)
#ifdef PICTURES
        | (strstr(text, "+at") ? POSITION : 0)
#endif
#ifdef MENUCLOCK
        | (strstr(text, "+wait") ? MENU_DELAY : 0)
#endif
        | (strncmp(text, "key", 3) ? 0 : KEYBOARD);
}

/* "@bank" is a button that a mod adds: era.dll numbers those when it starts. */
static int partOf(const char* text)
{
    char name[64];
    int part;
    if (*text != '@') return atoi(strncmp(text, "key", 3) ? text : text + 3);
    snprintf(name, sizeof(name), "%.*s", (int)strcspn(text + 1, "+"), text + 1);
    part = GetButtonID(name);
    if (part < 0) fail("no mod has a button %s", name);
    return part;
}

/* Scripts ask Windows whether Alt, Shift or Ctrl is down. */
static void hold(int keys)
{
    BYTE held[256] = {0};
    if (keys & 0x20) held[VK_MENU] = held[VK_LMENU] = 0x80;
    if (keys & 1) held[VK_SHIFT] = held[VK_LSHIFT] = 0x80;
    if (keys & 4) held[VK_CONTROL] = held[VK_LCONTROL] = 0x80;
    if (keys & 8) held[VK_CONTROL] = held[VK_RCONTROL] = 0x80;
    SetKeyboardState(held);
}

/* A key as Windows reports it, pressed and released: the window procedure of
 * era.dll raises its events, and what no script claims goes on to the queue of
 * the game, from where the screen gets it. */
static void sendKey(int scan, int keys, int up)
{
    int alt = keys & 0x20;
    hold(keys);
    SendMessageA((HWND)I32(0x699650), up ? alt ? WM_SYSKEYUP : WM_KEYUP : alt ? WM_SYSKEYDOWN : WM_KEYDOWN,
                 MapVirtualKeyA(scan, 1), 1 | scan << 16 | (alt ? 1 << 29 : 0) | (up ? 3u << 30 : 0));
}

static int pressKey(int scan, int keys, int (THISC* screen)(void*, int*), void* manager)
{
    char* input = PTR(0x699530);
    int up, message[8], ended = 0;
    record("click\tkey%d\t%d", scan, keys);
    FN(void (THISC*)(void*), 0x4EC640)(input);              /* inputManager::Flush */
    for (up = 0; up < 2; ++up) {
        sendKey(scan, keys, up);
        while (FN(int* (THISC*)(void*, int*), 0x4EC660)(input, message), message[0])    /* GetEvent */
            if (message[0] == 1 || message[0] == 2) {
                message[3] = keys & 0xFFFF;
                /* Drain the Windows key-up even when key-down ended combat. */
                if (!ended && screen(manager, message) == 2 && manager == COMBAT_MANAGER)
                    ended = 1;
            }
    }
    hold(0);
    return ended;
}

/* type_point: x in ten bits, then y in ten and z in four */
static int point(int x, int y, int z)
{
    return (x & 0x3FF) | ((y & 0x3FF) | z << 10) << 16;
}

/* The part of a window with a number: the one that takes clicks (active, drawn
 * and not disabled), for parts can share a number. */
#define TAKES_CLICKS(part) ((*(short*)((part) + 0x16) & 0x26) == 6)

static char* partIn(char* window, int id)
{
    char **part, *first = NULL;
#ifdef RECORD_PLAY
    if (playing) {
        /* Subwindows own their own Widgets vector, but add their controls
         * to the main window's message list. Match the port's partIn. */
        char* p;
        for (p = PTR(window + 0x28); p; p = PTR(p + 0x0C))
            if (*(short*)(p + 0x10) == id) {
                if (TAKES_CLICKS(p)) return p;
                if (!first) first = p;
            }
        return first;
    }
#endif
    for (part = (char**)PTR(window + 0x34); part < (char**)PTR(window + 0x38); ++part)
        if (*(short*)(*part + 0x10) == id) {
            if (TAKES_CLICKS(*part)) return *part;
            if (!first) first = *part;
        }
    return first;
}

/* The part of a window that is clicked tells it when the left button goes down
 * (12) and up (13), but only when the right one goes down (14). A button waits
 * for the release itself (button::Main) and tells only that, or that it ends the
 * window (10). */
#define ACTIONS(keys) ((keys) & 0x200 ? 1 : 2)

/* The map's border, iconWidget, textWidget and button forward a right press
 * with just the right flag. Shift, Alt and Ctrl are still down in Windows (hold). */
static int widgetFlags(int keys)
{
    return (keys & 0x200) && !(keys & HOVER) ? 0x200 : keys;
}

static char* buttonIn(char* window, int id)
{
    char* part = partIn(window, id);
    int main = part ? I32(PTR(part) + 8) : 0;
    return main == 0x455E70 || main == 0x456B30 ? part : NULL;  /* type_func_button::Main calls the first */
}

static int firstAction(char* window, int id, int keys)
{
    return !(keys & (0x200 | HOVER)) && buttonIn(window, id);
}

static int actionOf(char* window, int id, int keys, int up)
{
    char* button = up ? buttonIn(window, id) : NULL;
    return button && button[0x44] == 1 ? 10 : up ? 13 : keys & 0x200 ? 14 : 12;
}

/* A click on a tile or on another part of the adventure screen: advManager::Main. */
static void clickMap(int part, int at, int keys)
{
    int up, message[8] = {0x200, 0, part, widgetFlags(keys), 0, 0, 0, 0};
    if (at != -1) {                                         /* map_origin, last_map_hover */
        I32(ADV_MANAGER + 0xE4) = point((at & 0x3FF) - 3, (at >> 16 & 0x3FF) - 3, at >> 26 & 15);
        I32(ADV_MANAGER + 0xE8) = at;
    }
    for (up = part ? firstAction(PTR(ADV_MANAGER + 0x44), part, keys) : 0; up < ACTIONS(keys); ++up) {
        message[1] = part ? actionOf(PTR(ADV_MANAGER + 0x44), part, keys, up) : up ? 13 : keys & 0x200 ? 14 : 12;
        hold(keys);
        FN(int (THISC*)(void*, void*), 0x408710)(ADV_MANAGER, message);
    }
    hold(0);
}

/* The pointer moves over a tile: the hint at the bottom of the adventure map. */
static int pointing;

static void hoverMap(int at, int keys)
{
    static char none[] = "no hint";
    int i, message[8] = {4, 0, 0, keys, 0, 0, 0, 0};
    char* window = PTR(ADV_MANAGER + 0x44);
    const char* text;
    I32(ADV_MANAGER + 0xE4) = point((at & 0x3FF) - 3, (at >> 16 & 0x3FF) - 3, at >> 26 & 15);
    hold(keys);
    for (i = 0; i < 2; ++i) {                               /* it has to come from another tile */
        message[4] = message[5] = i ? 3 * 32 + 16 : 16;
        FN(int (THISC*)(void*, int, int, int, char*), 0x5FF400)(window, 0x200, 3, 0xC8, none); /* sets the text */
        FN(int (THISC*)(void*, void*), 0x408710)(ADV_MANAGER, message);
    }
    hold(0);
    text = PTR(PTR(window + 0x60) + 0x34);                  /* RolloverWidget */
    if (!strcmp(text, none)) fail("no hint for a place the player cannot see");
    record("log\t\thint\t%s", field(text));
}

static void readClicks(char* text)
{
    char* word;
    clickCount = 0;
    for (word = strtok(text, " "); word; word = strtok(NULL, " ")) {
        if (clickCount == 32) fail("too many clicks");
        clicks[clickCount].part = partOf(word);
        clicks[clickCount++].keys = keysOf(word);
    }
}

/* The middle of a part of a window, for a message of the mouse. Returns whether
 * it takes clicks. */
static int pointAt(char* window, int id, int* message)
{
    char **part, *found = partIn(window, id);
    if (!found) {
        char list[1500] = "";
        for (part = (char**)PTR(window + 0x34); part < (char**)PTR(window + 0x38); ++part)
            if (TAKES_CLICKS(*part) && *(short*)(*part + 0x10) > 0 && strlen(list) < sizeof(list) - 8)
                sprintf(list + strlen(list), " %d", *(short*)(*part + 0x10));
        fail("the window has no part %d, only%s", id, list);
    }
    message[4] = I32(window + 0x18) + *(short*)(found + 0x18) + *(short*)(found + 0x1C) / 2;
    message[5] = I32(window + 0x1C) + *(short*)(found + 0x1A) + *(short*)(found + 0x1E) / 2;
    return TAKES_CLICKS(found);
}

/* What heroWindowManager::DoDialog() sends for a click on a part: pressed
 * and released. */
static int THISC windowKey(void* window, int* message)
{
    message[7] = (int)window;
    return FN(int (__fastcall*)(int*), 0x5FFAC0)(message);
}

static void clickAll(void* window)
{
    int i, up, count = clickCount, last = I32(WINDOW_MANAGER + 0x54);
    clickCount = 0;
    I32(WINDOW_MANAGER + 0x54) = (int)window;       /* era.dll takes the last window for the current screen */
    for (i = 0; i < count; ++i) {
        if (clicks[i].keys & KEYBOARD) {
            pressKey(clicks[i].part, clicks[i].keys, windowKey, window);
            continue;
        }
        record("click\t%d\t%d", clicks[i].part, clicks[i].keys);
        for (up = firstAction(window, clicks[i].part, clicks[i].keys); up < ACTIONS(clicks[i].keys); ++up) {
            int message[8] = {0x200, actionOf(window, clicks[i].part, clicks[i].keys, up), clicks[i].part,
                              widgetFlags(clicks[i].keys), 0, 0, 0, (int)window};
            hold(clicks[i].keys);
            FN(int (__fastcall*)(int*), 0x5FFAC0)(message); /* heroWindow::HeroWindowHandler */
        }
    }
    I32(WINDOW_MANAGER + 0x54) = last;
    hold(0);
}

/* What a window shows: its texts as "text ..." and what its parts say to a
 * right click as "right ...". */
static void recordWindow(char* window)
{
    static char all[200000];
    char *out = all, *end = all + sizeof(all) - 20000, **part = (char**)PTR(window + 0x34);
    if (!IsBadReadPtr(part, 4))
        for (; part < (char**)PTR(window + 0x38) && out < end; ++part) {
            char* text = NULL;
            int i, table = I32(*part);
            if (!(*(short*)(*part + 0x16) & 4)) continue;               /* WIDGET_DRAWN */
            if (table == 0x642DC0 || table == 0x642DF8 || table == 0x642D50) text = PTR(*part + 0x34);
            else if (table == 0x63BB88) text = PTR(*part + 0x5C);       /* textButton */
            else if (table == 0x642D1C)                                 /* the lines of type_text_scroller */
                for (i = I32(*part + 0x38); i < I32(*part + 0x3C); i += 16)
                    if (I32(i + 4)) out += sprintf(out, "\ttext %s", field(PTR(i + 4)));
            if (text && *text) out += sprintf(out, "\ttext %s", field(text));
            if (I32(*part + 0x24) && *PTR(*part + 0x24)) out += sprintf(out, "\tright %s", field(PTR(*part + 0x24)));
        }
    *out = 0;
    if (out >= end) fail("a window with too many texts");
    record("say\t%s\twindow\t%x%s", ranAt(), I32(window), all);
}

#ifdef RECRUITS
/* "inrecruit": clicks for the windows that offer recruits, a list for each in the order in which they open. */
#define RECRUITS_WINDOW PTR(0x69D638)
static char recruitClicks[8][sizeof(clicks)];
static int recruitCounts[8], recruitLists, nextRecruit;
#endif

/* The same for the screens of a town and of two heroes that meet, which have
 * managers of their own: townManager::Main and swapManager::Main. */
static int isScreen(char* manager)
{
#ifdef RECRUITS
#ifdef RECORD_PLAY
    if (playing && I32(manager) == 0x640C80) return 1;
#endif
    if (I32(manager) == 0x640C80) return nextRecruit < recruitLists;        /* recruitUnit */
#endif
    return manager == TOWN_MANAGER || I32(manager) == 0x64245C; /* swapManager */
}

/* townManager::Main(). buttons.era reads the kind of a click from the message in
 * the frame of its caller, the main loop: 0x34 bytes above the argument. */
static void sendToTown(char* manager, const int* message)
{
    int frame[20] = {0}, *from = frame, size = 20, function = I32(PTR(manager) + 8);
    frame[0] = (int)message;
    memcpy(frame + 12, message, 8 * sizeof(int));
    __asm__ volatile("movl %%esp, %%ebx\n\t"
                     "subl $80, %%esp\n\t"
                     "movl %%esp, %%edi\n\t"
                     "rep movsl\n\t"
                     "movl %%edx, %%ecx\n\t"
                     "call *%%eax\n\t"
                     "movl %%ebx, %%esp"
                     : "+S"(from), "+c"(size), "+a"(function), "+d"(manager)
                     : : "ebx", "edi", "cc", "memory");
}

static void clickScreen(char* manager)
{
    int town = manager == TOWN_MANAGER, count = clickCount, i, up;
    char *window = PTR(manager + (town ? 0x118 : 0x38)), **part;
    struct { int part, keys; } todo[sizeof(clicks) / sizeof(*clicks)];
#ifdef RECORD_PLAY
    int id = 0;
    if (playing) {
        int recruits = I32(manager) == 0x640C80;
        if (recruits) window = RECRUITS_WINDOW;
        id = playWindow(recruits ? "inrecruit" : "inscreen");
        count = 0;
    } else
#endif
#ifdef RECRUITS
    if (I32(manager) == 0x640C80) {
        window = RECRUITS_WINDOW;
        count = recruitCounts[nextRecruit];
        memcpy(todo, recruitClicks[nextRecruit++], sizeof(todo));
    } else
#endif
    {
        memcpy(todo, clicks, sizeof(todo));
        clickCount = 0;
    }
    recordWindow(window);
    if (SHOWS_WINDOWS) takePicture("window %x", I32(window));
    for (i = 0; ; ++i) {
#ifdef RECORD_PLAY
        if (playing) {
            if (i == 32 || !playClick(window, id, town, &todo[i].part, &todo[i].keys)) break;
            ++count;
        }
#endif
        if (i == count) break;
        if (SHOWS_WINDOWS && i && !(todo[i - 1].keys & 0x200)) takePicture("window %x", I32(window));
        if (todo[i].keys & KEYBOARD) {
            pressKey(todo[i].part, todo[i].keys, FN(int (THISC*)(void*, int*), I32(PTR(manager) + 8)), manager);
            continue;
        }
        up = town && todo[i].part < 44 ? 0 : firstAction(window, todo[i].part, todo[i].keys);
        for (; up < ACTIONS(todo[i].keys); ++up) {
            int message[8] = {0x200, up ? 13 : todo[i].keys & 0x200 ? 14 : 12, todo[i].part, todo[i].keys, 0, 0, 0, 0};
            if (!town || todo[i].part >= 44) {
                message[1] = actionOf(window, todo[i].part, todo[i].keys, up);
                message[3] = widgetFlags(todo[i].keys);
            }
            if (town && todo[i].part < 44) {                /* a building: any place where zBuffer has it */
                const unsigned short* shown = (void*)PTR(window + 0x50);
                int at = 0;
                while (at < 800 * 374 && shown[at] != todo[i].part + 1) ++at;
                if (at == 800 * 374) {
                    char seen[44] = {0}, list[200] = "";
                    int k;
                    for (at = 0; at < 800 * 374; ++at)
                        if (shown[at] && shown[at] <= 44) seen[shown[at] - 1] = 1;
                    for (k = 0; k < 44; ++k)
                        if (seen[k]) sprintf(list + strlen(list), " %d", k);
                    fail("the town shows no building %d, only%s", todo[i].part, list);
                }
                message[4] = at % 800;
                message[5] = at / 800;
            } else
                pointAt(window, todo[i].part, message);
            hold(todo[i].keys);
            if (todo[i].keys & HOVER) {                     /* the hint is the text of part 0x97 */
                if (!town) fail("only a town tells what is below the pointer");
                message[0] = 4;
                /* On mouse move a widget reads codeX and codeY, not the
                 * two fields that carry the cursor on a widget message. */
                message[1] = message[4];
                message[2] = message[5];
                message[3] &= 0xFFFF;
                if (up) continue;
            }
            if (town) {
#ifdef PICTURES
                /* townManager::Main, 0x5D37B1. Don't let writing a picture
                 * advance the waterfall and the banners before a click. */
                int timer = I32(0x6989E8);
                if (showsWindows) I32(0x6989E8) = FN(DWORD (FAST*)(void), 0x4F8970)() + 60000;
#endif
                sendToTown(manager, message);
#ifdef PICTURES
                if (showsWindows) I32(0x6989E8) = timer;
#endif
            } else FN(int (THISC*)(void*, void*), I32(PTR(manager) + 8))(manager, message);
            if (todo[i].keys & HOVER) {
                for (part = (char**)PTR(window + 0x34); *(short*)(*part + 0x10) != 0x97; ++part) ;
                record("log\t\thint\t%s", field(PTR(*part + 0x34)));
            }
        }
    }
    if (SHOWS_WINDOWS && count && !(todo[count - 1].keys & 0x200)) takePicture("window %x", I32(window));
    hold(0);
}

/* Clicks for the windows that scripts and plugins open, a list for each in the
 * order in which they open. The game's own loop runs such a window, and gets the
 * clicks one by one through scriptWindow() instead of the window's handler. */
typedef int (__fastcall *Answerer)(int*);
static struct { int part, keys; } windowClicks[257 + RowButtons] = {[256] = {51, 0}};
static int listEnds[32], listCount, nextList;
static struct { int typed; char text[64]; } replies[32];    /* reply: text for IF:E before its OK click */
static struct { char* window; Answerer handler; int next, end, shown, closed, held, requested; } modals[8], *top = modals - 1;
#ifdef PICTURES
static int ownClicks[32][2], ownCount, ownNext;     /* "inown": first and last click for a window of the game itself */
static int silent[8];           /* a window that is shown only for its picture */
#ifdef RECORD_PLAY
static int playerWindow[8];     /* the matching list of clicks, even for nested windows */
#endif

static void finishMenu(void)
{
    if (ownNext != ownCount || nextList != listCount)
        fail("opened %d/%d game windows and %d/%d mod windows for clicks in the menus",
             ownNext, ownCount, nextList, listCount);
    ownNext = ownCount = nextList = listCount = 0;
}
#endif

static int closes(int result, const int* message)
{
    return result == 2 && message[0] == 0x200 && message[1] == 10;      /* WIDGET_END_DIALOG */
}

#ifdef PICTURES
/* Use the game's input queue. A button can wait in its own loop for
 * the release. The other controls get both messages from DoDialog. */
static void clickPosition(int position, int keys)
{
    int x = position & 0xffff, y = position >> 16;
    HWND window = (HWND)I32(0x699650);
    if ((unsigned)x >= 800 || (unsigned)y >= 600) fail("bad position %d,%d", x, y);
    movePointer(x, y);
    hold(keys);
    if (keys & HOVER)
        SendMessageA(window, WM_MOUSEMOVE, 0, position);
    else {
        int right = keys & 0x200;
        SendMessageA(window, right ? WM_RBUTTONDOWN : WM_LBUTTONDOWN, right ? MK_RBUTTON : MK_LBUTTON, position);
        SendMessageA(window, right ? WM_RBUTTONUP : WM_LBUTTONUP, 0, position);
    }
}
#endif

#ifdef CHRONICLES
#include "../../chronicle_data.h"

static char* heroAt(int id);

static int firstChronicle(void* window)
{
    return !saved[0] && I32(window) == 0x63BC2C; /* TCampaignBrief */
}
#endif

static int __fastcall scriptWindow(int* message)
{
    int up, part, keys;
    if (!top->shown) {                                      /* the first message, usually none */
        top->shown = 1;
#ifdef CHRONICLES
        if (firstChronicle(top->window)) {
            /* The six region flashes ignore input (6 x 125 ms).
             * Each look at the harness clock advances at least 16 ms. */
            int result = top->handler(message);
            int i, idle[8] = {0};
            idle[7] = (int)top->window;
            for (i = 0; i < 64; ++i) top->handler(idle);
            return result;
        }
#endif
        return top->handler(message);
    }
    if (top->held) {                                        /* the loop brings the key that was sent */
#ifdef PICTURES
        if (message[0] == 4 && (top->held & POSITION))
            return top->handler(message);
#endif
        if (message[0] && message[0] != 4) {
            if (message[0] < 3) message[3] = top->held & 0xFFFF;
            return top->handler(message);
        }
        top->held = 0;
        hold(0);
    }
#ifdef PICTURES
    /* Open, or after a click. A right one shows something else. */
    if (showsWindows && (top->shown == 1 || !(windowClicks[top->next - 1].keys & 0x200))) {
        /* Our next click replaces the idle message that lets ERM repaint a
         * changed dialog. Without the repaint the bank, for example, is one
         * choice behind. 0x793B00 + 0x14 is heroWindow::DrawWindow. */
        if (top->shown > 1 && I32(top->window) == 0x793B00)
            FN(void (THISC*)(void*, int, int, int), 0x5FF5E0)(top->window, 0, -0xFFFF, 0xFFFF);
        /* Input polling advances the combat and tavern films. Restart
         * both at frame one for capture, including all 256x120 pixels
         * opened by TTavernWindow at (272,104). */
        if (I32(top->window) == 0x63D46C || I32(top->window) == 0x643990)
            FN(void (*)(void), 0x597C00)();
        if (showsDialog) takePicture("dialog");
        else takePicture("window %x", I32(top->window));
    }
    top->shown = 2;
#endif
#ifdef RECORD_PLAY
    if (playing && playerWindow[top - modals]) {
        int at = 248 + (int)(top - modals);
        top->next = at;
        top->end = at + playClick(top->window, playerWindow[top - modals], 0,
                                  &windowClicks[at].part, &windowClicks[at].keys);
    }
#endif
    if (top->next < top->end) {
        part = windowClicks[top->next].part;
        keys = windowClicks[top->next++].keys;
#ifdef MENUCLOCK
        if (keys & MENU_DELAY) {
            int idle[8] = {0, 0, 0, 0, 0, 0, 0, (int)top->window};
            if (!timingMenu || part <= 0) fail("wait outside a New Game menu");
            Sleep(part);
            return top->handler(idle);
        }
#endif
        if (keys & KEYBOARD) {
            record("click\tkey%d\t%d", part, keys);
            for (up = 0; up < 2; ++up) sendKey(part, keys, up);
            top->held = keys;
            return 1;
        }
        record("click\t%d\t%d", part, keys);
#ifdef PICTURES
        if (keys & POSITION) {
            clickPosition(part, keys);
            top->held = keys;
            return 1;
        }
#endif
        for (up = firstAction(top->window, part, keys); up < ACTIONS(keys) && !top->closed; ++up) {
            int click[8] = {0x200, actionOf(top->window, part, keys, up), part, widgetFlags(keys), 0, 0, 0, (int)top->window};
            if (!pointAt(top->window, part, click))
                fail("part %d of the window takes no clicks now", part);
            hold(keys);
            if (click[1] == 10) I32(WINDOW_MANAGER + 0x38) = part, top->closed = 1;     /* as DoDialog() does */
            top->closed |= closes(top->handler(click), click);
        }
        hold(0);
        if (!top->closed) return 1;
    }
    if (!top->closed) {                                     /* cancelled after the last click */
#ifdef PICTURES
        if (!silent[top - modals])
#endif
        recordWindow(top->window);
#ifdef PICTURES
        /* The custom campaign chooser treats every nonzero result as Start. */
        if (I32(top->window) == 0x63D6FC) I32(WINDOW_MANAGER + 0x38) = 0;
        else
        /* As in onModal(): the first skill of a new level. */
        if (silent[top - modals] && I32(top->window) == 0x63FE74) I32(WINDOW_MANAGER + 0x38) = 2010;
        else
#endif
        I32(WINDOW_MANAGER + 0x38) = 0x7801;
    }
    message[0] = 0x200, message[1] = message[2] = 10;
    return 2;
}

/* The window of "third class" for a new level (opt733.txt) closes only with a
 * skill, and the port takes the first one if nobody clicks. */
static int offersSkills(char* window)
{
    int found = 0;
    char** part;
    if (I32(window) != 0x793B00) return 0;                  /* a dialog of ERM */
    for (part = (char**)PTR(window + 0x34); part < (char**)PTR(window + 0x38); ++part) {
        int id = *(short*)(*part + 0x10);
        found |= id == 32 ? 1 : id == 40 ? 2 : id == 41 ? 4 : id == 51 ? 8 : id == 63 ? 16 : 0;
    }
    return found == 31;
}

static void beginWindow(char* window, Answerer handler)
{
    int listed = nextList < listCount && !(SHOWS_WINDOWS && I32(window) < 0x700000);
#ifdef PICTURES
    if (showsDialog) listed = 0;     /* dialog answers never consume an inwindow list */
#endif
    if (++top == modals + 8) fail("too many windows");
    top->window = window, top->handler = handler, top->shown = top->closed = top->held = 0;
    top->requested = listed;
    top->next = !listed ? 256 : nextList ? listEnds[nextList - 1] : 0;
    top->end = !listed ? 257 : listEnds[nextList++];
#ifdef PICTURES
    silent[top - modals] = 0;
#ifdef RECORD_PLAY
    playerWindow[top - modals] = 0;
    if (playing && !showsDialog) {
        silent[top - modals] = I32(window) < 0x700000;
        playerWindow[top - modals] = playWindow(silent[top - modals] ? "inown" : "inwindow");
        top->requested = 0;
        top->next = top->end = 248 + (int)(top - modals);
        return;
    }
#endif
    if (showsWindows && !listed && !offersSkills(window)) {
        silent[top - modals] = 1;
        top->next = top->end = 0;
        if (rowsToClick >= 0) {
            int row;
            top->next = top->end = 257;
            for (row = 0; row < 12; ++row)
                if (rowsToClick >> row & 1) windowClicks[top->end++].part = 34 + row;
            windowClicks[top->end++].part = 1;
            rowsToClick = -1;
        } else if (clickCount && I32(window) == 0x63EAE8) { /* THeroScreenWindow */
            top->requested = 1;
            top->next = listCount ? listEnds[listCount - 1] : 0;
            top->end = top->next + clickCount;
            memcpy(windowClicks + top->next, clicks, clickCount * sizeof(*clicks));
            clickCount = 0;
        } else if (ownNext < ownCount && !showsDialog && I32(window) < 0x700000) {
            top->requested = 1;
            top->next = ownClicks[ownNext][0];
            top->end = ownClicks[ownNext++][1];
        }
    }
#endif
}

#ifdef CHRONICLES
static void playBriefing(void* original, void* manager)
{
    const struct Chapter* chapter = findChapter(scenario);
    int owner;
    if (!chapter || chapter->player != humanPlayer) {
        fail("unexpected campaign %s for player %d", scenario, humanPlayer);
        return;
    }
    FN(int (THISC*)(void*, void*, Answerer, int), original)(manager, top->window, scriptWindow, 0);
    owner = heroAt(chapter->hero)[0x22];
    if (I32(WINDOW_MANAGER + 0x38) != 0x7802 || THIS_PLAYER != humanPlayer || owner != humanPlayer)
        fail("%s did not start: result %x player %d Tarnum owner %d",
             scenario, I32(WINDOW_MANAGER + 0x38), THIS_PLAYER, owner);
}
#endif

/* Counting the opened lists alone misses a window that closes partway
 * through its own list. Check the right modal even for nested dialogs. */
static void endWindow(void)
{
    if (top->requested && top->next < top->end)
        fail("window closed before input %d (%d left)",
             windowClicks[top->next].part, top->end - top->next);
    --top;
}

static int runWindow(void* original, void* manager, char* window, Answerer handler)
{
    beginWindow(window, handler);
#ifdef CHRONICLES
    if (firstChronicle(window)) startChapter(original, manager);
    else
#endif
    FN(int (THISC*)(void*, void*, Answerer, int), original)(manager, window, scriptWindow, 0);
    endWindow();
    hold(0);
    return 0;
}

/* New_Dlg_CustomReq in wog native dialogs.era makes IF:D's edit
 * control (id 256, capacity 64) only when a title is present. */
static char* inputField(char* window)
{
    char *module, *part;
    if (I32(window) < 0x700000) return NULL;
    module = (char*)GetModuleHandleA("wog native dialogs.era");
    if (!module || PTR(window) != module + 0x43764 || PTR(window + 0x6C) != module + 0xD6B0) return NULL;
    part = partIn(window, 256);
    return part && I32(part) == 0x642D50 ? part : NULL;
}

/* 0x5FFA20 heroWindow::DoModal() and 0x602AE0 heroWindowManager::DoDialog()
 * show every other window. It closes at once, as if cancelled. */
static int WINAPI onModal(void* original, void* window, int fade)
{
    int result;
    (void)fade;
#ifdef RECORD_PLAY
    if (playing && inputField(window)) {                     /* no private text entry while recording */
        recordWindow(window);
        I32(WINDOW_MANAGER + 0x38) = 0x7806;
        return 0;
    }
#endif
    if (SHOWS_WINDOWS || (nextList < listCount && I32(window) >= 0x700000) || offersSkills(window)) {
        result = FN(int (THISC*)(void*, int), original)(window, 0);   /* goes on to DoDialog() */
        if (I32(WINDOW_MANAGER + 0x38) == 0x7801 && inputField(window))
            I32(WINDOW_MANAGER + 0x38) = 0x7806;             /* New_Dlg_CustomReq's Cancel */
        return result;
    }
    recordWindow(window);
    if (clickCount && I32(window) == 0x63EAE8) clickAll(window); /* THeroScreenWindow */
    /* TLevelUpWindow has no way out without a skill: the first one. */
    I32(WINDOW_MANAGER + 0x38) = I32(window) == 0x63FE74 ? 2010 : inputField(window) ? 0x7806 : 0x7801;
    return 0;
}

static int WINAPI onDialog(void* original, void* manager, void* window, void* handler, int fade)
{
#ifdef PICTURES
    if (showsWindows && (showsDialog || !window)) {         /* onDialogInfo() has recorded it */
        if (window) return runWindow(original, manager, window, (Answerer)handler);
        fail("a dialog without a window");
    }
#endif
    if (SHOWS_WINDOWS || (nextList < listCount && I32(window) >= 0x700000) || offersSkills(window)) {
        if (nextList < listCount && I32(window) >= 0x700000 && replies[nextList].typed) {
            char* part = inputField(window);
            if (!part) fail("window %d does not take a line of text", nextList + 1);
            /* textEntryWidget::SetText (0x5BBD00) updates both the string and its caret. */
            FN(void (THISC*)(void*, const char*), I32(PTR(part) + 0x34))(part, replies[nextList].text);
        }
        recordWindow(window);
        return runWindow(original, manager, window, (Answerer)handler);
    }
    return onModal(original, window, fade);
}

/* 0x603000 heroWindowManager::DoQuickView() shows a window while the right
 * button is down. */
static int WINAPI onQuickView(void* original, void* manager, void* window)
{
    (void)original; (void)manager;
#ifdef PICTURES
    if (showsWindows && window) {
        if (!showsDialog) recordWindow(window);
        showQuickView(manager, window);
        return 0;
    }
#endif
    if (window) recordWindow(window);
    else record("say\t%s\twindow\tpart of the screen", ranAt());
    return 0;
}

#ifdef PICTURES
/* 0x602D60 heroWindowManager::DoDialogDraw(window, handler, draw, fade): the list of scenarios. */
static int WINAPI onDialogDraw(void* original, void* manager, char* window, Answerer handler, void* draw, int fade)
{
    (void)fade;
    recordWindow(window);
    beginWindow(window, handler);
    silent[top - modals] = 1;
#ifdef PLAYERMENU
    if (!saved[0] && I32(window) == 0x641CBC) beforeMap();   /* TSingleSelectionWindow */
#endif
    FN(int (THISC*)(void*, void*, Answerer, void*, int), original)(manager, window, scriptWindow, draw, 0);
    endWindow();
    return 0;
}

/* 0x495C50 combatManager::CycleCombatScreen() moves whoever stands and waits. */
static void WINAPI onCycle(void* original, void* combat) { (void)original; (void)combat; }
#endif

/* timeGetTime(). Every look at the clock moves it on, so nothing that waits
 * for a time to pass takes long. */
static DWORD WINAPI onClock(void)
{
    static volatile LONG skipped;
#ifdef MENUCLOCK
    /* Polls must not advance timed menu animations. Keep elapsed time
     * and any offset already accumulated before opening New Game. */
    return GetTickCount() + InterlockedExchangeAdd(&skipped, timingMenu ? 0 : 16);
#else
    return GetTickCount() + InterlockedExchangeAdd(&skipped, 16);
#endif
}

/* ----- battles ---------------------------------------------------------- */

#define COMBAT PTR(0x699420)
#define STACK(side, slot) (COMBAT + 0x54CC + ((side) * 21 + (slot)) * 0x548)

/* A line for each obstacle that is new or changed: combatManager::Obstacles, 24 bytes each. */
static void obstacles(int first)
{
    static char last[200][100];
    static int count;
    char* begin = PTR(COMBAT + 0x13D5C);
    int i, now = begin ? (PTR(COMBAT + 0x13D60) - begin) / 24 : 0;
    if (first) { memset(last, 0, sizeof(last)); count = 0; }
    if (now > 200) fail("%d obstacles", now);
    if (now < count) record("battle\tobstacles\t%d", now);
    count = now;
    for (i = 0; i < now; ++i) {
        unsigned char* o = (unsigned char*)begin + i * 24;
        char line[100];
        snprintf(line, sizeof(line), "picture=%s hex=%d owner=%d visible=%d damage=%d duration=%d",
                 PTR(PTR(o + 4) + 16), o[8], (signed char)o[9], o[10], I32(o + 12), I32(o + 16));
        _strlwr(line);
        if (strcmp(line, last[i])) {
            record("battle\tobstacle %d\t%s", i, line);
            strcpy(last[i], line);
        }
    }
}

/* A line for each stack that changed since the last time. */
static void stacks(int first)
{
    static char last[2][21][1500];
    int side, slot, i;
    if (first) memset(last, 0, sizeof(last));
    obstacles(first);
    for (side = 0; side < 2; ++side)
        for (slot = 0; slot < I32(COMBAT + 0x54BC + side * 4) && slot < 21; ++slot) {
            char* s = STACK(side, slot);
            char line[1500];
            int n = sprintf(line, "type=%d hex=%d count=%d lost=%d flags=%08x hp=%d speed=%d attack=%d defense=%d "
                            "damage=%d-%d shots=%d casts=%d morale=%d luck=%d retaliations=%d effects=",
                            I32(s + 0x34), I32(s + 0x38), I32(s + 0x4C), I32(s + 0x58), I32(s + 0x84),
                            I32(s + 0xC0), I32(s + 0xC4), I32(s + 0xC8), I32(s + 0xCC), I32(s + 0xD0),
                            I32(s + 0xD4), I32(s + 0xD8), I32(s + 0xDC), I32(s + 0x4E8), I32(s + 0x4EC),
                            I32(s + 0x454));
            for (i = 0; i < 81; ++i)
                if (I32(s + 0x198 + i * 4))
                    n += sprintf(line + n, "%d:%d:%d,", i, I32(s + 0x198 + i * 4), I32(s + 0x2DC + i * 4));
            if (strcmp(line, last[side][slot])) {
                record("battle\tstack %d.%d\t%s", side, slot, line);
                clearSeen();
                strcpy(last[side][slot], line);
            }
        }
}

/* 0x4786B0 combatManager::ProcessNextAction(message, automatic). The scripts of
 * "OnBeforeBattleAction" ran before it: the action is as they left it, and what
 * they did stands before its line. The port's side does the same. */
static int WINAPI onAction(void* original, char* combat, void* message, int automatic)
{
    patience = allowance;
    stacks(0);
    record("battle\taction\t%d.%d does %d %d at %d %d", I32(combat + 0x132B8), I32(combat + 0x132BC),
           I32(combat + 0x3C), I32(combat + 0x40), I32(combat + 0x44), I32(combat + 0x48));
    clearSeen();
    return FN(int (THISC*)(void*, void*, int), original)(combat, message, automatic);
}

/* 0x4729D0 TCombatWindow::combat_message(text, keep, priority): the lines at the
 * bottom of the battle, and with keep = 0 the hints below the pointer. */
static void WINAPI onLog(void* original, void* window, const char* text, int keep, int priority)
{
    if ((keep & 255) || pointing)
        record("log\t%s\t%s\t%s", ranAt(), (keep & 255) ? "log" : "hint", field(text));
    FN(void (THISC*)(void*, const char*, int, int), original)(window, text, keep, priority);
}

/* 0x553C40 CChatManager::AddChat(this, format, ...): the lines at the bottom of
 * the adventure map, such as those of "!!IF:L". */
static void WINAPI onChat(void* original, void* chat, const char* format, int a, int b, int c, int d)
{
    char text[4096];
    snprintf(text, sizeof(text), format, a, b, c, d);
    record("log\t%s\tnote\t%s", ranAt(), field(text));
    FN(void (__cdecl*)(void*, const char*, const char*), original)(chat, "%s", text);
}

static struct { int part, keys; } battleClicks[32];
static int battleClickCount;
#ifdef TACTICS
static int placementClicks;
#endif

static int combatMain(int id, int x, int y, int part, int keys, int what)
{
    int message[8] = {id, what, part, keys, x, y, 0, 0};
    return FN(int (THISC*)(void*, void*), I32(PTR(COMBAT) + 8))(COMBAT, message);
}

/* Clicks by the player, each at the next turn of a stack of the player's: hexes
 * from 0 to 186, the heroes 252 and 253, or other parts of the window. */
static int clickBattle(void)
{
    int i, turns, x, y, count = battleClickCount;
#ifdef TACTICS
    int placement = placementClicks;
    placementClicks = 0;
#endif
    battleClickCount = 0;
    for (i = 0; i < count; ++i) {
        int ended = 0;
        int part = battleClicks[i].part, keys = battleClicks[i].keys, low = 800, high = 0, top = 600, bottom = 0;
#ifdef TACTICS
        if (i < placement) {
            /* combatManager::InPlacementPhase and giNextAction. A regular
             * turn must never consume a pending placement click. */
            for (turns = 0; COMBAT[0x13D68] &&
                 (I32(COMBAT + 0x3C) || FN(char (THISC*)(void*), 0x4744D0)(COMBAT)); ++turns)
                if (combatMain(0, 0, 0, 0, 0, 0) == 2 || turns == 100000)
                    fail("the player had no placement for click %d", part);
            if (!COMBAT[0x13D68]) fail("no tactics phase for click %d", part);
        } else
#endif
        for (turns = 0; COMBAT[0x13D68] || I32(COMBAT + 0x3C) || FN(char (THISC*)(void*), 0x4744D0)(COMBAT); ++turns)
            if (combatMain(0, 0, 0, 0, 0, 0) == 2 || turns == 100000) fail("the player had no turn for click %d", part);
        if (SHOWS_WINDOWS && i && !(battleClicks[i - 1].keys & 0x200)) takeBattle();    /* what the click before did */
        if (keys & KEYBOARD) {
            if (!pressKey(part, keys, FN(int (THISC*)(void*, int*), I32(PTR(COMBAT) + 8)), COMBAT))
                continue;
            if (i + 1 < count) fail("the battle ended after click %d", i + 1);
            return 1;
        }
        record("click\t%d\t%d", part, keys);
        x = y = 0;
        hold(keys);
        if (part < 300) {
            for (y = 0; y < 556; y += 2)
                for (x = 0; x < 800; x += 2)
                    if (FN(int (THISC*)(void*, int, int), 0x464380)(COMBAT, x, y) == part) {
                        if (x < low) low = x;
                        if (x > high) high = x;
                        if (y < top) top = y;
                        if (y > bottom) bottom = y;
                    }
            if (high < low) fail("the battle has no hex %d", part);
            x = (low + high) / 2, y = (top + bottom) / 2, part = 0;
            /* inputManager::Flush(): a later move of the pointer would hide this one. */
            FN(void (THISC*)(void*), 0x4EC640)(PTR(0x699530));
            pointing = 1;
            ended = combatMain(4, x, y, 0, keys, 0) == 2;
            pointing = 0;
        }
        /* A winning attack can end the loop on mouse-down. Reentering Main
         * for the release or for autoplay would award the victory again. */
        if (!ended && (!part || !firstAction(PTR(COMBAT + 0x132FC), part, keys)))
            ended = combatMain(0x200, x, y, part, part ? widgetFlags(keys) : keys, keys & 0x200 ? 14 : 12) == 2;
        if (!ended && !(keys & 0x200))
            ended = combatMain(0x200, x, y, part, keys, part ? actionOf(PTR(COMBAT + 0x132FC), part, keys, 1) : 13) == 2;
        hold(0);
        if (ended) {
            if (i + 1 < count) fail("the battle ended after click %d", i + 1);
            return 1;
        }
    }
    return 0;
}

static int quick;               /* the command asks for a quick combat */

/* 0x462600 combatManager::Open(). ERA_SystemOptionsExtension puts its own
 * option into gConfig.QuickCombat before each battle. */
static int WINAPI onCombatOpen(void* original, void* self, int priority)
{
    if (quick) I32(0x6987CC) = 1;
    return FN(int (THISC*)(void*, int), original)(self, priority);
}

/* The main loop of a battle: the computer plays both sides. A window that
 * brings its own loop, such as that for recruits, closes at once. */
static int fight(void* original, void* executive)
{
    char* manager = PTR((char*)executive + 4);              /* tailManager */
    int result, before = battleDepth;
    if (isScreen(manager) && (clickCount || SHOWS_WINDOWS)) {
        clickScreen(manager);
        return 0;
    }
    if (manager != COMBAT) {
        record("say\t%s\twindow\t%x", ranAt(), I32(manager));
        return 0;
    }
    record("battle\tbegin\t");
    stacks(1);
    if (SHOWS_WINDOWS) takeBattle();
#ifdef RECORD_PLAY
    if (playing && playBattle()) result = 0;    /* the player's last action won the battle */
    else
#endif
    if (clickBattle()) result = 0;
    else {
        I32(COMBAT + 0x132C4) = 1;      /* autoCombatOn */
        battleDepth = depth;
        result = FN(int (THISC*)(void*), original)(executive);
    }
    battleDepth = before;
    stacks(0);
    record("battle\tend\t%d", I32(COMBAT + 0x13D48));
    return result;
}

/* ----- commands -------------------------------------------------------- */

static void save(const char* name)
{
    char from[300], to[300];
    const char* output = name;
#ifdef PLAYERMENU
    name = privateSnapshot(name);
#endif
    int ok = FN(int (THISC*)(void*, const char*, int, int, int, int), 0x4BEB60)
        (THE_GAME, name, 0, 0, 1, 0) & 255;
    snprintf(from, sizeof(from), "Games\\%s", name);
    snprintf(to, sizeof(to), HERE "%s", output);
    if (!ok || !CopyFileA(from, to, FALSE)) fail("cannot save %s (%d, %lu)", name, ok, GetLastError());
}

/* The files where mods keep their settings, as they were before the first case:
 * what a case chooses in a window is not the start of the next one. */
static void copyAll(const char* from, const char* to, int replace)
{
    WIN32_FIND_DATAA found;
    char pattern[300], source[600], target[600];
    HANDLE search;
    snprintf(pattern, sizeof(pattern), "%s\\*.ini", from);
    search = FindFirstFileA(pattern, &found);
    if (search == INVALID_HANDLE_VALUE) return;
    do {
        snprintf(source, sizeof(source), "%s\\%s", from, found.cFileName);
        snprintf(target, sizeof(target), "%s\\%s", to, found.cFileName);
        if (replace ? !CopyFileA(source, target, FALSE)
                    : GetFileAttributesA(target) == INVALID_FILE_ATTRIBUTES && !DeleteFileA(source))
            fail("cannot restore %s (%lu)", source, GetLastError());
    } while (FindNextFileA(search, &found));
    FindClose(search);
}

static void keepSettings(void)
{
    if (!CreateDirectoryA("Runtime\\kept", NULL)) fail("no folder for the settings (%lu)", GetLastError());
    copyAll("Runtime", "Runtime\\kept", 1);
}

static void restoreSettings(void)
{
    copyAll("Runtime", "Runtime\\kept", 0);     /* those that are new */
    copyAll("Runtime\\kept", "Runtime", 1);
    ClearAllIniCache();
}

static char* cellAt(int at)
{
    return FN(char* (THISC*)(void*, int), 0x42ED80)(THE_GAME, at); /* game::get_cell */
}

static char* heroAt(int id)
{
    return THE_GAME + 0x21620 + 0x492 * id;
}

static void takeTurn(int player)
{
    CURRENT_PLAYER = player;                                /* giCurPlayer, gpCurPlayer, giCurPlayerBit */
    I32(0x69CCFC) = (int)(THE_GAME + 0x20AD0 + 0x168 * player);
    *(unsigned char*)0x69CD10 = 1 << player;
}

static int isHuman(int player)
{
    return THE_GAME[0x20AD0 + 0x168 * player + 0xE2];
}

/* advManager::DoAIEvent() in the turn of the hero's owner, with the hero on the move
 * and so off the map, as philAI does it. */
static void aiVisit(int id, int at)
{
    int before = CURRENT_PLAYER, owner = heroAt(id)[0x22], timer = GetAssocVarIntValue("timerOwner");
    int ai = GetAssocVarIntValue("timerIsAi"), human = GetAssocVarIntValue("timerIsHuman");
    char mobile = ADV_MANAGER[0x20C];                       /* bCurHeroMobile */
    if (owner < 0) fail("hero %d has no player", id);
    FN(void (THISC*)(void*, int, int), 0x4175E0)(ADV_MANAGER, 0, 0);        /* DemobilizeCurrHero */
    takeTurn(owner);
    /* OnEveryDay sets these together (9999 era - stdlib.erm, 231 and 247-249).
     * The monolith charges by timerIsAi and asks the visitor separately. */
    SetAssocVarIntValue("timerOwner", owner);
    SetAssocVarIntValue("timerIsAi", !isHuman(owner));
    SetAssocVarIntValue("timerIsHuman", isHuman(owner));
    I32(THE_GAME + 0x20AD0 + 0x168 * owner + 4) = id;       /* currHero */
    FN(void (THISC*)(void*, int, int, int), 0x417540)(ADV_MANAGER, 1, 0, 0); /* MobilizeCurrHero */
    FN(void (THISC*)(void*, void*, void*, int), 0x4AC990)(ADV_MANAGER, cellAt(at), heroAt(id), at);
    FN(void (THISC*)(void*, int, int), 0x4175E0)(ADV_MANAGER, 0, 0);
    takeTurn(before);
    SetAssocVarIntValue("timerOwner", timer);
    SetAssocVarIntValue("timerIsAi", ai);
    SetAssocVarIntValue("timerIsHuman", human);
    if (mobile) FN(void (THISC*)(void*, int, int, int), 0x417540)(ADV_MANAGER, 1, 0, 0);
}

/* WoG can clobber EBX, ESI and EDI in NextPlayer. Guard the calls
 * themselves here as the elapsed CPU time and the loop have to survive
 * across them, before runGuarded restores its own caller's registers. */
#define nextPlayer() FN(void (THISC*)(void*), 0x4C6CA0)(THE_GAME)
#define doAI(player) FN(void (THISC*)(void*, int), 0x526360)(PTR(0x6992DC), player)
#ifdef MAPPLACE
static __attribute__((noinline)) void advance(void)
{
    nextPlayer();
    __asm__ volatile("" ::: "ebx", "esi", "edi");
}

static __attribute__((noinline)) void playComputer(int player)
{
    doAI(player);
    __asm__ volatile("" ::: "ebx", "esi", "edi");
    record("computer\t%d", player);
}
#else
#define advance nextPlayer
#define playComputer doAI
#endif

/* A commander gets the new experience of its hero at the next look at the
 * hero's level. The port gives both at once, so the heroes of the computers,
 * which got theirs on the first day, are looked at before a case. */
static void settle(void)
{
    int i;
    for (i = 0; i < 156; ++i)
        if (heroAt(i)[0x22] >= 0 && !isHuman(heroAt(i)[0x22]))
            FN(void (THISC*)(void*), 0x4DA990)(heroAt(i));  /* CheckLevel */
}

/* Advanced Classes keeps Master and Grandmaster beside the game's Expert. */
static const char* const skillNames[28] = {
    "Pathfinding", "Archery", "Logistics", "Scouting", "Diplomacy", "Nobility", "Leadership", "Wisdom", "Mysticism",
    "Luck", "Ballistics", "Eagle Eye", "Necromancy", "Estates", "Fire Magic", "Air Magic", "Water Magic", "Earth Magic",
    "Scholar", "Tactics", "Artillery", "Learning", "Offense", "Armorer", "Intelligence", "Sorcery", "Resistance",
    "First Aid"};

static const char* rankName(int hero, int skill, int rank)
{
    static char name[64];
    snprintf(name, sizeof(name), "H3_%s_%d_Hero%d", skillNames[skill], rank - 4, hero);
    return name;
}

static void setRank(int hero, int skill, int rank)
{
    char command[64];
    SetAssocVarIntValue(rankName(hero, skill, 4), rank > 3);
    SetAssocVarIntValue(rankName(hero, skill, 5), rank > 4);
    snprintf(command, sizeof(command), "HE%d:S%d/%d", hero, skill, rank > 3 ? 3 : rank);
    ExecErmCmd(command);        /* last, as the scripts read the ranks when a skill changes */
}

/* The variables of ERM: v1..v10000, f1..f1000, w1..w200 of 156 heroes. */
/* The entrance of object number "nth", from 0, of a kind, in the map's order. */
static int object(int type, int subtype, int nth)
{
    int size = I32(THE_GAME + 0x1FC44), levels = THE_GAME[0x1FC48] ? 2 : 1, x, y, z;
    for (z = 0; z < levels; ++z)
        for (y = 0; y < size; ++y)
            for (x = 0; x < size; ++x) {
                char* cell = cellAt(point(x, y, z));
                if (*(short*)(cell + 0x1E) == type && *(short*)(cell + 0x22) == subtype
                    && cell[0xD] & 0x10 && nth-- == 0) {
                    record("object\t%d\t%d\t%d", x, y, z);
                    return point(x, y, z);
                }
            }
    fail("no such object %d/%d on the map", type, subtype);
    return 0;
}

static void companions(const char* name);

#include "../tables.h"

static unsigned tableVariable(const char* symbol, unsigned at)
{
    (void)symbol;
    return at;
}

static void variables(const char* name)
{
    char path[300];
    FILE* file;
    snprintf(path, sizeof(path), HERE "%s.erm", name);
    if (!(file = fopen(path, "wb"))) fail("cannot write %s", path);
    fwrite((void*)0x887668, 4, 10000, file);
    fwrite((void*)0x91F2E0, 1, 1000, file);
    fwrite((void*)0xA4AB10, 4, 156 * 200, file);
    fclose(file);
    companions(name);
}

/* The numbers drawn at the start for the chests of the two new types, which the
 * scripts keep at the square and "PO" reads. The nine are in the order of the
 * port's scripts wog_chest and wog_chest_ii. A plugin moves WoG's own table. */
static void chests(FILE* file)
{
    int size = I32(THE_GAME + 0x1FC44), levels = THE_GAME[0x1FC48] ? 2 : 1, x, y, z, i, before[9];
    int* v = (int*)0x887668;                                /* v1 to v9 */
    memcpy(before, v, sizeof(before));
    for (z = 0; z < levels; ++z)
        for (y = 0; y < size; ++y)
            for (x = 0; x < size; ++x) {
                const char* cell = cellAt(point(x, y, z));
                const int kind = *(short*)(cell + 0x22);
                char command[120];
                if (*(short*)(cell + 0x1E) != 101 || !(cell[0xD] & 0x10) || (kind != 1 && kind != 5)) continue;
                sprintf(command, kind == 1 ? "PO%d/%d/%d:N?v1 H?v2 S?v3 T?v4 V1/?v5 V2/?v6 V3/?v7 V0/?v8 B0/?v9"
                                           : "PO%d/%d/%d:N?v1 H?v2 V0/?v3 V1/?v4 V2/?v5 S?v6 T?v7 V3/?v8 O?v9", x, y, z);
                ExecErmCmd(command);
                if (kind == 1) v[8] = 0;                    /* it has eight */
                fprintf(file, "chest %d %d %d", x, y, z);
                for (i = 0; i < 9; ++i) fprintf(file, " %d", v[i]);
                fprintf(file, "\n");
            }
    memcpy(v, before, sizeof(before));
}

/* Option 755 names each mine by its entrance. Follow GetMineStr
 * (common.cpp) and _Mine_ (structs.h) so a hero on the mine, or a sign
 * closing it, cannot hide the stock when handing off an original save. */
static void mineStocks(FILE* file)
{
    const char *mine = PTR(THE_GAME + 0x4E38C), *end = PTR(THE_GAME + 0x4E390);
    int id;
    for (id = 0; mine < end; mine += 0x40, ++id) {
        char variable[60];
        const unsigned char* at = (const unsigned char*)mine + 0x3C;
        if (mine[1] == 100) continue;  /* lighthouse */
        sprintf(variable, "opt755_%d_%d_%d", at[0], at[1], at[2]);
        fprintf(file, "mine %d %d %d %d %d\n", id, at[0], at[1], at[2], GetAssocVarIntValue(variable));
    }
}

/* The variables and balances that ../state.tsv names, as the port's own state. */
static void keptVariables(FILE* file)
{
    char line[200];
    FILE* names = fopen(HERE "state.txt", "r");
    if (!names) fail("cannot read state.txt");
    while (fgets(line, sizeof(line), names)) {
        int field, index, start = 0, value;
        line[strcspn(line, "\r\n")] = 0;
        if (sscanf(line, "%d %d %n", &field, &index, &start) != 2 || !start) fail("state.txt: %s", line);
        if (!strcmp(line + start, "OW:R7")) {
            /* OW:R at 0x73764C reads MithrillVal[player]. Save and load
             * at 0x751482 and 0x751FF4 use these same eight signed ints.
             * Copy them without running ERM or borrowing any variables. */
            if ((unsigned)index >= 8) fail("state.txt: %s", line);
            value = ((const int*)0x027F9A00)[index];
        } else
            value = GetAssocVarIntValue(line + start);
        fprintf(file, "state %d %d %d\n", field, index, value);
    }
    fclose(names);
}

/* What WoG saves beside the game's own state and the port keeps in its own way:
 * the commanders (NPC, npc.cpp), the experience and banners of the stacks of
 * heroes and towns (CrExpo, crexpo.h), the contents of some chests, and the
 * number that many sites calculate their contents with. The game itself does not
 * save how bold a hero of a computer is (hero::aggression), it rolls that anew for
 * every hero when it loads. */
static void companions(const char* name)
{
    char path[300];
    FILE* file;
    int i, k;
    snprintf(path, sizeof(path), HERE "%s.wog", name);
    if (!(file = fopen(path, "w"))) fail("cannot write %s", path);
    for (i = 0; i < 156; ++i) {
        const int* npc = (int*)(0x28620C0 + 0x128 * i);
        const short (*worn)[8] = (void*)((char*)npc + 0x54);
        fprintf(file, "commander %d %d %d %d %d %d", i, !npc[0] ? 0 : npc[1] ? 2 : 1, npc[3], npc[71], npc[70], npc[72]);
        for (k = 0; k < 6; ++k) fprintf(file, " %d", npc[14 + k]);
        for (k = 0; k < 6; ++k) fprintf(file, " %d %d", worn[k][0], worn[k][1]);
        for (; k < 10; ++k)
            if (worn[k][0]) fail("the commander of hero %d wears a seventh artifact", i);
        fprintf(file, "\n");
    }
    for (i = 0; i < 156; ++i) {
        int bits;
        memcpy(&bits, heroAt(i) + 0x47A, 4);
        fprintf(file, "temper %d %d\n", i, bits);
    }
    for (i = 0; i < 10000; ++i) {
        const int* stack = (int*)(0x860550 + 16 * i);
        int flags = stack[2], owner = -1, slot = 0;
        const char *town = PTR(THE_GAME + 0x21614), *end = PTR(THE_GAME + 0x21618);
        if (!(flags & 1) || (!stack[0] && !(flags >> 13 & 1))) continue;
        if ((flags >> 1 & 15) == 1) {
            owner = stack[3] & 0xFFFF;
            slot = stack[3] >> 16;
        }
        else if ((flags >> 1 & 15) == 3)
            for (k = 0; town < end; town += 0x168, ++k)
                if ((stack[3] & 0x1FFFF) == ((unsigned char)town[5] | (unsigned char)town[6] << 8 | town[7] << 16)) {
                    owner = 156 + k;
                    slot = stack[3] >> 17;
                }
        if (owner >= 0)
            fprintf(file, "stack %d %d %d %d %d %d\n", owner * 7 + slot, flags >> 5 & 255, stack[1], stack[0],
                    flags >> 13 & 1 ? (flags >> 18 & 15) + 1 : 0, flags >> 13 & 1 ? (flags >> 16 & 3) + 1 : 0);
    }
    chests(file);
    mineStocks(file);
    fprintf(file, "seed %d\n", GetAssocVarIntValue("WOG_RandomSeedValue"));
    for (i = 0; i < 156; ++i)
        for (k = 0; k < 28; ++k) {
            int master = GetAssocVarIntValue(rankName(i, k, 4)), above = GetAssocVarIntValue(rankName(i, k, 5));
            if (master || above) fprintf(file, "rank %d %d %d\n", i, k, above ? 2 : 1);
        }
    keptVariables(file);
    fclose(file);
}

/* Runs a command of ERM. ERA turns the names of functions into numbers only
 * in scripts, so "FU(name):P" becomes "FU123:P" here. "HE*" is the selected hero. */
static void erm(const char* command)
{
    char text[4096], name[200];
    int id, length = 0;
    if (sscanf(command, "FU(%199[^)])%n", name, &length) == 1 && length) {
        AllocErmFunc(name, &id);
        snprintf(text, sizeof(text), "FU%d%s", id, command + length);
        command = text;
    }
    else if (!strncmp(command, "HE*:", 4)) {
        snprintf(text, sizeof(text), "HE%d%s", I32(THE_GAME + 0x20AD0 + CURRENT_PLAYER * 0x168 + 4), command + 3);
        command = text;
    }
    ExecErmCmd(command);
}

static void run(char* line)
{
    int n[14] = {0}, count;
    char* rest = strchr(line, ' ');
    if (rest) *rest++ = 0; else rest = line + strlen(line);
    count = sscanf(rest, "%d %d %d %d %d %d %d %d %d %d %d %d %d %d", n, n + 1, n + 2, n + 3, n + 4, n + 5,
                   n + 6, n + 7, n + 8, n + 9, n + 10, n + 11, n + 12, n + 13);
    if (count < 0) count = 0;
#define IS(name, arguments) (!strcmp(line, name) && (count >= (arguments) || (fail(name " needs %d numbers", arguments), 0)))
    if (IS("save", 0)) {
        save(rest);
        if (!strcmp(rest, "base.gm1")) keepSettings();
    }
    else if (IS("variables", 0)) variables(rest);
#ifdef RECORD_PLAY
    else if (IS("play", 0)) playSteps();
#endif
    else if (IS("case", 0)) rollCount = recorded = 0;
    else if (IS("roll", 0)) readRoll(rest);
    else if (IS("begin", 0)) record("flags\t%d", I32(0x793C80));   /* whose turn the scripts take it for, -1: by the player */
    else if (IS("finish", 0)) {
        endRolls();
        if (battleClickCount) fail("there was no battle to click in");
        if (nextList < listCount) fail("only %d windows of scripts opened for %d lists of clicks", nextList, listCount);
        nextList = listCount = 0;
#ifdef PICTURES
#ifdef RECRUITS
        if (nextRecruit < recruitLists) fail("only %d windows with recruits opened for %d lists of clicks", nextRecruit, recruitLists);
        nextRecruit = recruitLists = 0;
#endif
        if (ownNext < ownCount) fail("only %d windows of the game opened for %d lists of clicks", ownNext, ownCount);
        ownNext = ownCount = 0;
        *pictureName = 0;                   /* none of what prepares the next case */
#endif
    }
    else if (IS("answer", 0)) readAnswers(rest);
    /* LoadGame enters the adventure manager before the fixture grants
     * Scouting here, but after it in the port. Repeat the visibility
     * pass at 0x407544 with the skills that the save actually contains. */
    else if (IS("sight", 0))
        FN(void (THISC*)(void*), 0x4C7910)(THE_GAME);
#ifdef PICTURES
    else if (IS("pictures", 0)) {
        const short* hero;
        namePictures(rest);
        if (I32(THE_GAME + 0x20AD0 + CURRENT_PLAYER * 0x168 + 4) >= 0) {        /* the hero that is selected */
            hero = (const short*)heroAt(I32(THE_GAME + 0x20AD0 + CURRENT_PLAYER * 0x168 + 4));
            /* MobilizeCurrHero(): in the original the hero may still be an object of the map. */
            if (!ADV_MANAGER[0x20C]) FN(void (THISC*)(void*, int, int, int), 0x417540)(ADV_MANAGER, 1, 0, 0);
            ADV_MANAGER[0x1EC] = 1;                         /* cursorVisible */
            lookAt(point(hero[0], hero[1], hero[2]));
        }
        redrawMap();
    }
    else if (IS("pointer", 2)) movePointer(n[0], n[1]);
    else if (IS("picture", 0)) { redrawMap(); takePicture("map %s", rest); }
    else if (IS("view", 3)) lookAt(point(n[0], n[1], n[2]));
    else if (IS("viewobject", 3)) lookAt(object(n[0], n[1], n[2]));
#ifdef RECRUITS
    else if (IS("inrecruit", 0)) {
        if (recruitLists == 8) fail("too many windows with recruits");
        readClicks(rest);
        memcpy(recruitClicks[recruitLists], clicks, sizeof(clicks));
        recruitCounts[recruitLists++] = clickCount;
        clickCount = 0;
    }
#endif
    else if (IS("inown", 0)) {
        int at = 160 + (ownCount ? ownClicks[ownCount - 1][1] - 160 : 0);
        if (ownCount == 32) fail("too many windows");
        readClicks(rest);
        if (at + clickCount > 256) fail("too many clicks in windows");
        memcpy(windowClicks + at, clicks, clickCount * sizeof(*clicks));
        ownClicks[ownCount][0] = at;
        ownClicks[ownCount++][1] = at + clickCount;
        clickCount = 0;
    }
#endif
    else if (IS("tables", 0)) recordTables(tableVariable);
    else if (IS("seed", 1)) FN(void (THISC*)(int), 0x50C7B0)(n[0]); /* SRand */
    else if (IS("erm", 0)) erm(rest);
    else if (IS("peek", 0)) {                               /* bytes of the running game, for research */
        unsigned at = 0, size = 0, i, used = 0;
        char bytes[2048];
        sscanf(rest, "%x %u", &at, &size);
        for (i = 0; i < size && i < 512; ++i) used += sprintf(bytes + used, "%02x", ((unsigned char*)at)[i]);
        record("peek\t%x\t%s", at, bytes);
    }
    else if (IS("select", 1))                               /* advManager::SetHeroContext */
        FN(void (THISC*)(void*, int, int, int, int), 0x417A80)(ADV_MANAGER, n[0], 0, 0, 1);
    else if (IS("activehero", 1)) {
        int selected = I32(THE_GAME + 0x20AD0 + CURRENT_PLAYER * 0x168 + 4);
        /* A mobile hero is drawn at the cursor with no marker on the terrain.
         * advManager::bCurHeroMobile, type_obscuring_object::valid. */
        if (n[0] < 0 || n[0] >= 156 || selected != n[0] || !ADV_MANAGER[0x20C] || heroAt(n[0])[6])
            fail("hero %d does not have the movement cursor", n[0]);
    }
    else if (IS("visit", 3)) {                              /* advManager::DoEvent */
        int at = point(n[0], n[1], n[2]);
        FN(void (THISC*)(void*, void*, int), 0x4AA710)(ADV_MANAGER, cellAt(at), at);
    }
    else if (IS("visitobject", 3)) {
        int at = object(n[0], n[1], n[2]);
        FN(void (THISC*)(void*, void*, int), 0x4AA710)(ADV_MANAGER, cellAt(at), at);
    }
    else if (IS("settle", 0)) settle();
    else if (IS("rank", 3)) setRank(n[0], n[1], n[2]);
    else if (IS("aivisitobject", 4)) aiVisit(n[0], object(n[1], n[2], n[3]));
    else if (IS("aivisit", 4)) aiVisit(n[0], point(n[1], n[2], n[3]));
    else if (IS("key", 1))                                  /* advManager::Main */
        pressKey(n[0], keysOf(rest), FN(int (THISC*)(void*, int*), 0x408710), ADV_MANAGER);
    else if (IS("click", 3)) clickMap(0, point(n[0], n[1], n[2]), keysOf(rest));
    else if (IS("hover", 3)) hoverMap(point(n[0], n[1], n[2]), keysOf(rest));
    else if (IS("hoverobject", 3)) hoverMap(object(n[0], n[1], n[2]), keysOf(rest));
    else if (IS("clickobject", 3)) clickMap(0, object(n[0], n[1], n[2]), keysOf(rest));
    else if (IS("button", 1)) clickMap(n[0], -1, keysOf(rest));
    else if (IS("heroscreen", 1)) {                         /* HeroView() */
        readClicks(strchr(rest, ' ') ? strchr(rest, ' ') : rest + strlen(rest));
        FN(int (__fastcall*)(int, int, int, int), 0x4E1A70)(n[0], 0, 0, 0);
        if (clickCount) fail("the hero screen did not open");
    }
    else if (IS("townscreen", 1)) {                         /* town::View() */
        char *town = PTR(THE_GAME + 0x21614), *end = PTR(THE_GAME + 0x21618);
        if (!town || n[0] < 0 || n[0] >= (end - town) / 0x168)
            fail("the map has no town %d", n[0]);
        readClicks(strchr(rest, ' ') ? strchr(rest, ' ') : rest + strlen(rest));
        /* Pictures can put the visiting hero on the movement cursor.
         * Both local town commands (0x408134, 0x408173) put him back first. */
        FN(void (THISC*)(void*, int, int), 0x4175E0)(ADV_MANAGER, 0, 1);
        FN(void (THISC*)(void*, int), 0x5BE610)(town + 0x168 * n[0], 0);
        if (clickCount) fail("the town screen did not open");
    }
#ifdef TACTICS
    else if (IS("intactics", 0) || IS("inbattle", 0)) {
        int placing = !strcmp(line, "intactics");
        if (battleClickCount > (placing ? 0 : placementClicks))
            fail("expected one intactics before one inbattle");
        readClicks(rest);
        if (battleClickCount + clickCount > 32) fail("too many battle clicks");
        memcpy(battleClicks + battleClickCount, clicks, clickCount * sizeof(clicks[0]));
        battleClickCount += clickCount;
        if (placing) placementClicks = clickCount;
        clickCount = 0;
    }
#else
    else if (IS("inbattle", 0)) {
        readClicks(rest);
        memcpy(battleClicks, clicks, sizeof(clicks));
        battleClickCount = clickCount;
        clickCount = 0;
    }
#endif
    else if (IS("inwindow", 0) || IS("reply", 0)) {
        int at = listCount ? listEnds[listCount - 1] : 0;
        char okay[] = "30725";
        if (listCount == 32) fail("too many windows");
        replies[listCount].typed = !strcmp(line, "reply");
        if (replies[listCount].typed) {
            if (strlen(rest) >= sizeof(replies[0].text)) fail("reply too long");
            strcpy(replies[listCount].text, rest);
            readClicks(okay);
        } else readClicks(rest);
        if (at + clickCount > 256) fail("too many clicks in windows");
        memcpy(windowClicks + at, clicks, clickCount * sizeof(*clicks));
        listEnds[listCount++] = at + clickCount;
        clickCount = 0;
    }
    else if (IS("meet", 2)) {                               /* advManager::HeroSwap() */
        for (rest = strchr(rest, ' ') + 1; *rest && *rest != ' '; ) ++rest;
        readClicks(rest);
        FN(void (THISC*)(void*, void*, void*), 0x4AAA60)(ADV_MANAGER, heroAt(n[0]), heroAt(n[1]));
        if (clickCount) fail("the heroes did not meet");
    }
    else if (IS("experience", 2)) {                         /* hero::GiveExperience */
        FN(int (THISC*)(void*, int, int, int), 0x4E3620)(heroAt(n[0]), n[1], 1, 1);
    }
    else if (IS("date", 3)) {
        short* today = (short*)(THE_GAME + 0x1F63E);        /* day, week, month */
        today[0] = n[2], today[1] = n[1], today[2] = n[0];
    }
    else if (IS("morale", 2)) heroAt(n[0])[0x11A] = n[1];   /* its bonuses until the next battle */
    else if (IS("luck", 2)) heroAt(n[0])[0x11B] = n[1];
    else if (IS("battle", 2) || IS("quickbattle", 2)) {     /* a fight against neutral stacks */
        /* WoG has changed the calls of advManager::DoCombat, not the function:
         * this one is in CombatMonsterEvent. */
        int combat = 0x4AC5EF + I32(0x4AC5EB), army[14], i;
        char* hero = heroAt(I32(THE_GAME + 0x20AD0 + CURRENT_PLAYER * 0x168 + 4));
        for (i = 0; i < 7; ++i) {
            army[i] = i * 2 + 1 < count ? n[i * 2] : -1;
            army[i + 7] = i * 2 + 1 < count ? n[i * 2 + 1] : 0;
        }
        I32(0x6987CC) = quick = *line == 'q';               /* gConfig.QuickCombat */
        FN(int (THISC*)(void*, int, void*, void*, int, void*, void*, void*, int, int, int), combat)
            (ADV_MANAGER, point(*(short*)hero, *(short*)(hero + 2), *(short*)(hero + 4)), hero, hero + 0x91,
             -1, NULL, NULL, army, -1, 1, 0);
        I32(0x6987CC) = quick = 0;
        record("combat\t%x", combat);
    }
    else if (IS("endturn", 0)) {                            /* game::NextPlayer; computers do nothing */
        do advance(); while (!isHuman(CURRENT_PLAYER));
    }
    else if (IS("computers", 0)) {                          /* the turns of the computers, as advManager::Main() */
        LONG before = used();
#ifdef MAPPLACE
        record("cells\t%d", I32(THE_GAME + 0x1FC40));       /* worldMap.cellData: a pile of Mithril is worth its place */
#endif
        patience = allowance = 300000;
        advance();
        while (!isHuman(CURRENT_PLAYER)) {
            playComputer(CURRENT_PLAYER); /* philAI::DoAI */
            advance();
        }
        record("played\t%ld", used() - before);
    }
    else fail("unknown command %s", line);
#undef IS
}

/* Some functions with hooks of WoG, such as NextPlayer(), do not keep the
 * registers that a function has to: they are saved here. */
static __attribute__((noinline)) void runGuarded(char* line)
{
    run(line);
    __asm__ volatile("" ::: "ebx", "esi", "edi");
}

#ifdef RECORD_PLAY
#include "record_play.h"
#endif

/* 0x4B0BA0 executive::MainLoop(). ERA wraps the outermost one: the game is
 * entered and left with it, and ERM is off outside. So the commands run in the
 * place of the map's first look for messages, and a battle is a loop inside. */
static int busy;                /* a command runs */
static void* executive;

static int WINAPI onMainLoop(void* original, void* self)
{
    executive = self;
    return busy ? fight(original, self) : FN(int (THISC*)(void*), original)(self);
}

/* Returns whether the map stays open. */
static __attribute__((used)) int __cdecl onFirstMessage(void)
{
    static FILE* commands;
    char line[4096];
    if (busy) {
        FN(void (*)(void), 0x4F8640)();                     /* Process1WindowsMessage */
        return 1;
    }
    record("turn\t%lu", GetTickCount() - started);
    if (!commands && !(commands = fopen(HERE "commands.txt", "r"))) fail("no commands");
    while (fgets(line, sizeof(line), commands)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!line[0] || line[0] == '#') continue;
        record("run\t%lu\t%s", GetTickCount() - started, field(line));
        clearSeen();
        askedCount = 0;
        gameRan = 1;
        patience = allowance = 30000;
#if defined(ORACLE_HOTSEAT) && defined(RESTART)
        if (!strcmp(line, "restart")) {
            /* A restarted map recompiles its scripts in the same process.
             * The new instructions may reuse addresses from the old map.
             * A restart does not always send OnBeforeScriptsReload. */
            forgetLines(NULL);
            hotseatRestart = 1;
            GAME_COMMAND = 0x6B;    /* TMainMenu::RESTART_ID */
            return 0;
        }
#endif
#ifdef PLAYERMENU
        if (!strncmp(line, "loadmenu ", 9)) {
            strcpy(saved, line + 9);
            dateMenuSave(saved);
            menuLoad = 1;
            GAME_COMMAND = 0x66;
            return 0;
        }
#endif
        if (!strncmp(line, "load ", 5)) {
            /* Leave the map as the game's own menu does, and come back. */
            strcpy(saved, line + 5);
            restoreSettings();
            GAME_COMMAND = 0x66;
            return 0;
        }
        busy = 1;
        I32((char*)executive + 8) = (int)ADV_MANAGER;       /* currentManager, as while it handles a click */
        runGuarded(line);
        busy = 0;
    }
    quit(0);
    return 0;
}

/* Called at 0x4B0BDD. Without a map to stay open for, it returns to the end
 * of the loop. */
__asm__(".globl _firstMessage\n_firstMessage:\n"
        "    call _onFirstMessage\n"
        "    test %eax, %eax\n"
        "    jnz 1f\n"
        "    movl $0x4B0C8E, (%esp)\n"
        "1:  ret\n");
extern void firstMessage(void);

/* ----- a command that never ends ---------------------------------------- */

static HANDLE mainThread;

/* The 16-bit picture the window manager draws into, as a Windows bitmap. */
static void screenshot(void)
{
    char* picture = WINDOW_MANAGER ? PTR(WINDOW_MANAGER + 0x40) : NULL;
    BITMAPFILEHEADER file = {0x4D42, 0, 0, 0, sizeof(file) + sizeof(BITMAPINFOHEADER) + 12};
    BITMAPINFOHEADER info = {sizeof(info), 0, 0, 1, 16, BI_BITFIELDS, 0, 0, 0, 0, 0};
    DWORD masks[3] = {0xF800, 0x7E0, 0x1F};
    FILE* out;
    int row;
    if (!picture || !(out = fopen(HERE "screen.bmp", "wb"))) return;
    info.biWidth = I32(picture + 0x24);
    info.biHeight = -I32(picture + 0x28);
    fwrite(&file, sizeof(file), 1, out);
    fwrite(&info, sizeof(info), 1, out);
    fwrite(masks, sizeof(masks), 1, out);
    for (row = 0; row < I32(picture + 0x28); ++row)
        fwrite(PTR(picture + 0x30) + row * I32(picture + 0x2C), 2, info.biWidth, out);
    file.bfSize = ftell(out);
    fseek(out, 0, SEEK_SET);
    fwrite(&file, sizeof(file), 1, out);
    fclose(out);
}

/* Milliseconds of processor time this process has used. */
static LONG used(void)
{
    FILETIME start, end, system, user;
    GetProcessTimes(GetCurrentProcess(), &start, &end, &system, &user);
    return (system.dwLowDateTime + (unsigned long long)system.dwHighDateTime * 4294967296ULL
        + user.dwLowDateTime + (unsigned long long)user.dwHighDateTime * 4294967296ULL) / 10000;
}

/* Waiting counts for a tenth, so that a game that waits forever ends too. */
static DWORD WINAPI watch(LPVOID unused)
{
    CONTEXT context = {.ContextFlags = CONTEXT_CONTROL};
    int* stack;
    int i, found;
    LONG last = used(), now, spent = 0;
    (void)unused;
    while (InterlockedExchangeAdd(&patience, -spent) > 0) {
        Sleep(100);
        now = used();
        spent = now - last > 10 ? now - last : 10;
        last = now;
    }
    SuspendThread(mainThread);
    GetThreadContext(mainThread, &context);
    record("stuck\t%s\t%08lX", depth > 0 && depth < 256 ? place(running[depth - 1].at) : "", context.Eip);
    for (stack = (int*)context.Esp, i = found = 0; i < 4000 && found < 40; ++i)
        if (stack[i] > 0x401000 && stack[i] < 0x784000 && (stack[i] < 0x639000 || stack[i] > 0x701000)
            && *(unsigned char*)(stack[i] - 5) == 0xE8) {
            record("stack\t%08X", stack[i]);
            ++found;
        }
    screenshot();
    quit(4);
    return 0;
}

/* ----- setting up ------------------------------------------------------ */

/* Objects a scenario adds to its map before the scripts look at it. */
static struct { int type, subtype; } placed[64];
static int placedCount;

static int isFree(int x, int y)
{
    char* cell = cellAt(point(x, y, 0));
    return *(short*)(cell + 0x1E) == 0 && *(unsigned char*)(cell + 4) < 8 && !(cell[0xD] & 1);
}

/* Each where columns x-3 to x+1 and rows y-2 to y+1 are open land. */
static void placeObjects(void)
{
    int size = I32(THE_GAME + 0x1FC44), i, x = 0, y, dx, dy;
    for (i = 0; i < placedCount; ++i) {
        char text[100];
        for (y = 8; y < size - 8; ++y)
            for (x = 8; x < size - 8; ++x) {
                for (dy = -2; dy <= 1; ++dy)
                    for (dx = -3; dx <= 1; ++dx)
                        if (!isFree(x + dx, y + dy)) goto next;
                goto found;
            next:;
            }
        fail("no room for object %d/%d on this map", placed[i].type, placed[i].subtype);
    found:
        record("place\t%d\t%d\t%d\t%d", placed[i].type, placed[i].subtype, x, y);
        sprintf(text, "UN:I%d/%d/0/%d/%d/%d/%d/-1/0", x, y, placed[i].type, placed[i].subtype,
                placed[i].type, placed[i].subtype);
        ExecErmCmd(text);
    }
}

/* 0x40F7D0 advManager::CompleteDraw(update). The map has no screen yet when
 * objects are placed, but "!!UN:I" draws it. */
static int placing;

static int WINAPI onDraw(void* original, void* manager, int update)
{
    return placing ? 0 : FN(int (THISC*)(void*, int), original)(manager, update);
}

/* 0x4C0980 game::RandomizeEvents() fills the objects of a map just read. */
static int WINAPI onRandomizeEvents(void* original, void* game)
{
    placing = 1;
    placeObjects();
    placing = 0;
    return FN(int (THISC*)(void*), original)(game);
}

static void WINAPI afterWoG(Event* event)
{
    (void)event;
    splice(0x50C7C0, onRandom, FASTCALL_, 2);
    splice(0x50C7B0, onSeed, FASTCALL_, 1);
    splice(0x61842C, onRand, CDECL_, 0);
    hookPrivateRandom();
    hookSequentialRandom();
    splice((int)RandomRangeWithFreeParam, onOwnRandom, STDCALL_, 3);
    hookApartRandom();
    splice(0x4FBD70, onMainMenu, THISCALL_, 1);
    splice(0x4D5B20, onGameType, THISCALL_, 1);
    splice(0x4F0CA0, onLoadWindow, CDECL_, 0);
    splice(0x4F0B20, onScenarioWindow, CDECL_, 0);
    splice(0x772FED, onCheckBoxes, CDECL_, 4);
    splice(0x5FFA20, onModal, THISCALL_, 2);
    splice(0x602AE0, onDialog, THISCALL_, 4);
    splice(0x603000, onQuickView, THISCALL_, 2);
#ifdef PICTURES
    if (memcmp((void*)0x4F7020, "\x55\x8B\xEC\x6A\xFF", 5)) fail("another plugin has changed the dialogs");
    if (*startPictures) namePictures(startPictures);
    if (showsWindows) {
        splice(0x602D60, onDialogDraw, THISCALL_, 5);
        splice(0x40F350, onAdventureRedraw, THISCALL_, 6);
        splice(0x495C50, onCycle, THISCALL_, 1);
    }
#endif
    replace(0x4F7020, JUMP, onDialogInfo);
    splice(0x4B0BA0, onMainLoop, THISCALL_, 1);
    replace(0x4B0BDD, CALL, firstMessage);
    splice(0x741DF0, onCommand, CDECL_, 3);
    splice(0x74C816, onEvent, CDECL_, 0);
    splice(0x4C0980, onRandomizeEvents, THISCALL_, 1);
    replace((int)GetProcAddress(GetModuleHandleA("user32.dll"), "MessageBoxA"), JUMP, onMessageBox);
    replace((int)GetProcAddress(GetModuleHandleA("winmm.dll"), "timeGetTime"), JUMP, onClock);
    splice(0x462600, onCombatOpen, THISCALL_, 2);
    splice(0x4786B0, onAction, THISCALL_, 3);
    splice(0x4729D0, onLog, THISCALL_, 4);
    splice(0x553C40, onChat, CDECL_, 6);
    splice(0x40F7D0, onDraw, THISCALL_, 2);
    record("hooks\t%lu", GetTickCount() - started);
    fflush(records);
}

static void WINAPI trace(Event* event)
{
    record("event\t%lu\t%s", GetTickCount() - started, event->name);
    fflush(records);
}

#ifdef LASTWALLPAPER
/* RandomSkin's first slot is both a possible choice and the resource
 * key. Seed the private Delphi generator before the plugin chooses so
 * the five indices are 19, 13, 34, 16, 3. Only nonzero slots point at
 * the last picture in each group. Check the first five draws as well. */
static void WINAPI wallpaperFixture(Event* event)
{
    char* plugin = (char*)GetModuleHandleA("randomskin.era");
    if (!plugin || memcmp(plugin + 0x2e74, "\x53\x31\xdb\x69\x93", 5)
        || PTR(plugin + 0x2e79) != plugin + 0x14008 || I32(plugin + 0x2e7d) != 0x08088405)
        fail("unexpected RandomSkin generator");
    if (!strcmp(event->name, "OnAfterCreateWindow")) {
        if ((unsigned)I32(plugin + 0x14008) != 0xe60911e5u)
            fail("RandomSkin did not draw all five wallpapers");
    } else {
        I32(plugin + 0x14008) = 0x12345678;
    }
}
#endif

static void settings(void)
{
    char line[600];
    FILE* file = fopen(HERE "settings.txt", "r");
    if (!file) return;
    while (fgets(line, sizeof(line), file)) {
        char* value = strchr(line, ' ');
        line[strcspn(line, "\r\n")] = 0;
        if (!value) continue;
        *value++ = 0;
        if (!strcmp(line, "scenario")) strcpy(scenario, value);
        else if (!strcmp(line, "difficulty")) difficulty = atoi(value);
        else if (!strcmp(line, "option") && optionCount < 1000
                 && sscanf(value, "%d %d", &options[optionCount].number, &options[optionCount].value) == 2)
            ++optionCount;
        else if (!strcmp(line, "place") && placedCount < 64
                 && sscanf(value, "%d/%d", &placed[placedCount].type, &placed[placedCount].subtype) == 2)
            ++placedCount;
        else if (!strcmp(line, "setup") && firstCount < 64) first[firstCount++] = _strdup(value);
        else if (!strcmp(line, "answer")) readAnswers(value);
        else if (!strcmp(line, "seed")) seed = atoi(value);
        else if (!strcmp(line, "human")) humanPlayer = atoi(value);
#ifdef ORACLE_HOTSEAT
        else if (!strcmp(line, "seats")) seatCount = atoi(value);
#endif
        else if (!strcmp(line, "random")) randomMap = atoi(value);
        else if (!strcmp(line, "released")) released = atoi(value);
#ifdef PICTURES
        else if (!strcmp(line, "pictures")) strcpy(startPictures, value);
        else if (!strcmp(line, "selection")) selectionDraw = atoi(value);
        else if (!strcmp(line, "loading")) showsLoading = atoi(value);
        else if (!strcmp(line, "garrisons") && value[0] >= '1' && value[0] <= '3' && !value[1])
            garrisonDensity[0] = value[0];
        else if (!strcmp(line, "menu")) run(value);
#endif
    }
    fclose(file);
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    static const char* const events[] = {
        "OnAfterVfsInit", "OnBeforeWoG", "OnAfterWoG", "OnAfterStructRelocations", "OnAfterCreateWindow",
        "OnBeforeErm", "OnBeforeErmInstructions", "OnAfterErmInstructions", "OnGameEnter"
    };
    HMODULE dll;
    unsigned i;
    (void)instance; (void)reserved;
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    started = GetTickCount();
    records = fopen(HERE "records.txt", "wb");
    if (!records) return FALSE;
    setvbuf(records, NULL, _IOFBF, 1 << 20);
    dll = GetModuleHandleA("era.dll");
#define IMPORT(name) if (!(*(FARPROC*)&name = GetProcAddress(dll, #name))) fail("era.dll has no " #name)
    IMPORT(CreatePlugin);
    IMPORT(RegisterHandler);
    IMPORT(Splice);
    IMPORT(ExecErmCmd);
    IMPORT(FireErmEvent);
    IMPORT(GetArgXVars);
    IMPORT(AllocErmFunc);
    IMPORT(GetAssocVarIntValue);
    IMPORT(SetAssocVarIntValue);
    IMPORT(GetButtonID);
    IMPORT(RandomRangeWithFreeParam);
    IMPORT(ClearAllIniCache);
#ifdef PICTURES
    IMPORT(WriteStrToIni);
    IMPORT(SaveIni);
#endif
    era = (char*)FireErmEvent - 0xA4FFC;
    self = CreatePlugin("oracle.era");
    settings();
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &mainThread,
                    0, FALSE, DUPLICATE_SAME_ACCESS);
    CloseHandle(CreateThread(NULL, 0, watch, NULL, 0, NULL));
    for (i = 0; i < sizeof(events) / sizeof(events[0]); ++i)
        RegisterHandler(trace, events[i]);
    RegisterHandler(afterWoG, "OnAfterWoG");
#ifdef LASTWALLPAPER
    RegisterHandler(wallpaperFixture, "OnBeforeWoG");
    RegisterHandler(wallpaperFixture, "OnBeforeErm");
    RegisterHandler(wallpaperFixture, "OnBeforeLoadGame");
    RegisterHandler(wallpaperFixture, "OnAfterCreateWindow");
#endif
    RegisterHandler((Handler)forgetLines, "$OnEraLoadScripts");
    RegisterHandler((Handler)forgetLines, "OnBeforeScriptsReload");
    RegisterHandler((Handler)forgetLines, "OnAfterScriptsReload");
#if defined(ORACLE_HOTSEAT) && defined(RESTART)
    /* Also discard locations collected while leaving the first map. */
    RegisterHandler((Handler)forgetLines, "OnBeforeErm");
#endif
    fflush(records);
    return TRUE;
}
