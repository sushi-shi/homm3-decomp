// stop accumulates completed intervals. While the timer runs, elapsed
// reports just the interval since start.
#ifndef HOMM3_TIMER_H
#define HOMM3_TIMER_H

#include "va.h"

class CTimer
{
public:
    void start();
    void stop();
    const int elapsed() const;
    const bool IsRunning() const;
    // oldmain enables the timer for debug startup.
    void enable()
    {
        enabled = true;
    }
    void disable();
    void display(void*, const char*) const;

    CTimer(bool _enabled)
        : startTime(0), stopTime(0), elapsedTime(0),
          _IsRunning(false), enabled(_enabled)
    {
    }

private:
    unsigned int startTime;
    unsigned int stopTime;
    unsigned int elapsedTime;
    bool _IsRunning;
    bool enabled;
};

inline void CTimer::start()
{
    if (enabled) {
        startTime = timeGetTime();
        _IsRunning = true;
    }
}

inline void CTimer::stop()
{
    if (_IsRunning && enabled) {
        stopTime = timeGetTime();
        _IsRunning = false;
        if (stopTime > startTime)
            elapsedTime = stopTime - startTime;
        else
            elapsedTime = 0;
    }
}

// The save-game debug trace reads this value.
inline const int CTimer::elapsed() const
{
    if (_IsRunning && enabled)
        return timeGetTime() - startTime;
    return elapsedTime;
}

extern CTimer GlobalTimer;

#endif
