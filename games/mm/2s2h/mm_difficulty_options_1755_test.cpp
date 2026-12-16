/**
 * @file mm_difficulty_options_1755_test.cpp
 * ROM-free, display-free lock for #1926 (tracker #1755): Boss Health Multiplier (2Ship upstream PR 1735) and Goron
 * Rolling Spikes Require Shield (2Ship upstream PR 1818).
 * CTest label "redship", row MMDifficultyOptions1755 in CMake/SingleExecutable.cmake,
 * dispatch "mm-difficulty-options-1755" in src/common/test_runner.cpp.
 *
 * Legs (driving production registrars solely through CVarSetInteger / CVarClear + ShipInit::Init; nothing defined by
 * BossHealthMultiplier.cpp, GoronRollingIgnoresMagic.cpp or GoronRollingLenientSpikes.cpp is named here):
 *   B0. Control (off): key 0 leaves all 5 boss ids at 20; records baseline OnActorUpdate bucket counts and
 *       ACTOR_BOSS_04.
 *   B1. Arm: key 1 increments OnActorUpdate bucket count by 1 for each of the 5 boss ids; ACTOR_BOSS_04 is unchanged.
 *   B2. Each boss: key 1 scales 20 -> 25 on first dispatch and keeps 25 on second dispatch; ACTOR_BOSS_04 stays 20.
 *   B3. Every value: keys 1, 2, 3, 4 scale 20 -> 25, 30, 35, 40; out-of-range key 7 clamps to 1x (20).
 *   B4. Refill and destroy: damage (25 -> 10) is not multiplied; a rise (16 -> 20, 24 -> 30) is; destroy erases entry.
 *   B5. Cutscene: PLAYER_STATE1_DEAD skips multiplier (20 -> 20); clearing stateFlags1 scales (20 -> 25).
 *   B6. Departure (RSBS, #1926): an entry left by a boss that was never destroyed (24 -> 30) is dropped by
 *       MM_RetireAbandonedSession, so a new boss at the same address scales 20 -> 25 instead of keeping 20.
 *   G0. Control (off): cleared shield key preserves vanilla charge (0x4000) and spikes (speed 20, A held, R released).
 *   G1. Arm: key 1 raises VB_GORON_ROLL_INCREASE_SPIKE_LEVEL and VB_GORON_ROLL_DISABLE_SPIKE_MODE by 1, consume
 *       unchanged.
 *   G2. Shield alone: gates charge and spike retention on BTN_R without lifting the magic gate (0 magic still fails).
 *   G3. With Ignores Magic: 0 magic charges and keeps spikes when BTN_R is held, refuses when BTN_R is released.
 *   G4. With Lenient Goron Spikes: in both registration orders, 0x2000 charge and speed 6 spikes require BTN_R.
 *   G5. Guards: null MM_gPlayState or null sPlayerControlInput leaves vanilla verdicts; key back to 0 restores vanilla.
 */

#include "global.h"

#include <cstdio>

#if !defined(RSBS_SINGLE_EXECUTABLE)
extern "C" int MM_DifficultyOptions1755_RunHeadless(void) {
    printf("[TEST] mm-difficulty-options-1755: PASS (not applicable outside RSBS_SINGLE_EXECUTABLE)\n");
    return 0;
}
#else

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>

#include <libultraship/bridge/consolevariablebridge.h>
#include <ship/Context.h>

#include "2s2h/GameInteractor/GameInteractor.h"
#include "2s2h/ShipInit.hpp"
#include "mm_game_hooks.h"

extern "C" {
#include "variables.h"
#include "functions.h"
extern Input* sPlayerControlInput;
extern void MM_GameHooks_ExecuteOnActorUpdate(Actor* actor);
extern void MM_RetireAbandonedSession(void);
}

namespace {

#define DOP_ASSERT(cond, code, msg)                                                     \
    do {                                                                                \
        if (!(cond)) {                                                                  \
            printf("[TEST] FAIL(%d): %s (%s:%d)\n", (code), (msg), __FILE__, __LINE__); \
            return (code);                                                              \
        }                                                                               \
    } while (0)

constexpr const char* kDopBossHealthKey = "gEnhancements.DifficultyOptions.BossHealthMultiplier";
constexpr const char* kDopRequireShieldKey = "gEnhancements.Masks.GoronRollingSpikesRequireShield";
constexpr const char* kDopIgnoresMagicKey = "gEnhancements.Masks.GoronRollingIgnoresMagic";
constexpr const char* kDopFastSpikesKey = "gEnhancements.Masks.GoronRollingFastSpikes";
constexpr const char* kDopLenientSpikesKey = "gEnhancements.Masks.GoronRollingLenientSpikes";

constexpr s16 kDopBossIds[] = { ACTOR_BOSS_01, ACTOR_BOSS_HAKUGIN, ACTOR_BOSS_03, ACTOR_BOSS_02, ACTOR_BOSS_07 };

template <typename H> size_t DopSettledCountForId(int32_t forId) {
    S2H::GameHooks::FlushPendingUnregistrations<H>();
    auto& buckets = S2H::GameHooks::Registry<H>::functionsForID;
    auto it = buckets.find(forId);
    return it == buckets.end() ? 0u : it->second.size();
}

struct DopSavedKey {
    const char* key;
    bool existed;
    int32_t value;

    explicit DopSavedKey(const char* k) : key(k), existed(CVarExists(k)), value(CVarGetInteger(k, 0)) {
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

void DopDriveKey(const char* key, int32_t value) {
    CVarSetInteger(key, value);
    ShipInit::Init(key);
}

void DopClearKey(const char* key) {
    CVarClear(key);
    ShipInit::Init(key);
}

Actor DopMakeActor(s16 id, u8 health) {
    Actor a{};
    a.id = id;
    a.colChkInfo.health = health;
    return a;
}

struct DopRollProbe {
    PlayState* play;
    Player* player;
    Input* input;
};

struct DopScopedState {
    std::unique_ptr<uint8_t[]> savedSave;
    PlayState* savedPlay;
    Input* savedInput;
    DopSavedKey savedBossHealthKey;
    DopSavedKey savedRequireShieldKey;
    DopSavedKey savedIgnoresMagicKey;
    DopSavedKey savedFastSpikesKey;
    DopSavedKey savedLenientSpikesKey;
    PlayState* play;
    Player* player;
    Input* input;

    DopScopedState()
        : savedSave(std::make_unique<uint8_t[]>(sizeof(gSaveContext))), savedPlay(MM_gPlayState),
          savedInput(sPlayerControlInput), savedBossHealthKey(kDopBossHealthKey),
          savedRequireShieldKey(kDopRequireShieldKey), savedIgnoresMagicKey(kDopIgnoresMagicKey),
          savedFastSpikesKey(kDopFastSpikesKey), savedLenientSpikesKey(kDopLenientSpikesKey),
          play(static_cast<PlayState*>(calloc(1, sizeof(PlayState)))),
          player(static_cast<Player*>(calloc(1, sizeof(Player)))),
          input(static_cast<Input*>(calloc(1, sizeof(Input)))) {
        memcpy(savedSave.get(), &gSaveContext, sizeof(gSaveContext));
    }

    ~DopScopedState() {
        MM_gPlayState = savedPlay;
        sPlayerControlInput = savedInput;
        memcpy(&gSaveContext, savedSave.get(), sizeof(gSaveContext));
        savedBossHealthKey.Restore();
        savedRequireShieldKey.Restore();
        savedIgnoresMagicKey.Restore();
        savedFastSpikesKey.Restore();
        savedLenientSpikesKey.Restore();
        S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::OnActorUpdate>();
        S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::OnActorDestroy>();
        S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::ShouldVanillaBehavior>();
        free(input);
        free(player);
        free(play);
    }
};

void DopSetMagic(s16 magicState, s8 magic) {
    gSaveContext.magicState = magicState;
    gSaveContext.save.saveInfo.playerData.magic = magic;
}

bool DopIncreaseSpikeLevel(const DopRollProbe& p, s16 rollSpeed, bool holdR) {
    p.player->av2.actionVar2 = rollSpeed;
    p.input->cur.button = holdR ? BTN_R : 0;
    const bool vanilla = (gSaveContext.magicState == MAGIC_STATE_IDLE) &&
                         (gSaveContext.save.saveInfo.playerData.magic >= 2) && (p.player->av2.actionVar2 >= 0x36B0);
    return GameInteractor_Should(VB_GORON_ROLL_INCREASE_SPIKE_LEVEL, vanilla);
}

bool DopDisableSpikeMode(const DopRollProbe& p, f32 speed, bool holdA, bool holdR) {
    p.player->stateFlags3 |= PLAYER_STATE3_80000;
    p.player->av1.actionVar1 = 4;
    p.player->unk_B08 = speed;
    p.input->cur.button = (holdA ? BTN_A : 0) | (holdR ? BTN_R : 0);
    const bool vanilla =
        (p.player->stateFlags3 & PLAYER_STATE3_80000) &&
        (!CHECK_BTN_ALL(p.input->cur.button, BTN_A) || (gSaveContext.save.saveInfo.playerData.magic == 0) ||
         ((p.player->av1.actionVar1 == 4) && (p.player->unk_B08 < 12.0f)));
    return GameInteractor_Should(VB_GORON_ROLL_DISABLE_SPIKE_MODE, vanilla);
}

int DopRunBossLegs(PlayState* play, Player* player) {
    MM_gPlayState = nullptr;

    // B0: Off control.
    DopDriveKey(kDopBossHealthKey, 0);
    for (s16 id : kDopBossIds) {
        Actor a = DopMakeActor(id, 20);
        MM_GameHooks_ExecuteOnActorUpdate(&a);
        DOP_ASSERT(a.colChkInfo.health == 20, 10, "B0: boss health modified while BossHealthMultiplier is 0");
        MM_GameHooks_ExecuteOnActorDestroy(&a);
    }

    constexpr size_t kBossCount = sizeof(kDopBossIds) / sizeof(kDopBossIds[0]);
    size_t baseCounts[kBossCount]{};
    for (size_t i = 0; i < kBossCount; i++) {
        baseCounts[i] = DopSettledCountForId<GameInteractor::OnActorUpdate>(kDopBossIds[i]);
    }
    const size_t baseBoss04Count = DopSettledCountForId<GameInteractor::OnActorUpdate>(ACTOR_BOSS_04);

    // B1: Arm.
    DopDriveKey(kDopBossHealthKey, 1);
    for (size_t i = 0; i < kBossCount; i++) {
        DOP_ASSERT(DopSettledCountForId<GameInteractor::OnActorUpdate>(kDopBossIds[i]) == baseCounts[i] + 1, 11,
                   "B1: BossHealthMultiplier did not arm OnActorUpdate for all 5 boss ids");
    }
    DOP_ASSERT(DopSettledCountForId<GameInteractor::OnActorUpdate>(ACTOR_BOSS_04) == baseBoss04Count, 11,
               "B1: BossHealthMultiplier unexpectedly changed ACTOR_BOSS_04 count");

    // B2: Each boss (and ACTOR_BOSS_04 control).
    for (s16 id : kDopBossIds) {
        Actor a = DopMakeActor(id, 20);
        MM_GameHooks_ExecuteOnActorUpdate(&a);
        DOP_ASSERT(a.colChkInfo.health == 25, 12, "B2: boss health did not scale from 20 to 25 at option 1");
        MM_GameHooks_ExecuteOnActorUpdate(&a);
        DOP_ASSERT(a.colChkInfo.health == 25, 12, "B2: second dispatch re-multiplied boss health");
        MM_GameHooks_ExecuteOnActorDestroy(&a);
    }
    {
        Actor ctrl = DopMakeActor(ACTOR_BOSS_04, 20);
        MM_GameHooks_ExecuteOnActorUpdate(&ctrl);
        DOP_ASSERT(ctrl.colChkInfo.health == 20, 12, "B2: ACTOR_BOSS_04 health modified by BossHealthMultiplier");
        MM_GameHooks_ExecuteOnActorDestroy(&ctrl);
    }

    // B3: Every multiplier option and out-of-range clamp.
    constexpr int32_t kOptionValues[] = { 1, 2, 3, 4, 7 };
    constexpr u8 kExpectedHealths[] = { 25, 30, 35, 40, 20 };
    for (size_t i = 0; i < sizeof(kOptionValues) / sizeof(kOptionValues[0]); i++) {
        DopDriveKey(kDopBossHealthKey, kOptionValues[i]);
        Actor a = DopMakeActor(ACTOR_BOSS_01, 20);
        MM_GameHooks_ExecuteOnActorUpdate(&a);
        DOP_ASSERT(a.colChkInfo.health == kExpectedHealths[i], 13,
                   "B3: BossHealthMultiplier option produced wrong scaled health");
        MM_GameHooks_ExecuteOnActorDestroy(&a);
    }

    // B4: Refill and destroy.
    DopDriveKey(kDopBossHealthKey, 1);
    {
        Actor a = DopMakeActor(ACTOR_BOSS_01, 20);
        MM_GameHooks_ExecuteOnActorUpdate(&a);
        DOP_ASSERT(a.colChkInfo.health == 25, 14, "B4: initial boss health did not scale 20 -> 25");

        a.colChkInfo.health = 10;
        MM_GameHooks_ExecuteOnActorUpdate(&a);
        DOP_ASSERT(a.colChkInfo.health == 10, 14, "B4: damaged boss health (10) was multiplied");

        a.colChkInfo.health = 16;
        MM_GameHooks_ExecuteOnActorUpdate(&a);
        DOP_ASSERT(a.colChkInfo.health == 20, 14, "B4: risen boss health (16) did not scale to 20");

        a.colChkInfo.health = 24;
        MM_GameHooks_ExecuteOnActorUpdate(&a);
        DOP_ASSERT(a.colChkInfo.health == 30, 14, "B4: second rise (24) did not scale to 30");

        MM_GameHooks_ExecuteOnActorDestroy(&a);
        a.colChkInfo.health = 20;
        MM_GameHooks_ExecuteOnActorUpdate(&a);
        DOP_ASSERT(a.colChkInfo.health == 25, 14, "B4: destroyed boss entry was not erased");
        MM_GameHooks_ExecuteOnActorDestroy(&a);
    }

    // B5: Cutscene blocking.
    play->actorCtx.actorLists[ACTORCAT_PLAYER].first = &player->actor;
    player->stateFlags1 = PLAYER_STATE1_DEAD;
    MM_gPlayState = play;
    DopDriveKey(kDopBossHealthKey, 1);
    {
        Actor boss = DopMakeActor(ACTOR_BOSS_02, 20);
        S2H::GameHooks::ExecuteForID<GameInteractor::OnActorUpdate>(ACTOR_BOSS_02, &boss);
        DOP_ASSERT(boss.colChkInfo.health == 20, 15, "B5: boss health scaled while Player_InBlockingCsMode is true");

        player->stateFlags1 = 0;
        S2H::GameHooks::ExecuteForID<GameInteractor::OnActorUpdate>(ACTOR_BOSS_02, &boss);
        DOP_ASSERT(boss.colChkInfo.health == 25, 15, "B5: boss health did not scale once blocking cs flag cleared");
        MM_GameHooks_ExecuteOnActorDestroy(&boss);
    }
    MM_gPlayState = nullptr;

    // B6: Departure. A cross-game departure runs no Destroy; the departure's retire call must drop the entry.
    DopDriveKey(kDopBossHealthKey, 1);
    {
        Actor boss = DopMakeActor(ACTOR_BOSS_07, 24);
        MM_GameHooks_ExecuteOnActorUpdate(&boss);
        DOP_ASSERT(boss.colChkInfo.health == 30, 16, "B6: boss health did not scale 24 -> 30 before the departure");
        MM_RetireAbandonedSession();
        boss.colChkInfo.health = 20;
        MM_GameHooks_ExecuteOnActorUpdate(&boss);
        DOP_ASSERT(boss.colChkInfo.health == 25, 16,
                   "B6: departure left a stale entry; a new boss at the same address kept 20 instead of 25");
        MM_GameHooks_ExecuteOnActorDestroy(&boss);
    }
    return 0;
}

int DopRunGoronLegs(const DopRollProbe& p) {
    MM_gPlayState = p.play;
    sPlayerControlInput = p.input;
    DopDriveKey(kDopFastSpikesKey, 0);
    DopDriveKey(kDopIgnoresMagicKey, 0);
    DopDriveKey(kDopLenientSpikesKey, 0);
    DopSetMagic(MAGIC_STATE_IDLE, 48);

    // G0: Off control.
    DopClearKey(kDopRequireShieldKey);
    DOP_ASSERT(DopIncreaseSpikeLevel(p, 0x4000, false), 20, "G0: off control charge failed");
    DOP_ASSERT(!DopDisableSpikeMode(p, 20.0f, true, false), 20, "G0: off control spikes failed");
    const size_t baseIncrease =
        DopSettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_GORON_ROLL_INCREASE_SPIKE_LEVEL);
    const size_t baseDisable =
        DopSettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_GORON_ROLL_DISABLE_SPIKE_MODE);
    const size_t baseConsume = DopSettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_GORON_ROLL_CONSUME_MAGIC);

    // G1: Arm.
    DopDriveKey(kDopRequireShieldKey, 1);
    const size_t curIncrease =
        DopSettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_GORON_ROLL_INCREASE_SPIKE_LEVEL);
    const size_t curDisable =
        DopSettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_GORON_ROLL_DISABLE_SPIKE_MODE);
    const size_t curConsume = DopSettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_GORON_ROLL_CONSUME_MAGIC);
    DOP_ASSERT(curIncrease == baseIncrease + 1, 21, "G1: VB_GORON_ROLL_INCREASE_SPIKE_LEVEL did not arm");
    DOP_ASSERT(curDisable == baseDisable + 1, 21, "G1: VB_GORON_ROLL_DISABLE_SPIKE_MODE did not arm");
    DOP_ASSERT(curConsume == baseConsume, 21, "G1: VB_GORON_ROLL_CONSUME_MAGIC changed when only RequireShield armed");

    // G2: Shield alone (48 magic, then 0 magic).
    DopSetMagic(MAGIC_STATE_IDLE, 48);
    DOP_ASSERT(!DopIncreaseSpikeLevel(p, 0x4000, false), 22, "G2: charged at 0x4000 with R released");
    DOP_ASSERT(DopIncreaseSpikeLevel(p, 0x4000, true), 22, "G2: failed to charge at 0x4000 with R held");
    DOP_ASSERT(!DopIncreaseSpikeLevel(p, 0x0800, true), 22, "G2: charged at 0x0800 with R held");
    DOP_ASSERT(DopDisableSpikeMode(p, 20.0f, true, false), 22, "G2: spikes stayed out at 20 with R released");
    DOP_ASSERT(!DopDisableSpikeMode(p, 20.0f, true, true), 22, "G2: spikes dropped at 20 with A and R held");
    DOP_ASSERT(DopDisableSpikeMode(p, 20.0f, false, true), 22, "G2: spikes stayed out with A released and R held");

    DopSetMagic(MAGIC_STATE_IDLE, 0);
    DOP_ASSERT(!DopIncreaseSpikeLevel(p, 0x4000, true), 22, "G2: charged with 0 magic");
    DOP_ASSERT(DopDisableSpikeMode(p, 20.0f, true, true), 22, "G2: spikes stayed out with 0 magic");

    // G3: With Ignores Magic (key 1) and 0 magic.
    DopDriveKey(kDopIgnoresMagicKey, 1);
    DopSetMagic(MAGIC_STATE_IDLE, 0);
    DOP_ASSERT(DopIncreaseSpikeLevel(p, 0x4000, true), 23, "G3: failed to charge with Ignores Magic and R held");
    DOP_ASSERT(!DopIncreaseSpikeLevel(p, 0x4000, false), 23, "G3: charged with Ignores Magic and R released");
    DOP_ASSERT(!DopDisableSpikeMode(p, 20.0f, true, true), 23, "G3: spikes dropped with Ignores Magic and A+R held");
    DOP_ASSERT(DopDisableSpikeMode(p, 20.0f, true, false), 23, "G3: spikes stayed with Ignores Magic and R released");

    // G4: With Lenient Goron Spikes (key 1), Ignores Magic 0, 48 magic, in both registration orders.
    DopDriveKey(kDopIgnoresMagicKey, 0);
    DopSetMagic(MAGIC_STATE_IDLE, 48);
    DopDriveKey(kDopLenientSpikesKey, 1);
    for (int order = 0; order < 2; order++) {
        if (order == 0) {
            DopDriveKey(kDopRequireShieldKey, 1);
        } else {
            DopDriveKey(kDopLenientSpikesKey, 1);
        }
        DOP_ASSERT(!DopIncreaseSpikeLevel(p, 0x2000, false), 24, "G4: lenient charged at 0x2000 with R released");
        DOP_ASSERT(DopIncreaseSpikeLevel(p, 0x2000, true), 24, "G4: lenient failed to charge at 0x2000 with R held");
        DOP_ASSERT(DopDisableSpikeMode(p, 6.0f, true, false), 24, "G4: lenient kept spikes at speed 6 with R released");
        DOP_ASSERT(!DopDisableSpikeMode(p, 6.0f, true, true), 24,
                   "G4: lenient dropped spikes at speed 6 with A and R held");
    }

    // G5: Guards.
    DopDriveKey(kDopLenientSpikesKey, 0);
    DopDriveKey(kDopRequireShieldKey, 1);
    DopSetMagic(MAGIC_STATE_IDLE, 48);

    MM_gPlayState = nullptr;
    DOP_ASSERT(DopIncreaseSpikeLevel(p, 0x4000, false), 25,
               "G5: VB_GORON_ROLL_INCREASE_SPIKE_LEVEL altered verdict with null MM_gPlayState");
    DOP_ASSERT(!DopDisableSpikeMode(p, 20.0f, true, false), 25,
               "G5: VB_GORON_ROLL_DISABLE_SPIKE_MODE altered verdict with null MM_gPlayState");

    MM_gPlayState = p.play;
    sPlayerControlInput = nullptr;
    DOP_ASSERT(DopIncreaseSpikeLevel(p, 0x4000, false), 25,
               "G5: VB_GORON_ROLL_INCREASE_SPIKE_LEVEL altered verdict with null sPlayerControlInput");
    DOP_ASSERT(!DopDisableSpikeMode(p, 20.0f, true, false), 25,
               "G5: VB_GORON_ROLL_DISABLE_SPIKE_MODE altered verdict with null sPlayerControlInput");

    sPlayerControlInput = p.input;
    DopDriveKey(kDopRequireShieldKey, 0);
    DOP_ASSERT(DopIncreaseSpikeLevel(p, 0x4000, false), 25, "G5: charge did not return to vanilla after key off");
    DOP_ASSERT(!DopDisableSpikeMode(p, 20.0f, true, false), 25, "G5: spikes did not return to vanilla after key off");
    return 0;
}

} // namespace

extern "C" int MM_DifficultyOptions1755_RunHeadless(void) {
    printf("[TEST] mm-difficulty-options-1755: Boss Health Multiplier and Goron Spikes Require Shield\n");

    auto ctx = Ship::Context::GetInstance();
    DOP_ASSERT(ctx != nullptr, 1, "Ship::Context singleton missing - run the shared bring-up first");
    DOP_ASSERT(ctx->GetConsoleVariables() != nullptr, 1, "ConsoleVariables missing - the registrars read CVars");

    DopScopedState state;
    DOP_ASSERT(state.play != nullptr && state.player != nullptr && state.input != nullptr, 1,
               "could not allocate stand-in PlayState, Player and Input");

    int rc = DopRunBossLegs(state.play, state.player);
    if (rc == 0) {
        rc = DopRunGoronLegs(DopRollProbe{ state.play, state.player, state.input });
    }
    if (rc != 0) {
        return rc;
    }

    printf("[TEST] mm-difficulty-options-1755: PASS (Boss Health Multiplier scales all 5 bosses, clamps option 7, "
           "tracks refills/destroys, respects blocking cs, and forgets every boss at a departure; Goron Spikes Require "
           "Shield gates charge and spikes on BTN_R alone, with Ignores Magic, and with Lenient in either order)\n");
    return 0;
}
#endif
