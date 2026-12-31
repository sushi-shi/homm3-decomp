#ifndef ERA_BRIDGE_H
#define ERA_BRIDGE_H
#include "era_events.h"

namespace Era {
// One gate carries every read and command of a running script. The record
// and its members are in era_world.h, see era/world.py.
namespace World {
struct Call;
typedef int (*Gate)(Call*);
}
// The runtime (era/runtime) is a library of its own. No STL types, exceptions
// or Luau objects cross the boundary. The game owns all event buffers.
struct Error { char text[512]; };
typedef void (*Log)(const char* message);
typedef int (*Draw)(int low, int high);
enum Thing { thingUnit, thingUnits, thingArtifact, thingSpell, thingSkill, thingKinds };
typedef const char* (*Name)(int kind, int id);
typedef int (*Handles)(void* runtime, int event);
// Names are borrowed from the runtime. Copy the name before entering any
// game code that can replace the active scene.
typedef const char* (*ListenerAt)(void* runtime, int event, unsigned index, int* priority);
typedef int (*EmitOne)(void* runtime, int event, unsigned index, const void* input,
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
bool provider(Event event, const char* role, Listener& who);
void rejectRequest(const Listener& who, const char* reason);
typedef int (*Emit)(void* runtime, int event, const void* input, unsigned inputSize,
                           void* result, unsigned resultSize, Error* error);
// The host enumerates listeners, then validates and commits each draft.
// Native dispatch and scripted rules share this ABI. The VM owns no game pointers.
struct NativeGame {
    Handles handles;
    ListenerAt service;
    Emit combine;
    EmitOne action;
    void (*attach)(void*, Draw, Name, Log, World::Gate);
    const char* (*selected)(void*, unsigned, const char** header);
    const char* (*provider)(void*, const char* role);
    // The switches and limits that the enabled features define, one for
    // each World::Setting.
    void (*settings)(void*, int* values);
    // The content that the enabled features define, by a path such as
    // "RMG.objectGeneration.16.value". A number or a text, "" for a group of
    // rows, NULL for nothing. The rows of a list are numbered from 0.
    const char* (*content)(void*, const char* path);
    const char* (*contentName)(void*, const char* path, unsigned index);
};
}
#endif
