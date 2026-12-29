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

// Lists of artifacts for the maps of this game:
//   ban                 never lies on a map and is never drawn
//   allow               is drawn, although the game would not, unless banned
//   allowWithRanks      the same if creatures gain experience
//   banWithoutRanks     and banned if they do not
//   banWithoutCommanders
//   loose               is not assembled into a combination artifact
void artifacts(Book::Content& to,const Rules::Session& s,const Node& root)
{
    root.record({"ban","allow","allowWithRanks","banWithoutRanks","banWithoutCommanders","loose"});
    for (const auto& [use,items] : root.fields)
        for (const Node& name : items.list(171))
            to.rows["artifacts"].rows[use].rows[std::to_string(s.id("Item",name.string()))].text="1";
}

// Banned spells with what a hero starts with in their place. The ban holds
// for all sources of spells, or only for those that features name.
void spells(Book::Content& to,const Rules::Session& s,const Node& root)
{
    root.record({"ban","only"});
    if (root.has("ban"))
        for (const auto& [name,instead] : root.at("ban").fields)
            to.rows["spells"].rows["ban"].rows[std::to_string(s.id("Spell",name))].text=
                std::to_string(s.id("Spell",instead.string()));
    if (root.has("only")) {
        static const char* const sources[]={"guilds","shrines","scholars","scrolls","heroes"};
        const auto& name=root.at("only").string();
        require(std::find(std::begin(sources),std::end(sources),name)!=std::end(sources),"unknown source of spells "+name);
        to.rows["spells"].rows["only"].rows[name].text="1";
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

// "traits" holds the numbers that only rules give a meaning.
constexpr std::initializer_list<std::string_view> creatureFields = {
    "traits","faction","alive","morale","freeAttack","returnAfterAttack","undead","dragon","twice","fireImmune",
    "noMeleePenalty","fightRate","tier","shots","shooter","spellImmune","resistance","massThreshold","revivalTier"
};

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
    set(r.tier,"tier");
    set(r.shots,"shots");
    set(r.shooter,"shooter");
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

// A row has a place, a path of names with dots between them, and cells.
// Features share a table by adding rows to it. The same cell must agree.
void merge(Book::Content& to,const Node& from,const std::string& path)
{
    if (from.type!=Node::Table) {
        const std::string text=from.type==Node::String ? from.text : std::to_string(from.number);
        require(!text.empty() && to.rows.empty() && (to.text.empty() || to.text==text),"conflicting content at "+path);
        to.text=text;
        return;
    }
    require(to.text.empty(),"conflicting content at "+path);
    require(!from.fields.empty() || !from.items.empty(),"empty content at "+path);
    for (const auto& [key,row] : from.fields)
        if (key!="place") merge(to.rows[key],row,path+"."+key);
    for (size_t i=0;i<from.items.size();++i)
        merge(to.rows[std::to_string(i)],from.items[i],path+"."+std::to_string(i));
}
}

const Book::Content* Book::content(std::string_view path) const
{
    const Content* at=&data.content;
    while (!path.empty()) {
        const auto dot=path.find('.');
        const auto row=at->rows.find(path.substr(0,dot));
        if (row==at->rows.end()) return nullptr;
        at=&row->second;
        path=dot==path.npos ? std::string_view() : path.substr(dot+1);
    }
    return at;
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
    root.record({"content","artifacts","spells","limits","rules","starting","skillRates","upgrades","fort","creatures"});
    Data isolated;
    Data& d=enabled ? data : isolated;
    for (const auto& [group,map] : fields(root)) {
        if (group=="content") {
            for (const Node& row : map.list(4096)) {
                const std::string& place=row.at("place").string();
                Content* at=&d.content;
                for (size_t from=0,dot=0; dot!=place.npos; from=dot+1) {
                    dot=place.find('.',from);
                    require(dot!=from && from<place.size(),"invalid place of content "+place);
                    at=&at->rows[place.substr(from,dot==place.npos ? dot : dot-from)];
                }
                merge(*at,row,place);
            }
            continue;
        }
        if (group=="artifacts") {
            artifacts(d.content,s,map);
            continue;
        }
        if (group=="spells") {
            spells(d.content,s,map);
            continue;
        }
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
                value.record(creatureFields);
                for (const auto& [field,attribute] : fields(value)) {
                    static const char* const towns[]={"castle","rampart","tower","inferno","necropolis",
                                                      "dungeon","stronghold","fortress","conflux","neutral"};
                    int next;
                    if (field=="traits") {
                        // Custom tags have no engine behavior. Only a listening
                        // rule can give meaning to a declared rank or condition.
                        for (const auto& [tag,n] : fields(attribute)) {
                            require(std::find(creatureFields.begin(),creatureFields.end(),tag)==creatureFields.end(),
                                    "use the engine field for "+tag);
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
                    else if (field=="tier") next=attribute.integer(1,7)-1;
                    else if (field=="shots") next=attribute.integer(0,1000);
                    else {
                        // A trait can be switched either way. Only permissions
                        // in a binding require an explicit true grant.
                        require(attribute.type==Node::Boolean,"expected a boolean for "+key+"."+field);
                        next=attribute.number;
                    }
                    assign(d.traits[id],field,next,key+"."+field);
                    // The map generator reads the tiers before a game runs.
                    d.content.rows["creatures"].rows[std::to_string(id)].rows[field].text=std::to_string(next);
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
