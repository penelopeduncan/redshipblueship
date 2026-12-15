/**
 * @file shared_resources.h
 * @brief Shared cross-game RESOURCES — one quantity spanning both games (#525).
 *
 * A shared resource is NOT a shared item. `shared_items.h` carries a one-way,
 * single-use crossing: an item found in one game is awarded once in the other
 * and the entry is retired. A shared RESOURCE is one continuous quantity that
 * both games read and write for the whole run — capacity AND current value
 * together. Copying OoTMM's user-facing behavior:
 *
 *   "Receiving a heart piece, heart container or double defense affects the
 *    maximum health/defence of both games."
 *   "Current health is tracked as if OoT and MM were one game with a single
 *    health bar."
 *
 * v1 shares rupees and hearts; the #525 optional tier added magic — meter
 * level and current magic, "current magic is tracked as if OoT and MM were one
 * game with a single magic meter" — then ammo: the quiver, bomb-bag, stick
 * and nut capacity TIERS plus the arrow, bomb, bombchu, stick and nut COUNTS —
 * then the hookshot — and, behind a per-world setting, the ocarina (#668).
 * That is what justified the matching pool shrink in the (since retired,
 * ADR 0010 increment 3) `kForeignPoolMMV1` (#525), and what the O8
 * classification owner now decides once: with one wallet, one health bar, one magic meter, one quiver and one
 * hookshot spanning both games, MM's wallet/heart/double-defense/magic/ammo/
 * hookshot rows are no longer separate items to cross — they ARE the shared
 * resource, so shipping them as foreign placements too would hand the player a
 * second copy of a quantity they already have.
 *
 * THE HOOKSHOT IS WHY "RESOURCE" IS ABOUT REPRESENTATION, NOT VOCABULARY.
 * OoTMM calls it an item ("combines the Hookshots into two progressive items
 * for both games") and #525 filed it as one, but both games store it in a
 * single inventory byte, which is a monotonic tier: 0 none, 1 hookshot, 2
 * longshot. Modelled that way it needs no new machinery and cannot loop.
 * Modelled as a shared ITEM it would need a give-time producer in each game,
 * and each redemption calls the far game's give — an unbounded ping-pong that
 * `shared_items.h`'s content de-dup does NOT stop, because de-dup deliberately
 * skips entries that are already redeemed and redemption is the step closing
 * the cycle. (MM's OnItemGive is also a no-op stub, so that half would have
 * been dead on arrival — the #512/#517 class.) Harvest-at-suspend /
 * apply-at-arrival has no edge back to the producer at all.
 *
 * THE OCARINA (#668) IS THAT ARGUMENT RUN A SECOND TIME, with one addition.
 * OoT keeps the Fairy Ocarina and the Ocarina of Time in a single inventory
 * byte and MM keeps its one Ocarina of Time in a single inventory byte, so the
 * "one instrument across both games" the operator asked for is a monotonic tier
 * — 0 none, 1 an ocarina, 2 OoT's Ocarina of Time — with OoT's ceiling at 2 and
 * MM's at 1, exactly the hookshot's 2-vs-1. THE ADDITION: it is the only kind
 * that is not unconditional. It is ARMED PER WORLD by a combo-level setting
 * frozen at file creation; see Combo_SharedResourceKindArmed below for where
 * that gate lives and why it lives in exactly one place.
 *
 * A CAPACITY TIER CARRIES THE ITEM WITH IT, copying OoTMM ("a Shared Bow
 * grants the ability to use the Hero's Bow in MM and the Fairy Bow in OoT").
 * Each game's apply authors its own inventory slot when a tier rises from
 * zero, because the two games disagree about who does that: MM's own tier
 * gives set INV_CONTENT (it treats quiver tier 1 AS owning the bow), while
 * OoT's tier-2/3 gives assume tier 1 already granted the item. That is also
 * why the bow rows left both pools — a bow crossing would mutate the shared
 * quiver tier, which criterion 6 forbids.
 *
 * ---------------------------------------------------------------------------
 * THE TWO MERGE DISCIPLINES
 * ---------------------------------------------------------------------------
 * Picking the wrong one is a correctness bug, not a style choice.
 *
 *   MONOTONIC — wallet tier, health quarters, double defense, magic level, the
 *   four ammo capacity tiers, and the hookshot tier. A capacity that only ever
 *   grows. Harvest is
 *   `shared = max(shared, live)`, apply is `live = max(live, shared)`.
 *   Idempotent in both directions; decay is impossible by construction, so no
 *   bookkeeping is needed.
 *
 *   CONSUMABLE — rupee count, current health, current magic, and the five ammo
 *   counts. A quantity the player spends. Harvest takes a DELTA against a
 *   watermark recorded at apply time, never a raw copy.
 *
 * THE WATERMARK IS MANDATORY. The pool can hold more than the arriving game's
 * live wallet: the two games' tables agree ({99, 200, 500, 999}; MM's tier 3,
 * OoT's Tycoon's Wallet, holds 999 since #1283), but a live tier can lag the
 * pool's, and magic and ammo caps differ outright. Under a naive
 * `shared = live` harvest, arriving with 800 shared rupees in a 500 wallet
 * clamps the live count to 500, and the next suspend harvests that 500
 * straight back over the 800 — the player silently loses 300 rupees on EVERY
 * round trip. With the watermark, apply records what it actually materialized
 * (500) and harvest contributes only what changed since (0), so the 300 that
 * never fit stays in the pool and comes back intact in the other game.
 *
 * The watermark is RAM-only and per (kind, game): it describes how much of the
 * shared pool is currently materialized in the LIVE save, which is a property
 * of this process's session, not of the saved world.
 *
 * ---------------------------------------------------------------------------
 * THE FIRST-HARVEST SEED, and why it is not an edge case
 * ---------------------------------------------------------------------------
 * Because the watermark is RAM-only, a game that has never been APPLIED to in
 * this process has no watermark — and harvesting a delta against a default of
 * zero would dump its entire live balance into the pool. Whether that is right
 * depends on a distinction the slot array already records:
 *
 *   - Slot EMPTY (kind == RSBS_SHARED_RES_NONE): nothing has ever been shared.
 *     A cold boot that earned 200 rupees genuinely has 200 to contribute, so
 *     seed the watermark at 0 and let the whole balance enter the pool.
 *   - Slot OCCUPIED: the pool was restored from a `.redsave`, which is only
 *     ever written AFTER a harvest — so the live balance is money the pool has
 *     already counted. Seed the watermark at the live value; the delta is zero
 *     and the balance is not double-counted.
 *
 * Without that split, loading a `.redsave` and switching games doubles the
 * player's rupees. The discriminator costs nothing because occupancy is already
 * the kind tag (see ComboSharedResource — a bare `uint16_t` could not express
 * it, since 0 rupees is a legal value).
 *
 * ---------------------------------------------------------------------------
 * DIRECTION: HARVEST WRITES, APPLY READS
 * ---------------------------------------------------------------------------
 * Only harvest writes `gComboCtx.sharedResources`; apply only reads it (plus
 * the RAM watermark). Keep it that way — it is what makes the wiring auditable:
 * every pool mutation is at a suspend or a pre-save point, never mid-scene. An
 * arriving game holding MORE than the pool is not lost, it is picked up by that
 * game's own next harvest. The ONE exception is CREDIT AT PICKUP (#1061, below):
 * a counted pack found in the other game is added mid-scene, bracketed by a
 * harvest before it and an apply after it, so the watermark stays exact — and
 * its monotonic twin, STEP AT PICKUP (#1120, below): a capacity tier found in
 * the other game is stepped mid-scene, bracketed the same way.
 *
 * WIRING (both games, see each GameExports_SingleExe.cpp):
 *   - Harvest at `Game_Suspend`, beside `Combo_CommitStagedSharedItems()`, and
 *     before every `.redsave` write. Game_Suspend is the only point on BOTH the
 *     entrance and the F10 hot-swap path while the live `gSaveContext` still
 *     belongs to the departing game.
 *   - Every harvest shim opens with `Combo_SaveIsLiveFile()` and returns early
 *     when it is false. See that function for why the gate is mandatory rather
 *     than defensive: without it, F10 on the title screen harvests the ATTRACT
 *     DEMO's save.
 *   - Apply at each game's presence-gated startup-entrance point in `z_play.c`,
 *     beside the shared-item consumer — the first point after the boot chain's
 *     last `gSaveContext` wipe. NOT `Game_Resume`: both restores are
 *     re-authored afterwards by `Opening_Init` / `MM_Sram_InitNewSave`.
 *
 * THREADING: game thread only, exactly like shared_items.h.
 */

#ifndef RSBS_COMMON_SHARED_RESOURCES_H
#define RSBS_COMMON_SHARED_RESOURCES_H

#include "context.h" // ComboSharedResource, gComboCtx, GameId, RSBS_SHARED_RES_*

#ifdef __cplusplus
extern "C" {
#endif

/**
 * One past the highest defined RSBS_SHARED_RES_* kind. Sizes the RAM watermark
 * table, which is indexed by KIND (stable) rather than by slot (slots are found
 * by scan and a future compaction could move them).
 */
#define RSBS_SHARED_RES_KIND_COUNT 23u

/* Every kind one world can arm at once must have a slot in the blocks: the real
 * kinds less the retired ocarina tier, which is never armed (#879). #970's
 * bottles took the twentieth of the first two blocks' twenty slots; #1702 C7's
 * Bombchu Bag tier is the twenty-first and came with the appended third block
 * (context.h), so today that is twenty-one of twenty-eight. A kind that outgrows
 * all three fails here and needs a fourth block, rather than silently finding no
 * slot at its first harvest. */
RSBS_CTX_STATIC_ASSERT(RSBS_SHARED_RES_KIND_COUNT - 2u <= RSBS_SHARED_RESOURCE_TOTAL_CAP,
                       "more shared-resource kinds can be armed at once than the three blocks have slots");

/**
 * Is `kind` ARMED for this world?
 *
 * Seventeen of the twenty-two kinds are unconditional: #525 decided that both
 * games share one wallet, one health bar, one magic meter, one set of ammo and
 * one hookshot, and no save can turn that off. RSBS_SHARED_RES_OCARINA_TIER
 * (#668) was the first that a PLAYER chose, through a tier-4 key frozen into
 * ComboSettingsRecord.comboFlags; #879 retired that rule, and the kind is
 * NEVER armed now, whatever an older record's bit says.
 * RSBS_SHARED_RES_TRIFORCE_PIECES (ADR 0010 O10) is armed only while the
 * FROZEN combo goal is triforce-hunt with a valid frozen triforce record
 * (Combo_TriforceHuntArmed, triforce_hunt.h). RSBS_SHARED_RES_KOKIRI_SWORD
 * (#886) is armed only by the FROZEN record's RSBS_COMBO_FLAG_SHARED_KOKIRI_SWORD
 * bit, the player's Cross-Game Rules choice (Combo_ComboSharedKokiriSword).
 * RSBS_SHARED_RES_BOTTLE_COUNT (#970) is armed only by the FROZEN item rules'
 * RSBS_XITEM_SHARED_BOTTLES bit (Combo_ComboCrossItemRule).
 * RSBS_SHARED_RES_BOMBCHU_BAG_TIER (#1702 C7) is armed only by
 * Combo_SharedBombchuBagTierArmed (below): the FROZEN comboFlags
 * RSBS_COMBO_FLAG_SHARED_BOMBCHU_BAG bit, which only the creation writer sets
 * (Combo_ComboBombchuBagSharedFlagFor, #1702 C8).
 *
 * THE GATE LIVES HERE, ONCE, AND BOTH ENTRY POINTS CONSULT IT. A gate written
 * into the four per-game call sites instead would be four chances to gate one
 * direction and not the other, and harvest and apply are NOT inverses — apply
 * ASSIGNS for a consumable — so a one-sided gate leaks or corrupts rather than
 * merely under-sharing. Exposed rather than static so the lock can drive the
 * predicate directly.
 *
 * Reads the FROZEN record (through Combo_TriforceHuntArmed and
 * Combo_ComboSharedKokiriSword): after creation
 * the rules are identity, and a session that resolved differently is refused
 * at the arrival gate, never honoured here.
 */
bool Combo_SharedResourceKindArmed(uint8_t kind);

/**
 * Whether Majora's Mask's Song of Time keeps the count of @p countKind
 * (#1702 C6). A count the world shares (its kind armed) is kept, as the shared
 * counts always were; a count each game keeps for itself (Shared Bomb Bags or
 * Shared Bombchu off) is MM's own and is wiped as vanilla and OoTMM wipe it
 * (OoTMM packages/generator/src/mm/save.c:70-84), unless the world's frozen
 * Keep Items on Cycle Reset (@p keepItemsReset, #1175) keeps it.
 */
bool Combo_SharedResourceCycleKeepsCount(uint8_t countKind, bool keepItemsReset);

/**
 * Canonical heart quantity ceiling, in health units (0x10 per heart, 4 per
 * quarter — so a heart PIECE is worth 4 and `RSBS_SHARED_RES_HEALTH_QUARTERS`
 * is `healthCapacity + pieces * 4`). 320 == 20 hearts.
 *
 * Clamping here is required, not defensive: NEITHER game's give path clamps
 * health capacity, and a quantity accumulated across two pools of heart pieces
 * and containers can exceed 20 hearts easily. The life meter past 20 hearts is
 * untested in both ports.
 */
#define RSBS_SHARED_RES_MAX_HEALTH_QUARTERS 320u

/**
 * Build the canonical heart quantity from a game's two fields, clamped to
 * RSBS_SHARED_RES_MAX_HEALTH_QUARTERS.
 *
 * `capacity` is the game's healthCapacity (0x10 per heart); `pieces` is the
 * un-converted heart-piece count from the TOP NIBBLE of questItems — which is
 * where BOTH games keep it (OoT writes `1 << (QUEST_HEART_PIECE + 4)`, MM's
 * QUEST_HEART_PIECE_COUNT is 0x1C), and that agreement is what makes one shared
 * quantity possible at all.
 *
 * Why one number instead of two shared fields: the games CONVERT at different
 * times. MM turns 4 pieces into a container immediately inside Item_GiveImpl;
 * OoT defers to textbox close, with a third site in rando. So OoT can sit at
 * `pieces == 4` with capacity not yet bumped — a state MM never produces, and an
 * F10 swap can land on exactly that frame. Folded into a single quantity the
 * divergence dissolves: the threshold becomes arithmetic instead of a state
 * machine, and neither game can hand the other a combination it cannot express.
 */
uint16_t Combo_MakeHealthQuarters(uint16_t capacity, uint16_t pieces);

/**
 * Split the canonical quantity back into a game's two fields — the exact
 * inverse of Combo_MakeHealthQuarters for any input it can produce.
 *
 * Lives here rather than in each game's shim so the arithmetic has ONE
 * definition; two copies of a normalize/denormalize pair is how the halves
 * drift. Either out-pointer may be NULL.
 */
void Combo_SplitHealthQuarters(uint16_t quarters, uint16_t* outCapacity, uint16_t* outPieces);

/**
 * `gSaveContext.gameMode` values. BOTH ports spell this field and these
 * enumerators identically (games/oot/include/z64save.h, games/mm/include/-
 * z64save.h) and agree on 0..3; MM alone adds 4. Restated here as macros
 * because this TU deliberately includes no game headers — each shim
 * static_asserts its own enum against these, so a renumber upstream is a build
 * error rather than a silently inverted gate.
 */
#define RSBS_GAMEMODE_NORMAL 0
#define RSBS_GAMEMODE_TITLE_SCREEN 1
#define RSBS_GAMEMODE_FILE_SELECT 2
#define RSBS_GAMEMODE_END_CREDITS 3
#define RSBS_GAMEMODE_OWL_SAVE 4 // MM only

/**
 * Is the live `gSaveContext` a REAL LOADED FILE being played — as opposed to the
 * synthetic save a menu leaves resident?
 *
 * THIS GATE IS MANDATORY, AND IT IS NOT DEFENSIVE. While OoT sits on the title
 * screen, `gSaveContext` holds the ATTRACT DEMO's save: `Opening_SetupTitle-
 * Screen` (z_opening.c) calls `OoT_Sram_InitDebugSave`, and `SaveManager::-
 * InitFileDebug` authors 14 hearts, single magic, 150 rupees and
 * `inventory.upgrades == 0x125249` — which decodes to TIER 1 of all eight
 * upgrade slots (quiver, bomb bag, wallet, sticks, nuts and the rest), against a
 * new file's zeroes. `Combo_CheckHotSwap` is polled from graph.c EVERY FRAME
 * with no gameplay gate, so F10 on the title screen runs a full harvest against
 * that save. Every MONOTONIC kind it touches then sits in the pool permanently —
 * max-merge cannot decay by construction — and since A CAPACITY TIER CARRIES ITS
 * ITEM WITH IT (see above), the next arrival in either game materializes a bow, a
 * bomb bag and an upgraded wallet the player never earned. OoT's file-select
 * screen and MM's own title screen (`TitleSetup_SetupTitleScreen` ->
 * `MM_Sram_InitNewSave`) are the same class.
 *
 * WHY `gameMode` IS THE WHOLE TEST. It is the one field both games set to
 * GAMEMODE_NORMAL at the cross-game arrival itself — in z_play.c, inside the
 * same block that calls each game's apply — and to TITLE_SCREEN / FILE_SELECT on
 * every menu path. So no frame can observe a menu's save under a NORMAL mode.
 * It is also exactly what SoH's own `GameInteractor::IsSaveLoaded` leans on, for
 * this precise reason ("prevents debug saves from reporting true on title
 * screen"). MM additionally accepts GAMEMODE_OWL_SAVE — a real file mid-save,
 * reached from gameplay, and the mode one of MM's two `.redsave` capture points
 * fires in. END_CREDITS is excluded in both: the save is real but the session is
 * terminal, so there is nothing downstream for a harvest to serve.
 *
 * WHY `fileNum` IS DELIBERATELY NOT PART OF THIS. Two independent reasons, and
 * the second is the surprising one:
 *
 *   1. 0xFF IS OVERLOADED. It is OoT's title/map-select "no file" marker AND
 *      this project's mandatory cross-game sentinel, which MM's `fileNum` is
 *      PINNED to for the entire life of a legitimate cross-game session (see
 *      `Sram_FileNumHasFlashSlot` and the 0xFF gates in z_sram_NES.c). On the MM
 *      side it therefore carries no information at all, and rejecting it would
 *      suppress the whole feature in the direction it was written for.
 *
 *   2. AN OOT-ONLY fileNum RULE IS ACTIVELY WORSE THAN NONE. Gating OoT's
 *      harvest on a real slot while MM's harvest (which cannot be so gated) and
 *      BOTH applies stay live makes the flow one-way — and apply is not
 *      symmetric with harvest: for a CONSUMABLE it ASSIGNS
 *      (`*liveValue = applied`), so it can lower a live value. A slot-less OoT
 *      session would stop contributing while still receiving, and MM's harvest
 *      would walk OoT's 14-heart debug save down to MM's 3-heart bootstrap. That
 *      is a new corruption introduced by the guard, in the exact session
 *      `IntGameplayRoundtrip` runs in. Keeping the predicate symmetric across
 *      the two games is what keeps harvest and apply paired.
 *
 * KNOWN RESIDUAL, accepted deliberately: OoT's map-select debug save (fileNum
 * 0xFF) and Boss Rush (0xFE) do reach gameplay under GAMEMODE_NORMAL carrying
 * synthetic inventories nobody earned, and this predicate admits both. They are
 * admitted SYMMETRICALLY — both games harvest and both apply, which is the
 * pre-existing
 * behavior and cannot corrupt either live save — and neither can persist a pool
 * on its own, because OoT's `.redsave` hooks reject any fileNum outside 0..2 and
 * MM's capture needs an active slot only those hooks establish. Closing them
 * needs the APPLY gated on the same predicate, which is a separate change.
 *
 * A suppressed harvest must be a clean no-op on BOTH stores: an early return
 * taken BEFORE any `Combo_HarvestSharedResource` call, so neither the pool nor
 * the RAM watermark table is touched. That is what keeps the first-harvest seed
 * above intact — a skipped harvest leaves "has this game been applied to in this
 * process" exactly as it was, so the next real harvest applies the
 * empty/occupied rule to an unchanged world.
 *
 * @param game     the game whose gSaveContext this is
 * @param gameMode `gSaveContext.gameMode` (RSBS_GAMEMODE_*)
 */
bool Combo_SaveIsLiveFile(GameId game, int32_t gameMode);

/**
 * HARVEST. Fold `liveValue` — the departing game's live value for `kind` — into
 * the shared pool, using that kind's merge discipline. Creates the slot on
 * first use.
 *
 * The caller is responsible for handing over a SETTLED value. For rupees that
 * means folding `rupeeAccumulator` into the count and zeroing it first: both
 * games write the accumulator rather than the count and drain it one per frame,
 * so a pending accumulator would otherwise be harvested as nothing here and
 * then drain into the same game later — under-count now, double-count later.
 *
 * Idempotent for both disciplines: a second call with an unchanged `liveValue`
 * is a no-op (monotonic re-maxes to the same number; consumable computes a zero
 * delta because the first call advanced the watermark).
 *
 * No-op if `game` is not a real game or `kind` is not a real resource. If both
 * slot blocks are full of other resources the harvest is dropped — they are
 * sized with headroom for the whole class (twenty slots against today's
 * seventeen kinds), so this cannot happen without three more being added.
 */
void Combo_HarvestSharedResource(GameId game, uint8_t kind, uint16_t liveValue);

/**
 * APPLY. Reconcile the arriving game's live value against the shared pool.
 *
 * @param game       the arriving game (owns the watermark that results)
 * @param kind       RSBS_SHARED_RES_*
 * @param cap        the ARRIVING GAME'S OWN ceiling for this resource — its
 *                   wallet capacity, its health capacity, 1 for a flag. The
 *                   games' ceilings genuinely differ (MM's tier-3 wallet is
 *                   500, OoT's is 999); the pool holds the true total and this
 *                   is what the arriving game can actually display.
 * @param liveValue  in/out: the game's live value, overwritten on success
 *
 * @return true if a shared value existed and `*liveValue` was written; false if
 *         the resource has never been shared, in which case `*liveValue` is
 *         untouched and no watermark is recorded — the game's existing balance
 *         then joins the pool at its next harvest, exactly as a cold boot's
 *         would.
 *
 * MONOTONIC raises `*liveValue` to `min(shared, cap)` and never lowers it.
 * CONSUMABLE sets `*liveValue` to `min(shared, cap)` and records exactly that
 * as the watermark — the excess stays in the pool rather than being lost.
 */
bool Combo_ApplySharedResource(GameId game, uint8_t kind, uint16_t cap, uint16_t* liveValue);

/*
 * ---------------------------------------------------------------------------
 * CREDIT AT PICKUP (#1061), the one pool write outside a harvest
 * ---------------------------------------------------------------------------
 * A pack of a COUNTED kind found in the other game does not cross: it is
 * credited to the pool where it is found. A crossing waits for the next arrival
 * in its home game and then runs that game's own give, and MM's give caps
 * bombchus at MM's BOMB BAG capacity (0 with no bag, z_parameter.c), so a
 * crossed MM bombchu pack was lost whenever the pool already filled MM's bag,
 * and wholly lost with no bag. The pool is the one count both games share; the
 * pack belongs in it the moment it is found, and each game then holds what fits
 * (OoTMM's SHARED_BOMBCHU: one quantity, a pack from either game adds to it).
 *
 * THE FINDING GAME RUNS THREE STEPS, in this order, through its own shim
 * (OoT_/MM_CreditSharedPickup, each game's GameExports_SingleExe.cpp):
 *   1. HARVEST its own live count for the kind, so everything spent since the
 *      last apply leaves the pool first. Apply ASSIGNS a consumable, so a credit
 *      re-applied without this harvest would refund every unit spent since the
 *      arrival.
 *   2. CREDIT the pack's units (Combo_CreditSharedResource).
 *   3. RE-APPLY the kind in place: the live count becomes min(pool, cap) and
 *      the watermark records exactly that, as at an arrival.
 * Behind the shim's live-file gate, like the harvest. A shim that answers 0
 * (not a counted pack, not a live file) leaves the pickup to the crossing, the
 * behaviour before #1061.
 *
 * WHO KNOWS THE AMOUNT. The item's own game, through the item class owner
 * (shared_items.h): `sharedKind` names the kind and `sharedUnits` the pack size
 * in that kind's units (one bombchu), so the finding game never names the other
 * game's ids (ADR 0002). A crossing already recorded in an older save gets the
 * same credit when its home game redeems it (OoT_/MM_AwardSharedItem).
 *
 * Only RSBS_SHARED_RES_BOMBCHU_COUNT is credited at pickup: it is the one
 * counted kind whose packs the bag classes PROGRESSION, so the only one that
 * crosses. Another counted kind joins only with its pack sizes published.
 */

/** Is @p kind one a pickup credits to the pool instead of crossing? (#1061) */
bool Combo_SharedResourceCreditsAtPickup(uint8_t kind);

/**
 * The credit a pickup of @p item makes in place of a crossing: true, with the
 * kind and the copy's units, when @p item feeds a kind credited at pickup — a
 * counted pack (#1061) or a capacity tier (#1120, Combo_SharedResourceStepsAtPickup
 * tells the shim which); false otherwise (outs untouched).
 */
bool Combo_SharedPickupCreditOf(SharedItem item, uint8_t* outKind, uint16_t* outUnits);

/**
 * CREDIT (step 2 above). Add @p amount to the pool's slot for @p kind, creating
 * the slot on first use and saturating at 0xFFFF. Touches no watermark: the
 * caller's harvest before it and re-apply after it own those.
 * @return false (nothing written) for a kind not credited at pickup, a disarmed
 *         kind, a zero amount, or full slot blocks.
 */
bool Combo_CreditSharedResource(uint8_t kind, uint16_t amount);

/*
 * ---------------------------------------------------------------------------
 * STEP AT PICKUP (#1120): a capacity tier found in the other game
 * ---------------------------------------------------------------------------
 * The #1061 credit for the MONOTONIC kinds. A far game's tier item (MM's
 * Progressive Bomb Bag on an OoT check, OoT's Progressive Wallet on an MM check)
 * is one more step of ONE shared capacity, so it belongs in the pool the moment
 * it is found, exactly as a counted pack does. Crossed instead, it reached the
 * finder only after a round trip: the far game's arrival redeemed it, the far
 * game's next harvest put the tier in the pool, and the finder's NEXT arrival
 * applied it (the operator held the bag two swaps after finding it).
 *
 * The finding game runs the same three steps as a pack, through the same shim:
 *   1. HARVEST its live tier of that kind AND the quantity the tier bounds (the
 *      bomb count under the bag, rupees under the wallet), so nothing found or
 *      spent since the arrival is lost or refunded;
 *   2. STEP the pool by one copy (Combo_StepSharedTier below): pool becomes
 *      min(cap, max(pool, live) + units) and nothing is ever ADDED — a tier the
 *      pool already holds absorbs the copy, as both games' own top-tier gives do;
 *   3. RE-APPLY the kind in place through the game's own per-kind apply, the
 *      arrival's block for that kind (the tier before the quantity it bounds).
 * A shim that answers 1 records NO crossing (the far game reads the pool at its
 * arrival, and a redeemed crossing on top would be a second step). A shim that
 * answers 0 (the kind disarmed by the frozen rules, not a live file) leaves the
 * pickup to the crossing, so nothing is lost. A tier crossing an OLDER save
 * already recorded is credited once when its home game redeems it, through the
 * same OoT_/MM_AwardSharedItem branch #1061 uses for packs.
 *
 * Combo_CreditSharedResource is NOT widened for this: its refusal of every
 * monotonic kind is the shared-resource discipline pin (a capacity tier is
 * never "added to"), and Combo_StepSharedTier is its monotonic twin, refusing
 * every consumable kind the same way.
 */

/** Is @p kind a capacity tier a pickup steps instead of crossing? (#1120) A
 *  positive allowlist of the MONOTONIC kinds some pool item of either game
 *  feeds: the quiver and bomb bag tiers, the wallet, magic, double defense,
 *  health, the hookshot, the bottle count and (#1145) the Kokiri Sword, whose
 *  MM copies are further gated by Combo_SharedPickupStepAdmitted; and (#1652
 *  A3) the stick and nut tiers only under the pair's FROZEN bag shuffle
 *  (Combo_SharedBagShuffled), where both halves are born without the bag and
 *  the pool's tier is the pair's one bag. With the shuffle off their items
 *  keep crossing. (#1702 C7) The Bombchu Bag tier only while
 *  Combo_SharedBombchuBagTierArmed. The arming gate is not otherwise consulted
 *  here: the step is (so a disarmed kind's item still crosses). */
bool Combo_SharedResourceStepsAtPickup(uint8_t kind);

/**
 * May a pickup of @p item step @p kind NOW? (#1145) Asked by each game's step
 * shim AFTER step 1's harvest and before the step, so a copy the finder already
 * holds this visit counts.
 *
 * False only for MM's sword while the pool already holds the Kokiri Sword. MM's
 * pool sword is PROGRESSIVE (Kokiri, then Razor, then Gilded; ConvertItem.cpp
 * resolves each copy from the sword MM holds), and only its FIRST copy is the
 * sword the pool shares. Once the pool holds 1, a further MM copy is MM's next
 * tier, which only MM's own give can make, so it must cross as before. Stepped
 * instead, it would be absorbed at the cap and MM would never reach its Razor or
 * Gilded Sword. OoT's Kokiri Sword is the whole of OoT's chain, so a copy at the
 * cap is absorbed like any tier's (true).
 *
 * #1652 A3: false for a stick or nut tier copy while the pool already holds the
 * bag (a tier of 1 or more). Only the copy that finds the pool without one IS the
 * bag (OoT resolves a Progressive Stick / Nut Upgrade at its tier 0 under the
 * shuffle to the bag); a later copy is OoT's next capacity or, under Infinite
 * Upgrades, its infinite item, which only OoT's give can make, so it crosses.
 *
 * #1702 C7: false for a Bombchu Bag tier copy while the pool already holds the
 * bag, for the same reason: only the first copy is the bag in either OoT mode,
 * and a game that cannot read OoT's mode cannot tell a later copy's meaning.
 *
 * #1933: false for a wallet-tier copy while the pool already holds the copy's
 * ceiling (Combo_WalletStepCeiling, here with no live OoT top).
 * True for every other kind.
 */
bool Combo_SharedPickupStepAdmitted(SharedItem item, uint8_t kind);

/*
 * EACH GAME'S TOP WALLET TIER (#1932, #1933, #1936). The highest wallet tier a
 * game's OWN progressive-wallet give reaches: 3 (the Tycoon's Wallet, 999
 * Rupees) when that game pools its own Tycoon's Wallet (Ocarina of Time's
 * Include Tycoon Wallet, logic.cpp's ComboLogicProgressiveTopTier; Majora's
 * Mask's RO_SHUFFLE_TYCOON_WALLET, Rando::Foreign::IncludeTycoonWalletForWorld),
 * else 2 (the Giant's Wallet, 500). A Child's Wallet rule, Infinite Upgrades and
 * a starting wallet never change it.
 *
 * RAM-ONLY, LIKE THE GIVE CAPABILITIES (foreign_items.h, "THE VALUES-PUBLISHING
 * SURFACE"): no .redsave field, because each top is re-derivable from the
 * file's own frozen options. Published at the creation freeze (OoT's from its
 * seed settings, MM's by MM_Rando_PublishProfileGiveCaps), at OoT's file load
 * (OoT's loaded seed settings and MM's frozen half), and at MM's hydrating
 * arrival (MM's frozen options); cleared wherever the give capabilities are.
 * The generation never reads this record: its compose guard
 * (Combo_KeepWalletTierFor, combo_single_bag.c) asks the same two functions
 * directly.
 *
 * An UNKNOWN top (never published this process, or nothing frozen: a solo file)
 * reads 2. That is the conservative answer: it can only make a far copy cross
 * to its own game instead of stepping the shared tier, never give a tier no
 * setting granted.
 */

/** Publish @p top (2 or 3; anything else retracts) as @p game's top wallet tier
 *  (GAME_OOT or GAME_MM; any other game is ignored). */
void Combo_PublishWalletTop(uint8_t game, uint8_t top);

/** Retract both published tops (a new creation's rollback, a retracted world, a
 *  seed package's world, OoT's file load before it republishes). */
void Combo_ClearPublishedWalletTops(void);

/** THE ONE ANSWER to "which top wallet tier does @p game allow": 3 only while a
 *  paired record is frozen (Combo_ComboSettingsFrozen) and @p game published 3;
 *  2 otherwise. */
uint8_t Combo_WalletTopTierOf(uint8_t game);

/** The higher of the two games' tops (Combo_WalletTopTierOf): the tier the pair
 *  may reach, which both games' tracker rows show as the wallet's ceiling. */
uint8_t Combo_WalletPairTopTier(void);

/**
 * THE CEILING OF A FAR WALLET COPY'S STEP (#1933). A wallet copy found in the
 * other game steps the shared tier only while the pool is below this; at or
 * above it the copy crosses, and its own game's give decides what it is.
 *
 * An Ocarina of Time copy: OoT's own top, raised to @p ootLiveWalletTop. OoT's
 * copy has a form beyond its top (Infinite Upgrades' infinite wallet) that only
 * OoT's give makes, so it never steps past what OoT's own give reaches.
 * A Majora's Mask copy: the higher of both games' tops and @p ootLiveWalletTop.
 * Its game has no such form, and the tier some game's setting grants the pair
 * is the pair's (the shared Tycoon's tier, ruling 2026-12-01); OoT's live
 * option keeps a file whose OoT top was never published stepping as before.
 *
 * @p ootLiveWalletTop is OoT's own top read from its live seed settings by OoT's
 * step shim (OoT is running there, so they are this file's), or 0 where they
 * are not readable (Majora's Mask's shim, the ROM-free tier).
 */
uint8_t Combo_WalletStepCeiling(uint8_t originGame, uint8_t ootLiveWalletTop);

/** Combo_SharedPickupStepAdmitted with OoT's live top wallet tier (OoT's step
 *  shim; see Combo_WalletStepCeiling). #1933: false for a wallet-tier copy while
 *  the pool already holds the copy's ceiling. Combo_SharedPickupStepAdmitted is
 *  this with @p ootLiveWalletTop 0. */
bool Combo_SharedPickupStepAdmittedLive(SharedItem item, uint8_t kind, uint8_t ootLiveWalletTop);

/**
 * STEP (step 2 above). Raise the pool's slot for a MONOTONIC @p kind by one
 * copy of @p units (the item class owner's units for the copy: one tier step,
 * one heart piece, four for a container), bounded by @p cap, creating the slot
 * on first use. @p cap is the finder's own apply ceiling (the OOT_/MM_MAX_* its
 * shim applies with); the pool's ceiling is the HIGHER of the two games', which
 * the kind's quantity policy publishes (shared_items.h), so a copy found in the
 * game with the lower ceiling still reaches the other game's top tier (an OoT
 * longshot found in Termina: MM applies 1, the pool holds 2).
 *
 * Never lowers the slot and writes no watermark: a monotonic kind has none, and
 * giving it one would turn a later lower harvest into a debit (the pin).
 * @return true when the kind is a real, armed, monotonic kind and the slot
 *         exists afterwards — INCLUDING when the pool was already at the cap
 *         and the copy was absorbed; false (nothing written) for a consumable
 *         kind, a disarmed kind, zero units, or full slot blocks.
 */
bool Combo_StepSharedTier(uint8_t kind, uint16_t units, uint16_t cap);

/** Each game's shim: steps 1-3 above over its OWN live save, for @p item (the
 *  found item, of either origin). 1 when the pool was credited and the live
 *  count re-applied (#1061), or (#1120) the pool stepped and the live tier
 *  re-applied; 0 when the pickup is not a credit (the caller crosses it). */
int OoT_CreditSharedPickup(const SharedItem* item);
int MM_CreditSharedPickup(const SharedItem* item);

/*
 * FILL AT THE WALLET STEP (#1284). A wallet found by either game's pickup step
 * raises the shared wallet tier there and never reaches either game's give, so
 * neither game's own fill runs (OoT's under Full Wallets, MM's always). The
 * pair's ONE fill rule (OoTMM's combo-wide fillWallets flag, authored from OoT's
 * Full Wallets, RSK_FULL_WALLETS) is frozen at file creation in
 * gComboCtx.comboFillWallets; both games' step shims ask it here, never OoT's
 * seed settings, so the pair answers once whichever game is running. When it
 * is on and the step RAISED the running game's wallet tier, that game fills its
 * rupees to the new cap through its accumulator after the apply (the apply
 * zeroes the accumulator); its next harvest folds the fill into the pool,
 * clamped to the cap. A copy absorbed at the cap fills nothing.
 */

/** Freeze the pair's fill-wallets rule (#1284): called by the creation event
 *  beside the combo records with OoT's Full Wallets. */
void Combo_FreezeFillWalletsAtCreation(bool on);

/** Is the pair's FROZEN fill-wallets rule on (#1284)? False while nothing is
 *  frozen, and for every world created before the rule was carved. */
bool Combo_SharedWalletFillRule(void);

/*
 * THE PAIR'S ONE DEKU STICK BAG AND DEKU NUT BAG (#1652, operator ruling
 * 2026-11-15, option A). Under OoT's Shuffle Deku Stick Bag / Shuffle Deku Nut
 * Bag, frozen at the paired creation (Combo_ComboStickBagShuffled /
 * Combo_ComboNutBagShuffled), the bag gates BOTH games: each half is born at
 * capacity tier 0 with none of the item, each game's give, drops, shops and
 * obtainability refuse the item while its tier is 0, and the one bag, found in
 * either game, opens both (A3: the tier steps at the pickup). Every decision of
 * that is one of these helpers, keyed on the frozen predicate and the capacity
 * tier, so a ROM-free row locks the decision and the games only ask. Each takes
 * the TIER kind (RSBS_SHARED_RES_STICK_TIER or _NUT_TIER; since #1702 C8 also
 * RSBS_SHARED_RES_BOMBCHU_BAG_TIER, keyed on the frozen 0x80 marker) and answers
 * false for any other kind, and false whenever nothing is frozen or the bag is not
 * shuffled: with both shuffles off nothing here changes anything.
 */

/** Is the pair's bag for @p tierKind shuffled (the frozen predicate)? Also the
 *  birth rule: a paired half is born at tier 0 with none of the item exactly
 *  when this is true (MM_Combo_ApplyPairedBagBirth). */
bool Combo_SharedBagShuffled(uint8_t tierKind);

/** Does the bag gate hold the item of @p tierKind out of a game whose own
 *  capacity tier is @p tier? True only under the frozen shuffle at tier 0: the
 *  give refuses it, a drop is not spawned, a shop shelf refuses the sale, and
 *  a check converts it to junk. */
bool Combo_SharedBagGateClosed(uint8_t tierKind, uint16_t tier);

/** Does a pickup step of @p kind from @p tierBefore to @p tierAfter fill the
 *  item to capacity? True only under the frozen shuffle for the step that opens
 *  the bag (0 to 1 or more): the bag gives the sticks (or nuts), as OoT's own
 *  RG_DEKU_STICK_BAG give does (randomizer.cpp: tier 1, the item, ammo to
 *  capacity). Higher tiers never step here (Combo_SharedPickupStepAdmitted). */
bool Combo_SharedBagFillsAfterStep(uint8_t kind, uint16_t tierBefore, uint16_t tierAfter);

/** OoT's grant block of the pool's stick or nut tier at its arrival, for a world
 *  frozen WITHOUT the bag bit while OoT's own bag option is on (@p
 *  ootBagOptionOn) and OoT's tier is @p ootTier: such a world's MM half was born
 *  at tier 1, so its pool tier is not a bag and must not open OoT's gate. Under
 *  the bit the pool's tier IS the bag, and the block is lifted (false). */
bool Combo_SharedBagLegacyGrantBlocked(uint8_t tierKind, bool ootBagOptionOn, uint16_t ootTier);

/*
 * THE PAIR'S ONE BOMBCHU BAG, ITS TRANSPORT (#1702 C7; operator ruling
 * 2026-11-19: shared when sharing is on, levels 20/30/50). A MONOTONIC kind,
 * RSBS_SHARED_RES_BOMBCHU_BAG_TIER, holding a tier 0..3. Ocarina of Time reads
 * and writes it through its Bombchu Bag option's own state (the upgrade level
 * under Progressive, the held item under Single, a held Single bag riding as
 * tier 3); Majora's Mask stores it in a three-flag thermometer in its rando
 * flags. Each game's shim calls these pure helpers, so ROM-free rows lock the
 * encodings and the games only ask.
 *
 * ARMED BY C8: the kind is armed only by Combo_SharedBombchuBagTierArmed, which
 * reads the frozen comboFlags bit 0x80, set at creation by
 * Combo_ComboBombchuBagSharedFlagFor (#1702 C8).
 * The transport stores a tier either way, so it does not depend on whether the
 * pair's levels end at 50 or 40.
 */

/** Ocarina of Time's Bombchu Bag option (RSK_BOMBCHU_BAG, randomizerTypes.h),
 *  restated for this game-header-free TU; the OoT shim static_asserts them. */
#define RSBS_CHU_BAG_MODE_NONE 0u
#define RSBS_CHU_BAG_MODE_SINGLE 1u
#define RSBS_CHU_BAG_MODE_PROGRESSIVE 2u
/** The shared tier's ceiling in both games: three levels after none. */
#define RSBS_SHARED_CHU_BAG_MAX_TIER 3u

/** [RSBS #1702 C7] Is the shared Bombchu Bag tier armed? The ONE place that
 *  names the kind's arming: the frozen comboFlags 0x80 bit
 *  (Combo_ComboBombchuBagShared), set at creation by
 *  Combo_ComboBombchuBagSharedFlagFor (#1702 C8). False while nothing is frozen,
 *  and for every file created before C8. */
bool Combo_SharedBombchuBagTierArmed(void);

/** The tier Ocarina of Time's live state stands for under its Bombchu Bag
 *  option @p mode: 0 under None; under Single 3 when OoT holds bombchus (@p
 *  holdsBombchu), else 0; under Progressive its upgrade @p level, clamped to 3. */
uint16_t Combo_SharedChuBagTierOfOoT(uint8_t mode, uint8_t level, bool holdsBombchu);

/** The inverse at an apply: raise OoT's state to @p tier under @p mode. None
 *  writes nothing; Single sets @p outHolds when the tier is 1 or more and leaves
 *  the level alone; Progressive raises *@p inOutLevel to min(tier, 3) (never
 *  lowers it) and sets @p outHolds when the level is 1 or more. Either pointer
 *  may be NULL. */
void Combo_SharedChuBagOoTFromTier(uint8_t mode, uint16_t tier, uint8_t* inOutLevel, bool* outHolds);

/** The tier Majora's Mask's thermometer flags stand for, read by the HIGHEST
 *  set flag (@p f1 the bag, @p f2 level 2, @p f3 level 3), so a stray lower flag
 *  never lowers it. */
uint16_t Combo_SharedChuBagTierOfMM(bool f1, bool f2, bool f3);

/** The thermometer flags for @p tier: bit 0 for tier >= 1, bit 1 for tier >= 2,
 *  bit 2 for tier >= 3. */
uint8_t Combo_SharedChuBagMMFlagsFor(uint16_t tier);

/** [RSBS #1702 C8] THE BOMBCHU CAPACITY of Majora's Mask, pure, so the live
 *  game (MM_Combo_BombchuCapacity) and the tracker (over a save that is not the
 *  live one) ask the same question. @p bagShared is the frozen 0x80 marker
 *  (Combo_ComboBombchuBagShared): clear, the answer is @p bombBagCapacity, MM's
 *  own Bomb Bag, exactly as before C8. Set, @p single (the frozen
 *  RSBS_XITEM2_CHU_BAG_SINGLE) gives 50 from tier 1, else the shared levels
 *  0 / 20 / 30 / 50 by @p tier (clamped to 3). */
uint16_t Combo_SharedChuBagCapacityFor(bool bagShared, bool single, uint16_t tier, uint16_t bombBagCapacity);

/**
 * Read the shared pool's value for `kind` (trackers / tests / the cycle-safe
 * rupee hook). Returns false and leaves `*outValue` untouched when the resource
 * has never been shared.
 */
bool Combo_GetSharedResource(uint8_t kind, uint16_t* outValue);

/**
 * Number of occupied shared-resource slots (read-only; trackers / tests).
 */
int Combo_CountSharedResources(void);

/**
 * Drop every RAM-only watermark WITHOUT touching gComboCtx.sharedResources.
 *
 * This is the "a new session owns the live save now" reset, and it is exactly
 * what makes the first-harvest seed above correct after a `.redsave` load:
 * with no watermark, an occupied slot seeds at the live value (delta zero)
 * instead of re-contributing money the pool already counted. Also used for test
 * isolation.
 */
void Combo_ResetSharedResourceWatermarks(void);

/*
 * ---------------------------------------------------------------------------
 * SHARED FAMILIES AND THE OR DISCIPLINE (#976, epic #975 P1)
 * ---------------------------------------------------------------------------
 * A SHARED FAMILY is a pair of items, one per game, that a frozen cross-game
 * rule makes ONE item: OoT's Goron Mask and MM's Goron Mask under
 * RSBS_XITEM_SHARED_GORON (foreign_items.h). The bag holds one shared-pair row
 * for it that both solvers credit (combo_logic.h, THE SHARED PAIR); this is the
 * runtime half, which makes the player hold the family in both games once
 * either game's copy has been found.
 *
 * It is neither of the two disciplines above and it is not a shared-resource
 * slot. A family is a 0/1 fact per family, so the whole set is ONE BITSET,
 * gComboCtx.sharedFamilyOwned, one bit per family at the family's own
 * RSBS_XITEM_* rule bit (all twenty slots are allocated, and a slot's 16-bit
 * value could not hold the 32-bit family space). A rule that makes MORE than one
 * pair one item owns its first pair at its own bit and each further pair at an
 * EXTRA SLOT (RSBS_XFAMILY_SLOTS_EXTRA, foreign_items.h), a bit no family rule
 * can occupy, armed with the rule (#1068: the Shared Shields rule's Hylian/Hero's
 * pair at its bit, its Mirror pair at RSBS_XFAMILY_SLOT_MIRROR_SHIELD; #1067:
 * the Shared Ocarina Buttons' A pair at its bit, its four C pairs at the
 * extension rules' bits). Its merge is a third discipline:
 *
 *   OR - harvest is `owned |= held & armed`, apply gives the arriving game its
 *   NATIVE copy of every family in `owned & armed & ~held`. Monotonic in both
 *   directions by construction: a harvest can only add bits (a mask the player
 *   has traded away never takes the other game's copy with it), and an apply
 *   only gives, never takes.
 *
 * THE SAME DIRECTION RULE as the slots: only harvest writes the bitset, apply
 * only reads it. And THE SAME ARMING RULE, read from the FROZEN record only: a
 * family whose rule is off is neither harvested nor applied, so a world that
 * never asked for one keeps an all-zero bitset, the same bytes a pre-#976
 * .redsave holds.
 *
 * WHO KNOWS THE ITEMS. Nothing here names an RG_* or RI_*. Each game's
 * single-exe TU registers its NATIVE copy of a family through
 * Combo_RegisterSharedFamilyMember, with two callbacks that read and write its
 * own live save (epic #975 P2 registers the five masks). The same registration is
 * what the bag reads for the family's two ids (combo_single_bag.c), so the bag
 * row and the runtime family can never name different items.
 *
 * WIRING: Combo_SharedFamiliesHarvestLive runs at the end of each game's
 * harvest shim (OoT_/MM_HarvestSharedResources: Game_Suspend and every
 * .redsave capture, behind the shim's live-file gate), and
 * Combo_SharedFamiliesApplyLive at the end of each game's apply shim
 * (OoT_/MM_ApplySharedResources: the startup entrance, BEFORE the shared-item
 * consumer). With no member registered, both are no-ops.
 */

/** One game's NATIVE copy of one shared family. */
typedef struct {
    uint16_t nativeId; // the game's own id (OoT RG_*, MM RI_*); also the bag's id for this half
    /** Does the LIVE save hold this game's copy? Read at harvest. Required. */
    bool (*held)(uint16_t nativeId);
    /** Give this game's copy to the LIVE save, without a get-item cutscene (the
     *  startup entrance runs before gameplay). Called only when held() is false.
     *  Required. */
    void (*give)(uint16_t nativeId);
    /** Is this game's copy an item of this world's pool, i.e. do the game's own
     *  settings shuffle it? Read by the bag at generation (Combo_SingleBag): a
     *  pair is built only when BOTH copies are pooled, because a shared row can
     *  be hosted in either game, and a game that does not shuffle its copy may
     *  not be able to hand it on (#1067: a button found in a game without the
     *  button shuffle is never held there). Optional: NULL means always pooled. */
    bool (*pooled)(uint16_t nativeId);
} ComboSharedFamilyMember;

/**
 * Register (or, with NULL @p member, unregister) @p game's copy of the family at
 * @p familyBit. Refused (false) for a game that is not OoT or MM, a bit that is
 * not exactly one family slot (an RSBS_XITEM_FAMILY_MASK bit or an
 * RSBS_XFAMILY_SLOTS_EXTRA bit), or a member with a NULL callback.
 */
bool Combo_RegisterSharedFamilyMember(GameId game, uint32_t familyBit, const ComboSharedFamilyMember* member);

/** @p game's registered native id for the family at @p familyBit; false when
 *  none is registered. */
bool Combo_SharedFamilyMemberId(GameId game, uint32_t familyBit, uint16_t* outId);

/** Is @p game's registered copy of the family at @p familyBit in this world's
 *  pool (its member's pooled(), true when that is NULL)? False when none is
 *  registered. */
bool Combo_SharedFamilyMemberPooled(GameId game, uint32_t familyBit);

/** @p game's whole registered member for the family at @p familyBit, so a
 *  test that registers its own can put the game's back (#978); false when none
 *  is registered. */
bool Combo_SharedFamilyMemberGet(GameId game, uint32_t familyBit, ComboSharedFamilyMember* out);

/** Drop every registered member (tests). */
void Combo_ClearSharedFamilyMembers(void);

/** The family slots @p crossItemFlags arms: its RSBS_XITEM_FAMILY_MASK bits,
 *  plus each extra slot of a rule it holds (#1068's Mirror slot with
 *  RSBS_XITEM_SHARED_SHIELDS). Pure. */
uint32_t Combo_SharedFamilySlotsArmedBy(uint32_t crossItemFlags);

/** A short name for one family slot, for logs: the rule's name at a rule bit
 *  (Combo_ComboItemRuleName), the owning rule and its pair at an extra slot.
 *  Never NULL. */
const char* Combo_SharedFamilySlotName(uint32_t slot);

/** The family slots the FROZEN record arms (Combo_SharedFamilySlotsArmedBy of
 *  its crossItemFlags), 0 while nothing is frozen. */
uint32_t Combo_SharedFamiliesArmed(void);

/** The pool: the family bits the player holds in either game. */
uint32_t Combo_SharedFamiliesOwned(void);

/**
 * HARVEST, the OR half: fold @p heldBits (the families @p game's live save holds
 * its copy of) into the pool, armed bits only. Never clears a bit. No-op for a
 * game that is not OoT or MM. Returns the pool afterwards.
 */
uint32_t Combo_SharedFamiliesHarvest(GameId game, uint32_t heldBits);

/**
 * APPLY, the OR half: the families @p game must be GIVEN: owned, armed, and not
 * in @p heldBits. Pure; reads the pool and the frozen record only.
 */
uint32_t Combo_SharedFamiliesOwed(GameId game, uint32_t heldBits);

/** The harvest shims' call: ask every member registered for @p game whether the
 *  live save holds it, then Combo_SharedFamiliesHarvest. Returns the pool. */
uint32_t Combo_SharedFamiliesHarvestLive(GameId game);

/** The apply shims' call: give @p game's registered copy of every family it is
 *  owed. Returns how many copies were given. */
int Combo_SharedFamiliesApplyLive(GameId game);

/*
 * ---------------------------------------------------------------------------
 * THE PAIR'S POSSESSION (#1702 stage C1)
 * ---------------------------------------------------------------------------
 * Whether the pair has found the Child's Wallet, and the Bombchu Bag, is kept in
 * two first-word family slots that belong to no rule
 * (RSBS_XFAMILY_SLOT_CHILD_WALLET, RSBS_XFAMILY_SLOT_BOMBCHU_BAG, foreign_items.h),
 * under the same OR discipline as every family: harvested from either game's
 * member, given to the other at its arrival, never cleared.
 *
 * ARMED since #1702 C2 from the FROZEN Shared Child's Wallet rule
 * (RSBS_XITEM2_SHARED_CHILD_WALLET) for CHILD_WALLET, and by NOTHING for
 * BOMBCHU_BAG: never from comboFlags 0x20 / 0x40 (Combo_ComboChildWalletShuffled,
 * Combo_ComboBombchuBagShuffled), which remain creation-derived records of OoT's
 * own shuffles with no reader in shared_resources.c, because a split file holds
 * them too (operator ruling 2026-11-19: shared only when sharing is enabled).
 * Stage C1 armed from those two bits; a released file holds no rule, so it
 * disarms. Nothing a player sees changes: only this file reads the slots, the
 * far-pickup credit and the trackers never used them, and ruling R2 (OoT's
 * wallet-tier apply) does not depend on arming. What changes is off-screen: MM's
 * flags 80 and 81 stop being given, sharedFamilyOwned stops gaining 0x200 and
 * 0x400, and a possession deleted with the debug save editor is not given back.
 * KEPT OUT of Combo_SharedFamiliesArmed: the slots join the OWNERSHIP path (the
 * harvest, the owed set, the live harvest and apply, Combo_SharedFamiliesHeldNow)
 * and nothing else, so no item id is redirected, renamed or paired into the
 * shared bag by them. A file frozen without the rule arms neither and every path
 * is today's. OoT's bag member stays registered but dead; MM has none since #1702
 * C7, which reuses RANDO_INF_OBTAINED_BOMBCHU_BAG as the shared Bombchu Bag tier's
 * first thermometer flag. The bag's only transport is
 * RSBS_SHARED_RES_BOMBCHU_BAG_TIER.
 *
 * Possession is carried and acted on nowhere yet: Majora's Mask's member state
 * (flag 80, the Child's Wallet) is read by nothing until stage C3 (through
 * MM_Combo_WalletGated, never the flag alone), and the far pickup credit admits no
 * possession copy until stage C4 (Combo_SharedPossessionPickupAdmitted is its
 * rule).
 */

/** The possession slots two answers arm: CHILD_WALLET with @p childWalletShuffled,
 *  BOMBCHU_BAG with @p bombchuBagShuffled. Pure. The slot values are .redsave
 *  format; Combo_SharedPossessionArmed passes false for the bag since #1702 C2. */
uint32_t Combo_SharedPossessionSlotsArmedBy(bool childWalletShuffled, bool bombchuBagShuffled);

/** The possession slots the FROZEN record arms: CHILD_WALLET while the frozen
 *  Shared Child's Wallet rule is on (#1702 C2), never BOMBCHU_BAG; 0 while nothing
 *  is frozen and in every world frozen without the rule. Never part of
 *  Combo_SharedFamiliesArmed. */
uint32_t Combo_SharedPossessionArmed(void);

/** Operator ruling R2 (2026-10-19), one shared wallet progression: a pool wallet
 *  tier of @p tier implies the pair holds a wallet. One answer for OoT's apply
 *  (its RAND_INF_HAS_WALLET) and the possession slot, so the two cannot drift.
 *  Pure. */
bool Combo_SharedWalletTierImpliesPossession(uint16_t tier);

/** #1702 C1, the admission rule for a far copy (stage C4 is its first caller): a
 *  copy found in @p running is credited to possession slot @p slot only while
 *  the slot is armed, unowned, not implied by the pool's wallet tier
 *  (Combo_SharedWalletTierImpliesPossession), and not held live by @p running's
 *  own member. A later wallet copy is the wallet-tier step's; a later bag copy
 *  crosses. False for anything that is not one armed possession slot. */
bool Combo_SharedPossessionPickupAdmitted(GameId running, uint32_t slot);

/**
 * #1702 C5, THE FAR COPY THAT OWNS THE PAIR'S CHILD'S WALLET: under the frozen
 * Shared Child's Wallet rule, a wallet-tier copy from the other game (@p item's
 * originGame is not @p running) that finds the pair with no wallet
 * (Combo_SharedPossessionPickupAdmitted on RSBS_XFAMILY_SLOT_CHILD_WALLET) is the
 * pair's Child's Wallet, not a tier step (OoTMM: the first shared wallet sets
 * both games' child-wallet flag, item_add.c). Marks the slot owned and returns
 * true; the caller (each game's credit-at-pickup shim) then gives its own game's
 * Child's Wallet ONCE and neither steps nor crosses the copy. False, touching
 * nothing, for any other item or kind, an own-game copy, an owned or
 * pool-implied or live-held slot, and in every world frozen without the rule
 * (the slot is unarmed), every released file included. Gives nothing itself.
 */
bool Combo_SharedPossessionCreditAtPickup(GameId running, const SharedItem* item, uint8_t kind);

/**
 * #1702 C5, THE POSSESSION BEFORE THE RUPEES: give @p game its own copy of every
 * armed possession slot the pair owns (the owned bits, or the pool's wallet tier
 * implying the wallet) that its live save does not hold, and return how many were
 * given. Each game's wallet-tier apply calls it before it computes the rupee cap,
 * so a Child's Wallet owned in the other game opens this game's wallet before the
 * pool's rupees land (else they land against a 0 cap and show 0 for the visit).
 * Combo_SharedFamiliesApplyLive later finds the slot held and gives nothing
 * twice. Returns 0, touching nothing, in every world frozen without the Shared
 * Child's Wallet rule (no slot is armed), every released file included.
 */
int Combo_SharedPossessionApplyLive(GameId game);

/*
 * ---------------------------------------------------------------------------
 * THE SECOND FAMILY WORD (#1169 lane XW10; scoping decision 6)
 * ---------------------------------------------------------------------------
 * The shared families of the SECOND rules word (foreign_items.h,
 * RSBS_XITEM2_FAMILY_MASK: the seven shared warp songs, the Sun's Song and
 * Saria's Song (0xFF80)) are owned in
 * gComboCtx.sharedFamilyOwned2, one bit per family at its own rule bit, under the
 * SAME OR discipline, direction rule and arming rule as the first word (above):
 * armed from the FROZEN second word only, harvest `owned2 |= held & armed2`,
 * apply gives `owned2 & armed2 & ~held`, never a bit cleared.
 *
 * ONE REGISTRY, TWO WORDS. A member registers at a family SLOT, word * 32 + bit
 * (RSBS_XFAMILY_SLOT_COUNT): the first word's API keeps slots 0-31 exactly as
 * before, and the *2 calls below address slots 32-63. Combo_SharedFamiliesHarvestLive
 * and Combo_SharedFamiliesApplyLive (above) run BOTH words, each only when it arms
 * a family, so every shim that calls them carries the second word unedited, and a
 * world that arms only second-word families is harvested and applied too.
 * Combo_ClearSharedFamilyMembers clears both. Combo_SingleBag_SharedPairs builds
 * the second word's pairs after the first word's.
 *
 * AT PICKUP. A far game's copy of an armed shared family of EITHER word found in
 * the running game (a surplus copy that crossed) is credited there and then
 * (Combo_SharedFamilies2CreditFarPickup; #1551 extended it to the first word too,
 * so the `2` in its name is historical), the #1061 / #1120 rule: never a round trip.
 */

/** Register (or, with NULL @p member, unregister) @p game's copy of the
 *  second-word family at @p family2Bit. Refused (false) for a game that is not OoT
 *  or MM, a bit that is not exactly one RSBS_XITEM2_FAMILY_MASK bit, or a member
 *  with a NULL callback. Never touches a first-word slot. */
bool Combo_RegisterSharedFamily2Member(GameId game, uint32_t family2Bit, const ComboSharedFamilyMember* member);

/** The second word's twins of Combo_SharedFamilyMemberId / _MemberPooled /
 *  _MemberGet, at @p family2Bit. */
bool Combo_SharedFamily2MemberId(GameId game, uint32_t family2Bit, uint16_t* outId);
bool Combo_SharedFamily2MemberPooled(GameId game, uint32_t family2Bit);
bool Combo_SharedFamily2MemberGet(GameId game, uint32_t family2Bit, ComboSharedFamilyMember* out);

/** A short name for one second-word family, for logs: its rule's OoTMM key
 *  (Combo_ComboItemRule2Name). Never NULL. */
const char* Combo_SharedFamily2SlotName(uint32_t family2Bit);

/** #1561: the three first-word shared songs (Epona's Song, Song of Storms, Song of
 *  Time; foreign_items.h), whose default checks exist in both games. */
#define RSBS_XITEM_SHARED_SONGS_MASK \
    (RSBS_XITEM_SHARED_SONG_EPONA | RSBS_XITEM_SHARED_SONG_STORMS | RSBS_XITEM_SHARED_SONG_TIME)

/** #1561: the ARMED first-word family bit whose registered @p game member is
 *  @p nativeId, else 0 (an unarmed family, an unregistered id, a game that is not
 *  OoT or MM). First-word twin of Combo_SharedFamily2ArmedBitOf. */
uint32_t Combo_SharedFamilyArmedBitOf(GameId game, uint16_t nativeId);

/** #1169 XW15: the ARMED second-word family bit whose registered @p game member is
 *  @p nativeId, else 0 (an unarmed family, an unregistered id, a game that is not
 *  OoT or MM). The one bit-to-member scan every caller shares. */
uint32_t Combo_SharedFamily2ArmedBitOf(GameId game, uint16_t nativeId);

/** #1653 (OoTMM parity, operator ruling 2026-11-15): does the shared family at
 *  slot @p bit of rule word @p word (0 the first, RSBS_XFAMILY_SLOTS_ALL; 1 the
 *  second, RSBS_XITEM2_FAMILY_MASK) take ONE extra shared copy under Plentiful?
 *  OoTMM's ITEM_POOL_PLENTIFUL list decides (transform.ts): true for the five
 *  ocarina button slots, the three magic arrows, the Lens of Truth, the Goron,
 *  Zora, Bunny, Keaton and Truth Masks, Blast, Stone and Kamaro, Epona's Song,
 *  the Song of Storms, the Song of Time and every second-word shared song; false
 *  for Swim (OoTMM's SHARED_SCALE Plentiful copy is OoT's progressive-scale spare,
 *  not the bronze/swim row), the shields, the Mirror Shield and the Gerudo, Skull
 *  and Spooky Masks (not on OoTMM's list), and for every other slot, word or a
 *  value that is not exactly one bit. Pure: no frozen record, no registry.
 *  SingleBagBuildSharedPairs copies it into ComboLogicSharedPair.keepSpare. */
bool Combo_SharedFamilyTakesPlentifulSpare(int word, uint32_t bit);

/**
 * #1169 XW15 / #1561 / #1587 (operator rulings: "a shared song should be at its
 * default location if the songs aren't shuffled"): is @p nativeId, @p game's member
 * of an armed shared song (RSBS_XITEM2_SHARED_SONGS: the seven warp songs, the Sun's
 * Song and Saria's Song; or RSBS_XITEM_SHARED_SONGS_MASK), a song that stays on its
 * own default check in this world? True exactly when OoT's Shuffle Songs value
 * @p ootShuffleSongs is Off (RSBS_SONG_SPOTS_OFF, warp_song_items.h) and
 * Combo_SharedFamily2ArmedBitOf or Combo_SharedFamilyArmedBitOf answers one of those
 * song bits. Each second-word shared song has ONE default check: OoT's six Sheik
 * checks, MM's Southern Swamp check for the Song of Soaring, and OoT's Royal
 * Family's Tomb and Saria at Sacred Forest Meadow for the Sun's Song and Saria's
 * Song (#1587 stage B; Majora's Mask has no default check for either, so its host
 * answer is always -1). Each first-word shared song has TWO (one vanilla check in
 * each game). Neither game pools a copy, no bag row is made, and the coordinator
 * credits the other game from each fixed host (Combo_Logic_SetFixedCredits). False
 * for every other Shuffle Songs mode and for every world with no shared song frozen
 * on. The name is historical: it predates the Sun's Song and Saria's Song.
 */
bool Combo_SharedWarpSongFixedAtHome(GameId game, uint16_t nativeId, uint32_t ootShuffleSongs);

/**
 * #1561: under Shuffle Songs Off, both games keep a first-word shared song at its
 * vanilla check, so the SECOND check reached must convert its give to junk instead
 * of granting the song again. True iff @p ootShuffleSongs is RSBS_SONG_SPOTS_OFF,
 * @p nativeId is @p game's member of an armed RSBS_XITEM_SHARED_SONGS_MASK family,
 * and the player already holds that family (@p runningGameOwnsCopy, the harvested
 * Combo_SharedFamiliesOwned() bitset, or an active live probe via
 * Combo_SharedFamiliesHeldNow()). False for all other Shuffle Songs modes, unshared
 * songs, rules-off worlds, second-word warp songs, and non-song families.
 */
bool Combo_SharedSongOffGiveBecomesJunk(GameId game, uint16_t nativeId, uint32_t ootShuffleSongs,
                                        bool runningGameOwnsCopy);

/** The second-word families the FROZEN second word arms (its
 *  RSBS_XITEM2_FAMILY_MASK bits), 0 while nothing is frozen. Never a CVar. */
uint32_t Combo_SharedFamilies2Armed(void);

/** The second-word pool: the families the player holds in either game. */
uint32_t Combo_SharedFamilies2Owned(void);

/** HARVEST for the second word: `owned2 |= heldBits & armed2`. Never clears a
 *  bit. No-op for a game that is not OoT or MM. Returns the pool afterwards. */
uint32_t Combo_SharedFamilies2Harvest(GameId game, uint32_t heldBits);

/** APPLY for the second word: the families @p game must be GIVEN, owned, armed
 *  and not in @p heldBits. Pure. */
uint32_t Combo_SharedFamilies2Owed(GameId game, uint32_t heldBits);

/**
 * CREDIT AT PICKUP for BOTH family words (#1169 XW10, #1551; the #1061 / #1120
 * rule; the `2` in the name is historical): the item (@p originGame, @p id) was
 * found in @p running, the other game. Word 0 (Combo_SharedFamiliesArmed,
 * sharedFamilyOwned) is tried first, then word 1 (Combo_SharedFamilies2Armed,
 * sharedFamilyOwned2). When it is @p originGame's registered copy of a family its
 * frozen word ARMS, the family is owned now (`owned |= bit` / `owned2 |= bit`,
 * armed bits only), @p running is given its own copy unless it holds it, and the
 * answer is true: the pickup is credited and must NOT cross (the origin game gets
 * its copy at its next arrival, through the apply). False, touching nothing, for
 * anything else: a disarmed family (the extension alone: the item is an ordinary
 * crossing), an unregistered id, an item of the running game. The CALLER gates it
 * on its live-file test (gameMode).
 */
bool Combo_SharedFamilies2CreditFarPickup(GameId running, uint8_t originGame, uint16_t id);

/**
 * THE APPLY'S GIVE RECORD (#1169 XW14): the second-word family bits the most
 * recent Combo_SharedFamiliesApplyLive(@p game) GAVE @p game (a member's give()
 * called), 0 when that call gave none or @p game was never applied, and 0 for a
 * game that is not OoT or MM. Cleared at the top of every apply for a real game,
 * before its early returns. Nothing else writes it: a far-pickup credit or a
 * starting-check payout leaves it as it was, so an integration row can tell the
 * family's arrival apply from any other give of the same song. Session state
 * only, never saved.
 */
uint32_t Combo_SharedFamilies2GivenAtLastApply(GameId game);

/*
 * HELD HERE, NOW (#1169 XW14): the one ownership answer every player-facing reader
 * of a second-word family asks (both item adapters' added-song rows and both
 * check trackers' travel facts), OoTMM's has(SHARED_SONG_X).
 *
 * A reader may run while the OTHER game is live (the item view draws a game's
 * rows from its frozen shadow, combo_item_view.c PickSource), so no reader may
 * call a member's held() itself: that callback reads the live save of whichever
 * game is running. Instead each game registers a LIVE PROBE in the TU that owns
 * its save: nonzero only while that game is the running game AND its save is a
 * live file (Combo_SaveIsLiveFile on its own gameMode, the harvest's own gate).
 * At most one probe answers nonzero at a time.
 */
typedef int (*ComboSharedLiveProbeFn)(void);

/** Register @p game's live probe (NULL unregisters). Ignored for a game that is
 *  not OoT or MM. Not cleared by Combo_ClearSharedFamilyMembers: the probes come
 *  from static registrars that never run again. */
void Combo_RegisterSharedLiveProbe(GameId game, ComboSharedLiveProbeFn probe);

/** @p game's registered probe, or NULL (a row saves and puts it back). */
ComboSharedLiveProbeFn Combo_SharedLiveProbeFor(GameId game);

/**
 * #1561: first-word twin of Combo_SharedFamilies2HeldNow: `owned & armed`, OR'd
 * with, for each game whose live probe answers nonzero, the armed first-word
 * families that game's registered members say its live save holds. 0 whenever
 * Combo_SharedFamiliesArmed() is 0.
 */
uint32_t Combo_SharedFamiliesHeldNow(void);

/**
 * The armed second-word families held right now: `owned2 & armed2`, OR'd with,
 * for each game whose probe answers nonzero, the families that game's registered
 * members say its live save holds (armed ones only). Without a probe, or while
 * every probe answers 0 (a title screen, a file select, no game running), the
 * answer is the family word alone. 0 whenever Combo_SharedFamilies2Armed() is 0,
 * so a world with no shared rule frozen calls nothing.
 */
uint32_t Combo_SharedFamilies2HeldNow(void);

#ifdef __cplusplus
}
#endif

#endif // RSBS_COMMON_SHARED_RESOURCES_H
