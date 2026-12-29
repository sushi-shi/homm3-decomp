#include "book.h"
#include "companions.h"
#include "../../include/Game/era_classes.h"
#include "../../include/Game/era_hero_view.h"
#include "../../include/Game/spell_type.h"

#include <climits>

namespace Era::Native {
namespace {
using std::to_string;

enum Specialty { Secondary = 0, Troops = 1, Spell = 3, FixedTroops = 4, Promotion = 6 };
enum DescriptionKind { SkillText = 2, SpecialtyText = 3 };

void draft(const Book& b, const StartingArmy& e, StartingArmyResult& r)
{
    if (!e.generated || (e.tavern && e.returnDay)) return;
    const int unit = e.ability == Promotion ? e.result :
                     e.ability == Troops || e.ability == FixedTroops ? e.subject : -1;
    const int talent = e.ability == Secondary ? e.subject : -1;
    r.machines[0] = e.artillery || unit == creature::ballista || talent == skill::artillery;
    r.machines[1] = e.siege || unit == creature::ammoCart || talent == skill::ballistics;
    r.machines[2] = e.aid || unit == creature::firstAidTent || talent == skill::firstAid;
    const int budget = b.measure("balanced_army", Metric::Limit, 0, 0, 0, 0, 1000000);
    const int equipment = r.machines[0]*1500 + r.machines[1]*500 + r.machines[2]*750;
    r.budget = std::max(0, budget - equipment);

    // The host resolves the ordinary promotion path, including nonadjacent
    // elemental forms. Leave the last tier for recruitment in town.
    if (unit < 0 || e.tier < 0 || e.tier >= 6) return;
    const bool promote = e.tier >= 3 || (e.neutralUpgrades && unit >= creature::enchanter);
    const int form = promote && e.result >= 0 ? e.result : unit;
    r.creatures[1] = e.tier < 3 ? form : r.creatures[0];
    r.creatures[2] = form;
}

void distribute(const Book& b, const ArmyBudget& e, ArmyBudgetResult& r)
{
    // Reserve one soldier of each affordable group, specialist first.
    // The remaining shares vary between recruits. Rounding always leaves
    // the balance available to a cheaper group.
    int balance = e.budget;
    for (int i : {2, 0, 1}) {
        if (e.fight[i] <= 0 || e.fight[i] > balance) continue;
        r.counts[i] = 1;
        balance -= e.fight[i];
    }
    for (int i : {2, 1}) {
        if (!r.counts[i]) continue;
        const int hi = balance * (i == 2 ? 3 : 4) / 5 / e.fight[i];
        const int extra = b.roll(hi/2, hi);
        r.counts[i] += extra;
        balance -= extra * e.fight[i];
    }
    for (int i : {0, 1, 2}) {
        if (!r.counts[i]) continue;
        r.counts[i] += balance / e.fight[i];
        balance %= e.fight[i];
    }
}

int teachingAward(const Book& b, int rank, int level)
{
    return b.measure("experience_exchange", Metric::Reward, 0, rank, level);
}

int lessonSize(const Book& b, int mastery)
{
    return b.measure("experience_exchange", Metric::Power, 0, mastery, 0, 1);
}

void teachingCredit(const Book& b, const HeroLevel& e, HeroLevelResult& r)
{
    if (e.phase != HeroLevelPhaseAward || e.scholar <= 0 || e.level <= 0) return;
    r.action = HeroLevelActionGrant;
    r.lessons = teachingAward(b, e.scholar, e.level);
}

void lesson(const Book& b, const ShareExperience& e, ShareExperienceResult& r)
{
    if (e.mastery < 1) return;
    // One point of movement from each hero buys one whole lesson. Unused
    // teaching credit stays on the tutor even if their rank changes.
    const int size = lessonSize(b, e.mastery);
    r.cost = std::max(0, std::min({e.movement, e.available, e.credit / size}));
    r.experience = r.cost * size;
    if (e.human && r.cost)
        label(r.prompt, std::string(e.teacher) + " can teach " + e.student + " for " +
              to_string(r.experience) + " experience. Spend " + to_string(r.cost) +
              " movement points from each hero?");
}

void tutoringText(const Book& b, const Description& e, DescriptionResult& r)
{
    if (e.kind == SkillText && e.id == skill::scholar && e.rank)
        label(r.text, std::string(r.text) + "\nBank teaching experience on leveling. For example, reaching level 10 adds " +
            to_string(teachingAward(b, e.rank, 10)) + ". At meetings both heroes spend one movement point per " +
            to_string(lessonSize(b, e.rank)) + " experience taught.");
}

int studyLimit(const Book& b, const char* feature, int rank)
{
    return b.measure(feature, Metric::Limit, 0, rank, 0, 0, 4);
}

// Both research and Eagle Eye use the live map's filtered catalogue.
// Zero and negative entries denote unavailable or already learned spells.
std::vector<int> candidates(const int (&levels)[kNumSpells], int limit, int wisdom)
{
    const int highest = std::min(limit, wisdom + MAX_SPELL_LEVEL_WITHOUT_WISDOM);
    std::vector<int> pool;
    for (int id = 0; id < kNumSpells; ++id)
        if (levels[id] >= 1 && levels[id] <= highest && id != eSpellTitansLightningBolt)
            pool.push_back(id);
    return pool;
}

int takeOne(const Book& b, std::vector<int>& pool)
{
    const int i = b.roll(0, int(pool.size()) - 1);
    const int id = pool[i];
    pool[i] = pool.back();
    pool.pop_back();
    return id;
}

void eaglePolicy(const Book&, const FactionSetup&, FactionSetupResult& r)
{
    r.options.eagle = 1;
}

void eagle(const Book& b, const HeroLevel& e, HeroLevelResult& r)
{
    const int rank = e.ranks[skill::eagleEye];
    if (e.phase != HeroLevelPhaseEnter || !e.started || rank < 1) return;
    r.action = HeroLevelActionSpell;
    if (!e.book) {
        if (e.interactive) label(r.prompt, "Eagle Eye needs a spellbook to record a new spell.");
        return;
    }
    auto pool = candidates(e.spells, studyLimit(b, "eagle_eye_lessons", rank), e.ranks[skill::wisdom]);
    if (pool.empty()) {
        if (e.interactive)
            label(r.prompt, "No unfamiliar spell is within reach of your current Eagle Eye and Wisdom.");
        return;
    }
    r.first = takeOne(b, pool);
    // A single spell is one automatic award. The host uses equal IDs to
    // distinguish this from a two-spell choice and shows just one icon.
    r.second = !e.interactive || pool.empty() ? r.first : takeOne(b, pool);
    if (e.interactive)
        label(r.prompt, r.first == r.second ? "Eagle Eye reveals a new spell." : "Choose one spell to learn with Eagle Eye.");
}

void eagleText(const Book& b, const Description& e, DescriptionResult& r)
{
    if (e.kind == SkillText && e.id == skill::eagleEye && e.rank)
        label(r.text, std::string(r.text) + "\nWith a spellbook, choose a new spell on leveling, up to level " +
              to_string(studyLimit(b, "eagle_eye_lessons", e.rank)) + " if Wisdom permits.");
}

// Keep the ordinary percentile roll for whole percentages. A fractional
// chance can use the full precision of the rule with the same single draw.
bool succeeds(const Book& b, const char* feature, int rank)
{
    const int chance = b.measure(feature, Metric::Chance, 0, rank);
    return chance % 100 ? b.roll(1, 10000) <= chance : b.roll(1, 100) <= chance / 100;
}

std::string percentage(int points)
{
    std::string text = to_string(points / 100);
    if (points % 100) {
        text += '.';
        text += char('0' + points / 10 % 10);
        if (points % 10) text += char('0' + points % 10);
    }
    return text + "%";
}

void research(const Book& b, const Research& e, ResearchResult& r)
{
    if (!e.book || e.scholar < 1) return;
    auto pool = candidates(e.level, studyLimit(b, "scholar", e.scholar), e.wisdom);
    if (pool.empty() || !succeeds(b, "scholar", e.scholar)) return;
    r.spell = takeOne(b, pool);
    label(r.notice, std::string(e.hero) + " discovers a new spell through weekly research.");
}

void scholarText(const Book& b, const Description& e, DescriptionResult& r)
{
    if (e.kind == SkillText && e.id == skill::scholar && e.rank)
        label(r.text, std::string(r.text) + "\nEach week a Scholar with a spellbook has a " +
              percentage(b.measure("scholar", Metric::Chance, 0, e.rank)) +
              " chance to discover an unknown spell up to level " +
              to_string(studyLimit(b, "scholar", e.rank)) + " if Wisdom permits.");
}

void learn(const Book& b, const HeroLevel& e, HeroLevelResult& r)
{
    const int rank = e.ranks[skill::learning];
    if (e.phase != HeroLevelPhaseEnter || !e.started || rank < 1) return;
    int legal[4], count = 0;
    for (int i = 0; i < 4; ++i)
        if (e.room[i] > 0) legal[count++] = i;
    if (!count || !succeeds(b, "learning", rank)) return;
    const int chosen = legal[b.roll(0, count - 1)];
    r.action = HeroLevelActionGrant;
    r.gains[chosen] = 1;
    label(r.note, std::string("Learning grants +1 ") + e.stats[chosen] + ".");
}

void learningText(const Book& b, const Description& e, DescriptionResult& r)
{
    if (e.kind == SkillText && e.id == skill::learning && e.rank)
        label(r.text, std::string(r.text) + "\nEach level brings a " +
              percentage(b.measure("learning", Metric::Chance, 0, e.rank)) +
              " chance of an extra primary skill point.");
}

int boarding(const Book& b, int rank)
{
    return b.measure("land_navigation", Metric::Duration, 600, rank, 0, 0, 20000);
}

int navigationRate(const Book& b)
{
    return b.measure("land_navigation", Metric::Power, 100, 0, 0, 0, 200);
}

void sailing(const Book& b, const Navigation& e, NavigationResult& r)
{
    // An alternative profession system may use this skill slot for Nobility.
    if (!b.services[onNobility].empty()) return;
    r.board = boarding(b, e.mastery + e.specialist);
    r.seaPercent = navigationRate(b);
}

void travel(const Book& b, const MapRules& e, MapRulesResult& r)
{
    if (!b.services[onNobility].empty() || e.surface <= 0 || e.water) return;
    r.land = 1;
    r.disableSkills[skill::navigation] = 1;
    for (int id : {item::necklaceOfOceanGuidance, item::bootsOfLevitation,
                   item::seaCaptainsHat, item::admiralsHat})
        r.disableArtifacts[id] = 1;
    for (int id : {eSpellSummonBoat, eSpellSkuttleBoat, eSpellWaterWalk})
        r.disableSpells[id] = 1;
    label(r.logisticsText, "{Logistics}\n\nImproves the Logistics bonus by 5% per hero level.");
}

void school(const Book&, const SailingSkill& e, SailingSkillResult& r)
{
    // The host also marks forbidden subjects as unavailable. Do not spend
    // a new rank on one the pupil already knows if a fresh choice exists.
    for (int id : {skill::logistics, skill::pathfinding, skill::scouting, skill::learning})
        if (!e.known[id]) {
            r.replace = id;
            return;
        }
    for (int id = 0; id < kNumSecSkills; ++id)
        if (id != skill::navigation && !e.known[id]) {
            r.replace = id;
            return;
        }
}

void sailingText(const Book& b, const Description& e, DescriptionResult& r)
{
    if (!b.services[onNobility].empty()) return;
    if (e.kind == SkillText && e.id == skill::navigation && e.rank) {
        std::string text = std::string("{") + e.rankName + " Navigation}\n\n" +
            percentage(e.rank * 50 * navigationRate(b)) + " more movement at sea. Boarding and landing cost " +
            to_string(boarding(b, e.rank)) + " movement points.";
        if (b.has("seamanship"))
            text += "\n+" + to_string(e.rank) + " Attack and Defense at sea.";
        label(r.text, text);
    } else if (e.kind == SpecialtyText && e.ability == Secondary && e.subject == skill::navigation)
        label(r.text, "{Navigation}\n\nImproves the Navigation bonus by 5% per level and counts as one higher rank when boarding or landing.");
}

void specialtyPolicy(const Book&, const FactionSetup&, FactionSetupResult& r)
{
    r.options.specialty = 1;
}

// Only the elemental specialties switch from a flat bonus to a growing
// one. Campaign heroes with fixed bonuses retain the map's original law.
void elementalSpecialists(const Book&, const Champion& e, ChampionResult& r)
{
    const int kind = r.kind < 0 ? e.ability : r.kind;
    const int unit = r.kind < 0 ? e.subject : r.target;
    if (kind != FixedTroops) return;
    if (unit != creature::fireElemental && unit != creature::waterElemental &&
        unit != creature::earthElemental && unit != creature::psychicElemental &&
        unit != creature::airElemental) return;
    r.kind = Troops;
    r.target = unit;
    r.attack = r.defense = r.damage = 0;
    r.afterMap = 0;
    label(r.detail, "This creature and its upgrades gain Attack and Defense as their hero levels up, and +1 Speed.");
}

int attackPoints(const Book& b, int level)
{
    return b.measure("creature_specialists", Metric::Power, 0, 0, level, 0, level);
}

void troopGrowth(const Book& b, const CreatureSpecialty& e, CreatureSpecialtyResult& r)
{
    // At most one point per level. Whatever the attack curve leaves is
    // assigned to defense, including on an odd level.
    const int points = std::max(0, e.level);
    r.replace = 1;
    r.attack = attackPoints(b, points);
    r.defense = points - r.attack;
    r.speed = !e.machine;
}

void troopText(const Book& b, const Description& e, DescriptionResult& r)
{
    if (e.kind != SpecialtyText || e.ability != Troops) return;
    const int attack = attackPoints(b, 5);
    const std::string subject = e.subject == creature::ballista
        ? "The Ballista gains " : "These creatures and their upgrades have +1 Speed. They gain ";
    label(r.text, subject + "one point of Attack or Defense per hero level. At level 5 the bonuses are +" +
          to_string(attack) + " Attack and +" + to_string(5 - attack) + " Defense.");
}

int signatureSpell(const Specialist& e)
{
    // A wall, resurrection or high-level area spell has no single safe
    // automatic target. Use that specialty's paired battlefield effect.
    switch (e.subject) {
    case eSpellFireWall: return eSpellShield;
    case eSpellSpontaneousCombustion: case eSpellFireblast: return eSpellFireShield;
    case eSpellPrecision: return eSpellAirShield;
    case eSpellResurrection: case eSpellAnimateDead: return eSpellMuckAndMire;
    case eSpellDeathRipple: return eSpellMagicBolt;
    default:
        if (e.subject < eSpellFirstCombatSpell || e.subject >= kNumSpells) return -1;
        if (e.damage && (e.spellLevel > 2 || e.anyHex)) return eSpellMagicBolt;
        if (e.anyHex || e.subject == eSpellSacrifice || e.subject == eSpellTeleport ||
            e.subject >= eSpellRemoveObstacle) return eSpellMuckAndMire;
        return e.subject;
    }
}

int damageBoost(const Book& b, int tier)
{
    return b.measure("specialization", Metric::Power, 0, tier + 1, 0, 0, 1000);
}

int extraHealth(const Book& b, int hp, int level)
{
    return b.measure("specialization", Metric::Health, hp, 0, level, 0, 1000000);
}

void talent(const Book& b, const Specialist& e, SpecialistResult& r)
{
    const int level = std::max(1, e.level);
    if (e.ability == Secondary) {
        switch (e.subject) {
        case skill::navigation: r.commander = 1 << 14; break;
        case skill::intelligence: r.commander = 1 << 12; break;
        case skill::mysticism:
        case skill::resistance:
            (e.subject == skill::mysticism ? r.mana : r.drain) =
                b.measure("specialization", Metric::Reward, 0, 0, level, 0, 1000);
            break;
        case skill::eagleEye: r.flight = 1; break;
        case skill::archery: r.opening = eSpellPrecision; break;
        case skill::firstAid: r.opening = eSpellToughSkin; break;
        case skill::sorcery: r.opening = eSpellMisfortune; r.hostile = 1; break;
        case skill::fireMagic: r.opening = eSpellCurse; r.hostile = 1; break;
        }
    } else if (e.ability == Troops) {
        if (e.subject == creature::ballista) r.commander = 1 << 4;
        else if (b.services[onCreatureSpecialty].empty() && e.subject != creature::skeleton &&
                 e.subject != creature::vampire && e.tier >= 0) {
            r.damage = damageBoost(b, e.tier);
            r.hp = extraHealth(b, e.hp, level);
        }
    } else if (e.ability == Spell)
        r.spell = signatureSpell(e);
}

void frequency(const Book&, const AutomaticSpell& e, AutomaticSpellResult& r)
{
    int n = 5 * e.level;
    if (e.damage) n += 3;
    else if (e.level > 1) n -= e.level;
    if (e.spell == eSpellMagicBolt) n = e.original == e.spell ? 9 : 14;
    r.interval = 2 * std::clamp(n, 7, 25);
    r.side = (e.damage || e.hostile) ? 2 : 1;
}

void talentText(const Book& b, const HeroSheet& h, HeroSheetResult& r)
{
    const HeroDetail& e = h.detail;
    if (h.view != SheetDetails || e.topic != TopicSpecialty) return;
    const int level = std::max(1, h.level);
    std::string text = r.detail.text[0] ? r.detail.text : e.base;
    if (e.ability == Troops && e.subject != creature::ballista) {
        if (!b.services[onCreatureSpecialty].empty() || e.tier < 0) return;
        const int percent = 5 * (level / (e.tier + 1));
        text = b.name(thingUnits, e.subject) + " and their upgrades gain +" + to_string(percent) +
            "% base Attack and Defense and +1 Speed.";
        if (e.subject != creature::skeleton && e.subject != creature::vampire)
            text += "\n+" + to_string(damageBoost(b, e.tier)) + " damage and +" +
                percentage(extraHealth(b, 10000, level)) + " health.";
    } else if (e.ability == Spell && e.frequency > 0) {
        text += "\n\nOn each eligible stack turn, a free " + b.name(thingSpell, e.spell) +
            " starts at 1 in " + to_string(e.frequency) + ". The chance improves until the spell is cast.";
        if (e.chance > 0) text += " Next chance is 1 in " + to_string(e.chance) + ".";
    } else {
        SpecialistResult bonus = {};
        bonus.opening = -1;
        talent(b, Specialist{e.ability, e.subject, level, -1}, bonus);
        if (bonus.opening >= 0)
            text += "\n\nOpens battle by casting " + b.name(thingSpell, bonus.opening) +
                (bonus.hostile ? " on enemy troops." : " on allied troops.");
        else if (bonus.mana)
            text += "\n\nGains " + to_string(bonus.mana) + " extra mana for the battle.";
        else if (bonus.drain)
            text += "\n\nThe opposing hero loses " + to_string(bonus.drain) + " mana for the battle.";
        else if (bonus.flight)
            text += "\n\nFirst and second tier troops can fly during battle.";
        else if (bonus.commander && commandersActive(b))
            text += bonus.commander == 16 ? "\n\nThe Commander can shoot." :
                    bonus.commander == (1 << 14) ? "\n\nThe Commander can fly." :
                    "\n\nThe Commander gains Death Stare.";
        else return;
    }
    label(r.detail.text, text);
}

void guild(const Book&, const ScreenCommand& e, ScreenCommandResult& r)
{
    if (e.role == TargetGuild && e.device == InputLeft && !e.down && e.localSide && e.hero >= 0)
        r.action = RequestStudy;
}

void tuition(const Book& b, const GuildQuote& e, GuildQuoteResult& r)
{
    if (e.view != GuildViewScroll || e.hero < 0 || !e.hasBook || unsigned(e.shelf.spell) >= kNumSpells) return;
    const int id = e.shelf.spell;
    const StudyScroll& scroll = e.student.spells[id];
    if (!scroll.slot || scroll.known || scroll.level < 1 || scroll.level > e.student.guild ||
        scroll.mana < 0 || (scroll.mana && scroll.mana > INT_MAX / 5 / scroll.mana)) return;
    ScrollOffer& offer = r.lesson;
    offer.offer = 1;
    offer.spell = id;
    offer.price = b.measure("study_scrolls", Metric::Cost, scroll.mana);
    label(offer.ask, "Study " + b.name(thingSpell, id) + " for " + to_string(offer.price) + " gold");
    label(offer.insufficient, "You cannot afford this lesson.");
}

int sacrificeValue(const Book& b, int quality, int learning)
{
    // The artifact classes are flags. Expose a rarity level from treasure
    // through relic, and keep special items out of the experience trade.
    int rarity;
    switch (quality) {
    case 2: rarity = 1; break;
    case 4: rarity = 2; break;
    case 8: rarity = 3; break;
    case 16: rarity = 4; break;
    default: return 0;
    }
    return b.measure("sacrifice", Metric::Reward, 0, learning, rarity, 0, 1000000);
}

int scrollMana(const Book& b, int level, int rate)
{
    const int mana = b.measure("sacrifice", Metric::Power, 0, 0, level, 0, 1000000);
    return mana * rate / 100;
}

// Every quote is for one actual copy. The owner checks the slot, scroll
// payload and room again before removing it and settling the reward.
ItemUse exchange(const Book& b, int id, int quality, int spellLevel, int learning, int slot,
                 bool packed, int rate, int room)
{
    ItemUse use = {};
    if (id == item::spellScroll && spellLevel > 0) {
        use.gain = ItemGainMana;
        use.amount = std::min(room, scrollMana(b, spellLevel, rate));
    } else if (id == item::warlordsBanner) {
        use.gain = ItemGainMovement;
        use.amount = 500 * rate / 100;
        use.days = b.measure("sacrifice", Metric::Duration, 0, 0, 0, 1, 50);
    } else if (id > item::firstAidTent && id != item::artifactLock && id != item::highlightedSlot) {
        use.gain = ItemGainExperience;
        const int xp = sacrificeValue(b, quality, learning);
        use.amount = std::min({room, 1000000, xp * rate / 100});
    }
    if (use.amount <= 0) return {};
    use.slot = slot;
    use.packed = packed;
    return use;
}

void sacrifice(const Book& b, const HeroCommand& e, HeroCommandResult& r)
{
    if (e.control != ControlArtifact || !e.interactive || e.down || e.view != SheetHero ||
        e.owner < 0 || e.owner != e.viewer || e.held >= 0) return;
    const auto& a = e.artifact;
    if (a.item == item::spellScroll && unsigned(a.spell) >= kNumSpells) return;
    r.use = exchange(b, a.item, a.quality, a.level, a.learning, e.slot, a.packed, 100, e.room);
    if (!r.use.gain) return;
    std::string name = a.item == item::spellScroll ? std::string(a.name) : b.name(thingArtifact, a.item);
    std::string reward = to_string(r.use.amount);
    if (r.use.gain == ItemGainMana) reward += " mana";
    else if (r.use.gain == ItemGainExperience) reward += " XP";
    else reward += " movement for " + to_string(r.use.days) + " mornings";
    label(r.prompt, name + " for " + reward);
    r.action = CommandConfirm;
}

// Computer players keep equipped items and components. While short of
// mana use the smallest scroll that meets the need, or the largest left.
int scrollSlot(const Book& b, const int (&levels)[64], int rate, int need)
{
    int best = -1, value = 0;
    for (int i = 0; i < 64; ++i) {
        if (levels[i] <= 0) continue;
        const int gift = scrollMana(b, levels[i], rate);
        if ((value < need && gift > value) || (gift >= need && gift < value)) {
            value = gift;
            best = i;
        }
    }
    return best;
}

int provisionRate(int difficulty)
{
    constexpr int rates[]{80, 100, 130, 160, 200};
    return rates[std::clamp(difficulty, 0, 4)];
}

void provisions(const Book& b, const Turn& e, TurnResult& r)
{
    if (e.phase != TurnPhaseReady || unsigned(e.player) >= 8 || e.players[e.player].human || e.day <= 1) return;
    if (e.subject == TurnSubjectSummary) {
        r.walk = WalkInventories;
        return;
    }
    const TurnHero& h = e.hero;
    if (e.subject != TurnSubjectHero || !h.inspected) return;
    const int rate = provisionRate(e.difficulty);
    if (e.step == 0 && h.mana * 5 < h.maxMana) {
        int levels[64] = {};
        for (int i = 0; i < 64; ++i)
            if (h.inventory.pack[i] == item::spellScroll)
                levels[i] = h.details.level[i];
        const int slot = scrollSlot(b, levels, rate, h.maxMana - h.mana);
        if (slot >= 0) {
            r.use = exchange(b, item::spellScroll, 0, levels[slot], 0, slot, true, rate, SHRT_MAX - h.mana);
            if (r.use.gain) {
                r.step = 1;
                return;
            }
        }
    }
    if (e.step <= 1 && h.haste < 500) {
        for (int slot = 0; slot < 64; ++slot)
            if (h.inventory.pack[slot] == item::warlordsBanner) {
                r.use = exchange(b, item::warlordsBanner, 0, 0, 0, slot, true, rate, 0);
                r.step = 2;
                return;
            }
    }
    if (h.level >= 15) return;
    for (int slot = 0; slot < 64; ++slot) {
        const int id = h.inventory.pack[slot], quality = h.details.quality[slot];
        if (id <= item::firstAidTent || (id >= item::axeOfSmashing &&
            (id < item::crimsonShieldOfRetribution || id > item::gateKey)) ||
            quality > 4 || h.details.component[slot]) continue;
        r.use = exchange(b, id, quality, 0, h.skills[skill::learning], slot, true, rate, INT_MAX - std::max(0, h.experience));
        if (r.use.gain) return;
    }
}

void battleProvisions(const Book& b, const BattlePrepare& e, BattlePrepareResult& r)
{
    constexpr int supplies = 1;
    if (e.stage != supplies || e.human || e.rival < 0 || !e.enemyHuman ||
        e.level - e.opponentLevel > 10 - e.step * 5 || e.mana >= SHRT_MAX) return;
    const int rate = provisionRate(e.difficulty);
    r.more = e.step < 2;
    const int need = e.capacity * (40 + 20 * e.step) / 100 - e.mana;
    if (need <= 0) return;
    const int slot = scrollSlot(b, e.scrolls, rate, need);
    if (slot < 0) {
        r.more = 0;
        return;
    }
    const ItemUse use = exchange(b, item::spellScroll, 0, e.scrolls[slot], 0, slot, true, rate, SHRT_MAX - e.mana);
    if (!use.gain) return;
    r.consume = 1;
    r.slot = slot;
    r.mana = use.amount;
}
}

void heroes(Book& b)
{
    b.system("balanced_army", draft, distribute);
    b.metrics("balanced_army", {Metric::Limit});
    b.system("creature_specialists", elementalSpecialists, troopGrowth, troopText);
    b.metrics("creature_specialists", {Metric::Power});
    b.system("experience_exchange", teachingCredit, lesson, tutoringText);
    b.metrics("experience_exchange", {Metric::Reward, Metric::Power});
    b.system("land_navigation", sailing, travel, school, sailingText);
    b.metrics("land_navigation", {Metric::Duration, Metric::Power});
    b.system("sacrifice", sacrifice, provisions, battleProvisions);
    b.metrics("sacrifice", {Metric::Reward, Metric::Power, Metric::Duration});
    b.priority("sacrifice", onTurn, 2000);
    b.system("study_scrolls", guild, tuition);
    b.metrics("study_scrolls", {Metric::Cost});
    b.system("learning", learn, learningText);
    b.metrics("learning", {Metric::Chance});
    b.system("eagle_eye_lessons", eaglePolicy, eagle, eagleText);
    b.metrics("eagle_eye_lessons", {Metric::Limit});
    b.system("scholar", research, scholarText);
    b.metrics("scholar", {Metric::Chance, Metric::Limit});
    b.system("specialization", specialtyPolicy, elementalSpecialists, talent, frequency, talentText);
    b.metrics("specialization", {Metric::Power, Metric::Health, Metric::Reward});
}
}
