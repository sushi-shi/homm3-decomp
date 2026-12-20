#include "includes.h"
#include "profile.h"
#include "struct.h"

#include <algorithm>
#include <vector>

// Only markers with at least one completed interval appear in the report.
static std::vector<type_profile_marker*> g_profileMarkers;

// Never called.
type_profile_marker::type_profile_marker(const char* label)
{
    m_label = label;
    m_hits = 0;
    m_elapsed = 0;
}

// Never called.
// Register a marker only on its first completed timing interval.
void type_profile_marker::update(long elapsed)
{
    if (m_hits == 0)
        g_profileMarkers.push_back(this);
    ++m_hits;
    m_elapsed += elapsed;
}

// Never called.
type_profile_timer::type_profile_timer(type_profile_marker& marker, bool startNow)
    : m_marker(marker), m_running(false)
{
    if (startNow)
        start();
}

// Never called.
type_profile_timer::~type_profile_timer()
{
    stop();
}

// Never called.
void type_profile_timer::start()
{
    if (m_running)
        return;
    m_running = true;
    m_start = GameTime::Get();
}

// Never called.
void type_profile_timer::stop()
{
    if (!m_running)
        return;
    m_running = false;
    m_marker.update(GameTime::ElapsedSince(m_start));
}

// Report the largest accumulated times first.
class type_compare_profiles {
public:
    bool operator()(const type_profile_marker* left, const type_profile_marker* right)
    {
        return left->get_time_total() > right->get_time_total();
    }
};

// Debug only.
// Print each marker's total time, hit count and label.
void dump_profile_markers()
{
#ifdef _DEBUG
    std::sort(g_profileMarkers.begin(), g_profileMarkers.end(), type_compare_profiles());
    for (unsigned int i = 0; i < g_profileMarkers.size(); ++i)
        DebugOut("%7i msec, %5i hits: %s", g_profileMarkers[i]->get_time_total(),
            g_profileMarkers[i]->get_hits(), g_profileMarkers[i]->get_label());
#endif
}
