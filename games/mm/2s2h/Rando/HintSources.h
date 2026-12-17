/**
 * Rando::HintSources — Majora's Mask's hint sources for the combined Hint
 * Tracker (#1475, lane H1).
 *
 * Single-exe only. MM's hints are made where they are read: a gossip stone in
 * its textbox hook (ActorBehavior/EnGs.cpp), each fixed-location hint in its
 * own (EnTalk, DmStk, EnZow, EnKgy, EnSsh, EnElfgrp, EnGirlA, EnTimeTag,
 * BankSignHint). This is the one
 * place that says, for every source of src/common's combo_hint_view.h
 * (RSBS_MM_HINT_SRC_*), what it says in a given world, and it is the code those
 * hooks run: a hook builds its text with FixedText (or, for a stone, EnGs.cpp's
 * resolver functions), so the tracker's text and the textbox's cannot drift.
 *
 * THE WORLD IS AN ARGUMENT. Every text here is built from the save table it is
 * handed (`checks`, a SaveContext image's RANDO_SAVE_CHECKS) rather than from
 * gSaveContext: MM's live save at talk time, the frozen MM half the combined
 * tracker reads while Ocarina of Time is played. The resolver (Resolve,
 * ResolveStone, FixedText with JunkName::Plain) reads nothing else of MM's: no
 * global Ship_Random draw, no live save, no save written, no hint changed.
 *
 * THE ONE DELIBERATE DIFFERENCE (JunkName). MM names its own junk padding
 * (RI_JUNK) "Junk (<junk item>)" (Rando::StaticData::GetItemName), and the
 * suffix is Rando::CurrentJunkItem's pick: drawn from MM's global stream, checked
 * against MM's live save, cached for 20 frames. The only hint texts that can name
 * it are the Bomb Shop's next-stock line and the West Clock Town bank sign, when
 * their slot holds MM's own RI_JUNK (junk filled there, or the check skipped or
 * excluded). Each of the two hooks keeps its own expression (JunkName::Textbox):
 * the Bomb Shop's is main's, byte for byte, and the bank sign's is this tree's
 * single-exe form (ShopOfferedItemName over GetItemName(item)); in both,
 * GetItemName runs, and draws, as the hook draws. The resolver names
 * that item "Junk" (JunkName::Plain), so the tracker reads the same text
 * without the frame's suffix. A slot whose OoT item crossed also holds RI_JUNK,
 * as a cover: both forms name the OoT item there, and the resolver never asks
 * GetItemName about the cover.
 *
 * THE READ HOOK. MarkRead is called by each hook as it shows a source's hint:
 * it sets the source's bit in the combo save record (ComboContext.mmHintsRead)
 * and marks every MM check the hint names Seen in MM's live save, as the Bomb
 * Shop's line already did (MarkCheckSeen), so the combined Check Tracker's MM
 * pane shows it. A check it names in Ocarina of Time (an MM item that crossed to
 * an OoT host) is marked Seen there (lane H2: Combo_HintMarkHostSeen, and OoT's
 * load seam derives it again from the read record).
 */
#ifndef RANDO_HINT_SOURCES_H
#define RANDO_HINT_SOURCES_H

#ifdef RSBS_SINGLE_EXECUTABLE

#include <cstdint>
#include <string>

#include "2s2h/Rando/Rando.h" // SaveContext, RandoSaveCheck, RandoCheckId, RandoItemId

#include "combo_hint_view.h" // src/common: RSBS_MM_HINT_SRC_*, ComboHintResolution

namespace Rando {
namespace HintSources {

// ---- The gossip stones (defined in ActorBehavior/EnGs.cpp, beside the stone table) ----

/** kMmGossipStones' row count (RSBS_MM_HINT_SRC_STONE_COUNT). */
int StoneCount();

/** Row `index` of kMmGossipStones: its scene and home x / z. False out of range. */
bool StoneAt(int index, int16_t* outScene, int16_t* outX, int16_t* outZ);

/**
 * What the free stone placed at row `index` says in the world (`checks`,
 * `finalSeed`): the pick GetRandomCheck makes (the same candidates, the same
 * stream, the same draw, FreeStonePickFrom) and the text FreeStoneHintText shows,
 * with its type, target and areas. Pure: MM's global stream is never touched.
 * False (out cleared) when the stone has no candidate to name (its hook then
 * shows nothing) or `index` is out of range.
 */
bool ResolveStone(const RandoSaveCheck* checks, uint32_t finalSeed, int index, ComboHintResolution* out);

/**
 * #1754 (2Ship's Moon Gossip Stones, upstream PR 1903): the mask number the stone
 * placed at row `index` carries (z_en_gs.c's unk_195, 1 for the Mask of Truth
 * .. 20 for the Giant's Mask, ITEM_MASK_TRUTH + n - 1), read off the scene actor
 * lists: one of the 20 stones in the Moon's four trials. 0 for every other row
 * and out of range.
 */
uint8_t StoneMoonMask(int index);

/**
 * #1754: what the Moon stone at row `index` says under RO_HINTS_MOON_GOSSIP_STONES
 * in the world `checks`: where its mask is (an MM check, an OoT check hosting it,
 * a shared family's host, or Link's pocket for a shared family the file starts
 * with), the item hint EnGs.cpp's OnOpenText[0x20D4] hook shows, with its target
 * and area. False (out cleared) for a row that is not a Moon stone.
 */
bool ResolveMoonStone(const RandoSaveCheck* checks, int index, ComboHintResolution* out);

// ---- The fixed-location hints (HintSourcesSingleExe.cpp) ----

/** How FixedText names MM's own junk padding (RI_JUNK); see THE ONE DELIBERATE
 *  DIFFERENCE above. Only the Bomb Shop's next-stock line and the bank sign can
 *  name it. */
enum class JunkName : uint8_t {
    // "Junk": a pure function of the world. The resolver's, and every hook's but
    // the Bomb Shop's and the bank sign's.
    Plain,
    // GetItemName's "Junk (<junk item>)", the suffix drawn by
    // Rando::CurrentJunkItem from MM's global stream: the Bomb Shop and bank
    // sign hooks' form, each hook's own expression call for call (the Bomb
    // Shop's is main's; the bank sign's is this tree's single-exe form).
    Textbox,
};

/**
 * The message fixed source `source` (RSBS_MM_HINT_SRC_REMAINS_ODOLWA ..
 * RSBS_MM_HINT_SRC_BANK_REWARD) shows, built from `checks` exactly as its
 * textbox hook builds it (before colours and line breaks), and, when `out` is
 * non-NULL, the resolution (type FIXED, the item(s) and check(s) it names, the
 * areas its text names, the text). "" for a source that is not fixed. With
 * `junkName` Plain (the default) it is pure but for one input: the bank sign's
 * line (RSBS_MM_HINT_SRC_BANK_REWARD) reads the live enhancement CVar
 * gEnhancements.DifficultyOptions.LowerBankRewardThresholds for its amount
 * (5000 or 1000 Rupees), as its hook does, so that text is not a function of
 * the world alone. Textbox is the Bomb Shop and bank sign hooks' form.
 */
std::string FixedText(uint16_t source, const RandoSaveCheck* checks, ComboHintResolution* out,
                      JunkName junkName = JunkName::Plain);

/** The item fixed source `source` locates (a remains poster's remains, the Oath's
 *  song, ...); RI_UNKNOWN when it names a check's item instead, or is not fixed. */
RandoItemId FixedItem(uint16_t source);

/** The Great Fairy source for a fairy's reward check (RC_*_GREAT_FAIRY), or
 *  RSBS_MM_HINT_SRC_COUNT for any other check. */
uint16_t GreatFairySource(RandoCheckId randoCheckId);

// ---- Every source ----

/**
 * What `source` says in the SaveContext image `save` (MM's layout: the live
 * save or the frozen MM half). False (out cleared) when the image holds no
 * randomizer world, the source is off in it (Listed), or it says nothing.
 */
bool Resolve(const SaveContext* save, uint16_t source, ComboHintResolution* out);

/** Whether the world in `save` gives `source`'s hint at all (its option is on). */
bool Listed(const SaveContext* save, uint16_t source);

/**
 * THE READ HOOK: MM is showing `source`'s hint textbox now. Sets its bit in the
 * combo save record and marks every MM check the hint names Seen in MM's live
 * save, and every OoT check it names Seen in OoT's suspended heap. A source past
 * the count is ignored.
 */
void MarkRead(uint16_t source);

} // namespace HintSources
} // namespace Rando

#endif // RSBS_SINGLE_EXECUTABLE

#endif // RANDO_HINT_SOURCES_H
