/**
 * @file mm_better_owl_warp_menu_test.cpp
 * ROM-free, display-free lock for #1883 (tracker #1754): MM Better Owl Warp Menu (2Ship 2a9dd1da1, upstream PR 1572).
 * CTest label "redship", row MMBetterOwlWarpMenu in CMake/SingleExecutable.cmake,
 * dispatch "mm-better-owl-warp-menu" in src/common/test_runner.cpp.
 *
 * Legs:
 *   1. BetterOwlWarp_NextCursorPoint: directional navigation from CLOCK_TOWN across unlocked statues, first-entry
 *      priority (MILK_ROAD before ZORA_CAPE), zero-stick no-op, out-of-range cursor guard, single-unlocked self-stay,
 *      and Mirrored World left/right flip.
 *   2. BetterOwlWarp_IsCutoffOnSide: off when CVar is 0, edge cutoff at GREAT_BAY_COAST, CLOCK_TOWN cutoff with/without
 *      ZORA_CAPE, zero-stick and out-of-range guards, and Mirrored World right-stick flip.
 *   3. VB_OWL_WARP_MENU_USE_LINEAR_CURSOR hook over calloc'd stand-in PlayState: off leaves true and cursor untouched;
 *      on flips true -> false, moves cursor to ZORA_CAPE, updates cursorSlot/cursorColorSet/cursorShrinkRate; on with
 *      false keeps false and cursor untouched; on with null MM_gPlayState keeps true (guard).
 *   4. KaleidoScope_UpdateWorldMapCursor in PAUSE_STATE_OWL_WARP_SELECT (the z_kaleido_map.c VB wrap): key off takes
 *      the linear branch (Clock Town left -> Snowhead); key on routes through the hook (Clock Town left -> Zora Cape).
 *   Note: HandleBetterOwlWarpMenuNavigation calls Audio_PlaySfx(NA_SE_SY_CURSOR), which only queues a request in a
 *   256-entry static ring (games/mm/src/audio/sfx.c:36, :126-149), so it is safe in a ROM-free row.
 */

#include "global.h"

#include <cstdio>

#if !defined(RSBS_SINGLE_EXECUTABLE)
extern "C" int MM_BetterOwlWarpMenu_RunHeadless(void) {
    printf("[TEST] mm-better-owl-warp-menu: PASS (not applicable outside RSBS_SINGLE_EXECUTABLE)\n");
    return 0;
}
#else

#include <cstdint>
#include <cstdlib>
#include <cstring>

#include <libultraship/bridge/consolevariablebridge.h>
#include <ship/Context.h>

#include "2s2h/GameInteractor/GameInteractor.h"
#include "2s2h/ShipInit.hpp"
#include "mm_game_hooks.h"

extern "C" {
#include "variables.h"
#include "z64pause_menu.h"
#include "z64scene.h"
#include "overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_scope.h"
extern bool BetterOwlWarp_IsCutoffOnSide(s16 cursorPoint, PauseContext* pauseCtx);
extern bool BetterOwlWarp_NextCursorPoint(s16* cursorPoint, PauseContext* pauseCtx);
}

namespace {

#define BOW_ASSERT(cond, code, msg)                                                                              \
    do {                                                                                                         \
        if (!(cond)) {                                                                                           \
            printf("[TEST] FAIL(%d): mm-better-owl-warp-menu: %s (%s:%d)\n", (code), (msg), __FILE__, __LINE__); \
            return (code);                                                                                       \
        }                                                                                                        \
    } while (0)

constexpr const char* kBowCVar = "gEnhancements.Songs.BetterOwlWarpMenu";
constexpr const char* kBowMirrorCVar = "gModes.MirroredWorld.State";

struct BowSavedKey {
    const char* key;
    bool existed;
    int32_t value;

    explicit BowSavedKey(const char* k) : key(k), existed(CVarExists(k)), value(CVarGetInteger(k, 0)) {
    }

    void Restore() const {
        if (existed) {
            CVarSetInteger(key, value);
        } else {
            CVarClear(key);
        }
    }
};

void BowDriveHookKey(int32_t value) {
    CVarSetInteger(kBowCVar, value);
    ShipInit::Init(kBowCVar);
    S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::ShouldVanillaBehavior>();
}

void BowClearHookKey() {
    CVarClear(kBowCVar);
    ShipInit::Init(kBowCVar);
    S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::ShouldVanillaBehavior>();
}

void BowSetLeg1Points(PauseContext* pauseCtx, bool includeMilkRoad) {
    memset(pauseCtx->worldMapPoints, 0, sizeof(pauseCtx->worldMapPoints));
    pauseCtx->worldMapPoints[OWL_WARP_CLOCK_TOWN] = 1;
    pauseCtx->worldMapPoints[OWL_WARP_ZORA_CAPE] = 1;
    pauseCtx->worldMapPoints[OWL_WARP_SNOWHEAD] = 1;
    pauseCtx->worldMapPoints[OWL_WARP_IKANA_CANYON] = 1;
    pauseCtx->worldMapPoints[OWL_WARP_WOODFALL] = 1;
    if (includeMilkRoad) {
        pauseCtx->worldMapPoints[OWL_WARP_MILK_ROAD] = 1;
    }
}

int BowRunLeg1(PauseContext* pauseCtx) {
    CVarClear(kBowMirrorCVar);
    BowSetLeg1Points(pauseCtx, false);

    s16 cursor = OWL_WARP_CLOCK_TOWN;
    pauseCtx->stickAdjX = -31;
    pauseCtx->stickAdjY = 0;
    BOW_ASSERT(BetterOwlWarp_NextCursorPoint(&cursor, pauseCtx), 10, "Leg 1 left did not return true");
    BOW_ASSERT(cursor == OWL_WARP_ZORA_CAPE, 11, "Leg 1 left from Clock Town did not select Zora Cape");

    cursor = OWL_WARP_CLOCK_TOWN;
    pauseCtx->stickAdjX = 31;
    pauseCtx->stickAdjY = 0;
    BOW_ASSERT(BetterOwlWarp_NextCursorPoint(&cursor, pauseCtx), 12, "Leg 1 right did not return true");
    BOW_ASSERT(cursor == OWL_WARP_IKANA_CANYON, 13, "Leg 1 right from Clock Town did not select Ikana Canyon");

    cursor = OWL_WARP_CLOCK_TOWN;
    pauseCtx->stickAdjX = 0;
    pauseCtx->stickAdjY = 31;
    BOW_ASSERT(BetterOwlWarp_NextCursorPoint(&cursor, pauseCtx), 14, "Leg 1 up did not return true");
    BOW_ASSERT(cursor == OWL_WARP_SNOWHEAD, 15, "Leg 1 up from Clock Town did not select Snowhead");

    cursor = OWL_WARP_CLOCK_TOWN;
    pauseCtx->stickAdjX = 0;
    pauseCtx->stickAdjY = -31;
    BOW_ASSERT(BetterOwlWarp_NextCursorPoint(&cursor, pauseCtx), 16, "Leg 1 down did not return true");
    BOW_ASSERT(cursor == OWL_WARP_WOODFALL, 17, "Leg 1 down from Clock Town did not select Woodfall");

    BowSetLeg1Points(pauseCtx, true);
    cursor = OWL_WARP_CLOCK_TOWN;
    pauseCtx->stickAdjX = -31;
    pauseCtx->stickAdjY = 0;
    BOW_ASSERT(BetterOwlWarp_NextCursorPoint(&cursor, pauseCtx), 18, "Leg 1 left+MilkRoad did not return true");
    BOW_ASSERT(cursor == OWL_WARP_MILK_ROAD, 19, "Leg 1 left+MilkRoad did not prefer Milk Road first");

    BowSetLeg1Points(pauseCtx, false);
    cursor = OWL_WARP_CLOCK_TOWN;
    pauseCtx->stickAdjX = 0;
    pauseCtx->stickAdjY = 0;
    BOW_ASSERT(!BetterOwlWarp_NextCursorPoint(&cursor, pauseCtx), 20, "Leg 1 zero stick did not return false");
    BOW_ASSERT(cursor == OWL_WARP_CLOCK_TOWN, 21, "Leg 1 zero stick modified cursor");

    cursor = OWL_WARP_STONE_TOWER + 1;
    pauseCtx->stickAdjX = -31;
    pauseCtx->stickAdjY = 0;
    BOW_ASSERT(!BetterOwlWarp_NextCursorPoint(&cursor, pauseCtx), 22, "Leg 1 out-of-range cursor did not return false");
    BOW_ASSERT(cursor == OWL_WARP_STONE_TOWER + 1, 23, "Leg 1 out-of-range cursor was modified");

    memset(pauseCtx->worldMapPoints, 0, sizeof(pauseCtx->worldMapPoints));
    pauseCtx->worldMapPoints[OWL_WARP_CLOCK_TOWN] = 1;
    cursor = OWL_WARP_CLOCK_TOWN;
    pauseCtx->stickAdjX = -31;
    pauseCtx->stickAdjY = 0;
    BOW_ASSERT(BetterOwlWarp_NextCursorPoint(&cursor, pauseCtx), 24, "Leg 1 single-unlocked did not return true");
    BOW_ASSERT(cursor == OWL_WARP_CLOCK_TOWN, 25, "Leg 1 single-unlocked moved cursor off Clock Town");

    BowSetLeg1Points(pauseCtx, false);
    CVarSetInteger(kBowMirrorCVar, 1);
    cursor = OWL_WARP_CLOCK_TOWN;
    pauseCtx->stickAdjX = -31;
    pauseCtx->stickAdjY = 0;
    BOW_ASSERT(BetterOwlWarp_NextCursorPoint(&cursor, pauseCtx), 26, "Leg 1 mirror left did not return true");
    BOW_ASSERT(cursor == OWL_WARP_IKANA_CANYON, 27, "Leg 1 mirror left did not flip to Ikana Canyon");

    cursor = OWL_WARP_CLOCK_TOWN;
    pauseCtx->stickAdjX = 31;
    pauseCtx->stickAdjY = 0;
    BOW_ASSERT(BetterOwlWarp_NextCursorPoint(&cursor, pauseCtx), 28, "Leg 1 mirror right did not return true");
    BOW_ASSERT(cursor == OWL_WARP_ZORA_CAPE, 29, "Leg 1 mirror right did not flip to Zora Cape");
    CVarClear(kBowMirrorCVar);

    return 0;
}

int BowRunLeg2(PauseContext* pauseCtx) {
    CVarClear(kBowMirrorCVar);
    memset(pauseCtx->worldMapPoints, 0, sizeof(pauseCtx->worldMapPoints));
    pauseCtx->worldMapPoints[OWL_WARP_GREAT_BAY_COAST] = 1;
    pauseCtx->stickAdjX = -31;
    pauseCtx->stickAdjY = 0;

    CVarClear(kBowCVar);
    BOW_ASSERT(!BetterOwlWarp_IsCutoffOnSide(OWL_WARP_GREAT_BAY_COAST, pauseCtx), 30,
               "Leg 2 returned true with BetterOwlWarpMenu off");

    CVarSetInteger(kBowCVar, 1);
    BOW_ASSERT(BetterOwlWarp_IsCutoffOnSide(OWL_WARP_GREAT_BAY_COAST, pauseCtx), 31,
               "Leg 2 Great Bay Coast going left was not cutoff");

    memset(pauseCtx->worldMapPoints, 0, sizeof(pauseCtx->worldMapPoints));
    pauseCtx->worldMapPoints[OWL_WARP_CLOCK_TOWN] = 1;
    pauseCtx->worldMapPoints[OWL_WARP_IKANA_CANYON] = 1;
    BOW_ASSERT(BetterOwlWarp_IsCutoffOnSide(OWL_WARP_CLOCK_TOWN, pauseCtx), 32,
               "Leg 2 Clock Town going left with only Ikana unlocked was not cutoff");

    pauseCtx->worldMapPoints[OWL_WARP_ZORA_CAPE] = 1;
    BOW_ASSERT(!BetterOwlWarp_IsCutoffOnSide(OWL_WARP_CLOCK_TOWN, pauseCtx), 33,
               "Leg 2 Clock Town going left with Zora Cape unlocked should not be cutoff");

    pauseCtx->stickAdjX = 0;
    BOW_ASSERT(!BetterOwlWarp_IsCutoffOnSide(OWL_WARP_GREAT_BAY_COAST, pauseCtx), 34, "Leg 2 zero stick returned true");

    pauseCtx->stickAdjX = -31;
    BOW_ASSERT(!BetterOwlWarp_IsCutoffOnSide(OWL_WARP_STONE_TOWER + 1, pauseCtx), 35,
               "Leg 2 out-of-range cursor returned true");

    memset(pauseCtx->worldMapPoints, 0, sizeof(pauseCtx->worldMapPoints));
    pauseCtx->worldMapPoints[OWL_WARP_CLOCK_TOWN] = 1;
    pauseCtx->worldMapPoints[OWL_WARP_IKANA_CANYON] = 1;
    CVarSetInteger(kBowMirrorCVar, 1);
    pauseCtx->stickAdjX = 31;
    BOW_ASSERT(BetterOwlWarp_IsCutoffOnSide(OWL_WARP_CLOCK_TOWN, pauseCtx), 36,
               "Leg 2 mirror Clock Town going right with only Ikana unlocked was not cutoff");
    CVarClear(kBowMirrorCVar);

    return 0;
}

int BowRunLeg3(PlayState* play) {
    CVarClear(kBowMirrorCVar);
    MM_gPlayState = play;
    PauseContext* pauseCtx = &play->pauseCtx;
    BowSetLeg1Points(pauseCtx, false);
    pauseCtx->cursorPoint[PAUSE_WORLD_MAP] = OWL_WARP_CLOCK_TOWN;
    pauseCtx->stickAdjX = -31;
    pauseCtx->stickAdjY = 0;

    BowClearHookKey();
    BOW_ASSERT(GameInteractor_Should(VB_OWL_WARP_MENU_USE_LINEAR_CURSOR, true), 40,
               "Leg 3 key off altered VB_OWL_WARP_MENU_USE_LINEAR_CURSOR");
    BOW_ASSERT(pauseCtx->cursorPoint[PAUSE_WORLD_MAP] == OWL_WARP_CLOCK_TOWN, 41, "Leg 3 key off moved cursor");

    BowDriveHookKey(1);
    BOW_ASSERT(!GameInteractor_Should(VB_OWL_WARP_MENU_USE_LINEAR_CURSOR, true), 42,
               "Leg 3 key on did not override VB_OWL_WARP_MENU_USE_LINEAR_CURSOR");
    BOW_ASSERT(pauseCtx->cursorPoint[PAUSE_WORLD_MAP] == OWL_WARP_ZORA_CAPE, 43,
               "Leg 3 key on did not move cursor to Zora Cape");
    BOW_ASSERT(pauseCtx->cursorSlot[PAUSE_MAP] == 31 + OWL_WARP_ZORA_CAPE, 44,
               "Leg 3 key on did not update cursorSlot[PAUSE_MAP]");
    BOW_ASSERT(pauseCtx->cursorColorSet == PAUSE_CURSOR_COLOR_SET_BLUE, 45,
               "Leg 3 key on did not set PAUSE_CURSOR_COLOR_SET_BLUE");
    BOW_ASSERT(pauseCtx->cursorShrinkRate == 4.0f, 46, "Leg 3 key on did not set cursorShrinkRate to 4.0f");

    pauseCtx->cursorPoint[PAUSE_WORLD_MAP] = OWL_WARP_CLOCK_TOWN;
    BOW_ASSERT(!GameInteractor_Should(VB_OWL_WARP_MENU_USE_LINEAR_CURSOR, false), 47,
               "Leg 3 key on with vanilla=false returned true");
    BOW_ASSERT(pauseCtx->cursorPoint[PAUSE_WORLD_MAP] == OWL_WARP_CLOCK_TOWN, 48,
               "Leg 3 key on with vanilla=false moved cursor");

    MM_gPlayState = nullptr;
    BOW_ASSERT(GameInteractor_Should(VB_OWL_WARP_MENU_USE_LINEAR_CURSOR, true), 49,
               "Leg 3 null MM_gPlayState guard did not return true");

    return 0;
}

// Leg 4: drive the real call site, KaleidoScope_UpdateWorldMapCursor (z_kaleido_map.c), in
// PAUSE_STATE_OWL_WARP_SELECT. With Mirrored World off and state != PAUSE_STATE_MAIN the first branch short-circuits
// before PauseOwlWarp_IsOwlWarpEnabled, so control reaches the VB_OWL_WARP_MENU_USE_LINEAR_CURSOR wrap. Key off: the
// linear branch walks left from Clock Town to the next unlocked point, Snowhead. Key on: the hook moves the cursor to
// Zora Cape and the linear branch is skipped. Neither path calls MM_KaleidoScope_MoveCursorToSpecialPos.
int BowRunLeg4(PlayState* play) {
    CVarClear(kBowMirrorCVar);
    MM_gPlayState = play;
    PauseContext* pauseCtx = &play->pauseCtx;
    BowSetLeg1Points(pauseCtx, false);
    pauseCtx->state = PAUSE_STATE_OWL_WARP_SELECT;
    pauseCtx->pageIndex = PAUSE_MAP;
    pauseCtx->cursorSpecialPos = 0;

    BowClearHookKey();
    pauseCtx->cursorPoint[PAUSE_WORLD_MAP] = OWL_WARP_CLOCK_TOWN;
    pauseCtx->stickAdjX = -31;
    pauseCtx->stickAdjY = 0;
    KaleidoScope_UpdateWorldMapCursor(play);
    BOW_ASSERT(pauseCtx->cursorPoint[PAUSE_WORLD_MAP] == OWL_WARP_SNOWHEAD, 50,
               "Leg 4 key off: linear owl-warp cursor did not step left from Clock Town to Snowhead");
    BOW_ASSERT(pauseCtx->cursorSlot[PAUSE_MAP] == 31 + OWL_WARP_SNOWHEAD, 51,
               "Leg 4 key off: cursorSlot[PAUSE_MAP] not updated by the linear branch");

    BowDriveHookKey(1);
    pauseCtx->cursorPoint[PAUSE_WORLD_MAP] = OWL_WARP_CLOCK_TOWN;
    pauseCtx->stickAdjX = -31;
    pauseCtx->stickAdjY = 0;
    KaleidoScope_UpdateWorldMapCursor(play);
    BOW_ASSERT(pauseCtx->cursorPoint[PAUSE_WORLD_MAP] == OWL_WARP_ZORA_CAPE, 52,
               "Leg 4 key on: UpdateWorldMapCursor did not route through the Better Owl Warp hook to Zora Cape");
    BOW_ASSERT(pauseCtx->cursorSlot[PAUSE_MAP] == 31 + OWL_WARP_ZORA_CAPE, 53,
               "Leg 4 key on: cursorSlot[PAUSE_MAP] not Zora Cape's");

    pauseCtx->state = PAUSE_STATE_OFF;
    return 0;
}

} // namespace

extern "C" int MM_BetterOwlWarpMenu_RunHeadless(void) {
    printf("[TEST] mm-better-owl-warp-menu: Better Owl Warp Menu (2Ship upstream PR 1572)\n");

    auto ctx = Ship::Context::GetInstance();
    BOW_ASSERT(ctx != nullptr, 1, "Ship::Context singleton missing - run the shared bring-up first");
    BOW_ASSERT(ctx->GetConsoleVariables() != nullptr, 1, "ConsoleVariables missing - the legs read CVars");

    const BowSavedKey savedBowKey(kBowCVar);
    const BowSavedKey savedMirrorKey(kBowMirrorCVar);
    PlayState* const savedPlay = MM_gPlayState;

    PlayState* play = static_cast<PlayState*>(calloc(1, sizeof(PlayState)));
    int rc = 1;
    if (play != nullptr) {
        rc = BowRunLeg1(&play->pauseCtx);
        if (rc == 0) {
            rc = BowRunLeg2(&play->pauseCtx);
        }
        if (rc == 0) {
            rc = BowRunLeg3(play);
        }
        if (rc == 0) {
            rc = BowRunLeg4(play);
        }
    } else {
        printf("[TEST] FAIL(1): mm-better-owl-warp-menu: could not allocate stand-in PlayState\n");
    }

    // ---- Cleanup (runs on pass and on fail) ------------------------------------------------------------------------
    MM_gPlayState = savedPlay;
    savedMirrorKey.Restore();
    savedBowKey.Restore();
    ShipInit::Init(kBowCVar);
    S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::ShouldVanillaBehavior>();
    free(play);

    if (rc != 0) {
        return rc;
    }
    printf("[TEST] mm-better-owl-warp-menu: PASS\n");
    return 0;
}

#endif // RSBS_SINGLE_EXECUTABLE
