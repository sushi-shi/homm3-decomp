#ifndef ERA_BRIDGE_H
#define ERA_BRIDGE_H
#include "era_events.h"

#ifndef _WIN32
#define __cdecl
#endif

namespace Era {
// One gate carries every read and command of a running script. The record
// and its members are in era_world.h, see era/world.py.
namespace World {
struct Call;
typedef int (__cdecl *Gate)(Call*);
}
// The DLL owns the runtime. No STL types, allocators, exceptions or Luau
// objects cross the compiler boundary. The game owns all event buffers.
struct Error { char text[512]; };
typedef void (__cdecl *Log)(const char* message);
typedef int (__cdecl *Draw)(int low, int high);
enum Thing { thingUnit, thingUnits, thingArtifact, thingSpell, thingSkill, thingKinds };
typedef const char* (__cdecl *Name)(int kind, int id);
typedef int (__cdecl *Handles)(void* runtime, int event);
// Names are borrowed from the runtime. Copy the name before entering any
// game code that can replace the active scene.
typedef const char* (__cdecl *ListenerAt)(void* runtime, int event, unsigned index, int* priority);
typedef int (__cdecl *EmitOne)(void* runtime, int event, unsigned index, const void* input,
                              unsigned inputSize, void* result, unsigned resultSize, Error* error);

// The game owns a cursor for as long as it needs to resolve this proposal.
// No VM frame remains live across a prompt, purchase or nested battle.
struct Listener {
    Event event;
    unsigned index;
    int priority;
    char module[65];
    unsigned generation;
};
bool firstListener(Event event, Listener& who);
bool nextListener(Listener& who);
bool activeListener(const Listener& who);
bool subscribed(Event event, const char* module);
bool provides(const Listener& who, const char* role);
bool hasProvider(const char* role);
bool provider(Event event, const char* role, Listener& who);
void rejectRequest(const Listener& who, const char* reason);
typedef int (__cdecl *Emit)(void* runtime, int event, const void* input, unsigned inputSize,
                           void* result, unsigned resultSize, Error* error);
// The host enumerates listeners, then validates and commits each draft.
// Native dispatch and scripted rules share this ABI. The VM owns no game pointers.
struct NativeGame {
    Handles handles;
    ListenerAt service;
    Emit combine;
    EmitOne action;
    void (__cdecl *attach)(void*, Draw, Name, Log, World::Gate);
    const char* (__cdecl *selected)(void*, unsigned, const char** header);
    const char* (__cdecl *provider)(void*, const char* role);
    // The switches and limits that the enabled features define, one for
    // each World::Setting.
    void (__cdecl *settings)(void*, int* values);
    // The content that the enabled features define, by a path such as
    // "RMG.objectGeneration.16.value". A number or a text, "" for a group of
    // rows, NULL for nothing. The rows of a list are numbered from 0.
    const char* (__cdecl *content)(void*, const char* path);
    const char* (__cdecl *contentName)(void*, const char* path, unsigned index);
};
}
#endif
