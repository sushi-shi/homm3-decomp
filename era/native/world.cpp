#include "book.h"
#include <climits>
#include <initializer_list>
#include <iterator>
#include "../charter.h"

namespace Era::Native {
namespace {

// Bundle related switches into a single calculation. A selected feature owns
// the reply even when several independent choices contribute to the policy.
const char* select(Book& b, std::initializer_list<const char*> names)
{
    const char* owner = nullptr;
    for (const char* name : names) {
        b.system(name);
        if (!owner && b.has(name)) owner = name;
    }
    return owner;
}

void settings(const Book& b, const EngineOptions&, EngineOptionsResult& r)
{
    r.normalDwellings = !b.has("divine_dwellings");
    r.towers = b.has("tower_training");
    r.rejoin = b.has("loyal_troops");
    r.leaveTroops = r.rejoin || b.has("leave_troops");
    r.leaveArtifacts = b.has("leave_artifacts");
    r.demolition = b.has("demolition");
    r.gatherCreatures = b.has("accumulating_dwellings");
    r.gatherGuards = b.has("accumulating_guards");
    r.centaurs = b.has("sylvan_centaurs");
    r.noCheats = b.has("no_cheats");
}

// Scenario restrictions apply to generation and new offers. Original quest
// objects and existing inventory remain usable, including components.
void artifacts(const Book& b, const MapOptions& e, MapOptionsResult& r)
{
    using namespace item;
    const auto ban = [&](const char* name, std::initializer_list<int> ids) {
        if (b.has(name))
            for (int id : ids) r.artifacts[id] = 1;
    };
    ban("grounded_relics", {bootsOfLevitation, angelWings, seaCaptainsHat, necklaceOfOceanGuidance});
    ban("sealed_tomes", {tomeOfAirMagic, tomeOfEarthMagic, tomeOfFireMagic, tomeOfWaterMagic, spellbindersHat});
    ban("no_magic_suppression", {recantersCloak, orbOfInhibition, orbOfVulnerability});
    ban("no_shackles", {shacklesOfWar});
    ban("no_campaign_relics", {vialOfDragonBlood, armageddonsBlade});
    ban("no_rare_relics", {magicWand, goldTowerArrow, monstersPower, crimsonShieldOfRetribution, dragonheart, gateKey});
    if (b.has("wild_relics"))
        for (int id = magicWand; id <= monstersPower; ++id)
            if (r.artifacts[id] < 0) r.artifacts[id] = 0;
    if (b.has("no_commander_relics") || !e.commanders)
        for (int i = axeOfSmashing; i <= slavasRingOfPower; ++i) r.artifacts[i] = 1;
    if (b.has("no_banners") || !e.trained) r.artifacts[warlordsBanner] = 1;
    if (b.has("no_ferocity")) {
        r.artifacts[barbarianLordsAxeOfFerocity] = 1;
        for (int part : {ogresClubOfHavoc, targOfTheRampagingOgre, tunicOfTheCyclopsKing, crownOfTheSupremeMagi})
            r.noAssembly[part] = 1;
    }
    if (b.has("no_assembly"))
        for (int id = centaurAxe; id <= blankHorn; ++id) r.noAssembly[id] = 1;
    for (int id = blankHelmet; id <= blankHorn; ++id) r.artifacts[id] = 1;
}

void extensions(const Book&, const MapOptions&, MapOptionsResult& r) { r.extensions = 1; }

struct Restriction {
    const char* group;
    int spell, substitute;
};

constexpr Restriction spells[] = {
    {"ban_boats",0,37}, {"ban_boats",1,45}, {"ban_boats",7,68},
    {"ban_flight",6,69}, {"ban_flight",8,69}, {"ban_town_portal",9,38},
    {"ban_scrying",2,62}, {"ban_scrying",3,42}, {"ban_scrying",4,47}, {"ban_scrying",5,53},
    {"ban_armageddon",26,22}
};

bool restrictEverywhere(const Book& b)
{
    return !b.has("filter_guilds") && !b.has("filter_shrines") && !b.has("filter_scholars") &&
           !b.has("filter_scrolls") && !b.has("filter_heroes");
}

void magic(const Book& b, const MapOptions&, MapOptionsResult& r)
{
    for (const auto& entry : spells)
        if (b.has(entry.group)) {
            r.spells[entry.spell] = 1;
            r.substitute[entry.spell] = entry.substitute;
        }
    const bool all = restrictEverywhere(b);
    r.guild = all || b.has("filter_guilds");
    r.shrines = all || b.has("filter_shrines");
    r.scholars = all || b.has("filter_scholars");
    r.scrolls = all || b.has("filter_scrolls");
    r.starting = all || b.has("filter_heroes");
}

// Attributes give chances in basis points. Resolve a weighted table with
// one committed draw. An unclaimed remainder keeps the original object.
bool succeeds(const Book& b, const char* key, int rank = 0, int level = 0, Rules::Amount amount = {})
{
    const int chance = b.measure(key,Metric::Chance,0,rank,level,0,10000,amount);
    return chance && b.roll(0,9999) < chance;
}

int prizeRank(const Book& b, const char* key, int count)
{
    int ticket = b.roll(0,9999);
    for (int rank = 1; rank <= count; ++rank) {
        ticket -= b.measure(key,Metric::Chance,0,rank);
        if (ticket < 0) return rank;
    }
    return 0;
}

// Start variation ---------------------------------------------------------
void building(const Book& b, const TownBan& e, TownBanResult& r)
{
    if (!succeeds(b,"random_starts",e.human,e.difficulty)) return;
    const int pick = b.roll(0,8);
    if (!pick) r.building = e.town == 0 ? 3 : (e.town == 6 || e.town == 7) ? 2 : 4;
    else if (pick == 1) r.building = e.town == 7 ? 22 : 15;
    else r.building = 35 + pick;
}

void burdens(const Book& b, const Hindrance& e, HindranceResult& r)
{
    if (!succeeds(b,"random_starts",e.human,e.difficulty)) return;
    // Keep compulsory routes, prisons and resources accessible. The other
    // entries are visit prohibitions handled by the ordinary curse system.
    static constexpr struct { int kind, value = 0; } choices[] = {
        {2,-1}, {4,50}, {6,3}, {10,50},
        {22}, {23}, {24}, {25}, {26}, {28}, {29}, {30}, {31}, {32}, {33}, {34}, {37},
        {39}, {40}, {41}, {42}, {43}, {44}, {45}, {46}, {47}, {48}, {50}, {51}, {52},
        {53}, {55}, {56}, {57}, {58}, {59}, {60}, {61}
    };
    const auto& choice = choices[b.roll(0,int(std::size(choices))-1)];
    r.kind = choice.kind;
    r.value = choice.value;
    r.days = b.measure("random_starts",Metric::Duration,0,0,0,1,999);
}

void mines(const Book& b, const MineGuard& e, MineGuardResult& r)
{
    using namespace creature;
    static constexpr struct { int resource; int guards[2][3]; } groups[] = {
        {resource::mercury, {{gog,hellHound,imp},{walkingDead,wight,skeleton}}},
        {resource::sulfur, {{harpy,beholder,troglodyte},{lizardman,serpentFly,gnoll}}},
        {resource::crystal, {{dwarf,woodElf,centaur},{wolfRider,orc,goblin}}},
        {resource::gems, {{stoneGargoyle,stoneGolem,gremlin},{archer,griffin,pikeman}}},
        {resource::gold, {{stormElemental,sprite,iceElemental},{rogue,halfling,nomad}}}
    };
    for (const auto& row : groups) {
        if (e.resource != row.resource) continue;
        if (!succeeds(b,"guarded_mines")) return;
        const int size = std::max(1,e.width*e.layers/32);
        const auto& guards = row.guards[b.roll(0,1)];
        const bool gold = e.resource == resource::gold;
        const int ranks[] = {2, gold ? 3 : 1, gold ? 1 : 3};
        for (int i = 0; i < 3; ++i) {
            const int minimum = b.measure("guarded_mines",Metric::Power,size,ranks[i],0,1,INT_MAX/6);
            r.units[i] = guards[i];
            r.counts[i] = b.roll(minimum,2*minimum);
        }
        return;
    }
}

void growth(const Book& b, const VaryGrowth& e, VaryGrowthResult& r)
{
    r.paired = 1;
    if (e.growth >= 3)
        r.growth = b.measure("random_starts",Metric::Growth,e.growth,b.roll(0,10000),0,1,1000);
}

void training(const Book& b, const StartSkills& e, StartSkillsResult& r)
{
    using namespace skill;
    enum { Military, General, Magical };
    static constexpr int skills[][9] = {
        {archery,leadership,ballistics,tactics,artillery,offence,armorer,luck,firstAid},
        {pathfinding,logistics,scouting,diplomacy,navigation,eagleEye,estates,scholar,learning},
        {wisdom,mysticism,airMagic,waterMagic,fireMagic,earthMagic,intelligence,sorcery,resistance}
    };
    const auto draw = [&](int pool) {
        const int id = skills[pool][b.roll(0,8)];
        if (e.faction == 4 && (id == leadership || id == diplomacy || id == wisdom)) return int(necromancy);
        return id;
    };
    int pool = General;
    if (e.ability == 0 && unsigned(e.subject) < 28) {
        r.first = e.subject;
        for (int group = 0; group < 3; ++group)
            for (int id : skills[group]) if (id == e.subject) pool = group;
        if (e.subject == necromancy) pool = Magical;
    } else if (e.ability == 1 || e.ability == 4 || e.ability == 6) {
        pool = Military;
        r.first = e.unit == creature::ballista ? artillery : e.unit == creature::firstAidTent ? firstAid :
                  e.ranged ? archery : e.attack > e.defense ? offence : e.attack < e.defense ? armorer : tactics;
    } else if (e.ability == 3) {
        pool = Magical;
        r.first = (e.schools&4) ? int(waterMagic) : (e.schools&2) ? int(fireMagic) :
                  (e.schools&1) ? int(airMagic) : (e.schools&8) ? int(earthMagic) : draw(Magical);
    } else r.first = draw(General);
    if (b.has("mixed_skills")) pool = b.roll(0,2);
    r.second = draw(pool);
    r.book = r.first == scholar || r.second == scholar;
}

// Local encounters --------------------------------------------------------
enum Object {
    ArtifactSite = 5, Campfire = 12, Cartographer = 13, SwanPond = 14, Bank = 16, Dwelling = 17,
    Marletto = 23, Utopia = 25, FaerieRing = 28, Idol = 38, LeanTo = 39, Garden = 55,
    Landmark = 63, RallyFlag = 64, RefugeeCamp = 78, ResourceSite = 79, Sanctuary = 80,
    SeaChest = 82, Crypt = 84, ShrineOne = 88, ShrineTwo = 89, ShrineThree = 90, Scroll = 93,
    Tavern = 95, Temple = 96, Thieves = 97, LearningStone = 100, Chest = 101, Factory = 106,
    WarSchool = 107, Windmill = 112, WitchHut = 113, Freelancers = 213
};

template<int ObjectKind, int Stage = SiteStageReplace>
void scan(const Book&, const MapScan& e, MapScanResult& r)
{
    if (e.stage != Stage) return;
    r.count = 1;
    r.kinds[0] = ObjectKind;
}

void darkness(const Book&, const MapSite&, MapSiteResult& r) { r.action = SiteActionDarkness; }

void closed(const Book&, const AdventureEnter& e, AdventureEnterResult& r)
{
    if (e.visit.object != Cartographer) return;
    r.block = 1;
    label(r.text,"The cartographer has closed up shop.");
}

void richChest(const Book& b, const MapSite& e, MapSiteResult& r)
{
    if (e.subtype) return;
    const int rank = prizeRank(b,"rich_chests",2);
    if (!rank) return;
    r.action = SiteActionChest;
    // The map stores a four-bit multiple of 500 gold.
    r.gold = b.measure("rich_chests",Metric::Reward,0,rank,0,500,7500)/500*500;
}

void promotions(const Book&, const FactionSetup&, FactionSetupResult& r) { r.options.dwellings = 1; }

void residents(const Book& b, const MapSite& e, MapSiteResult& r)
{
    using namespace creature;
    const int current = r.recruits[0].unit;
    const auto offers = [&](int id) {
        for (const auto& stock : r.recruits)
            if (stock.unit == id) return true;
        return false;
    };
    if (b.has("upgraded_dwellings") && e.upgrade >= 0 && !offers(e.upgrade) &&
        e.level == e.upgradeLevel && e.upgradeFight < b.measure("upgraded_dwellings",Metric::Limit,0) &&
        succeeds(b,"upgraded_dwellings")) {
        r.action = SiteActionDwelling;
        r.recruits[0].unit = e.upgrade;
        if (e.level >= 4)
            for (auto& guard : r.guards)
                if (guard.unit == current && guard.count) guard.unit = e.upgrade;
    }
    if (!b.has("neighboring_recruits")) return;
    // A group lists related recruits. The guest's stock and guards use
    // its one-based creature index, independent of the host's roster.
    struct Guest { int unit = -1; bool guarded = false; };
    static constexpr Guest groups[][3] = {
        {{halfling},{peasant}},
        {{boar},{nomad},{rogue}},
        {{mummy},{werewolf}},
        {{sharpshooter},{arcticSharpshooter,true},{lavaSharpshooter,true}},
        {{enchanter,true},{sorceress,true},{warZealot,true}},
        {{hellSteed,true},{nightmare,true}},
        {{gorynych},{troll,true}}
    };
    const int host = r.recruits[0].unit;
    if (host < 0) return;
    for (const auto& group : groups) {
        bool match = false;
        for (const auto& guest : group) if (guest.unit == host) match = true;
        if (!match) continue;
        for (const auto& guest : group) {
            if (guest.unit < 0 || (guest.unit >= supremeArchangel && !e.expanded)) continue;
            if (offers(guest.unit)) continue;
            const int count = b.measure("neighboring_recruits",Metric::Growth,0,0,0,0,SHRT_MAX,unitsOf(guest.unit));
            if (!count) continue;
            const int defenders = guest.guarded ?
                b.measure("neighboring_recruits",Metric::Power,count,0,0,0,SHRT_MAX,unitsOf(guest.unit,count)) : 0;
            int guard = 0;
            if (defenders) {
                while (guard < 7 && r.guards[guard].unit >= 0) ++guard;
                if (guard == 7) continue;
            }
            for (int i = 1; i < 4; ++i) {
                if (r.recruits[i].unit >= 0) continue;
                r.action = SiteActionDwelling;
                r.recruits[i] = {guest.unit,count};
                if (defenders) r.guards[guard] = {guest.unit,defenders};
                break;
            }
        }
        return;
    }
}

// Scenario laws -----------------------------------------------------------
// The start picker and the journal describe the same saved choices. The
// native map resolves the final pool after checking its objectives and media.
constexpr const char* laws[] = {
    "Fliers walk and cannot be retaliated against.",
    "Slow creatures become fast and fast creatures become slow.",
    "Recruitment costs half as much gold on Sundays. Computers pay half from day two.",
    "Heroes leave Magic Plains in their wake each morning.",
    "Creatures attack twice.",
    "Each army stack grows by 4% daily up to 100,000 troops.",
    "Dwellings also offer Boars or Air Elementals.",
    "Starting heroes and tavern recruits begin with at least 5,000 experience.",
    "Find a second copy of artifacts lying on the map.",
    "Darkness closes over explored land.",
    "Heroes have twice the usual movement.",
    "Mines change production each week.",
    "Training sites can be visited again each month.",
    "Every town can build a Capitol.",
    "Heroes' upgraded tier seven troops rise to tier eight.",
    "Each level gained earns an artifact.",
    "Rogues and Water Elementals ambush travellers.",
    "All creatures have a breath attack in melee.",
    "Shooters lose ranged attacks and gain 50% health.",
    "Every town starts with a Grail building.",
    "Towns fly a Warlord's Banner. Neutral towns guard it."
};
static_assert(std::size(laws) == CharterLaws);

void charter(const Book& b, const MapCharter& e, MapCharterResult& r)
{
    if (e.selected >= 0) {
        r.mask = e.selected;
        std::string journal = "{Laws of this land}\n";
        for (int i = 0; i < CharterLaws; ++i)
            if (r.mask & (1<<i)) journal += std::string("\n") + laws[i];
        if (e.log) journal += "\n\nOpen the Quest Log?";
        label(r.story,journal);
        return;
    }
    const bool random = b.has("random_laws");
    r.prompt = b.has("choose_laws");
    r.announce = 1;
    const std::string heading = random ? "Select the pool for two random laws" : "Choose the laws of this land";
    label(r.heading[0], heading + " (1 of 2)");
    label(r.heading[1], heading + " (2 of 2)");
    for (int i = 0; i < CharterLaws; ++i) {
        r.eligible[i] = (i != EveryGrail || !e.conflux) && (i != TownBanners || e.banner);
        label(r.title[i],std::string(laws[i]) + (r.eligible[i] ? "" : " (unavailable)"));
        if (!r.prompt && r.eligible[i]) r.mask |= 1<<i;
    }
}

// When both switches are selected, the player picks the pool and the
// random switch only narrows it. Apply each active law exactly once.
const char* charterKey(const Book& b)
{
    return b.has("choose_laws") ? "choose_laws" : "random_laws";
}

void creatureLaw(const Book& b, const RuleCreature& e, RuleCreatureResult& r)
{
    if (e.mask & (1<<ReverseSpeed)) r.speed = std::clamp(e.maximum-e.speed+3,3,1000);
    r.doubleStrike = (e.mask & (1<<StrikeTwice)) != 0;
    r.breath = (e.mask & (1<<Breath)) != 0;
    r.ground = e.flying && (e.mask & (1<<GroundFlyers));
    if (e.shooting && (e.mask & (1<<NoShooters))) {
        r.melee = 1;
        r.health = b.measure(charterKey(b),Metric::Health,e.health,0,0,1);
    }
}

int elite(int id)
{
    using namespace creature;
    static constexpr int promoted[] = {archangel,goldDragon,titan,archDevil,ghostDragon,
                                        blackDragon,ancientBehemoth,chaosHydra,phoenix};
    for (int i = 0; i < 9; ++i)
        if (id == promoted[i]) return supremeArchangel+i;
    return -1;
}

void company(const Book& b, const RuleCompany& e, RuleCompanyResult& r)
{
    if ((e.mask & (1<<DailyGrowth)) && e.count > 0)
        r.quantity = b.measure(charterKey(b),Metric::Growth,e.count,1,e.level,e.count,INT_MAX,unitsOf(e.creature,e.count));
    if (e.mask & (1<<EliteUpgrade)) {
        const int next = elite(e.creature);
        if (next >= 0) r.unit = next;
    }
    if ((e.mask & (1<<BoarDwelling)) && e.level > 0 && e.creature != creature::boar &&
        e.creature != creature::nomad && e.creature != creature::airElemental && e.creature != creature::stormElemental) {
        r.companion = e.neutral ? creature::airElemental : creature::boar;
        r.stock = b.measure(charterKey(b),Metric::Growth,0,0,e.level,0,SHRT_MAX,unitsOf(r.companion));
    }
}

void ambush(const Book& b, const AdventureEnter& e, AdventureEnterResult& r)
{
    const auto& site = e.visit;
    if (!(e.mapRules & (1<<RogueAmbush)) || site.origin == VisitOriginAdjacent || e.lastRaid == site.day) return;
    static constexpr int sites[] = {12,17,29,32,39,47,51,53,55,57,58,60,61,79,82,88,94,100,101,
                                     102,104,105,107,109,112,113};
    const char* key = charterKey(b);
    if (std::find(std::begin(sites),std::end(sites),site.object) == std::end(sites) ||
        !succeeds(b,key,site.human)) return;
    r.enemy = e.water ? creature::waterElemental : creature::rogue;
    r.rememberRaid = 1;
    r.count = b.measure(key,Metric::Power,0,(site.day-1)/7+1,site.level,1,1000000);
    label(r.text,std::string(e.name) + (e.water ? " is surrounded by Water Elementals!" : " is ambushed by Rogues!"));
    if (!e.water) {
        r.payment.change[resource::gold] = b.measure(key,Metric::Reward,0,0,0,0,INT_MAX,unitsOf(r.enemy,r.count));
        label(r.found,"The Rogues left a chest of stolen gold.");
    }
}

void gifts(const Book& b, const HeroLevel& e, HeroLevelResult& r)
{
    enum { Batch = 4, Enter = 5, Gifts = 8 };
    if (e.setup || !(e.mapRules & (1<<LevelGift)) || e.phase != (e.human ? Batch : Enter)) return;
    const int count = e.level-e.previous;
    if (count < 1 || count > 75) return;
    r.action = Gifts;
    for (int i = 0; i < count; ++i)
        r.qualities[i] = b.measure(charterKey(b),Metric::Limit,0,e.human,e.previous+i+1,1,4);
    if (e.interactive) {
        label(r.single,std::string(e.name)+" earns an artifact.");
        label(r.multiple,std::string(e.name)+" earns several artifacts.");
    }
}

void pair(const Book&, const RulePair& e, RulePairResult& r)
{
    label(r.text,std::string("Another ")+e.item+" lies nearby.");
}

void banner(const Book&, const RuleBanner& e, RuleBannerResult& r)
{
    const int difficulty = std::clamp(e.difficulty,0,4);
    r.unit = difficulty > 2 ? creature::supremeArchangel + e.town :
             e.defenders[5+difficulty/2+(1-difficulty%2)*7];
    r.grow = (e.week&1) && !(e.week == 3 && (difficulty&1));
}

// Building templates are selected once per pass. The host checks availability,
// entrance and blocked cells at the actual location before replacing anything.
enum Footprint { Single, Left, Right, Both, Dreams, Academy };
enum { Any = -1, Sand = 1, Grass = 2, Snow = 3, Underground = 6 };
struct Destination {
    const char* owner;
    ConversionSite site;
};
enum ConversionStage { PlaceLandmarks, AfterGeneration };
struct Pass {
    struct Source { int object, subtype, percent; } sources[8];
    Destination choices[16];
    ConversionStage stage = PlaceLandmarks;
};
constexpr Pass passes[] = {
    {
        {{ShrineOne,Any,60},{LearningStone,Any,20},{WitchHut,Any,15},{Windmill,Any,10}},
        {
            {"arcane_tower",{Landmark,9,Single,Any,0,1,0}},
            {"magic_mushrooms",{Landmark,14,Single,Any,0,1,0}},
            {"magic_mushrooms",{Landmark,18,Single,Any,0,1,0}},
            {"magic_mushrooms",{Landmark,23,Single,Any,1,1,0}},
            {"magic_mushrooms",{Landmark,29,Single,Any,0,1,0}},
            {"living_skull",{Landmark,50,Single,Any,1,1,0}},
            {"potion_fountains",{Landmark,48,Single,Any,0,0,0}},
            {"alms_house",{Landmark,24,Single,Snow,0,1,0}},
            {"death_chamber",{Landmark,15,Single,Any,0,1,0}}
        }
    },
    {
        {{Bank,1,80},{Garden,0,80},{Crypt,0,80}},
        {
            {"wild_dwellings",{Dwelling,91,Both,Any,0,1,0}},
            {"wild_dwellings",{Dwelling,99,Left,Any,1,1,0}},
            {"wild_banks",{Bank,20,Both,Any,1,2,1}},
            {"junk_merchant",{Landmark,8,Both,Any,2,2,1}},
            {"potion_fountains",{Landmark,2,Both,Any,1,1,0}},
            {"mysterious_dwelling",{Landmark,3,Both,Any,0,2,1}},
            {"adventure_cave",{Landmark,57,Both,Any,0,1,0}},
            {"artificer",{Landmark,52,Both,Any,0,2,0}},
            {"freelancers",{Freelancers,0,Both,Any,0,1,0}}
        }
    },
    {
        {{Bank,3,70},{Bank,2,70},{RallyFlag,Any,75},{Marletto,Any,25}},
        {
            {"wild_banks",{Bank,11,Left,Any,1,1,0}},
            {"school_of_wizardry",{Landmark,62,Left,Any,0,0,0}},
            {"emerald_tower",{Landmark,65,Left,Any,0,0,0}},
            {"wild_dwellings",{Dwelling,94,Left,Any,0,1,0}},
            {"wild_dwellings",{Dwelling,96,Left,Any,0,0,0}},
            {"wild_dwellings",{Dwelling,98,Left,Any,0,0,0}},
            {"commander_sanctuary",{Sanctuary,0,Left,Any,0,0,0}}
        }
    },
    {
        {{Bank,3,40},{Bank,2,40},{RallyFlag,Any,50},{Marletto,Any,10}},
        {
            {"elite_dwellings",{Dwelling,80,Left,Any,0,1,0}},
            {"elite_dwellings",{Dwelling,82,Left,Any,1,0,0}},
            {"elite_dwellings",{Dwelling,83,Left,Any,0,0,0}},
            {"elite_dwellings",{Dwelling,85,Left,Any,0,1,0}},
            {"elite_dwellings",{Dwelling,86,Left,Any,0,1,0}},
            {"elite_dwellings",{Dwelling,88,Left,Any,0,1,0}}
        }
    },
    {
        {{Bank,4,70},{Bank,0,70},{Bank,5,70},{Temple,Any,75},{Factory,Any,75},{FaerieRing,Any,75},{SwanPond,Any,80}},
        {
            {"wild_dwellings",{Dwelling,89,Right,Underground,0,1,0}},
            {"wild_dwellings",{Dwelling,90,Right,Snow,0,1,0}},
            {"wild_dwellings",{Dwelling,92,Right,Any,0,1,0}},
            {"wild_dwellings",{Dwelling,93,Right,Any,0,1,0}},
            {"wild_dwellings",{Dwelling,95,Right,Snow,1,1,0}},
            {"wild_dwellings",{Dwelling,97,Right,Any,0,1,0}},
            {"wild_dwellings",{Dwelling,100,Right,Any,0,1,0}},
            {"wild_banks",{Bank,12,Right,Snow,1,2,0}},
            {"wild_banks",{Bank,17,Right,Any,0,1,0}},
            {"wild_banks",{Bank,18,Right,Any,0,1,0}},
            {"sphinxes",{Landmark,10,Right,Sand,0,1,0}},
            {"sphinxes",{Landmark,13,Right,Snow,0,1,0}},
            {"sphinxes",{Landmark,12,Right,Grass,0,1,0}},
            {"transformation_altar",{Landmark,20,Right,Any,0,1,0}},
            {"tavern_gambling",{Tavern,0,Right,Any,0,1,0}}
        }
    },
    {
        {{Bank,4,25},{Bank,0,25},{Bank,5,25},{FaerieRing,Any,40},{SwanPond,Any,60}},
        {
            {"elite_dwellings",{Dwelling,81,Right,Any,0,1,0}},
            {"elite_dwellings",{Dwelling,84,Right,Any,0,1,0}},
            {"elite_dwellings",{Dwelling,87,Right,Any,0,1,0}}
        }
    },
    {{{LeanTo,Any,10}}, {{"elite_dwellings",{Dwelling,62,Left,Snow,0,1,0}}}},
    {{{RefugeeCamp,Any,10},{Thieves,Any,30}}, {{"elite_dwellings",{Dwelling,63,Left,Any,0,0,0}}}},
    {{{SeaChest,Any,20}}, {{"wild_banks",{Bank,19,Single,Any,0,0,0}}}},
    {
        {{Utopia,Any,40}},
        {
            {"palace_of_dreams",{Landmark,33,Dreams,Any,0,1,0}},
            {"battle_academy",{Landmark,32,Academy,Any,0,1,0}}
        }
    },
    {
        {{WarSchool,Any,60}},
        {
            {"summoning_stones",{Landmark,21,Both,Any,1,1,0}},
            {"mirror",{Landmark,66,Left,Any,1,0,0}}
        }
    },
    {
        {{Chest,0,50}},
        {
            {"trapped_chests",{Chest,1,Single,Any,0,0,0}},
            {"deed_chests",{Chest,5,Single,Any,0,0,0}}
        }, AfterGeneration
    },
    {{{Scroll,Any,10}}, {{"spellbook",{ArtifactSite,0,Single,Any,0,0,0}}}, AfterGeneration},
    {
        {{Bank,6,80}},
        {
            {"thin_hives",{Windmill,0,Single,Any,0,1,0}},
            {"thin_hives",{WitchHut,0,Single,Any,0,1,0}},
            {"thin_hives",{Campfire,0,Single,Any,0,0,0}}
        }, AfterGeneration
    },
    {
        {{ResourceSite,1,10},{ResourceSite,3,10},{ResourceSite,4,10},{ResourceSite,5,10},{Scroll,Any,20}},
        {
            {"power_stones",{Chest,7,Single,Any,0,0,0}},
            {"power_stones",{Chest,8,Single,Any,0,0,0}},
            {"power_stones",{Chest,9,Single,Any,0,0,0}},
            {"power_stones",{Chest,10,Single,Any,0,0,0}}
        }, AfterGeneration
    },
    {{{ShrineTwo,Any,40},{ShrineThree,Any,40},{Idol,Any,50}}, {{"forgotten_shrine",{Landmark,22,Single,Any,0,0,0}}}}
};

void convert(const Book& b, const ConversionPass& e, ConversionPassResult& r)
{
    if (unsigned(e.step) >= std::size(passes)) return;
    const auto& pass = passes[e.step];
    r.run = 1;
    r.seedChests = pass.sources[0].object == Chest;
    const char* density = b.has("wogify_light") ? "wogify_light" : b.has("wogify_dense") ? "wogify_dense" :
                          b.has("wogify") ? "wogify" : nullptr;
    const bool generated = e.placed && b.has("world_generation");
    if (generated && pass.stage == PlaceLandmarks) return;
    int count = 0;
    for (const auto& dest : pass.choices) {
        if (!dest.owner) break;
        if (!b.selected(dest.owner)) continue;
        if (!density && std::strcmp(dest.owner,"thin_hives")) continue;
        if (!e.stones && (dest.site.object == Sanctuary ||
                         (dest.site.object == Chest && dest.site.subtype >= 7))) continue;
        r.sites[count++] = dest.site;
    }
    if (!count) return;
    int i = 0;
    for (const auto& from : pass.sources) {
        if (!from.object) break;
        // Keep the baseline with its footprint. The density rule sees a
        // probability in basis points, regardless of pass or entry order.
        int chance = 100 * from.percent;
        if (from.object == Bank && from.subtype == 6)
            chance = b.measure("thin_hives",Metric::Chance,chance);
        if (density)
            chance = b.measure(density,Metric::Chance,chance);
        r.sources[i++] = {from.object,from.subtype,chance/100};
    }
}

void plan(const Book& b, const WorldPlan& e, WorldPlanResult& r)
{
    r.monsters = b.has("wild_monsters") || b.has("wild_ghosts");
    r.artifacts = b.has("wild_relics");
    r.terrain = b.has("enchanted_terrain");
    r.banners = r.artifacts && e.trained && !b.has("no_banners");
    r.scrolls = b.has("scroll_treasure");
}

void stacks(const Book& b, const WorldStack& e, WorldStackResult& r)
{
    using namespace creature;
    if (e.custom || e.locked || e.mood == 0 || e.mood == 10 || e.unit > troll || e.count <= 0) return;
    const bool monsters = b.has("wild_monsters");
    const bool ghosts = e.tier == 2 && b.has("wild_ghosts");
    if (!monsters && !ghosts) return;

    int ticket = b.roll(0,9999);
    const auto replace = [&](int id, int promotion) {
        const char* owner = id == ghost ? "wild_ghosts" : "wild_monsters";
        r.unit = id;
        r.count = promotion ? b.measure(owner,Metric::Power,e.count,promotion,e.tier+1,1,4095,unitsOf(id,e.count)) : e.count;
    };
    int remaining = monsters ? b.measure("wild_monsters",Metric::Chance,0) : 0;
    if (ticket < remaining) {
        const int promoted = elite(e.unit);
        if (promoted >= 0) {
            if (e.unit == ghostDragon && succeeds(b,"wild_monsters",0,7,unitsOf(dracolich))) replace(dracolich,2);
            else replace(promoted,1);
            return;
        }
        if (e.unit == faerieDragon) return replace(crystalDragon,0);
        if (e.unit == rustDragon) return replace(azureDragon,1);
    }

    // Ghosts share a draw at tier three, but retain their own chance
    // even when a pack lowers the ordinary monster ceiling.
    const int weight = e.width < 80 ? 2 : 1;
    if (remaining && (ghosts || ticket < remaining)) {
        static constexpr struct { int tier, unit, promotion; } recruits[] = {
            {3,santaGremlin,0}, {3,sylvanCentaur,1},
            {4,fireMessenger,0}, {4,earthMessenger,0}, {4,airMessenger,0}, {4,waterMessenger,0},
            {5,warZealot,0}, {5,arcticSharpshooter,0}, {5,lavaSharpshooter,0}, {5,werewolf,0},
            {6,nightmare,0}, {6,gorynych,1}, {6,hellSteed,0}, {6,sorceress,0}
        };
        for (const auto& row : recruits) {
            if (row.tier != e.tier+1) continue;
            const int chance = b.measure("wild_monsters",Metric::Chance,0,0,row.tier,0,10000,unitsOf(row.unit));
            const int share = std::min(remaining,weight*chance);
            if (ticket < share) return replace(row.unit,row.promotion);
            ticket -= share;
            remaining -= share;
        }
    }
    if (ghosts && ticket < weight*b.measure("wild_ghosts",Metric::Chance,0)) replace(ghost,1);
}

void grounds(const Book& b, const TerrainPatch& e, TerrainPatchResult& r)
{
    if (e.width < 4) return;
    static constexpr int fields[] = {222,21,224,226,227,228,229,46,231};
    r.x = b.roll(0,e.width-4);
    r.y = b.roll(1,e.width-1);
    r.land = fields[b.roll(0,int(std::size(fields))-1)];
    r.single = r.land == 21 || r.land == 46;
    r.water = 225;
}

void scroll(const Book& b, const WorldScroll& e, WorldScrollResult& r)
{
    if (e.spell < 0 || e.level < 1 || e.guarded ||
        e.level > b.measure("scroll_treasure",Metric::Limit,0,0,0,0,5)) return;
    enum { ToChest = 1, ToArtifact, ToGold };
    const int rank = prizeRank(b,"scroll_treasure",5);
    if (!rank) return;
    if (rank == 1) {
        r.action = ToGold;
        const int base = b.roll(0,5)*100;
        r.amount = b.measure("scroll_treasure",Metric::Reward,base,rank,e.level,100,1000000)/100;
    } else {
        r.action = rank == 5 ? ToArtifact : ToChest;
        // A map can prohibit every artifact. Keep a legal fallback purse.
        r.amount = b.measure("scroll_treasure",Metric::Reward,0,rank,e.level,500,7500)/500;
    }
}

void bottle(const Book&, const LostBottle& e, LostBottleResult& r)
{
    label(r.text,*e.message ? std::string("Inside you find a salt-stained note.\n\n")+e.message :
                              "The bottle is empty. Throw it back into the sea?");
}

void banners(const Book& b, const BankBanner& e, BankBannerResult& r)
{
    r.banners = int(succeeds(b,"wild_relics")) + int(e.object == Utopia);
}

void rarities(const Book&, const Artifact& e, ArtifactResult& r)
{
    if (e.id == item::slavasRingOfPower || e.id == item::crimsonShieldOfRetribution) r.rarity = 3;
}

enum Counter { Officers, Relics, Majors, Minors, Sets, Shields, Rings, Axes };
int interval(const Book& b, int counter)
{
    return b.measure("wild_relics",Metric::Limit,0,counter+1,0,1,SHRT_MAX);
}

void intervals(const Book& b, const WorldItems&, WorldItemsResult& r)
{
    for (int i = Officers; i <= Sets; ++i)
        r.counters[i] = b.roll(0,interval(b,i)-1);
}

void replaceItem(const Book& b, const WorldItem& e, WorldItemResult& r)
{
    using namespace item;
    if (e.banned || e.custom || e.id < centaurAxe || e.id == armageddonsBlade || e.id >= magicWand) return;
    auto& n = r.counters;
    const auto draw = [&](int counter, std::initializer_list<int> pool) {
        int valid[10], count = 0;
        const int cap = b.measure("wild_relics",Metric::Limit,0);
        for (int id : pool) {
            if (!e.available[id]) continue;
            if (id == crimsonShieldOfRetribution && n[Shields] >= cap) continue;
            if (id == slavasRingOfPower && (!e.commanders || n[Rings] >= cap)) continue;
            if (id == barbarianLordsAxeOfFerocity && n[Axes] >= cap) continue;
            valid[count++] = id;
        }
        if (!count) return;
        r.id = valid[b.roll(0,count-1)];
        if (r.id == crimsonShieldOfRetribution) ++n[Shields];
        if (r.id == slavasRingOfPower) ++n[Rings];
        if (r.id == barbarianLordsAxeOfFerocity) ++n[Axes];
        n[counter] = 0;
    };
    if (e.id >= angelicAlliance) {
        if (++n[Sets] >= interval(b,Sets) && !b.has("no_ferocity")) draw(Sets,{barbarianLordsAxeOfFerocity});
        return;
    }
    if (e.quality == 16) {
        if (++n[Relics] >= interval(b,Relics)) draw(Relics,{magicWand,goldTowerArrow,monstersPower,dragonheart,gateKey});
        return;
    }
    if (e.quality == 8 && ++n[Majors] >= interval(b,Majors)) draw(Majors,{crimsonShieldOfRetribution,slavasRingOfPower});
    if (e.quality == 4 && ++n[Minors] >= interval(b,Minors)) draw(Minors,{warlordsBanner});
    if (r.id < 0 && e.commanders && e.quality >= 2 && e.quality <= 8 && ++n[Officers] >= interval(b,Officers)) {
        draw(Officers,{axeOfSmashing,mithrilMail,swordOfSharpness,helmOfImmortality,pendantOfSorcery,
                       bootsOfHaste,bowOfSeeking,dragonEyeRing,hardenedShield});
        r.minor = r.id >= 0;
    }
}
}

bool bannedScroll(const Book& b, int id)
{
    if (!restrictEverywhere(b) && !b.has("filter_scrolls")) return false;
    for (const auto& entry : spells)
        if (entry.spell == id) return b.has(entry.group);
    return false;
}

void world(Book& b)
{
    if (const char* key = select(b,{"divine_dwellings","tower_training","leave_troops","leave_artifacts",
                                    "loyal_troops","demolition","accumulating_dwellings","accumulating_guards",
                                    "sylvan_centaurs","no_cheats"}))
        b.add(key,settings);

    if (const char* key = select(b,{"grounded_relics","sealed_tomes","no_magic_suppression","no_shackles",
                                    "no_campaign_relics","no_rare_relics","no_commander_relics","no_banners",
                                    "no_ferocity","no_assembly","wild_relics"}))
        b.add(key,artifacts);
    b.system("extension_heroes",extensions);
    select(b,{"filter_guilds","filter_shrines","filter_scholars","filter_scrolls","filter_heroes"});
    if (const char* key = select(b,{"ban_boats","ban_flight","ban_town_portal","ban_scrying","ban_armageddon"}))
        b.add(key,magic);

    b.system("random_starts",building,burdens,growth);
    b.metrics("random_starts",{Metric::Chance,Metric::Duration,Metric::Growth});
    b.system("guarded_mines",mines);
    b.metrics("guarded_mines",{Metric::Chance,Metric::Power});
    if (const char* key = select(b,{"random_starts","mixed_skills"})) b.add(key,training);

    for (const char* key : {"choose_laws","random_laws"})
        b.metrics(key,{Metric::Chance,Metric::Health,Metric::Growth,Metric::Power,Metric::Reward,Metric::Limit});
    if (const char* key = select(b,{"choose_laws","random_laws"})) {
        b.add(key,charter);
        b.add(key,creatureLaw);
        b.add(key,company);
        b.add(key,ambush);
        b.add(key,gifts);
        b.add(key,pair);
        b.add(key,banner);
        b.priority(key,onAdventureEnter,770);
        b.priority(key,onHeroLevel,600);
    }
    b.system("no_cartographers",scan<Cartographer>,darkness,closed);
    b.system("rich_chests",scan<Chest>,richChest);
    b.metrics("rich_chests",{Metric::Chance,Metric::Reward});
    b.system("dragonmaster");
    b.metrics("dragonmaster",{Metric::Power,Metric::Reward});
    b.system("upgraded_dwellings",promotions);
    b.metrics("upgraded_dwellings",{Metric::Chance,Metric::Limit});
    b.metrics("neighboring_recruits",{Metric::Growth,Metric::Power});
    if (const char* key = select(b,{"neighboring_recruits","upgraded_dwellings"})) {
        b.add(key,scan<Dwelling,SiteStageSettle>);
        b.add(key,residents);
    }

    select(b,{"wild_dwellings","elite_dwellings","sphinxes","power_stones"});
    b.system("wild_banks",bottle);
    for (const char* key : {"wogify","wogify_light","wogify_dense","thin_hives"})
        b.metrics(key,{Metric::Chance});
    if (const char* key = select(b,{"wogify","wogify_light","wogify_dense","thin_hives"})) b.add(key,convert);
    if (const char* key = select(b,{"wild_monsters","wild_ghosts","wild_relics","enchanted_terrain","scroll_treasure"}))
        b.add(key,plan);
    for (const char* key : {"wild_monsters","wild_ghosts"})
        b.metrics(key,{Metric::Chance,Metric::Power});
    if (const char* key = select(b,{"wild_monsters","wild_ghosts"})) b.add(key,stacks);
    b.system("wild_relics",rarities,intervals,replaceItem,banners);
    b.metrics("wild_relics",{Metric::Chance,Metric::Limit});
    b.system("enchanted_terrain",grounds);
    b.system("scroll_treasure",scroll);
    b.metrics("scroll_treasure",{Metric::Limit,Metric::Chance,Metric::Reward});
}
}
