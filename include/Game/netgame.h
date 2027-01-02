#ifndef HOMM3_NETGAME_H
#define HOMM3_NETGAME_H

#include "Platform/Utf8.h"
#include "fixed_ints.h"

enum eNetGameType {
    MP_SINGLE = 0,
    MP_IPX = 1,
    MP_TCP = 2,
    MP_HOTSEAT = 3,
    MP_SERIAL = 4,
    MP_MODEM = 5
};

// Starting or loading a game resets both legacy selections. The network mode
// is recorded separately from hosting or joining a session.
const i32 MP_TYPE_RESET = 10;
const i32 MP_BASE_NETWORK = 1;
enum EMPExtendedType {
    MP_EXTENDED_HOST = 1,
    MP_EXTENDED_JOIN = 2
};

// Hot-seat play counts as multiplayer. The local slot follows the
// current human player, falling back to the last human slot during
// an AI turn. Other modes use the fixed local slot.
extern eNetGameType iMPNetProtocol;

void InitRemote(eNetGameType iMPType, utf8::View sUserName);
// address: the computer to look for sessions on, or NULL.
bool InitConnection(utf8::View address);

#endif
