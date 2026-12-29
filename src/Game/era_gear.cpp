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
#include "era_creatures.h"
#include "era_dialog.h"
#include "era_gear.h"
#include "era_changes.h"
#include "era_inventory.h"
#include "era_relics.h"
#include "era_site_battle.h"
#include "module_memory.h"
#include "era_landmarks.h"
#include "era_skills.h"
#include "armygrp.h"
#include "era_career.h"
#include "era_night.h"
#include "era_ranks.h"
#include "sskilltraits.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "path.h"
#include "advmgr.h"
#include "townmgr.h"
#include "bridge.h"
#include "state.h"

#include <vector>
#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

extern TArtifactTraits (&artifactTable)[kNumArtifactTypes];
extern TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes];
static GearRollResult s_assignment;
static char s_labels[10][501];
static bool s_temporary;

void resetGear()
{
    memset(&s_assignment,0,sizeof(s_assignment));
}

static void wear(int (&worn)[kNumArtifactTypes],const hero* who)
{
    for (int i = 0; i < kNumArtifactSlots; ++i) {
        int id = who->get_artifact(TArtifactSlot(i)).type;
        if (unsigned(id) < kNumArtifactTypes)
            ++worn[id];
    }
}

// WoG 143 turns a relic for commanders into a minor artifact when it places
// the first one. The save keeps that.
static void restoreMinor()
{
    int items = read(MinorArtifacts, 0);
    for (int i = 0; i < 10; ++i)
        if (items & (1 << i))
            artifactTable[eArtifactAxeOfSmashing + i].m_class = ArtifactClassMinor;
}

void makeMinor(int item)
{
    int i = item - eArtifactAxeOfSmashing;
    if (unsigned(i) >= 10)
        return;
    store(MinorArtifacts, 0, read(MinorArtifacts, 0) | (1 << i));
    restoreMinor();
}

void configureGear(bool loading)
{
    if (loading)
        restoreMinor();
    if (speciesTraining()) {
        for (int i = 0; i < kNumCreatureAndSiegeWeaponTypes; ++i) {
            unsigned mask = read(TrainedType,i);
            if (unitAvailable(i))
                creatureTable[i].attributes |= mask & (creatureFreeAttack | creatureTwoAttacks);
        }
    }
    resetGear();
    if (!handles(onGearRoll) || !artifactTable[eArtifactAxeOfSmashing].m_name ||
        !artifactTable[eArtifactAxeOfSmashing].m_name[0])
        return;
    GearRollResult& r = s_assignment;
    if (loading && read(GearSeed,0)) {
        for (int i = 0; i < 10; ++i) {
            unsigned value = read(GearSeed,i+1);
            r.slots[i] = value & 15;
            r.values[i] = value >> 4 & 7;
            r.mask[i] = value >> 8 & 15;
            r.lessons[i] = int(value >> 12)-1;
        }
    } else {
        GearRoll e = {{0}};
        int i;
        for (i = 0; i < kNumSecSkills; ++i)
            e.available[i] = !gpGame->m_ssDisabled[i];
        e.warfare = handles(onWarfare);
        for (i = 0; i < 10; ++i)
            r.lessons[i] = -1;
        if (!emit(e,r))
            return;
        store(GearSeed,0,1);
        for (i = 0; i < 10; ++i)
            store(GearSeed,i+1,r.slots[i] | r.values[i]<<4 | r.mask[i]<<8 | (r.lessons[i]+1)<<12);
    }
    for (int i = 0; i < 10; ++i) {
        TArtifactTraits& t = artifactTable[eArtifactAxeOfSmashing+i];
        if (!t.m_name || !t.m_name[0] || !r.slots[i] || r.slots[i] > 9 || !r.values[i] ||
            r.values[i] > 5 || r.lessons[i] < -1 || r.lessons[i] >= kNumSecSkills) {
            r.slots[i] = 0;
            continue;
        }
        t.m_allowableSlotMask = r.slots[i];
        t.m_disabled = false;
        GearText e = {eArtifactAxeOfSmashing+i,r.values[i]};
        // A map can leave fewer than ten eligible skills. Remaining
        // pieces still grant their primary bonus without a duplicate loan.
        if (r.lessons[i] >= 0)
            strncpy(e.skill,plainSkillName(r.lessons[i]),sizeof(e.skill)-1);
        GearTextResult label = {{0}};
        if (emit(e,label) && label.text[0]) {
            strcpy(s_labels[i],label.text);
            t.m_description = s_labels[i];
        }
    }
}

int gearBonus(int item,int skill)
{
    int i = item-eArtifactAxeOfSmashing;
    return unsigned(i)<10 && s_assignment.slots[i] && (s_assignment.mask[i] & (1<<skill))
        ? s_assignment.values[i] : 0;
}

BattleGear::BattleGear(Phase phase) : m_previous(s_temporary)
{
    s_temporary=phase==Temporary;
}

BattleGear::~BattleGear()
{
    s_temporary=m_previous;
}

bool gearLessons() { return handles(onGearRoll); }
bool temporaryEquipment() { return s_temporary; }

int gearLesson(int item)
{
    const int i = item-eArtifactAxeOfSmashing;
    return unsigned(i)<10 && s_assignment.slots[i] ? s_assignment.lessons[i] : -1;
}

// A hero who starts anew has all weekly effects switched on (stdlib line 205).
void enableGear(int id)
{
    if (unsigned(id)<kNumHeroes)
        store(GearDisabled,id,0);
}

void gearPower(const hero* who,int unit,TCreatureTypeTraits& stats)
{
    if (!handles(onGearPower) || !unitAvailable(unit))
        return;
    GearPower e = {{0}};
    wear(e.worn,who);
    e.unit = unit;
    e.level = stats.level;
    e.living = (stats.attributes & creatureAlive) != 0;
    e.undead = (stats.attributes & creatureUndead) != 0;
    GearPowerResult r = {0,1};
    if (emit(e,r)) {
        stats.attackSkill += r.attack;
        stats.defenseSkill += r.defense;
        stats.speed += r.speed;
        stats.hitPoints += r.health;
    }
}

static GearPowerResult diplomacy(const hero* who)
{
    GearPowerResult r = {who->SSLevel[eSecSkillDiplomacy],1};
    if (handles(onGearPower)) {
        GearPower e = {{0}};
        wear(e.worn,who);
        e.unit = -1;
        e.diplomacy = r.diplomacy;
        GearPowerResult changed = r;
        if (emit(e,changed))
            return changed;
    }
    return r;
}

int negotiate(const hero* who)
{
    return diplomacy(who).diplomacy;
}

// What the thieves' guild and wandering monsters think of a hero's army.
i32 renown(const hero* who,i32 strength)
{
    int times = who ? diplomacy(who).strength : 1;
    if (times == 1)
        return strength;
    const __int64 product = __int64(strength) * times;
    return strength < 0 || product > INT_MAX ? INT_MAX : i32(product);
}

// Before the target's resistance. Only for the spell a hero casts in place of a turn's action, not for
// what artifacts, creatures and scripts cast.
i32 heroBlast(const combatManager& battle,const hero* caster,i32 damage)
{
    if (!handles(onHeroBlast) || !caster || damage<=0 || battle.giNextAction!=COMBAT_ACTION_CAST_SPELL)
        return damage;
    HeroBlast e = {{0}};
    wear(e.worn,caster);
    e.damage = damage;
    HeroBlastResult r = {damage};
    return emit(e,r) ? r.damage : damage;
}

// The last three Complete IDs have different meanings in the WoG
// expansion sheet. Only that sheet can supply these relics.
static bool activeRelic(int id)
{
    // Advanced Classes takes their Wake of Gods effects away (590-595). A ban does not.
    return relicAvailable(id) && !advancedClasses();
}

enum RelicMoment { RelicTowers, RelicMorale, RelicSummon };

int towerShots(const combatManager& battle)
{
    if (!activeRelic(142) || !handles(onBattleRelic))
        return 1;
    // The towers follow their own Arrow first.
    for (int side=1; side>=0; --side) {
        const hero* who=battle.Heroes[side];
        if (!who || !who->IsWieldingArtifact(TArtifact(142)))
            continue;
        BattleRelic e={RelicTowers,142,side,who->Level,who->SSLevel[eSecSkillSiegeBallistics]};
        BattleRelicResult r={1,0,-1};
        return emit(e,r) ? r.shots : 1;
    }
    return 1;
}

bool relicMorale(const hero* who,const army& unit)
{
    if (!who || !plugins() || !handles(onBattleRelic) || !who->IsWieldingArtifact(eArtifactDragonheart))
        return false;
    BattleRelic e={RelicMorale,eArtifactDragonheart,unit.group==COMBAT_DEFENDER,who->Level};
    e.dragon=unit.Is(creatureDragon) && !unit.Is(creatureUndead);
    BattleRelicResult r={1,0,-1};
    return emit(e,r) && r.cheerful;
}

static bool wears(const army* a,TArtifact item)
{
    const hero* who=plugins() ? a->get_controller() : NULL;
    return who && who->IsWieldingArtifact(item);
}

// HasArt157 (0x441AFF): the Crimson Shield of Retribution lets an army answer
// also those who cannot be struck back.
bool answersAll(const army* target)
{
    return wears(target,eArtifactCrimsonShieldOfRetribution) && target->retaliationCount>0 &&
        !target->spellInfluence[eSpellStoneGaze];
}

// HasArt158 (0x441C01): one more blow with the Barbarian Lord's Axe of Ferocity.
bool extraBlow(const army* actor,const army* target)
{
    return target->numTroops>0 && actor->numTroops>0 && !actor->Is(creatureShootingArmy) &&
        !actor->IsIncapacitated() && wears(actor,eArtifactBarbarianLordsAxeOfFerocity);
}

static int s_dragonCount;
int dragonCount()
{
    return s_dragonCount;
}

// The wearer's first turn opens this summon. It does not choose or
// replace the elemental the hero can call later.
void dragonheart(combatManager& battle,hero* who)
{
    if (!who || !plugins() || !handles(onBattleRelic) || !who->IsWieldingArtifact(eArtifactDragonheart))
        return;
    const int side=battle.currControl;
    BattleRelic e={RelicSummon,eArtifactDragonheart,side,who->Level};
    e.terrain=battle.EventCell ? battle.EventCell->GroundSet : -1;
    e.magic=battle.m_magicTerrain;
    BattleRelicResult r={1,0,-1};
    if (!emit(e,r) || r.health<=0 || r.unit<0 || !unitAvailable(r.unit))
        return;
    const TCreatureType before=battle.SummonedElemental[side];
    const int saved=s_dragonCount;
    s_dragonCount=max(1,r.health/max(1,akCreatureTypeTraits[r.unit].hitPoints));
    battle.SummonElemental(eSpellSummonEarthElemental,TCreatureType(r.unit),s_dragonCount,eMasteryNone);
    s_dragonCount=saved;
    battle.SummonedElemental[side]=before;
}

// The state of a town's gate: days locked, days until the key returns and the
// hero who gets it.
enum { GateLocked, GateHeld, GateHero, GATE_FIELDS=4 };

bool gateLocked(const NewmapCell& cell)
{
    return plugins() && cell.type==TOWN && cell.is_trigger && read(TownGate,cell.extraInfo*GATE_FIELDS+GateLocked)>0;
}

// CloseCastleGate: the Gate Key locks a town of a player at this computer. The
// computer never uses it.
void offerGateKey(hero* who,town* city)
{
    if (!plugins() || !who || !city || city->playerOwner!=who->playerOwner ||
        !gpGame->IsLocalHuman(who->playerOwner))
        return;
    int slot=-1;
    for (int i=0; i<kNumArtifactSlots; ++i)
        if (who->get_artifact(TArtifactSlot(i)).type==eArtifactGateKey)
            slot=i;
    const int key=city->id*GATE_FIELDS;
    if (slot<0 || read(TownGate,key+GateLocked))
        return;
    const int held=read(TownGate,key+GateHeld), building=RES_BUILDING_TT_0+city->townType;
    if (held) {
        NormalDialog(format_string("This town may not be locked for another %i days",held).c_str(),
                     NORMAL_DIALOG_DEFAULT,-1,-1,building,7,RES_ARTIFACT,eArtifactGateKey,-1,0,-1,0);
        return;
    }
    NormalDialog("You may Lock a Town gate for 5 days.\n\nDo you want to do it?",
                 NORMAL_DIALOG_YESNO,-1,-1,building,7,RES_ARTIFACT,eArtifactGateKey,-1,0,-1,0);
    if (gpWindowManager->dialogReturn!=DIALOG_RETURN_ACCEPT)
        return;
    store(TownGate,key+GateLocked,5);
    store(TownGate,key+GateHeld,5);
    store(TownGate,key+GateHero,who->id);
    who->remove_artifact(TArtifactSlot(slot));
    gpAdvManager->GetCell(city->get_location())->IsBlocked=1;
}

// Each town's key has its own cooldown. A full backpack delays the
// return for that hero without delaying any other town.
void gateDay()
{
    if (!plugins())
        return;
    for (int i=0; i<int(gpGame->townPool.size()); ++i) {
        town& city=gpGame->townPool[i];
        const int key=city.id*GATE_FIELDS;
        const int locked=read(TownGate,key+GateLocked), held=read(TownGate,key+GateHeld);
        if (locked) {
            store(TownGate,key+GateLocked,locked-1);
            if (locked==1)
                gpAdvManager->GetCell(city.get_location())->IsBlocked=0;
        } else if (held) {
            if (held==1) {
                const int id=read(TownGate,key+GateHero);
                if (unsigned(id)>=kNumHeroes ||
                    !gpGame->GetHero(THeroID(id))->add_to_backpack(type_artifact(eArtifactGateKey),-1))
                    continue;
            }
            store(TownGate,key+GateHeld,held-1);
        }
    }
}

// The creatures that a hero's Monster's Power has chosen for this week.
bool prayedFor(int unit)
{
    return activeRelic(143) && unitAvailable(unit) &&
        read(PrayerWeek,unit)==(gpGame->get_current_turn()-1)/7+1;
}

void gearAuras(combatManager& battle)
{
    if (!handles(onGearAuras))
        return;
    for (int side = 0; side < 2; ++side) {
        if (!battle.Heroes[side])
            continue;
        GearAuras e = {0};
        wear(e.worn,battle.Heroes[side]);
        GearAurasResult r = {{0}};
        int i;
        for (i = 0; i < 12; ++i)
            r.hostile[i] = r.friendly[i] = -1;
        if (!emit(e,r) || !r.duration)
            continue;
        for (int group = 0; group < 2; ++group) {
            int* spells = group==side ? r.friendly : r.hostile;
            for (int j = 0; j < battle.numArmies[group]; ++j) {
                army& a = battle.Armies[group][j];
                if (a.armyType < 0 || a.numTroops < 1)
                    continue;
                for (i = 0; i < 12; ++i) {
                    int spell = spells[i];
                    if (spell < eSpellShield || spell > eSpellDisease ||
                        (spell == eSpellDisease && !a.Is(creatureAlive)) ||
                        !battle.ValidSpellTargetArmy(SpellID(spell),side,&a,true,combatManager::eCasterCreature))
                        continue;
                    a.SetSpellInfluence(spell,r.duration,TSkillMastery(r.mastery),NULL);
                }
            }
        }
    }
}

// A prize can stand alone or be bought with one displayed artifact.
// Validate the whole exchange before any slot, rank or saved flag changes.
static int trainingFlag(int kind)
{
    if (kind == PrizeTwice)
        return creatureTwoAttacks;
    return kind == PrizeFreeAttack ? creatureFreeAttack : 0;
}

static bool validPrize(const Turn& e, const TurnResult& r, const hero& h, PendingArmy& troops)
{
    const TurnPrize& p = r.hero.prize;
    const bool spend = r.use.gain == ItemGainExchange;
    if (!e.hero.inspected || r.hero.mana || r.hero.experience || r.hero.capNotice ||
        (useRequested(r.use) && (!spend || r.use.days || r.use.amount)) ||
        !matchesInventory(e.hero.inventory, h) || !troops.prepare(e.hero.id, e.player, e.army, r.army))
        return false;
    const int id = p.id;
    bool growth = false;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        const TroopChange& edit = r.army[i];
        if (!hasTroopChange(edit))
            continue;
        if (edit.count <= 0 || edit.train || edit.replace)
            return false;
        growth = true;
    }
    if (p.kind == PrizeNone)
        return spend && !p.amount && !id && (growth != bool(r.hero.movement)) &&
               (!r.hero.movement || (h.currMobility == e.hero.movement &&
                                    h.currMobility <= INT_MAX - r.hero.movement));
    if (growth || r.hero.movement)
        return false;
    switch (p.kind) {
    case PrizeStow:
        return !spend && !p.amount && id != eArtifactSpellScroll && canReceiveArtifact(&h, id, true);
    case PrizeSpell:
        return !p.amount && id < kNumSpells && h.IsWieldingArtifact(eArtifactSpellbook) &&
               !h.is_in_spellbook(SpellID(id));
    case PrizeLesson:
        return !p.amount && id < kNumSecSkills && h.SSLevel[id] == e.hero.skills[id] &&
               h.SSLevel[id] < eMasteryExpert && (h.SSLevel[id] || h.numSSs < maxSkills());
    case PrizePrimary:
        return id < kNumPrimarySkills && p.amount > 0 && p.amount <= primaryRoom(&h, id);
    case PrizeReveal:
        return !id && e.hero.placed && p.amount >= 1 && p.amount <= 64;
    case PrizeEncounter:
        return !spend && !r.step && e.hero.placed && gpAdvManager && ordinaryUnit(id) && p.amount > 0;
    case PrizeTwice:
    case PrizeFreeAttack:
        return !p.amount && speciesTraining() && ordinaryUnit(id) && h.HasArmy(TCreatureType(id)) &&
               !(creatureTable[id].attributes & trainingFlag(p.kind));
    }
    return false;
}

bool turnPrize(const Listener& listener, const MemoryActor& actor, const Turn& e, const TurnResult& r)
{
    if (e.subject != TurnSubjectHero || e.player != giCurPlayer || unsigned(e.hero.id) >= kNumHeroes) {
        rejectRequest(listener, "a prize requires the current hero");
        return false;
    }
    hero& h = *gpGame->GetHero(THeroID(e.hero.id));
    PendingArmy troops;
    if (h.id != e.hero.id || h.playerOwner != e.player || !validPrize(e, r, h, troops)) {
        rejectRequest(listener, "invalid prize, stack or inventory");
        return false;
    }
    const TurnPrize& p = r.hero.prize;
    const int id = p.id;
    const int flag = trainingFlag(p.kind);
    const int rows = troops.rows() + int(flag && !read(TrainedType, id));
    PendingMemory pending;
    if (!prepareMemory(listener, actor, e.memory, r.memory, pending, rows))
        return false;
    if (r.use.gain == ItemGainExchange) {
        const Inventory& bag = e.hero.inventory;
        const int slot = r.use.slot;
        if (unsigned(slot) >= unsigned(r.use.packed ? HERO_BACKPACK_CAPACITY : kNumArtifactSlots) ||
            !removeSelectedItem(h, r.use, r.use.packed ? bag.pack[slot] : bag.body[slot],
                               r.use.packed ? bag.packSpells[slot] : bag.bodySpells[slot])) {
            rejectRequest(listener, "the equipment price requires an available slot");
            return false;
        }
    }
    switch (p.kind) {
    case PrizeNone:
        if (r.hero.movement) {
            h.currMobility += r.hero.movement;
            if (e.interactive)
                refreshMapLocators();
        } else {
            troops.apply();
            if (e.interactive)
                refreshDialog();
        }
        break;
    case PrizeStow:
        return h.add_to_backpack(type_artifact(TArtifact(id)), -1) != 0;
    case PrizeSpell:
        h.AddSpell(id);
        break;
    case PrizeLesson:
        h.GiveSS(id, 1);
        break;
    case PrizePrimary:
        h.AdjustPrimarySkill(id, p.amount);
        break;
    case PrizeReveal:
        gpGame->SetVisibility(h.mapX, h.mapY, h.mapZ, e.player, p.amount, false);
        if (e.interactive)
            refreshDialog();
        break;
    case PrizeTwice:
    case PrizeFreeAttack:
        creatureTable[id].attributes |= flag;
        store(TrainedType, id, read(TrainedType, id) | flag);
        break;
    case PrizeEncounter:
        {
            int survivors;
            rescueFight(h, h.get_location(), id, p.amount, -1, 0, survivors);
        }
        break;
    }
    return true;
}

} // namespace Era
