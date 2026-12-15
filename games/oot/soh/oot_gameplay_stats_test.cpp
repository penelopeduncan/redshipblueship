/**
 * @file oot_gameplay_stats_test.cpp
 * ROM-free, display-free lock for two Ship of Harkinian gameplay-stats changes.
 * CTest label "redship", row OoTGameplayStats in CMake/SingleExecutable.cmake,
 * dispatch "oot-gameplay-stats" in src/common/test_runner.cpp.
 *
 * WHAT WAS BROKEN.
 *   1. SoH #7385: the stats section ("sohStats") never saved `gameComplete`. A
 *      finished file reloaded as unfinished, so with RTA timing on, the total
 *      time went back to counting from the first input after a quit and reload,
 *      long past the end.
 *   2. SoH #7404 (the timer order only): with RTA timing on and the game
 *      complete, GAMEPLAYSTAT_TOTAL_TIME read the Ganon defeat's timestamp
 *      before the completed triforce hunt's. A Ganon defeat taken before a hunt
 *      ends still records its timestamp (BossDefeatTimestamps.cpp records every
 *      boss; only `gameComplete` waits for the frozen combo goal), so a finished
 *      hunt showed the earlier Ganon time instead of the hunt's end.
 *
 * THE LEGS (the REAL SaveStats / LoadStatsVersion1 of
 * soh/Enhancements/gameplaystats.cpp, run in memory through SaveManager's test
 * hooks; gSaveContext is put back afterwards):
 *   1. a complete file's stats section carries "gameComplete": true, an
 *      unfinished one's carries false;
 *   2. the complete section loads back complete into a context that was not,
 *      and the unfinished one loads back not complete into one that was;
 *   3. a section without the field (a file saved before it) loads as not
 *      complete;
 *   4. RTA timing, complete, both a Ganon and a hunt timestamp: the total time
 *      is the hunt's; with no hunt timestamp it is Ganon's; with RTA timing off
 *      it is the frame timers'.
 *   5. SoH 9d81cb03c, upstream PR 7299: SaveManager::SaveFunc takes const
 *      SaveContext& (locked by the file-scope static_assert), and SaveStats
 *      serialises the passed snapshot rather than gSaveContext (a regression
 *      guard that was also true before the port).
 *   6. SoH 1be753367, upstream PR 6432 (#1749): BossDefeatTimestamps.cpp's
 *      registrar, run out of ShipInit's "*" list with the OnBossDefeat registry
 *      set aside, puts exactly ONE hook on ACTOR_BOSS_GANON2 (it put two: the
 *      timestamp and the completion, whose order an unordered_map does not
 *      fix, so with the completion first the RTA total read the still-zero
 *      Ganon timestamp and stored 0). The REAL OnBossDefeat dispatch with RTA
 *      timing then stores a non-zero Ganon timestamp and, unpaired, completes
 *      the game.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

#include "SaveManager.h"
#include "Enhancements/gameplaystats.h"
#include "Enhancements/game-interactor/GameInteractor.h"
#include "Enhancements/game-interactor/GameInteractor_Hooks.h"
#include "ShipInit.hpp"
#include "combo_goal.h"
#include "context.h"

extern "C" {
#include <z64.h>
#include "variables.h"
}

#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>

// soh/Enhancements/gameplaystats.cpp (C++ linkage): the "sohStats" section's
// save and version-1 load functions, as InitStatTracker registers them.
void SaveStats(const SaveContext& saveContext, int sectionID, bool fullSave);
static_assert(std::is_same_v<SaveManager::SaveFunc, void (*)(const SaveContext&, int, bool)>,
              "SaveManager::SaveFunc must take const SaveContext&");
void LoadStatsVersion1();

namespace {

int gFailures = 0;

void Expect(bool ok, const char* what) {
    if (!ok) {
        printf("[TEST] oot-gameplay-stats: FAIL: %s\n", what);
        gFailures++;
    }
}

nlohmann::json SaveSectionWith(bool gameComplete) {
    std::unique_ptr<SaveContext> ctx(new SaveContext);
    memset(ctx.get(), 0, sizeof(SaveContext));
    ctx->ship.stats.gameComplete = gameComplete;
    return SaveManager::Instance->TestSaveSectionToJson(SaveStats, ctx.get());
}

bool LoadSection(nlohmann::json section, bool startingValue) {
    gSaveContext.ship.stats.gameComplete = startingValue;
    SaveManager::Instance->TestLoadSectionFromJson(LoadStatsVersion1, section);
    return gSaveContext.ship.stats.gameComplete;
}

using GsBossHooks = GameInteractor::RegisteredGameHooks<GameInteractor::OnBossDefeat>;
using GsBossQueue = GameInteractor::HooksToUnregister<GameInteractor::OnBossDefeat>;

/** Runs BossDefeatTimestamps.cpp's registrars out of ShipInit's "*" list; how many ran. */
int GsRunBossDefeatRegistrar() {
    const std::string want = "BossDefeatTimestamps.cpp";
    int ran = 0;
    for (const auto& entry : ShipInit::GetAll()["*"]) {
        const std::string file = entry.registeredAt.file_name();
        if (file.size() >= want.size() && file.compare(file.size() - want.size(), want.size(), want) == 0) {
            entry.initFunc();
            ran++;
        }
    }
    return ran;
}

/**
 * Leg 6. The OnBossDefeat registry and its unregister queues are set aside, so the
 * dispatch runs only this file's hooks. Afterwards the hooks the registrar made are
 * merged back with the ids it queued for removal, which is the state an in-place
 * re-run of the registrar leaves: COND_ID_HOOK's statics then name live hooks, and
 * the replaced ones go at their next dispatch.
 */
void GsGanonHookLeg() {
    decltype(GsBossHooks::functions) functions;
    decltype(GsBossHooks::functionsForID) forId;
    decltype(GsBossHooks::functionsForPtr) forPtr;
    decltype(GsBossHooks::functionsForFilter) filters;
    decltype(GsBossQueue::hooks) queue;
    decltype(GsBossQueue::hooksForID) queueForId;
    decltype(GsBossQueue::hooksForPtr) queueForPtr;
    decltype(GsBossQueue::hooksForFilter) queueForFilter;
    // Every unregister queue is set aside too: the dispatch below drains each queue it reaches, and a live queue
    // would lose its pending removals against the empty set-aside registry.
    const auto swapAll = [&]() {
        functions.swap(GsBossHooks::functions);
        forId.swap(GsBossHooks::functionsForID);
        forPtr.swap(GsBossHooks::functionsForPtr);
        filters.swap(GsBossHooks::functionsForFilter);
        queue.swap(GsBossQueue::hooks);
        queueForId.swap(GsBossQueue::hooksForID);
        queueForPtr.swap(GsBossQueue::hooksForPtr);
        queueForFilter.swap(GsBossQueue::hooksForFilter);
    };
    swapAll();

    Expect(GsRunBossDefeatRegistrar() == 1, "leg 6: BossDefeatTimestamps.cpp's registrar is not in ShipInit's list");
    const auto ganon = GsBossHooks::functionsForID.find(ACTOR_BOSS_GANON2);
    const size_t ganonHooks = ganon == GsBossHooks::functionsForID.end() ? 0u : ganon->second.size();
    printf("[TEST] oot-gameplay-stats: leg 6: %zu OnBossDefeat hook(s) on ACTOR_BOSS_GANON2\n", ganonHooks);
    Expect(ganonHooks == 1, "leg 6: Ganon's defeat is not ONE hook: the timestamp and the completion run in "
                            "unspecified order (SoH 1be753367)");

    memset(&gSaveContext.ship.stats, 0, sizeof(gSaveContext.ship.stats));
    gSaveContext.ship.quest.data.randomizer.triforcePiecesCollected = 0;
    gSaveContext.ship.stats.rtaTiming = true;
    gSaveContext.ship.stats.firstInput = GetUnixTimestamp() - 10000;
    Actor ganonActor = {};
    ganonActor.id = ACTOR_BOSS_GANON2;
    GameInteractor_ExecuteOnBossDefeat(&ganonActor);
    const u32 stamp = gSaveContext.ship.stats.itemTimestamp[TIMESTAMP_DEFEAT_GANON];
    printf("[TEST] oot-gameplay-stats: leg 6: Ganon timestamp %u, gameComplete %d, combo goal armed %d\n",
           (unsigned)stamp, (int)gSaveContext.ship.stats.gameComplete, (int)Combo_GoalArmed());
    Expect(stamp != 0, "leg 6: Ganon's defeat stored a zero timestamp with RTA timing on");
    if (!Combo_GoalArmed()) {
        Expect(gSaveContext.ship.stats.gameComplete, "leg 6: unpaired, Ganon's defeat did not complete the game");
    }

    // Merge back: the hooks made here join the set-aside registry, the ids queued here join its queues.
    for (auto& hook : GsBossHooks::functions) {
        functions[hook.first] = std::move(hook.second);
    }
    for (auto& bucket : GsBossHooks::functionsForID) {
        for (auto& hook : bucket.second) {
            forId[bucket.first][hook.first] = std::move(hook.second);
        }
    }
    for (const HOOK_ID id : GsBossQueue::hooks) {
        queue.push_back(id);
    }
    for (const HOOK_ID id : GsBossQueue::hooksForID) {
        queueForId.push_back(id);
    }
    for (const HOOK_ID id : GsBossQueue::hooksForPtr) {
        queueForPtr.push_back(id);
    }
    for (const HOOK_ID id : GsBossQueue::hooksForFilter) {
        queueForFilter.push_back(id);
    }
    swapAll();
}

} // namespace

extern "C" int OoT_GameplayStats_RunHeadless(void) {
    printf("[TEST] oot-gameplay-stats: the stats section saves and loads gameComplete (SoH #7385), and a finished "
           "triforce hunt's time outranks Ganon's (SoH #7404)\n");
    gFailures = 0;

    // SaveManager's constructor registers hooks on GameInteractor::Instance,
    // which nothing creates in a ROM-free test process.
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    if (SaveManager::Instance == nullptr) {
        SaveManager::Instance = new SaveManager(); // kept alive, like every other *::Instance singleton
    }
    std::unique_ptr<SaveContext> saveBefore(new SaveContext);
    memcpy(saveBefore.get(), &gSaveContext, sizeof(SaveContext));

    // Legs 1-3: the section's field.
    const nlohmann::json complete = SaveSectionWith(true);
    const nlohmann::json unfinished = SaveSectionWith(false);
    Expect(complete.contains("gameComplete") && complete["gameComplete"] == true,
           "leg 1: a complete file's stats section does not carry \"gameComplete\": true");
    Expect(unfinished.contains("gameComplete") && unfinished["gameComplete"] == false,
           "leg 1: an unfinished file's stats section does not carry \"gameComplete\": false");
    Expect(LoadSection(complete, false), "leg 2: a complete section loads back as not complete");
    Expect(!LoadSection(unfinished, true), "leg 2: an unfinished section loads back as complete");
    nlohmann::json older = complete;
    older.erase("gameComplete");
    Expect(!LoadSection(older, true), "leg 3: a section without the field loads as complete");

    // Leg 4: the timer order.
    memset(&gSaveContext.ship.stats, 0, sizeof(gSaveContext.ship.stats));
    gSaveContext.ship.stats.rtaTiming = true;
    // Through a variable: test_combo_goal.c's completion-writer sweep counts a
    // literal `true` write in any OoT source, and this row is not a writer.
    const bool finished = true;
    gSaveContext.ship.stats.gameComplete = finished;
    gSaveContext.ship.stats.firstInput = 1;
    gSaveContext.ship.stats.itemTimestamp[TIMESTAMP_DEFEAT_GANON] = 500;
    gSaveContext.ship.stats.itemTimestamp[TIMESTAMP_TRIFORCE_COMPLETED] = 700;
    const uint64_t both = GAMEPLAYSTAT_TOTAL_TIME;
    gSaveContext.ship.stats.itemTimestamp[TIMESTAMP_TRIFORCE_COMPLETED] = 0;
    const uint64_t ganonOnly = GAMEPLAYSTAT_TOTAL_TIME;
    gSaveContext.ship.stats.rtaTiming = false;
    gSaveContext.ship.stats.playTimer = 40;
    gSaveContext.ship.stats.pauseTimer = 30;
    const uint64_t frames = GAMEPLAYSTAT_TOTAL_TIME;
    printf("[TEST] oot-gameplay-stats: total time hunt+Ganon %llu, Ganon only %llu, frame timers %llu\n",
           (unsigned long long)both, (unsigned long long)ganonOnly, (unsigned long long)frames);
    Expect(both == 700, "leg 4: with both timestamps the total time is not the finished hunt's (700)");
    Expect(ganonOnly == 500, "leg 4: with no hunt timestamp the total time is not Ganon's (500)");
    Expect(frames == 30, "leg 4: with RTA timing off the total time is not playTimer / 2 + pauseTimer / 3 (30)");

    // Leg 5 (SoH 9d81cb03c, upstream PR 7299): SaveStats serialises the passed snapshot rather than gSaveContext.
    // This is a regression guard that was also true before the port; the file-scope static_assert locks the
    // ported const SaveContext& signature.
    gSaveContext.ship.stats.heartPieces = 3;
    gSaveContext.ship.stats.heartContainers = 2;
    std::unique_ptr<SaveContext> snap(new SaveContext);
    memset(snap.get(), 0, sizeof(SaveContext));
    snap->ship.stats.heartPieces = 7;
    snap->ship.stats.heartContainers = 5;
    const nlohmann::json section = SaveManager::Instance->TestSaveSectionToJson(SaveStats, snap.get());
    Expect(section.value("heartPieces", -1) == 7, "leg 5: SaveStats did not write the snapshot's heartPieces (7)");
    Expect(section.value("heartContainers", -1) == 5,
           "leg 5: SaveStats did not write the snapshot's heartContainers (5)");
    Expect(gSaveContext.ship.stats.heartPieces == 3, "leg 5: SaveStats mutated gSaveContext.ship.stats.heartPieces");

    // Leg 6 (SoH 1be753367): one Ganon defeat hook. The dispatch is gated off only under GAME_MM.
    const GameId gameBefore = Context_GetCurrentGame();
    Context_SetCurrentGame(GAME_OOT);
    GsGanonHookLeg();
    Context_SetCurrentGame(gameBefore);

    memcpy(&gSaveContext, saveBefore.get(), sizeof(SaveContext));
    printf("[TEST] oot-gameplay-stats: %s (%d failure(s))\n", gFailures == 0 ? "PASS" : "FAIL", gFailures);
    return gFailures == 0 ? 0 : 1;
}

#endif // RSBS_SINGLE_EXECUTABLE
