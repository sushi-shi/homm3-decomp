#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "army.h"
#include "creaturetype.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "misc.h"
#include "era.h"
#include "era_repairs.h"
#include "era_challenge.h"
#include "era_difficulty.h"
#include "era_mastery.h"
#include "era_engineering.h"
#include "era_officers.h"
#include "era_field_training.h"
#include "era_machines.h"
#include "era_instinct.h"
#include "era_commanders.h"
#include "era_battle.h"
#include "era_magic.h"
#include "era_ranks.h"
#include "herospec.h"
#include "artifact.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "era_creatures.h"
#include "bridge.h"
#include "state.h"
#include "hero.h"
#include "town.h"
#include "mapcell.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

namespace Era {
static void replace(std::string& line, const char* key, const char* value)
{
    size_t pos = line.find(key);
    if (pos != std::string::npos)
        line.replace(pos, strlen(key), value);
}

static void show(const army* stack, const char* text, TSpellEffectID effect, int health = 0)
{
    if (!text[0] || !gpCombatManager || gpCombatManager->IsQuickCombat() || !gpCombatManager->mainWindow)
        return;
    std::string line = text;
    char amount[16];
    sprintf(amount, "%d", health);
    const char* name = stack->GetName();
    replace(line, "@mon@", name);
    replace(line, "@halfling@", name);
    replace(line, "@flesheater@", name);
    replace(line, "@cutthroat@", name);
    replace(line, "@hp@", amount);
    gpCombatManager->mainWindow->combat_message(line.c_str(), true, false);
    if (effect != eSpellEffectNone)
        gpCombatManager->SpellEffect(effect, const_cast<army*>(stack), 100, false);
}

static bool succeeds(int percent)
{
    return percent > 0 && SRandom(0, 99) < percent;
}

static int life(int count, int hp, int lost)
{
    if (count <= 0 || hp <= 0)
        return 0;
    if (count > INT_MAX / hp)
        return INT_MAX;
    return count * hp > lost ? count * hp - lost : 0;
}

static int remaining(const army* stack)
{
    return life(stack->numTroops, stack->sMonInfo.hitPoints, stack->residualDamage);
}

const char* battlefield(combatManager& battle, const type_point& point, const char* standard)
{
    if (!handles(onBattlefield) || !point.is_valid())
        return standard;
    NewmapCell* tile = gpGame->get_cell(point);
    Battlefield e = {tile->type, tile->objectIndex, tile->GroundSet, battle.m_magicTerrain,
                     battle.Heroes[1] != NULL && battle.iPlayer[1] >= 0, battle.combatTown != NULL, battle.IsQuickCombat()};
    BattlefieldResult r = {0};
    if (!emit(e,r) || !r.stem[0] || strspn(r.stem, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") != strlen(r.stem))
        return standard;
    static char files[101][13];
    int count = 0;
    for (int i = -1; i < 100; ++i) {
        char file[20];
        if (i < 0)
            sprintf(file, "Bk%s.pcx", r.stem);
        else
            sprintf(file, "Bk%s%d.pcx", r.stem, i);
        if (bitmapAvailable(file))
            strcpy(files[count++], file);
    }
    if (!count)
        return standard;
    Backdrop choice = { count, tile->GroundIndex & 255, Random(0,count-1) };
    BackdropResult pick = {0};
    if (!emit(choice,pick) || pick.index >= count)
        return standard;
    return files[pick.index];
}

int armor(const army* who, const army* enemy, int defense, bool ranged)
{
    defense = machineArmor(enemy,commanderDefense(enemy, defense));
    if (enemy) defense = monsterArmor(enemy->armyType,defense);
    if (!handles(onDefense) || !enemy || (enemy->armyType != eCreatureLightCrossbowman &&
        enemy->armyType != eCreatureHeavyCrossbowman))
        return defense;
    Defense e = {who->armyType, enemy->armyType, defense, ranged};
    DefenseResult r = {defense};
    return emit(e,r) ? r.value : defense;
}

static int influence(const army* team, SpellID spell)
{
    return team->get_spell_time(spell) ? int(team->get_spell_level(spell)) : -1;
}

void shootThrough(army* who, int aim)
{
    if (!handles(onBolt) || !who || who->armyType != eCreatureHeavyCrossbowman ||
        !gpCombatManager || !combatManager::ValidHex(aim) || !combatManager::ValidHex(who->gridIndex))
        return;
    combatManager& battle = *gpCombatManager;
    army* front = battle.cell[aim].get_army();
    if (!front)
        return;
    Bolt shot = {who->gridIndex, aim};
    BoltResult line = {-1};
    if (!emit(shot,line) || !combatManager::ValidHex(line.hex) || combatManager::InInvisibleColumn(line.hex))
        return;
    army* target = battle.cell[line.hex].get_army();
    if (!target || target == front || target->group == who->group || target->numTroops < 1)
        return;
    hero* leader = battle.Heroes[who->group];
    Piercing e = {who->sMonInfo.attackSkill, target->sMonInfo.defenseSkill, who->numTroops,
                  leader ? leader->SSLevel[eSecSkillArchery] : 0,
                  leader && leader->IsWieldingArtifact(TArtifact(60)),
                  leader && leader->IsWieldingArtifact(TArtifact(61)),
                  leader && leader->IsWieldingArtifact(TArtifact(62)),
                  influence(who, eSpellBless), influence(who, eSpellCurse),
                  influence(target, eSpellAirShield), influence(front,eSpellAirShield) > 0};
    PiercingResult r = {0};
    if (emit(e,r) && r.damage > 0) {
        int hp = remaining(target);
        target->Damage(r.damage < hp ? r.damage : hp);
        battle.PowEffect(eSpellEffectNone, 1);
    }
}

static KarmaResult s_karma;

void beginKarma(hero* who, bool human)
{
    memset(&s_karma, 0, sizeof(s_karma));
    if (!who || !handles(onKarma))
        return;
    Karma e = { read(KarmicBattles,who->id), Random(0,9), human, unitAvailable(eCreatureDracolich) };
    challenge(e.options);
    e.seed = (Random(0, 32767) << 16) | roll16();
    int i;
    for (i = 0; i < 112; ++i)
        e.roster[i] = gDwellingType[i/14][i%14];
    for (i = 0; i < 3; ++i)
        e.random[i] = roll16();
    if (emit(e,s_karma))
        store(KarmicBattles,who->id,s_karma.counter);
}

static bool vacant(combatManager& battle, int hex)
{
    return combatManager::ValidHex(hex) && !combatManager::InInvisibleColumn(hex) &&
        !battle.cell[hex].HasArmy() && !battle.HexIsBlocked(hex);
}

void summonKarma(combatManager& battle)
{
    if (!handles(onKarma))
        return;
    for (int i = 0; i < 6; ++i) {
        const Reinforcement& group = s_karma.stacks[i];
        if (!group.count || !unitAvailable(group.unit) || battle.numArmies[1] >= combatManager::MAX_COMBAT_ARMIES)
            continue;
        int valid[8], n = 0;
        bool wide = (akCreatureTypeTraits[group.unit].attributes & creatureDoubleWide) != 0;
        for (int hex = group.hex; hex < group.hex+8; ++hex) {
            if (vacant(battle,hex) && (!wide || vacant(battle,hex+1)))
                valid[n++] = hex;
        }
        if (n)
            battle.AddArmy(COMBAT_DEFENDER,TCreatureType(group.unit),group.count,valid[group.pick%n],creatureSummoned,1);
    }
}

void endKarma(hero* who, bool won, bool escaped)
{
    if (who && s_karma.counter) {
        if (won && s_karma.bonus && who->experience <= INT_MAX-s_karma.bonus)
            who->GiveExperience(s_karma.bonus, true, false);
        if (!won && !escaped)
            store(KarmicBattles,who->id,1);
    }
    memset(&s_karma, 0, sizeof(s_karma));
}

int physicalDamage(const army* attacker, const army* defender, int damage,
                   bool ranged, bool simulated, bool* devour, bool indirect)
{
    damage=combatClamp(damage);
    if (devour)
        *devour = false;
    if (!simulated && damage > 0 && commanderBlock(defender))
        return 0;
    damage = attackBonus(attacker,defender,damage,simulated);
    damage = officerDamage(attacker,defender,damage,ranged,simulated);
    if (!indirect) {
        damage=guardDamage(attacker,defender,damage,simulated);
        damage=enchantedDamage(attacker,defender,damage,ranged,simulated);
    }
    damage = bannerDamage(*defender, damage, simulated);
    if (ranged) damage = machinePower(attacker,machineDamage(attacker,damage));
    if (!handles(onDamage))
        return damage;
    Damage e = { attacker->armyType, defender->armyType, damage, remaining(defender),
                 defender->Is(creatureAlive), defender->Is(creatureClone), ranged, simulated,
                 indirect, defender->IsIncapacitated() };
    if (reMagic() && attacker->get_spell_time(eSpellSlayer) && !indirect &&
            attacker->slayerLevel >= 0 && attacker->slayerLevel < 4) {
        e.unitHp = defender->sMonInfo.hitPoints;
        e.slayer = akSpellTraits[eSpellSlayer].m_mastery_bonus[attacker->slayerLevel];
        if (gpCombatManager) {
            const hero* owner = gpCombatManager->Heroes[attacker->group];
            if (owner && owner->id >= 0 && owner->id < kNumHeroes) {
                const THeroSpecificAbility& a = akHeroSpecificAbilities[owner->id];
                e.slayerSpecialist = a.m_type == eHeroAbilitySpell && a.m_subject == eSpellSlayer;
            }
        }
    }
    DamageResult r = { damage };
    if (!emit(e, r))
        return damage;
    if (r.evade) {
        if (!simulated)
            show(defender, r.blockLog, eSpellEffectPoof);
        return 0;
    }
    if (!simulated && succeeds(r.blockChance)) {
        show(defender, r.blockLog, eSpellEffectShield);
        return 0;
    }
    if (devour && !simulated && r.devour && r.damage >= e.targetHp && e.targetHp > 0)
        *devour = true;
    return r.damage;
}

bool counter(army* attacker, army* defender, bool ranged)
{
    if (!handles(onCounter) || !attacker || !defender)
        return false;
    Counter e = { attacker->armyType, defender->armyType, ranged, attacker->Is(creatureFreeAttack),
                  attacker->Is(creatureSiegeWeapon),
                  gpCombatManager && defender->get_controller() != NULL,
                  defender->IsIncapacitated(), defender->retaliationCount,
                  attacker->numTroops > 0, defender->numTroops > 0 };
    CounterResult r = {0};
    if (!emit(e, r) || !e.attackerAlive || !e.defenderAlive || e.disabled || e.remaining <= 0)
        return false;
    return ranged ? r.shoot && attacker->armyType != eCreatureArrowTower &&
           defender->can_shoot(NULL) : r.strikeFirst != 0;
}

void afterHit(army* attacker, army* defender, bool ranged, int previousHp, bool devoured)
{
    rankSpell(*attacker,true);
    enchantedHit(attacker,defender,previousHp);
    commanderHit(attacker,defender);
    applyVenom(attacker,defender);
    officerHit(attacker,defender,ranged,previousHp);
    machineImpact(attacker,defender,ranged,previousHp);
    guardHit(attacker,defender);
    if (!handles(onAfterHit))
        return;
    bool active = !gpCombatManager || (gpCombatManager->currArmyGroup == attacker->group
        && gpCombatManager->currArmyIndex == attacker->index);
    AfterHit e = { attacker->armyType, defender->armyType, active, ranged,
                   remaining(attacker), remaining(defender),
                   life(attacker->origNumTroops, attacker->sMonInfo.hitPoints, 0),
                   previousHp, attacker->numTroops, devoured, defender->eraReinforced,
                   defender->Is(creatureDone), defender->Is(creatureAlive), attacker->retaliationCount };
    AfterHitResult r = {0};
    if (!emit(e, r))
        return;
    if (e.defenderHp && succeeds(r.stunChance)) {
        defender->retaliationCount = 0;
        defender->sMonInfo.attributes |= creatureDone;
        show(attacker, r.stunLog, eSpellEffectLightning_Dust);
    }
    if (e.defenderHp && r.defense && defender->sMonInfo.defenseSkill <= INT_MAX - r.defense) {
        defender->sMonInfo.defenseSkill += r.defense;
        defender->eraReinforced = true;
        show(defender, r.defenseLog, eSpellEffectShield);
    }
    if (r.restore > 0 && e.attackerHp && r.restore <= e.initialHp - e.attackerHp) {
        int hp = attacker->sMonInfo.hitPoints;
        int total = e.attackerHp + r.restore;
        attacker->numTroops = 1 + (total - 1) / hp;
        attacker->residualDamage = hp - 1 - (total - 1) % hp;
        show(attacker, r.healLog, eSpellEffectDrainLife, r.restore);
    }
}

bool avoidSpell(const army* target, bool indirect)
{
    if (!handles(onAvoidSpell) || !indirect)
        return false;
    AvoidSpell e = { target->armyType, indirect, target->IsIncapacitated() };
    AvoidSpellResult r = {0};
    if (!emit(e, r) || !r.evade)
        return false;
    show(target, r.log, eSpellEffectPoof);
    return true;
}

army* intercept(army* target, int side, int& secondary)
{
    if (!handles(onIntercept) || !target || target->group == side || !gpCombatManager)
        return target;
    combatManager& battle = *gpCombatManager;
    for (int i = 0; i < battle.numArmies[1 - side]; ++i) {
        army& a = battle.Armies[1 - side][i];
        if (a.numTroops <= 0 || !a.get_spell_time(eSpellBacklash))
            continue;
        Intercept e = { target->armyType, a.armyType, a.numTroops, true,
            a.get_backlash_chance(), SRandom(0, 99), SRandom(0, 99) };
        InterceptResult r = {0};
        if (!emit(e, r) || !r.take)
            continue;
        if (!battle.IsQuickCombat())
            battle.SpellEffect(eSpellEffectMagicChannel_Suck, &a, 100, false);
        secondary = -1;
        if (r.redirect) {
            int choices[combatManager::MAX_COMBAT_ARMIES + 1];
            int count = 0;
            for (int j = 0; j < battle.numArmies[side]; ++j) {
                army& other = battle.Armies[side][j];
                if (other.numTroops > 0 && combatManager::ValidHex(other.gridIndex))
                    choices[count++] = other.gridIndex;
            }
            if (count)
                secondary = choices[SRandom(0, count - 1)];
        }
        return &a;
    }
    return target;
}

static int rangeTo(const army* stack, int hex)
{
    int distance = combatManager::get_distance(stack->gridIndex, hex);
    if (stack->Is(creatureDoubleWide)) {
        int back = stack->gridIndex + stack->OffsetToFront(COMBAT_DIRECTION_NONE);
        int fromBack = combatManager::get_distance(back, hex);
        if (fromBack < distance)
            distance = fromBack;
    }
    return distance;
}

bool maneuver(army* who, int destination, bool human)
{
    if (!handles(onManeuver) || !who || !human || !combatManager::ValidHex(destination))
        return false;
    Maneuver e = { who->armyType, who->Is(creatureShootingArmy),
        who->Is(creatureTwoAttacks), human, rangeTo(who, destination), who->eraManeuver };
    ManeuverResult r = {0};
    return emit(e, r) && r.extra != 0;
}

bool toggleMode(army* who)
{
    if (!handles(onBattleMode) || !who)
        return false;
    BattleMode e = { who->armyType };
    BattleModeResult r = {0};
    if (!emit(e, r) || !r.toggle)
        return false;
    who->eraAlternate = !who->eraAlternate;
    return true;
}

static bool option(army* who, army* target, bool computer, StackActionResult& r)
{
    if (!handles(onStackAction) || !who || !target || who == target ||
        who->numTroops <= 0 || target->numTroops <= 0 || !unitAvailable(who->armyType) ||
        !unitAvailable(target->armyType) || who->IsIncapacitated() ||
        !combatManager::ValidHex(who->gridIndex) || !combatManager::ValidHex(target->gridIndex))
        return false;
    StackAction e = { who->armyType };
    strncpy(e.name, who->GetName(), sizeof(e.name) - 1);
    e.count = who->numTroops;
    e.initial = who->origNumTroops;
    e.health = remaining(who);
    e.hp = who->sMonInfo.hitPoints;
    e.casts = who->sMonInfo.m_numSpells;
    e.impaired = who->get_spell_time(eSpellBerserk) || who->get_spell_time(eSpellHypnotize);
    e.speed = who->GetSpeed();
    e.distance = rangeTo(who, target->gridIndex);
    if (target->Is(creatureDoubleWide)) {
        int back = rangeTo(who, target->gridIndex + target->OffsetToFront(COMBAT_DIRECTION_NONE));
        if (back < e.distance)
            e.distance = back;
    }
    e.alternate = who->eraAlternate;
    e.computer = computer;
    e.enemy = who->group != target->group;
    e.target = target->armyType;
    strncpy(e.targetName, target->GetName(), sizeof(e.targetName) - 1);
    e.living = target->Is(creatureAlive);
    e.summoned = target->Is(creatureSummoned | creatureClone);
    e.machine = target->Is(creatureSiegeWeapon);
    e.tier = target->sMonInfo.level;
    e.fight = target->sMonInfo.baseFightValue;
    e.bloodDragon = akCreatureTypeTraits[eCreatureBloodDragon].baseFightValue;
    e.targetHp = target->sMonInfo.hitPoints;
    e.remaining = remaining(target);
    e.number = target->numTroops;
    if (!emit(e, r) || !e.hp || !e.targetHp || !e.remaining)
        return false;
    if (r.action == 1)
        return e.enemy && r.damage > 0;
    return r.action == 2 && !e.enemy && r.heal > 0 && r.heal <= e.remaining &&
           e.casts > 0 && r.heal <= life(e.initial, e.hp, 0) - e.health;
}

bool stackAction(army* who, army* target, bool computer, bool apply, std::string* hint)
{
    StackActionResult r = {0};
    if (!option(who, target, computer, r))
        return false;
    if (hint)
        *hint = r.hover;
    if (!apply)
        return true;
    if (r.action == 1) {
        show(target, r.log, eSpellEffectDeathStare);
        int hp = remaining(target);
        target->Damage(r.damage < hp ? r.damage : hp);
        if (gpCombatManager)
            gpCombatManager->PowEffect(eSpellEffectNone, 1);
    } else {
        show(who, r.log, eSpellEffectNone);
        target->sMonInfo.attributes |= creatureSacrificed;
        target->Damage(remaining(target));
        target->bShowPowEffect = true;
        if (gpCombatManager)
            gpCombatManager->PowEffect(eSpellEffectSacrifice_Slay, 1);
        int hp = who->sMonInfo.hitPoints;
        int total = remaining(who) + r.heal;
        who->numTroops = 1 + (total - 1) / hp;
        who->residualDamage = hp - 1 - (total - 1) % hp;
        --who->sMonInfo.m_numSpells;
        if (gpCombatManager && !gpCombatManager->IsQuickCombat())
            gpCombatManager->SpellEffect(eSpellEffectResurrection, who, 100, false);
    }
    return true;
}

bool autoAction(army* who)
{
    if (!handles(onStackAction) || !who || !gpCombatManager || who->numTroops >= who->origNumTroops)
        return false;
    int score = INT_MAX;
    army* best = NULL;
    for (int i = 0; i < gpCombatManager->numArmies[who->group]; ++i) {
        army* ally = &gpCombatManager->Armies[who->group][i];
        StackActionResult r = {0};
        if (option(who, ally, true, r) && r.action == 2 && r.rank < score) {
            best = ally;
            score = r.rank;
        }
    }
    return best && stackAction(who, best, true, true, NULL);
}

static const TCreatureType g_machineType[] = {
    eCreatureBallista, eCreatureAmmoCart, eCreatureFirstAidTent, eCreatureCatapult
};

int machines(const hero* who)
{
    if ((!handles(onRepair) && !handles(onEquipmentCare)) || !who)
        return 0;
    int mask = 0;
    for (int i = 0; i < 4; ++i)
        if (who->get_artifact(TArtifactSlot(eArtifactSlotWarMachine1 + i)).type != eArtifactNone)
            mask |= 1 << i;
    return mask;
}

void repair(hero* who, int before, bool human)
{
    if (!before || !who || who->playerOwner < 0 || !handles(onRepair))
        return;
    int lost = before & ~machines(who);
    const THeroSpecificAbility& a = akHeroSpecificAbilities[who->id];
    long& gold = gpGame->player[who->playerOwner].resources[GOLD];
    for (int i = 0; i < 4; ++i) {
        if (!(lost & (1 << i)))
            continue;
        Repair e = {{0}};
        strncpy(e.hero, who->name, sizeof(who->name));
        e.creature = g_machineType[i];
        e.cost = akCreatureTypeTraits[e.creature].cost[GOLD];
        e.ability = a.m_type;
        e.subject = a.m_subject;
        e.siege = who->SSLevel[eSecSkillSiegeBallistics];
        e.artillery = who->SSLevel[eSecSkillBattlefieldBallistics];
        e.aid = who->SSLevel[eSecSkillFirstAid];
        e.gold = gold;
        RepairResult r = {0};
        if (!emit(e, r) || !r.repair || r.gold > gold)
            continue;
        if (human) {
            NormalDialog(r.prompt, NORMAL_DIALOG_YESNO, -1, -1, RES_MONSTER,
                         e.creature, GOLD, -r.gold, -1, 0, -1, 0);
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                continue;
        }
        TArtifact item = i == 3 ? eArtifactCatapult : TArtifact(eArtifactBallista + i);
        if (who->equip_artifact(item, TArtifactSlot(eArtifactSlotWarMachine1 + i))) {
            gold -= r.gold;
            who->currMobility = who->currMobility > r.time ? who->currMobility - r.time : 0;
        }
    }
}

void afterMelee(army* attacker, army* defender)
{
    if (!defender || !handles(onAfterMelee))
        return;
    AfterMelee e = { attacker->armyType, defender->armyType, attacker->numTroops > 0,
                     defender->numTroops > 0, attacker->Is(creatureMorale) };
    AfterMeleeResult r = {0};
    if (!emit(e, r))
        return;
    if (r.berserk && e.defenderAlive && SRandom(0, 99) < r.berserk &&
        gpCombatManager->SpellCastWorks(eSpellBerserk, attacker->get_controlling_side(),
                                       defender, true, combatManager::eCasterCreature))
        gpCombatManager->CastSpell(eSpellBerserk, defender->gridIndex, combatManager::eCasterCreature,
                                   -1, eMasteryNone, 255);
    if (r.anotherTurn && e.attackerAlive && !e.morale) {
        attacker->sMonInfo.attributes &= ~creatureDone;
        attacker->sMonInfo.attributes |= creatureMorale;
        show(attacker, r.notice, eSpellEffectMirth);
    }
}
}
