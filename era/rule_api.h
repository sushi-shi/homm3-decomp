#ifndef ERA_RULE_API_H
#define ERA_RULE_API_H

// Private game/DLL boundary. Nothing of it is visible to an author. The game
// opens a session for the menu and one for a scenario, and everything that a
// rule reads or changes goes through NativeGame in bridge.h.
#ifndef _WIN32
#ifndef __cdecl
#define __cdecl
#endif
#endif

#pragma pack(push, 4)
namespace Era {
struct Error;
struct NativeGame;
namespace Rules {
// No allocations, callbacks or exception objects cross the compiler boundary.
struct Api {
    void* session;
    void (__cdecl *close)(void*);
    int (__cdecl *setting)(void*, const char*);
    // Two words that differ for another pack and for other features.
    void (__cdecl *mark)(void*, unsigned*);
    const NativeGame* game;
};
typedef int (__cdecl *OpenRules)(unsigned schema, unsigned size, const char* pack, const char* profile,
                                 unsigned length, Api* api, Error* error);
}
}
#pragma pack(pop)
#endif
