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
 *   (g) No free sub-camera, no control: with all NUM_CAMS slots occupied,
 *       StartControl returns at SUBCAM_NONE without setting INPUT_DISABLED,
 *       clearing unk_6AD, changing activeCamera or changing mainCamera.status.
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
 * Restores gEnhancements.RemoteBombchu (cleared, never stored, when unset),
 * re-runs the registrar under "*", and restores OoT_gPlayState, gGameInfo and
 * the current game. Touches no save memory.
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
    GameInteractor_ExecuteOnActorInit(&sRbcChu);
    GameInteractor_ExecuteOnActorUpdate(&sRbcChu);
    GameInteractor_ExecuteOnActorDestroy(&sRbcChu);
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

void RbcDrainPendingActorUnregistrations(void) {
    sRbcChu.actionFunc = nullptr;
    GameInteractor_ExecuteOnActorInit(&sRbcChu);
    GameInteractor_ExecuteOnActorUpdate(&sRbcChu);
    GameInteractor_ExecuteOnActorDestroy(&sRbcChu);
}

void RbcLegOnPlayDestroy(void) {
    RbcResetState();
    RbcSetKey(false);
    GameInteractor_ExecuteOnPlayDestroy();
    RbcDrainPendingActorUnregistrations();
    const size_t offCount = GameInteractor::RegisteredGameHooks<GameInteractor::OnPlayDestroy>::functions.size();
    RBC_CHECK(offCount == (size_t)1, "(p) off: OnPlayDestroy count=%zu, want 1", offCount);

    RbcSetKey(true);
    GameInteractor_ExecuteOnPlayDestroy();
    const size_t onCount = GameInteractor::RegisteredGameHooks<GameInteractor::OnPlayDestroy>::functions.size();
    RBC_CHECK(onCount == (size_t)1, "(p) on: OnPlayDestroy count=%zu, want 1", onCount);

    RbcSetKey(false);
    GameInteractor_ExecuteOnPlayDestroy();
    RbcDrainPendingActorUnregistrations();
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
    RbcDrainPendingActorUnregistrations();
}

void RbcRunLegs(void) {
    if (!RbcLegRegistration()) {
        return;
    }
    RbcLegKeyGating();
    RbcLegOnPlayDestroy();
    RbcLegNoFreeSubCamera();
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
