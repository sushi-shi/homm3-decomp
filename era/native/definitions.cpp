#include "../runtime/internal.h"
#include "era_rule_settings.h"

namespace Era::Native {
namespace {
using Rules::require;
using Rules::Node;

struct SettingRow { const char* name; int low, high, start; bool on; };
constexpr SettingRow settingRows[] = {
#include "world_settings.inc"
};
static_assert(std::size(settingRows) == World::SettingCount);

void construction(const Book& b, const Construction& e, ConstructionResult& r)
{
    // The construction code consumes the first permit and queries the
    // extra permit. Both human and computer players pay the posted price.
    r.allowSecond = b.limit("buildings",1)==2 && !e.built;
}

void rates(const Book& b, const SkillRules& e, SkillRulesResult& r)
{
    if (e.rank < 1) return;
    for (const auto& [id, row] : b.data.skillRates)
        r.rate[id] = row[std::min(e.rank,3)-1];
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
    set(r.combat.spellImmune,"spellImmune");
    set(r.combat.innateResistance,"resistance");
    set(r.combat.massThreshold,"massThreshold");
    set(r.combat.revivalTier,"revivalTier");
    const int bonus = b.trait(e.id,"fightRate");
    if (bonus)
        r.fight = int(std::clamp<int64_t>(int64_t(r.fight)*(10000+bonus)/10000,1,INT_MAX));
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

// Every engine setting starts as the game has it. A feature turns a switch
// or widens a limit.
void Book::settings(int* values) const
{
    for (size_t i=0; i<std::size(settingRows); ++i) {
        const auto it=data.settings.find(settingRows[i].name);
        values[i]=it==data.settings.end() ? settingRows[i].start : it->second;
    }
}

// Disabled definitions are checked in isolation. Enabled assignments to the
// same property agree. A limit that several features set takes the largest
// number, a switch belongs to the first that moves it, and grants add up.
void Book::read(const Rules::Session& s,const Node& root,bool enabled)
{
    root.record({"limits","rules","starting","skillRates","upgrades","fort","creatures"});
    Data isolated;
    Data& d=enabled ? data : isolated;
    for (const auto& [group,map] : fields(root)) {
        for (const auto& [key,value] : fields(map)) {
            if (group=="limits") {
                require(key=="buildings","unknown limit "+key);
                assign(d.limits,key,value.integer(1,2),key);
            } else if (group=="rules") {
                const auto row=std::find_if(std::begin(settingRows),std::end(settingRows),
                                            [&](const auto& r) { return key==r.name; });
                require(row!=std::end(settingRows),"unknown setting "+key);
                if (row->on) {
                    require(value.type==Node::Boolean,"expected true or false for "+key);
                    assign(d.settings,key,value.number,key);
                } else {
                    const int amount=value.integer(row->low,row->high);
                    const auto [it,added]=d.settings.emplace(key,amount);
                    it->second=std::max(it->second,amount);
                }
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
                int& sum=d.settings[settingRows[World::SettingStartingWood+id].name];
                sum+=value.integer(1,1000000);
                require(sum<=1000000,"starting grant overflow");
            } else if (group=="upgrades" || group=="fort") {
                const int from=s.id("Creature",key), to=s.id("Creature",value.string());
                require(from!=to,"a creature cannot train into itself");
                assign(group=="upgrades"?d.upgrades:d.fort,from,to,key);
            } else if (group=="creatures") {
                const int id=s.id("Creature",key);
                value.record({"faction","alive","morale","freeAttack","returnAfterAttack",
                              "traits","fightRate",
                              "undead","dragon","twice","fireImmune","noMeleePenalty",
                              "spellImmune","resistance","massThreshold","revivalTier"});
                for (const auto& [field,attribute] : fields(value)) {
                    static const char* const towns[]={"castle","rampart","tower","inferno","necropolis",
                                                      "dungeon","stronghold","fortress","conflux","neutral"};
                    int next;
                    if (field=="traits") {
                        // Custom tags have no engine behavior. Only a listening
                        // rule can give meaning to a declared rank or condition.
                        for (const auto& [tag,n] : fields(attribute)) {
                            require(tag != "faction" && tag != "fightRate" && tag != "alive" &&
                                    tag != "morale" && tag != "freeAttack" && tag != "returnAfterAttack" &&
                                    tag != "undead" && tag != "dragon" && tag != "twice" &&
                                    tag != "fireImmune" && tag != "noMeleePenalty" && tag != "spellImmune" &&
                                    tag != "resistance" && tag != "massThreshold" && tag != "revivalTier",
                                    "use the engine field for " + tag);
                            assign(d.traits[id],tag,n.type == Node::Boolean ? n.number : n.integer(),key+"."+tag);
                        }
                        continue;
                    }
                    if (field=="faction") {
                        next=Rules::lookup(towns,attribute.string(),"faction");
                        if (next==9) next=-1;
                    } else if (field=="fightRate") next=attribute.integer(-9900,100000);
                    else if (field=="resistance" || field=="massThreshold") next=attribute.integer(0,100);
                    else if (field=="revivalTier") next=attribute.integer(0,8);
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
    if (b.limit("buildings")) b.add("construction",construction);
    if (!d.skillRates.empty()) b.add("skill_rates",rates);
    if (!d.upgrades.empty() || !d.fort.empty()) b.add("upgrades",upgrade);
    if (!d.traits.empty()) b.add("traits",creatureTraits);
}
}
