#include "va.h"

#include <string.h>

#include "inputmgr.h"
#include "platform.h"

#include "advmgr.h"
#include "remote.h"
#include "kbwin.h"
#include "message.h"
#include "mousemgr.h"
#include "soundmgr.h"
#include "terrain.h"
#include "textntry.h"
#include "winmgr.h"

// Dead in retail (never used; confirmed in Complete): retail keeps the cell,
// and no code reads or writes it.
// Dreamcast's inputmgr.obj global; no retail code reads it, and retail keeps
// an unreferenced cell at 0x699224, where its name falls in the .bss walk
// (between the rough and swamp masks).
DATA(0x00699224) int iLastBWOnScreenCheck;

VA(0x004ec0e0, 0x1AB)
DC_ADDRESS(0x0dc894, 0x20c)
DC_LOC(48, 138)
int KeyboardMessageHandler(void* hwnd, unsigned winMsg, unsigned wParam, long lParam)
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
    if (e->id != 0) {
        int quals = gpInputManager->GetCurrQuals();
        e->qualifier = quals;
        gpInputManager->iTail++;
        gpInputManager->iTail %= inputManager::MAX_NUM_MESSAGES;
        if (gpInputManager->iHead == gpInputManager->iTail) {
            gpInputManager->iHead++;
            gpInputManager->iHead %= inputManager::MAX_NUM_MESSAGES;
        }
        gpInputManager->extendFlag = 0;
        if (gpWindowManager->status == baseManager::STATUS_ACTIVE) {
            if (gpAdvManager == NULL || gpAdvManager->advWindow == NULL
                || gpAdvManager->advWindow->chatEdit->focus == 0) {
                if (e->id == MESSAGE_KEY_DOWN && e->codeX == KEYCODE_F1)
                    AppCommand(hwndApp, WM_COMMAND, KBWIN_MENU_HELP, 0);
                if (e->id == MESSAGE_KEY_DOWN && e->codeX == KEYCODE_F4)
                    AppCommand(hwndApp, WM_COMMAND, KBWIN_MENU_FULLSCREEN, 0);
            }
        }
    }
    return e->id == 0;
}

VA(0x004ec290, 0x1CC)
DC_ADDRESS(0x0dcaa0, 0x1ac)
DC_LOC(190, 80)
int MouseMessageHandler(void* hwnd, unsigned winMsg, unsigned wParam, long lParam)
{
    message* e;
    int x;
    int y;

    if (gpInputManager == NULL)
        return 1;
    if (gpInputManager->status != baseManager::STATUS_ACTIVE)
        return 1;
    if (gpInputManager->bufferBusy != 0)
        return 1;
    gpInputManager->bufferBusy = 1;
    e = &gpInputManager->iBuffer[gpInputManager->iTail];
    e->id = e->codeX = e->codeY = e->mouseX = e->mouseY = e->qualifier = 0;
    bool hasPosition = true;
    switch (winMsg) {
    case WM_MOUSEMOVE:
        e->id = MESSAGE_MOUSE_MOVE;
        break;
    case WM_LBUTTONDBLCLK:
        e->id = MESSAGE_LEFT_BUTTON_DOWN;
        break;
    case WM_LBUTTONDOWN:
        e->id = MESSAGE_LEFT_BUTTON_DOWN;
        SetCapture(hwndApp);
        break;
    case WM_RBUTTONDOWN:
        e->id = MESSAGE_RIGHT_BUTTON_DOWN;
        SetCapture(hwndApp);
        break;
    case WM_RBUTTONDBLCLK:
        e->id = MESSAGE_RIGHT_BUTTON_DOWN;
        break;
    case WM_LBUTTONUP:
        e->id = MESSAGE_LEFT_BUTTON_UP;
        ReleaseCapture();
        break;
    case WM_RBUTTONUP:
        e->id = MESSAGE_RIGHT_BUTTON_UP;
        ReleaseCapture();
        break;
    default:
        hasPosition = false;
        break;
    }
    if (hasPosition) {
        x = static_cast<short>(LOWORD(lParam));
        y = static_cast<short>(HIWORD(lParam));
        e->codeX = x;
        e->codeY = y;
        e->mouseX = x;
        e->mouseY = y;
    }
    if (e->id != 0) {
        int quals = gpInputManager->GetCurrQuals();
        e->qualifier = quals;
        gpInputManager->iTail++;
        gpInputManager->iTail %= inputManager::MAX_NUM_MESSAGES;
        if (gpInputManager->iHead == gpInputManager->iTail) {
            gpInputManager->iHead++;
            gpInputManager->iHead %= inputManager::MAX_NUM_MESSAGES;
        }
    }
    gpInputManager->bufferBusy = 0;
    return e->id == 0;
}

// The message array is built by its canonical default constructor during
// member construction rather than in this constructor body.
VA(0x004ec460, 0x6F)
DC_ADDRESS(0x0dd97c, 0x68)
MAC_ADDRESS(0x10e068, 0x7c)
DC_LOC(779, 15)
inputManager::inputManager()
{
    keyboardFilter = 1;
    keyCodeType = 1;
    status = 0;
    bufferBusy = 0;
    keyboardInstalled = 0;
    mouseInstalled = 0;
    currWidgetID = -1;
    prevDialog = 0;
}

VA(0x004ec4d0, 0x6D)
DC_ADDRESS(0x0dd9e4, 0x4a)
MAC_ADDRESS(0x10e10c, 0x78)
OD_ADDRESS(0x589160, 0x8d)
DC_LOC(796, 20)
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
    strcpy(cMgrName, DATA_COMPGEN(0x0067f544, inputManagerName, "inputManager"));
    return 0;
}

VA(0x004ec540, 0x1E)
DC_ADDRESS(0x0dda30, 0x1e)
MAC_ADDRESS(0x10e184, 0x24)
OD_ADDRESS(0x589210, 0x4f)
DC_LOC(821, 14)
void inputManager::Close()
{
    if (status != STATUS_ACTIVE)
        return;
    iTail = 0;
    iHead = 0;
    keyboardFilter = 0;
    status = 0;
}

VA(0x004ec560, 0x5)
DC_ADDRESS(0x0dda50, 0x4)
MAC_ADDRESS(0x10e1a8, 0x8)
DC_LOC(844, 3)  // DC stub
int inputManager::Main(message& msg)
{
    return 0;
}

VA(0x004ec570, 0x18)
DC_ADDRESS(0x0dda54, 0x20)
MAC_ADDRESS(0x10e1b0, 0x38)
OD_ADDRESS(0x5892a0, 0x32)
DC_LOC(855, 6)
void inputManager::Flush()
{
    Process1WindowsMessage();
    iTail = 0;
    iHead = 0;
}

VA(0x004ec590, 0xAE)
DC_ADDRESS(0x0dda74, 0x19e)
MAC_ADDRESS(0x10e1e8, 0x15c)
DC_LOC(864, 45)
message inputManager::GetEvent()
{
    message localEvent;

    PollSound();
    if (status == STATUS_ACTIVE && iHead != iTail) {
        localEvent = iBuffer[iHead];
        iHead = (iHead + 1) % MAX_NUM_MESSAGES;
        if (localEvent.id == MESSAGE_KEY_DOWN && keyCodeType == 0)
            AsciiConvert(&localEvent);
    } else {
        localEvent.id = 0;
        localEvent.codeY = 0;
        localEvent.codeX = 0;
        localEvent.qualifier = 0;
    }
    return localEvent;
}

VA(0x004ec640, 0xAD)
DC_ADDRESS(0x0ddc14, 0xf2)
MAC_ADDRESS(0x10e344, 0x154)
DC_LOC(913, 24)
message inputManager::PeekEvent()
{
    message localEvent;

    PollSound();
    if (status == STATUS_ACTIVE && iHead != iTail) {
        localEvent = iBuffer[iHead];
        iHead = iHead % MAX_NUM_MESSAGES;
        if (localEvent.id == MESSAGE_KEY_DOWN && keyCodeType == 0)
            AsciiConvert(&localEvent);
    } else {
        localEvent.id = 0;
        localEvent.codeY = 0;
        localEvent.codeX = 0;
        localEvent.qualifier = 0;
    }
    return localEvent;
}

// DC973..978 and the retained keyboard/mouse bridges use the same three
// GetKeyState queries in control/alt/shift order; inlined in
// KeyboardMessageHandler, MouseMessageHandler and ForceMouseMove. The
// member does not read its receiver.
DC_ADDRESS(0x0ddd08, 0x42)
MAC_ADDRESS(0x10e498, 0x80)
DC_LOC(970, 11)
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

// DC985 stores the mode and calls Flush. Complete retains keyCodeType
// at +0x950 and tests it in GetEvent/PeekEvent. No retained setter VA or
// new call site is asserted for this ordinary source API.
DC_ADDRESS(0x0ddd4c, 0x12)
DC_LOC(984, 4)
void inputManager::SetKeyCodeType(int newType)
{
    keyCodeType = newType;
    Flush();
}

// Mac copies the pretranslated message codeY field to codeX; Complete's
// Windows body decodes scan codes and shift state instead.
VA(0x004ec6f0, 0x1C6)
DC_ADDRESS(0x0ddd60, 0x114)
MAC_ADDRESS(0x10e55c, 0xc)
OD_ADDRESS(0x5895d0, 0x248)
DC_LOC(991, 47)
void inputManager::AsciiConvert(message* msg)
{
    if ((msg->codeX >= KEYCODE_F1 && msg->codeX <= KEYCODE_F10)
        || msg->codeX == KEYCODE_F11 || msg->codeX == KEYCODE_F12)
        msg->codeX = scanCodeTable[msg->codeX];
    else
        msg->codeX = scanCodeTable[msg->codeX] & 0xff;
    if ((msg->qualifier & MESSAGE_MODIFIER_SHIFT_KEYS) == 0) {
        if (msg->codeX > '@' && msg->codeX < '[')
            msg->codeX += 'a' - 'A';
    }
    if (msg->qualifier & MESSAGE_MODIFIER_SHIFT_KEYS) {
        switch (msg->codeX) {
        case '1': msg->codeX = '!'; break;
        case '2': msg->codeX = '@'; break;
        case '3': msg->codeX = '#'; break;
        case '4': msg->codeX = '$'; break;
        case '5': msg->codeX = '%'; break;
        case '6': msg->codeX = '^'; break;
        case '7': msg->codeX = '&'; break;
        case '8': msg->codeX = '*'; break;
        case '9': msg->codeX = '('; break;
        case '0': msg->codeX = ')'; break;
        case '-': msg->codeX = '_'; break;
        case '=': msg->codeX = '+'; break;
        case '\\': msg->codeX = '|'; break;
        case ';': msg->codeX = ':'; break;
        case '\'': msg->codeX = '"'; break;
        case ',': msg->codeX = '<'; break;
        case '.': msg->codeX = '>'; break;
        case '/': msg->codeX = '?'; break;
        }
    }
}

VA(0x004ec8c0, 0x340)
DC_ADDRESS(0x0dde74, 0x1d0)
OD_ADDRESS(0x5898b0, 0x470)
DC_LOC(1040, 95)
void inputManager::MakeScanCodeTable()
{
    for (unsigned index = 0; index < 128; index++)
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
    scanCodeTable[14] = 0x7f;
    scanCodeTable[15] = 0x09;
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
    scanCodeTable[28] = 0x0a;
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

VA(0x004ecc00, 0xCA)
DC_ADDRESS(0x0de044, 0xa4)
MAC_ADDRESS(0x10e568, 0xe8)
DC_LOC(1139, 26)
void inputManager::ForceMouseMove()
{
    message* e;
    int quals;

    if (bufferBusy)
        return;
    bufferBusy = 1;
    e = &iBuffer[iTail];
    e->id = MESSAGE_MOUSE_MOVE;
    gpMouseManager->MouseCoords(e->codeX, e->codeY);
    e->mouseX = e->codeX;
    e->mouseY = e->codeY;
    quals = GetCurrQuals();
    e->qualifier = quals;
    iTail = (iTail + 1) % MAX_NUM_MESSAGES;
    if (iHead == iTail)
        iHead = (iHead + 1) % MAX_NUM_MESSAGES;
    bufferBusy = 0;
}
