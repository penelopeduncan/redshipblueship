/**
 * @file oot_grass_names_1746_test.cpp
 * Lock for #1844 (slice of #1746): OoT grass and Market Guard House GS short
 * names, spoiler names, locationNameToEnum round-trip, and
 * ParseExcludedLocationsJson behaviour after porting SoH 7899b6a04 (upstream
 * PR 6347).
 *
 * Rando-tier row `oot-grass-names-1746` (CTest OoTGrassNames1746), dispatch in
 * src/common/test_runner.cpp, same bring-up as OoTTrickText1746.
 */

#include "soh/Enhancements/randomizer/SeedContext.h"
#include "soh/Enhancements/randomizer/randomizerTypes.h"
#include "soh/Enhancements/randomizer/settings.h"
#include "soh/Enhancements/randomizer/static_data.h"
#include "soh/OTRGlobals.h"

#include <nlohmann/json.hpp>

#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>

namespace {

int sGn1746Failures = 0;

void Gn1746CheckStr(const char* leg, const std::string& got, const std::string& expected, const char* detail) {
    if (got != expected) {
        std::printf("[TEST] FAIL (%s): %s\n  expected: \"%s\"\n  got:      \"%s\"\n", leg, detail, expected.c_str(),
                    got.c_str());
        ++sGn1746Failures;
        return;
    }
    std::printf("[TEST]   ok (%s): %s\n", leg, detail);
}

void Gn1746CheckBool(const char* leg, bool cond, const char* detail) {
    if (!cond) {
        std::printf("[TEST] FAIL (%s): %s\n", leg, detail);
        ++sGn1746Failures;
        return;
    }
    std::printf("[TEST]   ok (%s): %s\n", leg, detail);
}

struct Gn1746RenameRow {
    RandomizerCheck rc;
    const char* newShortName;
    const char* newSpoilerName;
    const char* oldSpoilerName;
};

const Gn1746RenameRow kGn1746RenamedChecks[] = {
    // Market Grass 1..8 (8)
    { RC_MARKET_GRASS_1, "Grass 1", "Market Grass 1", "Market Market Grass 1" },
    { RC_MARKET_GRASS_2, "Grass 2", "Market Grass 2", "Market Market Grass 2" },
    { RC_MARKET_GRASS_3, "Grass 3", "Market Grass 3", "Market Market Grass 3" },
    { RC_MARKET_GRASS_4, "Grass 4", "Market Grass 4", "Market Market Grass 4" },
    { RC_MARKET_GRASS_5, "Grass 5", "Market Grass 5", "Market Market Grass 5" },
    { RC_MARKET_GRASS_6, "Grass 6", "Market Grass 6", "Market Market Grass 6" },
    { RC_MARKET_GRASS_7, "Grass 7", "Market Grass 7", "Market Market Grass 7" },
    { RC_MARKET_GRASS_8, "Grass 8", "Market Grass 8", "Market Market Grass 8" },
    // Graveyard Grass 1..12 (12)
    { RC_GY_GRASS_1, "Grass 1", "Graveyard Grass 1", "Graveyard Graveyard Grass 1" },
    { RC_GY_GRASS_2, "Grass 2", "Graveyard Grass 2", "Graveyard Graveyard Grass 2" },
    { RC_GY_GRASS_3, "Grass 3", "Graveyard Grass 3", "Graveyard Graveyard Grass 3" },
    { RC_GY_GRASS_4, "Grass 4", "Graveyard Grass 4", "Graveyard Graveyard Grass 4" },
    { RC_GY_GRASS_5, "Grass 5", "Graveyard Grass 5", "Graveyard Graveyard Grass 5" },
    { RC_GY_GRASS_6, "Grass 6", "Graveyard Grass 6", "Graveyard Graveyard Grass 6" },
    { RC_GY_GRASS_7, "Grass 7", "Graveyard Grass 7", "Graveyard Graveyard Grass 7" },
    { RC_GY_GRASS_8, "Grass 8", "Graveyard Grass 8", "Graveyard Graveyard Grass 8" },
    { RC_GY_GRASS_9, "Grass 9", "Graveyard Grass 9", "Graveyard Graveyard Grass 9" },
    { RC_GY_GRASS_10, "Grass 10", "Graveyard Grass 10", "Graveyard Graveyard Grass 10" },
    { RC_GY_GRASS_11, "Grass 11", "Graveyard Grass 11", "Graveyard Graveyard Grass 11" },
    { RC_GY_GRASS_12, "Grass 12", "Graveyard Grass 12", "Graveyard Graveyard Grass 12" },
    // Lake Hylia Grass 1..36 (36)
    { RC_LH_GRASS_1, "Grass 1", "LH Grass 1", "LH LH Grass 1" },
    { RC_LH_GRASS_2, "Grass 2", "LH Grass 2", "LH LH Grass 2" },
    { RC_LH_GRASS_3, "Grass 3", "LH Grass 3", "LH LH Grass 3" },
    { RC_LH_GRASS_4, "Grass 4", "LH Grass 4", "LH LH Grass 4" },
    { RC_LH_GRASS_5, "Grass 5", "LH Grass 5", "LH LH Grass 5" },
    { RC_LH_GRASS_6, "Grass 6", "LH Grass 6", "LH LH Grass 6" },
    { RC_LH_GRASS_7, "Grass 7", "LH Grass 7", "LH LH Grass 7" },
    { RC_LH_GRASS_8, "Grass 8", "LH Grass 8", "LH LH Grass 8" },
    { RC_LH_GRASS_9, "Grass 9", "LH Grass 9", "LH LH Grass 9" },
    { RC_LH_GRASS_10, "Grass 10", "LH Grass 10", "LH LH Grass 10" },
    { RC_LH_GRASS_11, "Grass 11", "LH Grass 11", "LH LH Grass 11" },
    { RC_LH_GRASS_12, "Grass 12", "LH Grass 12", "LH LH Grass 12" },
    { RC_LH_GRASS_13, "Grass 13", "LH Grass 13", "LH LH Grass 13" },
    { RC_LH_GRASS_14, "Grass 14", "LH Grass 14", "LH LH Grass 14" },
    { RC_LH_GRASS_15, "Grass 15", "LH Grass 15", "LH LH Grass 15" },
    { RC_LH_GRASS_16, "Grass 16", "LH Grass 16", "LH LH Grass 16" },
    { RC_LH_GRASS_17, "Grass 17", "LH Grass 17", "LH LH Grass 17" },
    { RC_LH_GRASS_18, "Grass 18", "LH Grass 18", "LH LH Grass 18" },
    { RC_LH_GRASS_19, "Grass 19", "LH Grass 19", "LH LH Grass 19" },
    { RC_LH_GRASS_20, "Grass 20", "LH Grass 20", "LH LH Grass 20" },
    { RC_LH_GRASS_21, "Grass 21", "LH Grass 21", "LH LH Grass 21" },
    { RC_LH_GRASS_22, "Grass 22", "LH Grass 22", "LH LH Grass 22" },
    { RC_LH_GRASS_23, "Grass 23", "LH Grass 23", "LH LH Grass 23" },
    { RC_LH_GRASS_24, "Grass 24", "LH Grass 24", "LH LH Grass 24" },
    { RC_LH_GRASS_25, "Grass 25", "LH Grass 25", "LH LH Grass 25" },
    { RC_LH_GRASS_26, "Grass 26", "LH Grass 26", "LH LH Grass 26" },
    { RC_LH_GRASS_27, "Grass 27", "LH Grass 27", "LH LH Grass 27" },
    { RC_LH_GRASS_28, "Grass 28", "LH Grass 28", "LH LH Grass 28" },
    { RC_LH_GRASS_29, "Grass 29", "LH Grass 29", "LH LH Grass 29" },
    { RC_LH_GRASS_30, "Grass 30", "LH Grass 30", "LH LH Grass 30" },
    { RC_LH_GRASS_31, "Grass 31", "LH Grass 31", "LH LH Grass 31" },
    { RC_LH_GRASS_32, "Grass 32", "LH Grass 32", "LH LH Grass 32" },
    { RC_LH_GRASS_33, "Grass 33", "LH Grass 33", "LH LH Grass 33" },
    { RC_LH_GRASS_34, "Grass 34", "LH Grass 34", "LH LH Grass 34" },
    { RC_LH_GRASS_35, "Grass 35", "LH Grass 35", "LH LH Grass 35" },
    { RC_LH_GRASS_36, "Grass 36", "LH Grass 36", "LH LH Grass 36" },
    // Lake Hylia Child Grass 1..4 (4)
    { RC_LH_CHILD_GRASS_1, "Child Grass 1", "LH Child Grass 1", "LH LH Child Grass 1" },
    { RC_LH_CHILD_GRASS_2, "Child Grass 2", "LH Child Grass 2", "LH LH Child Grass 2" },
    { RC_LH_CHILD_GRASS_3, "Child Grass 3", "LH Child Grass 3", "LH LH Child Grass 3" },
    { RC_LH_CHILD_GRASS_4, "Child Grass 4", "LH Child Grass 4", "LH LH Child Grass 4" },
    // Lake Hylia Warp Pad Grass 1..2 (2)
    { RC_LH_WARP_PAD_GRASS_1, "Warp Pad Grass 1", "LH Warp Pad Grass 1", "LH LH Warp Pad Grass 1" },
    { RC_LH_WARP_PAD_GRASS_2, "Warp Pad Grass 2", "LH Warp Pad Grass 2", "LH LH Warp Pad Grass 2" },
    // Market Guard House GS (1)
    { RC_MARKET_GS_GUARD_HOUSE, "GS Guard House", "Market GS Guard House", "Market Market GS Guard House" },
};

} // namespace

/**
 * @return 0 when every leg holds, 1 otherwise.
 */
extern "C" int OoT_GrassNames1746Test_Run(void) {
    if (OTRGlobals::Instance == nullptr || OTRGlobals::Instance->gRandoContext == nullptr) {
        std::printf("[TEST] FAIL: oot-grass-names-1746 needs OTRGlobals' randomizer context\n");
        return 1;
    }

    sGn1746Failures = 0;

    if (Rando::StaticData::CheckFromActorMultimap.empty()) {
        Rando::StaticData::InitHashMaps();
    }

    const std::shared_ptr<Rando::Settings> settings = Rando::Settings::GetInstance();
    const std::shared_ptr<Rando::Context> randoCtx = OTRGlobals::Instance->gRandoContext;

    // GN0: anti-vacuity — the location name map is populated with the full table.
    {
        const std::string& kokiriName = Rando::StaticData::GetLocation(RC_KF_KOKIRI_SWORD_CHEST)->GetName();
        RandomizerCheck found = RC_UNKNOWN_CHECK;
        const bool mapped =
            Rando::StaticData::FindName(Rando::StaticData::locationNameToEnum, kokiriName, &found) &&
            found == RC_KF_KOKIRI_SWORD_CHEST;
        Gn1746CheckBool("GN0", mapped, "RC_KF_KOKIRI_SWORD_CHEST round-trips through locationNameToEnum");
        Gn1746CheckBool("GN0", Rando::StaticData::locationNameToEnum.size() > 2,
                        "locationNameToEnum holds more than two entries");
    }

    // GN1: all 63 renamed checks match upstream's post-image short name, spoiler name, and lookup.
    for (const Gn1746RenameRow& row : kGn1746RenamedChecks) {
        Rando::Location* loc = Rando::StaticData::GetLocation(row.rc);
        Gn1746CheckStr("GN1", loc->GetShortName(), row.newShortName, row.newSpoilerName);
        Gn1746CheckStr("GN1", loc->GetName(), row.newSpoilerName, row.newSpoilerName);

        RandomizerCheck foundNew = RC_UNKNOWN_CHECK;
        const bool newOk =
            Rando::StaticData::FindName(Rando::StaticData::locationNameToEnum, row.newSpoilerName, &foundNew) &&
            foundNew == row.rc;
        Gn1746CheckBool("GN1", newOk, row.newSpoilerName);

        RandomizerCheck foundOld = RC_UNKNOWN_CHECK;
        const bool oldAbsent =
            !Rando::StaticData::FindName(Rando::StaticData::locationNameToEnum, row.oldSpoilerName, &foundOld);
        Gn1746CheckBool("GN1", oldAbsent, row.oldSpoilerName);
    }

    // GN2: control — whitespace-only line RC_GF_HBA_RANGE_GS keeps its names.
    {
        Rando::Location* hbaLoc = Rando::StaticData::GetLocation(RC_GF_HBA_RANGE_GS);
        Gn1746CheckStr("GN2", hbaLoc->GetShortName(), "GS Archery Range", "RC_GF_HBA_RANGE_GS short name");
        Gn1746CheckStr("GN2", hbaLoc->GetName(), "GF GS Archery Range", "RC_GF_HBA_RANGE_GS spoiler name");
        RandomizerCheck found = RC_UNKNOWN_CHECK;
        const bool mapped =
            Rando::StaticData::FindName(Rando::StaticData::locationNameToEnum, "GF GS Archery Range", &found) &&
            found == RC_GF_HBA_RANGE_GS;
        Gn1746CheckBool("GN2", mapped, "GF GS Archery Range maps to RC_GF_HBA_RANGE_GS");
    }

    // GN3: ParseExcludedLocationsJson accepts the new grass name and rejects the old Guard House GS name.
    {
        Rando::ItemLocation* grass1Loc = randoCtx->GetItemLocation(RC_MARKET_GRASS_1);
        Rando::ItemLocation* guardGsLoc = randoCtx->GetItemLocation(RC_MARKET_GS_GUARD_HOUSE);
        const bool savedGrass1Excluded = grass1Loc->IsExcluded();
        const bool savedGuardGsExcluded = guardGsLoc->IsExcluded();

        grass1Loc->SetExcludedOption(RO_GENERIC_OFF);
        guardGsLoc->SetExcludedOption(RO_GENERIC_OFF);

        try {
            settings->ParseExcludedLocationsJson(nlohmann::json::array({ "Market Grass 1" }));
            Gn1746CheckBool("GN3", grass1Loc->IsExcluded(), "ParseExcludedLocationsJson excludes Market Grass 1");
        } catch (const std::exception& e) {
            std::printf("[TEST] FAIL (GN3): Market Grass 1 threw unexpectedly: %s\n", e.what());
            ++sGn1746Failures;
        }

        bool threwOldGuardGs = false;
        try {
            settings->ParseExcludedLocationsJson(nlohmann::json::array({ "Market Market GS Guard House" }));
        } catch (const std::runtime_error&) {
            threwOldGuardGs = true;
        }
        Gn1746CheckBool("GN3", threwOldGuardGs,
                        "ParseExcludedLocationsJson throws std::runtime_error on Market Market GS Guard House");
        Gn1746CheckBool("GN3", !guardGsLoc->IsExcluded(),
                        "RC_MARKET_GS_GUARD_HOUSE stays unexcluded after old name throws");

        grass1Loc->SetExcludedOption(savedGrass1Excluded ? RO_GENERIC_ON : RO_GENERIC_OFF);
        guardGsLoc->SetExcludedOption(savedGuardGsExcluded ? RO_GENERIC_ON : RO_GENERIC_OFF);
    }

    if (sGn1746Failures != 0) {
        std::printf("[TEST] FAIL (oot-grass-names-1746): %d failure(s)\n", sGn1746Failures);
        return 1;
    }
    std::printf("[TEST] PASS: oot-grass-names-1746\n");
    return 0;
}
