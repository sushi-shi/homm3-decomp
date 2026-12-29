#include "platform.h"
#include "abstractfile.h"
#include "era.h"
#include "bridge.h"
#include "era_rule_host.h"
#include <string.h>

namespace Era {
namespace Rules {

bool available(Source source)
{
    const Api* api = active();
    if (api)
        for (unsigned i = 0; i < api->triggerCount; ++i)
            if (api->triggers[i].source == source)
                return true;
    return false;
}

int measure(const char* feature, Metric stat, const Amount& amount, int base, int rank, int level, int low, int high)
{
    const Api* api = active();
    if (stat == Chance) {
        if (high > 10000) high = 10000;
        if (low < 0) low = 0;
    }
    if (!api)
        return base < low ? low : base > high ? high : base;
    Error error = {0};
    const int value = api->measure(api->session, feature, stat, base, rank, level, low, high, &amount, &error);
    if (*error.text)
        scriptFailed(error.text);
    return value;
}

bool writeState(TAbstractFile* out)
{
    const Api* api = active();
    if (!api)
        return false;
    Error error = {0};
    const int size = api->save(api->session, NULL, 0, &error);
    if (size <= 0 || size > MaxSave) {
        report(error.text);
        return false;
    }
    std::vector<char> data(size);
    if (api->save(api->session, &data[0], size, &error) != size) {
        report(error.text);
        return false;
    }
    return out->write(&size, sizeof(size)) == sizeof(size) && out->write(&data[0], size) == unsigned(size);
}

bool readState(TAbstractFile* in)
{
    const Api* api = active();
    unsigned size;
    if (!api || in->read(&size, sizeof(size)) != sizeof(size) || !size || size > MaxSave)
        return false;
    std::vector<char> data(size);
    if (in->read(&data[0], size) != size)
        return false;
    Error error = {0};
    if (!api->load(api->session, &data[0], size, &error)) {
        report(error.text);
        return false;
    }
    return true;
}

Decision::Decision() : m_generation(generation()), m_discard(NULL)
{
    memset(&m_quote, 0, sizeof(m_quote));
}

Decision::~Decision()
{
    if (m_discard) {
        m_discard(&m_quote);
        releaseRuntime();
    }
}

bool Decision::current() const
{
    return active() && m_generation == generation();
}

bool Decision::prepare(const std::vector<Call>& calls, int low, int high)
{
    if (!current() || m_discard || calls.empty())
        return false;
    const Api* api = active();
    const Batch batch = { &calls[0], calls.size(), low, high };
    Error error = {0};
    if (!api->prepare(api->session, &batch, &m_quote, &error)) {
        if (error.text[0])
            scriptFailed(error.text);
        return false;
    }
    m_discard = api->discard;
    retainRuntime();
    return true;
}

bool Decision::project(unsigned branch, const std::vector<Call>& calls, int low, int high, int& value) const
{
    if (!current() || !m_discard || calls.empty())
        return false;
    const Api* api = active();
    const Batch batch = { &calls[0], calls.size(), low, high };
    Error error = {0};
    const int ok = api->project(api->session, &m_quote, branch, &batch, &value, &error);
    if (error.text[0])
        scriptFailed(error.text);
    return ok != 0;
}

const Branch* Decision::accept(const std::vector<Call>& calls, int low, int high)
{
    if (!current() || !m_discard || calls.empty())
        return NULL;
    const Api* api = active();
    const Batch batch = { &calls[0], calls.size(), low, high };
    Error error = {0};
    const int selected = api->accept(api->session, &batch, &m_quote, &error);
    if (error.text[0])
        scriptFailed(error.text);
    return unsigned(selected) < m_quote.count ? m_quote.branches + selected : NULL;
}
}
}
