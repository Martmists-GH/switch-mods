#include <hk/hook/Trampoline.h>
#include <logger/logger.h>
#include <nn/fs/fs_directories.h>
#include <nn/fs/fs_files.h>
#include <nn/fs/fs_types.h>
#include <lua.hpp>

#include "externals/hxlua/lua_baselib.h"
#include "externals/hxlua/State.h"

#include "lua_utils.h"
#include "game_constants.h"
#include "lua_ext/directory_loader.h"
#include "lua_ext/ffi.h"

#ifdef IMGUI_ENABLED
extern lua_State* gGuiLuaState;
#else
lua_State* gGuiLuaState = nullptr;
#endif
lua_State* gRuntimeLuaState = nullptr;

lua_State* get_lua_state() {
    return gRuntimeLuaState;
}

void lua_mod_code(lua_State* L);

HkTrampoline<int, lua_State*> LuaPrintHook = hk::hook::trampoline([](lua_State* L) {
    const int n = lua_gettop(L);
    std::string s = "Lua Print:";
    for (int i = 1; i <= n; i++) {
        size_t size;
        const char* message = lua_tolstring(L, i, &size);
        s.append(" ");
        s.append(message, size);
    }
    lua_settop(L, 0);
    s.append("\n");
    Logger::log(s);

    return LuaPrintHook.orig(L);
});

HkTrampoline<void, lua_State*> LuaPanicHook = hk::hook::trampoline([](lua_State* L) {
    size_t size;
    auto message = lua_tolstring(L, 1, &size);
    Logger::log("Lua Panic: %.*s", size, message);
    LuaPanicHook.orig(L);
});

HkTrampoline<void, lua_State*> LuaAbortHook = hk::hook::trampoline([](lua_State* L) {
    auto condition = lua_toboolean(L, 1);
    size_t size;
    auto message = lua_tolstring(L, 2, &size);
    if (!condition) {
        Logger::log("Lua Abort: %.*s", size, message);
    }
    LuaAbortHook.orig(L);
});

// Trimmed down to only what we use
static TValue* index2value(lua_State* L, int idx) {
    CallInfo* ci = L->ci;
    StkId o = ci->func + idx;
    api_check(L, idx <= L->ci->top - (ci->func + 1), "unacceptable index");
    if (o >= L->top) return &G(L)->nilvalue;
    else return s2v(o);
}

static int luaGetFnPtr(lua_State* L) {
    const TValue* o = index2value(L, 1);

    long x;
    if (ttislcf(o)) {
        x = (ulong)fvalue(o);
    }
    else if (ttisCclosure(o)) {
        x = (ulong)clCvalue(o)->f;
    }
    else {
        x = 0;
    }
    if (x != 0) {
        lua_pushinteger(L, x - hk::ro::getMainModule()->range().start());
    }
    else {
        lua_pushinteger(L, 0);
    }
    return 1;
}

static void copyValueAcrossStates(lua_State* from, lua_State* to, int idx) {
    idx = lua_absindex(from, idx);
    switch (lua_type(from, idx)) {
        case LUA_TNIL:
            lua_pushnil(to);
            break;
        case LUA_TBOOLEAN:
            lua_pushboolean(to, lua_toboolean(from, idx));
            break;
        case LUA_TNUMBER:
            if (lua_isinteger(from, idx)) {
                lua_pushinteger(to, lua_tointeger(from, idx));
            } else {
                lua_pushnumber(to, lua_tonumber(from, idx));
            }
            break;
        case LUA_TSTRING: {
            size_t len = 0;
            const char* s = lua_tolstring(from, idx, &len);
            lua_pushlstring(to, s, len);
            break;
        }
        case LUA_TLIGHTUSERDATA: {
            lua_pushlightuserdata(to, lua_touserdata(from, idx));
        }
        default:
            lua_pushnil(to);
            break;
    }
}

static int luaOnGameState(lua_State* L) {
    auto code = lua_tostring(L, 1);
    if (code == nullptr) {
        return 0;
    }

    auto R = gRuntimeLuaState;
    auto baseTop = lua_gettop(R);

    if (luaL_loadstring(R, code) != LUA_OK) {
        auto msg = lua_tostring(R, -1);
        if (msg == nullptr) {
            msg = "(non-string error)";
        }
        Logger::log("Failed to compile game state script: %s", msg);
        lua_settop(R, baseTop);
        return 0;
    }

    if (lua_pcall(R, 0, LUA_MULTRET, 0) != LUA_OK) {
        auto msg = lua_tostring(R, -1);
        if (msg == nullptr) {
            msg = "(non-string error)";
        }
        luaL_traceback(R, R, msg, 1);
        Logger::log("An error occurred on game state: %s", lua_tostring(R, -1));
        lua_settop(R, baseTop);
        return 0;
    }

    auto nResults = lua_gettop(R) - baseTop;
    for (auto i = 0; i < nResults; ++i) {
        copyValueAcrossStates(R, L, baseTop + 1 + i);
    }

    lua_settop(R, baseTop);
    return nResults;
}

void registerLuaUtils(lua_State* L) {
    luaL_requiref(L, "debug", luaopen_debug, 1);
    lua_pushglobaltable(L);

    lua_pushcfunction(L, reinterpret_cast<lua_CFunction>(luaGetFnPtr));
    lua_setfield(L, -2, "_FuncPtr");

    lua_pop(L, 1);
}

static int counter = 0;
HkTrampoline<void, hxlua::State*, char*, uint64_t, gfl::StringView*> AfterMainHook = hk::hook::trampoline([](hxlua::State* state, char* buffer, uint64_t bufferSize, gfl::StringView* fileName) {
    AfterMainHook.orig(state, buffer, bufferSize, fileName);

    auto L = state->L;
    gRuntimeLuaState = L;

    Logger::log("AfterMainHook executing file: %s", fileName->m_content.m_string);

    if (++counter == 2) {
        if (gGuiLuaState != nullptr) {
            lua_pushglobaltable(gGuiLuaState);
            lua_pushcfunction(gGuiLuaState, reinterpret_cast<lua_CFunction>(luaOnGameState));
            lua_setfield(gGuiLuaState, -2, "on_game_context");
        }

        registerLuaUtils(L);
        luaopen_ffi(L);
        lua_mod_code(L);

        executeScriptsInDirectory(L, ROM_MOUNT ":/script/lua/boot");
    }
});

void lua_hooks() {
    HK_ABORT_UNLESS_R(LuaPrintHook.installAtPtr(&hxlua::luaB_print));
    HK_ABORT_UNLESS_R(LuaPanicHook.installAtPtr(&hxlua::State::OnPanic));
    HK_ABORT_UNLESS_R(AfterMainHook.installAtPtr(&hxlua::State::Load));
}
