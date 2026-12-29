#include "internal.h"
#include "era_schema.h"

namespace Era::Rules {
namespace {
constexpr const char* owners[] = {
    "none", "player", "hero", "site", "species", "companion", "battleStack", "sideTargetRound"
};
constexpr const char* placements[] = {
    "crypt", "mysticalGarden", "dwarvenTreasury", "firstShrine", "learningStone", "witchHut", "windmill"
};
static_assert(std::size(placements) == Placements);
constexpr const char* sources[] = {
    "physical", "spell", "roster", "mastery", "experience", "recovery", "price",
    "project", "market", "visit", "journey", "training",
    "income", "service", "closePlayer", "closeHero", "deploy", "round",
    "melee", "defending", "strike", "moveOrder", "meleeOrder", "shootOrder", "castOrder",
    "result", "gain", "attribute"
};
constexpr Moment moments[] = {
    Value, Value, Value, Value, Value, Value, Value,
    Use, Use, Use, Use, Use, Dawn, Dawn, Dusk, Dusk,
    Deploy, Round, Hit, Hit, Hit, Acted, Acted, Acted, Acted, Result, Gain, Value
};
static_assert(std::size(owners) == Owners && std::size(sources) == Sources && std::size(moments) == Sources);
static_assert(std::size(methods) == Moments && std::size(operations) == Operations && std::size(terms) == Numerics);

bool legal(Moment when, Operation op)
{
    switch (when) {
    case Use: case Dawn: return op <= Fight;
    case Dusk: return op == Resource || op == Pool || op == Advance;
    case Deploy: case Round: return op == Apply || op == Summon || op == Act;
    case Hit: return op == Apply || op == Recover;
    case Acted: return op == Act || op == Advance || op == Apply;
    case Result: return op == Resource || op == Item || op == Advance;
    case Gain: return op == Advance;
    default: return false;
    }
}

// The launcher and the game use the same optional second line. Retain
// the JSON for the active selection so the rule book follows the linked
// pack, even if a different pack is installed while the game is open.
Text featureHeader(const Text& source)
{
    constexpr std::string_view prefix = "--@feature ";
    const auto first = source.find('\n');
    if (first == Text::npos || source.compare(first + 1, prefix.size(), prefix))
        return {};
    const auto begin = first + 1 + prefix.size();
    const auto end = source.find_first_of("\r\n", begin);
    if (end == Text::npos || end - begin > 2048)
        return {};
    return source.substr(begin, end - begin);
}

// Read the identity from the parsed declaration. Formatting, comments and
// the order of object fields do not affect it. Lists remain ordered.
uint64_t contentId(uint64_t seed, const Node& node)
{
    seed = fingerprint(seed, std::to_string(node.type));
    if (node.type == Node::String)
        return fingerprint(seed, node.text);
    if (node.type != Node::Table)
        return fingerprint(seed, std::to_string(node.number));
    seed = fingerprint(seed, std::to_string(node.fields.size()));
    for (const auto& [key, value] : node.fields)
        seed = contentId(fingerprint(seed, key), value);
    seed = fingerprint(seed, std::to_string(node.items.size()));
    for (const auto& item : node.items)
        seed = contentId(seed, item);
    return seed;
}

// The linker has already consumed and checked the presentation. Only drop
// wording at these exact positions. A mod's state field named "label" is
// still gameplay, as are the keys for choices passed to a Luau function.
uint64_t gameplayId(uint64_t seed, Node feature)
{
    // Keep the callable names and parameter types. Translated prose can
    // change without invalidating the player's saves.
    if (feature.has("messages")) {
        for (auto& [name, group] : feature.fields.at("messages").fields) {
            if (group.has("pieces") && group.at("pieces").fields.empty())
                group.fields.erase("pieces");
            else
                for (auto& phrase : group.fields)
                    phrase.second.fields.erase("pieces");
        }
    }
    if (feature.has("bindings")) {
        for (auto& binding : feature.fields.at("bindings").items) {
            binding.fields.erase("receipt");
            for (auto& trigger : binding.fields.at("at").items) {
                for (auto key : {"title", "label"})
                    if (trigger.has(key))
                        trigger.fields.at(key).text.clear();
                if (trigger.has("choices"))
                    for (auto& entry : trigger.fields.at("choices").fields)
                        entry.second.text.clear();
            }
        }
    }
    return contentId(seed, feature);
}

using Dependencies = std::array<std::set<int>, Tracks>;

void visit(Dependencies& graph, int track, std::set<int>& active)
{
    require(active.insert(track).second, "progression cycle");
    for (int next : graph[track])
        visit(graph, next, active);
    graph[track].clear();
    active.erase(track);
}

void formation(Session& session, const Node& n)
{
    require(n.type == Node::Table && n.items.empty() && n.fields.size() <= 128, "invalid encounters");
    auto& names = session.catalog["Encounter"];
    for (const auto& pair : n.fields) {
        const auto& group = pair.second;
        require(!group.fields.empty() && group.fields.size() <= ArmySize, "invalid encounter " + pair.first);
        Encounter fight{};
        copy(fight.name, pair.first);
        std::fill(std::begin(fight.creature), std::end(fight.creature), -1);
        unsigned i = 0;
        for (const auto& stack : group.fields) {
            fight.creature[i] = session.id("Creature", stack.first);
            fight.count[i] = stack.second.integer(1, 100000);
            ++i;
        }
        names.push_back(pair.first);
        session.encounters.push_back(fight);
    }
}

int objectId(const Text& name)
{
    static const std::map<Text, int> objects = {
        {"magicWell", 49}, {"monster", 54}, {"pyramid", 63}, {"learningStone", 100},
        {"subterraneanGate", 103}, {"warriorsTomb", 108}, {"monolithTwoWay", 45},
        {"schoolOfMagic", 47}, {"schoolOfWar", 107}, {"temple", 96}, {"university", 104},
        {"firstShrine", 88}, {"secondShrine", 89}, {"thirdShrine", 90}
    };
    auto it = objects.find(name);
    if (it == objects.end())
        fail("unsupported map object " + name);
    return it->second;
}

void offer(const Session& session, const Node& n, Trigger& t)
{
    t.low = t.high = 1;
    if (n.has("quantity")) {
        const auto& q = n.at("quantity").list(2);
        require(q.size() == 2 && t.source == Market, "this offer takes one unit");
        t.low = q[0].integer(1);
        t.high = q[1].integer(t.low);
    }
    if (n.has("troops")) {
        require((t.source == Visit || t.source == Training) && !n.has("choices") && n.has("label"),
                "select a troop kind on a labeled visit or training order");
        const auto& amount = n.at("troops");
        if (amount.type == Node::String) {
            require(amount.string() == "all", "unknown troop quantity");
            t.troopRate = -1;
        } else {
            amount.record({"growth", "minimum"});
            t.troopRate = amount.at("growth").integer(1, 1000000);
            t.minimumTroops = amount.has("minimum") ? amount.at("minimum").integer(1, 10000) : 1;
        }
        t.high = INT_MAX;
    }
    if (n.has("choices")) {
        require(!n.has("label"), "give labels to the individual choices");
        const auto& choices = n.at("choices").fields;
        require(!choices.empty() && choices.size() <= MaxChoices, "invalid choice count");
        for (const auto& [id, label] : choices) {
            copy(t.choices[t.choiceCount], id);
            copy(t.labels[t.choiceCount], label.string());
            ++t.choiceCount;
        }
    } else if (n.has("label")) {
        copy(t.labels[0], n.at("label").string());
    }
    if (n.has("bill")) {
        require(t.source != Project && !n.at("bill").fields.empty(), "invalid bill or duplicated project cost");
        for (const auto& [key, price] : n.at("bill").fields)
            t.bill[session.id("Resource", key)] = price.integer(1);
    }
}

void filter(const Session& session, const Node& n, Trigger& t)
{
    n.record({"on", "skill", "worn", "creature", "rank", "object", "subtype", "track", "encounter",
              "living", "permanent", "companion", "side", "choices", "quantity", "label", "bill", "allow",
              "title", "scatter", "troops", "interval", "stat", "controller", "of"});
    t.source = Source(lookup(sources, n.at("on").string(), "source"));
    t.moment = moments[t.source];
    if (n.has("controller")) {
        require(t.moment == Dawn || t.moment == Dusk || t.source == Training,
                "controller requires a daily owner or training order");
        const auto& kind = n.at("controller").string();
        require(kind == "computer" || kind == "human", "unknown player controller");
        t.controller = kind == "human" ? HumanController : ComputerController;
    }
    t.stat = -1;
    require(n.has("stat") == (t.source == Roster || t.source == Attribute),
            "roster and attribute terms must name a stat");
    require(t.source == Attribute || !n.has("of"), "only an attribute can target another ability");
    if (t.source == Attribute) {
        n.record({"on", "stat", "of", "allow"});
        require(t.owner == Stateless, "an ability attribute cannot read private state");
        t.stat = lookup(attributes, n.at("stat").string(), "ability attribute");
    } else if (t.source == Roster) {
        const auto& stat = n.at("stat");
        if (stat.type == Node::String) {
            static constexpr const char* names[] = {"attack", "defense", "health", "speed", "shots", "growth"};
            static_assert(std::size(names) == UnitCost);
            t.stat = lookup(names, stat.string(), "creature stat");
        } else {
            stat.record({"cost"});
            t.stat = UnitCost + session.id("Resource", stat.at("cost").string());
            require(t.stat < UnitStats, "this resource is not a recruitment price");
        }
        require(!n.has("rank"), "the roster supplies the creature tier");
    }
    auto ref = [&](const char* name, const char* kind) {
        return n.has(name) ? session.id(kind, n.at(name).string()) : -1;
    };
    t.skill = ref("skill", "Skill");
    t.worn = ref("worn", "Item");
    t.creature = ref("creature", "Creature");
    t.track = ref("track", "Track");
    t.encounter = ref("encounter", "Encounter");
    t.rank = n.has("rank") ? n.at("rank").integer(0, 100) : 0;
    t.object = n.has("object") ? objectId(n.at("object").string()) : -1;
    t.subtype = n.has("subtype") ? n.at("subtype").integer(0, 255) : -1;
    t.permanent = n.has("permanent") && n.at("permanent").flag();
    t.living = n.has("living") && n.at("living").flag();
    t.companion = n.has("companion") && n.at("companion").flag();
    if (n.has("side")) {
        const bool site = t.encounter >= 0 && (t.moment == Deploy || t.moment == Round);
        require(n.at("side").string() == "defender" && (t.source == Physical || t.source == Spell || site),
                "only an encounter or an incoming quantity can select the defender");
        t.defender = true;
    }
    require(t.skill < 0 || !n.has("rank"), "rank already comes from a learned skill");
    require(t.subtype < 0 || t.object >= 0, "subtype requires a map object");
    if (t.source == EncounterEnd)
        require(t.object < 0 || (t.object == 54 && t.encounter < 0), "unsupported native encounter");
    else
        require((t.source == Visit || t.source == Journey || t.source == Experience) == (t.object >= 0),
                "map attachment must identify a supported object");
    if (t.source == Visit) {
        const auto& title = n.at("title").string();
        require(!title.empty() && title.find_first_of("{}\n\r") == Text::npos, "invalid site title");
        copy(t.title, title);
        require(t.object != 103 && t.object != 45, "bind a gate to a journey");
        if (n.has("scatter")) {
            require(t.object == 63 && t.subtype > 0 && t.subtype < 100,
                    "only an extension site can replace scenery on a random map");
            for (const auto& source : n.at("scatter").list(Placements)) {
                unsigned bit = 1u << lookup(placements, source.string(), "placement");
                require(!(t.scatter & bit), "duplicate placement");
                t.scatter |= bit;
            }
        }
    } else {
        require(!n.has("title") && !n.has("scatter"), "only a visit identifies a site");
    }
    require(t.source != Journey || t.object == 103 || t.object == 45, "journey needs a gate");
    require(t.source != Experience || t.object == 100, "unsupported experience source");
    require((t.moment == Gain) == (t.track >= 0), "gain requires one track");
    require(t.encounter < 0 || t.moment == Deploy || t.moment == Round || t.moment == Result,
            "encounter filter outside a battle");
    const bool field = (t.moment >= Deploy && t.moment <= Acted) || t.source == Physical ||
                       t.source == Spell || t.source == Roster;
    const bool party = t.source == Service || t.source == CloseHero || t.source == Visit || t.source == Training;
    require(field || (t.creature < 0 && !t.permanent && !t.companion), "misplaced combat filter");
    require(!t.living || party || t.moment == Hit || t.source == Physical || t.source == Spell,
            "a living filter needs an opponent or a party");
    require(!t.companion || !t.permanent, "companions occupy their own place in a formation");
    if (t.moment == Deploy || t.moment == Round) {
        const bool stack = t.creature >= 0 || t.companion || t.permanent;
        require(stack || t.owner != BattleStack, "a formation has no private stack record");
        require(!stack || t.encounter < 0, "an encounter acts once for the indicated side");
        require(stack || t.encounter >= 0 || t.skill >= 0 || t.worn >= 0,
                "deployment and round rules need a bearer or an encounter");
    }
    require(t.owner != BattleStack || field, "battle ownership outside combat");
    require(t.owner != SideTargetRound || t.moment == Hit, "side and target require an impact");
    require(t.owner != Site || t.source == Visit || t.source == Journey || t.source == EncounterEnd,
            "a site record needs a site");
    require(t.owner != Species || t.source == Visit || t.source == Roster, "species owner needs a real creature");
    const bool noHero = t.source == Project || t.source == Market || t.source == Income || t.source == ClosePlayer;
    require(!noHero || (t.skill < 0 && t.worn < 0 && (t.owner == Stateless || t.owner == Player)),
            "account order cannot inspect a hero");
    if (t.moment == Use)
        offer(session, n, t);
    else
        require(!n.has("choices") && !n.has("quantity") && !n.has("troops") && !n.has("interval") &&
                !n.has("label") && !n.has("bill"),
                "only use accepts choices and costs");
    if (t.owner == Species && t.source == Visit)
        require(t.troopRate != 0, "a species purchase requires a real party selection");
    if (t.source == Roster)
        require((t.owner == Stateless || t.owner == Species) && t.worn < 0 && t.skill < 0 &&
                !t.companion && !t.permanent, "species strength is common to all armies");
    if (t.source == Training || t.source == Project || t.source == Market || t.source == Visit)
        require(t.labels[0][0], "a menu command needs a label");
    if (t.source == Journey)
        require(!t.choiceCount, "the route determines its own destination");
}

Grant grants(const Session& session, const Trigger& t, const Node& row, Dependencies& graph)
{
    Grant grant;
    if (row.has("interval")) {
        require(t.source == Visit && t.object != 54, "a calendar interval requires a repeatable visit");
        grant.interval = row.at("interval").integer(1, 32767);
    }
    const Node& allowed = row.at("allow");
    for (const auto& [name, refs] : allowed.fields) {
        if (name == "draw") {
            grant.draw = refs.flag();
        } else if (name == "save") {
            require(t.moment != Value && t.owner != Stateless, "no writable state");
            grant.save = refs.flag();
        } else if (t.moment == Value) {
            refs.flag();
            grant.terms.insert(Numeric(lookup(terms, name, "term")));
        } else {
            const Operation op = Operation(lookup(operations, name, "effect"));
            require(legal(t.moment, op), name + " is unavailable at " + methods[t.moment]);
            auto add = [&](Direction to, int id) {
                require(grant.effects.emplace(op, to, id).second, "repeated " + name + " grant");
                if (op == Advance) {
                    require(id != Level, "levels are derived from experience");
                    if (t.moment == Gain)
                        graph[t.track].insert(id);
                }
            };
            if (op == Recruit && refs.type == Node::String) {
                require(refs.string() == "party" && (t.source == Service || t.source == Visit || t.source == Training),
                        "a party grant needs an on-map army");
                add(Bearer, -1);
            } else if (op == Recover) {
                refs.flag();
                add(Bearer, 0);
            } else if (op == Apply) {
                refs.record({"self", "target"});
                require(!refs.fields.empty(), "missing condition recipient");
                for (const auto& [recipient, ids] : refs.fields)
                    for (const auto& id : ids.list(Conditions))
                        add(recipient == "self" ? Bearer : Opponent, session.id("Condition", id.string()));
            } else {
                for (const auto& id : refs.list(256))
                    add(Bearer, session.id(references[op], id.string()));
            }
        }
    }
    require(!grant.terms.empty() || !grant.effects.empty() || grant.save, "empty authority");
    if (t.moment == Acted)
        for (const auto& [op, target, id] : grant.effects) {
            require(op != Advance || id == Credit || id == Practice, "battle training requires a settlement track");
            require(t.source != CastOrder || t.creature >= 0 || t.companion || t.permanent ||
                    (op != Act && (op != Apply || target != Bearer)),
                    "a hero cast cannot issue a stack order or a self condition");
        }
    if (t.source == Market || t.source == Income || t.source == Project || t.source == ClosePlayer)
        for (const auto& effect : grant.effects)
            require(std::get<0>(effect) == Resource, "recipient is a treasury");
    if (t.source == Market || t.source == Project)
        require(!grant.draw, "a signed loan must have definite terms");
    if (t.owner == Species && t.source == Visit)
        require(!grant.draw && grant.save, "an improvement must offer a definite change");
    if (t.moment == Value && t.source != Spell && t.source != Physical)
        require(!grant.draw, "only delivered damage can draw a value");
    if (t.source == Journey)
        for (const auto& effect : grant.effects)
            require(std::get<0>(effect) == Resource || std::get<0>(effect) == Pool,
                    "a crossing can only charge or restore resources and pools");
    if (t.moment == Use || t.moment == Dawn)
        for (const auto& effect : grant.effects) {
            if (std::get<0>(effect) == Fight) {
                // A challenge can be one of several different commands at a
                // site. A standing bill would also apply to that command.
                require(t.source == Visit && t.object != 54 && !grant.interval && !t.troopRate &&
                        std::none_of(std::begin(t.bill), std::end(t.bill), [](int amount) { return amount; }),
                        "a challenge needs a site without an automatic charge");
            }
            require(std::get<0>(effect) != Apply, "combat conditions require a battle");
        }
    return grant;
}

// A receipt is a projection of the owner's record. A union may also
// contain a tag such as "clear", in which case there is no statement.
void receiptRecords(const Shape& state, std::vector<const Shape*>& records)
{
    if (state.type == Shape::Union) {
        for (const auto& part : state.parts)
            receiptRecords(part, records);
    } else if (state.type == Shape::Record) {
        records.push_back(&state);
    } else {
        require(state.type == Shape::Enum, "receipt needs a record");
    }
}

ReceiptFormat receipt(const Shape& state, const Node& source)
{
    std::vector<const Shape*> records;
    receiptRecords(state.type == Shape::Map ? state.parts.front() : state, records);
    require(!records.empty(), "receipt needs a record");
    ReceiptFormat result;
    Names signature;
    for (const Node& item : source.at("fields").list(6)) {
        const Text& field = item.string();
        Text key = field.substr(0, field.find(':'));
        const bool number = field == key + ":int";
        require((number || field == key) && identifier(key) &&
                (result.fields.empty() || key > result.fields.back()), "invalid receipt field " + field);
        for (const Shape* record : records) {
            const auto& names = record->names;
            auto at = std::find(names.begin(), names.end(), key);
            require(at != names.end() && record->parts[at - names.begin()].type ==
                    (number ? Shape::Int : Shape::Enum), "invalid receipt field " + field);
        }
        result.fields.push_back(key);
        signature.push_back(field);
    }
    result.text.bind(source, signature);
    return result;
}

struct Modifier {
    Text target;
    Metric stat;
    int trigger;
};

void bind(Session& s, const File& file, const Node& row, Dependencies& graph,
          std::set<Text>& names, std::vector<Modifier>& modifiers)
{
    const auto& feature = file.name;
    row.record({"name", "rule", "term", "owner", "state", "receipt", "at"});
    Binding rule;
    require(row.has("rule") != row.has("term"), "select one script or passive term");
    if (row.has("term")) {
        const auto& term = row.at("term");
        term.record({"op", "n"});
        rule.name = feature + "." + row.at("name").string();
        rule.constant = Term{Numeric(lookup(terms, term.at("op").string(), "term")), term.at("n").integer(), rule.name};
    } else {
        const auto& path = row.at("rule").string();
        auto split = path.find('.');
        rule.file = path.substr(0, split);
        if (split != Text::npos) {
            rule.member = path.substr(split + 1);
            require(identifier(rule.member), "invalid rule member");
        }
        require(s.programs.count(rule.file), "unknown behavior " + path);
        const auto local = path.substr(path.rfind('/') + 1);
        rule.name = feature + "." + (row.has("name") ? row.at("name").string() : local);
    }
    require(!row.has("name") || identifier(row.at("name").string()), "invalid attachment name");
    require(names.insert(rule.name).second, "duplicate attachment " + rule.name);
    if (row.has("owner"))
        rule.owner = Owner(lookup(owners, row.at("owner").string(), "owner"));
    rule.shape = Shape::read(row.get("state"), s.catalog);
    require((rule.owner != Stateless) == row.has("state"), "state requires an owner and type");
    if (row.has("receipt")) {
        require(rule.owner == Player || rule.owner == Hero || rule.owner == Companion, "private receipt requires a principal");
        rule.receipt = receipt(rule.shape, row.at("receipt"));
    }
    bool saves = false;
    std::set<std::tuple<Source, int, int, int, int, int, int, Text>> seen;
    for (const Node& n : row.at("at").list(32)) {
        Trigger t{};
        t.binding = int(s.bindings.size());
        t.owner = rule.owner;
        copy(t.name, rule.name);
        filter(s, n, t);
        Text target;
        if (t.source == Attribute) {
            target = n.has("of") ? n.at("of").string() : feature;
            modifiers.push_back({target, Metric(t.stat), file.enabled ? int(s.triggers.size()) : -1});
        }
        require(seen.emplace(t.source, t.object, t.subtype, t.track, t.encounter, t.stat,
                             t.creature, target).second,
                "duplicate trigger in " + rule.name);
        Grant grant;
        if (rule.constant) {
            require(t.moment == Value && !n.has("allow"), "invalid passive term attachment");
            grant.terms.insert(rule.constant->op);
            resolve(1, INT_MIN, INT_MAX, {*rule.constant});
        } else {
            grant = grants(s, t, n, graph);
        }
        t.status = -1;
        if (t.moment == Hit && grant.effects.size() == 1) {
            const auto& [op, target, id] = *grant.effects.begin();
            if (op == Apply) {
                t.status = id;
                t.recipient = target;
            }
        }
        if (t.moment == Round || t.moment == Deploy) {
            const bool stack = t.creature >= 0 || t.companion || t.permanent;
            require(!grant.save || !stack || t.owner == BattleStack, "coincident stacks cannot replace shared state");
            for (const auto& [op, target, id] : grant.effects) {
                require(op != Act || stack, "an order requires a real acting stack");
                require(op != Apply || stack || target == Opponent, "a self condition requires a real bearer");
            }
        }
        saves |= grant.save;
        rule.methods.insert(t.moment);
        s.grants.push_back(std::move(grant));
        s.triggers.push_back(t);
    }
    require(saves == (rule.owner != Stateless), "state has no writer");
    if (rule.owner == Species)
        require(rule.methods.count(Value), "a species purchase needs a dependent quantity");
    if (!rule.constant)
        rule.initial = rule.shape.encode(run(s, rule, nullptr, {}));
    s.bindings.push_back(std::move(rule));
}
}

Session::Session(std::vector<File> files) : game(*this)
{
    catalog = {
#include "rule_names.inc"
        {"Pool", {"mana", "movement"}}
    };
    require(catalog.at("Creature").size() == Creatures && catalog.at("Item").size() == Items &&
            catalog.at("Skill").size() == Skills && catalog.at("Resource").size() == Resources &&
            catalog.at("Track").size() == Tracks && catalog.at("Condition").size() == Conditions &&
            catalog.at("Ability").size() == Abilities, "inconsistent engine catalogue");
    // A shared module is a pack-local listener group, never a global switch.
    // It accompanies only its own root and gets no entry in the launcher.
    std::set<Text> selected, selectable, switches;
    std::set<std::pair<bool,Text>> unique;
    for (const auto& f : files) {
        if (f.feature) selectable.insert(f.name);
        if (f.feature && f.enabled) selected.insert(f.name);
    }
    for (auto& f : files) {
        if (!f.feature && f.name.compare(0, 8, "_shared_") == 0) {
            f.name.erase(0, 8);
            require(!f.name.empty(), "missing shared module name");
            f.shared = f.feature = true;
            const auto group = literal(*f.source);
            for (const auto& name : group.at("with").list(512)) {
                const auto& id = name.string();
                require(selectable.count(id), "unknown feature for " + f.name + ": " + id);
                switches.insert(id);
                f.enabled |= selected.count(id) != 0;
            }
        }
        require(unique.emplace(f.feature, f.name).second, "duplicate module " + f.name);
    }
    std::sort(files.begin(), files.end(), [](const auto& a, const auto& b) {
        return std::tie(a.name, a.feature) < std::tie(b.name, b.feature);
    });
    std::map<Text,Node> content;
    // Saved enum values and map keys use positions in the engine catalog.
    identity = fingerprint(14695981039346656037ULL, schemaMarker);
    for (const auto& f : files) {
        identity = fingerprint(identity, f.name);
        identity = fingerprint(identity, f.feature ? "feature" : "library");
        identity = fingerprint(identity, f.enabled ? "enabled" : "disabled");
        if (!f.feature)
            identity = fingerprint(identity, *f.source);
        try {
            if (f.name == "_encounters") {
                require(!f.feature, "encounters must be data");
                formation(*this, literal(*f.source));
            } else if (!f.feature) {
                programs.emplace(f.name, compile(*f.source));
            } else {
                // Both plans and event handlers may import a phrase from a
                // different feature, including one later in the file order.
                auto& definition = content[f.name];
                definition = literal(*f.source);
                if (definition.has("messages"))
                    game.text.sections[f.name].read(definition.at("messages"));
            }
        } catch (const std::exception& e) {
            fail(f.name + " " + e.what());
        }
    }
    require(catalog.count("Encounter"), "missing encounter catalogue");
    Dependencies graph;
    graph[Xp].insert(Level);
    std::set<Text> keys;
    auto& exclusive = game.providers;
    std::map<std::pair<int, int>, Text> titles;
    std::map<int, std::set<int>> staged;
    std::vector<Handler> handlers;
    std::vector<Modifier> modifiers;
    for (const auto& f : files) {
        if (!f.feature)
            continue;
        try {
            Node data = std::move(content.at(f.name));
            if (f.shared)
                data.record({"with", "events", "messages", "exclusive", "bindings", "attributes", "definitions"});
            else
                data.record({"bindings", "exclusive", "definitions", "events", "attributes",
                             "messages", "setting", "staged", "tool"});
            require(data.has("bindings") || data.has("definitions") || data.has("events") ||
                    data.has("setting") || data.has("attributes") || data.has("tool") || switches.count(f.name), "empty feature");
            const bool editor = f.name == "development_arena" || f.name == "development_tiles" ||
                                f.name == "development_editor";
            require(editor == data.has("tool"), "developer tool name mismatch");
            if (editor) {
                data.record({"tool"});
                if (data.at("tool").flag() && f.enabled) game.tools.insert(f.name);
            }
            if (data.has("setting")) {
                const int initial = data.at("setting").integer();
                if (f.enabled) game.options.emplace(f.name, initial);
            }
            if (data.has("attributes")) {
                auto& stats = game.attributes[f.name];
                for (const Node& name : data.at("attributes").list(Metrics)) {
                    const Metric stat = Metric(lookup(attributes, name.string(), "attribute"));
                    require(stats.try_emplace(stat).second, "duplicate attribute");
                }
            }
            if (data.has("events")) {
                const auto begin = handlers.size();
                bindEvents(*this, f, data.at("events"), handlers);
                for (auto i = begin; i < handlers.size(); ++i)
                    if (handlers[i].channel == onPreferences)
                        data.at("setting").integer(0, (1 << 30) - 1);
            }
            if (data.has("staged"))
                require(data.at("staged").flag() && data.has("bindings") && data.has("events"),
                        "staged visit requires a visit rule and event handler");
            if (data.has("definitions"))
                game.read(*this, data.at("definitions"), f.enabled);
            if (data.has("exclusive")) {
                const Text& role = data.at("exclusive").string();
                require(identifier(role), "invalid exclusive role");
                if (f.enabled && !exclusive.emplace(role, f.name).second)
                    fail("conflicting " + role + " providers " + exclusive.at(role) + " and " + f.name);
            }
            const auto prior = bindings.size(), installed = triggers.size();
            Dependencies local = f.enabled ? graph : Dependencies{};
            local[Xp].insert(Level);
            if (data.has("bindings"))
                for (const Node& row : data.at("bindings").list(64))
                    bind(*this, f, row, local, keys, modifiers);
            require(bindings.size() <= 1024 && triggers.size() <= 2048, "too many attachments");
            if (f.enabled) {
                for (size_t j = installed; j < triggers.size(); ++j) {
                    auto& t = triggers[j];
                    if (t.source == Visit) {
                        if (data.has("staged")) {
                            auto& sites = staged[t.object];
                            require(sites.empty() || (t.subtype >= 0 && !sites.count(-1) && !sites.count(t.subtype)),
                                    "ambiguous staged visit at " + Text(t.title));
                            sites.insert(t.subtype);
                            t.staged = 1;
                        }
                        auto [position, fresh] = titles.emplace(std::make_pair(t.object, t.subtype), t.title);
                        require(fresh || position->second == t.title, "inconsistent site titles for " + position->second);
                    }
                }
                graph = local;
                game.enabled.insert(f.name);
                if (!f.shared)
                    features.push_back({f.name, featureHeader(*f.source)});
            } else {
                // Check the whole pack at link time, even when the profile
                // picks a different provider. Keep only the selected rules.
                bindings.resize(prior);
                triggers.resize(installed);
                grants.resize(installed);
            }
            std::set<int> active;
            for (int i = 0; i < Tracks; ++i)
                visit(local, i, active);
            identity = gameplayId(identity, std::move(data));
        } catch (const std::exception& e) {
            fail(f.name + " " + e.what());
        }
    }
    for (const auto& m : modifiers)
        game.attach(m.target, m.stat, m.trigger);
    installEvents(*this, handlers);
    game.link();
}
}
