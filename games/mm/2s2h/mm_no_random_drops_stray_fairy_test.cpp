/**
 * @file mm_no_random_drops_stray_fairy_test.cpp
 * ROM-free, display-free lock for #1919 (tracker #1917): MM No Random Drops stray fairy exception
 * (2Ship 6d9dffcf1, upstream PR 2049).
 * CTest label "redship", row MMNoRandomDropsStrayFairy in CMake/SingleExecutable.cmake,
 * dispatch "mm-no-random-drops-stray-fairy" in src/common/test_runner.cpp.
 *
 * Legs (over a calloc'd stand-in PlayState at SCENE_MITURIN room 0, with NoHeartDrops cleared):
 *   (a) key on, ITEM00_BIG_FAIRY with bit 0x10000 clear: returns true (stray fairy exception).
 *   (b) key on, ITEM00_BIG_FAIRY with bit 0x10000 set: returns false (blocked by NoRandomDrops).
 *   (c) key on, plain ITEM00_RUPEE_GREEN: returns false (hook registered, dispatched, and blocking).
 *   (d) key off, plain ITEM00_RUPEE_GREEN: returns true (hook unregistered when key off).
 *   (e) key on, MM_gPlayState == nullptr, word from (a): returns true without crashing (guard).
 */

#include "global.h"

#include <cstdio>

#if !defined(RSBS_SINGLE_EXECUTABLE)
extern "C" int MM_NoRandomDropsStrayFairy_RunHeadless(void) {
    printf("[TEST] mm-no-random-drops-stray-fairy: PASS (not applicable outside RSBS_SINGLE_EXECUTABLE)\n");
    return 0;
}
#else

#include <cstdint>
#include <cstdlib>

#include <libultraship/bridge/consolevariablebridge.h>
#include <ship/Context.h>

#include "2s2h/GameInteractor/GameInteractor.h"
#include "2s2h/ShipInit.hpp"
#include "mm_game_hooks.h"

extern "C" {
#include "variables.h"
}

namespace {

#define NRD_ASSERT(cond, code, msg)                                                                          \
    do {                                                                                                     \
        if (!(cond)) {                                                                                       \
            printf("[TEST] FAIL(%d): mm-no-random-drops-stray-fairy: %s (%s:%d)\n", (code), (msg), __FILE__, \
                   __LINE__);                                                                                \
            return (code);                                                                                   \
        }                                                                                                    \
    } while (0)

constexpr const char* kNrdCVar = "gEnhancements.DifficultyOptions.NoRandomDrops";
constexpr const char* kNrdNoHeartDropsCVar = "gEnhancements.NoHeartDrops";

struct NrdSavedKey {
    const char* key;
    bool existed;
    int32_t value;

    explicit NrdSavedKey(const char* k) : key(k), existed(CVarExists(k)), value(CVarGetInteger(k, 0)) {
    }

    void Restore() const {
        if (existed) {
            CVarSetInteger(key, value);
        } else {
            CVarClear(key);
        }
    }
};

void NrdDriveHookKey(const char* key, int32_t value) {
    CVarSetInteger(key, value);
    ShipInit::Init(key);
    S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::ShouldVanillaBehavior>();
}

void NrdClearHookKey(const char* key) {
    CVarClear(key);
    ShipInit::Init(key);
    S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::ShouldVanillaBehavior>();
}

int NrdRunLegs(PlayState* play) {
    NrdClearHookKey(kNrdNoHeartDropsCVar);

    play->sceneId = SCENE_MITURIN;
    play->roomCtx.curRoom.num = 0;
    MM_gPlayState = play;

    NrdDriveHookKey(kNrdCVar, 1);

    Vec3f pos = { 0.0f, 0.0f, 0.0f };
    const u32 strayFairyWord = static_cast<u32>(ITEM00_BIG_FAIRY | (0x05 << 8));
    const u32 bigFairyBit10000Word = static_cast<u32>(0x10000 | ITEM00_BIG_FAIRY | (0x05 << 8));
    const u32 rupeeWord = static_cast<u32>(ITEM00_RUPEE_GREEN);

    // (a) key on, ITEM00_BIG_FAIRY with bit 0x10000 clear: stray fairy allowed.
    NRD_ASSERT(GameInteractor_Should(VB_DROP_COLLECTIBLE, true, pos, strayFairyWord), 10,
               "Leg (a): key on blocked ITEM00_BIG_FAIRY with bit 0x10000 clear");

    // (b) key on, ITEM00_BIG_FAIRY with bit 0x10000 set: still blocked.
    NRD_ASSERT(!GameInteractor_Should(VB_DROP_COLLECTIBLE, true, pos, bigFairyBit10000Word), 11,
               "Leg (b): key on did not block ITEM00_BIG_FAIRY with bit 0x10000 set");

    // (c) key on, plain ITEM00_RUPEE_GREEN: blocked.
    NRD_ASSERT(!GameInteractor_Should(VB_DROP_COLLECTIBLE, true, pos, rupeeWord), 12,
               "Leg (c): key on did not block ITEM00_RUPEE_GREEN");

    // (d) key off, plain ITEM00_RUPEE_GREEN: allowed.
    NrdClearHookKey(kNrdCVar);
    NRD_ASSERT(GameInteractor_Should(VB_DROP_COLLECTIBLE, true, pos, rupeeWord), 13,
               "Leg (d): key off still blocked ITEM00_RUPEE_GREEN");

    // (e) key on, MM_gPlayState == nullptr, word from (a): guard returns true without crash.
    NrdDriveHookKey(kNrdCVar, 1);
    MM_gPlayState = nullptr;
    NRD_ASSERT(GameInteractor_Should(VB_DROP_COLLECTIBLE, true, pos, strayFairyWord), 14,
               "Leg (e): null MM_gPlayState guard did not return true");
    MM_gPlayState = play;

    return 0;
}

} // namespace

extern "C" int MM_NoRandomDropsStrayFairy_RunHeadless(void) {
    printf("[TEST] mm-no-random-drops-stray-fairy: No Random Drops stray fairy exception (2Ship upstream PR 2049)\n");

    auto ctx = Ship::Context::GetInstance();
    NRD_ASSERT(ctx != nullptr, 1, "Ship::Context singleton missing - run the shared bring-up first");
    NRD_ASSERT(ctx->GetConsoleVariables() != nullptr, 1, "ConsoleVariables missing - the legs read CVars");

    const NrdSavedKey savedNrdKey(kNrdCVar);
    const NrdSavedKey savedNoHeartDropsKey(kNrdNoHeartDropsCVar);
    PlayState* const savedPlay = MM_gPlayState;

    PlayState* play = static_cast<PlayState*>(calloc(1, sizeof(PlayState)));
    int rc = 1;
    if (play != nullptr) {
        rc = NrdRunLegs(play);
    } else {
        printf("[TEST] FAIL(1): mm-no-random-drops-stray-fairy: could not allocate stand-in PlayState\n");
    }

    // ---- Cleanup (runs on pass and on fail) ------------------------------------------------------------------------
    MM_gPlayState = savedPlay;
    savedNoHeartDropsKey.Restore();
    ShipInit::Init(kNrdNoHeartDropsCVar);
    savedNrdKey.Restore();
    ShipInit::Init(kNrdCVar);
    S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::ShouldVanillaBehavior>();
    free(play);

    if (rc != 0) {
        return rc;
    }
    printf("[TEST] mm-no-random-drops-stray-fairy: PASS\n");
    return 0;
}

#endif // RSBS_SINGLE_EXECUTABLE
