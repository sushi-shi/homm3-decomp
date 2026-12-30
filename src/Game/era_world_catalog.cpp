#include "era_world_impl.h"
#include "era_sites.h"
#include "adventureobjecttype.h"
#include "tradpost.h"
#include "recruit.h"
#include "artifact.h"
#include "creaturetype.h"
#include "seerhut.h"
#include "era_calendar.h"
#include "era_creatures.h"
#include "era_gear.h"
#include "era_hooks.h"
#include "era_landmarks.h"
#include "era_options.h"
#include "era_sale.h"
#include "era_skills.h"
#include "era_store.h"
#include "era_world_api.h"

#include <limits.h>
#include <string.h>
#include <map>

// Rows of the game's tables. A rule's change is written to the table and
// kept as a saved number, so it comes back with the saved game. The tables
// are put back when the game ends, see restoreTraits.
namespace Era {
extern TArtifactTraits (&artifactTable)[kNumArtifactTypes];

static int s_sale = 1;
static int s_fullPrice[kNumCreatureAndSiegeWeaponTypes];

int regularPrice(int unit)
{
    return s_sale > 1 ? s_fullPrice[unit] : creatureTable[unit].cost[GOLD];
}

void changePrice(int unit, int full)
{
    s_fullPrice[unit] = full;
    creatureTable[unit].cost[GOLD] = full / s_sale;
}

void setSale(int divisor)
{
    if (divisor == s_sale)
        return;
    for (int unit = 0; unit < kNumCreatureAndSiegeWeaponTypes; ++unit)
        if (unitAvailable(unit)) {
            const int full = regularPrice(unit);
            s_fullPrice[unit] = full;
            creatureTable[unit].cost[GOLD] = full / divisor;
        }
    s_sale = divisor;
}

void endSale() { setSale(1); }

namespace World {

bool warMachine(int id) { return id >= eCreatureCatapult && id <= eCreatureAmmoCart; }

TCreatureTypeTraits* findCreature(int id)
{
    return warMachine(id) || (id < kNumCreatureAndSiegeWeaponTypes && unitAvailable(id)) ? &creatureTable[id] : NULL;
}

TArtifactTraits* findArtifact(int id)
{
    return unsigned(id) < kNumArtifactTypes && artifactTable[id].m_name && *artifactTable[id].m_name ?
        &artifactTable[id] : NULL;
}

const TSSkillTraits* findSkill(int id)
{
    return unsigned(id) < kNumSecSkills ? &akSSkillTraits[id] : NULL;
}

const TSpellTraits* findSpell(int id)
{
    return unsigned(id) < kNumSpells ? &akSpellTraits[id] : NULL;
}

// -------------------------------------------------------------- Creature

// The saved number of a changed cell is its value plus one, because a
// missing number is zero.
static int change(Call& c, const char* column, i32& cell, int low, int high)
{
    if (c.args[0] < low || c.args[0] > high)
        return fault(c, "the value is out of range");
    if (!Store::set(column, Store::ScopeRow, c.id, c.args[0] + 1))
        return refuse(c, "the saved game is full");
    cell = c.args[0];
    return Done;
}

static void restore(const char* column, int id, i32& cell)
{
    const int saved = Store::get(column, Store::ScopeRow, id);
    if (saved)
        cell = saved - 1;
}

static const char* const creatureGrowthColumn = "creature.growth";
static const char* const creatureHealthColumn = "creature.health";
static const char* const creatureCostColumns[NUM_RESOURCES] = {
    "creature.wood", "creature.mercury", "creature.ore", "creature.sulfur", "creature.crystal", "creature.gems",
    "creature.gold"
};
static const char* const artifactQualityColumn = "artifact.quality";

// The lasting stats in the order of `improve`. The first seven are those
// that a week can raise.
enum { CreatureStats = 10 };
static const char* const creatureStatColumns[CreatureStats] = {
    "creature.attack", "creature.defense", "creature.min_damage", "creature.max_damage", creatureHealthColumn,
    "creature.speed", creatureGrowthColumn, "creature.shots", "creature.casts", "creature.worth"
};
static i32& creatureStat(TCreatureTypeTraits& self, int stat)
{
    i32* const cells[CreatureStats] = { &self.attackSkill, &self.defenseSkill, &self.damageLowBound, &self.damageHighBound,
                                        &self.hitPoints, &self.speed, &self.growthRate, &self.numShots,
                                        &self.m_numSpells, &self.AI_value };
    return *cells[stat];
}

// The traits that changed, and those of them that it has now.
static const char* const creatureTraitColumn = "creature.traits";
static const char* const creatureTraitsOnColumn = "creature.traits_on";

// The game's own texts, while a title or a note stands in their place.
struct Titled {
    const char *name, *plural, *ability;
    std::string titledName, titledPlural, notedAbility;
};
static std::map<int, Titled> s_titled;

void forgetTitles()
{
    for (std::map<int, Titled>::iterator at = s_titled.begin(); at != s_titled.end(); ++at) {
        TCreatureTypeTraits& unit = creatureTable[at->first];
        unit.m_name = at->second.name;
        unit.m_plural_name = at->second.plural;
        unit.special_ability = at->second.ability;
    }
    s_titled.clear();
}

void restoreCatalog()
{
    int id;
    for (id = 0; id < kNumCreatureAndSiegeWeaponTypes; ++id) {
        TCreatureTypeTraits* unit = findCreature(id);
        if (!unit)
            continue;
        for (int stat = 0; stat < CreatureStats; ++stat)
            restore(creatureStatColumns[stat], id, creatureStat(*unit, stat));
        const unsigned changed = Store::get(creatureTraitColumn, Store::ScopeRow, id);
        unit->attributes = (unit->attributes & ~changed) | (Store::get(creatureTraitsOnColumn, Store::ScopeRow, id) & changed);
        // These are the full prices. A sale comes afterwards.
        for (int resource = 0; resource < NUM_RESOURCES; ++resource)
            restore(creatureCostColumns[resource], id, unit->cost[resource]);
    }
    for (id = 0; id < kNumArtifactTypes; ++id) {
        TArtifactTraits* item = findArtifact(id);
        i32 quality = -1;
        restore(artifactQualityColumn, id, quality);
        if (item && quality >= 0)
            item->m_class = 1 << quality;
    }
}

int creatureId(TCreatureTypeTraits&, Call& c) { return number(c, c.id); }
int creatureName(TCreatureTypeTraits& self, Call& c) { return words(c, self.m_name); }
int creaturePlural(TCreatureTypeTraits& self, Call& c) { return words(c, self.m_plural_name); }
int creatureFaction(TCreatureTypeTraits& self, Call& c) { return number(c, self.townType); }
int creatureTier(TCreatureTypeTraits& self, Call& c) { return number(c, self.level + 1); }
int creatureUpgrade(TCreatureTypeTraits&, Call& c)
{
    const int next = gpGame->get_upgraded_creature_type(TCreatureType(c.id));
    return number(c, unitAvailable(next) ? next : -1);
}

int creatureTrainingCost(TCreatureTypeTraits&, Call& c)
{
    if (!unitAvailable(c.args[0]) || unsigned(c.args[1]) >= NUM_RESOURCES)
        return fault(c, "unknown creature or resource");
    i32 cost[NUM_RESOURCES];
    get_upgrade_cost(TCreatureType(c.id), TCreatureType(c.args[0]), 1, cost);
    return number(c, max(0, int(cost[c.args[1]])));
}

int creatureAttack(TCreatureTypeTraits& self, Call& c) { return number(c, self.attackSkill); }
int creatureDefense(TCreatureTypeTraits& self, Call& c) { return number(c, self.defenseSkill); }
int creatureLiving(TCreatureTypeTraits& self, Call& c) { return number(c, (self.attributes & creatureAlive) != 0); }
int creatureMinDamage(TCreatureTypeTraits& self, Call& c) { return number(c, self.damageLowBound); }
int creatureMaxDamage(TCreatureTypeTraits& self, Call& c) { return number(c, self.damageHighBound); }
int creatureHealth(TCreatureTypeTraits& self, Call& c) { return number(c, self.hitPoints); }
int creatureSpeed(TCreatureTypeTraits& self, Call& c) { return number(c, self.speed); }
int creatureNativeUpgrade(TCreatureTypeTraits&, Call& c)
{
    const int better = UpgradedCreatureType(TCreatureType(c.id));
    return handle(c, unitAvailable(better) && better != c.id ? better : -1);
}
// The victory condition or the task of a seer asks for the creature.
static bool wantedCreature(int base)
{
    const VictoryConditionStruct& win=gpGame->sMapHeader.m_victoryCondition;
    if (win.Type==eVCAccumulateCreature && win.CreatureType==base)
        return true;
    const std::vector<type_quest*>& quests=gpGame->worldMap.m_quests;
    for (int i=0; i<quests.size(); ++i) {
        if (quests[i]->get_type()!=eQuestBringCreatures)
            continue;
        const type_creature_quest* quest=static_cast<const type_creature_quest*>(quests[i]);
        for (int j=0; j<quest->m_types.size(); ++j)
            if (quest->m_types[j]==base)
                return true;
    }
    return false;
}

int creatureGoal(TCreatureTypeTraits&, Call& c) { return number(c, wantedCreature(c.id)); }
int creatureOrdinary(TCreatureTypeTraits&, Call& c) { return number(c, ordinaryUnit(c.id)); }

int creatureBoost(TCreatureTypeTraits&, Call& c)
{
    if (unsigned(c.args[0]) > 6 || c.args[1] < 0)
        return fault(c, "a boost adds to one of the stats 0 to 6");
    return boostCreature(c.id, c.args[0], c.args[1]) ? Done : refuse(c, "the value would pass the limit");
}

int creatureImprove(TCreatureTypeTraits& self, Call& c)
{
    const int stat = c.args[0], amount = c.args[1];
    if (unsigned(stat) >= CreatureStats || amount < 0)
        return fault(c, "an improvement adds to one of the stats 0 to 9");
    // What the week adds lies on top and is not saved with the rest.
    liftWeek(true);
    i32& cell = creatureStat(self, stat);
    const int value = cell > INT_MAX - 1 - amount ? INT_MAX - 1 : cell + amount;
    const bool saved = Store::set(creatureStatColumns[stat], Store::ScopeRow, c.id, value + 1);
    if (saved)
        cell = value;
    liftWeek(false);
    return saved ? Done : refuse(c, "the saved game is full");
}

int creatureGrant(TCreatureTypeTraits& self, Call& c)
{
    static const unsigned lasting = creatureFlyingArmy | creatureHasExtendedAttack | creatureAlive |
        creatureImmuneToMindSpells | creatureNoMeleePenalty | creatureImmuneToFireSpells | creatureTwoAttacks |
        creatureFreeAttack | creatureNoMorale | creatureUndead | creatureMultiHeaded;
    const unsigned bit = unsigned(c.args[0]) < 32 ? 1u << c.args[0] : 0;
    if (!(bit & lasting))
        return refuse(c, "only a stack in a battle can have this trait");
    const unsigned changed = Store::get(creatureTraitColumn, Store::ScopeRow, c.id) | bit;
    const unsigned on = Store::get(creatureTraitsOnColumn, Store::ScopeRow, c.id);
    if (!Store::set(creatureTraitColumn, Store::ScopeRow, c.id, changed) ||
        !Store::set(creatureTraitsOnColumn, Store::ScopeRow, c.id, c.args[1] ? on | bit : on & ~bit))
        return refuse(c, "the saved game is full");
    self.attributes = c.args[1] ? self.attributes | bit : self.attributes & ~bit;
    return Done;
}

int creatureEntitle(TCreatureTypeTraits& self, Call& c)
{
    const std::map<int, Titled>::iterator known = s_titled.find(c.id);
    if (known == s_titled.end()) {
        Titled own;
        own.name = self.m_name;
        own.plural = self.m_plural_name;
        own.ability = self.special_ability;
        s_titled[c.id] = own;
    }
    Titled& texts = s_titled[c.id];
    const char* const title = c.text ? c.text : "";
    const char* note = c.more ? c.more : "";
    if (!texts.ability || !*texts.ability)
        note += strspn(note, "\n");
    texts.titledName = std::string(title) + " " + (texts.name ? texts.name : "");
    texts.titledPlural = std::string(title) + " " + (texts.plural ? texts.plural : "");
    texts.notedAbility = std::string(texts.ability ? texts.ability : "") + note;
    self.m_name = *title ? texts.titledName.c_str() : texts.name;
    self.m_plural_name = *title ? texts.titledPlural.c_str() : texts.plural;
    self.special_ability = *note ? texts.notedAbility.c_str() : texts.ability;
    return Done;
}

int creatureFavored(TCreatureTypeTraits&, Call& c) { return number(c, weekBonus(c.id)); }
int creatureRanged(TCreatureTypeTraits& self, Call& c) { return number(c, (self.attributes & creatureShootingArmy) != 0); }
int creatureFightValue(TCreatureTypeTraits& self, Call& c) { return number(c, self.baseFightValue); }
int creatureBandLow(TCreatureTypeTraits& self, Call& c) { return number(c, self.wanderingLow); }
int creatureBandHigh(TCreatureTypeTraits& self, Call& c) { return number(c, self.wanderingHigh); }
int creatureShots(TCreatureTypeTraits& self, Call& c) { return number(c, self.numShots); }
int creatureCasts(TCreatureTypeTraits& self, Call& c) { return number(c, self.m_numSpells); }
int creatureWorth(TCreatureTypeTraits& self, Call& c) { return number(c, self.AI_value); }

int creatureHealthSet(TCreatureTypeTraits& self, Call& c)
{
    // Save the lasting part. What the week adds lies on top of it.
    if (c.args[0] < 1 || c.args[0] > 1000000)
        return fault(c, "the value is out of range");
    if (!Store::set(creatureHealthColumn, Store::ScopeRow, c.id, max(1, c.args[0] - weekHealth(c.id)) + 1))
        return refuse(c, "the saved game is full");
    self.hitPoints = c.args[0];
    return Done;
}

int creatureRaiseCost(TCreatureTypeTraits& self, Call& c)
{
    const int resource = c.args[0];
    if (unsigned(resource) >= NUM_RESOURCES)
        return fault(c, "unknown resource");
    const int full = resource == GOLD ? regularPrice(c.id) : self.cost[resource];
    if (c.args[1] < -full || c.args[1] > 1000000 - full)
        return refuse(c, "a price is 0 to 1000000");
    const int price = full + c.args[1];
    if (!Store::set(creatureCostColumns[resource], Store::ScopeRow, c.id, price + 1))
        return refuse(c, "the saved game is full");
    if (resource == GOLD)
        changePrice(c.id, price);
    else
        self.cost[resource] = price;
    return Done;
}

int creatureTrainInto(TCreatureTypeTraits&, Call& c)
{
    if (!findCreature(c.args[0]))
        return fault(c, "this game lacks the creature");
    if (!beingConfigured())
        return refuse(c, "the upgrades are ready");
    trainInto(c.id, c.args[0]);
    return Done;
}

int creatureRetrain(TCreatureTypeTraits&, Call& c)
{
    if (!findCreature(c.args[0]))
        return fault(c, "this game lacks the creature");
    return beingConfigured() && retrain(c.id, c.args[0], c.args[1] != 0) ? Done :
        refuse(c, "it has an upgrade, or the upgrades are ready");
}

int creatureIs(TCreatureTypeTraits& self, Call& c)
{
    if (unsigned(c.args[0]) >= 32)
        return fault(c, "unknown trait");
    return number(c, (self.attributes >> c.args[0]) & 1);
}

int creatureUsualGrowth(TCreatureTypeTraits& self, Call& c) { return number(c, max(0, self.growthRate - weekGrowth(c.id))); }

static int priceOf(const TCreatureTypeTraits& self, Call& c, bool usual)
{
    const int kind = c.args[0];
    if (unsigned(kind) > NUM_RESOURCES)
        return fault(c, "unknown resource");
    return number(c, kind == NUM_RESOURCES ? 0 : usual && kind == GOLD ? regularPrice(c.id) : self.cost[kind]);
}

int creatureCost(TCreatureTypeTraits& self, Call& c) { return priceOf(self, c, false); }
int creatureUsualCost(TCreatureTypeTraits& self, Call& c) { return priceOf(self, c, true); }
// Towns pair their creatures, and the pairs need not be neighbors in the
// table. Both forms belong to one tier.
int creatureTownUpgrade(TCreatureTypeTraits& self, Call& c)
{
    if (unsigned(self.townType) >= kNumTownTypes || unsigned(self.level) >= kNumCreatureTypesPerTown ||
        originalDwelling(self.townType, self.level) != c.id)
        return handle(c, -1);
    const int next = originalDwelling(self.townType, self.level + kNumCreatureTypesPerTown);
    return handle(c, next != c.id && findCreature(next) && creatureTable[next].level == self.level ? next : -1);
}

int creatureWanders(TCreatureTypeTraits&, Call& c) { return number(c, hasTemplate(MONSTER, c.id)); }
int creatureGrowth(TCreatureTypeTraits& self, Call& c) { return number(c, self.growthRate); }
int creatureGrowthSet(TCreatureTypeTraits& self, Call& c)
{
    // Save the lasting part. What the week adds lies on top of it.
    const int week = weekGrowth(c.id);
    if (c.args[0] < 0 || c.args[0] > 1000)
        return fault(c, "the value is out of range");
    if (!Store::set(creatureGrowthColumn, Store::ScopeRow, c.id, max(0, c.args[0] - week) + 1))
        return refuse(c, "the saved game is full");
    self.growthRate = c.args[0];
    return Done;
}

// -------------------------------------------------------------- Artifact

int artifactId(TArtifactTraits&, Call& c) { return number(c, c.id); }
int artifactName(TArtifactTraits& self, Call& c) { return words(c, self.m_name); }
int artifactText(TArtifactTraits& self, Call& c) { return words(c, self.m_description); }
int artifactGoal(TArtifactTraits&, Call& c) { return number(c, wantedArtifact(c.id)); }
int artifactBanned(TArtifactTraits&, Call& c) { return number(c, visitArtifactBan(c.id)); }
int artifactPrice(TArtifactTraits& self, Call& c) { return number(c, self.m_cost); }
int artifactSet(TArtifactTraits& self, Call& c) { return number(c, self.m_comboType); }
int artifactPart(TArtifactTraits& self, Call& c) { return number(c, self.m_targetCombo); }
int artifactOffer(TArtifactTraits&, Call& c)
{
    return unsigned(c.args[0]) < NUM_RESOURCES ? number(c, artifactOfferPrice(TArtifact(c.id), c.args[0], ADVENTURE_MARKET_COUNT))
        : fault(c, "unknown resource");
}
int artifactFinished(TArtifactTraits&, Call& c)
{
    return number(c, c.id < eArtifactDiplomatsSuit || c.id > eArtifactIronfistOfTheOgre || relicAvailable(c.id));
}

int artifactDisabled(TArtifactTraits& self, Call& c) { return number(c, self.m_disabled); }
int artifactPlaces(TArtifactTraits& self, Call& c) { return number(c, int(self.getAllowableSlots().count())); }
int artifactGoesOn(TArtifactTraits& self, Call& c)
{
    if (c.args[0] < 1 || c.args[0] > kNumArtifactSlots)
        return fault(c, "the body has 19 places");
    return number(c, self.getAllowableSlots()[c.args[0] - 1]);
}

// The table keeps the class as one of five bits.
int artifactQuality(TArtifactTraits& self, Call& c)
{
    int quality = 0;
    while (quality < 4 && self.m_class != 1 << quality)
        ++quality;
    return number(c, self.m_class == 1 << quality ? quality : 0);
}

int artifactQualitySet(TArtifactTraits& self, Call& c)
{
    i32 quality;
    const int answer = change(c, artifactQualityColumn, quality, 0, 4);
    if (answer == Done)
        self.m_class = 1 << quality;
    return answer;
}

// ----------------------------------------------------------------- Skill

int skillId(const TSSkillTraits&, Call& c) { return number(c, c.id); }
int skillBanned(const TSSkillTraits&, Call& c) { return number(c, gpGame->m_ssDisabled[c.id]); }

// ----------------------------------------------------------------- Spell

int spellForce(const TSpellTraits& self, Call& c) { return number(c, self.m_power_factor); }
int spellId(const TSpellTraits&, Call& c) { return number(c, c.id); }
int spellName(const TSpellTraits& self, Call& c) { return words(c, self.m_name); }
int spellShortName(const TSpellTraits& self, Call& c) { return words(c, self.m_abbreviated_name); }
int spellText(const TSpellTraits& self, Call& c) { return words(c, self.m_description[0]); }
int spellMana(const TSpellTraits& self, Call& c)
{
    return unsigned(c.args[0]) <= kNumMasteries ? number(c, self.m_manaCost[c.args[0]]) : fault(c, "a mastery is 0 to 3");
}
int spellBarred(const TSpellTraits&, Call& c) { return number(c, optionBan(c.id)); }
int spellLevel(const TSpellTraits& self, Call& c) { return number(c, self.m_level); }
int spellBanned(const TSpellTraits&, Call& c) { return number(c, gpGame->m_spellDisabledInfo[c.id]); }
int spellSold(const TSpellTraits&, Call& c) { return number(c, !gpGame->m_spellDisabledInfo[c.id] && !optionBan(c.id)); }
int spellEffect(const TSpellTraits& self, Call& c)
{
    return unsigned(c.args[0]) <= eMasteryExpert ? number(c, self.m_mastery_bonus[c.args[0]])
                                                 : fault(c, "a mastery is 0 to 3");
}

int spellHelpful(const TSpellTraits& self, Call& c) { return number(c, self.m_karma == 1); }
int spellHostile(const TSpellTraits& self, Call& c) { return number(c, self.m_karma == -1); }
int spellDamaging(const TSpellTraits& self, Call& c) { return number(c, (self.m_flags & SPELL_FLAG_DAMAGE) != 0); }
int spellArea(const TSpellTraits& self, Call& c) { return number(c, (self.m_flags & SPELL_TARGET_AREA) != 0); }
int spellSchools(const TSpellTraits& self, Call& c) { return number(c, self.m_school); }
int spellEnchants(const TSpellTraits& self, Call& c) { return number(c, (self.m_flags & SPELL_FLAG_AI_ENCHANTMENT) != 0); }

}
}
