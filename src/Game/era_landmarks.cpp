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
#include "era_conversion.h"
#include "era_sorcery.h"
#include "era_cave.h"
#include "era_site_battle.h"
#include "era_commanders.h"
#include "era_creatures.h"
#include "era_landmarks.h"
#include "army.h"
#include "cmbtmgr.h"
#include "era_sites.h"
#include "era_skills.h"
#include "era_options.h"
#include "era_night.h"
#include "era_ranks.h"
#include "era_bank.h"
#include "advmgr.h"
#include "adventuremapwindow.h"
#include "towngatewindow.h"
#include "spelldefs.h"
#include "objecttype.h"
#include "textresource.h"
#include "resourcemanager.h"
#include "expansion.h"
#include "bridge.h"
#include <strstream>
#include <map>
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {
// Potion effects belong to a battle. Morale and luck use the hero's
// normal adventure bonuses, which expire after combat. Reverse only
// the temporary stat deltas so a level gained during combat survives.
struct Drinks {
    hero* owner;
    int attack;
    int defense;
    int mana;
    bool losePower;
};

static Drinks s_drinks[2];

static int personal(int heroId, int site)
{
    return (heroId * 100 + site) * 8;
}

void prepareBlessings(hero* left, hero* right)
{
    memset(s_drinks, 0, sizeof(s_drinks));
    if (!handles(onPotion) && !handles(onPrayer) && !handles(onChestCurse))
        return;
    hero* leaders[2] = {left, right};
    static const int sites[3] = {30, 48, 2};
    for (int side = 0; side < 2; ++side) {
        hero* who = leaders[side];
        hero* other = leaders[1-side];
        if (!who || unsigned(who->id) >= kNumHeroes || unsigned(who->playerOwner) >= kNumPlayers)
            continue;
        Drinks& d = s_drinks[side];
        d.owner = who;
        d.mana = -1;
        if (!handles(onPotion))
            continue;
        for (int i = 0; i < 3; ++i) {
            int key = personal(who->id, sites[i]);
            int charges = read(PersonalState, key);
            if (charges < 1 || charges > 3)
                continue;
            Potion e = {sites[i], charges, gpGame->IsHuman(who->playerOwner), side,
                        other && unsigned(other->playerOwner) < kNumPlayers && gpGame->IsHuman(other->playerOwner),
                        d.attack != 0, innateSkill(who, ePriSkillPower), Random(0,100)};
            PotionResult r = {0};
            if (!emit(e,r) || !r.drink)
                continue;
            if (e.human && r.prompt[0]) {
                NormalDialog(r.prompt, NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                    continue;
            }
            store(PersonalState, key, charges-1);
            d.attack += r.attack;
            d.defense += r.defense;
            if (r.morale)
                who->moraleBonus += r.morale;
            if (r.luck)
                who->luckBonus += r.luck;
            if (r.sealMana && d.mana < 0) {
                d.mana = who->mana;
                who->mana = 0;
            }
            if (r.losePower)
                d.losePower = true;
        }
        who->AdjustPrimarySkill(ePriSkillAttack, d.attack);
        who->AdjustPrimarySkill(ePriSkillDefense, d.defense);
    }
}

void finishBlessings()
{
    for (int side = 0; side < 2; ++side) {
        Drinks& d = s_drinks[side];
        hero* who = d.owner;
        if (!who)
            continue;
        d.owner = NULL;
        who->AdjustPrimarySkill(ePriSkillAttack, -d.attack);
        who->AdjustPrimarySkill(ePriSkillDefense, -d.defense);
        if (d.mana >= 0)
            who->mana = short(who->mana + d.mana > SHRT_MAX ? SHRT_MAX : who->mana + d.mana);
        if (d.losePower && innateSkill(who, ePriSkillPower) > 1)
            who->AdjustPrimarySkill(ePriSkillPower, -1);
        if (handles(onChestCurse))
            store(ChestHex,who->id,0);
        if (handles(onPrayer))
            store(PersonalState, personal(who->id,22), 0);
    }
}

void castPrayers(combatManager& battle)
{
    applyChestCurses(battle);
    if (!handles(onPrayer))
        return;
    for (int side = 0; side < 2; ++side) {
        hero* who = battle.Heroes[side];
        if (!who)
            continue;
        int spell = read(PersonalState, personal(who->id,22));
        if (spell < eSpellShield || spell > eSpellCounterstroke)
            continue;
        Prayer e = {0, spell, battle.m_magicTerrain == MAGIC_TERRAIN_CURSED_GROUND,
                    who->IsWieldingArtifact(TArtifact(83)), who->IsWieldingArtifact(TArtifact(126)),
                    who->IsWieldingArtifact(TArtifact(134)), who->IsWieldingArtifact(TArtifact(93))};
        for (int slot = 0; slot < battle.numArmies[side]; ++slot) {
            army& team = battle.Armies[side][slot];
            if (team.numTroops < 1 || !unitAvailable(team.armyType))
                continue;
            e.unit = team.armyType;
            PrayerResult r = {0};
            if (emit(e,r) && r.duration)
                team.SetSpellInfluence(spell, r.duration, TSkillMastery(r.mastery), NULL);
        }
    }
}


static LandmarkResult s_places[100];

void configureLandmarks()
{
    memset(s_places, 0, sizeof(s_places));
    if (!handles(onLandmark))
        return;
    for (int i = 1; i < 100; ++i) {
        Landmark e = { i };
        emit(e, s_places[i]);
    }
}

// These are the object types that the game and WoGify can initialize.
void readLandmarks(NewfullMap& map)
{
    TSpreadsheetResource* rows = ResourceManager::ExpansionSheet("zobjcts.txt");
    if (!rows)
        return;
    for (int i = 1; i < rows->GetNumberOfRows(); ++i) {
        if (!rows->GetNumberOfColumns(i))
            continue;
        const char* line = rows->GetRow(i)[0];
        int kind, id;
        if (sscanf(line, "%*s %*s %*s %*s %*s %d %d", &kind, &id) != 2 ||
            !((kind == PYRAMID && id > 0 && id < 100) || (kind == GARRISON && (id == 3 || id == 4)) ||
              (kind == CREATURE_GENERATOR_1 && id>=80 && id<=100) ||
              (kind == CREATURE_BANK && id>=11 && id<=20) ||
              (kind == ARTIFACT && id>=141 && id<kNumArtifactTypes) ||
              (kind == MONSTER && id>=150 && id<kNumCreatureAndSiegeWeaponTypes)))
            continue;
        TObjectType object;
        std::istrstream input(line);
        input >> object;
        if (object.getType() == kind && object.getExtra() == id)
            map.m_objectTypeTemplates[kind].push_back(CObjectType(object));
    }
    delete rows;
}

// The anchor A is the lower right cell in a 6 x 8 object mask. Shift
// that anchor so the visit square V stays over the old entrance.
//
//     . # # .        # = blocked, . = passable
//     # # # #
//     . V # A
bool conversionFits(NewmapCell* old, const type_point& point, int kind, int site)
{
    const CObjectType* shape = gpGame->worldMap.get_type(TAdventureObjectType(kind), site);
    if (!shape || shape->Width < 1 || shape->Width > 8 || shape->Height < 1 || shape->Height > 6)
        return false;
    int x0 = -1, y0 = -1;
    int y;
    for (y = 0; y < shape->Height && y0 < 0; ++y)
        for (int x = 0; x < shape->Width; ++x)
            if (shape->TriggerMask[CObjectType::_getBitPos(x,y)]) {
                x0 = point.x + x;
                y0 = point.y + y;
                break;
            }
    if (x0 >= MAP_WIDTH || y0 >= MAP_HEIGHT || x0 < shape->Width-1 || y0 < shape->Height-1)
        return false;
    for (y = 0; y < shape->Height; ++y) {
        for (int x = 0; x < shape->Width; ++x) {
            if (shape->PassableMask[CObjectType::_getBitPos(x,y)])
                continue;
            const NewmapCell* part = gpGame->worldMap.cell(x0-x, y0-y, point.z);
            if ((kind==CREATURE_BANK && site==19 ? part->GroundSet!=eTerrainWater : part->GroundSet>=eTerrainWater) ||
                part->type == HERO ||
                (part->object_type_index != old->object_type_index && (!part->Passable || part->is_trigger)))
                return false;
        }
    }
    return true;
}

void placeLandmarks()
{
    if (!handles(onPlacement) || (!handles(onLandmark) && !handles(onCoffers) && !handles(onCommanderRules)))
        return;
    Placement e = {0};
    Coffers chests = {0};
    CoffersResult types = {0};
    if (handles(onCoffers) && emit(chests,types)) {
        e.traps = types.traps;
        e.scrolls = types.scrolls;
    }
    e.stones = commanderStones();
    bool any = e.traps || e.scrolls || e.stones;
    NewfullMap& map = gpGame->worldMap;
    int i;
    for (i = 1; i < 100; ++i) {
        if (s_places[i].name[0] && hasTemplate(PYRAMID, i)) {
            const CObjectType* shape = map.get_type(PYRAMID, i);
            if (shape->TriggerMask.any() && (shape->m_mapTypeId >= 0 ||
                ResourceManager::PointToSpriteResource(shape->ImageName.c_str()))) {
                e.available[i] = true;
                any = true;
            }
        }
    }
    if (!any)
        return;
    std::map<int,int> remaining;
    std::vector<type_point> candidates;
    for (int z = 0; z < gpGame->GetNumMapLevels(); ++z)
        for (int y = 0; y < MAP_HEIGHT; ++y)
            for (int x = 0; x < MAP_WIDTH; ++x) {
                NewmapCell* cell = map.cell(x, y, z);
                if (!cell->is_trigger || cell->type == PYRAMID || cell->IsCustomized())
                    continue;
                int key = cell->type * 256 + (cell->type == CREATURE_BANK || cell->type == RESOURCE ? cell->objectIndex : 0);
                ++remaining[key];
                candidates.push_back(type_point(x, y, z));
            }
    for (i = 0; i < candidates.size(); ++i) {
        type_point pos = candidates[i];
        NewmapCell* cell = gpGame->get_cell(pos);
        int key = cell->type * 256 + (cell->type == CREATURE_BANK || cell->type == RESOURCE ? cell->objectIndex : 0);
        if (!cell->is_trigger || --remaining[key] < 1)
            continue;
        e.object = cell->type;
        e.subtype = cell->objectIndex;
        e.terrain = cell->GroundSet;
        e.roll = Random(0, 99);
        e.pick = roll16();
        PlacementResult r = {0};
        if (!emit(e, r))
            continue;
        if (cell->type == TREASURE_CHEST && !cell->objectIndex &&
            ((r.chest == 1 && e.traps) || (r.chest == 5 && e.scrolls))) {
            store(Coffer,tile(pos),r.chest);
        } else if (e.stones && r.chest >= 7 && r.chest <= 10 &&
                   (cell->type == RESOURCE || cell->type == SPELL_SCROLL) &&
                   replaceSite(cell,pos,TREASURE_CHEST,0,0)) {
            cell->treasure_info.gold_amount = 2;
            store(Coffer,tile(pos),r.chest);
        } else if (r.landmark && e.available[r.landmark] && conversionFits(cell, pos, PYRAMID, r.landmark))
            replaceSite(cell, pos, PYRAMID, r.landmark, 0);
    }
}

static int subtype(const NewmapCell* cell)
{
    if (cell->type == MAGIC_WELL && s_places[49].name[0])
        return 49;
    if (cell->type == FOUNTAIN_OF_FORTUNE && s_places[30].name[0])
        return 30;
    if (cell->type == MARKET_OF_TIME && s_places[51].name[0])
        return 51;
    int id = cell->objectIndex;
    return cell->type == PYRAMID && id > 0 && id < 100 && s_places[id].name[0] ? id : 0;
}

bool landmarkHint(char* buffer, const NewmapCell* cell, const char* separator)
{
    int site = subtype(cell);
    if (!site || !handles(onLandmark))
        return false;
    strcpy(buffer, s_places[site].name);
    if (s_places[site].hint[0]) {
        strcat(buffer, separator);
        strcat(buffer, s_places[site].hint);
    }
    return true;
}

int innateSkill(const hero* who, int skill)
{
    int value = who->GetPrimarySkill(skill);
    for (int i = 0; i < kNumArtifactSlots; ++i) {
        int item = who->get_artifact(TArtifactSlot(i)).type;
        if (unsigned(item) < kNumArtifactTypes)
            value -= g_artifactPrimarySkillBonuses[item][skill] + artifactBonus(item, skill)
                + (item == eArtifactArmorOfTheDamned ? armorBonus(who->Level) : 0);
    }
    return value;
}

void expireSkills()
{
    if (!handles(onVisit))
        return;
    for (int h = 0; h < kNumHeroes; ++h)
        for (int skill = 0; skill < kNumSecSkills; ++skill) {
            int key = h * kNumSecSkills + skill;
            int value = read(BorrowedSkill, key);
            if (value) {
                gpGame->GetHero(THeroID(h))->SetSS(skill, value - 1);
                store(BorrowedSkill, key, 0);
            }
        }
}

static void portal(hero* who, bool human)
{
    std::vector<int> choices;
    int i;
    for (i = 0; i < gpGame->townPool.size(); ++i) {
        const town& t = gpGame->townPool[i];
        if (t.occupyingHero < 0 && (t.playerOwner == who->playerOwner ||
            (human && gpGame->OnSameTeam(t.playerOwner, who->playerOwner))))
            choices.push_back(i);
    }
    if (!choices.size()) {
        if (human)
            NormalDialog("There are no unoccupied towns.", NORMAL_DIALOG_DEFAULT,
                         -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }
    int id;
    if (human) {
        TTownGateWindow window(true);
        for (i = 0; i < choices.size(); ++i)
            window.AddTown(choices[i]);
        window.DoModal();
        id = gpWindowManager->dialogReturn;
    } else
        id = choices[Random(0, choices.size()-1)];
    if (unsigned(id) >= gpGame->townPool.size())
        return;
    town* destination = gpGame->GetTown(id);
    if (destination->occupyingHero >= 0 || !gpGame->OnSameTeam(who->playerOwner, destination->playerOwner))
        return;
    gpAdvManager->TeleportTo(who, destination->get_location(), akSpellTraits[eSpellPortal].m_sample,
                              false, human, false);
    destination->GiveSpells(NULL);
    if (human)
        gpAdvManager->advWindow->UpdateHeroLocator(-1, true, true);
    if (gpGame->sMapHeader.m_victoryCondition.CheckForArtifactTransportWin(who, destination->get_location()))
        CheckEndGame(0);
}

static int armySpace(const armyGroup& troops, int type, int count)
{
    int empty = -1;
    for (int i = 0; i < 7; ++i) {
        if (troops.armies[i] == type && troops.numTroops[i] <= INT_MAX-count)
            return i;
        if (troops.armies[i] == eCreatureNone && empty < 0)
            empty = i;
    }
    return empty;
}

bool orderFromTown(hero* who, town* city, bool human, bool garrison)
{
    if (!handles(onTownOrders) || !who || !city || unsigned(who->playerOwner) >= kNumPlayers ||
        city->playerOwner != who->playerOwner || unsigned(city->townType) >= kNumTownTypes)
        return false;
    armyGroup& source = city->get_army();
    armyGroup& target = who->heroArmy;
    TownOrders e = {0};
    e.choice = -1;
    e.human = human;
    e.garrison = garrison;
    int space[7];
    int i;
    for (i = 0; i < 7; ++i) {
        e.funds[i] = gpGame->player[who->playerOwner].resources[i];
        TownOrder& offer = e.offers[i];
        offer.unit = -1;
        if (garrison) {
            if (&source == &target || !unitAvailable(source.armies[i]) || source.numTroops[i] < 1 ||
                (city->garrisonHero >= 0 && source.GetNumArmies() <= 1))
                continue;
            offer.unit = source.armies[i];
            offer.count = source.numTroops[i];
            int maximum;
            offer.experience = training(source, i, false, maximum);
        } else {
            int slot = city->population[i+7] > 0 ? i+7 : i;
            int type = gDwellingType[city->townType][slot];
            if (city->population[slot] < 1 || !unitAvailable(type))
                continue;
            offer.unit = type;
            offer.count = city->population[slot];
            for (int k = 0; k < 7; ++k) {
                int cost = akCreatureTypeTraits[type].cost[k];
                if (cost < 0 || cost > INT_MAX/offer.count)
                    return false;
                offer.price[k] = cost * offer.count;
            }
        }
        space[i] = armySpace(target, offer.unit, offer.count);
        e.capacity[i] = space[i] >= 0;
    }
    TownOrdersResult r = {{{0}}};
    r.selected = -1;
    if (!emit(e,r))
        return false;
    if (human) {
        const char* labels[7];
        int indices[7], count = 0;
        for (i = 0; i < 7; ++i)
            if (e.offers[i].count && r.labels[i][0]) {
                labels[count] = r.labels[i];
                indices[count++] = i;
            }
        if (!count) {
            NormalDialog("No troops available.", NORMAL_DIALOG_DEFAULT, -1,-1,-1,0,-1,0,-1,0,-1,0);
            return false;
        }
        int selected = choose("Which stack should be summoned?", labels, count);
        if (selected < 0)
            return false;
        e.choice = indices[selected];
        r.selected = -1;
        if (!emit(e,r))
            return false;
        if (r.message[0])
            NormalDialog(r.message, NORMAL_DIALOG_DEFAULT, -1,-1,-1,0,-1,0,-1,0,-1,0);
    }
    i = r.selected;
    if (i < 0 || !e.capacity[i] || (human && i != e.choice))
        return false;
    const TownOrder& order = e.offers[i];
    int to = space[i];
    if (garrison) {
        // The game's Swap narrows troop counts to short. Move the entire
        // formation through the rank transfer path even for an empty slot.
        int count = order.count;
        if (target.armies[to] == order.unit)
            count += target.numTroops[to];
        splitRanks(source, i, target, to, count);
        target.armies[to] = TCreatureType(order.unit);
        target.numTroops[to] = count;
        source.Dismiss(i);
    } else {
        int k;
        for (k = 0; k < 7; ++k)
            if (gpGame->player[who->playerOwner].resources[k] < order.price[k])
                return false;
        if (!target.Add(TCreatureType(order.unit), order.count, to))
            return false;
        for (k = 0; k < 7; ++k)
            gpGame->player[who->playerOwner].resources[k] -= order.price[k];
        city->population[i] = city->population[i+7] = 0;
    }
    return true;
}

static bool orderTown(hero* who, bool human, bool garrison)
{
    std::vector<int> choices;
    int i;
    for (i = 0; i < gpGame->townPool.size(); ++i)
        if (gpGame->townPool[i].playerOwner == who->playerOwner)
            choices.push_back(i);
    if (!choices.size())
        return false;
    int id;
    if (human) {
        TTownGateWindow window(true);
        for (i = 0; i < choices.size(); ++i)
            window.AddTown(choices[i]);
        window.DoModal();
        id = gpWindowManager->dialogReturn;
    } else
        id = choices[Random(0, choices.size()-1)];
    return unsigned(id) < gpGame->townPool.size() && orderFromTown(who, gpGame->GetTown(id), human, garrison);
}

int cachedMithril(const NewmapCell* cell)
{
    if (!cell || (cell->type != CAMPFIRE && (cell->type != RESOURCE || cell->objectIndex != CRYSTAL)) || cell->object_type_index < 0)
        return 0;
    return read(MithrilCache, cell->object_type_index);
}

bool takeMithril(hero* who, NewmapCell* cell, bool human)
{
    int amount = cachedMithril(cell);
    if (amount>0)
        amount = enrich(who,7,amount);
    if (amount <= 0 || !who || unsigned(who->playerOwner) >= kNumPlayers)
        return false;
    int balance = read(Mithril,who->playerOwner);
    store(Mithril,who->playerOwner,balance > INT_MAX-amount ? INT_MAX : balance+amount);
    store(MithrilCache,cell->object_type_index,0);
    if (human) {
        char text[96];
        sprintf(text, "You collect %d Mithril and now have %d.", amount, read(Mithril,who->playerOwner));
        NormalDialog(text, NORMAL_DIALOG_DEFAULT, -1,-1,-1,0,-1,0,-1,0,-1,0);
    }
    return true;
}

static int matchObject(const NewmapCell* cell, int search)
{
    if (!cell->is_trigger)
        return -1;
    switch (search) {
    case 0:
        if (cell->type == ARTIFACT && unsigned(cell->objectIndex) < kNumArtifactTypes &&
            akArtifactTraits[cell->objectIndex].m_name)
            return cell->objectIndex;
        break;
    case 1:
        if (cell->type == SPELL_SCROLL) {
            int spell = cell->IsCustomized() ? cell->custom_spell_scroll_info.spell : cell->extraInfo;
            if (unsigned(spell) < kNumSpells)
                return spell;
        }
        break;
    case 2:
        if (cell->type == BLACK_BOX)
            return 0;
        break;
    case 4:
        if (cell->type == OBELISK)
            return 0;
        break;
    case 3:
        if (cell->type == MAGIC_WELL)
            return 0;
        break;
    }
    return -1;
}

// A query returns just one match in map order, or a uniformly chosen
// candidate when no subtype was requested. Keep the map in the host.
void locate(Visit& e, const VisitResult& r)
{
    e.found = false;
    e.match = -1;
    e.targetX = e.targetY = e.targetZ = -1;
    e.search = r.search;
    std::vector<type_point> hits;
    for (int z = 0; z < gpGame->GetNumMapLevels(); ++z)
        for (int y = 0; y < MAP_HEIGHT; ++y)
            for (int x = 0; x < MAP_WIDTH; ++x) {
                if (e.x == x && e.y == y && e.z == z)
                    continue;
                NewmapCell* check = gpGame->worldMap.cell(x,y,z);
                int type = matchObject(check, e.search);
                if (type >= 0 && (r.target < 0 || type == r.target))
                    hits.push_back(type_point(x,y,z));
            }
    if (hits.empty())
        return;
    type_point p = hits[r.pick % hits.size()];
    e.found = true;
    e.targetX = p.x;
    e.targetY = p.y;
    e.targetZ = p.z;
    e.match = matchObject(gpGame->get_cell(p),e.search);
}

static bool deliver(hero* who, const Visit& e, const VisitResult& r)
{
    if (!e.found || !e.mithril || e.search > 1 || r.funds[7] != -r.bring ||
        r.artifact >= 0 || r.scroll >= 0 || !hasTemplate(RESOURCE,CRYSTAL))
        return false;
    type_point p(e.targetX,e.targetY,e.targetZ);
    NewmapCell* source = gpGame->get_cell(p);
    if (matchObject(source,e.search) != e.match || source->object_type_index < 0 ||
        source->object_type_index >= gpGame->worldMap.Objects.size())
        return false;
    type_artifact prize = e.search == 1 ? type_artifact(SpellID(e.match)) : type_artifact(TArtifact(e.match));
    if (!who->GiveArtifact(prize,true,false))
        return false;
    // Resource indexes in the game and save file run from wood to gold.
    // Use a standard pile with the same footprint and remember its contents.
    if (replaceSite(source,p,RESOURCE,CRYSTAL,r.bring))
        store(MithrilCache,gpGame->get_cell(p)->object_type_index,r.bring);
    else if (gpAdvManager)
        gpAdvManager->EraseObj(source,p,true);
    return true;
}

bool applyVisit(hero* who, const Visit& e, const VisitResult& r)
{
    if (r.mana < 0 || r.mana > SHRT_MAX || r.movement < 0 ||
        who->experience > INT_MAX-r.experience)
        return false;
    int i;
    for (i = 0; i < 8; ++i) {
        int change = r.funds[i];
        if (change > 0 ? e.funds[i] > INT_MAX-change : e.funds[i] < -change)
            return false;
    }
    for (i = 0; i < 4; ++i)
        if (r.power[i] && (e.power[i]+r.power[i] > 99 || e.power[i]+r.power[i] < (i >= 2 ? 1 : 0)))
            return false;
    int total = 0;
    bool changed = false;
    for (i = 0; i < 7; ++i) {
        if (r.units[i] < 0 ? r.counts[i] != 0 : !unitAvailable(r.units[i]) || !r.counts[i])
            return false;
        if (r.units[i] != e.troops[i].unit || r.counts[i] != e.troops[i].count)
            changed = true;
        if (r.counts[i] > 0)
            ++total;
    }
    if ((changed && !total) || (r.remove >= 0 && e.items[r.remove].id < 0) ||
        (r.artifact >= 0 && e.prices[r.artifact] < 0) ||
        (r.spell >= 0 && ((!e.spellbook && r.artifact != eArtifactSpellbook) || !e.allowed[r.spell])) ||
        (r.skill >= 0 && !e.mastery[r.skill] && r.rank && !e.freeSlots))
        return false;
    int taken=0;
    for (i=0; i<kNumArtifactSlots; ++i) {
        if (!r.consume[i])
            continue;
        if ((e.worn[i]<7 && !(e.site==57 && e.worn[i]==6)) || (i>=13 && i<18 && e.site!=57) || (r.artifact<7 && e.site!=57) ||
            r.remove>=0 || r.bring || r.scroll>=0 ||
            who->get_artifact(TArtifactSlot(i)).type!=e.worn[i])
            return false;
        ++taken;
    }
    if ((r.artifact >= 0 && r.scroll >= 0) || (r.expose && !e.found) ||
        (r.bring && !deliver(who,e,r)))
        return false;
    if (e.site==57 && !caveJob(who,e,r))
        return false;
    if (r.scroll >= 0 && !who->GiveArtifact(type_artifact(SpellID(r.scroll)),true,false))
        return false;
    if (taken)
        for (i=0; i<kNumArtifactSlots; ++i)
            if (r.consume[i])
                who->remove_artifact(TArtifactSlot(i));
    if (r.artifact >= 0 && !who->GiveArtifact(TArtifact(r.artifact), !taken && r.remove < 0, false)) {
        for (i=0; i<kNumArtifactSlots; ++i)
            if (r.consume[i])
                who->equip_artifact(TArtifact(e.worn[i]),TArtifactSlot(i));
        return false;
    }
    if (r.remove >= 0)
        who->remove_backpack_artifact(short(r.remove));
    if (r.spell >= 0)
        who->AddSpell(r.spell);
    if (r.expose)
        gpGame->SetVisibility(e.targetX, e.targetY, e.targetZ, e.player, r.expose, false);
    if (r.reveal)
        gpGame->SetVisibility(e.x, e.y, e.z, e.player, r.reveal, false);
    if (changed) {
        syncRanks(who->heroArmy);
        for (i = 0; i < 7; ++i) {
            who->heroArmy.armies[i] = TCreatureType(r.units[i]);
            who->heroArmy.numTroops[i] = r.counts[i];
        }
        syncRanks(who->heroArmy);
    }
    if (r.skill >= 0) {
        int key = e.hero * kNumSecSkills + r.skill;
        if (r.temporary && !read(BorrowedSkill, key))
            store(BorrowedSkill, key, e.mastery[r.skill]+1);
        who->SetSS(r.skill, r.rank);
    }
    int location = tile(type_point(e.x, e.y, e.z)) * 8;
    for (i = 0; i < 8; ++i) {
        int amount = e.funds[i] + r.funds[i];
        if (i < 7)
            gpGame->player[e.player].resources[i] = amount;
        else
            store(Mithril, e.player, amount);
        store(LandmarkState, location+i, r.state[i]);
        store(PersonalState, personal(e.hero,e.site)+i, r.personal[i]);
    }
    for (i = 0; i < 4; ++i)
        if (r.power[i])
            who->AdjustPrimarySkill(i, r.power[i]);
    who->moraleBonus += r.morale;
    who->luckBonus += r.luck;
    who->mana = short(r.mana);
    who->currMobility = r.movement;
    if (r.experience)
        who->GiveExperience(r.experience, true, e.human != 0);
    return true;
}

// Re-read mutable hero and site state after each choice in the visit.
bool visitStep(hero* who, Visit& e, VisitResult& r)
{
    const type_point point(e.x,e.y,e.z);
    caveJournal(e,r);
    r.target = r.scroll = r.enemy = r.skill = r.spell = r.remove = r.artifact = -1;
    e.spellbook = who->IsWieldingArtifact(eArtifactSpellbook);
    for (int gear=0; gear<kNumArtifactSlots; ++gear)
        e.worn[gear] = who->get_artifact(TArtifactSlot(gear)).type;
    int slot;
    for (slot = 0; slot < 7; ++slot) {
        memset(&e.troops[slot], 0, sizeof(Company));
        readCompany(e.troops[slot], who, slot);
        r.units[slot] = e.troops[slot].unit;
        r.counts[slot] = e.troops[slot].count;
    }
    for (slot = 0; slot < HERO_BACKPACK_CAPACITY; ++slot) {
        type_artifact item = who->get_backpack(slot);
        e.items[slot].id = item.type;
        e.items[slot].scroll = item.type == eArtifactSpellScroll ? item.spell : -1;
    }
    for (int spell = 0; spell < kNumSpells; ++spell) {
        e.learned[spell] = who->is_in_spellbook(SpellID(spell));
        e.allowed[spell] = !gpGame->m_spellDisabledInfo[spell];
    }
    r.mana = e.mana = who->mana;
    r.movement = e.movement = who->currMobility;
    e.maxMana = who->GetMaxMana();
    e.level = who->Level;
    e.experience = who->experience;
    e.freeSlots = maxSkills() > who->numSSs ? maxSkills() - who->numSSs : 0;
    int i;
    for (i = 0; i < 4; ++i) {
        e.power[i] = who->GetPrimarySkill(i);
        e.base[i] = innateSkill(who, i);
    }
    for (i = 0; i < kNumSecSkills; ++i)
        e.mastery[i] = who->SSLevel[i];
    for (i = 0; i < 8; ++i) {
        e.funds[i] = i < 7 ? gpGame->player[e.player].resources[i] : read(Mithril, e.player);
        r.state[i] = e.state[i] = read(LandmarkState, tile(point)*8+i);
        r.personal[i] = e.personal[i] = read(PersonalState, personal(e.hero,e.site)+i);
    }
    return emit(e,r);
}

// The host retains all engine objects. Each choice gets a fresh snapshot.
// Only a finished decision commits changes to the hero and the world.
bool visitLandmark(hero* who, NewmapCell* cell, const type_point& point, bool human)
{
    if (!who || unsigned(who->playerOwner) >= kNumPlayers || !subtype(cell))
        return false;
    if (subtype(cell) == 65 && handles(onEmeraldTower)) {
        improveSpecies(who, point, human);
        return true;
    }
    if (!handles(onVisit))
        return false;
    Visit e = {0};
    e.enhanced = handles(onGearPower);
    e.boosted = handles(onMedal);
    e.site = subtype(cell);
    e.x = point.x;
    e.y = point.y;
    e.z = point.z;
    e.terrain = cell->GroundSet;
    e.hero = who->id;
    e.player = who->playerOwner;
    e.human = human;
    e.difficulty = gpGame->sSetup.difficulty;
    e.randomMap = generatedMap();
    if (!read(ScriptSeed,0))
        store(ScriptSeed,0,Random(11,55));
    e.seed = read(ScriptSeed,0);
    e.day = gpGame->get_current_turn();
    e.week = (e.day-1)/7+1;
    e.expanded = unitAvailable(eCreatureDracolich);
    e.mithril = hasMithril();
    e.choice = -1;
    e.town = who->hero_class / 2;
    e.warfare = warfareIcon(who);
    if (read(LandmarkDay, e.site) != e.day) {
        store(LandmarkDay, e.site, e.day);
        store(LandmarkRoll, e.site, roll16());
    }
    e.daily = read(LandmarkRoll, e.site);
    int j;
    for (j = 0; j < 16; ++j)
        e.roll[j] = roll16();
    for (j = 0; j < 14; ++j)
        e.roster[j] = unsigned(e.town) < kNumTownTypes ? gDwellingType[e.town][j] : -1;
    for (j = 0; j < kNumCreatureAndSiegeWeaponTypes; ++j) {
        e.faction[j] = unitAvailable(j) ? akCreatureTypeTraits[j].townType : -1;
        e.fight[j] = unitAvailable(j) ? akCreatureTypeTraits[j].baseFightValue : 0;
        e.costs[j] = unitAvailable(j) ? akCreatureTypeTraits[j].cost[GOLD] : -1;
        e.health[j] = unitAvailable(j) ? akCreatureTypeTraits[j].hitPoints : 0;
    }
    for (j = 0; j < kNumTownTypes * 7; ++j)
        e.basic[j] = gDwellingType[j / 7][j % 7];
    for (j = 0; j < kNumSpells; ++j)
        e.spellLevel[j] = akSpellTraits[j].m_level;
    for (j = 0; j < kNumArtifactTypes; ++j) {
        const TArtifactTraits& t = akArtifactTraits[j];
        e.rarity[j] = t.m_class;
        e.prices[j] = !t.m_name || t.m_disabled ||
            (j < kNumArtifacts && gpGame->reservedArtifactInfo[j]) ? -1 : t.m_cost;
    }
    caveOffers(e);
    for (int step = 0; step < 256; ++step) {
        VisitResult r = {0};
        if (!visitStep(who,e,r))
            return true;
        if (r.renew)
            for (j = 0; j < 16; ++j)
                e.roll[j] = roll16();
        e.phase = r.phase;
        if (r.action == 1) {
            if (!human)
                return true;
            const char* choices[8];
            int count = 0;
            while (count < 8 && r.choices[count][0]) {
                choices[count] = r.choices[count];
                ++count;
            }
            if (!count || (e.choice = choose(r.prompt, choices, count)) < 0)
                return true;
        } else if (r.action == 2) {
            if (!human || !(e.value = numberInput(s_places[e.site].name, r.prompt, r.maximum)))
                return true;
        } else if (r.action == 3) {
            portal(who, human);
            return true;
        } else if (r.action == 5) {
            if (!siteFight(who, point, e, r))
                return true;
            e.victory = true;
        } else if (r.action == 6) {
            if (orderTown(who, human, r.phase == 1))
                store(LandmarkState, tile(point)*8, e.day);
            return true;
        } else {
            if (r.action == 7) {
                if (!human || !textInput(s_places[e.site].name, r.prompt, e.query, sizeof(e.query)))
                    return true;
                continue;
            }
            if (r.action == 8) {
                locate(e, r);
                continue;
            }
            if (r.action == 9) {
                if (e.found && e.search == 3 && gpAdvManager) {
                    type_point pointTo(e.targetX,e.targetY,e.targetZ);
                    if (matchObject(gpGame->get_cell(pointTo),3) >= 0)
                        gpAdvManager->TeleportTo(who,pointTo,akSpellTraits[eSpellPortal].m_sample,
                                                 false,human,false);
                }
                return true;
            }
            if (!applyVisit(who, e, r))
                return true;
            if (human && r.prompt[0])
                NormalDialog(r.prompt, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            if (!r.action)
                return true;
        }
    }
    return true;
}
}
