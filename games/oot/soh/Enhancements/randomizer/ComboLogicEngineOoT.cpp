/**
 * ComboLogicEngineOoT.cpp — the OoT half of the combo-logic coordinator's
 * engine surface (ADR 0010 increment 3, #645; O4 = COMPOSITION).
 *
 * ============================================================================
 * WHAT THIS IS
 * ============================================================================
 *
 * `src/common/combo_logic.h` declares a `ComboLogicEngine` vtable: eleven
 * required calls plus an optional snapshot/restore pair, over game-neutral
 * scalars only. This TU implements that vtable for OoT out of the primitives
 * `3drando` already has, and registers it at process start. It is the ONE place
 * besides ForeignItemsSingleExe.cpp where `RG_*` / `RC_*` / `RR_*` may be in
 * scope on the OoT side (ADR 0002): everything leaves here as a `SharedItem`,
 * a host check id, or a plain int.
 *
 * **NOTHING HERE RUNS IN A PRODUCTION PATH.** Registering an engine does not
 * call it: no creation seam, no `Fill()` and no arrival invokes
 * `Combo_Logic_RunRound` or `Combo_Logic_RunFill` at this commit, and the
 * coordinator refuses any paired fill until BOTH engines are registered (MM's
 * is a separate lane). The registrar below therefore changes no generated
 * world — see the PR's world-unchanged evidence.
 *
 * ============================================================================
 * THE MAPPING, CALL BY CALL, AND WHY EACH ONE IS THE PRIMITIVE IT IS
 * ============================================================================
 *
 *   beginQuery        `Logic::Reset(true)` — THE DETACH. `NewSaveContext()`
 *                     allocates a fresh heap `SaveContext` and points
 *                     `Logic::mSaveContext` at it, so the whole round's
 *                     simulated inventory lives off the live save
 *                     (audit §1.8 / §4.2). Then `Regions::AccessReset()` and
 *                     `ctx->LocationReset()`, so the reached set is defined
 *                     (empty) even before the first `expand`.
 *   assumeOwnItem     `Item::ApplyEffect()` on the item the `RG_*` names, into
 *                     the detached save, ONCE PER CALL: one call is one copy
 *                     (ABI 3). Progressive rows stop at their top tier and
 *                     counter rows at their derived maximum, through the
 *                     round-scoped clamp in logic.cpp — see the block at
 *                     OoT_ComboLogic_AssumeOwnItem.
 *   expand            one `ReachabilitySearch(ctx->allLocations)`. Returns
 *                     whether the closure GREW since this round's previous
 *                     expand, measured on (#reached checks, #reached regions).
 *   crossingOpen      `RegionTable(RR_MARKET_MASK_SHOP)->Child()` (audit §4.5).
 *                     The Happy Mask Shop pair is pinned out of OoT's own
 *                     entrance shuffle, so this region key is the crossing in
 *                     every world.
 *   checkReached      `ItemLocation::IsAddedToPool()`.
 *   reachedEmptyHosts reached, item-free, coordinator-unassigned checks in
 *                     ASCENDING `RC_*` order.
 *   allEmptyHosts     the same set WITHOUT the reachability term, and without
 *                     consulting any round state — the `none` rung's host
 *                     source, legal outside a bracket.
 *   goalReached       `RG_TRIFORCE` REACHED, which is `CheckBeatable`'s own
 *                     condition (`fill.cpp:445`) read as a fact instead of
 *                     recomputed — `CheckBeatable` itself calls `ResetLogic`
 *                     and would throw the round's state away, and the contract
 *                     requires a pure read.
 *   place             OoT-origin: `Context::PlaceItemInLocation`. MM-origin: a
 *                     fixed junk cover and nothing else — the foreign identity
 *                     stays in the coordinator's table, never in OoT's. The call
 *                     is bracketed over BOTH halves of what `Item::ApplyEffect`
 *                     writes — the save context AND `Logic::inLogic` — see the
 *                     block at OoT_ComboLogic_Place.
 *   clearPlacements   restore every host this engine was given back to the item
 *                     it held BEFORE the coordinator touched it.
 *   endQuery          re-point `Logic::mSaveContext` where it was, which is the
 *                     audit's §4.4 re-attach obligation.
 *   snapshot/restore  BOTH NULL. OoT's queries are pure once detached, so there
 *                     is nothing to bracket; supplying a pair that copied
 *                     `gSaveContext` would cost 136 KB per round to restore
 *                     bytes no query writes.
 *
 * ============================================================================
 * THE THREE HAZARDS THIS FILE EXISTS TO NOT FALL INTO
 * ============================================================================
 *
 * (1) THE RESIDUE. `ReachabilitySearch` does NOT reset the `logic` singleton's
 *     simulated inventory: `ResetLogic` clears region bits and pool marks and
 *     then ADDS the starting inventory on top of whatever the last search left
 *     collected (`fill.cpp:315-329`). A round that skipped `Logic::Reset(true)`
 *     would answer a question about a world holding strictly more items than it
 *     was asked about, silently, and it looks like the fill working. This is not
 *     hypothetical in this tree: the #656 reverse-placement gate reported 48 of
 *     57 hosts reachable against a truth of 57 for exactly this reason. So
 *     `beginQuery` resets — and `expand` resets again, because it re-derives the
 *     round's inventory per call (see the block there).
 *
 *     WHICH RESET THE LOCKS ATTRIBUTE, precisely, because review caught the first
 *     version of this comment over-claiming. The three-answers-agree leg (same
 *     query twice, then once after an unrelated bare search) is satisfied by
 *     EITHER reset: deleting `beginQuery`'s leaves it green, because `expand`
 *     rebuilds the baseline before any answer is read. So that leg locks "some
 *     reset happens before an answer is read", which is the property the
 *     coordinator actually depends on. `beginQuery`'s own reset is attributed by a
 *     SEPARATE leg: with residue deliberately present, the simulated inventory is
 *     read between `beginQuery` and the first `expand` and must be empty — an
 *     assertion nothing but this `Reset(true)` can satisfy.
 *
 * (2) THE LIVE SAVE. On save load the port points `Logic` at `&gSaveContext`
 *     (`logic.cpp:2164`), so a query issued without the detach applies item
 *     effects INTO the player's save. Every mutating primitive this file calls
 *     is therefore inside the detach — including `place`, which is called
 *     OUTSIDE a round (see the bracket at OoT_ComboLogic_Place).
 *
 * (3) THE RE-ATTACH. `endQuery` must leave `Logic::mSaveContext` pointing where
 *     `beginQuery` found it, or the next in-game progressive give resolves
 *     against a stale simulated save (audit §1.8 hazard 1, §4.4). Two cases, and
 *     only one of them is restorable: if it pointed at `&gSaveContext` we
 *     re-point there exactly (and release the round's heap copy, or the fill
 *     leaks ~136 KB per round); if it pointed at a HEAP context — i.e. a
 *     generation was mid-flight — `Logic::Reset(true)`'s own `NewSaveContext()`
 *     already `free()`d it (`logic.cpp:2310-2315`), so that pointer cannot be
 *     restored by anyone and the correct end state is the fresh detached context
 *     we leave. That is the same state OoT's own `AssumedFill` leaves between
 *     its per-item `logic->Reset()` calls, so a mid-generation caller is
 *     unaffected. Stated rather than silently reinterpreted.
 */
#ifdef RSBS_SINGLE_EXECUTABLE

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>

#include "soh/OTRGlobals.h"
#include "soh/Enhancements/randomizer/randomizerTypes.h"
#include "soh/Enhancements/randomizer/static_data.h"
#include "soh/Enhancements/randomizer/item.h"
#include "soh/Enhancements/randomizer/item_location.h"
#include "soh/Enhancements/randomizer/location_access.h"
#include "soh/Enhancements/randomizer/logic.h"
#include "soh/Enhancements/randomizer/SeedContext.h"
#include "3drando/fill.hpp"
#include "3drando/item_pool.hpp" // #1736: BombchuRefillIsJunk, a Bombchus pack under a Bombchu Bag is filler
#include "3drando/random.hpp"
#include "3drando/spoiler_log.hpp"
#include "3drando/starting_inventory.hpp" // #1552: StartingInventory, the started shared families
#include "soh/util.h"

#include <spdlog/spdlog.h>
#include <string>

#include "combo_logic.h"           // src/common — the vtable this file implements
#include "combo_song_pool.h"       // src/common — #1542 S0: the song checks as cross-game hosts
#include "context.h"               // src/common — SharedItem, GameId
#include "critical_renewables.h"   // src/common — OoTMM's critical-renewables rule (OoT's source, OoT's remainder)
#include "foreign_items.h"         // src/common — the frozen pairing identity and combo record
#include "shared_resources.h"      // src/common - #1169 XW10: the second family word
#include "shared_items.h"          // src/common — #1542: the class of a row a leftover song check may take
#include "crossing_store.h"        // src/common — #1542: the song-pool lock reads a song check's crossing
#include "mm_warp_song_play.h"     // src/common — XW7's destination rule, which XW9's warp credit reads
#include "warp_song_items.h"       // src/common — #1169 XW12 D5: the Soaring (OoT) roam rule under Off
#include "warp_song_tracker.h"     // src/common — XW11: the check tracker's facts and their destinations
#include "soh/SohGui/ImGuiUtils.h" // GetTextureForItemId: the describer's arrival-toast icon key
#include "soh/Enhancements/randomizer/SongOfSoaringOoT.h" // OoT_SongOfSoaringOoTOn: the frozen Soaring rule

extern "C" {
#include <z64.h>
#include "variables.h"
uint16_t OoT_Rando_ShopRestockItemFor(uint16_t rg);
}

namespace Rando {
// logic.cpp, RSBS_SINGLE_EXECUTABLE only: the round-scoped clamp on the
// progressive AND counter rows of Logic::ApplyItemEffect, and the two rules it
// clamps to. Set by beginQuery, cleared by endQuery — see the block at
// OoT_ComboLogic_AssumeOwnItem.
extern bool gComboLogicRoundClamp;
// TEST ONLY: suppresses logic.cpp's tier clamp, which is otherwise on for every
// grant, in and out of a round (#726).
extern bool gComboLogicTierClampSuppressed;
uint32_t ComboLogicProgressiveTopTier(uint32_t upgrade);
int ComboLogicCounterMax(uint32_t rg);
} // namespace Rando

namespace {

// ============================================================================
// Engine state. File-static, so `self` is NULL — which combo_logic.h documents
// as what a real engine passes (only a test needs `self`).
// ============================================================================

/** The check id space: the range the enumerations WALK, and the bound on any id
 *  they can emit. It is NOT the widest answer they can give — review caught that
 *  over-claim. The widest answer is |`ctx->allLocations`| (see
 *  OoTComboLogicOwnedHosts), a settings-dependent number strictly smaller than
 *  this, and it is that number a coordinator host buffer must be sized from. The
 *  lock measures it. */
constexpr int kOoTCheckIdSpace = (int)RC_MAX;
// #1600 step 6: every id this engine can offer fits one enumeration's host list
// and the critical-renewables planner's bitset (both RSBS_COMBO_LOGIC_HOST_CAP,
// combo_logic.h), so the coordinator's refusal on overrun can never fire for a
// world of this table. A port that outgrows it fails here, at compile time.
static_assert(kOoTCheckIdSpace <= RSBS_COMBO_LOGIC_HOST_CAP,
              "OoT's RandomizerCheck id-space must fit RSBS_COMBO_LOGIC_HOST_CAP; raise that constant");

/** The junk an MM-origin placement leaves physically in the OoT host. FIXED, not
 *  drawn: `GetJunkItem()` consumes the fill's RNG stream (`item_pool.cpp:70-77`)
 *  and an engine call must consume none — a query runs a variable number of
 *  times per fill, so one draw in here would make the world a function of the
 *  search's shape (combo_logic.h, "AN ENGINE MUST LEAVE UNTOUCHED"). */
constexpr RandomizerGet kOoTForeignJunkCover = RG_BLUE_RUPEE;

struct OoTComboPlacement {
    RandomizerCheck host;
    RandomizerGet priorItem; // what the host held before the coordinator arrived
    SharedItem item;         // origin-tagged; may be MM-origin
};

/** Hosts the COORDINATOR gave this engine, and nothing else. `clearPlacements`
 *  restores exactly these and touches nothing it did not put there. */
OoTComboPlacement sPlacements[RSBS_COMBO_LOGIC_PLACEMENT_CAP];
int sPlacementCount = 0;

/** In-query state. `sInQuery` is what makes `endQuery` idempotent and safe after
 *  a FAILED `beginQuery`: the coordinator may call the teardown on a side whose
 *  bracket never opened, and a teardown that re-pointed the save context on that
 *  path would "restore" a pointer nobody saved. */
bool sInQuery = false;
/** True iff `beginQuery` found `Logic::mSaveContext == &gSaveContext`. Only then
 *  is the prior pointer restorable — see hazard (3) in the file header. */
bool sPriorWasLiveSave = false;

/** The copies granted THIS round, one entry per `assumeOwnItem` call, in the
 *  order they arrived — what `expand` re-applies. APPEND-ONLY within a round:
 *  only `beginQuery` clears it, so no copy can leave a round once granted, which
 *  is this engine's half of the contract's "nothing ever removes a copy within a
 *  round" (combo_logic.h, `assumeOwnItem`). */
std::vector<uint16_t> sGrantedOrder;

/** The hosts THIS round withholds (combo_logic.h ABI 6, `withholdHost`): their
 *  contents are lifted out around every `ReachabilitySearch` of the round, so
 *  the search reaches them and harvests nothing. Cleared by `beginQuery` and by
 *  `endQuery`; ascending insertion is not needed, the set is tiny. */
std::vector<RandomizerCheck> sWithheld;

/** Closure size at this round's previous `expand`, for the `changed` answer. */
int sPrevReachedChecks = -1;
int sPrevReachedRegions = -1;

/** Counters the locks read; production never does. */
int sLastExpandReachedChecks = 0;
int sLastExpandReachedRegions = 0;
int sBeginQueryCount = 0;
/** TEST ONLY (combo-logic-multiplicity's order leg): when set, `beginQuery` opens
 *  the round WITHOUT the round clamp and with logic.cpp's tier clamp suppressed
 *  (#726), so the lock can observe what the order check reads on upstream's
 *  arithmetic — its red half. Never set outside that
 *  leg, which puts it back. */
bool sTestSuppressRoundClamp = false;
int sEndQueryCount = 0;

/** THE TRAVEL FACTS (combo_logic.h ABI 10, #1169 XW9). The MM warp-song facts the
 *  coordinator handed this round (RSBS_COMBO_TRAVEL_INTO_OOT bits), read by the
 *  six warp-song root exits (location_access/root.cpp) through
 *  OoT_ComboLogic_MMWarpTravel. Cleared by `beginQuery` and `endQuery`, so it is
 *  one round's and never reaches OoT's own fill, its tracker or its entrance
 *  validation, which all run outside any round. */
uint32_t sOoTTravelAccepted = 0u;
/** Each song's destination in THIS world's entrance graph, read at `beginQuery`
 *  (OoTComboTravelGraphDest): what XW7's record will freeze for it, and what
 *  Combo_MMWarpPlay_DestCreditedByLogic judges. */
uint16_t sOoTTravelDest[RSBS_MMWP_SONG_COUNT] = {};
/** TEST ONLY (oot-warp-travel-edges): when armed, the accessor reads these in
 *  place of the round's state, so the row drives the real root exits without a
 *  generation. Never set outside that row, which disarms it. */
bool sOoTTravelTestArmed = false;
bool sOoTTravelTestInRound = false;
uint32_t sOoTTravelTestAccepted = 0u;
uint16_t sOoTTravelTestDest[RSBS_MMWP_SONG_COUNT] = {};
/** TEST ONLY (combo-warp-travel-rounds): bit i once a round's search found song
 *  i's root exit open through a delivered fact (OoT_ComboLogic_MMWarpTravel). Read
 *  and cleared by OoT_ComboLogic_TestTravelEdgeSeen only; nothing else reads it. */
uint32_t sOoTTravelEdgeSeen = 0u;
/** THE CHECK TRACKER'S FACTS (#1169 XW11): MM warp-song facts derived from the
 *  FROZEN world (warp_song_tracker.h), set only around the second search of OoT's
 *  ComputeAvailableChecks (OoT_ComboLogic_SetTrackerTravel) and cleared before it
 *  returns, so no fill, hint or engine search sees them. The destinations are the
 *  frozen warp record's, read when the facts are set. Read only outside a round. */
uint32_t sOoTTrackerTravel = 0u;
uint16_t sOoTTrackerDest[RSBS_MMWP_SONG_COUNT] = {};

/** The six warp regions in OoTMM's song order (Minuet .. Prelude): the order of
 *  RSBS_XITEM2_SONG_MINUET_MM .. PRELUDE_MM and of XW7's pads. */
const RandomizerRegion kOoTComboTravelWarpRegions[RSBS_MMWP_SONG_COUNT] = {
    RR_MINUET_OF_FOREST_WARP,  RR_BOLERO_OF_FIRE_WARP,     RR_SERENADE_OF_WATER_WARP,
    RR_REQUIEM_OF_SPIRIT_WARP, RR_NOCTURNE_OF_SHADOW_WARP, RR_PRELUDE_OF_LIGHT_WARP,
};

// ============================================================================
// Small helpers
// ============================================================================

Rando::Logic* OoTComboLogicSingleton() {
    // The free `logic` pointer the region files and `fill.cpp` use is rebound by
    // RegionTable_Init; going through it (rather than through
    // Rando::Context::GetLogic()) is what keeps this engine reading the SAME
    // singleton every guard in location_access/ reads. It is a
    // `std::shared_ptr<Rando::Logic>` there (`location_access.h:20`); this engine
    // only ever borrows it, never keeps it.
    return logic.get();
}

bool OoTComboLogicReady() {
    // Every mutating primitive below needs all four. `Logic::Reset(true)` in
    // particular reaches `OTRGlobals::Instance->HasOriginal()` through
    // InitSaveContext (`logic.cpp:2305`), so a process with no OTRGlobals must be
    // refused rather than crashed.
    //
    // `gRandomizer` is in the list because `Item::GetGIEntry` dereferences it
    // unconditionally for every row whose cached `giEntry` is null — the
    // progressive rows and the table's gaps (`item.cpp:111-112`,
    // `GetRandoSettingValue(RSK_INCLUDE_TYCOON_WALLET)`) — and
    // `Logic::ApplyItemEffect` calls `GetGIEntry()` on its first line
    // (`logic.cpp:1738`). So `assumeOwnItem` on a progressive id in a process
    // without a Randomizer is a null dereference, not a refusal. Added on review.
    return OTRGlobals::Instance != nullptr && OTRGlobals::Instance->gRandomizer != nullptr &&
           Rando::Context::GetInstance() != nullptr && OoTComboLogicSingleton() != nullptr;
}

/** Does `rc` name a real row in the location table? A gap is default-constructed
 *  and keeps RC_UNKNOWN_CHECK, so the identity test rejects it — the same test
 *  the retired OoT_Foreign_IsEligibleHostImpl used, for the same reason. */
bool OoTComboLogicIsRealCheck(RandomizerCheck rc) {
    if (rc <= RC_UNKNOWN_CHECK || rc >= RC_MAX) {
        return false;
    }
    Rando::Location* loc = Rando::StaticData::GetLocation(rc);
    return loc != nullptr && loc->GetRandomizerCheck() == rc;
}

/**
 * Does `rg` name a real row in the ITEM table? The item-side counterpart of
 * OoTComboLogicIsRealCheck, added on review: the first version of this file
 * range-checked item ids and then handed them straight to
 * `Item::ApplyEffect`/`PlaceItemInLocation`, which is an identity question and not
 * a range question. `itemTable` is a `std::array<Item, RG_MAX>`
 * (`static_data.h:20`) whose unassigned rows are DEFAULT-CONSTRUCTED and keep
 * `randomizerGet == RG_NONE` (`item.cpp:15-18`), so the identity test rejects
 * exactly the gaps.
 *
 * WHAT A GAP ROW ACTUALLY DID BEFORE THIS TEST EXISTED, measured rather than
 * assumed, because the review that asked for this predicted a crash and the crash
 * is not there: `ApplyEffect` would call `ApplyItemEffect`, whose first line
 * dereferences `GetGIEntry()->objectId`; `GetGIEntry` on a null-`giEntry` row
 * takes its `default:` arm (`actual = RG_NONE`), fails the `giEntry != nullptr`
 * guard, and tail-calls `RetrieveItem(RG_NONE).GetGIEntry()` — and `RG_NONE` IS a
 * real long-constructor row (`item_list.cpp:17`), so its `giEntry` is non-null and
 * the recursion terminates in one step with a usable entry. No null dereference
 * and no unbounded recursion. What DOES happen is silent: the effect resolves
 * against `RG_NONE`'s GI entry and `ApplyEffect` then sets the row's `logicVal`,
 * which for a zero-initialised gap is `LOGIC_NONE`, i.e. `inLogic[0]` on the live
 * singleton. Cheap to refuse, so it is refused.
 *
 * NOT CHECKED, deliberately, and stated because review asked for it: a non-null
 * `GetGIEntry()` is not part of the predicate, because the only way to ask that
 * question is to CALL `GetGIEntry`, which for a gap row is the very dereference
 * chain being guarded against. The identity test dominates it — every row that
 * fails identity is a gap, and every gap is what the null-`giEntry` path is about.
 */
bool OoTComboLogicIsRealItem(RandomizerGet rg) {
    if (rg <= RG_NONE || rg >= RG_MAX) {
        return false;
    }
    return Rando::StaticData::RetrieveItem(rg).GetRandomizerGet() == rg;
}

/**
 * The hosts this engine OWNS: rows the CURRENT world's fill actually considers.
 *
 * `ctx->allLocations` is rebuilt per fill attempt (`fill.cpp:1225`), so it is a
 * function of the graph and the settings and not of anything a round does — which
 * is what the ORDER contract needs. The bitset is rebuilt on every call rather
 * than cached because a cache would silently answer for the PREVIOUS attempt's
 * world after a re-generation, which is the same class of bug `addedToPool`
 * residue already is (audit §1.8).
 */
const std::vector<bool>& OoTComboLogicOwnedHosts() {
    static std::vector<bool> owned;
    owned.assign((size_t)kOoTCheckIdSpace, false);
    auto ctx = Rando::Context::GetInstance();
    if (ctx == nullptr) {
        return owned;
    }
    for (const RandomizerCheck rc : ctx->allLocations) {
        if (rc > RC_UNKNOWN_CHECK && rc < RC_MAX) {
            owned[(size_t)rc] = true;
        }
    }
    return owned;
}

int OoTComboLogicPlacementIndex(RandomizerCheck rc) {
    for (int i = 0; i < sPlacementCount; ++i) {
        if (sPlacements[i].host == rc) {
            return i;
        }
    }
    return -1;
}

/** Reached checks over the WHOLE id space, which is the closure observable
 *  `expand` compares round-internally. */
int OoTComboLogicReachedCheckCount() {
    auto ctx = Rando::Context::GetInstance();
    if (ctx == nullptr) {
        return 0;
    }
    int count = 0;
    for (int i = 1; i < kOoTCheckIdSpace; ++i) {
        const RandomizerCheck rc = (RandomizerCheck)i;
        if (!OoTComboLogicIsRealCheck(rc)) {
            continue;
        }
        Rando::ItemLocation* il = ctx->GetItemLocation(rc);
        if (il != nullptr && il->IsAddedToPool()) {
            ++count;
        }
    }
    return count;
}

/** Reached regions, counted over the four age/time bits. A region can open for
 *  an age this expand that it did not hold last expand WITHOUT any new check
 *  becoming reachable, so counting region bits as well as checks is what stops
 *  `expand` reporting "nothing new" one alternation early. */
int OoTComboLogicReachedRegionCount() {
    int count = 0;
    // The same range `Regions::GetAllRegions()` builds (`location_access.cpp:1063`)
    // — that helper is file-local to location_access.cpp and not declared in the
    // header, so the range is written out here rather than reached for.
    for (int i = (int)RR_NONE + 1; i < (int)RR_MAX; ++i) {
        Region* region = RegionTable((RandomizerRegion)i);
        if (region == nullptr) {
            continue;
        }
        count += region->childDay ? 1 : 0;
        count += region->childNight ? 1 : 0;
        count += region->adultDay ? 1 : 0;
        count += region->adultNight ? 1 : 0;
    }
    return count;
}

/**
 * A detached `SaveContext` this engine owns, allocated once and reused, plus a
 * PRISTINE copy of it kept as the reset source.
 *
 * WHY `place` NEEDS IT. `Context::PlaceItemInLocation` applies the item's effect
 * immediately under Glitchless REGARDLESS of its `applyEffectImmediately`
 * argument (`SeedContext.cpp:141-145`), and `place` is called OUTSIDE any query
 * bracket — between rounds, and in a round's teardown. With `Logic` attached to
 * `&gSaveContext` (its state whenever a save is loaded) an unbracketed place
 * would write the item into the PLAYER'S SAVE. combo_logic.h is explicit that
 * `place` must not grant the item; this is how OoT honours that without
 * reimplementing the port's placement bookkeeping.
 *
 * WHY THERE ARE TWO, added on review. The first version said the effect lands "in
 * scratch that the next `beginQuery` wipes", and that was simply false:
 * `beginQuery`'s `Logic::Reset(true)` calls `NewSaveContext()`, which allocates a
 * FRESH context and never touches this function-local static. So the scratch was
 * allocated once and then accumulated every `place`'s effects for the life of the
 * process — including the unclamped `SetUpgrade(x, CurrentUpgrade + 1)` rows,
 * the walk the round-scoped clamp exists for (outside a round it is off). It
 * is not memory-unsafe (`SetUpgrade` writes a masked bitfield in-bounds) and
 * nothing reads the scratch back, but "accumulates unbounded garbage" is not a
 * thing to leave in a file whose comments are the specification. So the scratch is
 * now reset from a pristine copy before every `place`, and the effect of one
 * `place` is a function of that `place` alone.
 *
 * Both are allocated through `Logic`'s own `NewSaveContext()` with `mSaveContext`
 * parked at NULL first, so it frees nothing on the way, and the engine owns
 * exactly two extra `SaveContext`s for the life of the process.
 */
SaveContext* OoTComboLogicNewDetachedSave() {
    Rando::Logic* lg = OoTComboLogicSingleton();
    if (lg == nullptr) {
        return nullptr;
    }
    SaveContext* prior = lg->GetSaveContext(); // may allocate if none yet
    lg->SetSaveContext(nullptr);               // so NewSaveContext frees nothing
    lg->NewSaveContext();
    SaveContext* fresh = lg->GetSaveContext();
    lg->SetSaveContext(prior);
    return fresh;
}

SaveContext* OoTComboLogicScratchSave(bool reset) {
    static SaveContext* scratch = nullptr;
    static SaveContext* pristine = nullptr;
    if (scratch == nullptr) {
        scratch = OoTComboLogicNewDetachedSave();
        pristine = OoTComboLogicNewDetachedSave();
        if (scratch == nullptr || pristine == nullptr) {
            return nullptr;
        }
    }
    if (reset) {
        // `InitSaveContext` reads a handful of settings, so a copy taken at first
        // use can go stale across a re-generation — which costs nothing, because no
        // rule ever reads the scratch back; what matters is that it does not
        // accumulate. `endQuery` asks for the POINTER only (reset = false), because
        // all it needs is to know which context it must not free.
        memcpy(scratch, pristine, sizeof(SaveContext));
    }
    return scratch;
}

/**
 * THE OTHER HALF OF AN ITEM EFFECT, which the save-context bracket cannot reach.
 *
 * `Item::ApplyEffect` does two things (`item.cpp:49-57`): `ApplyItemEffect`, whose
 * every write goes through `Logic::mSaveContext` (`SetUpgrade`, `SetInventory`,
 * `SetQuestItem`, `SetRandoInf`) and is therefore redirected by parking the save
 * pointer; and `logic->Set(logicVal, true)`, which writes `Logic::inLogic[]` — a
 * plain member of the Logic object (`logic.h:172`), NOT part of `mSaveContext`.
 * Swapping the save pointer does not redirect it, so before review's catch a
 * `place` set the placed item's logic value on the LIVE singleton that every
 * region guard reads, and nothing cleared it until the next `Logic::Reset`.
 *
 * That is harmless while a round always follows (both `beginQuery` and `expand`
 * call `Reset(true)`, which memsets `inLogic` — `logic.cpp:2660`), and it is NOT
 * harmless under the coordinator's `none` rung, which runs no round at all: only
 * `clearPlacements`, `allEmptyHosts` and `place` (`combo_logic.c`), so every
 * `place` would leave one more logic value latched on the live singleton and a
 * later OoT evaluation that does not reset first — `CheckBeatable` (`ResetLogic`
 * only) or a bare `ReachabilitySearch` — would evaluate guards with the whole bag
 * already held. An OVER-approximation, the one direction an assumed fill may not
 * err in. Hence: saved and restored around every `place`.
 *
 * `inLogic` is private; `Logic::Get`/`Logic::Set` are the public pair over it and
 * `LOGIC_MAX` bounds it, so the save is a plain bool array and not a reach into
 * the object.
 */
void OoTComboLogicSaveLogicVals(bool* out) {
    Rando::Logic* lg = OoTComboLogicSingleton();
    if (lg == nullptr) {
        return;
    }
    for (int i = 0; i < (int)LOGIC_MAX; ++i) {
        out[i] = lg->Get((LogicVal)i);
    }
}

void OoTComboLogicRestoreLogicVals(const bool* saved) {
    Rando::Logic* lg = OoTComboLogicSingleton();
    if (lg == nullptr) {
        return;
    }
    for (int i = 0; i < (int)LOGIC_MAX; ++i) {
        lg->Set((LogicVal)i, saved[i]);
    }
}

// ============================================================================
// THE TRAVEL FACTS (combo_logic.h ABI 10, #1169 XW9)
// ============================================================================

/**
 * Song @p song's destination in the live entrance graph: the exit of its
 * RR_*_WARP region (location_access/root.cpp), resolved the way
 * CreateEntranceOverrides will write it (entrance.cpp: a SHUFFLED entrance's row
 * holds its replacement's index; an unshuffled one has no row and
 * Entrance_GetOverride answers the pad itself), with Entrance_GetOverride's fake
 * Ganon's Castle blue-warp remap (WarpSongRecordOoT.cpp, WarpSongRecordOverrideOf).
 * So it is the destination XW7's record will freeze, read BEFORE the override rows
 * exist: the graph holds the shuffle from ShuffleAllEntrances on, which runs before
 * the fill. 0 with no such exit (no logic credits 0); oot-warp-song-record locks the
 * answer equal to the record over real shuffled and unshuffled creations.
 */
uint16_t OoTComboTravelGraphDest(int song) {
    if (song < 0 || song >= RSBS_MMWP_SONG_COUNT) {
        return 0u;
    }
    Region* warp = RegionTable(kOoTComboTravelWarpRegions[song]);
    if (warp == nullptr || warp->exits.empty()) {
        return 0u;
    }
    const Rando::Entrance& exit = warp->exits.front();
    const Rando::Entrance* replacement = exit.GetReplacement();
    if (!exit.IsShuffled() || replacement == nullptr) {
        // No override row: the pad itself. Read from XW7's pad table, not from the
        // exit's index, which only ShuffleAllEntrances' SetAllEntrancesData stamps
        // (a world with no entrance shuffle at all never runs it).
        return Combo_MMWarpPlay_PadEntrance(song);
    }
    int16_t index = replacement->GetIndex();
    if (index == (int16_t)ENTR_OUTSIDE_GANONS_CASTLE_1_2) {
        index = (int16_t)ENTR_CASTLE_GROUNDS_RAINBOW_BRIDGE_EXIT;
    }
    return (uint16_t)index;
}

/**
 * OoT's travel fact over logic @p lg: RSBS_COMBO_TRAVEL_INTO_MM when a CHILD at
 * day can play the Song of Soaring (OoT), which is OoTMM's can_play_soaring
 * (macros_oot.yml) and already what `CanUse(RG_SONG_OF_SOARING_OOT)` answers (the
 * frozen rule, the song, an ocarina, C-down, C-up and C-left; logic.cpp), and
 * @p rootChildDay holds (RR_ROOT has child-day access: the child can save-warp to
 * the child spawn, an unrestricted scene; under an adult start that holds only
 * once OoT's own graph has time-travelled). Otherwise 0. Pure: the four age and
 * time flags it sets are put back, and with the rule off it touches nothing.
 */
uint32_t OoTComboTravelFactsOf(Rando::Logic& lg, bool rootChildDay) {
    if (!OoT_SongOfSoaringOoTOn() || !rootChildDay) {
        return 0u;
    }
    const bool wasChild = lg.IsChild;
    const bool wasAdult = lg.IsAdult;
    const bool wasDay = lg.AtDay;
    const bool wasNight = lg.AtNight;
    const RandomizerRegion wasRegion = lg.CurrentRegionKey;
    lg.IsChild = true;
    lg.IsAdult = false;
    lg.AtDay = true;
    lg.AtNight = false;
    // Asked at the root (scene SCENE_ID_MAX, where ItemUseAllowed restricts
    // nothing), not in whatever region the search processed last: the scene gates
    // of play are transient, and the save-warp reaches an unrestricted scene.
    lg.CurrentRegionKey = RR_ROOT;
    const bool canSoar = lg.CanUse(RG_SONG_OF_SOARING_OOT);
    lg.IsChild = wasChild;
    lg.IsAdult = wasAdult;
    lg.AtDay = wasDay;
    lg.AtNight = wasNight;
    lg.CurrentRegionKey = wasRegion;
    return canSoar ? RSBS_COMBO_TRAVEL_INTO_MM : 0u;
}

// ============================================================================
// The vtable
// ============================================================================

int OoT_ComboLogic_BeginQuery(void* self) {
    (void)self;
    // Validate BEFORE mutating anything, so a refusal leaves no half-open
    // bracket for `endQuery` to guess about.
    if (!OoTComboLogicReady()) {
        fprintf(stderr, "[OoT/ComboLogic] beginQuery refused: no OTRGlobals / Rando::Context / logic singleton\n");
        return 0;
    }
    if (sInQuery) {
        // The coordinator calls beginQuery exactly once per round. A second one
        // without a teardown is a coordinator bug, and silently re-detaching
        // would orphan the first round's heap context.
        fprintf(stderr, "[OoT/ComboLogic] beginQuery refused: a query is already open\n");
        return 0;
    }

    auto ctx = Rando::Context::GetInstance();
    Rando::Logic* lg = OoTComboLogicSingleton();

    sPriorWasLiveSave = (lg->GetSaveContext() == &gSaveContext);

    // THE DETACH. Everything the round simulates lands in the fresh heap
    // SaveContext this allocates, never in gSaveContext.
    lg->Reset(true);

    // A DEFINED graph state even before the first `expand`: region bits and pool
    // marks cleared. Without these, `crossingOpen` and `checkReached` between
    // `beginQuery` and the first `expand` would report the PREVIOUS round's
    // residue — and the lock asserts the crossing is CLOSED here and OPEN after
    // the expand, which is the differential that proves the reset happens at all.
    //
    // THE SETTINGS' STARTING INVENTORY IS DELIBERATELY NOT APPLIED HERE. `expand`
    // re-derives the round's whole inventory from scratch on every call (see the
    // block there) and `ReachabilitySearch`'s own `ResetLogic` applies the
    // starting inventory exactly once per search, so applying it here too would
    // either be discarded or double-counted. The inventory a round evaluates
    // against is therefore (starting inventory + everything granted), applied
    // once each, and that is decided in one place rather than two.
    Regions::AccessReset();
    ctx->LocationReset();

    sGrantedOrder.clear();
    sWithheld.clear();
    sPrevReachedChecks = -1;
    sPrevReachedRegions = -1;
    // THE TRAVEL FACTS (ABI 10): none accepted yet, and each song's destination
    // read from the entrance graph, which already holds this world's shuffle.
    sOoTTravelAccepted = 0u;
    for (int song = 0; song < RSBS_MMWP_SONG_COUNT; ++song) {
        sOoTTravelDest[song] = OoTComboTravelGraphDest(song);
    }
    sInQuery = true;
    // THE ROUND CLAMP, for exactly the life of the round: every grant from here
    // to `endQuery` — the assumed copies, `expand`'s re-application of them, the
    // starting inventory `ReachabilitySearch` applies and the placed copies it
    // harvests — stops at the item's top tier or the counter's maximum instead of
    // walking the next field or wrapping the counter's storage.
    Rando::gComboLogicRoundClamp = !sTestSuppressRoundClamp;
    // The tier clamp is on everywhere (#726); only the order leg's red half
    // turns it off, for its suppressed round.
    Rando::gComboLogicTierClampSuppressed = sTestSuppressRoundClamp;
    ++sBeginQueryCount;
    return 1;
}

/**
 * Grant ONE COPY of an OoT item into the detached simulated inventory.
 *
 * ONE CALL IS ONE COPY (combo_logic.h ABI 3). The ABI-2 version of this function
 * DE-DUPLICATED by id, because the contract then said repeats "must be harmless"
 * and the give path is not: `RG_PROGRESSIVE_*` rows do
 * `SetUpgrade(x, CurrentUpgrade(x) + 1)` with no upper clamp and `SetUpgrade`
 * ORs the level into a masked field without masking the level, so a copy past
 * the top tier walks into the NEXT field. Measured by the
 * `combo-logic-multiplicity` row with the clamp off, which is upstream's own
 * arithmetic: the wallet's two-bit field reads 1, 2, 3 and then 0 on the fourth
 * upgrade, with the carry landing in the bullet bag's bits — a LOWERED capacity.
 * The de-dup avoided that and paid for it with a round in which the player held
 * one of each id, which is why no real world could be proved (#645, 2026-09-22).
 *
 * THE FIX IS A CLAMP, NOT A DE-DUP. `beginQuery` sets
 * `Rando::gComboLogicRoundClamp` and `endQuery` clears it; while it is
 * set, logic.cpp's progressive rows stop a GRANT at the item's own top tier —
 * the tier `Item::GetGIEntry` itself resolves the last copy to (strength, bomb
 * bag, quiver, bullet bag, sticks, nuts: 3; scale: 2; wallet: 3 with the tycoon
 * wallet in the seed, else 2; magic: 2). So every copy counts, and a surplus copy
 * is inert at the top. The TIER half of that clamp is no longer round-scoped
 * (#726): OoT's own fill overshot the same way on a plentiful pool, so logic.cpp
 * now stops every grant at the top tier; the round flag still bounds the
 * counters below.
 *
 * WHY THE CLAMP HAS TO LIVE IN logic.cpp AND NOT HERE. Copies reach
 * `ApplyItemEffect` by three paths and this function is only one of them:
 * `expand` re-applies `sGrantedOrder`, `ReachabilitySearch`'s `ResetLogic`
 * applies the settings' starting inventory, and the search HARVESTS every
 * placed copy it reaches (`ApplyOrStoreItem` -> `ApplyPlacedItemEffect`). A
 * guard here would see the first and miss the other two — and the harvest is
 * exactly where a plentiful surplus lands.
 *
 * COUNTERS ARE CLAMPED TOO, by the same flag. An earlier version of this
 * comment said OoT's counters "need nothing" because no bag could hold enough
 * copies to overflow one; review (PR #728) showed that bound is false:
 * `Combo_Logic_RunRound` takes an assumed set of any size (combo-logic-measure's
 * M2b assumes 2489 rows in one round), and the storage is narrow — `dungeonKeys`
 * is an `s8` that `GetSmallKeyCount` returns as an `int8_t`, so the 128th key
 * copy wraps the count from 127 to -128; `GetGSCount` narrows tokens to `uint8_t`; beans and
 * triforce pieces are 8-bit. So logic.cpp's small-key, token, triforce-piece,
 * heart and bean rows stop a GRANT at `Rando::ComboLogicCounterMax` — derived
 * from OoT's own static location table (keys, tokens) or the seed's settings
 * (triforce pieces) — and a copy at the maximum is absorbed, never lowering.
 * Observed with the clamp off and locked with it on by combo-logic-multiplicity
 * (C1/C2).
 *
 * ORDER-INDEPENDENT ONLY BECAUSE OF THE CLAMP. Unclamped, the order of copies
 * DOES change the round: a wallet copy past the top carries into the bullet
 * bag's field, so [slingshot, wallet x5] and [wallet x5, slingshot] end with
 * different bullet-bag levels (and only one of them sets the slingshot's
 * inventory slot, which is keyed on the bullet bag reading 0). Clamped, every
 * progressive row reads and writes only its own field (and wallet, strength and
 * scale their own first-tier flag), and every counter only its own count, so the
 * round is a function of the multiset of copies, which the contract requires.
 * Locked through the vtable, red half included, by combo-logic-multiplicity (P).
 */
void OoT_ComboLogic_AssumeOwnItem(void* self, uint16_t ownItemId) {
    (void)self;
    if (!sInQuery || !OoTComboLogicReady()) {
        return;
    }
    // IDENTITY, not range (added on review): a range test accepts the item table's
    // gaps, and a gap row is default-constructed — see OoTComboLogicIsRealItem for
    // what applying one actually does.
    if (!OoTComboLogicIsRealItem((RandomizerGet)ownItemId)) {
        fprintf(stderr, "[OoT/ComboLogic] assumeOwnItem ignored: %u is not a real OoT item row\n", (unsigned)ownItemId);
        return;
    }
    // Every call is a copy: recorded, and applied, with no de-duplication.
    sGrantedOrder.push_back(ownItemId);
    Rando::StaticData::RetrieveItem((RandomizerGet)ownItemId).ApplyEffect();
}

/**
 * One reachability expansion.
 *
 * `ReachabilitySearch` recomputes the WHOLE closure from `RR_ROOT` each call
 * (its `ResetLogic` clears region bits and pool marks first) over the CURRENT
 * simulated inventory, harvesting every placed item it reaches as it goes. So
 * one call is already a fixpoint over the placements; what the coordinator's
 * alternation adds is the items that arrive from the OTHER game between calls.
 *
 * `changed` is therefore "did the closure GROW since this round's last expand",
 * measured on two counts that can only rise while the inventory only rises. It
 * is not "did the search do work" — the search does the same work every time.
 * The first expand of a round always reports change (there is no previous
 * measurement), which is correct: something opened, namely everything.
 *
 * THE ROUND'S INVENTORY IS RE-DERIVED FROM SCRATCH ON EVERY CALL, and that is a
 * correctness fix rather than tidiness. `ReachabilitySearch`'s `ResetLogic`
 * APPLIES THE STARTING INVENTORY EVERY TIME (`fill.cpp:324-325`) without clearing
 * the simulated inventory first, so a round that expands three times applies it
 * three times. For the progressive rows that is not idempotent — each application
 * is `SetUpgrade(x, CurrentUpgrade + 1)` — so a world whose settings start the
 * player with a progressive item would have its wallet, quiver or strength tier
 * INFLATED by one per extra alternation, and the round would prove reachability
 * the player does not have. That is an OVER-approximation, which is the one
 * direction an assumed fill may not err in.
 *
 * So each expand rebuilds the baseline: `Logic::Reset(true)` (inventory empty,
 * still detached), re-apply exactly the ids granted this round in the order they
 * arrived, then let the search apply the starting inventory once and re-harvest
 * every placed item it reaches. The result is that `expand` is a pure function of
 * (granted set, placements, settings): calling it twice with nothing granted in
 * between gives the identical closure, which is also what makes the round
 * converge in two alternations instead of drifting.
 */
int OoT_ComboLogic_Expand(void* self) {
    (void)self;
    if (!sInQuery || !OoTComboLogicReady()) {
        return 0;
    }
    auto ctx = Rando::Context::GetInstance();
    Rando::Logic* lg = OoTComboLogicSingleton();

    // Rebuild the round's inventory baseline — see the block above.
    lg->Reset(true);
    Regions::AccessReset();
    ctx->LocationReset();
    for (const uint16_t granted : sGrantedOrder) {
        Rando::StaticData::RetrieveItem((RandomizerGet)granted).ApplyEffect();
    }

    // THE WITHHELD HOSTS (ABI 6). The search harvests every placed item it
    // reaches, so a withheld host's item is lifted out for exactly the length of
    // the search and put back before anything else reads the location — the same
    // lift-out / put-back that OoT's own `IsBeatableWithout` (`fill.cpp`) does
    // (there through `DelayItem` since upstream PR 7275, which leaves the price
    // alone). The host is still reached (its `addedToPool` mark is set
    // by the search as for any empty location); it just yields nothing. The price
    // `SetPlacedItem` rewrites is put back too, so a lifted shop slot keeps its
    // price.
    struct OoTLifted {
        Rando::ItemLocation* il;
        RandomizerGet item;
        uint16_t price;
    };
    std::vector<OoTLifted> lifted;
    for (const RandomizerCheck rc : sWithheld) {
        Rando::ItemLocation* il = ctx->GetItemLocation(rc);
        if (il == nullptr || il->GetPlacedRandomizerGet() == RG_NONE) {
            continue;
        }
        lifted.push_back({ il, il->GetPlacedRandomizerGet(), il->GetPrice() });
        il->SetPlacedItem(RG_NONE);
    }

    // The return value is deliberately unused: with placed items everywhere and
    // calculatingAvailableChecks false the returned vector holds only the EMPTY
    // reachable locations, while the `addedToPool` marks the search set along the
    // way are the complete closure — and those marks are what `checkReached`,
    // `reachedEmptyHosts` and `goalReached` read.
    ReachabilitySearch(ctx->allLocations);

    for (auto it = lifted.rbegin(); it != lifted.rend(); ++it) {
        it->il->SetPlacedItem(it->item);
        if (!it->il->HasCustomPrice()) {
            it->il->SetPrice(it->price);
        }
    }

    const int checks = OoTComboLogicReachedCheckCount();
    const int regions = OoTComboLogicReachedRegionCount();
    sLastExpandReachedChecks = checks;
    sLastExpandReachedRegions = regions;

    const bool grew = (sPrevReachedChecks < 0) || (checks > sPrevReachedChecks) || (regions > sPrevReachedRegions);
    sPrevReachedChecks = checks;
    sPrevReachedRegions = regions;
    return grew ? 1 : 0;
}

int OoT_ComboLogic_CrossingOpen(void* self) {
    (void)self;
    if (!OoTComboLogicReady()) {
        return 0;
    }
    // Audit §4.5: the OoT->MM crossing is the Happy Mask Shop, which is
    // child-only and day-entered; the coordinator's observable is the region's
    // CHILD access. A region fact, not a new graph edge — no region file changes
    // for increment 3 (audit amendment 3).
    Region* shop = RegionTable(RR_MARKET_MASK_SHOP);
    return (shop != nullptr && shop->Child()) ? 1 : 0;
}

int OoT_ComboLogic_CheckReached(void* self, uint16_t hostCheck) {
    (void)self;
    if (!OoTComboLogicReady() || !OoTComboLogicIsRealCheck((RandomizerCheck)hostCheck)) {
        return 0;
    }
    Rando::ItemLocation* il = Rando::Context::GetInstance()->GetItemLocation((RandomizerCheck)hostCheck);
    return (il != nullptr && il->IsAddedToPool()) ? 1 : 0;
}

/**
 * Shared body of the two host enumerations. `reachedOnly` adds the reachability
 * term and nothing else, which is what makes `allEmptyHosts` a SUPERSET of
 * `reachedEmptyHosts` by construction rather than by review.
 *
 * ORDER: ascending `RC_*` id. A function of the location table alone — it cannot
 * be perturbed by the order items were granted this round, which is the property
 * combo_logic.h requires so that the coordinator's uniform draw is a function of
 * the seed and not of the search's shape.
 *
 * TRUNCATION: at most `cap` ids are written and the TOTAL is always returned, in
 * both the count-only and the write case, so the coordinator can tell a truncated
 * answer from an exhausted one.
 *
 * WHAT BOUNDS THE TOTAL, corrected on review. Not RC_MAX: every id not in `owned`
 * is skipped, so the total is at most |`ctx->allLocations`| — which is a function
 * of the SETTINGS (`Context::GenerateLocationPool` adds pots, grass, crates,
 * beehives, trees, bushes, freestanding, fish, scrubs, cows and tokens as their
 * shuffles are enabled) and can exceed `RSBS_COMBO_LOGIC_PLACEMENT_CAP`, at which
 * point `ComboLogicCollectFrom` refuses the fill with ERR_CAPACITY rather than
 * truncating. The lock measures the real number over a fully emptied world and
 * asserts it against the cap; `OoT_ComboLogic_TestOwnedHostCount` is the bridge.
 */
int OoTComboLogicEnumerateHosts(uint16_t* out, int cap, bool reachedOnly) {
    if (!OoTComboLogicReady()) {
        return 0;
    }
    auto ctx = Rando::Context::GetInstance();
    const std::vector<bool>& owned = OoTComboLogicOwnedHosts();

    int total = 0;
    for (int i = 1; i < kOoTCheckIdSpace; ++i) {
        const RandomizerCheck rc = (RandomizerCheck)i;
        if (!owned[(size_t)i] || !OoTComboLogicIsRealCheck(rc)) {
            continue;
        }
        Rando::ItemLocation* il = ctx->GetItemLocation(rc);
        if (il == nullptr) {
            continue;
        }
        // "Unassigned" is: nothing is in it, AND this engine has not been given
        // it by the coordinator. The second term is belt-and-braces (a host the
        // coordinator placed on holds either a real item or the junk cover, so
        // the first term already excludes it) and it keeps the two facts
        // independent, so a future junk cover of RG_NONE could not resurrect a
        // filled host as a candidate.
        if (il->GetPlacedRandomizerGet() != RG_NONE || OoTComboLogicPlacementIndex(rc) >= 0) {
            continue;
        }
        if (reachedOnly && !il->IsAddedToPool()) {
            continue;
        }
        if (out != nullptr && total < cap) {
            out[total] = (uint16_t)rc;
        }
        ++total;
    }
    return total;
}

int OoT_ComboLogic_ReachedEmptyHosts(void* self, uint16_t* out, int cap) {
    (void)self;
    return OoTComboLogicEnumerateHosts(out, cap, true);
}

int OoT_ComboLogic_AllEmptyHosts(void* self, uint16_t* out, int cap) {
    (void)self;
    // CALLED OUTSIDE ANY ROUND, and this body honours that: it consults the
    // location table and the engine's own placements, never `sInQuery`, the
    // simulated inventory or the reached marks.
    return OoTComboLogicEnumerateHosts(out, cap, false);
}

/**
 * Is OoT's half beaten right now?
 *
 * `CheckBeatable`'s condition, read as a FACT rather than recomputed. The
 * condition itself is `fill.cpp:445`: a location holding `RG_TRIFORCE` becomes
 * `addedToPool`. Calling `CheckBeatable()` here instead would call `ResetLogic`
 * and throw away the round's inventory — the contract wants a pure read, and a
 * goal probe that reset the search would make every round after it answer a
 * different question.
 *
 * The scan covers the whole id space because WHICH check holds the triforce is a
 * settings answer (`RC_GANON` normally, `RC_TRIFORCE_COMPLETED` under triforce
 * hunt — `item_pool.cpp:322-331`), and a world with no `RG_TRIFORCE` placed at
 * all (no fill in this process) correctly answers 0.
 */
int OoT_ComboLogic_GoalReached(void* self) {
    (void)self;
    if (!OoTComboLogicReady()) {
        return 0;
    }
    auto ctx = Rando::Context::GetInstance();
    for (int i = 1; i < kOoTCheckIdSpace; ++i) {
        const RandomizerCheck rc = (RandomizerCheck)i;
        if (!OoTComboLogicIsRealCheck(rc)) {
            continue;
        }
        Rando::ItemLocation* il = ctx->GetItemLocation(rc);
        if (il != nullptr && il->GetPlacedRandomizerGet() == RG_TRIFORCE && il->IsAddedToPool() &&
            std::find(sWithheld.begin(), sWithheld.end(), rc) == sWithheld.end()) {
            // A withheld host (ABI 6) is reached but yields nothing, the Triforce
            // included: the round was asked about a world without it.
            return 1;
        }
    }
    return 0;
}

/**
 * `triforcePieces` (ABI 4, ADR 0010 answer O10): OoT's half of the ONE shared
 * piece count, read from the DETACHED simulated save the round's `expand`
 * rebuilt — the pieces this round assumed (`assumeOwnItem`) plus the ones its
 * search harvested from reached hosts. Both routes grant through
 * `ApplyItemEffect`, whose round clamp stops the counter at
 * `RSK_TRIFORCE_HUNT_PIECES_TOTAL + 1` (`logic.cpp`), so OoT's half never
 * answers more than OoT's own pool holds. A pure read, like `goalReached`, and
 * 0 outside a round.
 */
int OoT_ComboLogic_TriforcePieces(void* self) {
    (void)self;
    if (!sInQuery || !OoTComboLogicReady()) {
        return 0;
    }
    return (int)OoTComboLogicSingleton()->GetSaveContext()->ship.quest.data.randomizer.triforcePiecesCollected;
}

/**
 * Record that an OoT host holds `item`.
 *
 * Own-origin: `Context::PlaceItemInLocation`, the port's own primitive, so the
 * location's bookkeeping is whatever OoT's fill would have produced.
 * Foreign-origin: the host physically receives a FIXED OoT junk item and the
 * foreign identity stays in the coordinator's table — a raw `RI_*` never enters
 * OoT's tables (ADR 0002), and the junk is the degrade the whole cross-game
 * feature already relies on (`foreign_items.h`: with the placement table absent
 * the check just yields the junk it really holds).
 *
 * BRACKETED ON TWO THINGS, because this is called outside any query: the save
 * context is parked at an engine-owned scratch that is RESET before each call (see
 * OoTComboLogicScratchSave — the first version of this file claimed the next
 * `beginQuery` wiped it, which was false), and `Logic::inLogic[]` is saved and
 * restored around the call because `Item::ApplyEffect` writes it too and no
 * save-pointer swap can redirect that (see OoTComboLogicSaveLogicVals). Together
 * those two make "place must not grant the item" true of the whole live singleton
 * and not merely of the player's save.
 *
 * IDEMPOTENT for the same (host, item): the coordinator re-applies its whole
 * table after every snapshot restore, so a repeat is a no-op and not a refusal.
 */
int OoT_ComboLogic_Place(void* self, uint16_t hostCheck, SharedItem item) {
    (void)self;
    if (!OoTComboLogicReady()) {
        return 0;
    }
    const RandomizerCheck rc = (RandomizerCheck)hostCheck;
    if (!OoTComboLogicIsRealCheck(rc)) {
        fprintf(stderr, "[OoT/ComboLogic] place refused: %u is not a real OoT check\n", (unsigned)hostCheck);
        return 0;
    }
    auto ctx = Rando::Context::GetInstance();
    Rando::ItemLocation* il = ctx->GetItemLocation(rc);
    if (il == nullptr) {
        return 0;
    }

    const int existing = OoTComboLogicPlacementIndex(rc);
    if (existing >= 0) {
        const SharedItem& held = sPlacements[existing].item;
        if (held.originGame == item.originGame && held.id == item.id) {
            return 1; // idempotent re-apply
        }
        fprintf(stderr,
                "[OoT/ComboLogic] place: OoT check %u already holds origin=%u id=%u; replacing with origin=%u id=%u\n",
                (unsigned)hostCheck, (unsigned)held.originGame, (unsigned)held.id, (unsigned)item.originGame,
                (unsigned)item.id);
    } else if (sPlacementCount >= RSBS_COMBO_LOGIC_PLACEMENT_CAP) {
        fprintf(stderr, "[OoT/ComboLogic] place refused: engine placement table full (%d)\n",
                (int)RSBS_COMBO_LOGIC_PLACEMENT_CAP);
        return 0;
    }

    RandomizerGet toPlace;
    if (item.originGame == (uint8_t)GAME_OOT) {
        // Identity, not range — same reason as in assumeOwnItem, and the refusal
        // happens before any bookkeeping so a rejected place changes nothing.
        if (!OoTComboLogicIsRealItem((RandomizerGet)item.id)) {
            fprintf(stderr, "[OoT/ComboLogic] place refused: %u is not a real OoT item row\n", (unsigned)item.id);
            return 0;
        }
        toPlace = (RandomizerGet)item.id;
    } else if (item.originGame == (uint8_t)GAME_NONE) {
        fprintf(stderr, "[OoT/ComboLogic] place refused: item carries no origin\n");
        return 0;
    } else {
        toPlace = kOoTForeignJunkCover;
    }

    const int slot = (existing >= 0) ? existing : sPlacementCount;
    if (existing < 0) {
        sPlacements[slot].host = rc;
        sPlacements[slot].priorItem = il->GetPlacedRandomizerGet();
        ++sPlacementCount;
    }
    sPlacements[slot].item = item;

    // THE BRACKET, over BOTH halves of what the item effect writes. Restored
    // unconditionally, because the re-attach rule only means something if nothing
    // can leave `Logic` pointing somewhere else.
    //
    // Half one: the save context, parked at a freshly reset scratch. Bracketed
    // whatever `prior` was, not only when it was `&gSaveContext` (tightened on
    // review): parking and restoring a heap context is just as safe, nothing is
    // freed here, and "place never grants" should not be a property that depends on
    // whether a generation happens to be mid-flight.
    //
    // Half two: `Logic::inLogic[]`, which no save-pointer swap can redirect —
    // see OoTComboLogicSaveLogicVals.
    Rando::Logic* lg = OoTComboLogicSingleton();
    SaveContext* prior = lg->GetSaveContext();
    SaveContext* scratch = OoTComboLogicScratchSave(true);
    const bool bracket = (scratch != nullptr);
    static bool sLogicValsBeforePlace[LOGIC_MAX];
    OoTComboLogicSaveLogicVals(sLogicValsBeforePlace);
    if (bracket) {
        lg->SetSaveContext(scratch);
    }
    ctx->PlaceItemInLocation(rc, toPlace, false);
    if (bracket) {
        lg->SetSaveContext(prior);
    }
    OoTComboLogicRestoreLogicVals(sLogicValsBeforePlace);
    return 1;
}

void OoT_ComboLogic_ClearPlacements(void* self) {
    (void)self;
    if (!OoTComboLogicReady()) {
        sPlacementCount = 0;
        return;
    }
    auto ctx = Rando::Context::GetInstance();
    // Restore the PRIOR item, not RG_NONE: the coordinator draws its hosts from
    // this engine's empty lists, so the prior is RG_NONE in the fill's own shape,
    // but Combo_Logic_Place can author onto any host and a roll-back that wrote
    // RG_NONE over somebody else's placement would corrupt a world it never
    // decided.
    for (int i = sPlacementCount - 1; i >= 0; --i) {
        Rando::ItemLocation* il = ctx->GetItemLocation(sPlacements[i].host);
        if (il != nullptr) {
            il->SetPlacedItem(sPlacements[i].priorItem);
        }
    }
    sPlacementCount = 0;
}

/**
 * End the round and put `Logic`'s coupling back.
 *
 * SAFE AFTER A FAILED `beginQuery` AND SAFE TWICE. `sInQuery` is the guard: a
 * teardown on a side whose bracket never opened returns immediately, so there is
 * no double-restore and no "restore" of a pointer nobody captured.
 *
 * WHAT THE COORDINATOR ACTUALLY DOES, corrected on review. The first version of
 * this comment said the coordinator is entitled to tear down a side whose bracket
 * never opened, and the merged coordinator does not do that: its teardown is
 * `if (began[g]) e->endQuery(e->self)` and `began[g]` is set only after
 * `beginQuery` returned nonzero (`src/common/combo_logic.c`). So this guard is
 * DEFENSIVE against a coordinator that stops guarding — which a future increment
 * may well do, since the snapshot is taken before `beginQuery` and an unguarded
 * symmetric teardown is the obvious simplification — and not a contract obligation
 * the coordinator as merged imposes. The lock is honest about the same thing: it
 * provokes a refusal it CAN provoke (a second `beginQuery` inside an open query)
 * and then asserts a repeated `endQuery` is a no-op.
 */
void OoT_ComboLogic_EndQuery(void* self) {
    (void)self;
    if (!sInQuery) {
        return;
    }
    sInQuery = false;
    sWithheld.clear();
    sOoTTravelAccepted = 0u;
    ++sEndQueryCount;
    // The clamp is a property of the ROUND. Off again before anything else, so no
    // later OoT evaluation — its own fill, CheckBeatable, gameplay — runs with it.
    Rando::gComboLogicRoundClamp = false;
    Rando::gComboLogicTierClampSuppressed = false;

    Rando::Logic* lg = OoTComboLogicSingleton();
    if (lg == nullptr) {
        return;
    }
    if (!sPriorWasLiveSave) {
        // The prior pointer was a heap context that `Logic::Reset(true)` already
        // free()d; the honest end state is the fresh detached context we hold.
        return;
    }
    SaveContext* mine = lg->GetSaveContext();
    lg->SetSaveContext(&gSaveContext);
    if (mine != nullptr && mine != &gSaveContext && mine != OoTComboLogicScratchSave(false)) {
        // Released with free(), mirroring `Logic::NewSaveContext` exactly
        // (`logic.cpp:2310-2315`). Without this the fill orphans one ~136 KB
        // SaveContext per ROUND — and it runs a round per bag item — because the
        // next round's Reset(true) sees mSaveContext == &gSaveContext and frees
        // nothing. The new/free mismatch is the port's own inherited UB (audit
        // §1.8 hazard 2), recorded there and not introduced here.
        free(mine);
    }
}

/** The RsbsSongCheck index (combo_song_pool.h) of an OoT song check, or -1
 *  (#1542 S0). A switch over the twelve check names, so a renamed or removed row
 *  fails to compile; the SongCheckTables row proves it is a bijection onto OoT's
 *  RCTYPE_SONG_LOCATION rows. */
int OoT_SongCheckIndex(RandomizerCheck rc) {
    switch (rc) {
        case RC_SONG_FROM_SARIA:
            return RSBS_SONG_CHECK_OOT_SARIA;
        case RC_SHEIK_IN_FOREST:
            return RSBS_SONG_CHECK_OOT_SHEIK_FOREST;
        case RC_SONG_FROM_MALON:
            return RSBS_SONG_CHECK_OOT_MALON;
        case RC_SONG_FROM_OCARINA_OF_TIME:
            return RSBS_SONG_CHECK_OOT_OCARINA_OF_TIME;
        case RC_SONG_FROM_IMPA:
            return RSBS_SONG_CHECK_OOT_IMPA;
        case RC_SONG_FROM_ROYAL_FAMILYS_TOMB:
            return RSBS_SONG_CHECK_OOT_ROYAL_TOMB;
        case RC_SONG_FROM_WINDMILL:
            return RSBS_SONG_CHECK_OOT_WINDMILL;
        case RC_SHEIK_IN_KAKARIKO:
            return RSBS_SONG_CHECK_OOT_SHEIK_KAKARIKO;
        case RC_SHEIK_IN_CRATER:
            return RSBS_SONG_CHECK_OOT_SHEIK_CRATER;
        case RC_SHEIK_IN_ICE_CAVERN:
            return RSBS_SONG_CHECK_OOT_SHEIK_ICE_CAVERN;
        case RC_SHEIK_AT_COLOSSUS:
            return RSBS_SONG_CHECK_OOT_SHEIK_COLOSSUS;
        case RC_SHEIK_AT_TEMPLE:
            return RSBS_SONG_CHECK_OOT_SHEIK_TEMPLE;
        default:
            return -1;
    }
}

/**
 * WHY AN OCARINA OF TIME CHECK MAY NOT HOST A MAJORA'S MASK ITEM (#1600 step 6).
 * One reason per row of the static location table, computed once from the row's
 * type, actor and scene and the by-name exceptions below; the host predicate
 * accepts a row unless its reason denies it. Every live condition (the song
 * checks' frozen Shuffle Songs and Skip Child Zelda, the song-host test
 * override) stays in the predicate, outside this table.
 *
 * Beside each deny reason: what must be true before it may be lifted, and the
 * #1600 step that lifts it (issue-1600 plan; lifting one moves worlds, so it
 * needs a re-pin and the generator-version rule). A type or a shape this switch
 * does not name is OOT_HOST_DENY_UNCLASSIFIED, so a new upstream type, a new
 * merchant or a shelf on another actor is refused until someone traces it; so
 * is a new upstream row of an accepted shape (a new chest), which is not in
 * kOoTHostTracedRows.
 * Row OoTHostReasons pins the count of every reason.
 */
enum OoTHostReason : uint8_t {
    // Accepted: delivered by the RC-queue drain, traced class by class (#800 and
    // the predicate's comment below): chests, plain shelves, Business Scrubs, the
    // four traced merchants and the chest game's reward, and since step 7 (Flip
    // W) every world pickup (OoTHostReasonOfShape's `world` answer), which
    // kOoTHostTracedRows does not list.
    OOT_HOST_OK,
    // Answered live by the predicate's song branch (#1542), never by this table.
    OOT_HOST_SONG,
    // Not a row of the table (a gap in the RandomizerCheck enum, RC_UNKNOWN_CHECK).
    // Never lifted.
    OOT_HOST_DENY_UNKNOWN_ROW,
    // A world pickup (pots, grass, crates, trees, bushes, rocks, boulders, hives,
    // icicles, red ice, wonder items, freestanding items, fairies, cows, skull
    // tokens, Gerudo Fortress keys, collectible keys and heart pieces, boss
    // hearts, the overworld fish). Lifted by step 7 (Flip W): no row carries it
    // any more, they are OOT_HOST_OK; the value stays so the names and counts
    // keep their places. The overworld fish open with them: each is one fish on
    // one check, and fishsanity.cpp's receive-only step is the pond's
    // (Fishsanity::AdvancePond), which the overworld fish never run.
    OOT_HOST_DENY_WORLD_PICKUP,
    // A silver rupee. Stays denied at step 7 with its generation pin
    // (OoTChestSilverPaired): its give path is untraced for a crossing.
    OOT_HOST_DENY_SILVER_RUPEE,
    // The chest game's room chests and shopkeeper (the reward is OK). Stays
    // denied with its generation pin: the shopkeeper's give marks his check
    // collected before his flag is set, so the drain never sees it
    // (OoTHostContractSweep, exception 3).
    OOT_HOST_DENY_CHEST_GAME,
    // The fishing pond's fish and the Hyrule Loach. Several fish share one check,
    // and the pond advances only on a native receive (Fishsanity::AdvancePond).
    // Not lifted by any step of the plan.
    OOT_HOST_DENY_POND_FISH,
    // Given, or able to be given, at file creation through StartingItemGive
    // (savefile.cpp, Randomizer_InitSaveFile), which has no crossing branch;
    // denied by ruling. Link's Pocket is always a creation give: never lifted.
    // The other three are creation gives only under a condition, and otherwise
    // ordinary gives: the egg while Skip Child Zelda is on and the egg is
    // shuffled (under Skip Waking Talon, or Skip Child Zelda with the egg not
    // shuffled, its check is only marked, no give), else Malon's; the letter while
    // Skip Child Zelda is on or the letter is started and not shuffled, else
    // Zelda's; the Master Sword while Shuffle Master Sword is on and the start is
    // adult, else the pedestal's. Lifting one needs a live condition in the
    // predicate, as the song branch has for Impa, not a static row; step 8
    // decides them with the named-before-give rows. Impa's song is the song
    // branch's (refused there while Skip Child Zelda is in effect).
    OOT_HOST_DENY_CREATION_GIVE,
    // An NPC or minigame give whose item is named or priced before the give (the
    // message builders, StaticHints): adult trade, frogs, the Ocarina of Time,
    // the great fairies and every other unchested STANDARD row, and Dampé's paid
    // gravedigging tour by name (a world-pickup shape, but a paid minigame).
    // Lifted by step 8 once a name and price helper sits at each site.
    OOT_HOST_DENY_NAMED_BEFORE_GIVE,
    // A dungeon reward from a boss's blue warp. Lifted by step 9, and then only
    // when rewards are shuffled anywhere (needs step 6's rewards golden).
    OOT_HOST_DENY_REWARD,
    // No collection flag arms it (SPOILER_CHK_NONE): gossip stones, the static
    // hints, Ganon and the triforce hunt's goal. Not item checks; never lifted.
    OOT_HOST_DENY_NO_FLAG,
    // A type, a shape or a row nobody traced (the default; an accepted shape's
    // row must also be in kOoTHostTracedRows). Lifted row by row, by tracing it.
    OOT_HOST_DENY_UNCLASSIFIED,
    OOT_HOST_REASON_COUNT,
};

const char* const kOoTHostReasonNames[OOT_HOST_REASON_COUNT] = {
    "OK",
    "SONG",
    "DENY_UNKNOWN_ROW",
    "DENY_WORLD_PICKUP",
    "DENY_SILVER_RUPEE",
    "DENY_CHEST_GAME",
    "DENY_POND_FISH",
    "DENY_CREATION_GIVE",
    "DENY_NAMED_BEFORE_GIVE",
    "DENY_REWARD",
    "DENY_NO_FLAG",
    "DENY_UNCLASSIFIED",
};

/**
 * THE ROWS TRACED AS HOSTS, by name (#1600 step 6): every row whose shape is
 * accepted today (a chest, a plain shelf, a Business Scrub, a traced merchant,
 * the chest game's reward). A row of an accepted shape that is not listed here
 * (a chest a later upstream update adds) is OOT_HOST_DENY_UNCLASSIFIED until it
 * is traced and added, so a new upstream row is denied by default. Row
 * OoTHostReasons pins the count and a digest of the accepted ids. 409 rows.
 */
const RandomizerCheck kOoTHostTracedRows[] = {
    RC_KF_MIDOS_TOP_LEFT_CHEST,
    RC_KF_MIDOS_TOP_RIGHT_CHEST,
    RC_KF_MIDOS_BOTTOM_LEFT_CHEST,
    RC_KF_MIDOS_BOTTOM_RIGHT_CHEST,
    RC_KF_KOKIRI_SWORD_CHEST,
    RC_KF_STORMS_GROTTO_CHEST,
    RC_KF_SHOP_ITEM_1,
    RC_KF_SHOP_ITEM_2,
    RC_KF_SHOP_ITEM_3,
    RC_KF_SHOP_ITEM_4,
    RC_KF_SHOP_ITEM_5,
    RC_KF_SHOP_ITEM_6,
    RC_KF_SHOP_ITEM_7,
    RC_KF_SHOP_ITEM_8,
    RC_LW_NEAR_SHORTCUTS_GROTTO_CHEST,
    RC_LW_DEKU_SCRUB_NEAR_BRIDGE,
    RC_LW_DEKU_SCRUB_NEAR_DEKU_THEATER_LEFT,
    RC_LW_DEKU_SCRUB_NEAR_DEKU_THEATER_RIGHT,
    RC_LW_DEKU_SCRUB_GROTTO_FRONT,
    RC_LW_DEKU_SCRUB_GROTTO_REAR,
    RC_SFM_WOLFOS_GROTTO_CHEST,
    RC_SFM_DEKU_SCRUB_GROTTO_FRONT,
    RC_SFM_DEKU_SCRUB_GROTTO_REAR,
    RC_HF_NEAR_MARKET_GROTTO_CHEST,
    RC_HF_SOUTHEAST_GROTTO_CHEST,
    RC_HF_OPEN_GROTTO_CHEST,
    RC_HF_DEKU_SCRUB_GROTTO,
    RC_MARKET_TREASURE_CHEST_GAME_REWARD,
    RC_MARKET_BAZAAR_ITEM_1,
    RC_MARKET_BAZAAR_ITEM_2,
    RC_MARKET_BAZAAR_ITEM_3,
    RC_MARKET_BAZAAR_ITEM_4,
    RC_MARKET_BAZAAR_ITEM_5,
    RC_MARKET_BAZAAR_ITEM_6,
    RC_MARKET_BAZAAR_ITEM_7,
    RC_MARKET_BAZAAR_ITEM_8,
    RC_MARKET_POTION_SHOP_ITEM_1,
    RC_MARKET_POTION_SHOP_ITEM_2,
    RC_MARKET_POTION_SHOP_ITEM_3,
    RC_MARKET_POTION_SHOP_ITEM_4,
    RC_MARKET_POTION_SHOP_ITEM_5,
    RC_MARKET_POTION_SHOP_ITEM_6,
    RC_MARKET_POTION_SHOP_ITEM_7,
    RC_MARKET_POTION_SHOP_ITEM_8,
    RC_MARKET_BOMBCHU_SHOP_ITEM_1,
    RC_MARKET_BOMBCHU_SHOP_ITEM_2,
    RC_MARKET_BOMBCHU_SHOP_ITEM_3,
    RC_MARKET_BOMBCHU_SHOP_ITEM_4,
    RC_MARKET_BOMBCHU_SHOP_ITEM_5,
    RC_MARKET_BOMBCHU_SHOP_ITEM_6,
    RC_MARKET_BOMBCHU_SHOP_ITEM_7,
    RC_MARKET_BOMBCHU_SHOP_ITEM_8,
    RC_LLR_DEKU_SCRUB_GROTTO_LEFT,
    RC_LLR_DEKU_SCRUB_GROTTO_CENTER,
    RC_LLR_DEKU_SCRUB_GROTTO_RIGHT,
    RC_KAK_OPEN_GROTTO_CHEST,
    RC_KAK_REDEAD_GROTTO_CHEST,
    RC_KAK_GRANNYS_SHOP,
    RC_KAK_BAZAAR_ITEM_1,
    RC_KAK_BAZAAR_ITEM_2,
    RC_KAK_BAZAAR_ITEM_3,
    RC_KAK_BAZAAR_ITEM_4,
    RC_KAK_BAZAAR_ITEM_5,
    RC_KAK_BAZAAR_ITEM_6,
    RC_KAK_BAZAAR_ITEM_7,
    RC_KAK_BAZAAR_ITEM_8,
    RC_KAK_POTION_SHOP_ITEM_1,
    RC_KAK_POTION_SHOP_ITEM_2,
    RC_KAK_POTION_SHOP_ITEM_3,
    RC_KAK_POTION_SHOP_ITEM_4,
    RC_KAK_POTION_SHOP_ITEM_5,
    RC_KAK_POTION_SHOP_ITEM_6,
    RC_KAK_POTION_SHOP_ITEM_7,
    RC_KAK_POTION_SHOP_ITEM_8,
    RC_GRAVEYARD_SHIELD_GRAVE_CHEST,
    RC_GRAVEYARD_HEART_PIECE_GRAVE_CHEST,
    RC_GRAVEYARD_ROYAL_FAMILYS_TOMB_CHEST,
    RC_GRAVEYARD_HOOKSHOT_CHEST,
    RC_DMT_CHEST,
    RC_DMT_STORMS_GROTTO_CHEST,
    RC_GC_MEDIGORON,
    RC_GC_MAZE_LEFT_CHEST,
    RC_GC_MAZE_RIGHT_CHEST,
    RC_GC_MAZE_CENTER_CHEST,
    RC_GC_DEKU_SCRUB_GROTTO_LEFT,
    RC_GC_DEKU_SCRUB_GROTTO_CENTER,
    RC_GC_DEKU_SCRUB_GROTTO_RIGHT,
    RC_GC_SHOP_ITEM_1,
    RC_GC_SHOP_ITEM_2,
    RC_GC_SHOP_ITEM_3,
    RC_GC_SHOP_ITEM_4,
    RC_GC_SHOP_ITEM_5,
    RC_GC_SHOP_ITEM_6,
    RC_GC_SHOP_ITEM_7,
    RC_GC_SHOP_ITEM_8,
    RC_DMC_UPPER_GROTTO_CHEST,
    RC_DMC_DEKU_SCRUB,
    RC_DMC_DEKU_SCRUB_GROTTO_LEFT,
    RC_DMC_DEKU_SCRUB_GROTTO_CENTER,
    RC_DMC_DEKU_SCRUB_GROTTO_RIGHT,
    RC_ZR_MAGIC_BEAN_SALESMAN,
    RC_ZR_OPEN_GROTTO_CHEST,
    RC_ZR_DEKU_SCRUB_GROTTO_FRONT,
    RC_ZR_DEKU_SCRUB_GROTTO_REAR,
    RC_ZD_CHEST,
    RC_ZD_SHOP_ITEM_1,
    RC_ZD_SHOP_ITEM_2,
    RC_ZD_SHOP_ITEM_3,
    RC_ZD_SHOP_ITEM_4,
    RC_ZD_SHOP_ITEM_5,
    RC_ZD_SHOP_ITEM_6,
    RC_ZD_SHOP_ITEM_7,
    RC_ZD_SHOP_ITEM_8,
    RC_LH_DEKU_SCRUB_GROTTO_LEFT,
    RC_LH_DEKU_SCRUB_GROTTO_CENTER,
    RC_LH_DEKU_SCRUB_GROTTO_RIGHT,
    RC_GV_CHEST,
    RC_GV_DEKU_SCRUB_GROTTO_FRONT,
    RC_GV_DEKU_SCRUB_GROTTO_REAR,
    RC_GF_CHEST,
    RC_WASTELAND_BOMBCHU_SALESMAN,
    RC_WASTELAND_CHEST,
    RC_COLOSSUS_DEKU_SCRUB_GROTTO_FRONT,
    RC_COLOSSUS_DEKU_SCRUB_GROTTO_REAR,
    RC_DEKU_TREE_MAP_CHEST,
    RC_DEKU_TREE_SLINGSHOT_ROOM_SIDE_CHEST,
    RC_DEKU_TREE_SLINGSHOT_CHEST,
    RC_DEKU_TREE_COMPASS_CHEST,
    RC_DEKU_TREE_COMPASS_ROOM_SIDE_CHEST,
    RC_DEKU_TREE_BASEMENT_CHEST,
    RC_DEKU_TREE_MQ_MAP_CHEST,
    RC_DEKU_TREE_MQ_SLINGSHOT_CHEST,
    RC_DEKU_TREE_MQ_SLINGSHOT_ROOM_BACK_CHEST,
    RC_DEKU_TREE_MQ_COMPASS_CHEST,
    RC_DEKU_TREE_MQ_BASEMENT_CHEST,
    RC_DEKU_TREE_MQ_BEFORE_SPINNING_LOG_CHEST,
    RC_DEKU_TREE_MQ_AFTER_SPINNING_LOG_CHEST,
    RC_DEKU_TREE_MQ_DEKU_SCRUB,
    RC_DODONGOS_CAVERN_MAP_CHEST,
    RC_DODONGOS_CAVERN_COMPASS_CHEST,
    RC_DODONGOS_CAVERN_BOMB_FLOWER_PLATFORM_CHEST,
    RC_DODONGOS_CAVERN_BOMB_BAG_CHEST,
    RC_DODONGOS_CAVERN_END_OF_BRIDGE_CHEST,
    RC_DODONGOS_CAVERN_DEKU_SCRUB_SIDE_ROOM_NEAR_DODONGOS,
    RC_DODONGOS_CAVERN_DEKU_SCRUB_LOBBY,
    RC_DODONGOS_CAVERN_DEKU_SCRUB_NEAR_BOMB_BAG_LEFT,
    RC_DODONGOS_CAVERN_DEKU_SCRUB_NEAR_BOMB_BAG_RIGHT,
    RC_DODONGOS_CAVERN_MQ_MAP_CHEST,
    RC_DODONGOS_CAVERN_MQ_BOMB_BAG_CHEST,
    RC_DODONGOS_CAVERN_MQ_TORCH_PUZZLE_ROOM_CHEST,
    RC_DODONGOS_CAVERN_MQ_LARVAE_ROOM_CHEST,
    RC_DODONGOS_CAVERN_MQ_COMPASS_CHEST,
    RC_DODONGOS_CAVERN_MQ_UNDER_GRAVE_CHEST,
    RC_DODONGOS_CAVERN_MQ_DEKU_SCRUB_LOBBY_FRONT,
    RC_DODONGOS_CAVERN_MQ_DEKU_SCRUB_LOBBY_REAR,
    RC_DODONGOS_CAVERN_MQ_DEKU_SCRUB_SIDE_ROOM_NEAR_LOWER_LIZALFOS,
    RC_DODONGOS_CAVERN_MQ_DEKU_SCRUB_STAIRCASE,
    RC_DODONGOS_CAVERN_BOSS_ROOM_CHEST,
    RC_JABU_JABUS_BELLY_BOOMERANG_CHEST,
    RC_JABU_JABUS_BELLY_MAP_CHEST,
    RC_JABU_JABUS_BELLY_COMPASS_CHEST,
    RC_JABU_JABUS_BELLY_DEKU_SCRUB,
    RC_JABU_JABUS_BELLY_MQ_MAP_CHEST,
    RC_JABU_JABUS_BELLY_MQ_FIRST_ROOM_SIDE_CHEST,
    RC_JABU_JABUS_BELLY_MQ_SECOND_ROOM_LOWER_CHEST,
    RC_JABU_JABUS_BELLY_MQ_COMPASS_CHEST,
    RC_JABU_JABUS_BELLY_MQ_BASEMENT_NEAR_SWITCHES_CHEST,
    RC_JABU_JABUS_BELLY_MQ_BASEMENT_NEAR_VINES_CHEST,
    RC_JABU_JABUS_BELLY_MQ_BOOMERANG_ROOM_SMALL_CHEST,
    RC_JABU_JABUS_BELLY_MQ_BOOMERANG_CHEST,
    RC_JABU_JABUS_BELLY_MQ_FALLING_LIKE_LIKE_ROOM_CHEST,
    RC_JABU_JABUS_BELLY_MQ_SECOND_ROOM_UPPER_CHEST,
    RC_JABU_JABUS_BELLY_MQ_NEAR_BOSS_CHEST,
    RC_BOTTOM_OF_THE_WELL_FRONT_LEFT_FAKE_WALL_CHEST,
    RC_BOTTOM_OF_THE_WELL_FRONT_CENTER_BOMBABLE_CHEST,
    RC_BOTTOM_OF_THE_WELL_BACK_LEFT_BOMBABLE_CHEST,
    RC_BOTTOM_OF_THE_WELL_UNDERWATER_LEFT_CHEST,
    RC_BOTTOM_OF_THE_WELL_COMPASS_CHEST,
    RC_BOTTOM_OF_THE_WELL_CENTER_SKULLTULA_CHEST,
    RC_BOTTOM_OF_THE_WELL_RIGHT_BOTTOM_FAKE_WALL_CHEST,
    RC_BOTTOM_OF_THE_WELL_FIRE_KEESE_CHEST,
    RC_BOTTOM_OF_THE_WELL_LIKE_LIKE_CHEST,
    RC_BOTTOM_OF_THE_WELL_MAP_CHEST,
    RC_BOTTOM_OF_THE_WELL_UNDERWATER_FRONT_CHEST,
    RC_BOTTOM_OF_THE_WELL_INVISIBLE_CHEST,
    RC_BOTTOM_OF_THE_WELL_LENS_OF_TRUTH_CHEST,
    RC_BOTTOM_OF_THE_WELL_MQ_MAP_CHEST,
    RC_BOTTOM_OF_THE_WELL_MQ_COMPASS_CHEST,
    RC_BOTTOM_OF_THE_WELL_MQ_LENS_OF_TRUTH_CHEST,
    RC_FOREST_TEMPLE_FIRST_ROOM_CHEST,
    RC_FOREST_TEMPLE_FIRST_STALFOS_CHEST,
    RC_FOREST_TEMPLE_RAISED_ISLAND_COURTYARD_CHEST,
    RC_FOREST_TEMPLE_MAP_CHEST,
    RC_FOREST_TEMPLE_WELL_CHEST,
    RC_FOREST_TEMPLE_EYE_SWITCH_CHEST,
    RC_FOREST_TEMPLE_BOSS_KEY_CHEST,
    RC_FOREST_TEMPLE_FLOORMASTER_CHEST,
    RC_FOREST_TEMPLE_RED_POE_CHEST,
    RC_FOREST_TEMPLE_BOW_CHEST,
    RC_FOREST_TEMPLE_BLUE_POE_CHEST,
    RC_FOREST_TEMPLE_FALLING_CEILING_ROOM_CHEST,
    RC_FOREST_TEMPLE_BASEMENT_CHEST,
    RC_FOREST_TEMPLE_MQ_FIRST_ROOM_CHEST,
    RC_FOREST_TEMPLE_MQ_WOLFOS_CHEST,
    RC_FOREST_TEMPLE_MQ_WELL_CHEST,
    RC_FOREST_TEMPLE_MQ_RAISED_ISLAND_COURTYARD_LOWER_CHEST,
    RC_FOREST_TEMPLE_MQ_RAISED_ISLAND_COURTYARD_UPPER_CHEST,
    RC_FOREST_TEMPLE_MQ_BOSS_KEY_CHEST,
    RC_FOREST_TEMPLE_MQ_REDEAD_CHEST,
    RC_FOREST_TEMPLE_MQ_MAP_CHEST,
    RC_FOREST_TEMPLE_MQ_BOW_CHEST,
    RC_FOREST_TEMPLE_MQ_COMPASS_CHEST,
    RC_FOREST_TEMPLE_MQ_FALLING_CEILING_ROOM_CHEST,
    RC_FOREST_TEMPLE_MQ_BASEMENT_CHEST,
    RC_FIRE_TEMPLE_NEAR_BOSS_CHEST,
    RC_FIRE_TEMPLE_FLARE_DANCER_CHEST,
    RC_FIRE_TEMPLE_BOSS_KEY_CHEST,
    RC_FIRE_TEMPLE_BIG_LAVA_ROOM_LOWER_OPEN_DOOR_CHEST,
    RC_FIRE_TEMPLE_BIG_LAVA_ROOM_BLOCKED_DOOR_CHEST,
    RC_FIRE_TEMPLE_BOULDER_MAZE_LOWER_CHEST,
    RC_FIRE_TEMPLE_BOULDER_MAZE_SIDE_ROOM_CHEST,
    RC_FIRE_TEMPLE_MAP_CHEST,
    RC_FIRE_TEMPLE_BOULDER_MAZE_SHORTCUT_CHEST,
    RC_FIRE_TEMPLE_BOULDER_MAZE_UPPER_CHEST,
    RC_FIRE_TEMPLE_SCARECROW_CHEST,
    RC_FIRE_TEMPLE_COMPASS_CHEST,
    RC_FIRE_TEMPLE_MEGATON_HAMMER_CHEST,
    RC_FIRE_TEMPLE_HIGHEST_GORON_CHEST,
    RC_FIRE_TEMPLE_MQ_MAP_ROOM_SIDE_CHEST,
    RC_FIRE_TEMPLE_MQ_MEGATON_HAMMER_CHEST,
    RC_FIRE_TEMPLE_MQ_MAP_CHEST,
    RC_FIRE_TEMPLE_MQ_NEAR_BOSS_CHEST,
    RC_FIRE_TEMPLE_MQ_BIG_LAVA_ROOM_BLOCKED_DOOR_CHEST,
    RC_FIRE_TEMPLE_MQ_BOSS_KEY_CHEST,
    RC_FIRE_TEMPLE_MQ_LIZALFOS_MAZE_SIDE_ROOM_CHEST,
    RC_FIRE_TEMPLE_MQ_COMPASS_CHEST,
    RC_FIRE_TEMPLE_MQ_LIZALFOS_MAZE_UPPER_CHEST,
    RC_FIRE_TEMPLE_MQ_LIZALFOS_MAZE_LOWER_CHEST,
    RC_FIRE_TEMPLE_MQ_CHEST_ON_FIRE,
    RC_WATER_TEMPLE_COMPASS_CHEST,
    RC_WATER_TEMPLE_MAP_CHEST,
    RC_WATER_TEMPLE_CRACKED_WALL_CHEST,
    RC_WATER_TEMPLE_TORCHES_CHEST,
    RC_WATER_TEMPLE_BOSS_KEY_CHEST,
    RC_WATER_TEMPLE_CENTRAL_PILLAR_CHEST,
    RC_WATER_TEMPLE_CENTRAL_BOW_TARGET_CHEST,
    RC_WATER_TEMPLE_LONGSHOT_CHEST,
    RC_WATER_TEMPLE_RIVER_CHEST,
    RC_WATER_TEMPLE_DRAGON_CHEST,
    RC_WATER_TEMPLE_MQ_LONGSHOT_CHEST,
    RC_WATER_TEMPLE_MQ_MAP_CHEST,
    RC_WATER_TEMPLE_MQ_COMPASS_CHEST,
    RC_WATER_TEMPLE_MQ_CENTRAL_PILLAR_CHEST,
    RC_WATER_TEMPLE_MQ_BOSS_KEY_CHEST,
    RC_SHADOW_TEMPLE_MAP_CHEST,
    RC_SHADOW_TEMPLE_HOVER_BOOTS_CHEST,
    RC_SHADOW_TEMPLE_COMPASS_CHEST,
    RC_SHADOW_TEMPLE_EARLY_SILVER_RUPEE_CHEST,
    RC_SHADOW_TEMPLE_INVISIBLE_BLADES_VISIBLE_CHEST,
    RC_SHADOW_TEMPLE_INVISIBLE_BLADES_INVISIBLE_CHEST,
    RC_SHADOW_TEMPLE_FALLING_SPIKES_LOWER_CHEST,
    RC_SHADOW_TEMPLE_FALLING_SPIKES_UPPER_CHEST,
    RC_SHADOW_TEMPLE_FALLING_SPIKES_SWITCH_CHEST,
    RC_SHADOW_TEMPLE_INVISIBLE_SPIKES_CHEST,
    RC_SHADOW_TEMPLE_WIND_HINT_CHEST,
    RC_SHADOW_TEMPLE_AFTER_WIND_ENEMY_CHEST,
    RC_SHADOW_TEMPLE_AFTER_WIND_HIDDEN_CHEST,
    RC_SHADOW_TEMPLE_SPIKE_WALLS_LEFT_CHEST,
    RC_SHADOW_TEMPLE_BOSS_KEY_CHEST,
    RC_SHADOW_TEMPLE_INVISIBLE_FLOORMASTER_CHEST,
    RC_SHADOW_TEMPLE_MQ_EARLY_GIBDOS_CHEST,
    RC_SHADOW_TEMPLE_MQ_MAP_CHEST,
    RC_SHADOW_TEMPLE_MQ_NEAR_SHIP_INVISIBLE_CHEST,
    RC_SHADOW_TEMPLE_MQ_COMPASS_CHEST,
    RC_SHADOW_TEMPLE_MQ_HOVER_BOOTS_CHEST,
    RC_SHADOW_TEMPLE_MQ_INVISIBLE_BLADES_INVISIBLE_CHEST,
    RC_SHADOW_TEMPLE_MQ_INVISIBLE_BLADES_VISIBLE_CHEST,
    RC_SHADOW_TEMPLE_MQ_BEAMOS_SILVER_RUPEES_CHEST,
    RC_SHADOW_TEMPLE_MQ_FALLING_SPIKES_LOWER_CHEST,
    RC_SHADOW_TEMPLE_MQ_FALLING_SPIKES_UPPER_CHEST,
    RC_SHADOW_TEMPLE_MQ_FALLING_SPIKES_SWITCH_CHEST,
    RC_SHADOW_TEMPLE_MQ_INVISIBLE_SPIKES_CHEST,
    RC_SHADOW_TEMPLE_MQ_STALFOS_ROOM_CHEST,
    RC_SHADOW_TEMPLE_MQ_WIND_HINT_CHEST,
    RC_SHADOW_TEMPLE_MQ_AFTER_WIND_HIDDEN_CHEST,
    RC_SHADOW_TEMPLE_MQ_AFTER_WIND_ENEMY_CHEST,
    RC_SHADOW_TEMPLE_MQ_BOSS_KEY_CHEST,
    RC_SHADOW_TEMPLE_MQ_SPIKE_WALLS_LEFT_CHEST,
    RC_SHADOW_TEMPLE_MQ_BOMB_FLOWER_CHEST,
    RC_SPIRIT_TEMPLE_CHILD_BRIDGE_CHEST,
    RC_SPIRIT_TEMPLE_CHILD_EARLY_TORCHES_CHEST,
    RC_SPIRIT_TEMPLE_CHILD_CLIMB_NORTH_CHEST,
    RC_SPIRIT_TEMPLE_CHILD_CLIMB_EAST_CHEST,
    RC_SPIRIT_TEMPLE_MAP_CHEST,
    RC_SPIRIT_TEMPLE_SUN_BLOCK_ROOM_CHEST,
    RC_SPIRIT_TEMPLE_MQ_ENTRANCE_FRONT_LEFT_CHEST,
    RC_SPIRIT_TEMPLE_MQ_ENTRANCE_BACK_RIGHT_CHEST,
    RC_SPIRIT_TEMPLE_MQ_ENTRANCE_FRONT_RIGHT_CHEST,
    RC_SPIRIT_TEMPLE_MQ_ENTRANCE_BACK_LEFT_CHEST,
    RC_SPIRIT_TEMPLE_MQ_MAP_CHEST,
    RC_SPIRIT_TEMPLE_MQ_MAP_ROOM_ENEMY_CHEST,
    RC_SPIRIT_TEMPLE_MQ_CHILD_CLIMB_NORTH_CHEST,
    RC_SPIRIT_TEMPLE_MQ_CHILD_CLIMB_SOUTH_CHEST,
    RC_SPIRIT_TEMPLE_MQ_COMPASS_CHEST,
    RC_SPIRIT_TEMPLE_MQ_SILVER_BLOCK_HALLWAY_CHEST,
    RC_SPIRIT_TEMPLE_MQ_SUN_BLOCK_ROOM_CHEST,
    RC_SPIRIT_TEMPLE_SILVER_GAUNTLETS_CHEST,
    RC_SPIRIT_TEMPLE_COMPASS_CHEST,
    RC_SPIRIT_TEMPLE_EARLY_ADULT_RIGHT_CHEST,
    RC_SPIRIT_TEMPLE_FIRST_MIRROR_LEFT_CHEST,
    RC_SPIRIT_TEMPLE_FIRST_MIRROR_RIGHT_CHEST,
    RC_SPIRIT_TEMPLE_STATUE_ROOM_NORTHEAST_CHEST,
    RC_SPIRIT_TEMPLE_STATUE_ROOM_HAND_CHEST,
    RC_SPIRIT_TEMPLE_NEAR_FOUR_ARMOS_CHEST,
    RC_SPIRIT_TEMPLE_HALLWAY_RIGHT_INVISIBLE_CHEST,
    RC_SPIRIT_TEMPLE_HALLWAY_LEFT_INVISIBLE_CHEST,
    RC_SPIRIT_TEMPLE_MQ_CHILD_HAMMER_SWITCH_CHEST,
    RC_SPIRIT_TEMPLE_MQ_STATUE_ROOM_LULLABY_CHEST,
    RC_SPIRIT_TEMPLE_MQ_STATUE_ROOM_INVISIBLE_CHEST,
    RC_SPIRIT_TEMPLE_MQ_LEEVER_ROOM_CHEST,
    RC_SPIRIT_TEMPLE_MQ_SYMPHONY_ROOM_CHEST,
    RC_SPIRIT_TEMPLE_MQ_BEAMOS_ROOM_CHEST,
    RC_SPIRIT_TEMPLE_MQ_CHEST_SWITCH_CHEST,
    RC_SPIRIT_TEMPLE_MQ_BOSS_KEY_CHEST,
    RC_SPIRIT_TEMPLE_MIRROR_SHIELD_CHEST,
    RC_SPIRIT_TEMPLE_BOSS_KEY_CHEST,
    RC_SPIRIT_TEMPLE_TOPMOST_CHEST,
    RC_SPIRIT_TEMPLE_MQ_MIRROR_PUZZLE_INVISIBLE_CHEST,
    RC_ICE_CAVERN_MAP_CHEST,
    RC_ICE_CAVERN_COMPASS_CHEST,
    RC_ICE_CAVERN_IRON_BOOTS_CHEST,
    RC_ICE_CAVERN_MQ_MAP_CHEST,
    RC_ICE_CAVERN_MQ_COMPASS_CHEST,
    RC_ICE_CAVERN_MQ_IRON_BOOTS_CHEST,
    RC_GERUDO_TRAINING_GROUND_LOBBY_LEFT_CHEST,
    RC_GERUDO_TRAINING_GROUND_LOBBY_RIGHT_CHEST,
    RC_GERUDO_TRAINING_GROUND_STALFOS_CHEST,
    RC_GERUDO_TRAINING_GROUND_BEFORE_HEAVY_BLOCK_CHEST,
    RC_GERUDO_TRAINING_GROUND_HEAVY_BLOCK_FIRST_CHEST,
    RC_GERUDO_TRAINING_GROUND_HEAVY_BLOCK_SECOND_CHEST,
    RC_GERUDO_TRAINING_GROUND_HEAVY_BLOCK_THIRD_CHEST,
    RC_GERUDO_TRAINING_GROUND_HEAVY_BLOCK_FOURTH_CHEST,
    RC_GERUDO_TRAINING_GROUND_EYE_STATUE_CHEST,
    RC_GERUDO_TRAINING_GROUND_NEAR_SCARECROW_CHEST,
    RC_GERUDO_TRAINING_GROUND_HAMMER_ROOM_CLEAR_CHEST,
    RC_GERUDO_TRAINING_GROUND_HAMMER_ROOM_SWITCH_CHEST,
    RC_GERUDO_TRAINING_GROUND_MAZE_RIGHT_CENTRAL_CHEST,
    RC_GERUDO_TRAINING_GROUND_MAZE_RIGHT_SIDE_CHEST,
    RC_GERUDO_TRAINING_GROUND_UNDERWATER_SILVER_RUPEE_CHEST,
    RC_GERUDO_TRAINING_GROUND_BEAMOS_CHEST,
    RC_GERUDO_TRAINING_GROUND_HIDDEN_CEILING_CHEST,
    RC_GERUDO_TRAINING_GROUND_MAZE_PATH_FIRST_CHEST,
    RC_GERUDO_TRAINING_GROUND_MAZE_PATH_SECOND_CHEST,
    RC_GERUDO_TRAINING_GROUND_MAZE_PATH_THIRD_CHEST,
    RC_GERUDO_TRAINING_GROUND_MAZE_PATH_FINAL_CHEST,
    RC_GERUDO_TRAINING_GROUND_MQ_LOBBY_LEFT_CHEST,
    RC_GERUDO_TRAINING_GROUND_MQ_LOBBY_RIGHT_CHEST,
    RC_GERUDO_TRAINING_GROUND_MQ_FIRST_IRON_KNUCKLE_CHEST,
    RC_GERUDO_TRAINING_GROUND_MQ_BEFORE_HEAVY_BLOCK_CHEST,
    RC_GERUDO_TRAINING_GROUND_MQ_HEAVY_BLOCK_CHEST,
    RC_GERUDO_TRAINING_GROUND_MQ_EYE_STATUE_CHEST,
    RC_GERUDO_TRAINING_GROUND_MQ_ICE_ARROWS_CHEST,
    RC_GERUDO_TRAINING_GROUND_MQ_SECOND_IRON_KNUCKLE_CHEST,
    RC_GERUDO_TRAINING_GROUND_MQ_FLAME_CIRCLE_CHEST,
    RC_GERUDO_TRAINING_GROUND_MQ_MAZE_RIGHT_CENTRAL_CHEST,
    RC_GERUDO_TRAINING_GROUND_MQ_MAZE_RIGHT_SIDE_CHEST,
    RC_GERUDO_TRAINING_GROUND_MQ_UNDERWATER_SILVER_RUPEE_CHEST,
    RC_GERUDO_TRAINING_GROUND_MQ_DINOLFOS_CHEST,
    RC_GERUDO_TRAINING_GROUND_MQ_HIDDEN_CEILING_CHEST,
    RC_GERUDO_TRAINING_GROUND_MQ_MAZE_PATH_FIRST_CHEST,
    RC_GERUDO_TRAINING_GROUND_MQ_MAZE_PATH_THIRD_CHEST,
    RC_GERUDO_TRAINING_GROUND_MQ_MAZE_PATH_SECOND_CHEST,
    RC_GANONS_CASTLE_FOREST_TRIAL_CHEST,
    RC_GANONS_CASTLE_WATER_TRIAL_LEFT_CHEST,
    RC_GANONS_CASTLE_WATER_TRIAL_RIGHT_CHEST,
    RC_GANONS_CASTLE_SHADOW_TRIAL_FRONT_CHEST,
    RC_GANONS_CASTLE_SHADOW_TRIAL_GOLDEN_GAUNTLETS_CHEST,
    RC_GANONS_CASTLE_LIGHT_TRIAL_FIRST_LEFT_CHEST,
    RC_GANONS_CASTLE_LIGHT_TRIAL_SECOND_LEFT_CHEST,
    RC_GANONS_CASTLE_LIGHT_TRIAL_THIRD_LEFT_CHEST,
    RC_GANONS_CASTLE_LIGHT_TRIAL_FIRST_RIGHT_CHEST,
    RC_GANONS_CASTLE_LIGHT_TRIAL_SECOND_RIGHT_CHEST,
    RC_GANONS_CASTLE_LIGHT_TRIAL_THIRD_RIGHT_CHEST,
    RC_GANONS_CASTLE_LIGHT_TRIAL_INVISIBLE_ENEMIES_CHEST,
    RC_GANONS_CASTLE_LIGHT_TRIAL_LULLABY_CHEST,
    RC_GANONS_CASTLE_SPIRIT_TRIAL_CRYSTAL_SWITCH_CHEST,
    RC_GANONS_CASTLE_SPIRIT_TRIAL_INVISIBLE_CHEST,
    RC_GANONS_CASTLE_DEKU_SCRUB_LEFT,
    RC_GANONS_CASTLE_DEKU_SCRUB_CENTER_LEFT,
    RC_GANONS_CASTLE_DEKU_SCRUB_CENTER_RIGHT,
    RC_GANONS_CASTLE_DEKU_SCRUB_RIGHT,
    RC_GANONS_CASTLE_MQ_FOREST_TRIAL_EYE_SWITCH_CHEST,
    RC_GANONS_CASTLE_MQ_FOREST_TRIAL_FROZEN_EYE_SWITCH_CHEST,
    RC_GANONS_CASTLE_MQ_WATER_TRIAL_CHEST,
    RC_GANONS_CASTLE_MQ_SHADOW_TRIAL_BOMB_FLOWER_CHEST,
    RC_GANONS_CASTLE_MQ_SHADOW_TRIAL_EYE_SWITCH_CHEST,
    RC_GANONS_CASTLE_MQ_LIGHT_TRIAL_LULLABY_CHEST,
    RC_GANONS_CASTLE_MQ_SPIRIT_TRIAL_FIRST_CHEST,
    RC_GANONS_CASTLE_MQ_SPIRIT_TRIAL_INVISIBLE_CHEST,
    RC_GANONS_CASTLE_MQ_SPIRIT_TRIAL_SUN_FRONT_LEFT_CHEST,
    RC_GANONS_CASTLE_MQ_SPIRIT_TRIAL_SUN_BACK_LEFT_CHEST,
    RC_GANONS_CASTLE_MQ_SPIRIT_TRIAL_SUN_BACK_RIGHT_CHEST,
    RC_GANONS_CASTLE_MQ_SPIRIT_TRIAL_GOLDEN_GAUNTLETS_CHEST,
    RC_GANONS_CASTLE_MQ_DEKU_SCRUB_LEFT,
    RC_GANONS_CASTLE_MQ_DEKU_SCRUB_CENTER_LEFT,
    RC_GANONS_CASTLE_MQ_DEKU_SCRUB_CENTER,
    RC_GANONS_CASTLE_MQ_DEKU_SCRUB_CENTER_RIGHT,
    RC_GANONS_CASTLE_MQ_DEKU_SCRUB_RIGHT,
    RC_GANONS_TOWER_BOSS_KEY_CHEST,
};

/** Is `rc` one of kOoTHostTracedRows? */
bool OoTHostRowTraced(RandomizerCheck rc) {
    static const std::vector<bool> sTraced = [] {
        std::vector<bool> traced((size_t)RC_MAX, false);
        for (RandomizerCheck row : kOoTHostTracedRows) {
            traced[(size_t)row] = true;
        }
        return traced;
    }();
    return rc >= 0 && rc < RC_MAX && sTraced[(size_t)rc];
}

/**
 * The reason of the row `loc` describes for check `rc`. Pure: the row's type,
 * actor and scene, and the by-name exceptions; no context, no option. A chest
 * (ACTOR_EN_BOX) of a chest-holding type is accepted except in a shop scene
 * (Location::IsShop) and in the chest-game room, whose reward alone is traced.
 * The shape alone: OoTHostReasonClassify also asks kOoTHostTracedRows, but not
 * for a world pickup (#1600 step 7, Flip W): `world`, when given, is set for
 * the shapes that answer OK as a world pickup, and only for those.
 */
OoTHostReason OoTHostReasonOfShape(RandomizerCheck rc, const Rando::Location& loc, bool* world = nullptr) {
    if (world != nullptr) {
        *world = false;
    }
    // The world pickups' answer (#1600 step 7): OK, and marked so the traced-row
    // list is not asked.
    const auto worldPickup = [world]() {
        if (world != nullptr) {
            *world = true;
        }
        return OOT_HOST_OK;
    };
    if (OoT_SongCheckIndex(rc) >= 0) {
        return OOT_HOST_SONG;
    }
    switch (rc) {
        case RC_LINKS_POCKET:
        case RC_HC_ZELDAS_LETTER:
        case RC_HC_MALON_EGG:
        case RC_TOT_MASTER_SWORD:
            return OOT_HOST_DENY_CREATION_GIVE; // Randomizer_InitSaveFile's StartingItemGive rows (see the reason)
        case RC_GANON:
        case RC_TRIFORCE_COMPLETED:
            return OOT_HOST_DENY_NO_FLAG; // the end of the game, the triforce hunt's goal
        case RC_LH_HYRULE_LOACH:
            return OOT_HOST_DENY_POND_FISH; // a STANDARD row, but the pond's
        case RC_GRAVEYARD_DAMPE_GRAVEDIGGING_TOUR:
            // A STANDARD row on ACTOR_EN_ITEM00, but a paid minigame: denied with the
            // other paid minigames until step 8 (Flip N) prices and names it.
            return OOT_HOST_DENY_NAMED_BEFORE_GIVE;
        default:
            break;
    }
    const ActorID actor = loc.GetActorID();
    switch (loc.GetRCType()) {
        case RCTYPE_SHOP:
            // A plain shop shelf (#800 pass 1).
            return actor == ACTOR_EN_GIRLA ? OOT_HOST_OK : OOT_HOST_DENY_UNCLASSIFIED;
        case RCTYPE_SCRUB:
            // A Business Scrub (#800 pass 2).
            return actor == ACTOR_EN_DNS ? OOT_HOST_OK : OOT_HOST_DENY_UNCLASSIFIED;
        case RCTYPE_MERCHANT:
            // Named one by one: a merchant whose sale was traced (#800 pass 2).
            return rc == RC_ZR_MAGIC_BEAN_SALESMAN || rc == RC_GC_MEDIGORON || rc == RC_KAK_GRANNYS_SHOP ||
                           rc == RC_WASTELAND_BOMBCHU_SALESMAN
                       ? OOT_HOST_OK
                       : OOT_HOST_DENY_UNCLASSIFIED;
        case RCTYPE_CHEST_GAME:
            return OOT_HOST_DENY_CHEST_GAME;
        case RCTYPE_SILVER:
            return OOT_HOST_DENY_SILVER_RUPEE;
        case RCTYPE_GOSSIP_STONE:
        case RCTYPE_STATIC_HINT:
            return OOT_HOST_DENY_NO_FLAG;
        case RCTYPE_DUNGEON_REWARD:
            return OOT_HOST_DENY_REWARD;
        case RCTYPE_FISH:
            return loc.GetScene() == SCENE_FISHING_POND ? OOT_HOST_DENY_POND_FISH : worldPickup();
        case RCTYPE_LINKS_POCKET:
            return OOT_HOST_DENY_CREATION_GIVE;
        case RCTYPE_ADULT_TRADE:
        case RCTYPE_FROG_SONG:
        case RCTYPE_OCARINA:
            return OOT_HOST_DENY_NAMED_BEFORE_GIVE;
        case RCTYPE_SKULL_TOKEN:
        case RCTYPE_COW:
        case RCTYPE_GF_KEY:
        case RCTYPE_POT:
        case RCTYPE_CRATE:
        case RCTYPE_NLCRATE:
        case RCTYPE_SMALL_CRATE:
        case RCTYPE_TREE:
        case RCTYPE_NLTREE:
        case RCTYPE_BUSH:
        case RCTYPE_BEEHIVE:
        case RCTYPE_FREESTANDING:
        case RCTYPE_FOUNTAIN_FAIRY:
        case RCTYPE_STONE_FAIRY:
        case RCTYPE_BEAN_FAIRY:
        case RCTYPE_SONG_FAIRY:
        case RCTYPE_GRASS:
        case RCTYPE_BUTTERFLY_FAIRY:
        case RCTYPE_WONDER_ITEM:
        case RCTYPE_ICICLE:
        case RCTYPE_RED_ICE:
        case RCTYPE_ROCK:
        case RCTYPE_BOULDER:
            return worldPickup();
        case RCTYPE_STANDARD:
        case RCTYPE_MAP:
        case RCTYPE_COMPASS:
        case RCTYPE_SMALL_KEY:
        case RCTYPE_BOSS_KEY:
        case RCTYPE_GANON_BOSS_KEY:
        case RCTYPE_BOSS_HEART_OR_OTHER_REWARD:
            if (actor == ACTOR_EN_BOX) {
                if (loc.IsShop()) {
                    return OOT_HOST_DENY_UNCLASSIFIED; // a chest in a shop scene: none today
                }
                // THE CHEST-GAME ROOM ADMITS ITS REWARD ONLY (see the predicate's comment).
                return loc.GetScene() == SCENE_TREASURE_BOX_SHOP && rc != RC_MARKET_TREASURE_CHEST_GAME_REWARD
                           ? OOT_HOST_DENY_CHEST_GAME
                           : OOT_HOST_OK;
            }
            if (actor == ACTOR_EN_ITEM00 || actor == ACTOR_ITEM_B_HEART) {
                return worldPickup(); // a collectible key, heart piece or boss heart
            }
            if (loc.GetRCType() == RCTYPE_STANDARD &&
                (actor == ACTOR_ID_MAX || actor == ACTOR_BG_DY_YOSEIZO || actor == ACTOR_EN_FR)) {
                return OOT_HOST_DENY_NAMED_BEFORE_GIVE; // an NPC, a great fairy, the frogs
            }
            return OOT_HOST_DENY_UNCLASSIFIED;
        default:
            return OOT_HOST_DENY_UNCLASSIFIED; // a type nobody named, a new upstream type
    }
}

/**
 * The reason of the row `loc` describes for check `rc`: its shape's reason, but
 * an accepted shape on a row nobody traced (not in kOoTHostTracedRows, a new
 * upstream row) is OOT_HOST_DENY_UNCLASSIFIED. A world pickup (#1600 step 7) is
 * not listed there: a new upstream world row opens with its type, and
 * OoTHostReasons' per-type counts and accepted-id digest turn red on it.
 */
OoTHostReason OoTHostReasonClassify(RandomizerCheck rc, const Rando::Location& loc) {
    bool world = false;
    const OoTHostReason reason = OoTHostReasonOfShape(rc, loc, &world);
    return reason == OOT_HOST_OK && !world && !OoTHostRowTraced(rc) ? OOT_HOST_DENY_UNCLASSIFIED : reason;
}

/** The table, built once the location table is filled; nullptr before that. */
const OoTHostReason* OoTHostReasonTable() {
    static std::atomic<const OoTHostReason*> sTable{ nullptr };
    const OoTHostReason* table = sTable.load(std::memory_order_acquire);
    if (table != nullptr) {
        return table;
    }
    // Not built yet. A ROM-free process may ask before the location table is
    // filled; then nothing is cached and the caller classifies the row itself.
    if (Rando::StaticData::GetLocation(RC_LINKS_POCKET)->GetRandomizerCheck() != RC_LINKS_POCKET) {
        return nullptr;
    }
    OoTHostReason* built = new OoTHostReason[(size_t)RC_MAX];
    for (int i = 0; i < (int)RC_MAX; ++i) {
        const RandomizerCheck rc = (RandomizerCheck)i;
        built[i] = OoTComboLogicIsRealCheck(rc) ? OoTHostReasonClassify(rc, *Rando::StaticData::GetLocation(rc))
                                                : OOT_HOST_DENY_UNKNOWN_ROW;
    }
    const OoTHostReason* expected = nullptr;
    if (!sTable.compare_exchange_strong(expected, built, std::memory_order_acq_rel)) {
        delete[] built; // another thread published the same table first
        return expected;
    }
    return built;
}

/** The reason of check `rc` (any id; DENY_UNKNOWN_ROW outside the table). */
OoTHostReason OoTHostReasonOf(RandomizerCheck rc) {
    if (!OoTComboLogicIsRealCheck(rc)) {
        return OOT_HOST_DENY_UNKNOWN_ROW;
    }
    const OoTHostReason* table = OoTHostReasonTable();
    return table != nullptr ? table[rc] : OoTHostReasonClassify(rc, *Rando::StaticData::GetLocation(rc));
}

/** Is check `rc` a world pickup that hosts (#1600 step 7)? Static, as the
 *  reason table is; read by the golden digests' world-pickup crossing count. */
bool OoTHostIsWorldPickup(RandomizerCheck rc) {
    if (!OoTComboLogicIsRealCheck(rc) || OoTHostReasonOf(rc) != OOT_HOST_OK) {
        return false;
    }
    bool world = false;
    OoTHostReasonOfShape(rc, *Rando::StaticData::GetLocation(rc), &world);
    return world;
}

/**
 * May an MM-origin item be placed on this OoT host (combo_logic.h ABI 5)?
 *
 * ACCEPTED UNLESS A REASON DENIES IT (#1600 step 6). Every row of the static
 * location table carries one OoTHostReason (above), computed once; the song
 * checks are answered live below. The classes the table accepts are where OoT's
 * give path can deliver a foreign item: the RC-queue drain (hook_handlers.cpp),
 * which consults the placement table (and, behind it, the crossing store) before
 * OoT's own give. These host classes go through that drain:
 *
 *  - OoT's TREASURE CHESTS: an `ACTOR_EN_BOX` row that is not a scrub, merchant
 *    or chest-game slot (the static half of the retired reverse pass's
 *    OoT_Foreign_IsEligibleHostImpl);
 *  - OoT's PLAIN SHOP SHELVES (#800 pass 1): an `RCTYPE_SHOP` row drawn by
 *    `ACTOR_EN_GIRLA`. Buying one runs EnGirlA_ItemGive_Randomizer, which
 *    charges the shelf's own price and sets the shelf's RandomizerInf flag; the
 *    flag handler queues the check and the drain's foreign branch records the
 *    crossing before OoT's own give (z_en_girla.c, hook_handlers.cpp). The
 *    shelf draws the MM model and the textbox names the MM item (#800).
 *  - OoT's BUSINESS SCRUBS (#800 pass 2): an `RCTYPE_SCRUB` row drawn by
 *    `ACTOR_EN_DNS`. The sale runs EnDns_RandomizerPurchase (hook_handlers.cpp),
 *    which charges the scrub's own price and sets its RandomizerInf flag; the
 *    scrub's native give is already suppressed under rando
 *    (VB_GIVE_ITEM_FROM_BUSINESS_SCRUB), so the flag handler queues the check
 *    and the drain's foreign branch records the crossing, exactly as for a
 *    shelf. The scrub draws no item of its own; its sale textbox names the MM
 *    item (MerchantMessages.cpp).
 *  - OoT's MERCHANTS (#800 pass 2): the four `RCTYPE_MERCHANT` rows, the bean
 *    salesman, Medigoron, Granny's Shop and the carpet salesman. Each sale is a
 *    vanilla-behavior hook (VB_GIVE_ITEM_FROM_MAGIC_BEAN_SALESMAN,
 *    VB_GIVE_ITEM_FROM_MEDIGORON, VB_GRANNY_TAKE_MONEY + VB_GIVE_ITEM_FROM_GRANNYS_SHOP,
 *    VB_GIVE_ITEM_FROM_CARPET_SALESMAN, hook_handlers.cpp) that charges the
 *    merchant's own price, suppresses the native give and sets the merchant's
 *    RandomizerInf flag; the flag handler queues the check and the drain's
 *    foreign branch records the crossing, exactly as for a shelf. A merchant
 *    draws no item; its offer names the MM item (MerchantMessages.cpp). Named
 *    one by one: a merchant row nobody traced is refused.
 *  - The TREASURE CHEST GAME'S REWARD (#800 pass 2): the final chest of the
 *    chest-game room, RC_MARKET_TREASURE_CHEST_GAME_REWARD, delivered as a
 *    chest is (see the room's comment below); the Lens of Truth display above
 *    it draws the MM model (ItemEtcetera_DrawRandomizedItem, hook_handlers.cpp).
 *  - OoT's WORLD PICKUPS (#1600 step 7, Flip W): pots, grass, crates, trees,
 *    bushes, rocks, boulders, hives, icicles, red ice, wonder items, freestanding
 *    items, fairies, cows, skull tokens, Gerudo Fortress keys, collectible keys,
 *    heart pieces and boss hearts, and the overworld fish. Each sets its
 *    check's collection flag when picked up (step 5 proved every arming site,
 *    OoTHostContractSweep), the flag handler queues the check, and the drain's
 *    foreign branch records the crossing; a spent host does not respawn its
 *    item. Each is a location only under its own shuffle option, so an
 *    unshuffled one is never offered. Dampé's paid tour is a world shape but a
 *    paid minigame, denied by name until step 8.
 *
 * The chest game's other rows (RCTYPE_CHEST_GAME: the ten room chests and the
 * shopkeeper's paid item) stay refused: their give paths are untraced for a
 * crossing, so they hold only Ocarina of Time items (#1364, #1530; see below).
 * The fill-side half of the old predicate ("the fill put junk here") is the old
 * overlay pass's and does not apply: the coordinator only ever offers EMPTY hosts,
 * and this engine's `place` puts the junk cover there itself. A shelf is empty
 * only when shopsanity replaced its vanilla stock (fill.cpp): with shopsanity off
 * every shelf keeps its RG_BUY_* item and is never offered. A scrub is a location at all only under scrub
 * shuffle (Context::GenerateLocationPool): all 46 under "All", the three
 * upgrade scrubs under "One-Time Only", none when it is off (the default). A
 * merchant is always a location, but with merchant shuffle off (the default)
 * the item pool places its vanilla item there before the fill (item_pool.cpp),
 * so it is never offered; "Bean Merchant Only" empties the bean salesman, "All
 * But Beans" the other three, "All" all four.
 *
 *  - OoT's TWELVE SONG CHECKS (#1542; OoTMM's `songLocations`): every song row is
 *    RCTYPE_SONG_LOCATION with ACTOR_ID_MAX (ShuffleSongs.cpp), and its reason is
 *    OOT_HOST_SONG: the song branch answers through
 *    Combo_SongCheckAcceptsForeign, armed since #1542 S3 exactly under the frozen
 *    Shuffle Songs: Song Locations. Traced to the same drain as a shelf: under rando each
 *    song's vanilla give and cutscene are suppressed (VB_GIVE_ITEM_SONG and the
 *    VB_PLAY_*_CS rows, timesaver_hook_handlers.cpp), and the check's collection
 *    flag is set by its actor or hook (Saria, Sheik in the Forest, the Crater,
 *    the Ice Cavern and the Temple, Malon, the Windmill, the Royal Tomb, Impa) or
 *    by a transition trigger (the Song of Time's entrance cutscene row in
 *    OoT_Cutscene_HandleEntranceTriggers, Requiem's and Nocturne's conditional
 *    triggers, z_demo.c and the timesaver's twins); the flag handler queues the
 *    check and the drain's foreign branch records the crossing before any local
 *    give. Each scene's progression reads the check's collection flag or the
 *    song's own learned flag, never the song in the inventory: the randomizer
 *    already places OoT's non-song items on all twelve. IMPA is refused while the frozen
 *    RSK_SKIP_CHILD_ZELDA is on, or (#1404, SoH #6938) the frozen Start with
 *    Zelda's Letter is on with Shuffle Zelda's Letter off: then
 *    Randomizer_InitSaveFile gives the check at creation through StartingItemGive
 *    (savefile.cpp), which has no crossing branch, and the MM item would be lost.
 *
 * A HOST GETS WHAT A NATIVE RECEIVE DOES. What OoT does because a check gave
 * its item, whatever the item, runs for a foreign host too
 * (RandomizerOnCheckReceived, hook_handlers.cpp, #1602): the Silver Gauntlets
 * chest marks Nabooru captured, or arms the Colossus transition, either way.
 * A side effect that only a native receive can run keeps its check refused.
 * The POND FISH (fishsanity) are refused (OOT_HOST_DENY_POND_FISH), and stay so
 * for two reasons: several fish of the pond share one check, and the pond
 * advances (Fishsanity::AdvancePond, fishsanity.cpp's OnItemReceive hook) only
 * on a native receive, which a Majora's Mask item never is.
 *
 * A pure function of the static location table (through the reason table) and
 * of settings frozen at file creation (the song branch reads OoT's frozen Shuffle Songs and Skip Child
 * Zelda): legal outside a round, no RNG, never session history.
 */
int OoT_ComboLogic_HostAcceptsForeign(void* self, uint16_t hostCheck) {
    (void)self;
    const RandomizerCheck rc = (RandomizerCheck)hostCheck;
    if (!OoTComboLogicIsRealCheck(rc)) {
        return 0;
    }
    // #1542 S0: the song checks, before every other class (see above).
    const int song = OoT_SongCheckIndex(rc);
    if (song >= 0) {
        const auto songCtx = Rando::Context::GetInstance();
        if (songCtx == nullptr) {
            return 0;
        }
        // Child Zelda is skipped (Impa given at creation) under the legacy key or an
        // unshuffled starting letter: the same test as Randomizer_InitSaveFile's.
        return Combo_SongCheckAcceptsForeign(song, OoT_Combo_FrozenShuffleSongs(),
                                             songCtx->GetOption(RSK_SKIP_CHILD_ZELDA).Get() != 0 ||
                                                 (songCtx->GetOption(RSK_STARTING_ZELDAS_LETTER).Get() != 0 &&
                                                  songCtx->GetOption(RSK_SHUFFLE_ZELDAS_LETTER).Get() == 0))
                   ? 1
                   : 0;
    }
    // Every other row: accepted unless its static reason denies it (OoTHostReason,
    // built once from the row's type, actor and scene).
    // THE CHEST-GAME ROOM ADMITS ITS REWARD ONLY (#800 pass 2; the room was
    // refused whole since PR #743's review, found by the category sweep below).
    // The reward, RC_MARKET_TREASURE_CHEST_GAME_REWARD (RCTYPE_STANDARD on an
    // ACTOR_EN_BOX), is delivered as any chest is: its opening suppresses the
    // native give (VB_GIVE_ITEM_FROM_CHEST) and EnChanger_SetHeartPieceFlag
    // (z_en_changer.c) sets ITEMGETINF_1B, the reward's collection flag, which
    // the flag handler queues for the RC-queue drain's foreign branch. The two
    // reasons the room was refused do not reach it:
    //  - the room's per-play reset clears only its chests' scene flags and its
    //    key count (EnTakaraMan_Init, behind VB_TAKARA_MAN_RESET_CHESTS_AND_KEYS,
    //    which ShuffleTreasureChestGame.cpp suppresses under the shuffle), never
    //    ITEMGETINF_1B, and once that flag is set EnChanger spawns the final
    //    chest (0x4EAA) and the display above it (0x0A0B) with params
    //    Randomizer::GetCheckObjectFromActor resolves to no check, so a later
    //    play never gives the reward again;
    //  - the ACTOR_ITEM_ETCETERA "prize" GetCheckObjectFromActor also resolves to
    //    the reward is the Lens of Truth display above the final chest, not a
    //    give path: ItemEtcetera_Init gives it func_80B85B28, which only kills it
    //    once the chest is open, and under rando it draws the item the check
    //    holds, now the MM model (ItemEtcetera_DrawRandomizedItem).
    // The room's other rows, RCTYPE_CHEST_GAME (the ten room chests and, from SoH
    // 6706b49d1, the shopkeeper's paid item), stay refused as
    // OOT_HOST_DENY_CHEST_GAME (#1364, #1530; the old reason, a per-play reset of
    // their flags, is gone: Shuffle Chest Minigame keeps them). A room chest sets
    // a RandomizerInf flag instead of its treasure flag (VB_CHEST_SET_TREASURE_FLAG,
    // ShuffleTreasureChestGame.cpp) and drains once (OoTHostContractSweep, leg B);
    // the shopkeeper's ACTOR_EN_TAKARA_MAN give marks his check collected before
    // his flag is set, so the drain never sees it (the same row, exception 3).
    // Refused, they hold only Ocarina of Time items. A row the room gains upstream
    // is refused until someone traces it.
    return OoTHostReasonOf(rc) == OOT_HOST_OK ? 1 : 0;
}

// ============================================================================
// Registration
// ============================================================================
//
// File-scope initializer, so the engine is published before main() and before
// any test or gameplay code can ask for it. This TU lives in soh_rando, which
// links WHOLE_ARCHIVE (games/oot/CMakeLists.txt), so the initializer is never
// dropped as unreferenced — the same property the foreign pool's registrar
// relies on, and the reason this file sits in this directory.
//
// snapshot/restore are BOTH NULL: OoT's queries are pure once detached.

/**
 * `withholdHost` (combo_logic.h ABI 6): for the rest of this round, `hostCheck`
 * yields nothing. Recorded here and applied by `expand`, which lifts the host's
 * item out around each search (see there). Only inside a round; an id that is
 * not a real OoT check is ignored with a log line, never applied to a
 * neighbouring row.
 */
void OoT_ComboLogic_WithholdHost(void* self, uint16_t hostCheck) {
    (void)self;
    if (!sInQuery) {
        return;
    }
    const RandomizerCheck rc = (RandomizerCheck)hostCheck;
    if (!OoTComboLogicIsRealCheck(rc)) {
        fprintf(stderr, "[OoT/ComboLogic] withholdHost ignored: %u is not a real OoT check\n", (unsigned)hostCheck);
        return;
    }
    if (std::find(sWithheld.begin(), sWithheld.end(), rc) == sWithheld.end()) {
        sWithheld.push_back(rc);
    }
}

// ============================================================================
// THE ALL LOCATIONS RUNG (combo_logic.h ABI 8, `allLocations`)
// ============================================================================
//
// OoT's locations are `ctx->allLocations`: the list SoH's own ValidateEntrances
// walks for "All Locations Reachable", built per fill attempt by
// Context::GenerateLocationPool from the settings (shuffled pots, grass, crates
// and the rest join it as their shuffles are on). Wider than this engine's hosts:
// a shop slot holding its vanilla stock, a song location holding a song, a
// user-excluded location holding junk are all locations and must all be reached.
//
// THE CURATED EXCLUSIONS, OoT's half of OoTMM's removeLocations (transform.ts
// ~1368-1580): a location listed here, while its condition holds for this
// world's settings, is left out of `allLocations`, so the All Locations
// pre-flight does not demand it. It is still a host and still never a candidate
// under a proving rung (a candidate must be reached), so it only ever receives
// OoT's own filler from the remainder pass: OoTMM's "junk those locations". Only
// the All Locations rung reads this list, and that is the DEFAULT rung since #1367
// R5, so an entry moves every default world that meets its condition (a golden
// re-pin and an RSBS_GENERATOR_VERSION bump).
//
// EVERY ENTRY CARRIES ITS REASON. The list starts EMPTY on purpose: no entry is
// added on a guess. The audit is combo-logic-measure's ALL LOCATIONS leg, which
// runs the pre-flight over the profile's real pools and prints every location it
// cannot reach by name; an entry belongs here only when that print names a
// location whose unreachability is a fact of the settings (and the reason says
// which). #1367 R5 ran the PRODUCTION pre-flight over thirteen profiles (the seven
// golden profiles that fill; plentiful, armed and maximal; the beat-oot, beat-mm
// and beat-either goals): it reached every OoT location in every one, so this list
// stays empty. The three it missed before (the 300-rupee Market and Kakariko
// Potion Shop and Zora shop items: the Giant's Wallet) were the shared wallet
// counted in one game only, fixed by THE SHARED-QUANTITY CREDIT (combo_logic.h),
// not a fact of the settings.
struct OoTCuratedExclusion {
    RandomizerCheck check;
    bool (*applies)();  // over this world's settings (ctx options); nullptr = always
    const char* reason; // why no seed can reach it under those settings
};

const std::vector<OoTCuratedExclusion>& OoTCuratedExclusions() {
    static const std::vector<OoTCuratedExclusion> kList = {};
    return kList;
}

bool OoTComboLogicCuratedUnreachable(RandomizerCheck rc) {
    for (const OoTCuratedExclusion& entry : OoTCuratedExclusions()) {
        if (entry.check == rc && (entry.applies == nullptr || entry.applies())) {
            return true;
        }
    }
    return false;
}

/**
 * `allLocations` (ABI 8): `ctx->allLocations` restricted to real rows, minus the
 * curated exclusions, in ASCENDING `RC_*` order (a function of the location table
 * and the settings alone, the order contract). Legal OUTSIDE a round: it reads the
 * pool and the settings, never `sInQuery`, the simulated inventory or the reached
 * marks. `checkReached` answers for every id it lists (`IsAddedToPool`, which the
 * round's ReachabilitySearch sets for every location of the graph it reaches).
 */
int OoT_ComboLogic_AllLocations(void* self, uint16_t* out, int cap) {
    (void)self;
    if (!OoTComboLogicReady()) {
        return 0;
    }
    const std::vector<bool>& owned = OoTComboLogicOwnedHosts();
    int total = 0;
    for (int i = 1; i < kOoTCheckIdSpace; ++i) {
        const RandomizerCheck rc = (RandomizerCheck)i;
        if (!owned[(size_t)i] || !OoTComboLogicIsRealCheck(rc) || OoTComboLogicCuratedUnreachable(rc)) {
            continue;
        }
        if (out != nullptr && total < cap) {
            out[total] = (uint16_t)rc;
        }
        ++total;
    }
    return total;
}

/**
 * `travelFacts` (ABI 10): OoTComboTravelFactsOf over the round's singleton, which
 * after `expand` holds the round's whole inventory (`goalReached` relies on the
 * same), gated on RR_ROOT's child-day access from that same search. 0 outside a
 * round.
 */
uint32_t OoT_ComboLogic_TravelFacts(void* self) {
    (void)self;
    if (!sInQuery || !OoTComboLogicReady()) {
        return 0u;
    }
    Region* root = RegionTable(RR_ROOT);
    return OoTComboTravelFactsOf(*OoTComboLogicSingleton(), root != nullptr && root->childDay);
}

/** `acceptTravelFacts` (ABI 10): MM's warp-song facts for the rest of the round;
 *  the next `expand`'s search reads them through the six root exits. */
void OoT_ComboLogic_AcceptTravelFacts(void* self, uint32_t facts) {
    (void)self;
    if (!sInQuery) {
        return;
    }
    sOoTTravelAccepted |= facts & RSBS_COMBO_TRAVEL_INTO_OOT;
}

// #1530: OoT's local confinement group (bit 0 in the per-engine 0x00FFFFFF space,
// combo_logic.h ABI 9; #1531). Chest-game keys/keyring (#1364) and silver rupee
// items/pouches (#1363) have no restricted OoT pass before the seam, so they enter
// the single bag as local-group rows (combo_single_bag.c marks any local-group row
// RSBS_COMBO_BAG_HOME_ONLY) and the coordinator places them only on OoT hosts.
// Answered only while at least one of the two options is on, so default worlds
// leave hostGroups at 0 on every non-song check.
constexpr uint32_t kOoTComboLogicHomeOnlyGroup = 0x00000001u;

bool OoTComboLogicChestGameConfined() {
    const auto ctx = Rando::Context::GetInstance();
    return ctx != nullptr && ctx->GetOption(RSK_SHUFFLE_CHEST_MINIGAME).IsNot(RO_GENERIC_OFF);
}

bool OoTComboLogicSilverConfined() {
    const auto ctx = Rando::Context::GetInstance();
    return ctx != nullptr && ctx->GetOption(RSK_SHUFFLE_SILVER).IsNot(RO_SHUFFLE_SILVER_OFF);
}

bool OoTComboLogicHomeGroupArmed() {
    return OoTComboLogicChestGameConfined() || OoTComboLogicSilverConfined();
}

/**
 * `hostGroups` (combo_logic.h ABI 9, #1542 S2, #1530):
 *  - Under the shared song pool (OoT_ComboLogic_SongPoolUnion), each of OoT's twelve
 *    song checks answers ONLY the combo-wide song group (RSBS_COMBO_GROUP_SONG_LOCATIONS):
 *    a host never answers a local bit and a wide bit together (combo_logic.h), and
 *    song checks stay exclusive to songs.
 *  - Otherwise, when Shuffle Chest Minigame or Shuffle Silver Rupees is on (#1530),
 *    every remaining real OoT check answers kOoTComboLogicHomeOnlyGroup so OoT's
 *    home-only chest-game keys and silver rupee items stay on OoT hosts.
 *  - With both options off, every non-song host answers 0u (identical to main).
 * A pure function of the static table and the frozen settings; no RNG.
 */
uint32_t OoT_ComboLogic_HostGroups(void* self, uint16_t hostCheck) {
    (void)self;
    const RandomizerCheck rc = (RandomizerCheck)hostCheck;
    if (!OoTComboLogicIsRealCheck(rc)) {
        return 0u;
    }
    if (OoT_SongCheckIndex(rc) >= 0 && OoT_ComboLogic_SongPoolUnion()) {
        return RSBS_COMBO_GROUP_SONG_LOCATIONS;
    }
    return OoTComboLogicHomeGroupArmed() ? kOoTComboLogicHomeOnlyGroup : 0u;
}

/** `wideGroups` (combo_logic.h ABI 11): the song group exactly while the shared
 *  song pool is armed. */
uint32_t OoT_ComboLogic_WideGroups(void* self) {
    (void)self;
    return OoT_ComboLogic_SongPoolUnion() ? RSBS_COMBO_GROUP_SONG_LOCATIONS : 0u;
}

const ComboLogicEngine kOoTComboLogicEngine = {
    /* abiVersion        */ RSBS_COMBO_LOGIC_ENGINE_ABI,
    /* self              */ nullptr,
    /* beginQuery        */ OoT_ComboLogic_BeginQuery,
    /* assumeOwnItem     */ OoT_ComboLogic_AssumeOwnItem,
    /* expand            */ OoT_ComboLogic_Expand,
    /* crossingOpen      */ OoT_ComboLogic_CrossingOpen,
    /* checkReached      */ OoT_ComboLogic_CheckReached,
    /* reachedEmptyHosts */ OoT_ComboLogic_ReachedEmptyHosts,
    /* allEmptyHosts     */ OoT_ComboLogic_AllEmptyHosts,
    /* goalReached       */ OoT_ComboLogic_GoalReached,
    /* place             */ OoT_ComboLogic_Place,
    /* clearPlacements   */ OoT_ComboLogic_ClearPlacements,
    /* endQuery          */ OoT_ComboLogic_EndQuery,
    /* snapshot          */ nullptr,
    /* restore           */ nullptr,
    /* triforcePieces    */ OoT_ComboLogic_TriforcePieces,
    /* hostAcceptsForeign*/ OoT_ComboLogic_HostAcceptsForeign,
    /* withholdHost      */ OoT_ComboLogic_WithholdHost,
    /* allLocations      */ OoT_ComboLogic_AllLocations,
    /* hostGroups        */ OoT_ComboLogic_HostGroups,
    /* travelFacts       */ OoT_ComboLogic_TravelFacts,
    /* acceptTravelFacts */ OoT_ComboLogic_AcceptTravelFacts,
    /* wideGroups        */ OoT_ComboLogic_WideGroups,
};

struct OoTComboLogicRegistrar {
    OoTComboLogicRegistrar() {
        Combo_Logic_RegisterEngine(GAME_OOT, &kOoTComboLogicEngine);
    }
};
const OoTComboLogicRegistrar gOoTComboLogicRegistrar;

// ============================================================================
// ADR 0010 O7: NAMES FOR THE CROSSING STORE (the one spoiler's crossing section)
// ============================================================================
//
// Under the single bag a crossing can be any OoT item on any MM check, and the
// pinned pool names only its own rows. This is the OoT half of the describer
// pair foreign_items.h declares: it answers an OoT id or an OoT check with a
// stable name and hands nothing else across (ADR 0002). Both tables are static
// arrays whose rows are default-constructed until OTR bring-up fills them, so
// an empty name reads as "unknown" (NULL) instead of an empty string.
const char* OoTComboDescribeItem(uint16_t id) {
    if (id == 0 || id >= (uint16_t)RG_MAX) {
        return nullptr;
    }
    const std::string& name = Rando::StaticData::RetrieveItem((RandomizerGet)id).GetName().GetEnglish();
    return name.empty() ? nullptr : name.c_str();
}

const char* OoTComboDescribeCheck(uint16_t check) {
    if (check == 0 || check >= (uint16_t)RC_MAX) {
        return nullptr;
    }
    const Rando::Location* location = Rando::StaticData::GetLocation((RandomizerCheck)check);
    if (location == nullptr) {
        return nullptr;
    }
    const std::string& name = location->GetName();
    return name.empty() ? nullptr : name.c_str();
}

const char* OoTComboDescribeArticle(uint16_t id) {
    if (id == 0 || id >= (uint16_t)RG_MAX) {
        return nullptr;
    }
    // The ENGLISH article, matching the English name the describer serves.
    return Rando::StaticData::RetrieveItem((RandomizerGet)id).GetArticle().GetEnglish().c_str();
}

/** The ITEM_* texture-map key OoT's notification overlay resolves through
 *  GetTextureByName for this item (#494) — GetTextureForItemId of the ItemID in
 *  the entry the row was built with. A progressive item's row has no static
 *  entry (it resolves per tier, against Logic, at give time), so it resolves to
 *  no key here and toasts text-only rather than reaching for Logic. */
const char* OoTComboDescribeIcon(uint16_t id) {
    if (id == 0 || id >= (uint16_t)RG_MAX) {
        return nullptr;
    }
    const GetItemEntry* entry = Rando::StaticData::RetrieveItem((RandomizerGet)id).GetStaticGIEntry();
    if (entry == nullptr) {
        return nullptr;
    }
    const char* key = GetTextureForItemId((uint32_t)entry->itemId);
    return (key != nullptr && key[0] != '\0') ? key : nullptr;
}

const ComboGameDescriber kOoTComboDescriber = { OoTComboDescribeItem, OoTComboDescribeCheck, OoTComboDescribeArticle,
                                                OoTComboDescribeIcon };

/** Same shape as the engine registrar above: stores a pointer, calls nothing. */
struct OoTComboDescriberRegistrar {
    OoTComboDescriberRegistrar() {
        Combo_RegisterGameDescriber((uint8_t)GAME_OOT, &kOoTComboDescriber);
    }
};
const OoTComboDescriberRegistrar gOoTComboDescriberRegistrar;

} // namespace

// #1542 S0 (declared in combo_song_pool.h): OoT's frozen Shuffle Songs, the one
// value both engines' song-host answers read (Playthrough_Init captures the same
// option at the freeze). OFF when OoT has no Rando context (a ROM-free process).
// Before S3 arms the switch it must verify this equals the loaded paired file's
// frozen value at every reader (combo_song_pool.h, S3 PRECONDITION).
extern "C" uint32_t OoT_Combo_FrozenShuffleSongs(void) {
    const auto ctx = Rando::Context::GetInstance();
    return ctx != nullptr ? (uint32_t)ctx->GetOption(RSK_SHUFFLE_SONGS).Get() : RSBS_OOT_SONGS_OFF;
}

extern "C" int OoT_ComboLogic_DeferGeneralPassWanted(void);

/**
 * THE SHARED SONG POOL (#1542 S3, rulings D1 and D5; combo_song_pool.h): a paired
 * world whose general pass defers to the single bag (the freeze in
 * Playthrough_Init has run, so this is known inside Fill() and at the completion
 * alike), under the frozen Shuffle Songs: Song Locations, with host acceptance
 * armed. The one predicate every S3 producer reads: fill.cpp's song pass, the
 * pocket and the restricted passes' song-check reserve; this engine's host and
 * wide groups, row masks, confinement word and path-hint rule; MM's half through
 * MM_ComboLogic_SongPoolUnionLive; the single bag's exclusive group. A pure
 * function of frozen settings and the pairing, never of session history.
 */
extern "C" bool OoT_ComboLogic_SongPoolUnion(void) {
    return Combo_SongPoolUnionRule(OoT_ComboLogic_DeferGeneralPassWanted() != 0, OoT_Combo_FrozenShuffleSongs());
}

/** SongPoolOverCapacity (d)/(e) (#1542 S4): the RC ids of two OoT song checks the
 *  row excludes through RSBS_GOLDEN_EXCLUDES (Malon's, then the Windmill's), for
 *  an MM TU that cannot see OoT's RandomizerCheck. */
extern "C" void OoT_ComboLogic_TestExcludableSongChecks(uint16_t* first, uint16_t* second) {
    *first = (uint16_t)RC_SONG_FROM_MALON;
    *second = (uint16_t)RC_SONG_FROM_WINDMILL;
}

/** OoT's player-excluded song checks (combo_song_pool.h), for the song pool's
 *  capacity refusal: FillExcludedLocations put OoT junk on each, so each costs a
 *  song check and frees no song. */
extern "C" uint32_t OoT_ComboLogic_ExcludedSongChecks(void) {
    const auto ctx = Rando::Context::GetInstance();
    if (ctx == nullptr) {
        return 0u;
    }
    uint32_t n = 0u;
    for (int i = 1; i < (int)RC_MAX; ++i) {
        const RandomizerCheck rc = (RandomizerCheck)i;
        if (OoT_SongCheckIndex(rc) < 0) {
            continue;
        }
        Rando::ItemLocation* il = ctx->GetItemLocation(rc);
        n += (il != nullptr && il->IsExcluded()) ? 1u : 0u;
    }
    return n;
}

/**
 * OoT's row confinement masks (combo_single_bag.h; #1542 S3, #1530):
 *  - While the shared song pool is armed, every OoT song (ITEMTYPE_SONG, Song of
 *    Soaring (OoT) included) carries the combo-wide song group so the coordinator
 *    places it only on a song check of either game.
 *  - While Shuffle Chest Minigame is on (#1530), RG_TREASURE_GAME_SMALL_KEY and
 *    RG_TREASURE_GAME_KEY_RING carry kOoTComboLogicHomeOnlyGroup so combo_single_bag.c
 *    marks them RSBS_COMBO_BAG_HOME_ONLY and confines them to OoT hosts.
 *  - While Shuffle Silver Rupees is on (#1530), every ITEMTYPE_SILVER row (individual
 *    silver rupees and pouches alike) carries kOoTComboLogicHomeOnlyGroup for the same
 *    reason.
 *  - Every other row, and every non-song row while both options are off, carries 0u.
 */
extern "C" int OoT_ComboLogic_PoolRowConfineMasks(const uint16_t* items, int count, uint32_t* out) {
    if (items == nullptr || out == nullptr || count <= 0) {
        return 0;
    }
    const bool songUnion = OoT_ComboLogic_SongPoolUnion();
    const bool chestGameActive = OoTComboLogicChestGameConfined();
    const bool silverActive = OoTComboLogicSilverConfined();
    int confined = 0;
    for (int i = 0; i < count; ++i) {
        uint32_t mask = 0u;
        if (items[i] > (uint16_t)RG_NONE && items[i] < (uint16_t)RG_MAX) {
            const RandomizerGet rg = (RandomizerGet)items[i];
            const ItemType type = Rando::StaticData::RetrieveItem(rg).GetItemType();
            if (songUnion && type == ITEMTYPE_SONG) {
                mask = RSBS_COMBO_GROUP_SONG_LOCATIONS;
            } else if (chestGameActive && (rg == RG_TREASURE_GAME_SMALL_KEY || rg == RG_TREASURE_GAME_KEY_RING)) {
                mask = kOoTComboLogicHomeOnlyGroup;
            } else if (silverActive && type == ITEMTYPE_SILVER) {
                mask = kOoTComboLogicHomeOnlyGroup;
            }
        }
        out[i] = mask;
        confined += (mask != 0u) ? 1 : 0;
    }
    return confined;
}

/**
 * THE PATH-HINT SONG RULE, OoT's half (combo_woth.c; OoTMM locations.ts
 * isLocationFullyShuffled with `songs: klass === 'path'`): under the shared song
 * pool an OoT song is no Way of the Hero candidate. Outside the pool OoT's songs
 * never reach the pair's table (its own song pass placed them) and a held-back
 * shared song is asked as its MM half, as before.
 */
extern "C" int OoT_ComboLogic_PathHintSkipsItem(uint16_t id) {
    if (!OoT_ComboLogic_SongPoolUnion() || id == (uint16_t)RG_NONE || id >= (uint16_t)RG_MAX) {
        return 0;
    }
    return Rando::StaticData::RetrieveItem((RandomizerGet)id).GetItemType() == ITEMTYPE_SONG ? 1 : 0;
}

extern "C" int OoT_ComboLogic_ClassifyItem(uint16_t id, ComboItemClassRow* out);

/**
 * THE JUNK SET a leftover song check may take under the shared song pool (#1542;
 * OoTMM fillJunk draws only its junk pools, solve.ts): a RENEWABLE-class row
 * (refills, drops, rupees, the two shields, OoT's JUNK-category items), or any
 * other non-progression, non-trap row OoT itself files as ITEM_CATEGORY_JUNK.
 * Never a heart piece, a heart container, Double Defense, a map, a compass, a
 * trap or a progression row.
 */
extern "C" int OoT_ComboLogic_SongCheckJunkRow(uint16_t id) {
    ComboItemClassRow row = { RSBS_FILL_CLASS_NONE, 0u, 0u, 0u, RSBS_CHEST_GRADE_NONE };
    if (OoT_ComboLogic_ClassifyItem(id, &row) != 1) {
        return 0;
    }
    if (row.fillClass == RSBS_FILL_CLASS_RENEWABLE) {
        return 1;
    }
    // #1736: a Bombchus pack under a Bombchu Bag is junk (upstream PR 6949), though
    // its class stays PROGRESSION (item_list.cpp marks it advancement).
    if (BombchuRefillIsJunk((RandomizerGet)id)) {
        return 1;
    }
    return (row.fillClass == RSBS_FILL_CLASS_JUNK &&
            Rando::StaticData::RetrieveItem((RandomizerGet)id).GetCategory() == ITEM_CATEGORY_JUNK)
               ? 1
               : 0;
}

// fill.cpp (#1542): what the last paired remainder's leftover-song-check step did.
extern int RsbsLastSongChecksJunked;
extern int RsbsLastSongChecksPadded;

/** TEST BRIDGE (#1542): how many OoT song checks the last paired remainder junked
 *  under the shared song pool, and (in @p outPadded, may be NULL) how many took a
 *  fresh GetJunkItem() because no junk row was left in the pool. */
extern "C" int OoT_ComboLogic_TestLastSongChecksJunked(int* outPadded) {
    if (outPadded != nullptr) {
        *outPadded = RsbsLastSongChecksPadded;
    }
    return RsbsLastSongChecksJunked;
}

// ============================================================================
// TEST BRIDGES (rando tier; src/common/tests/test_oot_logic_export.c)
// ============================================================================
//
// Each one exposes ONE fact src/common cannot name for itself, because it has no
// OoT enum in scope by design. None is called by production, and none of them
// re-implements a rule — the locks drive the REAL vtable above through
// Combo_Logic_GetEngine(GAME_OOT).

/** OoT's own engine vtable, whatever the coordinator's registry holds right now (a
 *  stub row earlier in `--test all` may have unregistered it), as
 *  MM_ComboLogic_TestEngine is for Majora's Mask. For ROM-free rows that run inside
 *  `--test all` (#1530). */
extern "C" const ComboLogicEngine* OoT_ComboLogic_TestEngine(void) {
    return &kOoTComboLogicEngine;
}

/** RC_MAX: the range the enumerations walk. Printed by the lock for context; it is
 *  NOT the sizing fact (see OoT_ComboLogic_TestOwnedHostCount, which is). */
extern "C" int OoT_ComboLogic_TestCheckIdSpace(void) {
    return kOoTCheckIdSpace;
}

/**
 * |`ctx->allLocations`| restricted to real rows: the number of hosts this engine
 * OWNS, and therefore the largest answer `allEmptyHosts` can ever return (it is
 * that answer exactly, when every owned host is empty). THIS is the number a
 * coordinator host buffer must hold, and the lock measures it two ways — through
 * this bridge and by emptying every owned host and asking the engine — so the
 * sizing statement is a measurement instead of the constant-vs-constant comparison
 * review (rightly) called a tautology.
 */
extern "C" int OoT_ComboLogic_TestOwnedHostCount(void) {
    if (!OoTComboLogicReady()) {
        return -1;
    }
    const std::vector<bool>& owned = OoTComboLogicOwnedHosts();
    int total = 0;
    for (int i = 1; i < kOoTCheckIdSpace; ++i) {
        if (owned[(size_t)i] && OoTComboLogicIsRealCheck((RandomizerCheck)i)) {
            ++total;
        }
    }
    return total;
}

/** The owned host ids in ascending order, so a lock can empty exactly the engine's
 *  own host set and restore it. Same truncation contract as the vtable's
 *  enumerations: at most `cap` written, true total returned. */
extern "C" int OoT_ComboLogic_TestOwnedHosts(uint16_t* out, int cap) {
    if (!OoTComboLogicReady()) {
        return -1;
    }
    const std::vector<bool>& owned = OoTComboLogicOwnedHosts();
    int total = 0;
    for (int i = 1; i < kOoTCheckIdSpace; ++i) {
        if (!owned[(size_t)i] || !OoTComboLogicIsRealCheck((RandomizerCheck)i)) {
            continue;
        }
        if (out != nullptr && total < cap) {
            out[total] = (uint16_t)i;
        }
        ++total;
    }
    return total;
}

/**
 * How many of `Logic::inLogic[]`'s flags are set on the LIVE singleton right now,
 * and an FNV digest over all of them.
 *
 * The simulated inventory's own observable, and the reason two locks exist that
 * could not before:
 *
 *  - `beginQuery`'s `Logic::Reset(true)` memsets `inLogic` (`logic.cpp:2660`) and
 *    nothing in the rest of `Reset` sets a logic value, so the count is EXACTLY 0
 *    between `beginQuery` and the first `expand`. Read with residue deliberately
 *    present, that assertion can only be satisfied by `beginQuery`'s own reset —
 *    which is how the residue leg became attributable to it instead of to
 *    `expand`'s.
 *  - `Item::ApplyEffect` sets one of these flags (`item.cpp:56`) OUTSIDE the
 *    save-context bracket, so "place did not grant the item" is checkable here and
 *    nowhere else.
 */
extern "C" int OoT_ComboLogic_TestLogicValsHeld(void) {
    Rando::Logic* lg = OoTComboLogicSingleton();
    if (lg == nullptr) {
        return -1;
    }
    int held = 0;
    for (int i = 0; i < (int)LOGIC_MAX; ++i) {
        if (lg->Get((LogicVal)i)) {
            ++held;
        }
    }
    return held;
}

extern "C" uint32_t OoT_ComboLogic_TestLogicValDigest(void) {
    Rando::Logic* lg = OoTComboLogicSingleton();
    uint32_t hash = 2166136261u;
    if (lg == nullptr) {
        return 0;
    }
    for (int i = 0; i < (int)LOGIC_MAX; ++i) {
        hash ^= (uint32_t)(lg->Get((LogicVal)i) ? 1u : 0u);
        hash *= 16777619u;
    }
    return hash;
}

/**
 * The lowest item id in (RG_NONE, RG_MAX) whose `itemTable` row is a GAP — i.e.
 * fails OoTComboLogicIsRealItem — or -1 if the table has no gaps.
 *
 * Exists so the input-validation lock can hand the engine an id that is in RANGE
 * and is not an ITEM, which is the case a range-only check accepted.
 */
extern "C" int OoT_ComboLogic_TestFindGapItemId(void) {
    if (!OoTComboLogicReady()) {
        return -1;
    }
    for (int i = (int)RG_NONE + 1; i < (int)RG_MAX; ++i) {
        if (!OoTComboLogicIsRealItem((RandomizerGet)i)) {
            return i;
        }
    }
    return -1;
}

/** RG_MAX: the item id space, for the locks' id-range assertions. */
extern "C" int OoT_ComboLogic_TestItemIdSpace(void) {
    return (int)RG_MAX;
}

/** Reached checks and reached region-bits as of the last `expand`. The closure
 *  observable, so a lock can assert the closure GREW under an assumption instead
 *  of taking monotonicity on trust. */
extern "C" int OoT_ComboLogic_TestLastReachedChecks(void) {
    return sLastExpandReachedChecks;
}

extern "C" int OoT_ComboLogic_TestLastReachedRegions(void) {
    return sLastExpandReachedRegions;
}

/** Reached checks RIGHT NOW, recomputed. Distinct from the cached pair above:
 *  the locks use this to read the closure after calls the engine did not
 *  make. */
extern "C" int OoT_ComboLogic_TestReachedCheckCountNow(void) {
    return OoTComboLogicReachedCheckCount();
}

/** 1 iff `Logic::mSaveContext == &gSaveContext`. The re-attach rule's whole
 *  observable (audit §4.4). */
extern "C" int OoT_ComboLogic_TestLogicIsAttachedToLiveSave(void) {
    Rando::Logic* lg = logic.get();
    return (lg != nullptr && lg->GetSaveContext() == &gSaveContext) ? 1 : 0;
}

/** Point `Logic` at the live save, returning the previous attachment. The locks
 *  use it to put the engine in the state a LOADED SAVE puts it in, which is the
 *  only state in which the re-attach rule and the live-save bracket have
 *  anything to protect. */
extern "C" int OoT_ComboLogic_TestAttachLogicToLiveSave(void) {
    Rando::Logic* lg = logic.get();
    if (lg == nullptr) {
        return -1;
    }
    const int previous = (lg->GetSaveContext() == &gSaveContext) ? 1 : 0;
    lg->SetSaveContext(&gSaveContext);
    return previous;
}

/** How many times the vtable's begin/end have run. A lock reads these to prove
 *  a teardown after a FAILED begin did not count as a query. */
extern "C" int OoT_ComboLogic_TestBeginCount(void) {
    return sBeginQueryCount;
}

extern "C" int OoT_ComboLogic_TestEndCount(void) {
    return sEndQueryCount;
}

/**
 * The residue producer: one BARE `ReachabilitySearch` with no preceding
 * `Logic::Reset`, which is exactly the call shape that made the #656 gate answer
 * 48-of-57 against a truth of 57.
 *
 * Exists so a lock can run an UNRELATED search between two identical queries and
 * require the second answer to match the first. Without this bridge that lock
 * cannot exist at all from src/common, and the residue defect — the one this
 * engine's `beginQuery` is built to prevent — would be untested.
 *
 * @return the reached-check count the bare search leaves behind, or -1 if the
 *         solver is not live.
 */
extern "C" int OoT_ComboLogic_TestRunUnrelatedSearch(void) {
    if (!OoTComboLogicReady()) {
        return -1;
    }
    auto ctx = Rando::Context::GetInstance();
    ReachabilitySearch(ctx->allLocations);
    return OoTComboLogicReachedCheckCount();
}

/**
 * The item a check holds, and whether it is an ADVANCEMENT item.
 *
 * The locks use it to build a genuinely PARTIAL closure over the real graph:
 * empty every advancement-bearing location, and the world collapses towards
 * sphere zero, which is the only way a post-fill process can observe
 * monotonicity doing work (with All Locations Reachable on and every item
 * placed, the baseline closure is already total and "assuming more did not
 * shrink it" is satisfied by a constant).
 *
 * @return 1 while `rc` names a real row, 0 otherwise.
 */
extern "C" int OoT_ComboLogic_TestPlacedItemAt(uint16_t rc, uint16_t* outItemId, int* outAdvancement) {
    if (!OoTComboLogicReady() || !OoTComboLogicIsRealCheck((RandomizerCheck)rc)) {
        return 0;
    }
    Rando::ItemLocation* il = Rando::Context::GetInstance()->GetItemLocation((RandomizerCheck)rc);
    if (il == nullptr) {
        return 0;
    }
    const RandomizerGet placed = il->GetPlacedRandomizerGet();
    if (outItemId != nullptr) {
        *outItemId = (uint16_t)placed;
    }
    if (outAdvancement != nullptr) {
        *outAdvancement = (placed != RG_NONE && Rando::StaticData::RetrieveItem(placed).IsAdvancement()) ? 1 : 0;
    }
    return 1;
}

/** Write a check's placed item WITHOUT applying its effect — `SetPlacedItem`
 *  alone, so the locks can empty and then exactly restore a set of hosts and
 *  assert the world digest came back byte-identical. Test-only. */
extern "C" int OoT_ComboLogic_TestSetPlacedItem(uint16_t rc, uint16_t itemId) {
    if (!OoTComboLogicReady() || !OoTComboLogicIsRealCheck((RandomizerCheck)rc)) {
        return 0;
    }
    if (itemId >= (uint16_t)RG_MAX) {
        return 0;
    }
    Rando::ItemLocation* il = Rando::Context::GetInstance()->GetItemLocation((RandomizerCheck)rc);
    if (il == nullptr) {
        return 0;
    }
    il->SetPlacedItem((RandomizerGet)itemId);
    return 1;
}

/**
 * An FNV-1a digest over (check id, placed item) for the WHOLE id space — the
 * generated world's placement, as this process holds it.
 *
 * This is the lane's own world-unchanged observable: every lock that perturbs
 * the world takes it before and after and requires equality, so "the engine
 * changed no placement" is measured rather than argued. It is NOT the golden
 * seed digest and must not be presented as one; it covers OoT's item locations
 * only.
 */
extern "C" uint32_t OoT_ComboLogic_TestWorldDigest(void) {
    uint32_t hash = 2166136261u;
    if (!OoTComboLogicReady()) {
        return 0;
    }
    auto ctx = Rando::Context::GetInstance();
    for (int i = 1; i < kOoTCheckIdSpace; ++i) {
        const RandomizerCheck rc = (RandomizerCheck)i;
        if (!OoTComboLogicIsRealCheck(rc)) {
            continue;
        }
        Rando::ItemLocation* il = ctx->GetItemLocation(rc);
        const uint32_t placed = (il == nullptr) ? 0u : (uint32_t)il->GetPlacedRandomizerGet();
        const uint32_t words[2] = { (uint32_t)i, placed };
        for (int b = 0; b < 8; ++b) {
            hash ^= (uint32_t)((words[b / 4] >> ((b % 4) * 8)) & 0xFFu);
            hash *= 16777619u;
        }
    }
    return hash;
}

/**
 * Force the SELECTED STARTING AGE to adult (1) or child (0), returning the
 * previous value, so a lock can ask what `crossingOpen` answers from an adult
 * start without paying a second whole generation.
 *
 * LEGITIMATE BECAUSE `AccessReset` READS THE OPTION AT CALL TIME
 * (`location_access.cpp:1092-1097`): the starting age is not baked into the
 * graph, it is the bit `RR_ROOT` gets when a query begins. The lock restores the
 * previous value and re-asserts the world digest, so no placement moves.
 *
 * @return the previous value (0 child, 1 adult), or -1 if there is no context.
 */
extern "C" int OoT_ComboLogic_TestForceAdultStart(int adult) {
    auto ctx = Rando::Context::GetInstance();
    if (ctx == nullptr) {
        return -1;
    }
    const int previous = ctx->GetOption(RSK_SELECTED_STARTING_AGE).Is(RO_AGE_CHILD) ? 0 : 1;
    ctx->GetOption(RSK_SELECTED_STARTING_AGE).Set((adult != 0) ? RO_AGE_ADULT : RO_AGE_CHILD);
    return previous;
}

// ============================================================================
// MULTIPLICITY BRIDGES (rando tier; src/common/tests/test_combo_logic_multiplicity.c)
// ============================================================================
//
// The multiplicity ruling's OoT half is a claim about `Logic::ApplyItemEffect`'s
// progressive rows, which src/common cannot name. These expose the rows as small
// integer KINDS so the lock can walk them with the clamp off (upstream's own
// arithmetic — the observation of the defect) and on (the round's behaviour),
// and read a round's simulated tier through the vtable's own bracket.

namespace {

/** A progressive row the locks walk. `upgrade` < 0 is the magic meter, which is
 *  a plain `magicLevel` counter rather than an upgrade field. */
struct OoTComboProgressiveKind {
    RandomizerGet rg;
    int upgrade;
};

const OoTComboProgressiveKind kOoTComboProgressiveKinds[] = {
    { RG_PROGRESSIVE_WALLET, UPG_WALLET },        // 0: the two-bit field that wraps
    { RG_PROGRESSIVE_STRENGTH, UPG_STRENGTH },    // 1
    { RG_PROGRESSIVE_SCALE, UPG_SCALE },          // 2
    { RG_PROGRESSIVE_BOMB_BAG, UPG_BOMB_BAG },    // 3
    { RG_PROGRESSIVE_BOW, UPG_QUIVER },           // 4
    { RG_PROGRESSIVE_MAGIC_METER, -1 },           // 5
    { RG_PROGRESSIVE_SLINGSHOT, UPG_BULLET_BAG }, // 6: the wallet's carry lands here
    { RG_PROGRESSIVE_STICK_UPGRADE, UPG_STICKS }, // 7
    { RG_PROGRESSIVE_NUT_UPGRADE, UPG_NUTS },     // 8
};
constexpr int kOoTComboProgressiveKindCount =
    (int)(sizeof(kOoTComboProgressiveKinds) / sizeof(kOoTComboProgressiveKinds[0]));

int OoTComboReadLevel(Rando::Logic* lg, int kind) {
    const OoTComboProgressiveKind& k = kOoTComboProgressiveKinds[kind];
    if (k.upgrade < 0) {
        return (int)lg->GetSaveContext()->magicLevel;
    }
    return (int)lg->CurrentUpgrade((uint32_t)k.upgrade);
}

} // namespace

extern "C" int OoT_ComboLogic_TestProgressiveKindCount(void) {
    return kOoTComboProgressiveKindCount;
}

/** The `RG_*` a kind grants, so the lock can hand it to `assumeOwnItem`. */
extern "C" int OoT_ComboLogic_TestProgressiveItemId(int kind) {
    if (kind < 0 || kind >= kOoTComboProgressiveKindCount) {
        return -1;
    }
    return (int)kOoTComboProgressiveKinds[kind].rg;
}

/** The top tier the clamp stops a kind at — logic.cpp's own rule, not a copy. */
extern "C" int OoT_ComboLogic_TestProgressiveTopTier(int kind) {
    if (kind < 0 || kind >= kOoTComboProgressiveKindCount) {
        return -1;
    }
    const int upgrade = kOoTComboProgressiveKinds[kind].upgrade;
    return (upgrade < 0) ? 2 : (int)Rando::ComboLogicProgressiveTopTier((uint32_t)upgrade);
}

/**
 * Apply `grants` copies of a kind, one `Item::ApplyEffect` each, into the engine's
 * reset scratch save, with the round clamp forced to `clamp`, recording the kind's
 * level after every copy in `outLevels[0..grants)` and the scratch's whole
 * `inventory.upgrades` word at the end in `*outUpgrades` (so a carry into a
 * NEIGHBOURING field is visible, not only the kind's own field).
 *
 * With `clamp == 0` this is upstream's arithmetic exactly — the round clamp off
 * AND logic.cpp's otherwise-unconditional tier clamp suppressed (#726) — and it
 * is how the lock OBSERVES the defect rather than asserting it from source. Nothing
 * here touches the live save or the live `inLogic[]`: the save pointer is parked
 * at the scratch and the logic values are saved and restored around the walk, the
 * same bracket `place` uses. The previous clamp value is put back.
 *
 * @return the number of copies applied, or -1 when the solver is not live or the
 *         arguments are out of range.
 */
extern "C" int OoT_ComboLogic_TestProgressiveWalk(int kind, int grants, int clamp, int* outLevels,
                                                  uint32_t* outUpgrades) {
    if (!OoTComboLogicReady() || kind < 0 || kind >= kOoTComboProgressiveKindCount || grants < 0 ||
        outLevels == nullptr) {
        return -1;
    }
    Rando::Logic* lg = OoTComboLogicSingleton();
    SaveContext* scratch = OoTComboLogicScratchSave(true);
    if (scratch == nullptr) {
        return -1;
    }
    SaveContext* prior = lg->GetSaveContext();
    static bool sLogicValsBeforeWalk[LOGIC_MAX];
    OoTComboLogicSaveLogicVals(sLogicValsBeforeWalk);
    const bool priorClamp = Rando::gComboLogicRoundClamp;
    const bool priorTierSuppressed = Rando::gComboLogicTierClampSuppressed;

    Rando::gComboLogicRoundClamp = (clamp != 0);
    Rando::gComboLogicTierClampSuppressed = (clamp == 0);
    lg->SetSaveContext(scratch);
    for (int i = 0; i < grants; ++i) {
        Rando::StaticData::RetrieveItem(kOoTComboProgressiveKinds[kind].rg).ApplyEffect();
        outLevels[i] = OoTComboReadLevel(lg, kind);
    }
    if (outUpgrades != nullptr) {
        *outUpgrades = scratch->inventory.upgrades;
    }
    lg->SetSaveContext(prior);
    Rando::gComboLogicRoundClamp = priorClamp;
    Rando::gComboLogicTierClampSuppressed = priorTierSuppressed;
    OoTComboLogicRestoreLogicVals(sLogicValsBeforeWalk);
    return grants;
}

/** A kind's level in the save `Logic` points at RIGHT NOW. Inside a round that is
 *  the round's detached simulated save, so this reads what the round holds. */
extern "C" int OoT_ComboLogic_TestRoundProgressiveLevel(int kind) {
    Rando::Logic* lg = OoTComboLogicSingleton();
    if (lg == nullptr || lg->GetSaveContext() == nullptr || kind < 0 || kind >= kOoTComboProgressiveKindCount) {
        return -1;
    }
    return OoTComboReadLevel(lg, kind);
}

/** 1 iff the round-scoped clamp is on. It must be on exactly between the
 *  vtable's `beginQuery` and `endQuery`, and off everywhere else. */
extern "C" int OoT_ComboLogic_TestClampActive(void) {
    return Rando::gComboLogicRoundClamp ? 1 : 0;
}

// ---- COUNTERS (C1/C2): the rows ComboLogicCounterMax bounds -----------------

namespace {

/** A counter row the locks walk. */
const RandomizerGet kOoTComboCounterKinds[] = {
    RG_FOREST_TEMPLE_SMALL_KEY, // 0: an s8 behind a -1 sentinel
    RG_GOLD_SKULLTULA_TOKEN,    // 1: s16 narrowed to uint8_t by GetGSCount
    RG_TRIFORCE_PIECE,          // 2: u8, maximum from the seed's settings
    RG_HEART_CONTAINER,         // 3: s16 heart capacity, in 1/16 hearts
    RG_MAGIC_BEAN,              // 4: 8-bit ammo
};
constexpr int kOoTComboCounterKindCount = (int)(sizeof(kOoTComboCounterKinds) / sizeof(kOoTComboCounterKinds[0]));

/** The counter's value as OoT's own logic reads it. */
int OoTComboReadCounter(Rando::Logic* lg, int kind) {
    SaveContext* sc = lg->GetSaveContext();
    switch (kind) {
        case 0:
            return (int)lg->GetSmallKeyCount(SCENE_FOREST_TEMPLE);
        case 1:
            return (int)lg->GetGSCount();
        case 2:
            return (int)sc->ship.quest.data.randomizer.triforcePiecesCollected;
        case 3:
            return (int)sc->healthCapacity;
        case 4:
            return (int)lg->GetAmmo(ITEM_BEAN);
        default:
            return -1;
    }
}

/** FNV-1a over everything a grant can write in a save: the whole inventory
 *  struct, the magic level, the heart capacity and the randomizer-inf flags. */
uint32_t OoTComboInventoryDigest(const SaveContext* sc) {
    uint32_t h = 2166136261u;
    auto mix = [&h](const void* p, size_t n) {
        const unsigned char* b = (const unsigned char*)p;
        for (size_t i = 0; i < n; ++i) {
            h ^= b[i];
            h *= 16777619u;
        }
    };
    mix(&sc->inventory, sizeof(sc->inventory));
    mix(&sc->magicLevel, sizeof(sc->magicLevel));
    mix(&sc->healthCapacity, sizeof(sc->healthCapacity));
    mix(sc->ship.randomizerInf, sizeof(sc->ship.randomizerInf));
    return h;
}

} // namespace

extern "C" int OoT_ComboLogic_TestCounterKindCount(void) {
    return kOoTComboCounterKindCount;
}

extern "C" int OoT_ComboLogic_TestCounterItemId(int kind) {
    if (kind < 0 || kind >= kOoTComboCounterKindCount) {
        return -1;
    }
    return (int)kOoTComboCounterKinds[kind];
}

/** The maximum the round clamp stops a counter kind at — logic.cpp's own rule. */
extern "C" int OoT_ComboLogic_TestCounterMax(int kind) {
    if (kind < 0 || kind >= kOoTComboCounterKindCount) {
        return -1;
    }
    return Rando::ComboLogicCounterMax((uint32_t)kOoTComboCounterKinds[kind]);
}

/**
 * The counter twin of OoT_ComboLogic_TestProgressiveWalk: `grants` copies of a
 * counter kind, one `Item::ApplyEffect` each, into the reset scratch save with
 * the round clamp forced to `clamp`, recording the counter as OoT's logic reads
 * it after every copy. Same bracket (scratch save, logic values saved and
 * restored, previous clamp put back).
 */
extern "C" int OoT_ComboLogic_TestCounterWalk(int kind, int grants, int clamp, int* outValues) {
    if (!OoTComboLogicReady() || kind < 0 || kind >= kOoTComboCounterKindCount || grants < 0 || outValues == nullptr) {
        return -1;
    }
    Rando::Logic* lg = OoTComboLogicSingleton();
    SaveContext* scratch = OoTComboLogicScratchSave(true);
    if (scratch == nullptr) {
        return -1;
    }
    SaveContext* prior = lg->GetSaveContext();
    static bool sLogicValsBeforeWalk[LOGIC_MAX];
    OoTComboLogicSaveLogicVals(sLogicValsBeforeWalk);
    const bool priorClamp = Rando::gComboLogicRoundClamp;

    Rando::gComboLogicRoundClamp = (clamp != 0);
    lg->SetSaveContext(scratch);
    for (int i = 0; i < grants; ++i) {
        Rando::StaticData::RetrieveItem(kOoTComboCounterKinds[kind]).ApplyEffect();
        outValues[i] = OoTComboReadCounter(lg, kind);
    }
    lg->SetSaveContext(prior);
    Rando::gComboLogicRoundClamp = priorClamp;
    OoTComboLogicRestoreLogicVals(sLogicValsBeforeWalk);
    return grants;
}

// ---- ORDER (P): the same multiset of copies in two orders -------------------

/**
 * Apply a SEQUENCE of progressive kinds, one copy each, into the reset scratch
 * save with the round clamp forced to `clamp`, and return the scratch's
 * inventory digest (OoTComboInventoryDigest) in `*outDigest` and its upgrades
 * word in `*outUpgrades`. Two orders of one multiset must give one digest with
 * the clamp on; with it off they need not, and the lock observes that they do
 * not — which is what makes the clamp-on equality a real check.
 */
extern "C" int OoT_ComboLogic_TestProgressiveSequence(const int* kinds, int count, int clamp, uint32_t* outDigest,
                                                      uint32_t* outUpgrades) {
    if (!OoTComboLogicReady() || kinds == nullptr || count < 0 || outDigest == nullptr) {
        return -1;
    }
    for (int i = 0; i < count; ++i) {
        if (kinds[i] < 0 || kinds[i] >= kOoTComboProgressiveKindCount) {
            return -1;
        }
    }
    Rando::Logic* lg = OoTComboLogicSingleton();
    SaveContext* scratch = OoTComboLogicScratchSave(true);
    if (scratch == nullptr) {
        return -1;
    }
    SaveContext* prior = lg->GetSaveContext();
    static bool sLogicValsBeforeSeq[LOGIC_MAX];
    OoTComboLogicSaveLogicVals(sLogicValsBeforeSeq);
    const bool priorClamp = Rando::gComboLogicRoundClamp;
    const bool priorTierSuppressed = Rando::gComboLogicTierClampSuppressed;

    Rando::gComboLogicRoundClamp = (clamp != 0);
    Rando::gComboLogicTierClampSuppressed = (clamp == 0);
    lg->SetSaveContext(scratch);
    for (int i = 0; i < count; ++i) {
        Rando::StaticData::RetrieveItem(kOoTComboProgressiveKinds[kinds[i]].rg).ApplyEffect();
    }
    *outDigest = OoTComboInventoryDigest(scratch);
    if (outUpgrades != nullptr) {
        *outUpgrades = scratch->inventory.upgrades;
    }
    lg->SetSaveContext(prior);
    Rando::gComboLogicRoundClamp = priorClamp;
    Rando::gComboLogicTierClampSuppressed = priorTierSuppressed;
    OoTComboLogicRestoreLogicVals(sLogicValsBeforeSeq);
    return count;
}

/** The inventory digest of the save `Logic` points at RIGHT NOW (inside a round:
 *  the round's detached simulated save). */
extern "C" uint32_t OoT_ComboLogic_TestRoundInventoryDigest(void) {
    Rando::Logic* lg = OoTComboLogicSingleton();
    if (lg == nullptr || lg->GetSaveContext() == nullptr) {
        return 0u;
    }
    return OoTComboInventoryDigest(lg->GetSaveContext());
}

/** A counter kind's value in the save `Logic` points at right now. */
extern "C" int OoT_ComboLogic_TestRoundCounterValue(int kind) {
    Rando::Logic* lg = OoTComboLogicSingleton();
    if (lg == nullptr || lg->GetSaveContext() == nullptr || kind < 0 || kind >= kOoTComboCounterKindCount) {
        return -1;
    }
    return OoTComboReadCounter(lg, kind);
}

/** TEST ONLY: open the next rounds without the round clamp (see
 *  sTestSuppressRoundClamp). Returns the previous setting. */
extern "C" int OoT_ComboLogic_TestSuppressRoundClamp(int suppress) {
    const int previous = sTestSuppressRoundClamp ? 1 : 0;
    sTestSuppressRoundClamp = (suppress != 0);
    return previous;
}

// ---- #726: OoT's OWN fill under a plentiful pool ---------------------------
//
// The bridges above walk the progressive rows in a scratch save. These two read
// what OoT's NATIVE generation reasons with: no combo round, no coordinator, the
// same `ReachabilitySearch` over `ctx->allLocations` that the port's own fill,
// `CheckBeatable` and playthrough run, harvesting every placed copy it reaches
// through `ItemLocation::ApplyPlacedItemEffect`. Read by
// src/common/tests/test_oot_plentiful_progressive.c (rando tier).

/** 1 iff the generated world is the profile the #726 lock needs: a PLENTIFUL
 *  item pool with the tycoon wallet included and infinite upgrades off (with
 *  them on, a copy at the top resolves to the infinite item and never walks). */
extern "C" int OoT_NativeFill_TestPlentifulTycoonProfile(void) {
    auto ctx = Rando::Context::GetInstance();
    if (ctx == nullptr) {
        return 0;
    }
    return (ctx->GetOption(RSK_ITEM_POOL).Is(RO_ITEM_POOL_PLENTIFUL) &&
            ctx->GetOption(RSK_INCLUDE_TYCOON_WALLET).Is(true) &&
            ctx->GetOption(RSK_INFINITE_UPGRADES).Is(RO_INF_UPGRADES_OFF))
               ? 1
               : 0;
}

/**
 * One native full-world harvest of the generated world, and each progressive
 * kind's tier afterwards. For every kind of the table above: `outCopies[k]` is
 * how many locations of the world hold that kind's `RG_*`, `outReached[k]` how
 * many of those the search reached (and therefore harvested), and
 * `outLevels[k]` the kind's level in the simulated save once the search closes.
 *
 * NATIVE, which is the point: refused inside a combo round, and refused if the
 * round clamp is somehow on, so what it reads is the arithmetic OoT's own fill
 * runs. The search starts from `Logic::Reset(true)` (the residue hazard in this
 * file's header: a bare search would inherit the last one's inventory), and the
 * save pointer and logic values are put back the way `endQuery` and `place` put
 * them back.
 *
 * @return the number of kinds written, or -1 when the solver is not live, a round
 *         is open, or an output is missing.
 */
extern "C" int OoT_NativeFill_TestHarvestProgressives(int* outLevels, int* outCopies, int* outReached) {
    if (!OoTComboLogicReady() || sInQuery || Rando::gComboLogicRoundClamp || Rando::gComboLogicTierClampSuppressed ||
        outLevels == nullptr || outCopies == nullptr || outReached == nullptr) {
        return -1;
    }
    auto ctx = Rando::Context::GetInstance();
    Rando::Logic* lg = OoTComboLogicSingleton();

    for (int kind = 0; kind < kOoTComboProgressiveKindCount; ++kind) {
        outCopies[kind] = 0;
        outReached[kind] = 0;
    }
    for (const RandomizerCheck rc : ctx->allLocations) {
        const RandomizerGet placed = ctx->GetItemLocation(rc)->GetPlacedRandomizerGet();
        for (int kind = 0; kind < kOoTComboProgressiveKindCount; ++kind) {
            if (placed == kOoTComboProgressiveKinds[kind].rg) {
                ++outCopies[kind];
            }
        }
    }

    const bool priorWasLiveSave = (lg->GetSaveContext() == &gSaveContext);
    static bool sLogicValsBeforeHarvest[LOGIC_MAX];
    OoTComboLogicSaveLogicVals(sLogicValsBeforeHarvest);

    lg->Reset(true);
    Regions::AccessReset();
    ctx->LocationReset();
    ReachabilitySearch(ctx->allLocations);

    for (const RandomizerCheck rc : ctx->allLocations) {
        Rando::ItemLocation* il = ctx->GetItemLocation(rc);
        if (!il->IsAddedToPool()) {
            continue;
        }
        const RandomizerGet placed = il->GetPlacedRandomizerGet();
        for (int kind = 0; kind < kOoTComboProgressiveKindCount; ++kind) {
            if (placed == kOoTComboProgressiveKinds[kind].rg) {
                ++outReached[kind];
            }
        }
    }
    for (int kind = 0; kind < kOoTComboProgressiveKindCount; ++kind) {
        outLevels[kind] = OoTComboReadLevel(lg, kind);
    }

    if (priorWasLiveSave) {
        SaveContext* mine = lg->GetSaveContext();
        lg->SetSaveContext(&gSaveContext);
        if (mine != nullptr && mine != &gSaveContext && mine != OoTComboLogicScratchSave(false)) {
            free(mine); // mirrors Logic::NewSaveContext, as endQuery does
        }
    }
    OoTComboLogicRestoreLogicVals(sLogicValsBeforeHarvest);
    return kOoTComboProgressiveKindCount;
}

// ============================================================================
// THE FILL-CLASS SOURCE (ADR 0010 answer O8; #645 increment 3, lane K5)
// ============================================================================
//
// OoT's rows for the single-owner classification table in src/common/
// shared_items.{h,c}. This TU is the SOURCE, never the owner: it answers "which
// class is this RG_*" once per id when the owner builds its table, and every
// consumer then reads the owner's stored row. It lives here, beside the engine,
// because this is already the OoT TU that may name `RG_*` for the coordinator
// (ADR 0002) and it links WHOLE_ARCHIVE, so the registrar below survives the link
// exactly as the engine's does.
//
// Deliberately NOT inside the engine's vtable or any function K4's multiplicity
// work edits: the bag will read the owner table, not this function.

#include "shared_items.h" // src/common — the owner this source registers with

namespace {

/** OoT's item table is filled by `Rando::StaticData::InitItemTable` at OTR
 *  bring-up; before that every row is default-constructed. The same readiness
 *  test menu.cpp's hint locks use: the RG_NONE sentinel has a name once the
 *  table exists. */
bool OoTFillClassTableReady() {
    return !Rando::StaticData::RetrieveItem(RG_NONE).GetName().GetEnglish().empty();
}

/** Money: a renewable whatever GetItemCategory() files it under (the huge and
 *  treasure-game rupees are LESSER/MAJOR, the rest JUNK). */
bool OoTFillClassIsRupee(RandomizerGet rg) {
    switch (rg) {
        case RG_GREEN_RUPEE:
        case RG_BLUE_RUPEE:
        case RG_RED_RUPEE:
        case RG_PURPLE_RUPEE:
        case RG_HUGE_RUPEE:
        case RG_TREASURE_GAME_GREEN_RUPEE:
            return true;
        default:
            return false;
    }
}

/**
 * The CONFINEMENT family of an OoT item: the ONE setting that can hold it in one
 * of OoT's restricted placement passes or a fixed placement, which run before the
 * general pass the union bag is drawn from (ADR 0010 O4 amendment 2). A property
 * of the item's family, so it is tagged on every class, not only on progression.
 *
 * Split by SETTING, not by ItemType, because the item types straddle settings
 * (shared_items.h, "ONE SETTING PER CONFINEMENT BIT"):
 *   - dungeon small keys and key rings: RSK_KEYSANITY (3drando/fill.cpp confines
 *     exactly `dungeon->GetSmallKey()` / `GetKeyRing()`);
 *   - Gerudo Fortress keys (ITEMTYPE_FORTRESS_SMALLKEY): RSK_GERUDO_KEYS, its own
 *     any-dungeon / overworld passes in RandomizeDungeonItems;
 *   - treasure-game keys (ITEMTYPE_SMALLKEY, but not a dungeon's): NO restricted-pass
 *     confinement bit. RSK_SHUFFLE_CHEST_MINIGAME only decides whether they enter
 *     the pool (item_pool.cpp), the treasure box shop is not in the dungeon list,
 *     and no restricted pass names them, so when present the single bag places them
 *     on OoT hosts via OoT_ComboLogic_PoolRowConfineMasks (#1364, #1530);
 *   - dungeon boss keys: RSK_BOSS_KEYSANITY, which fill.cpp applies to every boss
 *     key EXCEPT Ganon's;
 *   - Ganon's Castle boss key: RSK_GANONS_BOSS_KEY.
 * The shop's own stock (`RG_BUY_*`) is placed only into shop slots and no setting
 * lets it roam; triforce pieces are a per-world goal quantity.
 */
uint32_t OoTFillClassArmedBy(RandomizerGet rg, ItemType type) {
    switch (rg) {
        case RG_TRIFORCE_PIECE:
            return RSBS_FILL_ARM_WORLD_EVENT;
        case RG_TREASURE_GAME_SMALL_KEY:
        case RG_TREASURE_GAME_KEY_RING:
            return 0u;
        case RG_GERUDO_FORTRESS_SMALL_KEY:
        case RG_GERUDO_FORTRESS_KEY_RING:
            return RSBS_FILL_ARM_GERUDO_KEYS_ROAM;
        case RG_GANONS_CASTLE_BOSS_KEY:
            return RSBS_FILL_ARM_GANON_BOSS_KEY_ROAM;
        default:
            break;
    }
    switch (type) {
        case ITEMTYPE_SMALLKEY:
            return RSBS_FILL_ARM_SMALL_KEYS_ROAM;
        case ITEMTYPE_FORTRESS_SMALLKEY:
            // Every fortress key is named above; a new one is confined by the
            // fortress setting until someone decides otherwise.
            return RSBS_FILL_ARM_GERUDO_KEYS_ROAM;
        case ITEMTYPE_BOSSKEY:
            return RSBS_FILL_ARM_BOSS_KEYS_ROAM;
        case ITEMTYPE_MAP:
        case ITEMTYPE_COMPASS:
            return RSBS_FILL_ARM_MAPS_ROAM;
        case ITEMTYPE_SONG:
            return RSBS_FILL_ARM_SONGS_ROAM;
        case ITEMTYPE_TOKEN:
            return RSBS_FILL_ARM_TOKENS_ROAM;
        case ITEMTYPE_DUNGEONREWARD:
            return RSBS_FILL_ARM_REWARDS_ROAM;
        case ITEMTYPE_SHOP:
            return RSBS_FILL_ARM_SHOP_STOCK;
        default:
            return 0u;
    }
}

/**
 * The #525 SHARED KIND an OoT item's give feeds (shared_items.h, "ONE CLASS PER
 * CROSS-GAME SHARED QUANTITY", #731), or 0. Tagged for every kind an ordinary
 * pool item feeds — the owner reconciles each kind across both games, so a kind
 * tagged here and in MM's source answers one class — and for no shop-stock row
 * (`RG_BUY_*` is a shop's own stock, placed only into shop slots, never a pool
 * copy the bag could carry).
 */
uint8_t OoTFillClassSharedKind(RandomizerGet rg) {
    if (OoTFillClassIsRupee(rg)) {
        return RSBS_SHARED_RES_RUPEES;
    }
    switch (rg) {
        case RG_PIECE_OF_HEART:
        case RG_HEART_CONTAINER:
        case RG_TREASURE_GAME_HEART:
            return RSBS_SHARED_RES_HEALTH_QUARTERS;
        case RG_RECOVERY_HEART:
            return RSBS_SHARED_RES_HEALTH_CURRENT;
        case RG_DOUBLE_DEFENSE:
            return RSBS_SHARED_RES_DOUBLE_DEFENSE;
        case RG_PROGRESSIVE_WALLET:
            return RSBS_SHARED_RES_WALLET_TIER;
        case RG_PROGRESSIVE_MAGIC_METER:
        case RG_MAGIC_SINGLE:
        case RG_MAGIC_DOUBLE:
            return RSBS_SHARED_RES_MAGIC_LEVEL;
        case RG_PROGRESSIVE_BOW:
            return RSBS_SHARED_RES_QUIVER_TIER;
        case RG_PROGRESSIVE_BOMB_BAG:
            return RSBS_SHARED_RES_BOMB_BAG_TIER;
        case RG_PROGRESSIVE_STICK_UPGRADE:
            return RSBS_SHARED_RES_STICK_TIER;
        case RG_PROGRESSIVE_NUT_UPGRADE:
            return RSBS_SHARED_RES_NUT_TIER;
        case RG_ARROWS_5:
        case RG_ARROWS_10:
        case RG_ARROWS_30:
            return RSBS_SHARED_RES_ARROW_COUNT;
        case RG_BOMBS_5:
        case RG_BOMBS_10:
        case RG_BOMBS_20:
            return RSBS_SHARED_RES_BOMB_COUNT;
        case RG_BOMBCHU_5:
        case RG_BOMBCHU_10:
        case RG_BOMBCHU_20:
            return RSBS_SHARED_RES_BOMBCHU_COUNT;
        case RG_DEKU_STICK_1:
            return RSBS_SHARED_RES_STICK_COUNT;
        case RG_DEKU_NUTS_5:
        case RG_DEKU_NUTS_10:
            return RSBS_SHARED_RES_NUT_COUNT;
        case RG_PROGRESSIVE_HOOKSHOT:
            return RSBS_SHARED_RES_HOOKSHOT_TIER;
        case RG_PROGRESSIVE_OCARINA:
            return RSBS_SHARED_RES_OCARINA_TIER;
        // #1145: so MM's pickup of it steps the shared sword (armed only by the
        // frozen Shared Kokiri Sword bit). Its class stays PROGRESSION (the kind's
        // other row, MM's progressive sword, is PROGRESSION too) and the kind is
        // KEEP_ALL, so the pool and the bag do not move.
        case RG_KOKIRI_SWORD:
            return RSBS_SHARED_RES_KOKIRI_SWORD;
        // [RSBS #1702 C7] So a pickup of it steps the shared Bombchu Bag tier,
        // armed only by the frozen comboFlags 0x80 (written at creation since C8).
        // OoT is the kind's only source and its class stays its own; unarmed the
        // kind is KEEP_ALL and the pickup is not a credit, so the pool, the bag
        // and every crossing stay as they are.
        case RG_PROGRESSIVE_BOMBCHU_BAG:
            return RSBS_SHARED_RES_BOMBCHU_BAG_TIER;
        // #970: a bottle, whatever it holds. Ruto's Letter is not tagged: it is a
        // bottle in the inventory (the shared count sees its slot) but it is OoT's
        // quest item, and the Shared Bottles trim must never take it out of the
        // pool. It is a SLOT RESERVE instead (the registrar below): the trim
        // counts it against the four slots. The policy trims only while the
        // frozen rule arms the kind.
        case RG_EMPTY_BOTTLE:
        case RG_BOTTLE_WITH_MILK:
        case RG_BOTTLE_WITH_RED_POTION:
        case RG_BOTTLE_WITH_GREEN_POTION:
        case RG_BOTTLE_WITH_BLUE_POTION:
        case RG_BOTTLE_WITH_FAIRY:
        case RG_BOTTLE_WITH_FISH:
        case RG_BOTTLE_WITH_BLUE_FIRE:
        case RG_BOTTLE_WITH_BUGS:
        case RG_BOTTLE_WITH_POE:
        case RG_BOTTLE_WITH_BIG_POE:
            return RSBS_SHARED_RES_BOTTLE_COUNT;
        default:
            return 0u;
    }
}

/**
 * The size of one copy of an OoT item in its shared kind's units (ABI 3, the
 * #525 pool policy). A heart container is four heart pieces; a bombchu pack is
 * as many bombchus as OoT's give adds (#1061: a pack found in Termina is
 * credited to the pool at pickup by this many, shared_resources.h); every other
 * copy is one unit (a piece, the treasure-game piece, or one progressive tier
 * step). 0 for an item that feeds no kind.
 */
uint8_t OoTFillClassSharedUnits(RandomizerGet rg, uint8_t sharedKind) {
    if (sharedKind == 0u) {
        return 0u;
    }
    switch (rg) {
        case RG_HEART_CONTAINER:
            return (uint8_t)RSBS_SHARED_QTY_UNITS_CONTAINER;
        case RG_BOMBCHU_5:
            return 5u;
        case RG_BOMBCHU_10:
            return 10u;
        case RG_BOMBCHU_20:
            return 20u;
        default:
            return (uint8_t)RSBS_SHARED_QTY_UNITS_PIECE;
    }
}

} // namespace

/** The chest grade (#862) of an OoT item: the category OoT's own chests are
 *  dressed by when they hold it (Item::GetCategory, what z_en_box.c's
 *  EnBox_UpdateTexture switches on), in the neutral vocabulary. */
static uint8_t OoTChestGradeOf(GetItemCategory category) {
    switch (category) {
        case ITEM_CATEGORY_MAJOR:
            return RSBS_CHEST_GRADE_MAJOR;
        case ITEM_CATEGORY_LESSER:
            return RSBS_CHEST_GRADE_LESSER;
        case ITEM_CATEGORY_JUNK:
            return RSBS_CHEST_GRADE_JUNK;
        case ITEM_CATEGORY_HEALTH:
            return RSBS_CHEST_GRADE_HEALTH;
        case ITEM_CATEGORY_BOSS_KEY:
            return RSBS_CHEST_GRADE_BOSS_KEY;
        case ITEM_CATEGORY_SMALL_KEY:
            return RSBS_CHEST_GRADE_SMALL_KEY;
        case ITEM_CATEGORY_SKULLTULA_TOKEN:
            return RSBS_CHEST_GRADE_TOKEN;
        default:
            return RSBS_CHEST_GRADE_NONE;
    }
}

/**
 * Classify one OoT item id (ComboItemClassifyFn). The precedence is the owner's
 * (shared_items.h): TRAP, then PROGRESSION by OoT's own `IsAdvancement()`, then
 * RENEWABLE, then JUNK.
 *
 * NOT A FILL ITEM (returns 0): ids past RG_MAX, gap rows (the identity test
 * OoTComboLogicIsRealItem already applies to every engine input), and the
 * ITEMTYPE_EVENT rows — RG_NONE (the sentinel), RG_TRIFORCE (the goal, placed at
 * RC_GANON / RC_TRIFORCE_COMPLETED by item_pool.cpp's fixed placement) and
 * RG_HINT (placed on gossip stones by hints.cpp). Each of those is placed by a
 * fixed placement and is never drawn from any fill pool, and classing the goal
 * item as "junk" because it is not advancement would be a wrong answer, not a
 * conservative one.
 *
 * RENEWABLE, precisely: every refill and drop; every shop-stock row except
 * RG_SOLD_OUT (a shop sells it again); money; and the remaining ITEM rows that
 * OoT's own category files as JUNK (recovery heart, fish, milk). The two
 * non-advancement EQUIP rows (Deku and Hylian shields) are renewable too: both
 * are sold in shops and the Deku shield burns.
 */
extern "C" int OoT_ComboLogic_ClassifyItem(uint16_t id, ComboItemClassRow* out) {
    ComboItemClassRow row = { RSBS_FILL_CLASS_NONE, 0u, 0u, 0u, RSBS_CHEST_GRADE_NONE };
    if (out != nullptr) {
        *out = row;
    }
    if (!OoTFillClassTableReady()) {
        return -1;
    }
    if (id >= (uint16_t)RG_MAX) {
        return 0;
    }
    const RandomizerGet rg = (RandomizerGet)id;
    if (!OoTComboLogicIsRealItem(rg)) {
        return 0;
    }
    Rando::Item& item = Rando::StaticData::RetrieveItem(rg);
    const ItemType type = item.GetItemType();
    if (type == ITEMTYPE_EVENT) {
        return 0;
    }

    if (rg == RG_ICE_TRAP) {
        row.fillClass = RSBS_FILL_CLASS_TRAP;
    } else if (item.IsAdvancement()) {
        row.fillClass = RSBS_FILL_CLASS_PROGRESSION;
    } else if (type == ITEMTYPE_REFILL || type == ITEMTYPE_DROP || type == ITEMTYPE_EQUIP ||
               (type == ITEMTYPE_SHOP && rg != RG_SOLD_OUT) || OoTFillClassIsRupee(rg) ||
               (type == ITEMTYPE_ITEM && item.GetCategory() == ITEM_CATEGORY_JUNK)) {
        row.fillClass = RSBS_FILL_CLASS_RENEWABLE;
    } else {
        row.fillClass = RSBS_FILL_CLASS_JUNK;
    }
    row.armedBy = OoTFillClassArmedBy(rg, type);
    // A trap feeds no quantity (the owner refuses that row), and RG_ICE_TRAP is
    // tagged nowhere above, so this is a statement rather than a filter.
    row.sharedKind = (row.fillClass == RSBS_FILL_CLASS_TRAP) ? 0u : OoTFillClassSharedKind(rg);
    // The size of one copy in its kind's units (ABI 3, the #525 pool policy;
    // a bombchu pack's size since #1061): see OoTFillClassSharedUnits.
    row.sharedUnits = OoTFillClassSharedUnits(rg, row.sharedKind);
    // How an MM chest hosting this item is dressed (#862): OoT's own grade for it.
    row.chestGrade = OoTChestGradeOf(item.GetCategory());
    if (out != nullptr) {
        *out = row;
    }
    return 1;
}

namespace {
const ComboItemClassSource kOoTItemClassSource = {
    /* abiVersion */ RSBS_ITEM_CLASS_SOURCE_ABI,
    /* idSpace    */ (uint16_t)RG_MAX,
    /* classify   */ OoT_ComboLogic_ClassifyItem,
};

struct OoTItemClassRegistrar {
    OoTItemClassRegistrar() {
        Combo_RegisterItemClassSource(GAME_OOT, &kOoTItemClassSource);
        // #970: Ruto's Letter is given only into an empty bottle slot, so under
        // the Shared Bottles rule it takes one of the pair's four slots; the
        // composer counts it against the bottle budget and never trims it.
        Combo_RegisterSharedSlotReserve(GAME_OOT, (uint16_t)RG_RUTOS_LETTER, RSBS_SHARED_RES_BOTTLE_COUNT);
    }
};
const OoTItemClassRegistrar gOoTItemClassRegistrar;
} // namespace

// ============================================================================
// OoT'S CRITICAL-RENEWABLES SOURCE (OoTMM groups.ts:535, locations.ts:90-109;
// src/common/critical_renewables.h)
// ============================================================================
//
// THE KINDS: OoTMM's OOT_SHIELD_DEKU and OOT_SHIELD_HYLIAN. A vanilla shelf's
// RG_BUY_* row gives the same shield, so it answers the same kind.
//
// THE HOSTS (#1482/#1547): OoT shop shelves (`RCTYPE_SHOP`), matching OoTMM's
// `RENEWABLE_LOCATIONS` intersected with what this port restocks:
//   - an empty `RCTYPE_SHOP` shelf (`RG_NONE`) renews an OoT critical renewable
//     placed on it, because `ShopRestockSingleExe.cpp` restocks both shields;
//   - a filled `RCTYPE_SHOP` shelf renews when it holds vanilla `ITEMTYPE_SHOP`
//     stock or a restocking OoT item (`OoT_Rando_ShopRestockItemFor`), never for
//     `RG_SOLD_OUT` or a foreign MM placement (which delivers once);
//   - cows, scrubs and merchants give a shuffled item once (`RAND_INF_COWS_MILKED_*`,
//     `VB_BUSINESS_SCRUB_DESPAWN`, merchants' sold-out hooks) and stay `0`.

// fill.cpp: the empty-host walk OoT's remainder deals onto (declared again below).
std::vector<RandomizerCheck> GetAllEmptyLocations();

namespace {

int OoTCritKindOf(uint16_t id) {
    switch ((RandomizerGet)id) {
        case RG_DEKU_SHIELD:
        case RG_BUY_DEKU_SHIELD:
            return RSBS_CRIT_OOT_DEKU_SHIELD;
        case RG_HYLIAN_SHIELD:
        case RG_BUY_HYLIAN_SHIELD:
            return RSBS_CRIT_OOT_HYLIAN_SHIELD;
        default:
            return -1;
    }
}

int OoTCritHostRenews(uint16_t hostCheck) {
    if (hostCheck == (uint16_t)RC_UNKNOWN_CHECK || hostCheck >= (uint16_t)RC_MAX) {
        return 0;
    }
    auto ctx = Rando::Context::GetInstance();
    Rando::Location* loc = Rando::StaticData::GetLocation((RandomizerCheck)hostCheck);
    if (ctx == nullptr || loc == nullptr || loc->GetRCType() != RCTYPE_SHOP) {
        return 0;
    }
    if (Combo_GetForeignPlacementForOoTCheck(hostCheck) != nullptr) {
        return 0;
    }
    Rando::ItemLocation* il = ctx->GetItemLocation((RandomizerCheck)hostCheck);
    if (il == nullptr) {
        return 0;
    }
    const RandomizerGet placed = il->GetPlacedRandomizerGet();
    if (placed == RG_SOLD_OUT) {
        return 0;
    }
    if (placed == RG_NONE) {
        return 1;
    }
    if (placed >= RG_MAX || !OoTComboLogicIsRealItem(placed)) {
        return 0;
    }
    if (Rando::StaticData::RetrieveItem(placed).GetItemType() == ITEMTYPE_SHOP) {
        return 1;
    }
    return OoT_Rando_ShopRestockItemFor((uint16_t)placed) != (uint16_t)RG_NONE ? 1 : 0;
}

uint32_t OoTCritKindsRenewedNow() {
    uint32_t bits = 0u;
    auto ctx = Rando::Context::GetInstance();
    if (ctx == nullptr) {
        return 0u;
    }
    for (const RandomizerCheck rc : Rando::StaticData::GetShopLocations()) {
        if (OoTCritHostRenews((uint16_t)rc) == 0) {
            continue;
        }
        const int kind = OoTCritKindOf((uint16_t)ctx->GetItemLocation(rc)->GetPlacedRandomizerGet());
        if (kind >= 0) {
            bits |= 1u << kind;
        }
    }
    return bits;
}

const ComboCriticalRenewableSource kOoTCriticalRenewableSource = {
    /* abiVersion      */ RSBS_CRITICAL_RENEWABLE_SOURCE_ABI,
    /* kindOf          */ OoTCritKindOf,
    /* hostRenews      */ OoTCritHostRenews,
    /* kindsRenewedNow */ OoTCritKindsRenewedNow,
};

struct OoTCriticalRenewableRegistrar {
    OoTCriticalRenewableRegistrar() {
        Combo_RegisterCriticalRenewableSource((uint8_t)GAME_OOT, &kOoTCriticalRenewableSource);
    }
};
const OoTCriticalRenewableRegistrar gOoTCriticalRenewableRegistrar;

} // namespace

/**
 * TEST BRIDGE (redship tier, ROM-free: item ids only). OoT's registered source
 * names OoTMM's two OoT kinds, the vanilla shelf rows as the same kinds, and
 * nothing else; and no out-of-range check renews. @return 0, or a step code.
 */
extern "C" int OoT_ComboLogic_TestCriticalRenewableKinds(void) {
    const ComboCriticalRenewableSource* src = Combo_GetCriticalRenewableSource((uint8_t)GAME_OOT);
    if (src != &kOoTCriticalRenewableSource) {
        return 1; // the registrar was elided, or another source took the slot
    }
    const struct {
        RandomizerGet item;
        int kind;
    } kKinds[] = {
        { RG_DEKU_SHIELD, RSBS_CRIT_OOT_DEKU_SHIELD },
        { RG_BUY_DEKU_SHIELD, RSBS_CRIT_OOT_DEKU_SHIELD },
        { RG_HYLIAN_SHIELD, RSBS_CRIT_OOT_HYLIAN_SHIELD },
        { RG_BUY_HYLIAN_SHIELD, RSBS_CRIT_OOT_HYLIAN_SHIELD },
        // Not OoTMM's for OoT: the Mirror Shield, chus, beans, potions, milk.
        { RG_MIRROR_SHIELD, -1 },
        { RG_BOMBCHU_10, -1 },
        { RG_MAGIC_BEAN, -1 },
        { RG_BOTTLE_WITH_RED_POTION, -1 },
        { RG_BOTTLE_WITH_MILK, -1 },
    };
    for (const auto& k : kKinds) {
        if (src->kindOf((uint16_t)k.item) != k.kind) {
            fprintf(stderr, "[OoT CriticalRenewables] kindOf(%d) = %d, expected %d\n", (int)k.item,
                    src->kindOf((uint16_t)k.item), k.kind);
            return 2;
        }
    }
    if (src->hostRenews((uint16_t)RC_UNKNOWN_CHECK) != 0 || src->hostRenews((uint16_t)RC_MAX) != 0) {
        return 3;
    }
    return 0;
}

/**
 * RANDO-TIER BRIDGE: over OoT's generated world, the critical kinds a copy of
 * which stands on ANY OoT location (`*outPresent`), the kinds OoT's renewing hosts
 * hold (`*outRenewed`, the source's answer), and how many shop shelves the source
 * calls renewing (`*outRenewingShelves`). @return 0, or -1 with no context.
 */
extern "C" int OoT_ComboLogic_CriticalRenewablesWorld(uint32_t* outPresent, uint32_t* outRenewed,
                                                      int* outRenewingShelves) {
    auto ctx = Rando::Context::GetInstance();
    if (ctx == nullptr) {
        return -1;
    }
    uint32_t present = 0u;
    for (const RandomizerCheck rc : ctx->allLocations) {
        const int kind = OoTCritKindOf((uint16_t)ctx->GetItemLocation(rc)->GetPlacedRandomizerGet());
        if (kind >= 0) {
            present |= 1u << kind;
        }
    }
    int shelves = 0;
    for (const RandomizerCheck rc : Rando::StaticData::GetShopLocations()) {
        shelves += OoTCritHostRenews((uint16_t)rc);
    }
    *outPresent = present;
    *outRenewed = OoTCritKindsRenewedNow();
    *outRenewingShelves = shelves;
    return 0;
}

/**
 * OoT'S REMAINDER HALF of the rule (All Locations only): before the traps and the
 * junk are dealt, the first copy of each OoT kind not yet renewed goes on an empty
 * OoT host that renews it (since #1547 an empty OoT shop shelf does, unless it
 * hosts a Majora's Mask item). In every world SoH can build there is no such
 * kind (both shields are on vanilla shelves, see the source above), so this
 * places nothing and draws nothing; it is here so the rule holds
 * in OoT's pass by construction and not only by that fact, and it says so loudly
 * if the fact ever stops holding.
 * @return the number of copies placed, or -1 when the plan was refused (nothing
 *         placed; the caller fails the remainder).
 */
static int OoTComboLogicDealCriticalRenewables(std::vector<RandomizerGet>& remaining) {
    if (!Combo_ComboSettingsFrozen() || !Combo_CriticalRenewablesArmed(gComboCtx.comboSettings.logicRung) ||
        remaining.empty()) {
        return 0;
    }
    auto ctx = Rando::Context::GetInstance();
    const std::vector<RandomizerCheck> empties = GetAllEmptyLocations();
    std::vector<uint16_t> ids(remaining.size(), 0);
    for (size_t i = 0; i < remaining.size(); ++i) {
        ids[i] = (uint16_t)remaining[i];
    }
    std::vector<uint16_t> hosts(empties.size(), 0);
    for (size_t i = 0; i < empties.size(); ++i) {
        hosts[i] = (uint16_t)empties[i];
    }
    // OoT's own answer only: at this seam the live save may no longer be MM's, so
    // MM's source (which reads MM's save) is not asked. OoT's shields are renewed
    // by OoT's own shelves, so the Shared Shields coupling adds nothing here.
    uint32_t renewed[RSBS_FOREIGN_POOL_ORIGIN_COUNT] = { 0u, 0u, 0u };
    renewed[GAME_OOT] = OoTCritKindsRenewedNow();
    std::vector<int> itemIdx(remaining.size(), -1);
    std::vector<int> hostIdx(remaining.size(), -1);
    uint32_t unhosted = 0u;
    const int planned = Combo_CriticalRenewablesPlanFirstCopies(
        (uint8_t)GAME_OOT, ids.data(), (int)ids.size(), hosts.data(), (int)hosts.size(), renewed, itemIdx.data(),
        hostIdx.data(), (int)remaining.size(), &unhosted);
    // planned < 0: the plan was refused (logged there); nothing is placed and the
    // caller fails the remainder.
    for (int k = 0; k < RSBS_CRIT_KIND_CAP; ++k) {
        if ((unhosted & (1u << k)) != 0u) {
            fprintf(stderr,
                    "[OoT/ComboLogic] critical renewables: no empty Ocarina of Time host renews the first %s and no "
                    "vanilla shelf sells it (has the shop count passed SoH's seven?)\n",
                    Combo_CriticalRenewableKindName((uint8_t)GAME_OOT, k));
        }
    }
    std::vector<bool> taken(remaining.size(), false);
    for (int p = 0; p < planned; ++p) {
        ctx->PlaceItemInLocation(empties[(size_t)hostIdx[p]], remaining[(size_t)itemIdx[p]]);
        taken[(size_t)itemIdx[p]] = true;
    }
    if (planned > 0) {
        std::vector<RandomizerGet> kept;
        kept.reserve(remaining.size());
        for (size_t i = 0; i < remaining.size(); ++i) {
            if (!taken[i]) {
                kept.push_back(remaining[i]);
            }
        }
        remaining.swap(kept);
    }
    return planned;
}

// ============================================================================
// THE POOL EXPORT (#645 increment 3, lane K9): OoT's half of bag composition
// ============================================================================
//
// What OoT hands Combo_Logic_ComposeBag (combo_logic.h, THE BAG COMPOSITION
// RULE): one row per pool copy, with the PLENTIFUL mark on exactly the copies
// RO_ITEM_POOL_PLENTIFUL put into the pool, plus the CONFINEMENT half of OoT's
// armed word from its frozen settings. It decides no class — the O8 owner does.

// item_pool.cpp, RSBS_SINGLE_EXECUTABLE only: the copies plentiful added on the
// last GenerateItemPool (see the seam there). `itemPool` is item_pool.hpp's.
extern std::vector<RandomizerGet> gRsbsComboPlentifulAdded;
extern std::vector<RandomizerGet> itemPool;

#include "combo_single_bag.h" // src/common — Combo_SingleBag_SharedPairs, the pairs the bag composes

extern "C" int OoT_ComboLogic_DeferGeneralPassWanted(void);

/**
 * THE SHARED SONGS' ONE COPY (#1085; OoTMM sharedSongEpona, sharedSongStorms,
 * sharedSongTime): is OoT's own copy of song @p rg HELD BACK from OoT's
 * restricted song placement (fill.cpp's song pass under Song Locations or
 * Dungeon Rewards, item_pool.cpp's vanilla placement under Off) for the single
 * bag? Yes exactly when the world defers its general pass to the bag and the bag
 * composes @p rg as one half of a shared pair (a frozen shared-song rule on, both
 * games' copies registered and pooled). A held-back copy stays in `itemPool`, so
 * every restricted pass after it still assumes it, and it reaches the bag as a
 * roaming row (OoT_ComboLogic_ConfinementArmed below) that the composer pairs
 * with MM's copy: ONE row, both solvers credit it, MM's copy is trimmed. The
 * song check it would have taken is an ordinary empty host. With every rule off
 * (the shipped default) nothing is held back and no world moves.
 *
 * #1169 XW15 / #1561 (operator ruling: a shared song is at its default location when
 * the songs are not shuffled): under Shuffle Songs Off NO shared song is held back
 * (Combo_SharedWarpSongFixedAtHome). OoT's six warp songs stay on their Sheik checks
 * and Epona's Song, Song of Storms, and Song of Time stay on Malon, Windmill, and
 * Ocarina of Time (while MM's vanilla checks keep their copies too), and (#1587
 * stage B) the shared Sun's Song and Saria's Song stay on Royal Family's Tomb and
 * with Saria at Sacred Forest Meadow (MM has no default check for either); fill.cpp's
 * release leaves them there, Link's Pocket never sees them, and the songs family is
 * not armed for them; the coordinator credits the other game from each fixed host
 * (OoT_ComboLogic_FixedSharedSongHost, MM_ComboLogic_FixedSharedSongHost). The shared
 * Song of Soaring stays on Majora's Mask's swamp check and OoT pools no copy of it.
 * The only song in OoT's pool under Off is an unshared Song of Soaring (OoT), which
 * roams and which Link's Pocket may take.
 */
extern "C" int OoT_ComboLogic_SharedSongHeldBack(uint16_t rg) {
    if (rg == (uint16_t)RG_NONE || rg >= (uint16_t)RG_MAX ||
        Rando::StaticData::RetrieveItem((RandomizerGet)rg).GetItemType() != ITEMTYPE_SONG ||
        !OoT_ComboLogic_DeferGeneralPassWanted()) {
        return 0;
    }
    {
        auto ctx = Rando::Context::GetInstance();
        if (ctx != nullptr &&
            Combo_SharedWarpSongFixedAtHome(GAME_OOT, rg, (uint32_t)ctx->GetOption(RSK_SHUFFLE_SONGS).Get())) {
            return 0;
        }
    }
    ComboLogicSharedPair pairs[RSBS_XFAMILY_SLOT_COUNT];
    const int n = Combo_SingleBag_SharedPairs(pairs, (int)RSBS_XFAMILY_SLOT_COUNT);
    // n < 0: more pairs than the buffer (#1169 XW10); the bag refuses the compose and
    // the loop below holds nothing back.
    for (int i = 0; i < n; ++i) {
        if (pairs[i].ootId == rg) {
            return 1;
        }
    }
    return 0;
}

/**
 * #1169 XW10: is @p rg the OoT member of a SHARED WARP SONG (a second-word family
 * the frozen word arms) that this world holds back (above)? The six warp songs'
 * natives and the Song of Soaring (OoT). Link's Pocket must never take one: its
 * one copy is the bag's shared row under Song Locations, Dungeon Rewards and
 * Anywhere (fill.cpp, RsbsSongHeldForBag); under Off it is held back nowhere
 * (#1169 XW15) and sits on its own check. Off by default (RSBS_XITEM2_DEFAULTS
 * 0), so a world with every rule off has none.
 */
extern "C" int OoT_ComboLogic_SharedWarpSongHeldBack(uint16_t rg) {
    const uint32_t bit = Combo_SharedFamily2ArmedBitOf(GAME_OOT, rg);
    return bit != 0u ? OoT_ComboLogic_SharedSongHeldBack(rg) : 0;
}

/**
 * #1169 XW15 / #1561: the OoT check that holds shared song @p rg as its FIXED content
 * under Shuffle Songs Off (Combo_SharedWarpSongFixedAtHome): the hidden song location
 * item_pool.cpp placed it on (its Sheik check, Royal Family's Tomb / Saria's check
 * for the Sun's Song / Saria's Song (#1587 stage B), or Malon / Windmill / Ocarina of
 * Time for the three first-word shared songs). -1 in every other world, for an id with no
 * such check (the Song of Soaring (OoT), whose default check is Majora's Mask's), and
 * with no seed context. combo_single_bag.c names the answer as a fixed credit, so
 * Majora's Mask's logic holds the song once the check is reached.
 */
extern "C" int OoT_ComboLogic_FixedSharedSongHost(uint16_t rg) {
    auto ctx = Rando::Context::GetInstance();
    if (ctx == nullptr ||
        !Combo_SharedWarpSongFixedAtHome(GAME_OOT, rg, (uint32_t)ctx->GetOption(RSK_SHUFFLE_SONGS).Get())) {
        return -1;
    }
    for (const RandomizerCheck rc : ctx->allLocations) {
        Rando::ItemLocation* il = ctx->GetItemLocation(rc);
        if (il != nullptr && Rando::StaticData::GetLocation(rc)->GetRCType() == RCTYPE_SONG_LOCATION &&
            il->GetPlacedRandomizerGet() == (RandomizerGet)rg && il->IsHidden()) {
            return (int)rc;
        }
    }
    return -1;
}

/**
 * #1552: does OoT's starting inventory for this generation hold @p rg? StartingInventory
 * is the list fill.cpp regenerates on every Fill attempt (GenerateStartingInventory)
 * and applies to OoT's own logic (ApplyStartingInventory), so the far credit
 * combo_single_bag.c builds from this answer agrees with what OoT's engine holds by
 * construction. 0 with no seed context.
 */
extern "C" int OoT_ComboLogic_StartingInventoryHas(uint16_t rg) {
    if (Rando::Context::GetInstance() == nullptr || rg == (uint16_t)RG_NONE || rg >= (uint16_t)RG_MAX) {
        return 0;
    }
    return std::find(StartingInventory.begin(), StartingInventory.end(), (RandomizerGet)rg) != StartingInventory.end()
               ? 1
               : 0;
}

/**
 * #1702 C8: Ocarina of Time's Bombchu Bag item id (RG_PROGRESSIVE_BOMBCHU_BAG, the
 * one id both its Single and its Progressive bag use in the pool and the starting
 * inventory), for the C start credit of the shared Bombchu Bag
 * (combo_single_bag.c), which cannot see OoT's RG_* ids. A constant: ROM-free.
 */
extern "C" uint16_t OoT_ComboLogic_ChuBagItemId(void) {
    return (uint16_t)RG_PROGRESSIVE_BOMBCHU_BAG; // #1702 C8: the start credit's probe id
}

/** Does this world hold back any OoT song for the single bag (above)? */
static bool OoTComboLogicHoldsBackASong() {
    if (!OoT_ComboLogic_DeferGeneralPassWanted()) {
        return false;
    }
    ComboLogicSharedPair pairs[RSBS_XFAMILY_SLOT_COUNT];
    const int n = Combo_SingleBag_SharedPairs(pairs, (int)RSBS_XFAMILY_SLOT_COUNT);
    for (int i = 0; i < n; ++i) {
        if (OoT_ComboLogic_SharedSongHeldBack(pairs[i].ootId)) {
            return true;
        }
    }
    return false;
}

/**
 * The CONFINEMENT bits OoT's frozen settings arm (shared_items.h, "ONE SETTING
 * PER CONFINEMENT BIT"): a bit is set only when its ONE setting hands the family
 * to the GENERAL placement pass — the pass the union bag replaces (audit §4.6,
 * P14). Every other value of those settings is a restricted pass (own dungeon,
 * any dungeon, overworld, song locations, end of dungeon) or a fixed placement
 * (vanilla, start-with), and an item confined that way never enters the bag.
 * Read from the seed's own settings, which are frozen with the seed.
 */
extern "C" uint32_t OoT_ComboLogic_ConfinementArmed(void) {
    auto ctx = Rando::Context::GetInstance();
    if (ctx == nullptr) {
        return 0u;
    }
    uint32_t armed = 0u;
    if (ctx->GetOption(RSK_KEYSANITY).Is(RO_DUNGEON_ITEM_LOC_ANYWHERE)) {
        armed |= RSBS_FILL_ARM_SMALL_KEYS_ROAM;
    }
    if (ctx->GetOption(RSK_BOSS_KEYSANITY).Is(RO_DUNGEON_ITEM_LOC_ANYWHERE)) {
        armed |= RSBS_FILL_ARM_BOSS_KEYS_ROAM;
    }
    if (ctx->GetOption(RSK_SHUFFLE_MAPANDCOMPASS).Is(RO_DUNGEON_ITEM_LOC_ANYWHERE)) {
        armed |= RSBS_FILL_ARM_MAPS_ROAM;
    }
    if (ctx->GetOption(RSK_SHUFFLE_SONGS).Is(RO_SONG_SHUFFLE_ANYWHERE)) {
        armed |= RSBS_FILL_ARM_SONGS_ROAM;
    }
    // #1085: a shared song held back from the restricted song placement is handed
    // to the general pass, the bag. It is the only song left in the pool at the
    // seam (the restricted pass took every other one, and Off placed them), so
    // arming the family moves no other song.
    //
    // #1169 XW10 / XW12 (OoTMM: an added song with no fixed location is an ordinary
    // pool item): under Off a separate Song of Soaring (OoT) has no vanilla check
    // and waits in the pool (#1169 XW4), so its own rule arms the family for it
    // (Combo_SongSoaringOoTRoamsUnderOff, D5), and whether it leaves OoT is the
    // direction's and the PROGRESSION class's question alone, as for Majora's
    // Mask's six added songs, never an unrelated shared rule's. Under the shared
    // Song of Soaring OoT pools no copy (Combo_SongSoaringOoTCopies answers 0), so
    // this disjunct is false; and since #1169 XW15 the hold-back is false under Off
    // for every shared warp song too (it stays on its own default check), so a
    // shared warp song arms nothing under Off. Under the other values a shared
    // Soaring pair answers yes for RG_SONG_OF_SOARING_OOT, an ITEMTYPE_SONG.
    if (OoTComboLogicHoldsBackASong() ||
        (OoT_ComboLogic_DeferGeneralPassWanted() &&
         Combo_SongSoaringOoTRoamsUnderOff((uint32_t)ctx->GetOption(RSK_SHUFFLE_SONGS).Get(),
                                           Combo_ComboCrossItemFlags2()))) {
        armed |= RSBS_FILL_ARM_SONGS_ROAM;
    }
    // #1542 S3: under the shared song pool every OoT song reaches the bag (fill.cpp
    // skips OoT's own song pass), and only an ARMED family's rows are REQUIRED
    // rows the coordinator may cross or pair (Combo_Logic_ComposeDisposition); the
    // row's wide mask (OoT_ComboLogic_PoolRowConfineMasks), not this word, keeps
    // it on the song checks of both games.
    if (OoT_ComboLogic_SongPoolUnion()) {
        armed |= RSBS_FILL_ARM_SONGS_ROAM;
    }
    if (ctx->GetOption(RSK_SHUFFLE_TOKENS).IsNot(RO_TOKENSANITY_OFF)) {
        armed |= RSBS_FILL_ARM_TOKENS_ROAM;
    }
    if (ctx->GetOption(RSK_SHUFFLE_DUNGEON_REWARDS).Is(RO_DUNGEON_REWARDS_ANYWHERE)) {
        armed |= RSBS_FILL_ARM_REWARDS_ROAM;
    }
    if (ctx->GetOption(RSK_GERUDO_KEYS).Is(RO_GERUDO_KEYS_ANYWHERE)) {
        armed |= RSBS_FILL_ARM_GERUDO_KEYS_ROAM;
    }
    if (ctx->GetOption(RSK_GANONS_BOSS_KEY).Is(RO_GANON_BOSS_KEY_ANYWHERE)) {
        armed |= RSBS_FILL_ARM_GANON_BOSS_KEY_ROAM;
    }
    return armed;
}

/**
 * OoT's FROZEN starting health, in health units (0x10 per heart), for
 * ComboLogicComposeRequest.startingHealthOoT (THE SHARED-QUANTITY TRIM's health
 * budget, lane K13): RSK_STARTING_HEARTS stores hearts - 1, exactly as
 * item_pool.cpp and savefile.cpp read it. 0 when no context exists (the composer
 * then reads three hearts).
 */
extern "C" uint16_t OoT_ComboLogic_StartingHealth(void) {
    auto ctx = Rando::Context::GetInstance();
    if (ctx == nullptr) {
        return 0u;
    }
    return (uint16_t)((ctx->GetOption(RSK_STARTING_HEARTS).Get() + 1) * 0x10);
}

/**
 * #1702 C4: OoT's top wallet tier, logic.cpp's own rule (ComboLogicProgressiveTopTier,
 * 3 under RSK_INCLUDE_TYCOON_WALLET, else 2), for the compose guard
 * (Combo_KeepWalletTierFor, combo_single_bag.c): the two games' wallet families
 * count as one only when both reach the same top (#1932).
 */
extern "C" uint8_t OoT_ComboLogic_WalletTopTier(void) {
    return (uint8_t)Rando::ComboLogicProgressiveTopTier(UPG_WALLET);
}

/**
 * #1932: is OoT's infinite wallet in play? item_pool.cpp pools one wallet copy
 * beyond the tier steps under Infinite Upgrades Progressive (infiniteProgressive),
 * and OoT's Plentiful spare is one under Condensed Progressive; item.cpp gives
 * RG_WALLET_INF from a copy at OoT's top under either. Condensed Progressive
 * without Plentiful pools no such copy, so there is nothing a trim could take.
 * The compose guard's third input (combo_single_bag.c).
 */
extern "C" int OoT_ComboLogic_WalletInfiniteForm(void) {
    auto ctx = Rando::Context::GetInstance();
    if (ctx == nullptr) {
        return 0;
    }
    if (ctx->GetOption(RSK_INFINITE_UPGRADES).Is(RO_INF_UPGRADES_PROGRESSIVE)) {
        return 1;
    }
    return (ctx->GetOption(RSK_INFINITE_UPGRADES).Is(RO_INF_UPGRADES_CONDENSED_PROGRESSIVE) &&
            ctx->GetOption(RSK_ITEM_POOL).Is(RO_ITEM_POOL_PLENTIFUL))
               ? 1
               : 0;
}

/** How many copies RO_ITEM_POOL_PLENTIFUL put into the pool on the last
 *  GenerateItemPool (0 when plentiful is off). */
extern "C" int OoT_ComboLogic_PlentifulAddedCount(void) {
    return (int)gRsbsComboPlentifulAdded.size();
}

/**
 * OoT'S POOL ROWS, one per copy, in a stable order.
 *
 * `source` picks WHICH pool:
 *   0  THE CURRENT POOL — `itemPool` as it stands. At the production seam (the
 *      general pass, fill.cpp's remainingAdvancementItems point, lane K11) that is
 *      exactly the general pass's pool: the restricted passes have already erased
 *      their items. Hosts are written as 0.
 *   1  THE GENERATED WORLD — every OWNED host's placed item, read back after a
 *      completed fill (the measurement's source, since a finished fill has drained
 *      `itemPool`). Skipped, because no pool ever held them: hosts holding no fill
 *      item, and FIXED placements (`ItemLocation::IsHidden()` — item_pool.cpp
 *      places every vanilla/start-with/fixed item with setHidden). Link's Pocket is
 *      skipped under RO_LINKS_POCKET_ADVANCEMENT, its own one-item pass. What this
 *      mode CANNOT tell apart is a restricted pass's placement of an item whose
 *      family is armed — which the builder's arming rule already excludes — so the
 *      two modes differ only in rows the rule table sends to the same place.
 *
 * THE PLENTIFUL MARK: for each id, the LAST k rows of that id carry
 * RSBS_COMBO_POOL_PLENTIFUL, where k is how many copies of it plentiful added
 * (clamped to the rows present — a starting item removed after the pool was built
 * leaves fewer copies, and the ones left are still the surplus). Which copy of an
 * id is "the extra" is immaterial, since copies of one id are interchangeable.
 *
 * Same truncation contract as the engine enumerations: at most `cap` rows
 * written, the TOTAL returned; -1 when the engine is not ready or `source` is
 * unknown. Any of the three out arrays may be NULL.
 */
extern "C" int OoT_ComboLogic_ExportPool(int source, uint16_t* outItems, uint16_t* outHosts, uint16_t* outFlags,
                                         int cap) {
    if (!OoTComboLogicReady() || (source != 0 && source != 1)) {
        return -1;
    }
    std::vector<uint16_t> items;
    std::vector<uint16_t> hosts;
    if (source == 0) {
        for (const RandomizerGet rg : itemPool) {
            if (rg == RG_NONE) {
                continue;
            }
            items.push_back((uint16_t)rg);
            hosts.push_back(0);
        }
    } else {
        auto ctx = Rando::Context::GetInstance();
        const bool pocketIsOwnPass = ctx->GetOption(RSK_LINKS_POCKET).Is(RO_LINKS_POCKET_ADVANCEMENT);
        const std::vector<bool>& owned = OoTComboLogicOwnedHosts();
        for (int rc = 1; rc < kOoTCheckIdSpace; ++rc) {
            if (!owned[(size_t)rc] || !OoTComboLogicIsRealCheck((RandomizerCheck)rc)) {
                continue;
            }
            if (pocketIsOwnPass && rc == (int)RC_LINKS_POCKET) {
                continue;
            }
            Rando::ItemLocation* il = ctx->GetItemLocation((RandomizerCheck)rc);
            if (il == nullptr || il->IsHidden()) {
                continue;
            }
            const RandomizerGet placed = il->GetPlacedRandomizerGet();
            if (!OoTComboLogicIsRealItem(placed)) {
                continue;
            }
            ComboItemClassRow row = { RSBS_FILL_CLASS_NONE, 0u, 0u, 0u };
            if (OoT_ComboLogic_ClassifyItem((uint16_t)placed, &row) != 1) {
                continue; // an event row (the goal, a hint): no pool holds it
            }
            items.push_back((uint16_t)placed);
            hosts.push_back((uint16_t)rc);
        }
    }

    // The mark: walk the rows BACKWARDS spending each id's plentiful budget.
    std::vector<int> budget((size_t)RG_MAX, 0);
    for (const RandomizerGet rg : gRsbsComboPlentifulAdded) {
        if (rg > RG_NONE && rg < RG_MAX) {
            budget[(size_t)rg]++;
        }
    }
    std::vector<uint16_t> flags(items.size(), 0);
    for (size_t i = items.size(); i-- > 0;) {
        int& left = budget[(size_t)items[i]];
        if (left > 0) {
            flags[i] = RSBS_COMBO_POOL_PLENTIFUL;
            left--;
        }
    }
    // #1736: under a Bombchu Bag every Bombchus pack is junk OoT drew (upstream PR
    // 6949, item_pool.cpp) and opens nothing in logic, so it stays home as filler.
    for (size_t i = 0; i < items.size(); ++i) {
        if (BombchuRefillIsJunk((RandomizerGet)items[i])) {
            flags[i] |= RSBS_COMBO_POOL_FILLER;
        }
    }

    const int total = (int)items.size();
    for (int i = 0; i < total && i < cap; ++i) {
        if (outItems != nullptr) {
            outItems[i] = items[(size_t)i];
        }
        if (outHosts != nullptr) {
            outHosts[i] = hosts[(size_t)i];
        }
        if (outFlags != nullptr) {
            outFlags[i] = flags[(size_t)i];
        }
    }
    return total;
}

// ============================================================================
// THE PAIRED WORLD'S GENERAL PASS, DEFERRED TO THE CREATION EVENT (ADR 0010
// increment 3, D3; lane K11). See fill.cpp's seam and src/common/combo_single_bag.h.
// ============================================================================
//
// Fill() stops a paired world after its restricted passes and records that here;
// the single-bag fill (Combo_SingleBag_Run) places the bag over OoT's still-empty
// general-pass hosts and MM's pool at the creation event; this file's
// OoT_ComboLogic_FinishGeneralPass then runs OoT's per-game remainder (its junk,
// renewables and traps onto its leftover hosts, overrides, hints, the spoiler).

// fill.cpp: the remainder (RSBS_SINGLE_EXECUTABLE only) and the empty-host walk.
int RsbsFinishPairedGeneralPass(std::vector<RandomizerGet>& remainingPool);
std::vector<RandomizerCheck> GetAllEmptyLocations();
// item_pool.cpp: OoT's own junk draw (the item FastFill pads with), for the
// trimmed rows' filler.
RandomizerGet GetJunkItem();

namespace {
/** OoT's world is waiting at its general-pass point for the single-bag fill. */
bool sGeneralPassDeferred = false;
/** TEST ONLY: run OoT's NATIVE general pass even for a paired world. */
bool sNativeGeneralPassForTest = false;
/** True only while OoT_ComboLogic_FinishGeneralPass writes the spoiler of a
 *  single-bag paired world (spoiler_log.cpp marks the document with it). */
bool sWritingSingleBagSpoiler = false;
/** True only while OoT_ComboLogic_FinishGeneralPass runs OoT's remainder (whose
 *  tail writes the hints) for the paired world whose crossings the store was just
 *  given (OoT_Creation_FinishPairedHalf captures, then calls the remainder). The
 *  hint pass reads the crossing store only under it (PR #743 review): the store
 *  outlives the creation that filled it, so any other hint pass would read
 *  another world's crossings. */
bool sHintingPairedRemainder = false;
/** The export rows (source 0, export order) the last successful bag took. */
std::vector<int> sBagExportRows;
/** The export rows THE SHARED-QUANTITY TRIM removed (combo_logic.h): each leaves
 *  the pool and comes back as ONE OoT junk copy, never as the item. */
std::vector<int> sTrimmedExportRows;
} // namespace

/** Fill()'s question: should this generation stop at its general pass? Yes for a
 *  paired world (the freeze in Playthrough_Init has run by the time Fill() asks),
 *  unless a test asked for the native pass. */
extern "C" int OoT_ComboLogic_DeferGeneralPassWanted(void) {
    return (!sNativeGeneralPassForTest && Combo_ForeignPairingActive() && Combo_ComboSettingsFrozen()) ? 1 : 0;
}

/** Set by Fill() when it stops (1); cleared by every new generation, a spoiler
 *  load, and OoT_ComboLogic_FinishGeneralPass (0). */
extern "C" void OoT_ComboLogic_SetGeneralPassDeferred(int deferred) {
    sGeneralPassDeferred = (deferred != 0);
    if (!sGeneralPassDeferred) {
        sBagExportRows.clear();
        sTrimmedExportRows.clear();
    }
}

extern "C" int OoT_ComboLogic_GeneralPassDeferred(void) {
    return sGeneralPassDeferred ? 1 : 0;
}

/** TEST SEAM: 1 makes Fill() run OoT's own general pass for a paired world, for
 *  the rows that measure OoT's NATIVE fill; 0 restores production. Returns the
 *  prior value. */
extern "C" int OoT_ComboLogic_TestSetNativeGeneralPass(int native) {
    const int prior = sNativeGeneralPassForTest ? 1 : 0;
    sNativeGeneralPassForTest = (native != 0);
    return prior;
}

extern "C" void OoT_ComboLogic_NoteBagRows(const int* exportRows, int count) {
    sBagExportRows.clear();
    for (int i = 0; exportRows != nullptr && i < count; ++i) {
        sBagExportRows.push_back(exportRows[i]);
    }
}

extern "C" void OoT_ComboLogic_NoteTrimmedRows(const int* exportRows, int count) {
    sTrimmedExportRows.clear();
    for (int i = 0; exportRows != nullptr && i < count; ++i) {
        sTrimmedExportRows.push_back(exportRows[i]);
    }
}

/**
 * COMMIT (Combo_SingleBag_Forget): forget which hosts the coordinator gave this
 * engine WITHOUT restoring their prior item. The record exists for the batch
 * roll-back; kept past the creation it would let a later fill's reset write
 * RG_NONE into this finished world's hosts.
 */
extern "C" void OoT_ComboLogic_ForgetPlacements(void) {
    sPlacementCount = 0;
}

/**
 * OoT'S PER-GAME REMAINDER, after the single-bag fill placed the bag.
 *
 *  1. Remove from `itemPool` the rows the bag took (OoT_ComboLogic_NoteBagRows,
 *     in export order: source 0 enumerates `itemPool` skipping RG_NONE, and so
 *     does this walk) and the rows THE SHARED-QUANTITY TRIM removed
 *     (OoT_ComboLogic_NoteTrimmedRows). What is left is OoT's junk, renewables
 *     and traps; after step 3 each trimmed row adds ONE GetJunkItem() copy — the
 *     junk OoT's own FastFill pads with, drawn from the re-seeded stream — so a
 *     trimmed heart's host gets filler, never the dead pickup (combo_logic.h,
 *     THE SHARED-QUANTITY TRIM, rule 5).
 *  2. Mark every host the coordinator filled HINTABLE, as the native general
 *     pass's AssumedFill(…, setLocationsAsHintable = true) would have.
 *  3. Re-seed OoT's RNG from the seed hash Playthrough_Init already derived, plus
 *     a domain tag: the time between Generate and file creation is the player's,
 *     and nothing may let it (or anything else that drew from the stream in
 *     between) choose this world's junk and hints.
 *  4. fill.cpp's RsbsFinishPairedGeneralPass: traps, then junk, onto the
 *     leftover hosts; overrides; hints; warp song texts.
 *  5. Optionally write OoT's spoiler document (the creation seam then grows its
 *     "combo" section).
 *
 * THE LIVE SAVE IS PROTECTED. Context::PlaceItemInLocation applies an item's
 * effect under Glitchless whatever its argument says, through Logic's save
 * context — and at file creation that can be `&gSaveContext`, the file being
 * created. So Logic is detached for the whole remainder and re-attached after,
 * the same bracket the engine's own query uses.
 *
 * @return 0 on success; nonzero when OoT's world is not at its general-pass point.
 */
extern "C" int OoT_ComboLogic_FinishGeneralPass(int writeSpoiler) {
    if (!sGeneralPassDeferred || !OoTComboLogicReady()) {
        fprintf(stderr, "[OoT/ComboLogic] finish refused: OoT's world is not waiting at its general pass\n");
        return 1;
    }
    auto ctx = Rando::Context::GetInstance();

    // 1. The bag's rows leave the pool.
    std::vector<bool> taken;
    {
        std::vector<int> itemPoolIndexOfRow;
        for (size_t i = 0; i < itemPool.size(); ++i) {
            if (itemPool[i] == RG_NONE) {
                continue;
            }
            itemPoolIndexOfRow.push_back((int)i);
        }
        taken.assign(itemPool.size(), false);
        for (const int row : sBagExportRows) {
            if (row >= 0 && row < (int)itemPoolIndexOfRow.size()) {
                taken[(size_t)itemPoolIndexOfRow[(size_t)row]] = true;
            }
        }
        for (const int row : sTrimmedExportRows) {
            if (row >= 0 && row < (int)itemPoolIndexOfRow.size()) {
                taken[(size_t)itemPoolIndexOfRow[(size_t)row]] = true;
            }
        }
    }
    std::vector<RandomizerGet> remaining;
    for (size_t i = 0; i < itemPool.size(); ++i) {
        if (!taken[i] && itemPool[i] != RG_NONE) {
            remaining.push_back(itemPool[i]);
        }
    }
    itemPool.clear();

    // 2. The coordinator's OoT hosts are hintable, as the native pass's are,
    //    crossing hosts included (#575 H3b, the mirror of MM's #814). A crossing
    //    host physically holds kOoTForeignJunkCover while its real content is an
    //    MM item delivered through the crossing store; OoT's hint text names that
    //    MM item, never the cover (hint.cpp, through OoT_Combo_HintTextCrossingAt),
    //    and the "Named Item" filter counts it as major when MM grades that MM
    //    item major (hints.cpp, OoT_Combo_HintPassCrossingIsMajor). Before #575
    //    H3b a host was kept out of every location hint (PR #743 review), because
    //    the text read the physical item and a stone would have named a Blue Rupee.
    for (int i = 0; i < sPlacementCount; ++i) {
        Rando::ItemLocation* il = ctx->GetItemLocation(sPlacements[i].host);
        if (il != nullptr) {
            il->SetAsHintable();
        }
    }

    // 3. The stream, from the identity.
    Random_Init(SohUtils::Hash(ctx->GetHash() + std::string("|rsbs-single-bag-oot-remainder-v1")));

    // The trimmed rows' filler: one OoT junk copy each, from that stream.
    // RsbsFinishPairedGeneralPass deals traps first and these with the rest.
    const int trimmedRows = (int)sTrimmedExportRows.size();
    for (int i = 0; i < trimmedRows; ++i) {
        remaining.push_back(GetJunkItem());
    }

    // 4. The remainder, with Logic detached from any live save.
    //
    // THE LANGUAGE BYTE. The hint and spoiler text below resolve every message
    // through CustomMessage::GetForCurrentLanguage, which indexes a per-language
    // table with `gSaveContext.language` unchecked. At OoT's file-create seam that
    // byte is the file's own, valid by construction; a caller that runs this with
    // any other bytes in gSaveContext (a headless harness, whose MM half is live
    // there) would index past the table. So an out-of-range byte reads as English
    // for exactly the duration of this remainder and is put back after — the
    // bytes are otherwise untouched.
    const uint8_t priorLanguage = (uint8_t)gSaveContext.language;
    const bool languageGuard = priorLanguage >= (uint8_t)LANGUAGE_MAX;
    if (languageGuard) {
        gSaveContext.language = LANGUAGE_ENG;
    }
    Rando::Logic* lg = OoTComboLogicSingleton();
    const bool priorLive = (lg->GetSaveContext() == &gSaveContext);
    if (priorLive) {
        lg->Reset(true);
    }
    const int leftovers = (int)GetAllEmptyLocations().size();
    const int remainingRows = (int)remaining.size();
    // All Locations' critical renewables (OoTMM solve.ts:1101/1149): a pending
    // first copy goes on a renewing host before traps and junk are dealt.
    // A refused plan (critical_renewables.c logs why) is no world: never a plan cut short.
    const bool renewablesRefused = OoTComboLogicDealCriticalRenewables(remaining) < 0;
    if (!renewablesRefused) {
        // RAII: RsbsFinishPairedGeneralPass can throw (the fill's own
        // exceptions), and a flag left set would let a later hint pass read
        // this world's crossings.
        struct HintingPairedRemainder {
            HintingPairedRemainder() {
                sHintingPairedRemainder = true;
            }
            ~HintingPairedRemainder() {
                sHintingPairedRemainder = false;
            }
        } hinting;
        RsbsFinishPairedGeneralPass(remaining);
    }
    if (priorLive) {
        SaveContext* mine = lg->GetSaveContext();
        lg->SetSaveContext(&gSaveContext);
        if (mine != nullptr && mine != &gSaveContext && mine != OoTComboLogicScratchSave(false)) {
            free(mine); // mirrors Logic::NewSaveContext, as the engine's endQuery does
        }
    }
    if (renewablesRefused) {
        fprintf(stderr, "[OoT/ComboLogic] finish refused: the critical-renewables plan was refused\n");
        if (languageGuard) {
            gSaveContext.language = priorLanguage;
        }
        fflush(stderr);
        return 1;
    }
    const int bagRowsTaken = (int)sBagExportRows.size();
    OoT_ComboLogic_SetGeneralPassDeferred(0);
    fprintf(stderr,
            "[OoT/ComboLogic] general pass finished: %d bag rows left the pool, %d trimmed rows became junk, %d "
            "per-game rows onto %d leftover hosts, %d empty after\n",
            bagRowsTaken, trimmedRows, remainingRows, leftovers, (int)GetAllEmptyLocations().size());

    // 5. OoT's spoiler document.
    if (writeSpoiler) {
        sWritingSingleBagSpoiler = true;
        const bool spoilerWritten = SpoilerLog_Write() != nullptr;
        sWritingSingleBagSpoiler = false;
        if (spoilerWritten) {
            SPDLOG_INFO("Writing Spoiler Log Done (paired world, after the single-bag fill)");
        } else {
            SPDLOG_ERROR("Writing Spoiler Log Failed (paired world)");
        }
    }
    if (languageGuard) {
        gSaveContext.language = priorLanguage;
    }
    fflush(stderr);
    return 0;
}

extern "C" int OoT_ComboLogic_WritingSingleBagSpoiler(void) {
    return sWritingSingleBagSpoiler ? 1 : 0;
}

/** 1 while OoT's remainder hints the paired world whose crossings the store holds
 *  (see sHintingPairedRemainder); hints.cpp reads the store only then. */
extern "C" int OoT_ComboLogic_HintingPairedRemainder(void) {
    return sHintingPairedRemainder ? 1 : 0;
}

/** TEST BRIDGE (#575 H3a; ComboSingleBag D2): hold the gate above open (1) or
 *  shut (0) so a lock can build one hint the way the remainder's pass builds it,
 *  over the world the store describes. The lock shuts it again before P5. */
extern "C" void OoT_ComboLogic_TestSetHintingPairedRemainder(int on) {
    sHintingPairedRemainder = on != 0;
}

/** TEST BRIDGE (#575 H3b; ComboSingleBag D2): hold the paired spoiler's gate open
 *  (1) or shut (0), as step 5 above holds it around SpoilerLog_Write, so a lock can
 *  render one hint's spoiler entry the way the paired creation writes it, with the
 *  remainder's gate already shut. The lock shuts it again before P5. */
extern "C" void OoT_ComboLogic_TestSetWritingSingleBagSpoiler(int on) {
    sWritingSingleBagSpoiler = on != 0;
}

/** The sweep's own world-pickup shape (#1600 step 7), restated from the type lists, not asked of the engine. */
static bool OoTSweepWorldShape(RandomizerCheck rc, const Rando::Location& loc) {
    // Dampe's paid tour, the pond's loach, the creation gives and the end of the game.
    if (rc == RC_GRAVEYARD_DAMPE_GRAVEDIGGING_TOUR || rc == RC_LH_HYRULE_LOACH || rc == RC_LINKS_POCKET ||
        rc == RC_HC_ZELDAS_LETTER || rc == RC_HC_MALON_EGG || rc == RC_TOT_MASTER_SWORD || rc == RC_GANON ||
        rc == RC_TRIFORCE_COMPLETED) {
        return false;
    }
    switch (loc.GetRCType()) {
        case RCTYPE_SKULL_TOKEN:
        case RCTYPE_COW:
        case RCTYPE_GF_KEY:
        case RCTYPE_POT:
        case RCTYPE_CRATE:
        case RCTYPE_NLCRATE:
        case RCTYPE_SMALL_CRATE:
        case RCTYPE_TREE:
        case RCTYPE_NLTREE:
        case RCTYPE_BUSH:
        case RCTYPE_BEEHIVE:
        case RCTYPE_FREESTANDING:
        case RCTYPE_FOUNTAIN_FAIRY:
        case RCTYPE_STONE_FAIRY:
        case RCTYPE_BEAN_FAIRY:
        case RCTYPE_SONG_FAIRY:
        case RCTYPE_GRASS:
        case RCTYPE_BUTTERFLY_FAIRY:
        case RCTYPE_WONDER_ITEM:
        case RCTYPE_ICICLE:
        case RCTYPE_RED_ICE:
        case RCTYPE_ROCK:
        case RCTYPE_BOULDER:
            return true;
        case RCTYPE_FISH:
            return loc.GetScene() != SCENE_FISHING_POND;
        case RCTYPE_STANDARD:
        case RCTYPE_MAP:
        case RCTYPE_COMPASS:
        case RCTYPE_SMALL_KEY:
        case RCTYPE_BOSS_KEY:
        case RCTYPE_GANON_BOSS_KEY:
        case RCTYPE_BOSS_HEART_OR_OTHER_REWARD:
            return loc.GetActorID() == ACTOR_EN_ITEM00 || loc.GetActorID() == ACTOR_ITEM_B_HEART;
        default:
            return false;
    }
}

/**
 * TEST BRIDGE (combo-single-bag; PR #743 review): sweep EVERY OoT location through
 * the ABI-5 foreign-host predicate, by category, from facts the predicate does not
 * share a line with where possible. The combo-single-bag row's own host assertion
 * asks the same predicate the fill filtered on, so it cannot see the predicate
 * itself loosen; this can. Categories:
 *   [0] RCTYPE_SHOP rows, the plain shop shelves (#800 pass 1): each must be
 *       ACCEPTED, and each must be an ACTOR_EN_GIRLA row, the actor whose draw
 *       and buy flow the shelf relies on (not IsShop(), which tells scenes,
 *       not actors; Kakariko's bazaar is tabled under SCENE_TEST01, see
 *       Randomizer::IdentifyShopItem);
 *   [1] RCTYPE_SCRUB rows, the Business Scrubs (#800 pass 2): each must be
 *       ACCEPTED, and each must be an ACTOR_EN_DNS row, the actor whose sale
 *       sets the RandomizerInf flag the drain's foreign branch is queued by;
 *   [2] RCTYPE_MERCHANT rows, the merchants (#800 pass 2): each must be
 *       ACCEPTED, and each must be collected by a RandomizerInf flag, the flag
 *       its sale sets and the drain's foreign branch is queued by (a merchant
 *       the predicate does not name, such as a new upstream row whose give
 *       path nobody traced, fails here);
 *   [7] the treasure chest game's REWARD (#800 pass 2): every row of the
 *       chest-game room (SCENE_TREASURE_BOX_SHOP) that is an ACTOR_EN_BOX chest
 *       and not an RCTYPE_CHEST_GAME row must be ACCEPTED, and must be collected
 *       by an ItemGetInf flag, a save flag the room never resets (on every play
 *       it clears only its chests' scene flags and its key count, and not even
 *       those under Shuffle Chest Minigame);
 * and each of these must be REJECTED:
 *   [3] RCTYPE_CHEST_GAME rows (the room chests and the shopkeeper's paid item:
 *       their give paths are untraced for a crossing, #1364 / #1530),
 *   [4] every location whose NAME says shop, bazaar or chest game and whose
 *       actor is not ACTOR_EN_GIRLA and which is not a merchant of [2] or the
 *       reward of [7] (a shop-ish check that is not a shelf, told apart by
 *       name and actor rather than by the type tag; "Granny's Shop" is a
 *       merchant, "Treasure Chest Game Reward" the reward),
 *   [5] every location whose actor is not ACTOR_EN_BOX and which is not a shelf
 *       of [0], a scrub of [1] or a merchant of [2], and every location in a
 *       shop scene (IsShop()) that is not a shelf.
 * [6] counts the ACCEPTED rows, which must all be ACTOR_EN_BOX chests, shelves
 * of [0], scrubs of [1] or merchants of [2]; the chests among them are the
 * non-vacuity half of [3]-[5] (the caller asserts more rows are accepted than
 * [0], [1], [2] and [7] hold).
 * The world pickups (#1600 step 7), restated here by shape rather than asked of
 * the engine (OoTSweepWorldShape): the 23 world types, a fish outside the
 * fishing pond, and a collectible-family row (STANDARD, map, compass, small,
 * boss or Ganon's boss key, boss heart) on ACTOR_EN_ITEM00 or ACTOR_ITEM_B_HEART,
 * less Dampe's digging tour, the loach and the creation and end-of-game rows.
 * Each must be ACCEPTED, at least one must be seen, and they are left out of
 * [4], [5] and [6] (a pot "Near Bazaar", the wonder spot in the Kokiri Shop): those
 * describe the other host classes, and [6]'s chest count stays a chest count. No
 * slot counts them: the caller's array holds 8.
 *
 * @param outCounts 8 ints: the rows seen per category.
 * @return the number of rows the predicate answered against its category.
 */
extern "C" int OoT_ComboLogic_TestSweepForeignHostRule(int* outCounts) {
    for (int i = 0; i < 8; ++i) {
        outCounts[i] = 0;
    }
    int violations = 0;
    int worldRows = 0;
    // #1542: the categories below are production's. A song-host override left set
    // by an earlier row would move the song checks, so it is a violation. Since
    // S3 the twelve song checks are their own category (not counted): each must
    // answer exactly the pure verdict for the frozen Shuffle Songs and Skip Child
    // Zelda (accepted under Song Locations, Impa only without Skip Child Zelda),
    // and is left out of [5] and [6], which describe the other host classes.
    if (Combo_SongHostsTestOverride() >= 0) {
        fprintf(stderr,
                "[OoT/ComboLogic] host-rule sweep: the song-host test override is %d, not cleared; an earlier row "
                "left Combo_SongHostsForceForTest set (#1542 S0)\n",
                Combo_SongHostsTestOverride());
        violations++;
    }
    for (int c = 1; c < (int)RC_MAX; ++c) {
        const RandomizerCheck rc = (RandomizerCheck)c;
        if (!OoTComboLogicIsRealCheck(rc)) {
            continue;
        }
        Rando::Location* loc = Rando::StaticData::GetLocation(rc);
        const bool accepted = OoT_ComboLogic_HostAcceptsForeign(nullptr, (uint16_t)c) != 0;
        const RandomizerCheckType type = loc->GetRCType();
        const std::string& name = loc->GetName();
        if (const int song = OoT_SongCheckIndex(rc); song >= 0) {
            const auto sweepCtx = Rando::Context::GetInstance();
            const bool want =
                sweepCtx != nullptr &&
                Combo_SongCheckAcceptsForeign(song, OoT_Combo_FrozenShuffleSongs(),
                                              sweepCtx->GetOption(RSK_SKIP_CHILD_ZELDA).Get() != 0 ||
                                                  (sweepCtx->GetOption(RSK_STARTING_ZELDAS_LETTER).Get() != 0 &&
                                                   sweepCtx->GetOption(RSK_SHUFFLE_ZELDAS_LETTER).Get() == 0));
            if (accepted != want) {
                fprintf(stderr,
                        "[OoT/ComboLogic] host-rule sweep: song check '%s' (check %d) is %s, the pure verdict for the "
                        "frozen songs value %u says %s (#1542)\n",
                        name.c_str(), c, accepted ? "accepted" : "REJECTED", (unsigned)OoT_Combo_FrozenShuffleSongs(),
                        want ? "accepted" : "rejected");
                violations++;
            }
            continue;
        }
        if (OoTSweepWorldShape(rc, *loc)) {
            worldRows++;
            if (!accepted) {
                fprintf(stderr,
                        "[OoT/ComboLogic] host-rule sweep: world pickup '%s' (check %d, type %d, actor %d) is "
                        "REJECTED; every world pickup must be accepted (#1600 step 7)\n",
                        name.c_str(), c, (int)type, (int)loc->GetActorID());
                violations++;
            }
            continue;
        }
        const bool shelf = type == RCTYPE_SHOP;
        if (shelf) {
            outCounts[0]++;
            if (!accepted || loc->GetActorID() != ACTOR_EN_GIRLA) {
                fprintf(stderr,
                        "[OoT/ComboLogic] host-rule sweep: shop shelf '%s' (check %d) is %s (actor %d); every plain "
                        "shelf must be an accepted EN_GIRLA row (#800)\n",
                        name.c_str(), c, accepted ? "accepted" : "REJECTED", (int)loc->GetActorID());
                violations++;
            }
        }
        const bool scrub = type == RCTYPE_SCRUB;
        if (scrub) {
            outCounts[1]++;
            if (!accepted || loc->GetActorID() != ACTOR_EN_DNS) {
                fprintf(stderr,
                        "[OoT/ComboLogic] host-rule sweep: Business Scrub '%s' (check %d) is %s (actor %d); every "
                        "scrub must be an accepted EN_DNS row (#800 pass 2)\n",
                        name.c_str(), c, accepted ? "accepted" : "REJECTED", (int)loc->GetActorID());
                violations++;
            }
        }
        const bool merchant = type == RCTYPE_MERCHANT;
        if (merchant) {
            outCounts[2]++;
            if (!accepted || loc->GetCollectionCheck().type != SPOILER_CHK_RANDOMIZER_INF) {
                fprintf(stderr,
                        "[OoT/ComboLogic] host-rule sweep: merchant '%s' (check %d) is %s (collection type %d); "
                        "every merchant must be an accepted row collected by a RandomizerInf flag (#800 pass 2)\n",
                        name.c_str(), c, accepted ? "accepted" : "REJECTED", (int)loc->GetCollectionCheck().type);
                violations++;
            }
        }
        const bool chestGameReward = loc->GetScene() == SCENE_TREASURE_BOX_SHOP && type != RCTYPE_CHEST_GAME &&
                                     loc->GetActorID() == ACTOR_EN_BOX;
        if (chestGameReward) {
            outCounts[7]++;
            if (!accepted || loc->GetCollectionCheck().type != SPOILER_CHK_ITEM_GET_INF) {
                fprintf(stderr,
                        "[OoT/ComboLogic] host-rule sweep: chest-game reward '%s' (check %d) is %s (collection type "
                        "%d); the treasure chest game's reward must be an accepted row collected by an ItemGetInf "
                        "flag (#800 pass 2)\n",
                        name.c_str(), c, accepted ? "accepted" : "REJECTED", (int)loc->GetCollectionCheck().type);
                violations++;
            }
        }
        const bool rejectedCategories[3] = {
            type == RCTYPE_CHEST_GAME,
            (name.find("Shop") != std::string::npos || name.find("Bazaar") != std::string::npos ||
             name.find("Chest Game") != std::string::npos) &&
                loc->GetActorID() != ACTOR_EN_GIRLA && !merchant && !chestGameReward,
            !shelf && ((!scrub && !merchant && loc->GetActorID() != ACTOR_EN_BOX) || loc->IsShop()),
        };
        for (int k = 0; k < 3; ++k) {
            if (!rejectedCategories[k]) {
                continue;
            }
            outCounts[k + 3]++;
            if (accepted) {
                fprintf(stderr, "[OoT/ComboLogic] host-rule sweep: '%s' (check %d) is accepted but is category %d\n",
                        name.c_str(), c, k + 3);
                violations++;
            }
        }
        if (accepted) {
            outCounts[6]++;
            if (!shelf && !scrub && !merchant && loc->GetActorID() != ACTOR_EN_BOX) {
                fprintf(stderr,
                        "[OoT/ComboLogic] host-rule sweep: '%s' (check %d) is accepted but is neither a chest, "
                        "a shelf, a scrub nor a merchant\n",
                        name.c_str(), c);
                violations++;
            }
        }
    }
    if (worldRows == 0) {
        fprintf(stderr, "[OoT/ComboLogic] host-rule sweep: no world pickup was seen, so the world rule proves "
                        "nothing (#1600 step 7)\n");
        violations++;
    }
    return violations;
}

// ---------------------------------------------------------------------------
// TEST BRIDGES (song-check-tables, #1542 S0; ROM-free). Static facts, the REAL
// predicate and a scoped Rando context with OoT's two frozen options set, so the
// row can restate today's host rule from facts the predicate does not share and
// ask both engines' song-host answers under chosen frozen values.
// ---------------------------------------------------------------------------

/** The static location table, filled when OoT's bring-up has not run (a ROM-free
 *  process), as TrackerAdapterSingleExe.cpp fills it. Needs no Rando context.
 *  @return 0 when the table is ready afterwards, -1 otherwise. */
extern "C" int OoT_ComboLogic_TestEnsureLocationTable(void) {
    if (Rando::StaticData::GetLocation(RC_KF_KOKIRI_SWORD_CHEST)->GetName().empty()) {
        Rando::StaticData::InitLocationTable();
    }
    return Rando::StaticData::GetLocation(RC_SONG_FROM_SARIA)->GetRandomizerCheck() == RC_SONG_FROM_SARIA ? 0 : -1;
}

/** The RsbsSongCheck index of `rc`, or -1 (OoT_SongCheckIndex). */
extern "C" int OoT_ComboLogic_TestSongCheckIndex(uint16_t rc) {
    return OoT_SongCheckIndex((RandomizerCheck)rc);
}

/** The REAL ABI-5 predicate, as the coordinator asks it. */
extern "C" int OoT_ComboLogic_TestHostAcceptsForeign(uint16_t rc) {
    return OoT_ComboLogic_HostAcceptsForeign(nullptr, rc);
}

// #1600 step 6: the reason table, read-only (row OoTHostReasons).

/** The reason of `rc` (an OoTHostReason as an int), as the predicate reads it:
 *  DENY_UNKNOWN_ROW for any id that is not a real row. */
extern "C" int OoT_ComboLogic_TestHostReason(uint16_t rc) {
    return (int)OoTHostReasonOf((RandomizerCheck)rc);
}

/** The reason of check `rc` classified afresh from its live row, past the cached
 *  table (DENY_UNKNOWN_ROW outside the table). */
extern "C" int OoT_ComboLogic_TestHostReasonUncached(uint16_t rc) {
    const RandomizerCheck check = (RandomizerCheck)rc;
    return (int)(OoTComboLogicIsRealCheck(check) ? OoTHostReasonClassify(check, *Rando::StaticData::GetLocation(check))
                                                 : OOT_HOST_DENY_UNKNOWN_ROW);
}

/** The name of reason `reason` ("OK", "DENY_WORLD_PICKUP", ...), NULL past the last. */
extern "C" const char* OoT_ComboLogic_TestHostReasonName(int reason) {
    return reason >= 0 && reason < (int)OOT_HOST_REASON_COUNT ? kOoTHostReasonNames[reason] : nullptr;
}

/** The classifier on a made-up row: check `rc` with the type, actor and scene
 *  given (the scene must be one GetAreaFromScene knows). Builds nothing into the
 *  table. */
extern "C" int OoT_ComboLogic_TestHostReasonForShape(uint16_t rc, int type, int actor, int scene) {
    const Rando::Location probe =
        Rando::Location::Base((RandomizerCheck)rc, RCQUEST_BOTH, (RandomizerCheckType)type, (ActorID)actor,
                              (SceneID)scene, 0, "Host reason probe", RHT_NONE, RG_NONE);
    return (int)OoTHostReasonClassify((RandomizerCheck)rc, probe);
}

/**
 * The static facts today's host rule is written in, for `rc`, read off the
 * location table and not through the predicate. outFacts[4]:
 *   [0] type: 1 RCTYPE_SHOP, 2 RCTYPE_SCRUB, 3 RCTYPE_MERCHANT, 4
 *       RCTYPE_CHEST_GAME, 5 RCTYPE_SONG_LOCATION, 0 any other;
 *   [1] actor: 1 ACTOR_EN_GIRLA, 2 ACTOR_EN_DNS, 3 ACTOR_EN_BOX, 0 any other;
 *   [2] Location::IsShop();
 *   [3] the scene is SCENE_TREASURE_BOX_SHOP.
 * @return 1 for a real row, 0 otherwise (outFacts untouched).
 */
extern "C" int OoT_ComboLogic_TestHostFacts(uint16_t hostCheck, int* outFacts) {
    const RandomizerCheck rc = (RandomizerCheck)hostCheck;
    if (!OoTComboLogicIsRealCheck(rc)) {
        return 0;
    }
    Rando::Location* loc = Rando::StaticData::GetLocation(rc);
    const RandomizerCheckType type = loc->GetRCType();
    outFacts[0] = type == RCTYPE_SHOP            ? 1
                  : type == RCTYPE_SCRUB         ? 2
                  : type == RCTYPE_MERCHANT      ? 3
                  : type == RCTYPE_CHEST_GAME    ? 4
                  : type == RCTYPE_SONG_LOCATION ? 5
                                                 : 0;
    const ActorID actor = loc->GetActorID();
    outFacts[1] = actor == ACTOR_EN_GIRLA ? 1 : actor == ACTOR_EN_DNS ? 2 : actor == ACTOR_EN_BOX ? 3 : 0;
    outFacts[2] = loc->IsShop() ? 1 : 0;
    outFacts[3] = loc->GetScene() == SCENE_TREASURE_BOX_SHOP ? 1 : 0;
    return 1;
}

/** Is check `rc` a world pickup that hosts an MM item (#1600 step 7, Flip W)?
 *  Static (the reason table); 0 for any id that is not a real row. Read by the
 *  golden digests' world-pickup crossing count (mm_rando_gen_test.cpp). */
extern "C" int OoT_ComboLogic_HostIsWorldPickup(uint16_t rc) {
    return OoTHostIsWorldPickup((RandomizerCheck)rc) ? 1 : 0;
}

/** The enumerator spelling of an OoT check type, for the test bridge below; a
 *  type added upstream reads "?" until it is listed here. */
static const char* OoTCheckTypeSpelling(RandomizerCheckType type) {
    switch (type) {
        case RCTYPE_STANDARD:
            return "RCTYPE_STANDARD";
        case RCTYPE_SKULL_TOKEN:
            return "RCTYPE_SKULL_TOKEN";
        case RCTYPE_COW:
            return "RCTYPE_COW";
        case RCTYPE_ADULT_TRADE:
            return "RCTYPE_ADULT_TRADE";
        case RCTYPE_FROG_SONG:
            return "RCTYPE_FROG_SONG";
        case RCTYPE_MAP:
            return "RCTYPE_MAP";
        case RCTYPE_COMPASS:
            return "RCTYPE_COMPASS";
        case RCTYPE_SMALL_KEY:
            return "RCTYPE_SMALL_KEY";
        case RCTYPE_GF_KEY:
            return "RCTYPE_GF_KEY";
        case RCTYPE_BOSS_KEY:
            return "RCTYPE_BOSS_KEY";
        case RCTYPE_GANON_BOSS_KEY:
            return "RCTYPE_GANON_BOSS_KEY";
        case RCTYPE_SHOP:
            return "RCTYPE_SHOP";
        case RCTYPE_SCRUB:
            return "RCTYPE_SCRUB";
        case RCTYPE_MERCHANT:
            return "RCTYPE_MERCHANT";
        case RCTYPE_CHEST_GAME:
            return "RCTYPE_CHEST_GAME";
        case RCTYPE_LINKS_POCKET:
            return "RCTYPE_LINKS_POCKET";
        case RCTYPE_GOSSIP_STONE:
            return "RCTYPE_GOSSIP_STONE";
        case RCTYPE_STATIC_HINT:
            return "RCTYPE_STATIC_HINT";
        case RCTYPE_SONG_LOCATION:
            return "RCTYPE_SONG_LOCATION";
        case RCTYPE_BOSS_HEART_OR_OTHER_REWARD:
            return "RCTYPE_BOSS_HEART_OR_OTHER_REWARD";
        case RCTYPE_POT:
            return "RCTYPE_POT";
        case RCTYPE_CRATE:
            return "RCTYPE_CRATE";
        case RCTYPE_NLCRATE:
            return "RCTYPE_NLCRATE";
        case RCTYPE_SMALL_CRATE:
            return "RCTYPE_SMALL_CRATE";
        case RCTYPE_TREE:
            return "RCTYPE_TREE";
        case RCTYPE_NLTREE:
            return "RCTYPE_NLTREE";
        case RCTYPE_BUSH:
            return "RCTYPE_BUSH";
        case RCTYPE_DUNGEON_REWARD:
            return "RCTYPE_DUNGEON_REWARD";
        case RCTYPE_OCARINA:
            return "RCTYPE_OCARINA";
        case RCTYPE_BEEHIVE:
            return "RCTYPE_BEEHIVE";
        case RCTYPE_FISH:
            return "RCTYPE_FISH";
        case RCTYPE_FREESTANDING:
            return "RCTYPE_FREESTANDING";
        case RCTYPE_FOUNTAIN_FAIRY:
            return "RCTYPE_FOUNTAIN_FAIRY";
        case RCTYPE_STONE_FAIRY:
            return "RCTYPE_STONE_FAIRY";
        case RCTYPE_BEAN_FAIRY:
            return "RCTYPE_BEAN_FAIRY";
        case RCTYPE_SONG_FAIRY:
            return "RCTYPE_SONG_FAIRY";
        case RCTYPE_GRASS:
            return "RCTYPE_GRASS";
        case RCTYPE_BUTTERFLY_FAIRY:
            return "RCTYPE_BUTTERFLY_FAIRY";
        case RCTYPE_SILVER:
            return "RCTYPE_SILVER";
        case RCTYPE_WONDER_ITEM:
            return "RCTYPE_WONDER_ITEM";
        case RCTYPE_ICICLE:
            return "RCTYPE_ICICLE";
        case RCTYPE_RED_ICE:
            return "RCTYPE_RED_ICE";
        case RCTYPE_ROCK:
            return "RCTYPE_ROCK";
        case RCTYPE_BOULDER:
            return "RCTYPE_BOULDER";
        default:
            return "?";
    }
}

/**
 * TEST BRIDGE (#1600 step 7), read-only: the shape facts step 7's world rule is
 * written in, for `rc`, read off the location table and not through the
 * predicate. A separate bridge, so OoT_ComboLogic_TestHostFacts keeps its
 * four-slot contract (both of its callers pass int facts[4]).
 *   outTypeName: the row's RandomizerCheckType, spelled as its enumerator;
 *   outPickupActor: 1 ACTOR_EN_ITEM00, 2 ACTOR_ITEM_B_HEART, 0 any other;
 *   outPondScene: the scene is SCENE_FISHING_POND.
 * @return 1 for a real row, 0 otherwise (outputs untouched).
 */
extern "C" int OoT_ComboLogic_TestHostShape(uint16_t hostCheck, const char** outTypeName, int* outPickupActor,
                                            int* outPondScene) {
    const RandomizerCheck rc = (RandomizerCheck)hostCheck;
    if (!OoTComboLogicIsRealCheck(rc)) {
        return 0;
    }
    Rando::Location* loc = Rando::StaticData::GetLocation(rc);
    const ActorID actor = loc->GetActorID();
    if (outTypeName != nullptr) {
        *outTypeName = OoTCheckTypeSpelling(loc->GetRCType());
    }
    if (outPickupActor != nullptr) {
        *outPickupActor = actor == ACTOR_EN_ITEM00 ? 1 : actor == ACTOR_ITEM_B_HEART ? 2 : 0;
    }
    if (outPondScene != nullptr) {
        *outPondScene = loc->GetScene() == SCENE_FISHING_POND ? 1 : 0;
    }
    return 1;
}

/** The location's short name as the table holds it (Location::GetShortName,
 *  the name its row is written with), NULL for a row that is not real. Static
 *  storage: the table outlives every context. */
extern "C" const char* OoT_ComboLogic_TestCheckName(uint16_t hostCheck) {
    const RandomizerCheck rc = (RandomizerCheck)hostCheck;
    if (!OoTComboLogicIsRealCheck(rc)) {
        return nullptr;
    }
    return Rando::StaticData::GetLocation(rc)->GetShortName().c_str();
}

namespace {
// The scoped context of OoT_ComboLogic_TestHoldSongContext: the instance held,
// whether this bridge created it, and the options it overwrote.
std::shared_ptr<Rando::Context> sS0SongHostHeldCtx;
bool sS0SongHostCreatedCtx = false;
uint8_t sS0SongHostPriorSongs = 0;
uint8_t sS0SongHostPriorSkip = 0;
uint8_t sS0SongHostPriorLetter = 0;
uint8_t sS0SongHostPriorChestGame = 0;
uint8_t sS0SongHostPriorSilver = 0;
} // namespace

/** Release what OoT_ComboLogic_TestHoldSongContext holds: the options put
 *  back on a context that existed before, or the context it created dropped (its
 *  Logic back-edge was broken at creation, so the last owner frees it, as
 *  OoT_ComboLogic_TestEnsureItemTableTransient's instance is freed). Idempotent. */
extern "C" void OoT_ComboLogic_TestReleaseSongContext(void) {
    if (sS0SongHostHeldCtx == nullptr) {
        return;
    }
    if (!sS0SongHostCreatedCtx) {
        sS0SongHostHeldCtx->GetOption(RSK_SHUFFLE_SONGS).Set(sS0SongHostPriorSongs);
        sS0SongHostHeldCtx->GetOption(RSK_SKIP_CHILD_ZELDA).Set(sS0SongHostPriorSkip);
        sS0SongHostHeldCtx->GetOption(RSK_STARTING_ZELDAS_LETTER).Set(sS0SongHostPriorLetter);
        sS0SongHostHeldCtx->GetOption(RSK_SHUFFLE_CHEST_MINIGAME).Set(sS0SongHostPriorChestGame);
        sS0SongHostHeldCtx->GetOption(RSK_SHUFFLE_SILVER).Set(sS0SongHostPriorSilver);
    }
    sS0SongHostHeldCtx.reset();
    sS0SongHostCreatedCtx = false;
}

/** Hold a Rando context whose frozen RSK_SHUFFLE_SONGS is `songs` and
 *  RSK_SKIP_CHILD_ZELDA is `skipChildZelda`, until the release: the live one with
 *  its options overwritten, or a transient one when none exists. Releases
 *  any earlier hold first. @return 0 on success, -1 when no context could be made. */
extern "C" int OoT_ComboLogic_TestHoldSongContext(int songs, int skipChildZelda) {
    OoT_ComboLogic_TestReleaseSongContext();
    std::shared_ptr<Rando::Context> ctx = Rando::Context::GetInstance();
    bool created = false;
    if (ctx == nullptr) {
        ctx = Rando::Context::CreateInstance();
        if (ctx == nullptr) {
            return -1;
        }
        ctx->GetLogic()->SetContext(nullptr);
        created = true;
    }
    sS0SongHostCreatedCtx = created;
    sS0SongHostPriorSongs = ctx->GetOption(RSK_SHUFFLE_SONGS).Get();
    sS0SongHostPriorSkip = ctx->GetOption(RSK_SKIP_CHILD_ZELDA).Get();
    sS0SongHostPriorLetter = ctx->GetOption(RSK_STARTING_ZELDAS_LETTER).Get();
    sS0SongHostPriorChestGame = ctx->GetOption(RSK_SHUFFLE_CHEST_MINIGAME).Get();
    sS0SongHostPriorSilver = ctx->GetOption(RSK_SHUFFLE_SILVER).Get();
    ctx->GetOption(RSK_SHUFFLE_SONGS).Set((uint8_t)songs);
    ctx->GetOption(RSK_SKIP_CHILD_ZELDA).Set((uint8_t)skipChildZelda);
    // #1404: an unshuffled starting letter also skips child Zelda (the host rule
    // above), so the held context starts without one; `skipChildZelda` decides.
    ctx->GetOption(RSK_STARTING_ZELDAS_LETTER).Set(0);
    // #1530: song-pool table checks assert default non-song hostGroups/row masks,
    // so hold both home-only shuffles off until release.
    ctx->GetOption(RSK_SHUFFLE_CHEST_MINIGAME).Set(RO_GENERIC_OFF);
    ctx->GetOption(RSK_SHUFFLE_SILVER).Set(RO_SHUFFLE_SILVER_OFF);
    sS0SongHostHeldCtx = ctx;
    return 0;
}

/** 1 while a Rando context exists (a ROM-free row checks it leaves none behind). */
extern "C" int OoT_ComboLogic_TestRandoContextExists(void) {
    return Rando::Context::GetInstance() != nullptr ? 1 : 0;
}

/** TEST BRIDGE (#1542): 1 when OoT item `id` is a song (ITEMTYPE_SONG, the separate
 *  Song of Soaring (OoT) included), read off the static item table; 0 otherwise. */
extern "C" int OoT_ComboLogic_TestIsSongItem(uint16_t id) {
    if (id == (uint16_t)RG_NONE || id >= (uint16_t)RG_MAX || !OoTComboLogicIsRealItem((RandomizerGet)id)) {
        return 0;
    }
    return Rando::StaticData::RetrieveItem((RandomizerGet)id).GetItemType() == ITEMTYPE_SONG ? 1 : 0;
}

/** TEST BRIDGE (#1542, SongPoolUnionWorld): what OoT's twelve song checks hold in a
 *  finished paired world: an OoT song (`outSongs`), a crossing (the crossing store)
 *  that is an MM song (`outCrossedSongs`), a junk-set item
 *  (OoT_ComboLogic_SongCheckJunkRow, `outJunk`), or anything else (`outOther`, each
 *  printed); and whether Link's Pocket holds a song (`outPocketSong`). */
extern "C" void OoT_ComboLogic_TestSongCheckContents(int* outSongs, int* outCrossedSongs, int* outJunk, int* outOther,
                                                     int* outPocketSong) {
    int songs = 0;
    int crossed = 0;
    int junk = 0;
    int other = 0;
    int pocket = 0;
    const auto ctx = Rando::Context::GetInstance();
    for (int i = 1; ctx != nullptr && i < (int)RC_MAX; ++i) {
        const RandomizerCheck rc = (RandomizerCheck)i;
        if (OoT_SongCheckIndex(rc) < 0) {
            continue;
        }
        const SharedItem* crossing = Combo_Crossings_Lookup(GAME_OOT, (uint16_t)rc);
        if (crossing != nullptr) {
            if (crossing->originGame == (uint8_t)GAME_MM && MM_ComboLogic_IsPairSongItem(crossing->id)) {
                crossed++;
            } else {
                other++;
                printf("[TEST]   OoT song check %d holds the crossing %u:%u, no MM song\n", i,
                       (unsigned)crossing->originGame, (unsigned)crossing->id);
            }
            continue;
        }
        const RandomizerGet placed = ctx->GetItemLocation(rc)->GetPlacedRandomizerGet();
        if (OoT_ComboLogic_TestIsSongItem((uint16_t)placed) != 0) {
            songs++;
        } else if (OoT_ComboLogic_SongCheckJunkRow((uint16_t)placed) != 0) {
            junk++;
        } else {
            other++;
            printf("[TEST]   OoT song check %d holds item %d, neither a song nor junk\n", i, (int)placed);
        }
    }
    if (ctx != nullptr) {
        pocket =
            OoT_ComboLogic_TestIsSongItem((uint16_t)ctx->GetItemLocation(RC_LINKS_POCKET)->GetPlacedRandomizerGet());
    }
    *outSongs = songs;
    *outCrossedSongs = crossed;
    *outJunk = junk;
    *outOther = other;
    *outPocketSong = pocket;
}

/** TEST BRIDGE (#1542, SongCheckTables (j)): OoT_ComboLogic_PoolRowConfineMasks
 *  over every real OoT item id: how many are songs (`outSongs`), how many got the
 *  wide song group (`outWide`), and how many got any other answer than "wide iff a
 *  song" while `expectUnion`, or anything but 0 otherwise (`outWrong`). */
extern "C" void OoT_ComboLogic_TestSongRowMasks(int expectUnion, int* outSongs, int* outWide, int* outWrong) {
    int songs = 0;
    int wide = 0;
    int wrong = 0;
    for (int i = 1; i < (int)RG_MAX; ++i) {
        const uint16_t id = (uint16_t)i;
        if (!OoTComboLogicIsRealItem((RandomizerGet)i)) {
            continue;
        }
        uint32_t mask = 0u;
        (void)OoT_ComboLogic_PoolRowConfineMasks(&id, 1, &mask);
        const bool song = OoT_ComboLogic_TestIsSongItem(id) != 0;
        songs += song ? 1 : 0;
        wide += (mask == RSBS_COMBO_GROUP_SONG_LOCATIONS) ? 1 : 0;
        const uint32_t want = (expectUnion != 0 && song) ? RSBS_COMBO_GROUP_SONG_LOCATIONS : 0u;
        wrong += (mask != want) ? 1 : 0;
    }
    *outSongs = songs;
    *outWide = wide;
    *outWrong = wrong;
}

/** TEST BRIDGE (combo-single-bag leg G, #800): 1 when `hostCheck` is a plain shop
 *  shelf (an RCTYPE_SHOP row), read off the static table, not the predicate. */
extern "C" int OoT_ComboLogic_TestIsShopShelf(uint16_t hostCheck) {
    const RandomizerCheck rc = (RandomizerCheck)hostCheck;
    if (!OoTComboLogicIsRealCheck(rc)) {
        return 0;
    }
    return Rando::StaticData::GetLocation(rc)->GetRCType() == RCTYPE_SHOP ? 1 : 0;
}

/** TEST BRIDGE (combo-single-bag leg G, #800 pass 2): 1 when `hostCheck` is a
 *  Business Scrub (an RCTYPE_SCRUB row), read off the static table, not the
 *  predicate. */
extern "C" int OoT_ComboLogic_TestIsScrub(uint16_t hostCheck) {
    const RandomizerCheck rc = (RandomizerCheck)hostCheck;
    if (!OoTComboLogicIsRealCheck(rc)) {
        return 0;
    }
    return Rando::StaticData::GetLocation(rc)->GetRCType() == RCTYPE_SCRUB ? 1 : 0;
}

/** TEST BRIDGE (combo-single-bag leg G, #800 pass 2): 1 when `hostCheck` is a
 *  merchant (an RCTYPE_MERCHANT row: the bean salesman, Medigoron, Granny's
 *  Shop, the carpet salesman), read off the static table, not the predicate. */
extern "C" int OoT_ComboLogic_TestIsMerchant(uint16_t hostCheck) {
    const RandomizerCheck rc = (RandomizerCheck)hostCheck;
    if (!OoTComboLogicIsRealCheck(rc)) {
        return 0;
    }
    return Rando::StaticData::GetLocation(rc)->GetRCType() == RCTYPE_MERCHANT ? 1 : 0;
}

/** TEST BRIDGE (combo-single-bag leg G, #800 pass 2): OoT's merchant checks (the
 *  RCTYPE_MERCHANT rows of the static table), up to `cap` of them into `out`.
 *  Returns how many there are. */
extern "C" int OoT_ComboLogic_TestMerchantChecks(uint16_t* out, int cap) {
    const std::vector<RandomizerCheck> merchants = Rando::StaticData::GetMerchantLocations();
    for (int i = 0; i < (int)merchants.size() && i < cap; i++) {
        out[i] = (uint16_t)merchants[i];
    }
    return (int)merchants.size();
}

/** TEST BRIDGE (combo-single-bag): OoT hosts the fill considers that hold nothing. */
extern "C" int OoT_ComboLogic_TestEmptyHostCount(void) {
    return OoTComboLogicReady() ? (int)GetAllEmptyLocations().size() : -1;
}

/** TEST BRIDGE (combo-single-bag): OoT locations holding an ice trap. */
extern "C" int OoT_ComboLogic_TestCountIceTraps(void) {
    auto ctx = Rando::Context::GetInstance();
    if (ctx == nullptr) {
        return -1;
    }
    int count = 0;
    for (const RandomizerCheck rc : ctx->allLocations) {
        Rando::ItemLocation* il = ctx->GetItemLocation(rc);
        count += (il != nullptr && il->GetPlacedRandomizerGet() == RG_ICE_TRAP) ? 1 : 0;
    }
    return count;
}

/**
 * TEST BRIDGE (redship tier; src/common/tests/test_named_items.h): the same
 * bring-up as OoT_ComboLogic_TestEnsureItemTable below, but a Context it had to
 * create for InitItemTable is RELEASED again, so the process is left exactly as
 * it was apart from the filled table. InitItemTable only dereferences the
 * Context to reach its Logic (item_list.cpp) and keeps nothing, and the table is
 * a static array, so the names outlive the Context.
 *
 * Exists because the ROM-free rows run in ONE process under `--test all`, and
 * some of them (combo-tracker-view's never-booted leg) assert that no heap
 * Rando::Context exists yet: a lock that only wanted an item's NAME must not
 * leave one behind. The Context <-> Logic back-edge is what keeps a created
 * instance alive past its scope; breaking it drops the instance with its last
 * owner.
 *
 * @return 0 when the table is ready afterwards, -1 otherwise.
 */
extern "C" int OoT_ComboLogic_TestEnsureItemTableTransient(void) {
    if (!OoTFillClassTableReady()) {
        if (Rando::Context::GetInstance() == nullptr) {
            std::shared_ptr<Rando::Context> created = Rando::Context::CreateInstance();
            Rando::StaticData::InitItemTable();
            created->GetLogic()->SetContext(nullptr);
        } else {
            Rando::StaticData::InitItemTable();
        }
    }
    return OoTFillClassTableReady() ? 0 : -1;
}

/**
 * TEST BRIDGE (redship tier; src/common/tests/test_shared_items_class.c): bring
 * OoT's item table up in a process that never ran the OTR bring-up — the
 * display-free, ROM-free tier. Mirrors `Rando_HeadlessSeedTest`'s fallback order
 * (a Context first, because InitItemTable reads the context's Logic) and
 * `Rando_InitRegionGraphForTest`'s idempotence: a process whose table already
 * exists is left exactly as it is.
 *
 * @return 0 when the table is ready afterwards, -1 otherwise.
 */
extern "C" int OoT_ComboLogic_TestEnsureItemTable(void) {
    if (!OoTFillClassTableReady()) {
        if (Rando::Context::GetInstance() == nullptr) {
            // The Context <-> Logic shared_ptr back-edge keeps the instance alive
            // past this scope (TrackerAdapterSingleExe.cpp documents the cycle).
            Rando::Context::CreateInstance();
        }
        Rando::StaticData::InitItemTable();
    }
    return OoTFillClassTableReady() ? 0 : -1;
}

/** TEST BRIDGE: OoT's own fill predicate for one id, read directly off the item
 *  table and NOT through the classifier, so the lock can check the classifier's
 *  precedence against it. 1 advancement, 0 not, -1 not a real item row. */
extern "C" int OoT_ComboLogic_TestFillAdvancement(uint16_t id) {
    if (id >= (uint16_t)RG_MAX || !OoTComboLogicIsRealItem((RandomizerGet)id)) {
        return -1;
    }
    return Rando::StaticData::RetrieveItem((RandomizerGet)id).IsAdvancement() ? 1 : 0;
}

// ============================================================================
// THE TRAVEL FACTS' root-exit accessor (#1169 XW9) and its test bridges
// ============================================================================

/**
 * location_access/root.cpp's MM-warp disjunct for song @p song (0 Minuet .. 5
 * Prelude, OoTMM's order): Combo_MMWarpPlay_TravelEdgeOpen over this round's state.
 * False outside a coordinator round, so OoT's own fill, its restricted passes and
 * its entrance validation, which evaluate the same exits, are unchanged; the one
 * exception is the check tracker's second search (#1169 XW11,
 * OoT_ComboLogic_SetTrackerTravel), armed from the frozen world with the frozen
 * record's destinations. The region file adds the child-at-day terms.
 */
extern "C" bool OoT_ComboLogic_MMWarpTravel(int song) {
    if (song < 0 || song >= RSBS_MMWP_SONG_COUNT) {
        return false;
    }
    if (sOoTTravelTestArmed) {
        return Combo_MMWarpPlay_TravelEdgeOpen(sOoTTravelTestInRound, sOoTTravelTestAccepted, song,
                                               sOoTTravelTestDest[song]);
    }
    if (!sInQuery && sOoTTrackerTravel != 0u) {
        // #1169 XW11: the check tracker's second search, never a round's. Not an
        // sOoTTravelEdgeSeen hit: that observable stays a round's.
        return Combo_MMWarpPlay_TravelEdgeOpen(true, sOoTTrackerTravel, song, sOoTTrackerDest[song]);
    }
    const bool open = Combo_MMWarpPlay_TravelEdgeOpen(sInQuery, sOoTTravelAccepted, song, sOoTTravelDest[song]);
    if (open) {
        // combo-warp-travel-rounds: a round's search evaluated this song's root exit
        // with a delivered fact. Never true with every warp-song rule off.
        sOoTTravelEdgeSeen |= 1u << song;
    }
    return open;
}

/**
 * #1169 XW11: arm the check tracker's MM facts @p facts (RSBS_COMBO_TRAVEL_INTO_OOT
 * bits, Combo_TrackerTravel_OoTFactsNow's answer) for the search that follows, and
 * read each song's destination from the frozen warp record
 * (Combo_TrackerTravel_OoTDest), never from the graph; 0 disarms and zeroes them.
 * Only OoT's ComputeAvailableChecks calls it, around its second search.
 */
extern "C" void OoT_ComboLogic_SetTrackerTravel(uint32_t facts) {
    sOoTTrackerTravel = facts & RSBS_COMBO_TRAVEL_INTO_OOT;
    for (int song = 0; song < RSBS_MMWP_SONG_COUNT; ++song) {
        sOoTTrackerDest[song] = sOoTTrackerTravel != 0u ? Combo_TrackerTravel_OoTDest(song) : 0u;
    }
}

/** TEST BRIDGE (tracker-warp-travel): the armed tracker facts, and song @p song's
 *  armed destination into @p outDest (may be NULL; 0 out of range). */
extern "C" uint32_t OoT_ComboLogic_TestTrackerTravel(int song, uint16_t* outDest) {
    if (outDest != nullptr) {
        *outDest = (song >= 0 && song < RSBS_MMWP_SONG_COUNT) ? sOoTTrackerDest[song] : 0u;
    }
    return sOoTTrackerTravel;
}

/** TEST BRIDGE (combo-warp-travel-rounds): the songs (bit i song i) whose root
 *  exit a round's search found open through a delivered MM fact since the last
 *  reset; @p reset 1 clears it after reading. */
extern "C" uint32_t OoT_ComboLogic_TestTravelEdgeSeen(int reset) {
    const uint32_t seen = sOoTTravelEdgeSeen;
    if (reset != 0) {
        sOoTTravelEdgeSeen = 0u;
    }
    return seen;
}

/**
 * TEST BRIDGE (combo-warp-travel-rounds T6, #1169 XW12): CLOSE OoT's crossing for
 * the rounds that follow (@p on 1) or open it again (@p on 0). The crossing is the
 * Happy Mask Shop, and its one authored way in is the Market's exit to
 * RR_MARKET_MASK_SHOP (location_access/overworld/market.cpp). Closing copies that
 * whole Entrance first, then sets its condition false; reopening copy-assigns the
 * saved Entrance back IN PLACE, so the list node and every Entrance* into it
 * (other regions' `entrances`, a reverse, a replacement) stay valid, and no
 * vendored file is edited. 1 when the exit exists and the step took.
 */
extern "C" int OoT_ComboLogic_TestCloseCrossing(int on) {
    static std::unique_ptr<Rando::Entrance> sXw12SavedMaskShopExit;
    Region* market = RegionTable(RR_THE_MARKET);
    Rando::Entrance* exit = market != nullptr ? market->GetExit(RR_MARKET_MASK_SHOP) : nullptr;
    if (exit == nullptr) {
        return 0;
    }
    if (on != 0) {
        if (!sXw12SavedMaskShopExit) {
            sXw12SavedMaskShopExit = std::make_unique<Rando::Entrance>(*exit);
        }
        exit->SetCondition([] { return false; });
        return 1;
    }
    if (sXw12SavedMaskShopExit) {
        *exit = *sXw12SavedMaskShopExit;
        sXw12SavedMaskShopExit.reset();
    }
    return 1;
}

/** TEST BRIDGE (combo-warp-travel-rounds): OoT ids an MM-tree row cannot spell:
 *  0 the Song of Soaring (OoT), 1 the Minuet of Forest; 0 otherwise. */
extern "C" uint16_t OoT_ComboLogic_TestTravelItemId(int which) {
    switch (which) {
        case 0:
            return (uint16_t)RG_SONG_OF_SOARING_OOT;
        case 1:
            return (uint16_t)RG_MINUET_OF_FOREST;
        default:
            return 0u;
    }
}

/** TEST BRIDGE (combo-warp-travel-rounds): the OoT locations of the created world
 *  whose placed item is @p rg, into @p out (up to @p cap); the count, or -1 with no
 *  context. */
extern "C" int OoT_ComboLogic_TestHostsHolding(uint16_t rg, uint16_t* out, int cap) {
    auto ctx = Rando::Context::GetInstance();
    if (ctx == nullptr) {
        return -1;
    }
    int n = 0;
    for (int rc = (int)RC_UNKNOWN_CHECK + 1; rc < (int)RC_MAX; ++rc) {
        if (!OoTComboLogicIsRealCheck((RandomizerCheck)rc)) {
            continue;
        }
        Rando::ItemLocation* il = ctx->GetItemLocation((RandomizerCheck)rc);
        if (il == nullptr || il->GetPlacedRandomizerGet() != (RandomizerGet)rg) {
            continue;
        }
        if (out != nullptr && n < cap) {
            out[n] = (uint16_t)rc;
        }
        ++n;
    }
    return n;
}

/** TEST BRIDGE (oot-warp-travel-edges leg D2): OoTComboTravelGraphDest for song
 *  @p song with the warp exit's index set to -1 for the call, as in a world whose
 *  creation never ran SetAllEntrancesData (no entrance shuffle at all), then put
 *  back. 0 with no such exit. */
extern "C" uint16_t OoT_ComboLogic_TestTravelGraphDestUnstamped(int song) {
    if (song < 0 || song >= RSBS_MMWP_SONG_COUNT) {
        return 0u;
    }
    Region* warp = RegionTable(kOoTComboTravelWarpRegions[song]);
    if (warp == nullptr || warp->exits.empty()) {
        return 0u;
    }
    Rando::Entrance& exit = warp->exits.front();
    const int16_t stamped = exit.GetIndex();
    exit.SetIndex(-1);
    const uint16_t dest = OoTComboTravelGraphDest(song);
    exit.SetIndex(stamped);
    return dest;
}

/** TEST BRIDGE (oot-warp-travel-edges): arm (@p armed 1) or disarm the accessor's
 *  seam: a round open or not, the accepted MM facts, and each song's destination
 *  (@p dest may be NULL: all 0). */
extern "C" void OoT_ComboLogic_TestTravelSeam(int armed, int inRound, uint32_t accepted, const uint16_t* dest) {
    sOoTTravelTestArmed = armed != 0;
    sOoTTravelTestInRound = inRound != 0;
    sOoTTravelTestAccepted = accepted;
    for (int song = 0; song < RSBS_MMWP_SONG_COUNT; ++song) {
        sOoTTravelTestDest[song] = dest != nullptr ? dest[song] : (uint16_t)0u;
    }
}

/** TEST BRIDGE: song @p song's destination as `beginQuery` reads it from the live
 *  entrance graph (OoTComboTravelGraphDest). */
extern "C" uint16_t OoT_ComboLogic_TestTravelGraphDest(int song) {
    return OoTComboTravelGraphDest(song);
}

/**
 * TEST BRIDGE: evaluate the REAL RR_ROOT_EXITS exit into song @p song's warp region
 * (location_access/root.cpp) with Entrance::ConditionsMet, the search's own call,
 * from RR_ROOT_EXITS holding exactly one age and time (@p child, @p day). The
 * logic singleton reads an empty probe save for the call, plus (@p native 1) the
 * Fairy Ocarina, all five buttons and the native song, the control that the probe
 * evaluates the real lambda. Every flag, value and the save pointer are put back.
 * 1 open, 0 closed; -1 with no region graph or no such exit; -2 when the context's
 * logic rules are not glitchless (Entrance::GetConditionsMet then answers true).
 */
extern "C" int OoT_ComboLogic_TestRootWarpEdge(int song, int child, int day, int native) {
    static const RandomizerGet kSongs[RSBS_MMWP_SONG_COUNT] = {
        RG_MINUET_OF_FOREST,  RG_BOLERO_OF_FIRE,     RG_SERENADE_OF_WATER,
        RG_REQUIEM_OF_SPIRIT, RG_NOCTURNE_OF_SHADOW, RG_PRELUDE_OF_LIGHT,
    };
    if (song < 0 || song >= RSBS_MMWP_SONG_COUNT) {
        return -1;
    }
    auto ctx = Rando::Context::GetInstance();
    Rando::Logic* lg = OoTComboLogicSingleton();
    if (ctx == nullptr || lg == nullptr) {
        return -1;
    }
    if (!ctx->GetOption(RSK_LOGIC_RULES).Is(RO_LOGIC_GLITCHLESS)) {
        return -2;
    }
    Region* rootExits = RegionTable(RR_ROOT_EXITS);
    const Rando::Entrance* edge = nullptr;
    for (const Rando::Entrance& e : rootExits->exits) {
        if (e.GetConnectedRegionKey() == kOoTComboTravelWarpRegions[song]) {
            edge = &e;
            break;
        }
    }
    if (edge == nullptr) {
        return -1;
    }
    auto save = std::make_unique<SaveContext>();
    std::memset(save.get(), 0, sizeof(SaveContext));
    // Empty pockets: a zeroed slot holds ITEM_DEKU_STICK (0).
    std::memset(save->inventory.items, ITEM_NONE, sizeof(save->inventory.items));
    static bool sTravelEdgeVals[LOGIC_MAX];
    OoTComboLogicSaveLogicVals(sTravelEdgeVals);
    // The raw pointer, not GetSaveContext(): with none yet (this ROM-free row) that
    // would allocate one through InitSaveContext, which reads OTRGlobals.
    SaveContext* prior = lg->mSaveContext;
    const bool wasChild = lg->IsChild;
    const bool wasAdult = lg->IsAdult;
    const bool wasDay = lg->AtDay;
    const bool wasNight = lg->AtNight;
    const bool cd = rootExits->childDay;
    const bool cn = rootExits->childNight;
    const bool ad = rootExits->adultDay;
    const bool an = rootExits->adultNight;
    lg->SetSaveContext(save.get());
    if (native != 0) {
        // The probe save's own fields (OoT_SoaringTest_Logic's shape), then the
        // song through the logic's own item effect.
        lg->SetInventory(ITEM_OCARINA_FAIRY, ITEM_OCARINA_FAIRY);
        lg->SetRandoInf((uint32_t)RAND_INF_HAS_OCARINA_A, true);
        lg->SetRandoInf((uint32_t)RAND_INF_HAS_OCARINA_C_UP, true);
        lg->SetRandoInf((uint32_t)RAND_INF_HAS_OCARINA_C_DOWN, true);
        lg->SetRandoInf((uint32_t)RAND_INF_HAS_OCARINA_C_LEFT, true);
        lg->SetRandoInf((uint32_t)RAND_INF_HAS_OCARINA_C_RIGHT, true);
        lg->ApplyItemEffect(Rando::StaticData::RetrieveItem(kSongs[song]), true);
    }
    rootExits->childDay = child != 0 && day != 0;
    rootExits->childNight = child != 0 && day == 0;
    rootExits->adultDay = child == 0 && day != 0;
    rootExits->adultNight = child == 0 && day == 0;
    // The region the search would be processing (ProcessRegion sets it).
    const RandomizerRegion wasRegion = lg->CurrentRegionKey;
    lg->CurrentRegionKey = RR_ROOT_EXITS;
    const bool open = edge->ConditionsMet(false);
    lg->CurrentRegionKey = wasRegion;
    rootExits->childDay = cd;
    rootExits->childNight = cn;
    rootExits->adultDay = ad;
    rootExits->adultNight = an;
    lg->IsChild = wasChild;
    lg->IsAdult = wasAdult;
    lg->AtDay = wasDay;
    lg->AtNight = wasNight;
    lg->SetSaveContext(prior);
    OoTComboLogicRestoreLogicVals(sTravelEdgeVals);
    return open ? 1 : 0;
}

/**
 * TEST BRIDGE: RR_ROOT's access as a round's `Regions::AccessReset` seeds it under
 * the starting age @p adultStart (1 adult, 0 child), into @p outChildDay and
 * @p outAdultDay. The option and the region bits are put back. 0, or -1 with no
 * context.
 */
extern "C" int OoT_ComboLogic_TestRootAccessAfterReset(int adultStart, int* outChildDay, int* outAdultDay) {
    auto ctx = Rando::Context::GetInstance();
    if (ctx == nullptr) {
        return -1;
    }
    const uint8_t before = ctx->GetOption(RSK_SELECTED_STARTING_AGE).Get();
    ctx->GetOption(RSK_SELECTED_STARTING_AGE).Set(adultStart != 0 ? RO_AGE_ADULT : RO_AGE_CHILD);
    Regions::AccessReset();
    Region* root = RegionTable(RR_ROOT);
    if (outChildDay != nullptr) {
        *outChildDay = root->childDay ? 1 : 0;
    }
    if (outAdultDay != nullptr) {
        *outAdultDay = root->adultDay ? 1 : 0;
    }
    ctx->GetOption(RSK_SELECTED_STARTING_AGE).Set(before);
    Regions::AccessReset();
    return 0;
}

/**
 * TEST BRIDGE: OoT's `travelFacts` decision, OoTComboTravelFactsOf, over a private
 * logic probe on an empty save holding the Song of Soaring (OoT) (@p held), a
 * Fairy Ocarina (@p ocarina) and the buttons in @p buttons (bit 0 A, 1 C-up,
 * 2 C-down, 3 C-left, 4 C-right), with RR_ROOT's child-day access @p rootChildDay
 * (-1: read RegionTable(RR_ROOT)->childDay, as `travelFacts` does). The probe is
 * an adult at night going in; @p outRestored is 1 when it still is afterwards.
 * The facts, or -1 with no context.
 */
extern "C" int OoT_ComboLogic_TestTravelFacts(int held, int ocarina, uint32_t buttons, int rootChildDay,
                                              int* outRestored) {
    auto ctx = Rando::Context::GetInstance();
    if (ctx == nullptr) {
        return -1;
    }
    auto save = std::make_unique<SaveContext>();
    std::memset(save.get(), 0, sizeof(SaveContext));
    std::memset(save->inventory.items, ITEM_NONE, sizeof(save->inventory.items));
    auto probe = std::make_unique<Rando::Logic>();
    probe->SetContext(ctx);
    probe->SetSaveContext(save.get());
    probe->Reset(false);
    if (ocarina != 0) {
        probe->SetInventory(ITEM_OCARINA_FAIRY, ITEM_OCARINA_FAIRY);
    }
    probe->SetRandoInf((uint32_t)RAND_INF_HAS_OCARINA_A, (buttons & 0x01u) != 0u);
    probe->SetRandoInf((uint32_t)RAND_INF_HAS_OCARINA_C_UP, (buttons & 0x02u) != 0u);
    probe->SetRandoInf((uint32_t)RAND_INF_HAS_OCARINA_C_DOWN, (buttons & 0x04u) != 0u);
    probe->SetRandoInf((uint32_t)RAND_INF_HAS_OCARINA_C_LEFT, (buttons & 0x08u) != 0u);
    probe->SetRandoInf((uint32_t)RAND_INF_HAS_OCARINA_C_RIGHT, (buttons & 0x10u) != 0u);
    probe->SetRandoInf((uint32_t)RAND_INF_OBTAINED_SONG_OF_SOARING_OOT, held != 0);
    probe->IsChild = false;
    probe->IsAdult = true;
    probe->AtDay = false;
    probe->AtNight = true;
    bool rootChild = rootChildDay != 0;
    if (rootChildDay < 0) {
        Region* root = RegionTable(RR_ROOT);
        rootChild = root != nullptr && root->childDay;
    }
    const uint32_t facts = OoTComboTravelFactsOf(*probe, rootChild);
    if (outRestored != nullptr) {
        *outRestored = (!probe->IsChild && probe->IsAdult && !probe->AtDay && probe->AtNight) ? 1 : 0;
    }
    probe.reset();
    return (int)facts;
}

#endif // RSBS_SINGLE_EXECUTABLE
