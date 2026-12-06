#ifndef HOMM3_TIMER_H
#define HOMM3_TIMER_H

class CTimer
{
public:
    void start();
    void stop();

    // Used by oldmain's debug-only startup arm (GlobalTimer+13).
    void enable()
    {
        enabled = true;
    }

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

extern CTimer GlobalTimer;

#endif
