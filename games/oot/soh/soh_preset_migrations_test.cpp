/**
 * @file soh_preset_migrations_test.cpp
 * ROM-free, display-free lock for #1842 (backport packet from #1733: upstream
 * PRs 7312 and 5994). CTest label "redship", row OoTPresetMigrations in
 * CMake/SingleExecutable.cmake, dispatch "oot-preset-migrations" in
 * src/common/test_runner.cpp.
 *
 * Legs:
 *   1. SOH::GetConfigVersion parses uint ConfigVersion or returns the default.
 *   2. SOH::GetLatestConfigVersion() == 14 (GetVersionUpdaters list).
 *   3. SOH::RunVersionUpdatesFrom runs updaters > fromVersion only (11 -> runs
 *      only versions 12 and 13; 10 -> version 11 retires SkipChildZelda/KakarikoGate
 *      into StartingZeldasLetter + RO_WEIRD_EGG_SKIP_TALON), restoring all 4
 *      CVars.
 *   4. All nine shipped built-in presets under games/oot/assets/custom/presets/
 *      parse and carry ConfigVersion == 11.
 *   5. DeletePreset via Presets_DeleteInFolderForTest deletes the target file
 *      from disk and leaves sibling presets intact.
 *   6. Source text call sites in OTRGlobals.cpp (InitOTRImpl,
 *      SoH_HandleConfigDrop) and Presets.cpp (applyPreset, SavePreset); for
 *      #1934, applyPreset's version gate opens on any applied block
 *      (anyApplied), not only on the Rando Settings block.
 *   7. #1934: the gate's body over the live CVar store. RunVersionUpdatesFrom(3)
 *      leaves a store at the latest version untouched (run only after checking
 *      that the store holds no key a version 4 to 13 step would move or
 *      clear), and an old Enhancements block's File Select keys move to the
 *      names the options read.
 *   8. Version 13 (SoH d923dd3a4, upstream PR 7514): Sleeping Waterfall's two
 *      keys (randomizer setting, time saver) move to Sleepless Waterfall's, and
 *      a value already under the new name wins (rename-if-absent).
 *   9. Version 14 (2Ship upstream PR 1933, #1755): Majora's Mask's retired
 *      Persistent Bunny Hood state key is cleared, the option's own key is not.
 *
 * #1934 drives no applyPreset: its SetBlock saves the config file the gate tree
 * shares (the config-contamination class), and its ShipInit::InitAll runs every
 * OoT registrar, which no ROM-free row does. Leg 6 proves the gate, leg 7 what
 * the gate runs.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

#include "soh/config/ConfigUpdaters.h"
#include "Enhancements/Presets/Presets.h"
#include "soh/Enhancements/randomizer/randomizerTypes.h"
#include "test_scratch.h"
#include "cvar_shared_keys.h"

#include <libultraship/bridge/consolevariablebridge.h>
#include <nlohmann/json.hpp>

#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {

#define PM_ASSERT(cond, ...)                          \
    do {                                              \
        if (!(cond)) {                                \
            printf("[TEST] FAIL: ");                  \
            printf(__VA_ARGS__);                      \
            printf(" (%s:%d)\n", __FILE__, __LINE__); \
            failures++;                               \
        }                                             \
    } while (0)

struct SavedIntCvar {
    const char* key;
    bool present;
    int32_t value;
};

class ScopedCvarBackup {
  public:
    explicit ScopedCvarBackup(const std::vector<const char*>& keys) {
        mEntries.reserve(keys.size());
        for (const char* key : keys) {
            const bool present = (CVarGet(key) != nullptr);
            const int32_t value = present ? CVarGetInteger(key, 0) : 0;
            mEntries.push_back({ key, present, value });
        }
    }

    ~ScopedCvarBackup() {
        for (const SavedIntCvar& entry : mEntries) {
            if (entry.present) {
                CVarSetInteger(entry.key, entry.value);
            } else {
                CVarClear(entry.key);
            }
        }
    }

  private:
    std::vector<SavedIntCvar> mEntries;
};

void PmWriteFile(const std::filesystem::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary);
    out << text;
}

std::string PmReadSource(const char* sourceDir, const char* relPath) {
    std::ifstream in(std::string(sourceDir) + "/" + relPath, std::ios::binary);
    if (!in) {
        return std::string();
    }
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    // Normalize CRLF checkouts to LF so function delimiters match uniformly.
    std::string normalized;
    normalized.reserve(text.size());
    for (const char c : text) {
        if (c != '\r') {
            normalized += c;
        }
    }
    return normalized;
}

std::string PmSliceBetween(const std::string& src, const char* start, const char* end) {
    const size_t at = src.find(start);
    if (at == std::string::npos || src.find(start, at + 1) != std::string::npos) {
        return std::string();
    }
    const size_t close = src.find(end, at);
    if (close == std::string::npos) {
        return std::string();
    }
    return src.substr(at, close - at);
}

// The `from` key of every row of the version 4 to 13 tables in ConfigMigrators.h (the tables that
// RunVersionUpdatesFrom(3) walks), read from the source text: the header defines those tables, so no second TU may
// include it. Each row opens `{ MigrationAction::<Action>, "<from>"`.
std::vector<std::string> PmMigrationFromKeysV4On(const std::string& migratorsSrc) {
    std::vector<std::string> keys;
    size_t at = migratorsSrc.find("\nstd::vector<Migration> version4Migrations = {");
    if (at == std::string::npos) {
        return keys;
    }
    const std::string rowOpen = "{ MigrationAction::";
    while ((at = migratorsSrc.find(rowOpen, at)) != std::string::npos) {
        const size_t open = migratorsSrc.find('"', at);
        const size_t close = open == std::string::npos ? std::string::npos : migratorsSrc.find('"', open + 1);
        if (close == std::string::npos) {
            break;
        }
        keys.push_back(migratorsSrc.substr(open + 1, close - open - 1));
        at = close + 1;
    }
    return keys;
}

} // namespace

extern "C" int Soh_PresetMigrations_RunHeadless(const char* sourceDir) {
    printf("[TEST] oot-preset-migrations: ConfigVersion migrations, shipped preset stamps, and DeletePreset seam "
           "(#1842)\n");
    int failures = 0;

    // Leg 1: SOH::GetConfigVersion (parsed from JSON text so integers are unsigned).
    try {
        const nlohmann::json missing = nlohmann::json::parse("{}");
        const nlohmann::json valid = nlohmann::json::parse("{\"ConfigVersion\": 5}");
        const nlohmann::json negative = nlohmann::json::parse("{\"ConfigVersion\": -1}");
        const nlohmann::json asString = nlohmann::json::parse("{\"ConfigVersion\": \"7\"}");

        PM_ASSERT(SOH::GetConfigVersion(missing, 3) == 3,
                  "leg 1: missing ConfigVersion should return default 3, got %u", SOH::GetConfigVersion(missing, 3));
        PM_ASSERT(SOH::GetConfigVersion(valid, 3) == 5, "leg 1: ConfigVersion 5 should return 5, got %u",
                  SOH::GetConfigVersion(valid, 3));
        PM_ASSERT(SOH::GetConfigVersion(negative, 3) == 3,
                  "leg 1: negative ConfigVersion should return default 3, got %u", SOH::GetConfigVersion(negative, 3));
        PM_ASSERT(SOH::GetConfigVersion(asString, 3) == 3,
                  "leg 1: string ConfigVersion should return default 3, got %u", SOH::GetConfigVersion(asString, 3));
    } catch (const std::exception& e) { PM_ASSERT(false, "leg 1: unexpected exception: %s", e.what()); } catch (...) {
        PM_ASSERT(false, "leg 1: unexpected non-std exception");
    }

    // Leg 2: SOH::GetLatestConfigVersion() == 14 (from GetVersionUpdaters, the list InitOTRImpl registers).
    const uint32_t latestVersion = SOH::GetLatestConfigVersion();
    PM_ASSERT(latestVersion == 14,
              "leg 2: expected GetLatestConfigVersion() == 14 (matching GetVersionUpdaters registered by InitOTRImpl), "
              "got %u",
              latestVersion);

    // Leg 3: SOH::RunVersionUpdatesFrom over the live CVar store (restoring all 4 v11 keys). A call below 10 runs steps
    // whose keys this leg does not restore: only leg 7a makes one, and only over a store it has checked is at the
    // latest version.
    {
        ScopedCvarBackup cvarBackup({
            "gRandoSettings.SkipChildZelda",
            "gRandoSettings.StartingZeldasLetter",
            "gRandoSettings.ShuffleWeirdEgg",
            "gRandoSettings.KakarikoGate",
        });

        CVarSetInteger("gRandoSettings.SkipChildZelda", 1);
        CVarClear("gRandoSettings.StartingZeldasLetter");
        CVarClear("gRandoSettings.ShuffleWeirdEgg");

        SOH::RunVersionUpdatesFrom(11);
        PM_ASSERT(CVarGet("gRandoSettings.SkipChildZelda") != nullptr &&
                      CVarGetInteger("gRandoSettings.SkipChildZelda", 0) == 1,
                  "leg 3: RunVersionUpdatesFrom(11) must not clear SkipChildZelda");
        PM_ASSERT(CVarGet("gRandoSettings.StartingZeldasLetter") == nullptr,
                  "leg 3: RunVersionUpdatesFrom(11) must not set StartingZeldasLetter");

        SOH::RunVersionUpdatesFrom(10);
        PM_ASSERT(CVarGetInteger("gRandoSettings.StartingZeldasLetter", 0) == 1,
                  "leg 3: RunVersionUpdatesFrom(10) must set StartingZeldasLetter to 1");
        PM_ASSERT(CVarGetInteger("gRandoSettings.ShuffleWeirdEgg", -1) == RO_WEIRD_EGG_SKIP_TALON,
                  "leg 3: RunVersionUpdatesFrom(10) must set ShuffleWeirdEgg to RO_WEIRD_EGG_SKIP_TALON");
        PM_ASSERT(CVarGet("gRandoSettings.SkipChildZelda") == nullptr,
                  "leg 3: RunVersionUpdatesFrom(10) must clear SkipChildZelda");
    }

    // Leg 4: All nine shipped built-in presets parse and carry ConfigVersion == 11.
    if (sourceDir == nullptr || sourceDir[0] == '\0') {
        PM_ASSERT(false, "leg 4: sourceDir is null or empty");
    } else {
        const std::vector<const char*> builtInPresets = {
            "Enhancements - Curated First Time Vanilla.json",
            "Enhancements - Curated Randomizer.json",
            "Enhancements - Curated Returning Vanilla.json",
            "Enhancements - Reset to Default.json",
            "Rando Seed Settings - Advanced.json",
            "Rando Seed Settings - Beginner.json",
            "Rando Seed Settings - Hell Mode.json",
            "Rando Seed Settings - Reset to Default.json",
            "Rando Seed Settings - Standard.json",
        };
        const std::filesystem::path presetDir =
            std::filesystem::path(sourceDir) / "games" / "oot" / "assets" / "custom" / "presets";
        for (const char* fileName : builtInPresets) {
            const std::filesystem::path presetPath = presetDir / fileName;
            try {
                std::ifstream ifs(presetPath);
                PM_ASSERT(ifs.is_open(), "leg 4: failed to open shipped preset %s", fileName);
                if (ifs.is_open()) {
                    const nlohmann::json json = nlohmann::json::parse(ifs);
                    const uint32_t ver = SOH::GetConfigVersion(json, 3);
                    PM_ASSERT(ver == 11, "leg 4: shipped preset %s must have ConfigVersion == 11, got %u", fileName,
                              ver);
                }
            } catch (const std::exception& e) {
                PM_ASSERT(false, "leg 4: failed to parse shipped preset %s: %s", fileName, e.what());
            } catch (...) { PM_ASSERT(false, "leg 4: non-std exception parsing shipped preset %s", fileName); }
        }
    }

    // Leg 5: DeletePreset through Presets_DeleteInFolderForTest seam.
    {
        const std::filesystem::path dir = rsbs::test::ScratchDir("rsbs_soh_preset_migrations_test");
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
        std::filesystem::create_directories(dir, ec);
        PmWriteFile(dir / "RsbsPresetA.json",
                    "{\n    \"presetName\": \"RsbsPresetA\",\n    \"fileType\": 0,\n    \"blocks\": {}\n}\n");
        PmWriteFile(dir / "RsbsPresetB.json",
                    "{\n    \"presetName\": \"RsbsPresetB\",\n    \"fileType\": 0,\n    \"blocks\": {}\n}\n");

        const std::vector<std::string> remaining = Presets_DeleteInFolderForTest(dir.string(), "RsbsPresetA");
        PM_ASSERT(!std::filesystem::exists(dir / "RsbsPresetA.json"),
                  "leg 5: RsbsPresetA.json must be removed from disk");
        PM_ASSERT(std::filesystem::exists(dir / "RsbsPresetB.json"), "leg 5: RsbsPresetB.json must remain on disk");
        PM_ASSERT(remaining.size() == 1 && remaining[0] == "RsbsPresetB",
                  "leg 5: expected remaining presets == {\"RsbsPresetB\"}, got %zu entry(s)", remaining.size());

        std::filesystem::remove_all(dir, ec);
    }

    // Leg 6: Source text call-site checks.
    if (sourceDir == nullptr || sourceDir[0] == '\0') {
        PM_ASSERT(false, "leg 6: sourceDir is null or empty");
    } else {
        const std::string otrGlobals = PmReadSource(sourceDir, "games/oot/soh/OTRGlobals.cpp");
        PM_ASSERT(!otrGlobals.empty(), "leg 6: failed to read games/oot/soh/OTRGlobals.cpp");
        if (!otrGlobals.empty()) {
            const std::string initOtrImpl = PmSliceBetween(otrGlobals, "\nstatic void InitOTRImpl(", "\n}\n");
            PM_ASSERT(!initOtrImpl.empty(), "leg 6: InitOTRImpl must be found once in OTRGlobals.cpp");
            if (!initOtrImpl.empty()) {
                PM_ASSERT(initOtrImpl.find("SOH::RegisterVersionUpdaters(conf.get());") != std::string::npos,
                          "leg 6: InitOTRImpl must call SOH::RegisterVersionUpdaters(conf.get())");
                PM_ASSERT(initOtrImpl.find("RegisterVersionUpdater(std::make_shared") == std::string::npos,
                          "leg 6: InitOTRImpl must not register updaters individually");
            }

            const std::string handleConfigDrop =
                PmSliceBetween(otrGlobals, "\nbool SoH_HandleConfigDrop(char* filePath) {", "\n}\n");
            PM_ASSERT(!handleConfigDrop.empty(), "leg 6: SoH_HandleConfigDrop must be found once in OTRGlobals.cpp");
            if (!handleConfigDrop.empty()) {
                const size_t runPos = handleConfigDrop.find("SOH::RunVersionUpdatesFrom(configVersion);");
                const size_t updatePos = handleConfigDrop.find("Rando::Settings::GetInstance()->UpdateAllOptions();");
                PM_ASSERT(runPos != std::string::npos && updatePos != std::string::npos && runPos < updatePos,
                          "leg 6: SoH_HandleConfigDrop must call SOH::RunVersionUpdatesFrom(configVersion) before "
                          "UpdateAllOptions");
            }
        }

        const std::string presetsCpp = PmReadSource(sourceDir, "games/oot/soh/Enhancements/Presets/Presets.cpp");
        PM_ASSERT(!presetsCpp.empty(), "leg 6: failed to read games/oot/soh/Enhancements/Presets/Presets.cpp");
        if (!presetsCpp.empty()) {
            const std::string applyPresetBody = PmSliceBetween(presetsCpp, "\nvoid applyPreset(", "\n}\n");
            PM_ASSERT(!applyPresetBody.empty(), "leg 6: applyPreset must be found once in Presets.cpp");
            if (!applyPresetBody.empty()) {
                const size_t runPos = applyPresetBody.find("SOH::RunVersionUpdatesFrom(presetVersion);");
                const size_t initPos = applyPresetBody.find("ShipInit::InitAll();");
                PM_ASSERT(runPos != std::string::npos && initPos != std::string::npos && runPos < initPos,
                          "leg 6: applyPreset must call SOH::RunVersionUpdatesFrom(presetVersion) before "
                          "ShipInit::InitAll()");

                // #1934: every applied block, not only Rando Settings, opens the key migration. anyApplied is set
                // once a block is past the includeSections skip and the #1368 refusal and its keys are written,
                // before the Rando Settings branch (so a refused or unticked Rando Settings block never sets it, and
                // any other block always does); the version gate tests it; the option refresh stays on randoApplied.
                const size_t refusalPos = applyPresetBody.find("ComboPresetProfile_RefusalNote()");
                const size_t setBlockPos =
                    applyPresetBody.find("SetBlock(fmt::format(\"{}.{}\", \"CVars\", item.key())");
                const size_t anySetPos = applyPresetBody.find("anyApplied = true;");
                const size_t randoBranchPos =
                    anySetPos == std::string::npos
                        ? std::string::npos
                        : applyPresetBody.find("if (i == PRESET_SECTION_RANDOMIZER) {", anySetPos);
                const size_t randoSetPos = applyPresetBody.find("randoApplied = true;");
                PM_ASSERT(anySetPos != std::string::npos &&
                              applyPresetBody.find("anyApplied = true;", anySetPos + 1) == std::string::npos,
                          "leg 6 (#1934): applyPreset must set anyApplied = true exactly once");
                PM_ASSERT(refusalPos != std::string::npos && setBlockPos != std::string::npos &&
                              anySetPos != std::string::npos && refusalPos < anySetPos && setBlockPos < anySetPos,
                          "leg 6 (#1934): anyApplied = true must follow the #1368 refusal and the block's SetBlock");
                PM_ASSERT(randoBranchPos != std::string::npos && randoSetPos != std::string::npos &&
                              randoBranchPos < randoSetPos,
                          "leg 6 (#1934): anyApplied = true must precede the Rando Settings branch, not sit inside it");

                const size_t anyGatePos = applyPresetBody.find("if (anyApplied) {");
                const size_t randoGatePos = applyPresetBody.find("if (randoApplied) {");
                const size_t updateAllPos = applyPresetBody.find("Rando::Settings::GetInstance()->UpdateAllOptions();");
                PM_ASSERT(anyGatePos != std::string::npos && runPos != std::string::npos && anyGatePos < runPos,
                          "leg 6 (#1934): SOH::RunVersionUpdatesFrom(presetVersion) must sit under if (anyApplied)");
                PM_ASSERT(randoGatePos != std::string::npos && runPos != std::string::npos && runPos < randoGatePos &&
                              updateAllPos != std::string::npos && randoGatePos < updateAllPos,
                          "leg 6 (#1934): the migration must close before if (randoApplied), which keeps "
                          "UpdateAllOptions");
            }

            const std::string savePresetBody = PmSliceBetween(presetsCpp, "\nvoid SavePreset(", "\n}\n");
            PM_ASSERT(!savePresetBody.empty(), "leg 6: SavePreset must be found once in Presets.cpp");
            if (!savePresetBody.empty()) {
                PM_ASSERT(savePresetBody.find("[\"ConfigVersion\"] = SOH::GetLatestConfigVersion();") !=
                              std::string::npos,
                          "leg 6: SavePreset must stamp [\"ConfigVersion\"] = SOH::GetLatestConfigVersion()");
            }
        }
    }

    // Leg 7 (#1934): what applyPreset's version gate does once any block is applied, over the live CVar store.
    // (a) A store at the latest version: every step from the oldest version a preset can name is a no-op, so settings
    //     a preset did not bring (here a player's latest-spelled keys, one per step that moves, sets or resets a
    //     value, most of them off their defaults) are left alone.
    // (b) The keys an old Enhancements block leaves (SetBlock writes them under the names the file holds) move to the
    //     names the File Select options read, from the preset's own ConfigVersion.
    {
        const std::vector<const char*> backupKeys = {
            "gAudioEditor.SeqNameOverlay",
            "gAudioEditor.SeqNameNotification",
            "gSettings.WalkModifier.Mapping1",
            "gCheats.SpeedModifier.Value",
            "gRandoSettings.LogicRules",
            "gSettings.Audio.MasterVolume",
            "gSettings.Volume.Master",
            "gEnhancements.Timesavers.FastChests",
            "gEnhancements.FastChests",
            "gEnhancements.Graphics.IncreaseActorDrawDistance",
            "gEnhancements.DisableDrawDistance",
            "gEnhancements.Camera.FirstPerson.DisableFirstPersonAutoCenterView",
            "gSettings.DisableFirstPersonAutoCenterView",
            "gRandoSettings.SkipChildZelda",
            "gRandoSettings.KakarikoGate",
            "gRandoSettings.StartingZeldasLetter",
            "gRandoSettings.ShuffleWeirdEgg",
            "gEnhancements.FileSelectMoreInfo",
            "gEnhancements.TimeFlowFileSelect",
            "gEnhancements.FileSelect.MoreInfo",
            "gEnhancements.FileSelect.TimeFlow",
            "gEnhancements.TimeSavers.SleepingWaterfall",
            "gEnhancements.TimeSavers.SleeplessWaterfall",
            "gRandoSettings.SleepingWaterfall",
            "gRandoSettings.SleeplessWaterfall",
            "gEnhancements.Masks.PersistentBunnyHood.State",
        };
        ScopedCvarBackup cvarBackup(backupKeys);

        // (a) RunVersionUpdatesFrom(3) walks the version 4 to 13 steps over the whole store, and the backup above
        //     restores only the keys it names. So the call runs only when the store holds no other key a step can
        //     move or clear (the `from` key of any row of the version 4 to 13 tables in ConfigMigrators.h, or an MM
        //     float volume key of RSBS::kConvergedKeys, which version 7 converts); otherwise the leg fails without
        //     running it, rather than change a key it cannot put back.
        bool pmStoreAtLatest = false;
        {
            const std::string migratorsSrc = (sourceDir == nullptr || sourceDir[0] == '\0')
                                                 ? std::string()
                                                 : PmReadSource(sourceDir, "games/oot/soh/config/ConfigMigrators.h");
            std::vector<std::string> stepKeys = PmMigrationFromKeysV4On(migratorsSrc);
            const size_t tableRows = stepKeys.size();
            // 70 rows today (version 4: 2, 6: 9, 7: 3, 8: 23, 9: 27, 10: 1, 12: 2, 13: 2, 14: 1); fewer than 67 means
            // the parse broke.
            PM_ASSERT(tableRows >= 67,
                      "leg 7a (#1934): expected at least 67 rows in the version 4 to 13 tables of ConfigMigrators.h, "
                      "read %zu",
                      tableRows);
            pmStoreAtLatest = (tableRows >= 67);
            for (const RSBS::ConvergedKey& converged : RSBS::kConvergedKeys) {
                if (converged.scaledPercent) {
                    stepKeys.push_back(converged.legacy);
                }
            }
            for (const std::string& stepKey : stepKeys) {
                bool restored = false;
                for (const char* backupKey : backupKeys) {
                    restored = restored || (stepKey == backupKey);
                }
                if (!restored && CVarGet(stepKey.c_str()) != nullptr) {
                    PM_ASSERT(false,
                              "leg 7a (#1934): the store holds %s, which a step below the latest version would move or "
                              "clear and this leg cannot restore; RunVersionUpdatesFrom(3) not run",
                              stepKey.c_str());
                    pmStoreAtLatest = false;
                }
            }
        }

        // Old spellings absent, as on a store the boot migration brought to the latest version.
        const std::vector<const char*> legacyKeys = {
            "gAudioEditor.SeqNameOverlay",
            "gSettings.WalkModifier.Mapping1",
            "gSettings.Audio.MasterVolume",
            "gEnhancements.Timesavers.FastChests",
            "gEnhancements.Graphics.IncreaseActorDrawDistance",
            "gEnhancements.Camera.FirstPerson.DisableFirstPersonAutoCenterView",
            "gRandoSettings.SkipChildZelda",
            "gRandoSettings.KakarikoGate",
            "gEnhancements.FileSelectMoreInfo",
            "gEnhancements.TimeFlowFileSelect",
            "gEnhancements.TimeSavers.SleepingWaterfall",
            "gRandoSettings.SleepingWaterfall",
            "gEnhancements.Masks.PersistentBunnyHood.State",
        };
        for (const char* key : legacyKeys) {
            CVarClear(key);
        }
        struct PmLiveProbe {
            const char* key;
            int32_t value;
        };
        const PmLiveProbe probes[] = {
            { "gAudioEditor.SeqNameNotification", 1 },            // v4 rename target
            { "gRandoSettings.LogicRules", RO_LOGIC_NO_LOGIC },   // v5 resets only the retired value 2
            { "gCheats.SpeedModifier.Value", 3 },                 // v6 rename target
            { "gSettings.Volume.Master", 42 },                    // v7 float-to-percent target
            { "gEnhancements.FastChests", 1 },                    // v8 rename target
            { "gEnhancements.DisableDrawDistance", 4 },           // v9 rename target
            { "gSettings.DisableFirstPersonAutoCenterView", 1 },  // v10 rename target
            { "gRandoSettings.StartingZeldasLetter", 0 },         // v11 sets it only from SkipChildZelda
            { "gRandoSettings.ShuffleWeirdEgg", 0 },              // v11 sets it only from SkipChildZelda
            { "gEnhancements.FileSelect.MoreInfo", 0 },           // v12 rename target (player turned it off)
            { "gEnhancements.FileSelect.TimeFlow", 1 },           // v12 rename target
            { "gRandoSettings.SleeplessWaterfall", 1 },           // v13 rename target
            { "gEnhancements.TimeSavers.SleeplessWaterfall", 2 }, // v13 rename target
        };
        for (const PmLiveProbe& probe : probes) {
            CVarSetInteger(probe.key, probe.value);
        }
        if (pmStoreAtLatest) {
            SOH::RunVersionUpdatesFrom(3);
            for (const PmLiveProbe& probe : probes) {
                PM_ASSERT(CVarGet(probe.key) != nullptr && CVarGetInteger(probe.key, probe.value + 1) == probe.value,
                          "leg 7a (#1934): a store at the latest version must keep %s == %d after "
                          "RunVersionUpdatesFrom(3)",
                          probe.key, probe.value);
            }
            for (const char* key : legacyKeys) {
                PM_ASSERT(CVarGet(key) == nullptr, "leg 7a (#1934): RunVersionUpdatesFrom(3) must not create %s", key);
            }
        }

        // (b) An Enhancements block saved at ConfigVersion 11, as SetBlock leaves it.
        CVarClear("gEnhancements.FileSelect.MoreInfo");
        CVarClear("gEnhancements.FileSelect.TimeFlow");
        CVarSetInteger("gEnhancements.FileSelectMoreInfo", 1);
        CVarSetInteger("gEnhancements.TimeFlowFileSelect", 1);
        try {
            const nlohmann::json oldPreset = nlohmann::json::parse(
                "{\"presetName\": \"RsbsOldPreset\", \"ConfigVersion\": 11, \"blocks\": {\"enhancements\": "
                "{\"gEnhancements\": {\"FileSelectMoreInfo\": 1, \"TimeFlowFileSelect\": 1}}}}");
            const uint32_t presetVersion = SOH::GetConfigVersion(oldPreset, 3);
            PM_ASSERT(presetVersion == 11 && presetVersion < SOH::GetLatestConfigVersion(),
                      "leg 7b (#1934): the old preset must read as ConfigVersion 11, below the latest, got %u",
                      presetVersion);
            SOH::RunVersionUpdatesFrom(presetVersion);
        } catch (const std::exception& e) { PM_ASSERT(false, "leg 7b: unexpected exception: %s", e.what()); }
        PM_ASSERT(CVarGetInteger("gEnhancements.FileSelect.MoreInfo", 0) == 1 &&
                      CVarGetInteger("gEnhancements.FileSelect.TimeFlow", 0) == 1,
                  "leg 7b (#1934): More Info and Passage of Time must read 1 under their new keys");
        PM_ASSERT(CVarGet("gEnhancements.FileSelectMoreInfo") == nullptr &&
                      CVarGet("gEnhancements.TimeFlowFileSelect") == nullptr,
                  "leg 7b (#1934): the old File Select keys must be gone");
    }

    // Leg 8: version 13 (SoH d923dd3a4, upstream PR 7514), Sleeping Waterfall -> Sleepless Waterfall, rename-if-absent.
    {
        const char* const oldRando = "gRandoSettings.SleepingWaterfall";
        const char* const newRando = "gRandoSettings.SleeplessWaterfall";
        const char* const oldTimeSaver = "gEnhancements.TimeSavers.SleepingWaterfall";
        const char* const newTimeSaver = "gEnhancements.TimeSavers.SleeplessWaterfall";
        ScopedCvarBackup cvarBackup({ oldRando, newRando, oldTimeSaver, newTimeSaver });

        // (a) Only the old keys: both values move to the new names and the old keys are gone.
        CVarClear(newRando);
        CVarClear(newTimeSaver);
        CVarSetInteger(oldRando, 1);
        CVarSetInteger(oldTimeSaver, 2);
        SOH::RunVersionUpdatesFrom(12);
        PM_ASSERT(CVarGet(newRando) != nullptr && CVarGetInteger(newRando, 0) == 1,
                  "leg 8a: RunVersionUpdatesFrom(12) must move gRandoSettings.SleepingWaterfall = 1 to %s", newRando);
        PM_ASSERT(CVarGet(newTimeSaver) != nullptr && CVarGetInteger(newTimeSaver, 0) == 2,
                  "leg 8a: RunVersionUpdatesFrom(12) must move the time saver's 2 to %s", newTimeSaver);
        PM_ASSERT(CVarGet(oldRando) == nullptr && CVarGet(oldTimeSaver) == nullptr,
                  "leg 8a: RunVersionUpdatesFrom(12) must clear both Sleeping Waterfall keys");

        // (b) Both spellings: the value already under the new name wins, and the old key is cleared anyway.
        CVarSetInteger(oldRando, 1);
        CVarSetInteger(newRando, 0);
        SOH::RunVersionUpdatesFrom(12);
        PM_ASSERT(CVarGet(newRando) != nullptr && CVarGetInteger(newRando, 1) == 0,
                  "leg 8b: a live %s = 0 must survive an old gRandoSettings.SleepingWaterfall = 1", newRando);
        PM_ASSERT(CVarGet(oldRando) == nullptr, "leg 8b: the old key must be cleared even when the new one wins");

        // (c) From version 13 on, version 13 does not run: an old key is left where it is.
        CVarSetInteger(oldRando, 1);
        SOH::RunVersionUpdatesFrom(13);
        PM_ASSERT(CVarGet(oldRando) != nullptr, "leg 8c: RunVersionUpdatesFrom(13) must not run version 13");
    }

    // Leg 9: version 14 (2Ship upstream PR 1933, #1755). Persistent Bunny Hood's state is kept in the file now, so the
    // process-wide key that held it is cleared; the option's own key stays.
    {
        const char* const retired = "gEnhancements.Masks.PersistentBunnyHood.State";
        const char* const option = RSBS_CVAR_MM_MASKS_PERSISTENT_BUNNY_HOOD;
        ScopedCvarBackup cvarBackup({ retired, option });

        CVarSetInteger(retired, 1);
        CVarSetInteger(option, 1);
        SOH::RunVersionUpdatesFrom(13);
        PM_ASSERT(
            CVarGet(retired) == nullptr,
            "leg 9: RunVersionUpdatesFrom(13) must clear the retired gEnhancements.Masks.PersistentBunnyHood.State");
        PM_ASSERT(CVarGet(option) != nullptr && CVarGetInteger(option, 0) == 1,
                  "leg 9: version 14 must leave the Persistent Bunny Hood option itself at 1");

        // From the latest version nothing runs.
        CVarSetInteger(retired, 1);
        SOH::RunVersionUpdatesFrom(14);
        PM_ASSERT(CVarGet(retired) != nullptr, "leg 9: RunVersionUpdatesFrom(14) must not run version 14");
    }

    printf("[TEST] oot-preset-migrations: %s (%d failure(s))\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures;
}

#endif // RSBS_SINGLE_EXECUTABLE
