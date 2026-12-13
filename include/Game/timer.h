// timer.h - E:\gamedcs\timer.h
// Dreamcast CodeView LF_FIELDLIST 0x4e15 proves the complete 16-byte layout:
// three unsigned dwords at +0/+4/+8, then running/enabled bytes at +12/+13.
// The method bodies follow timer.h lines 39/49/60 and are kept visible so
// retail /O2 can eliminate state that a particular timer never observes.
#ifndef HOMM3_TIMER_H
#define HOMM3_TIMER_H

#include "va.h"

class CTimer
{
public:
    void start();
    void stop();
    const int elapsed() const;
    // IsRunning, disable and display: declared in Dreamcast's CTimer record
    // (types 0x4e11, 0x4471, 0x4e13) without a body; nothing calls them.
    const bool IsRunning() const;
    // Dreamcast timer.h:33; used by oldmain's debug-only startup arm
    // (GlobalTimer+13).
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

// The elapsed milliseconds: the running span, else the last stopped one.
// Only SaveGame's debug trace reads it (SoD 3.1 /Od 0x542d40, emitted
// behind SaveGame, its first user). Dreamcast's CTimer record declares
// elapsed (type 0x4e10, returning const int) and emits no body; the body
// stands behind the class with start and stop.
// @dc-declaration-only: 0x4e10
inline const int CTimer::elapsed() const
{
    if (_IsRunning && enabled)
        return timeGetTime() - startTime;
    return elapsedTime;
}

extern CTimer GlobalTimer;

#endif  // HOMM3_TIMER_H
