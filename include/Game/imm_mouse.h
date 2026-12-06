// The Immersion API and globals live in forcefeedback.h. ForceFeedback.cpp
// owns both implementation classes and every body of this effect holder.
#ifndef HOMM3_IMM_MOUSE_H
#define HOMM3_IMM_MOUSE_H

#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include "platform.h"

#include "forcefeedback.h"

// The effect holder is the public eight-byte handle.
class TImmMouseEffect {
public:
    TImmMouseEffect(const RECT* rect, long wallStiffness,
                    unsigned long wallWidth, unsigned long wallSaturation,
                    bool innerWalls, bool outerWalls);
    ~TImmMouseEffect();
    bool start();
    void stop();

    std::auto_ptr<force_feedback::t_enclosure> m_impl;
};

#endif
