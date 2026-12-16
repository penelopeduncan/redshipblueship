/**
 * @file oot_remote_bombchu_test.cpp
 * ROM-free, display-free lock for #1921 (Remote Bombchu for Ocarina of Time:
 * upstream PR 6136 and upstream PR 7108). CTest label "redship", row
 * OoTRemoteBombchu in CMake/SingleExecutable.cmake, dispatch
 * "oot-remote-bombchu" in src/common/test_runner.cpp.
 *
 * WHAT IT DRIVES. Sets aside the live hook maps and pending-unregister queues
 * for OnActorInit, OnActorUpdate, OnActorDestroy and OnPlayDestroy, then
 * drives Enhancements/Items/RemoteBombchu.cpp's ShipInit registrar and hook
 * handlers against zeroed static PlayState, Player and EnBomChu fixtures.
 *
 * THE LEGS.
 *   (r) Registration: RemoteBombchu.cpp appears once under "*" and once under
 *       gEnhancements.RemoteBombchu in ShipInit's map.
 *   (a) Key gating: cleared -> ACTOR_EN_BOM_CHU buckets empty for OnActorInit,
 *       OnActorUpdate and OnActorDestroy; set to 1 -> each holds 1; cleared and
 *       dispatched once -> each bucket is empty again.
 *   (p) OnPlayDestroy: registered unconditionally (upstream PR 7108), both with
 *       the key cleared and with the key set to 1.
 *   (g) No free sub-camera, no control: if StartControl is reached with all
 *       NUM_CAMS slots occupied, it changes nothing (no INPUT_DISABLED, unk_6AD,
 *       activeCamera, mainCamera.status or cameraPtrs change). Alone this leg
 *       cannot tell "reached" from "returned earlier"; (s) proves the reach.
 *   (d) [RSBS #1921] Departure: control seeded active (Bombchu, sub-camera 1)
 *       with OoT_gPlayState NULL, as OoT_Game_Suspend leaves it, is cleared by
 *       OoT_RetireAbandonedSession, which touches no Play.
 *   (s) [RSBS #1921] The first moving Bombchu after (d) reaches StartControl:
 *       with a free sub-camera slot, OnActorInit then OnActorUpdate (A pressed,
 *       so control is handed back before UpdateCamera) clears unk_6AD (only
 *       StartControl writes it) and creates sub-camera 1, then StopControl clears
 *       it, makes the main camera active again and leaves input enabled.
 *   (o) [RSBS #1921] Option off with control active: while Majora's Mask is the
 *       current game the registrar only clears the state and leaves a non-NULL
 *       OoT_gPlayState untouched; while OoT runs it stops control on that Play
 *       (upstream PR 7108).
 *   (t) [RSBS #1921] OnPlayDestroy with control active and no Player stops
 *       control on the Play without a crash (upstream PR 7108's NULL guard).
 *
 * WHAT THE RESTORE DOES NOT DO. COND_HOOK and COND_ID_HOOK keep a
 * function-static hookId (GameInteractor.h:164-181). If Ocarina of Time's
 * registrars ran before the row (ShipInit::InitAll, OTRGlobals.cpp:2213, in a
 * process that booted the game first), the boot-time OnPlayDestroy id is in
 * the real map; the row's re-runs inside the aside queue its unregistration
 * into the set-aside queue and overwrite hookId, so after the swap back the
 * real map holds the boot-time handler beside the re-armed one. It is harmless
 * (the handler returns at once while no control is active) and a plain
 * --test oot-remote-bombchu run never calls InitAll, so it does not happen
 * there.
 *
 * (d) runs the real OoT_RetireAbandonedSession, which also resets ActorDB
 * entries with clients and drops ObjectExtension entries (none exist in a plain
 * --test run). (s) runs the real OoT_Camera_Init on the fixture: it writes the
 * camera module's statics (re-seeded by the next real Camera_Init) and clears
 * the once-only constants latch, which the row re-arms afterwards.
 *
 * Restores gEnhancements.RemoteBombchu (cleared, never stored, when unset),
 * re-runs the registrar under "*", and restores the control state,
 * OoT_gPlayState, gGameInfo and the current game. Touches no save memory.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

// At file scope, not inside an extern "C" block: z64.h includes <memory>
// under C++ (see oot_shared_kokiri_sword_test.cpp).
#include <z64.h>
#include "variables.h"
#include "macros.h"

#include "context.h"
#include "soh/ShipInit.hpp"
#include "soh/cvar_prefixes.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <utility>

extern "C" {
#include "src/overlays/actors/ovl_En_Bom_Chu/z_en_bom_chu.h"
extern PlayState* OoT_gPlayState;
void OoT_EnBomChu_Move(EnBomChu* chu, PlayState* play);
// GameExports_SingleExe.cpp: the departure's retire (#750), which clears the control (#1921).
void OoT_RetireAbandonedSession(void);
// RemoteBombchu.cpp: seed and read the control state.
void OoT_RemoteBombchu_SetStateForTest(void* chu, s16 subCamId, s32 active);
s32 OoT_RemoteBombchu_StateForTest(void** chu, s16* subCamId);
// z_camera.c: re-arm the once-only constants latch that (s)'s OoT_Camera_Init clears.
void OoT_Camera_InvalidateRegs(void);
}

namespace {

int sRbcFailures = 0;

#define RBC_CHECK(cond, ...)                              \
    do {                                                  \
        if (!(cond)) {                                    \
            printf("[TEST] FAIL (oot-remote-bombchu): "); \
            printf(__VA_ARGS__);                          \
            printf(" (%s:%d)\n", __FILE__, __LINE__);     \
            sRbcFailures++;                               \
        }                                                 \
    } while (0)

const char* const kRbcKey = CVAR_ENHANCEMENT("RemoteBombchu");
const char* const kRbcFile = "RemoteBombchu.cpp";

PlayState sRbcPlay;
Player sRbcPlayer;
EnBomChu sRbcChu;
GameInfo sRbcGameInfo;

template <typename H> struct RbcHooksAside {
    using Hooks = GameInteractor::RegisteredGameHooks<H>;
    decltype(Hooks::functions) functions;
    decltype(Hooks::functionsForID) forId;
    decltype(Hooks::functionsForPtr) forPtr;
    decltype(Hooks::functionsForFilter) filters;
    using Pending = GameInteractor::HooksToUnregister<H>;
    decltype(Pending::hooks) pending;
    decltype(Pending::hooksForID) pendingForId;
    decltype(Pending::hooksForPtr) pendingForPtr;
    decltype(Pending::hooksForFilter) pendingFilters;

    RbcHooksAside() {
        Swap();
    }
    ~RbcHooksAside() {
        Swap();
    }
    RbcHooksAside(const RbcHooksAside&) = delete;
    RbcHooksAside& operator=(const RbcHooksAside&) = delete;

    void Swap() {
        functions.swap(Hooks::functions);
        forId.swap(Hooks::functionsForID);
        forPtr.swap(Hooks::functionsForPtr);
        filters.swap(Hooks::functionsForFilter);
        pending.swap(Pending::hooks);
        pendingForId.swap(Pending::hooksForID);
        pendingForPtr.swap(Pending::hooksForPtr);
        pendingFilters.swap(Pending::hooksForFilter);
    }
};

bool RbcIsSite(const ShipInitEntry& entry, const char* want) {
    const std::string file = entry.registeredAt.file_name();
    const size_t n = strlen(want);
    if (file.size() < n || file.compare(file.size() - n, n, want) != 0) {
        return false;
    }
    return file.size() == n || file[file.size() - n - 1] == '/' || file[file.size() - n - 1] == '\\';
}

int RbcCountRegistrars(const char* key, const char* file) {
    const auto& all = ShipInit::GetAll();
    const auto it = all.find(key);
    if (it == all.end()) {
        return 0;
    }
    int found = 0;
    for (const auto& entry : it->second) {
        if (RbcIsSite(entry, file)) {
            found++;
        }
    }
    return found;
}

void RbcRunRegistrar(const char* key, const char* file) {
    const auto& all = ShipInit::GetAll();
    const auto it = all.find(key);
    if (it == all.end()) {
        return;
    }
    for (const auto& entry : it->second) {
        if (RbcIsSite(entry, file)) {
            entry.initFunc();
        }
    }
}

void RbcSetKey(bool on) {
    if (on) {
        CVarSetInteger(kRbcKey, 1);
    } else {
        CVarClear(kRbcKey);
    }
    RbcRunRegistrar(kRbcKey, kRbcFile);
}

// Unregistering is deferred: a hook leaves its bucket at the next dispatch of its type and id.
void RbcFlushActorHooks(void) {
    GameInteractor_ExecuteOnActorInit(&sRbcChu);
    GameInteractor_ExecuteOnActorUpdate(&sRbcChu);
    GameInteractor_ExecuteOnActorDestroy(&sRbcChu);
}

template <typename H> size_t RbcIdHookCount(int32_t id) {
    const auto& buckets = GameInteractor::RegisteredGameHooks<H>::functionsForID;
    const auto it = buckets.find(id);
    return it == buckets.end() ? (size_t)0 : it->second.size();
}

void RbcResetState(void) {
    memset(&sRbcPlay, 0, sizeof(sRbcPlay));
    memset(&sRbcPlayer, 0, sizeof(sRbcPlayer));
    memset(&sRbcChu, 0, sizeof(sRbcChu));
    sRbcChu.actor.id = ACTOR_EN_BOM_CHU;
    sRbcPlay.actorCtx.actorLists[ACTORCAT_PLAYER].head = &sRbcPlayer.actor;
}

bool RbcLegRegistration(void) {
    const int starCount = RbcCountRegistrars("*", kRbcFile);
    const int keyCount = RbcCountRegistrars(kRbcKey, kRbcFile);
    RBC_CHECK(starCount == 1, "(r) %s under \"*\": got %d, want 1", kRbcFile, starCount);
    RBC_CHECK(keyCount == 1, "(r) %s under %s: got %d, want 1", kRbcFile, kRbcKey, keyCount);
    return starCount == 1 && keyCount == 1;
}

void RbcLegKeyGating(void) {
    RbcResetState();
    RbcSetKey(false);
    RBC_CHECK(RbcIdHookCount<GameInteractor::OnActorInit>(ACTOR_EN_BOM_CHU) == (size_t)0,
              "(a) off: OnActorInit count=%zu, want 0", RbcIdHookCount<GameInteractor::OnActorInit>(ACTOR_EN_BOM_CHU));
    RBC_CHECK(RbcIdHookCount<GameInteractor::OnActorUpdate>(ACTOR_EN_BOM_CHU) == (size_t)0,
              "(a) off: OnActorUpdate count=%zu, want 0",
              RbcIdHookCount<GameInteractor::OnActorUpdate>(ACTOR_EN_BOM_CHU));
    RBC_CHECK(RbcIdHookCount<GameInteractor::OnActorDestroy>(ACTOR_EN_BOM_CHU) == (size_t)0,
              "(a) off: OnActorDestroy count=%zu, want 0",
              RbcIdHookCount<GameInteractor::OnActorDestroy>(ACTOR_EN_BOM_CHU));

    RbcSetKey(true);
    RBC_CHECK(RbcIdHookCount<GameInteractor::OnActorInit>(ACTOR_EN_BOM_CHU) == (size_t)1,
              "(a) on: OnActorInit count=%zu, want 1", RbcIdHookCount<GameInteractor::OnActorInit>(ACTOR_EN_BOM_CHU));
    RBC_CHECK(RbcIdHookCount<GameInteractor::OnActorUpdate>(ACTOR_EN_BOM_CHU) == (size_t)1,
              "(a) on: OnActorUpdate count=%zu, want 1",
              RbcIdHookCount<GameInteractor::OnActorUpdate>(ACTOR_EN_BOM_CHU));
    RBC_CHECK(RbcIdHookCount<GameInteractor::OnActorDestroy>(ACTOR_EN_BOM_CHU) == (size_t)1,
              "(a) on: OnActorDestroy count=%zu, want 1",
              RbcIdHookCount<GameInteractor::OnActorDestroy>(ACTOR_EN_BOM_CHU));

    RbcSetKey(false);
    RbcFlushActorHooks();
    RBC_CHECK(RbcIdHookCount<GameInteractor::OnActorInit>(ACTOR_EN_BOM_CHU) == (size_t)0,
              "(a) after clear+dispatch: OnActorInit count=%zu, want 0",
              RbcIdHookCount<GameInteractor::OnActorInit>(ACTOR_EN_BOM_CHU));
    RBC_CHECK(RbcIdHookCount<GameInteractor::OnActorUpdate>(ACTOR_EN_BOM_CHU) == (size_t)0,
              "(a) after clear+dispatch: OnActorUpdate count=%zu, want 0",
              RbcIdHookCount<GameInteractor::OnActorUpdate>(ACTOR_EN_BOM_CHU));
    RBC_CHECK(RbcIdHookCount<GameInteractor::OnActorDestroy>(ACTOR_EN_BOM_CHU) == (size_t)0,
              "(a) after clear+dispatch: OnActorDestroy count=%zu, want 0",
              RbcIdHookCount<GameInteractor::OnActorDestroy>(ACTOR_EN_BOM_CHU));
}

void RbcLegOnPlayDestroy(void) {
    RbcResetState();
    RbcSetKey(false);
    GameInteractor_ExecuteOnPlayDestroy();
    const size_t offCount = GameInteractor::RegisteredGameHooks<GameInteractor::OnPlayDestroy>::functions.size();
    RBC_CHECK(offCount == (size_t)1, "(p) off: OnPlayDestroy count=%zu, want 1", offCount);

    RbcSetKey(true);
    GameInteractor_ExecuteOnPlayDestroy();
    const size_t onCount = GameInteractor::RegisteredGameHooks<GameInteractor::OnPlayDestroy>::functions.size();
    RBC_CHECK(onCount == (size_t)1, "(p) on: OnPlayDestroy count=%zu, want 1", onCount);

    RbcSetKey(false);
    GameInteractor_ExecuteOnPlayDestroy();
    RbcFlushActorHooks();
}

void RbcLegNoFreeSubCamera(void) {
    RbcResetState();
    RbcSetKey(true);
    const size_t updateCount = RbcIdHookCount<GameInteractor::OnActorUpdate>(ACTOR_EN_BOM_CHU);
    RBC_CHECK(updateCount == (size_t)1, "(g) precondition: OnActorUpdate count=%zu, want 1", updateCount);
    if (updateCount != (size_t)1) {
        RbcSetKey(false);
        return;
    }

    sRbcPlay.cameraPtrs[0] = &sRbcPlay.mainCamera;
    for (int i = 1; i < NUM_CAMS; i++) {
        sRbcPlay.cameraPtrs[i] = &sRbcPlay.subCameras[i - 1];
    }
    sRbcPlay.mainCamera.setting = CAM_SET_NORMAL0;
    sRbcPlayer.unk_6AD = 2;
    sRbcChu.actionFunc = OoT_EnBomChu_Move;

    GameInteractor_ExecuteOnActorInit(&sRbcChu);
    GameInteractor_ExecuteOnActorUpdate(&sRbcChu);

    RBC_CHECK(sRbcPlayer.unk_6AD == 2, "(g) unk_6AD=%u, want 2", (unsigned)sRbcPlayer.unk_6AD);
    RBC_CHECK((sRbcPlayer.stateFlags1 & PLAYER_STATE1_INPUT_DISABLED) == 0, "(g) INPUT_DISABLED set (stateFlags1=0x%X)",
              (unsigned)sRbcPlayer.stateFlags1);
    RBC_CHECK(sRbcPlay.activeCamera == 0, "(g) activeCamera=%d, want 0", (int)sRbcPlay.activeCamera);
    RBC_CHECK(sRbcPlay.mainCamera.status == 0, "(g) mainCamera.status=%d, want 0", (int)sRbcPlay.mainCamera.status);
    RBC_CHECK(sRbcPlay.cameraPtrs[0] == &sRbcPlay.mainCamera, "(g) cameraPtrs[0] changed");
    for (int i = 1; i < NUM_CAMS; i++) {
        RBC_CHECK(sRbcPlay.cameraPtrs[i] == &sRbcPlay.subCameras[i - 1], "(g) cameraPtrs[%d] changed", i);
    }

    GameInteractor_ExecuteOnActorDestroy(&sRbcChu);
    RbcSetKey(false);
}

// Fixture for control already active on sub-camera 1: main camera waiting, Link's input disabled.
void RbcSeedActiveControl(void) {
    RbcResetState();
    sRbcPlay.cameraPtrs[MAIN_CAM] = &sRbcPlay.mainCamera;
    sRbcPlay.mainCamera.setting = CAM_SET_NORMAL0;
    sRbcPlay.mainCamera.status = CAM_STAT_WAIT;
    sRbcPlay.cameraPtrs[1] = &sRbcPlay.subCameras[0];
    sRbcPlay.subCameras[0].status = CAM_STAT_ACTIVE;
    sRbcPlay.activeCamera = 1;
    sRbcPlayer.stateFlags1 = PLAYER_STATE1_INPUT_DISABLED;
    OoT_RemoteBombchu_SetStateForTest(&sRbcChu, 1, 1);
}

void RbcCheckStateCleared(const char* leg) {
    void* chu = &sRbcChu;
    s16 subCamId = 1;
    const s32 active = OoT_RemoteBombchu_StateForTest(&chu, &subCamId);
    RBC_CHECK(active == 0, "(%s) isActive=%d, want 0", leg, (int)active);
    RBC_CHECK(chu == nullptr, "(%s) activeChu not cleared", leg);
    RBC_CHECK(subCamId == SUBCAM_NONE, "(%s) subCamId=%d, want SUBCAM_NONE", leg, (int)subCamId);
}

// The fixture's Play as RbcSeedActiveControl left it (nothing touched it).
void RbcCheckPlayUntouched(const char* leg) {
    RBC_CHECK((sRbcPlayer.stateFlags1 & PLAYER_STATE1_INPUT_DISABLED) != 0, "(%s) INPUT_DISABLED cleared", leg);
    RBC_CHECK(sRbcPlay.cameraPtrs[1] == &sRbcPlay.subCameras[0], "(%s) cameraPtrs[1] changed", leg);
    RBC_CHECK(sRbcPlay.activeCamera == 1, "(%s) activeCamera=%d, want 1", leg, (int)sRbcPlay.activeCamera);
    RBC_CHECK(sRbcPlay.mainCamera.status == CAM_STAT_WAIT, "(%s) mainCamera.status=%d, want CAM_STAT_WAIT", leg,
              (int)sRbcPlay.mainCamera.status);
}

// StopControl ran on the fixture's Play: sub-camera 1 cleared, main camera active, input enabled.
void RbcCheckStoppedOnPlay(const char* leg) {
    RBC_CHECK((sRbcPlayer.stateFlags1 & PLAYER_STATE1_INPUT_DISABLED) == 0, "(%s) INPUT_DISABLED still set", leg);
    RBC_CHECK(sRbcPlay.cameraPtrs[1] == nullptr, "(%s) cameraPtrs[1] not cleared", leg);
    RBC_CHECK(sRbcPlay.activeCamera == MAIN_CAM, "(%s) activeCamera=%d, want MAIN_CAM", leg,
              (int)sRbcPlay.activeCamera);
    RBC_CHECK(sRbcPlay.mainCamera.status == CAM_STAT_ACTIVE, "(%s) mainCamera.status=%d, want CAM_STAT_ACTIVE", leg,
              (int)sRbcPlay.mainCamera.status);
}

void RbcLegDeparture(void) {
    RbcSeedActiveControl();
    OoT_gPlayState = nullptr;
    OoT_RetireAbandonedSession();
    OoT_gPlayState = &sRbcPlay;
    RbcCheckStateCleared("d");
    RbcCheckPlayUntouched("d");
}

void RbcLegStartControlReached(void) {
    RbcResetState();
    RbcSetKey(true);
    sRbcPlay.cameraPtrs[MAIN_CAM] = &sRbcPlay.mainCamera;
    sRbcPlay.mainCamera.setting = CAM_SET_NORMAL0;
    sRbcPlayer.unk_6AD = 2;
    sRbcChu.actionFunc = OoT_EnBomChu_Move;
    sRbcPlay.state.input[0].press.button = BTN_A;

    GameInteractor_ExecuteOnActorInit(&sRbcChu);
    GameInteractor_ExecuteOnActorUpdate(&sRbcChu);
    OoT_Camera_InvalidateRegs();

    RBC_CHECK(sRbcPlayer.unk_6AD == 0, "(s) unk_6AD=%u, want 0 (StartControl not reached)",
              (unsigned)sRbcPlayer.unk_6AD);
    RBC_CHECK(sRbcPlay.subCameras[0].play == &sRbcPlay, "(s) sub-camera 1 was never created");
    RBC_CHECK(sRbcPlay.subCameras[0].status == CAM_STAT_UNK100, "(s) sub-camera 1 status=0x%X, want CAM_STAT_UNK100",
              (unsigned)sRbcPlay.subCameras[0].status);
    RbcCheckStoppedOnPlay("s");
    RbcCheckStateCleared("s");

    GameInteractor_ExecuteOnActorDestroy(&sRbcChu);
    RbcSetKey(false);
}

void RbcLegOptionOff(void) {
    RbcSetKey(true);
    RbcSeedActiveControl();
    Context_SetCurrentGame(GAME_MM);
    RbcSetKey(false);
    Context_SetCurrentGame(GAME_OOT);
    RbcCheckStateCleared("o, Majora's Mask running");
    RbcCheckPlayUntouched("o, Majora's Mask running");

    RbcSetKey(true);
    RbcSeedActiveControl();
    RbcSetKey(false);
    RbcCheckStateCleared("o, OoT running");
    RbcCheckStoppedOnPlay("o, OoT running");
}

void RbcLegTeardownNoPlayer(void) {
    RbcSetKey(false);
    RbcSeedActiveControl();
    sRbcPlay.actorCtx.actorLists[ACTORCAT_PLAYER].head = nullptr;
    GameInteractor_ExecuteOnPlayDestroy();
    RbcCheckStateCleared("t");
    RBC_CHECK(sRbcPlay.cameraPtrs[1] == nullptr, "(t) cameraPtrs[1] not cleared");
    RBC_CHECK(sRbcPlay.mainCamera.status == CAM_STAT_ACTIVE, "(t) mainCamera.status=%d, want CAM_STAT_ACTIVE",
              (int)sRbcPlay.mainCamera.status);
}

void RbcRunLegs(void) {
    if (!RbcLegRegistration()) {
        return;
    }
    RbcLegKeyGating();
    RbcLegOnPlayDestroy();
    RbcLegNoFreeSubCamera();
    RbcLegDeparture();
    RbcLegStartControlReached();
    RbcLegOptionOff();
    RbcLegTeardownNoPlayer();
}

} // namespace

extern "C" int OoT_RemoteBombchu_RunHeadless(void) {
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    const GameId prevGame = Context_GetCurrentGame();
    PlayState* const prevPlay = OoT_gPlayState;
    GameInfo* const prevGameInfo = gGameInfo;
    const int savedKey = CVarGetInteger(kRbcKey, 0);
    void* savedChu = nullptr;
    s16 savedSubCamId = SUBCAM_NONE;
    const s32 savedActive = OoT_RemoteBombchu_StateForTest(&savedChu, &savedSubCamId);

    Context_SetCurrentGame(GAME_OOT);
    OoT_gPlayState = &sRbcPlay;
    memset(&sRbcGameInfo, 0, sizeof(sRbcGameInfo));
    gGameInfo = &sRbcGameInfo;
    sRbcFailures = 0;

    {
        RbcHooksAside<GameInteractor::OnActorInit> actorInitAside;
        RbcHooksAside<GameInteractor::OnActorUpdate> actorUpdateAside;
        RbcHooksAside<GameInteractor::OnActorDestroy> actorDestroyAside;
        RbcHooksAside<GameInteractor::OnPlayDestroy> playDestroyAside;

        RbcRunLegs();
    }

    if (savedKey != 0) {
        CVarSetInteger(kRbcKey, savedKey);
    } else {
        CVarClear(kRbcKey);
    }
    RbcRunRegistrar("*", kRbcFile);
    OoT_RemoteBombchu_SetStateForTest(savedChu, savedSubCamId, savedActive);
    OoT_gPlayState = prevPlay;
    gGameInfo = prevGameInfo;
    Context_SetCurrentGame(prevGame);

    if (sRbcFailures != 0) {
        printf("[TEST] FAIL (oot-remote-bombchu): %d failure(s)\n", sRbcFailures);
        return 1;
    }
    printf("[TEST] oot-remote-bombchu: PASS\n");
    return 0;
}

#endif // RSBS_SINGLE_EXECUTABLE
