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
#include "era_balance.h"
#include "era_career.h"
#include "era_sites.h"
#include "era_options.h"
#include "era_ranks.h"
#include "herotraits.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

extern THeroSpecificAbility g_heroSpecificAbilitiesImp[kNumHeroes];

namespace Era {
extern TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes];

static FactionPolicy s_policy;
static THeroSpecificAbility s_original[kNumHeroes];
static ChampionResult s_heroes[kNumHeroes];
static HeroNoteResult s_notes[kNumHeroes];
static bool s_playing;

const FactionPolicy& factionPolicy()
{
    return s_policy;
}

static bool allowed(const ChampionResult& r)
{
    switch (r.kind) {
    case -1: return r.title[0] != 0;
    case eHeroAbilitySecondarySkill: return unsigned(r.target) < kNumSecSkills;
    case eHeroAbilityCreature:
    case eHeroAbilityCreatureUniversal:
        return r.target == eCreatureBallista || unitAvailable(r.target);
    case eHeroAbilitySpell: return unsigned(r.target) < kNumSpells;
    case eHeroAbilityResource: return unsigned(r.target) < NUM_RESOURCES;
    case eHeroAbilitySpeed: return r.target >= 0 && r.target < 10;
    case eHeroAbilityCreatureUpgrade:
        return unitAvailable(r.target) && unitAvailable(r.alternate) && unitAvailable(r.upgrade) &&
               r.target != r.upgrade && r.alternate != r.upgrade;
    case eHeroAbilityDragons: return true;
    default: return false;
    }
}

const char* biography(int id, const char* original)
{
    if (handles(onHeroNote) && unsigned(id)<kNumHeroes && s_notes[id].biography[0])
        return s_notes[id].biography;
    return original;
}

bool balancedHint(int id, bool control)
{
    if (!handles(onHeroNote) || unsigned(id)>=kNumHeroes || !s_notes[id].notice[0] ||
        (!control && handles(onAchievement)))
        return false;
    NormalDialog(s_notes[id].notice,NORMAL_DIALOG_POPUP,-1,-1,-1,0,-1,0,-1,0,-1,0);
    return true;
}

void configureBalance()
{
    FactionSetup e = { unitAvailable(eCreatureWerewolf) };
    FactionSetupResult r = {0};
    emit(e,r);
    s_policy = r.options;
    if (handles(onHeroNote))
        for (int id=0; id<kNumHeroes; ++id) {
            HeroNote note = {id};
            note.policy = s_policy;
            memset(&s_notes[id],0,sizeof(HeroNoteResult));
            emit(note,s_notes[id]);
        }
    if (!handles(onChampion))
        return;
    memcpy(s_original,g_heroSpecificAbilitiesImp,sizeof(s_original));
    for (int i=0; i<kNumHeroes; ++i) {
        THeroSpecificAbility& a = g_heroSpecificAbilitiesImp[i];
        Champion event = {i};
        event.policy = s_policy;
        event.ability = a.m_type;
        event.subject = a.m_subject;
        ChampionResult& changed = s_heroes[i];
        memset(&changed,0,sizeof(changed));
        changed.kind = changed.alternate = changed.upgrade = -1;
        if (!emit(event,changed) || !allowed(changed))
            continue;
        a.m_type = changed.kind;
        a.m_subject = changed.target;
        a.m_upgradeAlternateSubject = TCreatureType(changed.alternate);
        a.m_upgradeResult = TCreatureType(changed.upgrade);
        a.m_creatureAttackBonus = changed.attack;
        a.m_creatureDefenseBonus = changed.defense;
        a.m_creatureDamageBonus = changed.damage;
        if (changed.title[0])
            a.m_shortText = a.m_mediumText = changed.title;
        if (changed.detail[0])
            a.m_longText = changed.detail;
    }
}

void restoreBalance()
{
    if (handles(onChampion))
        memcpy(g_heroSpecificAbilitiesImp,s_original,sizeof(s_original));
    s_playing = false;
    memset(&s_policy,0,sizeof(s_policy));
}

// Keep the original table for the initial roll on an authored map. Apply
// later changes to a local row so reloading never accumulates bonuses.
void recruitTable(int id, THeroTraits& t)
{
    if (!s_playing || !handles(onRecruits))
        return;
    Recruits e = {id};
    e.policy = s_policy;
    e.day = gpGame->get_current_turn();
    RecruitsResult r = {{t.m_1stStack,t.m_2ndStack,t.m_3rdStack},
        {t.m_1stStackLow,t.m_2ndStackLow,t.m_3rdStackLow},
        {t.m_1stStackHigh,t.m_2ndStackHigh,t.m_3rdStackHigh}};
    if (!emit(e,r) || !unitAvailable(r.unit[0]) || !r.low[0])
        return;
    for (int i=0; i<3; ++i)
        if (r.low[i] > r.high[i] || (r.unit[i] >= 0 && !unitAvailable(r.unit[i]) &&
            r.unit[i] != eCreatureBallista && r.unit[i] != eCreatureFirstAidTent))
            return;
    t.m_1stStack = TCreatureType(r.unit[0]);
    t.m_2ndStack = TCreatureType(r.unit[1]);
    t.m_3rdStack = TCreatureType(r.unit[2]);
    t.m_1stStackLow = r.low[0]; t.m_1stStackHigh = r.high[0];
    t.m_2ndStackLow = r.low[1]; t.m_2ndStackHigh = r.high[1];
    t.m_3rdStackLow = r.low[2]; t.m_3rdStackHigh = r.high[2];
}

static void prepareHero(hero* who, int id)
{
    HeroStart e = {id};
    e.policy = s_policy;
    e.random = generatedMap();
    e.owner = who->playerOwner;
    if (advancedClasses())
        for (int j=0; j<4; ++j)
            e.roll[j]=roll16();
    HeroStartResult r = {{0}};
    int i;
    for (i=0; i<4; ++i)
        r.primary[i] = who->GetStoredPrimarySkill(i);
    for (i=0; i<kNumSecSkills; ++i)
        r.skill[i] = who->SSLevel[i];
    for (i=0; i<kNumSpells; ++i)
        r.spell[i] = who->is_in_spellbook(SpellID(i));
    for (i=0; i<7; ++i) {
        r.unit[i] = who->heroArmy.armies[i];
        r.count[i] = who->heroArmy.numTroops[i];
    }
    if (!emit(e,r))
        return;
    int total = 0;
    for (i=0; i<7; ++i) {
        if (r.unit[i] >= 0 && !unitAvailable(r.unit[i]))
            return;
        if (r.unit[i] >= 0 && r.count[i])
            ++total;
    }
    if (total || who->playerOwner < 0)
        for (i=0; i<7; ++i) {
            who->heroArmy.armies[i] = r.count[i] ? TCreatureType(r.unit[i]) : eCreatureNone;
            who->heroArmy.numTroops[i] = r.unit[i] >= 0 ? r.count[i] : 0;
        }
    for (i=0; i<4; ++i)
        if (who->GetStoredPrimarySkill(i) != r.primary[i])
            who->SetPrimarySkill(TPrimarySkill(i),r.primary[i]);
    // Free removed slots before adding any new ones.
    for (i=0; i<kNumSecSkills; ++i)
        if (who->SSLevel[i] && !r.skill[i])
            who->SetSS(i,0);
    for (i=0; i<kNumSecSkills; ++i)
        if (r.skill[i] && who->SSLevel[i] != r.skill[i])
            who->SetSS(i,r.skill[i]);
    for (i=0; i<kNumSpells; ++i)
        if ((r.spell[i] != 0) != who->is_in_spellbook(SpellID(i))) {
            if (r.spell[i])
                who->SetSpellAccess(SpellID(i),true,true);
            else
                who->ForgetSpell(SpellID(i));
        }
    for (i=0; i<3; ++i) {
        TArtifactSlot slot = TArtifactSlot(eArtifactSlotWarMachine1+i);
        if (r.machines[i] && who->get_artifact(slot).type == eArtifactNone)
            who->equip_artifact(TArtifact(eArtifactBallista+i),slot);
    }
}

void startHeroes()
{
    s_playing = true;
    if (handles(onHeroStart))
        for (int i=0; i<kNumHeroes; ++i)
            if (gpGame->GetHero(THeroID(i))->id == i)
                prepareHero(gpGame->GetHero(THeroID(i)),i);
}

void blessings(hero* who)
{
    if (!handles(onLegacyBonus) || !who || unsigned(who->playerOwner) >= kNumPlayers)
        return;
    LegacyBonus e = {who->id};
    e.policy = s_policy;
    e.day = gpGame->get_current_turn();
    LegacyBonusResult r = {0};
    if (!emit(e,r))
        return;
    long& gold = gpGame->player[who->playerOwner].resources[GOLD];
    if (gold <= INT_MAX-r.gold)
        gold += r.gold;
    if (r.mana && who->mana < who->GetMaxMana()) {
        int amount = who->mana + r.mana;
        who->mana = short(amount < who->GetMaxMana() ? amount : who->GetMaxMana());
    }
    if (who->currMobility <= INT_MAX-r.movement)
        who->currMobility += r.movement;
    if (r.experience && who->experience <= INT_MAX-r.experience)
        who->GiveExperience(r.experience,true,gpGame->IsHuman(who->playerOwner));
}

static int s_stage;
void mature(int day)
{
    if (day < 0) {
        s_stage = 0;
        return;
    }
    s_playing = true;
    if (!handles(onMature))
        return;
    Mature e = {day,s_stage};
    e.policy = s_policy;
    MatureResult r = {-1};
    if (!emit(e,r) || !unitAvailable(r.unit) || !r.stage || r.stage <= s_stage)
        return;
    TCreatureTypeTraits& t = creatureTable[r.unit];
    int count = r.stage-s_stage;
    if (t.cost[GOLD] > INT_MAX-r.gold*count || t.hitPoints > INT_MAX-r.hp*count)
        return;
    t.cost[GOLD] += count*r.gold;
    t.hitPoints += count*r.hp;
    s_stage = r.stage;
}

// Preserve walkability around the yellow entrance even when a wider DEF
// replaces a small one. In particular it must not open a route around a
// guard. D is the entrance and # an occupied square of either object.
//
//    .##.       ....
//    .#D#  ->   ..D.
static bool swapDwelling(NewmapCell* gate, const type_point& p, int site, int id)
{
    const int width = OBJECT_MASK_WIDTH*2-1;
    const int height = OBJECT_MASK_HEIGHT*2-1;
    struct Access { bool pass, block; } prior[height][width];
    for (int step=0; step<2; ++step) {
        for (int y=0; y<height; ++y)
            for (int x=0; x<width; ++x) {
                int col = p.x+x-width/2, row = p.y+y-height/2;
                if (col < 0 || row < 0 || col >= MAP_WIDTH || row >= MAP_HEIGHT)
                    continue;
                NewmapCell* spot = gpGame->worldMap.cell(col,row,p.z);
                Access& access = prior[y][x];
                if (!step) {
                    access.pass = spot->Passable != 0;
                    access.block = spot->IsBlocked != 0;
                } else {
                    spot->Passable = access.pass;
                    spot->IsBlocked = access.block;
                }
            }
        if (!step && !replaceSite(gate,p,CREATURE_GENERATOR_1,site,id))
            return false;
    }
    return true;
}

bool convertSettlement(generator& home, int id)
{
    if (!handles(onSettlement) || home.genClass != CREATURE_GENERATOR_1 ||
        home.mapX >= MAP_WIDTH || home.mapY >= MAP_HEIGHT || home.mapZ >= gpGame->GetNumMapLevels())
        return false;
    type_point p(home.mapX,home.mapY,home.mapZ);
    NewmapCell* cell = gpGame->get_cell(p);
    if (!cell->is_trigger || cell->type != CREATURE_GENERATOR_1 || cell->extraInfo != id)
        return false;
    Settlement e = {home.genType};
    e.policy = s_policy;
    e.roll = Random(0,3);
    SettlementResult r = {-1,-1};
    if (!emit(e,r) || r.site < 0 || !unitAvailable(r.unit))
        return false;
    if (swapDwelling(cell,p,r.site,id))
        home.genType = (signed char)r.site;
    home.remove_bonus();
    home.type[0] = TCreatureType(r.unit);
    home.population[0] = short(akCreatureTypeTraits[r.unit].growthRate);
    home.update_bonus();
    return true;
}
}
