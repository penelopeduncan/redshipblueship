/**
 * ComboLogicEngineSingleExe.cpp — MM's implementation of the combo-logic
 * coordinator's engine surface (ADR 0010 increment 3, #645; lane K2b).
 *
 * The MM twin of the OoT export TU beside
 * soh/Enhancements/randomizer/ForeignItemsSingleExe.cpp. It is one of the MM
 * translation units where `RI_*` / `RC_*` / `RR_*` may be in scope for
 * cross-game purposes, because everything leaves it as a game-neutral scalar —
 * an origin-tagged `SharedItem`, a HOST CHECK ID in MM's own id-space, or a
 * boolean (ADR 0002, the #356 bug class). `src/common/combo_logic.h` names not
 * one MM enumerator and this file registers itself through that header's
 * vtable, so the coordinator never learns that an MM id means anything.
 *
 * Lives in 2s2h/Rando/, glob-collected into `2ship_rando`, which links
 * WHOLE_ARCHIVE (games/mm/CMakeLists.txt) — so this TU and its file-scope
 * registrar survive the link with no CMake edit. That is the property the
 * `2ship_enh` elision class (#516 / #678) is about, and it is asserted at
 * runtime by the MMComboLogicEngine ctest row: its first leg reads
 * Combo_Logic_GetEngine(GAME_MM) and fails if the registrar never ran.
 *
 * ============================================================================
 * NOTHING HERE RUNS IN A PRODUCTION PATH
 * ============================================================================
 *
 * Registration publishes a vtable. It calls nothing, and no shipping caller
 * invokes Combo_Logic_RunRound or Combo_Logic_RunFill at this commit — the
 * coordinator's own header says so, and its "deliberately absent" list names the
 * creation seam as a later increment. So every function below runs only when a
 * test drives it. In particular no generated world can move, because no world
 * generation path reaches any of this code. The PR states the comparison that
 * was actually run rather than resting on that argument.
 *
 * ============================================================================
 * MM'S ROUND IS A SAVE MUTATION, WHICH IS WHY snapshot/restore IS NOT OPTIONAL
 * ============================================================================
 *
 * MM has no detached simulated save. Its world state IS `gSaveContext`: every
 * guard macro in Logic.h dereferences it, `CrawlReachableRegions` ZEROES and
 * re-fires `RANDO_EVENTS` inside it, and "assume the player has item X" can only
 * be expressed by GIVING X into it (audit §2.1, §2.3, §4.2). So this engine
 * supplies the OPTIONAL snapshot/restore pair, and the coordinator brackets the
 * whole round with it (audit §4.4 / the header's amendment 1):
 *
 *   - `snapshot` memcpy's the whole `SaveContext` to the HEAP — not a static —
 *     because the port's struct is large and this can be called from arbitrary
 *     harness stack depths, exactly as `Logic.cpp`'s closure argues;
 *   - plus the `MM_GameEvents_Queue()` DEPTH, which is state outside the save.
 *     `GiveItem`'s triforce-completion branch emplaces a transition into that
 *     queue (GiveItem.cpp), and a simulated completion must not leak a queued
 *     warp into gameplay;
 *   - plus `Rando::Logic::gCurrentRegionTime` (ADDED IN REVIEW). It is a
 *     `thread_local uint64_t` declared at Logic.h:105 and defined at
 *     Logic.cpp:17 — state OUTSIDE the save that both halves of a crawl write:
 *     `FindReachableRegions` assigns it per region, and
 *     `EvaluateReachableChecks` re-assigns it through `SetCurrentRegionTime`
 *     (Logic.h:121-124). So every `expand` leaves it holding whichever region
 *     the crawl finished on, and the lock's whole-struct memcmp cannot see that.
 *     The precedent for bracketing it is already in this tree
 *     (mm_trick_bindings_test.cpp:573 and :803 save and restore it around their
 *     work). It is one word, and the contract says this pair "captures
 *     everything this engine's queries will mutate" — so it is in the pair
 *     rather than named as an exception;
 *   - `restore` memcpy's back, truncates the queue to that depth, and puts
 *     `gCurrentRegionTime` back.
 *
 * Both are idempotent and both are safe out of order, because the coordinator's
 * teardown is allowed to run after a bracket that never opened (see `EndQuery`).
 *
 * ============================================================================
 * WHERE THE K1 CONTRACT WAS AMBIGUOUS OR DOES NOT FIT MM — stated, not silently
 * reinterpreted
 * ============================================================================
 *
 * (A1) `beginQuery` is specified as "reset the simulated inventory to the
 *      WORLD'S STARTING INVENTORY and detach". MM HAS NO SUCH PRIMITIVE. There
 *      is no `Logic::Reset(true)` analogue and no detached save to reset; the
 *      only inventory MM has is the live one. This engine therefore treats THE
 *      SNAPSHOTTED LIVE SAVE as the round's starting state and resets only the
 *      per-round accumulators it owns (the reached sets and the granted-id set).
 *      That is correct for the seam increment 4 will use — at file creation the
 *      live save holds exactly the world's starting inventory, granted by
 *      `Rando::GrantStartingItems` — and it is WRONG if a caller ever opens a
 *      round on a mid-game save, where the round would silently assume every
 *      item the player already collected. Nothing can do that today (no caller
 *      exists), and the fix belongs in the contract: `beginQuery` needs to say
 *      whose job the starting state is. It is not this engine's, because MM
 *      cannot re-derive it.
 *      RESOLVED IN THE CONTRACT (ABI 3): combo_logic.h's `beginQuery` entry now
 *      assigns it — for an engine with no detached save, THE CALLER of
 *      RunRound/RunFill puts the live save in the file-creation starting state
 *      first (`MM_Sram_InitNewSave`, the frozen profile, `GrantStartingItems`),
 *      and a round opened on a mid-game save is a caller defect.
 *
 * (A2) MULTIPLICITY — RESOLVED BY THE CONTRACT (ABI 3, operator ruling
 *      2026-09-26). The ABI-2 contract said `assumeOwnItem` repeats "must be
 *      harmless" and, separately, that the same id could arrive from seeding and
 *      from an exchange; MM's counter gives (stray fairies, small keys, skull
 *      tokens, triforce pieces all `++` in GiveItem.cpp) made the two readings
 *      disagree, and this engine chose to DEDUP BY ID — sound, but a round then
 *      held one Woodfall key however many the bag carried, and no real world
 *      could be proved (#645, 2026-09-22).
 *      The contract now says exactly what a repeat is: ONE CALL IS ONE COPY, and
 *      the coordinator never delivers a copy twice (seeding covers the unplaced
 *      rows, the exchange covers each placement once per round). So this engine
 *      COUNTS EVERY CALL, and makes each item shape exact:
 *        - PROGRESSIVES self-clamp in MM's own give path: `ConvertItem` returns
 *          RI_JUNK once `IsItemObtainable` says the top tier is held
 *          (ConvertItem.cpp's RI_PROGRESSIVE_* arms), so a surplus copy is inert.
 *        - SET ITEMS are idempotent (`IsItemObtainable` -> RI_JUNK once held).
 *        - COUNTERS are the one shape MM does NOT bound — `IsItemObtainable`
 *          answers true for them unconditionally — so this engine clamps them
 *          at their MAXIMUM before giving (MmGiveOneCopy): small keys, stray
 *          fairies and skull tokens at the number of copies MM's own static check
 *          table holds as vanilla items (derived, never hard-coded; the lock
 *          prints them), triforce pieces at the seed's `RO_TRIFORCE_PIECES_MAX`.
 *          No MM logic term asks for more than the world contains, so the clamp
 *          never lowers an answer; it keeps a plentiful surplus from claiming a
 *          count the world cannot hold, or overflowing the counter's storage.
 *
 * (A3) `allEmptyHosts` is specified as "the engine's own shuffled-check table
 *      minus the hosts it already holds ... the same shape as asking a pool
 *      what is still in it". MM HAS NO SUCH TABLE OUTSIDE ITS OWN FILL.
 *      `GeneratePools` builds `checkPool` as a local vector and never persists
 *      it; before the fill runs, every pooled check already carries its VANILLA
 *      `randoItemId` (GeneratePools.cpp: "Initialize the check with it's
 *      vanilla item") and `shuffled` is still false — so neither field is an
 *      occupancy bit this engine could read. Worse, `GeneratePools` rolls shop
 *      and Tingle prices from `Ship_Random`, and the contract forbids a query
 *      from consuming any RNG the world generation consumes, so the engine may
 *      NOT call it to find out.
 *      The answer taken here: the host universe is MM'S REGION GRAPH'S OWN
 *      CHECK SET (every check id that appears in some `Rando::Logic::Regions`
 *      entry), minus the rows `GeneratePools` excludes UNCONDITIONALLY, and
 *      "already assigned" means "this coordinator placed here", which is the
 *      only occupancy this engine can honestly claim. Over-reporting is
 *      explicitly free (the coordinator filters against its own tables and is
 *      the sole occupancy authority), and the SETTINGS-CONDITIONAL narrowing —
 *      skulltulas off, owls off, pots off, shops off, user excludes — is
 *      deliberately NOT applied, because it belongs to whoever runs
 *      `GeneratePools` once before the coordinator. `MM_ComboLogic_SetHostPool`
 *      below is that seam, and it is also what lets a lock author a small pool
 *      with a known answer.
 *
 *      CORRECTED IN REVIEW — shops and Tingle shops are NOT unconditional.
 *      An earlier draft of this TU listed `RCTYPE_SHOP` and `RCTYPE_TINGLE_SHOP`
 *      among the rows "GeneratePools excludes UNCONDITIONALLY". That was false,
 *      and it made this paragraph's own claim false with it:
 *      `GeneratePools.cpp:116-118` skips Tingle shops only when
 *      `randoSaveOptions[RO_SHUFFLE_TINGLE_SHOPS] == RO_GENERIC_NO`, and
 *      `:126-131` skips shops only when `RO_SHUFFLE_SHOPS == RO_GENERIC_NO`
 *      AND the row is neither `RC_CURIOSITY_SHOP_SPECIAL_ITEM` nor
 *      `RC_BOMB_SHOP_ITEM_04_OR_CURIOSITY_SHOP_ITEM` ("We always want shuffle"
 *      — those two are in MM's real `checkPool` in EVERY settings
 *      configuration). Excluding them here was therefore a settings-conditional
 *      NARROWING applied unconditionally, and it had two teeth: `place` shares
 *      this predicate, so it returned 0 — i.e.
 *      RSBS_COMBO_LOGIC_ERR_ENGINE_REFUSED — on the two always-shuffled shop
 *      checks, and `MM_ComboLogic_SetHostPool` silently dropped them, so the
 *      increment-4 seam could not hand MM's real pool in intact. Both rows are
 *      gone; shops stay in the universe and the pool seam decides.
 *      ONE CAVEAT that belongs to the coordinator rather than here: a FOREIGN
 *      cover on a shop host is a separate question, and MM already has a
 *      predicate for it — `Rando::IsEligibleHost` / `IsAllowedHostClass`
 *      (Foreign.cpp:460-467) rejects shop classes because "the shop give/price
 *      flow and spoiler shape differ from the ordinary eligible->CheckQueue path
 *      THE GENERIC FOREIGN PRESENTATION targets". That reason IS
 *      foreign-specific (an earlier draft of this header claimed it was not),
 *      so it cannot justify removing shops from the universe for MM-origin
 *      placement too. What the contract is missing is a PER-ORIGIN host
 *      predicate; until it has one, increment 4 must consult
 *      `Rando::IsEligibleHost` before choosing a shop host for a foreign item.
 *      That is stated in the PR as a contract gap, not worked around here.
 *      [Closed by ABI 5, lane K11: the vtable's `hostAcceptsForeign`, answered
 *      here by Rando::Foreign::IsForeignHostClass, is that per-origin predicate;
 *      IsEligibleHost retired with the overlay pass.]
 *
 * (A4) The host universe is LARGER THAN THE COORDINATOR'S SCRATCH BUFFER, and
 *      that is a fact about MM rather than a choice here: MM's graph names about
 *      2250 checks (mm-combo-logic-engine prints the exact total) against
 *      RSBS_COMBO_LOGIC_PLACEMENT_CAP = 2048 since the #727 raise (it was 1024,
 *      a margin of about 1230; it is now about 200, so a further raise of the
 *      placement cap can pass the graph total and retire this premise — the
 *      lock's leg 3 says to re-state it when that happens, not to delete it).
 *      Both enumerators therefore honour
 *      the contract's truncation rule exactly — write at most `cap`, RETURN THE
 *      TOTAL — so a caller can tell truncation from exhaustion. The lock asserts
 *      the whole-graph total against that cap and prints both numbers, so a
 *      coordinator scratch buffer sized by the placement cap rather than by the
 *      id space is caught here rather than in a fill months later.
 *
 * (A5) `expand` must answer "did anything become reachable that was not
 *      reachable at the previous expand of this round". MM's crawl is a FULL
 *      RECOMPUTE from the arrival entrance; it does not carry an incremental
 *      frontier. This engine therefore recomputes and DIFFS against what the
 *      round last reported.
 *
 *      CORRECTED IN REVIEW — the round reports the LATEST RECOMPUTE, not a
 *      union. An earlier draft accumulated a union across the round's expands
 *      and, on a recompute that came back smaller, kept the union anyway while
 *      counting and logging the shrink. That was the silent over-approximation
 *      this note claimed to have avoided, and it was worse than trusting MM:
 *      the union keeps the candidate COUNT flat, which is exactly the observable
 *      the coordinator's own monotone detector watches
 *      (combo_logic.c:583-598), so a genuine non-monotonicity in MM's dialect
 *      would have left `RSBS_COMBO_LOGIC_ERR_NON_MONOTONE` unfired — a state
 *      combo_logic.h:112-116 says "is refused, never worked around" — while the
 *      engine went on reporting regions and checks as reachable that its own
 *      latest recompute says are not. Only the extern "C" counter would have
 *      known, and nothing outside this row reads it.
 *      Now: `sRound.regions` / `sRound.checks` / `sRound.regionTimeStates` are
 *      ASSIGNED from each recompute. A shrink is still counted and logged, and
 *      it now also SHOWS: the reported reached-host count falls, the crossing
 *      flag may fall, and the coordinator refuses the round. The unsound
 *      direction (claiming reachability that does not hold) is gone; the cost is
 *      that an MM-side non-monotonicity fails a fill instead of being papered
 *      over, which is what ADR 0010 §2.3 asks for.
 *      A side benefit: `regionTimeStates` and `regions` now always come from ONE
 *      crawl, so the crawl `goalReached` hands to `MmGoalMajoraDefeated` can no
 *      longer contain a region id absent from its time-state map — which
 *      `SetCurrentRegionTime`'s `.at()` (Logic.h:121-124) would throw on for any
 *      future goal term that consults time states.
 *
 * (A6) `expand` MUST HARVEST OWN-ORIGIN PLACEMENTS, and an earlier draft of this
 *      TU did not (added in review). The contract assigns that job to `expand`
 *      in two places: combo_logic.h:441-445 says `place` must not grant because
 *      "the coordinator decides when an item counts as held (`assumeOwnItem`,
 *      and the harvest of own-origin items that `expand` does when their host
 *      becomes reached)", and combo_logic.c:437-440 says own-origin placements
 *      are skipped by the exchange precisely because "harvesting an item from a
 *      reached check in its OWN game is the engine's own `expand` (that is what
 *      OoT's `ReachabilitySearch` already does)". OoT's side genuinely does it:
 *      ReachabilitySearch -> ProcessRegion -> AddCheckToLogic ->
 *      ApplyOrStoreItem -> `loc->ApplyPlacedItemEffect()`.
 *      Without it the round is not a reachability evaluation under the partial
 *      placement P at all: MM's candidate set would SHRINK as the fill places
 *      rather than hold steady, and the final round (assumed set empty) could
 *      only ever prove MM's goal from the starting inventory — so `goalMM` would
 *      be ~always 0, i.e. ERR_GOAL_UNPROVABLE under beat-both and MM's half
 *      silently unproved under beat-either.
 *      MM already had the primitive and it was unused: `ComputeReachableCheckSet`
 *      (Logic.cpp:408-456) is exactly crawl-then-`GiveItem(ConvertItem(placed))`
 *      to closure, with the same heap memcpy and queue-depth bracket this engine
 *      copied. `Expand` now runs that closure, restricted to hosts THIS
 *      COORDINATOR placed on (`sHeld`, `item.originGame == GAME_MM`) — MM's own
 *      vanilla and fill-assigned items are deliberately NOT harvested, because
 *      the coordinator's bag is the authority on what the pair's world holds and
 *      crediting MM's untouched vanilla contents would prove a world nobody
 *      authored. The harvest is PER PLACED HOST, once per round (the contract's
 *      `expand` rule): two hosts holding the same id are two copies and both are
 *      granted, through the same counter clamp as A2.
 *
 * ============================================================================
 * WHAT IS NOT PROVED HERE — read this before trusting the give path
 * ============================================================================
 *
 * Audit §6.3 lists as undetermined "whether any branch of
 * `GiveItem`/`ConvertItem` reachable only with foreign items present touches
 * state outside `gSaveContext`". It still is. Three branches of `GiveItem` are
 * known to reach outside the save, all of them read out of the source rather
 * than measured here:
 *   - the triforce-completion branch calls
 *     `GameInteractor_ExecuteOnGameCompletion()` and emplaces a
 *     `GIEventTransition` (the queue depth is snapshotted for exactly this
 *     reason, but the hook dispatch is NOT undone by any restore);
 *   - `RI_TRAP` calls `Rando::MiscBehavior::OfferTrapItem()`;
 *   - the default branch calls `MM_Item_Give(MM_gPlayState, ...)`, and
 *     `MM_gPlayState` is NULL outside gameplay, where `Item_GiveImpl` carries
 *     only PARTIAL null guards (the three unguarded legs are enumerated in
 *     ForeignItemsSingleExe.cpp's header).
 * The lock exercises save-only branches and names the ones it did not; the PR
 * repeats that list. Nothing here narrows the pool to a safe set, because this
 * engine does not own the pool — the bag does, and the bag is increment 4.
 */
#ifdef RSBS_SINGLE_EXECUTABLE

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

#include "Rando/Rando.h"
#include "Rando/Types.h"
#include "Rando/Foreign.h"         // Rando::Foreign::ResolvePairedProfile — measurement bridge only
#include "Rando/StickNutBagGate.h" // #1652 A1: MM_Combo_ApplyPairedBagBirth for the measured profile
#include "Rando/WalletChuGate.h"   // #1702 C3: MM_Combo_ApplyChildWalletBirth for the measured profile
#include "Rando/StaticData/StaticData.h"
#include "Rando/Logic/Logic.h"
#include "Rando/Logic/ResetTimeGuard.h" // ADR 0010 answer O2: the reset-time guard `expand` applies (A8)
#include "2s2h/ShipUtils.h"             // Ship_Random: MM's own pass over its leftover hosts (lane K11)

extern "C" {
#include "variables.h"
#include "functions.h"
// `gRegEditor` / RegEditor: MM's give paths write REG slots through it and it is
// NULL until a real boot's Regs_Init allocates it. Needed only by
// MM_ComboLogic_ApplyShippedProfile's stand-in guard at the bottom of this file.
#include "regs.h"
// The MM-prefixed save initialiser, declared rather than reached for through an
// umbrella header — the same declaration mm_rando_gen_test.cpp makes, for the
// same reason. Used ONLY by MM_ComboLogic_ApplyShippedProfile at the bottom of
// this file; no vtable call touches it.
void MM_Sram_InitNewSave(void);
}

#include "mm_game_hooks.h" // MM_GameEvents_Queue()

// src/common. Included OUTSIDE any extern "C" block: these headers manage their
// own linkage and pull in <stdbool.h>/<stdint.h> (matching Foreign.cpp and
// ForeignItemsSingleExe.cpp).
#include "combo_logic.h"
#include "combo_single_bag.h" // src/common — the single-bag fill at the creation event (lane K11)
#include "combo_song_pool.h"  // src/common — the shared song pool's predicates (#1542)
#include "context.h"
#include "critical_renewables.h" // src/common — OoTMM's critical-renewables rule (MM's source, MM's own pass)
#include "gen_budget.h"          // src/common — the #582 per-attempt budget
#include "shared_items.h"        // src/common — the O8 class of a pool row (traps stay home)
#include "warp_song_items.h"     // src/common — the song refusal's record (#1542)
#include "crossing_store.h"      // src/common — the song-pool lock reads a song check's crossing (#1542)
#include "shared_resources.h"    // src/common — #1169 XW15: Combo_SharedWarpSongFixedAtHome

// ForeignItemsSingleExe.cpp: the id an MM item found in Ocarina of Time is shown as (#1481).
extern "C" uint16_t MM_ForeignItem_PresentItem(uint16_t riId, int ahead);

// #1600 step 6: every id this engine can offer fits one enumeration's host list
// and the critical-renewables planner's bitset (both RSBS_COMBO_LOGIC_HOST_CAP,
// combo_logic.h). A port that outgrows it fails here, at compile time.
static_assert((int)RC_MAX <= RSBS_COMBO_LOGIC_HOST_CAP,
              "MM's RandoCheckId id-space must fit RSBS_COMBO_LOGIC_HOST_CAP; raise that constant");

namespace {

// ============================================================================
// The MM arrival entrance the round crawls from
// ============================================================================
//
// ENTRANCE(SOUTH_CLOCK_TOWN, 0) — 0xD800 — is the combo's MM arrival
// (src/common/entrance.h's OoT->MM link, audit §4.5) and also MM's own save-warp
// destination (the RR_MAX root's first exit, Logic.cpp). Pinned here rather than
// read from `gSaveContext.save.entrance` on purpose: a round is a question about
// the WORLD, and taking the arrival from the live save would make the answer
// depend on wherever the player happened to be standing when a later consumer
// opened the round. `GetRegionIdFromEntrance` resolves it to RR_CLOCK_TOWN_SOUTH.
constexpr s32 kMmArrivalEntrance = ENTRANCE(SOUTH_CLOCK_TOWN, 0);

// ============================================================================
// Round state — all of it owned by this engine, none of it in the save
// ============================================================================

struct RoundState {
    bool inRound = false;
    // The round's accumulated reachability. A union across the round's expands
    // (A5): MM's crawl is a full recompute, so "new since the previous expand"
    // is a diff rather than a frontier.
    std::set<RandoRegionId> regions;
    std::set<RandoCheckId> checks;
    // The joined time states of the most recent recompute, kept so `goalReached`
    // can hand a real ReachabilityCrawl to MM's own MmGoalMajoraDefeated instead
    // of restating its condition.
    std::unordered_map<RandoRegionId, Rando::Logic::RegionTimeState> regionTimeStates;
    // Hosts whose own-origin placement `expand` has already harvested this round
    // (A6): ONE grant per placed host per round, however many passes run.
    std::set<uint16_t> harvestedHosts;
    // Hosts this round WITHHOLDS (combo_logic.h ABI 6, `withholdHost`): reached as
    // ever, never harvested by A6 or granted by A7.
    std::set<uint16_t> withheldHosts;
    // Copies granted this round, by either path. APPEND-ONLY: nothing but
    // `beginQuery` resets it, and nothing takes a grant back out of the save
    // before the round's `restore` — this engine's half of the contract's "no
    // copy ever leaves a round".
    int copiesGranted = 0;
    int expands = 0;
    // THE TRAVEL FACTS (combo_logic.h ABI 10, #1169 XW9): OoT's Song of Soaring
    // fact (RSBS_COMBO_TRAVEL_INTO_MM) once the coordinator handed it over, read
    // by the root's owl landings (Logic.cpp, CAN_OOT_SOAR_TO_OWL) through
    // MM_ComboLogic_OoTSoaringTravel. Cleared by `beginQuery` and `endQuery`.
    uint32_t travelAccepted = 0u;
};

RoundState sRound;

/** TEST ONLY (mm-warp-travel-edges): when armed, MM_ComboLogic_OoTSoaringTravel
 *  answers `sMmTravelTestValue` instead of the round's state, so the row can
 *  evaluate the real root exits without a coordinator round. Never armed outside
 *  that row, which disarms it. */
bool sMmTravelTestArmed = false;
bool sMmTravelTestValue = false;
/** TEST ONLY (combo-warp-travel-rounds): how many times a round's crawl found
 *  OoT's delivered Soaring fact through MM_ComboLogic_OoTSoaringTravel. Read and
 *  cleared by MM_ComboLogic_TestSoaringTravelHits only; nothing else reads it. */
int sMmTravelEdgeHits = 0;
/** THE CHECK TRACKER'S FACT (#1169 XW11): OoT's Song of Soaring derived from the
 *  FROZEN world (warp_song_tracker.h), set only around the second crawl of MM's
 *  ComputeChecksInLogic (MM_ComboLogic_SetTrackerSoaring) and cleared before it
 *  returns, so generation's crawls never see it. Read only outside a round. */
bool sMmTrackerSoaring = false;

/** Ocarina of Time's warp songs as MM items, one travel bit each (0x02 << song). */
constexpr int kMmTravelSongCount = 6;

/**
 * MM's travel facts in the save as it stands: RSBS_COMBO_TRAVEL_INTO_OOT bit
 * 0x02 << song for each OoT warp song MM can PLAY, which is OoTMM's can_play_tp_*
 * in MM and already CAN_PLAY_OOT_WARP_SONG (Logic.h): the Ocarina of Time, the
 * song's frozen rule on and the song owned (MM_WarpSongMM_Usable), and its notes'
 * buttons. It reads the inventory only: the round's arrival, South Clock Town, is
 * a scene where MM allows the Song of Soaring, the one MM's warp prompt borrows.
 * With every warp-song rule off it reads one word and nothing else. Pure.
 */
uint32_t MmComboTravelFactsNow() {
    if ((Combo_ComboCrossItemFlags2() & RSBS_COMBO_TRAVEL_INTO_OOT) == 0u) {
        return 0u;
    }
    uint32_t facts = 0u;
    for (int song = 0; song < kMmTravelSongCount; ++song) {
        const uint32_t bit = 0x02u << song;
        const uint16_t ri = MM_WarpSongMM_ItemId(bit);
        if (ri != (uint16_t)RI_UNKNOWN && CAN_PLAY_OOT_WARP_SONG((RandoItemId)ri)) {
            facts |= bit;
        }
    }
    return facts;
}

// The snapshot bracket. Heap, as Logic.cpp's closure argues.
std::unique_ptr<SaveContext> sSnapshot;
size_t sSnapshotQueueDepth = 0;
// Rando::Logic::gCurrentRegionTime — thread_local, outside the save, written by
// both halves of every crawl. See the bracket note in the file header.
uint64_t sSnapshotRegionTime = 0;
// #1169 XW5: which of Ocarina of Time's warp songs MM owns lives in the combo
// record (gComboCtx.mmWarpSongsOwned), outside the save, and a round's copy of a
// song is given there like every other copy. One byte, in the pair for the same
// reason as the region time.
uint8_t sSnapshotWarpSongs = 0;
bool sSnapshotLive = false;

// Diagnostics the lock reads. Observable rather than internal because "did MM's
// reachability ever shrink inside a round?" (A5) and "was teardown reached with
// no round open?" are the questions this engine's contract turns on, and neither
// is answerable from outside the process.
int sShrinkObservations = 0;
int sBeginQueryRefusals = 0;
int sEndQueryCalls = 0;
int sRedundantEndQueries = 0;
// How many own-origin placed items `expand` has harvested (A6). Observable so
// the lock can assert the harvest actually fired rather than inferring it from a
// reachability number that could move for another reason.
int sHarvests = 0;
// How many FIXED check contents `expand` has granted (A7, #737). Observable for
// the same reason.
int sFixedHarvests = 0;
// A7's switch. ALWAYS true in production: nothing but the #737 lock's red half
// (MM_ComboLogic_TestSetFixedGrants) ever clears it, and that lock puts it back
// before it asserts anything. It exists so the lock can OBSERVE, in the same
// binary and over the same world, that the GOAL runs through the fixed contents:
// goalMM=1 with the grant, 0 without it.
bool sFixedGrantsEnabled = true;

// ============================================================================
// The host universe (A3)
// ============================================================================

/** The graph's own check set, cached. Keyed on `Regions.size()` for the same
 *  #659 reason `GetRegionIdFromEntrance`'s cache is: eighteen independent
 *  ShipInit registrars populate `Regions` in link order, so a set built before
 *  they all ran must not be frozen for the life of the process. SIZE_MAX is
 *  "never built", which is distinct from "built from zero regions". */
std::vector<uint16_t> sGraphHosts;
size_t sGraphHostsBuiltAt = (size_t)-1;

/** The explicit pool, when a caller has supplied one (A3's seam). `sHostPoolSet
 *  == false` means "use the graph's check set". */
std::vector<uint16_t> sHostPool;
bool sHostPoolSet = false;

/** Rows `GeneratePools` skips with NO settings involved, so excluding them here
 *  states the same fact rather than a narrower one:
 *   - `RC_UNKNOWN`, an out-of-range id, or a row absent from the static table is
 *     not a check;
 *   - `SCENE_LAST_BS` is Majora's arena, whose two pots GeneratePools declines
 *     outright ("We may never shuffle these 2 pots"). They are also exactly the
 *     two checks mm_majora_goal_test.cpp pins as the lair's whole fill-visible
 *     surface, so offering them as hosts would contradict a live lock.
 *
 *  `RCTYPE_WONDER_ITEM` rows are NOT here: RO_SHUFFLE_WONDER_ITEMS (#1406)
 *  governs them at the pool seam, the three Keaton grass wonder items (#1410)
 *  included. mm-extra-grass-shuffle legs 46-48 lock that they are graph hosts
 *  and enter the pool exactly when that option is on.
 *
 *  THAT IS THE WHOLE LIST. Shops and Tingle shops were here and are not
 *  `GeneratePools`-unconditional — see A3's correction in the file header for
 *  what that cost (`place` refusing the two always-shuffled shop checks, and
 *  `MM_ComboLogic_SetHostPool` silently dropping them). Anything settings-shaped
 *  belongs to the pool seam, not to this predicate, which also gates `place`. */
bool IsUnconditionallyExcluded(RandoCheckId randoCheckId) {
    if (randoCheckId == RC_UNKNOWN || (uint32_t)randoCheckId >= (uint32_t)RC_MAX) {
        return true;
    }
    const auto it = Rando::StaticData::Checks.find(randoCheckId);
    if (it == Rando::StaticData::Checks.end() || it->second.randoCheckId == RC_UNKNOWN) {
        return true;
    }
    if (it->second.sceneId == SCENE_LAST_BS) {
        return true;
    }
    return false;
}

const std::vector<uint16_t>& HostUniverse() {
    if (sHostPoolSet) {
        return sHostPool;
    }
    if (sGraphHostsBuiltAt != Rando::Logic::Regions.size()) {
        // std::set, hence ascending check id — which IS the stable order the
        // contract requires of both enumerators, and it is a function of the
        // graph alone rather than of anything a round did.
        std::set<uint16_t> unique;
        for (const auto& regionEntry : Rando::Logic::Regions) {
            for (const auto& checkEntry : regionEntry.second.checks) {
                if (!IsUnconditionallyExcluded(checkEntry.first)) {
                    unique.insert((uint16_t)checkEntry.first);
                }
            }
        }
        sGraphHosts.assign(unique.begin(), unique.end());
        sGraphHostsBuiltAt = Rando::Logic::Regions.size();
    }
    return sGraphHosts;
}

// ============================================================================
// Placements this coordinator gave us
// ============================================================================

/** One coordinator placement, plus what the save held before it, so
 *  `clearPlacements` puts back exactly what it found and nothing else. */
struct HeldPlacement {
    SharedItem item;
    RandoItemId priorItemId;
    bool priorShuffled;
    bool priorSkipped;
};

// std::map: ascending host order, so clearPlacements' restore order and the
// engine's occupancy view are both a function of the host ids alone.
std::map<uint16_t, HeldPlacement> sHeld;

bool SameItem(SharedItem a, SharedItem b) {
    return a.originGame == b.originGame && a.id == b.id;
}

// ============================================================================
// Item validation
// ============================================================================

/** Is `riId` a real, giveable MM item id? RI_UNKNOWN is enumerator 0 (a
 *  zero-initialised slot) and RI_NONE is "literally nothing"; both are declared
 *  RITYPE_JUNK, so a type-based test accepts them — the #488 sentinel trap. An
 *  id at or past RI_MAX would index Rando::StaticData::Items out of range. */
bool IsGiveableItemId(uint16_t riId) {
    return riId != (uint16_t)RI_UNKNOWN && riId != (uint16_t)RI_NONE && riId < (uint16_t)RI_MAX &&
           Rando::StaticData::Items.find((RandoItemId)riId) != Rando::StaticData::Items.end();
}

// ============================================================================
// Counter maxima (A2) — the one item shape MM's give path does not bound
// ============================================================================

/** Which counter an id advances. */
enum class MmCounterKind { None, SmallKey, StrayFairy, SkullToken, Triforce };

struct MmCounterInfo {
    MmCounterKind kind = MmCounterKind::None;
    int index = 0; // dungeon scene index (keys, fairies) or scene id (tokens)
};

MmCounterInfo MmCounterFor(uint16_t riId) {
    MmCounterInfo c;
    switch ((RandoItemId)riId) {
        case RI_WOODFALL_SMALL_KEY:
            c = { MmCounterKind::SmallKey, DUNGEON_SCENE_INDEX_WOODFALL_TEMPLE };
            break;
        case RI_SNOWHEAD_SMALL_KEY:
            c = { MmCounterKind::SmallKey, DUNGEON_SCENE_INDEX_SNOWHEAD_TEMPLE };
            break;
        case RI_GREAT_BAY_SMALL_KEY:
            c = { MmCounterKind::SmallKey, DUNGEON_SCENE_INDEX_GREAT_BAY_TEMPLE };
            break;
        case RI_STONE_TOWER_SMALL_KEY:
            c = { MmCounterKind::SmallKey, DUNGEON_SCENE_INDEX_STONE_TOWER_TEMPLE };
            break;
        // RI_CLOCK_TOWN_STRAY_FAIRY is a flag (SET_WEEKEVENTREG), not a counter.
        case RI_WOODFALL_STRAY_FAIRY:
            c = { MmCounterKind::StrayFairy, DUNGEON_SCENE_INDEX_WOODFALL_TEMPLE };
            break;
        case RI_SNOWHEAD_STRAY_FAIRY:
            c = { MmCounterKind::StrayFairy, DUNGEON_SCENE_INDEX_SNOWHEAD_TEMPLE };
            break;
        case RI_GREAT_BAY_STRAY_FAIRY:
            c = { MmCounterKind::StrayFairy, DUNGEON_SCENE_INDEX_GREAT_BAY_TEMPLE };
            break;
        case RI_STONE_TOWER_STRAY_FAIRY:
            c = { MmCounterKind::StrayFairy, DUNGEON_SCENE_INDEX_STONE_TOWER_TEMPLE };
            break;
        case RI_GS_TOKEN_SWAMP:
            c = { MmCounterKind::SkullToken, SCENE_KINSTA1 };
            break;
        case RI_GS_TOKEN_OCEAN:
            c = { MmCounterKind::SkullToken, SCENE_KINDAN2 };
            break;
        case RI_TRIFORCE_PIECE:
        case RI_TRIFORCE_PIECE_PREVIOUS:
            c = { MmCounterKind::Triforce, 0 };
            break;
        default:
            break;
    }
    return c;
}

/** The counter's value in the live save — what MM's own logic reads for it
 *  (KEY_COUNT reads `foundDungeonKeys`, Logic.h). */
int MmCounterValue(const MmCounterInfo& c) {
    switch (c.kind) {
        case MmCounterKind::SmallKey:
            return (int)gSaveContext.save.shipSaveInfo.rando.foundDungeonKeys[c.index];
        case MmCounterKind::StrayFairy:
            return (int)gSaveContext.save.saveInfo.inventory.strayFairies[c.index];
        case MmCounterKind::SkullToken:
            return (int)Inventory_GetSkullTokenCount((s16)c.index);
        case MmCounterKind::Triforce:
            return (int)gSaveContext.save.shipSaveInfo.rando.foundTriforcePieces;
        default:
            return 0;
    }
}

/**
 * The counter's MAXIMUM. Keys, fairies and tokens: the number of copies of that
 * id MM's own static check table holds as VANILLA items — MM's own statement of
 * how many exist, derived rather than hard-coded, and cached (the table is
 * static). Triforce pieces: the seed's `RO_TRIFORCE_PIECES_MAX`, because the
 * piece count is a setting, not a property of the vanilla world.
 */
int MmCounterMax(uint16_t riId, const MmCounterInfo& c) {
    if (c.kind == MmCounterKind::None) {
        return -1;
    }
    if (c.kind == MmCounterKind::Triforce) {
        return (int)RANDO_SAVE_OPTIONS[RO_TRIFORCE_PIECES_MAX];
    }
    static std::map<uint16_t, int> sVanillaCopies;
    const auto hit = sVanillaCopies.find(riId);
    if (hit != sVanillaCopies.end()) {
        return hit->second;
    }
    int copies = 0;
    for (const auto& entry : Rando::StaticData::Checks) {
        if (entry.second.randoCheckId != RC_UNKNOWN && (uint16_t)entry.second.randoItemId == riId) {
            copies++;
        }
    }
    sVanillaCopies[riId] = copies;
    return copies;
}

int sCounterClamps = 0; // copies a clamp absorbed; the lock reads it

/**
 * #1652 A2: THE PAIR'S ONE BAG, credited from Ocarina of Time's Progressive Stick
 * / Nut Upgrade (THE SHARED-QUANTITY CREDIT's stand-in, shared_items.h). A credited
 * copy at tier 0 IS the bag: what OoT's RG_DEKU_STICK_BAG / RG_DEKU_NUT_BAG give
 * does (randomizer.cpp: tier 1, the item in its slot, ammo to capacity). At tier 1
 * or more it changes nothing: MM's logic reads nuts only as HAS_ITEM and sticks
 * only as CAN_GET_DEKU_STICK (Logic.h: a place that gives one in every cycle, once
 * tier 0 is left) or, under the Deku Stick Fighting trick, as HAS_ITEM, never their
 * capacity, and MM has one capacity step. A paired MM half is
 * born at tier 0 under the frozen shuffle (#1652 A1, MM_Combo_ApplyPairedBagBirth,
 * the round's starting save), and until the credit arrives its stick and nut shop
 * shelves refuse the sale (#1788), its other stick and nut hosts give junk
 * (ConvertItem.cpp) and its give refuses them: each yields nothing to the round,
 * which is what MmGiveOneCopy's GiveItem(ConvertItem(...)) models, so no stick- or
 * nut-gated check opens before this. With the shuffle off the half is born at
 * tier 1 and the stand-in is never credited (Combo_SharedCreditStandIn).
 *
 * It writes gSaveContext directly, NOT through MM_Item_Give: A1's refusal of
 * sticks and nuts at tier 0 must not block the bag itself, and Rando::GiveItem's
 * default branch would index StaticData::Items, which has no row for these ids.
 * MM's vestigial ITEM_DEKU_STICK_UPGRADE_* gives are not used either: they set
 * the item at ANY tier (z_parameter.c), which would move today's worlds.
 * Returns false, doing nothing, for any other id.
 */
bool MmGiveBagStandIn(uint16_t riId) {
    s16 upgrade = 0;
    ItemId item = ITEM_NONE;
    if ((RandoItemId)riId == RI_BOMBCHU_BAG) {
        // #1702 C8: the pair's one Bombchu Bag: MM's first thermometer flag (81),
        // the Bombchu slot and Bombchus to its capacity, as the runtime's tier
        // apply and fill leave them (GameExports_SingleExe.cpp). Written directly:
        // the give refuses Bombchus until the bag is held (MM_Combo_ChuGated).
        gSaveContext.save.shipSaveInfo.rando.randoInf[RANDO_INF_OBTAINED_BOMBCHU_BAG >> 4] |=
            (u16)(1u << (RANDO_INF_OBTAINED_BOMBCHU_BAG & 0xF)); // #1702 C8: the stand-in opens the bag
        INV_CONTENT(ITEM_BOMBCHU) = ITEM_BOMBCHU;
        AMMO(ITEM_BOMBCHU) = (s8)MM_Combo_BombchuCapacity();
        sRound.copiesGranted++;
        return true;
    }
    switch ((RandoItemId)riId) {
        case RI_DEKU_STICK_BAG:
            upgrade = UPG_DEKU_STICKS;
            item = ITEM_DEKU_STICK;
            break;
        case RI_DEKU_NUT_BAG:
            upgrade = UPG_DEKU_NUTS;
            item = ITEM_DEKU_NUT;
            break;
        default:
            return false;
    }
    if (CUR_UPG_VALUE(upgrade) == 0) {
        MM_Inventory_ChangeUpgrade(upgrade, 1);
        INV_CONTENT(item) = item;
        AMMO(item) = (s8)CUR_CAPACITY(upgrade);
    }
    sRound.copiesGranted++;
    return true;
}

/**
 * GIVE ONE COPY. The single give path both `assumeOwnItem` and the A6 harvest
 * use, so the two sources of a copy cannot drift apart. A counter already at
 * its maximum absorbs the copy (counted in sCounterClamps); everything else goes
 * through MM's own `GiveItem(ConvertItem(...))`, whose progressive and set-item
 * arms bound themselves. #1652 A2's bag stand-ins are given by MmGiveBagStandIn.
 */
void MmGiveOneCopy(uint16_t riId) {
    if (MmGiveBagStandIn(riId)) {
        return;
    }
    const MmCounterInfo c = MmCounterFor(riId);
    if (c.kind != MmCounterKind::None) {
        const int max = MmCounterMax(riId, c);
        if (max >= 0 && MmCounterValue(c) >= max) {
            sCounterClamps++;
            sRound.copiesGranted++;
            return;
        }
    }
    Rando::GiveItem(Rando::ConvertItem((RandoItemId)riId));
    sRound.copiesGranted++;
}

// ============================================================================
// The vtable
// ============================================================================

int Snapshot(void* self) {
    (void)self;
    if (sSnapshot == nullptr) {
        sSnapshot = std::make_unique<SaveContext>();
    }
    if (sSnapshot == nullptr) {
        fprintf(stderr, "[MM ComboLogic] snapshot: allocation failed\n");
        return 0;
    }
    memcpy(sSnapshot.get(), &gSaveContext, sizeof(SaveContext));
    sSnapshotQueueDepth = MM_GameEvents_Queue().size();
    sSnapshotRegionTime = Rando::Logic::gCurrentRegionTime;
    sSnapshotWarpSongs = MM_WarpSongsMM_SnapshotOwned();
    sSnapshotLive = true;
    return 1;
}

void Restore(void* self) {
    (void)self;
    if (!sSnapshotLive || sSnapshot == nullptr) {
        // A restore with no live snapshot is a no-op rather than a revert to
        // whatever the buffer last held. The coordinator's teardown runs in
        // reverse over BOTH sides and may run after a bracket that never opened,
        // so this has to be safe to reach twice and safe to reach never having
        // snapped.
        return;
    }
    memcpy(&gSaveContext, sSnapshot.get(), sizeof(SaveContext));
    if (MM_GameEvents_Queue().size() > sSnapshotQueueDepth) {
        MM_GameEvents_Queue().resize(sSnapshotQueueDepth);
    }
    Rando::Logic::gCurrentRegionTime = sSnapshotRegionTime;
    MM_WarpSongsMM_RestoreOwned(sSnapshotWarpSongs);
    // The buffer stays allocated (it is reused every round) but stops being
    // LIVE, so a second restore cannot re-apply a stale save over newer state.
    sSnapshotLive = false;
}

int BeginQuery(void* self) {
    (void)self;
    // The one genuine refusal: with no region graph every later answer would be
    // "nothing is reachable", which is indistinguishable from a world in which
    // nothing is reachable. Refusing turns a bring-up ordering mistake into
    // RSBS_COMBO_LOGIC_ERR_ENGINE_REFUSED instead of a silently empty world.
    if (Rando::Logic::Regions.empty()) {
        fprintf(stderr, "[MM ComboLogic] beginQuery refused: Rando::Logic::Regions is empty (the registrars have not "
                        "run — MM_Rando_InitCore first)\n");
        sBeginQueryRefusals++;
        return 0;
    }
    // A1: MM has no starting-inventory reset. The round's starting state is the
    // save as snapshotted; all this engine resets is what it owns.
    sRound.inRound = true;
    sRound.regions.clear();
    sRound.checks.clear();
    sRound.regionTimeStates.clear();
    sRound.harvestedHosts.clear();
    sRound.withheldHosts.clear();
    sRound.copiesGranted = 0;
    sRound.expands = 0;
    sRound.travelAccepted = 0u;
    return 1;
}

void AssumeOwnItem(void* self, uint16_t ownItemId) {
    (void)self;
    // #1652 A2: a bag stand-in has no Items row, so the giveable test below would
    // drop it; it is the coordinator's credit of OoT's bag, given by
    // MmGiveBagStandIn inside MmGiveOneCopy.
    if (!Rando_IsSharedCreditStandIn(ownItemId) && !IsGiveableItemId(ownItemId)) {
        // Not an error the contract lets us report (the call returns void), so it
        // is logged and dropped. A sentinel here means the bag carried one, which
        // is the caller's bug.
        fprintf(stderr, "[MM ComboLogic] assumeOwnItem: id %u is not a giveable RandoItemId — ignored\n",
                (unsigned)ownItemId);
        return;
    }
    // A2: ONE CALL IS ONE COPY. No dedup — the coordinator never delivers a
    // copy twice — and counters stop at their maximum inside MmGiveOneCopy.
    MmGiveOneCopy(ownItemId);
}

/**
 * One complete reachability evaluation under the coordinator's partial
 * placement (A5 + A6).
 *
 * TERMINATION. The outer loop runs another pass only when the harvest granted at
 * least one copy from a host it had never harvested before this round, and every
 * harvest inserts that host into `sRound.harvestedHosts`, which is bounded by
 * the placements this engine holds. So the number of passes is bounded by the
 * number of MM-origin placements, plus one. This is the same closure
 * `ComputeReachableCheckSet` runs (Logic.cpp:408-456) and terminates for the
 * same reason.
 */
int Expand(void* self) {
    (void)self;
    int changed = 0;
    bool grantedThisPass = true;

    while (grantedThisPass) {
        grantedThisPass = false;

        Rando::Logic::ReachabilityCrawl crawl = Rando::Logic::CrawlReachableRegions(kMmArrivalEntrance);
        std::set<RandoCheckId> reached = Rando::Logic::EvaluateReachableChecks(crawl);

        // --- A8 (ADR 0010 answer O2): THE RESET-TIME GUARD, before anything reads
        // the answer. Under "Last Save" with the Song of Time unplayable (MM's
        // Shuffle Ocarina Buttons), the round reaches only the arrival nook; with no
        // playable song, not the Moon trials either. The MM Check Tracker applies
        // the same function to the same crawl, so the fill and the tracker agree
        // (Rando/Logic/ResetTimeGuard.h has the expressions and their OoTMM
        // lineage). The crossing stays a region fact: the tower interior is in the
        // nook. Monotone: the guard only lifts as the round's items grow, and the
        // A6/A7 grants below read the guarded set, so a nook round credits nothing
        // the player could not collect before a reset.
        (void)Rando::Logic::ApplyResetTimeGuard(crawl, reached);

        // --- did MM's answer SHRINK relative to what this round last reported?
        bool shrank = false;
        for (RandoRegionId regionId : sRound.regions) {
            if (crawl.reachableRegions.find(regionId) == crawl.reachableRegions.end()) {
                shrank = true;
                break;
            }
        }
        if (!shrank) {
            for (RandoCheckId randoCheckId : sRound.checks) {
                if (reached.find(randoCheckId) == reached.end()) {
                    shrank = true;
                    break;
                }
            }
        }
        if (shrank) {
            // A5: counted, logged, AND REPORTED. The assignment below is what
            // makes this visible to the coordinator's own monotone detector
            // (combo_logic.c:583-598) instead of being hidden behind a union
            // that keeps the candidate count flat.
            sShrinkObservations++;
            fprintf(stderr, "[MM ComboLogic] expand: a recompute came back SMALLER than this round's previous answer "
                            "— MM reachability is not monotone under the items granted (ADR 0010 §2.3). The smaller "
                            "set is what this round now reports.\n");
            changed = 1;
        }

        // --- did it GROW?
        if (!changed) {
            for (RandoRegionId regionId : crawl.reachableRegions) {
                if (sRound.regions.find(regionId) == sRound.regions.end()) {
                    changed = 1;
                    break;
                }
            }
        }
        if (!changed) {
            for (RandoCheckId randoCheckId : reached) {
                if (sRound.checks.find(randoCheckId) == sRound.checks.end()) {
                    changed = 1;
                    break;
                }
            }
        }

        // --- the round reports THIS recompute. Not a union (A5).
        sRound.regions = crawl.reachableRegions;
        sRound.checks = reached;
        sRound.regionTimeStates = crawl.regionTimeStates;

        // --- A6: harvest the coordinator's OWN-ORIGIN placements whose host is
        // now reached — ONCE PER HOST PER ROUND, so two hosts holding the same id
        // grant two copies and no host grants twice. MM's own vanilla and
        // fill-assigned check contents are NOT harvested: the coordinator's bag is
        // the authority on what this pair's world holds.
        for (const auto& entry : sHeld) {
            if (entry.second.item.originGame != (uint8_t)GAME_MM) {
                continue;
            }
            if (sRound.checks.find((RandoCheckId)entry.first) == sRound.checks.end()) {
                continue;
            }
            if (!IsGiveableItemId(entry.second.item.id)) {
                continue;
            }
            if (sRound.withheldHosts.count(entry.first) != 0) {
                continue; // ABI 6: a withheld host yields nothing this round
            }
            if (!sRound.harvestedHosts.insert(entry.first).second) {
                continue;
            }
            MmGiveOneCopy(entry.second.item.id);
            sHarvests++;
            grantedThisPass = true;
            changed = 1;
        }

        // --- A7 (#737): the FIXED contents of reached checks OUTSIDE the host
        // pool. When a caller hands this engine GeneratePools' check pool
        // (MM_ComboLogic_SetHostPool, the production seam), every graph check NOT
        // in it keeps the item GeneratePools left there: its vanilla item, because
        // that check's category is not shuffled (the boss remains on the shipped
        // profile, among ~1885 others). The player collects those in play and MM's
        // own fill counts them; a round that did not would prove Majora's
        // condition from the bag alone, which it cannot, and `beat-both` could
        // never hold on a profile that leaves anything fixed (#737). So each such
        // check grants its content ONCE PER ROUND when reached, through the same
        // clamps as every other copy — monotone, like the harvest above.
        //
        // NEVER a pooled check's content: that host's item is the coordinator's
        // to decide (its vanilla item is merely what GeneratePools pre-wrote). And
        // never a USER-EXCLUDED check's (`skipped`): it holds junk by the player's
        // choice. An excluded check whose vanilla item is junk is not `skipped`:
        // GeneratePools leaves it unshuffled with that item (#1399, upstream
        // 99ff06284), so it is granted here like any other fixed check. With no
        // host pool set (a caller that never ran GeneratePools) there is no
        // "outside", and nothing is granted — the pre-#737 behaviour.
        if (sHostPoolSet && sFixedGrantsEnabled) {
            for (RandoCheckId randoCheckId : sRound.checks) {
                const uint16_t check = (uint16_t)randoCheckId;
                if (std::binary_search(sHostPool.begin(), sHostPool.end(), check)) {
                    continue;
                }
                const RandoSaveCheck& fixedCheck = RANDO_SAVE_CHECKS[randoCheckId];
                if (fixedCheck.skipped || !IsGiveableItemId((uint16_t)fixedCheck.randoItemId)) {
                    continue;
                }
                if (sRound.withheldHosts.count(check) != 0) {
                    continue; // ABI 6: a withheld host yields nothing this round
                }
                if (!sRound.harvestedHosts.insert(check).second) {
                    continue;
                }
                MmGiveOneCopy((uint16_t)fixedCheck.randoItemId);
                sFixedHarvests++;
                grantedThisPass = true;
                changed = 1;
            }
        }
    }

    sRound.expands++;
    return changed;
}

int CrossingOpen(void* self) {
    (void)self;
    // Audit §4.5: the MM->OoT crossing is an exit on RR_CLOCK_TOWER_INTERIOR, so
    // the observable is that region's reachability. A region FACT — no region
    // file changes for increment 3 (audit amendment 3). Pure read. ADR 0010
    // answer O2's return direction is this fact with no reset term (OoTMM's
    // tower door is `true` without indoor ER): the reset-time guard (A8) keeps
    // the interior in its nook, so it never closes the crossing.
    return sRound.regions.find(RR_CLOCK_TOWER_INTERIOR) != sRound.regions.end() ? 1 : 0;
}

int CheckReached(void* self, uint16_t hostCheck) {
    (void)self;
    return sRound.checks.find((RandoCheckId)hostCheck) != sRound.checks.end() ? 1 : 0;
}

/** Shared body of the two enumerators. `reachedOnly` applies the reachability
 *  filter; both honour the contract's truncation rule (write at most `cap`,
 *  return the TOTAL) so a caller can distinguish truncation from exhaustion. */
int EnumerateHosts(uint16_t* out, int cap, bool reachedOnly) {
    int total = 0;
    for (uint16_t hostCheck : HostUniverse()) {
        if (sHeld.find(hostCheck) != sHeld.end()) {
            continue; // this coordinator already placed here (A3's occupancy)
        }
        if (reachedOnly && sRound.checks.find((RandoCheckId)hostCheck) == sRound.checks.end()) {
            continue;
        }
        if (out != nullptr && total < cap) {
            out[total] = hostCheck;
        }
        total++;
    }
    return total;
}

int ReachedEmptyHosts(void* self, uint16_t* out, int cap) {
    (void)self;
    return EnumerateHosts(out, cap, true);
}

int AllEmptyHosts(void* self, uint16_t* out, int cap) {
    (void)self;
    // Legal OUTSIDE a round: it consults the graph's check set and this engine's
    // own placement record, never the round's reached set or the save's
    // inventory.
    return EnumerateHosts(out, cap, false);
}

int GoalReached(void* self) {
    (void)self;
    // MM's own MM_GOAL, not a restatement of it: PR #690 authored
    // MmGoalMajoraDefeated as "RR_MOON_MAJORAS_LAIR reachable AND
    // CanDefeatMajora()" (ADR 0010 D1's two conjuncts), and lair reachability
    // stays exactly where MM authored it. The crawl handed over carries this
    // round's ACCUMULATED regions, which is the set the round's other answers
    // are about.
    Rando::Logic::ReachabilityCrawl crawl;
    crawl.reachableRegions = sRound.regions;
    crawl.regionTimeStates = sRound.regionTimeStates;
    return Rando::Logic::MmGoalMajoraDefeated(crawl) ? 1 : 0;
}

/**
 * `triforcePieces` (ABI 4, ADR 0010 answer O10): MM's half of the ONE shared
 * piece count — `foundTriforcePieces` in the snapshotted live save, which is
 * where this engine's give path (MmGiveOneCopy, for both `assumeOwnItem` and
 * the per-host harvest) puts every piece the round granted, clamped at the
 * seed's `RO_TRIFORCE_PIECES_MAX`. A pure read; the round's restore puts the
 * counter back with the rest of the save.
 */
int TriforcePieces(void* self) {
    (void)self;
    if (!sRound.inRound) {
        return 0;
    }
    return (int)gSaveContext.save.shipSaveInfo.rando.foundTriforcePieces;
}

int Place(void* self, uint16_t hostCheck, SharedItem item) {
    (void)self;
    if (item.originGame != (uint8_t)GAME_OOT && item.originGame != (uint8_t)GAME_MM) {
        fprintf(stderr, "[MM ComboLogic] place: item carries no origin\n");
        return 0;
    }
    if (IsUnconditionallyExcluded((RandoCheckId)hostCheck)) {
        fprintf(stderr, "[MM ComboLogic] place: check %u is not a legal MM host\n", (unsigned)hostCheck);
        return 0;
    }

    // IDEMPOTENT for the same (host, item). The coordinator re-applies its whole
    // table after every restore, so this is a hard requirement rather than a
    // nicety — see the header's amendment 1.
    const auto existing = sHeld.find(hostCheck);
    if (existing != sHeld.end()) {
        if (!SameItem(existing->second.item, item)) {
            fprintf(stderr, "[MM ComboLogic] place: check %u already holds a different item (origin %u id %u)\n",
                    (unsigned)hostCheck, (unsigned)existing->second.item.originGame,
                    (unsigned)existing->second.item.id);
            return 0;
        }
        // Re-apply the save write: a restore has probably just undone it. The
        // PRIOR values recorded on the first place stay untouched, so a later
        // clearPlacements still puts back what the world originally held.
        RandoSaveCheck& reapply = RANDO_SAVE_CHECKS[hostCheck];
        reapply.randoItemId = (item.originGame == (uint8_t)GAME_MM) ? (RandoItemId)item.id : RI_JUNK;
        reapply.shuffled = true;
        return 1;
    }

    RandoSaveCheck& randoSaveCheck = RANDO_SAVE_CHECKS[hostCheck];
    HeldPlacement held;
    held.item = item;
    held.priorItemId = randoSaveCheck.randoItemId;
    held.priorShuffled = randoSaveCheck.shuffled;
    held.priorSkipped = randoSaveCheck.skipped;

    if (item.originGame == (uint8_t)GAME_MM) {
        if (!IsGiveableItemId(item.id)) {
            fprintf(stderr, "[MM ComboLogic] place: MM-origin id %u is not a real item\n", (unsigned)item.id);
            return 0;
        }
        // The fill's own write, verbatim (GlitchlessLogic.cpp): the check's
        // assigned item plus the shuffled bit. It does NOT grant — placing is not
        // holding, and the coordinator decides when an item counts as held.
        randoSaveCheck.randoItemId = (RandoItemId)item.id;
    } else {
        // JUNK COVER. A raw RG_* must never enter MM's tables (ADR 0002), so the
        // host physically holds the legal junk-class MM filler and the foreign
        // identity stays in the coordinator's table — which is also what the
        // check degrades to if that table is ever absent (Foreign.cpp's
        // documented degradation). RI_JUNK is the legal filler GeneratePools
        // itself injects; RI_NONE and RI_UNKNOWN are RITYPE_JUNK but are not
        // items, and are never used here.
        randoSaveCheck.randoItemId = RI_JUNK;
    }
    randoSaveCheck.shuffled = true;
    sHeld.emplace(hostCheck, held);
    return 1;
}

void ClearPlacements(void* self) {
    (void)self;
    // Ascending host order (std::map), restoring exactly the three fields
    // `place` overwrote. Nothing else is touched: not the graph, not a check this
    // coordinator never placed on, not MM's own restricted placements.
    for (const auto& entry : sHeld) {
        RandoSaveCheck& randoSaveCheck = RANDO_SAVE_CHECKS[entry.first];
        randoSaveCheck.randoItemId = entry.second.priorItemId;
        randoSaveCheck.shuffled = entry.second.priorShuffled;
        randoSaveCheck.skipped = entry.second.priorSkipped;
    }
    sHeld.clear();
}

/**
 * May an OoT-origin item be placed on this MM host (combo_logic.h ABI 5)? Only on
 * the host class MM's foreign give path delivers from — the class the forward
 * overlay pass always used (Rando::Foreign::IsForeignHostClass, Foreign.cpp):
 * a check whose `.eligible` bit game code arms on the ordinary CheckQueue path,
 * (#800 pass 1) a shop slot, whose purchase delivers through the same foreign
 * give, or (#800 pass 2) a Tingle map slot, whose sale arms `.eligible` for the
 * CheckQueue path. A crossing anywhere else would leave the player
 * holding the RI_JUNK cover instead of the item.
 */
int HostAcceptsForeign(void* self, uint16_t hostCheck) {
    (void)self;
    return Rando::Foreign::IsForeignHostClass((RandoCheckId)hostCheck) ? 1 : 0;
}

// ============================================================================
// THE HOST GROUPS (combo_logic.h ABI 9, `hostGroups`; #1502)
// ============================================================================
//
// MM's groups are 2Ship's confinement groups (PlacementConstraints.cpp), one bit
// each in MM's own namespace: bit g for CheckIdToConfinementGroup == g. A dungeon
// check is in its dungeon's group whatever the options say (SceneIdToDungeon, the
// boss rooms and both Stone Tower scenes included); a song check is in the song
// group only under Song Locations. Rows are confined by the same functions
// (MM_ComboLogic_PoolRowConfineMasks), so "host in the row's group" is exactly
// 2Ship's IsItemAllowedAtCheck. Both read RANDO_SAVE_OPTIONS, which at the paired
// creation is the frozen MM profile OnFileCreate copied in.

/** Group `group` as a mask bit; 0 for "no group" (-1) or a group past 23. MM's
 *  groups live below bit 24: the top byte is combo-wide (combo_logic.h ABI 11). */
uint32_t MmConfinementBit(int group) {
    return (group >= 0 && group < 24) ? (1u << group) : 0u;
}

// 2Ship's song group (PlacementConstraints.cpp CONFINEMENT_GROUP_SONGS) must stay a
// local bit, below the combo-wide range.
static_assert(DUNGEON_SCENE_INDEX_STONE_TOWER_TEMPLE_BOSS + 1 < 24,
              "MM's confinement groups must stay below the combo-wide bits (combo_logic.h ABI 11)");

/** Is `check` one of MM's eleven song checks (RCTYPE_SONG)? `find`, never
 *  `operator[]`. */
bool MmIsSongCheck(uint16_t check) {
    const auto it = Rando::StaticData::Checks.find((RandoCheckId)check);
    return it != Rando::StaticData::Checks.end() && it->second.randoCheckType == RCTYPE_SONG;
}

/** The group bits of `check` read off the live save's options. `find`, never
 *  `operator[]`: an unknown id must not insert a Checks row. Under the shared song
 *  pool (#1542) a song check answers the combo-wide song group instead of 2Ship's
 *  local one, so either game's songs may use it. */
uint32_t MmHostGroupsLive(uint16_t check) {
    if (Rando::StaticData::Checks.find((RandoCheckId)check) == Rando::StaticData::Checks.end()) {
        return 0u;
    }
    if (MM_ComboLogic_SongPoolUnionLive() && MmIsSongCheck(check)) {
        return RSBS_COMBO_GROUP_SONG_LOCATIONS;
    }
    return MmConfinementBit(Rando::Logic::CheckIdToConfinementGroup((RandoCheckId)check));
}

/** A group mask's name for a refusal ("Woodfall Temple"); the dungeon groups are
 *  SceneIdToDungeon's indices, the song group is the one after the boss rooms. */
std::string MmConfinementGroupName(uint32_t mask) {
    std::string out;
    for (int g = 0; g < 32; ++g) {
        if ((mask & (1u << g)) == 0u) {
            continue;
        }
        const char* name = nullptr;
        switch (g) {
            case DUNGEON_SCENE_INDEX_WOODFALL_TEMPLE:
                name = "Woodfall Temple";
                break;
            case DUNGEON_SCENE_INDEX_SNOWHEAD_TEMPLE:
                name = "Snowhead Temple";
                break;
            case DUNGEON_SCENE_INDEX_GREAT_BAY_TEMPLE:
                name = "Great Bay Temple";
                break;
            case DUNGEON_SCENE_INDEX_STONE_TOWER_TEMPLE:
                name = "Stone Tower Temple";
                break;
            case DUNGEON_SCENE_INDEX_STONE_TOWER_TEMPLE_BOSS + 1:
                name = "Song Locations";
                break;
            case 24: // RSBS_COMBO_GROUP_SONG_LOCATIONS (#1542)
                name = "Song Locations (both games)";
                break;
            default:
                break;
        }
        if (!out.empty()) {
            out += " or ";
        }
        out += (name != nullptr) ? name : ("group " + std::to_string(g));
    }
    return out.empty() ? std::string("no group") : out;
}

/** The host pool's group bits, cached by MM_ComboLogic_SetHostPool so a draw never
 *  reads the save. Empty (and `sHostGroupsCached` false) without a pool. */
std::unordered_map<uint16_t, uint32_t> sHostGroupMask;
bool sHostGroupsCached = false;

uint32_t HostGroups(void* self, uint16_t hostCheck) {
    (void)self;
    if (sHostGroupsCached) {
        const auto it = sHostGroupMask.find(hostCheck);
        return (it != sHostGroupMask.end()) ? it->second : 0u;
    }
    return MmHostGroupsLive(hostCheck);
}

/** `wideGroups` (combo_logic.h ABI 11): the combo-wide song group under exactly
 *  the condition MmHostGroupsLive answers it for (#1542 S3 amendment, section D),
 *  so an MM half that is not at Song Locations declares none and the coordinator
 *  refuses a request that carries it. */
uint32_t MmWideGroups(void* self) {
    (void)self;
    return MM_ComboLogic_SongPoolUnionLive() ? RSBS_COMBO_GROUP_SONG_LOCATIONS : 0u;
}

void EndQuery(void* self) {
    (void)self;
    sEndQueryCalls++;
    if (!sRound.inRound) {
        // SAFE AFTER A FAILED beginQuery AND SAFE TWICE. The coordinator's
        // teardown is allowed to reach here on a bracket that never opened (a
        // snapshot taken, then beginQuery refused), and an engine that "restored
        // its coupling" unconditionally would undo state it never set. MM has no
        // live coupling to re-point — that obligation is OoT's
        // `Logic::mSaveContext` (audit §1.8 / §4.4) — so there is genuinely
        // nothing to do, and saying so is the whole content of this branch.
        sRedundantEndQueries++;
        return;
    }
    sRound.inRound = false;
    sRound.regions.clear();
    sRound.checks.clear();
    sRound.regionTimeStates.clear();
    sRound.harvestedHosts.clear();
    sRound.withheldHosts.clear();
    sRound.copiesGranted = 0;
    sRound.travelAccepted = 0u;
}

/**
 * `withholdHost` (combo_logic.h ABI 6): for the rest of this round, `hostCheck`
 * yields nothing — neither its coordinator placement (A6) nor, outside the host
 * pool, its fixed content (A7). The host stays in the round's reached set; only
 * the grant is skipped. Only inside a round: `beginQuery` and `endQuery` both
 * clear the set.
 */
void WithholdHost(void* self, uint16_t hostCheck) {
    (void)self;
    if (!sRound.inRound) {
        return;
    }
    sRound.withheldHosts.insert(hostCheck);
}

/**
 * `travelFacts` (combo_logic.h ABI 10, #1169 XW9): MmComboTravelFactsNow over the
 * round's save, which after `expand` holds every copy the round granted. 0
 * outside a round.
 */
uint32_t TravelFacts(void* self) {
    (void)self;
    if (!sRound.inRound) {
        return 0u;
    }
    return MmComboTravelFactsNow();
}

/** `acceptTravelFacts` (ABI 10): OoT's Soaring fact for the rest of the round; the
 *  next `expand`'s crawl reads it through the root's owl landings. */
void AcceptTravelFacts(void* self, uint32_t facts) {
    (void)self;
    if (!sRound.inRound) {
        return;
    }
    sRound.travelAccepted |= facts & RSBS_COMBO_TRAVEL_INTO_MM;
}

// ============================================================================
// THE ALL LOCATIONS RUNG (combo_logic.h ABI 8, `allLocations`)
// ============================================================================
//
// MM's locations are its HOST UNIVERSE: the check pool GeneratePools built under
// the frozen profile (MM_ComboLogic_SetHostPool), or the graph's check set when no
// pool was handed in. A check outside the pool keeps its vanilla item (A7) and is
// not a location the pair's fill decides, which is the line the operator's ruling
// draws for MM (2026-11-02).
//
// THE CURATED EXCLUSIONS. OoTMM keeps one hand-curated, settings-conditioned list
// of locations its own logic makes unreachable by construction (removeLocations,
// transform.ts ~1368-1580) and drops them from the All Locations obligation.
// Neither port had one. This is MM's: a check listed here, while its condition
// holds for the FROZEN profile, is left out of `allLocations`, so the pre-flight
// does not demand it. It still is a host, and it still is never a candidate under
// a proving rung (a candidate must be reached), so it only ever receives MM's own
// filler from the leftover pass: OoTMM's "junk those locations" by construction.
// Only the All Locations rung reads this list, and that is the DEFAULT rung since
// #1367 R5, so an entry moves every default world that meets its condition (a
// golden re-pin and an RSBS_GENERATOR_VERSION bump).
//
// EVERY ENTRY CARRIES ITS REASON. The list starts EMPTY on purpose: no entry is
// added on a guess. The audit is combo-logic-measure's ALL LOCATIONS leg, which
// runs the pre-flight over the profile's real pools and prints every location it
// cannot reach by name; an entry belongs here only when that print names a check
// whose unreachability is a fact of the settings (and the reason says which).
// #1367 R5 ran the PRODUCTION pre-flight over thirteen profiles (the seven golden
// profiles that fill; plentiful, armed and maximal with every location category shuffled;
// the beat-oot, beat-mm and beat-either goals): it reached every MM check in
// every one, so this list stays empty. The one it missed before (the West Clock
// Town bank's heart piece: the Giant's Wallet) was the shared wallet counted in
// one game only, fixed by THE SHARED-QUANTITY CREDIT (combo_logic.h). The
// measurement rows' B8 and M3e still print it, because their OoT half is placed
// natively and so credits MM nothing; that is their approximation, not the
// settings.
struct MmCuratedExclusion {
    RandoCheckId check;
    bool (*applies)();  // over the FROZEN profile (RANDO_SAVE_OPTIONS); nullptr = always
    const char* reason; // why no seed can reach it under those settings
};
const std::vector<MmCuratedExclusion>& MmCuratedExclusions() {
    static const std::vector<MmCuratedExclusion> kList = {};
    return kList;
}

bool IsCuratedUnreachable(uint16_t check) {
    for (const MmCuratedExclusion& entry : MmCuratedExclusions()) {
        if ((uint16_t)entry.check == check && (entry.applies == nullptr || entry.applies())) {
            return true;
        }
    }
    return false;
}

int AllLocations(void* self, uint16_t* out, int cap) {
    (void)self;
    // Legal OUTSIDE a round, like AllEmptyHosts: the universe and the curated list
    // only, never the round's reached set. Ascending (the universe is a sorted
    // set), which is the order contract.
    int total = 0;
    for (const uint16_t check : HostUniverse()) {
        if (IsCuratedUnreachable(check)) {
            continue;
        }
        if (out != nullptr && total < cap) {
            out[total] = check;
        }
        total++;
    }
    return total;
}

const ComboLogicEngine kMmEngine = {
    /* abiVersion        */ RSBS_COMBO_LOGIC_ENGINE_ABI,
    /* self              */ nullptr,
    /* beginQuery        */ BeginQuery,
    /* assumeOwnItem     */ AssumeOwnItem,
    /* expand            */ Expand,
    /* crossingOpen      */ CrossingOpen,
    /* checkReached      */ CheckReached,
    /* reachedEmptyHosts */ ReachedEmptyHosts,
    /* allEmptyHosts     */ AllEmptyHosts,
    /* goalReached       */ GoalReached,
    /* place             */ Place,
    /* clearPlacements   */ ClearPlacements,
    /* endQuery          */ EndQuery,
    /* snapshot          */ Snapshot,
    /* restore           */ Restore,
    /* triforcePieces    */ TriforcePieces,
    /* hostAcceptsForeign*/ HostAcceptsForeign,
    /* withholdHost      */ WithholdHost,
    /* allLocations      */ AllLocations,
    /* hostGroups        */ HostGroups,
    /* travelFacts       */ TravelFacts,
    /* acceptTravelFacts */ AcceptTravelFacts,
    /* wideGroups        */ MmWideGroups,
};

/**
 * File-scope registrar, the same shape as the (retired) kForeignPoolMMV1's was. Registration STORES A POINTER and calls
 * nothing, so running it at static-initialisation time is safe in both directions: the coordinator's registry is a
 * zero-initialised static array with no dynamic initialiser of its own, and none of the functions above runs until
 * somebody drives the vtable. It deliberately does NOT go through RegisterShipInitFunc — this engine must be published
 * whether or not MM's rando bring-up has run, so that a caller who forgets the bring-up gets BeginQuery's loud refusal
 * instead of RSBS_COMBO_LOGIC_ERR_NO_ENGINE, which would read as "MM was not built in".
 */
struct ComboLogicEngineRegistrar {
    ComboLogicEngineRegistrar() {
        Combo_Logic_RegisterEngine(GAME_MM, &kMmEngine);
    }
};
const ComboLogicEngineRegistrar gComboLogicEngineRegistrar;

// ============================================================================
// ADR 0010 O7: NAMES FOR THE CROSSING STORE (the one spoiler's crossing section)
// ============================================================================
//
// The MM half of the describer pair foreign_items.h declares: an MM item id or
// an MM check id answered with a stable name from MM's static tables, nothing
// else handed across (ADR 0002). `find`, never `operator[]`: the tables are
// std::maps and an operator[] miss would insert a row.
const char* MmComboDescribeItem(uint16_t id) {
    const auto it = Rando::StaticData::Items.find((RandoItemId)id);
    if (id == 0 || it == Rando::StaticData::Items.end()) {
        return nullptr;
    }
    // The DISPLAY name ("Lens of Truth"), not the enum-spelled spoilerName
    // ("RI_LENS"): the same kind of name OoT's describer serves, and the one a
    // pickup sentence, a tracker row and the combo spoiler all print (ADR 0010
    // increment 3 routes every crossing's presentation through here). MM display
    // names are not unique, so the (origin, name) inverse resolves an MM name to
    // its LOWEST id; the only reader that depends on the inverse (MM's
    // spoiler-LOAD "foreign" section) reads OoT-origin names only.
    return it->second.name;
}

const char* MmComboDescribeCheck(uint16_t check) {
    const auto it = Rando::StaticData::Checks.find((RandoCheckId)check);
    if (check == 0 || it == Rando::StaticData::Checks.end()) {
        return nullptr;
    }
    return it->second.name;
}

/** MM's article with the trailing space the describer contract carries (MM's
 *  own table stores "the" / "a" / "an" / "" and GetItemName adds the space). */
const char* MmComboDescribeArticle(uint16_t id) {
    const auto it = Rando::StaticData::Items.find((RandoItemId)id);
    if (id == 0 || it == Rando::StaticData::Items.end()) {
        return nullptr;
    }
    const char* article = it->second.article;
    if (article == nullptr || article[0] == '\0') {
        return "";
    }
    if (strcmp(article, "the") == 0) {
        return "the ";
    }
    if (strcmp(article, "a") == 0) {
        return "a ";
    }
    if (strcmp(article, "an") == 0) {
        return "an ";
    }
    return nullptr; // an article this mapping does not know: no article rather than a wrong one
}

// No icon: an MM item arriving in MM builds its own toast (BuildArrivalToast,
// ForeignItemsSingleExe.cpp), so nothing asks the describer for one. #1481: a
// Progressive Time found in Ocarina of Time is shown as the half-day it grants.
const ComboGameDescriber kMmComboDescriber = { MmComboDescribeItem, MmComboDescribeCheck, MmComboDescribeArticle,
                                               nullptr, MM_ForeignItem_PresentItem };

/** Same shape as the engine registrar above: stores a pointer, calls nothing. */
struct MmComboDescriberRegistrar {
    MmComboDescriberRegistrar() {
        Combo_RegisterGameDescriber((uint8_t)GAME_MM, &kMmComboDescriber);
    }
};
const MmComboDescriberRegistrar gMmComboDescriberRegistrar;

} // namespace

// ============================================================================
// The seam + diagnostics surface (extern "C", game-neutral scalars only)
// ============================================================================

/**
 * Supply the HOST POOL explicitly (A3). `checks` is an array of MM check ids in
 * the caller's own order; the engine re-sorts ascending and drops rows it would
 * never host on, because the contract makes host order a function of the
 * engine's table rather than of the caller. `checks == NULL` or `count <= 0`
 * restores the default (the region graph's whole check set).
 *
 * THIS IS THE INCREMENT-4 SEAM, and it exists because `GeneratePools` — the one
 * place that knows MM's real pool — rolls prices from `Ship_Random` and so may
 * never be called from inside a query. Whoever runs `GeneratePools` once before
 * the coordinator hands its `checkPool` in through here.
 */
extern "C" void MM_ComboLogic_SetHostPool(const uint16_t* checks, int count) {
    sHostGroupMask.clear();
    sHostGroupsCached = false;
    if (checks == nullptr || count <= 0) {
        sHostPool.clear();
        sHostPoolSet = false;
        return;
    }
    std::set<uint16_t> unique;
    for (int i = 0; i < count; ++i) {
        if (!IsUnconditionallyExcluded((RandoCheckId)checks[i])) {
            unique.insert(checks[i]);
        }
    }
    sHostPool.assign(unique.begin(), unique.end());
    sHostPoolSet = true;
    // THE HOST GROUPS (#1502): each host's group bits, read once, here, where the
    // live save is the creation's (GeneratePools just built this pool from it).
    for (const uint16_t host : sHostPool) {
        const uint32_t groups = MmHostGroupsLive(host);
        if (groups != 0u) {
            sHostGroupMask[host] = groups;
        }
    }
    sHostGroupsCached = true;
}

/** TEST BRIDGE (#1502): the group bits MM's engine answers `hostGroups` with for
 *  `check` right now (the cache MM_ComboLogic_SetHostPool filled, or the live save
 *  without a pool). Exactly what the coordinator reads; never recomputed. */
extern "C" uint32_t MM_ComboLogic_HostGroupsFor(uint16_t check) {
    return HostGroups(nullptr, check);
}

/** TEST BRIDGE (#1502): MM's own engine vtable, whatever the coordinator's
 *  registry holds right now (a stub row earlier in `--test all` may have
 *  unregistered it). */
extern "C" const ComboLogicEngine* MM_ComboLogic_TestEngine(void) {
    return &kMmEngine;
}

/**
 * Logic.h's CAN_OOT_SOAR_TO_OWL (#1169 XW9): has this coordinator round accepted
 * OoT's Song of Soaring fact? False outside a round, so MM's own glitchless fill
 * and every crawl outside the coordinator read the root's owl landings exactly as
 * before; the one exception is the check tracker's second crawl (#1169 XW11,
 * MM_ComboLogic_SetTrackerSoaring), armed from the frozen world.
 */
extern "C" bool MM_ComboLogic_OoTSoaringTravel(void) {
    if (sMmTravelTestArmed) {
        return sMmTravelTestValue;
    }
    if (!sRound.inRound && sMmTrackerSoaring) {
        return true; // #1169 XW11: the check tracker's second crawl, never a round's (no edge hit)
    }
    const bool open = sRound.inRound && (sRound.travelAccepted & RSBS_COMBO_TRAVEL_INTO_MM) != 0u;
    if (open) {
        sMmTravelEdgeHits++; // never with every warp-song rule off
    }
    return open;
}

/** #1169 XW11: arm (@p on nonzero) or disarm the check tracker's Soaring fact for
 *  the crawl that follows. Only MM's ComputeChecksInLogic calls it, around its
 *  second crawl. */
extern "C" void MM_ComboLogic_SetTrackerSoaring(int on) {
    sMmTrackerSoaring = on != 0;
}

/** TEST BRIDGE (tracker-warp-travel): whether the tracker's Soaring fact is armed. */
extern "C" int MM_ComboLogic_TestTrackerSoaring(void) {
    return sMmTrackerSoaring ? 1 : 0;
}

/** TEST BRIDGE (combo-warp-travel-rounds): the crawl's reads of a delivered
 *  Soaring fact since the last reset; @p reset 1 clears the count after reading. */
extern "C" int MM_ComboLogic_TestSoaringTravelHits(int reset) {
    const int hits = sMmTravelEdgeHits;
    if (reset != 0) {
        sMmTravelEdgeHits = 0;
    }
    return hits;
}

/** TEST BRIDGE (mm-warp-travel-edges): arm (@p armed 1) the accessor to answer
 *  @p value, or disarm it. */
extern "C" void MM_ComboLogic_TestSoaringTravelSeam(int armed, int value) {
    sMmTravelTestArmed = armed != 0;
    sMmTravelTestValue = value != 0;
}

/** TEST BRIDGE: MM's `travelFacts` decision (MmComboTravelFactsNow) over the live
 *  save, inside a round or not. */
extern "C" uint32_t MM_ComboLogic_TestTravelFactsNow(void) {
    return MmComboTravelFactsNow();
}

namespace {
std::vector<uint16_t> sSavedHostPool;
bool sSavedHostPoolSet = false;
std::unordered_map<uint16_t, uint32_t> sSavedHostGroupMask;
bool sSavedHostGroupsCached = false;
} // namespace

/** TEST BRIDGE (#1502): snapshot the host pool and its cached groups (Save), and
 *  put that snapshot back verbatim (Restore), so a lock that replaces the pool
 *  leaves the one it found, groups included, without recomputing them from the
 *  live save. One snapshot; Restore without a Save restores "no pool". */
extern "C" void MM_ComboLogic_TestSaveHostPool(void) {
    sSavedHostPool = sHostPool;
    sSavedHostPoolSet = sHostPoolSet;
    sSavedHostGroupMask = sHostGroupMask;
    sSavedHostGroupsCached = sHostGroupsCached;
}

extern "C" void MM_ComboLogic_TestRestoreHostPool(void) {
    sHostPool = sSavedHostPool;
    sHostPoolSet = sSavedHostPoolSet;
    sHostGroupMask = sSavedHostGroupMask;
    sHostGroupsCached = sSavedHostGroupsCached;
    sSavedHostPool.clear();
    sSavedHostPoolSet = false;
    sSavedHostGroupMask.clear();
    sSavedHostGroupsCached = false;
}

/**
 * THE HOST GROUPS' ROW HALF (#1502): each MM pool row's confinement mask, the bit of
 * its 2Ship group (RandoItemIdToConfinementGroup over the live save's options, the
 * frozen MM profile at the paired creation), 0 when it may go anywhere. Own Dungeon
 * confines a key, boss key or dungeon fairy to its dungeon; Song Locations confines
 * a song-location song to the song checks. Returns how many rows are confined.
 */
extern "C" int MM_ComboLogic_PoolRowConfineMasks(const uint16_t* items, int count, uint32_t* outMasks) {
    int confined = 0;
    // THE SHARED SONG POOL (#1542, ruling D1): OoTMM's songs (ItemGroups.SONGS)
    // carry the combo-wide song group instead of 2Ship's local one, so they may
    // sit on a song check of either game. Read once: a pure function of the
    // frozen settings.
    const bool songUnion = MM_ComboLogic_SongPoolUnionLive();
    constexpr int kDungeonCount = DUNGEON_SCENE_INDEX_STONE_TOWER_TEMPLE + 1;
    int fairyQuota[kDungeonCount];
    for (int d = 0; d < kDungeonCount; ++d) {
        fairyQuota[d] = Rando::Logic::OwnDungeonStrayFairyQuota(d);
    }
    for (int i = 0; i < count && items != nullptr && outMasks != nullptr; ++i) {
        uint32_t mask = 0u;
        const RandoItemId ri = (RandoItemId)items[i];
        if (items[i] < (uint16_t)RI_MAX && Rando::StaticData::Items.find(ri) != Rando::StaticData::Items.end()) {
            if (songUnion && MM_ComboLogic_IsPairSongItem(items[i])) {
                mask = RSBS_COMBO_GROUP_SONG_LOCATIONS;
            } else {
                const int group = Rando::Logic::RandoItemIdToConfinementGroup(ri);
                if (group >= 0 && group < kDungeonCount &&
                    Rando::StaticData::Items[ri].randoItemType == RITYPE_STRAY_FAIRY) {
                    if (fairyQuota[group] > 0) {
                        --fairyQuota[group];
                        mask = MmConfinementBit(group);
                    }
                } else {
                    mask = MmConfinementBit(group);
                }
            }
        }
        outMasks[i] = mask;
        confined += (mask != 0u) ? 1 : 0;
    }
    return confined;
}

static_assert(RSBS_COMBO_GROUP_SONG_LOCATIONS == (1u << 24), "MmConfinementGroupName names bit 24 the song pool");

extern "C" bool MM_ComboLogic_SongPoolUnionLive(void) {
    return OoT_ComboLogic_SongPoolUnion() && RANDO_SAVE_OPTIONS[RO_SHUFFLE_SONGS] == RO_SONG_SHUFFLE_SONG_LOCATIONS;
}

extern "C" bool MM_ComboLogic_IsPairSongItem(uint16_t id) {
    if (id >= (uint16_t)RI_MAX) {
        return false;
    }
    switch ((RandoItemId)id) {
        // #1169 XW5's six OoT warp songs in MM (pooled only under their hidden
        // rules): OoTMM's solve.ts places every ItemGroups.SONGS item with songs.
        case RI_SONG_MINUET:
        case RI_SONG_BOLERO:
        case RI_SONG_SERENADE:
        case RI_SONG_REQUIEM:
        case RI_SONG_NOCTURNE:
        case RI_SONG_PRELUDE:
        // #1587 stage D: MM's own Sun's Song and Saria's Song (MM's rows, pooled only
        // unshared; MM has no check for either, so IsSongLocationItem misses them).
        // OoTMM's MM_SONG_SUN and MM_SONG_SARIA are in ItemGroups.SONGS too.
        case RI_SONG_SUN:
        case RI_SONG_SARIA:
            return true;
        default:
            return Rando::Logic::IsSongLocationItem((RandoItemId)id);
    }
}

/**
 * #1169 XW15 / #1561: the MM check that holds shared song @p ri as its FIXED content.
 * Under MM's Shuffle Songs Vanilla (in a paired world only OoT's Off gives it,
 * Combo_PairSongsMmValue, hence RSBS_SONG_SPOTS_OFF, as GeneratePools asks) with the
 * song's shared rule frozen on (Combo_SharedWarpSongFixedAtHome), that is the
 * Southern Swamp song check for Song of Soaring or Romani Ranch / Beneath the
 * Graveyard / Clock Tower Roof for Epona's Song / Song of Storms / Song of Time,
 * which GeneratePools left out of the check pool with its vanilla item
 * (RsbsReleasesVanillaSharedSong): a song check holding @p ri that is neither
 * shuffled, skipped nor in the host pool. -1 in every other world and for an id with
 * no such check (MM's six "(MM)" warp songs have none, and #1587's shared Sun's Song
 * and Saria's Song have none: their one default check is OoT's). combo_single_bag.c names the
 * answer as a fixed credit, so OoT's logic holds the song once MM's logic reaches the
 * check. Read at the creation, where the live save is the one GeneratePools just
 * built.
 */
extern "C" int MM_ComboLogic_FixedSharedSongHost(uint16_t ri) {
    if (ri >= (uint16_t)RI_MAX || RANDO_SAVE_OPTIONS[RO_SHUFFLE_SONGS] != RO_SONG_SHUFFLE_VANILLA ||
        !Combo_SharedWarpSongFixedAtHome(GAME_MM, ri, RSBS_SONG_SPOTS_OFF)) {
        return -1;
    }
    for (const auto& [randoCheckId, randoStaticCheck] : Rando::StaticData::Checks) {
        if (randoStaticCheck.randoCheckType != RCTYPE_SONG || randoCheckId == RC_UNKNOWN) {
            continue;
        }
        const RandoSaveCheck& check = RANDO_SAVE_CHECKS[randoCheckId];
        if (check.shuffled || check.skipped || (uint16_t)check.randoItemId != ri) {
            continue;
        }
        if (sHostPoolSet && std::binary_search(sHostPool.begin(), sHostPool.end(), (uint16_t)randoCheckId)) {
            continue;
        }
        return (int)randoCheckId;
    }
    return -1;
}

/** TEST BRIDGE (#1169 XW15): MM check @p rc's item when the check is fixed (neither
 *  shuffled nor skipped), else -1: a vanilla check holding its own item. */
extern "C" int MM_ComboLogic_TestFixedCheckItem(uint16_t rc) {
    if (rc == (uint16_t)RC_UNKNOWN || rc >= (uint16_t)RC_MAX) {
        return -1;
    }
    const RandoSaveCheck& check = RANDO_SAVE_CHECKS[rc];
    return (check.shuffled || check.skipped) ? -1 : (int)check.randoItemId;
}

/** TEST BRIDGE (#1169 XW15): MM's Song of Soaring check, RC_SOUTHERN_SWAMP_SONG_OF_SOARING,
 *  for rows that cannot name MM's enums. */
extern "C" int MM_ComboLogic_TestSwampSoaringCheck(void) {
    return (int)RC_SOUTHERN_SWAMP_SONG_OF_SOARING;
}

extern "C" uint32_t MM_ComboLogic_ExcludedSongChecks(void) {
    // Under Song Locations GeneratePools leaves a player-excluded song check out of
    // the check pool (vanilla, its song unpooled), and under the shared song pool
    // it is the only song check left out (no surplus step), so the song checks
    // missing from the host pool this fill was handed are the excluded ones.
    if (!sHostPoolSet) {
        return 0u;
    }
    uint32_t n = 0u;
    for (const auto& [randoCheckId, randoStaticCheck] : Rando::StaticData::Checks) {
        if (randoStaticCheck.randoCheckType == RCTYPE_SONG &&
            !std::binary_search(sHostPool.begin(), sHostPool.end(), (uint16_t)randoCheckId)) {
            n++;
        }
    }
    return n;
}

/**
 * THE PATH-HINT SONG RULE (#1502; OoTMM locations.ts isLocationFullyShuffled with
 * `songs: klass === 'path'`): an MM song-location song is no Way of the Hero
 * candidate while MM's frozen Shuffle Songs is not Anywhere. Read at the creation
 * (Combo_Woth_RunAtCreation), where RANDO_SAVE_OPTIONS is the frozen MM profile.
 * Under the shared song pool (#1542) the rule covers OoTMM's whole song set
 * (MM_ComboLogic_IsPairSongItem), the six XW5 warp songs included.
 */
extern "C" int MM_ComboLogic_PathHintSkipsItem(uint16_t id) {
    if (id >= (uint16_t)RI_MAX || RANDO_SAVE_OPTIONS[RO_SHUFFLE_SONGS] == RO_SONG_SHUFFLE_ANYWHERE) {
        return 0;
    }
    if (MM_ComboLogic_SongPoolUnionLive()) {
        return MM_ComboLogic_IsPairSongItem(id) ? 1 : 0;
    }
    return Rando::Logic::IsSongLocationItem((RandoItemId)id) ? 1 : 0;
}

/** TEST BRIDGE (#1502): the masks the LAST RunPairedSingleBagFill handed
 *  Combo_SingleBag_Run, one per MM pool row in pool order, with the items they
 *  belong to (either out may be NULL). At most `cap` written, the TOTAL returned. */
static std::vector<uint16_t> sLastPairedItems;
static std::vector<uint32_t> sLastPairedMasks;
extern "C" int MM_ComboLogic_TestLastPoolConfinement(uint16_t* outItems, uint32_t* outMasks, int cap) {
    const int total = (int)sLastPairedMasks.size();
    for (int i = 0; i < total && i < cap; ++i) {
        if (outItems != nullptr) {
            outItems[i] = sLastPairedItems[(size_t)i];
        }
        if (outMasks != nullptr) {
            outMasks[i] = sLastPairedMasks[(size_t)i];
        }
    }
    return total;
}

/** TEST BRIDGE (#1542): how many MM song checks the LAST RunPairedSingleBagFill's
 *  own pass junked under the shared song pool, and (in @p outPadded, may be NULL)
 *  how many of them took a fresh RI_JUNK because no junk row was left. */
static int sLastSongChecksJunked = 0;
static int sLastSongChecksPadded = 0;
extern "C" int MM_ComboLogic_TestLastSongChecksJunked(int* outPadded) {
    if (outPadded != nullptr) {
        *outPadded = sLastSongChecksPadded;
    }
    return sLastSongChecksJunked;
}

/** TEST BRIDGE (#1542, SongCheckTables (j)/(k)): set the live save's MM Shuffle
 *  Songs (RANDO_SAVE_OPTIONS[RO_SHUFFLE_SONGS]) to `value`; returns the prior value
 *  so the row can put it back. RAM only. */
extern "C" int MM_ComboLogic_TestSetShuffleSongs(int value) {
    const int prior = (int)RANDO_SAVE_OPTIONS[RO_SHUFFLE_SONGS];
    RANDO_SAVE_OPTIONS[RO_SHUFFLE_SONGS] = (u32)value;
    return prior;
}

/** TEST BRIDGE (#1542, SongCheckTables (j)): MM_ComboLogic_PoolRowConfineMasks and
 *  the live host-group answer over MM's static tables. Writes how many items are
 *  OoTMM songs (`outSongItems`), how many got the wide song group (`outWideItems`),
 *  how many items got a mask mixing a local and a wide bit (`outMixed`), how many
 *  RCTYPE_SONG checks answer the wide song group (`outWideSongChecks`) and how many
 *  other checks carry any wide bit (`outWideOtherChecks`). */
extern "C" void MM_ComboLogic_TestSongGroupCensus(int* outSongItems, int* outWideItems, int* outMixed,
                                                  int* outWideSongChecks, int* outWideOtherChecks);
// ComboLogicEngineOoT.cpp (#1542 test bridge): is OoT item `id` a song?
extern "C" int OoT_ComboLogic_TestIsSongItem(uint16_t id);

/** TEST BRIDGE (#1542, SongPoolUnionWorld): what MM's eleven song checks hold in
 *  the live save after a paired creation: an MM song (`outSongs`), a crossing (the
 *  crossing store) that is an OoT song (`outCrossedSongs`), RI_JUNK or a
 *  RENEWABLE-class row (`outJunk`), anything else (`outOther`, each printed); how
 *  many are `skipped` (`outSkipped`) and how many are not shuffled at all
 *  (`outNotShuffled`). */
extern "C" void MM_ComboLogic_TestSongCheckContents(int* outSongs, int* outCrossedSongs, int* outJunk, int* outOther,
                                                    int* outSkipped, int* outNotShuffled) {
    int songs = 0;
    int crossed = 0;
    int junk = 0;
    int other = 0;
    int skipped = 0;
    int notShuffled = 0;
    for (const auto& [randoCheckId, randoStaticCheck] : Rando::StaticData::Checks) {
        if (randoStaticCheck.randoCheckType != RCTYPE_SONG) {
            continue;
        }
        const RandoSaveCheck& check = RANDO_SAVE_CHECKS[randoCheckId];
        skipped += check.skipped ? 1 : 0;
        if (!check.shuffled) {
            notShuffled++;
            continue;
        }
        const SharedItem* crossing = Combo_Crossings_Lookup(GAME_MM, (uint16_t)randoCheckId);
        if (crossing != nullptr) {
            if (crossing->originGame == (uint8_t)GAME_OOT && OoT_ComboLogic_TestIsSongItem(crossing->id) != 0) {
                crossed++;
            } else {
                other++;
                printf("[TEST]   MM song check %d holds the crossing %u:%u, no OoT song\n", (int)randoCheckId,
                       (unsigned)crossing->originGame, (unsigned)crossing->id);
            }
            continue;
        }
        const SharedItem row = { (uint8_t)GAME_MM, 0, (uint16_t)check.randoItemId };
        if (MM_ComboLogic_IsPairSongItem((uint16_t)check.randoItemId)) {
            songs++;
        } else if (check.randoItemId == RI_JUNK || Combo_ItemClassOf(row) == RSBS_FILL_CLASS_RENEWABLE) {
            junk++;
        } else {
            other++;
            printf("[TEST]   MM song check %d holds item %d, neither a song nor junk\n", (int)randoCheckId,
                   (int)check.randoItemId);
        }
    }
    *outSongs = songs;
    *outCrossedSongs = crossed;
    *outJunk = junk;
    *outOther = other;
    *outSkipped = skipped;
    *outNotShuffled = notShuffled;
}

extern "C" void MM_ComboLogic_TestSongGroupCensus(int* outSongItems, int* outWideItems, int* outMixed,
                                                  int* outWideSongChecks, int* outWideOtherChecks) {
    int songItems = 0;
    int wideItems = 0;
    int mixed = 0;
    for (int i = 1; i < (int)RI_MAX; ++i) {
        const uint16_t id = (uint16_t)i;
        if (Rando::StaticData::Items.find((RandoItemId)i) == Rando::StaticData::Items.end()) {
            continue;
        }
        uint32_t mask = 0u;
        (void)MM_ComboLogic_PoolRowConfineMasks(&id, 1, &mask);
        songItems += MM_ComboLogic_IsPairSongItem(id) ? 1 : 0;
        wideItems += (mask == RSBS_COMBO_GROUP_SONG_LOCATIONS) ? 1 : 0;
        mixed += ((mask & RSBS_COMBO_GROUP_WIDE_MASK) != 0u && (mask & ~RSBS_COMBO_GROUP_WIDE_MASK) != 0u) ? 1 : 0;
    }
    int wideSong = 0;
    int wideOther = 0;
    for (const auto& [randoCheckId, randoStaticCheck] : Rando::StaticData::Checks) {
        const uint32_t g = MmHostGroupsLive((uint16_t)randoCheckId);
        if (randoStaticCheck.randoCheckType == RCTYPE_SONG) {
            wideSong += (g == RSBS_COMBO_GROUP_SONG_LOCATIONS) ? 1 : 0;
        } else {
            wideOther += ((g & RSBS_COMBO_GROUP_WIDE_MASK) != 0u) ? 1 : 0;
        }
    }
    *outSongItems = songItems;
    *outWideItems = wideItems;
    *outMixed = mixed;
    *outWideSongChecks = wideSong;
    *outWideOtherChecks = wideOther;
}

/**
 * COMMIT (Combo_SingleBag_Forget): forget the placements this engine was given
 * WITHOUT restoring their priors, and drop the host pool. After a creation the
 * live save is a different world's (OoT's, once the creation bracket closes), and
 * a later reset that "restored" these priors would write them into it.
 */
extern "C" void MM_ComboLogic_ForgetPlacements(void) {
    sHeld.clear();
    sHostPool.clear();
    sHostPoolSet = false;
    sHostGroupMask.clear();
    sHostGroupsCached = false;
}

/** How many fixed check contents rounds have granted (A7, #737). */
extern "C" int MM_ComboLogic_FixedHarvestCount(void) {
    return sFixedHarvests;
}

/** TEST ONLY — the #737 lock's red half: turn A7's grant of fixed contents off
 *  (0) or back on (nonzero). Returns the previous setting so the lock restores
 *  exactly what it found. Production never calls it. */
extern "C" int MM_ComboLogic_TestSetFixedGrants(int enabled) {
    const int previous = sFixedGrantsEnabled ? 1 : 0;
    sFixedGrantsEnabled = (enabled != 0);
    return previous;
}

/**
 * TEST ONLY — the FIXED contents A7 would grant, listed: for every check of MM's
 * region graph OUTSIDE the host pool (so only meaningful once
 * `MM_ComboLogic_SetHostPool` has been called; with no pool there is no outside
 * and the answer is 0), not user-excluded, holding a giveable item, the item
 * `RANDO_SAVE_CHECKS` holds there — exactly A7's filter, minus reachability.
 * `remainsOnly` != 0 narrows it to the boss-remains checks (`RCTYPE_REMAINS`),
 * the category the shipped profile leaves unshuffled and Majora's lair needs.
 * Ascending check id. Same truncation contract as the enumerators: at most `cap`
 * written, the TOTAL returned; either pointer may be NULL.
 */
extern "C" int MM_ComboLogic_TestFixedContents(int remainsOnly, uint16_t* outItems, uint16_t* outChecks, int cap) {
    if (!sHostPoolSet) {
        return 0;
    }
    std::set<uint16_t> graph;
    for (const auto& regionEntry : Rando::Logic::Regions) {
        for (const auto& checkEntry : regionEntry.second.checks) {
            graph.insert((uint16_t)checkEntry.first);
        }
    }
    int total = 0;
    for (const uint16_t check : graph) {
        if (check == (uint16_t)RC_UNKNOWN || check >= (uint16_t)RC_MAX ||
            std::binary_search(sHostPool.begin(), sHostPool.end(), check)) {
            continue;
        }
        const auto staticIt = Rando::StaticData::Checks.find((RandoCheckId)check);
        if (staticIt == Rando::StaticData::Checks.end()) {
            continue;
        }
        if (remainsOnly != 0 && staticIt->second.randoCheckType != RCTYPE_REMAINS) {
            continue;
        }
        const RandoSaveCheck& fixedCheck = RANDO_SAVE_CHECKS[(RandoCheckId)check];
        if (fixedCheck.skipped || !IsGiveableItemId((uint16_t)fixedCheck.randoItemId)) {
            continue;
        }
        if (total < cap) {
            if (outItems != nullptr) {
                outItems[total] = (uint16_t)fixedCheck.randoItemId;
            }
            if (outChecks != nullptr) {
                outChecks[total] = check;
            }
        }
        total++;
    }
    return total;
}

/** How many times a recompute inside a round came back smaller than the round's
 *  accumulation (A5). Zero is the claim; anything else is a monotonicity
 *  violation in MM's own dialect, which ADR 0010 §2.3 says the fill may not
 *  survive. */
extern "C" int MM_ComboLogic_ShrinkObservations(void) {
    return sShrinkObservations;
}

/** How many own-origin placed items `expand` has harvested since the last
 *  counter reset (A6). Zero across a round in which the coordinator placed an
 *  MM-origin item on a REACHED host means the harvest is not running, which
 *  makes MM's half of the goal unprovable in every fill. */
extern "C" int MM_ComboLogic_HarvestCount(void) {
    return sHarvests;
}

/** `beginQuery` refusals, `endQuery` calls, and how many of those landed with no
 *  round open (the failed-bracket teardown path). Any pointer may be NULL. */
extern "C" void MM_ComboLogic_BracketCounters(int* outBeginRefusals, int* outEndCalls, int* outRedundantEnds) {
    if (outBeginRefusals != nullptr) {
        *outBeginRefusals = sBeginQueryRefusals;
    }
    if (outEndCalls != nullptr) {
        *outEndCalls = sEndQueryCalls;
    }
    if (outRedundantEnds != nullptr) {
        *outRedundantEnds = sRedundantEndQueries;
    }
}

/** Reset every counter above, for a lock that wants to measure one sequence. */
extern "C" void MM_ComboLogic_ResetCounters(void) {
    sShrinkObservations = 0;
    sBeginQueryRefusals = 0;
    sEndQueryCalls = 0;
    sRedundantEndQueries = 0;
    sHarvests = 0;
    sCounterClamps = 0;
}

/** Is a snapshot currently LIVE (taken and not yet restored)? The lock asserts
 *  the bracket is balanced; a stuck-live snapshot would mean a round left MM's
 *  save owned by this engine. */
extern "C" int MM_ComboLogic_SnapshotLive(void) {
    return sSnapshotLive ? 1 : 0;
}

/** How many placements this engine currently holds for the coordinator. */
extern "C" int MM_ComboLogic_HeldPlacementCount(void) {
    return (int)sHeld.size();
}

/**
 * READ-ONLY, TEST ONLY: this round's REGION SET — the regions of the latest
 * recompute (A5) in ascending id order, and each one's joined time slices.
 *
 * Why it exists (ADR 0010 answer O6, the `combo-logic-monotonicity` grow-check):
 * the vtable reports CHECKS (`checkReached`) but not regions, and O6's grow-check
 * asserts that neither the reached check set NOR the reached region set ever
 * shrinks as items are granted. A region can open, or gain time slices, without
 * any new check becoming reachable, so the check set alone would let a region-side
 * regression through. `sRound` is file-static, so this is the only way to read it;
 * it writes nothing and is called by nothing but that row.
 *
 * At most `cap` entries are written to each non-NULL array; the TOTAL is
 * returned (the enumerators' truncation contract). Zero outside a round.
 */
extern "C" int MM_ComboLogic_TestRoundRegions(uint16_t* outRegions, uint64_t* outTimeSlices, int cap) {
    int total = 0;
    for (const RandoRegionId regionId : sRound.regions) {
        if (total < cap) {
            if (outRegions != nullptr) {
                outRegions[total] = (uint16_t)regionId;
            }
            if (outTimeSlices != nullptr) {
                const auto it = sRound.regionTimeStates.find(regionId);
                outTimeSlices[total] = (it != sRound.regionTimeStates.end()) ? it->second.timeSlices : 0;
            }
        }
        total++;
    }
    return total;
}

// ============================================================================
// THE MEASUREMENT BRIDGES (#645 increment 3's first two work items, lane K3)
// ============================================================================
//
// Two read-only-ish accessors the measurement row in src/common cannot write for
// itself, because it has no MM enum in scope by design (ADR 0002). Neither is
// called by production and neither is called by the vtable above.
//
// ONE OF THEM CAN TOUCH `Ship_Random`, AND THE CLAIM IS QUALIFIED RATHER THAN
// ABSOLUTE. `MM_ComboLogic_PoolVanillaItems` consumes none — that is why it reads
// `Rando::StaticData::Checks` instead of calling `GeneratePools`, and the
// difference is listed as deviation (3) in its own doc. But
// `MM_ComboLogic_ApplyShippedProfile` calls `Rando::GrantStartingItems()`, and
// StartingItems.cpp:56-59 has one branch that both RE-SEEDS and draws the global
// stream: with `RO_CLOCK_SHUFFLE` == `RO_GENERIC_YES` and
// `RO_CLOCK_SHUFFLE_PROGRESSIVE` == `RO_CLOCK_SHUFFLE_RANDOM` it runs
// `Ship_Random_Seed(rando.finalSeed)` and then `Ship_Random(0, 5)` to pick a
// starting time item. So: on the SHIPPED DEFAULT profile, which is the only profile
// the measurement row runs, clock shuffle is off and that branch does not fire, and
// the bridge consumes nothing. Under a clock-shuffle profile it does, and it also
// leaves the stream reseeded to `finalSeed` rather than where it found it. The
// coordinator contract's "a query must consume none" (combo_logic.h's seed
// paragraph) is a property of the VTABLE, which this bridge is not part of; a future
// caller that needs the absolute property must save and restore the stream around
// `GrantStartingItems` — and `Ship_Random`'s state is TU-local statics in
// ShipUtils.cpp with no getter today, so that is a new accessor, not a local fix.
//
// WHY THEY ARE HERE AND NOT IN THE MEASUREMENT ROW'S OWN TU: the row needs (a)
// MM's half of the union bag and (b) MM's rounds to run against MM's SHIPPED
// PROFILE rather than a zeroed save, and both facts are spelled `RandoItemId`,
// `Rando::StaticData::Checks` and `RANDO_SAVE_OPTIONS`.

/**
 * MM'S HALF OF THE UNION BAG: the VANILLA item of every host in the CURRENT host
 * universe, which is the graph's whole check set or — once
 * `MM_ComboLogic_SetHostPool` has been called — that pool.
 *
 * WHY THE VANILLA ITEMS ARE THE POOL, and where this is an OVER-estimate.
 * `GeneratePools` builds MM's item pool by walking exactly the same region-graph
 * check set and pushing `randoStaticCheck.randoItemId` — the check's vanilla item
 * — once per pooled check (GeneratePools.cpp: "Initialize the check with it's
 * vanilla item", then `itemPool.push_back(randoStaticCheck.randoItemId)`). So this
 * IS that multiset, with three differences, all of them named rather than hidden:
 *
 *  (1) SETTINGS-CONDITIONAL NARROWING IS NOT APPLIED, for the same reason A3
 *      gives for the host universe: skulltulas-off, owls-off, cows-off, frogs-off,
 *      shops-off and the user's exclude list all drop rows from MM's real pool,
 *      and applying them here would duplicate `GeneratePools`' settings reading in
 *      a second place. The answer is therefore a SUPERSET of MM's real default
 *      pool, which for a COST measurement errs in the conservative direction.
 *  (2) THE NO-VANILLA-LOCATION ADDITIONS ARE ABSENT: `RI_PROGRESSIVE_SWORD`,
 *      `RI_SHIELD_HERO`, boss/enemy souls, clock items, `RI_ABILITY_SWIM`,
 *      ocarina buttons, triforce pieces and traps have no vanilla check, so no
 *      host names them. On the shipped default profile all but the first two are
 *      off anyway.
 *  (3) THE STARTING-ITEM REMOVAL AND THE PLENTIFUL DUPLICATION ARE ABSENT. Both
 *      are `GeneratePools` steps after the walk, and the second draws from
 *      `Ship_Random` — which is precisely why this accessor may not call
 *      `GeneratePools` and reads the static table instead.
 *
 * TWO IDS ARE EXCLUDED, and the reason is state outside the save rather than
 * tidiness: `RI_TRAP` reaches
 * `Rando::MiscBehavior::OfferTrapItem()` and `RI_TRIFORCE_PIECE` at the required
 * count dispatches `GameInteractor_ExecuteOnGameCompletion()` and emplaces a
 * `GIEventTransition` — a hook dispatch NO snapshot/restore undoes (the file
 * header's "what is not proved here" list). Neither is a vanilla check's item on
 * any profile, so excluding them changes no realistic answer; they are excluded so
 * that a future static-table edit cannot quietly put one in a measurement bag.
 * Everything else `IsGiveableItemId` accepts is admitted, including the ordinary
 * `MM_Item_Give(MM_gPlayState, ...)` default branch — which is the same path MM's
 * OWN fill grants its whole pool through (`GlitchlessLogic.cpp:221`), headlessly,
 * in the green `mm-rando-gen` and `mm-paired-attempt` rows.
 *
 * Same truncation contract as the two enumerators: at most `cap` entries written,
 * the TOTAL always returned. `outItems` and `outHosts` may each be NULL.
 */
extern "C" int MM_ComboLogic_PoolVanillaItems(uint16_t* outItems, uint16_t* outHosts, int cap) {
    int total = 0;
    for (uint16_t hostCheck : HostUniverse()) {
        const auto it = Rando::StaticData::Checks.find((RandoCheckId)hostCheck);
        if (it == Rando::StaticData::Checks.end()) {
            continue;
        }
        const uint16_t vanilla = (uint16_t)it->second.randoItemId;
        if (!IsGiveableItemId(vanilla)) {
            continue;
        }
        if (vanilla == (uint16_t)RI_TRAP || vanilla == (uint16_t)RI_TRIFORCE_PIECE) {
            continue; // see the block above: both reach outside the save
        }
        if (total < cap) {
            if (outItems != nullptr) {
                outItems[total] = vanilla;
            }
            if (outHosts != nullptr) {
                outHosts[total] = hostCheck;
            }
        }
        total++;
    }
    return total;
}

/**
 * THE NULL-PLAY GIVE PROBE, and the reason it exists rather than an argument.
 *
 * Audit §6.3 lists as undetermined "whether any branch of `GiveItem`/`ConvertItem`
 * reachable only with foreign items present touches state outside
 * `gSaveContext`". The measurement row hit that question the hard way: granting a
 * stride sample of MM's graph-wide vanilla items headlessly, with `MM_gPlayState`
 * NULL, produced an ACCESS VIOLATION (write near address 0) for some samples and
 * not others. That is the hazard `ForeignItemsSingleExe.cpp`'s header enumerates
 * from source — `Item_GiveImpl`'s skull-token count and its two icon-load pairs —
 * reaching a running process for the first time.
 *
 * So this walks a caller-supplied id list, printing `index` and `id` to STDERR
 * (unbuffered, and flushed) BEFORE each give. A crash therefore names the id that
 * caused it in the log, and `startIndex` lets the next run resume past it, so a
 * few runs enumerate the whole unsafe set. That set is then excluded by NAME in
 * `MM_ComboLogic_PoolVanillaItems` above, each with the branch it dies in.
 *
 * WHAT ONE RUN CAN AND CANNOT ESTABLISH, stated because a RESUMED run is not a walk
 * of the whole list. The gives are CUMULATIVE into one save: the loop takes ONE
 * snapshot, gives every id from `startIndex` onwards into it, and restores once at
 * the end. A run with `startIndex > 0` therefore gives NONE of the ids before it,
 * and any leg that faults only with prior state present is unreachable by that run —
 * which is exactly the class `MM_ComboLogic_ApplyShippedProfile`'s doc names below
 * (the two `Item_GiveImpl` legs that need a bottle or trade item already in an
 * EQUIPPED slot). What a single run FROM INDEX 0 supports is "no id in this list
 * faulted when given cumulatively, in this order, from this starting profile" — not
 * "no order of these ids faults", and not a statement about ids the list does not
 * contain (`MM_ComboLogic_PoolVanillaItems` excludes `RI_TRAP` and
 * `RI_TRIFORCE_PIECE` a priori, by reasoning rather than by measurement). Run it
 * from 0 whenever the answer is meant to be about the whole list; resume only to
 * walk PAST an id already known to fault.
 *
 * IT IS NOT CALLED BY ANY CTEST ROW, and as of the review of PR #722 it is not
 * reachable from the measurement row either: it has its own dispatch,
 * `redship --test combo-logic-give-probe`. That separation is deliberate. While it
 * was an env mode of `combo-logic-measure`, an exported `RSBS_COMBO_MEASURE_PROBE`
 * in a shell or a CI image turned the measuring row into a green no-op — the
 * silent-green class this tree keeps catching — and CTest does not scrub an
 * inherited environment. It is kept rather than deleted after use because the set it
 * derived will need re-deriving the next time MM's item table or `Item_GiveImpl`'s
 * guards change, and a probe nobody can re-run is a claim nobody can re-check.
 *
 * @return the number of gives that RETURNED. A crash means the process died and
 *         nothing is returned at all; that is the signal.
 */
extern "C" int MM_ComboLogic_ProbeGives(const uint16_t* ids, int count, int startIndex) {
    if (ids == nullptr || count <= 0) {
        return 0;
    }
    if (!Snapshot(nullptr)) {
        fprintf(stderr, "[MM ComboLogic] probe: snapshot failed; refusing to give into the live save\n");
        return 0;
    }
    int given = 0;
    for (int i = (startIndex > 0) ? startIndex : 0; i < count; ++i) {
        if (!IsGiveableItemId(ids[i])) {
            continue;
        }
        fprintf(stderr, "[MM ComboLogic] probe: index=%d id=%u\n", i, (unsigned)ids[i]);
        fflush(stderr);
        Rando::GiveItem(Rando::ConvertItem((RandoItemId)ids[i]));
        given++;
    }
    fprintf(stderr, "[MM ComboLogic] probe: %d gives returned without a fault\n", given);
    fflush(stderr);
    Restore(nullptr);
    return given;
}

/**
 * Put MM's save into the state THE CREATION SEAM puts it in, so a measured round
 * is a question about MM's SHIPPED PROFILE rather than about a zeroed struct.
 *
 * WHY THE MEASUREMENT NEEDS THIS. The engine's own row (`mm-combo-logic-engine`)
 * runs against whatever `gSaveContext` holds, which in a standalone ctest process
 * is static-init zeros: every `randoSaveOptions` entry 0, every trick bit 0. That
 * is a legal configuration and it is fine for a CONTRACT lock, but it is not the
 * profile a player generates under, and MM's per-round cost is a function of how
 * many regions and checks the crawl walks — which the options and the trick set
 * decide. Measuring the zeroed profile and reporting it as the shipped one would
 * be the same class of claim this tree keeps catching.
 *
 * WHAT IT DOES, in the order the creation seam does it:
 *   1. `MM_Sram_InitNewSave()` — a fresh MM save (the same call
 *      `mm_rando_gen_test.cpp` makes headlessly), so no bottle and no trade item
 *      is held, let alone C- or D-equipped. That matters: the two
 *      `Item_GiveImpl` legs that dereference a NULL `MM_gPlayState`
 *      (ForeignItemsSingleExe.cpp's enumerated legs 2 and 3) are reachable ONLY
 *      from a save that already holds one in an equipped slot.
 *   2. `saveType = SAVETYPE_RANDO`, so every `IS_RANDO`-gated registrar and
 *      condition reads this as a rando world.
 *   3. `Rando::Foreign::ResolvePairedProfile(false)` — resolves the authoring CVars into
 *      `RANDO_SAVE_OPTIONS` and `randoSaveTricks`, which is exactly what freezes
 *      the profile a fill runs under. SOLO (`paired == false`) deliberately: that
 *      path returns before touching `gComboCtx.mmProfileDigest`, so a measurement
 *      cannot stamp or trip a cross-game identity.
 *   4. `Rando::SetStartingItemsInSave(..., Foreign::PairedStartingItems())`, then
 *      `Rando::GrantStartingItems()` — A1's "at file creation the live save holds
 *      exactly the world's starting inventory", in the creation seam's own order
 *      (OnFileCreate.cpp persists the paired start into the save, and only then
 *      grants it; the paired start is the combo's own list since #879, never
 *      2Ship's config block). Without the first half the grant reads a fresh save's
 *      EMPTY starting-item list and grants nothing: until lane K9 this bridge did
 *      exactly that, so every measured MM world started without the default
 *      sword, shield, Ocarina and Song of Time. That stayed invisible while the
 *      measurement's MM bag was the static vanilla walk (which holds the
 *      Ocarina and the song at their vanilla checks); it stops being invisible
 *      the moment the bag is GeneratePools' real pool, which REMOVES the starting
 *      items — a world that neither starts with the Ocarina nor has one in the
 *      pool can never reach Majora.
 *
 * AND ONE BOOT-TIME DEPENDENCY IT STANDS IN FOR, which the probe ABOVE found the
 * hard way rather than from source. `gRegEditor` (games/mm/src/code/z_debug.c) is a
 * plain NULL pointer until `Regs_Init()` allocates it out of MM's system arena
 * during a real `MM_Game_Init`, and MM's give paths write REG slots through it:
 * `Rando::GiveItem(RI_TINGLE_MAP_*)` ends in
 * `Inventory_SetWorldMapCloudVisibility`, whose last statement is
 * `R_MINIMAP_DISABLED = false` — i.e. `gRegEditor->data[14 * 96 + 95]`, a WRITE at
 * offset 0xb52 off a null pointer. Six ids fault there:
 * RI_TINGLE_MAP_CLOCK_TOWN, _GREAT_BAY, _ROMANI_RANCH, _SNOWHEAD, _STONE_TOWER,
 * _WOODFALL — found by resuming `MM_ComboLogic_ProbeGives` past each fault in turn,
 * which is how the stand-in below came to exist.
 *
 * WHAT THAT IS AND IS NOT EVIDENCE OF. With the stand-in installed, ONE cumulative
 * run of the probe from index 0 over the whole giveable-vanilla list returns without
 * a fault: `combo-logic-give-probe` reported 2168 of 2168 on the workstation this
 * increment was measured on, and it prints both numbers so the claim is re-checkable
 * rather than quoted. That is the strongest statement this method supports, and
 * it is still narrower than "no give reaches outside `gSaveContext`": the run fixes
 * ONE order and ONE starting profile, `RI_TRAP` and `RI_TRIFORCE_PIECE` are excluded
 * from the list a priori (see `MM_ComboLogic_PoolVanillaItems` above, which names
 * them as the two known outside-the-save cases), and order-dependent legs other than
 * the equipped-slot pair are not enumerated at all. The probe's own doc states the
 * cumulative-order limit in full.
 *
 * THAT IS NOT A NEW DEFECT AND IT IS NOT IN `Item_GiveImpl`. It is the same
 * boot-time dependency the PRODUCTION creation seam already stands in for
 * (`GameExports_SingleExe.cpp`, the `if (gRegEditor == NULL)` static right after
 * `MM_Rando_InitCore()`) and that `mm_rando_gen_test.cpp` stands in for with the
 * same static and a comment naming the same 0xb52 — so a paired creation with
 * "Starting Maps and Compasses" on is already safe. What the probe establishes is
 * that the hazard list in `ForeignItemsSingleExe.cpp`'s header is INCOMPLETE as a
 * guide: all three legs it enumerates are inside `Item_GiveImpl`, and this one
 * never reaches `MM_Item_Give` at all — it is in `GiveItem`'s own switch. Any
 * future caller that drives MM's give path outside a boot needs this guard too,
 * which is why it is here rather than in the measurement row: it belongs with
 * "the state the creation seam puts MM in".
 *
 * IT WRITES `gSaveContext`, and the caller MUST bracket it. The measurement row
 * copies the whole unified buffer before calling and restores it afterwards, and
 * then re-asserts OoT's world digest — the same outer bracket
 * `MM_ComboLogicEngine_RunHeadless` uses.
 *
 * @return `RANDO_SAVE_OPTIONS[RO_LOGIC]` as resolved, so the row can PRINT which
 *         logic mode it measured instead of asserting one it did not read.
 */
extern "C" int MM_ComboLogic_ApplyShippedProfile(void) {
    // The REG storage a real boot's Regs_Init would have allocated. Same static,
    // same guard and the same reason as the production creation seam's — see the
    // boot-time-dependency block above for the six ids that fault without it and
    // for why that list is not the one ForeignItemsSingleExe.cpp enumerates.
    if (gRegEditor == NULL) {
        static RegEditor sMeasurementRegEditor = {};
        gRegEditor = &sMeasurementRegEditor;
    }
    MM_Sram_InitNewSave();
    MM_Combo_ApplyPairedBagBirth(); // #1652 A1: the production birth (OnFileCreate.cpp), from the same helper
    gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
    Rando::Foreign::ResolvePairedProfile(false);
    MM_Combo_ApplyChildWalletBirth(); // #1702 C3: the production birth (OnFileCreate.cpp), after the options
    auto startingItems = Rando::Foreign::PairedStartingItemsForWorld(); // #1069: the frozen rules' start
    Rando::SetStartingItemsInSave(gSaveContext.save.shipSaveInfo.rando, startingItems);
    Rando::GrantStartingItems();
    return (int)RANDO_SAVE_OPTIONS[RO_LOGIC];
}

/**
 * MM's FROZEN starting health, in health units (0x10 per heart), for
 * ComboLogicComposeRequest.startingHealthMM (THE SHARED-QUANTITY TRIM's health
 * budget, lane K13): RO_STARTING_HEALTH stores whole hearts, exactly as
 * StartingItems.cpp reads it. Reads the save's resolved options, so call it after
 * the profile is resolved into the save.
 */
extern "C" uint16_t MM_ComboLogic_StartingHealth(void) {
    return (uint16_t)(RANDO_SAVE_OPTIONS[RO_STARTING_HEALTH] * 0x10);
}

/**
 * #1702 C4: 1 when MM's FROZEN profile pools its own Tycoon's Wallet
 * (Rando::Foreign::IncludeTycoonWalletForWorld over the save's resolved options),
 * else 0: MM's top wallet tier is then 3, else 2. The compose guard's MM half
 * (Combo_KeepWalletTierFor, combo_single_bag.c; #1932). Like
 * MM_ComboLogic_StartingHealth, call it after the profile is resolved into the save.
 */
extern "C" int MM_ComboLogic_IncludesTycoonWallet(void) {
    return Rando::Foreign::IncludeTycoonWalletForWorld(RANDO_SAVE_OPTIONS) ? 1 : 0;
}

// ============================================================================
// THE POOL EXPORT (#645 increment 3, lane K9): MM's half of bag composition
// ============================================================================
//
// What MM hands Combo_Logic_ComposeBag (combo_logic.h, THE BAG COMPOSITION RULE):
// the rows of a `GeneratePools` result, with the PLENTIFUL mark on exactly the
// copies RO_PLENTIFUL_ITEMS appended — read from the record GeneratePools.cpp
// keeps where the port decides, never re-derived. No class is decided here.

// GeneratePools.cpp, RSBS_SINGLE_EXECUTABLE only (see the seam there).
extern size_t gRsbsComboPlentifulFrom;
extern size_t gRsbsComboPlentifulTo;
extern size_t gRsbsComboPoolSize;

/**
 * Mark a `GeneratePools` result: `outFlags[i]` = RSBS_COMBO_POOL_PLENTIFUL for
 * every row RO_PLENTIFUL_ITEMS appended, 0 otherwise.
 *
 * THE POOL MUST BE THE ONE THE MOST RECENT `GeneratePools` CALL RETURNED, AS IT
 * RETURNED IT — in particular BEFORE OnFileCreate's balance step, which erases
 * junk rows from the front and would shift the plentiful tail. For a paired world
 * the composed bag, not that balance step, is authoritative: the balance erases
 * RITYPE_JUNK rows (bombchus among them, now PROGRESSION under #731) and folds
 * heart pieces (REQUIRED under #733), so it must not run over rows the bag
 * admitted — combo_logic.h, "MM'S BALANCE STEP AND THE BAG". The record carries
 * the pool's final size and a mismatch is refused (-1), which catches a stale
 * record (Menu.cpp's metrics refresh also calls GeneratePools) and a balanced
 * pool alike. It cannot catch a same-size impostor; the caller owns passing the
 * pool it just generated.
 *
 * @return the number of rows marked, or -1 (refused, nothing written).
 */
extern "C" int MM_ComboLogic_MarkPoolRows(const uint16_t* pool, int count, uint16_t* outFlags) {
    if (pool == nullptr || outFlags == nullptr || count < 0 || (size_t)count != gRsbsComboPoolSize ||
        gRsbsComboPlentifulFrom > gRsbsComboPlentifulTo || gRsbsComboPlentifulTo > gRsbsComboPoolSize) {
        return -1;
    }
    int marked = 0;
    for (int i = 0; i < count; ++i) {
        const bool plentiful = (size_t)i >= gRsbsComboPlentifulFrom && (size_t)i < gRsbsComboPlentifulTo;
        outFlags[i] = plentiful ? RSBS_COMBO_POOL_PLENTIFUL : 0u;
        marked += plentiful ? 1 : 0;
    }
    return marked;
}

namespace {

/**
 * The one body behind MM_ComboLogic_TestGeneratePool and
 * MM_ComboLogic_TestAuthorCheckTable: ONE `GeneratePools` call over a heap copy
 * of the save's rando info (the paired start persisted into the copy first,
 * exactly as OnFileCreate does), its item pool (with plentiful marks) and
 * check pool written out under the enumerators' truncation contract, and — only
 * when `authorCheckTable` — the copy's `randoSaveChecks` copied back into the
 * live save. Nothing else in the save is written either way.
 */
int GeneratePoolBridge(bool authorCheckTable, uint16_t* outItems, uint16_t* outFlags, int itemCap, uint16_t* outChecks,
                       int checkCap, int* outCheckTotal) {
    if (Rando::Logic::Regions.empty()) {
        return -1;
    }
    std::unique_ptr<RandoSaveInfo> info = std::make_unique<RandoSaveInfo>();
    memcpy(info.get(), &gSaveContext.save.shipSaveInfo.rando, sizeof(RandoSaveInfo));
    auto startingItems = Rando::Foreign::PairedStartingItemsForWorld(); // #1069: the frozen rules' start
    Rando::SetStartingItemsInSave(*info, startingItems);
    std::vector<RandoCheckId> checkPool;
    std::vector<RandoItemId> itemPool;
    Rando::Logic::GeneratePools(*info, checkPool, itemPool);

    std::vector<uint16_t> items(itemPool.size(), 0);
    for (size_t i = 0; i < itemPool.size(); ++i) {
        items[i] = (uint16_t)itemPool[i];
    }
    std::vector<uint16_t> flags(items.size(), 0);
    if (!items.empty() && MM_ComboLogic_MarkPoolRows(items.data(), (int)items.size(), flags.data()) < 0) {
        return -1;
    }
    if (authorCheckTable) {
        static_assert(sizeof(gSaveContext.save.shipSaveInfo.rando.randoSaveChecks) == sizeof(info->randoSaveChecks),
                      "the check table copied back is the one GeneratePools wrote");
        memcpy(gSaveContext.save.shipSaveInfo.rando.randoSaveChecks, info->randoSaveChecks,
               sizeof(info->randoSaveChecks));
    }
    const int total = (int)items.size();
    for (int i = 0; i < total && i < itemCap; ++i) {
        if (outItems != nullptr) {
            outItems[i] = items[(size_t)i];
        }
        if (outFlags != nullptr) {
            outFlags[i] = flags[(size_t)i];
        }
    }
    const int checkTotal = (int)checkPool.size();
    for (int i = 0; i < checkTotal && i < checkCap; ++i) {
        if (outChecks != nullptr) {
            outChecks[i] = (uint16_t)checkPool[(size_t)i];
        }
    }
    if (outCheckTotal != nullptr) {
        *outCheckTotal = checkTotal;
    }
    return total;
}

} // namespace

/**
 * MEASUREMENT BRIDGE: MM's real pool under the profile the live save holds —
 * `GeneratePools` run over a HEAP COPY of the save's rando info (so neither the
 * live `randoSaveChecks` nor anything else in the save is written), with the
 * configured starting items persisted into the copy first, exactly as
 * OnFileCreate does. Returns the item pool (with its plentiful marks) and the
 * check pool, the host list MM's creation would shuffle over.
 *
 * IT CONSUMES `Ship_Random`: GeneratePools draws shop and Tingle prices (its
 * RO_PLENTIFUL_ITEMS step draws nothing since 2Ship bfcb60476, #1398). That is the same
 * stream and the same draws the creation seam's own GeneratePools call makes, so
 * a caller must call this INSTEAD of generating, never in addition — which is why
 * it is a measurement bridge and not a production entry (production marks its own
 * GeneratePools result through MM_ComboLogic_MarkPoolRows). A caller that also
 * needs the check table GeneratePools writes calls
 * MM_ComboLogic_TestAuthorCheckTable INSTEAD of this, never as well: a second call
 * draws its pool from a shifted `Ship_Random` stream, so its prices and plentiful
 * copies would no longer be the check table's.
 *
 * Same truncation contract as the enumerators: at most `itemCap` / `checkCap`
 * written, the item TOTAL returned and the check total through `outCheckTotal`.
 * -1 when the region graph is not up.
 */
extern "C" int MM_ComboLogic_TestGeneratePool(uint16_t* outItems, uint16_t* outFlags, int itemCap, uint16_t* outChecks,
                                              int checkCap, int* outCheckTotal) {
    return GeneratePoolBridge(false, outItems, outFlags, itemCap, outChecks, checkCap, outCheckTotal);
}

/**
 * TEST ONLY — MM_ComboLogic_TestGeneratePool AND the live save's CHECK TABLE, from
 * the SAME `GeneratePools` call, as MM's creation has both before its fill. The
 * pools come back exactly as MM_ComboLogic_TestGeneratePool returns them (same
 * arguments, same truncation contract), and the heap copy's `randoSaveChecks` is
 * copied back into the live save: every graph check's vanilla item, the
 * user-excluded checks' junk and `skipped` marks, and the rolled prices, all from
 * the draw that produced the returned pool. The options and everything else in
 * the save are left as they were.
 *
 * WHY IT EXISTS (#737, lane G1). A7 grants a reached check's FIXED content from
 * `RANDO_SAVE_CHECKS`, which in a production creation `GeneratePools` has just
 * written. combo-logic-measure resolves the shipped profile into a freshly
 * initialised save and ran `GeneratePools` only over a COPY
 * (MM_ComboLogic_TestGeneratePool), so every fixed check still read the
 * initialised table's zero item, A7 granted nothing, and the row's beat-both
 * could never prove there even after #743 made it prove in production.
 *
 * ONE CALL, NOT TWO: a caller uses this INSTEAD of MM_ComboLogic_TestGeneratePool,
 * never as well (see its comment), so the check table and the pool come from one
 * draw of `Ship_Random`, as they do in a creation. It consumes `Ship_Random`
 * exactly as MM_ComboLogic_TestGeneratePool does. -1 when the region graph is not
 * up.
 */
extern "C" int MM_ComboLogic_TestAuthorCheckTable(uint16_t* outItems, uint16_t* outFlags, int itemCap,
                                                  uint16_t* outChecks, int checkCap, int* outCheckTotal) {
    return GeneratePoolBridge(true, outItems, outFlags, itemCap, outChecks, checkCap, outCheckTotal);
}

/**
 * TEST ONLY — empty the authored check table at `checks`: each one's
 * `randoItemId` becomes RI_UNKNOWN, which A7 and MM_ComboLogic_TestFixedContents
 * skip as not giveable. For a measurement that NARROWS the host pool below
 * GeneratePools' check pool (combo-logic-measure's RSBS_COMBO_MEASURE_MM_HOSTS):
 * a pooled check the narrowing drops falls outside the host pool, so A7 would
 * read it as FIXED and grant the vanilla item GeneratePools merely pre-wrote
 * there. That is a pooled check's content, which is never A7's to grant. Emptied,
 * it grants nothing, as before the check table was authored. Returns how many
 * entries it emptied (RC_UNKNOWN and ids at or past RC_MAX are ignored).
 */
extern "C" int MM_ComboLogic_TestClearCheckContents(const uint16_t* checks, int count) {
    if (checks == nullptr || count <= 0) {
        return 0;
    }
    int cleared = 0;
    for (int i = 0; i < count; ++i) {
        if (checks[i] == (uint16_t)RC_UNKNOWN || checks[i] >= (uint16_t)RC_MAX) {
            continue;
        }
        RANDO_SAVE_CHECKS[(RandoCheckId)checks[i]].randoItemId = RI_UNKNOWN;
        cleared++;
    }
    return cleared;
}

/**
 * DIGEST BRIDGE (GoldenSeedDigestArmedCaps, lane K11): the pool MM's creation
 * would hand the single bag under the FROZEN paired profile — MM_Sram_InitNewSave,
 * the paired profile resolution, the ladder's attempt-0 seed (GeneratePools draws
 * prices from it), then GeneratePools over a heap copy — with its plentiful marks.
 * Fills nothing, so an armed profile's give-capability rows can be pinned by the
 * bag they enter without riding a fill's wall clock. Needs MM's rando core up.
 * Writes at most `cap` rows; returns the total, or -1 on refusal.
 */
extern "C" int MM_ComboLogic_TestPairedPool(uint16_t* outItems, uint16_t* outFlags, int cap) {
    if (Rando::Logic::Regions.empty()) {
        return -1;
    }
    if (gRegEditor == NULL) {
        static RegEditor sPairedPoolRegEditor = {};
        gRegEditor = &sPairedPoolRegEditor;
    }
    memset(&gSaveContext, 0, sizeof(SaveContext));
    MM_Sram_InitNewSave();
    gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
    try {
        Rando::Foreign::ResolvePairedProfile(true);
    } catch (const std::exception& e) {
        fprintf(stderr, "[MM ComboLogic] paired pool: the frozen profile could not be resolved: %s\n", e.what());
        return -1;
    }
    Ship_Random_Seed(Rando::Foreign::MixPairedFinalSeedForAttempt(0));
    return MM_ComboLogic_TestGeneratePool(outItems, outFlags, cap, nullptr, 0, nullptr);
}

/**
 * TEST BRIDGE (#733): the two MM checks Regions/East.cpp gates on
 * `CHECK_MAX_HP(4)` — the Ikana Canyon ghost hut's piece of heart and the Poe
 * sister enemy drop — so combo-logic-bag-composition can assert they are reached
 * exactly when the round holds the heart rows. At most `cap` written; the total
 * (2) returned.
 */
extern "C" int MM_ComboLogic_TestHeartGatedChecks(uint16_t* out, int cap) {
    const uint16_t gated[] = { (uint16_t)RC_IKANA_CANYON_GHOST_HUT_PIECE_OF_HEART, (uint16_t)RC_ENEMY_DROP_POE_SISTER };
    const int total = (int)(sizeof(gated) / sizeof(gated[0]));
    for (int i = 0; i < total && i < cap; ++i) {
        if (out != nullptr) {
            out[i] = gated[i];
        }
    }
    return total;
}

/**
 * TEST BRIDGE (combo-single-bag leg D4, lane K11b): the item every SHUFFLED check
 * of the live save holds (RANDO_SAVE_CHECKS, whole id space, check order) — MM's
 * world as the creation left it, the coordinator's placements and MM's own pass
 * alike. A crossing host holds its junk cover here; its real content is the
 * crossing store's. At most `cap` written; the total returned. Either out array
 * may be NULL.
 */
extern "C" int MM_ComboLogic_TestShuffledItems(uint16_t* outItems, uint16_t* outChecks, int cap) {
    int total = 0;
    for (int rc = 0; rc < (int)RC_MAX; ++rc) {
        const RandoSaveCheck& check = RANDO_SAVE_CHECKS[rc];
        if (!check.shuffled) {
            continue;
        }
        if (total < cap) {
            if (outItems != nullptr) {
                outItems[total] = (uint16_t)check.randoItemId;
            }
            if (outChecks != nullptr) {
                outChecks[total] = (uint16_t)rc;
            }
        }
        total++;
    }
    return total;
}

/**
 * TEST BRIDGE (combo-single-bag leg E and the event sample; PR #743 review): the
 * walk above over the ARMED MM SHADOW instead of the live buffer. After a real
 * creation event the live buffer holds OoT's file again, and MM's finished world
 * lives only in the shadow the event armed.
 * @return the shuffled-check count, or -1 when there is no MM shadow.
 */
extern "C" int MM_ComboLogic_TestShuffledItemsInShadow(uint16_t* outItems, int cap) {
    const SaveContext* shadow = static_cast<const SaveContext*>(Context_GetMMSaveContext());
    if (shadow == nullptr) {
        return -1;
    }
    int total = 0;
    for (int rc = 0; rc < (int)RC_MAX; ++rc) {
        const RandoSaveCheck& check = shadow->save.shipSaveInfo.rando.randoSaveChecks[rc];
        if (!check.shuffled) {
            continue;
        }
        if (total < cap && outItems != nullptr) {
            outItems[total] = (uint16_t)check.randoItemId;
        }
        total++;
    }
    return total;
}

/** TEST BRIDGE: the live save's maximum health as CHECK_MAX_HP reads it
 *  (`healthCapacity`, 16 per heart). */
extern "C" int MM_ComboLogic_TestHealthCapacity(void) {
    return (int)gSaveContext.save.saveInfo.playerData.healthCapacity;
}

/**
 * TEST BRIDGE (#733, the fill-level leg B5 of combo-logic-bag-composition): the
 * two ids that leg names, since src/common cannot name an RI_* (ADR 0002).
 * out[0] = RI_HEART_CONTAINER (one heart: 0x30 -> 0x40 healthCapacity, exactly
 * what CHECK_MAX_HP(4) asks for); out[1] = RI_RUPEE_GREEN, a LOGIC-NEUTRAL
 * stand-in row (MM's region graph reads no rupee count; Logic/ names rupees only
 * in comments). At most `cap` written; the total (2) returned.
 */
extern "C" int MM_ComboLogic_TestMaxHpFixtureIds(uint16_t* out, int cap) {
    const uint16_t ids[] = { (uint16_t)RI_HEART_CONTAINER, (uint16_t)RI_RUPEE_GREEN };
    const int total = (int)(sizeof(ids) / sizeof(ids[0]));
    for (int i = 0; i < total && i < cap; ++i) {
        if (out != nullptr) {
            out[i] = ids[i];
        }
    }
    return total;
}

/**
 * TEST BRIDGE (#733, leg B5): give each id into the LIVE save through the
 * engine's own one-copy give path (MmGiveOneCopy — the path assumeOwnItem and
 * the harvest share), with NO snapshot, so a fill run afterwards starts from a
 * save that already holds them. The CALLER brackets it: it copies the unified
 * save buffer before and copies it back after, exactly as it does around
 * MM_ComboLogic_ApplyShippedProfile. The event-queue depth is put back here
 * (it is state outside the save, which the round's own Restore also trims), and
 * the clamp counter is left as it was so the multiplicity locks' reading of it
 * is unaffected. Ids MM cannot give are skipped.
 * @return the number of gives made.
 */
extern "C" int MM_ComboLogic_TestGiveIntoSave(const uint16_t* ids, int count) {
    if (ids == nullptr || count <= 0) {
        return 0;
    }
    const size_t queueDepth = MM_GameEvents_Queue().size();
    const int clamps = sCounterClamps;
    int given = 0;
    for (int i = 0; i < count; ++i) {
        if (!IsGiveableItemId(ids[i])) {
            continue;
        }
        MmGiveOneCopy(ids[i]);
        given++;
    }
    if (MM_GameEvents_Queue().size() > queueDepth) {
        MM_GameEvents_Queue().resize(queueDepth);
    }
    sCounterClamps = clamps;
    return given;
}

// ============================================================================
// MULTIPLICITY BRIDGES (rando tier; src/common/tests/test_combo_logic_multiplicity.c)
// ============================================================================
//
// src/common cannot name an RI_* (ADR 0002), so the counter rows are exposed as
// small integer KINDS: 0 Woodfall small key, 1 Stone Tower small key, 2 Woodfall
// stray fairy, 3 swamp skull token.

namespace {
const RandoItemId kMmComboCounterKinds[] = {
    RI_WOODFALL_SMALL_KEY,
    RI_STONE_TOWER_SMALL_KEY,
    RI_WOODFALL_STRAY_FAIRY,
    RI_GS_TOKEN_SWAMP,
};
constexpr int kMmComboCounterKindCount = (int)(sizeof(kMmComboCounterKinds) / sizeof(kMmComboCounterKinds[0]));
} // namespace

extern "C" int MM_ComboLogic_TestCounterKindCount(void) {
    return kMmComboCounterKindCount;
}

/** The RI_* a kind names, for `assumeOwnItem`; -1 out of range. */
extern "C" int MM_ComboLogic_TestCounterItemId(int kind) {
    if (kind < 0 || kind >= kMmComboCounterKindCount) {
        return -1;
    }
    return (int)kMmComboCounterKinds[kind];
}

/** The kind's current count in the live save (inside a round: the round's). */
extern "C" int MM_ComboLogic_TestCounterValue(int kind) {
    if (kind < 0 || kind >= kMmComboCounterKindCount) {
        return -1;
    }
    return MmCounterValue(MmCounterFor((uint16_t)kMmComboCounterKinds[kind]));
}

/** The kind's maximum — the engine's own rule, not a copy of it. */
extern "C" int MM_ComboLogic_TestCounterMax(int kind) {
    if (kind < 0 || kind >= kMmComboCounterKindCount) {
        return -1;
    }
    const uint16_t id = (uint16_t)kMmComboCounterKinds[kind];
    return MmCounterMax(id, MmCounterFor(id));
}

/** Zero a kind's counter in the live save, so a lock's arithmetic is exact. Call
 *  it only INSIDE a snapshot bracket. Keys are zeroed in both of GiveItem's
 *  fields, so its `< 0` "no keys yet" sentinel branch is not taken. */
extern "C" void MM_ComboLogic_TestZeroCounter(int kind) {
    if (kind < 0 || kind >= kMmComboCounterKindCount) {
        return;
    }
    const MmCounterInfo c = MmCounterFor((uint16_t)kMmComboCounterKinds[kind]);
    switch (c.kind) {
        case MmCounterKind::SmallKey:
            gSaveContext.save.shipSaveInfo.rando.foundDungeonKeys[c.index] = 0;
            DUNGEON_KEY_COUNT(c.index) = 0;
            break;
        case MmCounterKind::StrayFairy:
            gSaveContext.save.saveInfo.inventory.strayFairies[c.index] = 0;
            break;
        case MmCounterKind::SkullToken:
            if (c.index == SCENE_KINSTA1) {
                gSaveContext.save.saveInfo.skullTokenCount &= 0x0000FFFF;
            } else {
                gSaveContext.save.saveInfo.skullTokenCount &= 0xFFFF0000;
            }
            break;
        default:
            break;
    }
}

/** Copies a counter clamp has absorbed since the last MM_ComboLogic_ResetCounters. */
extern "C" int MM_ComboLogic_CounterClamps(void) {
    return sCounterClamps;
}

/** Copies granted in the CURRENT round, by either path (0 outside a round). */
extern "C" int MM_ComboLogic_RoundCopiesGranted(void) {
    return sRound.copiesGranted;
}

// ============================================================================
// THE FILL-CLASS SOURCE (ADR 0010 answer O8; #645 increment 3, lane K5)
// ============================================================================
//
// MM's rows for the single-owner classification table in src/common/
// shared_items.{h,c} — the twin of the OoT source in ComboLogicEngineOoT.cpp.
// This TU is the SOURCE, never the owner: the owner walks it once and every
// consumer reads the owner's stored row. It lives here because this is already
// the MM TU that may name `RI_*` for the coordinator (ADR 0002) and it links
// WHOLE_ARCHIVE, so the registrar survives the link as the engine's does.
//
// Deliberately NOT inside the engine's vtable or the pool bridges K4's
// multiplicity work edits: the bag will read the owner table, not this function.

#include "shared_items.h" // src/common — the owner this source registers with

namespace {
/**
 * The #525 SHARED KIND an MM item's give feeds (shared_items.h, "ONE CLASS PER
 * CROSS-GAME SHARED QUANTITY", #731), or 0 — the twin of OoT's
 * OoTFillClassSharedKind. Three of these kinds are where MM's own fill predicate
 * and OoT's disagree (bombchus, double defense, hearts); the owner reconciles
 * each kind to ONE class, so MM's RITYPE_HEALTH / RITYPE_JUNK copies of them
 * answer PROGRESSION through Combo_ItemClassOf. That is also #733's decision:
 * CHECK_MAX_HP(4) gates two MM checks, and the heart rows the proof needs are
 * therefore REQUIRED bag rows.
 */
uint8_t MMFillClassSharedKind(RandoItemId ri) {
    switch (ri) {
        case RI_RUPEE_GREEN:
        case RI_RUPEE_BLUE:
        case RI_RUPEE_RED:
        case RI_RUPEE_PURPLE:
        case RI_RUPEE_SILVER:
        case RI_RUPEE_HUGE:
            return RSBS_SHARED_RES_RUPEES;
        case RI_HEART_PIECE:
        case RI_HEART_CONTAINER:
            return RSBS_SHARED_RES_HEALTH_QUARTERS;
        case RI_RECOVERY_HEART:
            return RSBS_SHARED_RES_HEALTH_CURRENT;
        case RI_DOUBLE_DEFENSE:
            return RSBS_SHARED_RES_DOUBLE_DEFENSE;
        case RI_PROGRESSIVE_WALLET:
        case RI_WALLET_ADULT:
        case RI_WALLET_GIANT:
        case RI_WALLET_TYCOON: // #1702 C4: the third step under MM's own Tycoon's Wallet
            return RSBS_SHARED_RES_WALLET_TIER;
        case RI_PROGRESSIVE_MAGIC:
            return RSBS_SHARED_RES_MAGIC_LEVEL;
        case RI_MAGIC_JAR_SMALL:
        case RI_MAGIC_JAR_BIG:
            return RSBS_SHARED_RES_MAGIC_CURRENT;
        case RI_PROGRESSIVE_BOW:
        case RI_QUIVER_40:
        case RI_QUIVER_50:
            return RSBS_SHARED_RES_QUIVER_TIER;
        case RI_PROGRESSIVE_BOMB_BAG:
        case RI_BOMB_BAG_20:
        case RI_BOMB_BAG_30:
        case RI_BOMB_BAG_40:
            return RSBS_SHARED_RES_BOMB_BAG_TIER;
        case RI_ARROWS_10:
        case RI_ARROWS_30:
        case RI_ARROWS_50:
            return RSBS_SHARED_RES_ARROW_COUNT;
        case RI_BOMBS_5:
        case RI_BOMBS_10:
            return RSBS_SHARED_RES_BOMB_COUNT;
        case RI_BOMBCHU:
        case RI_BOMBCHU_5:
        case RI_BOMBCHU_10:
            return RSBS_SHARED_RES_BOMBCHU_COUNT;
        case RI_DEKU_STICK:
        case RI_DEKU_STICKS_5:
            return RSBS_SHARED_RES_STICK_COUNT;
        case RI_DEKU_NUT:
        case RI_DEKU_NUTS_5:
        case RI_DEKU_NUTS_10:
            return RSBS_SHARED_RES_NUT_COUNT;
        case RI_HOOKSHOT:
            return RSBS_SHARED_RES_HOOKSHOT_TIER;
        case RI_OCARINA:
            return RSBS_SHARED_RES_OCARINA_TIER;
        // #1145: MM's pool sword, so OoT's pickup of it steps the shared sword
        // (armed only by the frozen Shared Kokiri Sword bit). Only its first copy
        // is the Kokiri Sword: OoT's step shim asks Combo_SharedPickupStepAdmitted,
        // and a later copy crosses to become MM's Razor or Gilded Sword. Its class
        // stays PROGRESSION and the kind is KEEP_ALL, so the pool and the bag do not
        // move. RI_SWORD_KOKIRI is not tagged: no MM pool places it.
        case RI_PROGRESSIVE_SWORD:
            return RSBS_SHARED_RES_KOKIRI_SWORD;
        // #970: a bottle, whatever it holds (MM's six bottle checks). The policy
        // trims only while the frozen Shared Bottles rule arms the kind.
        case RI_BOTTLE_EMPTY:
        case RI_BOTTLE_CHATEAU_ROMANI:
        case RI_BOTTLE_GOLD_DUST:
        case RI_BOTTLE_MILK:
        case RI_BOTTLE_RED_POTION:
            return RSBS_SHARED_RES_BOTTLE_COUNT;
        default:
            return 0u;
    }
}

/** The size of one copy of an MM item in its shared kind's units (ABI 3, the
 *  #525 pool policy): a heart container is four heart pieces; a bombchu pack is
 *  as many bombchus as MM's give adds (ITEM_BOMBCHUS_1/5/10, z_parameter.c's
 *  sBombchuRefillCounts; #1061: a pack found in Hyrule is credited to the pool
 *  at pickup by this many, shared_resources.h); every other copy is one unit.
 *  0 for an item that feeds no kind. */
uint8_t MMFillClassSharedUnits(RandoItemId ri, uint8_t sharedKind) {
    if (sharedKind == 0u) {
        return 0u;
    }
    switch (ri) {
        case RI_HEART_CONTAINER:
            return (uint8_t)RSBS_SHARED_QTY_UNITS_CONTAINER;
        case RI_BOMBCHU:
            return 1u;
        case RI_BOMBCHU_5:
            return 5u;
        case RI_BOMBCHU_10:
            return 10u;
        default:
            return (uint8_t)RSBS_SHARED_QTY_UNITS_PIECE;
    }
}
} // namespace

/** The chest grade (#862) of an MM item: the RandoItemType MM's own chests are
 *  dressed by when they hold it (Items.cpp's randoItemType, what EnBox.cpp's
 *  EnBox_RandoPostLimbDraw switches on), in the neutral vocabulary. */
static uint8_t MMChestGradeOf(RandoItemType type) {
    switch (type) {
        case RITYPE_MAJOR:
            return RSBS_CHEST_GRADE_MAJOR;
        case RITYPE_LESSER:
            return RSBS_CHEST_GRADE_LESSER;
        case RITYPE_JUNK:
            return RSBS_CHEST_GRADE_JUNK;
        case RITYPE_HEALTH:
            return RSBS_CHEST_GRADE_HEALTH;
        case RITYPE_BOSS_KEY:
            return RSBS_CHEST_GRADE_BOSS_KEY;
        case RITYPE_SMALL_KEY:
            return RSBS_CHEST_GRADE_SMALL_KEY;
        case RITYPE_SKULLTULA_TOKEN:
            return RSBS_CHEST_GRADE_TOKEN;
        case RITYPE_STRAY_FAIRY:
            return RSBS_CHEST_GRADE_FAIRY;
        case RITYPE_MASK:
            return RSBS_CHEST_GRADE_MASK;
        default:
            return RSBS_CHEST_GRADE_NONE;
    }
}

/**
 * Classify one MM item id (ComboItemClassifyFn). The precedence is the owner's
 * (shared_items.h): TRAP, then PROGRESSION by MM's OWN fill predicate, then
 * RENEWABLE, then JUNK.
 *
 * MM's fill predicate is GlitchlessLogic.cpp's non-junk test — `randoItemType`
 * is neither RITYPE_JUNK nor RITYPE_HEALTH — taken verbatim. It is generous
 * (maps, compasses, owl statues, Tingle maps and the gold-dust refill are all
 * RITYPE_LESSER and therefore non-junk to MM's fill), and it calls RI_TRAP
 * non-junk too, which is exactly why TRAP is decided first.
 *
 * RENEWABLE: the rest of RITYPE_JUNK — ammo, rupees, refills, recovery hearts,
 * magic jars — except RI_JUNK itself, the cover item a skipped or foreign-hosting
 * check holds, which is JUNK. RITYPE_HEALTH (heart pieces, heart containers,
 * double defense) is JUNK: not regainable, and not progression to MM's fill.
 *
 * RI_NONE ("nothing") IS A FILL ITEM, class JUNK (lane K9, measured): it is the
 * vanilla item of every drop check that holds nothing — pots, grass, crates and the
 * like — and GeneratePools pushes it into the pool like any other vanilla item once
 * those categories are shuffled (the "maximal" measurement profile's MM pool held
 * 86 RI_NONE rows). A pool row the owner could not classify would make the bag
 * builder refuse the whole pool, and "a host that gives nothing" is exactly what
 * filler is: not progression, not regainable. It never crosses (junk never does)
 * and is never given (IsGiveableItemId still refuses it), so the #488 sentinel
 * hazard the giveable test guards against is not reopened.
 *
 * NOT A FILL ITEM (returns 0): ids past RI_MAX or with no Items row, the sentinel
 * RI_UNKNOWN, and RI_TRIFORCE_PIECE_PREVIOUS, which Items.cpp says "only exists to
 * aid in the drawing of unique models" — CheckQueue swaps it in for display, and
 * no pool ever holds it.
 *
 * ARMING: the criterion-3 give-capability families (souls, ocarina buttons,
 * swim, the six concrete clocks, and Progressive Time on its own bit since
 * #1437) carry their RSBS_GIVECAP_* bit, and triforce pieces are a
 * per-world goal quantity. No confinement family: MM's fill places its whole pool
 * in one pass, so no MM setting holds an item in a restricted pass (small keys
 * included — which is the asymmetry with OoT's keysanity the owner's predicate
 * exists to express).
 */
extern "C" int MM_ComboLogic_ClassifyItem(uint16_t id, ComboItemClassRow* out) {
    ComboItemClassRow row = { RSBS_FILL_CLASS_NONE, 0u, 0u, 0u, RSBS_CHEST_GRADE_NONE };
    if (out != nullptr) {
        *out = row;
    }
    if (Rando::StaticData::Items.empty()) {
        return -1; // a static std::map in another TU: not constructed yet
    }
    if (id >= (uint16_t)RI_MAX) {
        return 0;
    }
    const RandoItemId ri = (RandoItemId)id;
    const auto it = Rando::StaticData::Items.find(ri);
    if (it == Rando::StaticData::Items.end() || ri == RI_UNKNOWN || ri == RI_TRIFORCE_PIECE_PREVIOUS) {
        return 0;
    }
    const RandoItemType type = it->second.randoItemType;

    if (ri == RI_TRAP) {
        row.fillClass = RSBS_FILL_CLASS_TRAP;
    } else if (type != RITYPE_JUNK && type != RITYPE_HEALTH) {
        row.fillClass = RSBS_FILL_CLASS_PROGRESSION;
    } else if (type == RITYPE_JUNK && ri != RI_JUNK && ri != RI_NONE) {
        row.fillClass = RSBS_FILL_CLASS_RENEWABLE;
    } else {
        row.fillClass = RSBS_FILL_CLASS_JUNK;
    }

    // The same contiguous ranges GeneratePools.cpp walks to add these families.
    if ((ri >= RI_SOUL_BOSS_GOHT && ri <= RI_SOUL_BOSS_TWINMOLD) ||
        (ri >= RI_SOUL_ENEMY_ALIEN && ri <= RI_SOUL_ENEMY_WOLFOS)) {
        row.armedBy = RSBS_FILL_ARM_SOULS;
    } else if (ri >= RI_OCARINA_BUTTON_A && ri <= RI_OCARINA_BUTTON_C_UP) {
        row.armedBy = RSBS_FILL_ARM_OCARINA_BUTTONS;
    } else if (ri == RI_ABILITY_SWIM) {
        row.armedBy = RSBS_FILL_ARM_SWIM;
    } else if (ri >= RI_TIME_DAY_1 && ri <= RI_TIME_NIGHT_3) {
        row.armedBy = RSBS_FILL_ARM_CLOCKS;
    } else if (ri == RI_TIME_PROGRESSIVE) {
        // #1437: the progressive modes' one clock, armed by its own bit
        // (MM_Rando_PublishProfileGiveCaps), never by the concrete family's.
        row.armedBy = RSBS_FILL_ARM_CLOCKS_PROGRESSIVE;
    } else if (ri == RI_TRIFORCE_PIECE) {
        row.armedBy = RSBS_FILL_ARM_WORLD_EVENT;
    }
    row.sharedKind = (row.fillClass == RSBS_FILL_CLASS_TRAP) ? 0u : MMFillClassSharedKind(ri);
    // The size of one copy in its kind's units (ABI 3, the #525 pool policy;
    // a bombchu pack's size since #1061): see MMFillClassSharedUnits.
    row.sharedUnits = MMFillClassSharedUnits(ri, row.sharedKind);
    // How an OoT chest hosting this item is dressed (#862): MM's own grade for it.
    row.chestGrade = MMChestGradeOf(type);
    if (out != nullptr) {
        *out = row;
    }
    return 1;
}

namespace {
const ComboItemClassSource kMMItemClassSource = {
    /* abiVersion */ RSBS_ITEM_CLASS_SOURCE_ABI,
    /* idSpace    */ (uint16_t)RI_MAX,
    /* classify   */ MM_ComboLogic_ClassifyItem,
};

struct MMItemClassRegistrar {
    MMItemClassRegistrar() {
        Combo_RegisterItemClassSource(GAME_MM, &kMMItemClassSource);
        // #1652 A2: MM has no stick or nut capacity item, so OoT's bag reaches MM's
        // solver through these logic-only ids (shared_items.h, SHARED-CREDIT
        // STAND-INS). Armed only by the frozen bag shuffles.
        Combo_RegisterSharedCreditStandIn(GAME_MM, RSBS_SHARED_RES_STICK_TIER, (uint16_t)RI_DEKU_STICK_BAG);
        Combo_RegisterSharedCreditStandIn(GAME_MM, RSBS_SHARED_RES_NUT_TIER, (uint16_t)RI_DEKU_NUT_BAG);
        // #1702 C8: MM has no Bombchu Bag of its own; OoT's reaches MM's solver
        // through this logic-only id, armed only by the frozen 0x80 marker.
        Combo_RegisterSharedCreditStandIn(GAME_MM, RSBS_SHARED_RES_BOMBCHU_BAG_TIER, (uint16_t)RI_BOMBCHU_BAG);
    }
};
const MMItemClassRegistrar gMMItemClassRegistrar;
} // namespace

/** TEST BRIDGE (redship tier): MM's own fill predicate for one id, read directly
 *  off Rando::StaticData::Items and NOT through the classifier, so the lock can
 *  check the classifier's precedence against it. 1 non-junk (the fill's
 *  "may unlock something"), 0 junk or health, -1 no Items row. */
extern "C" int MM_ComboLogic_TestFillAdvancement(uint16_t id) {
    const auto it = Rando::StaticData::Items.find((RandoItemId)id);
    if (id >= (uint16_t)RI_MAX || it == Rando::StaticData::Items.end()) {
        return -1;
    }
    const RandoItemType type = it->second.randoItemType;
    return (type != RITYPE_JUNK && type != RITYPE_HEALTH) ? 1 : 0;
}

// ============================================================================
// MM'S CRITICAL-RENEWABLES SOURCE (OoTMM groups.ts:535, locations.ts:90-109;
// src/common/critical_renewables.h)
// ============================================================================
//
// THE KINDS: OoTMM's six MM critical renewables, one MM item each (OoTMM's
// MM_POTION_RED / MM_POTION_BLUE / MM_MILK are the refills, not the bottles).
//
// THE HOSTS: OoTMM's renewable list intersected with what this port re-gives.
//   - RCTYPE_SHOP: a shuffled shelf restocks whatever is still obtainable
//     (ActorBehavior/EnGirlA.cpp EnGirlA_RandoRestock and ShopShelfSlotSold); a
//     counter slot (the milk bar, Gorman's milk) sells again every cycle
//     (ShopCounterSlotSold reads cycleObtained). Minus OoTMM's ONE_TIME_SHOP_CHECKS
//     (locations.ts:37): the two Bomb Shop bomb bags and the All-Night Mask.
//   - RCTYPE_TINGLE_SHOP: Tingle sells a map again while it is obtainable
//     (ActorBehavior/EnBal.cpp TingleMapSlotSold). OoTMM's MM_TINGLE.
//   - RCTYPE_COW: a shuffled cow gives its item again every cycle
//     (ActorBehavior/EnCow.cpp, `cycleObtained`).
//   NOT OoTMM's MM_SCRUBS: a shuffled business scrub sells its shuffled item once
//   (ActorBehavior/EnAkindonuts.cpp, RANDO_INF_PURCHASED_*). Afterwards it sells
//   its VANILLA goods again, as an unshuffled one always does, so its vanilla item
//   counts as renewed below; so does a cow's milk, which a shuffled cow gives once
//   its cycle's item is taken (EnCow.cpp falls through to vanilla).
namespace {

int MMCritKindOf(uint16_t id) {
    switch ((RandoItemId)id) {
        case RI_SHIELD_HERO:
            return RSBS_CRIT_MM_HERO_SHIELD;
        case RI_BOMBCHU_10:
            return RSBS_CRIT_MM_BOMBCHU_10;
        case RI_MAGIC_BEAN:
            return RSBS_CRIT_MM_MAGIC_BEAN;
        case RI_RED_POTION_REFILL:
            return RSBS_CRIT_MM_RED_POTION;
        case RI_BLUE_POTION_REFILL:
            return RSBS_CRIT_MM_BLUE_POTION;
        case RI_MILK_REFILL:
            return RSBS_CRIT_MM_MILK;
        default:
            return -1;
    }
}

int MMCritHostRenews(uint16_t hostCheck) {
    if (hostCheck == (uint16_t)RC_UNKNOWN || hostCheck >= (uint16_t)RC_MAX) {
        return 0;
    }
    const auto it = Rando::StaticData::Checks.find((RandoCheckId)hostCheck);
    if (it == Rando::StaticData::Checks.end()) {
        return 0;
    }
    switch (it->second.randoCheckType) {
        case RCTYPE_SHOP:
            return (hostCheck == (uint16_t)RC_BOMB_SHOP_ITEM_03 ||
                    hostCheck == (uint16_t)RC_BOMB_SHOP_ITEM_04_OR_CURIOSITY_SHOP_ITEM ||
                    hostCheck == (uint16_t)RC_CURIOSITY_SHOP_SPECIAL_ITEM)
                       ? 0
                       : 1;
        case RCTYPE_TINGLE_SHOP:
        case RCTYPE_COW:
            return 1;
        default:
            return 0;
    }
}

/** Does `rc` hand out its VANILLA item again even when it is shuffled (after its
 *  one shuffled give)? The cows and OoTMM's three MM business scrubs. */
bool MMCritVanillaResumes(RandoCheckId rc, RandoCheckType type) {
    return type == RCTYPE_COW || rc == RC_SOUTHERN_SWAMP_SCRUB_BEANS || rc == RC_ZORA_HALL_SCRUB_POTION_REFILL ||
           rc == RC_IKANA_CANYON_SCRUB_POTION_REFILL;
}

/**
 * The kinds MM already renews: a renewable check the fill does not own (neither in
 * the host pool nor marked shuffled, so it keeps its vanilla item and vanilla
 * behaviour), a check whose vanilla goods resume after its shuffled give, and an
 * MM item this engine already holds on a renewable host. A skipped (excluded)
 * check is marked shuffled with RI_JUNK by GeneratePools, so it never counts as
 * vanilla.
 */
uint32_t MMCritKindsRenewedNow() {
    uint32_t bits = 0u;
    const std::vector<uint16_t>& pool = HostUniverse();
    for (const auto& [rc, check] : Rando::StaticData::Checks) {
        if (rc == RC_UNKNOWN || (uint32_t)rc >= (uint32_t)RC_MAX) {
            continue;
        }
        const bool inPool = std::binary_search(pool.begin(), pool.end(), (uint16_t)rc);
        const bool vanilla = !inPool && !RANDO_SAVE_CHECKS[rc].shuffled;
        const bool renews = MMCritHostRenews((uint16_t)rc) != 0;
        const int vanillaKind = MMCritKindOf((uint16_t)check.randoItemId);
        if (vanillaKind >= 0 && (MMCritVanillaResumes(rc, check.randoCheckType) || (vanilla && renews))) {
            bits |= 1u << vanillaKind;
        }
        if (inPool && renews) {
            const auto held = sHeld.find((uint16_t)rc);
            if (held != sHeld.end() && held->second.item.originGame == (uint8_t)GAME_MM) {
                const int kind = MMCritKindOf(held->second.item.id);
                if (kind >= 0) {
                    bits |= 1u << kind;
                }
            }
        }
    }
    return bits;
}

const ComboCriticalRenewableSource kMMCriticalRenewableSource = {
    /* abiVersion      */ RSBS_CRITICAL_RENEWABLE_SOURCE_ABI,
    /* kindOf          */ MMCritKindOf,
    /* hostRenews      */ MMCritHostRenews,
    /* kindsRenewedNow */ MMCritKindsRenewedNow,
};

struct MMCriticalRenewableRegistrar {
    MMCriticalRenewableRegistrar() {
        Combo_RegisterCriticalRenewableSource((uint8_t)GAME_MM, &kMMCriticalRenewableSource);
    }
};
const MMCriticalRenewableRegistrar gMMCriticalRenewableRegistrar;

} // namespace

/**
 * TEST BRIDGE (redship tier, ROM-free: MM's static check and item tables only).
 * MM's registered source answers OoTMM's list with this port's exclusions:
 * every kind, every renewable host type, the three one-time shop checks, a
 * business scrub, a chest. @return 0, or the first failing step's code.
 */
extern "C" int MM_ComboLogic_TestCriticalRenewables(void) {
    const ComboCriticalRenewableSource* src = Combo_GetCriticalRenewableSource((uint8_t)GAME_MM);
    if (src != &kMMCriticalRenewableSource) {
        return 1; // the registrar was elided, or another source took the slot
    }
    const struct {
        RandoItemId item;
        int kind;
    } kKinds[] = {
        { RI_SHIELD_HERO, RSBS_CRIT_MM_HERO_SHIELD },
        { RI_BOMBCHU_10, RSBS_CRIT_MM_BOMBCHU_10 },
        { RI_MAGIC_BEAN, RSBS_CRIT_MM_MAGIC_BEAN },
        { RI_RED_POTION_REFILL, RSBS_CRIT_MM_RED_POTION },
        { RI_BLUE_POTION_REFILL, RSBS_CRIT_MM_BLUE_POTION },
        { RI_MILK_REFILL, RSBS_CRIT_MM_MILK },
        // Not OoTMM's: the bottles, the other chu packs, the Mirror Shield.
        { RI_BOTTLE_RED_POTION, -1 },
        { RI_BOTTLE_MILK, -1 },
        { RI_BOMBCHU_5, -1 },
        { RI_SHIELD_MIRROR, -1 },
        { RI_GREEN_POTION_REFILL, -1 },
    };
    for (const auto& k : kKinds) {
        if (src->kindOf((uint16_t)k.item) != k.kind) {
            fprintf(stderr, "[MM CriticalRenewables] kindOf(%d) = %d, expected %d\n", (int)k.item,
                    src->kindOf((uint16_t)k.item), k.kind);
            return 2;
        }
    }
    const struct {
        RandoCheckId rc;
        int renews;
    } kHosts[] = {
        { RC_TRADING_POST_SHOP_ITEM_03, 1 },                // a shelf
        { RC_ZORA_SHOP_ITEM_01, 1 },                        // a shelf
        { RC_BOMB_SHOP_ITEM_02, 1 },                        // the chu shelf
        { RC_HAGS_POTION_SHOP_ITEM_03, 1 },                 // a shelf
        { RC_MILK_BAR_PURCHASE_MILK, 1 },                   // a counter, every cycle
        { RC_GORMAN_MILK_PURCHASE, 1 },                     // a counter, every cycle
        { RC_MILK_ROAD_TINGLE_MAP_01, 1 },                  // Tingle
        { RC_ROMANI_RANCH_BARN_COW_LEFT, 1 },               // a cow, every cycle
        { RC_BOMB_SHOP_ITEM_03, 0 },                        // OoTMM one-time: Bomb Shop Bomb Bag
        { RC_BOMB_SHOP_ITEM_04_OR_CURIOSITY_SHOP_ITEM, 0 }, // OoTMM one-time: Bomb Bag 2
        { RC_CURIOSITY_SHOP_SPECIAL_ITEM, 0 },              // OoTMM one-time: All-Night Mask
        { RC_SOUTHERN_SWAMP_SCRUB_BEANS, 0 },               // a shuffled scrub sells its item once
        { RC_STONE_TOWER_INVERTED_CHEST_03, 0 },            // a chest
    };
    for (const auto& h : kHosts) {
        if (src->hostRenews((uint16_t)h.rc) != h.renews) {
            fprintf(stderr, "[MM CriticalRenewables] hostRenews(%d) = %d, expected %d\n", (int)h.rc,
                    src->hostRenews((uint16_t)h.rc), h.renews);
            return 3;
        }
    }
    // Out of range and the sentinel are no hosts.
    if (src->hostRenews((uint16_t)RC_UNKNOWN) != 0 || src->hostRenews((uint16_t)RC_MAX) != 0) {
        return 4;
    }
    return 0;
}

// ============================================================================
// THE PAIRED CREATION'S FILL (ADR 0010 increment 3, D3; lane K11)
// ============================================================================
//
// Called from OnFileCreate's paired branch, INSIDE the attempt ladder, in place
// of MM's own fill and the forward crossing pass. The live save is in its
// file-creation state (GeneratePools has run over it, the starting items are
// granted), which is the state combo_logic.h's `beginQuery` contract makes the
// caller's job for an engine with no detached save.
//
// Throws, as MM's own fill does, so the ladder's two catches keep their meaning:
//   - Rando::Logic::GenerationTimeout for the per-attempt ROUND-BUDGET stop
//     (RSBS_COMBO_LOGIC_ERR_ABORTED; a round count since #950, never a clock):
//     the ladder stops and never climbs a rung on it (#581 §2a);
//   - std::runtime_error for every deterministic dead end (no candidate under a
//     proving rung, the GOAL unprovable): a rung, re-derived from the next
//     attempt's seed;
//   - Rando::Foreign::PairedFillRefused for everything another seed cannot change,
//     including No Logic's capacity NO_CANDIDATE and the All Locations
//     pre-flight's named refusal (ABI 8).
// Combo_SingleBag_Run has already rolled both engines back on a failure.
//
// ON SUCCESS it also runs MM's OWN PASS over MM's leftover hosts (combo_logic.h,
// THE BAG MODEL shape 4): the rows the bag did not take (MM's junk, renewables and
// traps), traps first, the rest shuffled with MM's own fill RNG, padded with
// RI_JUNK exactly as the native balance pads. A row THE SHARED-QUANTITY TRIM
// removed (RSBS_SINGLE_BAG_MM_ROW_TRIMMED) is not its item any more: it joins the
// rest as ONE RI_JUNK copy, so its host gets filler and never the dead pickup.
// The native balance step itself does NOT run over a paired world's pool: it
// would erase or fold rows the bag admitted
// (MM's bombchus and hearts are PROGRESSION), which is the decision combo_logic.h
// ("MM'S BALANCE STEP AND THE BAG") left to this lane: the bag is composed from the
// pre-balance pool, and only the leftovers are balanced, by this pass.
namespace {
/** " (N Triforce Pieces)" for a game that holds pieces, else nothing: a shortfall a
 *  direction made is not a hunt's. */
std::string SingleBagHomeShortPieces(uint16_t pieces) {
    if (pieces == 0u) {
        return std::string();
    }
    return " (" + std::to_string(pieces) + " Triforce Pieces)";
}

/** #1483: the stderr words for a fill Combo_SingleBag_HomeShortGames names: which
 *  game's own items outnumber its own empty checks, by how many. */
std::string SingleBagHomeShortText(const ComboSingleBagReport& report) {
    const uint32_t shortGames = Combo_SingleBag_HomeShortGames(&report);
    std::string text;
    if ((shortGames & RSBS_COMBO_HALF_OOT) != 0u) {
        text += "Ocarina of Time must keep " + std::to_string(report.homeRequiredOoT) + " required item(s)" +
                SingleBagHomeShortPieces(report.triforcePiecesOoT) + " on its " + std::to_string(report.hostsOoT) +
                " empty check(s)";
    }
    if ((shortGames & RSBS_COMBO_HALF_MM) != 0u) {
        if (!text.empty()) {
            text += "; ";
        }
        text += "Majora's Mask must keep " + std::to_string(report.homeRequiredMM) + " required item(s)" +
                SingleBagHomeShortPieces(report.triforcePiecesMM) + " on its " + std::to_string(report.hostsMM) +
                " empty check(s)";
    }
    return text + ", so no seed can place them";
}
} // namespace

void Rando::Foreign::RunPairedSingleBagFill(std::vector<RandoCheckId>& checkPool, std::vector<RandoItemId>& itemPool,
                                            int ladderAttempt) {
    // THE LADDER'S TEST RUNG (ForceShortForeignPlacements): a deterministic dead
    // end injected BEFORE any engine is touched, so the attempt fails the way a
    // real one does and the next attempt re-derives from its own seed. Zero on
    // every shipping path.
    sLastSongChecksJunked = 0;
    sLastSongChecksPadded = 0;
    if (Rando::Foreign::ConsumeForcedLadderRung()) {
        throw std::runtime_error("single-bag fill: injected ladder rung (test)");
    }
    std::vector<uint16_t> hosts;
    hosts.reserve(checkPool.size());
    for (const RandoCheckId randoCheckId : checkPool) {
        if (randoCheckId != RC_UNKNOWN) {
            hosts.push_back((uint16_t)randoCheckId);
        }
    }
    MM_ComboLogic_SetHostPool(hosts.data(), (int)hosts.size());

    std::vector<uint16_t> items(itemPool.size(), 0);
    for (size_t i = 0; i < itemPool.size(); ++i) {
        items[i] = (uint16_t)itemPool[i];
    }
    std::vector<uint16_t> flags(items.size(), 0);
    if (!items.empty() && MM_ComboLogic_MarkPoolRows(items.data(), (int)items.size(), flags.data()) < 0) {
        throw std::runtime_error("single-bag fill: MM's pool is not the one GeneratePools just returned");
    }
    // THE HOST GROUPS (#1502): Own Dungeon and Song Locations, as each row's group
    // mask. With every placement option at Anywhere no row is confined and the bag
    // fills exactly as it did before (Combo_SingleBag_Run passes no masks).
    std::vector<uint32_t> confine(items.size(), 0u);
    const int confinedRows =
        items.empty() ? 0 : MM_ComboLogic_PoolRowConfineMasks(items.data(), (int)items.size(), confine.data());
    sLastPairedItems = items;
    sLastPairedMasks = confine;

    // The per-attempt budget, in coordinator fill rounds (#950): a compile-time
    // constant, or a lock's armed override (Combo_GenBudget_SetRoundBudgetOverride).
    // No clock and no host scale: the same seed is stopped here on every machine
    // or on none.
    const uint32_t roundBudget = Combo_GenBudget_RoundsPerAttempt(ladderAttempt);

    std::vector<uint8_t> inBag(items.size(), 0);
    ComboSingleBagReport report;
    const int status = Combo_SingleBag_Run(items.data(), flags.data(), confinedRows > 0 ? confine.data() : nullptr,
                                           (int)items.size(), ladderAttempt, roundBudget, inBag.data(), &report);
    if (status == RSBS_COMBO_LOGIC_ERR_ABORTED) {
        throw Rando::Logic::GenerationTimeout("single-bag fill stopped by its " + std::to_string(roundBudget) +
                                              "-round per-attempt budget after " + std::to_string(report.fill.rounds) +
                                              " rounds");
    }
    // THE TOTAL-BUDGET LOCK'S RUNG (MMPairedExhaustion, #950): a deterministic dead
    // end injected AFTER a real fill, so the attempt charges the ladder's total
    // with real rounds before it fails. Rolled back exactly as a world dead end
    // is (Combo_SingleBag_Run's failure path). Zero on every shipping path.
    if (status == RSBS_COMBO_LOGIC_OK && Rando::Foreign::ConsumeForcedLadderRungAfterFill()) {
        Combo_Logic_ResetPlacements();
        throw std::runtime_error("single-bag fill: injected ladder rung after " + std::to_string(report.fill.rounds) +
                                 " rounds (test)");
    }
    if (status != RSBS_COMBO_LOGIC_OK && !Combo_SingleBag_StatusIsWorldDeadEnd(status, report.rung)) {
        // Not a world dead end: a refusal to run (no frozen identity, OoT not at
        // its general-pass point), a missing engine, a capacity overflow, an
        // engine defect, No Logic running out of free hosts, or (ABI 8) the All
        // Locations pre-flight finding locations, or a goal, no seed can reach. Another seed
        // cannot change any of them, so this is NOT a ladder rung (PR #743
        // review): the ladder fails the creation at once with this reason.
        std::string why = std::string("single-bag fill refused: ") + Combo_Logic_StatusName(status);
        if (status == RSBS_COMBO_LOGIC_ERR_LOCATIONS_UNREACHABLE) {
            char names[512];
            const int count = Combo_Logic_FormatUnreachable(names, sizeof(names), 8);
            why += " - " + std::to_string(count) + " location(s) no seed can reach under these settings: " + names;
        } else if (status == RSBS_COMBO_LOGIC_ERR_GOAL_UNREACHABLE) {
            why += " - no seed can finish the goal under these settings (Ocarina of Time half " +
                   std::to_string(report.fill.goalOoT) + ", Majora's Mask half " + std::to_string(report.fill.goalMM) +
                   " with every required item assumed)";
        } else if (status == RSBS_COMBO_LOGIC_ERR_NO_START_HOST) {
            why += " - no check of either game can be reached before some item is found, so this world cannot start";
        } else if (status == RSBS_COMBO_LOGIC_ERR_HOME_CAPACITY ||
                   (status == RSBS_COMBO_LOGIC_ERR_NO_CANDIDATE && Combo_SingleBag_HomeShortGames(&report) != 0u)) {
            // #1483: one game's own items outnumber its own checks, whatever the
            // other game has free.
            why += " - " + SingleBagHomeShortText(report);
        } else if (status == RSBS_COMBO_LOGIC_ERR_NO_CANDIDATE) {
            why += " - No Logic: both worlds together hold fewer free checks than the bag's required items (" +
                   std::to_string(report.fill.requiredPlaced) + " placed before they ran out)";
        } else if (status == RSBS_COMBO_LOGIC_ERR_GROUP_CAPACITY) {
            ComboLogicGroupShortfall shortfall;
            if (Combo_Logic_LastGroupShortfall(&shortfall) && (shortfall.mask & RSBS_COMBO_GROUP_WIDE_MASK) != 0u) {
                // THE SHARED SONG POOL (#1542): OoTMM's own sentence first
                // (solve.ts placeSemiShuffled), recorded for the locks and named
                // in this refusal; the excluded song checks of both games are a
                // fact of the settings too, so the advice can name them.
                const uint8_t side = shortfall.game == (uint8_t)GAME_OOT  ? (uint8_t)RSBS_SONG_POOL_SHORT_OOT
                                     : shortfall.game == (uint8_t)GAME_MM ? (uint8_t)RSBS_SONG_POOL_SHORT_MM
                                     : shortfall.wholeGroup != 0          ? (uint8_t)RSBS_SONG_POOL_SHORT_BOTH
                                                                          : (uint8_t)RSBS_SONG_POOL_SHORT_SOME;
                char songText[384];
                (void)Combo_SongPoolCapacityRefusal(side, (uint32_t)shortfall.rows, (uint32_t)shortfall.hosts,
                                                    (uint32_t)shortfall.rowsOoT, (uint32_t)shortfall.rowsMM,
                                                    OoT_ComboLogic_ExcludedSongChecks() +
                                                        MM_ComboLogic_ExcludedSongChecks(),
                                                    songText, sizeof(songText));
                Combo_SongSpotsRecordRefusal(songText);
                why += std::string(" - ") + songText;
            } else if (Combo_Logic_LastGroupShortfall(&shortfall)) {
                why += " - " + MmConfinementGroupName(shortfall.mask) + ": " + std::to_string(shortfall.rows) +
                       " items for " + std::to_string(shortfall.hosts) + " checks";
            }
        }
        throw Rando::Foreign::PairedFillRefused(why + " (not a world dead end; no re-seed can fix it)");
    }
    if (status != RSBS_COMBO_LOGIC_OK) {
        // #1483: still a rung (the status is unchanged), but the stderr reason
        // says when no seed can fit one game's own items.
        std::string why = std::string("single-bag fill: ") + Combo_Logic_StatusName(status) + " after " +
                          std::to_string(report.fill.attempts) + " batch attempt(s)";
        if (Combo_SingleBag_HomeShortGames(&report) != 0u) {
            why += " - " + SingleBagHomeShortText(report);
        }
        throw std::runtime_error(why);
    }
    // THE HOST GROUPS (#1502): every confined row is PROGRESSION to MM's classifier
    // (keys, boss keys, stray fairies and songs are none of RITYPE_JUNK or
    // RITYPE_HEALTH), so the bag took it and the coordinator kept it in its group.
    // MM's own pass below confines nothing, so a confined row left to it would
    // break the setting silently: refuse instead (no seed changes a classifier).
    for (size_t i = 0; i < confine.size(); ++i) {
        if (confine[i] != 0u && inBag[i] == RSBS_SINGLE_BAG_MM_ROW_OWN_PASS) {
            Combo_Logic_ResetPlacements();
            throw Rando::Foreign::PairedFillRefused(
                "single-bag fill refused: MM item " + std::to_string((unsigned)items[i]) + " is confined to " +
                MmConfinementGroupName(confine[i]) +
                " but was left to MM's own pass, which cannot confine it (not a world dead end)");
        }
    }

    // --- MM's own pass over its leftover hosts --------------------------------
    std::vector<RandoItemId> traps;
    std::vector<RandoItemId> rest;
    int trimmedToJunk = 0;
    for (size_t i = 0; i < itemPool.size(); ++i) {
        if (inBag[i] == RSBS_SINGLE_BAG_MM_ROW_IN_BAG) {
            continue;
        }
        if (inBag[i] == RSBS_SINGLE_BAG_MM_ROW_TRIMMED) {
            rest.push_back(RI_JUNK);
            trimmedToJunk++;
            continue;
        }
        SharedItem row = { (uint8_t)GAME_MM, 0, (uint16_t)itemPool[i] };
        if (Combo_ItemClassOf(row) == RSBS_FILL_CLASS_TRAP) {
            traps.push_back(itemPool[i]);
        } else {
            rest.push_back(itemPool[i]);
        }
    }
    const int leftoverTotal = Combo_Logic_LeftoverHosts(GAME_MM, nullptr, 0);
    if (leftoverTotal < 0) {
        throw std::runtime_error("single-bag fill: MM's leftover hosts could not be enumerated");
    }
    std::vector<uint16_t> leftovers((size_t)leftoverTotal, 0);
    if (leftoverTotal > 0) {
        Combo_Logic_LeftoverHosts(GAME_MM, leftovers.data(), leftoverTotal);
    }
    // THE SHARED SONG POOL'S LEFTOVER SONG CHECKS (#1542; OoTMM placeSemiShuffled
    // then fillJunk, solve.ts): a song check the bag's songs left empty takes junk
    // only, never a heart piece, a map or a trap. In host-id order, before the
    // shuffle and before the critical-renewables plan (a song check is never a
    // renewing host here): each takes the first RENEWABLE-class row left to this
    // pass (RI_JUNK included), or RI_JUNK when none is left. No random number is
    // drawn. Not under the pool: nothing here runs, so every other world deals as
    // before.
    int songPadded = 0;
    int songJunked = 0;
    if (MM_ComboLogic_SongPoolUnionLive()) {
        // Under All Locations a critical renewable whose kind is not renewed yet
        // is the planner's below (OoTMM solve.ts moves those copies out of the
        // junk pool before fillJunk), so a song check never takes one: it would
        // not renew there and the planner would never see it.
        const bool critArmed = Combo_CriticalRenewablesArmed(report.rung);
        uint32_t songRenewed[RSBS_FOREIGN_POOL_ORIGIN_COUNT] = {};
        if (critArmed) {
            Combo_CriticalRenewablesRenewedNow(songRenewed);
        }
        std::vector<uint16_t> keep;
        keep.reserve(leftovers.size());
        for (const uint16_t host : leftovers) {
            if (!MmIsSongCheck(host)) {
                keep.push_back(host);
                continue;
            }
            RandoItemId junk = RI_JUNK;
            bool fromPool = false;
            for (size_t r = 0; r < rest.size(); ++r) {
                const SharedItem row = { (uint8_t)GAME_MM, 0, (uint16_t)rest[r] };
                if (critArmed && rest[r] != RI_JUNK && Combo_CriticalRenewablePending(row, songRenewed)) {
                    continue;
                }
                if (rest[r] == RI_JUNK || Combo_ItemClassOf(row) == RSBS_FILL_CLASS_RENEWABLE) {
                    junk = rest[r];
                    rest.erase(rest.begin() + static_cast<std::vector<RandoItemId>::difference_type>(r));
                    fromPool = true;
                    break;
                }
            }
            if (!fromPool) {
                songPadded++;
            }
            songJunked++;
            RANDO_SAVE_CHECKS[host].randoItemId = junk;
            RANDO_SAVE_CHECKS[host].shuffled = true;
        }
        leftovers.swap(keep);
    }
    // Shuffle the hosts with MM's own fill RNG (the stream the ladder seeded for
    // this attempt), then deal traps first and the rest after.
    for (size_t i = 0; i + 1 < leftovers.size(); ++i) {
        std::swap(leftovers[i], leftovers[(size_t)Ship_Random((s32)i, (s32)leftovers.size())]);
    }
    for (size_t i = 0; i + 1 < rest.size(); ++i) {
        std::swap(rest[i], rest[(size_t)Ship_Random((s32)i, (s32)rest.size())]);
    }

    // THE CRITICAL-RENEWABLES RULE (OoTMM solve.ts:1101/1149, All Locations only;
    // src/common/critical_renewables.h). MM's bombchus, potions and milk are
    // renewable-class rows, so this pass, not the bag, places them: the first copy
    // of each kind MM does not renew yet goes on a leftover host that gives it
    // again (a shop shelf, a counter, Tingle, a cow), BEFORE the traps can take
    // those hosts. Both orders are the shuffles above; no random number is drawn,
    // so a world with nothing pending is dealt exactly as before.
    std::vector<bool> hostTaken(leftovers.size(), false);
    std::vector<bool> restTaken(rest.size(), false);
    int renewPlanned = 0;
    if (Combo_CriticalRenewablesArmed(report.rung) && !rest.empty()) {
        std::vector<uint16_t> restIds(rest.size(), 0);
        for (size_t i = 0; i < rest.size(); ++i) {
            restIds[i] = (uint16_t)rest[i];
        }
        uint32_t renewed[RSBS_FOREIGN_POOL_ORIGIN_COUNT];
        Combo_CriticalRenewablesRenewedNow(renewed);
        std::vector<int> itemIdx(rest.size(), -1);
        std::vector<int> hostIdx(rest.size(), -1);
        uint32_t unhosted = 0u;
        renewPlanned = Combo_CriticalRenewablesPlanFirstCopies(
            (uint8_t)GAME_MM, restIds.data(), (int)restIds.size(), leftovers.data(), (int)leftovers.size(), renewed,
            itemIdx.data(), hostIdx.data(), (int)rest.size(), &unhosted);
        if (renewPlanned < 0) {
            // Refused (critical_renewables.c logs why): never a plan cut short.
            // A list larger than the host cap, not a world dead end: another seed
            // cannot change it, so this is not a ladder rung.
            Combo_Logic_ResetPlacements();
            throw Rando::Foreign::PairedFillRefused(
                "single-bag fill refused: the critical-renewables plan does not fit its capacity (not a world dead "
                "end; no re-seed can fix it)");
        }
        if (unhosted != 0u) {
            // Every renewing host is taken (by the bag) and a first copy is still
            // pending: OoTMM's LogicSeedError. A world dead end, so the ladder
            // re-seeds; rolled back as the after-fill rung above is.
            std::string kinds;
            for (int k = 0; k < RSBS_CRIT_KIND_CAP; ++k) {
                if ((unhosted & (1u << k)) != 0u) {
                    kinds +=
                        std::string(kinds.empty() ? "" : ", ") + Combo_CriticalRenewableKindName((uint8_t)GAME_MM, k);
                }
            }
            Combo_Logic_ResetPlacements();
            throw std::runtime_error("single-bag fill: no leftover Majora's Mask host renews the first " + kinds +
                                     " (All Locations' critical renewables)");
        }
        for (int p = 0; p < renewPlanned; ++p) {
            const uint16_t host = leftovers[(size_t)hostIdx[p]];
            RANDO_SAVE_CHECKS[host].randoItemId = rest[(size_t)itemIdx[p]];
            RANDO_SAVE_CHECKS[host].shuffled = true;
            hostTaken[(size_t)hostIdx[p]] = true;
            restTaken[(size_t)itemIdx[p]] = true;
        }
    }

    size_t trapIndex = 0;
    size_t restIndex = 0;
    int restDealt = 0;
    int padded = 0;
    for (size_t h = 0; h < leftovers.size(); ++h) {
        if (hostTaken[h]) {
            continue;
        }
        const uint16_t host = leftovers[h];
        while (restIndex < rest.size() && restTaken[restIndex]) {
            restIndex++;
        }
        RandoItemId item;
        if (trapIndex < traps.size()) {
            item = traps[trapIndex++];
        } else if (restIndex < rest.size()) {
            item = rest[restIndex++];
            restDealt++;
        } else {
            item = RI_JUNK;
            padded++;
        }
        RANDO_SAVE_CHECKS[host].randoItemId = item;
        RANDO_SAVE_CHECKS[host].shuffled = true;
    }
    const int restPlaced = restDealt + renewPlanned;
    fprintf(stderr,
            "[MM] single-bag fill: MM's own pass put %d trap(s) and %d other row(s) (%d of them junk for trimmed "
            "rows) on %d leftover host(s), padded %d with junk, dropped %d trap(s) and %d other row(s) for want of "
            "hosts\n",
            (int)trapIndex, restPlaced, trimmedToJunk, leftoverTotal, padded, (int)(traps.size() - trapIndex),
            (int)rest.size() - restPlaced);
    if (renewPlanned > 0) {
        fprintf(stderr, "[MM] single-bag fill: %d critical renewable first cop%s dealt onto renewing hosts first\n",
                renewPlanned, renewPlanned == 1 ? "y" : "ies");
    }
    if (songJunked > 0) {
        fprintf(stderr,
                "[MM] single-bag fill: the shared song pool left %d song check(s) to MM's junk (%d padded with "
                "RI_JUNK for want of a junk row)\n",
                songJunked, songPadded);
    }
    sLastSongChecksJunked = songJunked;
    sLastSongChecksPadded = songPadded;
    fflush(stderr);
}

#endif /* RSBS_SINGLE_EXECUTABLE */
