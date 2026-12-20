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
#include "era_sites.h"
#include "era_calendar.h"
#include "sskilltraits.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {
extern TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes];

enum Schedule { Current, Subject, Next, Predicted, PlayerLastWeek };
static WeekEffectResult s_effect;
static int s_kind, s_subject;

bool weekBonus(int unit)
{
    return (s_kind!=0 && s_kind!=2 && s_subject==unit) || (s_kind==4 && unit==eCreatureFamiliar);
}

bool weekly()
{
    return handles(onForecast) && handles(onWeekEffect);
}

static bool grail()
{
    for (int i = 0; i < gpGame->townPool.size(); ++i) {
        town& city = gpGame->townPool[i];
        if (city.townType == eTownInferno && city.HasBuilding(HOLY_GRAIL_ID,false))
            return true;
    }
    return false;
}

// Choose uniformly within each level of the original selection: living
// player, qualifying hero, then distinct eligible units in that hero's army.
static int playerUnit(int ceiling)
{
    int result = -1, players = 0;
    for (int p = 0; p < kNumPlayers; ++p) {
        if (gpGame->playerDead[p])
            continue;
        int choice = -1, count = 0;
        for (int h = 0; h < kNumHeroes; ++h) {
            hero* who = gpGame->GetHero(h);
            if (who->id != h || who->playerOwner != p)
                continue;
            const armyGroup& group = who->heroArmy;
            int units[7], n = 0;
            for (int i = 0; i < 7; ++i) {
                int unit = group.armies[i];
                if (!unitAvailable(unit) || group.numTroops[i] <= 0 ||
                    akCreatureTypeTraits[unit].baseFightValue > ceiling)
                    continue;
                int j = 0;
                while (j < n && units[j] != unit)
                    ++j;
                if (j == n)
                    units[n++] = unit;
            }
            if (n && Random(1,++count) == 1)
                choice = units[Random(0,n-1)];
        }
        if (count && Random(1,++players) == 1)
            result = choice;
    }
    return result;
}

static void forecast()
{
    int ceiling = akCreatureTypeTraits[eCreatureAzureDragon].baseFightValue;
    int limit = unitAvailable(eCreatureBloodDragon) ? akCreatureTypeTraits[eCreatureBloodDragon].baseFightValue : ceiling;
    Forecast e = {s_kind,s_subject,grail(),Random(0,65535),-1};
    if (s_kind == 2 && !e.grail)
        e.playerUnit = playerUnit(ceiling);
    for (int i = 0; i < kNumCreatureAndSiegeWeaponTypes; ++i) {
        const TCreatureTypeTraits& t = akCreatureTypeTraits[i];
        if (!unitAvailable(i) || t.level < 0 || t.level > 6 || (i >= 174 && i <= 191))
            continue;
        e.eligible[i] = t.baseFightValue <= ceiling;
        e.fallback[i] = t.baseFightValue < limit;
    }
    ForecastResult r = {0,-1};
    if (emit(e,r)) {
        store(WeekSchedule,Next,r.kind);
        store(WeekSchedule,Predicted,r.subtype);
    }
}

static void bonus(int id, int sign)
{
    if (!unitAvailable(id))
        return;
    TCreatureTypeTraits& t = creatureTable[id];
    t.attackSkill += sign*s_effect.extra[0];
    t.defenseSkill += sign*s_effect.extra[1];
    t.damageLowBound += sign*s_effect.extra[2];
    t.damageHighBound += sign*s_effect.extra[3];
    t.hitPoints += sign*s_effect.extra[4];
    t.speed += sign*s_effect.extra[5];
    t.growthRate += sign*s_effect.extra[6];
}

void clearWeek()
{
    if (s_kind && s_kind != 2)
        bonus(s_subject,-1);
    if (s_kind == 4)
        bonus(eCreatureFamiliar,-1);
    memset(&s_effect,0,sizeof(s_effect));
    s_kind = 0;
    s_subject = -1;
}

static bool describe(int kind, int subject, int week, WeekEffectResult& result)
{
    if (kind < 1 || kind > 4 || (kind == 2 ? unsigned(subject) >= NUM_RESOURCES : !unitAvailable(subject)))
        return false;
    WeekEffect e = {kind,subject,MAP_WIDTH,week};
    if (kind != 2) {
        const TCreatureTypeTraits& t = akCreatureTypeTraits[subject];
        e.stats[0] = t.attackSkill;
        e.stats[1] = t.defenseSkill;
        e.stats[2] = t.damageLowBound;
        e.stats[3] = t.damageHighBound;
        e.stats[4] = t.hitPoints;
        e.stats[5] = t.speed;
        e.stats[6] = t.growthRate;
        e.danger = unitAvailable(eCreatureBloodDragon) &&
            t.baseFightValue >= akCreatureTypeTraits[eCreatureBloodDragon].baseFightValue;
        const TArtifactTraits& banner = akArtifactTraits[eArtifactWarlordsBanner];
        e.banner = banner.m_name && !banner.m_disabled;
    }
    return emit(e,result);
}

static void applyWeek(int week)
{
    int kind = read(WeekSchedule,Current), subject = read(WeekSchedule,Subject);
    if (!describe(kind,subject,week,s_effect))
        return;
    s_kind = kind;
    s_subject = subject;
    if (s_kind != 2)
        bonus(subject,1);
    if (s_kind == 4)
        bonus(eCreatureFamiliar,1);
}

void startCalendar()
{
    clearWeek();
    if (weekly())
        forecast();
}

void loadWeek()
{
    clearWeek();
    if (weekly()) {
        applyWeek((gpGame->get_current_turn()-1)/7+1);
        if (!read(WeekSchedule,Next))
            forecast();
    }
}

int advanceWeek()
{
    if (!weekly())
        return -1;
    if (!read(WeekSchedule,Next) || grail() != (read(WeekSchedule,Next) == 4))
        forecast();
    clearWeek();
    store(WeekSchedule,Current,read(WeekSchedule,Next));
    store(WeekSchedule,Subject,read(WeekSchedule,Predicted));
    // PerWeek resets the day before it increments the week.
    applyWeek((gpGame->get_current_turn()-1)/7+2);
    forecast();
    return s_kind && s_kind != 2 ? s_subject : -1;
}

int refugee(int fallback)
{
    return weekly() && s_effect.refugees && unitAvailable(s_subject) ? s_subject : fallback;
}

int production(int resource, int amount)
{
    return weekly() && s_effect.mines && resource == s_subject ? amount*2 : amount;
}

bool weekMessage(char* text)
{
    if (!weekly() || !s_effect.report[0])
        return false;
    strcpy(text,s_effect.report);
    return true;
}

static bool openGround(const NewmapCell& c)
{
    return c.GroundSet < eTerrainWater && c.Passable && !c.IsBlocked && !c.is_trigger && c.type == NOTHING;
}

// Wandering groups retain their original adventure object and rewards.
// Track at most 48 object IDs, the limit of the original option.
static int wanderSlot()
{
    for (int i = 0; i < 48; ++i)
        if (!read(WanderingTroops,i))
            return i;
    return -1;
}

void populateWeek()
{
    if (!weekly() || !s_effect.placements || s_effect.minimum > s_effect.maximum || !s_effect.minimum)
        return;
    TAdventureObjectType kind = s_kind == 2 ? RESOURCE : MONSTER;
    if (!hasTemplate(kind,s_subject))
        return;
    int levels = gpGame->GetNumMapLevels();
    int chance = MAP_WIDTH*MAP_HEIGHT*levels/2/s_effect.placements;
    for (int z = 0; z < levels; ++z)
        for (int y = 0; y < MAP_HEIGHT; ++y)
            for (int x = 0; x < MAP_WIDTH; ++x) {
                type_point p(x,y,z);
                NewmapCell* cell = gpGame->get_cell(p);
                if (!openGround(*cell) || read(NightEvents,tile(p)*8) || (chance > 1 && Random(1,chance) != chance))
                    continue;
                int slot = s_effect.wandering ? wanderSlot() : -1;
                if (s_effect.wandering && slot < 0)
                    return;
                int qty = Random(s_effect.minimum,s_effect.maximum);
                ExtraInfoUnion info;
                info.extraInfo = qty;
                if (kind == MONSTER)
                    info.monster_info.disposition = Random(4,10);
                gpGame->InsertObject(x,y,z,kind,s_subject,info.extraInfo);
                if (cell->type != kind || cell->object_type_index < 0)
                    continue;
                int id = cell->object_type_index;
                if (slot >= 0)
                    store(WanderingTroops,slot,id+1);
                if (s_effect.banner && kind == MONSTER && !Random(0,9))
                    store(WanderingTroops,id+48,1);
            }
}

void moveWanderers()
{
    if (!weekly())
        return;
    NewfullMap& map = gpGame->worldMap;
    for (int i = 0; i < 48; ++i) {
        int id = read(WanderingTroops,i)-1;
        if (id < 0)
            continue;
        if (id >= map.Objects.size()) {
            store(WanderingTroops,i,0);
            continue;
        }
        CObject& object = map.Objects[id];
        type_point p(object.x,object.y,object.z);
        NewmapCell* cell = gpGame->get_cell(p);
        if (cell->object_type_index != id || cell->type != MONSTER || !cell->monster_info.qty) {
            store(WanderingTroops,i,0);
            continue;
        }
        type_point valid[8];
        int n = 0;
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                type_point pos(p.x+dx,p.y+dy,p.z);
                if (pos.x < 0 || pos.x >= MAP_WIDTH || pos.y < 0 || pos.y >= MAP_HEIGHT)
                    continue;
                if (openGround(*gpGame->get_cell(pos)) && !read(NightEvents,tile(pos)*8))
                    valid[n++] = pos;
            }
        if (n)
            moveMonster(id,cell->extraInfo,valid[Random(0,n-1)]);
    }
}

void claimBanner(hero* who, NewmapCell* cell, bool victory)
{
    int id = cell->object_type_index;
    if (!weekly() || id < 0 || !read(WanderingTroops,id+48))
        return;
    store(WanderingTroops,id+48,0);
    if (victory)
        who->GiveArtifact(eArtifactWarlordsBanner,false,true);
}

static bool predict(hero* who, int kind, const char* name, int guild = 0, int faction = -1, int distance = 0)
{
    if (!who || !who->SSLevel[eSecSkillMysticism] || !handles(onDivination))
        return false;
    Divination e = {kind,who->SSLevel[eSecSkillMysticism],guild,faction,who->mana};
    strncpy(e.name,name,sizeof(e.name)-1);
    e.dist2 = distance;
    e.radius = who->GetVisibility();
    e.level = who->Level;
    DivinationResult r = {0};
    if (!emit(e,r) || !r.allow || r.mana > who->mana)
        return false;
    if (r.prompt[0]) {
        NormalDialog(r.prompt,NORMAL_DIALOG_YESNO,-1,-1,-1,0,-1,0,-1,0,-1,0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return false;
    }
    who->mana -= r.mana;
    if (r.movement)
        who->currMobility = 0;
    return true;
}

static void page(std::string& list)
{
    if (list.size())
        NormalDialog(list.c_str(),NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
    list = "";
}

static void line(std::string& list, const char* name)
{
    if (!name || !name[0])
        return;
    if (list.size()+strlen(name)+1 > 480)
        page(list);
    list += name;
    list += "\n";
}

bool divineGuild(town& city)
{
    if (!handles(onDivination) || city.playerOwner != gpGame->GetLocalPlayerGamePos())
        return false;
    hero* who = gpGame->GetHero(city.occupyingHero >= 0 ? city.occupyingHero : city.garrisonHero);
    if (!predict(who,0,city.cName.c_str(),city.mageLevel,city.townType))
        return false;
    std::string list;
    for (int level = 0; level < 5; ++level) {
        char label[32];
        sprintf(label,"{Level %d}",level+1);
        bool heading = true;
        for (int j = 0; j < 5-level+(city.townType == eTownTower); ++j) {
            int spell = city.townSpells[level][j];
            if (unsigned(spell) >= kNumSpells || !akSpellTraits[spell].m_name)
                continue;
            if (heading) {
                line(list,label);
                heading = false;
            }
            line(list,akSpellTraits[spell].m_name);
        }
    }
    page(list);
    return true;
}

bool divineHero(hero* who, int target)
{
    if (!handles(onDivination) || !who || unsigned(target) >= kNumHeroes ||
        who->playerOwner != gpGame->GetLocalPlayerGamePos())
        return false;
    hero* enemy = gpGame->GetHero(target);
    if (!enemy || unsigned(enemy->playerOwner) >= kNumPlayers || enemy->mapZ != who->mapZ ||
            gpGame->OnSameTeam(enemy->playerOwner,who->playerOwner))
        return false;
    int x = who->mapX-enemy->mapX, y = who->mapY-enemy->mapY;
    if (!predict(who,1,enemy->name,0,-1,x*x+y*y))
        return false;
    // Inspect from the current hero's perspective. No equipment or
    // troop controls are exposed for another player's hero.
    char row[320];
    sprintf(row,"{%s}\nLevel %d   Experience %d\nAttack %d   Defense %d   Power %d   Knowledge %d\nMana %d/%d   Luck %d   Morale %d",
        enemy->name,enemy->Level,enemy->experience,enemy->GetPrimarySkill(0),enemy->GetPrimarySkill(1),
        enemy->GetPrimarySkill(2),enemy->GetPrimarySkill(3),enemy->mana,enemy->GetMaxMana(),
        enemy->GetLuck(NULL,false,true),enemy->GetMorale(NULL,false,true));
    std::string list;
    line(list,row);
    line(list,"{Army}");
    for (int i = 0; i < 7; ++i) {
        int unit = enemy->heroArmy.armies[i], count = enemy->heroArmy.numTroops[i];
        if (unitAvailable(unit) && count > 0) {
            sprintf(row,"%d %.240s",count,GetArmyName(unit,count));
            line(list,row);
        }
    }
    line(list,"{Skills}");
    for (i = 0; i < kNumSecSkills; ++i)
        if (enemy->SSLevel[i]) {
            sprintf(row,"%.240s %d",akSSkillTraits[i].m_name,enemy->SSLevel[i]);
            line(list,row);
        }
    line(list,"{Equipment}");
    for (i = 0; i < kNumArtifactSlots; ++i) {
        int id = enemy->get_artifact(TArtifactSlot(i)).type;
        if (unsigned(id) < kNumArtifactTypes)
            line(list,akArtifactTraits[id].m_name);
    }
    line(list,"{Spells}");
    for (i = 0; i < kNumSpells; ++i)
        if (enemy->SpellIsAvailable(i))
            line(list,akSpellTraits[i].m_name);
    page(list);
    return true;
}

void revealWeek(int player)
{
    if (!weekly() || !handles(onDivination) || !gpGame->IsLocalHuman(player))
        return;
    int week = (gpGame->get_current_turn()-1)/7+1;
    if (read(WeekSchedule,PlayerLastWeek+player) == week)
        return;
    store(WeekSchedule,PlayerLastWeek+player,week);
    WeekEffectResult r = {0};
    if (!describe(read(WeekSchedule,Next),read(WeekSchedule,Predicted),week+1,r))
        return;
    for (int i = 0; i < kNumHeroes; ++i) {
        hero* who = gpGame->GetHero(i);
        if (who->id == i && who->playerOwner == player && predict(who,2,"")) {
            char text[256];
            sprintf(text,"%s predicts the next week.\n%s",who->name,r.forecast);
            NormalDialog(text,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
            return;
        }
    }
}

void recoverMystics()
{
    if (!handles(onMysticism))
        return;
    for (int i = 0; i < kNumHeroes; ++i) {
        hero* who = gpGame->GetHero(i);
        if (unsigned(who->playerOwner) >= kNumPlayers || who->id != i || !who->SSLevel[eSecSkillMysticism])
            continue;
        const THeroSpecificAbility& ability = akHeroSpecificAbilities[i];
        Mysticism e = {who->SSLevel[eSecSkillMysticism],who->Level,who->mana,who->GetMaxMana(),
            ability.m_type == eHeroAbilitySecondarySkill && ability.m_subject == eSecSkillMysticism,
            gpGame->IsHuman(who->playerOwner)};
        MysticismResult r = {who->mana};
        if (emit(e,r) && r.mana >= 0 && r.mana <= SHRT_MAX)
            who->mana = short(r.mana);
    }
}
} // namespace Era
