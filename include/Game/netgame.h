// netgame.h - the multiplayer-protocol selector.

#ifndef HOMM3_NETGAME_H
#define HOMM3_NETGAME_H

enum eNetGameType {
    MP_SINGLE = 0,
    MP_IPX = 1,
    MP_TCP = 2,
    MP_HOTSEAT = 3,
    MP_SERIAL = 4,
    MP_MODEM = 5
};

extern eNetGameType iMPNetProtocol;

#endif
