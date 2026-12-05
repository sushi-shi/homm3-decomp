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

    // Dreamcast timer.h:33; used by oldmain's debug-only startup arm
    // (GlobalTimer+13).
    DC_ADDRESS(0x0e70a0, 0xc)
    LOC(33, 1)
    void enable()
    {
        enabled = 1;
    }

    DC_ADDRESS(0x0bd428, 0x34)
    LOC(39, 1)
    CTimer(unsigned char _enabled)
        : startTime(0), stopTime(0), elapsedTime(0),
          _IsRunning(0), enabled(_enabled)
    {
    }

    DC_ADDRESS(0x0bd45c, 0x38)
    LOC(49, 9)
    void start()
    {
        if (enabled) {
            startTime = timeGetTime();
            _IsRunning = 1;
        }
    }

    DC_ADDRESS(0x0bd494, 0x68)
    LOC(60, 14)
    void stop()
    {
        if (_IsRunning && enabled) {
            stopTime = timeGetTime();
            _IsRunning = 0;
            if (stopTime > startTime)
                elapsedTime = stopTime - startTime;
            else
                elapsedTime = 0;
        }
    }

private:
    unsigned long startTime;
    unsigned long stopTime;
    unsigned long elapsedTime;
    unsigned char _IsRunning;
    unsigned char enabled;
};
SIZE(CTimer, 16);

extern CTimer GlobalTimer;

#endif  // HOMM3_TIMER_H
