/**
 * @file test_shared_quantity_policy.c
 * @brief THE SHARED-QUANTITY POOL POLICY and THE SHARED-QUANTITY TRIM, over
 *        synthetic classification sources and the real shared carrier (lane K13;
 *        #525 x #645 increment 3; shared_items.h and combo_logic.h).
 *
 * CTest row SharedQuantityPolicy (label "redship"), dispatch
 * "shared-quantity-policy". ROM-free and display-free: the policy table, the
 * budget arithmetic, the composer's trim over a synthetic pool shaped like the two
 * shipped pools, and the play-side check through the REAL shared carrier
 * (shared_resources.h). combo-logic-bag-composition B7 runs the same trim and the
 * same carrier walk over both REAL pools.
 *
 * THE OPERATOR'S QUESTION (2026-09-27), locked directly: "we aren't accidentally
 * reducing heart containers, pieces of heart, ammo/rupees to single count are
 * we? ... we don't want to increase the maximum heart count." Legs:
 *
 *   Q1 THE POLICY TABLE: every #525 kind's policy as shared_items.h states it,
 *      the ocarina's frozen arming resolved (unarmed = keep-all).
 *   Q2 THE BUDGETS: 44 pieces + 6 containers at three starting hearts; an
 *      unpublished (0) start refused, never defaulted; the starting-health and
 *      short-grade adjustments (a piece shortfall moves containers ROUNDED UP,
 *      so the bar is never left short); tier budgets from the pools' own
 *      ceilings; unequal ceilings kept whole; double defense capped at 1; the
 *      proportional spread.
 *   Q3 THE TRIM over a pool shaped like both shipped pools (OoT's balanced 36
 *      pieces + 8 containers, MM 52 + 4, one double defense each, 3 + 3 quivers,
 *      2 + 1 hookshots, rupees and bombchus): exactly 44 + 6 + 1 kept, quiver 3 of 6
 *      (a kind with N max and 2N copies keeps exactly N), the hookshot whole,
 *      every removed copy counted as filler under its ORIGIN and listed; rupees
 *      (renewable, keep-all) and bombchus (progression, keep-all) untouched; the
 *      bag a stable filter of the pool. Deterministic per seed, different across
 *      seeds (the sensitivity control). RED HALF: RSBS_COMBO_QUANTITY_KEEP_ALL
 *      composes the untrimmed bag (100 heart rows, 2 double defenses). THE
 *      OCARINA GATE at composer level: 2 + 2 ocarinas (equal effective ceilings)
 *      keep all 4 whether or not the frozen record carries the shared-ocarina
 *      bit, which #879 retired. THE STARTING BAR: a request with either starting health 0 is
 *      refused; a two-heart world keeps 44 + 7 and fills the bar from 0x20, which
 *      the three-heart bag cannot (red half, observed: it stops at 0x130).
 *   Q4 PLENTIFUL: surplus of a trimmed family is surplus relative to the trimmed
 *      count (one game's worth of extras), and never touches REQUIRED rows.
 *   Q5 THE PLAY-SIDE CHECK, which is the operator's actual concern: every heart
 *      row of the TRIMMED bag awarded through the real carrier (apply, give,
 *      Combo_MakeHealthQuarters, harvest) ends the shared bar at exactly 320 with
 *      ZERO dead pickups; the UNTRIMMED bag clamps N pickups (printed, > 0). The
 *      same for the quiver tier and double defense; and the unequal-ceiling
 *      hookshot's order hazard, observed (the reason it is kept whole).
 *   Q6 THE SHARED-QUANTITY CREDIT's flags (#1367 R5).
 *   Q7 THE SHARED-CREDIT STAND-INS (#1652 stage A2): MM's registered logic-only
 *      stick and nut bag ids, the frozen gate on each, the composer's fallback
 *      (every OoT stick / nut tier row credited with MM's stand-in, the Plentiful
 *      one included, only for its own bag's bit; a real MM id wins; an ambiguous
 *      MM stays uncredited), and the shuffle-off world composed field-for-field
 *      as with no stand-in registered at all.
 *
 * Linkage note: `#include`d into test_runner.cpp at FILE SCOPE and therefore
 * compiled as C++, like every other file in this directory.
 */

#include "../combo_logic.h"
#include "../context.h"
#include "../foreign_items.h" // Q7: Combo_ComboSettingsApplyCreationBagShuffles, the frozen bag bits
#include "../shared_items.h"
#include "../shared_resources.h"
#include "../test_runner.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

#define SQP_ASSERT(cond, msg)                                               \
    do {                                                                    \
        if (!(cond)) {                                                      \
            printf("[TEST] FAIL: %s (%s:%d)\n", (msg), __FILE__, __LINE__); \
            return TEST_FAIL;                                               \
        }                                                                   \
    } while (0)

namespace {

/** What a walk observed. */
struct SqpWalk {
    int pickups = 0;
    int dead = 0;       // pickups after which the shared quantity did not grow
    int finalValue = 0; // the shared quantity at the end
};

/** One heart row as the walk sees it: its origin and its size in pieces. */
struct SqpHeartRow {
    uint8_t origin;
    uint8_t units;
};

void SqpClearSharedStore(void) {
    memset(gComboCtx.sharedResources, 0, sizeof(gComboCtx.sharedResources));
    memset(gComboCtx.sharedResourcesExt, 0, sizeof(gComboCtx.sharedResourcesExt));
    memset(gComboCtx.sharedResourcesExt2, 0, sizeof(gComboCtx.sharedResourcesExt2)); // #1702 C7's third block
    Combo_ResetSharedResourceWatermarks();
}

/**
 * Award `rows` in order through the real carrier: each pickup's game applies the
 * shared bar (Combo_ApplySharedResource, cap 320), gives the copy the way its
 * give path does (a piece: +1 piece, four pieces fold into a container; a
 * container: +0x10 capacity; NEITHER clamps), and harvests
 * Combo_MakeHealthQuarters(capacity, pieces), which is where the clamp lives. A
 * pickup that leaves the shared bar unchanged is DEAD. Both games start at
 * `startHealth`. Clears the shared-resource store; the caller restores gComboCtx.
 */
SqpWalk SqpWalkHealth(const std::vector<SqpHeartRow>& rows, uint16_t startHealth) {
    SqpWalk w;
    SqpClearSharedStore();
    uint16_t cap[3] = { 0, startHealth, startHealth };
    uint16_t pieces[3] = { 0, 0, 0 };
    Combo_HarvestSharedResource(GAME_OOT, RSBS_SHARED_RES_HEALTH_QUARTERS, Combo_MakeHealthQuarters(startHealth, 0));
    Combo_HarvestSharedResource(GAME_MM, RSBS_SHARED_RES_HEALTH_QUARTERS, Combo_MakeHealthQuarters(startHealth, 0));
    for (const SqpHeartRow& r : rows) {
        const GameId g = (GameId)r.origin;
        uint16_t live = Combo_MakeHealthQuarters(cap[g], pieces[g]);
        (void)Combo_ApplySharedResource(g, RSBS_SHARED_RES_HEALTH_QUARTERS,
                                        (uint16_t)RSBS_SHARED_RES_MAX_HEALTH_QUARTERS, &live);
        Combo_SplitHealthQuarters(live, &cap[g], &pieces[g]);
        uint16_t before = 0;
        (void)Combo_GetSharedResource(RSBS_SHARED_RES_HEALTH_QUARTERS, &before);
        if (r.units == RSBS_SHARED_QTY_UNITS_CONTAINER) {
            cap[g] = (uint16_t)(cap[g] + 0x10);
        } else {
            pieces[g]++;
            if (pieces[g] >= 4) {
                pieces[g] = (uint16_t)(pieces[g] - 4);
                cap[g] = (uint16_t)(cap[g] + 0x10);
            }
        }
        Combo_HarvestSharedResource(g, RSBS_SHARED_RES_HEALTH_QUARTERS, Combo_MakeHealthQuarters(cap[g], pieces[g]));
        uint16_t after = 0;
        (void)Combo_GetSharedResource(RSBS_SHARED_RES_HEALTH_QUARTERS, &after);
        w.pickups++;
        if (after == before) {
            w.dead++;
        }
    }
    uint16_t fin = 0;
    (void)Combo_GetSharedResource(RSBS_SHARED_RES_HEALTH_QUARTERS, &fin);
    w.finalValue = (int)fin;
    return w;
}

/**
 * The same walk for a MONOTONIC TIER kind: each pickup's game applies the shared
 * tier (capped at ITS OWN ceiling), increments its live tier by one clamped at
 * that ceiling (both ports' progressive gives), and harvests.
 */
SqpWalk SqpWalkTier(uint8_t kind, const std::vector<uint8_t>& origins, uint16_t ceilingOoT, uint16_t ceilingMM) {
    SqpWalk w;
    SqpClearSharedStore();
    uint16_t tier[3] = { 0, 0, 0 };
    const uint16_t ceiling[3] = { 0, ceilingOoT, ceilingMM };
    for (const uint8_t o : origins) {
        const GameId g = (GameId)o;
        (void)Combo_ApplySharedResource(g, kind, ceiling[g], &tier[g]);
        uint16_t before = 0;
        (void)Combo_GetSharedResource(kind, &before);
        if (tier[g] < ceiling[g]) {
            tier[g]++;
        }
        Combo_HarvestSharedResource(g, kind, tier[g]);
        uint16_t after = 0;
        (void)Combo_GetSharedResource(kind, &after);
        w.pickups++;
        if (after == before) {
            w.dead++;
        }
    }
    uint16_t fin = 0;
    (void)Combo_GetSharedResource(kind, &fin);
    w.finalValue = (int)fin;
    return w;
}

/** The heart rows of `bag`, OoT and MM alternated in bag order (the longer
 *  list's tail last): the order a player who alternates games meets them. */
std::vector<SqpHeartRow> SqpHeartRowsInterleaved(const ComboLogicBagItem* bag, int count) {
    std::vector<SqpHeartRow> perGame[3];
    for (int i = 0; i < count; ++i) {
        if (Combo_ItemClassSharedKind(bag[i].item) != RSBS_SHARED_RES_HEALTH_QUARTERS) {
            continue;
        }
        SqpHeartRow r;
        r.origin = bag[i].item.originGame;
        r.units = Combo_ItemClassSharedUnits(bag[i].item);
        if (r.origin == (uint8_t)GAME_OOT || r.origin == (uint8_t)GAME_MM) {
            perGame[r.origin].push_back(r);
        }
    }
    std::vector<SqpHeartRow> out;
    size_t a = 0;
    size_t b = 0;
    while (a < perGame[GAME_OOT].size() || b < perGame[GAME_MM].size()) {
        if (a < perGame[GAME_OOT].size()) {
            out.push_back(perGame[GAME_OOT][a++]);
        }
        if (b < perGame[GAME_MM].size()) {
            out.push_back(perGame[GAME_MM][b++]);
        }
    }
    return out;
}

} // namespace

/**
 * THE PLAY-SIDE CHECK over any bag (combo-logic-bag-composition B7 calls it over
 * the real composed bag): award every heart row of `bag`, interleaved by origin,
 * through the real carrier from a `startHealth` bar. Returns the DEAD pickups and
 * writes the pickups and the final bar. Leaves gComboCtx exactly as it found it.
 */
int SqpDeadHeartPickups(const ComboLogicBagItem* bag, int count, uint16_t startHealth, int* outPickups, int* outFinal) {
    std::unique_ptr<unsigned char[]> saved(new unsigned char[sizeof(gComboCtx)]);
    memcpy(saved.get(), &gComboCtx, sizeof(gComboCtx));
    const SqpWalk w = SqpWalkHealth(SqpHeartRowsInterleaved(bag, count), startHealth);
    memcpy(&gComboCtx, saved.get(), sizeof(gComboCtx));
    Combo_ResetSharedResourceWatermarks();
    if (outPickups != nullptr) {
        *outPickups = w.pickups;
    }
    if (outFinal != nullptr) {
        *outFinal = w.finalValue;
    }
    return w.dead;
}

namespace {

// ---------------------------------------------------------------------------
// The synthetic sources: the same id space for both origins, each id one family.
// ---------------------------------------------------------------------------
constexpr uint16_t kSqpPiece = 1;
constexpr uint16_t kSqpContainer = 2;
constexpr uint16_t kSqpDoubleDefense = 3;
constexpr uint16_t kSqpQuiver = 4;
constexpr uint16_t kSqpHookshot = 5;
constexpr uint16_t kSqpRupee = 6;
constexpr uint16_t kSqpBombchu = 7;
constexpr uint16_t kSqpOcarina = 8;
/** A second quiver-tier id (#1367 R5's credit leg Q6): a game whose pool names its
 *  quiver family by two ids has no one far id to be credited. */
constexpr uint16_t kSqpQuiverAlt = 9;
/** #1652 A2's leg Q7: OoT's Progressive Stick / Nut Upgrade shape (one id per bag
 *  kind), and a second stick-tier id for a game that names the kind itself. */
constexpr uint16_t kSqpStickTier = 10;
constexpr uint16_t kSqpNutTier = 11;
constexpr uint16_t kSqpStickTierAlt = 12;
/** #1702 C4's legs T1-T4: one wallet-tier id for both origins (each game's
 *  Progressive Wallet). */
constexpr uint16_t kSqpWallet = 13;
/** #1702 C8's leg Q7 (f): OoT's Progressive Bombchu Bag shape (one id, the shared
 *  Bombchu Bag tier). */
constexpr uint16_t kSqpChuBagTier = 14;

ComboItemClassRow SqpRow(uint8_t fillClass, uint8_t kind, uint8_t units) {
    ComboItemClassRow row;
    memset(&row, 0, sizeof(row));
    row.fillClass = fillClass;
    row.armedBy = 0u;
    row.sharedKind = kind;
    row.sharedUnits = units;
    return row;
}

int SqpClassify(uint16_t id, ComboItemClassRow* out) {
    const uint8_t P = (uint8_t)RSBS_FILL_CLASS_PROGRESSION;
    switch (id) {
        case kSqpPiece:
            *out = SqpRow(P, RSBS_SHARED_RES_HEALTH_QUARTERS, RSBS_SHARED_QTY_UNITS_PIECE);
            return 1;
        case kSqpContainer:
            *out = SqpRow(P, RSBS_SHARED_RES_HEALTH_QUARTERS, RSBS_SHARED_QTY_UNITS_CONTAINER);
            return 1;
        case kSqpDoubleDefense:
            *out = SqpRow(P, RSBS_SHARED_RES_DOUBLE_DEFENSE, 0u);
            return 1;
        case kSqpQuiver:
        case kSqpQuiverAlt:
            *out = SqpRow(P, RSBS_SHARED_RES_QUIVER_TIER, 0u);
            return 1;
        case kSqpHookshot:
            *out = SqpRow(P, RSBS_SHARED_RES_HOOKSHOT_TIER, 0u);
            return 1;
        case kSqpRupee:
            *out = SqpRow((uint8_t)RSBS_FILL_CLASS_RENEWABLE, RSBS_SHARED_RES_RUPEES, 0u);
            return 1;
        case kSqpBombchu:
            *out = SqpRow(P, RSBS_SHARED_RES_BOMBCHU_COUNT, 0u);
            return 1;
        case kSqpOcarina:
            *out = SqpRow(P, RSBS_SHARED_RES_OCARINA_TIER, 0u);
            return 1;
        case kSqpStickTier:
        case kSqpStickTierAlt:
            *out = SqpRow(P, RSBS_SHARED_RES_STICK_TIER, 0u);
            return 1;
        case kSqpNutTier:
            *out = SqpRow(P, RSBS_SHARED_RES_NUT_TIER, 0u);
            return 1;
        case kSqpWallet:
            *out = SqpRow(P, RSBS_SHARED_RES_WALLET_TIER, 0u);
            return 1;
        case kSqpChuBagTier:
            *out = SqpRow(P, RSBS_SHARED_RES_BOMBCHU_BAG_TIER, 0u);
            return 1;
        default:
            *out = SqpRow((uint8_t)RSBS_FILL_CLASS_NONE, 0u, 0u);
            return 0;
    }
}

const ComboItemClassSource kSqpOoTSource = { RSBS_ITEM_CLASS_SOURCE_ABI, 16u, SqpClassify };
const ComboItemClassSource kSqpMMSource = { RSBS_ITEM_CLASS_SOURCE_ABI, 16u, SqpClassify };

/** Installs the synthetic pair and snapshots gComboCtx; puts both back on EVERY
 *  exit (an early SQP_ASSERT return included). */
struct SqpGuard {
    const ComboItemClassSource* realOoT;
    const ComboItemClassSource* realMM;
    std::unique_ptr<unsigned char[]> ctx;
    bool installed = false;
    SqpGuard()
        : realOoT(Combo_GetItemClassSource((uint8_t)GAME_OOT)), realMM(Combo_GetItemClassSource((uint8_t)GAME_MM)),
          ctx(new unsigned char[sizeof(gComboCtx)]) {
        memcpy(ctx.get(), &gComboCtx, sizeof(gComboCtx));
        Combo_TestUnregisterItemClassSource((uint8_t)GAME_OOT);
        Combo_TestUnregisterItemClassSource((uint8_t)GAME_MM);
        installed = Combo_RegisterItemClassSource((uint8_t)GAME_OOT, &kSqpOoTSource) &&
                    Combo_RegisterItemClassSource((uint8_t)GAME_MM, &kSqpMMSource);
    }
    ~SqpGuard() {
        Combo_TestUnregisterItemClassSource((uint8_t)GAME_OOT);
        Combo_TestUnregisterItemClassSource((uint8_t)GAME_MM);
        if (realOoT != nullptr) {
            Combo_RegisterItemClassSource((uint8_t)GAME_OOT, realOoT);
        }
        if (realMM != nullptr) {
            Combo_RegisterItemClassSource((uint8_t)GAME_MM, realMM);
        }
        memcpy(&gComboCtx, ctx.get(), sizeof(gComboCtx));
        Combo_ResetSharedResourceWatermarks();
    }
};

/** Freeze a combo record with the shared-ocarina bit set or clear (the frozen
 *  record is what Combo_SharedResourceKindArmed reads once a world exists; the
 *  bit is retired since #879 and arms nothing). */
void SqpFreeze(bool sharedOcarina) {
    ComboContext_Init();
    Combo_ResetSharedResourceWatermarks();
    gComboCtx.sourceIsRando = true;
    gComboCtx.sharedRandoSeed = 0x5A0B7133u;
    gComboCtx.sharedRandoSettingsHash = 0x5A0B7144u;
    gComboCtx.mmProfileDigest = 0x5A0B7155u;
    ComboSettingsRecord rec;
    Combo_ComboSettingsDefaults(&rec);
    rec.comboFlags = sharedOcarina ? (uint8_t)RSBS_COMBO_FLAG_SHARED_OCARINA : 0u;
    Combo_FreezeComboSettings(&rec);
}

struct SqpPool {
    std::vector<ComboLogicPoolRow> rows;
    void Add(uint8_t origin, uint16_t id, int n, uint16_t flags = 0u) {
        for (int i = 0; i < n; ++i) {
            ComboLogicPoolRow r;
            memset(&r, 0, sizeof(r));
            r.item.originGame = origin;
            r.item.id = id;
            r.poolFlags = flags;
            rows.push_back(r);
        }
    }
};

/** Both shipped pools' SHAPE for these families: OoT's balanced pool at three
 *  starting hearts (item_pool.cpp: the treasure-game piece + 3 + 32 pieces, 20 - 4
 *  - 8 = 8 containers) and MM's 52 + 4. The real counts are printed over the real
 *  exports by combo-logic-bag-composition B7. */
SqpPool SqpShippedShape() {
    const uint8_t O = (uint8_t)GAME_OOT;
    const uint8_t M = (uint8_t)GAME_MM;
    SqpPool p;
    p.Add(O, kSqpPiece, 36);
    p.Add(O, kSqpContainer, 8);
    p.Add(O, kSqpDoubleDefense, 1);
    p.Add(O, kSqpQuiver, 3);
    p.Add(O, kSqpHookshot, 2);
    p.Add(O, kSqpRupee, 20);
    p.Add(O, kSqpBombchu, 5);
    p.Add(O, kSqpOcarina, 2);
    p.Add(M, kSqpPiece, 52);
    p.Add(M, kSqpContainer, 4);
    p.Add(M, kSqpDoubleDefense, 1);
    p.Add(M, kSqpQuiver, 3);
    p.Add(M, kSqpHookshot, 1);
    p.Add(M, kSqpRupee, 20);
    p.Add(M, kSqpBombchu, 5);
    p.Add(M, kSqpOcarina, 1);
    return p;
}

struct SqpComposed {
    int status = -1;
    ComboLogicComposeResult res;
    std::vector<ComboLogicBagItem> bag;
    std::vector<int> poolIndex;
    std::vector<int> trimmed;
};

SqpComposed SqpCompose(const SqpPool& pool, uint32_t seed, uint16_t quantityFlags = 0u, uint16_t startOoT = 0x30u,
                       uint16_t startMM = 0x30u) {
    SqpComposed c;
    memset(&c.res, 0, sizeof(c.res));
    ComboLogicComposeRequest req;
    memset(&req, 0, sizeof(req));
    req.rows = pool.rows.data();
    req.rowCount = (int)pool.rows.size();
    req.trimSeed = seed;
    req.quantityFlags = quantityFlags;
    req.startingHealthOoT = startOoT;
    req.startingHealthMM = startMM;
    c.bag.assign(pool.rows.size() + 1, ComboLogicBagItem());
    c.poolIndex.assign(pool.rows.size() + 1, -1);
    c.status = Combo_Logic_ComposeBag(&req, c.bag.data(), (int)c.bag.size(), c.poolIndex.data(), &c.res);
    const int kept = (c.status == RSBS_COMBO_LOGIC_OK) ? c.res.bagCount : 0;
    c.bag.resize((size_t)kept);
    c.poolIndex.resize((size_t)kept);
    for (int i = 0; i < Combo_Logic_ComposeTrimmedCount(); ++i) {
        int idx = -1;
        if (Combo_Logic_ComposeTrimmedAt(i, &idx)) {
            c.trimmed.push_back(idx);
        }
    }
    return c;
}

/** Bag rows of (origin, id); `surplus` 1 = only SURPLUS, 0 = only REQUIRED, -1 = both. */
int SqpCount(const SqpComposed& c, uint8_t origin, uint16_t id, int surplus = -1) {
    int n = 0;
    for (const ComboLogicBagItem& b : c.bag) {
        const int isSurplus = ((b.bagFlags & RSBS_COMBO_BAG_SURPLUS) != 0u) ? 1 : 0;
        if (b.item.originGame == origin && b.item.id == id && (surplus < 0 || surplus == isSurplus)) {
            n++;
        }
    }
    return n;
}

int SqpBoth(const SqpComposed& c, uint16_t id, int surplus = -1) {
    return SqpCount(c, (uint8_t)GAME_OOT, id, surplus) + SqpCount(c, (uint8_t)GAME_MM, id, surplus);
}

bool SqpSameBag(const SqpComposed& a, const SqpComposed& b) {
    if (a.bag.size() != b.bag.size() || a.trimmed != b.trimmed || a.poolIndex != b.poolIndex) {
        return false;
    }
    for (size_t i = 0; i < a.bag.size(); ++i) {
        if (a.bag[i].item.originGame != b.bag[i].item.originGame || a.bag[i].item.id != b.bag[i].item.id ||
            a.bag[i].bagFlags != b.bag[i].bagFlags) {
            return false;
        }
    }
    return true;
}

std::vector<uint8_t> SqpOrigins(const SqpComposed& c, uint16_t id) {
    std::vector<uint8_t> out;
    for (const ComboLogicBagItem& b : c.bag) {
        if (b.item.id == id) {
            out.push_back(b.item.originGame);
        }
    }
    return out;
}

/** Q7: freeze a paired record whose only comboFlags are #1652's two bag bits
 *  (stick 0x08, nut 0x10), set the way the creation applies them. */
void SqpFreezeBags(bool stick, bool nut) {
    SqpFreeze(false);
    ComboSettingsRecord rec;
    Combo_ComboSettingsDefaults(&rec);
    rec.comboFlags = 0u;
    Combo_ComboSettingsApplyCreationBagShuffles(&rec, stick, nut);
    Combo_FreezeComboSettings(&rec);
}

/** #1702 C7: freeze a paired record whose only comboFlags bit is the Shared
 *  Bombchu Bag bit (0x80). Raw, through the freeze: since C8 the creation writes it
 *  beside 0x40, which no reader here needs. */
void SqpFreezeChuBag() {
    SqpFreeze(false);
    ComboSettingsRecord rec;
    Combo_ComboSettingsDefaults(&rec);
    rec.comboFlags = (uint8_t)RSBS_COMBO_FLAG_SHARED_BOMBCHU_BAG;
    Combo_FreezeComboSettings(&rec);
}

/** #1702 C3: freeze a paired record with OoT's own Child's Wallet shuffle (comboFlags
 *  0x20) as @p ootShuffles and the derived own-child-wallets marker as @p marker,
 *  as the creation writes them (Combo_OwnChildWalletsMarkerFor). */
void SqpFreezeOwnWallets(bool ootShuffles, bool marker) {
    SqpFreeze(false);
    ComboSettingsRecord rec;
    Combo_ComboSettingsDefaults(&rec);
    rec.comboFlags = 0u;
    Combo_ComboSettingsApplyCreationWalletChuShuffles(&rec, ootShuffles, false);
    Combo_FreezeComboSettingsEx2(&rec, NULL, marker ? (uint32_t)RSBS_XITEM2_OWN_CHILD_WALLETS : 0u);
}

/** #1702 C6: freeze a paired record from the defaults with @p rules2 as the second
 *  rules word (a split bit, or 0 for a world made before C6). */
void SqpFreezeRules2(uint32_t rules2) {
    SqpFreeze(false);
    ComboSettingsRecord rec;
    Combo_ComboSettingsDefaults(&rec);
    Combo_FreezeComboSettingsEx2(&rec, NULL, rules2);
}

/** Q7: puts the process's registered stand-ins back on every exit, so a leg may
 *  clear or replace them. */
struct SqpStandInGuard {
    uint16_t stick;
    uint16_t nut;
    uint16_t chu; // #1702 C8: the shared Bombchu Bag's, restored like the other two
    SqpStandInGuard()
        : stick(Combo_SharedCreditStandInRegistered((uint8_t)GAME_MM, RSBS_SHARED_RES_STICK_TIER)),
          nut(Combo_SharedCreditStandInRegistered((uint8_t)GAME_MM, RSBS_SHARED_RES_NUT_TIER)),
          chu(Combo_SharedCreditStandInRegistered((uint8_t)GAME_MM, RSBS_SHARED_RES_BOMBCHU_BAG_TIER)) {
    }
    void Restore() const {
        Combo_TestClearSharedCreditStandIns();
        if (stick != 0u) {
            (void)Combo_RegisterSharedCreditStandIn((uint8_t)GAME_MM, RSBS_SHARED_RES_STICK_TIER, stick);
        }
        if (nut != 0u) {
            (void)Combo_RegisterSharedCreditStandIn((uint8_t)GAME_MM, RSBS_SHARED_RES_NUT_TIER, nut);
        }
        if (chu != 0u) {
            (void)Combo_RegisterSharedCreditStandIn((uint8_t)GAME_MM, RSBS_SHARED_RES_BOMBCHU_BAG_TIER, chu);
        }
    }
    ~SqpStandInGuard() {
        Restore();
    }
    SqpStandInGuard(const SqpStandInGuard&) = delete;
    SqpStandInGuard& operator=(const SqpStandInGuard&) = delete;
};

/** Q7: the same composed result, field by field: every bag row (flags and pairId
 *  included), the pool index, the trimmed list and the result's counters. */
bool SqpSameCompose(const SqpComposed& a, const SqpComposed& b) {
    if (a.status != b.status || a.bag.size() != b.bag.size() || a.poolIndex != b.poolIndex || a.trimmed != b.trimmed ||
        a.res.bagCount != b.res.bagCount || a.res.sharedCredits != b.res.sharedCredits ||
        a.res.sharedPairs != b.res.sharedPairs || a.res.sharedSpares != b.res.sharedSpares ||
        a.res.noOrigin != b.res.noOrigin) {
        return false;
    }
    for (int g = 0; g < (int)RSBS_FOREIGN_POOL_ORIGIN_COUNT; ++g) {
        if (a.res.perGame[g].plentiful != b.res.perGame[g].plentiful) {
            return false;
        }
        for (int d = 0; d < RSBS_COMBO_COMPOSE_COUNT; ++d) {
            if (a.res.perGame[g].rows[d] != b.res.perGame[g].rows[d]) {
                return false;
            }
        }
    }
    for (size_t i = 0; i < a.bag.size(); ++i) {
        const ComboLogicBagItem& x = a.bag[i];
        const ComboLogicBagItem& y = b.bag[i];
        if (x.item.originGame != y.item.originGame || x.item.id != y.item.id || x.bagFlags != y.bagFlags ||
            x.pairId != y.pairId || x.itemClass != y.itemClass) {
            return false;
        }
    }
    return true;
}

/** Q7: bag rows of (origin, id) carrying the credit with far id @p pairId; and
 *  every credited row of any kind. */
int SqpCredited(const SqpComposed& c, uint8_t origin, uint16_t id, uint16_t pairId) {
    int n = 0;
    for (const ComboLogicBagItem& b : c.bag) {
        if (b.item.originGame == origin && b.item.id == id && (b.bagFlags & RSBS_COMBO_BAG_SHARED_CREDIT) != 0u &&
            b.pairId == pairId) {
            n++;
        }
    }
    return n;
}

int SqpCreditedAny(const SqpComposed& c) {
    int n = 0;
    for (const ComboLogicBagItem& b : c.bag) {
        n += ((b.bagFlags & RSBS_COMBO_BAG_SHARED_CREDIT) != 0u) ? 1 : 0;
    }
    return n;
}

} // namespace

TestResult Test_SharedQuantityPolicy(void) {
    printf("[TEST] shared-quantity-policy: trim capacity-like shared families to the shared maximum (lane K13)\n");
    const SqpGuard guard;
    SQP_ASSERT(guard.installed, "both synthetic classification sources installed");
    const uint8_t O = (uint8_t)GAME_OOT;
    const uint8_t M = (uint8_t)GAME_MM;

    // ---- Q1: the policy table --------------------------------------------------
    SqpFreeze(false);
    {
        const uint8_t trimTier[] = { RSBS_SHARED_RES_WALLET_TIER,  RSBS_SHARED_RES_MAGIC_LEVEL,
                                     RSBS_SHARED_RES_QUIVER_TIER,  RSBS_SHARED_RES_BOMB_BAG_TIER,
                                     RSBS_SHARED_RES_STICK_TIER,   RSBS_SHARED_RES_NUT_TIER,
                                     RSBS_SHARED_RES_HOOKSHOT_TIER };
        const uint8_t keepAll[] = { RSBS_SHARED_RES_RUPEES,         RSBS_SHARED_RES_HEALTH_CURRENT,
                                    RSBS_SHARED_RES_MAGIC_CURRENT,  RSBS_SHARED_RES_ARROW_COUNT,
                                    RSBS_SHARED_RES_BOMB_COUNT,     RSBS_SHARED_RES_BOMBCHU_COUNT,
                                    RSBS_SHARED_RES_STICK_COUNT,    RSBS_SHARED_RES_NUT_COUNT,
                                    RSBS_SHARED_RES_TRIFORCE_PIECES };
        ComboSharedQuantityPolicy p;
        SQP_ASSERT(Combo_SharedQuantityPolicyOf(RSBS_SHARED_RES_HEALTH_QUARTERS, &p) &&
                       p.policy == RSBS_SHARED_QTY_TRIM_TO_SHARED_MAX && p.budget == RSBS_SHARED_QTY_BUDGET_HEALTH,
                   "Q1: health is TRIM_TO_SHARED_MAX by the health budget");
        SQP_ASSERT(Combo_SharedQuantityPolicyOf(RSBS_SHARED_RES_DOUBLE_DEFENSE, &p) &&
                       p.policy == RSBS_SHARED_QTY_TRIM_TO_SHARED_MAX && p.budget == RSBS_SHARED_QTY_BUDGET_TIER &&
                       p.fixedCap == 1u,
                   "Q1: double defense is a TIER trim capped at one copy");
        for (const uint8_t k : trimTier) {
            SQP_ASSERT(Combo_SharedQuantityPolicyOf(k, &p) && p.policy == RSBS_SHARED_QTY_TRIM_TO_SHARED_MAX &&
                           p.budget == RSBS_SHARED_QTY_BUDGET_TIER && p.fixedCap == 0u,
                       "Q1: every always-shared capacity tier is a TIER trim");
        }
        for (const uint8_t k : keepAll) {
            SQP_ASSERT(Combo_SharedQuantityPolicyOf(k, &p) && p.policy == RSBS_SHARED_QTY_KEEP_ALL,
                       "Q1: rupees, current health/magic, every ammo count, bombchus and triforce pieces are KEEP_ALL");
        }
        SQP_ASSERT(Combo_SharedQuantityPolicyOf(RSBS_SHARED_RES_OCARINA_TIER, &p) &&
                       p.policy == RSBS_SHARED_QTY_KEEP_ALL,
                   "Q1: an UNARMED shared ocarina keeps each game's own copies");
        SQP_ASSERT(!Combo_SharedQuantityPolicyOf(RSBS_SHARED_RES_NONE, &p) && p.policy == RSBS_SHARED_QTY_KEEP_ALL &&
                       !Combo_SharedQuantityPolicyOf((uint8_t)RSBS_SHARED_RES_KIND_COUNT, &p),
                   "Q1: a kind that is not a real shared resource is refused as KEEP_ALL");
        // #879 retired the Shared Ocarina rule: an older record that still
        // carries the bit arms nothing, so its ocarina copies stay untrimmed.
        SqpFreeze(true);
        SQP_ASSERT(Combo_SharedQuantityPolicyOf(RSBS_SHARED_RES_OCARINA_TIER, &p) &&
                       p.policy == RSBS_SHARED_QTY_KEEP_ALL,
                   "Q1: a record carrying the retired shared-ocarina bit keeps each game's own copies (#879)");
        SqpFreeze(false);

        // #1702 C7: the shared Bombchu Bag tier. P1 unarmed (every world before
        // C8) keeps each game's copies untouched: catches the arming answering
        // true (mutation 1). P2 armed, a TIER trim with ceilings 3 / 3: catches a
        // wrong row. P3 the budget arithmetic with MM copies above 0, the only
        // leg a wrong ceilingMM reaches through the budget (mutation 6: OoT 3 /
        // MM 2 would read -1, kept whole); with MM at 0 the unequal-ceiling test
        // never runs.
        const uint8_t kChuBag = (uint8_t)RSBS_SHARED_RES_BOMBCHU_BAG_TIER;
        SQP_ASSERT(Combo_SharedQuantityPolicyOf(kChuBag, &p) && p.policy == RSBS_SHARED_QTY_KEEP_ALL &&
                       p.budget == RSBS_SHARED_QTY_BUDGET_NONE && p.ceilingOoT == 0u && p.ceilingMM == 0u &&
                       Combo_SharedQuantityTierBudget(&p, 4, 0) == -1,
                   "P1 (#1702 C7): an UNARMED Bombchu Bag tier keeps each game's own copies");
        SqpFreezeChuBag();
        SQP_ASSERT(Combo_SharedQuantityPolicyOf(kChuBag, &p) && p.policy == RSBS_SHARED_QTY_TRIM_TO_SHARED_MAX &&
                       p.budget == RSBS_SHARED_QTY_BUDGET_TIER && p.fixedCap == 0u && p.ceilingOoT == 3u &&
                       p.ceilingMM == 3u,
                   "P2 (#1702 C7): the armed Bombchu Bag tier is a TIER trim with ceilings 3 / 3");
        SQP_ASSERT(Combo_SharedQuantityTierBudget(&p, 3, 2) == 3 && Combo_SharedQuantityTierBudget(&p, 4, 0) == 4,
                   "P3 (#1702 C7): OoT 3 / MM 2 keeps 3 and OoT 4 / MM 0 keeps 4");

        // #1702 C6: Shared Bomb Bags off (the split bit) keeps each game's own bomb
        // bags whole: KEEP_ALL, no budget, no ceilings, so 3 / 3 is not trimmed and
        // nothing is credited. A world made before C6 (word 0) still trims to the
        // shared 3. The Bombchu split bit leaves the bag tier alone. Catches the
        // arming ignoring the split bit (the bag tier trimmed in a split world, and
        // Majora's Mask's logic credited with Ocarina of Time's bags), and the bag
        // tier keyed on the wrong bit.
        SqpFreezeRules2((uint32_t)RSBS_XITEM2_SPLIT_BOMB_BAGS);
        SQP_ASSERT(Combo_SharedQuantityPolicyOf(RSBS_SHARED_RES_BOMB_BAG_TIER, &p) &&
                       p.policy == RSBS_SHARED_QTY_KEEP_ALL && p.budget == RSBS_SHARED_QTY_BUDGET_NONE &&
                       p.ceilingOoT == 0u && p.ceilingMM == 0u && Combo_SharedQuantityTierBudget(&p, 3, 3) == -1,
                   "P4 (#1702 C6): with the bomb bags split each game keeps its own three bags");
        SqpFreezeRules2((uint32_t)RSBS_XITEM2_SPLIT_BOMBCHU);
        SQP_ASSERT(Combo_SharedQuantityPolicyOf(RSBS_SHARED_RES_BOMB_BAG_TIER, &p) &&
                       p.policy == RSBS_SHARED_QTY_TRIM_TO_SHARED_MAX && p.budget == RSBS_SHARED_QTY_BUDGET_TIER &&
                       p.ceilingOoT == 3u && p.ceilingMM == 3u && Combo_SharedQuantityTierBudget(&p, 3, 3) == 3,
                   "P5 (#1702 C6): the Bombchu split bit alone leaves the shared bomb bags trimmed to 3");
        SqpFreezeRules2(0u);
        SQP_ASSERT(Combo_SharedQuantityPolicyOf(RSBS_SHARED_RES_BOMB_BAG_TIER, &p) &&
                       p.policy == RSBS_SHARED_QTY_TRIM_TO_SHARED_MAX && Combo_SharedQuantityTierBudget(&p, 3, 3) == 3,
                   "P6 (#1702 C6): a world made before C6 (word 0) still trims the shared bomb bags to 3");
        SqpFreeze(false);

        // #1702 C3 (D2): the wallet tier in split files. W1 the marker beside OoT's
        // own shuffle (0x20) keeps every copy: catches the keep-all branch dropped
        // (a TIER trim would credit OoT its first wallet from an MM copy). W2 the
        // marker alone (only MM shuffles its own, its Child's Wallet a kind-0 id)
        // trims 2 / 2 as a world with no Child's Wallet shuffled: catches the branch
        // reading the marker alone. W3 a released 0x20 file (no marker) is today's
        // trim: catches the branch reading 0x20 alone.
        const uint8_t kWallet = (uint8_t)RSBS_SHARED_RES_WALLET_TIER;
        SqpFreezeOwnWallets(true, true);
        const bool w1 = Combo_SharedQuantityPolicyOf(kWallet, &p) && p.policy == RSBS_SHARED_QTY_KEEP_ALL &&
                        p.budget == RSBS_SHARED_QTY_BUDGET_NONE && Combo_SharedQuantityTierBudget(&p, 2, 2) == -1;
        SqpFreezeOwnWallets(false, true);
        const bool w2 = Combo_SharedQuantityPolicyOf(kWallet, &p) && p.policy == RSBS_SHARED_QTY_TRIM_TO_SHARED_MAX &&
                        p.ceilingOoT == 2u && p.ceilingMM == 2u && Combo_SharedQuantityTierBudget(&p, 2, 2) == 2;
        SqpFreezeOwnWallets(true, false);
        const bool w3 = Combo_SharedQuantityPolicyOf(kWallet, &p) && p.policy == RSBS_SHARED_QTY_TRIM_TO_SHARED_MAX &&
                        Combo_SharedQuantityTierBudget(&p, 3, 2) == -1 && Combo_SharedQuantityTierBudget(&p, 2, 2) == 2;
        printf("[TEST] W (#1702 C3) wallet tier: split + 0x20 keep-all %d, split MM-only trim %d, released 0x20 trim "
               "%d (expected 1 1 1)\n",
               w1 ? 1 : 0, w2 ? 1 : 0, w3 ? 1 : 0);
        SQP_ASSERT(w1, "W1 (#1702 C3): a split file where OoT shuffles its own Child's Wallet keeps every wallet copy");
        SQP_ASSERT(w2, "W2 (#1702 C3): an MM-only split file trims the wallet tier 2 / 2 as before");
        SQP_ASSERT(w3, "W3 (#1702 C3): a released 0x20 file (no marker) keeps today's wallet-tier trim");
        // #1702 C5: under the Shared Child's Wallet rule both pools carry three
        // Progressive Wallets (MM's third replaces its RI_WALLET_CHILD; the first
        // copy found is the pair's Child's Wallet), so the family is 3 / 3: trimmed
        // to 3 and credited. OoT's Tycoon's Wallet makes the ceilings unequal and
        // keeps every copy; Plentiful copies are surplus and raise no ceiling.
        // Catches the rule word read as the split marker (KEEP_ALL at 3 / 3).
        SqpFreezeRules2((uint32_t)RSBS_XITEM2_SHARED_CHILD_WALLET);
        const bool w4 = Combo_SharedQuantityPolicyOf(kWallet, &p) && p.policy == RSBS_SHARED_QTY_TRIM_TO_SHARED_MAX &&
                        p.budget == RSBS_SHARED_QTY_BUDGET_TIER && Combo_SharedQuantityTierBudget(&p, 3, 3) == 3 &&
                        Combo_SharedQuantityTierBudget(&p, 4, 3) == -1;
        printf("[TEST] W4 (#1702 C5) wallet tier under the Shared Child's Wallet rule: 3 / 3 trimmed to 3, 4 / 3 kept "
               "whole %d (expected 1)\n",
               w4 ? 1 : 0);
        SQP_ASSERT(w4, "W4 (#1702 C5): under the Shared Child's Wallet rule the 3 / 3 wallet family trims to 3");
        SqpFreeze(false);
    }

    // ---- T: #1702 C4, the compose guard's flag (KEEP_WALLET_TIER) ------------------
    // T1 both games reach the Tycoon's (3 / 3): the trim keeps 3 and credits them
    // (today's TIER trim). T2 the same pool with KEEP_WALLET_TIER keeps all 6, credits
    // none, and still trims the quivers: catches the flag ignored (3 kept, credited)
    // and the flag read as KEEP_ALL (6 quivers). T3 the flag alone is a KNOWN flag
    // (status OK): catches it left out of RSBS_COMBO_QUANTITY_FLAGS_KNOWN. T4 only
    // MM's pool reaches 3 (2 / 3) with no flag: unequal ceilings keep all 5, uncredited.
    {
        SqpFreeze(false);
        SqpPool wallets;
        wallets.Add(O, kSqpWallet, 3);
        wallets.Add(O, kSqpQuiver, 3);
        wallets.Add(M, kSqpWallet, 3);
        wallets.Add(M, kSqpQuiver, 3);
        const SqpComposed t1 = SqpCompose(wallets, 0x1702C4u, 0u);
        const SqpComposed t2 = SqpCompose(wallets, 0x1702C4u, (uint16_t)RSBS_COMBO_QUANTITY_KEEP_WALLET_TIER);
        SqpPool mmOnly;
        mmOnly.Add(O, kSqpWallet, 2);
        mmOnly.Add(M, kSqpWallet, 3);
        const SqpComposed t4 = SqpCompose(mmOnly, 0x1702C4u, 0u);
        const int t1Credited = SqpCredited(t1, O, kSqpWallet, kSqpWallet) + SqpCredited(t1, M, kSqpWallet, kSqpWallet);
        const int t2Credited = SqpCredited(t2, O, kSqpWallet, kSqpWallet) + SqpCredited(t2, M, kSqpWallet, kSqpWallet);
        const int t4Credited = SqpCredited(t4, O, kSqpWallet, kSqpWallet) + SqpCredited(t4, M, kSqpWallet, kSqpWallet);
        printf("[TEST] T (#1702 C4) wallet tier: 3/3 keeps %d credits %d; with KEEP_WALLET_TIER status %d keeps %d "
               "credits %d quivers %d; 2/3 keeps %d credits %d (expected 3 3, 0 6 0 3, 5 0)\n",
               SqpBoth(t1, kSqpWallet), t1Credited, t2.status, SqpBoth(t2, kSqpWallet), t2Credited,
               SqpBoth(t2, kSqpQuiver), SqpBoth(t4, kSqpWallet), t4Credited);
        SQP_ASSERT(t1.status == RSBS_COMBO_LOGIC_OK && SqpBoth(t1, kSqpWallet) == 3 && t1Credited == 3,
                   "T1 (#1702 C4): both games at the Tycoon's (3 / 3) trim the wallet tier to 3, credited");
        SQP_ASSERT(t2.status == RSBS_COMBO_LOGIC_OK,
                   "T3 (#1702 C4): KEEP_WALLET_TIER alone is a known quantity flag, never refused");
        SQP_ASSERT(SqpBoth(t2, kSqpWallet) == 6 && t2Credited == 0,
                   "T2 (#1702 C4): KEEP_WALLET_TIER keeps every wallet copy and credits none");
        SQP_ASSERT(SqpBoth(t2, kSqpQuiver) == 3,
                   "T2 (#1702 C4): KEEP_WALLET_TIER leaves every other kind trimmed (quivers 3 / 3 keep 3)");
        SQP_ASSERT(t4.status == RSBS_COMBO_LOGIC_OK && SqpBoth(t4, kSqpWallet) == 5 && t4Credited == 0,
                   "T4 (#1702 C4): only MM's pool at the Tycoon's (2 / 3) keeps all 5 wallets, uncredited");
    }

    // ---- T5: #1932 / #1938, the wallet family over every combination -------------
    // The pools each game's generator builds (item_pool.cpp: OoT's 2 + Shared Child's
    // Wallet rule + its Tycoon's Wallet - its starting wallet, one PLENTIFUL spare;
    // GeneratePools.cpp: MM's 2 + rule + its Tycoon's Wallet, one PLENTIFUL copy per
    // pool entry), composed with the flag the creation sets from the two tops
    // (Combo_KeepWalletTierFor, Infinite Upgrades off). The expected numbers are
    // #1938's table plus OoT's starting Adult's (1) and Giant's (2) Wallet, checked
    // by hand: kept copies and credited copies for Plentiful none / OoT / MM / both.
    // Catches the guard reading pool counts instead of tops (the start rows with
    // only OoT's Tycoon's Wallet, which the old guard trimmed to 2 / 3 / 4 / 4 and
    // credited: OoT's logic then counted an MM copy as its Tycoon's Wallet), a spare
    // per game instead of the larger, and the credit given to a game with no row.
    // Then OoT's infinite wallet (Progressive, starting Adult's: 2 / 2) keeps all
    // 4 uncredited, where equal tops alone would trim to 2 and credit them.
    {
        struct SqpWalletCase {
            int rule;      // the Shared Child's Wallet rule
            int ootTycoon; // OoT's Include Tycoon Wallet
            int mmTycoon;  // MM's RO_SHUFFLE_TYCOON_WALLET
            int start;     // OoT's starting wallet (0 under the rule)
            int kept[4];   // Plentiful none / OoT / MM / both
            int credit[4];
        };
        static const SqpWalletCase kSqpWalletCases[] = {
            // #1938's table (no start)
            { 0, 0, 0, 0, { 2, 3, 4, 4 }, { 2, 3, 4, 4 } },
            { 0, 1, 0, 0, { 5, 6, 7, 8 }, { 0, 0, 0, 0 } },
            { 0, 0, 1, 0, { 5, 6, 8, 9 }, { 0, 0, 0, 0 } },
            { 0, 1, 1, 0, { 3, 4, 6, 6 }, { 3, 4, 6, 6 } },
            { 1, 0, 0, 0, { 3, 4, 6, 6 }, { 3, 4, 6, 6 } },
            { 1, 1, 0, 0, { 7, 8, 10, 11 }, { 0, 0, 0, 0 } },
            { 1, 0, 1, 0, { 7, 8, 11, 12 }, { 0, 0, 0, 0 } },
            { 1, 1, 1, 0, { 4, 5, 8, 8 }, { 4, 5, 8, 8 } },
            // OoT's starting Adult's Wallet
            { 0, 0, 0, 1, { 2, 3, 4, 4 }, { 2, 3, 4, 4 } },
            { 0, 1, 0, 1, { 4, 5, 6, 7 }, { 0, 0, 0, 0 } }, // #1932: was 2 / 3 / 4 / 4, credited
            { 0, 0, 1, 1, { 4, 5, 7, 8 }, { 0, 0, 0, 0 } },
            { 0, 1, 1, 1, { 5, 6, 8, 9 }, { 0, 0, 0, 0 } },
            // OoT's starting Giant's Wallet (OoT has no required copy without a Tycoon's)
            { 0, 0, 0, 2, { 2, 3, 4, 4 }, { 0, 3, 0, 4 } },
            { 0, 1, 0, 2, { 3, 4, 5, 6 }, { 0, 0, 0, 0 } }, // #1932: was 2 / 3 / 4 / 4, credited
            { 0, 0, 1, 2, { 3, 4, 6, 7 }, { 0, 0, 0, 0 } },
            { 0, 1, 1, 2, { 4, 5, 7, 8 }, { 0, 0, 0, 0 } },
        };
        int failures = 0;
        for (const SqpWalletCase& wc : kSqpWalletCases) {
            for (int plenty = 0; plenty < 4; plenty++) {
                const bool ootPlenty = (plenty & 1) != 0;
                const bool mmPlenty = (plenty & 2) != 0;
                SqpFreezeRules2(wc.rule != 0 ? (uint32_t)RSBS_XITEM2_SHARED_CHILD_WALLET : 0u);
                const int nO = 2 + wc.rule + wc.ootTycoon - wc.start;
                const int nM = 2 + wc.rule + wc.mmTycoon;
                SqpPool pool;
                pool.Add(O, kSqpWallet, nO);
                pool.Add(O, kSqpWallet, ootPlenty ? 1 : 0, RSBS_COMBO_POOL_PLENTIFUL);
                pool.Add(M, kSqpWallet, nM);
                pool.Add(M, kSqpWallet, mmPlenty ? nM : 0, RSBS_COMBO_POOL_PLENTIFUL);
                const bool keepWhole =
                    Combo_KeepWalletTierFor(wc.ootTycoon != 0 ? 3u : 2u, wc.mmTycoon != 0 ? 3u : 2u, false);
                const SqpComposed c =
                    SqpCompose(pool, 0x1932u, keepWhole ? (uint16_t)RSBS_COMBO_QUANTITY_KEEP_WALLET_TIER : 0u);
                const int kept = SqpBoth(c, kSqpWallet);
                const int credited =
                    SqpCredited(c, O, kSqpWallet, kSqpWallet) + SqpCredited(c, M, kSqpWallet, kSqpWallet);
                if (c.status != RSBS_COMBO_LOGIC_OK || kept != wc.kept[plenty] || credited != wc.credit[plenty]) {
                    printf("[TEST] T5 FAIL: rule %d, Tycoon OoT %d MM %d, OoT start %d, Plentiful OoT %d MM %d: status "
                           "%d kept %d credited %d (expected %d %d)\n",
                           wc.rule, wc.ootTycoon, wc.mmTycoon, wc.start, ootPlenty ? 1 : 0, mmPlenty ? 1 : 0, c.status,
                           kept, credited, wc.kept[plenty], wc.credit[plenty]);
                    failures++;
                }
            }
        }
        // OoT's infinite wallet: Progressive with a starting Adult's Wallet (3 - 1 = 2
        // copies) against MM's 2, both tops 2.
        SqpFreezeRules2(0u);
        SqpPool inf;
        inf.Add(O, kSqpWallet, 2);
        inf.Add(M, kSqpWallet, 2);
        const bool infKeep = Combo_KeepWalletTierFor(2u, 2u, true);
        const SqpComposed ci = SqpCompose(inf, 0x1932u, infKeep ? (uint16_t)RSBS_COMBO_QUANTITY_KEEP_WALLET_TIER : 0u);
        const int infKept = SqpBoth(ci, kSqpWallet);
        const int infCredited = SqpCredited(ci, O, kSqpWallet, kSqpWallet) + SqpCredited(ci, M, kSqpWallet, kSqpWallet);
        printf("[TEST] T5 (#1932, #1938) wallet table: %d of %d combinations wrong (expected 0); OoT's infinite "
               "wallet 2 / 2 keeps %d credits %d (expected 4 0)\n",
               failures, (int)(sizeof(kSqpWalletCases) / sizeof(kSqpWalletCases[0])) * 4, infKept, infCredited);
        SQP_ASSERT(failures == 0, "T5 (#1932, #1938): the wallet family's kept and credited copies follow the table");
        SQP_ASSERT(ci.status == RSBS_COMBO_LOGIC_OK && infKept == 4 && infCredited == 0,
                   "T5 (#1932): OoT's infinite wallet keeps every wallet copy and credits none");
        SqpFreeze(false);
    }

    // ---- Q2: the budgets ---------------------------------------------------------
    {
        int pc = -1;
        int hc = -1;
        SQP_ASSERT(Combo_SharedQuantityHealthBudget(0u, -1, -1, &pc, &hc) == -1 && pc == 0 && hc == 0,
                   "Q2: an UNPUBLISHED (0) starting health is refused: no default three hearts");
        SQP_ASSERT(Combo_SharedQuantityHealthBudget(0x30u, -1, -1, &pc, &hc) == 68 && pc == 44 && hc == 6,
                   "Q2: three starting hearts is OoTMM's 44 pieces + 6 containers");
        SQP_ASSERT(Combo_SharedQuantityHealthBudget(0x30u, 88, 12, &pc, &hc) == 68 && pc == 44 && hc == 6,
                   "Q2: 0x30 over the shipped pools' 88 pieces + 12 containers is the same budget");
        SQP_ASSERT(Combo_SharedQuantityHealthBudget(0x40u, -1, -1, &pc, &hc) == 64 && pc == 44 && hc == 5,
                   "Q2: four starting hearts is 44 + 5");
        SQP_ASSERT(Combo_SharedQuantityHealthBudget(0x20u, -1, -1, &pc, &hc) == 72 && pc == 44 && hc == 7,
                   "Q2: two starting hearts is 44 + 7");
        SQP_ASSERT(Combo_SharedQuantityHealthBudget(0x130u, -1, -1, &pc, &hc) == 4 && pc == 4 && hc == 0,
                   "Q2: nineteen starting hearts leaves one heart of pieces");
        SQP_ASSERT(Combo_SharedQuantityHealthBudget(0x140u, -1, -1, &pc, &hc) == 0 && pc == 0 && hc == 0,
                   "Q2: twenty starting hearts leaves nothing to place");
        SQP_ASSERT(
            Combo_SharedQuantityHealthBudget(0x30u, 30, 20, &pc, &hc) == 68 && pc == 30 && hc == 10 &&
                pc + 4 * hc >= 68,
            "Q2: fourteen missing pieces move FOUR containers (rounded up: 30 + 40 quarters reach the 68-quarter "
            "bar; rounding down stopped at 66, half a heart short of the shared maximum)");
        SQP_ASSERT(Combo_SharedQuantityHealthBudget(0x30u, 32, 20, &pc, &hc) == 68 && pc == 32 && hc == 9 &&
                       pc + 4 * hc == 68,
                   "Q2: twelve missing pieces (a whole three hearts) move exactly three containers");
        SQP_ASSERT(Combo_SharedQuantityHealthBudget(0x30u, 88, 4, &pc, &hc) == 68 && pc == 52 && hc == 4,
                   "Q2: two missing containers move eight pieces the other way");

        const ComboSharedQuantityPolicy tier = { RSBS_SHARED_QTY_TRIM_TO_SHARED_MAX, RSBS_SHARED_QTY_BUDGET_TIER, 0u };
        const ComboSharedQuantityPolicy dd = { RSBS_SHARED_QTY_TRIM_TO_SHARED_MAX, RSBS_SHARED_QTY_BUDGET_TIER, 1u };
        const ComboSharedQuantityPolicy keep = { RSBS_SHARED_QTY_KEEP_ALL, RSBS_SHARED_QTY_BUDGET_NONE, 0u };
        SQP_ASSERT(Combo_SharedQuantityTierBudget(&tier, 3, 3) == 3, "Q2: equal ceilings 3/3 keep 3");
        SQP_ASSERT(Combo_SharedQuantityTierBudget(&tier, 2, 0) == 2, "Q2: a family only one game holds keeps it");
        SQP_ASSERT(Combo_SharedQuantityTierBudget(&tier, 2, 1) == -1 &&
                       Combo_SharedQuantityTierBudget(&tier, 1, 2) == -1,
                   "Q2: UNEQUAL ceilings keep every copy");
        SQP_ASSERT(Combo_SharedQuantityTierBudget(&dd, 1, 1) == 1 && Combo_SharedQuantityTierBudget(&dd, 2, 2) == 1,
                   "Q2: double defense is capped at one copy");
        SQP_ASSERT(Combo_SharedQuantityTierBudget(&keep, 3, 3) == -1, "Q2: a KEEP_ALL policy has no tier budget");
        // The real rows' ceilings (the give paths' tops): MM's pool holds two bomb
        // bags (its first is a vanilla shop's) but its ceiling is 3 like OoT's, so
        // 3/2 is an EQUAL-ceiling family trimmed to 3; the hookshot 2/1 is not; the
        // wallet is 2/2 until OoT's pool carries the tycoon's copy.
        ComboSharedQuantityPolicy real;
        SQP_ASSERT(Combo_SharedQuantityPolicyOf(RSBS_SHARED_RES_BOMB_BAG_TIER, &real) &&
                       Combo_SharedQuantityTierBudget(&real, 3, 2) == 3,
                   "Q2: bomb bags 3 (OoT) / 2 (MM) share ceiling 3 and keep 3");
        SQP_ASSERT(Combo_SharedQuantityPolicyOf(RSBS_SHARED_RES_HOOKSHOT_TIER, &real) &&
                       Combo_SharedQuantityTierBudget(&real, 2, 1) == -1,
                   "Q2: the hookshot's ceilings (2 vs 1) differ: every copy is kept");
        SQP_ASSERT(Combo_SharedQuantityPolicyOf(RSBS_SHARED_RES_WALLET_TIER, &real) &&
                       Combo_SharedQuantityTierBudget(&real, 2, 2) == 2 &&
                       Combo_SharedQuantityTierBudget(&real, 3, 2) == -1,
                   "Q2: wallets 2/2 keep 2; a tycoon OoT pool (3) raises OoT's ceiling past MM's and keeps all");
        SQP_ASSERT(Combo_SharedQuantityPolicyOf(RSBS_SHARED_RES_MAGIC_LEVEL, &real) &&
                       Combo_SharedQuantityTierBudget(&real, 2, 2) == 2,
                   "Q2: magic 2/2 keeps 2");

        int a = -1;
        int b = -1;
        Combo_SharedQuantitySplit(44, 36, 52, 0u, &a, &b);
        SQP_ASSERT(a == 18 && b == 26, "Q2: 44 pieces over 36/52 split 18/26 (proportional)");
        Combo_SharedQuantitySplit(44, 24, 52, 0u, &a, &b);
        SQP_ASSERT(a == 14 && b == 30, "Q2: 44 pieces over the pre-#6226 24/52 split 14/30");
        Combo_SharedQuantitySplit(6, 8, 4, 0u, &a, &b);
        SQP_ASSERT(a == 4 && b == 2, "Q2: 6 containers over 8/4 split 4/2");
        Combo_SharedQuantitySplit(6, 11, 4, 0u, &a, &b);
        SQP_ASSERT(a == 4 && b == 2, "Q2: 6 containers over the pre-#6226 11/4 split 4/2");
        Combo_SharedQuantitySplit(1, 1, 1, 0u, &a, &b);
        SQP_ASSERT(a == 1 && b == 0, "Q2: an exact tie goes to OoT on an even tie seed");
        Combo_SharedQuantitySplit(1, 1, 1, 1u, &a, &b);
        SQP_ASSERT(a == 0 && b == 1, "Q2: ... and to MM on an odd one");
        Combo_SharedQuantitySplit(2, 10, 1, 0u, &a, &b);
        SQP_ASSERT(a == 1 && b == 1, "Q2: every holder keeps a copy when the budget allows one each");
        Combo_SharedQuantitySplit(9, 3, 3, 0u, &a, &b);
        SQP_ASSERT(a == 3 && b == 3, "Q2: a budget covering every copy keeps them all");
    }

    // ---- Q3: the trim over the shipped shape ---------------------------------------
    const SqpPool shipped = SqpShippedShape();
    const SqpComposed full = SqpCompose(shipped, 0x0A11u, RSBS_COMBO_QUANTITY_KEEP_ALL);
    const SqpComposed trim = SqpCompose(shipped, 0x0A11u);
    SQP_ASSERT(full.status == RSBS_COMBO_LOGIC_OK && trim.status == RSBS_COMBO_LOGIC_OK, "Q3: both composes accepted");
    printf("[TEST] shared-quantity-policy: Q3 untrimmed bag %d rows (pieces %d, containers %d, double defense %d, "
           "quiver %d, hookshot %d, bombchu %d); trimmed bag %d rows (pieces %d = OoT %d + MM %d, containers %d = OoT "
           "%d + MM %d, double defense %d, quiver %d = OoT %d + MM %d, hookshot %d, bombchu %d); trimmed rows OoT %d "
           "MM %d\n",
           full.res.bagCount, SqpBoth(full, kSqpPiece), SqpBoth(full, kSqpContainer), SqpBoth(full, kSqpDoubleDefense),
           SqpBoth(full, kSqpQuiver), SqpBoth(full, kSqpHookshot), SqpBoth(full, kSqpBombchu), trim.res.bagCount,
           SqpBoth(trim, kSqpPiece), SqpCount(trim, O, kSqpPiece), SqpCount(trim, M, kSqpPiece),
           SqpBoth(trim, kSqpContainer), SqpCount(trim, O, kSqpContainer), SqpCount(trim, M, kSqpContainer),
           SqpBoth(trim, kSqpDoubleDefense), SqpBoth(trim, kSqpQuiver), SqpCount(trim, O, kSqpQuiver),
           SqpCount(trim, M, kSqpQuiver), SqpBoth(trim, kSqpHookshot), SqpBoth(trim, kSqpBombchu),
           trim.res.perGame[O].rows[RSBS_COMBO_COMPOSE_TRIMMED], trim.res.perGame[M].rows[RSBS_COMBO_COMPOSE_TRIMMED]);
    // The red half first: the untrimmed bag is the defect.
    SQP_ASSERT(SqpBoth(full, kSqpPiece) == 88 && SqpBoth(full, kSqpContainer) == 12 &&
                   SqpBoth(full, kSqpDoubleDefense) == 2 && SqpBoth(full, kSqpQuiver) == 6 && full.trimmed.empty() &&
                   full.res.perGame[O].rows[RSBS_COMBO_COMPOSE_TRIMMED] == 0 &&
                   full.res.perGame[M].rows[RSBS_COMBO_COMPOSE_TRIMMED] == 0,
               "Q3 RED HALF: KEEP_ALL composes every copy: 88 pieces, 12 containers, 2 double defenses, 6 quivers");
    SQP_ASSERT(SqpBoth(trim, kSqpPiece) == 44 && SqpBoth(trim, kSqpContainer) == 6,
               "Q3: the trimmed bag holds exactly 44 pieces + 6 containers across both games");
    SQP_ASSERT(SqpCount(trim, O, kSqpPiece) == 18 && SqpCount(trim, M, kSqpPiece) == 26 &&
                   SqpCount(trim, O, kSqpContainer) == 4 && SqpCount(trim, M, kSqpContainer) == 2,
               "Q3: the spread is proportional, so both worlds keep heart checks");
    SQP_ASSERT(SqpBoth(trim, kSqpDoubleDefense) == 1, "Q3: exactly one double defense");
    SQP_ASSERT(SqpBoth(trim, kSqpQuiver) == 3 && SqpCount(trim, O, kSqpQuiver) >= 1 &&
                   SqpCount(trim, M, kSqpQuiver) >= 1,
               "Q3: a kind with N max and 2N copies keeps exactly N, at least one per game");
    SQP_ASSERT(SqpBoth(trim, kSqpHookshot) == 3 && SqpCount(trim, O, kSqpHookshot) == 2 &&
                   SqpCount(trim, M, kSqpHookshot) == 1,
               "Q3: the unequal-ceiling hookshot (2 vs 1) keeps every copy");
    SQP_ASSERT(SqpBoth(trim, kSqpOcarina) == 3,
               "Q3: the 2 + 1 ocarina keeps every copy (unarmed here; armed, its ceilings 2 vs 1 differ too)");
    SQP_ASSERT(SqpBoth(trim, kSqpBombchu) == 10 && SqpBoth(full, kSqpBombchu) == 10,
               "Q3: bombchus (a KEEP_ALL kind, PROGRESSION) are untouched");
    SQP_ASSERT(trim.res.perGame[O].rows[RSBS_COMBO_COMPOSE_RENEWABLE] == 20 &&
                   trim.res.perGame[M].rows[RSBS_COMBO_COMPOSE_RENEWABLE] == 20 &&
                   full.res.perGame[O].rows[RSBS_COMBO_COMPOSE_RENEWABLE] == 20 &&
                   full.res.perGame[M].rows[RSBS_COMBO_COMPOSE_RENEWABLE] == 20,
               "Q3: rupees (KEEP_ALL, renewable) are untouched: every one still goes to its own game's junk pass");
    for (const int idx : trim.trimmed) {
        SQP_ASSERT(shipped.rows[(size_t)idx].item.id != kSqpRupee && shipped.rows[(size_t)idx].item.id != kSqpBombchu,
                   "Q3: no KEEP_ALL row is ever trimmed");
    }
    // Filler accounting: per origin, what the trim removed == what the untrimmed
    // bag held beyond the trimmed one == the listed trimmed rows of that origin.
    const uint8_t games[2] = { O, M };
    for (const uint8_t g : games) {
        int untrimmedG = 0;
        int trimmedG = 0;
        int listedG = 0;
        for (const ComboLogicBagItem& b : full.bag) {
            untrimmedG += (b.item.originGame == g) ? 1 : 0;
        }
        for (const ComboLogicBagItem& b : trim.bag) {
            trimmedG += (b.item.originGame == g) ? 1 : 0;
        }
        for (const int idx : trim.trimmed) {
            listedG += (shipped.rows[(size_t)idx].item.originGame == g) ? 1 : 0;
        }
        SQP_ASSERT(trim.res.perGame[g].rows[RSBS_COMBO_COMPOSE_TRIMMED] == untrimmedG - trimmedG &&
                       listedG == untrimmedG - trimmedG,
                   "Q3: every removed copy is counted as filler under its ORIGIN game and listed");
        int sum = 0;
        for (int d = 0; d < RSBS_COMBO_COMPOSE_COUNT; ++d) {
            sum += trim.res.perGame[g].rows[d];
        }
        int poolG = 0;
        for (const ComboLogicPoolRow& r : shipped.rows) {
            poolG += (r.item.originGame == g) ? 1 : 0;
        }
        SQP_ASSERT(sum == poolG, "Q3: every pool row keeps exactly one disposition");
    }
    SQP_ASSERT((int)trim.trimmed.size() == 44 + 6 + 1 + 3, "Q3: 44 pieces + 6 containers + 1 DD + 3 quivers trimmed");
    for (size_t i = 1; i < trim.poolIndex.size(); ++i) {
        SQP_ASSERT(trim.poolIndex[i] > trim.poolIndex[i - 1], "Q3: the bag is a STABLE filter of the pool");
    }
    for (size_t i = 1; i < trim.trimmed.size(); ++i) {
        SQP_ASSERT(trim.trimmed[i] > trim.trimmed[i - 1], "Q3: the trimmed list is in pool order");
    }
    // Determinism and the sensitivity control.
    const SqpComposed again = SqpCompose(shipped, 0x0A11u);
    SQP_ASSERT(SqpSameBag(trim, again), "Q3: the same seed composes the same bag and trims the same rows");
    int differing = 0;
    for (uint32_t s = 1; s <= 8; ++s) {
        const SqpComposed other = SqpCompose(shipped, 0x0A11u + s * 0x1000193u);
        SQP_ASSERT(other.status == RSBS_COMBO_LOGIC_OK && SqpBoth(other, kSqpPiece) == 44 &&
                       SqpBoth(other, kSqpContainer) == 6 && SqpBoth(other, kSqpDoubleDefense) == 1 &&
                       SqpBoth(other, kSqpQuiver) == 3,
                   "Q3: every seed keeps the same counts");
        differing += (other.trimmed != trim.trimmed) ? 1 : 0;
    }
    printf("[TEST] shared-quantity-policy: Q3 sensitivity: %d of 8 other seeds trimmed a different set of rows\n",
           differing);
    SQP_ASSERT(differing > 0, "Q3: a different seed trims different copies (the sensitivity control)");
    // Starting health.
    const SqpComposed start4 = SqpCompose(shipped, 0x0A11u, 0u, 0x30u, 0x40u);
    SQP_ASSERT(SqpBoth(start4, kSqpPiece) == 44 && SqpBoth(start4, kSqpContainer) == 5,
               "Q3: a four-heart starting bar (the larger of the two) keeps 44 + 5");
    // THE STARTING BAR IS PUBLISHED OR THE COMPOSE IS REFUSED (review of PR #744: a
    // zero-initialised request used to be read as three hearts).
    {
        const SqpComposed none = SqpCompose(shipped, 0x0A11u, 0u, 0u, 0u);
        const SqpComposed noOoT = SqpCompose(shipped, 0x0A11u, 0u, 0u, 0x30u);
        const SqpComposed noMM = SqpCompose(shipped, 0x0A11u, 0u, 0x30u, 0u);
        const SqpComposed keepNone = SqpCompose(shipped, 0x0A11u, RSBS_COMBO_QUANTITY_KEEP_ALL, 0u, 0u);
        SQP_ASSERT(none.status == RSBS_COMBO_LOGIC_ERR_BAD_REQUEST &&
                       noOoT.status == RSBS_COMBO_LOGIC_ERR_BAD_REQUEST &&
                       noMM.status == RSBS_COMBO_LOGIC_ERR_BAD_REQUEST && none.trimmed.empty(),
                   "Q3: a trimming request with either starting health unpublished (0) is REFUSED, never defaulted");
        SQP_ASSERT(keepNone.status == RSBS_COMBO_LOGIC_OK && keepNone.res.bagCount == full.res.bagCount,
                   "Q3: KEEP_ALL needs no starting health (nothing is trimmed)");
        // A two-heart world: 72 quarters of headroom, so 44 + 7.
        const SqpComposed two = SqpCompose(shipped, 0x0A11u, 0u, 0x20u, 0x20u);
        SQP_ASSERT(two.status == RSBS_COMBO_LOGIC_OK && SqpBoth(two, kSqpPiece) == 44 &&
                       SqpBoth(two, kSqpContainer) == 7,
                   "Q3: a two-heart world keeps 44 pieces + 7 containers");
        const SqpWalk w2 = SqpWalkHealth(SqpHeartRowsInterleaved(two.bag.data(), (int)two.bag.size()), 0x20u);
        const SqpWalk w2bad = SqpWalkHealth(SqpHeartRowsInterleaved(trim.bag.data(), (int)trim.bag.size()), 0x20u);
        printf("[TEST] shared-quantity-policy: Q3 two-heart world: its own bag %d pickups %d dead bar 0x%X; the "
               "three-heart bag from the same 0x20 start: %d pickups %d dead bar 0x%X\n",
               w2.pickups, w2.dead, (unsigned)w2.finalValue, w2bad.pickups, w2bad.dead, (unsigned)w2bad.finalValue);
        SQP_ASSERT(w2.pickups == 51 && w2.dead == 0 && w2.finalValue == (int)RSBS_SHARED_RES_MAX_HEALTH_QUARTERS,
                   "Q3: the two-heart bag fills the bar from 0x20 to exactly 320 with zero dead pickups");
        SQP_ASSERT(w2bad.finalValue == 0x130,
                   "Q3 RED HALF: the three-heart budget (what an unpublished start used to read as) leaves a "
                   "two-heart world at 19 hearts, a below-maximum reduction");
    }

    // THE OCARINA GATE, at composer level (review of PR #744: the 2 + 1 row above
    // is kept whole by its unequal ceilings whether armed or not, so it cannot see
    // the gate). 2 + 2 copies raise MM's effective ceiling to 2, equal to OoT's,
    // so an armed family would trim to 2. Since #879 retired the Shared Ocarina
    // rule the kind is never armed: a record carrying the old bit keeps all 4
    // copies, exactly as one without it does.
    {
        SqpPool oc;
        oc.Add(O, kSqpOcarina, 2);
        oc.Add(M, kSqpOcarina, 2);
        SqpFreeze(true);
        const SqpComposed withBit = SqpCompose(oc, 0x0C33u);
        SqpFreeze(false);
        const SqpComposed unarmed = SqpCompose(oc, 0x0C33u);
        printf("[TEST] shared-quantity-policy: Q3 ocarina 2 + 2: retired bit SET keeps %d, trims %d; bit CLEAR "
               "keeps %d, trims %d\n",
               SqpBoth(withBit, kSqpOcarina), (int)withBit.trimmed.size(), SqpBoth(unarmed, kSqpOcarina),
               (int)unarmed.trimmed.size());
        SQP_ASSERT(withBit.status == RSBS_COMBO_LOGIC_OK && SqpBoth(withBit, kSqpOcarina) == 4 &&
                       withBit.trimmed.empty(),
                   "Q3: a record carrying the retired shared-ocarina bit trimmed the ocarina family (#879)");
        SQP_ASSERT(unarmed.status == RSBS_COMBO_LOGIC_OK && SqpBoth(unarmed, kSqpOcarina) == 4 &&
                       unarmed.trimmed.empty(),
                   "Q3: an UNARMED ocarina (the frozen record does not share it) keeps all 4 copies");
    }

    // An unknown quantity flag is refused.
    {
        ComboLogicComposeRequest bad;
        memset(&bad, 0, sizeof(bad));
        bad.rows = shipped.rows.data();
        bad.rowCount = (int)shipped.rows.size();
        bad.startingHealthOoT = 0x30u; // published, so the flag alone is what is refused
        bad.startingHealthMM = 0x30u;
        bad.quantityFlags = 0x8000u;
        ComboLogicBagItem sink[1];
        SQP_ASSERT(Combo_Logic_ComposeBag(&bad, sink, 1, nullptr, nullptr) == RSBS_COMBO_LOGIC_ERR_BAD_REQUEST,
                   "Q3: an unknown quantity flag is refused, never ignored");
    }

    // ---- Q4: plentiful surplus is relative to the trimmed count ----------------------
    {
        SqpPool plentiful = SqpShippedShape();
        plentiful.Add(O, kSqpPiece, 4, RSBS_COMBO_POOL_PLENTIFUL);
        plentiful.Add(M, kSqpPiece, 2, RSBS_COMBO_POOL_PLENTIFUL);
        plentiful.Add(O, kSqpQuiver, 1, RSBS_COMBO_POOL_PLENTIFUL);
        plentiful.Add(M, kSqpQuiver, 1, RSBS_COMBO_POOL_PLENTIFUL);
        plentiful.Add(O, kSqpHookshot, 1, RSBS_COMBO_POOL_PLENTIFUL);
        plentiful.Add(O, kSqpDoubleDefense, 1, RSBS_COMBO_POOL_PLENTIFUL);
        const SqpComposed pc = SqpCompose(plentiful, 0x0B22u);
        printf("[TEST] shared-quantity-policy: Q4 plentiful: required pieces %d, surplus pieces %d; required quivers "
               "%d, surplus quivers %d; hookshots %d (surplus %d); double defense required %d surplus %d\n",
               SqpBoth(pc, kSqpPiece, 0), SqpBoth(pc, kSqpPiece, 1), SqpBoth(pc, kSqpQuiver, 0),
               SqpBoth(pc, kSqpQuiver, 1), SqpBoth(pc, kSqpHookshot), SqpBoth(pc, kSqpHookshot, 1),
               SqpBoth(pc, kSqpDoubleDefense, 0), SqpBoth(pc, kSqpDoubleDefense, 1));
        SQP_ASSERT(pc.status == RSBS_COMBO_LOGIC_OK, "Q4: accepted");
        SQP_ASSERT(SqpBoth(pc, kSqpPiece, 0) == 44 && SqpBoth(pc, kSqpContainer, 0) == 6 &&
                       SqpBoth(pc, kSqpQuiver, 0) == 3 && SqpBoth(pc, kSqpDoubleDefense, 0) == 1,
                   "Q4: the REQUIRED trim is unchanged by plentiful");
        SQP_ASSERT(SqpBoth(pc, kSqpPiece, 1) == 4, "Q4: surplus pieces keep one game's worth (max(4, 2))");
        SQP_ASSERT(SqpBoth(pc, kSqpQuiver, 1) == 1, "Q4: surplus quivers keep one game's worth (max(1, 1))");
        SQP_ASSERT(SqpBoth(pc, kSqpDoubleDefense, 1) == 1, "Q4: the one-sided surplus double defense stays");
        SQP_ASSERT(SqpBoth(pc, kSqpHookshot) == 4 && SqpBoth(pc, kSqpHookshot, 1) == 1,
                   "Q4: a family kept whole for unequal ceilings keeps its surplus too");
    }

    // ---- Q5: the play-side check through the real shared carrier ---------------------
    {
        const std::vector<SqpHeartRow> trimmedHearts = SqpHeartRowsInterleaved(trim.bag.data(), (int)trim.bag.size());
        const std::vector<SqpHeartRow> fullHearts = SqpHeartRowsInterleaved(full.bag.data(), (int)full.bag.size());
        const SqpWalk wt = SqpWalkHealth(trimmedHearts, 0x30u);
        const SqpWalk wf = SqpWalkHealth(fullHearts, 0x30u);
        // A second order: every OoT row first, then MM's.
        std::vector<SqpHeartRow> ootFirst;
        for (const SqpHeartRow& r : trimmedHearts) {
            if (r.origin == O) {
                ootFirst.push_back(r);
            }
        }
        for (const SqpHeartRow& r : trimmedHearts) {
            if (r.origin == M) {
                ootFirst.push_back(r);
            }
        }
        const SqpWalk wt2 = SqpWalkHealth(ootFirst, 0x30u);
        printf("[TEST] shared-quantity-policy: Q5 hearts: TRIMMED %d pickups, %d dead, bar 0x%X (OoT-first order: %d "
               "dead, bar 0x%X); UNTRIMMED %d pickups, %d dead, bar 0x%X\n",
               wt.pickups, wt.dead, (unsigned)wt.finalValue, wt2.dead, (unsigned)wt2.finalValue, wf.pickups, wf.dead,
               (unsigned)wf.finalValue);
        SQP_ASSERT(wt.pickups == 50 && wt.dead == 0 && wt.finalValue == (int)RSBS_SHARED_RES_MAX_HEALTH_QUARTERS,
                   "Q5: the trimmed pool's 50 heart pickups end the bar at exactly 320 with ZERO dead pickups");
        SQP_ASSERT(wt2.dead == 0 && wt2.finalValue == (int)RSBS_SHARED_RES_MAX_HEALTH_QUARTERS,
                   "Q5: ... in a second pickup order too");
        SQP_ASSERT(wf.pickups == 100 && wf.dead > 0 && wf.finalValue == (int)RSBS_SHARED_RES_MAX_HEALTH_QUARTERS,
                   "Q5 RED HALF: the untrimmed pool clamps: pickups past the 20-heart bar are dead");

        // The quiver (equal ceilings 3/3): the trimmed copies all count, in both orders.
        const std::vector<uint8_t> qTrim = SqpOrigins(trim, kSqpQuiver);
        const std::vector<uint8_t> qFull = SqpOrigins(full, kSqpQuiver);
        const std::vector<uint8_t> qTrimRev(qTrim.rbegin(), qTrim.rend());
        const SqpWalk qt = SqpWalkTier(RSBS_SHARED_RES_QUIVER_TIER, qTrim, 3, 3);
        const SqpWalk qt2 = SqpWalkTier(RSBS_SHARED_RES_QUIVER_TIER, qTrimRev, 3, 3);
        const SqpWalk qf = SqpWalkTier(RSBS_SHARED_RES_QUIVER_TIER, qFull, 3, 3);
        printf("[TEST] shared-quantity-policy: Q5 quiver: TRIMMED %d pickups %d dead tier %d (reversed: %d dead); "
               "UNTRIMMED %d pickups %d dead tier %d\n",
               qt.pickups, qt.dead, qt.finalValue, qt2.dead, qf.pickups, qf.dead, qf.finalValue);
        SQP_ASSERT(qt.dead == 0 && qt.finalValue == 3 && qt2.dead == 0 && qt2.finalValue == 3,
                   "Q5: the trimmed quivers reach tier 3 with no dead pickup, in either order");
        SQP_ASSERT(qf.dead == 3 && qf.finalValue == 3, "Q5 RED HALF: the untrimmed six quivers waste three");

        const SqpWalk dt = SqpWalkTier(RSBS_SHARED_RES_DOUBLE_DEFENSE, SqpOrigins(trim, kSqpDoubleDefense), 1, 1);
        const SqpWalk df = SqpWalkTier(RSBS_SHARED_RES_DOUBLE_DEFENSE, SqpOrigins(full, kSqpDoubleDefense), 1, 1);
        SQP_ASSERT(dt.pickups == 1 && dt.dead == 0 && dt.finalValue == 1 && df.pickups == 2 && df.dead == 1 &&
                       df.finalValue == 1,
                   "Q5: the one double defense is live; the untrimmed second is dead (red half)");

        // WHY THE HOOKSHOT IS KEPT WHOLE: its ceilings are 2 (OoT) and 1 (MM).
        const SqpWalk hMmFirst = SqpWalkTier(RSBS_SHARED_RES_HOOKSHOT_TIER, { M, O, O }, 2, 1);
        const SqpWalk hOoTFirst = SqpWalkTier(RSBS_SHARED_RES_HOOKSHOT_TIER, { O, O, M }, 2, 1);
        const SqpWalk hTrimBad = SqpWalkTier(RSBS_SHARED_RES_HOOKSHOT_TIER, { O, M }, 2, 1);
        printf("[TEST] shared-quantity-policy: Q5 hookshot kept whole: MM-first %d dead tier %d, OoT-first %d dead "
               "tier %d; a naive trim to one copy each, OoT first: tier %d\n",
               hMmFirst.dead, hMmFirst.finalValue, hOoTFirst.dead, hOoTFirst.finalValue, hTrimBad.finalValue);
        SQP_ASSERT(hMmFirst.finalValue == 2 && hOoTFirst.finalValue == 2 && hMmFirst.dead == 1 && hOoTFirst.dead == 1,
                   "Q5: the whole hookshot family reaches the longshot in every order, at exactly one dead pickup");
        SQP_ASSERT(hTrimBad.finalValue == 1,
                   "Q5: a trim to one OoT + one MM hookshot loses the longshot when OoT's comes first (the hazard the "
                   "unequal-ceiling rule exists for)");
    }

    // ---- Q6: THE SHARED-QUANTITY CREDIT (#1367 R5; combo_logic.h) -------------------
    // Q5 shows the play side: every kept copy of an equal-ceiling family raises the
    // ONE shared tier, whichever game it is found in. So the proof must credit it to
    // both games' logic, or each engine sees only its own share (one wallet of the
    // pair's two, and the Giant's Wallet locations read as unreachable on every seed
    // under All Locations). The composer marks exactly those rows, naming the far
    // game's id for the family; the coordinator's round does the crediting (the
    // ComboLogicFill row's credit leg).
    {
        int creditRows = 0;
        bool creditRight = true;
        bool creditWrong = false;
        for (const ComboLogicBagItem& b : trim.bag) {
            const bool flagged = (b.bagFlags & RSBS_COMBO_BAG_SHARED_CREDIT) != 0u;
            const bool family = b.item.id == kSqpQuiver || b.item.id == kSqpDoubleDefense;
            if (family) {
                creditRight = creditRight && flagged && b.pairId == b.item.id;
            } else if (flagged) {
                creditWrong = true;
            }
            creditRows += flagged ? 1 : 0;
        }
        printf("[TEST] shared-quantity-policy: Q6 credit: %d trimmed-bag rows credited (quivers %d, double defense "
               "%d); composer count %d\n",
               creditRows, SqpBoth(trim, kSqpQuiver), SqpBoth(trim, kSqpDoubleDefense), trim.res.sharedCredits);
        SQP_ASSERT(creditRight && creditRows == SqpBoth(trim, kSqpQuiver) + SqpBoth(trim, kSqpDoubleDefense) &&
                       creditRows == trim.res.sharedCredits && creditRows == 4,
                   "Q6: every kept quiver and double-defense row (the equal-ceiling families the trim kept as one) "
                   "is credited to the other game, naming that game's id for the family");
        SQP_ASSERT(!creditWrong,
                   "Q6: no health row (two grades), no hookshot (kept whole for unequal ceilings), no KEEP_ALL kind "
                   "(bombchus, the unarmed ocarina) is credited");
        bool fullCredited = false;
        for (const ComboLogicBagItem& b : full.bag) {
            fullCredited = fullCredited || (b.bagFlags & RSBS_COMBO_BAG_SHARED_CREDIT) != 0u;
        }
        SQP_ASSERT(!fullCredited && full.res.sharedCredits == 0,
                   "Q6: RSBS_COMBO_QUANTITY_KEEP_ALL forms no shared family, so nothing is credited");

        // SURPLUS copies of a credited family carry it too (they are real copies).
        SqpPool plentiful = SqpShippedShape();
        plentiful.Add(O, kSqpQuiver, 1, RSBS_COMBO_POOL_PLENTIFUL);
        const SqpComposed pc = SqpCompose(plentiful, 0x0B22u);
        int surplusCredited = 0;
        for (const ComboLogicBagItem& b : pc.bag) {
            if (b.item.id == kSqpQuiver && (b.bagFlags & RSBS_COMBO_BAG_SURPLUS) != 0u &&
                (b.bagFlags & RSBS_COMBO_BAG_SHARED_CREDIT) != 0u && b.pairId == kSqpQuiver) {
                surplusCredited++;
            }
        }
        SQP_ASSERT(pc.status == RSBS_COMBO_LOGIC_OK && surplusCredited == 1,
                   "Q6: a SURPLUS copy of a credited family is credited as well");

        // AMBIGUITY: MM's pool names its quiver family by two ids, so OoT's copies have
        // no one MM id to be credited as (the sound under-count), while MM's copies
        // still credit OoT's one id.
        // One of MM's three quiver rows renamed, so both pools keep three (equal
        // ceilings: still one family the trim keeps as one).
        SqpPool two = SqpShippedShape();
        for (ComboLogicPoolRow& r : two.rows) {
            if (r.item.originGame == M && r.item.id == kSqpQuiver) {
                r.item.id = kSqpQuiverAlt;
                break;
            }
        }
        const SqpComposed tc = SqpCompose(two, 0x0A11u);
        bool ootQuiverCredited = false;
        bool mmQuiverCreditsOoT = true;
        int mmQuivers = 0;
        for (const ComboLogicBagItem& b : tc.bag) {
            if (Combo_ItemClassSharedKind(b.item) != RSBS_SHARED_RES_QUIVER_TIER) {
                continue;
            }
            const bool flagged = (b.bagFlags & RSBS_COMBO_BAG_SHARED_CREDIT) != 0u;
            if (b.item.originGame == O) {
                ootQuiverCredited = ootQuiverCredited || flagged;
            } else {
                mmQuivers++;
                mmQuiverCreditsOoT = mmQuiverCreditsOoT && flagged && b.pairId == kSqpQuiver;
            }
        }
        SQP_ASSERT(tc.status == RSBS_COMBO_LOGIC_OK && !ootQuiverCredited && mmQuivers > 0 && mmQuiverCreditsOoT,
                   "Q6: a far game whose pool names the family by two ids is credited nothing; the other direction "
                   "still is");
    }

    // ---- Q7: THE SHARED-CREDIT STAND-INS (#1652 stage A2; shared_items.h) -----------
    // OoT pools its Progressive Stick / Nut Upgrade (the STICK_TIER / NUT_TIER kinds);
    // MM pools no capacity of either, so Q6's rule credits MM's solver nothing. Under
    // the frozen bag shuffle MM's registrar's logic-only id fills that far id.
    {
        const SqpStandInGuard standIns;
        const uint16_t stickIn = standIns.stick;
        const uint16_t nutIn = standIns.nut;
        printf("[TEST] shared-quantity-policy: Q7 MM's registered stand-ins: stick %u, nut %u\n", (unsigned)stickIn,
               (unsigned)nutIn);
        // (a) THE REGISTRY. Catches: the MM registrar dropped or swapped, a kind
        // allowlist that admits another kind, a duplicate accepted.
        // #1702 C8: and the shared Bombchu Bag's. Catches its registration line
        // dropped and the kind allowlist not admitting it.
        const uint16_t chuIn = standIns.chu;
        SQP_ASSERT(stickIn != 0u && nutIn != 0u && chuIn != 0u && stickIn != nutIn && chuIn != stickIn &&
                       chuIn != nutIn,
                   "Q7: MM's engine registrar registered one distinct stand-in per bag kind (stick, nut, Bombchu)");
        for (uint8_t k = 0u; k < (uint8_t)RSBS_SHARED_RES_KIND_COUNT; ++k) {
            SQP_ASSERT(Combo_SharedCreditStandInRegistered(O, k) == 0u,
                       "Q7: OoT registers no stand-in (its pool names both bag kinds itself)");
        }
        SQP_ASSERT(!Combo_RegisterSharedCreditStandIn(M, RSBS_SHARED_RES_QUIVER_TIER, 900u) &&
                       Combo_SharedCreditStandInRegistered(M, RSBS_SHARED_RES_QUIVER_TIER) == 0u,
                   "Q7: a stand-in for a kind other than the stick and nut tiers is refused");
        SQP_ASSERT(!Combo_RegisterSharedCreditStandIn(M, RSBS_SHARED_RES_STICK_TIER, 901u) &&
                       Combo_SharedCreditStandInRegistered(M, RSBS_SHARED_RES_STICK_TIER) == stickIn,
                   "Q7: a second stand-in for (MM, STICK_TIER) is refused and the first is kept");
        SQP_ASSERT(!Combo_RegisterSharedCreditStandIn((uint8_t)GAME_NONE, RSBS_SHARED_RES_NUT_TIER, 902u) &&
                       !Combo_RegisterSharedCreditStandIn(O, RSBS_SHARED_RES_NUT_TIER, 0u),
                   "Q7: a stand-in for no game, or id 0, is refused");

        // (b) THE FROZEN GATE. Catches: the predicate check dropped from the lookup
        // (the off halves), the stick and nut predicates swapped (the one-bit halves).
        ComboContext_Init();
        SQP_ASSERT(Combo_SharedCreditStandIn(M, RSBS_SHARED_RES_STICK_TIER) == 0u &&
                       Combo_SharedCreditStandIn(M, RSBS_SHARED_RES_NUT_TIER) == 0u,
                   "Q7: with nothing frozen (an unpaired file) neither stand-in is armed");
        SqpFreezeBags(false, false);
        SQP_ASSERT(Combo_SharedCreditStandIn(M, RSBS_SHARED_RES_STICK_TIER) == 0u &&
                       Combo_SharedCreditStandIn(M, RSBS_SHARED_RES_NUT_TIER) == 0u,
                   "Q7: a paired world frozen with both bag shuffles off arms neither stand-in");
        SqpFreezeBags(true, false);
        SQP_ASSERT(Combo_SharedCreditStandIn(M, RSBS_SHARED_RES_STICK_TIER) == stickIn &&
                       Combo_SharedCreditStandIn(M, RSBS_SHARED_RES_NUT_TIER) == 0u,
                   "Q7: the frozen stick bit (0x08) arms the stick stand-in only");
        SqpFreezeBags(false, true);
        SQP_ASSERT(Combo_SharedCreditStandIn(M, RSBS_SHARED_RES_STICK_TIER) == 0u &&
                       Combo_SharedCreditStandIn(M, RSBS_SHARED_RES_NUT_TIER) == nutIn,
                   "Q7: the frozen nut bit (0x10) arms the nut stand-in only");
        SqpFreezeBags(true, true);
        SQP_ASSERT(Combo_SharedCreditStandIn(O, RSBS_SHARED_RES_STICK_TIER) == 0u &&
                       Combo_SharedCreditStandIn(O, RSBS_SHARED_RES_NUT_TIER) == 0u,
                   "Q7: OoT is never handed a stand-in");
        // #1702 C8: the Bombchu Bag's stand-in is armed by the frozen 0x80 only.
        // Catches the frozen gate's Bombchu line dropped (never armed) or keyed on
        // a bag bit (armed in the stick-and-nut world).
        SQP_ASSERT(Combo_SharedCreditStandIn(M, RSBS_SHARED_RES_BOMBCHU_BAG_TIER) == 0u,
                   "Q7 (#1702 C8): the Bombchu Bag stand-in is armed in a world frozen without 0x80");
        SqpFreezeChuBag();
        SQP_ASSERT(Combo_SharedCreditStandIn(M, RSBS_SHARED_RES_BOMBCHU_BAG_TIER) == chuIn &&
                       Combo_SharedCreditStandIn(M, RSBS_SHARED_RES_STICK_TIER) == 0u &&
                       Combo_SharedCreditStandIn(O, RSBS_SHARED_RES_BOMBCHU_BAG_TIER) == 0u,
                   "Q7 (#1702 C8): the frozen 0x80 does not arm MM's Bombchu Bag stand-in alone");
        {
            // A stand-in that is a FILL ITEM of its game is refused at lookup: it
            // could be pooled, and would then be counted twice. Catches: the
            // fill-item check dropped.
            Combo_TestClearSharedCreditStandIns();
            const bool registered = Combo_RegisterSharedCreditStandIn(M, RSBS_SHARED_RES_STICK_TIER, kSqpStickTier);
            const uint16_t armed = Combo_SharedCreditStandIn(M, RSBS_SHARED_RES_STICK_TIER);
            standIns.Restore();
            SQP_ASSERT(registered && armed == 0u, "Q7: a stand-in that is a fill item of its game is refused");
        }

        // (c) THE COMPOSER'S FALLBACK. OoT's shape: 3 + 3 tier rows and one
        // Plentiful stick copy; no MM tier row.
        SqpPool bags;
        bags.Add(O, kSqpStickTier, 3);
        bags.Add(O, kSqpStickTier, 1, RSBS_COMBO_POOL_PLENTIFUL);
        bags.Add(O, kSqpNutTier, 3);
        SqpFreezeBags(true, false);
        const SqpComposed stickOnly = SqpCompose(bags, 0x1652u);
        SqpFreezeBags(true, true);
        const SqpComposed both = SqpCompose(bags, 0x1652u);
        SqpFreezeBags(false, false);
        const SqpComposed off = SqpCompose(bags, 0x1652u);
        printf("[TEST] shared-quantity-policy: Q7 compose: stick bit only %d credited (%d stick, %d nut), both bits "
               "%d (%d, %d), off %d; bag rows %d / %d / %d\n",
               stickOnly.res.sharedCredits, SqpCredited(stickOnly, O, kSqpStickTier, stickIn),
               SqpCredited(stickOnly, O, kSqpNutTier, nutIn), both.res.sharedCredits,
               SqpCredited(both, O, kSqpStickTier, stickIn), SqpCredited(both, O, kSqpNutTier, nutIn),
               off.res.sharedCredits, stickOnly.res.bagCount, both.res.bagCount, off.res.bagCount);
        SQP_ASSERT(stickOnly.status == RSBS_COMBO_LOGIC_OK && both.status == RSBS_COMBO_LOGIC_OK &&
                       off.status == RSBS_COMBO_LOGIC_OK,
                   "Q7: every compose accepted");
        // Catches: the fallback loop removed (every on-half), or keyed on the wrong kind.
        SQP_ASSERT(SqpCredited(stickOnly, O, kSqpStickTier, stickIn) == 4 && SqpCreditedAny(stickOnly) == 4 &&
                       stickOnly.res.sharedCredits == 4,
                   "Q7: under the stick bit every OoT stick-tier row (the Plentiful one included) credits MM's stick "
                   "stand-in, and nothing else is credited");
        SQP_ASSERT(SqpCredited(both, O, kSqpStickTier, stickIn) == 4 && SqpCredited(both, O, kSqpNutTier, nutIn) == 3 &&
                       SqpCreditedAny(both) == 7 && both.res.sharedCredits == 7,
                   "Q7: under both bits the nut rows credit MM's nut stand-in too");
        SQP_ASSERT(SqpCreditedAny(off) == 0 && off.res.sharedCredits == 0,
                   "Q7: with both shuffles off no row is credited (Q6's rule: MM names neither kind)");
        // The fallback fills the far id only: the trim and the bag do not move.
        SQP_ASSERT(stickOnly.res.bagCount == 7 && both.res.bagCount == 7 && off.res.bagCount == 7 &&
                       stickOnly.trimmed.empty() && both.trimmed.empty() && off.trimmed.empty() &&
                       stickOnly.poolIndex == off.poolIndex && both.poolIndex == off.poolIndex,
                   "Q7: the stand-in moves no disposition: same rows, nothing trimmed, either way");

        // (d) A REAL MM ID WINS, and AMBIGUITY STAYS AMBIGUOUS. Catches: a fallback
        // that overrides `creditHave`.
        SqpPool realMM = bags;
        realMM.Add(M, kSqpStickTierAlt, 1);
        SqpFreezeBags(true, true);
        const SqpComposed real = SqpCompose(realMM, 0x1652u);
        SqpPool twoMM = realMM;
        twoMM.Add(M, kSqpStickTier, 1);
        const SqpComposed ambiguous = SqpCompose(twoMM, 0x1652u);
        int realOoTStick = 0;
        int realOoTStickToAlt = 0;
        int ambiguousOoTStickCredited = 0;
        for (const ComboLogicBagItem& b : real.bag) {
            if (b.item.originGame == O && b.item.id == kSqpStickTier) {
                realOoTStick++;
                realOoTStickToAlt +=
                    ((b.bagFlags & RSBS_COMBO_BAG_SHARED_CREDIT) != 0u && b.pairId == kSqpStickTierAlt) ? 1 : 0;
            }
        }
        for (const ComboLogicBagItem& b : ambiguous.bag) {
            if (b.item.originGame == O && b.item.id == kSqpStickTier &&
                (b.bagFlags & RSBS_COMBO_BAG_SHARED_CREDIT) != 0u) {
                ambiguousOoTStickCredited++;
            }
        }
        // (MM's one row may be the copy the 3/3 trim drops; a pool row names the far
        // id whatever its disposition, so the OoT half holds either way.)
        SQP_ASSERT(real.status == RSBS_COMBO_LOGIC_OK && realOoTStick > 0 && realOoTStickToAlt == realOoTStick &&
                       SqpCredited(real, M, kSqpStickTierAlt, kSqpStickTier) == SqpCount(real, M, kSqpStickTierAlt) &&
                       SqpCredited(real, O, kSqpNutTier, nutIn) == 3,
                   "Q7: an MM pool row of the stick kind wins over the stand-in (and is credited OoT's id); the nut "
                   "kind, which MM's pool still lacks, keeps its stand-in");
        SQP_ASSERT(ambiguous.status == RSBS_COMBO_LOGIC_OK && ambiguousOoTStickCredited == 0,
                   "Q7: an MM pool naming the stick kind by two ids is ambiguous: the stand-in does not resolve it");

        // (e) SHUFFLE OFF IS TODAY'S WORLD: with both bits clear the composed result
        // equals, field for field, the one with no stand-in registered at all. The
        // sensitivity half: with both bits set the two DIFFER, so the comparison can
        // see the fallback. Catches: the frozen gate ignored (the off half).
        SqpFreezeBags(false, false);
        const SqpComposed offRegistered = SqpCompose(bags, 0x0A11u);
        SqpFreezeBags(true, true);
        const SqpComposed onRegistered = SqpCompose(bags, 0x0A11u);
        Combo_TestClearSharedCreditStandIns();
        SqpFreezeBags(false, false);
        const SqpComposed offNone = SqpCompose(bags, 0x0A11u);
        SqpFreezeBags(true, true);
        const SqpComposed onNone = SqpCompose(bags, 0x0A11u);
        standIns.Restore();
        SQP_ASSERT(SqpSameCompose(offRegistered, offNone),
                   "Q7: a world frozen with both bag shuffles off composes exactly as if no stand-in were registered");
        SQP_ASSERT(!SqpSameCompose(onRegistered, onNone) && onNone.res.sharedCredits == 0 &&
                       onRegistered.res.sharedCredits == 7,
                   "Q7 SENSITIVITY: with both bits on the stand-ins change the composed result (so the off half can "
                   "see them)");

        // (f) #1702 C8: THE SHARED BOMBCHU BAG. OoT pools three Bombchu Bag rows and
        // MM none. Under the frozen 0x80 the kind is a TIER trim whose budget is
        // OoT's three (nothing trimmed) and every row credits MM's solver with the
        // Bombchu Bag stand-in; unarmed, nothing is credited. Catches the stand-in
        // kind not admitted (no credit), the frozen gate's Bombchu line dropped
        // (no credit armed), and a trim that drops OoT's copies.
        SqpPool chuBags;
        chuBags.Add(O, kSqpChuBagTier, 3);
        SqpFreezeChuBag();
        const SqpComposed chuOn = SqpCompose(chuBags, 0x1702C8u);
        SqpFreeze(false);
        const SqpComposed chuOff = SqpCompose(chuBags, 0x1702C8u);
        printf("[TEST] shared-quantity-policy: Q7 (f) Bombchu Bag: armed %d credited to %u (%d rows kept), unarmed "
               "%d credited\n",
               SqpCredited(chuOn, O, kSqpChuBagTier, chuIn), (unsigned)chuIn, SqpCount(chuOn, O, kSqpChuBagTier),
               SqpCreditedAny(chuOff));
        SQP_ASSERT(chuOn.status == RSBS_COMBO_LOGIC_OK && chuOff.status == RSBS_COMBO_LOGIC_OK &&
                       SqpCredited(chuOn, O, kSqpChuBagTier, chuIn) == 3 && SqpCount(chuOn, O, kSqpChuBagTier) == 3 &&
                       SqpCreditedAny(chuOff) == 0,
                   "Q7 (#1702 C8): OoT's three Bombchu Bags do not each credit MM's Bombchu Bag stand-in under 0x80 "
                   "(or are credited without it)");
        SqpFreeze(false);
    }

    printf("[TEST] PASS: shared-quantity-policy\n");
    return TEST_PASS;
}
