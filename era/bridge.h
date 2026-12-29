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
// The same profile syntax, read from a save without touching the launcher's files.
typedef void* (__cdecl *OpenSaved)(unsigned schema, const char* pack, const char* data,
                                   unsigned size, Log log, Error* error);
typedef void (__cdecl *Close)(void* runtime);
// Source of random numbers for api.draw, inclusive at both ends. A handler
// draws where the original script drew, with the same range.
// api.drawApart falls back to this source when there is no separate one.
typedef int (__cdecl *Draw)(int low, int high);
typedef void (__cdecl *Draws)(void* runtime, Draw draw);
// The game's name of a thing for api.name, "" for a number without one.
enum Thing { thingUnit, thingUnits, thingArtifact, thingSpell, thingSkill, thingKinds };
typedef const char* (__cdecl *Name)(int kind, int id);
typedef void (__cdecl *Names)(void* runtime, Name name);
// Turns a picture inside a line of text into the characters that stand for it.
typedef void (__cdecl *LinePicture)(const char* file, int group, int frame, const char* style, char* out,
                                    unsigned size);
typedef void (__cdecl *LinePictures)(void* runtime, LinePicture picture);
// A text by its name in the language of the player, NULL if that has none.
typedef const char* (__cdecl *Translation)(const char* name);
typedef void (__cdecl *Translations)(void* runtime, Translation translation);
// V2 optionally looks in the shared Lang folder after the selected language.
typedef void (__cdecl *TranslationsV2)(void* runtime, Translation selected, Translation withCommon);
// The setting of a module, -1 for one that does not run, and a new one from a
// window of the game.
typedef int (__cdecl *ReadSetting)(void* runtime, const char* module);
typedef void (__cdecl *ChangeSetting)(void* runtime, const char* module, int value);
// Optional event coverage. The callback remains valid until disabled or closed.
typedef void (__cdecl *Trace)(void* runtime, Log log);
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
void rejectRequest(const Listener& who, const char* reason);
// Receives every failure of an event as "module onEvent: error". It stays valid until the runtime closes.
typedef void (__cdecl *Failures)(void* runtime, Log failed);
// Aggregate events accumulate only complete, validated results in listener
// order. Failures report the first error here and all errors via Failures.
// An empty aggregate succeeds. An event with only failing listeners fails.
// Action events require EmitOne and a fresh snapshot for each listener.
typedef int (__cdecl *Emit)(void* runtime, int event, const void* input, unsigned inputSize,
                           void* result, unsigned resultSize, Error* error);
// Private seam between the VC6 game and the compiled C++17 game systems.
// Pure Luau rules never see these records, function pointers or the RNG.
struct NativeGame {
    Handles handles;
    ListenerAt service;
    Emit combine;
    EmitOne action;
    void (__cdecl *attach)(void*, Draw, Name, Log);
    const char* (__cdecl *selected)(void*, unsigned);
};
}
#endif
