#include "../runtime/internal.h"

namespace Era::Native {
namespace {
Book* book(void* session)
{
    return session ? &static_cast<Rules::Session*>(session)->game : nullptr;
}

void __cdecl attach(void* session, Draw rng, Name title, Log notify, World::Gate world)
{
    if (Book* b = book(session)) {
        b->random = rng;
        b->title = title;
        b->report = notify;
        b->world = world;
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

void __cdecl settings(void* session, int* values)
{
    if (const Book* b = book(session))
        b->settings(values);
}

const char* __cdecl providerName(void* session, const char* role)
{
    const Book* b = book(session);
    if (!b || !role)
        return nullptr;
    auto it = b->providers.find(role);
    return it == b->providers.end() ? nullptr : it->second.c_str();
}

const char* __cdecl contentText(void* session, const char* path)
{
    const Book* b = book(session);
    const auto* found = b && path ? b->content(path) : nullptr;
    return found ? found->text.c_str() : nullptr;
}

const char* __cdecl contentName(void* session, const char* path, unsigned index)
{
    const Book* b = book(session);
    const auto* found = b && path ? b->content(path) : nullptr;
    return found && index < found->rows.size() ? std::next(found->rows.begin(),index)->first.c_str() : nullptr;
}

const UnitRow* __cdecl unit(void* session, int id)
{
    const Book* b = book(session);
    if (!b)
        return nullptr;
    auto it = b->data.roster.find(id);
    return it == b->data.roster.end() ? nullptr : &it->second;
}

const UnitAppearance* __cdecl appearance(void* session, int id)
{
    const Book* b = book(session);
    if (!b)
        return nullptr;
    auto it = b->data.appearances.find(id);
    return it == b->data.appearances.end() ? nullptr : &it->second;
}

const TownPanorama* __cdecl townScreen(void* session, int faction)
{
    const Book* b = book(session);
    if (!b)
        return nullptr;
    auto it = b->data.townScreens.find(faction);
    return it == b->data.townScreens.end() ? nullptr : &it->second;
}

const SiteShape* __cdecl bankSite(void* session, unsigned index)
{
    const Book* b = book(session);
    return b && index < b->data.bankSites.size() ? &b->data.bankSites[index] : nullptr;
}

const Landmark* __cdecl landmark(void* session, unsigned index)
{
    const Book* b = book(session);
    return b && index < b->data.landmarks.size() ? &b->data.landmarks[index] : nullptr;
}

const WanderingPool* __cdecl wanderers(void* session)
{
    const Book* b = book(session);
    return b && b->data.wanderers.count ? &b->data.wanderers : nullptr;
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

// Every listener starts with what the ones before it have made of the result.
// One that fails is reported and leaves no trace in it, and the rest still run.
int invoke(void* session, int event, unsigned index, bool compose, const void* input, unsigned length,
           void* output, unsigned capacity, Error* failure)
{
    if (!handles(session,event) || !input || !output || !failure)
        return 0;
    const auto& b = *book(session);
    const auto& entries = b.services[event];
    if (index >= entries.size())
        return 0;
    failure->text[0] = 0;
    const unsigned end = compose ? unsigned(entries.size()) : index + 1;
    if (length != entries[index].input || capacity != entries[index].output)
        return 0;
    const auto* start = static_cast<const unsigned char*>(output);
    std::vector<unsigned char> accepted(start, start + capacity), draft;
    bool answered = false;
    for (; index < end; ++index) {
        try {
            draft = accepted;
            entries[index].run(b, input, draft.data());
            accepted.swap(draft);
            answered = true;
            continue;
        } catch (const std::exception& e) {
            std::snprintf(failure->text, sizeof failure->text, "%s %s: %s", entries[index].owner.c_str(),
                          eventLabel(Event(event)), e.what());
        } catch (...) {
            std::snprintf(failure->text, sizeof failure->text, "%s failed", entries[index].owner.c_str());
        }
        if (b.report)
            b.report(failure->text);
    }
    std::memcpy(output, accepted.data(), capacity);
    return answered;
}

int __cdecl action(void* session, int event, unsigned index, const void* input, unsigned length,
                   void* output, unsigned capacity, Error* failure)
{
    return invoke(session, event, index, false, input, length, output, capacity, failure);
}

int __cdecl combine(void* session, int event, const void* input, unsigned length,
                    void* output, unsigned capacity, Error* failure)
{
    return invoke(session, event, 0, true, input, length, output, capacity, failure);
}
}

const NativeGame* interface()
{
    static const NativeGame game{handles,service,combine,action,attach,selected,providerName,settings,contentText,contentName,unit,appearance,wanderers,townScreen,bankSite,landmark};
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

void Book::attach(const std::string& feature, Metric stat, int term)
{
    const auto found=attributes.find(feature);
    if (found==attributes.end() || !found->second.count(stat))
        throw std::logic_error("undeclared attribute on "+feature);
    if (term < 0 || !selected(feature.c_str())) return;
    auto& terms=found->second.at(stat).terms;
    Rules::require(terms.size()<Rules::MaxTerms,"too many terms on "+feature);
    terms.push_back(term);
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
    if (field.terms.empty()) return std::clamp(base,low,high);
    const std::array<int,8> key{base,rank,level,low,high,amount.creature,amount.resource,amount.quantity};
    auto it=field.amounts.find(key);
    if (it!=field.amounts.end()) return it->second;

    const Rules::TermView view{base,rank,level,amount};
    std::vector<Rules::Term> terms;
    for (int index : field.terms)
        if (const auto term=session.evaluate(session.bindings[index],view))
            terms.push_back(*term);
    const int value=Rules::resolve(base,low,high,terms);
    // Keep an unbounded sequence of different combat estimates from
    // retaining an unbounded amount of memory for the life of a map.
    if (field.amounts.size()>=128) field.amounts.clear();
    field.amounts.emplace(key,value);
    return value;
}

void development(Book&);

void Book::link()
{
    for (const auto& [id, name] : data.requiredUnits)
        Rules::require(data.roster.count(id), "disabled creature " + name);
    development(*this);
    // Highest priority first. Ties follow stable feature identity and
    // declaration order, independent of how the user sorted a profile.
    for (auto& entries:services)
        std::stable_sort(entries.begin(),entries.end(),
            [](const Computation& a,const Computation& b){ return a.order>b.order; });
}
}
