#include "internal.h"

namespace Era::Rules {
namespace {
// The state schema supplies field order and widths. The stream never contains
// a pointer, a field name supplied by Lua, or a suspended function.
void word(Text& dst, unsigned value)
{
    for (unsigned i = 0; i < 4; ++i)
        dst.push_back(char(value >> (i * 8)));
}

void wide(Text& dst, uint64_t value)
{
    word(dst, unsigned(value));
    word(dst, unsigned(value >> 32));
}

struct Reader {
    std::string_view left;

    unsigned byte()
    {
        require(!left.empty(), "truncated rule state");
        unsigned b = static_cast<unsigned char>(left.front());
        left.remove_prefix(1);
        return b;
    }

    unsigned word()
    {
        unsigned value = 0;
        for (unsigned i = 0; i < 4; ++i)
            value |= byte() << (8 * i);
        return value;
    }

    uint64_t wide()
    {
        const uint64_t low = word();
        return low | (uint64_t(word()) << 32);
    }

    Text block()
    {
        const unsigned n = word();
        require(n <= MaxState && n <= left.size(), "invalid rule state length");
        const Text result(left.substr(0, n));
        left.remove_prefix(n);
        return result;
    }
};

bool writeValue(Text& out, const Shape& s, const Node& n)
{
    if (out.size() > MaxState)
        fail("saved value exceeds 4096 bytes");
    switch (s.type) {
    case Shape::Empty:
        return n.type == Node::Nil;
    case Shape::Truth:
        if (n.type != Node::Boolean)
            return false;
        out.push_back(char(n.number));
        return true;
    case Shape::Int:
        if (n.type != Node::Integer || n.number < s.low || n.number > s.high)
            return false;
        word(out, unsigned(n.number));
        return true;
    case Shape::Enum: {
        if (n.type != Node::String)
            return false;
        auto found = std::find(s.names.begin(), s.names.end(), n.text);
        if (found == s.names.end())
            return false;
        out.push_back(char(found - s.names.begin()));
        return true;
    }
    case Shape::Record:
        if (n.type != Node::Table || !n.items.empty() || n.fields.size() != s.names.size())
            return false;
        for (size_t i = 0; i < s.parts.size(); ++i)
            if (!writeValue(out, s.parts[i], n.get(s.names[i])))
                return false;
        return true;
    case Shape::Map: {
        if (n.type != Node::Table || !n.items.empty() || n.fields.size() > s.names.size())
            return false;
        out.push_back(char(n.fields.size()));
        size_t count = 0;
        for (size_t i = 0; i < s.names.size(); ++i) {
            auto field = n.fields.find(s.names[i]);
            if (field == n.fields.end())
                continue;
            out.push_back(char(i));
            if (!writeValue(out, s.parts[0], field->second))
                return false;
            ++count;
        }
        return count == n.fields.size();
    }
    case Shape::Array:
        if (n.type != Node::Table || !n.fields.empty() || n.items.size() > size_t(s.high))
            return false;
        out.push_back(char(n.items.size()));
        for (const auto& elt : n.items)
            if (!writeValue(out, s.parts[0], elt))
                return false;
        return true;
    case Shape::Union: {
        std::optional<Text> match;
        for (size_t i = 0; i < s.parts.size(); ++i) {
            Text option(1, char(i));
            if (writeValue(option, s.parts[i], n)) {
                if (match)
                    return false;
                match = std::move(option);
            }
        }
        if (!match)
            return false;
        out += *match;
        return true;
    }
    }
    return false;
}

Node readValue(Reader& reader, const Shape& s)
{
    Node object(Node::Table);
    switch (s.type) {
    case Shape::Empty:
        return {};
    case Shape::Truth: {
        const unsigned value = reader.byte();
        require(value <= 1, "invalid saved boolean");
        return Node(Node::Boolean, value);
    }
    case Shape::Int: {
        const int64_t n = reader.word();
        const int value = int(n > INT_MAX ? n - 4294967296LL : n);
        require(value >= s.low && value <= s.high, "saved integer out of range");
        return Node(Node::Integer, value);
    }
    case Shape::Enum: {
        unsigned id = reader.byte();
        require(id < s.names.size(), "unknown saved choice");
        return Node(s.names[id]);
    }
    case Shape::Record:
        for (size_t i = 0; i < s.parts.size(); ++i)
            object.fields.emplace(s.names[i], readValue(reader, s.parts[i]));
        return object;
    case Shape::Map: {
        const unsigned count = reader.byte();
        for (unsigned i = 0; i < count; ++i) {
            const unsigned id = reader.byte();
            require(id < s.names.size(), "unknown saved map key");
            require(object.fields.emplace(s.names[id], readValue(reader, s.parts[0])).second, "duplicate saved map key");
        }
        return object;
    }
    case Shape::Array: {
        const int count = int(reader.byte());
        require(count <= s.high, "saved list exceeds declared length");
        for (int i = 0; i < count; ++i)
            object.items.push_back(readValue(reader, s.parts[0]));
        return object;
    }
    case Shape::Union: {
        const unsigned tag = reader.byte();
        require(tag < s.parts.size(), "unknown saved state alternative");
        return readValue(reader, s.parts[tag]);
    }
    }
    fail("unknown state kind");
}
}

Shape Shape::read(const Node& n, const Catalog& catalog, int depth)
{
    require(depth < 8, "state schema nesting limit");
    Shape s;
    if (n.type == Node::Nil && !depth)
        return s;
    if (n.type == Node::String) {
        if (n.text == "boolean")
            s.type = Truth;
        else {
            auto keys = catalog.find(n.text);
            require(keys != catalog.end() && !keys->second.empty() && keys->second.size() <= 255, "unknown state key type");
            s.type = Enum;
            s.names = keys->second;
        }
    } else if (!n.items.empty()) {
        s.type = Enum;
        for (const auto& name : n.list(64)) {
            require(identifier(name.string()) && std::find(s.names.begin(), s.names.end(), name.text) == s.names.end(),
                    "duplicate or invalid state choice");
            s.names.push_back(name.text);
        }
    } else if (n.has("int")) {
        n.record({"int"});
        const auto& bounds = n.at("int").list(2);
        require(bounds.size() == 2, "expected two state bounds");
        s.type = Int;
        s.low = bounds[0].integer();
        s.high = bounds[1].integer(s.low);
    } else if (n.has("record")) {
        n.record({"record"});
        const Node& fields = n.at("record");
        require(!fields.fields.empty() && fields.fields.size() <= 32, "invalid state record");
        s.type = Record;
        for (const auto& field : fields.fields) {
            s.names.push_back(field.first);
            s.parts.push_back(read(field.second, catalog, depth + 1));
        }
    } else if (n.has("oneOf")) {
        n.record({"oneOf"});
        s.type = Union;
        for (const auto& shape : n.at("oneOf").list(16))
            s.parts.push_back(read(shape, catalog, depth + 1));
        require(s.parts.size() >= 2, "state union needs alternatives");
    } else if (n.has("array")) {
        n.record({"array", "limit"});
        s.type = Array;
        s.high = n.at("limit").integer(1, 64);
        s.parts.push_back(read(n.at("array"), catalog, depth + 1));
    } else {
        n.record({"map", "of"});
        s.type = Map;
        auto keys = catalog.find(n.at("map").string());
        require(keys != catalog.end() && !keys->second.empty() && keys->second.size() <= 255, "unknown state map type");
        s.names = keys->second;
        s.parts.push_back(read(n.at("of"), catalog, depth + 1));
    }
    return s;
}

Text Shape::encode(const Node& value) const
{
    Text result;
    require(writeValue(result, *this, value) && result.size() <= MaxState, "state does not match the declared schema");
    return result;
}

Node Shape::decode(const Text& bytes) const
{
    Reader reader{bytes};
    Node n = readValue(reader, *this);
    require(reader.left.empty() && encode(n) == bytes, "noncanonical rule state");
    return n;
}

void checkOwner(Owner scope, unsigned id)
{
    static const unsigned limit[Owners] = {1, 8, 156, 2 * 1024 * 1024, Creatures, 156, 42, 84};
    require(unsigned(scope) < Owners && id < limit[scope], "invalid state owner");
}

Text Session::serialize(const Memory& data, bool persistent) const
{
    Text out("ERA2", 4);
    wide(out, identity);
    word(out, data.seed);
    word(out, data.battle);
    auto binding = [&](int index, unsigned id) {
        const auto& rule = bindings.at(index);
        checkOwner(rule.owner, id);
        require(!persistent || rule.owner < BattleStack, "battle state outside an attempt");
        word(out, index);
        word(out, id);
    };
    word(out, unsigned(data.records.size()));
    for (const auto& [key, bytes] : data.records) {
        binding(key.binding, key.owner);
        word(out, unsigned(bytes.size()));
        out += bytes;
        require(out.size() <= MaxSave, "rule save capacity exceeded");
    }
    word(out, unsigned(data.draws.size()));
    for (const auto& [key, count] : data.draws) {
        binding(std::get<0>(key), std::get<1>(key));
        word(out, std::get<2>(key));
        wide(out, count);
    }
    word(out, unsigned(data.visits.size()));
    for (const auto& [site, period] : data.visits) {
        word(out, site.first);
        word(out, site.second);
        word(out, period);
    }
    require(out.size() <= MaxSave, "rule save capacity exceeded");
    return out;
}

Memory Session::restore(const Text& bytes) const
{
    require(bytes.size() <= MaxSave && bytes.compare(0, 4, "ERA2") == 0, "missing rule save header");
    Reader r{std::string_view(bytes).substr(4)};
    require(r.wide() == identity, "the saved rules require a different pack or selection");
    Memory next;
    next.seed = r.word();
    next.battle = r.word();
    auto key = [&]() {
        const unsigned index = r.word(), id = r.word();
        require(index < bindings.size() && bindings[index].owner < BattleStack, "unknown saved binding");
        checkOwner(bindings[index].owner, id);
        return Key{int(index), id};
    };
    for (unsigned n = r.word(); n; --n) {
        const Key k = key();
        const Binding& rule = bindings[k.binding];
        require(rule.owner != Stateless, "unexpected state for " + rule.name);
        Text value = r.block();
        rule.shape.decode(value);
        require(value != rule.initial && next.records.emplace(k, std::move(value)).second, "repeated or redundant state");
    }
    for (unsigned n = r.word(); n; --n) {
        const Key k = key();
        const unsigned subject = r.word();
        const auto count = r.wide();
        require(count > 0 && next.draws.emplace(Memory::Counter{k.binding, k.owner, subject}, count).second,
                "invalid saved draw count");
    }
    for (unsigned n = r.word(); n; --n) {
        const unsigned trigger = r.word(), subject = r.word(), period = r.word();
        checkOwner(Site, subject);
        require(trigger < grants.size() && grants[trigger].interval, "unknown saved visit");
        require(period && period <= 1 + 32766 / grants[trigger].interval &&
                next.visits.emplace(Memory::VisitKey{int(trigger), subject}, period).second,
                "invalid saved visit interval");
    }
    require(r.left.empty() && serialize(next, true) == bytes, "invalid or unordered saved records");
    return next;
}
}
