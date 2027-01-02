// stop accumulates completed intervals. While the timer runs, elapsed
// reports just the interval since start.
#ifndef HOMM3_TIMER_H
#define HOMM3_TIMER_H

#include "Platform/Utf8.h"
#include "fixed_ints.h"
#include "Platform/Clock.h"

class CTimer
{
public:
    void start();
    void stop();
    const i32 elapsed() const;
    const bool IsRunning() const;
    // oldmain enables the timer for debug startup.
    void enable()
    {
        enabled = true;
    }
    void disable();
    void display(void*, utf8::View) const;

    CTimer(bool _enabled)
        : startTime(0), stopTime(0), elapsedTime(0),
          _IsRunning(false), enabled(_enabled)
    {
    }

private:
    u32 startTime;
    u32 stopTime;
    u32 elapsedTime;
    bool _IsRunning;
    bool enabled;
};

inline void CTimer::start()
{
    if (enabled) {
        startTime = platform::milliseconds();
        _IsRunning = true;
    }
}

inline void CTimer::stop()
{
    if (_IsRunning && enabled) {
        stopTime = platform::milliseconds();
        _IsRunning = false;
        if (stopTime > startTime)
            elapsedTime = stopTime - startTime;
        else
            elapsedTime = 0;
    }
}

// The save-game debug trace reads this value.
inline const i32 CTimer::elapsed() const
{
    if (_IsRunning && enabled)
        return platform::milliseconds() - startTime;
    return elapsedTime;
}

extern CTimer GlobalTimer;

#endif
