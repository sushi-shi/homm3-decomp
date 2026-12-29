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
#include "events.h"
#include "era_commanders.h"
#include "era_creatures.h"
#include "era_classes.h"
#include "era_achievements.h"
#include "era_fate.h"
#include "era_merit_windows.h"
#include "army.h"
#include "cmbtmgr.h"
#include "spelldefs.h"
#include "combatwindow.h"
#include "soundmgr.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

static bool eligible(const hero* who)
{
    return handles(onAchievement) && who && who->id >= 0 && who->id < kNumHeroes &&
           who->playerOwner >= 0 && who->playerOwner < kNumPlayers;
}

static int key(const hero* who, Merit kind)
{
    return who->id * 16 + kind;
}

static bool evaluate(const hero* who, Merit kind, AchievementResult& r, int gain, int roll, bool detail,
                     int amount = 0)
{
    if (!eligible(who) || kind < 0 || kind >= MeritCount)
        return false;
    Achievement e = {kind};
    strncpy(e.hero, who->name, sizeof(e.hero)-1);
    e.progress = read(Achievements, key(who, kind));
    e.gain = gain;
    e.human = gpGame->IsHuman(who->playerOwner);
    e.difficulty = gpGame->sSetup.difficulty;
    e.roll = roll;
    e.detail = detail;
    e.amount = amount;
    return emit(e, r);
}

int merit(const hero* who, Merit kind)
{
    if (!eligible(who) || !read(Achievements, key(who, kind)))
        return 0;
    AchievementResult r = {0};
    return evaluate(who, kind, r, 0, 0, false) ? r.effect : 0;
}

// Lines 192 to 213: the first two ranks do not stop the player. The panel of the
// map tells of them for three seconds.
static void noteRank(const hero* who, Merit kind, int resource, const AchievementResult& r)
{
    if (kind == TreasureHunter)
        showNotice(r.message,
                   NoticePicture(akHeroTraits[who->portrait].m_large_portrait_name, 0, r.captions[0]),
                   NoticePicture("opt7600.def", 1, r.captions[1]), 3000);
    else
        showNotice(r.message, NoticePicture("opt7601.def", 1, r.captions[0]),
                   NoticePicture("RESOURCE.def", resource, r.captions[1]), 3000);
}

void achieve(hero* who, Merit kind, bool announce, int gain, int resource, int amount)
{
    AchievementResult r = {0};
    if (!evaluate(who, kind, r, gain, 0, false, amount))
        return;
    const bool human = announce && gpGame->IsHuman(who->playerOwner);
    store(Achievements, key(who, kind), r.progress);
    if (r.increase && kind == WisdomSeeker)
        who->AdjustPrimarySkill(ePriSkillKnowledge, 1);
    if (r.increase && kind == Courier)
        addFate(who, Hastened, r.effect, 999);
    if (!human)
        return;
    if (r.increase && r.panel)
        noteRank(who, kind, resource, r);
    else if (r.increase)
        showAward(who, kind, r);
    else if (r.message[0])
        NormalDialog(r.message, NORMAL_DIALOG_DEFAULT);
}

void achievements(hero* who)
{
    AchievementResult cards[MeritCount] = {{0}};
    for (int i = 0; i < MeritCount; ++i)
        if (!evaluate(who, Merit(i), cards[i], 0, 0, true))
            return;
    showMerits(who, cards);
}

static Merit faction(int unit)
{
    int town = unitAvailable(unit) ? akCreatureTypeTraits[unit].townType : -1;
    return town >= 0 && town < kNumTownTypes ? Merit(Punisher + town/3) : MeritCount;
}

void defeatedMonsters(hero* who, int unit, int count, bool announce)
{
    if (!eligible(who) || faction(unit) == MeritCount)
        return;
    int value = akCreatureTypeTraits[unit].baseFightValue;
    if (count > 0 && value > 0)
        achieve(who, faction(unit), announce, count > INT_MAX/value ? INT_MAX : count*value);
}

// The places of one kind that a hero has used, one bit for each.
static bool g_catapultUsed, g_catapultAgain;

// What a battle leaves for its later moments: the raider's speed, the enemy of
// the wild creatures, and the lines for the first round.
struct Opening {
    int raid;
    int rage;
    Merit fury;
    bool dragon;
};
static Opening g_opening;

void battleMerits(combatManager& battle, const type_point& pos)
{
    g_catapultUsed = g_catapultAgain = false;
    memset(&g_opening, 0, sizeof(g_opening));
    g_opening.fury = MeritCount;
    if (!handles(onAchievement))
        return;
    NewmapCell* tile = pos.x >= 0 && pos.x < MAP_WIDTH && pos.y >= 0 && pos.y < MAP_HEIGHT &&
        pos.z >= 0 && pos.z < gpGame->GetNumMapLevels() ? gpGame->get_cell(pos) : NULL;
    g_opening.raid = tile && tile->type == CREATURE_BANK && (tile->objectIndex < 13 || tile->objectIndex > 16)
        ? merit(battle.Heroes[0], Raider) : 0;
    g_opening.rage = tile && tile->type == MONSTER && faction(tile->objectIndex) != MeritCount ?
        merit(battle.Heroes[0], faction(tile->objectIndex)) : 0;
    if (g_opening.rage)
        g_opening.fury = faction(tile->objectIndex);
}

static void battleLog(const char* text)
{
    if (text[0] && !gpCombatManager->IsQuickCombat() && gpCombatManager->mainWindow)
        gpCombatManager->mainWindow->combat_message(text, true, false);
}

static void announce(Merit kind)
{
    Achievement e = {kind};
    AchievementResult r = {0};
    if (emit(e, r))
        battleLog(r.note);
}

// Lines 357 to 426 and 652 to 691, as the field opens. The first stack has been
// chosen by then.
void drawMerits(combatManager& battle)
{
    if (!handles(onAchievement))
        return;
    // ES_PlayAnimationOnMultipleStacks (lines 908 to 920), also used by battleAuras:
    // ERM skips fixed slots 20 and 41 to pack each side's 21 records into 20 flags.
    // The last deployed stack still gets its flag.
    typedef bool Marks[combatManager::NUM_SIDES][combatManager::MAX_COMBAT_ARMIES];
    Marks dragons, furious;
    memset(dragons, 0, sizeof(dragons));
    memset(furious, 0, sizeof(furious));
    int i;
    for (int side = 0; side < 2; ++side) {
        const int fear = merit(battle.Heroes[1-side], Dragonbane);
        for (i = 0; fear && i < battle.numArmies[side] && i < combatManager::MAX_COMBAT_ARMIES; ++i) {
            army& a = battle.Armies[side][i];
            if (a.numTroops < 1 || !a.Is(creatureDragon) || !a.Is(creatureAlive))
                continue;
            TCreatureTypeTraits& t = a.sMonInfo;
            const int speed = max(1, t.speed - fear);
            a.origSpeed += speed - t.speed;
            t.speed = speed;
            t.defenseSkill = max(0, t.defenseSkill - fear);
            dragons[side][i] = g_opening.dragon = true;
        }
    }
    const bool visible = !battle.IsQuickCombat();
    if (visible && g_opening.dragon) {
        launch_sample("WEAKNESS.82M");
        battle.ShowMassSpell(dragons, 19, false);
    }
    // Lines 672-689. Only a human attacker changes neutral stacks. The
    // visible sound and mass effect still run for an empty target list.
    const bool enrage = g_opening.rage && battle.IsHuman[COMBAT_ATTACKER];
    for (i = 0; enrage && i < battle.numArmies[1] && i < combatManager::MAX_COMBAT_ARMIES; ++i) {
        army& a = battle.Armies[1][i];
        if (a.numTroops < 1 || a.armyType < 0)
            continue;
        a.sMonInfo.attackSkill += g_opening.rage;
        a.sMonInfo.defenseSkill = max(0, a.sMonInfo.defenseSkill - g_opening.rage);
        furious[1][i] = true;
    }
    if (visible && g_opening.rage) {
        launch_sample("FRENZY.82M");
        battle.ShowMassSpell(furious, 28, false);
    }
}

// Lines 465 to 480. A raider's troops are not faster while they are placed.
void raidersHurry(combatManager& battle)
{
    if (!handles(onAchievement))
        return;
    for (int i = 0; g_opening.raid && i < battle.numArmies[0]; ++i) {
        army& a = battle.Armies[0][i];
        if (a.numTroops > 0 && a.armyType >= 0) {
            a.sMonInfo.speed += g_opening.raid;
            a.origSpeed += g_opening.raid;
        }
    }
}

// Lines 428 and 693, in the first round.
void meritNotes()
{
    if (!handles(onAchievement))
        return;
    if (g_opening.dragon)
        announce(Dragonbane);
    if (g_opening.fury != MeritCount)
        announce(g_opening.fury);
}

static bool trigger(const hero* who, Merit kind)
{
    if (!merit(who, kind))
        return false;
    AchievementResult r = {0};
    if (!evaluate(who, kind, r, 0, SRandom(0, 99), false) || !r.trigger)
        return false;
    battleLog(r.note);
    return true;
}

void nextRound(combatManager& battle)
{
    g_catapultUsed = g_catapultAgain = false;
    if (!handles(onAchievement) || !battle.Heroes[0])
        return;
    // Each side rolls against the other hero's own effective Witcher rank.
    const int chances[2] = {merit(battle.Heroes[1], Witcher), merit(battle.Heroes[0], Witcher)};
    army* targets[2] = {NULL, NULL};
    int side;
    for (side = 0; side < 2; ++side) {
        if (!chances[side] || chances[side] <= SRandom(0, 99))
            continue;
        int n = 0;
        army* available[combatManager::MAX_COMBAT_ARMIES+1];
        for (int i = 0; i < battle.numArmies[side]; ++i) {
            army& a = battle.Armies[side][i];
            if (a.armyType >= 0 && a.numTroops > 0)
                available[n++] = &a;
        }
        targets[side] = n ? available[SRandom(0, n-1)] : NULL;
    }
    for (side = 0; side < 2; ++side) {
        army* target = targets[side];
        if (!target)
            continue;
        target->SetSpellInfluence(eSpellDisease, 3, eMasteryExpert, NULL);
        if (!battle.IsQuickCombat() && battle.mainWindow) {
            announce(Witcher);
            launch_sample("Disease.wav");
            battle.SpellEffect(eSpellEffectDisease, target, combatManager::DEFAULT_FRAME_DELAY, false);
        }
    }
}

// Before each shot of the catapult (line 944), though only one in a round counts.
void catapultChance()
{
    g_catapultAgain = !g_catapultUsed && trigger(gpCombatManager->Heroes[0], Invader);
}

bool catapultBonus()
{
    const bool again = g_catapultAgain;
    g_catapultAgain = false;
    if (again)
        g_catapultUsed = true;
    return again;
}

// Before the shot of a tower counts.
void towerHit(army* target)
{
    // Towers do not poison war machines.
    if (!unitAvailable(target->armyType) ||
        (target->armyType >= eCreatureCatapult && target->armyType <= eCreatureAmmoCart) ||
        !trigger(gpCombatManager->Heroes[1], Defender))
        return;
    target->SetSpellInfluence(eSpellPoison, target->get_spell_time(eSpellPoison)+1, eMasteryNone, NULL);
    if (gpCombatManager->IsQuickCombat())
        return;
    launch_sample("POISON.wav");
    gpCombatManager->SpellEffect(eSpellEffectPoison, target, combatManager::DEFAULT_FRAME_DELAY, false);
}

bool fear(army* stack)
{
    const int side = stack ? stack->get_controlling_side() : 0;
    return stack && gpCombatManager->Heroes[0] && gpCombatManager->Heroes[1] && stack->Is(creatureAlive) &&
        !stack->Is(creatureDone) && stack->sMonInfo.baseFightValue <
            (unitAvailable(eCreatureBloodDragon) ?
                akCreatureTypeTraits[eCreatureBloodDragon].baseFightValue : 12000) &&
        trigger(gpCombatManager->Heroes[1 - side], Slayer);
}

} // namespace Era
