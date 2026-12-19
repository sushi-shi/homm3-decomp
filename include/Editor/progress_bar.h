// The lobby and the editor supply a progress bar for map generation.
//
// The vtable at 0x6409c0 contains the deleting destructor, set_max_value
// and a pure virtual increment.
#ifndef HOMM3_PROGRESS_BAR_H
#define HOMM3_PROGRESS_BAR_H

#include "va.h"

class type_progress_bar {
public:
    int m_steps;
    int m_done;

    type_progress_bar(int totalSteps);
    virtual ~type_progress_bar();
    // SoD 3.1 at 0x5ff9e2 reads the old maximum before adding work.
    int get_max_value() const { return m_steps; }
    virtual void set_max_value(int totalSteps);
    virtual void increment(int amount) = 0;
};
SIZE(type_progress_bar, 0xc);

#endif  // HOMM3_PROGRESS_BAR_H
