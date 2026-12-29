#include "book.h"
#include <climits>
#include <iterator>
#include <random>

namespace Era::Native {
namespace {
using std::string;
using std::to_string;

// Stages shared with the game's combat, hero and adventure coordinators.
enum { FinalRewards = 0, FieldDefeat = 5, FieldAdventure = 6, GainExperience = 7 };
enum { PrepareEncounter = 7, DeployRescue = 2, DeployWave = 9, RoundBegins = 4, ReadyStack = 12 };
enum { HeroScreen = 2, LevelEnter = 5, RecruitSpy = 6, AssignSpy = 10 };

int roomForGold(const Wallet& w)
{
    return INT_MAX - std::max(0,w.resources[resource::gold]);
}

void heroButton(const ScreenControls& e, ScreenControlsResult& r, int x, const char* name,
                const char* sprite, const char* title, int replace)
{
    if (e.screen != HeroScreen || r.count >= e.room || r.count >= 16) return;
    auto& button = r.items[r.count++];
    label(button.name,name);
    label(button.sprite,sprite);
    label(button.hint,title);
    label(button.help,title);
    button.x = x;
    button.y = 430;
    button.width = 52;
    button.height = 36;
    button.replaces = replace;
    button.optional = 1;
}

bool pressed(const ScreenCommand& e, const char* name)
{
    return e.screen == HeroScreen && e.device == InputLeft && e.role == TargetButton &&
           !e.down && !e.shift && !e.ctrl && !e.alt && !std::strcmp(e.button,name);
}

namespace merits {
// Keep the order of the saved hero counters and the fifteen pictures.
enum Kind { Treasure, Collector, Dragonbane, Raider, Wisdom, Inspector, Punisher, Inquisitor,
            Ruffian, Courier, Witcher, Defender, Invader, Slayer, Scholar };
struct Track {
    const char* title;
    const char* goal;
    int interval, bonus;
    const char* effect;
    const char* cue;
};
constexpr Track tracks[] = {
    {"Treasure Hunter","Open treasure chests",3,500," extra gold or experience from chests.",""},
    {"Collector","Pick up resource piles",5,25,"% chance of an extra unit per pile. Each full 100% guarantees one.",""},
    {"Dragonbane","Clear Dragon Utopias",1,1," less enemy dragon Defense and Speed.","Living dragons recoil from the Dragonbane."},
    {"Raider","Clear creature banks",3,1," extra Speed in creature banks.",""},
    {"Wisdom Seeker","Learn new shrine spells",3,1," extra Knowledge.",""},
    {"Inspector","Capture unclaimed mines",2,1," days of extra production from each unclaimed mine.",""},
    {"Punisher","Defeat good wandering armies by fighting value",20000,2," Attack gained and Defense lost by good wandering troops.","Good troops rage against the Punisher."},
    {"Inquisitor","Defeat evil wandering armies by fighting value",20000,2," Attack gained and Defense lost by evil wandering troops.","Evil troops rage against the Inquisitor."},
    {"Ruffian","Defeat neutral wandering armies by fighting value",20000,2," Attack gained and Defense lost by neutral wandering troops.","Neutral troops rage against the Ruffian."},
    {"Courier","Complete Seer's quests",1,200," extra movement points per day.",""},
    {"Witcher","Learn skills at Witch Huts",1,10,"% chance to inflict Disease for three rounds.","A Witcher's curse strikes the enemy."},
    {"Defender","Win battles defending fortified towns",1,5,"% chance of poison with each tower shot.","The arrow tower's poisoned shafts find their mark."},
    {"Invader","Conquer towns in battle",2,10,"% chance of a second catapult shot each round.","The catapult fires again."},
    {"Slayer","Defeat enemy heroes without letting them escape",2,1,"% chance to frighten living enemy troops.","The enemy falters before the Slayer."},
    {"Scholar","Study at new primary skill sites",3,10,"% chance to gain an extra primary skill at a new site.",""}
};

int target(const Book& game, int kind, int rank)
{
    const int interval = tracks[kind].interval;
    if (kind >= Punisher && kind <= Ruffian)
        return game.measure("achievements",Metric::Limit,interval,rank,0,1);
    return interval*rank;
}

int earned(const Book& game, int kind, int progress)
{
    int rank = 0;
    while (rank < 9 && progress >= target(game,kind,rank+1)) ++rank;
    return rank;
}

int active(const Book& game, int kind, int progress, bool computer, int difficulty)
{
    int level = earned(game,kind,progress);
    if (level && computer) level += std::max(0,difficulty);
    return kind == Inspector ? level : std::min(level,9);
}

int benefit(const Book& game, int kind, int rank)
{
    if (!rank) return 0;
    const int unit = tracks[kind].bonus;
    if (kind == Treasure)
        return game.measure("achievements",Metric::Reward,unit,rank);
    if (kind >= Witcher && kind <= Scholar)
        return game.measure("achievements",Metric::Chance,unit*100,rank)/100;
    return rank*unit;
}

void evaluate(const Book& game, const Achievement& e, AchievementResult& r)
{
    if (unsigned(e.kind) >= std::size(tracks)) return;
    const Track& t = tracks[e.kind];
    int before = earned(game,e.kind,e.progress);
    r.progress = int(std::clamp<int64_t>(int64_t(e.progress)+e.gain,0,target(game,e.kind,9)));
    r.rank = earned(game,e.kind,r.progress);
    r.increase = r.rank > before;
    // The action that crosses a threshold resolves at the old rank.
    r.effect = e.kind == Courier ? t.bonus : benefit(game,e.kind,active(game,e.kind,e.progress,!e.human,e.difficulty));
    r.trigger = e.kind >= Witcher && e.kind <= Slayer && e.roll < r.effect;
    label(r.note,t.cue);
    if (r.rank < before) {
        label(r.message,string(e.hero)+" drops to rank "+to_string(r.rank)+" in "+t.title+".");
        return;
    }
    if (!r.increase && !e.detail) return;
    label(r.close,"Close");
    const string heading = string("{")+t.title+"}  "+to_string(r.rank)+"/9\n";
    const string next = r.rank == 9 ? "Maximum rank" :
        to_string(r.progress)+" / "+to_string(target(game,e.kind,r.rank+1));
    label(r.goal,heading+t.goal+".\n"+next);
    label(r.message,heading+to_string(benefit(game,e.kind,r.rank))+t.effect+"\n"+next);
    if (e.detail) {
        label(r.title,string(e.hero)+" - Achievements");
        label(r.hint,"Click to see goals and progress");
    } else {
        label(r.title,string(e.hero)+" earned a new rank");
        r.panel = e.kind == Treasure || e.kind == Collector;
        if (r.panel) {
            label(r.captions[0],e.kind == Treasure ? e.hero : "+25%");
            label(r.captions[1],e.kind == Treasure ? "Rank "+to_string(r.rank) : to_string(e.amount));
        }
    }
}

void open(const Book&, const ScreenCommand& e, ScreenCommandResult& r)
{
    if (e.screen == HeroScreen && e.device == InputLeft && e.role == TargetQuestLog &&
        !e.down && e.shift && !e.alt && !e.ctrl) {
        r.action = RequestPanel;
        r.panel = OpenAchievements;
    }
}

void victory(const Book&, const BattleReward& e, BattleRewardResult& r)
{
    if (e.stage != FinalRewards || !e.finishHeroes || e.winner < 0) return;
    // ClaimTown commits an invasion after combat, in the town visit.
    if (e.fortified && e.side == 1) r.merits[0] = {Defender,1};
    if (e.defeated && e.loser >= 0 && !e.retreated && !e.surrendered)
        r.merits[1] = {Slayer,1};
}

void quote(const Book& game, const AdventureQuote& e, AdventureQuoteResult& r)
{
    if (e.goods.kind == GoodsChest && e.goods.unit > 0) {
        r.increase = benefit(game,Treasure,active(game,Treasure,e.progress,e.computer,e.difficulty))/e.goods.unit;
    } else if (e.goods.kind == GoodsPile) {
        const int n = active(game,Collector,e.progress,e.computer,e.difficulty);
        r.atPickup = n/4 + (n%4 && game.roll(0,3) < n%4);
    }
}

void visit(const Book& game, const AdventureEnd& e, AdventureEndResult& r)
{
    if (!e.arrived || e.outcome == OutcomeCancelled || e.outcome == OutcomeRefused) return;
    const auto& p = e.progress;
    const auto& site = e.visit;
    const auto credit = [&](int kind) { r.merit = kind; r.gain = 1; };
    switch (site.object) {
    case 101: if (site.subtype == 0 && e.collected) credit(Treasure); break;
    case 79: if (e.collected) credit(Collector); break;
    case 25:
        if (p.stocked && (p.empty || e.remaining != site.object)) credit(Dragonbane);
        break;
    case 16:
        if ((site.subtype < 13 || site.subtype > 16) && p.stocked && p.empty && e.sameObject)
            credit(Raider);
        break;
    case 88: case 89: case 90:
        if (p.book && !p.known && p.learned) credit(Wisdom);
        break;
    case 113:
        if (p.skill >= 0 && !p.previousSkill && p.mastery) credit(Witcher);
        break;
    case 53: {
        if (p.previousOwner >= 0 || p.owner != site.wallet.player) return;
        credit(Inspector);
        const int rank = active(game,Inspector,p.inspector,p.computer,p.difficulty);
        int id = p.resource;
        if (!rank || unsigned(id) >= 7) return;
        int daily = id == resource::gold ? 1000 : id == resource::wood || id == resource::ore ? 2 : 1;
        int amount = std::min(rank*daily,INT_MAX-std::max(0,site.wallet.resources[id]));
        r.change.payment.change[id] = amount;
        if (amount && !p.computer) {
            r.picture = {id,amount};
            label(r.text,string(e.name)+" recovers supplies left at the mine.");
        }
        break;
    }
    default:
        if (p.flags & ~p.previousFlags) {
            credit(Scholar);
            int rank = active(game,Scholar,p.scholar,p.computer,p.difficulty);
            if (!rank || game.roll(0,9)*10 >= benefit(game,Scholar,rank)) return;
            int stat = game.roll(0,3);
            if (e.room[stat] < 1) return;
            r.change.primary[stat] = 1;
            r.picture = {31+stat,1};
            if (!p.computer) label(r.text,string(e.name)+" learns an additional lesson.");
        }
    }
}
}

namespace succession {
enum Ability { Skill, Creature, Supply, Spell, Upgrade = 6 };
struct Promotion { int from, to; };
constexpr Promotion promotions[] = {
    {creature::monk,creature::warZealot}, {creature::gremlin,creature::santaGremlin},
    {creature::stoneGolem,creature::goldGolem}, {creature::walkingDead,creature::mummy},
    {creature::cavalier,creature::dreadKnight}, {creature::unicorn,creature::nightmare},
    {creature::greenDragon,creature::diamondDragon}, {creature::redDragon,creature::bloodDragon}
};
constexpr int specialties[3][4] = {
    {skill::archery,skill::offence,skill::armorer,skill::firstAid},
    {skill::logistics,skill::navigation,skill::eagleEye,skill::estates},
    {skill::mysticism,skill::intelligence,skill::sorcery,skill::resistance}
};
constexpr int spells[] = {15,16,17,20,21,23,22,18,19,26,25};

void choose(const Book& game, const Rebirth& e, RebirthResult& r)
{
    r.spell = r.second = r.upgrade = -1;
    // The four choices are carried into the next campaign map. Recheck
    // them against that map's banned list before accepting a specialty.
    auto pick = [&](int slot, int maximum) {
        int value = e.again ? e.draws[slot] : game.roll(0,maximum);
        if (value < 0 || value > maximum) {
            r.retry = 1;
            return 0;
        }
        r.draws[slot] = value;
        return value;
    };
    if (e.fallback) {
        r.path = 0;
        r.ability = Supply;
        r.subject = resource::gold;
        r.draws[0] = 2;
        r.draws[1] = 1;
        r.draws[3] = r.subject;
        r.primary[0] = r.primary[1] = 1;
        r.primary[2] = r.primary[3] = 2;
        return;
    }
    const bool necropolis = e.profession/2 == 4;
    r.path = pick(0,2) == 2 ? 0 : e.profession%2*2-1;
    if (!e.again) {
        for (int i=0; i<2; ++i) r.primary[i] = game.roll(1,2)-r.path;
        for (int i=2; i<4; ++i) r.primary[i] = game.roll(2,3)+r.path;
    }
    bool alternate = pick(1,1);
    bool special = pick(2,1);
    if (!alternate) {
        r.ability = Skill;
        int id = specialties[r.path+1][pick(3,3)];
        if (id == skill::firstAid && necropolis) id = skill::necromancy;
        if (id == skill::navigation && e.land) id = skill::logistics;
        r.subject = id;
        if (e.banned[id]) r.retry = 1;
    } else if (r.path < 0) {
        r.ability = Creature;
        int slot = pick(3,7);
        r.subject = slot == 7 ? int(creature::ballista) : e.units[slot];
        if (r.subject < 0) r.retry = 1;
        if (special)
            for (const auto& pair : promotions)
                if (r.subject == pair.from && (e.expanded || pair.to < creature::catapult)) {
                    r.ability = Upgrade;
                    r.second = r.subject+1;
                    r.upgrade = pair.to;
                    break;
                }
    } else if (!r.path) {
        r.ability = Supply;
        r.subject = pick(3,6);
    } else {
        r.ability = Spell;
        const int index = pick(3,10);
        if (special && index >= 7) {
            r.subject = index-7;
        } else {
            r.subject = r.spell = index == 10 && necropolis ? 24 : spells[index];
            if (e.unavailable[r.spell]) r.retry = 1;
        }
    }
}

void lessons(const Book& game, const RebornSkills& e, RebornSkillsResult& r)
{
    if (e.ability == Skill) {
        r.skill[0] = e.subject;
        r.mastery = 2;
        return;
    }
    r.mastery = 1;
    int first = skill::estates;
    if (e.ability == Spell) {
        first = (e.school & 4) ? skill::waterMagic : (e.school & 8) ? skill::earthMagic :
                (e.school & 2) ? skill::fireMagic : (e.school & 1) ? skill::airMagic : skill::diplomacy;
    } else if (e.ability != Supply)
        first = (e.flags & 4) ? skill::archery : (e.flags & 2) ? skill::tactics : skill::offence;
    if (!e.banned[first]) r.skill[0] = first;
    static constexpr int extras[3][7] = {
        {skill::leadership,skill::luck,skill::ballistics,skill::artillery,skill::armorer,skill::firstAid,-1},
        {skill::pathfinding,skill::logistics,skill::scouting,skill::diplomacy,skill::eagleEye,skill::scholar,skill::learning},
        {skill::wisdom,skill::mysticism,skill::intelligence,skill::sorcery,skill::resistance,-1,-1}
    };
    int choices[7], count = 0;
    for (int id : extras[e.path+1]) {
        if (id < 0) break;
        if (e.profession/2 == 4 && (id == skill::leadership || id == skill::wisdom)) id = skill::necromancy;
        if (!e.banned[id] && id != r.skill[0]) choices[count++] = id;
    }
    if (count) r.skill[r.skill[0] >= 0] = choices[game.roll(0,count-1)];
}

constexpr const char* curses[] = {
    "halves Attack", "halves Defense", "forces minimum damage", "halves Speed"
};

const char* owner(const Book& game)
{
    return game.has("mortal_heroes") ? "mortal_heroes" : "bounty_hunting";
}

int spellDamage(const Book& game, int base, int level)
{
    return game.measure(owner(game),Metric::Power,base,0,std::max(0,level));
}

void describe(const Book& game, const RebornText& e, RebornTextResult& r)
{
    string title = e.names[0], detail;
    switch (e.ability) {
    case Skill: detail = "Starts with Advanced "+title+" and specializes in this skill."; break;
    case Creature: detail = "Improves the fighting ability of "+title+" as the hero levels up."; break;
    case Supply: detail = "Provides "+(e.subject == resource::gold ? string("350 ") : string("1 "))+title+" per day."; break;
    case Upgrade:
        title = e.names[2];
        detail = string("Can train ")+e.names[0]+" and "+e.names[1]+" into "+title+".";
        break;
    case Spell:
        if (unsigned(e.subject) < 4) {
            title = "Aura of Curse";
            detail = string("The aura ")+curses[e.subject]+" for both armies.";
        } else detail = "Adds "+to_string(spellDamage(game,100,1)-100)+"% damage per hero level to "+title+".";
        break;
    }
    label(r.title,title);
    label(r.text,"{"+title+"}\n\n"+detail+"\n\n{Reborn hero}");
}

void announce(const Book&, const AuraNotice& e, AuraNoticeResult& r)
{
    if (unsigned(e.aura) < 4)
        label(r.text,string(e.hero)+"'s curse "+curses[e.aura]+" for both armies.");
}

void aura(const Book&, const BattleTraits& e, BattleTraitsResult& r)
{
    if (e.unit == creature::arrowTowers) return;
    switch (e.aura) {
    case 0: if (r.attack > 0) r.attack /= 2; break;
    case 1: if (r.defense > 0) r.defense /= 2; break;
    case 2: r.high = r.low; break;
    case 3: if (r.speed >= 2) r.speed /= 2; break;
    }
}

void amplify(const Book& game, const DamageContext& hit, int& damage)
{
    const auto& mage = hit.caster;
    if (!hit.step && damage > 0 && mage.hero >= 0 && mage.reborn &&
        hit.spell >= 4 && hit.spell == mage.spellSpecialty)
        damage = spellDamage(game,damage,mage.level);
}

void damage(const Book& game, const BattleDamage& e, BattleDamageResult& r) { amplify(game,e.hit,r.damage); }
void estimate(const Book& game, const BattleEstimate& e, BattleEstimateResult& r) { amplify(game,e.hit,r.damage); }
}

namespace outlaws {
void board(const Book&, const BountyBoard& e, BountyBoardResult& r)
{
    r.slots = std::clamp(e.tiles/5000+1,1,8);
}

void recruit(const Book& game, const Bounty& e, BountyResult& r)
{
    if (e.day < 8 || e.day < e.nextDay || game.roll(1,4) != 1) return;
    r.spawn = 1;
    const int week = (e.day-1)/7+1;
    r.reward = game.measure("bounty_hunting",Metric::Reward,0,week,0,1);
    r.experience = int(std::min<int64_t>(INT_MAX,e.day*300LL));
    r.equipment = std::min(64,(e.day-1)/28+1);
    r.patrol = 10;
    const int cooldown = game.measure("bounty_hunting",Metric::Duration,0,0,0,1);
    r.nextDay = std::min(e.day,INT_MAX-cooldown)+cooldown;
    r.grant = {30,15,30,15,15,15,30000};
}

void kit(const Book&, const RogueKit& e, RogueKitResult& r)
{
    r.book = e.knowledge > 3;
    r.learns = e.book || r.book || (e.specialty == succession::Spell && unsigned(e.subject) < 70);
    if (r.learns) {
        r.spells = std::clamp(e.knowledge/3+1,1,70);
        r.maxLevel = std::clamp(std::min(e.knowledge,e.wisdom+2),2,5);
    }
}

void gift(const Book& game, const RogueGift&, RogueGiftResult& r)
{
    r.rarity = 2*game.roll(1,2);
}

void army(const Book& game, const RogueArmy& e, RogueArmyResult& r)
{
    // Five tiers from each of the eight original factions, the Conflux
    // and a band of wandering troops. Skip unused elemental slots.
    constexpr int special[2][10] = {
        {112,113,114,115,116,117,118,119,123,127},
        {137,138,139,140,141,142,143,144,125,129}
    };
    int64_t budget = int64_t(e.day)*1300;
    for (int i=0; i<4; ++i) {
        const int group = game.roll(0,9), slot = game.roll(0,9);
        int id = group < 8 ? group*14+slot : special[group-8][slot];
        if (e.fight[id] <= 0) id = creature::rogue;
        int value = std::max(1,e.fight[id]);
        r.units[i] = id;
        r.counts[i] = int(std::clamp<int64_t>(budget/(4-i)/value,1,1000000));
        budget -= int64_t(r.counts[i])*value;
    }
}

void provision(const Book& game, const RogueDay& e, RogueDayResult& r)
{
    if (!e.phase) {
        r.grant = {2,1,2,1,1,1,1000};
        r.experience = 300;
    } else {
        for (int i=0; i<7; ++i) {
            if (e.tier[i] < 0) continue;
            const int recruits = game.measure("bounty_hunting",Metric::Growth,0,0,e.tier[i]+1,0,1000000);
            r.increase[i] = game.roll(0,recruits);
        }
    }
}

void news(const Book&, const BountyNews& e, BountyNewsResult& r)
{
    label(r.close,"Close");
    if (e.kind == 0) {
        label(r.lines[0],"Wanted");
        label(r.lines[1],e.hero);
        label(r.lines[2],"Bounty");
        label(r.lines[3],to_string(e.reward)+" gold");
    } else if (e.kind == 1) {
        label(r.lines[0],"The outlaws have taken a town.");
        label(r.lines[1],"They now rule a kingdom of their own.");
    } else label(r.message,"The last outlaw bands have disbanded.");
}

void claim(const Book&, const BattleReward& e, BattleRewardResult& r)
{
    if (e.stage != FinalRewards || !e.finishHeroes || e.winner < 0 || e.loser < 0 || e.bounty <= 0)
        return;
    const bool captive = e.defeated && !e.retreated && !e.surrendered && e.canHire && e.room;
    r.claim = 1;
    if (!e.human && captive && (e.loserLevel > e.level || e.loserLevel >= 15)) {
        r.hire = 1;
        return;
    }
    r.payment.change[resource::gold] = std::min(e.bounty,roomForGold(e.wallet));
    if (!e.interactive) return;
    r.offer = captive ? 2 : 3;
    label(r.title,"Bounty earned");
    label(r.prompt,captive ? "Recruit this outlaw leader or collect the reward in gold?" :
                            "The outlaw band has been dispersed. Collect the reward in gold.");
    label(r.hints[0],"Outlaw leader");
    label(r.hints[1],"Gold reward");
    label(r.hints[2],"Recruit the captive");
    label(r.hints[3],"Take the gold");
}
}

void raidTown(const Book& game, const Raid& e, RaidResult& r)
{
    if (e.day <= 28 || e.day%7 != 1) return;
    const bool scaled = e.human || e.neutral;
    r.chance = game.measure("hidden_enemies",Metric::Chance,scaled ? 500 : 1000,
                            scaled ? e.difficulty : 0,e.fort)/100;
    if (e.roll >= r.chance) return;
    r.invade = 1;
    r.days = 127;
    r.resources = {30,10,30,10,10,10,30000};
    r.experience = game.measure("hidden_enemies",Metric::Reward,0,e.day,0,0,1000000);
    r.spells = 4;
    r.maxLevel = 3;
    r.equipment = 1;
    r.weeks = (e.day-1)/7+1;
    r.tier = std::min(6,r.weeks);
}

void muster(const Book& game, const RaiderArmy& e, RaiderArmyResult& r)
{
    for (int i=0; i<=e.tier && i<7; ++i) {
        bool elite = game.roll(0,1);
        r.creatures[i] = elite ? e.upgrades[i] : e.base[i];
        int growth = elite ? e.upgradeGrowth[i] : e.growth[i];
        int count = game.measure("hidden_enemies",Metric::Growth,std::max(0,growth),e.weeks,0,0,1000000);
        r.counts[i] = game.roll(0,count);
    }
    if (std::none_of(std::begin(r.counts),std::end(r.counts),[](int n){ return n>0; }))
        r.counts[0] = 1;
}

namespace karma {
void prepare(const Book& game, const BattlePrepare& e, BattlePrepareResult& r)
{
    if (e.stage != PrepareEncounter || e.attacker < 0) return;
    r.setEncounter = 1;
    r.counter = std::max(1,e.encounter.counter);
    r.roll = game.roll(0,9);
    if (!r.roll) return;
    if (r.counter < INT_MAX) ++r.counter;
    if (e.encounter.human) r.seed = game.roll(1,1000000000);
}

// A rematch gets the same wave, including the unit picks. The current
// battlefield still decides which of its intended landings are possible.
class Wave {
    const BattleDeploy& board;
    BattleArrivals& plan;
    std::minstd_rand rng;
    bool taken[187]{};
    int room = 0, used = 0;
    bool open(int hex) const
    {
        return hex > 0 && hex < 186 && hex%17 != 0 && hex%17 != 16 &&
               !board.blocked[hex] && !taken[hex];
    }
public:
    Wave(const BattleDeploy& field, BattleArrivals& out)
        : board(field), plan(out), rng(field.encounter.seed)
    {
        for (int i=21; i<41; ++i) room += field.vacant[i] != 0;
    }
    int pick(int count) { return std::uniform_int_distribution<int>(0,count-1)(rng); }

    void add(int unit, int64_t count, int start)
    {
        if (!room || unsigned(unit) >= 197 || !board.footprint[unit]) return;
        // A wide defender's front cell is immediately left of its anchor.
        int offset = board.footprint[unit] == 2 ? -1 : 0;
        int available[8], n = 0;
        for (int i=start; i<start+8; ++i)
            if (open(i) && open(i+offset)) available[n++] = i;
        if (!n) return;
        int hex = available[pick(n)];
        taken[hex] = taken[hex+offset] = true;
        --room;
        plan.stacks[used++] = {unit,int(std::min<int64_t>(1000000,count)),hex,0};
    }

    int neutral(int level)
    {
        using namespace creature;
        static constexpr int bands[][4] = {
            {peasant,pixie}, {sprite,halfling}, {airElemental,boar,rogue},
            {stormElemental,ghost,ghost}, {waterElemental,mummy,nomad},
            {iceElemental,airMessenger,sylvanCentaur}, {fireElemental,fireMessenger,sharpshooter},
            {energyElemental,earthMessenger,waterMessenger}, {earthElemental,arcticSharpshooter,werewolf},
            {magmaElemental,lavaSharpshooter,troll}, {psychicElemental,warZealot,sorceress},
            {magicElemental,nightmare,enchanter,hellSteed}, {firebird,gorynych}, {phoenix,gorynych}
        };
        int units[16], n = 0;
        if (level < 14) {
            for (int unit : bands[level])
                if (unit && board.footprint[unit]) units[n++] = unit;
        } else {
            if (pick(2))
                for (int unit=supremeArchangel; unit<=sacredPhoenix; ++unit)
                    if (board.footprint[unit]) units[n++] = unit;
            if (!n) {
                for (int unit=azureDragon; unit<=rustDragon; ++unit)
                    if (board.footprint[unit]) units[n++] = unit;
                if (board.footprint[dracolich]) units[n++] = dracolich;
            }
        }
        return n ? units[pick(n)] : -1;
    }
};

const char* variant(const Book& game)
{
    return game.has("tougher_karma") ? "tougher_karma" : "karmic_battles";
}

void deploy(const Book& game, const BattleDeploy& e, BattleDeployResult& r)
{
    const auto& encounter = e.encounter;
    if (e.stage != DeployWave || !encounter.human || !encounter.roll || encounter.counter <= 0) return;
    Wave wave(e,r.arrivals);
    int level = encounter.counter/10;
    int64_t troops = encounter.counter;
    if (game.has("tougher_karma"))
        troops = game.measure("tougher_karma",Metric::Growth,encounter.counter,0,0,1,1000000);
    if (encounter.roll >= 8) {
        const int unit = wave.neutral(level);
        wave.add(unit,troops,73);
        wave.add(unit,troops,107);
        return;
    }
    const int groups = encounter.roll > 5 ? 1 : encounter.roll > 3 ? 3 : 6;
    int start = groups == 1 ? 91 : groups == 3 ? 39 : 5;
    troops *= groups == 1 ? 4 : groups == 3 ? 2 : 1;
    level = std::min(level,13);
    int dwelling = level/2+(level >= 7 ? 7 : 0);
    int units[6];
    for (int i=0; i<groups; ++i) units[i] = e.roster[wave.pick(8)*14+dwelling];
    for (int i=0; i<groups; ++i) wave.add(units[i],troops,start+i*34);
}

void settle(const Book& game, const BattleReward& e, BattleRewardResult& r)
{
    if (e.stage == FieldDefeat && e.attacker >= 0) {
        r.setCounter = 1;
        r.counter = 1;
    } else if (e.stage == FieldAdventure && !e.encounter.human && e.winner == e.attacker &&
               e.attacker >= 0 && e.encounter.counter > 0 && e.encounter.roll) {
        // Computer fights omit the extra stacks. Credit them once on victory.
        const int rank = e.encounter.counter/10+1;
        r.field.amount = game.measure(variant(game),Metric::Reward,0,rank);
        if (r.field.amount) r.field.kind = GainExperience;
    }
}
}

namespace guild {
void roster(const Book& game, const Contracts& e, ContractsResult& r)
{
    using namespace creature;
    int pool[197], n = 0;
    for (int id=0; id<197; ++id) {
        if (!e.units[id] || (id >= catapult && id <= arrowTowers) ||
            (id >= emissaryOfWar && id <= emissaryOfLore) ||
            (id >= paladinA && id <= astralSpiritD) ||
            id == notUsed1 || id == notUsed2 || id == notUsed3 || id == notUsed4) continue;
        pool[n++] = id;
    }
    for (int& unit : r.offers) {
        if (!n) { unit = -1; continue; }
        int index = game.roll(0,n-1);
        unit = pool[index];
        pool[index] = pool[--n];
    }
}

void quote(const Book& game, const Freelancers& e, FreelancersResult& r)
{
    r.count = game.measure("freelancers",Metric::Growth,0,e.day,e.tier+1,1,4095);
    r.cost = int(std::clamp<int64_t>(int64_t(e.price)*r.count/25,1,INT_MAX-100000));
    label(r.line,to_string(r.count)+" "+(r.count == 1 ? e.one : e.many)+" ("+to_string(r.cost)+" gold)");
}

void talk(const Book&, const HirerTalk& e, HirerTalkResult& r)
{
    enum Topic { Guild, Busy, NoEnemy, Nobody, Offers, Leave, TooPoor, Confirm, Thanks, Whom,
                 Still, Refund, WhichHero, UnknownHero, HeroAway, OwnSelf, OwnHero, HuntHero,
                 WhichPlayer, HuntPlayer, Words, Betrayed };
    switch (e.topic) {
    case Guild:
        label(r.text,"What business brings you to the Freelancers' Guild?");
        label(r.names[0],"Sell troops");
        label(r.details[0],"Trade your troops for resources.");
        label(r.names[1],"Hire a company");
        label(r.details[1],"Send a company after a visible enemy hero or a hostile kingdom.");
        break;
    case Busy: label(r.text,"The guild cannot muster a company here today."); break;
    case NoEnemy: label(r.text,"The guild has no enemy to hunt."); break;
    case Nobody: label(r.text,"All companies have been hired. Try again on Monday."); break;
    case Offers:
        label(r.text,"Which company do you want to hire?");
        label(r.names[0],"Leave");
        break;
    case Leave: label(r.text,"The guild will be here if you change your mind."); break;
    case TooPoor: label(r.text,"You lack the gold to hire that company."); break;
    case Confirm: label(r.text,"Reserve these troops for the hunt? You pay when they depart."); break;
    case Thanks: label(r.text,"The company has left the guild."); break;
    case Whom:
        label(r.text,"Who should the company hunt? If the target disappears, the company may turn on you.");
        label(r.names[0],"An enemy hero");
        label(r.details[0],"Hunt a visible enemy hero, then pursue the rest of that kingdom.");
        label(r.names[1],"A kingdom");
        label(r.details[1],"Hunt the nearest hero of a hostile kingdom.");
        break;
    case Still: label(r.text,"Choose another target?"); break;
    case Refund: label(r.text,"The contract is cancelled. Your gold and the company remain available."); break;
    case WhichHero: label(r.text,"Choose a visible enemy hero."); break;
    case UnknownHero: case HeroAway: case OwnSelf: case OwnHero:
        label(r.text,"No eligible target is in sight.");
        break;
    case HuntHero: label(r.text,string("The company will hunt ")+e.name+"."); break;
    case WhichPlayer: label(r.text,"Choose a hostile kingdom."); break;
    case HuntPlayer: label(r.text,string("The company will hunt the heroes of ")+e.name+"."); break;
    case Words:
        label(r.names[0],"Battle cry (optional)");
        label(r.text,"What should the company tell its prey?");
        break;
    case Betrayed: label(r.text,"The company recognizes its employer's colors and disbands."); break;
    }
}
}

namespace spies {
enum Task { None, Post, Guard, Recall, Report, Steal, CopySpell, Garrison, Dwelling, Sabotage };
enum Step { Dispatch = 1, Infiltrate, Protect, Mission, Theft, Scroll, RaidDwelling };
enum Stage { Open, Answer, Authorize, Resolve, Survey };
constexpr const char* goods[] = {"Wood","Mercury","Ore","Sulfur","Crystal","Gems","Gold","Mithril"};

void train(const Book&, const HeroLevel& e, HeroLevelResult& r)
{
    if (e.phase == LevelEnter && e.ranks[skill::scouting] > 0 && !e.trained) r.action = RecruitSpy;
}

void orders(const Book&, const HeroCommand& e, HeroCommandResult& r)
{
    if (!e.view && !e.control && !e.part && !e.phase && e.down && !e.right &&
        !e.alt && !e.ctrl && !e.shift && e.skill == skill::scouting && e.mastery &&
        e.held < 0 && e.owner >= 0 && e.owner == e.viewer)
        r.action = AssignSpy;
}

int travel(const Book& game)
{
    return game.measure("espionage",Metric::Duration,0,0,0,1);
}

int remaining(const Book& game, const HeroAssignment& e)
{
    const int days = e.guarding ? 1 : travel(game);
    return std::max(0,days-std::max(0,e.elapsed));
}

bool allowed(const Book& game, const HeroAssignment& e, int job)
{
    if (!e.trained || !e.scouting || e.city < 0) return false;
    if (e.waiting)
        return job == Guard ? e.home && e.scouting >= 3 && !e.occupied :
               job == Post && !e.home && e.revealed;
    if (remaining(game,e)) return false;
    if (job == Recall) return true;
    if (e.guarding || e.home) return false;
    switch (job) {
    case Report: return true;
    case Steal: case CopySpell: return !e.neutral;
    case Sabotage: return e.scouting >= 2;
    case Garrison: case Dwelling: return e.scouting >= 3;
    default: return false;
    }
}

void notice(HeroAssignmentResult& r, const string& text)
{
    r.box.kind = BoxMessage;
    label(r.box.text,text);
}

void input(HeroAssignmentResult& r, Step next, const char* prompt, const char* title)
{
    r.step = next;
    r.box.kind = BoxLine;
    r.box.cancel = 1;
    label(r.box.text,prompt);
    label(r.box.title,title);
}

void menu(HeroAssignmentResult& r, Step next, const string& question)
{
    r.step = next;
    r.box.kind = BoxRadio;
    label(r.box.text,question);
}

void row(HeroAssignmentResult& r, int key, const string& text)
{
    int slot = r.box.count++;
    r.keys[slot] = key;
    label(r.box.rows[slot],text);
}

void open(const Book& game, const HeroAssignment& e, HeroAssignmentResult& r)
{
    if (!e.trained) {
        notice(r,"Gain a level with Scouting to train a new spy.");
    } else if (e.waiting) {
        menu(r,Dispatch,"Where should your spy serve?");
        row(r,Post,"Infiltrate a discovered town");
        if (e.scouting >= 3) row(r,Guard,"Protect one of your towns");
    } else if (remaining(game,e)) {
        notice(r,"Your spy will reach "+string(e.name)+" in "+to_string(remaining(game,e))+" day(s).");
    } else if (e.home && !e.guarding) {
        r.task = Recall;
        notice(r,string(e.name)+" is now friendly. Your spy is ready for new orders.");
    } else {
        menu(r,Mission,"{"+string(e.name)+"}\n"+to_string(e.success)+" successful operations");
        row(r,Recall,"Withdraw spy");
        if (allowed(game,e,Report)) row(r,Report,"Request a status report");
        if (allowed(game,e,Steal)) row(r,Steal,"Steal resources or copy a spell");
        if (allowed(game,e,Sabotage)) row(r,Sabotage,"Sabotage a building");
        if (allowed(game,e,Garrison)) row(r,Garrison,"Attack garrison troops");
        if (allowed(game,e,Dwelling)) row(r,Dwelling,"Attack a dwelling");
    }
}

void answer(const Book& game, const HeroAssignment& e, HeroAssignmentResult& r)
{
    switch (e.step) {
    case Dispatch:
        if (e.reply == Guard) input(r,Protect,"Which of your towns needs a counter-spy?","Town name");
        if (e.reply == Post) input(r,Infiltrate,"Name a discovered enemy or neutral town.","Town name");
        break;
    case Protect: case Infiltrate: {
        const int job = e.step == Protect ? Guard : Post;
        if (!allowed(game,e,job)) {
            notice(r,job == Guard ? "Choose one of your towns without a counter-spy." :
                                   "Your spy cannot infiltrate that town.");
            break;
        }
        r.task = job;
        const int days = job == Guard ? 1 : travel(game);
        notice(r,"Your spy will reach "+string(e.name)+(days == 1 ? " tomorrow." : " in "+to_string(days)+" days."));
        break;
    }
    case Mission:
        if (!allowed(game,e,e.reply)) break;
        if (e.reply == Steal) {
            menu(r,Theft,"What should your spy bring back?");
            for (int i=0; i<8; ++i) row(r,i+1,goods[i]);
            row(r,9,"A spell scroll");
        } else if (e.reply == Dwelling) {
            menu(r,RaidDwelling,"Choose a dwelling to raid.");
            for (int i=1; i<=7; ++i) row(r,i,"Level "+to_string(i));
        } else {
            r.task = e.reply;
            if (r.task == Recall) notice(r,"Your spy has left "+string(e.name)+".");
        }
        break;
    case Theft:
        if (e.reply == 9) input(r,Scroll,"Which spell should your spy copy?","Spell name");
        else if (e.reply >= 1 && e.reply <= 8) { r.task = Steal; r.index = e.reply-1; }
        break;
    case Scroll:
        if (e.spell < 0) notice(r,"Unknown spell name.");
        else if (!e.scrollSpace) notice(r,"Make room for a scroll first.");
        else { r.task = CopySpell; r.index = e.spell; }
        break;
    case RaidDwelling:
        if (e.reply >= 1 && e.reply <= 7) { r.task = Dwelling; r.index = e.reply-1; }
        break;
    }
}

// A spy chooses an operation without seeing anything in the other town.
// From this point on the order is committed and only the receipt is public.
int spellLevel(int spell)
{
    static constexpr int levels[70] = {
        1,2,2,1,2,1,5,4,5,4, 2,3,3,3,3,1,2,2,5,4,
        3,3,4,4,2,3,4,1,3,4, 2,1,1,3,3,1,5,1,4,3,
        4,1,1,1,2,2,1,2,4,3, 4,2,3,1,1,4,4,0,4,4,
        3,3,2,3,2,4,5,5,5,5
    };
    return unsigned(spell) < std::size(levels) ? levels[spell] : 0;
}

bool vulnerable(const TownTarget& t, int id)
{
    if (!t.built[id]) return false;
    // Leave forts, taverns, the village hall and Grail intact. Strip
    // only the top of a chain of guilds, halls or upgraded dwellings.
    if (id < 5) return id == 4 || !t.built[id+1];
    if (id == 5 || (id >= 7 && id <= 10) || id == 20 || (id >= 26 && id < 30)) return false;
    if (id == 11 || id == 12 || id == 14 || id == 18 || id == 24) return !t.built[id+1];
    if (id >= 30 && id < 37) return !t.built[id+7];
    return true;
}

void resolve(const Book& game, const HeroAssignment& e, HeroAssignmentResult& r)
{
    const TownTarget& t = e.target;
    TownOutcome& o = r.outcome;
    o.success = t.success;
    o.slot = o.demolish = -1;
    o.attempts = std::min(1000000,t.attempts+(e.task != Report));
    int score = 5*t.fort + 30*t.guard - 10*(t.affiliation == t.town)
              + 16*std::max(0,o.attempts-1) - 2*std::min(t.success,1000000);
    for (int i=0; i<5; ++i) score += game.roll(1,21);
    o.exposure = std::clamp(score,1,100);
    const int level = spellLevel(t.spell);
    const int threshold = e.task == Report ? 95 : e.task == CopySpell ? 90-10*level : 90;
    if (o.exposure > threshold) {
        o.lost = 1;
        o.attempts = 0;
        notice(r,"Your spy was exposed and lost. Gain another level to recruit a replacement.");
        return;
    }
    switch (e.task) {
    case Report:
        o.resources = o.exposure <= 80;
        return;
    case Steal: {
        int64_t bonus = int64_t(t.success)*(t.index == resource::gold ? 100 : 1);
        o.amount = int(std::min<int64_t>(t.available,(t.available/10+bonus)/2));
        if (!o.amount) { notice(r,"The spy could not steal anything unnoticed."); return; }
        notice(r,"Your spy stole "+to_string(o.amount)+" "+goods[t.index]+".");
        r.box.pictures[0] = {t.index,o.amount};
        break;
    }
    case CopySpell:
        if (!level) { notice(r,"The spy could not obtain the requested spell."); return; }
        notice(r,"Your spy sends a scroll of "+game.name(thingSpell,t.spell)+".");
        r.box.pictures[0] = {8,item::spellScroll};
        r.box.pictures[1] = {9,t.spell};
        break;
    case Garrison: {
        o.slot = game.roll(0,6);
        int count = t.counts[o.slot], rank = t.tiers[o.slot];
        if (count > 1 && rank > 0)
            o.amount = game.measure("espionage",Metric::Power,0,t.success,rank,0,count-1);
        o.left = count-o.amount;
        if (!o.amount) { notice(r,"Your spy found no safe opportunity in the garrison."); return; }
        notice(r,"The spy killed "+to_string(o.amount)+" troops in the garrison.");
        r.box.pictures[0] = {21,t.units[o.slot]};
        break;
    }
    case Dwelling:
        o.amount = game.measure("espionage",Metric::Growth,0,t.success,t.index+1,0,t.available);
        if (!o.amount) { notice(r,"The dwelling raid failed."); return; }
        notice(r,"The spy eliminated "+to_string(o.amount)+" recruits in the level "+to_string(t.index+1)+" dwelling.");
        break;
    case Sabotage: {
        int targets[44], n = 0;
        if (o.exposure <= 60)
            for (int i=0; i<44; ++i)
                if (vulnerable(t,i)) targets[n++] = i;
        if (!n) { notice(r,"Your spy escaped without damaging any buildings."); return; }
        o.demolish = targets[game.roll(0,n-1)];
        notice(r,"Your spy sabotaged a building in "+string(e.name)+".");
        r.box.pictures[0] = {22+t.town,o.demolish};
        break;
    }
    default: return;
    }
    if (o.success < INT_MAX) ++o.success;
}

template<size_t N, size_t Width>
string list(const char (&items)[N][Width])
{
    string text;
    for (const auto& name : items)
        if (name[0]) {
            if (!text.empty()) text += ", ";
            text += name;
        }
    return text.empty() ? "None" : text;
}

void report(const HeroAssignment& e, HeroAssignmentResult& r)
{
    const auto& p = e.survey;
    const int* v = p.values;
    string text;
    switch (p.kind) {
    case 1:
        if (!p.revealed) text = "Your spy could not inspect the treasury.";
        else {
            text = "{Treasury}";
            for (int i=0; i<8; ++i) text += "\n"+to_string(v[i])+" "+goods[i];
        }
        break;
    case 2:
        if (p.building == 20 || (p.building >= 27 && p.building <= 29)) return;
        text = "Completed in "+string(e.name);
        r.box.pictures[0] = {22+e.town,p.building};
        break;
    case 3:
        text = "{Mage Guild}";
        for (int i=0; i<p.guild && i<5; ++i) {
            text += "\nLevel "+to_string(i+1);
            for (int slot=0; slot<5-i+p.library; ++slot) {
                const char* spell = p.spells[i*6+slot];
                text += slot ? ", " : " - ";
                text += *spell ? spell : "None";
            }
        }
        break;
    case 4: case 5:
        text = string(p.kind == 4 ? "{Garrison hero} " : "{Visiting hero} ")+p.name+
            ", level "+to_string(v[0])+"\nAttack "+to_string(v[1])+", Defense "+to_string(v[2])+
            ", Power "+to_string(v[3])+", Knowledge "+to_string(v[4]);
        label(r.follow[0],"{Secondary skills}\n"+list(p.skills));
        label(r.follow[1],"{Equipped artifacts}\n"+list(p.items));
        break;
    default: return;
    }
    notice(r,text);
}

void assignment(const Book& game, const HeroAssignment& e, HeroAssignmentResult& r)
{
    switch (e.stage) {
    case Open: open(game,e,r); break;
    case Answer: answer(game,e,r); break;
    case Authorize: r.accept = allowed(game,e,e.task); break;
    case Resolve: resolve(game,e,r); break;
    case Survey: report(e,r); break;
    }
    if (r.box.kind == BoxRadio) {
        r.box.start = r.box.count;
        row(r,0,"Cancel");
    }
}
}

namespace patrol {
enum Icon { MixedGoods = 7, Artifact = 8, Experience = 17, Troop = 21, Attack = 31, Mana = 35 };

void scatter(const Book&, const MapScan& e, MapScanResult& r)
{
    if (e.stage == SiteStageScatter) r.scatter = std::min(1000000,e.squares/36);
}

int measure(int resource)
{
    return resource == 6 ? 200 : resource == 0 || resource == 2 ? 2 : 1;
}

// Commit the hidden terms at placement. The host chooses real artifacts
// from the map's pool, then supplies the selected item on the second pass.
void seed(const Book& game, const MapSite& e, MapSiteResult& r)
{
    if (e.stage != SiteStageScatter) return;
    const auto draw = [&](int lo, int hi) { return game.roll(lo,hi); };
    int kind = e.artifact < 0 ? draw(HiddenStash,HiddenAssassins) : HiddenMerchant;
    if (kind == HiddenMerchant && e.artifact < 0) {
        r.action = SiteActionArtifact;
        r.quality = SiteQualityCommon;
        return;
    }
    auto& site = r.site;
    r.action = SiteActionEncounter;
    site.kind = kind;
    site.unit = site.other = -1;
    switch (kind) {
    case HiddenStash:
        site.resource = draw(0,6);
        site.quantity = draw(5,13);
        site.unit = draw(0,7)*14 + site.quantity-5;
        site.subtype = draw(15,25);
        site.quantity *= measure(site.resource);
        break;
    case HiddenMerchant:
        site.subtype = e.artifact;
        site.resource = draw(0,6);
        site.quantity = e.rarity*(site.resource == 6 ? 1000 : 2*measure(site.resource));
        break;
    case HiddenInstructor:
        site.subtype = draw(0,3);
        site.variant = draw(0,4);
        site.quantity = draw(0,1);
        break;
    case HiddenMentor:
        site.subtype = draw(0,3);
        site.variant = draw(1,3);
        site.resource = draw(0,6);
        site.quantity = site.variant*5*measure(site.resource);
        break;
    case HiddenGhost:
        site.quantity = draw(1,5);
        break;
    case HiddenNecromancer:
        site.subtype = draw(0,3);
        site.quantity = draw(1,3);
        site.variant = draw(0,2);
        break;
    case HiddenHoarder:
        site.quantity = draw(75,125);
        break;
    case HiddenConflict: {
        int faction = draw(0,8);
        int enemy = (faction+3+draw(0,3))%9;
        int tier = draw(0,6);
        site.unit = e.troops[faction*14+tier+7*draw(0,1)];
        int rank = std::min(6,tier+1+draw(0,2));
        site.other = e.troops[enemy*14+rank+7*draw(0,1)];
        if (site.unit < 0 || site.other < 0) { r.action = SiteActionNone; return; }
        site.quantity = draw(4,12);
        break;
    }
    case HiddenAssassins:
        site.subtype = std::clamp(e.day,1,999970)+draw(10,30);
        site.quantity = draw(50,100)*site.subtype/500*500;
        site.resource = resource::gold;
        break;
    }
}

int range(const Book& game, int rank)
{
    return game.measure("night_patrols",Metric::Limit,5,rank,0,1,25);
}

void search(const Book& game, const Turn& e, TurnResult& r)
{
    if (e.phase != TurnPhaseReady || e.day <= 1 || unsigned(e.player) >= 8 || !e.players[e.player].alive)
        return;
    if (e.subject == TurnSubjectSummary) {
        if (!e.step) { r.scatter = 1; r.step = 1; }
        else if (e.step == 1 && e.reply == 1) r.walk = WalkRoster;
        return;
    }
    if (e.subject != TurnSubjectHero || e.step) return;
    bool scope = false, glass = false;
    for (int id : e.hero.inventory.body) {
        scope |= id == item::speculum;
        glass |= id == item::spyglass;
    }
    // Each skill rank or instrument adds four squares to the search.
    // 22 18 10 14 23
    // 17  6  2  7 19
    // 13  5  @  3 11
    // 21  9  4  8 15
    // 25 16 12 20 24
    static constexpr int path[][2] = {
        {0,0},{0,-1},{1,0},{0,1},{-1,0},{-1,-1},{1,-1},{1,1},{-1,1},
        {0,-2},{2,0},{0,2},{-2,0},{1,-2},{2,1},{-1,2},{-2,-1},
        {-1,-2},{2,-1},{1,2},{-2,1},{-2,-2},{2,-2},{2,2},{-2,2}
    };
    r.search.count = range(game,std::clamp(e.hero.skills[skill::scouting],0,3)+scope+glass);
    for (int i=0; i<r.search.count; ++i) {
        r.search.dx[i] = path[i][0];
        r.search.dy[i] = path[i][1];
    }
}

void describe(const Book& game, const Description& e, DescriptionResult& r)
{
    if (e.kind != 1 || (e.id != item::speculum && e.id != item::spyglass)) return;
    const int extra = range(game,1)-range(game,0);
    if (extra > 0) label(r.text,string(r.text)+" Night patrols search "+to_string(extra)+" extra squares.");
}

int64_t strength(const Company& t)
{
    return int64_t(t.count)*std::max(0,t.fight);
}

int64_t power(const SearchParty& party)
{
    int64_t sum = 0;
    for (const auto& t : party.troops) {
        if (t.unit < 0 || t.count <= 0) continue;
        sum += std::min<int64_t>(INT64_MAX-sum,strength(t));
    }
    return sum;
}

int select(const SearchParty& party, int kind, int by, bool least)
{
    int slot = -1;
    int64_t best = 0;
    for (int i=0; i<7; ++i) {
        const auto& t = party.troops[i];
        if (t.unit < 0 || t.count <= 0 || (kind == 1 && (t.shooter || t.flyer)) ||
            (kind == 2 && !t.shooter) || (kind == 3 && !t.flyer) || (kind == 4 && !t.living))
            continue;
        int64_t score = by == 0 ? t.level : by == 1 ? t.fight : by == 2 ? t.count :
                        by == 3 ? strength(t) : t.experience;
        if (slot < 0 || (least ? score < best : score > best)) {
            slot = i;
            best = score;
        }
    }
    return slot;
}

void card(VisitCards& r, int slot, int kind, int id, const string& caption)
{
    r.pictures[slot] = {kind,id};
    label(r.captions[slot],caption);
}

void offer(VisitCards& r, int face, const string& story, const char* question)
{
    r.visitor = {-1,face};
    r.look = 1;
    label(r.text,story);
    label(r.question,question);
    label(r.hints[0],"Accept");
    label(r.hints[1],"Decline");
    label(r.hints[2],"Inspect hero");
}

bool useful(const SearchParty& p)
{
    if (p.wearing) return false;
    for (int item : p.inventory.pack) if (item == p.site.subtype) return false;
    for (int i=0; i<19; ++i) if (p.fits[i] && p.inventory.body[i] == -1) return true;
    return false;
}

bool instructor(const Adventure& visit, const SearchParty& p, AdventureUseResult& out)
{
    const auto& s = p.site;
    auto& r = out.cards;
    int slot = select(p,s.subtype,s.variant,s.quantity != 0);
    if (slot < 0) return false;
    const Company& t = p.troops[slot];
    if (t.tenth <= 0 || t.experience >= t.tenth || t.experience < 0) return false;
    int missing = 100-int(int64_t(t.experience)*100/t.tenth);
    int gold = visit.wallet.resources[resource::gold];
    // Bound the quote by the actual purse before multiplying by strength.
    if (gold < 100 || strength(t) > (int64_t(gold+1LL)*500-1)/missing) return false;
    int price = std::max(100,int(strength(t)*missing/500));
    r.train = r.revise = 1;
    r.slot = slot;
    r.spendMovement = std::max(0,p.movement);
    r.payment.change[resource::gold] = -price;
    out.pick = price <= gold/2 && t.count >= 4*(7-t.level)*(7-t.level);
    offer(r,10+s.subtype,"An instructor offers to train a company to rank ten. The army will spend the day drilling.",
          "Pay the instructor and spend today's movement?");
    card(r,0,Troop,t.unit,to_string(t.count));
    card(r,1,Experience,0,"+"+to_string(t.tenth-t.experience));
    card(r,2,resource::gold,0,"-"+to_string(price));
    return true;
}

bool convert(const SearchParty& p, AdventureUseResult& out)
{
    using namespace creature;
    static constexpr int undead[][3] = {
        {walkingDead,zombie,mummy}, {wight,wraith,ghost}, {vampire,vampireLord,vampireLord},
        {lich,powerLich,powerLich}, {blackKnight,dreadKnight,nightmare},
        {boneDragon,ghostDragon,ghostDragon}, {bloodDragon,bloodDragon,dracolich}
    };
    static constexpr int orders[] = {0,2,3,4};
    const auto& s = p.site;
    if (unsigned(s.subtype) >= 4 || unsigned(s.variant) >= 3) return false;
    int slot = select(p,4,orders[s.subtype],s.subtype != 1);
    if (slot < 0) return false;
    const auto& t = p.troops[slot];
    int row = std::clamp(t.level+s.quantity,1,7)-1;
    int unit = undead[row][s.variant];
    if (unit == dracolich && int64_t(t.hp)*t.count < p.hp[unit]) unit = bloodDragon;
    if (p.fight[unit] <= 0) unit = undead[row][0];
    if (p.fight[unit] <= 0) unit = ghostDragon;
    if (p.fight[unit] <= 0) return false;
    auto& r = out.cards;
    r.exchange = unit;
    r.revise = 1;
    r.slot = slot;
    r.amount = int(std::min<int64_t>(std::min(32767,t.count),strength(t)/p.fight[unit]+1));
    out.pick = row >= 2;
    offer(r,2,"A necromancer offers to make a company of living soldiers stronger in death.",
          "Transform these troops?");
    card(r,0,Troop,t.unit,"-"+to_string(t.count));
    card(r,1,Troop,unit,"+"+to_string(r.amount));
    label(r.done,"By dawn the troops have returned from the cemetery.");
    return true;
}

bool sell(const Book& game, const Adventure& visit, const SearchParty& p, AdventureUseResult& out)
{
    int candidates[64], n = 0;
    bool seen[109]{};
    for (int i=0; i<64; ++i) {
        int id = p.inventory.pack[i];
        if (id < 7 || id > 108 || seen[id] || p.prices[i] <= 0) continue;
        seen[id] = true;
        candidates[n++] = i;
    }
    if (!n) return false;
    int slot = candidates[game.roll(0,n-1)], res = 0;
    auto wealth = [&](int i) {
        return visit.wallet.resources[i]/(i == resource::gold ? 1000 : i == 0 || i == 2 ? 2 : 1);
    };
    for (int i=1; i<=6; ++i) if (wealth(i) < wealth(res)) res = i;
    int quality = p.quality[slot];
    int64_t cash = int64_t(p.prices[slot])*p.site.quantity/100;
    cash = cash*(quality == 4 ? 5 : quality == 8 ? 6 : quality == 16 ? 7 : 4)/4;
    int64_t reward = res == resource::gold ? cash/500*500 : cash/(res == 0 || res == 2 ? 400 : 800);
    int amount = int(std::min<int64_t>(INT_MAX-std::max(0,visit.wallet.resources[res]),reward));
    if (amount <= 0) return false;
    auto& r = out.cards;
    r.sell = slot;
    r.payment.change[res] = amount;
    out.pick = p.site.quantity >= 100;
    offer(r,1,"A collector wants an artifact from your backpack and offers the resource you need most.",
          "Accept this exchange?");
    r.look = 0;
    card(r,0,Artifact,p.inventory.pack[slot],"-1");
    card(r,1,res,0,"+"+to_string(amount));
    label(r.done,"The collector's wagon delivers the agreed payment.");
    return true;
}

bool conflict(const Adventure& visit, const SearchParty& p, AdventureUseResult& out)
{
    const auto& s = p.site;
    if (unsigned(s.unit) >= 197 || unsigned(s.other) >= 197 ||
        p.fight[s.unit] <= 0 || p.fight[s.other] <= 0) return false;
    auto& r = out.cards;
    int level = std::max(1,p.tier+1);
    int aided = int(std::clamp<int64_t>(3LL*visit.day/(level*level)+1,1,32767));
    int64_t force = int64_t(aided)*p.fight[s.unit];
    int enemies = int(std::min<int64_t>(32767,force*s.quantity/3/p.fight[s.other]+1));
    r.ally = s.unit;
    r.aided = aided;
    r.gold = std::max(0,p.value/2);
    if (visit.human) {
        r.guards = s.other;
        r.count = enemies;
        offer(r,0,string(p.names[1])+" are surrounded by "+p.names[2]+
              ". Bring them all home and they may join your army. Otherwise each survivor will pay a reward.",
              "Intervene in the battle?");
        r.visitor = {Attack,0};
        card(r,0,Troop,s.unit,to_string(aided));
        card(r,1,Attack,0,"");
        card(r,2,Troop,s.other,to_string(enemies));
        label(r.partly,"The survivors offer their thanks and a reward.");
        label(r.done,"Everyone survived. Take the troops or their offered gold.");
        return true;
    }
    int64_t own = power(p), danger = int64_t(enemies)*p.fight[s.other];
    if (own/2 < danger) return false;
    out.pick = 1;
    if (own/5 >= danger) {
        int slot = -1;
        for (int i=0; i<7; ++i)
            if (p.troops[i].unit < 0) { slot = i; break; }
        if (slot < 0) {
            int weakest = select(p,0,3,true);
            if (weakest >= 0 && strength(p.troops[weakest]) < force/3) slot = weakest;
        }
        if (slot >= 0) {
            r.slot = slot;
            r.exchange = s.unit;
            r.amount = aided;
            return true;
        }
    }
    int survivors = own/5 >= danger ? aided : aided/2;
    r.payment.change[resource::gold] = int(std::min<int64_t>(roomForGold(visit.wallet),int64_t(survivors)*r.gold));
    return true;
}

void encounter(const Book& game, const AdventureUse& e, AdventureUseResult& out)
{
    const auto& visit = e.offer.visit;
    if (visit.origin != VisitOriginSearch) return;
    const auto& p = e.search;
    const auto& s = p.site;
    auto& r = out.cards;
    if (unsigned(s.resource) >= 7 || s.quantity < 0) return;
    const int available = visit.wallet.resources[s.resource];
    r.buy = r.sell = r.guards = r.primary = r.exchange = r.slot = r.ally = -1;
    for (auto& icon : r.pictures) icon.kind = -1;
    for (auto& icon : r.gains) icon.kind = -1;
    r.refresh = s.kind != HiddenNecromancer && s.kind != HiddenConflict;
    switch (s.kind) {
    case HiddenStash:
        if (unsigned(s.unit) >= 197 || available > INT_MAX-s.quantity) return;
        if (!visit.human && power(p)/2 < int64_t(s.subtype)*p.fight[s.unit]) return;
        out.pick = 1;
        r.payment.change[s.resource] = s.quantity;
        if (visit.human) {
            r.guards = s.unit;
            r.count = s.subtype;
            offer(r,0,"The patrol found a guarded cache near camp.","Fight the guards for the cache?");
            r.visitor = {Troop,s.unit};
            card(r,0,s.resource,0,to_string(s.quantity));
            card(r,1,Troop,s.unit,to_string(s.subtype));
            r.gains[0] = {s.resource,s.quantity};
            label(r.done,"Your troops bring the cache back to camp.");
        }
        break;
    case HiddenMerchant:
        if (available < s.quantity) return;
        r.buy = s.subtype;
        r.payment.change[s.resource] = -s.quantity;
        out.pick = useful(p);
        offer(r,3+s.resource,"A traveling merchant offers an artifact in exchange for supplies.",
              "Buy the artifact?");
        card(r,0,Artifact,s.subtype,"+1");
        card(r,1,s.resource,0,"-"+to_string(s.quantity));
        break;
    case HiddenInstructor:
        if (!instructor(visit,p,out)) return;
        break;
    case HiddenMentor:
        if (available < s.quantity || unsigned(s.subtype) >= 4) return;
        r.primary = s.subtype;
        r.points = s.variant;
        r.spendMovement = game.measure("night_patrols",Metric::Duration,0,0,s.variant);
        if (r.spendMovement > p.movement) return;
        r.payment.change[s.resource] = -s.quantity;
        out.pick = s.quantity <= available/2;
        offer(r,14+s.subtype,"A retired mentor will teach you for supplies and "+
              to_string(r.spendMovement)+" movement points.","Take the lesson?");
        card(r,0,Attack+s.subtype,0,"+"+to_string(r.points));
        card(r,1,s.resource,0,"-"+to_string(s.quantity));
        break;
    case HiddenGhost:
        r.spendMana = s.quantity*20;
        if (p.mana < r.spendMana || (!visit.human && p.mana/2 < r.spendMana)) return;
        out.pick = 1;
        r.large = 1;
        offer(r,18,"A fading spirit will lead you to a cache in exchange for spell points.",
              "Give the spirit your magic?");
        card(r,0,Mana,0,"-"+to_string(r.spendMana));
        card(r,1,MixedGoods,0,"?");
        for (int i=0; i<(p.mithril ? 8 : 7); ++i) {
            int amount = game.roll(1,s.quantity+1)*(i == resource::gold ? 100 : 1);
            r.payment.change[i] = std::min(amount,INT_MAX-std::max(0,visit.wallet.resources[i]));
            r.gains[i] = {i,r.payment.change[i]};
        }
        label(r.done,"The spirit reveals a hidden store of supplies.");
        break;
    case HiddenNecromancer:
        if (!convert(p,out)) return;
        break;
    case HiddenHoarder:
        if (!sell(game,visit,p,out)) return;
        break;
    case HiddenConflict:
        if (!conflict(visit,p,out)) return;
        break;
    case HiddenAssassins:
        if (available < (visit.human ? s.quantity : s.quantity/2)) return;
        r.hire = s.subtype;
        r.payment.change[resource::gold] = -(visit.human ? s.quantity : s.quantity/2);
        out.pick = 1;
        offer(r,0,"A captured company of Assassins offers to join you. They may strike once each round and vanish.",
              "Buy the company's freedom?");
        card(r,0,Troop,creature::rogue,to_string(s.subtype));
        card(r,1,resource::gold,0,"-"+to_string(s.quantity));
        label(r.done,"The Assassins swear allegiance and disappear into the night.");
        break;
    default: return;
    }
    out.mode = AdventureCards;
}

void rescue(const Book&, const BattleDeploy& e, BattleDeployResult& r)
{
    if (e.stage != DeployRescue || e.enemies <= 0) return;
    r.groups = !(e.enemies%3) ? 3 : !(e.enemies%2) ? 2 : 1;
    r.rescueHex = 94;
}

void ambush(const Book& game, const BattleAction& e, BattleActionResult& r)
{
    if (e.stage == RoundBegins) {
        if (e.left[0]) r.left[0].write = 1;
        if (e.right[0]) r.right[0].write = 1;
        return;
    }
    if (e.stage != ReadyStack || e.battle.placement || unsigned(e.actor.side) >= 2 ||
        !e.actor.count || !e.raid.count || e.raid.idle || (e.actor.side ? e.right[0] : e.left[0])) return;
    int targets[21], count = 0;
    for (int i=0; i<21; ++i) {
        const auto& t = e.raid.targets[i];
        if (t.generation && t.unit != creature::firstAidTent && t.count > 0) targets[count++] = i;
    }
    if (!count || game.roll(0,3)) return;
    auto& order = r.raid;
    order.strike = 1;
    order.slot = targets[game.roll(0,count-1)];
    order.unit = creature::rogue;
    const auto& enemy = e.raid.targets[order.slot];
    order.hex = enemy.landings[game.roll(0,enemy.count-1)];
    order.attack = order.defense = 10;
    order.hp = 20;
    order.low = 5;
    order.high = 7;
    order.speed = 100;
    label(order.single,"Assassin");
    label(order.plural,"Assassins");
    label(order.appear,"Assassins strike from the shadows!");
    label(order.leave,"The Assassins vanish.");
    // The host commits this mark only after placing the temporary army.
    (e.actor.side ? r.right[0] : r.left[0]) = {1,1};
}

string company(int count)
{
    return to_string(count)+(count == 1 ? " Assassin" : " Assassins");
}

void capture(const Book& game, const BattleReward& e, BattleRewardResult& r)
{
    if (e.stage != FinalRewards || !e.finishHeroes || !e.defeated || e.retreated || e.surrendered ||
        e.winner < 0 || e.loser < 0 || e.winner == e.loser || e.followers < 1) return;
    if (!e.interactive || e.simulated) { r.followers = 1; return; }
    r.followers = 2;
    label(r.prompt,"Recruit the defeated Assassins or demand a ransom?");
    label(r.hints[0],company(e.followers));
    const int64_t ransom = game.measure("night_patrols",Metric::Reward,0);
    r.payment.change[resource::gold] = int(std::min<int64_t>(roomForGold(e.wallet),e.followers*ransom));
}

void controls(const Book&, const ScreenControls& e, ScreenControlsResult& r)
{
    heroButton(e,r,522,"assassins","assasins.def","Assassins",ReplaceDismissLabel);
}

void orders(const Book&, const ScreenCommand& e, ScreenCommandResult& r)
{
    if (e.screen != HeroScreen || e.device != InputLeft || e.hero < 0) return;
    const auto& p = e.followers;
    if (!pressed(e,"assassins") &&
        !(e.role == TargetPortrait && e.down && e.shift && !p.button && !p.held)) return;
    const bool own = p.own && p.count > 0;
    if (e.step) {
        if (own && e.reply == 1) {
            r.action = RequestPreference;
            r.pause = !p.idle;
        } else r.action = RequestConsume;
        return;
    }
    r.action = RequestPrompt;
    auto& prompt = r.prompt;
    prompt.kind = own ? PromptQuestion : PromptNotice;
    prompt.count = 1;
    prompt.pictures[0] = {Troop,creature::rogue};
    label(prompt.caption,company(p.count));
    string text = p.count ? "Assassins can ambush enemies once per combat round." :
                            "This hero commands no Assassins.";
    if (own) text += p.idle ? "\n\nResume ambushes?" : "\n\nSuspend ambushes?";
    label(prompt.text,text);
}
}
} // namespace

void missions(Book& b)
{
    b.system("achievements",merits::evaluate,merits::open,merits::quote,
             merits::visit,merits::victory);
    b.metrics("achievements",{Metric::Limit,Metric::Chance,Metric::Reward});
    b.system("hidden_enemies",raidTown,muster);
    b.metrics("hidden_enemies",{Metric::Chance,Metric::Growth,Metric::Reward});
    b.system("mortal_heroes");
    b.metrics("mortal_heroes",{Metric::Power});
    b.system("bounty_hunting",outlaws::board,outlaws::recruit,outlaws::kit,outlaws::gift,
             outlaws::army,outlaws::provision,outlaws::news,outlaws::claim);
    b.metrics("bounty_hunting",{Metric::Reward,Metric::Growth,Metric::Duration,Metric::Power});
    // Bandit leaders and mortal successors use one specialty generator.
    // The death policy itself belongs only to mortal_heroes.
    if (b.has("mortal_heroes") || b.has("bounty_hunting"))
        b.system(succession::owner(b),
                 succession::choose,succession::lessons,succession::describe,succession::announce,
                 succession::aura,succession::damage,succession::estimate);
    b.system("espionage",spies::train,spies::orders,spies::assignment);
    b.metrics("espionage",{Metric::Power,Metric::Growth,Metric::Duration});
    b.system("freelancers",guild::roster,guild::quote,guild::talk);
    b.metrics("freelancers",{Metric::Growth});
    // A captured outlaw keeps the company. Only an unclaimed loser can
    // leave a detachment for the victor, so settle the bounty first.
    b.system("night_patrols",patrol::scatter,patrol::seed,patrol::search,patrol::encounter,
             patrol::rescue,patrol::ambush,patrol::capture,patrol::controls,patrol::orders,patrol::describe);
    b.metrics("night_patrols",{Metric::Limit,Metric::Duration,Metric::Reward});
    b.system("karmic_battles");
    b.metrics("karmic_battles",{Metric::Reward});
    b.system("tougher_karma");
    b.metrics("tougher_karma",{Metric::Growth,Metric::Reward});
    if (b.has("karmic_battles") || b.has("tougher_karma"))
        b.system(karma::variant(b),
                 karma::prepare,karma::deploy,karma::settle);
}
}
