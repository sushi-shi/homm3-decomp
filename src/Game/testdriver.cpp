// The scripted test driver (testdriver.h). The script language and the
// files it writes are described in docs/hd-testing.md.
//
// A script is a list of lines. Each line is a command and its arguments,
// separated by spaces; a # starts a comment. The driver reads the next
// line whenever the game asks for input and finds none, and goes on until
// a line makes it wait. Input commands become steps, one key or button
// event each; a step reaches the game on the next pass through the
// message pump, the way a key the user presses does, and the next step
// waits until the game has taken it and asks for input again.
//
//   game:  ... pump  input?  pump  input?  pump  input?  pump ...
//   step:           queue -> deliver ------> taken, next line
#include "testdriver.h"

#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <typeinfo>
#include <vector>
#include "platform.h"

#include "basemgr.h"
#include "bitmap16.h"
#include "exec.h"
#include "hdoptions.h"
#include "inputmgr.h"
#include "kbwin.h"
#include "message.h"
#include "misc.h"
#include "presenter.h"
#include "rmg_request.h"
#include "screengeometry.h"
#include "window.h"
#include "winmgr.h"

// The window manager names its private list of windows to this class.
class TTestDriver {
public:
    static heroWindow* BottomWindow() { return gpWindowManager->headWindow; }
    static heroWindow* TopWindow() { return gpWindowManager->tailWindow; }
};

namespace {

enum EDriverState { DRIVER_UNREAD, DRIVER_OFF, DRIVER_ON };

// Exit codes of a script.
enum EExitCode {
    EXIT_PASSED = 0,
    EXIT_ASSERTION_FAILED = 1,
    EXIT_SCRIPT_ERROR = 2,
    EXIT_TIMEOUT = 3
};

// What the script waits for before its next step or line.
enum EWait {
    WAIT_NOTHING,
    // A step waits for the next pass through the message pump.
    WAIT_DELIVERY,
    // A delivered step waits until the game asks for input again.
    WAIT_TAKEN,
    // A window of the named class is on top.
    WAIT_WINDOW,
    // The game has asked for input, with none queued, for a span.
    WAIT_IDLE,
    // A span of virtual time has passed.
    WAIT_TIME
};

// The clock starts here rather than at zero: timers the game leaves at
// zero are then long past.
const u32 kStartTime = 1000000;
// The game must ask for input at least this often to count as idle.
const u32 kIdleGap = 50;
// A wait ends with a failure after this much virtual time.
const u32 kDefaultTimeout = 120000;
// How long "wait idle" waits when the line does not say.
const i32 kDefaultIdle = 100;
// For a wait that has no span, or that cannot run out.
const u32 kNoSpan = 0;
const u32 kNoTimeout = 0;
// A time before the clock starts, for what has not happened yet.
const u32 kNever = 0;
// The main thread may read the clock this often between two passes
// through the message pump before the clock moves on by itself.
const u32 kReadsPerTick = 100000;

// "dump screen" in real time, in milliseconds: what the window gets at
// least to catch up with the game, and the most the driver waits, first
// for the window and then for the runner's answer.
const u32 kWindowSettles = 100;
const u32 kScreenTimeout = 60000;
const u32 kMsPerSecond = 1000;
// The files the driver and the runner exchange for it.
const char kScreenRequest[] = ".screen-request";
const char kScreenRefusal[] = ".screen-refusal";

struct TKey {
    const char* name;
    u8 virtualKey;
    u8 scanCode;
    bool extended;
};

// Scan codes of the first set, as Windows passes them in WM_KEYDOWN, and
// the virtual keys of a US keyboard.
const TKey kKeys[] = {
    {"esc", VK_ESCAPE, KEYCODE_ESCAPE, false},
    {"escape", VK_ESCAPE, KEYCODE_ESCAPE, false},
    {"minus", VK_OEM_MINUS, KEYCODE_MINUS, false},
    {"equals", VK_OEM_PLUS, KEYCODE_EQUALS, false},
    {"backspace", VK_BACK, KEYCODE_BACKSPACE, false},
    {"tab", VK_TAB, KEYCODE_TAB, false},
    {"lbracket", VK_OEM_4, KEYCODE_LEFT_BRACKET, false},
    {"rbracket", VK_OEM_6, KEYCODE_RIGHT_BRACKET, false},
    {"enter", VK_RETURN, KEYCODE_ENTER, false},
    {"return", VK_RETURN, KEYCODE_ENTER, false},
    {"ctrl", VK_CONTROL, KEYCODE_CONTROL, false},
    {"semicolon", VK_OEM_1, KEYCODE_SEMICOLON, false},
    {"apostrophe", VK_OEM_7, KEYCODE_APOSTROPHE, false},
    {"grave", VK_OEM_3, KEYCODE_GRAVE, false},
    {"shift", VK_SHIFT, KEYCODE_LEFT_SHIFT, false},
    {"backslash", VK_OEM_5, KEYCODE_BACKSLASH, false},
    {"comma", VK_OEM_COMMA, KEYCODE_COMMA, false},
    {"period", VK_OEM_PERIOD, KEYCODE_PERIOD, false},
    {"slash", VK_OEM_2, KEYCODE_SLASH, false},
    {"rshift", VK_SHIFT, KEYCODE_RIGHT_SHIFT, false},
    {"alt", VK_MENU, KEYCODE_ALT, false},
    {"space", VK_SPACE, KEYCODE_SPACE, false},
    {"f1", VK_F1, KEYCODE_F1, false},
    {"f2", VK_F2, KEYCODE_F2, false},
    {"f3", VK_F3, KEYCODE_F3, false},
    {"f4", VK_F4, KEYCODE_F4, false},
    {"f5", VK_F5, KEYCODE_F5, false},
    {"f6", VK_F6, KEYCODE_F6, false},
    {"f7", VK_F7, KEYCODE_F7, false},
    {"f8", VK_F8, KEYCODE_F8, false},
    {"f9", VK_F9, KEYCODE_F9, false},
    {"f10", VK_F10, KEYCODE_F10, false},
    {"f11", VK_F11, KEYCODE_F11, false},
    {"f12", VK_F12, KEYCODE_F12, false},
    {"kp7", VK_NUMPAD7, KEYCODE_KP_7, false},
    {"kp8", VK_NUMPAD8, KEYCODE_KP_8, false},
    {"kp9", VK_NUMPAD9, KEYCODE_KP_9, false},
    {"kpminus", VK_SUBTRACT, KEYCODE_KP_MINUS, false},
    {"kp4", VK_NUMPAD4, KEYCODE_KP_4, false},
    {"kp5", VK_NUMPAD5, KEYCODE_KP_5, false},
    {"kp6", VK_NUMPAD6, KEYCODE_KP_6, false},
    {"kpplus", VK_ADD, KEYCODE_KP_PLUS, false},
    {"kp1", VK_NUMPAD1, KEYCODE_KP_1, false},
    {"kp2", VK_NUMPAD2, KEYCODE_KP_2, false},
    {"kp3", VK_NUMPAD3, KEYCODE_KP_3, false},
    {"kp0", VK_NUMPAD0, KEYCODE_KP_0, false},
    {"home", VK_HOME, KEYCODE_HOME, true},
    {"up", VK_UP, KEYCODE_UP, true},
    {"pageup", VK_PRIOR, KEYCODE_PAGE_UP, true},
    {"left", VK_LEFT, KEYCODE_LEFT, true},
    {"right", VK_RIGHT, KEYCODE_RIGHT, true},
    {"end", VK_END, KEYCODE_END, true},
    {"down", VK_DOWN, KEYCODE_DOWN, true},
    {"pagedown", VK_NEXT, KEYCODE_PAGE_DOWN, true},
    {"insert", VK_INSERT, KEYCODE_INSERT, true},
    {"delete", VK_DELETE, KEYCODE_DELETE, true}
};
const i32 kNamedKeyCount = sizeof(kKeys) / sizeof(kKeys[0]);

// Letters and digits, in the order of their scan codes.
const i32 kLetterRowCount = 3;
const char kLetterRows[kLetterRowCount][sizeof("qwertyuiop")]
    = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
const u8 kLetterRowScanCodes[kLetterRowCount] = {KEYCODE_Q, KEYCODE_A, KEYCODE_Z};
const char kDigits[] = "1234567890";

// One byte for each virtual key in the keyboard's state, and its bit for a
// key or button held down.
const i32 kVirtualKeyCount = 256;
const i32 kHeldBit = 0x80;

// Room for a line of a script; a longer one is read as two.
const i32 kLongestScriptLine = 1024;

// Before the first line of the script runs. The lines count from one.
const i32 kNoLine = 0;

// X Y W H: a rectangle of the screen, as "dump" and "assert" take it.
enum EBox { BOX_X, BOX_Y, BOX_WIDTH, BOX_HEIGHT, BOX_NUMBERS };

// Where the words of a line stand, and how many there are:
//
//   0        1        2      3  4  5  6
//   wait     window   CLASS  [timeout MS]
//   wait     idle     [MS]   [timeout MS]
//   wait     time     MS
//   click    X        Y      [right] [shift] [hold MS]...
//   wheel    X        Y      NOTCHES
//   dump     frame    NAME   [mask X Y W H]...
//   assert   absent   X      Y  W  H  RRGGBB
//   setup    town     TYPE
//   seed     N
enum ELineWord {
    WORD_COMMAND,
    // The first argument; for a command of several kinds, the kind.
    WORD_ARGUMENT,
    WORD_KIND = WORD_ARGUMENT,
    // The command and one argument.
    WORDS_WITH_ARGUMENT,

    // The window's class or the milliseconds, and what may follow.
    WORD_WAIT_VALUE = WORD_KIND + 1,
    WORD_WAIT_TIMEOUT,

    WORD_POINTER_X = WORD_ARGUMENT,
    WORD_POINTER_Y,
    WORD_POINTER_OPTIONS,

    WORD_WHEEL_NOTCHES = WORD_POINTER_OPTIONS,
    WHEEL_WORDS,

    WORD_DUMP_NAME = WORD_KIND + 1,
    WORD_DUMP_MASKS,

    WORD_ASSERT_BOX = WORD_KIND + 1,
    WORD_ASSERT_COLOUR = WORD_ASSERT_BOX + BOX_NUMBERS,
    ASSERT_WORDS
};

// The words of an option with numbers.
enum EOptionWords {
    // timeout MS
    TIMEOUT_WORDS = 2,
    // mask X Y W H
    MASK_WORDS = 1 + BOX_NUMBERS
};

// The digits of a colour, RRGGBB.
const size_t kColourDigits = 6;

// One event of an input command.
struct TStep {
    enum EKind {
        KEY_DOWN,
        KEY_UP,
        MOVE,
        BUTTON_DOWN,
        BUTTON_UP,
        WHEEL,
        // Carry out g_setup.
        SETUP,
        // Let virtual time pass with the keys and buttons as they are.
        HOLD
    };
    enum EButton { LEFT_BUTTON, RIGHT_BUTTON, MIDDLE_BUTTON };
    enum ENotch { TOWARDS_USER = -1, AWAY_FROM_USER = 1 };
    EKind kind;
    TKey key;
    // An EButton; for a wheel step the ENotch it turns.
    i32 button;
    i32 x;
    i32 y;
    u32 span;
};

typedef std::vector<std::string> TWords;

EDriverState g_state = DRIVER_UNREAD;
DWORD g_mainThread = NO_THREAD_ID;
FILE* g_log = NULL;
std::string g_outputFolder;

std::vector<TWords> g_lines;
std::vector<i32> g_lineNumbers;
size_t g_nextLine = 0;
i32 g_currentLine = kNoLine;
i32 g_failedAssertions = 0;
// TestDriverFault, which other threads call too.
volatile LONG g_faults = 0;

u32 g_now = kStartTime;
u32 g_frames = 0;
u32 g_readsSinceFrame = 0;
bool g_clockWarned = false;

EWait g_wait = WAIT_NOTHING;
u32 g_waitStart = kNever;
u32 g_waitSpan = kNoSpan;
u32 g_waitTimeout = kNoTimeout;
std::string g_waitName;

std::vector<TStep> g_steps;
TWords g_setup;
size_t g_nextStep = 0;

// The last time the game asked for input with none queued, and the start
// of the run of such requests it belongs to.
u32 g_lastIdle = kNever;
u32 g_idleSince = kNever;

bool g_running = false;
bool g_injecting = false;
// Where the script put the pointer. Until then it is in the middle of the
// screen, where a new display has it.
bool g_pointerMoved = false;
i32 g_mapSeed = RMG_NO_SEED;
i32 g_pointerX = 0;
i32 g_pointerY = 0;
// The keyboard as GetKeyState sees it, kept by the driver alone.
BYTE g_keyState[kVirtualKeyCount];

void Log(const char* format, ...)
{
    if (!g_log)
        return;
    fprintf(g_log, "[%u %u] ", g_frames, g_now - kStartTime);
    va_list arguments;
    va_start(arguments, format);
    vfprintf(g_log, format, arguments);
    va_end(arguments);
    fputc('\n', g_log);
    fflush(g_log);
}

std::string OutputPath(const std::string& name)
{
    return g_outputFolder + name;
}

// The class of a window or manager without "class ".
std::string ClassName(const char* decorated)
{
    const size_t classLength = sizeof("class ") - 1;
    const size_t structLength = sizeof("struct ") - 1;
    std::string name = decorated;
    if (name.compare(0, classLength, "class ") == 0)
        name.erase(0, classLength);
    else if (name.compare(0, structLength, "struct ") == 0)
        name.erase(0, structLength);
    return name;
}

std::string TopWindowName()
{
    if (!gpWindowManager)
        return "none";
    const heroWindow* window = TTestDriver::TopWindow();
    if (!window)
        return "none";
    return ClassName(typeid(*window).name());
}

void Put16(u8* at, u32 value)
{
    at[0] = LOBYTE(value);
    at[1] = HIBYTE(value);
}

void Put32(u8* at, u32 value)
{
    Put16(at, LOWORD(value));
    Put16(at + sizeof(WORD), HIWORD(value));
}

const i32 kPixel16Bytes = sizeof(TPixel16);
const i32 kPixel32Bytes = sizeof(TPixel32);

// The size of a screen pixel and its colour channels.
struct TScreenFormat {
    i32 bytes;
    u32 red;
    u32 green;
    u32 blue;
};

// The 32-bit modes keep 8 bits a channel (truecolor.h).
void GetScreenFormat(TScreenFormat& format)
{
    format.bytes = ScreenPixelSize();
    if (format.bytes == kPixel32Bytes) {
        format.red = kPixel32RedMask;
        format.green = kPixel32GreenMask;
        format.blue = kPixel32BlueMask;
        return;
    }
    format.red = Bitmap16Bit::red_mask;
    format.green = Bitmap16Bit::green_mask;
    format.blue = Bitmap16Bit::blue_mask;
}

// Write the screen buffer as a top-down BMP with the buffer's own pixels:
// 16-bit with its channel masks, or 32-bit with the unused byte cleared.
// The masked rectangles are written black.
bool WriteScreen(const std::string& path,
                 const std::vector<RECT>& masks = std::vector<RECT>())
{
    if (!gpWindowManager || !gpWindowManager->screenBitmap)
        return false;
    Bitmap16Bit& screen = *gpWindowManager->screenBitmap;
    const u8* pixels
        = reinterpret_cast<const u8*>(screen.GetMap());
    if (!pixels)
        return false;
    TScreenFormat format;
    GetScreenFormat(format);
    const i32 width = screen.GetWidth();
    const i32 height = screen.GetHeight();
    const i32 rowBytes = width * format.bytes;
    // The rows of a bitmap file end on whole 32-bit words.
    const i32 stride = (rowBytes + 3) & ~3;
    // The two headers are followed by the masks of the three channels.
    const i32 headerSize = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER)
        + kColorChannels * sizeof(DWORD);
    // 72 pixels to the inch.
    const u32 pixelsPerMetre = 2835;
    u8 header[headerSize];
    u8* const info = header + sizeof(BITMAPFILEHEADER);
    u8* const channels = info + sizeof(BITMAPINFOHEADER);
    memset(header, 0, sizeof(header));
    header[0] = 'B';
    header[1] = 'M';
    Put32(header + offsetof(BITMAPFILEHEADER, bfSize), headerSize + stride * height);
    Put32(header + offsetof(BITMAPFILEHEADER, bfOffBits), headerSize);
    Put32(info + offsetof(BITMAPINFOHEADER, biSize), sizeof(BITMAPINFOHEADER));
    Put32(info + offsetof(BITMAPINFOHEADER, biWidth), width);
    Put32(info + offsetof(BITMAPINFOHEADER, biHeight), static_cast<u32>(-height));
    Put16(info + offsetof(BITMAPINFOHEADER, biPlanes), 1);
    Put16(info + offsetof(BITMAPINFOHEADER, biBitCount), format.bytes * 8);
    Put32(info + offsetof(BITMAPINFOHEADER, biCompression), BI_BITFIELDS);
    Put32(info + offsetof(BITMAPINFOHEADER, biSizeImage), stride * height);
    Put32(info + offsetof(BITMAPINFOHEADER, biXPelsPerMeter), pixelsPerMetre);
    Put32(info + offsetof(BITMAPINFOHEADER, biYPelsPerMeter), pixelsPerMetre);
    Put32(channels, format.red);
    Put32(channels + sizeof(DWORD), format.green);
    Put32(channels + 2 * sizeof(DWORD), format.blue);
    FILE* file = fopen(path.c_str(), "wb");
    if (!file)
        return false;
    fwrite(header, 1, sizeof(header), file);
    std::vector<u8> row(stride, 0);
    for (i32 y = 0; y < height; ++y) {
        memcpy(&row[0], pixels + y * screen.GetPitch(), rowBytes);
        for (size_t i = 0; i < masks.size(); ++i) {
            const RECT& mask = masks[i];
            if (y < mask.top || y >= mask.bottom)
                continue;
            const i32 left = mask.left > 0 ? mask.left : 0;
            const i32 right = mask.right < width ? mask.right : width;
            if (left < right)
                memset(&row[left * format.bytes], 0,
                       (right - left) * format.bytes);
        }
        if (format.bytes == kPixel32Bytes) {
            for (i32 x = kPixel32Bytes - 1; x < rowBytes; x += kPixel32Bytes)
                row[x] = 0;
        }
        fwrite(&row[0], 1, stride, file);
    }
    const bool written = ferror(file) == 0;
    fclose(file);
    return written;
}

// A level of 8 bits in the bits of a channel mask.
u32 ScaleToMask(u32 level, u32 mask)
{
    if (!mask)
        return 0;
    i32 shift = 0;
    while (!(mask >> shift & 1))
        ++shift;
    i32 bits = 0;
    while (bits + shift < kPixel32Bits && (mask >> (shift + bits) & 1))
        ++bits;
    return bits >= kPixel32ChannelBits
        ? level << shift
        : (level >> (kPixel32ChannelBits - bits)) << shift;
}

// CountColour's answer when there is no screen.
const i32 kNoScreen = -1;

// How many pixels of a rectangle of the screen have a colour, given as
// 0xRRGGBB and compared in the screen's own format; the first one found,
// row by row, goes to firstX and firstY.
i32 CountColour(i32 left, i32 top, i32 width, i32 height,
                u32 rgb, i32& firstX, i32& firstY)
{
    if (!gpWindowManager || !gpWindowManager->screenBitmap)
        return kNoScreen;
    Bitmap16Bit& screen = *gpWindowManager->screenBitmap;
    const u8* pixels
        = reinterpret_cast<const u8*>(screen.GetMap());
    if (!pixels)
        return kNoScreen;
    TScreenFormat format;
    GetScreenFormat(format);
    const u32 wanted = ScaleToMask(RedOfPixel32(rgb), format.red)
        | ScaleToMask(GreenOfPixel32(rgb), format.green)
        | ScaleToMask(BlueOfPixel32(rgb), format.blue);
    const u32 used = format.red | format.green | format.blue;
    // The rectangle clipped to the screen.
    const i32 right = left + width < screen.GetWidth() ? left + width
                                                       : screen.GetWidth();
    const i32 bottom = top + height < screen.GetHeight() ? top + height
                                                         : screen.GetHeight();
    if (left < 0)
        left = 0;
    if (top < 0)
        top = 0;
    i32 found = 0;
    for (i32 y = top; y < bottom; ++y) {
        const u8* row = pixels + y * screen.GetPitch();
        for (i32 x = left; x < right; ++x) {
            u32 value;
            if (format.bytes == kPixel32Bytes)
                value = *reinterpret_cast<const TPixel32*>(row + kPixel32Bytes * x);
            else
                value = *reinterpret_cast<const TPixel16*>(row + kPixel16Bytes * x);
            if ((value & used) != wanted)
                continue;
            if (!found) {
                firstX = x;
                firstY = y;
            }
            ++found;
        }
    }
    return found;
}

// The windows from the bottom up and the managers in the order they
// receive messages.
bool WriteWindows(const std::string& path)
{
    FILE* file = fopen(path.c_str(), "w");
    if (!file)
        return false;
    if (gpWindowManager) {
        for (heroWindow* window = TTestDriver::BottomWindow(); window;
             window = window->nextWindow) {
            fprintf(file, "window %s %d %d %d %d%s\n",
                    ClassName(typeid(*window).name()).c_str(),
                    window->x, window->y, window->width, window->height,
                    window->IsAsleep() ? " asleep" : "");
        }
    }
    if (gpExec) {
        for (baseManager* manager = gpExec->headManager; manager;
             manager = manager->nextManager) {
            fprintf(file, "manager %s %s %d\n",
                    ClassName(typeid(*manager).name()).c_str(),
                    manager->cMgrName, manager->status);
        }
    }
    const bool written = ferror(file) == 0;
    fclose(file);
    return written;
}

void Quit(i32 code, const char* why)
{
    // Which of the ways to show the picture this machine took.
    if (gpPresenter)
        Log("shown with %s", gpPresenter->Description().c_str());
    Log("quit %d: %s", code, why);
    if (g_log) {
        fclose(g_log);
        g_log = NULL;
    }
    ExitProcess(static_cast<UINT>(code));
}

void Fail(i32 code, const char* format, ...)
{
    char text[512];
    va_list arguments;
    va_start(arguments, format);
    _vsnprintf(text, sizeof(text) - 1, format, arguments);
    va_end(arguments);
    text[sizeof(text) - 1] = '\0';
    Log("line %d: %s", g_currentLine, text);
    // What the screen showed, for the person reading the failure.
    WriteScreen(OutputPath("failure.bmp"));
    WriteWindows(OutputPath("failure-windows.txt"));
    Quit(code, "failed");
}

// Let a moment of real time pass for the window: Windows and Wine bring
// what was drawn to the display while a program waits for messages. The
// window answers messages sent to it and paints what was uncovered; posted
// messages stay for the game.
void LetWindowCatchUp()
{
    const DWORD longestPause = 20;
    MSG message;
    MsgWaitForMultipleObjects(0, NULL, FALSE, longestPause, QS_SENDMESSAGE);
    PeekMessageA(&message, NULL, 0, 0, PM_NOREMOVE);
    RedrawWindow(hwndApp, NULL, NULL, RDW_UPDATENOW | RDW_ALLCHILDREN);
}

bool FileExists(const std::string& path)
{
    return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

// Save what the display shows, after the presenter has scaled the picture.
// Only the owner of the virtual display can read it, so the driver asks the
// runner (tools/gametest.py) and waits with the virtual clock stopped:
//
//   driver                               runner
//   the window shows the last picture
//   creates NAME.screen-request -------> waits until the display holds still,
//                                        writes NAME.screen.bmp
//   goes on <--------------------------- deletes NAME.screen-request
//
// When there is no picture, the runner first writes the reason to
// NAME.screen-refusal.
void DumpDisplay(const std::string& name)
{
    u32 start = GetTickCount();
    do {
        LetWindowCatchUp();
    } while (GetTickCount() - start < kWindowSettles);
    gpPresenter->RequestFrame();
    while (!gpPresenter->FrameShown()) {
        if (GetTickCount() - start > kScreenTimeout)
            Fail(EXIT_SCRIPT_ERROR, "the window was not drawn within %u s",
                 kScreenTimeout / kMsPerSecond);
        LetWindowCatchUp();
    }

    const std::string request = OutputPath(name + kScreenRequest);
    FILE* file = fopen(request.c_str(), "w");
    if (!file)
        Fail(EXIT_SCRIPT_ERROR, "cannot write %s", request.c_str());
    fclose(file);
    start = GetTickCount();
    while (FileExists(request)) {
        if (GetTickCount() - start > kScreenTimeout) {
            remove(request.c_str());
            Fail(EXIT_SCRIPT_ERROR, "nobody saved the display within %u s;"
                 " tools/gametest.py does when it runs the game",
                 kScreenTimeout / kMsPerSecond);
        }
        LetWindowCatchUp();
    }

    file = fopen(OutputPath(name + kScreenRefusal).c_str(), "r");
    if (file) {
        char reason[256] = "";
        fgets(reason, sizeof(reason), file);
        fclose(file);
        reason[strcspn(reason, "\r\n")] = '\0';
        Fail(EXIT_SCRIPT_ERROR, "no picture of the display: %s", reason);
    }
}

bool ParseNumber(const std::string& word, i32& value)
{
    if (word.empty())
        return false;
    char* end = NULL;
    // 0x starts a hexadecimal number.
    const i32 baseByPrefix = 0;
    value = strtol(word.c_str(), &end, baseByPrefix);
    return *end == '\0';
}

bool FindKey(const std::string& name, TKey& key)
{
    for (i32 i = 0; i < kNamedKeyCount; ++i) {
        if (name == kKeys[i].name) {
            key = kKeys[i];
            return true;
        }
    }
    if (name.size() != 1)
        return false;
    const char c = name[0];
    for (i32 row = 0; row < kLetterRowCount; ++row) {
        const char* at = strchr(kLetterRows[row], c);
        if (at && c) {
            key.name = "letter";
            key.virtualKey = static_cast<u8>(c - 'a' + 'A');
            key.scanCode = static_cast<u8>(
                kLetterRowScanCodes[row] + (at - kLetterRows[row]));
            key.extended = false;
            return true;
        }
    }
    const char* digit = strchr(kDigits, c);
    if (digit && c) {
        key.name = "digit";
        key.virtualKey = static_cast<u8>(c);
        key.scanCode = static_cast<u8>(KEYCODE_1 + (digit - kDigits));
        key.extended = false;
        return true;
    }
    return false;
}

TStep KeyStep(TStep::EKind kind, const TKey& key)
{
    TStep step;
    memset(&step, 0, sizeof(step));
    step.kind = kind;
    step.key = key;
    return step;
}

// A step without a button, such as a setup, leaves it out.
TStep PointerStep(TStep::EKind kind, i32 x, i32 y,
                  i32 button = TStep::LEFT_BUTTON)
{
    TStep step;
    memset(&step, 0, sizeof(step));
    step.kind = kind;
    step.x = x;
    step.y = y;
    step.button = button;
    return step;
}

TStep HoldStep(u32 span)
{
    TStep step;
    memset(&step, 0, sizeof(step));
    step.kind = TStep::HOLD;
    step.span = span;
    return step;
}

// "shift+ctrl+s": the modifiers go down in order, the key is pressed and
// released, and the modifiers come up in reverse order.
bool AddKeyChord(const std::string& chord)
{
    std::vector<TKey> keys;
    size_t start = 0;
    for (;;) {
        const size_t plus = chord.find('+', start);
        const std::string name = chord.substr(start, plus == std::string::npos
                                                         ? std::string::npos
                                                         : plus - start);
        TKey key;
        if (!FindKey(name, key))
            return false;
        keys.push_back(key);
        if (plus == std::string::npos)
            break;
        start = plus + 1;
    }
    size_t i;
    for (i = 0; i < keys.size(); ++i)
        g_steps.push_back(KeyStep(TStep::KEY_DOWN, keys[i]));
    for (i = keys.size(); i-- > 0;)
        g_steps.push_back(KeyStep(TStep::KEY_UP, keys[i]));
    return true;
}

// Text typed on a US keyboard: capitals with Shift.
bool AddText(const std::string& text)
{
    TKey shift;
    FindKey("shift", shift);
    for (size_t i = 0; i < text.size(); ++i) {
        char c = text[i];
        const bool capital = c >= 'A' && c <= 'Z';
        if (capital)
            c = static_cast<char>(c - 'A' + 'a');
        TKey key;
        if (c == ' ') {
            FindKey("space", key);
        } else if (c == '-') {
            FindKey("minus", key);
        } else if (c == '.') {
            FindKey("period", key);
        } else if (!FindKey(std::string(1, c), key)) {
            return false;
        }
        if (capital)
            g_steps.push_back(KeyStep(TStep::KEY_DOWN, shift));
        g_steps.push_back(KeyStep(TStep::KEY_DOWN, key));
        g_steps.push_back(KeyStep(TStep::KEY_UP, key));
        if (capital)
            g_steps.push_back(KeyStep(TStep::KEY_UP, shift));
    }
    return true;
}

// The pointer commands: click, press and release take X Y and then any of
// right, shift, ctrl, alt and "hold MS"; move takes X Y.
bool AddPointerCommand(const TWords& words)
{
    i32 x;
    i32 y;
    if (words.size() < WORD_POINTER_OPTIONS || !ParseNumber(words[WORD_POINTER_X], x)
        || !ParseNumber(words[WORD_POINTER_Y], y))
        return false;
    const std::string& command = words[WORD_COMMAND];
    i32 button = TStep::LEFT_BUTTON;
    u32 hold = 0;
    std::vector<TKey> modifiers;
    for (size_t at = WORD_POINTER_OPTIONS; at < words.size(); ++at) {
        TKey key;
        i32 span;
        if (words[at] == "right") {
            button = TStep::RIGHT_BUTTON;
        } else if (words[at] == "left") {
            button = TStep::LEFT_BUTTON;
        } else if (words[at] == "middle") {
            button = TStep::MIDDLE_BUTTON;
        } else if (words[at] == "hold" && at + 1 < words.size()
                   && ParseNumber(words[at + 1], span) && span >= 0) {
            hold = static_cast<u32>(span);
            ++at;
        } else if ((words[at] == "shift" || words[at] == "ctrl"
                    || words[at] == "alt") && FindKey(words[at], key)) {
            modifiers.push_back(key);
        } else {
            return false;
        }
    }
    if (command == "move" && (button || hold || !modifiers.empty()))
        return false;
    size_t i;
    if (command != "release") {
        for (i = 0; i < modifiers.size(); ++i)
            g_steps.push_back(KeyStep(TStep::KEY_DOWN, modifiers[i]));
    }
    g_steps.push_back(PointerStep(TStep::MOVE, x, y, button));
    if (command == "click" || command == "press")
        g_steps.push_back(PointerStep(TStep::BUTTON_DOWN, x, y, button));
    if (hold)
        g_steps.push_back(HoldStep(hold));
    if (command == "click" || command == "release")
        g_steps.push_back(PointerStep(TStep::BUTTON_UP, x, y, button));
    if (command != "press") {
        for (i = modifiers.size(); i-- > 0;)
            g_steps.push_back(KeyStep(TStep::KEY_UP, modifiers[i]));
    }
    return true;
}

void SetKey(u8 virtualKey, bool down)
{
    const BYTE state = down ? kHeldBit : 0;
    g_keyState[virtualKey] = state;
    switch (virtualKey) {
    case VK_SHIFT:
        g_keyState[VK_LSHIFT] = state;
        break;
    case VK_CONTROL:
        g_keyState[VK_LCONTROL] = state;
        break;
    case VK_MENU:
        g_keyState[VK_LMENU] = state;
        break;
    }
    SetKeyboardState(g_keyState);
}

// A key goes through the window procedure as Windows sends it: with Alt
// held, or for F10, as a system key. Alt itself only changes the keyboard
// state, since the game never handles it as a key and Windows would open
// the window menu when it is let go.
void DeliverKey(const TKey& key, bool down)
{
    SetKey(key.virtualKey, down);
    if (key.virtualKey == VK_MENU)
        return;
    const bool alt = (g_keyState[VK_MENU] & kHeldBit) != 0;
    const bool system = alt || key.virtualKey == VK_F10;
    UINT message;
    if (down)
        message = system ? WM_SYSKEYDOWN : WM_KEYDOWN;
    else
        message = system ? WM_SYSKEYUP : WM_KEYUP;
    // How often the key repeated in the low word, the scan code and the
    // flags in the high one.
    const u32 repeatCount = 1;
    const i32 highWord = 16;
    u32 data = repeatCount | static_cast<u32>(key.scanCode) << highWord;
    if (key.extended)
        data |= static_cast<u32>(KF_EXTENDED) << highWord;
    if (alt)
        data |= static_cast<u32>(KF_ALTDOWN) << highWord;
    if (!down)
        data |= static_cast<u32>(KF_REPEAT | KF_UP) << highWord;
    g_injecting = true;
    SendMessageA(hwndApp, message, key.virtualKey, static_cast<LPARAM>(data));
    g_injecting = false;
}

void DeliverMouseMessage(UINT message, i32 x, i32 y)
{
    WPARAM buttons = 0;
    if (g_keyState[VK_LBUTTON] & kHeldBit)
        buttons |= MK_LBUTTON;
    if (g_keyState[VK_RBUTTON] & kHeldBit)
        buttons |= MK_RBUTTON;
    if (g_keyState[VK_SHIFT] & kHeldBit)
        buttons |= MK_SHIFT;
    if (g_keyState[VK_CONTROL] & kHeldBit)
        buttons |= MK_CONTROL;
    g_injecting = true;
    MouseMessageHandler(hwndApp, message, static_cast<u32>(buttons),
                        MAKELPARAM(x, y));
    g_injecting = false;
}

// The game captures the mouse while a button is down. When it lets go,
// Windows sends a move to where the pointer is, and the game works out again
// what lies there, which the click may have changed.
void DeliverPointer(const TStep& step)
{
    g_pointerMoved = true;
    g_pointerX = step.x;
    g_pointerY = step.y;
    UINT message = WM_MOUSEMOVE;
    if (step.kind == TStep::WHEEL
        || (step.kind != TStep::MOVE && step.button == TStep::MIDDLE_BUTTON)) {
        if (step.kind == TStep::WHEEL)
            message = WM_MOUSEWHEEL;
        else
            message = step.kind == TStep::BUTTON_DOWN ? WM_MBUTTONDOWN : WM_MBUTTONUP;
        // The game does not ask these messages for the keys held.
        const WPARAM noKeys = 0;
        g_injecting = true;
        HDMouseMessageHandler(message, step.kind == TStep::WHEEL
                              ? MAKEWPARAM(noKeys, step.button * WHEEL_DELTA) : noKeys,
                              step.x, step.y);
        g_injecting = false;
        if (step.kind == TStep::BUTTON_UP)
            DeliverMouseMessage(WM_MOUSEMOVE, step.x, step.y);
        return;
    }
    if (step.kind == TStep::BUTTON_DOWN || step.kind == TStep::BUTTON_UP) {
        const bool down = step.kind == TStep::BUTTON_DOWN;
        if (step.button == TStep::LEFT_BUTTON) {
            message = down ? WM_LBUTTONDOWN : WM_LBUTTONUP;
            SetKey(VK_LBUTTON, down);
        } else {
            message = down ? WM_RBUTTONDOWN : WM_RBUTTONUP;
            SetKey(VK_RBUTTON, down);
        }
    }
    DeliverMouseMessage(message, step.x, step.y);
    // Only with the HD folder: the references of the suite "unchanged" come
    // from a build whose driver does not send it.
    if (gHDOptions.active && step.kind == TStep::BUTTON_UP)
        DeliverMouseMessage(WM_MOUSEMOVE, step.x, step.y);
}

void Deliver(const TStep& step)
{
    switch (step.kind) {
    case TStep::KEY_DOWN:
    case TStep::KEY_UP:
        DeliverKey(step.key, step.kind == TStep::KEY_DOWN);
        break;
    case TStep::MOVE:
    case TStep::BUTTON_DOWN:
    case TStep::BUTTON_UP:
    case TStep::WHEEL:
        DeliverPointer(step);
        break;
    case TStep::SETUP: {
        const TWords words = g_setup;
        if (!TestSetup(words))
            Fail(EXIT_SCRIPT_ERROR, "setup %s failed", words[WORD_KIND].c_str());
        break;
    }
    case TStep::HOLD:
        break;
    }
    // The game is busy with the event, not idle.
    g_lastIdle = kNever;
}

void StartWait(EWait wait, u32 span, u32 timeout)
{
    g_wait = wait;
    g_waitStart = g_now;
    g_waitSpan = span;
    g_waitTimeout = timeout;
}

// "timeout MS" at the end of a wait.
bool ParseTimeout(const TWords& words, size_t at, u32& timeout)
{
    timeout = kDefaultTimeout;
    if (words.size() == at)
        return true;
    i32 value;
    if (words.size() != at + TIMEOUT_WORDS || words[at] != "timeout"
        || !ParseNumber(words[at + 1], value) || value <= 0)
        return false;
    timeout = static_cast<u32>(value);
    return true;
}

// Run one line, or with run false only check it. Returns false for a
// line the driver does not understand.
bool Execute(const TWords& words, bool run)
{
    const std::string& command = words[WORD_COMMAND];
    i32 value;
    u32 timeout;
    if (command == "wait") {
        if (words.size() < WORDS_WITH_ARGUMENT)
            return false;
        if (words[WORD_KIND] == "window") {
            if (words.size() < WORD_WAIT_TIMEOUT
                || !ParseTimeout(words, WORD_WAIT_TIMEOUT, timeout))
                return false;
            if (run) {
                g_waitName = words[WORD_WAIT_VALUE];
                StartWait(WAIT_WINDOW, kNoSpan, timeout);
            }
            return true;
        }
        if (words[WORD_KIND] == "idle") {
            size_t at = WORD_WAIT_VALUE;
            value = kDefaultIdle;
            if (words.size() > WORD_WAIT_VALUE && words[WORD_WAIT_VALUE] != "timeout") {
                if (!ParseNumber(words[WORD_WAIT_VALUE], value) || value < 0)
                    return false;
                at = WORD_WAIT_TIMEOUT;
            }
            if (!ParseTimeout(words, at, timeout))
                return false;
            if (run)
                StartWait(WAIT_IDLE, static_cast<u32>(value),
                          timeout + static_cast<u32>(value));
            return true;
        }
        if (words[WORD_KIND] == "time") {
            if (words.size() != WORD_WAIT_TIMEOUT
                || !ParseNumber(words[WORD_WAIT_VALUE], value) || value < 0)
                return false;
            if (run)
                StartWait(WAIT_TIME, static_cast<u32>(value), kNoTimeout);
            return true;
        }
        return false;
    }
    if (command == "key") {
        if (words.size() < WORDS_WITH_ARGUMENT)
            return false;
        for (size_t i = WORD_ARGUMENT; i < words.size(); ++i) {
            if (!AddKeyChord(words[i]))
                return false;
        }
        return true;
    }
    if (command == "keydown" || command == "keyup") {
        TKey key;
        if (words.size() != WORDS_WITH_ARGUMENT || !FindKey(words[WORD_ARGUMENT], key))
            return false;
        g_steps.push_back(KeyStep(
            command == "keydown" ? TStep::KEY_DOWN : TStep::KEY_UP, key));
        return true;
    }
    if (command == "type") {
        std::string text;
        for (size_t i = WORD_ARGUMENT; i < words.size(); ++i) {
            if (i > WORD_ARGUMENT)
                text += ' ';
            text += words[i];
        }
        return !text.empty() && AddText(text);
    }
    if (command == "move" || command == "click" || command == "press"
        || command == "release")
        return AddPointerCommand(words);
    if (command == "wheel") {
        i32 x;
        i32 y;
        if (words.size() != WHEEL_WORDS || !ParseNumber(words[WORD_POINTER_X], x)
            || !ParseNumber(words[WORD_POINTER_Y], y)
            || !ParseNumber(words[WORD_WHEEL_NOTCHES], value))
            return false;
        g_steps.push_back(PointerStep(TStep::MOVE, x, y));
        // A wheel sends a message for each notch.
        for (i32 notch = abs(value); notch > 0; --notch)
            g_steps.push_back(PointerStep(TStep::WHEEL, x, y,
                value > 0 ? TStep::AWAY_FROM_USER : TStep::TOWARDS_USER));
        return true;
    }
    if (command == "setup") {
        if (!TestSetupIsKnown(words))
            return false;
        g_setup = words;
        g_steps.push_back(PointerStep(TStep::SETUP, 0, 0));
        return true;
    }
    if (command == "dump") {
        // dump frame NAME [mask X Y W H]...: rectangles that change from
        // run to run, such as the time a file was saved, are blacked out.
        // "layout-mask" counts from the corner of the 800 x 600 layout in
        // the middle of a larger screen, where the game's own windows
        // stand, so one line fits every screen size.
        std::vector<RECT> masks;
        size_t at = WORD_DUMP_MASKS;
        while (words.size() >= WORD_DUMP_MASKS && words[WORD_KIND] == "frame"
               && at + MASK_WORDS <= words.size()
               && (words[at] == "mask" || words[at] == "layout-mask")) {
            i32 box[BOX_NUMBERS];
            for (i32 i = 0; i < BOX_NUMBERS; ++i) {
                if (!ParseNumber(words[at + 1 + i], box[i]))
                    return false;
            }
            if (words[at] == "layout-mask" && gpWindowManager
                && gpWindowManager->screenBitmap) {
                box[BOX_X] += (gpWindowManager->screenBitmap->GetWidth() - LAYOUT_WIDTH) / 2;
                box[BOX_Y] += (gpWindowManager->screenBitmap->GetHeight() - LAYOUT_HEIGHT) / 2;
            }
            RECT mask;
            SetRect(&mask, box[BOX_X], box[BOX_Y], box[BOX_X] + box[BOX_WIDTH],
                    box[BOX_Y] + box[BOX_HEIGHT]);
            masks.push_back(mask);
            at += MASK_WORDS;
        }
        if (words.size() < WORD_DUMP_MASKS || at != words.size()
            || (words[WORD_KIND] != "frame" && words[WORD_KIND] != "windows"
                && words[WORD_KIND] != "screen"))
            return false;
        if (!run)
            return true;
        if (words[WORD_KIND] == "frame") {
            if (!WriteScreen(OutputPath(words[WORD_DUMP_NAME] + ".bmp"), masks))
                Fail(EXIT_SCRIPT_ERROR, "cannot write the screen to %s.bmp",
                     words[WORD_DUMP_NAME].c_str());
            Log("frame %s (%s on top)", words[WORD_DUMP_NAME].c_str(),
                TopWindowName().c_str());
            return true;
        }
        if (words[WORD_KIND] == "windows") {
            if (!WriteWindows(OutputPath(words[WORD_DUMP_NAME] + ".txt")))
                Fail(EXIT_SCRIPT_ERROR, "cannot write %s.txt",
                     words[WORD_DUMP_NAME].c_str());
            Log("windows %s", words[WORD_DUMP_NAME].c_str());
            return true;
        }
        DumpDisplay(words[WORD_DUMP_NAME]);
        Log("screen %s (%s on top)", words[WORD_DUMP_NAME].c_str(),
            TopWindowName().c_str());
        return true;
    }
    if (command == "assert") {
        // assert absent|present X Y W H RRGGBB: no pixel, or at least
        // one, of the rectangle has the colour.
        i32 box[BOX_NUMBERS];
        if (words.size() != ASSERT_WORDS
            || (words[WORD_KIND] != "absent" && words[WORD_KIND] != "present"))
            return false;
        for (i32 i = 0; i < BOX_NUMBERS; ++i) {
            if (!ParseNumber(words[WORD_ASSERT_BOX + i], box[i]))
                return false;
        }
        char* end = NULL;
        const u32 colour = strtoul(words[WORD_ASSERT_COLOUR].c_str(), &end, 16);
        if (words[WORD_ASSERT_COLOUR].size() != kColourDigits || *end != '\0'
            || box[BOX_WIDTH] <= 0 || box[BOX_HEIGHT] <= 0)
            return false;
        if (!run)
            return true;
        i32 firstX = 0;
        i32 firstY = 0;
        const i32 found = CountColour(
            static_cast<i32>(box[BOX_X]), static_cast<i32>(box[BOX_Y]),
            static_cast<i32>(box[BOX_WIDTH]), static_cast<i32>(box[BOX_HEIGHT]), colour,
            firstX, firstY);
        if (found == kNoScreen)
            Fail(EXIT_SCRIPT_ERROR, "no screen to look at");
        if ((words[WORD_KIND] == "absent") == (found == 0)) {
            Log("assert %s %s: passed", words[WORD_KIND].c_str(),
                words[WORD_ASSERT_COLOUR].c_str());
        } else {
            ++g_failedAssertions;
            Log("line %d: assertion failed: %d pixels of %s in %d,%d"
                " %dx%d, the first at %d,%d", g_currentLine, found,
                words[WORD_ASSERT_COLOUR].c_str(), box[BOX_X], box[BOX_Y],
                box[BOX_WIDTH], box[BOX_HEIGHT], firstX, firstY);
        }
        return true;
    }
    if (command == "seed") {
        if (words.size() != WORDS_WITH_ARGUMENT
            || !ParseNumber(words[WORD_ARGUMENT], value))
            return false;
        if (run) {
            SRand(static_cast<i32>(value));
            Log("seed %d", value);
        }
        return true;
    }
    if (command == "map-seed") {
        if (words.size() != WORDS_WITH_ARGUMENT
            || !ParseNumber(words[WORD_ARGUMENT], value))
            return false;
        if (run) {
            g_mapSeed = value;
            Log("map-seed %d", value);
        }
        return true;
    }
    if (command == "log") {
        std::string text;
        for (size_t i = WORD_ARGUMENT; i < words.size(); ++i) {
            text += ' ';
            text += words[i];
        }
        if (run)
            Log("log%s", text.c_str());
        return true;
    }
    if (command == "quit") {
        value = EXIT_PASSED;
        if (words.size() > WORDS_WITH_ARGUMENT
            || (words.size() == WORDS_WITH_ARGUMENT
                && !ParseNumber(words[WORD_ARGUMENT], value)))
            return false;
        if ((g_failedAssertions || g_faults) && value == EXIT_PASSED)
            value = EXIT_ASSERTION_FAILED;
        if (run)
            Quit(static_cast<i32>(value), "quit");
        return true;
    }
    return false;
}

// Whether the condition of the current wait holds at this request for
// input. A wait that runs out fails the script.
bool WaitIsOver()
{
    switch (g_wait) {
    case WAIT_NOTHING:
        return true;
    case WAIT_DELIVERY:
        return false;
    case WAIT_TAKEN:
        return true;
    case WAIT_WINDOW:
        if (TopWindowName() == g_waitName) {
            Log("window %s", g_waitName.c_str());
            return true;
        }
        break;
    case WAIT_IDLE:
        if (g_now - g_idleSince >= g_waitSpan) {
            Log("idle %u", g_waitSpan);
            return true;
        }
        break;
    case WAIT_TIME:
        return g_now - g_waitStart >= g_waitSpan;
    }
    if (g_now - g_waitStart > g_waitTimeout) {
        if (g_wait == WAIT_WINDOW)
            Fail(EXIT_TIMEOUT, "no %s on top after %u ms; %s is",
                 g_waitName.c_str(), g_waitTimeout, TopWindowName().c_str());
        Fail(EXIT_TIMEOUT, "the game was not idle for %u ms within %u ms",
             g_waitSpan, g_waitTimeout);
    }
    return false;
}

void Run()
{
    for (;;) {
        if (!WaitIsOver())
            return;
        g_wait = WAIT_NOTHING;
        if (g_nextStep < g_steps.size()) {
            const TStep& step = g_steps[g_nextStep];
            if (step.kind == TStep::HOLD) {
                ++g_nextStep;
                StartWait(WAIT_TIME, step.span, kNoTimeout);
            } else {
                StartWait(WAIT_DELIVERY, kNoSpan, kNoTimeout);
            }
            continue;
        }
        g_steps.clear();
        g_nextStep = 0;
        if (g_nextLine >= g_lines.size()) {
            Quit(g_failedAssertions || g_faults ? EXIT_ASSERTION_FAILED : EXIT_PASSED,
                 "end of script");
        }
        g_currentLine = g_lineNumbers[g_nextLine];
        const TWords& words = g_lines[g_nextLine++];
        if (!Execute(words, true))
            Fail(EXIT_SCRIPT_ERROR, "cannot run \"%s\"", words[WORD_COMMAND].c_str());
    }
}

void SplitWords(const char* text, TWords& words)
{
    words.clear();
    std::string word;
    for (const char* at = text;; ++at) {
        const char c = *at;
        if (c == '\0' || c == '#' || c == ' ' || c == '\t' || c == '\r'
            || c == '\n') {
            if (!word.empty())
                words.push_back(word);
            word.erase();
            if (c == '\0' || c == '#')
                return;
        } else {
            word += c;
        }
    }
}

bool LoadScript(const char* path)
{
    FILE* file = fopen(path, "r");
    if (!file)
        return false;
    char text[kLongestScriptLine];
    i32 number = 0;
    TWords words;
    while (fgets(text, sizeof(text), file)) {
        ++number;
        SplitWords(text, words);
        if (words.empty())
            continue;
        g_lines.push_back(words);
        g_lineNumbers.push_back(number);
    }
    fclose(file);
    return true;
}

void Start()
{
    char path[MAX_PATH];
    const DWORD length = GetEnvironmentVariableA("HOMM3_TEST_SCRIPT", path,
                                                 sizeof(path));
    if (length == 0 || length >= sizeof(path)) {
        g_state = DRIVER_OFF;
        return;
    }
    g_state = DRIVER_ON;
    g_mainThread = GetCurrentThreadId();
    memset(g_keyState, 0, sizeof(g_keyState));
    char folder[MAX_PATH];
    const DWORD folderLength = GetEnvironmentVariableA(
        "HOMM3_TEST_OUTPUT", folder, sizeof(folder));
    if (folderLength > 0 && folderLength < sizeof(folder)) {
        g_outputFolder = folder;
        if (g_outputFolder[g_outputFolder.size() - 1] != '\\')
            g_outputFolder += '\\';
    }
    g_log = fopen(OutputPath("driver.log").c_str(), "w");
    if (!LoadScript(path))
        Fail(EXIT_SCRIPT_ERROR, "cannot read the script %s", path);
    // Reject a script with a mistake before the game starts.
    for (size_t line = 0; line < g_lines.size(); ++line) {
        g_currentLine = g_lineNumbers[line];
        if (!Execute(g_lines[line], false))
            Fail(EXIT_SCRIPT_ERROR, "cannot run \"%s\"",
                 g_lines[line][WORD_COMMAND].c_str());
        g_steps.clear();
    }
    g_currentLine = kNoLine;
    Log("script %s, %u lines", path, static_cast<u32>(g_lines.size()));
}

} // namespace

bool TestDriverActive()
{
    if (g_state == DRIVER_UNREAD)
        Start();
    return g_state == DRIVER_ON;
}

u32 TestDriverTime()
{
    // A loop that watches the clock without pumping messages still sees
    // it move.
    if (GetCurrentThreadId() == g_mainThread
        && ++g_readsSinceFrame >= kReadsPerTick) {
        g_readsSinceFrame = 0;
        ++g_now;
        if (!g_clockWarned) {
            g_clockWarned = true;
            Log("the clock moved on without the message pump");
        }
    }
    return g_now;
}

void TestDriverFrame()
{
    if (!TestDriverActive())
        return;
    ++g_frames;
    ++g_now;
    g_readsSinceFrame = 0;
    if (g_wait == WAIT_DELIVERY && g_nextStep < g_steps.size()) {
        // Taken before delivery: the event can start a nested loop that
        // pumps messages again.
        g_wait = WAIT_TAKEN;
        const TStep step = g_steps[g_nextStep++];
        Deliver(step);
    }
}

void TestDriverInputIdle()
{
    if (!TestDriverActive() || g_running)
        return;
    if (g_lastIdle == kNever || g_now - g_lastIdle > kIdleGap)
        g_idleSince = g_now;
    g_lastIdle = g_now;
    g_running = true;
    Run();
    g_running = false;
}

bool TestDriverRejectsInput()
{
    return TestDriverActive() && !g_injecting;
}

i32 TestDriverMapSeed()
{
    return g_mapSeed;
}

bool TestDriverPointer(i32& x, i32& y)
{
    if (!TestDriverActive())
        return false;
    x = g_pointerMoved ? g_pointerX : gScreen.width / 2;
    y = g_pointerMoved ? g_pointerY : gScreen.height / 2;
    return true;
}

void TestDriverFault(const char* what, const char* detail)
{
    if (!TestDriverActive())
        return;
    InterlockedIncrement(const_cast<LONG*>(&g_faults));
    Log("fault: %s\n%s", what, detail);
}
