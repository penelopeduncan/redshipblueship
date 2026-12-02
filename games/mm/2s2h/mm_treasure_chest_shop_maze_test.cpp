/**
 * @file mm_treasure_chest_shop_maze_test.cpp
 * ROM-free, display-free lock for #1884 (tracker #1755): Treasure Chest Shop maze enhancement
 * (Off, Full Height, Tiered; 2Ship upstream PR 1830).
 * CTest label "redship", row MMTreasureChestShopMaze1755 in CMake/SingleExecutable.cmake,
 * dispatch "mm-treasure-chest-shop-maze-1755" in src/common/test_runner.cpp.
 *
 * Legs (driving production registrar solely through CVarSetInteger / CVarClear + ShipInit::Init; nothing defined by
 * TreasureChestShopFullMaze.cpp is named here so link-elision gates stay honest):
 *   0. Off: key 0, timer counting -> heights and states untouched.
 *   1. Timer off: key 2 (Tiered), timer off -> heights and states untouched (early return).
 *   2. Full Height: key 1, timer counting -> 1 dispatch steps non-negative cells to 15.0f (rising); 12 dispatches
 *      settle all non-negative cells to 120.0f (inactive), while -10.0f open-path cells stay untouched.
 *   3. Tiered: key 2, timer counting -> 12 dispatches settle non-negative cells of row i to
 *      20.0f + 100.0f * (10 - i) / 10.0f (inactive); -10.0f cells stay untouched.
 *   4. Tiered after Full Height: settle at key 1 (all 120.0f), then switch to key 2 and settle without resetting the
 *      grid -> rows step down to the tiered heights (proves a maze settled at Full Height settles down to the tiered
 *      heights after a mode switch, without a fresh fill).
 */

#include "global.h"

#include <cstdio>

#if !defined(RSBS_SINGLE_EXECUTABLE)
extern "C" int MM_TreasureChestShopMaze1755_RunHeadless(void) {
    printf("[TEST] mm-treasure-chest-shop-maze-1755: PASS (not applicable outside RSBS_SINGLE_EXECUTABLE)\n");
    return 0;
}
#else

#include <cmath>
#include <cstdint>
#include <cstring>

#include <libultraship/bridge/consolevariablebridge.h>

#include "2s2h/Enhancements/Enhancements.h"
#include "2s2h/GameInteractor/GameInteractor.h"
#include "2s2h/ShipInit.hpp"
#include "mm_game_hooks.h"

extern "C" {
#include "variables.h"
extern void MM_GameHooks_ExecuteOnActorUpdate(Actor* actor);
extern f32 sTakarayaWallHeights[11][8];
extern u8 sTakarayaWallStates[11][8];
}

namespace {

#define TCSM_ASSERT(cond, code, msg)                                                    \
    do {                                                                                \
        if (!(cond)) {                                                                  \
            printf("[TEST] FAIL(%d): %s (%s:%d)\n", (code), (msg), __FILE__, __LINE__); \
            return (code);                                                              \
        }                                                                               \
    } while (0)

constexpr int kTcsmRows = 11;
constexpr int kTcsmCols = 8;
constexpr f32 kTcsmOpenHeight = -10.0f;
constexpr f32 kTcsmFrontHeight = 20.0f;
constexpr f32 kTcsmBackHeight = 120.0f;
constexpr u8 kTcsmStateInactive = 0;
constexpr u8 kTcsmStateRising = 1;
constexpr u8 kTcsmSentinelState = 7;
constexpr int kTcsmSettleFrames = 12;
constexpr const char* kTcsmKey = "gEnhancements.Minigames.TreasureChestShopShowFullMaze";

struct TcsmSavedKey {
    const char* key;
    bool existed;
    int32_t value;

    explicit TcsmSavedKey(const char* k) : key(k), existed(CVarExists(k)), value(CVarGetInteger(k, 0)) {
    }

    void Restore() const {
        if (existed) {
            CVarSetInteger(key, value);
        } else {
            CVarClear(key);
        }
        ShipInit::Init(key);
    }
};

void TcsmDriveAndFlush(int32_t value) {
    CVarSetInteger(kTcsmKey, value);
    ShipInit::Init(kTcsmKey);
    S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::OnActorUpdate>();
}

struct TcsmScopedStateRestore {
    TcsmSavedKey savedKey;
    u8 savedTimerState;
    f32 savedHeights[kTcsmRows][kTcsmCols];
    u8 savedStates[kTcsmRows][kTcsmCols];

    TcsmScopedStateRestore() : savedKey(kTcsmKey), savedTimerState(gSaveContext.timerStates[TIMER_ID_MINIGAME_2]) {
        memcpy(savedHeights, sTakarayaWallHeights, sizeof(savedHeights));
        memcpy(savedStates, sTakarayaWallStates, sizeof(savedStates));
    }

    ~TcsmScopedStateRestore() {
        memcpy(sTakarayaWallHeights, savedHeights, sizeof(savedHeights));
        memcpy(sTakarayaWallStates, savedStates, sizeof(savedStates));
        gSaveContext.timerStates[TIMER_ID_MINIGAME_2] = savedTimerState;
        savedKey.Restore();
        S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::OnActorUpdate>();
    }
};

int TcsmOpenColForRow(int row) {
    return row % kTcsmCols;
}

void TcsmResetGrid() {
    for (int i = 0; i < kTcsmRows; i++) {
        int openCol = TcsmOpenColForRow(i);
        for (int j = 0; j < kTcsmCols; j++) {
            sTakarayaWallHeights[i][j] = (j == openCol) ? kTcsmOpenHeight : 0.0f;
            sTakarayaWallStates[i][j] = kTcsmSentinelState;
        }
    }
}

void TcsmDispatchFrames(Actor& wall, int frames) {
    for (int f = 0; f < frames; f++) {
        MM_GameHooks_ExecuteOnActorUpdate(&wall);
    }
}

f32 TcsmExpectedTieredHeight(int row) {
    return kTcsmFrontHeight + ((kTcsmBackHeight - kTcsmFrontHeight) * (kTcsmRows - 1 - row) / (kTcsmRows - 1));
}

int TcsmVerifyUntouched(int baseErr) {
    for (int i = 0; i < kTcsmRows; i++) {
        int openCol = TcsmOpenColForRow(i);
        for (int j = 0; j < kTcsmCols; j++) {
            f32 expectedH = (j == openCol) ? kTcsmOpenHeight : 0.0f;
            TCSM_ASSERT(std::fabs(sTakarayaWallHeights[i][j] - expectedH) <= 0.001f, baseErr,
                        "Wall height modified when hook should be inactive");
            TCSM_ASSERT(sTakarayaWallStates[i][j] == kTcsmSentinelState, baseErr + 1,
                        "Wall state modified when hook should be inactive");
        }
    }
    return 0;
}

int TcsmVerifyTiered(int baseErr) {
    for (int i = 0; i < kTcsmRows; i++) {
        int openCol = TcsmOpenColForRow(i);
        f32 expectedH = TcsmExpectedTieredHeight(i);
        for (int j = 0; j < kTcsmCols; j++) {
            if (j == openCol) {
                TCSM_ASSERT(std::fabs(sTakarayaWallHeights[i][j] - kTcsmOpenHeight) <= 0.001f, baseErr,
                            "Open-path cell (-10.0f) height modified in Tiered mode");
                TCSM_ASSERT(sTakarayaWallStates[i][j] == kTcsmSentinelState, baseErr + 1,
                            "Open-path cell (-10.0f) state modified in Tiered mode");
            } else {
                TCSM_ASSERT(std::fabs(sTakarayaWallHeights[i][j] - expectedH) <= 0.01f, baseErr + 2,
                            "Non-negative cell height did not settle to expected tiered value");
                TCSM_ASSERT(sTakarayaWallStates[i][j] == kTcsmStateInactive, baseErr + 3,
                            "Settled cell state was not TAKARAYA_WALL_INACTIVE (0) in Tiered mode");
            }
        }
    }
    return 0;
}

int TcsmRunLegs() {
    Actor wall{};
    wall.id = ACTOR_OBJ_TAKARAYA_WALL;

    // ---- Leg 0: Off (key 0, timer counting) ------------------------------------------------------------------------
    TcsmDriveAndFlush(TREASURE_CHEST_SHOP_MAZE_OFF);
    gSaveContext.timerStates[TIMER_ID_MINIGAME_2] = TIMER_STATE_COUNTING;
    TcsmResetGrid();
    TcsmDispatchFrames(wall, kTcsmSettleFrames);
    if (int rc = TcsmVerifyUntouched(10); rc != 0) {
        return rc;
    }

    // ---- Leg 1: Timer off (key 2, timer OFF) -----------------------------------------------------------------------
    TcsmDriveAndFlush(TREASURE_CHEST_SHOP_MAZE_TIERED);
    gSaveContext.timerStates[TIMER_ID_MINIGAME_2] = TIMER_STATE_OFF;
    TcsmResetGrid();
    TcsmDispatchFrames(wall, kTcsmSettleFrames);
    if (int rc = TcsmVerifyUntouched(20); rc != 0) {
        return rc;
    }

    // ---- Leg 2: Full Height (key 1, timer counting) ----------------------------------------------------------------
    TcsmDriveAndFlush(TREASURE_CHEST_SHOP_MAZE_FULL_HEIGHT);
    gSaveContext.timerStates[TIMER_ID_MINIGAME_2] = TIMER_STATE_COUNTING;
    TcsmResetGrid();

    // Single dispatch from fresh fill: non-negative cells step to 15.0f with rising state (1).
    TcsmDispatchFrames(wall, 1);
    for (int i = 0; i < kTcsmRows; i++) {
        int openCol = TcsmOpenColForRow(i);
        for (int j = 0; j < kTcsmCols; j++) {
            if (j == openCol) {
                TCSM_ASSERT(std::fabs(sTakarayaWallHeights[i][j] - kTcsmOpenHeight) <= 0.001f, 30,
                            "Open-path cell (-10.0f) height modified on first Full Height frame");
                TCSM_ASSERT(sTakarayaWallStates[i][j] == kTcsmSentinelState, 31,
                            "Open-path cell (-10.0f) state modified on first Full Height frame");
            } else {
                TCSM_ASSERT(std::fabs(sTakarayaWallHeights[i][j] - 15.0f) <= 0.01f, 32,
                            "Non-negative cell did not step to 15.0f on first Full Height frame");
                TCSM_ASSERT(sTakarayaWallStates[i][j] == kTcsmStateRising, 33,
                            "Non-negative cell state was not TAKARAYA_WALL_RISING (1) on first Full Height frame");
            }
        }
    }

    // Settle to full 120.0f and inactive state (0).
    TcsmDispatchFrames(wall, kTcsmSettleFrames);
    for (int i = 0; i < kTcsmRows; i++) {
        int openCol = TcsmOpenColForRow(i);
        for (int j = 0; j < kTcsmCols; j++) {
            if (j == openCol) {
                TCSM_ASSERT(std::fabs(sTakarayaWallHeights[i][j] - kTcsmOpenHeight) <= 0.001f, 34,
                            "Open-path cell (-10.0f) height modified after Full Height settle");
                TCSM_ASSERT(sTakarayaWallStates[i][j] == kTcsmSentinelState, 35,
                            "Open-path cell (-10.0f) state modified after Full Height settle");
            } else {
                TCSM_ASSERT(std::fabs(sTakarayaWallHeights[i][j] - kTcsmBackHeight) <= 0.01f, 36,
                            "Non-negative cell did not settle to 120.0f in Full Height mode");
                TCSM_ASSERT(sTakarayaWallStates[i][j] == kTcsmStateInactive, 37,
                            "Settled cell state was not TAKARAYA_WALL_INACTIVE (0) in Full Height mode");
            }
        }
    }

    // ---- Leg 3: Tiered (key 2, timer counting, fresh fill) ---------------------------------------------------------
    TcsmDriveAndFlush(TREASURE_CHEST_SHOP_MAZE_TIERED);
    TcsmResetGrid();
    TcsmDispatchFrames(wall, kTcsmSettleFrames);
    if (int rc = TcsmVerifyTiered(40); rc != 0) {
        return rc;
    }

    // ---- Leg 4: Tiered after Full Height (without fresh fill) ------------------------------------------------------
    TcsmDriveAndFlush(TREASURE_CHEST_SHOP_MAZE_FULL_HEIGHT);
    TcsmResetGrid();
    TcsmDispatchFrames(wall, kTcsmSettleFrames);
    TCSM_ASSERT(std::fabs(sTakarayaWallHeights[kTcsmRows - 1][0] - kTcsmBackHeight) <= 0.01f, 50,
                "Front row did not settle to 120.0f before switching to Tiered");

    TcsmDriveAndFlush(TREASURE_CHEST_SHOP_MAZE_TIERED);
    TcsmDispatchFrames(wall, kTcsmSettleFrames);
    if (int rc = TcsmVerifyTiered(51); rc != 0) {
        return rc;
    }

    return 0;
}

} // namespace

extern "C" int MM_TreasureChestShopMaze1755_RunHeadless(void) {
    TcsmScopedStateRestore guard;
    const int rc = TcsmRunLegs();
    if (rc == 0) {
        printf("[TEST] mm-treasure-chest-shop-maze-1755: PASS\n");
    }
    return rc;
}

#endif // RSBS_SINGLE_EXECUTABLE
