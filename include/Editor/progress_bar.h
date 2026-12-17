// The abstract progress sink driven by Complete's random-map generator
// (the game's type_map_creation_bar and the map editor's generation dialog
// derive from it).
// Retail constructor 0x530e20 stores vtable 0x6409c0, the step total at +4,
// and zero at +8. The vtable holds a scalar deleting destructor at 0x530e40,
// set_max_value at 0x530e80, and _purecall in the increment slot.
#ifndef HOMM3_PROGRESS_BAR_H
#define HOMM3_PROGRESS_BAR_H

#include "va.h"

class type_progress_bar {
public:
    int m_steps;
    int m_done;

    type_progress_bar(int totalSteps);
    virtual ~type_progress_bar();
    // SoD 3.1 0x5ff9e2 reads the total through 0x5ffa90 before
    // set_max_value.
    //
    // Evidence: get_max_value and set_max_value fit the SoD 3.1 jumps, the
    // setter in both the base and the game's creation bar.
    int get_max_value() const { return m_steps; }
    virtual void set_max_value(int totalSteps);
    virtual void increment(int amount) = 0;
};
SIZE(type_progress_bar, 0xc);

#endif  // HOMM3_PROGRESS_BAR_H
