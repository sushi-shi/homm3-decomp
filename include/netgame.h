// netgame.h - the multiplayer-protocol selector.

// `eNetGameType` is a Dreamcast LF_ENUM (NB11 enum records),
// and the DC roster also names the global that carries it:
// ?iMPNetProtocol@@3W4eNetGameType@@A, dc 0xcc2c. On retail that global
// is .bss 0x6989f0, byte-identified in game.obj - game::GetLocalPlayer,
// game::GetLocalPlayerGamePos and game::IsMultiplayer all branch on
// `== 3`, and 3 is MP_HOTSEAT, which is exactly the mode where "the
// local player" is whoever's turn it is rather than a fixed slot.

// The DC attributes InitRemote(eNetGameType, const char*) to remote.obj;
// the enum keeps its own domain header so the game.obj readers need not
// include remote.h.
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

// .bss 0x6989f0, defined in remote.cpp.
extern eNetGameType g_mpNetProtocol;

#endif /* HOMM3_NETGAME_H */
