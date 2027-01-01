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
bool provider(Event event, const char* role, Listener& who);
void rejectRequest(const Listener& who, const char* reason);
typedef int (__cdecl *Emit)(void* runtime, int event, const void* input, unsigned inputSize,
                           void* result, unsigned resultSize, Error* error);
#pragma pack(push, 4)
// A scenario borrows these immutable rows from its own session until teardown.
struct UnitRow {
    char key[33], name[40], plural[40], ability[512];
    int faction, tier, attack, defense, low, high, health, speed, shots, casts;
    int fight, value, growth, horde, bandLow, bandHigh, cost[7];
    unsigned flags;
    char battle[16], adventure[16], missile[16], sound[5], portrait[16], smallPortrait[16];
    int fidgetMs, walkMs, attackMs, flightPixels, offset[6], angleTenths[12], countOffset, climax;
};
struct UnitAppearance {
    char battle[16], portrait[16], smallPortrait[16];
};
struct WanderingPool {
    bool replace;
    int count, units[creatureCapacity];
    bool generate[creatureCapacity];
};
// A new site needs a map picture and an entrance. Rows run from
// top to bottom and end at the lower right corner of the sprite.
struct SiteShape {
    int id, width, height;
    char sprite[16], cells[6][9];
    // Optional entry in the draw of treasures for random maps.
    int value, weight, mapLimit, zoneLimit, terrains;
};
struct Landmark {
    SiteShape site;
    char name[80];
};
// Buildings in painting order on an 800 by 374 town panorama.
struct TownLayer {
    int building, x, y;
    char sprite[16], outline[16], hotspot[16];
};
struct TownPanorama {
    char background[16];
    int count;
    TownLayer layers[44];
};
#pragma pack(pop)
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
    const UnitRow* (__cdecl *unit)(void*, int id);
    const UnitAppearance* (__cdecl *appearance)(void*, int id);
    const WanderingPool* (__cdecl *wanderers)(void*);
    const TownPanorama* (__cdecl *townScreen)(void*, int faction);
    const SiteShape* (__cdecl *bankSite)(void*, unsigned index);
    const Landmark* (__cdecl *landmark)(void*, unsigned index);
};
}
#endif
