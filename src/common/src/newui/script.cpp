#ifdef IMGUI_ENABLED
#include "script.h"

#include "imgui.h"
#include "lua_ext/json.h"
#include "logger/logger.h"
#include "lua_ext/ffi.h"
#include "lua_ext/directory_loader.h"

static int lua_log(lua_State* L) {
    auto log = lua_tostring(L, 1);
    Logger::log("%s", log);
    return 0;
}

static int lua_panic(lua_State* L) {
    auto msg = lua_tostring(L, -1);
    if (msg == nullptr) {
        msg = "(non-string error)";
    }
    luaL_traceback(L, L, msg, 1);
    Logger::log("Lua Panic: %s", lua_tostring(L, -1));
    abort();
}

lua_State* gGuiLuaState = nullptr;

// Helpers
extern "C" void ImGuiPlotLineHelper(const char* label, const float* values, int values_count, float scale_min, float scale_max) {
    Logger::log("ImGuiPlotLineHelper('%s', ..., %d, %.2f, %.2f)", label, values_count, scale_min, scale_max);
    ImGui::PlotLines(label, values, values_count, 0, nullptr, scale_min, scale_max);
}

namespace newui {
    lua_State* obtainLuaState() {
        if (gGuiLuaState == nullptr) {
            gGuiLuaState = luaL_newstate();

            luaL_requiref(gGuiLuaState, "_G", luaopen_base, 1);
            lua_settop(gGuiLuaState, -2);
            luaL_requiref(gGuiLuaState, "table", luaopen_table, 1);
            lua_settop(gGuiLuaState, -2);
            luaL_requiref(gGuiLuaState, "string", luaopen_string, 1);
            lua_settop(gGuiLuaState, -2);
            luaL_requiref(gGuiLuaState, "math", luaopen_math, 1);
            lua_settop(gGuiLuaState, -2);
            luaL_requiref(gGuiLuaState, "debug", luaopen_debug, 1);
            lua_settop(gGuiLuaState, -2);

            lua_atpanic(gGuiLuaState, lua_panic);
            initializeLuaState(gGuiLuaState);
        }

        return gGuiLuaState;
    }

    __attribute__((weak))
    void initializeLuaState(lua_State* L) {
        luaopen_ffi(L);

        lua_initjson(L);

        lua_pushcfunction(L, lua_log);
        lua_setglobal(L, "log");

        executeScriptsInDirectory(L, ROM_MOUNT ":/ui/script");
    }

    __attribute__((weak))
    void reportLuaError(lua_State*, const char* err) {
        Logger::log("%s", err);
    }
}
#endif
