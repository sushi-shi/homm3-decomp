/* Runs inside the original game (h3era.exe 2.306) as an ERA plugin and makes random maps.
 *
 * It takes the main menu's place. For each line of maps.txt it asks the game's generator for a
 * map, as the button "Begin" of the scenario window does, and writes
 *
 *     NAME.h3m      the map
 *     NAME.draws    each number of rand(), with the address of the call: two words of 32 bits
 *     records.txt   "treasure" and "prototype": what the generator chooses from, in its order
 *                   "module": where the plugins are in memory
 *                   "map": the name, the answer of the generator, the number of draws and
 *                   the milliseconds
 *
 * random_maps.py checks the port's own numbers and compares the maps. The game leaves some
 * memory unset that it reads later (see "forget" below). Here that memory is zero.
 */
#define _WIN32_WINNT 0x0501
#include <windows.h>
#include <tlhelp32.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define FAST __attribute__((fastcall))
#define THISC __attribute__((thiscall))
#define I32(address) (*(int*)(address))
#define PTR(address) (*(char**)(address))
#define HERE "Z:\\work\\out\\"

typedef void* Plugin;
typedef void (WINAPI *Handler)(void*);
enum { CDECL_ = 0, THISCALL_ = 2 };

static Plugin (WINAPI *CreatePlugin)(const char*);
static void (WINAPI *RegisterHandler)(Handler, const char*);
static void* (WINAPI *Splice)(Plugin, void*, void*, int, int, int*, void**);
static Plugin self;
static FILE* records;

static void record(const char* format, ...)
{
    va_list list;
    va_start(list, format);
    vfprintf(records, format, list);
    va_end(list);
    fputc('\n', records);
    fflush(records);
}

static void quit(int code)
{
    record("end\t%d", code);
    TerminateProcess(GetCurrentProcess(), code);
}

static void* splice(int address, void* handler, int convention, int arguments)
{
    void* applied = NULL;
    return Splice(self, (void*)address, handler, convention, arguments, NULL, &applied);
}

/* ----- a map ----------------------------------------------------------- */

/* type_map_generator, include/Editor/rmg_request.h */
typedef struct {
    unsigned char human[8];
    int towns[8];
    int width, height, levels;
    int humans, humanTeams, computers, computerTeams;
    int water, monsters, version;
} Request;

static char name[64];
static int seed, drawn;
static FILE* draws;                                     /* open while a map is made */
static FILE* choices;
static DWORD mainThread;
static volatile LONG begun;                             /* processor time at the start of the map */
enum { PATIENCE = 400000 };                             /* milliseconds of it for one map */

/* The two calls of rand in createTreasureObject, one via the prototype
 * selector at 0x5467AB, and one directly when choosing from the list. Both
 * functions keep EBP. 0x5466AF saves the zone index, 0x5466DE starts the
 * definition index, 0x54677C saves its value and 0x546982 divides by the
 * sum of weights. The prototype selector reuses the terrain argument. */
static void treasure(char* frame, int prototype)
{
    int row[8];
    if (prototype) {
        if (I32(frame + 4) != 0x5467B0)
            return;
        frame = PTR(frame);
    }
    row[0] = drawn;
    row[1] = I32(frame - 0x34);
    row[2] = I32(frame + 0x0C);
    row[3] = I32(frame + 0x10);
    row[4] = (!!frame[0x18]) | (!!frame[0x1C] << 1) | (!!frame[0x20] << 2);
    row[5] = prototype ? I32(frame - 0x30) : -1;
    row[6] = prototype ? I32(frame - 0x38) : 0;
    row[7] = I32(frame - 0x14);
    fwrite(row, sizeof(row), 1, choices);
}

/* 0x61842C rand() */
static int WINAPI onRand(int (__cdecl *original)(void))
{
    int numbers[2];
    numbers[0] = (int)__builtin_return_address(0);
    numbers[1] = original();
    if (draws && GetCurrentThreadId() == mainThread) {
        if (numbers[0] == 0x546649 || numbers[0] == 0x54697E)
            treasure(PTR(__builtin_frame_address(0)), numbers[0] == 0x546649);
        fwrite(numbers, sizeof(numbers), 1, draws);
        ++drawn;
    }
    return numbers[1];
}

/* The constructor calls time(&m_randomSeed) at 0x536630. Set the
 * clock there so that both srand and the map description see the seed. */
static long WINAPI onClock(long (__cdecl *original)(long*), long* value)
{
    /* The splicer may supply a return stub. Limit the fixed clock to the
     * request on this thread, and preserve the time(NULL) timers. */
    if (!draws || !value || GetCurrentThreadId() != mainThread)
        return original(value);
    *value = seed;
    return seed;
}

static int seedings;
static void WINAPI onSeed(void (__cdecl *original)(int), int given)
{
    if (draws && (given != seed || ++seedings != 1)) {
        record("fail\t%s: unexpected seed %d, expected %d once", name, given, seed);
        quit(3);
    }
    original(given);
}

/* 0x617492 operator new(size). The town flags of the zones that the generator adds in the
 * water are never set, and it draws a number for a zone with a flag. */
static void* WINAPI onNew(void* (__cdecl *original)(size_t), size_t size)
{
    void* memory = original(size);
    if (draws && memory) memset(memory, 0, size);
    return memory;
}

/* 0x532EB0 type_map_zone::type_map_zone(slot): the same for the zone that create_zones() uses
 * to look for a place. It is on the stack and has no number. */
static void* WINAPI forgetSlot(void* (THISC *original)(void*, char*), void* zone, char* slot)
{
    if (I32(slot) == -1) memset(slot + 0x41, 0, 9);     /* m_allowedTowns */
    return original(zone, slot);
}

/* 0x538000 type_random_map_generator::type_random_map_generator(...), on the stack too. The
 * color of the first Keymaster's Tent is never set. */
typedef void* (THISC *Constructor)(void*, int, int, int, int, int, int, int, int, int, void*, int);

static void* WINAPI forgetGenerator(Constructor original, void* maker, int width, int height, int levels, int humans,
                                    int humanTeams, int computers, int computerTeams, int water, int monsters,
                                    void* progress, int version)
{
    memset(maker, 0, 0x14E0);
    return original(maker, width, height, levels, humans, humanTeams, computers, computerTeams, water, monsters,
                    progress, version);
}

/* What the generator chooses from: treasures at 0x10F0, and at 0x34 the pictures of each type of
 * object, all as vectors of pointers. */
static void recordChoice(char* maker)
{
    char** at;
    int type;
    for (at = (char**)I32(maker + 0x10F4); at != (char**)I32(maker + 0x10F8); ++at)
        record("treasure\t%d\t%d\t%d\t%d", I32(*at + 4), I32(*at + 8), I32(*at + 12), I32(*at + 16));
    for (type = 0; type < 232; ++type)
        for (at = (char**)I32(maker + 0x38 + type * 16); at != (char**)I32(maker + 0x3C + type * 16); ++at) {
            const int* object = (const int*)PTR(*at);   /* TObjectType, include/Editor/objecttype.h */
            record("prototype\t%d\t%d\t%x\t%x\t%x\t%x\t%x\t%x\t%d\t%d", type, object[8], object[1], object[2] & 0xFFFF,
                   object[3], object[4] & 0xFFFF, object[5], object[6], object[9], *(unsigned char*)(object + 10));
        }
}

/* 0x549E20 bool type_random_map_generator::make_map() */
static int WINAPI onMake(int (THISC *original)(void*), char* maker)
{
    static int known;
    if (!known++) recordChoice(maker);
    return original(maker);
}

static void recordModules(void)
{
    MODULEENTRY32 module = {.dwSize = sizeof(module)};
    HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, 0);
    int more = Module32First(all, &module);
    for (; more; more = Module32Next(all, &module))
        record("module\t%s\t%u\t%u", CharLowerA(module.szModule), (unsigned)module.modBaseAddr,
               (unsigned)module.modBaseSize);
    CloseHandle(all);
}

static LONG used(void)
{
    FILETIME start, end, system, user;
    GetProcessTimes(GetCurrentProcess(), &start, &end, &system, &user);
    return (system.dwLowDateTime + (unsigned long long)system.dwHighDateTime * 4294967296ULL
        + user.dwLowDateTime + (unsigned long long)user.dwHighDateTime * 4294967296ULL) / 10000;
}

/* Ends a map that never ends. The line "busy" tells sandbox.py that a large one goes on. */
static DWORD WINAPI watch(LPVOID unused)
{
    int last = 0, i;
    (void)unused;
    for (i = 1; used() - begun < PATIENCE; ++i) {
        Sleep(500);
        if (i % 120 == 0 && drawn != last)
            record("busy\t%s\t%d", name, last = drawn);
    }
    record("stuck\t%s\t%d", name, drawn);
    quit(4);
    return 0;
}

/* ERA can handle an access violation before the process-wide unhandled
 * filter sees it. Record the first fault during a map, leave disposition
 * to ERA and use only a missing map result as evidence it did not finish. */
static LONG observed;
static LONG WINAPI observeFault(EXCEPTION_POINTERS* info)
{
    if (GetCurrentThreadId() == mainThread && draws &&
        info->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION &&
        !InterlockedExchange(&observed, 1)) {
        fflush(draws);
        if (choices) fflush(choices);
        record("fault\t%s\t%08lX\t%08lX\t%d", name, info->ExceptionRecord->ExceptionCode,
               info->ContextRecord->Eip, drawn);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static LONG WINAPI onCrash(EXCEPTION_POINTERS* info)
{
    if (draws) fclose(draws);
    record("crash\t%s\t%08lX\t%08lX", name, info->ExceptionRecord->ExceptionCode, info->ContextRecord->Eip);
    quit(5);
    return EXCEPTION_EXECUTE_HANDLER;
}

static void makeMap(const char* line)
{
    Request request;
    char path[200];
    int size, levels, humans, humanTeams, computers, computerTeams, water, monsters, result, i;
    LONG start;
    if (sscanf(line, "%63s %d %d %d %d %d %d %d %d %d", name, &seed, &size, &levels, &humans, &humanTeams,
               &computers, &computerTeams, &water, &monsters) != 10) {
        record("fail\tcannot read %s", line);
        quit(3);
    }
    ((Request* (THISC*)(Request*, int, int, int))0x54C3F0)(&request, size, size, levels);
    request.humans = humans;
    request.humanTeams = humanTeams;
    request.computers = computers;
    request.computerTeams = computerTeams;
    request.water = water;
    request.monsters = monsters;
    request.version = 2;                                /* as for Shadow of Death */
    for (i = 0; i < humans; ++i)
        request.human[i] = i == 0;                      /* one person, in the first seat */
    snprintf(path, sizeof(path), HERE "%s.draws", name);
    observed = 0;
    draws = fopen(path, "wb");
    snprintf(path, sizeof(path), HERE "%s.pool", name);
    choices = fopen(path, "wb");
    if (!draws || !choices) quit(3);
    setvbuf(draws, NULL, _IOFBF, 1 << 16);
    SetUnhandledExceptionFilter(onCrash);
    snprintf(path, sizeof(path), HERE "%s.h3m", name);
    drawn = seedings = 0;
    record("begin\t%s", name);
    begun = start = used();
    result = ((int (THISC*)(Request*, const char*, void*))0x54C580)(&request, path, NULL);
    if (seedings != 1) {
        record("fail\t%s: no seed", name);
        quit(3);
    }
    fclose(draws);
    draws = NULL;
    fclose(choices);
    choices = NULL;
    record("map\t%s\t%d\t%d\t%ld", name, result, drawn, used() - start);
}

/* 0x4FBD70: runs the main menu. */
static int WINAPI onMainMenu(void* original, void* menu)
{
    char line[300];
    FILE* file = fopen(HERE "maps.txt", "r");
    (void)original; (void)menu;
    mainThread = GetCurrentThreadId();
    AddVectoredExceptionHandler(1, observeFault);
    recordModules();
    while (file && fgets(line, sizeof(line), file))
        makeMap(line);
    quit(0);
    return 0;
}

static int WINAPI onMessageBox(HWND owner, const char* text, const char* title, UINT type)
{
    (void)owner; (void)type;
    record("say\t%s\t%s", title ? title : "", text);
    return IDOK;
}

static void replace(char* at, void* handler)
{
    DWORD old;
    VirtualProtect(at, 5, PAGE_EXECUTE_READWRITE, &old);
    *at = (char)0xE9;
    I32(at + 1) = (char*)handler - (at + 5);
    VirtualProtect(at, 5, old, &old);
}

static void WINAPI afterWoG(void* event)
{
    (void)event;
    splice(0x61842C, onRand, CDECL_, 0);
    splice(0x619EB0, onClock, CDECL_, 1);
    splice(0x61841F, onSeed, CDECL_, 1);
    splice(0x617492, onNew, CDECL_, 1);
    splice(0x532EB0, forgetSlot, THISCALL_, 2);
    splice(0x538000, forgetGenerator, THISCALL_, 12);
    splice(0x549E20, onMake, THISCALL_, 1);
    splice(0x4FBD70, onMainMenu, THISCALL_, 1);
    replace((char*)GetProcAddress(GetModuleHandleA("user32.dll"), "MessageBoxA"), onMessageBox);
    record("hooks");
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    HMODULE era;
    (void)instance; (void)reserved;
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    records = fopen(HERE "records.txt", "ab");
    era = GetModuleHandleA("era.dll");
    if (!records || !era) return FALSE;
    *(FARPROC*)&CreatePlugin = GetProcAddress(era, "CreatePlugin");
    *(FARPROC*)&RegisterHandler = GetProcAddress(era, "RegisterHandler");
    *(FARPROC*)&Splice = GetProcAddress(era, "Splice");
    if (!CreatePlugin || !RegisterHandler || !Splice) {
        record("fail\tan unknown version of era.dll");
        return FALSE;
    }
    self = CreatePlugin("generator.era");
    begun = used();
    CloseHandle(CreateThread(NULL, 0, watch, NULL, 0, NULL));
    RegisterHandler(afterWoG, "OnAfterWoG");
    return TRUE;
}
