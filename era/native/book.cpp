#include "../vm/rules/internal.h"

namespace Era::Native {
namespace {
Book* book(void* session)
{
    return session ? &static_cast<Rules::Session*>(session)->game : nullptr;
}

void __cdecl attach(void* session, Draw rng, Name title, Log notify)
{
    if (Book* b = book(session)) {
        b->random = rng;
        b->title = title;
        b->report = notify;
    }
}

const char* __cdecl selected(void* session, unsigned index, const char** header)
{
    if (!session)
        return nullptr;
    const auto& features = static_cast<Rules::Session*>(session)->features;
    if (index >= features.size())
        return nullptr;
    const auto& feature = features[index];
    if (header)
        *header = feature.header.c_str();
    return feature.name.c_str();
}

int __cdecl handles(void* session, int event)
{
    const Book* b = book(session);
    return b && unsigned(event) < eventCount && !b->services[event].empty();
}

const char* __cdecl service(void* session, int event, unsigned index, int* priority)
{
    if (!handles(session,event))
        return nullptr;
    const auto& entries = book(session)->services[event];
    if (index >= entries.size())
        return nullptr;
    if (priority)
        *priority = entries[index].order;
    return entries[index].owner.c_str();
}

int __cdecl action(void* session, int event, unsigned index, const void* input, unsigned length,
                   void* output, unsigned capacity, Error* failure)
{
    if (!handles(session,event) || !input || !output || !failure)
        return 0;
    const Book& b = *book(session);
    if (index >= b.services[event].size())
        return 0;
    const auto& entry = b.services[event][index];
    failure->text[0] = 0;
    if (length != entry.input || capacity != entry.output)
        return 0;
    try {
        entry.run(b,input,output);
        return 1;
    } catch (const std::exception& e) {
        std::snprintf(failure->text, sizeof failure->text, "%s %s: %s",entry.owner.c_str(),
                      eventLabel(Event(event)),e.what());
    } catch (...) {
        std::snprintf(failure->text, sizeof failure->text, "%s failed",entry.owner.c_str());
    }
    if (b.report)
        b.report(failure->text);
    return 0;
}

int __cdecl combine(void* session, int event, const void* input, unsigned length,
                    void* output, unsigned capacity, Error* failure)
{
    if (!handles(session,event))
        return 0;
    const auto size = book(session)->services[event].size();
    for (unsigned i = 0; i < size; ++i)
        if (!action(session,event,i,input,length,output,capacity,failure))
            return 0;
    return 1;
}
}

const NativeGame* interface()
{
    static const NativeGame game{handles,service,combine,action,attach,selected};
    return &game;
}

int Book::roll(int low, int high) const
{
    if (!random || high < low)
        throw std::logic_error("a game draw requires a committed action and a valid range");
    return high == low ? low : random(low,high);
}

std::string Book::name(int kind, int id) const
{
    const char* text = title ? title(kind,id) : nullptr;
    return text && *text ? text : std::to_string(id);
}

void Book::configure(const char* feature,int initial)
{
    if (has(feature)) options.emplace(feature,initial);
}

int Book::setting(const char* feature) const
{
    if (!feature) return -1;
    const auto it=options.find(feature);
    if (it!=options.end()) return it->second;
    return selected(feature) ? 1 : -1;
}

void Book::priority(const char* feature,Event stage,int order)
{
    for (auto& service:services[stage])
        if (service.owner==feature) service.order=order;
}

void Book::metrics(const char* feature, std::initializer_list<Metric> names)
{
    auto& fields=attributes[feature];
    for (Metric name : names)
        fields.try_emplace(name);
}

void Book::attach(const std::string& feature, Metric stat, int trigger)
{
    const auto found=attributes.find(feature);
    if (found==attributes.end() || !found->second.count(stat))
        throw std::logic_error("undeclared attribute on "+feature);
    if (trigger < 0 || !has(feature.c_str())) return;
    auto& rules=found->second.at(stat).rules;
    Rules::require(rules.size()<Rules::MaxCalls,"too many terms on "+feature);
    rules.push_back(trigger);
}

int Book::measure(const char* feature, Metric stat, int base, int rank, int level,
                  int low, int high, Rules::Amount amount) const
{
    if (stat==Metric::Chance) {
        low=std::max(0,low);
        high=std::min(10000,high);
    }
    if (high<low) throw std::logic_error("invalid ability bounds");
    const auto found=attributes.find(feature);
    if (found==attributes.end() || !found->second.count(stat))
        throw std::logic_error(std::string("missing ability attribute on ")+feature);
    const auto& field=found->second.at(stat);
    if (field.rules.empty()) return std::clamp(base,low,high);
    const std::array<int,8> key{base,rank,level,low,high,amount.creature,amount.resource,amount.quantity};
    auto it=field.amounts.find(key);
    if (it!=field.amounts.end()) return it->second;

    Rules::Call call{};
    call.view.base=base;
    call.view.rank=rank;
    call.view.party.level=level;
    call.view.amount=amount;
    std::vector<Rules::Term> terms;
    for (int trigger : field.rules) {
        call.trigger=trigger;
        const auto plan=session.evaluate(call,0,session.memory);
        Rules::require(plan.options.size()==1,"an attribute must be definite");
        if (const auto& term=plan.options.front().term)
            terms.push_back(*term);
    }
    const int value=Rules::resolve(base,low,high,terms);
    // Keep an unbounded sequence of different combat estimates from
    // retaining an unbounded amount of memory for the life of a map.
    if (field.amounts.size()>=128) field.amounts.clear();
    field.amounts.emplace(key,value);
    return value;
}

void scenario(Book&);
void definitions(Book&);
void calendar(Book&);
void travel(Book&);
void workforce(Book&);
void ranks(Book&);
void essentials(Book&);
void generation(Book&);
void heroes(Book&);
void beasts(Book&);
void factions(Book&);
void world(Book&);
void ai(Book&);
void towns(Book&);
void guards(Book&);
void adventure(Book&);
void landmarks(Book&);
void quests(Book&);
void companions(Book&);
void treasures(Book&);
void machines(Book&);
void magic(Book&);
void missions(Book&);
void controls(Book&);
void gem(Book&);
void classes(Book&);
void development(Book&);

void Book::link()
{
    scenario(*this);
    definitions(*this);
    calendar(*this);
    travel(*this);
    workforce(*this);
    ranks(*this);
    essentials(*this);
    generation(*this);
    heroes(*this);
    beasts(*this);
    factions(*this);
    world(*this);
    ai(*this);
    towns(*this);
    guards(*this);
    adventure(*this);
    landmarks(*this);
    quests(*this);
    companions(*this);
    treasures(*this);
    machines(*this);
    magic(*this);
    missions(*this);
    controls(*this);
    gem(*this);
    classes(*this);
    development(*this);
    // The host interleaves native work with world transitions at fixed
    // priorities. Equal priorities preserve the engine's declared order.
    for (auto& entries:services)
        std::stable_sort(entries.begin(),entries.end(),
            [](const Computation& a,const Computation& b){ return a.order>b.order; });
}
}
