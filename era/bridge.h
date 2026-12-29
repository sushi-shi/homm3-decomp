#ifndef ERA_BRIDGE_H
#define ERA_BRIDGE_H
#include "era_events.h"

#ifndef _WIN32
#define __cdecl
#endif

namespace Era {
// The DLL owns the runtime. No STL types, allocators, exceptions or Luau
// objects cross the compiler boundary. The game owns all event buffers.
struct Error { char text[512]; };
typedef void (__cdecl *Log)(const char* message);
typedef void* (__cdecl *Open)(unsigned schema, const char* pack, const char* profile,
                              Log log, Error* error);
typedef void (__cdecl *Close)(void* runtime);
// Optional event coverage. The callback remains valid until disabled or closed.
typedef void (__cdecl *Trace)(void* runtime, Log log);
typedef int (__cdecl *Handles)(void* runtime, int event);
typedef int (__cdecl *Emit)(void* runtime, int event, const void* input, unsigned inputSize,
                           void* result, unsigned resultSize, Error* error);
}
#endif
