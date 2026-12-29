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
#include "era_officers.h"
#include "era_neutral.h"
#include "era_charter.h"
#include "era_specialist.h"
#include "era_creatures.h"
#include "era_commanders.h"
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

static int faction(const hero* who)
{
    return unsigned(who->hero_class) < kNumHeroClasses ? who->hero_class/2 : 0;
}

static bool rules(const hero* who, CommanderRulesResult& r)
{
    if (!handles(onCommanderLevel) || !who || unsigned(who->id) >= kNumHeroes ||
        !unitAvailable(eCreatureCommanderAttacker))
        return false;
    CommanderRules e = {who->id,faction(who)};
    memset(&r,0,sizeof(r));
    r.limit = 4;
    return emit(e,r);
}

bool commanderStones()
{
    CommanderRules e = {0};
    CommanderRulesResult r = {0};
    r.limit = 4;
    return handles(onCommanderLevel) && unitAvailable(eCreatureCommanderAttacker) &&
        emit(e,r) && r.enhanced;
}

void resetCommander(int heroId)
{
    forgetOfficer(heroId);
    for (int i = 0; i < 24; ++i)
        store(CommanderState,heroId*32+i,0);
}

void saveCommander(int heroId, const Commander& c)
{
    if (!c.status)
        forgetOfficer(heroId);
    int key = heroId*32;
    store(CommanderState,key,c.status+1);
    store(CommanderState,key+1,c.faction);
    store(CommanderState,key+2,c.level);
    store(CommanderState,key+3,c.experience);
    store(CommanderState,key+4,c.abilities);
    store(CommanderState,key+5,c.lessons);
    for (int i = 0; i < 6; ++i) {
        store(CommanderState,key+6+i,c.skills[i]);
        store(CommanderState,key+12+i,c.equipment[i]+1);
        store(CommanderState,key+18+i,c.battles[i]);
    }
}

static void empty(Commander& c, int type)
{
    memset(&c,0,sizeof(c));
    c.faction = type;
    for (int i = 0; i < 6; ++i)
        c.equipment[i] = -1;
}

static bool readCommander(hero* who, const CommanderRulesResult& config, Commander& c)
{
    int key = who->id*32;
    int status = read(CommanderState,key);
    if (!status) {
        empty(c,faction(who));
        if (config.starts) {
            CommanderVisit e = {0};
            e.npc = c;
            e.faction = c.faction;
            e.hero = who->id;
            e.enhanced = config.enhanced;
            e.limit = config.limit;
            e.choice = e.town = e.skill = -1;
            CommanderVisitResult r = {{0}};
            r.npc = c;
            if (!emit(e,r))
                return false;
            c = r.npc;
        }
        saveCommander(who->id,c);
        return true;
    }
    c.status = status-1;
    c.faction = read(CommanderState,key+1);
    c.level = read(CommanderState,key+2);
    c.experience = read(CommanderState,key+3);
    c.abilities = read(CommanderState,key+4);
    c.lessons = read(CommanderState,key+5);
    for (int i = 0; i < 6; ++i) {
        c.skills[i] = read(CommanderState,key+6+i);
        c.equipment[i] = read(CommanderState,key+12+i)-1;
        c.battles[i] = read(CommanderState,key+18+i);
        if (unsigned(c.skills[i]) > 5 || c.equipment[i] < -1 ||
            (c.equipment[i] >= 0 && (c.equipment[i] < 146 || c.equipment[i] > 155)) ||
            unsigned(c.battles[i]) > 10000)
            return false;
    }
    return unsigned(c.status) <= 2 && unsigned(c.faction) < kNumTownTypes &&
        unsigned(c.level) <= 74 && c.experience >= 0 && unsigned(c.abilities) <= 32767;
}

bool commanderState(hero* who, Commander& c)
{
    CommanderRulesResult config;
    return rules(who,config) && readCommander(who,config,c);
}

static void notice(const char* text, int type)
{
    NormalDialog(text,NORMAL_DIALOG_DEFAULT,-1,-1,RES_MONSTER,eCreatureCommanderAttacker+type,-1,0,-1,0,-1,0);
}

static int chooseClass(const char* prompt)
{
    const char* options[8];
    int first = 0;
    for (;;) {
        int n = 0;
        for (int i = first; i < first+7 && i < kNumTownTypes; ++i)
            options[n++] = akCreatureTypeTraits[eCreatureCommanderAttacker+i].m_name;
        if (first)
            options[n++] = "Standard";
        options[n++] = first ? "Back" : "More";
        int choice = choose(prompt,options,n);
        if (choice < 0)
            return -1;
        if (choice < n-1)
            return first+choice;
        first = first ? 0 : 7;
    }
}

bool commanderVisit(hero* who, CommanderSite place, town* city, int value, bool human)
{
    CommanderRulesResult config;
    CommanderVisit e = {0};
    if (!rules(who,config) || unsigned(who->playerOwner) >= kNumPlayers ||
        (city && city->playerOwner != who->playerOwner) || !readCommander(who,config,e.npc))
        return false;
    if (place == RecruitInTown && e.npc.status == 1)
        return false;
    e.kind = place;
    e.faction = faction(who);
    e.hero = who->id;
    e.town = city ? city->townType : -1;
    e.mage = city ? city->mageLevel : 0;
    e.limit = config.limit;
    e.enhanced = config.enhanced;
    e.select = config.choose;
    e.human = human;
    e.skill = place == WitchLesson ? value : -1;
    e.alive = place == BattleReturn && value > 0;
    e.stone = place == PowerStone ? value : 0;
    e.choice = -1;
    if (place == PowerStone || place == Sanctuary)
        e.roll = roll16();
    playerData& p = gpGame->player[who->playerOwner];
    for (int i = 0; i < NUM_RESOURCES; ++i)
        e.funds[i] = p.resources[i];
    CommanderVisitResult r = {{0}};
    r.npc = e.npc;
    if (!emit(e,r))
        return false;
    if (r.action == 2) {
        if (!human || (e.choice = chooseClass(r.prompt)) < 0)
            return false;
        memset(&r,0,sizeof(r));
        r.npc = e.npc;
        if (!emit(e,r))
            return false;
    }
    if (r.action == 0) {
        if (human && r.notice[0])
            notice(r.notice,e.npc.faction);
        return false;
    }
    if (r.action == 1) {
        if (human) {
            NormalDialog(r.prompt,NORMAL_DIALOG_YESNO,-1,-1,RES_MONSTER,eCreatureCommanderAttacker+r.npc.faction,
                         r.amount ? r.payment : -1,r.amount,-1,0,-1,0);
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                return false;
        }
        if (p.resources[r.payment] < r.amount) {
            if (human)
                notice("You do not have enough resources.",e.npc.faction);
            return false;
        }
        p.resources[r.payment] -= r.amount;
    } else if (r.action != 3)
        return false;
    saveCommander(who->id,r.npc);
    if (place==RecruitInTown && e.npc.status==0 && veteranStart())
        commanderXP(who,5000,human);
    if (human && r.notice[0])
        notice(r.notice,r.npc.faction);
    return true;
}

void commanderHint(char* buffer, const char* separator, int skill)
{
    if (!handles(onCommanderHint) || !unitAvailable(eCreatureCommanderAttacker) || unsigned(skill)>=kNumSecSkills)
        return;
    CommanderHint e = {skill};
    CommanderHintResult r = {0};
    if (emit(e,r) && r.text[0] && strlen(buffer)+strlen(separator)+strlen(r.text)<250) {
        strcat(buffer,separator);
        strcat(buffer,r.text);
    }
}

void commanderXP(hero* who, int amount, bool interactive)
{
    CommanderRulesResult config;
    CommanderLevel e = {{0}};
    if (amount <= 0 || !rules(who,config) || who->playerOwner < 0 ||
        gpGame->GetHero(who->id) != who || !readCommander(who,config,e.npc) || e.npc.status != 1)
        return;
    e.earned = amount;
    e.limit = config.limit;
    e.archetype = who->hero_class;
    e.human = interactive && gpGame->IsLocalHuman(who->playerOwner);
    for (int i = 0; i < 75; ++i) {
        e.choice = -1;
        e.roll = roll16();
        CommanderLevelResult r = {{0}};
        r.npc = e.npc;
        if (!emit(e,r))
            return;
        if (e.human && r.prompt[0]) {
            const char* options[8];
            int n = 0;
            while (n < 8 && r.options[n][0]) {
                options[n] = r.options[n];
                ++n;
            }
            if (!n)
                return;
            e.choice = choose(r.prompt,options,n);
            if (e.choice < 0)
                e.choice = 0;
            memset(&r,0,sizeof(r));
            r.npc = e.npc;
            if (!emit(e,r))
                return;
        }
        saveCommander(who->id,r.npc);
        if (!r.remaining)
            return;
        e.earned = 0;
        e.npc = r.npc;
    }
}

bool commanderStats(hero* who, CommanderStatsResult& r, bool deploy)
{
    CommanderRulesResult config;
    CommanderStats e = {{0}};
    if (!rules(who,config) || !readCommander(who,config,e.npc) || !e.npc.status)
        return false;
    e.enhanced = config.enhanced;
    e.npc.abilities |= commandAbility(*who);
    e.heroAttack = who->GetPrimarySkill(ePriSkillAttack);
    e.heroDefense = who->GetPrimarySkill(ePriSkillDefense);
    e.roll = e.npc.faction==8 ? roll16() : 0;
    memset(&r,0,sizeof(r));
    r.spell = r.additional = -1;
    if (!emit(e,r))
        return false;
    officerTraits(who,e.npc,r,deploy);
    return r.hp > 0 && r.speed > 0 && r.low <= r.high;
}

static bool equipCommander(hero* who, Commander& c)
{
    int slot;
    for (slot = 0; slot < 6 && c.equipment[slot] >= 0; ++slot) {}
    if (slot == 6)
        return false;
    int items[HERO_BACKPACK_CAPACITY], n = 0;
    int i;
    for (i = 0; i < HERO_BACKPACK_CAPACITY; ++i) {
        int id = who->get_backpack(i).type;
        if (id >= 146 && id <= 155)
            items[n++] = i;
    }
    if (!n)
        return false;
    int offset = 0;
    for (;;) {
        const char* options[8];
        int page = n-offset > 8 ? 7 : n-offset;
        for (i = 0; i < page; ++i)
            options[i] = akArtifactTraits[who->get_backpack(items[offset+i]).type].m_name;
        if (n-offset > 8)
            options[page] = "More";
        int choice = choose("Equip which artifact?",options,n-offset > 8 ? 8 : page);
        if (choice < 0)
            return false;
        if (choice < page) {
            int index = items[offset+choice];
            c.equipment[slot] = who->get_backpack(index).type;
            c.battles[slot] = 0;
            who->remove_backpack_artifact(short(index));
            return true;
        }
        offset += page;
    }
}

bool commanderPanel(hero* who)
{
    Commander c;
    if (!commanderState(who,c))
        return false;
    if (!c.status) {
        notice("Hire a Commander by visiting a town you own.",c.faction);
        return true;
    }
    CommanderStatsResult stats;
    if (!commanderStats(who,stats))
        return false;
    const char* commands[8];
    int index[6], n = 0;
    for (int i = 0; i < 6; ++i)
        if (c.equipment[i] >= 0) {
            commands[n] = akArtifactTraits[c.equipment[i]].m_name;
            index[n++] = i;
        }
    commands[n] = "Equip from backpack";
    commands[n+1] = "Dismiss";
    char info[760];
    sprintf(info,"%s%s\nSelect equipped gear to remove it.",stats.description,
            c.status==2 ? "\nFallen. Visit a town or sanctuary." : "");
    int action = choose(info,commands,n+2);
    if (action < 0)
        return true;
    if (action < n) {
        if (who->add_to_backpack(type_artifact(TArtifact(c.equipment[index[action]])),-1)) {
            c.equipment[index[action]] = -1;
            c.battles[index[action]] = 0;
        }
    } else if (action == n) {
        if (!equipCommander(who,c))
            notice("Free a Commander slot and put a Commander artifact in the backpack first.",c.faction);
    } else {
        if (n) {
            notice("Remove all equipment before dismissal.",c.faction);
            return true;
        }
        NormalDialog("Dismiss this Commander and lose all training?",NORMAL_DIALOG_YESNO,
                     -1,-1,-1,0,-1,0,-1,0,-1,0);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
            empty(c,faction(who));
    }
    saveCommander(who->id,c);
    return true;
}
}

namespace Era {

// Keep the position and identity together. AddArmy can recycle a dead
// summoned stack's slot, including between the attack and DoVictory.
struct BattleCommander {
    hero* owner;
    army* unit;
    int type;
    int level;
    bool enhanced;
    CommanderStatsResult stats;
};

static BattleCommander s_officers[2];

static const BattleCommander* officer(const army* actor)
{
    if (!actor || unsigned(actor->group) >= 2)
        return NULL;
    const BattleCommander& o = s_officers[actor->group];
    return o.unit == actor && actor->armyType == o.type ? &o : NULL;
}

army* placeCompanion(combatManager& battle, int side, int type)
{
    if (!unitAvailable(type) || battle.numArmies[side] >= combatManager::MAX_COMBAT_ARMIES)
        return NULL;
    // Search from the middle row toward the top and bottom corners.
    bool wide = (akCreatureTypeTraits[type].attributes & creatureDoubleWide) != 0;
    for (int col = wide ? 2 : 1; col <= 4; ++col)
        for (int i = 0; i < 11; ++i) {
            int row = i%2 ? 5-(i+1)/2 : 5+i/2;
            int hex = row*17 + (side ? 16-col : col);
            if (battle.cell[hex].HasArmy() || battle.HexIsBlocked(hex))
                continue;
            int second = hex + (side ? -1 : 1);
            if (wide && (battle.cell[second].HasArmy() || battle.HexIsBlocked(second)))
                continue;
            return battle.AddArmy(ECombatSide(side),TCreatureType(type),1,hex,creatureSummoned,0);
        }
    return NULL;
}

void putCommanders(combatManager& battle)
{
    beginOfficers();
    memset(s_officers,0,sizeof(s_officers));
    if (!handles(onCommanderLevel))
        return;
    for (int side = 0; side < 2; ++side) {
        hero* who = battle.Heroes[side];
        CommanderRulesResult config;
        Commander c;
        BattleCommander& o = s_officers[side];
        if (!rules(who,config) || gpGame->GetHero(who->id) != who ||
            unsigned(who->playerOwner) >= kNumPlayers || !readCommander(who,config,c) ||
            c.status != 1 || !commanderStats(who,o.stats,true))
            continue;
        o.type = eCreatureCommanderAttacker + side*kNumTownTypes + c.faction;
        army* a = placeCompanion(battle,side,o.type);
        if (!a)
            continue;
        o.owner = who;
        o.unit = a;
        o.level = c.level;
        o.enhanced = config.enhanced != 0;
        const CommanderStatsResult& s = o.stats;
        TCreatureTypeTraits& t = a->sMonInfo;
        const TCreatureTypeTraits& base = akCreatureTypeTraits[o.type];
        t.attackSkill += s.attack-base.attackSkill;
        t.defenseSkill += s.defense-base.defenseSkill;
        t.hitPoints = a->origHitPoints = s.hp;
        t.speed = a->origSpeed = s.speed;
        t.damageLowBound = s.low;
        t.damageHighBound = s.high;
        t.m_numSpells = s.casts;
        t.attributes &= ~(creatureAlive|creatureUndead|creatureShootingArmy|creatureFlyingArmy);
        t.attributes |= s.undead ? creatureUndead : creatureAlive;
        if (s.ranged) {
            t.attributes |= creatureShootingArmy | creatureNoMeleePenalty;
            t.numShots = 24;
        }
        if (s.flight) t.attributes |= creatureFlyingArmy;
        if (s.freeAttack) t.attributes |= creatureFreeAttack;
        if (s.adjacent) t.attributes |= creatureMultiHeaded;
        if (s.breath) t.attributes |= creatureHasExtendedAttack;
        if (s.twice) t.attributes |= creatureTwoAttacks;
        joinOfficer(a,who);
        commanderRound(*a);
    }
}

// Bank officers have no hero or permanent training record.
void guardOfficer(army& actor,int week,int flags)
{
    BattleCommander& o=s_officers[actor.group];
    if (o.unit)
        return;
    o.unit=&actor;
    o.type=actor.armyType;
    o.level=week<1 ? 1 : week;
    CommanderStatsResult& s=o.stats;
    s.spell=-1;
    s.halveDefense=flags&1;
    s.fear=flags&2;
    s.unlimited=flags&32;
    s.shield=flags&128;
    s.block=flags&256 ? 30 : 0;
    s.paralyze=flags&1024 ? 50 : 0;
    s.regeneration=flags&2048;
    s.deathStare=flags&4096;
    s.charge=flags&8192;
    s.resistance=5+week*2;
    TCreatureTypeTraits& t=actor.sMonInfo;
    if (flags&4)
        t.damageLowBound=t.damageHighBound;
    if (flags&8)
        t.attributes|=creatureFreeAttack;
    if (flags&16) {
        t.attributes|=creatureShootingArmy|creatureNoMeleePenalty;
        t.numShots=24;
    }
    if (flags&64)
        t.attributes|=creatureMultiHeaded;
    if (flags&512)
        t.attributes|=creatureTwoAttacks;
    if (flags&16384)
        t.attributes|=creatureFlyingArmy;
    commanderRound(actor);
}

void finishCommanders(combatManager& battle)
{
    for (int side = 0; side < 2; ++side) {
        BattleCommander& o = s_officers[side];
        if (o.unit && o.owner && battle.Heroes[side] == o.owner) {
            int alive = officer(o.unit) && o.unit->numTroops > 0;
            commanderVisit(o.owner,BattleReturn,NULL,alive,false);
        }
        finishOfficer(o.owner,side);
    }
    memset(s_officers,0,sizeof(s_officers));
}

void commanderRound(army& actor)
{
    const BattleCommander* o = officer(&actor);
    if (!o)
        return;
    if (o->enhanced && o->stats.spell >= eSpellSummonFireElemental && actor.sMonInfo.m_numSpells)
        s_officers[actor.group].stats.spell = SRandom(eSpellSummonFireElemental,eSpellSummonAirElemental);
    if (o->stats.unlimited)
        actor.retaliationCount = 1000;
    if (o->stats.shield) {
        SpellID spell = o->enhanced ? eSpellBacklash : eSpellFireShield;
        if (!actor.get_spell_time(spell))
            actor.SetSpellInfluence(spell,1000,eMasteryExpert,NULL);
    }
}

int commanderSpell(const army& actor)
{
    const BattleCommander* o = officer(&actor);
    return o && actor.sMonInfo.m_numSpells > 0 ? o->stats.spell : -1;
}

bool commanderCanCast(const army& actor, int hex)
{
    int id = commanderSpell(actor);
    int side = actor.get_controlling_side();
    combatManager& battle = *gpCombatManager;
    if (id < 0 || !battle.can_cast_spells(ECombatSide(side),false))
        return false;
    if (id >= eSpellSummonFireElemental)
        return battle.AbleToSummonElemental(SpellID(id),side);
    return combatManager::ValidHex(hex) && battle.ValidSpellTarget(SpellID(id),eMasteryAdvanced,
        hex,side,true,combatManager::eCasterCreature);
}

bool commanderCast(army& actor, int hex)
{
    const BattleCommander* o = officer(&actor);
    if (!o)
        return false;
    if (!commanderCanCast(actor,hex))
        return true;
    const CommanderStatsResult& s = o->stats;
    combatManager& battle = *gpCombatManager;
    int side = actor.get_controlling_side();
    TCreatureType previous = battle.SummonedElemental[side];
    --actor.sMonInfo.m_numSpells;
    if (!officerCast(actor,hex,s.spell,s.power))
        battle.CastSpell(SpellID(s.spell),s.spell >= eSpellSummonFireElemental ? 0 : hex,
                         combatManager::eCasterCreature,-1,eMasteryAdvanced,s.power);
    if (o->enhanced && s.spell >= eSpellSummonFireElemental)
        battle.SummonedElemental[side] = previous;
    if (s.additional >= 0 && combatManager::ValidHex(hex) &&
        battle.ValidSpellTarget(SpellID(s.additional),eMasteryAdvanced,hex,side,true,combatManager::eCasterCreature))
        battle.CastSpell(SpellID(s.additional),hex,combatManager::eCasterCreature,-1,eMasteryAdvanced,s.power);
    return true;
}

bool commanderAI(army* actor)
{
    if (!actor)
        return false;
    int id = commanderSpell(*actor);
    if (id < 0)
        return false;
    if (id >= eSpellSummonFireElemental)
        return commanderCanCast(*actor,0) && commanderCast(*actor,0);
    combatManager& b = *gpCombatManager;
    int side = actor->get_controlling_side();
    if (officerHostile(actor))
        side=1-side;
    int best = 0, hex = -1;
    for (int i = 0; i < b.numArmies[side]; ++i) {
        army& a = b.Armies[side][i];
        if (a.numTroops < 1 || a.get_spell_time(SpellID(id)) ||
            (id == eSpellCure && !a.residualDamage) || !commanderCanCast(*actor,a.gridIndex))
            continue;
        int value = a.sMonInfo.baseFightValue;
        if (value > best) {
            best = value;
            hex = a.gridIndex;
        }
    }
    return hex >= 0 && commanderCast(*actor,hex);
}

int commanderDefense(const army* attacker, int defense)
{
    const BattleCommander* o = officer(attacker);
    return o && o->stats.halveDefense ? defense/2 : defense;
}

bool commanderCharge(const army* attacker)
{
    const BattleCommander* o = officer(attacker);
    return o && o->stats.charge;
}

bool commanderBlock(const army* recipient)
{
    const BattleCommander* o = officer(recipient);
    return o && o->stats.block && SRandom(1,100) <= o->stats.block;
}

bool commanderResist(const army* recipient)
{
    const BattleCommander* o = officer(recipient);
    return o && o->stats.resistance && SRandom(1,100) <= o->stats.resistance;
}

bool commanderFear(const army* enemy)
{
    if (!enemy || unsigned(enemy->group) >= 2 || !enemy->Is(creatureAlive) ||
        enemy->Is(creatureDone) || enemy->Is(creatureImmuneToMindSpells))
        return false;
    if (officerFear(enemy))
        return true;
    const BattleCommander& o = s_officers[1-enemy->group];
    return o.unit && o.stats.fear && officer(o.unit) && o.unit->numTroops > 0 && SRandom(1,100) <= 10;
}

void commanderHit(army* attacker, army* target)
{
    const BattleCommander* o = officer(attacker);
    if (!o || !target || target->numTroops < 1 || target->Is(creatureSiegeWeapon))
        return;
    if (o->stats.paralyze && SRandom(1,100) <= o->stats.paralyze) {
        target->SetSpellInfluence(eSpellParalyze,3,eMasteryNone,NULL);
        return;
    }
    if (!o->stats.deathStare || !target->Is(creatureAlive))
        return;
    if (o->enhanced) {
        if (SRandom(1,100) <= 50)
            target->SetSpellInfluence(eSpellPoison,target->get_spell_time(eSpellPoison)+1,eMasteryNone,NULL);
    } else {
        int tier = target->sMonInfo.level < 0 ? 1 : target->sMonInfo.level+1;
        int kills = (o->level+1)/tier;
        if (kills > target->numTroops)
            kills = target->numTroops;
        if (kills && target->sMonInfo.hitPoints <= INT_MAX/kills)
            target->Damage(kills*target->sMonInfo.hitPoints-target->residualDamage);
    }
}

int commanderRegen(const army* actor)
{
    const BattleCommander* o = officer(actor);
    return max(officerRegen(actor),o && o->stats.regeneration ? 50 : 0);
}

int commanderRetals(const army* actor)
{
    const BattleCommander* o = officer(actor);
    return o && o->stats.unlimited ? 999 : 0;
}

} // namespace Era
