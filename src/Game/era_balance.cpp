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
#include "era_dwelling_types.h"
#include "era_balance.h"
#include "era_fate.h"
#include "era_career.h"
#include "era_commanders.h"
#include "era_sites.h"
#include "era_cells.h"
#include "era_options.h"
#include "era_ranks.h"
#include "era_skills.h"
#include "herotraits.h"
#include "bridge.h"
#include "era_setup.h"
#include "state.h"
#include "expansion.h"
#include "textresource.h"

#include <stdio.h>
#include <string.h>

extern THeroSpecificAbility g_heroSpecificAbilitiesImp[kNumHeroes];

namespace Era {
extern TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes];

static FactionPolicy s_policy;
static THeroSpecificAbility s_original[kNumHeroes];
static ChampionResult s_heroes[kNumHeroes];
static HeroNoteResult s_notes[kNumHeroes];
static int s_pictures[kNumHeroes];
static bool s_playing;
static bool s_changed;

const FactionPolicy& factionPolicy()
{
    return s_policy;
}

static bool allowed(const ChampionResult& r)
{
    switch (r.kind) {
    case -1: return r.detail[0] != 0;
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

// ES 788:107 clears the old picture. WoG's FindHeroSpecIcon then looks up
// the new specialty in the same order in un32.def and un44.def. An upgrade
// specialist shows the creature that the two starting kinds become.
static int rebornPicture(const THeroSpecificAbility& a, int fallback)
{
    // h3era.exe 0x799448, 0x7994B8, 0x7997CC and 0x7997F8. The game bug
    // fixes plugin exchanges Fireball and Inferno (0x79984C, 0x799850).
    static const short skills[] = {
        300, 0, 23, 302, 295, 3, 297, 304, 41, 299, 294, 13, 69, 4,
        145, 292, 305, 296, 301, 303, 293, 298, 102, 16, 26, 62, 20, 8
    };
    static const short creatures[] = {
        158, 159, 1, 160, 2, 161, 5, 162, 12, 163, 7, 164, 165, 166,
        167, 168, 17, 169, 21, 170, 31, 171, 19, 172, 22, 173, 174, 175,
        176, 177, 32, 178, 34, 179, 44, 180, 33, 181, 37, 182, 183, 184,
        51, 185, 53, 186, 48, 187, 50, 188, 55, 189, 49, 190, 155, 191,
        71, 192, 64, 193, 67, 194, 65, 195, 66, 196, 68, 197, 198, 199,
        87, 200, 80, 201, 83, 202, 203, 204, 82, 205, 86, 206, 207, 208,
        100, 209, 103, 210, 98, 211, 101, 212, 99, 213, 96, 214, 215, 149,
        113, 216, 114, 217, 116, 220, 117, 218, 112, 219, 119, 221, 222, 223,
        226, 129, 130, 131, 234, 235, 224, 225, 128, 231, 353, 228, 353, 230,
        353, 227, 353, 229, 232, 233, 236, 237, 238, 239, 147, 148, 240, 241,
        242, 243, 244, 245, 246, 247, 6, 248, 249, 356, 250, 251, 252, 253,
        254, 255, 256, 257, 258, 259, 260, 261, 262, 263, 264, 265, 266, 267,
        268, 269, 270, 271, 272, 273, 274, 275, 276, 277, 278, 279, 280, 281,
        282, 274, 275, 276, 277, 278, 279, 280, 281, 282, 283, 284, 285, 286, 355
    };
    static const short resources[] = {287, 38, 288, 60, 94, 111, 15};
    // The rebirth draws spell 15 through 26, or a curse with an explicit
    // picture (ES 788:395) in place of adventure spell 0 through 3.
    static const short spells[] = {138, 30, 315, 324, 45, 11, 63, 57, 73, 72, 313, 330};
    const unsigned subject = a.m_subject;
    switch (a.m_type) {
    case eHeroAbilitySecondarySkill:
        return subject < sizeof(skills)/sizeof(*skills) ? skills[subject] : fallback;
    case eHeroAbilityCreature:
    case eHeroAbilityCreatureUpgrade: {
        const unsigned unit = a.m_type == eHeroAbilityCreature ? subject : unsigned(a.m_upgradeResult);
        return unit < sizeof(creatures)/sizeof(*creatures) ? creatures[unit] : fallback;
    }
    case eHeroAbilityResource:
        return subject < sizeof(resources)/sizeof(*resources) ? resources[subject] : fallback;
    case eHeroAbilitySpell:
        if (subject <= 3)
            return 353;
        return subject >= 15 && subject <= 26 ? spells[subject - 15] : fallback;
    }
    return fallback;
}

// Use a specialist's original row for the replacement when a dry map
// forbids Logistics too. The scenario snapshot owns all three labels.
void adoptSkillSpecialty(int id, int skill)
{
    if (!s_changed || unsigned(id) >= kNumHeroes || unsigned(skill) >= kNumSecSkills)
        return;
    THeroSpecificAbility& a = g_heroSpecificAbilitiesImp[id];
    for (int i = 0; i < kNumHeroes; ++i)
        if (s_original[i].m_type == eHeroAbilitySecondarySkill && s_original[i].m_subject == skill) {
            a = s_original[i];
            return;
        }
    a.m_type = eHeroAbilitySecondarySkill;
    a.m_subject = skill;
}

int championPicture(int id)
{
    const THeroSpecificAbility& a = g_heroSpecificAbilitiesImp[id];
    if (handles(onRebirth) && read(Reborn, id))
        return rebornPicture(a, id);
    if (handles(onChampion) && s_pictures[id]>=0)
        return s_pictures[id];
    return a.m_type==eHeroAbilityWoG ? 155+a.m_subject : id;
}

// Advanced Classes brings its own names and descriptions of the specialties.
static void classTalents()
{
    static TSpreadsheetResource* s_sheet;
    if (!s_sheet)
        s_sheet = ResourceManager::ClassTable("HeroSpec.txt");
    if (!s_sheet || s_sheet->GetNumberOfRows() < kNumHeroes+2) {
        report("Advanced Classes: HeroSpec.txt is missing from the mod's archive");
        return;
    }
    for (int i=0; i<kNumHeroes; ++i) {
        const TSpreadsheetResource::TStringVector& row = s_sheet->GetRow(i+2);
        if (row.size() < 3)
            continue;
        g_heroSpecificAbilitiesImp[i].m_shortText = row[0];
        g_heroSpecificAbilitiesImp[i].m_mediumText = row[1];
        g_heroSpecificAbilitiesImp[i].m_longText = row[2];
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

static void applyChampion(THeroSpecificAbility& a, const ChampionResult& changed)
{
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

void configureBalance(bool loading)
{
    s_playing = loading;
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
    s_changed=plugins() || handles(onChampion) || handles(onSailingSkill);
    if (s_changed)
        memcpy(s_original,g_heroSpecificAbilitiesImp,sizeof(s_original));
    if (handles(onChampion) && advancedClasses())
        classTalents();
    // ERA clears WoG's replacements for Nagash and Jeddite on startup.
    if (!handles(onChampion))
        return;
    for (int i=0; i<kNumHeroes; ++i) {
        THeroSpecificAbility& a = g_heroSpecificAbilitiesImp[i];
        Champion event = {i};
        event.policy = s_policy;
        event.ability = a.m_type;
        event.subject = a.m_subject;
        ChampionResult& changed = s_heroes[i];
        memset(&changed,0,sizeof(changed));
        changed.kind = changed.alternate = changed.upgrade = changed.picture = -1;
        const bool handled = emit(event,changed);
        s_pictures[i] = handled ? changed.picture : -1;
        if (!handled || !allowed(changed)) {
            changed.afterMap = false;
            continue;
        }
        if (loading || !changed.afterMap)
            applyChampion(a,changed);
    }
}

void restoreBalance()
{
    if (s_changed)
        memcpy(g_heroSpecificAbilitiesImp,s_original,sizeof(s_original));
    s_changed=false;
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
    e.random = generatedMap();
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

static void addMachine(hero* who, int machine)
{
    const TArtifactSlot slot = TArtifactSlot(eArtifactSlotWarMachine1+machine);
    if (who->get_artifact(slot).type == eArtifactNone)
        who->equip_artifact(TArtifact(eArtifactBallista+machine),slot);
}

// The settings of the map follow, so its own skills, troops and spells for a hero win.
void presetHeroes()
{
    if (!handles(onHeroPreset))
        return;
    for (int id=0; id<kNumHeroes; ++id) {
        hero* who = gpGame->GetHero(THeroID(id));
        HeroPreset e = {id};
        e.absent = who->id != id;
        HeroPresetResult r = {{-1,-1,-1,-1,-1},{0},{-1,-1}};
        int i;
        for (i=0; i<4; ++i)
            r.primary[i] = who->GetStoredPrimarySkill(i);
        for (i=0; i<7; ++i) {
            r.unit[i] = e.absent ? -1 : who->heroArmy.armies[i];
            r.count[i] = e.absent ? 0 : who->heroArmy.numTroops[i];
        }
        r.mana = who->mana;
        r.grandmaster = -1;
        if (!emit(e,r))
            continue;
        if (!e.absent) {
            for (i=0; i<5; ++i)
                if (r.skill[i] >= 0)
                    setSkill(who,r.skill[i],r.level[i]);
            if (r.grandmaster >= 0)
                setCareerValue(id,r.grandmaster,2);
            if (r.commanderAbilities) {
                Commander npc;
                if (commanderState(who,npc)) {
                    npc.abilities |= r.commanderAbilities;
                    saveCommander(id,npc);
                }
            }
            for (i=0; i<2; ++i)
                if (r.spell[i] >= 0 && r.known[i])
                    who->SetSpellAccess(SpellID(r.spell[i]),true,true);
                else if (r.spell[i] >= 0)
                    who->ForgetSpell(SpellID(r.spell[i]));
        }
        // ReMagic initializes base stats even on unused hero records.
        for (i=0; i<4; ++i)
            if (who->GetStoredPrimarySkill(i) != r.primary[i])
                who->SetPrimarySkill(TPrimarySkill(i),r.primary[i]);
        who->mana = short(r.mana);
        if (e.absent)
            continue;
        if (r.book && who->get_artifact(eArtifactSlotSpellbook).type == eArtifactNone)
            who->equip_artifact(TArtifact(eArtifactSpellbook),eArtifactSlotSpellbook);
        for (i=0; i<3; ++i)
            if (r.machines[i])
                addMachine(who,i);
        for (i=0; i<7; ++i)
            if ((who->heroArmy.armies[i] != r.unit[i] || who->heroArmy.numTroops[i] != r.count[i]) &&
                (r.unit[i] < 0 || unitAvailable(r.unit[i]))) {
                who->heroArmy.armies[i] = r.count[i] ? TCreatureType(r.unit[i]) : eCreatureNone;
                who->heroArmy.numTroops[i] = r.unit[i] >= 0 ? r.count[i] : 0;
            }
    }
}

static void prepareHero(hero* who, int id, bool loading)
{
    HeroStart e = {id};
    e.loading = loading;
    e.policy = s_policy;
    e.random = generatedMap();
    e.owner = who->playerOwner;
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
            setSkill(who,i,0);
    for (i=0; i<kNumSecSkills; ++i)
        if (r.skill[i] && who->SSLevel[i] != r.skill[i])
            setSkill(who,i,r.skill[i]);
    for (i=0; i<kNumSpells; ++i)
        if ((r.spell[i] != 0) != who->is_in_spellbook(SpellID(i))) {
            if (r.spell[i])
                who->SetSpellAccess(SpellID(i),true,true);
            else
                who->ForgetSpell(SpellID(i));
        }
    for (i=0; i<3; ++i)
        if (r.machines[i])
            addMachine(who,i);
}

// "41 wog - rebalanced factions.erm", lines 442 to 482, and "11 wog - neutral town.erm", line 475.
static void bless(hero* who)
{
    enum { Days = 999 };
    LegacyBonus e = {who->id};
    e.policy = s_policy;
    LegacyBonusResult r = {0};
    if (!emit(e,r))
        return;
    if (r.mana)
        addFate(who,GainsMana,r.mana,Days);
    if (r.experience)
        addFate(who,GainsExperience,r.experience,Days);
    if (r.gold)
        addFate(who,GainsGold,r.gold,Days);
    if (r.movement)
        addFate(who,Hastened,r.movement,Days);
}

void prepareHeroes(bool loading)
{
    if (!handles(onHeroStart))
        return;
    for (int i=0; i<kNumHeroes; ++i) {
        hero* who = gpGame->GetHero(THeroID(i));
        if (who->id == i)
            prepareHero(who,i,loading);
    }
}

void startHeroes()
{
    s_playing = true;
    // OnAfterErmInited runs after the first day's movement has been calculated.
    if (handles(onChampion))
        for (int i=0; i<kNumHeroes; ++i)
            if (s_heroes[i].afterMap)
                applyChampion(g_heroSpecificAbilitiesImp[i],s_heroes[i]);
    prepareHeroes(false);
    grantCommanderSpecialties();
    if (handles(onLegacyBonus))
        for (int i=0; i<kNumHeroes; ++i) {
            hero* who = gpGame->GetHero(THeroID(i));
            if (who->id == i)
                bless(who);
        }
}

// "41 wog - rebalanced factions.erm", line 705: no hero upgrades a creature to
// itself, or to one that would be upgraded back to it.
int heroUpgrade(int unit, int upgrade)
{
    if (s_policy.heroes && upgrade != eCreatureNone &&
        (upgrade == unit || gpGame->get_upgraded_creature_type(TCreatureType(upgrade)) == unit))
        return eCreatureNone;
    return upgrade;
}

// Keep the entrance, pool index and owner. Different templates have
// different anchors. Only change the stock once the new footprint fits.
static bool convertSettlement(generator& home, int id)
{
    if (home.genClass != CREATURE_GENERATOR_1 || !unitAvailable(home.type[0]) ||
        home.mapX >= MAP_WIDTH || home.mapY >= MAP_HEIGHT || home.mapZ >= gpGame->GetNumMapLevels())
        return false;
    const type_point p(home.mapX,home.mapY,home.mapZ);
    NewmapCell* cell = gpGame->get_cell(p);
    Uncovered bare(cell);
    if (!cell->is_trigger || cell->type != CREATURE_GENERATOR_1 || cell->extraInfo != id ||
        cell->objectIndex != home.genType)
        return false;
    Settlement e = {home.genType};
    e.policy = s_policy;
    SettlementResult r = {-1,-1};
    if (!emit(e,r) || !unitAvailable(r.unit) || !dwellingCreatures(CREATURE_GENERATOR_1,r.site) ||
        !fitsSettlement(*cell,p,CREATURE_GENERATOR_1,r.site) ||
        !replaceSite(cell,p,CREATURE_GENERATOR_1,r.site,id))
        return false;
    home.remove_bonus();
    home.genType = short(r.site);
    home.type[0] = TCreatureType(r.unit);
    // Grow derives both stock and guards from the final creature, even
    // when an altar sells a messenger instead of its usual elemental.
    home.Grow(true);
    home.update_bonus();
    return true;
}

void setupSettlements()
{
    const SiteScan scan(SiteStageSettle);
    const bool remap = s_policy.neutral && handles(onSettlement);
    const bool adjust = scan.selected(CREATURE_GENERATOR_1);
    // A replacement may itself be a source in the reverse direction.
    // Visit each original pool entry exactly once.
    for (unsigned i = 0; i < gpGame->generatorPool.size(); ++i) {
        generator& home = gpGame->generatorPool[i];
        if (remap && convertSettlement(home,i))
            continue;
        if (adjust)
            scan.residents(home);
    }
}
}
