/**
 * @file mm_tycoon_wallet_test.cpp
 * MM's half of the #1702 C4 lock: Majora's Mask's own Tycoon's Wallet.
 *
 * THE HELPERS (MM_TywTest_*) the redship row `mm-tycoon-wallet`
 * (src/common/tests/test_tycoon_wallet_mm.c) drives MM's REAL obtainability and
 * conversion (Rando::IsItemObtainable, Rando::ConvertItem), give (Rando::GiveItem,
 * MM_Combo_GiveTycoonWallet), removal (Rando::RemoveItem), CAN_AFFORD and the
 * world predicate (Rando::Foreign::IncludeTycoonWalletForWorld) through. They only
 * name MM's ids and put MM's live save in a known state; every decision is the
 * production code's. Nothing here reads a CVar, OTRGlobals or MM_gPlayState: the
 * Tycoon's give and removal touch gSaveContext only.
 *
 * The rando row `mm-tycoon-wallet-world` (MMTycoonWalletWorld_Run) only names the
 * option's key and reads the frozen option back (MM_TywTest_OptionKey,
 * MM_TywTest_OptionFrozen); the creation is the real one.
 */
#ifdef RSBS_SINGLE_EXECUTABLE

#include "global.h"

#include <cstdint>
#include <cstring>

#include "Rando/Rando.h"
#include "Rando/Types.h"
#include "Rando/Foreign.h"
#include "Rando/Logic/Logic.h"
#include "Rando/StaticData/StaticData.h"
#include "Rando/WalletChuGate.h"

extern "C" {
#include "variables.h"
}

namespace {

/** The check CAN_AFFORD is asked about (any shop row: only its price is read). */
constexpr RandoCheckId kTywPricedCheck = RC_TRADING_POST_SHOP_ITEM_01;

} // namespace

/** MM's live save as a fresh randomizer file: every slot empty, human, the 0xFF
 *  session fileNum, GAMEMODE_NORMAL when @p live else GAMEMODE_FILE_SELECT, a
 *  randomizer save, MM's own Tycoon's Wallet option @p tycoon, its own Shuffle
 *  Child's Wallet @p childOption (C3's gate), Vanilla logic when @p vanillaLogic
 *  else Glitchless. The wallet starts at tier 0 with no rupees. */
extern "C" void MM_TywTest_ArmLive(int tycoon, int childOption, int vanillaLogic, int live) {
    std::memset(&gSaveContext, 0, sizeof(SaveContext));
    std::memset(gSaveContext.save.saveInfo.inventory.items, ITEM_NONE,
                sizeof(gSaveContext.save.saveInfo.inventory.items));
    gSaveContext.fileNum = 0xFF;
    gSaveContext.gameMode = live != 0 ? GAMEMODE_NORMAL : GAMEMODE_FILE_SELECT;
    gSaveContext.save.playerForm = PLAYER_FORM_HUMAN;
    gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
    RANDO_SAVE_OPTIONS[RO_SHUFFLE_TYCOON_WALLET] = tycoon != 0 ? RO_GENERIC_YES : RO_GENERIC_NO;
    RANDO_SAVE_OPTIONS[RO_SHUFFLE_CHILD_WALLET] = childOption != 0 ? RO_GENERIC_YES : RO_GENERIC_NO;
    RANDO_SAVE_OPTIONS[RO_LOGIC] = vanillaLogic != 0 ? RO_LOGIC_VANILLA : RO_LOGIC_GLITCHLESS;
}

/** Clears the options this row sets (the live save is the caller's to reset). */
extern "C" void MM_TywTest_Disarm(void) {
    RANDO_SAVE_OPTIONS[RO_SHUFFLE_TYCOON_WALLET] = RO_GENERIC_NO;
    RANDO_SAVE_OPTIONS[RO_SHUFFLE_CHILD_WALLET] = RO_GENERIC_NO;
    RANDO_SAVE_OPTIONS[RO_LOGIC] = RO_LOGIC_GLITCHLESS;
    std::memset(&gSaveContext, 0, sizeof(SaveContext));
}

/** MM's wallet tier, rupees and pending accumulator. */
extern "C" void MM_TywTest_SetWallet(int tier, int rupees, int accumulator) {
    MM_Inventory_ChangeUpgrade(UPG_WALLET, (u32)tier);
    gSaveContext.save.saveInfo.playerData.rupees = (s16)rupees;
    gSaveContext.rupeeAccumulator = (s16)accumulator;
}

extern "C" int MM_TywTest_Tier(void) {
    return (int)CUR_UPG_VALUE(UPG_WALLET);
}

extern "C" int MM_TywTest_Capacity(void) {
    return (int)CUR_CAPACITY(UPG_WALLET);
}

extern "C" int MM_TywTest_Accumulator(void) {
    return (int)gSaveContext.rupeeAccumulator;
}

/** MM's RI ids by index: 0 RI_WALLET_TYCOON, 1 RI_PROGRESSIVE_WALLET, 2 RI_WALLET_GIANT;
 *  -1 past them. */
extern "C" int MM_TywTest_Id(int which) {
    static const int kIds[] = { RI_WALLET_TYCOON, RI_PROGRESSIVE_WALLET, RI_WALLET_GIANT };
    return (which >= 0 && which < (int)(sizeof(kIds) / sizeof(kIds[0]))) ? kIds[which] : -1;
}

/** Rando::IsItemObtainable(@p ri), no check. */
extern "C" int MM_TywTest_Obtainable(int ri) {
    return Rando::IsItemObtainable((RandoItemId)ri) ? 1 : 0;
}

/** Rando::ConvertItem(@p ri), no check. Ask it only of an obtainable item (an
 *  unobtainable one draws a junk item). */
extern "C" int MM_TywTest_Convert(int ri) {
    return (int)Rando::ConvertItem((RandoItemId)ri);
}

/** MM's REAL rando give, Rando::GiveItem(@p ri). */
extern "C" void MM_TywTest_GiveRando(int ri) {
    Rando::GiveItem((RandoItemId)ri);
}

/** MM's REAL rando removal, Rando::RemoveItem(@p ri). */
extern "C" void MM_TywTest_RemoveRando(int ri) {
    Rando::RemoveItem((RandoItemId)ri);
}

/** CAN_AFFORD over a check priced @p price (the slot's price put back after). */
extern "C" int MM_TywTest_CanAfford(int price) {
    const u16 saved = RANDO_SAVE_CHECKS[kTywPricedCheck].price;
    RANDO_SAVE_CHECKS[kTywPricedCheck].price = (u16)price;
    const bool afford = CAN_AFFORD(kTywPricedCheck);
    RANDO_SAVE_CHECKS[kTywPricedCheck].price = saved;
    return afford ? 1 : 0;
}

/** Rando::Foreign::IncludeTycoonWalletForWorld over an options array holding
 *  @p option and Vanilla logic when @p vanillaLogic (else Glitchless); @p useNull
 *  asks it of a null array. */
extern "C" int MM_TywTest_IncludeFor(int option, int vanillaLogic, int useNull) {
    static uint32_t options[RO_MAX];
    std::memset(options, 0, sizeof(options));
    options[RO_SHUFFLE_TYCOON_WALLET] = option != 0 ? RO_GENERIC_YES : RO_GENERIC_NO;
    options[RO_LOGIC] = vanillaLogic != 0 ? RO_LOGIC_VANILLA : RO_LOGIC_GLITCHLESS;
    return Rando::Foreign::IncludeTycoonWalletForWorld(useNull != 0 ? nullptr : options) ? 1 : 0;
}

/** The option's gRando.Options key, for the world row (mm-tycoon-wallet-world). */
extern "C" const char* MM_TywTest_OptionKey(void) {
    return Rando::StaticData::Options[RO_SHUFFLE_TYCOON_WALLET].cvar;
}

/** #1938: MM's Plentiful option's key, for shared-wallet-tycoon-plentiful-world. */
extern "C" const char* MM_TywTest_PlentifulKey(void) {
    return Rando::StaticData::Options[RO_PLENTIFUL_ITEMS].cvar;
}

/** 1 when MM's live save froze its own Tycoon's Wallet on (the half just made). */
extern "C" int MM_TywTest_OptionFrozen(void) {
    return RANDO_SAVE_OPTIONS[RO_SHUFFLE_TYCOON_WALLET] != RO_GENERIC_NO ? 1 : 0;
}

#endif // RSBS_SINGLE_EXECUTABLE
