#pragma once

#include "internal.h"

struct lua_State;

namespace Era::Rules {
// Reuse immutable bytecode and SDK tables. Requests and their temporary
// handles exist only for the duration of a call into this session.
struct EventFrame {
    const Session& session;
    const Handler* handler = nullptr;
    const void* input = nullptr;
    void* draft = nullptr;
    bool executing = false;
    // A hint or an estimate. It may read the game and must not change it.
    bool preview = false;
};

// The innermost handler. A handler that opens a dialog or starts a battle
// stays on the stack while the game calls other handlers.
const EventFrame& runningFrame(lua_State* L);
// The tables of `G.keep`: references of the running machine by name.
std::map<Text, int>& keptTables(lua_State* L);
void openWorld(lua_State* L);
void importWorld(lua_State* L);
void pushHandle(lua_State* L, int kind, int id);

void openEvents(lua_State* L);
void importContext(lua_State* L, EventFrame& frame);
void importMessages(lua_State* L, const Native::Messages& messages);
void importCatalog(lua_State* L, const Catalog& catalog);
void invokeHandler(lua_State* L, EventFrame& frame);
void runEvent(const Session& session, const Handler& handler, const void* input, void* draft);
}
