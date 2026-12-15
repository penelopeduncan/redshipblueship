/**
 * @file test_shared_bombchu.c
 * @brief Lock for #1061: a bombchu pack found in the other game is CREDITED to
 *        the shared bombchu count at its pickup, never crossed, so the count
 *        rises where it is found and the other game reads it from the pool.
 *
 * CTest row SharedBombchuPickup (label "redship"), dispatch
 * "shared-bombchu-pickup". Display-free and ROM-free: gComboCtx, the RAM
 * watermark table, both games' REAL harvest and apply shims, the REAL pickup
 * cores (OoT_Rando_Foreign_RecordPickup, MM_Rando_Foreign_RecordPickup) and MM's
 * REAL arrival consumer, driven through helpers that only set each game's live
 * save up and read it back (games/oot/soh/oot_shared_bombchu_test.cpp,
 * games/mm/2s2h/mm_shared_bombchu_test.cpp).
 *
 * THE DEFECT. MM caps bombchus at its BOMB BAG capacity (0 with no bag). An MM
 * bombchu pack found in Hyrule only recorded a crossing; MM's arrival applied
 * the pool against that cap and then ran MM's own give for the pack, which
 * capped the sum again: with no bag the pack's 10 vanished and the item sat in
 * its slot with 0, and once the pool filled MM's bag every crossed pack was lost.
 *
 *   (1) OoT holds 20 (bag owned), spends 5, then picks up MM's 10-pack on an OoT
 *       check: the pool and OoT's count both read 25 at once (the harvest runs
 *       before the credit, so the 5 spent are not refunded) and no crossing is
 *       recorded;
 *   (2) the report's arrival: MM with no bomb bag holds 0 and no bombchu item,
 *       and the pool keeps its 25 through MM's harvest;
 *   (3) MM with a tier-2 bomb bag (cap 30) arrives and holds 25;
 *   (4) a crossing an older save already recorded is credited when MM redeems
 *       it, not given: the pool reads 35, MM holds its cap of 30, nothing waits
 *       in MM's give queue, and OoT's next arrival holds all 35;
 *   (5) the mirror: MM holds 30, spends 10, then picks up OoT's 10-pack on an
 *       MM check: pool 30, MM 30, and no crossing for OoT.
 *
 * THE STALE COUNT AFTER A BAG (#1160). MM holds bombchus only under a bomb bag
 * (OoTMM's MM default; 0 with none, pinned in (2)), and nothing re-read the
 * shared count when MM's bag arrived mid-visit: the vanilla Bomb Shop bag's give
 * fills bombs only, and the #1122 step for OoT's bag found in Termina re-applied
 * the bomb row alone, so MM showed 0 bombchus until the next arrival.
 *
 *   (6) pool 25, MM arrives with no bag (0, no item), then buys the Bomb Shop's
 *       bag (MM_Item_Give(ITEM_BOMB_BAG_20)): MM holds 20 with the item at once,
 *       and MM's harvest leaves the pool at 25;
 *   (7) the same arrival, then OoT's Progressive Bomb Bag is found in Termina
 *       (MM_CreditSharedPickup): MM holds 20 with the item at once, pool 25;
 *   (8) Hyrule names MM's counted packs by their count, as OoTMM does: "1
 *       Bombchu", "5 Bombchus", "10 Bombchus", with no article (MM's own text and
 *       the hint describer keep MM's names).
 *
 * ONE BOMBCHU BAG FOR THE PAIR (#1702 C8). In a file frozen with comboFlags 0x80
 * MM holds Bombchus only in the pair's Bombchu Bag, never in its Bomb Bag:
 *
 *   (C8a) MM with a level-3 Bomb Bag (40) and no Bombchu Bag picks up OoT's 10-pack:
 *         the pool banks 10, MM holds none and no slot, nothing crosses, and MM's
 *         harvest keeps the 10;
 *   (C8b) once the pair holds the bag at level 1 (20) and the pool holds 30, MM's
 *         arrival holds 20, the bag's capacity, not the 30 its Bomb Bag would let it
 *         hold, with the slot and flag 81, and MM's harvest keeps the pool at 30.
 */

#include <stdio.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif
void OoT_SharedBombchuTest_ArmLive(int count);
void OoT_SharedBombchuTest_SetCount(int count);
int OoT_SharedBombchuTest_Count(void);
int OoT_SharedBombchuTest_PackId(void);
void MM_SharedBombchuTest_ArmLive(int bombBagTier, int count);
void MM_SharedBombchuTest_SetCount(int count);
int MM_SharedBombchuTest_Count(void);
int MM_SharedBombchuTest_HasItem(void);
int MM_SharedBombchuTest_Capacity(void);
int MM_SharedBombchuTest_PackId(void);
int MM_SharedBombchuTest_HostCheck(void);
void OoT_HarvestSharedResources(void);
void OoT_ApplySharedResources(void);
void MM_HarvestSharedResources(void);
void MM_ApplySharedResources(void);
void MM_ConsumeSharedItems(void);
int OoT_Rando_Foreign_RecordPickup(uint16_t rc);
int MM_Rando_Foreign_RecordPickup(uint16_t randoCheckId);
int MM_ForeignItem_TestPendingCount(void);
int OoT_ComboLogic_TestEnsureItemTableTransient(void);
void MM_ForeignItem_TestResetPending(void);
void MM_SharedBombchuTest_GiveBombBag20(void);
int MM_SharedBombchuTest_PackIdOf(int units);
int OoT_SharedTierTest_BombBagId(void);
// #1702 C8 (games/mm/2s2h/mm_chu_bag_test.cpp): MM's live save as a randomizer
// file, so MM's Bombchu Bag thermometer (randoInf 81-83) is read.
void MM_McbTest_Arm(int rando, int bombBagTier, int chuFlags, int held, int ammo);
int MM_McbTest_Ammo(void);
int MM_McbTest_Held(void);
int MM_McbTest_Flags(void);
#ifdef __cplusplus
}
#endif

static int sSbFailures;

#define SB_CHECK(cond, ...)                           \
    do {                                              \
        if (!(cond)) {                                \
            printf("[TEST] FAIL: ");                  \
            printf(__VA_ARGS__);                      \
            printf(" (%s:%d)\n", __FILE__, __LINE__); \
            sSbFailures++;                            \
        }                                             \
    } while (0)

/** An arbitrary OoT RandomizerCheck to host MM's pack (the placement table
 *  stores it opaquely; the reverse carve row uses the same kind of value). */
static const uint16_t kSbOoTHostCheck = 0x0123;

/** The pool's bombchu count, or -1 when it has never been shared. */
static int SbPool(void) {
    uint16_t value = 0;
    if (!Combo_GetSharedResource((uint8_t)RSBS_SHARED_RES_BOMBCHU_COUNT, &value)) {
        return -1;
    }
    return (int)value;
}

/** Freeze a paired world the way a creation event does, and drop every watermark. */
static void SbFreezeWorld(void) {
    ComboContext_Init();
    Combo_ResetSharedResourceWatermarks();
    Combo_ClearSharedItemOutbox();
    MM_ForeignItem_TestResetPending();
    gComboCtx.sourceIsRando = true;
    gComboCtx.sharedRandoSeed = 0x1061F00Du;
    gComboCtx.sharedRandoSettingsHash = 0x1061CA5Eu;
    gComboCtx.mmProfileDigest = 0x1061D16Eu;
    ComboSettingsRecord rec;
    Combo_ComboSettingsDefaults(&rec);
    Combo_FreezeComboSettings(&rec);
}

TestResult Test_SharedBombchuPickup(void) {
    printf("[TEST] shared-bombchu-pickup: a bombchu pack found in the other game credits the shared count at its "
           "pickup, and MM's bomb-bag cap no longer eats it (#1061)\n");
    sSbFailures = 0;

    // OoT's item table answers the class owner for OoT's pack. Transient: no
    // Rando::Context is left behind for a later row of `--test all`.
    if (OoT_ComboLogic_TestEnsureItemTableTransient() != 0) {
        printf("[TEST] FAIL: shared-bombchu-pickup could not bring OoT's item table up\n");
        return TEST_FAIL;
    }
    SbFreezeWorld();
    SharedItem mmPack;
    mmPack.originGame = (uint8_t)GAME_MM;
    mmPack.flags = 0;
    mmPack.id = (uint16_t)MM_SharedBombchuTest_PackId();
    SharedItem ootPack;
    ootPack.originGame = (uint8_t)GAME_OOT;
    ootPack.flags = 0;
    ootPack.id = (uint16_t)OoT_SharedBombchuTest_PackId();
    const uint16_t mmHostCheck = (uint16_t)MM_SharedBombchuTest_HostCheck();
    if (MM_SharedBombchuTest_PackId() < 0 || mmHostCheck == 0) {
        printf("[TEST] FAIL: shared-bombchu-pickup needs the single-exe MM seams\n");
        return TEST_FAIL;
    }
    // Both packs feed the shared bombchu count (true before #1061 too).
    SB_CHECK(Combo_ItemClassSharedKind(mmPack) == RSBS_SHARED_RES_BOMBCHU_COUNT,
             "MM's 10-pack feeds kind %u, expected the bombchu count", (unsigned)Combo_ItemClassSharedKind(mmPack));
    SB_CHECK(Combo_ItemClassSharedKind(ootPack) == RSBS_SHARED_RES_BOMBCHU_COUNT,
             "OoT's 10-pack feeds kind %u, expected the bombchu count", (unsigned)Combo_ItemClassSharedKind(ootPack));
    SB_CHECK(Combo_SetForeignPlacementOoT(kSbOoTHostCheck, mmPack) >= 0, "could not place MM's pack on an OoT check");
    SB_CHECK(Combo_SetForeignPlacement(mmHostCheck, ootPack) >= 0, "could not place OoT's pack on an MM check");

    // ---- (1) MM's pack picked up in Hyrule ------------------------------------
    OoT_SharedBombchuTest_ArmLive(20);
    OoT_HarvestSharedResources();       // OoT's bombchu bag gave 20; the pool learns them
    OoT_ApplySharedResources();         // an arrival: OoT owns the watermark
    OoT_SharedBombchuTest_SetCount(15); // 5 thrown
    const int recorded = OoT_Rando_Foreign_RecordPickup(kSbOoTHostCheck);
    {
        const int pool = SbPool();
        const int oot = OoT_SharedBombchuTest_Count();
        const int crossings = Combo_CountSharedItems(GAME_MM, /*includeRedeemed=*/true);
        printf("[TEST] (1) OoT 20, 5 thrown, MM 10-pack picked up in Hyrule: pickup %d, pool %d, OoT %d, MM crossings "
               "%d (expected 1, 25, 25, 0)\n",
               recorded, pool, oot, crossings);
        SB_CHECK(recorded == 1, "the pickup core answered %d for a hosted pack in a paired world", recorded);
        SB_CHECK(pool == 25,
                 "the pool holds %d after the pickup, expected 25: the pack must credit the pool at its "
                 "pickup (and the 5 thrown leave it first)",
                 pool);
        SB_CHECK(oot == 25, "OoT holds %d bombchus after the pickup, expected 25: the count must rise in Hyrule", oot);
        SB_CHECK(crossings == 0, "the pickup recorded %d MM crossing(s): a counted pack must not cross", crossings);
    }
    OoT_HarvestSharedResources(); // OoT departs
    SB_CHECK(SbPool() == 25, "OoT's departure moved the pool to %d, expected 25", SbPool());

    // ---- (2) The report's arrival: MM with no bomb bag ------------------------
    MM_SharedBombchuTest_ArmLive(0, 0);
    MM_ApplySharedResources();
    MM_ConsumeSharedItems();
    {
        const int mm = MM_SharedBombchuTest_Count();
        const int item = MM_SharedBombchuTest_HasItem();
        const int pending = MM_ForeignItem_TestPendingCount();
        MM_HarvestSharedResources();
        const int pool = SbPool();
        printf("[TEST] (2) MM arrives with no bomb bag (cap %d): MM %d, item %d, queued gives %d, pool after MM's "
               "harvest %d (expected 0, 0, 0, 25)\n",
               MM_SharedBombchuTest_Capacity(), mm, item, pending, pool);
        SB_CHECK(mm == 0 && item == 0, "MM holds %d bombchus (item %d) with no bomb bag, expected 0 and no item", mm,
                 item);
        SB_CHECK(pending == 0, "MM's arrival queued %d give(s): the pack must not reach MM's capped give", pending);
        SB_CHECK(pool == 25, "the pool holds %d after a bag-less MM visit, expected 25", pool);
    }
    MM_ForeignItem_TestResetPending();

    // ---- (3) MM with a tier-2 bomb bag (cap 30) -------------------------------
    MM_SharedBombchuTest_ArmLive(2, 0);
    MM_ApplySharedResources();
    {
        const int mm = MM_SharedBombchuTest_Count();
        printf("[TEST] (3) MM arrives with a tier-2 bomb bag (cap %d): MM %d (expected 25)\n",
               MM_SharedBombchuTest_Capacity(), mm);
        SB_CHECK(mm == 25 && MM_SharedBombchuTest_HasItem() == 1, "MM holds %d bombchus at cap 30, expected 25", mm);
    }

    // ---- (4) A crossing an older save recorded is credited at redemption ------
    MM_HarvestSharedResources(); // MM departs holding 25
    SB_CHECK(Combo_RecordSharedItemCrossing(GAME_MM, mmPack.id) >= 0, "could not record the older save's crossing");
    MM_SharedBombchuTest_ArmLive(2, 25);
    MM_ApplySharedResources();
    MM_ConsumeSharedItems();
    {
        const int pool = SbPool();
        const int mm = MM_SharedBombchuTest_Count();
        const int pending = MM_ForeignItem_TestPendingCount();
        const int unredeemed = Combo_CountSharedItems(GAME_MM, /*includeRedeemed=*/false);
        printf("[TEST] (4) an older save's crossed MM 10-pack redeemed at an MM arrival: pool %d, MM %d, queued gives "
               "%d, unredeemed %d (expected 35, 30, 0, 0)\n",
               pool, mm, pending, unredeemed);
        SB_CHECK(pool == 35, "the pool holds %d after the redemption, expected 35: the crossed pack must credit it",
                 pool);
        SB_CHECK(mm == 30, "MM holds %d after the redemption, expected its cap of 30", mm);
        SB_CHECK(pending == 0, "the redemption queued %d give(s) into MM's capped give path", pending);
        SB_CHECK(unredeemed == 0, "%d crossing(s) left unredeemed", unredeemed);
    }
    MM_ForeignItem_TestResetPending();
    MM_HarvestSharedResources();
    SB_CHECK(SbPool() == 35, "MM's departure moved the pool to %d, expected 35 (the 5 above MM's cap stay)", SbPool());
    OoT_SharedBombchuTest_ArmLive(25);
    OoT_ApplySharedResources();
    SB_CHECK(OoT_SharedBombchuTest_Count() == 35, "OoT's next arrival holds %d, expected the pool's 35",
             OoT_SharedBombchuTest_Count());

    // ---- (5) The mirror: OoT's pack picked up in Termina ----------------------
    OoT_HarvestSharedResources();
    MM_SharedBombchuTest_ArmLive(2, 0);
    MM_ApplySharedResources();         // MM holds its cap, 30
    MM_SharedBombchuTest_SetCount(20); // 10 thrown
    const int mmRecorded = MM_Rando_Foreign_RecordPickup(mmHostCheck);
    {
        const int pool = SbPool();
        const int mm = MM_SharedBombchuTest_Count();
        const int crossings = Combo_CountSharedItems(GAME_OOT, /*includeRedeemed=*/true);
        printf("[TEST] (5) MM 30, 10 thrown, OoT 10-pack picked up in Termina: pickup %d, pool %d, MM %d, OoT "
               "crossings %d (expected 1, 35, 30, 0)\n",
               mmRecorded, pool, mm, crossings);
        SB_CHECK(mmRecorded == 1, "MM's pickup core answered %d for a hosted pack in a paired world", mmRecorded);
        SB_CHECK(pool == 35, "the pool holds %d after MM's pickup, expected 35 (35 - 10 thrown + 10)", pool);
        SB_CHECK(mm == 30, "MM holds %d after the pickup, expected its cap of 30", mm);
        SB_CHECK(crossings == 0, "MM's pickup recorded %d OoT crossing(s): a counted pack must not cross", crossings);
    }

    MM_ForeignItem_TestResetPending();

    // ---- (6) MM buys the Bomb Shop's bag mid-visit (#1160) --------------------
    SbFreezeWorld();
    OoT_SharedBombchuTest_ArmLive(25);
    OoT_HarvestSharedResources(); // OoT departs holding 25: the pool learns them
    MM_SharedBombchuTest_ArmLive(0, 0);
    MM_ApplySharedResources(); // no bag: MM holds 0 and no item, by design (2)
    SB_CHECK(MM_SharedBombchuTest_Count() == 0 && MM_SharedBombchuTest_HasItem() == 0,
             "MM holds %d bombchus (item %d) before its bag, expected 0 and no item", MM_SharedBombchuTest_Count(),
             MM_SharedBombchuTest_HasItem());
    MM_SharedBombchuTest_GiveBombBag20();
    {
        const int mm = MM_SharedBombchuTest_Count();
        const int item = MM_SharedBombchuTest_HasItem();
        const int cap = MM_SharedBombchuTest_Capacity();
        MM_HarvestSharedResources();
        const int pool = SbPool();
        printf("[TEST] (6) pool 25, MM buys the Bomb Shop's bag (cap %d): MM %d, item %d, pool after MM's harvest %d "
               "(expected 20, 20, 1, 25)\n",
               cap, mm, item, pool);
        SB_CHECK(cap == 20, "MM's bombchu cap is %d after the bag, expected 20", cap);
        SB_CHECK(mm == 20 && item == 1,
                 "MM holds %d bombchus (item %d) right after its bag, expected 20 with the item: the bag must "
                 "re-apply the shared count it now bounds",
                 mm, item);
        SB_CHECK(pool == 25, "the pool holds %d after MM's harvest, expected 25 (the 5 above MM's bag stay)", pool);
    }

    // ---- (7) OoT's bomb bag found in Termina (#1122 step) --------------------
    SbFreezeWorld();
    OoT_SharedBombchuTest_ArmLive(25);
    OoT_HarvestSharedResources();
    MM_SharedBombchuTest_ArmLive(0, 0);
    MM_ApplySharedResources();
    {
        SharedItem ootBag;
        ootBag.originGame = (uint8_t)GAME_OOT;
        ootBag.flags = 0;
        ootBag.id = (uint16_t)OoT_SharedTierTest_BombBagId();
        const int credited = MM_CreditSharedPickup(&ootBag);
        const int mm = MM_SharedBombchuTest_Count();
        const int item = MM_SharedBombchuTest_HasItem();
        const int cap = MM_SharedBombchuTest_Capacity();
        MM_HarvestSharedResources();
        const int pool = SbPool();
        printf("[TEST] (7) pool 25, OoT's bomb bag found in Termina: credit %d, cap %d, MM %d, item %d, pool after "
               "MM's harvest %d (expected 1, 20, 20, 1, 25)\n",
               credited, cap, mm, item, pool);
        SB_CHECK(credited == 1 && cap == 20, "the bag's pickup step answered %d with MM's cap at %d, expected 1 and 20",
                 credited, cap);
        SB_CHECK(mm == 20 && item == 1,
                 "MM holds %d bombchus (item %d) right after the stepped bag, expected 20 with the item: the step "
                 "must re-apply the bombchu count the bag bounds",
                 mm, item);
        SB_CHECK(pool == 25, "the pool holds %d after MM's harvest, expected 25", pool);
    }

    // ---- (8) Hyrule names MM's counted packs by their count ------------------
    {
        static const struct {
            int units;
            const char* name;
        } kNames[] = { { 1, "1 Bombchu" }, { 5, "5 Bombchus" }, { 10, "10 Bombchus" } };
        for (size_t i = 0; i < sizeof(kNames) / sizeof(kNames[0]); i++) {
            SharedItem pack;
            pack.originGame = (uint8_t)GAME_MM;
            pack.flags = 0;
            pack.id = (uint16_t)MM_SharedBombchuTest_PackIdOf(kNames[i].units);
            const char* name = Combo_GetForeignItemName(pack);
            const char* article = Combo_GetForeignItemArticle(pack);
            printf("[TEST] (8) MM's %d-bombchu pack in Hyrule: \"%s%s (MM)\" (expected \"%s (MM)\")\n", kNames[i].units,
                   article != NULL ? article : "", name != NULL ? name : "(null)", kNames[i].name);
            SB_CHECK(name != NULL && strcmp(name, kNames[i].name) == 0,
                     "Hyrule names MM's %d-bombchu pack \"%s\", expected \"%s\"", kNames[i].units,
                     name != NULL ? name : "(null)", kNames[i].name);
            SB_CHECK(article != NULL && article[0] == '\0',
                     "Hyrule puts the article \"%s\" before MM's %d-bombchu pack", article != NULL ? article : "(null)",
                     kNames[i].units);
        }
        // MM's own name for its 1-pack is untouched (its native text and the
        // hint describer read it).
        SharedItem one;
        one.originGame = (uint8_t)GAME_MM;
        one.flags = 0;
        one.id = (uint16_t)MM_SharedBombchuTest_PackIdOf(1);
        const char* described = Combo_DescribeItemName(one);
        SB_CHECK(described != NULL && strcmp(described, "Bombchu") == 0,
                 "MM's describer names its 1-pack \"%s\", expected its own \"Bombchu\"",
                 described != NULL ? described : "(null)");
    }

    // ---- (S) #1702 C6: Shared Bombchu off, each game keeps its own bombchus -----
    // A world frozen with the Bombchu split bit (every new default world): MM's pack
    // picked up in Hyrule records ONE crossing to MM, the pool has no bombchu slot,
    // and OoT's own count does not move; the twin in Termina records one crossing
    // to OoT. Catches the bombchu count armed in a split world (mutation `return
    // Combo_ComboBombchuShared();` -> `return true;`: the pack is credited, the
    // pool reads 30 and no crossing is recorded).
    {
        ComboContext_Init();
        Combo_ResetSharedResourceWatermarks();
        Combo_ClearSharedItemOutbox();
        MM_ForeignItem_TestResetPending();
        gComboCtx.sourceIsRando = true;
        gComboCtx.sharedRandoSeed = 0x1702C6F0u;
        gComboCtx.sharedRandoSettingsHash = 0x1061CA5Eu;
        gComboCtx.mmProfileDigest = 0x1061D16Eu;
        ComboSettingsRecord rec;
        Combo_ComboSettingsDefaults(&rec);
        Combo_FreezeComboSettingsEx2(&rec, NULL, (uint32_t)RSBS_XITEM2_SPLIT_BOMBCHU);
        SB_CHECK(Combo_SetForeignPlacementOoT(kSbOoTHostCheck, mmPack) >= 0 &&
                     Combo_SetForeignPlacement(mmHostCheck, ootPack) >= 0,
                 "(S) could not place the two packs in the split world");
        OoT_SharedBombchuTest_ArmLive(20);
        OoT_HarvestSharedResources();
        OoT_ApplySharedResources();
        const int splitRecorded = OoT_Rando_Foreign_RecordPickup(kSbOoTHostCheck);
        const int splitPool = SbPool();
        const int splitOoT = OoT_SharedBombchuTest_Count();
        const int splitToMM = Combo_CountSharedItems(GAME_MM, /*includeRedeemed=*/true);
        OoT_HarvestSharedResources();
        MM_SharedBombchuTest_ArmLive(2, 30);
        MM_HarvestSharedResources();
        MM_ApplySharedResources();
        const int splitMMRecorded = MM_Rando_Foreign_RecordPickup(mmHostCheck);
        const int splitMM = MM_SharedBombchuTest_Count();
        const int splitToOoT = Combo_CountSharedItems(GAME_OOT, /*includeRedeemed=*/true);
        printf("[TEST] (S) Shared Bombchu off: Hyrule pickup %d, pool %d, OoT %d, MM crossings %d; Termina pickup %d, "
               "MM %d, OoT crossings %d, pool %d (expected 1, -1, 20, 1; 1, 30, 1, -1)\n",
               splitRecorded, splitPool, splitOoT, splitToMM, splitMMRecorded, splitMM, splitToOoT, SbPool());
        SB_CHECK(splitRecorded == 1 && splitPool == -1 && splitOoT == 20 && splitToMM == 1,
                 "(S) with Shared Bombchu off MM's pack in Hyrule must cross to MM (pickup %d, pool %d, OoT %d, MM "
                 "crossings %d)",
                 splitRecorded, splitPool, splitOoT, splitToMM);
        SB_CHECK(splitMMRecorded == 1 && splitMM == 30 && splitToOoT == 1 && SbPool() == -1,
                 "(S) with Shared Bombchu off OoT's pack in Termina must cross to OoT (pickup %d, MM %d, OoT crossings "
                 "%d, pool %d)",
                 splitMMRecorded, splitMM, splitToOoT, SbPool());
    }

    // ---- (C8) #1702 C8: the pair's one Bombchu Bag --------------------------------
    // Frozen as the creation freezes a file with Shared Bombchu on and OoT's Bombchu
    // Bag not None: 0x40 (Combo_ComboSettingsApplyCreationWalletChuShuffles), 0x80
    // (Combo_ComboBombchuBagSharedFlagFor over a second word without the Bombchu split
    // bit), Progressive (no Single marker). MM's Bombchu capacity is then
    // Combo_SharedChuBagCapacityFor(shared, Progressive, tier, -): 0 at tier 0, 20 at
    // tier 1, whatever its Bomb Bag (level 3: 40). Catches MM_AmmoCapacity's Bombchu
    // row reading the Bomb Bag (MM_Combo_BombchuCapacity's line in
    // GameExports_SingleExe.cpp): (C8a) MM would hold the 10, (C8b) 30.
    {
        ComboContext_Init();
        Combo_ResetSharedResourceWatermarks();
        Combo_ClearSharedItemOutbox();
        MM_ForeignItem_TestResetPending();
        Combo_ClearForeignPlacements();
        gComboCtx.sourceIsRando = true;
        gComboCtx.sharedRandoSeed = 0x1702C8B0u;
        gComboCtx.sharedRandoSettingsHash = 0x1061CA5Eu;
        gComboCtx.mmProfileDigest = 0x1061D16Eu;
        ComboSettingsRecord rec;
        Combo_ComboSettingsDefaults(&rec);
        Combo_ComboSettingsApplyCreationWalletChuShuffles(&rec, false, true);
        rec.comboFlags |= Combo_ComboBombchuBagSharedFlagFor(0u, true);
        Combo_FreezeComboSettingsEx2(&rec, NULL, 0u);
        SB_CHECK(Combo_ComboBombchuBagShared() && Combo_ComboBombchuShared(),
                 "(C8) the world did not freeze the shared Bombchu Bag (%d) with the Bombchu count shared (%d)",
                 Combo_ComboBombchuBagShared() ? 1 : 0, Combo_ComboBombchuShared() ? 1 : 0);
        SB_CHECK(Combo_SetForeignPlacement(mmHostCheck, ootPack) >= 0,
                 "(C8) could not place OoT's pack on an MM check");

        // (C8a) Before the bag: banked. OoT departs with no bag and no Bombchus (the
        // pool learns 0 and tier 0), MM arrives with a level-3 Bomb Bag.
        OoT_SharedBombchuTest_ArmLive(0);
        OoT_HarvestSharedResources();
        MM_McbTest_Arm(1, 3, 0, 0, 0);
        MM_ApplySharedResources();
        const int recordedA = MM_Rando_Foreign_RecordPickup(mmHostCheck);
        const int poolA = SbPool();
        const int mmA = MM_McbTest_Ammo();
        const int heldA = MM_McbTest_Held();
        const int crossingsA = Combo_CountSharedItems(GAME_OOT, /*includeRedeemed=*/true);
        MM_HarvestSharedResources();
        const int poolAfterA = SbPool();
        printf("[TEST] (C8a) Bomb Bag 3, no Bombchu Bag, OoT 10-pack picked up in Termina: pickup %d, pool %d, MM %d, "
               "slot %d, OoT crossings %d, pool after MM's harvest %d (expected 1, 10, 0, 0, 0, 10)
               ",
               recordedA,
               poolA, mmA, heldA, crossingsA, poolAfterA);
        SB_CHECK(recordedA == 1 && poolA == 10 && crossingsA == 0,
                 "(C8a) OoT's pack found before the bag must be banked in the pool (pickup %d, pool %d, crossings %d; "
                 "want 1, 10, 0)",
                 recordedA, poolA, crossingsA);
        SB_CHECK(
            mmA == 0 && heldA == 0,
            "(C8a) MM holds %d Bombchus (slot %d) before the pair's bag; want 0 and no slot, whatever its Bomb Bag",
            mmA, heldA);
        SB_CHECK(poolAfterA == 10, "(C8a) MM's harvest moved the banked pool to %d; want 10", poolAfterA);

        // (C8b) After the bag: OoT's harvest of its level-1 bag steps the tier to 1, and
        // 20 more Bombchus reach the pool (a gain, as a pack's credit is).
        Combo_HarvestSharedResource(GAME_OOT, RSBS_SHARED_RES_BOMBCHU_BAG_TIER, 1);
        SB_CHECK(Combo_CreditSharedResource(RSBS_SHARED_RES_BOMBCHU_COUNT, 20),
                 "(C8b) the pool refused a credit of 20 Bombchus");
        const int poolB = SbPool();
        MM_McbTest_Arm(1, 3, 0, 0, 0);
        MM_ApplySharedResources();
        const int mmB = MM_McbTest_Ammo();
        const int heldB = MM_McbTest_Held();
        const int flagsB = MM_McbTest_Flags();
        MM_HarvestSharedResources();
        const int poolAfterB = SbPool();
        printf("[TEST] (C8b) the pair's bag at level 1, pool %d, MM arrives with Bomb Bag 3: MM %d, slot %d, flags %d, "
               "pool after MM's harvest %d (expected 30; 20, 1, 1, 30)
               ",
               poolB,
               mmB, heldB, flagsB, poolAfterB);
        SB_CHECK(poolB == 30, "(C8b) the pool holds %d before MM's arrival; want 30", poolB);
        SB_CHECK(mmB == 20 && heldB == 1 && (flagsB & 1) != 0,
                 "(C8b) MM holds %d Bombchus (slot %d, flags %d); want 20 with the slot and flag 81: the bag's "
                 "capacity, not its Bomb Bag's 40",
                 mmB, heldB, flagsB);
        SB_CHECK(poolAfterB == 30, "(C8b) MM's harvest moved the pool to %d; want 30 (the 10 above the bag stay)",
                 poolAfterB);
        Combo_ClearForeignPlacements();
    }

    MM_ForeignItem_TestResetPending();
    Combo_ClearSharedItemOutbox();
    ComboContext_Init();
    Combo_ResetSharedResourceWatermarks();
    if (sSbFailures != 0) {
        printf("[TEST] FAIL: shared-bombchu-pickup (%d failure(s))\n", sSbFailures);
        return TEST_FAIL;
    }
    printf("[TEST] PASS: shared-bombchu-pickup\n");
    return TEST_PASS;
}
