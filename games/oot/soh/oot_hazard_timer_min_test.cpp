/**
 * @file oot_hazard_timer_min_test.cpp
 * ROM-free, display-free lock for backport packet #1886 (slice of #1747,
 * upstream PR 7373, commit a93fec263: HazardTimerMin.cpp).
 * CTest label "redship", row OoTHazardTimerMin in CMake/SingleExecutable.cmake,
 * dispatch "oot-hazard-timer-min" in src/common/test_runner.cpp.
 *
 * WHAT IT DRIVES. ShipInit registrars (under "*" and CVAR_ENHANCEMENT("HazardTimerMin"))
 * for HazardTimerMin.cpp, then the real GameInteractor_ExecuteOnGameFrameUpdate dispatch
 * across TIMER_STATE_ENV_HAZARD_PREVIEW, TIMER_STATE_ENV_HAZARD_MOVE, save-load gating,
 * and CVarClear unregistration.
 *
 * WHAT ONLY A PERSON IN-GAME CAN CHECK. The Minimum Heat/Water Timer slider in
 * SohMenuEnhancements, and the live environmental hazard timer in Death Mountain Crater,
 * the Fire Temple, and underwater.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

// At file scope, not inside an extern "C" block: z64.h includes <memory> under
// C++.
#include <z64.h>

#include "context.h"
#include "soh/ShipInit.hpp"
#include "soh/cvar_prefixes.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

extern "C" {
#include "macros.h"
#include "variables.h"
extern PlayState* OoT_gPlayState;
}

namespace {

#define HTM_ASSERT(cond, msg)                                                                   \
    do {                                                                                        \
        if (!(cond)) {                                                                          \
            printf("[TEST] FAIL (oot-hazard-timer-min): %s (%s:%d)\n", msg, __FILE__, __LINE__); \
            return 1;                                                                           \
        }                                                                                       \
    } while (0)

const char* const kHazardTimerMinKey = CVAR_ENHANCEMENT("HazardTimerMin");

// Zero-initialized scratch structs (static to avoid large stack frames).
PlayState sPlayState;
Player sPlayer;

bool MatchesSite(const ShipInitEntry& entry, const char* filename) {
    const std::string file = entry.registeredAt.file_name();
    const std::string want = filename;
    return file.size() >= want.size() && file.compare(file.size() - want.size(), want.size(), want) == 0;
}

int CountRegistrars(const char* key, const char* filename) {
    int found = 0;
    for (const auto& entry : ShipInit::GetAll()[key]) {
        if (MatchesSite(entry, filename)) {
            found++;
        }
    }
    return found;
}

void RunRegistrars(const char* key, const char* filename) {
    for (const auto& entry : ShipInit::GetAll()[key]) {
        if (MatchesSite(entry, filename)) {
            entry.initFunc();
        }
    }
}

template <typename H> struct HooksAside {
    decltype(GameInteractor::RegisteredGameHooks<H>::functions) functions;
    decltype(GameInteractor::RegisteredGameHooks<H>::functionsForFilter) filters;

    HooksAside() {
        functions.swap(GameInteractor::RegisteredGameHooks<H>::functions);
        filters.swap(GameInteractor::RegisteredGameHooks<H>::functionsForFilter);
    }

    ~HooksAside() {
        functions.swap(GameInteractor::RegisteredGameHooks<H>::functions);
        filters.swap(GameInteractor::RegisteredGameHooks<H>::functionsForFilter);
    }
};

struct RuntimeStateGuard {
    GameId prevGame;
    std::unique_ptr<SaveContext> savedSave;
    PlayState* prevPlayState;

    RuntimeStateGuard()
        : prevGame(Context_GetCurrentGame()), savedSave(new SaveContext), prevPlayState(OoT_gPlayState) {
        *savedSave = gSaveContext;
    }

    ~RuntimeStateGuard() {
        CVarClear(kHazardTimerMinKey);
        RunRegistrars("*", "HazardTimerMin.cpp");
        gSaveContext = *savedSave;
        OoT_gPlayState = prevPlayState;
        Context_SetCurrentGame(prevGame);
    }
};

void SetupFakeSaveLoaded() {
    std::memset(&gSaveContext, 0, sizeof(gSaveContext));
    std::memset(&sPlayState, 0, sizeof(sPlayState));
    std::memset(&sPlayer, 0, sizeof(sPlayer));
    sPlayState.actorCtx.actorLists[ACTORCAT_PLAYER].head = &sPlayer.actor;
    OoT_gPlayState = &sPlayState;
    gSaveContext.gameMode = GAMEMODE_NORMAL;
    gSaveContext.fileNum = 0;
}

int RunLegs() {
    HooksAside<GameInteractor::OnGameFrameUpdate> frameUpdateGuard;

    // (r) Boot ("*") and key registrars for HazardTimerMin.cpp are each linked once.
    HTM_ASSERT(CountRegistrars("*", "HazardTimerMin.cpp") == 1,
               "(r): HazardTimerMin.cpp boot registrar is not in ShipInit's '*' map once");
    HTM_ASSERT(CountRegistrars(kHazardTimerMinKey, "HazardTimerMin.cpp") == 1,
               "(r): HazardTimerMin.cpp CVar registrar is not in ShipInit's key map once");

    SetupFakeSaveLoaded();

    // (a) timerSeconds below HazardTimerMin during PREVIEW is raised to HazardTimerMin.
    CVarSetInteger(kHazardTimerMinKey, 10);
    RunRegistrars(kHazardTimerMinKey, "HazardTimerMin.cpp");
    gSaveContext.timerState = TIMER_STATE_ENV_HAZARD_PREVIEW;
    gSaveContext.timerSeconds = 3;
    GameInteractor_ExecuteOnGameFrameUpdate();
    HTM_ASSERT(gSaveContext.timerSeconds == 10,
               "(a): timerSeconds < HazardTimerMin during PREVIEW was not raised to 10");

    // (b) timerSeconds above HazardTimerMin during PREVIEW is preserved.
    gSaveContext.timerState = TIMER_STATE_ENV_HAZARD_PREVIEW;
    gSaveContext.timerSeconds = 20;
    GameInteractor_ExecuteOnGameFrameUpdate();
    HTM_ASSERT(gSaveContext.timerSeconds == 20,
               "(b): timerSeconds > HazardTimerMin during PREVIEW was not preserved at 20");

    // (c) Outside TIMER_STATE_ENV_HAZARD_PREVIEW, timerSeconds is left unchanged.
    gSaveContext.timerState = TIMER_STATE_ENV_HAZARD_MOVE;
    gSaveContext.timerSeconds = 3;
    GameInteractor_ExecuteOnGameFrameUpdate();
    HTM_ASSERT(gSaveContext.timerSeconds == 3,
               "(c): timerSeconds was modified outside TIMER_STATE_ENV_HAZARD_PREVIEW");

    // (d) When no normal save is loaded, timerSeconds is left unchanged.
    gSaveContext.timerState = TIMER_STATE_ENV_HAZARD_PREVIEW;
    gSaveContext.timerSeconds = 3;
    gSaveContext.gameMode = GAMEMODE_TITLE_SCREEN;
    GameInteractor_ExecuteOnGameFrameUpdate();
    HTM_ASSERT(gSaveContext.timerSeconds == 3,
               "(d): timerSeconds was modified during GAMEMODE_TITLE_SCREEN");

    gSaveContext.gameMode = GAMEMODE_NORMAL;
    gSaveContext.fileNum = 0xFF;
    gSaveContext.timerSeconds = 3;
    GameInteractor_ExecuteOnGameFrameUpdate();
    HTM_ASSERT(gSaveContext.timerSeconds == 3,
               "(d): timerSeconds was modified for debug fileNum 0xFF");

    // (e) CVarClear unregisters the hook on the next dispatch, leaving functions empty.
    gSaveContext.fileNum = 0;
    CVarClear(kHazardTimerMinKey);
    RunRegistrars(kHazardTimerMinKey, "HazardTimerMin.cpp");
    GameInteractor_ExecuteOnGameFrameUpdate();
    HTM_ASSERT(GameInteractor::RegisteredGameHooks<GameInteractor::OnGameFrameUpdate>::functions.empty(),
               "(e): HazardTimerMin hook remained registered after CVarClear");

    gSaveContext.timerState = TIMER_STATE_ENV_HAZARD_PREVIEW;
    gSaveContext.timerSeconds = 3;
    GameInteractor_ExecuteOnGameFrameUpdate();
    HTM_ASSERT(gSaveContext.timerSeconds == 3,
               "(e): timerSeconds was modified after HazardTimerMin was cleared");

    return 0;
}

} // namespace

extern "C" int OoT_HazardTimerMin_RunHeadless(void) {
    if (CVarGetInteger(kHazardTimerMinKey, 0) != 0) {
        printf("[TEST] FAIL (oot-hazard-timer-min): HazardTimerMin is set at entry (staged config?)\n");
        return 1;
    }

    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    RuntimeStateGuard guard;
    Context_SetCurrentGame(GAME_OOT);

    const int rc = RunLegs();
    if (rc == 0) {
        printf("[TEST] oot-hazard-timer-min: PASS\n");
    }
    return rc;
}

#endif // RSBS_SINGLE_EXECUTABLE
