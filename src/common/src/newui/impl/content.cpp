#ifdef IMGUI_ENABLED
#include "imgui.h"
#include "newui/newui.h"

static void renderLuaValue(lua_State* L, int idx) {
    int type = lua_type(L, idx);
    switch (type) {
    case LUA_TNIL:
        ImGui::TextDisabled("nil");
        break;

    case LUA_TBOOLEAN:
        ImGui::TextUnformatted(lua_toboolean(L, idx) ? "true" : "false");
        break;

    case LUA_TNUMBER:
        if (lua_isinteger(L, idx)) {
            ImGui::Text("%lld", static_cast<long long>(lua_tointeger(L, idx)));
        } else {
            ImGui::Text("%f", lua_tonumber(L, idx));
        }
        break;

    case LUA_TSTRING:
        ImGui::TextUnformatted(lua_tostring(L, idx));
        break;

    case LUA_TTABLE:
        ImGui::Text("table: %p", lua_topointer(L, idx));
        break;

    case LUA_TFUNCTION:
        ImGui::Text("function: %p", lua_topointer(L, idx));
        break;

    case LUA_TUSERDATA:
    case LUA_TLIGHTUSERDATA:
        ImGui::Text("userdata: %p", lua_topointer(L, idx));
        break;

    case LUA_TTHREAD:
        ImGui::Text("thread: %p", lua_topointer(L, idx));
        break;

    default:
        ImGui::Text("%s: %p", lua_typename(L, type), lua_topointer(L, idx));
        break;
    }
}

namespace newui {
    NEWUI_ELEMENT(Include) {
        auto source = std::string(node.get<std::string_view>("source", ""));
        auto extraContext = node.get<std::string_view>("context", "{}");

        auto cacheKey = source + "\x00" + std::string(extraContext);
        auto& cache = renderer.root().includeContextCache;
        if (!cache.contains(cacheKey)) {
            cache[cacheKey] = nlohmann::json::parse(extraContext);
        }
        auto& ctx = cache[cacheKey];

        for (auto elem : ctx.items()) {
            context[elem.key()] = elem.value();
        }

        if (source.empty()) {
            ImGui::TextUnformatted("<% ERROR: Missing attribute 'source' %>");
        } else {
            if (!renderer.includeCache.contains(source)) {
                Logger::log("Creating new renderer for include %s", source.c_str());
                auto child = std::make_unique<Renderer>(&renderer);
                child->init(source.c_str());
                renderer.includeCache[source] = std::move(child);
            }

            renderer.includeCache[source]->render(context);
        }
    }

    NEWUI_ELEMENT(Text) {
        auto content = node.get<std::string_view>("content", "<% ERROR: Missing attribute 'content' %>");
        auto script = node.get<std::string_view>("contentscript", "");

        if (!script.empty()) {
            auto L = obtainLuaState();

            const int baseTop = lua_gettop(L);
            auto expr = "return " + std::string(script);
            if (luaL_loadstring(L, expr.c_str()) == LUA_OK) {
                if (lua_pcall(L, 0, 1, 0) == LUA_OK) {
                    if (lua_isfunction(L, -1)) {
                        if (lua_pcall(L, 0, 1, 0) != LUA_OK) {
                            const char* err = lua_tostring(L, -1);
                            ImGui::TextUnformatted(err ? err : "<% Lua call error %>");
                        } else {
                            renderLuaValue(L, -1);
                        }
                    } else {
                        renderLuaValue(L, -1);
                    }
                } else {
                    const char* err = lua_tostring(L, -1);
                    ImGui::TextUnformatted(err ? err : "<% Lua eval error %>");
                }
            } else {
                const char* err = lua_tostring(L, -1);
                ImGui::TextUnformatted(err ? err : "<% Lua load error %>");
            }
            lua_settop(L, baseTop);
        } else {
            ImGui::TextUnformatted(content.data(), content.data() + content.size());
        }
    }

    NEWUI_ELEMENT(TextDisabled) {
        auto content = node.get<std::string_view>("content", "<% ERROR: Missing attribute 'content' %>");
        ImGui::TextDisabled("%s", content.data());
    }

    NEWUI_ELEMENT(Separator) {
        ImGui::Separator();
    }

    NEWUI_ELEMENT(SeparatorText) {
        auto content = node.get<std::string_view>("content", "<% ERROR: Missing attribute 'content' %>");
        ImGui::SeparatorText(content.data());
    }

    NEWUI_ELEMENT(Spacing) {
        ImGui::Spacing();
    }

    NEWUI_ELEMENT(Callback) {
        auto content = node.node.text();
        auto onFrame = node.get<std::string_view>("onframe", content.as_string());  // use content if no onframe attribute

        if (onFrame.empty()) {
            ImGui::TextUnformatted("<% ERROR: Missing attribute 'onframe' %>");
        } else {
            renderer.invokeCallback(onFrame, "onframe", context);
        }
    }
}
#endif
