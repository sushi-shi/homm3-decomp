#include "book.h"
#include <climits>
#include <iterator>
#include <numeric>

namespace Era::Native {
namespace {
enum Object {
    Cover = 15, Dwelling = 17, MultipleDwelling = 20, Corpse = 22,
    Monster = 54, Obelisk = 57, Scholar = 81, Chest = 101, Hut = 113
};
enum Icon {
    Artifact = 8, Spell = 9, Skill = 20, Unit = 21,
    Attack = 31, Mana = 35
};
enum NeutralOutcome { Pending, Defeated, Recruited, Fled };

AdventureChange& give(AdventureUseResult& r, int mode = AdventureGive)
{
    r.mode = mode;
    r.pick = r.options[0].id = 1;
    return r.options[0].change;
}

void selectSite(const MapScan& e, MapScanResult& r, int stage, int object)
{
    if (e.stage != stage) return;
    r.count = 1;
    r.kinds[0] = object;
}

void darkness(const Book&, const Scenario&, ScenarioResult& r)
{
    r.veil = 1;
    r.veilMorale = -1;
    r.disguises = creature::darknessDragon;
}

void shroud(const Book&, const Description& e, DescriptionResult& r)
{
    if (e.kind == 8 && e.id == 4 && e.subject == 17)
        label(r.text,"Enemies attacking this Necropolis suffer -1 morale.");
}

void shelter(const Book&, const AdventureUse& e, AdventureUseResult& r)
{
    const auto& site = e.offer;
    if (site.visit.object != Cover) return;
    auto& change = give(r);
    change.mark = VisitMarkWeekly;
    if (site.used)
        label(r.text,"Another traveler has drawn on the darkness this week.");
    else if (site.remaining >= 2)
        label(r.text,"The darkness already protects you through tomorrow. The charge remains available.");
    else {
        change.duration = 2;
        label(r.text,"The darkness conceals you from rival heroes through tomorrow. Entering battle breaks the spell.");
    }
}

void coverHint(const Book&, const AdventureQuery& e, AdventureQueryResult& r)
{
    const auto& s = e.offer;
    if (s.visit.object != Cover || (e.purpose != QueryPurposeHint && e.purpose != QueryPurposePopup)) return;
    r.handled = 1;
    std::string text = "Cover of Darkness";
    if (s.known)
        text += e.purpose == QueryPurposePopup ? "\n\nConceals one hero through the following day. Battle breaks cover." :
                                                " (one use per week)";
    if (s.seen) text += s.used ? " Spent this week." : " Available.";
    label(r.hint,text);
}

void releaseDwelling(const Book&, const Divest& e, DivestResult& r)
{
    // The host reserves room in the complete guard army before asking.
    for (int i=0; i<4; ++i)
        if (r.stock[i] < 0 || (r.stock[i] && e.creatures[i] < 0)) return;
    label(r.prompt,"Relinquish this dwelling? All waiting recruits will join its defenders.");
}

void outsideTraining(const Book& game, const AdventureQuery& e, AdventureQueryResult& r)
{
    if (e.purpose != QueryPurposeUpgrade) return;
    const auto& visit = e.offer.visit;
    r.handled = 1;
    // The local price sheet quotes gold per hundred, before bargaining.
    r.value = visit.human ? std::clamp(game.measure("external_upgrades",Metric::Cost,100,0,e.difficulty)
                                       - e.discount,0,300) : 0;
    for (int i=0; i<7; ++i) {
        const auto& old = visit.army[i];
        const int next = e.upgrades[i];
        if (old.count <= 0 || next < 0 || next == old.unit) continue;
        for (const auto& recruit : e.stock.recruits)
            if (next == recruit.unit) r.upgrades[i] = 1;
    }
}

void stock(const Book&, const AdventureQuery& e, AdventureQueryResult& r)
{
    const int kind = e.offer.visit.object;
    if (e.purpose != QueryPurposePopup || (kind != Dwelling && kind != MultipleDwelling) ||
        e.stock.owner < 0 || !e.stock.ally || e.stock.heroOnSite) return;
    r.handled = 1;
    label(r.hint,"{" + std::string(e.stock.site) + "}\n\n" + e.stock.ownerName);
}

void hiring(const Book&, const AdventureQuery& e, AdventureQueryResult& r)
{
    if (e.purpose != QueryPurposeJoin || e.offer.visit.object != Monster) return;
    r.handled = 1;
    r.blocked = e.placedBy < 0 || e.placedBy != e.offer.visit.wallet.player;
}

void lootSites(const Book&, const MapScan& e, MapScanResult& r)
{
    selectSite(e,r,SiteStageConvert,Monster);
    if (!r.count) return;
    for (int id : {item::bootsOfSpeed,item::equestriansGloves,item::bootsOfLevitation,item::angelWings})
        r.excluded[id] = 1;
    if (e.land)
        for (int id : {item::necklaceOfOceanGuidance,item::seaCaptainsHat,item::admiralsHat})
            r.excluded[id] = 1;
}

// Resolve basis-point cutoffs with the smallest die that represents both.
// Stock tables keep their original draws, including the seeded map sequence.
int drawPercentile(const Book& game,int first,int second = 0)
{
    const int unit = std::gcd(10000,std::gcd(first,second));
    return unit*game.roll(1,10000/unit);
}

void monsterLoot(const Book& game, const MapSite& e, MapSiteResult& r)
{
    if (e.stage != SiteStageConvert || e.object != Monster || e.artifact >= 0 || !e.monster.mood) return;
    const int64_t price = int64_t(e.monster.gold)*e.monster.count;
    if (price < 1000) return;
    const int chance = game.measure("monster_artifacts",Metric::Chance,0);
    if (drawPercentile(game,chance) > chance) return;
    r.action = SiteActionArtifact;
    r.quality = price >= 40000 ? SiteQualityRelic : price >= 12000 ? SiteQualityMajor :
                price >= 3000 ? SiteQualityMinor : SiteQualityTreasure;
}

void advertise(const Book&, const AdventureQuery& e, AdventureQueryResult& r)
{
    if (e.purpose != QueryPurposeNotice || e.offer.visit.object != Monster ||
        !e.offer.visit.human || !e.band.item[0]) return;
    r.handled = 1;
    label(r.hint,std::string(e.band.name) + (e.band.count == 1 ? " carries " : " carry ") + e.band.item + ".");
}

void spoils(const Book&, const AdventureEnd& e, AdventureEndResult& r)
{
    const auto& band = e.encounter;
    if (!e.arrived || e.visit.object != Monster || band.outcome == Pending ||
        band.taken || band.artifact < item::centaurAxe) return;
    r.gift = 1;
    if (band.room) {
        r.picture = {Artifact,band.artifact};
        label(r.text,std::string(e.name) + " recovers the band's treasure.");
    }
}

struct Rate { int unit, output, input; };
struct Exchange { int subtype, product; Rate prices[3]; };
constexpr Exchange exchanges[] = {
    {73,creature::halfling,{{creature::peasant,15,25}}},
    {78,creature::rogue,{{creature::peasant,5,25},{creature::halfling,5,15}}},
    {77,creature::nomad,{{creature::rogue,4,8},{creature::boar,6,8}}},
    {79,creature::troll,{{creature::boar,3,8},{creature::nomad,3,7}}},
    {76,creature::mummy,{{creature::peasant,3,25},{creature::halfling,3,15},{creature::rogue,4,8}}},
    {98,creature::werewolf,{{creature::peasant,3,25},{creature::halfling,3,15},{creature::rogue,4,8}}}
};

std::string troops(const Book& game,int unit,int count)
{
    return std::to_string(count) + " " + game.name(count == 1 ? thingUnit : thingUnits,unit);
}

void barter(const Book& game, const AdventureUse& e, AdventureUseResult& r)
{
    const auto& v = e.offer.visit;
    if (v.object != Dwelling) return;
    const auto* offer = std::find_if(std::begin(exchanges),std::end(exchanges),
        [&](const Exchange& entry) { return entry.subtype == v.subtype; });
    if (offer == std::end(exchanges)) return;
    // 4200 is the least common multiple of the five denominators. Each
    // stack contributes its whole share, even when it cannot buy one unit.
    constexpr int shares = 4200;
    int64_t total = 0;
    int slot = -1;
    auto& order = r.options[0].change;
    std::string text = "Trade these unbannered troops?\n";
    for (int i=0; i<7; ++i) {
        const auto& t = v.army[i];
        if (t.banners || t.count <= 0) continue;
        for (const auto& price : offer->prices) {
            if (!price.input || price.unit != t.unit) continue;
            total += int64_t(t.count)*price.output*(shares/price.input);
            order.army[i].kind = VisitUnitDismiss;
            text += "\n" + troops(game,t.unit,t.count);
            if (slot < 0) slot = i;
        }
    }
    const int64_t n = total/shares;
    if (slot < 0 || !n || n > INT_MAX) return;
    // Reuse the lowest surrendered slot. The exchange fits even with
    // seven stacks and never changes the rank or banner of a survivor.
    order.army[slot] = {VisitUnitConvert,offer->product,int(n)};
    label(r.text,text + "\n\nReceive " + troops(game,offer->product,int(n)) + ".");
    r.pictures[0] = {Unit,offer->product};
    give(r,AdventureConfirm);
    r.options[1].id = 2;
    r.options[0].proceed = r.options[1].proceed = 1;
}

void scholarSites(const Book&, const MapScan& e, MapScanResult& r)
{
    selectSite(e,r,SiteStageConvert,Obelisk);
}

void instructor(const Book& game, const MapSite& e, MapSiteResult& r)
{
    if (e.stage != SiteStageConvert || e.object != Obelisk) return;
    const int chance = game.measure("scholars",Metric::Chance,0);
    if (drawPercentile(game,chance) > chance) return;
    r.action = SiteActionScholar;
    r.lesson = game.roll(0,31);
    if (e.land && r.lesson == 4 + skill::navigation) r.lesson = 4 + skill::logistics;
}

Picture lessonIcon(const SiteLesson& subject,int rank)
{
    if (subject.kind == SubjectPrimary) return {Attack+subject.topic,1};
    if (subject.kind == SubjectSecondary) return {Skill,3*subject.topic + 2 + std::clamp(rank,1,3)};
    return {Spell,subject.topic};
}

void subject(const Book&, const AdventureQuery& e, AdventureQueryResult& r)
{
    const auto& lesson = e.offer.lesson;
    if (e.offer.visit.object != Scholar || e.purpose != QueryPurposePopup ||
        !e.offer.used || lesson.kind == SubjectNone) return;
    r.handled = 1;
    label(r.hint,std::string("Scholar\n\n") + lesson.name);
    r.picture = lessonIcon(lesson,3);
}

void tutor(const Book& game, const AdventureUse& e, AdventureUseResult& r)
{
    const auto& s = e.offer;
    const auto& lesson = s.lesson;
    if (s.visit.object != Scholar || lesson.kind == SubjectNone) return;
    r.mode = AdventureRefuse;
    if (lesson.blocked) {
        label(r.text,"The scholar refuses to teach you.");
        return;
    }
    r.see = 1;
    int tuition = 250, level = 0;
    const char* reason = nullptr;
    if (lesson.kind == SubjectSecondary) {
        tuition = 500;
        if (lesson.mastery >= 3) reason = "You have already mastered this skill.";
        else if (!lesson.mastery && lesson.full) reason = "There is no room for another skill.";
    } else if (lesson.kind == SubjectSpell) {
        const auto& spell = s.spells[0];
        level = spell.level;
        tuition = level ? 200 : 0;
        if (!s.book) reason = "Bring a spellbook to receive this lesson.";
        else if (spell.known) reason = "You already know this spell.";
        else if (s.wisdom < spell.level-2) reason = "You need more Wisdom to learn this spell.";
    } else if (lesson.full) reason = "This attribute cannot be improved further.";
    const int quoted = game.measure("scholars",Metric::Cost,tuition,lesson.mastery,level);
    const int cost = int(int64_t(quoted)*(100-lesson.discount)/100);
    if (!reason && s.visit.wallet.resources[resource::gold] < cost) reason = "You lack the gold for this lesson.";
    r.pictures[0] = lessonIcon(lesson,lesson.mastery+1);
    r.pictures[1] = {resource::gold,cost};
    const std::string title = std::string("Study ") + lesson.name + " for " + std::to_string(cost) + " gold?";
    label(r.text,reason ? title + "\n\n" + reason : title);
    if (reason) return;
    auto& change = give(r,AdventureConfirm);
    change.mark = VisitMarkLesson;
    change.payment.change[resource::gold] = -cost;
    if (lesson.kind == SubjectPrimary) change.primary[lesson.topic] = 1;
    else if (lesson.kind == SubjectSecondary) change.promote = 1;
    else change.teach = 1;
}

void witch(const Book& game, const AdventureUse& e, AdventureUseResult& r)
{
    const auto& v = e.offer.visit;
    const auto& lesson = e.offer.lesson;
    if (v.object != Hut || e.companion.status == PupilAlive || lesson.kind != SubjectSecondary) return;
    const std::string name = lesson.name;
    const int rank = lesson.mastery;
    r.pictures[0] = lessonIcon(lesson,rank);
    if (!rank) {
        if (lesson.full) {
            r.mode = AdventureRefuse;
            label(r.text,"Make room for another skill before learning " + name + ".");
            return;
        }
        give(r,AdventureConfirm).promote = 1;
        r.options[0].again = 1;
        label(r.text,"Learn Basic " + name + " from the witch for free?");
        return;
    }
    if (rank == 1) {
        const int fee = game.measure("witch_huts",Metric::Cost,0);
        r.pictures[0] = lessonIcon(lesson,2);
        r.pictures[1] = {resource::gold,fee};
        if (v.wallet.resources[resource::gold] < fee) {
            r.mode = AdventureRefuse;
            label(r.text,"The witch charges " + std::to_string(fee) + " gold for Advanced " + name + ". Your Basic training remains.");
            return;
        }
        auto& next = give(r,AdventureConfirm);
        next.promote = 1;
        next.payment.change[resource::gold] = -fee;
        label(r.text,"Pay " + std::to_string(fee) + " gold to learn Advanced " + name + "?");
        return;
    }
    if (!v.human) {
        r.mode = AdventureRefuse;
        return;
    }
    give(r,AdventureConfirm).forgetSkill = 1;
    label(r.text,"Ask the witch to erase " + name + "? You will lose every rank and free a skill slot.");
    label(r.options[0].after,"The witch has removed " + name + ".");
}

void runestones(const Book&, const MapScan& e, MapScanResult& r)
{
    selectSite(e,r,SiteStageSeed,Obelisk);
}

void carve(const Book& game, const MapSite& e, MapSiteResult& r)
{
    if (e.stage != SiteStageSeed || e.object != Obelisk) return;
    int spells[9], count = 0;
    for (int id=1; id<10; ++id)
        if (e.allowed[id]) spells[count++] = id;
    if (!count) return;
    r.action = SiteActionRune;
    r.spell = spells[game.roll(0,count-1)];
}

void rune(const Book& game, const AdventureUse& e, AdventureUseResult& r)
{
    const auto& s = e.offer;
    const int spell = s.freeSpell;
    if (s.visit.object != Obelisk || spell <= 0 || spell > 9) return;
    // The computer can take either movement enchantment without a target.
    if (!s.visit.human && spell != 6 && spell != 7) return;
    give(r,AdventureConfirm).cast = 1;
    label(r.text,"Cast " + game.name(thingSpell,spell) + " from the rune without spending spell points?");
    r.pictures[0] = {Spell,spell};
}

void readRune(const Book& game, const AdventureQuery& e, AdventureQueryResult& r)
{
    const auto& s = e.offer;
    if (s.visit.object != Obelisk || e.purpose != QueryPurposePopup || !s.used || !s.freeSpell) return;
    r.handled = 1;
    label(r.hint,std::string(e.hint) + "\n\nRune of " + game.name(thingSpell,s.freeSpell));
    r.picture = {Spell,s.freeSpell};
}

void book(const Book& game, const AdventureUse& e, AdventureUseResult& r)
{
    if (e.goods.kind != GoodsArtifact || e.goods.artifact != item::spellBook) return;
    auto& change = give(r);
    change.mark = VisitMarkPickup;
    change.unique = 1;
    const int roll = game.roll(0,9) + e.luck + 2*e.offer.wisdom - 6;
    const int highest = roll >= 9 ? 5 : roll >= 7 ? 4 : roll >= 4 ? 3 : 2;
    std::string notice = "You find a spellbook.";
    for (int tier=highest; tier>0; --tier) {
        int spells[70], count = 0;
        for (int id=0; id<70; ++id)
            if (e.catalog.allowed[id] && e.catalog.levels[id] == tier) spells[count++] = id;
        const int limit = game.measure("spellbook",Metric::Limit,3,0,tier,0,count);
        for (int j=0; j<limit; ++j) {
            int pick = game.roll(0,count-1);
            const int id = spells[pick];
            spells[pick] = spells[--count];
            change.learn[id] = 1;
            notice += "\n";
            notice += e.catalog.names[id];
        }
    }
    r.pictures[0] = {Artifact,item::spellBook};
    label(r.text,notice);
}

void graveSites(const Book&, const MapScan& e, MapScanResult& r)
{
    selectSite(e,r,SiteStageStock,Corpse);
}

void burial(const Book& game, const MapSite& e, MapSiteResult& r)
{
    if (e.stage != SiteStageStock || e.object != Corpse) return;
    const int roll = game.roll(1,100);
    r.action = SiteActionArtifact;
    r.quality = roll <= 50 ? SiteQualityTreasure : roll <= 85 ? SiteQualityMinor : SiteQualityMajor;
}

void sentinel(const Book& game, const Guardian& e, GuardianResult& r)
{
    const int scale = game.measure("skeleton_artifacts",Metric::Power,100,e.day,e.difficulty,100,10000);
    r.monster = creature::skeletonWarrior;
    r.attack = r.defense = scale/10;
    r.hp = 3*scale;
    r.speed = std::min(4*scale/100,30);
    r.minimum = scale/2;
    r.maximum = scale;
    r.counters = 3*scale/100;
    r.spells = std::min(r.counters,5);
    r.free = 1;
    r.twice = e.quality >= 2;
    r.around = e.quality >= 3;
    std::string powers = "No retaliation. Summons skeletons.";
    if (r.twice) powers += " Strikes twice.";
    if (r.around) powers += " Attacks all adjacent enemies.";
    label(r.description," " + powers);
    label(r.prompt,"A guardian protects this treasure.\n\n" + powers + "\n\nChallenge it?");
}

void raiseGuard(const Book&, const Reinforce& e, ReinforceResult& r)
{
    if (e.charges <= 0 || e.hp < 5) return;
    r.creature = creature::skeleton;
    r.count = e.hp/5;
    label(r.notice,"Skeletons rise to defend the treasure.");
}

// Chest contents are rolled at map creation and stored with the object.
// Only the visitor's equipment, troops, skills and current funds can vary.
enum ChestKind { Trapped = 1, Upgrade, Materials };
enum DeedKind { Deed = 1, Tomes, Scroll };

void enableTraps(const Book&, const Coffers&, CoffersResult& r) { r.traps = 1; }
void enableDeeds(const Book&, const Coffers&, CoffersResult& r) { r.scrolls = 1; }

void seedTreasure(const Book& game, const ChestFill& e, ChestFillResult& r)
{
    if (e.subtype != 1) return;
    auto& seed = r.rolls;
    const int trapped = game.measure("trapped_chests",Metric::Chance,0);
    const int upgrade = trapped + (10000-trapped)*3/5;
    const int kind = drawPercentile(game,trapped,upgrade);
    seed[0] = kind <= trapped ? Trapped : kind <= upgrade ? Upgrade : Materials;
    if (seed[0] == Trapped) {
        seed[5] = game.roll(0,3);
        r.artifacts = 1;
    }
    // A chest also has a fallback when a map bans an entire artifact
    // tier or the visitor brings no affordable troops for training.
    const int bonus = game.roll(1,100);
    seed[1] = bonus <= 2 ? 6 : bonus <= 9 ? 5 : game.roll(2,4);
    constexpr int rare[] = {resource::mercury,resource::sulfur,resource::crystal,resource::gems};
    seed[2] = rare[game.roll(0,3)];
    seed[3] = seed[1] <= 2 ? 3 : seed[1] == 3 ? 1 :
              seed[1] == 4 ? 2*game.roll(0,1) : game.roll(0,3);
}

void choosePrize(AdventureUseResult& r, int preferred)
{
    give(r,AdventureChoose).mark = VisitMarkCache;
    r.options[1].id = 2;
    r.options[1].change.mark = VisitMarkCache;
    r.pick = preferred;
}

bool trap(const AdventureCache& c, AdventureUseResult& r)
{
    const auto& seed = c.rolls;
    if (seed[6] < item::centaurAxe || seed[7] < item::centaurAxe) return false;
    if (c.available < 2) {
        r.mode = AdventureRefuse;
        label(r.text,"Two artifacts lie inside. Make room for both before opening this chest.");
        return true;
    }
    auto& change = give(r);
    change.mark = VisitMarkCache;
    change.prize = CacheArtifacts;
    r.pictures[0] = {Artifact,seed[6]};
    r.pictures[1] = {Artifact,seed[7]};
    if (c.mastery[skill::luck] >= 3 || c.mastery[skill::intelligence] >= 3)
        label(r.text,"You avoid the trap and take both artifacts.");
    else {
        constexpr const char* effects[] = {"Disease","Poison","Weakness","Slow"};
        change.curses = 1 << seed[5];
        label(r.text,std::string("You take both artifacts, but trigger a trap. Your troops suffer ") +
              effects[seed[5]] + " in their next battle.");
    }
    return true;
}

bool upgradePrize(const Book& game, const AdventureUse& e, AdventureUseResult& r, int amount)
{
    const auto& v = e.offer.visit;
    const auto& c = e.cache;
    const int gold = game.measure("trapped_chests",Metric::Reward,0,amount);
    const int budget = game.measure("trapped_chests",Metric::Limit,gold);
    int slot = -1;
    int64_t best = 0;
    for (int i=0; i<7; ++i) {
        const auto& t = v.army[i];
        if (t.unit < 0 || t.count <= 0 || c.upgrades[i] < 0 || c.upgrades[i] == t.unit) continue;
        const int64_t cost = int64_t(c.prices[i])*t.count;
        if (cost > best && cost <= budget) {
            best = cost;
            slot = i;
        }
    }
    if (slot < 0) return false;
    choosePrize(r,best >= gold ? 2 : 1);
    r.options[0].change.payment.change[resource::gold] = gold;
    auto& train = r.options[1].change;
    train.prize = CacheUpgrade;
    train.prizeId = slot;
    const auto& old = v.army[slot];
    label(r.text,"Keep the gold or upgrade " + troops(game,old.unit,old.count) + " to " +
          game.name(old.count == 1 ? thingUnit : thingUnits,c.upgrades[slot]) + "?");
    r.pictures[0] = {resource::gold,gold};
    r.pictures[1] = {Unit,c.upgrades[slot]};
    return true;
}

void treasure(const Book& game, const AdventureUse& e, AdventureUseResult& r)
{
    const auto& v = e.offer.visit;
    if (v.object != Chest || v.subtype != 1) return;
    const auto& seed = e.cache.rolls;
    if (!seed[0]) { r.mode = AdventureRefuse; return; }
    if (seed[0] == Trapped && trap(e.cache,r)) return;
    const int amount = seed[1]*(e.cache.wealthy ? 2 : 1);
    if (seed[0] == Upgrade && upgradePrize(game,e,r,amount)) return;
    const int material = seed[2], stat = seed[3], increase = amount >= 5 ? 2 : 1;
    if (unsigned(material) >= 6 || unsigned(stat) >= 4) { r.mode = AdventureRefuse; return; }
    auto& take = give(r);
    take.mark = VisitMarkCache;
    take.payment.change[material] = amount*2;
    r.pictures[0] = {material,amount*2};
    if (e.offer.primary[stat] > 127-increase) {
        label(r.text,"The chest contains a cache of rare resources.");
        return;
    }
    choosePrize(r,v.level >= 5 ? 2 : 1);
    r.options[1].change.primary[stat] = increase;
    r.pictures[1] = {Attack+stat,increase};
    label(r.text,"Keep the resources or spend them on a lesson?");
}

void curse(const Book&, const ChestCurse& e, ChestCurseResult& r)
{
    constexpr int spells[] = {73,71,45,54};
    for (int i=0; i<4; ++i)
        if (e.mask & (1<<i)) r.spells[i] = spells[i];
    r.duration = 255;
}

void seedDeed(const Book& game, const ChestFill& e, ChestFillResult& r)
{
    if (e.subtype != 5) return;
    auto& seed = r.rolls;
    const int deed = game.measure("deed_chests",Metric::Chance,0);
    const int tomes = deed + (10000-deed)/2;
    const int fate = drawPercentile(game,deed,tomes);
    seed[0] = fate <= deed && e.mines ? Deed : fate <= tomes ? Tomes : Scroll;
    if (seed[0] == Deed) seed[7] = game.roll(1,e.mines);
    // This seed orders the two tomes and rolls the tier improvement.
    seed[1] = game.roll(1,65535);
    for (int tier=1; tier<=5; ++tier) {
        int ids[70], count = 0;
        for (int id=0; id<70; ++id)
            if (id != 57 && e.level[id] == tier) ids[count++] = id;
        seed[1+tier] = count ? ids[game.roll(0,count-1)] : -1;
    }
    seed[8] = game.measure("deed_chests",Metric::Reward,100*game.roll(0,6),0,0,0,INT_MAX/2);
}

bool tomes(const AdventureCache& c, AdventureUseResult& r)
{
    int skills[28], count = 0;
    for (int i=0; i<28; ++i) {
        if (c.mastery[i] < 1 || c.mastery[i] >= 3) continue;
        if (c.warfare && i != c.warfare && (i == skill::artillery || i == skill::firstAid || i == skill::ballistics))
            continue;
        skills[count++] = i;
    }
    if (count < 2) return false;
    const int first = c.rolls[1] % count;
    const int second = (first + 1 + (c.rolls[1]/count)%(count-1)) % count;
    const int pair[] = {skills[first],skills[second]};
    choosePrize(r,c.mastery[pair[1]] > c.mastery[pair[0]] ? 2 : 1);
    std::string text = "Choose one tome to improve a skill.";
    for (int i=0; i<2; ++i) {
        const int id = pair[i];
        auto& option = r.options[i];
        option.change.prize = CacheSkill;
        option.change.prizeId = id;
        r.pictures[i] = {Skill,3*id+3+c.mastery[id]};
        text += c.mastery[id] == 1 ? "\n\nAdvanced " : "\n\nExpert ";
        text += c.skillNames[id];
        label(option.after,std::string("Your mastery of ") + c.skillNames[id] + " improves.");
    }
    label(r.text,text);
    return true;
}

void documents(const Book& game, const AdventureUse& e, AdventureUseResult& r)
{
    const auto& v = e.offer.visit;
    if (v.object != Chest || v.subtype != 5) return;
    const auto& c = e.cache;
    const auto& seed = c.rolls;
    if (!seed[0]) { r.mode = AdventureRefuse; return; }
    if (seed[0] == Deed && c.mine >= 0) {
        auto& change = give(r);
        change.mark = VisitMarkCache;
        change.prize = CacheMine;
        change.prizeId = c.mine;
        r.pictures[0] = {c.mineKind,c.mineIncome};
        label(r.text,std::string("The deed makes you the owner of the ") + c.mineName + ".");
        return;
    }
    if (seed[0] != Scroll && tomes(c,r)) return;
    const int chance = 1 + seed[1]%10 + v.level%5;
    const int tier = std::clamp(v.level/10 + 1 + (chance>=10) + (chance>=14),1,5);
    const int gold = seed[8]*(c.wealthy ? 2 : 1);
    const int mana = game.measure("deed_chests",Metric::Power,0,0,tier,0,SHRT_MAX);
    int rank = tier;
    while (rank && (seed[1+rank] < 0 || !c.spellNames[rank-1][0])) --rank;
    const std::string prefix = "You find " + std::to_string(gold) + " gold";
    auto& first = give(r);
    first.mark = VisitMarkCache;
    first.payment.change[resource::gold] = gold;
    if (!rank || c.available < 1) {
        first.mana = mana;
        r.pictures[0] = {resource::gold,gold};
        r.pictures[1] = {Mana,mana};
        label(r.text,prefix + " and gain " + std::to_string(mana) + " spell points.");
        return;
    }
    choosePrize(r,1);
    first.prize = CacheScroll;
    first.prizeId = seed[1+rank];
    auto& second = r.options[1].change;
    second.payment.change[resource::gold] = gold;
    second.mana = mana;
    r.pictures[0] = {Spell,first.prizeId};
    r.pictures[1] = {Mana,mana};
    label(r.text,prefix + ". Also take a scroll of " + c.spellNames[rank-1] + " or " +
          std::to_string(mana) + " spell points?");
}
}

void adventure(Book& b)
{
    b.system("cover_of_darkness",darkness,shroud,shelter,coverHint);
    b.system("divest_dwellings",releaseDwelling);
    b.system("external_upgrades",outsideTraining);
    b.metrics("external_upgrades",{Metric::Cost});
    b.system("dwelling_hint",stock);
    b.system("no_free_joining",hiring);
    b.system("monster_artifacts",lootSites,monsterLoot,advertise,spoils);
    b.metrics("monster_artifacts",{Metric::Chance});
    b.system("neutral_exchange",barter);
    b.system("scholars",scholarSites,instructor,subject,tutor);
    b.metrics("scholars",{Metric::Cost,Metric::Chance});
    b.system("witch_huts",witch);
    b.metrics("witch_huts",{Metric::Cost});
    b.system("obelisk_runes",runestones,carve,rune,readRune);
    b.system("spellbook",book);
    b.metrics("spellbook",{Metric::Limit});
    b.system("skeleton_artifacts",graveSites,burial,sentinel,raiseGuard);
    b.metrics("skeleton_artifacts",{Metric::Power});
    b.system("trapped_chests",enableTraps,seedTreasure,treasure,curse);
    b.metrics("trapped_chests",{Metric::Chance,Metric::Reward,Metric::Limit});
    b.system("deed_chests",enableDeeds,seedDeed,documents);
    b.metrics("deed_chests",{Metric::Chance,Metric::Reward,Metric::Power});
}
}
