#include "Rando.h"
#include "2s2h/Rando/Logic/Logic.h"
#include "2s2h/Rando/StaticData/StaticData.h"
#include <utility>
#include "2s2h/ShipUtils.h"
#include <libultraship/libultraship.h>
#include <libultraship/bridge/consolevariablebridge.h>
#ifdef RSBS_SINGLE_EXECUTABLE
#include "Foreign.h" // #1369: ShuffleSwimForWorld / ShuffleOcarinaButtonsForWorld
#include "WalletChuGate.h" // #1702 C3: no starting rupees without a wallet
#include "foreign_items.h" // #1900: Combo_ComboCrossItemRule2, Combo_ComboSettingsFrozen
#include <algorithm>       // #1900: std::find
#endif

// Starting items is a dynamically sized list of strings, so we can't store it with the other options because it can't
// fit in a CVar. We have to store it in various places
// - In the spoiler file, under startingItems as an array of strings ["RI_OCARINA"...]
// - In the save file, in randoSaveInfo.randoStartingItems as an array of u16 [RI_OCARINA...]
// - In the config file, under CVars.gRando.StartingItems as an array of strings ["RI_OCARINA"...]

namespace Rando {

// RedShipBlueShip #1369: does this world shuffle `option`'s item? Swim and the
// ocarina buttons also count the pair's one shuffle from the frozen combo record,
// so an MM that does not shuffle them by its own options does not start with them.
static bool RsbsWorldShuffles(const RandoSaveInfo& randoSaveInfo, RandoOptionId option) {
#ifdef RSBS_SINGLE_EXECUTABLE
    if (option == RO_SHUFFLE_SWIM) {
        return Foreign::ShuffleSwimForWorld(randoSaveInfo.randoSaveOptions);
    }
    if (option == RO_SHUFFLE_OCARINA_BUTTONS) {
        return Foreign::ShuffleOcarinaButtonsForWorld(randoSaveInfo.randoSaveOptions);
    }
#endif
    return randoSaveInfo.randoSaveOptions[option] == RO_GENERIC_YES;
}

std::vector<RandoItemId> GetComputedStartingItems(RandoSaveInfo& randoSaveInfo) {
    std::vector<RandoItemId> startingItems;

    if (randoSaveInfo.randoSaveOptions[RO_STARTING_MAPS_AND_COMPASSES]) {
        std::vector<RandoItemId> MapsAndCompasses = {
            RI_GREAT_BAY_COMPASS,       RI_GREAT_BAY_MAP,       RI_SNOWHEAD_COMPASS,       RI_SNOWHEAD_MAP,
            RI_STONE_TOWER_COMPASS,     RI_STONE_TOWER_MAP,     RI_TINGLE_MAP_CLOCK_TOWN,  RI_TINGLE_MAP_GREAT_BAY,
            RI_TINGLE_MAP_ROMANI_RANCH, RI_TINGLE_MAP_SNOWHEAD, RI_TINGLE_MAP_STONE_TOWER, RI_TINGLE_MAP_WOODFALL,
            RI_WOODFALL_COMPASS,        RI_WOODFALL_MAP,
        };

        for (RandoItemId itemId : MapsAndCompasses) {
            startingItems.push_back(itemId);
        }
    }

    if (randoSaveInfo.randoSaveOptions[RO_PLACEMENT_SMALL_KEYS] == RO_DUNGEON_ITEM_START_WITH) {
        startingItems.insert(startingItems.end(), 1, RI_WOODFALL_SMALL_KEY);
        startingItems.insert(startingItems.end(), 3, RI_SNOWHEAD_SMALL_KEY);
        startingItems.insert(startingItems.end(), 1, RI_GREAT_BAY_SMALL_KEY);
        startingItems.insert(startingItems.end(), 4, RI_STONE_TOWER_SMALL_KEY);
    }

    if (randoSaveInfo.randoSaveOptions[RO_PLACEMENT_BOSS_KEYS] == RO_DUNGEON_ITEM_START_WITH) {
        startingItems.push_back(RI_WOODFALL_BOSS_KEY);
        startingItems.push_back(RI_SNOWHEAD_BOSS_KEY);
        startingItems.push_back(RI_GREAT_BAY_BOSS_KEY);
        startingItems.push_back(RI_STONE_TOWER_BOSS_KEY);
    }

    const bool startChestFairies =
        randoSaveInfo.randoSaveOptions[RO_PLACEMENT_STRAY_FAIRIES] == RO_DUNGEON_ITEM_START_WITH;
    const bool startOtherFairies =
        randoSaveInfo.randoSaveOptions[RO_PLACEMENT_STRAY_FAIRIES_OTHER] == RO_DUNGEON_ITEM_START_WITH;
    if (startChestFairies || startOtherFairies) {
        const std::pair<DungeonSceneIndex, RandoItemId> strayFairies[] = {
            { DUNGEON_SCENE_INDEX_WOODFALL_TEMPLE, RI_WOODFALL_STRAY_FAIRY },
            { DUNGEON_SCENE_INDEX_SNOWHEAD_TEMPLE, RI_SNOWHEAD_STRAY_FAIRY },
            { DUNGEON_SCENE_INDEX_GREAT_BAY_TEMPLE, RI_GREAT_BAY_STRAY_FAIRY },
            { DUNGEON_SCENE_INDEX_STONE_TOWER_TEMPLE, RI_STONE_TOWER_STRAY_FAIRY },
        };

        for (const auto& [dungeonIndex, itemId] : strayFairies) {
            int chestCount = 0;
            int otherCount = 0;
            Logic::GetStrayFairyCheckCounts(dungeonIndex, &chestCount, &otherCount);
            const int grantCount = (startChestFairies ? chestCount : 0) + (startOtherFairies ? otherCount : 0);
            if (grantCount > 0) {
                startingItems.insert(startingItems.end(), (size_t)grantCount, itemId);
            }
        }

        if (startOtherFairies) {
            startingItems.push_back(RI_CLOCK_TOWN_STRAY_FAIRY);
        }
    }

    if (!RsbsWorldShuffles(randoSaveInfo, RO_SHUFFLE_SWIM)) {
        startingItems.push_back(RI_ABILITY_SWIM);
    }

    if (randoSaveInfo.randoSaveOptions[RO_SHUFFLE_ENEMY_SOULS] != RO_GENERIC_YES) {
        for (int i = RI_SOUL_ENEMY_ALIEN; i <= RI_SOUL_ENEMY_WOLFOS; i++) {
            startingItems.push_back((RandoItemId)i);
        }
    }

    if (!RsbsWorldShuffles(randoSaveInfo, RO_SHUFFLE_OCARINA_BUTTONS)) {
        for (int i = RI_OCARINA_BUTTON_A; i <= RI_OCARINA_BUTTON_C_UP; i++) {
            startingItems.push_back((RandoItemId)i);
        }
    }

    // Doesn't necessarily mean they can play them just sets the infs's for completeness
    if (randoSaveInfo.randoSaveOptions[RO_SHUFFLE_SONG_DOUBLE_TIME] != RO_GENERIC_YES) {
        startingItems.push_back(RI_SONG_DOUBLE_TIME);
    }
    if (randoSaveInfo.randoSaveOptions[RO_SHUFFLE_SONG_INVERTED_TIME] != RO_GENERIC_YES) {
        startingItems.push_back(RI_SONG_INVERTED_TIME);
    }

    // When shuffling time, if the player did not choose any starting time items, we need to give them at least one.
    if (randoSaveInfo.randoSaveOptions[RO_CLOCK_SHUFFLE] == RO_GENERIC_YES) {
        bool hasTimeItem = false;
        for (RandoItemId randoItemId : Rando::GetStartingItemsFromSave(randoSaveInfo)) {
            if (randoItemId >= RI_TIME_DAY_1 && randoItemId <= RI_TIME_PROGRESSIVE) {
                hasTimeItem = true;
                break;
            }
        }
        if (!hasTimeItem) {
            if (randoSaveInfo.randoSaveOptions[RO_CLOCK_SHUFFLE_PROGRESSIVE] == RO_CLOCK_SHUFFLE_RANDOM) {
                Ship_Random_Seed(randoSaveInfo.finalSeed);
                startingItems.push_back((RandoItemId)(RI_TIME_DAY_1 + Ship_Random(0, 6)));
            } else {
                startingItems.push_back(RI_TIME_PROGRESSIVE);
            }
        }
    }

#ifdef RSBS_SINGLE_EXECUTABLE
    // #1900: Start With Child's Wallet, computed from its option like Start With Map
    // & Compass above, so the pool (GeneratePools removes one RI_WALLET_CHILD) and the
    // grant read one list, paired or solo. Never under the frozen Shared Child's
    // Wallet rule (the resolution already zeroes the slot there): the pair's one
    // Child's Wallet is then a Progressive Wallet in this pool, not RI_WALLET_CHILD.
    if (Foreign::StartingChildWalletForWorld(randoSaveInfo.randoSaveOptions) &&
        !Combo_ComboCrossItemRule2(RSBS_XITEM2_SHARED_CHILD_WALLET)) {
        startingItems.push_back(RI_WALLET_CHILD);
    }
#endif

    return startingItems;
}

void GrantStartingItems() {
    std::vector<RandoItemId> startingItems = Rando::GetStartingItemsFromSave(gSaveContext.save.shipSaveInfo.rando);
    std::vector<RandoItemId> computedStartingItems =
        Rando::GetComputedStartingItems(gSaveContext.save.shipSaveInfo.rando);
    startingItems.insert(startingItems.end(), computedStartingItems.begin(), computedStartingItems.end());
#ifdef RSBS_SINGLE_EXECUTABLE
    const bool rsbsStartedChildWallet =
        std::find(computedStartingItems.begin(), computedStartingItems.end(), RI_WALLET_CHILD) !=
        computedStartingItems.end();
#endif

    for (RandoItemId startingItem : startingItems) {
        Rando::GiveItem(Rando::ConvertItem(startingItem));
    }

    if (RANDO_SAVE_OPTIONS[RO_STARTING_HEALTH] != 3) {
        gSaveContext.save.saveInfo.playerData.healthCapacity = gSaveContext.save.saveInfo.playerData.health =
            RANDO_SAVE_OPTIONS[RO_STARTING_HEALTH] * 0x10;
    }

    if (RANDO_SAVE_OPTIONS[RO_STARTING_CONSUMABLES]) {
        Rando::GiveItem(RI_DEKU_STICK);
        Rando::GiveItem(RI_DEKU_NUT);
        AMMO(ITEM_DEKU_STICK) = CUR_CAPACITY(UPG_DEKU_STICKS);
        AMMO(ITEM_DEKU_NUT) = CUR_CAPACITY(UPG_DEKU_NUTS);
    }

#ifdef RSBS_SINGLE_EXECUTABLE
    // #1702 C3: Majora's Mask holds no rupees until its Child's Wallet (a started one
    // is already given above, so it opens this).
    if (RANDO_SAVE_OPTIONS[RO_STARTING_RUPEES] && !MM_Combo_WalletGated()) {
#else
    if (RANDO_SAVE_OPTIONS[RO_STARTING_RUPEES]) {
#endif
        gSaveContext.save.saveInfo.playerData.rupees = CUR_CAPACITY(UPG_WALLET);
        // Clear any accumulator from starting wallet items since rupees are set directly.
        gSaveContext.rupeeAccumulator = 0;
    }
#ifdef RSBS_SINGLE_EXECUTABLE
    // #1900: a started Child's Wallet in a paired file is MM's birth wallet, not a find.
    // MM_Combo_GiveChildWallet queued a Fill Wallets fill into the accumulator inside
    // OoT's creation; the half (and the seed package) must not freeze it. MM's balance
    // comes from the pair's pool at the first arrival, as in the shuffle-off world.
    if (rsbsStartedChildWallet && Combo_ComboSettingsFrozen()) {
        gSaveContext.rupeeAccumulator = 0;
    }
#endif
}

std::vector<RandoItemId> GetStartingItemsFromSpoiler(nlohmann::json& spoiler) {
    auto startingItemsStrings = spoiler["startingItems"].get<std::vector<std::string>>();
    std::vector<RandoItemId> startingItems;

    for (auto& itemName : startingItemsStrings) {
        auto randoItemId = Rando::StaticData::GetItemIdFromName(itemName.c_str());
        if (randoItemId > RI_UNKNOWN && randoItemId < RI_MAX) {
            startingItems.push_back(randoItemId);
        }
    }

    return startingItems;
}

void SetStartingItemsInSpoiler(nlohmann::json& spoiler, std::vector<RandoItemId>& startingItems) {
    std::vector<std::string> startingItemsJson;
    for (auto& randoItemId : startingItems) {
        if (randoItemId > RI_UNKNOWN && randoItemId < RI_MAX) {
            startingItemsJson.push_back(Rando::StaticData::Items[randoItemId].spoilerName);
        }
    }
    spoiler["startingItems"] = startingItemsJson;
}

std::vector<RandoItemId> GetStartingItemsFromSave(RandoSaveInfo& randoSaveInfo) {
    std::vector<RandoItemId> startingItems;

    for (int i = 0; i < ARRAY_COUNT(randoSaveInfo.randoStartingItems); i++) {
        if (randoSaveInfo.randoStartingItems[i] > RI_UNKNOWN && randoSaveInfo.randoStartingItems[i] < RI_MAX) {
            startingItems.push_back((RandoItemId)randoSaveInfo.randoStartingItems[i]);
        }
    }

    return startingItems;
}

void SetStartingItemsInSave(RandoSaveInfo& randoSaveInfo, std::vector<RandoItemId>& startingItems) {
    memset(&randoSaveInfo.randoStartingItems, 0, sizeof(randoSaveInfo.randoStartingItems));

    size_t index = 0;
    for (auto& randoItemId : startingItems) {
        if (index >= ARRAY_COUNT(randoSaveInfo.randoStartingItems)) {
            break;
        }
        randoSaveInfo.randoStartingItems[index++] = randoItemId;
    }
}

std::vector<RandoItemId> GetStartingItemsFromConfig() {
    std::vector<RandoItemId> startingItems = { RI_PROGRESSIVE_SWORD, RI_SHIELD_HERO, RI_OCARINA, RI_SONG_TIME };

    // Null-guarded for the display-free harness (#498/#564): the ROM-free tier
    // runs without a Ship::Context, and an absent context yields the same
    // defaults an absent config block does. (A paired world never reads this
    // list since #879: its start and its identity term are the combo's own,
    // Rando::Foreign::PairedStartingItems.)
    auto shipContext = Ship::Context::GetInstance();
    if (shipContext == nullptr || shipContext->GetConfig() == nullptr) {
        return startingItems;
    }
    auto allConfig = shipContext->GetConfig()->GetNestedJson();

    // Verify that the config has CVars.gRando.StartingItems and its an array
    if (allConfig.find("CVars") != allConfig.end() && allConfig["CVars"].is_object() &&
        allConfig["CVars"].find("gRando") != allConfig["CVars"].end() && allConfig["CVars"]["gRando"].is_object() &&
        allConfig["CVars"]["gRando"].find("StartingItems") != allConfig["CVars"]["gRando"].end() &&
        allConfig["CVars"]["gRando"]["StartingItems"].is_array()) {
        startingItems.clear();

        auto startingItemsStrings = allConfig["CVars"]["gRando"]["StartingItems"].get<std::vector<std::string>>();
        for (auto& itemName : startingItemsStrings) {
            auto randoItemId = Rando::StaticData::GetItemIdFromName(itemName.c_str());
            if (randoItemId > RI_UNKNOWN && randoItemId < RI_MAX) {
                startingItems.push_back(randoItemId);
            }
        }
    }

    return startingItems;
}

void SetStartingItemsInConfig(std::vector<RandoItemId>& startingItems) {
    auto startingItemsJson = nlohmann::json::array();
    for (auto& randoItemId : startingItems) {
        if (randoItemId > RI_UNKNOWN && randoItemId < RI_MAX) {
            startingItemsJson.push_back(Rando::StaticData::Items[randoItemId].spoilerName);
        }
    }
    Ship::Context::GetInstance()->GetConfig()->SetBlock("CVars.gRando.StartingItems", startingItemsJson);
    Ship::Context::GetInstance()->GetConfig()->Save();
}

} // namespace Rando
