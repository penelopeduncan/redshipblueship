/**
 * @file mm_child_wallet_gate_test.cpp
 * MM's half of the #1702 C3 locks: Majora's Mask's own Shuffle Child's Wallet.
 *
 * THE HELPERS (MM_CwgTest_*) the redship row `mm-child-wallet-gate`
 * (src/common/tests/test_child_wallet_gate_mm.c) drives MM's REAL give
 * (Rando::GiveItem, MM_Combo_GiveChildWallet), obtainability and conversion
 * (Rando::IsItemObtainable, Rando::ConvertItem) and CAN_AFFORD through. They only
 * name MM's ids and put MM's live save in a known state; every decision is the
 * production code's (WalletChuGate.h). Nothing here reads a CVar, OTRGlobals or
 * MM_gPlayState: the wallet's give and the shared shims touch gSaveContext only.
 *
 * THE LOGIC ROW (MM_ChildWalletLogic_RunHeadless, the rando row
 * `mm-child-wallet-logic`, mm-logic-gates' bring-up): every MM logic row that
 * spends rupees and has no CAN_AFFORD (the bank, the games, the scrubs, the
 * potion and bean refills, the boat), evaluated over MM's REAL region lambdas
 * with everything else they ask for owned: closed while Majora's Mask holds no
 * wallet, open once it holds its Child's Wallet.
 */
#ifdef RSBS_SINGLE_EXECUTABLE

#include "global.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>

#include "Rando/Rando.h"
#include "Rando/Types.h"
#include "Rando/Logic/Logic.h"
#include "Rando/StaticData/StaticData.h"
#include "Rando/WalletChuGate.h"

extern "C" {
#include "variables.h"
}

extern "C" void MM_Rando_InitCore(void);

namespace {

/** The check CAN_AFFORD is asked about (any shop row: only its price is read). */
constexpr RandoCheckId kCwgPricedCheck = RC_TRADING_POST_SHOP_ITEM_01;

void CwgSetHeld(bool held) {
    const int flag = RANDO_INF_OBTAINED_CHILD_WALLET;
    if (held) {
        gSaveContext.save.shipSaveInfo.rando.randoInf[flag >> 4] |= (u16)(1u << (flag & 0xF));
    } else {
        gSaveContext.save.shipSaveInfo.rando.randoInf[flag >> 4] &= (u16) ~(1u << (flag & 0xF));
    }
}

} // namespace

/** MM's live save as a fresh randomizer file: every slot empty, human, the 0xFF
 *  session fileNum, GAMEMODE_NORMAL when @p live (a live file, as the shared shims
 *  require) else GAMEMODE_FILE_SELECT (a creation), a randomizer save when
 *  @p rando, MM's own Shuffle Child's Wallet @p option, Vanilla logic when
 *  @p vanillaLogic else Glitchless. */
extern "C" void MM_CwgTest_ArmLive(int rando, int option, int vanillaLogic, int live) {
    std::memset(&gSaveContext, 0, sizeof(SaveContext));
    std::memset(gSaveContext.save.saveInfo.inventory.items, ITEM_NONE,
                sizeof(gSaveContext.save.saveInfo.inventory.items));
    gSaveContext.fileNum = 0xFF;
    gSaveContext.gameMode = live != 0 ? GAMEMODE_NORMAL : GAMEMODE_FILE_SELECT;
    gSaveContext.save.playerForm = PLAYER_FORM_HUMAN;
    if (rando != 0) {
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
    }
    RANDO_SAVE_OPTIONS[RO_SHUFFLE_CHILD_WALLET] = option != 0 ? RO_GENERIC_YES : RO_GENERIC_NO;
    RANDO_SAVE_OPTIONS[RO_LOGIC] = vanillaLogic != 0 ? RO_LOGIC_VANILLA : RO_LOGIC_GLITCHLESS;
}

/** RANDO_INF_OBTAINED_CHILD_WALLET set (@p held 1) or clear (0). */
extern "C" void MM_CwgTest_SetHeld(int held) {
    CwgSetHeld(held != 0);
}

extern "C" int MM_CwgTest_Held(void) {
    const int flag = RANDO_INF_OBTAINED_CHILD_WALLET;
    return (gSaveContext.save.shipSaveInfo.rando.randoInf[flag >> 4] & (1u << (flag & 0xF))) != 0 ? 1 : 0;
}

/** MM's wallet tier, rupees and pending accumulator. */
extern "C" void MM_CwgTest_SetWallet(int tier, int rupees, int accumulator) {
    MM_Inventory_ChangeUpgrade(UPG_WALLET, (u32)tier);
    gSaveContext.save.saveInfo.playerData.rupees = (s16)rupees;
    gSaveContext.rupeeAccumulator = (s16)accumulator;
}

extern "C" int MM_CwgTest_Tier(void) {
    return (int)CUR_UPG_VALUE(UPG_WALLET);
}

extern "C" int MM_CwgTest_Rupees(void) {
    return (int)gSaveContext.save.saveInfo.playerData.rupees;
}

extern "C" int MM_CwgTest_Accumulator(void) {
    return (int)gSaveContext.rupeeAccumulator;
}

/** MM's RI ids by index: 0 RI_WALLET_CHILD, 1 RI_PROGRESSIVE_WALLET, 2 RI_WALLET_ADULT,
 *  3 RI_WALLET_GIANT; -1 past them. */
extern "C" int MM_CwgTest_Id(int which) {
    static const int kIds[] = { RI_WALLET_CHILD, RI_PROGRESSIVE_WALLET, RI_WALLET_ADULT, RI_WALLET_GIANT };
    return (which >= 0 && which < (int)(sizeof(kIds) / sizeof(kIds[0]))) ? kIds[which] : -1;
}

/** Rando::IsItemObtainable(@p ri), no check. */
extern "C" int MM_CwgTest_Obtainable(int ri) {
    return Rando::IsItemObtainable((RandoItemId)ri) ? 1 : 0;
}

/** Rando::ConvertItem(@p ri), no check. */
extern "C" int MM_CwgTest_Convert(int ri) {
    return (int)Rando::ConvertItem((RandoItemId)ri);
}

/** MM's REAL rando give, Rando::GiveItem(@p ri). */
extern "C" void MM_CwgTest_GiveRando(int ri) {
    Rando::GiveItem((RandoItemId)ri);
}

/** #1900: MM's creation start over the live save MM_CwgTest_ArmLive left, as
 *  OnFileCreate runs it: MM's Start With Child's Wallet @p start and Start With Full
 *  Wallet @p fullWallet put into the saved options (every other computed start item
 *  shuffled away, so the computed list is the Child's Wallet or nothing), then the
 *  production birth (MM_Combo_ApplyChildWalletBirth) and the REAL
 *  Rando::GrantStartingItems. gSaveContext only: no CVar, no OTRGlobals, no PlayState. */
extern "C" void MM_CwgTest_GrantStart(int start, int fullWallet) {
    RANDO_SAVE_OPTIONS[RO_STARTING_CHILD_WALLET] = start != 0 ? RO_GENERIC_YES : RO_GENERIC_NO;
    RANDO_SAVE_OPTIONS[RO_STARTING_RUPEES] = fullWallet != 0 ? RO_GENERIC_YES : RO_GENERIC_NO;
    RANDO_SAVE_OPTIONS[RO_STARTING_HEALTH] = 3;
    for (const RandoOptionId shuffled : { RO_SHUFFLE_SWIM, RO_SHUFFLE_ENEMY_SOULS, RO_SHUFFLE_OCARINA_BUTTONS,
                                          RO_SHUFFLE_SONG_DOUBLE_TIME, RO_SHUFFLE_SONG_INVERTED_TIME }) {
        RANDO_SAVE_OPTIONS[shuffled] = RO_GENERIC_YES;
    }
    MM_Combo_ApplyChildWalletBirth();
    Rando::GrantStartingItems();
}

/** #1900: does MM's computed start (Rando::GetComputedStartingItems over the live
 *  save) hold RI_WALLET_CHILD? */
extern "C" int MM_CwgTest_StartComputesChildWallet(void) {
    for (const RandoItemId id : Rando::GetComputedStartingItems(gSaveContext.save.shipSaveInfo.rando)) {
        if (id == RI_WALLET_CHILD) {
            return 1;
        }
    }
    return 0;
}

/** #1900: MM's Start With Child's Wallet slot in the live save, written directly (a
 *  hand-set slot, past the resolution's lock). */
extern "C" void MM_CwgTest_SetStartOption(int start) {
    RANDO_SAVE_OPTIONS[RO_STARTING_CHILD_WALLET] = start != 0 ? RO_GENERIC_YES : RO_GENERIC_NO;
}

/** CAN_AFFORD over a check priced @p price (the slot's price put back after). */
extern "C" int MM_CwgTest_CanAfford(int price) {
    const u16 saved = RANDO_SAVE_CHECKS[kCwgPricedCheck].price;
    RANDO_SAVE_CHECKS[kCwgPricedCheck].price = (u16)price;
    const bool afford = CAN_AFFORD(kCwgPricedCheck);
    RANDO_SAVE_CHECKS[kCwgPricedCheck].price = saved;
    return afford ? 1 : 0;
}

// ============================================================================
// THE LOGIC ROW (mm-child-wallet-logic)
// ============================================================================

namespace {

int sCwgLogicFailures = 0;

void CwgLogicFail(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    fprintf(stderr, "[MM-CHILD-WALLET-LOGIC] FAIL: ");
    vfprintf(stderr, fmt, args);
    fprintf(stderr, "\n");
    va_end(args);
    sCwgLogicFailures++;
}

/** One logic row that spends rupees: a check (@p event RE_MAX) or an event. */
struct CwgSite {
    const char* name;
    RandoRegionId region;
    RandoCheckId check;
    RandoEvent event;
};

// Every row #1702 C3 prefixed with MM_HAS_WALLET (Logic/Regions/*.cpp), in the
// order of its file. OoTMM's can_use_wallet(1) (macros_mm.yml:412) gates each.
const CwgSite kCwgSites[] = {
    // Central.cpp: the bank (clock_town.yml:151-153), even under its tricks.
    { "bank adult's wallet", RR_CLOCK_TOWN_WEST, RC_CLOCK_TOWN_WEST_BANK_ADULTS_WALLET, RE_MAX },
    { "bank piece of heart", RR_CLOCK_TOWN_WEST, RC_CLOCK_TOWN_WEST_BANK_PIECE_OF_HEART, RE_MAX },
    { "bank interest", RR_CLOCK_TOWN_WEST, RC_CLOCK_TOWN_WEST_BANK_INTEREST, RE_MAX },
    { "honey & darling all days", RR_HONEY_AND_DARLING, RC_CLOCK_TOWN_EAST_HONEY_DARLING_ALL_DAYS, RE_MAX },
    { "honey & darling any day", RR_HONEY_AND_DARLING, RC_CLOCK_TOWN_EAST_HONEY_DARLING_ANY_DAY, RE_MAX },
    { "lottery", RR_LOTTERY_SHOP, RC_CLOCK_TOWN_WEST_LOTTERY, RE_MAX },
    { "swordsman school", RR_SWORDSMAN_SCHOOL, RC_SWORDSMAN_SCHOOL_PIECE_OF_HEART, RE_MAX },
    { "deku playground all days", RR_TOWN_DEKU_PLAYGROUND, RC_DEKU_PLAYGROUND_ALL_DAYS, RE_MAX },
    { "deku playground any day", RR_TOWN_DEKU_PLAYGROUND, RC_DEKU_PLAYGROUND_ANY_DAY, RE_MAX },
    // The playground's rupee checks carry no wallet term (they need only their
    // day's event, Central.cpp): the three day events below gate them.
    { "deku playground day 1", RR_TOWN_DEKU_PLAYGROUND, RC_UNKNOWN, RE_DEKU_PLAYGROUND_1 },
    { "deku playground day 2", RR_TOWN_DEKU_PLAYGROUND, RC_UNKNOWN, RE_DEKU_PLAYGROUND_2 },
    { "deku playground day 3", RR_TOWN_DEKU_PLAYGROUND, RC_UNKNOWN, RE_DEKU_PLAYGROUND_3 },
    { "town archery high", RR_TOWN_SHOOTING_GALLERY, RC_CLOCK_TOWN_EAST_SHOOTING_GALLERY_HIGH_SCORE, RE_MAX },
    { "town archery perfect", RR_TOWN_SHOOTING_GALLERY, RC_CLOCK_TOWN_EAST_SHOOTING_GALLERY_PERFECT_SCORE, RE_MAX },
    { "chest game deku", RR_TREASURE_SHOP, RC_CLOCK_TOWN_EAST_TREASURE_CHEST_GAME_DEKU, RE_MAX },
    { "chest game goron", RR_TREASURE_SHOP, RC_CLOCK_TOWN_EAST_TREASURE_CHEST_GAME_GORON, RE_MAX },
    { "chest game human", RR_TREASURE_SHOP, RC_CLOCK_TOWN_EAST_TREASURE_CHEST_GAME_HUMAN, RE_MAX },
    { "chest game zora", RR_TREASURE_SHOP, RC_CLOCK_TOWN_EAST_TREASURE_CHEST_GAME_ZORA, RE_MAX },
    // East.cpp
    { "ghost hut", RR_GHOST_HUT, RC_IKANA_CANYON_GHOST_HUT_PIECE_OF_HEART, RE_MAX },
    { "ikana scrub potion", RR_IKANA_CANYON_LOWER, RC_IKANA_CANYON_SCRUB_POTION_REFILL, RE_MAX },
    { "blue potion refill", RR_IKANA_CANYON_LOWER, RC_UNKNOWN, RE_ACCESS_BLUE_POTION_REFILL },
    // North.cpp
    { "goron scrub", RR_GORON_VILLAGE, RC_GORON_VILLAGE_SCRUB_BOMB_BAG, RE_MAX },
    { "smithy razor", RR_MOUNTAIN_SMITHY, RC_MOUNTAIN_VILLAGE_SMITHY_RAZOR_SWORD, RE_MAX },
    { "smithy gilded", RR_MOUNTAIN_SMITHY, RC_MOUNTAIN_VILLAGE_SMITHY_GILDED_SWORD, RE_MAX },
    // TerminaField.cpp
    { "termina field scrub", RR_TERMINA_FIELD_SCRUB_GROTTO, RC_TERMINA_FIELD_GROTTO_SCRUB, RE_MAX },
    // MilkRoad.cpp
    { "doggy racetrack", RR_DOGGY_RACETRACK, RC_DOGGY_RACETRACK_PIECE_OF_HEART, RE_MAX },
    { "gorman track garo", RR_GORMAN_TRACK_FRONT, RC_GORMAN_TRACK_GARO_MASK, RE_MAX },
    // West.cpp
    { "fisherman", RR_GREAT_BAY_COAST_MINIGAME_PLATFORMS, RC_GREAT_BAY_COAST_FISHERMAN_MINIGAME, RE_MAX },
    { "zora scrub potion", RR_ZORA_HALL_LULUS_ROOM, RC_ZORA_HALL_SCRUB_POTION_REFILL, RE_MAX },
    { "green potion refill", RR_ZORA_HALL_LULUS_ROOM, RC_UNKNOWN, RE_ACCESS_GREEN_POTION_REFILL },
    // South.cpp
    { "red potion refill", RR_MAGIC_HAGS_POTION_SHOP, RC_UNKNOWN, RE_ACCESS_RED_POTION_REFILL },
    { "swamp scrub beans", RR_SOUTHERN_SWAMP_NORTH, RC_SOUTHERN_SWAMP_SCRUB_BEANS, RE_MAX },
    { "beans refill", RR_SOUTHERN_SWAMP_NORTH, RC_UNKNOWN, RE_ACCESS_BEANS_REFILL },
    { "swamp archery high", RR_SWAMP_SHOOTING_GALLERY, RC_SWAMP_SHOOTING_GALLERY_HIGH_SCORE, RE_MAX },
    { "swamp archery perfect", RR_SWAMP_SHOOTING_GALLERY, RC_SWAMP_SHOOTING_GALLERY_PERFECT_SCORE, RE_MAX },
    { "boat ride (Koume)", RR_TOURIST_INFORMATION, RC_UNKNOWN, RE_SOUTHERN_SWAMP_RIDE_BOAT },
};

/** The lambda of @p site, evaluated now; @p found false when the region does not
 *  hold it (the leg would probe nothing). */
bool CwgEvaluate(const CwgSite& site, bool* found) {
    *found = false;
    auto regionIt = Rando::Logic::Regions.find(site.region);
    if (regionIt == Rando::Logic::Regions.end()) {
        return false;
    }
    auto& region = regionIt->second;
    if (site.event == RE_MAX) {
        const auto it = region.checks.find(site.check);
        if (it == region.checks.end()) {
            return false;
        }
        *found = true;
        return it->second.first();
    }
    for (const auto& event : region.events) {
        if (event.first == site.event) {
            *found = true;
            return event.second();
        }
    }
    return false;
}

/** MM's live save with everything these rows ask for besides the wallet: the masks,
 *  the bow, the hookshot, the beans, a bottle, the ocarina and every song and button,
 *  the Kokiri Sword, twenty hearts, the Giant's Wallet tier, every event (but the
 *  swamp pictograph's, the boat's other way on), Shuffle Time off, every half-day;
 *  MM's own Shuffle Child's Wallet on, the Child's Wallet @p held. */
void CwgAuthorEverything(bool held) {
    std::memset(&gSaveContext, 0, sizeof(SaveContext));
    std::memset(gSaveContext.save.saveInfo.inventory.items, ITEM_NONE,
                sizeof(gSaveContext.save.saveInfo.inventory.items));
    gSaveContext.save.playerForm = PLAYER_FORM_HUMAN;
    gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
    RANDO_SAVE_OPTIONS[RO_SHUFFLE_CHILD_WALLET] = RO_GENERIC_YES;
    RANDO_SAVE_OPTIONS[RO_LOGIC] = RO_LOGIC_GLITCHLESS;
    for (const ItemId item : { ITEM_OCARINA_OF_TIME, ITEM_BOW, ITEM_HOOKSHOT, ITEM_MAGIC_BEANS, ITEM_BOTTLE, ITEM_BOMB,
                               ITEM_BOMBCHU, ITEM_DEKU_STICK, ITEM_DEKU_NUT, ITEM_ARROW_FIRE, ITEM_LENS_OF_TRUTH,
                               ITEM_MASK_DEKU, ITEM_MASK_GORON, ITEM_MASK_ZORA, ITEM_MASK_TRUTH }) {
        INV_CONTENT(item) = item;
    }
    SET_EQUIP_VALUE(EQUIP_TYPE_SWORD, EQUIP_VALUE_SWORD_KOKIRI);
    gSaveContext.save.saveInfo.playerData.healthCapacity = gSaveContext.save.saveInfo.playerData.health = 20 * 0x10;
    gSaveContext.save.saveInfo.playerData.isMagicAcquired = true;
    gSaveContext.save.saveInfo.inventory.questItems = 0xFFFFFFFFu;
    MM_Inventory_ChangeUpgrade(UPG_WALLET, 2);
    for (u16& word : gSaveContext.save.shipSaveInfo.rando.randoInf) {
        word = 0xFFFFu;
    }
    for (u8& event : gSaveContext.save.shipSaveInfo.rando.randoEvents) {
        event = 1;
    }
    RANDO_EVENTS[RE_ACCESS_PICTOGRAPH_SWAMP_GENERIC] = 0;
    CwgSetHeld(held);
}

} // namespace

/** MM's own Shuffle Child's Wallet key (the StaticData row's cvar), so the world row
 *  never spells a key literal. */
extern "C" const char* MM_CwgTest_OptionKey(void) {
    return Rando::StaticData::Options[RO_SHUFFLE_CHILD_WALLET].cvar;
}

/** Does MM check @p rc cost rupees: a row of kCwgSites, a Deku Playground check
 *  (the playground's rupees are reached only through its paid events), or a
 *  priced check (CAN_AFFORD's shops and merchants; the price the save holds)? */
extern "C" int MM_CwgTest_IsRupeeCostCheck(int rc) {
    for (const CwgSite& site : kCwgSites) {
        if (site.event == RE_MAX && (int)site.check == rc) {
            return 1;
        }
    }
    const auto playground = Rando::Logic::Regions.find(RR_TOWN_DEKU_PLAYGROUND);
    if (playground != Rando::Logic::Regions.end() && playground->second.checks.count((RandoCheckId)rc) != 0) {
        return 1;
    }
    return (rc > (int)RC_UNKNOWN && rc < (int)RC_MAX && RANDO_SAVE_CHECKS[rc].price > 0) ? 1 : 0;
}

/** MM's own frozen Shuffle Child's Wallet in the live save, for the world row. */
extern "C" int MM_CwgTest_OptionFrozen(void) {
    return RANDO_SAVE_OPTIONS[RO_SHUFFLE_CHILD_WALLET] != RO_GENERIC_NO ? 1 : 0;
}

/** #1900: MM's Start With Child's Wallet key (the StaticData row's cvar), so the world
 *  rows never spell a key literal. */
extern "C" const char* MM_CwgTest_StartOptionKey(void) {
    return Rando::StaticData::Options[RO_STARTING_CHILD_WALLET].cvar;
}

/** #1900: MM's own frozen Start With Child's Wallet in the live save, for the world rows. */
extern "C" int MM_CwgTest_StartOptionFrozen(void) {
    return RANDO_SAVE_OPTIONS[RO_STARTING_CHILD_WALLET] != RO_GENERIC_NO ? 1 : 0;
}

extern "C" int MM_ChildWalletLogic_RunHeadless(void) {
    printf("[TEST] mm-child-wallet-logic: every MM logic row that spends rupees outside CAN_AFFORD needs Majora's "
           "Mask's own Child's Wallet under its Shuffle Child's Wallet (#1702 C3)\n");
    sCwgLogicFailures = 0;
    MM_Rando_InitCore();
    if (Rando::Logic::Regions.empty()) {
        printf("[TEST] FAIL: Rando::Logic::Regions is empty after MM_Rando_InitCore, so every leg would be vacuous\n");
        return 1;
    }
    if (gRegEditor == NULL) {
        static RegEditor sCwgRegEditor = {};
        gRegEditor = &sCwgRegEditor;
    }
    auto saved = std::make_unique<SaveContext>();
    std::memcpy(saved.get(), &gSaveContext, sizeof(SaveContext));
    const uint64_t savedTime = Rando::Logic::gCurrentRegionTime;
    Rando::Logic::gCurrentRegionTime = Rando::Logic::TIME_ALL_SLICES;

    // (g) Each row: closed while gated, open with the Child's Wallet, everything
    // else owned. Catches any one MM_HAS_WALLET prefix dropped (that row opens
    // while gated); the open half tells the prefix from a row closed by some other
    // term, which would make its closed half vacuous.
    int closedGated = 0;
    int openHeld = 0;
    for (const CwgSite& site : kCwgSites) {
        bool found = false;
        CwgAuthorEverything(false);
        const bool gatedOpen = CwgEvaluate(site, &found);
        if (!found) {
            CwgLogicFail("%s: not in its region, so this leg probes nothing", site.name);
            continue;
        }
        CwgAuthorEverything(true);
        const bool heldOpen = CwgEvaluate(site, &found);
        printf("[TEST]   %s: gated %s, with the Child's Wallet %s\n", site.name, gatedOpen ? "OPEN" : "closed",
               heldOpen ? "open" : "CLOSED");
        if (gatedOpen) {
            CwgLogicFail("%s opens while Majora's Mask holds no wallet: its MM_HAS_WALLET term is missing", site.name);
        } else {
            closedGated++;
        }
        if (!heldOpen) {
            CwgLogicFail("%s stays closed with the Child's Wallet and everything else owned: the leg cannot tell "
                         "the wallet term from another",
                         site.name);
        } else {
            openHeld++;
        }
    }
    const int siteCount = (int)(sizeof(kCwgSites) / sizeof(kCwgSites[0]));
    printf("[TEST] (g) %d of %d rows closed without a wallet, %d open with it\n", closedGated, siteCount, openHeld);

    // (f) The boat's other way, the swamp pictograph, needs no wallet (OoTMM
    // southern_swamp.yml:235 gates only the Koume branch). Catches the prefix put
    // on the whole expression.
    {
        CwgAuthorEverything(false);
        RANDO_EVENTS[RE_SAVED_KOUME] = 0;
        RANDO_EVENTS[RE_ACCESS_PICTOGRAPH_SWAMP_GENERIC] = 1;
        bool found = false;
        const bool boat = CwgEvaluate(kCwgSites[siteCount - 1], &found);
        if (!found || !boat) {
            CwgLogicFail("the boat ride through the swamp pictograph needs a wallet (found %d, open %d)", found ? 1 : 0,
                         boat ? 1 : 0);
        }
    }

    Rando::Logic::gCurrentRegionTime = savedTime;
    std::memcpy(&gSaveContext, saved.get(), sizeof(SaveContext));
    printf("[TEST] %s: mm-child-wallet-logic (%d failure(s))\n", sCwgLogicFailures == 0 ? "PASS" : "FAIL",
           sCwgLogicFailures);
    return sCwgLogicFailures;
}

#endif // RSBS_SINGLE_EXECUTABLE
