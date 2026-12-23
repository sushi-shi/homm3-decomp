// The lobby and the editor supply a progress bar for map generation.
#ifndef HOMM3_PROGRESS_BAR_H
#define HOMM3_PROGRESS_BAR_H

#include "fixed_ints.h"

class type_progress_bar {
public:
    i32 m_steps;
    i32 m_done;

    type_progress_bar(i32 totalSteps);
    virtual ~type_progress_bar();
    i32 get_max_value() const { return m_steps; }
    virtual void set_max_value(i32 totalSteps);
    virtual void increment(i32 amount) = 0;
};

#endif
