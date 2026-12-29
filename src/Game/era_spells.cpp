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
#include "era_arcana.h"
#include "era_field_training.h"
#include "era_mortality.h"
#include "era_creatures.h"
#include "era_magic.h"
#include "expansion.h"
#include "textresource.h"
#include "bridge.h"
#include "advmgr.h"
#include "state.h"
#include <limits.h>

#include <string.h>

extern TSpellTraits g_spellTraitsImp[kNumSpellsAndCreatureEffects];

namespace Era {
void foundSpellbook(hero* who, const type_point& point, bool human)
{
    if (!handles(onSpellLoot))
        return;
    if (!read(ScriptSeed,0))
        store(ScriptSeed,0,Random(11,55));
    SpellLoot e = {read(ScriptSeed,0), point.x, point.y, point.z, human,
                   who->SSLevel[eSecSkillLuck], who->SSLevel[eSecSkillWisdom]};
    int i;
    for (i = 0; i < kNumSpells; ++i) {
        e.allowed[i] = !gpGame->m_spellDisabledInfo[i];
        e.levels[i] = akSpellTraits[i].m_level;
    }
    for (i = 0; i < 11; ++i)
        e.random[i] = roll16();
    SpellLootResult r = {{0}};
    if (!emit(e,r))
        return;
    for (i = 0; i < kNumSpells; ++i)
        if (r.learn[i] && i != eSpellTitansLightningBolt)
            who->AddSpell(i);
    if (human && r.notice[0])
        NormalDialog(r.notice, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
}

static bool rune(int id, bool human, RuneResult& r)
{
    if (!handles(onRune) || unsigned(id) >= sizeof(gpGame->obeliskPool))
        return false;
    int previous = read(RuneSpell,id);
    Rune e = {previous ? 0 : roll16(), previous, human};
    for (int i = 0; i < kNumAdventureSpells; ++i)
        e.allowed[i] = !gpGame->m_spellDisabledInfo[i];
    if (!emit(e,r) || !r.spell || !e.allowed[r.spell])
        return false;
    store(RuneSpell,id,r.spell);
    return true;
}

void prepareRunes()
{
    if (handles(onSpellLoot))
        store(ScriptSeed,0,Random(11,55));
    if (handles(onRune))
        for (int i = 0; i < sizeof(gpGame->obeliskPool); ++i) {
            RuneResult r = {0};
            rune(i,false,r);
        }
}

void runeHint(char* text, int id)
{
    if (!handles(onRune))
        return;
    int spell = read(RuneSpell,id);
    if (spell > 0 && spell < kNumAdventureSpells && strlen(text)+strlen(akSpellTraits[spell].m_name) < 510) {
        strcat(text," - ");
        strcat(text,akSpellTraits[spell].m_name);
    }
}

void obelisk(hero* who, int id, bool human)
{
    RuneResult r = {0};
    if (!rune(id,human,r))
        return;
    if (r.mana && who->mana <= SHRT_MAX-r.mana)
        who->mana += r.mana;
    if (!r.cast)
        return;
    int mana = who->mana;
    if (human) {
        if (!gpAdvManager || gpGame->GetCurrHero() != who)
            return;
        NormalDialog(r.prompt, NORMAL_DIALOG_YESNO, -1, -1, RES_SPELL, r.spell, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return;
        gpAdvManager->CastSpell(SpellID(r.spell));
    } else if (!(who->flags & hero::HERO_FLAG_IN_BOAT)) {
        if (r.spell == eSpellFlight)
            who->Fly(who->get_spell_level(eSpellFlight));
        if (r.spell == eSpellWaterWalk)
            who->WalkOnWater(who->get_spell_level(eSpellWaterWalk));
    }
    who->mana = short(mana);
}

bool adventureSummon(int spell)
{
    return handles(onAdventureSummon) && spell >= eSpellSummonFireElemental && spell <= eSpellSummonAirElemental;
}

static void prepareSummon(const hero& who, int spell, bool human, int terrain, AdventureSummon& e)
{
    static const int schools[] = {eSecSkillSchoolOfFireMagic,eSecSkillSchoolOfEarthMagic,
        eSecSkillSchoolOfWaterMagic,eSecSkillSchoolOfAirMagic};
    static const int units[] = {eCreatureFireElemental,eCreatureEarthElemental,eCreatureWaterElemental,eCreatureAirElemental};
    e.spell = spell;
    e.human = human;
    e.power = who.GetPrimarySkill(ePriSkillPower);
    e.terrain = terrain;
    e.mana = who.mana;
    e.used = read(SummonedWeek,who.id) == (gpGame->get_current_turn()-1)/7+1;
    for (int i = 0; i < 4; ++i) {
        int id = eSpellSummonFireElemental + i;
        e.learned[i] = who.SpellIsAvailable(id);
        e.skills[i] = who.SSLevel[schools[i]];
        int j;
        for (j = 0; j < 4; ++j)
            e.costs[4*i+j] = akSpellTraits[id].m_manaCost[j];
        for (j = 0; j < 7; ++j)
            if (who.heroArmy.armies[j] < 0 || who.heroArmy.armies[j] == units[i])
                e.fits[i] = true;
    }
}

int bookCost(const hero& who, int spell, int cost, bool adventure, int terrain)
{
    if (!adventure || !adventureSummon(spell))
        return cost;
    AdventureSummon e = {0};
    prepareSummon(who,spell,true,terrain,e);
    AdventureSummonResult r = {-1};
    return emit(e,r) ? r.cost : cost;
}

bool summon(hero* who, int spell, bool human)
{
    if (spell != -1 ? !adventureSummon(spell) : !handles(onAdventureSummon))
        return false;
    AdventureSummon e = {0};
    prepareSummon(*who,spell,human,who->get_location_special_terrain(),e);
    AdventureSummonResult r = {-1};
    if (!emit(e,r))
        return false;
    if (r.unit >= 0 && unitAvailable(r.unit) && !e.used && r.count && r.cost <= e.mana) {
        for (int i = 0; i < 7; ++i)
            if (who->heroArmy.armies[i] == r.unit && who->heroArmy.numTroops[i] > INT_MAX-r.count)
                return true;
        if (!who->heroArmy.Add(TCreatureType(r.unit),r.count,-1))
            return true;
        if (human)
            who->UseSpell(r.cost);
        else
            who->mana -= r.cost;
        store(SummonedWeek,who->id,(gpGame->get_current_turn()-1)/7+1);
    }
    if (human && r.notice[0])
        NormalDialog(r.notice, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    return true;
}

void autoSummon(int owner)
{
    if (!handles(onAdventureSummon) || gpGame->IsHuman(owner))
        return;
    for (int i = 0; i < kNumHeroes; ++i) {
        hero* who = gpGame->GetHero(THeroID(i));
        if (who->id == i && who->playerOwner == owner && who->get_location().is_valid())
            summon(who,-1,false);
    }
}

static TSpellTraits* g_spells;
static TSpreadsheetResource* g_spellText;

void restoreSpells()
{
    if (g_spells) {
        memcpy(g_spellTraitsImp, g_spells, sizeof(g_spellTraitsImp));
        delete[] g_spells;
        g_spells = NULL;
    }
    delete g_spellText;
    g_spellText = NULL;
}

void configureSpells()
{
    if (!handles(onSpell))
        return;
    g_spells = new TSpellTraits[kNumSpellsAndCreatureEffects];
    memcpy(g_spells, g_spellTraitsImp, sizeof(g_spellTraitsImp));
    if (reMagic())
        g_spellText = ResourceManager::EraScriptsSheet("opt726.txt");
    for (int id = 0; id < kNumSpellsAndCreatureEffects; ++id) {
        TSpellTraits& t = g_spellTraitsImp[id];
        Spell e = {id};
        SpellResult r = {t.m_level, t.m_school};
        r.power = t.m_power_factor;
        r.damage = (t.m_flags & SPELL_FLAG_DAMAGE) != 0;
        int i;
        for (i = 0; i < 4; ++i) {
            r.cost[i] = t.m_manaCost[i];
            r.effect[i] = t.m_mastery_bonus[i];
            r.value[i] = t.m_AI_value[i];
        }
        for (i = 0; i < kNumTownTypes; ++i)
            r.probability[i] = t.m_townGetsItChance[i];
        if (!emit(e, r))
            continue;
        t.m_level = r.level;
        t.m_school = TSpellSchool(r.schools);
        t.m_power_factor = r.power;
        if (r.damage) t.m_flags |= SPELL_FLAG_DAMAGE;
        else t.m_flags &= ~SPELL_FLAG_DAMAGE;
        for (i = 0; i < 4; ++i) {
            t.m_manaCost[i] = r.cost[i];
            t.m_mastery_bonus[i] = r.effect[i];
            t.m_AI_value[i] = r.value[i];
        }
        for (i = 0; i < kNumTownTypes; ++i)
            t.m_townGetsItChance[i] = r.probability[i];
        int row = id + (id < kNumAdventureSpells ? 5 : id < kNumSpells ? 8 : 11);
        if (r.text && g_spellText && row < g_spellText->GetNumberOfRows() &&
            g_spellText->GetNumberOfColumns(row) >= 33) {
            t.m_name = g_spellText->GetSpreadsheet(row, 0);
            t.m_abbreviated_name = g_spellText->GetSpreadsheet(row, 1);
            for (i = 0; i < 4; ++i)
                t.m_description[i] = g_spellText->GetSpreadsheet(row, 29+i);
        }
    }
}

void setupHeroes()
{
    if (!handles(onHeroSetup))
        return;
    for (int id = 0; id < kNumHeroes; ++id) {
        hero& h = gpGame->heroPool[id];
        HeroSetup e = {id, h.hero_class};
        HeroSetupResult r = {{0}};
        r.mana = h.mana;
        int i;
        for (i = 0; i < 4; ++i)
            r.primary[i] = h.GetPrimarySkill(i);
        if (emit(e, r)) {
            for (i = 0; i < 4; ++i)
                if (r.primary[i] != h.GetPrimarySkill(i))
                    h.SetPrimarySkill(i, r.primary[i]);
            h.mana = short(r.mana);
        }
    }
}

int castQuantity(int spell, int power, int level, int ordinary)
{
    if (!handles(onCastEffect) || level < 0 || level > 3 || spell < 0 || spell >= kNumSpells)
        return ordinary;
    const TSpellTraits& t = akSpellTraits[spell];
    CastEffect e = {spell, power, level, t.m_power_factor, t.m_mastery_bonus[level], 0, -1, 0};
    CastEffectResult r = {ordinary, -1};
    return emit(e, r) ? r.quantity : ordinary;
}

int elemental(const hero* who, int spell, int power, int level, int& creature)
{
    if (level < 0 || level > 3 || spell < eSpellSummonFireElemental || spell > eSpellSummonAirElemental)
        return 0;
    const TSpellTraits& t = akSpellTraits[spell];
    int count=summonCount(who,spell,creature);
    if (count)
        return count;
    int base = t.m_mastery_bonus[level];
    int ordinary = base * power;
    if (!handles(onCastEffect))
        return ordinary;
    static const TCreatureType messengers[] = {eCreatureFireMessenger, eCreatureEarthMessenger,
        eCreatureWaterMessenger, eCreatureAirMessenger};
    static const TArtifact orbs[] = {eArtifactOrbOfTempestuousFire, eArtifactOrbOfSilt,
        eArtifactOrbOfDrivingRain, eArtifactOrbOfTheFirmament};
    int school = spell - eSpellSummonFireElemental;
    int type = unitAvailable(messengers[school]) ? messengers[school] : creature;
    CastEffect e = {spell, power, level, t.m_power_factor, base, who && who->IsWieldingArtifact(orbs[school]),
                    type, akCreatureTypeTraits[type].hitPoints};
    CastEffectResult r = {ordinary, creature};
    if (!emit(e, r) || !unitAvailable(r.creature) || r.quantity <= 0)
        return ordinary;
    creature = r.creature;
    return r.quantity;
}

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
    damage = trainedMagic(caster,target,spell,damage,critical);
    if (!handles(onMagicDamage) || damage <= 0)
        return damage;
    MagicDamage e = { spell, base, caster != NULL, target != NULL };
    if (caster) {
        e.sorcery = caster->SSLevel[eSecSkillSorcery];
        e.sorcerer = specializes(caster, eSecSkillSorcery);
        e.collar = caster->IsWieldingArtifact(eArtifactCollarOfConjuring);
        e.ring = caster->IsWieldingArtifact(eArtifactRingOfConjuring);
        e.cape = caster->IsWieldingArtifact(eArtifactCapeOfConjuring);
        e.magi = caster->IsWieldingArtifact(eArtifactRingOfTheMagi);
        if (criticalMagic())
            e.roll = SRandom(0, 99);
    }
    if (target) {
        e.resistance = target->SSLevel[eSecSkillMagicResistance];
        e.resistant = specializes(target, eSecSkillMagicResistance);
        e.garniture = target->IsWieldingArtifact(eArtifactGarnitureOfInterference);
        e.surcoat = target->IsWieldingArtifact(eArtifactSurcoatOfCounterpoise);
        e.boots = target->IsWieldingArtifact(eArtifactBootsOfPolarity);
    }
    e.rebornLevel = rebornLevel(caster, spell);
    MagicDamageResult r = { damage };
    if (!emit(e, r))
        return damage;
    *critical = r.critical != 0;
    return r.damage;
}
}
