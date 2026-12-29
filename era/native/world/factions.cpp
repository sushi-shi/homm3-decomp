#include "../book.h"

namespace Era::Native {
namespace {
using namespace creature;
enum { Castle, Rampart, Tower, Inferno, Necropolis, Dungeon, Stronghold, Fortress, Conflux };
enum { Skill, Troops, Fixed = 4, Speed, Train };

void utopia(const Book&, const AdventureEnd& e, AdventureEndResult& r)
{
    if (e.visit.object == 25 && e.arrived && e.sameObject && e.progress.empty &&
        e.visit.human && e.currentPlayer)
        r.task = VisitTaskTown;
}

void construction(const Book& b, const DragonTown& e, DragonTownResult& r)
{
    static constexpr int rare[] = {
        resource::gems, resource::crystal, resource::gems, resource::mercury, resource::mercury,
        resource::sulfur, resource::crystal, resource::sulfur, resource::mercury
    };
    if (unsigned(e.faction) > Conflux) return;
    const auto& text = b.text.dragon_towns;
    if (e.towns >= 48 || !e.clear) {
        label(r.message, e.towns >= 48 ? text.townLimit() : text.noSpace());
        return;
    }
    r.fort = r.guild = 3;
    r.build = 1;
    for (int i = 0; i < 7; ++i) {
        const int preferred = i == rare[e.faction] ? 1 : 0;
        r.price[i] = b.measure("dragon_towns", Metric::Cost, 0, preferred, 0, 0, 1000000, priceOf(i));
        if (e.stock[i] < r.price[i]) r.build = 0;
    }
    label(r.message, r.build ? text.rebuild() : text.noSupplies());
}

void chooseTowns(const Book& b, const TownTypes& e, TownTypesResult& r)
{
    r.box.kind = BoxCheck;
    r.box.count = 9;
    label(r.box.text, b.text.neutral_towns.choose());
    label(r.deny, b.text.neutral_towns.noSelection());
    for (int i = 0; i < 9; ++i) {
        r.box.marks[i] = e.last < 0 || (e.last & (1 << i));
        label(r.box.rows[i], i == Conflux && b.has("neutral_town") ? b.text.neutral_town.name() : e.names[i]);
    }
}

int guild(int town)
{
    return town == Castle ? 4 : town == Stronghold || town == Fortress ? 3 : 5;
}

void convertTown(const Book& b, const TownSelection& e, TownSelectionResult& r)
{
    if (unsigned(e.faction) > Conflux || (e.allowed & (1 << e.faction))) return;
    int choices[9], count = 0;
    for (int t = 0; t < 9; ++t)
        if (e.allowed & (1 << t)) choices[count++] = t;
    if (!count) return;
    r.faction = choices[b.roll(0, count - 1)];
    for (int i = 0; i < 7; ++i)
        if (unsigned(e.tiers[i]) < 7) r.line[i] = e.tiers[i];
    r.level = guild(r.faction);
}

// A tier owns both pairs, the single-creature dwelling templates on the
// map and any older elemental altar. The messenger altars share original
// Conflux templates, so they are sources only in the forward direction.
struct Line {
    int basic, elite, dwelling, upgraded;
    int original, improved, site, altar;
};
constexpr Line lines[] = {
    {halfling,      rogue,        73, 78, pixie,            sprite,           59, -1},
    {boar,          nomad,        75, 77, airElemental,     stormElemental,   69,  7},
    {fireMessenger, airMessenger, 16,  7, waterElemental,   iceElemental,     72, 47},
    {werewolf,      troll,        98, 79, fireElemental,    energyElemental,  71, 16},
    {sorceress,     enchanter,    97, 66, earthElemental,   magmaElemental,   70, 13},
    {hellSteed,     nightmare,    99, 92, psychicElemental, magicElemental,   60, -1},
    {gorynych,      rustDragon,   91, 65, firebird,         phoenix,          61, -1}
};

void neutrals(const Book&, const FactionSetup& e, FactionSetupResult& r)
{
    r.options.neutral = e.expanded;
}

void neutralRoster(const Book&, const TownRoster& e, TownRosterResult& r)
{
    if (!e.expanded || e.town != Conflux || unsigned(e.tier) >= 7) return;
    r.basic = lines[e.tier].basic;
    r.upgrade = lines[e.tier].elite;
    r.castleReduction = 0;
}

void neutralTraits(const Book& b, const Creature& e, CreatureResult& r)
{
    if (!e.policy.neutral) return;
    int tier = 0;
    while (tier < 7 && lines[tier].basic != e.id && lines[tier].elite != e.id) ++tier;
    if (tier == 7) return;
    r.town = Conflux;
    r.tier = tier;
    const int grade = lines[tier].elite == e.id ? 2 : 1;
    if (tier != 2)
        r.growth = b.measure("neutral_town", Metric::Growth, r.growth, tier + 1, 0, 1, 255, unitsOf(e.id));
    // Morning training makes Rogues cost the same as Halflings.
    const bool shared = tier == 0 && b.has("masters_of_life");
    if (shared || e.id == rogue || tier == 2 || tier == 6)
        r.cost[resource::gold] = b.measure("neutral_town", Metric::Cost, r.cost[resource::gold],
                                          shared ? 1 : grade, tier + 1, 0, 1000000, priceOf(resource::gold, e.id));
    switch (e.id) {
    case fireMessenger: case airMessenger: {
        const bool air = e.id == airMessenger;
        r.fight = e.peerFight;
        r.value = e.peerValue;
        r.growth = e.peerGrowth;
        r.horde = e.peerHorde;
        r.speed = air ? 8 : 5;
        r.attack = air ? 10 : 8;
        r.defense = 8;
        r.minDamage = air ? 4 : 3;
        r.maxDamage = air ? 6 : 5;
        r.flying = air;
        r.mindImmune = r.wide = r.breath = r.around = r.shooter = r.king = 0;
        break;
    }
    case gorynych:
        r.cost[resource::mercury] = 1;
        break;
    case rustDragon:
        r.minDamage = 30;
        r.speed = 15;
        r.cost[resource::mercury] = 5;
        r.cost[resource::sulfur] = 0;
        r.fight = b.measure("neutral_town", Metric::Power, e.peerFight);
        r.value = b.measure("neutral_town", Metric::Power, e.peerValue);
        break;
    }
}

void messengers(const Book& b, const Description& e, DescriptionResult& r)
{
    if (e.kind != 0) return;
    if (e.id == fireMessenger) label(r.text, b.text.neutral_town.fireMessenger());
    if (e.id == airMessenger) label(r.text, b.text.neutral_town.airMessenger());
}

void neutralFort(const Book&, const HillFort& e, HillFortResult& r)
{
    if (!e.policy.neutral || e.mapSetup) return;
    for (const auto& pair : lines) {
        if (e.creature == pair.basic) r.upgrade = pair.elite;
        if (e.creature == pair.original) r.upgrade = pair.improved;
    }
}

void outpost(const Book& b, const Settlement& e, SettlementResult& r)
{
    if (!e.policy.neutral || e.site < 0) return;
    for (const auto& pair : lines) {
        const bool forward = e.site == pair.site || e.site == pair.altar;
        if (!forward && (pair.basic == fireMessenger || (e.site != pair.dwelling && e.site != pair.upgraded)))
            continue;
        const bool elite = e.policy.dwellings &&
            b.roll(0, 9999) < b.measure("upgraded_dwellings", Metric::Chance, 0);
        r.site = forward ? (elite ? pair.upgraded : pair.dwelling) : pair.site;
        r.unit = forward ? (elite ? pair.elite : pair.basic) : (elite ? pair.improved : pair.original);
        return;
    }
}

void recruit(RecruitsResult& r, int slot, int type, int low, int high)
{
    r.unit[slot] = type;
    r.low[slot] = low;
    r.high[slot] = high;
}

void neutralRecruits(const Book&, const Recruits& e, RecruitsResult& r)
{
    if (!e.policy.neutral || e.hero < 128 || e.hero > 143) return;
    recruit(r, 0, halfling, 30, 45);
    recruit(r, 1, boar, 2, 6);
    recruit(r, 2, -1, 0, 0);
}

// The first HeroStart pass sets defaults before HeroExtra applies the
// scenario's own skills and stacks. Neither pass runs when a save opens.
void neutralStart(const Book&, const HeroStart& e, HeroStartResult& r)
{
    if (!e.loading || !e.policy.neutral || e.hero < 128 || e.hero > 143) return;
    if (e.hero == 133) {
        r.skill[skill::tactics] = r.skill[skill::estates] = 0;
        r.skill[skill::armorer] = 2;
    }
    for (int& unit : r.unit)
        for (const auto& pair : lines)
            if (unit == pair.original) unit = pair.basic;
            else if (unit == pair.improved) unit = pair.elite;
}

void talent(ChampionResult& r, int kind, int subject, const std::string& title,
            const std::string& detail, int attack = 0, int defense = 0, int damage = 0)
{
    r = {};
    r.picture = r.alternate = r.upgrade = -1;
    r.kind = kind;
    r.target = subject;
    r.attack = attack;
    r.defense = defense;
    r.damage = damage;
    label(r.title, title);
    label(r.detail, detail);
}

void specialty(const Book& b, ChampionResult& r, int subject)
{
    const std::string name = b.name(thingSkill, subject);
    talent(r, Skill, subject, name, b.text.rebalanced_heroes.skillBonus(name));
}

void fixed(const Book& b, ChampionResult& r, int unit, int attack, int defense, int damage)
{
    const std::string name = b.name(thingUnits, unit);
    const auto detail = b.text.rebalanced_heroes.troopBonus(str::troops{name}, num::attack{attack},
                                                           num::defense{defense}, num::damage{damage});
    talent(r, Fixed, unit, name, detail, attack, defense, damage);
}

int neutralExperience(const Book& b)
{
    return b.measure("neutral_town", Metric::Reward, 0, 0, 0, 0, 1000000);
}

void neutralHeroes(const Book& b, const Champion& e, ChampionResult& r)
{
    if (!e.policy.neutral) return;
    const auto& text = b.text.neutral_town;
    switch (e.hero) {
    case 128: fixed(b, r, werewolf, 2, 1, 2); break;
    case 129: specialty(b, r, skill::estates); break;
    case 130: specialty(b, r, skill::artillery); break;
    case 131: talent(r, Speed, 2, text.speed(), text.speedBonus()); break;
    case 132: fixed(b, r, sorceress, 3, 3, 3); break;
    case 133: specialty(b, r, skill::armorer); break;
    case 134: talent(r, Troops, fireMessenger, text.messengers(), text.messengerBonus()); break;
    case 135: talent(r, Skill, skill::learning, text.learning(), text.learningBonus(neutralExperience(b))); break;
    }
}

void neutralBonus(const Book& b, const LegacyBonus& e, LegacyBonusResult& r)
{
    if (e.policy.neutral && e.hero == 135) r.experience += neutralExperience(b);
}

void birds(const Book& b, const FactionSetup& e, FactionSetupResult& r)
{
    r.options.conflux = !(e.expanded && b.has("neutral_town"));
}

void birdGrowth(const Book& b, const TownRoster& e, TownRosterResult& r)
{
    if (e.town == Conflux && e.tier == 6 && r.basic == firebird && r.upgrade == phoenix &&
        !b.has("enhanced_monsters"))
        r.castleReduction = b.measure("conflux_birds", Metric::Growth, 0, 0, 0, 0, 255);
}

void dragons(const Book&, const FactionSetup& e, FactionSetupResult& r)
{
    r.options.rampart = e.expanded;
}

void dragonRoster(const Book& b, const TownRoster& e, TownRosterResult& r)
{
    if (!e.expanded || e.town != Rampart || e.tier != 6) return;
    r.basic = faerieDragon;
    r.upgrade = diamondDragon;
    r.castleReduction = b.measure("rampart_dragons", Metric::Growth, 0, 0, 0, 0, 255);
}

void dragonTraits(const Book& b, const Creature& e, CreatureResult& r)
{
    if (!e.policy.rampart || (e.id != faerieDragon && e.id != diamondDragon)) return;
    r.tier = 6;
    if (e.id == faerieDragon) r.cost[resource::gems] = 0;
    if (!e.policy.enhanced) {
        // The game charges only the positive differences in each
        // direction, so the two grades can require different resources.
        const int grade = e.id == faerieDragon ? 1 : 2;
        std::fill_n(r.cost, 7, 0);
        r.cost[resource::crystal] = b.measure("rampart_dragons", Metric::Cost, 0, grade, 0, 1, 1000000, priceOf(resource::crystal, e.id));
        r.cost[resource::gold] = b.measure("rampart_dragons", Metric::Cost, 0, grade, 0, 1, 1000000, priceOf(resource::gold, e.id));
    } else if (e.id == faerieDragon) {
        r.cost[resource::crystal] = 8;
    }
}

void dragonFort(const Book&, const HillFort& e, HillFortResult& r)
{
    if (e.policy.rampart && !e.mapSetup && !e.elsewhere &&
        !e.policy.enhanced && e.creature == diamondDragon)
        r.upgrade = faerieDragon;
}

// Retraining belongs to these two venues only. It never forms a cycle
// in the global upgrade relation used by hero specialties and map logic.
void dragonExchange(const Book& b, const TownUpgrade& e, TownUpgradeResult& r)
{
    if (r.target < 0 && e.creature == diamondDragon && e.town == Rampart &&
        e.upgradedDwelling && !b.has("enhanced_monsters"))
        r.target = faerieDragon;
}

// The separate Inferno-only roster remains useful on its own. If it is
// selected, its numeric terms already supply the overlapping changes.
void balanceTroops(const Book& b, const Creature& e, CreatureResult& r)
{
    const bool inferno = !b.selected("inferno_muster");
    const bool enhanced = e.policy.enhanced;
    switch (e.id) {
    case halfling:
        if (!e.policy.neutral) {
            r.defense += 2;
            r.shots = std::max(0, r.shots - 10);
            ++r.speed;
            r.maxDamage = std::max(r.minDamage, r.maxDamage - 1);
        }
        break;
    case imp: case familiar:
        if (inferno && !enhanced) r.growth += 5;
        break;
    case gog: case magog:
        if (enhanced) break;
        ++r.defense;
        r.hitPoints += 2;
        if (e.id == gog) r.cost[resource::gold] += 10;
        else {
            ++r.maxDamage;
            r.twice = 1;
        }
        break;
    case hellHound: case cerberus:
        if (inferno) ++r.growth;
        break;
    case hornedDemon:
        if (!enhanced) {
            r.hitPoints += 5;
            ++r.maxDamage;
            r.cost[resource::gold] += 20;
        }
        break;
    case pitLord: case archDevil:
        if (inferno && !enhanced)
            r.cost[resource::gold] = std::max(0, r.cost[resource::gold] - (e.id == pitLord ? 25 : 600));
        break;
    case efreetSultan:
        if (inferno) {
            ++r.defense;
            r.hitPoints += 10;
            r.cost[resource::gold] += 50;
        }
        break;
    case lizardWarrior:
        r.maxDamage = std::max(r.minDamage, r.maxDamage - 2);
        break;
    case wyvernMonarch:
        if (!enhanced) {
            r.attack += 2;
            ++r.defense;
        }
        break;
    case chaosHydra:
        if (!enhanced) {
            r.attack += 2;
            r.hitPoints += 50;
            r.speed += 2;
            r.cost[resource::gold] += 500;
        }
        break;
    case phoenix:
        if (!enhanced && !e.policy.conflux) r.hitPoints = std::max(1, r.hitPoints - 50);
        break;
    }
}

void doubleShot(const Book& b, const Description& e, DescriptionResult& r)
{
    if (e.kind == 0 && (e.id == lizardWarrior || (e.id == magog && !b.has("enhanced_monsters"))))
        label(r.text, std::string(r.text) + " " + b.text.rebalanced_factions.doubleShot());
}

void mature(const Book& b, const Turn& e, TurnResult& r)
{
    if (e.subject != TurnSubjectSummary || (e.phase != TurnPhaseDay && e.phase != TurnPhaseRestore) ||
        e.day < 1 || e.policy.enhanced) return;
    const int week = 1 + (e.day - 1) / 7;
    const int hp = b.measure("rebalanced_factions", Metric::Health, 0, week);
    const int gold = b.measure("rebalanced_factions", Metric::Cost, 0, week);
    if (hp || gold) r.creature = {wyvernMonarch, hp, gold};
}

// These are Hill Fort exchanges only. A declared training offer wins.
// No reverse edge can repeatedly retrain the same stack for free.
void exchanges(const Book&, const HillFort& e, HillFortResult& r)
{
    if (e.mapSetup || e.elsewhere || e.policy.neutral || r.upgrade >= 0) return;
    if (e.creature == masterGremlin) r.upgrade = halfling;
    if (e.policy.rampart) return;
    if (e.creature == crystalDragon || e.creature == faerieDragon) {
        r.upgrade = e.creature == crystalDragon ? faerieDragon : rustDragon;
        r.free = 1;
    }
}

void heroPolicy(const Book& b, const FactionSetup&, FactionSetupResult& r)
{
    r.options.heroes = !b.selected("advanced_classes");
    r.options.estates |= b.selected("town_estates");
    r.options.estatesII |= b.selected("estate_income");
    r.options.resistanceII |= b.selected("resistance_set");
    r.options.learning |= b.selected("daily_learning");
}

struct Opening {
    std::array<int,4> stats{-1,0,0,0};
    std::vector<std::pair<int,int>> skills;
    std::vector<int> spells;
    int remove = -1;
    int machine = -1;
};

// One set of defaults supplies both the hero and the portrait report.
Opening opening(int id, const FactionPolicy& p)
{
    using namespace skill;
    constexpr int Ballista = 0, Tent = 2;
    constexpr int SummonBoat = 0, Visions = 2, ViewAir = 5, ForceField = 12,
        Arrow = 15, Lightning = 17, Cure = 37, Resurrection = 38, AnimateDead = 39,
        Bless = 41, StoneSkin = 46, DisruptingRay = 47, Blind = 62;
    const bool ordinary = !p.specialty;
    const bool estatesChanged = p.estates || p.estatesII;
    Opening h;
    if (id >= 136 && id <= 143) h.stats = {0,0,2,3};
    switch (id) {
    case 3: case 122: h.skills = {{navigation,3}}; break;
    case 4:
        if (!estatesChanged) h.skills = {{estates,2}};
        break;
    case 6: h.stats = {3,1,1,1}; h.machine = Ballista; break;
    case 8: case 123: h.machine = Tent; break;
    case 9: case 46: h.skills = {{diplomacy,0},{leadership,1}}; break;
    case 10: h.skills = {{estates,0},{waterMagic,1}}; break;
    case 11:
        h.skills = {{wisdom,0},{waterMagic,2}};
        if (ordinary) h.spells = {Visions,Cure};
        break;
    case 13: case 28:
        if (!p.eagle && (id == 28 || ordinary)) h.skills = {{eagleEye,3}};
        break;
    case 14: case 91:
        h.stats = {0,0,2,2};
        if (id == 91) {
            h.remove = Resurrection;
            h.spells = {Blind};
        }
        break;
    case 17: case 20: case 22:
        if (!p.resistance && !p.resistanceII) h.skills = {{resistance,id == 20 ? 3 : 2}};
        break;
    case 19: h.skills = {{diplomacy,0},{leadership,2}}; break;
    case 23: case 85: case 106: h.stats = {1,1,1,1}; break;
    case 25: h.skills = {{ballistics,0},{waterMagic,2},{wisdom,1}}; break;
    case 27:
        h.machine = Tent;
        h.remove = SummonBoat;
        h.spells = {Bless};
        break;
    case 29:
        h.skills = {{luck,0},{airMagic,1}};
        h.spells = {ViewAir};
        break;
    case 30:
        if (ordinary) {
            h.skills = {{waterMagic,1}};
            h.spells = {Visions,Cure};
        }
        break;
    case 36:
        h.machine = Ballista;
        h.skills = {{artillery,1},{mysticism,0}};
        break;
    case 40:
        h.skills = {{wisdom,1},{airMagic,1}};
        h.spells = {Lightning};
        break;
    case 45:
        h.stats = {0,0,1,3};
        h.skills = {{sorcery,0},{wisdom,2}};
        break;
    case 49: h.skills = {{scholar,0},{offence,1}}; break;
    case 54:
        h.skills = {{logistics,0},{artillery,2}};
        h.machine = Ballista;
        break;
    case 57:
        h.skills = {{scholar,0},{fireMagic,1}};
        h.spells = {Arrow};
        h.stats = {1,1,1,2};
        break;
    case 59: h.skills = {{waterMagic,1},{ballistics,0},{wisdom,0},{leadership,1}}; break;
    case 63:
        if (ordinary) {
            h.skills = {{wisdom,2},{leadership,2}};
            h.spells = {Arrow,Visions};
        }
        h.stats = {1,1,1,2};
        break;
    case 65: h.machine = Ballista; h.stats = {2,1,2,1}; break;
    case 72:
        h.spells = {Visions,ForceField};
        if (ordinary) h.skills = {{earthMagic,1},{scholar,0}};
        else h.spells.push_back(DisruptingRay);
        break;
    case 73: h.stats = {0,0,1,2}; break;
    case 76: h.remove = AnimateDead; h.spells = {StoneSkin}; break;
    case 77: h.stats = {0,1,2,2}; break;
    case 81: case 128: case 130: h.machine = Ballista; break;
    case 88:
        h.stats = {0,0,1,2};
        h.skills = {{scholar,0},{wisdom,2}};
        break;
    case 93:
        h.stats = {0,0,1,2};
        h.skills = {{scouting,1},{wisdom,1}};
        break;
    case 95: case 124:
        if (ordinary) h.skills = {{earthMagic,1}};
        break;
    case 97: h.skills = {{artillery,0},{archery,1}}; break;
    case 105:
        if (ordinary) h.skills = {{wisdom,2},{leadership,2}};
        break;
    case 108:
        if (ordinary) h.machine = Ballista;
        break;
    case 118:
        h.machine = Ballista;
        if (ordinary) h.stats = {3,1,1,1};
        break;
    case 120:
        if (ordinary) {
            h.skills = {{wisdom,0},{waterMagic,1},{fireMagic,1}};
            h.spells = {Blind};
        }
        break;
    case 121: h.spells = {Bless}; break;
    case 129:
        if (!estatesChanged && !p.neutral) h.skills = {{estates,0},{tactics,2}};
        break;
    case 131:
        if (p.neutral) h.stats = {1,0,1,1};
        break;
    case 132:
        h.skills = {{logistics,0},{ordinary ? intelligence : offence,ordinary ? 1 : 2}};
        break;
    case 133:
        if (!estatesChanged && !p.neutral) h.skills = {{estates,0},{armorer,1}};
        break;
    case 136:
        if (ordinary) h.spells = {Visions};
        break;
    case 139: case 143: h.skills = {{wisdom,0}}; break;
    case 140:
        if (ordinary) {
            h.skills = {{fireMagic,2}};
            h.spells = {Visions};
        }
        break;
    case 144: h.skills = {{leadership,1}}; h.stats = {1,1,1,1}; break;
    }
    return h;
}

void prepare(const Book&, const HeroStart& e, HeroStartResult& r)
{
    if (!e.loading || !e.policy.heroes) return;
    const Opening h = opening(e.hero, e.policy);
    if (h.stats[0] >= 0) std::copy(h.stats.begin(), h.stats.end(), r.primary);
    for (const auto& [id,rank] : h.skills) r.skill[id] = rank;
    if (h.remove >= 0) r.spell[h.remove] = 0;
    for (int spell : h.spells) r.spell[spell] = 1;
    if (h.machine >= 0) r.machines[h.machine] = 1;
}

void daily(const Book& b, int hero, const FactionPolicy& p, LegacyBonusResult& r)
{
    if (hero == 3 || hero == 122) {
        r.gold += 300;
        r.movement += 200;
    } else if (hero == 24) {
        r.experience += 200;
    } else if (!p.specialty) {
        switch (hero) {
        case 5: case 19: case 31: case 101: r.gold += 200; break;
        case 6: case 63: r.gold += 150; break;
        case 7: case 12: r.gold += 250; break;
        case 10: r.gold += 150; r.mana += 3; break;
        case 11: case 13: case 43: case 59: r.mana += 3; break;
        case 29: r.gold += 200; r.mana += 3; break;
        case 33: case 121: r.mana += 4; break;
        case 39: r.gold += 100; break;
        case 129: case 133:
            if (!p.neutral) r.gold += 150;
            break;
        case 135:
            if (!p.neutral)
                r.experience += b.measure("rebalanced_heroes", Metric::Reward, 0, p.learning ? 1 : 0,
                                          0, 0, 1000000);
            break;
        }
    }
}

void blessing(const Book& b, const LegacyBonus& e, LegacyBonusResult& r)
{
    if (e.policy.heroes) daily(b, e.hero, e.policy, r);
}

void training(const Book& b, ChampionResult& r, int unit, int upgrade, int other = -1)
{
    const auto& text = b.text.rebalanced_heroes;
    const auto from = b.name(thingUnits, unit);
    const auto to = b.name(thingUnits, upgrade);
    talent(r, Train, unit, to, other < 0 ? text.training(str::from{from}, str::to{to}) :
           text.jointTraining(str::first{from}, str::second{b.name(thingUnits, other)}, str::to{to}));
    r.alternate = other < 0 ? unit : other;
    r.upgrade = upgrade;
}

void ability(const Book& b, int hero, const FactionPolicy& p, ChampionResult& r)
{
    if ((p.specialty && hero != 76) || (p.neutral && hero >= 128 && hero <= 135)) return;
    switch (hero) {
    case 17: training(b,r,dwarf,battleDwarf); break;
    case 22: fixed(b,r,unicorn,3,2,1); break;
    case 34: training(b,r,obsidianGargoyle,ironGolem,stoneGolem); break;
    case 37: fixed(b,r,naga,3,1,1); break;
    case 49: fixed(b,r,efreeti,3,3,0); break;
    case 55: fixed(b,r,pitFiend,2,3,1); break;
    case 64: training(b,r,walkingDead,zombie); break;
    case 65: fixed(b,r,vampire,2,2,0); break;
    case 67: fixed(b,r,wight,3,3,3); break;
    case 68: fixed(b,r,blackKnight,3,3,0); break;
    case 76: training(b,r,skeleton,skeletonWarrior); break;
    case 77: training(b,r,lich,powerLich); break;
    case 86: fixed(b,r,manticore,1,3,1); break;
    case 96: training(b,r,ogreMage,cyclopsKing,cyclops); break;
    case 99: fixed(b,r,roc,1,3,1); break;
    case 108: training(b,r,orc,orcChieftain); break;
    case 119: fixed(b,r,wyvern,0,3,1); break;
    case 132: specialty(b,r,skill::intelligence); break;
    case 133: training(b,r,earthElemental,magmaElemental); break;
    case 134: specialty(b,r,skill::offence); break;
    case 135:
        talent(r,-1,-1,b.text.rebalanced_heroes.experience(),b.text.rebalanced_heroes.experienceBonus());
        break;
    }
}

void championTraits(const Book& b, const Champion& e, ChampionResult& r)
{
    if (e.policy.heroes) ability(b, e.hero, e.policy, r);
}

void notice(const Book& b, const HeroNote& e, HeroNoteResult& r)
{
    if (!e.policy.heroes) return;
    const auto& note = b.text.rebalanced_heroes;
    if (e.hero == 140 && !e.policy.specialty)
        label(r.biography, note.inteus());
    if (e.hero == 129 && !e.policy.neutral && !e.policy.estates && !e.policy.estatesII)
        label(r.biography, note.thunar());
    const Opening h = opening(e.hero, e.policy);
    ChampionResult c{};
    ability(b, e.hero, e.policy, c);
    std::string text = c.detail;
    if (h.stats[0] >= 0) {
        const auto& [attack, defense, power, knowledge] = h.stats;
        text += "\n" + note.stats(num::attack{attack}, num::defense{defense}, num::knowledge{knowledge}, num::power{power});
    }
    for (const auto& [id,rank] : h.skills) {
        const auto skill = b.name(thingSkill, id);
        switch (rank) {
        case 0: text += "\n" + note.removeSkill(skill); break;
        case 1: text += "\n" + note.basic(skill); break;
        case 2: text += "\n" + note.advanced(skill); break;
        case 3: text += "\n" + note.expert(skill); break;
        }
    }
    if (h.machine >= 0) text += "\n" + (h.machine == 0 ? note.ballista() : note.tent());
    if (h.remove >= 0) text += "\n" + note.forget(b.name(thingSpell, h.remove));
    for (int spell : h.spells) text += "\n" + note.learn(b.name(thingSpell, spell));
    LegacyBonusResult bonus{};
    daily(b, e.hero, e.policy, bonus);
    if (bonus.gold) text += "\n" + note.gold(bonus.gold);
    if (bonus.mana) text += "\n" + note.mana(bonus.mana);
    if (bonus.movement) text += "\n" + note.movement(bonus.movement);
    if (bonus.experience) text += "\n" + note.dailyExperience(bonus.experience);
    if (!text.empty()) label(r.notice, note.defaults(text));
}

void recruitTable(const Book& b, const Recruits& e, RecruitsResult& r)
{
    if (e.random && b.selected("balanced_army")) return;
    struct Stack { int unit, low, high; };
    static constexpr Stack knights[]{
        {marksman,1,1}, {marksman,1,2}, {griffin,1,3}, {waterElemental,1,3},
        {halberdier,1,2}, {halberdier,2,3}, {archer,1,2}, {halberdier,1,4}
    };
    static constexpr Stack rangers[]{
        {marksman,1,2}, {battleDwarf,4,6}, {woodElf,1,2}, {dendroidGuard,1,1},
        {dwarf,2,4}, {grandElf,1,1}, {dwarf,1,4}, {woodElf,1,1}
    };
    if (unsigned(e.hero) < 8 || (e.hero >= 16 && e.hero <= 23)) {
        const auto& stack = e.hero < 8 ? knights[e.hero] : rangers[e.hero - 16];
        recruit(r, 2, stack.unit, stack.low, stack.high);
    }
    if (e.hero == 17) {
        recruit(r, 0, battleDwarf, 5, 6);
        recruit(r, 1, battleDwarf, 4, 6);
    }
    if (e.hero >= 18 && e.hero <= 31) recruit(r, 0, centaur, 13, 17);
    if (e.hero == 21) recruit(r, 1, woodElf, 2, 3);
    if (e.hero >= 24 && e.hero <= 31) recruit(r, 2, -1, 0, 0);
    switch (e.hero) {
    case 34: recruit(r, 2, ironGolem, 1, 1); break;
    case 64:
        for (int i = 0; i < 3; ++i) recruit(r, i, zombie, 4, 5);
        break;
    case 71: case 87:
        recruit(r, 1, -1, 0, 0);
        recruit(r, 2, -1, 0, 0);
        break;
    case 112:
        recruit(r, 1, gnoll, 10, 15);
        recruit(r, 2, gnoll, 10, 15);
        break;
    case 114:
        recruit(r, 0, lizardman, 4, 5);
        recruit(r, 1, lizardman, 3, 5);
        recruit(r, 2, lizardWarrior, 1, 1);
        break;
    case 122: recruit(r, 2, waterElemental, 1, 3); break;
    }
}

void startingArmy(const Book& b, const HeroStart& e, HeroStartResult& r)
{
    if (!e.loading || !e.random || b.selected("balanced_army")) return;
    const int h = e.hero;
    auto put = [&](int slot, int type, int count) {
        r.unit[slot] = type;
        r.count[slot] = count;
    };
    for (int i = 0; i < 7; ++i) {
        const int unit = r.unit[i];
        if (h >= 16 && h <= 31) {
            if (unit == dwarf) put(i, h == 17 ? battleDwarf : centaur, 5);
            if (unit == woodElf) put(i, centaur, 10);
        } else if (h >= 32 && h <= 47 && unit == stoneGolem) {
            if (h == 34) put(i, ironGolem, 2);
            else r.unit[i] = stoneGargoyle;
        } else if (h >= 48 && h <= 63 && e.policy.enhanced && unit == gog)
            r.count[i] = 3;
        else if (h >= 65 && h <= 79 && unit == walkingDead) put(i, wight, 3);
        else if (h == 112 && unit == basilisk) put(i, gnoll, 15);
        else if (h == 114 && unit == lizardman) put(i, gnoll, 12);
    }
    switch (h) {
    case 1: put(1, archer, 5); put(2, marksman, 1); break;
    case 64: put(0, zombie, 5); put(1, zombie, 4); put(2, zombie, 5); break;
    case 71: put(1, -1, 0); put(2, -1, 0); break;
    case 87: case 100: put(2, -1, 0); break;
    case 113: put(2, gnollMarauder, 1); put(3, gnollMarauder, 1); break;
    case 114: put(2, lizardWarrior, 1); break;
    }
}
}

void factions(Book& b)
{
    b.system("dragon_towns", utopia, construction);
    b.metrics("dragon_towns", {Metric::Cost});
    b.system("neutral_towns", chooseTowns, convertTown);
    b.system("neutral_town", neutrals, neutralRoster, neutralTraits, neutralFort, messengers,
             outpost, neutralRecruits, neutralStart, neutralHeroes, neutralBonus);
    b.metrics("neutral_town", {Metric::Growth, Metric::Cost, Metric::Power, Metric::Reward});
    b.system("conflux_birds", birds, birdGrowth);
    b.metrics("conflux_birds", {Metric::Growth});
    b.system("rampart_dragons", dragons, dragonRoster, dragonTraits, dragonFort, dragonExchange);
    b.metrics("rampart_dragons", {Metric::Growth, Metric::Cost});
    b.system("rebalanced_factions", balanceTroops, doubleShot, mature, exchanges);
    b.metrics("rebalanced_factions", {Metric::Health, Metric::Cost});
    b.priority("rebalanced_factions", onTurn, 4000);
    b.system("rebalanced_heroes", heroPolicy, prepare, blessing, championTraits, notice);
    b.metrics("rebalanced_heroes", {Metric::Reward});
    b.system("rebalanced_armies", recruitTable, startingArmy);
}
}
