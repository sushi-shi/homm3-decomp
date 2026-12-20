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
#include "era_party.h"
#include "era_landmarks.h"
#include "era_night.h"
#include "era_ranks.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

void relations(hero* who, bool announce)
{
    if (!handles(onCompanyRelations) || !who || who->playerOwner < 0 ||
        !gpGame->IsHuman(who->playerOwner))
        return;
    CompanyRelations e = {who->GetMorale(NULL,false,true),who->SSLevel[eSecSkillDiplomacy],
                          who->SSLevel[eSecSkillLuck]};
    CompanyRelationsResult r = {0};
    for (int i = 0; i < 7; ++i) {
        readCompany(e.troops[i],who,i);
        r.units[i] = e.troops[i].unit;
        r.counts[i] = e.troops[i].count;
    }
    for (i = 0; i < 16; ++i)
        e.rolls[i] = Random(1,100);
    if (!emit(e,r) || !r.report[0])
        return;
    int survivors = 0;
    for (i = 0; i < 7; ++i) {
        if (r.counts[i] > e.troops[i].count || (r.counts[i] ?
            !unitAvailable(r.units[i]) : r.units[i] != -1))
            return;
        if (r.counts[i])
            ++survivors;
    }
    if (!survivors)
        return;
    syncRanks(who->heroArmy);
    for (i = 0; i < 7; ++i) {
        who->heroArmy.armies[i] = TCreatureType(r.units[i]);
        who->heroArmy.numTroops[i] = r.counts[i];
    }
    syncRanks(who->heroArmy);
    if (announce) {
        sprintf(gText,"{%s}\n\n%s",who->name,r.report);
        NormalDialog(gText,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
    }
}

Cards::Cards() : m_who(NULL) {}

void Cards::draw(hero* who, bool announce)
{
    if (m_who || !handles(onProphecy) || !who ||
        !who->IsWieldingArtifact(eArtifactCardsOfProphecy))
        return;
    Prophecy e = {gpGame->sSetup.difficulty};
    ProphecyResult r = {0};
    for (int i = 0; i < 4; ++i)
        e.power[i] = r.power[i] = who->GetPrimarySkill(i);
    e.pick = Random(0,65535);
    e.shuffle = Random(0,65535);
    if (!emit(e,r))
        return;
    m_who = who;
    // Keep the change to the raw stat separate from its displayed cap.
    for (i = 0; i < 4; ++i) {
        m_stats[i] = r.power[i] - who->GetStoredPrimarySkill(i);
        who->AdjustPrimarySkill(i,m_stats[i]);
    }
    int mana = int(who->GetIntelligenceFactor()*10*(r.power[3]-e.power[3]));
    m_mana = mana < -who->mana ? -who->mana :
        (mana > SHRT_MAX-who->mana ? SHRT_MAX-who->mana : mana);
    who->mana = short(who->mana + m_mana);
    if (announce && r.notice[0] && who->playerOwner >= 0 && gpGame->IsLocalHuman(who->playerOwner)) {
        sprintf(gText,"{%s}\n\n%s",who->name,r.notice);
        NormalDialog(gText,NORMAL_DIALOG_DEFAULT,-1,-1,RES_ARTIFACT,eArtifactCardsOfProphecy,
                     -1,0,-1,0,-1,0);
    }
}

void Cards::restore()
{
    if (!m_who)
        return;
    for (int i = 0; i < 4; ++i)
        m_who->AdjustPrimarySkill(i,-m_stats[i]);
    int result = m_who->mana - m_mana;
    m_who->mana = short(result < 0 ? 0 : (result > SHRT_MAX ? SHRT_MAX : result));
    m_who = NULL;
}

hero* asmodeus(hero* who, bool confirm)
{
    if (!handles(onHourglass) || !who || who->playerOwner < 0 ||
        !gpGame->IsHuman(who->playerOwner) ||
        !who->IsWieldingArtifact(eArtifactHourglassOfTheEvilHour))
        return NULL;
    static const THeroID candidates[] = {eHeroXeron,eHeroKilgor,eHeroRoland};
    Hourglass e = {0};
    for (int i = 0; i < 3; ++i) {
        int id = candidates[i];
        e.spare[i] = gpGame->m_heroPoolMap[id].none() && gpGame->GetHero(id)->playerOwner < 0 &&
            gpGame->heroAllocInfo[id] != hero::HERO_AVAILABILITY_PRISON;
    }
    e.equipped = e.human = true;
    e.summoned = read(AsmodeusPower,0);
    e.power = innateSkill(who,ePriSkillPower);
    HourglassResult r = {0};
    r.leader = -1;
    r.level = 1;
    if (!emit(e,r) || r.leader < 0 || !r.prompt[0])
        return NULL;
    for (i = 0; i < 3; ++i)
        if (e.spare[i] && candidates[i] == r.leader)
            break;
    if (i == 3)
        return NULL;
    if (confirm) {
        NormalDialog(r.prompt,NORMAL_DIALOG_YESNO,-1,-1,RES_ARTIFACT,eArtifactHourglassOfTheEvilHour,
                     -1,0,-1,0,-1,0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return NULL;
    }

    // Only the army and location belong to the summoner. The player
    // roster, map trigger and hero pool continue to name their owners.
    hero* guest = new hero;
    guest->initialize(THeroID(r.leader));
    guest->playerOwner = who->playerOwner;
    guest->mapX = who->mapX;
    guest->mapY = who->mapY;
    guest->mapZ = who->mapZ;
    guest->heroArmy = who->heroArmy;
    guest->hero_class = r.leader == eHeroRoland ? eClassHeretic : eClassPagan;
    guest->portrait = eHeroXeron;
    guest->experience = r.experience;
    guest->Level = r.level;
    strcpy(guest->name,r.name);
    guest->reset_artifacts();
    for (i = 0; i < 4; ++i)
        guest->SetPrimarySkill(i,r.stats);
    guest->numSSs = 0;
    for (i = 0; i < kNumSecSkills; ++i) {
        guest->SSLevel[i] = r.mastery[i];
        guest->SSOrder[i] = r.mastery[i] ? ++guest->numSSs : 0;
    }
    if (!guest->IsWieldingArtifact(eArtifactSpellbook))
        guest->GiveArtifact(eArtifactSpellbook,false,false);
    for (i = 0; i < kNumSpells; ++i)
        guest->SetSpellAccess(SpellID(i),r.spells[i]!=0,r.spells[i]!=0);
    guest->mana = short(r.mana);
    return guest;
}

int collect(hero* who, hero* proxy, bool victory, bool announce)
{
    Offering e = {victory,proxy->GetPrimarySkill(ePriSkillAttack),
                  innateSkill(who,ePriSkillPower),!who->heroArmy.HasCreatures()};
    OfferingResult r = {0};
    if (!emit(e,r))
        return 0;
    if (r.increase && read(AsmodeusPower,0) < 82)
        store(AsmodeusPower,0,read(AsmodeusPower,0)+1);
    if (e.empty)
        for (int i = 0; i < r.imps; ++i)
            who->heroArmy.Add(eCreatureImp,1,i);
    if (r.cost && e.power > 1)
        who->AdjustPrimarySkill(ePriSkillPower,-r.cost);
    if (r.surrenderItem)
        who->remove_artifact(eArtifactHourglassOfTheEvilHour);
    if (announce && r.notice[0])
        NormalDialog(r.notice,NORMAL_DIALOG_DEFAULT,-1,-1,RES_ARTIFACT,eArtifactHourglassOfTheEvilHour,
                     -1,0,-1,0,-1,0);
    return r.devils;
}
}
