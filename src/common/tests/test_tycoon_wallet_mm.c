/**
 * @file test_tycoon_wallet_mm.c
 * @brief Lock for #1702 stage C4: Majora's Mask's own Tycoon's Wallet, a shared
 *        tier. With MM's option on (RO_SHUFFLE_TYCOON_WALLET, off by default, no
 *        effect under Vanilla logic) MM's pool holds one more Progressive Wallet,
 *        whose third step is RI_WALLET_TYCOON: the wallet tier 3, 999 Rupees, the
 *        same shared tier OoT's own Tycoon's Wallet raises. With it off every
 *        answer is 2Ship's.
 *
 * One CTest row, mm-tycoon-wallet (MMTycoonWallet, redship tier, ROM-free,
 * generates nothing): MM's REAL obtainability, conversion, give, removal,
 * CAN_AFFORD, world predicate and fill classification, through helpers that only
 * set MM's live save up and read it back (games/mm/2s2h/mm_tycoon_wallet_test.cpp),
 * plus the compose guard (Combo_KeepWalletTierFor) and the source anchors for the
 * call sites the ROM-free legs cannot reach. No CVar, no OTRGlobals, no PlayState.
 * The trim itself (KEEP_WALLET_TIER) is SharedQuantityPolicy's T1-T4; the price
 * range is MMShopPrices'.
 *
 *   (a) obtainability: with the option off a Progressive Wallet at tier 2 is
 *       refused (2Ship's), with it on it is offered at tier 2 and refused at 3;
 *       RI_WALLET_TYCOON is obtainable below tier 3 only;
 *   (b) the third Progressive Wallet converts to RI_WALLET_TYCOON;
 *   (c) the give: tier 3, capacity 999, a solo file fills to 999;
 *   (d) a gated give (C3's option on, no Child's Wallet yet) steps the tier and
 *       fills nothing;
 *   (e) a paired give with the Fill Wallets rule off fills nothing, with it on fills;
 *   (f) CAN_AFFORD: 600 needs tier 3;
 *   (g) the removal steps the wallet back to the Giant's;
 *   (h) the fill classification: RI_WALLET_TYCOON is the shared wallet tier;
 *   (i) the world predicate: off, Vanilla logic and a null array say no;
 *       MM_ComboLogic_IncludesTycoonWallet reads the live save's options;
 *   (k) the compose guard (#1932): kept whole when the two games' top tiers
 *       differ or OoT's infinite wallet is in play;
 *   (j) the source anchors, searched inside the function each names.
 *
 * And the rando row mm-tycoon-wallet-world (MMTycoonWalletWorld_Run, one paired
 * generation, shared-lens-bag's bring-up): with MM's option on (OoT's own Tycoon
 * off, so the compose guard keeps the wallet family whole) the pair is created,
 * the single-bag fill proves the goal, MM's half froze the option, and all three
 * of MM's Progressive Wallets are placed, never RI_WALLET_TYCOON itself.
 *
 * #1932: the rando row oot-tycoon-start-wallet-world (OoTTycoonStartWalletWorld_Run):
 * OoT's Tycoon's Wallet on with a starting Giant's Wallet, MM's off. The pools are
 * 1 / 2, equal ceilings, which the old guard trimmed to 2 and credited, so OoT's
 * logic counted an MM copy as its Tycoon's Wallet. Now the tops differ (3 / 2):
 * every copy is placed and none is credited.
 * #1938: the rando row shared-wallet-tycoon-plentiful-world
 * (SharedWalletTycoonPlentifulWorld_Run): the Shared Child's Wallet rule, both
 * Tycoon's Wallets and both Plentiful pools: 4 / 4 required copies trimmed to 4,
 * the spares to max(1, 4) = 4, every one credited: 8 placed.
 *
 * Linkage note: #included into test_runner.cpp at FILE SCOPE (compiled as C++),
 * after test_child_wallet_gate_mm.c; every symbol under test is C-linkage and every
 * file-local name carries the Tywd prefix.
 */

#include "../combo_logic.h"
#include "../combo_settings_view.h"
#include "../combo_single_bag.h"
#include "../context.h"
#include "../foreign_items.h"
#include "../shared_items.h"
#include "../shared_resources.h"
#include "../test_runner.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

#ifdef __cplusplus
extern "C" {
#endif
// games/mm/2s2h/Rando/WalletChuGate.h (defined in GameExports_SingleExe.cpp),
// restated because this TU includes no game header.
int MM_Combo_WalletGated(void);
// games/mm/2s2h/Rando/ComboLogicEngineSingleExe.cpp
int MM_ComboLogic_ClassifyItem(uint16_t id, ComboItemClassRow* out);
// games/mm/2s2h/mm_tycoon_wallet_test.cpp
void MM_TywTest_ArmLive(int tycoon, int childOption, int vanillaLogic, int live);
void MM_TywTest_Disarm(void);
void MM_TywTest_SetWallet(int tier, int rupees, int accumulator);
int MM_TywTest_Tier(void);
int MM_TywTest_Capacity(void);
int MM_TywTest_Accumulator(void);
int MM_TywTest_Id(int which);
int MM_TywTest_Obtainable(int ri);
int MM_TywTest_Convert(int ri);
void MM_TywTest_GiveRando(int ri);
void MM_TywTest_RemoveRando(int ri);
int MM_TywTest_CanAfford(int price);
int MM_TywTest_IncludeFor(int option, int vanillaLogic, int useNull);
const char* MM_TywTest_OptionKey(void);
int MM_TywTest_OptionFrozen(void);
const char* MM_TywTest_PlentifulKey(void);
// games/oot/soh/oot_settings_fold_test.cpp (#1932): OoT's wallet-family CVars and
// what the last generation made of OoT's Child's Wallet options.
const char* OoT_Rando_TestStartingWalletCVar(void);
const char* OoT_Rando_TestWalletOptionCVar(int which);
int OoT_Rando_TestGeneratedChildWalletOptions(int* startingWallet);
// The paired creation (test_runner.cpp, the games' headless seams).
int Rando_HeadlessSeedTest(const char* seedStr);
int MM_Rando_HeadlessPairedHalf(void);
int OoT_Creation_FinishPairedHalf(int writeSpoiler);
#ifdef __cplusplus
}
#endif

static int sTywdFailures;

#define TYWD_CHECK(cond, ...)                         \
    do {                                              \
        if (!(cond)) {                                \
            printf("[TEST] FAIL: ");                  \
            printf(__VA_ARGS__);                      \
            printf(" (%s:%d)\n", __FILE__, __LINE__); \
            sTywdFailures++;                          \
        }                                             \
    } while (0)

namespace {

/** Freeze a paired world the way the creation does, directly (no Generate), with
 *  the Fill Wallets rule @p fillRule; watermarks dropped. */
void TywdFreeze(bool fillRule) {
    ComboContext_Init();
    Combo_ResetSharedResourceWatermarks();
    gComboCtx.sourceIsRando = true;
    gComboCtx.sharedRandoSeed = 0x1702C4A1u;
    gComboCtx.sharedRandoSettingsHash = 0x1702C4A5u;
    gComboCtx.mmProfileDigest = 0x1702C4D1u;
    ComboSettingsRecord rec;
    Combo_ComboSettingsDefaults(&rec);
    Combo_FreezeComboSettingsEx2(&rec, NULL, 0u);
    Combo_FreezeFillWalletsAtCreation(fillRule);
}

/** Nothing frozen: a solo file's world. */
void TywdUnfrozen() {
    ComboContext_Init();
    Combo_ResetSharedResourceWatermarks();
}

/** The text of @p rel under the checkout, or "" when it cannot be read. */
std::string TywdReadSource(const char* rel) {
#ifdef RSBS_SOURCE_DIR
    std::ifstream in(std::string(RSBS_SOURCE_DIR) + "/" + rel, std::ios::binary);
    if (!in.good()) {
        return std::string();
    }
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
#else
    (void)rel;
    return std::string();
#endif
}

/** The body of the function whose definition starts with @p signature: from the
 *  signature to the first closing brace in column 0 after it; "" when absent. */
std::string TywdBody(const std::string& text, const char* signature) {
    const size_t at = text.find(signature);
    if (at == std::string::npos) {
        return std::string();
    }
    size_t end = text.find("\n}", at);
    if (end == std::string::npos) {
        end = text.size();
    }
    return text.substr(at, end - at);
}

/** Does @p first occur in @p body, and @p then after it (when @p then is given)? */
bool TywdBefore(const std::string& body, const char* first, const char* then) {
    const size_t a = body.find(first);
    if (a == std::string::npos) {
        return false;
    }
    return then == nullptr || body.find(then, a) != std::string::npos;
}

} // namespace

TestResult MMTycoonWallet_Run(void) {
    printf("[TEST] mm-tycoon-wallet: under Majora's Mask's own Tycoon's Wallet its third Progressive Wallet is the "
           "Tycoon's (tier 3, 999 Rupees, the shared tier); with the option off every answer is 2Ship's (#1702 C4)\n");
    sTywdFailures = 0;
    if (MM_TywTest_Id(0) < 0) {
        printf("[TEST] FAIL: mm-tycoon-wallet needs the single-exe MM seams\n");
        return TEST_FAIL;
    }
    const GameId priorGame = Context_GetCurrentGame();
    const int kTycoon = MM_TywTest_Id(0);
    const int kProgressive = MM_TywTest_Id(1);

    // ---- (a) Obtainability ---------------------------------------------------------------
    // Catches: the progressive refusal not reading the option (off offers a fourth wallet,
    // or on refuses the third), the refusal not counting 3 under the option (a fourth
    // step offered at tier 3), and RI_WALLET_TYCOON's own case dropped or inverted.
    {
        TywdUnfrozen();
        MM_TywTest_ArmLive(0, 0, 0, 1);
        MM_TywTest_SetWallet(2, 0, 0);
        const int offAt2 = MM_TywTest_Obtainable(kProgressive);
        MM_TywTest_ArmLive(1, 0, 0, 1);
        MM_TywTest_SetWallet(1, 0, 0);
        const int onAt1 = MM_TywTest_Obtainable(kProgressive);
        MM_TywTest_SetWallet(2, 0, 0);
        const int onAt2 = MM_TywTest_Obtainable(kProgressive);
        const int tycoonAt2 = MM_TywTest_Obtainable(kTycoon);
        MM_TywTest_SetWallet(3, 0, 0);
        const int onAt3 = MM_TywTest_Obtainable(kProgressive);
        const int tycoonAt3 = MM_TywTest_Obtainable(kTycoon);
        MM_TywTest_ArmLive(1, 0, 1, 1);
        MM_TywTest_SetWallet(2, 0, 0);
        const int vanillaAt2 = MM_TywTest_Obtainable(kProgressive);
        printf("[TEST] (a) Progressive Wallet obtainable: off at 2 %d; on at 1/2/3 %d %d %d; Vanilla at 2 %d (want 0 "
               "1 1 0 0); Tycoon's at 2/3 %d %d (want 1 0)\n",
               offAt2, onAt1, onAt2, onAt3, vanillaAt2, tycoonAt2, tycoonAt3);
        TYWD_CHECK(offAt2 == 0 && vanillaAt2 == 0,
                   "(a) with the option off (or Vanilla logic) a third Progressive Wallet is obtainable (%d, %d)",
                   offAt2, vanillaAt2);
        TYWD_CHECK(onAt1 == 1 && onAt2 == 1 && onAt3 == 0,
                   "(a) with the option on the Progressive Wallet reads %d %d %d at tiers 1/2/3; want 1 1 0", onAt1,
                   onAt2, onAt3);
        TYWD_CHECK(tycoonAt2 == 1 && tycoonAt3 == 0, "(a) RI_WALLET_TYCOON obtainable %d at 2, %d at 3; want 1 0",
                   tycoonAt2, tycoonAt3);
    }

    // ---- (b) + (c) Conversion and the solo give -----------------------------------------------
    // (b) catches the third step missing from ConvertItem (junk or the Giant's again).
    // (c) catches the give not stepping the tier (2), the capacity row not 999 (MM's
    // fourth wallet capacity), and the solo fill dropped (2Ship's wallets fill).
    {
        TywdUnfrozen();
        Context_SetCurrentGame(GAME_MM);
        MM_TywTest_ArmLive(1, 0, 0, 1);
        MM_TywTest_SetWallet(2, 100, 0);
        const int converted = MM_TywTest_Convert(kProgressive);
        MM_TywTest_GiveRando(kProgressive);
        const int tier = MM_TywTest_Tier();
        const int cap = MM_TywTest_Capacity();
        const int acc = MM_TywTest_Accumulator();
        printf("[TEST] (b)(c) third Progressive Wallet converts to %d (Tycoon's %d); solo give: tier %d, capacity %d, "
               "accumulator %d (want 3 999 899)\n",
               converted, kTycoon, tier, cap, acc);
        TYWD_CHECK(converted == kTycoon, "(b) the third Progressive Wallet converts to %d; want RI_WALLET_TYCOON (%d)",
                   converted, kTycoon);
        TYWD_CHECK(tier == 3 && cap == 999, "(c) the Tycoon's give left tier %d capacity %d; want 3 and 999", tier,
                   cap);
        TYWD_CHECK(acc == 899, "(c) the solo Tycoon's give filled %d; want 899 (999 - 100)", acc);
    }

    // ---- (d) The gated give ---------------------------------------------------------------
    // Catches the gate check dropped from MM_Combo_GiveTycoonWallet (a fill while MM holds
    // no wallet would mint rupees into a wallet the counter hides).
    {
        TywdUnfrozen();
        Context_SetCurrentGame(GAME_MM);
        MM_TywTest_ArmLive(1, 1, 0, 1);
        MM_TywTest_SetWallet(2, 0, 0);
        const int gated = MM_Combo_WalletGated();
        MM_TywTest_GiveRando(kTycoon);
        printf("[TEST] (d) gated %d: give leaves tier %d accumulator %d (want 1: 3 0)\n", gated, MM_TywTest_Tier(),
               MM_TywTest_Accumulator());
        TYWD_CHECK(gated == 1 && MM_TywTest_Tier() == 3 && MM_TywTest_Accumulator() == 0,
                   "(d) a gated Tycoon's give: gated %d, tier %d, accumulator %d; want 1, 3, 0", gated,
                   MM_TywTest_Tier(), MM_TywTest_Accumulator());
    }

    // ---- (e) The paired give --------------------------------------------------------------
    // Catches the Fill Wallets rule ignored (an accumulator with the rule off) and the
    // paired fill dropped altogether (none with the rule on). The give runs during a
    // creation (not live), so no shared settle touches the save.
    for (int fill = 0; fill < 2; fill++) {
        TywdFreeze(fill != 0);
        Context_SetCurrentGame(GAME_MM);
        MM_TywTest_ArmLive(1, 0, 0, 0);
        MM_TywTest_SetWallet(2, 300, 0);
        MM_TywTest_GiveRando(kTycoon);
        const int tier = MM_TywTest_Tier();
        const int acc = MM_TywTest_Accumulator();
        printf("[TEST] (e) paired, Fill Wallets %d: tier %d, accumulator %d (want 3 %d)\n", fill, tier, acc,
               fill != 0 ? 699 : 0);
        TYWD_CHECK(tier == 3 && acc == (fill != 0 ? 699 : 0),
                   "(e) paired Tycoon's give with Fill Wallets %d: tier %d, accumulator %d", fill, tier, acc);
    }

    // ---- (f) CAN_AFFORD ---------------------------------------------------------------------
    // Catches the tier-3 term dropped from CAN_AFFORD (a 600-Rupee price never affordable:
    // the 995 range would lock checks) and a term that lets the Giant's afford it.
    {
        TywdUnfrozen();
        MM_TywTest_ArmLive(1, 0, 0, 1);
        MM_TywTest_SetWallet(2, 0, 0);
        const int giant500 = MM_TywTest_CanAfford(500);
        const int giant600 = MM_TywTest_CanAfford(600);
        MM_TywTest_SetWallet(3, 0, 0);
        const int tycoon600 = MM_TywTest_CanAfford(600);
        const int tycoon995 = MM_TywTest_CanAfford(995);
        printf("[TEST] (f) CAN_AFFORD Giant's 500/600 %d %d (want 1 0); Tycoon's 600/995 %d %d (want 1 1)\n", giant500,
               giant600, tycoon600, tycoon995);
        TYWD_CHECK(giant500 == 1 && giant600 == 0 && tycoon600 == 1 && tycoon995 == 1,
                   "(f) CAN_AFFORD: Giant's 500/600 %d %d, Tycoon's 600/995 %d %d", giant500, giant600, tycoon600,
                   tycoon995);
    }

    // ---- (g) The removal --------------------------------------------------------------------
    // Catches the progressive removal not stepping back from the Tycoon's (tier 3 kept, or
    // dropped to 1 through the Giant's case).
    {
        TywdUnfrozen();
        MM_TywTest_ArmLive(1, 0, 0, 1);
        MM_TywTest_SetWallet(3, 0, 0);
        MM_TywTest_RemoveRando(kProgressive);
        const int afterProgressive = MM_TywTest_Tier();
        MM_TywTest_SetWallet(3, 0, 0);
        MM_TywTest_RemoveRando(kTycoon);
        const int afterTycoon = MM_TywTest_Tier();
        printf("[TEST] (g) removal from tier 3: Progressive %d, Tycoon's %d (want 2 2)\n", afterProgressive,
               afterTycoon);
        TYWD_CHECK(afterProgressive == 2 && afterTycoon == 2,
                   "(g) removing a wallet at tier 3 left %d (Progressive) and %d (Tycoon's); want 2 and 2",
                   afterProgressive, afterTycoon);
    }

    // ---- (h) The fill classification ------------------------------------------------------
    // Catches RI_WALLET_TYCOON missing from MMFillClassSharedKind (no shared kind: the
    // pickup would not cross the tier, and the trim would not see it).
    {
        ComboItemClassRow row;
        memset(&row, 0, sizeof(row));
        const int known = MM_ComboLogic_ClassifyItem((uint16_t)kTycoon, &row);
        printf("[TEST] (h) RI_WALLET_TYCOON classified %d, shared kind %u (want 1, %u)\n", known,
               (unsigned)row.sharedKind, (unsigned)RSBS_SHARED_RES_WALLET_TIER);
        TYWD_CHECK(known == 1 && row.sharedKind == (uint8_t)RSBS_SHARED_RES_WALLET_TIER,
                   "(h) RI_WALLET_TYCOON is not the shared wallet tier (classified %d, kind %u)", known,
                   (unsigned)row.sharedKind);
    }

    // ---- (i) The world predicate ------------------------------------------------------------
    // Catches the Vanilla-logic exception dropped (Vanilla pools a wallet its logic never
    // reads), the option term inverted, a null array dereferenced, and the live-save
    // bridge reading anything but the save's options.
    {
        const int on = MM_TywTest_IncludeFor(1, 0, 0);
        const int off = MM_TywTest_IncludeFor(0, 0, 0);
        const int vanilla = MM_TywTest_IncludeFor(1, 1, 0);
        const int nullArr = MM_TywTest_IncludeFor(1, 0, 1);
        MM_TywTest_ArmLive(1, 0, 0, 0);
        const int bridgeOn = MM_ComboLogic_IncludesTycoonWallet();
        MM_TywTest_ArmLive(0, 0, 0, 0);
        const int bridgeOff = MM_ComboLogic_IncludesTycoonWallet();
        printf("[TEST] (i) IncludeTycoonWalletForWorld on %d off %d Vanilla %d null %d (want 1 0 0 0); bridge on %d "
               "off %d (want 1 0)\n",
               on, off, vanilla, nullArr, bridgeOn, bridgeOff);
        TYWD_CHECK(on == 1 && off == 0 && vanilla == 0 && nullArr == 0,
                   "(i) IncludeTycoonWalletForWorld: on %d, off %d, Vanilla %d, null %d", on, off, vanilla, nullArr);
        TYWD_CHECK(bridgeOn == 1 && bridgeOff == 0, "(i) MM_ComboLogic_IncludesTycoonWallet: on %d, off %d", bridgeOn,
                   bridgeOff);
    }

    // ---- (k) The compose guard (#1932) ---------------------------------------------------------
    // Catches the guard keeping the family whole with equal tops and no infinite wallet
    // (a default world would move: 2 / 2, and both Tycoons: 3 / 3), and not keeping it
    // when the tops differ either way (OoT 3 / MM 2 is #1932: a credited MM copy counted
    // as OoT's Tycoon's Wallet; OoT 2 / MM 3 is C4's case) or when OoT's infinite wallet
    // is in play (the trim could drop the OoT copy that becomes it).
    {
        const bool eq2 = Combo_KeepWalletTierFor(2u, 2u, false);
        const bool eq3 = Combo_KeepWalletTierFor(3u, 3u, false);
        const bool ootOnly = Combo_KeepWalletTierFor(3u, 2u, false);
        const bool mmOnly = Combo_KeepWalletTierFor(2u, 3u, false);
        const bool inf2 = Combo_KeepWalletTierFor(2u, 2u, true);
        const bool inf3 = Combo_KeepWalletTierFor(3u, 3u, true);
        printf("[TEST] (k) keep the wallet tier whole: tops 2/2 %d, 3/3 %d, OoT 3 / MM 2 %d, OoT 2 / MM 3 %d; with "
               "OoT's infinite wallet 2/2 %d, 3/3 %d (want 0 0 1 1 1 1)\n",
               eq2 ? 1 : 0, eq3 ? 1 : 0, ootOnly ? 1 : 0, mmOnly ? 1 : 0, inf2 ? 1 : 0, inf3 ? 1 : 0);
        TYWD_CHECK(!eq2 && !eq3, "(k) equal tops without the infinite wallet keep the family whole (%d %d)",
                   eq2 ? 1 : 0, eq3 ? 1 : 0);
        TYWD_CHECK(ootOnly && mmOnly, "(k) unequal tops trim and credit the family (OoT 3 / MM 2 %d, OoT 2 / MM 3 %d)",
                   ootOnly ? 1 : 0, mmOnly ? 1 : 0);
        TYWD_CHECK(inf2 && inf3, "(k) OoT's infinite wallet does not keep the family whole (%d %d)", inf2 ? 1 : 0,
                   inf3 ? 1 : 0);
    }

    // ---- (j) The source anchors -----------------------------------------------------------
    // Each call site the ROM-free legs cannot reach, searched inside its own function.
    {
        const std::string bag = TywdReadSource("src/common/combo_single_bag.c");
        const std::string logic = TywdReadSource("src/common/combo_logic.c");
        const std::string pools = TywdReadSource("games/mm/2s2h/Rando/Logic/GeneratePools.cpp");
        const std::string prices = TywdReadSource("games/mm/2s2h/Rando/Logic/ShopPrices.cpp");
        const std::string soh = TywdReadSource("games/oot/soh/Enhancements/randomizer/randomizer.cpp");
        const std::string give = TywdReadSource("games/oot/soh/Enhancements/randomizer/ForeignItemsSingleExe.cpp");
        const std::string ootExports = TywdReadSource("games/oot/soh/GameExports_SingleExe.cpp");
        TYWD_CHECK(!bag.empty() && !logic.empty() && !pools.empty() && !prices.empty() && !soh.empty() &&
                       !give.empty() && !ootExports.empty(),
                   "the checkout's sources could not be read (RSBS_SOURCE_DIR)");
        // #1932: the guard's three inputs, the tops and OoT's infinite wallet.
        TYWD_CHECK(TywdBefore(TywdBody(bag, "int Combo_SingleBag_Run("),
                              "Combo_KeepWalletTierFor(OoT_ComboLogic_WalletTopTier(), "
                              "MM_ComboLogic_IncludesTycoonWallet() != 0 ? 3u : 2u,",
                              "OoT_ComboLogic_WalletInfiniteForm() != 0)") &&
                       TywdBefore(TywdBody(bag, "int Combo_SingleBag_Run("), "OoT_ComboLogic_WalletInfiniteForm()",
                                  "RSBS_COMBO_QUANTITY_KEEP_WALLET_TIER"),
                   "Combo_SingleBag_Run does not set KEEP_WALLET_TIER from the compose guard's tops");
        // #1933: OoT's redemption of a crossed wallet asks OoT's obtainability after
        // the context check and before the give resolves the item (a Giant's give at a
        // shared tier 3 would lower it), and the TU sees randomizer.h for it.
        TYWD_CHECK(TywdBefore(TywdBody(give, "extern \"C\" int OoT_ForeignItem_Give("),
                              "Rando::Context::GetInstance()->GetLogic() == nullptr",
                              "GetItemObtainabilityFromRandomizerGet(RG_PROGRESSIVE_WALLET)") &&
                       TywdBefore(TywdBody(give, "extern \"C\" int OoT_ForeignItem_Give("),
                                  "GetItemObtainabilityFromRandomizerGet(RG_PROGRESSIVE_WALLET)",
                                  "GetGIEntry_Copy()") &&
                       give.find("#include \"soh/Enhancements/randomizer/randomizer.h\"") != std::string::npos,
                   "OoT_ForeignItem_Give does not refuse a crossed wallet OoT can no longer use");
        // #1936: SoH's own item tracker window shows 999 while the pair's top is the
        // Tycoon's (either game's), not only under OoT's own option (no ROM-free leg
        // can draw that window).
        const std::string sohTracker =
            TywdReadSource("games/oot/soh/Enhancements/randomizer/randomizer_item_tracker.cpp");
        TYWD_CHECK(TywdBefore(TywdBody(sohTracker, "ItemTrackerNumbers GetItemCurrentAndMax("),
                              "Combo_WalletPairTopTier() >= 3", ": 500;"),
                   "SoH's item tracker window does not read the pair's top wallet tier");
        // #1933: OoT's step reads its own top from the live seed settings through the
        // context, never gRandomizer (an incomplete type in that TU).
        const std::string stepBody = TywdBody(ootExports, "static int OoT_StepSharedTierAtPickup(");
        TYWD_CHECK(TywdBefore(stepBody, "GetOption(RSK_INCLUDE_TYCOON_WALLET)",
                              "Combo_SharedPickupStepAdmittedLive(*item, kind, ootLiveWalletTop)") &&
                       stepBody.find("gRandomizer->") == std::string::npos,
                   "OoT_StepSharedTierAtPickup does not admit a wallet step by OoT's live top");
        TYWD_CHECK(TywdBefore(TywdBody(logic, "static void ComboTrimSharedQuantities("),
                              "(req->quantityFlags & RSBS_COMBO_QUANTITY_KEEP_WALLET_TIER) != 0u", "continue;"),
                   "ComboTrimSharedQuantities does not keep the wallet tier whole under KEEP_WALLET_TIER");
        // The push must follow the predicate directly (its own if block), inside
        // GeneratePools.
        const std::string poolsBody = TywdBody(pools, "void GeneratePools(");
        const size_t poolsPred =
            poolsBody.find("if (Rando::Foreign::IncludeTycoonWalletForWorld(saveInfo.randoSaveOptions))");
        const size_t poolsPush = poolsPred == std::string::npos
                                     ? std::string::npos
                                     : poolsBody.find("itemPool.push_back(RI_PROGRESSIVE_WALLET);", poolsPred);
        TYWD_CHECK(poolsPush != std::string::npos && poolsPush - poolsPred < 120,
                   "GeneratePools does not pool the extra Progressive Wallet under its predicate");
        TYWD_CHECK(TywdBefore(TywdBody(prices, "void Assign("),
                              "Rando::Foreign::IncludeTycoonWalletForWorld(saveInfo.randoSaveOptions)",
                              "PriceForMode(mode, slot.vanillaPrice, tycoonWallet)"),
                   "ShopPrices::Assign does not draw from the Tycoon's range under the option");
        TYWD_CHECK(TywdBefore(TywdBody(soh, "ItemObtainability Randomizer::GetItemObtainabilityFromRandomizerGet("),
                              "CUR_UPG_VALUE(UPG_WALLET) >= 3 && infiniteUpgrades != RO_INF_UPGRADES_OFF &&",
                              "return CUR_UPG_VALUE(UPG_WALLET) < numWallets ? CAN_OBTAIN : CANT_OBTAIN_ALREADY_HAVE;"),
                   "OoT's Progressive Wallet obtainability does not offer its infinite wallet above a shared tier 3");
        // Review finding 1: with split Child's Wallets MM can raise the shared tier
        // to numWallets before OoT finds its own Child's Wallet; the copy must stay
        // obtainable while OoT's possession flag is clear.
        TYWD_CHECK(TywdBefore(TywdBody(soh, "ItemObtainability Randomizer::GetItemObtainabilityFromRandomizerGet("),
                              "GetRandoSettingValue(RSK_SHUFFLE_CHILD_WALLET) && "
                              "!Flags_GetRandomizerInf(RAND_INF_HAS_WALLET)",
                              "return CUR_UPG_VALUE(UPG_WALLET) < numWallets ? CAN_OBTAIN : CANT_OBTAIN_ALREADY_HAVE;"),
                   "OoT's Progressive Wallet is refused at a shared tier MM raised before OoT's own Child's Wallet");
    }

    MM_TywTest_Disarm();
    ComboContext_Init();
    Combo_ResetSharedResourceWatermarks();
    Context_SetCurrentGame(priorGame);
    printf("[TEST] mm-tycoon-wallet: %s\n", sTywdFailures == 0 ? "PASS" : "FAIL");
    return sTywdFailures == 0 ? TEST_PASS : TEST_FAIL;
}

TestResult MMTycoonWalletWorld_Run(void) {
    printf("[TEST] mm-tycoon-wallet-world: a paired world with Majora's Mask's own Tycoon's Wallet on is created and "
           "beatable, and places all three of MM's Progressive Wallets (#1702 C4)\n");
    sTywdFailures = 0;
    const char* key = MM_TywTest_OptionKey();
    if (key == nullptr || MM_TywTest_Id(0) < 0) {
        printf("[TEST] FAIL: mm-tycoon-wallet-world needs the single-exe MM seams\n");
        return TEST_FAIL;
    }
    const uint16_t kTycoon = (uint16_t)MM_TywTest_Id(0);
    const uint16_t kProgressive = (uint16_t)MM_TywTest_Id(1);
    Combo_SingleBag_Forget(); // no earlier creation is rolled back over this one
    ComboContext_Init();
    CVarSetInteger(key, 1);
    const int gen = Rando_HeadlessSeedTest("RSBS1702C4TYCOON");
    TYWD_CHECK(gen == 0, "the paired OoT generation failed with MM's Tycoon's Wallet on");
    const int mmHalf = gen == 0 ? MM_Rando_HeadlessPairedHalf() : -1;
    TYWD_CHECK(mmHalf == 0, "MM's creation-time half did not produce a rando world");
    if (gen == 0 && mmHalf == 0) {
        // MM's live save is the new half's (read before OoT's tail touches the live buffer).
        const int optionFrozen = MM_TywTest_OptionFrozen();
        const ComboSingleBagReport bag = *Combo_SingleBag_LastReport();
        int wallets = 0;
        int tycoonRows = 0;
        for (GameId host : { GAME_OOT, GAME_MM }) {
            for (int i = 0; i < Combo_Logic_PlacementCount(host); i++) {
                ComboLogicPlacement p;
                if (!Combo_Logic_PlacementAt(host, i, &p) || p.item.originGame != (uint8_t)GAME_MM) {
                    continue;
                }
                wallets += p.item.id == kProgressive ? 1 : 0;
                tycoonRows += p.item.id == kTycoon ? 1 : 0;
            }
        }
        printf("[TEST] mm-tycoon-wallet-world: option frozen %d, goal proven %d; MM's Progressive Wallet placed %d "
               "time(s) (want 3), RI_WALLET_TYCOON placed %d time(s) (want 0)\n",
               optionFrozen, bag.fill.goalProven ? 1 : 0, wallets, tycoonRows);
        // Catches: the world unbeatable with the third wallet (a tier-3 term the
        // solver cannot satisfy), the option not frozen into the half, the pool push
        // dropped or trimmed away (2 wallets), and the Tycoon's id pooled itself.
        TYWD_CHECK(bag.status == RSBS_COMBO_LOGIC_OK && bag.fill.goalProven,
                   "the single-bag fill did not prove the GOAL with MM's Tycoon's Wallet on");
        TYWD_CHECK(optionFrozen == 1, "MM's half froze its Tycoon's Wallet option %d; want 1", optionFrozen);
        TYWD_CHECK(wallets == 3 && tycoonRows == 0,
                   "MM's Progressive Wallet was placed %d time(s) and RI_WALLET_TYCOON %d; want 3 and 0", wallets,
                   tycoonRows);
        TYWD_CHECK(OoT_Creation_FinishPairedHalf(0) >= 0, "OoT's side of the creation tail did not finish the pair");
    }
    CVarClear(key);
    Combo_SingleBag_Forget();
    ComboContext_Init();
    printf("[TEST] mm-tycoon-wallet-world: %s\n", sTywdFailures == 0 ? "PASS" : "FAIL");
    return sTywdFailures == 0 ? TEST_PASS : TEST_FAIL;
}

namespace {

/** #1932: the pair's wallet-tier placements over both hosts, by origin, and how many
 *  carry a shared-quantity credit (p.credit set). */
struct TywdWalletPlacements {
    int oot = 0;
    int mm = 0;
    int credited = 0;
};

TywdWalletPlacements TywdCountWalletPlacements() {
    TywdWalletPlacements w;
    for (GameId host : { GAME_OOT, GAME_MM }) {
        for (int i = 0; i < Combo_Logic_PlacementCount(host); i++) {
            ComboLogicPlacement p;
            if (!Combo_Logic_PlacementAt(host, i, &p) ||
                Combo_ItemClassSharedKind(p.item) != (uint8_t)RSBS_SHARED_RES_WALLET_TIER) {
                continue;
            }
            w.oot += p.item.originGame == (uint8_t)GAME_OOT ? 1 : 0;
            w.mm += p.item.originGame == (uint8_t)GAME_MM ? 1 : 0;
            w.credited += p.credit.originGame != (uint8_t)GAME_NONE ? 1 : 0;
        }
    }
    return w;
}

/** #1932: every key the wallet world rows read, or false (named) when one is missing. */
bool TywdWalletKeysReady(const char* const* keys, int count, const char* row) {
    for (int i = 0; i < count; i++) {
        if (keys[i] == nullptr || keys[i][0] == '\0') {
            printf("[TEST] FAIL: %s needs the single-exe OoT and MM seams (key %d)\n", row, i);
            return false;
        }
    }
    return MM_TywTest_Id(0) >= 0;
}

} // namespace

TestResult OoTTycoonStartWalletWorld_Run(void) {
    printf("[TEST] oot-tycoon-start-wallet-world: with Ocarina of Time's Tycoon's Wallet and a starting Giant's "
           "Wallet (Majora's Mask's Tycoon off) the two games' tops differ, so every wallet copy is placed and none "
           "is credited (#1932)\n");
    sTywdFailures = 0;
    const char* keys[] = { MM_TywTest_OptionKey(), OoT_Rando_TestStartingWalletCVar(),
                           OoT_Rando_TestWalletOptionCVar(0), OoT_Rando_TestWalletOptionCVar(1),
                           OoT_Rando_TestWalletOptionCVar(2) };
    if (!TywdWalletKeysReady(keys, (int)(sizeof(keys) / sizeof(keys[0])), "oot-tycoon-start-wallet-world")) {
        return TEST_FAIL;
    }
    Combo_SingleBag_Forget(); // no earlier creation is rolled back over this one
    ComboContext_Init();
    Combo_ClearPublishedWalletTops();
    CVarClear(keys[0]);         // MM's own Tycoon's Wallet off
    CVarSetInteger(keys[1], 2); // OoT starts with the Giant's Wallet
    CVarSetInteger(keys[2], 1); // OoT's Include Tycoon Wallet on
    CVarClear(keys[3]);         // no Child's Wallet shuffle (it would zero the start)
    CVarClear(keys[4]);         // Infinite Upgrades off
    const int gen = Rando_HeadlessSeedTest("RSBS1932TYCOONSTART");
    TYWD_CHECK(gen == 0, "the paired OoT generation failed with OoT's Tycoon's Wallet and a starting wallet");
    int startingWallet = -1;
    const int ootShuffles = gen == 0 ? OoT_Rando_TestGeneratedChildWalletOptions(&startingWallet) : -1;
    // The creation's publish (playthrough.cpp, MM_Rando_PublishProfileGiveCaps).
    const uint8_t ootTop = Combo_WalletTopTierOf((uint8_t)GAME_OOT);
    const uint8_t mmTop = Combo_WalletTopTierOf((uint8_t)GAME_MM);
    const int mmHalf = gen == 0 ? MM_Rando_HeadlessPairedHalf() : -1;
    TYWD_CHECK(mmHalf == 0, "MM's creation-time half did not produce a rando world");
    if (gen == 0 && mmHalf == 0) {
        const ComboSingleBagReport bag = *Combo_SingleBag_LastReport();
        const TywdWalletPlacements w = TywdCountWalletPlacements();
        printf("[TEST] oot-tycoon-start-wallet-world: OoT shuffles its Child's Wallet %d, starts at %d; tops OoT %u "
               "MM %u; goal proven %d; wallet-tier copies placed OoT %d MM %d, credited %d (expected 0 2; 3 2; 1; "
               "1 2, 0)\n",
               ootShuffles, startingWallet, (unsigned)ootTop, (unsigned)mmTop, bag.fill.goalProven ? 1 : 0, w.oot, w.mm,
               w.credited);
        // Catches: the settings not reaching the generation (no start, or a shuffle
        // that zeroes it), so the row would not test the #1932 class at all.
        TYWD_CHECK(ootShuffles == 0 && startingWallet == 2,
                   "OoT's generation did not keep the starting Giant's Wallet (shuffle %d, start %d)", ootShuffles,
                   startingWallet);
        // Catches the creation's OoT publish dropped (OoT's top read as 2 in Termina:
        // its wallet found there would cross instead of stepping to 3) or MM's top
        // published from the wrong option.
        TYWD_CHECK(ootTop == 3u && mmTop == 2u, "the creation published wallet tops OoT %u MM %u; want 3 and 2",
                   (unsigned)ootTop, (unsigned)mmTop);
        TYWD_CHECK(bag.status == RSBS_COMBO_LOGIC_OK && bag.fill.goalProven,
                   "the single-bag fill did not prove the GOAL with OoT's Tycoon's Wallet and a starting wallet");
        // THE #1932 LOCK. With the old guard (only MM's Tycoon kept the family whole)
        // the 1 / 2 family trimmed to 2 and both kept copies carried a credit, so
        // OoT's logic counted an MM copy as its Tycoon's Wallet. Catches the guard
        // reading anything but the two tops.
        TYWD_CHECK(w.oot == 1 && w.mm == 2 && w.credited == 0,
                   "the pair placed OoT %d and MM %d wallet-tier copies, %d credited; want 1 and 2, none credited",
                   w.oot, w.mm, w.credited);
        TYWD_CHECK(OoT_Creation_FinishPairedHalf(0) >= 0, "OoT's side of the creation tail did not finish the pair");
    }
    for (const char* key : keys) {
        CVarClear(key);
    }
    Combo_ClearPublishedWalletTops();
    Combo_SingleBag_Forget();
    ComboContext_Init();
    printf("[TEST] oot-tycoon-start-wallet-world: %s\n", sTywdFailures == 0 ? "PASS" : "FAIL");
    return sTywdFailures == 0 ? TEST_PASS : TEST_FAIL;
}

TestResult SharedWalletTycoonPlentifulWorld_Run(void) {
    printf("[TEST] shared-wallet-tycoon-plentiful-world: under the Shared Child's Wallet rule with both Tycoon's "
           "Wallets and both Plentiful pools the pair places 8 wallet-tier copies, every one credited (#1938)\n");
    sTywdFailures = 0;
    const char* keys[] = { MM_TywTest_OptionKey(),
                           MM_TywTest_PlentifulKey(),
                           OoT_Rando_TestWalletOptionCVar(0),
                           OoT_Rando_TestWalletOptionCVar(3),
                           OoT_Rando_TestStartingWalletCVar(),
                           OoT_Rando_TestWalletOptionCVar(2) };
    if (!TywdWalletKeysReady(keys, (int)(sizeof(keys) / sizeof(keys[0])), "shared-wallet-tycoon-plentiful-world")) {
        return TEST_FAIL;
    }
    Combo_SingleBag_Forget(); // no earlier creation is rolled back over this one
    ComboContext_Init();
    Combo_ClearPublishedWalletTops();
    Combo_ComboItemRules2RevealForTest(RSBS_XITEM2_REVEAL_NONE); // the production mask
    TYWD_CHECK(Combo_ComboSettingSet(COMBO_SETTING_SHARED_CHILD_WALLET, 1) == 1,
               "the writer refused the Shared Child's Wallet key");
    CVarSetInteger(keys[0], 1); // MM's own Tycoon's Wallet on
    CVarSetInteger(keys[1], 1); // MM's Plentiful on
    CVarSetInteger(keys[2], 1); // OoT's Include Tycoon Wallet on
    CVarSetInteger(keys[3], 0); // OoT's Item Pool: Plentiful (RO_ITEM_POOL_PLENTIFUL)
    CVarClear(keys[4]);         // no starting wallet (the rule zeroes it anyway)
    CVarClear(keys[5]);         // Infinite Upgrades off
    const int gen = Rando_HeadlessSeedTest("RSBS1938WALLETPLENTY");
    TYWD_CHECK(gen == 0, "the paired OoT generation failed with both Tycoon's Wallets and both Plentiful pools");
    const int mmHalf = gen == 0 ? MM_Rando_HeadlessPairedHalf() : -1;
    TYWD_CHECK(mmHalf == 0, "MM's creation-time half did not produce a rando world");
    if (gen == 0 && mmHalf == 0) {
        const ComboSingleBagReport bag = *Combo_SingleBag_LastReport();
        const TywdWalletPlacements w = TywdCountWalletPlacements();
        printf("[TEST] shared-wallet-tycoon-plentiful-world: goal proven %d; wallet-tier copies placed OoT %d MM %d "
               "(total %d), credited %d (expected 1; 8 in all, 8 credited)\n",
               bag.fill.goalProven ? 1 : 0, w.oot, w.mm, w.oot + w.mm, w.credited);
        TYWD_CHECK(bag.status == RSBS_COMBO_LOGIC_OK && bag.fill.goalProven,
                   "the single-bag fill did not prove the GOAL with both Tycoon's Wallets and both Plentiful pools");
        // #1938's table row (R on, both Tycoons, both Plentiful): 4 / 4 required
        // copies trim to 4 and the spares to max(OoT's 0 or 1, MM's 4) = 4, so 8
        // whether or not OoT's spare found room. Catches a spare kept per game (9),
        // MM's Tycoon's push dropped (the guard still sees tops 3 / 3, but the
        // counts 4 / 3 are unequal: 10 or 11 placed, none credited), the family kept
        // whole (12 or 13), and the credit lost.
        TYWD_CHECK(w.oot + w.mm == 8 && w.credited == 8,
                   "the pair placed %d wallet-tier copies, %d credited; want 8, every one credited", w.oot + w.mm,
                   w.credited);
        TYWD_CHECK(OoT_Creation_FinishPairedHalf(0) >= 0, "OoT's side of the creation tail did not finish the pair");
    }
    Combo_ComboSettingClear(COMBO_SETTING_SHARED_CHILD_WALLET);
    for (const char* key : keys) {
        CVarClear(key);
    }
    Combo_ComboItemRules2RevealForTest(RSBS_XITEM2_REVEAL_NONE);
    Combo_ClearPublishedWalletTops();
    Combo_SingleBag_Forget();
    ComboContext_Init();
    printf("[TEST] shared-wallet-tycoon-plentiful-world: %s\n", sTywdFailures == 0 ? "PASS" : "FAIL");
    return sTywdFailures == 0 ? TEST_PASS : TEST_FAIL;
}
