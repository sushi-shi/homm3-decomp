#include "book.h"
#include <climits>
#include <cstdlib>

namespace Era::Native {
namespace {
namespace c = creature;
enum DescriptionKind { UnitText, ArtifactText, SkillText, SpecialtyText, SpellText, Singular, Plural };
enum Action { Stare = 1, Sacrifice = 2 };

bool soldier(int id)
{
    return id >= 0 && id <= c::dracolich && !(id >= c::notUsed1 && id <= c::notUsed4 && !(id % 2)) &&
           !(id >= c::catapult && id <= c::arrowTowers) &&
           !(id >= c::emissaryOfWar && id <= c::emissaryOfLore) &&
           !(id >= c::paladinA && id <= c::astralSpiritD);
}

int bounded(int64_t n)
{
    return int(std::clamp<int64_t>(n, 0, INT_MAX));
}

// Preserve the original percentile draw for whole percentages. A rule
// giving fractional odds still spends just one draw.
bool succeeds(const Book& b, int chance)
{
    return chance % 100 ? b.roll(1,10000) <= chance : b.roll(1,100) <= chance/100;
}

void stare(const Book& b, const StackAction& e, StackActionResult& r)
{
    if (e.creature != c::mightyGorgon || (!e.computer && !e.alternate) || e.impaired ||
        !e.enemy || !e.living || e.machine || !soldier(e.target) || unsigned(e.tier) > 6 ||
        e.count <= 0 || e.remaining <= 0 || e.targetHp <= 0 ||
        (e.tier == 6 && e.bloodDragon > 0 && e.fight >= e.bloodDragon) ||
        e.distance > b.measure("death_stare",Metric::Limit,e.speed))
        return;

    // The cursor, AI and committed order all use this exact forecast.
    const int damage = b.measure("death_stare",Metric::Power,e.targetHp,0,e.tier+1,0,e.remaining,unitsOf(e.creature,e.count));
    if (!damage) return;
    const int64_t left = e.remaining-damage;
    const int deaths = e.number - int((left+e.targetHp-1)/e.targetHp);
    r.action = Stare;
    r.damage = damage;
    r.rank = INT_MAX - std::max(1,bounded(int64_t(damage) * std::max(1,e.fight) / e.targetHp));
    const auto text = std::string("Death Stare on ") + e.targetName + "   " +
                      std::to_string(damage) + " damage, " + std::to_string(deaths) + " killed.";
    label(r.hover,text);
    label(r.log,text);
}

void stareInfo(const Book& b, const Description& e, DescriptionResult& r)
{
    if (e.kind == UnitText && e.id == c::mightyGorgon)
        label(r.text,std::string(r.text)+" Shift-click a living enemy within speed + "+
              std::to_string(b.measure("death_stare",Metric::Limit,0))+
              " hexes for Death Stare. Blood Dragons and stronger seventh-tier creatures are immune.");
}

int charges(const Book& b, int id)
{
    if (id != c::archDevil && id != c::hellBaron) return 0;
    return b.measure("devils_sacrifice",Metric::Limit,id == c::hellBaron ? 1 : 0);
}

void devilCasts(const Book& b, const Creature& e, CreatureResult& r)
{
    if (const int uses = charges(b,e.id))
        r.casts = bounded(int64_t(r.casts)+uses);
}

void sacrifice(const Book& b, const StackAction& e, StackActionResult& r)
{
    if (!charges(b,e.creature) || e.casts <= 0 || e.impaired || e.enemy || !e.living ||
        e.summoned || e.machine || !soldier(e.target) || e.initial <= 0 || e.hp <= 0 ||
        e.remaining <= 0 || e.targetHp <= 0 || e.health <= 0 || e.count > e.initial)
        return;
    // A surviving Devil can recover its wound in addition to the health
    // credited for casualties. Neither recovery can exceed the lost HP.
    const int fallen = e.initial-e.count;
    const int wound = bounded(int64_t(e.count)*e.hp-e.health);
    const int restored = fallen ? b.measure("devils_sacrifice",Metric::Health,e.hp,0,0,0,
                                           bounded(int64_t(fallen)*e.hp),unitsOf(e.creature,fallen)) : 0;
    const int missing = bounded(int64_t(restored)+wound);
    if (!missing) return;
    const int recovered = std::min(missing,e.remaining);
    if (e.computer) {
        // Keep elite troops. Spend a charge only for a substantial recovery
        // and prefer a cheap donor whose health is not wasted at the cap.
        if (int64_t(e.count)*10 > int64_t(e.initial)*7 || recovered < e.hp || e.tier >= 6 ||
            e.remaining > b.measure("devils_sacrifice",Metric::Cost,missing)) return;
        const int64_t value = int64_t(std::max(1,e.fight))*e.number;
        r.rank = int(std::min<int64_t>(INT_MAX-1,std::min<int64_t>(INT_MAX,value/recovered)*1000 +
                                                    value%recovered*1000/recovered));
    }
    const int64_t total = int64_t(e.health)+recovered;
    r.action = Sacrifice;
    r.count = int((total+e.hp-1)/e.hp);
    r.lost = int(int64_t(r.count)*e.hp-total);
    const auto text = std::string("Sacrifice ") + e.targetName + " to restore " +
                      std::to_string(recovered) + " HP to " + e.name + ".";
    label(r.hover,text);
    label(r.log,text);
}

void devilInfo(const Book& b, const Description& e, DescriptionResult& r)
{
    if (e.kind == UnitText && charges(b,e.id))
        label(r.text,std::string(r.text)+" Sacrifice a living ally for its remaining HP. Uses per battle " +
                     std::to_string(charges(b,e.id)) + ".");
}

void replaceEagleEye(const Book&, const Scenario&, ScenarioResult& r)
{
    r.disableEagleEye = 1;
}

int insight(const DeployLeader& h)
{
    return h.skills[skill::eagleEye] + (h.specialty == skill::eagleEye) +
           h.worn[item::birdOfPerception] + h.worn[item::stoicWatchman] + 2*h.worn[item::emblemOfCognizance];
}

void suppress(const Book&, const BattleDeploy& e, BattleDeployResult& r)
{
    constexpr int opening = 3;
    if (e.stage != opening || e.leaders[0].id < 0 || e.leaders[1].id < 0) return;
    const int margin = insight(e.leaders[0])-insight(e.leaders[1]);
    if (!margin) return;
    const int loser = margin > 0;
    for (int id=skill::fireMagic; id<=skill::earthMagic; ++id)
        r.skillChanges[loser*28+id] = -std::min(e.leaders[loser].skills[id],std::abs(margin));
}

void suppressionInfo(const Book&, const Description& e, DescriptionResult& r)
{
    if (e.kind == SkillText && e.id == skill::eagleEye) {
        if (!e.rank) label(r.text,"Elemental Suppression");
        else label(r.text,std::string("{")+e.rankName+" Elemental Suppression}\n\nGrants "+
                   std::to_string(e.rank)+" suppression. Each point above the opposing hero lowers all four of their elemental schools by one rank for this battle.");
    } else if (e.kind == SpecialtyText && !e.ability && e.subject == skill::eagleEye) {
        label(r.text,"Adds one point of Elemental Suppression.");
    } else if (e.kind == ArtifactText && e.id >= item::birdOfPerception && e.id <= item::emblemOfCognizance) {
        const std::string old = r.text;
        const auto title = old.find('}');
        label(r.text,(title == std::string::npos ? std::string() : old.substr(0,title+1)+"\n\n") +
                     "Elemental Suppression +" + (e.id == item::emblemOfCognizance ? "2." : "1."));
    }
}

void guardInfo(const Book& b, const Description& e, DescriptionResult& r)
{
    if (e.kind == UnitText && e.id == c::warZealot) {
        char chance[16];
        std::snprintf(chance,sizeof chance,"%g%%",b.measure("interceptors",Metric::Chance,0,0,0,0,10000,unitsOf(c::warZealot))/100.0);
        label(r.text,std::string(r.text)+" With Magic Mirror, one War Zealot has a "+chance+
              " chance to intercept and possibly reflect a spell aimed at one ally. Larger stacks improve the chance.");
    }
}

void train(const Book&, const Turn& e, TurnResult& r)
{
    if (e.phase != TurnPhaseBegin || e.day <= 1 || unsigned(e.player) >= 8) return;
    if (e.subject == TurnSubjectSummary) {
        r.walk = WalkHeroes;
        r.refresh = e.players[e.player].localHuman;
        return;
    }
    const auto& h = e.hero;
    if (e.subject != TurnSubjectHero || unsigned(h.faction) > 8 || h.faction == 4 ||
        (h.faction == 8 && e.policy.neutral) || !soldier(h.upgraded)) return;
    for (int i=0; i<7; ++i) {
        const auto& stack = e.army[i];
        if (stack.count > 0 && stack.unit != h.upgraded && (stack.unit == c::peasant || stack.unit == h.basic)) {
            r.army[i].replace = 1;
            r.army[i].unit = h.upgraded;
            r.army[i].upgrade = 1;
        }
    }
}

struct Partners {
    std::vector<int> species[2];
};

// The first two entries of a training line are the pupil and its upgrade.
// Other species may serve as teachers, even when they belong to both lines.
const Partners rivals[] = {
    {{{12,13,150},{54,55,153}}}, {{{41,152},{83,155}}}, {{{36,37},{52,53}}},
    {{{88,89,140},{18,19,20,21}}}, {{{118,119},{42,43}}}, {{{26,27,151},{68,69,154}}},
    {{{135},{102,103}}}, {{{10,11},{66,67}}}
};
const Partners schools[] = {
    {{{34,35,136},{8,9,169}}}, {{{2,3,137,170,171},{18,19,137,170,171}}},
    {{{4,5,130,131,158},{92,93,130,131,158}}}, {{{52,53,164},{114,129,164}}}
};

void camp(const Book& b, const CompanyRelations& e, CompanyRelationsResult& r)
{
    if (unsigned(e.pair) >= 12) return;
    const bool feud = e.pair < 8;
    const auto& pair = feud ? rivals[e.pair] : schools[e.pair-8];
    int64_t strength[2]{}, pupils[2]{};
    for (int side=0; side<2; ++side) {
        const auto& line = pair.species[side];
        for (const auto& t : e.troops) {
            if (t.count <= 0 || t.hp <= 0 || std::find(line.begin(),line.end(),t.unit) == line.end()) continue;
            const int64_t hp = int64_t(t.count)*t.hp;
            strength[side] += hp;
            if (t.unit == line[0]) pupils[side] += hp;
        }
        if (!strength[side]) return;
    }
    if (feud) {
        if (e.morale <= -3) return;
        const int risk = b.measure("creature_relationships",Metric::Chance,1400,e.diplomacy,e.luck);
        if (succeeds(b,std::min(10000,risk*(1-std::min(0,e.morale)))))
            label(r.notes[0],std::string(e.hero)+" could not keep the peace between the "+
                  b.name(thingUnits,pair.species[0][0])+" and "+b.name(thingUnits,pair.species[1][0])+
                  ". Morale falls by one for the next battle.");
        return;
    }
    // A single draw can train either or both sides. The probability is
    // based on combined health and independent of how the army was split.
    if (!pupils[0] && !pupils[1]) return;
    const int roll = b.roll(1,100);
    std::string note;
    for (int side=0; side<2; ++side) {
        if (!pupils[side] || roll > std::clamp<int64_t>(strength[1-side]*5/pupils[side],1,25)) continue;
        const auto& line = pair.species[side];
        for (int i=0; i<7; ++i)
            if (e.troops[i].unit == line[0] && e.troops[i].count > 0) r.units[i] = line[1];
        note += "\n" + b.name(thingUnits,line[0]) + " trained as " + b.name(thingUnits,line[1]) + ".";
    }
    if (!note.empty()) label(r.notes[0],std::string(e.hero)+"'s troops trained together."+note);
}

void reshape(const Book& b, const Metamorph& e, MetamorphResult& r)
{
    constexpr int original = c::earthMessenger;
    if (e.origin != original || e.count < 1 || !soldier(e.unit) || e.hp[e.unit] < 1 || e.hp[original] < 1)
        return;
    if (e.phase == 2) {
        // Rounding down to whole creatures when assuming a form is free.
        // Count fallen bodies in each form, then round the total loss once.
        const int64_t hp = e.hp[original];
        const int64_t loss = int64_t(e.lost)*hp + e.wound +
                             int64_t(std::max(0,e.current-e.count))*e.hp[e.unit];
        r.unit = original;
        r.count = std::max(1,e.initial-bounded((loss+hp-1)/hp));
        return;
    }
    const auto count = [&](int id) {
        if (!soldier(id) || id == e.unit || id == original || !e.room[id] ||
            e.high[id] < 1 || e.hp[id] < 1) return 0;
        const int64_t n = (int64_t(e.hp[e.unit])*e.count-e.wound)/e.hp[id];
        return n > INT_MAX ? 0 : int(n);
    };
    int id = e.victim;
    if (!e.phase) {
        if (e.unit != original) return;
        int available[197], n=0;
        const int tier = b.measure("metamorphs",Metric::Limit,7,0,0,0,7);
        for (int i=0; i<197; ++i)
            if (e.level[i] >= 1 && e.level[i] < tier && e.fight[i] > 0 && count(i))
                available[n++] = i;
        if (!n) return;
        id = available[b.roll(0,n-1)];
    }
    const int n = count(id);
    if (n <= 0) return;
    r.unit = id;
    r.count = n;
    label(r.notice,std::string(e.count == 1 ? "Metamorph becomes " : "Metamorphs become ") +
                   b.name(n == 1 ? thingUnit : thingUnits,id) + ".");
}

void formInfo(const Book&, const Description& e, DescriptionResult& r)
{
    if (e.id != c::earthMessenger) return;
    if (e.kind == Singular) label(r.text,"Metamorph");
    else if (e.kind == Plural) label(r.text,"Metamorphs");
    else if (e.kind == UnitText)
        label(r.text,"Assumes a random form on its first turn and can take the form of enemies it kills. Survivors return as Metamorphs.");
}

void formRanks(const Book& b, const CreatureRanks& e, CreatureRanksResult& r)
{
    if (e.unit != c::earthMessenger || e.basic) return;
    const auto replace = [&](int oldKind, int oldDetail, int kind, int detail, int base) {
        RankRow* row = nullptr;
        for (auto& entry : r.rows) {
            if (entry.kind == oldKind && entry.detail == oldDetail) {
                row = &entry;
                break;
            }
            if (!entry.kind && !row) row = &entry;
        }
        if (!row) return;
        *row = {kind,detail,{}};
        for (int rank=1; rank<=10; ++rank)
            row->level[rank] = b.measure("metamorphs",Metric::Power,base,rank,0,0,255);
    };
    replace('a',10,'W','+',0);
    replace('p',67,'r',75,30);
}

void crossbow(const Book& b, const Creature& e, CreatureResult& r)
{
    if (e.id == c::marksman)
        r.maxDamage = b.measure("piercing_shot",Metric::Power,r.maxDamage,0,0,r.minDamage);
}

void bolt(const Book&, const Bolt& e, BoltResult& r)
{
    if (e.defense <= 0) return;
    if (e.unit == c::archer) r.defense = e.defense - e.defense/10;
    if (e.unit == c::marksman) r.defense = std::max(0,e.defense-e.defense/5-3);
}

void boltInfo(const Book&, const Description& e, DescriptionResult& r)
{
    if (e.id == c::archer) {
        if (e.kind == Singular) label(r.text,"Crossbowman");
        else if (e.kind == Plural) label(r.text,"Crossbowmen");
        else if (e.kind == UnitText) label(r.text,"Shots ignore 10% of Defense.");
    } else if (e.id == c::marksman && e.kind == UnitText) {
        label(r.text,"Shots ignore 20% plus three Defense. Unless stopped by Air Shield the bolt can strike an enemy directly behind the target for half base damage.");
    }
}

void enhance(const Book&, const FactionSetup&, FactionSetupResult& r)
{
    r.options.enhanced = 1;
}

// Absolute species changes are applied to the base catalogue before
// faction replacements, roster modifiers and permanent training.
void stats(const Book&, const Creature& e, CreatureResult& r)
{
    switch (e.id) {
    case c::archer: r.attack = 7; r.defense = 4; break;
    case c::marksman: r.attack = 7; r.defense = 5; break;
    case c::griffin: r.maxDamage = 7; break;
    case c::royalGriffin: r.hitPoints = 30; r.maxDamage = 7; r.cost[resource::gold] = 275; break;
    case c::archangel: r.cost[resource::gems] = 2; break;
    case c::dwarf: r.minDamage = 3; break;
    case c::battleDwarf: r.defense = 8; r.minDamage = 3; break;
    case c::grandElf: r.defense = 6; break;
    case c::silverPegasus: r.attack = 10; r.cost[resource::gold] = 300; break;
    case c::warUnicorn: r.attack = 16; r.defense = 15; r.cost[resource::gold] = 1000; break;
    case c::greenDragon: r.speed = 12; r.cost[resource::gold] = 2500; break;
    case c::stoneGargoyle: r.hitPoints = 20; r.defense = 8; break;
    case c::obsidianGargoyle: r.hitPoints = 20; r.defense = 10; break;
    case c::ironGolem: r.defense = 12; break;
    case c::genie: r.hitPoints = 45; r.cost[resource::gold] = 600; break;
    case c::masterGenie: r.hitPoints = 50; r.attack = 13; r.defense = 13; r.cost[resource::gold] = 750; break;
    case c::giant: r.hitPoints = 200; r.speed = 8; r.cost[resource::gold] = 2500; break;
    case c::imp: r.flying = true; break;
    case c::familiar: r.flying = true; break;
    case c::gog: r.hitPoints = 15; r.speed = 6; break;
    case c::magog: r.hitPoints = 15; r.speed = 8; break;
    case c::cerberus: r.minDamage = 4; break;
    case c::hornedDemon: r.attack = 12; r.defense = 12; r.cost[resource::gold] = 300; break;
    case c::pitFiend: r.minDamage = 8; r.maxDamage = 14; break;
    case c::pitLord: r.hitPoints = 50; r.attack = 14; r.defense = 14; r.minDamage = 8; r.maxDamage = 14; break;
    case c::devil: r.hitPoints = 175; break;
    case c::archDevil: r.hitPoints = 225; break;
    case c::zombie: r.attack = 6; r.defense = 6; break;
    case c::wight: r.hitPoints = 20; break;
    case c::wraith: r.hitPoints = 20; r.attack = 8; r.defense = 8; r.cost[resource::gold] = 250; break;
    case c::boneDragon: r.defense = 20; r.cost[resource::gold] = 2000; break;
    case c::ghostDragon: r.attack = 22; r.defense = 20; r.cost[resource::gold] = 3500; break;
    case c::harpy: r.hitPoints = 15; break;
    case c::harpyHag: r.hitPoints = 15; break;
    case c::beholder: r.cost[resource::gold] = 275; break;
    case c::evilEye: r.cost[resource::gold] = 300; break;
    case c::medusa: r.hitPoints = 30; r.shots = 6; r.cost[resource::gold] = 350; break;
    case c::medusaQueen: r.hitPoints = 35; r.shots = 12; r.cost[resource::gold] = 400; break;
    case c::manticore: r.maxDamage = 22; r.speed = 8; break;
    case c::scorpicore: r.hitPoints = 90; r.defense = 16; r.maxDamage = 22; r.cost[resource::gold] = 1100; break;
    case c::redDragon: r.hitPoints = 200; r.cost[resource::gold] = 2700; break;
    case c::wolfRider: r.hitPoints = 12; break;
    case c::wolfRaider: r.hitPoints = 12; r.cost[resource::gold] = 150; break;
    case c::orcChieftain: r.attack = 9; r.defense = 6; r.cost[resource::gold] = 200; break;
    case c::thunderbird: r.hitPoints = 75; r.cost[resource::gold] = 850; break;
    case c::cyclopsKing: r.hitPoints = 80; break;
    case c::behemoth: r.attack = 16; r.defense = 18; r.cost[resource::gold] = 2000; break;
    case c::ancientBehemoth: r.attack = 18; r.defense = 22; r.cost[resource::gold] = 4000; break;
    case c::gnollMarauder: r.hitPoints = 7; break;
    case c::lizardman: r.hitPoints = 15; break;
    case c::basilisk: r.hitPoints = 40; r.cost[resource::gold] = 350; break;
    case c::greaterBasilisk: r.hitPoints = 50; r.cost[resource::gold] = 425; break;
    case c::wyvern: r.hitPoints = 75; break;
    case c::wyvernMonarch: r.hitPoints = 90; r.cost[resource::gold] = 1200; break;
    case c::airElemental: r.flying = true; break;
    case c::earthElemental: r.maxDamage = 10; break;
    case c::fireElemental: r.minDamage = 5; r.maxDamage = 8; break;
    case c::waterElemental: r.minDamage = 4; r.maxDamage = 6; break;
    case c::psychicElemental: r.speed = 5; r.cost[resource::gold] = 900; r.flying = true; break;
    case c::magicElemental: r.hitPoints = 90; r.speed = 6; r.cost[resource::gold] = 1300; r.flying = true; break;
    case c::iceElemental: r.defense = 12; r.minDamage = 4; r.maxDamage = 6; r.cost[resource::gold] = 350; break;
    case c::magmaElemental: r.attack = 12; r.defense = 12; r.cost[resource::gold] = 450; break;
    case c::stormElemental: r.attack = 10; r.defense = 10; r.cost[resource::gold] = 300; r.flying = true; break;
    case c::energyElemental: r.minDamage = 5; r.maxDamage = 8; break;
    case c::firebird: r.growth = 1; r.cost[resource::gold] = 2000; break;
    case c::phoenix: r.defense = 21; r.speed = 20; r.growth = 1; r.cost[resource::gold] = 3000; break;
    case c::faerieDragon: r.attack = 26; r.defense = 26; r.minDamage = 40; r.maxDamage = 60;
        r.cost[resource::gold] = 12000; break;
    case c::rustDragon: r.maxDamage = 75; break;
    case c::enchanter: r.maxDamage = 16; break;
    case c::sharpshooter: r.low = 10; r.high = 16; r.town = 1; break;
    case c::peasant: r.hitPoints = 2; break;
    case c::boar: r.hitPoints = 25; r.attack = 7; r.defense = 7; r.minDamage = 3; r.maxDamage = 7;
        r.cost[resource::gold] = 200; r.tier = 2; r.town = 6; break;
    case c::mummy: r.hitPoints = 40; r.attack = 8; r.defense = 10; r.minDamage = 5; r.maxDamage = 10; r.tier = 3;
        r.town = 4; break;
    case c::nomad: r.attack = 10; r.minDamage = 4; r.speed = 8; r.cost[resource::gold] = 250; break;
    case c::rogue: r.hitPoints = 15; r.cost[resource::gold] = 125; break;
    case c::troll: r.cost[resource::gold] = 550; r.town = 7; break;
    case c::supremeArchangel: r.speed = 19; r.cost[resource::gold] = 20000; r.cost[resource::gems] = 15;
        r.mindImmune = true; break;
    case c::diamondDragon: r.attack = 37; r.defense = 37; r.speed = 17; r.cost[resource::gold] = 16000;
        r.cost[resource::crystal] = 15; break;
    case c::lordOfThunder: r.attack = 34; r.defense = 34; r.cost[resource::gold] = 20000;
        r.cost[resource::gems] = 15; break;
    case c::hellBaron: r.hitPoints = 450; r.attack = 36; r.defense = 38; r.speed = 18;
        r.cost[resource::gold] = 18000; r.cost[resource::mercury] = 15; break;
    case c::bloodDragon: r.minDamage = 50; r.attack = 32; r.defense = 38; r.speed = 15;
        r.cost[resource::gold] = 14000; r.cost[resource::mercury] = 10; break;
    case c::darknessDragon: r.attack = 35; r.defense = 35; r.speed = 16; r.cost[resource::gold] = 16000;
        r.cost[resource::sulfur] = 15; break;
    case c::ghostBehemoth: r.attack = 26; r.defense = 32; r.speed = 10; r.cost[resource::gold] = 16000;
        r.cost[resource::crystal] = 10; r.flying = false; break;
    case c::hellHydra: r.attack = 28; r.defense = 30; r.minDamage = 40; r.maxDamage = 70; r.speed = 8;
        r.cost[resource::gold] = 14000; r.cost[resource::sulfur] = 10; break;
    case c::sacredPhoenix: r.attack = 33; r.defense = 33; r.cost[resource::gold] = 10000;
        r.cost[resource::mercury] = 10; break;
    case c::ghost: r.hitPoints = 10; r.attack = 6; r.defense = 6; r.minDamage = 2; r.maxDamage = 4;
        r.cost[resource::gold] = 350; r.town = 4; break;
    case c::fireMessenger: r.hitPoints = 80; r.attack = 16; r.defense = 11; r.minDamage = 15; r.maxDamage = 25;
        r.speed = 7; r.town = 8; break;
    case c::earthMessenger: r.hitPoints = 100; r.attack = 12; r.defense = 18; r.minDamage = 10; r.maxDamage = 18;
        r.town = 8; break;
    case c::airMessenger: r.hitPoints = 70; r.attack = 15; r.defense = 13; r.minDamage = 8; r.maxDamage = 28;
        r.speed = 8; r.town = 8; break;
    case c::waterMessenger: r.hitPoints = 90; r.attack = 14; r.defense = 15; r.minDamage = 12; r.maxDamage = 20;
        r.speed = 6; r.town = 8; break;
    case c::gorynych: r.speed = 10; r.wide = true; r.flying = true; r.king = true; r.breath = false;
        r.around = false; r.mindImmune = false; break;
    case c::warZealot: r.cost[resource::gold] = 700; r.town = 0; break;
    case c::arcticSharpshooter: r.hitPoints = 30; r.defense = 15; r.minDamage = 10; r.maxDamage = 16; r.shots = 24;
        r.tier = 4; r.town = 2; r.cost[resource::gold] = 750; r.mindImmune = true; break;
    case c::lavaSharpshooter: r.hitPoints = 25; r.attack = 16; r.defense = 12; r.maxDamage = 12; r.shots = 12;
        r.tier = 4; r.town = 5; r.cost[resource::gold] = 750; break;
    case c::nightmare: r.attack = 18; r.defense = 16; r.minDamage = 20; r.maxDamage = 25; r.town = 3; break;
    case c::sylvanCentaur: r.hitPoints = 20; r.defense = 7; r.cost[resource::gold] = 300; break;
    case c::sorceress: r.maxDamage = 13; break;
    default: break;
    }
}

enum Spell {
    Mine=11, FireWall=13, Arrow=15, IceBolt=16, Lightning=17, Implosion=18, Chain=19,
    FrostRing=20, Fireball=21, Inferno=22, Meteor=23, Armageddon=26,
    Shield=27, AirShield=28, FireShield=29, AirWard=30, FireWard=31, WaterWard=32, EarthWard=33,
    Mirror=36, Bless=41, Curse=42, Bloodlust=43, Weakness=45, StoneSkin=46, Sorrow=50,
    Haste=53, Slayer=55, Frenzy=56, Thunder=57, Poison=71,
    Disease=73, Dispel=78, Acid=80
};

struct Ward { int unit, spell, rank; };
constexpr Ward wards[] = {
    {c::firebird,FireShield,1}, {c::phoenix,FireShield,1},
    {c::giant,AirWard,2}, {c::titan,AirWard,2}, {c::lordOfThunder,AirWard,2}, {c::thunderbird,AirWard,2},
    {c::devil,FireWard,2}, {c::archDevil,FireWard,2}, {c::hellBaron,FireWard,2},
    {c::angel,WaterWard,2}, {c::archangel,WaterWard,2}, {c::supremeArchangel,WaterWard,2},
    {c::behemoth,EarthWard,2}, {c::ancientBehemoth,EarthWard,2}, {c::ghostBehemoth,EarthWard,2},
    {c::battleDwarf,Slayer,3}, {c::champion,Shield,1}, {c::silverPegasus,AirShield,1},
    {c::unicorn,Mirror,1}, {c::warUnicorn,Mirror,1}
};

void perks(const Book&, const MonsterPerk& e, MonsterPerkResult& r)
{
    for (const auto& w : wards)
        if (w.unit == e.unit) {
            r.spell = w.spell;
            r.rank = w.rank;
        }
    switch (e.unit) {
    case c::ghostBehemoth: r.counters = 2; break;
    case c::behemoth: case c::ancientBehemoth: case c::rustDragon: case c::rogue: case c::gorynych:
        r.counters = 1; break;
    case c::devil: case c::archDevil: case c::hellBaron: r.reach = 30; break;
    case c::ghost: r.decay = 1; break;
    default: break;
    }
    if (e.trained) {
        if (e.unit == c::ancientBehemoth || e.unit == c::ghostBehemoth) r.penetration = 40;
        if (e.unit == c::nomad) r.slowImmune = 1;
    }
}

void decay(const Book& b, const TroopLoss& e, TroopLossResult& r)
{
    if (e.unit == c::ghost && e.count > 100)
        r.lost = e.count - b.measure("enhanced_monsters",Metric::Growth,e.count,0,0,1,e.count,unitsOf(e.unit,e.count));
}

void exposure(const Book& b, const MagicExposure& e, MagicExposureResult& r)
{
    switch (e.spell) {
    case Mine: case FireWall: case Fireball: case Inferno: case Armageddon: case FireShield:
        if (e.unit != c::mummy && e.unit != c::ghost) return;
        break;
    case IceBolt: case FrostRing: case Lightning: case Chain: case Thunder: case Implosion: case Meteor:
        if (e.unit != c::ghost) return;
        break;
    default: return;
    }
    r.percent = b.measure("enhanced_monsters",Metric::Power,r.percent);
}

// Positive factors count spell power per attacker. Negative factors
// divide the attacking population. Zero uses the duration for this rank.
struct Reaction {
    int unit, spell, chance, factor;
    bool living, suppressReply;
};
constexpr Reaction blows[] = {
    {c::walkingDead,Disease,20,0,true,false},
    {c::redDragon,Fireball,20,1,false,true},
    {c::azureDragon,IceBolt,20,4,false,true},
    {c::crystalDragon,Arrow,20,6,false,true},
    {c::giant,Lightning,20,1,false,true},
    {c::blackDragon,Acid,20,0,false,true},
    {c::wyvern,Poison,20,0,true,true},
    {c::boneDragon,Sorrow,20,0,false,true}
};
constexpr Reaction shots[] = {
    {c::beholder,Weakness,10,0,false,false},
    {c::evilEye,Weakness,20,0,false,false},
    {c::lizardman,Disease,10,0,true,false},
    {c::lizardWarrior,Disease,20,0,true,false},
    {c::arcticSharpshooter,Dispel,100,0,false,false},
    {c::lavaSharpshooter,Fireball,100,-2,false,false}
};
constexpr Reaction mummy{c::mummy,Curse,100,0,false,false};

void react(const Book& b, const Instinct& e, InstinctResult& r, const Reaction& power)
{
    if (e.unit != power.unit || (power.living && !e.living) ||
        (power.chance < 100 && b.roll(1,100) > power.chance)) return;
    r.spell = power.spell;
    r.rank = 1;
    r.hold = power.suppressReply;
    r.by = power.factor || power.spell == Acid || power.spell == Dispel ? InstinctByAttacker : InstinctByTouch;
    r.power = power.factor > 0 ? bounded(int64_t(e.count)*power.factor) :
              power.factor < 0 ? std::max(1,e.count/(-power.factor)) :
              b.measure("enhanced_monsters",Metric::Duration,1,r.rank,0,1,255);
    if (e.unit == c::blackDragon) r.damage = bounded(int64_t(e.count)*15);
    if (e.unit == c::wyvern) {
        r.damage = bounded(int64_t(e.count)*10);
        r.effect = 8;
    }
    if (e.unit == c::mummy) label(r.note,"The Mummies curse their attackers.");
}

struct Element { int base, upgrade, boon, shield; };
constexpr Element elements[] = {
    {c::airElemental, c::stormElemental,Haste,AirShield},
    {c::fireElemental,c::energyElemental,Bloodlust,FireShield},
    {c::waterElemental,c::iceElemental,Bless,Mirror},
    {c::earthElemental,c::magmaElemental,StoneSkin,Shield}
};

void activate(const Book& b, const Instinct& e, InstinctResult& r)
{
    if ((e.unit == c::hydra || e.unit == c::chaosHydra) && e.wounds > 0 &&
        succeeds(b,b.measure("enhanced_monsters",Metric::Chance,0))) {
        r.heal = b.measure("enhanced_monsters",Metric::Health,10,0,0,0,e.wounds,unitsOf(e.unit,e.count));
        label(r.note,"Regeneration restores "+std::to_string(r.heal)+" HP.");
    } else if (e.unit == c::troll && e.count < e.initial) {
        r.revive = 1;
        r.wound = b.roll(1,30);
    } else {
        for (const auto& element : elements) {
            if (e.unit != element.base && e.unit != element.upgrade) continue;
            const int roll = b.roll(1,100);
            if (roll > 30) return;
            r.by = InstinctByTouch;
            r.spell = roll <= 15 ? element.boon : element.shield;
            r.rank = e.unit == element.base ? 1 : 2;
            r.power = b.measure("enhanced_monsters",Metric::Duration,1,r.rank,0,1,r.spell == AirShield ? 3 : 255);
            return;
        }
    }
}

void instincts(const Book& b, const Instinct& e, InstinctResult& r)
{
    if (e.count <= 0) return;
    switch (e.step) {
    case InstinctAim:
        if (e.unit == c::boar && b.roll(1,100) <= 30) {
            r.spell = Frenzy;
            r.power = r.rank = 1;
            r.by = InstinctByTouch;
        }
        break;
    case InstinctRest: activate(b,e,r); break;
    case InstinctShot:
        for (const auto& power : shots) react(b,e,r,power);
        break;
    case InstinctAnswer:
    case InstinctBlow:
        for (const auto& power : blows) react(b,e,r,power);
        break;
    case InstinctCurse: react(b,e,r,mummy); break;
    default: break;
    }
}

void perksInfo(const Book& b, const Description& e, DescriptionResult& r)
{
    if (e.kind != UnitText) return;
    std::string text = r.text;
    const auto power = [&](const Reaction& p, const char* method) {
        if (p.unit == e.id)
            text += std::string(" ")+method+" "+std::to_string(p.chance)+"% "+b.name(thingSpell,p.spell)+".";
    };
    for (const auto& p : blows) power(p,"Melee");
    for (const auto& p : shots) power(p,"Shots");
    for (const auto& w : wards) if (w.unit == e.id) text += " "+b.name(thingSpell,w.spell)+".";
    for (const auto& el : elements)
        if (el.base == e.id || el.upgrade == e.id)
            text += " May gain "+b.name(thingSpell,el.boon)+" or "+b.name(thingSpell,el.shield)+" on activation.";
    switch (e.id) {
    case c::wight: text += " 10% chance to paralyze living enemies."; break;
    case c::wraith: case c::manticore: text += " 20% chance to paralyze living enemies."; break;
    case c::greenDragon: text += " 20% chance to poison living enemies."; break;
    case c::goldDragon: text += " 20% chance to petrify enemies."; break;
    case c::ghostDragon: text += " Takes half physical damage."; break;
    case c::hydra: case c::chaosHydra: text += " May regenerate wounds on activation."; break;
    case c::ghost: text += " Vulnerable to destructive spells. Large stacks decay each morning."; break;
    case c::boar: text += " May enter Frenzy in melee."; break;
    case c::mummy: text += " Curses attackers. Vulnerable to fire."; break;
    case c::troll: text += " Regenerates one lost Troll on activation."; break;
    case c::behemoth: case c::ancientBehemoth: case c::rustDragon: case c::rogue: case c::gorynych:
        text += " One extra retaliation."; break;
    case c::ghostBehemoth: text += " Two extra retaliations."; break;
    case c::devil: case c::archDevil: case c::hellBaron: text += " Can reach the entire field."; break;
    default: break;
    }
    label(r.text,text);
}
}

void beasts(Book& b)
{
    b.system("enhanced_monsters",enhance,stats,perks,decay,exposure,instincts,perksInfo);
    b.metrics("enhanced_monsters",{Metric::Growth,Metric::Chance,Metric::Health,Metric::Power,Metric::Duration});
    b.system("death_stare",stare,stareInfo);
    b.metrics("death_stare",{Metric::Power,Metric::Limit});
    b.system("devils_sacrifice",devilCasts,sacrifice,devilInfo);
    b.metrics("devils_sacrifice",{Metric::Health,Metric::Limit,Metric::Cost});
    b.system("elemental_suppression",replaceEagleEye,suppress,suppressionInfo);
    b.system("interceptors",guardInfo);
    b.metrics("interceptors",{Metric::Chance});
    b.system("creature_relationships",camp);
    b.metrics("creature_relationships",{Metric::Chance});
    b.system("masters_of_life",train);
    b.system("metamorphs",reshape,formInfo,formRanks);
    b.metrics("metamorphs",{Metric::Limit,Metric::Power});
    b.system("piercing_shot",crossbow,bolt,boltInfo);
    b.metrics("piercing_shot",{Metric::Power});
    b.priority("masters_of_life",onTurn,2800);
    b.priority("elemental_suppression",onBattleDeploy,320);
    b.priority("metamorphs",onCreatureRanks,1100);
}
}
