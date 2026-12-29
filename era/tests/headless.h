// What the console tests need in place of a player, a screen and fonts, and
// the driver that runs every group of checks in a process of its own: a crash
// ends one group and leaves the others alone.
#include <vector>
#include <string>
#include <stdlib.h>
#include "kb.h"
#include "era_window.h"
#include "era_dialog.h"

namespace Headless {

// Every text the game showed since the last clearing, and the answers for the
// questions to come. A question without an answer gets the first choice or Yes.
static std::vector<std::string> said;
static std::vector<int> answers;
static type_dialog_resource firstIcon = {const_no_resource, 0};
// askPictures is intercepted before it constructs a normal dialog.
static std::vector<type_dialog_resource> lastPictures;
struct TypedLine {
    std::string text;
    bool accepted;
    TypedLine(const char* line, bool ok = true) : text(line), accepted(ok) {}
};
static std::vector<TypedLine> lines;
static bool allowReports;       // a check makes a script fail on purpose
static std::string expectedReport;  // consumed once, with every other error still reported

static bool heard(const char* part)
{
    for (unsigned i = 0; i < said.size(); ++i)
        if (said[i].find(part) != std::string::npos)
            return true;
    return false;
}

static void silence()
{
    said.clear();
    answers.clear();
    lines.clear();
    lastPictures.clear();
    firstIcon.resource = const_no_resource;
    firstIcon.qualifier = 0;
}

static int nextAnswer(int usual)
{
    if (answers.empty())
        return usual;
    int answer = answers.front();
    answers.erase(answers.begin());
    return answer;
}

static int onQuestion(const char* text, int type)
{
    said.push_back(text);
    bool pictures = type == NORMAL_DIALOG_CHOOSE || type == NORMAL_DIALOG_CHOOSE_OPTIONAL;
    bool asks = pictures || type == NORMAL_DIALOG_YESNO || type == NORMAL_DIALOG_OK_CANCEL;
    int usual = pictures ? DIALOG_RETURN_CHOICE_1
        : type == NORMAL_DIALOG_YESNO ? DIALOG_RETURN_ACCEPT : DIALOG_RETURN_OK;
    static heroWindowManager windows;
    if (!gpWindowManager)
        gpWindowManager = &windows;
    gpWindowManager->dialogReturn = asks ? nextAnswer(usual) : usual;
    return gpWindowManager->dialogReturn;
}

static void onDialog(TNormalDialogInfo info)
{
    firstIcon.resource = info.icons[0].m_resource;
    firstIcon.qualifier = info.icons[0].m_qualifier;
    onQuestion(info.dialog_text.c_str(), info.iMBType);
}

// The words under the pictures of a question need fonts and names, which are not loaded.
static int onPictures(const char* text, const std::vector<type_dialog_resource>& pictures, int type, const char (*)[24],
                      Era::PictureLayout)
{
    lastPictures = pictures;
    return onQuestion(text, type);
}

static bool onText(const char* text, const char* title, char* line, int capacity, bool)
{
    said.push_back(text);
    said.push_back(title);
    if (lines.empty()) {
        check(false, "unexpected text input");
        line[0] = 0;
        return false;
    }
    const TypedLine answer = lines.front();
    lines.erase(lines.begin());
    strncpy(line, answer.text.c_str(), capacity - 1);
    line[capacity - 1] = 0;
    return answer.accepted;
}

// An empty folder for the settings of one profile. Every group has a working folder of its
// own; among the temporary files two groups side by side could take the same name.
static bool profileFolder(char* folder)
{
    static int made;
    DWORD length = GetCurrentDirectoryA(MAX_PATH, folder);
    if (!length || length > 150)
        return false;
    // Wine can reuse the process ID of an earlier interrupted run.
    // Leave that run's evidence intact and reserve another empty path.
    for (int attempt = 0; attempt < 1024; ++attempt) {
        sprintf(folder + length, "\\rules-%u-%d", unsigned(GetCurrentProcessId()), ++made);
        if (CreateDirectoryA(folder, NULL))
            return true;
        if (GetLastError() != ERROR_ALREADY_EXISTS)
            return false;
    }
    return false;
}

// A window with rows: the answer is the row from 1, or as many of them from the
// first on where several can be marked. Without one the marks stay as they are.
static void onRows(const Era::Box& box, Era::BoxResult& result)
{
    said.push_back(box.text);
    const bool radio = box.kind == Era::BoxRadio;
    const int answer = nextAnswer(radio ? box.start + 1 : -1);
    for (int i = 0; i < box.count; ++i)
        if (radio || answer >= 0 ? i < answer && (!radio || i == answer - 1) : box.marks[i]) {
            result.marks[i] = true;
            if (!result.reply)
                result.reply = i + 1;
        }
}

// Dialog sizing needs fonts. Popup placement reads the window stack and
// mouse position before DoNormalDialog, also absent in a headless game.
static void onLayout(TNormalDialogInfo&)
{
}

// The map is not on the screen.
struct Unseen {
    void showPlace(type_point, int) {}
    void fitText() {}
};

// An icon resolves both its caption and its sprite before DoNormalDialog.
// Console groups have neither the name tables nor the game archives. Keep
// the exact choice of picture for the assertions. The picture runner loads
// and renders the real graphic.
struct UnseenIcon : type_dialog_icon {
    void select(EGameResource resource, i32 qualifier)
    {
        m_resource = resource;
        m_qualifier = qualifier;
        m_spriteFrameIndex = m_spriteX = m_spriteY = m_spriteHeight = m_spriteWidth = 0;
        m_textX = m_textY = m_textHeight = m_textWidth = 0;
    }
};

// A script that fails, a missing text: the game logs it and goes on, a test
// does not. A single word is only the name of a script that was loaded.
static void __cdecl onReport(const char* message)
{
    if (!expectedReport.empty() && expectedReport == message) {
        expectedReport = "";
        return;
    }
    // The archives are not open here, so the pictures in a text are not found.
    if (strstr(message, " in a text is missing"))
        return;
    if (strchr(message, ' '))
        check(allowReports, message);
}

// The archives are not open here, so any picture may be missing.
static int WINAPI onBox(HWND, const char* text, const char*, unsigned)
{
    check(strstr(text, " could not find the ") != NULL, text);
    return IDOK;
}

// The body of a function becomes a jump to another one of the same type.
static void replace(void* from, void* to)
{
    DWORD old;
    unsigned char* code = static_cast<unsigned char*>(from);
    if (!VirtualProtect(code, 5, PAGE_EXECUTE_READWRITE, &old))
        exit(9);
    code[0] = 0xE9;
    *reinterpret_cast<int*>(code + 1) = static_cast<unsigned char*>(to) - code - 5;
    FlushInstructionCache(GetCurrentProcess(), code, 5);
}

// Require matching free function signatures at the test boundary.
template<class Function, class Replacement> static void replace(Function from, Replacement to)
{
    Function matching = to;
    replace(reinterpret_cast<void*>(from), reinterpret_cast<void*>(matching));
}

// Trainer::advance sends BoxLine directly to showBox, bypassing askText.
static int trainerRequest(const Era::Box& box, Era::BoxResult& result)
{
    memset(&result, 0, sizeof(result));
    if (box.kind == Era::BoxLine)
        result.reply = onText(box.text, box.title, result.line, sizeof(result.line), false) ? 5 : -1;
    else if (box.kind == Era::BoxMessage) {
        said.push_back(box.text);
        result.reply = 1;
    } else {
        check(false, "Unexpected trainer prompt");
        result.reply = -1;
    }
    return result.reply;
}

static void trainerPrompts()
{
    int (*box)(const Era::Box&, Era::BoxResult&) = Era::showBox;
    replace(box, trainerRequest);
}

static void install(bool keepMapCamera = false)
{
    void (*dialog)(TNormalDialogInfo) = DoNormalDialog;
    void (*size)(TNormalDialogInfo&) = CalculateNormalDialogSize;
    void (*position)(TNormalDialogInfo&) = Era::placePopup;
    void (__cdecl *report)(const char*) = Era::report;
    void (*rows)(const Era::Box&, Era::BoxResult&) = Era::rowsBox;
    bool (*text)(const char*, const char*, char*, int, bool) = Era::askText;
    int (*pictures)(const char*, const std::vector<type_dialog_resource>&, int, const char (*)[24],
                    Era::PictureLayout) = Era::askPictures;
    replace(dialog, onDialog);
    replace(size, onLayout);
    replace(position, onLayout);
    replace(report, onReport);
    replace(rows, onRows);
    replace(text, onText);
    replace(pictures, onPictures);
    replace(reinterpret_cast<void*>(MessageBoxA), reinterpret_cast<void*>(onBox));
    union {
        void (advManager::*real)(type_point, int);
        void (Unseen::*idle)(type_point, int);
        void* code;
    } place, nothing;
    place.real = &advManager::showPlace;
    nothing.idle = &Unseen::showPlace;
    if (!keepMapCamera)
        replace(place.code, nothing.code);
    union {
        void (type_dialog_icon::*real)(EGameResource, i32);
        void (UnseenIcon::*idle)(EGameResource, i32);
        void* code;
    } picture, choice;
    picture.real = &type_dialog_icon::set;
    choice.idle = &UnseenIcon::select;
    replace(picture.code, choice.code);
    // Custom pictures can also call fitText directly.
    union {
        void (type_dialog_icon::*real)();
        void (Unseen::*idle)();
        void* code;
    } words, none;
    words.real = &type_dialog_icon::fitText;
    none.idle = &Unseen::fitText;
    replace(words.code, none.code);
    gbNoSound = 1;
}

// ----- groups ---------------------------------------------------------------

struct Group {
    const char* name;
    void (*run)();
    const char* modules;        // the rules of the group, NULL for those of core.cfg
};

struct Count {
    int checks, failures;
};
static Count* s_counts;         // shared with the driver, one for each group
static int s_group;

static void counted(int checks, int failures)
{
    if (s_counts) {
        s_counts[s_group].checks = checks;
        s_counts[s_group].failures = failures;
    }
}

// What looks like return addresses, for the driver to name.
static void printCallers(const CONTEXT& at)
{
    const unsigned* stack = reinterpret_cast<const unsigned*>(at.Esp);
    for (int i = 0, found = 0; i < 400 && found < 12 && !IsBadReadPtr(stack + i, 4); ++i) {
        const unsigned char* code = reinterpret_cast<const unsigned char*>(stack[i]);
        if (stack[i] > 0x401000 && stack[i] < 0x700000 && !IsBadReadPtr(code - 6, 6)
            && (code[-5] == 0xE8 || code[-2] == 0xFF || code[-3] == 0xFF || code[-6] == 0xFF)) {
            printf("FROM %08x\n", stack[i]);
            ++found;
        }
    }
    fflush(stdout);
}

static LONG WINAPI onCrash(EXCEPTION_POINTERS* what)
{
    const CONTEXT& at = *what->ContextRecord;
    printf("CRASH %08lx at %08lx, address %08lx\n", what->ExceptionRecord->ExceptionCode, at.Eip,
           what->ExceptionRecord->NumberParameters > 1 ? what->ExceptionRecord->ExceptionInformation[1] : 0);
    printCallers(at);
    TerminateProcess(GetCurrentProcess(), 3);
    return EXCEPTION_EXECUTE_HANDLER;
}

enum { PATIENCE = 60000 };      // milliseconds for one group

// Tells where a group is that does not end.
static DWORD WINAPI watch(void* checked)
{
    Sleep(PATIENCE);
    CONTEXT at;
    at.ContextFlags = CONTEXT_CONTROL;
    SuspendThread(checked);
    if (GetThreadContext(checked, &at)) {
        printf("CRASH 0 at %08lx, no end\n", at.Eip);
        printCallers(at);
    }
    TerminateProcess(GetCurrentProcess(), 5);
    return 0;
}

static void startWatch()
{
    HANDLE self;
    DWORD id;
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &self, 0, FALSE, DUPLICATE_SAME_ACCESS);
    CloseHandle(CreateThread(NULL, 0, watch, self, 0, &id));
}

// The name of the function at an address, from the linker's map.
static std::string nameAt(const std::string& map, unsigned address)
{
    FILE* file = fopen(map.c_str(), "r");
    char line[2048], symbol[1600], best[1600] = "?";
    unsigned nearest = 0, segment, offset, base;
    while (file && fgets(line, sizeof(line), file))
        if (sscanf(line, " %x:%x %1599s %x", &segment, &offset, symbol, &base) == 4
            && base <= address && base > nearest) {
            nearest = base;
            strcpy(best, symbol);
        }
    if (file)
        fclose(file);
    return best;
}

static std::string outputOf(const std::string& folder)
{
    return folder + "\\run.log";
}

// What a failed group printed: its failures, or where it crashed and after what.
static void tell(const std::string& folder, const std::string& map)
{
    enum { LONGEST = 40 };      // the rest is in run.log
    int told = 0;
    FILE* file = fopen(outputOf(folder).c_str(), "r");
    char line[4096], last[4096] = "";
    while (file && fgets(line, sizeof(line), file)) {
        line[strcspn(line, "\r\n")] = 0;
        unsigned code, at;
        if (sscanf(line, "CRASH %x at %x", &code, &at) == 2)
            printf("    %s, %s, after \"%s\"\n", line, nameAt(map, at).c_str(), last);
        else if (sscanf(line, "FROM %x", &at) == 1)
            printf("        from %08x %s\n", at, nameAt(map, at).c_str());
        else if (!strncmp(line, "FAIL", 4)) {
            if (told++ < LONGEST)
                printf("    %s\n", line);
        } else if (*line)
            strcpy(last, line);
    }
    if (told > LONGEST)
        printf("    and %d more in %s\n", told - LONGEST, outputOf(folder).c_str());
    if (file)
        fclose(file);
}

// The archives of the mods, from where the launcher has them if nothing else is said.
static void findResources()
{
    if (getenv("H3ERA_RESOURCES"))
        return;
    const char* home = getenv("WINEHOMEDIR");       // \??\Z:\home\name
    const char* data = getenv("XDG_DATA_HOME");
    std::string path = data ? std::string("Z:") + data : home && strlen(home) > 4 ? std::string(home + 4) + "\\.local\\share" : "";
    for (unsigned i = 0; i < path.size(); ++i)
        if (path[i] == '/')
            path[i] = '\\';
    path += "\\h3era\\resources";
    if (GetFileAttributesA((path + "\\Mods").c_str()) != DWORD(-1))
        SetEnvironmentVariableA("H3ERA_RESOURCES", path.c_str());
    else
        printf("No archives of the mods in %s, set H3ERA_RESOURCES (era/README.md)\n", path.c_str());
}

struct Job {
    HANDLE process;
    int group;
    DWORD started;
};

// Runs the groups side by side, each in a folder of its own.
static int runAll(const Group* groups, int count, const char* only)
{
    char self[MAX_PATH], home[MAX_PATH], name[64];
    GetModuleFileNameA(NULL, self, sizeof(self));
    GetCurrentDirectoryA(sizeof(home), home);
    std::string map(self);
    map.replace(map.size() - 4, 4, ".map");
    sprintf(name, "EraIntegration-%lu", GetCurrentProcessId());
    HANDLE shared = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, count * sizeof(Count), name);
    const Count* counts = static_cast<Count*>(MapViewOfFile(shared, FILE_MAP_READ, 0, 0, 0));
    if (!counts)
        return 4;
    const char* setting = getenv("ERA_JOBS");
    int jobs = setting ? atoi(setting) : 4;
    if (jobs < 1)
        jobs = 1;
    if (jobs > 16)
        jobs = 16;
    std::vector<Job> running;
    std::vector<int> result(count, -1);
    std::vector<DWORD> spent(count, DWORD(0));
    CreateDirectoryA("groups", NULL);
    findResources();
    int next = 0, i;
    while (next < count || !running.empty()) {
        while (next < count && int(running.size()) < jobs) {
            int group = next++;
            if (only && strcmp(only, groups[group].name))
                continue;
            std::string folder = std::string(home) + "\\groups\\" + groups[group].name;
            CreateDirectoryA(folder.c_str(), NULL);
            SECURITY_ATTRIBUTES inherit = { sizeof(inherit), NULL, TRUE };
            HANDLE log = CreateFileA(outputOf(folder).c_str(), GENERIC_WRITE, FILE_SHARE_READ, &inherit,
                                     CREATE_ALWAYS, 0, NULL);
            STARTUPINFOA start = { sizeof(start) };
            start.dwFlags = STARTF_USESTDHANDLES;
            start.hStdOutput = start.hStdError = log;
            PROCESS_INFORMATION process;
            std::string command = std::string("\"") + self + "\" --group " + groups[group].name + " " + name;
            if (!CreateProcessA(NULL, const_cast<char*>(command.c_str()), NULL, NULL, TRUE, 0, NULL,
                                folder.c_str(), &start, &process)) {
                printf("Cannot start group %s\n", groups[group].name);
                return 4;
            }
            CloseHandle(log);
            CloseHandle(process.hThread);
            Job job = { process.hProcess, group, GetTickCount() };
            running.push_back(job);
        }
        Sleep(20);
        for (i = 0; i < int(running.size()); ++i) {
            const Job job = running[i];
            DWORD code;
            spent[job.group] = GetTickCount() - job.started;
            if (WaitForSingleObject(job.process, 0) != WAIT_OBJECT_0) {
                if (spent[job.group] < PATIENCE + 30000)
                    continue;
                TerminateProcess(job.process, 5);
                WaitForSingleObject(job.process, 5000);
            }
            GetExitCodeProcess(job.process, &code);
            result[job.group] = code;
            CloseHandle(job.process);
            running.erase(running.begin() + i--);
        }
    }
    int checks = 0, failures = 0, broken = 0, ran = 0;
    for (i = 0; i < count; ++i) {
        if (result[i] < 0)
            continue;
        ++ran;
        checks += counts[i].checks;
        failures += counts[i].failures;
        const char* state = result[i] == 0 ? "ok" : result[i] == 1 ? "FAIL" : result[i] == 5 ? "FAIL (no end)" : "FAIL (crash)";
        broken += result[i] > 1;
        printf("%-14s %-20s %5d checks, %d failed, %.1f s\n", state, groups[i].name, counts[i].checks,
               counts[i].failures, spent[i] / 1000.0);
        if (result[i])
            tell(std::string(home) + "\\groups\\" + groups[i].name, map);
    }
    printf("%d/%d game checks passed in %d groups", checks - failures, checks, ran);
    if (broken)
        printf(", %d of them did not finish", broken);
    printf("\n");
    return ran && !failures && !broken ? 0 : 1;
}

static bool openCounts(const char* name)
{
    HANDLE shared = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name);
    s_counts = shared ? static_cast<Count*>(MapViewOfFile(shared, FILE_MAP_ALL_ACCESS, 0, 0, 0)) : NULL;
    return s_counts != NULL;
}

}
