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
//   kind                  an existing bank to replace (or the expansion table number)
//   site                  for a new bank instead of kind, the sprite and footprint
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

// Referenced rows must be enabled together. The feature declaring the
// creature may come later, so check the set when the book is complete.
struct Units {
    const Rules::Session& session;
    Book::Data& data;
    int operator()(const std::string& name) const
    {
        const int id = session.id("Creature", name);
        if (id >= Rules::Creatures) data.requiredUnits.emplace(id, name);
        return id;
    }
};

void guards(Book::Content& to,const Units& unit,const Node& row)
{
    int place=0;
    for (const Node& name : row.list(7))
        to.rows[std::to_string(place++)].text=std::to_string(name.string()=="none" ? -1 : unit(name.string()));
}

template<size_t N>
void media(char (&dest)[N], const Node& n, const std::string& suffix);

SiteShape readSite(const Rules::Session& s, int id, const Node& node)
{
    node.record({"sprite","footprint","generation"});
    SiteShape result{};
    result.id = id;
    media(result.sprite, node.at("sprite"), ".def");
    int entrances = 0;
    for (const Node& row : node.at("footprint").list(std::size(result.cells))) {
        const auto& line = row.string();
        if (!result.width) result.width = int(line.size());
        require(int(line.size()) == result.width && result.width <= 8 &&
                line.find_first_not_of(".#@") == line.npos, "invalid site footprint");
        entrances += int(std::count(line.begin(), line.end(), '@'));
        Rules::copy(result.cells[result.height++], line);
    }
    require(entrances == 1, "a site needs one entrance");
    if (node.has("generation")) {
        const Node& draw = node.at("generation");
        draw.record({"value", "weight", "mapLimit", "zoneLimit", "terrains"});
        result.value = draw.at("value").integer(1, 1000000);
        result.weight = draw.at("weight").integer(1, 10000);
        result.mapLimit = draw.at("mapLimit").integer(1, 32000);
        result.zoneLimit = draw.at("zoneLimit").integer(1, result.mapLimit);
        if (!draw.has("terrains"))
            result.terrains = 255; // all eight land terrains
        else
            for (const Node& name : draw.at("terrains").list(8)) {
                const int terrain = s.id("Terrain", name.string());
                require(unsigned(terrain) < 8, "a generated site needs land");
                require(!(result.terrains & (1 << terrain)), "repeated site terrain");
                result.terrains |= 1 << terrain;
            }
        require(result.terrains, "a generated site needs land");
    }
    return result;
}

void banks(Book::Content& to,const Units& unit,const Node& root)
{
    require(root.type == Node::Table && root.items.empty() && !root.fields.empty(), "expected bank definitions");
    const auto& s = unit.session;
    for (const auto& [key,row] : root.fields) {
        row.record({"kind","site","name","guards","prize","open","attackers","defenders","levels"});
        const bool added = !row.has("kind");
        const Node& type = row.get("kind");
        const int id = added ? s.id("Bank", key) :
            type.type == Node::String ? s.id("Bank", type.string()) : type.integer(11, 31);
        require(added == row.has("site"), "only a new bank needs a site for " + key);
        if (added) {
            require(id >= 32 && row.has("levels") && row.has("name"), "new bank needs name and levels for " + key);
            unit.data.bankSites.push_back(readSite(s, id, row.at("site")));
        } else {
            require(id < 32, "cannot overwrite another feature's bank " + key);
            require(id >= 11 || row.has("levels"), "replacing a bank needs four levels for " + key);
        }
        const std::string kind = std::to_string(id);
        Book::Content& bank=to.rows["banks"].rows[kind];
        require(bank.rows.empty(),"another bank has the number of "+key);
        const auto put=[](Book::Content& at,const char* cell,int number) { at.rows[cell].text=std::to_string(number); };
        guards(bank.rows["guards"],unit,row.at("guards"));
        put(bank,"prize",row.has("prize") ? unit(row.at("prize").string()) : -1);
        if (row.has("name")) bank.rows["name"].text=row.at("name").string();
        if (row.has("open")) put(bank,"open",row.at("open").flag());
        std::set<int> taken;
        for (const char* side : {"attackers","defenders"})
            if (row.has(side)) hexes(bank.rows[side],row.at(side),taken);
        if (!row.has("levels")) continue;
        int number=0, chances=0;
        for (const Node& level : row.at("levels").list(4,added ? 1 : 4)) {
            level.record({"chance","upgrade","guards","counts","troops","resources","artifacts"});
            Book::Content& at=bank.rows["levels"].rows[std::to_string(number++)];
            const int chance=level.at("chance").integer(0,100);
            chances+=chance;
            put(at,"chance",chance);
            put(at,"upgrade",level.has("upgrade") ? level.at("upgrade").integer(0,100) : 0);
            put(at,"troops",level.has("troops") ? level.at("troops").integer(0,127) : 0);
            guards(at.rows["guards"],unit,level.has("guards") ? level.at("guards") : row.at("guards"));
            int place=0, total=0;
            for (const Node& count : level.at("counts").list(7)) {
                total+=count.integer(0,1000000);
                put(at.rows["counts"],std::to_string(place++).c_str(),count.number);
            }
            require(total || !chance,"nobody guards a level of "+key);
            if (added) {
                const auto& defenders=(level.has("guards") ? level : row).at("guards").items;
                int index=0;
                for (const Node& count : level.at("counts").items) {
                    require(!count.number || defenders[index % defenders.size()].text!="none",
                            "a guard count needs a creature in "+key);
                    ++index;
                }
                require(!level.has("troops") || !level.at("troops").number || row.has("prize"),
                        "a troop reward needs a prize creature in "+key);
            }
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
    "appearance","traits","faction","alive","morale","freeAttack","returnAfterAttack","undead","dragon","twice","fireImmune",
    "noMeleePenalty","fightRate","tier","shots","shooter","spellImmune","walksOverCorpse","resistance","massThreshold","revivalTier",
    "teleports","resurrection","elementalGuard","drain","stare","lightning","acid"
};

const auto& fields(const Node& n)
{
    require(n.type==Node::Table && n.items.empty() && !n.fields.empty(),"expected a nonempty definition map");
    return n.fields;
}

// Names are archive members. A rule cannot address a file in a directory.
template<size_t N>
void media(char (&dest)[N], const Node& n, const std::string& suffix)
{
    const std::string& name = n.string();
    const auto at = name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_");
    require(at != 0 && (at == name.npos ? suffix.empty() : name.substr(at) == suffix),
            "invalid media name " + name);
    Rules::copy(dest, name);
}

TownPanorama readTownScreen(const Rules::Session& s, const Node& n)
{
    n.record({"background","buildings"});
    TownPanorama result{};
    media(result.background, n.at("background"), ".pcx");
    std::set<int> seen;
    for (const Node& item : n.at("buildings").list(std::size(result.layers))) {
        item.record({"building","x","y","sprite","outline","hotspot"});
        auto& layer = result.layers[result.count++];
        const std::string& name = item.at("building").string();
        layer.building = s.id("Building", name);
        require(unsigned(layer.building) < std::size(result.layers) && seen.insert(layer.building).second,
                "invalid or repeated building " + name);
        layer.x = item.at("x").integer(0, 799);
        layer.y = item.at("y").integer(0, 373);
        media(layer.sprite, item.at("sprite"), ".def");
        require(item.has("outline") == item.has("hotspot"), "a building needs both an outline and a hotspot");
        if (item.has("outline")) {
            media(layer.outline, item.at("outline"), ".pcx");
            media(layer.hotspot, item.at("hotspot"), ".pcx");
        }
    }
    return result;
}

UnitRow readUnit(const Rules::Session& s, const std::string& key, const Node& n)
{
    n.record({"name","plural","ability","faction","tier","attack","defense","damage","health","speed",
              "shots","casts","fight","value","growth","horde","band","cost","traits","appearance"});
    UnitRow r{};
    Rules::copy(r.key, key);
    Rules::copy(r.name, n.at("name").string());
    Rules::copy(r.plural, n.at("plural").string());
    if (n.has("ability")) Rules::copy(r.ability, n.at("ability").string());
    const auto& town = n.at("faction").string();
    r.faction = town == "neutral" ? -1 : s.id("Faction", town);
    r.tier = n.at("tier").integer(1, 7);
    r.attack = n.at("attack").integer(0, 1000);
    r.defense = n.at("defense").integer(0, 1000);
    const auto& damage = n.at("damage").list(2, 2);
    r.low = damage[0].integer(1, 100000);
    r.high = damage[1].integer(r.low, 100000);
    r.health = n.at("health").integer(1, 1000000);
    r.speed = n.at("speed").integer(1, 100);
    if (n.has("shots")) r.shots = n.at("shots").integer(1, 1000);
    if (n.has("casts")) r.casts = n.at("casts").integer(1, 1000);
    r.fight = n.at("fight").integer(1, 1000000);
    r.value = n.at("value").integer(1, 1000000);
    r.growth = n.at("growth").integer(1, 10000);
    if (n.has("horde")) r.horde = n.at("horde").integer(0, 10000);
    const auto& band = n.at("band").list(2, 2);
    r.bandLow = band[0].integer(1, 32767);
    r.bandHigh = band[1].integer(r.bandLow, 32767);
    for (const auto& [resource, count] : fields(n.at("cost"))) {
        const int id = s.id("Resource", resource);
        require(unsigned(id) < std::size(r.cost), "unknown recruitment cost " + resource);
        r.cost[id] = count.integer(0, 1000000);
    }
    if (n.has("traits")) {
        for (const auto& item : n.at("traits").list(32, 0)) {
            const auto& trait = item.string();
            const int bit = s.id("Trait", trait);
            // Combat-only state, siege engines and derived flags have no place here.
            require((bit <= 20 || trait == "dragon") && trait != "unused" &&
                    trait != "siegeWeapon" && trait != "catapult" && trait != "shootingArmy", "invalid starting trait " + trait);
            const unsigned mask = 1u << bit;
            require(!(r.flags & mask), "repeated trait " + trait);
            r.flags |= mask;
        }
    }

    const Node& a = n.at("appearance");
    a.record({"battle","adventure","missile","sound","portrait","smallPortrait","animation"});
    media(r.battle, a.at("battle"), ".def");
    media(r.adventure, a.at("adventure"), ".def");
    require(bool(r.shots) == a.has("missile"), "a shooter needs both shots and a missile");
    if (r.shots) media(r.missile, a.at("missile"), ".def");
    media(r.sound, a.at("sound"), "");
    media(r.portrait, a.at("portrait"), ".pcx");
    media(r.smallPortrait, a.at("smallPortrait"), ".pcx");
    const Node& animation = a.at("animation");
    animation.record({"fidgetMs","walkMs","attackMs","flightPixels","offsets","angles","countOffset","climax"});
    r.fidgetMs = animation.at("fidgetMs").integer(0, 60000);
    r.walkMs = animation.at("walkMs").integer(1, 60000);
    r.attackMs = animation.at("attackMs").integer(1, 60000);
    r.flightPixels = animation.at("flightPixels").integer(1, 4096);
    if (animation.has("countOffset")) r.countOffset = animation.at("countOffset").integer(-1024, 1024);
    if (animation.has("climax")) r.climax = animation.at("climax").integer(0, 255);
    if (animation.has("offsets")) {
        const auto& offsets = animation.at("offsets").list(6, 6);
        for (int i = 0; i < 6; ++i) r.offset[i] = offsets[i].integer(-1024, 1024);
    }
    if (animation.has("angles")) {
        const auto& angles = animation.at("angles").list(12, 12);
        for (int i = 0; i < 12; ++i) r.angleTenths[i] = angles[i].integer(-3600, 3600);
    }
    return r;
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
    root.record({"content","artifacts","spells","banks","landmarks","rules","skillRates","joinedSkills","upgrades","fort","creatures","roster","wanderers","townScreens","randomTowns"});
    Data isolated;
    Data& d=enabled ? data : isolated;
    const Units unit{s, d};
    for (const auto& [group,map] : fields(root)) {
        if (group == "randomTowns") {
            unsigned mask = 0;
            for (const Node& name : map.list(9)) {
                const int id = s.id("Faction", name.string());
                require(unsigned(id) < 9 && !(mask & (1u << id)), "expected distinct town factions");
                mask |= 1u << id;
            }
            std::string& cell = d.content.rows[group].text;
            require(cell.empty() || cell == std::to_string(mask), "conflicting random towns");
            cell = std::to_string(mask);
            continue;
        }
        if (group == "townScreens") {
            for (const auto& [key, screen] : fields(map)) {
                const int faction = s.id("Faction", key);
                require(d.townScreens.emplace(faction, readTownScreen(s, screen)).second,
                        "another screen for " + key);
            }
            continue;
        }
        if (group=="wanderers") {
            map.record({"replace", "units", "generation"});
            const bool generate = map.has("generation") && map.at("generation").flag();
            auto& pool = d.wanderers;
            const bool replace = map.has("replace") && map.at("replace").flag();
            require(!pool.count || (!replace && !pool.replace), "conflicting wandering pools");
            pool.replace = replace;
            for (const Node& name : map.at("units").list(creatureCapacity)) {
                const int id = unit(name.string());
                require(replace || id >= Rules::Creatures, "only new creatures can extend the wandering pool");
                require(pool.count < creatureCapacity && std::find(pool.units, pool.units + pool.count, id)
                        == pool.units + pool.count, "duplicate wanderer " + name.string());
                pool.generate[pool.count] = generate;
                pool.units[pool.count++] = id;
            }
            continue;
        }
        if (group=="roster") {
            for (const auto& [key, row] : fields(map)) {
                try {
                    const int id = s.id("Creature", key);
                    require(id >= Rules::Creatures, "cannot replace a built-in creature");
                    d.roster.emplace(id, readUnit(s, key, row));
                } catch (const std::exception& e) {
                    Rules::fail(key + " " + e.what());
                }
            }
            continue;
        }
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
        if (group=="landmarks") {
            for (const auto& [key, row] : fields(map)) {
                row.record({"name","site"});
                Landmark place{};
                place.site = readSite(s, s.id("Landmark", key), row.at("site"));
                Rules::copy(place.name, row.at("name").string());
                require(*place.name, "a landmark needs a name for " + key);
                d.landmarks.push_back(place);
            }
            continue;
        }
        if (group=="banks") {
            banks(d.content,unit,map);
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
                        id==skill::armorer || id==skill::resistance || id==skill::learning ||
                        id==skill::sorcery || id==skill::intelligence || id==skill::necromancy ||
                        id==skill::eagleEye,"skill has no fractional rank curve");
                std::array<int,3> ranks{};
                for (int i=0;i<3;++i)
                    ranks[i]=v[i].integer(1,id==skill::armorer || id==skill::resistance ? 10000 : 50000);
                assign(d.skillRates,id,ranks,key);
            } else if (group=="upgrades" || group=="fort") {
                const int from=unit(key), to=unit(value.string());
                require(from!=to,"a creature cannot train into itself");
                std::string& cell=d.content.rows[group].rows[std::to_string(from)].text;
                require(cell.empty() || cell==std::to_string(to),"conflicting definition for "+key);
                cell=std::to_string(to);
            } else if (group=="creatures") {
                const int id=unit(key);
                value.record(creatureFields);
                for (const auto& [field,attribute] : fields(value)) {
                    static const char* const towns[]={"castle","rampart","tower","inferno","necropolis",
                                                      "dungeon","stronghold","fortress","conflux","neutral"};
                    int next;
                    if (field=="appearance") {
                        UnitAppearance art{};
                        attribute.record({"battle","portrait","smallPortrait"});
                        require(attribute.has("battle") || attribute.has("portrait"), "empty appearance for "+key);
                        require(attribute.has("portrait") == attribute.has("smallPortrait"),
                                "supply both portrait sizes for "+key);
                        if (attribute.has("battle")) media(art.battle,attribute.at("battle"),".def");
                        if (attribute.has("portrait")) {
                            media(art.portrait,attribute.at("portrait"),".pcx");
                            media(art.smallPortrait,attribute.at("smallPortrait"),".pcx");
                        }
                        require(d.appearances.emplace(id,art).second,"another appearance for "+key);
                        continue;
                    }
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
