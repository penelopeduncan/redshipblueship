/**
 * @file test_child_wallet_gate_mm.c
 * @brief Lock for #1702 stage C3: Majora's Mask's own Shuffle Child's Wallet, the
 *        split case. With it on Majora's Mask is born with no wallet and no rupees,
 *        holds none until its own Child's Wallet (RI_WALLET_CHILD, its own pool id
 *        with no shared kind), and its logic asks for the wallet at every price
 *        above 0. A file created before C3 (every released file, comboFlags 0x20
 *        or not) answers as before.
 *
 * One CTest row, mm-child-wallet-gate (MMChildWalletGate, redship tier, ROM-free,
 * generates nothing): gComboCtx, the RAM watermark table, MM's REAL give
 * (Rando::GiveItem, MM_Combo_GiveChildWallet), obtainability and conversion, MM's
 * gate helpers (2s2h/Rando/WalletChuGate.h), CAN_AFFORD and MM's REAL shared
 * shims, through helpers that only set MM's live save up and read it back
 * (games/mm/2s2h/mm_child_wallet_gate_test.cpp). No CVar, no OTRGlobals, no
 * PlayState. The logic rows over MM's real region lambdas are the rando row
 * mm-child-wallet-logic (same MM file); OoT's ruling R2 in a split file is
 * SharedWallet's leg (8); the wallet tier's trim is SharedQuantityPolicy's W1-W3.
 *
 *   (a) the decision in every world: unfrozen with the option off, a solo file
 *       with it on (gated until the flag), a solo Vanilla-logic file (never), a
 *       non-randomizer save, a released 0x20 file (never: ONE-GAME SEMANTICS), the
 *       Shared Child's Wallet rule (C2's path), a split file;
 *   (b) the first Progressive Wallet stays the Adult's Wallet, gated or not, and
 *       RI_WALLET_CHILD is obtainable only while gated;
 *   (c) the birth and the give: solo fills to 99; paired, live, the pool's rupees
 *       land under the opened cap and the fill follows the Fill Wallets rule with
 *       nothing minted; (c') paired during a creation the pool is untouched;
 *   (d) MM_Combo_RupeeCapacity; (d') the item view's grant-blocked answer;
 *   (e) the cap-0 apply and harvest: the pool keeps its balance while gated;
 *   (f) CAN_AFFORD: price 0 free, any other price needs the wallet;
 *   (i) the pickup step: in a split file where OoT shuffles its own Child's
 *       Wallet an OoT wallet found in Termina crosses;
 *   (j) the source anchors, searched inside the function each names (#1702 C5
 *       adds the shared pool's third Progressive Wallet, the first-wallet convert,
 *       both pickup shims' possession credit and OoT's forced shuffle);
 *   (k) #1702 C5: under the Shared Child's Wallet rule MM's first Progressive
 *       Wallet is its Child's Wallet (OoTMM's progressive.c); once held the next is
 *       the Adult's; a split file and a released file keep the Adult's first.
 *   (l) #1900: Start With Child's Wallet through the REAL GrantStartingItems: a
 *       paired half starts holding the wallet with the shuffle-off half's rupees and
 *       no pending Fill Wallets fill; a solo file keeps 2Ship's fill; the start is
 *       never computed with MM's shuffle off or under the frozen Shared Child's
 *       Wallet rule.
 *
 * And the rando row mm-child-wallet-world (MMChildWalletWorld_Run, one paired
 * generation, shared-lens-bag's bring-up): with MM's option on the pair is
 * created, the single-bag fill proves the goal, the own-child-wallets marker is
 * frozen, MM's half is born gated, and MM's one Child's Wallet is placed once,
 * never on an MM check that costs rupees.
 *
 * And the rando row shared-child-wallet-world (SharedChildWalletWorld_Run, #1702
 * C5, the same bring-up): with the Shared Child's Wallet key on and both games'
 * own options off, OoT's generation turns its Shuffle Child's Wallet on with the
 * start zeroed (the starting wallet's CVar kept), the creation freezes the rule,
 * 0x20 and no split marker, arms the possession slot, MM's half freezes its own
 * option on (step 2e; its CVar unset) and is born gated, the fill proves the goal,
 * and MM's own Child's Wallet is never placed (a third Progressive Wallet instead).
 *
 * And the rando row mm-start-child-wallet-world (MMStartChildWalletWorld_Run, #1900,
 * two paired generations, the same bring-up): with MM's Shuffle Child's Wallet and
 * Start With Child's Wallet keys on, MM's half freezes the start, is born holding its
 * Child's Wallet with no rupees and no pending accumulator (Fill Wallets off, then
 * on), the own-child-wallets marker stays clear, the goal is proven and MM's Child's
 * Wallet is placed nowhere. shared-child-wallet-world also sets the start key and
 * checks the rule resolves it off.
 *
 * Linkage note: #included into test_runner.cpp at FILE SCOPE (compiled as C++),
 * after test_stick_nut_bag_mm.c; every symbol under test is C-linkage and every
 * file-local name carries the Cwgd prefix.
 */

#include "../combo_item_view.h"
#include "../combo_logic.h"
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
int MM_Combo_ChildWalletShuffled(void);
int MM_Combo_WalletGated(void);
int MM_Combo_RupeeCapacity(void);
void MM_Combo_ApplyChildWalletBirth(void);
// games/mm/2s2h/mm_child_wallet_gate_test.cpp
void MM_CwgTest_ArmLive(int rando, int option, int vanillaLogic, int live);
void MM_CwgTest_SetHeld(int held);
int MM_CwgTest_Held(void);
void MM_CwgTest_SetWallet(int tier, int rupees, int accumulator);
int MM_CwgTest_Tier(void);
int MM_CwgTest_Rupees(void);
int MM_CwgTest_Accumulator(void);
int MM_CwgTest_Id(int which);
int MM_CwgTest_Obtainable(int ri);
int MM_CwgTest_Convert(int ri);
void MM_CwgTest_GiveRando(int ri);
int MM_CwgTest_CanAfford(int price);
const char* MM_CwgTest_OptionKey(void);
int MM_CwgTest_IsRupeeCostCheck(int rc);
int MM_CwgTest_OptionFrozen(void);
// #1900: Start With Child's Wallet (games/mm/2s2h/mm_child_wallet_gate_test.cpp).
void MM_CwgTest_GrantStart(int start, int fullWallet);
int MM_CwgTest_StartComputesChildWallet(void);
void MM_CwgTest_SetStartOption(int start);
const char* MM_CwgTest_StartOptionKey(void);
int MM_CwgTest_StartOptionFrozen(void);
int MM_Combo_HasWallet(void);
// The paired creation (test_runner.cpp, the games' headless seams).
int Rando_HeadlessSeedTest(const char* seedStr);
int MM_Rando_HeadlessPairedHalf(void);
int OoT_Creation_FinishPairedHalf(int writeSpoiler);
// #1702 C5: OoT's generated child-wallet options and its starting wallet's CVar
// (games/oot/soh/oot_settings_fold_test.cpp).
int OoT_Rando_TestGeneratedChildWalletOptions(int* startingWallet);
const char* OoT_Rando_TestStartingWalletCVar(void);
// #1900: OoT's Full Wallets CVar, the source of the pair's Fill Wallets rule.
const char* OoT_Rando_TestFullWalletsCVar(void);
// MM's shims.
void MM_HarvestSharedResources(void);
void MM_ApplySharedResources(void);
#ifdef __cplusplus
}
#endif

static int sCwgdFailures;

#define CWGD_CHECK(cond, ...)                         \
    do {                                              \
        if (!(cond)) {                                \
            printf("[TEST] FAIL: ");                  \
            printf(__VA_ARGS__);                      \
            printf(" (%s:%d)\n", __FILE__, __LINE__); \
            sCwgdFailures++;                          \
        }                                             \
    } while (0)

namespace {

/** Freeze a paired world the way the creation does (playthrough.cpp): OoT's own
 *  Child's Wallet shuffle (comboFlags 0x20) @p ootShuffles and @p rules2 as the
 *  second rules word, directly (no Generate); watermarks dropped, fill rule off. */
void CwgdFreeze(bool ootShuffles, uint32_t rules2) {
    ComboContext_Init();
    Combo_ResetSharedResourceWatermarks();
    gComboCtx.sourceIsRando = true;
    gComboCtx.sharedRandoSeed = 0x1702C3A1u;
    gComboCtx.sharedRandoSettingsHash = 0x1702CA5Eu;
    gComboCtx.mmProfileDigest = 0x1702D16Eu;
    ComboSettingsRecord rec;
    Combo_ComboSettingsDefaults(&rec);
    Combo_ComboSettingsApplyCreationWalletChuShuffles(&rec, ootShuffles, false);
    Combo_FreezeComboSettingsEx2(&rec, NULL, rules2);
}

/** Nothing frozen: a solo file's world. */
void CwgdUnfrozen() {
    ComboContext_Init();
    Combo_ResetSharedResourceWatermarks();
}

int CwgdPool(uint8_t kind) {
    uint16_t value = 0;
    if (!Combo_GetSharedResource(kind, &value)) {
        return -1;
    }
    return (int)value;
}

/** The text of @p rel under the checkout, or "" when it cannot be read. */
std::string CwgdReadSource(const char* rel) {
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
std::string CwgdBody(const std::string& text, const char* signature) {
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

/** The text between @p from and the next @p to after it; "" when either is absent. */
std::string CwgdBetween(const std::string& text, const char* from, const char* to) {
    const size_t a = text.find(from);
    if (a == std::string::npos) {
        return std::string();
    }
    const size_t b = text.find(to, a);
    return b == std::string::npos ? std::string() : text.substr(a, b - a);
}

/** Does @p first occur in @p body, and @p then after it (when @p then is given)? */
bool CwgdBefore(const std::string& body, const char* first, const char* then) {
    const size_t a = body.find(first);
    if (a == std::string::npos) {
        return false;
    }
    return then == nullptr || body.find(then, a) != std::string::npos;
}

} // namespace

TestResult MMChildWalletGate_Run(void) {
    printf("[TEST] mm-child-wallet-gate: under Majora's Mask's own Shuffle Child's Wallet the half is born with no "
           "wallet and no rupees, holds none until its own Child's Wallet, and its logic needs the wallet at every "
           "price above 0; every file created before it answers as before (#1702 C3)\n");
    sCwgdFailures = 0;
    if (MM_CwgTest_Id(0) < 0) {
        printf("[TEST] FAIL: mm-child-wallet-gate needs the single-exe MM seams\n");
        return TEST_FAIL;
    }
    const GameId priorGame = Context_GetCurrentGame();
    const int kChild = MM_CwgTest_Id(0);
    const int kProgressive = MM_CwgTest_Id(1);
    const int kAdult = MM_CwgTest_Id(2);
    const uint32_t kMarker = (uint32_t)RSBS_XITEM2_OWN_CHILD_WALLETS;
    const uint32_t kRule = (uint32_t)RSBS_XITEM2_SHARED_CHILD_WALLET;

    // ---- (a) The decision ------------------------------------------------------------
    // Catches: the option term dropped from MM_Combo_ChildWalletShuffled (solo on reads
    // 0), the Vanilla-logic exception dropped (Vanilla reads 1), IS_RANDO dropped (the
    // non-randomizer save reads 1), the gate reading comboFlags 0x20 (the released file
    // reads 1), the C2 rule path lost (the rule world reads 0), and the flag not opening
    // the gate.
    {
        struct {
            const char* what;
            int frozen; // 0 unfrozen, 1 released 0x20, 2 Shared Child's Wallet rule, 3 split (marker + 0x20)
            int rando;
            int option;
            int vanilla;
            int wantShuffled;
        } kWorlds[] = {
            { "unfrozen, option off", 0, 1, 0, 0, 0 },    { "solo, option on", 0, 1, 1, 0, 1 },
            { "solo Vanilla, option on", 0, 1, 1, 1, 0 }, { "not a randomizer save", 0, 0, 1, 0, 0 },
            { "released 0x20 file", 1, 1, 0, 0, 0 },      { "Shared Child's Wallet rule", 2, 1, 0, 0, 1 },
            { "split file, option on", 3, 1, 1, 0, 1 },
        };
        for (const auto& w : kWorlds) {
            if (w.frozen == 0) {
                CwgdUnfrozen();
            } else {
                CwgdFreeze(w.frozen != 2, w.frozen == 2 ? kRule : (w.frozen == 3 ? kMarker : 0u));
            }
            MM_CwgTest_ArmLive(w.rando, w.option, w.vanilla, 1);
            const int shuffled = MM_Combo_ChildWalletShuffled();
            const int gated = MM_Combo_WalletGated();
            MM_CwgTest_SetHeld(1);
            const int gatedHeld = MM_Combo_WalletGated();
            printf("[TEST] (a) %s: shuffled %d, gated %d, gated with the flag %d (want %d %d 0)\n", w.what, shuffled,
                   gated, gatedHeld, w.wantShuffled, w.wantShuffled);
            CWGD_CHECK(shuffled == w.wantShuffled && gated == w.wantShuffled && gatedHeld == 0,
                       "(a) %s: shuffled %d, gated %d, gated with the flag %d; want %d, %d, 0", w.what, shuffled, gated,
                       gatedHeld, w.wantShuffled, w.wantShuffled);
        }
    }

    // ---- (b) The first wallet --------------------------------------------------------
    // Catches: RI_WALLET_CHILD obtainable outside the gate (option off, or held), or not
    // obtainable while gated (the IsItemObtainable case dropped: it would be junk), and
    // the first Progressive Wallet resolving to anything but the Adult's Wallet.
    {
        CwgdUnfrozen();
        MM_CwgTest_ArmLive(1, 1, 0, 1);
        const int childGated = MM_CwgTest_Obtainable(kChild);
        const int progressiveGated = MM_CwgTest_Convert(kProgressive);
        MM_CwgTest_SetHeld(1);
        const int childHeld = MM_CwgTest_Obtainable(kChild);
        MM_CwgTest_ArmLive(1, 0, 0, 1);
        const int childOff = MM_CwgTest_Obtainable(kChild);
        const int progressiveOff = MM_CwgTest_Convert(kProgressive);
        printf("[TEST] (b) Child's Wallet obtainable gated %d / held %d / option off %d; first Progressive Wallet "
               "gated %d / off %d (Adult's %d)\n",
               childGated, childHeld, childOff, progressiveGated, progressiveOff, kAdult);
        CWGD_CHECK(childGated == 1 && childHeld == 0 && childOff == 0,
                   "(b) RI_WALLET_CHILD obtainable gated %d, held %d, option off %d; want 1, 0, 0", childGated,
                   childHeld, childOff);
        CWGD_CHECK(progressiveGated == kAdult && progressiveOff == kAdult,
                   "(b) the first Progressive Wallet is %d gated and %d off; want the Adult's Wallet (%d) both",
                   progressiveGated, progressiveOff, kAdult);
    }

    // ---- (c) Birth -------------------------------------------------------------------
    // Catches: the birth not clearing rupees, the accumulator or the flag under the
    // option, and touching anything with it off.
    {
        CwgdUnfrozen();
        MM_CwgTest_ArmLive(1, 1, 0, 0);
        MM_CwgTest_SetWallet(0, 50, 7);
        MM_CwgTest_SetHeld(1);
        MM_Combo_ApplyChildWalletBirth();
        const int bornRupees = MM_CwgTest_Rupees();
        const int bornAcc = MM_CwgTest_Accumulator();
        const int bornHeld = MM_CwgTest_Held();
        MM_CwgTest_ArmLive(1, 0, 0, 0);
        MM_CwgTest_SetWallet(0, 50, 7);
        MM_CwgTest_SetHeld(1);
        MM_Combo_ApplyChildWalletBirth();
        printf("[TEST] (c) birth on: rupees %d, accumulator %d, flag %d (want 0 0 0); off: %d %d %d (want 50 7 1)\n",
               bornRupees, bornAcc, bornHeld, MM_CwgTest_Rupees(), MM_CwgTest_Accumulator(), MM_CwgTest_Held());
        CWGD_CHECK(bornRupees == 0 && bornAcc == 0 && bornHeld == 0,
                   "(c) the birth under the option left rupees %d, accumulator %d, flag %d", bornRupees, bornAcc,
                   bornHeld);
        CWGD_CHECK(MM_CwgTest_Rupees() == 50 && MM_CwgTest_Accumulator() == 7 && MM_CwgTest_Held() == 1,
                   "(c) the birth with the option off changed the save");
    }

    // ---- (c) The give, solo ----------------------------------------------------------
    // Catches: the flag not set (the gate stays closed), and the solo fill dropped
    // (2Ship's own wallet gives fill to the capacity).
    {
        CwgdUnfrozen();
        Context_SetCurrentGame(GAME_MM);
        MM_CwgTest_ArmLive(1, 1, 0, 1);
        MM_CwgTest_GiveRando(kChild);
        printf("[TEST] (c) solo give: flag %d, gated %d, rupees %d, accumulator %d (want 1 0 0 99)\n",
               MM_CwgTest_Held(), MM_Combo_WalletGated(), MM_CwgTest_Rupees(), MM_CwgTest_Accumulator());
        CWGD_CHECK(MM_CwgTest_Held() == 1 && MM_Combo_WalletGated() == 0 && MM_CwgTest_Accumulator() == 99,
                   "(c) the solo give: flag %d, gated %d, accumulator %d", MM_CwgTest_Held(), MM_Combo_WalletGated(),
                   MM_CwgTest_Accumulator());
    }

    // ---- (d) The capacity --------------------------------------------------------------
    // Catches the helper not reading the gate (gated 99) or not the tier (held 99 at tier 1).
    {
        CwgdUnfrozen();
        MM_CwgTest_ArmLive(1, 1, 0, 1);
        const int gatedCap = MM_Combo_RupeeCapacity();
        MM_CwgTest_SetHeld(1);
        const int heldCap = MM_Combo_RupeeCapacity();
        MM_CwgTest_SetWallet(1, 0, 0);
        const int adultCap = MM_Combo_RupeeCapacity();
        MM_CwgTest_ArmLive(1, 0, 0, 1);
        const int offCap = MM_Combo_RupeeCapacity();
        printf("[TEST] (d) capacity gated %d, held %d, held tier 1 %d, option off %d (want 0 99 200 99)\n", gatedCap,
               heldCap, adultCap, offCap);
        CWGD_CHECK(gatedCap == 0 && heldCap == 99 && adultCap == 200 && offCap == 99,
                   "(d) MM_Combo_RupeeCapacity: gated %d, held %d, tier 1 %d, off %d", gatedCap, heldCap, adultCap,
                   offCap);
    }

    // ---- (d') The item view's answer (Combo_Item_RegisterGrantBlocked) ----------------
    // MM's production answer, registered by GameExports_SingleExe.cpp's static
    // registrar: true for the rupees only while MM runs a live file and is gated.
    // Catches the registrar dropped (NULL), the gate not read (held true), the kind
    // not checked (sticks true), the running game not checked (OoT true) and the
    // live-file term dropped (a creation true).
    {
        const ComboItemGrantBlockedFn mmAnswer = Combo_Item_GetGrantBlocked((uint8_t)GAME_MM);
        CWGD_CHECK(mmAnswer != NULL, "(d') MM registers no grant-blocked answer for the item view");
        if (mmAnswer != NULL) {
            const uint8_t rupeeKind = (uint8_t)RSBS_SHARED_RES_RUPEES;
            CwgdUnfrozen();
            Context_SetCurrentGame(GAME_MM);
            MM_CwgTest_ArmLive(1, 1, 0, 1);
            const bool gatedRupees = mmAnswer(rupeeKind);
            const bool gatedSticks = mmAnswer((uint8_t)RSBS_SHARED_RES_STICK_COUNT);
            Context_SetCurrentGame(GAME_OOT);
            const bool gatedUnderOoT = mmAnswer(rupeeKind);
            Context_SetCurrentGame(GAME_MM);
            MM_CwgTest_SetHeld(1);
            const bool heldRupees = mmAnswer(rupeeKind);
            MM_CwgTest_ArmLive(1, 1, 0, 0);
            const bool creationRupees = mmAnswer(rupeeKind);
            MM_CwgTest_ArmLive(1, 0, 0, 1);
            const bool offRupees = mmAnswer(rupeeKind);
            printf(
                "[TEST] (d') view answer: gated rupees %d, sticks %d, under OoT %d; held %d; creation %d; option off "
                "%d (want 1 0 0 0 0 0)\n",
                gatedRupees ? 1 : 0, gatedSticks ? 1 : 0, gatedUnderOoT ? 1 : 0, heldRupees ? 1 : 0,
                creationRupees ? 1 : 0, offRupees ? 1 : 0);
            CWGD_CHECK(gatedRupees && !gatedSticks && !gatedUnderOoT && !heldRupees && !creationRupees && !offRupees,
                       "(d') MM's view answer is wrong (%d %d %d %d %d %d)", gatedRupees ? 1 : 0, gatedSticks ? 1 : 0,
                       gatedUnderOoT ? 1 : 0, heldRupees ? 1 : 0, creationRupees ? 1 : 0, offRupees ? 1 : 0);
        }
    }

    // ---- (e) + (c) The cap-0 apply and harvest, then the paired give -------------------
    // (e) catches the apply's cap (MM shows the pool's 80 while gated) and the
    // harvest's cap (a pending 30 joins the pool). (c) catches the paired give's settle
    // dropped (MM shows 0 after the give), the fill ignoring the Fill Wallets rule (an
    // accumulator with the rule off), and a fill that mints (the pool above 99).
    for (int fill = 0; fill < 2; fill++) {
        CwgdFreeze(false, kMarker);
        Combo_FreezeFillWalletsAtCreation(fill != 0);
        Context_SetCurrentGame(GAME_MM);
        Combo_HarvestSharedResource(GAME_OOT, RSBS_SHARED_RES_RUPEES, 80);
        MM_CwgTest_ArmLive(1, 1, 0, 1);
        MM_ApplySharedResources();
        const int gatedRupees = MM_CwgTest_Rupees();
        const int poolAfterApply = CwgdPool(RSBS_SHARED_RES_RUPEES);
        MM_CwgTest_SetWallet(0, 0, 30);
        MM_HarvestSharedResources();
        const int poolAfterHarvest = CwgdPool(RSBS_SHARED_RES_RUPEES);
        MM_CwgTest_SetWallet(0, 0, 0);
        MM_CwgTest_GiveRando(kChild);
        const int givenRupees = MM_CwgTest_Rupees();
        const int givenAcc = MM_CwgTest_Accumulator();
        const int poolAfterGive = CwgdPool(RSBS_SHARED_RES_RUPEES);
        MM_HarvestSharedResources();
        const int poolSettled = CwgdPool(RSBS_SHARED_RES_RUPEES);
        printf("[TEST] (e)(c) fill rule %d, pool 80: gated apply MM %d pool %d; gated harvest of 30 pool %d; give MM "
               "%d accumulator %d pool %d; next harvest pool %d\n",
               fill, gatedRupees, poolAfterApply, poolAfterHarvest, givenRupees, givenAcc, poolAfterGive, poolSettled);
        CWGD_CHECK(gatedRupees == 0 && poolAfterApply == 80, "(e) fill %d: the gated apply gave MM %d (pool %d)", fill,
                   gatedRupees, poolAfterApply);
        CWGD_CHECK(poolAfterHarvest == 80, "(e) fill %d: a gated harvest of 30 moved the pool to %d", fill,
                   poolAfterHarvest);
        CWGD_CHECK(givenRupees == 80 && poolAfterGive == 80,
                   "(c) fill %d: after the give MM holds %d of the pool's %d; want 80 of 80", fill, givenRupees,
                   poolAfterGive);
        if (fill == 0) {
            CWGD_CHECK(givenAcc == 0 && poolSettled == 80,
                       "(c) Fill Wallets off: the give left accumulator %d, the next harvest pool %d; want 0 and 80",
                       givenAcc, poolSettled);
        } else {
            CWGD_CHECK(givenAcc == 19 && poolSettled == 99,
                       "(c) Fill Wallets on: the give left accumulator %d, the next harvest pool %d; want 19 and 99",
                       givenAcc, poolSettled);
        }
    }

    // ---- (c') The paired give during a creation ----------------------------------------
    // Catches the settle running off a live file (MM_SaveIsLiveFile): a generation's
    // give would apply the pool into the save the fill snapshots (MM 80).
    {
        CwgdFreeze(false, kMarker);
        Context_SetCurrentGame(GAME_MM);
        Combo_HarvestSharedResource(GAME_OOT, RSBS_SHARED_RES_RUPEES, 80);
        MM_CwgTest_ArmLive(1, 1, 0, 0);
        MM_CwgTest_GiveRando(kChild);
        printf("[TEST] (c') creation give: flag %d, MM %d, accumulator %d, pool %d (want 1 0 0 80)\n",
               MM_CwgTest_Held(), MM_CwgTest_Rupees(), MM_CwgTest_Accumulator(), CwgdPool(RSBS_SHARED_RES_RUPEES));
        CWGD_CHECK(MM_CwgTest_Held() == 1 && MM_CwgTest_Rupees() == 0 && MM_CwgTest_Accumulator() == 0 &&
                       CwgdPool(RSBS_SHARED_RES_RUPEES) == 80,
                   "(c') the give during a creation touched the pool or the save (MM %d, pool %d)", MM_CwgTest_Rupees(),
                   CwgdPool(RSBS_SHARED_RES_RUPEES));
    }

    // ---- (f) CAN_AFFORD ----------------------------------------------------------------
    // Catches: MM_HAS_WALLET dropped (50 affordable while gated), the price-0 term
    // dropped (a free check closed while gated), and the ungated expression changed.
    {
        CwgdUnfrozen();
        MM_CwgTest_ArmLive(1, 1, 0, 1);
        const int g0 = MM_CwgTest_CanAfford(0);
        const int g50 = MM_CwgTest_CanAfford(50);
        const int g150 = MM_CwgTest_CanAfford(150);
        MM_CwgTest_SetHeld(1);
        const int h50 = MM_CwgTest_CanAfford(50);
        const int h150 = MM_CwgTest_CanAfford(150);
        MM_CwgTest_SetWallet(1, 0, 0);
        const int a150 = MM_CwgTest_CanAfford(150);
        MM_CwgTest_ArmLive(1, 0, 0, 1);
        const int o50 = MM_CwgTest_CanAfford(50);
        const int o150 = MM_CwgTest_CanAfford(150);
        printf("[TEST] (f) CAN_AFFORD gated 0/50/150 %d %d %d (want 1 0 0); held 50/150 %d %d (want 1 0); held tier 1 "
               "150 %d (want 1); option off 50/150 %d %d (want 1 0)\n",
               g0, g50, g150, h50, h150, a150, o50, o150);
        CWGD_CHECK(g0 == 1 && g50 == 0 && g150 == 0, "(f) gated: CAN_AFFORD 0/50/150 read %d %d %d", g0, g50, g150);
        CWGD_CHECK(h50 == 1 && h150 == 0 && a150 == 1 && o50 == 1 && o150 == 0,
                   "(f) with the wallet or the option off CAN_AFFORD is not 2Ship's (%d %d %d %d %d)", h50, h150, a150,
                   o50, o150);
    }

    // ---- (i) The pickup step ------------------------------------------------------------
    // Catches the new branch dropped (an OoT wallet found in Termina steps the shared
    // tier in a split file where OoT shuffles its own) and it reading anything but the
    // marker and 0x20 together (the MM copy, the MM-only split, the released file).
    {
        SharedItem oot;
        memset(&oot, 0, sizeof(oot));
        oot.originGame = (uint8_t)GAME_OOT;
        oot.id = 1;
        SharedItem mm = oot;
        mm.originGame = (uint8_t)GAME_MM;
        mm.id = (uint16_t)kProgressive;
        const uint8_t kWallet = (uint8_t)RSBS_SHARED_RES_WALLET_TIER;
        CwgdFreeze(true, kMarker);
        const bool splitOoT = Combo_SharedPickupStepAdmitted(oot, kWallet);
        const bool splitMM = Combo_SharedPickupStepAdmitted(mm, kWallet);
        CwgdFreeze(false, kMarker);
        const bool mmOnlyOoT = Combo_SharedPickupStepAdmitted(oot, kWallet);
        CwgdFreeze(true, 0u);
        const bool releasedOoT = Combo_SharedPickupStepAdmitted(oot, kWallet);
        printf("[TEST] (i) step admitted: split+0x20 OoT %d / MM %d, MM-only split OoT %d, released 0x20 OoT %d (want "
               "0 1 1 1)\n",
               splitOoT ? 1 : 0, splitMM ? 1 : 0, mmOnlyOoT ? 1 : 0, releasedOoT ? 1 : 0);
        CWGD_CHECK(!splitOoT && splitMM && mmOnlyOoT && releasedOoT,
                   "(i) the wallet step's admission is wrong (%d %d %d %d; want 0 1 1 1)", splitOoT ? 1 : 0,
                   splitMM ? 1 : 0, mmOnlyOoT ? 1 : 0, releasedOoT ? 1 : 0);
    }

    // ---- (k) #1702 C5: the first wallet under the Shared Child's Wallet rule -------------
    // Catches: the ConvertItem branch dropped (the rule's first copy reads the Adult's
    // Wallet: a tier step before the possession), its gate term dropped (the held file's
    // next copy reads the Child's again), and the branch reading anything but the rule
    // bit (the split file and the released file read the Child's).
    {
        CwgdFreeze(false, kRule);
        MM_CwgTest_ArmLive(1, 0, 0, 1);
        const int ruleFirst = MM_CwgTest_Convert(kProgressive);
        MM_CwgTest_GiveRando(kChild);
        const int ruleHeld = MM_CwgTest_Held();
        const int ruleNext = MM_CwgTest_Convert(kProgressive);
        CwgdFreeze(true, kMarker);
        MM_CwgTest_ArmLive(1, 1, 0, 1);
        const int splitFirst = MM_CwgTest_Convert(kProgressive);
        CwgdFreeze(true, 0u);
        MM_CwgTest_ArmLive(1, 0, 0, 1);
        const int releasedFirst = MM_CwgTest_Convert(kProgressive);
        printf("[TEST] (k) rule: first Progressive Wallet %d (Child's %d), held %d, next %d (Adult's %d); split file "
               "%d, released file %d\n",
               ruleFirst, kChild, ruleHeld, ruleNext, kAdult, splitFirst, releasedFirst);
        CWGD_CHECK(ruleFirst == kChild && ruleHeld == 1 && ruleNext == kAdult,
                   "(k) under the rule the first wallet is %d (want the Child's %d), held %d, the next %d (want %d)",
                   ruleFirst, kChild, ruleHeld, ruleNext, kAdult);
        CWGD_CHECK(splitFirst == kAdult && releasedFirst == kAdult,
                   "(k) the split file's first wallet %d and the released file's %d must stay the Adult's %d",
                   splitFirst, releasedFirst, kAdult);
    }

    // ---- (l) #1900: Start With Child's Wallet, through the REAL GrantStartingItems --------
    // A paired creation (frozen, rule off, MM's shuffle on, not a live file) under each Fill
    // Wallets value and each Start With Full Wallet value: the started half holds the
    // wallet, is not gated, and its rupees and accumulator equal the shuffle-off birth
    // half's (shuffle and start off) under the same two values. The first arrival's apply
    // is the same code for both halves, so that equality is what binds MM's counter after
    // the crossing. Catches: the computed start dropped (held 0, gated 1), the paired
    // accumulator zero dropped (99 pending under Fill Wallets, where the shuffle-off half
    // holds 0), and Start With Full Wallet no longer filling a started wallet. A solo
    // file keeps 2Ship's fill (accumulator 99): catches the zero losing its paired test.
    {
        Context_SetCurrentGame(GAME_OOT); // a creation runs inside OoT's
        for (int fill = 0; fill < 2; fill++) {
            for (int full = 0; full < 2; full++) {
                CwgdFreeze(false, 0u);
                Combo_FreezeFillWalletsAtCreation(fill != 0);
                MM_CwgTest_ArmLive(1, 1, 0, 0);
                MM_CwgTest_GrantStart(1, full);
                const int held = MM_CwgTest_Held();
                const int gated = MM_Combo_WalletGated();
                const int rupees = MM_CwgTest_Rupees();
                const int acc = MM_CwgTest_Accumulator();
                MM_CwgTest_ArmLive(1, 0, 0, 0);
                MM_CwgTest_GrantStart(0, full);
                const int offRupees = MM_CwgTest_Rupees();
                const int offAcc = MM_CwgTest_Accumulator();
                const int wantRupees = full != 0 ? 99 : 0;
                printf("[TEST] (l) paired start, fill %d, full wallet %d: held %d, gated %d, rupees %d, accumulator "
                       "%d; shuffle-off half rupees %d, accumulator %d (want 1 0 %d 0, equal)\n",
                       fill, full, held, gated, rupees, acc, offRupees, offAcc, wantRupees);
                CWGD_CHECK(held == 1 && gated == 0,
                           "(l) fill %d, full %d: the started half holds the wallet %d, gated %d; want 1 and 0", fill,
                           full, held, gated);
                CWGD_CHECK(rupees == wantRupees && acc == 0 && rupees == offRupees && acc == offAcc,
                           "(l) fill %d, full %d: the started half holds %d rupees with %d pending, the shuffle-off "
                           "half %d with %d; want %d and 0 in both",
                           fill, full, rupees, acc, offRupees, offAcc, wantRupees);
            }
        }
        // Solo: 2Ship's own fill stays.
        CwgdUnfrozen();
        MM_CwgTest_ArmLive(1, 1, 0, 0);
        MM_CwgTest_GrantStart(1, 0);
        const int soloHeld = MM_CwgTest_Held();
        const int soloAcc = MM_CwgTest_Accumulator();
        // MM's shuffle off: no start is computed whatever the slot holds.
        CwgdFreeze(false, 0u);
        MM_CwgTest_ArmLive(1, 0, 0, 0);
        MM_CwgTest_SetStartOption(1);
        const int computedOff = MM_CwgTest_StartComputesChildWallet();
        // The frozen rule with a hand-set slot 1: never computed, never held.
        CwgdFreeze(false, kRule);
        MM_CwgTest_ArmLive(1, 1, 0, 0);
        MM_CwgTest_SetStartOption(1);
        const int computedRule = MM_CwgTest_StartComputesChildWallet();
        MM_CwgTest_GrantStart(1, 0);
        const int ruleHeld = MM_CwgTest_Held();
        // The same slot with the rule off: computed (tells the two cases above from a
        // seam that never computes).
        CwgdFreeze(false, 0u);
        MM_CwgTest_ArmLive(1, 1, 0, 0);
        MM_CwgTest_SetStartOption(1);
        const int computedOn = MM_CwgTest_StartComputesChildWallet();
        printf(
            "[TEST] (l) solo start: held %d, accumulator %d (want 1 99); computed with the shuffle off %d, under the "
            "rule %d (held %d), with the rule off %d (want 0 0 0 1)\n",
            soloHeld, soloAcc, computedOff, computedRule, ruleHeld, computedOn);
        CWGD_CHECK(soloHeld == 1 && soloAcc == 99,
                   "(l) the solo start holds the wallet %d with %d pending; want 1 and 2Ship's fill of 99", soloHeld,
                   soloAcc);
        CWGD_CHECK(computedOff == 0 && computedRule == 0 && ruleHeld == 0 && computedOn == 1,
                   "(l) the start is computed with MM's shuffle off %d, under the frozen rule %d (held %d), with the "
                   "rule off %d; want 0, 0 (0), 1",
                   computedOff, computedRule, ruleHeld, computedOn);
        Context_SetCurrentGame(priorGame);
    }

    // ---- (j) The source anchors -----------------------------------------------------------
    // Each call site the ROM-free legs cannot reach, searched inside its own function.
    {
        const std::string param = CwgdReadSource("games/mm/src/code/z_parameter.c");
        const std::string exports = CwgdReadSource("games/mm/2s2h/GameExports_SingleExe.cpp");
        const std::string faster = CwgdReadSource("games/mm/2s2h/Enhancements/Timesavers/FasterRupeeAccumulator.cpp");
        const std::string infinite = CwgdReadSource("games/mm/2s2h/Enhancements/Cheats/Infinite.cpp");
        const std::string bank = CwgdReadSource("games/mm/2s2h/Enhancements/Timesavers/AutoBankDeposit.cpp");
        const std::string starting = CwgdReadSource("games/mm/2s2h/Rando/StartingItems.cpp");
        const std::string create = CwgdReadSource("games/mm/2s2h/Rando/MiscBehavior/OnFileCreate.cpp");
        const std::string engine = CwgdReadSource("games/mm/2s2h/Rando/ComboLogicEngineSingleExe.cpp");
        const std::string pools = CwgdReadSource("games/mm/2s2h/Rando/Logic/GeneratePools.cpp");
        const std::string gen = CwgdReadSource("games/oot/soh/Enhancements/randomizer/3drando/playthrough.cpp");
        CWGD_CHECK(!param.empty() && !exports.empty() && !faster.empty() && !infinite.empty() && !bank.empty() &&
                       !starting.empty() && !create.empty() && !engine.empty() && !pools.empty() && !gen.empty(),
                   "the checkout's sources could not be read (RSBS_SOURCE_DIR)");
        // The per-frame pin sits before the drain, so the drain and VB_DISCARD_EXCESS_RUPEES never run gated.
        const std::string update = CwgdBody(param, "void MM_Interface_Update(PlayState* play) {");
        CWGD_CHECK(
            CwgdBefore(update, "if (MM_Combo_WalletGated() != 0) {", "if (gSaveContext.rupeeAccumulator != 0) {") &&
                CwgdBefore(update, "gSaveContext.save.saveInfo.playerData.rupees = 0;",
                           "if (gSaveContext.rupeeAccumulator != 0) {"),
            "MM_Interface_Update does not pin rupees at 0 before the accumulator drain while gated");
        // The counter: the icon and the digits are hidden while gated.
        const std::string draw = CwgdBody(param, "void MM_Interface_Draw(PlayState* play) {");
        CWGD_CHECK(CwgdBefore(draw, "if (!MM_Combo_WalletGated()) {", "gRupeeCounterIconTex") &&
                       CwgdBefore(draw, "if (MM_Combo_WalletGated()) {", "sp2CE < sp2C8"),
                   "MM_Interface_Draw does not hide the rupee icon and digits while gated");
        CWGD_CHECK(CwgdBefore(CwgdBody(exports, "static void MM_HarvestSharedRupees(void) {"),
                              "walletCap = MM_Combo_RupeeCapacity();", "Combo_HarvestSharedResource(GAME_MM"),
                   "MM_HarvestSharedRupees does not cap with MM_Combo_RupeeCapacity");
        CWGD_CHECK(CwgdBefore(CwgdBody(exports, "static void MM_FillWalletAfterStep(s32 tierBefore) {"),
                              "MM_Combo_WalletGated() != 0", "rupeeAccumulator = (s16)fill;"),
                   "MM_FillWalletAfterStep fills while gated");
        CWGD_CHECK(CwgdBefore(CwgdBody(exports, "extern \"C\" void MM_RegisterSharedResourceCycleHooks(void) {"),
                              "(int32_t)MM_Combo_RupeeCapacity()", "sPreCycleRupees = (s16)settled;"),
                   "the Song of Time snapshot does not cap with MM_Combo_RupeeCapacity");
        // Both read the capacity through a file-static helper (the #ifdef cannot sit inside the
        // COND_HOOK argument list on MSVC): the helper returns it, and the hook uses the helper.
        CWGD_CHECK(CwgdBefore(CwgdBody(faster, "static s16 MM_FasterRupeeAccumulator_Capacity() {"),
                              "return (s16)MM_Combo_RupeeCapacity();", nullptr) &&
                       CwgdBefore(CwgdBody(faster, "void MM_RegisterFasterRupeeAccumulator() {"),
                                  "s16 capacity = MM_FasterRupeeAccumulator_Capacity();",
                                  "gSaveContext.rupeeAccumulator -= amount;"),
                   "Faster Rupee Accumulator does not cap with MM_Combo_RupeeCapacity");
        CWGD_CHECK(CwgdBefore(CwgdBody(infinite, "static s16 MM_InfiniteMoney_RupeeTarget() {"),
                              "return (s16)MM_Combo_RupeeCapacity();", nullptr) &&
                       CwgdBefore(CwgdBetween(infinite, "rupeesInitFunc(", "consumeablesInitFunc("),
                                  "playerData.rupees = MM_InfiniteMoney_RupeeTarget();", nullptr),
                   "Infinite Money does not cap with MM_Combo_RupeeCapacity");
        CWGD_CHECK(CwgdBefore(CwgdBody(bank, "static void HandleWalletOverflow() {"), "if (MM_Combo_WalletGated()) {",
                              "HS_SET_BANK_RUPEES("),
                   "Auto Bank Deposit deposits while gated");
        CWGD_CHECK(CwgdBefore(CwgdBody(starting, "void GrantStartingItems() {"),
                              "RANDO_SAVE_OPTIONS[RO_STARTING_RUPEES] && !MM_Combo_WalletGated()",
                              "playerData.rupees = CUR_CAPACITY(UPG_WALLET);"),
                   "Starting Rupees fills a wallet MM does not hold");
        CWGD_CHECK(CwgdBefore(create, "Rando::Foreign::ResolvePairedProfile(rsbsPaired);",
                              "MM_Combo_ApplyChildWalletBirth();") &&
                       CwgdBefore(create, "MM_Combo_ApplyChildWalletBirth();", "Rando::GrantStartingItems();"),
                   "OnFileCreate does not run the birth between the options and the starting grant");
        CWGD_CHECK(CwgdBefore(CwgdBody(engine, "extern \"C\" int MM_ComboLogic_ApplyShippedProfile(void) {"),
                              "MM_Combo_ApplyChildWalletBirth();", "Rando::GrantStartingItems();"),
                   "the measured profile skips the birth");
        CWGD_CHECK(
            CwgdBefore(pools, "Rando::Foreign::ShuffleChildWalletForWorld(saveInfo.randoSaveOptions)",
                       "itemPool.push_back(rsbsSharedChildWallet ? RI_PROGRESSIVE_WALLET : RI_WALLET_CHILD);") &&
                CwgdBefore(pools,
                           "const bool rsbsSharedChildWallet = "
                           "Combo_ComboCrossItemRule2(RSBS_XITEM2_SHARED_CHILD_WALLET);",
                           "itemPool.push_back(rsbsSharedChildWallet ? RI_PROGRESSIVE_WALLET : RI_WALLET_CHILD);"),
            "GeneratePools does not pool MM's Child's Wallet under its predicate (a third Progressive Wallet "
            "under the Shared Child's Wallet rule, #1702 C5)");
        // #1702 C5: the first-wallet convert, both shims' possession credit, OoT's forced shuffle.
        const std::string convert = CwgdReadSource("games/mm/2s2h/Rando/ConvertItem.cpp");
        const std::string ootExports = CwgdReadSource("games/oot/soh/GameExports_SingleExe.cpp");
        CWGD_CHECK(
            CwgdBefore(CwgdBetween(convert, "case RI_PROGRESSIVE_WALLET:", "return RI_WALLET_ADULT;"),
                       "if (Combo_ComboCrossItemRule2(RSBS_XITEM2_SHARED_CHILD_WALLET) && MM_Combo_WalletGated()) {",
                       "return RI_WALLET_CHILD;"),
            "ConvertItem does not make the rule's first Progressive Wallet the Child's Wallet");
        CWGD_CHECK(CwgdBefore(CwgdBody(exports, "extern \"C\" int MM_CreditSharedPickup(const SharedItem* item) {"),
                              "if (Combo_SharedPossessionCreditAtPickup(GAME_MM, item, kind)) {",
                              "MM_Combo_GiveChildWallet();"),
                   "MM_CreditSharedPickup does not give the pair's Child's Wallet at the possession pickup");
        CWGD_CHECK(CwgdBefore(CwgdBody(ootExports, "extern \"C\" int OoT_CreditSharedPickup(const SharedItem* item) {"),
                              "if (Combo_SharedPossessionCreditAtPickup(GAME_OOT, item, kind)) {",
                              "OoT_GiveSharedChildWalletPossession();"),
                   "OoT_CreditSharedPickup does not give the pair's Child's Wallet at the possession pickup");
        // OoT's two menus (ruling 2.3): the Shuffle Child's Wallet row registered as forced by the
        // rule (the display itself is ComboSettingsRows leg 1j), and the starting wallet's lock.
        const std::string ootSettings = CwgdReadSource("games/oot/soh/Enhancements/randomizer/settings.cpp");
        const std::string ootStart = CwgdReadSource("games/oot/soh/SohGui/SohMenuStartingItems.cpp");
        CWGD_CHECK(CwgdBefore(CwgdBody(ootSettings, "void Settings::CreateOptions() {"),
                              "mOptions[RSK_SHUFFLE_CHILD_WALLET].RsbsSetForcedOn(&Combo_SharedChildWalletForcesRows,",
                              "RSBS_SHARED_CHILD_WALLET_FORCES_OOT_ROW_REASON);"),
                   "Settings::CreateOptions does not register OoT's Shuffle Child's Wallet row as forced by the rule");
        CWGD_CHECK(CwgdBefore(CwgdBody(ootStart, "void DrawStartingItemsMenu(WidgetInfo& info) {"),
                              "childsWalletShuffled = Combo_OoTStartingWalletLocked(childsWalletShuffled, "
                              "&childsWalletReason);",
                              "ImGui::BeginDisabled(childsWalletShuffled);"),
                   "the Starting Items menu does not lock the wallet under the Shared Child's Wallet rule");
        const std::string initC5 = CwgdBetween(gen, "int Playthrough_Init(", "int Playthrough_Repeat(");
        CWGD_CHECK(CwgdBefore(initC5,
                              "if (Combo_SharedChildWalletForcesRows() && "
                              "ctx->GetOption(RSK_SHUFFLE_CHILD_WALLET).Is(RO_GENERIC_OFF)) {",
                              "ctx->GetOption(RSK_STARTING_WALLET).Set(0);") &&
                       CwgdBefore(initC5, "ctx->GetOption(RSK_STARTING_WALLET).Set(0);",
                                  "std::string settingsStr = FoldSettingsString(ctx);"),
                   "Playthrough_Init does not force OoT's Shuffle Child's Wallet on (start zeroed) before the "
                   "settings string under the Shared Child's Wallet rule");
        const std::string init = CwgdBetween(gen, "int Playthrough_Init(", "int Playthrough_Repeat(");
        CWGD_CHECK(CwgdBefore(init, "Combo_OwnChildWalletsMarkerFor(rsbsItemRules2,",
                              "Combo_FreezeComboSettingsEx2(&comboSettings, &comboItemRules, rsbsFrozenRules2);"),
                   "Playthrough_Init does not OR the own-child-wallets marker into the word it freezes");
        // #1900: the computed start, the paired accumulator zero and the marker question.
        const std::string foreign = CwgdReadSource("games/mm/2s2h/Rando/Foreign.cpp");
        CWGD_CHECK(
            CwgdBefore(
                CwgdBody(starting, "std::vector<RandoItemId> GetComputedStartingItems(RandoSaveInfo& randoSaveInfo) {"),
                "Foreign::StartingChildWalletForWorld(randoSaveInfo.randoSaveOptions)",
                "startingItems.push_back(RI_WALLET_CHILD);"),
            "GetComputedStartingItems does not start MM's Child's Wallet under Start With Child's Wallet");
        CWGD_CHECK(CwgdBefore(CwgdBody(starting, "void GrantStartingItems() {"),
                              "rsbsStartedChildWallet && Combo_ComboSettingsFrozen()",
                              "gSaveContext.rupeeAccumulator = 0;"),
                   "GrantStartingItems does not drop a started wallet's pending fill in a paired file");
        CWGD_CHECK(
            CwgdBefore(CwgdBody(foreign, "extern \"C\" int MM_Rando_ResolveOwnChildWalletShuffle(int fromSave) {"),
                       "!Rando::Foreign::StartingChildWalletForWorld(values.data())", nullptr),
            "MM_Rando_ResolveOwnChildWalletShuffle counts a started wallet as one to find");
    }

    ComboContext_Init();
    Combo_ResetSharedResourceWatermarks();
    Context_SetCurrentGame(priorGame);
    MM_CwgTest_ArmLive(0, 0, 0, 0);
    printf("[TEST] mm-child-wallet-gate: %s\n", sCwgdFailures == 0 ? "PASS" : "FAIL");
    return sCwgdFailures == 0 ? TEST_PASS : TEST_FAIL;
}

TestResult MMChildWalletWorld_Run(void) {
    printf("[TEST] mm-child-wallet-world: a paired world with Majora's Mask's own Shuffle Child's Wallet on is "
           "created and beatable, freezes the own-child-wallets marker, and places MM's one Child's Wallet on no MM "
           "check that costs rupees (#1702 C3)\n");
    sCwgdFailures = 0;
    const char* key = MM_CwgTest_OptionKey();
    if (key == nullptr || MM_CwgTest_Id(0) < 0) {
        printf("[TEST] FAIL: mm-child-wallet-world needs the single-exe MM seams\n");
        return TEST_FAIL;
    }
    const uint16_t kChild = (uint16_t)MM_CwgTest_Id(0);
    Combo_SingleBag_Forget(); // no earlier creation is rolled back over this one
    ComboContext_Init();
    CVarSetInteger(key, 1);
    const int gen = Rando_HeadlessSeedTest("RSBS1702C3WALLET");
    CWGD_CHECK(gen == 0, "the paired OoT generation failed with MM's Shuffle Child's Wallet on");
    const int mmHalf = gen == 0 ? MM_Rando_HeadlessPairedHalf() : -1;
    CWGD_CHECK(mmHalf == 0, "MM's creation-time half did not produce a rando world");
    if (gen == 0 && mmHalf == 0) {
        // MM's live save is the new half's (read before OoT's tail touches the live buffer).
        const int optionFrozen = MM_CwgTest_OptionFrozen();
        const int bornGated = MM_Combo_WalletGated();
        const bool marker = Combo_ComboOwnChildWallets();
        const ComboSingleBagReport bag = *Combo_SingleBag_LastReport();
        int placed = 0;
        int onRupeeCost = 0;
        int lastHost = -1;
        int lastCheck = -1;
        for (GameId host : { GAME_OOT, GAME_MM }) {
            for (int i = 0; i < Combo_Logic_PlacementCount(host); i++) {
                ComboLogicPlacement p;
                if (!Combo_Logic_PlacementAt(host, i, &p) || p.item.originGame != (uint8_t)GAME_MM ||
                    p.item.id != kChild) {
                    continue;
                }
                placed++;
                lastHost = (int)host;
                lastCheck = (int)p.hostCheck;
                if (host == GAME_MM && MM_CwgTest_IsRupeeCostCheck((int)p.hostCheck) != 0) {
                    onRupeeCost++;
                }
            }
        }
        printf("[TEST] mm-child-wallet-world: option frozen %d, born gated %d, marker %d, goal proven %d; MM's Child's "
               "Wallet placed %d time(s), last on %s check %d, %d on an MM rupee-cost check\n",
               optionFrozen, bornGated, marker ? 1 : 0, bag.fill.goalProven ? 1 : 0, placed,
               lastHost == (int)GAME_MM ? "MM" : (lastHost == (int)GAME_OOT ? "OoT" : "no"), lastCheck, onRupeeCost);
        CWGD_CHECK(bag.status == RSBS_COMBO_LOGIC_OK && bag.fill.goalProven,
                   "the single-bag fill did not prove the GOAL with MM's Child's Wallet shuffled");
        CWGD_CHECK(optionFrozen == 1 && bornGated == 1,
                   "MM's half froze its option %d and was born gated %d; want 1 and 1", optionFrozen, bornGated);
        CWGD_CHECK(marker, "the creation did not freeze the own-child-wallets marker though MM shuffles its own");
        CWGD_CHECK(placed == 1 && onRupeeCost == 0,
                   "MM's Child's Wallet was placed %d time(s), %d on an MM check that costs rupees; want once, never",
                   placed, onRupeeCost);
        CWGD_CHECK(OoT_Creation_FinishPairedHalf(0) >= 0, "OoT's side of the creation tail did not finish the pair");
    }
    CVarClear(key);
    Combo_SingleBag_Forget();
    ComboContext_Init();
    printf("[TEST] mm-child-wallet-world: %s\n", sCwgdFailures == 0 ? "PASS" : "FAIL");
    return sCwgdFailures == 0 ? TEST_PASS : TEST_FAIL;
}

namespace {

/** One paired creation for mm-start-child-wallet-world (#1900) with MM's Shuffle
 *  Child's Wallet and Start With Child's Wallet keys on, and OoT's Full Wallets
 *  (the pair's Fill Wallets rule) @p fillRule; the checks on MM's new half, then
 *  OoT's tail and the commit, so no record of this fill is left for the next one. */
void CwgdStartWorldOnce(const char* seed, bool fillRule, const char* fullWalletsKey, uint16_t kChild) {
    Combo_SingleBag_Forget(); // no earlier creation is rolled back over this one
    ComboContext_Init();
    Combo_ResetSharedResourceWatermarks();
    if (fillRule) {
        CVarSetInteger(fullWalletsKey, 1);
    } else {
        CVarClear(fullWalletsKey);
    }
    const int gen = Rando_HeadlessSeedTest(seed);
    CWGD_CHECK(gen == 0, "fill %d: the paired OoT generation failed with MM's Start With Child's Wallet on",
               fillRule ? 1 : 0);
    const int mmHalf = gen == 0 ? MM_Rando_HeadlessPairedHalf() : -1;
    CWGD_CHECK(mmHalf == 0, "fill %d: MM's creation-time half did not produce a rando world", fillRule ? 1 : 0);
    if (gen == 0 && mmHalf == 0) {
        // MM's live save is the new half's (read before OoT's tail touches the live buffer).
        const int startFrozen = MM_CwgTest_StartOptionFrozen();
        const int shuffleFrozen = MM_CwgTest_OptionFrozen();
        const int held = MM_CwgTest_Held();
        const int hasWallet = MM_Combo_HasWallet();
        const int rupees = MM_CwgTest_Rupees();
        const int acc = MM_CwgTest_Accumulator();
        const bool marker = Combo_ComboOwnChildWallets();
        const bool fillFrozen = Combo_SharedWalletFillRule();
        const ComboSingleBagReport bag = *Combo_SingleBag_LastReport();
        int placed = 0;
        for (GameId host : { GAME_OOT, GAME_MM }) {
            for (int i = 0; i < Combo_Logic_PlacementCount(host); i++) {
                ComboLogicPlacement p;
                if (Combo_Logic_PlacementAt(host, i, &p) && p.item.originGame == (uint8_t)GAME_MM &&
                    p.item.id == kChild) {
                    placed++;
                }
            }
        }
        printf("[TEST] mm-start-child-wallet-world: fill rule %d (frozen %d): start frozen %d, shuffle frozen %d, held "
               "%d, has wallet %d, rupees %d, accumulator %d, marker %d, goal proven %d; MM's Child's Wallet placed "
               "%d time(s) (want 1 1 1 1 0 0 0 1 0)\n",
               fillRule ? 1 : 0, fillFrozen ? 1 : 0, startFrozen, shuffleFrozen, held, hasWallet, rupees, acc,
               marker ? 1 : 0, bag.fill.goalProven ? 1 : 0, placed);
        CWGD_CHECK(bag.status == RSBS_COMBO_LOGIC_OK && bag.fill.goalProven,
                   "fill %d: the single-bag fill did not prove the GOAL with MM's Child's Wallet started",
                   fillRule ? 1 : 0);
        CWGD_CHECK(fillFrozen == fillRule, "fill %d: the pair froze the Fill Wallets rule %d", fillRule ? 1 : 0,
                   fillFrozen ? 1 : 0);
        CWGD_CHECK(startFrozen == 1 && shuffleFrozen == 1,
                   "fill %d: MM's half froze Start With Child's Wallet %d and Shuffle Child's Wallet %d; want 1 and 1",
                   fillRule ? 1 : 0, startFrozen, shuffleFrozen);
        CWGD_CHECK(held == 1 && hasWallet == 1,
                   "fill %d: MM's half was born holding its Child's Wallet %d (has wallet %d); want 1 and 1",
                   fillRule ? 1 : 0, held, hasWallet);
        CWGD_CHECK(rupees == 0 && acc == 0,
                   "fill %d: MM's half was born with %d rupees and %d pending; want the shuffle-off world's 0 and 0",
                   fillRule ? 1 : 0, rupees, acc);
        CWGD_CHECK(!marker, "fill %d: the creation froze the own-child-wallets marker for a started wallet",
                   fillRule ? 1 : 0);
        CWGD_CHECK(placed == 0, "fill %d: MM's Child's Wallet was placed %d time(s); a started wallet leaves the pool",
                   fillRule ? 1 : 0, placed);
        CWGD_CHECK(OoT_Creation_FinishPairedHalf(0) >= 0, "fill %d: OoT's side of the creation tail did not finish",
                   fillRule ? 1 : 0);
    }
    Combo_SingleBag_Forget();
    ComboContext_Init();
}

} // namespace

TestResult MMStartChildWalletWorld_Run(void) {
    printf("[TEST] mm-start-child-wallet-world: with Majora's Mask's Shuffle Child's Wallet and Start With Child's "
           "Wallet on, a paired world is beatable, MM is born holding its Child's Wallet with no rupees and no pending "
           "fill, no own-child-wallets marker is frozen, and the wallet is placed nowhere (#1900)\n");
    sCwgdFailures = 0;
    const char* shuffleKey = MM_CwgTest_OptionKey();
    const char* startKey = MM_CwgTest_StartOptionKey();
    const char* fullWalletsKey = OoT_Rando_TestFullWalletsCVar();
    if (shuffleKey == nullptr || startKey == nullptr || fullWalletsKey == nullptr || fullWalletsKey[0] == '\0' ||
        MM_CwgTest_Id(0) < 0) {
        printf("[TEST] FAIL: mm-start-child-wallet-world needs the single-exe OoT and MM seams\n");
        return TEST_FAIL;
    }
    const uint16_t kChild = (uint16_t)MM_CwgTest_Id(0);
    CVarSetInteger(shuffleKey, 1);
    CVarSetInteger(startKey, 1);
    CwgdStartWorldOnce("RSBS1900STARTWALLET", false, fullWalletsKey, kChild);
    CwgdStartWorldOnce("RSBS1900STARTWALLET", true, fullWalletsKey, kChild);
    CVarClear(fullWalletsKey);
    CVarClear(startKey);
    CVarClear(shuffleKey);
    Combo_SingleBag_Forget();
    ComboContext_Init();
    printf("[TEST] mm-start-child-wallet-world: %s\n", sCwgdFailures == 0 ? "PASS" : "FAIL");
    return sCwgdFailures == 0 ? TEST_PASS : TEST_FAIL;
}

TestResult SharedChildWalletWorld_Run(void) {
    printf("[TEST] shared-child-wallet-world: with the Shared Child's Wallet rule on, a paired world turns both games' "
           "Shuffle Child's Wallet on (OoT's start zeroed, its CVars untouched), freezes the rule with no split "
           "marker, arms the pair's possession slot, is beatable, and pools no MM Child's Wallet (#1702 C5)\n");
    sCwgdFailures = 0;
    const char* mmKey = MM_CwgTest_OptionKey();
    const char* startKey = OoT_Rando_TestStartingWalletCVar();
    const char* mmStartKey = MM_CwgTest_StartOptionKey(); // #1900
    if (mmKey == nullptr || startKey == nullptr || startKey[0] == '\0' || mmStartKey == nullptr ||
        MM_CwgTest_Id(0) < 0) {
        printf("[TEST] FAIL: shared-child-wallet-world needs the single-exe OoT and MM seams\n");
        return TEST_FAIL;
    }
    const uint16_t kChild = (uint16_t)MM_CwgTest_Id(0);
    Combo_SingleBag_Forget(); // no earlier creation is rolled back over this one
    ComboContext_Init();
    Combo_ComboItemRules2RevealForTest(RSBS_XITEM2_REVEAL_NONE); // the production mask
    // The rule's key on; MM's own option and OoT's own shuffle OFF (the rule turns
    // both on); a starting Adult's Wallet the generation must zero, not the CVar.
    CVarClear(mmKey);
    CVarSetInteger(startKey, 1);
    // #1900: MM's Start With Child's Wallet key on as well: the rule decides, so MM's
    // half resolves it off (ResolveProfileValues step 4) and the world is C5's.
    CVarSetInteger(mmStartKey, 1);
    CWGD_CHECK(Combo_ComboSettingSet(COMBO_SETTING_SHARED_CHILD_WALLET, 1) == 1,
               "the writer refused the Shared Child's Wallet key");
    const int gen = Rando_HeadlessSeedTest("RSBS1702C5WALLET");
    CWGD_CHECK(gen == 0, "the paired OoT generation failed under the Shared Child's Wallet rule");
    int startingWallet = -1;
    const int ootShuffles = gen == 0 ? OoT_Rando_TestGeneratedChildWalletOptions(&startingWallet) : -1;
    const int startCVar = CVarGetInteger(startKey, -1);
    const bool frozen0x20 = Combo_ComboChildWalletShuffled();
    const bool frozenRule = Combo_ComboCrossItemRule2(RSBS_XITEM2_SHARED_CHILD_WALLET);
    const bool marker = Combo_ComboOwnChildWallets();
    const uint32_t armed = Combo_SharedPossessionArmed() & (uint32_t)RSBS_XFAMILY_SLOT_CHILD_WALLET;
    printf("[TEST] shared-child-wallet-world: OoT generated Shuffle Child's Wallet %d, starting wallet %d, its CVar "
           "%d; frozen 0x20 %d, rule %d, marker %d, possession armed %08X (expected 1 0 1; 1 1 0 00000200)\n",
           ootShuffles, startingWallet, startCVar, frozen0x20 ? 1 : 0, frozenRule ? 1 : 0, marker ? 1 : 0,
           (unsigned)armed);
    CWGD_CHECK(ootShuffles == 1 && startingWallet == 0,
               "OoT's generation did not turn its Shuffle Child's Wallet on with the start zeroed (%d, %d)",
               ootShuffles, startingWallet);
    CWGD_CHECK(startCVar == 1, "the generation wrote OoT's Start with Wallet Upgrade CVar (%d, want the player's 1)",
               startCVar);
    CWGD_CHECK(frozen0x20 && frozenRule && !marker && armed == (uint32_t)RSBS_XFAMILY_SLOT_CHILD_WALLET,
               "the frozen record is not the rule's: 0x20 %d, rule %d, marker %d, armed %08X", frozen0x20 ? 1 : 0,
               frozenRule ? 1 : 0, marker ? 1 : 0, (unsigned)armed);
    const int mmHalf = gen == 0 ? MM_Rando_HeadlessPairedHalf() : -1;
    CWGD_CHECK(mmHalf == 0, "MM's creation-time half did not produce a rando world");
    if (gen == 0 && mmHalf == 0) {
        // MM's live save is the new half's (read before OoT's tail touches the live buffer).
        const int optionFrozen = MM_CwgTest_OptionFrozen();
        const int bornGated = MM_Combo_WalletGated();
        const int mmOptionCVar = CVarGetInteger(mmKey, -1);
        const int startFrozen = MM_CwgTest_StartOptionFrozen(); // #1900
        const ComboSingleBagReport bag = *Combo_SingleBag_LastReport();
        int childPlaced = 0;
        int walletCopies = 0;
        for (GameId host : { GAME_OOT, GAME_MM }) {
            for (int i = 0; i < Combo_Logic_PlacementCount(host); i++) {
                ComboLogicPlacement p;
                if (!Combo_Logic_PlacementAt(host, i, &p)) {
                    continue;
                }
                if (p.item.originGame == (uint8_t)GAME_MM && p.item.id == kChild) {
                    childPlaced++;
                }
                if (Combo_ItemClassSharedKind(p.item) == (uint8_t)RSBS_SHARED_RES_WALLET_TIER) {
                    walletCopies++;
                }
            }
        }
        printf("[TEST] shared-child-wallet-world: MM's option frozen %d (its CVar %d), born gated %d, goal proven %d; "
               "MM's own Child's Wallet placed %d time(s); %d wallet-tier copies placed (expected 1 -1 1 1; 0 3)\n",
               optionFrozen, mmOptionCVar, bornGated, bag.fill.goalProven ? 1 : 0, childPlaced, walletCopies);
        CWGD_CHECK(bag.status == RSBS_COMBO_LOGIC_OK && bag.fill.goalProven,
                   "the single-bag fill did not prove the GOAL under the Shared Child's Wallet rule");
        CWGD_CHECK(optionFrozen == 1 && bornGated == 1 && mmOptionCVar == -1,
                   "MM's half froze its option %d (CVar %d) and was born gated %d; want 1 (CVar unset) and 1",
                   optionFrozen, mmOptionCVar, bornGated);
        CWGD_CHECK(childPlaced == 0,
                   "MM's own Child's Wallet was placed %d time(s): under the rule its pool carries a third Progressive "
                   "Wallet instead",
                   childPlaced);
        // #1900: the start key at 1 is locked off by the rule: the half freezes 0 (and
        // the born-gated check above holds). Catches step 4's rule clause dropped.
        CWGD_CHECK(startFrozen == 0,
                   "MM's half froze Start With Child's Wallet %d under the Shared Child's Wallet rule; want 0",
                   startFrozen);
        // The trim under the rule: OoT's three Progressive Wallets (the Child's
        // Wallet first) against MM's three, equal ceilings, trimmed to ONE family of
        // 3 and credited both ways (Combo_SharedQuantityTierBudget 3 / 3, default
        // pools: no Tycoon's Wallet, no Plentiful spare). Catches the family kept
        // whole (6 placed, as unequal ceilings would leave it) and a wallet copy
        // dropped from or added to either pool.
        CWGD_CHECK(walletCopies == 3,
                   "the pair placed %d wallet-tier copies; under the rule the 3 / 3 family trims to 3", walletCopies);
        CWGD_CHECK(OoT_Creation_FinishPairedHalf(0) >= 0, "OoT's side of the creation tail did not finish the pair");
    }
    Combo_ComboSettingClear(COMBO_SETTING_SHARED_CHILD_WALLET);
    CVarClear(startKey);
    CVarClear(mmKey);
    CVarClear(mmStartKey);
    Combo_ComboItemRules2RevealForTest(RSBS_XITEM2_REVEAL_NONE);
    Combo_SingleBag_Forget();
    ComboContext_Init();
    printf("[TEST] shared-child-wallet-world: %s\n", sCwgdFailures == 0 ? "PASS" : "FAIL");
    return sCwgdFailures == 0 ? TEST_PASS : TEST_FAIL;
}
