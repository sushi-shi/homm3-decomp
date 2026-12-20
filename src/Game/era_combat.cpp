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
#include "bridge.h"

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

int physicalDamage(const army* attacker, const army* defender, int damage,
                   bool ranged, bool simulated, bool* devour)
{
    if (devour)
        *devour = false;
    if (!handles(onDamage))
        return damage;
    Damage e = { attacker->armyType, defender->armyType, damage, remaining(defender),
                 defender->Is(creatureAlive), defender->Is(creatureClone), ranged, simulated };
    DamageResult r = { damage };
    if (!emit(e, r))
        return damage;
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

void afterMelee(army* attacker, army* defender)
{
    if (!defender || !handles(onAfterMelee))
        return;
    AfterMelee e = { attacker->armyType, defender->armyType, attacker->numTroops > 0,
                     defender->numTroops > 0, attacker->Is(creatureMorale) };
    AfterMeleeResult r = {0};
    if (emit(e, r) && r.anotherTurn && e.attackerAlive && !e.morale) {
        attacker->sMonInfo.attributes &= ~creatureDone;
        attacker->sMonInfo.attributes |= creatureMorale;
        show(attacker, r.notice, eSpellEffectMirth);
    }
}
}
