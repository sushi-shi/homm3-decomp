#ifndef HOMM3_FORCEFEEDBACK_H
#define HOMM3_FORCEFEEDBACK_H

#include <memory>
#include <stdexcept>
#include <string>
#include "platform.h"
#include "Platform/Rect.h"
#include "Platform/Window.h"

namespace force_feedback {
bool initialize(platform::ProgramHandle instance, platform::WindowHandle hwnd);
void on_window_moved();
bool start_effect(const char* effectName, int count);

// The adventure window owns this handle and catches its creation failure.
class t_enclosure {
public:
    // Report failure with an empty message.
    class t_create_failure : public std::runtime_error {
    public:
        t_create_failure() : std::runtime_error(std::string()) {}
    };

    t_enclosure(const RECT& rect, long wallStiffness, unsigned long wallWidth,
                unsigned long wallSaturation, bool innerWalls, bool outerWalls);
    ~t_enclosure();
    RECT get_boundary() const;
    bool start();
    void stop();
    bool move(const RECT& rect);
    bool change_parameters(const RECT& rect, long wallStiffness,
                           unsigned long wallWidth, unsigned long wallSaturation,
                           bool innerWalls, bool outerWalls);

private:
    class t_impl;
    std::auto_ptr<t_impl> m_impl;
};
}  // namespace force_feedback

#endif
