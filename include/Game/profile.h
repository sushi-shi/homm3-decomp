#ifndef HOMM3_PROFILE_H
#define HOMM3_PROFILE_H

#include <string>

// The HD symbols name both classes and their out-of-line methods.
// SoD 0x5ee560 prints accumulated milliseconds, hit count and label.
// The accessor names are inferred from the calls and jump table;
// get_time_total fits it.
class type_profile_marker {
public:
    type_profile_marker(const char* label);
    void update(long elapsed);

    const char* get_label() const { return m_label.c_str(); }
    long get_hits() const { return m_hits; }
    long get_time_total() const { return m_elapsed; }

private:
    std::string m_label;
    long m_hits;
    long m_elapsed;
};

class type_profile_timer {
public:
    type_profile_timer(type_profile_marker& marker, bool startNow);
    ~type_profile_timer();
    void start();
    void stop();

private:
    type_profile_marker& m_marker;
    unsigned long m_start;
    bool m_running;
};

void dump_profile_markers();

#endif /* HOMM3_PROFILE_H */
