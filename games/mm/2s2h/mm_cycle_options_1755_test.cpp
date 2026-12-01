/**
 * @file mm_cycle_options_1755_test.cpp
 *
 * ROM-free, display-free lock for #1850 (tracker #1755): three Majora's Mask Time Cycle options backported from
 * 2Ship2Harkinian:
 *   - Do Not Reset Chateau Status (upstream PR 1619 / 5c2104608);
 *   - Do Not Reset Scarecrow's Song + EndOfCycle split (upstream PR 1692 / 33422741e, upstream PR 1707 / 1642f0090);
 *   - Tingle Always in Clock Town (upstream PR 1690 / f22849e3a, upstream PR 2010 / 6080354ca).
 *
 * CTest name: MMCycleOptions1755 (`redship --test mm-cycle-options-1755`), label "redship".
 *
 * Leg order matters: ShipInit::Init on any key in EndOfCycle.cpp's adapted Before list re-runs the snapshot
 * registrar, and COND_HOOK(BeforeEndOfCycleSave, true, ...) registers it whatever the key's value
 * (GameInteractor.h:931-939, ShipInit.hpp:49-66); driving a key back to 0 does not disarm it. This row's bring-up
 * runs no MM InitAll, so the snapshot is unarmed only until the first key in that list is driven, and only that
 * first drive proves its own entry. Leg (1) runs the Razor control FIRST (driving only "IS_RANDO") to prove the
 * "IS_RANDO" entry in the Before list before any option key is driven.
 *
 * Nothing defined by Cycle/EndOfCycle.cpp or Cycle/TingleAlwaysInClockTown.cpp is named here so link-elision gates
 * stay honest.
 */

#include "global.h"

#include <cstdio>

#if !defined(RSBS_SINGLE_EXECUTABLE)
extern "C" int MM_CycleOptions1755_RunHeadless(void) {
    printf("[TEST] mm-cycle-options-1755: PASS (not applicable outside RSBS_SINGLE_EXECUTABLE)\n");
    return 0;
}
#else

#include <cstring>
#include <memory>

#include <libultraship/bridge/consolevariablebridge.h>

#include "2s2h/GameInteractor/GameInteractor.h"
#include "2s2h/Rando/MiscBehavior/MiscBehavior.h"
#include "2s2h/ShipInit.hpp"
#include "context.h"
#include "mm_game_hooks.h"

extern "C" {
#include "variables.h"
#include "z64ocarina.h"
#include "z64save.h"
}

namespace {

constexpr const char* kChateauKey = "gEnhancements.Cycle.DoNotResetChateau";
constexpr const char* kScarecrowKey = "gEnhancements.Cycle.DoNotResetScarecrowSong";
constexpr const char* kTingleKey = "gEnhancements.Cycle.TingleAlwaysInClockTown";
constexpr size_t kScarecrowSongLen = sizeof(gSaveContext.save.saveInfo.scarecrowSpawnSong);

#define CO1755_ASSERT(cond, code, msg)                                                                            \
    do {                                                                                                          \
        if (!(cond)) {                                                                                            \
            printf("[TEST] mm-cycle-options-1755: FAIL(%d): %s (%s:%d)\n", (code), (msg), __FILE__, __LINE__); \
            return (code);                                                                                        \
        }                                                                                                         \
    } while (0)

void FlushCycleAndTingleHooks() {
    S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::BeforeEndOfCycleSave>();
    S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::AfterEndOfCycleSave>();
    S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::OnSaveLoad>();
    S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::OnActorEntryHalfDaysBits>();
}

void DriveKey(const char* key, int32_t value) {
    if (value == 0) {
        CVarClear(key);
    } else {
        CVarSetInteger(key, value);
    }
    ShipInit::Init(key);
    FlushCycleAndTingleHooks();
}

void DriveRandoLoad(bool rando) {
    gSaveContext.save.shipSaveInfo.saveType = rando ? SAVETYPE_RANDO : SAVETYPE_VANILLA;
    Rando::MiscBehavior::OnFileLoad();
    ShipInit::Init("IS_RANDO");
    FlushCycleAndTingleHooks();
}

void ArmLiveSave() {
    memset(&gSaveContext, 0, sizeof(SaveContext));
    memset(gSaveContext.save.saveInfo.inventory.items, ITEM_NONE, sizeof(gSaveContext.save.saveInfo.inventory.items));
    gSaveContext.fileNum = 0xFF;
    gSaveContext.flashSaveAvailable = true;
    gSaveContext.gameMode = GAMEMODE_NORMAL;
    gSaveContext.save.playerForm = PLAYER_FORM_HUMAN;
}

void PlaySongOfTime() {
    static PlayState sStandIn;
    memset(&sStandIn, 0, sizeof(sStandIn));
    PlayState* const previous = MM_gPlayState;
    MM_gPlayState = &sStandIn;
    Sram_SaveEndOfCycle(&sStandIn);
    MM_gPlayState = previous;
}

bool IsAllZero(const u8* buf, size_t len) {
    for (size_t i = 0; i < len; i++) {
        if (buf[i] != 0) {
            return false;
        }
    }
    return true;
}

struct SavedState {
    SaveContext save;
    PlayState* play = nullptr;
    u8 scarecrowPtr[kScarecrowSongLen] = {};
};

void RestoreState(const SavedState& saved) {
    MM_gPlayState = nullptr;
    DriveKey(kTingleKey, 0);
    DriveKey(kChateauKey, 0);
    DriveKey(kScarecrowKey, 0);
    DriveRandoLoad(false);
    ComboContext_Init();
    gSaveContext = saved.save;
    MM_gPlayState = saved.play;
    memcpy(MM_gScarecrowSpawnSongPtr, saved.scarecrowPtr, kScarecrowSongLen);
    // The BeforeEndOfCycleSave snapshot hook stays registered (nothing in the key path unregisters it); this is
    // harmless, as production registers it unconditionally at boot.
}

int Run() {
    ComboContext_Init();

    // ---- Leg (1): Razor control FIRST, before any ShipInit::Init on a cycle option key ------------------------
    CVarClear(kChateauKey);
    CVarClear(kScarecrowKey);
    CVarClear(kTingleKey);

    ArmLiveSave();
    SET_EQUIP_VALUE(EQUIP_TYPE_SWORD, EQUIP_VALUE_SWORD_RAZOR);
    BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_B) = ITEM_SWORD_RAZOR;
    gSaveContext.save.saveInfo.playerData.swordHealth = 60;
    gSaveContext.save.saveInfo.playerData.health = 0x30;
    DriveRandoLoad(true);
    PlaySongOfTime();
    CO1755_ASSERT(GET_CUR_EQUIP_VALUE(EQUIP_TYPE_SWORD) == EQUIP_VALUE_SWORD_RAZOR &&
                      BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_B) == ITEM_SWORD_RAZOR,
                  1, "leg 1: seed Razor Sword did not survive Sram_SaveEndOfCycle with cycle options off");
    printf("[TEST] mm-cycle-options-1755: leg 1: Razor control survived Song of Time\n");

    // ---- Leg (2): Do Not Reset Chateau Status -----------------------------------------------------------------
    // Note: the Before snapshot stays registered from leg (1), so this row proves only the "IS_RANDO" entry of
    // EndOfCycle.cpp's Before list; the Chateau and Scarecrow entries matter only to a ROM-free drive, never to
    // production (which runs InitAll).
    DriveRandoLoad(false);

    DriveKey(kChateauKey, 0);
    ArmLiveSave();
    SET_WEEKEVENTREG(WEEKEVENTREG_DRANK_CHATEAU_ROMANI);
    PlaySongOfTime();
    CO1755_ASSERT(!CHECK_WEEKEVENTREG(WEEKEVENTREG_DRANK_CHATEAU_ROMANI), 2,
                  "leg 2: Chateau off must clear WEEKEVENTREG_DRANK_CHATEAU_ROMANI on Song of Time");

    DriveKey(kChateauKey, 1);
    ArmLiveSave();
    SET_WEEKEVENTREG(WEEKEVENTREG_DRANK_CHATEAU_ROMANI);
    PlaySongOfTime();
    CO1755_ASSERT(CHECK_WEEKEVENTREG(WEEKEVENTREG_DRANK_CHATEAU_ROMANI), 3,
                  "leg 2: Chateau on must preserve WEEKEVENTREG_DRANK_CHATEAU_ROMANI on Song of Time");

    ArmLiveSave();
    CO1755_ASSERT(!CHECK_WEEKEVENTREG(WEEKEVENTREG_DRANK_CHATEAU_ROMANI), 4,
                  "leg 2: ArmLiveSave must start with WEEKEVENTREG_DRANK_CHATEAU_ROMANI clear");
    PlaySongOfTime();
    CO1755_ASSERT(!CHECK_WEEKEVENTREG(WEEKEVENTREG_DRANK_CHATEAU_ROMANI), 5,
                  "leg 2: Chateau on with flag clear beforehand must stay clear");
    DriveKey(kChateauKey, 0);
    printf("[TEST] mm-cycle-options-1755: leg 2: Do Not Reset Chateau Status passed\n");

    // ---- Leg (3): Do Not Reset Scarecrow's Song (cycle) -------------------------------------------------------
    u8 pattern[kScarecrowSongLen];
    for (size_t i = 0; i < kScarecrowSongLen; i++) {
        pattern[i] = (u8)(0xA5 ^ (i & 0xFF));
    }

    auto armScarecrowCycle = [&](bool withSong) {
        ArmLiveSave();
        if (withSong) {
            gSaveContext.save.saveInfo.scarecrowSpawnSongSet = 1;
            memcpy(gSaveContext.save.saveInfo.scarecrowSpawnSong, pattern, kScarecrowSongLen);
            SET_WEEKEVENTREG(WEEKEVENTREG_79_08);
        } else {
            gSaveContext.save.saveInfo.scarecrowSpawnSongSet = 0;
            memset(gSaveContext.save.saveInfo.scarecrowSpawnSong, 0, kScarecrowSongLen);
            CLEAR_WEEKEVENTREG(WEEKEVENTREG_79_08);
        }
        memset(MM_gScarecrowSpawnSongPtr, 0, kScarecrowSongLen);
    };

    DriveKey(kScarecrowKey, 0);
    armScarecrowCycle(true);
    PlaySongOfTime();
    CO1755_ASSERT(gSaveContext.save.saveInfo.scarecrowSpawnSongSet == 0 && !CHECK_WEEKEVENTREG(WEEKEVENTREG_79_08), 6,
                  "leg 3: Scarecrow off must clear scarecrowSpawnSongSet and WEEKEVENTREG_79_08");

    DriveKey(kScarecrowKey, 1);
    armScarecrowCycle(true);
    PlaySongOfTime();
    CO1755_ASSERT(gSaveContext.save.saveInfo.scarecrowSpawnSongSet == 1, 7,
                  "leg 3: Scarecrow on must keep scarecrowSpawnSongSet == 1");
    CO1755_ASSERT(memcmp(gSaveContext.save.saveInfo.scarecrowSpawnSong, pattern, kScarecrowSongLen) == 0, 8,
                  "leg 3: Scarecrow on must preserve saveInfo.scarecrowSpawnSong");
    CO1755_ASSERT(memcmp(MM_gScarecrowSpawnSongPtr, pattern, kScarecrowSongLen) == 0, 9,
                  "leg 3: Scarecrow on must copy song into MM_gScarecrowSpawnSongPtr");
    CO1755_ASSERT(CHECK_WEEKEVENTREG(WEEKEVENTREG_79_08), 10,
                  "leg 3: Scarecrow on must preserve WEEKEVENTREG_79_08");

    armScarecrowCycle(false);
    PlaySongOfTime();
    CO1755_ASSERT(gSaveContext.save.saveInfo.scarecrowSpawnSongSet == 0 && !CHECK_WEEKEVENTREG(WEEKEVENTREG_79_08), 11,
                  "leg 3: Scarecrow on with no song set beforehand must leave flag and 79_08 clear");
    printf("[TEST] mm-cycle-options-1755: leg 3: Do Not Reset Scarecrow's Song (cycle) passed\n");

    // ---- Leg (4): Do Not Reset Scarecrow's Song (load) --------------------------------------------------------
    auto armScarecrowLoad = [&](bool isOwl) {
        MM_gPlayState = nullptr;
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        MM_Sram_InitNewSave();
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_VANILLA;
        gSaveContext.save.isOwlSave = isOwl ? 1 : 0;
        gSaveContext.save.saveInfo.scarecrowSpawnSongSet = 1;
        memcpy(gSaveContext.save.saveInfo.scarecrowSpawnSong, pattern, kScarecrowSongLen);
        memset(MM_gScarecrowSpawnSongPtr, 0, kScarecrowSongLen);
    };

    DriveKey(kScarecrowKey, 1);
    armScarecrowLoad(false);
    GameInteractor_ExecuteOnSaveLoad(gSaveContext.fileNum);
    CO1755_ASSERT(memcmp(MM_gScarecrowSpawnSongPtr, pattern, kScarecrowSongLen) == 0, 12,
                  "leg 4: Scarecrow on non-owl save load must copy song to MM_gScarecrowSpawnSongPtr");

    armScarecrowLoad(true);
    GameInteractor_ExecuteOnSaveLoad(gSaveContext.fileNum);
    CO1755_ASSERT(IsAllZero(MM_gScarecrowSpawnSongPtr, kScarecrowSongLen), 13,
                  "leg 4: Scarecrow on owl save load must leave MM_gScarecrowSpawnSongPtr unchanged");

    DriveKey(kScarecrowKey, 0);
    armScarecrowLoad(false);
    GameInteractor_ExecuteOnSaveLoad(gSaveContext.fileNum);
    CO1755_ASSERT(IsAllZero(MM_gScarecrowSpawnSongPtr, kScarecrowSongLen), 14,
                  "leg 4: Scarecrow off on save load must leave MM_gScarecrowSpawnSongPtr unchanged");
    printf("[TEST] mm-cycle-options-1755: leg 4: Do Not Reset Scarecrow's Song (load) passed\n");

    // ---- Leg (5): Tingle Always in Clock Town -----------------------------------------------------------------
    auto maskFor = [](s16 entryId, PlayState* play, s16 sceneId) {
        if (play != nullptr) {
            play->sceneId = sceneId;
        }
        PlayState* const savedPlay = MM_gPlayState;
        MM_gPlayState = play;
        ActorEntry entry;
        memset(&entry, 0, sizeof(entry));
        entry.id = entryId;
        s32 halfDaysBits = HALFDAYBIT_DAWNS;
        GameInteractor_ExecuteOnActorEntryHalfDaysBits(&entry, &halfDaysBits);
        MM_gPlayState = savedPlay;
        return halfDaysBits;
    };

    // Drive the key with MM_gPlayState NULL so the registrar's live spawn/kill branch returns cleanly.
    MM_gPlayState = nullptr;
    DriveKey(kTingleKey, 1);

    auto play = std::make_unique<PlayState>();
    CO1755_ASSERT(maskFor(ACTOR_EN_BAL, play.get(), SCENE_BACKTOWN) == HALFDAYBIT_ALL, 15,
                  "leg 5: Tingle on in SCENE_BACKTOWN must widen halfDaysBits to HALFDAYBIT_ALL");
    CO1755_ASSERT(maskFor((s16)(ACTOR_EN_BAL | 0x8000), play.get(), SCENE_BACKTOWN) == HALFDAYBIT_ALL, 16,
                  "leg 5: Tingle on in SCENE_BACKTOWN with flagged entry id must widen to HALFDAYBIT_ALL");
    CO1755_ASSERT(maskFor(ACTOR_EN_BAL, play.get(), SCENE_CLOCKTOWER) == HALFDAYBIT_DAWNS, 17,
                  "leg 5: Tingle on in another scene must leave halfDaysBits unchanged");
    CO1755_ASSERT(maskFor(ACTOR_EN_BAL, nullptr, 0) == HALFDAYBIT_DAWNS, 18,
                  "leg 5: Tingle on with MM_gPlayState NULL must leave halfDaysBits unchanged");

    MM_gPlayState = nullptr;
    DriveKey(kTingleKey, 0);
    CO1755_ASSERT(maskFor(ACTOR_EN_BAL, play.get(), SCENE_BACKTOWN) == HALFDAYBIT_DAWNS, 19,
                  "leg 5: Tingle off in SCENE_BACKTOWN must leave halfDaysBits unchanged");
    CO1755_ASSERT(maskFor((s16)(ACTOR_EN_BAL | 0x8000), play.get(), SCENE_BACKTOWN) == HALFDAYBIT_DAWNS, 20,
                  "leg 5: Tingle off in SCENE_BACKTOWN with flagged id must leave halfDaysBits unchanged");
    printf("[TEST] mm-cycle-options-1755: leg 5: Tingle Always in Clock Town passed\n");

    return 0;
}

} // namespace

extern "C" int MM_CycleOptions1755_RunHeadless(void) {
    SavedState saved;
    saved.save = gSaveContext;
    saved.play = MM_gPlayState;
    memcpy(saved.scarecrowPtr, MM_gScarecrowSpawnSongPtr, kScarecrowSongLen);

    const int rc = Run();
    RestoreState(saved);
    if (rc == 0) {
        printf("[TEST] mm-cycle-options-1755: PASS\n");
    }
    return rc;
}

#endif // RSBS_SINGLE_EXECUTABLE
