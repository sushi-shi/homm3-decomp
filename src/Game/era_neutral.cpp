#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_creature_bank.h"
#include "era_bank_rewards.h"
#include "era_commanders.h"
#include "era_difficulty.h"
#include "era_creatures.h"
#include "era_neutral.h"
#include "era_factions.h"
#include "era_changes.h"
#include "era_cells.h"
#include "era_ranks.h"
#include "era_sites.h"
#include "creature_bank.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

// Only ownerless armies are available to guard rules. Reacquire the
// record after dispatch, before accepting any troop or treasure request.
struct GuardTarget {
    int kind;
    int faction;
    armyGroup* army;
    type_creature_bank* bank;

    GuardTarget(NewmapCell& c) : kind(GuardKindNone), faction(-1), army(NULL), bank(NULL)
    {
        switch (c.type) {
        case MINE:
            if (unsigned(c.extraInfo) < gpGame->minePool.size()) {
                mine& shaft = gpGame->minePool[c.extraInfo];
                if (shaft.is_abandoned && shaft.playerOwner == NO_PLAYER) {
                    kind = GuardKindMine;
                    army = &shaft.m_guards;
                }
            }
            break;
        case TOWN:
            if (unsigned(c.extraInfo) < gpGame->townPool.size()) {
                town& city = gpGame->townPool[c.extraInfo];
                if (city.playerOwner >= 0 || unsigned(city.townType) >= kNumTownTypes)
                    break;
                if (city.garrisonHero >= 0 && (unsigned(city.garrisonHero) >= kNumHeroes ||
                    gpGame->GetHero(city.garrisonHero)->playerOwner >= 0))
                    break;
                kind = GuardKindTown;
                faction = city.townType;
                army = &city.defenders();
            }
            break;
        case EVENT:
        case BLACK_BOX: {
            const int index = c.event_info.get_index();
            if (unsigned(index) < gpGame->worldMap.BlackBoxList.size()) {
                BlackBoxData& box = gpGame->worldMap.BlackBoxList[index];
                if (box.HasCustomGuardians) {
                    kind = GuardKindEvent;
                    army = &box.Guardians;
                }
            }
            break;
        }
        case CREATURE_BANK:
        case DERELICT_SHIP:
        case DRAGON_CITY:
        case SEPULCHER:
        case SHIPWRECK:
            if (c.creature_bank_info.index < gpGame->creature_banks.size()) {
                kind = GuardKindBank;
                bank = &c.get_creature_bank();
                army = &bank->guards;
            }
            break;
        case PYRAMID:
            if (c.objectIndex == 15)
                kind = GuardKindChamber;
            break;
        default:
            break;
        }
    }
};

void snapshotGuards(GuardView& view, NewmapCell& c, const type_point& p)
{
    GuardTarget target(c);
    if (target.kind == GuardKindNone)
        return;
    if (target.kind == GuardKindChamber) {
        view.kind = target.kind;
        view.empty = !c.pyramid_is_guarded();
        view.timer = read(LandmarkState, tile(p)*8+2);
        return;
    }
    if (target.bank) {
        view.empty = c.creature_bank_info.empty != 0;
        view.timer = read(BankTimer, tile(p));
        view.dragons = unitAvailable(eCreatureDracolich);
    }
    if (!view.empty && !snapshotArmy(view.army, *target.army))
        return;
    view.kind = target.kind;
    if (target.kind == GuardKindMine)
        view.ghosts = unitAvailable(eCreatureGhost);
    if (target.kind == GuardKindTown)
        for (int tier = 0; tier < kNumCreatureTypesPerTown; ++tier) {
            const int unit = gDwellingType[target.faction][tier];
            const int upgrade = gDwellingType[target.faction][tier + kNumCreatureTypesPerTown];
            view.base[tier] = unitAvailable(unit) ? unit : -1;
            view.upgraded[tier] = unitAvailable(upgrade) ? upgrade : -1;
            if (view.base[tier] >= 0)
                view.growth[tier] = max(0, int(akCreatureTypeTraits[unit].growthRate));
        }
    if (target.bank && !view.empty) {
        const type_creature_bank& bank = *target.bank;
        const bool officers = commandersEnabled();
        for (int townId = 0; townId < kNumTownTypes; ++townId) {
            const int id = eCreatureCommanderDefender + townId;
            view.officers[townId] = officers && unitAvailable(id) ? id : -1;
        }
        for (int i = 0; i < NUM_RESOURCES; ++i)
            view.rewards[i] = max(0, int(bank.resources[i]));
        view.rewardUnit = bank.reward_creature;
        view.troops = max(0, int(bank.reward_creatures));
    }
}

static bool hasGuards(const GuardChange& r)
{
    for (int i = 0; i < 7; ++i)
        if (r.guards[i].unit || r.guards[i].count)
            return true;
    return false;
}

static bool hasRewards(const GuardChange& r)
{
    if (r.rewardUnit || r.troops)
        return true;
    for (int i = 0; i < NUM_RESOURCES; ++i)
        if (r.rewards[i])
            return true;
    return false;
}

static bool hasTreasure(const GuardChange& r)
{
    return r.loot || r.quality || r.artifacts || r.reverse;
}

bool guardEdits(const GuardChange& r)
{
    return r.action != GuardActionNone || r.timer || hasGuards(r) || hasRewards(r) || hasTreasure(r);
}

static bool validGuards(const GuardChange& r, bool allowEmpty)
{
    bool occupied = false;
    for (int i = 0; i < 7; ++i) {
        const Gift& g = r.guards[i];
        if (!g.count) {
            if (g.unit > 0)
                return false;
        } else {
            if (!unitAvailable(g.unit))
                return false;
            occupied = true;
        }
    }
    return occupied || allowEmpty;
}

// The regular bank constructor owns map-specific definitions and rolls.
// Explicit orders instead supply every guard and the classes of new prizes.
static bool refill(type_creature_bank& bank, const NewmapCell& c, const GuardChange& r)
{
    if (!r.loot) {
        if (hasGuards(r) || hasTreasure(r))
            return false;
        const int kind = c.type == SHIPWRECK ? const_shipwreck_bank :
            c.type == DERELICT_SHIP ? const_derelict_bank :
            c.type == DRAGON_CITY ? const_dragon_bank : bankOf(c.type, c.objectIndex);
        if (kind < 0 || (kind >= 11 && bankTraits(kind).m_name.empty()))
            return false;
        bank.artifacts.clear();
        initialize_creature_bank(bank, kind, c.creature_bank_info.index);
        return true;
    }
    if (!validGuards(r, false) || (r.artifacts ? !r.quality : (r.quality || r.reverse)))
        return false;
    bank.guards.Initialize();
    for (int i = 0; i < 7; ++i) {
        const Gift& g = r.guards[i];
        if (g.count)
            bank.guards.Add(TCreatureType(g.unit), g.count, i);
    }
    bank.resources[GOLD] = r.loot;
    bank.artifacts.resize(r.artifacts);
    for (int draw = 0; draw < r.artifacts; ++draw) {
        const int slot = r.reverse ? r.artifacts-draw-1 : draw;
        bank.artifacts[slot] = gpGame->GetRandomArtifactId(1 << r.quality);
    }
    return true;
}

static bool replaceGuards(GuardTarget& target, const GuardChange& r)
{
    if (!target.army || r.timer || hasTreasure(r) || !validGuards(r, true))
        return false;
    if (target.bank) {
        if ((r.rewardUnit >= 0 || r.troops) && !unitAvailable(r.rewardUnit))
            return false;
    } else if (hasRewards(r)) {
        return false;
    }
    for (int i = 0; i < 7; ++i) {
        const Gift& g = r.guards[i];
        target.army->armies[i] = g.count ? TCreatureType(g.unit) : eCreatureNone;
        target.army->numTroops[i] = g.count;
        if (target.bank)
            target.bank->resources[i] = r.rewards[i];
    }
    if (target.bank) {
        target.bank->reward_creature = TCreatureType(r.rewardUnit);
        target.bank->reward_creatures = char(r.troops);
    }
    if (target.kind == GuardKindTown)
        syncRanks(*target.army);
    return true;
}

bool applyGuards(const GuardView& view, const GuardChange& r, NewmapCell& c, const type_point& p)
{
    GuardTarget target(c);
    if (target.kind == GuardKindNone || target.kind != view.kind)
        return false;
    if (target.kind == GuardKindChamber) {
        if (hasGuards(r) || hasRewards(r) || hasTreasure(r) ||
            view.empty != !c.pyramid_is_guarded() || view.timer != read(LandmarkState, tile(p)*8+2))
            return false;
        if (r.action == GuardActionRefill && view.empty) {
            c.item_id.visited_bits = 0;
            c.set_pyramid(true, c.get_pyramid_spell());
        } else if (r.action != GuardActionTimer) {
            return false;
        }
        store(LandmarkState, tile(p)*8+2, r.timer);
        return true;
    }
    if (!target.bank)
        return r.action == GuardActionReplace && replaceGuards(target, r);
    if (view.empty != (c.creature_bank_info.empty != 0) || view.timer != read(BankTimer, tile(p)))
        return false;
    if (view.empty) {
        if (hasRewards(r))
            return false;
        if (r.action == GuardActionTimer && !hasGuards(r) && !hasTreasure(r)) {
            store(BankTimer, tile(p), r.timer);
            return true;
        }
        if (r.action != GuardActionRefill || !refill(*target.bank, c, r))
            return false;
        store(BankTimer, tile(p), r.timer);
        bankGrowth(target.bank->guards);
        c.creature_bank_info.empty = 0;
        updateBankPicture(c);
    } else if (r.action != GuardActionReplace || !replaceGuards(target, r)) {
        return false;
    }
    c.creature_bank_info.visited_bits = 0;
    if (unsigned(c.object_type_index) < gpGame->worldMap.Objects.size())
        gpGame->worldMap.Objects[c.object_type_index].extraInfo = c.extraInfo;
    return true;
}

enum { stageSetup, stagePlaced, stageRound, stageJoined };

// What the running battle has told of each side, for the later stages and for
// stacks that join it.
static bool s_asked[combatManager::NUM_SIDES];
static GuardForce s_force[combatManager::NUM_SIDES];
static char s_officerInfo[48];

void clearDefense()
{
    memset(s_asked,0,sizeof(s_asked));
}

static void guardStack(army& actor,GuardForce& e,int stage)
{
    if (actor.numTroops<=0 || unsigned(actor.armyType)>=kNumCreatureAndSiegeWeaponTypes)
        return;
    TCreatureTypeTraits& t=actor.sMonInfo;
    e.stage=stage;
    e.unit=actor.armyType;
    e.tier=t.level;
    e.faction=t.townType;
    e.health=t.hitPoints;
    e.shooter=actor.Is(creatureShootingArmy);
    e.living=actor.Is(creatureAlive);
    e.summoned=actor.Is(creatureSummoned);
    GuardForceResult r={0};
    r.extra=-1;
    // At placement each bank stack already has its copy of CO-4.
    // Only the presence of a charge is needed. A retained cast count
    // can exceed one on a creature or a borrowed hero's Commander.
    const bool caster=(stage==stagePlaced || stage==stageJoined) && e.side==1 && t.m_numSpells>0;
    r.spell=caster ? commanderSpell(actor) : -1;
    if (caster)
        r.casts=1;
    r.health=e.health;
    if (!emit(e,r) || r.health<1)
        return;
    if (r.commander && e.unit>=183 && e.unit<=191 && r.low<=r.high) {
        // Only the last of the seven army slots supplies the CO-4
        // record (21 wog:767 and Difficulty Mod 21:810).
        if (stage!=stageSetup || actor.origPos!=armyGroup::ARMY_GROUP_SLOT_COUNT-1)
            return;
        t.attackSkill=r.attack;
        t.defenseSkill=r.defense;
        t.damageLowBound=r.low;
        t.damageHighBound=r.high;
        t.speed=actor.origSpeed=r.speed;
        t.hitPoints=actor.origHitPoints=r.health;
        if (*r.info) {
            strncpy(s_officerInfo,r.info,sizeof(s_officerInfo)-1);
            t.special_ability=s_officerInfo;
        }
        guardOfficer(actor,r.abilities,r.spell,r.power,r.resistance,r.casts);
    } else {
        if (caster && !r.casts)
            t.m_numSpells=0;
        if (r.rank)
            guardRank(actor,r.rank,r.exact!=0);
        t.attackSkill+=r.attack;
        t.defenseSkill+=r.defense;
        t.speed+=r.speed;
        actor.origSpeed+=r.speed;
        int health=r.health-e.health+t.hitPoints/15*r.fifteenths;
        t.hitPoints+=health;
        actor.origHitPoints+=health;
    }
    for (int i=0; i<2; ++i)
        if (r.percent[i]) {
            __int64 grown=__int64(t.hitPoints)*(100+r.percent[i])/100;
            int health=grown>INT_MAX ? INT_MAX : int(grown);
            actor.origHitPoints+=health-t.hitPoints;
            t.hitPoints=health;
        }
    if (r.mind) t.attributes|=creatureImmuneToMindSpells;
    if (r.fire) t.attributes|=creatureImmuneToFireSpells;
    if (r.bless)
        actor.SetSpellInfluence(eSpellBless,100,eMasteryExpert,NULL);
    if (r.precision)
        actor.SetSpellInfluence(eSpellPrecision,100,eMasteryExpert,NULL);
    if (r.extra>=0)
        actor.SetSpellInfluence(r.extra,100,TSkillMastery(r.mastery),NULL);
}

void joinDefense(army& actor)
{
    forgetRank(actor);
    if (actor.group==1 && s_asked[1] && s_force[1].neutral) {
        applyGuardOfficer(actor);
        guardStack(actor,s_force[1],stageJoined);
    }
}

void guardBattle(combatManager& battle,const type_point& p)
{
    if (!handles(onGuardForce) || unsigned(p.x)>=MAP_WIDTH || unsigned(p.y)>=MAP_HEIGHT ||
        unsigned(p.z)>=gpGame->GetNumMapLevels())
        return;
    const NewmapCell* c=gpGame->worldMap.cell(p.x,p.y,p.z);
    GuardForce e={gpGame->get_current_turn(),gpGame->sSetup.difficulty,
        battle.Heroes[0] ? battle.Heroes[0]->Level : 1,
        battle.combatTown ? TOWN : c->type,c->objectIndex};
    challenge(e.options);
    e.human=battle.IsHuman[0] || battle.IsHuman[1];
    e.attacker=battle.Heroes[0] && battle.IsHuman[0];
    for (int side=0; side<2; ++side) {
        e.side=side;
        // The temporary leader has no player and leaves the band neutral.
        const hero* lead=battle.Heroes[1];
        e.leader=side==1 && lead && randomLeader();
        e.owned=battle.iPlayer[side]>=0;
        e.neutral=side==1 && (!lead || e.leader) && guardEncounter(battle,*c);
        e.ai=e.owned && !battle.IsHuman[side];
        if (!e.neutral && !e.ai)
            continue;
        for (int i=0; i<battle.numArmies[side]; ++i)
            guardStack(battle.Armies[side][i],e,stageSetup);
        if (side==1 && e.neutral)
            for (int j=0; j<battle.numArmies[side]; ++j)
                if (battle.Armies[side][j].origPos!=armyGroup::ARMY_GROUP_SLOT_COUNT-1)
                    applyGuardOfficer(battle.Armies[side][j]);
        s_force[side]=e;
        s_asked[side]=true;
    }
}

static void guardSides(combatManager& battle,bool owned,int stage)
{
    for (int side=0; side<combatManager::NUM_SIDES; ++side)
        for (int i=0; s_asked[side] && !s_force[side].owned==!owned && i<battle.numArmies[side]; ++i)
            guardStack(battle.Armies[side][i],s_force[side],stage);
}

void guardsPlaced(combatManager& battle)
{
    guardSides(battle,false,stagePlaced);
}

void rivalsPlaced(combatManager& battle)
{
    guardSides(battle,true,stagePlaced);
}

void rivalsRound(combatManager& battle)
{
    guardSides(battle,true,stageRound);
}

} // namespace Era
