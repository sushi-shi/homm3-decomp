// Console entry point linked against the same objects as H3ERA.EXE. No
// graphics, audio, control-panel or campaign archives are needed here.
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "gzfile.h"
#include "netgame.h"
#include "era.h"
#include "textresource.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

static int checks, failures;

static void check(bool result, const char* message)
{
    ++checks;
    printf("Checking %s\n", message);
    if (!result) {
        ++failures;
        printf("FAIL %s\n", message);
    }
}

static void startingPlayers()
{
    for (int i = 0; i < kNumPlayers; ++i) {
        gpGame->player[i].Init();
        gpGame->player[i].color = i;
        gpGame->player[i].isLocal = gpGame->player[i].isHuman = (i == 0);
        gpGame->playerDead[i] = i != 0 && i != 5;
        for (int r = 0; r < NUM_RESOURCES; ++r)
            gpGame->player[i].resources[r] = 50;
    }
}

int __cdecl main()
{
    setbuf(stdout, NULL);
    // playerData::Init reads the localized default player name.
    std::string rows;
    for (int line = 0; line <= GENERAL_TEXT_DEFAULT_PLAYER_NAME; ++line)
        rows += "Player\r\n";
    TTextResource text("GENRLTXT.TXT", rows.size(), rows.c_str());
    GameText = &text;
    gpGame = new game;
    startingPlayers();
    Era::beginScenario(false);
    check(Era::maxHeroes() == 5 && Era::maxSkills() == 12, "configured limits");
    check(Era::allowTownless(), "townless rule");
    check(Era::learningStone(7) == 1600, "stone scaling");

    gpGame->player[5].resources[GOLD] = LONG_MAX;
    Era::newGame();
    check(gpGame->player[0].resources[GOLD] == 50 &&
          gpGame->player[5].resources[WOOD] == 50, "overflow cancels the entire award");
    gpGame->player[5].resources[GOLD] = 50;
    Era::newGame();
    check(gpGame->player[0].resources[GOLD] == 12050 &&
          gpGame->player[0].resources[GEMS] == 60, "human starting grant");
    check(gpGame->player[5].resources[ORE] == 70 &&
          gpGame->player[5].resources[GOLD] == 12050, "AI starting grant");
    check(gpGame->player[2].resources[WOOD] == 50, "empty seat");

    {
        TGzFile save("player-test.gz", "wb6");
        check(gpGame->player[0].save(&save) == 0, "save player");
    }
    Era::endScenario();
    check(Era::maxHeroes() == 8 && Era::maxSkills() == 8 && !Era::allowTownless(),
          "restore defaults");
    startingPlayers();
    Era::beginScenario(true);
    {
        TGzFile save("player-test.gz", "rb");
        check(gpGame->player[0].load(&save, 37) == 0, "load player");
    }
    check(gpGame->player[0].resources[GOLD] == 12050 &&
          gpGame->player[5].resources[GOLD] == 50, "load keeps awards and skips new game");

    hero* h = gpGame->GetHero(0);
    h->numSSs = 0;
    memset(h->SSOrder, 0, sizeof(h->SSOrder));
    memset(h->SSLevel, 0, sizeof(h->SSLevel));
    for (int i = 0; i < kNumSecSkills; ++i)
        h->GiveSS(i, 1);
    check(h->numSSs == 12 && h->GetNthSS(11) == 11 && h->GetNthSS(12) == -1,
          "actual secondary skill acquisition limit");

    iMPNetProtocol = MP_HOTSEAT;
    Era::beginScenario(false);
    Era::newGame();
    check(!Era::allowTownless() && Era::maxSkills() == 8 &&
          gpGame->player[0].resources[GOLD] == 12050, "disabled for multiplayer");
    Era::endScenario();
    delete gpGame;
    gpGame = NULL;
    GameText = NULL;
    printf("%d/%d game checks passed\n", checks - failures, checks);
    return failures ? 1 : 0;
}
