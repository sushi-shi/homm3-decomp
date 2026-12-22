// Temporary: the DirectSound buffer that soundmgr.cpp silences through
// Miles' driver record. The shim's Miles driver has none.
#ifndef HOMM3_PLATFORM_WIN32SHIM_DSOUND_H
#define HOMM3_PLATFORM_WIN32SHIM_DSOUND_H

#include <windows.h>

struct IDirectSoundBuffer {
    virtual HRESULT SetVolume(LONG volume) = 0;

protected:
    ~IDirectSoundBuffer() {}
};
typedef IDirectSoundBuffer* LPDIRECTSOUNDBUFFER;

#endif
