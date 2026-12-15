/**
 * @file test_chu_bag_mm.c
 * @brief Lock for #1702 stage C8: the pair's one Bombchu Bag. In a paired file
 *        created with Shared Bombchu on and OoT's Bombchu Bag not None, the
 *        creation freezes comboFlags 0x80 beside 0x40 (and the Single marker
 *        RSBS_XITEM2_CHU_BAG_SINGLE under Single); there Majora's Mask holds
 *        Bombchus only in that bag (20 / 30 / 50, Single 50), never in its Bomb
 *        Bag, and refuses them before it. Every other file, every released file
 *        included (0x40 holders with flag 81 among them), answers as before: the
 *        Bomb Bag's capacity, never gated.
 *
 * One CTest row, mm-bombchu-bag-gate (MMBombchuBagGate, redship tier, ROM-free,
 * generates nothing): gComboCtx, the RAM watermark table, MM's REAL give
 * (MM_Item_Give, Rando::GiveItem), obtainability, conversion, ammo change and
 * removal, MM's gate helpers (2s2h/Rando/WalletChuGate.h, StickNutBagGate.h),
 * MM's REAL shared shims and pickup core, through helpers that only set MM's live
 * save up and read it back (games/mm/2s2h/mm_chu_bag_test.cpp). No CVar, no
 * OTRGlobals, no PlayState.
 *
 *   (H) the decisions: MM_Combo_BombchuCapacity and MM_Combo_ChuGated in every
 *       world (unfrozen, released 0x40 with flag 81, shared Progressive at each
 *       level, shared Single);
 *   (G) the give: refused before the bag, capped by the bag after it, the Bomb
 *       Bag's cap in a released file; MM_Item_CheckObtainability likewise;
 *   (C) MM_Inventory_ChangeAmmo's cap;
 *   (O) Rando::IsItemObtainable and Rando::ConvertItem of a Bombchu pack;
 *   (K) the unshuffled chest (MM_Combo_GetItemGated) and the shelf
 *       (MM_Combo_ShelfItemLocked) answers;
 *   (B) the birth: no Bombchus in a shared file, untouched in a released one;
 *   (Y) the Bomb Bag: its give opens no Bombchus and its removal keeps them in a
 *       shared file; a released file keeps 2Ship's behaviour;
 *   (P) the pickup step: OoT's Bombchu Bag found in Termina opens the bag (flag
 *       81, the slot) and fills it (20), the fill entering the shared count;
 *   (S) the same under the Single marker: the fill is 20, not the bag's 50;
 *   (F) banked plus fill: 10 in the pool before the bag gives MM 20 and the pool
 *       30, which MM's next harvest keeps;
 *   (E) the slot on arrival: the pair's bag (pool tier 1) and no Bombchus put the
 *       Bombchu item in MM's slot with 0;
 *   (A) the source anchors, each searched inside the function it names.
 *
 * And the rando row shared-bombchu-bag-world (SharedBombchuBagWorld_Run, two
 * paired generations, shared-child-wallet-world's bring-up):
 *   (a) Shared Bombchu on, OoT's Bombchu Bag Progressive, the Balanced (Standard)
 *       pool: the goal proven, 0x80 frozen with the Single marker clear, every OoT
 *       Bombchu Bag copy credited to MM's solver through the stand-in
 *       RI_BOMBCHU_BAG and none armed by a condition or CONFINED, the pair holding
 *       exactly the copies OoT's pool made (3), and MM born with no Bombchu, no
 *       slot and no thermometer flag;
 *   (b) the Single bag, the Minimal pool, a started bag: no copy anywhere, the
 *       stand-in's start credit installed, the Single marker frozen, the goal
 *       proven, and MM's first arrival (OoT's started bag harvested) holding the
 *       bag with capacity 50.
 *
 * Linkage note: #included into test_runner.cpp at FILE SCOPE (compiled as C++),
 * after test_tycoon_wallet_mm.c; every symbol under test is C-linkage and every
 * file-local name carries the Mcbg prefix.
 */

#include "../combo_item_view.h"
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
// games/mm/2s2h/Rando/WalletChuGate.h and StickNutBagGate.h (defined in
// GameExports_SingleExe.cpp), restated because this TU includes no game header.
int MM_Combo_ChuBagShared(void);
int MM_Combo_BombchuCapacity(void);
int MM_Combo_ChuGated(void);
int MM_Combo_StickNutGiveRefused(uint8_t item);
int MM_Combo_GetItemGated(int16_t getItemId);
int MM_Combo_ShelfItemLocked(uint16_t riId);
void MM_Combo_ApplyPairedBagBirth(void);
// games/mm/2s2h/mm_chu_bag_test.cpp
void MM_McbTest_Arm(int rando, int bombBagTier, int chuFlags, int held, int ammo);
int MM_McbTest_Ammo(void);
int MM_McbTest_Held(void);
int MM_McbTest_Flags(void);
int MM_McbTest_BombAmmo(void);
int MM_McbTest_BombBagTier(void);
int MM_McbTest_ItemId(int which);
int MM_McbTest_GetItemId(int which);
int MM_McbTest_RandoId(int which);
int MM_McbTest_Give(int item);
int MM_McbTest_CheckObtainability(int item);
void MM_McbTest_ChangeAmmo(int delta);
int MM_McbTest_Obtainable(int ri);
int MM_McbTest_Convert(int ri);
void MM_McbTest_GiveRando(int ri);
void MM_McbTest_RemoveRando(int ri);
// The pickup leg (games/mm/2s2h/mm_shared_tier_test.cpp, games/oot/soh/
// oot_shared_tier_test.cpp, the OoT item table and MM's pickup core).
int MM_SharedTierTest_HostCheck(int which);
int OoT_SharedTierTest_ChuBagId(void);
int OoT_ComboLogic_TestEnsureItemTableTransient(void);
void MM_ForeignItem_TestResetPending(void);
int MM_Rando_Foreign_RecordPickup(uint16_t randoCheckId);
void MM_HarvestSharedResources(void);
void MM_ApplySharedResources(void);
// The world row (test_runner.cpp, the games' headless seams; OoT's world copies,
// games/oot/soh/oot_shared_songs_test.cpp; OoT's live save for the simulated first
// switch, games/oot/soh/oot_shared_tier_test.cpp).
int Rando_HeadlessSeedTest(const char* seedStr);
int MM_Rando_HeadlessPairedHalf(void);
int OoT_Creation_FinishPairedHalf(int writeSpoiler);
int OoT_SharedSongsTest_WorldCopies(int rg);
void OoT_SharedTierTest_ArmLive(void);
void OoT_SharedTierTest_SetChuBagMode(int mode);
void OoT_SharedTierTest_SetChuBag(int level, int holds, int chus);
void OoT_HarvestSharedResources(void);
#ifdef __cplusplus
}
#endif

static int sMcbgFailures;

#define MCBG_CHECK(cond, ...)                         \
    do {                                              \
        if (!(cond)) {                                \
            printf("[TEST] FAIL: ");                  \
            printf(__VA_ARGS__);                      \
            printf(" (%s:%d)\n", __FILE__, __LINE__); \
            sMcbgFailures++;                          \
        }                                             \
    } while (0)

namespace {

/** The worlds the row freezes. */
enum McbgWorld {
    MCBG_UNFROZEN = 0, // a solo file: nothing frozen
    MCBG_RELEASED,     // a paired file without 0x80: 0x40 only, every released file's shape
    MCBG_SHARED,       // 0x80 beside 0x40, Progressive
    MCBG_SHARED_SINGLE // 0x80 beside 0x40, the Single marker
};

/** Freeze @p world the way the creation does (playthrough.cpp writes 0x40 with
 *  Combo_ComboSettingsApplyCreationWalletChuShuffles, 0x80 with
 *  Combo_ComboBombchuBagSharedFlagFor and the Single marker with
 *  Combo_ChuBagSingleMarkerFor), directly (no Generate); watermarks, the outbox
 *  and the pending gives dropped. */
void McbgFreeze(McbgWorld world) {
    ComboContext_Init();
    Combo_ResetSharedResourceWatermarks();
    Combo_ClearSharedItemOutbox();
    MM_ForeignItem_TestResetPending();
    Combo_ClearForeignPlacements();
    if (world == MCBG_UNFROZEN) {
        return;
    }
    gComboCtx.sourceIsRando = true;
    gComboCtx.sharedRandoSeed = 0x1702C8A1u;
    gComboCtx.sharedRandoSettingsHash = 0x1702C8CAu;
    gComboCtx.mmProfileDigest = 0x1702C8D1u;
    ComboSettingsRecord rec;
    Combo_ComboSettingsDefaults(&rec);
    Combo_ComboSettingsApplyCreationWalletChuShuffles(&rec, false, true);
    const bool shared = world == MCBG_SHARED || world == MCBG_SHARED_SINGLE;
    const uint32_t rules2 = 0u;
    if (shared) {
        rec.comboFlags |= Combo_ComboBombchuBagSharedFlagFor(rules2, true);
    }
    Combo_FreezeComboSettingsEx2(&rec, NULL,
                                 rules2 | Combo_ChuBagSingleMarkerFor(rules2, shared, world == MCBG_SHARED_SINGLE));
}

const char* McbgWorldName(McbgWorld world) {
    switch (world) {
        case MCBG_UNFROZEN:
            return "unfrozen";
        case MCBG_RELEASED:
            return "released 0x40";
        case MCBG_SHARED:
            return "shared Progressive";
        default:
            return "shared Single";
    }
}

int McbgPool(uint8_t kind) {
    uint16_t value = 0;
    if (!Combo_GetSharedResource(kind, &value)) {
        return -1;
    }
    return (int)value;
}

SharedItem McbgItem(GameId origin, int id) {
    SharedItem item;
    item.originGame = (uint8_t)origin;
    item.flags = 0;
    item.id = (uint16_t)id;
    return item;
}

/** The text of @p rel under the checkout, or "" when it cannot be read. */
std::string McbgReadSource(const char* rel) {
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
std::string McbgBody(const std::string& text, const char* signature) {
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
bool McbgBefore(const std::string& body, const char* first, const char* then) {
    const size_t a = body.find(first);
    if (a == std::string::npos) {
        return false;
    }
    return then == nullptr || body.find(then, a) != std::string::npos;
}

/** What one pickup of OoT's Bombchu Bag in Termina left behind. */
struct McbgPickup {
    int recorded;
    int flags;
    int held;
    int ammo;
    int tier;
    int count;
    int countAfterHarvest;
};

/** OoT's Bombchu Bag placed on an MM check and found by MM in @p world, with
 *  @p banked Bombchus already in the shared count (credited before MM's first
 *  harvest, as a pack found earlier would be) and MM holding the Bomb Bag at
 *  level 1, no Bombchu Bag and no Bombchus. MM's harvest and apply run first, as
 *  on arrival; after the pickup MM harvests once more (countAfterHarvest). */
McbgPickup McbgPickupOoTBag(McbgWorld world, int banked) {
    McbgPickup out = { -1, -1, -1, -1, -1, -1, -1 };
    const SharedItem ootChuBag = McbgItem(GAME_OOT, OoT_SharedTierTest_ChuBagId());
    const uint16_t host = (uint16_t)MM_SharedTierTest_HostCheck(4);
    McbgFreeze(world);
    if (Combo_SetForeignPlacement(host, ootChuBag) < 0) {
        return out;
    }
    MM_McbTest_Arm(1, 1, 0, 0, 0);
    if (banked > 0) {
        (void)Combo_CreditSharedResource((uint8_t)RSBS_SHARED_RES_BOMBCHU_COUNT, (uint16_t)banked);
    }
    MM_HarvestSharedResources();
    MM_ApplySharedResources();
    out.recorded = MM_Rando_Foreign_RecordPickup(host);
    out.flags = MM_McbTest_Flags();
    out.held = MM_McbTest_Held();
    out.ammo = MM_McbTest_Ammo();
    out.count = McbgPool((uint8_t)RSBS_SHARED_RES_BOMBCHU_COUNT);
    out.tier = McbgPool((uint8_t)RSBS_SHARED_RES_BOMBCHU_BAG_TIER);
    MM_HarvestSharedResources();
    out.countAfterHarvest = McbgPool((uint8_t)RSBS_SHARED_RES_BOMBCHU_COUNT);
    Combo_ClearForeignPlacements();
    return out;
}

int McbgCount(const std::string& text, const char* needle) {
    int n = 0;
    const size_t len = strlen(needle);
    for (size_t at = text.find(needle); at != std::string::npos; at = text.find(needle, at + len)) {
        n++;
    }
    return n;
}

// ---- the world row (shared-bombchu-bag-world) -----------------------------------------

// OoT's generation options, as SoH's settings.cpp names them (CVAR_RANDOMIZER_SETTING).
const char* const kMcbgChuBagKey = "gRandoSettings.BombchuBag";              // RSK_BOMBCHU_BAG
const char* const kMcbgItemPoolKey = "gRandoSettings.ItemPool";              // RSK_ITEM_POOL
const char* const kMcbgStartChuBagKey = "gRandoSettings.StartingBombchuBag"; // RSK_STARTING_BOMBCHU_BAG
const int kMcbgChuBagSingle = 1;                                             // RO_BOMBCHU_BAG_SINGLE
const int kMcbgChuBagProgressive = 2;                                        // RO_BOMBCHU_BAG_PROGRESSIVE
const int kMcbgItemPoolMinimal = 3;                                          // RO_ITEM_POOL_MINIMAL

/** Puts back everything the world row sets, however it is left: no world left to
 *  roll back and nothing frozen (Combo_ComboSettingClear refuses while a record is
 *  frozen, so the record goes first), OoT's three options and the Shared Bombchu key
 *  CLEARED (never stored with a default), OoT's Bombchu Bag mode stand-in back to
 *  reading the seed, and the production reveal mask. */
struct McbgWorldGuard {
    McbgWorldGuard() = default;
    McbgWorldGuard(const McbgWorldGuard&) = delete;
    McbgWorldGuard& operator=(const McbgWorldGuard&) = delete;
    ~McbgWorldGuard() {
        Combo_SingleBag_Forget();
        ComboContext_Init();
        Combo_ResetSharedResourceWatermarks();
        CVarClear(kMcbgChuBagKey);
        CVarClear(kMcbgItemPoolKey);
        CVarClear(kMcbgStartChuBagKey);
        if (Combo_ComboSettingClear(COMBO_SETTING_SHARED_BOMBCHU) != 1) {
            printf("[TEST] shared-bombchu-bag-world: the Shared Bombchu key could not be cleared\n");
        }
        OoT_SharedTierTest_SetChuBagMode(-1);
        Combo_ComboItemRules2RevealForTest(RSBS_XITEM2_REVEAL_NONE);
    }
};

/** What the coordinator's tables hold of OoT's Bombchu Bag after a fill. */
struct McbgWorldCopies {
    int rows;       // placements of {GAME_OOT, OoT's bag id}, both hosts
    int onMM;       // ... of them on an MM host
    int credited;   // ... whose far copy is {GAME_MM, the stand-in}
    int armedBy;    // ... whose item class is armed by a condition (Combo_ItemClassArmedBy != 0)
    int confined;   // ... whose disposition under the frozen OoT arming is CONFINED
    int otherFeeds; // any other placement feeding the Bombchu Bag tier
};

McbgWorldCopies McbgCountWorldCopies(uint16_t ootBag, uint16_t standIn) {
    McbgWorldCopies out = { 0, 0, 0, 0, 0, 0 };
    // Combo_SingleBag_Run's own armed word for OoT-origin rows.
    const uint32_t armedOoT = OoT_ComboLogic_ConfinementArmed() | Combo_ItemClassArmedFromFrozen((uint8_t)GAME_OOT);
    for (GameId host : { GAME_OOT, GAME_MM }) {
        for (int i = 0; i < Combo_Logic_PlacementCount(host); i++) {
            ComboLogicPlacement p;
            if (!Combo_Logic_PlacementAt(host, i, &p)) {
                continue;
            }
            const bool isBag = p.item.originGame == (uint8_t)GAME_OOT && p.item.id == ootBag;
            if (!isBag) {
                if (Combo_ItemClassSharedKind(p.item) == (uint8_t)RSBS_SHARED_RES_BOMBCHU_BAG_TIER) {
                    out.otherFeeds++;
                }
                continue;
            }
            out.rows++;
            out.onMM += host == GAME_MM ? 1 : 0;
            out.credited += (p.credit.originGame == (uint8_t)GAME_MM && p.credit.id == standIn) ? 1 : 0;
            out.armedBy += Combo_ItemClassArmedBy(p.item) != 0u ? 1 : 0;
            out.confined += Combo_Logic_ComposeDisposition(p.item, 0u, armedOoT) == RSBS_COMBO_COMPOSE_CONFINED ? 1 : 0;
        }
    }
    return out;
}

/** Is {GAME_MM, @p standIn} among the start credits in force? */
bool McbgStartCredited(uint16_t standIn) {
    for (int i = 0; i < Combo_Logic_StartCreditCount(); i++) {
        SharedItem credit;
        memset(&credit, 0, sizeof(credit));
        if (Combo_Logic_StartCreditAt(i, &credit) && credit.originGame == (uint8_t)GAME_MM && credit.id == standIn) {
            return true;
        }
    }
    return false;
}

} // namespace

TestResult MMBombchuBagGate_Run(void) {
    printf("[TEST] mm-bombchu-bag-gate: in a file that shares one Bombchu Bag Majora's Mask holds Bombchus only in "
           "that bag (20 / 30 / 50, Single 50), never in its Bomb Bag, and refuses them before it; every other file "
           "answers as before (#1702 C8)\n");
    sMcbgFailures = 0;
    if (MM_McbTest_ItemId(0) < 0) {
        printf("[TEST] FAIL: mm-bombchu-bag-gate needs the single-exe MM seams\n");
        return TEST_FAIL;
    }
    const GameId priorGame = Context_GetCurrentGame();
    const int kChu = MM_McbTest_ItemId(0);
    const int kChus10 = MM_McbTest_ItemId(1);
    const int kBombs5 = MM_McbTest_ItemId(5);
    const int kRiChu10 = MM_McbTest_RandoId(2);
    const int kRiBombBag20 = MM_McbTest_RandoId(3);
    const int kGiChus10 = MM_McbTest_GetItemId(0);
    const int kGiRupee = MM_McbTest_GetItemId(2);

    // ---- (H) The decisions -----------------------------------------------------------
    // Catches: Combo_SharedChuBagCapacityFor's Bomb Bag branch lost (the released and
    // unfrozen rows read the bag's levels), its table wrong (20 / 30 / 50), the Single
    // line answering the Progressive level, MM_Combo_ChuGated ignoring the frozen
    // marker (a released 0x40 file with flag 81 and no Bomb Bag reads gated) or the
    // tier (a held bag reads gated).
    {
        struct {
            McbgWorld world;
            int bombBag;
            int flags;
            int wantCapacity;
            int wantGated;
        } kRows[] = {
            { MCBG_UNFROZEN, 1, 0, 20, 0 },      { MCBG_UNFROZEN, 0, 0, 0, 0 },
            { MCBG_RELEASED, 2, 1, 30, 0 },      { MCBG_RELEASED, 0, 1, 0, 0 },
            { MCBG_SHARED, 3, 0, 0, 1 },         { MCBG_SHARED, 0, 1, 20, 0 },
            { MCBG_SHARED, 3, 3, 30, 0 },        { MCBG_SHARED, 1, 7, 50, 0 },
            { MCBG_SHARED_SINGLE, 3, 0, 0, 1 },  { MCBG_SHARED_SINGLE, 0, 7, 50, 0 },
            { MCBG_SHARED_SINGLE, 1, 1, 50, 0 },
        };
        for (const auto& r : kRows) {
            McbgFreeze(r.world);
            MM_McbTest_Arm(1, r.bombBag, r.flags, 0, 0);
            const int capacity = MM_Combo_BombchuCapacity();
            const int gated = MM_Combo_ChuGated();
            printf("[TEST] (H) %s, Bomb Bag %d, flags %d: capacity %d, gated %d (want %d, %d)\n",
                   McbgWorldName(r.world), r.bombBag, r.flags, capacity, gated, r.wantCapacity, r.wantGated);
            MCBG_CHECK(capacity == r.wantCapacity && gated == r.wantGated,
                       "(H) %s, Bomb Bag %d, flags %d: capacity %d gated %d, want %d %d", McbgWorldName(r.world),
                       r.bombBag, r.flags, capacity, gated, r.wantCapacity, r.wantGated);
        }
        McbgFreeze(MCBG_RELEASED);
        MCBG_CHECK(MM_Combo_ChuBagShared() == 0, "(H) a released 0x40 file reads the shared Bombchu Bag");
        McbgFreeze(MCBG_SHARED);
        MCBG_CHECK(MM_Combo_ChuBagShared() == 1, "(H) a file frozen with 0x80 does not read the shared Bombchu Bag");
    }

    // ---- (G) The give ------------------------------------------------------------------
    // Catches: the give's refusal case lines dropped (a pack lands before the bag),
    // the give's cap reading the Bomb Bag (30 with a level-2 Bomb Bag and a level-1
    // Bombchu Bag), the obtainability site reading the Bomb Bag, and a released file
    // moved (its cap must stay the Bomb Bag's 20).
    {
        McbgFreeze(MCBG_SHARED);
        MM_McbTest_Arm(1, 3, 0, 0, 0);
        const int refused = MM_McbTest_Give(kChus10);
        MCBG_CHECK(MM_Combo_StickNutGiveRefused((uint8_t)kChus10) == 1 &&
                       MM_Combo_StickNutGiveRefused((uint8_t)kChu) == 1 &&
                       MM_Combo_StickNutGiveRefused((uint8_t)kBombs5) == 0,
                   "(G) the give's refusal does not name the Bombchu items (or names bombs)");
        MCBG_CHECK(refused == kChus10 && MM_McbTest_Held() == 0 && MM_McbTest_Ammo() == 0,
                   "(G) before the bag a pack of 10 was given (returned %d, held %d, ammo %d)", refused,
                   MM_McbTest_Held(), MM_McbTest_Ammo());
        MCBG_CHECK(MM_McbTest_CheckObtainability(kChus10) == 0xFF,
                   "(G) before the bag MM_Item_CheckObtainability answers %d for a pack (want ITEM_NONE)",
                   MM_McbTest_CheckObtainability(kChus10));

        MM_McbTest_Arm(1, 2, 1, 1, 15);
        (void)MM_McbTest_Give(kChus10);
        MCBG_CHECK(MM_McbTest_Ammo() == 20 && MM_Combo_StickNutGiveRefused((uint8_t)kChus10) == 0,
                   "(G) with the bag at level 1 (Bomb Bag 2) 15 + 10 holds %d, want the bag's 20", MM_McbTest_Ammo());
        MCBG_CHECK(MM_McbTest_CheckObtainability(kChus10) != 0xFF,
                   "(G) with the bag held MM_Item_CheckObtainability refuses a pack");

        MM_McbTest_Arm(1, 0, 1, 1, 15);
        MCBG_CHECK(MM_McbTest_CheckObtainability(kChus10) != 0xFF,
                   "(G) with the bag held and no Bomb Bag MM_Item_CheckObtainability refuses a pack");

        McbgFreeze(MCBG_RELEASED);
        MM_McbTest_Arm(1, 1, 1, 1, 15);
        (void)MM_McbTest_Give(kChus10);
        MCBG_CHECK(MM_McbTest_Ammo() == 20 && MM_Combo_StickNutGiveRefused((uint8_t)kChus10) == 0,
                   "(G) a released file (Bomb Bag 1, flag 81) holds %d after 15 + 10, want the Bomb Bag's 20",
                   MM_McbTest_Ammo());
        MM_McbTest_Arm(1, 0, 1, 0, 0);
        MCBG_CHECK(MM_McbTest_CheckObtainability(kChus10) == 0xFF,
                   "(G) a released file with no Bomb Bag can obtain Bombchus (2Ship's answer is ITEM_NONE)");
    }

    // ---- (C) MM_Inventory_ChangeAmmo ---------------------------------------------------
    // Catches: the ammo change's cap reading the Bomb Bag (40 at Bomb Bag 3).
    {
        McbgFreeze(MCBG_SHARED);
        MM_McbTest_Arm(1, 3, 3, 1, 25);
        MM_McbTest_ChangeAmmo(10);
        const int level2 = MM_McbTest_Ammo();
        MM_McbTest_Arm(1, 0, 7, 1, 45);
        MM_McbTest_ChangeAmmo(10);
        const int level3 = MM_McbTest_Ammo();
        McbgFreeze(MCBG_RELEASED);
        MM_McbTest_Arm(1, 1, 1, 1, 15);
        MM_McbTest_ChangeAmmo(10);
        const int released = MM_McbTest_Ammo();
        printf("[TEST] (C) +10: shared level 2 from 25 %d, level 3 from 45 %d, released Bomb Bag 1 from 15 %d (want "
               "30, 50, 20)\n",
               level2, level3, released);
        MCBG_CHECK(level2 == 30 && level3 == 50 && released == 20,
                   "(C) MM_Inventory_ChangeAmmo capped at %d / %d / %d, want 30 / 50 / 20", level2, level3, released);
    }

    // ---- (O) Obtainability and conversion -----------------------------------------------
    // Catches: IsItemObtainable's Bombchu lines reading the Bomb Bag (a pack obtainable
    // with Bomb Bag 3 and no bag, or junk with the bag and no Bomb Bag).
    {
        McbgFreeze(MCBG_SHARED);
        MM_McbTest_Arm(1, 3, 0, 0, 0);
        const int before = MM_McbTest_Obtainable(kRiChu10);
        const int converted = MM_McbTest_Convert(kRiChu10);
        MM_McbTest_Arm(1, 0, 1, 1, 0);
        const int after = MM_McbTest_Obtainable(kRiChu10);
        McbgFreeze(MCBG_RELEASED);
        MM_McbTest_Arm(1, 1, 0, 0, 0);
        const int released = MM_McbTest_Obtainable(kRiChu10);
        MM_McbTest_Arm(1, 0, 1, 0, 0);
        const int releasedNoBag = MM_McbTest_Obtainable(kRiChu10);
        printf("[TEST] (O) RI_BOMBCHU_10 obtainable: shared before the bag %d (converts to %d), after %d; released "
               "Bomb Bag 1 %d, no Bomb Bag %d (want 0, junk, 1, 1, 0)\n",
               before, converted, after, released, releasedNoBag);
        MCBG_CHECK(before == 0 && converted != kRiChu10 && after == 1 && released == 1 && releasedNoBag == 0,
                   "(O) RI_BOMBCHU_10: %d / %d / %d / %d (converted %d)", before, after, released, releasedNoBag,
                   converted);
    }

    // ---- (K) The chest and the shelf ------------------------------------------------------
    // Catches: MM_Combo_GetItemGated's or MM_Combo_ShelfItemLocked's Bombchu case lines
    // dropped, or answering in a released file.
    {
        const McbgWorld kWorlds[] = { MCBG_SHARED, MCBG_RELEASED };
        for (const McbgWorld world : kWorlds) {
            McbgFreeze(world);
            const int wantGated = world == MCBG_SHARED ? 1 : 0;
            MM_McbTest_Arm(1, 3, 0, 0, 0);
            const int chest = MM_Combo_GetItemGated((int16_t)kGiChus10);
            const int chestOne = MM_Combo_GetItemGated((int16_t)MM_McbTest_GetItemId(1));
            const int rupee = MM_Combo_GetItemGated((int16_t)kGiRupee);
            const int shelf = MM_Combo_ShelfItemLocked((uint16_t)kRiChu10);
            const int shelfOne = MM_Combo_ShelfItemLocked((uint16_t)MM_McbTest_RandoId(0));
            const int bombShelf = MM_Combo_ShelfItemLocked((uint16_t)MM_McbTest_RandoId(5));
            MM_McbTest_Arm(1, 3, 1, 1, 5);
            const int chestHeld = MM_Combo_GetItemGated((int16_t)kGiChus10);
            const int shelfHeld = MM_Combo_ShelfItemLocked((uint16_t)kRiChu10);
            printf("[TEST] (K) %s: chest %d / %d, shelf %d / %d before the bag, %d / %d held; rupee %d, bombs %d\n",
                   McbgWorldName(world), chest, chestOne, shelf, shelfOne, chestHeld, shelfHeld, rupee, bombShelf);
            MCBG_CHECK(chest == wantGated && chestOne == wantGated && shelf == wantGated && shelfOne == wantGated &&
                           chestHeld == 0 && shelfHeld == 0 && rupee == 0 && bombShelf == 0,
                       "(K) %s: the chest / shelf answers are wrong", McbgWorldName(world));
        }
    }

    // ---- (B) The birth ------------------------------------------------------------------
    // Catches: the birth's Bombchu block dropped (a shared half born holding 10) or
    // ungated (a released half loses its Bombchus).
    {
        McbgFreeze(MCBG_SHARED);
        MM_McbTest_Arm(1, 1, 0, 1, 10);
        MM_Combo_ApplyPairedBagBirth();
        const int sharedHeld = MM_McbTest_Held();
        const int sharedAmmo = MM_McbTest_Ammo();
        McbgFreeze(MCBG_RELEASED);
        MM_McbTest_Arm(1, 1, 0, 1, 10);
        MM_Combo_ApplyPairedBagBirth();
        printf("[TEST] (B) birth: shared held %d ammo %d; released held %d ammo %d (want 0 0, 1 10)\n", sharedHeld,
               sharedAmmo, MM_McbTest_Held(), MM_McbTest_Ammo());
        MCBG_CHECK(sharedHeld == 0 && sharedAmmo == 0 && MM_McbTest_Held() == 1 && MM_McbTest_Ammo() == 10,
                   "(B) the birth's Bombchu answers are wrong");
    }

    // ---- (Y) The Bomb Bag ----------------------------------------------------------------
    // Catches: Rando::GiveItem's Bomb Bag case opening Bombchus in a shared file (the
    // slot and 20), RemoveItem's first Bomb Bag deleting the pair's Bombchus, and
    // either change reaching a released file (2Ship opens and deletes them there).
    {
        McbgFreeze(MCBG_SHARED);
        MM_McbTest_Arm(1, 0, 0, 0, 0);
        MM_McbTest_GiveRando(kRiBombBag20);
        const int sharedTier = MM_McbTest_BombBagTier();
        const int sharedBombs = MM_McbTest_BombAmmo();
        const int sharedHeld = MM_McbTest_Held();
        const int sharedAmmo = MM_McbTest_Ammo();
        MM_McbTest_Arm(1, 1, 1, 1, 7);
        MM_McbTest_RemoveRando(kRiBombBag20);
        const int sharedKept = MM_McbTest_Held();
        McbgFreeze(MCBG_RELEASED);
        MM_McbTest_Arm(1, 0, 0, 0, 0);
        MM_McbTest_GiveRando(kRiBombBag20);
        const int releasedHeld = MM_McbTest_Held();
        const int releasedAmmo = MM_McbTest_Ammo();
        MM_McbTest_Arm(1, 1, 1, 1, 7);
        MM_McbTest_RemoveRando(kRiBombBag20);
        const int releasedKept = MM_McbTest_Held();
        printf("[TEST] (Y) Bomb Bag give: shared tier %d bombs %d, chus held %d ammo %d; released chus held %d ammo "
               "%d. Removal keeps chus: shared %d, released %d (want 1 20 0 0, 1 20, 1 0)\n",
               sharedTier, sharedBombs, sharedHeld, sharedAmmo, releasedHeld, releasedAmmo, sharedKept, releasedKept);
        MCBG_CHECK(sharedTier == 1 && sharedBombs == 20 && sharedHeld == 0 && sharedAmmo == 0,
                   "(Y) in a shared file the Bomb Bag opened Bombchus (held %d, ammo %d) or lost its bombs (%d)",
                   sharedHeld, sharedAmmo, sharedBombs);
        MCBG_CHECK(releasedHeld == 1 && releasedAmmo == 20,
                   "(Y) a released file's Bomb Bag no longer opens Bombchus (held %d, ammo %d)", releasedHeld,
                   releasedAmmo);
        MCBG_CHECK(sharedKept == 1 && releasedKept == 0,
                   "(Y) the first Bomb Bag's removal: shared kept %d (want 1), released kept %d (want 0)", sharedKept,
                   releasedKept);
    }

    // ---- (P) The pickup step --------------------------------------------------------------
    // OoT's Bombchu Bag placed on an MM check, found by MM in a shared file. Catches:
    // the fill call removed (0 Bombchus), the fill read as Single's under Progressive
    // and a fill that does not enter the shared count.
    {
        MCBG_CHECK(OoT_ComboLogic_TestEnsureItemTableTransient() == 0, "(P) OoT's item table is not available");
        const McbgPickup r = McbgPickupOoTBag(MCBG_SHARED, 0);
        printf("[TEST] (P) OoT's Bombchu Bag found in Termina: pickup %d, flags %d, held %d, ammo %d, pool tier %d, "
               "pool count %d (want 1, 1, 1, 20, 1, 20)\n",
               r.recorded, r.flags, r.held, r.ammo, r.tier, r.count);
        MCBG_CHECK(r.recorded == 1 && r.flags == 1 && r.tier == 1, "(P) the step: pickup %d, flags %d, tier %d",
                   r.recorded, r.flags, r.tier);
        MCBG_CHECK(r.held == 1 && r.ammo == 20 && r.count == 20,
                   "(P) the bag's fill: held %d, ammo %d, shared count %d, want 1, 20, 20", r.held, r.ammo, r.count);
    }

    // ---- (S) The pickup step under Single ---------------------------------------------------
    // The same find in a file frozen with the Single marker: the fill is SoH's first
    // Single bag's 20, held in a bag of 50. Catches the fill read as the capacity
    // under Single (`Combo_ComboChuBagSingle() ? 20u : ...` in MM_FillChuBagAfterStep
    // dropped or inverted: MM and the pool would hold 50).
    {
        const McbgPickup r = McbgPickupOoTBag(MCBG_SHARED_SINGLE, 0);
        printf("[TEST] (S) OoT's Single Bombchu Bag found in Termina: pickup %d, flags %d, held %d, ammo %d, pool "
               "tier %d, pool count %d (want 1, 1, 1, 20, >=1, 20)\n",
               r.recorded, r.flags, r.held, r.ammo, r.tier, r.count);
        MCBG_CHECK(r.recorded == 1 && (r.flags & 1) != 0 && r.tier >= 1 && r.held == 1 && r.ammo == 20 && r.count == 20,
                   "(S) the Single bag's fill: pickup %d, flags %d, tier %d, held %d, ammo %d, shared count %d, want "
                   "1, 1, >=1, 1, 20, 20",
                   r.recorded, r.flags, r.tier, r.held, r.ammo, r.count);
    }

    // ---- (F) Banked Bombchus plus the fill ----------------------------------------------------
    // 10 Bombchus in the shared count before the bag (a pack found in Ocarina of Time,
    // or banked by MM's give before the gate): MM holds none on arrival (capacity 0),
    // the bag's step gives MM its 20 and the pool keeps 10 + 20 = 30, and MM's next
    // harvest does not take the 10 away. Catches the fill written over MM's ammo
    // instead of credited to the pool (`AMMO = max(AMMO, fill)` or a raw pool write
    // of 20: the pool would read 10 or 20, not 30), and a harvest that refunds or
    // drops the banked part.
    {
        const McbgPickup r = McbgPickupOoTBag(MCBG_SHARED, 10);
        printf("[TEST] (F) 10 banked, then OoT's Bombchu Bag found in Termina: pickup %d, held %d, ammo %d, pool "
               "count %d, after MM's harvest %d (want 1, 1, 20, 30, 30)\n",
               r.recorded, r.held, r.ammo, r.count, r.countAfterHarvest);
        MCBG_CHECK(r.recorded == 1 && r.held == 1 && r.ammo == 20 && r.count == 30 && r.countAfterHarvest == 30,
                   "(F) banked plus fill: pickup %d, held %d, ammo %d, pool %d then %d, want 1, 1, 20, 30, 30",
                   r.recorded, r.held, r.ammo, r.count, r.countAfterHarvest);
    }

    // ---- (E) The slot on arrival --------------------------------------------------------------
    // The pair already holds the bag (pool tier 1, raised by Ocarina of Time's harvest)
    // and no Bombchus; MM arrives without it. MM's apply raises flag 81 and puts the
    // Bombchu item in its slot with 0 Bombchus, as OoT shows an empty bag. Catches the
    // apply's `MM_EnsureInventoryItem(ITEM_BOMBCHU); // #1702 C8: the bag is the slot`
    // removed: the count's apply only fills the slot for a nonzero count, so the slot
    // would stay empty (Held 0).
    {
        McbgFreeze(MCBG_SHARED);
        MM_McbTest_Arm(1, 1, 0, 0, 0);
        Combo_HarvestSharedResource(GAME_OOT, (uint8_t)RSBS_SHARED_RES_BOMBCHU_BAG_TIER, 1u);
        MM_ApplySharedResources();
        const int flags = MM_McbTest_Flags();
        const int held = MM_McbTest_Held();
        const int ammo = MM_McbTest_Ammo();
        const int tier = McbgPool((uint8_t)RSBS_SHARED_RES_BOMBCHU_BAG_TIER);
        printf("[TEST] (E) arrival with the pair's bag at tier 1 and no Bombchus: pool tier %d, flags %d, held %d, "
               "ammo %d (want 1, 1, 1, 0)\n",
               tier, flags, held, ammo);
        MCBG_CHECK(tier == 1 && flags == 1 && held == 1 && ammo == 0,
                   "(E) the slot on arrival: pool tier %d, flags %d, held %d, ammo %d, want 1, 1, 1, 0", tier, flags,
                   held, ammo);
    }

    // ---- (A) The source anchors ----------------------------------------------------------
    // Each call site that is not reached above (the HUD, the pause screen, the vanilla
    // shelf, the cheat, the tracker, the logic, the stand-in registrar, the foreign
    // shelves), searched inside the function it names.
    {
        const std::string give = McbgReadSource("games/mm/src/code/z_parameter.c");
        const std::string girla = McbgReadSource("games/mm/src/overlays/actors/ovl_En_GirlA/z_en_girla.c");
        const std::string kaleido =
            McbgReadSource("games/mm/src/overlays/kaleido_scope/ovl_kaleido_scope/z_kaleido_item.c");
        const std::string cheat = McbgReadSource("games/mm/2s2h/Enhancements/Cheats/Infinite.cpp");
        const std::string adapter = McbgReadSource("games/mm/2s2h/Rando/ItemAdapterSingleExe.cpp");
        const std::string logicH = McbgReadSource("games/mm/2s2h/Rando/Logic/Logic.h");
        const std::string central = McbgReadSource("games/mm/2s2h/Rando/Logic/Regions/Central.cpp");
        const std::string engine = McbgReadSource("games/mm/2s2h/Rando/ComboLogicEngineSingleExe.cpp");
        const std::string mmForeign = McbgReadSource("games/mm/2s2h/Rando/Foreign.cpp");
        const std::string mmExports = McbgReadSource("games/mm/2s2h/GameExports_SingleExe.cpp");
        const std::string ootForeign =
            McbgReadSource("games/oot/soh/Enhancements/randomizer/ForeignItemsSingleExe.cpp");
        MCBG_CHECK(!give.empty() && !girla.empty() && !kaleido.empty() && !cheat.empty() && !adapter.empty() &&
                       !logicH.empty() && !central.empty() && !engine.empty() && !mmForeign.empty() &&
                       !mmExports.empty() && !ootForeign.empty(),
                   "(A) the checkout's sources could not be read (RSBS_SOURCE_DIR)");
        // The HUD's full colour, both draws.
        MCBG_CHECK(McbgBefore(McbgBody(give, "void Interface_Dpad_DrawAmmoCount(PlayState* play, s16 button, s16 "
                                             "alpha) {"),
                              "((i == ITEM_BOMBCHU) && (AMMO(i) == MM_CHU_CAPACITY()))", nullptr) &&
                       McbgBefore(McbgBody(give, "void MM_Interface_DrawAmmoCount(PlayState* play, s16 button, s16 "
                                                 "alpha) {"),
                                  "((i == ITEM_BOMBCHU) && (AMMO(i) == MM_CHU_CAPACITY()))", nullptr),
                   "(A) a HUD ammo draw does not read the Bombchu capacity");
        MCBG_CHECK(McbgCount(give, "#define MM_CHU_CAPACITY() MM_Combo_BombchuCapacity()") == 1,
                   "(A) z_parameter.c's MM_CHU_CAPACITY is not MM_Combo_BombchuCapacity in single-exe");
        // The pause screen's full colour.
        MCBG_CHECK(McbgBefore(kaleido, "#define MM_CHU_CAPACITY() MM_Combo_BombchuCapacity()", nullptr) &&
                       McbgBefore(McbgBody(kaleido, "void MM_KaleidoScope_DrawAmmoCount("),
                                  "((item == ITEM_BOMBCHU) && (AMMO(item) == MM_CHU_CAPACITY()))", nullptr),
                   "(A) the pause screen's ammo draw does not read the Bombchu capacity");
        // The vanilla Bombchu shelf: shown and refused before the bag, full at its capacity.
        const std::string canBuy = McbgBody(girla, "s32 EnGirlA_CanBuyBombchus(PlayState* play, EnGirlA* this) {");
        MCBG_CHECK(McbgBefore(girla, "#define MM_CHU_CAPACITY() MM_Combo_BombchuCapacity()", nullptr) &&
                       McbgBefore(canBuy, "if (MM_CHU_CAPACITY() == 0) {", "CANBUY_RESULT_CANNOT_GET_NOW") &&
                       McbgBefore(canBuy, "if (AMMO(ITEM_BOMBCHU) >= MM_CHU_CAPACITY()) {", "CANBUY_RESULT_NO_ROOM"),
                   "(A) EnGirlA_CanBuyBombchus does not read the Bombchu capacity");
        // The Infinite Consumables cheat.
        MCBG_CHECK(McbgBefore(McbgBody(cheat, "static s16 MM_InfiniteConsumables_BombchuTarget() {"),
                              "return (s16)MM_Combo_BombchuCapacity();", nullptr) &&
                       McbgCount(cheat, "AMMO(ITEM_BOMBCHU) = MM_InfiniteConsumables_BombchuTarget();") == 1,
                   "(A) the Infinite Consumables cheat does not fill Bombchus to their capacity");
        // The tracker's Bombchu maximum.
        MCBG_CHECK(McbgBefore(McbgBody(adapter, "int MMItemChuCapacity(const SaveContext* src) {"),
                              "Combo_SharedChuBagCapacityFor(MM_Combo_ChuBagShared() != 0", nullptr) &&
                       McbgCount(adapter, ": (def.kind == MMRK_SLOT_BOMBCHU) ? MMItemChuCapacity(src)") == 1,
                   "(A) the item view's Bombchu maximum is not the Bombchu capacity");
        // The transport's capacity (MM_AmmoCapacity's tier-less row).
        MCBG_CHECK(McbgBefore(McbgBody(mmExports, "static uint16_t MM_AmmoCapacity(const MMSharedAmmo* row) {"),
                              "return (uint16_t)MM_Combo_BombchuCapacity();", nullptr),
                   "(A) MM_AmmoCapacity's Bombchu row does not read the Bombchu capacity");
        // MM's logic: Honey and Darling's Bombchu alternative needs the Bomb Bag to hold them.
        MCBG_CHECK(McbgCount(logicH, "#define MM_BOMBCHUS_IN_BOMB_BAG (MM_Combo_ChuBagShared() == 0)") == 1 &&
                       McbgCount(central, "(HAS_ITEM(ITEM_BOMBCHU) && MM_BOMBCHUS_IN_BOMB_BAG)") == 1,
                   "(A) Honey and Darling's Bombchu alternative is not gated on the Bomb Bag holding Bombchus");
        // The logic-only stand-in.
        MCBG_CHECK(McbgCount(engine, "Combo_RegisterSharedCreditStandIn(GAME_MM, RSBS_SHARED_RES_BOMBCHU_BAG_TIER, "
                                     "(uint16_t)RI_BOMBCHU_BAG);") == 1,
                   "(A) MM's engine does not register the Bombchu Bag stand-in");
        // The foreign shelves, both games.
        MCBG_CHECK(McbgBefore(McbgBody(mmForeign, "bool ForeignShelfItemLocked(RandoCheckId randoCheckId) {"),
                              "return MM_Combo_ChuGated() != 0;", nullptr),
                   "(A) an OoT Bombchu pack on an MM shelf is not locked before the bag");
        MCBG_CHECK(McbgBefore(McbgBody(ootForeign, "extern \"C\" uint8_t OoT_ForeignItem_BagGateKind(uint16_t rgId) {"),
                              "case RG_BOMBCHU_5:", "return (uint8_t)RSBS_SHARED_RES_BOMBCHU_BAG_TIER;") &&
                       McbgBefore(McbgBody(ootForeign, "static uint16_t OoTForeignBagGateTier(uint8_t bagKind) {"),
                                  "return INV_CONTENT(ITEM_BOMBCHU) != ITEM_NONE ? 1u : 0u;", nullptr),
                   "(A) an MM Bombchu pack on an OoT shelf is not gated on the pair's bag");
    }

    // Leave MM's live save a plain zero file for later in-process rows.
    MM_McbTest_Arm(0, 0, 0, 0, 0);
    McbgFreeze(MCBG_UNFROZEN);
    Context_SetCurrentGame(priorGame);
    if (sMcbgFailures != 0) {
        printf("[TEST] FAIL: mm-bombchu-bag-gate (%d failure(s))\n", sMcbgFailures);
        return TEST_FAIL;
    }
    printf("[TEST] PASS: mm-bombchu-bag-gate\n");
    return TEST_PASS;
}

TestResult SharedBombchuBagWorld_Run(void) {
    printf("[TEST] shared-bombchu-bag-world: with Shared Bombchu on and OoT's Bombchu Bag not None a paired world "
           "freezes one Bombchu Bag for the pair, is beatable, credits every OoT copy to Majora's Mask's solver, and a "
           "started Single bag reaches Majora's Mask with capacity 50 (#1702 C8)\n");
    sMcbgFailures = 0;
    const int standInSeam = MM_McbTest_RandoId(4); // RI_BOMBCHU_BAG
    if (standInSeam < 0 || MM_McbTest_ItemId(0) < 0) {
        printf("[TEST] FAIL: shared-bombchu-bag-world needs the single-exe OoT and MM seams\n");
        return TEST_FAIL;
    }
    // OoT's id the start credit probes, checked against OoT's own RG_PROGRESSIVE_BOMBCHU_BAG
    // from another TU (catches the export's return line).
    const uint16_t ootBag = OoT_ComboLogic_ChuBagItemId();
    printf("[TEST] shared-bombchu-bag-world: OoT's Bombchu Bag id %u, OoT's RG_PROGRESSIVE_BOMBCHU_BAG %d, MM's "
           "stand-in %d (expected the two OoT ids equal)\n",
           (unsigned)ootBag, OoT_SharedTierTest_ChuBagId(), standInSeam);
    MCBG_CHECK((int)ootBag == OoT_SharedTierTest_ChuBagId(),
               "OoT_ComboLogic_ChuBagItemId answers %u, not OoT's RG_PROGRESSIVE_BOMBCHU_BAG %d", (unsigned)ootBag,
               OoT_SharedTierTest_ChuBagId());
    McbgWorldGuard guard;
    Combo_SingleBag_Forget(); // no earlier creation is rolled back over these
    ComboContext_Init();
    Combo_ComboItemRules2RevealForTest(RSBS_XITEM2_REVEAL_NONE); // the production mask
    CVarClear(kMcbgItemPoolKey);
    CVarClear(kMcbgStartChuBagKey);
    MCBG_CHECK(Combo_ComboSettingSet(COMBO_SETTING_SHARED_BOMBCHU, 1) == 1,
               "the writer refused the Shared Bombchu key");

    // ---- (a) Progressive, the Balanced (Standard) pool, no start ------------------------
    // Expected copies, item_pool.cpp: RSK_BOMBCHU_BAG Progressive adds
    // max(0, 3 + infiniteProgressive - startBombchu) RG_PROGRESSIVE_BOMBCHU_BAG at Balanced
    // (the default RSK_ITEM_POOL, left unset), with Infinite Upgrades and the starting
    // bag at their defaults (0): 3. The trim keeps them all: the tier kind is
    // TRIM_TO_SHARED_MAX with ceilings 3 / 3 and MM pools no copy of its own, so the
    // budget is max(3, 0) = 3 (shared_items.c). Catches: the creation writer
    // (playthrough.cpp's Combo_ComboBombchuBagSharedFlagFor line: 0x80 not frozen, no
    // stand-in, no credit), the stand-in's frozen gate, a copy trimmed or confined.
    CVarSetInteger(kMcbgChuBagKey, kMcbgChuBagProgressive);
    {
        const int gen = Rando_HeadlessSeedTest("RSBS1702C8CHUBAG");
        MCBG_CHECK(gen == 0, "(a) the paired OoT generation failed with Shared Bombchu and a Progressive bag");
        const int mmHalf = gen == 0 ? MM_Rando_HeadlessPairedHalf() : -1;
        MCBG_CHECK(mmHalf == 0, "(a) MM's creation-time half did not produce a rando world");
        if (gen == 0 && mmHalf == 0) {
            // MM's live save is the new half's birth (read before anything wipes the buffer).
            const int bornAmmo = MM_McbTest_Ammo();
            const int bornHeld = MM_McbTest_Held();
            const int bornFlags = MM_McbTest_Flags();
            const bool marker = Combo_ComboBombchuBagShared();
            const bool single = Combo_ComboChuBagSingle();
            const uint16_t standIn =
                Combo_SharedCreditStandIn((uint8_t)GAME_MM, (uint8_t)RSBS_SHARED_RES_BOMBCHU_BAG_TIER);
            const ComboSingleBagReport bag = *Combo_SingleBag_LastReport();
            const McbgWorldCopies copies = McbgCountWorldCopies(ootBag, standIn);
            const int ootWorld = OoT_SharedSongsTest_WorldCopies((int)ootBag);
            const int pairCopies = (ootWorld < 0 ? 0 : ootWorld) + copies.onMM;
            printf("[TEST] (a) marker %d, Single %d, stand-in %u, goal proven %d; table rows %d (on MM %d), credited "
                   "%d, armed by a condition %d, confined %d, other tier feeds %d; OoT world copies %d, pair copies "
                   "%d; MM born with %d Bombchus, slot %d, flags %d (expected 1, 0, %d, 1; 3, -, 3, 0, 0, 0; -, 3; 0, "
                   "0, 0)\n",
                   marker ? 1 : 0, single ? 1 : 0, (unsigned)standIn, bag.fill.goalProven ? 1 : 0, copies.rows,
                   copies.onMM, copies.credited, copies.armedBy, copies.confined, copies.otherFeeds, ootWorld,
                   pairCopies, bornAmmo, bornHeld, bornFlags, standInSeam);
            MCBG_CHECK(bag.status == RSBS_COMBO_LOGIC_OK && bag.fill.goalProven,
                       "(a) the single-bag fill did not prove the GOAL (status %d)", bag.status);
            MCBG_CHECK(marker && !single,
                       "(a) the creation froze the shared bag %d and the Single marker %d; want 1, 0", marker ? 1 : 0,
                       single ? 1 : 0);
            MCBG_CHECK((int)standIn == standInSeam, "(a) the frozen stand-in is %u, want RI_BOMBCHU_BAG %d",
                       (unsigned)standIn, standInSeam);
            MCBG_CHECK(ootWorld >= 0 && pairCopies == 3,
                       "(a) the pair holds %d Bombchu Bag copies (OoT's checks %d, MM's checks %d); OoT's pool made 3",
                       pairCopies, ootWorld, copies.onMM);
            MCBG_CHECK(copies.rows == pairCopies && copies.credited == copies.rows,
                       "(a) of %d copies %d went through the bag and %d were credited to MM through the stand-in; want "
                       "every copy",
                       pairCopies, copies.rows, copies.credited);
            MCBG_CHECK(copies.armedBy == 0 && copies.confined == 0,
                       "(a) %d copies are armed by a condition and %d CONFINED; want 0 and 0 (the credit is skipped "
                       "for a confined home row)",
                       copies.armedBy, copies.confined);
            MCBG_CHECK(copies.otherFeeds == 0, "(a) %d other placements feed the Bombchu Bag tier; want 0",
                       copies.otherFeeds);
            MCBG_CHECK(bornAmmo == 0 && bornHeld == 0 && bornFlags == 0,
                       "(a) MM was born with %d Bombchus, slot %d, flags %d; want 0, 0, 0", bornAmmo, bornHeld,
                       bornFlags);
            MCBG_CHECK(OoT_Creation_FinishPairedHalf(0) >= 0, "(a) OoT's side of the creation tail did not finish");
        }
    }
    Combo_SingleBag_Forget();
    ComboContext_Init();
    Combo_ResetSharedResourceWatermarks();

    // ---- (b) Single, the Minimal pool, a started bag ----------------------------------------
    // Expected copies, item_pool.cpp: Single adds max(0, 1 - startSingle) at Minimal, and
    // starting with the bag (RSK_STARTING_BOMBCHU_BAG 1) makes startSingle 1: 0 (Shuffle
    // Merchants stays Off, so no fixed copy). starting_inventory.cpp puts the bag in OoT's
    // starting inventory, so the stand-in is a start credit (combo_single_bag.c). Catches:
    // the start-credit append (MM's chu checks unreachable, the goal or the credit lost),
    // the Single marker's writer.
    CVarSetInteger(kMcbgChuBagKey, kMcbgChuBagSingle);
    CVarSetInteger(kMcbgItemPoolKey, kMcbgItemPoolMinimal);
    CVarSetInteger(kMcbgStartChuBagKey, 1);
    {
        const int gen = Rando_HeadlessSeedTest("RSBS1702C8SINGLE");
        MCBG_CHECK(gen == 0, "(b) the paired OoT generation failed with a started Single bag");
        const int mmHalf = gen == 0 ? MM_Rando_HeadlessPairedHalf() : -1;
        MCBG_CHECK(mmHalf == 0, "(b) MM's creation-time half did not produce a rando world");
        if (gen == 0 && mmHalf == 0) {
            const int bornBombBag = MM_McbTest_BombBagTier();
            const bool marker = Combo_ComboBombchuBagShared();
            const bool single = Combo_ComboChuBagSingle();
            const uint16_t standIn =
                Combo_SharedCreditStandIn((uint8_t)GAME_MM, (uint8_t)RSBS_SHARED_RES_BOMBCHU_BAG_TIER);
            const bool started = McbgStartCredited(standIn);
            const ComboSingleBagReport bag = *Combo_SingleBag_LastReport();
            const McbgWorldCopies copies = McbgCountWorldCopies(ootBag, standIn);
            const int ootWorld = OoT_SharedSongsTest_WorldCopies((int)ootBag);
            printf("[TEST] (b) marker %d, Single %d, stand-in %u started %d (start credits %d), goal proven %d; table "
                   "rows %d, OoT world copies %d (expected 1, 1, %d 1, -, 1; 0, 0)\n",
                   marker ? 1 : 0, single ? 1 : 0, (unsigned)standIn, started ? 1 : 0, Combo_Logic_StartCreditCount(),
                   bag.fill.goalProven ? 1 : 0, copies.rows, ootWorld, standInSeam);
            MCBG_CHECK(marker && single, "(b) the creation froze the shared bag %d and the Single marker %d; want 1, 1",
                       marker ? 1 : 0, single ? 1 : 0);
            MCBG_CHECK((int)standIn == standInSeam && started,
                       "(b) the started bag's stand-in %u is not among the %d start credits", (unsigned)standIn,
                       Combo_Logic_StartCreditCount());
            MCBG_CHECK(bag.status == RSBS_COMBO_LOGIC_OK && bag.fill.goalProven,
                       "(b) the single-bag fill did not prove the GOAL with no Bombchu Bag copy (status %d)",
                       bag.status);
            MCBG_CHECK(copies.rows == 0 && ootWorld == 0 && copies.otherFeeds == 0,
                       "(b) the world holds a Bombchu Bag: %d bag rows, %d on OoT's checks, %d other feeds; OoT's "
                       "pool made 0",
                       copies.rows, ootWorld, copies.otherFeeds);
            MCBG_CHECK(OoT_Creation_FinishPairedHalf(0) >= 0, "(b) OoT's side of the creation tail did not finish");

            // MM's first arrival: OoT's suspend harvest of its started Single bag
            // (simulated: a ROM-free process creates no save, so OoT's live save holds
            // the bag the starting inventory gives, with 20 Bombchus), then MM's apply on
            // its birth (no Bombchu, no slot, no flag; the born Bomb Bag). OoT's mode is
            // stood in as Single because the armed live save is not a randomizer save.
            // Expected: Combo_SharedChuBagTierOfOoT(Single, held) = 3, MM's flags for
            // tier 3 (flag 81 among them), the slot (the tier apply's ensure), capacity
            // Combo_SharedChuBagCapacityFor(shared, Single, 3, -) = 50, and MM holding
            // min(the pool's count, 50).
            Combo_ResetSharedResourceWatermarks();
            OoT_SharedTierTest_ArmLive();
            OoT_SharedTierTest_SetChuBagMode(kMcbgChuBagSingle);
            OoT_SharedTierTest_SetChuBag(1, 1, 20);
            OoT_HarvestSharedResources();
            OoT_SharedTierTest_SetChuBagMode(-1);
            const int poolTier = McbgPool((uint8_t)RSBS_SHARED_RES_BOMBCHU_BAG_TIER);
            const int poolCount = McbgPool((uint8_t)RSBS_SHARED_RES_BOMBCHU_COUNT);
            MM_McbTest_Arm(1, bornBombBag, 0, 0, 0);
            MM_ApplySharedResources();
            const int flags = MM_McbTest_Flags();
            const int held = MM_McbTest_Held();
            const int ammo = MM_McbTest_Ammo();
            const int capacity = MM_Combo_BombchuCapacity();
            const int wantAmmo = poolCount < 0 ? 0 : (poolCount < 50 ? poolCount : 50);
            printf("[TEST] (b) first arrival: pool tier %d count %d; MM flags %d, slot %d, %d Bombchus, capacity %d "
                   "(expected 3, -; 7, 1, %d, 50)\n",
                   poolTier, poolCount, flags, held, ammo, capacity, wantAmmo);
            MCBG_CHECK(poolTier == 3, "(b) OoT's started Single bag harvested tier %d; want 3", poolTier);
            MCBG_CHECK((flags & 1) != 0 && held == 1 && capacity == 50,
                       "(b) MM's first arrival holds flags %d, slot %d, capacity %d; want flag 81, the slot, 50", flags,
                       held, capacity);
            MCBG_CHECK(ammo == wantAmmo, "(b) MM's first arrival holds %d Bombchus; want min(pool %d, 50) = %d", ammo,
                       poolCount, wantAmmo);
        }
    }

    printf("[TEST] shared-bombchu-bag-world: %s\n", sMcbgFailures == 0 ? "PASS" : "FAIL");
    return sMcbgFailures == 0 ? TEST_PASS : TEST_FAIL;
}
