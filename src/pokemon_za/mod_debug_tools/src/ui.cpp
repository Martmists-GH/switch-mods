#ifdef IMGUI_ENABLED
#include "ui/ui.h"
#include "newui/newui.h"

#include <algorithm>
#include <format>
#include <hook_util.h>
#include <map>
#include <numeric>
#include <codecvt>
#include <locale>
#include <externals/gfl/string.h>
#include <externals/ik/QuestManager.h>
#include <externals/pml/pokepara/CalcTool.h>
#include <util/common_utils.h>
#include "GlobalHeap_Utils.h"

#include "externals/cmn/GameData.h"
#include "externals/ik/event/IkkakuEventScriptCommand.h"
#include "externals/ik/EventSystemCallFunctions.h"
#include "externals/ik/FlagWorkManager.h"
#include "externals/ik/HudMomijiQuestAchievementUIAccessor.h"
#include "externals/ik/ResearchLevelManager.h"
#include "externals/ik/TrainerRankManager.h"
#include "externals/ik/ZARoyaleSaveAccessor.h"
#include "externals/pe/text/lua/Text.h"
#include "externals/pml/personal/PersonalSystem.h"
#include "imgui_ext.h"
#include "flag_work.h"
#include "lua_ext/directory_loader.h"

using namespace ui;

extern "C" {
void hook_setIsMustCapture(bool value);
void hook_setIsExpShareOn(bool value);
void hook_setExpMultiplier(int value);
void hook_setExpMultiplierInvert(bool value);
void hook_setAlwaysMaxEnergy(bool value);
void hook_setMovesAlwaysActive(bool value);

void* util_getQuest(const char* type, const char* id) {
    auto& mgr = ik::QuestManager::s_instance;
    std::string_view q_type = type;
    std::string_view q_id = id;

    ik::Quest* questContainer;
    if (q_type == "side") {
        questContainer = mgr.m_subQuests;
    } else if (q_type == "lab") {
        questContainer = mgr.m_labQuests;
    } else {
        questContainer = mgr.m_mainQuests;
    }

    auto questIter = questContainer->m_items.first;
    while (questIter != nullptr) {
        if (q_id == &questIter->value.m_id->m_start) break;
        questIter = questIter->next;
    }
    if (questIter == nullptr) return nullptr;
    auto& quest = questIter->value;
    return &quest;
}
}

static constexpr const char* const OP_TYPES[] = {
    "Invalid",
    "Equal",
    "Not equal",
    "Greater than",
    "Less than",
    "Greater than or equal",
    "Less than or equal",
    "Between",
    "Between or equal",
};
static constexpr const char* const REWARD_TYPES[] = {
    "Invalid",
    "Money",
    "Item",
    "Pokemon",
    "Unlock Shop Item(?)",
    "Unknown",
    "Research points"
};
void QuestCondition(ik::quest::Condition* condition) {
    auto& groups = condition->m_groups;
    if (groups.size() > 0) {
        ImGui::PushID(condition);
        if (ImGui::BeginTabBar("##condition_groups")) {
            auto i = 0;
            for (auto group = groups.m_begin; group != groups.m_end; group++) {
                if (ImGui::BeginTabItem(std::format("Group {}", ++i).c_str())) {
                    auto j = 0;
                    for (auto cond = group->m_conditions.m_begin; cond != group->m_conditions.m_end; cond++) {
                        if (ImGui::TreeNodeEx(cond, ImGuiTreeNodeFlags_DefaultOpen, "Condition %d", ++j)) {
                            ImGui::PushID(cond);
                            if (ImGui::TreeNodeEx("part_icon", ImGuiTreeNodeFlags_Leaf, "Icon: %d", cond->m_icon)) ImGui::TreePop();
                            if (ImGui::TreeNodeEx("part_text", ImGuiTreeNodeFlags_Leaf, "Text: %s", &cond->m_text->m_start)) ImGui::TreePop();
                            if (ImGui::TreeNodeEx("part_type", ImGuiTreeNodeFlags_Leaf, "Type: %s", &cond->m_type->m_start)) ImGui::TreePop();
                            if (cond->m_op < std::size(OP_TYPES)) {
                                if (ImGui::TreeNodeEx("part_op", ImGuiTreeNodeFlags_Leaf, "Op: %s", OP_TYPES[cond->m_op])) ImGui::TreePop();
                            } else {
                                if (ImGui::TreeNodeEx("part_op", ImGuiTreeNodeFlags_Leaf, "Op: ???")) ImGui::TreePop();
                            }

                            auto valid0 = cond->m_param[0] != nullptr && strlen(&cond->m_param[0]->m_start) > 0;
                            auto valid1 = cond->m_param[1] != nullptr && strlen(&cond->m_param[1]->m_start) > 0;
                            auto valid2 = cond->m_param[2] != nullptr && strlen(&cond->m_param[2]->m_start) > 0;
                            if ((valid0 || valid1 || valid2) && ImGui::TreeNodeEx("param_list", ImGuiTreeNodeFlags_DefaultOpen, "Parameters")) {
                                if (valid0 && ImGui::TreeNodeEx("param_0", ImGuiTreeNodeFlags_Leaf, "%s", &cond->m_param[0]->m_start)) ImGui::TreePop();
                                if (valid1 && ImGui::TreeNodeEx("param_1", ImGuiTreeNodeFlags_Leaf, "%s", &cond->m_param[1]->m_start)) ImGui::TreePop();
                                if (valid2 && ImGui::TreeNodeEx("param_2", ImGuiTreeNodeFlags_Leaf, "%s", &cond->m_param[2]->m_start)) ImGui::TreePop();
                                ImGui::TreePop();
                            }

                            if (strcmp(&cond->m_type->m_start, "flag_condition") == 0) {
                                if (ImGui::Button("Reset")) {
                                    ik::FlagWorkManager::s_instance.SetFlag(&cond->m_param[0]->m_start, false);
                                }
                                if (ImGui::Button("Complete")) {
                                    ik::FlagWorkManager::s_instance.SetFlag(&cond->m_param[0]->m_start, true);
                                }
                            }

                            ImGui::PopID();
                            ImGui::TreePop();
                        }
                    }

                    ImGui::EndTabItem();
                }
            }
            ImGui::EndTabBar();
        }
        ImGui::PopID();
    }
}

static std::string memorySize(uint64_t numBytes) {
    if (numBytes < 1024) {
        return std::format("{} bytes", numBytes);
    } else if (numBytes < 1024 * 1024) {
        return std::format("{:.2f} kB", numBytes / 1024.0f);
    } else if (numBytes < 1024 * 1024 * 1024) {
        return std::format("{:.2f} MB", numBytes / 1024.0f / 1024.0f);
    } else {
        return std::format("{:.2f} GB", numBytes / 1024.0f / 1024.0f / 1024.0f);
    }
}

struct HeapMeta {
    uint64_t lastAllocSize;
};

static bool ImguiHeapData(gfl::SizedHeap::instance* heap, HeapMeta &meta) {
    if (heap == nullptr) return false;
    ImGui::Text("%s", heap->fields.label);
    auto currentAlloc = heap->AllocSize();
    auto memAlloced = memorySize(currentAlloc);
    auto memAvailable = memorySize(heap->fields.size);
    auto memPeak = memorySize(heap->fields.allocMax);
    auto delta = static_cast<long>(currentAlloc) - static_cast<long>(meta.lastAllocSize);
    auto deltaString = memorySize(std::abs(delta));
    ImGui::Text(" Usage: %s / %s", memAlloced.c_str(), memAvailable.c_str());
    ImGui::Text(" Peak: %s", memPeak.c_str());
    ImGui::Text(" Change: %s%s", delta < 0 ? "-" : "", deltaString.c_str());
    ImGui::Text(" # of objects: %ld", heap->AllocCount());

    meta.lastAllocSize = currentAlloc;
    return true;
}

static nlohmann::json GetMessage(const char* file, const char* msg) {
    auto cacheKey = std::format("{}:{}", file, msg);

    auto filev = gfl::StringView::Create(file);
    auto msgv = gfl::StringView::Create(msg);
    auto res = pe::text::lua::Text::GetText(&filev, &msgv);

    if (res.m_ptr == nullptr) {
        return nullptr;
    }

    auto resString = res.m_ptr->asString();
    return resString;
}

static int lua_GetMessage(lua_State* L) {
    auto file = lua_tostring(L, 1);
    auto msg = lua_tostring(L, 2);

    auto res = GetMessage(file, msg);
    if (res.is_null()) {
        lua_pushnil(L);
    } else {
        lua_pushstring(L, res.get_ref<std::string&>().c_str());
    }

    return 1;
}

static int lua_FNV64(lua_State* L) {
    auto text = lua_tostring(L, 1);
    if (text == nullptr) {
        Logger::log("FNV64 got null!");
        text = "";
    }

    auto hash = gfl::FnvHash64::hash(text);
    lua_pushinteger(L, hash);

    return 1;
}

void setup_ui() {
    Logger::log("Creating renderer");
    static newui::Renderer renderer;

    Logger::log("Initializing renderer with XML");
    renderer.init(ROM_MOUNT ":/ui/debug.xml");

    static bool didLoadMsg = false;
    ROOT.callbacks.emplace_back([]() {
        if (!didLoadMsg) {
            didLoadMsg = true;
            pe::text::lua::Text::LoadMsgData("ik_message/dat/JPN/common/pokedex.dat");
            pe::text::lua::Text::LoadMsgData("ik_message/dat/JPN/common/seikaku.dat");
            pe::text::lua::Text::LoadMsgData("ik_message/dat/JPN/common/level_up.dat");
        }
    });

    renderer.registerLua([](lua_State* L) {
        lua_pushcfunction(L, lua_GetMessage);
        lua_setglobal(L, "GetMessage");

        lua_pushcfunction(L, lua_FNV64);
        lua_setglobal(L, "FNV64");
    });

    renderer.registerRenderer("PerformanceMemory", [](newui::Renderer& renderer, newui::CachedRenderNode& node, nlohmann::json& context) {
        constexpr size_t HEAPMETA_MAX = 550;
        static std::array<HeapMeta, HEAPMETA_MAX> heapInfo = {};
        static std::vector<gfl::SizedHeap::instance*> items;

        const int cols = std::max(1, node.get<int>("columns", 2));

        items.clear();
        items.reserve(HEAPMETA_MAX);
        if (gfl::SizedHeap::s_globalHeap != nullptr) {
            items.push_back(gfl::SizedHeap::s_globalHeap);
        }

        for (int i = 0; i < gfl::HeapManager::s_managerCount; ++i) {
            auto mgr = (&gfl::HeapManager::s_managerList)[i];
            for (int k = 0; k < mgr->GetCount(); ++k) {
                auto* heap = mgr->GetHeap(k);
                if (heap != nullptr && items.size() < HEAPMETA_MAX) {
                    items.push_back(heap);
                }
            }
        }

        const int itemCount = static_cast<int>(items.size());
        const int rowCount = (itemCount + cols - 1) / cols;
        int j = 0;

        if (ImGui::BeginTable("##perf_memory_heaps", cols)) {
            ImGuiListClipper clipper;
            clipper.Begin(rowCount);

            while (clipper.Step()) {
                for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
                    ImGui::TableNextRow();
                    for (int col = 0; col < cols; ++col) {
                        const int i = row * cols + col;
                        if (i >= itemCount) {
                            continue;
                        }
                        ImGui::TableSetColumnIndex(col);
                        ImGui::PushID(i);

                        ImguiHeapData(items[i], heapInfo[i]);
                        ++j;

                        ImGui::PopID();
                    }
                }
            }

            ImGui::EndTable();
        }

        ImGui::Separator();
        auto stats = GetGlobalHeapState();
        ImGui::Text("GlobalHeap Wrapper: Allocated %d/%d objects", stats.first, stats.second);
        ImGui::Text("HeapMeta: Using %d/%d heaps", items.size(), HEAPMETA_MAX);
        ImGui::Text("Rendered: %d heaps", j);
    });

    renderer.registerRenderer("QuestSelector", [](newui::Renderer& renderer, newui::CachedRenderNode& node, nlohmann::json& context) {
        auto type = node.get<std::string_view>("type", "main");
        auto& mgr = ik::QuestManager::s_instance;
        auto label = jsonutil::getString(context, "quest.label", "Select a quest...").data();
        auto labelString = gfl::StringView::Create(label);
        ik::Quest* questContainer;
        gfl::StringView filenameHolder{};

        if (type == "side") {
            questContainer = mgr.m_subQuests;
            filenameHolder = gfl::StringView::Create("questlist_sub");
        } else if (type == "lab") {
            questContainer = mgr.m_labQuests;
            filenameHolder = gfl::StringView::Create("questlist_mj");
        } else {
            questContainer = mgr.m_mainQuests;
            filenameHolder = gfl::StringView::Create("questlist_main");
        }
        auto labelValue = pe::text::lua::Text::GetText(&filenameHolder, &labelString);

        if (ImGui::BeginCombo("Quest", labelValue.m_ptr->asString().c_str(), ImGuiComboFlags_HeightSmall)) {
            std::vector<ik::quest::Quest*> quests;
            auto iterHead = questContainer->m_items.first;
            while (iterHead != nullptr) {
                quests.push_back(&iterHead->value);
                iterHead = iterHead->next;
            }

            std::ranges::sort(quests, [&filenameHolder](const ik::quest::Quest* a, const ik::quest::Quest* b) {
                if (a == nullptr || b == nullptr) return false;
                auto labelA = gfl::StringView::Create(&a->m_label->m_start);
                auto labelB = gfl::StringView::Create(&b->m_label->m_start);
                auto strA = pe::text::lua::Text::GetText(&filenameHolder, &labelA);
                auto strB = pe::text::lua::Text::GetText(&filenameHolder, &labelB);

                if (strA.m_ptr == nullptr || strB.m_ptr == nullptr) return false;
                return strA.m_ptr->asString() < strB.m_ptr->asString();
            });

            for (auto entry : quests) {
                auto entryLabel = gfl::StringView::Create(&entry->m_label->m_start);
                auto entryNamePtr = pe::text::lua::Text::GetText(&filenameHolder, &entryLabel);

                if (entryNamePtr.m_ptr != nullptr) {
                    auto entryName = entryNamePtr.m_ptr->asString();
                    auto entryNameC = entryName.c_str();
                    if (ImGui::Selectable(entryNameC, jsonutil::getString(context, "quest.id", "") == &entry->m_id->m_start)) {
                        jsonutil::assignPath(context, "quest.hash", &entry->m_id->m_start);
                        jsonutil::assignPath(context, "quest.id", &entry->m_id->m_start);
                        jsonutil::assignPath(context, "quest.label", &entry->m_label->m_start);
                        jsonutil::assignPath(context, "quest.client", &entry->m_client->m_start);
                        jsonutil::assignPath(context, "quest.num", entry->m_questNum);
                        jsonutil::assignPath(context, "quest.subnum", entry->m_subQuestNum);
                        jsonutil::assignPath(context, "quest.priority", entry->m_priority);
                        jsonutil::assignPath(context, "quest.work", &entry->m_work->m_start);

                        renderer.markNeedsUpdate();
                    }
                }
            }

            ImGui::EndCombo();
        }
    });

    renderer.registerRenderer("QuestProgress", [](newui::Renderer& renderer, newui::CachedRenderNode& node, nlohmann::json& context) {
        auto& mgr = ik::QuestManager::s_instance;
        auto type = node.get<std::string_view>("type", "main");
        auto id = node.get<std::string_view>("id", "main");

        ik::Quest* questContainer;
        if (type == "side") {
            questContainer = mgr.m_subQuests;
        } else if (type == "lab") {
            questContainer = mgr.m_labQuests;
        } else {
            questContainer = mgr.m_mainQuests;
        }

        auto questIter = questContainer->m_items.first;
        while (questIter != nullptr) {
            if (id == &questIter->value.m_id->m_start) break;
            questIter = questIter->next;
        }
        if (questIter == nullptr) return;
        auto& quest = questIter->value;

        std::vector<ik::quest::Progress*> parts {};
        auto iterHead = quest.m_progress.first;
        while (iterHead != nullptr) {
            parts.emplace_back(&iterHead->value);
            iterHead = iterHead->next;
        }
        std::ranges::sort(parts, [](ik::quest::Progress* a, ik::quest::Progress* b) {
            return a->m_id < b->m_id;
        });

        if (!parts.empty() && ImGui::BeginTabBar("##progress")) {
            for (auto item : parts) {
                ImGui::PushID(item);
                if (ImGui::BeginTabItem(std::format("{}", item->m_id).c_str())) {
                    ImGui::BeginColumns("##fields", 2);
                    ImGui::Text("ID"); ImGui::NextColumn();
                    ImGui::Text("%d", item->m_id); ImGui::NextColumn();
                    ImGui::Text("ID after completion"); ImGui::NextColumn();
                    ImGui::Text("%d", item->m_nextId); ImGui::NextColumn();
                    ImGui::Text("Summary"); ImGui::NextColumn();
                    ImGui::Text("%s", &item->m_summary->m_start); ImGui::NextColumn();
                    ImGui::EndColumns();

                    ImGui::BeginColumns("##actions", 3);
                    if (ImGui::Button("Set active")) {
                        auto holder = gfl::StringView::Create(&quest.m_work->m_start);
                        ik::FlagWorkManager::s_instance.SetWorkValue(&holder, item->m_id);
                        auto& mgr = ik::QuestManager::s_instance;
                        mgr.SendQuestProgressUpdate(&quest, 1);
                    }
                    ImGui::EndColumns();

                    if (item->m_condition.m_groups.size() > 0 && ImGui::CollapsingHeader("Conditions")) {
                        QuestCondition(&item->m_condition);
                    }

                    if ((item->m_purpose.m_text != nullptr || item->m_purpose.m_items.size() > 0) && ImGui::CollapsingHeader("Purpose")) {
                        ImGui::BeginColumns("##purpose_fields", 2);
                        if (item->m_purpose.m_text != nullptr) {
                            ImGui::Text("Text"); ImGui::NextColumn();
                            ImGui::Text("%s", &item->m_purpose.m_text->m_start); ImGui::NextColumn();
                        }
                        ImGui::EndColumns();
                        auto j = 0;
                        for (auto purpose = item->m_purpose.m_items.m_begin; purpose != item->m_purpose.m_items.m_end; purpose++) {
                            ImGui::PushID(purpose);
                            if (ImGui::TreeNodeEx("node", ImGuiTreeNodeFlags_DefaultOpen, "Purpose %d", j)) {
                                if (purpose->m_map != nullptr && ImGui::TreeNodeEx("map", ImGuiTreeNodeFlags_Leaf, "Map ID: %s", &purpose->m_map->m_start)) ImGui::TreePop();
                                if (purpose->m_object != nullptr && ImGui::TreeNodeEx("object", ImGuiTreeNodeFlags_Leaf, "Object ID: %s", &purpose->m_object->m_start)) ImGui::TreePop();

                                QuestCondition(&purpose->m_displayCondition);
                                ImGui::TreePop();
                            }

                            ImGui::PopID();
                        }
                    }

                    ImGui::EndTabItem();
                }
                ImGui::PopID();
            }
            ImGui::EndTabBar();
        }

        if (quest.m_rewards.size() > 0) {
            ImGui::SeparatorText("Rewards");
            for (auto reward = quest.m_rewards.m_begin; reward != quest.m_rewards.m_end; reward++) {
                ImGui::PushID(reward);
                bool open;
                if (reward->m_type >= 0 && reward->m_type < std::size(REWARD_TYPES)) {
                    open = ImGui::TreeNodeEx("type", ImGuiTreeNodeFlags_DefaultOpen, "%s", REWARD_TYPES[reward->m_type]);
                } else {
                    open = ImGui::TreeNodeEx("type", ImGuiTreeNodeFlags_DefaultOpen, "??? (type: %d)", reward->m_type);
                }

                if (open) {
                    if (reward->m_param[0] != nullptr && strlen(&reward->m_param[0]->m_start) > 0 && ImGui::TreeNodeEx("param_0", ImGuiTreeNodeFlags_Leaf, "%s", &reward->m_param[0]->m_start)) ImGui::TreePop();
                    if (reward->m_param[1] != nullptr && strlen(&reward->m_param[1]->m_start) > 0 && ImGui::TreeNodeEx("param_1", ImGuiTreeNodeFlags_Leaf, "%s", &reward->m_param[1]->m_start)) ImGui::TreePop();
                    if (reward->m_param[2] != nullptr && strlen(&reward->m_param[2]->m_start) > 0 && ImGui::TreeNodeEx("param_2", ImGuiTreeNodeFlags_Leaf, "%s", &reward->m_param[2]->m_start)) ImGui::TreePop();

                    ImGui::TreePop();
                }

                ImGui::PopID();
            }
        }
    });

    renderer.registerCallback<void>("reload", [](nlohmann::json&) {
        executeScriptsInDirectory(newui::obtainLuaState(), ROM_MOUNT ":/ui/script");
        renderer.init(ROM_MOUNT ":/ui/debug.xml");
        renderer.includeCache.clear();
    });

    ROOT.callbacks.emplace_back([] {
        renderer.render();
    });
}
#endif
