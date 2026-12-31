#ifndef ERA_RULE_API_H
#define ERA_RULE_API_H

// The boundary between the game and the runtime of the rules, which are linked
// into one program. Nothing of it is visible to an author. The game opens a
// session for the menu and one for a scenario, and everything that a rule
// reads or changes goes through NativeGame in bridge.h.

namespace Era {
struct Error;
struct NativeGame;
namespace Rules {
// No allocations, callbacks or exception objects cross this boundary.
struct Api {
    void* session;
    void (*close)(void*);
    int (*setting)(void*, const char*);
    // Two words that differ for another pack and for other features.
    void (*mark)(void*, unsigned*);
    const NativeGame* game;
};
// Opens a pack, a file of the system's, with the features that a profile lists.
// 0 if it cannot, with the reason in error.
int openRules(unsigned schema, unsigned size, const char* pack, const char* profile,
              unsigned length, Api* api, Error* error);
}
}
#endif
