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
#include "era_landmarks.h"
#include "era_sites.h"
#include "era_skills.h"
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

// WoG's buildings occupy nonzero subtypes of PYRAMID. Import only those
// rows. The game's own table continues to own ordinary adventure objects.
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
            kind != PYRAMID || id <= 0 || id >= 100)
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
static bool fits(NewmapCell* old, const type_point& point, int site)
{
    const CObjectType* shape = gpGame->worldMap.get_type(PYRAMID, site);
    if (!shape || shape->Width < 1 || shape->Width > 8 || shape->Height < 1 || shape->Height > 6)
        return false;
    int x0 = -1, y0 = -1;
    for (int y = 0; y < shape->Height && y0 < 0; ++y)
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
            if (part->GroundSet >= eTerrainWater || part->type == HERO ||
                (part->object_type_index != old->object_type_index && (!part->Passable || part->is_trigger)))
                return false;
        }
    }
    return true;
}

void placeLandmarks()
{
    if (!handles(onPlacement) || !handles(onLandmark))
        return;
    Placement e = {0};
    bool any = false;
    NewfullMap& map = gpGame->worldMap;
    for (int i = 1; i < 100; ++i) {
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
                int key = cell->type * 256 + (cell->type == CREATURE_BANK ? cell->objectIndex : 0);
                ++remaining[key];
                candidates.push_back(type_point(x, y, z));
            }
    for (i = 0; i < candidates.size(); ++i) {
        type_point pos = candidates[i];
        NewmapCell* cell = gpGame->get_cell(pos);
        int key = cell->type * 256 + (cell->type == CREATURE_BANK ? cell->objectIndex : 0);
        if (!cell->is_trigger || --remaining[key] < 1)
            continue;
        e.object = cell->type;
        e.subtype = cell->objectIndex;
        e.terrain = cell->GroundSet;
        e.roll = Random(0, 99);
        e.pick = Random(0, 65535);
        PlacementResult r = {0};
        if (emit(e, r) && r.landmark && e.available[r.landmark] && fits(cell, pos, r.landmark))
            replaceSite(cell, pos, PYRAMID, r.landmark, 0);
    }
}

static int subtype(const NewmapCell* cell)
{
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
                gpGame->GetHero(h)->SetSS(skill, value - 1);
                store(BorrowedSkill, key, 0);
            }
        }
}

static void portal(hero* who, bool human)
{
    std::vector<int> choices;
    for (int i = 0; i < gpGame->townPool.size(); ++i) {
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

static bool apply(hero* who, const Visit& e, const VisitResult& r)
{
    if (r.mana < 0 || r.mana > SHRT_MAX || r.movement < 0 ||
        who->experience > INT_MAX-r.experience)
        return false;
    for (int i = 0; i < 8; ++i) {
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
    if (r.artifact >= 0 && !who->GiveArtifact(TArtifact(r.artifact), r.remove < 0, false))
        return false;
    if (r.remove >= 0)
        who->remove_backpack_artifact(short(r.remove));
    if (r.spell >= 0)
        who->AddSpell(r.spell);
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
        store(PersonalState, (e.hero*100+e.site)*8+i, r.personal[i]);
    }
    for (i = 0; i < 4; ++i)
        if (r.power[i])
            who->AdjustPrimarySkill(i, r.power[i]);
    who->mana = short(r.mana);
    who->currMobility = r.movement;
    if (r.experience)
        who->GiveExperience(r.experience, true, e.human != 0);
    return true;
}

// The host retains all engine objects. Each choice gets a fresh snapshot.
// Only a finished decision commits changes to the hero and the world.
bool visitLandmark(hero* who, NewmapCell* cell, const type_point& point, bool human)
{
    if (!handles(onVisit) || !who || unsigned(who->playerOwner) >= kNumPlayers || !subtype(cell))
        return false;
    Visit e = {0};
    e.site = subtype(cell);
    e.x = point.x;
    e.y = point.y;
    e.z = point.z;
    e.terrain = cell->GroundSet;
    e.hero = who->id;
    e.player = who->playerOwner;
    e.human = human;
    e.day = gpGame->get_current_turn();
    e.week = (e.day-1)/7+1;
    e.expanded = unitAvailable(eCreatureDracolich);
    e.mithril = hasMithril();
    e.choice = -1;
    e.town = who->hero_class / 2;
    e.warfare = warfareIcon(who);
    if (read(LandmarkDay, e.site) != e.day) {
        store(LandmarkDay, e.site, e.day);
        store(LandmarkRoll, e.site, Random(0, 65535));
    }
    e.daily = read(LandmarkRoll, e.site);
    for (int j = 0; j < 16; ++j)
        e.roll[j] = Random(0, 65535);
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
        e.prices[j] = !t.m_name || t.m_disabled ||
            (j < kNumArtifacts && gpGame->reservedArtifactInfo[j]) ? -1 : t.m_cost;
    }
    for (int step = 0; step < 128; ++step) {
        VisitResult r = {0};
        r.skill = r.spell = r.remove = r.artifact = -1;
        e.spellbook = who->IsWieldingArtifact(eArtifactSpellbook);
        for (int slot = 0; slot < 7; ++slot) {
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
        for (int i = 0; i < 4; ++i) {
            e.power[i] = who->GetPrimarySkill(i);
            e.base[i] = innateSkill(who, i);
        }
        for (i = 0; i < kNumSecSkills; ++i)
            e.mastery[i] = who->SSLevel[i];
        for (i = 0; i < 8; ++i) {
            e.funds[i] = i < 7 ? gpGame->player[e.player].resources[i] : read(Mithril, e.player);
            r.state[i] = e.state[i] = read(LandmarkState, tile(point)*8+i);
            r.personal[i] = e.personal[i] = read(PersonalState, (e.hero*100+e.site)*8+i);
        }
        if (!emit(e, r))
            return true;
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
        } else {
            if (!apply(who, e, r))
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
