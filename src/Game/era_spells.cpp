#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "artifact.h"
#include "spells.h"
#include "dialogbox.h"
#include "kb.h"
#include "message.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "bridge.h"

namespace Era {
static const Cast* g_cast;

Cast::Cast(const hero* who, int spell) : m_who(who), m_spell(spell), m_previous(g_cast)
{
    g_cast = this;
}

Cast::~Cast()
{
    g_cast = m_previous;
}

bool Cast::active(int spell)
{
    return g_cast && g_cast->m_spell == spell;
}

const hero* Cast::source()
{
    return g_cast ? g_cast->m_who : NULL;
}

static bool specializes(const hero* who, int skill)
{
    const THeroSpecificAbility& a = akHeroSpecificAbilities[who->id];
    return a.m_type == eHeroAbilitySecondarySkill && a.m_subject == skill;
}

static const hero* g_suppressed;
static int g_reduction;

static int suppression(const hero* who)
{
    Suppression e = { who->SSLevel[eSecSkillEagleEye], specializes(who, eSecSkillEagleEye),
        who->IsWieldingArtifact(eArtifactBirdOfPerception),
        who->IsWieldingArtifact(eArtifactStoicWatchman),
        who->IsWieldingArtifact(eArtifactEmblemOfCognizance) };
    SuppressionResult r = {0};
    return emit(e, r) ? r.power : 0;
}

// Only the effective mastery changes. Skill slots, levels, terrain overrides
// and the hero's saved record stay intact across a quick combat or retreat.
void suppressMagic(const hero* left, const hero* right)
{
    g_suppressed = NULL;
    if (left && right && handles(onSuppression)) {
        int delta = suppression(left) - suppression(right);
        g_suppressed = delta > 0 ? right : left;
        g_reduction = delta > 0 ? delta : -delta;
    }
}

int schoolLevel(const hero* who, int level)
{
    if (g_suppressed == who)
        return level > g_reduction ? level - g_reduction : 0;
    return level;
}

int manaArrow(const hero* caster, bool computer, bool visible)
{
    if (!caster || !handles(onManaArrow) || (!visible && !computer))
        return 0;
    const THeroSpecificAbility& a = akHeroSpecificAbilities[caster->id];
    const TSpellTraits& t = akSpellTraits[eSpellMagicBolt];
    int rank = 0;
    for (int i = eSecSkillSchoolOfFireMagic; i <= eSecSkillSchoolOfEarthMagic; ++i) {
        int skill = schoolLevel(caster, caster->SSLevel[i]);
        if (skill > rank)
            rank = skill;
    }
    int power = caster->GetPrimarySkill(ePriSkillPower);
    ManaArrow e = { caster->mana, power, rank, power * t.m_power_factor + t.m_mastery_bonus[rank],
        caster->Level, a.m_type == eHeroAbilitySpell && a.m_subject == eSpellMagicBolt };
    ManaArrowResult r = {0};
    if (!emit(e, r) || !r.damage)
        return 0;
    if (!computer) {
        NormalDialog(r.prompt, NORMAL_DIALOG_YESNO, -1, -1, RES_SPELL, eSpellMagicBolt,
                     -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return 0;
    }
    return r.damage;
}

int magicDamage(const hero* caster, const hero* target, int spell, int base,
                int damage, bool* critical)
{
    *critical = false;
    if (!handles(onMagicDamage) || damage <= 0)
        return damage;
    MagicDamage e = { spell, base, caster != NULL, target != NULL };
    if (caster && criticalMagic()) {
        e.sorcery = caster->SSLevel[eSecSkillSorcery];
        e.sorcerer = specializes(caster, eSecSkillSorcery);
        e.collar = caster->IsWieldingArtifact(eArtifactCollarOfConjuring);
        e.ring = caster->IsWieldingArtifact(eArtifactRingOfConjuring);
        e.cape = caster->IsWieldingArtifact(eArtifactCapeOfConjuring);
        e.magi = caster->IsWieldingArtifact(eArtifactRingOfTheMagi);
        e.roll = SRandom(0, 99);
    }
    if (target) {
        e.resistance = target->SSLevel[eSecSkillMagicResistance];
        e.resistant = specializes(target, eSecSkillMagicResistance);
        e.garniture = target->IsWieldingArtifact(eArtifactGarnitureOfInterference);
        e.surcoat = target->IsWieldingArtifact(eArtifactSurcoatOfCounterpoise);
        e.boots = target->IsWieldingArtifact(eArtifactBootsOfPolarity);
    }
    MagicDamageResult r = { damage };
    if (!emit(e, r))
        return damage;
    *critical = r.critical != 0;
    return r.damage;
}
}
