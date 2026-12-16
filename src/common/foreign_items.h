/**
 * @file foreign_items.h
 * @brief Cross-game (foreign) item placements, their names, and the combo-level
 *        settings record (Phase 3.0 Lane C1, #392; ADR 0002; ADR 0011).
 *
 * Data surfaces behind this header:
 *
 *  1. The PLACEMENT TABLES — `gComboCtx.foreignPlacements[]` /
 *     `foreignPlacementsOoT[]` (context.h), the serialized "host check X holds
 *     foreign item Y" record, and behind them the crossing store
 *     (crossing_store.h), which is where every crossing the single-bag fill
 *     makes lives (ADR 0010 increment 3). The give paths read both through
 *     Combo_GetForeignPlacementForCheck / ...ForOoTCheck. A host save's own
 *     check table keeps a legal item of its own game — a raw RG_* never enters
 *     an MM table and a raw RI_* never enters an OoT one (ADR 0002).
 *
 *  2. NAMES — each game's engine TU registers a describer (below) that answers
 *     an item id or check id of its OWN id-space with a stable display name.
 *     src/common never sees either game's enum.
 *
 * THE PINNED POOLS ARE RETIRED (ADR 0010 increment 3, D3; lane K11). Until
 * then two hand-transcribed tables (OoT's kForeignPoolV1, MM's kForeignPoolMMV1)
 * fed two overlay passes that pinned a few items onto the other game's junk as
 * duplicate copies. Under one bag items LEAVE their origin pools: the single-bag
 * fill (combo_single_bag.h) decides which items cross and where, the O8
 * classification owner (shared_items.h) decides which items may, and nothing
 * here enumerates a pool any more.
 *
 * The give-time flow (who calls what):
 *   host give path -> Combo_GetForeignPlacementForCheck (pinned table, then the
 *   crossing store) -> Combo_RecordSharedItemCrossing (shared_items.h; durable
 *   immediately, one copy per host) -> presented with Combo_GetForeignItemName.
 *   On the next arrival in the origin game, A1's consumer
 *   (Combo_RedeemSharedItemsForGame) awards it through that game's
 *   *_ForeignItem_Give and marks it RSBS_SHARED_ITEM_REDEEMED.
 */

#ifndef RSBS_COMMON_FOREIGN_ITEMS_H
#define RSBS_COMMON_FOREIGN_ITEMS_H

#include "context.h" // SharedItem, ComboForeignPlacement, gComboCtx, RSBS_FOREIGN_PLACEMENT_CAP

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// Names for foreign items (ADR 0009 decision 3; ADR 0010 O7)
// ============================================================================
//
// (originGame, id) and (originGame, name) are the keys; a bare name is not.
// "Lens of Truth" is a real display name in BOTH id-spaces (OoT's
// RG_LENS_OF_TRUTH, MM's RI_LENS), so a name-only inverse would resolve to
// whichever game it asked first and write a WRONG ORIGIN TAG — the #356
// aliasing class, arriving through the path that rebuilds state from text on
// disk. The origin is therefore always an argument, and every lookup below is
// answered by that origin's describer alone.

/** Highest GameId the per-game registries (describers, engines) index,
 *  exclusive (GAME_NONE..GAME_MM). */
#define RSBS_FOREIGN_POOL_ORIGIN_COUNT 3u

/**
 * Display/spoiler name for a foreign item: its origin game's describer name
 * (Combo_DescribeItemName), or NULL when the origin registered no describer or
 * does not know the id. The SharedItem carries its own tag, so an OoT id is
 * never named from MM's table or vice versa. Flags are ignored on purpose: a
 * redeemed entry keeps its name.
 *
 * Before increment 3 this answered only for the pinned pool's rows, which also
 * carried an article and an arrival-toast icon; both now come from the same
 * describer (Combo_GetForeignItemArticle / Combo_GetForeignItemIconName).
 *
 * One exception (#1160): an MM bombchu pack, which a pickup credits to the shared
 * count, is named by the count it credits, "1 Bombchu", "5 Bombchus" or
 * "10 Bombchus" (OoTMM's "1 Bombchu (MM)"), with no article: MM's own name for
 * its 1-pack, "a Bombchu", read in Hyrule as a whole pack. Combo_DescribeItemName
 * keeps MM's name for the hints and the spoiler-LOAD inverse, whose text
 * generation fixes.
 */
const char* Combo_GetForeignItemName(SharedItem item);

/**
 * The article that belongs in front of Combo_GetForeignItemName's result
 * ("the ", "a ", "an " or "" — it carries its own trailing space, so
 * `article + name` needs no separator), from the origin game's describer; NULL
 * when that game registered none or does not know the id.
 *
 * A cross-game item is presented as an ORDINARY pickup of whichever game the
 * player found it in (#510), and both games build that sentence as article +
 * name; the host cannot read the origin's item table (ADR 0002), so the article
 * travels through the describer exactly as the name does. "" for a pack
 * Combo_GetForeignItemName names by its count (#1160).
 */
const char* Combo_GetForeignItemArticle(SharedItem item);

/**
 * The arrival-toast icon for an item arriving in its OWN origin game (#494):
 * that game's texture-map key, or NULL for a text-only toast (Notification::Emit
 * renders one for a null icon, the same idiom the native pickup paths use). The
 * string is the describer's static storage and outlives a toast that keeps the
 * bare pointer.
 */
const char* Combo_GetForeignItemIconName(SharedItem item);

/**
 * The inverse of Combo_GetForeignItemName, keyed on (originGame, name): the
 * lowest id in @p originGame's id-space whose describer name is @p name. Used by
 * MM's spoiler-LOAD path to rebuild a placement table from a spoiler's
 * "foreign" section without either game's header in scope — the SharedItem is
 * tagged by construction, so a raw RG_* (or RI_*) is never fabricated on the
 * far side (ADR 0002).
 *
 * TOTAL over every nameable item of that origin, independent of any frozen
 * selection, so a spoiler that was valid at generation stays readable in a
 * process that never generated (ADR 0011 decision 3.2).
 *
 * @param originGame GAME_OOT or GAME_MM (GAME_NONE is rejected)
 * @param name       the display name to look up (NULL is rejected)
 * @param outItem    receives the tagged SharedItem on a match (may be NULL)
 * @return true if that origin's describer names some id @p name.
 */
bool Combo_GetForeignItemByNameFor(uint8_t originGame, const char* name, SharedItem* outItem);

/**
 * The OoT-origin name inverse. Retained so the call sites that predate the
 * origin dimension keep their exact meaning (they all read OoT-origin names).
 * New code should use the _For form and carry the origin explicitly.
 */
bool Combo_GetForeignItemByName(const char* name, SharedItem* outItem);

// ============================================================================
// Placement table accessors (gComboCtx.foreignPlacements)
// ============================================================================

/**
 * True when the paired-world keying is satisfied: an OoT rando world was
 * generated in the live path (gComboCtx.sourceIsRando) AND it recorded its
 * settings profile digest (sharedRandoSettingsHash != 0 — Lane B's carrier
 * contract: 0 means "no profile recorded" and the worlds must not pair).
 *
 * THE POST-CONDITION, past tense: "a paired world EXISTS". Read at give time.
 * It has two siblings and reviewers must not collapse the three (ADR 0009
 * decision 2's amendment — they are three tenses of one noun):
 *
 *   Combo_ForeignPairingRequested()  -- future:  a paired world is being ASKED for
 *   Combo_ComboSettingsFrozen()      -- present: this world's rules are FROZEN
 *   Combo_ForeignPairingActive()     -- past:    a paired world EXISTS
 *
 * NONE OF THE THREE CARRIES A DIRECTION TERM (#667, 2026-09-17). OFF is a
 * paired world with zero crossings (ADR 0011 decision 2.3), so "is it paired?"
 * is answered identically in all three tenses, and the separate question "does
 * it cross anything?" is Combo_ForeignCrossingsRequested() / the frozen
 * Combo_ComboDirectionArms(). Folding direction back into any of the three
 * makes OFF read as an unpaired world, which is the MM-plays-vanilla class.
 */
bool Combo_ForeignPairingActive(void);

// ============================================================================
// Combo-level settings: the pinned value spaces (ADR 0011 decision 1.2.1)
// ============================================================================
//
// EVERY ENUMERATOR AND BIT POSITION BELOW IS ASSIGNED AN EXPLICIT NUMERIC
// LITERAL AND IS APPEND-ONLY. To remove a value, RETIRE IT IN PLACE — keep the
// literal, mark it dead, never renumber.
//
// This is stated as a rule rather than left to the implementer because the
// default C idiom (a bare sequential `enum`) gets it wrong SILENTLY, and two
// separate things break when it does:
//
//  1. A LOCAL save corruption with no netplay involved. Inserting a value
//     mid-list reassigns the meaning of direction/goal/logicRung/itemClass* in
//     every already-written formatVersion >= 1 record, so a newer binary reads
//     an old world's rules as different rules.
//  2. comboSettingsHash stops being usable as a cross-peer comparison term the
//     moment #574's identity handshake exchanges it: two peers on builds either
//     side of a renumbering compute different hashes for identical settings —
//     or, if two renumberings cancel, IDENTICAL hashes for DIFFERENT settings,
//     which is the failure mode a digest exists to prevent.
//
// Same discipline as RSBS_SHARED_RES_* (context.h, explicit = 0, = 1, = 2, ...)
// and as MM's own Options.cpp, which retires a dead option row rather than
// deleting it because RANDO_SAVE_OPTIONS is indexed by that number in every
// already-written MM rando save.

/** The ComboSettingsRecord format version this build writes and understands.
 *  Bump it when old content must be DISTINGUISHED, not merely extended (ADR
 *  0002 §4's COMBO_CONTEXT_VERSION rule, scoped to one block) — i.e. when a
 *  spare is spent by a field whose ZERO means something other than what a
 *  pre-existing record already meant, so a reader must tell "field absent" from
 *  "field zero".
 *
 *  STILL 1 AFTER #668, deliberately, and this is the test the next spender
 *  applies. `comboFlags` (byte 10, formerly spare0) was spent by a BITSET whose
 *  every clear bit reproduces the behaviour of a record written before the bit
 *  existed: shared ocarina OFF is what every world before #668 did. "Absent"
 *  and "zero" are therefore the same world, there is nothing to distinguish,
 *  and a bump would have been strictly harmful — formatVersion is
 *  canonical()[0], so every new world's comboSettingsHash would have moved and
 *  every determinism digest with it, for a setting nobody turned on. Spend
 *  `spare1` the same way ONLY if its zero is likewise the legacy behaviour. */
#define RSBS_COMBO_SETTINGS_FORMAT_VERSION 1u

// Direction. Pinned, append-only, retire-never-renumber.
// 0 is unreachable inside a formatted record: a legacy record zero-extends to
// all zeros, so if 0 meant OFF every pre-3.1 paired save would silently lose
// its crossings on the first load by a new build (context.h, decision 1.3).
#define RSBS_COMBO_DIR_OFF 1u     // paired world, zero crossings (a real, chooseable world)
#define RSBS_COMBO_DIR_FORWARD 2u // OoT-origin items into MM checks only
#define RSBS_COMBO_DIR_REVERSE 3u // MM-origin items into OoT checks only
#define RSBS_COMBO_DIR_BOTH 4u    // today's shipped behaviour; the accepted answer O2 default

// GOAL. ADR 0010 D1 owns the value LIST; ADR 0011 owns their ENCODING.
// Pinned, append-only.
#define RSBS_COMBO_GOAL_BEAT_BOTH 1u     // OOT_GOAL && MM_GOAL (OoTMM 'both'; the shipped default)
#define RSBS_COMBO_GOAL_BEAT_EITHER 2u   // OOT_GOAL || MM_GOAL (OoTMM 'any')
#define RSBS_COMBO_GOAL_TRIFORCE_HUNT 3u // one shared piece count (answer O10; OoTMM 'triforce')
// Appended 2026-09-27 (ADR 0010 D1 / ADR 0011 amendments): OoTMM's single-game
// goals. Each is ONE half's own goal alone; the other half's goal is no term
// of the expression, so the fill never has to prove it (it still places that
// half's items under the same rung). MM_GOAL keeps the coordinator's arrival
// gate: Termina is entered through OoT's crossing, so `beat-mm` still needs
// that crossing provably open. OoTMM's 'triforce3' (Triforce Quest) is NOT a
// value here: it is three NAMED shared pieces placed with their own hint
// machinery, none of which exists in either port.
#define RSBS_COMBO_GOAL_BEAT_OOT 4u // OOT_GOAL alone (OoTMM 'ganon')
#define RSBS_COMBO_GOAL_BEAT_MM 5u  // MM_GOAL alone (OoTMM 'majora')

// Logic rung. ADR 0010 §2.2's ladder; same ownership split. The trick set T is
// a PARAMETER of the rung and is deliberately NOT encoded here — it is each
// half's own authored settings, reached through the half-digests
// comboSettingsHash folds.
#define RSBS_COMBO_RUNG_NONE 1u          // base: no proof; the spoiler carries the burden
#define RSBS_COMBO_RUNG_BEATABLE 2u      // GOAL provable under the frozen trick set
#define RSBS_COMBO_RUNG_ALL_REACHABLE 3u // GOAL provable and every location reachable

/** Does @p rung claim a proof? BEATABLE and ALL_REACHABLE do; NONE, and any
 *  value outside the pinned table, do not. The question both games' Logic
 *  derivations ask (#1367): a proving rung generates each half under its
 *  Glitchless logic, the base rung under its No Logic. */
static inline bool Combo_LogicRungProves(uint8_t rung) {
    return rung == (uint8_t)RSBS_COMBO_RUNG_BEATABLE || rung == (uint8_t)RSBS_COMBO_RUNG_ALL_REACHABLE;
}

// Item classes. Pinned BIT POSITIONS, append-only: allocate the next free bit,
// never re-point an allocated one. Bits 0x0040..0x8000 are UNALLOCATED and must
// read as 0 in a formatVersion == 1 record, which is what lets a future build
// tell "class not armed" from "class did not exist yet" by the record's own
// version.
//
// A class bit is only ever a FILTER OVER CANDIDATES THAT ALREADY PASSED the six
// membership criteria (ADR 0011 decision 3.1). No bit can widen a pool past
// them — in particular no bit can readmit a #525 shared cross-game resource
// (wallet / heart / magic / ammo / hookshot), because the criteria run FIRST and
// the bitset selects among the survivors. Increment 3 may append bits; it may
// not weaken that ordering.
#define RSBS_ITEMCLASS_PROGRESSION 0x0001u    // progressive/major items
#define RSBS_ITEMCLASS_SONGS 0x0002u          //
#define RSBS_ITEMCLASS_MASKS 0x0004u          //
#define RSBS_ITEMCLASS_DUNGEON_ITEMS 0x0008u  // small/boss keys, maps, compasses
#define RSBS_ITEMCLASS_DUNGEON_REWARD 0x0010u // medallions, stones, remains
#define RSBS_ITEMCLASS_SIDEQUEST 0x0020u      // non-progression sidequest rewards

/** Every bit ALLOCATED at formatVersion 1, and the shipped default for both
 *  directions. It is the union rather than a narrower selection on purpose:
 *  today's two pools are hand-transcribed and filtered by no class at all, so
 *  any narrower default would silently narrow them the moment increment 3
 *  makes the bitset load-bearing. "Reproduce today's world exactly" is the
 *  binding constraint on every default in this file. */
#define RSBS_ITEMCLASS_ALL_V1                                                                                  \
    (RSBS_ITEMCLASS_PROGRESSION | RSBS_ITEMCLASS_SONGS | RSBS_ITEMCLASS_MASKS | RSBS_ITEMCLASS_DUNGEON_ITEMS | \
     RSBS_ITEMCLASS_DUNGEON_REWARD | RSBS_ITEMCLASS_SIDEQUEST)

// ---- comboFlags: the yes/no combo rules (record byte 10; #668) -------------
//
// Pinned BIT POSITIONS, append-only, retire-never-renumber — the same rule the
// item classes carry, and for the same two reasons (a local save re-read and
// #574's cross-peer hash). Bit 0x80 is UNALLOCATED and must read as 0.
//
// EVERY BIT IN THIS BYTE MUST HAVE "CLEAR == THE BEHAVIOUR BEFORE IT EXISTED".
// That is what let byte 10 be spent without a formatVersion bump (see
// RSBS_COMBO_SETTINGS_FORMAT_VERSION): a zero-extended legacy record, a record
// written by an older build, and a new record with the flag off are all the
// same world, so "absent" never has to be distinguished from "zero". A future
// flag whose CLEAR state would change an existing world does not belong in this
// byte at its current version — it needs the bump this one did not.

/**
 * RETIRED (#879, operator ruling 2026-10-09): RESERVED, set by nothing, read by
 * nothing. MM starts every paired world holding its Ocarina of Time, so the
 * rule's only effect was to carry that free instrument to Hyrule. No key
 * authors the bit, Combo_SharedResourceKindArmed never arms
 * RSBS_SHARED_RES_OCARINA_TIER, and an older world whose record carries the bit
 * keeps it (the fingerprint still pins it) and loads with it ignored
 * (Combo_ComboSettingsDivergenceFor). The text below is the rule as #668 had
 * it.
 *
 * ONE OCARINA ACROSS BOTH GAMES (#668; operator direction, 2026-09-16:
 * "there should be an option to have the ocarina be shared in both games").
 *
 * Set, the ocarina becomes RSBS_SHARED_RES_OCARINA_TIER — a MONOTONIC shared
 * resource on the hookshot's model (#525/#556): origin-tagged, harvested at
 * suspend, applied at the arriving game's startup entrance, never lowered by a
 * harvest. The tier is 0 none / 1 an ocarina / 2 OoT's Ocarina of Time, OoT's
 * ceiling is 2 and MM's is 1.
 *
 * THE MAPPING, stated here because it is the decision and not an implementation
 * detail:
 *   - ANY OoT ocarina gives MM its Ocarina of Time. This is the operator's
 *     direction read literally — MM has exactly one ocarina, so "shared in both
 *     games" can only mean the Fairy Ocarina counts.
 *   - MM's Ocarina of Time gives OoT the FAIRY Ocarina, not the Ocarina of
 *     Time. The shared model transports what the player HAS; it never invents a
 *     promotion. Mapping MM's single rung onto OoT's top rung would award the
 *     Door of Time's key for the price of a Termina round trip, to a player who
 *     only ever found the Fairy Ocarina — and that is the same ruling the
 *     hookshot already carries in the other direction (MM's tier-1 hookshot
 *     never becomes a longshot in OoT).
 *
 * Clear, NOTHING changes: no slot, no harvest, no apply, and a record whose
 * canonical bytes and fingerprint are exactly what they were before this bit
 * existed. That is the whole reason the default is off.
 */
#define RSBS_COMBO_FLAG_SHARED_OCARINA 0x01u

/**
 * ONE KOKIRI SWORD ACROSS BOTH GAMES (#886; operator ruling 2026-10-09 on #879:
 * the two Kokiri Swords "being the same item can be an option"). DEFAULT OFF.
 *
 * Set, OoT's Kokiri Sword and MM's Kokiri Sword are ONE item: found once, in
 * either game, and held in both. The sword becomes RSBS_SHARED_RES_KOKIRI_SWORD,
 * a MONOTONIC 0/1 shared resource on the hookshot's model: harvested at suspend,
 * applied at the arriving game's startup entrance, never lowered by a harvest.
 *
 * THE MAPPING:
 *   - OoT's Kokiri Sword (its owned-equipment bit) gives MM the Kokiri Sword
 *     when MM holds no sword at all, on B, as MM's own give puts it.
 *   - ANY sword MM holds (Kokiri, Razor or Gilded) gives OoT the Kokiri Sword's
 *     owned-equipment bit, which is all OoT's own give writes. The crossing
 *     itself carries only the Kokiri Sword: nothing crosses as a Razor or
 *     Gilded Sword, and an apply never takes a sword away (an MM apply leaves a
 *     Razor Sword alone).
 *
 * FOUND IN THE OTHER GAME (#1145): both pool swords feed the kind, so a far
 * game's sword steps the pool at its pickup and the finder holds the Kokiri
 * Sword at once (Combo_SharedResourceStepsAtPickup). MM's sword steps only while
 * the pool holds none; a later MM copy still crosses to become MM's Razor or
 * Gilded Sword (Combo_SharedPickupStepAdmitted). Locked by SharedTierPickup (K).
 *
 * THE POOLS STAY WHOLE, set or clear: OoT's RG_KOKIRI_SWORD and MM's three
 * RI_PROGRESSIVE_SWORD copies (MM's sword is a pool item since #879) are all
 * placed, and the kind's quantity policy is KEEP_ALL, so no sword is trimmed.
 * That has a cost, and it is stated here rather than hidden:
 *   - OoT's sword first: MM's pool sword is PROGRESSIVE and resolves from the
 *     sword MM holds (ConvertItem.cpp), so once OoT's sword has reached the
 *     pool (crossed, or stepped it at a pickup in Termina), MM's next sword
 *     pickup is the RAZOR Sword, the Gilded Sword comes one pickup early, and
 *     MM's last sword copy is surplus (it resolves to junk). The share promotes
 *     MM's chain by one tier.
 *   - MM's sword first: OoT already owns the Kokiri Sword when it arrives, so
 *     OoT's own Kokiri Sword pickup is a duplicate (Item_Give sets a bit that
 *     is already set).
 * Either way exactly one sword pickup of the four is spent. Trimming one copy
 * instead is the shared-quantity trim's UNEQUAL-CEILINGS case (shared_items.h):
 * OoT's sword reaches tier 1 and MM's chain tier 3, so drop OoT's copy and
 * OoT's engine never assumes its sword; drop one of MM's and MM's engine never
 * reaches the Gilded Sword. Such a family is kept whole and costs (sum - budget)
 * dead pickups, which is this one. Locked by SharedKokiriSword legs (6) and (7).
 *
 * Clear, NOTHING changes: no slot, no harvest, no apply, and a record whose
 * canonical bytes and fingerprint are exactly what they were before this bit
 * existed.
 */
#define RSBS_COMBO_FLAG_SHARED_KOKIRI_SWORD 0x02u

/**
 * ONE SHUFFLE OCARINA BUTTONS FOR THE PAIR (#1369; operator ruling 2026-11-02, a
 * deliberate divergence from OoTMM, whose sharedOcarinaButtons stays inert unless
 * both games shuffle the buttons). NO KEY AUTHORS IT: the creation event sets it
 * (Combo_ComboItemRulesApplyCreationShuffles) exactly when the Shared Ocarina
 * Buttons rule freezes on AND at least one game shuffles its buttons, and the
 * frozen bit then makes each game shuffle them (Combo_ComboSharedShuffleCoupled).
 *
 * WHY A MARKER AND NOT THE RULE BIT ALONE. Worlds created before this ruling
 * hold RSBS_XITEM_SHARED_OCARINA_BUTTONS with one game shuffling and the other
 * holding all five buttons from creation. Coupling those on load would make the
 * second game's five creation buttons shared items nobody found. The marker is
 * what tells a coupled world from one of those, so a world written before it
 * keeps the inert-unless-both behaviour it was generated under.
 *
 * Clear (every world before #1369, and every world without the rule or without
 * a button shuffle), NOTHING changes: the canonical bytes and the fingerprint
 * are exactly what they were. A session never resolves it; every compare reads it
 * as the file decided it (Combo_ComboSettingsDivergenceForEx), and the
 * fingerprint pins it.
 */
#define RSBS_COMBO_FLAG_COUPLED_OCARINA_BUTTONS 0x04u

/**
 * ONE DEKU STICK BAG / ONE DEKU NUT BAG FOR THE PAIR (#1652; operator ruling
 * 2026-11-15, option A: the bag shuffles gate BOTH games). NO KEY AUTHORS THEM:
 * the paired creation sets each exactly when Ocarina of Time's own option
 * (RSK_SHUFFLE_DEKU_STICK_BAG, RSK_SHUFFLE_DEKU_NUT_BAG) is on
 * (Combo_ComboSettingsApplyCreationBagShuffles), so Majora's Mask can read the
 * pair's answer (Combo_ComboStickBagShuffled, Combo_ComboNutBagShuffled) at its
 * own file creation and inside its logic with no OoT seed context loaded.
 *
 * Clear (every world before #1652, and every world with the shuffle off),
 * NOTHING changes: the canonical bytes and the fingerprint are exactly what they
 * were. Set, the fingerprint moves with it (OoT's settings hash already differs
 * for such a world). A session never resolves them; every compare reads them as
 * the file decided (Combo_ComboSettingsDivergenceForEx2), like the
 * coupled-buttons marker.
 */
#define RSBS_COMBO_FLAG_SHUFFLED_STICK_BAG 0x08u
#define RSBS_COMBO_FLAG_SHUFFLED_NUT_BAG 0x10u

/**
 * ONE CHILD'S WALLET / ONE BOMBCHU BAG FOR THE PAIR (#1702; operator ruling
 * 2026-11-17, following #1652's staging: the two shuffles gate BOTH games). NO
 * KEY AUTHORS THEM: the paired creation sets the wallet bit exactly when Ocarina
 * of Time's Shuffle Child's Wallet (RSK_SHUFFLE_CHILD_WALLET) is on, and the bag
 * bit exactly when its Bombchu Bag option (RSK_BOMBCHU_BAG) is not None
 * (Combo_ComboSettingsApplyCreationWalletChuShuffles), so Majora's Mask can read
 * the pair's answer (Combo_ComboChildWalletShuffled,
 * Combo_ComboBombchuBagShuffled) with no OoT seed context loaded.
 *
 * Clear (every world before #1702, and every world with both options off),
 * NOTHING changes: the canonical bytes and the fingerprint are exactly what they
 * were. Set, the fingerprint moves with it. A session never resolves them; every
 * compare reads them as the file decided (Combo_ComboSettingsDivergenceForEx2),
 * like the bag bits above.
 */
#define RSBS_COMBO_FLAG_SHUFFLED_CHILD_WALLET 0x20u
#define RSBS_COMBO_FLAG_SHUFFLED_BOMBCHU_BAG 0x40u

/**
 * THE SHARED BOMBCHU BAG MARKER (#1702 stage C2, allocated in C8): the last bit
 * of the byte, the creation-derived "this file shares one Bombchu Bag (and its
 * levels) between the two games". C2 reserved it outside both masks so every
 * pre-C8 build refuses a frozen 0x80 at RSBS_COMBO_DIVERGE_COMBO_FLAGS (it is an
 * unallocated bit there, which the session compare never copies from the file)
 * instead of playing the file with the bag split. Stage C8 allocates it in
 * RSBS_COMBO_FLAGS_ALL_V1 and RSBS_COMBO_FLAGS_CREATION_DERIVED with its writer
 * (Combo_ComboBombchuBagSharedFlagFor: OoT's Bombchu Bag not None and Shared
 * Bombchu on, so it never stands without RSBS_COMBO_FLAG_SHUFFLED_BOMBCHU_BAG,
 * which Combo_ComboChuBagRecordInconsistent enforces at every compare). Its one
 * reader is Combo_ComboBombchuBagShared. With the bit clear the byte, the
 * canonical bytes and the fingerprint are what they were. comboFlags has no
 * other free bit, so every later marker of this kind is a second-word derived
 * bit (RSBS_XITEM2_DERIVED).
 */
#define RSBS_COMBO_FLAG_SHARED_BOMBCHU_BAG 0x80u

/** The comboFlags bits no key authors: the creation derives them, and every
 *  session compare takes them from the file. */
#define RSBS_COMBO_FLAGS_CREATION_DERIVED                                                                              \
    (RSBS_COMBO_FLAG_COUPLED_OCARINA_BUTTONS | RSBS_COMBO_FLAG_SHUFFLED_STICK_BAG | RSBS_COMBO_FLAG_SHUFFLED_NUT_BAG | \
     RSBS_COMBO_FLAG_SHUFFLED_CHILD_WALLET | RSBS_COMBO_FLAG_SHUFFLED_BOMBCHU_BAG |                                    \
     RSBS_COMBO_FLAG_SHARED_BOMBCHU_BAG)

/** Every comboFlags bit ALLOCATED at formatVersion 1. The shipped default is 0
 *  — "reproduce today's world exactly" is the binding constraint on every
 *  default in this file, and every flag here changes a world. */
#define RSBS_COMBO_FLAGS_ALL_V1                                                                                       \
    (RSBS_COMBO_FLAG_SHARED_OCARINA | RSBS_COMBO_FLAG_SHARED_KOKIRI_SWORD | RSBS_COMBO_FLAG_COUPLED_OCARINA_BUTTONS | \
     RSBS_COMBO_FLAG_SHUFFLED_STICK_BAG | RSBS_COMBO_FLAG_SHUFFLED_NUT_BAG | RSBS_COMBO_FLAG_SHUFFLED_CHILD_WALLET |  \
     RSBS_COMBO_FLAG_SHUFFLED_BOMBCHU_BAG | RSBS_COMBO_FLAG_SHARED_BOMBCHU_BAG)

// The pinning lock. A renumbering is a RED BUILD rather than a silently
// re-read save — the same shape RSBS_SHARED_RES_* carries, and the reason
// decision 1.2.1 is a BLOCKER finding's disposition rather than a style note.
RSBS_CTX_STATIC_ASSERT(RSBS_COMBO_DIR_OFF == 1u && RSBS_COMBO_DIR_FORWARD == 2u && RSBS_COMBO_DIR_REVERSE == 3u &&
                           RSBS_COMBO_DIR_BOTH == 4u,
                       "RSBS_COMBO_DIR_* values are .redsave format: pinned, append-only, "
                       "retire-never-renumber (ADR 0011 decision 1.2.1)");
RSBS_CTX_STATIC_ASSERT(RSBS_COMBO_GOAL_BEAT_BOTH == 1u && RSBS_COMBO_GOAL_BEAT_EITHER == 2u &&
                           RSBS_COMBO_GOAL_TRIFORCE_HUNT == 3u && RSBS_COMBO_GOAL_BEAT_OOT == 4u &&
                           RSBS_COMBO_GOAL_BEAT_MM == 5u,
                       "RSBS_COMBO_GOAL_* values are .redsave format: pinned, append-only, "
                       "retire-never-renumber (ADR 0011 decision 1.2.1)");
RSBS_CTX_STATIC_ASSERT(RSBS_COMBO_RUNG_NONE == 1u && RSBS_COMBO_RUNG_BEATABLE == 2u &&
                           RSBS_COMBO_RUNG_ALL_REACHABLE == 3u,
                       "RSBS_COMBO_RUNG_* values are .redsave format: pinned, append-only, "
                       "retire-never-renumber (ADR 0011 decision 1.2.1)");
RSBS_CTX_STATIC_ASSERT(RSBS_ITEMCLASS_PROGRESSION == 0x0001u && RSBS_ITEMCLASS_SONGS == 0x0002u &&
                           RSBS_ITEMCLASS_MASKS == 0x0004u && RSBS_ITEMCLASS_DUNGEON_ITEMS == 0x0008u &&
                           RSBS_ITEMCLASS_DUNGEON_REWARD == 0x0010u && RSBS_ITEMCLASS_SIDEQUEST == 0x0020u &&
                           RSBS_ITEMCLASS_ALL_V1 == 0x003Fu,
                       "RSBS_ITEMCLASS_* bit positions are .redsave format: pinned, append-only, "
                       "allocate the next free bit and never re-point an allocated one (ADR 0011 "
                       "decision 1.2.1)");
RSBS_CTX_STATIC_ASSERT(RSBS_COMBO_FLAG_SHARED_OCARINA == 0x01u && RSBS_COMBO_FLAG_SHARED_KOKIRI_SWORD == 0x02u &&
                           RSBS_COMBO_FLAG_COUPLED_OCARINA_BUTTONS == 0x04u &&
                           RSBS_COMBO_FLAG_SHUFFLED_STICK_BAG == 0x08u && RSBS_COMBO_FLAG_SHUFFLED_NUT_BAG == 0x10u &&
                           RSBS_COMBO_FLAG_SHUFFLED_CHILD_WALLET == 0x20u &&
                           RSBS_COMBO_FLAG_SHUFFLED_BOMBCHU_BAG == 0x40u &&
                           RSBS_COMBO_FLAG_SHARED_BOMBCHU_BAG == 0x80u && RSBS_COMBO_FLAGS_ALL_V1 == 0xFFu,
                       "RSBS_COMBO_FLAG_* bit positions are .redsave format: pinned, append-only, "
                       "allocate the next free bit and never re-point an allocated one (ADR 0011 "
                       "decision 1.2.1, amended 2026-09-16 for #668, 2026-10-10 for #886, 2026-11-02 for #1369, "
                       "2026-11-16 for #1652, 2026-11-19 for #1702 and 2026-12-15 for #1702 C8)");
RSBS_CTX_STATIC_ASSERT((RSBS_COMBO_FLAG_SHARED_BOMBCHU_BAG & RSBS_COMBO_FLAGS_ALL_V1) != 0u &&
                           (RSBS_COMBO_FLAG_SHARED_BOMBCHU_BAG & RSBS_COMBO_FLAGS_CREATION_DERIVED) != 0u &&
                           RSBS_COMBO_FLAGS_CREATION_DERIVED == 0xFCu,
                       "#1702 C8: comboFlags 0x80, the Shared Bombchu Bag marker, is allocated and creation-derived "
                       "(no key authors it; every session compare takes it from the file)");

// ============================================================================
// The cross-game ITEM RULES (#976, epic #975 P1): ComboItemRulesRecord's value
// spaces. PINNED, APPEND-ONLY, retire-never-renumber, like every table above.
// ============================================================================
//
// One bit per OoTMM rule, at a position chosen once. Every bit's CLEAR state is
// today's world, so every default is 0 and an all-clear record is the legacy
// record byte for byte (its canonical bytes and fingerprint do not move).
//
// THREE KINDS OF BIT, and the difference is what the bit DOES:
//   - A SHARED rule (RSBS_XITEM_SHARED_*): the two games' copies of one item are
//     ONE item. The bag replaces both games' rows with ONE shared-pair row that
//     both solvers credit (combo_logic.h, THE SHARED PAIR), the player holds it in
//     both games once either copy is found (shared_resources.h, THE OR
//     DISCIPLINE), and its bit position is also its FAMILY bit in
//     gComboCtx.sharedFamilyOwned. RSBS_XITEM_FAMILY_MASK is the set of them.
//   - An EXTENSION rule (*_MASK_OOT / *_MASK_MM): the other game's mask is added
//     to this game as a NATIVE item of the host game (epic design rule 3). It is
//     not a family; the host solver owns its logic.
//   - A SHARED EXTENSION (RSBS_XITEM_SHARED_BLAST ... _SPOOKY): an extension's
//     added copy and the host-native copy are one family. REQUIRES its extension
//     bit: a record with the shared bit and not the extension is not a world
//     anything can build (Combo_ComboItemRulesValid refuses it).
//
// #969's Bunny Hood speed in Hyrule rides RSBS_XITEM_SHARED_BUNNY (operator
// ruling 2026-10-18, epic #975 decision 2): there is no separate bit.
// #970's bottles get ONE bit and are NOT a family (not in RSBS_XITEM_FAMILY_MASK):
// what the rule shares is the bottle COUNT, a capacity tier
// (RSBS_SHARED_RES_BOTTLE_COUNT, context.h), while each bottle's contents stay
// its own game's.
//
// Bit 31 is never allocated: a future tier-4 key stores the bitset in an int32.

// The five masks both games have (OoTMM sharedMask*), shared-pair families
// (#978): OoT's RG_GORON_MASK, RG_ZORA_MASK, RG_BUNNY_HOOD, RG_KEATON_MASK and
// RG_MASK_OF_TRUTH, MM's RI_MASK_GORON ... RI_MASK_TRUTH, each registered by its
// game, each authored by its own Cross-Game Rules row.
#define RSBS_XITEM_SHARED_GORON 0x00000001u
#define RSBS_XITEM_SHARED_ZORA 0x00000002u
#define RSBS_XITEM_SHARED_BUNNY 0x00000004u // #969 rides this bit
#define RSBS_XITEM_SHARED_KEATON 0x00000008u
#define RSBS_XITEM_SHARED_TRUTH 0x00000010u
// MM masks added to OoT (OoTMM blastMaskOot, stoneMaskOot, kamaroMaskOot).
#define RSBS_XITEM_BLAST_MASK_OOT 0x00000020u
#define RSBS_XITEM_STONE_MASK_OOT 0x00000040u
#define RSBS_XITEM_KAMARO_MASK_OOT 0x00000080u
// OoT masks added to MM (OoTMM gerudoMaskMm, skullMaskMm, spookyMaskMm).
#define RSBS_XITEM_GERUDO_MASK_MM 0x00000100u
#define RSBS_XITEM_SKULL_MASK_MM 0x00000200u
#define RSBS_XITEM_SPOOKY_MASK_MM 0x00000400u
// The six shared extensions (OoTMM sharedMaskBlast ... sharedMaskSpooky), each
// requiring the extension five or six bits below it.
#define RSBS_XITEM_SHARED_BLAST 0x00000800u
#define RSBS_XITEM_SHARED_STONE 0x00001000u
#define RSBS_XITEM_SHARED_KAMARO 0x00002000u
#define RSBS_XITEM_SHARED_GERUDO 0x00004000u
#define RSBS_XITEM_SHARED_SKULL 0x00008000u
#define RSBS_XITEM_SHARED_SPOOKY 0x00010000u
// #968: the three magic arrows (OoTMM sharedMagicArrowFire/Ice/Light), three
// shared-pair families: OoT's RG_FIRE_ARROWS, RG_ICE_ARROWS and RG_LIGHT_ARROWS,
// MM's RI_ARROW_FIRE, RI_ARROW_ICE and RI_ARROW_LIGHT, each registered by its
// game, each authored by its own Cross-Game Rules row.
#define RSBS_XITEM_SHARED_ARROW_FIRE 0x00020000u
#define RSBS_XITEM_SHARED_ARROW_ICE 0x00040000u
#define RSBS_XITEM_SHARED_ARROW_LIGHT 0x00080000u
// #970: shared bottles. The bottle COUNT (unlocked bottle slots) is one shared
// tier up to OoT's four slots (RSBS_SHARED_RES_BOTTLE_COUNT); contents stay per
// game. Not a family: no member is registered at this bit. OoTMM's sharedBottles
// differs on purpose (six shared bottles, contents included; PR #1094).
#define RSBS_XITEM_SHARED_BOTTLES 0x00100000u
// #1065: the Lens of Truth (OoTMM sharedLens), a shared-pair family: OoT's
// RG_LENS_OF_TRUTH and MM's RI_LENS, each registered by its game.
#define RSBS_XITEM_SHARED_LENS 0x00200000u
// #1066: Epona's Song and the Song of Storms (OoTMM sharedSongEpona,
// sharedSongStorms), two shared-pair families: OoT's RG_EPONAS_SONG and
// RG_SONG_OF_STORMS, MM's RI_SONG_EPONA and RI_SONG_STORMS, each registered by
// its game. A song is its quest bit in both games (the ocarina's playable set is
// built from the quest bits alone), so the shared grant teaches it.
#define RSBS_XITEM_SHARED_SONG_EPONA 0x00400000u
#define RSBS_XITEM_SHARED_SONG_STORMS 0x00800000u
// #1067: shared ocarina buttons (OoTMM sharedOcarinaButtons). ONE rule over FIVE
// pairs, one per button: the A buttons (the family at this bit) and the four C
// buttons (the families at RSBS_XFAMILY_SLOT_OCARINA_C_* below).
#define RSBS_XITEM_SHARED_OCARINA_BUTTONS 0x01000000u
// #1068: shared shields (OoTMM sharedShields). ONE rule over TWO pairs: OoT's
// Hylian Shield with MM's Hero's Shield (the family at this bit), and the two
// Mirror Shields (the family at RSBS_XFAMILY_SLOT_MIRROR_SHIELD below).
#define RSBS_XITEM_SHARED_SHIELDS 0x02000000u
// #1069: the Song of Time (OoTMM sharedSongTime), a shared-pair family: OoT's
// RG_SONG_OF_TIME and MM's RI_SONG_TIME, each registered by its game. A song is
// its quest bit in both games, so the shared grant teaches it. With it on, MM's
// paired start drops the song (Rando::Foreign::PairedStartingItemsForWorld) and
// the moon crash is a New Cycle (MM_Rando_FrozenMoonCrash).
#define RSBS_XITEM_SHARED_SONG_TIME 0x04000000u
// #1369: swim (operator ruling 2026-11-02; OoTMM's bronzeScale with sharedScales,
// as one Cross-Game Rules row), a shared-pair family: OoT's standalone
// RG_BRONZE_SCALE and MM's RI_ABILITY_SWIM, each registered by its game.
// SHUFFLE-GATED (RSBS_XITEM_SHUFFLE_GATED below): its key ships ON, but the
// creation freezes the bit only while at least one game shuffles swim, so a
// world nobody shuffles swim in keeps its all-clear record and its fingerprint.
// Frozen on, it also makes ONE Shuffle Swim for the pair: swim is shuffled in
// both games (Combo_ComboSharedShuffleCoupled), and OoT's Progressive Scale
// gives silver and gold only, its bronze tier being the standalone row.
#define RSBS_XITEM_SHARED_SWIM 0x08000000u

/** The SHUFFLE-GATED rules (#1369): a key authors the rule, but the creation
 *  freezes the bit only while some game shuffles the rule's item
 *  (Combo_ComboItemRulesApplyCreationShuffles). Combo_ResolveComboItemRules never
 *  sets one (a session cannot see the shuffles), and every compare reads one as
 *  the file decided it, against its key (Combo_ComboItemRulesLiveForFile): a key
 *  on beside a file that froze the bit off is the rule inert at creation, not a
 *  divergence. */
#define RSBS_XITEM_SHUFFLE_GATED (RSBS_XITEM_SHARED_SWIM)

/** The FAMILY SLOT of the shared-shields rule's second pair, the two Mirror
 *  Shields: a bit of gComboCtx.sharedFamilyOwned that no rule can ever occupy
 *  (bit 31 is never allocated to a rule, so it is free in the ownership bitset).
 *  Armed exactly when RSBS_XITEM_SHARED_SHIELDS is (Combo_SharedFamiliesArmed). */
#define RSBS_XFAMILY_SLOT_MIRROR_SHIELD 0x80000000u

/** The FAMILY SLOTS of the shared-ocarina-buttons rule's four C-button pairs
 *  (#1067). Each is the sharedFamilyOwned bit of an EXTENSION rule
 *  (RSBS_XITEM_BLAST_MASK_OOT .. RSBS_XITEM_GERUDO_MASK_MM): an extension is
 *  pinned as NOT a family (its family is its RSBS_XITEM_SHARED_* bit), so its bit
 *  of the ownership bitset can never be anything else's, and five pairs cost one
 *  rule bit instead of five. Armed exactly when RSBS_XITEM_SHARED_OCARINA_BUTTONS
 *  is (Combo_SharedFamiliesArmed). */
#define RSBS_XFAMILY_SLOT_OCARINA_C_UP 0x00000020u
#define RSBS_XFAMILY_SLOT_OCARINA_C_DOWN 0x00000040u
#define RSBS_XFAMILY_SLOT_OCARINA_C_LEFT 0x00000080u
#define RSBS_XFAMILY_SLOT_OCARINA_C_RIGHT 0x00000100u

/** #1702 C1: the PAIR'S POSSESSION of the Child's Wallet and of the Bombchu Bag,
 *  two family slots that belong to no rule. Each is the sharedFamilyOwned bit of
 *  an EXTENSION rule (RSBS_XITEM_SKULL_MASK_MM, RSBS_XITEM_SPOOKY_MASK_MM), the
 *  C-button precedent above: an extension is pinned as never a family, so its bit
 *  of the ownership bitset can be nothing else's. Not in the second family word,
 *  whose every family bit IS its rule bit (RSBS_XITEM2_FAMILY_MASK), so a
 *  non-rule slot there would take the next second-word rule's bit (#1767 took
 *  0x4000 and 0x8000 for the Shared Sun's and Saria's Songs).
 *  ARMED (Combo_SharedPossessionArmed, shared_resources.h) since #1702 C2 only by
 *  the FROZEN Shared Child's Wallet rule (RSBS_XITEM2_SHARED_CHILD_WALLET) for
 *  CHILD_WALLET, and by NOTHING for BOMBCHU_BAG: never by comboFlags 0x20 / 0x40,
 *  which stay creation-derived records of OoT's own shuffles with no reader in
 *  shared_resources.c (stage C1 armed from them; released files therefore disarm,
 *  which no play path observes). Combo_SharedFamiliesArmed never returns them, so
 *  the item-id paths (the far-pickup credit, the shared bag pairs, the name tags)
 *  never see them, and a file frozen without the rule never writes them. The
 *  BOMBCHU_BAG slot stays allocated (its bit is .redsave format; never re-point
 *  it), but its only transport from stage C7 on is a tier kind. */
#define RSBS_XFAMILY_SLOT_CHILD_WALLET 0x00000200u
#define RSBS_XFAMILY_SLOT_BOMBCHU_BAG 0x00000400u
/** Both possession slots (#1702 C1). */
#define RSBS_XFAMILY_SLOTS_POSSESSION (RSBS_XFAMILY_SLOT_CHILD_WALLET | RSBS_XFAMILY_SLOT_BOMBCHU_BAG)

/** Every RSBS_XITEM_* bit ALLOCATED by this build. A frozen record holding any
 *  other bit was written by a later build (Combo_ComboItemRulesValid). */
#define RSBS_XITEM_ALL_V1                                                                                  \
    (0x001FFFFFu | RSBS_XITEM_SHARED_LENS | RSBS_XITEM_SHARED_SONG_EPONA | RSBS_XITEM_SHARED_SONG_STORMS | \
     RSBS_XITEM_SHARED_OCARINA_BUTTONS | RSBS_XITEM_SHARED_SHIELDS | RSBS_XITEM_SHARED_SONG_TIME |         \
     RSBS_XITEM_SHARED_SWIM)

/** The bits that are SHARED-PAIR FAMILIES: the bit is both the rule and the
 *  family's bit in gComboCtx.sharedFamilyOwned. */
#define RSBS_XITEM_FAMILY_MASK                                                                                      \
    (RSBS_XITEM_SHARED_GORON | RSBS_XITEM_SHARED_ZORA | RSBS_XITEM_SHARED_BUNNY | RSBS_XITEM_SHARED_KEATON |        \
     RSBS_XITEM_SHARED_TRUTH | RSBS_XITEM_SHARED_BLAST | RSBS_XITEM_SHARED_STONE | RSBS_XITEM_SHARED_KAMARO |       \
     RSBS_XITEM_SHARED_GERUDO | RSBS_XITEM_SHARED_SKULL | RSBS_XITEM_SHARED_SPOOKY | RSBS_XITEM_SHARED_ARROW_FIRE | \
     RSBS_XITEM_SHARED_ARROW_ICE | RSBS_XITEM_SHARED_ARROW_LIGHT | RSBS_XITEM_SHARED_LENS |                         \
     RSBS_XITEM_SHARED_SONG_EPONA | RSBS_XITEM_SHARED_SONG_STORMS | RSBS_XITEM_SHARED_OCARINA_BUTTONS |             \
     RSBS_XITEM_SHARED_SHIELDS | RSBS_XITEM_SHARED_SONG_TIME | RSBS_XITEM_SHARED_SWIM)

/** The FAMILY SLOTS that are not family rule bits: a rule with more than one
 *  pair (#1068's two shields, #1067's five buttons) owns its first pair at its
 *  own bit and each further pair at one of these, and #1702's two possession
 *  slots, which no rule owns, sit at two more. Pinned, append-only,
 *  .redsave format (bits of gComboCtx.sharedFamilyOwned); never an
 *  RSBS_XITEM_FAMILY_MASK bit: either a bit no rule occupies (bit 31) or the
 *  bit of an EXTENSION rule, which is pinned as never a family.
 *  NO EXTENSION BIT IS LEFT: #1702's two slots took the last two. The next extra
 *  slot needs one of the free first-word rule bits 28 to 30 (and then that bit
 *  can never become a rule), or an extra-slot mechanism in the second word,
 *  which has none today (every family bit there is its rule bit). */
#define RSBS_XFAMILY_SLOTS_EXTRA                                                                           \
    (RSBS_XFAMILY_SLOT_MIRROR_SHIELD | RSBS_XFAMILY_SLOT_OCARINA_C_UP | RSBS_XFAMILY_SLOT_OCARINA_C_DOWN | \
     RSBS_XFAMILY_SLOT_OCARINA_C_LEFT | RSBS_XFAMILY_SLOT_OCARINA_C_RIGHT | RSBS_XFAMILY_SLOTS_POSSESSION)
/** Every family slot: a family rule's own bit or an extra slot. */
#define RSBS_XFAMILY_SLOTS_ALL (RSBS_XITEM_FAMILY_MASK | RSBS_XFAMILY_SLOTS_EXTRA)

/** How many family bit positions there are (one per bit of the u32). */
#define RSBS_XITEM_BIT_COUNT 32u

/**
 * The Blast Mask's cooldown (OoTMM blastMaskCooldown). Read by MM, and by OoT
 * when RSBS_XITEM_BLAST_MASK_OOT is on (epic P4). DEFAULT is 0, so an all-clear
 * record is today's MM; its frame count is the consumer's (MM's own vanilla
 * cooldown), never stated here.
 */
#define RSBS_BLAST_COOLDOWN_DEFAULT 0u
#define RSBS_BLAST_COOLDOWN_INSTANT 1u
#define RSBS_BLAST_COOLDOWN_VERY_SHORT 2u
#define RSBS_BLAST_COOLDOWN_SHORT 3u
#define RSBS_BLAST_COOLDOWN_LONG 4u
#define RSBS_BLAST_COOLDOWN_VERY_LONG 5u
#define RSBS_BLAST_COOLDOWN_MAX RSBS_BLAST_COOLDOWN_VERY_LONG

RSBS_CTX_STATIC_ASSERT(
    RSBS_XITEM_SHARED_GORON == 0x1u && RSBS_XITEM_SHARED_TRUTH == 0x10u && RSBS_XITEM_BLAST_MASK_OOT == 0x20u &&
        RSBS_XITEM_SPOOKY_MASK_MM == 0x400u && RSBS_XITEM_SHARED_BLAST == 0x800u &&
        RSBS_XITEM_SHARED_SPOOKY == 0x10000u && RSBS_XITEM_SHARED_ARROW_FIRE == 0x20000u &&
        RSBS_XITEM_SHARED_ARROW_LIGHT == 0x80000u && RSBS_XITEM_SHARED_BOTTLES == 0x100000u &&
        RSBS_XITEM_SHARED_LENS == 0x200000u && RSBS_XITEM_SHARED_SONG_EPONA == 0x400000u &&
        RSBS_XITEM_SHARED_SONG_STORMS == 0x800000u && RSBS_XITEM_SHARED_OCARINA_BUTTONS == 0x01000000u &&
        RSBS_XITEM_SHARED_SHIELDS == 0x02000000u && RSBS_XITEM_SHARED_SONG_TIME == 0x04000000u &&
        RSBS_XITEM_SHARED_SWIM == 0x08000000u && RSBS_XITEM_ALL_V1 == 0x0FFFFFFFu &&
        (RSBS_XITEM_FAMILY_MASK & ~RSBS_XITEM_ALL_V1) == 0u &&
        (RSBS_XITEM_SHUFFLE_GATED & ~RSBS_XITEM_FAMILY_MASK) == 0u && (RSBS_XITEM_ALL_V1 & 0x80000000u) == 0u &&
        RSBS_XFAMILY_SLOT_MIRROR_SHIELD == 0x80000000u && (RSBS_XITEM_ALL_V1 & RSBS_XFAMILY_SLOT_MIRROR_SHIELD) == 0u &&
        RSBS_XFAMILY_SLOT_OCARINA_C_UP == 0x20u && RSBS_XFAMILY_SLOT_OCARINA_C_DOWN == 0x40u &&
        RSBS_XFAMILY_SLOT_OCARINA_C_LEFT == 0x80u && RSBS_XFAMILY_SLOT_OCARINA_C_RIGHT == 0x100u &&
        (RSBS_XFAMILY_SLOTS_EXTRA & RSBS_XITEM_FAMILY_MASK) == 0u &&
        ((RSBS_XFAMILY_SLOTS_EXTRA & ~RSBS_XFAMILY_SLOT_MIRROR_SHIELD) &
         ~(RSBS_XITEM_BLAST_MASK_OOT | RSBS_XITEM_STONE_MASK_OOT | RSBS_XITEM_KAMARO_MASK_OOT |
           RSBS_XITEM_GERUDO_MASK_MM | RSBS_XITEM_SKULL_MASK_MM | RSBS_XITEM_SPOOKY_MASK_MM)) == 0u,
    "RSBS_XITEM_* bit positions and the extra family slots are .redsave format: pinned, append-only, allocate the "
    "next free bit and never re-point an allocated one; an extra slot is bit 31 or an extension rule's bit, never a "
    "family's (ADR 0011's 2026-10-18 amendment, #976, #1065, #1066, #1067, #1068, #1069, #1369)");
RSBS_CTX_STATIC_ASSERT(
    RSBS_XFAMILY_SLOT_CHILD_WALLET == 0x200u && RSBS_XFAMILY_SLOT_BOMBCHU_BAG == 0x400u &&
        RSBS_XFAMILY_SLOT_CHILD_WALLET == RSBS_XITEM_SKULL_MASK_MM &&
        RSBS_XFAMILY_SLOT_BOMBCHU_BAG == RSBS_XITEM_SPOOKY_MASK_MM &&
        (RSBS_XFAMILY_SLOTS_POSSESSION & RSBS_XITEM_FAMILY_MASK) == 0u &&
        (RSBS_XFAMILY_SLOTS_POSSESSION & RSBS_XITEM_SHUFFLE_GATED) == 0u &&
        (RSBS_XFAMILY_SLOTS_POSSESSION &
         (RSBS_XFAMILY_SLOT_MIRROR_SHIELD | RSBS_XFAMILY_SLOT_OCARINA_C_UP | RSBS_XFAMILY_SLOT_OCARINA_C_DOWN |
          RSBS_XFAMILY_SLOT_OCARINA_C_LEFT | RSBS_XFAMILY_SLOT_OCARINA_C_RIGHT)) == 0u &&
        (RSBS_XFAMILY_SLOTS_EXTRA & RSBS_XFAMILY_SLOTS_POSSESSION) == RSBS_XFAMILY_SLOTS_POSSESSION &&
        (RSBS_XFAMILY_SLOTS_POSSESSION & 0x70000000u) == 0u,
    "#1702 C1: the two possession slots are pinned at the Skull and Spooky Mask (MM) extension bits, never a "
    "family rule's bit, a shuffle-gated rule's, another extra slot's or one of the free rule bits 28-30");
RSBS_CTX_STATIC_ASSERT(RSBS_BLAST_COOLDOWN_DEFAULT == 0u && RSBS_BLAST_COOLDOWN_INSTANT == 1u &&
                           RSBS_BLAST_COOLDOWN_VERY_LONG == 5u,
                       "RSBS_BLAST_COOLDOWN_* values are .redsave format: pinned, append-only, and DEFAULT stays 0 "
                       "so an all-clear record is today's world");

/** The extension bit a SHARED EXTENSION bit requires, or 0 for every other bit
 *  (a plain shared rule, an extension itself, an unallocated bit). */
uint32_t Combo_ComboItemRuleRequires(uint32_t bit);

/** A short name for ONE RSBS_XITEM_* bit ("sharedGoronMask", ...), or
 *  "(unknown)" for an unallocated bit or a mask with more than one bit set. */
const char* Combo_ComboItemRuleName(uint32_t bit);

/** Fill @p out with the SHIPPED DEFAULTS: every rule off, the default cooldown,
 *  zero spares. That is today's world and what a legacy record holds. */
void Combo_ComboItemRulesDefaults(ComboItemRulesRecord* out);

/**
 * Could a world be built from @p rec? True iff every set bit is allocated
 * (RSBS_XITEM_ALL_V1), every shared extension's extension bit is set too, the
 * cooldown is inside its pinned space and the spares are zero. NULL is the
 * defaults, which are valid.
 */
bool Combo_ComboItemRulesValid(const ComboItemRulesRecord* rec);

/**
 * The session's RESOLVED item rules: what a creation event would freeze now and
 * what an arrival or a load compares the frozen record against (the
 * one-resolver discipline Combo_ResolveComboSettings states).
 *
 * A rule is authored by its Cross-Game Rules row's tier-4 key, which comes
 * with the phase that gives the rule its behaviour (epic #975 P2 on: #1068's
 * Shared Shields and #1065's Shared Lens of Truth today; combo_settings_view.h,
 * Combo_ComboItemRulesAuthored). This reads those keys and nothing else
 * (Combo_ComboSettingResolved, the shipped default when unset or out of space);
 * with none set it is the shipped defaults, every rule off. A rule no key
 * authors yet is never on here, so a file written by a later build with such a
 * rule on is REFUSED at load and at arrival, by name
 * (RSBS_COMBO_DIVERGE_CROSS_ITEM_FLAGS): this build cannot honour the rule, and
 * under one-game semantics playing that file as if the rule were off is
 * corruption, not choice. A keyed rule that diverges is restored from the file
 * instead (frozen wins at load, #781).
 *
 * #979: a shared extension (RSBS_XITEM_SHARED_BLAST ...) whose extension key is
 * off resolves off (OoTMM's `cond`), and the cooldown byte is the Blast Mask
 * Cooldown key's (COMBO_SETTING_BLAST_MASK_COOLDOWN), so the result is always a
 * record Combo_ComboItemRulesValid accepts.
 */
void Combo_ResolveComboItemRules(ComboItemRulesRecord* out);

/** The FROZEN record's crossItemFlags, or 0 while nothing is frozen. Never a
 *  CVar: after creation the rules are identity. */
uint32_t Combo_ComboCrossItemFlags(void);

/** Is the single RSBS_XITEM_* rule @p bit frozen ON? False while unfrozen. */
bool Combo_ComboCrossItemRule(uint32_t bit);

/** The FROZEN Blast Mask cooldown (RSBS_BLAST_COOLDOWN_*); DEFAULT while
 *  nothing is frozen. */
uint8_t Combo_ComboBlastMaskCooldown(void);

/**
 * ONE SHUFFLE FOR THE PAIR (#1369; operator ruling 2026-11-02): does this world
 * shuffle @p giveCap's item in BOTH games, whatever each game's own option says?
 * @p giveCap is RSBS_GIVECAP_SWIM or RSBS_GIVECAP_OCARINA_BUTTONS; any other
 * value is false.
 *   - Swim: RSBS_XITEM_SHARED_SWIM is frozen on (it freezes only while a game
 *     shuffles swim, so the bit alone says the pair shuffles it).
 *   - Ocarina buttons: RSBS_XITEM_SHARED_OCARINA_BUTTONS AND
 *     RSBS_COMBO_FLAG_COUPLED_OCARINA_BUTTONS are frozen on (a world created
 *     before the ruling has the rule without the marker and stays inert unless
 *     both games shuffle, as it was generated).
 *
 * THE #1069 PATTERN. Read from the FROZEN record only (false while unfrozen),
 * and applied at each game's use sites, ORed into that game's own frozen option:
 * neither game's profile identity reads the other game's settings or a rule
 * (MM_Rando_ComputeProfileStamp runs before the combo freeze). A game whose own
 * settings cannot shuffle the item (MM on Vanilla logic, which places nothing
 * without a check for it) leaves this out of its own predicate.
 */
bool Combo_ComboSharedShuffleCoupled(uint32_t giveCap);

/**
 * ONE STICK BAG / ONE NUT BAG FOR THE PAIR (#1652, stage A0): does this world
 * shuffle the Deku Stick Bag (the Deku Nut Bag) for BOTH games? The frozen
 * record's RSBS_COMBO_FLAG_SHUFFLED_STICK_BAG (_NUT_BAG) bit, which the paired
 * creation took from Ocarina of Time's own option. False while nothing is
 * frozen (an unpaired file, the title screen), and never a CVar or a seed
 * setting: a change of the option after creation does not change the answer.
 * Read through Combo_SharedBag* (shared_resources.h): under it Majora's Mask's
 * half is born without the bag too, both games' gives, drops, shops and checks
 * refuse the item until the bag, MM's logic waits for the pair's one bag, and a
 * bag found in Termina steps the shared tier at its pickup (#1652 A1, A3).
 */
bool Combo_ComboStickBagShuffled(void);
bool Combo_ComboNutBagShuffled(void);

/**
 * THE CREATION'S BAG DECISIONS (#1652), applied to the combo record a paired
 * creation is about to freeze: RSBS_COMBO_FLAG_SHUFFLED_STICK_BAG is set exactly
 * when @p stickBagShuffled (OoT's RSK_SHUFFLE_DEKU_STICK_BAG is on), and
 * RSBS_COMBO_FLAG_SHUFFLED_NUT_BAG exactly when @p nutBagShuffled, each cleared
 * otherwise; every other bit is left alone. NULL is a no-op.
 */
void Combo_ComboSettingsApplyCreationBagShuffles(ComboSettingsRecord* settings, bool stickBagShuffled,
                                                 bool nutBagShuffled);

/**
 * ONE CHILD'S WALLET / ONE BOMBCHU BAG FOR THE PAIR (#1702, stage C0): does this
 * world shuffle the Child's Wallet (the Bombchu Bag) for BOTH games? The frozen
 * record's RSBS_COMBO_FLAG_SHUFFLED_CHILD_WALLET (_BOMBCHU_BAG) bit, which the
 * paired creation took from Ocarina of Time's own option. False while nothing is
 * frozen (an unpaired file, the title screen), and never a CVar or a seed
 * setting: a change of the option after creation does not change the answer.
 * Read by nothing in production since #1702 C2 (stage C1's possession arming was
 * its only reader; the arming follows the Shared Child's Wallet rule now, because
 * a split file holds these bits too). The bits keep their recorded meaning.
 */
bool Combo_ComboChildWalletShuffled(void);
bool Combo_ComboBombchuBagShuffled(void);

/**
 * THE CREATION'S WALLET AND BOMBCHU BAG DECISIONS (#1702), applied to the combo
 * record a paired creation is about to freeze: RSBS_COMBO_FLAG_SHUFFLED_CHILD_WALLET
 * is set exactly when @p childWalletShuffled (OoT's RSK_SHUFFLE_CHILD_WALLET is
 * on), and RSBS_COMBO_FLAG_SHUFFLED_BOMBCHU_BAG exactly when
 * @p bombchuBagShuffled (OoT's RSK_BOMBCHU_BAG is not None), each cleared
 * otherwise; every other bit is left alone. NULL is a no-op.
 */
void Combo_ComboSettingsApplyCreationWalletChuShuffles(ComboSettingsRecord* settings, bool childWalletShuffled,
                                                       bool bombchuBagShuffled);

/**
 * The shuffles the AUTHORED rules would make one for the pair, as
 * RSBS_GIVECAP_SWIM / RSBS_GIVECAP_OCARINA_BUTTONS bits: the session's keys
 * (Combo_ComboItemRulesAuthored), before any world is frozen. OoT's paired
 * creation reads it to shuffle OoT's copy when only MM shuffles it (#1369).
 */
uint32_t Combo_ComboCouplingAuthored(void);

/**
 * THE CREATION'S SHUFFLE-GATED DECISIONS (#1369), applied to the two records a
 * creation event is about to freeze. @p shuffled is the OR of both games' own
 * shuffles, as RSBS_GIVECAP_SWIM / RSBS_GIVECAP_OCARINA_BUTTONS bits.
 *   - RSBS_XITEM_SHARED_SWIM is set exactly when its key resolves on and swim is
 *     shuffled somewhere, and cleared otherwise: the rule ships on, and a world
 *     nobody shuffles swim in keeps its all-clear record and its fingerprint.
 *   - RSBS_COMBO_FLAG_COUPLED_OCARINA_BUTTONS is set exactly when @p rules holds
 *     RSBS_XITEM_SHARED_OCARINA_BUTTONS and the buttons are shuffled somewhere.
 * NULL records are ignored. Pure: reads the keys, writes only the two records.
 */
void Combo_ComboItemRulesApplyCreationShuffles(ComboSettingsRecord* settings, ComboItemRulesRecord* rules,
                                               uint32_t shuffled);

/**
 * A LIVE RESOLUTION AS @p frozen's FILE READS IT (#1369): @p live gains every
 * RSBS_XITEM_SHUFFLE_GATED bit @p frozen holds whose key resolves on now. The
 * resolver never sets a gated bit, so after this a file that froze it on agrees
 * with a session whose key is on, differs from one whose key is off (a keyed,
 * restorable divergence), and a file that froze it off (the rule inert at
 * creation) agrees with either. Every compare of a frozen record against the
 * session goes through it. NULL @p frozen is all clear.
 */
void Combo_ComboItemRulesLiveForFile(const ComboItemRulesRecord* frozen, ComboItemRulesRecord* live);

/** Bytes canonical() writes for an item-rules record. */
#define RSBS_COMBO_ITEM_RULES_CANONICAL_LEN 8u

/**
 * canonical() for the item rules: crossItemFlags little-endian, then the
 * cooldown, then the three spares, a byte at a time (the discipline
 * Combo_ComboSettingsCanonical states). NULL encodes the defaults.
 */
void Combo_ComboItemRulesCanonical(const ComboItemRulesRecord* rec, uint8_t* out);

/** Is @p rec all clear (every byte zero)? NULL is. An all-clear record is not
 *  folded into the fingerprint, which is what keeps today's fingerprints. */
bool Combo_ComboItemRulesClear(const ComboItemRulesRecord* rec);

// ============================================================================
// THE SECOND RULES WORD (#1169 lane XW2; ADR 0011's 2026-11-04 amendment)
// ============================================================================
//
// A second full 32-bit bitset of frozen cross-game item rules, stored in
// gComboCtx.comboItemRules2 (ComboItemRules2Record, context.h), because the
// first word has three free rule bits (28-30) and OoTMM's warp songs are
// fourteen rules. PINNED, APPEND-ONLY, retire-never-renumber, like the first
// word: a bit's position is .redsave and seed-package format.
//
// THE ALLOCATION. Warp songs first (OoTMM data.ts's `songSoaringOot`,
// `songMinuetMm` .. `songPreludeMm`, and the seven `sharedSong*` that each
// require theirs), bits 0-13. Bits 14-15 are `sharedSongSun` and
// `sharedSongSarias` (#1587 S1). Neither has a second-word extension bit:
// OoTMM's `songSunMm` / `songSariasMm` are Majora's Mask's own song-shuffle rows
// here (RO_SHUFFLE_SONG_SUN / _SARIA), which the shared rule turns on, so they
// take no bit in this word. #1702 C2 took bit 16 (the Shared Child's Wallet rule)
// and bit 19 (a derived marker); its stage C6 took bits 17-18 (the two INVERTED
// split rules); its stage C7 took no bit. The other bits above 15 are free, which leaves room for OoTMM's
// seven remaining extensions (`elegyOot`, `songHealingOot`, `songAwakeningOot`,
// `songGoronOot`, `songZoraOot`, `songOrderOot`, `songZeldaLullabyMm`) and their
// seven `sharedSong*` rows (the shared Epona's Song, Song of Storms and Song of
// Time already have first-word bits). That plan is not a
// pin: a later rule takes the next free bit, first come. The masks need none of
// it: Kamaro's two rules (0x80, 0x2000) and masks P5's six (#980: 0x100, 0x200,
// 0x400, 0x4000, 0x8000, 0x10000) were allocated in the FIRST word by #976, so a
// mask rule reaches this word only once the first word's three free bits are
// gone.
//
// THE SEVEN EXTENSIONS ARE OFFERED (operator ruling 2026-11-04, decision 7: the
// rows stay hidden until the note matchers XW6/XW7 and the logic edges XW9
// exist). XW12 exposed the Song of Soaring (OoT); XW13 exposed the six Majora's
// Mask extensions once the integration row IntMMWarpSongMinuet played the
// Minuet in Majora's Mask and arrived in Ocarina of Time (the lane's owed proof
// (c)). Each has a row under Cross-Game Rules > Cross-Game Songs. The seven
// SHARED songs (lane XW10's family) have rows too, offered while their bits are
// outside RSBS_XITEM2_HIDDEN (lane XW14, once IntMMWarpSongMinuetShared played a
// Minuet learnt only in Ocarina of Time in Majora's Mask). A bit inside the mask
// has a key but no drawn row (Combo_ComboItemRule2Offered), and Generate REFUSES a
// word holding it, as a seed package's validation and a .redsave load do for a
// world another build made with one on (Combo_ComboItemRules2Refused). The
// Shared Sun's Song and Shared Saria's Song (#1587) left the mask at #1587 stage
// C, once IntMMSharedSunSaria played both in Majora's Mask (their integration
// proof, under the same decision 7): their rows sit under Shared Items.
//
// THE SECOND FAMILY WORD (lane XW10, decision 6): a shared song's family is not a
// bit of gComboCtx.sharedFamilyOwned but of gComboCtx.sharedFamilyOwned2, which is
// APPENDED at the end of ComboContext (growth rule 1, context.h), and its family
// bit IS its rule bit, as in the first word: RSBS_XITEM2_FAMILY_MASK below. Every
// second-word family bit is a second-word rule bit, so the u32 holds every family
// this word can ever declare (the nine later shared songs of the plan included).

// The seven EXTENSIONS: a copy of the other game's warp song added to this game.
#define RSBS_XITEM2_SONG_SOARING_OOT 0x00000001u // OoTMM songSoaringOot: MM's Song of Soaring in OoT (child only)
#define RSBS_XITEM2_SONG_MINUET_MM 0x00000002u   // OoTMM songMinuetMm: OoT's Minuet of Forest in MM
#define RSBS_XITEM2_SONG_BOLERO_MM 0x00000004u   // OoTMM songBoleroMm
#define RSBS_XITEM2_SONG_SERENADE_MM 0x00000008u // OoTMM songSerenadeMm
#define RSBS_XITEM2_SONG_REQUIEM_MM 0x00000010u  // OoTMM songRequiemMm
#define RSBS_XITEM2_SONG_NOCTURNE_MM 0x00000020u // OoTMM songNocturneMm
#define RSBS_XITEM2_SONG_PRELUDE_MM 0x00000040u  // OoTMM songPreludeMm
// The seven SHARED songs: the added copy and the host-native copy are one item.
// Each REQUIRES the extension seven bits below it (Combo_ComboItemRule2Requires).
#define RSBS_XITEM2_SHARED_SONG_SOARING 0x00000080u  // OoTMM sharedSongSoaring
#define RSBS_XITEM2_SHARED_SONG_MINUET 0x00000100u   // OoTMM sharedSongMinuet
#define RSBS_XITEM2_SHARED_SONG_BOLERO 0x00000200u   // OoTMM sharedSongBolero
#define RSBS_XITEM2_SHARED_SONG_SERENADE 0x00000400u // OoTMM sharedSongSerenade
#define RSBS_XITEM2_SHARED_SONG_REQUIEM 0x00000800u  // OoTMM sharedSongRequiem
#define RSBS_XITEM2_SHARED_SONG_NOCTURNE 0x00001000u // OoTMM sharedSongNocturne
#define RSBS_XITEM2_SHARED_SONG_PRELUDE 0x00002000u  // OoTMM sharedSongPrelude
// #1587 S1: OoTMM sharedSongSun / sharedSongSarias (data.ts:3080, :3280). Each
// REQUIRES NO second-word bit: OoTMM's cond is s.songSunMm / s.songSariasMm
// (data.ts:3088, :3288), and here that extension is Majora's Mask's own row
// (RO_SHUFFLE_SONG_SUN / _SARIA), which the shared rule turns on (2026-11-18
// ruling, #1587 S3).
#define RSBS_XITEM2_SHARED_SONG_SUN 0x00004000u    // OoTMM sharedSongSun
#define RSBS_XITEM2_SHARED_SONG_SARIAS 0x00008000u // OoTMM sharedSongSarias
// #1702 C2: THE SHARED CHILD'S WALLET rule (operator ruling 2026-11-19 and its
// clarification: "Shared Child's Wallet" is its own row, like Shared Sun's Song).
// One Child's Wallet for the pair. No OoTMM key of this name: OoTMM's nearest is
// childWallets under sharedWallets (data.ts:2074, :3360; transform.ts:1183-1191,
// :1830-1831). Requires no second-word bit. Not a second-word FAMILY: its
// transport is the first word's possession slot RSBS_XFAMILY_SLOT_CHILD_WALLET,
// which this rule alone arms (Combo_SharedPossessionArmed). Inside
// RSBS_XITEM2_HIDDEN until stage C5, which draws its row and plays it (offered
// since C5); stage C3 is the first to read it in a consumer
// (MM_Combo_ChildWalletShuffled).
#define RSBS_XITEM2_SHARED_CHILD_WALLET 0x00010000u // ours: "sharedChildWallet"
// #1702 C6 (operator rulings 2026-11-19 and 2026-12-01): OoTMM's sharedBombBags and
// sharedBombchu (data.ts:3000, :3605), stored INVERTED as SPLIT rules, so the
// all-clear word is the world every file before C6 froze: bomb bags, bombs and
// Bombchus shared. Keyed by the "Shared Bomb Bags" and "Shared Bombchu" rows (on =
// the bit CLEAR), but never resolved from the keys (Combo_ResolveComboItemRules2
// stays positive-only): the creation ORs Combo_ComboItemRules2SplitAuthored in, and
// every compare takes them from the file (Combo_ComboItemRules2LiveForFile).
// Requires no second-word bit; never a family.
#define RSBS_XITEM2_SPLIT_BOMB_BAGS 0x00020000u // ours: "splitBombBags", the inverse of OoTMM sharedBombBags
#define RSBS_XITEM2_SPLIT_BOMBCHU 0x00040000u   // ours: "splitBombchu", the inverse of OoTMM sharedBombchu
// #1702 C2/C3 (question 9, ruled 2026-12-01): THE OWN CHILD'S WALLETS marker, a
// DERIVED bit no key authors (RSBS_XITEM2_DERIVED): "each game has its own Child's
// Wallet, so ruling R2 (a pool wallet tier of 1 or more is a wallet) does not
// hold". Since C3 the creation writes it (Combo_OwnChildWalletsMarkerFor, after
// the hidden-rules gate) when a game shuffles its own Child's Wallet and the
// Shared Child's Wallet rule is off; OoT's wallet-tier apply gates R2 on it, the
// wallet tier's trim keeps every copy under it, and the session compares take it
// from the file. A C2 build refuses it by name (it was inside its hidden mask).
#define RSBS_XITEM2_OWN_CHILD_WALLETS 0x00080000u // ours: "ownChildWallets", derived
// #1702 C8: THE SINGLE BOMBCHU BAG marker, a DERIVED bit no key authors: "this
// file shares one Bombchu Bag (comboFlags RSBS_COMBO_FLAG_SHARED_BOMBCHU_BAG) and
// Ocarina of Time's Bombchu Bag option is Single", so Majora's Mask, which cannot
// read OoT's seed options, holds 50 at the bag's first tier
// (Combo_SharedChuBagCapacityFor). Written by the creation
// (Combo_ChuBagSingleMarkerFor) only beside 0x80; never without it
// (Combo_ComboChuBagRecordInconsistent).
#define RSBS_XITEM2_CHU_BAG_SINGLE 0x00100000u // ours: "chuBagSingle", derived

/** The seven warp-song extensions, and the seven shared songs over them. */
#define RSBS_XITEM2_WARP_SONG_EXTENSIONS 0x0000007Fu
#define RSBS_XITEM2_WARP_SONG_SHARED 0x00003F80u
/** How far a shared warp song sits above the extension it requires. */
#define RSBS_XITEM2_WARP_SONG_SHARED_SHIFT 7u
/** Every second-word SHARED song (the seven warp songs, the Sun's Song, Saria's
 *  Song) (#1587 S1). */
#define RSBS_XITEM2_SHARED_SONGS \
    (RSBS_XITEM2_WARP_SONG_SHARED | RSBS_XITEM2_SHARED_SONG_SUN | RSBS_XITEM2_SHARED_SONG_SARIAS)
/** #1702 C2: the second-word bits NO KEY AUTHORS: creation-derived markers (the
 *  comboFlags byte is full). Never a row (Combo_ComboItemRule2Offered) and never
 *  resolved from the keys (Combo_ResolveComboItemRules2). A frozen one has no key
 *  to restore it, so until its stage takes the session's copy from the file (C3:
 *  Combo_ComboItemRules2LiveForFile, which both compares read) a file
 *  holding one diverges; every bit here was also inside RSBS_XITEM2_HIDDEN until
 *  that stage landed (C3 for the own-child-wallets marker). Stage C7 took no bit
 *  (the shared levels are 20/30/50); stage C8 took the Single Bombchu Bag
 *  marker. */
#define RSBS_XITEM2_DERIVED (RSBS_XITEM2_OWN_CHILD_WALLETS | RSBS_XITEM2_CHU_BAG_SINGLE)
/** #1702 C6: the two INVERTED split rules. Keyed, never resolved: the creation
 *  derives them (Combo_ComboItemRules2SplitAuthored) and every compare reads them
 *  as the file holds them (Combo_ComboItemRules2LiveForFile). */
#define RSBS_XITEM2_SPLIT_RULES (RSBS_XITEM2_SPLIT_BOMB_BAGS | RSBS_XITEM2_SPLIT_BOMBCHU)
/** Every RSBS_XITEM2_* bit ALLOCATED by this build. A frozen word holding any
 *  other bit was written by a later build. */
#define RSBS_XITEM2_ALL_V1                                                                           \
    (RSBS_XITEM2_WARP_SONG_EXTENSIONS | RSBS_XITEM2_SHARED_SONGS | RSBS_XITEM2_SHARED_CHILD_WALLET | \
     RSBS_XITEM2_SPLIT_RULES | RSBS_XITEM2_DERIVED)
/** The six Majora's Mask extensions (songMinuetMm .. songPreludeMm). */
#define RSBS_XITEM2_MM_WARP_SONG_EXTENSIONS 0x0000007Eu
/** The allocated bits no world of this build may hold yet (operator ruling
 *  2026-11-04, decision 7, above): none since #1702 C5, which offers the Shared
 *  Child's Wallet rule (C2 allocated it hidden). The own-child-wallets marker left
 *  it at stage C3, its first writer and reader. XW12 exposed the Song of Soaring (OoT), XW13 the six Majora's Mask
 *  extensions once IntMMWarpSongMinuet played the Minuet in Majora's Mask and
 *  arrived in Ocarina of Time as a child, XW14 the seven shared warp songs once
 *  IntMMWarpSongMinuetShared played a Minuet learnt only in Ocarina of Time in
 *  Majora's Mask, through the shared family, and #1587 stage C the Shared Sun's
 *  Song and the Shared Saria's Song once IntMMSharedSunSaria played both in
 *  Majora's Mask. A rule allocated later and not yet playable goes here until its
 *  own proof is written. */
#define RSBS_XITEM2_HIDDEN 0u
/** The second-word bits that are SHARED-PAIR FAMILIES (#1169 XW10): the bit is
 *  both the rule and the family's bit in gComboCtx.sharedFamilyOwned2. PINNED,
 *  APPEND-ONLY: a family bit is .redsave format. Never an extension bit. Every
 *  second-word shared song since #1587 S1 (0xFF80). */
#define RSBS_XITEM2_FAMILY_MASK RSBS_XITEM2_SHARED_SONGS
/** What ships: every second-word rule off (OoTMM's defaults). */
#define RSBS_XITEM2_DEFAULTS 0u
/** How many bit positions the word has. */
#define RSBS_XITEM2_BIT_COUNT 32u
/** THE FAMILY SLOTS of both family words (#1169 XW10): slot = word * 32 + bit,
 *  slots 0-31 the first word (gComboCtx.sharedFamilyOwned, RSBS_XFAMILY_SLOTS_ALL),
 *  32-63 the second (gComboCtx.sharedFamilyOwned2, RSBS_XITEM2_FAMILY_MASK). Every
 *  buffer handed to Combo_SingleBag_SharedPairs is this size: it holds one pair per
 *  slot, so no armed pair can ever be dropped for room. */
#define RSBS_XFAMILY_SLOT_COUNT 64u

RSBS_CTX_STATIC_ASSERT(
    RSBS_XITEM2_SONG_SOARING_OOT == 0x1u && RSBS_XITEM2_SONG_PRELUDE_MM == 0x40u &&
        RSBS_XITEM2_SHARED_SONG_SOARING == 0x80u && RSBS_XITEM2_SHARED_SONG_PRELUDE == 0x2000u &&
        RSBS_XITEM2_SHARED_SONG_SUN == 0x4000u && RSBS_XITEM2_SHARED_SONG_SARIAS == 0x8000u &&
        RSBS_XITEM2_SHARED_SONGS == 0x0000FF80u &&
        (RSBS_XITEM2_SHARED_SONGS & RSBS_XITEM2_WARP_SONG_EXTENSIONS) == 0u && RSBS_XITEM2_ALL_V1 == 0x001FFFFFu &&
        (RSBS_XITEM2_WARP_SONG_EXTENSIONS << RSBS_XITEM2_WARP_SONG_SHARED_SHIFT) == RSBS_XITEM2_WARP_SONG_SHARED &&
        RSBS_XITEM2_MM_WARP_SONG_EXTENSIONS == (RSBS_XITEM2_WARP_SONG_EXTENSIONS & ~RSBS_XITEM2_SONG_SOARING_OOT) &&
        (RSBS_XITEM2_HIDDEN & ~RSBS_XITEM2_ALL_V1) == 0u && RSBS_XITEM2_DEFAULTS == 0u,
    "RSBS_XITEM2_* bit positions are .redsave and seed-package format: pinned, append-only, allocate the next free bit "
    "and never re-point an allocated one; the defaults stay 0 so an all-clear word is today's world (#1169 XW2)");
RSBS_CTX_STATIC_ASSERT((RSBS_XITEM2_HIDDEN & RSBS_XITEM2_SHARED_SONGS) == 0u,
                       "every second-word shared song is offered since #1587 stage C");
RSBS_CTX_STATIC_ASSERT(RSBS_XITEM2_FAMILY_MASK == 0x0000FF80u &&
                           (RSBS_XITEM2_FAMILY_MASK & RSBS_XITEM2_WARP_SONG_SHARED) == RSBS_XITEM2_WARP_SONG_SHARED &&
                           (RSBS_XITEM2_FAMILY_MASK & RSBS_XITEM2_WARP_SONG_EXTENSIONS) == 0u &&
                           (RSBS_XITEM2_FAMILY_MASK & ~RSBS_XITEM2_ALL_V1) == 0u,
                       "RSBS_XITEM2_FAMILY_MASK bits are gComboCtx.sharedFamilyOwned2 bits, .redsave format: pinned, "
                       "append-only, never an extension rule (#1169 XW10)");
RSBS_CTX_STATIC_ASSERT(RSBS_XITEM2_SHARED_CHILD_WALLET == 0x00010000u && RSBS_XITEM2_OWN_CHILD_WALLETS == 0x00080000u &&
                           RSBS_XITEM2_CHU_BAG_SINGLE == 0x00100000u && RSBS_XITEM2_DERIVED == 0x00180000u &&
                           (RSBS_XITEM2_DERIVED & ~RSBS_XITEM2_ALL_V1) == 0u &&
                           (RSBS_XITEM2_DERIVED & RSBS_XITEM2_HIDDEN) == 0u &&
                           (RSBS_XITEM2_SHARED_CHILD_WALLET & RSBS_XITEM2_HIDDEN) == 0u &&
                           ((RSBS_XITEM2_DERIVED | RSBS_XITEM2_SHARED_CHILD_WALLET) & RSBS_XITEM2_FAMILY_MASK) == 0u &&
                           RSBS_XITEM2_HIDDEN == 0u,
                       "#1702 C2/C3/C5: the Shared Child's Wallet rule (0x10000) and the derived own-child-wallets "
                       "marker (0x80000) are .redsave and seed-package format and allocated, never a second-word "
                       "family; the rule is offered since C5, the marker is written and read since C3");
RSBS_CTX_STATIC_ASSERT(RSBS_XITEM2_SPLIT_BOMB_BAGS == 0x00020000u && RSBS_XITEM2_SPLIT_BOMBCHU == 0x00040000u &&
                           (RSBS_XITEM2_SPLIT_RULES &
                            (RSBS_XITEM2_HIDDEN | RSBS_XITEM2_DERIVED | RSBS_XITEM2_FAMILY_MASK)) == 0u &&
                           (RSBS_XITEM2_SPLIT_RULES & ~RSBS_XITEM2_ALL_V1) == 0u && RSBS_XITEM2_DEFAULTS == 0u,
                       "#1702 C6: the two split rules (0x20000, 0x40000) are .redsave and seed-package format, "
                       "allocated, offered, never derived or a family; the defaults stay 0, so the all-clear word is "
                       "every released file's world (bomb items shared)");
RSBS_CTX_STATIC_ASSERT(RSBS_XFAMILY_SLOT_COUNT == RSBS_XITEM_BIT_COUNT + RSBS_XITEM2_BIT_COUNT,
                       "a shared-pair buffer holds one pair per family slot of both words, so it is at least "
                       "popcount(RSBS_XFAMILY_SLOTS_ALL) + popcount(RSBS_XITEM2_FAMILY_MASK) (#1169 XW10)");

/** The value of the word @p rec stores (little-endian, a byte at a time). NULL
 *  is 0, every rule off. */
uint32_t Combo_ComboItemRules2Word(const ComboItemRules2Record* rec);

/** Store @p word into @p rec, little-endian, a byte at a time. NULL is ignored. */
void Combo_ComboItemRules2Store(ComboItemRules2Record* rec, uint32_t word);

/** The extension bit a SHARED warp-song bit requires, or 0 for every other bit
 *  (an extension, the Shared Sun's Song and Shared Saria's Song, whose extension
 *  is Majora's Mask's own row (#1587), an unallocated bit, a mask with more than
 *  one bit set). */
uint32_t Combo_ComboItemRule2Requires(uint32_t bit);

/** OoTMM's key for ONE RSBS_XITEM2_* bit ("songSoaringOot", "sharedSongMinuet",
 *  ..., "sharedSongSun", "sharedSongSarias"; #1702 C2's "sharedChildWallet" and
 *  the derived "ownChildWallets", ours), or "(unknown)" for an unallocated bit or
 *  a mask with more than one bit set. Never NULL. */
const char* Combo_ComboItemRule2Name(uint32_t bit);

/**
 * Could a world be built from the second word @p word? True iff every set bit is
 * allocated (RSBS_XITEM2_ALL_V1) and every shared song's extension is set too.
 * Says nothing about whether this build offers the rules yet: that is
 * Combo_ComboItemRules2Refused's question. 0 is valid.
 */
bool Combo_ComboItemRules2Valid(uint32_t word);

/**
 * The session's RESOLVED second word: what a creation event would freeze now
 * and what an arrival or a load compares the frozen word against (the
 * one-resolver discipline Combo_ResolveComboItemRules states). Assembled from
 * the sixteen keys (Combo_ComboItemRules2Authored), never overlaid from a
 * stored bitset; a shared song whose extension key is off resolves off (OoTMM's
 * `cond`), so the result is always a word Combo_ComboItemRules2Valid accepts.
 * With no key set (and with no CVar store at all) it is 0.
 *
 * It does NOT drop a hidden bit: a key set out of band (the console, a hand-made
 * config or preset) reaches here so that Generate can refuse it by name rather
 * than freeze a world whose rule nothing plays.
 */
uint32_t Combo_ResolveComboItemRules2(void);

/**
 * #1702 C6: the session's second word as a FILE holding @p frozenRules2 is
 * compared against it: the resolver's word with the two split rules
 * (RSBS_XITEM2_SPLIT_RULES) and the derived bits (RSBS_XITEM2_DERIVED, #1702 C3)
 * taken from the file. No key resolves either, so without this every file created
 * with a row off, or with the own-child-wallets marker, would diverge at load and at
 * Majora's Mask's arrival; the fingerprint still binds the bits. The load and
 * arrival compare and the load probe read this one function.
 */
uint32_t Combo_ComboItemRules2LiveForFile(uint32_t frozenRules2);

/**
 * #1702 C6, plan question 3 (adapted from OoTMM's `cond`, data.ts:3613): is
 * "Shared Bombchu" OFFERED? When the bomb bags are shared (one licence then
 * governs the shared count), or when Ocarina of Time has a Bombchu Bag
 * (RSK_BOMBCHU_BAG not None). Pure.
 */
bool Combo_ComboBombchuSharingOffered(bool bombBagsShared, bool ootBombchuBag);

/**
 * #1702 C6: the SPLIT bits a creation freezes now, from the "Shared Bomb Bags" and
 * "Shared Bombchu" keys (default off: both split) and @p ootBombchuBag (OoT's
 * RSK_BOMBCHU_BAG is not None). Shared Bombchu ticked but not offered
 * (Combo_ComboBombchuSharingOffered) freezes split. ORed into the resolver's word
 * at creation only (playthrough.cpp); never part of Combo_ResolveComboItemRules2.
 */
uint32_t Combo_ComboItemRules2SplitAuthored(bool ootBombchuBag);

/** #1702 C6: are the bomb bags (and the bomb count) SHARED in this file? The
 *  frozen RSBS_XITEM2_SPLIT_BOMB_BAGS bit, inverted: true while nothing is frozen
 *  and on every file made before C6 (word 0). Never a CVar. */
bool Combo_ComboBombBagsShared(void);

/** #1702 C6: is the Bombchu count SHARED in this file? The frozen
 *  RSBS_XITEM2_SPLIT_BOMBCHU bit, inverted, as Combo_ComboBombBagsShared. */
bool Combo_ComboBombchuShared(void);

/** The FROZEN second word, or 0 while nothing is frozen. Never a CVar. */
uint32_t Combo_ComboCrossItemFlags2(void);

/** Is the single RSBS_XITEM2_* rule @p bit frozen ON? False while unfrozen. */
bool Combo_ComboCrossItemRule2(uint32_t bit);

/**
 * #1702 C2/C3: does this file give EACH GAME ITS OWN Child's Wallet (the frozen
 * derived marker RSBS_XITEM2_OWN_CHILD_WALLETS)? False while nothing is frozen,
 * and false on every file created before C3 (no earlier build wrote the marker,
 * and a C2 build refused it by name). Ruling R2 (OoT's wallet-tier apply), the
 * wallet tier's trim policy and the pickup step read it.
 */
bool Combo_ComboOwnChildWallets(void);

/**
 * #1702 C3: THE CREATION'S MARKER DECISION, a pure function: the bits to OR into
 * the frozen second word @p rules2 (the keyed word the creation resolved) for the
 * two games' own Child's Wallet shuffles. RSBS_XITEM2_OWN_CHILD_WALLETS when the
 * Shared Child's Wallet rule is off in @p rules2 and either game shuffles its own
 * Child's Wallet; 0 otherwise (neither shuffles, or the pair shares one).
 * playthrough.cpp calls it before Combo_FreezeComboSettingsEx2.
 */
uint32_t Combo_OwnChildWalletsMarkerFor(uint32_t rules2, bool ootShufflesChildWallet, bool mmShufflesChildWallet);

/**
 * #1702 C2: does this file share ONE Bombchu Bag between the two games (the
 * frozen comboFlags RSBS_COMBO_FLAG_SHARED_BOMBCHU_BAG)? Frozen record only, never
 * a CVar. Reserved by C2, armed the shared Bombchu Bag tier in C7
 * (Combo_SharedBombchuBagTierArmed, shared_resources.h), written and read since
 * C8: Majora's Mask's Bombchu licence and capacity (MM_Combo_ChuGated,
 * MM_Combo_BombchuCapacity), its stand-in credit and its gates. False on every
 * file created before C8.
 */
bool Combo_ComboBombchuBagShared(void);

/**
 * #1702 C8: THE CREATION'S BOMBCHU BAG MARKER DECISION, a pure function: the
 * comboFlags bit to OR into the record a paired creation freezes.
 * RSBS_COMBO_FLAG_SHARED_BOMBCHU_BAG when @p ootBagNotNone (OoT's RSK_BOMBCHU_BAG
 * is not None) and the creation's second word @p rules2 does not hold
 * RSBS_XITEM2_SPLIT_BOMBCHU (Shared Bombchu on); 0 otherwise.
 */
uint8_t Combo_ComboBombchuBagSharedFlagFor(uint32_t rules2, bool ootBagNotNone);

/**
 * #1702 C8: the derived second-word marker RSBS_XITEM2_CHU_BAG_SINGLE when
 * Combo_ComboBombchuBagSharedFlagFor sets the bit and OoT's Bombchu Bag is Single
 * (@p ootBagSingle); 0 otherwise. playthrough.cpp ORs it into the frozen word.
 */
uint32_t Combo_ChuBagSingleMarkerFor(uint32_t rules2, bool ootBagNotNone, bool ootBagSingle);

/** #1702 C8: the frozen Single Bombchu Bag marker (RSBS_XITEM2_CHU_BAG_SINGLE).
 *  False while nothing is frozen and in every file without the shared bag. */
bool Combo_ComboChuBagSingle(void);

/**
 * #1702 C8: nonzero when @p comboFlags and the second word @p rules2 hold a
 * Bombchu Bag record no build writes: 0x80 without RSBS_COMBO_FLAG_SHUFFLED_BOMBCHU_BAG,
 * 0x80 with RSBS_XITEM2_SPLIT_BOMBCHU, or RSBS_XITEM2_CHU_BAG_SINGLE without 0x80.
 * The session compare (Combo_ComboSettingsDivergenceForEx2) reports it at
 * RSBS_COMBO_DIVERGE_COMBO_FLAGS and a seed package's Validate refuses it. Pure.
 */
uint8_t Combo_ComboChuBagRecordInconsistent(uint8_t comboFlags, uint32_t rules2);

/**
 * #1702 C7: the bits of @p comboFlags this build does not allocate (outside
 * RSBS_COMBO_FLAGS_ALL_V1; none since C8 allocated 0x80). A seed package whose world record holds
 * any is another build's world and is refused (SeedPackageSingleExe.cpp's
 * Validate), as a .redsave holding one is refused at load. Pure.
 */
uint8_t Combo_ComboFlagsUnallocated(uint8_t comboFlags);

/**
 * THE GATE ON A WORLD THIS BUILD CREATES OR ADOPTS (#1169 XW2). The bits of
 * @p word this build refuses to freeze at Generate, to take from a seed
 * package, or to load from a .redsave: an unallocated bit, a shared song
 * without its extension, and every bit of RSBS_XITEM2_HIDDEN (a rule this build
 * does not offer yet; 0 once every allocated rule is offered).
 * 0 means the word may be created; 0 is always.
 *
 * @p names (may be NULL) receives the refused rules' OoTMM keys, comma
 * separated ("songSoaringOot, sharedSongSoaring"), an unallocated bit as
 * "bit N"; "" when none. Always NUL-terminated when @p len > 0.
 */
uint32_t Combo_ComboItemRules2Refused(uint32_t word, char* names, size_t len);

/**
 * Does this build OFFER the single RSBS_XITEM2_* rule @p bit (#1169 XW12)? True
 * iff @p bit is exactly one allocated bit outside the hidden mask, read the way
 * Combo_ComboItemRules2Refused reads it (so the test reveal empties it). The
 * Cross-Game Rules page draws a row only while this is true: a bit leaving
 * RSBS_XITEM2_HIDDEN shows its row with no UI change. A derived bit
 * (RSBS_XITEM2_DERIVED, #1702 C2) is never offered, even under the reveal.
 */
bool Combo_ComboItemRule2Offered(uint32_t bit);

/** The test reveal's levels (Combo_ComboItemRules2RevealForTest). */
#define RSBS_XITEM2_REVEAL_NONE 0 // the production mask
// The hidden mask reads empty. Since #1702 C5 the production mask is empty too,
// so this level reads the production mask.
#define RSBS_XITEM2_REVEAL_ALL 1
// Since XW13 the six MM extensions are offered in production, so this level
// reads exactly the production mask: an alias of RSBS_XITEM2_REVEAL_NONE, kept
// so a row that names it still compiles and means what it meant. It takes the
// six MM extensions out of RSBS_XITEM2_HIDDEN, none of which is in it, so since
// #1587 stage C it reads HIDDEN & ~0x7E, which is 0 since #1702 C5: the
// production mask.
#define RSBS_XITEM2_REVEAL_MM_SONGS 2 // reads the production mask
// TEST ONLY: the Sun's and Saria's rules hidden again (production | 0xC000; since
// #1702 C5 that is 0xC000), so a row keeps covering the two Offered gates the
// Sun's and Saria's rules pass in production (the Shared Items rows' isHidden,
// Combo_SharedSongForcesMMRowIn).
#define RSBS_XITEM2_REVEAL_SUN_SARIA_HIDDEN 3
// TEST ONLY: the mask before #1702 C5 (production | 0x00010000): the Shared
// Child's Wallet hidden again, so a row keeps covering the Offered gates it passes
// in production (its Shared Items row's isHidden,
// Combo_SharedChildWalletForcesRowsIn) and can stand in for a C3 build, which
// refuses a file holding the rule.
#define RSBS_XITEM2_REVEAL_CHILD_WALLET_HIDDEN 4

/**
 * TEST ONLY: with @p on RSBS_XITEM2_REVEAL_ALL (any nonzero value but
 * RSBS_XITEM2_REVEAL_MM_SONGS, RSBS_XITEM2_REVEAL_SUN_SARIA_HIDDEN and
 * RSBS_XITEM2_REVEAL_CHILD_WALLET_HIDDEN) the hidden mask reads empty, so a row
 * can drive a world with a hidden rule on through the real freeze, .redsave load
 * and restore (since #1702 C5 no rule is hidden, so this reads the production
 * mask). With RSBS_XITEM2_REVEAL_MM_SONGS only the six Majora's Mask extensions
 * leave the mask, which since XW13 is the production mask itself. With
 * RSBS_XITEM2_REVEAL_SUN_SARIA_HIDDEN the Shared Sun's Song and Shared Saria's
 * Song are hidden again (the mask before #1587 stage C, less the Shared Child's
 * Wallet). With RSBS_XITEM2_REVEAL_CHILD_WALLET_HIDDEN the Shared Child's Wallet
 * is hidden again (the mask before #1702 C5). RSBS_XITEM2_REVEAL_NONE (0) is the
 * production mask. Production never calls it.
 */
void Combo_ComboItemRules2RevealForTest(int on);

/**
 * #1702 C5: does the Shared Child's Wallet rule in @p word force both games'
 * Shuffle Child's Wallet on? True iff @p word holds RSBS_XITEM2_SHARED_CHILD_WALLET
 * and this build offers the rule (Combo_ComboItemRule2Offered), the shape of
 * Combo_SharedSongForcesMMRowIn. Pure: Majora's Mask's paired resolution passes
 * the word it resolves (the keys, or the file's at a load classify).
 */
bool Combo_SharedChildWalletForcesRowsIn(uint32_t word);

/** #1702 C5: Combo_SharedChildWalletForcesRowsIn over the keys' word
 *  (Combo_ResolveComboItemRules2): what OoT's generation, OoT's Shuffle Child's
 *  Wallet row and Starting Items tile, and MM's options page read. */
bool Combo_SharedChildWalletForcesRows(void);

/**
 * #1702 C5: is Ocarina of Time's Starting Items wallet tile locked, and why? It is
 * while OoT's own Shuffle Child's Wallet (@p ootShufflesChildWallet, its CVar) is
 * on, as SoH greys it, and also while the Shared Child's Wallet rule turns that
 * shuffle on (Combo_SharedChildWalletForcesRows), whose generation zeroes the
 * start. @p reason (may be NULL) gets the tooltip, "" when unlocked. Reads no CVar
 * of OoT's itself and writes none.
 */
bool Combo_OoTStartingWalletLocked(bool ootShufflesChildWallet, const char** reason);

/**
 * #1900: is Majora's Mask's Start With Child's Wallet row locked, and why? The twin
 * of Combo_OoTStartingWalletLocked, from the other side: the row is live only over
 * a wallet MM must find. Locked while the Shared Child's Wallet rule turns MM's
 * shuffle on (Combo_SharedChildWalletForcesRows; the rule decides, so its reason,
 * COMBO_SHARED_CHILD_WALLET_SET_BY_RULE_REASON, wins), else while MM's own Shuffle
 * Child's Wallet (@p mmShufflesChildWallet, its key) is off, with
 * COMBO_MM_START_CHILD_WALLET_NEEDS_SHUFFLE_REASON. @p reason (may be NULL) gets the
 * reason, "" when unlocked. Reads no key of MM's itself and writes none. Majora's
 * Mask's paired resolution applies the same lock (Foreign.cpp, ResolveProfileValues
 * step 4), so a greyed row is never granted.
 */
bool Combo_MMStartingWalletLocked(bool mmShufflesChildWallet, const char** reason);

/** Which item-rule FIELDS differ between a frozen second word and a live one:
 *  RSBS_COMBO_DIVERGE_CROSS_ITEM_FLAGS when they differ (the one bitset bit both
 *  words share), else 0. */
uint32_t Combo_ComboItemRules2DivergenceBetween(uint32_t frozen, uint32_t live);

// ============================================================================
// The class rule (#495; ADR 0011 decision 3; ADR 0010 increment 3)
// ============================================================================
//
// The six MEMBERSHIP CRITERIA this block used to number (and the per-pool
// exclusion tables that reported against them) retired with the pinned pools
// (ADR 0010 increment 3, D3). Which items may cross is now the O8
// classification owner's answer (shared_items.h, Combo_SharedItemClassFor): an
// item enters the bag as a crossing candidate only when it is a PROGRESSION
// row whose arming conditions the frozen profile meets. The #525 shared
// resources are reconciled there once (#731), a world event is armed by nothing,
// and sentinels and junk are not progression — the old criteria's outcomes,
// decided in one place instead of two hand tables.

/** One class bit's name ("progression", "songs", ...), or "(unknown)" for an
 *  unallocated bit or a mask with more than one bit set. Never NULL. */
const char* Combo_ForeignItemClassName(uint16_t classBit);

/**
 * The RESOLVED item-class bitset for crossings ORIGINATING in @p originGame:
 * the frozen record's when frozen, else the shipped default (every allocated
 * bit). The exact twin of Combo_ComboPoolSizeFor, read for the same reason —
 * the world's rules are FROZEN AT CREATION, so no live CVar may reach a
 * placement pass mid-session.
 *
 * A FROZEN zero is honoured verbatim: inside a formatted record `itemClass == 0`
 * is a legitimate "no classes armed for this direction", and it is not a hidden
 * second OFF because the direction byte says so first (ADR 0011 decision 3.3).
 *
 * UNDER ONE BAG (ADR 0010 increment 3): the single-bag fill reads the
 * PROGRESSION bit of this mask per origin, together with
 * Combo_ComboDirectionArms. A clear bit (or an unarmed direction) makes every
 * bag row of that origin HOME_ONLY — it is still placed, but only on its own
 * game's checks. No other bit is read today: the bag holds progression rows
 * only, so the other allocated classes have nothing to select among.
 * An UNFROZEN record falls back to the default instead — a zero-extended legacy
 * record would otherwise resolve to "no eligible source items at all", which is
 * the opposite of the world it was generated with.
 *
 * @return an RSBS_ITEMCLASS_* mask, or 0 for an origin with no pool.
 */
uint16_t Combo_ComboItemClassFor(uint8_t originGame);

// ============================================================================
// Combo-level settings: predicates, freeze, digest, divergence (ADR 0011)
// ============================================================================

/**
 * Fill @p out with the SHIPPED DEFAULTS — the rules that reproduce today's
 * world exactly (accepted answers O2, O4, O7 and ADR 0010 answer O11):
 * direction BOTH, both pool sizes at RSBS_FOREIGN_PLACEMENT_CAP, every
 * version-1 item class armed, GOAL beat-both, logic rung beatable.
 *
 * This is also what the O5 transitional writer freezes into a legacy pair, and
 * it is deliberately ONE definition rather than a set of scattered fallbacks:
 * a default that differs from shipped behaviour silently changes every new
 * world at the moment the setting lands, and the change is invisible in a diff.
 */
void Combo_ComboSettingsDefaults(ComboSettingsRecord* out);

/**
 * The session's RESOLVED combo settings — what a creation event would freeze
 * right now, and what an arrival compares the frozen record against.
 *
 * ONE RESOLVER, TWO CALL SITES, exactly as Rando::Foreign::ResolveProfileValues
 * is one resolution behind both the creation stamp and the arrival compare:
 * "what creation froze" and "what arrival checks" cannot drift apart if they
 * are one computation.
 *
 * THE SHIPPED DEFAULTS OVERLAID WITH THE FIVE AUTHORED FIELDS (ADR 0011
 * increment 2): direction, both pool sizes and both class bitsets are read
 * from the tier-4 `gCombo.Rando.*` keys through combo_settings_view.h's
 * Combo_ComboSettingResolved, which validates each stored value against its
 * pinned space and resolves an out-of-space value to the shipped default with
 * a logged reason — never to a new enumerator. An unset key, or a process with
 * no CVar store at all (every ROM-free row that never brings up a
 * Ship::Context), resolves to the default, so "nothing authored" and "what
 * ships" are the same record. `goal` is authored since 2026-09-27 (ADR 0010
 * D1) and `logicRung` since #1367 (the pair's [Both Games] Logic, operator
 * ruling 2026-11-02); both default to what every earlier world froze.
 *
 * "AND THE DETERMINISM DIGESTS DO NOT MOVE" USED TO END THAT SENTENCE, AND IT
 * NAMED NOTHING (#688). The determinism rows run one seed twice and diff the two
 * runs against each other; they cannot notice a world that moved, only one that
 * moved BETWEEN two runs of the same binary. What enforces the claim since #688
 * is the GOLDEN rows (GoldenSeedDigestDefault, GoldenSeedDigestProfileV1,
 * GoldenPairedAttemptDigest), which compare one run against a digest stored in
 * `tests/golden/`. If a change here moves the resolved record, those go red with
 * comboSettingsHash named as a moved INPUT field, and re-pinning is a deliberate
 * commit (docs/determinism-goldens.md).
 *
 * Read BEFORE the freeze at the creation event (Playthrough_Init: resolve ->
 * freeze), so the frozen record is what the player authored. After the freeze
 * nothing reads a CVar to decide world behaviour, and the writers in
 * combo_settings_view.h refuse while Combo_ComboSettingsFrozen() is true.
 */
void Combo_ResolveComboSettings(ComboSettingsRecord* out);

/**
 * "Could a paired world be created from THIS record?" — the #667 ruling as a
 * predicate over an arbitrary record rather than over the live session, which
 * is what makes the ruling falsifiable (test_combo_settings.c drives it with
 * every pinned direction plus two out-of-space ones).
 *
 * TRUE for RSBS_COMBO_DIR_OFF, because OFF is a paired world with zero
 * crossings (ADR 0011 decision 2.3). FALSE only for a record no consumer can
 * interpret: formatVersion 0 (the ABSENT tag, decision 4.2) or a direction
 * outside the pinned space. See the .c for why each of those must refuse a
 * creation rather than be clamped into one.
 */
bool Combo_ComboSettingsDescribePairedWorld(const ComboSettingsRecord* rec);

/**
 * The PRE-CONDITION predicate ADR 0009 decision 2 designed: "a paired WORLD is
 * being ASKED for" (future tense), answerable BEFORE generation by construction.
 *
 * Derived from the resolved settings and NEVER from gComboCtx's stamp, so it is
 * immune to the ordering hazard that made hoisting the stamp above Fill() look
 * necessary. Do not "simplify" it into Combo_ForeignPairingActive(): that one
 * is the post-condition and answers a different question in a different tense.
 *
 * ================== THE OFF RULING (#667, 2026-09-17) ======================
 * IT ANSWERS TRUE FOR RSBS_COMBO_DIR_OFF, and that is a fix rather than a
 * loosening. Until this commit the body was `direction != OFF`, which made the
 * future tense disagree with its own past tense about what "paired" means:
 *
 *   Combo_ForeignPairingActive()    == sourceIsRando && sharedRandoSettingsHash
 *                                      != 0 -- no direction term at all, so it
 *                                      is TRUE under OFF
 *   Combo_ForeignPairingRequested() == direction != OFF -- FALSE under OFF
 *
 * ADR 0011 decision 2.3 is explicit that "RSBS_COMBO_DIR_OFF is a real value,
 * and its world is a paired world with no crossings — not an unpaired world",
 * and one-game semantics make that binding: the combo is ONE game, so a rando
 * creation always authors both halves and OFF describes a Termina that exists
 * and simply hosts nothing. A gate that read OFF as "skip the paired creation"
 * would leave a file whose MM half was never authored, which arrival then has to
 * refuse (hydrate-or-refuse, ADR 0009 decision 2's #564 amendment) — the
 * MM-plays-vanilla failure class, reached through a setting rather than a bug.
 * Every OTHER consumer already behaved this way: OoT_RunPairedCreationEvent
 * gates on Combo_ForeignPairingActive() (direction-free) and both placement
 * passes gate on Combo_ComboDirectionArms(). This predicate was the only
 * disagreeing reader, so the flip is what makes the system consistent.
 *
 * THE QUESTION THE OLD BODY ACTUALLY ANSWERED now has its own name:
 * Combo_ForeignCrossingsRequested() below. Both are pre-Fill and CVar-derived;
 * they differ in what they decide, and the creation gate asks both.
 */
bool Combo_ForeignPairingRequested(void);

/**
 * "Does this creation author any CROSSINGS at all?" (future tense, #667).
 *
 * `direction != RSBS_COMBO_DIR_OFF`, read from the resolved settings — the body
 * Combo_ForeignPairingRequested() used to carry, under the name that describes
 * it. It is the pre-Fill twin of `Combo_ComboDirectionArms(GAME_OOT) ||
 * Combo_ComboDirectionArms(GAME_MM)`, which is the same fact read from the
 * FROZEN record after the freeze; Combo_ForeignCreationGateHolds() below is the
 * assertion that the two agree, and test_combo_settings.c locks the identity so
 * a new direction enumerator cannot arrive on one side only.
 *
 * FALSE is a real, chooseable world (ADR 0011 decision 2.3), never an error:
 * both halves are still generated, both are still armed, and both placement
 * passes simply place nothing.
 */
bool Combo_ForeignCrossingsRequested(void);

/**
 * THE PRE-FILL CREATION GATE'S POST-CHECK (#657, ADR 0009 decision 2).
 *
 * The gate ADR 0009 decision 2 designed is two acts, not one: ask the CVars
 * before Fill() what world is being asked for, then FREEZE that answer so
 * nothing downstream can reach a different one from a re-read CVar. This is the
 * second act's verification — call it with the answer
 * Combo_ForeignCrossingsRequested() gave BEFORE the freeze, and it reports
 * whether the record the freeze actually wrote reproduces it.
 *
 * @param crossingsRequestedPreFill what Combo_ForeignCrossingsRequested()
 *        answered before Combo_FreezeComboSettings ran.
 * @return true when the frozen record agrees. FALSE means the creation must
 *         FAIL: either nothing froze (so there is no record for the seam and
 *         every arrival to read, and the world would be identity-less), or a
 *         writer moved the direction between the ask and the freeze, so the
 *         world about to be filled is not the world the player asked for.
 *
 * Refusing rather than picking a side is the one-game rule: a combo-level
 * decision freezes at file creation, and a later disagreement about it is
 * corruption to refuse, never a divergence to honour.
 */
bool Combo_ForeignCreationGateHolds(bool crossingsRequestedPreFill);

/**
 * The PRESENT-tense predicate (ADR 0009 decision 2's amendment; the exact twin
 * of Combo_MMProfileFrozen): true once a creation event — or the O5
 * transitional writer — has frozen this world's combo rules. Literally
 * `gComboCtx.comboSettings.formatVersion != 0`, a src/common fact, never a
 * gSaveContext read (ADR 0008 rule 5).
 *
 * On a LEGACY (pre-carve) file, false means "no combo settings were ever
 * frozen" — correct, exempt from comparison, repaired at the first crossing.
 * On a file CREATED since this carve, false means IDENTITY NOT FROZEN, a state
 * no created combo file may be in; any surface that renders it as a benign
 * default will report corruption as normal (ADR 0011 decision 4.2).
 */
bool Combo_ComboSettingsFrozen(void);

/**
 * MAY THIS WORLD MAKE A LOGIC-DERIVED CLAIM? False when the FROZEN record's logic
 * rung is RSBS_COMBO_RUNG_NONE (No Logic): the coordinator distributed the bag
 * and proved nothing, so no hint may tell the player an area is not needed and
 * the spoiler must say the seed may be unbeatable. That is OoTMM's rule under
 * logic 'none' (spoiler.ts drops every importance suffix, the hintImportance
 * setting is hidden, analysis-foolish.ts runs no foolish analysis).
 *
 * Each claim site asks before it speaks: OoT_HintArea_MarkPairedFoolish, MM's
 * free stone (Rando::HintFoolish::FreeStoneText) and the paired spoiler's
 * logicWarning (MM_Rando_AugmentSpoilerWithPairedHalf). The foolish RULE
 * (combo_area.h, Combo_Area_ComputeFoolish) stays a pure function of the
 * placements and free of this record, which is why the predicate lives here.
 *
 * True with no frozen record and under every proving rung, so no proved world
 * changes. Locked by MmFoolishStoneHint's No Logic leg.
 */
bool Combo_ComboLogicClaimsAllowed(void);

/** The resolved direction: the frozen record's when frozen, else the shipped
 *  default. Increment 4 is where each placement pass NO-OPS on an unarmed
 *  direction — increment 1 only reads and reports it, because that increment is
 *  the only one that can change a generated world and it lands on top of a
 *  frozen, compared, rendered setting rather than under one. */
uint8_t Combo_ComboDirection(void);

/**
 * IS THE KOKIRI SWORD ONE SHARED ITEM in this world (#886)?
 *
 * The FROZEN record's RSBS_COMBO_FLAG_SHARED_KOKIRI_SWORD bit, and false while
 * no world is frozen: before a world exists there is no live save to share a
 * sword with, and after creation the rule is world identity, so a session that
 * resolved differently is refused at the arrival gate (by name, through
 * RSBS_COMBO_DIVERGE_SHARED_KOKIRI_SWORD) rather than honoured here.
 *
 * Its one consumer is Combo_SharedResourceKindArmed (shared_resources.h), which
 * both the harvest and the apply of RSBS_SHARED_RES_KOKIRI_SWORD pass through,
 * so the gate cannot be applied to one direction and not the other.
 */
bool Combo_ComboSharedKokiriSword(void);

/** Does the resolved direction arm crossings ORIGINATING in @p originGame?
 *  Increment 4's gate; see Combo_ComboDirection. Under one bag (ADR 0010
 *  increment 3) the single-bag fill reads it per bag row: a row whose origin is
 *  not armed is HOME_ONLY — still placed, still proved, only never on the other
 *  game's checks. OFF is therefore one fill with one proof and no crossings. */
bool Combo_ComboDirectionArms(uint8_t originGame);

/**
 * The frozen record's pool size for @p originGame, CLAMPED to
 * RSBS_FOREIGN_PLACEMENT_CAP.
 *
 * NO GENERATION READS IT ANY MORE (ADR 0010 increment 3, D3). It bounded how
 * many duplicate copies an overlay pass pinned; under one bag the number of
 * crossings is an outcome of the fill, not a setting, and nothing caps it here.
 * The field stays in the record because the record is format and the field is
 * folded into comboSettingsHash (changing its meaning would move every world's
 * identity); the accessor stays for the record's own locks.
 *
 * An UNFROZEN record yields the shipped default (the cap), so a legacy world,
 * a pre-freeze world and a world generated before this carve all place exactly
 * what they place today. That fallback is not defensive tidiness — without it a
 * zero-extended record would resolve to pool size 0 and silently generate a
 * paired world with no crossings at all.
 *
 * @param originGame GAME_OOT (into MM checks) or GAME_MM (into OoT checks)
 * @return 1..RSBS_FOREIGN_PLACEMENT_CAP, or 0 for an origin with no pool.
 */
int Combo_ComboPoolSizeFor(uint8_t originGame);

/** Number of bytes Combo_ComboSettingsCanonical writes. Equal to
 *  sizeof(ComboSettingsRecord) on every supported host BY CONSTRUCTION rather
 *  than by luck — see the encoder. */
#define RSBS_COMBO_SETTINGS_CANONICAL_LEN 12u

/**
 * canonical(comboSettings) — the byte-pinned DIGEST INPUT (ADR 0011 decision
 * 1.4; ADR 0007 §2's codec discipline).
 *
 * The twelve bytes of the record encoded FIELD BY FIELD IN DECLARATION ORDER,
 * each uint16_t little-endian, WRITTEN A BYTE AT A TIME — never a struct memcpy
 * and never a cast of a packed struct, so a big-endian host emits identical
 * bytes. The member-offset static_asserts in context.h pin the STORAGE format;
 * this pins the DIGEST INPUT; on every supported host they are the same twelve
 * bytes in the same order, and the byte-at-a-time codec makes that true by
 * construction.
 *
 * This also keeps comboSettingsHash in family with the two terms it folds,
 * which are both encoded-first rather than struct-hashed (OoT's settings hash
 * runs over a GetOptionText string, MM's profile digest over
 * ProfileIdentityString). A raw-struct hash beside two string-first digests
 * would be the one term in the fingerprint whose bytes depend on the toolchain.
 *
 * @param rec  NULL is treated as an all-zero record.
 * @param out  receives exactly RSBS_COMBO_SETTINGS_CANONICAL_LEN bytes.
 */
void Combo_ComboSettingsCanonical(const ComboSettingsRecord* rec, uint8_t* out);

/**
 * The WHOLE PAIR's fingerprint (accepted answer O6):
 *
 *   Hash( canonical(rec) || ":" || LE32(sharedRandoSettingsHash) || ":" ||
 *         LE32(mmProfileDigest) )
 *
 * FNV-1a 32 over that byte string — the project's hash, the same one
 * SohUtils::Hash and Ship_Hash compute — with the two u32 terms encoded
 * little-endian a byte at a time for decision 1.4's reason.
 *
 * ZERO DISPLACES to a fixed nonzero constant, exactly as DigestFromIdentity
 * does: a real identity hashing to 0 would read as "not frozen" and become an
 * undetectable mismatch. One collision in 2^32 against a certain false negative.
 *
 * Pure — reads nothing, writes nothing. Both the creation stamp and every
 * arrival cross-check go through it.
 */
uint32_t Combo_ComputeComboSettingsHash(const ComboSettingsRecord* rec, uint32_t sharedRandoSettingsHash,
                                        uint32_t mmProfileDigest);

/**
 * The whole pair's fingerprint WITH the cross-game item rules (#976), at this
 * build's generator version:
 *
 *   all clear:  exactly Combo_ComputeComboSettingsHash(rec, ...), byte for byte
 *   otherwise:  Hash( canonical(rec) || ":" || LE32(sharedRandoSettingsHash) ||
 *                     ":" || LE32(mmProfileDigest) || "#" || canonical(rules) ||
 *                     ":" || LE32(RSBS_GENERATOR_VERSION) )
 *
 * The rules are APPENDED, and only when they are not all clear, so every world
 * created before the rules existed, and every new world with every rule off,
 * keeps the fingerprint it always had (and with it the single-bag seed, which
 * folds this hash): no golden moves. Any set bit, or a non-default cooldown,
 * moves it. NULL @p rules is all clear. The generator label (#1003) stays the
 * LAST term, after the rules.
 */
uint32_t Combo_ComputeComboSettingsHashEx(const ComboSettingsRecord* rec, const ComboItemRulesRecord* rules,
                                          uint32_t sharedRandoSettingsHash, uint32_t mmProfileDigest);

/**
 * Combo_ComputeComboSettingsHashEx at an explicit generator version (#976 x
 * #1003): version 0 is the label-free value over the record and its rules.
 * Combo_ComputeComboSettingsHashForGenerator is this with NULL @p rules. Pure.
 */
uint32_t Combo_ComputeComboSettingsHashForGeneratorEx(const ComboSettingsRecord* rec, const ComboItemRulesRecord* rules,
                                                      uint32_t sharedRandoSettingsHash, uint32_t mmProfileDigest,
                                                      uint32_t generatorVersion);

/**
 * Combo_ComboSettingsHashGeneratorVersion over a record AND its item rules
 * (#976): the version whose formula reproduces @p storedHash, or -1. The load
 * and arrival checks go through this one. NULL @p rules is all clear. Pure.
 */
int Combo_ComboSettingsHashGeneratorVersionEx(const ComboSettingsRecord* rec, const ComboItemRulesRecord* rules,
                                              uint32_t sharedRandoSettingsHash, uint32_t mmProfileDigest,
                                              uint32_t storedHash);

/**
 * THE FINGERPRINT WITH THE SECOND RULES WORD (#1169 XW2), at an explicit
 * generator version:
 *
 *   canonical(rec) || ":" || LE32(settingsHash) || ":" || LE32(mmProfileDigest)
 *     [ || "#" || canonical(rules) ]   -- only when the rules are not all clear (#976)
 *     [ || "%" || LE32(rules2) ]       -- only when @p rules2 is not 0 (XW2)
 *     [ || ":" || LE32(version) ]      -- only for version >= 1 (#1003)
 *
 * The word is APPENDED after the first word's term and before the generator
 * label, and only when it is not 0, so with every second-word rule off this is
 * Combo_ComputeComboSettingsHashForGeneratorEx byte for byte (the Ex form IS
 * this with 0): every fingerprint, every bag seed folded from the version-0
 * value, and every golden stays where it was. '%' is a separator neither earlier
 * term uses, so a word cannot read as part of the first word's term. Pure.
 */
uint32_t Combo_ComputeComboSettingsHashForGeneratorEx2(const ComboSettingsRecord* rec,
                                                       const ComboItemRulesRecord* rules, uint32_t rules2,
                                                       uint32_t sharedRandoSettingsHash, uint32_t mmProfileDigest,
                                                       uint32_t generatorVersion);

/** Combo_ComputeComboSettingsHashEx with the second word, at this build's
 *  generator version. 0 @p rules2 is the Ex form exactly. Pure. */
uint32_t Combo_ComputeComboSettingsHashEx2(const ComboSettingsRecord* rec, const ComboItemRulesRecord* rules,
                                           uint32_t rules2, uint32_t sharedRandoSettingsHash, uint32_t mmProfileDigest);

/** Combo_ComboSettingsHashGeneratorVersionEx with the second word: the version
 *  whose formula reproduces @p storedHash over all three, or -1. The load, the
 *  arrival and a seed package's validation go through this one. Pure. */
int Combo_ComboSettingsHashGeneratorVersionEx2(const ComboSettingsRecord* rec, const ComboItemRulesRecord* rules,
                                               uint32_t rules2, uint32_t sharedRandoSettingsHash,
                                               uint32_t mmProfileDigest, uint32_t storedHash);

/**
 * THE GENERATOR VERSION (#1003). Hand-bumped; folded into comboSettingsHash as
 * a fourth term, so a build whose generator changed shows a different
 * fingerprint at file select (#960's surface) for the same seed and settings.
 *
 * BUMP IT ONCE PER RELEASE WINDOW, in the first PR after a release that makes the
 * same seed and settings produce a different world than the last released
 * generator does, whether or not a golden pins that world; later world-moving
 * changes in the same window ride the unreleased version
 * (docs/determinism-goldens.md, "Re-pinning", rule 6). Do not bump it for a
 * re-pin that moved only an input field or a digest writer.
 *
 * IT IS A LABEL, NOT AN ENTROPY INPUT. Nothing is seeded from it: the single
 * bag folds the fingerprint with this term taken off
 * (Combo_ComboSettingsWorldHash), so a bump moves no placement. Worlds move
 * through code; the bump is what makes that visible.
 *
 * VERSION 0 IS THE LEGACY FORMULA, with no version term: every fingerprint
 * written before #1003 is a version-0 fingerprint, and the load-time check
 * accepts any version from 0 to this one (Combo_ComboSettingsHashGeneratorVersion),
 * so an older file is refused only where it already was. A file stamped by a
 * NEWER generator matches no version this build knows and reads as a
 * fingerprint mismatch, as a newer record format already reads as unreadable.
 *
 * History: 1 = #1003 (the first stamped generator; the worlds of #974).
 * 2 = the per-side crossing bound lifted (operator ruling 2026-10-27: the
 *     shared-item outbox's Tier-5 overflow; a side no longer fills at 64
 *     crossings, which moved seed-digest-shopsanity's MM placements).
 * 3 = upstream OoT/MM randomizer pool, logic, and Ship_Random off-by-one
 *     backports (SoH #6180/#6176/#6334/#7117/#7274/#7085/location logic,
 *     2S2H #1777/#1472/region logic).
 * 4 = [Both Games] Logic defaults to All Locations (#1367 R5, PR #1392; OoTMM's default):
 *     every new default world is proved over every location of both games, and
 *     the proof credits a shared tier family's copies to both games' logic (the
 *     shared-quantity credit), which moves every proving rung's placements.
 *     Seed packages written by generator 3 are refused, as designed.
 * 5 = the worlds v0.5.0-alpha (generator 4) made that this build makes
 *     differently: with Shuffle Tingle Maps on, the MM pool keeps one copy of
 *     each of the six Tingle maps (none with Starting Maps and Compasses on)
 *     and the other copies become junk in place, which moves every such seed
 *     and, with Plentiful on, its lesser-copy gate (#1499, PR #1507); and MM
 *     logic carries only the half-days a time-gated path is open on, so with
 *     Clock Shuffle on reachability and fill can differ (#1453, PR #1504). No
 *     golden pins either world, so no golden moved for a world-moving reason;
 *     the bump is for the worlds no golden pins. Seed packages written by
 *     generator 4 are refused, as designed.
 *     Also on 5 (the same unreleased window): with MM Shuffle Grass Drops on,
 *     171 more grass checks (2Ship's extra and Keaton grass) enter MM's pool,
 *     which moves every such world (#1410, PR #1513). Its new options, Shuffle
 *     Hive Drops (#1410) and Shuffle Wonder Items (#1406, PR #1510), default
 *     off and make new worlds only when on. No default world moves; no golden
 *     turns grass on.
 *     Also on 5: OoT's PlaceItemsForType (3drando/item_pool.cpp) finds a
 *     dungeon check's quest by its scene, not by the scene's number (SoH
 *     b76e303ce, carried by #1363). With pots, crates or freestanding items
 *     shuffled in dungeons, Gerudo Training Ground's items follow its own
 *     quest and Inside Ganon's Castle's quest-specific items enter the pool,
 *     which moves every such world. All three are off by default and no golden
 *     turns one on.
 *     Also on 5: #1363 (Shuffle Silver Rupees, SoH b76e303ce) rewrites the OoT
 *     regions around every silver rupee room (Shadow and Spirit Temples, Bottom
 *     of the Well, Ice Cavern, Gerudo Training Ground, Ganon's Castle's trials,
 *     MQ Dodongo's Cavern) into new rooms joined by the silver rupee events, with
 *     the option OFF too. The rules reviewed equal at the shipped settings, but
 *     the fill reaches those dungeons' checks in another order, so a DEFAULT
 *     world can move (OoT placements and what follows from them); #1363's gate
 *     re-pin records which goldens did. The option itself is generated off in a
 *     paired world, so it makes no new world yet.
 * 6 = the worlds v0.5.1-alpha (generator 5) made that this build makes
 *     differently: OoT's Death Mountain Crater follows upstream's refactor
 *     (SoH 7522f31cc and its follow-ups): seven entry regions, one for each
 *     way into the scene, each with its own heat-timer and health threshold
 *     to every destination, and twenty RR_DMC_* regions in place of twelve,
 *     which renumbers the region ids after them (the search and the pool
 *     builders walk regions in id order); Ganon's Castle's Fire Trial rooms
 *     are split by door, with FireTimer thresholds in place of the Master
 *     Quest trial's Goron Tunic test (SoH 139381a0e, 88099e6eb); and the
 *     Voidout Collection trick (SoH e86e0ff69), whose rows are not additive
 *     with the trick off: the Gold Skulltula outside Ganon's Castle and the
 *     Shadow MQ near-boss Gold Skulltula need the Hookshot or Boomerang, the
 *     Gerudo Valley waterfall wonder items need Swim, Iron Boots or the bean,
 *     and the Deku Tree's left and right before-boss hearts are an adult's
 *     with nothing (#1647, PRs #1660, #1662, #1664). DEFAULT worlds move, and
 *     the goldens move with them. Seed packages written by generator 5 are
 *     refused, as designed.
 * 7 = the worlds v0.5.2-alpha (generator 6) made that this build makes
 *     differently: OoT logic rules of #1760 (SoH eca767dcb) that could expect
 *     what Link cannot do are tightened (#1793). With Voidout Collection on
 *     and a void Link cannot survive (one-hit KO, or one heart without Double
 *     Defense, each with no fairy), the three hearts at the end of Ganon's
 *     Castle's Shadow Trial and the Master Quest Fire Trial's on-pillar
 *     silver rupee from the barred door leave logic (CanVoid). With Master
 *     Quest Ganon's Castle, the Shadow Trial's silver rupees from the starting
 *     ledge need the Bow and RT_GANON_MQ_SHADOW_TRIAL with the Hover Boots or
 *     the hood (a precedence slip let the Lens with the Hover Boots, or the
 *     Lens with Bunny Hood Effect, take them alone). With Master Quest Gerudo
 *     Training Ground and Masks as Adult on, the far lava platform's hood jump
 *     needs Bunny Hood Effect. And the frozen waterfall Gold Skulltula in
 *     Zora's Domain is no longer killed by thrown bombs (CanKillEnemy's Gold
 *     Skulltula case honours inWater, which only that rule passes): this one
 *     needs no non-default setting, since its token counts toward the
 *     Skulltula House rewards, so a DEFAULT world can move where the search
 *     reached that token with bombs as its only weapon. A fifth rule moves
 *     no world: with Master Quest Spirit Temple, the adult's reverse access
 *     to the inner right hand loses its Bunny Hood jump from the statue's
 *     head (the region graph's own exit there is Hover Boots only). The
 *     Great Deku Tree Map's English article and the Zora's Sapphire's French
 *     one gain their space; that moves hint text, not worlds. Seed packages
 *     written by generator 6 are refused, as designed.
 * 8 = the worlds v0.5.3-alpha (generator 7) made that this build makes
 *     differently: with Shuffle Speak on, the Haunted Wasteland carpet
 *     merchant's event (LOGIC_CARPET_MERCHANT) needs the Hylian Jabber Nut
 *     (#1798), so the merchant no longer counts as a bombchu refill before
 *     that nut is found, and such a world can move where the search counted
 *     on bombchus the carpet merchant refilled before the Hylian nut. DEFAULT
 *     worlds (Shuffle Speak off) do not move. A paired world whose own
 *     Majora's Mask Sun's Song or Saria's Song row is on with that song's
 *     Shared rule off moves too (#1587 stage D: the row was resolved off
 *     before, and now adds Majora's Mask's own copy); default worlds and
 *     worlds with both rows off do not. Seed packages written by
 *     generator 7 are refused, as designed.
 *     Also on 8 (the same unreleased window): a shared family Ocarina of Time
 *     starts with (#1552, PR #1855) is held by Majora's Mask's logic from the
 *     start (Combo_Logic_SetStartCredits) and Majora's Mask's pooled copy of it,
 *     when it has one (a first-word family; a second-word song's MM copy is not
 *     pooled), is trimmed to filler, so a world that starts with an item a Shared
 *     rule shares can move; and with Plentiful on in either game, a Shared rule
 *     whose family takes OoTMM's extra copy (Combo_SharedFamilyTakesPlentifulSpare)
 *     keeps one Plentiful spare as a second shared row instead of trimming it
 *     (#1653, PR #1841), so every such world can move; and in a paired file
 *     Majora's Mask's own Sun's Song or Saria's Song option, which the paired
 *     profile used to reset, now adds Majora's Mask's own copy of that song
 *     while its Shared rule is off (#1587 stage D, PR #1858), so a paired
 *     world created with one of those two options on can move. Those changes
 *     alone move no DEFAULT world: the one default starting item (Ganon's Boss
 *     Key) is in no shared family, both Plentiful options are off, both of
 *     those song options are off, and every Shared rule is off except Shared
 *     Swim, which freezes only where swim is shuffled and takes no Plentiful
 *     spare; no golden turns one on.
 *     Also on 8 (#1702 C6): a paired world freezes the two inverted split bits
 *     (RSBS_XITEM2_SPLIT_RULES) unless Shared Bomb Bags and Shared Bombchu are
 *     both on, and then each game keeps its own bomb bags, bombs and Bombchus.
 *     Both rows ship off, so DEFAULT paired worlds move (every golden is
 *     re-pinned); a paired world created with both rows on does not, and solo
 *     worlds never do.
 *     Also on 8 (the same unreleased window, #1932): a paired world whose two
 *     games reach different top wallet tiers, or with Ocarina of Time's Infinite
 *     Upgrades in play (Progressive, or Condensed Progressive with OoT's
 *     Plentiful pool), keeps every wallet and credits none, so such a world
 *     created with OoT's Tycoon's Wallet and a starting wallet, or with Infinite
 *     Upgrades, can move. No default world moves: every shipped preset starts
 *     with no wallet and has Infinite Upgrades off, and its wallets were already
 *     kept whole.
 *     Also on 8 (the same unreleased window, #1917): six upstream logic
 *     corrections. Ocarina of Time: the six trials gate Ganon's Tower stairs
 *     instead of the castle's way into the tower entryway (moves only worlds
 *     with Ganon's Tower entrance shuffle or decoupled entrances), the Shadow
 *     Trial chest platform needs the Longshot and a fire source from the
 *     torch, and the Thieves' Hideout double cell loses its exit to the
 *     outskirts (moves only worlds with hideout entrance shuffle). Majora's
 *     Mask: fight rooms need a kill or a way out (moves only worlds with the
 *     Song of Time shared or the ocarina or its buttons shuffled), dungeon
 *     room and kick-out time corrections, and the Goron and the well's hot
 *     spring water as two events. The Shadow Trial and the Majora's Mask room,
 *     kick-out time and hot water corrections can move DEFAULT worlds.
 *     Also on 8 (the same unreleased window, #1736): with Bombchu Drops on and a
 *     Bombchu Bag setting other than None, Ocarina of Time's junk list also
 *     holds Bombchus (5) and (10) (upstream PR 6949), so a solo world in that
 *     configuration moves in progression and junk, and its spoiler playthrough
 *     may list Bombchu refills; a paired world moves in Ocarina of Time's
 *     remainder junk only (the packs stay home as filler and Link's Pocket never
 *     draws one). The Standard, Advanced and Hell Mode presets set both, so
 *     their worlds move. DEFAULT worlds (Bombchu Bag None) and every golden do
 *     not.
 *     Also on 8 (the same unreleased window, lane w8-default, #1749 and #1746):
 *     Ship of Harkinian efc4086c6 (upstream PR 6445), 490e13616's item pool
 *     hunk, 5a8c6d036 (upstream PR 7025) and ca38dba19, with the hint texts of
 *     719bb87ed, 1a46d2ec9 and 69ef35d25. Ocarina of Time's item pool no longer
 *     rolls for ice traps at Ice Trap Percent 0, which drew one random number
 *     per junk item and could add nothing, so every world with the default Ice
 *     Trap Percent whose pool leaves room for junk (any pool setting) moves from
 *     the junk picks on; the Thieves' Hideout is its own hint area (appended as
 *     COMBO_AREA_OOT_THIEVES_HIDEOUT), which moves hint areas and hint draws;
 *     and item hints, merchants and Skulltula rewards name an item by its hint
 *     text at the seed's Hint Clarity, which moves hint text, and at Ambiguous
 *     or Obscure the hint draws too. DEFAULT worlds move. The Visible
 *     Collision rules move only worlds with that trick on and a Master Quest
 *     Fire or Shadow Temple. A file made by a released generator (7 or earlier)
 *     keeps its hint areas and item hint wording: RSBS_GENERATOR_W8_DEFAULT_TEXT
 *     and Combo_ResidentWorldIsW8DefaultText below.
 *     Also on 8 (the same unreleased window, #1749): Ship of Harkinian
 *     072838613 (upstream PR 6522) makes the Kakariko Bazaar's shelves
 *     (tabled under SCENE_TEST01) shops, so they keep the bare item name, as
 *     every other shop shelf does, instead of the hint text above. Text only:
 *     no placement, hint draw or settings hash moves.
 *     Also on 8 (the same unreleased window, lane w8-names, #1749, #1746 and
 *     #1917): Ship of Harkinian c76d17552 (upstream PR 6840), 178471bf2's
 *     Gerudo Valley part (upstream PR 6425), 47d138302 (upstream PR 7109),
 *     92a1d260d (upstream PR 6213), d923dd3a4 (upstream PR 7514), 06802049b
 *     (upstream PR 7589), 52a08daf0's item names (upstream PR 6507), 63859efa4
 *     (upstream PR 6335) and the Hell Mode preset of a57cdc6f7 (upstream PR
 *     6570). Two tricks are appended (RT_DC_ALCOVE_GS, tag DCAGSLS, and
 *     RT_GV_HOOKSHOT_BRIDGE, tag GVHSBrg), so worlds with either on can move;
 *     an adult's Hookshot-only Gerudo Valley bridge now needs the bridge trick,
 *     not Item Extension, so worlds with Item Extension on can move; worlds with
 *     Visible Collision or Boulder Collision on and a Master Quest Dodongo's
 *     Cavern can move. Link's Pocket Reward Type is appended as
 *     RSK_LINKS_POCKET_REWARD (288); a world with Stone or Medallion moves, and
 *     its settings hash with it, where the dungeon-reward draw reads it (End of
 *     Dungeons, or Link's Pocket on Dungeon Reward outside Vanilla); the default
 *     and any value elsewhere fold no settings line and draw no number. Shuffle
 *     Grass's last value text is "All Grass", which the settings fold reads, so
 *     every world with All Grass gets a new settings hash and fill seed. Worlds
 *     made from the Hell Mode preset move. DEFAULT worlds and every golden do
 *     not move. Names that files store keep loading: the option name "Sleeping
 *     Waterfall" (now Sleepless Waterfall; config version 13 moves its two
 *     CVars), the value text "All Grass/Bushes", the nine old grotto gossip
 *     stone and stone fairy spoiler names and the six old French
 *     item names stay load keys. Spoiler logs are written with the new names.
 */
#define RSBS_GENERATOR_VERSION 8u

/**
 * The first generator whose worlds name the Thieves' Hideout as its own hint area
 * and name hinted items by their hint text at the seed's Hint Clarity (lane
 * w8-default; Ship of Harkinian 5a8c6d036 and ca38dba19). A file whose frozen
 * fingerprint was stamped by an older generator was made by a released build
 * (v0.5.3-alpha shipped generator 7) and keeps what it said: the hideout's checks
 * stay in Gerudo's Fortress and item hints keep their item names. Retire the
 * legacy paths once no generator-7 file is supported.
 */
#define RSBS_GENERATOR_W8_DEFAULT_TEXT 8u

/**
 * The fingerprint formula at an explicit generator version:
 *
 *   version 0:  Hash( canonical(rec) || ":" || LE32(settingsHash) || ":" || LE32(mmProfileDigest) )
 *   version n:  Hash( canonical(rec) || ":" || LE32(settingsHash) || ":" || LE32(mmProfileDigest) ||
 *                     ":" || LE32(n) )
 *
 * with the same zero displacement. Combo_ComputeComboSettingsHash is this at
 * RSBS_GENERATOR_VERSION. Pure.
 */
uint32_t Combo_ComputeComboSettingsHashForGenerator(const ComboSettingsRecord* rec, uint32_t sharedRandoSettingsHash,
                                                    uint32_t mmProfileDigest, uint32_t generatorVersion);

/**
 * The generator version whose formula reproduces @p storedHash over this record
 * and these half-digests: 0 (legacy, pre-#1003) through RSBS_GENERATOR_VERSION,
 * or -1 when none does (damage, or a newer generator than this build's). Pure.
 */
int Combo_ComboSettingsHashGeneratorVersion(const ComboSettingsRecord* rec, uint32_t sharedRandoSettingsHash,
                                            uint32_t mmProfileDigest, uint32_t storedHash);

/**
 * The resident fingerprint WITHOUT its generator label: what the single bag
 * folds into its seed (combo_single_bag.c), so a generator-version bump moves
 * no placement. When the resident comboSettingsHash is a version-n fingerprint
 * of the resident record (n >= 1), this is the version-0 value of the same
 * record; otherwise (a legacy fingerprint, an unfrozen record, zero, or a value
 * no version reproduces) it is comboSettingsHash itself, unchanged, which is
 * exactly what the bag folded before #1003. Both legs fold the resident item
 * rules (#976), as the stamp does.
 */
uint32_t Combo_ComboSettingsWorldHash(void);

/**
 * The generator version that stamped the RESIDENT world's fingerprint: the
 * version whose formula reproduces gComboCtx.comboSettingsHash over the resident
 * record, both item-rule words and both half-digests
 * (Combo_ComboSettingsHashGeneratorVersionEx2). RSBS_GENERATOR_VERSION when no
 * world is resident (the record not frozen, or no fingerprint stamped), which is
 * what a creation in progress before its freeze, and every ROM-free caller,
 * reads; also RSBS_GENERATOR_VERSION when no version reproduces the stamp (such
 * a file is refused at load). A creation freezes and stamps at this build's
 * version before its fill and its hints (playthrough.cpp), so generation reads
 * this build's version.
 */
int Combo_ResidentGeneratorVersion(void);

/** Combo_ResidentGeneratorVersion() >= RSBS_GENERATOR_W8_DEFAULT_TEXT: whether
 *  the resident world names the Thieves' Hideout as its own hint area and names
 *  hinted items by their hint text at its clarity (lane w8-default). false only
 *  for a file a released generator (7 or earlier) made. */
bool Combo_ResidentWorldIsW8DefaultText(void);

/**
 * Freeze @p rec into gComboCtx as this world's combo identity, then compute and
 * stamp comboSettingsHash over it and BOTH half-digests.
 *
 * CALL ORDER IS LOAD-BEARING (ADR 0011 decision 4.1): the creation event must
 * have stamped sharedRandoSettingsHash and mmProfileDigest FIRST, because the
 * fingerprint folds them and a hash computed earlier folds a term that has not
 * been decided yet. The creation event's order is therefore: resolve the combo
 * record -> stamp sharedRandoSettingsHash -> stamp mmProfileDigest -> call this.
 *
 * Forces formatVersion to RSBS_COMBO_SETTINGS_FORMAT_VERSION: a caller must not
 * be able to freeze a record that reads as absent.
 *
 * @return the stamped comboSettingsHash (always nonzero).
 */
uint32_t Combo_FreezeComboSettings(const ComboSettingsRecord* rec);

/**
 * Combo_FreezeComboSettings with the cross-game item rules (#976): freezes @p rec
 * AND @p rules into gComboCtx, then stamps the fingerprint over both. The
 * creation event calls this one (Playthrough_Init: resolve both -> freeze).
 * NULL @p rules freezes every rule off, which is what Combo_FreezeComboSettings
 * does for every caller that predates the rules; NULL @p rec resolves the combo
 * record from the session, as Combo_FreezeComboSettings(NULL) does.
 */
uint32_t Combo_FreezeComboSettingsEx(const ComboSettingsRecord* rec, const ComboItemRulesRecord* rules);

/**
 * Combo_FreezeComboSettingsEx with the second rules word (#1169 XW2): freezes
 * @p rules2 into gComboCtx.comboItemRules2 in the same act and stamps the
 * fingerprint over all three. Combo_FreezeComboSettingsEx is this with 0 (every
 * second-word rule off). The creation event calls this one with
 * Combo_ResolveComboItemRules2, after refusing any word
 * Combo_ComboItemRules2Refused names, so it freezes no hidden bit and no
 * unallocated one: 0 unless a Cross-Game Songs row or a Shared Sun's / Saria's
 * Song row (offered since #1587 stage C) is on.
 */
uint32_t Combo_FreezeComboSettingsEx2(const ComboSettingsRecord* rec, const ComboItemRulesRecord* rules,
                                      uint32_t rules2);

/**
 * THE CREATION FREEZE'S RECORDS, as one unit for its two failure exits (#976
 * review F1). The creation event writes four combo-level fields beside the
 * identity: the combo record, its fingerprint, the O10 triforce record and the
 * cross-game item rules. A failed generation must leave all four exactly as they
 * were (Playthrough_Init's rollback: snapshot, then restore), and a failed
 * creation must retract all four (RetractFailedPairedCreation). Both exits go
 * through these three functions, so a field the freeze gains is undone by
 * every exit at once: a rule left behind beside a restored fingerprint reads
 * as FINGERPRINT damage, and one left behind an ABSENT record is carried by the
 * KEEP invalidation onto disk. Those two exits are the only callers.
 */
typedef struct ComboCreationRecords {
    ComboSettingsRecord comboSettings;
    uint32_t comboSettingsHash;
    ComboTriforceRecord comboTriforce;
    ComboItemRulesRecord comboItemRules;
    uint8_t comboFillWallets;              // #1284: the pair's fill-wallets rule, frozen in the same act
    ComboWothRecord comboWoth;             // #1439: the pair's Way of the Hero, written by the same creation's fill
    ComboItemRules2Record comboItemRules2; // #1169 XW2: the second rules word, frozen with the first
    ComboOoTWarpRecord comboOoTWarps; // #1169 XW7: the OoT warp songs as MM plays them, written by the same creation
    ComboSharedHostRecord comboSharedHosts; // #1839: each shared family's host, written by the same creation
} ComboCreationRecords;

/** Copy the creation records (every ComboCreationRecords field) out of gComboCtx into @p out. */
void Combo_SnapshotCreationRecords(ComboCreationRecords* out);

/** Put the creation records of @p in back into gComboCtx. */
void Combo_RestoreCreationRecords(const ComboCreationRecords* in);

/**
 * Retract the creation records: every byte zero, which is how a world with
 * no frozen record stores each of them (formatVersion 0 is the combo record's
 * ABSENT tag, ADR 0011 decision 4.2).
 */
void Combo_RetractCreationRecords(void);

/**
 * Recompute comboSettingsHash from the RESIDENT record and the two resident
 * half-digests, and stamp it. Used by Combo_FreezeComboSettings and by the O5
 * transitional writer; exposed so a caller that re-stamps a half-digest can
 * restore the fingerprint's ordering invariant without re-freezing the record.
 * A no-op returning 0 when the record is not frozen.
 */
uint32_t Combo_StampComboSettingsHash(void);

/**
 * THE O5 TRANSITIONAL WRITER (ADR 0011 decision 4.4). A paired file whose
 * record reads absent (formatVersion == 0) predates this carve; it was
 * generated when there was only ever ONE rule set, so it freezes the SHIPPED
 * DEFAULTS at its FIRST CROSSING and compares normally thereafter. This is the
 * ResolvePairedProfile precedent applied verbatim — the one transitional writer
 * besides the creation event.
 *
 * Refusing legacy pairs instead would orphan every already-written paired
 * .redsave to detect a divergence that cannot have happened.
 *
 * Does nothing (returning 0) when there is no live pairing or the record is
 * already frozen — so a second crossing COMPARES rather than re-freezes, which
 * is the property that makes 4.4 a behaviour and not a promise.
 *
 * @return 1 if this call froze the defaults, 0 otherwise.
 */
int Combo_FreezeLegacyComboSettings(void);

// ---- Field-level divergence (ADR 0011 decision 1.1 justification 2) --------
//
// A refusal that can only say "something diverged" is the un-repairable case
// ADR 0009 accepted for want of an alternative. Twelve stored bytes buy the
// alternative, and they only buy it if something DIFFS them — so this is a
// scheduled surface with its own test lock, not an implied benefit of the carve.

#define RSBS_COMBO_DIVERGE_DIRECTION 0x0001u
#define RSBS_COMBO_DIVERGE_POOL_SIZE_OOT 0x0002u
#define RSBS_COMBO_DIVERGE_POOL_SIZE_MM 0x0004u
#define RSBS_COMBO_DIVERGE_ITEM_CLASS_OOT 0x0008u
#define RSBS_COMBO_DIVERGE_ITEM_CLASS_MM 0x0010u
#define RSBS_COMBO_DIVERGE_GOAL 0x0020u
#define RSBS_COMBO_DIVERGE_LOGIC_RUNG 0x0040u
/** Some UNALLOCATED bit of comboFlags differs — a state a formatVersion-1
 *  record may not be in, so it is named for the byte rather than for a rule.
 *  The value is the one `spare0` carried before byte 10 was spent (#668): the
 *  byte, its offset and its canonical position are unchanged, only its name and
 *  its meaning are, and a runtime bit that is not .redsave format is free to be
 *  renamed where a stored one would not be. */
#define RSBS_COMBO_DIVERGE_COMBO_FLAGS 0x0080u
#define RSBS_COMBO_DIVERGE_SPARE1 0x0100u
/** The frozen record carries a formatVersion this build does not understand, so
 *  its fields cannot be compared at all. Refuse; never guess. */
#define RSBS_COMBO_DIVERGE_UNREADABLE 0x0200u
/** The stored comboSettingsHash is not the fingerprint its own resident record
 *  and half-digests produce. Set only by the session-level diff, because it is
 *  a property of gComboCtx rather than of two records. */
#define RSBS_COMBO_DIVERGE_FINGERPRINT 0x0400u
/** The shared-ocarina rule differs (#668). A BIT of comboFlags gets its own
 *  divergence bit rather than hiding inside the byte's, because decision 1.1's
 *  whole justification for storing twelve bytes is that the refusal can name
 *  WHICH RULE diverged — and "comboFlags" is a field name, not a rule. Since
 *  #879 retired the rule only a raw two-record diff reports it: the session
 *  compare takes the live bit from the file (Combo_ComboSettingsDivergenceFor). */
#define RSBS_COMBO_DIVERGE_SHARED_OCARINA 0x0800u
/** The frozen triforce-hunt record (ADR 0010 answer O10, ComboTriforceRecord)
 *  does not agree with the combo record beside it or with the half its own game
 *  re-derives: a hunt goal with no valid record, a record under any other goal,
 *  or a half that is not what that game's frozen settings produce. DAMAGE, not a
 *  session change: the record is written once by the creation event from inputs
 *  the fingerprint and the MM profile digest already pin, so a disagreement here
 *  is the stored identity contradicting itself. See triforce_hunt.h. */
#define RSBS_COMBO_DIVERGE_TRIFORCE 0x1000u
/** The Shared Kokiri Sword rule differs (#886): the frozen record's
 *  RSBS_COMBO_FLAG_SHARED_KOKIRI_SWORD bit is not the live resolution's. A
 *  SESSION divergence, like the goal and the direction: the key authors it, so
 *  a load restores it from the file (Combo_ComboSettingsRestorableMask). Named
 *  for the rule, not for comboFlags, for RSBS_COMBO_DIVERGE_SHARED_OCARINA's
 *  reason. */
#define RSBS_COMBO_DIVERGE_SHARED_KOKIRI_SWORD 0x2000u
/** The frozen cross-game item rules' crossItemFlags differ from the live
 *  resolution's (#976). One bit for the whole bitset rather than one per rule:
 *  the field-name table must stay contiguous and the u32 has 18 bits left, fewer
 *  than the rules; Combo_ComboItemRuleName names each one. Until a
 *  key authors the rules (epic #975 P2) no load can restore it, so a file a later
 *  build made with a rule on is refused here, by name. #1169 XW2: the SECOND
 *  rules word (gComboCtx.comboItemRules2) diverges under this bit too, so the
 *  field table, the refusal toasts and every combination the toast-fit row draws
 *  are unchanged; Combo_ComboItemRule2Name names its rules. */
#define RSBS_COMBO_DIVERGE_CROSS_ITEM_FLAGS 0x4000u
/** The frozen Blast Mask cooldown differs from the live resolution's (#976). */
#define RSBS_COMBO_DIVERGE_BLAST_MASK_COOLDOWN 0x8000u
/** A spare byte of the frozen item rules is nonzero, or differs: a record this
 *  build cannot fully read, from a later build (#976). */
#define RSBS_COMBO_DIVERGE_ITEM_RULES_SPARE 0x10000u
/** The [Both Games] Triforce Pieces / Triforce Goal rows (#1389) differ from the
 *  pieces and goal a frozen triforce-hunt world's record describes
 *  (Combo_TriforceCountsDivergence, triforce_hunt.h). A SESSION divergence, like
 *  the goal: the two keys author it, so a load restores them from the file. Set
 *  by the load's check; the arrival compares MM's half instead
 *  (Combo_TriforceHalfDiverges), which these keys decide. */
#define RSBS_COMBO_DIVERGE_TRIFORCE_COUNTS 0x20000u

/**
 * Which item-rule FIELDS differ between a frozen record and a live resolution,
 * as RSBS_COMBO_DIVERGE_CROSS_ITEM_FLAGS / _BLAST_MASK_COOLDOWN /
 * _ITEM_RULES_SPARE bits (#976). NULL on either side is all clear. 0 means the
 * same rules.
 */
uint32_t Combo_ComboItemRulesDivergenceBetween(const ComboItemRulesRecord* frozen, const ComboItemRulesRecord* live);

/**
 * Which FIELDS differ between a frozen record and a live resolution, as
 * RSBS_COMBO_DIVERGE_* bits. 0 means "these are the same rules".
 *
 * Fields are compared at the LOWER of the two format versions: a field
 * introduced at version N is authoritative only in a record at version >= N, so
 * comparing it against an older record would refuse a world for carrying rules
 * that did not exist when it was made. A frozen record NEWER than this build
 * yields RSBS_COMBO_DIVERGE_UNREADABLE alone.
 *
 * An ABSENT frozen record (formatVersion == 0) yields 0 — it is exempt from
 * comparison until the O5 writer freezes it, which is decision 4.2's meaning of
 * zero, not a silent pass.
 */
uint32_t Combo_ComboSettingsDivergenceBetween(const ComboSettingsRecord* frozen, const ComboSettingsRecord* live);

/**
 * The full diff for ONE stored identity: @p frozen against the live resolution,
 * PLUS the fingerprint cross-check (RSBS_COMBO_DIVERGE_FINGERPRINT) recomputed
 * from that identity's OWN three terms.
 *
 * Takes the terms explicitly rather than reading gComboCtx so the .redsave LOAD
 * path can run it over the record it just read, BEFORE committing those bytes
 * over the resident context — a check that had to read the destination would be
 * checking the wrong world.
 *
 * The fingerprint cross-check is not redundant with the field diff: the record,
 * the two half-digests and the stored hash all ride the SAME Tier-1 write, so a
 * disagreement between them is not a settings change — it is a record and a hash
 * that describe different worlds.
 */
uint32_t Combo_ComboSettingsDivergenceFor(const ComboSettingsRecord* frozen, uint32_t storedHash,
                                          uint32_t sharedRandoSettingsHash, uint32_t mmProfileDigest);

/**
 * Combo_ComboSettingsDivergenceFor over BOTH frozen records (#976): the combo
 * record's field diff, the item rules' field diff against
 * Combo_ResolveComboItemRules, and the fingerprint cross-check recomputed with
 * the rules folded (Combo_ComputeComboSettingsHashEx). The load path calls this
 * over the records it just read; the session diff over the resident ones. NULL
 * @p frozenRules is all clear, which makes this exactly
 * Combo_ComboSettingsDivergenceFor (that function is this one with NULL).
 */
uint32_t Combo_ComboSettingsDivergenceForEx(const ComboSettingsRecord* frozen, const ComboItemRulesRecord* frozenRules,
                                            uint32_t storedHash, uint32_t sharedRandoSettingsHash,
                                            uint32_t mmProfileDigest);

/**
 * Combo_ComboSettingsDivergenceForEx over the second rules word too (#1169 XW2):
 * @p frozenRules2 against Combo_ResolveComboItemRules2 (a difference sets
 * RSBS_COMBO_DIVERGE_CROSS_ITEM_FLAGS, the bitset bit both words share), and the
 * fingerprint cross-check with the word folded
 * (Combo_ComboSettingsHashGeneratorVersionEx2). A frozen word this build refuses
 * (Combo_ComboItemRules2Refused) sets that bit too, even when the session's keys
 * equal it, so the load and the arrival refuse it as another build's whatever
 * the keys say. The Ex form is this with 0 (never refused), so a caller holding
 * a record from before the carve (or any rules-off world) gets exactly what it
 * got before. The load path and the session diff call this one.
 */
uint32_t Combo_ComboSettingsDivergenceForEx2(const ComboSettingsRecord* frozen, const ComboItemRulesRecord* frozenRules,
                                             uint32_t frozenRules2, uint32_t storedHash,
                                             uint32_t sharedRandoSettingsHash, uint32_t mmProfileDigest);

/**
 * The session-level diff the arrival refusal calls: Combo_ComboSettingsDivergenceFor
 * over the RESIDENT gComboCtx identity. 0 when nothing is frozen (exempt).
 * Since #1169 XW12 it also sets RSBS_COMBO_DIVERGE_CROSS_ITEM_FLAGS for a pair
 * that breaks the warp-song record invariant (Combo_MMWarpSongRecordBroken):
 * a Majora's Mask warp-song rule on with no PRESENT record.
 */
uint32_t Combo_ComboSettingsDivergence(void);

/** The field name for ONE RSBS_COMBO_DIVERGE_* bit ("direction",
 *  "poolSizeOoT", ...). Never NULL; an unknown bit reports "(unknown)". */
const char* Combo_ComboSettingsDivergenceFieldName(uint32_t bit);

/**
 * Render EVERY set bit of @p bits as a comma-separated field list into @p out —
 * what the refusal notification and log line say instead of "something
 * diverged". Always NUL-terminates when len > 0; writes "(none)" for 0.
 * @return the number of named fields.
 */
int Combo_ComboSettingsDivergenceDescribe(uint32_t bits, char* out, size_t len);

/**
 * Does a divergence bitset describe DAMAGE to the stored identity — an
 * unreadable record, or a fingerprint its own record and half-digests do not
 * produce — rather than a SESSION that diverged from a healthy file (field
 * bits only)? Both are refused; they must be HANDLED differently. A damaged
 * file is evidence to quarantine. A healthy file met by a divergent session is
 * precisely what must be left in place: RefuseSlotIdentity's contract (save.h)
 * is that an identity refusal "quarantines NOTHING — the on-disk .redsave is
 * healthy and is precisely what must be protected".
 *
 * Load-bearing from increment 2 on: with the tier-4 keys authorable, a
 * field-only divergence at LOAD is the ordinary case — the player changed a
 * rule at the title screen and then loaded an older paired file — not the
 * damage case it could only be while the resolver was constant. A load path
 * that quarantines on it renames a healthy save away.
 */
bool Combo_ComboSettingsDivergenceIsDamage(uint32_t bits);

/**
 * The pairing header for the combo pane (ADR 0011 increment 2) and for any
 * renderer — the twin of Combo_MMProfileSummary, reading gComboCtx and nothing
 * else (ADR 0008 rule 5).
 *
 * `frozen == false` with `paired == true` marks a LEGACY pre-carve pair that has
 * not crossed yet. ADR 0004 §6 state 4 requires the value shown post-creation to
 * come FROM THE SAVE rather than from the CVar — after creation the two may
 * legitimately differ, and the save is the one the world was built from — which
 * is exactly why the record exists and a digest could not have served.
 */
typedef struct {
    bool paired;
    bool frozen;
    ComboSettingsRecord record;
    uint32_t comboSettingsHash;
    ComboItemRulesRecord itemRules; // #976: the frozen cross-game item rules (all clear when none)
} ComboSettingsSummary;

/** Fill @p out with the combo-settings header. NULL @p out is ignored. */
void Combo_ComboSettingsSummary(ComboSettingsSummary* out);

/**
 * Record "MM check `mmCheckId` hosts `item`". Rejects (returning -1) an unset
 * item tag, an mmCheckId of 0 (MM's RC_UNKNOWN), a full table, or a duplicate
 * mmCheckId — one check hosts at most one foreign item.
 * @return the slot index used (>= 0), or -1.
 */
int Combo_SetForeignPlacement(uint16_t mmCheckId, SharedItem item);

/**
 * The foreign item hosted by MM check `mmCheckId`, or NULL if that check hosts
 * none. The returned pointer aliases gComboCtx or the crossing store (read-only
 * use).
 *
 * TWO SOURCES, PINNED FIRST (ADR 0010 O7). The pinned forward table answers
 * first; a host it does not list falls back to the crossing store
 * (crossing_store.h, Combo_Crossings_Lookup), which is where the single-bag
 * coordinator's placements persist. Both give paths (MM's CheckQueue foreign
 * branch and OoT's RC-queue drain) read through this accessor and its OoT twin,
 * so they honour coordinator crossings without a change of their own, and the
 * pinned lookup keeps working until lane K11 retires the pools. The two
 * sources never overlap in a real world (K11 replaces the pinned passes with
 * the coordinator); if they did, the pinned row would win.
 *
 * NOT every reader wants both. A reader that serializes the PINNED table for a
 * loader that rebuilds the pinned table (MM's spoiler "foreign" section, which
 * Apply.cpp's ReconstructForeignPlacements reads back by pool name and caps at
 * RSBS_FOREIGN_PLACEMENT_CAP) must use Combo_GetPinnedForeignPlacementForCheck:
 * the crossing store has its own spoiler section (combo.crossingStore).
 */
const SharedItem* Combo_GetForeignPlacementForCheck(uint16_t mmCheckId);

/**
 * The PINNED forward table's row for `mmCheckId`, or NULL: no crossing-store
 * fallback. For writers of the pinned table's own serializations (see above).
 */
const SharedItem* Combo_GetPinnedForeignPlacementForCheck(uint16_t mmCheckId);

/** Number of occupied placement slots. */
int Combo_CountForeignPlacements(void);

/**
 * Wipe the MM-hosted placement table. Called by MM's placement pass before
 * re-placing (a re-generated MM world must not inherit a previous world's
 * placements). Does NOT touch the OoT-hosted table — the two directions are
 * generated independently, and session-wide retirement is handled by
 * Context_InvalidateSessionState / ComboContext_Init, which memset the whole
 * struct and therefore cover both (ADR 0009).
 */
void Combo_ClearForeignPlacements(void);

// ============================================================================
// Reverse-direction placement table (gComboCtx.foreignPlacementsOoT, #493)
// ============================================================================
//
// The mirror of the four accessors above, keyed by an OoT RandomizerCheck
// hosting an MM item. A SEPARATE KEY SPACE, not a second half of the same
// array: an OoT RC and an MM RC are unrelated enumerations that collide freely
// as raw u16s, so nothing may look one table up with the other's accessor. The
// direction is the accessor; that is what stands in for the host-discriminator
// byte ComboForeignPlacement cannot grow (ADR 0009 decision 3).

/**
 * Record "OoT check `ootCheckId` hosts `item`" (item.originGame == GAME_MM for
 * the reverse direction). Same rejections as the forward accessor: an unset
 * item tag, a check id of 0 (RC_UNKNOWN), a full table, or a duplicate check id.
 * @return the slot index used (>= 0), or -1.
 */
int Combo_SetForeignPlacementOoT(uint16_t ootCheckId, SharedItem item);

/**
 * The foreign item hosted by OoT check `ootCheckId`, or NULL if that check
 * hosts none. The returned pointer aliases gComboCtx or the crossing store
 * (read-only use). Pinned reverse table first, then the crossing store: the
 * same two-source rule as Combo_GetForeignPlacementForCheck.
 */
const SharedItem* Combo_GetForeignPlacementForOoTCheck(uint16_t ootCheckId);

/**
 * THE OoT CROSSING PENDING SET (#1635; gComboCtx.crossingPendingOoT, context.h).
 * One bit per OoT-hosted crossing row (Combo_Crossings_HostRow): the host was
 * handed to the RC-queue drain (queued by a flag-set hook, or held for a full
 * outbox) and its outbox row is not written yet. The durable twin of the
 * drain's RAM queue and hold list, as MM's RANDO_SAVE_CHECKS[rc].eligible is of
 * CheckQueue's.
 *
 *  - Set: 1 when the bit is set (or already was), 0 when the host has no
 *    crossing row (none at all, or only a pinned reverse-table placement,
 *    which is logged: such a host keeps the RAM-only behaviour).
 *  - Clear: OoT_Rando_Foreign_RecordPickup clears it in the same call that
 *    writes the outbox row, credits the pool, or degrades the host with no
 *    pairing; the load restore clears a bit whose host flag is unset.
 *  - Test / Count: the reconcile never promotes a pending host to found, and
 *    the load restore queues every pending host whose flag is set.
 * The Row forms take the row index directly (the load restore walks rows).
 */
int Combo_CrossingPendingOoT_Set(uint16_t ootCheckId);
void Combo_CrossingPendingOoT_Clear(uint16_t ootCheckId);
bool Combo_CrossingPendingOoT_Test(uint16_t ootCheckId);
int Combo_CrossingPendingOoT_Count(void);
bool Combo_CrossingPendingOoT_TestRow(int row);
void Combo_CrossingPendingOoT_ClearRow(int row);

// ============================================================================
// Names for ANY item and check (ADR 0010 O7)
// ============================================================================
//
// Under the single bag a crossing can be any progression item on any check. The
// one spoiler, the trackers and the pickup text all print crossings by name,
// and src/common cannot learn a name without a game header (ADR 0002). So each
// game's engine TU, where its enums ARE in scope, registers a describer, the
// way the engines themselves register: a file-scope registrar that stores a
// pointer and calls nothing. Combo_GetForeignItemName (above) is this surface
// under its older name, kept for its callers.

typedef struct {
    /** Stable display name of `id` in this game's item id-space, or NULL. */
    const char* (*itemName)(uint16_t id);
    /** Stable display name of `check` in this game's check id-space, or NULL. */
    const char* (*checkName)(uint16_t check);
    /** The article a pickup sentence puts before itemName(id) ("the ", "a ",
     *  "an " or ""; it carries its own trailing space), or NULL. Optional. */
    const char* (*itemArticle)(uint16_t id);
    /** The arrival-toast icon key for `id` IN THIS GAME's own notification
     *  overlay, or NULL for a text-only toast. Optional. */
    const char* (*itemIcon)(uint16_t id);
    /** #1481: the id a pickup or shop in the OTHER game shows for `id` when
     *  `ahead` un-redeemed crossings of the same id come before it (a
     *  Progressive Time shown as the half-day it will grant), or `id` itself to
     *  show the item as placed. Display only: the crossing record keeps `id`.
     *  An id answered as itself at `ahead` 0 must be answered as itself at
     *  every `ahead` (Combo_PresentForeignItem skips its slot scan on that).
     *  Optional (NULL: always `id`). */
    uint16_t (*presentItem)(uint16_t id, int ahead);
} ComboGameDescriber;

/** Register (or, with NULL, un-register) `game`'s describer. A non-game is ignored. */
void Combo_RegisterGameDescriber(uint8_t game, const ComboGameDescriber* describer);

/** The item's name through its origin game's describer. NULL for an
 *  unregistered game or an id the describer does not know. */
const char* Combo_DescribeItemName(SharedItem item);

/** The article in front of Combo_DescribeItemName's result, through the origin
 *  game's describer: what Combo_GetForeignItemArticle gives every item but a pack
 *  named by its count (#1160). NULL as Combo_DescribeItemName. */
const char* Combo_DescribeItemArticle(SharedItem item);

/**
 * #1481: the item a pickup, its toast or a shop in the host game shows for
 * crossing item `item`: what the origin game's presentItem answers, given how
 * many un-redeemed shared-item slots of the same origin and id come before it.
 * `recorded` is true when `item`'s own crossing is already in the array (the
 * drain records before it shows, so that slot is the last one and is not
 * counted), false for a check not yet collected (a shelf, a shop text). The
 * result keeps `item`'s origin and flags. `item` unchanged when the origin game
 * has no presentItem. Display only: nothing is written.
 */
SharedItem Combo_PresentForeignItem(SharedItem item, bool recorded);

/** The name of `check` in `hostGame`'s check id-space through that game's
 *  describer, or NULL. */
const char* Combo_DescribeCheckName(uint8_t hostGame, uint16_t check);

/** Number of occupied OoT-hosted placement slots. */
int Combo_CountForeignPlacementsOoT(void);

/**
 * Wipe the OoT-hosted placement table. Called by OoT's placement pass before
 * re-placing. Does NOT touch the MM-hosted table — see the note on
 * Combo_ClearForeignPlacements.
 */
void Combo_ClearForeignPlacementsOoT(void);

/**
 * OoT-side redemption give (defined in ForeignItemsSingleExe.cpp): resolve the
 * RG_* id to its GetItemEntry — progressive items resolve against the LIVE
 * save, the same path SoH's own in-game gives take — and hand it to the
 * matching give routine (OoT_Item_Give for vanilla-equivalent entries,
 * Randomizer_Item_Give for MOD_RANDOMIZER entries).
 *
 * #1652 A1: a stick or nut pack (RG_DEKU_STICK_1, RG_DEKU_NUTS_5/10 and their
 * RG_BUY_* twins) redeemed while the pair's frozen bag gate holds OoT's sticks
 * (nuts) out (Combo_SharedBagGateClosed over OoT's own tier) is given as a blue
 * rupee instead, OoT's own chest rule for an item it cannot obtain yet
 * (CANT_OBTAIN_NEED_UPGRADE), never dropped by OoT_Item_Give's refusal.
 * @return 1 if the item was given, 2 if it was given as that blue rupee (the
 *         caller announces it), 0 if the give path was unavailable (logged;
 *         the redemption bit is set by the caller's consumer either way).
 */
int OoT_ForeignItem_Give(uint16_t rgId);

/** #1652 A1: the shared tier kind (RSBS_SHARED_RES_STICK_TIER / _NUT_TIER) whose
 *  bag gate a crossed OoT pack @p rgId is held by, or 0 for every other id
 *  (defined in OoT's ForeignItemsSingleExe.cpp beside the give that asks it).
 *  #1702 C8: RSBS_SHARED_RES_BOMBCHU_BAG_TIER for OoT's Bombchu packs (RG_BOMBCHU_5
 *  / _10 / _20, RG_BUY_BOMBCHUS_10 / _20), gated only in a file that shares the
 *  pair's one Bombchu Bag. */
uint8_t OoT_ForeignItem_BagGateKind(uint16_t rgId);

/** #1788: the twin for a crossed MM pack @p riId: RSBS_SHARED_RES_STICK_TIER for
 *  RI_DEKU_STICK / _STICKS_5, RSBS_SHARED_RES_NUT_TIER for RI_DEKU_NUT / _NUTS_5 /
 *  _NUTS_10, 0 for every other id (defined in MM's ForeignItemsSingleExe.cpp
 *  beside MM_ForeignItem_RedeemAs, so MM's enum stays out of OoT's TUs). OoT's
 *  shelf asks it (OoT_Rando_ShopShelfForeignLocked) to refuse such a sale before
 *  the pair's bag, as OoTMM does (item_buy.c isItemBuyable). #1702 C8:
 *  RSBS_SHARED_RES_BOMBCHU_BAG_TIER for RI_BOMBCHU / _5 / _10. */
uint8_t MM_ForeignItem_BagGateKind(uint16_t riId);

/**
 * THE REVERSE DIRECTION'S GIVE-PATH CORE (#493) — the exact twin of
 * MM_Rando_Foreign_RecordPickup, and the OoT counterpart of
 * Rando::Foreign::RecordForeignPickup.
 *
 * "OoT check @p rc was just collected; if it hosts an MM-origin foreign item,
 * author the durable crossing." Called by the RC-queue drain
 * (soh/Enhancements/randomizer/hook_handlers.cpp) — which is where OoT's rando
 * delivers CHEST checks, the only host class the OoT engine's hostAcceptsForeign
 * admits for a crossing,
 * because the vanilla chest give is suppressed for a shuffled location
 * (VB_GIVE_ITEM_FROM_CHEST) and the item is granted from the queue instead.
 *
 * ONE PRODUCTION FUNCTION, TWO CALLERS: the hook and the ForeignItemGiveReverse
 * lock. That is the whole reason it is extracted — a lock that reached the
 * placement table directly would assert the accessors and never the give.
 *
 * Records nothing when the check hosts no foreign item, and REFUSES to record
 * when there is no live cross-game pairing (the #610 rule, which the forward
 * direction has carried since that fix and this one did not): a record authored
 * with no paired world is redeemed by whichever world arrives next. The check
 * then degrades to the junk-class OoT item it physically holds.
 *
 * Presentation is deliberately NOT here — the caller emits the pickup toast and
 * marks the tracker, so a display-free tier can drive the record without
 * pretending to assert pixels.
 *
 * @return 1 if a durable crossing was authored, 0 otherwise.
 */
int OoT_Rando_Foreign_RecordPickup(uint16_t rc);

/**
 * THE FULL OUTBOX, OoT side (#1222). 1 when OoT check @p rc hosts an MM item, the
 * pairing is live, it has not delivered, and every shared row holds an item MM
 * has not redeemed (Combo_SharedItemCrossingHasRoom is false): the record would
 * be refused, so the RC-queue drain HOLDS the check (not collected, nothing
 * given) and this remembers it, and marks it pending (#1635); 0 otherwise (the
 * drain records as before).
 * OoT_Rando_Foreign_TakeReleasedHolds hands the held checks back, up to @p cap
 * into @p out, once a row is free again (after a crossing to Termina), and
 * forgets them; it returns how many it handed back. They stay pending until
 * their record.
 * OoT_Rando_Foreign_ClearHolds forgets every held check without handing any
 * back and leaves the pending set alone.
 *
 * THE HOLDS SURVIVE A QUIT (#1635). The hold list is RAM, but every held or
 * queued host is also in the durable pending set above, which every commit
 * carries. OoT_Rando_Foreign_RestoreHolds runs where a file load resets the
 * drain's queue (OnLoadGame): it forgets the RAM holds of the previous file and,
 * with a live pairing, walks the loaded file's pending set. A pending host whose
 * own collection flag is set in the loaded save is handed back (up to @p cap
 * into @p out) for the drain's queue, and a found tracker status it carries is
 * reset to unchecked first (pending wins: the newest commit holds no outbox row
 * for it). A pending host whose flag is unset loses its bit: the player opens it
 * again and its flag hook queues it again. With no live pairing nothing is
 * handed back and no bit moves. Returns how many it handed back.
 */
int OoT_Rando_Foreign_HoldPickup(uint16_t rc);
int OoT_Rando_Foreign_TakeReleasedHolds(uint16_t* out, int cap);
void OoT_Rando_Foreign_ClearHolds(void);
int OoT_Rando_Foreign_RestoreHolds(uint16_t* out, int cap);

/**
 * #1635: the flag-set hooks' half of the pending set. Called where a hook
 * queues OoT check @p rc for the RC-queue drain: when the check hosts an MM
 * item, its pending bit is set. Returns 1 when a bit is set, 0 otherwise.
 */
int OoT_Rando_Foreign_NotePending(uint16_t rc);

// ============================================================================
// THE VALUES-PUBLISHING SURFACE (ADR 0011 O8; solver-inventory P1/P5;
// ADR 0010 increment 2)
// ============================================================================
//
// WHAT WAS MISSING, EXACTLY. Reverse-pool criterion 3
// (games/mm/2s2h/Rando/ForeignItemsSingleExe.cpp) excludes the enemy/boss
// souls, the ocarina buttons, RI_ABILITY_SWIM and the clock items for ONE
// stated reason: "OoT's placement pass runs at OoT generation time — possibly
// before the paired MM world exists at all — so it CANNOT read MM's option
// profile". MM published a DIGEST of that profile and nothing else
// (MM_Rando_ComputeProfileStamp, Foreign.cpp), and a digest answers "did the
// rules change", never "what are the rules". ADR 0011 O8 chose (b): the
// narrowing is gated on the freeze preceding OoT's Fill() (delivered by this
// increment) PLUS a surface that publishes VALUES. This is that surface.
//
// WHY CAPABILITY BITS AND NOT OPTION VALUES. ADR 0002's boundary rule: an
// option id belongs to the game whose enum declares it, and src/common must
// never acquire an MM header to see one — the same rule the foreign pools and
// the options view-model follow. So the frozen profile is published as a small,
// GAME-NEUTRAL bitset naming the give CLASSES the world arms. The bits below
// are exactly the families criterion 3 names, one bit each, which keeps the
// surface the size of its only question. A publisher that needs a new family
// adds a bit; nothing here ever learns an id.
//
// SESSION SCOPE, ONE COMPUTATION, TWO PUBLISH POINTS. The caps are RAM-only —
// no .redsave field and no carve from reserved[] — because they are
// re-derivable from the frozen profile wherever that profile is resident.
// Published at the CREATION freeze from the CVar-resolved values, and
// re-published from the save's frozen RANDO_SAVE_OPTIONS when a hydrated MM
// half comes back in a later process. Both go through the one MM-side
// computation (MM_Rando_PublishProfileGiveCaps, combo_mm_options_view.h), for
// the same reason ResolveProfileValues is one computation behind both the
// creation stamp and the arrival compare.
//
// PUBLISHED-NESS IS A DISTINCT STATE from "published, all bits clear". An
// unpublished surface means "no MM profile has been frozen in this session",
// and a membership rule that read that as "the profile arms nothing" would
// narrow every pool to nothing on every process that never generated.
// Combo_ForeignGiveCapsPublished is that discriminator, and it is why this is
// not simply a uint32_t whose 0 would mean both things.

/** Enemy and boss soul shuffle (MM: RO_SHUFFLE_ENEMY_SOULS /
 *  RO_SHUFFLE_BOSS_SOULS). Unarmed, a soul give is a bare rando-inf flag with
 *  no meaning in the receiving world. */
#define RSBS_GIVECAP_SOULS 0x0001u
/** Ocarina-button shuffle (MM: RO_SHUFFLE_OCARINA_BUTTONS). */
#define RSBS_GIVECAP_OCARINA_BUTTONS 0x0002u
/** Swim-ability shuffle (MM: RO_SHUFFLE_SWIM). */
#define RSBS_GIVECAP_SWIM 0x0004u
/** Clock shuffle in the RANDOM clock mode (MM: RO_CLOCK_SHUFFLE on AND
 *  RO_CLOCK_SHUFFLE_PROGRESSIVE == RANDOM) — the concrete RI_TIME_* family.
 *  The progressive modes do not publish it: their logic reads ownership as a
 *  count of half-days owned in order, which a concrete out-of-order crossing
 *  would contradict (#681 review). */
#define RSBS_GIVECAP_CLOCKS 0x0008u
/** Clock shuffle in a PROGRESSIVE clock mode (#1437; MM: RO_CLOCK_SHUFFLE on AND
 *  RO_CLOCK_SHUFFLE_PROGRESSIVE == ASCENDING or DESCENDING) — RI_TIME_PROGRESSIVE
 *  alone, the one clock those pools hold. Its give resolves into the next
 *  half-day in the world's own order, so the count the logic reads stays true.
 *  Never published beside RSBS_GIVECAP_CLOCKS: the two modes exclude each other. */
#define RSBS_GIVECAP_CLOCKS_PROGRESSIVE 0x0010u
/** Every bit ALLOCATED: v1's four and the bits appended since (#1437's
 *  progressive clocks). Append only; an unallocated bit in a published word
 *  comes from a newer build and is masked off rather than reinterpreted. */
#define RSBS_GIVECAP_ALL_V1                                                                        \
    (RSBS_GIVECAP_SOULS | RSBS_GIVECAP_OCARINA_BUTTONS | RSBS_GIVECAP_SWIM | RSBS_GIVECAP_CLOCKS | \
     RSBS_GIVECAP_CLOCKS_PROGRESSIVE)

/**
 * Publish @p caps as the give capabilities of @p originGame's FROZEN option
 * profile. Idempotent; the last publish of a session wins, and during a
 * creation the freeze is the only writer.
 *
 * @param originGame GAME_OOT or GAME_MM — the game whose profile these are.
 * @param caps       an OR of RSBS_GIVECAP_*; unallocated bits are masked off.
 */
void Combo_PublishForeignGiveCaps(uint8_t originGame, uint32_t caps);

/** The published caps for @p originGame, or 0 when nothing is published. Always
 *  pair a nonzero test with Combo_ForeignGiveCapsPublished — see the block
 *  comment for why "unpublished" and "arms nothing" are different states. */
uint32_t Combo_ForeignGiveCaps(uint8_t originGame);

/** True once a profile freeze published caps for @p originGame this session. */
bool Combo_ForeignGiveCapsPublished(uint8_t originGame);

/** Does @p originGame's frozen profile arm EVERY bit in @p caps? False when
 *  nothing is published: an unpublished profile promises nothing, which is the
 *  conservative answer for a pool-membership rule. */
bool Combo_ForeignGiveCapsArm(uint8_t originGame, uint32_t caps);

/** Retire the session's published caps (a new creation, a session
 *  invalidation). */
void Combo_ClearForeignGiveCaps(void);

/**
 * Join the paired MM half onto OoT's spoiler document, producing the ONE
 * artifact per pair #564 V23 requires and #660 tracks. Defined MM-side
 * (Rando/Foreign.cpp), where MM's spoiler generator and schema live.
 *
 * Reads the JSON at @p ootSpoilerPath, adds a single top-level "combo" key
 * carrying the identity tuple, the frozen combo record, MM's whole spoiler and
 * BOTH crossing directions (plus the #583 shortfall), and writes it back. An
 * unknown top-level key is ignored by every existing OoT spoiler reader, which
 * is why augmenting was chosen over a new schema.
 *
 * A spoiler is a REPORT of the world, not part of it: every failure logs and
 * returns nonzero, and the creation succeeds regardless.
 *
 * @param ootSpoilerPath absolute path to the OoT spoiler just written.
 * @return 0 on success; negative on a missing path, an unreadable or
 *         unwritable file, or a malformed document.
 */
int MM_Rando_AugmentSpoilerWithPairedHalf(const char* ootSpoilerPath);
/** #564 V23: 1 when the file at @p path is another paired world's spoiler, after
 *  logging that @p refusedAction was not done; 0 otherwise (no file, unparseable,
 *  or no "combo" section). OoT's writer asks before writing a paired document. */
int MM_Rando_SpoilerBelongsToAnotherPair(const char* path, const char* refusedAction);
/** #1055: the name (no directory, no ".json") this pair's OoT spoiler is written
 *  under in the directory @p dir: @p seedName (return 0) unless that file is
 *  another pair's, then "<seedName>-<fingerprint>" (return 1, the fingerprint
 *  being comboSettingsHash as 8 uppercase hex digits) unless that one is another
 *  pair's too (return -1, both refusals logged, @p out empty); -2 on a bad
 *  argument. Writes nothing to disk. OoT's writer asks before writing a paired
 *  document. */
int MM_Rando_ChoosePairedSpoilerName(const char* dir, const char* seedName, char* out, size_t outCap);

#ifdef __cplusplus
}
#endif

#endif // RSBS_COMMON_FOREIGN_ITEMS_H
