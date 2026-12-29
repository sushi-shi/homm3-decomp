/* The harness of era/tests/oracle for the original, with local players at one
 * computer. The default seats are players 0 and 1. */
#define ORACLE_HOTSEAT
#ifdef RESTART
static int hotseatRestart;
#endif
static int seatCount = 2;
#define DllMain oracleMain
#include "../oracle/original/oracle.c"
#undef DllMain

static void seats(void)
{
    char* game = THE_GAME;
    int i;
    if (seatCount < 2 || seatCount > 8) fail("invalid number of local players");
    I32(0x698A40) = 3;                                      /* iMPNetProtocol = MP_HOTSEAT */
    I32(0x6992C4) = seatCount;                                      /* giNumHumanPlayers */
    for (i = 0; i < seatCount; ++i) {
        game[0x20AD0 + 0x168 * i + 0xE1] = 1;               /* playerData::isLocal */
        game[0x20AD0 + 0x168 * i + 0xE2] = 1;               /* playerData::isHuman */
    }
}

#ifdef PLAYERMENU
static void checkLocalPlayers(void)
{
    char* game = THE_GAME;
    int i;
    if (I32(0x698A40) != 3 || I32(0x6992C4) != seatCount)
        fail("expected %d local players after setup", seatCount);
    for (i = 0; i < seatCount; ++i) {
        char* player = game + 0x20AD0 + i * 0x168;
        if (!player[0xE2] || !player[0xE1] || !player[0xCC])
            fail("player %d was not seated by the multiplayer dialogs", i);
    }
    if (!strcmp(game + 0x20AD0 + 0xCC, game + 0x20AD0 + 0x168 + 0xCC))
        fail("the first two players have the same name");
}
#else
/* 0x4C02F0 game::SetupFirstPlayer(): the new game knows its map, but no town yet. */
static int WINAPI onFirstPlayer(int (THISC* original)(void*), void* game)
{
#ifdef RESTART
    /* Restart has to retain the local players on its own. */
    if (hotseatRestart) hotseatRestart = 0;
    else
#endif
    seats();
    return original(game);
}

#endif

/* 0x4BEFF0 game::LoadGame(const char*, bool, bool). The menu before it counts one person. */
static int WINAPI onLoadGame(int (THISC* original)(void*, const char*, int, int), void* game, const char* name,
                             int a, int b)
{
#ifdef PLAYERMENU
    if (menuLoad) {
        if (lstrcmpiA(name, saved)) fail("expected %s in the picker, got %s", saved, name);
        return original(game, name, a, b);
    }
#endif
    seats();
    return original(game, name, a, b);
}

static void WINAPI addSeats(Event* event)
{
    (void)event;
#ifndef PLAYERMENU
    splice(0x4C02F0, onFirstPlayer, THISCALL_, 1);
#endif
    splice(0x4BEFF0, onLoadGame, THISCALL_, 4);
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    if (!oracleMain(instance, reason, reserved)) return FALSE;
    if (reason == DLL_PROCESS_ATTACH) RegisterHandler(addSeats, "OnAfterWoG");
    return TRUE;
}
