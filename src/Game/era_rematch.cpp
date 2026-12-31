#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "town.h"
#include "army.h"
#include "kb.h"
#include "prefs.h"
#include "events.h"
#include "kbwin.h"
#include "cmbtmgr.h"
#include "combatresultswindow.h"
#include "hdoptions.h"
#include "era.h"
#include "era_battle_hooks.h"
#include "era_hooks.h"
#include "bridge.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include "era_rematch.h"
#include "era_editor.h"
#include "era_window.h"
#include "era_before_battle.h"
#include "era_actor.h"

namespace Era {
static Rematch* s_fight;
// The rows of the choice of a terrain. The rows between the first and
// RandomGround have the numbers of the magical terrains.
enum { OrdinaryGround = 0, RandomGround = 10, KeepResult, GroundChoices };

bool rematchOffered()
{
    return s_fight && s_fight->m_offered;
}

bool rematchAsked()
{
    return s_fight && s_fight->m_asked;
}

int battleAttempt()
{
    return s_fight ? s_fight->m_attempt : 1;
}

static bool chooseArena()
{
    return moduleSetting("development_arena")>0 && localDevelopment() && gpCombatManager &&
        !gpCombatManager->combatTown && !gpCombatManager->OnBoats && !gpCombatManager->OnAntiMagicGarrison &&
        (gpCombatManager->IsLocalHuman[COMBAT_ATTACKER] || gpCombatManager->IsLocalHuman[COMBAT_DEFENDER]) &&
        !(gpCombatManager->IsHuman[COMBAT_ATTACKER] && gpCombatManager->IsHuman[COMBAT_DEFENDER]);
}

int rematchTerrain()
{
    return s_fight && s_fight->m_attempt>1 ? s_fight->m_ground : OrdinaryGround;
}

void answerResults(int answer)
{
    if (!rematchOffered() || answer!=TCombatResultsWindow::REPLAY_BATTLE_ID)
        return;
    if (chooseArena()) {
        // Choose before asking the encounter to roll back. Cancellation
        // settles this attempt without drawing terrain or touching bonuses.
        static const char* const fields[]={
            "Original battlefield","Magic Plains","Cursed Ground","Holy Ground","Evil Fog",
            "Clover Field","Lucid Pools","Fiery Fields","Rocklands","Magic Clouds",
            "Random magical terrain","Keep this result"
        };
        const int chosen=askRadio("Rematch terrain",fields,GroundChoices,OrdinaryGround);
        if (unsigned(chosen)>RandomGround || !rematchOffered() || !chooseArena())
            return;
        s_fight->m_ground=chosen==RandomGround ? Random(MAGIC_TERRAIN_MAGIC_PLAINS,MAGIC_TERRAIN_MAGIC_CLOUDS) : chosen;
        if (s_fight->m_ground)
            markDevelopmentEdit();
    }
    s_fight->m_asked=true;
}

Rematch::Rematch(hero* left, armyGroup* leftArmy, int rightPlayer, town* city, hero* right, armyGroup* rightArmy)
    : m_speed(gConfig.QuickCombat), m_outer(s_fight), m_attempt(1), m_ground(OrdinaryGround),
      m_ready(false), m_offered(false), m_asked(false), m_wanted(false),
      m_cheater(gpGame->bIsCheater), m_campaignCheater(gpGame->sCampaign.is_cheater())
{
    s_fight = this;
    m_leaders[COMBAT_ATTACKER] = left;
    m_leaders[COMBAT_DEFENDER] = right;
    m_armies[COMBAT_ATTACKER] = leftArmy;
    m_armies[COMBAT_DEFENDER] = rightArmy;
    m_armies[CityArmy] = city ? &city->defenders() : NULL;
    m_players[COMBAT_ATTACKER] = left ? left->playerOwner : NO_PLAYER;
    m_players[COMBAT_DEFENDER] = rightPlayer;
    int i, humans = 0;
    for (i = 0; i < 2; ++i) {
        m_leadersBefore[i] = NULL;
        humans += m_players[i] >= 0 && m_players[i] < kNumPlayers && gpGame->IsHuman(m_players[i]);
    }
    for (i = 0; i < Armies; ++i)
        m_armiesBefore[i] = NULL;
    // A battle inside another one cannot be fought again by itself.
    if (!plugins() || m_outer || !leftArmy || !rightArmy || !humans || (humans == 2 && gbRemoteOn))
        return;
    m_ready = m_offered = true;
    for (i = 0; i < 2; ++i) {
        if (m_leaders[i])
            m_leadersBefore[i] = new hero(*m_leaders[i]);
        if (m_players[i] >= 0 && m_players[i] < kNumPlayers)
            memcpy(m_resources[i], gpGame->player[m_players[i]].resources, sizeof(m_resources[i]));
    }
    for (i = 0; i < Armies; ++i)
        if (m_armies[i])
            m_armiesBefore[i] = new armyGroup(*m_armies[i]);
    keepState(false);
}

bool offerRematch()
{
    if (!s_fight || !s_fight->m_ready || s_fight->m_asked)
        return false;
    s_fight->m_wanted = true;
    return true;
}

bool Rematch::again()
{
    if (s_fight != this || !m_asked)
        return false;
    m_asked = m_wanted = false;
    if (m_attempt < INT_MAX)
        ++m_attempt;
    int i;
    for (i = 0; i < 2; ++i) {
        if (m_leaders[i])
            *m_leaders[i] = *m_leadersBefore[i];
        if (m_players[i] >= 0 && m_players[i] < kNumPlayers)
            memcpy(gpGame->player[m_players[i]].resources, m_resources[i], sizeof(m_resources[i]));
    }
    for (i = 0; i < Armies; ++i)
        if (m_armies[i])
            *m_armies[i] = *m_armiesBefore[i];
    // HD+ takes the mark of a cheat code back too.
    if (gHDOptions.hdPlus) {
        gpGame->bIsCheater = m_cheater;
        gpGame->sCampaign.bIsCheater = m_campaignCheater;
    }
    // The Ancient's training and the kills that earned it belong to
    // the same attempt. Both come from the original battle snapshot.
    keepState(true);
    gConfig.QuickCombat = false;
    return true;
}

Rematch::~Rematch()
{
    s_fight = m_outer;
    if (!m_ready)
        return;
    int i;
    for (i = 0; i < 2; ++i)
        delete m_leadersBefore[i];
    for (i = 0; i < Armies; ++i)
        delete m_armiesBefore[i];
    gConfig.QuickCombat = m_speed;
}

BattleOutcome::BattleOutcome(int side, const hero* left, const hero* right, bool,
                             bool simulated, bool, bool)
    : m_scene(MemoryActor::forMap()), m_winner(side == COMBAT_ATTACKER ? left : side == COMBAT_DEFENDER ? right : NULL),
      m_loser(side == COMBAT_ATTACKER ? right : side == COMBAT_DEFENDER ? left : NULL), m_side(side),
      m_simulated(simulated), m_own(false)
{
}

int BattleOutcome::casualties()
{
    const int side = m_winner ? raisedSide(*m_winner, m_side) : 1 - m_side;
    m_own = side == m_side;
    return side;
}

int BattleOutcome::experience(int amount)
{
    if (!m_winner || unsigned(m_winner->playerOwner) >= kNumPlayers || amount < 0)
        return amount;
    return min(INT_MAX - max(0, int(m_winner->experience)),
               victoryExperience(*m_winner, m_loser, m_side == COMBAT_ATTACKER, m_simulated, amount));
}

void BattleOutcome::screen()
{
    Rematch* fight = m_simulated ? NULL : s_fight;
    if (fight && fight->m_ready && !fight->m_asked)
        fight->m_offered = gHDOptions.hdPlus ? gpCombatManager->m_replayOffered
                                             : fight->m_wanted || chooseArena();
}
}
