#ifndef HOMM3_ERA_PLUGIN_RANDOM_H
#define HOMM3_ERA_PLUGIN_RANDOM_H

namespace Era {
// Each plugin links its own copy of the Microsoft C library. The main
// thread starts at one, independent of both the game and the other DLLs.
// RMG_CustomizeObjectProperties 0x1004F530, 0x1004E1E7.
// Objects_CreatureBanksExtender 0x10013DB3, 0x10012A26.
class PluginRandom {
    enum { Highest = 32767 };

public:
    explicit PluginRandom(unsigned value = 1) : m_seed(value) {}

    void seed(unsigned value) { m_seed = value; }
    int next()
    {
        m_seed = m_seed * 214013u + 2531011u;
        return (m_seed >> 16) & Highest;
    }

    // The battle generators take a remainder (game bug fixes extended.dll,
    // 0x10005EF0, 0x10005FD0 and 0x10006ED0). Equal bounds leave the seed alone.
    int between(int low, int high)
    {
        if (high <= low)
            return low;
        const unsigned span = unsigned(high) - unsigned(low);
        const int roll = next();
        return low + (span < Highest ? roll % (int(span) + 1) : roll);
    }

    // Both spell draws divide the range into count equal buckets and
    // retry the short tail, even for the last spell in a shuffle.
    int choose(int count)
    {
        const int width = (Highest + 1) / count;
        int roll;
        do {
            roll = next();
        } while (roll >= count * width);
        return roll / width;
    }

private:
    unsigned m_seed;
};
}

#endif
