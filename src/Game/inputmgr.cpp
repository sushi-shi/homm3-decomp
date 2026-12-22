#include <stdlib.h>
#include <string.h>

#include "inputmgr.h"
#include "platform.h"

#include "advmgr.h"
#include "hdoptions.h"
#include "adventuremapwindow.h"
#include "remote.h"
#include "kbwin.h"
#include "message.h"
#include "mousemgr.h"
#include "soundmgr.h"
#include "terrain.h"
#include "textntry.h"
#include "winmgr.h"
#include "hdoptions.h"

// Unused. It sits between the Rough and Swamp terrain masks in the
// Windows build.
int iLastBWOnScreenCheck;

int KeyboardMessageHandler(HWND hwnd, unsigned winMsg, unsigned wParam, long lParam)
{
    message* e;

    if (gpInputManager == NULL)
        return 1;
    if (gpInputManager->status != baseManager::STATUS_ACTIVE)
        return 1;
    e = &gpInputManager->iBuffer[gpInputManager->iTail];
    e->id = e->codeX = e->codeY = e->mouseX = e->mouseY = e->qualifier = 0;
    switch (winMsg) {
    case WM_KEYDOWN:
        e->id = MESSAGE_KEY_DOWN;
        e->codeX = HIWORD(lParam) & 0xff;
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
static int g_pointerDragX;
static int g_pointerDragY;

void ArmPointerDrag(int x, int y)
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
static bool hd_mouse_message(unsigned winMsg, unsigned wParam, int x, int y)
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
        gpInputManager->Push(MESSAGE_RIGHT_BUTTON_NOTICE, 1, 0, x, y);
        return !(wParam & MK_CONTROL);
    case WM_RBUTTONUP:
        g_pointerDragArmed = false;
        gpInputManager->Push(MESSAGE_RIGHT_BUTTON_NOTICE, 0, 0, x, y);
        return true;
    }
    return true;
}

int MouseMessageHandler(HWND hwnd, unsigned winMsg, unsigned wParam, long lParam)
{
    message* e;
    int result;

    if (gpInputManager == NULL)
        return 1;
    if (gpInputManager->status != baseManager::STATUS_ACTIVE)
        return 1;
    if (gpInputManager->bufferBusy != 0)
        return 1;
    if (gHDOptions.active
        && !hd_mouse_message(winMsg, wParam,
                             static_cast<short>(LOWORD(lParam)),
                             static_cast<short>(HIWORD(lParam))))
        return 0;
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
        e->codeX = static_cast<short>(LOWORD(lParam));
        e->codeY = static_cast<short>(HIWORD(lParam));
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

int inputManager::Open(int kFilter)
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

int inputManager::Main(message& msg)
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

int inputManager::GetCurrQuals()
{
    int quals = 0;
    if (GetKeyState(VK_CONTROL) & 0x8000)
        quals |= MESSAGE_MODIFIER_CONTROL;
    if (GetKeyState(VK_MENU) & 0x8000)
        quals |= MESSAGE_MODIFIER_ALT;
    if (GetKeyState(VK_SHIFT) & 0x8000)
        quals |= MESSAGE_MODIFIER_SHIFT;
    return quals;
}

// Discard queued keys before interpreting input in the new mode.
void inputManager::SetKeyCodeType(int newType)
{
    keyCodeType = newType;
    Flush();
}

// Windows translates scan codes here.
void inputManager::AsciiConvert(message& msg)
{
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
    for (unsigned index = 0; index < SCAN_CODE_COUNT; index++)
        scanCodeTable[index] = static_cast<short>(index << 8);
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

void inputManager::Push(int msgId, int codeX, int codeY, int mouseX, int mouseY)
{
    if (status != STATUS_ACTIVE || bufferBusy)
        return;
    bufferBusy = 1;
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
    bufferBusy = 0;
}

// The HD edition also passes the middle button and the mouse wheel to
// the game. A wheel reports its turn in steps of WHEEL_DELTA per notch;
// finer steps (smooth wheels, touch pads) add up until a notch is
// reached.
int HDMouseMessageHandler(unsigned winMsg, unsigned wParam, int x, int y)
{
    static int wheelTurn = 0;

    if (!gHDOptions.active || gpInputManager == NULL)
        return 1;
    switch (winMsg) {
    case WM_MBUTTONDOWN:
    case WM_MBUTTONDBLCLK:
        SetCapture(hwndApp);
        gpInputManager->Push(MESSAGE_MIDDLE_BUTTON_DOWN, x, y, x, y);
        return 0;
    case WM_MBUTTONUP:
        ReleaseCapture();
        g_pointerDragArmed = false;
        gpInputManager->Push(MESSAGE_MIDDLE_BUTTON_UP, x, y, x, y);
        return 0;
    case WM_MOUSEWHEEL: {
        wheelTurn += static_cast<short>(HIWORD(wParam));
        const int notches = wheelTurn / WHEEL_DELTA;
        if (notches == 0)
            return 0;
        wheelTurn -= notches * WHEEL_DELTA;
        gpInputManager->Push(MESSAGE_MOUSE_WHEEL, notches, 0, x, y);
        return 0;
    }
    }
    return 1;
}
