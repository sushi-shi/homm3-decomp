#ifndef HOMM3_PROFILE_H
#define HOMM3_PROFILE_H

#include <string>

#include "fixed_ints.h"

// Timers accumulate elapsed milliseconds and hit counts in a named marker.
class type_profile_marker {
public:
    type_profile_marker(const char* label);
    void update(i32 elapsed);

    const char* get_label() const { return m_label.c_str(); }
    i32 get_hits() const { return m_hits; }
    i32 get_time_total() const { return m_elapsed; }

private:
    std::string m_label;
    i32 m_hits;
    i32 m_elapsed;
};

class type_profile_timer {
public:
    type_profile_timer(type_profile_marker& marker, bool startNow);
    ~type_profile_timer();
    void start();
    void stop();

private:
    type_profile_marker& m_marker;
    u32 m_start;
    bool m_running;
};

void dump_profile_markers();

#endif
