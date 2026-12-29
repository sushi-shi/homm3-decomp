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
};

void openEvents(lua_State* L);
void importContext(lua_State* L, EventFrame& frame);
void importMessages(lua_State* L, const Native::Messages& messages);
void importCatalog(lua_State* L, const Catalog& catalog);
void invokeHandler(lua_State* L, EventFrame& frame);
void runEvent(const Session& session, const Handler& handler, const void* input, void* draft);
}
