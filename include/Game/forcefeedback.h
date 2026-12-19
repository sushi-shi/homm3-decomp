#ifndef HOMM3_FORCEFEEDBACK_H
#define HOMM3_FORCEFEEDBACK_H

#include <memory>
#include <stdexcept>
#include <string>
#include "platform.h"

namespace force_feedback {

bool initialize(HINSTANCE instance, HWND hwnd);
void on_window_moved();
bool start_effect(const char* effectName, int count);

// The adventure window owns this handle and catches its creation failure.
//
// Evidence: the handler at 0x647df0 names the nested exception at
// 0x65f2b0. The Chinese jumps to the deleting destructor in Open's unit
// and to both layers of the interface place t_impl inside t_enclosure.
class t_enclosure {
public:
    // Report failure with an empty message.
    //
    // Evidence: The type table at 0x64ce08 gives the exception and its
    // runtime_error base the same size. The throw at 0x4b6b8c passes
    // an empty string.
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
