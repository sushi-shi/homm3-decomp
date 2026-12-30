// Keys of a battle, "ERA_SystemOptionsExtension.era" (cmbsttngs::CombatSettings, 0x1000AE70
// to 0x1000B3E0).
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "advmgr.h"
#include "era_battle_bars.h"
#include "era_choices.h"
#include "cmbtmgr.h"
#include "exec.h"
#include "game.h"
#include "global.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "mainmenu.h"
#include "message.h"
#include "mousemgr.h"
#include "prefs.h"
#include "textresource.h"
#include "winmgr.h"
#include "era.h"
#include "era_battle_keys.h"
#include "battle_turns.h"
#include "era_language.h"
#include "era_settings.h"

namespace Era {

static bool onePerson(const combatManager& battle)
{
    return (battle.IsHuman[COMBAT_ATTACKER] != 0) != (battle.IsHuman[COMBAT_DEFENDER] != 0);
}

// A person on one side and the computer on the other.
static bool canFinish(const combatManager& battle)
{
    if (!onePerson(battle))
        return false;
    int people = 0;
    for (int side = 0; side < combatManager::NUM_SIDES; ++side) {
        const int player = battle.iPlayer[side];
        if (player < NO_PLAYER || player >= kNumPlayers)
            return false;
        people += player >= 0 && gpGame->IsHuman(player);
    }
    return people == 1;
}

// The rest is a quick battle, in which the hero of the person casts nothing.
static void finishBattle()
{
    BattleTurns& turn = BattleStorage::turns();
    if (!turn.finishing) {
        turn.savedQuick = gConfig.QuickCombat;
        turn.savedAutoSpells = gConfig.AutoSpells;
        turn.finishing = true;
    }
    gConfig.QuickCombat = true;
    gConfig.AutoSpells = false;
    closeBattleBars();
}

void keepBattleSettings()
{
    BattleTurns& turn = BattleStorage::turns();
    if (!turn.finishing)
        return;
    gConfig.QuickCombat = turn.savedQuick;
    gConfig.AutoSpells = turn.savedAutoSpells;
    turn.finishing = false;
}

bool finishAtOnce(const combatManager& battle)
{
    if (!plugins() || !settings().quickAutoResolve || battle.autoCombatOn || !canFinish(battle))
        return false;
    finishBattle();
    return true;
}

static bool agreed(const char* question)
{
    NormalDialog(question, NORMAL_DIALOG_YESNO);
    return gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT;
}

bool battleKey(const combatManager& battle, const message& msg)
{
    if (!plugins() || (msg.id != MESSAGE_KEY_DOWN && msg.id != MESSAGE_KEY_UP))
        return false;
    if (msg.codeX == KEYCODE_Q) {
        if (msg.id == MESSAGE_KEY_DOWN && canFinish(battle) && agreed(modText("era.opt.combat.autoQuick.question")))
            finishBattle();
        return true;
    }
    if (msg.codeX != KEYCODE_L || msg.id != MESSAGE_KEY_DOWN || gbRemoteOn || !onePerson(battle))
        return false;
    if ((msg.qualifier & MESSAGE_MODIFIER_CONTROL) || agreed((*GameText)[GENERAL_TEXT_LOAD_GAME_PROMPT])) {
        gGameCommand = TMainMenu::LOAD_GAME_ID;
        throw LeaveGame();
    }
    return true;
}

bool castsNothing()
{
    return plugins() && !gConfig.AutoSpells && !gbGoSolo;
}

bool fightOut(combatManager& battle)
{
    try {
        gpExec->CallManager(&battle);
    } catch (const LeaveGame&) {
        closeBattleBars();
        return false;
    }
    return true;
}

void playScenario()
{
    try {
        gpExec->MainLoop();
    } catch (const LeaveGame&) {
        // Era.dll (NormalizeFastQuitState) and what the end of a battle returns.
        keepBattleSettings();
        gbInCombat = false;
        gAdvDisposeLevel = ADV_RELEASE_GRAPHICS;
        gpAdvManager->monAttackObjIndex = CatalogIdNone;
        gpAdvManager->monAttackSpriteIndex = eCreatureNone;
        gpAdvManager->monAttackFlip = false;
        gpMouseManager->bNoChangePointer = false;
        gpMouseManager->ShowPointer(true);
    }
}

}
