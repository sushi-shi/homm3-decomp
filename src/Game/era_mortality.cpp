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
#include "era_henchmen.h"
#include "era_machines.h"
#include "era_commanders.h"
#include "era_night.h"
#include "era_achievements.h"
#include "army.h"
#include "cmbtmgr.h"
#include "sskilltraits.h"
#include "era_mortality.h"
#include "era_rule_host.h"
#include "era_skills.h"
#include "era_fate.h"
#include "era_ranks.h"
#include "era_classes.h"
#include "era_creatures.h"
#include "bridge.h"
#include "combatwindow.h"
#include "soundmgr.h"
#include "resourcemanager.h"
#include "era_balance.h"
#include "csprite.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

extern THeroSpecificAbility g_heroSpecificAbilitiesImp[kNumHeroes];

namespace Era {

static THeroSpecificAbility g_original[kNumHeroes];
static char g_details[kNumHeroes][420];
static char g_titles[kNumHeroes][80];

// Four narrow fields fit in one saved word. Zero always means the
// unmodified specialty. The two optional creature IDs are stored plus one.
static int pack(const RebirthResult& r)
{
    return (r.ability+1) | (r.subject << 4) | ((r.second+1) << 12) | ((r.upgrade+1) << 20);
}

// Line 118 adds 788 above the draws, so that they are never 0.
enum { DrawnOnce = 788 << 16 };

static bool valid(int kind, int subject, int second, int upgrade)
{
    switch (kind) {
    case eHeroAbilitySecondarySkill: return subject >= 0 && subject < kNumSecSkills;
    case eHeroAbilityCreature: return subject == eCreatureBallista || unitAvailable(subject);
    case eHeroAbilityResource: return subject >= 0 && subject < NUM_RESOURCES;
    case eHeroAbilitySpell: return subject >= 0 && subject < kNumSpells;
    case eHeroAbilityCreatureUpgrade: return unitAvailable(subject) && unitAvailable(second) && unitAvailable(upgrade);
    }
    return false;
}

static void reset(int id)
{
    if (g_heroSpecificAbilitiesImp[id].m_longText == g_details[id])
        g_heroSpecificAbilitiesImp[id] = g_original[id];
}

void restoreHeroes()
{
    for (int id = 0; id < kNumHeroes; ++id)
        reset(id);
}

void loadHero(int id)
{
    if (id < 0 || id >= kNumHeroes)
        return;
    reset(id);
    int flags = read(Reborn, id);
    if (!handles(onRebirth) || flags <= 0)
        return;
    int kind = (flags & 15)-1, subject = (flags >> 4) & 255;
    int second = ((flags >> 12) & 255)-1, upgrade = ((flags >> 20) & 255)-1;
    if (!valid(kind, subject, second, upgrade))
        return;
    THeroSpecificAbility& a = g_heroSpecificAbilitiesImp[id];
    g_original[id] = a;
    a.m_type = kind;
    a.m_subject = subject;
    a.m_creatureAttackBonus = a.m_creatureDefenseBonus = a.m_creatureDamageBonus = 0;
    a.m_upgradeAlternateSubject = TCreatureType(second);
    a.m_upgradeResult = TCreatureType(upgrade);
    RebornText e = { kind, subject };
    const char* name = NULL;
    if (kind == eHeroAbilitySecondarySkill)
        name = akSSkillTraits[subject].m_name;
    else if (kind == eHeroAbilityCreature || kind == eHeroAbilityCreatureUpgrade)
        name = GetArmyName(TCreatureType(subject));
    else if (kind == eHeroAbilityResource)
        name = gResourceNames[subject];
    else if (kind == eHeroAbilitySpell && subject >= 4)
        name = akSpellTraits[subject].m_name;
    if (name)
        strncpy(e.names[0], name, sizeof(e.names[0]) - 1);
    if (kind == eHeroAbilityCreatureUpgrade) {
        strncpy(e.names[1], GetArmyName(TCreatureType(second)), sizeof(e.names[1]) - 1);
        strncpy(e.names[2], GetArmyName(TCreatureType(upgrade)), sizeof(e.names[2]) - 1);
    }
    RebornTextResult r;
    memset(&r, 0, sizeof(r));
    emit(e, r);
    strncpy(g_details[id], r.text, sizeof(g_details[id]) - 1);
    a.m_longText = g_details[id];
    strncpy(g_titles[id], r.title, sizeof(g_titles[id]) - 1);
    a.m_shortText = a.m_mediumText = g_titles[id];
}

// Both sizes of the WoG specialty sheet have 357 frames. Keep the hero's
// original picture if only the shorter sheet of the base game is installed.
int specialtyPicture(int id)
{
    static int s_pictures = -1;
    if (id < 0 || id >= kNumHeroes)
        return id;
    const int picture = championPicture(id);
    if (picture == id)
        return id;
    if (s_pictures < 0) {
        CSprite* list = ResourceManager::GetSprite("un44.def");
        s_pictures = list ? list->GetNumFrames() : 0;
        ResourceManager::Dispose(list);
    }
    return s_pictures > picture ? picture : id;
}

void loadHeroes()
{
    if (handles(onRebirth))
        for (int id = 0; id < kNumHeroes; ++id)
            loadHero(id);
}

// Lines 184 to 254: the achievements, the assassins, the curses and every
// variable the scripts keep in a hero (w1 to w200). What they keep under a
// global name stays, such as the switch for Necromancy.
static void clearHistory(int id)
{
    // A replacement may reuse the same hero number. Its career and
    // follower start fresh. The player's accounts and sites survive.
    const Rules::Api* api = Rules::active();
    if (api) {
        api->expire(api->session, Rules::Hero, id);
        api->expire(api->session, Rules::Companion, id);
    }
    static const Field single[] = {RuleCredits, RulePractice, PrimaryCredit, ScholarPool, AssassinsHired, KarmicBattles,
        TavernScore, TavernDate, EstateChoice, EstateGift, GearDisabled, WarfareShown,
        SummonedWeek, HermitWealth, ChestHex};
    int i;
    for (i = 0; i < sizeof(single)/sizeof(single[0]); ++i)
        store(single[i], id, 0);
    for (i = 0; i < MeritCount; ++i)
        store(Achievements, id*16+i, 0);
    for (i = 0; i < 800; ++i)
        store(PersonalState, id*800+i, 0);
    // The weekly Estates draws (w5-w8) and mushroom skills (w20-w27)
    // belong to the old hero. No earlier skill should return on Monday.
    for (i = 0; i < 3; ++i)
        store(EstateGoods, id*3+i, 0);
    for (i = 0; i < kNumSecSkills; ++i)
        store(BorrowedSkill, id*kNumSecSkills+i, 0);
    store(CaveWeek, id*3, 0);
    // 48 WoG:87-104. Both -1 sentinels in w62/w63 are zero in the save.
    for (i = 0; i < 2; ++i) {
        store(RoguePlans, id*2+i, 0);
        store(CaveWeek, id*3+i+1, 0);
    }
    for (i = 0; i < 8; ++i)
        store(CaveGoods, id*8+i, 0);
    for (i = 0; i < 7; ++i)
        store(BannerOrdersSaved, id*7+i, 0);
    resetMachineHistory(id);
    liftFates(gpGame->GetHero(THeroID(id)));
    resetCommander(id);
    resetHench(id);
}

// Replay saved rolls first. Rejected proposals never change the hero and
// their rolls must not replace the four that define the accepted specialty.
static bool choose(const hero* who, int draws, RebirthResult& r)
{
    const int profession = akHeroTraits[who->id].m_class;
    if (unsigned(profession) >= kNumHeroClasses)
        return false;
    int i;
    Rebirth e = { profession, landMap(), unitAvailable(eCreatureDracolich), draws != 0 };
    for (i = 0; i < 4; ++i)
        e.draws[i] = (draws >> (4*i)) & 15;
    for (i = 0; i < 7; ++i)
        e.units[i] = gDwellingType[profession/2][i];
    for (i = 0; i < 28; ++i)
        e.banned[i] = gpGame->m_ssDisabled[i];
    for (i = 0; i < 27; ++i)
        e.unavailable[i] = gpGame->m_spellDisabledInfo[i];
    const THeroSpecificAbility& previous = akHeroSpecificAbilities[who->id];
    for (int attempt = 0; ; ++attempt) {
        e.fallback = attempt == 64;
        memset(&r, 0, sizeof(r));
        r.second = r.upgrade = r.spell = -1;
        if (!emit(e, r))
            return false;
        if (!draws && r.ability == previous.m_type && r.subject == previous.m_subject) {
            if (e.fallback)
                r.subject = r.draws[3] = WOOD;
            else
                r.retry = true;
        }
        if (!r.retry && valid(r.ability, r.subject, r.second, r.upgrade))
            return true;
        if (e.fallback)
            return false;
        e.again = false;
    }
}

static void specialize(hero* who, const RebirthResult& r)
{
    int draws = DrawnOnce;
    for (int i = 0; i < 4; ++i)
        draws |= r.draws[i] << (4*i);
    store(RebornDraws, who->id, draws);
    store(Reborn, who->id, pack(r));
    loadHero(who->id);
    if (r.spell >= 0)
        who->AddSpell(r.spell);
    if (r.ability == eHeroAbilitySecondarySkill && r.subject == eSecSkillFirstAid)
        who->GiveArtifact(type_artifact(eArtifactFirstAidTent), false, false);
    if (r.ability == eHeroAbilityCreature && r.subject == eCreatureBallista)
        who->GiveArtifact(type_artifact(eArtifactBallista), false, false);
}

// Keep the scenario's hero slot and portrait. Distinguish the successor
// from the original hero and earlier holders even on repeated defeats.
static void nameSuccessor(hero& who)
{
    static const char* first[] = {"Al","Bel","Cor","Da","El","Fen","Gal","Hal",
                                   "Is","Jen","Kal","Lor","Mor","Nor","Or","Ren"};
    static const char* last[] = {"rin","dan","ia","tha","ron","wen","iel","os",
                                  "ra","is","na","or","tar","eth","ian","yn"};
    int births = read(BirthCount, 0);
    births = births == INT_MAX ? 1 : births + 1;
    store(BirthCount, 0, births);
    const unsigned n = unsigned(births) + 37u * unsigned(who.id);
    sprintf(who.name, "%s%s %d", first[n % 16], last[(n / 16) % 16], births % 10000);
}

static bool replaceHero(hero* who)
{
    const int id = who->id;
    const int profession = akHeroTraits[id].m_class;
    RebirthResult r;
    if (!choose(who, 0, r))
        return false;
    int i;
    RebornSkills lesson = { profession, r.path, r.ability, r.subject };
    if (r.ability == eHeroAbilityCreature || r.ability == eHeroAbilityCreatureUpgrade)
        lesson.flags = akCreatureTypeTraits[r.subject].attributes & 7;
    if (r.ability == eHeroAbilitySpell)
        lesson.school = akSpellTraits[r.subject].m_school & 15;
    for (i = 0; i < kNumSecSkills; ++i)
        lesson.banned[i] = gpGame->m_ssDisabled[i];
    RebornSkillsResult skills = {{-1, -1}};
    if (!emit(lesson, skills))
        return false;

    for (i = 0; i < 7; ++i)
        clearRank(who->heroArmy, i, true);
    who->initialize(THeroID(id));
    nameSuccessor(*who);
    who->m_mapIdentifier = 0;
    who->lastWisdom = 0;
    who->last_magic_school_level = 0;
    who->iLevelSeed = static_cast<unsigned char>(Random(1, 255));
    who->patrolRadius = -1;
    who->experience = 0;
    gpGame->SetRandomHeroArmies(THeroID(id), false, false);
    who->clear_spellbook();
    who->remove_artifact(eArtifactBallista);
    who->remove_artifact(eArtifactFirstAidTent);

    for (i = 0; i < 4; ++i)
        who->SetPrimarySkill(i, r.primary[i]);
    specialize(who, r);
    if (r.path == 1 && !who->IsWieldingArtifact(eArtifactSpellbook))
        who->GiveArtifact(type_artifact(eArtifactSpellbook), false, false);

    store(WarfareShown, id, 0);
    memset(who->SSLevel, 0, sizeof(who->SSLevel));
    memset(who->SSOrder, 0, sizeof(who->SSOrder));
    who->numSSs = 0;
    for (i = 0; i < 2; ++i)
        if (skills.skill[i] >= 0)
            who->GiveSS(skills.skill[i], skills.mastery);
    return true;
}

bool revive(hero* who)
{
    if (!handles(onRebirth) || !who || who->id < 0 || who->id >= kNumHeroes ||
        who != gpGame->GetHero(who->id) || who->is_on_map() ||
        who->playerOwner >= 0 || !akHeroTraits[who->id].m_name)
        return false;
    if (!replaceHero(who))
        return false;
    clearHistory(who->id);
    // The replacement hero's visible Warfare skill is a new choice.
    if (handles(onWarfare))
        store(WarfareShown, who->id, warfareIcon(who));
    who->maxMobility = who->currMobility = who->GetMobility();
    who->mana = short(min(SHRT_MAX, who->GetMaxMana()));
    return true;
}

// A recruited outlaw may also carry a specialty between campaign maps.
static bool mortal() { return handles(onRebirth) && handles(onAuraNotice); }

// On a new campaign map, replace a newly forbidden specialty once.
// The carried hero retains level, owner, army and all other progress.
void returnHero(int id)
{
    if (unsigned(id) >= kNumHeroes || !mortal())
        return;
    const int draws = read(CarriedReborn, id);
    hero* who = gpGame->GetHero(THeroID(id));
    RebirthResult r;
    if (!draws || who->id != id || !choose(who, draws, r))
        return;
    specialize(who, r);
    // Line 571: a restarted map begins with the same draws.
    store(CarriedReborn, id, read(RebornDraws, id));
}

// The combat resolver calls this only for an actual defeat. A released
// hero must still be ownerless. Ignore LastEscape in older saved games.
void fallen(hero* who)
{
    if (who && who->playerOwner == NO_PLAYER && subscribed(onRebirth, "mortal_heroes"))
        revive(who);
}

static int subjectOf(const hero* who)
{
    if (!who || who->id < 0 || who->id >= kNumHeroes || !read(Reborn, who->id))
        return -1;
    const THeroSpecificAbility& a = akHeroSpecificAbilities[who->id];
    return a.m_type == eHeroAbilitySpell ? a.m_subject : -1;
}

// Lines 454 to 535, after everything else that happens before the first
// action.
void battleAuras(combatManager& battle)
{
    if (!handles(onBattleTraits))
        return;
    static const struct { const char* sound; int effect; } s_shows[4] = {
        {"WEAKNESS.82M", 56}, {"DISRUPTR.82M", 14}, {"CURSE.82M", 40}, {"MUCKMIRE.82M", 19}
    };
    for (int source = 0; source < 2; ++source) {
        int aura = subjectOf(battle.Heroes[source]);
        if (aura < 0 || aura >= 4)
            continue;
        bool affected[combatManager::NUM_SIDES][combatManager::MAX_COMBAT_ARMIES];
        memset(affected, 0, sizeof(affected));
        bool any = false;
        for (int side = 0; side < 2; ++side)
            for (int i = 0; i < battle.numArmies[side] && i < combatManager::MAX_COMBAT_ARMIES; ++i) {
                army& stack = battle.Armies[side][i];
                if (stack.numTroops < 1 || stack.armyType < 0)
                    continue;
                TCreatureTypeTraits& t = stack.sMonInfo;
                BattleTraits e = {stack.armyType, aura};
                BattleTraitsResult r = {t.attackSkill, t.defenseSkill, t.speed, t.damageLowBound, t.damageHighBound};
                if (emit(e, r) && r.speed >= 0 && r.low <= r.high) {
                    if (r.attack != t.attackSkill || r.defense != t.defenseSkill ||
                        r.speed != t.speed || r.high != t.damageHighBound)
                        any = affected[side][i] = true;
                    t.attackSkill = r.attack;
                    t.defenseSkill = r.defense;
                    stack.origSpeed += r.speed - t.speed;
                    t.speed = r.speed;
                    t.damageLowBound = r.low;
                    t.damageHighBound = r.high;
                }
            }
        if (!any || battle.IsQuickCombat())
            continue;
        AuraNotice notice = { aura };
        strncpy(notice.hero, battle.Heroes[source]->name, sizeof(notice.hero) - 1);
        AuraNoticeResult line;
        memset(&line, 0, sizeof(line));
        if (emit(notice, line) && line.text[0] && battle.mainWindow)
            battle.mainWindow->combat_message(line.text, true, false);
        launch_sample(s_shows[aura].sound);
        battle.ShowMassSpell(affected, s_shows[aura].effect, false);
    }
}

} // namespace Era
