// message.h - the basewin message record (header-only in the original;
// homm2's BASE/message.h is the template).
#ifndef HOMM3_MESSAGE_H
#define HOMM3_MESSAGE_H

#include "struct.h"

class heroWindow;

// Message-id domain.
enum EMessageId {
    // The empty-queue message. inputManager::GetEvent and its PeekEvent
    // twin store `id = 0; codeY = 0; codeX = 0; qualifier = 0` whenever
    // the ring is drained, and advManager::Main cases on it to run the
    // idle animation frame.
    MESSAGE_NONE = 0,
    MESSAGE_KEY_DOWN = 1,
    MESSAGE_KEY_UP = 2,
    MESSAGE_MOUSE_MOVE = 4,
    MESSAGE_LEFT_BUTTON_DOWN = 8,
    MESSAGE_LEFT_BUTTON_UP = 0x10,
    MESSAGE_RIGHT_BUTTON_DOWN = 0x20,
    MESSAGE_RIGHT_BUTTON_UP = 0x40,
    MESSAGE_WIDGET = 0x200,
    // The executive-arm flag bit (homm2 MESSAGE_EXECUTIVE):
    // executive::MainLoop only honours the command in codeX when a
    // forwarded message carries it.
    MESSAGE_EXECUTIVE = 0x4000
};

// baseManager::Main's dispatch verdicts as executive::MainLoop
// switches on them (homm2 BASE/message.h MessageDispatchResult
// names/values carried over verbatim; CONTINUE = 0 is the untaken
// default arm).
enum EMessageDispatchResult {
    MESSAGE_DISPATCH_CONSUME = 0x1,
    MESSAGE_DISPATCH_FORWARD = 0x2
};

// Executive commands carried in codeX of a MESSAGE_EXECUTIVE-flagged
// message.
enum EExecutiveCommand {
    EXECUTIVE_COMMAND_TERMINATE_LOOP = 0x1,
    EXECUTIVE_COMMAND_REMOVE_MANAGER = 0x2,
    EXECUTIVE_COMMAND_RETURN_RESULT = 0x4
};

// Modifier bits carried in message::qualifier (homm2 lineage names):
// button::Select latches qualifier & MASK into iLeftRightSave and the
// right-select stamp writes RIGHT.
enum EMessageModifiers {
    // homm2 splits bit 0/1 into right/left shift.
    MESSAGE_MODIFIER_SHIFT = 1,
    // AsciiConvert gates the shifted-symbol map on `qualifier & 3`;
    // homm2 splits those two bits into right/left shift.
    MESSAGE_MODIFIER_SHIFT_KEYS = 3,
    MESSAGE_MODIFIER_CONTROL = 4,
    // CONTROL's pair-mask, the same shape SHIFT_KEYS has three lines up:
    // advManager::ProcessMapSelect gates its "keep the existing path" arm
    // on `qualifier & 0xc`, and 0xc is CONTROL plus the bit the homm2
    // lineage splits off as the second control key.
    MESSAGE_MODIFIER_CONTROL_KEYS = 0xc,
    MESSAGE_MODIFIER_ALT = 0x20,
    MESSAGE_MODIFIER_RIGHT = 0x200,
    MESSAGE_MODIFIER_MASK = 0x300
};

#endif
