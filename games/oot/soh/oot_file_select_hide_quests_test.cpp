/**
 * @file oot_file_select_hide_quests_test.cpp
 * Rando-tier lock for #1907 (upstream PR 7093 `2dd51f128` + upstream PR 7210
 * `01a4f3693`, tracker #1747):
 *   (a) No Hide key set: IsQuestHidden agrees with archive presence and
 *       CountVisibleQuests == O + M + 2; out-of-range id 4 returns false.
 *   (b) HideRandomizerQuest = 1: hidden, count == O + M + 1,
 *       NextVisibleQuest(QUEST_MASTER, 1) skips to QUEST_BOSSRUSH.
 *   (c) HideBossRushQuest = 1: hidden, count == O + M + 1,
 *       NextVisibleQuest(QUEST_RANDOMIZER, 1) wraps to MIN_QUEST.
 *   (d) HideNormalQuest = 1 and HideMasterQuest = 1: both hidden regardless of
 *       archives, count == 2, NextVisibleQuest cycles Randomizer <-> Boss Rush.
 *       Without an archive the quest is hidden by the archive half alone, so
 *       the matching Hide key is not exercised; a NOTE line names it.
 *   (e) All four Hide keys = 1: count == 0 and NextVisibleQuest returns bounded.
 *   (m) ConfigVersion12Updater migrates FileSelectMoreInfo / TimeFlowFileSelect
 *       to FileSelect.MoreInfo / FileSelect.TimeFlow on 11 -> 12, not 12 -> 12.
 *   (r) ShipInit registrars listen on the new FileSelect.* keys only.
 * CTest label "rando", row OoTFileSelectHideQuests in
 * CMake/SingleExecutable.cmake, dispatch "oot-file-select-hide-quests" in
 * src/common/test_runner.cpp.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

#include <cstdio>
#include <cstring>
#include <string>

#include <libultraship/libultraship.h>
#include <libultraship/bridge/consolevariablebridge.h>

#include <z64.h>
#include "soh/Enhancements/FileSelectEnhancements.h"
#include "soh/OTRGlobals.h"
#include "soh/ResourceManagerHelpers.h"
#include "soh/ShipInit.hpp"
#include "soh/config/ConfigUpdaters.h"
#include "soh/cvar_prefixes.h"

extern "C" s8 OoT_FileChoose_NextVisibleQuestForTest(s8 quest, s8 dir);

namespace {

#define FSHQ_ASSERT(cond, ...)                                     \
    do {                                                           \
        if (!(cond)) {                                             \
            printf("[TEST] FAIL (oot-file-select-hide-quests): "); \
            printf(__VA_ARGS__);                                   \
            printf(" (%s:%d)\n", __FILE__, __LINE__);              \
            failures++;                                            \
        }                                                          \
    } while (0)

void FshqClearAllKeys() {
    CVarClear(CVAR_ENHANCEMENT("FileSelect.HideNormalQuest"));
    CVarClear(CVAR_ENHANCEMENT("FileSelect.HideMasterQuest"));
    CVarClear(CVAR_ENHANCEMENT("FileSelect.HideRandomizerQuest"));
    CVarClear(CVAR_ENHANCEMENT("FileSelect.HideBossRushQuest"));
    CVarClear(CVAR_ENHANCEMENT("FileSelectMoreInfo"));
    CVarClear(CVAR_ENHANCEMENT("FileSelect.MoreInfo"));
    CVarClear(CVAR_ENHANCEMENT("TimeFlowFileSelect"));
    CVarClear(CVAR_ENHANCEMENT("FileSelect.TimeFlow"));
}

struct FshqScopedCleanup {
    ~FshqScopedCleanup() {
        FshqClearAllKeys();
    }
};

bool FshqMatchesSite(const ShipInitEntry& entry, const char* filename) {
    const std::string file = entry.registeredAt.file_name();
    const std::string want = filename;
    return file.size() >= want.size() && file.compare(file.size() - want.size(), want.size(), want) == 0;
}

int FshqCountRegistrars(const char* key, const char* filename) {
    const auto& all = ShipInit::GetAll();
    const auto it = all.find(key);
    if (it == all.end()) {
        return 0;
    }
    int found = 0;
    for (const auto& entry : it->second) {
        if (FshqMatchesSite(entry, filename)) {
            found++;
        }
    }
    return found;
}

} // namespace

extern "C" int OoT_FileSelectHideQuests_RunHeadless(void) {
    if (OTRGlobals::Instance == nullptr) {
        printf("[TEST] FAIL (oot-file-select-hide-quests): OTRGlobals::Instance is null\n");
        return 1;
    }
    if (Ship::Context::GetInstance() == nullptr) {
        printf("[TEST] FAIL (oot-file-select-hide-quests): Ship::Context::GetInstance() is null\n");
        return 1;
    }
    if (Ship::Context::GetInstance()->GetConfig() == nullptr) {
        printf("[TEST] FAIL (oot-file-select-hide-quests): Ship::Context::GetInstance()->GetConfig() is null\n");
        return 1;
    }

    const int O = ResourceMgr_GameHasOriginal() != 0 ? 1 : 0;
    const int M = ResourceMgr_GameHasMasterQuest() != 0 ? 1 : 0;
    printf("[TEST] oot-file-select-hide-quests: ResourceMgr_GameHasOriginal=%d, ResourceMgr_GameHasMasterQuest=%d\n", O,
           M);

    FshqClearAllKeys();
    FshqScopedCleanup cleanup;
    int failures = 0;

    // Leg (a): No Hide key set.
    FSHQ_ASSERT(SohFileSelect_IsQuestHidden((u8)QUEST_NORMAL) == (O == 0),
                "leg (a): QUEST_NORMAL visibility must match !O (O=%d)", O);
    FSHQ_ASSERT(SohFileSelect_IsQuestHidden((u8)QUEST_MASTER) == (M == 0),
                "leg (a): QUEST_MASTER visibility must match !M (M=%d)", M);
    FSHQ_ASSERT(!SohFileSelect_IsQuestHidden((u8)QUEST_RANDOMIZER), "leg (a): QUEST_RANDOMIZER must be visible");
    FSHQ_ASSERT(!SohFileSelect_IsQuestHidden((u8)QUEST_BOSSRUSH), "leg (a): QUEST_BOSSRUSH must be visible");
    FSHQ_ASSERT(!SohFileSelect_IsQuestHidden((u8)4), "leg (a): out-of-range quest 4 must return false");
    FSHQ_ASSERT((int)SohFileSelect_CountVisibleQuests() == O + M + 2, "leg (a): expected %d visible quests, got %d",
                O + M + 2, (int)SohFileSelect_CountVisibleQuests());
    FshqClearAllKeys();

    // Leg (b): HideRandomizerQuest = 1.
    CVarSetInteger(CVAR_ENHANCEMENT("FileSelect.HideRandomizerQuest"), 1);
    FSHQ_ASSERT(SohFileSelect_IsQuestHidden((u8)QUEST_RANDOMIZER), "leg (b): QUEST_RANDOMIZER must be hidden");
    FSHQ_ASSERT((int)SohFileSelect_CountVisibleQuests() == O + M + 1, "leg (b): expected %d visible quests, got %d",
                O + M + 1, (int)SohFileSelect_CountVisibleQuests());
    FSHQ_ASSERT((int)OoT_FileChoose_NextVisibleQuestForTest((s8)QUEST_MASTER, 1) == (int)QUEST_BOSSRUSH,
                "leg (b): NextVisibleQuest(QUEST_MASTER, 1) must skip hidden Randomizer to Boss Rush");
    FshqClearAllKeys();

    // Leg (c): HideBossRushQuest = 1.
    CVarSetInteger(CVAR_ENHANCEMENT("FileSelect.HideBossRushQuest"), 1);
    FSHQ_ASSERT(SohFileSelect_IsQuestHidden((u8)QUEST_BOSSRUSH), "leg (c): QUEST_BOSSRUSH must be hidden");
    FSHQ_ASSERT((int)SohFileSelect_CountVisibleQuests() == O + M + 1, "leg (c): expected %d visible quests, got %d",
                O + M + 1, (int)SohFileSelect_CountVisibleQuests());
    const int expectedWrap = O ? (int)QUEST_NORMAL : (M ? (int)QUEST_MASTER : (int)QUEST_RANDOMIZER);
    FSHQ_ASSERT((int)OoT_FileChoose_NextVisibleQuestForTest((s8)QUEST_RANDOMIZER, 1) == expectedWrap,
                "leg (c): NextVisibleQuest(QUEST_RANDOMIZER, 1) must wrap past Boss Rush to %d, got %d", expectedWrap,
                (int)OoT_FileChoose_NextVisibleQuestForTest((s8)QUEST_RANDOMIZER, 1));
    FshqClearAllKeys();

    // Leg (d): HideNormalQuest = 1 and HideMasterQuest = 1.
    CVarSetInteger(CVAR_ENHANCEMENT("FileSelect.HideNormalQuest"), 1);
    CVarSetInteger(CVAR_ENHANCEMENT("FileSelect.HideMasterQuest"), 1);
    // Without an archive the quest is already hidden by the archive half, so the Hide key half is not exercised.
    if (O == 0) {
        printf(
            "[TEST] oot-file-select-hide-quests: NOTE leg (d): no Original archive, HideNormalQuest not exercised\n");
    }
    if (M == 0) {
        printf("[TEST] oot-file-select-hide-quests: NOTE leg (d): no Master Quest archive, HideMasterQuest not "
               "exercised\n");
    }
    FSHQ_ASSERT(SohFileSelect_IsQuestHidden((u8)QUEST_NORMAL), "leg (d): QUEST_NORMAL must be hidden");
    FSHQ_ASSERT(SohFileSelect_IsQuestHidden((u8)QUEST_MASTER), "leg (d): QUEST_MASTER must be hidden");
    FSHQ_ASSERT((int)SohFileSelect_CountVisibleQuests() == 2, "leg (d): expected 2 visible quests, got %d",
                (int)SohFileSelect_CountVisibleQuests());
    FSHQ_ASSERT((int)OoT_FileChoose_NextVisibleQuestForTest((s8)QUEST_BOSSRUSH, 1) == (int)QUEST_RANDOMIZER,
                "leg (d): NextVisibleQuest(QUEST_BOSSRUSH, 1) must wrap to QUEST_RANDOMIZER");
    FSHQ_ASSERT((int)OoT_FileChoose_NextVisibleQuestForTest((s8)QUEST_RANDOMIZER, -1) == (int)QUEST_BOSSRUSH,
                "leg (d): NextVisibleQuest(QUEST_RANDOMIZER, -1) must wrap backward to QUEST_BOSSRUSH");
    FshqClearAllKeys();

    // Leg (e): All four Hide keys = 1.
    CVarSetInteger(CVAR_ENHANCEMENT("FileSelect.HideNormalQuest"), 1);
    CVarSetInteger(CVAR_ENHANCEMENT("FileSelect.HideMasterQuest"), 1);
    CVarSetInteger(CVAR_ENHANCEMENT("FileSelect.HideRandomizerQuest"), 1);
    CVarSetInteger(CVAR_ENHANCEMENT("FileSelect.HideBossRushQuest"), 1);
    FSHQ_ASSERT((int)SohFileSelect_CountVisibleQuests() == 0, "leg (e): expected 0 visible quests, got %d",
                (int)SohFileSelect_CountVisibleQuests());
    FSHQ_ASSERT((int)OoT_FileChoose_NextVisibleQuestForTest((s8)QUEST_RANDOMIZER, 1) == (int)QUEST_RANDOMIZER,
                "leg (e): NextVisibleQuest(QUEST_RANDOMIZER, 1) must bound loop and return QUEST_RANDOMIZER");
    FshqClearAllKeys();

    // Leg (m): ConfigVersion12Updater migration.
    FSHQ_ASSERT(SOH::GetLatestConfigVersion() == 14, "leg (m): expected GetLatestConfigVersion() == 14, got %u",
                SOH::GetLatestConfigVersion());
    CVarSetInteger(CVAR_ENHANCEMENT("FileSelectMoreInfo"), 1);
    CVarSetInteger(CVAR_ENHANCEMENT("TimeFlowFileSelect"), 1);
    SOH::RunVersionUpdatesFrom(11);
    FSHQ_ASSERT(CVarGetInteger(CVAR_ENHANCEMENT("FileSelect.MoreInfo"), 0) == 1,
                "leg (m): RunVersionUpdatesFrom(11) must migrate FileSelectMoreInfo to FileSelect.MoreInfo");
    FSHQ_ASSERT(CVarGetInteger(CVAR_ENHANCEMENT("FileSelect.TimeFlow"), 0) == 1,
                "leg (m): RunVersionUpdatesFrom(11) must migrate TimeFlowFileSelect to FileSelect.TimeFlow");
    FSHQ_ASSERT(CVarGet(CVAR_ENHANCEMENT("FileSelectMoreInfo")) == nullptr,
                "leg (m): RunVersionUpdatesFrom(11) must clear FileSelectMoreInfo");
    FSHQ_ASSERT(CVarGet(CVAR_ENHANCEMENT("TimeFlowFileSelect")) == nullptr,
                "leg (m): RunVersionUpdatesFrom(11) must clear TimeFlowFileSelect");

    FshqClearAllKeys();
    CVarSetInteger(CVAR_ENHANCEMENT("FileSelectMoreInfo"), 1);
    SOH::RunVersionUpdatesFrom(12);
    FSHQ_ASSERT(CVarGet(CVAR_ENHANCEMENT("FileSelectMoreInfo")) != nullptr &&
                    CVarGetInteger(CVAR_ENHANCEMENT("FileSelectMoreInfo"), 0) == 1,
                "leg (m): RunVersionUpdatesFrom(12) must leave FileSelectMoreInfo untouched");
    FSHQ_ASSERT(CVarGet(CVAR_ENHANCEMENT("FileSelect.MoreInfo")) == nullptr,
                "leg (m): RunVersionUpdatesFrom(12) must not create FileSelect.MoreInfo");
    FshqClearAllKeys();

    // Leg (r): ShipInit registrars listen on the new FileSelect.* keys only.
    FSHQ_ASSERT(FshqCountRegistrars(CVAR_ENHANCEMENT("FileSelect.MoreInfo"), "FileSelectMoreInfo.cpp") == 1,
                "leg (r): expected 1 FileSelectMoreInfo.cpp registrar on gEnhancements.FileSelect.MoreInfo");
    FSHQ_ASSERT(FshqCountRegistrars(CVAR_ENHANCEMENT("FileSelect.TimeFlow"), "TimeFlowFileSelect.cpp") == 1,
                "leg (r): expected 1 TimeFlowFileSelect.cpp registrar on gEnhancements.FileSelect.TimeFlow");
    FSHQ_ASSERT(FshqCountRegistrars(CVAR_ENHANCEMENT("FileSelectMoreInfo"), "FileSelectMoreInfo.cpp") == 0,
                "leg (r): old key gEnhancements.FileSelectMoreInfo must have 0 FileSelectMoreInfo.cpp registrars");
    FSHQ_ASSERT(FshqCountRegistrars(CVAR_ENHANCEMENT("TimeFlowFileSelect"), "TimeFlowFileSelect.cpp") == 0,
                "leg (r): old key gEnhancements.TimeFlowFileSelect must have 0 TimeFlowFileSelect.cpp registrars");
    FshqClearAllKeys();

    printf("[TEST] oot-file-select-hide-quests: %s (%d failure(s))\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures;
}

#endif // RSBS_SINGLE_EXECUTABLE
