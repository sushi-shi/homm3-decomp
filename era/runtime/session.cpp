#include "internal.h"
#include "era_schema.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string_view>

#ifdef _WIN32
#define ERA_API extern "C" __declspec(dllexport)
#else
#define ERA_API extern "C"
#endif

namespace Era::Rules {
namespace {
template<class F> int protect(Error* error, int failure, F operation) noexcept
{
    if (!error)
        return failure;
    error->text[0] = 0;
    try {
        return operation();
    } catch (const std::exception& e) {
        std::snprintf(error->text, sizeof error->text, "%s", e.what());
    } catch (...) {
        std::snprintf(error->text, sizeof error->text, "exception in rule runtime");
    }
    return failure;
}

bool pathPart(std::string_view part)
{
    return !part.empty() && part.size() <= 64 && part.front() >= 'a' && part.front() <= 'z' &&
           part.find_first_not_of("abcdefghijklmnopqrstuvwxyz_0123456789") == std::string_view::npos;
}

bool recordName(const Text& kind, std::string_view name)
{
    if (kind == "mod")
        return pathPart(name) && name != "contracts";
    if (kind != "lib")
        return false;
    if (name == "_encounters")
        return true;
    if (name.substr(0, 8) == "_shared_")
        return name.size() <= 64 && pathPart(name.substr(8)) && name.substr(8) != "contracts";
    // Scripts live at add-on/area/file. Nothing here is resolved on disk.
    for (int i = 0; i < 2; ++i) {
        const auto slash = name.find('/');
        if (slash == std::string_view::npos || !pathPart(name.substr(0, slash)) ||
            (!i && name.substr(0, slash) == "contracts"))
            return false;
        name.remove_prefix(slash + 1);
    }
    return pathPart(name);
}

std::unique_ptr<Session> open(const char* path, const Text& selection)
{
    require(selection.find('\0') == Text::npos, "invalid profile");
    std::istringstream profile(selection);
    std::set<Text> selected;
    Text line;
    while (std::getline(profile, line)) {
        std::istringstream row(line.substr(0, line.find('#')));
        Text name, setting, extra;
        if (!(row >> name))
            continue;
        require(!(row >> setting) || (setting == "1" && !(row >> extra)), "expected an enabled feature " + name);
        require(selected.insert(name).second, "duplicate feature " + name);
    }
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    require(input && input.tellg() >= 0 && input.tellg() <= 24 * 1024 * 1024, "cannot read rule pack or pack too large");
    input.seekg(0);
    require(std::getline(input, line) && line == "ERA-LUAU-2 " + std::to_string(schemaId),
            "expected an ERA-LUAU-2 pack matching this game");
    std::map<Text, Text> sources;
    std::vector<File> files;
    size_t count = 0;
    while (std::getline(input, line)) {
        std::istringstream row(line);
        Text id, kind, value, extra;
        unsigned size;
        require(line.size() <= 224 && (row >> kind >> id >> value >> size) && !(row >> extra) &&
                recordName(kind, id) && value == "1" &&
                files.size() < 1024 && size && size <= 1024 * 1024, "invalid pack index");
        const auto inserted = sources.emplace(kind + ":" + id, Text{});
        require(inserted.second, "duplicate name " + id);
        auto& source = inserted.first->second;
        source.resize(size);
        require(input.read(source.data(), size) && source.find('\0') == Text::npos &&
                (source.compare(0, 10, "--!strict\n") == 0 || source.compare(0, 11, "--!strict\r\n") == 0),
                "missing or non-strict source " + id);
        const bool feature = kind == "mod";
        if (feature)
            ++count;
        files.push_back({id, &source, feature, feature && selected.erase(id) == 1});
    }
    if (!selected.empty())
        fail("unknown feature " + *selected.begin());
    require(count && count <= 512 && input.eof(), "empty or incomplete rule pack");
    return std::make_unique<Session>(std::move(files));
}

// SplitMix64 produces one independent stream from the accepted occurrence.
// Reject the incomplete bucket for an unbiased ticket in [0, total).
uint64_t mix(uint64_t x)
{
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

unsigned pick(const Session& s, const Call& call, const Plan& plan, Memory& future)
{
    if (plan.options.size() == 1)
        return 0;
    const auto& t = s.triggers[call.trigger];
    auto& count = future.draws[{t.binding, call.owner, call.subject}];
    require(count < UINT64_MAX, "draw count exhausted");
    uint64_t key = fingerprint(14695981039346656037ULL, t.name);
    key = mix(key ^ (uint64_t(future.seed) << 32) ^ unsigned(t.source));
    key = mix(key ^ (uint64_t(call.owner) << 32) ^ call.subject);
    if (s.beforeBattle)
        key = mix(key ^ (uint64_t(future.battle) << 32) ^ future.round);
    key = mix(key ^ ++count);
    uint64_t draw;
    do {
        draw = mix(key += 0x9e3779b97f4a7c15ULL);
    } while (draw < (uint64_t(0) - plan.total) % plan.total);
    unsigned ticket = unsigned(draw % plan.total);
    for (unsigned i = 0; i < plan.options.size(); ++i) {
        const auto weight = unsigned(plan.options[i].weight);
        if (ticket < weight)
            return i;
        ticket -= weight;
    }
    fail("invalid distribution");
}

// No formatter code runs in the game or in the mod. A disclosed leaf
// belongs to this order's principal and comes from the same checked value
// that acceptance will store. Omit empty numeric lines of an account.
void statement(Text& out, const Binding& rule, const Text& saved)
{
    const Node next = rule.shape.decode(saved);
    auto line = [&](const Text& key, const Node& record) {
        if (record.type != Node::Table)
            return;
        Names values;
        for (const auto& field : rule.receipt->fields) {
            const auto& n = record.at(field);
            values.push_back(n.type == Node::String ? n.text : std::to_string(n.number));
        }
        out += "\n";
        if (!key.empty())
            out += key + "  ";
        out += rule.receipt->text.render(values);
        require(out.size() <= 512, "receipt exceeds the display limit");
    };
    if (rule.shape.type == Shape::Map) {
        for (const auto& [key, record] : next.fields)
            line(key, record);
    } else {
        line("", next);
    }
}

struct Draft {
    Session* owner;
    uint64_t revision;
    int low, high;
    std::vector<Call> calls;
    std::vector<Plan> plans;
    std::map<Memory::VisitKey, unsigned> visits;
    std::vector<std::vector<Effect>> effects;
    std::vector<Text> receipts;
    std::vector<Branch> branches;
    bool accepted = false;
    bool writes = false;

    Draft(Session& s, const Batch& input)
        : owner(&s), revision(s.revision), low(input.minimum), high(input.maximum),
          calls(input.calls, input.calls + input.count) {}

    bool build()
    {
        const auto& s = *owner;
        unsigned size = 1;
        const auto& first = s.triggers.at(calls.front().trigger);
        const Moment phase = first.moment;
        const int base = calls.front().view.base;
        std::set<std::tuple<int, unsigned, unsigned>> seen;
        std::set<Key> writers;
        for (const Call& call : calls) {
            const Trigger& t = s.triggers.at(call.trigger);
            require(t.moment == phase, "mixed decision stage");
            if (phase == Value)
                require(t.source == first.source && t.stat == first.stat && call.view.base == base, "mixed quantities");
            require(seen.emplace(call.trigger, call.owner, call.subject).second, "duplicate occurrence");
            try {
                const unsigned interval = s.grants[call.trigger].interval;
                if (interval) {
                    checkOwner(Site, call.subject);
                    const int day = call.view.day.day;
                    require(day > 0 && day <= 32767, "invalid visit day");
                    const unsigned period = 1 + (day - 1) / interval;
                    const Memory::VisitKey key{call.trigger, call.subject};
                    auto prior = s.memory.visits.find(key);
                    if (prior != s.memory.visits.end() && prior->second >= period)
                        return false;
                    require(visits.emplace(key, period).second, "repeated site offer");
                    writes = true;
                }
                auto p = s.evaluate(call, int(plans.size()), s.memory);
                if (p.options.empty())
                    return false;
                require(size <= MaxBranches / p.options.size(), "branch product exceeds forecast limit");
                size *= unsigned(p.options.size());
                if (std::any_of(p.options.begin(), p.options.end(), [](const auto& branch) { return branch.save.has_value(); })) {
                    require(writers.insert({t.binding, call.owner}).second, "competing state replacements");
                    writes = true;
                }
                writes |= p.options.size() > 1;
                plans.push_back(std::move(p));
            } catch (const std::exception& e) {
                fail(Text(t.name) + " " + methods[phase] + " " + e.what());
            }
        }

        effects.resize(size);
        receipts.resize(size);
        branches.reserve(size);
        // A combat snapshot borrows the map's record budget. Its own
        // tickets disappear at settlement, restoring the map streams.
        size_t used = 32 + s.memory.draws.size() * 20 + s.memory.visits.size() * 12;
        for (const auto& entry : visits)
            if (!s.memory.visits.count(entry.first))
                used += 12;
        if (s.beforeBattle)
            used += s.beforeBattle->draws.size() * 20;
        if (writes)
            for (const auto& r : s.memory.records)
                used += 12 + r.second.size();
        for (unsigned index = 0; index < size; ++index) {
            unsigned digits = index;
            double probability = 1;
            auto& requests = effects[index];
            std::vector<Term> contributions;
            size_t bytes = used;
            for (unsigned i = 0; i < calls.size(); ++i) {
                const auto& p = plans[i];
                const auto& option = p.options[digits % p.options.size()];
                digits /= unsigned(p.options.size());
                probability *= double(option.weight) / p.total;
                if (option.term)
                    contributions.push_back(*option.term);
                requests.insert(requests.end(), option.effects.begin(), option.effects.end());
                if (writes) {
                    const auto& c = calls[i];
                    const int b = s.triggers[c.trigger].binding;
                    if (p.options.size() > 1 && !s.memory.draws.count({b, c.owner, c.subject}))
                        bytes += 20;
                    if (option.save) {
                        if (phase == Use && s.bindings[b].receipt)
                            statement(receipts[index], s.bindings[b], *option.save);
                        auto prior = s.memory.records.find({b, c.owner});
                        if (prior != s.memory.records.end())
                            bytes -= 12 + prior->second.size();
                        if (*option.save != s.bindings[b].initial)
                            bytes += 12 + option.save->size();
                    }
                }
            }
            if (phase == Use && calls.size() > 1)
                require(std::none_of(requests.begin(), requests.end(), [](const Effect& e) { return e.op == Fight; }),
                        "a challenge must be a separate decision");
            require(bytes <= MaxSave, "rule save would exceed capacity");
            const int value = phase == Value ? resolve(base, low, high, contributions) : 0;
            branches.push_back({value, probability, unsigned(requests.size()), requests.data(), receipts[index].c_str()});
        }
        return true;
    }

    bool matches(const Session& s, const Batch& input) const
    {
        return owner == &s && revision == s.revision && calls.size() == input.count && input.calls &&
               low == input.minimum && high == input.maximum &&
               !std::memcmp(calls.data(), input.calls, calls.size() * sizeof(Call));
    }

    void apply(Memory& future, size_t i, unsigned index) const
    {
        const auto& save = plans[i].options[index].save;
        if (!save)
            return;
        const Call& call = calls[i];
        const Key key{owner->triggers[call.trigger].binding, call.owner};
        if (*save == owner->bindings[key.binding].initial)
            future.records.erase(key);
        else
            future.records[key] = *save;
    }

    int commit(Session& session)
    {
        int result = 0, stride = 1;
        if (writes) {
            Memory future = session.memory;
            for (const auto& [key, period] : visits)
                future.visits[key] = period;
            for (size_t i = 0; i < calls.size(); ++i) {
                const auto& call = calls[i];
                const auto& plan = plans[i];
                unsigned index = pick(session, call, plan, future);
                apply(future, i, index);
                result += stride * int(index);
                stride *= int(plan.options.size());
            }
            session.memory = std::move(future);
        }
        ++session.revision;
        accepted = true;
        return result;
    }
};

int __cdecl prepare(void* handle, const Batch* batch, Quote* quote, Error* error)
{
    return protect(error, 0, [&] {
        require(handle && batch && quote && !quote->token && batch->count && batch->count <= MaxCalls && batch->calls,
                "invalid quote request");
        auto& s = *static_cast<Session*>(handle);
        require(s.live, "scenario has not started");
        auto draft = std::make_unique<Draft>(s, *batch);
        if (!draft->build())
            return 0;
        quote->count = unsigned(draft->branches.size());
        quote->branches = draft->branches.data();
        quote->token = draft.release();
        return 1;
    });
}

int __cdecl project(void* handle, const Quote* quote, unsigned branch, const Batch* batch, int* value, Error* error)
{
    return protect(error, 0, [&] {
        require(handle && quote && quote->token && batch && batch->count && batch->count <= MaxCalls &&
                batch->calls && value, "invalid projection");
        const auto& draft = *static_cast<const Draft*>(quote->token);
        const auto& s = *static_cast<const Session*>(handle);
        if (draft.owner != &s || draft.accepted || draft.revision != s.revision || branch >= draft.branches.size())
            return 0;
        Memory future = s.memory;
        for (size_t i = 0; i < draft.calls.size(); ++i) {
            unsigned size = unsigned(draft.plans[i].options.size());
            draft.apply(future, i, branch % size);
            branch /= size;
        }
        const int base = batch->calls[0].view.base;
        const Trigger& first = s.triggers.at(batch->calls[0].trigger);
        std::set<std::tuple<int, unsigned, unsigned>> seen;
        std::vector<Term> contributions;
        for (unsigned j = 0; j < batch->count; ++j) {
            const Call& c = batch->calls[j];
            const Trigger& t = s.triggers.at(c.trigger);
            require(t.moment == Value && t.source == first.source && t.stat == first.stat &&
                    c.view.base == base, "mixed dependent quantities");
            require(seen.emplace(c.trigger, c.owner, c.subject).second, "duplicate dependent quantity");
            const Plan plan = s.evaluate(c, j, future);
            require(plan.options.size() == 1, "dependent quantity must be definite");
            if (plan.options.front().term)
                contributions.push_back(*plan.options.front().term);
        }
        *value = resolve(base, batch->minimum, batch->maximum, contributions);
        return 1;
    });
}

int __cdecl accept(void* handle, const Batch* batch, Quote* quote, Error* error)
{
    return protect(error, Refused, [&]() -> int {
        require(handle && batch && quote && quote->token, "no pending quote");
        auto& draft = *static_cast<Draft*>(quote->token);
        auto& s = *static_cast<Session*>(handle);
        if (draft.accepted)
            return AlreadyAccepted;
        if (!draft.matches(s, *batch))
            return Stale;
        return draft.commit(s);
    });
}

void __cdecl discard(Quote* quote)
{
    if (quote) {
        delete static_cast<Draft*>(quote->token);
        *quote = {};
    }
}

void __cdecl start(void* handle, unsigned seed)
{
    auto& s = *static_cast<Session*>(handle);
    s.memory = Memory{};
    s.memory.seed = seed;
    s.beforeBattle.reset();
    s.live = true;
    ++s.revision;
}

int __cdecl save(void* handle, void* data, unsigned capacity, Error* error)
{
    return protect(error, -1, [&] {
        auto& s = *static_cast<Session*>(handle);
        require(s.live && !s.beforeBattle, "cannot save an uncommitted attempt");
        auto bytes = s.serialize(s.memory, true);
        if (data) {
            require(capacity >= bytes.size(), "insufficient rule save capacity");
            std::memcpy(data, bytes.data(), bytes.size());
        }
        return int(bytes.size());
    });
}

int __cdecl load(void* handle, const void* data, unsigned length, Error* error)
{
    return protect(error, 0, [&] {
        auto& s = *static_cast<Session*>(handle);
        require(!s.beforeBattle && data && length <= MaxSave, "invalid rule save");
        s.memory = s.restore(Text(static_cast<const char*>(data), length));
        ++s.revision;
        s.live = true;
        return 1;
    });
}

void erase(Session& s, Owner scope, std::optional<unsigned> id)
{
    auto matches = [&](int binding, unsigned owner) {
        return s.bindings[binding].owner == scope && (!id || owner == *id);
    };
    if (scope == Site) {
        auto& visits = s.memory.visits;
        for (auto it = visits.begin(); it != visits.end();)
            if (!id || it->first.second == *id)
                it = visits.erase(it);
            else
                ++it;
    }
    auto& records = s.memory.records;
    for (auto it = records.begin(); it != records.end();)
        if (matches(it->first.binding, it->first.owner))
            it = records.erase(it);
        else
            ++it;
    // A replacement in a reused slot gets a fresh record. It cannot
    // restart the first ticket of the same side and round.
    if (id && scope >= BattleStack && s.beforeBattle)
        return;
    auto& draws = s.memory.draws;
    for (auto it = draws.begin(); it != draws.end();)
        if (matches(std::get<0>(it->first), std::get<1>(it->first)))
            it = draws.erase(it);
        else
            ++it;
}

void __cdecl expire(void* handle, Owner scope, unsigned id)
{
    auto& s = *static_cast<Session*>(handle);
    erase(s, scope, id);
    ++s.revision;
}

int __cdecl battle(void* handle, int phase, Error* error)
{
    return protect(error, 0, [&] {
        auto& s = *static_cast<Session*>(handle);
        require(s.live && (phase == Enter) != s.beforeBattle.has_value(), "invalid battle transition");
        switch (phase) {
        case Enter:
            require(s.memory.battle != UINT_MAX, "battle counter exhausted");
            s.beforeBattle = s.memory;
            s.memory.draws.clear();
            ++s.memory.battle;
            break;
        case Retry: {
            auto next = *s.beforeBattle;
            next.draws.clear();
            ++next.battle;
            s.memory = std::move(next);
            break;
        }
        case EndRound:
            erase(s, SideTargetRound, {});
            ++s.memory.round;
            break;
        case Settle:
            erase(s, SideTargetRound, {});
            erase(s, BattleStack, {});
            s.memory.round = 0;
            s.memory.draws = std::move(s.beforeBattle->draws);
            s.beforeBattle.reset();
            break;
        case Abandon:
            s.memory = std::move(*s.beforeBattle);
            s.beforeBattle.reset();
            break;
        default: fail("unknown battle transition");
        }
        ++s.revision;
        return 1;
    });
}

int __cdecl describe(void* handle, unsigned index, unsigned id, char* display, unsigned capacity)
{
    if (!handle || !display || !capacity)
        return 0;
    display[0] = 0;
    Error error{};
    return protect(&error, 0, [&] {
        const auto& s = *static_cast<Session*>(handle);
        const auto& t = s.triggers.at(index);
        if (!s.live || t.moment != Use || (t.owner != Hero && t.owner != Player && t.owner != Companion))
            return 0;
        checkOwner(t.owner, id);
        const auto& rule = s.bindings[t.binding];
        auto saved = s.memory.records.find({t.binding, id});
        const auto& bytes = saved == s.memory.records.end() ? rule.initial : saved->second;
        Text message;
        if (rule.receipt)
            statement(message, rule, bytes);
        else if (t.source == Training) {
            const auto value = rule.shape.decode(bytes);
            if (value.type == Node::String) {
                for (int i = 0; i < t.choiceCount; ++i)
                    if (value.text == t.choices[i])
                        message = t.labels[i];
            } else if (value.type == Node::Boolean)
                message = value.number ? "Enabled" : "Disabled";
        }
        if (message.empty() || message.size() >= capacity)
            return 0;
        std::memcpy(display, message.c_str(), message.size() + 1);
        return 1;
    });
}

void __cdecl close(void* handle) { delete static_cast<Session*>(handle); }

int __cdecl setting(void* handle, const char* name)
{
    return static_cast<Session*>(handle)->game.setting(name);
}

int __cdecl measure(void* handle, const char* feature, Metric stat, int base, int rank,
                    int level, int low, int high, const Amount* amount, Error* error)
{
    return protect(error, std::max(low,std::min(base,high)), [&] {
        require(handle && feature && amount && unsigned(stat)<Metrics, "invalid ability attribute");
        return static_cast<Session*>(handle)->game.measure(feature,stat,base,rank,level,low,high,*amount);
    });
}

void __cdecl configure(void* handle, const char* name, int value)
{
    if (!handle || !name) return;
    auto& options=static_cast<Session*>(handle)->game.options;
    const auto found=options.find(name);
    if (found!=options.end()) found->second=value;
}
}

Api Session::api()
{
    return {this, close, setting, unsigned(triggers.size()), triggers.data(), unsigned(encounters.size()), encounters.data(),
            prepare, project, accept, discard, start, save, load, battle, expire, describe, Native::interface(), configure, measure};
}

ERA_API int __cdecl EraOpenRulesV2(unsigned version, unsigned size, const char* path,
                                  const char* profile, unsigned length, Api* api, Error* error)
{
    return protect(error, 0, [&] {
        require(version == schemaId && size == sizeof(Api) && api && path && profile && length <= 65536,
                Text("game or rule interface mismatch ") + schemaMarker);
        auto session = open(path, Text(profile, length));
        *api = session->api();
        session.release();
        return 1;
    });
}
}
