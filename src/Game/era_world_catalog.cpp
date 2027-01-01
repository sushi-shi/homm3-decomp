#include "era_world_impl.h"
#include "era_sites.h"
#include "adventureobjecttype.h"
#include "tradpost.h"
#include "recruit.h"
#include "artifact.h"
#include "creaturetype.h"
#include "seerhut.h"
#include "text.h"
#include "era_calendar.h"
#include "era_creatures.h"
#include "era_gear.h"
#include "era_hooks.h"
#include "era_battle_hooks.h"
#include "era_landmarks.h"
#include "era_magic.h"
#include "era_options.h"
#include "era_relics.h"
#include "era_rules.h"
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
extern TSpellTraits g_spellTraitsImp[kNumSpellsAndCreatureEffects];

namespace Era {
extern TArtifactTraits (&artifactTable)[kNumArtifactTypes];

enum { NoSale = 1 };        // a price is divided by it
static int s_sale = NoSale;
static int s_fullPrice[kMaxCreatureRows];

int regularPrice(int unit)
{
    return s_sale > NoSale ? s_fullPrice[unit] : creatureTable[unit].cost[GOLD];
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
    for (int unit = 0; unit < kMaxCreatureRows; ++unit)
        if (unitAvailable(unit)) {
            const int full = regularPrice(unit);
            s_fullPrice[unit] = full;
            creatureTable[unit].cost[GOLD] = full / divisor;
        }
    s_sale = divisor;
}

void endSale() { setSale(NoSale); }

namespace World {

TCreatureTypeTraits* findCreature(int id)
{
    return IsSiegeWeapon(TCreatureType(id)) || (id < kMaxCreatureRows && unitAvailable(id)) ? &creatureTable[id] : NULL;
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

const TSpellTraits* heroSpell(int id)
{
    return unsigned(id) < kNumSpells ? &akSpellTraits[id] : NULL;
}

TSpellTraits* findSpell(int id)
{
    return unsigned(id) < kNumSpellsAndCreatureEffects ? &g_spellTraitsImp[id] : NULL;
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

// The row of the scenario, which nothing saves: Configuring comes again.
static int row(Call& c, i32& cell, int low, int high, bool open = beingConfigured())
{
    if (c.args[0] < low || c.args[0] > high)
        return fault(c, "the value is out of range");
    if (!open)
        return refuse(c, "only Configuring can write into the table");
    cell = c.args[0];
    return Done;
}

static int text(Call& c, int kind, int rank = 0)
{
    return rewrite(kind, c.id, rank, c.text ? c.text : "") ? Done : refuse(c, "the text is too long");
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
static const char* const spellBanColumn = "spell.banned";

// The lasting stats in the order of `improve`. The first seven are those
// that a week can raise.
enum { CreatureStats = CatalogBoostWorth + 1 };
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
    for (id = 0; id < kMaxCreatureRows; ++id) {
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
    for (id = 0; id < kNumSpells; ++id)
        if (Store::get(spellBanColumn, Store::ScopeRow, id))
            gpGame->spellAllocInfo[id] = gpGame->m_spellDisabledInfo[id] = true;
}

int creatureId(TCreatureTypeTraits&, Call& c) { return number(c, c.id); }
int creatureSprite(TCreatureTypeTraits& self, Call& c) { return words(c, self.m_sprite_name); }
int creatureName(TCreatureTypeTraits& self, Call& c) { return words(c, self.m_name); }
int creaturePlural(TCreatureTypeTraits& self, Call& c) { return words(c, self.m_plural_name); }
int creatureNameSet(TCreatureTypeTraits&, Call& c) { return text(c, TextUnit); }
int creaturePluralSet(TCreatureTypeTraits&, Call& c) { return text(c, TextUnits); }
int creatureAbility(TCreatureTypeTraits&, Call& c) { return words(c, tableText(TextAbility, c.id)); }
int creatureAbilitySet(TCreatureTypeTraits&, Call& c) { return text(c, TextAbility); }
int creatureFaction(TCreatureTypeTraits& self, Call& c) { return number(c, self.townType); }
int creatureFactionSet(TCreatureTypeTraits& self, Call& c)
{
    i32 town;
    const int answer = row(c, town, eTownNeutral, kNumTownTypes - 1);
    if (answer == Done)
        self.townType = TTownType(town);
    return answer;
}
int creatureTier(TCreatureTypeTraits& self, Call& c) { return number(c, self.level + 1); }
int creatureTierSet(TCreatureTypeTraits& self, Call& c)
{
    i32 tier;
    const int answer = row(c, tier, 1, 10);
    if (answer == Done)
        self.level = tier - 1;
    return answer;
}
int creatureUpgrade(TCreatureTypeTraits&, Call& c)
{
    const int next = gpGame->get_upgraded_creature_type(TCreatureType(c.id));
    return number(c, unitAvailable(next) ? next : eCreatureNone);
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
int creatureAttackSet(TCreatureTypeTraits& self, Call& c) { return row(c, self.attackSkill, 0, 1000); }
int creatureDefenseSet(TCreatureTypeTraits& self, Call& c) { return row(c, self.defenseSkill, 0, 1000); }
int creatureMinDamageSet(TCreatureTypeTraits& self, Call& c) { return row(c, self.damageLowBound, 0, 1000); }
int creatureMaxDamageSet(TCreatureTypeTraits& self, Call& c) { return row(c, self.damageHighBound, 0, 1000); }
int creatureSpeedSet(TCreatureTypeTraits& self, Call& c) { return row(c, self.speed, 0, 1000); }
int creatureShotsSet(TCreatureTypeTraits& self, Call& c) { return row(c, self.numShots, 0, 1000); }
int creatureCastsSet(TCreatureTypeTraits& self, Call& c) { return row(c, self.m_numSpells, 0, 1000); }
int creatureBandLowSet(TCreatureTypeTraits& self, Call& c) { return row(c, self.wanderingLow, 0, 1000000); }
int creatureBandHighSet(TCreatureTypeTraits& self, Call& c) { return row(c, self.wanderingHigh, 0, 1000000); }
int creatureFightValueSet(TCreatureTypeTraits& self, Call& c) { return row(c, self.baseFightValue, 0, 1000000); }
int creatureWorthSet(TCreatureTypeTraits& self, Call& c) { return row(c, self.AI_value, 0, 1000000); }

int creatureSetCost(TCreatureTypeTraits& self, Call& c)
{
    if (unsigned(c.args[0]) >= NUM_RESOURCES || c.args[1] < 0 || c.args[1] > 1000000)
        return fault(c, "expected a resource and a price up to 1000000");
    if (!beingConfigured())
        return refuse(c, "only Configuring can write into the table, see raiseCost");
    self.cost[c.args[0]] = c.args[1];
    return Done;
}

int creatureHordeGrowth(TCreatureTypeTraits& self, Call& c) { return number(c, self.horde_growth_rate); }
int creatureHordeGrowthSet(TCreatureTypeTraits& self, Call& c)
{
    i32 growth;
    const int answer = row(c, growth, 0, 1000);
    if (answer == Done)
        self.horde_growth_rate = short(growth);
    return answer;
}

int creatureNativeUpgrade(TCreatureTypeTraits&, Call& c)
{
    const int better = UpgradedCreatureType(TCreatureType(c.id));
    return handle(c, unitAvailable(better) && better != c.id ? better : eCreatureNone);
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
    if (unsigned(c.args[0]) > CatalogBoostGrowth || c.args[1] < 0)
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
    // Shape and kind belong to the row of the scenario.
    static const unsigned shape = creatureDoubleWide | creatureShootingArmy | creatureKing1 | creatureKing2 |
        creatureKing3 | creatureDragon;
    const unsigned bit = unsigned(c.args[0]) < 32 ? 1u << c.args[0] : 0;
    if (beingConfigured() && c.args[0] == TraitReturns) {
        flyBack(c.id, c.args[1] != 0);
        return Done;
    }
    if (beingConfigured() && (bit & (lasting | shape))) {
        self.attributes = c.args[1] ? self.attributes | bit : self.attributes & ~bit;
        return Done;
    }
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
    if (beingConfigured())
        return row(c, self.hitPoints, 1, 1000000);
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
        return handle(c, eCreatureNone);
    const int next = originalDwelling(self.townType, self.level + kNumCreatureTypesPerTown);
    return handle(c, next != c.id && findCreature(next) && creatureTable[next].level == self.level ? next : eCreatureNone);
}

int creatureWanders(TCreatureTypeTraits&, Call& c) { return number(c, hasTemplate(MONSTER, c.id)); }
int creatureGrowth(TCreatureTypeTraits& self, Call& c) { return number(c, self.growthRate); }
int creatureGrowthSet(TCreatureTypeTraits& self, Call& c)
{
    if (beingConfigured())
        return row(c, self.growthRate, 0, 1000);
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
int artifactNameSet(TArtifactTraits&, Call& c) { return text(c, TextArtifactName); }
int artifactDescription(TArtifactTraits&, Call& c) { return words(c, tableText(TextArtifact, c.id)); }
int artifactDescriptionSet(TArtifactTraits&, Call& c) { return text(c, TextArtifact); }
int artifactPriceSet(TArtifactTraits& self, Call& c) { return row(c, self.m_cost, 0, 1000000); }

int artifactKind(TArtifactTraits& self, Call& c) { return number(c, self.m_allowableSlotMask); }
int artifactKindSet(TArtifactTraits& self, Call& c) { return row(c, self.m_allowableSlotMask, CatalogWearHead, CatalogWearSpellbook, tablesOpen()); }

// What the engine does for the bearer, if anybody can wear the artifact.
static ArtifactEffects* effectsOf(Call& c, int& answer, bool open = beingConfigured())
{
    ArtifactEffects* effects = open ? artifactEffects(c.id) : NULL;
    answer = effects ? Done : refuse(c, "only Configuring can give this to an artifact, and only if it can be worn");
    return effects;
}

int artifactStrengthen(TArtifactTraits&, Call& c)
{
    int answer;
    if (unsigned(c.args[0]) >= kNumPrimarySkills)
        return fault(c, "a primary skill is 0 to 3");
    if (ArtifactEffects* effects = effectsOf(c, answer, tablesOpen())) {
        int& bonus = effects->primary[c.args[0]];
        const int before = bonus;
        bonus = max(-20, min(20, bonus + max(-40, min(40, c.args[1]))));
        // The heroes of the map wear their equipment already.
        for (int id = 0; beingPrepared() && id < kNumHeroes; ++id) {
            hero& who = gpGame->heroPool[id];
            for (int slot = 0; slot < kNumArtifactSlots; ++slot)
                if (who.get_artifact(TArtifactSlot(slot)).type == c.id)
                    who.AdjustPrimarySkill(c.args[0], bonus - before);
        }
    }
    return answer;
}

int artifactLend(TArtifactTraits&, Call& c)
{
    int answer;
    if (unsigned(c.args[0]) >= kNumSpells)
        return fault(c, "unknown spell");
    if (effectsOf(c, answer))
        lendSpell(c.id, c.args[0]);
    return answer;
}

int artifactFreeAttack(TArtifactTraits&, Call& c)
{
    const ArtifactEffects* effects = artifactEffects(c.id);
    return number(c, effects && effects->freeAttack);
}

int artifactFreeAttackSet(TArtifactTraits&, Call& c)
{
    int answer;
    if (ArtifactEffects* effects = effectsOf(c, answer))
        effects->freeAttack = c.args[0] != 0;
    return answer;
}

int artifactPackIncome(TArtifactTraits&, Call& c)
{
    const ArtifactEffects* effects = artifactEffects(c.id);
    return number(c, effects && effects->packIncome);
}

int artifactPackIncomeSet(TArtifactTraits&, Call& c)
{
    int answer;
    if (ArtifactEffects* effects = effectsOf(c, answer))
        effects->packIncome = c.args[0] != 0;
    return answer;
}

int artifactSpare(TArtifactTraits&, Call& c)
{
    const ArtifactEffects* effects = artifactEffects(c.id);
    return number(c, effects ? effects->spare : int(SpareAnywhere));
}

int artifactSpareSet(TArtifactTraits&, Call& c)
{
    int answer;
    if (unsigned(c.args[0]) > SpareForAll)
        return fault(c, "expected 0 to 2");
    if (ArtifactEffects* effects = effectsOf(c, answer))
        effects->spare = c.args[0];
    return answer;
}

int artifactGoal(TArtifactTraits&, Call& c) { return number(c, wantedArtifact(c.id)); }
int artifactBanned(TArtifactTraits&, Call& c) { return number(c, visitArtifactBan(c.id)); }

// Treasure, minor, major or relic. Nobody finds the others by chance.
static bool drawnClass(int artifactClass) { return artifactClass > ArtifactClassSpecial; }

// A pool never runs dry: a prize, a spell of each level and the four subjects
// of a university stay.
int artifactBan(TArtifactTraits&, Call& c)
{
    if (wantedArtifact(c.id))
        return refuse(c, "somebody asks for the artifact");
    int other = 0;
    while (other < kNumArtifacts && (other == c.id || gpGame->reservedArtifactInfo[other] || akArtifactTraits[other].m_disabled ||
                                     !drawnClass(akArtifactTraits[other].m_class)))
        ++other;
    return other < kNumArtifacts && banArtifact(c.id) ? Done : refuse(c, "it is the last one that can be drawn");
}

int artifactPrice(TArtifactTraits& self, Call& c) { return number(c, self.m_cost); }
int artifactSet(TArtifactTraits& self, Call& c) { return number(c, self.m_comboType); }
int artifactWhole(TArtifactTraits& self, Call& c)
{
    const int set = self.m_targetCombo;
    return number(c, unsigned(set) < kNumCombinationArtifacts ? int(g_combinationArtifacts[set].m_artifactId) : eArtifactNone);
}

int artifactParts(TArtifactTraits&, Call& c)
{
    for (int set = 0; set < kNumCombinationArtifacts; ++set)
        if (g_combinationArtifacts[set].m_artifactId == c.id) {
            for (int id = 0; id < kNumArtifactTypes; ++id)
                if (g_combinationArtifacts[set].m_components[id])
                    append(c, id);
            break;
        }
    return Done;
}

int artifactPart(TArtifactTraits& self, Call& c) { return number(c, self.m_targetCombo); }
int artifactOffer(TArtifactTraits&, Call& c)
{
    return unsigned(c.args[0]) < NUM_RESOURCES ? number(c, artifactOfferPrice(TArtifact(c.id), c.args[0], ADVENTURE_MARKET_COUNT))
        : fault(c, "unknown resource");
}
int artifactFinished(TArtifactTraits&, Call& c)
{
    return number(c, !unfinishedArtifact(c.id) || relicAvailable(c.id));
}

int artifactDisabled(TArtifactTraits& self, Call& c) { return number(c, self.m_disabled); }
int artifactDisabledSet(TArtifactTraits& self, Call& c)
{
    if (!tablesOpen())
        return refuse(c, "the map has drawn its artifacts");
    self.m_disabled = c.args[0] != 0;
    return Done;
}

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
    int quality = CatalogQualitySpecial;
    while (quality < CatalogQualityRelic && self.m_class != 1 << quality)
        ++quality;
    return number(c, self.m_class == 1 << quality ? quality : CatalogQualitySpecial);
}

int artifactQualitySet(TArtifactTraits& self, Call& c)
{
    i32 quality;
    const int answer = beingConfigured() ? row(c, quality, CatalogQualitySpecial, CatalogQualityRelic)
        : change(c, artifactQualityColumn, quality, CatalogQualitySpecial, CatalogQualityRelic);
    if (answer == Done)
        self.m_class = 1 << quality;
    return answer;
}

// ----------------------------------------------------------------- Skill

int skillId(const TSSkillTraits&, Call& c) { return number(c, c.id); }
int skillName(const TSSkillTraits&, Call& c) { return words(c, tableText(TextSkill, c.id)); }
int skillNameSet(const TSSkillTraits&, Call& c) { return text(c, TextSkill); }
int skillText(const TSSkillTraits&, Call& c)
{
    return c.args[0] >= eMasteryBasic && c.args[0] <= CatalogMasteryGrandmaster
        ? words(c, tableText(TextSkill, c.id, c.args[0])) : fault(c, "a rank is 1 to 5");
}
int skillSetText(const TSSkillTraits&, Call& c)
{
    return c.args[0] >= eMasteryBasic && c.args[0] <= CatalogMasteryGrandmaster
        ? text(c, TextSkill, c.args[0]) : fault(c, "a rank is 1 to 5");
}

int rulesBuildingText(Call& c)
{
    const int place = c.args[1] - SPECIAL_BUILDING_ID;
    return unsigned(c.args[0]) < kNumTownTypes && unsigned(place) < SPECIAL_BUILDING_TEXT_ROWS
        ? words(c, tableText(TextBuilding, c.args[0], place))
        : fault(c, "expected a faction and a special building");
}

int rulesSetBuildingText(Call& c)
{
    const int place = c.args[1] - SPECIAL_BUILDING_ID;
    if (unsigned(c.args[0]) >= kNumTownTypes || unsigned(place) >= SPECIAL_BUILDING_TEXT_ROWS)
        return fault(c, "expected a faction and a special building");
    return rewrite(TextBuilding, c.args[0], place, c.text ? c.text : "") ? Done : refuse(c, "the text is too long");
}

int rulesDescribeSpecialty(Call& c)
{
    if (!beingConfigured())
        return refuse(c, "only Configuring can write into the table");
    return describeSpecialty(c.args[0], c.args[1], c.text ? c.text : "") ? Done : refuse(c, "the text is too long");
}

int rulesAddSet(Call& c)
{
    if (!findArtifact(c.args[0]))
        return fault(c, "this game lacks the artifact");
    for (int i = 0; i < c.listc; ++i)
        if (!findArtifact(c.list[i]))
            return fault(c, "this game lacks one of the parts");
    return beingConfigured() && addRecipe(c.args[0], c.list, c.listc) ? Done
        : refuse(c, "the parts do not fit on a body, a part belongs to another set, or there are too many sets");
}

int skillBanned(const TSSkillTraits&, Call& c) { return number(c, gpGame->m_ssDisabled[c.id]); }

int skillBan(const TSSkillTraits&, Call& c)
{
    int others = 0;
    for (int id = 0; id < kNumSecSkills; ++id)
        if (id != c.id && !gpGame->m_ssDisabled[id])
            ++others;
    if (others < UNIVERSITY_SKILL_COUNT)
        return refuse(c, "a university needs four subjects");
    gpGame->m_ssDisabled[c.id] = true;
    return Done;
}

// ----------------------------------------------------------------- Spell

int spellForce(TSpellTraits& self, Call& c) { return number(c, self.m_power_factor); }
int spellId(TSpellTraits&, Call& c) { return number(c, c.id); }
int spellName(TSpellTraits& self, Call& c) { return words(c, self.m_name); }
int spellShortName(TSpellTraits& self, Call& c) { return words(c, self.m_abbreviated_name); }
int spellText(TSpellTraits& self, Call& c) { return words(c, self.m_description[eMasteryNone]); }
int spellDescribed(TSpellTraits& self, Call& c)
{
    return unsigned(c.args[0]) <= kNumMasteries ? words(c, self.m_description[c.args[0]]) : fault(c, "a mastery is 0 to 3");
}
int spellMana(TSpellTraits& self, Call& c)
{
    return unsigned(c.args[0]) <= kNumMasteries ? number(c, self.m_manaCost[c.args[0]]) : fault(c, "a mastery is 0 to 3");
}
int spellBarred(TSpellTraits&, Call& c) { return number(c, optionBan(c.id)); }
int spellLevel(TSpellTraits& self, Call& c) { return number(c, self.m_level); }
int spellBanned(TSpellTraits&, Call& c) { return number(c, c.id < kNumSpells && gpGame->m_spellDisabledInfo[c.id]); }

int spellBan(TSpellTraits& self, Call& c)
{
    if (c.id >= kNumSpells)
        return refuse(c, "no hero can learn it");
    int other = 0;
    while (other < kNumSpells && (other == c.id || gpGame->m_spellDisabledInfo[other] ||
                                  akSpellTraits[other].m_level != self.m_level ||
                                  akSpellTraits[other].m_school == const_invalid_school))
        ++other;
    if (other == kNumSpells)
        return refuse(c, "it is the last spell of its level");
    if (!Store::set(spellBanColumn, Store::ScopeRow, c.id, true))
        return refuse(c, "the saved game is full");
    gpGame->spellAllocInfo[c.id] = gpGame->m_spellDisabledInfo[c.id] = true;
    return Done;
}

int spellSold(TSpellTraits&, Call& c) { return number(c, c.id < kNumSpells && !gpGame->m_spellDisabledInfo[c.id] && !optionBan(c.id)); }
int spellEffect(TSpellTraits& self, Call& c)
{
    return unsigned(c.args[0]) <= eMasteryExpert ? number(c, self.m_mastery_bonus[c.args[0]])
                                                 : fault(c, "a mastery is 0 to 3");
}

int spellHelpful(TSpellTraits& self, Call& c) { return number(c, self.m_karma == HelpfulKarma); }
int spellHostile(TSpellTraits& self, Call& c) { return number(c, self.m_karma == HostileKarma); }
int spellDamaging(TSpellTraits& self, Call& c) { return number(c, (self.m_flags & SPELL_FLAG_DAMAGE) != 0); }
int spellArea(TSpellTraits& self, Call& c) { return number(c, (self.m_flags & SPELL_TARGET_AREA) != 0); }
int spellSchools(TSpellTraits& self, Call& c) { return number(c, self.m_school); }
int spellEnchants(TSpellTraits& self, Call& c) { return number(c, (self.m_flags & SPELL_FLAG_AI_ENCHANTMENT) != 0); }

static int spellFlag(TSpellTraits& self, Call& c, unsigned bit)
{
    i32 on;
    const int answer = row(c, on, false, true);
    if (answer == Done)
        self.m_flags = on ? self.m_flags | bit : self.m_flags & ~bit;
    return answer;
}

// One of the four numbers by mastery.
static int byMastery(Call& c, i32 (&cells)[kNumMasteries + 1], int low, int high)
{
    if (unsigned(c.args[0]) > eMasteryExpert || c.args[1] < low || c.args[1] > high)
        return fault(c, "a mastery is 0 to 3, or the number is out of range");
    if (!beingConfigured())
        return refuse(c, "only Configuring can write into the table");
    cells[c.args[0]] = c.args[1];
    return Done;
}

static int limit(Call& c, int SpellLimits::*field, int low, int high)
{
    SpellLimits* rules = changeLimits(c.id);
    if (c.args[0] < low || c.args[0] > high)
        return fault(c, "the value is out of range");
    if (!rules)
        return refuse(c, "only Configuring can write into the table");
    rules->*field = c.args[0];
    return Done;
}

static int limit(Call& c, bool SpellLimits::*field)
{
    SpellLimits* rules = changeLimits(c.id);
    if (!rules)
        return refuse(c, "only Configuring can write into the table");
    rules->*field = c.args[0] != 0;
    return Done;
}

int spellLevelSet(TSpellTraits& self, Call& c) { return row(c, self.m_level, 0, MAX_SPELL_LEVEL); }
int spellForceSet(TSpellTraits& self, Call& c) { return row(c, self.m_power_factor, -100000, 100000); }
int spellDamagingSet(TSpellTraits& self, Call& c) { return spellFlag(self, c, SPELL_FLAG_DAMAGE); }
int spellAdventure(TSpellTraits& self, Call& c) { return number(c, (self.m_flags & SPELL_FLAG_ADVENTURE) != 0); }
int spellAdventureSet(TSpellTraits& self, Call& c) { return spellFlag(self, c, SPELL_FLAG_ADVENTURE); }
int spellSchoolsSet(TSpellTraits& self, Call& c)
{
    i32 schools;
    const int answer = row(c, schools, 0, eSchoolAll);
    if (answer == Done)
        self.m_school = TSpellSchool(schools);
    return answer;
}

int spellSetMana(TSpellTraits& self, Call& c) { return byMastery(c, self.m_manaCost, 0, 1000); }
int spellSetEffect(TSpellTraits& self, Call& c) { return byMastery(c, self.m_mastery_bonus, INT_MIN, INT_MAX); }
int spellSetWorth(TSpellTraits& self, Call& c) { return byMastery(c, self.m_AI_value, INT_MIN, INT_MAX); }
int spellSetOdds(TSpellTraits& self, Call& c)
{
    if (unsigned(c.args[0]) >= kNumTownTypes || c.args[1] < 0 || c.args[1] > 100)
        return fault(c, "expected a faction and a weight up to 100");
    if (!beingConfigured())
        return refuse(c, "only Configuring can write into the table");
    self.m_townGetsItChance[c.args[0]] = c.args[1];
    return Done;
}

int spellWard(TSpellTraits&, Call& c) { return number(c, spellLimits(c.id).ward); }
int spellWardSet(TSpellTraits&, Call& c) { return limit(c, &SpellLimits::ward, eArtifactNone, kNumArtifactTypes - 1); }
int spellVictims(TSpellTraits&, Call& c) { return number(c, spellLimits(c.id).recipient); }
int spellVictimsSet(TSpellTraits&, Call& c) { return limit(c, &SpellLimits::recipient, SpellRecipientAny, SpellRecipientNonliving); }
int spellTrap(TSpellTraits&, Call& c) { return number(c, spellLimits(c.id).trap); }
int spellTrapSet(TSpellTraits&, Call& c) { return limit(c, &SpellLimits::trap, SpellTrapOrdinary, SpellTrapHostile); }
int spellResistible(TSpellTraits&, Call& c) { return number(c, spellLimits(c.id).creatureResistance); }
int spellResistibleSet(TSpellTraits&, Call& c) { return limit(c, &SpellLimits::creatureResistance); }
int spellRenews(TSpellTraits&, Call& c) { return number(c, spellLimits(c.id).renews); }
int spellRenewsSet(TSpellTraits&, Call& c) { return limit(c, &SpellLimits::renews); }
int spellAmountShown(TSpellTraits&, Call& c) { return number(c, spellLimits(c.id).amountShown); }
int spellAmountShownSet(TSpellTraits&, Call& c) { return limit(c, &SpellLimits::amountShown); }

int spellMixSummons(TSpellTraits&, Call& c)
{
    SpellLimits* rules = changeLimits(c.id);
    if (!rules)
        return refuse(c, "only Configuring can write into the table");
    rules->mixedSummons = true;
    rules->fullArmyWarning = rules->fullArmyWarning || c.args[0] != 0;
    return Done;
}

int spellScrollNote(TSpellTraits&, Call& c) { return words(c, scrollNote(c.id)); }
int spellScrollNoteSet(TSpellTraits&, Call& c)
{
    writeScroll(c.id, c.text ? c.text : "");
    return Done;
}

int rulesReadSpells(Call& c)
{
    return beingConfigured() && readSpells(c.text, c.args[1] != 0, c.args[2]) ? Done : refuse(c, "the table is missing");
}

int rulesReadRumours(Call& c)
{
    return beingConfigured() && readRumours(c.text) ? Done : refuse(c, "the table is missing or was read before");
}

}
}
