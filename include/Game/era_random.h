#ifndef HOMM3_ERA_RANDOM_H
#define HOMM3_ERA_RANDOM_H

#include "fixed_ints.h"
#include "Platform/PlatformTypes.h"

namespace Era {
// ERA 2.306, FastRand (era.dll+5139C, +5173C and +51774). The four
// 32-bit words and the shifts in the seed expansion matter. The game
// and VR:T use separate instances. The latter is never reseeded by ERM.
class RandomStream {
public:
    explicit RandomStream(unsigned value) { seed(value); }

    void seed(unsigned value)
    {
        for (int i = 0; i < 4; ++i) {
            value += 0x9E3779B9u;
            unsigned x = value;
            x = (x ^ (x >> 15)) * 0x85EBCA6Bu;
            x = (x ^ (x >> 13)) * 0xC2B2AE35u;
            m_state[i] = x ^ (x >> 16);
        }
    }

    unsigned next()
    {
        unsigned result = rotate(m_state[1] * 5u, 7) * 9u;
        unsigned shifted = m_state[1] << 9;
        m_state[2] ^= m_state[0];
        m_state[3] ^= m_state[1];
        m_state[1] ^= m_state[2];
        m_state[0] ^= m_state[3];
        m_state[2] ^= shifted;
        m_state[3] = rotate(m_state[3], 11);
        return result;
    }

    // FastRand.RandomRange (+51CDC). Reject the incomplete last
    // bucket with the original limit of 100 attempts. A zero width
    // denotes all 2^32 signed values, in the order of the raw words.
    int between(int low, int high)
    {
        if (high <= low)
            return low;
        const unsigned width = unsigned(high) - unsigned(low) + 1u;
        unsigned roll = next();
        if (!width)
            return int(roll);
        const unsigned last = ~0u - ((0u - width) % width);
        for (int attempt = 1; roll > last && attempt < 100; ++attempt)
            roll = next();
        return int(unsigned(low) + roll % width);
    }

private:
    static unsigned rotate(unsigned x, int n) { return (x << n) | (x >> (32 - n)); }
    unsigned m_state[4];
};

// The engine draws directly while it generates a map (rmg_random.h),
// before the scenario has opened its script runtime.
void PLATFORM_CALL seedMap(u32 seed);
i32 PLATFORM_CALL mapRoll();

// Tweaks.Hook_PlaceBattleObstacles swaps in the C generator, reseeds
// it, discards one roll and restores the previous stream on every exit.
class ObstacleRolls {
public:
    ObstacleRolls();
    ~ObstacleRolls();
    static bool active() { return s_depth != 0; }
private:
    ObstacleRolls(const ObstacleRolls&);
    ObstacleRolls& operator=(const ObstacleRolls&);
    static unsigned s_depth;
};
}

#endif
