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
#include "advmgr.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "path.h"
#include "sskilltraits.h"
#include "spelldefs.h"
#include "era.h"
#include "era_sites.h"
#include "era_creatures.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {
static const hero* g_intruder;

void startSiege(hero* attacker, const town* site)
{
    g_intruder = veil() && site && site->townType == eTownNecropolis &&
        site->HasBuilding(SPECIAL_BUILDING_ID, false) ? attacker : NULL;
}

void endSiege(hero* attacker, hero* defender)
{
    g_intruder = NULL;
    if (veil()) {
        if (attacker)
            store(CoverExpiry, attacker->id, 0);
        if (defender)
            store(CoverExpiry, defender->id, 0);
    }
}

int siegePenalty(const hero* who)
{
    return who && who == g_intruder ? veilMorale() : 0;
}

bool covered(const hero* who)
{
    return veil() && who && read(CoverExpiry, who->id) > gpGame->get_current_turn();
}

static bool cover(int id, int player, int days, bool popup, CoverResult& r)
{
    int week = (gpGame->get_current_turn() - 1) / 7 + 1;
    Cover e = { read(CoverWeek, id) == week, (read(CoverVisitors, id) >> player) & 1,
                read(CoverKnown, player) != 0, days, popup };
    return emit(e, r);
}

bool visitCover(hero* who, const NewmapCell* cell, bool visible)
{
    if (!veil() || !who || who->playerOwner < 0 || !cell || cell->object_type_index < 0)
        return false;
    int id = cell->object_type_index;
    int owner = who->playerOwner;
    int day = gpGame->get_current_turn();
    int days = covered(who) ? read(CoverExpiry, who->id) - day : 0;
    CoverResult r = {0};
    if (!cover(id, owner, days, false, r))
        return false;
    store(CoverVisitors, id, read(CoverVisitors, id) | (1 << owner));
    store(CoverKnown, owner, 1);
    if (r.days) {
        store(CoverWeek, id, (day - 1) / 7 + 1);
        store(CoverExpiry, who->id, day + r.days);
    }
    if (visible && r.notice[0])
        NormalDialog(r.notice, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    return true;
}


static const CObjectType* templateFor(int kind, int subtype)
{
    if (kind < 0 || kind >= ADVENTURE_OBJECT_TRAIT_COUNT)
        return NULL;
    const std::vector<CObjectType>& choices = gpGame->worldMap.m_objectTypeTemplates[kind];
    for (int i = choices.size(); i-- > 0;)
        if (choices[i].Extra == subtype)
            return &choices[i];
    return NULL;
}

bool hasTemplate(int kind, int subtype)
{
    return templateFor(kind, subtype) != NULL;
}

// Replace one object in place. Its trigger stays put even when the new
// template has a different lower right corner. The old object ID remains
// stable for quests, saved site data and other overlapping objects.
bool replaceSite(NewmapCell* cell, const type_point& point, int kind, int subtype, int extra)
{
    NewfullMap& map = gpGame->worldMap;
    int id = cell->object_type_index;
    const CObjectType* shape = templateFor(kind, subtype);
    if (!shape || !cell->is_trigger || id < 0 || id >= map.Objects.size())
        return false;
    int atX = -1, atY = -1;
    for (int y = 0; y < shape->Height && atX < 0; ++y)
        for (int x = 0; x < shape->Width; ++x)
            if (shape->TriggerMask[CObjectType::_getBitPos(x, y)]) {
                atX = point.x + x;
                atY = point.y + y;
                break;
            }
    if (atX < 0 || atY < 0 || atX >= MAP_WIDTH || atY >= MAP_HEIGHT)
        return false;
    CObject& object = map.Objects[id];
    if (object.TypeID >= map.ObjectTypes.size())
        return false;
    const CObjectType& old = map.ObjectTypes[object.TypeID];
    for (y = 0; y < old.Height && y <= object.y; ++y) {
        for (int col = 0; col < old.Width && col <= object.x; ++col) {
            NewmapCell* part = map.cell(object.x - col, object.y - y, object.z);
            for (NewmapCell::TObjectCell* it = part->ObjectCellList.begin();
                 it != part->ObjectCellList.end(); ++it) {
                if (it->ObjectIndex == id) {
                    part->ObjectCellList.erase(it);
                    break;
                }
            }
            map.CalculateCellExtra(*part, false);
        }
    }
    object.x = (unsigned char)atX;
    object.y = (unsigned char)atY;
    object.extraInfo = extra;
    map.setObjectType(&object, kind, subtype, -1);
    map.PlaceObject(id, true);
    return true;
}

bool seedSites()
{
    return handles(onCorpse) || handles(onObelisk);
}

void seedSite(NewmapCell* cell, const type_point& point)
{
    if (cell->type == DEAD_GUY && handles(onCorpse)) {
        Corpse e = { Random(0, 99) };
        CorpseResult r = {0};
        if (emit(e, r) && r.quality) {
            int id = randomArtifact(1 << r.quality, false);
            if (id >= 0)
                cell->SetSkeleton(cell->GetItemId(), true, TArtifact(id));
        }
    }
    if (cell->type == OBELISK && handles(onObelisk)) {
        Obelisk e = { landMap(), Random(0, 31) };
        ObeliskResult r = { -1 };
        if (!emit(e, r) || r.lesson < 0)
            return;
        ExtraInfoUnion info;
        info.extraInfo = 0;
        bool primary = r.lesson < 4;
        info.SetScholar(primary ? const_scholar_primary_skill : const_scholar_secondary_skill,
                        TPrimarySkill(primary ? r.lesson : 0),
                        TSecondarySkill(primary ? 0 : r.lesson - 4), eSpellNone);
        replaceSite(cell, point, SCHOLAR, 0, info.extraInfo);
    }
}

// The guardian's description and bonuses live for a single visit, including
// quick combat. The stack copy owns the mutable hit points and charges.
static const GuardianResult* g_guard;
static std::string g_guardDescription;

bool skeleton(hero* who, NewmapCell* cell, const type_point& point)
{
    if (!handles(onGuardian) || !cell->SkeletonHasTreasure())
        return true;
    int item = cell->GetSkeletonArtifact();
    if (item < 0 || item >= kNumArtifacts)
        return true;
    int kind = akArtifactTraits[item].m_class;
    int quality = kind == ArtifactClassMajor ? 3 : kind == ArtifactClassMinor ? 2 : 1;
    Guardian e = { quality, gpGame->sSetup.difficulty, gpGame->get_current_turn() };
    GuardianResult r = { -1 };
    if (!emit(e, r) || !unitAvailable(r.monster) || !r.hp || r.minimum > r.maximum)
        return true;
    NormalDialog(r.prompt, NORMAL_DIALOG_YESNO, -1, -1, RES_MONSTER,
                 r.monster, RES_ARTIFACT, item, -1, 0, -1, 0);
    if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
        return false;
    int number = 1;
    g_guard = &r;
    int winner = gpAdvManager->CombatMonsterEvent(who, TCreatureType(r.monster), &number,
        cell, point, eCreatureNone, 0, 0, eCreatureNone, 0, 0);
    g_guard = NULL;
    return winner == COMBAT_WINNER_LEFT;
}

static void abilities(army& stack)
{
    if (g_guard->free)
        stack.sMonInfo.attributes |= creatureFreeAttack;
    if (g_guard->twice)
        stack.sMonInfo.attributes |= creatureTwoAttacks;
    if (g_guard->around)
        stack.sMonInfo.attributes |= creatureMultiHeaded;
    stack.sMonInfo.special_ability = g_guardDescription.c_str();
}

void guard(army& stack)
{
    if (!g_guard || stack.group != 1 || stack.index != 0 || stack.armyType != g_guard->monster)
        return;
    g_guardDescription = stack.sMonInfo.special_ability ? stack.sMonInfo.special_ability : "";
    g_guardDescription += g_guard->description;
    stack.sMonInfo.attackSkill = g_guard->attack;
    stack.sMonInfo.defenseSkill = g_guard->defense;
    stack.sMonInfo.speed = g_guard->speed;
    stack.sMonInfo.hitPoints = g_guard->hp;
    stack.sMonInfo.damageLowBound = g_guard->minimum;
    stack.sMonInfo.damageHighBound = g_guard->maximum;
    stack.sMonInfo.m_numSpells = g_guard->spells;
    stack.retaliationCount = g_guard->counters;
    abilities(stack);
}

void reinforce(army* who)
{
    if (!g_guard || !who || who->group != 1 || who->index ||
        who->armyType != g_guard->monster || who->numTroops <= 0 ||
        who->sMonInfo.m_numSpells <= 0 || who->IsIncapacitated())
        return;
    Reinforce e = { who->sMonInfo.hitPoints - who->residualDamage, who->sMonInfo.m_numSpells };
    ReinforceResult r = { -1 };
    if (!emit(e, r) || !r.count || !unitAvailable(r.creature))
        return;
    combatManager& battle = *gpCombatManager;
    for (int distance = 1; distance <= 2; ++distance)
        for (int dir = 0; dir < COMBAT_DIRECTION_COUNT; ++dir) {
            int hex = who->gridIndex;
            for (int n = 0; n < distance && combatManager::ValidHex(hex); ++n)
                hex = GetAdjacentCellIndexNoArmy(hex, dir);
            if (!combatManager::ValidHex(hex) || combatManager::InInvisibleColumn(hex) ||
                !who->CanFit(hex, 0, NULL))
                continue;
            army* added = battle.AddArmy(1, r.creature, r.count, hex, creatureSummoned, 1);
            if (added) {
                abilities(*added);
                if (!battle.IsQuickCombat() && battle.mainWindow)
                    battle.mainWindow->combat_message(r.notice, true, false);
                --who->sMonInfo.m_numSpells;
                return;
            }
        }
    --who->sMonInfo.m_numSpells;
}

static int siteKind(const NewmapCell* cell)
{
    switch (cell->type) {
    case MYSTICAL_GARDEN: return 0;
    case WATER_WHEEL: return 1;
    case WINDMILL: return 2;
    default: return -1;
    }
}

bool harvest(NewmapCell* cell, int visitor, bool visible)
{
    if (!handles(onHarvest) || !cell || !cell->is_trigger || cell->object_type_index < 0)
        return false;
    int id = cell->object_type_index;
    int owner = read(SiteOwner, id) - 1;
    if (owner < -1 || owner >= kNumPlayers || visitor < -1 || visitor >= kNumPlayers)
        return false;
    Harvest e = { siteKind(cell), visitor, owner, owner >= 0 && gpGame->playerDead[owner],
        owner >= 0 && visitor >= 0 && gpGame->OnSameTeam(owner, visitor) };
    switch (e.site) {
    case 0:
        e.resource = cell->GetGardenResource();
        e.amount = cell->GardenIsFull() ? (e.resource == GOLD ? 500 : 5) : 0;
        break;
    case 1:
        e.resource = GOLD;
        e.amount = cell->get_wheel_gold();
        break;
    case 2:
        e.resource = cell->get_windmill_resource();
        e.amount = cell->get_windmill_amount();
        break;
    default: return false;
    }
    HarvestResult r = { owner };
    if (!emit(e, r) || (r.owner >= 0 && r.owner != owner && r.owner != visitor))
        return false;
    store(SiteOwner, id, r.owner + 1);
    if (visitor >= 0) {
        if (e.site == 0)
            gpGame->player[visitor].MysticalGardenFlags |= 1UL << cell->GetItemId();
        else
            cell->SetCellVisited(visitor);
    }
    bool paid = false;
    if (r.deliver && r.owner >= 0 && e.resource >= 0 && e.resource < NUM_RESOURCES && e.amount) {
        long& stock = gpGame->player[r.owner].resources[e.resource];
        if (stock <= INT_MAX - e.amount) {
            stock += e.amount;
            paid = true;
            if (e.site == 0)
                cell->SetGardenEmpty();
            else if (e.site == 1)
                cell->set_wheel_gold(0);
            else
                cell->set_windmill(EGameResource(e.resource), 0);
        }
    }
    if (visible && r.notice[0])
        NormalDialog(r.notice, NORMAL_DIALOG_DEFAULT, -1, -1, paid ? e.resource : -1,
                     paid ? e.amount : 0, -1, 0, -1, 0, -1, 0);
    return true;
}

static bool subject(const NewmapCell* cell, Scholar& e)
{
    e.kind = cell->GetScholarAward();
    const char* name = NULL;
    if (e.kind == const_scholar_primary_skill) {
        e.topic = cell->GetScholarPrimarySkill();
        if (e.topic < 0 || e.topic >= kNumPrimarySkills)
            return false;
        name = gStatNames[e.topic];
    } else if (e.kind == const_scholar_secondary_skill) {
        e.topic = cell->GetScholarSecondarySkill();
        if (e.topic < 0 || e.topic >= kNumSecSkills)
            return false;
        name = akSSkillTraits[e.topic].m_name;
    } else if (e.kind == const_scholar_spell) {
        e.topic = cell->GetScholarSpell();
        if (e.topic < 0 || e.topic >= kNumSpells)
            return false;
        name = akSpellTraits[e.topic].m_name;
        e.level = akSpellTraits[e.topic].m_level;
    } else {
        return false;
    }
    if (name)
        strncpy(e.name, name, sizeof(e.name) - 1);
    return true;
}

Lesson scholar(hero* who, NewmapCell* cell, bool ask)
{
    if (!handles(onScholar) || who->playerOwner < 0 || !gpGame->IsHuman(who->playerOwner))
        return StandardLesson;
    Scholar e = {0};
    if (!subject(cell, e))
        return StandardLesson;
    long& gold = gpGame->player[who->playerOwner].resources[GOLD];
    e.gold = gold;
    e.discount = discount(who);
    e.wisdom = who->SSLevel[eSecSkillWisdom];
    e.book = who->IsWieldingArtifact(eArtifactSpellbook);
    e.full = who->numSSs >= maxSkills();
    if (e.kind == const_scholar_secondary_skill)
        e.mastery = who->SSLevel[e.topic];
    if (e.kind == const_scholar_spell)
        e.known = who->is_in_spellbook(SpellID(e.topic));
    ScholarResult r = {0};
    if (!emit(e, r))
        return StandardLesson;
    int id = cell->object_type_index;
    if (id >= 0)
        store(ScholarSeen, id, read(ScholarSeen, id) | (1 << who->playerOwner));
    if (ask && r.prompt[0]) {
        NormalDialog(r.prompt, r.learn ? NORMAL_DIALOG_YESNO : NORMAL_DIALOG_DEFAULT, -1, -1,
                     GOLD, -r.price, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return Stay;
    }
    if (!r.learn || gold < r.price)
        return Stay;
    if (e.kind == const_scholar_primary_skill)
        who->AdjustPrimarySkill(e.topic, 1);
    else if (e.kind == const_scholar_secondary_skill) {
        if (!who->GiveSS(e.topic, 1))
            return Stay;
    } else {
        if (e.known || !e.book || e.wisdom + 2 < e.level)
            return Stay;
        who->AddSpell(SpellID(e.topic));
    }
    gold -= r.price;
    return Learned;
}

void siteHint(const NewmapCell* cell, int player, bool popup)
{
    if (!cell || !cell->is_trigger || cell->object_type_index < 0 || player < 0 || player >= kNumPlayers)
        return;
    int id = cell->object_type_index;
    if (veil() && cell->type == COVER_OF_DARKNESS) {
        CoverResult info = {0};
        if (cover(id, player, 0, popup, info) && info.hint[0])
            strcpy(gText, info.hint);
        return;
    }
    const char* suffix = NULL;
    ScholarResult r = {0};
    if (handles(onHarvest) && siteKind(cell) >= 0) {
        int owner = read(SiteOwner, id) - 1;
        if (owner >= 0 && owner < kNumPlayers && !gpGame->playerDead[owner])
            suffix = gColors[owner];
    } else if (popup && handles(onScholar) && cell->type == SCHOLAR &&
               (read(ScholarSeen, id) & (1 << player))) {
        Scholar e = {0};
        if (subject(cell, e) && emit(e, r))
            suffix = r.hint;
    }
    if (suffix && *suffix && strlen(gText) + strlen(suffix) + 4 < sizeof(gText)) {
        strcat(gText, popup ? "\n" : " - ");
        strcat(gText, suffix);
    }
}
}
