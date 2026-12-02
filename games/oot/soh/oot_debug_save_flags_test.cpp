/**
 * @file oot_debug_save_flags_test.cpp
 * Rando-tier lock for #1879 (SoH 7459f6b90, upstream PR 7311):
 *   (a) Title attract save (fileNum 0xFF, GAMEMODE_TITLE_SCREEN, mode 2):
 *       healthCapacity == 0xE0 and RAND_INF_CAN_SWIM is set.
 *   (b) Debug save, key cleared (mode 1, fileNum 0, GAMEMODE_NORMAL):
 *       healthCapacity == 0xE0, rupees == 150, ability flags + bean souls set.
 *   (c) Mode 0 (fileNum 0, GAMEMODE_NORMAL, mode 0):
 *       healthCapacity == STARTING_HEALTH, rupees == 0, RAND_INF_CAN_SWIM clear.
 *   (d) Maxed, mode 2 (fileNum 0, GAMEMODE_NORMAL, mode 2):
 *       maxed fields, ocarina on C-right (buttonItems[3]), dungeonItems[19] == 7, dungeonKeys[0] == 9,
 *       gsTokens == 100, and ability flags set.
 * CTest label "rando", row OoTDebugSaveFlags in CMake/SingleExecutable.cmake,
 * dispatch "oot-debug-save-flags" in src/common/test_runner.cpp.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>

#include <libultraship/libultraship.h>
#include <libultraship/bridge/consolevariablebridge.h>

#include <z64.h>
#include "variables.h"
#include "macros.h"
#include "soh/Enhancements/randomizer/randomizerTypes.h"
#include "soh/GameVersions.h"
#include "soh/SaveManager.h"
#include "soh/cvar_prefixes.h"

extern "C" void Save_InitFile(int isDebug);
extern "C" s32 Flags_GetRandomizerInf(RandomizerInf flag);

namespace {

#define DSF_ASSERT(cond, ...)                               \
    do {                                                    \
        if (!(cond)) {                                      \
            printf("[TEST] FAIL (oot-debug-save-flags): "); \
            printf(__VA_ARGS__);                            \
            printf(" (%s:%d)\n", __FILE__, __LINE__);       \
            failures++;                                     \
        }                                                   \
    } while (0)

struct DsfArchiveVersionAccess : Ship::ArchiveManager {
    using Ship::ArchiveManager::AddGameVersion;
    using Ship::ArchiveManager::ResetVirtualFileSystem;
};

template <typename InspectFn> bool DsfAuthorAndInspect(s32 fileNum, s32 gameMode, InspectFn&& inspect) {
    if (SaveManager::Instance == nullptr || Ship::Context::GetInstance() == nullptr ||
        Ship::Context::GetInstance()->GetResourceManager() == nullptr) {
        return false;
    }
    auto archives = Ship::Context::GetInstance()->GetResourceManager()->GetArchiveManager();
    if (archives == nullptr) {
        return false;
    }

    const bool addedVersion = archives->GetGameVersions().empty();
    if (addedVersion) {
        void (Ship::ArchiveManager::*add)(uint32_t) = &DsfArchiveVersionAccess::AddGameVersion;
        ((*archives).*add)(OOT_NTSC_US_10);
    }

    const auto saved = std::make_unique<SaveContext>(gSaveContext);
    std::memset(&gSaveContext, 0, sizeof(SaveContext));
    gSaveContext.fileNum = fileNum;
    gSaveContext.gameMode = gameMode;
    Save_InitFile(1);

    inspect(gSaveContext);

    gSaveContext = *saved;
    if (addedVersion) {
        void (Ship::ArchiveManager::*reset)() = &DsfArchiveVersionAccess::ResetVirtualFileSystem;
        ((*archives).*reset)();
    }
    return true;
}

} // namespace

extern "C" int OoT_DebugSaveFlags_RunHeadless(void) {
    int failures = 0;

    // (a) Title screen attract save (ignores DebugSaveFileMode)
    CVarSetInteger(CVAR_DEVELOPER_TOOLS("DebugSaveFileMode"), 2);
    {
        const bool ok = DsfAuthorAndInspect(0xFF, GAMEMODE_TITLE_SCREEN, [&](const SaveContext& s) {
            DSF_ASSERT(s.healthCapacity == 0xE0, "leg (a): healthCapacity = 0x%x (want 0xE0)", s.healthCapacity);
            DSF_ASSERT(Flags_GetRandomizerInf(RAND_INF_CAN_SWIM) != 0,
                       "leg (a): RAND_INF_CAN_SWIM expected set on attract debug save");
        });
        DSF_ASSERT(ok, "leg (a): SaveManager/Ship::Context/ResourceManager unavailable");
    }
    CVarClear(CVAR_DEVELOPER_TOOLS("DebugSaveFileMode"));

    // (b) Debug save with key cleared (default mode 1)
    {
        const bool ok = DsfAuthorAndInspect(0, GAMEMODE_NORMAL, [&](const SaveContext& s) {
            DSF_ASSERT(s.healthCapacity == 0xE0, "leg (b): healthCapacity = 0x%x (want 0xE0)", s.healthCapacity);
            DSF_ASSERT(s.rupees == 150, "leg (b): rupees = %d (want 150)", s.rupees);
            DSF_ASSERT(Flags_GetRandomizerInf(RAND_INF_CAN_SWIM) != 0, "leg (b): RAND_INF_CAN_SWIM not set");
            DSF_ASSERT(Flags_GetRandomizerInf(RAND_INF_HAS_OCARINA_A) != 0, "leg (b): RAND_INF_HAS_OCARINA_A not set");
            DSF_ASSERT(Flags_GetRandomizerInf(RAND_INF_HAS_WALLET) != 0, "leg (b): RAND_INF_HAS_WALLET not set");
            DSF_ASSERT(Flags_GetRandomizerInf(RAND_INF_FISHING_POLE_FOUND) != 0,
                       "leg (b): RAND_INF_FISHING_POLE_FOUND not set");
            DSF_ASSERT(Flags_GetRandomizerInf(RAND_INF_OBTAINED_NAYRUS_LOVE) != 0,
                       "leg (b): RAND_INF_OBTAINED_NAYRUS_LOVE not set");
            DSF_ASSERT(Flags_GetRandomizerInf(RAND_INF_DEATH_MOUNTAIN_CRATER_BEAN_SOUL) != 0,
                       "leg (b): RAND_INF_DEATH_MOUNTAIN_CRATER_BEAN_SOUL not set");
            DSF_ASSERT(Flags_GetRandomizerInf(RAND_INF_ZORAS_RIVER_BEAN_SOUL) != 0,
                       "leg (b): RAND_INF_ZORAS_RIVER_BEAN_SOUL not set");
        });
        DSF_ASSERT(ok, "leg (b): SaveManager/Ship::Context/ResourceManager unavailable");
    }

    // (c) Mode 0: normal save only
    CVarSetInteger(CVAR_DEVELOPER_TOOLS("DebugSaveFileMode"), 0);
    {
        const bool ok = DsfAuthorAndInspect(0, GAMEMODE_NORMAL, [&](const SaveContext& s) {
            DSF_ASSERT(s.healthCapacity == STARTING_HEALTH, "leg (c): healthCapacity = 0x%x (want 0x%x)",
                       s.healthCapacity, STARTING_HEALTH);
            DSF_ASSERT(s.rupees == 0, "leg (c): rupees = %d (want 0)", s.rupees);
            DSF_ASSERT(Flags_GetRandomizerInf(RAND_INF_CAN_SWIM) == 0, "leg (c): RAND_INF_CAN_SWIM expected clear");
        });
        DSF_ASSERT(ok, "leg (c): SaveManager/Ship::Context/ResourceManager unavailable");
    }
    CVarClear(CVAR_DEVELOPER_TOOLS("DebugSaveFileMode"));

    // (d) Mode 2: maxed debug save
    CVarSetInteger(CVAR_DEVELOPER_TOOLS("DebugSaveFileMode"), 2);
    {
        const bool ok = DsfAuthorAndInspect(0, GAMEMODE_NORMAL, [&](const SaveContext& s) {
            DSF_ASSERT(s.healthCapacity == MAX_HEALTH, "leg (d): healthCapacity = 0x%x (want 0x%x)", s.healthCapacity,
                       MAX_HEALTH);
            DSF_ASSERT(s.magicLevel == 2, "leg (d): magicLevel = %d (want 2)", s.magicLevel);
            DSF_ASSERT(s.magic == MAGIC_DOUBLE_METER, "leg (d): magic = 0x%x (want 0x%x)", s.magic, MAGIC_DOUBLE_METER);
            DSF_ASSERT(s.rupees == 500, "leg (d): rupees = %d (want 500)", s.rupees);
            DSF_ASSERT(s.isMagicAcquired == 1, "leg (d): isMagicAcquired = %d (want 1)", s.isMagicAcquired);
            DSF_ASSERT(s.swordHealth == 8, "leg (d): swordHealth = %d (want 8)", s.swordHealth);
            DSF_ASSERT(s.equips.buttonItems[0] == ITEM_SWORD_MASTER, "leg (d): buttonItems[0] = %d (want %d)",
                       s.equips.buttonItems[0], ITEM_SWORD_MASTER);
            DSF_ASSERT(s.equips.buttonItems[3] == ITEM_OCARINA_TIME, "leg (d): buttonItems[3] = %d (want %d)",
                       s.equips.buttonItems[3], ITEM_OCARINA_TIME);
            DSF_ASSERT(s.inventory.items[SLOT_OCARINA] == ITEM_OCARINA_TIME, "leg (d): SLOT_OCARINA = %d (want %d)",
                       s.inventory.items[SLOT_OCARINA], ITEM_OCARINA_TIME);
            DSF_ASSERT(s.inventory.dungeonItems[19] == 7, "leg (d): dungeonItems[19] = %d (want 7)",
                       s.inventory.dungeonItems[19]);
            DSF_ASSERT(s.inventory.dungeonKeys[0] == 9, "leg (d): dungeonKeys[0] = %d (want 9)",
                       s.inventory.dungeonKeys[0]);
            DSF_ASSERT(s.inventory.gsTokens == 100, "leg (d): gsTokens = %d (want 100)", s.inventory.gsTokens);
            DSF_ASSERT(Flags_GetRandomizerInf(RAND_INF_CAN_SWIM) != 0, "leg (d): RAND_INF_CAN_SWIM not set");
            DSF_ASSERT(Flags_GetRandomizerInf(RAND_INF_OBTAINED_ROCS_FEATHER) != 0,
                       "leg (d): RAND_INF_OBTAINED_ROCS_FEATHER not set");
            DSF_ASSERT(Flags_GetRandomizerInf(RAND_INF_OBTAINED_NAYRUS_LOVE) != 0,
                       "leg (d): RAND_INF_OBTAINED_NAYRUS_LOVE not set");
        });
        DSF_ASSERT(ok, "leg (d): SaveManager/Ship::Context/ResourceManager unavailable");
    }
    CVarClear(CVAR_DEVELOPER_TOOLS("DebugSaveFileMode"));

    printf("[TEST] oot-debug-save-flags: %s (%d failure(s))\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures;
}

#endif // RSBS_SINGLE_EXECUTABLE
