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
#include "era_options.h"
#include "era_creatures.h"
#include "era_party.h"
#include "era_landmarks.h"
#include "era_night.h"
#include "era_ranks.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "path.h"
#include "advmgr.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {
static bool askCards(const char* body)
{
    NormalDialog(body,NORMAL_DIALOG_YESNO,-1,-1,-1,0,-1,0,-1,0,-1,0);
    return gpWindowManager->dialogReturn==DIALOG_RETURN_ACCEPT;
}

static void deal(hero* h)
{
    CardGame e = {gpGame->get_current_turn(),read(TavernDate,h->id),read(TavernScore,h->id),
                  Random(2,5),h->luckBonus,h->SSLevel[eSecSkillLuck]};
    for (int id=45; id<=48; ++id)
        if (h->IsWieldingArtifact(TArtifact(id))) ++e.trinkets;
    if (h->IsWieldingArtifact(TArtifact(108))) e.trinkets+=3;
    e.hourglass = h->IsWieldingArtifact(eArtifactHourglassOfTheEvilHour);
    e.fortune = h->is_in_spellbook(eSpellFortune) || h->SpellIsAvailable(eSpellFortune);
    e.air = h->SSLevel[eSecSkillSchoolOfAirMagic];
    e.mana = h->mana;
    long& gold = gpGame->player[h->playerOwner].resources[GOLD];
    e.gold = gold;
    e.movement = h->currMobility;
    e.roll = Random(1,100);
    e.extra = Random(0,50);
    e.prize = Random(100,108);
    CardGameResult r = {0};
    r.prize = -1;
    if (!emit(e,r))
        return;
    store(TavernDate,h->id,r.last);
    store(TavernScore,h->id,r.score);
    if (!r.allow) {
        NormalDialog(r.result,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
        return;
    }
    char text[400];
    sprintf(text,"%d players are starting a card game. Join them?",e.players);
    if (!askCards(text))
        return;
    if (r.cost && h->mana>=r.cost) {
        sprintf(text,"Spend %d mana to cast Fortune?",r.cost);
        if (askCards(text)) {
            h->mana -= r.cost;
            e.cast = true;
        }
    }
    if (!emit(e,r))
        return;
    if (e.gold<r.low) {
        NormalDialog(r.result,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
        return;
    }
    char low[60], high[60];
    sprintf(low,"Bet %d gold",r.low);
    sprintf(high,"Bet %d gold",r.high);
    const char* choices[] = {low,high};
    sprintf(text,"Luck %+d. Choose a stake.",r.luck);
    int index = choose(text,choices,e.gold<r.high ? 1 : 2);
    if (index<0)
        return;
    e.high = index==1;
    e.deal = true;
    r.prize = -1;
    if (!emit(e,r) || r.spent>h->currMobility || r.gold<-gold || !r.spent)
        return;
    store(TavernScore,h->id,r.score);
    store(TavernDate,h->id,r.last);
    h->currMobility-=r.spent;
    h->luckBonus=0;
    NormalDialog(r.result,NORMAL_DIALOG_DEFAULT,-1,-1,GOLD,r.gold,
                 r.prize>=0 ? RES_ARTIFACT : -1,r.prize,-1,0,-1,0);
    int unit = -1;
    if (r.fight) {
        unit = Random(0,144);
        if (!unitAvailable(unit))
            unit = Random(0,121);
        sprintf(text,"Accused of cheating! Fight %d %s to keep the winnings?",e.players,
                akCreatureTypeTraits[unit].m_plural_name);
        if (!askCards(text))
            return;
    }
    gold = r.gold>INT_MAX-gold ? INT_MAX : gold+r.gold;
    if (r.prize>=0)
        h->GiveArtifact(TArtifact(r.prize),true,true);
    if (unit>=0) {
        armyGroup enemies;
        enemies.Initialize();
        enemies.Add(TCreatureType(unit),e.players,0);
        gpAdvManager->DoCombat(h->get_location(),h,&h->heroArmy,-1,NULL,NULL,&enemies,-1,true,false);
    }
}

bool cardsAtTavern(hero* h)
{
    if (!handles(onCardGame) || !h || unsigned(h->playerOwner)>=8 || unsigned(h->id)>=kNumHeroes)
        return true;
    deal(h);
    return unsigned(h->playerOwner)<8 && askCards("Look around the tavern?");
}


void relations(hero* who, bool announce)
{
    if (!handles(onCompanyRelations) || !who || who->playerOwner < 0 ||
        !gpGame->IsHuman(who->playerOwner))
        return;
    CompanyRelations e = {who->GetMorale(NULL,false,true),who->SSLevel[eSecSkillDiplomacy],
                          who->SSLevel[eSecSkillLuck]};
    CompanyRelationsResult r = {{0}};
    int i;
    for (i = 0; i < 7; ++i) {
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
    ProphecyResult r = {{0}};
    int i;
    for (i = 0; i < 4; ++i)
        e.power[i] = r.power[i] = who->GetPrimarySkill(i);
    e.pick = roll16();
    e.shuffle = roll16();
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
    if (announce && r.notice[0] && who->playerOwner >= 0 && gpGame->IsLocalHuman(who->playerOwner) &&
        showMessage(who->playerOwner,CardsNotice)) {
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
    Hourglass e = {{0}};
    int i;
    for (i = 0; i < 3; ++i) {
        int id = candidates[i];
        e.spare[i] = gpGame->m_heroPoolMap[id].none() && gpGame->GetHero(THeroID(id))->playerOwner < 0 &&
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
