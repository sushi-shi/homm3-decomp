#include <string.h>

#include "inputmgr.h"
#include "platform.h"

#include "advmgr.h"
#include "adventuremapwindow.h"
#include "remote.h"
#include "kbwin.h"
#include "message.h"
#include "mousemgr.h"
#include "soundmgr.h"
#include "terrain.h"
#include "textntry.h"
#include "redrawcheck.h"
#include "winmgr.h"
#include "charset.h"
#include "language.h"
#include "Platform/Keyboard.h"

// Unused. It sits between the Rough and Swamp terrain masks in the
// Windows build.
i32 iLastBWOnScreenCheck;

// Bits 16 to 23 of lParam are the key's scan code.
i32 KeyboardMessageHandler(platform::WindowHandle, u32 winMsg,
    platform::MessageWord wParam, platform::MessageLong lParam)
{
    message* e;

    if (gpInputManager == NULL)
        return 1;
    if (gpInputManager->status != baseManager::STATUS_ACTIVE)
        return 1;
    e = &gpInputManager->iBuffer[gpInputManager->iTail];
    e->id = e->codeX = e->codeY = e->mouseX = e->mouseY = e->qualifier = 0;
    switch (winMsg) {
    case platform::messageKeyDown:
        e->id = MESSAGE_KEY_DOWN;
        e->codeX = (lParam >> 16) & 0xff;
        break;
    case platform::messageKeyUp:
        e->id = MESSAGE_KEY_UP;
        e->codeX = (lParam >> 16) & 0xff;
        break;
    }
#ifndef _WIN32
    // The character waits here until AsciiConvert takes it.
    e->extra = winMsg == platform::messageKeyDown ? platform::typedCharacter(wParam) : 0;
#endif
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
                    AppCommand(hwndApp, platform::messageCommand, KBWIN_MENU_HELP, 0);
                if (e->id == MESSAGE_KEY_DOWN && e->codeX == KEYCODE_F4)
                    AppCommand(hwndApp, platform::messageCommand, KBWIN_MENU_FULLSCREEN, 0);
            }
        }
    }
    return e->id == MESSAGE_NONE;
}

// The low half of lParam is the pointer's x and the high half its y.
i32 MouseMessageHandler(platform::WindowHandle, u32 winMsg,
    platform::MessageWord, platform::MessageLong lParam)
{
    message* e;
    i32 result;

    if (gpInputManager == NULL)
        return 1;
    if (gpInputManager->status != baseManager::STATUS_ACTIVE)
        return 1;
    if (gpInputManager->bufferBusy != 0)
        return 1;
    gpInputManager->bufferBusy = 1;
    e = &gpInputManager->iBuffer[gpInputManager->iTail];
    e->id = e->codeX = e->codeY = e->mouseX = e->mouseY = e->qualifier = 0;
    switch (winMsg) {
    case platform::messagePointerMove:
        e->id = MESSAGE_MOUSE_MOVE;
        goto setPosition;
    case platform::messageLeftDoubleClick:
        e->id = MESSAGE_LEFT_BUTTON_DOWN;
        goto setPosition;
    case platform::messageLeftDown:
        e->id = MESSAGE_LEFT_BUTTON_DOWN;
        platform::capturePointer(hwndApp);
        goto setPosition;
    case platform::messageRightDown:
        e->id = MESSAGE_RIGHT_BUTTON_DOWN;
        platform::capturePointer(hwndApp);
        goto setPosition;
    case platform::messageRightDoubleClick:
        e->id = MESSAGE_RIGHT_BUTTON_DOWN;
        goto setPosition;
    case platform::messageLeftUp:
        e->id = MESSAGE_LEFT_BUTTON_UP;
        platform::releasePointer();
        goto setPosition;
    case platform::messageRightUp:
        e->id = MESSAGE_RIGHT_BUTTON_UP;
        platform::releasePointer();
    setPosition:
        e->codeX = static_cast<i16>(lParam);
        e->codeY = static_cast<i16>(lParam >> 16);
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
    if (status != STATUS_ACTIVE || iHead == iTail) {
        localEvent.id = MESSAGE_NONE;
        localEvent.qualifier = localEvent.codeX = localEvent.codeY = 0;
        HOMM3_CHECK_IDLE();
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
    if (platform::isKeyDown(platform::keyControl))
        quals |= MESSAGE_MODIFIER_CONTROL;
    if (platform::isKeyDown(platform::keyAlt))
        quals |= MESSAGE_MODIFIER_ALT;
    if (platform::isKeyDown(platform::keyShift))
        quals |= MESSAGE_MODIFIER_SHIFT;
    return quals;
}

// Discard queued keys before interpreting input in the new mode.
void inputManager::SetKeyCodeType(i32 newType)
{
    keyCodeType = newType;
    Flush();
}

// Windows translates scan codes here.
void inputManager::AsciiConvert(message& msg)
{
#ifndef _WIN32
    // What the player's own layout types comes first. The scan code tables
    // answer when it types nothing the language can write.
    char typed[platform::kCharacterBytes];
    i32 count = platform::encodeCharacter(msg.extra, language::CodePage(), typed);
    msg.extra = 0;
    if (count == 1) {
        msg.codeX = static_cast<u8>(typed[0]);
        return;
    }
    // Text entry takes both bytes with GetWideCharacter.
    if (count == 2) {
        msg.codeX = static_cast<u8>(typed[0]);
        msg.extra = msg.codeX << 8 | static_cast<u8>(typed[1]);
        return;
    }
#endif
    // A language pack brings its release's keyboard (docs/localization.md).
    if (language::TypedKey(msg.codeX, msg.qualifier))
        return;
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

// The two bytes of the character that AsciiConvert left in the message, if
// the player typed a double-byte one. Windows' key messages carry none.
bool inputManager::GetWideCharacter(const message& msg, char* bytes) const
{
#ifndef _WIN32
    if (CharacterSet::selected() && CharacterSet::isWide(msg.extra)) {
        bytes[0] = static_cast<char>(msg.extra >> 8);
        bytes[1] = static_cast<char>(msg.extra);
        return true;
    }
#endif
    return false;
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
