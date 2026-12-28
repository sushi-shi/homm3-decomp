// A probe inside the original HEROES3.EXE (Complete 4.0), loaded by
// launch.exe. It replaces entries of the program's import table, never its
// code (only FEEL_RANDOM does, below), and does two things.
//
// It writes what the game does, with the time of each event, to the file
// FEEL_LOG names: messages read, copies to the screen, sounds and movies.
// The port writes the same lines (src/Platform/Trace.h). Miles gets a
// sound device that plays nothing and notes when its first audible sample
// would be heard, so no run of the probe can make a sound.
//
// With FEEL_REPLAY it plays a replay of the port (InputReplay.h) on the
// port's virtual clock: the clock starts at 1000000 and moves by a
// millisecond when the game finds no message and by the length of a
// sleep. The original then does the same work at the same game time as the
// port and its pictures can be compared pixel by pixel. "shot" lines copy
// the screen, unconverted, to FEEL_SHOTS<name>.565.
#define WIN32_LEAN_AND_MEAN
#define CINTERFACE
#include <windows.h>
#include <mmsystem.h>
#include <ddraw.h>
#include <dsound.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// --- The log ---------------------------------------------------------------

static CRITICAL_SECTION g_lock;
static HANDLE g_log = INVALID_HANDLE_VALUE;
static char g_text[1 << 16];
static int g_used;
static LONGLONG g_flushed;
static LONGLONG g_frequency = 10000000;

static LONGLONG microseconds(void)
{
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return g_frequency == 10000000 ? now.QuadPart / 10 : now.QuadPart * 1000000 / g_frequency;
}

static void flushLog(void)
{
    DWORD written;
    if (g_log != INVALID_HANDLE_VALUE && g_used)
        WriteFile(g_log, g_text, g_used, &written, NULL);
    g_used = 0;
}

static int g_virtual;
static volatile DWORD g_now = 1000000;

static void eventAt(LONGLONG when, const char* format, ...)
{
    va_list arguments;
    if (g_log == INVALID_HANDLE_VALUE)
        return;
    EnterCriticalSection(&g_lock);
    if (g_used > (int)sizeof(g_text) - 1024)
        flushLog();
    g_used += snprintf(g_text + g_used, 64, "%lld %lu ", when, g_virtual ? g_now : timeGetTime());
    va_start(arguments, format);
    g_used += vsnprintf(g_text + g_used, 900, format, arguments);
    va_end(arguments);
    g_text[g_used++] = '\n';
    if (when - g_flushed > 250000) {
        flushLog();
        g_flushed = when;
    }
    LeaveCriticalSection(&g_lock);
}

#define event(...) eventAt(microseconds(), __VA_ARGS__)

// --- The virtual clock ------------------------------------------------------

static const DWORD kStart = 1000000;
static int g_queries;
static long long g_date = 946684800LL;  // 2000-01-01 UTC
static DWORD g_mainThread;
static volatile int g_mainWaits;

static int onMain(void)
{
    return !g_mainThread || GetCurrentThreadId() == g_mainThread;
}

static DWORD ticks(void)
{
    if (onMain() && ++g_queries >= 10000) {
        ++g_now;
        g_queries = 0;
    }
    return g_now;
}

static DWORD WINAPI myTimeGetTime(void)
{
    return g_virtual ? ticks() : timeGetTime();
}

static void WINAPI mySleep(DWORD ms)
{
    DWORD until;
    if (!g_virtual) {
        Sleep(ms);
        return;
    }
    if (onMain()) {
        g_now += ms;
        g_queries = 0;
        if (ms)
            Sleep(0);
        return;
    }
    // The main thread's waits move the clock; where it waits for this one,
    // the clock goes to the end of the sleep, as in the port.
    for (until = g_now + ms; (LONG)(g_now - until) < 0; Sleep(1))
        if (g_mainWaits)
            g_now = until;
}

static void WINAPI myEnterCriticalSection(CRITICAL_SECTION* section)
{
    if (!g_virtual || !onMain() || TryEnterCriticalSection(section)) {
        if (!g_virtual || !onMain())
            EnterCriticalSection(section);
        return;
    }
    g_mainWaits = 1;
    EnterCriticalSection(section);
    g_mainWaits = 0;
}

static void clockTime(SYSTEMTIME* result)
{
    FILETIME file;
    ULONGLONG since = (ULONGLONG)(g_date + g_now / 1000 + 11644473600LL) * 10000000;
    file.dwLowDateTime = (DWORD)since;
    file.dwHighDateTime = (DWORD)(since >> 32);
    FileTimeToSystemTime(&file, result);
}

static void WINAPI myGetLocalTime(SYSTEMTIME* result)
{
    g_virtual ? clockTime(result) : GetLocalTime(result);
}

static void WINAPI myGetSystemTime(SYSTEMTIME* result)
{
    g_virtual ? clockTime(result) : GetSystemTime(result);
}

static DWORD WINAPI myGetTimeZoneInformation(TIME_ZONE_INFORMATION* zone)
{
    if (!g_virtual)
        return GetTimeZoneInformation(zone);
    memset(zone, 0, sizeof(*zone));
    return TIME_ZONE_ID_UNKNOWN;
}

// Every file is as old as the clock is, so that lists of saved games repeat.
static BOOL WINAPI myGetFileTime(HANDLE file, FILETIME* created, FILETIME* read, FILETIME* written)
{
    SYSTEMTIME time;
    if (!GetFileTime(file, created, read, written) || !g_virtual)
        return GetFileTime(file, created, read, written);
    clockTime(&time);
    if (created)
        SystemTimeToFileTime(&time, created);
    if (read)
        SystemTimeToFileTime(&time, read);
    if (written)
        SystemTimeToFileTime(&time, written);
    return TRUE;
}

// --- The replay ---------------------------------------------------------------

enum Kind { MOVE, LEFT_DOWN, LEFT_UP, RIGHT_DOWN, RIGHT_UP, KEY_DOWN, KEY_UP, SHOT, EXIT,
            FOCUS_LOST, FOCUS_GAINED, ADVANCE, CLOSE };

struct Action {
    DWORD time;
    enum Kind kind;
    int x, y;
    char name[64];
};

static struct Action* g_actions;
static int g_actionCount, g_nextAction;
static MSG g_queue[64];
static int g_head, g_tail;
static HWND g_window;
static int g_mouseX = 400, g_mouseY = 300;
static int g_leftDown, g_rightDown;
static unsigned char g_down[256], g_toggled[256];
static char g_shots[MAX_PATH];
static IDirectDrawSurface* g_primary;
static HRESULT(WINAPI* g_unlock)(IDirectDrawSurface*, void*);  // the surface's own

struct Key { const char* name; unsigned char vk, scan, extended; };
static const struct Key kKeys[] = {
    { "Escape", 0x1B, 0x01, 0 }, { "-", 0xBD, 0x0C, 0 }, { "=", 0xBB, 0x0D, 0 },
    { "Backspace", 0x08, 0x0E, 0 }, { "Tab", 0x09, 0x0F, 0 }, { "[", 0xDB, 0x1A, 0 },
    { "]", 0xDD, 0x1B, 0 }, { "Return", 0x0D, 0x1C, 0 }, { "Left Ctrl", VK_CONTROL, 0x1D, 0 },
    { ";", 0xBA, 0x27, 0 }, { "'", 0xDE, 0x28, 0 }, { "`", 0xC0, 0x29, 0 },
    { "Left Shift", VK_SHIFT, 0x2A, 0 }, { "\\", 0xDC, 0x2B, 0 }, { ",", 0xBC, 0x33, 0 },
    { ".", 0xBE, 0x34, 0 }, { "/", 0xBF, 0x35, 0 }, { "Left Alt", VK_MENU, 0x38, 0 },
    { "Space", 0x20, 0x39, 0 }, { "F1", 0x70, 0x3B, 0 }, { "F2", 0x71, 0x3C, 0 },
    { "F3", 0x72, 0x3D, 0 }, { "F4", 0x73, 0x3E, 0 }, { "F5", 0x74, 0x3F, 0 },
    { "F6", 0x75, 0x40, 0 }, { "F7", 0x76, 0x41, 0 }, { "F8", 0x77, 0x42, 0 },
    { "F9", 0x78, 0x43, 0 }, { "F10", 0x79, 0x44, 0 }, { "Home", 0x24, 0x47, 1 },
    { "Up", 0x26, 0x48, 1 }, { "PageUp", 0x21, 0x49, 1 }, { "Left", 0x25, 0x4B, 1 },
    { "Right", 0x27, 0x4D, 1 }, { "End", 0x23, 0x4F, 1 }, { "Down", 0x28, 0x50, 1 },
    { "PageDown", 0x22, 0x51, 1 }, { "Insert", 0x2D, 0x52, 1 }, { "Delete", 0x2E, 0x53, 1 },
};
static const unsigned char kLetterScan[26] = {
    0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32,
    0x31, 0x18, 0x19, 0x10, 0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C,
};

static int findKey(const char* name, struct Key* key)
{
    int i;
    if (name[0] && !name[1]) {
        char c = name[0] >= 'a' && name[0] <= 'z' ? name[0] - 32 : name[0];
        key->name = name;
        key->extended = 0;
        key->vk = c;
        if (c >= 'A' && c <= 'Z') {
            key->scan = kLetterScan[c - 'A'];
            return 1;
        }
        if (c >= '0' && c <= '9') {
            key->scan = c == '0' ? 0x0B : 0x02 + (c - '1');
            return 1;
        }
    }
    for (i = 0; i < (int)(sizeof(kKeys) / sizeof(kKeys[0])); ++i) {
        if (!strcmp(kKeys[i].name, name)) {
            *key = kKeys[i];
            return 1;
        }
    }
    return 0;
}

static void post(UINT id, WPARAM w, LPARAM l)
{
    MSG* message = &g_queue[g_tail++ % 64];
    memset(message, 0, sizeof(*message));
    message->hwnd = g_window;
    message->message = id;
    message->wParam = w;
    message->lParam = l;
    message->time = g_now;
    message->pt.x = g_mouseX;
    message->pt.y = g_mouseY;
}

static WPARAM buttons(void)
{
    return (g_leftDown ? MK_LBUTTON : 0) | (g_rightDown ? MK_RBUTTON : 0)
        | (g_down[VK_SHIFT] ? MK_SHIFT : 0) | (g_down[VK_CONTROL] ? MK_CONTROL : 0);
}

static void move(int x, int y)
{
    g_mouseX = x;
    g_mouseY = y;
    post(WM_MOUSEMOVE, buttons(), MAKELPARAM(x, y));
}

static void press(int right, int down, int x, int y)
{
    static int valid, lastRight, lastX, lastY;
    static DWORD last;
    DWORD now = g_now;
    int doubled;
    if (x != g_mouseX || y != g_mouseY)
        move(x, y);
    *(right ? &g_rightDown : &g_leftDown) = down;
    if (!down) {
        post(right ? WM_RBUTTONUP : WM_LBUTTONUP, buttons(), MAKELPARAM(x, y));
        return;
    }
    doubled = valid && lastRight == right && now - last <= 500 && abs(x - lastX) <= 2
        && abs(y - lastY) <= 2;
    valid = !doubled;
    lastRight = right;
    last = now;
    lastX = x;
    lastY = y;
    post(right ? (doubled ? WM_RBUTTONDBLCLK : WM_RBUTTONDOWN)
               : (doubled ? WM_LBUTTONDBLCLK : WM_LBUTTONDOWN), buttons(), MAKELPARAM(x, y));
}

static void pressKey(const char* name, int down)
{
    struct Key key;
    LPARAM parameter;
    if (!findKey(name, &key)) {
        event("error unknown key %s", name);
        return;
    }
    parameter = 1 | (key.scan << 16) | (key.extended ? 1 << 24 : 0);
    if (down && g_down[key.vk])
        parameter |= 1 << 30;
    if (!down)
        parameter |= 0xC0000000;
    g_down[key.vk] = down;
    post(down ? WM_KEYDOWN : WM_KEYUP, key.vk, parameter);
}

static void shoot(const char* name)
{
    char path[2 * MAX_PATH];
    DDSURFACEDESC description;
    HANDLE file;
    DWORD written;
    DWORD header[4];
    int y;
    if (!g_shots[0] || !g_primary) {
        event("error no screen for shot %s", name);
        return;
    }
    memset(&description, 0, sizeof(description));
    description.dwSize = sizeof(description);
    if (IDirectDrawSurface_Lock(g_primary, NULL, &description, DDLOCK_WAIT | DDLOCK_READONLY,
                                NULL) != DD_OK) {
        event("error the screen does not lock for shot %s", name);
        return;
    }
    // Width, height and the red and green masks, then the rows.
    header[0] = description.dwWidth;
    header[1] = description.dwHeight;
    header[2] = description.ddpfPixelFormat.dwRBitMask;
    header[3] = description.ddpfPixelFormat.dwGBitMask;
    snprintf(path, sizeof(path), "%s%s.565", g_shots, name);
    file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    WriteFile(file, header, sizeof(header), &written, NULL);
    for (y = 0; y < (int)header[1]; ++y)
        WriteFile(file, (char*)description.lpSurface + y * description.lPitch, header[0] * 2,
                  &written, NULL);
    CloseHandle(file);
    g_unlock(g_primary, NULL);
    event("shot %s", name);
}

static void runReplay(void)
{
    DWORD now = ticks() - kStart;
    while (g_nextAction < g_actionCount && g_actions[g_nextAction].time <= now) {
        const struct Action* action = &g_actions[g_nextAction++];
        switch (action->kind) {
        case MOVE: move(action->x, action->y); break;
        case LEFT_DOWN: press(0, 1, action->x, action->y); break;
        case LEFT_UP: press(0, 0, action->x, action->y); break;
        case RIGHT_DOWN: press(1, 1, action->x, action->y); break;
        case RIGHT_UP: press(1, 0, action->x, action->y); break;
        case KEY_DOWN: pressKey(action->name, 1); break;
        case KEY_UP: pressKey(action->name, 0); break;
        case SHOT: shoot(action->name); break;
        case FOCUS_LOST: post(WM_ACTIVATEAPP, 0, 0); break;
        case FOCUS_GAINED: post(WM_ACTIVATEAPP, 1, 0); break;
        case ADVANCE: g_now += action->x; g_queries = 0; break;
        case CLOSE: post(WM_CLOSE, 0, 0); break;
        case EXIT:
            event("exit %d", action->x);
            flushLog();
            TerminateProcess(GetCurrentProcess(), action->x);
        }
    }
}

static void addAction(DWORD time, enum Kind kind, int x, int y, const char* name)
{
    struct Action* action;
    if (g_actionCount % 256 == 0)
        g_actions = realloc(g_actions, (g_actionCount + 256) * sizeof(*g_actions));
    action = &g_actions[g_actionCount++];
    memset(action, 0, sizeof(*action));
    action->time = time;
    action->kind = kind;
    action->x = x;
    action->y = y;
    snprintf(action->name, sizeof(action->name), "%s", name);
}

static int readReplay(const char* path)
{
    char line[512];
    DWORD previous = 0;
    FILE* file = fopen(path, "r");
    if (!file)
        return 0;
    while (fgets(line, sizeof(line), file)) {
        char time[32], verb[32], rest[256] = "";
        int x = 0, y = 0, i;
        static const struct { const char* verb; enum Kind kind; } kVerbs[] = {
            { "move", MOVE }, { "left-down", LEFT_DOWN }, { "left-up", LEFT_UP },
            { "right-down", RIGHT_DOWN }, { "right-up", RIGHT_UP }, { "exit", EXIT },
            { "advance", ADVANCE }, { "focus-lost", FOCUS_LOST }, { "focus-gained", FOCUS_GAINED },
            { "close", CLOSE }, { "shot", SHOT }, { "key-down", KEY_DOWN }, { "key-up", KEY_UP },
        };
        if (line[0] == '#' || sscanf(line, "%31s %31s %255[^\r\n]", time, verb, rest) < 2)
            continue;
        previous = time[0] == '+' ? previous + atoi(time + 1) : (DWORD)atoi(time);
        sscanf(rest, "%d %d", &x, &y);
        if (!strcmp(verb, "shot") || !strncmp(verb, "key", 3)) {
            // One name, in quotes if it holds spaces; the character a key
            // types is the port's own.
            char* end;
            if (rest[0] == '"') {
                memmove(rest, rest + 1, strlen(rest));
                end = strchr(rest, '"');
            } else {
                end = strpbrk(rest, " \t");
            }
            if (end)
                *end = 0;
        }
        if (!strcmp(verb, "date")) {
            g_date = atoll(rest);
            continue;
        }
        if (!strcmp(verb, "click")) {
            addAction(previous, LEFT_DOWN, x, y, "");
            addAction(previous, LEFT_UP, x, y, "");
            continue;
        }
        if (!strcmp(verb, "key")) {
            addAction(previous, KEY_DOWN, 0, 0, rest);
            addAction(previous, KEY_UP, 0, 0, rest);
            continue;
        }
        for (i = 0; i < (int)(sizeof(kVerbs) / sizeof(kVerbs[0])); ++i) {
            if (!strcmp(kVerbs[i].verb, verb)) {
                addAction(previous, kVerbs[i].kind, x, y, rest);
                break;
            }
        }
        if (i == (int)(sizeof(kVerbs) / sizeof(kVerbs[0])))
            event("error unknown action %s", verb);
    }
    fclose(file);
    return 1;
}

// --- Messages -------------------------------------------------------------------

static void logMessage(const MSG* message)
{
    int x = (short)LOWORD(message->lParam);
    int y = (short)HIWORD(message->lParam);
    switch (message->message) {
    case WM_MOUSEMOVE: event("in move %d %d", x, y); break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: event("in left-down %d %d", x, y); break;
    case WM_LBUTTONUP: event("in left-up %d %d", x, y); break;
    case WM_RBUTTONDOWN:
    case WM_RBUTTONDBLCLK: event("in right-down %d %d", x, y); break;
    case WM_RBUTTONUP: event("in right-up %d %d", x, y); break;
    case WM_KEYDOWN: event("in key-down %d", (int)(message->lParam >> 16 & 0xff)); break;
    case WM_KEYUP: event("in key-up %d", (int)(message->lParam >> 16 & 0xff)); break;
    case WM_ACTIVATEAPP: event("in focus %d", (int)message->wParam); break;
    }
}

// Under a replay the window system's own input stays outside; what
// Windows needs answered (painting, the window's own life) is answered
// here, between two pumps of the game.
static void hostMessages(void)
{
    MSG message;
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        if ((message.message >= WM_KEYFIRST && message.message <= WM_KEYLAST)
            || (message.message >= WM_MOUSEFIRST && message.message <= WM_MOUSELAST))
            continue;
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
}

static BOOL replayMessage(MSG* message)
{
    if (g_head == g_tail) {
        hostMessages();
        runReplay();
    }
    if (g_head == g_tail)
        return FALSE;
    *message = g_queue[g_head++ % 64];
    logMessage(message);
    return TRUE;
}

// FEEL_STALLS, as the port's HOMM3_FEEL_STALLS (src/Platform/Trace.h).
static char g_stallText[2048];
static const char* g_stalls = g_stallText;

static void stall(void)
{
    static DWORD started;
    int after, length, read;
    if (!started)
        started = GetTickCount();
    if (sscanf(g_stalls, "%d:%d%n", &after, &length, &read) != 2
        || GetTickCount() - started < (DWORD)after)
        return;
    g_stalls += read;
    event("stall %d", length);
    Sleep(length);
}

static BOOL WINAPI myPeekMessageA(MSG* message, HWND window, UINT first, UINT last, UINT remove)
{
    BOOL found;
    if (!g_virtual || !onMain()) {
        found = PeekMessageA(message, window, first, last, remove);
        if (found && (remove & PM_REMOVE))
            logMessage(message);
        if (!found && onMain())
            stall();
        return found;
    }
    if (replayMessage(message))
        return TRUE;
    ++g_now;
    g_queries = 0;
    return FALSE;
}

static BOOL WINAPI myGetMessageA(MSG* message, HWND window, UINT first, UINT last)
{
    if (!g_virtual)
        return GetMessageA(message, window, first, last);
    while (!replayMessage(message))
        mySleep(10);
    return message->message != WM_QUIT;
}

static BOOL WINAPI myGetCursorPos(POINT* point)
{
    if (!g_virtual)
        return GetCursorPos(point);
    point->x = g_mouseX;
    point->y = g_mouseY;
    return TRUE;
}

static BOOL WINAPI myScreenToClient(HWND window, POINT* point)
{
    return g_virtual ? TRUE : ScreenToClient(window, point);
}

static SHORT WINAPI myGetKeyState(int key)
{
    if (!g_virtual)
        return GetKeyState(key);
    return (g_down[key & 255] ? (SHORT)0x8000 : 0) | g_toggled[key & 255];
}

static BOOL WINAPI myIsIconic(HWND window)
{
    return g_virtual ? FALSE : IsIconic(window);
}

static WNDPROC g_procedure;

// The game's window procedure without the window system's focus changes,
// which a replay gives itself.
static LRESULT CALLBACK windowProcedure(HWND window, UINT id, WPARAM w, LPARAM l)
{
    if (g_virtual && id == WM_ACTIVATEAPP && !w)
        return 0;
    if (!g_virtual && id == WM_ACTIVATEAPP)
        event("in focus %d", (int)w);
    return g_procedure(window, id, w, l);
}

static ATOM WINAPI myRegisterClassA(const WNDCLASSA* original)
{
    WNDCLASSA copy = *original;
    g_procedure = copy.lpfnWndProc;
    copy.lpfnWndProc = windowProcedure;
    return RegisterClassA(&copy);
}

static HWND WINAPI myCreateWindowExA(DWORD ex, LPCSTR name, LPCSTR title, DWORD style, int x, int y,
                                     int w, int h, HWND parent, HMENU menu, HINSTANCE instance,
                                     void* parameter)
{
    HWND window;
    g_mainThread = GetCurrentThreadId();
    window = CreateWindowExA(ex, name, title, style, x, y, w, h, parent, menu, instance, parameter);
    if (!g_window)
        g_window = window;
    event("window %d %d", w, h);
    return window;
}

static int WINAPI myMessageBoxA(HWND window, LPCSTR text, LPCSTR caption, UINT type)
{
    event("error message box: %.300s", text);
    flushLog();
    return IDOK;
}

// --- The screen ------------------------------------------------------------------

typedef HRESULT(WINAPI* Create)(IDirectDraw*, DDSURFACEDESC*, IDirectDrawSurface**, IUnknown*);
typedef HRESULT(WINAPI* Copy)(IDirectDrawSurface*, RECT*, IDirectDrawSurface*, RECT*, DWORD, DDBLTFX*);
typedef HRESULT(WINAPI* Unlock)(IDirectDrawSurface*, void*);
static Create g_create;
static Copy g_copy;

static void* replaceSlot(void** slot, void* with)
{
    DWORD protection;
    void* old = *slot;
    if (old == with)
        return NULL;
    VirtualProtect(slot, sizeof(*slot), PAGE_READWRITE, &protection);
    *slot = with;
    VirtualProtect(slot, sizeof(*slot), protection, &protection);
    return old;
}

static HRESULT WINAPI myCopy(IDirectDrawSurface* to, RECT* toRect, IDirectDrawSurface* from,
                             RECT* fromRect, DWORD flags, DDBLTFX* effects)
{
    HRESULT result;
    LONGLONG before;
    if (to != g_primary)
        return g_copy(to, toRect, from, fromRect, flags, effects);
    before = microseconds();
    result = g_copy(to, toRect, from, fromRect, flags, effects);
    if (toRect)
        event("draw %ld %ld %ld %ld %d", toRect->left, toRect->top, toRect->right, toRect->bottom,
              (int)(microseconds() - before));
    else
        event("draw 0 0 800 600 %d", (int)(microseconds() - before));
    return result;
}

static HRESULT WINAPI myUnlock(IDirectDrawSurface* surface, void* pixels)
{
    HRESULT result = g_unlock(surface, pixels);
    if (surface == g_primary)
        event("draw 0 0 800 600 0");
    return result;
}

static HRESULT WINAPI myCreateSurface(IDirectDraw* draw, DDSURFACEDESC* description,
                                      IDirectDrawSurface** surface, IUnknown* outer)
{
    HRESULT result = g_create(draw, description, surface, outer);
    if (result == DD_OK) {
        void* old;
        if (description->ddsCaps.dwCaps & DDSCAPS_PRIMARYSURFACE) {
            DDPIXELFORMAT format;
            format.dwSize = sizeof(format);
            g_primary = *surface;
            IDirectDrawSurface_GetPixelFormat(g_primary, &format);
            event("screen %lu bits, red %lx, green %lx, blue %lx", format.dwRGBBitCount,
                  format.dwRBitMask, format.dwGBitMask, format.dwBBitMask);
        }
        old = replaceSlot((void**)&(*surface)->lpVtbl->Blt, myCopy);
        if (old)
            g_copy = (Copy)old;
        old = replaceSlot((void**)&(*surface)->lpVtbl->Unlock, myUnlock);
        if (old)
            g_unlock = (Unlock)old;
    }
    return result;
}

static HRESULT WINAPI myDirectDrawCreate(GUID* driver, IDirectDraw** draw, IUnknown* outer)
{
    HRESULT result = DirectDrawCreate(driver, draw, outer);
    if (result == DD_OK) {
        void* old = replaceSlot((void**)&(*draw)->lpVtbl->CreateSurface, myCreateSurface);
        if (old)
            g_create = (Create)old;
    }
    return result;
}

// --- Sounds -------------------------------------------------------------------------
//
// A sound is named by the length of its file and a checksum of its start,
// which the port computes alike.

static FARPROC miles(const char* name)
{
    return GetProcAddress(GetModuleHandleA("MSS32.DLL"), name);
}

struct Sample {
    void* sample;
    unsigned size, sum;
    // Under a replay a sample's progress is reckoned as the port does
    // (src/Platform/Sdl3/Audio.cpp), in frames of a 44100 Hz output.
    ULONGLONG rate, frames, begun, paused;
    int loops, playing, stopped;
};
static struct Sample g_samples[32];
static DWORD g_opened;

static struct Sample* sampleOf(void* handle)
{
    int i;
    for (i = 0; i < 31; ++i) {
        if (!g_samples[i].sample)
            g_samples[i].sample = handle;
        if (g_samples[i].sample == handle)
            break;
    }
    return &g_samples[i];
}

static ULONGLONG outputFrame(void)
{
    return (ULONGLONG)(ticks() - g_opened) * 44100 / 1000;
}

static int sounds(const struct Sample* sample)
{
    ULONGLONG at = sample->stopped ? sample->paused : outputFrame();
    return sample->playing
        && (sample->loops <= 0
            || (at - sample->begun) * sample->rate / 44100 < sample->frames * sample->loops);
}

// The rate and the length in frames of a RIFF WAVE file, 4-bit IMA ADPCM
// or PCM.
static void measure(struct Sample* sample, const unsigned char* wave)
{
    unsigned at, end = 8 + *(const unsigned*)(wave + 4);
    unsigned format = 1, channels = 1, block = 1, bits = 8;
    for (at = 12; at + 8 <= end; at += 8 + ((*(const unsigned*)(wave + at + 4) + 1) & ~1u)) {
        unsigned length = *(const unsigned*)(wave + at + 4);
        const unsigned char* body = wave + at + 8;
        if (!memcmp(wave + at, "fmt ", 4)) {
            format = *(const unsigned short*)body;
            channels = *(const unsigned short*)(body + 2);
            sample->rate = *(const unsigned*)(body + 4);
            block = *(const unsigned short*)(body + 12);
            bits = *(const unsigned short*)(body + 14);
        } else if (!memcmp(wave + at, "data", 4)) {
            if (length > end - at - 8)
                length = end - at - 8;
            if (format == 17) {
                unsigned header = 4 * channels, rest = length % block;
                sample->frames = (ULONGLONG)(length / block) * (1 + (block - header) / header * 8)
                    + (rest >= header ? 1 + (rest - header) / header * 8 : 0);
            } else {
                sample->frames = length / (bits / 8) / channels;
            }
            return;
        }
    }
}

#define MILES(name, type) static type real; if (!real) real = (type)miles(name)
typedef void(WINAPI* Call1)(void*);
typedef void(WINAPI* Call2)(void*, int);

static int WINAPI mySetSampleFile(void* sample, const unsigned char* wave, int block)
{
    typedef int(WINAPI * Function)(void*, const void*, int);
    MILES("_AIL_set_sample_file@12", Function);
    unsigned size = 8 + *(const unsigned*)(wave + 4), sum = 2166136261u, i;
    for (i = 0; i < size && i < 2048; ++i)
        sum = (sum ^ wave[i]) * 16777619u;
    sampleOf(sample)->size = size;
    sampleOf(sample)->sum = sum;
    sampleOf(sample)->playing = 0;
    measure(sampleOf(sample), wave);
    return real(sample, wave, block);
}

static int WINAPI myOpenDriver(void** driver, void* wave, int device, void* format)
{
    typedef int(WINAPI * Function)(void**, void*, int, void*);
    MILES("_AIL_waveOutOpen@16", Function);
    g_opened = g_now;
    return real(driver, wave, device, format);
}

static void WINAPI myInitSample(void* sample)
{
    MILES("_AIL_init_sample@4", Call1);
    sampleOf(sample)->playing = 0;
    sampleOf(sample)->loops = 1;
    sampleOf(sample)->stopped = 0;
    real(sample);
}

static void WINAPI mySetLoops(void* sample, int count)
{
    MILES("_AIL_set_sample_loop_count@8", Call2);
    sampleOf(sample)->loops = count;
    real(sample, count);
}

static int WINAPI mySampleStatus(void* sample)
{
    typedef int(WINAPI * Function)(void*);
    MILES("_AIL_sample_status@4", Function);
    if (!g_virtual)
        return real(sample);
    if (!sample)
        return 0;
    return !sounds(sampleOf(sample)) ? 2 : sampleOf(sample)->stopped ? 8 : 4;
}

static void WINAPI myStopSample(void* sample)
{
    MILES("_AIL_stop_sample@4", Call1);
    if (sounds(sampleOf(sample))) {
        sampleOf(sample)->paused = outputFrame();
        sampleOf(sample)->stopped = 1;
    }
    real(sample);
}

static void WINAPI myResumeSample(void* sample)
{
    MILES("_AIL_resume_sample@4", Call1);
    struct Sample* entry = sampleOf(sample);
    if (entry->stopped)
        entry->begun += outputFrame() - entry->paused;
    entry->stopped = 0;
    real(sample);
}

static void sampleEvent(const char* what, void* sample)
{
    int i;
    for (i = 0; i < 32; ++i) {
        if (g_samples[i].sample == sample && g_samples[i].size) {
            event("%s %d %u-%08x", what, i, g_samples[i].size, g_samples[i].sum);
            return;
        }
    }
}

static void WINAPI myStartSample(void* sample)
{
    MILES("_AIL_start_sample@4", Call1);
    sampleEvent("sound", sample);
    sampleOf(sample)->playing = 1;
    sampleOf(sample)->stopped = 0;
    sampleOf(sample)->begun = outputFrame();
    real(sample);
}

static void WINAPI myEndSample(void* sample)
{
    MILES("_AIL_end_sample@4", Call1);
    sampleEvent("sound-end", sample);
    sampleOf(sample)->playing = 0;
    real(sample);
}

static void* WINAPI myOpenStream(void* driver, const char* name, int memory)
{
    typedef void*(WINAPI * Function)(void*, const char*, int);
    MILES("_AIL_open_stream@12", Function);
    LONGLONG before = microseconds();
    void* stream = real(driver, name, memory);
    event("music-open %d %s", (int)(microseconds() - before), name);
    return stream;
}

static void WINAPI myStartStream(void* stream)
{
    MILES("_AIL_start_stream@4", Call1);
    event("music");
    real(stream);
}

static void WINAPI myPauseStream(void* stream, int on)
{
    MILES("_AIL_pause_stream@8", Call2);
    event("music-pause %d", on);
    real(stream, on);
}

static void WINAPI mySetStreamVolume(void* stream, int volume)
{
    MILES("_AIL_set_stream_volume@8", Call2);
    event("music-volume %d", volume);
    real(stream, volume);
}

// The device: a DirectSound whose buffer plays into nothing at the speed
// of its format. Miles mixes ahead of its play position; the first sample
// that is not silent is heard when that position reaches it.
struct Buffer {
    IDirectSoundBuffer face;
    IDirectSoundBufferVtbl table;
    LONG references;
    unsigned char* memory;
    DWORD size;
    WAVEFORMATEX format;
    int primary, playing;
    LONGLONG begun;
    LONGLONG silentSince;
    int silent;
};

static struct { IDirectSound face; IDirectSoundVtbl table; } g_sound;

static DWORD position(struct Buffer* buffer)
{
    LONGLONG frames;
    if (!buffer->playing || !buffer->size)
        return 0;
    frames = (microseconds() - buffer->begun) * buffer->format.nSamplesPerSec / 1000000;
    return (DWORD)(frames * buffer->format.nBlockAlign % buffer->size);
}

static HRESULT WINAPI bufferQuery(IDirectSoundBuffer* self, REFIID id, void** result)
{
    *result = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI bufferAddRef(IDirectSoundBuffer* self) { return ++((struct Buffer*)self)->references; }
static ULONG WINAPI bufferRelease(IDirectSoundBuffer* self) { return --((struct Buffer*)self)->references; }
static HRESULT WINAPI bufferCaps(IDirectSoundBuffer* self, DSBCAPS* caps)
{
    caps->dwFlags = DSBCAPS_LOCSOFTWARE;
    caps->dwBufferBytes = ((struct Buffer*)self)->size;
    caps->dwUnlockTransferRate = caps->dwPlayCpuOverhead = 0;
    return DS_OK;
}
static HRESULT WINAPI bufferPosition(IDirectSoundBuffer* self, DWORD* play, DWORD* write)
{
    struct Buffer* buffer = (struct Buffer*)self;
    DWORD at = position(buffer);
    if (play)
        *play = at;
    // A driver of the time wrote about 10 ms ahead of what it played.
    if (write)
        *write = buffer->size
            ? (at + buffer->format.nSamplesPerSec / 100 * buffer->format.nBlockAlign) % buffer->size : 0;
    return DS_OK;
}
static HRESULT WINAPI bufferFormat(IDirectSoundBuffer* self, WAVEFORMATEX* format, DWORD size, DWORD* used)
{
    if (format)
        memcpy(format, &((struct Buffer*)self)->format, size < sizeof(*format) ? size : sizeof(*format));
    if (used)
        *used = sizeof(WAVEFORMATEX);
    return DS_OK;
}
static HRESULT WINAPI bufferLong(IDirectSoundBuffer* self, LONG* value) { *value = 0; return DS_OK; }
static HRESULT WINAPI bufferFrequency(IDirectSoundBuffer* self, DWORD* value)
{
    *value = ((struct Buffer*)self)->format.nSamplesPerSec;
    return DS_OK;
}
static HRESULT WINAPI bufferStatus(IDirectSoundBuffer* self, DWORD* status)
{
    *status = ((struct Buffer*)self)->playing ? DSBSTATUS_PLAYING | DSBSTATUS_LOOPING : 0;
    return DS_OK;
}
static HRESULT WINAPI bufferInitialize(IDirectSoundBuffer* self, IDirectSound* sound, const DSBUFFERDESC* d)
{
    return DSERR_ALREADYINITIALIZED;
}
static HRESULT WINAPI bufferLock(IDirectSoundBuffer* self, DWORD at, DWORD bytes, void** first,
                                 DWORD* firstBytes, void** second, DWORD* secondBytes, DWORD flags)
{
    struct Buffer* buffer = (struct Buffer*)self;
    if (flags & DSBLOCK_ENTIREBUFFER)
        bytes = buffer->size;
    if (flags & DSBLOCK_FROMWRITECURSOR)
        bufferPosition(self, NULL, &at);
    *first = buffer->memory + at;
    *firstBytes = min(bytes, buffer->size - at);
    if (second)
        *second = bytes > *firstBytes ? buffer->memory : NULL;
    if (secondBytes)
        *secondBytes = bytes - *firstBytes;
    return DS_OK;
}
static HRESULT WINAPI bufferPlay(IDirectSoundBuffer* self, DWORD a, DWORD b, DWORD flags)
{
    struct Buffer* buffer = (struct Buffer*)self;
    if (!buffer->playing) {
        buffer->playing = 1;
        buffer->begun = microseconds();
        event("device %s %lu bytes, %lu Hz, %d bytes a frame", buffer->primary ? "primary" : "buffer",
              buffer->size, buffer->format.nSamplesPerSec, buffer->format.nBlockAlign);
    }
    return DS_OK;
}
static HRESULT WINAPI bufferSetPosition(IDirectSoundBuffer* self, DWORD at) { return DS_OK; }
static HRESULT WINAPI bufferSetFormat(IDirectSoundBuffer* self, const WAVEFORMATEX* format)
{
    memcpy(&((struct Buffer*)self)->format, format, sizeof(PCMWAVEFORMAT));
    return DS_OK;
}
static HRESULT WINAPI bufferSetLong(IDirectSoundBuffer* self, LONG value) { return DS_OK; }
static HRESULT WINAPI bufferSetFrequency(IDirectSoundBuffer* self, DWORD value) { return DS_OK; }
static HRESULT WINAPI bufferStop(IDirectSoundBuffer* self)
{
    ((struct Buffer*)self)->playing = 0;
    return DS_OK;
}
static void listen(struct Buffer* buffer, const unsigned char* bytes, DWORD count, DWORD play,
                   LONGLONG now)
{
    DWORD i;
    int perSecond = buffer->format.nSamplesPerSec * buffer->format.nBlockAlign;
    DWORD ahead = ((DWORD)(bytes - buffer->memory) + buffer->size - play) % buffer->size;
    for (i = 0; i + 1 < count; i += 2) {
        int loud = abs(*(const short*)(bytes + i)) > 8;
        LONGLONG when = now + (LONGLONG)(ahead + i) * 1000000 / perSecond;
        if (loud) {
            // Silence of 30 ms before it makes a sound's start.
            if (when - buffer->silentSince > 30000)
                event("heard %lld", when);
            buffer->silentSince = when;
        }
    }
}
static HRESULT WINAPI bufferUnlock(IDirectSoundBuffer* self, void* first, DWORD firstBytes,
                                   void* second, DWORD secondBytes)
{
    struct Buffer* buffer = (struct Buffer*)self;
    if (buffer->playing && buffer->format.wBitsPerSample == 16) {
        LONGLONG now = microseconds();
        DWORD play = position(buffer);
        listen(buffer, first, firstBytes, play, now);
        if (second && secondBytes)
            listen(buffer, second, secondBytes, play, now);
    }
    return DS_OK;
}
static HRESULT WINAPI bufferRestore(IDirectSoundBuffer* self) { return DS_OK; }

static HRESULT WINAPI soundQuery(IDirectSound* self, REFIID id, void** result)
{
    *result = NULL;
    return E_NOINTERFACE;
}
static ULONG WINAPI soundAddRef(IDirectSound* self) { return 2; }
static ULONG WINAPI soundRelease(IDirectSound* self) { return 1; }
static HRESULT WINAPI soundCreateBuffer(IDirectSound* self, const DSBUFFERDESC* description,
                                        IDirectSoundBuffer** result, IUnknown* outer)
{
    struct Buffer* buffer = calloc(1, sizeof(*buffer));
    static const IDirectSoundBufferVtbl table = {
        bufferQuery, bufferAddRef, bufferRelease, bufferCaps, bufferPosition, bufferFormat,
        bufferLong, bufferLong, bufferFrequency, bufferStatus, bufferInitialize, bufferLock,
        bufferPlay, bufferSetPosition, bufferSetFormat, bufferSetLong, bufferSetLong,
        bufferSetFrequency, bufferStop, bufferUnlock, bufferRestore,
    };
    buffer->table = table;
    buffer->face.lpVtbl = &buffer->table;
    buffer->references = 1;
    buffer->primary = (description->dwFlags & DSBCAPS_PRIMARYBUFFER) != 0;
    buffer->size = buffer->primary ? 32768 : description->dwBufferBytes;
    buffer->memory = calloc(1, buffer->size);
    if (description->lpwfxFormat) {
        memcpy(&buffer->format, description->lpwfxFormat, sizeof(PCMWAVEFORMAT));
    } else {
        buffer->format.wFormatTag = 1;
        buffer->format.nChannels = 2;
        buffer->format.nSamplesPerSec = 22050;
        buffer->format.wBitsPerSample = 16;
        buffer->format.nBlockAlign = 4;
        buffer->format.nAvgBytesPerSec = 88200;
    }
    *result = &buffer->face;
    return DS_OK;
}
static HRESULT WINAPI soundCaps(IDirectSound* self, DSCAPS* caps)
{
    DWORD size = caps->dwSize;
    memset(caps, 0, size);
    caps->dwSize = size;
    caps->dwFlags = DSCAPS_PRIMARYSTEREO | DSCAPS_PRIMARY16BIT | DSCAPS_SECONDARYSTEREO
        | DSCAPS_SECONDARY16BIT | DSCAPS_CONTINUOUSRATE;
    caps->dwMinSecondarySampleRate = 4000;
    caps->dwMaxSecondarySampleRate = 48000;
    caps->dwPrimaryBuffers = 1;
    return DS_OK;
}
static HRESULT WINAPI soundDuplicate(IDirectSound* self, IDirectSoundBuffer* from, IDirectSoundBuffer** to)
{
    return DSERR_UNSUPPORTED;
}
static HRESULT WINAPI soundLevel(IDirectSound* self, HWND window, DWORD level) { return DS_OK; }
static HRESULT WINAPI soundCompact(IDirectSound* self) { return DS_OK; }
static HRESULT WINAPI soundSpeaker(IDirectSound* self, DWORD* value) { *value = 4; return DS_OK; }
static HRESULT WINAPI soundSetSpeaker(IDirectSound* self, DWORD value) { return DS_OK; }
static HRESULT WINAPI soundInitialize(IDirectSound* self, const GUID* id) { return DS_OK; }

static HRESULT WINAPI myDirectSoundCreate(const GUID* driver, IDirectSound** result, IUnknown* outer)
{
    static const IDirectSoundVtbl table = {
        soundQuery, soundAddRef, soundRelease, soundCreateBuffer, soundCaps, soundDuplicate,
        soundLevel, soundCompact, soundSpeaker, soundSetSpeaker, soundInitialize,
    };
    g_sound.table = table;
    g_sound.face.lpVtbl = &g_sound.table;
    *result = &g_sound.face;
    event("device created");
    return DS_OK;
}

static FARPROC WINAPI milesGetProcAddress(HMODULE module, LPCSTR name)
{
    if ((ULONG_PTR)name > 0xffff && !strcmp(name, "DirectSoundCreate"))
        return (FARPROC)myDirectSoundCreate;
    return GetProcAddress(module, name);
}

// --- Movies ---------------------------------------------------------------------------
//
// Under a replay the libraries themselves decide when a frame is due, from
// the virtual clock (libraryTime). Only a Smacker movie with sound follows
// its sound, which plays in real time, so its frames are due at the movie's
// rate from its opening instead.

struct Movie { void* handle; ULONGLONG due; unsigned frame; };
static struct Movie g_movies[8];

static struct Movie* movie(void* handle, int make)
{
    int i;
    for (i = 0; i < 8; ++i)
        if (g_movies[i].handle == handle)
            return &g_movies[i];
    for (i = 0; make && i < 8; ++i) {
        if (!g_movies[i].handle) {
            g_movies[i].handle = handle;
            g_movies[i].due = (ULONGLONG)g_now * 1000;
            return &g_movies[i];
        }
    }
    return &g_movies[7];
}

// timeGetTime for the two libraries: only the game's own question whether a
// frame is due moves the clock on.
static DWORD WINAPI libraryTime(void)
{
    return g_now;
}

// The track the movie follows, -1 for none (SMACKW32.DLL 0x10007874).
static int followsSound(void* smack)
{
    return *(int*)((char*)smack + 0x444) != -1;
}

static FARPROC smacker(const char* name) { return GetProcAddress(GetModuleHandleA("SMACKW32.DLL"), name); }
static FARPROC bink(const char* name) { return GetProcAddress(GetModuleHandleA("BINKW32.DLL"), name); }

static unsigned* WINAPI mySmackOpen(const char* name, unsigned flags, unsigned extra)
{
    static unsigned*(WINAPI * real)(const char*, unsigned, unsigned);
    unsigned* smack;
    if (!real)
        real = (void*)smacker("_SmackOpen@12");
    smack = real(name, flags, extra);
    if (smack) {
        struct Movie* clip = movie(smack, 1);
        int rate = (int)smack[4];
        clip->frame = rate > 0 ? rate * 1000 : rate < 0 ? -rate * 10 : 100000;
        event("movie %u %u %u %u", smack[1], smack[2], smack[3], clip->frame);
    }
    return smack;
}
static void WINAPI mySmackClose(void* smack)
{
    static Call1 real;
    if (!real)
        real = (Call1)smacker("_SmackClose@4");
    memset(movie(smack, 0), 0, sizeof(struct Movie));
    event("movie-end");
    real(smack);
}
static unsigned WINAPI mySmackWait(void* smack)
{
    static unsigned(WINAPI * real)(void*);
    if (!real)
        real = (void*)smacker("_SmackWait@4");
    if (!g_virtual)
        return real(smack);
    if (followsSound(smack))
        return (ULONGLONG)ticks() * 1000 < movie(smack, 0)->due;
    ticks();
    return real(smack);
}
static void WINAPI mySmackNextFrame(void* smack)
{
    static Call1 real;
    if (!real)
        real = (Call1)smacker("_SmackNextFrame@4");
    real(smack);
    movie(smack, 0)->due += movie(smack, 0)->frame;
}
static unsigned WINAPI mySmackDoFrame(void* smack)
{
    static unsigned(WINAPI * real)(void*);
    if (!real)
        real = (void*)smacker("_SmackDoFrame@4");
    event("movie-frame %u", ((unsigned*)smack)[221]);
    return real(smack);
}

static unsigned* WINAPI myBinkOpen(const char* name, unsigned flags)
{
    static unsigned*(WINAPI * real)(const char*, unsigned);
    unsigned* clip;
    if (!real)
        real = (void*)bink("_BinkOpen@8");
    clip = real(name, flags);
    if (clip) {
        // The game's BINKW32.DLL: width, height, frames, the frame to show,
        // the rate's numerator and denominator.
        event("movie %u %u %u %u", clip[0], clip[1], clip[2],
              (unsigned)(1000000ull * clip[5] / clip[4]));
    }
    return clip;
}
static void WINAPI myBinkClose(void* clip)
{
    static Call1 real;
    if (!real)
        real = (Call1)bink("_BinkClose@4");
    event("movie-end");
    real(clip);
}
static int WINAPI myBinkWait(void* clip)
{
    static int(WINAPI * real)(void*);
    if (!real)
        real = (void*)bink("_BinkWait@4");
    if (g_virtual)
        ticks();
    return real(clip);
}
static void WINAPI myBinkNextFrame(void* clip)
{
    static Call1 real;
    if (!real)
        real = (Call1)bink("_BinkNextFrame@4");
    real(clip);
}
static int WINAPI myBinkDoFrame(void* clip)
{
    static int(WINAPI * real)(void*);
    if (!real)
        real = (void*)bink("_BinkDoFrame@4");
    event("movie-frame %u", ((unsigned*)clip)[3]);
    return real(clip);
}

// --- The random numbers --------------------------------------------------------------
//
// FEEL_RANDOM writes a line for each seed and draw of the C runtime's rand:
// the state after it and the program's addresses on the stack. Two calls of
// Complete 4.0 are redirected, at the addresses of its rand and srand.

static unsigned* randomState(void)
{
    char* data = ((char*(__cdecl*)(void))0x0061D303)();  // _getptd
    return (unsigned*)(data + 0x14);
}

static void randomEvent(const char* what, unsigned state, const unsigned* stack)
{
    char text[128] = "";
    int i, found = 0;
    for (i = 0; i < 64 && found < 5; ++i)
        if (stack[i] > 0x00401000 && stack[i] < 0x0063A000)
            snprintf(text + 9 * found++, 10, " %08x", stack[i]);
    event("%s %08x%s", what, state, text);
}

static int __cdecl myRand(void)
{
    unsigned* state = randomState();
    *state = *state * 214013u + 2531011u;
    randomEvent("random", *state, (const unsigned*)__builtin_frame_address(0) + 1);
    return *state >> 16 & 0x7fff;
}

static void __cdecl mySrand(unsigned seed)
{
    *randomState() = seed;
    randomEvent("seed", seed, (const unsigned*)__builtin_frame_address(0) + 1);
}

static void jump(DWORD from, void* to)
{
    DWORD protection;
    unsigned char* code = (unsigned char*)from;
    VirtualProtect(code, 5, PAGE_EXECUTE_READWRITE, &protection);
    code[0] = 0xE9;
    *(DWORD*)(code + 1) = (DWORD)to - (from + 5);
    VirtualProtect(code, 5, protection, &protection);
}

// --- A map cell off the map ----------------------------------------------------------
//
// town::update_shipyard looks for a boat at 0x005BF2C3 even where an inland
// town got its shipyard by a cheat and has no place for one. Whether that
// read crashes depends on what lies beside the map in memory. Where it
// would, the game reads an empty cell instead.

static LONG CALLBACK offTheMap(EXCEPTION_POINTERS* exception)
{
    static char empty[64];
    if (exception->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION
        || exception->ContextRecord->Eip != 0x005BF2C3)
        return EXCEPTION_CONTINUE_SEARCH;
    event("off-the-map");
    exception->ContextRecord->Edx = (DWORD)empty;
    exception->ContextRecord->Eax = 0;
    return EXCEPTION_CONTINUE_EXECUTION;
}

// --- The import table ---------------------------------------------------------------------

struct Hook { const char* name; void* function; };
static const struct Hook kGame[] = {
    { "timeGetTime", myTimeGetTime }, { "Sleep", mySleep }, { "GetLocalTime", myGetLocalTime },
    { "GetSystemTime", myGetSystemTime }, { "GetFileTime", myGetFileTime }, { "GetTimeZoneInformation", myGetTimeZoneInformation },
    { "PeekMessageA", myPeekMessageA }, { "GetMessageA", myGetMessageA },
    { "GetCursorPos", myGetCursorPos }, { "ScreenToClient", myScreenToClient },
    { "GetKeyState", myGetKeyState }, { "IsIconic", myIsIconic },
    { "RegisterClassA", myRegisterClassA }, { "CreateWindowExA", myCreateWindowExA },
    { "MessageBoxA", myMessageBoxA }, { "DirectDrawCreate", myDirectDrawCreate },
    { "_AIL_set_sample_file@12", mySetSampleFile }, { "_AIL_start_sample@4", myStartSample },
    { "_AIL_waveOutOpen@16", myOpenDriver }, { "_AIL_init_sample@4", myInitSample },
    { "_AIL_set_sample_loop_count@8", mySetLoops }, { "_AIL_sample_status@4", mySampleStatus },
    { "_AIL_stop_sample@4", myStopSample }, { "_AIL_resume_sample@4", myResumeSample },
    { "EnterCriticalSection", myEnterCriticalSection },
    { "_AIL_end_sample@4", myEndSample }, { "_AIL_open_stream@12", myOpenStream },
    { "_AIL_start_stream@4", myStartStream }, { "_AIL_pause_stream@8", myPauseStream },
    { "_AIL_set_stream_volume@8", mySetStreamVolume },
    { "_SmackOpen@12", mySmackOpen }, { "_SmackClose@4", mySmackClose },
    { "_SmackWait@4", mySmackWait }, { "_SmackNextFrame@4", mySmackNextFrame },
    { "_SmackDoFrame@4", mySmackDoFrame },
    { "_BinkOpen@8", myBinkOpen }, { "_BinkClose@4", myBinkClose }, { "_BinkWait@4", myBinkWait },
    { "_BinkNextFrame@4", myBinkNextFrame }, { "_BinkDoFrame@4", myBinkDoFrame },
    { NULL, NULL },
};
static const struct Hook kMiles[] = {
    { "GetProcAddress", milesGetProcAddress }, { NULL, NULL },
};

static const struct Hook kMovies[] = {
    { "timeGetTime", libraryTime }, { NULL, NULL },
};

static int hook(HMODULE module, const struct Hook* hooks)
{
    char* base = (char*)module;
    IMAGE_NT_HEADERS32* header = (IMAGE_NT_HEADERS32*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    IMAGE_IMPORT_DESCRIPTOR* library = (IMAGE_IMPORT_DESCRIPTOR*)(base
        + header->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
    int count = 0;
    for (; library->Name; ++library) {
        IMAGE_THUNK_DATA32* names = (IMAGE_THUNK_DATA32*)(base + library->OriginalFirstThunk);
        IMAGE_THUNK_DATA32* entries = (IMAGE_THUNK_DATA32*)(base + library->FirstThunk);
        if (!library->OriginalFirstThunk)
            continue;
        for (; names->u1.AddressOfData; ++names, ++entries) {
            const struct Hook* one;
            const char* name;
            if (names->u1.Ordinal & IMAGE_ORDINAL_FLAG32)
                continue;
            name = (const char*)((IMAGE_IMPORT_BY_NAME*)(base + names->u1.AddressOfData))->Name;
            for (one = hooks; one->name; ++one) {
                if (!strcmp(one->name, name)) {
                    replaceSlot((void**)&entries->u1.Function, one->function);
                    ++count;
                }
            }
        }
    }
    return count;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void* reserved)
{
    char path[MAX_PATH];
    LARGE_INTEGER frequency;
    int game, sound;
    if (reason == DLL_PROCESS_DETACH) {
        flushLog();
        return TRUE;
    }
    if (reason != DLL_PROCESS_ATTACH)
        return TRUE;
    DisableThreadLibraryCalls(instance);
    InitializeCriticalSection(&g_lock);
    QueryPerformanceFrequency(&frequency);
    g_frequency = frequency.QuadPart;
    if (GetEnvironmentVariableA("FEEL_LOG", path, sizeof(path)))
        g_log = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    GetEnvironmentVariableA("FEEL_STALLS", g_stallText, sizeof(g_stallText));
    GetEnvironmentVariableA("FEEL_SHOTS", g_shots, sizeof(g_shots));
    if (GetEnvironmentVariableA("FEEL_REPLAY", path, sizeof(path))) {
        g_virtual = 1;
        if (!readReplay(path)) {
            event("error cannot read %s", path);
            flushLog();
            return FALSE;
        }
    }
    AddVectoredExceptionHandler(1, offTheMap);
    game = hook(GetModuleHandleA(NULL), kGame);
    if (GetEnvironmentVariableA("FEEL_RANDOM", path, sizeof(path))) {
        jump(0x00617E5C, myRand);
        jump(0x00617E4F, mySrand);
    }
    sound = hook(GetModuleHandleA("MSS32.DLL"), kMiles);
    if (g_virtual && (hook(GetModuleHandleA("SMACKW32.DLL"), kMovies) != 1
            || hook(GetModuleHandleA("BINKW32.DLL"), kMovies) != 1)) {
        event("error the movies' clock is not found");
        flushLog();
        return FALSE;
    }
    event("probe %d %d %s", game, sound, g_virtual ? "replay" : "real");
    return sound == 1;
}
