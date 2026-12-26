#ifndef HOMM3_FORCEFEEDBACK_H
#define HOMM3_FORCEFEEDBACK_H

#include <stdexcept>
#include <string>
#include "fixed_ints.h"
#include "Platform/ForceFeedback.h"

namespace force_feedback {
void initialize(platform::ProgramHandle instance, platform::WindowHandle hwnd);
bool start_effect(const char* effectName, i32 count);

// The adventure window owns this handle and catches its creation failure.
class t_enclosure {
public:
    // Report failure with an empty message.
    class t_create_failure : public std::runtime_error {
    public:
        t_create_failure() : std::runtime_error(std::string()) {}
    };

    t_enclosure(const RECT& rect, i32 wallStiffness, u32 wallWidth,
                u32 wallSaturation, bool innerWalls, bool outerWalls);
    ~t_enclosure();
    bool start();
    void stop();

private:
    t_enclosure(const t_enclosure&);
    t_enclosure& operator=(const t_enclosure&);

    platform::Enclosure m_enclosure;
};
}  // namespace force_feedback

#endif
