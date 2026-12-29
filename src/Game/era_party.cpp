#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "herotraits.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_dialog.h"
#include "era_options.h"
#include "era_creatures.h"
#include "era_party.h"
#include "era_balance.h"
#include "era_inventory.h"
#include "era_commanders.h"
#include "era_landmarks.h"
#include "era_night.h"
#include "era_ranks.h"
#include "era_factions.h"
#include "era_frame.h"
#include "era_skills.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "path.h"
#include "advmgr.h"
#include "bridge.h"
#include "module_memory.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {
static void relations(hero& who, int pair)
{
    armyGroup& army = who.heroArmy;
    CompanyRelations e = {pair, "", who.moraleBonus, who.SSLevel[eSecSkillDiplomacy],
                          who.SSLevel[eSecSkillLuck]};
    sprintf(e.hero, "%.15s", who.name);
    CompanyRelationsResult r = {{0}};
    int i;
    for (i = 0; i < 7; ++i) {
        readCompany(e.troops[i], &who, i);
        r.units[i] = e.troops[i].unit;
        r.counts[i] = e.troops[i].count;
    }
    if (!emit(e, r))
        return;
    // A quarrel lasts until the next fight. A friendly camp changes
    // the species in its own slot and keeps its training and banner.
    if (pair < 8) {
        if (r.notes[0][0] && who.moraleBonus > -3)
            --who.moraleBonus;
    } else {
        for (i = 0; i < 7; ++i)
            if (e.troops[i].count > 0 && r.units[i] != e.troops[i].unit && unitAvailable(r.units[i]))
                retrain(army, i, r.units[i]);
    }
    if (r.notes[0][0] && gpGame->IsLocalHuman(who.playerOwner))
        NormalDialog(r.notes[0], NORMAL_DIALOG_DEFAULT);
}

// Include heroes stationed in towns.
void relationsMorning(int owner)
{
    if (!handles(onCompanyRelations) || unsigned(owner) >= kNumPlayers)
        return;
    for (int id = 0; id < kNumHeroes; ++id)
        if (gpGame->GetHero(THeroID(id))->playerOwner == owner)
            for (int pair = 0; pair < 12; ++pair)
                relations(*gpGame->GetHero(THeroID(id)), pair);
}

// Use the attacking hero's position and player for battlefield queries.
// Creating a map hero would also allocate a roster slot and a boat, change
// the tavern pool, and put a permanent character at risk in a campaign.
static void prepareLord(hero& lord, const AsmodeusResult& model, int growth)
{
    strcpy(lord.name,model.name);
    lord.portrait = eHeroXeron;
    lord.hero_class = THeroClass(model.profession);
    lord.Level = short(model.level);
    lord.experience = model.experience;
    lord.m_sex = eSexMale;
    lord.flags &= hero::HERO_FLAG_IN_BOAT;
    lord.moraleBonus = lord.luckBonus = 0;
    int i;
    for (i = 0; i < kNumArtifactSlots; ++i)
        lord.setPlace(TArtifactSlot(i),type_artifact());
    for (i = 0; i < HERO_BACKPACK_CAPACITY; ++i)
        lord.clearBackpackSlot(i);
    memset(lord.m_lockedSlotCounts,0,sizeof(lord.m_lockedSlotCounts));
    lord.setPlace(eArtifactSlotWarMachine4,type_artifact(eArtifactCatapult));
    lord.setPlace(eArtifactSlotSpellbook,type_artifact(eArtifactSpellbook));
    for (i = 0; i < kNumPrimarySkills; ++i)
        lord.SetPrimarySkill(i,model.stats + growth);
    // Keep this sheet local. Learning a skill through the world would
    // also change the summoner's saved specialty and Warfare settings.
    memset(lord.SSLevel,0,sizeof(lord.SSLevel));
    memset(lord.SSOrder,0,sizeof(lord.SSOrder));
    lord.numSSs = 0;
    for (i = 0; i < 10; ++i) {
        const int id = model.skills[i];
        if (unsigned(id) >= kNumSecSkills)
            continue;
        lord.SSLevel[id] = eMasteryExpert;
        if (lord.numSSs < maxSkills())
            lord.SSOrder[id] = (unsigned char)++lord.numSSs;
    }
    lord.clear_spellbook();
    for (i = 0; i < kNumSpells; ++i)
        if (model.spells[i])
            lord.SetSpellAccess(SpellID(i),true,true);
    lord.mana = short(20 * lord.GetPrimarySkill(ePriSkillKnowledge));
}

HourglassBattle::~HourglassBattle()
{
    if (m_lord && gpCombatManager && gpCombatManager->Heroes[0] == m_lord)
        gpCombatManager->Heroes[0] = NULL;
    delete m_lord;
}

hero* HourglassBattle::summon(hero* who, int rival)
{
    if (!handles(onHourglass) || !who || m_lord ||
        unsigned(who->id) >= kNumHeroes || gpGame->GetHero(who->id) != who ||
        unsigned(who->playerOwner) >= kNumPlayers || !gpGame->IsLocalHuman(who->playerOwner) ||
        !who->get_location().is_valid() || who->mapZ < 0 || who->mapZ >= gpGame->GetNumMapLevels())
        return NULL;
    if (rival >= 0 && gpGame->IsHuman(rival) && !gpGame->IsLocalHuman(rival))
        return NULL;
    for (m_slot = 0; m_slot < kNumArtifactSlots; ++m_slot)
        if (who->get_artifact(TArtifactSlot(m_slot)).type == eArtifactHourglassOfTheEvilHour)
            break;
    if (m_slot == kNumArtifactSlots)
        return NULL;
    Hourglass request = {gpGame->IsHuman(who->playerOwner),true};
    HourglassResult offer = {0};
    Asmodeus templateRequest = {{0}};
    AsmodeusResult model = {0};
    if (!emit(request,offer) || !offer.prompt[0] || !emit(templateRequest,model))
        return NULL;
    const MemoryActor actor = MemoryActor::forHero(who->id,who->playerOwner);
    m_growth = read(AsmodeusPower,0);
    if (!m_growth && !fitsState(1))
        return NULL;
    m_power = innateSkill(who,ePriSkillPower);
    NormalDialog(offer.prompt,NORMAL_DIALOG_YESNO,-1,-1,RES_ARTIFACT,eArtifactHourglassOfTheEvilHour,
                 -1,0,-1,0,-1,0);
    if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT || !actor.current() ||
        who->get_artifact(TArtifactSlot(m_slot)).type != eArtifactHourglassOfTheEvilHour ||
        innateSkill(who,ePriSkillPower) != m_power)
        return NULL;
    m_stat = model.stats + m_growth;
    m_lord = new hero(*who);
    prepareLord(*m_lord,model,m_growth);
    return m_lord;
}

void HourglassBattle::settle(hero* who, bool victory, bool escaped)
{
    if (!m_lord)
        return;
    if (gpCombatManager && gpCombatManager->Heroes[0] == m_lord)
        gpCombatManager->Heroes[0] = who;
    // The last attempt alone determines growth, forfeiture and price.
    // The combat manager already wrote survivors to the summoner's army.
    Offering e = {victory,escaped,m_stat,m_power,who->GetPrimarySkill(ePriSkillPower),
                  !who->heroArmy.HasCreatures(),who->get_sex() != 0};
    strncpy(e.name,who->name,sizeof(e.name)-1);
    OfferingResult r = {0};
    if (!emit(e,r))
        return;
    if (r.increase && (m_growth || fitsState(1)))
        store(AsmodeusPower,0,m_growth+1);
    int i;
    if (r.forfeit)
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
            removeStack(who->heroArmy,i);
    if (r.imps)
        addStack(who->heroArmy,eCreatureImp,r.imps,0);
    if (r.cost)
        who->AdjustPrimarySkill(ePriSkillPower,-r.cost);
    if (r.surrenderItem && who->get_artifact(TArtifactSlot(m_slot)).type == eArtifactHourglassOfTheEvilHour)
        who->remove_artifact(TArtifactSlot(m_slot));
    const MemoryActor actor = MemoryActor::forHero(who->id,who->playerOwner);
    if (r.gift[0])
        NormalDialog(r.gift,NORMAL_DIALOG_DEFAULT,-1,-1,RES_MONSTER,MAKELONG(eCreatureImp,r.imps),
                     -1,0,-1,0,-1,0);
    if (actor.current() && r.notice[0])
        NormalDialog(r.notice,NORMAL_DIALOG_DEFAULT,-1,-1,r.cost ? RES_PRIMARY_SKILL_POWER : RES_MONSTER,
                     r.cost ? 0 : eCreatureDevil,-1,0,-1,0,-1,0);
    if (actor.current() && r.devils) {
        int count = r.devils;
        gpAdvManager->CombatMonsterEvent(who, eCreatureDevil, &count, NULL, who->get_location(),
                                        eCreatureNone, 0, 0, eCreatureNone, 0, 0);
    }
}
}
