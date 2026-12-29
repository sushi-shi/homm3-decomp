#include "book.h"
#include <climits>

namespace Era::Native {
namespace {
namespace a = item;
namespace m = creature;
enum TextKind { ArtifactText = 1, ArtifactName = 7 };
enum Spell {
    DimensionDoor = 8, FireWall = 13, Fireball = 21, Inferno = 22, DestroyUndead = 25,
    Armageddon = 26, AirShield = 28, FireShield = 29, ProtectAir = 30, ProtectFire = 31,
    ProtectWater = 32, ProtectEarth = 33, Cure = 37, Resurrection = 38, Sacrifice = 40,
    Bless = 41, Bloodlust = 43, Precision = 44, StoneSkin = 46, Prayer = 48, Berserk = 59,
    Disease = 73
};

void append(DescriptionResult& r, const std::string& note)
{
    std::string text = r.text;
    if (text.find(note) == std::string::npos && text.size() + 2 + note.size() <= 639)
        label(r.text, text + "\n\n" + note);
}

bool income(int id)
{
    return (id >= a::everflowingCrystalCloak && id <= a::endlessPurseOfGold) || id == a::cornucopia;
}

void pocket(const Book&, const Artifact& e, ArtifactResult& r)
{
    if (income(e.id)) r.backpackIncome = 1;
}

// The inventory deducts effects already granted by worn gear, including
// the two pieces inside an equipped Admiral's Hat.
void travel(const Book& b, const Backpack& e, BackpackResult& r)
{
    // Both routes price the stronger piece relative to the ordinary one.
    const int ordinary = e.water ? 500 : 300;
    if (e.water ? e.captain : e.gloves) r.movement += ordinary;
    if (e.water ? e.necklace : e.boots)
        r.movement += b.measure("backpack",Metric::Duration,ordinary,0,0,0,3000 - r.movement);
}

void pocketText(const Book&, const Description& e, DescriptionResult& r)
{
    if (e.kind != ArtifactText) return;
    if (income(e.id)) append(r, "Each copy also pays from the backpack.");
    if (e.id == a::equestriansGloves || e.id == a::bootsOfSpeed ||
        e.id == a::seaCaptainsHat || e.id == a::necklaceOfOceanGuidance || e.id == a::admiralsHat)
        append(r, "The travel bonus also works from the backpack, once per effect.");
}

constexpr int buckler = a::blankShield;
void recipe(const Book&, const Combination& e, CombinationResult& r)
{
    // Recipe zero is the expansion's axe. The inventory validates the
    // slot masks, ownership of every component and the assembly itself.
    if (e.slot != 1) return;
    r = {buckler, 4, {a::swordOfHellfire, a::shieldOfTheDamned,
                      a::hellstormHelmet, a::breastplateOfBrimstone}};
}

int shieldPower(const Book& b)
{
    return b.measure("beelzebub",Metric::Power,0,0,0,0,20);
}

void shield(const Book& b, const Artifact& e, ArtifactResult& r)
{
    if (e.id != buckler) return;
    r.slot = 5; // left hand
    const int bonus = shieldPower(b);
    for (int& stat : r.stats) stat += bonus;
    r.spell = DimensionDoor;
    r.freeAttack = 1;
}

void shieldText(const Book& b, const Description& e, DescriptionResult& r)
{
    if (e.id != buckler) return;
    if (e.kind == ArtifactName) label(r.text, "Buckler of Beelzebub");
    if (e.kind == ArtifactText)
        label(r.text, "{Buckler of Beelzebub}\n\nIn addition to the four infernal pieces, gain +" +
              std::to_string(shieldPower(b)) + " to each primary skill, Dimension Door and attacks without retaliation.");
}

constexpr int keepSkeletons = 1 << 6;
struct Promotion {
    int relic, unit, upgrade;
};
constexpr Promotion promotions[] = {
    {a::deadMansBoots, m::skeleton, m::skeletonWarrior},
    {a::vampiresCowl, m::vampire, m::vampireLord},
    {a::amuletOfTheUndertaker, m::walkingDead, m::zombie},
    {a::centaurAxe, m::centaur, m::centaurCaptain},
    {a::shieldOfTheDwarvenLords, m::dwarf, m::battleDwarf},
    {a::breastplateOfPetrifiedWood, m::dendroidGuard, m::dendroidSoldier},
    {a::helmOfTheAlabasterUnicorn, m::unicorn, m::warUnicorn}
};

struct Aura {
    int relic, spell;
};
constexpr Aura protections[] = {
    {a::pendantOfDispassion, Bloodlust}, {a::pendantOfSecondSight, AirShield},
    {a::pendantOfHoliness, Bless}, {a::pendantOfFreeWill, StoneSkin},
    {a::pendantOfTotalRecall, Precision}, {a::orbOfTheFirmament, ProtectAir},
    {a::orbOfSilt, ProtectEarth}, {a::orbOfTempestuousFire, ProtectFire},
    {a::orbOfDrivingRain, ProtectWater}
};

void rarity(const Book&, const Artifact& e, ArtifactResult& r)
{
    switch (e.id) {
    case a::statesmansMedal: case a::diplomatsRing: case a::ambassadorsSash:
    case a::ringOfLife:
        r.rarity = 1; break;
    case a::vialOfLifeblood: case a::pendantOfDispassion: case a::pendantOfSecondSight:
    case a::pendantOfFreeWill: case a::pendantOfTotalRecall:
        r.rarity = 2; break;
    case a::pendantOfLife: r.cost = 5000; r.rarity = 3; break;
    case a::pendantOfDeath: r.cost = 4000; r.rarity = 3; break;
    case a::pendantOfHoliness: r.rarity = 3; break;
    default: return;
    }
    r.late = 1;
}

int undeadBonus(const Book& b)
{
    return b.measure("enhanced_artifacts",Metric::Power,0,0,0,0,1000);
}

void power(const Book& b, const GearPower& e, GearPowerResult& r)
{
    if (e.unit < 0) {
        int points = 0;
        for (int id : {a::statesmansMedal, a::diplomatsRing, a::ambassadorsSash})
            if (e.worn[id]) ++points;
        if (r.diplomacy < 3) r.diplomacy = std::min(3, r.diplomacy + points);
        if (points == 3) r.strength = 3;
    } else if (e.undead) {
        if (e.worn[a::pendantOfDeath]) {
            const int bonus = undeadBonus(b);
            r.attack += bonus;
            r.defense += bonus;
            ++r.speed;
        }
    } else if (e.living) {
        if (e.worn[a::pendantOfLife])
            r.health += b.measure("enhanced_artifacts",Metric::Health,0,e.level + 1,0,0,1000000);
    } else if (e.worn[a::sphereOfPermanence]) r.health += 10;
}

void aura(const Book& b, const GearAuras& e, GearAurasResult& r)
{
    int count = 0;
    for (const auto& protection : protections)
        if (e.worn[protection.relic])
            r.friendly[count++] = protection.spell;
    if (e.worn[a::orbOfVulnerability]) r.hostile[0] = Disease;
    if (count || e.worn[a::orbOfVulnerability]) {
        r.duration = b.measure("enhanced_artifacts",Metric::Duration,0,0,0,0,100);
        r.mastery = 0;
    }
}

void magic(const Book&, const HeroBlast& e, HeroBlastResult& r)
{
    const int bonus = e.worn[a::ringOfTheMagi] ? 50 :
        (e.worn[a::collarOfConjuring] ? 5 : 0) + (e.worn[a::ringOfConjuring] ? 10 : 0) +
        (e.worn[a::capeOfConjuring] ? 15 : 0);
    r.damage = int(std::min<int64_t>(INT_MAX, r.damage + int64_t(e.damage) * bonus / 100));
}

void enhancedText(const Book& b, const Description& e, DescriptionResult& r)
{
    if (e.kind != ArtifactText) return;
    for (const auto& p : promotions)
        if (p.relic == e.id)
            append(r, "Each week, upgrade " + b.name(thingUnits,p.unit) + " to " + b.name(thingUnits,p.upgrade) + ".");
    for (const auto& p : protections)
        if (p.relic == e.id)
            append(r, "Your army begins combat with " + b.name(thingSpell,p.spell) + ".");
    switch (e.id) {
    case a::deadMansBoots: case a::cloakOfTheUndeadKing:
        if (e.id == a::cloakOfTheUndeadKing)
            append(r, "Each week, upgrade Skeletons, Walking Dead and Vampires.");
        append(r, "Right-click while equipped to keep ordinary Skeletons."); break;
    case a::centaurAxe: case a::shieldOfTheDwarvenLords:
    case a::breastplateOfPetrifiedWood: case a::helmOfTheAlabasterUnicorn:
        append(r, "Wear the four forest pieces to attract a company of upgraded troops each week."); break;
    case a::statesmansMedal: case a::diplomatsRing: case a::ambassadorsSash:
        append(r, "+1 Diplomacy, up to Expert. Wear all three pieces to triple your apparent army strength."); break;
    case a::pendantOfLife: append(r, "Living troops gain extra health based on tier."); break;
    case a::pendantOfDeath:
        append(r,"Undead troops gain +" + std::to_string(undeadBonus(b)) + " to Attack and Defense and +1 Speed.");
        break;
    case a::sphereOfPermanence: append(r, "Nonliving troops other than undead gain 10 health."); break;
    case a::orbOfVulnerability: append(r, "Enemy living troops begin combat with Disease."); break;
    case a::collarOfConjuring: append(r, "+5% spell damage."); break;
    case a::ringOfConjuring: append(r, "+10% spell damage."); break;
    case a::capeOfConjuring: append(r, "+15% spell damage."); break;
    case a::ringOfTheMagi: append(r, "+50% spell damage in place of its three component bonuses."); break;
    }
}

// Equipment commands run twice. The host checks possession, the same
// physical slot and the same preference bit again on confirmation.
void toggle(const HeroCommand& e, HeroCommandResult& r, int mask, const char* effect)
{
    enum { HeroView = 0, Meeting = 2, Equipment = 4, Start = 0, Accepted = 1,
           Confirm = 3, Preference = 6 };
    if (e.control != Equipment || !e.right || !e.down || e.held >= 0 || e.artifact.packed ||
        e.owner < 0 || e.owner != e.viewer || (e.view != HeroView && e.view != Meeting) ||
        (e.phase != Start && e.phase != Accepted)) return;
    r.mask = mask;
    r.disable = !(e.artifact.switches & mask);
    r.action = e.phase == Start ? Confirm : Preference;
    if (e.phase == Start)
        label(r.prompt, std::string(e.description) + "\n\n" + (r.disable ? "Disable " : "Enable ") + effect + "?");
}

void skeletons(const Book&, const HeroCommand& e, HeroCommandResult& r)
{
    if (e.artifact.item == a::deadMansBoots || e.artifact.item == a::cloakOfTheUndeadKing)
        toggle(e,r,keepSkeletons,"weekly Skeleton upgrades");
}

int slot(const int (&body)[19], int id)
{
    for (int i = 0; i < 19; ++i)
        if (body[i] == id) return i;
    return -1;
}

bool weekly(const Turn& e, TurnResult& r)
{
    if (e.phase != TurnPhaseBegin || e.day <= 1 || e.weekday != 1 || e.player < 0) return false;
    if (e.subject == TurnSubjectSummary) r.walk = WalkInventories;
    return e.subject == TurnSubjectHero && e.hero.inspected;
}

void upgrade(TroopChange& change, int unit)
{
    change.replace = 1;
    change.unit = unit;
}

void promote(const Book&, const Turn& e, TurnResult& r)
{
    if (!weekly(e,r)) return;
    const auto& bag = e.hero.inventory;
    const bool cloak = slot(bag.body,a::cloakOfTheUndeadKing) >= 0;
    for (const auto& p : promotions) {
        const bool covered = cloak && (p.relic == a::deadMansBoots || p.relic == a::vampiresCowl ||
                                       p.relic == a::amuletOfTheUndertaker);
        if (!covered && slot(bag.body,p.relic) < 0) continue;
        if (p.unit == m::skeleton && (bag.switches & keepSkeletons)) continue;
        for (int i = 0; i < 7; ++i)
            if (e.army[i].unit == p.unit && e.army[i].count)
                upgrade(r.army[i],p.upgrade);
    }
}

struct Company {
    int relic, unit, count, mask;
};
constexpr Company companies[] = {
    {a::birdOfPerception, m::royalGriffin, 6, 1 << 7},
    {a::sphereOfPermanence, m::mightyGorgon, 1, 1 << 8},
    {a::orbOfVulnerability, m::archMage, 1, 1 << 9},
    {a::pendantOfLife, m::sprite, 24, 1 << 10},
    {a::pendantOfDeath, m::zombie, 12, 1 << 11}
};

void recruitment(const Book&, const HeroCommand& e, HeroCommandResult& r)
{
    for (const auto& c : companies)
        if (e.artifact.item == c.relic) toggle(e,r,c.mask,"weekly recruitment");
}

int companySize(const Book& b, const Company& c, int wisdom, int defense)
{
    if (c.unit != m::archMage && c.unit != m::mightyGorgon) return c.count;
    const int rank = c.unit == m::archMage ? wisdom : 0;
    const int level = c.unit == m::mightyGorgon && defense > 0 && defense <= 249 ? defense : 0;
    return b.measure("artifact_boost",Metric::Growth,c.count,rank,level,0,SHRT_MAX,unitsOf(c.unit,c.count));
}

int bootMovement(const Book& b)
{
    return b.measure("artifact_boost",Metric::Duration,0);
}

void boostText(const Book& b, const Description& e, DescriptionResult& r)
{
    if (e.kind != ArtifactText) return;
    for (const auto& c : companies) {
        if (e.id != c.relic) continue;
        const int base = companySize(b,c,0,0);
        std::string text = "Each week, recruit " + std::to_string(base) + " " +
                           b.name(base == 1 ? thingUnit : thingUnits,c.unit);
        if (c.unit == m::archMage) text += ", plus a bonus for Wisdom";
        if (c.unit == m::mightyGorgon) text += ", plus a bonus for Defense";
        append(r, text + ". Right-click while equipped to toggle recruitment.");
    }
    switch (e.id) {
    case a::surcoatOfCounterpoise: append(r,"Strengthens the weekly gifts of other artifacts."); break;
    case a::deadMansBoots: append(r,"Each week, stow a spare pair if there is none in the backpack."); break;
    case a::pendantOfTotalRecall: append(r,"Gain 1,000 experience per week."); break;
    case a::emblemOfCognizance: append(r, b.has("backpack")
            ? "Pay gold per soldier each week, including copies in the backpack."
            : "Pay gold per soldier each week."); break;
    case a::stoicWatchman: append(r,"Reveal the surrounding lands each week."); break;
    case a::pendantOfSecondSight: append(r,"Upgrade basic missile troops and Air Elementals each week."); break;
    case a::pendantOfHoliness: append(r,"Learn one new holy spell each week with a spell book and sufficient Wisdom."); break;
    case a::pendantOfDispassion: append(r,"Gain one point of Knowledge per week."); break;
    case a::pendantOfFreeWill: append(r,"Improve Peasants and lesser golems each week."); break;
    case a::bootsOfPolarity:
        append(r,"Trade the boots for " + std::to_string(bootMovement(b)) + " movement points at the start of a week.");
        break;
    case a::garnitureOfInterference: append(r,"Trade for training in a school of magic at the start of a week."); break;
    case a::diplomatsRing: append(r,"Trade for extra first-tier troops at the start of a week."); break;
    case a::orbOfInhibition: append(r,"Trade for a permanent combat ability for an entire creature type."); break;
    case a::targOfTheRampagingOgre: append(r,"A band of Ogres attacks each week."); break;
    case a::statesmansMedal: append(r,"Visit the town hall to exchange this medal for buildings."); break;
    }
}

void training(const Book&, const Scenario&, ScenarioResult& r)
{
    r.speciesTraining = 1;
}

// A continuation identifies either the next service or the actual quoted
// reward. The game freezes the displayed hero, army and equipment across
// a question. Accepting cannot draw again or substitute a backpack copy.
enum WeekOrder {
    Recruits, Duplicate, Earnings, Survey, Training, Lesson, Boots, School, Ring, Orb, Ogres,
    BuySteps, BuyTroops, FaceOgres, LearnSchool = 100, TwoStrikes = 200, Unanswered = 400
};
constexpr int twice = 32768, freeHit = 65536;

void question(TurnResult& r, int relic, int receipt, const std::string& text)
{
    r.step = receipt;
    r.prompt.kind = PromptQuestion;
    r.prompt.count = 1;
    r.prompt.pictures[0].kind = 8;
    r.prompt.pictures[0].number = relic;
    label(r.prompt.text,text);
}

int allowance(const Book& b, int difficulty)
{
    return b.measure("artifact_boost",Metric::Limit,INT_MAX,0,std::clamp(difficulty,0,4),1);
}

void recruit(const Book& b, const Turn& e, TurnJoin& join, int factor)
{
    const auto& h = e.hero;
    for (const auto& c : companies) {
        if (h.inventory.switches & c.mask) continue;
        int copies = 0;
        for (int id : h.inventory.body)
            if (id == c.relic) ++copies;
        if (!copies) continue;
        const int base = companySize(b,c,h.skills[skill::wisdom],h.raw[1]);
        if (!base) continue;
        // The native join dialog passes a signed short to the AI.
        const int n = std::min(int(SHRT_MAX),base * copies * factor);
        int64_t total = n;
        for (const auto& stack : e.army)
            if (stack.unit == c.unit) total += stack.count;
        if (total > INT_MAX) continue;
        join.units[join.count] = c.unit;
        join.amounts[join.count++] = n;
    }
    if (join.count) join.individual = 1;
}

int earnings(const Book& b, const Turn& e, int factor)
{
    int copies = 0;
    // A selected standalone dividend already owns the equipped Emblem.
    if (!b.selected("weekly_dividend"))
        for (int id : e.hero.inventory.body)
            if (id == a::emblemOfCognizance) ++copies;
    if (b.has("backpack"))
        for (int id : e.hero.inventory.pack)
            if (id == a::emblemOfCognizance) ++copies;
    if (!copies) return 0;
    int64_t soldiers = 0;
    for (const auto& stack : e.army) soldiers += stack.count;
    if (soldiers <= 0) return 0;
    const int each = b.measure("artifact_boost",Metric::Reward,0,0,0,0,1000000);
    const int64_t perCopy = std::min<int64_t>(soldiers * each * factor, int64_t(allowance(b,e.difficulty)) * 100);
    return int(std::min<int64_t>(INT_MAX - std::max(e.wallet.resources[resource::gold],0), perCopy * copies));
}

int graduate(int id, bool sight, bool will, bool doubleGift)
{
    if (sight) {
        switch (id) {
        case m::archer: case m::woodElf: case m::gremlin: case m::gog:
        case m::beholder: case m::orc: case m::lizardman: return id + 1;
        case m::airElemental: return m::stormElemental;
        }
    }
    if (will) {
        switch (id) {
        case m::peasant: return m::rogue;
        case m::goldGolem: return m::diamondGolem;
        case m::ironGolem: return doubleGift ? m::diamondGolem : m::goldGolem;
        case m::stoneGolem: return doubleGift ? m::goldGolem : m::ironGolem;
        }
    }
    return -1;
}

bool firstTier(const Book& b, const Turn& e, int factor, TroopChange* army)
{
    bool found = false;
    for (int i = 0; i < 7; ++i) {
        const auto& company = e.army[i];
        if (company.level || company.count <= 0 || company.count == INT_MAX) continue;
        found = true;
        const int64_t growth = int64_t(std::min(company.count,allowance(b,e.difficulty))) * factor;
        if (army) army[i].count = int(std::min<int64_t>(INT_MAX - company.count,growth));
    }
    return found;
}

bool teachable(int id)
{
    if (id < 0 || id > m::dracolich) return false;
    if (id == m::notUsed1 || id == m::notUsed2 || id == m::notUsed3 || id == m::notUsed4) return false;
    return !(id >= m::catapult && id <= m::arrowTowers) &&
           !(id >= m::emissaryOfWar && id <= m::emissaryOfLore) &&
           !(id >= m::paladinA && id <= m::astralSpiritD);
}

int holySpell(const Book& b, const TurnHero& h)
{
    static constexpr struct { int spell, wisdom; } holy[] = {
        {DestroyUndead,1}, {Cure,0}, {Resurrection,2}, {Bless,0}, {Prayer,2}
    };
    int pool[5], count = 0;
    for (const auto& s : holy)
        if (!h.spells[s.spell] && h.skills[skill::wisdom] >= s.wisdom) pool[count++] = s.spell;
    return count ? pool[b.roll(0,count - 1)] : -1;
}

void powers(const Book& b, const Turn& e, TurnResult& r)
{
    if (!weekly(e,r)) return;
    const auto& h = e.hero;
    const auto& bag = h.inventory;
    const auto worn = [&](int id) { return slot(bag.body,id) >= 0; };
    const int factor = worn(a::surcoatOfCounterpoise) ? 2 : 1;
    const int movement = e.interactive && worn(a::bootsOfPolarity)
        ? int(std::min<int64_t>(int64_t(bootMovement(b)) * factor,INT_MAX - std::max(0,h.movement))) : 0;
    int order = e.step;
    if (order >= BuySteps && order != FaceOgres) {
        if (!e.interactive) return;
        int relic;
        if (order == BuySteps) {
            relic = a::bootsOfPolarity;
            order = School;
            if (e.reply) r.hero.movement = movement;
        } else if (order == BuyTroops) {
            relic = a::diplomatsRing;
            order = Orb;
            if (e.reply && !firstTier(b,e,factor,r.army)) return;
        } else if (order >= LearnSchool && order < TwoStrikes) {
            relic = a::garnitureOfInterference;
            if (e.reply) r.hero.prize = {PrizeLesson,order - LearnSchool,0};
            order = Ring;
        } else if (order >= TwoStrikes) {
            relic = a::orbOfInhibition;
            const bool two = order < Unanswered;
            if (e.reply) r.hero.prize = {two ? PrizeTwice : PrizeFreeAttack,
                                         order - (two ? TwoStrikes : Unanswered),0};
            order = Ogres;
        } else return;
        if (e.reply) {
            r.use.gain = ItemGainExchange;
            r.use.slot = slot(bag.body,relic);
            r.step = order;
            return;
        }
    }
    if (order <= Recruits) {
        recruit(b,e,r.join,factor);
        if (r.join.count) { r.step = Duplicate; return; }
    }
    if (order <= Duplicate && worn(a::deadMansBoots)) {
        bool spare = false, room = false;
        for (int id : bag.pack) {
            if (id < 0) room = true;
            if (id == a::deadMansBoots) spare = true;
        }
        if (room && !spare) {
            r.hero.prize = {PrizeStow,a::deadMansBoots,0};
            r.step = Earnings;
            return;
        }
    }
    if (order <= Earnings) {
        const int amount = earnings(b,e,factor);
        if (amount > 0) {
            r.payment.change[resource::gold] = amount;
            r.step = Survey;
            return;
        }
    }
    if (order <= Survey && h.placed && worn(a::stoicWatchman)) {
        r.hero.prize = {PrizeReveal,0,factor == 2 ? 42 : 30};
        r.step = Training;
        return;
    }
    if (order <= Training) {
        const bool sight = worn(a::pendantOfSecondSight), will = worn(a::pendantOfFreeWill);
        for (int i = 0; i < 7; ++i) {
            if (!e.army[i].count) continue;
            const int next = graduate(e.army[i].unit,sight,will,factor == 2);
            if (next >= 0) {
                upgrade(r.army[i],next);
                r.step = Lesson;
            }
        }
        if (r.step) return;
    }
    if (order <= Lesson && worn(a::pendantOfHoliness) && worn(a::spellBook)) {
        const int spell = holySpell(b,h);
        if (spell >= 0) {
            r.hero.prize = {PrizeSpell,spell,0};
            r.step = Boots;
            return;
        }
    }
    if (order <= Boots && movement > 0) {
        question(r,a::bootsOfPolarity,BuySteps,"Trade the worn Boots of Polarity for " +
                 std::to_string(movement) + " movement points?");
        return;
    }
    if (e.interactive && order <= School && worn(a::garnitureOfInterference)) {
        int pool[4], count = 0;
        for (int id = skill::fireMagic; id <= skill::earthMagic; ++id)
            if (h.skills[id] < 3 && (!h.full || h.skills[id])) pool[count++] = id;
        if (count) {
            const int lesson = pool[b.roll(0,count - 1)];
            question(r,a::garnitureOfInterference,LearnSchool + lesson,
                     "Trade the worn Garniture of Interference for a rank in " + b.name(thingSkill,lesson) + "?");
            return;
        }
    }
    if (e.interactive && order <= Ring && worn(a::diplomatsRing) && firstTier(b,e,factor,nullptr)) {
        question(r,a::diplomatsRing,BuyTroops,"Trade the worn Diplomat's Ring for reinforcements "
                 "in every first-tier stack?");
        return;
    }
    if (e.interactive && order <= Orb && worn(a::orbOfInhibition)) {
        int pool[7], count = 0;
        for (int i = 0; i < 7; ++i)
            if (e.army[i].count > 0 && teachable(e.army[i].unit) &&
                (h.attributes[i] & (twice | freeHit)) != (twice | freeHit))
                pool[count++] = i;
        if (count) {
            const int index = pool[b.roll(0,count - 1)], unit = e.army[index].unit;
            const int flags = h.attributes[index] & (twice | freeHit);
            const bool two = flags == freeHit || (!flags && b.roll(0,1));
            question(r,a::orbOfInhibition,(two ? TwoStrikes : Unanswered) + unit,
                     "Trade the worn Orb of Inhibition to let all " + b.name(thingUnits,unit) +
                     (two ? " strike twice" : " attack without retaliation") + ", including enemy troops?");
            return;
        }
    }
    if (h.placed && worn(a::targOfTheRampagingOgre)) {
        const int count = 30 * factor;
        if (e.interactive && order != FaceOgres) {
            r.step = FaceOgres;
            r.prompt.kind = PromptNotice;
            label(r.prompt.text, std::to_string(count) + " Ogres have come to reclaim their shield!");
        } else r.hero.prize = {PrizeEncounter,m::ogre,count};
    }
}

void medal(const Book&, const TownCommand& e, TownCommandResult& r)
{
    if (e.origin != TownSourceActivate || e.step != TownStepStart || e.building < 10 || e.building > 13) return;
    const int home = slot(e.works.garrison,a::statesmansMedal);
    const int payer = home >= 0 ? home : slot(e.works.visitor,a::statesmansMedal);
    if (payer < 0) return;
    const int faction = e.city.faction;
    const int special = faction == 1 || faction == 4 ? 17 : faction == 5 ? 22 : 21;
    auto& p = r.construction;
    for (int id : {30,37,special,15})
        if (e.works.available[id]) p.buildings[p.count++] = id;
    if (!p.count) return;
    r.action = TownResponseConstruct;
    p.payer = home >= 0 ? TownPayerGarrison : TownPayerVisitor;
    p.slot = payer;
    p.prompt.kind = PromptQuestion;
    p.prompt.count = 1;
    p.prompt.pictures[0].kind = 8;
    p.prompt.pictures[0].number = a::statesmansMedal;
    label(p.prompt.text,"Trade the " + std::string(home >= 0 ? "garrison's" : "visitor's") +
          " Statesman's Medal to construct " + std::to_string(p.count) + " available building(s)?");
}

void relic(const Book& b, const Artifact& e, ArtifactResult& r)
{
    if (e.id != a::hourglassOfTheEvilHour) return;
    r.cost = b.measure("hourglass",Metric::Cost,r.cost,0,0,0,1000000);
    r.rarity = 2;
}

void hourglassText(const Book&, const Description& e, DescriptionResult& r)
{
    if (e.id != a::hourglassOfTheEvilHour) return;
    if (e.kind == ArtifactName) label(r.text,"Hourglass of Asmodeus");
    if (e.kind == ArtifactText)
        label(r.text,"{Hourglass of Asmodeus}\n\nSuppresses good luck. On attack you may summon Asmodeus "
              "to lead your army for one battle. He takes one permanent Spell Power or, if you cannot "
              "pay, the Hourglass. Victory strengthens him. Retreat or surrender saves your survivors.");
}

void demon(const Book&, const Asmodeus&, AsmodeusResult& r)
{
    label(r.name,"Asmodeus");
    r.profession = 7; // Heretic
    r.level = 31;
    r.experience = 600000;
    r.stats = 13;
    int index = 0;
    for (int id : {skill::wisdom,skill::sorcery,skill::fireMagic,skill::leadership,skill::resistance,
                   skill::luck,skill::intelligence,skill::archery,skill::ballistics,skill::offence})
        r.skills[index++] = id;
    for (int spell : {FireWall,Berserk,Inferno,FireShield,Fireball,Sacrifice,Armageddon})
        r.spells[spell] = 1;
}

void bargain(const Book&, const Hourglass& e, HourglassResult& r)
{
    if (!e.human || !e.equipped) return;
    label(r.prompt,"Let Asmodeus lead your army? His price is one permanent Spell Power. "
          "If you have none to spare, he takes the Hourglass and leaves three Devils to fight. "
          "He keeps the spoils. Defeat costs your army, but retreat and surrender spare surviving troops.");
}

void offering(const Book& b, const Offering& e, OfferingResult& r)
{
    r.increase = e.victory && e.stat < 95;
    r.forfeit = !e.victory && !e.escaped;
    if (e.empty || r.forfeit) {
        r.imps = b.measure("hourglass",Metric::Reward,0,0,0,1,7);
        label(r.gift,"Asmodeus leaves " + std::to_string(r.imps) + (r.imps == 1 ? " Imp" : " Imps") +
              " with " + e.name + ".");
    }
    if (e.power > 1 && e.power <= 249) {
        r.cost = 1;
        label(r.notice,std::string(e.name) + " pays one point of permanent Spell Power. "
              "Power without equipment is now " + std::to_string(e.power - 1) + ".");
    } else {
        r.surrenderItem = 1;
        r.devils = 3;
        label(r.notice,"Asmodeus takes the Hourglass. Three Devils arrive to collect the balance.");
    }
}
}

void treasures(Book& b)
{
    b.system("backpack",pocket,travel,pocketText);
    b.metrics("backpack",{Metric::Duration});
    b.system("beelzebub",recipe,shield,shieldText);
    b.metrics("beelzebub",{Metric::Power});
    b.system("enhanced_artifacts",rarity,power,aura,magic,enhancedText,promote,skeletons);
    b.metrics("enhanced_artifacts",{Metric::Health,Metric::Power,Metric::Duration});
    b.system("artifact_boost",training,powers,recruitment,medal,boostText);
    b.metrics("artifact_boost",{Metric::Growth,Metric::Limit,Metric::Reward,Metric::Duration});
    b.system("hourglass",relic,hourglassText,demon,bargain,offering);
    b.metrics("hourglass",{Metric::Cost,Metric::Reward});
    // Promote the existing army before the dawn gifts try to find matching
    // stacks. Paid orders and the potential battle follow those grants.
    b.priority("enhanced_artifacts",onTurn,4100);
    b.priority("artifact_boost",onTurn,3100);
    b.priority("enhanced_artifacts",onHeroCommand,490);
    b.priority("artifact_boost",onHeroCommand,480);
    b.priority("artifact_boost",onTownCommand,310);
}
}
