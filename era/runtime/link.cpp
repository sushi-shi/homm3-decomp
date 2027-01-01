#include "internal.h"
#include "era_schema.h"

namespace Era::Rules {
namespace {
static_assert(std::size(terms) == Numerics);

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

// Keep the callable names of the messages and their parameter types.
// Translated prose can change without invalidating the player's saves.
uint64_t gameplayId(uint64_t seed, Node feature)
{
    if (feature.has("messages")) {
        for (auto& [name, group] : feature.fields.at("messages").fields) {
            if (group.has("pieces") && group.at("pieces").fields.empty())
                group.fields.erase("pieces");
            else
                for (auto& phrase : group.fields)
                    phrase.second.fields.erase("pieces");
        }
    }
    return contentId(seed, feature);
}

// Which attribute of which feature a binding adjusts, -1 for one that is off.
struct Modifier {
    Text target;
    Metric stat;
    int term;
};

void bind(Session& s, const File& file, const Node& row, std::set<Text>& names, std::vector<Modifier>& modifiers)
{
    const auto& feature = file.name;
    row.record({"name", "rule", "term", "at"});
    Binding rule;
    require(row.has("rule") != row.has("term"), "select one script or passive term");
    if (row.has("term")) {
        const auto& term = row.at("term");
        term.record({"op", "n"});
        rule.name = feature + "." + row.at("name").string();
        rule.constant = Term{Numeric(lookup(terms, term.at("op").string(), "term")), term.at("n").integer(), rule.name};
        resolve(1, INT_MIN, INT_MAX, {*rule.constant});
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
        run(s, rule, nullptr);
    }
    require(!row.has("name") || identifier(row.at("name").string()), "invalid attachment name");
    require(names.insert(rule.name).second, "duplicate attachment " + rule.name);
    std::set<std::pair<Text, int>> seen;
    for (const Node& n : row.at("at").list(32)) {
        n.record({"on", "stat", "of", "allow"});
        require(n.at("on").string() == "attribute", "a binding adjusts an attribute, write a handler for " + n.at("on").string());
        const int stat = lookup(attributes, n.at("stat").string(), "ability attribute");
        const Text target = n.has("of") ? n.at("of").string() : feature;
        require(seen.emplace(target, stat).second, "duplicate attribute in " + rule.name);
        rule.granted.clear();
        require(n.has("allow") != rule.constant.has_value(), "a rule says which terms it may return");
        if (n.has("allow"))
            for (const auto& [name, granted] : n.at("allow").fields) {
                granted.flag();
                rule.granted.insert(Numeric(lookup(terms, name, "term")));
            }
        require(rule.constant || !rule.granted.empty(), "empty authority");
        modifiers.push_back({target, Metric(stat), file.enabled ? int(s.bindings.size()) : -1});
        s.bindings.push_back(rule);
    }
}
}

Session::Session(std::vector<File> files) : game(*this)
{
    catalog = {
#include "rule_names.inc"
    };
    require(words("Creature").size() == Creatures && words("Item").size() == Items &&
            words("Skill").size() == Skills && words("Resource").size() == Resources,
            "inconsistent engine catalogue");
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
    identity = fingerprint(14695981039346656037ULL, schemaMarker);
    for (const auto& f : files) {
        identity = fingerprint(identity, f.name);
        identity = fingerprint(identity, f.feature ? "feature" : "library");
        identity = fingerprint(identity, f.enabled ? "enabled" : "disabled");
        if (!f.feature)
            identity = fingerprint(identity, *f.source);
        try {
            if (!f.feature) {
                programs.emplace(f.name, compile(*f.source));
            } else {
                // A handler may import a phrase from a different feature,
                // including one later in the file order.
                auto& definition = content[f.name];
                definition = literal(*f.source);
                if (definition.has("messages"))
                    game.text.sections[f.name].read(definition.at("messages"));
            }
        } catch (const std::exception& e) {
            fail(f.name + " " + e.what());
        }
    }
    // Resolve names before reading any references, including references in
    // earlier features. Disabled definitions reserve names but install no rows.
    auto extend = [&](const Text& category, const Text& section, unsigned maximum) {
        auto& table = catalog.at(category);
        std::set<Text> used, extra;
        for (const auto& entry : table.names) used.insert(entry.first);
        for (const auto& entry : table.ends) used.insert(entry.first);
        for (const auto& [owner, node] : content)
            for (const auto& [name, row] : node.get("definitions").get(section).fields) {
                if (section == "banks" && row.has("kind")) continue;
                require(used.insert(name).second, owner + " duplicate " + category + " " + name);
                extra.insert(name);
            }
        int count = int(words(category).size());
        require(count + extra.size() <= maximum, "too many " + (section == "roster" ? Text("creatures") : section));
        for (const Text& key : extra)
            table.names.emplace_back(key, count++);
        for (auto& [name, value] : table.ends) {
            if (name == "count") value = count;
            if (name == "last") value = count - 1;
        }
        return count;
    };
    creatureCount = extend("Creature", "roster", creatureCapacity);
    extend("Bank", "banks", 32768);
    extend("Landmark", "landmarks", 32768);

    std::set<Text> keys;
    auto& exclusive = game.providers;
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
                             "messages", "setting", "tool"});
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
            if (data.has("events"))
                bindEvents(*this, f, data.at("events"), handlers);
            if (data.has("definitions"))
                game.read(*this, data.at("definitions"), f.enabled);
            if (data.has("exclusive")) {
                const Text& role = data.at("exclusive").string();
                require(identifier(role), "invalid exclusive role");
                if (f.enabled && !exclusive.emplace(role, f.name).second)
                    fail("conflicting " + role + " providers " + exclusive.at(role) + " and " + f.name);
            }
            const auto prior = bindings.size();
            if (data.has("bindings"))
                for (const Node& row : data.at("bindings").list(64))
                    bind(*this, f, row, keys, modifiers);
            require(bindings.size() <= 2048, "too many attachments");
            if (f.enabled) {
                game.enabled.insert(f.name);
                if (!f.shared)
                    features.push_back({f.name, featureHeader(*f.source)});
            } else {
                // Check the whole pack at link time, even when the profile
                // picks a different provider. Keep only the selected rules.
                bindings.resize(prior);
            }
            identity = gameplayId(identity, std::move(data));
        } catch (const std::exception& e) {
            fail(f.name + " " + e.what());
        }
    }
    for (const auto& m : modifiers)
        game.attach(m.target, m.stat, m.term);
    installEvents(*this, handlers);
    game.link();
}
}
