/**
 * @file oot_dev_tools_1752_test.cpp
 * ROM-free, display-free locks for #1848 (slice of #1752): OoT developer-tool
 * UI backports (SoH 5a322418f upstream PR 6649; Shift range, including the
 * std::min / std::max lines of 490e13616 upstream PR 7051; and 4c04c7615
 * upstream PR 7198).
 *
 *   - OoTModMenuGroupSelect (`redship --test oot-mod-menu-group-select`):
 *     creates an isolated ImGui context (no font needed because
 *     HandleModSelection reads only ImGui::GetIO()), drives Click, Ctrl-click,
 *     Shift-click (high to low) and OoT_ModMenu_DropSelectedHeadless over
 *     enabledModFiles = {"a", "b", "c", "d", "e"}, and restores
 *     enabledModFiles, selection state and the previous ImGui context.
 *   - OoTSaveEditorStateNames (`redship --test oot-save-editor-state-names`):
 *     asserts state1/state2/state3 widths (32, 32, 8) and that each of the 13
 *     renamed state strings sits at the bit index of its PLAYER_STATE1_* /
 *     PLAYER_STATE2_* macro in games/oot/include/z64player.h.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

#include "soh/Enhancements/debugger/debugSaveEditor.h"

#include <imgui.h>

// At file scope, not inside an extern "C" block: z64.h includes <memory> under C++
// (oot_shared_kokiri_sword_test.cpp says why).
#include <z64.h>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

extern std::vector<std::string> enabledModFiles;
void ClearSelectedMods();
void SelectOnlyMod(const std::string& file, int index);
void HandleModSelection(size_t index, const std::string& file);
extern "C" void OoT_ModMenu_DropSelectedHeadless(int sourceIndex, size_t insertionIndex);

#define DEV1752_ASSERT(cond, ...)                                \
    do {                                                         \
        if (!(cond)) {                                           \
            printf("[TEST] FAIL (%s:%d): ", __FILE__, __LINE__); \
            printf(__VA_ARGS__);                                 \
            printf("\n");                                        \
            return 1;                                            \
        }                                                        \
    } while (0)

namespace {

struct ModMenuTestGuard {
    std::vector<std::string> savedEnabledMods;
    ImGuiContext* previousContext = nullptr;
    ImGuiContext* testContext = nullptr;

    ModMenuTestGuard() : savedEnabledMods(enabledModFiles), previousContext(ImGui::GetCurrentContext()) {
        testContext = ImGui::CreateContext();
        if (testContext != nullptr) {
            ImGui::SetCurrentContext(testContext);
            ImGuiIO& io = ImGui::GetIO();
            io.IniFilename = nullptr;
            io.LogFilename = nullptr;
        }
        ClearSelectedMods();
    }

    ~ModMenuTestGuard() {
        ClearSelectedMods();
        enabledModFiles = savedEnabledMods;
        if (testContext != nullptr) {
            ImGui::DestroyContext(testContext);
        }
        ImGui::SetCurrentContext(previousContext);
    }
};

std::string FormatList(const std::vector<std::string>& items) {
    std::string out = "{";
    for (size_t i = 0; i < items.size(); i++) {
        if (i > 0) {
            out += ", ";
        }
        out += items[i];
    }
    out += "}";
    return out;
}

} // namespace

extern "C" int OoTTest_ModMenuGroupSelect(void) {
    printf("[TEST] oot-mod-menu-group-select: click, Ctrl-click, Shift range (including the std::min / std::max "
           "lines of 490e13616) and group drop reorder (SoH 5a322418f)\n");

    ModMenuTestGuard guard;
    DEV1752_ASSERT(guard.testContext != nullptr, "ImGui::CreateContext() returned nullptr");

    ImGuiIO& io = ImGui::GetIO();
    const std::vector<std::string> initial = { "a", "b", "c", "d", "e" };

    // Case 1: click b (1), Ctrl-click d (3), drop with source 1 at insertion 3 -> {a, c, b, d, e}
    enabledModFiles = initial;
    ClearSelectedMods();
    io.KeyCtrl = false;
    io.KeyShift = false;
    HandleModSelection(1, "b");
    io.KeyCtrl = true;
    HandleModSelection(3, "d");
    OoT_ModMenu_DropSelectedHeadless(1, 3);
    const std::vector<std::string> expected1 = { "a", "c", "b", "d", "e" };
    DEV1752_ASSERT(enabledModFiles == expected1, "case 1: got %s, expected %s", FormatList(enabledModFiles).c_str(),
                   FormatList(expected1).c_str());

    // Case 2: click b (1), Ctrl-click d (3), Ctrl-click b (1) again, drop with source 3 at insertion 0 ->
    // {d, a, b, c, e}
    enabledModFiles = initial;
    ClearSelectedMods();
    io.KeyCtrl = false;
    io.KeyShift = false;
    HandleModSelection(1, "b");
    io.KeyCtrl = true;
    HandleModSelection(3, "d");
    HandleModSelection(1, "b");
    OoT_ModMenu_DropSelectedHeadless(3, 0);
    const std::vector<std::string> expected2 = { "d", "a", "b", "c", "e" };
    DEV1752_ASSERT(enabledModFiles == expected2, "case 2: got %s, expected %s", FormatList(enabledModFiles).c_str(),
                   FormatList(expected2).c_str());

    // Case 3: click d (3), Shift-click b (1) (high to low), drop with source 1 at insertion 5 -> {a, e, b, c, d}
    enabledModFiles = initial;
    ClearSelectedMods();
    io.KeyCtrl = false;
    io.KeyShift = false;
    HandleModSelection(3, "d");
    io.KeyShift = true;
    HandleModSelection(1, "b");
    OoT_ModMenu_DropSelectedHeadless(1, 5);
    const std::vector<std::string> expected3 = { "a", "e", "b", "c", "d" };
    DEV1752_ASSERT(enabledModFiles == expected3, "case 3: got %s, expected %s", FormatList(enabledModFiles).c_str(),
                   FormatList(expected3).c_str());

    // Case 4: click b (1), Ctrl-click d (3), drop with unselected source 0 at insertion 5 -> {b, c, d, e, a}
    enabledModFiles = initial;
    ClearSelectedMods();
    io.KeyCtrl = false;
    io.KeyShift = false;
    HandleModSelection(1, "b");
    io.KeyCtrl = true;
    HandleModSelection(3, "d");
    OoT_ModMenu_DropSelectedHeadless(0, 5);
    const std::vector<std::string> expected4 = { "b", "c", "d", "e", "a" };
    DEV1752_ASSERT(enabledModFiles == expected4, "case 4: got %s, expected %s", FormatList(enabledModFiles).c_str(),
                   FormatList(expected4).c_str());

    // Case 5: click b (1), Ctrl-click d (3), drop with source 1 at insertion 0 -> {b, d, a, c, e}
    enabledModFiles = initial;
    ClearSelectedMods();
    io.KeyCtrl = false;
    io.KeyShift = false;
    HandleModSelection(1, "b");
    io.KeyCtrl = true;
    HandleModSelection(3, "d");
    OoT_ModMenu_DropSelectedHeadless(1, 0);
    const std::vector<std::string> expected5 = { "b", "d", "a", "c", "e" };
    DEV1752_ASSERT(enabledModFiles == expected5, "case 5: got %s, expected %s", FormatList(enabledModFiles).c_str(),
                   FormatList(expected5).c_str());

    printf("[TEST] PASS: oot-mod-menu-group-select (5 selection/drop cases)\n");
    return 0;
}

extern "C" int OoTTest_SaveEditorStateNames(void) {
    printf("[TEST] oot-save-editor-state-names: state1/state2/state3 widths and 13 renamed player state flags "
           "(SoH 4c04c7615)\n");

    DEV1752_ASSERT(state1.size() == 32, "state1.size() == %zu, expected 32", state1.size());
    DEV1752_ASSERT(state2.size() == 32, "state2.size() == %zu, expected 32", state2.size());
    DEV1752_ASSERT(state3.size() == 8, "state3.size() == %zu, expected 8", state3.size());

    struct StateExpectation {
        const char* listName;
        const std::vector<std::string>& list;
        unsigned int bitIndex;
        const char* macroName;
        const char* expectedName;
    };

    const StateExpectation expectations[] = {
        { "state1", state1, std::countr_zero(static_cast<uint32_t>(PLAYER_STATE1_HOSTILE_LOCK_ON)),
          "PLAYER_STATE1_HOSTILE_LOCK_ON", "Hostile Lock-On" },
        { "state1", state1, std::countr_zero(static_cast<uint32_t>(PLAYER_STATE1_TALKING)), "PLAYER_STATE1_TALKING",
          "Talking" },
        { "state1", state1, std::countr_zero(static_cast<uint32_t>(PLAYER_STATE1_CARRYING_ACTOR)),
          "PLAYER_STATE1_CARRYING_ACTOR", "Carrying Actor" },
        { "state1", state1, std::countr_zero(static_cast<uint32_t>(PLAYER_STATE1_Z_TARGETING)),
          "PLAYER_STATE1_Z_TARGETING", "Z-Targeting" },
        { "state1", state1, std::countr_zero(static_cast<uint32_t>(PLAYER_STATE1_FRIENDLY_ACTOR_FOCUS)),
          "PLAYER_STATE1_FRIENDLY_ACTOR_FOCUS", "Friendly Actor Focus" },
        { "state1", state1, std::countr_zero(static_cast<uint32_t>(PLAYER_STATE1_PARALLEL)), "PLAYER_STATE1_PARALLEL",
          "Parallel Targeting" },
        { "state1", state1, std::countr_zero(static_cast<uint32_t>(PLAYER_STATE1_USING_BOOMERANG)),
          "PLAYER_STATE1_USING_BOOMERANG", "Using Boomerang" },
        { "state1", state1, std::countr_zero(static_cast<uint32_t>(PLAYER_STATE1_LOCK_ON_FORCED_TO_RELEASE)),
          "PLAYER_STATE1_LOCK_ON_FORCED_TO_RELEASE", "Lock-On Forced to Release" },
        { "state2", state2, std::countr_zero(static_cast<uint32_t>(PLAYER_STATE2_FORCE_SAND_FLOOR_SOUND)),
          "PLAYER_STATE2_FORCE_SAND_FLOOR_SOUND", "Force Sand Floor Sound" },
        { "state2", state2, std::countr_zero(static_cast<uint32_t>(PLAYER_STATE2_LOCK_ON_WITH_SWITCH)),
          "PLAYER_STATE2_LOCK_ON_WITH_SWITCH", "Lock-On with Switch Targeting" },
        { "state2", state2, std::countr_zero(static_cast<uint32_t>(PLAYER_STATE2_NAVI_ACTIVE)),
          "PLAYER_STATE2_NAVI_ACTIVE", "Navi Active" },
        { "state2", state2, std::countr_zero(static_cast<uint32_t>(PLAYER_STATE2_IDLE_FIDGET)),
          "PLAYER_STATE2_IDLE_FIDGET", "Idle Fidget" },
        { "state2", state2, std::countr_zero(static_cast<uint32_t>(PLAYER_STATE2_FORCED_VOID_OUT)),
          "PLAYER_STATE2_FORCED_VOID_OUT", "Forced Void Out" },
    };

    for (const StateExpectation& entry : expectations) {
        DEV1752_ASSERT(entry.bitIndex < entry.list.size(), "%s (%s): bitIndex %u out of range (%zu)", entry.listName,
                       entry.macroName, entry.bitIndex, entry.list.size());
        DEV1752_ASSERT(entry.list[entry.bitIndex] == entry.expectedName, "%s[%u] (%s) == \"%s\", expected \"%s\"",
                       entry.listName, entry.bitIndex, entry.macroName, entry.list[entry.bitIndex].c_str(),
                       entry.expectedName);
    }

    printf("[TEST] PASS: oot-save-editor-state-names (3 widths, 13 renamed entries)\n");
    return 0;
}

#endif // RSBS_SINGLE_EXECUTABLE
