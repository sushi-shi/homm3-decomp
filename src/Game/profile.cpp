#include "includes.h"
#include "profile.h"
#include "struct.h"

#include <algorithm>
#include <vector>

// Complete constructs this vector at 0x52bda0, between philai and
// puzzlewindow. SoD has the same vector at 0x82b0f8. Its users and the HD
// symbols identify the element type. The file and global names are inferred.
DATA(0x0069ccd8) static std::vector<type_profile_marker*> g_profileMarkers;

// Dead in retail (never called; SoD 3.1 /Od 0x5ee340, unconfirmed in Complete):
OD_ADDRESS(0x5ee340, 0x71)
type_profile_marker::type_profile_marker(const char* label)
{
    m_label = label;
    m_hits = 0;
    m_elapsed = 0;
}

// Dead in retail (never called; SoD 3.1 /Od 0x5ee3d0, unconfirmed in Complete):
// Register a marker only on its first completed timing interval.
OD_ADDRESS(0x5ee3d0, 0x50)
void type_profile_marker::update(long elapsed)
{
    if (m_hits == 0)
        g_profileMarkers.push_back(this);
    ++m_hits;
    m_elapsed += elapsed;
}

// Dead in retail (never called; SoD 3.1 /Od 0x5ee440, unconfirmed in Complete):
OD_ADDRESS(0x5ee440, 0x3b)
type_profile_timer::type_profile_timer(type_profile_marker& marker, bool startNow)
    : m_marker(marker), m_running(false)
{
    if (startNow)
        start();
}

// Dead in retail (never called; SoD 3.1 /Od 0x5ee490, unconfirmed in Complete):
OD_ADDRESS(0x5ee490, 0x1b)
type_profile_timer::~type_profile_timer()
{
    stop();
}

// Dead in retail (never called; SoD 3.1 /Od 0x5ee4c0, unconfirmed in Complete):
OD_ADDRESS(0x5ee4c0, 0x33)
void type_profile_timer::start()
{
    if (m_running)
        return;
    m_running = true;
    m_start = GameTime::Get();
}

// Dead in retail (never called; SoD 3.1 /Od 0x5ee500, unconfirmed in Complete):
OD_ADDRESS(0x5ee500, 0x42)
void type_profile_timer::stop()
{
    if (!m_running)
        return;
    m_running = false;
    m_marker.update(GameTime::ElapsedSince(m_start));
}

// Chinese SoD 0x5ef1b0 compares the accumulated times in descending order.
// The class spelling fits all eight sort-template jump positions, and
// the non-const call operator fits its own position (1195 in 1194..1202).
class type_compare_profiles {
public:
    bool operator()(const type_profile_marker* left, const type_profile_marker* right)
    {
        return left->get_time_total() > right->get_time_total();
    }
};

// Dead in retail (debug build only; SoD 3.1 /Od 0x5ee560, unconfirmed in Complete):
// The HD release returns immediately (Thumb 0x1b34e8).
OD_ADDRESS(0x5ee560, 0xa4)
void dump_profile_markers()
{
#ifdef _DEBUG
    std::sort(g_profileMarkers.begin(), g_profileMarkers.end(), type_compare_profiles());
    for (unsigned int i = 0; i < g_profileMarkers.size(); ++i)
        debugTrace("%7i msec, %5i hits: %s", g_profileMarkers[i]->get_time_total(),
            g_profileMarkers[i]->get_hits(), g_profileMarkers[i]->get_label());
#endif
}
