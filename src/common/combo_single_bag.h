/**
 * @file combo_single_bag.h
 * @brief The single-bag fill AT THE CREATION EVENT: the production wiring of the
 *        combo-logic coordinator (ADR 0010 increment 3, D3/D5; #645, lane K11).
 *
 * ============================================================================
 * WHAT THIS IS
 * ============================================================================
 *
 * combo_logic.h is the coordinator and its contract; it composes a bag and runs
 * a fill over whatever engines are registered, and it knows nothing about WHEN a
 * world is made. This file is its one production caller: the seam ADR 0010's
 * increment 3 names ("one fill, at the creation event, draws from the union bag
 * and places across both games' shuffled check sets, and its exit condition is
 * the GOAL expression provable under the frozen rung and trick set"). It is
 * deliberately thin: the four things it decides are stated below, and everything
 * else is the coordinator's or an engine's.
 *
 * ============================================================================
 * WHERE IT RUNS, AND WHY THERE
 * ============================================================================
 *
 * The two engines need two different worlds live at once, and exactly one place
 * in the program has both:
 *
 *   - OoT's engine works on `Rando::Context`, which holds OoT's world from the
 *     Generate button (Playthrough_Init -> Fill()) until the file is created.
 *     For a paired world Fill() now STOPS after its restricted passes (shops,
 *     rewards, own-dungeon items, restricted songs, restricted dungeon items,
 *     Link's pocket) and leaves the general pass's hosts empty and its items in
 *     `itemPool` (fill.cpp's RSBS_SINGLE_EXECUTABLE seam). That is audit §4.6's
 *     reading of P14: the union bag is OoT's LAST GENERAL PASS.
 *   - MM's engine works on the LIVE gSaveContext in its file-creation state,
 *     which exists only inside the creation event's snapshot bracket
 *     (OoT_RunPairedCreationEvent -> MM_Rando_GenerateAtCreation ->
 *     OnFileCreate), after GeneratePools and GrantStartingItems.
 *
 * So the fill runs from MM's OnFileCreate paired branch, in place of MM's own
 * fill and the forward crossing pass, under MM's attempt ladder; OoT's leftover
 * hosts are filled back at the OoT seam, after the bracket, by
 * OoT_ComboLogic_FinishGeneralPass. The Generate button's own flow and the game
 * thread's ownership of gSaveContext are both unchanged.
 *
 * ============================================================================
 * WHAT IT DECIDES (the four rules the coordinator leaves to its caller)
 * ============================================================================
 *
 *  1. THE BAG. Combo_Logic_ComposeBag over OoT's general-pass pool
 *     (OoT_ComboLogic_ExportPool source 0) and MM's GeneratePools pool, with
 *     RSBS_COMBO_COMPOSE_ADMIT_CONFINED_HOME: a CONFINED row has no other pass to
 *     fall to under one bag, so it enters as a HOME_ONLY row. Filler, renewables
 *     and traps never enter; each game's own pass places them on its own
 *     leftover hosts, which is how "a trap never crosses" (a caller convention,
 *     combo_logic.h) is kept.
 *     THE SHARED-QUANTITY TRIM (combo_logic.h; lane K13, PR #744) runs inside the
 *     composer: this caller publishes both games' FROZEN starting healths
 *     (OoT_ComboLogic_StartingHealth / MM_ComboLogic_StartingHealth, from the
 *     settings the identity froze) and a trim seed derived from the identity
 *     (Combo_SingleBag_TrimSeed), never KEEP_ALL. A TRIMMED row is not its item
 *     any more: it goes back to its ORIGIN game's own pass as ONE FILLER COPY
 *     (OoT: OoT_ComboLogic_NoteTrimmedRows, one GetJunkItem() each; MM: the
 *     RSBS_SINGLE_BAG_MM_ROW_TRIMMED mark, one RI_JUNK each), dealt after that
 *     game's traps. Handing it back as the item would put the dead heart pickups
 *     the trim removed straight back into the world through the per-game pass.
 *  2. WHICH ORIGINS MAY CROSS. The frozen DIRECTION must arm the origin
 *     (Combo_ComboDirectionArms), and the frozen ITEM-CLASS bitset for that origin
 *     must hold RSBS_ITEMCLASS_PROGRESSION: the one class either pinned pool ever
 *     populated, and the class every bag row is by construction. A row of an
 *     origin that may not cross is HOME_ONLY. Under RSBS_COMBO_DIR_OFF the world
 *     is still ONE fill with ONE proof; nothing crosses.
 *  3. THE SEED. A pure function of the frozen identity (master seed, OoT settings
 *     hash, MM profile digest, combo fingerprint) and the ladder attempt
 *     (Combo_SingleBag_SeedFor). No game RNG. The TRIM seed is the same identity
 *     under its own domain tag and WITHOUT the ladder attempt: which copies of a
 *     shared family survive is a fact of the world's identity, so a ladder retry
 *     re-draws the placements over the same bag.
 *  4. THE BUDGET. The per-attempt ROUND budget MM's ladder hands its fill (#582,
 *     counted in rounds since #950: Combo_GenBudget_RoundsPerAttempt) is checked
 *     before every round by the fill's observer; reaching it is
 *     RSBS_COMBO_LOGIC_ERR_ABORTED, which the ladder treats as a budget STOP and
 *     never as a rung (#581 §2a). The rounds a fill ran are charged to the
 *     ladder's total (Combo_GenBudget_ChargeRounds) whatever its status. No clock
 *     decides anything here: a seed spends the same rounds on every machine.
 */

#ifndef RSBS_COMMON_COMBO_SINGLE_BAG_H
#define RSBS_COMMON_COMBO_SINGLE_BAG_H

#include "combo_logic.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** `Combo_SingleBag_Run`'s `outMmInBag` values, one per MM pool row. */
#define RSBS_SINGLE_BAG_MM_ROW_OWN_PASS 0 /**< left for MM's own pass, as itself */
#define RSBS_SINGLE_BAG_MM_ROW_IN_BAG 1   /**< a bag row: the coordinator placed (or dropped) it */
#define RSBS_SINGLE_BAG_MM_ROW_TRIMMED 2  /**< trimmed: MM's own pass deals one junk copy instead */

/** What the last single-bag fill did. Diagnostics, not format. */
typedef struct {
    int status;           // RSBS_COMBO_LOGIC_*
    int ladderAttempt;    // 0-based MM ladder attempt this fill ran under
    uint32_t seed;        // the coordinator seed (Combo_SingleBag_SeedFor)
    uint8_t goal;         // the frozen GOAL
    uint8_t rung;         // the frozen logic rung
    uint32_t roundBudget; // the per-attempt round budget (#950); 0 = none
    uint32_t wallMs;      // this fill's wall time, bag build included (reporting only)
    int ootRows;          // OoT general-pass pool rows exported
    int mmRows;           // MM pool rows handed in
    ComboLogicComposeResult compose;
    uint32_t trimSeed;          // THE SHARED-QUANTITY TRIM's seed (Combo_SingleBag_TrimSeed)
    uint16_t startingHealthOoT; // the frozen starting healths the trim was handed (0x10 per heart)
    uint16_t startingHealthMM;
    int trimmedOoT; // OoT pool rows the trim removed: each one OoT filler copy
    int trimmedMM;  // ... and MM's
    int bagCount;
    int homeOnlyRows; // bag rows kept in their own game (direction / class / confinement)
    ComboLogicFillResult fill;
    int crossingsIntoMM;  // OoT-origin rows placed on MM hosts
    int crossingsIntoOoT; // MM-origin rows placed on OoT hosts
    int confinedRows;     // bag rows handed a confinement mask (THE HOST GROUPS, #1502): MM's local
                          // groups, and either game's songs under the shared song pool (#1542)
    // #1483: THE HOME-CAPACITY COUNTS, the words of a failed fill's refusal
    // (Combo_SingleBag_HomeShortGames). Counted only after a fill that ran and
    // failed, once it was rolled back; they change no status, rung or placement.
    int homeRequiredOoT;        // REQUIRED (not SURPLUS) HOME_ONLY bag rows of OoT origin: OoT's hosts only
    int homeRequiredMM;         // ... and of MM origin: MM's hosts only
    int hostsOoT;               // OoT's empty hosts after the roll-back (Combo_Logic_LeftoverHosts); -1 not counted
    int hostsMM;                // ... and MM's
    uint16_t triforcePiecesOoT; // the frozen hunt's pieces in OoT's own pool; 0 when the hunt is not armed
    uint16_t triforcePiecesMM;  // ... and in MM's
    // #1542: the fill request's exclusive groups (combo_logic.h ABI 11):
    // RSBS_COMBO_GROUP_SONG_LOCATIONS while the shared song pool is armed, else 0.
    uint32_t exclusiveGroups;
    // #1542: the group mask of a RSBS_COMBO_LOGIC_ERR_GROUP_CAPACITY refusal
    // (Combo_Logic_LastGroupShortfall), copied so the refusal's words do not depend
    // on a later fill; 0 otherwise.
    uint32_t shortGroupMask;
} ComboSingleBagReport;

/**
 * #1483: the games whose HOME_ONLY REQUIRED rows outnumber their own empty hosts in
 * @p r, as RSBS_COMBO_HALF_OOT / RSBS_COMBO_HALF_MM bits; 0 for a fill that
 * succeeded, was not counted, or fits. A HOME_ONLY row may land only on its own
 * game's hosts and a REQUIRED row is never dropped, so a game named here could not
 * be filled by any seed: the refusal's words say so instead of "try a new seed".
 * The fill's status and the ladder are unchanged; this only chooses the words.
 */
uint32_t Combo_SingleBag_HomeShortGames(const ComboSingleBagReport* r);

/**
 * #1483: THE HOME-CAPACITY COUNTS. Writes @p r's homeRequiredOoT/MM (each game's
 * REQUIRED, not SURPLUS, HOME_ONLY rows of @p bag, by origin: they may land on that
 * game's hosts only) and hostsOoT/MM (Combo_Logic_LeftoverHosts, -1 when a game has
 * no engine), and prints a stderr line with the counts and the remedy for each
 * game that is short (the Triforce Pieces clause only when @p r says that game
 * holds pieces). Combo_SingleBag_Run calls it for a fill that ran an attempt and
 * failed, AFTER Combo_Logic_ResetPlacements, and for the early home-capacity
 * refusal (Combo_SingleBag_FailureCountsHomeCapacity), so the leftover hosts are
 * all of each game's empty hosts. Pure reads (the bag, and `allEmptyHosts`, legal outside a
 * round): no draw, no placement, no status. A shared pair is never HOME_ONLY, so
 * it is never counted. Exported for the ROM-free lock (ComboLogicBagModel).
 */
void Combo_SingleBag_CountHomeCapacity(const ComboLogicBagItem* bag, int bagCount, ComboSingleBagReport* r);

/**
 * #1483: does Combo_SingleBag_Run's finish call Combo_SingleBag_CountHomeCapacity?
 * For a failed fill that ran an attempt (after its roll-back), and for the early
 * RSBS_COMBO_LOGIC_ERR_HOME_CAPACITY refusal, which runs none but leaves the tables
 * empty, so the refusal carries #1522's words. Not for a refusal before any attempt
 * otherwise: its tables may still hold an earlier fill's placements. Pure.
 * Exported for the ROM-free lock (ComboLogicBagModel).
 */
bool Combo_SingleBag_FailureCountsHomeCapacity(bool fillRan, int status, int attempts);

/** A creation-failure REASON (OoT_Creation_ReportFailureAtFileSelect's `reason`),
 *  never a fill status: the creation's own fill failed and
 *  Combo_SingleBag_HomeShortGames names a game whose checks cannot hold its
 *  home-only items (#1483). Far above every RSBS_COMBO_LOGIC_* value. */
#define RSBS_SINGLE_BAG_FAILURE_HOME_CAPACITY 1000

/** A creation-failure REASON, as above: the creation's own fill was refused because
 *  the shared song pool's songs outnumber the song checks they may use
 *  (Combo_SingleBag_SongCapacityShort, #1542). */
#define RSBS_SINGLE_BAG_FAILURE_SONG_CAPACITY 1001

/**
 * #1542: did @p r's fill refuse because the shared song pool holds more songs than
 * the song checks they may use (RSBS_COMBO_LOGIC_ERR_GROUP_CAPACITY on a combo-wide
 * group, before any attempt)? A fact of the settings, so the refusal's words name
 * it instead of "try a new seed". Pure.
 */
bool Combo_SingleBag_SongCapacityShort(const ComboSingleBagReport* r);

/**
 * THE FILL. Compose the bag from OoT's general-pass pool and `mmItems`, gate each
 * origin's crossings on the frozen direction and class bitset, and run the
 * coordinator under the frozen GOAL and rung.
 *
 * PRECONDITIONS (the caller's, per combo_logic.h's `beginQuery` contract): OoT's
 * world is at its general-pass point (OoT_ComboLogic_GeneralPassDeferred() != 0),
 * MM's live save is in its file-creation state with GeneratePools' check pool
 * handed to MM's engine (MM_ComboLogic_SetHostPool), and the pairing identity and
 * the combo record are frozen.
 *
 * @param mmItems     MM's pool, one row per copy, in GeneratePools' order
 * @param mmFlags     each row's RSBS_COMBO_POOL_* flags (MM_ComboLogic_MarkPoolRows)
 * @param mmConfine   optional (NULL: none), `mmCount` masks: each MM row's
 *                    confinement group mask in MM's namespace (THE HOST GROUPS,
 *                    combo_logic.h ABI 9; MM_ComboLogic_PoolRowConfineMasks), 0 for
 *                    a row that may go anywhere. A bag row taken from a confined MM
 *                    row is HOME_ONLY and carries the mask into the fill, unless the
 *                    composer made it a SHARED PAIR (a pair has no single home, so
 *                    it roams, the MM mirror of OoT's #1085 hold-back).
 * @param roundBudget the per-attempt budget in coordinator fill rounds (#950):
 *                    the fill stops before running round `roundBudget + 1`;
 *                    0 = none
 * @param outMmInBag  optional, `mmCount` bytes, one RSBS_SINGLE_BAG_MM_ROW_* per
 *                    MM row: IN_BAG where it entered the bag (the coordinator
 *                    placed or dropped it), TRIMMED where the shared-quantity trim
 *                    removed it (MM's own pass deals ONE JUNK COPY for it, never
 *                    the item), OWN_PASS where it is left for MM's own pass as
 *                    itself. Written only on success.
 * @return RSBS_COMBO_LOGIC_OK, or the refusal / failure status. ON ANY FAILURE
 *         both engines and both tables are rolled back to the state they held on
 *         entry (Combo_Logic_ResetPlacements), so a ladder retry starts clean.
 *         ON SUCCESS OoT's engine is told which of its pool rows the bag took and
 *         which the trim removed, so OoT_ComboLogic_FinishGeneralPass fills OoT's
 *         leftovers from the rest, with one junk copy per trimmed row.
 */
int Combo_SingleBag_Run(const uint16_t* mmItems, const uint16_t* mmFlags, const uint32_t* mmConfine, int mmCount,
                        int ladderAttempt, uint32_t roundBudget, uint8_t* outMmInBag, ComboSingleBagReport* out);

/** The most recent Combo_SingleBag_Run's report. Never NULL (zeroed before any run). */
const ComboSingleBagReport* Combo_SingleBag_LastReport(void);

/** The coordinator seed for ladder attempt `ladderAttempt` under the frozen identity. */
uint32_t Combo_SingleBag_SeedFor(int ladderAttempt);

/** THE SHARED-QUANTITY TRIM's seed (ComboLogicComposeRequest.trimSeed) under the
 *  frozen identity: its own domain tag, no ladder attempt (see rule 3 above). */
uint32_t Combo_SingleBag_TrimSeed(void);

/** THE SHARED PAIRS the bag composes for this world (ABI 7, #976): every family
 *  slot the FROZEN record arms whose two native copies are both registered, as
 *  (OoT id, MM id), the first family word's then the second's (#1169 XW10).
 *  Exactly what Combo_SingleBag_Run hands the composer; empty with every rule off.
 *  Returns the count, or -1 (loud, nothing written) when the world builds more
 *  pairs than @p cap: size every buffer RSBS_XFAMILY_SLOT_COUNT (one per family
 *  slot, foreign_items.h) and never truncate. 0 for a NULL @p out or @p cap <= 0. */
int Combo_SingleBag_SharedPairs(ComboLogicSharedPair* out, int cap);

/** #1552, THE STARTED SHARED FAMILIES: the far halves Combo_SingleBag_Run hands
 *  Combo_Logic_SetStartCredits. One {GAME_MM, MM member} per family slot of either
 *  word the FROZEN record arms whose two members are registered and whose OoT member
 *  OoT's starting inventory for this generation holds, the first word's slots then
 *  the second's. NON-INSTALLING: it writes no coordinator state and needs no OoT
 *  generation in flight (only the frozen record, the registry and the start probe).
 *  With @p out NULL or @p cap <= 0 it returns the count only; otherwise the count
 *  written, or -1 (loud, nothing written) when more credits are buildable than
 *  @p cap holds. Size buffers RSBS_COMBO_LOGIC_START_CREDIT_CAP. #1702 C8: and,
 *  after the family slots, the shared Bombchu Bag's MM stand-in
 *  ({GAME_MM, Combo_SharedCreditStandIn(GAME_MM, RSBS_SHARED_RES_BOMBCHU_BAG_TIER)},
 *  nonzero only under the frozen 0x80) when OoT starts with its Bombchu Bag. */
int Combo_SingleBag_StartedSharedCredits(SharedItem* out, int cap);

/**
 * TEST ONLY (#1552). Replace the OoT starting-inventory probe the started shared
 * families read (Combo_SingleBag_StartedSharedCredits and the compose's
 * `sharedPairStarted`). NULL (the default, and the only value production ever has)
 * reads OoT_ComboLogic_StartingInventoryHas. A test that sets it restores NULL on
 * every exit.
 */
typedef int (*ComboSingleBagOoTStartProbe)(uint16_t ootId);
void Combo_SingleBag_TestSetOoTStartProbe(ComboSingleBagOoTStartProbe probe);

/** The pair-level FOOLISH analysis's seed (epic #575 H4: OoTMM's probabilistic
 *  zig-zag, `analysis-foolish.ts`) under the frozen identity: its own domain tag,
 *  no ladder attempt, so the analysis can never alias the fill's or the trim's
 *  stream. Nothing in production draws from it yet: H4 only MEASURES the
 *  analysis (combo-single-bag's RSBS_CSB_FOOLISH mode). */
uint32_t Combo_SingleBag_FoolishSeed(void);

/**
 * TEST ONLY (epic #575 H4's measurement). A probe Combo_SingleBag_Run calls right
 * after Combo_Logic_RunFill SUCCEEDS, with both engines live and the coordinator's
 * tables holding the proven world, and before either game's own pass. NULL (the
 * default, and the only value production ever has) calls nothing. The probe may
 * run rounds (Combo_Logic_RunRound leaves the tables and both engines as it found
 * them) and must not place, reset or fill.
 */
typedef void (*ComboSingleBagPostFillProbe)(void* ctx);
void Combo_SingleBag_TestSetPostFillProbe(ComboSingleBagPostFillProbe probe, void* ctx);

/**
 * COMMIT: the world is decided, so drop every record of HOW it was decided without
 * undoing it: the coordinator's tables (Combo_Logic_HydrateTables with no rows,
 * which calls no engine) and both engines' own placement records. Those records
 * exist to ROLL BACK, and a later fill's reset would otherwise roll this finished
 * world back: OoT would write RG_NONE into its hosts, MM would write the priors
 * into whatever save is live by then. Call AFTER the crossing store has captured
 * the crossings. Idempotent.
 */
void Combo_SingleBag_Forget(void);

/**
 * Is `status` (a Combo_SingleBag_Run return under the frozen `rung`) a
 * DETERMINISTIC WORLD DEAD END, the only kind of failure the attempt ladder may
 * climb a rung on (PR #743 review)?
 * True for RSBS_COMBO_LOGIC_ERR_GOAL_UNPROVABLE, and for _NO_CANDIDATE under a
 * PROVING rung: facts about the world this attempt's seed drew, which another seed
 * can change. False for OK, for ERR_ABORTED (a budget stop, never a rung, #581
 * section 2a), for every refusal and engine defect (BAD_REQUEST, NO_ENGINE,
 * UNSUPPORTED_GOAL, NON_MONOTONE, NO_FIXPOINT, CAPACITY, ENGINE_REFUSED), and:
 *   - _NO_CANDIDATE under RSBS_COMBO_RUNG_NONE: that rung draws from every empty
 *     host in one attempt, so running out is a CAPACITY fact about both pools;
 *   - _LOCATIONS_UNREACHABLE: the All Locations pre-flight (ABI 8) found locations
 *     the settings make unreachable, fixed at Generate;
 *   - _GOAL_UNREACHABLE: that pre-flight reached every location but not the GOAL,
 *     with every required item assumed, so no seed can finish it either;
 *   - _NO_START_HOST: no check of either game is reached before an item is held, and
 *     the ladder never makes Ocarina of Time's half again;
 *   - _NOT_ALL_REACHED: after that pre-flight held, only an engine fault misses a
 *     location in the final round.
 * None of those depends on what the ladder re-seeds, so a rung only repeats it and then
 * misreports the failure as an exhausted ladder.
 */
bool Combo_SingleBag_StatusIsWorldDeadEnd(int status, uint8_t rung);

/** Forget the last Combo_SingleBag_Run's report (zero it), so a caller that reads
 *  it after a generation can tell "this generation's fill said X" from a previous
 *  generation's leftover. Generate's completion calls it before MM's half runs. */
void Combo_SingleBag_ClearLastReport(void);

/** TEST ONLY (#1483): make @p r the last report (NULL zeroes it, as
 *  Combo_SingleBag_ClearLastReport does), so a ROM-free row can draw a refusal whose
 *  words come from it (OoT_Creation_ReportFailureAtFileSelect's home-capacity line).
 *  Production never calls it. */
void Combo_SingleBag_TestSetLastReport(const ComboSingleBagReport* r);

// ----------------------------------------------------------------------------
// The two ports' halves (implemented in each game's engine TU; declared here so
// src/common names no game header, ADR 0002).
// ----------------------------------------------------------------------------

/** OoT (ComboLogicEngineOoT.cpp): its pool rows; see the definition. */
int OoT_ComboLogic_ExportPool(int source, uint16_t* outItems, uint16_t* outHosts, uint16_t* outFlags, int cap);
/** OoT: the confinement bits its frozen settings arm. */
uint32_t OoT_ComboLogic_ConfinementArmed(void);
/** #1169 XW15 / #1561 / #1587, THE FIXED SHARED SONG's hosts: the check of each game
 *  that holds shared song @p id (that game's own id) as its FIXED content under
 *  Shuffle Songs Off (Combo_SharedWarpSongFixedAtHome), or -1. OoT
 *  (ComboLogicEngineOoT.cpp): the Sheik check of one of its six warp songs, Royal
 *  Family's Tomb / Saria at Sacred Forest Meadow for the Sun's Song / Saria's Song
 *  (MM has no default check for either, so MM answers -1), or Malon / Windmill /
 *  Ocarina of Time for Epona's Song / Song of Storms / Song of Time. MM
 *  (ComboLogicEngineSingleExe.cpp): the Southern Swamp check of its Song of Soaring,
 *  or Romani Ranch / Beneath the Graveyard / Clock Tower Roof for Epona's Song /
 *  Song of Storms / Song of Time. Combo_SingleBag_Run turns each answer into a fixed
 *  credit (Combo_Logic_SetFixedCredits). */
int OoT_ComboLogic_FixedSharedSongHost(uint16_t rg);
int MM_ComboLogic_FixedSharedSongHost(uint16_t ri);
/** #1552, OoT (ComboLogicEngineOoT.cpp): nonzero when OoT's starting inventory for
 *  this generation (3drando's StartingInventory, regenerated by every Fill attempt
 *  and applied to OoT's own logic) holds item @p rg. 0 with no seed context. */
int OoT_ComboLogic_StartingInventoryHas(uint16_t rg);
/** #1702 C8, OoT (ComboLogicEngineOoT.cpp): OoT's Bombchu Bag item id
 *  (RG_PROGRESSIVE_BOMBCHU_BAG), the id the shared Bombchu Bag's start credit
 *  probes OoT's starting inventory for. A constant. */
uint16_t OoT_ComboLogic_ChuBagItemId(void);
/** OoT (#1542): each pool row's confinement mask, @p count rows of @p items (OoT
 *  item ids, the export's order) into @p out: RSBS_COMBO_GROUP_SONG_LOCATIONS for
 *  a song while the shared song pool is armed (OoT_ComboLogic_SongPoolUnion),
 *  else 0. Returns how many rows got a nonzero mask. */
int OoT_ComboLogic_PoolRowConfineMasks(const uint16_t* items, int count, uint32_t* out);
/** OoT: nonzero while OoT's world waits at its general-pass point for this fill. */
int OoT_ComboLogic_GeneralPassDeferred(void);
/** OoT: the export rows (source 0, export order) the bag took. */
void OoT_ComboLogic_NoteBagRows(const int* exportRows, int count);
/** OoT: the export rows (source 0, export order) THE SHARED-QUANTITY TRIM removed;
 *  OoT's remainder places one junk copy for each instead of the item. */
void OoT_ComboLogic_NoteTrimmedRows(const int* exportRows, int count);
/** Each game's FROZEN starting health in health units (0x10 per heart), for the
 *  trim's health budget (lane K13's exports; 0 = not published). */
uint16_t OoT_ComboLogic_StartingHealth(void);
uint16_t MM_ComboLogic_StartingHealth(void);
/** #1702 C4: the compose guard's two tops (Combo_KeepWalletTierFor): OoT's top
 *  wallet tier (3 under its Include Tycoon Wallet, else 2), and 1 when MM's frozen
 *  profile pools its own Tycoon's Wallet (RO_SHUFFLE_TYCOON_WALLET, never under
 *  Vanilla logic; MM's top is then 3). Both read the resolved options, as the
 *  starting health does. */
uint8_t OoT_ComboLogic_WalletTopTier(void);
int MM_ComboLogic_IncludesTycoonWallet(void);
/** #1932: 1 when Ocarina of Time's infinite wallet is in play in this generation
 *  (Infinite Upgrades Progressive, or Condensed Progressive with OoT's Plentiful
 *  pool: the only settings that pool an OoT wallet copy beyond its tier steps),
 *  else 0; 0 with no seed context. The compose guard's third input. */
int OoT_ComboLogic_WalletInfiniteForm(void);
/** OoT: drop the engine's placement record without restoring (see Forget). */
void OoT_ComboLogic_ForgetPlacements(void);
/** MM (ComboLogicEngineSingleExe.cpp): the same for MM's engine, and its host pool. */
void MM_ComboLogic_ForgetPlacements(void);

#ifdef __cplusplus
}
#endif

#endif // RSBS_COMMON_COMBO_SINGLE_BAG_H
