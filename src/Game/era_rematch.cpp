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
#include "era.h"
#include "era_difficulty.h"
#include "bridge.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include "era_rematch.h"
#include "era_editor.h"
#include "era_window.h"
#include "era_site_battle.h"
#include "era_commanders.h"
#include "era_before_battle.h"
#include "era_landmarks.h"
#include "era_actor.h"

namespace Era {
static Rematch* s_fight;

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

bool rematchRuns()
{
    return battleAttempt() > 1;
}

static bool chooseArena()
{
    return moduleSetting("development_arena")>0 && localDevelopment() && gpCombatManager &&
        !gpCombatManager->combatTown && !gpCombatManager->OnBoats && !gpCombatManager->OnAntiMagicGarrison &&
        !siteFog() && (gpCombatManager->IsLocalHuman[0] || gpCombatManager->IsLocalHuman[1]) &&
        !(gpCombatManager->IsHuman[0] && gpCombatManager->IsHuman[1]);
}

int rematchTerrain()
{
    return s_fight && s_fight->m_attempt>1 ? s_fight->m_ground : 0;
}

void answerResults(int answer)
{
    if (!rematchOffered() || answer!=FightAgain)
        return;
    if (chooseArena()) {
        // Choose before asking the encounter to roll back. Cancellation
        // settles this attempt without drawing terrain or touching bonuses.
        static const char* const fields[]={
            "Original battlefield","Magic Plains","Cursed Ground","Holy Ground","Evil Fog",
            "Clover Field","Lucid Pools","Fiery Fields","Rocklands","Magic Clouds",
            "Random magical terrain","Keep this result"
        };
        const int chosen=askRadio("Rematch terrain",fields,12,0);
        if (unsigned(chosen)>10 || !rematchOffered() || !chooseArena())
            return;
        s_fight->m_ground=chosen==10 ? Random(1,9) : chosen;
        if (s_fight->m_ground)
            markDevelopmentEdit();
    }
    s_fight->m_asked=true;
}

Rematch::Rematch(hero* left, armyGroup* leftArmy, int rightPlayer, town* city, hero* right, armyGroup* rightArmy)
    : m_speed(gConfig.QuickCombat), m_outer(s_fight), m_attempt(1), m_ground(0),
      m_ready(false), m_offered(false), m_asked(false)
{
    s_fight = this;
    m_leaders[0] = left;
    m_leaders[1] = right;
    m_armies[0] = leftArmy;
    m_armies[1] = rightArmy;
    m_armies[2] = city ? &city->defenders() : NULL;
    m_players[0] = left ? left->playerOwner : NO_PLAYER;
    m_players[1] = rightPlayer;
    int i, humans = 0;
    for (i = 0; i < 2; ++i) {
        m_leadersBefore[i] = NULL;
        humans += m_players[i] >= 0 && m_players[i] < kNumPlayers && gpGame->IsHuman(m_players[i]);
    }
    for (i = 0; i < 3; ++i)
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
    for (i = 0; i < 3; ++i)
        if (m_armies[i])
            m_armiesBefore[i] = new armyGroup(*m_armies[i]);
    keepState(false);
}

bool Rematch::again()
{
    if (s_fight != this || !m_asked)
        return false;
    m_asked = false;
    if (m_attempt < INT_MAX)
        ++m_attempt;
    int i;
    for (i = 0; i < 2; ++i) {
        if (m_leaders[i])
            *m_leaders[i] = *m_leadersBefore[i];
        if (m_players[i] >= 0 && m_players[i] < kNumPlayers)
            memcpy(gpGame->player[m_players[i]].resources, m_resources[i], sizeof(m_resources[i]));
    }
    for (i = 0; i < 3; ++i)
        if (m_armies[i])
            *m_armies[i] = *m_armiesBefore[i];
    // The Ancient's training and the kills that earned it belong to
    // the same attempt. Both come from the original battle snapshot.
    keepState(true);
    gConfig.QuickCombat = 0;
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
    for (i = 0; i < 3; ++i)
        delete m_armiesBefore[i];
    gConfig.QuickCombat = m_speed;
}

namespace {
enum DecisionStage { CountCasualties, AwardExperience, ShowResults, Aftermath, SettleCommander };
enum CommanderFate { PassCommander, SurviveBattle, ProtectCommander, LoseCommander };

bool validCommander(const BattleResult& e, const BattleResultResult& r)
{
    if (r.commander != PassCommander &&
        (e.stage != SettleCommander || (r.commander == SurviveBattle) != (e.survived != 0)))
        return false;
    for (int i = 0; i < 6; ++i)
        if (r.credit[i] && (r.commander != SurviveBattle || e.npc.equipment[i] < 0 ||
                           e.npc.battles[i] >= 32767))
            return false;
    return true;
}

void applyCommander(BattleResult& e, const BattleResultResult& r)
{
    e.npc.spoils = r.commander == SurviveBattle;
    if (r.commander == LoseCommander) {
        // Fallen veterans keep the earned bonuses of the gear they wore.
        e.npc.status = 2;
    } else {
        for (int j = 0; j < 6; ++j)
            if (r.credit[j])
                ++e.npc.battles[j];
    }
    saveCommander(e.id,e.npc);
}

enum CasualtySource { SameSource, OwnDead, EnemyDead };
enum ReplayChoice { SameReplay, OfferReplay, HideReplay };
}

BattleOutcome::BattleOutcome(int side, const hero* left, const hero* right, bool town,
                             bool simulated, bool retreated, bool surrendered)
    : m_scene(MemoryActor::forMap()), m_winner(side == 0 ? left : side == 1 ? right : NULL),
      m_loser(side == 0 ? right : side == 1 ? left : NULL), m_side(side), m_experience(0),
      m_town(town), m_simulated(simulated), m_retreated(retreated),
      m_surrendered(surrendered), m_own(false)
{
    m_commanders[0].id = m_commanders[1].id = -1;
}

void BattleOutcome::settleCommanders()
{
    for (int side = 0; side < 2; ++side) {
        if (m_commanders[side].id >= 0 && m_scene.current() && !rematchAsked())
            decide(SettleCommander,NULL,side);
        m_commanders[side].id = -1;
    }
}

void BattleOutcome::decide(int stage, const BattlePreparation* before, int subject)
{
    Rematch* fight = m_simulated || before ? NULL : s_fight;
    const bool ready = fight && fight->m_ready && !fight->m_asked;
    const bool owned = m_winner && unsigned(m_winner->playerOwner) < kNumPlayers;
    bool offered = false;
    const MemoryActor map = MemoryActor::forMap();
    Listener who;
    for (bool more = firstListener(onBattleResult, who); more; more = nextListener(who)) {
        if (!map.current())
            return;
        BattleResult e = {0};
        e.stage = stage;
        e.subject = subject;
        e.id = -1;
        hero* h = NULL;
        if (stage == SettleCommander) {
            const Participant& p = m_commanders[subject];
            if (unsigned(p.id) >= kNumHeroes || unsigned(p.owner) >= kNumPlayers)
                return;
            h = gpGame->GetHero(THeroID(p.id));
            if (!h || h->id != p.id || h->playerOwner != p.owner ||
                !commanderState(h,e.npc) || e.npc.status != 1 || e.npc.faction != p.faction)
                return;
            e.id = p.id;
            e.survived = p.survived;
            e.human = gpGame->IsHuman(p.owner);
            sprintf(e.hero, "%.31s", h->name);
        } else if (before) {
            const BattlePreparation::Blessing& d = before->m_blessing[subject];
            if (d.id >= 0) {
                hero* candidate = gpGame->GetHero(THeroID(d.id));
                // HeroLoses can have removed the loser from the player's
                // roster. Never apply the old penalty to a new employer.
                if (candidate && candidate->id == d.id &&
                    (candidate->playerOwner == d.owner || candidate->playerOwner < 0)) {
                    h = candidate;
                    e.id = d.id;
                    e.human = h->playerOwner >= 0 && gpGame->IsHuman(h->playerOwner);
                    e.power = h->GetAdventurePrimarySkill(ePriSkillPower);
                    for (int slot = 0; slot < BattlePreparation::SupplySlots; ++slot)
                        e.spent[slot] = d.spent[slot];
                    sprintf(e.hero, "%.31s", h->name);
                }
            }
        }
        challenge(e.options);
        e.side = m_side;
        e.winner = m_winner ? int(m_winner->id) : -1;
        e.loser = m_loser ? int(m_loser->id) : -1;
        e.town = m_town;
        e.computer = owned && !gpGame->IsHuman(m_winner->playerOwner);
        e.simulated = m_simulated;
        e.retreated = m_retreated;
        e.surrendered = m_surrendered;
        e.own = m_own;
        e.experience = m_experience;
        e.ceiling = owned ? INT_MAX - max(0, int(m_winner->experience)) : 0;
        e.attempt = before ? before->m_attempt : fight ? fight->m_attempt : 1;
        e.eligible = ready;
        e.offered = offered;
        BattleMemory cells(who, e.left, e.right);
        BattleResultResult r = {{{0}}};
        if (!emitOne(who, e, r))
            continue;
        if (!validCommander(e,r) ||
            (r.powerLost && (!h || stage != Aftermath || r.powerLost >= e.power)) ||
            (r.notice[0] && (!r.powerLost || !e.human)) ||
            (r.raiseFrom && stage != CountCasualties) ||
            (r.experience && !r.setExperience) ||
            (r.setExperience && (stage != AwardExperience || r.experience > e.ceiling)) ||
            (r.replay && (stage != ShowResults || (r.replay == OfferReplay && !ready)))) {
            rejectRequest(who, "invalid battle result or unavailable replay");
            continue;
        }
        if (!cells.prepare(r.left, r.right))
            continue;
        cells.commit();
        if (r.commander != PassCommander) {
            applyCommander(e,r);
            return;
        }
        if (r.raiseFrom)
            m_own = r.raiseFrom == OwnDead;
        if (r.setExperience)
            m_experience = r.experience;
        if (r.replay)
            offered = r.replay == OfferReplay;
        if (r.powerLost) {
            if (!recordPowerLoss(*h,r.powerLost)) {
                rejectRequest(who, "no personal record for the Power penalty");
                continue;
            }
            if (r.notice[0])
                NormalDialog(r.notice, NORMAL_DIALOG_DEFAULT, -1, -1, RES_PRIMARY_SKILL_POWER, 0,
                             -1, 0, -1, 0, -1, 0);
        }
    }
    if (stage == ShowResults && ready)
        fight->m_offered = offered || chooseArena();
}

void BattleOutcome::aftermath(const BattlePreparation& before)
{
    // Some rules draw once per side, even when an army has no leader.
    decide(Aftermath, &before, 0);
    decide(Aftermath, &before, 1);
}

int BattleOutcome::casualties()
{
    decide(CountCasualties);
    return m_own ? m_side : 1 - m_side;
}

int BattleOutcome::experience(int amount)
{
    if (!m_winner || unsigned(m_winner->playerOwner) >= kNumPlayers || amount < 0)
        return amount;
    m_experience = amount;
    decide(AwardExperience);
    return m_experience;
}

void BattleOutcome::screen()
{
    decide(ShowResults);
}
}
