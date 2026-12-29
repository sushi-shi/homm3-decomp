// Runs the port the way original/oracle.c runs the original: the scenario
// starts without a menu, a list of commands takes the player's place, and
// random draws and dialogs go to records.txt.
//
// This file is linked with the objects of H3ERA.EXE into EraOracle.exe. No
// game source knows of it. A static object redirects the functions named
// below before WinMain starts, looking up their addresses in the linker map.
#pragma warning(disable: 4503) // long names of the standard containers
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#define private public
#define protected public
#include "textwdgt.h"
#include "textntry.h"
#include "button.h"
#include "textscroller.h"
#undef private
#undef protected
#include "game.h"
#include "global.h"
#include "kb.h"
#include "smackmgr.h"
#include "winmgr.h"
#include "philai.h"
#include "townmgr.h"
#include "swapmgr.h"
#include "combatwindow.h"
#include "window.h"
#include "exec.h"
#include "mainmenu.h"
#include "gametypewindow.h"
#include "campaign.h"
#include "era.h"
#include "era_choice.h"
#include "era_bonus_table.h"
#include "era_profile.h"
#include "era_language.h"
#include "era_rounds.h"
#include "era_settings.h"
#include "era_map_drag.h"
#include "era_display.h"
#include "era_health_bars.h"
#include "era_marked_spells.h"
#include "era_pixels.h"
#include "era_rematch.h"
#include "era_repairs.h"
#include "era_turns.h"
#include "inputmgr.h"
#include "wingraph.h"
#include "era_classes.h"
#include "era_landmarks.h"
#define protected public
#include "era_panels.h"
#undef protected
#include "gzfile.h"
#include "advmgr.h"
#include "adventuremapwindow.h"
#include "resourcemanager.h"
#include "army.h"
#include "cmbtmgr.h"
#include "hero.h"
#include "levelupwindow.h"
#include "message.h"
#include "struct.h"
#include "misc.h"
#include "kbwin.h"
#include "binkmanager.h"
#include "../../../state.h"
#include "../../chronicle_data.h"
#include "oracle.h"
#include <algorithm>
#include <limits.h>
#include <map>
#include <set>
#include <stdarg.h>
#include <stdio.h>
#include <string>
#include <vector>


extern const char* cRandomTavernText[RANDOM_TAVERN_RUMOUR_COUNT];       // game.cpp

namespace Oracle {

static FILE* g_records;
static DWORD g_started;
// Milliseconds of processor time left for the current command. Counting the
// time on the clock would stop good runs on a busy machine.
static volatile LONG g_patience = 40000;
static LONG g_allowance = 30000;        // the patience with one command or action of a battle
static LONG used();

// Even a looping script that keeps issuing valid commands must stop.
// A two-level 252 map has over 125,000 draws on day one. The port logs
// their full callers. Budget at most 512 bytes per expected draw, bounded
// independently of how many times the port actually asks for one.
enum { CASE_LIMIT = 24 << 20, LARGE_LIMIT = 128 << 20 };
static unsigned g_recordLimit = CASE_LIMIT;
static unsigned g_written;              // since the case began

void record(const char* format, ...)
{
    va_list list;
    va_start(list, format);
    g_written += vfprintf(g_records, format, list) + 1;
    va_end(list);
    fputc('\n', g_records);
    fflush(g_records);
    if (g_written > g_recordLimit) {
        g_written = 0;
        fail("more than %u bytes of records in one case", g_recordLimit);
    }
}

static void quit(int code)
{
    record("end\t%d\t%lu", code, GetTickCount() - g_started);
    TerminateProcess(GetCurrentProcess(), code);
}

void fail(const char* format, ...)
{
    char text[4096];
    va_list list;
    va_start(list, format);
    _vsnprintf(text, sizeof(text) - 1, format, list);
    va_end(list);
    text[sizeof(text) - 1] = 0;
    record("fail\t%s", text);
    quit(3);
}

// The pictures inside a text by their code, a number in the font: 4 and the
// digits 7 and 8, before the blanks 5 and 6 (src/ResourceManager/font.cpp).
// From 0x4000 on they are letters, which the original writes as themselves.
static std::map<std::string, std::string> g_pictures;
// Like a picture, an explicit RGB color has an index assigned at runtime.
// Record the value the game assigned so a changed color is a text difference.
static std::map<std::string, unsigned> g_rgb;

static std::string pictureCode(const char* text)
{
    return std::string(text, 1 + strspn(text + 1, "\x07\x08"));
}

static std::string pictureName(const std::string& code)
{
    enum { Letters = 0x4000 };
    char name[80];
    unsigned number = 0;
    for (unsigned i = 1; i < code.size(); ++i)
        number = number * 2 + (code[i] == 8);
    if (number >= Letters && number < Letters + 256)
        sprintf(name, "\\x%02x", number - Letters);
    else
        sprintf(name, "{~>%.60s}", g_pictures.count(code) ? g_pictures[code].c_str() : "unknown");
    return name;
}

const char* field(const char* text)
{
    static char buffers[32][16384];
    static int next;
    char* start = buffers[next++ & 31];
    char* out = start;
    if (!text)
        return "";
    for (; *text && out < start + sizeof(buffers[0]) - 80; ++text) {
        unsigned char c = *text;
        if (c == 3 && !g_rgb.empty()) {
            const std::string code = pictureCode(text).substr(0, 11);
            std::map<std::string, unsigned>::const_iterator color = g_rgb.find(code);
            if (color != g_rgb.end()) {
                out += sprintf(out, "{~%06X}", color->second);
                text += code.size() - 1;
                continue;
            }
        }
        if (c == 4) {
            const std::string code = pictureCode(text);
            out += sprintf(out, "%s", pictureName(code).c_str());
            text += code.size() - 1;
            text += strspn(text + 1, "\x05\x06");
        } else if (c == '\t') { *out++ = '\\'; *out++ = 't'; }
        else if (c == '\n') { *out++ = '\\'; *out++ = 'n'; }
        else if (c == '\\') { *out++ = '\\'; *out++ = '\\'; }
        else if (c < 32) out += sprintf(out, "\\x%02x", c);
        else *out++ = c;
    }
    *out = 0;
    return start;
}

// ----- names of functions ------------------------------------------------

typedef std::map<unsigned, std::string> Names;
static Names g_names;
static std::map<std::string, unsigned> g_addresses;
static unsigned g_code, g_codeEnd, g_stackEnd;

static void readMap()
{
    char line[2048], name[1024], section[32];
    unsigned address;
    FILE* file = fopen("EraOracle.map", "r");
    if (!file)
        fail("no EraOracle.map");
    while (fgets(line, sizeof(line), file)) {
        if (sscanf(line, " %31s %1023s %8x", section, name, &address) == 3) {
            g_names[address] = name;
            g_addresses[name] = address;
        }
    }
    fclose(file);
    const char* image = (const char*)GetModuleHandle(NULL);
    const IMAGE_NT_HEADERS* header
        = (const IMAGE_NT_HEADERS*)(image + ((const IMAGE_DOS_HEADER*)image)->e_lfanew);
    g_code = (unsigned)image + header->OptionalHeader.BaseOfCode;
    g_codeEnd = g_code + header->OptionalHeader.SizeOfCode;
    __asm {
        mov eax, fs:[4]
        mov g_stackEnd, eax
    }
}

unsigned address(const char* name)
{
    if (!g_addresses[name])
        fail("no function %s in EraOracle.map", name);
    return g_addresses[name];
}

static Names::const_iterator nameAt(unsigned at)
{
    Names::const_iterator i = g_names.upper_bound(at);
    return i == g_names.begin() ? i : --i;
}

const char* functionAt(unsigned at)
{
    return nameAt(at)->second.c_str();
}

static unsigned startOf(unsigned at)
{
    return nameAt(at)->first;
}

// Is this the return address of a call? With a function, of a call of it.
static bool returnsFrom(unsigned at, unsigned function)
{
    if (at < g_code || at >= g_codeEnd)
        return false;
    const unsigned char* code = (const unsigned char*)at;
    if (function)
        return code[-5] == 0xE8 && at + *(const int*)(code - 4) == function;
    return code[-5] == 0xE8 || code[-2] == 0xFF && (code[-1] & 0x38) == 0x10
        || code[-3] == 0xFF && (code[-2] & 0x38) == 0x10 || code[-6] == 0xFF && (code[-5] & 0x38) == 0x10;
}

// The return addresses above a slot of the stack that holds one, innermost
// first. A function with a frame keeps it in EBP. For one without, the stack
// is searched for the call that entered it:
//
//     stack -> [return into B] ... [return into A, after a call of B] ...
//
// An earlier call can have left such an address in space that is not used now,
// so one that goes on to a caller of A is taken before one that does not.
static unsigned g_dispatchOneAt;
static unsigned* g_dispatched;      // the stack slot by which Era::dispatch() returns

static bool leadsOn(unsigned* slot, int depth)
{
    if (!depth)
        return true;
    const unsigned function = startOf(*slot);
    for (unsigned* i = slot + 1; i < (unsigned*)g_stackEnd && i < slot + 2048; ++i)
        if (returnsFrom(*i, function) && leadsOn(i, depth - 1))
            return true;
    return false;
}

static std::vector<unsigned> callers(unsigned* stack, unsigned* frame)
{
    std::vector<unsigned> result(1, *stack);
    unsigned* end = (unsigned*)g_stackEnd;
    while (result.size() < 10) {
        unsigned function = startOf(result.back());
        const unsigned char* code = (const unsigned char*)function;
        unsigned* next = NULL;
        unsigned* i;
        ++stack;
        if (!strncmp(functionAt(function), "?drawNumber@Era@@", 17)) {
            // Below it is the runtime of the scripts, which is not in the map.
            next = g_dispatched;
            // An action calls a selected subscriber directly. The VM has
            // no game symbols, so continue at the C++ call to dispatchOne.
            if (!next)
                for (i = stack; i < end && i < stack + 2048; ++i)
                    if (returnsFrom(*i, g_dispatchOneAt)) {
                        next = i;
                        break;
                    }
        } else if (code[0] == 0x55 && code[1] == 0x8B && code[2] == 0xEC
            && frame >= stack && frame + 1 < end && returnsFrom(frame[1], 0)) {
            next = frame + 1;
            frame = (unsigned*)frame[0];
        }
        for (int depth = 2; depth >= 0 && !next; --depth)
            for (i = stack; !next && i < end && i < stack + 2048; ++i)
                if (returnsFrom(*i, function) && leadsOn(i, depth))
                    next = i;
        for (i = stack; !next && i < end && i < stack + 2048; ++i)
            if (returnsFrom(*i, 0) && *((unsigned char*)*i - 5) != 0xE8)
                next = i;               // through a table of virtual functions
        if (!next)
            break;
        stack = next;
        result.push_back(*stack);
    }
    return result;
}

static const char* chain(const std::vector<unsigned>& callers)
{
    static char text[2048];
    int used = 0;
    for (unsigned i = 0; i < callers.size() && i < 8; ++i)
        used += sprintf(text + used, i ? "<%.200s" : "%.200s", functionAt(callers[i]));
    return text;
}

// Puts a jump to the handler at the start of a function.
static void replace(unsigned at, void* handler)
{
    DWORD old;
    VirtualProtect((void*)at, 5, PAGE_EXECUTE_READWRITE, &old);
    *(unsigned char*)at = 0xE9;
    *(int*)(at + 1) = (char*)handler - (char*)(at + 5);
    FlushInstructionCache(GetCurrentProcess(), (void*)at, 5);
}

// The same, for a handler that calls the function: it is whole again while
// an Original exists.
class Original {
public:
    Original(unsigned at, const unsigned char (&bytes)[5]) : m_at((void*)at)
    {
        memcpy(m_jump, m_at, 5);
        memcpy(m_at, bytes, 5);
        FlushInstructionCache(GetCurrentProcess(), m_at, 5);
    }
    ~Original()
    {
        memcpy(m_at, m_jump, 5);
        FlushInstructionCache(GetCurrentProcess(), m_at, 5);
    }

private:
    void* m_at;
    unsigned char m_jump[5];
};

// Era::dispatch() asks the scripts. Where it returns to is kept for callers().
static unsigned g_dispatchAt;
static unsigned char g_dispatch[5];
static unsigned* g_entered;

typedef bool (__fastcall *Dispatch)(int event, const void* input, unsigned size, void* output, unsigned room);

static bool __fastcall dispatched(int event, const void* input, unsigned size, void* output, unsigned room)
{
    unsigned* outer = g_dispatched;
    g_dispatched = g_entered;
    bool result;
    {
        Original original(g_dispatchAt, g_dispatch);
        result = Dispatch(g_dispatchAt)(event, input, size, output, room);
    }
    g_dispatched = outer;
    return result;
}

static __declspec(naked) void onDispatch()
{
    __asm {
        mov g_entered, esp
        jmp dispatched
    }
}

// Era::scriptFailed() keeps a failure for a window over the map. Here it is a record of the case.
static void __fastcall onScriptFailed(const char* failure)
{
    record("failed\t%s", field(failure));
}

// ----- random numbers ----------------------------------------------------

// The original's draws, one queue for each function of the game that draws,
// each script and each plugin. The order between queues does not matter, and a
// mistake in one of them leaves the others in step.
struct Draw {
    int low, high, result;
    std::string where;
    unsigned at;    // among all draws of the original
    int when;       // the steps of battles recorded before
};
enum Kind { GAME, LOOKS, SCRIPT, PLUGIN };  // LOOKS: pictures and sounds, which may differ
struct Queue {
    std::vector<Draw> draws;
    unsigned next;
    Kind kind;
};
typedef std::map<std::string, Queue> Queues;
typedef std::set<std::string> NameSet;
static Queues g_queues;
static std::map<std::string, std::string> g_helpers;
typedef std::map<std::string, NameSet> Links;
static Links g_links;    // module or function of the port -> scripts it stands for
static std::map<std::string, NameSet> g_learned;  // the same, for places that matched before in this case
static bool g_feeding;
static int g_selectionDraw;     // scenario window only, before starting the game
static bool g_showsLoading;
static bool g_lastWallpaper;
static unsigned g_wallpaperDraws;
static const int g_wallpaperSizes[] = {25, 28, 41, 17, 4};
enum { WallpaperGroups = sizeof(g_wallpaperSizes) / sizeof(g_wallpaperSizes[0]) };
static std::vector<std::pair<int, int> > g_battles;     // where the original's begin and end, as in Draw::when
static unsigned g_fought;

// ?SetRandomHeroArmies@game@@QAEXW4THeroID@@_N1@Z -> game::SetRandomHeroArmies
static std::string readable(const char* symbol)
{
    std::string name(symbol + (*symbol == '?')), result;
    name.erase(name.find("@@") < name.size() ? name.find("@@") : name.size());
    for (;;) {
        unsigned at = name.rfind('@');
        std::string part = name.substr(at == std::string::npos ? 0 : at + 1);
        if (part.find("?%") == 0)       // a namespace without a name: its file
            part = "";
        result += part;
        if (at == std::string::npos)
            return result;
        if (!part.empty())
            result += "::";
        name.erase(at);
    }
}

// "??_7TRecruitWindow@@6B@" is the table of the class TRecruitWindow.
static std::string className(unsigned table)
{
    const char* symbol = functionAt(table);
    if (strncmp(symbol, "??_7", 4))
        return symbol;
    return std::string(symbol + 4, strcspn(symbol + 4, "@"));
}

// Lines of "queue<tab>kind" name the queues, "helper<tab>=function" gives a
// function of the port the queue of another, "function<tab>@script" links the
// port's rules to the scripts, "first last<tab>#" gives the steps of a battle,
// and the rest fill the queues: "low high result<tab>queue<tab>when|where".
static bool readDraws(const char* name)
{
    char line[1024];
    unsigned count = 0;
    g_queues.clear();
    g_helpers.clear();
    g_links.clear();
    g_learned.clear();
    g_battles.clear();
    g_fought = 0;
    g_recordLimit = CASE_LIMIT;
    FILE* file = fopen((std::string(HERE) + name).c_str(), "r");
    if (!file)
        return false;
    while (fgets(line, sizeof(line), file)) {
        line[strcspn(line, "\r\n")] = 0;
        char* queue = strchr(line, '\t');
        if (!queue)
            fail("bad draw %s", line);
        *queue++ = 0;
        char* where = strchr(queue, '\t');
        if (!where) {
            if (*queue == '=')
                g_helpers[line] = queue + 1;
            else if (*queue == '@')
                g_links[line].insert(queue + 1);
            else if (*queue == '#') {
                std::pair<int, int> battle;
                sscanf(line, "%d %d", &battle.first, &battle.second);
                g_battles.push_back(battle);
            } else {
                g_queues[line].next = 0;
                g_queues[line].kind = Kind(atoi(queue));
            }
            continue;
        }
        *where++ = 0;
        Draw draw;
        if (sscanf(line, "%d %d %d", &draw.low, &draw.high, &draw.result) != 3 || !g_queues.count(queue))
            fail("bad draw %s in %s", line, queue);
        draw.where = where;
        draw.when = atoi(where);
        draw.at = count++;
        g_queues[queue].draws.push_back(draw);
    }
    fclose(file);
    if (count > CASE_LIMIT / 512u)
        g_recordLimit = count > LARGE_LIMIT / 512u ? LARGE_LIMIT : 512u * count;
    return true;
}

static void missing(const std::string& queue, const Draw& draw)
{
    record("missing\t%d\t%d\t%s\t%s", draw.low, draw.high, draw.where.c_str(), queue.c_str());
}

// Ends the feeding of draws and names those the port did not make.
static void finishDraws()
{
    if (g_feeding)
        for (Queues::const_iterator i = g_queues.begin(); i != g_queues.end(); ++i)
            for (unsigned j = i->second.next; j < i->second.draws.size() && i->second.kind != LOOKS; ++j)
                missing(i->first, i->second.draws[j]);
    g_feeding = false;
}

// After a battle nobody draws what the original drew in it. Those left would
// stand before the numbers that both draw later.
static void leaveBattle()
{
    if (!g_feeding || g_fought >= g_battles.size())
        return;
    const std::pair<int, int> battle = g_battles[g_fought++];
    for (Queues::iterator i = g_queues.begin(); i != g_queues.end(); ++i) {
        Queue& queue = i->second;
        for (; queue.next < queue.draws.size() && queue.draws[queue.next].when >= battle.first
                && queue.draws[queue.next].when < battle.second; ++queue.next)
            if (queue.kind != LOOKS)
                missing(i->first, queue.draws[queue.next]);
    }
}

// Whose number a call of Random wants.
struct Caller {
    std::string game;       // the innermost function of the game with a queue
    bool helper;            // explicitly linked in original/draws.tsv
    std::string rule;       // the functions of Era on the way there, if any
    std::string place;      // the script line, if a script draws
    NameSet scripts;          // those the port's function or module stands for
};

static Caller callerOf(const std::vector<unsigned>& stack)
{
    typedef const char* (__cdecl *Place)();
    Caller result;
    result.helper = false;
    for (unsigned i = 0; i < stack.size() && result.game.empty(); ++i) {
        std::string name = readable(functionAt(stack[i]));
        std::string link = name;
        if (name == "Era::drawNumber") {
            Place place = (Place)GetProcAddress(GetModuleHandleA("EraLuau.dll"), "EraDrawPlaceV1");
            if (!place)
                fail("EraLuau.dll is older than this program. Build EraLuau first");
            result.place = place();
            link = result.place.substr(0, result.place.find('.'));
            // A library may draw for the module itself or for an original
            // helper in another script. For example WoG 47 calls WoG 78 for
            // spells. Both call Array_Shuffle, and some of its ranges also
            // fit the chest's own rolls. Use the first recorded library call.
            size_t owner = result.place.find('<');
            if (owner != std::string::npos) {
                std::string module = result.place.substr(owner + 1);
                module = module.substr(0, module.find('.'));
                if (g_links.count(module))
                    result.scripts = g_links[module];
                if (g_links.count(link)) {
                    const NameSet& scripts = g_links[link];
                    for (NameSet::const_iterator it = scripts.begin(); it != scripts.end(); ++it)
                        if (it->find(" for ") != std::string::npos)
                            result.scripts.insert(*it);
                }
                link = module;
            }
        }
        if (!name.compare(0, 5, "Era::")) {
            result.rule += name + "<";
            if (result.scripts.empty() && g_links.count(link))
                result.scripts = g_links[link];
        }
        if (g_helpers.count(name)) {
            result.game = g_helpers[name];
            result.helper = true;
        } else if (name.compare(0, 5, "Era::") && g_queues.count(name))
            result.game = name;
    }
    result.rule += result.place;
    return result;
}

// Scripts count from another base for the same choice: Random(0, 2) + 1 is
// Random(1, 3). What is made of the number shows in the state.
static bool fits(const Queue& queue, unsigned i, int low, int high)
{
    return i < queue.draws.size() && queue.draws[i].high - queue.draws[i].low == high - low
        && (queue.kind == SCRIPT || queue.draws[i].low == low);
}

// Of the queues whose next draw fits, the one the original drew from first.
static Queue* front(const NameSet* names, unsigned kinds, int low, int high, std::string* found,
                    const NameSet* except = NULL)
{
    Queue* best = NULL;
    for (Queues::iterator i = g_queues.begin(); i != g_queues.end(); ++i) {
        Queue& queue = i->second;
        if ((names ? names->count(i->first) != 0 : (kinds >> queue.kind & 1) != 0)
            && !(except && except->count(i->first)) && fits(queue, queue.next, low, high)
            && (!best || queue.draws[queue.next].at < best->draws[best->next].at)) {
            best = &queue;
            *found = i->first;
        }
    }
    return best;
}

// A match among the next few draws of a queue. Those passed over are missing in the port.
static Queue* ahead(const NameSet& names, int low, int high)
{
    enum { AHEAD = 12 };
    for (NameSet::const_iterator name = names.begin(); name != names.end(); ++name) {
        if (!g_queues.count(*name))
            continue;
        Queue& queue = g_queues[*name];
        for (unsigned i = queue.next; i < queue.next + AHEAD; ++i) {
            if (!fits(queue, i, low, high))
                continue;
            for (; queue.next < i; ++queue.next)
                if (queue.kind != LOOKS)
                    missing(*name, queue.draws[queue.next]);
            return &queue;
        }
    }
    return NULL;
}

static Queue* queueOf(const Caller& from, int low, int high)
{
    std::string found;
    NameSet game;
    if (!from.game.empty())
        game.insert(from.game);
    if (from.rule.empty()) {        // the game's own code, or what a plugin made of it
        Queue* queue = front(&game, 0, low, high, &found);
        if (!queue)
            queue = front(NULL, 1 << PLUGIN, low, high, &found);
        return queue ? queue : ahead(game, low, high);
    }
    NameSet known = from.scripts, &learned = g_learned[from.rule];
    for (NameSet::const_iterator i = learned.begin(); i != learned.end(); ++i)
        known.insert(*i);
    // A named native helper and a script may both draw from the same
    // range. Compare their heads in original order. In particular a
    // Commander choosing a skill on load (0x76983c) must not consume
    // the tie break of a later visit to a Power Stone.
    NameSet linked = known;
    if (from.helper)
        linked.insert(from.game);
    Queue* queue = front(&linked, 0, low, high, &found);
    if (!queue)                     // a rule that took over a draw of the game
        queue = front(&game, 0, low, high, &found);
    if (!queue && !from.scripts.empty())
        queue = ahead(known, low, high);
    if (!queue) {
        // A script that another rule stands for keeps its numbers for that rule,
        // but the libraries draw for all. The ledger names functions in passing.
        NameSet taken;
        for (Links::const_iterator link = g_links.begin(); link != g_links.end(); ++link)
            for (NameSet::const_iterator name = link->second.begin(); name != link->second.end(); ++name)
                if (name->find("stdlib") == std::string::npos)
                    taken.insert(*name);
        queue = front(NULL, 1 << PLUGIN | 1 << SCRIPT, low, high, &found, &taken);
        if (!queue && (from.scripts.empty() || from.place.empty()))
            queue = front(NULL, 1 << SCRIPT, low, high, &found);
        if (queue)
            learned.insert(found);
    }
    return queue ? queue : ahead(known, low, high);
}

// The numbers of the original, in its order. Without a match the draw is one
// the original does not make.
static int __cdecl draw(int low, int high, unsigned* frame, unsigned* stack)
{
    if (high == low)
        return high;
    if (high < low)
        return low;
    static unsigned own = 1;            // as rand() itself is replaced
    own = own * 214013 + 2531011;
    const unsigned span = unsigned(high) - unsigned(low);
    int result = low + int(span < 0x7fff ? (own >> 16 & 0x7fff) % (span + 1) : own >> 16 & 0x7fff);
    if (!g_feeding && g_selectionDraw && !strcmp(functionAt(*stack), "??0TSingleSelectionWindow@@QAE@H@Z")) {
        if (low != 1 || high != 100)
            fail("unexpected scenario background draw %d..%d", low, high);
        return g_selectionDraw;
    }
    if (!g_feeding)
        return result;
    const std::vector<unsigned> callers = Oracle::callers(stack, frame);
    const Caller from = callerOf(callers);
    const std::string where = (from.place.empty() ? std::string() : from.place + "<") + chain(callers);
    Queue* queue = queueOf(from, low, high);
    if (queue) {
        const Draw& match = queue->draws[queue->next++];
        result = low + match.result - match.low;
    } else if (from.game.empty() || !from.rule.empty() || g_queues[from.game].kind != LOOKS)
        record("extra\t%d\t%d\t%s\t%s", low, high, where.c_str(), from.rule.empty() ? from.game.c_str() : "rules");
    record("draw\trandom\t%d\t%d\t%d\t%s", low, high, result, where.c_str());
    return result;
}

// The game and scripts now draw from the same full-width generator.
// Keep the script entry separate to identify its caller during playback.
static unsigned g_drawNumber;

static int __cdecl onDrawNumber(int low, int high)
{
    unsigned inside = g_drawNumber + 1;
    return draw(low, high, NULL, &inside);
}

// int Era::randomApart(int low, int high), for VR:T of a script or of a rule. The
// library with the scripts is another module.
static int __cdecl onRandomApart(int low, int high)
{
    unsigned* stack = reinterpret_cast<unsigned*>(&low) - 1;
    unsigned inside = g_drawNumber + 1;
    const bool script = *stack < g_code || *stack >= g_codeEnd;
    return draw(low, high, NULL, script ? &inside : stack);
}

// The original fixture repeats one endpoint in every slot. Limit this
// override to RandomSkin so a script draw can never pass as a wallpaper.
static int __fastcall onWallpaperIndex(unsigned&, int count)
{
    const unsigned group = g_wallpaperDraws++ % WallpaperGroups;
    if (count != g_wallpaperSizes[group])
        fail("wallpaper group %u has %d slots, expected %d", group, count, g_wallpaperSizes[group]);
    return g_lastWallpaper ? count - 1 : 0;
}

// int Random(int min, int max), also linked as SRandom.
static __declspec(naked) void onRandom()
{
    __asm {
        push esp
        push ebp
        push edx
        push ecx
        call draw
        add esp, 16
        ret
    }
}

// void SRand(int seed). The numbers are the original's, so nothing is seeded.
static int g_lastSeed;
static void __fastcall onSeed(int seed)
{
    g_lastSeed = seed;
    record("seed\t%d", seed);
}

// int lastSeed(): a hero made new by option 788 starts from the seed of the battle.
static int __fastcall onLastSeed()
{
    return g_lastSeed;
}

// int rand()
static __declspec(naked) void onRand()
{
    __asm {
        push esp
        push ebp
        push 7fffh
        push 0
        call draw
        add esp, 16
        ret
    }
}

// ----- dialogs -----------------------------------------------------------

static std::vector<int> g_answers;
static unsigned g_answerNext;

// "3 Do you wish to ...": what the original's script gave as the answer of a
// list, for a case that has none of its own.
struct Usual {
    std::string title;
    int answer;
};
static std::vector<Usual> g_usual;

// The letters and digits, since the games mark colors in different ways.
static std::string plain(const char* text)
{
    std::string result;
    for (; *text && result.size() < 60; ++text)
        if (isalnum(static_cast<unsigned char>(*text)))
            result += *text;
    return result;
}

// A question that comes back for the third time in one event gets the same
// answer for ever: the case has to give another one.
static std::map<std::string, int> g_unanswered;     // since the event began

static void unanswered(const char* question, const std::string& choices)
{
    if (++g_unanswered[question + ("|" + choices)] == 3)
        fail("no answer for: %.300s", field(question));
}

static int usualAnswer(const char* question)
{
    for (unsigned i = 0; i < g_usual.size(); ++i)
        if (g_usual[i].title == plain(question))
            return g_usual[i].answer;
    return 0;
}

static void readUsual(const char* text)
{
    Usual usual;
    usual.answer = atoi(text);
    usual.title = plain(strchr(text, ' ') ? strchr(text, ' ') : "");
    g_usual.push_back(usual);
}

static void readAnswers(const char* text)
{
    g_answers.clear();
    g_usual.clear();
    g_answerNext = 0;
    for (char* end; ; text = end) {
        int value = strtol(text, &end, 0);
        if (end == text)
            return;
        g_answers.push_back(value);
    }
}

static int answer(int kind, const char* question, const std::string& choices)
{
    bool asks = kind == NORMAL_DIALOG_YESNO || kind == NORMAL_DIALOG_OK_CANCEL
        || kind == NORMAL_DIALOG_CHOOSE || kind == NORMAL_DIALOG_CHOOSE_OPTIONAL;
    if (asks && g_answerNext < g_answers.size()) {
        if (g_answers[g_answerNext] < DIALOG_RETURN_CANCEL - 1)
            fail("answer %d, of a list, to a question", g_answers[g_answerNext]);
        return g_answers[g_answerNext++];
    }
    if (asks)
        unanswered(question, choices);
    return kind == NORMAL_DIALOG_CHOOSE || kind == NORMAL_DIALOG_CHOOSE_OPTIONAL
        ? DIALOG_RETURN_CHOICE_1 : kind == NORMAL_DIALOG_YESNO ? DIALOG_RETURN_ACCEPT : DIALOG_RETURN_OK;
}

// The functions that show a dialog. The slot before the first argument on the
// stack holds the return address.
static std::string saidBy(void* argument)
{
    return chain(callers((unsigned*)argument - 1, NULL));
}

#include "pictures.h"

static void onDialogInfo(TNormalDialogInfo info)
{
    std::string icons;
    char text[600];
    for (int i = 0; i < TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT; ++i) {
        const type_dialog_icon& icon = info.icons[i];
        if (icon.m_resource == -1)
            continue;
        const bool mithril = icon.m_resource == GOLD && icon.m_spriteFrameIndex == 7;   // askPictures()
        _snprintf(text, sizeof(text), "%d:%ld:%.200s:%.200s ", mithril ? 7 : icon.m_resource, icon.m_qualifier,
                  field(icon.m_spriteName.c_str()), field(icon.m_text.c_str()));
        icons += text;
    }
    int pressed = answer(info.iMBType, info.dialog_text.c_str(), icons);
    record("say\t%s\tdialog\t%d\t%s\t%s\t%x", saidBy(&info).c_str(), info.iMBType,
           field(info.dialog_text.c_str()), icons.c_str(), pressed);
    if (g_showsWindows) {
        const bool before = g_showsDialog;
        g_showsDialog = true;
        ((void (__fastcall *)(TNormalDialogInfo))dialogStart)(info);
        g_showsDialog = before;
    }
    gpWindowManager->dialogReturn = pressed;
}

// The port's own list of choices. An answer one past its end closes it.
static int onChooseDetails(const char* question, const char* const* choices, int count, const char* const* details)
{
    std::string all;
    for (int i = 0; i < count; ++i) {
        all += choices[i];
        all += "|";
    }
    int pressed;
    if (g_answerNext < g_answers.size())
        pressed = g_answers[g_answerNext++];
    else {
        unanswered(question, all);
        pressed = usualAnswer(question);
    }
    // The original may have asked the same with pictures.
    if (pressed >= DIALOG_RETURN_CHOICE_1 && pressed < DIALOG_RETURN_CHOICE_1 + count)
        pressed -= DIALOG_RETURN_CHOICE_1;
    else if (pressed == DIALOG_RETURN_CANCEL)
        pressed = count;
    record("say\t%s\tchoose\t%d\t%s\t%s\t%d", saidBy(&count).c_str(),
           count, field(question), field(all.c_str()), pressed);
    if (g_showsWindows) {
        const bool before = g_showsDialog;
        Original original(g_chooseAt, g_choose);
        g_showsDialog = true;
        Era::chooseDetails(question, choices, count, details);
        g_showsDialog = before;
    }
    if (pressed == count)
        return -1;          // the button in place of the original's last line "Cancel"
    if (pressed < 0 || pressed > count)
        fail("answer %d to a list of %d", pressed, count);
    return pressed;
}

static const char COLOR_TEXT[]
    = "?ColorText@font@@SI?AV?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@I@Z";
static unsigned char g_colorTextBytes[5];

static std::string __fastcall onColorText(unsigned rgb)
{
    std::string code;
    {
        Original original(address(COLOR_TEXT), g_colorTextBytes);
        code = font::ColorText(rgb);
    }
    if (!code.empty())
        g_rgb[code] = rgb;
    return code;
}

static const char PICTURE_TEXT[]
    = "?PictureText@font@@SI?AV?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@PBDHH0@Z";
static unsigned char g_pictureTextBytes[5];

static std::string __fastcall onPictureText(const char* name, int group, int frame, const char* style)
{
    std::string text;
    {
        Original original(address(PICTURE_TEXT), g_pictureTextBytes);
        text = font::PictureText(name, group, frame, style);
    }
    if (!text.empty()) {
        char what[80];
        _snprintf(what, sizeof(what) - 1, "%.40s:%d:%d%s", name, group, frame, strstr(style, "block") ? " block" : "");
        what[sizeof(what) - 1] = 0;
        g_pictures[pictureCode(text.c_str())] = what;
    }
    return text;
}

static void* g_mainMenu;
static bool g_testRestart;
static void* g_gameTypes;
static void* g_heroScreen;
static std::string g_load;

// "79 80+shift 81+right": the parts of the hero screen to click.
// "@bank" is a button that a mod adds, which gets its number with its window.
struct Click {
    int part;
    int keys;
    std::string button;
    Click(int part_, int keys_) : part(part_), keys(keys_) {}
};
static std::vector<Click> g_clicks;

enum {
    KEYBOARD = 0x10000,             // not a part to click but a key to press: "key59+alt"
    HOVER = 0x20000,                // no click, the pointer only moves there: "151+hover"
    POSITION = 0x40000,             // x and y in the low and high halves
    MENU_DELAY = 0x80000,           // wait milliseconds, then send an idle message
};

// The keys held during a click, as a message has them.
static int keysOf(const char* text)
{
    return (strstr(text, "+shift") ? MESSAGE_MODIFIER_SHIFT : 0) | (strstr(text, "+ctrl") ? MESSAGE_MODIFIER_CONTROL : 0)
        | (strstr(text, "+rctrl") ? 8 : 0)
        | (strstr(text, "+alt") ? MESSAGE_MODIFIER_ALT : 0) | (strstr(text, "+right") ? MESSAGE_MODIFIER_RIGHT : 0)
        | (strstr(text, "+hover") ? HOVER : 0) | (strstr(text, "+at") ? POSITION : 0)
        | (strstr(text, "+wait") ? MENU_DELAY : 0)
        | (strncmp(text, "key", 3) ? 0 : KEYBOARD);
}

// The game asks Windows whether Alt, Shift or Ctrl is down.
static void hold(int keys)
{
    BYTE held[256] = {0};
    if (keys & MESSAGE_MODIFIER_ALT) held[VK_MENU] = held[VK_LMENU] = 0x80;
    if (keys & MESSAGE_MODIFIER_SHIFT) held[VK_SHIFT] = held[VK_LSHIFT] = 0x80;
    if (keys & MESSAGE_MODIFIER_CONTROL) held[VK_CONTROL] = held[VK_LCONTROL] = 0x80;
    if (keys & 8) held[VK_CONTROL] = held[VK_RCONTROL] = 0x80;
    SetKeyboardState(held);
}

// The message for a key of the keyboard, by its scan code, pressed or released.
static void keyMessage(message& msg, int scan, int keys, bool up)
{
    memset(&msg, 0, sizeof(msg));
    msg.id = up ? MESSAGE_KEY_UP : MESSAGE_KEY_DOWN;
    msg.codeX = scan;
    msg.qualifier = keys & 0xFFFF;
}

static bool pressKey(const Click& key, baseManager* screen)
{
    for (int up = 0; up < 2; ++up) {
        message msg;
        keyMessage(msg, key.part, key.keys, up != 0);
        hold(key.keys);
        if (screen->Main(msg) == MESSAGE_DISPATCH_FORWARD && screen == gpCombatManager) {
            hold(0);
            return true;
        }
    }
    hold(0);
    return false;
}

// Global commands such as F1 run in KeyboardMessageHandler, before the
// adventure manager gets the key. As in original/oracle.c, send the Windows
// message first and give the map only the events left in the game's queue.
static void pressMapKey(const Click& key)
{
    const bool alt = (key.keys & MESSAGE_MODIFIER_ALT) != 0;
    const unsigned scan = 1 | (key.part << 16) | (alt ? 1 << 29 : 0);
    gpInputManager->Flush();
    for (int up = 0; up < 2; ++up) {
        hold(key.keys);
        const unsigned messageId = alt ? (up ? WM_SYSKEYUP : WM_SYSKEYDOWN) : (up ? WM_KEYUP : WM_KEYDOWN);
        SendMessageA(hwndApp, messageId, MapVirtualKeyA(key.part, 1), scan | (up ? 3u << 30 : 0));
        message msg;
        while ((msg = gpInputManager->GetEvent()).id != MESSAGE_NONE)
            if (msg.id == MESSAGE_KEY_DOWN || msg.id == MESSAGE_KEY_UP) {
                msg.qualifier = key.keys & 0xFFFF;
                gpAdvManager->Main(msg);
            }
    }
    hold(0);
}

static bool takesClicks(const widget* part)
{
    enum { ALL = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN | widget::WIDGET_DISABLED };
    return (part->status & ALL) == (ALL & ~widget::WIDGET_DISABLED);
}

// The part of a window with a number: the one that takes clicks, for parts can share a number.
static widget* partIn(heroWindow* window, int id)
{
    widget* first = NULL;
    for (widget* part = window->headWidget; part; part = part->nextWidget)
        if (part->id == id) {
            if (takesClicks(part))
                return part;
            if (!first)
                first = part;
        }
    return first;
}

// The part of a window that is clicked tells it when the left button goes down
// and up, but only when the right one goes down. A button waits for the release
// itself (button::Main) and tells only that, or that it ends the window.
static int actions(int keys)
{
    return keys & MESSAGE_MODIFIER_RIGHT ? 1 : 2;
}

static button* buttonIn(heroWindow* window, int id)
{
    widget* part = partIn(window, id);
    const std::string name = part ? className(*(unsigned*)part) : "";
    return name == "button" || name == "textButton" || name == "type_func_button" ? (button*)part : NULL;
}

static int firstAction(heroWindow* window, int id, int keys)
{
    return !(keys & (MESSAGE_MODIFIER_RIGHT | HOVER | KEYBOARD)) && buttonIn(window, id);
}

static int releaseOf(heroWindow* window, int id)
{
    button* one = buttonIn(window, id);
    return one && one->endDialog ? widget::WIDGET_END_DIALOG : widget::WIDGET_DESELECT;
}

// Widget handlers replace the qualifier of a right press. hold() still
// supplies the keyboard state as inputManager::GetCurrQuals sees it.
static int widgetFlags(int keys)
{
    return (keys & MESSAGE_MODIFIER_RIGHT) && !(keys & HOVER) ? MESSAGE_MODIFIER_RIGHT : keys;
}

static void clickMessage(message& msg, heroWindow* window, int part, int keys, bool up)
{
    memset(&msg, 0, sizeof(msg));
    msg.id = MESSAGE_WIDGET;
    msg.codeX = up ? window ? releaseOf(window, part) : widget::WIDGET_DESELECT
        : keys & MESSAGE_MODIFIER_RIGHT ? widget::WIDGET_RIGHT_SELECT : widget::WIDGET_SELECT;
    msg.codeY = part;
    msg.qualifier = window ? widgetFlags(keys) : keys;
}

// A click on the map, where the pointer is, or on another part of the adventure screen.
static void clickMap(int part, int keys, const type_point* at = NULL)
{
    if (at) {
        gpAdvManager->map_origin = type_point(at->x - 3, at->y - 3, at->z);
        gpAdvManager->last_map_hover = *at;
    }
    for (int up = part ? firstAction(gpAdvManager->advWindow, part, keys) : 0; up < actions(keys); ++up) {
        message msg;
        // Part zero is the map's border. It also forwards only the right flag.
        clickMessage(msg, gpAdvManager->advWindow, part, keys, up != 0);
        hold(keys);
        gpAdvManager->Main(msg);
    }
    hold(0);
}

// The pointer moves over a tile: the hint at the bottom of the adventure map.
static bool g_pointing;

static void hoverMap(const type_point& at, int keys)
{
    const char* none = "no hint";
    TAdventureMapWindow* window = gpAdvManager->advWindow;
    gpAdvManager->map_origin = type_point(at.x - 3, at.y - 3, at.z);
    hold(keys);
    for (int i = 0; i < 2; ++i) {           // it has to come from another tile
        message msg;
        memset(&msg, 0, sizeof(msg));
        msg.id = MESSAGE_MOUSE_MOVE;
        msg.qualifier = keys;
        msg.mouseX = msg.mouseY = i ? 3 * 32 + 16 : 16;
        window->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT, TAdventureMapWindow::ROLLOVER_ID, (int)none);
        gpAdvManager->Main(msg);
    }
    hold(0);
    const char* text = ((textWidget*)window->GetWidget(TAdventureMapWindow::ROLLOVER_ID))->Text.c_str();
    if (!strcmp(text, none))
        fail("no hint for a place the player cannot see");
    record("log\t\thint\t%s", field(text));
}

static void readClicks(char* text)
{
    g_clicks.clear();
    for (char* word = strtok(text, " "); word; word = strtok(NULL, " ")) {
        Click click(atoi(strncmp(word, "key", 3) ? word : word + 3), keysOf(word));
        if (*word == '@')
            click.button.assign(word + 1, strcspn(word + 1, "+"));
        g_clicks.push_back(click);
    }
}

static const char* addedButton(int part)
{
    typedef const char* (__fastcall *NameOf)(int);
    static NameOf nameOf = (NameOf)address("?addedButton@Era@@YIPBDH@Z");
    return nameOf(part);
}

// A button that a mod adds, by the original's name for it. The port has names of
// its own for the arrows at the skills.
static void findButton(heroWindow* window, Click& click)
{
    if (click.button.empty())
        return;
    const char* wanted = click.button.c_str();
    wanted = !stricmp(wanted, "sss_pre") ? "sss_up" : !stricmp(wanted, "sss_next") ? "sss_down" : wanted;
    for (widget* part = window->headWidget; part; part = part->nextWidget) {
        const char* name = addedButton(part->id);
        if (name && !stricmp(name, wanted)) {
            click.part = part->id;
            return;
        }
    }
    fail("the window has no button %s", click.button.c_str());
}

static int (__fastcall *windowHandler())(message&)
{
    static unsigned handler = address("?HeroWindowHandler@heroWindow@@KIHAAUmessage@@@Z");
    return (int (__fastcall *)(message&))handler;
}

// What heroWindowManager::DoDialog() sends for a click on a part: pressed
// and released.
static void clickAll(heroWindow* window)
{
    int (__fastcall *handler)(message&) = windowHandler();
    std::vector<Click> clicks;
    clicks.swap(g_clicks);
    for (size_t i = 0; i < clicks.size(); ++i) {
        findButton(window, clicks[i]);
        for (int up = firstAction(window, clicks[i].part, clicks[i].keys); up < actions(clicks[i].keys); ++up) {
            message msg;
            if (clicks[i].keys & KEYBOARD)
                keyMessage(msg, clicks[i].part, clicks[i].keys, up != 0);
            else
                clickMessage(msg, window, clicks[i].part, clicks[i].keys, up != 0);
            msg.window = window;
            hold(clicks[i].keys);
            // A key first goes to the parts of the window, such as the button it stands for.
            if (clicks[i].keys & KEYBOARD && window->BroadcastMessage(msg) == MESSAGE_DISPATCH_CONSUME)
                continue;
            msg.window = window;
            handler(msg);
        }
    }
    hold(0);
}

// The port draws the contents of a panel in one widget. Compare all
// its labels with the separate text widgets in the original window.
static void panelTexts(const Era::PanelWindow* window, std::string& all)
{
    const std::string name = className(*(const unsigned*)window);
    for (size_t i = 0; i < window->m_parts.size(); ++i) {
        const Era::Part& part = window->m_parts[i];
        // CreateObjectCaption (0x100225c0) draws the name into
        // H3DlgPcx16. The picture check sees it, recordWindow cannot.
        const bool image = part.kind == Era::Part::Strip && !part.light;
        if (!image && !part.text.empty())
            all += std::string("\ttext ") + field(part.text.c_str());
        // Other panels use hint for status lines. System Options sets
        // RightClick on icons and buttons. Switch10XPanel::RefreshValue
        // (0x1000f100) only shows the icon of the selected step.
        // The Help window sets it on the mod selector in its header.
        const bool right = name == "SystemOptionsWindow" ? part.kind == Era::Part::Icon || part.kind == Era::Part::Press
                                                       : name == "HelpWindow" && part.kind == Era::Part::Press;
        if (right && !part.hint.empty())
            all += std::string("\tright ") + field(part.hint.c_str());
    }
}

// What a window shows: its texts as "text ..." and what its parts say to a
// right click as "right ...".
static std::string textsOf(heroWindow* window)
{
    std::string all;
    for (size_t i = 0; i < window->Widgets.size(); ++i) {
        widget* part = window->Widgets[i];
        std::string kind = functionAt(*(unsigned*)part);
        if (!(part->status & widget::WIDGET_DRAWN))
            continue;
        if (kind.find("??_7PanelPainter@Era@@") == 0)
            panelTexts(static_cast<const Era::PanelWindow*>(window), all);
        const char* text = "";
        if (kind.find("extWidget@") != std::string::npos || kind.find("??_7textEntryWidget@") == 0)
            text = ((textWidget*)part)->Text.c_str();
        else if (kind.find("??_7textButton@") == 0)
            text = ((textButton*)part)->Text.c_str();
        else if (kind.find("??_7type_text_scroller@") == 0) {
            const std::vector<std::string>& lines = ((type_text_scroller*)part)->m_textLines;
            for (size_t j = 0; j < lines.size(); ++j)
                if (!lines[j].empty())
                    all += std::string("\ttext ") + field(lines[j].c_str());
        }
        if (*text)
            all += std::string("\ttext ") + field(text);
        // The original's record cannot see the help of a button that a mod adds: a click tells it.
        if (part->RightClick && *part->RightClick && !addedButton(part->id))
            all += std::string("\tright ") + field(part->RightClick);
    }
    return all;
}

// Clicks for the windows that scripts open, a list for each in the order in
// which they open. Every class of them is in the namespace Era. The rest of
// this follows heroWindowManager::DoDialog().
static std::vector<std::vector<Click> > g_windowClicks;
static std::map<size_t, std::string> g_replies;  // text for IF:E before the window's OK click
static size_t g_nextWindow;

static bool closes(int result, const message& msg)
{
    return result == MESSAGE_DISPATCH_FORWARD && msg.id == MESSAGE_WIDGET && msg.codeX == widget::WIDGET_END_DIALOG;
}

static void takeWindow(heroWindow* window, const char* how = "window")
{
    if (!g_showsWindows)
        return;
    const std::string name = className(*(unsigned*)window);
    if (name == "TCombatResultsWindow" || name == "TTavernWindow")
        VideoRestart();    // compare frame one, as in original/oracle.c
    takePicture(g_showsDialog ? "dialog" : "%s %s", how, name.c_str());
}

// MouseMessageHandler puts the coordinates in both codeX/Y and mouseX/Y.
// Queue the release before a button starts its own loop waiting for it.
static void clickPosition(int position, int keys)
{
    // Recorded positions are relative to the field. A spell picker can cover
    // the left margin, whose logical coordinates are negative.
    const int x = short(LOWORD(position)), y = short(HIWORD(position));
    const int clientX = x + Era::fieldLeft(), clientY = y + Era::fieldTop();
    if (unsigned(clientX) >= unsigned(Era::displayWidth()) || unsigned(clientY) >= unsigned(Era::displayHeight()))
        fail("bad position %d,%d", x, y);
    position = MAKELPARAM(clientX, clientY);
    gpInputManager->Flush();
    movePointer(clientX, clientY);
    hold(keys);
    if (keys & HOVER)
        SendMessageA(hwndApp, WM_MOUSEMOVE, 0, position);
    else {
        const bool right = (keys & MESSAGE_MODIFIER_RIGHT) != 0;
        SendMessageA(hwndApp, right ? WM_RBUTTONDOWN : WM_LBUTTONDOWN, right ? MK_RBUTTON : MK_LBUTTON, position);
        SendMessageA(hwndApp, right ? WM_RBUTTONUP : WM_LBUTTONUP, 0, position);
    }
}

static bool g_menuNeedsTime;
static volatile LONG g_timingMenu;

static char g_scenario[GAME_FILENAME_SIZE] = "Case.h3m";
static int g_human;
static int g_chapterBonus;
static void beforeMap();

static const ChronicleChecks::Chapter* firstChronicle(heroWindow* window)
{
    const ChronicleChecks::Chapter* chapter = ChronicleChecks::findChapter(g_scenario);
    return chapter && g_load.empty() && strstr(functionAt(*(unsigned*)window), "??_7TCampaignBrief@")
        ? chapter : NULL;
}

// "silent" for a window that is shown only for its picture.
static bool runWindow(heroWindow* window, int (__fastcall *handler)(message&), std::vector<Click> clicks,
                      bool silent = false, int (__fastcall *draw)(message&) = NULL)
{
    const bool chapter = window && firstChronicle(window);
    if (chapter)
        beforeMap();
#ifdef ORACLE_HOTSEAT
    if (window && g_playerMenu && g_load.empty() && draw && className(*(unsigned*)window) == "TSingleSelectionWindow")
        beforeMap();
#endif
    if (window)
        gpWindowManager->AddWindow(window, APPEND_PRIORITY, true);
    message msg;                                    // the first message, usually none
    memset(&msg, 0, sizeof(msg));
    if (draw)
        draw(msg);
    // DoDialog and DoDialogDraw flush here. A nested modal consumes the
    // opening click's release and queued move before the parent resumes.
    // DoQuickView goes through showWindow without this flush.
    gpInputManager->Flush();
    msg.window = window;
    bool closed = closes(handler(msg), msg);
    if (chapter && !closed) {
        // Let the six region flashes end before clicking the bonus.
        // Each look at the harness clock advances at least 16 ms.
        message idle;
        memset(&idle, 0, sizeof(idle));
        idle.window = window;
        for (int tick = 0; tick < 64; ++tick)
            handler(idle);
    }
    if (window && !closed)
        takeWindow(window);
    for (size_t i = 0; i < clicks.size(); ++i) {
        if (closed)
            fail("window closed before input %d (%d left)", clicks[i].part, clicks.size() - i);
        if (clicks[i].keys & MENU_DELAY) {
            if (!window || !g_timingMenu || clicks[i].part <= 0)
                fail("wait outside a New Game menu");
            Sleep(clicks[i].part);
            memset(&msg, 0, sizeof(msg));
            msg.window = window;
            closed = closes(handler(msg), msg);
            if (!closed)
                takeWindow(window);
            continue;
        }
        const bool key = (clicks[i].keys & KEYBOARD) != 0;
        const bool position = (clicks[i].keys & POSITION) != 0;
        if (!window && !key && !position)
            fail("aim a spell with a position or a key");
        if (position)
            clickPosition(clicks[i].part, clicks[i].keys);
        if (window)
            findButton(window, clicks[i]);
        // WoG's window of the Commander has its own number for the button that closes it.
        if (!key && !position && clicks[i].part == 30725 && !window->GetWidget(30725))
            clicks[i].part = DIALOG_RETURN_OK;
        for (int up = position ? 0 : firstAction(window, clicks[i].part, clicks[i].keys);
             !closed && (position || up < actions(clicks[i].keys)); ++up) {
            if (key)
                keyMessage(msg, clicks[i].part, clicks[i].keys, up != 0);
            else if (position) {
                // In the original DoDialog pumps input until scriptWindow sees
                // an idle message. SetCursorPos queues a move behind the two
                // button events, updating the hint when a quick view closes.
                Process1WindowsMessage();
                msg = gpInputManager->GetEvent();
                if (msg.id == MESSAGE_NONE) {
                    if (!up)
                        fail("mouse input did not reach the window");
                    break;              // the button consumed its own release
                }
            } else {
                widget* part = partIn(window, clicks[i].part);
                if (!part)
                    fail("the window has no part %d", clicks[i].part);
                if (!takesClicks(part))
                    fail("part %d of the window takes no clicks now", clicks[i].part);
                clickMessage(msg, window, clicks[i].part, clicks[i].keys, up != 0);
                msg.mouseX = window->x + part->x + part->width / 2;
                msg.mouseY = window->y + part->y + part->height / 2;
                // Scripted windows also check the pointer on release.
                if (className(*(unsigned*)window) == "TemplateWindow")
                    movePointer(msg.mouseX + Era::fieldLeft(), msg.mouseY + Era::fieldTop());
            }
            msg.window = window;
            hold(clicks[i].keys);
            // As in DoDialog, some handlers convert mouse coordinates to a
            // widget themselves (THeroScreenWindow calls ConvertToHover).
            const bool broadcast = window && (key || position) && (msg.id != MESSAGE_MOUSE_MOVE || gbSendMouseMoveMessages);
            const int result = broadcast ? window->BroadcastMessage(msg) : MESSAGE_DISPATCH_FORWARD;
            closed = closes(result, msg);
            if (closed)                         // a button that ends the window; its handler still hears of it
                gpWindowManager->dialogReturn = msg.codeY;
            if (result != MESSAGE_DISPATCH_CONSUME) {
                msg.window = window;
                closed = closes(handler(msg), msg) || closed;
            }
        }
        hold(0);
        if (window && !closed && !(clicks[i].keys & MESSAGE_MODIFIER_RIGHT)) {
            // Like original/oracle.c scriptWindow for 0x793B00, give the
            // template its idle repaint before recording the next frame.
            if (g_showsWindows && className(*(unsigned*)window) == "TemplateWindow")
                window->DrawWindow(false);
            takeWindow(window);
        }
    }
    if (!window) {
        if (!closed)
            fail("the spell still needs a target after the last click");
        gpInputManager->Flush();
        return closed;
    }
    if (!closed) {                                  // cancelled after the last click
        if (!silent)
            record("say\t\twindow\t%s%s", className(*(unsigned*)window).c_str(), textsOf(window).c_str());
        gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
    }
    gpWindowManager->RemoveWindow(window);
    return closed;
}

// Radio buttons and tick boxes, "!!IF:G" of the original: recorded and answered
// as original/oracle.c does it. The numbers are those of src/Game/era_window.cpp.
static void answerRows(heroWindow* window, void* argument, int (__fastcall *handler)(message&))
{
    enum { Okay = 1, Question = 3, RowText = 10, RowMark = 34, Marked = 2 };
    std::string all;
    std::vector<Click> clicks;
    int count = 0, state = 0;
    for (widget* text; (text = window->GetWidget(RowText + count)) != NULL; ++count) {
        all += ((textWidget*)text)->Text.c_str();
        all += "|";
        if (((button*)window->GetWidget(RowMark + count))->FrameNow() == Marked)
            state |= 1 << count;
    }
    // The picture is the first field that a button adds to a part of a window.
    CSprite* picture = *(CSprite**)((char*)window->GetWidget(RowMark) + sizeof(widget));
    const bool radio = !strnicmp(picture->get_Name(), "radio", 5);
    const char* question = ((textWidget*)window->GetWidget(Question))->Text.c_str();
    if (g_answerNext < g_answers.size()) {
        const int wanted = g_answers[g_answerNext++];
        if (wanted < 0 || wanted >= (radio ? count : 1 << count))
            fail("answer %d to a list of %d", wanted, count);
        const int marks = radio ? 1 << wanted : wanted;
        for (int i = 0; i < count; ++i)
            if ((radio ? marks : marks ^ state) >> i & 1)
                clicks.push_back(Click(RowMark + i, 0));
        state = marks;
    } else
        unanswered(question, all);
    int line = 0;
    while (radio && line < count && !(state >> line & 1))
        ++line;
    record("say\t%s\t%s\t%d\t%s\t%s\t%d", saidBy(argument).c_str(), radio ? "choose" : "checks", count,
           field(question), field(all.c_str()), radio ? line : state);
    clicks.push_back(Click(Okay, 0));
    runWindow(window, handler, clicks);
}

// Clicks for the windows of the game itself, "inown", in the order in which they open.
static std::vector<std::vector<Click> > g_ownClicks;
static size_t g_nextOwn;

// Shows a window for its picture, and those that open by clicks in it.
static bool showWindow(heroWindow* window, int (__fastcall *handler)(message&))
{
    std::vector<Click> clicks;
    if (!handler) {                                 // open while the right button is down
        gpWindowManager->AddWindow(window, APPEND_PRIORITY, true);
        takeWindow(window, "view");
        gpWindowManager->RemoveWindow(window);
        return false;
    }
    if (*(void**)window == g_heroScreen)
        clicks.swap(g_clicks);
    if (clicks.empty() && g_nextOwn < g_ownClicks.size() && !g_showsDialog
            && !strstr(functionAt(*(unsigned*)window), "@Era@@"))
        clicks = g_ownClicks[g_nextOwn++];
    return runWindow(window, handler, clicks, true);
}

static void recordWoGOptions(const char* stage, bool playing = false)
{
    if (!Era::installed())
        return;
    Era::ScriptChoice choice;
    std::string error;
    if (playing) {
        if (!choice.loadCurrent())
            fail("cannot inspect active WoG options");
    } else if (!choice.load(error))
        fail("%s", error.c_str());
    for (int i = 0; i < Era::OptionCount; ++i)
        record("%s\t%d\t%d", stage, i, choice.option(i));
}

static void onWindow(heroWindow* window, void* argument, int (__fastcall *handler)(message&) = NULL)
{
    // InitiateSpell uses DoDialog(NULL, handler) to aim on the field. There
    // are no widgets to broadcast to. With no scripted target, press Escape.
    if (!window) {
        if (!handler)
            fail("dialog without a window or handler");
        if (g_nextWindow < g_windowClicks.size())
            runWindow(NULL, handler, g_windowClicks[g_nextWindow++]);
        else
            runWindow(NULL, handler, std::vector<Click>(1, Click(KEYCODE_ESCAPE, KEYBOARD)));
        return;
    }
    void* table = *(void**)window;
    if (g_showsDialog) {
        showWindow(window, handler);
        return;
    }
    if (handler && strstr(functionAt((unsigned)table), "??_7RowsWindow@")) {
        answerRows(window, argument, handler);
        return;
    }
    if (table == g_mainMenu || table == g_gameTypes) {
        if (table == g_mainMenu && g_testRestart) {
            // In the first process the normal menu clicks accept a restart.
            // Reaching this menu again requires acquiring the profile lock.
            g_testRestart = false;
            if (!Era::profileDirectory() || !Era::installed())
                fail("restart did not load the temporary ERA profile");
            const bool second = GetFileAttributesA(HERE "launches.txt") != DWORD(-1);
            FILE* log = fopen(HERE "launches.txt", "a");
            if (!log)
                fail("cannot record a game launch");
            fprintf(log, "%lu %s %d\n", GetCurrentProcessId(), Era::modLanguage().c_str(), Era::modCodePage());
            fclose(log);
            if (second)
                ShutDown(NULL);
        }
        bool showMenu = g_load.empty();
#ifdef ORACLE_HOTSEAT
        showMenu = showMenu || (g_menuLoad && table == g_gameTypes);
#endif
        if (g_showsWindows && showMenu) {
            static bool observed;
            if (table == g_mainMenu && !observed) {
                observed = true;
                recordWoGOptions("beforemenu");
            }
            record("say\t%s\twindow\t%s%s", saidBy(argument).c_str(), className((unsigned)table).c_str(),
                   textsOf(window).c_str());
            g_timingMenu = g_menuNeedsTime && table == g_gameTypes;
            showWindow(window, handler);
            g_timingMenu = 0;
#ifdef ORACLE_HOTSEAT
            if (g_playerMenu) {
                if (table == g_mainMenu && gpWindowManager->dialogReturn != TMainMenu::NEW_GAME_ID)
                    fail("New Game was not selected");
                if (table == g_gameTypes && gpWindowManager->dialogReturn != TGameTypeWindow::MULTIPLAYER_ID)
                    fail("Multiplayer was not selected");
                return;
            }
#endif
            if (table == g_gameTypes && gpWindowManager->dialogReturn == TGameTypeWindow::CAMPAIGN_ID)
                return;
        }
        gpWindowManager->dialogReturn = table == g_gameTypes ? TGameTypeWindow::SINGLE_ID
            : g_load.empty() ? TMainMenu::NEW_GAME_ID : TMainMenu::LOAD_GAME_ID;
    } else {
        if (handler && g_replies.count(g_nextWindow) && strstr(functionAt((unsigned)table), "@Era@@")) {
            bool native = strstr(functionAt((unsigned)table), "??_7LineWindow@") != NULL;
            bool other = strstr(functionAt((unsigned)table), "??_7InputDialog@") != NULL;
            widget* part = native || other ? window->GetWidget(native ? 256 : 100) : NULL;
            if (!part || !strstr(functionAt(*(unsigned*)part), "??_7textEntryWidget@"))
                fail("window %d does not take a line of text", g_nextWindow + 1);
            textEntryWidget* field = (textEntryWidget*)part;
            const std::string& value = g_replies[g_nextWindow];
            if (value.size() >= field->bufferSize)
                fail("reply too long for window %d", g_nextWindow + 1);
            field->SetText(value.c_str());
            g_replies.erase(g_nextWindow);
        }
        // ??_7TRecruitWindow@@6B@. It closes at once, as if cancelled.
        record("say\t%s\twindow\t%s%s", saidBy(argument).c_str(), className((unsigned)table).c_str(),
               textsOf(window).c_str());
        // The wide battle check clicks the ERA rematch button on the game's
        // results window. Keep the answer its own handler assigns.
        if (handler && g_nextWindow < g_windowClicks.size() &&
                (strstr(functionAt((unsigned)table), "@Era@@") ||
                 (Era::battleDisplay() && window->GetWidget(Era::FightAgain)))) {
            runWindow(window, handler, g_windowClicks[g_nextWindow++]);
            return;
        }
        if (!g_clicks.empty() && table == g_heroScreen && !g_showsWindows)
            clickAll(window);
        if (handler && strstr(functionAt((unsigned)table), "??_7CommanderWindow@")) {
            // The original takes the first skill of a new level even then.
            runWindow(window, handler, std::vector<Click>(1, Click(DIALOG_RETURN_OK, 0)));
            return;
        }
        if (g_showsWindows) {
            bool closed = showWindow(window, handler);
#ifdef ORACLE_HOTSEAT
            if (g_playerMenu && (className((unsigned)table) == "TMultiPlayerWindow" ||
                                 className((unsigned)table) == "CHotSeatDlg"))
                return;
#endif
            if (const ChronicleChecks::Chapter* chapter = firstChronicle(window)) {
                const int owner = gpGame->GetHero(THeroID(chapter->hero))->playerOwner;
                if (gpWindowManager->dialogReturn != DIALOG_RETURN_OK || !gbInCampaign ||
                    gpGame->sCampaign.CampaignFilename != chapter->file ||
                    gpGame->sCampaign.get_scenario_id() != 0 ||
                    g_human != chapter->player || giThisGamePos != g_human || owner != g_human)
                    fail("%s did not start: result %x player %d Tarnum owner %d",
                         g_scenario, gpWindowManager->dialogReturn, giThisGamePos, owner);
                if (gpGame->sCampaign.get_bonus_choice() != g_chapterBonus)
                    fail("%s started with bonus %d, expected %d", g_scenario,
                         gpGame->sCampaign.get_bonus_choice(), g_chapterBonus);
                recordWoGOptions("option", true);
                record("started\t%lu", GetTickCount() - g_started);
                return;
            }
            if (strstr(functionAt((unsigned)table), "??_7t_campaign_type_window@") &&
                gpWindowManager->dialogReturn == t_campaign_type_window::CUSTOM_CAMPAIGN_ID)
                return;
            if (strstr(functionAt((unsigned)table), "??_7t_custom_campaign_window@")) {
                // Only an explicit Begin (1) starts the campaign. The game
                // interprets the driver's usual cancel code as Begin too.
                if (gpWindowManager->dialogReturn != 1)
                    gpWindowManager->dialogReturn = 0;
                return;
            }
            // Keep the command that actually closed the window. For
            // example, Adventure Options dispatches Replay on return.
            if (closed)
                return;
        }
        // A new level has no way out without a skill: the first one.
        gpWindowManager->dialogReturn = strstr(functionAt((unsigned)table), "??_7TLevelUpWindow@")
            ? TLevelUpWindow::SKILLICON_1_ID : DIALOG_RETURN_CANCEL;
    }
}

// heroWindow::DoModal() and heroWindowManager::DoDialog() show every other
// window.
struct Windows {
    void modal(bool fade)
    {
        onWindow((heroWindow*)this, &fade, windowHandler());
    }
    int dialog(heroWindow* window, int (__fastcall *handler)(message&), int fade)
    {
        onWindow(window, &window, handler);
        return 0;
    }
    // heroWindowManager::DoDialogDraw(): the list of scenarios. Only with pictures.
    int dialogDraw(heroWindow* window, int (__fastcall *handler)(message&), int (__fastcall *draw)(message&), int fade)
    {
        record("say\t%s\twindow\t%s%s", saidBy(&window).c_str(), className(*(unsigned*)window).c_str(),
               textsOf(window).c_str());
        runWindow(window, handler, g_nextOwn < g_ownClicks.size() ? g_ownClicks[g_nextOwn++]
                                                                 : std::vector<Click>(), true, draw);
        return 0;
    }
    // heroWindowManager::DoQuickView() shows one while the right button is down.
    void quickView(heroWindow* window)
    {
        if (window)
            onWindow(window, &window);
        else
            record("say\t%s\twindow\tpart of the screen", saidBy(&window).c_str());
    }
};

// ResourceManager::GetSprite(). The original's saves name sprites of plugins
// that the port does not have. The message above tells of it.
static unsigned g_spriteAt;
static unsigned char g_sprite[5];
static char g_spriteName[64];

static CSprite* __fastcall onSprite(const char* name)
{
    Original original(g_spriteAt, g_sprite);
    strncpy(g_spriteName, name, sizeof(g_spriteName) - 1);
    CSprite* result = ResourceManager::GetSprite(name);
    return result ? result : ResourceManager::GetSprite("adag.def");
}

// MessageBoxA() reports what the port misses, such as a resource. A sprite is
// asked for at every redraw, so the same text counts once for a run.
static int WINAPI onMessageBox(HWND owner, const char* text, const char* title, UINT)
{
    static std::set<std::string> told;
    if (!told.insert(text).second)
        return IDOK;
    record("say\t%s\tmessagebox\t%s\t%s", saidBy(&owner).c_str(), field(title), field(text));
    return IDOK;
}

// int VideoPlay(int id, int x, int y, int width, int height). The first start
// times a video and divides by its length.
static int onVideo(int, int, int, int, int)
{
    BinkSummary.TotalTime = BinkSummary.FrameRate = 1;
    return 0;
}

// ----- starting a scenario -----------------------------------------------

static int g_difficulty = 1;
static bool g_randomMap;
static int g_seed = 1;

// What the options windows of both games set, in the order of the original's
// record. The original has them from the heroes3.ini of the release, which
// differ from the defaults of the port.
static int* const g_preferences[] = {
    &gConfig.walkSpeed[0], &gConfig.walkSpeed[1], &gConfig.AutoSave, &gConfig.ShowRoute, &gConfig.MoveReminder,
    &gConfig.QuickCombat, &gConfig.AnimateSpellBook, &gConfig.BlackoutComputer, &gConfig.AutoCreatures,
    &gConfig.AutoSpells, &gConfig.AutoCatapult, &gConfig.AutoBallista, &gConfig.AutoFirstAidTent,
    &gConfig.bCombatShowEntireGrid, &gConfig.bCombatShowMouseHex, &gConfig.iCombatGridLevel, &gConfig.iCombatViewArmy
};
static char g_wanted[200];
static int g_quickAutoResolve;
static int g_quickCombatType = -1;

static void takePreferences()
{
    Era::settings().quickAutoResolve = g_quickAutoResolve;
    if (g_quickCombatType >= 0)
        Era::settings().quickCombatType = g_quickCombatType;
    const char* text = g_wanted;
    for (int i = 0; i < sizeof(g_preferences) / sizeof(*g_preferences); ++i) {
        int size = 0;
        if (sscanf(text, "%d%n", g_preferences[i], &size) != 1)
            fail("settings.txt has only %d preferences", i);
        text += size;
    }
}

// The displayed single scenario and the campaign briefing must start
// recording before either game loads its chosen map.
static void beforeMap()
{
    if (g_showsWindows) {
        if (g_nextOwn != g_ownClicks.size() || g_nextWindow != g_windowClicks.size())
            fail("opened %d/%d game windows and %d/%d mod windows for clicks in the menus",
                 g_nextOwn, g_ownClicks.size(), g_nextWindow, g_windowClicks.size());
        g_nextOwn = g_nextWindow = 0;
        g_ownClicks.clear();
        g_windowClicks.clear();
    }
    record("menu\t%lu", GetTickCount() - g_started);
    if (g_showsWindows)
        recordWoGOptions("menuoption");
    SRand(g_seed);
    g_feeding = readDraws("draws.txt");
    takePreferences();
    gpGame->is_tutorial = false;
}

// int DoSinglePlayerWindow(), with the steps of the original's harness.
static unsigned g_singleAt;
static unsigned char g_single[5];

static int onScenarioWindow()
{
    if (ChronicleChecks::findChapter(g_scenario))
        fail("the campaign returned to the scenario list");
    if (g_showsWindows) {
        Original original(g_singleAt, g_single);
#ifdef ORACLE_HOTSEAT
        if (g_playerMenu) {
            if (!((int (__fastcall *)())g_singleAt)())
                fail("the hot-seat scenario did not start");
            checkLocalPlayers();
            recordWoGOptions("option", true);
            record("started\t%lu", GetTickCount() - g_started);
            return 1;
        }
#endif
        ((int (__fastcall *)())g_singleAt)();
    }
    beforeMap();
    ShowProgressBar();
    if (g_showsLoading)
        takePicture("map loading");
    strcpy(gpGame->sSetup.cFilename, g_scenario);
    strcpy(gpGame->sSetup.m_path, g_randomMap ? "random_maps" : "maps");
    if (gpGame->sMapHeader.Get(gpGame->sSetup.m_path, gpGame->sSetup.cFilename, 0))
        fail("cannot read the header of %s", g_scenario);
    gpGame->ResetGame(g_difficulty, 0, NULL);
    gpGame->player[g_human].isLocal = true;
    gpGame->player[g_human].isHuman = true;
    giThisGamePos = g_human;
    gpGame->SetupFirstPlayer();
    if (!gpGame->NewMap(gpGame->sSetup.m_path, gpGame->sSetup.cFilename, NULL, GAME_TYPE_DEFAULT))
        fail("cannot start %s", g_scenario);
    if (g_showsWindows)
        recordWoGOptions("option", true);
    record("started\t%lu", GetTickCount() - g_started);
    return 1;
}

#ifdef ORACLE_HOTSEAT
#include "../../hotseat/menu.h"
#endif

// int PickLoadGame()
static int onLoadWindow()
{
    ShowProgressBar();
    const char* name = g_load.c_str();
#ifdef ORACLE_HOTSEAT
    if (g_playerMenu)
        name = privateSnapshot(name);
#endif
    if (!gpGame->LoadGame(name, 0, 0))
        fail("cannot load %s", g_load.c_str());
    record("loaded\t%lu\t%s", GetTickCount() - g_started, g_load.c_str());
    return 1;
}

// A save of the original goes on with WoG's own data where the port keeps its
// state. The port then takes the state of its own start of this map, which had
// the original's numbers; carry() and the commands "state" change it.
class StateFile : public TAbstractFile {
public:
    StateFile(const char* mode) : m_file(fopen(HERE "start.state", mode)) {}
    virtual ~StateFile() { if (m_file) fclose(m_file); }
    virtual unsigned int read(void* data, unsigned int size) { return fread(data, 1, size, m_file); }
    virtual unsigned int write(const void* data, unsigned int size) { return fwrite(data, 1, size, m_file); }
    FILE* m_file;
};

static unsigned g_loadStateAt;
static unsigned char g_loadState[5];

// What the options of the mods write for all maps: every case starts with the same.
static void keepSettings(bool first)
{
    static const char* const files[] = {"difficulty mod.ini", "game_enhancement_mod.ini", "WoG.ini"};
    for (int i = 0; i < sizeof(files) / sizeof(*files); ++i) {
        const std::string own = std::string(".\\") + files[i], kept = std::string(HERE) + files[i] + ".start";
        WritePrivateProfileStringA(NULL, NULL, NULL, own.c_str());
        if (first)
            CopyFileA(own.c_str(), kept.c_str(), FALSE);
        else if (!CopyFileA(kept.c_str(), own.c_str(), FALSE))
            DeleteFileA(own.c_str());
    }
}

// Before the first load. A later process of the same run finds the file.
static void keepState()
{
    StateFile known("rb");
    keepSettings(!known.m_file);
    if (known.m_file)
        return;
    StateFile start("wb");
    if (!start.m_file || !Era::saveState(&start))
        fail("cannot write start.state");
}

static bool onLoadState(TAbstractFile* file, bool allowModules)
{
    Original original(g_loadStateAt, g_loadState);
    if (g_load.find(".original.") == std::string::npos)
        return Era::loadState(file, allowModules);
    StateFile start("rb");
    if (!start.m_file)
        fail("no start.state");
    if (!Era::loadState(&start))
        return false;
    // The port's startup copy predates the original's setup commands.
    // UN:A 144..170 in a supplied save lives in the 27 place flags.
    // Keep those actual bytes authoritative, including explicit clears.
    // A real save of the port takes the ordinary load path above.
    Era::store(Era::ArtifactBans, 0, 0);
    readCommanderFields(file);
    return true;
}

// timeGetTime(). Every look at the clock moves it on, so nothing that waits
// for a time to pass takes long.
static DWORD WINAPI onClock()
{
    static long skipped;
    // Repeat the original harness's live clock for timed New Game menus.
    return GetTickCount() + InterlockedExchangeAdd(&skipped, g_timingMenu ? 0 : 16);
}

// ----- battles -----------------------------------------------------------

// A line for each obstacle that is new or changed.
static void obstacles(bool first)
{
    static std::string last[200];
    static int count;
    const combatManager::TObstacleVector& all = gpCombatManager->Obstacles;
    const int now = all.size();
    int i;
    if (first) {
        for (i = 0; i < 200; ++i)
            last[i].erase();
        count = 0;
    }
    if (now > 200)
        fail("%d obstacles", now);
    if (now < count)
        record("battle\tobstacles\t%d", now);
    count = now;
    for (i = 0; i < now; ++i) {
        const combatManager::TObstacle& o = all[i];
        char line[200];
        sprintf(line, "picture=%.90s hex=%d owner=%d visible=%d damage=%d duration=%d",
                o.info->FileName, o.grid_index, o.owner, o.is_visible, o.damage, o.duration);
        _strlwr(line);
        if (last[i] != line) {
            record("battle\tobstacle %d\t%s", i, line);
            last[i] = line;
        }
    }
}

// A line for each stack that changed since the last time.
static void stacks(bool first)
{
    static std::string last[2][21];
    obstacles(first);
    for (int side = 0; side < 2; ++side)
        for (int slot = 0; slot < 21; ++slot) {
            if (first)
                last[side][slot].erase();
            if (slot >= gpCombatManager->numArmies[side])
                continue;
            const army& s = gpCombatManager->Armies[side][slot];
            const TCreatureTypeTraits& t = s.sMonInfo;
            char text[600];
            sprintf(text, "type=%d hex=%d count=%d lost=%d flags=%08lx hp=%d speed=%d attack=%d defense=%d "
                    "damage=%d-%d shots=%d casts=%d morale=%d luck=%d retaliations=%d effects=",
                    s.armyType, s.gridIndex, s.numTroops, s.residualDamage, t.attributes, t.hitPoints, t.speed,
                    t.attackSkill, t.defenseSkill, t.damageLowBound, t.damageHighBound, t.numShots, t.m_numSpells,
                    s.GetMorale(false), s.GetLuck(false), s.retaliationCount);
            std::string line(text);
            for (int i = 0; i < kNumSpellsAndCreatureEffects; ++i)
                if (s.spellInfluence[i]) {
                    sprintf(text, "%d:%d:%d,", i, s.spellInfluence[i], s.spell_level[i]);
                    line += text;
                }
            if (line != last[side][slot]) {
                record("battle\tstack %d.%d\t%s", side, slot, line.c_str());
                last[side][slot] = line;
            }
        }
}

static unsigned g_actionAt, g_scriptsAt, g_mainLoopAt;
static unsigned char g_action[5], g_scripts[5], g_mainLoop[5];
static bool g_acts;

static void onActs(combatManager& battle)
{
    g_acts = false;
    stacks(false);
    record("battle\taction\t%d.%d does %d %d at %d %d", battle.currArmyGroup, battle.currArmyIndex,
           battle.giNextAction, battle.giNextActionExtra, battle.giNextActionGridIndex, battle.giNextActionGridIndex2);
}

// Era::beforeAction(). An action counts as the scripts and the spells of CrExpBon
// leave it, as in the original.
static void __fastcall onScripts(combatManager& battle)
{
    {
        Original original(g_scriptsAt, g_scripts);
        Era::beforeAction(battle);
    }
    if (g_acts)
        onActs(battle);
}

// combatManager::ProcessNextAction()
struct Battle : combatManager {
    int action(message& msg, bool automatic)
    {
        Original original(g_actionAt, g_action);
        g_patience = g_allowance;
        g_acts = true;
        const int result = ProcessNextAction(msg, automatic);
        // The battle was over before the scripts.
        if (g_acts)
            onActs(*this);
        return result;
    }
};

// TCombatWindow::combat_message(): the lines at the bottom of the battle, and
// without "keep" the hints below the pointer.
static unsigned g_logAt;
static unsigned char g_log[5];
struct Log : TCombatWindow {
    void message(const char* text, bool keep, bool priority)
    {
        Original original(g_logAt, g_log);
        if (keep || g_pointing)
            record("log\t\t%s\t%s", keep ? "log" : "hint", field(text));
        combat_message(text, keep, priority);
    }
};

// CChatManager::AddChat(): the lines at the bottom of the adventure map.
static unsigned g_chatAt;
static unsigned char g_chat[5];
static void __cdecl onChat(CChatManager* chat, const char* format, ...)
{
    char text[4096];
    va_list values;
    va_start(values, format);
    text[_vsnprintf(text, sizeof(text) - 1, format, values) < 0 ? sizeof(text) - 1 : strlen(text)] = 0;
    va_end(values);
    record("log\t\tnote\t%s", field(text));
    Original original(g_chatAt, g_chat);
    chat->AddChat("%s", text);
}

static std::vector<Click> g_battleClicks;
static size_t g_placementClicks;

static int combatMain(int id, int x, int y, int part, int keys, int what)
{
    message msg;
    memset(&msg, 0, sizeof(msg));
    msg.id = id;
    msg.codeX = what;
    msg.codeY = part;
    msg.qualifier = keys;
    msg.mouseX = x;
    msg.mouseY = y;
    return gpCombatManager->Main(msg);
}

// Clicks by the player, each at the next turn of a stack of the player's: hexes
// from 0 to 186, the heroes 252 and 253, or other parts of the window.
static bool clickBattle()
{
    std::vector<Click> clicks;
    clicks.swap(g_battleClicks);
    const size_t placement = g_placementClicks;
    g_placementClicks = 0;
    for (size_t i = 0; i < clicks.size(); ++i) {
        findButton(gpCombatManager->mainWindow, clicks[i]);
        int part = clicks[i].part, keys = clicks[i].keys, low = 800, high = 0, top = 600, bottom = 0, x = 0, y = 0;
        for (int turns = 0; ; ++turns) {
            if (i < placement && !gpCombatManager->InPlacementPhase)
                fail("no tactics phase for click %d", part);
            if ((i < placement || !gpCombatManager->InPlacementPhase) && !gpCombatManager->giNextAction
                    && !gpCombatManager->is_computer_action())
                break;
            if (combatMain(MESSAGE_NONE, 0, 0, 0, 0, 0) == MESSAGE_DISPATCH_FORWARD || turns == 100000)
                fail("the player had no turn for click %d", part);
        }
        if (g_showsWindows && i && !(clicks[i - 1].keys & MESSAGE_MODIFIER_RIGHT))
            takeBattle();                   // what the click before did
        if (keys & KEYBOARD) {
            if (!pressKey(clicks[i], gpCombatManager))
                continue;
            if (i + 1 < clicks.size()) fail("the battle ended after click %d", i + 1);
            return true;
        }
        bool ended = false;
        hold(keys);
        if (part < 300) {
            for (y = 0; y < 556; y += 2)
                for (x = 0; x < 800; x += 2)
                    if (gpCombatManager->GetGridIndex(x, y) == part) {
                        low = __min(low, x), high = __max(high, x);
                        top = __min(top, y), bottom = __max(bottom, y);
                    }
            if (high < low)
                fail("the battle has no hex %d", part);
            x = (low + high) / 2, y = (top + bottom) / 2, part = 0;
            gpInputManager->Flush();        // a later move of the pointer would hide this one
            g_pointing = true;
            ended = combatMain(MESSAGE_MOUSE_MOVE, x, y, 0, keys, 0) == MESSAGE_DISPATCH_FORWARD;
            g_pointing = false;
        }
        // The last shot can win on mouse-down. Like the executive, stop
        // there so neither the release nor autoplay can pay the award again.
        if (!ended && (!part || !firstAction(gpCombatManager->mainWindow, part, keys)))
            ended = combatMain(MESSAGE_WIDGET, x, y, part, part ? widgetFlags(keys) : keys,
                               keys & MESSAGE_MODIFIER_RIGHT ? widget::WIDGET_RIGHT_SELECT : widget::WIDGET_SELECT)
                    == MESSAGE_DISPATCH_FORWARD;
        if (!ended && !(keys & MESSAGE_MODIFIER_RIGHT))
            ended = combatMain(MESSAGE_WIDGET, x, y, part, keys,
                               part ? releaseOf(gpCombatManager->mainWindow, part) : widget::WIDGET_DESELECT)
                    == MESSAGE_DISPATCH_FORWARD;
        hold(0);
        if (ended) {
            if (i + 1 < clicks.size()) fail("the battle ended after click %d", i + 1);
            return true;
        }
    }
    return false;
}

// A recorded attack keeps its angle within a hex. A battle may also have
// no clicks at all when the player chose to let the computer finish it.
struct BattlePoint : Click {
    int x, y;
    BattlePoint(int mouseX, int mouseY, int part_, int keys_) : Click(part_, keys_), x(mouseX), y(mouseY) {}
};
static std::vector<std::vector<BattlePoint> > g_playerBattles;
static size_t g_nextBattle;

static bool playBattle(const std::vector<BattlePoint>& clicks)
{
    for (size_t i = 0; ; ++i) {
        int turns = 0;
        while (gpCombatManager->InPlacementPhase || gpCombatManager->giNextAction
                || gpCombatManager->is_computer_action()) {
            if (combatMain(MESSAGE_NONE, 0, 0, 0, 0, 0) == MESSAGE_DISPATCH_FORWARD) {
                if (i < clicks.size()) fail("the battle ended before click %d", i + 1);
                return true;
            }
            if (++turns > 100000) fail("no player's turn in battle");
        }
        if (turns || (i && !(clicks[i - 1].keys & MESSAGE_MODIFIER_RIGHT)))
            takeBattle();
        if (i == clicks.size()) return false;
        BattlePoint click = clicks[i];
        heroWindow* window = gpCombatManager->mainWindow;
        findButton(window, click);
        bool ended = false;
        hold(click.keys);
        if (!click.part) {
            gpInputManager->Flush();
            g_pointing = true;
            ended = combatMain(MESSAGE_MOUSE_MOVE, click.x, click.y, 0, click.keys, 0) == MESSAGE_DISPATCH_FORWARD;
            g_pointing = false;
        }
        int up = click.part ? firstAction(window, click.part, click.keys) : 0;
        for (; !ended && up < actions(click.keys); ++up) {
            const int what = up ? click.part ? releaseOf(window, click.part) : widget::WIDGET_DESELECT
                : click.keys & MESSAGE_MODIFIER_RIGHT ? widget::WIDGET_RIGHT_SELECT : widget::WIDGET_SELECT;
            ended = combatMain(MESSAGE_WIDGET, click.x, click.y, click.part, click.keys, what) == MESSAGE_DISPATCH_FORWARD;
        }
        hold(0);
        if (ended) {
            if (i + 1 < clicks.size()) fail("the battle ended after click %d", i + 1);
            return true;
        }
    }
}

static bool isManager(baseManager* manager, const char* table)
{
    return !strcmp(functionAt(*(unsigned*)manager), table);
}

static bool isMeeting(baseManager* manager) { return isManager(manager, "??_7swapManager@@6B@"); }
static bool isRecruiting(baseManager* manager) { return isManager(manager, "??_7recruitUnit@@6B@"); }

// Clicks for the windows that offer recruits, "inrecruit", in the order in which they open.
static std::vector<std::vector<Click> > g_recruitClicks;
static size_t g_nextRecruit;
// During a recorded map visit, several screens can open in one move.
static std::vector<std::vector<Click> > g_screenClicks;
static size_t g_nextScreen;

// Clicks on the screens of a town and of two heroes that meet, which have
// managers of their own.
static void clickScreen(baseManager* manager)
{
    const bool town = manager == gpTownManager;
    heroWindow* window = town ? (heroWindow*)gpTownManager->townWindow : gpWindowManager->TopWindow();
    std::vector<Click> clicks;
    if (isRecruiting(manager))
        clicks = g_recruitClicks[g_nextRecruit++];
    else {
        if (g_clicks.empty() && g_nextScreen < g_screenClicks.size())
            clicks = g_screenClicks[g_nextScreen++];
        else
            clicks.swap(g_clicks);
        if (!town)
            window = (heroWindow*)((swapManager*)manager)->m_parent;
    }
    record("say\t\twindow\t%s%s", className(*(unsigned*)window).c_str(), textsOf(window).c_str());
    takeWindow(window);
    for (size_t i = 0; i < clicks.size(); ++i) {
        if (i && !(clicks[i - 1].keys & MESSAGE_MODIFIER_RIGHT))
            takeWindow(window);
        findButton(window, clicks[i]);
        if (clicks[i].keys & KEYBOARD) {
            pressKey(clicks[i], manager);
            continue;
        }
        int up = town && clicks[i].part < 44 ? 0 : firstAction(window, clicks[i].part, clicks[i].keys);
        for (; up < actions(clicks[i].keys); ++up) {
            message msg;
            clickMessage(msg, town && clicks[i].part < 44 ? NULL : window, clicks[i].part, clicks[i].keys, up != 0);
            if (town && clicks[i].part < 44) {      // a building: any place where zBuffer has it
                const unsigned short* shown = gpTownManager->townWindow->zBuffer;
                int at = 0;
                while (at < 800 * 374 && shown[at] != clicks[i].part + 1)
                    ++at;
                if (at == 800 * 374)
                    fail("the town shows no building %d", clicks[i].part);
                msg.mouseX = at % 800;
                msg.mouseY = at / 800;
            } else {
                widget* part = partIn(window, clicks[i].part);
                if (!part)
                    fail("the screen has no part %d", clicks[i].part);
                msg.mouseX = window->x + part->x + part->width / 2;
                msg.mouseY = window->y + part->y + part->height / 2;
            }
            if (clicks[i].keys & HOVER) {
                if (up)
                    continue;
                if (!town)
                    fail("only a town tells what is below the pointer");
                msg.id = MESSAGE_MOUSE_MOVE;
                // inputManager writes both pairs on a real mouse move.
                msg.codeX = msg.mouseX;
                msg.codeY = msg.mouseY;
                msg.qualifier &= 0xFFFF;
            }
            hold(clicks[i].keys);
            if (town && g_showsWindows) {
                // Allow normal town redraws, but no animation tick for time
                // spent writing pictures or preparing the next mouse event.
                const unsigned long timer = glTimers[GLOBAL_ANIMATION_TIMER_SLOT];
                glTimers[GLOBAL_ANIMATION_TIMER_SLOT] = GameTime::Get() + 60000;
                manager->Main(msg);
                glTimers[GLOBAL_ANIMATION_TIMER_SLOT] = timer;
            } else
                manager->Main(msg);
            if (clicks[i].keys & HOVER)
                record("log\t\thint\t%s", field(((textWidget*)window->GetWidget(TTownScreenWindow::TOWN_TEXT_ID))->Text.c_str()));
        }
    }
    if (!clicks.empty() && !(clicks.back().keys & MESSAGE_MODIFIER_RIGHT))
        takeWindow(window);
    hold(0);
}

#include "wide_battle.h"

// The main loop of a battle: the computer plays both sides. A window that
// brings its own loop, such as that for recruits, closes at once.
static void fight(executive* loop)
{
    if ((!g_clicks.empty() || g_showsWindows) && (loop->tailManager == gpTownManager || isMeeting(loop->tailManager))) {
        clickScreen(loop->tailManager);
        return;
    }
    if (g_nextRecruit < g_recruitClicks.size() && isRecruiting(loop->tailManager)) {
        clickScreen(loop->tailManager);
        return;
    }
    if (loop->tailManager != gpCombatManager) {
        record("say\t%s\twindow\t%s", "", className(*(unsigned*)loop->tailManager).c_str());
        return;
    }
    record("battle\tbegin\t");
    stacks(true);
    if (g_wideChecks)
        checkWideBattle();
    if (g_showsWindows)
        takeBattle();
    if ((g_nextBattle == g_playerBattles.size() || !playBattle(g_playerBattles[g_nextBattle++]))
            && !clickBattle()) {
        gpCombatManager->autoCombatOn = 1;
        Original original(g_mainLoopAt, g_mainLoop);
        loop->MainLoop();
    }
    stacks(false);
    record("battle\tend\t%d", gpCombatManager->winner);
    leaveBattle();
}

// ----- commands ----------------------------------------------------------

#include "../tables.h"

static unsigned tableVariable(const char* symbol, unsigned)
{
    std::map<std::string, unsigned>::const_iterator i = g_addresses.lower_bound(symbol);
    if (i == g_addresses.end() || strncmp(i->first.c_str(), symbol, strlen(symbol)))
        fail("no variable %s in EraOracle.map", symbol);
    return i->second;
}

static void save(const char* name)
{
    const char* file = name;
#ifdef ORACLE_HOTSEAT
    if (g_playerMenu)
        file = privateSnapshot(name);
#endif
    std::string from = std::string("Games\\") + file;
    if (!gpGame->SaveGame(file, false, false, true, false)
            || !CopyFileA(from.c_str(), (std::string(HERE) + name).c_str(), FALSE))
        fail("cannot save %s (%lu)", name, GetLastError());
}

static FILE* g_commands;
static bool g_busy;     // a command runs, so a main loop is that of a battle

struct Loop {
    void run();
};

// The entrance of object number "nth", from 0, of a kind, in the map's order. In the
// original the chosen hero hides the one that he stands on. Here he is off the map.
static type_point object(int type, int subtype, int nth)
{
    const hero* who = gpGame->GetCurrHero();
    for (int z = 0; z < gpGame->GetNumMapLevels(); ++z)
        for (int y = 0; y < MAP_HEIGHT; ++y)
            for (int x = 0; x < MAP_WIDTH; ++x) {
                const NewmapCell* cell = gpGame->get_cell(type_point(x, y, z));
                if (who && who->get_location() == type_point(x, y, z))
                    continue;
                if (cell->type == type && cell->objectIndex == subtype && cell->is_trigger && nth-- == 0) {
                    record("object\t%d\t%d\t%d", x, y, z);
                    return type_point(x, y, z);
                }
            }
    fail("no such object %d/%d on the map", type, subtype);
    return type_point(0, 0, 0);
}

static void takeTurn(int player)
{
    giCurPlayer = player;
    gpCurPlayer = &gpGame->player[player];
    giCurPlayerBit = 1 << player;
}

// advManager::DoAIEvent() in the turn of the hero's owner, with the hero on the
// move and so off the map, as philAI does it.
static void aiVisit(int id, const type_point& at)
{
    hero* who = gpGame->GetHero(THeroID(id));
    const int before = giCurPlayer;
    const bool mobile = gpAdvManager->bCurHeroMobile;
    if (who->playerOwner < 0)
        fail("hero %d has no player", id);
    gpAdvManager->DemobilizeCurrHero(false, false);
    takeTurn(who->playerOwner);
    gpCurPlayer->currHero = THeroID(id);
    gpAdvManager->MobilizeCurrHero(DURING_HERO_MOVE, false, false);
    gpAdvManager->DoAIEvent(gpGame->get_cell(at), who, at);
    gpAdvManager->DemobilizeCurrHero(false, false);
    takeTurn(before);
    if (mobile)
        gpAdvManager->MobilizeCurrHero(DURING_HERO_MOVE, false, false);
}

static bool is(const char* line, const char* name, int count, int needed)
{
    if (strcmp(line, name))
        return false;
    if (count < needed)
        fail("%s needs %d numbers", name, needed);
    return true;
}

static void scriptsRun();

static void run(char* line)
{
    int n[14] = {0};
    char* rest = strchr(line, ' ');
    if (rest)
        *rest++ = 0;
    else
        rest = line + strlen(line);
    int count = sscanf(rest, "%d %d %d %d %d %d %d %d %d %d %d %d %d %d", n, n + 1, n + 2, n + 3, n + 4, n + 5,
                       n + 6, n + 7, n + 8, n + 9, n + 10, n + 11, n + 12, n + 13);
    if (is(line, "save", 0, 0))
        save(rest);
#ifdef ORACLE_HOTSEAT
    else if (is(line, "save42", 0, 0))
        saveClassic(rest);
#endif
    else if (is(line, "scripts", 0, 0))
        scriptsRun();                    // a recorded move, with no load between moves
    else if (is(line, "fields", 0, 0))
        nameFields((std::string(HERE) + rest).c_str());
    else if (is(line, "dump", 0, 0))
        dump((std::string(HERE) + rest).c_str());
    else if (is(line, "tables", 0, 0))
    {
        recordTables(tableVariable);
        // The port changes the rumours in the list the game reads, not in the file's text.
        for (int i = 0; i < RANDOM_TAVERN_RUMOUR_COUNT; ++i)
            record("table\ttext.RandomTavernText.%d\t%s", i, tableText(cRandomTavernText[i]));
    }
    else if (is(line, "case", 0, 0)) {
        g_written = 0;
        g_recordLimit = CASE_LIMIT;
    }
    else if (is(line, "begin", 0, 0))
        ;
    else if (is(line, "finish", 0, 0)) {
        if (!g_battleClicks.empty())
            fail("there was no battle to click in");
        if (!g_replies.empty())
            fail("a window for a line of text did not open");
        if (g_nextWindow < g_windowClicks.size())
            fail("only %d script windows opened for %d lists of clicks", g_nextWindow, g_windowClicks.size());
        g_windowClicks.clear();
        g_nextWindow = 0;
        if (g_nextRecruit < g_recruitClicks.size())
            fail("only %d windows with recruits opened for %d lists of clicks", g_nextRecruit, g_recruitClicks.size());
        g_recruitClicks.clear();
        g_nextRecruit = 0;
        if (g_nextScreen < g_screenClicks.size())
            fail("only %d town or meeting screens opened for %d lists of clicks", g_nextScreen, g_screenClicks.size());
        g_screenClicks.clear();
        g_nextScreen = 0;
        if (g_nextBattle < g_playerBattles.size())
            fail("only %d battles began for %d recorded battles", g_nextBattle, g_playerBattles.size());
        g_playerBattles.clear();
        g_nextBattle = 0;
        if (g_nextOwn < g_ownClicks.size())
            fail("only %d windows of the game opened for %d lists of clicks", g_nextOwn, g_ownClicks.size());
        g_ownClicks.clear();
        g_nextOwn = 0;
    }
    else if (is(line, "pictures", 0, 0)) {
        namePictures(rest);
        if (gpCurPlayer->currHero != eHeroNone) {
            // In the original the hero may still be an object of the map.
            gpAdvManager->MobilizeCurrHero(DURING_HERO_MOVE, false, false);
            gpAdvManager->cursorVisible = true;
            lookAt(gpGame->GetCurrHero()->get_location());
        }
        redrawMap();
    } else if (is(line, "pointer", count, 2))
        movePointer(n[0], n[1]);
    else if (is(line, "picture", 0, 0)) {
        redrawMap();
        takePicture("map %s", rest);
    } else if (is(line, "view", count, 3))
        lookAt(type_point(n[0], n[1], n[2]));
    else if (is(line, "viewobject", count, 3))
        lookAt(object(n[0], n[1], n[2]));
    else if (is(line, "inscreen", 0, 0)) {
        readClicks(rest);
        g_screenClicks.push_back(g_clicks);
        g_clicks.clear();
    }
    else if (is(line, "inrecruit", 0, 0)) {
        readClicks(rest);
        g_recruitClicks.push_back(g_clicks);
        g_clicks.clear();
    }
    else if (is(line, "inown", 0, 0)) {
        readClicks(rest);
        g_ownClicks.push_back(g_clicks);
        g_clicks.clear();
    }
    else if (is(line, "answer", 0, 0))
        readAnswers(rest);
    else if (is(line, "usual", 1, 1))
        readUsual(rest);
    else if (is(line, "draws", 0, 0)) {
        finishDraws();
        if (*rest && !(g_feeding = readDraws(rest)))
            fail("no draws %s", rest);
    } else if (is(line, "state", count, 3))
        Era::store(Era::Field(n[0]), n[1], n[2]);
    else if (is(line, "spy", count, 8))
        carrySpy(n);
    else if (is(line, "carry", 0, 0))
        carry(rest);
    else if (is(line, "landmark", count, 3)) {          // what the port keeps about a WoG object
        type_point at = object(n[0], n[1], 0);
        for (int i = 2; i < count; ++i)
            Era::store(Era::LandmarkState, ((at.z * 1024 + at.y) * 1024 + at.x) * 8 + i - 2, n[i]);
    }
    else if (is(line, "seed", count, 1))
        SRand(n[0]);
    else if (is(line, "cells", count, 1))               // where the original had the map in memory
        Era::g_mapInMemory = n[0];
    else if (is(line, "select", count, 1))
        gpAdvManager->SetHeroContext(THeroID(n[0]), BETWEEN_HERO_MOVES, false, true);
    else if (is(line, "activehero", count, 1)) {
        if (gpGame->GetCurrHeroId() != n[0] || !gpAdvManager->bCurHeroMobile ||
            !gpGame->GetCurrHero() || gpGame->GetCurrHero()->is_on_map())
            fail("hero %d does not have the movement cursor", n[0]);
    }
    else if (is(line, "visit", count, 3)) {
        type_point at(n[0], n[1], n[2]);
        gpAdvManager->DoEvent(gpGame->get_cell(at), at);
    } else if (is(line, "visitobject", count, 3)) {
        type_point at = object(n[0], n[1], n[2]);
        gpAdvManager->DoEvent(gpGame->get_cell(at), at);
    } else if (is(line, "aivisitobject", count, 4))
        aiVisit(n[0], object(n[1], n[2], n[3]));
    else if (is(line, "aivisit", count, 4))
        aiVisit(n[0], type_point(n[1], n[2], n[3]));
    else if (is(line, "key", count, 1)) {
        Click key(n[0], keysOf(rest));
        pressMapKey(key);
    } else if (is(line, "widecheck", count, 1)) {
        prepareWideBattle(n[0]);
    } else if (is(line, "battle", count, 2) || is(line, "quickbattle", count, 2)) {
        hero* who = gpGame->GetCurrHero();
        armyGroup guards;
        for (int i = 0; i * 2 + 1 < count; ++i) {
            guards.armies[i] = TCreatureType(n[i * 2]);
            guards.numTroops[i] = n[i * 2 + 1];
        }
        gConfig.QuickCombat = *line == 'q';
        // Era::BattleMode puts the option of the plugin into gConfig before each battle.
        if (*line == 'q')
            Era::settings().quickCombatType = gConfig.AutoSpells ? Era::QuickCombatWithSpells : Era::QuickCombatWithoutSpells;
        gpAdvManager->DoCombat(who->get_location(), who, &who->heroArmy, NO_PLAYER, NULL, NULL, &guards);
        gConfig.QuickCombat = 0;
        Era::settings().quickCombatType = Era::ManualCombat;
    } else if (is(line, "mapclick", count, 3)) {
        // The adventure view and pointer have already been restored. Let the
        // game decide what a click here means, as in record_play.h.
        if ((n[2] & ~0x225) || !gpAdvManager->InMapArea(n[0], n[1]))
            fail("invalid recorded click");
        message msg;
        memset(&msg, 0, sizeof(msg));
        msg.id = MESSAGE_MOUSE_MOVE;
        msg.mouseX = n[0];
        msg.mouseY = n[1];
        msg.qualifier = n[2];
        hold(n[2]);
        gpAdvManager->Main(msg);
        for (int up = 0; up < actions(n[2]); ++up) {
            clickMessage(msg, NULL, 0, n[2], up != 0);
            msg.mouseX = n[0];
            msg.mouseY = n[1];
            gpAdvManager->Main(msg);
        }
        hold(0);
    } else if (is(line, "click", count, 3)) {
        type_point at(n[0], n[1], n[2]);
        clickMap(0, keysOf(rest), &at);
    } else if (is(line, "clickobject", count, 3)) {
        type_point at = object(n[0], n[1], n[2]);
        clickMap(0, keysOf(rest), &at);
    } else if (is(line, "hover", count, 3)) {
        hoverMap(type_point(n[0], n[1], n[2]), keysOf(rest));
    } else if (is(line, "hoverobject", count, 3)) {
        hoverMap(object(n[0], n[1], n[2]), keysOf(rest));
    } else if (is(line, "button", count, 1)) {
        clickMap(n[0], keysOf(rest));
    } else if (is(line, "heroscreen", count, 1)) {
        readClicks(strchr(rest, ' ') ? strchr(rest, ' ') : rest + strlen(rest));
        HeroView(THeroID(n[0]), 0, 0, false);
        if (!g_clicks.empty())
            fail("the hero screen did not open");
    } else if (is(line, "townscreen", count, 1)) {
        if (n[0] < 0 || unsigned(n[0]) >= gpGame->townPool.size())
            fail("the map has no town %d", n[0]);
        readClicks(strchr(rest, ' ') ? strchr(rest, ' ') : rest + strlen(rest));
        // A load picks up the active hero. Both adventure-map commands that
        // open a town put the visitor back at the gate before calling View.
        gpAdvManager->DemobilizeCurrHero();
        gpGame->townPool[n[0]].View(0);
        if (!g_clicks.empty())
            fail("the town screen did not open");
    } else if (is(line, "playbattle", 0, 0)) {
        g_playerBattles.push_back(std::vector<BattlePoint>());
    } else if (is(line, "battlepoint", count, 4)) {
        const char* name = strchr(rest, '@');
        const bool field = n[1] < 556 && !name && n[2] == 0;
        const bool control = n[1] >= 556 && (name ? n[2] == 0 && name[1] : n[2] >= 300 && n[2] <= 32767);
        if (g_playerBattles.empty() || (unsigned)n[0] >= 800 || (unsigned)n[1] >= 600 || (n[3] & ~0x225)
                || !(field || control))
            fail("invalid recorded battle click");
        BattlePoint point(n[0], n[1], n[2], n[3]);
        if (name) point.button = name + 1;
        g_playerBattles.back().push_back(point);
    } else if (is(line, "intactics", 0, 0) || is(line, "inbattle", 0, 0)) {
        bool placing = !strcmp(line, "intactics");
        if (g_battleClicks.size() > (placing ? 0 : g_placementClicks))
            fail("expected one intactics before one inbattle");
        readClicks(rest);
        if (g_battleClicks.size() + g_clicks.size() > 32)
            fail("too many battle clicks");
        g_battleClicks.insert(g_battleClicks.end(), g_clicks.begin(), g_clicks.end());
        if (placing)
            g_placementClicks = g_clicks.size();
        g_clicks.clear();
    } else if (is(line, "reply", 0, 0)) {
        g_replies[g_windowClicks.size()] = rest;
        g_windowClicks.push_back(std::vector<Click>(1, Click(DIALOG_RETURN_OK, 0)));
    } else if (is(line, "inwindow", 0, 0)) {
        readClicks(rest);
        g_windowClicks.push_back(g_clicks);
        g_clicks.clear();
    } else if (is(line, "meet", count, 2)) {
        rest = strchr(rest, ' ') + 1;
        readClicks(rest + strcspn(rest, " "));
        gpAdvManager->HeroSwap(gpGame->GetHero(THeroID(n[0])), gpGame->GetHero(THeroID(n[1])));
        if (!g_clicks.empty())
            fail("the heroes did not meet");
    } else if (is(line, "experience", count, 2))
        gpGame->GetHero(THeroID(n[0]))->GiveExperience(n[1], 1, true);
    else if (is(line, "endturn", 0, 0)) {
        do
            gpGame->NextPlayer();
        while (!gpGame->player[giCurPlayer].isHuman);
    } else if (is(line, "computers", 0, 0)) {       // advManager::Main()
        LONG before = used();
        g_patience = g_allowance = 300000;
        gpGame->NextPlayer();
        while (!gpGame->player[giCurPlayer].isHuman) {
            int player = giCurPlayer;
            gpPhilAI->DoAI(player);
            record("computer\t%d", player);
            gpGame->NextPlayer();
        }
        record("played\t%ld", used() - before);
    } else
        fail("unknown command %s", line);
}

// The game goes on without scripts, or without one of them, if they do not load.
// A comparison must not: every module of era.cfg has to run.
static void scriptsRun()
{
    char line[256], name[128];
    int count = 0;
    FILE* file = fopen("era.cfg", "r");
    if (!file)
        fail("no era.cfg beside the program");
    while (fgets(line, sizeof(line), file)) {
        int setting = 0;
        if (sscanf(line, "%127s %d", name, &setting) < 1)
            continue;
        ++count;
        if (!Era::running())
            fail("the scripts of the port do not run, see era.log");
        if (Era::moduleSetting(name) == -1 && setting != -1) {
            // -1 is also a setting (es_letting_go). Only a module that runs takes another one.
            Era::changeModuleSetting(name, 0);
            const bool runs = Era::moduleSetting(name) == 0;
            Era::changeModuleSetting(name, -1);
            if (!runs)
                fail("the module %s of the port does not run, see era.log", name);
        }
    }
    fclose(file);
    record("modules\t%d", count);
}

// executive::MainLoop(): the adventure map is open and waits for the first
// click of the player.
void Loop::run()
{
    char line[4096];
    if (g_busy) {
        fight((executive*)this);
        return;
    }
    scriptsRun();                               // they start anew with every game that is loaded
    if (!g_commands) {
        record("turn\t%lu", GetTickCount() - g_started);
        g_commands = fopen(HERE "commands.txt", "r");
        if (!g_commands)
            fail("no commands");
    }
    while (fgets(line, sizeof(line), g_commands)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!line[0] || line[0] == '#')
            continue;
        record("run\t%lu\t%s", GetTickCount() - g_started, field(line));
        g_patience = g_allowance = 30000;
        g_unanswered.clear();
#ifdef ORACLE_HOTSEAT
        if (!strncmp(line, "loadmenu ", 9)) {
            g_load = line + 9;
            dateMenuSave(g_load.c_str());
            g_menuLoad = true;
            gGameCommand = TMainMenu::LOAD_GAME_ID;
            return;
        }
        if (!strcmp(line, "restart")) {
            g_hotseatRestart = true;
            g_load = "";
            gGameCommand = TMainMenu::RESTART_ID;
            return;
        }
#endif
        if (!strncmp(line, "load ", 5)) {
            // Leave the map as the game's own menu does, and come back.
            keepState();
            g_load = line + 5;
            gGameCommand = TMainMenu::LOAD_GAME_ID;
            return;
        }
        g_busy = true;
        ((executive*)this)->currentManager = gpAdvManager;     // as while it handles a click
        Oracle::run(line);
        g_busy = false;
    }
    if (g_wallpaperDraws % WallpaperGroups || (g_lastWallpaper && !g_wallpaperDraws))
        fail("incomplete wallpaper selection after %u draws", g_wallpaperDraws);
    quit(0);
}

// ----- setting up --------------------------------------------------------

static HANDLE g_main;
static DWORD g_mainId;

static void recordStack(unsigned* stack);

// Milliseconds of processor time this process has used.
static LONG used()
{
    FILETIME start, end, system, user;
    GetProcessTimes(GetCurrentProcess(), &start, &end, &system, &user);
    return (LONG)((*(__int64*)&system + *(__int64*)&user) / 10000);
}

// Waiting counts for a tenth, so that a game that waits forever ends too.
static DWORD WINAPI watch(LPVOID)
{
    LONG last = used(), spent = 0;
    while (InterlockedExchangeAdd((LONG*)&g_patience, -spent) > 0) {
        Sleep(100);
        LONG now = used();
        spent = now - last > 10 ? now - last : 10;
        last = now;
    }
    CONTEXT context;
    context.ContextFlags = CONTEXT_CONTROL;
    SuspendThread(g_main);
    GetThreadContext(g_main, &context);
    record("stuck\t\t%08lX", context.Eip);
    recordStack((unsigned*)context.Esp);
    quit(4);
    return 0;
}

static const char* memoryAt(const MEMORY_BASIC_INFORMATION& memory)
{
    return memory.State == MEM_FREE ? "free" : memory.State == MEM_RESERVE ? "only reserved" : "in use";
}

// "BINKW32.DLL+54DF" for code outside of the program.
static std::string libraryAt(unsigned at)
{
    char text[MAX_PATH + 40], path[MAX_PATH];
    MEMORY_BASIC_INFORMATION memory;
    if (!VirtualQuery((void*)at, &memory, sizeof(memory)))
        return "no memory";
    if (memory.Type != MEM_IMAGE || !GetModuleFileNameA((HMODULE)memory.AllocationBase, path, sizeof(path)))
        sprintf(text, "memory of no library, %s", memoryAt(memory));
    else
        sprintf(text, "%s+%X", strrchr(path, '\\') ? strrchr(path, '\\') + 1 : path,
                at - (unsigned)memory.AllocationBase);
    return text;
}

static LONG WINAPI onCrash(EXCEPTION_POINTERS* problem)
{
    const EXCEPTION_RECORD* what = problem->ExceptionRecord;
    const unsigned at = problem->ContextRecord->Eip;
    char access[100] = "";
    if (what->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && what->NumberParameters >= 2) {
        MEMORY_BASIC_INFORMATION memory;
        const unsigned kind = what->ExceptionInformation[0];
        const bool known = VirtualQuery((void*)what->ExceptionInformation[1], &memory, sizeof(memory)) != 0;
        sprintf(access, ", %s %08lX (%s)", kind == 0 ? "reads" : kind == 1 ? "writes" : "runs",
                (unsigned long)what->ExceptionInformation[1], known ? memoryAt(memory) : "no memory");
    }
    record("fail\tit crashed with %08lX at %08X in %s, %s thread%s, last picture %s", what->ExceptionCode, at,
           at >= g_code && at < g_codeEnd ? readable(functionAt(at)).c_str() : libraryAt(at).c_str(),
           GetCurrentThreadId() == g_mainId ? "the main" : "another", access, g_spriteName);
    recordStack((unsigned*)problem->ContextRecord->Esp);
    quit(5);
    return 0;
}

static void recordStack(unsigned* stack)
{
    for (int i = 0, found = 0; i < 4000 && found < 40; ++i) {
        if (stack[i] > 0x401000 && !IsBadReadPtr((void*)(stack[i] - 5), 5)
                && *(unsigned char*)(stack[i] - 5) == 0xE8 && stack[i] < g_names.rbegin()->first) {
            record("stack\t%08X\t%s", stack[i], functionAt(stack[i]));
            ++found;
        }
    }
}

template <class T> static void* method(T function)
{
    return *(void**)&function;
}

struct Start {
    Start();
} g_start;

// There is no real thinking time in a command file. No matter how long
// a run takes, each seat's first and last minute are the same. Keep both
// saved fields in the snapshot so changes to the timer still compare.
static void replayTurnTime(SYSTEMTIME& now)
{
    static const SYSTEMTIME instant = { 2026, 12, 3, 23, 12, 0, 0, 0 };
    now = instant;
}

Start::Start()
{
    Era::readTurnTime = replayTurnTime;
    g_started = GetTickCount();
    g_records = fopen(HERE "records.txt", "wb");
    if (!g_records)
        ExitProcess(2);
    readMap();
    FILE* file = fopen(HERE "settings.txt", "r");
    char line[600];
    while (file && fgets(line, sizeof(line), file)) {
        char* value = strchr(line, ' ');
        line[strcspn(line, "\r\n")] = 0;
        if (!value)
            continue;
        *value++ = 0;
        if (!strcmp(line, "scenario"))
            strcpy(g_scenario, value);
        else if (!strcmp(line, "difficulty"))
            g_difficulty = atoi(value);
        else if (!strcmp(line, "answer"))
            readAnswers(value);
        else if (!strcmp(line, "seed"))
            g_seed = atoi(value);
        else if (!strcmp(line, "human"))
            g_human = atoi(value);
        else if (!strcmp(line, "chapterbonus"))
            g_chapterBonus = atoi(value);
#ifdef ORACLE_HOTSEAT
        else if (!strcmp(line, "seats"))
            g_seatCount = atoi(value);
        else if (!strcmp(line, "playermenu"))
            g_playerMenu = atoi(value) != 0;
#endif
        else if (!strcmp(line, "random"))
            g_randomMap = atoi(value) != 0;
        else if (!strcmp(line, "preferences"))
            strcpy(g_wanted, value);
        else if (!strcmp(line, "ini")) {
            if (sscanf(value, "Combat.QuickAutoResolve=%d", &g_quickAutoResolve) != 1 &&
                sscanf(value, "Combat.QuickCombatType=%d", &g_quickCombatType) != 1)
                fail("no setting of the port for %s", value);
        } else if (!strcmp(line, "load"))
            g_load = value;
        else if (!strcmp(line, "pictures"))
            namePictures(value);
        else if (!strcmp(line, "restart")) {
            g_testRestart = true;
            if (!SetEnvironmentVariableA("H3ERA_PROFILE", HERE "profile"))
                fail("cannot select the temporary ERA profile");
        } else if (!strcmp(line, "selection"))
            g_selectionDraw = atoi(value);
        else if (!strcmp(line, "loading"))
            g_showsLoading = atoi(value) != 0;
        else if (!strcmp(line, "wallpaper"))
            g_lastWallpaper = !strcmp(value, "last");
        else if (!strcmp(line, "menu")) {
            if (strstr(value, "+wait"))
                g_menuNeedsTime = true;
            run(value);
        }
    }
    if (file)
        fclose(file);
    g_mainMenu = (void*)address("??_7TMainMenu@@6B@");
    g_gameTypes = (void*)address("??_7TGameTypeWindow@@6B@");
    g_heroScreen = (void*)address("??_7THeroScreenWindow@@6B@");
    // hookPrivateRandom in the original records all three sequences,
    // charging the call to the game function that asked for the roll.
    replace(address("?VisualRandom@@YIHHH@Z"), onRandom);
    replace(address("?CombatChoiceRandom@@YIHHH@Z"), onRandom);
    replace(address("?CombatTrackRandom@@YIHHH@Z"), onRandom);
    replace(address("?Random@@YIHHH@Z"), onRandom);
    if (address("?SRandom@@YIHHH@Z") != address("?Random@@YIHHH@Z"))
        replace(address("?SRandom@@YIHHH@Z"), onRandom);
    g_drawNumber = address("?drawNumber@Era@@YAHHH@Z");
    replace(g_drawNumber, onDrawNumber);
    replace(address("?randomApart@Era@@YAHHH@Z"), onRandomApart);
    replace(address("?wallpaperIndex@Era@@YIHAAIH@Z"), onWallpaperIndex);
    replace(address("_rand"), onRand);
    replace(address("?GameRand@@YAHXZ"), onRand);
    g_lastSeed = lastSeed();
    replace(address("?SRand@@YIXH@Z"), onSeed);
    replace(address("?lastSeed@@YIHXZ"), onLastSeed);
    const unsigned dialog = address("?DoNormalDialog@@YIXUTNormalDialogInfo@@@Z");
    if (memcmp((void*)dialog, "\x55\x8B\xEC\x6A\xFF", 5))
        fail("DoNormalDialog() begins in another way than dialogStart()");
    g_dialogRest = dialog + 5;
    replace(dialog, onDialogInfo);
    g_chooseAt = address("?chooseDetails@Era@@YIHPBDPBQBDH1@Z");
    memcpy(g_choose, (void*)g_chooseAt, 5);
    replace(g_chooseAt, onChooseDetails);
    memcpy(g_colorTextBytes, (void*)address(COLOR_TEXT), 5);
    replace(address(COLOR_TEXT), onColorText);
    memcpy(g_pictureTextBytes, (void*)address(PICTURE_TEXT), 5);
    replace(address(PICTURE_TEXT), onPictureText);
    replace(address("?DoModal@heroWindow@@UAEX_N@Z"), method(&Windows::modal));
    replace(address("?DoDialog@heroWindowManager@@QAEHPAVheroWindow@@P6IHAAUmessage@@@ZH@Z"),
            method(&Windows::dialog));
    if (g_showsWindows) {
        replace(address("?DoDialogDraw@heroWindowManager@@QAEHPAVheroWindow@@P6IHAAUmessage@@@Z2H@Z"),
                method(&Windows::dialogDraw));
        g_adventureRedrawAt = address("?CompleteDraw@advManager@@QAEXHHH_N0@Z");
        memcpy(g_adventureRedraw, (void*)g_adventureRedrawAt, sizeof(g_adventureRedraw));
        replace(g_adventureRedrawAt, method(&AdventureDraw::redraw));
        replace(address("?CycleCombatScreen@combatManager@@QAEXXZ"), onCycle);
    }
    replace(address("?DoQuickView@heroWindowManager@@QAEXPAVheroWindow@@@Z"), method(&Windows::quickView));
    g_dispatchOneAt = address("?dispatchOne@Era@@YI_NW4Event@1@ABUListener@1@PBXIPAXI@Z");
    g_dispatchAt = address("?dispatch@Era@@YI_NW4Event@1@PBXIPAXI@Z");
    memcpy(g_dispatch, (void*)g_dispatchAt, 5);
    replace(g_dispatchAt, (void*)onDispatch);
    replace(address("?scriptFailed@Era@@YIXPBD@Z"), onScriptFailed);
    g_loadStateAt = address("?loadState@Era@@YI_NPAVTAbstractFile@@_N@Z");
    memcpy(g_loadState, (void*)g_loadStateAt, 5);
    replace(g_loadStateAt, onLoadState);
    replace(address("?VideoPlay@@YIHHHHHH@Z"), onVideo);
    g_singleAt = address("?DoSinglePlayerWindow@@YIHXZ");
    memcpy(g_single, (void*)g_singleAt, 5);
    replace(g_singleAt, onScenarioWindow);
#ifdef ORACLE_HOTSEAT
    g_pickAt = address("?PickLoadGame@@YIHXZ");
    memcpy(g_pick, (void*)g_pickAt, 5);
#endif
    replace(address("?PickLoadGame@@YIHXZ"), onLoadWindow);
    g_spriteAt = address("?GetSprite@ResourceManager@@YIPAVCSprite@@PBD@Z");
    memcpy(g_sprite, (void*)g_spriteAt, 5);
    replace(g_spriteAt, onSprite);
    g_mainLoopAt = address("?MainLoop@executive@@QAEXXZ");
    memcpy(g_mainLoop, (void*)g_mainLoopAt, 5);
    replace(g_mainLoopAt, method(&Loop::run));
    g_actionAt = address("?ProcessNextAction@combatManager@@QAEHAAUmessage@@_N@Z");
    memcpy(g_action, (void*)g_actionAt, 5);
    replace(g_actionAt, method(&Battle::action));
    g_scriptsAt = address("?beforeAction@Era@@YIXAAVcombatManager@@@Z");
    memcpy(g_scripts, (void*)g_scriptsAt, 5);
    replace(g_scriptsAt, onScripts);
    g_logAt = address("?combat_message@TCombatWindow@@QAEXPBD_N1@Z");
    memcpy(g_log, (void*)g_logAt, 5);
    replace(g_logAt, method(&Log::message));
    g_chatAt = address("?AddChat@CChatManager@@QAAXPBDZZ");
    memcpy(g_chat, (void*)g_chatAt, 5);
    replace(g_chatAt, (void*)onChat);
    replace((unsigned)GetProcAddress(GetModuleHandleA("user32.dll"), "MessageBoxA"), onMessageBox);
    replace((unsigned)GetProcAddress(GetModuleHandleA("winmm.dll"), "timeGetTime"), onClock);
    SetUnhandledExceptionFilter(onCrash);
    g_mainId = GetCurrentThreadId();
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_main,
                    0, FALSE, DUPLICATE_SAME_ACCESS);
    DWORD id;
    CloseHandle(CreateThread(NULL, 0, watch, NULL, 0, &id));
}

}
