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
//   banUnused           banned unless a feature allows it
//   wornByCompanions    is of use, because somebody beside a hero wears it
//   banUnworn           banned if nobody does
//   loose               is not assembled into a combination artifact
void artifacts(Book::Content& to,const Rules::Session& s,const Node& root)
{
    root.record({"ban","allow","banUnused","wornByCompanions","banUnworn","loose"});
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

// Skills that the heroes of this game learn together. They take one place on
// the hero screen and share their rank.
//   skills   up to eight of them, never Pathfinding, whose number is 0
//   shown    the one that stands for all until a rule picks another
void joinedSkills(Book::Content& to,const Rules::Session& s,const Node& root)
{
    root.record({"skills","shown"});
    Book::Content& group=to.rows["joinedSkills"];
    require(group.rows.empty(),"two features join skills");
    std::set<int> taken;
    int place=0;
    for (const Node& name : root.at("skills").list(8,2)) {
        const int id=s.id("Skill",name.string());
        require(id>0 && taken.insert(id).second,"this skill cannot join others: "+name.string());
        group.rows["skills"].rows[std::to_string(place++)].text=std::to_string(id);
    }
    const int shown=s.id("Skill",root.at("shown").string());
    require(taken.count(shown)!=0,"the skill shown is not one of the joined");
    group.rows["shown"].text=std::to_string(shown);
}

// The banks with guards. The counts, chances and prizes of a bank without
// `levels` are those of zcrbank.txt.
//   kind                  its number in the table of the game
//   name                  the title, unless zcrbank.txt has one
//   guards                the creatures of the seven places in turn, "none" for nobody
//   prize                 the creature that joins the winner
//   open                  the armies start as in the open field
//   attackers, defenders  seven hexes each for a bank that is not open
//   levels                four times the chance in percent, that of an upgraded stack, `counts` for the
//                         places of the guards, `troops` that join, `resources` and `artifacts`
constexpr const char* artifactClasses[] = {"treasure","minor","major","relic"};

int hexes(Book::Content& to,const Node& row,std::set<int>& taken)
{
    int place=0;
    for (const Node& hex : row.list(7,7)) {
        const int at=hex.integer(0,186);
        require(at%17>=1 && at%17<=15 && taken.insert(at).second,"a hex of a bank is outside the field or taken");
        to.rows[std::to_string(place++)].text=std::to_string(at);
    }
    return place;
}

void guards(Book::Content& to,const Rules::Session& s,const Node& row)
{
    int place=0;
    for (const Node& name : row.list(7))
        to.rows[std::to_string(place++)].text=std::to_string(name.string()=="none" ? -1 : s.id("Creature",name.string()));
}

void banks(Book::Content& to,const Rules::Session& s,const Node& root)
{
    for (const auto& [key,row] : root.fields) {
        row.record({"kind","name","guards","prize","open","attackers","defenders","levels"});
        const std::string kind=std::to_string(row.at("kind").integer(11,31));
        Book::Content& bank=to.rows["banks"].rows[kind];
        require(bank.rows.empty(),"another bank has the number of "+key);
        const auto put=[](Book::Content& at,const char* cell,int number) { at.rows[cell].text=std::to_string(number); };
        guards(bank.rows["guards"],s,row.at("guards"));
        put(bank,"prize",row.has("prize") ? s.id("Creature",row.at("prize").string()) : -1);
        if (row.has("name")) bank.rows["name"].text=row.at("name").string();
        if (row.has("open")) put(bank,"open",row.at("open").flag());
        std::set<int> taken;
        for (const char* side : {"attackers","defenders"})
            if (row.has(side)) hexes(bank.rows[side],row.at(side),taken);
        if (!row.has("levels")) continue;
        int number=0, chances=0;
        for (const Node& level : row.at("levels").list(4,4)) {
            level.record({"chance","upgrade","guards","counts","troops","resources","artifacts"});
            Book::Content& at=bank.rows["levels"].rows[std::to_string(number++)];
            const int chance=level.at("chance").integer(0,100);
            chances+=chance;
            put(at,"chance",chance);
            put(at,"upgrade",level.has("upgrade") ? level.at("upgrade").integer(0,100) : 0);
            put(at,"troops",level.has("troops") ? level.at("troops").integer(0,127) : 0);
            guards(at.rows["guards"],s,level.has("guards") ? level.at("guards") : row.at("guards"));
            int place=0, total=0;
            for (const Node& count : level.at("counts").list(7)) {
                total+=count.integer(0,1000000);
                put(at.rows["counts"],std::to_string(place++).c_str(),count.number);
            }
            require(total || !chance,"nobody guards a level of "+key);
            if (level.has("resources"))
                for (const auto& [name,amount] : level.at("resources").fields)
                    put(at.rows["resources"],std::to_string(s.id("Resource",name)).c_str(),amount.integer(1,1000000));
            if (level.has("artifacts"))
                for (const auto& [name,amount] : level.at("artifacts").fields)
                    put(at.rows["artifacts"],std::to_string(Rules::lookup(artifactClasses,name,"class of artifacts")).c_str(),
                        amount.integer(1,127));
        }
        require(chances==100,"the chances of "+key+" do not add up to 100");
    }
}

// "traits" holds the numbers that only rules give a meaning. The engine reads
// the other fields from the content, see defineCreature in era_rules.cpp.
constexpr std::initializer_list<std::string_view> creatureFields = {
    "traits","faction","alive","morale","freeAttack","returnAfterAttack","undead","dragon","twice","fireImmune",
    "noMeleePenalty","fightRate","tier","shots","shooter","spellImmune","walksOverCorpse","resistance","massThreshold","revivalTier",
    "teleports","resurrection","elementalGuard","drain","stare","lightning","acid"
};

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
    root.record({"content","artifacts","spells","banks","rules","skillRates","joinedSkills","upgrades","fort","creatures"});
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
        if (group=="banks") {
            banks(d.content,s,map);
            continue;
        }
        if (group=="joinedSkills") {
            joinedSkills(d.content,s,map);
            continue;
        }
        for (const auto& [key,value] : fields(map)) {
            if (group=="rules") {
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
                require(id==skill::logistics || id==skill::archery || id==skill::offense ||
                        id==skill::defense || id==skill::magicResistance || id==skill::learning ||
                        id==skill::sorcery || id==skill::intelligence || id==skill::necromancy ||
                        id==skill::eagleEye,"skill has no fractional rank curve");
                std::array<int,3> ranks{};
                for (int i=0;i<3;++i)
                    ranks[i]=v[i].integer(1,id==skill::defense || id==skill::magicResistance ? 10000 : 50000);
                assign(d.skillRates,id,ranks,key);
            } else if (group=="upgrades" || group=="fort") {
                const int from=s.id("Creature",key), to=s.id("Creature",value.string());
                require(from!=to,"a creature cannot train into itself");
                std::string& cell=d.content.rows[group].rows[std::to_string(from)].text;
                require(cell.empty() || cell==std::to_string(to),"conflicting definition for "+key);
                cell=std::to_string(to);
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
                    else if (field=="resistance" || field=="massThreshold" || field=="elementalGuard" || field=="drain" ||
                             field=="stare" || field=="lightning" || field=="acid") next=attribute.integer(0,100);
                    else if (field=="resurrection") next=attribute.integer(0,1000);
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
                    // The map generator reads the tiers before a game runs, and the
                    // scenario writes the numbers into the table.
                    d.content.rows["creatures"].rows[std::to_string(id)].rows[field].text=std::to_string(next);
                }
            }
        }
    }
}
}
