#ifndef ERA_AI_PROFILE_H
#define ERA_AI_PROFILE_H

// A map owns its choice of aid and the two calendar dates. The low
// three bits are also the only bits the automatic promotion may change.
namespace Era {
namespace Rivals {
enum Option {
    Tier = 7, Recovery = 8, Opening = 16, Lessons = 32, RestrictDoor = 64
};

inline int schedule(int level, int flags, int payday, int rise)
{
    return level | flags | (payday << 8) | (rise << 18);
}
inline int level(int plan) { return plan < 0 || (plan & Tier) > 5 ? 0 : plan & Tier; }
inline int payday(int plan) { return plan < 0 ? 1 : (plan >> 8) & 1023; }
inline int rise(int plan) { return plan < 0 ? 0 : (plan >> 18) & 1023; }

struct Allowance {
    const char* name;
    int gold, supplies;
    int opening, dwelling[3], attack;
};

inline const Allowance& allowance(int n)
{
    static const Allowance rows[] = {
        {"None",       0,0, 0,{  0, 0, 0}, 0},
        {"Easy",    2000,1,30,{ 45,35,26}, 8},
        {"Normal",  3000,2,40,{ 60,40,30}, 9},
        {"Hard",    4000,3,60,{ 80,50,35},10},
        {"Extreme", 5000,5,70,{ 90,60,40},14},
        {"Insane",  7000,6,90,{120,100,50},18}
    };
    return rows[n >= 1 && n <= 5 ? n : 0];
}

// The selected row is independent of the four custom values, including zero.
enum TrainingChoice { MapRates, NoDrill, NormalDrill, DoubleDrill, TripleDrill,
                      QuadrupleDrill, QuintupleDrill, CustomRates };
}
}
#endif
