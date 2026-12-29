#include "../vm/rules/internal.h"

namespace Era::Native {
namespace {
using Rules::require;
using Rules::Node;

void range(const std::string& field, int& low, int& high)
{
    low = 1;
    if (field == "heroes") high = 8;
    else if (field == "skills") { low = 8; high = 28; }
    else if (field == "buildings") high = 2;
    else if (field == "goodMorale" || field == "goodLuck") high = 24;
    else if (field == "badMorale" || field == "badLuck") high = 12;
    else if (field == "soloSpeed") high = 15;
    else Rules::fail("unknown limit " + field);
}

void limits(const Book& game, const Scenario&, ScenarioResult& r)
{
    r.maxHeroes = game.limit("heroes",r.maxHeroes);
    r.maxSkills = std::max(r.maxSkills,game.limit("skills"));
    r.tenSkills |= r.maxSkills >= 10;
    r.moraleMin = -game.limit("badMorale",-r.moraleMin);
    r.moraleMax = game.limit("goodMorale",r.moraleMax);
    r.luckMin = -game.limit("badLuck",-r.luckMin);
    r.luckMax = game.limit("goodLuck",r.luckMax);
    r.unarmedSpeed = game.limit("soloSpeed",r.unarmedSpeed);
}

void grant(const Book& b, const NewGame& e, NewGameResult& r)
{
    for (int i=0; i<8; ++i) {
        if (!e.players[i].occupied) continue;
        Bonus& wallet = r.bonuses[i];
        const auto& amount = b.data.endowment;
        wallet.wood += amount[0];
        wallet.mercury += amount[1];
        wallet.ore += amount[2];
        wallet.sulfur += amount[3];
        wallet.crystal += amount[4];
        wallet.gems += amount[5];
        wallet.gold += amount[6];
    }
}

void construction(const Book& b, const Construction& e, ConstructionResult& r)
{
    // The construction code consumes the first permit and queries the
    // extra permit. Both human and computer players pay the posted price.
    r.allowSecond = b.limit("buildings",1)==2 && !e.built;
}

void rates(const Book& b, const SkillRules& e, SkillRulesResult& r)
{
    if (e.rank < 1) return;
    for (const auto& [id,row] : b.data.skillRates) {
        const float fraction = row[std::min(e.rank,3)-1]/10000.0f;
        static_assert(sizeof fraction == sizeof r.factor[id]);
        std::memcpy(&r.factor[id], &fraction, sizeof fraction);
    }
}

void upgrade(const Book& b, const HillFort& e, HillFortResult& r)
{
    const auto& d = b.data;
    const auto local = d.fort.find(e.creature);
    if (!e.mapSetup && !e.elsewhere && local != d.fort.end()) {
        r.upgrade = local->second;
        return;
    }
    const auto usual = d.upgrades.find(e.creature);
    if (usual != d.upgrades.end()) r.upgrade = usual->second;
}

void creatureTraits(const Book& b, const Creature& e, CreatureResult& r)
{
    if (!b.data.traits.count(e.id)) return;
    const auto set = [&](int& v,const char* key) { v = b.trait(e.id,key,v); };
    set(r.town,"faction");
    set(r.alive,"alive");
    set(r.morale,"morale");
    set(r.freeAttack,"freeAttack");
    set(r.returnAfterAttack,"returnAfterAttack");
    set(r.undead,"undead");
    set(r.dragon,"dragon");
    set(r.twice,"twice");
    set(r.fireImmune,"fireImmune");
    set(r.noMeleePenalty,"noMeleePenalty");
    const int bonus = b.trait(e.id,"fightRate");
    if (bonus)
        r.fight = int(std::clamp<int64_t>(int64_t(r.fight)*(10000+bonus)/10000,1,INT_MAX));
}

// A defender spends the normal response, including the usual restrictions
// on a second retaliation. The host checks both formations a second time.
void reply(const Book& b,const BattleStrike& e,BattleStrikeResult& r)
{
    if (e.stage!=0 || r.response) return;
    const auto& hit=e.impact;
    const auto& a=hit.source;
    const auto& d=hit.target;
    if (a.stack.life!=1 || d.stack.life!=1 || d.disabled || d.retaliations<=0) return;
    if (hit.ranged) {
        if (b.trait(d.stack.unit,"returnShot") && (!a.freeAttack || d.hero>=0))
            r.response=1;
    } else if (b.trait(d.stack.unit,"firstStrike") && !b.trait(a.stack.unit,"firstStrike") &&
               !a.freeAttack && !a.siege)
        r.response=1;
}

void quiet(const Book& b,const FiringEffect& e,FiringEffectResult& r)
{
    if (e.hero>=0 && e.blind>0 && b.trait(e.unit,"quietShot")) r.preserveBlind=1;
}
void sidestep(const Book& b, const AvoidSpell& e, AvoidSpellResult& r)
{
    if (e.indirect && b.trait(e.creature,"avoidArea")) {
        r.evade = 1;
        label(r.log,"The troops evade the area spell.");
    }
}

void impact(const Book& b,const BattleDamage& e,BattleDamageResult& r)
{
    const auto& hit=e.hit.impact;
    if (e.hit.step==2 && !hit.direct && b.trait(hit.target.stack.unit,"avoidArea")) {
        r.damage=0;
        label(r.cue.message,"The troops evade the secondary blow.");
    }
}
void forecast(const Book& b,const BattleEstimate& e,BattleEstimateResult& r)
{
    const auto& hit=e.hit.impact;
    if (e.hit.step==2 && !hit.direct && b.trait(hit.target.stack.unit,"avoidArea"))
        r.damage=0;
}

void describe(const Book& b,const Description& e,DescriptionResult& r)
{
    if (e.kind!=0 || !b.data.traits.count(e.id)) return;
    std::string text=r.text;
    if (b.trait(e.id,"quietShot")) text+=" A shot from a commanded army leaves Blind in place.";
    if (b.trait(e.id,"firstStrike")) text+=" Strikes first when able to retaliate.";
    if (b.trait(e.id,"returnShot")) text+=" Can answer a ranged attack.";
    if (b.trait(e.id,"avoidArea")) text+=" Avoids indirect blows and area spells.";
    if (b.trait(e.id,"returnAfterAttack")) text+=" Returns after attacking.";
    if (b.trait(e.id,"freeAttack")) text+=" Prevents retaliation.";
    label(r.text,text);
}

const auto& fields(const Node& n)
{
    require(n.type==Node::Table && n.items.empty() && !n.fields.empty(),"expected a nonempty definition map");
    return n.fields;
}

template<class T,class K,class V>
void assign(T& dest,const K& key,const V& value,const std::string& name)
{
    const auto [it,added]=dest.emplace(key,value);
    require(added || it->second==value,"conflicting definition for "+name);
}
}

int Book::limit(const char* field,int fallback) const
{
    const auto it=data.limits.find(field);
    return it==data.limits.end() ? fallback : it->second;
}

int Book::trait(int unit,const char* field,int fallback) const
{
    const auto it=data.traits.find(unit);
    if (it==data.traits.end()) return fallback;
    const auto value=it->second.find(field);
    return value==it->second.end() ? fallback : value->second;
}

// Disabled definitions are checked in isolation. Enabled assignments to
// the same property agree, except for skill capacity and additive grants.
void Book::read(const Rules::Session& s,const Node& root,bool enabled)
{
    root.record({"limits","starting","skillRates","upgrades","fort","creatures"});
    Data isolated;
    Data& d=enabled ? data : isolated;
    for (const auto& [group,map] : fields(root)) {
        for (const auto& [key,value] : fields(map)) {
            if (group=="limits") {
                int lo,hi;
                range(key,lo,hi);
                const int amount=value.integer(lo,hi);
                // Skill capacity is an entitlement, so the largest grant wins.
                if (key=="skills") d.limits[key]=std::max(d.limits[key],amount);
                else assign(d.limits,key,amount,key);
            } else if (group=="skillRates") {
                const int id=s.id("Skill",key);
                const auto& v=value.list(3,3);
                require(id==skill::logistics || id==skill::archery || id==skill::offence ||
                        id==skill::armorer || id==skill::resistance || id==skill::learning ||
                        id==skill::sorcery || id==skill::intelligence || id==skill::necromancy ||
                        id==skill::eagleEye,"skill has no fractional rank curve");
                std::array<int,3> ranks{};
                for (int i=0;i<3;++i)
                    ranks[i]=v[i].integer(1,id==skill::armorer || id==skill::resistance ? 10000 : 50000);
                assign(d.skillRates,id,ranks,key);
            } else if (group=="starting") {
                const int id=s.id("Resource",key);
                require(id<7,"starting grant needs a standard resource");
                const int n=value.integer(1,1000000);
                require(d.endowment[id]<=1000000-n,"starting grant overflow");
                d.endowment[id]+=n;
            } else if (group=="upgrades" || group=="fort") {
                const int from=s.id("Creature",key), to=s.id("Creature",value.string());
                require(from!=to,"a creature cannot train into itself");
                assign(group=="upgrades"?d.upgrades:d.fort,from,to,key);
            } else if (group=="creatures") {
                const int id=s.id("Creature",key);
                value.record({"faction","alive","morale","freeAttack","returnAfterAttack",
                              "firstStrike","returnShot","avoidArea","quietShot","fightRate",
                              "undead","dragon","twice","fireImmune","noMeleePenalty"});
                for (const auto& [field,attribute] : fields(value)) {
                    static const char* const towns[]={"castle","rampart","tower","inferno","necropolis",
                                                      "dungeon","stronghold","fortress","conflux","neutral"};
                    int next;
                    if (field=="faction") {
                        next=Rules::lookup(towns,attribute.string(),"faction");
                        if (next==9) next=-1;
                    } else if (field=="fightRate") next=attribute.integer(-9900,100000);
                    else {
                        // A trait can be switched either way. Only permissions
                        // in a binding require an explicit true grant.
                        require(attribute.type==Node::Boolean,"expected a boolean for "+key+"."+field);
                        next=attribute.number;
                    }
                    assign(d.traits[id],field,next,key+"."+field);
                }
            }
        }
    }
}

void definitions(Book& b)
{
    const auto& d=b.data;
    if (!d.limits.empty()) b.add("limits",limits);
    if (b.limit("buildings")) b.add("construction",construction);
    if (std::any_of(d.endowment.begin(),d.endowment.end(),[](int n){return n>0;})) b.add("starting",grant);
    if (!d.skillRates.empty()) b.add("skill_rates",rates);
    if (!d.upgrades.empty() || !d.fort.empty()) b.add("upgrades",upgrade);
    if (!d.traits.empty()) {
        b.add("traits",creatureTraits);
        b.add("traits",describe);
        const auto any=[&](const char* key){
            for (const auto& entry:d.traits)
                if (b.trait(entry.first,key)) return true;
            return false;
        };
        if (any("quietShot")) b.add("shots",quiet);
        if (any("returnShot") || any("firstStrike")) b.add("defenders",reply);
        if (any("avoidArea")) {
            b.add("evasion",sidestep);
            b.add("evasion",impact);
            b.add("evasion",forecast);
        }
    }
}
}
