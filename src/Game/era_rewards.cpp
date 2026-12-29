#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "advmgr.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "townmgr.h"
#include "spelldefs.h"
#include "artifact.h"
#include "creaturetype.h"
#include "kb.h"
#include "winmgr.h"
#include "era.h"
#include "era_achievements.h"
#include "era_bounty_windows.h"
#include "era_changes.h"
#include "era_dialog.h"
#include "era_difficulty.h"
#include "era_factions.h"
#include "era_night.h"
#include "era_ranks.h"
#include "era_rewards.h"
#include "era_career.h"
#include "era_creatures.h"
#include "era_creature_bank.h"
#include "era_inventory.h"
#include "era_engineering.h"
#include "era_field.h"
#include "era_relics.h"
#include "era_sites.h"
#include "era_skills.h"
#include "era_window.h"
#include "era_battle_memory.h"
#include "bridge.h"
#include "module_memory.h"
#include "state.h"

#include <limits.h>
#include <memory>
#include <string.h>

namespace Era {

static int equipped(const hero& h)
{
    int mask = 0;
    for (int i = 0; i < 4; ++i)
        if (h.get_artifact(TArtifactSlot(eArtifactSlotWarMachine1 + i)).type != eArtifactNone)
            mask |= 1 << i;
    return mask;
}

BattleRewards::BattleRewards(const hero* left, const hero* right, const town* city)
    : m_town(city != NULL), m_fortified(city && city->IsCastle())
{
    for (int side = 0; side < 2; ++side) {
        const hero* h = side ? right : left;
        m_id[side] = h ? int(h->id) : -1;
        m_owner[side] = h ? int(h->playerOwner) : -1;
        m_origin[side] = h ? h->get_location() : type_point(-1, -1, -1);
        m_equipped[side] = h && handles(onBattleReward) ? equipped(*h) : 0;
    }
}

namespace {
enum Offer { NoOffer, Question, Captive, GoldOnly };
enum Ranks { NoTransfer, Survivors, BothArmies };

hero* participant(int id)
{
    if (unsigned(id) >= kNumHeroes)
        return NULL;
    hero* h = gpGame->GetHero(THeroID(id));
    return h && h->id == id ? h : NULL;
}

bool snapshot(BattleReward& e, int owner, int before, const type_point& home)
{
    e.wallet.player = -1;
    const hero* other = participant(e.loser);
    if (other)
        e.loserLevel = other->Level;
    if (e.winner < 0)
        return true;
    const hero* h = participant(e.winner);
    if (!h || h->playerOwner != owner || !snapshotWallet(e.wallet, owner) || !snapshotArmy(e.troops, *h))
        return false;
    const playerData& p = gpGame->player[owner];
    e.human = p.IsHuman();
    e.interactive = e.human && !gbGoSolo && !e.simulated;
    e.level = h->Level;
    strncpy(e.hero, h->name, sizeof(h->name));
    e.room = p.numHeroes < maxHeroes();
    if (other && other->playerOwner < 0) {
        e.bounty = max(0, read(PriceOnHead, e.loser));
        e.canHire = e.bounty && e.room && canRecruitCaptive(*other, home);
    }
    const THeroSpecificAbility& specialty = akHeroSpecificAbilities[h->id];
    e.ability = specialty.m_type;
    e.subject = specialty.m_subject;
    e.siege = h->SSLevel[eSecSkillSiegeBallistics];
    e.artillery = h->SSLevel[eSecSkillBattlefieldBallistics];
    e.aid = h->SSLevel[eSecSkillFirstAid];
    const int lost = before & ~equipped(*h);
    static const TCreatureType units[] = {
        eCreatureBallista, eCreatureAmmoCart, eCreatureFirstAidTent, eCreatureCatapult
    };
    for (int i = 0; i < 4; ++i) {
        e.machines[i].unit = units[i];
        e.machines[i].cost = akCreatureTypeTraits[units[i]].cost[GOLD];
        e.machines[i].lost = (lost & (1 << i)) != 0;
    }
    return true;
}

bool edits(const BattleRewardResult& r, bool allowGold = false)
{
    int i;
    for (i = 0; i < 8; ++i)
        if (r.payment.change[i] && !(allowGold && i == GOLD))
            return true;
    for (i = 0; i < 7; ++i)
        if (hasTroopChange(r.troops[i]))
            return true;
    for (i = 0; i < 16; ++i)
        if (r.memory[i].write)
            return true;
    return r.claim || r.hire || r.equip || r.time || r.offer;
}

TArtifact machine(int slot)
{
    return slot == 3 ? eArtifactCatapult : TArtifact(eArtifactBallista + slot);
}

// The offer and the accepted proposal must still refer to the same hero,
// slots and amount. A failed debit cannot consume the bounty or a machine.
bool legal(const BattleReward& e, const BattleRewardResult& r, const type_point& home, PendingArmy* troops = 0)
{
    const hero* h = participant(e.winner);
    const int owner = e.wallet.player;
    if (!h || h->playerOwner != owner || !canAdjust(e.wallet, r.payment))
        return false;
    if (!(troops ? troops->prepare(e.winner, owner, e.troops, r.troops)
                 : canAdjustArmy(e.winner, owner, e.troops, r.troops)))
        return false;
    if (r.offer && (!e.interactive || !r.prompt[0]))
        return false;
    if (r.claim) {
        const hero* other = participant(e.loser);
        if (!e.finishHeroes || !other || other->playerOwner >= 0 || !e.bounty ||
            read(PriceOnHead, e.loser) != e.bounty || r.equip || r.time ||
            r.payment.change[GOLD] < 0 || (r.hire && (r.offer || r.payment.change[GOLD])))
            return false;
        if ((r.hire || r.offer == Captive) &&
            (!e.canHire || gpGame->player[owner].numHeroes >= maxHeroes() || !canRecruitCaptive(*other, home)))
            return false;
    } else if (r.hire || r.offer == Captive || r.offer == GoldOnly) {
        return false;
    }
    if (!r.equip)
        return !r.time;
    const TArtifactSlot slot = TArtifactSlot(eArtifactSlotWarMachine1 + r.slot);
    return e.machines[r.slot].lost && h->can_equip_artifact(machine(r.slot), slot) &&
        r.payment.change[GOLD] >= INT_MIN + type_dialog_resource::RESOURCE_LOSS_OFFSET;
}

bool accepted(const BattleReward& e, BattleRewardResult& r)
{
    if (r.offer == NoOffer)
        return true;
    if (r.offer == Question) {
        if (r.equip)
            NormalDialog(r.prompt, NORMAL_DIALOG_YESNO, -1, -1, RES_MONSTER,
                         e.machines[r.slot].unit, GOLD,
                         r.payment.change[GOLD] - type_dialog_resource::RESOURCE_LOSS_OFFSET, -1, 0, -1, 0);
        else
            NormalDialog(r.prompt, NORMAL_DIALOG_YESNO);
        return gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT;
    }
    const int answer = askCaptive(e.loser, r.offer == Captive, r);
    r.offer = NoOffer;
    if (answer > 0) {
        r.hire = true;
        r.payment.change[GOLD] = 0;
    }
    return true;
}

void payBounty(const BattleReward& e, BattleRewardResult& r)
{
    r.hire = false;
    r.payment.change[GOLD] = min(e.bounty, INT_MAX - max(0, e.wallet.resources[GOLD]));
}

bool applyReward(const Listener& who, const MemoryActor& actor, const BattleReward& e,
                 BattleRewardResult& r, const type_point& home, BattleMemory& cells)
{
    if (!actor.current() || !legal(e, r, home)) {
        rejectRequest(who, "invalid battle reward or insufficient funds");
        return false;
    }
    if (!accepted(e, r))
        return true;
    if (!activeListener(who) || !actor.current() || !cells.current())
        return false;
    if (r.hire) {
        const hero* captive = participant(e.loser);
        if (!captive)
            return false;
        if (gpGame->player[e.wallet.player].numHeroes >= maxHeroes() || !canRecruitCaptive(*captive, home))
            payBounty(e, r);
    }
    PendingArmy troops;
    if (!legal(e, r, home, &troops)) {
        rejectRequest(who, "battle reward changed during the offer");
        return false;
    }
    PendingMemory pending;
    const int mithril = e.wallet.resources[7];
    const int delta = int(mithril + r.payment.change[7] != 0) - int(mithril != 0);
    if (!prepareMemory(who, actor, e.memory, r.memory, pending, delta + troops.rows()))
        return false;

    hero* h = participant(e.winner);
    const int owner = e.wallet.player;
    if (r.hire && !assignHero(*participant(e.loser), owner)) {
        payBounty(e, r);
        if (!canAdjust(e.wallet, r.payment))
            return false;
    }
    if (r.equip) {
        if (!h->equip_artifact(machine(r.slot), TArtifactSlot(eArtifactSlotWarMachine1 + r.slot))) {
            rejectRequest(who, "cannot equip the restored machine");
            return false;
        }
        h->currMobility = h->currMobility > r.time ? h->currMobility - r.time : 0;
    }
    applyChange(e.wallet, r.payment);
    troops.apply();
    if (r.claim) {
        store(PriceOnHead, e.loser, 0);
        for (int i = 0; i < 8; ++i)
            if (read(BanditHero, i) == e.loser + 1)
                store(BanditHero, i, 0);
    }
    cells.commit();
    commitMemory(pending);
    if (r.hire)
        placeCaptive(*participant(e.loser), owner, home);
    if (r.equip && e.interactive) {
        refreshDialog();
        refreshMapResources();
    }
    return true;
}

// Early checkpoints may reward either participant before the winner's
// final settlement. A continuation always stays with the same listener.
enum AwardKind { NoAward, OfferTroops, RecoverTroops, RestoreEquipment, RefillMana, GiveGoods,
                 JoinArmy, GainExperience, KeepArtifact, LearnSpell, RaisePrimary, StowArtifact, AddMovement };
enum AwardPresentation { SilentAward, MapAward, CoinAward, FindAward, NoticeAward };
enum AwardContinuation { StopAward, NextAttacker, NextDefender, CreatureList, SpellList, ArtifactDraw };
enum AwardRequest { DirectAward, CreatureRequest, SpellRequest, ArtifactRequest };

void describe(BattleReward& b, hero* h, int side, const int* units, const int* counts)
{
    BattleRecipient& e = b.recipient;
    e.side = side;
    e.id = e.owner = b.wallet.player = -1;
    if (!h || unsigned(h->id) >= kNumHeroes || unsigned(h->hero_class) >= kNumHeroClasses)
        return;
    e.id = h->id;
    if (snapshotWallet(b.wallet, h->playerOwner)) {
        e.owner = h->playerOwner;
        e.atTurn = e.owner == giCurPlayer;
        e.selected = e.atTurn && gpGame->player[e.owner].currHero == e.id;
        e.seated = gpGame->IsLocalHuman(e.owner) && e.owner == gpGame->GetLocalPlayerGamePos();
        e.retained = keptOwner(h, side);
    }
    e.guarding = guardingBank();
    e.experience = max(0, int(h->experience));
    e.claimed = max(0, careerValue(e.id, RelicClaims));
    e.rings = max(0, careerValue(e.id, RingWins));
    adventurer(h, e.leader);
    engineering(h, e.plan);
    strncpy(e.name, h->name, sizeof(e.name) - 1);
    e.day = gpGame->get_current_turn();
    e.mithril = mithrilEnhancements();
    e.mana = h->mana;
    e.maximum = spellLimit(h);
    e.movement = max(0, int(h->currMobility));
    e.wisdom = h->SSLevel[eSecSkillWisdom];
    if (read(TentHealed, 2 + side) == h->id + 1)
        e.healed = max(0, read(TentHealed, side));
    int i;
    for (i = 0; i < 3; ++i)
        e.vacant[i] = h->can_equip_artifact(machine(i), TArtifactSlot(eArtifactSlotWarMachine1 + i)) &&
                      duplicateSlot(h, machine(i)) < 0;
    for (i = 0; i < 7; ++i) {
        readCompany(e.troops[i], h, i);
        const int unit = e.troops[i].unit;
        if (unit < 0)
            continue;
        const TCreatureTypeTraits& t = akCreatureTypeTraits[unit];
        e.crowd[i] = max(0, int(t.wanderingHigh));
        strncpy(e.names[i], t.m_plural_name, sizeof(e.names[i]) - 1);
        for (int j = 0; j < GOLD; ++j)
            e.materials[i].units[j] = max(0, int(t.cost[j]));
        if (units && counts && units[i] == unit && counts[i] > e.troops[i].count) {
            e.lost[i] = counts[i] - e.troops[i].count;
            e.vitality[i] = max(1, int(t.hitPoints));
        }
    }
    if (b.request == CreatureRequest) {
        for (i = 0; i < kNumCreatureAndSiegeWeaponTypes; ++i) {
            e.strays[i] = mayStray(i);
            e.tier[i] = akCreatureTypeTraits[i].level;
            e.growth[i] = max(0, int(akCreatureTypeTraits[i].growthRate));
        }
    } else if (b.request == SpellRequest) {
        for (i = 0; i < kNumSpells; ++i)
            if (!gpGame->m_spellDisabledInfo[i] && !h->is_in_spellbook(SpellID(i)) &&
                akSpellTraits[i].m_level > 0 && akSpellTraits[i].m_level <= 5)
                e.spells[i] = akSpellTraits[i].m_level;
    }
}

// Each counter records participation at most once in the accepted battle.
// The choice of equipment, thresholds and eligible sides belongs to the rule.
enum { GearTrack0, GearTrack1, GearTrack2, RingTrack, BankTrack, BattleTrack, DuelTrack, NumTracks };
int progressBits(const FieldProgress& p)
{
    return (p.sets[0] << GearTrack0) | (p.sets[1] << GearTrack1) | (p.sets[2] << GearTrack2) |
           (p.ring << RingTrack) | (p.chamber << BankTrack) | (p.battle << BattleTrack) | (p.duel << DuelTrack);
}

const int progressFields[NumTracks] = {SetVictories, SetVictories+1, SetVictories+2,
                                       RingWins, ChambersTaken, BattlesWon, HeroesDefeated};

bool roomForProgress(const BattleRecipient& h, int bits, int token)
{
    int rows = token && !h.claimed;
    for (int i = 0; i < NumTracks; ++i)
        if ((bits & (1 << i)) && !careerValue(h.id, progressFields[i]))
            ++rows;
    return fitsState(rows);
}

void advanceProgress(int id, int bits)
{
    for (int i = 0; i < NumTracks; ++i)
        if (bits & (1 << i))
            countCareer(id, progressFields[i], 1);
}

bool allowed(hero* h, const BattleReward& b, const FieldAward& r)
{
    if (r.token && (r.kind != StowArtifact || (b.recipient.claimed & (1 << (r.token - 1)))))
        return false;
    if (!r.kind)
        return true;
    const BattleRecipient& e = b.recipient;
    if (!h || h->id != e.id || (e.owner < 0 && r.kind != RestoreEquipment))
        return false;
    int i;
    switch (r.kind) {
    case RestoreEquipment:
        if (!r.restore || r.time > e.movement || r.service > 1000 - e.plan.maintained)
            return false;
        for (i = 0; i < 3; ++i)
            if ((r.restore & (1 << i)) && (!e.vacant[i] || e.leader.worn[machine(i)]))
                return false;
        return true;
    case OfferTroops:
        return r.recruit >= 0 && r.count && e.troops[r.recruit].unit >= 0 &&
               e.troops[r.recruit].count <= INT_MAX - r.count;
    case RecoverTroops: {
        int totals[7] = {0};
        for (i = 0; i < 3; ++i) {
            int slot = r.slot[i];
            if (!r.healed[i])
                continue;
            if (slot < 0 || r.healed[i] > e.lost[slot] - totals[slot])
                return false;
            totals[slot] += r.healed[i];
        }
        return true;
    }
    case GiveGoods:
        return unsigned(r.item) <= NUM_RESOURCES && (!r.credit || r.item == GOLD);
    case JoinArmy:
        return unitAvailable(r.item);
    case KeepArtifact:
        return b.request == ArtifactRequest && (!r.quality || r.quality == 8 || r.quality == 16);
    case StowArtifact:
        return r.item >= eArtifactCentaursAxe && r.item < kNumArtifactTypes &&
               (r.item < kNumArtifacts || r.item >= eArtifactAxeOfSmashing) &&
               akArtifactTraits[r.item].m_name && akArtifactTraits[r.item].m_name[0] && !r.quality;
    case AddMovement:
        return r.amount > 0 && r.amount <= 1000000;
    case LearnSpell:
        return b.request == SpellRequest && unsigned(r.item) < kNumSpells && e.spells[r.item] &&
               e.leader.worn[eArtifactSpellbook];
    case RaisePrimary:
        return unsigned(r.item) < kNumPrimarySkills;
    default:
        return true;
    }
}

// Preserve the actor's identity across modal callbacks, including a
// defeated hero with no wallet and heroes temporarily outside the roster.
struct AwardActor {
    hero* h;
    int id, owner;
    MemoryActor frame;
    const Listener& listener;

    AwardActor(hero* actor, const Listener& who)
        : h(actor), id(actor ? int(actor->id) : -1), owner(actor ? int(actor->playerOwner) : -1),
          frame(MemoryActor::forMap()), listener(who) {}

    bool current() const
    {
        return frame.current() && activeListener(listener) && (!h || (h->id == id && h->playerOwner == owner));
    }

    void invite(const BattleReward& b, const FieldAward& r) const
    {
        const int slot = r.recruit;
        const Company& t = b.recipient.troops[slot];
        const bool show = b.interactive && b.recipient.atTurn;
        if (show) {
            NormalDialog(r.offer, NORMAL_DIALOG_YESNO, -1, -1, RES_MONSTER, t.unit, -1, 0, -1, 0, -1, 0);
            if (!current() || gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                return;
        }
        ResourceDelta payment = {0};
        if (r.denied) {
            if (!show || !r.compensation)
                return;
            NormalDialog(r.insult, NORMAL_DIALOG_DEFAULT, -1, -1, GOLD, r.compensation, -1, 0, -1, 0, -1, 0);
            payment.change[GOLD] = r.compensation;
        } else {
            for (int i = 0; i < NUM_RESOURCES; ++i)
                payment.change[i] = -r.cost[i];
        }
        if (!current() || !canAdjust(b.wallet, payment))
            return;
        armyGroup& troops = h->heroArmy;
        if (!r.denied && (troops.armies[slot] != t.unit || troops.numTroops[slot] != t.count ||
                          !addStack(troops, t.unit, r.count, slot)))
            return;
        applyChange(b.wallet, payment);
        if (show)
            refreshMapResources();
    }

    void recover(const BattleReward& b, const FieldAward& r) const
    {
        armyGroup& troops = h->heroArmy;
        int restored[7] = {0};
        for (int i = 0; i < 3 && current(); ++i) {
            if (!r.healed[i])
                continue;
            const int slot = r.slot[i];
            const Company& t = b.recipient.troops[slot];
            if (troops.armies[slot] != t.unit || troops.numTroops[slot] != t.count + restored[slot])
                return;
            troops.numTroops[slot] += r.healed[i];
            restored[slot] += r.healed[i];
            syncRanks(troops);
            if (b.interactive && b.recipient.atTurn) {
                NormalDialog(r.notes[i], NORMAL_DIALOG_DEFAULT, -1, -1, RES_MONSTER, t.unit, -1, 0, -1, 0, -1, 0);
                if (current())
                    refreshMapLocators();
            }
        }
    }

    void apply(const BattleReward& b, const FieldAward& r, int reserved) const
    {
        if (r.kind == OfferTroops) {
            invite(b, r);
            return;
        }
        if (r.kind == RecoverTroops) {
            recover(b, r);
            return;
        }
        if (r.kind == RestoreEquipment) {
            for (int i = 0; i < 3; ++i)
                if ((r.restore & (1 << i)) && !h->equip_artifact(machine(i), TArtifactSlot(eArtifactSlotWarMachine1 + i)))
                    return;
            h->currMobility = b.recipient.movement - r.time;
            if (r.service)
                setCareerValue(id, ServiceBonus, b.recipient.plan.maintained + r.service);
            return;
        }
        if (r.kind == RefillMana) {
            h->mana = short(min(SHRT_MAX, max(0, r.mana)));
            return;
        }
        int item = r.item, count = r.amount;
        if (r.kind == StowArtifact) {
            if (!canReceiveArtifact(h, item, true) ||
                !h->add_to_backpack(type_artifact(TArtifact(item))) || !current())
                return;
            if (r.token)
                setCareerValue(id, RelicClaims, b.recipient.claimed | (1 << (r.token - 1)));
        } else if (r.kind == KeepArtifact) {
            item = r.quality ? randomArtifact(r.quality) : reserved;
            if (unsigned(item) >= kNumArtifacts) {
                report("No artifact remains for this battle reward.");
                return;
            }
            if (!h->add_to_backpack(type_artifact(TArtifact(item)))) {
                if (b.interactive)
                    NormalDialog(h->get_backpack_error(TArtifact(item)).c_str(), NORMAL_DIALOG_DEFAULT);
                return;
            }
        }
        if (r.kind == RaisePrimary && !primaryRoom(h, item))
            return;
        if (r.show == FindAward && b.interactive && r.hint[0]) {
            const char* text = r.hint;
            showTexts(WindowKindGoblinFind, &text, 4, 1);
            if (!current())
                return;
        }
        if (r.kind == JoinArmy) {
            if (count > 0) {
                do_monster_join_dialog(h, TCreatureType(item), count);
                if (current())
                    refreshMapLocators();
            }
            return;
        }
        int icon = -1, number = count;
        ResourceDelta grant = {0};
        if (r.kind == GiveGoods) {
            icon = r.show == CoinAward ? RES_SMALL_GOLD : item < NUM_RESOURCES ? item : -1;
            grant.change[item] = min(count, INT_MAX - max(0, b.wallet.resources[item]));
            if (r.show != FindAward) {
                if (!canAdjust(b.wallet, grant))
                    return;
                applyChange(b.wallet, grant);
            }
        } else if (r.kind == GainExperience)
            icon = RES_EXPERIENCE;
        else if (r.kind == RaisePrimary) {
            icon = RES_PRIMARY_SKILL_ATTACK + item;
            number = 1;
        } else if (r.kind != AddMovement) {
            icon = r.kind == LearnSpell ? RES_SPELL : RES_ARTIFACT;
            number = item;
        }
        if (r.show == NoticeAward)
            icon = -1;
        const bool show = r.show == CoinAward ? b.recipient.seated : r.show && b.interactive;
        if (show) {
            NormalDialog(r.text, NORMAL_DIALOG_DEFAULT, -1, -1, icon, number, -1, 0, -1, 0, -1, 0);
            if (!current())
                return;
        }
        if (r.kind == GiveGoods) {
            if (r.show == FindAward) {
                if (!canAdjust(b.wallet, grant))
                    return;
                applyChange(b.wallet, grant);
            }
            static const int counters[] = {0, EstateGold, TreatmentGold, GoblinGold};
            if (r.credit)
                countCareer(id, counters[r.credit], grant.change[item]);
            if (show)
                refreshMapResources();
        } else if (r.kind == AddMovement) {
            h->currMobility = min(INT_MAX - count, int(h->currMobility)) + count;
            if (show)
                refreshDialog();
        } else if (r.kind == GainExperience)
            h->GiveExperience(min(count, INT_MAX - max(0, int(h->experience))), true, false);
        else if (r.kind == LearnSpell)
            h->AddSpell(item);
        else if (r.kind == RaisePrimary && primaryRoom(h, item))
            h->AdjustPrimarySkill(item, 1);
        if (r.show == FindAward && show && current())
            refreshMapLocators();
    }
};

struct FieldDelivery {
    BattleReward e;
    BattleRewardResult r;
};
}

bool fieldRewards(RewardStage stage, hero* const* sides, int winner, bool human,
                  const int units[2][7], const int counts[2][7], const BattleEncounter* encounter, bool simulated)
{
    if (!handles(onBattleReward))
        return true;
    std::auto_ptr<FieldDelivery> call(new FieldDelivery);
    const int ids[2] = {sides[0] ? int(sides[0]->id) : -1, sides[1] ? int(sides[1]->id) : -1};
    const int owners[2] = {sides[0] ? int(sides[0]->playerOwner) : -1, sides[1] ? int(sides[1]->playerOwner) : -1};
    int posted[2] = {0, 0};
    Listener who;
    for (bool more = firstListener(onBattleReward, who); more; more = nextListener(who)) {
        int side = 0, step = 0, request = DirectAward, reserved = -1;
        for (;;) {
            AwardActor actor(sides[side], who);
            if (!actor.current() || actor.id != ids[side] || actor.owner != owners[side])
                return false;
            BattleReward& e = call->e;
            BattleRewardResult& r = call->r;
            memset(&e, 0, sizeof(e));
            memset(&r, 0, sizeof(r));
            e.stage = stage;
            e.simulated = simulated;
            e.step = step;
            e.request = request;
            e.side = unsigned(winner) < 2 ? winner : -1;
            e.attacker = ids[0];
            e.defender = ids[1];
            e.winner = e.side < 0 ? -1 : ids[winner];
            e.loser = e.side < 0 ? -1 : ids[1 - winner];
            e.human = human;
            e.interactive = unsigned(giCurPlayer) < kNumPlayers && gpGame->IsLocalHuman(giCurPlayer);
            if (stage == FieldDefeat) {
                // HeroLoses can already have released this hero. Keep only
                // the original identity and defeat counter, never a wallet.
                e.recipient.id = e.attacker;
                e.recipient.owner = e.wallet.player = -1;
                e.encounter.unit = -1;
                e.encounter.human = human;
                if (unsigned(e.attacker) < kNumHeroes)
                    e.encounter.counter = read(KarmicBattles, e.attacker);
                challenge(e.options);
            } else {
                if (encounter) {
                    e.encounter = *encounter;
                    challenge(e.options);
                }
                describe(e, actor.h, side, units ? units[side] : NULL, counts ? counts[side] : NULL);
            }
            BattleMemory cells(who, e.left, e.right);
            if (!emitOne(who, e, r))
                break;
            const bool ask = r.next >= CreatureList;
            const int progress = progressBits(r.field.progress);
            if (((progress || r.field.token) && (stage != FieldSpoils || !provides(who,"careers") ||
                 !e.recipient.retained || ask || (posted[side] & progress) ||
                 !roomForProgress(e.recipient, progress, r.field.token))) ||
                (r.setCounter && (stage != FieldDefeat || unsigned(e.attacker) >= kNumHeroes)) ||
                (r.counter && !r.setCounter) || (stage == FieldDefeat && (r.next || r.field.kind)) ||
                edits(r) || r.followers || r.followerUnit || r.ranks || r.more || r.merits[0].gain || r.merits[1].gain ||
                (ask && (request != DirectAward || r.field.kind || e.recipient.owner < 0)) ||
                (r.next == ArtifactDraw && r.field.quality != 2 && r.field.quality != 4) ||
                (!ask && r.next && step == 5) || !allowed(actor.h, e, r.field)) {
                rejectRequest(who, "invalid field award or continuation");
                break;
            }
            if (!cells.prepare(r.left, r.right))
                break;
            if (r.next == ArtifactDraw && actor.h->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY) {
                if (e.interactive)
                    NormalDialog(actor.h->get_backpack_error(eArtifactNone).c_str(), NORMAL_DIALOG_DEFAULT);
                if (!actor.current())
                    return false;
                break;
            }
            cells.commit();
            if (r.setCounter)
                store(KarmicBattles, e.attacker, r.counter);
            if (progress) {
                advanceProgress(actor.id, progress);
                posted[side] |= progress;
            }
            if (r.field.kind)
                actor.apply(e, r.field, reserved);
            if (!actor.current())
                return false;
            if (!r.next)
                break;
            if (ask) {
                if (r.next == ArtifactDraw)
                    reserved = randomArtifact(r.field.quality);
                request = r.next - CreatureList + CreatureRequest;
            } else {
                ++step;
                side = r.next == NextDefender;
                request = DirectAward;
            }
        }
    }
    return true;
}

// The AI estimate and the accepted, fully played battle both arrive here,
// after army recovery. Training and repairs also run without HeroLoses.
bool BattleRewards::complete(int side, bool simulated, bool finishHeroes, bool retreated,
                             bool surrendered, FieldTraining* training)
{
    if (!handles(onBattleReward))
        return false;
    const bool decisive = unsigned(side) < 2;
    const int owner = decisive ? m_owner[side] : -1;
    const int before = decisive ? m_equipped[side] : 0;
    const type_point home = decisive ? m_origin[1 - side] : type_point(-1, -1, -1);
    std::auto_ptr<BattleReward> initial(new BattleReward), live(new BattleReward);
    BattleReward& result = *initial;
    memset(&result, 0, sizeof(result));
    result.recipient.id = result.recipient.owner = -1;
    result.side = decisive ? side : -1;
    result.simulated = simulated;
    result.finishHeroes = finishHeroes;
    result.retreated = retreated;
    result.surrendered = surrendered;
    result.town = m_town;
    result.fortified = m_fortified;
    result.attacker = m_id[0];
    result.defender = m_id[1];
    result.winner = decisive ? m_id[side] : -1;
    result.loser = decisive ? m_id[1 - side] : -1;
    const hero* defeated = participant(result.loser);
    result.defeated = defeated && defeated->playerOwner < 0;
    const hero* victor = participant(result.winner);
    if (!victor || unsigned(owner) >= kNumPlayers || victor->playerOwner != owner || gpGame->playerDead[owner])
        result.winner = -1;

    const MemoryActor frame = MemoryActor::forMap();
    const MemoryActor actor = MemoryActor::forHero(result.winner, owner);
    bool claimed = false;
    Listener who;
    for (bool more = firstListener(onBattleReward, who); more; more = nextListener(who)) {
        for (int step = 0; step < 4; ++step) {
            if (!frame.current() || !activeListener(who))
                return claimed;
            BattleReward& e = *live;
            e = result;
            e.step = step;
            e.training = training != NULL;
            if (!snapshot(e, owner, before, home)) {
                rejectRequest(who, "battle reward owner or army changed");
                break;
            }
            // The defeated flag describes the battle. A prior bounty can
            // already have returned the defeated hero to a roster.
            if (e.defeated && provides(who, "followers")) {
                const hero* fallen = participant(e.loser);
                if (fallen && fallen->playerOwner < 0)
                    e.followers = read(AssassinsHired, e.loser);
            }
            if (e.winner >= 0 && !readMemory(who, actor, e.memory))
                break;
            BattleMemory cells(who, e.left, e.right);
            BattleRewardResult r = {{{0}}};
            if (!emitOne(who, e, r))
                break;
            const bool award = r.merits[0].gain || r.merits[1].gain;
            const bool offer = r.followers == 2;
            const bool edit = edits(r, offer);
            const bool invalidOffer = offer ? !e.interactive || !unitAvailable(r.followerUnit) ||
                !*r.prompt || !*r.hints[0] || r.payment.change[GOLD] < 0 || !canAdjust(e.wallet, r.payment)
                : r.followerUnit != 0;
            if (invalidOffer || (r.followers && (edit || r.more || award || r.ranks || !e.finishHeroes ||
                e.retreated || e.surrendered || e.winner < 0 || e.winner == e.loser || !e.followers))) {
                rejectRequest(who, "invalid follower transfer or payment");
                break;
            }
            if (r.setCounter || r.counter || r.next || r.field.kind || r.field.token || progressBits(r.field.progress) ||
                (step == 3 && r.more) || int(award) + int(edit) + int(r.ranks != NoTransfer) > 1 ||
                (r.ranks && !training) || (award && (e.winner < 0 || !handles(onAchievement)))) {
                rejectRequest(who, "incompatible battle rewards or too many steps");
                break;
            }
            if (!cells.prepare(r.left, r.right))
                break;
            if (r.followers && (!actor.current() || !awardFollowers(who, cells, e, r)))
                break;
            if (!edit)
                cells.commit();
            if (r.ranks) {
                training->finish(r.ranks == BothArmies, e.side);
                training = NULL;
            } else if (award) {
                for (int i = 0; i < 2; ++i) {
                    const RewardMerit& merit = r.merits[i];
                    if (merit.gain && activeListener(who) && actor.current())
                        achieve(participant(e.winner), Merit(merit.kind), e.interactive, merit.gain);
                }
            } else if (edit) {
                if (!applyReward(who, actor, e, r, home, cells))
                    break;
                if (r.claim && frame.current() && !read(PriceOnHead, e.loser))
                    claimed = true;
            }
            if (!r.more)
                break;
        }
    }
    return claimed;
}

} // namespace Era
