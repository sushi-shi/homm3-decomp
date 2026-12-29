// The harness of era/tests/oracle for the port, with local players at one
// computer. The default seats are players 0 and 1.
#define ORACLE_HOTSEAT
namespace Oracle {
static int g_seatCount = 2;
static bool g_hotseatRestart, g_playerMenu, g_menuLoad;
static unsigned g_pickAt;
static unsigned char g_pick[5];
static void checkLocalPlayers();
static void saveClassic(const char* name);
}
#include "../oracle/port/oracle.cpp"
#include "netgame.h"
#include "savegame.h"
#include "zlib.h"

namespace Oracle {

// End the script session and use the normal Complete writer. The
// subsequent load reads the file itself, with no imported WoG data.
static void saveClassic(const char* name)
{
    Era::endScenario();
    Era::clearState();
    save(name);
    int header[3];
    gzFile input = gzopen((std::string(HERE) + name).c_str(), "rb");
    if (!input || gzread(input, header, sizeof(header)) != sizeof(header) || header[2] != 42)
        fail("%s is not a Complete version 42 save", name);
    gzclose(input);
}

static void seats()
{
    if (g_seatCount < 2 || g_seatCount > kNumPlayers)
        fail("invalid number of local players");
    iMPNetProtocol = MP_HOTSEAT;
    giNumHumanPlayers = g_seatCount;
    for (int i = 0; i < g_seatCount; ++i) {
        gpGame->player[i].isLocal = true;
        gpGame->player[i].isHuman = true;
    }
}

// This path has no calls to seats() before the first turn.
static void checkLocalPlayers()
{
    if (iMPNetProtocol != MP_HOTSEAT || giNumHumanPlayers != g_seatCount)
        fail("expected %d local players after setup", g_seatCount);
    for (int i = 0; i < g_seatCount; ++i) {
        const playerData& p = gpGame->player[i];
        if (!p.isHuman || !p.isLocal || !p.cName[0])
            fail("player %d was not seated by the multiplayer dialogs", i);
    }
    if (!strcmp(gpGame->player[0].cName, gpGame->player[1].cName))
        fail("the first two players have the same name");
}

// game::SetupFirstPlayer(): the new game knows its map, but no town yet.
static unsigned g_firstPlayerAt;
static unsigned char g_firstPlayer[5];
struct Seated : game {
    void firstPlayer()
    {
        Original original(g_firstPlayerAt, g_firstPlayer);
        // A restart must restore the local players from the previous game.
        if (g_hotseatRestart)
            g_hotseatRestart = false;
        else if (!g_playerMenu || !g_load.empty())
            seats();
        SetupFirstPlayer();
    }
};

// PickLoadGame(). The menu before it counts one person.
static int onLoadSeated()
{
    if (g_menuLoad) {
        Original original(g_pickAt, g_pick);
        if (!((int (__fastcall *)())g_pickAt)())
            fail("the hot-seat save was not selected");
        if (stricmp(gpGame->cGameFilename, g_load.c_str()))
            fail("expected %s in the picker, got %s", g_load.c_str(), gpGame->cGameFilename);
        checkLocalPlayers();
        g_menuLoad = false;
        record("loaded\t%lu\t%s", GetTickCount() - g_started, g_load.c_str());
        return 1;
    }
    seats();
    return onLoadWindow();
}

static struct Seats {
    Seats()
    {
        g_firstPlayerAt = address("?SetupFirstPlayer@game@@QAEXXZ");
        memcpy(g_firstPlayer, (void*)g_firstPlayerAt, 5);
        replace(g_firstPlayerAt, method(&Seated::firstPlayer));
        replace(address("?PickLoadGame@@YIHXZ"), onLoadSeated);
    }
} g_seats;

}
