#include "fill.hpp"

#include "../dungeon.h"
#include "../SeedContext.h"
#include "item_pool.hpp"
#include "random.hpp"
#include "spoiler_log.hpp"
#include "starting_inventory.hpp"
#include "hints.hpp"
#include "random.hpp"
#include "shops.hpp"
#include "pool_functions.hpp"
#include "soh/Enhancements/randomizer/static_data.h"
#include "soh/Enhancements/debugger/performanceTimer.h"

#include <bitset>
#include <vector>
#include <list>
#include <set>
#include <spdlog/spdlog.h>

#ifdef RSBS_SINGLE_EXECUTABLE
// ComboLogicEngineOoT.cpp: the paired world's general-pass deferral (ADR 0010
// increment 3, lane K11). Declared here rather than through a src/common header
// because the state lives in OoT's own engine TU.
extern "C" int OoT_ComboLogic_DeferGeneralPassWanted(void);
// #1085: a shared song the single bag places as the pair's one copy
// (ComboLogicEngineOoT.cpp).
extern "C" int OoT_ComboLogic_SharedSongHeldBack(uint16_t rg);
extern "C" int OoT_ComboLogic_SharedWarpSongHeldBack(uint16_t rg); // #1169 XW10
extern "C" void OoT_ComboLogic_SetGeneralPassDeferred(int deferred);
// #1542 (ComboLogicEngineOoT.cpp; combo_song_pool.h): the shared song pool, and
// the junk set a leftover song check may take.
extern "C" bool OoT_ComboLogic_SongPoolUnion(void);
extern "C" int OoT_ComboLogic_SongCheckJunkRow(uint16_t rg);
#include "soh/Enhancements/randomizer/TimeTravelSword.h"
// #1169 XW4: OoTMM's "Not enough locations" refusal for the song pass.
#include "soh/Enhancements/randomizer/SongOfSoaringOoT.h"
#endif

using namespace Rando;

static bool placementFailure = false;

#ifdef RSBS_SINGLE_EXECUTABLE
// #1085 (OoTMM sharedSongEpona, sharedSongStorms, sharedSongTime): with a shared
// song's rule frozen on, the pair's ONE copy is the single bag's shared row, so
// OoT's own copy does not also take a song spot. These two hand it back to the
// pool, where the bag composes it as that row (OoT_ComboLogic_SharedSongHeldBack).

/** Song Locations / Dungeon Rewards: move the held-back songs out of the
 *  restricted pass's list and back into the pool. */
static void RsbsHoldBackSharedSongs(std::vector<RandomizerGet>& songs) {
    for (auto it = songs.begin(); it != songs.end();) {
        if (OoT_ComboLogic_SharedSongHeldBack((uint16_t)*it)) {
            SPDLOG_INFO("Paired world: {} is a shared song; the single bag places its one copy",
                        Rando::StaticData::RetrieveItem(*it).GetName().GetEnglish());
            itemPool.push_back(*it);
            it = songs.erase(it);
        } else {
            ++it;
        }
    }
}

/** Off: empty a held-back song's vanilla check (item_pool.cpp placed it) and put
 *  the song back into the pool. Under #1169 XW15 / #1561 / #1587 no shared song is
 *  held back under Off (Combo_SharedWarpSongFixedAtHome), so every vanilla song check
 *  keeps its song, Royal Family's Tomb and Saria's check included. */
static void RsbsReleaseVanillaSharedSongs() {
    auto ctx = Rando::Context::GetInstance();
    for (const RandomizerCheck rc : ctx->allLocations) {
        Rando::ItemLocation* il = ctx->GetItemLocation(rc);
        const RandomizerGet song = il->GetPlacedRandomizerGet();
        if (Rando::StaticData::GetLocation(rc)->GetRCType() != RCTYPE_SONG_LOCATION || song == RG_NONE ||
            !OoT_ComboLogic_SharedSongHeldBack((uint16_t)song)) {
            continue;
        }
        SPDLOG_INFO("Paired world: {} is a shared song; its vanilla check is left to the single bag",
                    Rando::StaticData::RetrieveItem(song).GetName().GetEnglish());
        il->SetPlacedItem(RG_NONE);
        il->SetHidden(false);
        itemPool.push_back(song);
    }
}

// #1542 (rulings D1 and D5, OoTMM `songLocations`): under the shared song pool the
// song checks of both games are one pool that only songs may use, and OoT's songs
// go to the single bag instead of OoT's own song pass.

/** A song check, reserved for the bag's songs while the shared song pool is armed:
 *  OoT's restricted passes before the seam must not take it. */
static bool RsbsSongCheckReserved(RandomizerCheck rc) {
    return OoT_ComboLogic_SongPoolUnion() &&
           Rando::StaticData::GetLocation(rc)->GetRCType() == RCTYPE_SONG_LOCATION;
}

/** Drop the reserved song checks from a restricted pass's location list. */
static void RsbsDropReservedSongChecks(std::vector<RandomizerCheck>& locations) {
    if (!OoT_ComboLogic_SongPoolUnion()) {
        return;
    }
    locations.erase(std::remove_if(locations.begin(), locations.end(),
                                   [](const RandomizerCheck rc) { return RsbsSongCheckReserved(rc); }),
                    locations.end());
}

/** A song the single bag places, so Link's Pocket must not take it: every OoT song
 *  under the shared song pool, and any held-back shared song (#1085 / #1552 first
 *  word, #1169 XW10 warp songs) in every mode that holds it back: under Song
 *  Locations, Dungeon Rewards and Anywhere its one copy is the bag's shared pair
 *  row. Under Off (#1169 XW15 / #1561) no shared song is held back: OoT's six warp
 *  songs stay on their Sheik checks, the shared Song of Soaring on Majora's Mask's
 *  swamp check, the shared Sun's Song and Saria's Song on Royal Family's Tomb and
 *  Saria's check (#1587), and the three first-word shared songs on both games'
 *  vanilla checks.
 *  The only song in OoT's pool under Off is an unshared Song of Soaring (OoT), which
 *  Link's Pocket may take. */
static bool RsbsSongHeldForBag(RandomizerGet rg) {
    if (Rando::StaticData::RetrieveItem(rg).GetItemType() != ITEMTYPE_SONG) {
        return false;
    }
    if (OoT_ComboLogic_SongPoolUnion()) {
        return true;
    }
    if (OoT_ComboLogic_SharedWarpSongHeldBack((uint16_t)rg) != 0) {
        return true;
    }
    return OoT_ComboLogic_SharedSongHeldBack((uint16_t)rg) != 0;
}

/** TEST BRIDGE (#1169 XW10): RsbsSongHeldForBag for one id, so a row can lock the
 *  Link's Pocket exclusion without depending on one seed's random draw. */
extern "C" int OoT_Fill_TestSongHeldForBag(uint16_t rg) {
    if (rg == (uint16_t)RG_NONE || rg >= (uint16_t)RG_MAX) {
        return 0;
    }
    return RsbsSongHeldForBag((RandomizerGet)rg) ? 1 : 0;
}
#endif

PriceSettingsStruct shopsanityPrices = {
    RSK_SHOPSANITY_PRICES,
    RSK_SHOPSANITY_PRICES_FIXED_PRICE,
    RSK_SHOPSANITY_PRICES_RANGE_1,
    RSK_SHOPSANITY_PRICES_RANGE_2,
    RSK_SHOPSANITY_PRICES_NO_WALLET_WEIGHT,
    RSK_SHOPSANITY_PRICES_CHILD_WALLET_WEIGHT,
    RSK_SHOPSANITY_PRICES_ADULT_WALLET_WEIGHT,
    RSK_SHOPSANITY_PRICES_GIANT_WALLET_WEIGHT,
    RSK_SHOPSANITY_PRICES_TYCOON_WALLET_WEIGHT,
    RSK_SHOPSANITY_PRICES_AFFORDABLE,
};

PriceSettingsStruct scrubPrices = {
    RSK_SCRUBS_PRICES,
    RSK_SCRUBS_PRICES_FIXED_PRICE,
    RSK_SCRUBS_PRICES_RANGE_1,
    RSK_SCRUBS_PRICES_RANGE_2,
    RSK_SCRUBS_PRICES_NO_WALLET_WEIGHT,
    RSK_SCRUBS_PRICES_CHILD_WALLET_WEIGHT,
    RSK_SCRUBS_PRICES_ADULT_WALLET_WEIGHT,
    RSK_SCRUBS_PRICES_GIANT_WALLET_WEIGHT,
    RSK_SCRUBS_PRICES_TYCOON_WALLET_WEIGHT,
    RSK_SCRUBS_PRICES_AFFORDABLE,
};

PriceSettingsStruct merchantPrices = {
    RSK_MERCHANT_PRICES,
    RSK_MERCHANT_PRICES_FIXED_PRICE,
    RSK_MERCHANT_PRICES_RANGE_1,
    RSK_MERCHANT_PRICES_RANGE_2,
    RSK_MERCHANT_PRICES_NO_WALLET_WEIGHT,
    RSK_MERCHANT_PRICES_CHILD_WALLET_WEIGHT,
    RSK_MERCHANT_PRICES_ADULT_WALLET_WEIGHT,
    RSK_MERCHANT_PRICES_GIANT_WALLET_WEIGHT,
    RSK_MERCHANT_PRICES_TYCOON_WALLET_WEIGHT,
    RSK_MERCHANT_PRICES_AFFORDABLE,
};

#ifdef RSBS_SINGLE_EXECUTABLE
// [RSBS #1434] OoTMM's timeTravelSword: the pedestal sends Link through time, either
// way, only once the search holds the Master Sword (TimeTravelSword.cpp). Asked last
// in each branch below, so a search that already has both ages never asks.
static bool PedestalLetsLinkTravel() {
    return OoT_TimeTravelSword_LogicAllows();
}
#else
static bool PedestalLetsLinkTravel() {
    return true;
}
#endif

static void PropagateTimeTravel(GetAccessibleLocationsStruct& gals, RandomizerGet ignore = RG_NONE,
                                bool stopOnBeatable = false, bool addToPlaythrough = false) {
    // special check for temple of time
    if (gals.haveTimeAccess && gals.foundTempleOfTime && gals.validatedStartingRegion) {
        // RANDOTODO: sphere weirdness, other age locations not propagated in this sphere
        if (!RegionTable(RR_ROOT)->Adult() && RegionTable(RR_TOT_BEYOND_DOOR_OF_TIME)->Child() &&
            PedestalLetsLinkTravel()) {
            RegionTable(RR_ROOT)->adultDay = RegionTable(RR_TOT_BEYOND_DOOR_OF_TIME)->childDay;
            RegionTable(RR_ROOT)->adultNight = RegionTable(RR_TOT_BEYOND_DOOR_OF_TIME)->childNight;
            ProcessRegion(RegionTable(RR_ROOT), gals, ignore, stopOnBeatable, addToPlaythrough);
        } else if (!RegionTable(RR_ROOT)->Child() && RegionTable(RR_TOT_BEYOND_DOOR_OF_TIME)->Adult() &&
                   PedestalLetsLinkTravel()) {
            RegionTable(RR_ROOT)->childDay = RegionTable(RR_TOT_BEYOND_DOOR_OF_TIME)->adultDay;
            RegionTable(RR_ROOT)->childNight = RegionTable(RR_TOT_BEYOND_DOOR_OF_TIME)->adultNight;
            ProcessRegion(RegionTable(RR_ROOT), gals, ignore, stopOnBeatable, addToPlaythrough);
        }
    }
}

// This function will propagate Time of Day access through the entrance
static bool UpdateToDAccess(Entrance* entrance, Region* connection) {
    bool ageTimePropagated = false;
    Region* parent = entrance->GetParentRegion();

    if (!connection->childDay && parent->childDay && entrance->CheckConditionAtAgeTime(logic->IsChild, logic->AtDay)) {
        connection->childDay = true;
        ageTimePropagated = true;
    }
    if (!connection->childNight && parent->childNight &&
        entrance->CheckConditionAtAgeTime(logic->IsChild, logic->AtNight)) {
        connection->childNight = true;
        ageTimePropagated = true;
    }
    if (!connection->adultDay && parent->adultDay && entrance->CheckConditionAtAgeTime(logic->IsAdult, logic->AtDay)) {
        connection->adultDay = true;
        ageTimePropagated = true;
    }
    if (!connection->adultNight && parent->adultNight &&
        entrance->CheckConditionAtAgeTime(logic->IsAdult, logic->AtNight)) {
        connection->adultNight = true;
        ageTimePropagated = true;
    }

    return ageTimePropagated;
}

// Check if key locations in the overworld are accessable
static void ValidateOtherEntrance(GetAccessibleLocationsStruct& gals) {
    auto ctx = Rando::Context::GetInstance();
    // Condition for validating Temple of Time Access
    if (!gals.foundTempleOfTime &&
        ((ctx->GetOption(RSK_SELECTED_STARTING_AGE).Is(RO_AGE_CHILD) && RegionTable(RR_TEMPLE_OF_TIME)->Adult()) ||
         (ctx->GetOption(RSK_SELECTED_STARTING_AGE).Is(RO_AGE_ADULT) && RegionTable(RR_TEMPLE_OF_TIME)->Child()))) {
        gals.foundTempleOfTime = true;
    }
    // Condition for validating a valid starting region
    if (!gals.validatedStartingRegion) {
        bool childAccess = ctx->GetOption(RSK_SELECTED_STARTING_AGE).Is(RO_AGE_CHILD) ||
                           RegionTable(RR_TOT_BEYOND_DOOR_OF_TIME)->Child();
        bool adultAccess = ctx->GetOption(RSK_SELECTED_STARTING_AGE).Is(RO_AGE_ADULT) ||
                           RegionTable(RR_TOT_BEYOND_DOOR_OF_TIME)->Adult();

        Region* kokiri = RegionTable(RR_KOKIRI_FOREST);
        Region* kakariko = RegionTable(RR_KAKARIKO_VILLAGE);

        if ((childAccess &&
             (kokiri->Child() ||
              kakariko->Child())) || // RANDOTODO when proper ammo logic is done, this could probably be made optional
            (adultAccess && (kokiri->Adult() || kakariko->Adult()))) {
            gals.validatedStartingRegion = true;
            ApplyStartingInventory(); // RANDOTODO when proper ammo logic is done, this could be moved to the start
        }
    }
}

// Apply all items that are necessary for checking all location access
static void ApplyAllAdvancmentItems() {
    std::vector<RandomizerGet> itemsToPlace =
        FilterFromPool(itemPool, [](const auto i) { return Rando::StaticData::RetrieveItem(i).IsAdvancement(); });
    for (RandomizerGet unplacedItem : itemsToPlace) {
        Rando::StaticData::RetrieveItem(unplacedItem).ApplyEffect();
    }
}

// Check if everything in an entrance rando seed that needs to be avalible without items, is,
// and if so allow obtaining items in logic
static void ValidateSphereZero(GetAccessibleLocationsStruct& gals) {
    auto ctx = Rando::Context::GetInstance();
    // Condition for verifying everything required for sphere 0, expanding search to all locations
    if (gals.validatedStartingRegion && gals.foundTempleOfTime && gals.haveTimeAccess) {
        // Apply all items that are necessary for checking all location access
        ApplyAllAdvancmentItems();
        // Reset access as the non-starting age
        if (ctx->GetOption(RSK_SELECTED_STARTING_AGE).Is(RO_AGE_CHILD)) {
            for (RandomizerRegion regionKey : gals.regionPool) {
                RegionTable(regionKey)->adultDay = false;
                RegionTable(regionKey)->adultNight = false;
            }
        } else {
            for (RandomizerRegion regionKey : gals.regionPool) {
                RegionTable(regionKey)->childDay = false;
                RegionTable(regionKey)->childNight = false;
            }
        }
        // RANDOTODO do we want to keep the region pool after this reset?
        // It's a lot of potential looping over regions we have no access to
        gals.sphereZeroComplete = true;
    }
}

// This function handles each possible exit
void ProcessExits(Region* region, GetAccessibleLocationsStruct& gals, RandomizerGet ignore = RG_NONE,
                  bool stopOnBeatable = false, bool addToPlaythrough = false) {
    for (auto& exit : region->exits) {
        if (!logic->ACProcessUndiscoveredExits && logic->CalculatingAvailableChecks &&
            ctx->GetOption(RSK_SHUFFLE_ENTRANCES).Get() && exit.IsShuffled() && exit.GetIndex() != -1 &&
            !Entrance_GetIsEntranceDiscovered(exit.GetIndex())) {
            continue;
        }

        Region* exitRegion = exit.GetConnectedRegion();
        // Update Time of Day Access for the exit
        if (UpdateToDAccess(&exit, exitRegion)) {
            gals.logicUpdated = true;
            if (!gals.sphereZeroComplete) {
                if (!gals.foundTempleOfTime || !gals.validatedStartingRegion) {
                    ValidateOtherEntrance(gals);
                }
                ValidateSphereZero(gals);
            }
            // If the exit is accessible and hasn't been added yet, add it to the pool
            // RANDOTODO do we want to add the region after the loop now, considering we
            // are processing the new region immediately. Maybe a reverse for loop in ProcessRegion?
            if (!exitRegion->addedToPool) {
                exitRegion->addedToPool = true;
                gals.regionPool.push_back(exit.GetConnectedRegionKey());
            }

            // process the region we just expanded to, to reduce looping
            ProcessRegion(exitRegion, gals, ignore, stopOnBeatable, addToPlaythrough);
        }

        if (addToPlaythrough) {
            // RANDOTODO Should this match the regular spheres?
            // Add shuffled entrances to the entrance playthrough
            // Include bluewarps when unshuffled but dungeon or boss shuffle is on
            if ((exit.IsShuffled() ||
                 (exit.GetType() == Rando::EntranceType::BlueWarp &&
                  (ctx->GetOption(RSK_SHUFFLE_GANONS_TOWER_ENTRANCE) ||
                   exit.GetParentRegionKey() != RR_GANONS_TOWER_STAIRS_1) &&
                  (ctx->GetOption(RSK_SHUFFLE_DUNGEON_ENTRANCES) || ctx->GetOption(RSK_SHUFFLE_BOSS_ENTRANCES)))) &&
                !exit.IsAddedToPool() && !ctx->GetEntranceShuffler()->HasNoRandomEntrances()) {
                gals.entranceSphere.push_back(&exit);
                exit.AddToPool();
                // Don't list a two-way coupled entrance from both directions
                if (exit.GetReverse() != nullptr && exit.GetReplacement()->GetReverse() != nullptr &&
                    !exit.IsDecoupled()) {
                    exit.GetReplacement()->GetReverse()->AddToPool();
                }
            }
        }
    }
}

// Get the max number of tokens that can possibly be useful
static int GetMaxGSCount() {
    auto ctx = Rando::Context::GetInstance();
    // If bridge or LACS is set to tokens, get how many are required
    int maxBridge = 0;
    int maxLACS = 0;
    if (ctx->GetOption(RSK_RAINBOW_BRIDGE).Is(RO_BRIDGE_TOKENS)) {
        maxBridge = ctx->GetOption(RSK_RAINBOW_BRIDGE_TOKEN_COUNT).Get();
    }
    if (ctx->GetOption(RSK_GANONS_BOSS_KEY).Is(RO_GANON_BOSS_KEY_LACS_TOKENS)) {
        maxLACS = ctx->GetOption(RSK_LACS_TOKEN_COUNT).Get();
    }
    maxBridge = std::max(maxBridge, maxLACS);
    // Get the max amount of GS which could be useful from token reward locations
    int maxUseful = 0;
    // If the highest advancement item is a token, we know it is useless since it won't lead to an otherwise useful item
    if (ctx->GetItemLocation(RC_KAK_100_GOLD_SKULLTULA_REWARD)->GetPlacedItem().IsAdvancement() &&
        ctx->GetItemLocation(RC_KAK_100_GOLD_SKULLTULA_REWARD)->GetPlacedItem().GetItemType() != ITEMTYPE_TOKEN) {
        maxUseful = 100;
    } else if (ctx->GetItemLocation(RC_KAK_50_GOLD_SKULLTULA_REWARD)->GetPlacedItem().IsAdvancement() &&
               ctx->GetItemLocation(RC_KAK_50_GOLD_SKULLTULA_REWARD)->GetPlacedItem().GetItemType() != ITEMTYPE_TOKEN) {
        maxUseful = 50;
    } else if (ctx->GetItemLocation(RC_KAK_40_GOLD_SKULLTULA_REWARD)->GetPlacedItem().IsAdvancement() &&
               ctx->GetItemLocation(RC_KAK_40_GOLD_SKULLTULA_REWARD)->GetPlacedItem().GetItemType() != ITEMTYPE_TOKEN) {
        maxUseful = 40;
    } else if (ctx->GetItemLocation(RC_KAK_30_GOLD_SKULLTULA_REWARD)->GetPlacedItem().IsAdvancement() &&
               ctx->GetItemLocation(RC_KAK_30_GOLD_SKULLTULA_REWARD)->GetPlacedItem().GetItemType() != ITEMTYPE_TOKEN) {
        maxUseful = 30;
    } else if (ctx->GetItemLocation(RC_KAK_20_GOLD_SKULLTULA_REWARD)->GetPlacedItem().IsAdvancement() &&
               ctx->GetItemLocation(RC_KAK_20_GOLD_SKULLTULA_REWARD)->GetPlacedItem().GetItemType() != ITEMTYPE_TOKEN) {
        maxUseful = 20;
    } else if (ctx->GetItemLocation(RC_KAK_10_GOLD_SKULLTULA_REWARD)->GetPlacedItem().IsAdvancement() &&
               ctx->GetItemLocation(RC_KAK_10_GOLD_SKULLTULA_REWARD)->GetPlacedItem().GetItemType() != ITEMTYPE_TOKEN) {
        maxUseful = 10;
    }
    // Return max of the two possible reasons tokens could be important, minus the tokens in the starting inventory
    return std::max(maxUseful, maxBridge) - ctx->GetOption(RSK_STARTING_SKULLTULA_TOKEN).Get();
}

std::string GetShopItemBaseName(std::string itemName) {
    std::string baseName = itemName.erase(0, 4); // Delete "Buy "
    // Delete amount, if present (so when it looks like Buy Deku Nut (10) remove the (10))
    if (baseName.find("(") != std::string::npos) {
        baseName = baseName.erase(baseName.find("("));
    }
    // Do the same for [] (only applies to red potions, other things with [] also have a ())
    if (baseName.find("[") != std::string::npos) {
        baseName = baseName.erase(baseName.find("["));
    }
    return baseName;
}

std::vector<RandomizerCheck> GetEmptyLocations(std::vector<RandomizerCheck> targetLocations) {
    auto ctx = Rando::Context::GetInstance();
    return FilterFromPool(targetLocations, [ctx](const auto loc) {
        return ctx->GetItemLocation(loc)->GetPlacedRandomizerGet() == RG_NONE;
    });
}

std::vector<RandomizerCheck> GetAllEmptyLocations() {
    auto ctx = Rando::Context::GetInstance();
    return FilterFromPool(ctx->allLocations, [ctx](const auto loc) {
        return ctx->GetItemLocation(loc)->GetPlacedRandomizerGet() == RG_NONE;
    });
}

bool IsBombchus(RandomizerGet item, bool includeShops = false) {
    return (item >= RG_BOMBCHU_5 && item <= RG_BOMBCHU_20) || item == RG_PROGRESSIVE_BOMBCHU_BAG ||
           (includeShops && (item == RG_BUY_BOMBCHUS_10 || item == RG_BUY_BOMBCHUS_20));
}

bool IsBeatableWithout(RandomizerCheck excludedCheck, bool replaceItem,
                       RandomizerGet ignore = RG_NONE) { // RANDOTODO make excludedCheck an ItemLocation
    Rando::ItemLocation* location = Rando::Context::GetInstance()->GetItemLocation(excludedCheck);
    location->DelayItem();
    logic->Reset();
    bool result = CheckBeatable(ignore);
    if (replaceItem) {
        location->SaveDelayedItem(); // Immediately put item back
    }
    return result;
}

// Reset non-Logic-class logic, and optionally apply the initial inventory
void ResetLogic(std::shared_ptr<Context>& ctx, GetAccessibleLocationsStruct& gals, bool applyInventory = false) {
    gals.timePassChildDay = true;
    gals.timePassChildNight = true;
    gals.timePassAdultDay = true;
    gals.timePassAdultNight = true;
    gals.haveTimeAccess = true;
    gals.foundTempleOfTime = true;
    gals.validatedStartingRegion = true;
    gals.sphereZeroComplete = true;
    if (applyInventory) {
        ApplyStartingInventory();
    }
    Regions::AccessReset();
    ctx->LocationReset();
}

// Generate the playthrough, so we want to add advancement items, unless we know to ignore them
void AddToPlaythrough(LocationAccess& locPair, GetAccessibleLocationsStruct& gals) {
    auto ctx = Rando::Context::GetInstance();
    RandomizerCheck loc = locPair.GetLocation();
    Rando::ItemLocation* location = ctx->GetItemLocation(loc);
    RandomizerGet locItem = location->GetPlacedRandomizerGet();
    // Reached after wincon, so never part of playthrough. Pare first
    if (ctx->playthroughBeatable && location->GetPlacedItem().IsAdvancement()) {
        gals.lateLocations.push_back(loc);
    }
    // Item is an advancement item, figure out if it should be added to this sphere
    if (!ctx->playthroughBeatable && location->GetPlacedItem().IsAdvancement()) {
        ItemType type = location->GetPlacedItem().GetItemType();

        // Decide whether to exclude this location
        // This preprocessing is done to reduce the amount of searches performed in PareDownPlaythrough
        // Want to exclude:
        // 1) Tokens after the last potentially useful one (the last one that gives an advancement item or last for
        // token bridge) 2) Buy items of the same type, after the first (So only see Buy Deku Nut of any amount once)
        bool exclude = true;
        // Exclude tokens after the last possibly useful one
        if (type == ITEMTYPE_TOKEN && gals.gsCount < gals.maxGsCount) {
            gals.gsCount++;
            exclude = false;
        }
        // Handle buy items
        // If ammo drops are off, don't do this step, since buyable ammo becomes logically important
        //  TODO: Reimplement Ammo Drops setting
        else if (/*AmmoDrops.IsNot(AMMODROPS_NONE) &&*/ type == ITEMTYPE_SHOP) {
            // Only check each buy item once
            auto buyItem = location->GetPlacedItem().GetLogicVal();
            // Buy item not in list to ignore, add it to list and write to playthrough
            if (std::find(gals.buyIgnores.begin(), gals.buyIgnores.end(), buyItem) == gals.buyIgnores.end()) {
                exclude = false;
                gals.buyIgnores.push_back(buyItem);
            }
        }
        // Add all other advancement items
        else if (type != ITEMTYPE_TOKEN && (/*AmmoDrops.Is(AMMODROPS_NONE) ||*/ type != ITEMTYPE_SHOP)) {
            exclude = false;
        }
        // Has not been excluded, add to playthrough
        if (!exclude) {
            gals.itemSphere.push_back(loc);
        }
    }
    // Triforce has been found, seed is beatable, nothing else in this or future spheres matters
    else if (location->GetPlacedRandomizerGet() == RG_TRIFORCE) {
        gals.itemSphere.clear();
        gals.itemSphere.push_back(loc);
        ctx->playthroughBeatable = true;
        // Items found in this sphere aren't collected before wincon
        for (Rando::ItemLocation* pending : gals.newItemLocations) {
            if (pending != location && pending->GetPlacedItem().IsAdvancement()) {
                gals.lateLocations.push_back(pending->GetRandomizerCheck());
            }
        }
    }
}

void ApplyOrStoreItem(Rando::ItemLocation* loc, GetAccessibleLocationsStruct& gals, bool addToPlaythrough) {
    if (addToPlaythrough) {
        gals.newItemLocations.push_back(loc);
    } else {
        loc->ApplyPlacedItemEffect();
    }
    gals.logicUpdated = true;
}

// Adds the contents of a location to the current progression and optionally playthrough
bool AddCheckToLogic(LocationAccess& locPair, GetAccessibleLocationsStruct& gals, RandomizerGet ignore,
                     bool stopOnBeatable, Region* parentRegion, bool addToPlaythrough = false) {
    RandomizerCheck loc = locPair.GetLocation();
    Rando::ItemLocation* location = ctx->GetItemLocation(loc);
    // Most calls hit a location this search already added, so skip those before any other work
    if (location->IsAddedToPool()) {
        return false;
    }
    logic->CurrentCheckKey = loc;

#ifndef NDEBUG
    RandomizerCheckQuest quest = Rando::StaticData::GetLocation(loc)->GetQuest();
    auto dungeon = ctx->GetDungeonFromScene(parentRegion->scene);
    // SoH a92f07e1f (upstream PR 6143): under No Logic the search walks both quests' entrances, so it is exempt.
    assert(ctx->GetOption(RSK_LOGIC_RULES).Is(RO_LOGIC_NO_LOGIC) || quest == RCQUEST_BOTH ||
           (dungeon != nullptr && quest == RCQUEST_VANILLA && dungeon->IsVanilla()) ||
           (dungeon != nullptr && quest == RCQUEST_MQ && dungeon->IsMQ()));
#endif

    if (locPair.ConditionsMet(parentRegion, logic->CalculatingAvailableChecks)) {
        location->AddToPool();
        RandomizerGet locItem = location->GetPlacedRandomizerGet();

        if (locItem == RG_NONE || logic->CalculatingAvailableChecks) {
            gals.accessibleLocations.push_back(loc); // Empty location, consider for placement
        }
        if (locItem != RG_NONE) {
            // If ignore has a value, we want to check if the item location should be considered or not
            // This is necessary due to the below preprocessing for playthrough generation
            if (ignore != RG_NONE) {
                ItemType type = location->GetPlacedItem().GetItemType();
                // If we want to ignore tokens, only add if not a token
                if (ignore == RG_GOLD_SKULLTULA_TOKEN && type != ITEMTYPE_TOKEN) {
                    ApplyOrStoreItem(location, gals, addToPlaythrough);
                }
                // If we want to ignore bombchus, only add if bombchu is not in the name
                else if (IsBombchus(ignore, true) && !IsBombchus(locItem, true)) {
                    ApplyOrStoreItem(location, gals, addToPlaythrough);
                }
                // We want to ignore a specific Buy item. Buy items with different RandomizerGets are recognised by a
                // shared GetLogicVal
                else if (ignore != RG_GOLD_SKULLTULA_TOKEN && !IsBombchus(ignore, true)) {
                    if ((type == ITEMTYPE_SHOP && Rando::StaticData::GetItemTable()[ignore].GetLogicVal() !=
                                                      location->GetPlacedItem().GetLogicVal()) ||
                        type != ITEMTYPE_SHOP) {
                        ApplyOrStoreItem(location, gals, addToPlaythrough);
                    }
                }
            }
            // If it doesn't, we can just add the location
            else {
                ApplyOrStoreItem(location, gals,
                                 addToPlaythrough); // Add item to cache to be considered in logic next iteration
            }
        }
        if (addToPlaythrough) {
            AddToPlaythrough(locPair, gals);
        }
        // All we care about is if the game is beatable, used to pare down playthrough
        if (location->GetPlacedRandomizerGet() == RG_TRIFORCE && stopOnBeatable) {
            logic->CurrentCheckKey = RC_UNKNOWN_CHECK;
            return true; // Return early for efficiency
        }
    }
    logic->CurrentCheckKey = RC_UNKNOWN_CHECK;
    return false;
}

void ProcessRegion(Region* region, GetAccessibleLocationsStruct& gals, RandomizerGet ignore, bool stopOnBeatable,
                   bool addToPlaythrough) {
    RandomizerRegion previousRegionKey = logic->CurrentRegionKey;
    logic->CurrentRegionKey = region->randomizerRegionKey;

    if (gals.haveTimeAccess) {
        region->ApplyTimePass();
    } else {
        // If we're checking for TimePass access do that for each region as it's being updated.
        // TimePass Access is satisfied when every AgeTime can reach a region with TimePass
        // without the aid of TimePass. During this mode, TimePass won't update ToD access
        // in any region.
        // RANDOTODO can probably be removed after a ToD rework that accounts for having Dampe time access
        if (region->TimePass()) {
            if (region->childDay) {
                gals.timePassChildDay = true;
            }
            if (region->childNight) {
                gals.timePassChildNight = true;
            }
            if (region->adultDay) {
                gals.timePassAdultDay = true;
            }
            if (region->adultNight) {
                gals.timePassAdultNight = true;
            }
        }
        // Condition for validating that all startring AgeTimes have timepass access
        if (gals.timePassChildDay && gals.timePassChildNight && gals.timePassAdultDay && gals.timePassAdultNight) {
            gals.haveTimeAccess = true;
            region->ApplyTimePass();
        }
    }

    if (region->UpdateEvents()) {
        gals.logicUpdated = true;
        // if we are working in spheres, reset the sphere on an event being enabled to avoid sphere skipping
        if (addToPlaythrough) {
            gals.resetSphere = true;
        }
    }

    ProcessExits(region, gals, ignore, stopOnBeatable, addToPlaythrough);

    PropagateTimeTravel(gals, ignore, stopOnBeatable, addToPlaythrough);
    for (size_t k = 0; k < region->locations.size(); k++) {
        if (AddCheckToLogic(region->locations[k], gals, ignore, stopOnBeatable, region, addToPlaythrough)) {
            Rando::Context::GetInstance()->playthroughBeatable = true;
            logic->CurrentRegionKey = previousRegionKey;
            return;
        }
    }

    logic->CurrentRegionKey = previousRegionKey;
}

// Return any of the targetLocations that are accessible in logic
std::vector<RandomizerCheck> ReachabilitySearch(const std::vector<RandomizerCheck>& targetLocations,
                                                RandomizerGet ignore /* = RG_NONE*/,
                                                bool calculatingAvailableChecks /* = false */,
                                                RandomizerRegion startingRegion /* = RR_ROOT */,
                                                RandoAgeTime startingAgeTime /* = RAT_NONE */) {
    auto ctx = Rando::Context::GetInstance();
    GetAccessibleLocationsStruct gals(0);
    ResetLogic(ctx, gals, !calculatingAvailableChecks);
    if (startingRegion != RR_ROOT) {
        gals.regionPool.insert(gals.regionPool.begin(), startingRegion);

        const auto& region = RegionTable(startingRegion);
        // SoH #6237: the Check Tracker starts the search at Link's own age and time
        // of day. RAT_NONE keeps the starting age's day (and its night where time
        // passes), which is what every other caller gets.
        if (startingAgeTime == RAT_CHILD_DAY) {
            region->childDay = true;
            region->childNight = region->timePass;
        } else if (startingAgeTime == RAT_CHILD_NIGHT) {
            region->childNight = true;
            region->childDay = region->timePass;
        } else if (startingAgeTime == RAT_ADULT_DAY) {
            region->adultDay = true;
            region->adultNight = region->timePass;
        } else if (startingAgeTime == RAT_ADULT_NIGHT) {
            region->adultNight = true;
            region->adultDay = region->timePass;
        } else {
            if (ctx->GetOption(RSK_SELECTED_STARTING_AGE).Is(RO_AGE_CHILD)) {
                region->childDay = true;
            } else {
                region->adultDay = true;
            }
            if (region->timePass) {
                if (ctx->GetOption(RSK_SELECTED_STARTING_AGE).Is(RO_AGE_CHILD)) {
                    region->childNight = true;
                } else {
                    region->adultNight = true;
                }
            }
        }
    }
    if (calculatingAvailableChecks) {
        logic->Reset(false);
        logic->CalculatingAvailableChecks = true;
    }
    do {
        gals.InitLoop();
        for (size_t i = 0; i < gals.regionPool.size(); i++) {
            ProcessRegion(RegionTable(gals.regionPool[i]), gals, ignore);
        }
    } while (gals.logicUpdated);
    std::bitset<RC_MAX> isTarget;
    for (RandomizerCheck allowedLocation : targetLocations) {
        isTarget.set(allowedLocation);
    }
    erase_if(gals.accessibleLocations, [&isTarget, ctx, calculatingAvailableChecks](RandomizerCheck loc) {
        if (ctx->GetItemLocation(loc)->GetPlacedRandomizerGet() != RG_NONE && !calculatingAvailableChecks) {
            return false;
        }
        return !isTarget[loc];
    });
    return gals.accessibleLocations;
}

// Create the playthrough for the seed
std::vector<RandomizerCheck> GeneratePlaythrough() {
    auto ctx = Rando::Context::GetInstance();
    ctx->playthroughBeatable = false;
    logic->Reset();
    GetAccessibleLocationsStruct gals(GetMaxGSCount());
    ResetLogic(ctx, gals, true);
    do {
        gals.InitLoop();
        for (size_t i = 0; i < gals.regionPool.size(); i++) {
        resetSphere:
            ProcessRegion(RegionTable(gals.regionPool[i]), gals, RG_NONE, false, true);
            if (gals.resetSphere) {
                gals.resetSphere = false;
                i = 0;
                goto resetSphere;
            }
        }
        if (gals.itemSphere.size() > 0) {
            ctx->playthroughLocations.push_back(gals.itemSphere);
        }
        if (gals.entranceSphere.size() > 0 && !ctx->GetEntranceShuffler()->HasNoRandomEntrances()) {
            ctx->GetEntranceShuffler()->playthroughEntrances.push_back(gals.entranceSphere);
        }
    } while (gals.logicUpdated);
    return gals.lateLocations;
}

// return if the seed is currently beatable or not
bool CheckBeatable(RandomizerGet ignore /* = RG_NONE*/) {
    auto ctx = Rando::Context::GetInstance();
    ctx->playthroughBeatable = false;
    GetAccessibleLocationsStruct gals(0);
    ResetLogic(ctx, gals, true);
    do {
        gals.InitLoop();
        for (size_t i = 0; i < gals.regionPool.size(); i++) {
            ProcessRegion(RegionTable(gals.regionPool[i]), gals, ignore, true);
            if (ctx->playthroughBeatable == true) {
                return true;
            }
        }
    } while (gals.logicUpdated);
    return false;
}

// Check if the currently randomised set of entrances is a valid game map.
void ValidateEntrances(bool checkOtherEntranceAccess) {
    auto ctx = Rando::Context::GetInstance();
    GetAccessibleLocationsStruct gals(0);
    ResetLogic(ctx, gals, !checkOtherEntranceAccess);

    ctx->allLocationsReachable = false;

    if (checkOtherEntranceAccess) {
        gals.foundTempleOfTime = false;
        gals.validatedStartingRegion = false;
        // Variables for Time Pass access
        gals.timePassChildDay = false;
        gals.timePassChildNight = false;
        gals.timePassAdultDay = false;
        gals.timePassAdultNight = false;
        gals.haveTimeAccess = false;
        gals.sphereZeroComplete = false;
        RegionTable(RR_ROOT)->childNight = true;
        RegionTable(RR_ROOT)->adultNight = true;
        RegionTable(RR_ROOT)->childDay = true;
        RegionTable(RR_ROOT)->adultDay = true;
    } else {
        ApplyAllAdvancmentItems();
    }

    do {
        gals.InitLoop();
        for (size_t i = 0; i < gals.regionPool.size(); i++) {
            ProcessRegion(RegionTable(gals.regionPool[i]), gals);
        }
    } while (gals.logicUpdated);
    if (gals.sphereZeroComplete) {
        ctx->allLocationsReachable = true;
        // RANDOTODO a size check here before getting the exact fails would be a minor optimization
        // and a full list of location failures would be useful for logging when it does fail
        for (const RandomizerCheck loc : ctx->allLocations) {
            if (!ctx->GetItemLocation(loc)->IsAddedToPool()) {
                ctx->allLocationsReachable = false;
                SPDLOG_DEBUG(
                    "Location {} not reachable",
                    Rando::StaticData::GetLocation(ctx->GetItemLocation(loc)->GetRandomizerCheck())->GetName());
#ifndef ENABLE_DEBUG
                break;
#endif
            }
        }
    }
}

void LookForExternalArea(Region* currentRegion, std::set<Region*>& alreadyChecked, std::set<RandomizerArea>& areas,
                         bool LowPriorityMode = false) {
    for (const auto& entrance : currentRegion->entrances) {
        // if the region is arealess and hasn't already been checked, recursivly check what connects to it
        // if this entrance does not pass areas, only process it if we are in low priority mode
        if ((LowPriorityMode || entrance->DoesSpreadAreas()) && !alreadyChecked.contains(entrance->GetParentRegion())) {
            std::set<RandomizerArea> otherAreas = entrance->GetParentRegion()->GetAllAreas();
            if (otherAreas.size() == 0) {
                alreadyChecked.insert(entrance->GetParentRegion());
                LookForExternalArea(entrance->GetParentRegion(), alreadyChecked, areas, LowPriorityMode);
                // If we find a valid area we should add it.
                // If it's Links Pocket or RA_NONE, do not propagate those, they are not real areas.
                // This check is likely to fail if a region somehow is both in Link's Pocket and elsewhere, but this
                // should never happen
            } else if (*otherAreas.begin() > RA_LINKS_POCKET) {
                areas.merge(otherAreas);
            }
        }
    }
}

void SetAreas() {
    auto ctx = Rando::Context::GetInstance();
    // RANDOTODO give entrances an enum like RandomizerCheck, then give them all areas here,
    // then use those areas to not need to recursively find ItemLocation areas when identifying entrance's area
    for (int regionType = 0; regionType < RR_MAX; regionType++) {
        Region* region = &areaTable[regionType];
        std::set<RandomizerArea> areas = region->GetAllAreas();
        std::set<Region*> regionsToSet = { region };
        if (areas.empty()) {
            LookForExternalArea(region, regionsToSet, areas);
            // If we found nothing, try again in low priority mode to try every entrance
            if (areas.empty()) {
                LookForExternalArea(region, regionsToSet, areas, true);
                // If we still found nothing, we're disconnected, use RA_NONE to represent that
                if (areas.empty()) {
                    areas.insert(RA_NONE);
                }
            }
        }
        for (auto regionToSet : regionsToSet) {
            regionToSet->ReplaceAreas(areas);
            for (auto& loc : regionToSet->locations) {
                ctx->GetItemLocation(loc.GetLocation())->MergeAreas(areas);
            }
        }
    }
}

// Remove unnecessary items from playthrough by removing their location, and checking if game is still beatable
// To reduce searches, some preprocessing is done in playthrough generation to avoid adding obviously unnecessary items
static void PareDownPlaythrough(const std::vector<RandomizerCheck>& lateLocations) {
    auto ctx = Rando::Context::GetInstance();
    std::vector<RandomizerCheck> toAddBackItem;
    // Hide items only reachable after wincon. Otherwise they can stand in for a removed playthrough item
    for (RandomizerCheck loc : lateLocations) {
        ctx->GetItemLocation(loc)->DelayItem();
        toAddBackItem.push_back(loc);
    }
    // Start at sphere before Ganon's and count down
    for (int32_t i = static_cast<int32_t>(ctx->playthroughLocations.size()) - 2; i >= 0; i--) {
        // Check each item location in sphere
        std::vector<RandomizerCheck> sphere = ctx->playthroughLocations.at(i);
        for (int32_t j = static_cast<int32_t>(sphere.size()) - 1; j >= 0; j--) {
            RandomizerCheck loc = sphere.at(j);
            RandomizerGet locGet = ctx->GetItemLocation(loc)->GetPlacedRandomizerGet();

            RandomizerGet ignore = RG_NONE;
            if (locGet == RG_GOLD_SKULLTULA_TOKEN || IsBombchus(locGet, true) ||
                Rando::StaticData::RetrieveItem(locGet).GetItemType() == ITEMTYPE_SHOP) {
                ignore = locGet;
            }

            // Playthrough is still beatable without this item, therefore it can be removed from playthrough section.
            if (IsBeatableWithout(loc, false, ignore)) {
                ctx->playthroughLocations[i].erase(ctx->playthroughLocations[i].begin() + j);
                toAddBackItem.push_back(loc); // Game is still beatable, don't add back until later
            } else {
                ctx->GetItemLocation(loc)->SaveDelayedItem(); // Immediately put item back so game is beatable again
            }
        }
    }

    // Some spheres may now be empty, remove these
    for (int i = ctx->playthroughLocations.size() - 2; i >= 0; i--) {
        if (ctx->playthroughLocations.at(i).size() == 0) {
            ctx->playthroughLocations.erase(ctx->playthroughLocations.begin() + i);
        }
    }

    // Now we can add back items which were removed previously
    for (RandomizerCheck loc : toAddBackItem) {
        ctx->GetItemLocation(loc)->SaveDelayedItem();
    }
}

#ifdef RSBS_SINGLE_EXECUTABLE
// [RSBS #1736] TEST SEAM for the rando row `oot-playthrough-paring`
// (games/oot/soh/oot_upstream_generation_1736_test.cpp). Armed only by that row:
// production never runs the probe. After PareDownPlaythrough it hides the item of
// every location that holds an advancement item and is not in the pared playthrough
// (two exemptions below), then asks CheckBeatable: the pared playthrough must still
// beat the seed, which is what upstream PR 7275 makes true (before it, an item
// reached only after the win condition could stand in for a pared one). It works
// out the hidden set on its own, without the late-location list PareDownPlaythrough
// uses, and puts every item back. It draws no random number.
// Two exemptions stay placed, both items that AddToPlaythrough leaves out because it
// lists only the first of a group: a shop item whose logic value a listed buy item
// already has, and a Gold Skulltula token past the last useful count when the
// unpared playthrough lists tokens. Paring tests a listed one with its whole group
// ignored, but a later item of another kind is tested with the unlisted ones still
// placed, so upstream's paring may lean on them; that is upstream's grouping, not the
// post-win-condition stand-in upstream PR 7275 fixes, and hiding them would fail a
// seed whose paring matches upstream. The cost: a late stand-in that is such an item
// is not caught.
static bool sRsbsParingProbeArmed = false;
static int sRsbsParingProbeRuns = 0;
static int sRsbsParingProbeBeatable = -1;
static int sRsbsParingProbeHidden = 0;
static int sRsbsParingProbeHiddenUnpared = 0;
static int sRsbsParingProbeKept = 0;

static void RsbsProbePairedDownPlaythrough(const std::vector<std::vector<RandomizerCheck>>& unpared) {
    if (!sRsbsParingProbeArmed) {
        return;
    }
    auto ctx = Rando::Context::GetInstance();
    std::bitset<RC_MAX> kept;
    std::bitset<RC_MAX> inUnpared;
    int keptCount = 0;
    for (const auto& sphere : ctx->playthroughLocations) {
        for (RandomizerCheck rc : sphere) {
            kept.set(rc);
            keptCount++;
        }
    }
    std::vector<LogicVal> listedBuyVals;
    bool listedToken = false;
    for (const auto& sphere : unpared) {
        for (RandomizerCheck rc : sphere) {
            inUnpared.set(rc);
            const Rando::Item& listed = ctx->GetItemLocation(rc)->GetPlacedItem();
            if (listed.GetItemType() == ITEMTYPE_SHOP) {
                listedBuyVals.push_back(listed.GetLogicVal());
            } else if (listed.GetItemType() == ITEMTYPE_TOKEN) {
                listedToken = true;
            }
        }
    }
    std::vector<RandomizerCheck> hidden;
    int hiddenUnpared = 0;
    for (RandomizerCheck rc : ctx->allLocations) {
        Rando::ItemLocation* il = ctx->GetItemLocation(rc);
        if (kept[rc] || il->GetPlacedRandomizerGet() == RG_NONE || !il->GetPlacedItem().IsAdvancement()) {
            continue;
        }
        if (!inUnpared[rc] && il->GetPlacedItem().GetItemType() == ITEMTYPE_SHOP &&
            std::find(listedBuyVals.begin(), listedBuyVals.end(), il->GetPlacedItem().GetLogicVal()) !=
                listedBuyVals.end()) {
            continue; // an unlisted copy of a listed buy item (see above)
        }
        if (!inUnpared[rc] && listedToken && il->GetPlacedItem().GetItemType() == ITEMTYPE_TOKEN) {
            continue; // a token past the last useful count (see above)
        }
        if (inUnpared[rc]) {
            hiddenUnpared++;
        }
        il->DelayItem();
        hidden.push_back(rc);
    }
    const bool priorBeatable = ctx->playthroughBeatable;
    logic->Reset();
    const bool beatable = CheckBeatable();
    for (RandomizerCheck rc : hidden) {
        ctx->GetItemLocation(rc)->SaveDelayedItem();
    }
    ctx->playthroughBeatable = priorBeatable;
    logic->Reset();
    sRsbsParingProbeRuns++;
    sRsbsParingProbeBeatable = beatable ? 1 : 0;
    sRsbsParingProbeHidden = (int)hidden.size();
    sRsbsParingProbeHiddenUnpared = hiddenUnpared;
    sRsbsParingProbeKept = keptCount;
}

/** Arm (1) or disarm (0) the probe; arming clears its record. Returns the prior state. */
extern "C" int OoT_Fill_TestArmParingProbe(int armed) {
    const int prior = sRsbsParingProbeArmed ? 1 : 0;
    sRsbsParingProbeArmed = (armed != 0);
    if (armed != 0) {
        sRsbsParingProbeRuns = 0;
        sRsbsParingProbeBeatable = -1;
        sRsbsParingProbeHidden = 0;
        sRsbsParingProbeHiddenUnpared = 0;
        sRsbsParingProbeKept = 0;
    }
    return prior;
}

/** The last probe: returns 1 when the pared playthrough alone beat the seed, 0 when
 *  it did not, -1 when no probe ran. The out-parameters (each may be null) take the
 *  probe count, the hidden locations, the hidden ones the unpared playthrough held
 *  (pared items) and the kept playthrough locations. */
extern "C" int OoT_Fill_TestParingProbeResult(int* runs, int* hidden, int* hiddenUnpared, int* kept) {
    if (runs != nullptr) {
        *runs = sRsbsParingProbeRuns;
    }
    if (hidden != nullptr) {
        *hidden = sRsbsParingProbeHidden;
    }
    if (hiddenUnpared != nullptr) {
        *hiddenUnpared = sRsbsParingProbeHiddenUnpared;
    }
    if (kept != nullptr) {
        *kept = sRsbsParingProbeKept;
    }
    return sRsbsParingProbeBeatable;
}
#endif

// Very similar to PareDownPlaythrough except it sets WotH candidacy of Way of the Hero items
// Way of the Hero items are more specific than playthrough items in that they are items which *must*
//  be obtained to logically be able to complete the seed, rather than playthrough items which
//  are just possible items you *can* collect to complete the seed.
static void CalculateWotH() {
    auto ctx = Rando::Context::GetInstance();
    // size - 1 so Triforce is not counted
    for (size_t i = 0; i < ctx->playthroughLocations.size() - 1; i++) {
        for (size_t j = 0; j < ctx->playthroughLocations[i].size(); j++) {
            // If removing this item and no other item caused the game to become unbeatable, then it is strictly
            // necessary, so add it unless it is in Links Pocket or an isolated place.
            auto itemLoc = ctx->GetItemLocation(ctx->playthroughLocations[i][j]);
            if (itemLoc->IsHintable() && itemLoc->GetFirstArea() > RA_LINKS_POCKET &&
                !(IsBeatableWithout(ctx->playthroughLocations[i][j], true))) {
                itemLoc->SetWothCandidate();
            }
        }
    }
    ctx->playthroughBeatable = true;
    logic->Reset();
    ReachabilitySearch(ctx->allLocations);
}

static bool FindIfBarren(Rando::ItemLocation* itemLoc, const std::array<bool, RA_MAX>& NotBarren) {
    for (auto locArea : itemLoc->GetAreas()) {
        if (NotBarren[locArea]) {
            return false;
        }
    }
    return true;
}

// Calculate barren locations and assign Barren Candidacy to all locations inside those areas
static void CalculateBarren() {
    auto ctx = Rando::Context::GetInstance();
    std::array<bool, RA_MAX>
        NotBarren = {}; // I would invert this but the "initialise all as true" syntax wasn't working
    // Isolated Areas and Link's Pocket are never Hinted Barren
    NotBarren[RA_NONE] = true;
    NotBarren[RA_LINKS_POCKET] = true;

    for (RandomizerCheck loc : ctx->allLocations) {
        Rando::ItemLocation* itemLoc = ctx->GetItemLocation(loc);
        for (auto locArea : itemLoc->GetAreas()) {
            // If a location has a major item or is a way of the hero location, it is not barren
            if (NotBarren[locArea] == false && (itemLoc->GetPlacedItem().IsMajorItem() || itemLoc->IsWothCandidate())) {
                NotBarren[locArea] = true;
            }
        }
    }

    for (RandomizerCheck loc : ctx->allLocations) {
        Rando::ItemLocation* itemLoc = ctx->GetItemLocation(loc);
        if (FindIfBarren(itemLoc, NotBarren)) {
            itemLoc->SetBarrenCandidate();
        }
    }
}

// Will place things completely randomly, no logic checks are performed
static void FastFill(std::vector<RandomizerGet> items, std::vector<RandomizerCheck> locations,
                     bool endOnItemsEmpty = false) {
    auto ctx = Rando::Context::GetInstance();
    // Loop until locations are empty, or also end if items are empty and the parameters specify to end then
    while (!locations.empty() && (!endOnItemsEmpty || !items.empty())) {
        if (items.empty() && !endOnItemsEmpty) {
            items.push_back(GetJunkItem());
        }

        RandomizerCheck loc = RandomElement(locations, true);
        ctx->GetItemLocation(loc)->SetAsHintable();
        ctx->PlaceItemInLocation(loc, RandomElement(items, true));
    }
}

/*
| The algorithm places items in the world in reverse.
| This means we first assume we have every item in the item pool and
| remove an item and try to place it somewhere that is still reachable
| This method helps distribution of items locked behind many requirements.
| - OoT Randomizer
*/
static void AssumedFill(const std::vector<RandomizerGet>& items, const std::vector<RandomizerCheck>& allowedLocations,
                        bool setLocationsAsHintable = false) {
    auto ctx = Rando::Context::GetInstance();
    if (items.size() > allowedLocations.size()) {
        // Log the offending lists at error level: this state is fatal to seed
        // generation, and the old SPDLOG_DEBUG dumps compile out of Release
        // builds — which left issue #337's reports undiagnosable from logs.
        SPDLOG_ERROR("ERROR: MORE ITEMS THAN LOCATIONS IN GIVEN LISTS ({} items > {} locations)", items.size(),
                     allowedLocations.size());
        for (const RandomizerGet item : items) {
            SPDLOG_ERROR("overflow item: {}", Rando::StaticData::RetrieveItem(item).GetName().GetEnglish());
        }
        for (const RandomizerCheck loc : allowedLocations) {
            SPDLOG_ERROR("overflow location: {}", Rando::StaticData::GetLocation(loc)->GetName());
        }
        placementFailure = true;
        return;
    }

    if (ctx->GetOption(RSK_LOGIC_RULES).Is(RO_LOGIC_NO_LOGIC)) {
        FastFill(items, GetEmptyLocations(allowedLocations), true);
        return;
    }

    // keep retrying to place everything until it works or takes too long
    int retries = 10;
    bool unsuccessfulPlacement = false;
    std::vector<RandomizerCheck> attemptedLocations;
    do {
        retries--;
        if (retries <= 0) {
            placementFailure = true;
            return;
        }
        unsuccessfulPlacement = false;
        std::vector<RandomizerGet> itemsToPlace = items;

        // copy all not yet placed advancement items so that we can apply their effects for the fill algorithm
        std::vector<RandomizerGet> itemsToNotPlace =
            FilterFromPool(itemPool, [](const auto i) { return Rando::StaticData::RetrieveItem(i).IsAdvancement(); });

        // shuffle the order of items to place
        Shuffle(itemsToPlace);
        while (!itemsToPlace.empty()) {
            RandomizerGet item = std::move(itemsToPlace.back());
            Rando::StaticData::RetrieveItem(item).SetAsPlaythrough();
            itemsToPlace.pop_back();

            // assume we have all unplaced items
            logic->Reset();
            for (RandomizerGet unplacedItem : itemsToPlace) {
                Rando::StaticData::RetrieveItem(unplacedItem).ApplyEffect();
            }
            for (RandomizerGet unplacedItem : itemsToNotPlace) {
                Rando::StaticData::RetrieveItem(unplacedItem).ApplyEffect();
            }

            // get all accessible locations that are allowed
            const std::vector<RandomizerCheck> accessibleLocations = ReachabilitySearch(allowedLocations);

            // retry if there are no more locations to place items
            if (accessibleLocations.empty()) {
                SPDLOG_DEBUG("CANNOT PLACE {}. TRYING_AGAIN...",
                             Rando::StaticData::RetrieveItem(item).GetName().GetEnglish());

                // reset any locations that got an item
                for (RandomizerCheck loc : attemptedLocations) {
                    ctx->GetItemLocation(loc)->SetPlacedItem(RG_NONE);
                }
                attemptedLocations.clear();

                unsuccessfulPlacement = true;
                break;
            }

            // place the item within one of the allowed locations
            RandomizerCheck selectedLocation = RandomElement(accessibleLocations);
            ctx->PlaceItemInLocation(selectedLocation, item);
            attemptedLocations.push_back(selectedLocation);

            // This tells us the location went through the randomization algorithm
            // to distinguish it from locations which did not or that the player already
            // knows
            if (setLocationsAsHintable) {
                ctx->GetItemLocation(selectedLocation)->SetAsHintable();
            }

            // If ALR is off, then we check beatability after placing the item.
            // If the game is beatable, then we can stop placing items with logic.
            if (!ctx->GetOption(RSK_ALL_LOCATIONS_REACHABLE)) {
                logic->Reset();
                if (CheckBeatable()) {
                    SPDLOG_DEBUG("Game beatable, now placing items randomly. {} major items remaining",
                                 itemsToPlace.size());
                    FastFill(itemsToPlace, GetEmptyLocations(allowedLocations), true);
                    return;
                }
            }
        }
    } while (unsuccessfulPlacement);
}

// This function will specifically randomize dungeon rewards for the End of Dungeons
// setting, or randomize one dungeon reward to Link's Pocket if that setting is on
static void RandomizeDungeonRewards() {
    auto ctx = Rando::Context::GetInstance();

    // End of Dungeons includes Link's Pocket
    if (ctx->GetOption(RSK_SHUFFLE_DUNGEON_REWARDS).Is(RO_DUNGEON_REWARDS_END_OF_DUNGEON) ||
        ctx->GetOption(RSK_SHUFFLE_DUNGEON_REWARDS).Is(RO_DUNGEON_REWARDS_VANILLA)) {
        // make temporary pools of stones and medallions, get rewards
        std::vector<RandomizerGet> stones = FilterFromPool(itemPool, [](const auto i) {
            return Rando::StaticData::RetrieveItem(i).GetItemType() == ITEMTYPE_DUNGEONREWARD &&
                   Rando::StaticData::RetrieveItem(i).GetRandomizerGet() >= RG_KOKIRI_EMERALD &&
                   Rando::StaticData::RetrieveItem(i).GetRandomizerGet() <= RG_ZORA_SAPPHIRE;
        });
        std::vector<RandomizerGet> medallions = FilterFromPool(itemPool, [](const auto i) {
            return Rando::StaticData::RetrieveItem(i).GetItemType() == ITEMTYPE_DUNGEONREWARD &&
                   Rando::StaticData::RetrieveItem(i).GetRandomizerGet() >= RG_FOREST_MEDALLION &&
                   Rando::StaticData::RetrieveItem(i).GetRandomizerGet() <= RG_LIGHT_MEDALLION;
        });
        std::vector<RandomizerGet> rewards = FilterAndEraseFromPool(itemPool, [](const auto i) {
            return Rando::StaticData::RetrieveItem(i).GetItemType() == ITEMTYPE_DUNGEONREWARD;
        });

        if (ctx->GetOption(RSK_SHUFFLE_DUNGEON_REWARDS)
                .Is(RO_DUNGEON_REWARDS_VANILLA)) { // Place dungeon rewards in vanilla locations
            for (RandomizerCheck loc : Rando::StaticData::dungeonRewardLocations) {
                ctx->GetItemLocation(loc)->PlaceVanillaItem();
            }
            ctx->GetItemLocation(RC_GIFT_FROM_RAURU)->PlaceVanillaItem();
        } else { // Randomize dungeon rewards with assumed fill
            std::vector rewardLocations(Rando::StaticData::dungeonRewardLocations);
            // If there are less than 9 dungeon rewards, prioritize actual dungeons for placement
            if (rewards.size() < 9) {
                ctx->PlaceItemInLocation(RC_LINKS_POCKET, RG_GREEN_RUPEE);
            } else {
                // [RSBS] An empty typed list (a Plandomizer that placed every stone or every medallion) falls back
                // to the any-reward draw; upstream draws from it unchecked (RandomElement does not check).
                std::vector<RandomizerGet>& typed =
                    ctx->GetOption(RSK_LINKS_POCKET_REWARD).Is(RO_LINKS_POCKET_STONE) ? stones : medallions;
                if (ctx->GetOption(RSK_LINKS_POCKET_REWARD).IsNot(RO_LINKS_POCKET_REWARD) && !typed.empty()) {
                    // get one stone or medallion
                    RandomizerGet startingReward = RandomElement(typed, true);
                    // erase from rewards so remaining are placed
                    erase_if(rewards, [&](RandomizerGet r) { return r == startingReward; });
                    ctx->PlaceItemInLocation(RC_LINKS_POCKET, startingReward);
                } else {
                    rewardLocations.push_back(RC_LINKS_POCKET);
                }
            }
            AssumedFill(rewards, rewardLocations);
        }
    } else if (ctx->GetOption(RSK_LINKS_POCKET).Is(RO_LINKS_POCKET_DUNGEON_REWARD)) {
        // make temporary pools of stones, medallions, and rewards
        std::vector<RandomizerGet> stones = FilterFromPool(itemPool, [](const auto i) {
            return Rando::StaticData::RetrieveItem(i).GetItemType() == ITEMTYPE_DUNGEONREWARD &&
                   Rando::StaticData::RetrieveItem(i).GetRandomizerGet() >= RG_KOKIRI_EMERALD &&
                   Rando::StaticData::RetrieveItem(i).GetRandomizerGet() <= RG_ZORA_SAPPHIRE;
        });
        std::vector<RandomizerGet> medallions = FilterFromPool(itemPool, [](const auto i) {
            return Rando::StaticData::RetrieveItem(i).GetItemType() == ITEMTYPE_DUNGEONREWARD &&
                   Rando::StaticData::RetrieveItem(i).GetRandomizerGet() >= RG_FOREST_MEDALLION &&
                   Rando::StaticData::RetrieveItem(i).GetRandomizerGet() <= RG_LIGHT_MEDALLION;
        });
        std::vector<RandomizerGet> rewards = FilterFromPool(itemPool, [](const auto i) {
            return Rando::StaticData::RetrieveItem(i).GetItemType() == ITEMTYPE_DUNGEONREWARD;
        });
        // If there are no remaining stones/medallions, then Link's pocket won't get one
        if (rewards.empty()) {
            ctx->PlaceItemInLocation(RC_LINKS_POCKET, RG_GREEN_RUPEE);
            return;
        }
        // [RSBS] An empty typed list falls back to the any-reward draw, as above.
        if (ctx->GetOption(RSK_LINKS_POCKET_REWARD).Is(RO_LINKS_POCKET_STONE) && !stones.empty()) {
            // get one stone
            RandomizerGet startingStone = RandomElement(stones, true);
            ctx->PlaceItemInLocation(RC_LINKS_POCKET, startingStone);
            // erase stone from item pool
            FilterAndEraseFromPool(itemPool, [startingStone](const RandomizerGet i) { return i == startingStone; });
        } else if (ctx->GetOption(RSK_LINKS_POCKET_REWARD).Is(RO_LINKS_POCKET_MEDALLION) && !medallions.empty()) {
            // get one medallion
            RandomizerGet startingMedallion = RandomElement(medallions, true);
            ctx->PlaceItemInLocation(RC_LINKS_POCKET, startingMedallion);
            // erase medallion from item pool
            FilterAndEraseFromPool(itemPool,
                                   [startingMedallion](const RandomizerGet i) { return i == startingMedallion; });
        } else {
            // get one reward
            RandomizerGet startingReward = RandomElement(rewards, true);

            ctx->PlaceItemInLocation(RC_LINKS_POCKET, startingReward);
            // erase the stone/medallion from the Item Pool
            FilterAndEraseFromPool(itemPool, [startingReward](const RandomizerGet i) { return i == startingReward; });
        }
    }
}

// Fills any locations excluded by the player with junk items so that advancement items
// can't be placed there.
static void FillExcludedLocations() {
    auto ctx = Rando::Context::GetInstance();
    // Only fill in excluded locations that don't already have something and are forbidden
    std::vector<RandomizerCheck> excludedLocations =
        FilterFromPool(ctx->allLocations, [ctx](const auto loc) { return ctx->GetItemLocation(loc)->IsExcluded(); });

    for (RandomizerCheck loc : excludedLocations) {
        ctx->PlaceItemInLocation(loc, GetJunkItem());
    }
}

// Function to handle the Own Dungeon setting
static void RandomizeOwnDungeon(const Rando::DungeonInfo* dungeon) {
    auto ctx = Rando::Context::GetInstance();
    std::vector<RandomizerGet> dungeonItems;

    // Search and filter for locations that match the hint region of the dungeon
    // This accounts for boss room shuffle so that own dungeon items can be placed
    // in the shuffled boss room
    std::vector<RandomizerCheck> dungeonLocations = FilterFromPool(ctx->allLocations, [dungeon, ctx](const auto loc) {
        return ctx->GetItemLocation(loc)->GetAreas().contains(dungeon->GetArea());
    });

    // filter out locations that may be required to have songs placed at them
    dungeonLocations = FilterFromPool(dungeonLocations, [ctx](const auto loc) {
        if (ctx->GetOption(RSK_SHUFFLE_SONGS).Is(RO_SONG_SHUFFLE_SONG_LOCATIONS) ||
            ctx->GetOption(RSK_SHUFFLE_SONGS).Is(RO_SONG_SHUFFLE_OFF)) {
            return !(Rando::StaticData::GetLocation(loc)->GetRCType() == RCTYPE_SONG_LOCATION);
        }
        if (ctx->GetOption(RSK_SHUFFLE_SONGS).Is(RO_SONG_SHUFFLE_DUNGEON_REWARDS)) {
            return !(Rando::StaticData::GetLocation(loc)->GetRCType() == RCTYPE_BOSS_HEART_OR_OTHER_REWARD ||
                     loc == RC_SHEIK_IN_ICE_CAVERN || loc == RC_SONG_FROM_IMPA);
        }
        return true;
    });

    // Add specific items that need be randomized within this dungeon
    if (ctx->GetOption(RSK_KEYSANITY).Is(RO_DUNGEON_ITEM_LOC_OWN_DUNGEON) && dungeon->GetSmallKey() != RG_NONE) {
        std::vector<RandomizerGet> dungeonSmallKeys =
            FilterAndEraseFromPool(itemPool, [dungeon](const RandomizerGet i) {
                return (i == dungeon->GetSmallKey()) || (i == dungeon->GetKeyRing());
            });
        AddElementsToPool(dungeonItems, dungeonSmallKeys);
    }

    if ((ctx->GetOption(RSK_BOSS_KEYSANITY).Is(RO_DUNGEON_ITEM_LOC_OWN_DUNGEON) &&
         dungeon->GetBossKey() != RG_GANONS_CASTLE_BOSS_KEY) ||
        (ctx->GetOption(RSK_GANONS_BOSS_KEY).Is(RO_GANON_BOSS_KEY_OWN_DUNGEON) &&
         dungeon->GetBossKey() == RG_GANONS_CASTLE_BOSS_KEY)) {
        auto dungeonBossKey =
            FilterAndEraseFromPool(itemPool, [dungeon](const RandomizerGet i) { return i == dungeon->GetBossKey(); });
        AddElementsToPool(dungeonItems, dungeonBossKey);
    }

    // randomize boss key and small keys together for even distribution
    AssumedFill(dungeonItems, dungeonLocations);

    // randomize map and compass separately since they're not progressive
    if (ctx->GetOption(RSK_SHUFFLE_MAPANDCOMPASS).Is(RO_DUNGEON_ITEM_LOC_OWN_DUNGEON) && dungeon->GetMap() != RG_NONE &&
        dungeon->GetCompass() != RG_NONE) {
        auto dungeonMapAndCompass = FilterAndEraseFromPool(itemPool, [dungeon](const RandomizerGet i) {
            return i == dungeon->GetMap() || i == dungeon->GetCompass();
        });
        AssumedFill(dungeonMapAndCompass, dungeonLocations);
    }
}

/*Randomize items restricted to a certain set of locations.
  The fill order of location groups is as follows:
    - Own Dungeon
    - Any Dungeon
    - Overworld
  Small Keys, Gerudo Keys, Boss Keys, Ganon's Boss Key, and/or dungeon rewards
  will be randomized together if they have the same setting. Maps and Compasses
  are randomized separately once the dungeon advancement items have all been placed.*/
static void RandomizeDungeonItems() {
    auto ctx = Rando::Context::GetInstance();

    // Get Any Dungeon and Overworld group locations
    std::vector<RandomizerCheck> anyDungeonLocations = Rando::StaticData::GetAllDungeonLocations();
#ifdef RSBS_SINGLE_EXECUTABLE
    // #1542: under the shared song pool the song checks (Sheik in Ice Cavern among
    // the dungeon ones, the rest overworld) wait for the bag's songs.
    std::vector<RandomizerCheck> rsbsOverworldLocations = ctx->overworldLocations;
    RsbsDropReservedSongChecks(anyDungeonLocations);
    RsbsDropReservedSongChecks(rsbsOverworldLocations);
#define RSBS_OVERWORLD_LOCATIONS rsbsOverworldLocations
#else
#define RSBS_OVERWORLD_LOCATIONS ctx->overworldLocations
#endif

    // Create Any Dungeon and Overworld item pools
    std::vector<RandomizerGet> anyDungeonItems;
    std::vector<RandomizerGet> overworldItems;

    for (auto dungeon : ctx->GetDungeons()->GetDungeonList()) {
        if (ctx->GetOption(RSK_KEYSANITY).Is(RO_DUNGEON_ITEM_LOC_ANY_DUNGEON)) {
            auto dungeonKeys = FilterAndEraseFromPool(itemPool, [dungeon](const RandomizerGet i) {
                return (i == dungeon->GetSmallKey()) || (i == dungeon->GetKeyRing());
            });
            AddElementsToPool(anyDungeonItems, dungeonKeys);
        } else if (ctx->GetOption(RSK_KEYSANITY).Is(RO_DUNGEON_ITEM_LOC_OVERWORLD)) {
            auto dungeonKeys = FilterAndEraseFromPool(itemPool, [dungeon](const RandomizerGet i) {
                return (i == dungeon->GetSmallKey()) || (i == dungeon->GetKeyRing());
            });
            AddElementsToPool(overworldItems, dungeonKeys);
        }

        if (ctx->GetOption(RSK_BOSS_KEYSANITY).Is(RO_DUNGEON_ITEM_LOC_ANY_DUNGEON) &&
            dungeon->GetBossKey() != RG_GANONS_CASTLE_BOSS_KEY) {
            auto bossKey = FilterAndEraseFromPool(
                itemPool, [dungeon](const RandomizerGet i) { return i == dungeon->GetBossKey(); });
            AddElementsToPool(anyDungeonItems, bossKey);
        } else if (ctx->GetOption(RSK_BOSS_KEYSANITY).Is(RO_DUNGEON_ITEM_LOC_OVERWORLD) &&
                   dungeon->GetBossKey() != RG_GANONS_CASTLE_BOSS_KEY) {
            auto bossKey = FilterAndEraseFromPool(
                itemPool, [dungeon](const RandomizerGet i) { return i == dungeon->GetBossKey(); });
            AddElementsToPool(overworldItems, bossKey);
        }

        if (ctx->GetOption(RSK_GANONS_BOSS_KEY).Is(RO_GANON_BOSS_KEY_ANY_DUNGEON)) {
            auto ganonBossKey =
                FilterAndEraseFromPool(itemPool, [](const auto i) { return i == RG_GANONS_CASTLE_BOSS_KEY; });
            AddElementsToPool(anyDungeonItems, ganonBossKey);
        } else if (ctx->GetOption(RSK_GANONS_BOSS_KEY).Is(RO_GANON_BOSS_KEY_OVERWORLD)) {
            auto ganonBossKey =
                FilterAndEraseFromPool(itemPool, [](const auto i) { return i == RG_GANONS_CASTLE_BOSS_KEY; });
            AddElementsToPool(overworldItems, ganonBossKey);
        }
    }

    if (ctx->GetOption(RSK_GERUDO_KEYS).Is(RO_GERUDO_KEYS_ANY_DUNGEON)) {
        auto gerudoKeys = FilterAndEraseFromPool(itemPool, [](const auto i) {
            return i == RG_GERUDO_FORTRESS_SMALL_KEY || i == RG_GERUDO_FORTRESS_KEY_RING;
        });
        AddElementsToPool(anyDungeonItems, gerudoKeys);
    } else if (ctx->GetOption(RSK_GERUDO_KEYS).Is(RO_GERUDO_KEYS_OVERWORLD)) {
        auto gerudoKeys = FilterAndEraseFromPool(itemPool, [](const auto i) {
            return i == RG_GERUDO_FORTRESS_SMALL_KEY || i == RG_GERUDO_FORTRESS_KEY_RING;
        });
        AddElementsToPool(overworldItems, gerudoKeys);
    }

    if (ctx->GetOption(RSK_SHUFFLE_DUNGEON_REWARDS).Is(RO_DUNGEON_REWARDS_ANY_DUNGEON)) {
        auto rewards = FilterAndEraseFromPool(itemPool, [](const auto i) {
            return Rando::StaticData::RetrieveItem(i).GetItemType() == ITEMTYPE_DUNGEONREWARD;
        });
        AddElementsToPool(anyDungeonItems, rewards);
    } else if (ctx->GetOption(RSK_SHUFFLE_DUNGEON_REWARDS).Is(RO_DUNGEON_REWARDS_OVERWORLD)) {
        auto rewards = FilterAndEraseFromPool(itemPool, [](const auto i) {
            return Rando::StaticData::RetrieveItem(i).GetItemType() == ITEMTYPE_DUNGEONREWARD;
        });
        AddElementsToPool(overworldItems, rewards);
    }

    // Randomize Any Dungeon and Overworld pools
    AssumedFill(anyDungeonItems, anyDungeonLocations, true);
    AssumedFill(overworldItems, RSBS_OVERWORLD_LOCATIONS, true);

    // Randomize maps and compasses after since they're not advancement items
    for (auto dungeon : ctx->GetDungeons()->GetDungeonList()) {
        if (ctx->GetOption(RSK_SHUFFLE_MAPANDCOMPASS).Is(RO_DUNGEON_ITEM_LOC_ANY_DUNGEON)) {
            auto mapAndCompassItems = FilterAndEraseFromPool(itemPool, [dungeon](const RandomizerGet i) {
                return i == dungeon->GetMap() || i == dungeon->GetCompass();
            });
            AssumedFill(mapAndCompassItems, anyDungeonLocations, true);
        } else if (ctx->GetOption(RSK_SHUFFLE_MAPANDCOMPASS).Is(RO_DUNGEON_ITEM_LOC_OVERWORLD)) {
            auto mapAndCompassItems = FilterAndEraseFromPool(itemPool, [dungeon](const RandomizerGet i) {
                return i == dungeon->GetMap() || i == dungeon->GetCompass();
            });
            AssumedFill(mapAndCompassItems, RSBS_OVERWORLD_LOCATIONS, true);
        }
    }
#undef RSBS_OVERWORLD_LOCATIONS
}

static void RandomizeLinksPocket() {
    auto ctx = Rando::Context::GetInstance();
    if (ctx->GetOption(RSK_LINKS_POCKET).Is(RO_LINKS_POCKET_ADVANCEMENT)) {
        // Get all the advancement items don't include tokens
        // [RSBS #1736] Local rule beside upstream PR 6949, solo and paired: a Bombchus
        // pack under a Bombchu Bag opens nothing in logic (logic.cpp sets the Bombchu
        // slot for a pack only under "None"), so it is junk and never "an advancement
        // item" here. It stays in itemPool where it was; the draw is today's.
        std::vector<RandomizerGet> advancementItems = FilterAndEraseFromPool(itemPool, [](const auto i) {
            return Rando::StaticData::RetrieveItem(i).IsAdvancement() &&
                   Rando::StaticData::RetrieveItem(i).GetItemType() != ITEMTYPE_TOKEN && !BombchuRefillIsJunk(i);
        });
#ifdef RSBS_SINGLE_EXECUTABLE
        // #1542: a song the single bag places is never Link's Pocket (OoTMM: under
        // songLocations a song sits on a song check; a shared song's one copy is
        // the bag's pair row). Back into the pool, where the bag takes it.
        AddElementsToPool(itemPool, FilterAndEraseFromPool(advancementItems, [](const auto i) {
                              return RsbsSongHeldForBag(i);
                          }));
#endif
        // select a random one
        RandomizerGet startingItem = RandomElement(advancementItems, true);
        // add the others back
        AddElementsToPool(itemPool, advancementItems);

        ctx->PlaceItemInLocation(RC_LINKS_POCKET, startingItem);
    } else if (ctx->GetOption(RSK_LINKS_POCKET).Is(RO_LINKS_POCKET_NOTHING)) {
        ctx->PlaceItemInLocation(RC_LINKS_POCKET, RG_GREEN_RUPEE);
    }
}

void VanillaFill() {
    auto ctx = Rando::Context::GetInstance();
    // Perform minimum needed initialization
    RegionTable_Init();
    ctx->GenerateLocationPool();
    GenerateItemPool();
    GenerateStartingInventory();
    // Place vanilla item in each location
    RandomizeDungeonRewards();
    for (RandomizerCheck loc : ctx->allLocations) {
        ctx->GetItemLocation(loc)->PlaceVanillaItem();
    }
    // If necessary, handle ER stuff
    if (ctx->GetOption(RSK_SHUFFLE_ENTRANCES)) {
        SPDLOG_INFO("Shuffling Entrances...");
        ctx->GetEntranceShuffler()->ShuffleAllEntrances();
        SPDLOG_INFO("Shuffling Entrances Done");
    }
    // Populate the playthrough for entrances so they are placed in the spoiler log
    GeneratePlaythrough();
    // Finish up
    ctx->CreateItemOverrides();
    ctx->GetEntranceShuffler()->CreateEntranceOverrides();
    CreateWarpSongTexts();
}

void ClearProgress() {
}

#ifdef RSBS_SINGLE_EXECUTABLE
/**
 * THE PER-GAME REMAINDER OF A PAIRED WORLD'S GENERAL PASS, after the single-bag
 * coordinator has placed the bag (ADR 0010 increment 3; combo_logic.h THE BAG
 * MODEL, shape 4). Called by OoT_ComboLogic_FinishGeneralPass only.
 *
 * `remainingPool` is what the bag did not take: OoT's junk, renewables and TRAPS.
 * The TRAPS go first and only into free hosts (a fixed ice trap is a counted row
 * the settings chose, so it must not be the one a short host supply drops); then
 * the rest, junk-padded exactly as the native FastFill pads, over every host
 * still empty. Then the tail the native Fill() runs after its general pass,
 * minus the playthrough (see the seam in Fill()).
 */
// #1542: what the last remainder's leftover-song-check step did, for the locks
// (OoT_ComboLogic_TestLastSongChecksJunked, ComboLogicEngineOoT.cpp).
int RsbsLastSongChecksJunked = 0;
int RsbsLastSongChecksPadded = 0;

// HintAreaOoT.cpp (#575 H5a; #1439)
extern "C" int OoT_HintArea_MarkPairedFoolish(void);
extern "C" int OoT_HintArea_MarkPairedWoth(void);

int RsbsFinishPairedGeneralPass(std::vector<RandomizerGet>& remainingPool) {
    auto ctx = Rando::Context::GetInstance();
    // #1542: THE SHARED SONG POOL'S LEFTOVER SONG CHECKS (OoTMM placeSemiShuffled
    // then fillJunk, solve.ts). The bag kept every non-song off the song checks,
    // so a song check still empty here takes junk only, never a heart piece, a map
    // or a trap: in check order, the first junk-set row left in the pool (a row,
    // not a new item: FastFill below drops what does not fit), or OoT's own junk
    // when none is left. No random number is drawn unless the pool has no junk row.
    if (OoT_ComboLogic_SongPoolUnion()) {
        std::vector<RandomizerCheck> emptyNow = GetAllEmptyLocations();
        std::vector<RandomizerCheck> songLeft = FilterFromPool(emptyNow, [](const RandomizerCheck rc) {
            return Rando::StaticData::GetLocation(rc)->GetRCType() == RCTYPE_SONG_LOCATION;
        });
        std::sort(songLeft.begin(), songLeft.end());
        int padded = 0;
        for (const RandomizerCheck rc : songLeft) {
            RandomizerGet junk = RG_NONE;
            for (auto it = remainingPool.begin(); it != remainingPool.end(); ++it) {
                if (OoT_ComboLogic_SongCheckJunkRow((uint16_t)*it) != 0) {
                    junk = *it;
                    remainingPool.erase(it);
                    break;
                }
            }
            if (junk == RG_NONE) {
                junk = GetJunkItem();
                padded++;
            }
            ctx->GetItemLocation(rc)->SetAsHintable();
            ctx->PlaceItemInLocation(rc, junk);
        }
        RsbsLastSongChecksJunked = (int)songLeft.size();
        RsbsLastSongChecksPadded = padded;
        SPDLOG_INFO("Paired world: the shared song pool left {} Ocarina of Time song check(s) to junk ({} padded)",
                    songLeft.size(), padded);
    } else {
        RsbsLastSongChecksJunked = 0;
        RsbsLastSongChecksPadded = 0;
    }
    std::vector<RandomizerGet> traps =
        FilterAndEraseFromPool(remainingPool, [](const RandomizerGet i) { return i == RG_ICE_TRAP; });
    FastFill(traps, GetAllEmptyLocations(), true);
    FastFill(remainingPool, GetAllEmptyLocations(), false);
    remainingPool.clear();
    // #1439: the WotH flags, from the pair's Way of the Hero (HintAreaOoT.cpp),
    // so the WotH hint entry has candidates again.
    OoT_HintArea_MarkPairedWoth();
    // #575 H5a: the barren flags the native tail's CalculateBarren would set
    // (HintAreaOoT.cpp), so the Foolish hint entry has candidates again.
    OoT_HintArea_MarkPairedFoolish();

    ctx->CreateItemOverrides();
    ctx->GetEntranceShuffler()->CreateEntranceOverrides();
    CreateAllHints();
    CreateWarpSongTexts();
    return 1;
}
#endif

int Fill() {
    auto ctx = Rando::Context::GetInstance();
    int retries = 0;
    SPDLOG_INFO("Starting seed generation...");
    while (retries < 10) {
        SPDLOG_INFO("Attempt {}...", retries + 1);
        placementFailure = false;
        // showItemProgress = false;
        ctx->playthroughLocations.clear();
        ctx->GetEntranceShuffler()->playthroughEntrances.clear();
        RegionTable_Init(); // Reset the world graph to initialize the proper locations
        ctx->ItemReset();   // Reset shops incase of shopsanity random
        ctx->GenerateLocationPool();
        GenerateItemPool();
        GenerateStartingInventory();
        FillExcludedLocations();

        // Temporarily add shop items to the itemPool so that entrance randomization
        // can validate the world using deku/hylian shields
        StartPerformanceTimer(PT_ENTRANCE_SHUFFLE);
        AddElementsToPool(itemPool, GetMinVanillaShopItems(8)); // assume worst case shopsanity 7
        if (ctx->GetOption(RSK_SHUFFLE_ENTRANCES)) {
            SPDLOG_INFO("Shuffling Entrances...");
            if (ctx->GetEntranceShuffler()->ShuffleAllEntrances() == ENTRANCE_SHUFFLE_FAILURE) {
                retries++;
                ClearProgress();
                continue;
            }
            SPDLOG_INFO("Shuffling Entrances Done");
        }
        SetAreas();
        // erase temporary shop items
        FilterAndEraseFromPool(itemPool, [](const auto item) {
            return Rando::StaticData::RetrieveItem(item).GetItemType() == ITEMTYPE_SHOP;
        });
        StopPerformanceTimer(PT_ENTRANCE_SHUFFLE);

        // ctx->showItemProgress = true;
        // Place shop items first, since a buy shield is needed to place a dungeon reward on Gohma due to access

        StartPerformanceTimer(PT_SHOPSANITY);
        if (ctx->GetOption(RSK_SHOPSANITY).Is(RO_SHOPSANITY_OFF)) {
            SPDLOG_INFO("Placing Vanilla Shop Items...");
            PlaceVanillaShopItems(); // Place vanilla shop items in vanilla location
        } else {
            SPDLOG_INFO("Shuffling Shop Items");
            int total_replaced = 0;
            if (ctx->GetOption(RSK_SHOPSANITY).Is(RO_SHOPSANITY_RANDOM) ||
                ctx->GetOption(RSK_SHOPSANITY_COUNT).IsNot(RO_SHOPSANITY_COUNT_ZERO_ITEMS)) { // Shopsanity 1-7, random
                /*
                Indices from OoTR. So shopsanity one will overwrite 7, three will overwrite 7, 5, 8, etc.
                  8 6    2 4
                  7 5    1 3
                */
                const std::array<int, 8> indices = { 7, 5, 8, 6, 3, 1, 4, 2 };
// Overwrite appropriate number of shop items
#define LOCATIONS_PER_SHOP 8
                for (size_t i = 0; i < Rando::StaticData::GetShopLocations().size() / LOCATIONS_PER_SHOP; i++) {
                    int num_to_replace =
                        GetShopsanityReplaceAmount(); // 1-7 shop items will be overwritten, depending on settings
                    total_replaced += num_to_replace;
                    for (int j = 0; j < num_to_replace; j++) {
                        int itemindex = indices[j];
                        RandomizerCheck rc =
                            Rando::StaticData::GetShopLocations()[i * LOCATIONS_PER_SHOP + itemindex - 1];
                        Rando::ItemLocation* itemLoc = ctx->GetItemLocation(rc);
                        Rando::Location* loc = Rando::StaticData::GetLocation(rc);
                        // GetRandomPrice reads loc->GetName()/GetRCType(), so a null
                        // here is a deref inside the price roll, mid-generation.
                        if (itemLoc == nullptr || loc == nullptr) {
                            SPDLOG_ERROR("Shopsanity: no location entry for check {}; leaving its price vanilla",
                                         static_cast<int>(rc));
                            continue;
                        }
                        uint16_t shopsanityPrice = GetRandomPrice(loc, shopsanityPrices);
                        itemLoc->SetCustomPrice(shopsanityPrice);
                    }
                }
#undef LOCATIONS_PER_SHOP
            }
            // Get all locations and items that don't have a shopsanity price attached
            std::vector<RandomizerCheck> shopLocations = {};
            // Get as many vanilla shop items as the total number of shop items minus the number of replaced items
            // So shopsanity 0 will get all 64 vanilla items, shopsanity 4 will get 32, etc.
            std::vector<RandomizerGet> shopItems = GetMinVanillaShopItems(total_replaced);

            for (RandomizerCheck& randomizerCheck : Rando::StaticData::GetShopLocations()) {
                if (!(ctx->GetItemLocation(randomizerCheck)->HasCustomPrice())) {
                    shopLocations.push_back(randomizerCheck);
                }
            }
            // Place the shop items which will still be at shop locations
            AssumedFill(shopItems, shopLocations);
        }

        // Add prices to scrubs
        auto scrubLoc = Rando::StaticData::GetScrubLocations();
        const bool randomScrubPrices = ctx->GetOption(RSK_SHUFFLE_SCRUBS).Is(RO_SCRUBS_ALL);
        for (size_t i = 0; i < scrubLoc.size(); i++) {
            Rando::ItemLocation* itemLoc = ctx->GetItemLocation(scrubLoc[i]);
            Rando::Location* loc = Rando::StaticData::GetLocation(scrubLoc[i]);
            if (itemLoc == nullptr || loc == nullptr) {
                SPDLOG_ERROR("Scrub prices: no location entry for check {}; skipping it",
                             static_cast<int>(scrubLoc[i]));
                continue;
            }
            // GetVanillaPrice is int16_t and GetRandomPrice is uint16_t; make the
            // narrowing to SetCustomPrice's uint16_t explicit rather than implicit.
            itemLoc->SetCustomPrice(
                static_cast<uint16_t>(randomScrubPrices ? GetRandomPrice(loc, scrubPrices) : loc->GetVanillaPrice()));
        }

        // set merchant prices
        const bool randomBeanPrice = ctx->GetOption(RSK_SHUFFLE_MERCHANTS).Is(RO_SHUFFLE_MERCHANTS_BEANS_ONLY) ||
                                     ctx->GetOption(RSK_SHUFFLE_MERCHANTS).Is(RO_SHUFFLE_MERCHANTS_ALL);
        Rando::ItemLocation* beanItemLoc = ctx->GetItemLocation(RC_ZR_MAGIC_BEAN_SALESMAN);
        Rando::Location* beanLoc = Rando::StaticData::GetLocation(RC_ZR_MAGIC_BEAN_SALESMAN);
        if (beanItemLoc == nullptr || beanLoc == nullptr) {
            SPDLOG_ERROR("Merchant prices: no location entry for the magic bean salesman; skipping its price");
        } else {
            beanItemLoc->SetCustomPrice(static_cast<uint16_t>(randomBeanPrice ? GetRandomPrice(beanLoc, merchantPrices)
                                                                              : beanLoc->GetVanillaPrice()));
        }

        auto merchantLoc = Rando::StaticData::GetMerchantLocations();

        const bool randomMerchantPrices =
            ctx->GetOption(RSK_SHUFFLE_MERCHANTS).Is(RO_SHUFFLE_MERCHANTS_ALL_BUT_BEANS) ||
            ctx->GetOption(RSK_SHUFFLE_MERCHANTS).Is(RO_SHUFFLE_MERCHANTS_ALL);
        for (size_t i = 0; i < merchantLoc.size(); i++) {
            Rando::ItemLocation* itemLoc = ctx->GetItemLocation(merchantLoc[i]);
            Rando::Location* loc = Rando::StaticData::GetLocation(merchantLoc[i]);
            if (itemLoc == nullptr || loc == nullptr) {
                SPDLOG_ERROR("Merchant prices: no location entry for check {}; skipping it",
                             static_cast<int>(merchantLoc[i]));
                continue;
            }
            itemLoc->SetCustomPrice(static_cast<uint16_t>(randomMerchantPrices ? GetRandomPrice(loc, merchantPrices)
                                                                               : loc->GetVanillaPrice()));
        }
        StopPerformanceTimer(PT_SHOPSANITY);

        StartPerformanceTimer(PT_OWN_DUNGEON);
        // Place dungeon rewards
        SPDLOG_INFO("Shuffling and Placing Dungeon Items...");
        RandomizeDungeonRewards();

        // Place dungeon items restricted to their Own Dungeon
        for (auto dungeon : ctx->GetDungeons()->GetDungeonList()) {
            RandomizeOwnDungeon(dungeon);
        }
        StopPerformanceTimer(PT_OWN_DUNGEON);

        StartPerformanceTimer(PT_LIMITED_CHECKS);
#ifdef RSBS_SINGLE_EXECUTABLE
        // #1542 (rulings D1 and D5): under the shared song pool OoT's songs stay in
        // the pool for the single bag, which places them on the song checks of
        // both games (OoTMM placeSemiShuffled); every restricted pass below still
        // assumes them, and none takes a song check (RsbsDropReservedSongChecks).
        const bool rsbsSongUnion = OoT_ComboLogic_SongPoolUnion();
#else
        const bool rsbsSongUnion = false;
#endif
        // Then Place songs if song shuffle is set to specific locations
        if (!rsbsSongUnion && ctx->GetOption(RSK_SHUFFLE_SONGS).IsNot(RO_SONG_SHUFFLE_ANYWHERE) &&
            ctx->GetOption(RSK_SHUFFLE_SONGS).IsNot(RO_SONG_SHUFFLE_OFF)) {
            // Get each song
            std::vector<RandomizerGet> songs = FilterAndEraseFromPool(itemPool, [](const auto i) {
                return Rando::StaticData::RetrieveItem(i).GetItemType() == ITEMTYPE_SONG;
            });
#ifdef RSBS_SINGLE_EXECUTABLE
            // #1085: a shared song stays in the pool for the single bag, which
            // places it as the pair's ONE copy; its song spot is left to the bag.
            RsbsHoldBackSharedSongs(songs);
#endif

            // Get each song location
            std::vector<RandomizerCheck> songLocations;
            if (ctx->GetOption(RSK_SHUFFLE_SONGS).Is(RO_SONG_SHUFFLE_SONG_LOCATIONS)) {
                songLocations = FilterFromPool(ctx->allLocations, [](const auto loc) {
                    return Rando::StaticData::GetLocation(loc)->GetRCType() == RCTYPE_SONG_LOCATION;
                });

            } else if (ctx->GetOption(RSK_SHUFFLE_SONGS).Is(RO_SONG_SHUFFLE_DUNGEON_REWARDS)) {
                songLocations = FilterFromPool(ctx->allLocations, [](const auto loc) {
                    return Rando::StaticData::GetLocation(loc)->GetRCType() == RCTYPE_BOSS_HEART_OR_OTHER_REWARD ||
                           loc == RC_SHEIK_IN_ICE_CAVERN || loc == RC_SONG_FROM_IMPA;
                });
            }

#ifdef RSBS_SINGLE_EXECUTABLE
            // #1169 XW4: OoTMM refuses more songs than spots before placing any
            // (solve.ts placeSemiShuffled), counted here, after the starting songs
            // (item_pool.cpp) and the #1085 hold-back above. Only a separate Song
            // of Soaring (OoT) makes thirteen for twelve; it ends Generate, no retry.
            if (OoT_SongSpots_RefuseOverflow(songs, songLocations.size(),
                                             (uint8_t)ctx->GetOption(RSK_SHUFFLE_SONGS).Get()) != 0) {
                StopPerformanceTimer(PT_LIMITED_CHECKS);
                return -2;
            }
#endif
            AssumedFill(songs, songLocations, true);
        }
#ifdef RSBS_SINGLE_EXECUTABLE
        else if (ctx->GetOption(RSK_SHUFFLE_SONGS).Is(RO_SONG_SHUFFLE_OFF)) {
            // #1085: Off placed every song at its vanilla check (item_pool.cpp); a
            // shared song leaves it for the pool, and the check for the bag. A
            // shared WARP song is not held back under Off (#1169 XW15): it stays.
            RsbsReleaseVanillaSharedSongs();
        }
#endif

        // Then place dungeon items that are assigned to restrictive location pools
        RandomizeDungeonItems();
        SPDLOG_INFO("Dungeon Items Done");

        // Then place Link's Pocket Item if it has to be an advancement item
        RandomizeLinksPocket();
        StopPerformanceTimer(PT_LIMITED_CHECKS);

#ifdef RSBS_SINGLE_EXECUTABLE
        // ====================================================================
        // THE SINGLE BAG'S SEAM (ADR 0010 increment 3, D3; audit §4.6; lane K11).
        //
        // For a PAIRED world the general pass below — the remaining-advancement
        // AssumedFill over ctx->allLocations and the junk FastFill — is NOT this
        // function's to run: items leave origin pools, and one fill at the
        // creation event draws from the union of this pool and MM's and places
        // across both games' hosts (src/common/combo_single_bag.h). So the fill
        // stops HERE, with the restricted passes above done exactly as before,
        // the general pass's hosts empty, and its items still in itemPool — which
        // is precisely the state the coordinator's OoT engine and
        // OoT_ComboLogic_ExportPool's current-pool mode are written against.
        //
        // What it does NOT do here, deliberately: GeneratePlaythrough and the
        // beatability check (OoT alone is in general not beatable under one bag;
        // the proof is the coordinator's exit condition, over BOTH games), the
        // WotH / barren passes that read that playthrough, the overrides and the
        // hints. OoT_ComboLogic_FinishGeneralPass runs the per-game remainder
        // after the coordinator has placed the bag.
        //
        // A restricted pass that failed still retries, the native way.
        if (OoT_ComboLogic_DeferGeneralPassWanted()) {
            if (!placementFailure) {
                OoT_ComboLogic_SetGeneralPassDeferred(1);
                SPDLOG_INFO("Paired world: the general pass is deferred to the single-bag fill at the creation event");
                SPDLOG_DEBUG("Number of retries {}", retries);
                return 1;
            }
            if (retries < 9) {
                SPDLOG_DEBUG("A restricted pass failed. Retrying...");
                Regions::ResetAllLocations();
                logic->Reset();
                ClearProgress();
            }
            retries++;
            continue;
        }
#endif

        StartPerformanceTimer(PT_ADVANCEMENT_ITEMS);
        SPDLOG_INFO("Shuffling Advancement Items");
        // Then place the rest of the advancement items
        std::vector<RandomizerGet> remainingAdvancementItems = FilterAndEraseFromPool(
            itemPool, [](const auto i) { return Rando::StaticData::RetrieveItem(i).IsAdvancement(); });
        AssumedFill(remainingAdvancementItems, ctx->allLocations, true);
        StopPerformanceTimer(PT_ADVANCEMENT_ITEMS);

        StartPerformanceTimer(PT_REMAINING_ITEMS);
        // Fast fill for the rest of the pool
        SPDLOG_INFO("Shuffling Remaining Items");
        std::vector<RandomizerGet> remainingPool = FilterAndEraseFromPool(itemPool, [](const auto i) { return true; });
        FastFill(remainingPool, GetAllEmptyLocations(), false);
        StopPerformanceTimer(PT_REMAINING_ITEMS);

        StartPerformanceTimer(PT_PLAYTHROUGH_GENERATION);
        std::vector<RandomizerCheck> lateLocations = GeneratePlaythrough();
        StopPerformanceTimer(PT_PLAYTHROUGH_GENERATION);
        // Successful placement, produced beatable result
        if (ctx->playthroughBeatable && !placementFailure) {
            SPDLOG_INFO("Calculating Playthrough...");
            StartPerformanceTimer(PT_PARE_DOWN_PLAYTHROUGH);
#ifdef RSBS_SINGLE_EXECUTABLE
            // [RSBS #1736] The unpared playthrough, for the test-only probe below (empty unless armed).
            const std::vector<std::vector<RandomizerCheck>> rsbsUnpared =
                sRsbsParingProbeArmed ? ctx->playthroughLocations : std::vector<std::vector<RandomizerCheck>>{};
#endif
            PareDownPlaythrough(lateLocations);
#ifdef RSBS_SINGLE_EXECUTABLE
            RsbsProbePairedDownPlaythrough(rsbsUnpared);
#endif
            StopPerformanceTimer(PT_PARE_DOWN_PLAYTHROUGH);

            StartPerformanceTimer(PT_WOTH);
            CalculateWotH();
            StopPerformanceTimer(PT_WOTH);

            StartPerformanceTimer(PT_FOOLISH);
            CalculateBarren();
            StopPerformanceTimer(PT_FOOLISH);
            SPDLOG_INFO("Calculating Playthrough Done");

            StartPerformanceTimer(PT_OVERRIDES);
            ctx->CreateItemOverrides();
            ctx->GetEntranceShuffler()->CreateEntranceOverrides();
            StopPerformanceTimer(PT_OVERRIDES);

            StartPerformanceTimer(PT_HINTS);
            CreateAllHints();
            CreateWarpSongTexts();
            StopPerformanceTimer(PT_HINTS);
            SPDLOG_DEBUG("Number of retries {}", retries);
            return 1;
        }
        // Unsuccessful placement
        if (retries < 9) {
            SPDLOG_DEBUG("Failed to generate a beatable seed. Retrying...");
            Regions::ResetAllLocations();
            logic->Reset();
            ClearProgress();
        }
        retries++;
    }
    // All retries failed
    return -1;
}
