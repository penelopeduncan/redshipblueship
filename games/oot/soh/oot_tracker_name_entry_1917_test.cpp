/**
 * @file oot_tracker_name_entry_1917_test.cpp
 * Rando-tier lock for #1931 (Tracker / Name Entry parity from #1917):
 *  - upstream PR 7512 (SoH 9757ed672): LinkDefaultNameCursor.cpp registration
 *    under "*" and gEnhancements.LinkDefaultName, VB_FILE_SELECT_NAME_ENTRY_READY
 *    hook behavior, and dispatch in FileChoose_ConfigModeUpdate on the
 *    CM_START_NAME_ENTRY -> CM_NAME_ENTRY transition.
 *  - upstream PR 7574 (SoH e43d7e3c0): Greg and Fishing Pole Misc-window
 *    fallback into mainWindowItems when DisplayType.Misc is on the main window,
 *    and rebuilding miscItems before mainWindowItems copies it.
 *
 * CTest label "rando", row OoTTrackerNameEntry1917 in
 * CMake/SingleExecutable.cmake, dispatch "oot-tracker-name-entry-1917" in
 * src/common/test_runner.cpp (using TrackerReachabilityBringUp).
 */

#ifdef RSBS_SINGLE_EXECUTABLE

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include <libultraship/libultraship.h>
#include <libultraship/bridge/consolevariablebridge.h>

// At file scope, never inside extern "C": z64.h includes <memory> under C++.
#include <z64.h>
#include "variables.h"
#include "macros.h"

#include "context.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"
#include "soh/Enhancements/randomizer/SeedContext.h"
#include "soh/Enhancements/randomizer/randomizerTypes.h"
#include "soh/Enhancements/randomizer/randomizer_item_tracker.h"
#include "soh/Enhancements/randomizer/settings.h"
#include "soh/Enhancements/randomizer/static_data.h"
#include "soh/GameVersions.h"
#include "soh/ShipInit.hpp"
#include "soh/cvar_prefixes.h"

// Non-static globals from games/oot/soh/Enhancements/randomizer/randomizer_item_tracker.cpp.
void UpdateVectors();
extern bool shouldUpdateVectors;
extern std::vector<ItemTrackerItem> mainWindowItems;
extern std::vector<ItemTrackerItem> miscItems;

// Last, after every C++ header: through global.h it pulls in functions.h,
// whose C++ half defines `#define this thisx`.
extern "C" {
#include "src/overlays/gamestates/ovl_file_choose/file_choose.h"
void FileChoose_ConfigModeUpdate(GameState* thisx);
}

namespace {

int sTne1917Failures = 0;

#define TNE1917_CHECK(cond, ...)                                        \
    do {                                                                \
        if (!(cond)) {                                                  \
            std::printf("[TEST] FAIL (oot-tracker-name-entry-1917): "); \
            std::printf(__VA_ARGS__);                                   \
            std::printf(" (%s:%d)\n", __FILE__, __LINE__);              \
            sTne1917Failures++;                                         \
        }                                                               \
    } while (0)

const char* const kTne1917LinkDefaultNameKey = CVAR_ENHANCEMENT("LinkDefaultName");
const char* const kTne1917GregKey = CVAR_TRACKER_ITEM("DisplayType.Greg");
const char* const kTne1917FishingPoleKey = CVAR_TRACKER_ITEM("DisplayType.FishingPole");
const char* const kTne1917MiscKey = CVAR_TRACKER_ITEM("DisplayType.Misc");
const char* const kTne1917RegistrarFile = "LinkDefaultNameCursor.cpp";

FileChooseContext sTne1917Ctx;

struct Tne1917ArchiveVersionAccess : Ship::ArchiveManager {
    using Ship::ArchiveManager::AddGameVersion;
    using Ship::ArchiveManager::ResetVirtualFileSystem;
};

bool Tne1917IsSite(const ShipInitEntry& entry, const char* want) {
    const std::string file = entry.registeredAt.file_name();
    const size_t n = std::strlen(want);
    if (file.size() < n || file.compare(file.size() - n, n, want) != 0) {
        return false;
    }
    return file.size() == n || file[file.size() - n - 1] == '/' || file[file.size() - n - 1] == '\\';
}

int Tne1917CountRegistrars(const char* key, const char* file) {
    const auto& all = ShipInit::GetAll();
    const auto it = all.find(key);
    if (it == all.end()) {
        return 0;
    }
    int found = 0;
    for (const auto& entry : it->second) {
        if (Tne1917IsSite(entry, file)) {
            found++;
        }
    }
    return found;
}

void Tne1917RunRegistrar(const char* key, const char* file) {
    const auto& all = ShipInit::GetAll();
    const auto it = all.find(key);
    if (it == all.end()) {
        return;
    }
    for (const auto& entry : it->second) {
        if (Tne1917IsSite(entry, file)) {
            entry.initFunc();
        }
    }
}

void Tne1917ClearKeys() {
    CVarClear(kTne1917LinkDefaultNameKey);
    CVarClear(kTne1917GregKey);
    CVarClear(kTne1917FishingPoleKey);
    CVarClear(kTne1917MiscKey);
}

std::shared_ptr<Rando::Context> Tne1917EnsureRandoContext() {
    std::shared_ptr<Rando::Context> randoCtx = Rando::Context::GetInstance();
    if (!randoCtx) {
        randoCtx = Rando::Context::CreateInstance();
        randoCtx->InitStaticData();
        std::shared_ptr<Rando::Settings> settings = Rando::Settings::GetInstance();
        settings->AssignContext(randoCtx);
        Rando::StaticData::InitItemTable();
        Rando::StaticData::InitLocationTable();
    }
    return randoCtx;
}

size_t Tne1917Count(const std::vector<ItemTrackerItem>& v, uint32_t id) {
    size_t count = 0;
    for (const ItemTrackerItem& item : v) {
        if (item.id == id) {
            ++count;
        }
    }
    return count;
}

void Tne1917UpdateTracker() {
    shouldUpdateVectors = true;
    UpdateVectors();
}

bool Tne1917LegRegistration() {
    const int starCount = Tne1917CountRegistrars("*", kTne1917RegistrarFile);
    const int keyCount = Tne1917CountRegistrars(kTne1917LinkDefaultNameKey, kTne1917RegistrarFile);
    TNE1917_CHECK(starCount == 1, "leg (r): expected 1 registrar under \"*\", got %d", starCount);
    TNE1917_CHECK(keyCount == 1, "leg (r): expected 1 registrar under %s, got %d", kTne1917LinkDefaultNameKey,
                  keyCount);
    return starCount == 1 && keyCount == 1;
}

void Tne1917LegHook() {
    CVarSetInteger(kTne1917LinkDefaultNameKey, 1);
    Tne1917RunRegistrar(kTne1917LinkDefaultNameKey, kTne1917RegistrarFile);

    std::memset(&sTne1917Ctx, 0, sizeof(sTne1917Ctx));
    sTne1917Ctx.kbdX = 0;
    sTne1917Ctx.kbdY = 0;
    sTne1917Ctx.kbdButton = (s16)FS_KBD_BTN_NONE;
    sTne1917Ctx.newFileNameCharCount = 4;
    GameInteractor_Should(VB_FILE_SELECT_NAME_ENTRY_READY, true, &sTne1917Ctx);
    TNE1917_CHECK((int)sTne1917Ctx.kbdX == (int)FS_KBD_BTN_END, "leg (v) prefilled: kbdX=%d (want %d)",
                  (int)sTne1917Ctx.kbdX, (int)FS_KBD_BTN_END);
    TNE1917_CHECK((int)sTne1917Ctx.kbdY == 5, "leg (v) prefilled: kbdY=%d (want 5)", (int)sTne1917Ctx.kbdY);
    TNE1917_CHECK((int)sTne1917Ctx.kbdButton == (int)FS_KBD_BTN_END, "leg (v) prefilled: kbdButton=%d (want %d)",
                  (int)sTne1917Ctx.kbdButton, (int)FS_KBD_BTN_END);

    std::memset(&sTne1917Ctx, 0, sizeof(sTne1917Ctx));
    sTne1917Ctx.kbdX = 0;
    sTne1917Ctx.kbdY = 0;
    sTne1917Ctx.kbdButton = (s16)FS_KBD_BTN_NONE;
    sTne1917Ctx.newFileNameCharCount = 0;
    GameInteractor_Should(VB_FILE_SELECT_NAME_ENTRY_READY, true, &sTne1917Ctx);
    TNE1917_CHECK((int)sTne1917Ctx.kbdX == 0, "leg (v) empty name: kbdX=%d (want 0)", (int)sTne1917Ctx.kbdX);
    TNE1917_CHECK((int)sTne1917Ctx.kbdY == 0, "leg (v) empty name: kbdY=%d (want 0)", (int)sTne1917Ctx.kbdY);
    TNE1917_CHECK((int)sTne1917Ctx.kbdButton == (int)FS_KBD_BTN_NONE, "leg (v) empty name: kbdButton=%d (want %d)",
                  (int)sTne1917Ctx.kbdButton, (int)FS_KBD_BTN_NONE);

    CVarClear(kTne1917LinkDefaultNameKey);
    Tne1917RunRegistrar(kTne1917LinkDefaultNameKey, kTne1917RegistrarFile);
    std::memset(&sTne1917Ctx, 0, sizeof(sTne1917Ctx));
    sTne1917Ctx.kbdX = 0;
    sTne1917Ctx.kbdY = 0;
    sTne1917Ctx.kbdButton = (s16)FS_KBD_BTN_NONE;
    sTne1917Ctx.newFileNameCharCount = 4;
    GameInteractor_Should(VB_FILE_SELECT_NAME_ENTRY_READY, true, &sTne1917Ctx);
    TNE1917_CHECK((int)sTne1917Ctx.kbdX == 0, "leg (v) key off: kbdX=%d (want 0)", (int)sTne1917Ctx.kbdX);
    TNE1917_CHECK((int)sTne1917Ctx.kbdY == 0, "leg (v) key off: kbdY=%d (want 0)", (int)sTne1917Ctx.kbdY);
    TNE1917_CHECK((int)sTne1917Ctx.kbdButton == (int)FS_KBD_BTN_NONE, "leg (v) key off: kbdButton=%d (want %d)",
                  (int)sTne1917Ctx.kbdButton, (int)FS_KBD_BTN_NONE);
}

void Tne1917LegDispatch() {
    std::shared_ptr<Ship::Context> shipCtx = Ship::Context::GetInstance();
    if (shipCtx == nullptr || shipCtx->GetResourceManager() == nullptr ||
        shipCtx->GetResourceManager()->GetArchiveManager() == nullptr) {
        TNE1917_CHECK(false, "leg (d): Ship::Context, ResourceManager, or ArchiveManager unavailable");
        return;
    }
    auto archives = shipCtx->GetResourceManager()->GetArchiveManager();
    const bool addedVersion = archives->GetGameVersions().empty();
    if (addedVersion) {
        void (Ship::ArchiveManager::*add)(uint32_t) = &Tne1917ArchiveVersionAccess::AddGameVersion;
        ((*archives).*add)(OOT_NTSC_US_10);
    }

    gSaveContext.language = LANGUAGE_ENG;

    // (d1) Key on, transition CM_START_NAME_ENTRY -> CM_NAME_ENTRY.
    CVarSetInteger(kTne1917LinkDefaultNameKey, 1);
    Tne1917RunRegistrar(kTne1917LinkDefaultNameKey, kTne1917RegistrarFile);
    std::memset(&sTne1917Ctx, 0, sizeof(sTne1917Ctx));
    sTne1917Ctx.configMode = (s16)CM_START_NAME_ENTRY;
    sTne1917Ctx.nameEntryBoxPosX = 0;
    sTne1917Ctx.newFileNameCharCount = 4;
    FileChoose_ConfigModeUpdate(&sTne1917Ctx.state);
    TNE1917_CHECK((int)sTne1917Ctx.configMode == (int)CM_NAME_ENTRY, "leg (d1): configMode=%d (want %d)",
                  (int)sTne1917Ctx.configMode, (int)CM_NAME_ENTRY);
    TNE1917_CHECK((int)sTne1917Ctx.kbdButton == (int)FS_KBD_BTN_END, "leg (d1): kbdButton=%d (want %d)",
                  (int)sTne1917Ctx.kbdButton, (int)FS_KBD_BTN_END);
    TNE1917_CHECK((int)sTne1917Ctx.kbdX == (int)FS_KBD_BTN_END, "leg (d1): kbdX=%d (want %d)", (int)sTne1917Ctx.kbdX,
                  (int)FS_KBD_BTN_END);
    TNE1917_CHECK((int)sTne1917Ctx.kbdY == 5, "leg (d1): kbdY=%d (want 5)", (int)sTne1917Ctx.kbdY);

    // (d2) Key on, still sliding in (no transition yet).
    std::memset(&sTne1917Ctx, 0, sizeof(sTne1917Ctx));
    sTne1917Ctx.configMode = (s16)CM_START_NAME_ENTRY;
    sTne1917Ctx.nameEntryBoxPosX = 120;
    sTne1917Ctx.kbdButton = (s16)FS_KBD_BTN_NONE;
    sTne1917Ctx.newFileNameCharCount = 4;
    FileChoose_ConfigModeUpdate(&sTne1917Ctx.state);
    TNE1917_CHECK((int)sTne1917Ctx.configMode == (int)CM_START_NAME_ENTRY, "leg (d2): configMode=%d (want %d)",
                  (int)sTne1917Ctx.configMode, (int)CM_START_NAME_ENTRY);
    TNE1917_CHECK((int)sTne1917Ctx.kbdButton == (int)FS_KBD_BTN_NONE, "leg (d2): kbdButton=%d (want %d)",
                  (int)sTne1917Ctx.kbdButton, (int)FS_KBD_BTN_NONE);

    // (d3) Key cleared, vanilla transition leaves cursor at (0, 0) / NONE.
    CVarClear(kTne1917LinkDefaultNameKey);
    Tne1917RunRegistrar(kTne1917LinkDefaultNameKey, kTne1917RegistrarFile);
    std::memset(&sTne1917Ctx, 0, sizeof(sTne1917Ctx));
    sTne1917Ctx.configMode = (s16)CM_START_NAME_ENTRY;
    sTne1917Ctx.nameEntryBoxPosX = 0;
    sTne1917Ctx.newFileNameCharCount = 4;
    FileChoose_ConfigModeUpdate(&sTne1917Ctx.state);
    TNE1917_CHECK((int)sTne1917Ctx.configMode == (int)CM_NAME_ENTRY, "leg (d3): configMode=%d (want %d)",
                  (int)sTne1917Ctx.configMode, (int)CM_NAME_ENTRY);
    TNE1917_CHECK((int)sTne1917Ctx.kbdButton == (int)FS_KBD_BTN_NONE, "leg (d3): kbdButton=%d (want %d)",
                  (int)sTne1917Ctx.kbdButton, (int)FS_KBD_BTN_NONE);
    TNE1917_CHECK((int)sTne1917Ctx.kbdX == 0, "leg (d3): kbdX=%d (want 0)", (int)sTne1917Ctx.kbdX);
    TNE1917_CHECK((int)sTne1917Ctx.kbdY == 0, "leg (d3): kbdY=%d (want 0)", (int)sTne1917Ctx.kbdY);

    if (addedVersion) {
        void (Ship::ArchiveManager::*reset)() = &Tne1917ArchiveVersionAccess::ResetVirtualFileSystem;
        ((*archives).*reset)();
    }
}

void Tne1917LegMiscFallback(const std::shared_ptr<Rando::Context>& randoCtx) {
    gSaveContext.ship.quest.id = QUEST_RANDOMIZER;
    randoCtx->GetOption(RSK_SHUFFLE_FISHING_POLE).Set(1);

    // (i0) Baseline with all four tracker keys cleared.
    Tne1917ClearKeys();
    Tne1917UpdateTracker();
    const size_t g0 = Tne1917Count(mainWindowItems, ITEM_RUPEE_GREEN);
    const size_t p0 = Tne1917Count(mainWindowItems, ITEM_FISHING_POLE);
    TNE1917_CHECK(Tne1917Count(miscItems, ITEM_RUPEE_GREEN) == 0,
                  "leg (i0): miscItems unexpectedly holds ITEM_RUPEE_GREEN");
    TNE1917_CHECK(Tne1917Count(miscItems, ITEM_FISHING_POLE) == 0,
                  "leg (i0): miscItems unexpectedly holds ITEM_FISHING_POLE");

    // (i1) Greg = Misc Window (2), Misc = Main Window (cleared) -> Greg falls back to mainWindowItems.
    CVarSetInteger(kTne1917GregKey, 2);
    CVarClear(kTne1917MiscKey);
    Tne1917UpdateTracker();
    TNE1917_CHECK(Tne1917Count(mainWindowItems, ITEM_RUPEE_GREEN) == g0 + 1,
                  "leg (i1): mainWindowItems Greg count=%zu (want %zu)",
                  Tne1917Count(mainWindowItems, ITEM_RUPEE_GREEN), g0 + 1);
    TNE1917_CHECK(Tne1917Count(miscItems, ITEM_RUPEE_GREEN) == 0, "leg (i1): miscItems Greg count=%zu (want 0)",
                  Tne1917Count(miscItems, ITEM_RUPEE_GREEN));

    // (i2) FishingPole = Misc Window (2), Misc = Main Window (cleared) -> Fishing Pole falls back to mainWindowItems.
    CVarClear(kTne1917GregKey);
    CVarSetInteger(kTne1917FishingPoleKey, 2);
    CVarClear(kTne1917MiscKey);
    Tne1917UpdateTracker();
    TNE1917_CHECK(Tne1917Count(mainWindowItems, ITEM_FISHING_POLE) == p0 + 1,
                  "leg (i2): mainWindowItems Fishing Pole count=%zu (want %zu)",
                  Tne1917Count(mainWindowItems, ITEM_FISHING_POLE), p0 + 1);
    TNE1917_CHECK(Tne1917Count(miscItems, ITEM_FISHING_POLE) == 0,
                  "leg (i2): miscItems Fishing Pole count=%zu (want 0)", Tne1917Count(miscItems, ITEM_FISHING_POLE));

    // (i3) Greg = Misc Window (2), Misc = Separate (2) -> Greg lands in miscItems only.
    CVarSetInteger(kTne1917GregKey, 2);
    CVarSetInteger(kTne1917MiscKey, 2);
    CVarClear(kTne1917FishingPoleKey);
    Tne1917UpdateTracker();
    TNE1917_CHECK(Tne1917Count(miscItems, ITEM_RUPEE_GREEN) == 1, "leg (i3): miscItems Greg count=%zu (want 1)",
                  Tne1917Count(miscItems, ITEM_RUPEE_GREEN));
    TNE1917_CHECK(Tne1917Count(mainWindowItems, ITEM_RUPEE_GREEN) == g0,
                  "leg (i3): mainWindowItems Greg count=%zu (want %zu)",
                  Tne1917Count(mainWindowItems, ITEM_RUPEE_GREEN), g0);

    // (i4) Straight after (i3), switch Misc back to Main Window (cleared) -> no duplicate Greg.
    CVarClear(kTne1917MiscKey);
    Tne1917UpdateTracker();
    TNE1917_CHECK(Tne1917Count(mainWindowItems, ITEM_RUPEE_GREEN) == g0 + 1,
                  "leg (i4): mainWindowItems Greg count=%zu (want %zu)",
                  Tne1917Count(mainWindowItems, ITEM_RUPEE_GREEN), g0 + 1);
    TNE1917_CHECK(Tne1917Count(miscItems, ITEM_RUPEE_GREEN) == 0, "leg (i4): miscItems Greg count=%zu (want 0)",
                  Tne1917Count(miscItems, ITEM_RUPEE_GREEN));

    // (i5) FishingPole = Misc Window (2), Misc = Separate (2) -> Fishing Pole lands in miscItems only.
    CVarClear(kTne1917GregKey);
    CVarSetInteger(kTne1917FishingPoleKey, 2);
    CVarSetInteger(kTne1917MiscKey, 2);
    Tne1917UpdateTracker();
    TNE1917_CHECK(Tne1917Count(miscItems, ITEM_FISHING_POLE) == 1,
                  "leg (i5): miscItems Fishing Pole count=%zu (want 1)", Tne1917Count(miscItems, ITEM_FISHING_POLE));
    TNE1917_CHECK(Tne1917Count(mainWindowItems, ITEM_FISHING_POLE) == p0,
                  "leg (i5): mainWindowItems Fishing Pole count=%zu (want %zu)",
                  Tne1917Count(mainWindowItems, ITEM_FISHING_POLE), p0);

    // (i6) Straight after (i5), switch Misc back to Main Window (cleared) -> no duplicate Fishing Pole.
    CVarClear(kTne1917MiscKey);
    Tne1917UpdateTracker();
    TNE1917_CHECK(Tne1917Count(mainWindowItems, ITEM_FISHING_POLE) == p0 + 1,
                  "leg (i6): mainWindowItems Fishing Pole count=%zu (want %zu)",
                  Tne1917Count(mainWindowItems, ITEM_FISHING_POLE), p0 + 1);
    TNE1917_CHECK(Tne1917Count(miscItems, ITEM_FISHING_POLE) == 0,
                  "leg (i6): miscItems Fishing Pole count=%zu (want 0)", Tne1917Count(miscItems, ITEM_FISHING_POLE));
}

} // namespace

extern "C" int OoT_TrackerNameEntry1917_RunHeadless(void) {
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    const GameId prevGame = Context_GetCurrentGame();
    const u8 savedQuestId = gSaveContext.ship.quest.id;
    const u8 savedLanguage = gSaveContext.language;
    const std::shared_ptr<Rando::Context> randoCtx = Tne1917EnsureRandoContext();
    const uint8_t savedShuffleFishingPole = randoCtx->GetOption(RSK_SHUFFLE_FISHING_POLE).Get();

    Context_SetCurrentGame(GAME_OOT);
    Tne1917ClearKeys();
    sTne1917Failures = 0;

    if (Tne1917LegRegistration()) {
        Tne1917LegHook();
        Tne1917LegDispatch();
    }
    Tne1917LegMiscFallback(randoCtx);

    Tne1917ClearKeys();
    randoCtx->GetOption(RSK_SHUFFLE_FISHING_POLE).Set(savedShuffleFishingPole);
    gSaveContext.language = savedLanguage;
    gSaveContext.ship.quest.id = savedQuestId;
    Tne1917UpdateTracker();
    shouldUpdateVectors = true;
    Tne1917RunRegistrar("*", kTne1917RegistrarFile);
    Context_SetCurrentGame(prevGame);

    if (sTne1917Failures != 0) {
        std::printf("[TEST] FAIL (oot-tracker-name-entry-1917): %d failure(s)\n", sTne1917Failures);
        return 1;
    }
    std::printf("[TEST] oot-tracker-name-entry-1917: PASS\n");
    return 0;
}

#endif // RSBS_SINGLE_EXECUTABLE
