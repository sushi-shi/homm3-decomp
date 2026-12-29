#include "book.h"
#include <climits>

namespace Era::Native {
namespace {
namespace spell {
enum {
    townPortal = 9, quicksand, mines, forceField, fireWall, earthquake, arrow,
    deathRipple = 24, destroyUndead, armageddon, dispel = 35, resurrection = 38,
    animateDead, sacrifice, slayer = 55, titanBolt = 57, hypnotize = 60,
    teleport = 63, removeObstacle, clone,
    fire, earth, water, air
};

bool elemental(int id) { return id >= fire && id <= air; }

bool scaledEffect(int id)
{
    return id == fireWall || (id >= arrow && id <= armageddon) ||
           id == resurrection || id == animateDead || id == hypnotize;
}
}

enum { CastPrepare, CastQuantity };
enum { PhysicalAdjustment = 1, PhysicalImpact, SpellQuantity };
enum { AdventureCast, AdventureBook, AdventureTravel, AdventureAuto };
enum { StopCast = 1, Recruit };

void remagic(const Book&, const Scenario&, ScenarioResult& r)
{
    r.remagic = 1;
}

// ReMagic's opt726 spell sheet. The common mastery curves supply mana
// costs and the empty effect rows. Other effects are specific to the spell.
struct SpellRow {
    int level, schools, power, effect[4], probability[9], value[4];
};
constexpr SpellRow spells[] = {
    {1,4,0,{40,60,80,100},{7,7,4,2,5,2,3,5,4},{10,10,10,10}}, // Summon Boat
    {1,4,0,{40,60,80,100},{7,7,4,2,5,2,3,5,4},{1,1,1,1}}, // Scuttle Boat
    {2,1,0,{1,2,3,4},{7,5,11,5,5,4,7,6,6},{1,1,1,1}}, // Visions
    {1,8,0,{0,0,0,0},{4,7,4,5,9,7,5,6,5},{1,1,1,1}}, // View Earth
    {2,1,0,{0,0,0,0},{7,5,11,5,5,4,7,6,6},{1,1,1,1}}, // Disguise
    {1,1,0,{0,0,0,0},{5,3,8,4,3,3,5,4,4},{1,1,1,1}}, // View Air
    {4,1,0,{20,40,60,80},{10,5,14,7,6,5,0,0,8},{10,20,30,40}}, // Fly
    {4,4,0,{40,60,80,100},{12,13,7,4,8,3,0,0,8},{5,10,15,20}}, // Water Walk
    {5,4,0,{1,2,3,4},{0,19,10,6,11,5,0,0,12},{15,30,45,60}}, // Dimension Door
    {5,8,0,{100,80,60,40},{0,19,13,15,27,20,0,0,13},{5,5,60,60}}, // Town Portal
    {1,8,0,{0,0,0,0},{4,7,4,5,9,7,5,6,5},{1,1,1,1}}, // Quicksand
    {1,2,10,{15,30,45,60},{2,1,2,7,2,6,5,3,5},{10,15,20,25}}, // Land Mine
    {2,8,2,{4,3,3,2},{5,9,6,7,11,10,8,8,6},{1,1,1,1}}, // Force Field
    {2,2,15,{},{4,2,3,10,3,9,6,4,7},{10,15,20,25}}, // Fire Wall
    {2,8,1,{1,2,3,4},{5,9,6,7,11,10,8,8,6},{1,1,1,1}}, // Earthquake
    {1,15,15,{},{10,10,10,10,10,10,10,10,10},{10,15,20,25}}, // Magic Arrow
    {2,4,30,{},{9,9,5,3,8,2,4,7,7},{20,25,30,35}}, // Ice Bolt
    {3,1,40,{},{10,6,14,7,10,5,10,7,9},{30,35,40,45}}, // Lightning Bolt
    {5,8,60,{},{0,19,13,15,30,20,0,0,13},{50,55,60,65}}, // Implosion
    {4,1,45,{},{10,5,14,7,6,5,0,0,8},{40,45,50,55}}, // Chain Lightning
    {3,4,20,{},{12,12,7,4,8,3,5,10,9},{30,35,40,45}}, // Frost Ring
    {3,2,20,{},{4,2,5,13,4,12,9,6,9},{30,35,40,45}}, // Fireball
    {4,2,30,{},{4,2,4,13,4,12,0,0,10},{40,45,50,55}}, // Inferno
    {4,8,30,{},{11,20,12,14,23,20,0,0,12},{40,45,50,55}}, // Meteor Shower
    {3,8,20,{},{0,0,0,0,15,0,0,0,0},{30,35,40,45}}, // Death Ripple
    {3,1,20,{},{10,6,14,7,0,5,10,7,9},{30,35,40,45}}, // Destroy Undead
    {5,2,40,{},{0,3,6,19,6,18,0,0,0},{50,55,60,65}}, // Armageddon
    {1,8,0,{90,80,70,70},{4,7,4,5,9,7,5,6,5},{5,10,15,30}}, // Shield
    {1,1,0,{90,80,70,70},{5,3,8,4,3,3,5,4,4},{5,10,15,30}}, // Air Shield
    {4,2,0,{15,30,45,60},{4,2,4,13,4,12,0,0,10},{15,30,45,60}}, // Fire Shield
    {1,1,0,{75,50,25,25},{5,3,8,4,3,3,5,4,4},{5,5,5,10}}, // Protection from Air
    {1,2,0,{75,50,25,25},{2,1,2,7,2,6,5,3,5},{5,5,5,10}}, // Protection from Fire
    {1,4,0,{75,50,25,25},{7,7,4,2,5,2,3,5,4},{5,5,5,10}}, // Protection from Water
    {1,8,0,{75,50,25,25},{4,7,4,5,9,7,5,6,5},{5,5,5,10}}, // Protection from Earth
    {3,8,0,{3,4,5,6},{11,20,12,14,15,20,15,16,9},{15,20,25,30}}, // Anti-Magic
    {2,4,0,{0,0,0,0},{9,9,5,3,8,2,4,7,7},{5,10,15,30}}, // Dispel
    {2,1,0,{20,40,60,80},{8,5,11,5,5,4,7,6,6},{5,10,15,20}}, // Magic Mirror
    {1,4,15,{30,60,90,90},{7,7,4,2,5,2,3,5,4},{5,10,15,30}}, // Cure
    {4,8,60,{},{11,20,13,14,0,20,0,0,10},{40,50,80,90}}, // Resurrection
    {4,8,60,{},{0,0,0,0,23,0,0,0,0},{60,70,80,90}}, // Animate Dead
    {2,2,1,{0,3,6,9},{4,2,4,13,4,12,0,0,10},{1,1,1,1}}, // Sacrifice
    {2,4,0,{0,0,1,1},{10,9,5,3,0,2,4,7,6},{10,15,20,40}}, // Bless
    {2,2,0,{0,0,1,1},{0,2,3,10,3,9,6,4,6},{10,15,20,40}}, // Curse
    {1,2,0,{2,4,6,6},{2,1,2,7,2,6,5,3,5},{5,10,15,30}}, // Bloodlust
    {1,1,0,{2,4,6,6},{5,3,8,4,3,3,5,4,4},{5,10,15,30}}, // Precision
    {2,4,0,{3,6,9,9},{9,9,5,3,8,2,4,7,6},{10,15,20,40}}, // Weakness
    {2,8,0,{3,6,9,9},{5,9,6,7,11,10,8,8,6},{10,15,20,40}}, // Stone Skin
    {4,1,0,{8,12,16,20},{10,5,14,7,6,5,0,0,8},{15,30,45,60}}, // Disrupting Ray
    {5,4,0,{4,5,6,6},{0,19,10,0,0,5,0,0,12},{25,30,35,70}}, // Prayer
    {1,4,0,{1,2,3,3},{7,7,4,2,0,2,3,5,4},{5,10,15,30}}, // Mirth
    {1,8,0,{1,2,3,3},{4,7,4,5,9,7,5,6,5},{5,10,15,30}}, // Sorrow
    {1,1,0,{1,2,3,3},{5,3,8,4,3,3,5,4,4},{5,10,15,30}}, // Fortune
    {1,2,0,{1,2,3,3},{2,1,2,7,2,6,5,3,5},{5,10,15,30}}, // Misfortune
    {3,1,0,{1,2,3,3},{10,6,14,7,10,5,10,7,9},{10,20,30,60}}, // Haste
    {3,8,0,{90,80,70,70},{11,20,12,14,14,20,15,15,9},{10,20,30,60}}, // Slow
    {3,2,0,{20,30,40,50},{5,2,3,10,3,9,6,4,6},{10,15,20,25}}, // Slayer
    {2,2,0,{50,100,150,200},{4,2,3,10,3,9,6,4,6},{10,15,20,25}}, // Frenzy
    {5,1,0,{1000,1000,1000,1000},{0,0,0,0,0,0,0,0,0},{100,100,100,100}}, // Titan's Lightning Bolt
    {2,1,0,{1,2,3,3},{8,5,11,5,5,4,7,6,6},{10,15,20,40}}, // Counterstrike
    {5,2,0,{0,0,1,2},{0,3,6,25,6,18,0,0,26},{40,40,55,70}}, // Berserk
    {5,1,60,{},{0,9,21,10,10,7,0,0,12},{40,50,60,70}}, // Hypnotize
    {3,4,0,{0,0,0,0},{12,12,7,4,8,3,5,10,9},{10,15,20,25}}, // Forgetfulness
    {3,2,0,{75,50,25,0},{4,2,4,13,4,12,8,6,9},{35,40,45,50}}, // Blind
    {3,4,0,{0,0,0,0},{12,12,7,4,8,3,5,10,9},{20,20,20,20}}, // Teleport
    {1,2,0,{0,0,0,0},{2,1,2,7,2,6,5,3,5},{1,1,1,1}}, // Remove Obstacle
    {4,4,0,{4,5,6,7},{12,13,7,4,8,3,0,0,8},{22,33,44,55}}, // Clone
    {4,2,120,{240,360,480,600},{4,2,4,13,4,12,8,6,10},{12,24,36,48}}, // Summon: Fire Messenger
    {5,8,150,{300,450,600,750},{5,9,6,7,11,10,8,8,7},{15,30,45,60}}, // Summon: Earth Messenger
    {3,4,90,{180,270,360,450},{12,13,7,4,8,3,0,0,8},{9,18,27,36}}, // Summon: Water Messenger
    {2,1,60,{120,180,240,300},{0,9,21,10,10,7,0,0,12},{6,12,18,24}}, // Summon: Air Messenger
    {3,0,0,{0,0,0,0},{12,13,12,13,12,13,12,13,13},{1,1,1,1}}, // Stone Gaze
    {0,0,0,{0,0,0,0},{12,13,12,13,12,13,12,13,13},{1,1,1,1}}, // Poison
    {0,0,0,{0,0,0,0},{12,13,12,13,12,13,12,13,13},{1,1,1,1}}, // Bind
    {2,0,0,{0,0,0,0},{12,13,12,13,12,13,12,13,13},{1,1,1,1}}, // Disease
    {4,0,0,{0,0,0,0},{12,13,12,13,12,13,12,13,13},{1,1,1,1}}, // Paralyze
    {5,0,0,{0,0,0,0},{12,13,12,13,12,13,12,13,13},{1,1,1,1}}, // Age
    {0,0,0,{0,0,0,0},{12,13,12,13,12,13,12,13,13},{1,1,1,1}}, // Death Cloud
    {0,0,0,{0,0,0,0},{12,13,12,13,12,13,12,13,13},{1,1,1,1}}, // Thunderbolt
    {0,0,0,{0,0,0,0},{1,1,1,1,1,1,1,1,1},{1,1,1,1}}, // Dispel Helpful Spells
    {0,0,0,{0,0,0,0},{1,1,1,1,1,1,1,1,1},{1,1,1,1}}, // Death Stare
    {0,0,0,{0,0,0,0},{1,1,1,1,1,1,1,1,1},{1,1,1,1}}, // Acid Breath
};
static_assert(sizeof spells / sizeof *spells == 81);

void spellSheet(const Book& game, const SpellDefinition& e, SpellDefinitionResult& r)
{
    if (unsigned(e.id) >= sizeof spells / sizeof *spells) return;
    const SpellRow& row = spells[e.id];
    r.level = row.level;
    r.schools = row.schools;
    r.power = row.power;
    for (int rank = 0; rank < 4; ++rank) {
        r.cost[rank] = e.id > spell::air || e.id == spell::titanBolt ? 0 :
            game.measure("remagic", Metric::Cost, r.cost[rank], rank, row.level, 1, 1000);
        r.effect[rank] = spell::scaledEffect(e.id)
            ? game.measure("remagic", Metric::Power, row.power, rank)
            : row.effect[rank];
    }
    std::copy_n(row.probability, 9, r.probability);
    std::copy_n(row.value, 4, r.value);
    if (e.id == spell::mines || e.id == spell::fireWall) r.damage = 1;
    r.text = 1;
}

void startingMagic(const Book&, const HeroPreset& e, HeroPresetResult& r)
{
    static constexpr struct { int hero, skills[4]; } presets[] = {
        {11,{0,0,2,3}},
        {14,{0,0,1,4}},
        {24,{0,0,2,3}},
        {34,{0,1,2,3}},
        {37,{0,1,2,3}},
        {40,{0,0,1,4}},
        {45,{0,0,1,4}},
        {57,{0,0,1,4}},
        {59,{1,0,2,2}},
        {60,{0,0,2,3}},
        {62,{0,1,2,2}},
        {63,{0,0,2,3}},
        {64,{1,0,2,3}},
        {65,{1,1,2,2}},
        {66,{1,0,2,3}},
        {72,{0,0,2,3}},
        {73,{0,0,1,4}},
        {74,{0,0,2,3}},
        {76,{0,0,1,4}},
        {88,{0,0,1,4}},
        {91,{0,0,1,4}},
        {92,{0,0,2,3}},
        {93,{0,0,1,4}},
        {106,{0,0,2,3}},
        {107,{1,0,1,3}},
        {109,{1,0,1,3}},
        {122,{0,0,2,3}},
        {155,{0,0,2,3}},
    };
    for (const auto& preset : presets) {
        if (preset.hero != e.hero) continue;
        std::copy_n(preset.skills, 4, r.primary);
        r.mana = r.primary[3] * 10;
        return;
    }
}

void movement(const Book&, const AdventureMagic& e, AdventureMagicResult& r)
{
    if (e.purpose == AdventureTravel && e.spell == spell::townPortal)
        r.movement = int(int64_t(e.maxMobility) * e.effect / 100);
}

// Both the estimate and the cast receive the same creature HP, Orb,
// terrain and effective mastery. Quicksand supplies its pit table.
void quantity(const Book& game, const CastContext& c, int& count, int& unit)
{
    if (unsigned(c.mastery) > 3) return;
    const int effect = c.effect[c.mastery];
    if (c.spell == spell::quicksand && c.hero >= 0) {
        const int extra = (c.terrain & 8) ? 3 : c.schools[3] ? 2 : 0;
        count += c.effect[extra];
    } else if (c.spell == spell::forceField && effect > 0) {
        count = std::clamp(c.factor + c.power / effect, 1, 127);
    } else if (spell::elemental(c.spell) && c.messenger >= 0 && c.messengerHp > 0) {
        int64_t hp = int64_t(c.power) * c.factor + effect;
        if (c.orb)
            hp = game.measure("remagic", Metric::Health, int(std::clamp<int64_t>(hp, 0, INT_MAX)));
        count = int(std::clamp<int64_t>((hp + c.messengerHp - 1) / c.messengerHp, 1, INT_MAX));
        unit = c.messenger;
    }
}

void cast(const Book& game, const BattleCast& e, BattleCastResult& r)
{
    if (e.step == CastQuantity) quantity(game, e.cast, r.quantity, r.creature);
}

int slayerLimit(const Book& game, int base)
{
    return game.measure("remagic", Metric::Limit, base, 0, 0, 0, 100);
}

int finishingBlow(const Book& game, const DamageContext& hit, int damage)
{
    const auto& target = hit.impact.target;
    const int hp = target.stack.health;
    if (hit.stopped || hit.slayer <= 0 || unsigned(hit.impact.kind) > 1 ||
        hp <= 0 || damage <= 0 || damage >= target.hp)
        return 0;
    const int remaining = (target.hp - damage) % hp;
    const int threshold = hit.caster.spellSpecialty == spell::slayer ? slayerLimit(game, hit.slayer) : hit.slayer;
    return int64_t(remaining) * 100 <= int64_t(threshold) * hp ? remaining : 0;
}

void estimate(const Book& game, const BattleEstimate& e, BattleEstimateResult& r)
{
    if (e.hit.step == SpellQuantity) quantity(game, e.cast, r.quantity, r.creature);
    else if (e.hit.step == PhysicalAdjustment) r.damage += finishingBlow(game, e.hit, r.damage);
}

void slayer(const Book& game, const BattleDamage& e, BattleDamageResult& r)
{
    if (e.hit.step != PhysicalImpact) return;
    const int extra = finishingBlow(game, e.hit, r.damage);
    if (!extra) return;
    r.damage += extra;
    label(r.cue.message, std::string(e.hit.impact.source.name) +
            (e.hit.impact.source.stack.count == 1 ? " strikes" : " strike") + " a finishing blow with Slayer.");
    label(r.cue.sound, "SLAYER.wav");
    r.cue.effect = 28;
    r.cue.delay = 100;
}

void slayerText(const Book& game, const Description& e, DescriptionResult& r)
{
    if (e.kind == 3 && e.ability == 3 && e.subject == spell::slayer)
        label(r.text, "Slayer can finish a wounded creature with " + std::to_string(slayerLimit(game, 0)) +
                      " additional percentage points of health remaining.");
}

// Use the reserve before payment. Magic terrain affects the ordinary
// spell, while only a school the hero learned improves the alternative.
void manaArrow(const Book& game, const BattleCast& e, BattleCastResult& r)
{
    const CastContext& c = e.cast;
    if (e.step != CastPrepare || c.spell != spell::arrow || c.hero < 0 ||
        c.mana <= 0 || unsigned(c.mastery) > 3) return;
    const int learned = *std::max_element(c.schools, c.schools + 4);
    int64_t normal = int64_t(c.power) * c.factor + c.effect[c.mastery];
    int64_t hit = game.measure("mana_arrow", Metric::Power, c.mana, learned, c.power);
    if (c.spellSpecialty == spell::arrow) {
        normal += normal / 2;
        hit += hit * c.level / 20;
    }
    if (hit <= normal) return;
    r.charge = int(std::min<int64_t>(INT_MAX, hit));
    r.effect = 64;
    r.flashes = 2;
    label(r.prompt, "Spend all " + std::to_string(c.mana) + " spell points on a Magic Arrow with " +
                    std::to_string(r.charge) + " base damage?");
}

void adventureSpells(const Book&, const SpellDefinition& e, SpellDefinitionResult& r)
{
    if (spell::elemental(e.id)) r.adventure = 1;
}

void summon(const Book& game, const AdventureMagic& e, AdventureMagicResult& r)
{
    if (e.purpose == AdventureTravel) return;
    const bool automatic = e.purpose == AdventureAuto;
    if (!automatic && !spell::elemental(e.spell)) return;
    const auto price = [&](int i) {
        return game.measure("summon_elementals", Metric::Cost, e.prices[i]);
    };
    int index = e.spell - spell::fire;
    if (!automatic) r.cost = price(index);
    if (e.purpose == AdventureBook) return;
    r.action = StopCast;
    if (e.cursed || e.used) {
        if (!automatic)
            label(r.notice, e.cursed ? "You cannot summon here on Cursed Ground." :
                                       "You have already summoned allies this week.");
        return;
    }
    const auto legal = [&](int i) {
        return e.learned[i] && e.fits[i] && e.units[i] >= 0 && e.counts[i] > 0 && price(i) <= e.mana;
    };
    if (automatic) {
        index = -1;
        // Terrain may qualify a spell. Prefer the highest learned school,
        // breaking ties in Earth, Fire, Water, Air order.
        for (int i : {1, 0, 2, 3})
            if (e.levels[i] == 3 && legal(i) && (index < 0 || e.skills[i] > e.skills[index]))
                index = i;
        if (index < 0) return;
        r.cost = price(index);
    } else if (!legal(index)) {
        if (!e.fits[index]) label(r.notice, "There is no room in this army for the summoned allies.");
        else if (e.mana < r.cost) label(r.notice, "You do not have enough spell points.");
        return;
    }
    r.unit = e.units[index];
    r.count = e.counts[index];
    r.action = Recruit;
    r.weekly = 1;
}

void cardText(const Book&, const Description& e, DescriptionResult& r)
{
    if (e.kind == 1 && e.id == item::cardsOfProphecy)
        label(r.text, std::string(r.text) + "\n\nDraw a card at the start of battle. It changes your primary skills for that battle.");
}

using Primary = std::array<int, 4>;

Primary shuffled(const Book& game, const Primary& initial)
{
    Primary order{0, 1, 2, 3};
    std::array<Primary, 23> choices;
    int count = 0;
    while (std::next_permutation(order.begin(), order.end())) {
        if (initial[order[2]] < 1 || initial[order[3]] < 1) continue;
        Primary& change = choices[count++];
        for (int i = 0; i < 4; ++i) change[i] = initial[order[i]];
    }
    return choices[game.roll(0, count - 1)];
}

// The projection is made once at encounter entry, outside the retry loop.
// Retain the entire Knowledge delta in the loan. An opposing mana seal
// releases its own share before this loan settles.
void prophecy(const Book& game, const BattlePrepare& e, BattlePrepareResult& r)
{
    if (e.stage != 3 || !e.cards || e.remote) return;
    static constexpr const char* faces[]{"Inverted Ace", "Ace", "Page", "Knight", "Queen", "King"};
    static constexpr const char* suits[]{"Swords", "Pentacles", "Wands", "Cups"};
    static constexpr const char* inverted[]{"Emperor", "Empress", "Magician", "Hermit"};
    const int limit = e.unsignedStats ? 249 : 99;
    Primary initial;
    for (int i = 0; i < 4; ++i)
        initial[i] = e.power[i] > 0 && (!e.unsignedStats || e.power[i] <= limit)
            ? std::min(e.power[i], limit) : int(i >= 2);
    Primary projected = initial;
    std::string card;
    const int draw = game.roll(0, e.difficulty <= 1 ? 25 : 29);
    if (draw < 24) {
        const int stat = draw % 4;
        const int face = draw / 4;
        projected[stat] = game.measure("cards_of_prophecy", Metric::Power, initial[stat],
                                       face, 0, int(stat >= 2), limit);
        card = std::string(faces[face]) + " of " + suits[stat];
    } else if (draw == 24) {
        projected.fill((initial[0] + initial[1] + initial[2] + initial[3] + 3) / 4);
        card = "The Hierophant";
    } else if (draw == 25) {
        projected = shuffled(game, initial);
        card = "The Fool";
    } else {
        const int sacrificed = draw - 26;
        const int minimum = sacrificed >= 2;
        const int share = game.measure("cards_of_prophecy", Metric::Reward,
                                       initial[sacrificed] - minimum, 0, 0, 0, limit);
        for (int i = 0; i < 4; ++i) projected[i] = i == sacrificed ? minimum : initial[i] + share;
        card = std::string("Inverted ") + inverted[sacrificed];
    }
    std::string note = std::string(e.hero) + " draws {" + card + "}.\n\nFor this battle";
    static constexpr const char* attributes[]{"Attack", "Defense", "Power", "Knowledge"};
    for (int i = 0; i < 4; ++i) {
        projected[i] = std::clamp(projected[i], int(i >= 2), limit);
        if (projected[i] != initial[i]) r.change[i] = projected[i] - e.power[i];
        note += std::string("\n") + attributes[i] + "  " + std::to_string(projected[i]);
    }
    float intelligence;
    static_assert(sizeof intelligence == sizeof e.intelligenceBits);
    std::memcpy(&intelligence, &e.intelligenceBits, sizeof intelligence);
    const int gained = int(projected[3] * 10 * intelligence) - int(initial[3] * 10 * intelligence);
    r.borrowed = r.mana = std::clamp(gained, -std::max(0, e.mana), SHRT_MAX - e.mana);
    r.artifact = item::cardsOfProphecy;
    label(r.notice, note);
}

void eagle(const Book&, const FactionSetup&, FactionSetupResult& r)
{
    r.options.eagle = 1;
}

void counterspell(const Book& game, const CounterSpell& e, CounterSpellResult& r)
{
    if (r.cancel || unsigned(e.caster) > 1) return;
    const int i = 1 - e.caster;
    if (e.ranks[i] <= 0) return;
    const int set = e.bird[i] && e.watchman[i] && e.emblem[i];
    const int relics = 500 * e.bird[i] + 1000 * e.watchman[i] + 1500 * e.emblem[i] + 2000 * set;
    const int chance = game.measure("counterspell", Metric::Chance, relics, e.ranks[i]);
    // Keep the stock percentage draw when the rule quotes a whole percent.
    const int step = chance % 100 ? 1 : 100;
    if (!chance || game.roll(1, 10000 / step) * step > chance) return;
    r.cancel = 1;
    label(r.log, std::string(e.hero) + " counters " + e.victim + "'s spell with Eagle Eye.");
}

void resistance(const Book&, const FactionSetup&, FactionSetupResult& r)
{
    r.options.resistance = 1;
}

void disarm(const Book& game, const Disarm& e, DisarmResult& r)
{
    if (e.resistance <= 0) return;
    int order[7], count = 0;
    for (int slot = 0; slot < 7; ++slot)
        if (e.loss[slot] > 0) order[count++] = slot;
    if (!count) return;
    const int limit = game.measure("disarm", Metric::Limit, 0, e.resistance, 0, 0, count);
    std::stable_sort(order, order + count, [&](int a, int b) { return e.loss[a] < e.loss[b]; });
    for (int i = 0; i < limit; ++i) r.replace[order[i]] = 1;
}

void disarmNotice(const Book&, const DisarmNotice& e, DisarmNoticeResult& r)
{
    const std::string foe = e.defender[0] ? std::string(e.defender) + "'s army" : "the wandering monsters";
    label(r.message, std::string(e.hero) + " temporarily strips upgrades from " + foe + " with Resistance.");
}

void seal(const Book& game, const SkillClash& e, SkillClashResult& r)
{
    if (e.mysticism < 1 || e.mana <= 0) return;
    r.sealed = e.mana - game.measure("mana_seal", Metric::Power, e.mana, e.mysticism, 0, 0, e.mana);
    if (!r.sealed) return;
    label(r.notice, std::string(e.hero) + " seals " + std::to_string(r.sealed) + " of " +
                    e.rival + "'s spell points until the battle ends.");
}

// The general recovery rule sets the rank-based floor. Add the specialist
// benefit and the computer's extra share to the displayed and actual rate.
void replenish(const Book& game, const ManaRecovery& e, ManaRecoveryResult& r)
{
    if (game.has("advanced_classes") || e.phase != 3 || e.mysticism < 1 || e.maximum <= 0) return;
    const int specialist = e.specialist
        ? game.measure("mysticism", Metric::Power, e.maximum, 0, e.level, 0, SHRT_MAX) : 0;
    r.mode = 3;
    r.rate = specialist;
    if (!e.human) r.rate += specialist + e.maximum * e.mysticism / 20;
}

void inspect(const Book& game, const ScreenCommand& e, ScreenCommandResult& r)
{
    if (e.device != InputRight || !e.down) return;
    const Inspection& s = e.sight;
    if (e.screen == 0 && e.role == TargetEnemyHero) {
        const int range = s.radius + 1;
        if (s.rank < 3 || s.dist2 >= range * range) return;
        const int cost = game.measure("mysticism", Metric::Cost, 0, 0, 0, 0, SHRT_MAX);
        if (s.mana < cost) return;
        r.inspect.mana = cost;
        label(r.notice, "Spend " + std::to_string(cost) + " spell points to let " + s.hero + " inspect " + s.subject + "?");
    } else if (e.screen == 4 && e.role == TargetGuild) {
        static constexpr int limit[]{4, 5, 5, 5, 5, 5, 3, 3, 5};
        if (unsigned(s.town) >= 9 || s.rank < 2 || s.guild < 1 || s.guild >= limit[s.town] || s.mana < 0)
            return;
        r.inspect.mana = s.mana;
        r.inspect.movement = 1;
        r.inspect.levels = limit[s.town];
        label(r.notice, std::string("Spend all of ") + s.hero + "'s remaining spell points and movement to see the spells of " +
                        s.subject + "'s completed Mage Guild?");
    } else return;
    r.action = RequestInspect;
}

void forecast(const Book&, const CalendarPlan& e, CalendarPlanResult& r)
{
    if (e.phase == CalendarDrawSeer && e.weekday == 2) {
        r.reader = -1;
        for (int i = 0; i < 8; ++i)
            if (e.ranks[i] > 0) {
                r.reader = i + 1;
                return;
            }
    } else if (e.phase == CalendarDrawSample && e.story.requested) {
        const std::string reader = e.story.hero;
        if (e.story.forecast[0])
            label(r.message, reader + " foresees the coming week.\n\n" + e.story.forecast);
        else
            label(r.message, reader + " sees the spells of the completed Mage Guild.");
    }
}

enum ScrollAim { Unavailable, Enemy, Ally, Dispel, Teleport, Scatter, Obstacle, Wall };

// Only spells the battle engine can resolve without another player
// choice are candidates. Global damage and siege magic stay ordinary.
int scrollTarget(const SpellDefinition& e, const SpellDefinitionResult& r)
{
    switch (e.id) {
    case spell::quicksand: case spell::mines: return Scatter;
    case spell::fireWall: case spell::forceField: return Wall;
    case spell::dispel: return Dispel;
    case spell::teleport: return Teleport;
    case spell::removeObstacle: return Obstacle;
    case spell::deathRipple: case spell::destroyUndead: case spell::armageddon:
    case spell::resurrection: case spell::animateDead: case spell::sacrifice: return Unavailable;
    }
    if (e.id < spell::arrow || e.id >= spell::clone) return Unavailable;
    return r.damage || e.karma < 0 ? Enemy : e.karma > 0 ? Ally : Unavailable;
}

// The round stores the charge as a whole percent for later orders.
int scrollPercent(const Book& game)
{
    return game.measure("living_scrolls", Metric::Chance, 0) / 100;
}

void scroll(const Book& game, const SpellDefinition& e, SpellDefinitionResult& r)
{
    if (e.id > spell::air) return;
    const std::string name = r.text && e.sheetName[0] ? e.sheetName : e.name;
    r.scroll.target = scrollTarget(e, r);
    if (!r.scroll.target) {
        label(r.scroll.description, "{Spell Scroll}\nGrants " + name + " while equipped.");
        return;
    }
    label(r.scroll.description, "{Living Scroll}\nGrants " + name +
          " while equipped. Against wandering monsters, each Living Scroll adds a " +
          std::to_string(scrollPercent(game)) + "% chance per round of a free cast.");
    label(r.scroll.failure, name + " found no legal target for its Living Scroll.");
}

enum { AfterOrder = 3, RoundBegins, Equipment = 6, Aim };
enum { Enable = 1, Charge = 3, Cast, ChooseHex };

void livingScrolls(const Book& game, const BattleAction& e, BattleActionResult& r)
{
    const BattleScrolls& hand = e.hand;
    if (!hand.scrolls) return;
    if (e.stage == Equipment) {
        if (hand.enemy < 0 && hand.object == 54) r.scroll = Enable;
        return;
    }
    if (!hand.ready || e.battle.placement) return;
    if (e.stage == Aim && hand.targets > 0) {
        r.scroll = ChooseHex;
        r.target = game.roll(0, hand.targets - 1);
    } else if (e.stage == RoundBegins) {
        const int base = std::min(100, scrollPercent(game) * hand.scrolls);
        if (!base || game.roll(1, 100) > base) return;
        r.scroll = Charge;
        r.chance = base;
    } else if (e.stage == AfterOrder && e.actor.generation && hand.stacks > 0 && hand.chance > 0) {
        // Original stack orders only. Retreat, surrender, hero magic
        // and forced skips cannot spend a charge.
        if (e.requested != 2 && e.requested != 3 && (e.requested < 6 || e.requested > 11))
            return;
        if (game.roll(1, 100) > hand.chance) {
            r.scroll = Charge;
            r.chance = std::min(100, hand.chance + 100 / hand.stacks);
        } else {
            r.scroll = Cast;
            r.index = game.roll(0, hand.scrolls - 1);
        }
    }
}
}

void magic(Book& b)
{
    b.system("mana_arrow", manaArrow);
    b.metrics("mana_arrow", {Metric::Power});
    b.system("remagic", remagic, spellSheet, startingMagic, movement, cast, estimate, slayer, slayerText);
    b.metrics("remagic", {Metric::Cost, Metric::Power, Metric::Health, Metric::Limit});
    b.system("summon_elementals", adventureSpells, summon);
    b.metrics("summon_elementals", {Metric::Cost});
    b.system("cards_of_prophecy", prophecy, cardText);
    b.metrics("cards_of_prophecy", {Metric::Power, Metric::Reward});
    b.system("counterspell", eagle, counterspell);
    b.metrics("counterspell", {Metric::Chance});
    b.system("living_scrolls", scroll, livingScrolls);
    b.metrics("living_scrolls", {Metric::Chance});
    b.system("mysticism", replenish, inspect, forecast);
    b.metrics("mysticism", {Metric::Power, Metric::Cost});
    b.system("mana_seal", seal);
    b.metrics("mana_seal", {Metric::Power});
    b.system("disarm", resistance, disarm, disarmNotice);
    b.metrics("disarm", {Metric::Limit});
    b.priority("cards_of_prophecy", onBattlePrepare, 440);
    b.priority("remagic", onHeroPreset, -726);
    b.priority("remagic", onAdventureMagic, 726);
    b.priority("remagic", onBattleCast, 726);
    b.priority("remagic", onBattleDamage, -310);
    b.priority("remagic", onBattleEstimate, -310);
    b.priority("summon_elementals", onAdventureMagic, 74);
    b.priority("living_scrolls", onSpellDefinition, -450);
    b.priority("living_scrolls", onBattleAction, 450);
    b.priority("mysticism", onScreenCommand, 430);
}
}
