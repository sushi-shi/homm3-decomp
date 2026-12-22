#pragma once

#include "../bridge.h"
#include "lua.h"
#include "lualib.h"

#include <cmath>
#include <cstddef>
#include <cstring>
#include <string_view>

namespace Era {
namespace {
using Bytes = unsigned char;
using View = std::string_view;

enum Kind { Number, String, Boolean, Enum, Record };
struct Type;
struct Field {
    const char* name;
    size_t offset, count, stride;
    Kind kind;
    int low, high;
    const char* choices;
    const Type* nested;
};
struct Type {
    size_t size;
    const Field* fields;
    size_t count;
};
struct EventType {
    const char* name;
    Type input, output;
};

template<class T, size_t N>
constexpr Type describe(const Field (&fields)[N])
{
    return {sizeof(T), fields, N};
}
#include "era_fields.inc"

static_assert(sizeof(events) / sizeof(*events) == eventCount);
static_assert(sizeof(int) == 4 && sizeof(unsigned) == 4);

View text(lua_State* L, int index)
{
    if (lua_type(L, index) != LUA_TSTRING)
        luaL_error(L, "%s", "expected a string");
    size_t length;
    const char* data = lua_tolstring(L, index, &length);
    return View(data, length);
}

View choice(View names, int index)
{
    for (int i = 0; !names.empty(); ++i) {
        size_t pos = names.find(' ');
        if (i == index)
            return names.substr(0, pos);
        if (pos == View::npos)
            break;
        names.remove_prefix(pos + 1);
    }
    return {};
}

void pushRecord(lua_State* L, Type type, const Bytes* data, bool readOnly);

void pushValue(lua_State* L, const Field& field, const Bytes* data, bool readOnly)
{
    if (field.kind == Record) {
        pushRecord(L, *field.nested, data, readOnly);
    } else if (field.kind == String) {
        const auto* end = static_cast<const Bytes*>(std::memchr(data, 0, field.stride));
        if (!end)
            luaL_error(L, "unterminated %s", field.name);
        lua_pushlstring(L, reinterpret_cast<const char*>(data), end - data);
    } else {
        int n;
        std::memcpy(&n, data, sizeof(n));
        if (field.kind == Boolean) {
            lua_pushboolean(L, n != 0);
        } else if (field.kind == Enum) {
            View label = choice(field.choices, n);
            if (label.empty())
                luaL_error(L, "invalid %s", field.name);
            lua_pushlstring(L, label.data(), label.size());
        } else {
            if (n < field.low || n > field.high)
                luaL_error(L, "invalid %s", field.name);
            lua_pushinteger(L, n);
        }
    }
}

void pushRecord(lua_State* L, Type type, const Bytes* data, bool readOnly)
{
    luaL_checkstack(L, 6, "event nesting");
    lua_createtable(L, 0, int(type.count));
    for (size_t i = 0; i < type.count; ++i) {
        const auto& f = type.fields[i];
        if (f.count) {
            lua_createtable(L, int(f.count) - 1, 1);
            for (size_t j = 0; j < f.count; ++j) {
                pushValue(L, f, data + f.offset + j * f.stride, readOnly);
                lua_rawseti(L, -2, int(j));
            }
            if (readOnly)
                lua_setreadonly(L, -1, true);
        } else {
            pushValue(L, f, data + f.offset, readOnly);
        }
        lua_setfield(L, -2, f.name);
    }
    if (readOnly)
        lua_setreadonly(L, -1, true);
}

void checkTable(lua_State* L, size_t expected, const char* name)
{
    if (!lua_istable(L, -1))
        luaL_error(L, "expected %s table", name);
    size_t count = 0;
    lua_pushnil(L);
    while (lua_next(L, -2)) {
        lua_pop(L, 1);
        if (++count > expected)
            break;
    }
    if (count != expected)
        luaL_error(L, "invalid fields in %s", name);
}

void readRecord(lua_State* L, Type type, Bytes* data);

void readValue(lua_State* L, const Field& f, Bytes* data)
{
    int n = 0;
    switch (f.kind) {
    case Record:
        readRecord(L, *f.nested, data);
        return;
    case String: {
        View str = text(L, -1);
        if (str.size() >= f.stride || str.find('\0') != View::npos)
            luaL_error(L, "invalid %s string", f.name);
        std::memset(data, 0, f.stride);
        std::memcpy(data, str.data(), str.size());
        return;
    }
    case Boolean:
        if (!lua_isboolean(L, -1))
            luaL_error(L, "expected %s boolean", f.name);
        n = lua_toboolean(L, -1);
        break;
    case Enum: {
        View str = text(L, -1);
        while (true) {
            View item = choice(f.choices, n);
            if (item.empty())
                luaL_error(L, "unknown %s", f.name);
            if (item == str)
                break;
            ++n;
        }
        break;
    }
    case Number: {
        double value = lua_tonumber(L, -1);
        if (lua_type(L, -1) != LUA_TNUMBER || !std::isfinite(value) ||
            value < f.low || value > f.high || std::floor(value) != value)
            luaL_error(L, "invalid %s integer", f.name);
        n = int(value);
        break;
    }
    }
    std::memcpy(data, &n, sizeof(n));
}

// Validate the entire mutable record before the game sees any changes.
void readRecord(lua_State* L, Type type, Bytes* data)
{
    luaL_checkstack(L, 6, "result nesting");
    checkTable(L, type.count, "result");
    for (size_t i = 0; i < type.count; ++i) {
        const auto& f = type.fields[i];
        lua_rawgetfield(L, -1, f.name);
        if (f.count) {
            checkTable(L, f.count, f.name);
            for (size_t j = 0; j < f.count; ++j) {
                lua_rawgeti(L, -1, int(j));
                readValue(L, f, data + f.offset + j * f.stride);
                lua_pop(L, 1);
            }
        } else {
            readValue(L, f, data + f.offset);
        }
        lua_pop(L, 1);
    }
}
} // namespace
} // namespace Era
