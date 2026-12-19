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
    // Dreamcast declares IsRunning, disable and display without bodies.
    const bool IsRunning() const;
    // oldmain enables the timer for debug startup.
    DC_ADDRESS(0x0e70a0, 0xc)
    DC_LOC(33, 1)
    void enable()
    {
        enabled = true;
    }
    void disable();
    void display(void*, const char*) const;

    DC_ADDRESS(0x0bd428, 0x34)
    DC_LOC(39, 1)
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
SIZE(CTimer, 16);

DC_ADDRESS(0x0bd45c, 0x38)
DC_LOC(49, 9)
inline void CTimer::start()
{
    if (enabled) {
        startTime = timeGetTime();
        _IsRunning = true;
    }
}

DC_ADDRESS(0x0bd494, 0x68)
DC_LOC(60, 14)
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

// The save-game debug trace reads this value. Chinese SoD 3.1 emits
// the helper after SaveGame at 0x542d40.
// @dc-declaration-only: 0x4e10
inline const int CTimer::elapsed() const
{
    if (_IsRunning && enabled)
        return timeGetTime() - startTime;
    return elapsedTime;
}

extern CTimer GlobalTimer;

#endif  // HOMM3_TIMER_H
