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
#include "era_skills.h"
#include "era_creatures.h"
#include "era_ranks.h"
#include "era_night.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "path.h"
#include "advmgr.h"
#include "inputmgr.h"
#include "message.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

// Store the terms of an encounter, so returning with enough money or
// loading a save never rerolls the price, the guards or the lesson.
static void eraseNight(int key)
{
    for (int i = 0; i < 7; ++i)
        store(NightEvents, key+i, 0);
}

static bool inside(const type_point& point)
{
    return point.x >= 0 && point.x < MAP_WIDTH && point.y >= 0 && point.y < MAP_HEIGHT &&
        point.z >= 0 && point.z < gpGame->GetNumMapLevels();
}

static bool freeLand(const type_point& point)
{
    if (!inside(point))
        return false;
    const NewmapCell& c = *gpGame->get_cell(point);
    return c.GroundSet < eTerrainWater && c.Passable && !c.IsBlocked && !c.is_trigger && c.type == NOTHING;
}

bool plantNight(const type_point& point, const NightSite& s)
{
    if (!freeLand(point))
        return false;
    int k = tile(point)*8;
    store(NightEvents, k, s.kind+1);
    store(NightEvents, k+1, s.resource);
    store(NightEvents, k+2, s.quantity);
    store(NightEvents, k+3, s.unit);
    store(NightEvents, k+4, s.other);
    store(NightEvents, k+5, s.subtype);
    store(NightEvents, k+6, s.variant);
    return true;
}

static int forSale()
{
    int pool[kNumArtifacts], n = 0;
    for (int id = 7; id < kNumArtifacts; ++id) {
        const TArtifactTraits& t = akArtifactTraits[id];
        if ((t.m_class == ArtifactClassTreasure || t.m_class == ArtifactClassMinor) &&
            t.m_cost > 0 && !t.m_disabled && !gpGame->reservedArtifactInfo[id])
            pool[n++] = id;
    }
    return n ? pool[Random(0, n-1)] : -1;
}

static void scatter(int attempts)
{
    NightSeed e = {gpGame->get_current_turn()};
    for (int town = 0; town < kNumTownTypes; ++town)
        for (int i = 0; i < 14; ++i) {
            int type = gDwellingType[town][i % 7 + (i >= 7 ? kNumCreatureTypesPerTown : 0)];
            e.troops[14*town+i] = unitAvailable(type) ? type : -1;
        }
    for (int attempt = 0; attempt < attempts; ++attempt) {
        type_point point(Random(0, MAP_WIDTH-1), Random(0, MAP_HEIGHT-1), Random(0, gpGame->GetNumMapLevels()-1));
        if (!freeLand(point))
            continue;
        for (int j = 0; j < 9; ++j)
            e.draw[j] = Random(0, 32767);
        e.artifact = forSale();
        e.rarity = e.artifact >= 0 ? akArtifactTraits[e.artifact].m_class : 0;
        NightSeedResult r = {0};
        if (emit(e, r) && r.place)
            plantNight(point, r.site);
    }
}

void seedNights()
{
    if (!handles(onNightPatrol))
        return;
    NightPatrol e = {MAP_WIDTH * MAP_HEIGHT * gpGame->GetNumMapLevels()};
    NightPatrolResult r = {0};
    if (emit(e, r))
        scatter(r.attempts < e.squares ? r.attempts : e.squares);
}

void readCompany(Company& row, hero* owner, int slot)
{
    armyGroup& group = owner->heroArmy;
    row.unit = group.armies[slot];
    if (!unitAvailable(row.unit) || group.numTroops[slot] < 1) {
        row.unit = -1;
        return;
    }
    const TCreatureTypeTraits& t = akCreatureTypeTraits[row.unit];
    row.level = t.level;
    row.count = group.numTroops[slot];
    row.fight = t.baseFightValue;
    row.hp = t.hitPoints;
    row.price = t.cost[GOLD];
    row.experience = training(group, slot, false, row.maximum);
    row.living = (t.attributes & creatureAlive) != 0;
    row.shooter = (t.attributes & creatureShootingArmy) != 0;
    row.flyer = (t.attributes & creatureFlyingArmy) != 0;
    row.undead = (t.attributes & creatureUndead) != 0;
}

static int saleSlot(hero& who)
{
    int available[HERO_BACKPACK_CAPACITY], n = 0;
    for (int i = 0; i < HERO_BACKPACK_CAPACITY; ++i) {
        int id = who.get_backpack(i).type;
        if (id < 7 || id > 108)
            continue;
        int j = 0;
        while (j < n && who.get_backpack(available[j]).type != id) ++j;
        if (j == n)
            available[n++] = i;
    }
    return n ? available[Random(0, n-1)] : -1;
}

static bool usingSlot(hero& who, int id)
{
    if (who.IsWieldingArtifact(TArtifact(id)))
        return true;
    int i;
    for (i = 0; i < HERO_BACKPACK_CAPACITY; ++i)
        if (who.get_backpack(i).type == id)
            return true;
    const TArtifactTraits& t = akArtifactTraits[id];
    for (i = 0; i < kNumArtifactSlots; ++i)
        if (t.getAllowableSlots()[i] && who.get_artifact(TArtifactSlot(i)).type == eArtifactNone)
            return false;
    return true;
}

static int assassins(int heroId)
{
    int n = read(AssassinsHired, heroId);
    return n < -1000000 || n > 1000000 ? 0 : n;
}

static void enlist(int heroId, int count)
{
    int n = assassins(heroId);
    count += abs(n);
    if (count > 1000000)
        count = 1000000;
    store(AssassinsHired, heroId, n < 0 ? -count : count);
}

static bool acceptable(const NightEncounter& e, const NightEncounterResult& r)
{
    if (r.spendMana > e.mana || (r.sell && e.offer < 0) ||
        (r.guards >= 0 && (!unitAvailable(r.guards) || !r.count)) ||
        (r.ally >= 0 && (!unitAvailable(r.ally) || !r.aided)) ||
        (r.exchange >= 0 && (!unitAvailable(r.exchange) || r.slot < 0 || !r.amount)) ||
        (r.train && (r.slot < 0 || !e.troops[r.slot].maximum)) ||
        (r.buy >= 0 && (r.buy >= kNumArtifacts || akArtifactTraits[r.buy].m_disabled ||
         !akArtifactTraits[r.buy].m_name || gpGame->reservedArtifactInfo[r.buy])))
        return false;
    for (int i = 0; i < 8; ++i)
        if (e.funds[i] < r.take[i] || e.funds[i]-r.take[i] > INT_MAX-r.give[i])
            return false;
    return true;
}

static bool ask(hero& who, const NightEncounter& e, const NightEncounterResult& r)
{
    static const char* names[] = {"Hidden stash", "Merchant", "Instructor", "Mentor", "Fading ghost",
        "Necromancer", "Hoarder", "Conflict", "Assassins"};
    static const char* skills[] = {"Attack", "Defense", "Power", "Knowledge"};
    std::string text = format_string("{%s - %s}\n\n", who.name, names[e.site.kind]);
    if (r.guards >= 0)
        text += format_string("Fight %d %s\n", r.count, GetArmyName(TCreatureType(r.guards), r.count));
    if (r.ally >= 0)
        text += format_string("Protect %d %s\n", r.aided, GetArmyName(TCreatureType(r.ally), r.aided));
    if (r.sell || r.buy >= 0)
        text += format_string("%s %s\n", r.sell ? "Sell" : "Buy", akArtifactTraits[r.sell ? e.offer : r.buy].m_name);
    if (r.hire)
        text += format_string("Hire %d Assassins\n", r.hire);
    if (r.train)
        text += format_string("Maximize the experience of your %s\n", GetArmyName(TCreatureType(e.troops[r.slot].unit)));
    if (r.exchange >= 0)
        text += format_string("Exchange %d %s for %d %s\n", e.troops[r.slot].count,
            GetArmyName(TCreatureType(e.troops[r.slot].unit)), r.amount, GetArmyName(TCreatureType(r.exchange), r.amount));
    if (r.primary >= 0)
        text += format_string("%s +%d\n", skills[r.primary], r.points);
    if (r.spendMovement || r.spendMana)
        text += format_string("Movement -%d, spell points -%d\n", r.spendMovement, r.spendMana);
    for (int i = 0; i < 8; ++i)
        if (r.take[i] != r.give[i])
            text += format_string("%s %+d\n", i == 7 ? "Mithril" : gResourceNames[i], r.give[i]-r.take[i]);
    text += "\n";
    text += r.question;
    NormalDialog(text.c_str(), NORMAL_DIALOG_YESNO, -1, -1, RES_HERO, who.portrait, -1, 0, -1, 0, -1, 0);
    return gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT;
}

struct Rescue {
    int type, count, left;
    army* stack;
};
static Rescue* g_rescue;

void joinBattle(combatManager& battle)
{
    resetAssassins();
    if (!g_rescue || g_rescue->type < 0 || !g_rescue->count)
        return;
    g_rescue->stack = NULL;
    g_rescue->left = 0;
    for (int n = 0; n < 7; ++n) {
        int hex = n ? GetAdjacentCellIndexNoArmy(94, ECombatDirection(n-1)) : 94;
        if (!combatManager::ValidHex(hex) || battle.cell[hex].HasArmy() || battle.HexIsBlocked(hex))
            continue;
        if (akCreatureTypeTraits[g_rescue->type].attributes & creatureDoubleWide) {
            int tail = GetAdjacentCellIndexNoArmy(hex, COMBAT_DIRECTION_WEST);
            if (!combatManager::ValidHex(tail) || battle.cell[tail].HasArmy() || battle.HexIsBlocked(tail))
                continue;
        }
        g_rescue->stack = battle.AddArmy(COMBAT_ATTACKER, TCreatureType(g_rescue->type), g_rescue->count, hex, creatureSummoned, 0);
        if (g_rescue->stack)
            return;
    }
}

void finishRescue()
{
    if (g_rescue && g_rescue->stack && g_rescue->stack->armyType == g_rescue->type) {
        int n = g_rescue->stack->numTroops;
        g_rescue->left = n > g_rescue->count ? g_rescue->count : n;
    }
}

static void rewardRescue(hero& who, const Rescue& rescue, int gold)
{
    if (rescue.left <= 0 || !rescue.count)
        return;
    int amount = int((__int64(gold) * rescue.left) / rescue.count);
    if (rescue.left == rescue.count) {
        sprintf(gText, "Invite %d %s into your army? Otherwise they will pay you %d gold.",
                rescue.left, GetArmyName(TCreatureType(rescue.type), rescue.left), amount);
        NormalDialog(gText, NORMAL_DIALOG_YESNO, -1, -1, RES_MONSTER,
                     rescue.type, GOLD, amount, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT &&
            who.heroArmy.Add(TCreatureType(rescue.type), rescue.left, -1))
            return;
    }
    if (gpGame->player[who.playerOwner].resources[GOLD] <= INT_MAX-amount)
        who.GiveResource(GOLD, amount);
}

static bool defend(hero& who, const type_point& point, const NightEncounterResult& r)
{
    armyGroup enemy;
    enemy.Initialize();
    int stacks = r.ally < 0 ? 1 : r.count % 3 == 0 ? 3 : r.count % 2 == 0 ? 2 : 1;
    for (int i = 0; i < stacks; ++i)
        enemy.Add(TCreatureType(r.guards), r.count/stacks, i);
    Rescue rescue = {r.ally, r.aided};
    g_rescue = &rescue;
    int winner = gpAdvManager->DoCombat(point, &who, &who.heroArmy, -1, NULL, NULL, &enemy, -1, true, false);
    g_rescue = NULL;
    if (winner != COMBAT_WINNER_LEFT || who.playerOwner < 0)
        return false;
    if (r.ally >= 0)
        rewardRescue(who, rescue, r.gold);
    return true;
}

static bool discover(hero& who, const type_point& point, bool interactive)
{
    int key = tile(point)*8;
    int kind = read(NightEvents, key)-1;
    if (kind < 0 || kind > 8)
        return false;
    NightEncounter e = {{0}};
    NightSite& s = e.site;
    s.kind = kind;
    s.resource = read(NightEvents, key+1);
    s.quantity = read(NightEvents, key+2);
    s.unit = read(NightEvents, key+3);
    s.other = read(NightEvents, key+4);
    s.subtype = read(NightEvents, key+5);
    s.variant = read(NightEvents, key+6);
    int owner = who.playerOwner;
    e.human = gpGame->IsHuman(owner);
    e.day = gpGame->get_current_turn();
    e.mana = who.mana;
    e.movement = who.currMobility;
    playerData& p = gpGame->player[owner];
    int i;
    for (i = 0; i < 7; ++i) {
        e.funds[i] = p.resources[i];
        readCompany(e.troops[i], &who, i);
    }
    e.funds[7] = read(Mithril, owner);
    e.mithril = hasMithril();
    for (i = 0; i < 8; ++i)
        e.roll[i] = Random(0, 32767);
    for (i = 0; i < kNumCreatureAndSiegeWeaponTypes; ++i) {
        if (!unitAvailable(i))
            continue;
        const TCreatureTypeTraits& t = akCreatureTypeTraits[i];
        e.fight[i] = t.baseFightValue;
        e.hp[i] = t.hitPoints;
    }
    if (unitAvailable(s.unit)) {
        e.tier = akCreatureTypeTraits[s.unit].level;
        e.value = akCreatureTypeTraits[s.unit].cost[GOLD];
    }
    int toSell = kind == 6 ? saleSlot(who) : -1;
    e.offer = toSell >= 0 ? who.get_backpack(toSell).type : -1;
    if (e.offer >= 0) {
        e.price = akArtifactTraits[e.offer].m_cost;
        e.rarity = akArtifactTraits[e.offer].m_class;
    }
    if (kind == 1 && s.subtype >= 0 && s.subtype < kNumArtifacts)
        e.equipped = usingSlot(who, s.subtype);

    NightEncounterResult r = {0};
    r.primary = r.exchange = r.slot = r.buy = r.guards = r.ally = -1;
    if (!emit(e, r) || !r.consume || !acceptable(e, r))
        return false;
    eraseNight(key);
    if (e.human ? !interactive || !ask(who, e, r) : !r.accept)
        return true;
    if (r.guards >= 0 && (!interactive || !defend(who, point, r)))
        return true;
    if (who.playerOwner != owner)
        return true;
    if (r.buy >= 0 && !who.GiveArtifact(TArtifact(r.buy), true, false))
        return true;
    if (r.sell)
        who.remove_backpack_artifact(short(toSell));
    for (i = 0; i < 7; ++i) {
        int diff = r.give[i] - r.take[i];
        if (diff <= 0 || p.resources[i] <= INT_MAX-diff)
            p.resources[i] += diff;
    }
    store(Mithril, owner, e.funds[7] + r.give[7] - r.take[7]);
    who.mana -= r.spendMana;
    if (r.spendMovement)
        who.currMobility = who.currMobility > r.spendMovement ? who.currMobility-r.spendMovement : 0;
    if (r.primary >= 0)
        who.AdjustPrimarySkill(r.primary, r.points);
    if (r.exchange >= 0) {
        clearRank(who.heroArmy, r.slot);
        who.heroArmy.armies[r.slot] = TCreatureType(r.exchange);
        who.heroArmy.numTroops[r.slot] = r.amount;
        syncRanks(who.heroArmy);
    }
    if (r.train) {
        int maximum;
        training(who.heroArmy, r.slot, true, maximum);
    }
    if (r.hire)
        enlist(who.id, r.hire);
    return true;
}

bool searchNight(hero* who, bool interactive)
{
    if (!handles(onNightPatrol) || !who || who->playerOwner < 0 || who->playerOwner >= kNumPlayers ||
        !inside(type_point(who->mapX, who->mapY, who->mapZ)))
        return false;
    NightPatrol e = {0, who->SSLevel[eSecSkillScouting], who->IsWieldingArtifact(eArtifactSpeculum),
                     who->IsWieldingArtifact(eArtifactSpyglass)};
    NightPatrolResult r = {0};
    if (!emit(e, r))
        return false;
    for (int i = 0; i < r.radius; ++i) {
        type_point p(who->mapX+r.dx[i], who->mapY+r.dy[i], who->mapZ);
        if (inside(p) && discover(*who, p, interactive))
            return true;
    }
    return false;
}

void dawn(int owner)
{
    if (!handles(onNightEncounter) || owner < 0 || owner >= kNumPlayers || gpGame->playerDead[owner] ||
        gpGame->get_current_turn() <= 1)
        return;
    scatter(1);
    // Battles remove the losing hero from the live player list.
    playerData& p = gpGame->player[owner];
    int ids[kNumHeroes];
    int n = p.numHeroes;
    int i;
    for (i = 0; i < n; ++i)
        ids[i] = p.heroes[i];
    for (i = 0; i < n; ++i)
        if (ids[i] >= 0 && ids[i] < kNumHeroes && gpGame->heroPool[ids[i]].playerOwner == owner)
            searchNight(gpGame->GetHero(THeroID(ids[i])), true);
}

static bool g_struck[2];

void resetAssassins()
{
    g_struck[0] = g_struck[1] = false;
}

// A Rogue occupies an adjacent open hex for one attack. Its slot can
// then be reused under the combat manager's summoned-creature rules.
//   . .             @ enemy
//  . @ .            . possible landing hex
//   . .
static int ambushHex(const combatManager& battle, const army& target)
{
    int first = SRandom(0, 5);
    for (int i = 0; i < 6; ++i) {
        int p = GetAdjacentCellIndexNoArmy(target.gridIndex, ECombatDirection((first+i)%6));
        if (combatManager::ValidHex(p) && !combatManager::InInvisibleColumn(p) &&
            !battle.cell[p].HasArmy() && !battle.HexIsBlocked(p))
            return p;
    }
    return -1;
}

void ambush(army* active)
{
    if (!handles(onAssassins) || !active || active->group < 0 || active->group > 1)
        return;
    combatManager& battle = *gpCombatManager;
    int side = active->group;
    hero* who = battle.Heroes[side];
    if (!who || g_struck[side] || battle.InPlacementPhase)
        return;
    int count = assassins(who->id);
    if (count < 1)
        return;
    Assassins e = {count, SRandom(0,99)};
    AssassinsResult r = {0};
    if (!emit(e, r) || !r.strike || !r.hp || r.low > r.high)
        return;
    int enemy = 1-side, n = battle.numArmies[enemy];
    if (n <= 0)
        return;
    int first = SRandom(0, n-1);
    for (int i = 0; i < n; ++i) {
        army& a = battle.Armies[enemy][(first+i)%n];
        if (a.numTroops < 1 || a.armyType < 0 || a.armyType == eCreatureFirstAidTent ||
            a.GetSpeed() <= 0 || a.IsIncapacitated())
            continue;
        int hex = ambushHex(battle, a);
        if (hex < 0)
            continue;
        army* team = battle.AddArmy(ECombatSide(side), eCreatureRogue, e.count, hex, creatureSummoned, 1);
        if (!team)
            return;
        g_struck[side] = true;
        TCreatureTypeTraits& t = team->sMonInfo;
        t.attributes |= creatureFreeAttack | creatureNoMorale | creatureImmuneToFireSpells;
        t.attackSkill = r.attack;
        t.defenseSkill = r.defense;
        t.hitPoints = team->origHitPoints = r.hp;
        t.damageLowBound = r.low;
        t.damageHighBound = r.high;
        t.m_name = "Assassin";
        t.m_plural_name = "Assassins";
        team->SetSpellInfluence(eSpellAntiMagic, 10, eMasteryExpert, NULL);
        team->attack_hex(a.gridIndex, false);
        team->numTroops = 0;
        t.attributes |= creatureDead | creatureDone;
        battle.RemoveArmyFromGrid(*team);
        return;
    }
}

bool assassinOrders(hero* who)
{
    if (!handles(onAssassins) || !who || who->playerOwner != giCurPlayer ||
        !(gpInputManager->GetCurrQuals() & MESSAGE_MODIFIER_SHIFT_KEYS))
        return false;
    int n = assassins(who->id);
    if (!n) {
        NormalDialog("This hero is not accompanied by {Assassins}.", NORMAL_DIALOG_DEFAULT, -1, -1,
                     RES_MONSTER, eCreatureRogue, -1, 0, -1, 0, -1, 0);
        return true;
    }
    sprintf(gText, "{%s}\n\n%d Assassins accompany this hero. %s their participation in battles?",
            who->name, abs(n), n < 0 ? "Allow" : "Forbid");
    NormalDialog(gText, NORMAL_DIALOG_YESNO, -1, -1, RES_MONSTER, eCreatureRogue, -1, 0, -1, 0, -1, 0);
    if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
        store(AssassinsHired, who->id, -n);
    return true;
}

void captureAssassins(hero* winner, hero* loser, bool interactive)
{
    if (!handles(onAssassins) || !winner || winner->playerOwner < 0 || !loser || loser->playerOwner >= 0)
        return;
    int n = abs(assassins(loser->id));
    if (!n)
        return;
    Assassins e = {n};
    AssassinsResult r = {0};
    if (!emit(e, r))
        return;
    store(AssassinsHired, loser->id, 0);
    if (interactive && gpGame->IsHuman(winner->playerOwner)) {
        sprintf(gText, "Release %d captured Assassins for %d gold? If you decline, they will join you.",
                n, r.ransom);
        NormalDialog(gText, NORMAL_DIALOG_YESNO, -1, -1, GOLD, r.ransom, RES_MONSTER, eCreatureRogue, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT &&
            gpGame->player[winner->playerOwner].resources[GOLD] <= INT_MAX-r.ransom) {
            winner->GiveResource(GOLD, r.ransom);
            return;
        }
    }
    enlist(winner->id, n);
}

} // namespace Era
