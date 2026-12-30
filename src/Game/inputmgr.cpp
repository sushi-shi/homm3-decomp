#include <stdlib.h>
#include <string.h>

#include "inputmgr.h"
#include "platform.h"

#include "advmgr.h"
#include "hdoptions.h"
#include "hdtext.h"
#include "adventuremapwindow.h"
#include "remote.h"
#include "kbwin.h"
#include "message.h"
#include "mousemgr.h"
#include "soundmgr.h"
#include "terrain.h"
#include "testdriver.h"
#include "textntry.h"
#include "winmgr.h"

// Unused. It sits between the Rough and Swamp terrain masks in the
// Windows build.
i32 iLastBWOnScreenCheck;

// GetKeyboardState gives a byte for each virtual key; its high bit is set
// while the key is down.
enum EKeyboardState {
    KEYBOARD_STATE_DOWN = 0x80,
    KEYBOARD_STATE_SIZE = 256
};

// A key message's lParam holds the scan code in the low byte of its upper
// word.
enum EKeyMessageParam {
    SCAN_CODE_SHIFT = 16,
    SCAN_CODE_MASK = 0xff
};

// Keys that type a character on every layout.
static bool IsCharacterKey(u32 virtualKey)
{
    return virtualKey == VK_SPACE
        || (virtualKey >= '0' && virtualKey <= '9')
        || (virtualKey >= 'A' && virtualKey <= 'Z')
        || (virtualKey >= VK_MULTIPLY && virtualKey <= VK_DIVIDE)
        || (virtualKey >= VK_OEM_1 && virtualKey <= VK_OEM_3)
        || (virtualKey >= VK_OEM_4 && virtualKey <= VK_OEM_7);
}

// The code page of the keyboard layout in use, for characters that the
// game's texts have no place for.
static u32 KeyboardCodePage()
{
    const DWORD thisThread = 0;
    const uintptr_t layout = reinterpret_cast<uintptr_t>(GetKeyboardLayout(thisThread));
    const LCID locale = MAKELCID(LOWORD(layout), SORT_DEFAULT);
    char number[8];
    if (!GetLocaleInfoA(locale, LOCALE_IDEFAULTANSICODEPAGE, number, sizeof(number)))
        return CP_ACP;
    return static_cast<u32>(atoi(number));
}

// The extra value of a key press. In the HD edition typed characters
// follow the player's keyboard layout, Shift, Caps Lock and the right Alt
// key included; the game's own table (MakeScanCodeTable) is the American
// layout. Cyrillic letters are always typed in code page 1251. A key
// Windows cannot translate is left to the game's table.
static i32 TypedKey(u32 virtualKey, u32 scanCode)
{
    // Translating the key must not change the keyboard's state (Windows 10
    // on; older versions ignore the flag).
    const UINT keepKeyboardState = 4;
    // Room for what one key types: a character, or an accent and the
    // character it does not go with.
    const i32 typedRoom = 4;
    // The Cyrillic letters of Unicode, up to the first character after them.
    const WCHAR cyrillicFirst = 0x400;
    const WCHAR cyrillicEnd = 0x500;
    // The answer that leaves the key to the game's table.
    const i32 notTranslated = 0;

    if (!gHDOptions.active || !(kHDTextEditExtensions & HD_TEXT_KEYBOARD_LAYOUT))
        return notTranslated;
    if (virtualKey == VK_BACK)
        return MESSAGE_KEY_TYPED | KEYCODE_ASCII_DEL;
    if (virtualKey >= VK_NUMPAD0 && virtualKey <= VK_NUMPAD9)
        return MESSAGE_KEY_TYPED | ('0' + (virtualKey - VK_NUMPAD0));

    BYTE keys[KEYBOARD_STATE_SIZE];
    if (!GetKeyboardState(keys))
        return notTranslated;
    WCHAR typed[typedRoom];
    const i32 count = ToUnicode(virtualKey, scanCode, keys, typed, typedRoom, keepKeyboardState);
    if (count == 0 && IsCharacterKey(virtualKey) && !(keys[VK_CONTROL] & KEYBOARD_STATE_DOWN))
        return notTranslated;
    // Control characters are keys to the game, and an accent alone (a
    // negative count, or two characters) types nothing.
    if (count != 1 || typed[0] < ' ')
        return MESSAGE_KEY_TYPED;
    const bool cyrillic = typed[0] >= cyrillicFirst && typed[0] < cyrillicEnd;
    const std::string text =
        HDTextFromUnicode(typed, 1, cyrillic ? CODE_PAGE_CYRILLIC : KeyboardCodePage());
    if (text.length() != 1)
        return MESSAGE_KEY_TYPED;
    return MESSAGE_KEY_TYPED | static_cast<u8>(text[0]);
}

i32 KeyboardMessageHandler(HWND hwnd, UINT winMsg, WPARAM wParam, LPARAM lParam)
{
    message* e;

    if (gpInputManager == NULL)
        return 1;
#if HOMM3_TEST_DRIVER
    if (TestDriverRejectsInput())
        return INPUT_MESSAGE_PASSED_ON;
#endif
    if (gpInputManager->status != baseManager::STATUS_ACTIVE)
        return 1;
    e = &gpInputManager->iBuffer[gpInputManager->iTail];
    e->id = e->codeX = e->codeY = e->mouseX = e->mouseY = e->qualifier = 0;
    e->extra = 0;
    switch (winMsg) {
    case WM_KEYDOWN:
        e->id = MESSAGE_KEY_DOWN;
        e->codeX = HIWORD(lParam) & 0xff;
        e->extra = TypedKey(static_cast<u32>(wParam), e->codeX);
        break;
    case WM_KEYUP:
        e->id = MESSAGE_KEY_UP;
        e->codeX = HIWORD(lParam) & 0xff;
        break;
    }
    if (e->id != MESSAGE_NONE) {
        e->qualifier = gpInputManager->GetCurrQuals();
        gpInputManager->iTail++;
        gpInputManager->iTail %= inputManager::MAX_NUM_MESSAGES;
        if (gpInputManager->iHead == gpInputManager->iTail) {
            gpInputManager->iHead++;
            gpInputManager->iHead %= inputManager::MAX_NUM_MESSAGES;
        }
        gpInputManager->extendFlag = 0;
        if (gpWindowManager->status == baseManager::STATUS_ACTIVE) {
            bool chatting = false;
            if (gpAdvManager != NULL && gpAdvManager->advWindow != NULL
                && gpAdvManager->advWindow->chatEdit->focus)
                chatting = true;
            if (!chatting) {
                if (e->id == MESSAGE_KEY_DOWN && e->codeX == KEYCODE_F1)
                    AppCommand(hwndApp, WM_COMMAND, KBWIN_MENU_HELP, 0);
                if (e->id == MESSAGE_KEY_DOWN && e->codeX == KEYCODE_F4)
                    AppCommand(hwndApp, WM_COMMAND, KBWIN_MENU_FULLSCREEN, 0);
            }
        }
    }
    return e->id == MESSAGE_NONE;
}

// A right or middle press that may become a drag of the adventure map.
static bool g_pointerDragArmed = false;
static i32 g_pointerDragX;
static i32 g_pointerDragY;

void ArmPointerDrag(i32 x, i32 y)
{
    g_pointerDragArmed = true;
    g_pointerDragX = x;
    g_pointerDragY = y;
}

// The HD edition announces each right press and release first
// (MESSAGE_RIGHT_BUTTON_NOTICE); a right press with Ctrl held has no
// other message, so it drags the map without the right-click popup.
// When an armed drag with the right button held goes more than
// POINTER_DRAG_THRESHOLD pixels from its press, the popup the press
// opened closes as if the button had been released. False when the
// Windows message needs nothing more.
static bool hd_mouse_message(u32 winMsg, u32 wParam, i32 x, i32 y)
{
    switch (winMsg) {
    case WM_MOUSEMOVE:
        if (g_pointerDragArmed && (wParam & (MK_RBUTTON | MK_MBUTTON))
            && !(wParam & MK_LBUTTON)
            && (abs(x - g_pointerDragX) > POINTER_DRAG_THRESHOLD
                || abs(y - g_pointerDragY) > POINTER_DRAG_THRESHOLD)) {
            g_pointerDragArmed = false;
            if (wParam & MK_RBUTTON)
                gpInputManager->Push(MESSAGE_RIGHT_BUTTON_UP, x, y, x, y);
            SetCapture(hwndApp);
        }
        return true;
    case WM_RBUTTONDOWN:
    case WM_RBUTTONDBLCLK:
        gpInputManager->Push(MESSAGE_RIGHT_BUTTON_NOTICE, RIGHT_BUTTON_NOTICE_DOWN, 0, x, y);
        return !(wParam & MK_CONTROL);
    case WM_RBUTTONUP:
        g_pointerDragArmed = false;
        gpInputManager->Push(MESSAGE_RIGHT_BUTTON_NOTICE, RIGHT_BUTTON_NOTICE_UP, 0, x, y);
        return true;
    }
    return true;
}

i32 MouseMessageHandler(HWND hwnd, UINT winMsg, WPARAM wParam, LPARAM lParam)
{
    message* e;
    i32 result;

    if (gpInputManager == NULL)
        return 1;
#if HOMM3_TEST_DRIVER
    if (TestDriverRejectsInput())
        return INPUT_MESSAGE_PASSED_ON;
#endif
    if (gpInputManager->status != baseManager::STATUS_ACTIVE)
        return 1;
    if (gpInputManager->bufferBusy != 0)
        return 1;
    if (gHDOptions.active
        && !hd_mouse_message(winMsg, wParam,
                             static_cast<i16>(LOWORD(lParam)),
                             static_cast<i16>(HIWORD(lParam))))
        return INPUT_MESSAGE_TAKEN;
    gpInputManager->bufferBusy = 1;
    e = &gpInputManager->iBuffer[gpInputManager->iTail];
    e->id = e->codeX = e->codeY = e->mouseX = e->mouseY = e->qualifier = 0;
    switch (winMsg) {
    case WM_MOUSEMOVE:
        e->id = MESSAGE_MOUSE_MOVE;
        goto setPosition;
    case WM_LBUTTONDBLCLK:
        e->id = MESSAGE_LEFT_BUTTON_DOWN;
        goto setPosition;
    case WM_LBUTTONDOWN:
        e->id = MESSAGE_LEFT_BUTTON_DOWN;
        SetCapture(hwndApp);
        goto setPosition;
    case WM_RBUTTONDOWN:
        e->id = MESSAGE_RIGHT_BUTTON_DOWN;
        SetCapture(hwndApp);
        goto setPosition;
    case WM_RBUTTONDBLCLK:
        e->id = MESSAGE_RIGHT_BUTTON_DOWN;
        goto setPosition;
    case WM_LBUTTONUP:
        e->id = MESSAGE_LEFT_BUTTON_UP;
        ReleaseCapture();
        goto setPosition;
    case WM_RBUTTONUP:
        e->id = MESSAGE_RIGHT_BUTTON_UP;
        ReleaseCapture();
    setPosition:
        e->codeX = static_cast<i16>(LOWORD(lParam));
        e->codeY = static_cast<i16>(HIWORD(lParam));
        e->mouseX = e->codeX;
        e->mouseY = e->codeY;
    }
    if (e->id != MESSAGE_NONE) {
        e->qualifier = gpInputManager->GetCurrQuals();
        gpInputManager->iTail++;
        gpInputManager->iTail %= inputManager::MAX_NUM_MESSAGES;
        if (gpInputManager->iHead == gpInputManager->iTail) {
            gpInputManager->iHead++;
            gpInputManager->iHead %= inputManager::MAX_NUM_MESSAGES;
        }
    }
    gpInputManager->bufferBusy = 0;
    result = e->id == MESSAGE_NONE;
    return result;
}

// Each message constructs itself. Open clears the queue again whenever
// the manager starts.
inputManager::inputManager()
{
    status = STATUS_INACTIVE;
    bufferBusy = 0;
    keyboardFilter = 1;
    keyboardInstalled = 0;
    mouseInstalled = 0;
    keyCodeType = 1;
    currWidgetID = NO_WIDGET_ID;
    prevDialog = NULL;
}

i32 inputManager::Open(i32 kFilter)
{
    memset(iBuffer, 0, sizeof(iBuffer));
    iTail = 0;
    iHead = 0;
    keyboardFilter = kFilter;
    MakeScanCodeTable();
    id = 4;
    priority = -1;
    status = STATUS_ACTIVE;
    strcpy(cMgrName, "inputManager");
    return 0;
}

void inputManager::Close()
{
    if (status != STATUS_ACTIVE)
        return;
    iTail = 0;
    iHead = 0;
    keyboardFilter = 0;
    status = STATUS_INACTIVE;
}

i32 inputManager::Main(message& msg)
{
    return 0;
}

void inputManager::Flush()
{
    Process1WindowsMessage();
    iTail = 0;
    iHead = 0;
}

message inputManager::GetEvent()
{
    message localEvent;

    PollSound();
#if HOMM3_TEST_DRIVER
    if (status == STATUS_ACTIVE && iHead == iTail)
        TestDriverInputIdle();
#endif
    if (status != STATUS_ACTIVE || iHead == iTail) {
        localEvent.id = MESSAGE_NONE;
        localEvent.qualifier = localEvent.codeX = localEvent.codeY = 0;
    } else {
        localEvent = iBuffer[iHead];
        iHead++;
        iHead %= MAX_NUM_MESSAGES;
        if (localEvent.id == MESSAGE_KEY_DOWN && keyCodeType == 0)
            AsciiConvert(localEvent);
    }
    return localEvent;
}

// Peek returns a copy without advancing the head.
message inputManager::PeekEvent()
{
    message localEvent;

    PollSound();
    if (status != STATUS_ACTIVE || iHead == iTail) {
        localEvent.id = MESSAGE_NONE;
        localEvent.qualifier = localEvent.codeX = localEvent.codeY = 0;
    } else {
        localEvent = iBuffer[iHead];
        iHead = iHead % MAX_NUM_MESSAGES;
        if (localEvent.id == MESSAGE_KEY_DOWN && keyCodeType == 0)
            AsciiConvert(localEvent);
    }
    return localEvent;
}

i32 inputManager::GetCurrQuals()
{
    i32 quals = 0;
    if (GetKeyState(VK_CONTROL) & 0x8000)
        quals |= MESSAGE_MODIFIER_CONTROL;
    if (GetKeyState(VK_MENU) & 0x8000)
        quals |= MESSAGE_MODIFIER_ALT;
    if (GetKeyState(VK_SHIFT) & 0x8000)
        quals |= MESSAGE_MODIFIER_SHIFT;
    return quals;
}

// Discard queued keys before interpreting input in the new mode.
void inputManager::SetKeyCodeType(i32 newType)
{
    keyCodeType = newType;
    Flush();
}

// Windows translates scan codes here. The HD edition has asked Windows
// for the character already (TypedKey); a key press the game itself made
// has none and uses the table.
void inputManager::AsciiConvert(message& msg)
{
    if (gHDOptions.active && (msg.extra & MESSAGE_KEY_TYPED)) {
        msg.codeX = static_cast<i32>(msg.extra & MESSAGE_KEY_CHARACTER_MASK);
        return;
    }
    if ((msg.codeX >= KEYCODE_F1 && msg.codeX <= KEYCODE_F10)
        || msg.codeX == KEYCODE_F11 || msg.codeX == KEYCODE_F12)
        msg.codeX = scanCodeTable[msg.codeX];
    else
        msg.codeX = scanCodeTable[msg.codeX] & 0xff;
    if ((msg.qualifier & MESSAGE_MODIFIER_SHIFT_KEYS) == 0) {
        if (msg.codeX > '@' && msg.codeX < '[')
            msg.codeX += 'a' - 'A';
    }
    if (msg.qualifier & MESSAGE_MODIFIER_SHIFT_KEYS) {
        switch (msg.codeX) {
        case '1': msg.codeX = '!'; break;
        case '2': msg.codeX = '@'; break;
        case '3': msg.codeX = '#'; break;
        case '4': msg.codeX = '$'; break;
        case '5': msg.codeX = '%'; break;
        case '6': msg.codeX = '^'; break;
        case '7': msg.codeX = '&'; break;
        case '8': msg.codeX = '*'; break;
        case '9': msg.codeX = '('; break;
        case '0': msg.codeX = ')'; break;
        case '-': msg.codeX = '_'; break;
        case '=': msg.codeX = '+'; break;
        case '\\': msg.codeX = '|'; break;
        case ';': msg.codeX = ':'; break;
        case '\'': msg.codeX = '"'; break;
        case ',': msg.codeX = '<'; break;
        case '.': msg.codeX = '>'; break;
        case '/': msg.codeX = '?'; break;
        }
    }
}

// The slots are fixed PC scan codes.
void inputManager::MakeScanCodeTable()
{
    for (u32 index = 0; index < SCAN_CODE_COUNT; index++)
        scanCodeTable[index] = static_cast<i16>(index << 8);
    scanCodeTable[0] = 0x00;
    scanCodeTable[1] = 0x1b;
    scanCodeTable[2] = '1';
    scanCodeTable[3] = '2';
    scanCodeTable[4] = '3';
    scanCodeTable[5] = '4';
    scanCodeTable[6] = '5';
    scanCodeTable[7] = '6';
    scanCodeTable[8] = '7';
    scanCodeTable[9] = '8';
    scanCodeTable[10] = '9';
    scanCodeTable[11] = '0';
    scanCodeTable[12] = '-';
    scanCodeTable[13] = '=';
    scanCodeTable[14] = KEYCODE_ASCII_DEL;
    scanCodeTable[15] = '\t';
    scanCodeTable[16] = 'Q';
    scanCodeTable[17] = 'W';
    scanCodeTable[18] = 'E';
    scanCodeTable[19] = 'R';
    scanCodeTable[20] = 'T';
    scanCodeTable[21] = 'Y';
    scanCodeTable[22] = 'U';
    scanCodeTable[23] = 'I';
    scanCodeTable[24] = 'O';
    scanCodeTable[25] = 'P';
    scanCodeTable[26] = '[';
    scanCodeTable[27] = ']';
    scanCodeTable[28] = '\n';
    scanCodeTable[29] = 0x1d00;
    scanCodeTable[30] = 'A';
    scanCodeTable[31] = 'S';
    scanCodeTable[32] = 'D';
    scanCodeTable[33] = 'F';
    scanCodeTable[34] = 'G';
    scanCodeTable[35] = 'H';
    scanCodeTable[36] = 'J';
    scanCodeTable[37] = 'K';
    scanCodeTable[38] = 'L';
    scanCodeTable[39] = ';';
    scanCodeTable[40] = '\'';
    scanCodeTable[41] = 0x2900;
    scanCodeTable[42] = 0x2a00;
    scanCodeTable[43] = '\\';
    scanCodeTable[44] = 'Z';
    scanCodeTable[45] = 'X';
    scanCodeTable[46] = 'C';
    scanCodeTable[47] = 'V';
    scanCodeTable[48] = 'B';
    scanCodeTable[49] = 'N';
    scanCodeTable[50] = 'M';
    scanCodeTable[51] = ',';
    scanCodeTable[52] = '.';
    scanCodeTable[53] = '/';
    scanCodeTable[54] = 0x3600;
    scanCodeTable[55] = '*';
    scanCodeTable[56] = 0x3800;
    scanCodeTable[57] = ' ';
    scanCodeTable[58] = 0x3a00;
    scanCodeTable[59] = 0x3b00;
    scanCodeTable[60] = 0x3c00;
    scanCodeTable[61] = 0x3d00;
    scanCodeTable[62] = 0x3e00;
    scanCodeTable[63] = 0x3f00;
    scanCodeTable[64] = 0x4000;
    scanCodeTable[65] = 0x4100;
    scanCodeTable[66] = 0x4200;
    scanCodeTable[67] = 0x4300;
    scanCodeTable[68] = 0x4400;
    scanCodeTable[69] = 0x4500;
    scanCodeTable[70] = 0x4600;
    scanCodeTable[71] = 0x4700;
    scanCodeTable[72] = 0x4800;
    scanCodeTable[73] = 0x4900;
    scanCodeTable[74] = '-';
    scanCodeTable[75] = 0x4b00;
    scanCodeTable[76] = 0x4c00;
    scanCodeTable[77] = 0x4d00;
    scanCodeTable[78] = '+';
    scanCodeTable[79] = 0x4f00;
    scanCodeTable[80] = 0x5000;
    scanCodeTable[81] = 0x5100;
    scanCodeTable[82] = 0x5200;
    scanCodeTable[83] = 0x5300;
    scanCodeTable[84] = 0x5400;
    scanCodeTable[85] = 0x5500;
    scanCodeTable[86] = 0x5600;
    scanCodeTable[87] = 0x5700;
    scanCodeTable[88] = 0x5800;
}

void inputManager::ForceMouseMove()
{
    message* e;

    if (bufferBusy)
        return;
    bufferBusy = 1;
    e = &iBuffer[iTail];
    e->id = MESSAGE_MOUSE_MOVE;
    gpMouseManager->MouseCoords(e->codeX, e->codeY);
    e->mouseX = e->codeX;
    e->mouseY = e->codeY;
    e->qualifier = GetCurrQuals();
    iTail++;
    iTail %= MAX_NUM_MESSAGES;
    if (iHead == iTail) {
        iHead++;
        iHead %= MAX_NUM_MESSAGES;
    }
    bufferBusy = 0;
}

void inputManager::Push(i32 msgId, i32 codeX, i32 codeY, i32 mouseX, i32 mouseY)
{
    if (status != STATUS_ACTIVE || bufferBusy)
        return;
    bufferBusy = true;
    message* e = &iBuffer[iTail];
    e->id = msgId;
    e->codeX = codeX;
    e->codeY = codeY;
    e->mouseX = mouseX;
    e->mouseY = mouseY;
    e->qualifier = GetCurrQuals();
    e->window = NULL;
    e->extra = 0;
    iTail++;
    iTail %= MAX_NUM_MESSAGES;
    if (iHead == iTail) {
        iHead++;
        iHead %= MAX_NUM_MESSAGES;
    }
    bufferBusy = false;
}

// The HD edition also passes the middle button and the mouse wheel to
// the game. A wheel reports its turn in steps of WHEEL_DELTA per notch;
// finer steps (smooth wheels, touch pads) add up until a notch is
// reached.
i32 HDMouseMessageHandler(u32 winMsg, u32 wParam, i32 x, i32 y)
{
    static i32 wheelTurn = 0;

    if (!gHDOptions.active || gpInputManager == NULL)
        return INPUT_MESSAGE_PASSED_ON;
    switch (winMsg) {
    case WM_MBUTTONDOWN:
    case WM_MBUTTONDBLCLK:
        SetCapture(hwndApp);
        gpInputManager->Push(MESSAGE_MIDDLE_BUTTON_DOWN, x, y, x, y);
        return INPUT_MESSAGE_TAKEN;
    case WM_MBUTTONUP:
        ReleaseCapture();
        g_pointerDragArmed = false;
        gpInputManager->Push(MESSAGE_MIDDLE_BUTTON_UP, x, y, x, y);
        return INPUT_MESSAGE_TAKEN;
    case WM_MOUSEWHEEL: {
        wheelTurn += static_cast<i16>(HIWORD(wParam));
        const i32 notches = wheelTurn / WHEEL_DELTA;
        if (notches == 0)
            return INPUT_MESSAGE_TAKEN;
        wheelTurn -= notches * WHEEL_DELTA;
        gpInputManager->Push(MESSAGE_MOUSE_WHEEL, notches, 0, x, y);
        return INPUT_MESSAGE_TAKEN;
    }
    }
    return INPUT_MESSAGE_PASSED_ON;
}

// The keys the HD edition passes to the game; every other key is held
// back (Pause, the Windows keys, F13 and up, media keys, the extra key
// of ISO keyboards...).
static bool IsHDGameKey(u32 virtualKey)
{
    switch (virtualKey) {
    case VK_BACK: case VK_TAB: case VK_RETURN: case VK_SHIFT: case VK_CONTROL:
    case VK_MENU: case VK_CAPITAL: case VK_ESCAPE: case VK_SPACE:
    case VK_PRIOR: case VK_NEXT: case VK_END: case VK_HOME:
    case VK_LEFT: case VK_UP: case VK_RIGHT: case VK_DOWN:
    case VK_SNAPSHOT: case VK_INSERT: case VK_DELETE: case VK_APPS:
    case VK_MULTIPLY: case VK_ADD: case VK_SUBTRACT: case VK_DECIMAL:
    case VK_DIVIDE: case VK_NUMLOCK: case VK_SCROLL:
        return true;
    }
    return (virtualKey >= '0' && virtualKey <= '9')
        || (virtualKey >= 'A' && virtualKey <= 'Z')
        || (virtualKey >= VK_NUMPAD0 && virtualKey <= VK_NUMPAD9)
        || (virtualKey >= VK_F1 && virtualKey <= VK_F12)
        || (virtualKey >= VK_OEM_1 && virtualKey <= VK_OEM_3)
        || (virtualKey >= VK_OEM_4 && virtualKey <= VK_OEM_7);
}

static void PushKey(i32 msgId, i32 scanCode)
{
    i32 x = 0;
    i32 y = 0;
    if (gpMouseManager)
        gpMouseManager->MouseCoords(x, y);
    gpInputManager->Push(msgId, scanCode, 0, x, y);
}

void HDPushKeyPress(i32 scanCode)
{
    if (!gpInputManager)
        return;
    PushKey(MESSAGE_KEY_DOWN, scanCode);
    PushKey(MESSAGE_KEY_UP, scanCode);
}

// The HD edition's keyboard: Alt and F10 reach the game as keys instead
// of opening the window menu; the arrows carry their own scan codes
// whatever the keyboard driver sends; with Num Lock on the number pad
// types the digits of the main row; keys outside the game's list are
// held back.
i32 HDKeyboardMessageHandler(u32 winMsg, u32 wParam, LPARAM& lParam)
{
    const i32 noScanCode = -1;

    if (!gHDOptions.active)
        return INPUT_MESSAGE_PASSED_ON;
    const bool down = winMsg == WM_KEYDOWN || winMsg == WM_SYSKEYDOWN;
    if (wParam == VK_MENU || wParam == VK_F10) {
        if (gpInputManager && gpInputManager->status == baseManager::STATUS_ACTIVE)
            PushKey(down ? MESSAGE_KEY_DOWN : MESSAGE_KEY_UP, HIWORD(lParam) & SCAN_CODE_MASK);
        return INPUT_MESSAGE_TAKEN;
    }
    if (!IsHDGameKey(wParam))
        return INPUT_MESSAGE_TAKEN;
    i32 scanCode = noScanCode;
    switch (wParam) {
    case VK_LEFT: scanCode = KEYCODE_LEFT; break;
    case VK_UP: scanCode = KEYCODE_UP; break;
    case VK_RIGHT: scanCode = KEYCODE_RIGHT; break;
    case VK_DOWN: scanCode = KEYCODE_DOWN; break;
    }
    if (GetKeyState(VK_NUMLOCK) & KEY_STATE_TOGGLED) {
        if (wParam == VK_NUMPAD0)
            scanCode = KEYCODE_0;
        else if (wParam >= VK_NUMPAD1 && wParam <= VK_NUMPAD9)
            scanCode = KEYCODE_1 + i32(wParam - VK_NUMPAD1);
        else if (wParam == VK_DECIMAL)
            scanCode = KEYCODE_PERIOD;
    }
    if (scanCode != noScanCode)
        lParam = (lParam & ~(LPARAM(SCAN_CODE_MASK) << SCAN_CODE_SHIFT))
            | (LPARAM(scanCode) << SCAN_CODE_SHIFT);
    return INPUT_MESSAGE_PASSED_ON;
}

// UI.CapsAsEnter: Caps Lock presses Enter and never locks. A keyboard
// hook takes the key before Windows toggles the lock; it acts only while
// the game window is in front.
static bool g_gameInFront = false;
static HHOOK g_capsHook = NULL;

#ifndef WH_KEYBOARD_LL
#define WH_KEYBOARD_LL 13
typedef struct tagKBDLLHOOKSTRUCT {
    DWORD vkCode;
    DWORD scanCode;
    DWORD flags;
    DWORD time;
    u32 dwExtraInfo;
} KBDLLHOOKSTRUCT;
#endif

static LRESULT CALLBACK CapsAsEnterHook(int code, WPARAM wParam, LPARAM lParam)
{
    // The answer that keeps the key from Windows and every other program.
    const LRESULT keyTaken = 1;
    const KBDLLHOOKSTRUCT* key = reinterpret_cast<const KBDLLHOOKSTRUCT*>(lParam);
    if (code == HC_ACTION && g_gameInFront && key->vkCode == VK_CAPITAL) {
        if (gpInputManager && (wParam == WM_KEYDOWN || wParam == WM_KEYUP))
            gpInputManager->Push(wParam == WM_KEYDOWN ? MESSAGE_KEY_DOWN : MESSAGE_KEY_UP,
                                 KEYCODE_ENTER, 0, 0, 0);
        return keyTaken;
    }
    return CallNextHookEx(g_capsHook, code, wParam, lParam);
}

static void SwitchCapsLockOff()
{
    if (GetKeyState(VK_CAPITAL) & KEY_STATE_TOGGLED) {
        keybd_event(VK_CAPITAL, KEYCODE_CAPS_LOCK, 0, 0);
        keybd_event(VK_CAPITAL, KEYCODE_CAPS_LOCK, KEYEVENTF_KEYUP, 0);
    }
}

void HDStartCapsAsEnter()
{
    if (!gHDOptions.active || !gHDOptions.capsAsEnter || g_capsHook)
        return;
    const DWORD everyThread = 0;
    SwitchCapsLockOff();
    g_gameInFront = GetForegroundWindow() == hwndApp;
    g_capsHook = SetWindowsHookExA(WH_KEYBOARD_LL, CapsAsEnterHook,
                                   GetModuleHandleA(NULL), everyThread);
}

void HDGameWindowActivated(bool active)
{
    if (!g_capsHook)
        return;
    g_gameInFront = false;
    if (active) {
        SwitchCapsLockOff();
        g_gameInFront = true;
    }
}
