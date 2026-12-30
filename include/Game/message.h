#ifndef HOMM3_MESSAGE_H
#define HOMM3_MESSAGE_H

#include "struct.h"

class heroWindow;

// Message and dispatch names follow HoMM2's BASE/message.h.
enum EMessageId {
    // An empty queue gives the adventure manager an idle animation tick.
    MESSAGE_NONE = 0,
    MESSAGE_KEY_DOWN = 1,
    MESSAGE_KEY_UP = 2,
    MESSAGE_MOUSE_MOVE = 4,
    MESSAGE_LEFT_BUTTON_DOWN = 8,
    MESSAGE_LEFT_BUTTON_UP = 0x10,
    MESSAGE_RIGHT_BUTTON_DOWN = 0x20,
    MESSAGE_RIGHT_BUTTON_UP = 0x40,
    // The middle button and the mouse wheel reach the game only with the
    // HD data folder. The buttons carry the pointer as the others do;
    // the wheel carries the pointer in mouseX and mouseY and in codeX
    // the notches turned, positive away from the player (up). Windows
    // that do not use them ignore them.
    MESSAGE_MIDDLE_BUTTON_DOWN = 0x80,
    MESSAGE_MIDDLE_BUTTON_UP = 0x100,
    MESSAGE_WIDGET = 0x200,
    MESSAGE_MOUSE_WHEEL = 0x400,
    // HD edition: the right button went down or up (codeX, an
    // ERightButtonNotice) at mouseX, mouseY. It comes before the
    // ordinary button message, which windows may turn into widget
    // messages, so the adventure manager learns of every press; a press
    // with Ctrl held has no other message.
    MESSAGE_RIGHT_BUTTON_NOTICE = 0x800,
    // MainLoop tests this bit in forwarded messages before reading codeX.
    MESSAGE_EXECUTIVE = 0x4000
};

enum ERightButtonNotice {
    RIGHT_BUTTON_NOTICE_UP = 0,
    RIGHT_BUTTON_NOTICE_DOWN = 1
};

// With the HD data folder the extra value of a key press holds this bit
// and, in its low byte, the character the key types on the player's
// keyboard layout, 0 for none (inputManager::AsciiConvert).
const i32 MESSAGE_KEY_TYPED = 0x10000;
const i32 MESSAGE_KEY_CHARACTER_MASK = 0xff;

// A zero result continues dispatch to the next manager.
enum EMessageDispatchResult {
    MESSAGE_DISPATCH_CONSUME = 0x1,
    MESSAGE_DISPATCH_FORWARD = 0x2
};

// Only RETURN_RESULT copies message::extra into dialogReturn.
enum EExecutiveCommand {
    EXECUTIVE_COMMAND_TERMINATE_LOOP = 0x1,
    EXECUTIVE_COMMAND_REMOVE_MANAGER = 0x2,
    EXECUTIVE_COMMAND_RETURN_RESULT = 0x4
};

// button::Select saves the mouse bits until Deselect.
enum EMessageModifiers {
    // GetCurrQuals sets one bit per key. AsciiConvert and ProcessMapSelect
    // test both bits of the older left and right modifier masks.
    MESSAGE_MODIFIER_SHIFT = 1,
    MESSAGE_MODIFIER_SHIFT_KEYS = 3,
    MESSAGE_MODIFIER_CONTROL = 4,
    MESSAGE_MODIFIER_CONTROL_KEYS = 0xc,
    MESSAGE_MODIFIER_ALT = 0x20,
    MESSAGE_MODIFIER_RIGHT = 0x200,
    MESSAGE_MODIFIER_MASK = 0x300
};

#endif
