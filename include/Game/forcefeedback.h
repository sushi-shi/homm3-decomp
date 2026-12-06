#ifndef HOMM3_FORCEFEEDBACK_H
#define HOMM3_FORCEFEEDBACK_H

#include <IFC.h>
#include <memory>
#include <stdexcept>
#include <string>
#include "platform.h"

// The class is declared here, not in ForceFeedback.cpp alone: the adventure
// map window's Open catches `const t_enclosure::t_create_failure&`, so the
// nested exception class was visible to it.
namespace force_feedback {
// One tracked enclosure.
class t_enclosure {
public:
    // `.?AVt_create_failure@t_enclosure@force_feedback@@`, a 28-byte
    // runtime_error with no members of its own.
    class t_create_failure : public std::runtime_error {
    public:
        t_create_failure() : std::runtime_error(std::string()) {}
    };

    t_enclosure(const RECT* rect, long wallStiffness, unsigned long wallWidth,
                unsigned long wallSaturation, bool innerWalls,
                bool outerWalls);
    ~t_enclosure();

    std::auto_ptr<CImmEnclosure> m_enclosure;
};
}  // namespace force_feedback

bool playImmEffect(const char* effectName, int count);

#endif
